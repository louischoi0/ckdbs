#pragma once

#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "kds/sched/unit_stamps.hpp"
#include "kds/base/contention.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/txn/instance_visibility.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/owed_values.hpp"
#include "kds/txn/read_view.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/txn/visibility.hpp"
#include "kds/wal/checkpointer.hpp"
#include "kds/wal/manager.hpp"

// The transaction manager (docs/spec/txn.md sections 1, 5, 6).
//
// ---- What it does not have ------------------------------------------------
//
// The lock family (`txn/lock_table.hpp`, M2) makes a writer meeting an
// undecided holder wait for its decide, and refuses a waiter that would
// close a cycle naming deadlock. The write conflict itself is decided from
// the tuple header alone (first-updater-wins, `docs/spec/txn.md` §5), the
// loser is aborted retryably where no wait can get past the refusal, and
// the **Keystone lock byte stays unused** (AO-R3: the family is in memory
// only). Stricter than PostgreSQL's READ COMMITTED, which re-reads.
//
// **No SnapshotTooOld.** RegisterReader/ReadHorizon record which snapshots
// exist so a purge can prove no live view still needs a version; the
// catalog delete-mark purge and the undo purge this class arms at
// construction are both horizon-only - they free nothing a live view can
// reach - so the error is structurally unreachable (`txn.md`).
//
// **No cross-core protocol.** One manager per core, over the instance's one
// WAL stream; a transaction runs on the core that began it and never
// crosses (`crosscore.md`).
//
// ---- The trail, and the undo chain beside it -------------------------------
//
// Every write appends to an in-memory trail, and Abort walks it in reverse
// emitting compensations. **The trail is the live path's and does not
// survive a crash** - which is why there is a second, durable record of the
// same writes.
//
// Every write also appends an undo record, and since RV10
// (`docs/workplan-wal-recovery.md` §4b) that includes an **insert**.
// Section 3.6's reasoning was about *visibility* and remains true there: a
// tuple with `undo_ptr == kNoUndoPtr` whose writer is invisible already
// means "no visible version", so reading an insert needs no record, and
// `AppendUndo` deliberately does not stamp the tuple. What needs the record
// is recovery: each one links to the transaction's previous through
// `txn_prev_undo_ptr`, and an insert that wrote none would break that chain
// and orphan everything the transaction did before it.
//
// So the two structures are kept in step by one function - `AppendUndo`
// advances the chain, the `Note*` calls extend the trail, and both are
// called from the same three write paths.
//
// ---- Concurrency -----------------------------------------------------------
//
// Core-local (rules.md section 3). "Concurrent" here means interleaved
// cooperative tasks on one core, which is what makes first-updater-wins
// checkable without a latch: nothing suspends between reading a tuple's
// header and overwriting it.
//
// **The premise is the span's, not the statement's** (`lock_table.hpp`
// names this comment): a writer meeting an undecided holder parks, but in
// `DispatchAsync` with no page span held, so the header is still read and
// overwritten inside one uninterrupted stretch, which is all the check
// needs.

namespace kds::txn {

enum class IsolationLevel : std::uint8_t {
    // Default. A read view per **statement**: a statement sees everything
    // committed before it began. Chosen over REPEATABLE READ because
    // holding one view for a whole transaction converts more concurrent
    // writes into retryable aborts (section 1) - and narrows what a write
    // may wait for as well, a repeatable-read waiter being excluded against
    // the writer of the row it wants. Matches PostgreSQL and Oracle, differs from InnoDB.
    kReadCommitted = 1,
    // A read view per **transaction**, taken at BEGIN.
    kRepeatableRead = 2,
};

const char* IsolationLevelName(IsolationLevel level) noexcept;

// Parses "read committed" / "repeatable read" case-insensitively, plus the
// hyphen and underscore spellings a config file invites. Anything else is
// InvalidArgument naming what was given - the same shape
// wal::ParseDurabilityClass has.
StatusOr<IsolationLevel> ParseIsolationLevel(std::string_view text);

// What a transaction did, in the order it did it. One entry per page
// mutation, carrying exactly what the compensation needs and nothing else.
enum class TrailAction : std::uint8_t {
    kInsert = 1,      // compensated by RetireSlot
    kOverwrite = 2,   // compensated by putting `image` back
    kDeleteMark = 3,  // compensated by clearing the mark
    // A value spilled into the var-heap; compensated by releasing its slot.
    // `page_id`/`slot` name a **kVarHeap** page, not a heap one - so this
    // entry skips the row-identity probe every other action is compensated
    // under, because there is no row at the address to probe.
    kVarHeapAppend = 4,
    // An insert placed over a tombstone (KEY-AA-001): compensated by putting
    // the tombstone back - `image`, `prior_undo_ptr`, the deleter
    // `prior_trx_id` and the delete flag (`CompensateInsertOver`).
    kInsertOver = 5,
};

struct TrailEntry {
    TrailAction action = TrailAction::kInsert;
    std::uint32_t rel_oid = 0;
    PageId page_id = kInvalidPageId;
    std::uint16_t slot = 0;
    std::uint64_t tuple_key = 0;

    // The header to restore. For an insert, and for a var-heap append,
    // these are meaningless - the slot is retired or released instead.
    std::uint64_t prior_trx_id = 0;
    std::uint64_t prior_undo_ptr = kNoUndoPtr;

    // kOverwrite and kInsertOver: the bytes to put back. Held in memory rather than
    // read from the undo record the write already wrote, because rollback
    // must work whether or not that record is reachable - and because the
    // trail is what an insert has instead of a record at all.
    std::vector<std::byte> image;
};

class Transaction {
public:
    std::uint64_t id() const noexcept { return id_; }
    IsolationLevel isolation() const noexcept { return isolation_; }
    bool active() const noexcept { return active_; }

    // The view this transaction reads through *right now*. Under
    // REPEATABLE READ it was taken at BEGIN, or at its last advisory grant
    // (`TransactionManager::RetakeView`), and never moves once a statement
    // was handed it; under READ COMMITTED the manager re-mints it at each
    // statement.
    const ReadView& view() const noexcept {
        assert(ViewHandedOut());
        return view_;
    }
    // The highest LSN its views reached, for the decide: not a reader of the
    // view, so not one that owes it a statement boundary.
    wal::Lsn view_lsn() const noexcept { return view_.snapshot_lsn; }

    // **A statement has been handed this REPEATABLE READ transaction's view**
    // (`txn.md` §5a, `[quiet-wrong]`): set where `StartStatement` keeps the
    // view, which every read and write of the transaction passes, and never
    // cleared. From then on the view may not be taken again - one transaction
    // would read under two. Never set under READ COMMITTED.
    bool view_used() const noexcept { return view_used_; }
    // `Session::Adopt`'s: this is an explicit transaction, so its view is
    // reached through a statement boundary. An autocommit statement's own
    // transaction reads the view `Begin` took, with none.
    void NoteAdopted() noexcept { adopted_ = true; }

    const std::vector<TrailEntry>& trail() const noexcept { return trail_; }

    // The borrow list AO-R6 puts here. Non-const because `LockTable`
    // records into it; a transaction owns exactly one and it is move-only,
    // so there is no way to hand a second owner the same borrows.
    LockHoldings& borrows() noexcept { return borrows_; }
    const LockHoldings& borrows() const noexcept { return borrows_; }

    // **This transaction wrote catalog rows** (AT-S5e). Set by the DDL path
    // (`CommandDispatcher::MarkHoldsDdl`); what it buys is the schema word
    // moving at the decide **before the borrows are released**, so a writer
    // parked on this transaction's relation `X` re-runs through a boundary
    // that cannot miss what the decide did to the catalog - a rolled-back
    // `DROP INDEX`'s index, say, which another core's cache had left out
    // while the drop was open.
    void NoteWroteCatalog() noexcept { wrote_catalog_ = true; }

    // **Nothing was written under this transaction** (EQ-R1): no trail
    // entry - every row, catalog row, var-heap and index write leaves one
    // (`txn.md` §3.6) - no undo record, no catalog write, and no unit but an
    // advisory key held above `S`, which every write holds to the decide.
    // The assertion reservations are the dispatcher's to ask
    // (`AssertionEnforcer::HasPending`). Such a transaction has nothing to
    // make durable and nothing for any reader to see, so its end needs no
    // commit record.
    bool wrote_nothing() const noexcept {
        return trail_.empty() && last_undo_ptr_ == kNoUndoPtr && !wrote_catalog_ &&
               borrows_.HoldsNoWriteUnit();
    }

private:
    friend class TransactionManager;

    // What every reader of `view_` asserts: a reader added without its
    // statement boundary would leave `view_used` false, and a later advisory
    // grant would move the view under it.
    bool ViewHandedOut() const noexcept {
        return !adopted_ || !active_ || isolation_ != IsolationLevel::kRepeatableRead ||
               view_used_;
    }

    std::uint64_t id_ = 0;
    IsolationLevel isolation_ = IsolationLevel::kReadCommitted;
    bool adopted_ = false;
    bool view_used_ = false;
    ReadView view_;
    // When `view_` was minted, as its minter stamped it (`Begin`,
    // `StartStatement`); `kNoMintStamp` where it passed none. A statistic.
    std::uint64_t view_minted_ns_ = kNoMintStamp;
    std::vector<TrailEntry> trail_;
    // The spilled values its writes left with no live version
    // (`owed_values.hpp`): handed over by its commit, dropped by every other
    // end.
    std::vector<OwedValue> owed_;
    // **The borrows this transaction holds** (AO-R6). Bounded by
    // `max_locks_per_txn`, released as the last act of a decide - after the
    // commit is published, so a waiter woken by the release re-checks
    // against a holder it can already see as decided. A manager with no
    // lock table never touches it.
    LockHoldings borrows_;
    // The newest undo record this transaction wrote - the head of its
    // `txn_prev_undo_ptr` chain (RV10, `undo_page.hpp`); `kNoUndoPtr` until
    // it writes one. **What a checkpoint persists** (`TransactionManager::
    // Snapshot`) so recovery can walk the chain after a crash: the trail does
    // not survive one. Advanced, with the trail, only by
    // `TransactionManager::AppendUndo`.
    std::uint64_t last_undo_ptr_ = kNoUndoPtr;
    // Its `TXN_BEGIN`'s LSN, its first record (WAL-AI-001-R2): what holds
    // this core's log word while it is unended. `kNoLsn` with no log.
    wal::Lsn begin_lsn_ = wal::kNoLsn;
    bool active_ = false;
    // Set by an `Abort` one of whose compensations failed (`txn.md` §6): the
    // transaction stays active and in flight, undecided until the next mount.
    bool uncompensated_ = false;
    // A deferred commit's first half (`TransactionManager::CommitDeferred`):
    // its marker, held until `FinishDeferredCommit`, and its record's LSN.
    std::optional<InstanceVisibility::PendingCommit> deferred_marker_;
    wal::Lsn deferred_lsn_ = wal::kNoLsn;
    bool wrote_catalog_ = false;
    // Its start stamp (`sched/unit_stamps.hpp`, gate 2), held from `Begin`
    // to the end; unset where the manager has no stamps.
    std::optional<std::uint64_t> unit_stamp_;
};

// Readers a purge must not purge under, beyond the live transactions the
// manager already holds: autocommit snapshots held across a park. Since
// BA-S15 a `SELECT`'s walk is one - it yields between slices holding its
// view (`server::SelectRun`). Bounded and fixed so the registry is an array and never a malloc on a
// statement's front door, and the bound refuses rather than drops: a
// reader the registry could not admit would be a reader a purge cannot
// see, so exhaustion refuses the reader rather than unsoundly proceeding.
// 4,096 (FB-S1): 64 words of 64 slots, so the two summary words below
// cover the bitmap and neither a register nor a bound scans it whole. Each
// slot is 16 bytes (its LSN and its stamp), 64 KiB a core.
inline constexpr std::size_t kMaxRegisteredReaders = 4096;
static_assert(kMaxRegisteredReaders % 64 == 0 && kMaxRegisteredReaders / 64 <= 64,
              "the summary words hold one bit per bitmap word");

class TransactionManager;

// Proof that one read view is still alive, as far as ReadHorizon() is
// concerned. Move-only RAII: RegisterReader hands one out, destruction
// (or Release) withdraws the registration. A default-constructed or
// moved-from lease holds nothing and its destruction does nothing.
//
// The manager must outlive every lease it issued - which the ownership
// order already guarantees: the core runtime owns the manager, and the
// dispatcher that holds leases dies first.
class ReaderLease {
public:
    ReaderLease() = default;
    ReaderLease(ReaderLease&& other) noexcept : mgr_(other.mgr_), slot_(other.slot_) {
        other.mgr_ = nullptr;
    }
    ReaderLease& operator=(ReaderLease&& other) noexcept {
        if (this != &other) {
            Release();
            mgr_ = other.mgr_;
            slot_ = other.slot_;
            other.mgr_ = nullptr;
        }
        return *this;
    }
    ReaderLease(const ReaderLease&) = delete;
    ReaderLease& operator=(const ReaderLease&) = delete;
    ~ReaderLease() { Release(); }

    // Withdraws the registration now. Idempotent.
    void Release() noexcept;

    bool held() const noexcept { return mgr_ != nullptr; }

private:
    friend class TransactionManager;
    ReaderLease(TransactionManager* mgr, std::uint32_t slot) noexcept
        : mgr_(mgr), slot_(slot) {}

    TransactionManager* mgr_ = nullptr;
    std::uint32_t slot_ = 0;
};

// Implements `wal::ActiveTransactions`, which is how a checkpoint asks for
// the live set: an empty CHECKPOINT_BEGIN table while a transaction is live
// would make recovery's analysis treat its uncommitted rows as winners.
class TransactionManager final : public wal::ActiveTransactions {
public:
    // `wal` may be null - the unlogged path the socket-free tests run on.
    //
    // `visibility` is the instance's shared visibility state (AN-R1) - the
    // `Expeditor`'s, handed to every core. **Null means this manager owns
    // one of its own** (AN-S2): the predicate reads the floor and the
    // window on every call, so there is no manager without a visibility,
    // and a fixture or a single-manager tool that passes none gets a
    // private instance with one slot - the same code `cores = 1` runs,
    // over an object nobody else can see. There is no
    // second predicate to fall back to. `core` names the slot this manager
    // owns.
    // `locks` is the instance's lock table (AO-R2), borrowed on the same
    // terms as `visibility`. **Every production owner passes one**; null is
    // a fixture with no lock family, whose decides release nothing.
    // **Passing it here is not optional for an owner that also calls
    // `set_locks` on its dispatcher**: the dispatcher *takes* a borrow and
    // this manager gives it back, so wiring one and not the other builds a
    // family whose tenancies accumulate for the life of the instance.
    TransactionManager(TrxIdSequence& ids, UndoLog& undo, storage::PageStore& store,
                       wal::WalManager* wal = nullptr,
                       InstanceVisibility* visibility = nullptr,
                       std::uint32_t core = 0, LockTable* locks = nullptr)
        : ids_(ids),
          undo_(undo),
          store_(store),
          wal_(wal),
          own_visibility_(visibility == nullptr ? std::make_unique<InstanceVisibility>()
                                                : nullptr),
          visibility_(visibility != nullptr ? visibility : own_visibility_.get()),
          core_(core),
          locks_(locks) {
        // Not `noexcept`: `Reclaim()` takes the window latch, and
        // `std::mutex::lock` can throw.
        // Before any transaction runs on this core. The floor may not rise
        // past a cursor it has never seen, so a core that has not published
        // one is a core the floor treats as unattached (instance_visibility.hpp).
        PublishCoreBounds();
        // This core's in-flight table (AX-S1), before its first `Begin`.
        visibility_->AttachInFlight(core_);
        // **And the floor with it.** At mount both of the floor's terms sit
        // at the post-recovery high-water - `TrxIdSequence` opens its window
        // at the superblock's `next_trx_id`, and no core will ever issue
        // below that again - so the floor belongs there and not at zero
        // (AN-R8, and AN-S1's mount cell). Left at zero, the floor's branch
        // answers "not committed" for every transaction this volume
        // committed before the restart, and the window is empty at mount, so
        // there is nothing else to consult: every pre-restart row would read
        // as written by a live writer. Reclamation is the mechanism that
        // computes the floor, so attaching runs one pass over an empty
        // window rather than growing a second way to raise it.
        visibility_->Reclaim();
        // Arms the undo purge: the log's only appender is this manager, so `this` is alive at every call
        // by construction. Structural, like the snapshot lease - a
        // manager-owned log purges, a bare one (tests, tools) does not.
        //
        // **The first of its two questions is the floor** (AN-R3, AN-S2).
        // The undo log settles a page by its newest writer's id, and below
        // the floor every writer is resolved and visible to every live and
        // future snapshot, so its records are unreachable by any traversal.
        // A pass runs first so the floor a growth reads is current rather
        // than the one the last thousandth commit left: the purge is what
        // asks, so the purge is what pays. **Unless `reclaim_skip_ids` says the floor could not
        // move far enough to pay for the window latch** (TXN-AA-003): this
        // is the one caller that may skip, at every undo tail growth -
        // about 1,450 a second instance-wide at C02 - and a skipped pass
        // leaves a floor every reader already accepts
        // (`InstanceVisibility::HorizonReclaim`).
        undo_.SetHorizonSource([this]() { return visibility_->HorizonReclaim(); });
        // The second is the horizon's, per page: the log keeps each page's
        // writers, all of them this manager's.
        undo_.SetSettledSource(
            [this](std::span<const std::uint64_t> writers) { return UndoWritersSettled(writers); });
    }

    // Uninstalls the horizon source - the lambda above dangles past this
    // point - and **gives back the borrows of every
    // transaction that is still live** (AO-R6's other end). The lock table
    // is the instance's and outlives this manager, so a core torn down with
    // an open transaction would otherwise leave that transaction's holders
    // in the table for the life of the instance, with every waiter behind
    // them parked forever. The transactions themselves are about to cease
    // to exist, so their tenancies must too - a crash reaches the same
    // state by rolling the losers back at mount (AO-R13).
    //
    // **And retires their ids from the in-flight table** (AX-S1), first as
    // at a decide: the visibility is the instance's and outlives this
    // manager, and an id left published would answer "in flight" on every
    // core for the life of the instance - a wait on it would end only at
    // its fault net, and DT9 would never settle its delete-marks. **Not in
    // flight is not compensated here**, the one place `IsInFlight`'s "no
    // rollback is coming" does not hold: these writes are rolled back at
    // mount. Production never reaches it - `Expeditor` rolls back every
    // session before its cores go - and a fixture tearing a core down
    // mid-transaction is what does.
    ~TransactionManager() {
        for (auto& txn : live_) {
            if (txn == nullptr) continue;
            if (txn->active_) visibility_->RetireInFlight(core_, txn->id_);
            if (locks_ != nullptr) locks_->Release(txn->id_, txn->borrows_);
        }
        undo_.SetHorizonSource(nullptr);
        undo_.SetSettledSource(nullptr);
    }

    // The instance's schema version word (AT-S2), moved by a decide of a
    // transaction that wrote catalog rows before its borrows are released
    // (`Transaction::NoteWroteCatalog`, AT-S5e). Null - a fixture's shape -
    // moves nothing; the DDL path's own bump after the decide still runs.
    void SetSchemaWord(std::atomic<std::uint64_t>* word) noexcept { schema_word_ = word; }

    // **The instance's start stamps** (BTREE-AB-001 Q5 (a'), gate 2,
    // `sched/unit_stamps.hpp`): from here each `Begin` is stamped and this
    // core's word is published at each begin and end, so a removed leaf's
    // page is not freed while a transaction whose trail could name it is
    // unended. Before the first `Begin`; null stamps nothing.
    void SetUnitStamps(sched::UnitStamps* stamps) noexcept {
        unit_stamps_ = stamps;
        if (unit_stamps_ != nullptr) unit_stamps_->PublishTxns(core_, live_stamps_.Min());
    }

    // **The instance's queue of superseded values** (`owed_values.hpp`): what
    // `NoteOwed` notes for and a commit hands to. Before the first `Begin`,
    // and it must outlive this; null - a fixture's - notes nothing.
    void SetOwedValues(OwedValues* owed) noexcept { owed_values_ = owed; }
    OwedValues* owed_values() const noexcept { return owed_values_; }

    // **This core's log word** (WAL-AI-001, `wal::CheckpointAnchor::
    // TxnFloorSlot`): stored at each transaction end whose terminal record
    // was appended, to the lower of that record's LSN and the oldest unended
    // transaction's `TXN_BEGIN`, and by `RaiseLogFloor`. Null stores nothing.
    // `slot` must outlive this.
    void SetLogFloor(std::atomic<wal::Lsn>* slot) noexcept { log_floor_ = slot; }

    // **A rolled-back heap insert, reported** (DN-R2): called with the
    // relation's oid each time a compensation retires a slot on a heap data
    // page, so the slot release learns of a slot only a rollback left. The
    // dispatcher installs it (`HeapSpace::NoteDead`); empty, nothing is told.
    void SetHeapRetireObserver(std::function<void(std::uint32_t)> observer) {
        heap_retired_ = std::move(observer);
    }

    // How many `Transaction` objects this manager still holds, active or
    // not - a decided one leaves only at `Release`. A cell's reading: a
    // statement that begins a transaction of its own and never releases it
    // grows this for the life of the core (AT-S5e).
    std::size_t tracked_transactions() const noexcept { return live_.size(); }

    // Starts a transaction and takes its first read view. A view is a
    // snapshot LSN and tracks no set, so nothing here bounds how many are
    // live; the per-core in-flight table does (`kInFlightSlotsPerCore`,
    // refused `ResourceExhausted` past it).
    //
    // **`now_ns` stamps the view** (DF-S2), here and wherever a view that
    // will be held is minted or registered: the instant its minter already
    // has - a statement's head - on the instance's monotonic clock, never a
    // clock read of this manager's. It is what `read_horizon_age_us` is
    // read from, and nothing else: a statistic (DF-R3), `kNoMintStamp`
    // where the caller has no clock.
    StatusOr<Transaction*> Begin(IsolationLevel isolation, std::uint64_t now_ns = kNoMintStamp);

    // Re-mints the read view at a statement boundary. A no-op under
    // REPEATABLE READ, which is the entire difference between the two
    // levels (section 1) - stated as one branch in one function so it
    // cannot drift - and the view then keeps the stamp it was minted with.
    // What it does there is note that the view was handed out
    // (`Transaction::view_used`).
    Status StartStatement(Transaction& txn, std::uint64_t now_ns = kNoMintStamp);

    // **Takes a REPEATABLE READ transaction's view again**, for an advisory
    // lock's grant (`txn.md` §5a): what is read under the lock then includes
    // the key's earlier holders' commits. The caller has waited until the
    // snapshot ceiling covers them. Refused, the view untouched, once a
    // statement was handed the one it would replace `[quiet-wrong]`. A later
    // view only raises the bound the earlier one held, and no copy of that
    // one exists.
    Status RetakeView(Transaction& txn, std::uint64_t now_ns = kNoMintStamp);

    // Ends the transaction. The trail is dropped: a committed write needs
    // no compensation, and the undo records stay for readers whose
    // snapshots predate it.
    //
    // Appends TXN_COMMIT and applies `durability` when a WalManager was
    // given. Nothing here waits on a group commit - the caller owes the
    // client that acknowledgement and owns the wait, exactly as the
    // dispatcher's INSERT path already does.
    //
    // **`after_logged` runs once the commit record is in the log** (CL-R5) -
    // appended, and synced for `strict` - and before the publish, so the
    // caller can drop state that must outlive the record by exactly that much:
    // the assertion registry's pending set, which a checkpoint lists so a mount
    // can compensate an undecided transaction. It is not called when the
    // append or an inline sync failed. Appended is enough, durable is not
    // needed: a checkpoint that no longer lists the set lies after the commit
    // record in the one log, so a mount that reads that checkpoint reads the
    // commit too. A later `group` sync failure finds the set already dropped;
    // the log has stopped by then, and the mount compensates.
    using AfterLogged = std::function<void()>;
    StatusOr<wal::Lsn> Commit(Transaction& txn, wal::DurabilityClass durability,
                              const AfterLogged& after_logged = {});

    // **A `strict` commit in two halves** (BA-S7 part 2, BA-Q3 (b)): the
    // commit record is staged for the writer's sync and the marker set, and
    // nothing else - the transaction stays active, in flight and holding its
    // borrows, invisible to every snapshot on every core, across the park
    // the caller takes until the record is durable. `FinishDeferredCommit`
    // is the rest of `Commit`: the publish, the marker's lift, the retire
    // and the release, in `Commit`'s order. A failed first half leaves the
    // transaction as a failed `Commit` does; the caller owes an `Abort`. So
    // does a record the log stopped before it was durable: a failed sync
    // aborts on both paths (txn.md §6), and `Abort` lifts the marker.
    // `after_logged` runs once the record is staged - before its sync, unlike
    // a `strict` `Commit`'s - on `Commit`'s argument that appended is enough;
    // the abort a failed sync owes then finds the pending set already gone.
    StatusOr<wal::Lsn> CommitDeferred(Transaction& txn, const AfterLogged& after_logged = {});
    void FinishDeferredCommit(Transaction& txn);

    // ---- Re-locating a row whose address moved --------------------------
    //
    // A trail entry records where a row *was* - `(page_id, slot)` - because
    // that is what rollback needs to reach it, and for most of this engine's
    // life a row's address was stable for life (row_codec.hpp). A btree leaf
    // division breaks that: it moves half a leaf's tuples to another page and
    // renumbers the slots of the ones that stay
    // (`docs/spec/heap-and-tuple.md` §4.1), and since BD a row placed where
    // its key sorts shifts the rows after it a slot (BD-R2). Both run under
    // SQL, so when one runs mid-transaction, every entry this transaction
    // recorded earlier names a slot that is out of range or holds a
    // different row - and compensating that blindly is not a failed
    // rollback, it is a rollback that corrupts a row it never wrote.
    //
    // So compensation checks identity before it acts, and asks for the row's
    // current address when the check fails. The lookup lives outside this
    // class because finding a row by `(rel_oid, tuple key)` needs the catalog and
    // the relation's storage form, and `txn` deliberately knows neither -
    // `CommandDispatcher::LocateByTupleKey` is the implementation, installed here.
    //
    // Unset is a valid configuration: without it a moved row is reported
    // rather than compensated wrongly, which is the safe half of the same
    // rule.
    //
    // The location comes back with its leaf **held exclusive**, and the
    // compensation writes through that hold (btree.hpp `Location`).
    struct RowLocation {
        PageId page_id = kInvalidPageId;
        std::uint16_t slot = 0;
        storage::PageRef leaf;
    };
    // Passed to Abort rather than stored on the manager: the implementation
    // belongs to the dispatcher, which is shorter-lived than the manager it
    // borrows, so a stored callback capturing it would outlive its captures.
    using RowLocator = std::function<StatusOr<RowLocation>(std::uint32_t rel_oid,
                                                            std::uint64_t tuple_key)>;

    // Walks the trail **in reverse** emitting each compensation as an
    // ordinary logged page mutation (section 6), then TXN_ABORT with no
    // durability wait - a transaction whose abort record did not survive is
    // a transaction with no commit record, which recovery rolls back
    // anyway. Undo pages are not freed here; the undo purge recycles them.
    //
    // **A compensation that fails** is returned, and the transaction is not
    // ended: no `TXN_ABORT` is appended, the log is stopped, and the id stays
    // active and in flight, so its rows read as an undecided writer's until
    // the next mount's undo takes them (`txn.md` §6). Its borrows are released.
    Status Abort(Transaction& txn, const RowLocator& locate_row = {});

    // **A refused statement's spills, released so it can wait or re-run**
    // (BTREE-AC-001): when every trail entry above `mark` is a
    // `kVarHeapAppend` - the statement spilled values and placed no row -
    // each is compensated in reverse and popped, so the trail reads as it
    // did when the statement opened. Anything else above the mark is left
    // whole (a statement that wrote is never re-run). A release that fails
    // stops the walk with the unreleased entries kept, and is returned.
    // `last_undo_ptr_` is not moved back: the append records stay in the
    // chain, and a released slot released again is a no-op, so the
    // transaction still writes a commit record and a loser's undo is exact.
    // Entered holding no pin; a full pool drains rather than refuses, as in
    // `Abort`.
    Status ReleaseSpillsAbove(Transaction& txn, std::size_t mark);

    // ---- First-updater-wins (section 5) --------------------------------
    //
    // The verdict for writer `txn` over a tuple whose current header
    // carries `cur`:
    //
    //   kAlwaysVisibleTrxId  proceed - pre-existing or catalog-stamped row
    //   txn itself           proceed - my own earlier write; the new undo
    //                        record links to the old one, so rollback
    //                        unwinds both and lands on the original
    //   visible to my view   proceed - it committed before my read view, so
    //                        I am the first updater since it
    //   otherwise            **conflict** - still in flight, or committed
    //                        after my read view
    //
    // `tuple_key` only shapes the message, which is part of the wire contract
    // (section 5): "ERR TXN_CONFLICT retryable=1 row id=42 was written by
    // transaction 118".
    Status CheckWriteConflict(const Transaction& txn, std::uint64_t cur,
                              std::uint64_t tuple_key) const;

    // ---- The one place an undo record is appended (RV10) ----------------
    //
    // Sets `fields.txn_prev_undo_ptr` from `txn`, sets `fields.tuple key`, appends
    // through the log, and on success advances the transaction's head.
    //
    // It exists so no call site can forget the chain link. There are three
    // of them - overwrite, delete-mark and, since RV10, insert - and a
    // record written with a zero `txn_prev_undo_ptr` would silently
    // terminate the chain early, orphaning every record the transaction
    // wrote before it. That failure is invisible until a crash, which is
    // exactly the kind this engine centralizes rather than documents.
    //
    // `tuple_key` is passed separately rather than pre-set on `fields` for the
    // same reason: it is required for every type (`undo_page.hpp` - two of
    // the three carry no image to recover it from) and a parameter cannot
    // be left at its default by accident.
    //
    // **Does not stamp the tuple.** Whether the new record joins the
    // *version* chain is the caller's, and for `kInsert` it must not:
    // `txn.md` §3.6's visibility rule is that `undo_ptr == kNoUndoPtr`
    // means "inserted", so an insert's record is reachable through the
    // transaction chain alone.
    StatusOr<std::uint64_t> AppendUndo(Transaction& txn, UndoRecordFields fields,
                                       std::uint64_t tuple_key, std::span<const std::byte> image);

    // **AppendUndo in two halves, for an update's one record** (WAL-AE-001,
    // proof §1): `ReserveUndo` writes the record on the held undo page,
    // unlogged, and answers the fields as written (the chain link and the
    // key set); the caller logs it inside its UPDATE_ROW, stamps the page,
    // releases it, and only then calls `PublishUndo` - the head advances only
    // past a record the log has, as AppendUndo's does. Nothing may suspend
    // between the two: a checkpoint's begin record reads the head between
    // tasks on this core.
    struct UndoReservation {
        UndoLog::Reservation at;
        UndoRecordFields fields;
    };
    StatusOr<UndoReservation> ReserveUndo(Transaction& txn, UndoRecordFields fields,
                                          std::uint64_t tuple_key,
                                          std::span<const std::byte> image);
    void PublishUndo(Transaction& txn, std::uint64_t ptr) noexcept;

    // Runs ahead of every `AppendUndo`; a non-OK return fails that append
    // with nothing written, as a device error on the undo tail would.
    void SetBeforeUndoAppendForTest(std::function<Status(const UndoRecordFields&)> hook) {
        before_undo_append_for_test_ = std::move(hook);
    }

    // Records one write for rollback. Never fails: a trail entry is memory,
    // and a write that could not be recorded is a write that cannot be
    // undone - which is why the caller records *before* it mutates.
    void NoteInsert(Transaction& txn, std::uint32_t rel_oid, PageId page_id, std::uint16_t slot,
                    std::uint64_t tuple_key);
    void NoteOverwrite(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                       std::uint16_t slot, std::uint64_t tuple_key, std::uint64_t prior_trx_id,
                       std::uint64_t prior_undo_ptr, std::span<const std::byte> image);
    // Records a var-heap append so a rollback can release the slot it
    // wrote: **the undo record and the trail entry both**, which is why
    // this one returns a Status where its three siblings return void.
    //
    // `page_id`/`slot` are the **var-heap** address the tuple's cell now
    // points at, and `tuple_key` the row that pointed there - carried for the
    // diagnostic, never for an identity check, since a var-heap slot has no
    // Keystone word to check against.
    //
    // It writes the record here rather than leaving it to the caller for
    // the reason `AppendUndo` exists at all: an undo record is a link in
    // the transaction's chain (RV10), and a caller that appended the trail
    // entry and forgot the record would break the chain in a way nothing
    // notices until a crash. The three heap actions predate that argument
    // and still split the two calls; this one does not have to.
    Status NoteVarHeapAppend(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                             std::uint16_t slot, std::uint64_t tuple_key);

    void NoteDeleteMark(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                        std::uint16_t slot, std::uint64_t tuple_key, std::uint64_t prior_trx_id,
                        std::uint64_t prior_undo_ptr);
    // An insert placed over a tombstone: `deleter_trx_id` stamped the
    // tombstone, `prior_undo_ptr` is the link it carried and `image` its
    // bytes. The undo record is the caller's, appended before the page was
    // written (proof IO-2).
    void NoteInsertOver(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                        std::uint16_t slot, std::uint64_t tuple_key,
                        std::uint64_t deleter_trx_id, std::uint64_t prior_undo_ptr,
                        std::span<const std::byte> image);

    // **`[quiet-wrong]` Only once the write can no longer be taken back**
    // (VHEAP-AA-001 OW2): the spilled value at `first`, of `len` bytes, was
    // named by the version `txn` just replaced and is named by no newer one.
    // Noted earlier, a write that put the old version back would leave a live
    // value to be released.
    void NoteOwed(Transaction& txn, std::uint32_t rel_oid, varheap::VarHeapPtr first,
                  std::uint32_t len);

    // Runs between a mint's read of the ceiling and its store of the bound
    // (`stored` false), and again after the store.
    void SetMintSeamForTest(std::function<void(bool stored)> hook) {
        mint_seam_for_test_ = std::move(hook);
    }
    // Runs in an abort between its last compensation and its `TXN_ABORT`.
    void SetBeforeAbortRecordSeamForTest(std::function<void()> hook) {
        before_abort_seam_for_test_ = std::move(hook);
    }

    // The snapshot a reader hands the step VM.
    //
    // Qualified deliberately: `wal::ActiveTransactions::Snapshot()` is a
    // member function of this class, so inside it the bare name `Snapshot`
    // resolves to that function rather than to the type. The two meanings
    // are unrelated - one is a live-transaction list for a checkpoint, the
    // other is a read view plus its undo log - and the qualification is
    // what keeps them apart.
    txn::Snapshot SnapshotFor(const Transaction& txn) noexcept {
        txn::Snapshot snap;
        snap.view = txn.view();
        snap.undo = &undo_;
        return snap;
    }

    // A read view for a statement outside any transaction - autocommit's
    // read path. **Cannot fail**: a mint lowers this core's slot and reads
    // the instance's snapshot ceiling, nothing else.
    //
    // **A held snapshot**: the caller registers it (`AutocommitSnapshot`)
    // or holds it on a transaction (`Begin`, `StartStatement`), and this
    // core's slot is lowered to cover it *before* the ceiling is read, so
    // no reclamation pass can outrun it in the gap. A view that will be
    // neither takes `MintCheckView` instead.
    ReadView MintReadView(std::uint64_t own_trx_id) noexcept;

    // A **latest-state check view** (`visibility.hpp`, `foreign-keys.md`
    // §4): what a constraint check or a synchronous catalog resolution
    // reads under, with `writer_trx_id` as its own id so a transaction's
    // own pending rows satisfy its own constraints. Never registered and
    // never held across a park, so it holds nothing back: it does not
    // touch this core's slot, and the only thing a reclamation pass can do
    // to it is answer a committed writer "committed" a moment earlier.
    //
    // `const` because it is: the one thing a mint writes is this core's
    // slot, and only `MintReadView` lowers it - which is what lets a
    // catalog holding the manager `const` ask a latest-state question
    // (`Catalog::CheckNameFree`, AT-S17).
    ReadView MintCheckView(std::uint64_t writer_trx_id) const noexcept;

    // Frees a transaction the caller is done holding. Separate from
    // Commit/Abort on purpose: those end the transaction and leave the
    // object standing, so reading its id afterwards - which the reply to
    // the client does - is defined. Releasing one that is still active is
    // a no-op, because freeing it would dangle the holder's own pointer.
    void Release(Transaction& txn);

    // wal::ActiveTransactions. The ids in flight *right now*, for a
    // checkpoint's CHECKPOINT_BEGIN table (wal.md sections 11, 12).
    std::vector<wal::CheckpointActiveTxn> Snapshot() const override;
    void RaiseLogFloor(wal::Lsn newest) noexcept override;

    UndoLog& undo() noexcept { return undo_; }

    // Transactions still running. An ended-but-unreleased one is not
    // counted, and is already invisible to every read view.
    std::size_t ActiveCount() const noexcept;

    // Whether `trx_id` is still running **on any core of the instance**
    // (AX-S1): this core's in-flight table first, then every other core's
    // (`instance_visibility.hpp`'s "in-flight tables" note). A false answer
    // means "decided" - committed, or rolled back with every compensation
    // already applied, because `Abort` retires the id only after the trail
    // is undone - so an id that is not in flight is one no rollback is
    // coming for, on whichever core it ran.
    //
    // **Per-core until AX-S1**, when a transaction on another core answered
    // false; AX-S2 re-read its callers (`ScanAll`'s DT9 gate) and AX-S2b the
    // row wait.
    bool IsInFlight(std::uint64_t trx_id) const noexcept;

    // **This core publishes as many transactions as it can** - the cap
    // `Begin` refuses at (`kInFlightSlotsPerCore`). Read by the statement
    // that `Begin` refused for it, to wait for a slot (DJ-S3); a stale
    // answer only delays that wait's end by one poll.
    bool InFlightFull() const noexcept;

    // The instance's open-DDL count (`InstanceVisibility::AnyDdlOpen`).
    InstanceVisibility& visibility() const noexcept { return *visibility_; }
    // This core's id sequence, read by `SHOW META` (FD-S1).
    const TrxIdSequence& ids() const noexcept { return ids_; }

    // **`IsInFlight`'s partner** (AX-S2): no id below this is running on
    // any core and none will begin, for as long as the caller holds it -
    // the instance's floor candidate, whose comment carries the argument.
    std::uint64_t NoneInFlightBelow() const noexcept { return visibility_->FloorCandidate(); }

    // **The acknowledged-commit bound** (BA-R1c, `instance_visibility.hpp`):
    // whether a snapshot minted now covers commit LSN `lsn` - always, for
    // `wal::kNoLsn`.
    bool CeilingCovers(std::uint64_t lsn) const noexcept {
        return visibility_->SnapshotCeiling() >= lsn;
    }

    // A statement waiting until `CeilingCovers`: counted into this core's
    // waiters for its life, so a marker's lift kicks this core. Constructed
    // before the wait's own reads of the ceiling - `WaitUntil::await_ready`
    // and every poll after it - which is the order the header's argument
    // needs (a read before it, as a fast path, needs nothing); scoped, so a
    // frame destroyed mid-wait still counts itself out.
    class CeilingWait {
    public:
        explicit CeilingWait(const TransactionManager& manager) noexcept
            : visibility_(*manager.visibility_),
              core_(manager.core_),
              start_(std::chrono::steady_clock::now()) {
            visibility_.EnterCeilingWait(core_);
        }
        // BA-R0's ceiling count: one wait and its length, timed from the
        // registration, which every waiter takes before it reads the ceiling.
        ~CeilingWait() {
            visibility_.LeaveCeilingWait(core_);
            Contention::Add(Tally::kCeilingWaits);
            Contention::Add(Tally::kCeilingWaitNs, NsSince(start_));
        }
        CeilingWait(const CeilingWait&) = delete;
        CeilingWait& operator=(const CeilingWait&) = delete;

    private:
        InstanceVisibility& visibility_;
        std::uint32_t core_;
        std::chrono::steady_clock::time_point start_;
    };

    // ---- Reader registration (docs/workplan-reader-registration.md) -----
    //
    // Records that `view` is alive until the returned lease dies, so
    // ReadHorizon() can account for it. Who must register: a holder whose
    // view can read a *superseded* version - walk an undo chain, or filter
    // a catalog read - across a park. Live transactions are already
    // accounted for through `live_`; latest-state check views and views
    // that never outlive one synchronous span need no lease (the workplan's
    // table states the rule and the exemptions' proofs).
    //
    // OutOfSpace past kMaxRegisteredReaders: a reader the registry cannot
    // see is a reader a purge would purge under, so the bound refuses the
    // reader, never the accounting.
    StatusOr<ReaderLease> RegisterReader(const ReadView& view,
                                         std::uint64_t now_ns = kNoMintStamp);

    // **Re-points a held lease at a newer view** (CS-R3): a `READ ONLY`
    // transaction's `READ COMMITTED` statement boundary. The slot stays
    // registered throughout - it holds the older, lower snapshot until the
    // store below - so there is no instant at which this core announces no
    // reader for the holder, the window a release-and-register would open.
    // `view` must be minted by `MintReadView` on this manager, which lowered
    // the core's bound before it read the ceiling, and `lease` must be one
    // this manager handed out.
    void RefreshReader(const ReaderLease& lease, const ReadView& view,
                       std::uint64_t now_ns = kNoMintStamp) noexcept;

    // ---- Unpinning the instance's commit-order floor (AN-R13, AN-S1b) ----
    //
    // What `MaybeBurnIdleBlock` answered.
    enum class BurnOutcome : std::uint8_t {
        // This core is not what the floor is waiting on, or it is still
        // running transactions, or the window has not grown enough to pay
        // for a burn. The overwhelmingly common answer.
        kNotNeeded,
        // The window was burned; this core's cursor is at the high-water
        // and the floor is free to pass every id below it.
        kBurned,
    };

    // Burns this core's unspent id block when the instance's commit-order
    // floor is waiting on it and it has stopped issuing (AN-R13's marked
    // exit). Cheap and false-answering in every ordinary state: one atomic
    // load and a comparison when this core is busy or not the binding one.
    //
    // "Has stopped issuing" is `ids_.peek()` not having moved since the
    // previous call, which is exact rather than approximate - `Next()` has
    // one caller, `Begin` - and costs no counter.
    //
    // Called from the `system`-group tick on every core. A burn is a carve
    // - a superblock write and a sync, on any core since AT-S10b - or, in a
    // served instance, a window cut from the durable lead that costs neither
    // (FA-S4). Gated on the commit window having grown rather than on
    // idleness alone either way: an instance whose window drains has nothing
    // to buy, and a burn discards ids.
    BurnOutcome MaybeBurnIdleBlock();

    // The early carve (BA-S13, `TrxIdSequence::CarveAheadIfLow`), on the
    // same `system`-group tick: the next block carved once three-quarters
    // of this core's window is issued. A failure is the next tick's to
    // retry - the `Begin` that drains the window carves for itself.
    // **Nothing in a served instance**, whose sequences cut from the durable
    // lead core 0's tick maintains (FA-S4, `TrxIdSequence::MaintainLead`):
    // the sequence answers at once. It carves for a sequence with no lead -
    // the two-core rig's.
    //
    // **Only on a core that issued since the previous tick**, the first
    // tick counting as one: an idle core would carve a block its next burn
    // drops.
    void CarveAheadIfLow() {
        const std::uint64_t cursor = ids_.peek();
        const bool issued = cursor != last_ahead_cursor_;
        last_ahead_cursor_ = cursor;
        if (issued) (void)ids_.CarveAheadIfLow();
    }

    // **The oldest snapshot LSN any live reader on any core holds**
    // (AN-R3, AN-Q4): the minimum over every core's published bound, which
    // this core publishes from its active transactions' views and its
    // leased readers. `UINT64_MAX` with no readers anywhere.
    //
    // An LSN, not a trx id, and instance-wide, not per-core. What it
    // licenses: a version superseded by a transaction whose commit LSN is
    // at or below it is invisible to every live view - each sees the
    // superseding writer - and to every future view, since a mint never
    // reads a ceiling below a live snapshot. A commit above it proves
    // nothing and its versions must stay. `ResolvedForEveryReader` is that
    // test per transaction, with the floor's branch beside it.
    std::uint64_t ReadHorizon() const noexcept;

    // Whether every live and future reader sees `trx_id` as committed, so a
    // version it superseded - or a delete-mark it set - can go. Two
    // branches, the same two `ReadView::Visible` decides by: below the
    // floor, or in the window at or below `ReadHorizon()`. False for a
    // transaction that is live, aborted, or committed above some live
    // snapshot. The delete-mark purges and `CREATE INDEX`'s backfill ask it.
    bool ResolvedForEveryReader(std::uint64_t trx_id) const;

    // **What `ResolvedForEveryReader` can change its answer on** (BP-H11):
    // the floor, the pending-commit bound, and the horizon capped at the
    // commit ceiling - so the bound moves with commits only while no reader
    // holds it, and stands still under an open older reader. A purge that
    // left a mark has nothing to retire until one of these moves.
    struct Settlement {
        std::uint64_t floor;
        std::uint64_t horizon;
        std::uint64_t pending;
        bool operator==(const Settlement&) const = default;
    };
    Settlement SettlementNow() const noexcept;

    // Whether a page of this core's undo log can be reused, by the writers
    // whose records it holds: `ResolvedForEveryReader` for each, under one
    // hold of the window. `[quiet-wrong]`; the argument is `undo_log.hpp`'s
    // purge note.
    UndoWriters UndoWritersSettled(std::span<const std::uint64_t> writers) const;

private:
    friend class ReaderLease;

    std::function<Status(const UndoRecordFields&)> before_undo_append_for_test_;

    // The part of a commit after its record is appended, shared by `Commit`
    // and `FinishDeferredCommit`.
    void FinishCommitBody(Transaction& txn, wal::Lsn lsn,
                          std::optional<InstanceVisibility::PendingCommit>& pending);
    void UnregisterReader(std::uint32_t slot) noexcept;
    Status Compensate(const TrailEntry& entry, std::uint64_t trx_id,
                      const RowLocator& locate_row);

    // Republishes what this core contributes to the instance's three
    // bounds: its oldest live snapshot LSN (the horizon's term), the
    // sequence's cursor and the oldest transaction still running (the
    // floor's two terms). All three move on Begin, Commit and Abort; the
    // first also on a READ COMMITTED statement boundary and on a reader
    // registering or releasing.
    void PublishCoreBounds() noexcept;

    // `txn`'s view taken again and the bounds republished: `StartStatement`'s
    // under READ COMMITTED, and `RetakeView`'s.
    void Remint(Transaction& txn, std::uint64_t now_ns);
    // The log word's store (`SetLogFloor`): `appended` is a record's LSN, an
    // ended transaction's commit or abort record or `RaiseLogFloor`'s.
    void PublishLogFloor(wal::Lsn appended) noexcept;

    // The lowest id among transactions running **on this core**, or
    // `UINT64_MAX` with none: this core's floor term, which
    // `PublishCoreBounds` publishes. **Private since AX-S2**, because a
    // per-core bound that reads like the instance's is what DT9's scan took
    // by mistake; `NoneInFlightBelow()` is the instance's.
    std::uint64_t OldestActiveTrxId() const noexcept;

    // The horizon's term: the oldest `snapshot_lsn` over this core's active
    // transactions and leased readers, `kUnboundedBound` with none - and the
    // stamp of the view that holds it (`HeldBound`).
    HeldBound LocalSnapshotBound() const noexcept;

    TrxIdSequence& ids_;
    UndoLog& undo_;
    storage::PageStore& store_;
    wal::WalManager* wal_;
    // The visibility this manager owns when it was handed none; declared
    // before `visibility_` because that pointer is initialised from it.
    std::unique_ptr<InstanceVisibility> own_visibility_;
    InstanceVisibility* visibility_;
    std::uint32_t core_;
    // The instance lock table (AO-R2), borrowed on `visibility_`'s terms.
    // Null (a fixture's shape) means a decide releases nothing.
    LockTable* locks_ = nullptr;
    void MoveSchemaWordIfCatalogWriter(const Transaction& txn) noexcept;
    std::atomic<std::uint64_t>* schema_word_ = nullptr;  // AT-S5e
    std::function<void(std::uint32_t)> heap_retired_;   // DN-R2

    // `ids_.peek()` as `MaybeBurnIdleBlock` last saw it. Equal on two
    // consecutive ticks means this core issued nothing between them, which
    // is what "idle" means for a floor bound that only moves when ids are
    // issued.
    std::uint64_t last_burn_cursor_ = 0;
    // `ids_.peek()` as `CarveAheadIfLow` last saw it. The first tick only
    // records it: a core that has issued nothing yet has nothing to run dry.
    std::uint64_t last_ahead_cursor_ = std::numeric_limits<std::uint64_t>::max();

    // How large the commit window must be before a burn is worth a
    // superblock write or a granted block. `[PROPOSED]`, not measured:
    // four reclamation thresholds, so an instance whose floor is moving
    // never reaches it and one whose floor is pinned reaches it quickly.
    static constexpr std::size_t kBurnWindowThreshold = 4096;

    // Live transactions, in id order. A vector because the set is the size
    // of the sessions holding one, and a scan over it beats a hash for the
    // walks that read it - the oldest live id on every Begin, Commit and
    // Abort, and the Cabin's "anything in flight" bit on every mint.
    std::vector<std::unique_ptr<Transaction>> live_;
    // Gate 2 (`sched/unit_stamps.hpp`): the start stamps of this core's
    // unended transactions, and the instance's words they are published to.
    sched::UnitStamps* unit_stamps_ = nullptr;
    sched::LiveStamps live_stamps_;
    std::atomic<wal::Lsn>* log_floor_ = nullptr;  // WAL-AI-001
    OwedValues* owed_values_ = nullptr;
    std::function<void(bool)> mint_seam_for_test_;
    std::function<void()> before_abort_seam_for_test_;
    void EndStamp(Transaction& txn) noexcept;

    // Leased readers: slot value is the view's `snapshot_lsn`, and the
    // bitmap beside it says which slots are held - the value itself
    // carries no free/held meaning, because **a view can genuinely bound
    // at 0** (a fresh instance that has published no commit mints
    // `snapshot_lsn == 0`). Register scans four words for a zero bit,
    // release clears one: O(1), no allocation, per read_view.hpp's POD
    // rule. `LocalSnapshotBound()` visits only set bits.
    std::array<std::uint64_t, kMaxRegisteredReaders> reader_slots_{};
    std::array<std::uint64_t, kMaxRegisteredReaders / 64> reader_used_{};
    // One bit per word of `reader_used_` (FB-S1): `reader_words_` set where
    // the word holds any slot, `reader_full_` where it holds all 64, kept by
    // register and release, so a register finds a free word and a bound
    // visits only held words.
    std::uint64_t reader_words_ = 0;
    std::uint64_t reader_full_ = 0;
    // Each held slot's stamp (`Begin`'s `now_ns`), beside its LSN.
    std::array<std::uint64_t, kMaxRegisteredReaders> reader_minted_ns_{};
};

inline void ReaderLease::Release() noexcept {
    if (mgr_ == nullptr) return;
    mgr_->UnregisterReader(slot_);
    mgr_ = nullptr;
}

// A snapshot plus the registration that keeps a purge honest about it.
// The snapshot half stays the same POD as ever - copy `snap` freely into
// whatever the executor wants; what the lease tracks is the *holding*,
// and it ends with this object. Move-only because the lease is.
struct LeasedSnapshot {
    Snapshot snap;
    ReaderLease lease;
};

// The view a statement outside any transaction reads at: everything
// committed on this manager's core, nothing in flight. The free-function
// sibling of `SnapshotFor(const Transaction&)` above, and it lives here
// for the same reason that one does: one seam is where a future second
// caller will look.
//
// Registered by construction, on the seam and not at the call sites: a
// reader that outlives its statement across a park is exactly the reader
// `live_` cannot name. Transactions need none: `live_` is their record.
//
// **The lease is load-bearing since BA-S15.** A `SELECT`'s walk yields
// between slices and keeps this snapshot across every suspension
// (`server::SelectRun`), so it is a reader held across a park - the one a
// purge could not otherwise see. It was structural until then: the
// statement returned its outcome, dropping this object, before
// `DispatchAsync` awaited anything, and the lease was kept as the invariant
// to re-check the day the executor gained a suspension point.
//
// A null manager answers the default snapshot with an empty lease: every
// writer visible, no undo log, which is the pre-MVCC engine exactly and
// what a caller without a manager got before - and nothing to register,
// because with no manager there is no purge either.
inline StatusOr<LeasedSnapshot> AutocommitSnapshot(TransactionManager* manager,
                                                   std::uint64_t now_ns = kNoMintStamp) {
    if (manager == nullptr) return LeasedSnapshot{};
    const ReadView view = manager->MintReadView(kNoTrxId);
    auto lease = manager->RegisterReader(view, now_ns);
    if (!lease.ok()) return lease.status();
    LeasedSnapshot out;
    out.snap.view = view;
    out.snap.undo = &manager->undo();
    out.lease = std::move(lease.value());
    return out;
}

}  // namespace kds::txn
