#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "kds/base/log.hpp"
#include "kds/base/status.hpp"
#include "kds/sched/clock.hpp"
#include "kds/wal/durability.hpp"
#include "kds/wal/log_device.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stream.hpp"
#include "kds/wal/writer.hpp"

// One core's WAL manager (wal.md sections 1, 3, 6): the layer that owns a
// WalStream and turns the durability classes into a policy about when that
// stream is synced.
//
// The stream below knows where bytes go; it has no opinion about when they
// must be on the platter. This layer holds that opinion and nothing else -
// the split is what keeps "D2 batches, D1 does not" from being smeared
// through the append path.
//
// Concurrency: **one manager per core, over the instance's one stream**
// (AR0 M0, `instructions/v3.0.0/workorder-al-m0-single-wal.md` AL-R1). Everything a manager holds itself - the statistics, the group
// batch, the D3 clock - is its core's and is touched by no other thread.
// The page store keeps that by asking each core's own manager for its
// writebacks (`SetCoreWalGate`, BA-S1), and `Sync()`'s owning arm checks
// it in debug builds. What crosses cores is below it: the shared stream's
// latch and watermark (stream.hpp) and the writer's atomics (writer.hpp).
// Two ways to construct one:
//
//   Open()    owns its stream (and, after StartWriter(), its writer). The
//             `cores = 1` path, every in-process test, and core 0 of a
//             shared instance, which syncs inline on its reactor as it
//             always has.
//   Attach()  borrows the instance's stream and writer. A peer core: it
//             appends and flushes through the latch, and every sync it
//             waits on is a request to the writer - it never touches the
//             device itself, which is what takes `fdatasync` off its
//             reactor (the case AL-2 makes).
//
// ---- The three classes (wal.md section 1) -------------------------------
//
//   D1 strict   Commit() syncs before returning. On return the commit
//               record is durable, so the caller may acknowledge
//               immediately.
//   D2 group    Commit() stages and returns. The commit becomes durable on
//               the next drain, which syncs once for every commit waiting
//               - that single sync is group commit. Same durability point
//               as D1; only the batching differs.
//   D3 relaxed  Commit() stages and returns, and nothing waits. The loss
//               window is bounded by `relaxed_flush_interval_ns`, enforced
//               by the drain.
//
// ---- Waiting, and who runs the drain ------------------------------------
//
// A D2 committer does not block here. It takes the commit LSN Commit()
// returned and parks on `IsDurable(lsn)`; building that wait is the
// dispatcher's job, not this one's. **Where the writer has a wake registry
// it kicks the parked core when the watermark passes** (BA-R4 part 1,
// `DurableWait`) - every served instance, at one core since FA-S4; with
// none (an in-process rig or tool) the drain syncs inline and its hook
// reports the staged commit as work, so the parked task is polled until it
// holds. A one-core instance's drain syncs inline too while its device is
// fast (`SyncGroupInlineWhileFast`), and says so to its hook.
//
// What the manager does require is that **something calls DrainOnce()**: a
// `system`-group task, once per reactor iteration (wal.md section 6-2/6-3
// puts flushing and group-commit completion in that group). A D2 commit on
// a manager nobody drains never becomes durable, and its waiter never
// wakes. Nor, since CZ-S3, do a cadence checkpoint's bytes when its tried
// flush was skipped and nothing else flushes: core 0's drain is that park's
// backstop (`TryRequestSyncNow`, `DrainOnce`'s free-tick rule).
//
// ---- What this layer does not do ----------------------------------------
//
// Checkpointing (section 11), recovery (section 12), and segment recycling
// are separate subsystems that use this one. A manager knows one core's
// commits.

namespace kds::wal {

// Engine-side spelling of wal.md section 1's D1/D2/D3. Deliberately not
// wire::DurabilityLevel: that enum has a kSessionDefault member, which is
// a session concern the server resolves before it ever reaches the engine,
// and the WAL must not depend on the wire layer. The numbering there
// mirrors these three.
enum class DurabilityClass {
    kStrict = 1,   // D1
    kGroup = 2,    // D2
    kRelaxed = 3,  // D3
};

const char* DurabilityClassName(DurabilityClass durability) noexcept;

// The inverse, over exactly the names DurabilityClassName() produces
// ("strict"/"group"/"relaxed", case-insensitively) plus the "d1"/"d2"/"d3"
// spellings wal.md section 1 uses. Anything else is InvalidArgument naming
// the accepted set - a config file that means D1 and silently gets D3 is
// the failure this refuses to have.
StatusOr<DurabilityClass> ParseDurabilityClass(std::string_view name);

struct WalManagerConfig {
    std::size_t ring_capacity = kDefaultRingCapacity;

    // Upper bound on the D3 loss window: the drain syncs once this much
    // time has passed since the last sync with bytes still unsynced. The
    // default is [OPEN] (wal.md section 15) - a parameter with a default,
    // never a constant anything may depend on. 0 means "sync on every
    // drain", which makes D3 lossless and pointless, but is a legal
    // setting and a useful one in tests.
    sched::MonoTimeNs relaxed_flush_interval_ns = 10'000'000;  // 10 ms

    // Open() arms the stream's latch so that Attach()ed managers on other
    // threads may append to it (stream.hpp). Off - the default, and every
    // `cores = 1` path - the stream is one thread's and pays nothing.
    bool shared_stream = false;
};

// Observability that wal.md section 13 wants shipped *with* the first
// flush path rather than added later: operators tune RPO/RTO with these,
// so they are product surface, not debug aids. The two LSNs are gauges on
// the manager itself (appended_lsn() / durable_lsn()); the gap between
// them is the current loss exposure.
struct WalStats {
    std::uint64_t records_appended = 0;
    std::uint64_t bytes_appended = 0;
    std::uint64_t flushes = 0;  // ring drains into the device, sync or not
    std::uint64_t syncs = 0;    // successful device syncs
    std::uint64_t sync_failures = 0;

    std::uint64_t strict_commits = 0;
    std::uint64_t group_commits = 0;    // D2 commits registered
    std::uint64_t group_batches = 0;    // syncs that resolved at least one
    // Every commit a resolved batch held: `group` ones and, above one core,
    // the staged `strict` ones `StageStrictCommit` counts as strict - the
    // mean's numerator, since both are members of the batches counted above.
    std::uint64_t batched_commits = 0;

    // The batch's spread, which `mean_group_batch_size()` cannot show
    // (added 2026-09-02 to tell a tight n/2 batch from a mix of full and
    // singleton batches). `group_batch_min` is over non-empty batches; 0
    // means no batch has completed, as `group_batches == 0` says too.
    std::uint64_t group_batch_max = 0;
    std::uint64_t group_batch_min = 0;
    std::uint64_t relaxed_commits = 0;
    std::uint64_t interval_syncs = 0;  // drains that fired on the D3 interval

    // Times an append found the ring full and had to drain it inline. The
    // stall metric of wal.md section 13 / test 8: nonzero means producers
    // are outrunning the device.
    //
    // **Counted per attempt, not per append**, because the ring is shared
    // and one append may drain more than once (AL-R1): a drain this core
    // performs can be consumed by another core before this one gets the
    // latch back. So the number is *stalls paid*, which is what a stall
    // metric should be, and it is above the number of appends that stalled.
    std::uint64_t ring_full_drains = 0;

    // Appends that exhausted `kRingDrainAttempts` and were refused
    // `OutOfSpace` - a failed statement, not a stall (reachable since AL-R1
    // bounded the retry over a shared ring). Zero is the expected reading at
    // every load; nonzero is a sizing bug, not a slow device.
    std::uint64_t ring_full_refusals = 0;

    // **Records and bytes by kind** (FD-S1, KG-032), indexed by the kind's
    // byte: what `SHOW META` reports of the whole-page kinds, which no other
    // figure splits from `bytes_appended`. One slot a value of the kind's
    // byte, so no kind goes uncounted.
    static constexpr std::size_t kKindSlots = 256;
    std::array<std::uint64_t, kKindSlots> kind_records{};
    std::array<std::uint64_t, kKindSlots> kind_bytes{};

    // Mean commits per batch-resolving sync, `group` and staged `strict`
    // alike - the number section 16-7 is about. Zero when no batch has
    // completed.
    double mean_group_batch_size() const noexcept {
        return group_batches == 0 ? 0.0
                                  : static_cast<double>(batched_commits) /
                                        static_cast<double>(group_batches);
    }
};

class WalManager final : public WalDurability {
public:
    // Opens the manager and the stream under it on `device`, which must
    // outlive both. `clock` is the injected time source (rules.md section
    // 4) the D3 interval is measured against - never a std::chrono read.
    static StatusOr<std::unique_ptr<WalManager>> Open(LogDevice* device,
                                                      const sched::Clock& clock,
                                                      std::uint32_t core_id = 0,
                                                      WalManagerConfig config = {});

    // A manager over a stream and a writer it does not own - a peer core's
    // view of the instance's one log (the concurrency section above).
    //
    // **The owner outlives every attached manager**, because both borrowed
    // pointers are the owner's: tear the peers down before core 0.
    // `stream` must have been opened shared, `writer` must be the one over
    // that stream's device, and both must outlive this. Neither may be
    // null: an attached manager never touches the device, so the writer is
    // its only route to durability. `config.ring_capacity` and
    // `config.shared_stream` are the stream's and are ignored here.
    static StatusOr<std::unique_ptr<WalManager>> Attach(WalStream* stream, WalWriter* writer,
                                                        const sched::Clock& clock,
                                                        std::uint32_t core_id,
                                                        WalManagerConfig config = {});

    // Optional diagnostics. Null by default so the WAL unit tests stay
    // free of one. Record-level lines are Trace: an append happens per
    // page mutation, so logging one at any lower threshold would put a
    // write() syscall on the engine's hottest path.
    void SetLogger(Logger* log) noexcept { log_ = log; }

    // The core this manager serves - not the stream's number, which is
    // 0 for the instance's shared stream whichever core appends (AL-R2).
    std::uint32_t core_id() const noexcept { return core_id_; }
    // The injected clock this manager was built on - the scheduler's - so the
    // checkpointer times its phases by it rather than threading a second one.
    const sched::Clock& clock() const noexcept { return clock_; }
    bool attached() const noexcept { return owned_stream_ == nullptr; }
    WalStream* stream() const noexcept { return stream_; }
    WalWriter* writer() const noexcept { return writer_; }
    std::uint64_t segment_size() const noexcept { return stream_->segment_size(); }

    // The largest payload the stream accepts whole: what a single record may
    // occupy. **A caller that chunks its own data cuts against
    // `shared_record_payload_bytes()` below, not this** (the audit's G17). The
    // record header is subtracted here rather than by every caller, since a
    // caller that forgot would produce a record the append path refuses at the
    // worst possible moment - mid-checkpoint.
    //
    // **The smaller of the segment and the ring** (AZ-S3): `WalStream::Append`
    // refuses a record either cannot hold whole, and at the defaults the ring
    // (1 MiB) is the smaller by 64x. Rounded down to the record alignment, so a
    // payload of exactly this size still encodes within both.
    std::size_t usable_payload_bytes() const noexcept {
        const std::size_t whole =
            std::min(static_cast<std::size_t>(stream_->usable_segment_bytes()),
                     stream_->ring_capacity()) &
            ~(kRecordAlignment - 1);
        return whole - kRecordHeaderSize;
    }
    // **The payload a record a caller chunks its own data into may hold**:
    // the largest split's (the audit's G17), which every legal ring and
    // segment hold (`stream.hpp`'s floors), so in effect a constant. On the
    // one shared stream a ring-sized record fits only an empty ring, and
    // every other core refills the ring a drain empties, so its append
    // exhausts its drains and fail-stops the instance's log. A record of the
    // split's size leaves room beside other cores' records, as a split's own
    // does: the drains make a refusal improbable, not impossible, and it is
    // the same residue every `BTREE_SPLIT` carries (`known-gaps.md`).
    // `CHECKPOINT_BEGIN`'s dirty table and the assertion snapshot run cut
    // against it.
    std::size_t shared_record_payload_bytes() const noexcept {
        return std::min(usable_payload_bytes(), kLargestSplitRecord - kRecordHeaderSize);
    }
    const WalStats& stats() const noexcept { return stats_; }

    // Where the next record goes; every byte below it has been appended.
    Lsn appended_lsn() const noexcept { return stream_->append_lsn(); }
    Lsn flushed_lsn() const noexcept { return stream_->flushed_lsn(); }

    // WalDurability. The comparison against a record LSN is strict - see
    // durability.hpp. **The higher of the stream's and the writer's
    // watermarks**: a sync on the caller's stack moves the first, one the
    // writer thread performs moves the second (writer.hpp). Both only move
    // forwards, so the max is the answer; with no writer it is the stream's.
    Lsn durable_lsn() const noexcept override {
        const Lsn by_stream = stream_->durable_lsn();
        const Lsn by_writer = writer_ != nullptr ? writer_->durable_lsn() : 0;
        return by_stream > by_writer ? by_stream : by_writer;
    }

    // The instance's stream, so every core's gate reads one answer.
    bool stopped() const noexcept override { return stream_->stopped(); }

    // Starts the WAL writer thread, which from then on performs the syncs
    // **nobody is waiting on** - D3's loss-window tick in DrainOnce() - and
    // the ones a parked task asked for through `RequestSyncNow`: a `group`
    // commit's where the writer kicks (BA-R4 part 1; at one core while the
    // device is slow, FA-S4) and a cadence checkpoint's
    // (BI-S3). Every other waited-on sync stays on the reactor, by the
    // decision Sync() states: a client's SYNC, a `strict` commit at one core
    // and a checkpoint's inline remainder pay a hand-off if theirs is handed
    // away.
    //
    // Off by default and started by the server, deliberately: a test or a
    // tool that drives a WalManager on one thread wants its syncs to have
    // happened by the time the call returns, and a thread would turn every
    // such assertion into a wait. The server starts one because the idle
    // tick must not block its reactor (bench/results-latency-matrix.md).
    // A no-op on a manager that already has a writer, attached or owned.
    void StartWriter(WalWriter::Threading threading = WalWriter::Threading::kThread);

    // The writer thread's own device syncs and failures; 0 where no writer
    // was started - `stats().syncs` is the rest of this core's device cost.
    // **0 on an attached manager**: the writer is the instance's, so its
    // count lives on the owner and no per-core reader (`SHOW META`) counts
    // it N times.
    std::uint64_t writer_syncs() const noexcept {
        return owned_writer_ != nullptr ? owned_writer_->syncs() : 0;
    }
    std::uint64_t writer_sync_failures() const noexcept {
        return owned_writer_ != nullptr ? owned_writer_->failures() : 0;
    }
    Status EnsureDurable(Lsn lsn) override;

    // Appends one record and returns its LSN. A full ring is drained inline
    // (wal.md section 6-4's wait), up to `kRingDrainAttempts` times, then
    // refused `OutOfSpace` (stats().ring_full_drains / ring_full_refusals).
    StatusOr<Lsn> Append(const RecordSpec& spec, std::span<const std::byte> payload = {});

    // **A row record or an undo append** (GA): `spec.type` is HEAP_INSERT,
    // HEAP_OVERWRITE, BTREE_INSERT or UNDO_WRITE and `payload` that kind's.
    // Appended under the packed kind that stands beside it
    // (`PackedRowKindOf`) where its packed record is shorter, and as given
    // where it is not - or for any other kind, which has no packed form. The
    // one emitter of the packed row kinds: every site that logs a row or an
    // undo append calls this, never `Append`. Packed on the caller's stack,
    // under whatever holds the caller logs under; `stats()` counts the
    // record under the kind it was appended as.
    StatusOr<Lsn> AppendRow(const RecordSpec& spec, std::span<const std::byte> payload);
    // AppendRow for a record **appended after the pages it describes were
    // changed with nothing durable behind them** (an UPDATE_ROW, WAL-AE-001
    // proof §6): any refusal stops the log, whatever refused it, so no copy
    // of either page reaches the device and the next mount recovers the
    // durable prefix. The ring's refusal already stops it (`AppendThrough`).
    StatusOr<Lsn> AppendRowOrStop(const RecordSpec& spec, std::span<const std::byte> payload);
    // `AppendRow`'s arm for an UPDATE_ROW on a stream whose `update_delta`
    // is set: the delta form (`RecordType::kDeltaUpdateRow`) where its
    // record is the shortest, else what `AppendRow` appends.
    StatusOr<Lsn> AppendUpdateRowDelta(const RecordSpec& spec, std::span<const std::byte> payload);

    // The write fetch's image (`durability.hpp`), at `kNoTxnId`: a
    // PACKED_PAGE_IMAGE when the page packs smaller than itself, else a
    // FULL_PAGE_IMAGE with the page its payload (`payload.hpp`). Packed on
    // the caller's stack, under the page's exclusive hold.
    StatusOr<LoggedPageImage> LogPageImage(PageId page_id,
                                           std::span<const std::byte, kPageSize> page) override;

    // **The cadence checkpoint's tried entries** (CZ-S3, `stream.hpp`'s
    // concurrency section; wal.md §6). Each sets `*busy` and does nothing
    // when the stream latch is held - or, for the flush, when another flush
    // is in flight - and is otherwise the entry it mirrors.
    //
    // `TryAppend`: `Append` with the stream's tried append. A full ring is
    // drained with the tried flush, so the record never waits on this
    // thread: the drain busy, the append answers busy with nothing staged.
    StatusOr<Lsn> TryAppend(const RecordSpec& spec, std::span<const std::byte> payload,
                            bool* busy);
    // `RequestSyncNow` with the tried flush. **Busy, the writer is asked for
    // `flushed_lsn()` and nothing above it** (CZ-Q14 (a), `[quiet-wrong]`):
    // the writer publishes as durable what it is asked for, on the promise
    // that those bytes were written before the ask, and a task whose flush
    // was skipped has bytes still in the ring. A skip also leaves the D3
    // clock (`last_sync_ns_`) alone, which core 0's drain reads: stamped by a
    // flush that did not happen, `relaxed`'s window would reach twice its
    // setting. With no writer it is `RequestSyncNow`'s inline `Sync`, never
    // busy.
    Status TryRequestSyncNow(bool* busy);
    // A roll holds the stream latch now (`WalStream::rolling`).
    bool rolling() const noexcept { return stream_->rolling(); }

    // Appends TXN_COMMIT and applies `durability`, returning the commit
    // record's LSN. Under kStrict the record is durable on return; under
    // kGroup the caller waits for IsDurable() on that LSN; under kRelaxed
    // nothing waits.
    StatusOr<Lsn> Commit(std::uint64_t txn_id, DurabilityClass durability);

    // **A `strict` commit staged rather than synced** (BA-S7 part 2, BA-Q3
    // (b)): appends TXN_COMMIT and stages it as a `group` commit is staged,
    // so the drain asks the writer for its sync and the committer parks.
    // D1 and D2 share a durability point (wal.md §1); what keeps this D1 is
    // the caller's, which publishes only once `IsDurable` holds. Counted as
    // a strict commit.
    StatusOr<Lsn> StageStrictCommit(std::uint64_t txn_id);

    // Appends TXN_ABORT. No durability class and no wait: a transaction
    // whose abort record did not survive is a transaction with no commit
    // record, which recovery rolls back anyway (wal.md section 12-1). The
    // record exists to save recovery the work, not to make the abort true.
    StatusOr<Lsn> Abort(std::uint64_t txn_id);

    // True while at least one D2 commit is staged and unsynced - what the
    // drain looks at, and what a shutdown path must clear before it can
    // claim every acknowledged commit is safe.
    bool HasPendingGroupCommits() const noexcept { return pending_group_commits_ > 0; }

    // **BA-R4 part 1: a parked committer is kicked by the writer.** Set on
    // the owning manager, after `StartWriter`, once the instance has a wake
    // registry, and carried to its writer. From then on the
    // drain hands an owning manager's `group` sync to the writer as an
    // attached manager's always was, and every core's drain stops reporting
    // a staged commit as work, so a reactor with nothing else to do blocks
    // until the writer's kick. **A one-core instance sets it too** (FA-S4):
    // its registry is the one-entry table the page reader already wakes
    // core 0 through, so its `group` sync can leave the reactor as well -
    // which it does while the device is slow (`SyncGroupInlineWhileFast`) -
    // and it calls `KeepStrictCommitsInline` beside it.
    void SetWakeRegistry(const sched::WakeRegistry* wake) noexcept {
        assert(owned_writer_ != nullptr && "SetWakeRegistry before StartWriter");
        if (owned_writer_ != nullptr) owned_writer_->SetWakeRegistry(wake);
    }
    // **A `strict` commit that leaves its reactor publishes only once it is
    // durable, and that is more than a scheduling fact** (`txn.md` §4.1):
    // its pending-commit marker caps every new snapshot for the length of
    // its sync - the level table's disclosed `READ COMMITTED` exception -
    // and a synchronous caller that meets what the parked commit still
    // holds is refused for as long. An instance above one core has both; a
    // one-core instance has neither, and taking the writer's kick for its
    // `group` commits must not hand it them. So the one-core owner says so
    // here, once, after `SetWakeRegistry`, and `DefersStrictCommits` is what
    // a dispatcher asks - never `KicksDurableWaiters`.
    void KeepStrictCommitsInline() noexcept {
        assert(owned_writer_ != nullptr && "KeepStrictCommitsInline before StartWriter");
        if (owned_writer_ != nullptr) owned_writer_->KeepStrictCommitsInline();
    }
    bool DefersStrictCommits() const noexcept {
        return writer_ != nullptr && writer_->kicks_durable_waiters() &&
               !writer_->strict_commits_inline();
    }
    // **The writer's quiesce, before teardown destroys a reactor**: clears
    // the registry and returns once no kick through it is in flight
    // (`WalWriter::SetWakeRegistry`), so the writer thread - which outlives
    // every reactor, joined only in `~WalManager` - never reads a registry
    // entry a destroying `Scheduler` is unregistering, nor wakes its
    // `Waker`. The owner of the owning manager calls it after the reactors
    // are joined and before the first runtime goes (`Expeditor`'s tail and
    // `StopStartedCores`, the two-core rig). Idempotent, and a no-op on a
    // manager with no writer of its own.
    void StopKicking() noexcept {
        if (owned_writer_ != nullptr) owned_writer_->SetWakeRegistry(nullptr);
    }
    bool KicksDurableWaiters() const noexcept {
        return writer_ != nullptr && writer_->kicks_durable_waiters();
    }

    // **A one-core instance's `group` sync: inline while the device is
    // fast, the writer's once it is not** (FA-S4). Handing a batch's sync
    // to the writer keeps the reactor free for the length of the sync, and
    // costs the batch two thread wake-ups - the writer's, then the
    // reactor's on its kick. Beside a device that syncs in a fraction of a
    // millisecond that is most of a batch's time, and beside one whose
    // syncs run to tens of milliseconds the inline drain holds every
    // session of the core for each of them (the order's FA-S4 log has both
    // figures). So the owner's drain makes the sync itself and times it,
    // and **an inline sync past `kInlineSyncBudgetNs` gives the writer
    // the syncs that follow**: for the next 64 the writer makes - of any
    // kind, so a loss-window or a checkpoint's sync shortens a run a little
    // - then twice as many each time the first inline sync after such a run
    // is slow again, to `kMaxGroupHandoffSyncs`; `kInlineForgiveRun` fast
    // inline syncs in a row return it to 64. **The policy learns only from
    // a sync it made**: every spike of a device that is otherwise fast is
    // met inline, once, at its full length, and what a run saves is the
    // syncs after it. The inline sync that ends a run is made once the
    // writer has none in flight - it would wait for that one at the
    // stream's gate and hold the reactor for two - unless the writer stays
    // busy for `kProbeWaits` passes. `[PROPOSED]`, the five numbers. Above
    // one core every `group` sync is the writer's, as before: nothing calls
    // this there.
    //
    // Called once, by the owner, after `SetWakeRegistry` (the hand-off needs
    // the kick).
    void SyncGroupInlineWhileFast() noexcept { inline_while_fast_ = true; }
    // Half the 10 ms a reactor may be held (FA-R1): a sync under it is not
    // worth two wake-ups a batch, and one over it is on its way to the bar.
    static constexpr sched::MonoTimeNs kInlineSyncBudgetNs = 5'000'000;  // 5 ms
    static constexpr std::uint32_t kGroupHandoffSyncs = 64;
    static constexpr std::uint32_t kMaxGroupHandoffSyncs = 16'384;
    static constexpr std::uint32_t kInlineForgiveRun = 1'024;
    static constexpr std::uint32_t kProbeWaits = 8;

    // **What a reactor's drain hook runs, and what it answers the idle
    // policy** (`Scheduler::SetPostTaskHook`): `DrainOnce`, and whether a
    // parked committer now depends on this reactor's next turn - a commit
    // was staged and no writer will kick for it (`StagedCommitIsWork`, read
    // before the drain clears it), or the drain made a batch's sync itself,
    // which covers committers that nothing will kick either. One home for
    // the rule: core 0's hook and a peer's both call it. `drained` is the
    // drain's status, for the caller's log.
    bool DrainForIdlePolicy(Status* drained);

    // What a drain hook answers the idle policy, read **before** the drain
    // that clears it: a staged commit is work for the reactor only while
    // nothing else will wake its parked committer. Once the writer kicks,
    // reporting it only spun the reactor until the sync landed - BA-S4's
    // census counted 2.2 billion such passes. One home for the rule, since
    // core 0's drain (`expeditor.cpp`) and a peer's (`core_runtime.cpp`)
    // both answer it.
    bool StagedCommitIsWork() const noexcept {
        return HasPendingGroupCommits() && !KicksDurableWaiters();
    }

    // A statement parked on a durability point, counted into its core for
    // the life of its wait so the writer kicks that core when the watermark
    // moves (`WalWriter::EnterDurableWait`). Constructed before the wait's
    // first read of `IsDurable`; a no-op without a writer.
    class DurableWait {
    public:
        DurableWait(const WalManager& manager, std::uint32_t core) noexcept
            : writer_(manager.writer_), core_(core) {
            if (writer_ != nullptr) writer_->EnterDurableWait(core_);
        }
        ~DurableWait() {
            if (writer_ != nullptr) writer_->LeaveDurableWait(core_);
        }
        DurableWait(const DurableWait&) = delete;
        DurableWait& operator=(const DurableWait&) = delete;

    private:
        WalWriter* writer_;
        std::uint32_t core_;
    };

    // **A parked commit's wait, cut into its spans** (GC-S1,
    // `stats/commit_span.hpp`, `wal/commit_span_log.hpp`;
    // `docs/spec/wait-events.md`, `commit.wal_flush`). The dispatcher takes a
    // stamp as a commit parks on `lsn` and gives it back when the task
    // resumes; `EndCommitWait` finds the device write and the device sync
    // that covered the record, and this core's first drain after the park,
    // and books the five spans to this core's totals
    // (`sched::CoreWaitTotals::commit_spans`). Both run on this manager's
    // core, as a `Commit` does. **A statistic only**: neither waits, takes a
    // latch or fetches a page (`docs/rules/rules.md` §3a), and the wait
    // itself is `IsDurable`'s as before.
    //
    // The cuts, each clamped so the spans never run backwards and sum to the
    // stamp's own park-to-resume time: the drain's start - or the covering
    // write's, where another flush began it first (`written_before_drain`);
    // the covering write's end; the covering sync's start; its end. A record
    // already written, or already durable, when its commit parks has the
    // spans before that point at 0. Where an event the cut needs was written
    // over in the log, or the wait ended on the log's stop, nothing is
    // booked and the commit is counted `unattributed`.
    struct CommitWaitStamp {
        Lsn lsn = kNoLsn;
        sched::MonoTimeNs parked_ns = 0;
        std::uint64_t write_head = 0;  // the span log's counts at the park
        std::uint64_t sync_head = 0;
        std::uint64_t drain_epoch = 0;  // this core's next stamped drain
        std::uint64_t rolls = 0;        // the stream's rolls at the park
        bool written = false;           // `flushed_lsn` already covered it
        bool durable = false;           // the durable point already covered it
    };
    CommitWaitStamp BeginCommitWait(Lsn lsn) noexcept;
    void EndCommitWait(const CommitWaitStamp& stamp) noexcept;

    // **Recycling's one entry** (BC-R1, BC-R5): detaches every segment wholly
    // below `durable_redo_start` - the redo start of an anchor already
    // durable - under the stream's latch, then has the files removed off
    // every reactor: by the writer thread when one runs, inline where none
    // does (the simulator, an in-process test). Callable from any core's
    // thread: the detach is under the latch, the request is the writer's
    // cross-thread call, and the inline arm exists only where there is one
    // thread. A failed removal is counted, never returned to a checkpoint
    // whose anchor already landed.
    //
    // `tried` takes the stream's tried detach (CZ-S3, C1c): a latch held or a
    // flush in flight skips the recycle and answers false - not a failure,
    // and the next detach, which is cumulative, covers it. True otherwise.
    bool RecycleBelow(Lsn durable_redo_start, bool tried = false);

    // Removals that failed, the writer's and the inline arm's (`SHOW META`'s
    // `wal_remove_failures`, BC-R6).
    std::uint64_t recycle_failures() const noexcept {
        return recycle_failures_.load(std::memory_order_relaxed) +
               (writer_ != nullptr ? writer_->reclaim_failures() : 0);
    }

    // One tick of the `system`-group WAL housekeeping task. Syncs when
    // there are group commits waiting (one sync, whole batch) or when the
    // D3 interval has elapsed with bytes unsynced. Cheap and safe to call
    // on every reactor iteration; a tick with nothing pending does no I/O.
    Status DrainOnce();

    // Stages the ring into the device without syncing. Rarely what a
    // caller wants - durability comes from EnsureDurable()/DrainOnce() -
    // but the checkpointer needs to bound how much sits in the ring
    // without forcing a sync.
    Status Flush();

    // Makes every byte appended so far durable, whatever class put it
    // there and whatever the D3 interval says. DrainOnce() is the paced
    // version and deliberately declines to sync a relaxed commit before
    // its window is up; this is for the two moments where that pacing is
    // wrong - a clean shutdown and an explicit client SYNC, both of which
    // promise that everything acknowledged has landed.
    // **Blocking, and it has to be**: this is the one promise that
    // everything acknowledged has landed, so it may not return on a sync
    // that has merely been *asked for*. With a writer thread that means
    // waiting for the watermark; without one, Sync() already did the work
    // on this stack.
    Status SyncAll();

    // `Append`, and the record's segment sealed in the same hold of the
    // stream latch (`WalStream::AppendAndSeal`): `BACKUP STOP`'s, so a
    // backup's stop is where its log ends (BR-S2). Not a sync.
    StatusOr<Lsn> AppendAndSeal(const RecordSpec& spec, std::span<const std::byte> payload);

    // **`WalStream::SealAndRoll`, and a sync asked for** (HA-AA-001-S2): true
    // where it rolled. The roll made the segment durable; the sync moves the
    // watermark past it and wakes the commits the roll's own sync covered.
    StatusOr<bool> SealAndRoll(std::uint64_t segment_no);

    // **Non-blocking**: stages the bytes and asks the writer for a sync,
    // without waiting for one. The drain's path on an attached manager,
    // where a tick may not hold the reactor, and a checkpoint task's on any
    // core, core 0 included, which then parks on `IsDurable` (BI-R2). On a
    // manager with no writer (tests, tools) there is nobody to ask, so this
    // is `Sync()`.
    Status RequestSyncNow();

private:
    // `Append` and `AppendAndSeal`'s one body: the stream call, the ring's
    // bounded drain-and-retry, and the counters.
    // With `busy`, the tried form (`TryAppend`).
    StatusOr<Lsn> AppendThrough(const RecordSpec& spec, std::span<const std::byte> payload,
                                bool seal, bool* busy = nullptr);
    // `Flush`, the tried flush when `busy` is given.
    Status FlushMaybeTried(bool* busy);
    // `RequestSyncNow`, the tried form when `busy` is given.
    Status RequestSyncNowMaybeTried(bool* busy);

    WalManager(WalStream* stream, std::unique_ptr<WalStream> owned_stream, WalWriter* writer,
               const sched::Clock& clock, std::uint32_t core_id, WalManagerConfig config);

    // **Blocking**: on return every byte staged when the call began is on
    // the platter, or a failure says why. On an owning manager that is the
    // device sync, on this thread. On an attached one it is a flush, a
    // request to the writer, and a wait on the writer's watermark.
    // The three callers are the ones whose whole meaning is "wait": a D1
    // commit, `EnsureDurable`'s gate, and `SyncAll`.
    Status Sync();


    // The batch, closed against the durable watermark. Called after every sync this manager performs and, on an
    // attached manager, on every drain tick - because there the watermark
    // moves on other threads' syncs, and a batch made durable by one of
    // them must still be counted and cleared here.
    void ResolveBatches() noexcept;

    // The stream: `owned_stream_` holds it after Open(), and is null after
    // Attach(), where `stream_` points at the instance's.
    WalStream* stream_;
    std::unique_ptr<WalStream> owned_stream_;

    // Null until StartWriter() on an owning manager; the instance's on an
    // attached one. On an owning manager it takes what StartWriter() lists -
    // D3's tick and the `RequestSyncNow` syncs - while Sync() stays on the
    // reactor. On an attached manager it takes every sync.
    WalWriter* writer_ = nullptr;
    std::unique_ptr<WalWriter> owned_writer_;
    const sched::Clock& clock_;
    std::uint32_t core_id_;
    WalManagerConfig config_;
    WalStats stats_;

    // The batch: how many D2 commits are staged, and the LSN of the last
    // of them. One sync past that LSN resolves all of them at once.
    std::uint64_t pending_group_commits_ = 0;
    // `SyncGroupInlineWhileFast`'s state, the owning core's alone.
    bool inline_while_fast_ = false;
    bool last_drain_synced_inline_ = false;
    std::uint32_t handoff_left_ = 0;
    std::uint32_t handoff_penalty_ = kGroupHandoffSyncs;
    std::uint32_t inline_clean_run_ = 0;
    std::uint32_t probe_waits_ = 0;
    std::uint64_t writer_syncs_seen_ = 0;
    // Whether this pass's `group` sync is this thread's; counts a hand-off
    // run down by the writer's finished syncs.
    bool GroupSyncIsInlineNow() noexcept;
    Status SyncGroupInline();
    Lsn highest_group_commit_lsn_ = 0;

    sched::MonoTimeNs last_sync_ns_ = 0;

    // **`BeginCommitWait`'s drain stamps**, this core's alone. The first
    // drain after a commit parked stamps its start under the next epoch; a
    // drain with no commit parked since the last stamps nothing and reads no
    // clock. Commits become durable in LSN order, so no session parks twice
    // inside another's wait and the epochs a wait spans are at most the
    // sessions parked on this core beside it: a core with more than
    // `kDrainEpochs` of them loses the oldest stamps (`unattributed`).
    static constexpr std::uint64_t kDrainEpochs = 256;
    std::array<sched::MonoTimeNs, kDrainEpochs> drain_began_ns_{};
    std::uint64_t drain_epoch_ = 0;
    bool commit_parked_since_drain_ = false;
    // The end of the sync that released the last commit booked: a new one
    // is one more releasing sync (`CommitSpanTotals::releasing_syncs`).
    sched::MonoTimeNs last_releasing_sync_end_ns_ = 0;

    // Atomic: `RecycleBelow` runs on whichever core published, and a failed
    // detach counts here from that core's thread.
    std::atomic<std::uint64_t> recycle_failures_{0};
    Logger* log_ = nullptr;
};

}  // namespace kds::wal
