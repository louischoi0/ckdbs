#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <functional>

#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/checkpointer.hpp"

// Adapter: the superblock's per-core anchor table seen as the thing a
// checkpoint publishes into (wal.md sections 8-3, 11-3, 14-3). This is the
// durable replacement for wal::InMemoryCheckpointAnchor, whose own comment
// says it is correct only for a process that never restarts.
//
// It lives on the server side of the seam for the same reason
// BufferPoolCheckpointTarget lives on the storage side: the checkpointer is
// WAL policy and must stay testable against a scripted anchor, while the
// superblock has no reason to know what a checkpoint is. This class is the
// only place the two names meet.
//
// ---- Why Publish() does I/O ---------------------------------------------
//
// An anchor that exists only in the in-memory SuperBlock is not an anchor:
// recovery reads the superblock *page*, so a checkpoint whose anchor never
// reached the platter leaves recovery replaying from the previous one -
// correct, but it silently gives back the bounded-RTO guarantee the
// checkpoint was run for. So Publish() syncs the store, encodes the
// superblock, and syncs the store again - page 0 after every page it stands
// for, the cadence publish's order (`Checkpointer`): one `fsync` carrying
// both could land page 0 and drop a page it names.
//
// Each sync is whole-store, which is heavier than page 0 needs. That is
// DevicePageStore's only durability point here (page_store.hpp), not a
// choice made here; the second also carries any page dirtied since the
// first, which the anchor does not stand for and the log above its redo
// start still covers.
//
// ---- Ordering ------------------------------------------------------------
//
// The Checkpointer calls this only after CHECKPOINT_END is durable, which
// is what makes the anchor honest (wal.md section 8-3). Nothing in this
// class re-checks that - it cannot; it does not own the log - so the
// ordering contract stays where the sequence is, in Checkpointer::Complete().
//
// ---- The fold, under one stream (AR0 M0, work order AL's AL-R4) ---------
//
// An anchor lands in **slot 0 alone** - the volume's log is one stream
// (`superblock.hpp`'s `log_topology`) - holding the *minimum* redo start
// over every core's latest completed checkpoint.
//
// The minimum, because with one stream there is one place recovery starts
// and it must not be past any core's earliest still-needed record: core 2
// checkpointing at a high LSN says nothing about core 5's dirty pages, and
// starting there would skip records core 5 still needs replayed. The
// per-core numbers stay **in memory** here - the disk holds only the fold -
// which is why this object, not the superblock, owns the table.
//
// ---- The warm-up, and why it is not conservatism for its own sake -------
//
// No core has published at construction, and the table fills as cores
// checkpoint, so a minimum over it alone is a minimum over the cores that
// *happen to have published in this process lifetime*. Advancing on that would be
// wrong in a way no test of a settled system would show: at a fresh mount
// core 0 checkpoints first, core 5 has not yet, and slot 0 would move to
// core 0's redo start - past records core 5's still-dirty pages need. The
// next crash would replay from there and lose them.
//
// So **the anchor does not advance until every core has published at least
// once**; until then the mount-time anchor is rewritten unchanged. That
// bound is sound because recovery replayed from it, so every page any core
// holds dirty was either redone from at-or-after it or dirtied later - no
// core's earliest needed record can precede it.
//
// The cost is the slowest core's first checkpoint - **and it is unbounded
// where `checkpoint_interval_ns` is 0**, because then no core's cadence
// tick is armed and the warm-up ends only at shutdown. A configuration
// that turns checkpointing off keeps the anchor it mounted with, which is
// the same bargain turning checkpointing off already makes.
//
// **Why every core still has an input, with one pool** (AT-S8). The dirty
// table stopped being a per-core fact at AM-S2 step 3; the active-transaction
// table did not. Each core's `TransactionManager` holds its own live set,
// unlatched, and recovery needs every live transaction's undo head in some
// `CHECKPOINT_BEGIN` inside the replay range - so each core checkpoints its
// own set, one run at a time under `wal::CheckpointGate`, and this fold
// keeps every core's latest `CHECKPOINT_BEGIN` in range, where a landing is
// the fold (the next section's is not). One gathered
// checkpoint would need an instance-wide active table, which was the
// alternative the operator declined at AT-S8.
//
// ---- The cores' bound (WAL-AI-001) ---------------------------------------
//
// **A core's `CHECKPOINT_BEGIN` is needed only for a transaction with a
// record below the replay range.** So a run task's landing need not keep
// every core's latest begin record in range: for each other core `c` it
// keeps `max(B_c, W_c)` there - `B_c` the begin record of `c`'s latest
// published run, `W_c` the core's word (`TxnFloorSlot`) - and its own begin
// record (`CoresBound`, `Checkpointer::BoundedAnchorRecord`, which says why
// no page needs an older one). Each term is at or above `B_c`, so the
// landing is never below the fold's. The argument
// for it, term by term, is `instructions/v3.7.0/wal-ai-001-s0-census.md`
// §6 and §8. What it rests on:
//
// - `B_c` and the words are read in one step, before the run's begin record
//   is appended (`Checkpointer::BeginWith`). Each only rises, so what is read
//   is a lower bound; and a terminal record a word was raised to is below the
//   run's end record, which is durable before the anchor is encoded;
// - a word is stored only at a transaction's end and at the core's own
//   checkpoint ticks, where its thread has no record appended and not yet
//   stamped (`wal/stamp_audit.hpp`; asserted in debug builds), and `B_c`
//   likewise from a task's own poll. So a record of core `c` whose page does
//   not show it yet is above `c`'s term;
// - **the tick's store is what an idle core's term moves by**: a core that
//   ends no transaction would hold the log at its last one, or at its last
//   run, for as many periods as there are cores. It takes the highest word
//   any core has stored (`NewestTxnFloor`), so a record already appended:
//   what it appends from then on is above it, and its oldest unended
//   transaction's begin record still holds the word;
// - every term is a record's LSN, so a scan can start at it.
//
// **Kept as the fold**: the warm-up (a core that has not published states
// no `B_c`), a synchronous publish (census A3 (a)), and every run while an
// assertion is declared (A1 (b)): the snapshot run is core 0's alone.
//
// ---- What recycling reads here (BC-R1) -----------------------------------
//
// **The fold never goes down.** A page dirty at recLSN 0 in one core's
// snapshot can show its real, older recLSN in the next core's, so the fold
// can step back (`workorder-bc-wal-recycling.md` §1.5). Every publish
// therefore encodes `max(fold, highest encoded)`: once a redo start is
// valid it stays valid, so the higher of two valid starts is one.
//
// **`D` is the redo start of an image whose sync returned OK**, the highest
// such - never the in-memory fold, which a failed sync leaves ahead of the
// platter. Every image encoded after it carries at least as much, by the
// rule above, so no later write of page 0 can put the anchor back below `D`.
// When `D` advances, the recycler (`SetRecycler`) is handed it, outside
// every latch; segments wholly below it are what recycling may remove.

namespace kds::server {

class SuperBlockCheckpointAnchor final : public wal::CheckpointAnchor {
public:
    // Both references must outlive the anchor, and `superblock` must be the
    // same instance the rest of the server mutates - the one bootstrap
    // produced - or a later Encode() from elsewhere would write back a copy
    // with no anchor in it.
    SuperBlockCheckpointAnchor(SuperBlock& superblock, storage::PageStore& store) noexcept
        : superblock_(superblock), store_(store), mount_anchor_(MountAnchorOf(superblock)) {}

    // Diagnostic log, null (discard) by default; `log` must outlive this.
    void SetLogger(Logger* log) noexcept { log_ = log; }

    // **The superblock latch** (AT-S8), null where one thread writes page 0.
    // Every core's checkpointer publishes here since `RemoteCheckpointAnchor`
    // retired, so the fold and the in-memory `SuperBlock` it encodes are
    // written from any core, and so is `next_trx_id` by every core's carve
    // (`txn::TrxIdSequence::SetLatch`): both mutate one object and encode it
    // whole, and an encode racing the other's field write is a torn image.
    // Held across the mutation and the encode, **never across the sync** -
    // an image encoded under the latch already carries every field a
    // concurrent writer set before it, so whichever sync lands last lands a
    // complete one. `latch` must outlive this.
    void SetLatch(Latch* latch) noexcept { latch_ = latch; }

    // **What a durable redo start is handed to** (BC-R5), null by default.
    // Called after a publish's sync returned OK and advanced `D`, on the
    // publishing core's thread, holding no latch. Its failure is the
    // recycler's to count: a publish that landed does not fail because a
    // removal did. `recycler` must outlive this.
    //
    // **`tried`** (CZ-S3, C1c) asks for the stream's tried detach; the
    // recycler answers false when it skipped on a busy latch, true otherwise.
    // Only the run task's `Commit` tries, and after `kRecycleSkipBound`
    // skips in a row, instance-wide, it does not (CZ-Q22 (a)): nothing else
    // bounds them, and a log that is not recycled is what CZ-R4 forbids.
    using Recycler = std::function<bool(wal::Lsn redo_start, bool tried)>;
    void SetRecycler(Recycler recycler) noexcept { recycler_ = std::move(recycler); }
    static constexpr std::uint32_t kRecycleSkipBound = 16;

    // `D` (the header's recycling section): 0 until a publish's sync has
    // returned OK in this process.
    wal::Lsn durable_redo_start() const noexcept {
        return durable_redo_start_.load(std::memory_order_acquire);
    }

    Status Publish(const wal::CheckpointAnchorRecord& anchor) override;

    // The run task's halves (BI-Q5 (a), `wal::CheckpointAnchor`): the fold
    // and page 0's image under the latch, naming page 0; then, once the task
    // has written and synced page 0, what a synced publish does - the count,
    // `D` and the recycler. One run at a time (`wal::CheckpointGate`), so
    // one encoded landing is pending at most.
    StatusOr<PageId> Encode(const wal::CheckpointAnchorRecord& anchor) override;
    wal::RecycleOutcome Commit() override;

    // WAL-AI-001's words, one a core (`wal::CheckpointAnchor`; the header's
    // bound section above). 0 until the core first stores.
    std::atomic<wal::Lsn>* TxnFloorSlot(std::uint32_t core) noexcept override {
        return core < kMaxCores ? &txn_floor_[core] : nullptr;
    }
    wal::Lsn CoresBound(std::uint32_t publishing_core) const override;
    wal::Lsn NewestTxnFloor() const noexcept override;

    // Anchors published through this object since it was constructed. The
    // checkpoint-duration/cadence counterpart of WalStats; also what the
    // tests assert against.
    std::uint64_t publishes() const noexcept { return publishes_.load(std::memory_order_relaxed); }

    // How many distinct cores have published into the fold. The warm-up is
    // over when this reaches the volume's core count; 0 until any has.
    std::size_t folded_cores() const noexcept {
        return static_cast<std::size_t>(std::popcount(published_));
    }

private:
    // The fold: the anchor slot 0 should hold, given everything published
    // so far. Minimum `redo_start_lsn`, and the rest of the fields come
    // from whichever core supplied that minimum, so the four numbers stay
    // one core's consistent set rather than a mix. Returns the mount-time
    // anchor while any core is still to publish (the warm-up above).
    wal::CheckpointAnchorRecord FoldedAnchor() const noexcept;

    // The floor the warm-up holds to: anchor slot 0 as the mount found it,
    // the one slot ever written - `SetWalAnchor` refuses every other (AL-R3),
    // so no image this build encodes carries one, and the version test
    // refuses every other build's (AM-S4(d)); `Decode` does not ask slots
    // 1..63, and a page that carried one would be read past. The loop over the 64 slots
    // that stood here as a canary went at FD-S2 (KG-036).
    //
    // **An unpublished slot 0 seeds nothing.** A zero `redo_start_lsn` means
    // "never checkpointed" (`superblock.hpp`), not "an anchor at 0": taken
    // as one, it would pin the warm-up at replay-the-whole-log and write that
    // zero over the real anchor.
    static wal::CheckpointAnchorRecord MountAnchorOf(const SuperBlock& superblock) noexcept;

    // The core's number into the fold, refusing a core the volume lacks.
    Status Contribute(const wal::CheckpointAnchorRecord& anchor);
    // `Publish` without its syncs: the fold, the floor and page 0's image,
    // under the latch; returns what was encoded.
    StatusOr<wal::CheckpointAnchorRecord> EncodeLanding(const wal::CheckpointAnchorRecord& anchor);
    // One of `Publish`'s two store syncs, logged when it fails.
    Status SyncForAnchor(const char* what);
    // After page 0's sync: the count, `D` and the recycler, tried when
    // `tried` and the skips in a row are under the bound.
    wal::RecycleOutcome Landed(const wal::CheckpointAnchorRecord& landing, bool tried);
    wal::CheckpointAnchorRecord encoded_landing_{};  // `Encode`'s, for `Commit`

    SuperBlock& superblock_;
    storage::PageStore& store_;
    Logger* log_ = nullptr;
    Latch* latch_ = nullptr;
    // Atomic because a publish counts after its sync, outside the latch.
    std::atomic<std::uint64_t> publishes_{0};
    wal::CheckpointAnchorRecord mount_anchor_{};
    // The highest anchor any publish has encoded, under the latch: the floor
    // every later encode keeps to (the header's recycling section).
    wal::CheckpointAnchorRecord encoded_floor_{};
    std::atomic<wal::Lsn> durable_redo_start_{0};
    Recycler recycler_;
    // Skips in a row (`kRecycleSkipBound`): one run publishes at a time
    // (`wal::CheckpointGate`), so a plain count would do but for the
    // synchronous `Publish`, which may land on another thread.
    std::atomic<std::uint32_t> recycle_skips_in_row_{0};

    // Indexed by core id, with a bit per core that has published. An array
    // and a mask rather than a map, so that "every core has published" is
    // `popcount(published_) == core_count` - a fact about *which* cores,
    // where counting a map's entries would answer the same only if every
    // key were in range, which nothing upstream guarantees.
    std::array<wal::CheckpointAnchorRecord, kMaxCores> per_core_{};
    std::uint64_t published_ = 0;
    // `W_c`, stored by core `c`'s `TransactionManager` alone (release), read
    // by any core (acquire) in `CoresBound` and `NewestTxnFloor`.
    std::array<std::atomic<wal::Lsn>, kMaxCores> txn_floor_{};
    static_assert(kMaxCores == 64, "the published mask is one bit per core");
};

}  // namespace kds::server
