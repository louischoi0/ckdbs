#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "kds/sched/checkpoint_census.hpp"
#include "kds/base/log.hpp"
#include "kds/base/status.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

// Fuzzy checkpointing (wal.md section 11), run as a `system`-group task
// per core since BI-S2: the cadence submits `RunTask`, which takes one call
// per poll and parks for every wait on the log or the data file (BI-R1,
// BI-R2); `RunToCompletion` stays for the synchronous callers.
//
// What a checkpoint buys is bounded recovery: it moves the **redo start**
// forward so restart does not have to replay the whole log. It does not
// quiesce anything - "fuzzy" means transactions keep running and pages
// keep being dirtied while it works, which is why the redo start comes
// from the dirty table snapshotted at CHECKPOINT_BEGIN rather than from
// where the checkpoint finished.
//
// ---- The sequence, and why the order is the whole thing ----------------
//
//   1. CHECKPOINT_BEGIN, carrying the active-transaction table and the
//      dirty-page table `{page_id -> recLSN}` (payload.hpp). Recovery's
//      analysis phase starts from exactly these two tables.
//   2. Flush every page in that snapshot, through the pool's flush path so
//      each one goes out under the WAL gate (wal.md section 8-1). Paced:
//      Step() flushes a bounded batch, so a checkpoint spreads across
//      reactor iterations instead of blocking the foreground for its whole
//      duration.
//   3. CHECKPOINT_END carrying the redo start, and only then - after the
//      end record is durable - publish the anchor. That is wal.md section
//      8-3's checkpoint honesty: the anchor must never point past work
//      that is not on disk, because recovery trusts it and will not look
//      before it.
//
// A crash anywhere in the middle costs nothing but the work: the previous
// anchor is still valid, and recovery replays from there.
//
// ---- Redo start --------------------------------------------------------
//
// A run task's bounded landing: the write cut - the lowest recLSN the run
// left, or its CHECKPOINT_BEGIN LSN where it left none - lowered to the
// other cores' terms, because its publish wrote every page logged below the
// cut (`BoundedAnchorRecord`). Any other landing, and the CHECKPOINT_END
// payload: min(recLSN) over the snapshot, and the CHECKPOINT_BEGIN LSN when
// the snapshot has no logged pages in it. Both are safe for pages dirtied
// *after* BEGIN, whose recLSNs are all greater than the BEGIN LSN by
// construction. Zero recLSNs (pages created but never logged - page_mgr's
// `DirtyPage::rec_lsn` documents them) are skipped, not min()ed in: zero
// means "nothing to replay", and treating it as an LSN would pin the redo
// start to the head of the log forever.
//
// ---- What is injected, and why -----------------------------------------
//
// The live set, the pages and the anchor come from seams, so this file
// depends on neither the transaction layer nor the storage layer nor the
// superblock: `txn::TransactionManager` is the ActiveTransactions,
// `server::SuperBlockCheckpointAnchor` the anchor, and the storage
// targets (`BufferPoolCheckpointTarget`, `PageStoreCheckpointTarget`) the
// CheckpointTarget.

namespace kds::wal {

// The live transaction set at the moment of the snapshot
// (`txn::TransactionManager`).
class ActiveTransactions {
public:
    virtual ~ActiveTransactions() = default;
    // Each live transaction and the head of its undo chain (RV10,
    // `payload.hpp`'s CheckpointActiveTxn). The head is what makes a
    // checkpoint enough for recovery's undo phase: without it, a loser's
    // writes are only findable in the WAL inside the replay range, which
    // does not always contain them.
    virtual std::vector<CheckpointActiveTxn> Snapshot() const = 0;
};

// No transactions, for a core that is only replaying or only doing
// unlogged work. Not a stub for a missing implementation - an empty active
// set is a correct answer, and recovery handles it.
class NoActiveTransactions final : public ActiveTransactions {
public:
    std::vector<CheckpointActiveTxn> Snapshot() const override { return {}; }
};

// One Bound Cabin's group headers, as the checkpointer asks for them (AS6a,
// RC07). A WAL-layer shape rather than `exec::BoundCabin`'s own, for the reason
// `CheckpointTarget` is a seam: this file must not depend on the assertion
// engine, and the assertion registry is what converts.
// One group as the seam hands it over. The key is **owned** rather than a span,
// so no implementation has to keep a parallel buffer alive across the call;
// the checkpointer views into these when it encodes.
struct AssertionSnapshotGroup {
    std::uint32_t group_id = 0;
    std::int64_t count = 0;
    std::int64_t sum = 0;
    std::string key;
};

// One reservation an undecided transaction holds as the snapshot is taken
// (`ASSERT_PENDING`, CL-R1): counted in a header above, owned by `txn_id`.
struct AssertionPendingReservation {
    std::uint64_t txn_id = 0;
    PageId page_id = kInvalidPageId;
    std::uint16_t index = 0;
    std::int64_t delta = 0;
    bool departure = false;
    std::string key;
};

struct AssertionCabinSnapshot {
    std::uint64_t assertion_id = 0;
    std::vector<AssertionSnapshotGroup> groups;
    // Empty on a create's base. A checkpoint's carries what its headers count
    // for transactions not yet decided, written as `ASSERT_PENDING` right
    // after the run.
    std::vector<AssertionPendingReservation> pending;
};

// Writes one cabin's group headers as `ASSERT_SNAPSHOT` records, chunked so no
// record outgrows `wal.shared_record_payload_bytes()` (`payload.hpp`). A cabin no run
// can carry - a group larger than a record, or more than
// `kMaxAssertSnapshotChunks` chunks - is refused `NotImplemented` before any
// chunk is written (`AssertionSnapshotFits`).
//
// **Two callers, and the second is why this is not private to the
// checkpointer.** A checkpoint writes every live cabin's base; `CREATE
// ASSERTION` writes the new cabin's base at its publish. Without that second
// call an assertion created after the last checkpoint has no base in any
// range - the mount cannot recover it, so it stays out of the registry, so the
// completion checkpoint (which snapshots the registry) cannot give it one
// either. `enforcing=0` would be **permanent** until DROP + CREATE, and with a
// long `checkpoint_interval_ms` that is every new assertion.
//
// A cabin with no groups still gets one record: it says "this assertion existed
// and had nothing", which is what lets a loader tell an empty cabin from an
// absent base - and those must not read alike, because the second means the
// fold has nothing to fold onto.
Status LogAssertionSnapshot(WalManager& wal, const AssertionCabinSnapshot& cabin);

// Whether one run of records of `record_budget` payload bytes can carry
// `cabin`: `LogAssertionSnapshot`'s refusals, without writing anything
// (AZ-S3). The registry asks it inside a checkpoint's hold.
Status AssertionSnapshotFits(const AssertionCabinSnapshot& cabin, std::size_t record_budget);

using SnapshotVisitor = std::function<Status(const std::vector<AssertionCabinSnapshot>&)>;

// Where the checkpoint gets those snapshots. Implemented by whoever owns the
// live assertions; absent (null) on a core that has none, in which case a
// checkpoint writes no ASSERT_SNAPSHOT records at all and costs nothing.
//
// **Why the checkpoint is the right place.** The snapshot is the base assertion
// replay folds onto, so it has to sit at a point recovery can find and ahead of
// every record folded onto it. The checkpoint is already both: the anchor names
// it, and `CHECKPOINT_BEGIN` is where the active-transaction table is taken for
// the same reason.
class AssertionSnapshotSource {
public:
    virtual ~AssertionSnapshotSource() = default;

    // One entry per live assertion, handed to `visit` with the directories
    // held still until it returns. `visit` appends the `ASSERT_SNAPSHOT`
    // records, and a snapshot is a base only if no `ASSERT_*` record lands
    // between the headers it carries and its own LSN - so the instance's
    // registry, which every core reserves into, holds its latch across the
    // call (AT-S5d, `exec/assertion_check.hpp`).
    //
    // `record_budget` is the checkpoint's `shared_record_payload_bytes()`. A cabin
    // no run of that budget can carry is the source's to deal with before
    // `visit` (AZ-S3): the registry fails it closed rather than failing the
    // checkpoint.
    virtual Status VisitSnapshots(std::size_t record_budget, const SnapshotVisitor& visit) = 0;

    // **Whether any assertion is declared** (WAL-AI-001, census A1): asked
    // by every core's run once its `CHECKPOINT_BEGIN` is appended. While one
    // is, the landing keeps the fold, because the snapshot run is core 0's
    // alone. True by default: a source that cannot answer keeps the fold.
    virtual bool AnyDeclared() const { return true; }
};

// **A dirty table taken in slices** (DZ-S1): the run task advances it one
// slice a poll and yields between, so the walk DZ-S0 measured at 28-73 ms on
// the reactor at 1 Mi dirty frames is never one hold. `Advance` does one
// bounded piece and answers true once `Table()` is whole: sorted by page,
// one entry a page with its lowest non-zero recLSN. Holds no latch, pin or
// claim between two calls. The storage target's is
// `storage::DirtyTableCollector`.
class DirtyCollection {
public:
    virtual ~DirtyCollection() = default;
    virtual bool Advance() = 0;
    virtual std::vector<CheckpointDirtyPage>& Table() = 0;
};

// What a collection is for: the start's table (`DirtyTable`'s, recLSNs and
// all) or the publish's pages (`DirtyPages`', recLSNs unread).
enum class DirtyCollectionFor : std::uint8_t { kStart, kPublish };

// The pages a checkpoint has to get on disk, and the way to do it. The
// storage layer implements it (`storage/page_store_checkpoint_target.hpp`,
// `storage/page_mgr/checkpoint_target.hpp`); the seam lets the crash tests
// drive a scripted one.
class CheckpointTarget {
public:
    virtual ~CheckpointTarget() = default;

    // {page_id -> recLSN} over everything dirty right now.
    virtual std::vector<CheckpointDirtyPage> DirtyTable() const = 0;

    // Writes these pages back under the WAL gate. Ids that are no longer
    // dirty or no longer resident are not an error - something else may
    // have flushed them since the snapshot.
    virtual Status FlushPages(std::span<const PageId> page_ids) = 0;

    // ---- The run task's halves of `FlushPages` (BI-S3, BI-S4) -----------
    //
    // `WritePages` writes and does not sync, returning the pages written;
    // with `defer`, where the log is not yet durable past a page's record
    // the LSN goes to `*defer` and nothing from that page on is written
    // (BI-Q4 (a)). `RequestSync` asks for a sync of everything written so
    // far and returns a ticket, 0 for nothing to wait on; `SyncDone` and
    // `SyncResult` answer it. The defaults keep a scripted target whole: its
    // `FlushPages` is the write and the sync, it never defers, and it hands
    // out no ticket.
    virtual StatusOr<std::size_t> WritePages(std::span<const PageId> page_ids, Lsn* /*defer*/) {
        if (Status s = FlushPages(page_ids); !s.ok()) return s;
        return std::size_t{0};
    }
    virtual std::uint64_t RequestSync() { return 0; }
    // **A step's ask** (WAL-AF-001-S2, BI-Q13): that what the run has
    // written be pushed toward the device now, so the publish's sync does
    // not inherit a run's worth of writeback. No ticket and no answer:
    // nothing durable rests on it (`storage/data_syncer.hpp`). A scripted
    // target has nothing to push.
    virtual void RequestBacklogSync() {}
    virtual bool SyncDone(std::uint64_t /*ticket*/) { return true; }
    virtual Status SyncResult(std::uint64_t /*ticket*/) { return Status::OK(); }

    // ---- The run task's writes, off its reactor (DZ-S2) ------------------
    //
    // `WritePages` in halves: `StageWrite` takes the gate, the claims and
    // the copies on the calling thread and hands the device writes to
    // another, the task parks until `Done`, and `Finish` answers the pages
    // written or the write's failure. `defer` is `WritePages`'. DZ-S0
    // measured a step's writes on the reactor at up to 1.26 s at 1 Mi dirty
    // frames, all of it the kernel's writeback throttle. The default writes
    // at `StageWrite`, done at once: a scripted target's.
    class StagedPages {
    public:
        virtual ~StagedPages() = default;
        virtual bool Done() const = 0;
        // After `Done`, on the thread that staged it.
        virtual StatusOr<std::size_t> Finish() = 0;
    };
    virtual StatusOr<std::shared_ptr<StagedPages>> StageWrite(std::span<const PageId> page_ids,
                                                               Lsn* defer);

    // The paced publish (BI-Q5 (a)): every page dirty now - of which the
    // task writes those its anchor needs (WAL-AF-001-S4) - for the task to
    // write in batches, and the maps after all of them, in two halves the
    // task parks between on the ticket the first answers (`page.md`
    // section 5, the map write order). A scripted target has neither.
    virtual std::vector<PageId> DirtyPages() { return {}; }
    // **Tried with `busy`** (DZ-Q6 (a)): a busy map write barrier - a
    // blocking flush holding it across a data-file `fsync` - sets `*busy`
    // and writes nothing, and the task parks and tries again; null blocks.
    // The defaults write nothing and are never busy.
    virtual StatusOr<std::uint64_t> WriteHeaderlessMaps(bool* busy) {
        if (busy != nullptr) *busy = false;
        return std::uint64_t{0};
    }
    virtual Status WriteFreeMaps(bool* busy) {
        if (busy != nullptr) *busy = false;
        return Status::OK();
    }

    // Either table in slices (DZ-S1). The default is one slice: `DirtyTable`
    // or `DirtyPages` whole, at the first `Advance` - a scripted target's.
    virtual std::unique_ptr<DirtyCollection> CollectDirty(DirtyCollectionFor use);
};

// What a completed checkpoint publishes. `redo_start_lsn` is where
// recovery begins; the other two are what wal.md section 14-3 asks the
// superblock to anchor per core.
struct CheckpointAnchorRecord {
    std::uint32_t core_id = 0;
    Lsn checkpoint_lsn = 0;   // the CHECKPOINT_BEGIN record
    Lsn redo_start_lsn = 0;
    Lsn durable_lsn = 0;      // stream's durable end when the anchor was published
    // Segment holding redo_start_lsn. Derivable from the LSN and the
    // segment size (a format constant, wal.md section 4.1), and recorded so
    // the anchor names the file recovery must open before it has a device.
    std::uint64_t segment_no = 0;
    // **Memory only** (WAL-AI-001): `redo_start_lsn` already takes in every
    // core's term (`CheckpointAnchor::CoresBound`), so the landing is this
    // record and not the fold. Never encoded.
    bool cores_bounded = false;
};

// What a run task's commit did with the recycle its landing owed (C1c,
// `workorder-cz-checkpoint-roll-wait.md` §8.4).
enum class RecycleOutcome : std::uint8_t {
    kNone,     // no recycle was owed: the durable redo start did not advance
    kDone,     // detached, by the tried entry
    kSkipped,  // the stream latch was busy; the next advance covers it
    kBlocked,  // the bound on skips in a row was reached: the blocking detach
};

class CheckpointAnchor {
public:
    virtual ~CheckpointAnchor() = default;
    // Called only after CHECKPOINT_END is durable (wal.md section 8-3).
    virtual Status Publish(const CheckpointAnchorRecord& anchor) = 0;

    // **The publish in halves, for the run task** (BI-Q5 (a)). `Encode`
    // records `anchor` and dirties the page that carries it, with no I/O,
    // and names that page (`kInvalidPageId`: none to write); the task writes
    // and syncs it, parked, and then `Commit`s what follows a synced
    // publish. The default is `Publish` whole, for an anchor with no page.
    virtual StatusOr<PageId> Encode(const CheckpointAnchorRecord& anchor) {
        if (Status s = Publish(anchor); !s.ok()) return s;
        return kInvalidPageId;
    }
    // The run task's commit asks for the recycle it owes with the stream's
    // tried detach (CZ-S3, C1c): a busy latch skips it, and the anchor bounds
    // the skips in a row. An anchor with no recycler owes none.
    virtual RecycleOutcome Commit() { return RecycleOutcome::kNone; }

    // ---- WAL-AI-001: the log kept is what recovery needs -------------------
    //
    // The argument is `server/superblock_checkpoint_anchor.hpp`'s.
    //
    // **Each core's transaction word** `W_c`, stored by its
    // `TransactionManager` alone (`SetLogFloor`): a lower bound on every
    // record of a transaction the core has not ended and on every record it
    // appends from then on. Null where the anchor keeps no words.
    virtual std::atomic<Lsn>* TxnFloorSlot(std::uint32_t /*core*/) noexcept { return nullptr; }
    // **The cores' bound** for a run of `publishing_core`: the lowest, over
    // every other core `c`, of `max(B_c, W_c)`, `B_c` the begin record of
    // `c`'s latest published run. `kNoLsn` while any core has not published
    // (the warm-up) or where the anchor keeps no words.
    virtual Lsn CoresBound(std::uint32_t /*publishing_core*/) const { return kNoLsn; }
};

// Holds the last anchor in memory. Correct only for a process that never
// restarts - the tests' anchor; the server's is `SuperBlockCheckpointAnchor`.
class InMemoryCheckpointAnchor final : public CheckpointAnchor {
public:
    Status Publish(const CheckpointAnchorRecord& anchor) override {
        anchor_ = anchor;
        ++publishes_;
        return Status::OK();
    }

    const CheckpointAnchorRecord& anchor() const noexcept { return anchor_; }
    std::uint64_t publishes() const noexcept { return publishes_; }

private:
    CheckpointAnchorRecord anchor_{};
    std::uint64_t publishes_ = 0;
};

// **At most one checkpoint runs in the instance** (AT-S8). Every core keeps
// its own checkpointer, because each core's active-transaction table is its
// own and unlatched and recovery needs every live transaction's undo head in
// some `CHECKPOINT_BEGIN` inside the replay range; what the instance shares
// is the pool they all walk and the anchor they all publish into. So the run
// is the instance's and the table is the core's: a cadence tick that finds
// another core's checkpoint running skips, and its next tick tries again.
// A skip costs a later redo start for that core's contribution to the fold,
// never an answer. The instance owns one; a fixture that builds none runs
// ungated.
//
// **The gate rotates since BI-S2** (BI-Q7 (a)). A first-come gate let the
// same cores win every period once a run outlasted `period / cores`: the
// stagger of the time put one tick per slot, a long run swallowed the next
// core's tick, and those cores skipped for good while the fold held their
// old anchors and `D` stopped. A cadence attempt names its core and the
// time; the gate admits it only if, among the cores that asked recently
// (two periods since DH, below), it is the one whose last *entry* is oldest. Keyed on entry rather than completion,
// so a core whose runs fail does not hold the rest back; and on recent asks,
// so a core that stopped asking does not either. An attempt that names no
// core - shutdown's, mount's, a test's - is first-come, as before.
//
// **The cadence is the instance's since DH** (DH-Q10 (a)): a rotated gate
// admits one cadence run a period, whichever core's turn it is, so the pool
// is written back as often at eight cores as at one - every copy of a page
// is an image its next write owes (wal.md section 10), and a per-core
// cadence copied the hot set `cores` times a period. Two rules make it so.
// Every core ticks in phase (`core_runtime.cpp`), so each period every core
// asks within the start-up skew of the others, and "recent" is two periods:
// a tick that fires a little late must not read the others as cores that
// stopped asking, or it would take a turn owed to one of them. And a cadence
// attempt
// is refused inside half a period of the last one admitted
// (`kSpacingDivisor`), so the next core in turn, asking after a run shorter
// than the skew has already ended, waits for its own period.
//
// What a core's rarer run costs is the age of its contribution to the fold
// (`superblock_checkpoint_anchor.hpp`): up to `cores` periods, and one more
// per turn it loses to a run in progress. The replay range is that and the
// age of the oldest page dirty at that run, about a period more. That is
// what a crash replays and what the log keeps, never an answer - recovery
// finds every core's `CHECKPOINT_BEGIN` above the fold at any age.
//
// **A cadence period with little log is not taken** (WAL-AG-001; the rule,
// its bounds and why the mark is per core: wal.md section 11, "A period not
// taken"). The test sits after the turn and before `running_`, so the core
// in turn keeps its turn (Q5 (a)); it reads a few relaxed words and takes no
// latch (R5). `marks_[c]` is written and read on core `c`'s thread, under the
// run's hold; `newest_mark_`, `newest_mark_at_` and `data_floor_` are read by
// every core, and a mismatched pair costs a forced run one ask early or late,
// never an answer: a skip is the absence of a run (R2 `[quiet-wrong]`).
class CheckpointGate {
public:
    static constexpr std::uint32_t kAnyCore = ~std::uint32_t{0};
    static constexpr std::uint32_t kCores = CheckpointCensus::kSlots;
    // An attempt that reads no append point: the idle test does not apply.
    static constexpr std::uint64_t kNoAppended = ~std::uint64_t{0};

private:
    enum class Answer : std::uint8_t { kEntered, kRefused, kIdle };

public:
    // One attempt at the run, released at scope end if it was taken. A null
    // gate always enters. Acquire on entry, so a run that follows another
    // sees every write-back the previous one made.
    class Hold {
    public:
        explicit Hold(CheckpointGate* gate) noexcept : Hold(gate, kAnyCore, 0) {}
        // A cadence attempt by `core` at `now`, rotated when the gate is;
        // `appended` is the log's append point for the idle test, which an
        // attempt naming none is never refused by.
        // `by_volume`: the attempt is asked for by the log accumulated
        // (`SetVolumeAsk`), not by the clock.
        Hold(CheckpointGate* gate, std::uint32_t core, std::uint64_t now,
             std::uint64_t appended = kNoAppended, bool by_volume = false) noexcept
            : gate_(gate),
              answer_(gate == nullptr ? Answer::kEntered
                                      : gate->TryEnter(core, now, appended, by_volume)) {}
        ~Hold() {
            if (entered() && gate_ != nullptr) {
                gate_->running_.store(false, std::memory_order_release);
            }
        }
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;

        bool entered() const noexcept { return answer_ == Answer::kEntered; }
        // Refused because the core's log since its mark is within the
        // threshold, not because another run or turn held the gate.
        bool idle() const noexcept { return answer_ == Answer::kIdle; }

    private:
        CheckpointGate* gate_;
        Answer answer_;
    };

    // Rotates the cadence's attempts and spaces them one to a `period_ns`;
    // 0, the default, leaves the gate first-come. Set once, before any
    // reactor runs.
    void SetRotation(std::uint64_t period_ns) noexcept { period_ns_ = period_ns; }

    // **The idle test** (WAL-AG-001 R1, R6): a cadence attempt whose core's
    // log since its mark is at most `percent` of `base_bytes` is not taken;
    // `period_ns` is the cadence's, for the time bound. `percent` 0 leaves
    // the test off and every period taken, as before the setting. The base
    // is the server's checkpoint threshold in bytes (WAL-AH-001: a share of
    // `max_wal_size`, never of a segment). Set once, before any reactor runs.
    void SetIdleSkip(std::uint32_t percent, std::uint64_t base_bytes,
                     std::uint64_t period_ns) noexcept {
        if (percent == 0) return;
        idle_skip_bytes_ = base_bytes / 100 * percent;
        idle_period_ns_ = period_ns;
        idle_skip_on_ = true;
    }

    // **The volume ask** (WAL-AH-001): a run is due once the log appended
    // since the newest cadence publish - or since `appended`, the append
    // point when this is set, while no run has published - reaches
    // `threshold_bytes`. 0, the default, leaves the ask off. The clock's
    // attempts are untouched: a run comes by whichever asks first. Set once,
    // before any reactor runs.
    void SetVolumeAsk(std::uint64_t threshold_bytes, std::uint64_t appended) noexcept {
        volume_bytes_ = threshold_bytes;
        volume_from_ = appended + 1;
    }
    std::uint64_t volume_bytes() const noexcept { return volume_bytes_; }

    // **The log since the instance's last cadence publish**: the append
    // point less the newest mark, or less `SetVolumeAsk`'s append point
    // before any mark; 0 where neither is set. What one more run reduces,
    // and what the volume ask reads.
    std::uint64_t LogSinceNewestMark(std::uint64_t appended) const noexcept {
        return Since(appended,
                     std::max(newest_mark_.load(std::memory_order_relaxed), volume_from_));
    }

    // **How much log a cadence run entering at `appended` may leave pages
    // waiting in**: the threshold, so what a restart replays stays within the
    // size the instance states for it; 0, every page written, where the
    // threshold is off or the log since the newest mark is within the idle
    // test's. `Mark`'s `left` forces the run that lands them on an instance
    // gone quiet.
    std::uint64_t LeaveBytes(std::uint64_t appended) const noexcept {
        return LogSinceNewestMark(appended) > idle_skip_bytes_ ? volume_bytes_ : 0;
    }

    // Whether a tick should ask for a run by volume: the threshold is
    // reached and no run holds the gate. A few relaxed words and no latch;
    // a stale answer costs one ask refused at the gate or made a tick late.
    // An ask that finds a run in flight is not queued: the next tick asks.
    bool VolumeDue(std::uint64_t appended) const noexcept {
        return volume_bytes_ != 0 && !running_.load(std::memory_order_relaxed) &&
               LogSinceNewestMark(appended) >= volume_bytes_;
    }
    // **The periods a moved log is left without a run** (Q3 (b')): four, a
    // minute at the default cadence - the restore-to-a-time resolution a
    // trickle reads, against one period with the skip off; a run in four
    // periods is the saving a trickle keeps. A constant, not a setting (R6).
    static constexpr std::uint64_t kIdleSkipMaxPeriods = 4;

    // **`core`'s cadence run published** with the log appended to
    // `appended` (R1): its next attempts measure from here. Called after the
    // anchor is published, never at a submit, so a run that failed or was
    // abandoned leaves the mark where it was. `appended + 1` is stored, so 0
    // stays "no mark".
    // `now` is the cadence clock's, as `TryEnter`'s. Called under the run's
    // hold, so two marks never race; another core may read the newest mark
    // and its time mismatched (the class comment).
    // `wrote_inside`: the log took another writer's records while the run
    // ran, so the floor rises to this mark and every other core is owed a
    // run past it (B1); the run's own core, at the floor, is not.
    // `left`: the run left pages dirty, so the floor rises **above** this mark
    // and its own core is owed a run too, though nothing is appended again:
    // without it a quiet instance at one core kept those pages, and the redo
    // start at them, until the next write. That run leaves none.
    void Mark(std::uint32_t core, std::uint64_t appended, std::uint64_t now,
              bool wrote_inside = false, bool left = false) noexcept {
        if (core < kCores) marks_[core].store(appended + 1, std::memory_order_relaxed);
        if (wrote_inside || left) {
            data_floor_.store(appended + 1 + (left ? 1 : 0), std::memory_order_relaxed);
        }
        newest_mark_.store(appended + 1, std::memory_order_relaxed);
        newest_mark_at_.store(now, std::memory_order_relaxed);
    }

    // **The log no run has measured** (R7): the append point `appended` less
    // the oldest mark among the cores that have one; 0 where none has. What
    // the next taken run's core reads, about.
    std::uint64_t LogSinceOldestMark(std::uint64_t appended) const noexcept {
        std::uint64_t oldest = 0;
        for (const auto& m : marks_) {
            const std::uint64_t v = m.load(std::memory_order_relaxed);
            if (v != 0 && (oldest == 0 || v < oldest)) oldest = v;
        }
        return Since(appended, oldest);
    }

    // A cadence attempt is refused within `period / kSpacingDivisor` of the
    // last one admitted. Half a period: far above the cores' start-up skew,
    // which is what lets a second core ask after a short run has ended, and
    // far below the period its own next tick comes at. Not a tuned number -
    // any value between the two would do.
    static constexpr std::uint64_t kSpacingDivisor = 2;
    // An ask older than this many periods is a core that stopped asking.
    static constexpr std::uint64_t kRecentAskPeriods = 2;

    // Attempts that found the run held, or another core's turn, over the
    // process. A test's evidence that two cores met the gate; nothing else
    // reads it.
    std::uint64_t skipped() const noexcept { return skipped_.load(std::memory_order_relaxed); }
    // Periods the core in turn did not take for its log being within the
    // threshold (R7), over the process. Not in `skipped()`.
    std::uint64_t idle_skipped() const noexcept {
        return idle_skipped_.load(std::memory_order_relaxed);
    }
    // Runs entered on a volume ask, over the process.
    std::uint64_t volume_entered() const noexcept {
        return volume_entered_.load(std::memory_order_relaxed);
    }

private:
    // The log from a mark (`appended + 1` as stored; 0, none) to `appended`.
    // `kNoAppended` reads 0, as a point below the mark does.
    static std::uint64_t Since(std::uint64_t appended, std::uint64_t mark) noexcept {
        return mark == 0 || appended + 1 < mark ? 0 : appended + 1 - mark;
    }

    // Whether `core`'s log since its mark is within the threshold, and no
    // time bound forces the run. A core with no mark, or past `kCores`, is
    // never idle. **Forced** four periods after the newest publish where the
    // log moved since it, or where the core's own mark is below the data
    // floor - pages its own run left, or a write a taken run saw that this
    // core's contribution to the fold predates (review L1: without it, after one forced run the other
    // cores would hold `D` below the write for as long as the instance stays
    // idle, and with it the reclaim and the recycler).
    bool Idle(std::uint32_t core, std::uint64_t now, std::uint64_t appended) const noexcept {
        if (!idle_skip_on_ || core >= kCores || appended == kNoAppended) return false;
        const std::uint64_t mark = marks_[core].load(std::memory_order_relaxed);
        if (mark == 0) return false;
        // `appended + 1 < mark` cannot happen on one stream; read as idle
        // rather than as a wrapped distance.
        if (appended + 1 >= mark && appended + 1 - mark > idle_skip_bytes_) return false;
        const std::uint64_t newest = newest_mark_.load(std::memory_order_relaxed);
        const std::uint64_t at = newest_mark_at_.load(std::memory_order_relaxed);
        const bool owed = appended + 1 > newest ||
                          mark < data_floor_.load(std::memory_order_relaxed);
        return !(owed && now >= at && now - at >= kIdleSkipMaxPeriods * idle_period_ns_);
    }

    Answer TryEnter(std::uint32_t core, std::uint64_t now, std::uint64_t appended,
                    bool by_volume) noexcept {
        const bool rotated = core < kCores && period_ns_ != 0;
        // `now + 1`: an injected clock may read 0, and 0 is "never".
        if (rotated) last_ask_[core].store(now + 1, std::memory_order_relaxed);
        if (rotated && !Turn(core, now)) {
            skipped_.fetch_add(1, std::memory_order_relaxed);
            return Answer::kRefused;
        }
        // **After the turn and before the hold** (Q5 (a)): the ask is
        // stamped and the entry is not, so the core in turn stays in turn.
        // A volume ask is past the idle test by what it asks on: the log
        // since the newest mark, which no core's own mark is above.
        if (!by_volume && Idle(core, now, appended)) {
            idle_skipped_.fetch_add(1, std::memory_order_relaxed);
            return Answer::kIdle;
        }
        if (running_.exchange(true, std::memory_order_acquire)) {
            skipped_.fetch_add(1, std::memory_order_relaxed);
            return Answer::kRefused;
        }
        if (by_volume) {
            // **Read again under `running_`** (WAL-AH-001): the tick's
            // reading may predate a publish that moved the newest mark - two
            // cores asking in one tick, the first run short - and the spacing
            // below, which would refuse exactly the entry a volume ask is,
            // does not apply to it. So the threshold itself is what keeps
            // two volume runs apart.
            if (volume_bytes_ == 0 || LogSinceNewestMark(appended) < volume_bytes_) {
                running_.store(false, std::memory_order_release);
                skipped_.fetch_add(1, std::memory_order_relaxed);
                return Answer::kRefused;
            }
            volume_entered_.fetch_add(1, std::memory_order_relaxed);
        } else if (rotated) {
            // Read under `running_`, which every cadence entry stamps under:
            // the last admitted entry cannot move while this compares it.
            const std::uint64_t last = last_cadence_entry_.load(std::memory_order_relaxed);
            // A stamp ahead of `now` - the other core read the clock later -
            // is as recent as an entry gets.
            if (last != 0 && (last > now + 1 || now + 1 - last < period_ns_ / kSpacingDivisor)) {
                running_.store(false, std::memory_order_release);
                skipped_.fetch_add(1, std::memory_order_relaxed);
                return Answer::kRefused;
            }
        }
        if (rotated) {
            // A volume entry is stamped as the clock's: the rotation moves on
            // and the clock's next ask inside half a period is spaced off it.
            last_entry_[core].store(now + 1, std::memory_order_relaxed);
            last_cadence_entry_.store(now + 1, std::memory_order_relaxed);
        }
        // **The data floor** (L1): an entry that finds the log moved since
        // the newest publish saw a write, and every core's mark must pass it.
        // Read here, under `running_` and past the spacing, never before:
        // an ask refused there meets another core's run mid-way, whose own
        // records read as a moved log, and a floor raised from it re-armed
        // the force after every run (S2's eight-core idle cell).
        if (idle_skip_on_ && appended != kNoAppended &&
            appended + 1 > newest_mark_.load(std::memory_order_relaxed)) {
            data_floor_.store(appended + 1, std::memory_order_relaxed);
        }
        return Answer::kEntered;
    }

    // Whether `core` is the asking core with the oldest entry. Advisory and
    // relaxed: two cores reading at once can both think it their turn, and
    // `running_` still lets one in.
    bool Turn(std::uint32_t core, std::uint64_t now) const noexcept {
        std::uint32_t chosen = core;
        std::uint64_t oldest = last_entry_[core].load(std::memory_order_relaxed);
        for (std::uint32_t c = 0; c < kCores; ++c) {
            const std::uint64_t asked = last_ask_[c].load(std::memory_order_relaxed);
            // An ask stamped after `now` - another core read the clock later
            // - is recent, not one that wrapped to "stale".
            if (asked == 0 ||
                (asked <= now + 1 && now + 1 - asked > kRecentAskPeriods * period_ns_)) {
                continue;
            }
            const std::uint64_t entry = last_entry_[c].load(std::memory_order_relaxed);
            if (entry < oldest || (entry == oldest && c < chosen)) {
                chosen = c;
                oldest = entry;
            }
        }
        return chosen == core;
    }

    std::atomic<bool> running_{false};
    std::atomic<std::uint64_t> skipped_{0};
    std::atomic<std::uint64_t> idle_skipped_{0};
    std::uint64_t period_ns_ = 0;
    bool idle_skip_on_ = false;
    std::uint64_t idle_skip_bytes_ = 0;
    std::uint64_t idle_period_ns_ = 0;
    // The volume ask's threshold, 0 off, and the append point it measures
    // from before any mark, `+ 1` (WAL-AH-001).
    std::uint64_t volume_bytes_ = 0;
    std::uint64_t volume_from_ = 0;
    std::atomic<std::uint64_t> volume_entered_{0};
    // Each core's mark, `appended + 1`; 0, none yet. The newest of any core,
    // and the clock when it was set.
    std::array<std::atomic<std::uint64_t>, kCores> marks_{};
    std::atomic<std::uint64_t> newest_mark_{0};
    std::atomic<std::uint64_t> newest_mark_at_{0};
    // The append point of the last entry that found the log moved, `+ 1`;
    // a core whose mark is below it is owed a run (L1).
    std::atomic<std::uint64_t> data_floor_{0};
    std::array<std::atomic<std::uint64_t>, kCores> last_ask_{};
    std::array<std::atomic<std::uint64_t>, kCores> last_entry_{};
    // The last cadence entry by any core, `now + 1` as the others; written
    // and compared under `running_`.
    std::atomic<std::uint64_t> last_cadence_entry_{0};
};

struct CheckpointerConfig {
    // Pages flushed per Step(), and per batch of the paced publish. The
    // pacing knob of wal.md section 11-2: one step is one poll of the run
    // task (BI-R1), so small enough that a poll does not monopolize a
    // reactor iteration, large enough that the per-batch barrier amortizes.
    // BI-S1 measured a step's page writes at 0.2-4 ms at p90 (BI-Q9-R). An
    // SLO-feedback controller would replace it; none exists, so this is a
    // fixed batch size, deliberately a parameter and not a constant.
    std::size_t pages_per_step = 64;
    // **Pages a cadence run writes between two backlog requests**
    // (WAL-AF-003-S1, Q1 (a)): the run task counts what its steps and its
    // paced publish batches wrote since its last request and asks when the
    // count reaches this; at `pages_per_step` that is a request after
    // every step that wrote all its pages; a step that wrote fewer - another
    // writer cleaned some - carries its count into the next. What the steps leave below it is asked for once when
    // they end (R4); what the publish leaves, its parked sync covers. A
    // backlog request is no durable ticket (WAL-AF-003-R1), so the count
    // decides only how often the data file is synced beside the log. The
    // server sets `checkpoint_backlog_pages` (128 by default there); this
    // member's own 64 is a bare config's. No synchronous run reads it.
    std::size_t backlog_pages = 64;
    // **The time a cadence run's page writes are spread over**
    // (WAL-AF-001-S3); 0, the default, parks for no pace. The run task holds
    // its steps to a line from its durable begin record to nine tenths of
    // this and its publish's batches to the rest, so the data file's writes arrive
    // beside the log's syncs a batch at a time rather than as one burst.
    // The server sets `checkpoint_interval_ms x checkpoint_spread_percent /
    // 100`. No synchronous run reads it: mount's, shutdown's and a test's
    // `RunGated` go straight through.
    std::uint64_t spread_ns = 0;
    // **What a cadence run's publish writes** (WAL-AF-001-S4, Q10 (b)
    // `[quiet-wrong]`). False, the default: the pages its anchor needs - an
    // entry of the publish's collection with no recLSN, or one below the
    // run's write cut (`write_cut_`). A page whose recLSN is at or above the
    // cut has no change the device lacks below the anchor's redo start,
    // which is at most the cut: it stays dirty and the next run's
    // snapshot takes it. True writes every dirty page, as before S4. The
    // argument and what it rests on: `wal.md` section 8 item 3. A
    // synchronous publish flushes the store whole either way.
    bool publish_all = false;
    // The wall clock `CHECKPOINT_END` carries (ED-S1), in Unix
    // microseconds; null reads `std::chrono::system_clock`. A harness on a
    // virtual clock sets its own, so a seeded run writes the same bytes.
    std::uint64_t (*wall_time_us)() = nullptr;
};

struct CheckpointStats {
    std::uint64_t started = 0;
    std::uint64_t completed = 0;
    std::uint64_t pages_flushed = 0;
    std::uint64_t steps = 0;
};

class Checkpointer {
public:
    // All four references must outlive the checkpointer.
    Checkpointer(WalManager& wal, CheckpointTarget& target, ActiveTransactions& txns,
                 CheckpointAnchor& anchor, CheckpointerConfig config = {});

    // Diagnostic log, null (discard) by default; `log` must outlive the
    // checkpointer. This is the subsystem log.hpp names as the reason it
    // exists: a checkpoint runs on a timer with no caller to return a
    // Status to, so without a line here a failing one is invisible until
    // recovery needs the anchor it never published.
    void SetLogger(Logger* log) noexcept { log_ = log; }

    // AS6a's snapshot source (RC07), null by default: a core with no assertions
    // writes no ASSERT_SNAPSHOT records. `source` must outlive this.
    void SetAssertionSource(AssertionSnapshotSource* source) noexcept {
        assertions_ = source;
    }

    // **Who answers whether an assertion is declared** (WAL-AI-001, census
    // A1 (b)): the instance's registry, on every core, where the snapshot
    // source above is core 0's alone. Null: the run is not bounded by the
    // cores' words and its landing keeps the fold. `presence` must outlive
    // this.
    void SetAssertionPresence(const AssertionSnapshotSource* presence) noexcept {
        assertion_presence_ = presence;
    }

    // **The pending leaves' source** (BTREE-AB-001 Q6 (a), `wal.md` §11
    // step 1): the unlinked leaves not yet freed, which the begin record
    // lists. Set on every core's checkpointer: a peer's checkpoint can move
    // the scan start past core 0's last begin record. Asked beside the
    // transactions. An unlink a peer's list misses is still scanned: its
    // `BTREE_UNLINK` dirtied the leaf, so the redo start stays at or below
    // the record until the leaf is written.
    // Empty by default: a begin record with no section.
    using PendingLeavesSource = std::function<std::vector<CheckpointPendingLeaf>()>;
    void SetPendingLeavesSource(PendingLeavesSource source) { pending_leaves_ = std::move(source); }

    bool in_progress() const noexcept { return in_progress_; }
    const CheckpointStats& stats() const noexcept { return stats_; }

    // The redo start the last completed checkpoint established, and the
    // BEGIN record it came from. Both 0 before the first one completes.
    Lsn redo_start_lsn() const noexcept { return redo_start_lsn_; }
    Lsn last_checkpoint_lsn() const noexcept { return last_checkpoint_lsn_; }

    // Takes the snapshot and logs CHECKPOINT_BEGIN: the dirty table, collected
    // whole (`CollectDirty`'s slices run back to back), then the active
    // transactions with the append. Fails with
    // AlreadyExists if one is already running - checkpoints do not nest,
    // and a second one would publish an anchor built from the first one's
    // half-flushed state.
    Status Start();
    // **The cadence's tried form** (CZ-S3, C1b): both snapshots, then the
    // begin record by the tried append, in one call. Busy, nothing was
    // appended, no checkpoint is in progress and `*busy` is set; the task
    // parks and calls it again, so the snapshot is retaken (CZ-R3). The
    // assertion bases behind the record stay blocking (CZ-Q16 (a)).
    Status Start(bool* busy);

    // Flushes up to `pages_per_step` of the snapshot, written and synced on
    // this thread (`FlushPages`). Returns true once every page in it has
    // been written back, at which point Complete() is the next call. A
    // failed step leaves the checkpoint in progress and its remaining pages
    // unflushed, so the next Step() retries them. The synchronous callers'
    // step; the run task's writes off its reactor (`WriteOffReactor`,
    // DZ-S2) and asks for a backlog sync it does not wait for (BI-Q13,
    // WAL-AF-001-S2), and the publish's sync covers it.
    StatusOr<bool> Step();

    // Logs CHECKPOINT_END, makes it durable, and publishes the anchor -
    // in that order. Fails with OutOfRange if the flush phase has not
    // finished, since an anchor published over unflushed pages is exactly
    // the lie wal.md section 8-3 forbids. `AppendEnd` and `PublishAnchor`
    // are its halves, so the task can park between them (BI-R2).
    Status Complete();

    // Start() + Step() until done + Complete(), for callers that do not
    // need the checkpoint spread across reactor iterations: the mount's
    // completion checkpoint, shutdown's, and tests. The cadence's is
    // `SubmitRun`'s task.
    Status RunToCompletion();

    // **One synchronous attempt at `gate`** (null runs ungated), then
    // `RunToCompletion`, with the run record and log lines a cadence run
    // has. First-come at the gate. Shutdown's and the tests' caller since
    // BI-S2; the cadence submits `RunTask` instead. A skip returns OK.
    // `core_id` names the core in the log lines. Not fatal and it disarms
    // nothing: pages a failed run did not flush stay dirty and the next run
    // retries them.
    Status RunGated(CheckpointGate* gate, std::uint32_t core_id);

    // ---- The cadence's run, as a task (BI-S2, BI-R1) --------------------
    //
    // **The cadence callback only submits.** A timer callback runs inline in
    // the reactor's phase 2 (`scheduler.hpp`), so a run there held its core
    // for its whole length, charged to no group. `SubmitRun` puts one
    // `system`-group task on `scheduler` unless one is already in flight on
    // this checkpointer, and returns. The task takes the gate, runs `Start`,
    // then one `Step` per poll with a yield between, then `Complete`.
    //
    // **The gate's hold lives here, never in the task's frame** (BI-R4): a
    // frame parked on a stopped reactor is not resumed and is destroyed only
    // with its scheduler, after the shutdown checkpoints - so a hold in it
    // would make every core's shutdown checkpoint skip. `Abandon` releases
    // it. Across a yield the task holds nothing else (BI-R3): every page,
    // latch and claim is taken and given back inside one synchronous call.
    void SubmitRun(sched::Scheduler& scheduler, CheckpointGate* gate, std::uint32_t core_id);
    // **The volume check** (WAL-AH-001): submits the same task, asked for by
    // the log accumulated, when `gate->VolumeDue` at the append point - the
    // append point and the gate's words read relaxed, no latch, no message
    // to another core - and nothing otherwise. The run is paced as the
    // clock's (the spread unchanged).
    void SubmitRunIfLogDue(sched::Scheduler& scheduler, CheckpointGate* gate,
                           std::uint32_t core_id);

    // A run task is queued or parked on this checkpointer.
    bool run_in_flight() const noexcept { return task_in_flight_; }
    // The cadence task's run report: the run in flight's, or the last one's
    // once it ended. The tests read CZ-S3's latch-site counters here.
    const CheckpointRunReport& task_report() const noexcept { return task_report_; }

    // **The bound on busy answers at one latch site in one run** (CZ-Q4 (a),
    // CZ-R4): `kGateParks`' number. Past it the site calls the blocking entry.
    static constexpr int kLatchTries = 16;
    // `ParkOnBusy`'s two waits: on a roll, a ceiling (CZ-Q17 (a)); on any
    // other holder, the park itself (CZ-Q15 (a)).
    static constexpr std::uint64_t kRollParkCeilingNs = 1'000'000'000;  // 1 s
    static constexpr std::uint64_t kBusyParkNs = 1'000'000;             // 1 ms

    // **Shutdown's first act, for every core, before any shutdown checkpoint**
    // (BI-R4): releases a parked run's gate hold and drops its snapshot and
    // cursor, logging nothing - what a crash mid-run leaves. The shutdown
    // checkpoint then starts fresh, so its redo start is its own
    // `CHECKPOINT_BEGIN`; resuming the parked snapshot would publish an old
    // recLSN under a new `checkpoint_lsn`, the record shape the assertion
    // floor's defect needs (`known-gaps.md`). The parked frame, if any, is
    // never resumed. Called with the core's reactor stopped and joined.
    void Abandon() noexcept;

private:
    // `Start`'s body over a dirty table already collected (DZ-S1): the active
    // transactions snapshotted **here, after the table and with no suspension
    // before the append** (DZ-R1) - taken before a table collected across
    // yields, they would miss a transaction this core began meanwhile, whose
    // change the publish then writes and no begin record lists.
    Status BeginWith(std::span<const CheckpointDirtyPage> dirty, bool* busy);

    // `busy` given: the tried append (`Start(bool*)`).
    Status LogBegin(std::span<const CheckpointActiveTxn> active_txns,
                    std::span<const CheckpointDirtyPage> dirty_pages, bool* busy = nullptr,
                    std::span<const CheckpointPendingLeaf> pending_leaves = {});

    // AS6a: every live cabin's group headers, chunked so no record outgrows
    // `shared_record_payload_bytes()`. Emitted immediately after
    // CHECKPOINT_BEGIN, which is what puts the base ahead of every record
    // folded onto it.
    Status LogAssertionSnapshots();

    // Complete's halves: the end record appended (its LSN), and the anchor
    // published once that record is durable - the caller's to ensure.
    // `busy` given: the tried append, `kNoLsn` and `*busy` set when held.
    StatusOr<Lsn> AppendEnd(bool* busy = nullptr);
    Status PublishAnchor();
    // The record this run's publish carries, and the bookkeeping and log
    // line of a publish that landed.
    CheckpointAnchorRecord AnchorRecord() const;
    // The run task's landing (WAL-AI-001): redo starts at the lower of the
    // run's write cut and the cores' bound read in `BeginWith`, marked
    // `cores_bounded`; `AnchorRecord` as it is when no bound was read.
    // **Only behind the task's publish**, which writes what lies below the
    // cut.
    CheckpointAnchorRecord BoundedAnchorRecord() const;
    void Published(const CheckpointAnchorRecord& anchor);

    // BI-S1's run record: `BeginRun` points `run_report_` at `report` and
    // marks the run's edge; `EndRun` publishes it to the census and BA's
    // tallies and logs its Info line.
    void BeginRun(std::uint32_t core_id, CheckpointRunReport& report);
    void EndRun(std::uint32_t core_id, const Status& ran);
    void LogRun(std::uint32_t core_id, const CheckpointRunReport& report) const;

    // The run `RunGated` is timing, or null: `Start`, `Step` and `Complete`
    // install it as their thread's phase sink for their own length (BI-S1,
    // `sched/checkpoint_census.hpp`), so a direct caller - mount, a test -
    // records nothing.
    CheckpointRunReport* run_report_ = nullptr;

    // The run task's body, and what it keeps outside its frame (BI-R4).
    sched::Coro RunTask(CheckpointGate* gate, std::uint32_t core_id, std::uint64_t generation,
                        bool by_volume);
    // Queues the run task; the one body of `SubmitRun` and `SubmitRunIfLogDue`.
    void SubmitTask(sched::Scheduler& scheduler, CheckpointGate* gate, std::uint32_t core_id,
                    bool by_volume);
    // Ends the task's run with `ran` - or, for a frame whose `generation` is
    // no longer the checkpointer's (abandoned), nothing.
    Status FinishTask(std::uint32_t core_id, std::uint64_t generation, const Status& ran);
    // Parks on the log for one step, at most, before the step's own inline
    // gate takes what is left (BI-R2's bound). After the snapshot's one park
    // (BI-Q13), each is a page of the batch changed since `CHECKPOINT_BEGIN`. A bound, not a tuned number: the
    // remainder is counted (`log_gate_batch_n`, `log_gate_run_n`) and BI-S5
    // reports it.
    static constexpr int kGateParks = 16;
    // Parks until the log is durable past `lsn`, registered with the
    // writer's kick; the log's fail-stop answers it.
    //
    // **Its flush is tried** (CZ-S3, C1a): a busy latch or another flush in
    // flight skips it, the writer is asked for `flushed_lsn()` alone, and the
    // task parks (`ParkOnBusy`) until it is durable or that park ends, then
    // tries again - to `kLatchTries` busy answers, then the blocking flush.
    // Its second try is behind a park, so it tests `generation` there.
    sched::Coro ParkOnLog(Lsn lsn, std::uint32_t core_id, std::uint64_t generation);
    // **One park on a busy stream latch** (CZ-S3, §8.3, `sysio.wal_roll`): on
    // a roll, until its flag clears, the log stops or `kRollParkCeilingNs`
    // passes (CZ-Q17 (a)); on any other holder, `kBusyParkNs` or the stop
    // (CZ-Q15 (a)). A deadline in the predicate, no timer and no kick, so it
    // is read at the reactor's next turn. `durable`, when not `kNoLsn`, also
    // ends it once the log is durable past that LSN (the flush site).
    // An abandoned run's frame, if polled, counts nothing (`generation`).
    sched::Coro ParkOnBusy(CheckpointLatchSite site, Lsn durable, std::uint64_t generation);
    CheckpointRunReport::LatchSite& Site(CheckpointLatchSite site) noexcept {
        return task_report_.latch_sites[static_cast<std::size_t>(site) - 1];
    }
    // Parks until the data file is synced past everything written so far
    // (BI-R2's second half). No kick: the data-sync thread has none, and the
    // drain timer ends an idle block (BI-Q6 (b)). `ParkOnDataSyncTicket`
    // parks on a ticket the target already issued.
    sched::Coro ParkOnDataSync(std::uint64_t generation);
    sched::Coro ParkOnDataSyncTicket(std::uint64_t ticket, std::uint64_t generation);
    // Writes `pages` for the publish, deferring on the log and parking as a
    // step does (BI-Q5 (a)).
    sched::Coro WriteForPublish(std::span<const PageId> pages, std::uint32_t core_id,
                                std::uint64_t generation, std::size_t* wrote_out = nullptr);
    // **One park for the pace** (WAL-AF-001-S3): until the clock reads
    // `until` or the log stops, booked `idle.background` - the run is giving
    // way, not waiting on a device. A deadline in the predicate, no timer,
    // as `ParkBriefly`: an idle reactor reads it within its idle block.
    sched::Coro ParkPaced(sched::MonoTimeNs until, std::uint64_t generation);
    // Advances `collection` to whole, one slice a poll with a yield between
    // (DZ-S1), a start's slices timed as its phase. Cancelled when the run
    // was abandoned meanwhile (`generation`).
    sched::Coro CollectSliced(DirtyCollection& collection, std::uint64_t generation, bool start);
    // **A batch written off the reactor** (DZ-S2): staged here, parked on
    // while another thread writes it, finished here; `*wrote` the pages
    // written, `defer` as `WritePages`'. The stage and the finish are the
    // reactor's holds, counted in `step_max_ns`. An abandoned run returns OK
    // with nothing written; `Abandon` drained the write.
    sched::Coro WriteOffReactor(std::span<const PageId> pages, Lsn* defer, std::size_t* wrote,
                                std::uint64_t generation);
    // One park of `kBusyParkNs` on the clock, no kick: the map barrier's.
    sched::Coro ParkBriefly();
    // A map half tried (DZ-Q6 (a)): `write(busy)` to `kLatchTries` busy
    // answers, a park between, then `write(nullptr)`, which blocks.
    template <typename Write>
    sched::Coro TryMapHalf(Write write, std::uint64_t* ticket, std::uint64_t generation);
    // A failed step's log line, `Step`'s and the task's.
    void LogStepFailure(std::size_t batch, const Status& s) const;
    void LogSkip(std::uint32_t core_id, bool idle = false) const;
    bool task_in_flight_ = false;
    // The run task's batch in flight off the reactor (DZ-S2), for `Abandon`.
    std::shared_ptr<CheckpointTarget::StagedPages> staged_;
    // Moved by `Abandon`, so a frame of an abandoned run that is ever polled
    // returns without touching this checkpointer.
    std::uint64_t task_generation_ = 0;
    std::uint32_t task_core_ = 0;
    std::optional<CheckpointGate::Hold> task_hold_;
    CheckpointRunReport task_report_;

    WalManager& wal_;
    CheckpointTarget& target_;
    ActiveTransactions& txns_;
    PendingLeavesSource pending_leaves_;
    CheckpointAnchor& anchor_;
    CheckpointerConfig config_;
    Logger* log_ = nullptr;
    AssertionSnapshotSource* assertions_ = nullptr;  // AS6a, may be null
    const AssertionSnapshotSource* assertion_presence_ = nullptr;  // WAL-AI-001, may be null
    CheckpointStats stats_;

    bool in_progress_ = false;
    Lsn begin_lsn_ = 0;
    Lsn pending_redo_start_ = 0;
    // WAL-AI-001: the cores' bound read in `BeginWith`, `kNoLsn` for none.
    Lsn pending_cores_bound_ = kNoLsn;
    // **The run's write cut** (`BeginWith`): the run writes the pages whose
    // recLSN is below it, or that have none, and its bounded landing starts
    // at it. `begin_lsn_` for a run that leaves nothing.
    Lsn write_cut_ = kNoLsn;
    // How far below its begin record this run may leave a page's first
    // unlanded change (`CheckpointGate::LeaveBytes`); 0 for a synchronous run.
    std::uint64_t leave_bytes_ = 0;
    std::vector<PageId> pending_pages_;  // snapshot pages not yet flushed
    std::size_t next_page_ = 0;

    Lsn redo_start_lsn_ = 0;
    Lsn last_checkpoint_lsn_ = 0;
    std::vector<std::byte> payload_scratch_;
};

}  // namespace kds::wal
