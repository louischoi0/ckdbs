#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/page_store.hpp"

namespace kds::txn {
class TransactionManager;
}
namespace kds::wal {
class WalManager;
}
namespace kds::sched {
class UnitStamps;
}

// **The engine's retire of a delete-marked row** (KEY-AA-001-S3;
// `docs/spec/heap-and-tuple.md` §4.1e; the proof's RT1 to RT6,
// `instructions/v3.6.0/key-aa-001-s1-proof.md` §2).
//
// A tombstone is retired, and its own cells' spilled values released, only
// when its deleter is not in flight and is resolved for every reader (RT1),
// re-verified under the page's exclusive hold as the tombstone that deleter
// stamped (RT2), the slot retired and its `SLOT_RETIRE` appended at
// `wal::kNoTxnId` under that hold before any value is released with
// `VARHEAP_RELEASE` after it (RT3) - **retire first, release second, never
// the reverse** (`[quiet-wrong]`, `purge_key.hpp`). Every retirer holds the
// relation's `IX` (RT4), which a fenced build's `X` excludes, and writes
// nothing else: no undo record, no trail entry, no index or Cabin write
// (RT5).
//
// Three retirers on a btree:
//
//   - **the driver** (`RetireLeafTombstones` under
//     `CommandDispatcher::StepTombstoneRetire`): core 0's `system` tick, one
//     relation a step, the leaves a `DELETE` noted (`RetireQueue`);
//   - **an `INSERT` at a full leaf** (`btree::TombstoneJudge`, RT6): the
//     leaf's resolved tombstones are dropped by the compaction that takes
//     the place of a split, whose page image is their record;
//   - **an `INSERT` naming a deleted key** whose tombstone already passes
//     RT1: retired under the hold the descent handed back, and the row is
//     then placed as a plain insert, so no value of it is owed.
//
// A heap's tombstones are its slot release's (`heap_release.hpp`), by the
// same rules.
//
// Concurrency: `RetireQueue` is the instance's, under its own mutex, written
// by every core's `DELETE` and read by core 0's step. Nothing in it is
// authoritative - a note names where to look, and every slot is judged again
// on its page - so a note lost (a restart, a full queue, a split that moved a
// tombstone off its noted leaf) costs that tombstone its unasked retire until
// an `INSERT` fills its leaf or names its key, never an answer. A note a
// `DELETE` adds while its leaf is being visited is not struck by that visit:
// the visit's scan may have passed before the row was marked.

namespace kds::exec {

// RT1, the one judgment every retirer makes: `deleter` is not in flight - a
// rollback under way included - and is resolved for every reader.
bool DeleterRetirable(const txn::TransactionManager& txns, std::uint64_t deleter);

// One tombstone the caller holds exclusive and has verified (RT2): its
// spill references read off the held page before anything is written, the
// slot retired, `SLOT_RETIRE` appended at `kNoTxnId`, and only then the
// references added to `spills` - a refusal adds none. A cell that cannot be
// read refuses with the page untouched.
Status RetireHeldTombstone(storage::PageStore& store, wal::WalManager* wal,
                           const catalog::TableAccess& access, heap::PageView& page,
                           PageId page_id, std::uint16_t slot, std::vector<SpillRef>& spills);

// RT3's second half, after the hold: each value a retired tombstone named,
// in drain mode (`eviction.md` §3.3), so it may wait on the log.
// A value that fails leaks, as a crash between the two records leaks it
// (BH-R7), and the others go; the first failure, a value that does not
// exist among them, is the caller's to report. The retire stands. The
// superseded values' driver releases through it too (`txn/owed_values.hpp`).
Status ReleaseRetiredSpills(storage::PageStore& store, wal::WalManager* wal,
                            std::span<const SpillRef> spills);

// **Where the driver looks** (proof §2.2, the census's §6 queue): the keys
// `DELETE`s noted, by relation. A statement notes one key a leaf it deleted
// on; the step visits that key's leaf whole and then strikes every note
// inside the keys the leaf held, so a leaf is visited once however many of
// its rows were deleted. A leaf that still holds a tombstone no reader has
// passed keeps one note, due again `kRetrySteps` later.
class RetireQueue {
public:
    // The most notes kept: 2^18, about 12 MiB of map nodes. A note past it
    // is dropped and counted.
    static constexpr std::size_t kMaxNotes = std::size_t{1} << 18;
    // How many steps a leaf that could not be emptied waits: 20 steps of the
    // 50 ms tick, 1 s.
    static constexpr std::uint64_t kRetrySteps = 20;

    struct Note {
        std::uint64_t oid = 0;
        std::uint64_t key = 0;
    };
    struct Counters {
        std::uint64_t noted = 0;    // notes taken in, cumulative
        std::uint64_t dropped = 0;  // notes a full queue refused, cumulative
        std::uint64_t pending = 0;  // notes held now
        // **The unlinked leaves** (BTREE-AB-001 F3): unlinked since the
        // instance started; held now, awaiting the grace; freed since the
        // instance started; and how long ago the oldest held one was put
        // on the list, in ms (0 when none is held).
        std::uint64_t leaves_unlinked = 0;
        std::uint64_t pending_leaves = 0;
        std::uint64_t leaves_freed = 0;
        std::uint64_t oldest_pending_age_ms = 0;
    };
    // **An unlinked leaf awaiting its free** (BTREE-AB-001 F3, U5): its page,
    // its relation, the LSN of its `BTREE_UNLINK` and its stamp `s_L`
    // (`sched/unit_stamps.hpp`), read under the unlink's holds. Freed by
    // `FreePendingLeaves` after the grace (Q5 (a')). A stamp of 0 is a leaf
    // the mount found pending, past gates 1 and 2 since no task or
    // transaction outlives a mount; an oid of 0 is one the mount has not yet
    // read the owner of. An entry a restart loses (a checkpoint's list cut
    // short) is a page left allocated and unreachable, which the volume
    // census counts (`sys.volume_census`) and no answer reads.
    struct PendingLeaf {
        std::uint64_t oid = 0;
        PageId page = kInvalidPageId;
        std::uint64_t unlink_lsn = 0;
        std::uint64_t stamp = 0;
        std::uint64_t pended_ns = 0;  // steady clock, for the oldest age
        // Taken by a dropped relation's reclaim, which frees the page: the
        // list's free never frees it, and drops it once it is gone.
        bool claimed = false;
        // The append point read once gates 1 and 2 had passed (gate 5): every
        // transaction they waited for ended below it. 0: not passed yet.
        std::uint64_t ended_lsn = 0;
    };

    // Any core: `key`'s row on relation `oid` was delete-marked.
    void Add(std::uint64_t oid, std::uint64_t key);

    // The driver's, core 0 alone. `BeginStep` opens a step; `Take` hands
    // out a note that is due - of `only` where given, else of the relation
    // after the one served last - and forgets it; `Settle` strikes every
    // note of `oid` inside `[lo, hi]`, the keys the visited leaf held, that
    // was added before the last `Take`, and with `again` keeps one at `lo`
    // for a later step.
    void BeginStep();
    std::optional<Note> Take(std::optional<std::uint64_t> only = std::nullopt);
    void Settle(std::uint64_t oid, std::uint64_t lo, std::uint64_t hi, bool again);
    // A note whose relation could not be visited this step.
    void Defer(const Note& note);
    // A relation gone: its notes name nothing.
    void Forget(std::uint64_t oid);

    Counters counters() const;

    // The driver's, core 0 alone: an unlinked leaf goes on the pending list
    // (`unlinked` false for one the mount found, not counted as unlinked).
    // A page already listed is replaced: the newest unlink of a page is
    // the one its free is owed for.
    void Pend(PendingLeaf leaf, bool unlinked = true);
    std::vector<PendingLeaf> PendingLeaves() const;
    // The pages of `oid` on the list; with `claim`, claimed: a dropped relation's reclaim
    // frees them with the rest of its tree (`page_reclaim.cpp`), so the
    // list's free must not, or a page the reclaim planned could be freed,
    // reused and then freed again under its next owner. The entries stay
    // listed (a checkpoint still names them) until the free finds each page
    // gone or another owner's. A walk that frees nothing does not claim.
    std::vector<PageId> PagesOf(std::uint64_t oid, bool claim);
    // `FreePendingLeaves`' end, core 0 alone: the list `PendingLeaves` gave
    // it, replaced by what is still owed. It stays listed while it is worked,
    // for a peer's checkpoint reads it for its begin record. Every pend and
    // claim is core 0's tick's too, with no suspension between the read and
    // this, so none is lost.
    void ReplacePending(std::vector<PendingLeaf> owed, std::uint64_t freed);

private:
    struct Due {
        std::uint64_t step = 0;  // the step the note is due at
        std::uint64_t seq = 0;   // `seq_` when a `DELETE` last added it; 0 for a note kept
    };
    struct Relation {
        std::map<std::uint64_t, Due> due;  // by key
        std::uint64_t cursor = 0;          // the key after the one served last
    };
    std::optional<Note> TakeOf(std::uint64_t oid, Relation& rel);
    // A note due `kRetrySteps` from now, never refused for room: it replaces
    // one a `Take` handed out. `mu_` held.
    void Keep(std::uint64_t oid, std::uint64_t key);

    mutable std::mutex mu_;
    std::map<std::uint64_t, Relation> relations_;
    std::uint64_t last_oid_ = 0;
    std::uint64_t step_ = 0;
    std::uint64_t seq_ = 0;        // `Add` calls so far
    std::uint64_t taken_seq_ = 0;  // `seq_` at the last `Take`
    std::size_t pending_ = 0;
    std::uint64_t noted_ = 0;
    std::uint64_t dropped_ = 0;
    std::vector<PendingLeaf> pending_leaves_;
    std::uint64_t leaves_unlinked_ = 0;
    std::uint64_t leaves_freed_ = 0;
};

// What one leaf's visit did.
struct LeafRetire {
    std::uint32_t retired = 0;
    // A tombstone was left: its deleter in flight, or not yet resolved for
    // every reader.
    bool again = false;
    // The keys the leaf held, `key` included: what `RetireQueue::Settle`
    // strikes.
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
    // The leaf visited, and whether it held no keyed slot when the visit
    // let it go: what the unlink is asked of (BTREE-AB-001 F3).
    PageId leaf = kInvalidPageId;
    bool emptied = false;
};

// **The driver's visit** (RT1 to RT3, RT5): the btree leaf that holds `key`,
// or would. Its delete-marked slots are judged under a shared hold; where
// one passes, the leaf is taken exclusive and every slot still delete-marked
// by a judged deleter is retired, the values released after the hold. A
// leaf with nothing to retire is never taken exclusive. The caller holds the
// relation's `IX` (RT4). `between`, a test's and empty otherwise, runs after
// the shared hold is dropped and before the exclusive one is taken - the
// window RT2 answers.
StatusOr<LeafRetire> RetireLeafTombstones(storage::PageStore& store, wal::WalManager* wal,
                                          const txn::TransactionManager& txns,
                                          const catalog::TableAccess& access, std::uint64_t key,
                                          const std::function<void()>& between = {});

// **The unlink of a leaf the visit left with no keyed slot** (BTREE-AB-001
// F3, `unlink_emptied_leaves`; the proof's U1 to U5): `btree::BtreeUnlinkLeaf`
// under the relation's `IX` the caller holds, its three pages logged as one
// `BTREE_UNLINK` under the holds, and the leaf put on `queue`'s pending
// list. Answers whether the leaf was unlinked; an abandoned unlink writes
// nothing. The caller holds no page of the tree.
//
// `stamps` gives the leaf its `s_L` (`sched/unit_stamps.hpp`), advanced
// under the three holds; null leaves the entry at a stamp no published
// word reaches, so it is never freed (a fixture with no stamps).
StatusOr<bool> UnlinkEmptiedLeaf(storage::PageStore& store, wal::WalManager* wal,
                                 const catalog::TableAccess& access, PageId leaf,
                                 RetireQueue& queue, sched::UnitStamps* stamps);

// **The grace and the free** (BTREE-AB-001 Q5 (a'), the S2 proof's §5 gates
// 1 to 4, and gate 5), core 0's: each pending leaf is handed to `PageStore::FreePage`
// once (1, 2) `stamps` shows every task and transaction begun before its
// unlink ended, (4) its page still reads as a removed btree leaf of its
// relation - asked by a read that a clear id refuses `NotFound`, which is a
// free already done - and (3) `durable_redo_start` is above the page's
// `page_lsn` read then. An entry whose page is free or is no longer its
// removed leaf is dropped; one a gate holds, or a deferred free, stays.
// `durable_redo_start` is the reclaim's bound (an open backup's start
// included). **(5) the log is durable to the append point read after gates 1
// and 2 passed**: they ask whether a transaction ended, and one whose
// terminal record a crash loses is a loser again, whose undo re-finds its row
// from this very page (`txn/recovery_undo.cpp`). A free writes no record, so
// it could outlive that terminal record. `wal` null asks no gate 5. Answers
// the pages freed.
struct LeafFrees {
    std::uint64_t freed = 0;
    std::uint64_t dropped = 0;  // already free, or no longer this leaf
};
StatusOr<LeafFrees> FreePendingLeaves(storage::PageStore& store, RetireQueue& queue,
                                      const sched::UnitStamps* stamps,
                                      std::uint64_t durable_redo_start,
                                      const wal::WalManager* wal);

}  // namespace kds::exec
