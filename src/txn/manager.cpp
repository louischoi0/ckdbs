#include "kds/txn/manager.hpp"

#include <optional>

#include <algorithm>
#include <cassert>
#include <bit>
#include <limits>
#include <cctype>
#include <string>
#include <utility>

#include "kds/base/contention.hpp"
#include "kds/stats/txn_stats.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/txn/row_compensation.hpp"
#include "kds/txn/varheap_release.hpp"  // a rolled-back spill is released, not retired
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stamp_audit.hpp"

namespace kds::txn {

namespace {

std::string Folded(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c == '-' || c == '_') c = ' ';
    }
    // Collapse runs of spaces, so "repeatable  read" parses like the
    // one-space spelling. A config file is written by hand.
    std::string collapsed;
    bool in_space = false;
    for (char c : out) {
        if (c == ' ') {
            if (!in_space && !collapsed.empty()) collapsed.push_back(' ');
            in_space = true;
            continue;
        }
        in_space = false;
        collapsed.push_back(c);
    }
    while (!collapsed.empty() && collapsed.back() == ' ') collapsed.pop_back();
    return collapsed;
}

}  // namespace

const char* IsolationLevelName(IsolationLevel level) noexcept {
    switch (level) {
        case IsolationLevel::kReadCommitted:
            return "read committed";
        case IsolationLevel::kRepeatableRead:
            return "repeatable read";
    }
    return "unknown";
}

StatusOr<IsolationLevel> ParseIsolationLevel(std::string_view text) {
    const std::string folded = Folded(text);
    if (folded == "read committed" || folded == "rc") return IsolationLevel::kReadCommitted;
    if (folded == "repeatable read" || folded == "rr") return IsolationLevel::kRepeatableRead;
    if (folded == "serializable") {
        // Out of scope and **not** [OPEN] (section 1): the lock family has
        // no **predicate** lock - its finest fence is a range, a bounded
        // key interval, which cannot express "every row a `WHERE` matches"
        // over a non-key column - and SSI's alternative needs per-row read
        // tracking that nothing records.
        return Status::Unsupported(
            "SERIALIZABLE is out of scope: it needs predicate locking or read-tracking, and this "
            "engine's lock family fences key intervals rather than predicates and tracks no "
            "row-level reads");
    }
    if (folded == "read uncommitted" || folded == "ru") {
        // Not supported, by the operator's word on D1 (2026-09-28): the
        // engine offers two levels, RC and RR. Refused by name rather than
        // as an unknown spelling - it is a level SQL defines and this
        // engine declines, not a typo - and `Unsupported` because a client
        // that waits for it waits forever: the mechanism would be cheap
        // (no `xmax`, the newest version is the page's), the answer is no.
        return Status::Unsupported(
            "READ UNCOMMITTED is not supported: this engine offers exactly two isolation levels, "
            "READ COMMITTED and REPEATABLE READ, and a read of uncommitted data is neither");
    }
    return Status::InvalidArgument("unknown isolation level '" + std::string(text) +
                                   "'; expected 'read committed' or 'repeatable read'");
}

ReadView TransactionManager::MintCheckView(std::uint64_t own_trx_id) const noexcept {
    ReadView view;
    // The ceiling every commit at or below which is already in the window
    // (AN-R9): one load, and the whole of what a snapshot is.
    view.snapshot_lsn = visibility_->SnapshotCeiling();
    view.own_trx_id = own_trx_id;
    view.visibility = visibility_;
    // The Cabin's bit (cabin.md section 6a): a set may not be banked from a
    // view that could not see a transaction in flight, on any core, since
    // one store serves every core. `AnyUnresolved` is the whole answer
    // (BP-H4): every `Begin` publishes its core's oldest unresolved id
    // before it returns, and every end republishes after `active_` drops,
    // so another active transaction on this core already makes it true. It
    // counts this view's own transaction too, which only errs toward
    // declining a bank. No null test: a manager handed no instance builds
    // its own (`manager.hpp`'s constructor).
    view.in_flight_at_mint = visibility_->AnyUnresolved();
    return view;
}

ReadView TransactionManager::MintReadView(std::uint64_t own_trx_id) noexcept {
    // **A held snapshot is announced before it is taken** (AN-8 §8.5 C1,
    // `instance_visibility.hpp`'s "reclamation" note). Between this mint
    // and the publication that follows it - after a WAL append in `Begin`,
    // inside `RegisterReader` for an autocommit statement - a pass on
    // another core would otherwise see no reader on this core, drop an
    // entry above the ceiling this is about to read, and raise the floor
    // past it; the view would then answer that transaction committed at an
    // LSN above its own snapshot. Lowering the slot to a value at or below
    // the ceiling first closes that: a pass that misses this store is
    // ordered before it, and the ceiling read below is ordered after, so
    // whatever that pass dropped the ceiling already covers. The next
    // `PublishCoreBounds` recomputes the slot exactly.
    const std::uint64_t ceiling = visibility_->SnapshotCeiling();
    if (mint_seam_for_test_) [[unlikely]] mint_seam_for_test_(false);
    visibility_->LowerSnapshotBound(core_, ceiling);
    if (mint_seam_for_test_) [[unlikely]] mint_seam_for_test_(true);
    return MintCheckView(own_trx_id);
}

bool TransactionManager::InFlightFull() const noexcept { return visibility_->InFlightFull(core_); }

StatusOr<Transaction*> TransactionManager::Begin(IsolationLevel isolation,
                                                 std::uint64_t now_ns) {
    // **Refused before anything is spent** (AX-R4): a transaction this core
    // cannot publish would read as not in flight on every other core while
    // it runs, so past the cap there is no transaction rather than an
    // unpublished one. Asked before the id is issued and the begin record
    // appended, so a refusal leaves neither behind.
    if (visibility_->InFlightFull(core_)) {
        return Status::ResourceExhausted(
            "core " + std::to_string(core_) + " already has " +
            std::to_string(kInFlightSlotsPerCore) +
            " transactions in flight, the most one core publishes (kInFlightSlotsPerCore)");
    }
    auto id = ids_.Next();
    if (!id.ok()) return id.status();

    auto txn = std::make_unique<Transaction>();
    txn->id_ = id.value();
    txn->isolation_ = isolation;
    txn->active_ = true;
    txn->view_ = MintReadView(id.value());
    txn->view_minted_ns_ = now_ns;

    if (wal_ != nullptr) {
        auto begun = wal_->Append(wal::RecordSpec{wal::RecordType::kTxnBegin, id.value()});
        if (!begun.ok()) {
            // The mint lowered this core's slot for a view nothing will
            // hold; recomputed here rather than left stale-low until the
            // next publication, which on an idle core could be a while.
            PublishCoreBounds();
            return begun.status();
        }
        txn->begin_lsn_ = begun.value();
    }

    live_.push_back(std::move(txn));
    // **In flight for every core from here** (AX-R2): after the begin
    // record and the push, so a failure of either publishes nothing to take
    // back, and before the handle is returned, so nothing this transaction
    // writes can be read anywhere before its id answers "in flight".
    visibility_->PublishInFlight(core_, live_.back()->id_);
    // Gate 2's stamp (`sched/unit_stamps.hpp`), before the handle is
    // returned and so before this transaction can write a leaf.
    if (unit_stamps_ != nullptr) {
        const std::uint64_t stamp = unit_stamps_->Now();
        live_.back()->unit_stamp_ = stamp;
        live_stamps_.Enter(stamp);
        unit_stamps_->PublishTxns(core_, live_stamps_.Min());
    }
    // After the push: `OldestActiveTrxId()` and `LocalSnapshotBound()` read
    // `live_`, and this transaction is exactly what may have lowered both.
    PublishCoreBounds();
    return live_.back().get();
}

Status TransactionManager::StartStatement(Transaction& txn, std::uint64_t now_ns) {
    if (!txn.active_) {
        return Status::InvalidArgument("transaction " + std::to_string(txn.id_) +
                                       " is no longer active");
    }
    // **The entire difference between the two levels**, in one branch:
    // REPEATABLE READ holds the view it took at BEGIN, READ COMMITTED takes
    // a fresh one so the statement sees everything committed before it
    // began.
    if (txn.isolation_ == IsolationLevel::kRepeatableRead) {
        txn.view_used_ = true;
        return Status::OK();
    }
    Remint(txn, now_ns);
    return Status::OK();
}

Status TransactionManager::RetakeView(Transaction& txn, std::uint64_t now_ns) {
    if (!txn.active_ || txn.isolation_ != IsolationLevel::kRepeatableRead || txn.view_used_) {
        return Status::InvalidArgument("the view of transaction " + std::to_string(txn.id_) +
                                       " cannot be taken again");
    }
    Remint(txn, now_ns);
    return Status::OK();
}

void TransactionManager::Remint(Transaction& txn, std::uint64_t now_ns) {
    txn.view_ = MintReadView(txn.id_);
    txn.view_minted_ns_ = now_ns;
    // The view this transaction held is gone, and it may have been the one
    // holding this core's snapshot bound down. A bound left stale-low costs
    // retention, never correctness, but an RC session that never ends would
    // then pin the instance at its first statement's snapshot for its life.
    PublishCoreBounds();
}

Status TransactionManager::CheckWriteConflict(const Transaction& txn, std::uint64_t cur,
                                              std::uint64_t tuple_key) const {
    assert(txn.ViewHandedOut());
    if (cur == kAlwaysVisibleTrxId) return Status::OK();
    if (cur == txn.id_) {
        // My own earlier write. The new undo record links to the old one,
        // so a rollback unwinds both and lands on the original.
        return Status::OK();
    }
    if (txn.view_.Visible(cur)) return Status::OK();

    // Either still in flight, or committed after my read view. Under
    // REPEATABLE READ this is exactly first-updater-wins; under READ
    // COMMITTED the arm can still fire in the narrow window between a
    // statement's snapshot and its write, and KDS aborts retryably rather
    // than re-reading (section 5).
    //
    // The message is part of the wire contract, not a diagnostic.
    return Status::TxnConflict("row id=" + std::to_string(tuple_key) + " was written by transaction " +
                               std::to_string(cur));
}

void TransactionManager::NoteInsert(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                                    std::uint16_t slot, std::uint64_t tuple_key) {
    TrailEntry entry;
    entry.action = TrailAction::kInsert;
    entry.rel_oid = rel_oid;
    entry.page_id = page_id;
    entry.slot = slot;
    entry.tuple_key = tuple_key;
    txn.trail_.push_back(std::move(entry));
}

void TransactionManager::NoteOverwrite(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                                       std::uint16_t slot, std::uint64_t tuple_key,
                                       std::uint64_t prior_trx_id, std::uint64_t prior_undo_ptr,
                                       std::span<const std::byte> image) {
    TrailEntry entry;
    entry.action = TrailAction::kOverwrite;
    entry.rel_oid = rel_oid;
    entry.page_id = page_id;
    entry.slot = slot;
    entry.tuple_key = tuple_key;
    entry.prior_trx_id = prior_trx_id;
    entry.prior_undo_ptr = prior_undo_ptr;
    entry.image.assign(image.begin(), image.end());
    txn.trail_.push_back(std::move(entry));
}

void TransactionManager::NoteOwed(Transaction& txn, std::uint32_t rel_oid,
                                  varheap::VarHeapPtr first, std::uint32_t len) {
    if (owed_values_ != nullptr) txn.owed_.push_back(OwedValue{rel_oid, len, first});
}

Status TransactionManager::NoteVarHeapAppend(Transaction& txn, std::uint32_t rel_oid,
                                             PageId page_id, std::uint16_t slot,
                                             std::uint64_t tuple_key) {
    // No prior version and no image: an append supersedes nothing, and
    // there is nothing to restore - releasing the slot is the whole
    // compensation. The record exists to be a link in the transaction's
    // chain, which is RV10's argument for kInsert verbatim
    // (undo_page.hpp).
    UndoRecordFields rec{};
    rec.prior_trx_id = kNoTrxId;
    rec.prior_undo_ptr = kNoUndoPtr;
    rec.target_page_id = page_id;  // a kVarHeap page, not a heap one
    rec.target_slot = slot;
    rec.type = static_cast<std::uint8_t>(UndoRecordType::kVarHeapAppend);
    if (auto ptr = AppendUndo(txn, rec, tuple_key, {}); !ptr.ok()) return ptr.status();

    TrailEntry entry;
    entry.action = TrailAction::kVarHeapAppend;
    entry.rel_oid = rel_oid;
    entry.page_id = page_id;
    entry.slot = slot;
    entry.tuple_key = tuple_key;
    txn.trail_.push_back(std::move(entry));
    return Status::OK();
}

void TransactionManager::NoteDeleteMark(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                                        std::uint16_t slot, std::uint64_t tuple_key,
                                        std::uint64_t prior_trx_id,
                                        std::uint64_t prior_undo_ptr) {
    TrailEntry entry;
    entry.action = TrailAction::kDeleteMark;
    entry.rel_oid = rel_oid;
    entry.page_id = page_id;
    entry.slot = slot;
    entry.tuple_key = tuple_key;
    entry.prior_trx_id = prior_trx_id;
    entry.prior_undo_ptr = prior_undo_ptr;
    txn.trail_.push_back(std::move(entry));
}

void TransactionManager::NoteInsertOver(Transaction& txn, std::uint32_t rel_oid, PageId page_id,
                                        std::uint16_t slot, std::uint64_t tuple_key,
                                        std::uint64_t deleter_trx_id,
                                        std::uint64_t prior_undo_ptr,
                                        std::span<const std::byte> image) {
    TrailEntry entry;
    entry.action = TrailAction::kInsertOver;
    entry.rel_oid = rel_oid;
    entry.page_id = page_id;
    entry.slot = slot;
    entry.tuple_key = tuple_key;
    entry.prior_trx_id = deleter_trx_id;
    entry.prior_undo_ptr = prior_undo_ptr;
    entry.image.assign(image.begin(), image.end());
    txn.trail_.push_back(std::move(entry));
}

void TransactionManager::MoveSchemaWordIfCatalogWriter(const Transaction& txn) noexcept {
    if (txn.wrote_catalog_ && schema_word_ != nullptr) {
        Contention::Add(Tally::kWordMovesResolve);
        schema_word_->fetch_add(1, std::memory_order_acq_rel);
    }
}

// The part of a commit after its record is appended: shared by `Commit`
// and a deferred commit's second half, so the two can never order the
// publish, the lift, the retire and the release differently.
void TransactionManager::FinishCommitBody(Transaction& txn, wal::Lsn lsn,
                                          std::optional<InstanceVisibility::PendingCommit>& pending) {
    // Dropped, not kept: a committed write needs no compensation, and the
    // undo records stay behind for readers whose snapshots predate it.
    //
    // Nothing is said to the undo log. Its pages are shared by every
    // transaction (undo_log.hpp), so a transaction ending releases nothing
    // and reserves nothing to release - what it does do is stop bounding
    // the floor and publish its commit LSN, either of which lets a later
    // growth recycle its pages.
    txn.trail_.clear();

    // **The window entry goes in before the in-flight set lets go**
    // (AN-R2, AN-R9): there is no instant where the transaction is in
    // neither record, so where a map insert sits cannot move visibility on
    // its own. On the unlogged path `lsn` is `kNoLsn`, which the window
    // reads as "the next position in commit order" - an unlogged instance
    // has no record to take an order from and this is that order's only
    // home. The marker lifts with `pending` at the end of this function,
    // after the entry and the ceiling are both in.
    visibility_->PublishCommit(txn.id_, lsn);
    // After the entry, so the driver that asks about this id finds it
    // committed: absent, a decided id reads as resolved (OW4).
    if (!txn.owed_.empty()) owed_values_->Add(txn.id_, std::exchange(txn.owed_, {}));
    txn.active_ = false;
    PublishLogFloor(lsn);
    EndStamp(txn);  // the trail is cleared above
    stats::TxnStats::Count(core_, stats::TxnEnd::kCommit);  // DF-Q13 (a)
    PublishCoreBounds();
    // **The marker lifts before the borrows go** (AT-S5e), the order AO-R6
    // below states: a waiter
    // this release wakes on another core can mint a view at once - a
    // `CREATE ASSERTION` granted the relation mints its build's - and with
    // the marker still set that view is capped below this commit, reading
    // the rows it just made visible as not yet committed. The entry and the
    // ceiling are both in by here, which is all the marker was for.
    pending.reset();
    // **Out of the in-flight table here, and both neighbours are
    // load-bearing** (AX-R2). After the window entry *and* the marker, so a
    // peer that finds the id gone - a writer parked on it, re-running at
    // once - mints a view that sees this commit, rather than one still
    // capped below it that refuses the write it was waiting to make: AN-R9's
    // "no instant in neither record" for every core. Before the schema word
    // and the borrows, so a peer woken by either finds this transaction
    // decided - an open `DROP INDEX`'s mark read as settled, not as live.
    visibility_->RetireInFlight(core_, txn.id_);
    // And the schema word, when this transaction wrote the catalog (AT-S5e):
    // before the release, so a writer it wakes cannot re-run through a
    // boundary that predates the decide.
    MoveSchemaWordIfCatalogWriter(txn);
    // **The borrows go last** (AO-R6). After the window entry and after
    // `active_` falls, so a waiter this wakes re-checks against a
    // transaction it can already see as committed. Releasing first would
    // let the woken writer read a holder that is decided in fact and
    // in-flight to every observer, and refuse itself for a conflict that no
    // longer exists.
    if (locks_ != nullptr) locks_->Release(txn.id_, txn.borrows_);
}

StatusOr<wal::Lsn> TransactionManager::CommitDeferred(Transaction& txn,
                                                      const AfterLogged& after_logged) {
    if (!txn.active_) {
        return Status::InvalidArgument("transaction " + std::to_string(txn.id_) +
                                       " is no longer active");
    }
    if (wal_ == nullptr) {
        return Status::InvalidArgument("a deferred commit needs a log to stage its record in");
    }
    // Before the append, as `Commit` sets its marker (AN-R9).
    txn.deferred_marker_.emplace(*visibility_, core_);
    auto staged = wal_->StageStrictCommit(txn.id_);
    if (!staged.ok()) {
        // The borrows stay held, as on `Commit`'s failure: the caller aborts.
        txn.deferred_marker_.reset();
        return staged.status();
    }
    txn.deferred_lsn_ = staged.value();
    if (after_logged) after_logged();
    return staged.value();
}

void TransactionManager::FinishDeferredCommit(Transaction& txn) {
    if (!txn.deferred_marker_.has_value()) return;  // finished already
    FinishCommitBody(txn, txn.deferred_lsn_, txn.deferred_marker_);
}

StatusOr<wal::Lsn> TransactionManager::Commit(Transaction& txn,
                                              wal::DurabilityClass durability,
                                              const AfterLogged& after_logged) {
    if (!txn.active_ || txn.uncompensated_) {
        // Ended, or left undecided by a rollback that could not finish
        // (`Abort`): neither commits.
        return Status::InvalidArgument("transaction " + std::to_string(txn.id_) +
                                       " is no longer active");
    }
    wal::Lsn lsn = wal::kNoLsn;
    // **Before the append** (AN-R9, `instance_visibility.hpp`'s "snapshot
    // ceiling" note): from here until the marker is released, no snapshot
    // minted on any core covers the LSN this commit is about to be
    // assigned. Set before rather than after the append, because the gap
    // between the append returning and a marker being stored is exactly
    // the interval AN-Q3 names, and a marker stored inside it closes
    // nothing. Released on every exit, including a throw: a marker left
    // set caps every mint on the instance for good.
    std::optional<InstanceVisibility::PendingCommit> pending;
    pending.emplace(*visibility_, core_);
    if (wal_ != nullptr) {
        auto committed = wal_->Commit(txn.id_, durability);
        // **The borrows stay held here, and that is the contract, not an
        // oversight** (AO-R6). The append failed, so this transaction is
        // still active and may yet be rolled back; releasing its tenancies
        // now would admit another writer to rows this one can still undo.
        // The caller owes an `Abort`, which releases them - the
        // dispatcher's failed-commit path and the autocommit write scope's
        // (`AbortOwnedScope`) both do.
        if (!committed.ok()) return committed.status();
        lsn = committed.value();
    }
    if (after_logged) after_logged();

    FinishCommitBody(txn, lsn, pending);
    return lsn;
}

Status TransactionManager::Compensate(const TrailEntry& entry, std::uint64_t trx_id,
                                      const RowLocator& locate_row) {
    // ---- The var-heap arm, before everything else ------------------------
    //
    // A spilled value is compensated by releasing its slot, and **nothing
    // below applies to it**: the address names a kVarHeap page, so there is
    // no Keystone word to probe, no row that could have moved, and no
    // `heap::PageView` that may legally be built over those bytes. Handled
    // here rather than as a fourth case in the switch, because the switch
    // is already past two things this action must not do.
    //
    // Idempotent, like every compensation: `PageRelease` answers OK on a
    // slot already released, so a crash mid-rollback replays this safely
    // (recovery_undo.hpp - no CLR).
    if (entry.action == TrailAction::kVarHeapAppend) {
        // `trx_id`, not kNoTxnId, on SLOT_RETIRE's argument (txn.md §6): a
        // rollback compensation is owned by the aborting transaction and
        // must be visible to recovery's analysis phase.
        auto released = ReleaseVarHeapSlot(store_, wal_, trx_id, entry.page_id, entry.slot);
        if (!released.ok()) return released.status();
        // **A live rollback cannot legitimately find the slot missing.**
        // This process appended it moments ago, so its absence is a defect
        // here and not, as it is under recovery, a redo that never ran.
        // Reported rather than skipped, for the reason the no-locator
        // branch below reports: a compensation that silently does nothing
        // is indistinguishable from one that worked.
        if (released.value() == ReleaseOutcome::kNothingToRelease) {
            return Status::Corruption("rollback: var-heap slot " + std::to_string(entry.slot) +
                                      " on page " + std::to_string(entry.page_id) +
                                      " is not there to release");
        }
        return Status::OK();
    }

    // ---- Where the row is *now* -----------------------------------------
    //
    // The trail recorded an address, and a btree leaf division can have
    // moved the row since (manager.hpp's RowLocator). So the address is
    // checked against the identity it is supposed to reach before a single
    // byte is written: `tuple_key` is the row, `(page_id, slot)` is only where it
    // was last seen.
    //
    // The check is one payload read on a page already in hand, and it is
    // paid on every compensation rather than only on relations that can
    // move rows - a rollback is rare, and a check that runs only where a
    // bug is expected is a check nobody trusts.
    //
    // **The page the identity is checked on is the page compensated**, held
    // exclusive from the check to the write; a relocation hands its leaf
    // back held rather than a `(page, slot)` to re-fetch (btree.hpp
    // `Location`).
    PageId page_id = entry.page_id;
    std::uint16_t slot = entry.slot;
    auto bytes = store_.Get(page_id);
    if (!bytes.ok()) return bytes.status();
    {
        heap::PageView view(bytes.value().bytes());
        bool matches = false;
        if (auto payload = view.PayloadAt(slot, view.slot_count()); payload.ok()) {
            if (auto id = KeystoneIdOfPayload(payload.value()); id.ok()) {
                matches = id.value() == entry.tuple_key;
            }
        }
        if (!matches) {
            if (!locate_row) {
                // Reported, never guessed. Compensating here would retire or
                // overwrite whichever row now occupies the slot - a write to
                // a row this transaction never touched, which is worse than
                // an unwound rollback that says so.
                return Status::Corruption(
                    "row id " + std::to_string(entry.tuple_key) + " of relation oid " +
                    std::to_string(entry.rel_oid) + " is no longer at page " +
                    std::to_string(page_id) + " slot " + std::to_string(slot) +
                    ", and no row locator is installed to find it");
            }
            // Released first, so the compensation holds exactly one page:
            // the one the locator hands back.
            bytes.value().Release();
            auto found = locate_row(entry.rel_oid, entry.tuple_key);
            if (!found.ok()) return found.status();
            page_id = found.value().page_id;
            slot = found.value().slot;
            bytes.value() = std::move(found.value().leaf);
        }
    }

    heap::PageView page(bytes.value().bytes());

    // ---- Catalog pages are compensated, and logged like any page ---------
    //
    // A transactional DDL registers its catalog rows here so a rollback can
    // undo them (DT3a/DT5). Their forward writes are logged since RV3
    // (`catalog.cpp`'s `InsertRow`, `OverwriteLogged`, `DeleteMarkLogged`),
    // so the compensation is too. It was not until BR: an arm here skipped
    // the log below the first user page (128), on the premise that catalog
    // writes had no records - and a crash after a rolled-back `DROP TABLE`,
    // over pages written back before the drop, replayed the drop's retype
    // and nothing put it back: the table was gone, in silence. Found by
    // BR-S8's backup-and-restore simulation, which replays from an older
    // start than a crash usually does; pinned by
    // `BackupRestoreTest.ARolledBackDropSurvivesAReplayOverPagesFromBeforeIt`.

    switch (entry.action) {
        case TrailAction::kInsert: {
            Status s = CompensateInsert(store_, wal_, trx_id, page_id, page, slot);
            const std::uint8_t type = storage::RawPageType(bytes.value().bytes());
            if (s.ok() && heap_retired_ && type == static_cast<std::uint8_t>(PageType::kHeapData)) {
                heap_retired_(entry.rel_oid);
            }
            return s;
        }
        case TrailAction::kOverwrite:
            return CompensateOverwrite(store_, wal_, trx_id, page_id, page, slot, entry.image,
                                       entry.prior_trx_id, entry.prior_undo_ptr);
        case TrailAction::kDeleteMark:
            return CompensateDeleteMark(store_, wal_, trx_id, page_id, page, slot,
                                        entry.prior_trx_id, entry.prior_undo_ptr);
        case TrailAction::kInsertOver:
            // The tombstone goes back, never the slot (KEY-AA-001, I-3): a
            // reader older than the delete is still owed the row under it.
            return CompensateInsertOver(store_, wal_, trx_id, page_id, page, slot, entry.image,
                                        entry.prior_trx_id, entry.prior_undo_ptr);
        case TrailAction::kVarHeapAppend:
            break;  // answered above, before the row is located
    }
    return Status::Corruption("trail entry with an unknown action");
}

namespace {

// The answer of a rollback one of whose compensations failed: the cause, under
// what it leaves standing.
Status Uncompensated(std::uint64_t trx_id, const Status& cause) {
    return cause.WithContext("rollback of transaction " + std::to_string(trx_id) +
                             " did not complete: its rows stay undecided and invisible to "
                             "every reader, the log is stopped, and the next mount settles them");
}

}  // namespace

Status TransactionManager::Abort(Transaction& txn, const RowLocator& locate_row) {
    if (!txn.active_) return Status::OK();  // aborting twice is not an error
    // Already unwound short (below): nothing is left to run, and it is never
    // answered as an abort that finished.
    if (txn.uncompensated_) return Uncompensated(txn.id_, Status::IoError("an earlier unwind was refused"));
    // **Entered holding no pin, in every build** (DX-R2): every caller is at
    // a statement's or a transaction's boundary (DX-S0).
    storage::RequireNoPinsHeld("TransactionManager::Abort");

    // **Drain mode** (BE-Q11): a compensation refused for a full pool would
    // leave its write un-undone for good, and a rollback holds no page latch
    // between compensations, so at the cap its fills write the dirty queue
    // back and go on rather than be refused (`page_store.hpp`).
    const storage::DrainOnPressure drain(store_);

    // **A deferred commit whose record never became durable** (BA-S7 part
    // 2): its marker lifts first. Nothing will publish, so a view that now
    // covers the record's LSN finds the transaction in flight and then
    // absent - invisible either way - and the borrows below go after it, as
    // at commit.
    txn.deferred_marker_.reset();
    // Memory given back: only a commit hands its notes over (OW4), for here
    // every version replaced is live again, or a mount's undo makes it so.
    txn.owed_.clear();

    // **In reverse**, and as ordinary logged page mutations - the shape
    // wal.md section 12-3 asks for, so recovery-driven rollback later
    // reuses this path verbatim.
    Status first_failure = Status::OK();
    for (std::size_t i = txn.trail_.size(); i > 0; --i) {
        if (Status s = Compensate(txn.trail_[i - 1], txn.id_, locate_row); !s.ok()) {
            // Keep unwinding. A compensation that fails leaves one row
            // wrong; stopping here would leave every earlier row wrong too,
            // and there is nothing to retry into. What it leaves is handled
            // below the loop.
            if (first_failure.ok()) first_failure = s;
        }
    }

    // **A compensation that failed leaves the transaction undecided, and
    // stops the log** (`txn.md` §6). A row still carries this id, so:
    //
    //  - no `TXN_ABORT` is appended: the next mount's analysis finds the id
    //    with no end record (unless this unwinds a failed commit whose record
    //    reached the device, which that mount keeps: `UNKNOWN_OUTCOME`),
    //    takes it for a loser and walks its undo chain
    //    whole (`recovery_undo.hpp`), each compensation a no-op where this
    //    walk already applied it;
    //  - the log is stopped first, as a failed log write stops it: a later
    //    writer could otherwise commit over a slot or a key this walk gave
    //    back, and the mount's undo would then meet another transaction's
    //    row at a loser's address. Stopped, nothing after this point is
    //    durable - no end record and no anchor;
    //  - the transaction stays active and its id in flight for the life of
    //    the process: every view keeps reading its rows as an undecided
    //    writer's, the floor stays below it (`PublishCoreBounds` reads the
    //    oldest active id), and `Release` leaves the object standing.
    //
    // The schema word and the borrows go as at any end, so nothing parks
    // behind a transaction that will never be decided here.
    if (!first_failure.ok()) [[unlikely]] {
        if (wal_ != nullptr) (void)wal_->stream()->FailStop(first_failure);
        txn.trail_.clear();
        txn.uncompensated_ = true;
        MoveSchemaWordIfCatalogWriter(txn);
        if (locks_ != nullptr) locks_->Release(txn.id_, txn.borrows_);
        return Uncompensated(txn.id_, first_failure);
    }

    wal::Lsn abort_lsn = wal::kNoLsn;
    if (before_abort_seam_for_test_) [[unlikely]] before_abort_seam_for_test_();
    if (wal_ != nullptr) {
        // No durability wait: a transaction whose abort record did not
        // survive is a transaction with no commit record, which recovery
        // rolls back anyway. The record exists to save recovery the work,
        // not to make the abort true.
        auto aborted = wal_->Abort(txn.id_);
        if (aborted.ok()) abort_lsn = aborted.value();
        if (!aborted.ok() && first_failure.ok()) first_failure = aborted.status();
    }

    txn.trail_.clear();
    txn.active_ = false;
    // Only past an appended `TXN_ABORT`: with none, recovery must still find
    // this loser's records. A failed append fail-stops the log (`wal.md`
    // §5.2), so no later end's record, and no anchor, comes after it - which
    // is also why a tick's `RaiseLogFloor` past this loser reaches none.
    if (abort_lsn != wal::kNoLsn) PublishLogFloor(abort_lsn);
    EndStamp(txn);
    // After the compensations, which is what lets "not in flight" mean "no
    // rollback is coming" on every core (`manager.hpp`'s `IsInFlight`); before
    // the schema word and the borrows, as at commit.
    visibility_->RetireInFlight(core_, txn.id_);
    // **No window entry** (AN-R2). A loser is invisible by absence, and its
    // page changes have just been physically undone above - which is the
    // same fact the floor rests on, so nothing is owed here beyond letting
    // the transaction stop holding the floor down.
    PublishCoreBounds();
    // The schema word before the borrows, as at commit: the compensations
    // above put a rolled-back DDL's catalog rows back, and a writer this
    // release wakes must re-run through a boundary that sees them. No cell
    // kills this line's removal since AX-S2 made a peer's memo keep a
    // dropped index (`known-gaps.md`, Testing).
    MoveSchemaWordIfCatalogWriter(txn);
    // And the borrows, last and for the same reason as at commit: the
    // compensations above have already put every page back, so a waiter
    // woken here reads the prior version rather than a half-undone one.
    if (locks_ != nullptr) locks_->Release(txn.id_, txn.borrows_);
    // Undo pages are **not** freed by rollback - the undo purge recycles
    // them (`txn.md` §4.1). Nor is this transaction's undo separable from anyone else's - one page holds
    // many transactions' records (undo_log.hpp).
    return first_failure;
}

Status TransactionManager::ReleaseSpillsAbove(Transaction& txn, std::size_t mark) {
    if (txn.trail_.size() <= mark) return Status::OK();
    for (std::size_t i = mark; i < txn.trail_.size(); ++i) {
        if (txn.trail_[i].action != TrailAction::kVarHeapAppend) return Status::OK();
    }
    storage::RequireNoPinsHeld("TransactionManager::ReleaseSpillsAbove");
    const storage::DrainOnPressure drain(store_);
    while (txn.trail_.size() > mark) {
        if (Status s = Compensate(txn.trail_.back(), txn.id_, {}); !s.ok()) return s;
        txn.trail_.pop_back();
    }
    return Status::OK();
}

TransactionManager::BurnOutcome TransactionManager::MaybeBurnIdleBlock() {
    // Idle since the previous tick. Checked before anything that touches
    // the shared structure, so a busy core pays one load of its own
    // sequence and returns.
    const std::uint64_t cursor = ids_.peek();
    const bool idle = cursor == last_burn_cursor_;
    last_burn_cursor_ = cursor;
    if (!idle) return BurnOutcome::kNotNeeded;

    // Not what the floor is waiting on, or the only core attached - in
    // which case the floor tracks this cursor and the window drains on its
    // own (`instance_visibility.hpp`).
    if (!visibility_->PinsFloor(core_)) return BurnOutcome::kNotNeeded;

    // Pinned, but the window has not grown enough to pay for the burn. An
    // instance can sit here indefinitely and lose nothing: the floor is
    // held, and what the floor holds is memory nobody is short of yet.
    if (visibility_->window_size() < kBurnWindowThreshold) return BurnOutcome::kNotNeeded;

    if (Status s = ids_.BurnWindow(); !s.ok()) {
        // The window is untouched on a failure, so this core is exactly
        // where it was and the next tick tries again. Nothing is reported:
        // a burn that did not happen costs memory, never a wrong answer,
        // and a caller that could act on the failure would only retry.
        return BurnOutcome::kNotNeeded;
    }

    PublishCoreBounds();
    // **And spend it, in the same call.** The gate above reads
    // `window_size()`, and the window only ever shrinks inside `Reclaim()` -
    // which runs from `PublishCommit`, from an attach and from the undo
    // purge's horizon source, which runs only as undo grows and may skip
    // (`reclaim_skip_ids`, TXN-AA-003). So a burn that only raises the
    // cursor leaves the gate open on exactly the instance it was built
    // for: with the commits stopped
    // nothing ever calls `Reclaim()`, `window_size()` never falls, and every
    // idle core that pins burns again on its next tick - a superblock carve
    // and a sync per tick, for the life of the process, on an instance
    // doing nothing.
    // Reclaiming here is what makes the mechanism terminate: each burn puts
    // one core's cursor above every id ever issued, so after at most one
    // burn per attached core the candidate passes the whole window, the
    // window drains and the gate closes. Same reason the constructor
    // reclaims - a bound moved, so the pass that reads it runs. **This
    // pass never skips** (TXN-AA-003-Q2 (a)): a skipped one would leave the
    // gate open and the core burning again on its next tick.
    visibility_->Reclaim();
    last_burn_cursor_ = ids_.peek();
    return BurnOutcome::kBurned;
}

void TransactionManager::PublishLogFloor(wal::Lsn appended) noexcept {
    if (log_floor_ == nullptr || wal_ == nullptr) return;
    // A record of this thread still unstamped here would lie under the word
    // with nothing to say its page needs it.
    assert(!wal::AppendAwaitsStampOnThisThread());
    // **A record's LSN, never the append point**: a scan may start at the
    // word, and the append point can be a segment's first byte or lie past a
    // roll's PAD, where no record starts. A deferred commit still parked is
    // active, so its begin record holds the word.
    wal::Lsn floor = appended;
    for (const std::unique_ptr<Transaction>& t : live_) {
        if (t->active_ && t->begin_lsn_ != wal::kNoLsn) floor = std::min(floor, t->begin_lsn_);
    }
    log_floor_->store(floor, std::memory_order_release);
}

void TransactionManager::RaiseLogFloor(wal::Lsn newest) noexcept {
    // Its own store is this thread's, so the read needs no order. The word is
    // at or below every unended transaction's begin record, so a store past
    // this test never lowers it.
    if (log_floor_ == nullptr || newest <= log_floor_->load(std::memory_order_relaxed)) return;
    PublishLogFloor(newest);
}

void TransactionManager::PublishCoreBounds() noexcept {
    // The horizon's term first. It has no ordering relation to the pair
    // below - a stale-high read of it is covered by AN-R1's ceiling
    // argument, not by store order - so it goes where a new snapshot lowers
    // it soonest.
    const HeldBound bound = LocalSnapshotBound();
    visibility_->PublishSnapshotBound(core_, bound.lsn, bound.minted_ns);
    // **The unresolved bound before the cursor, and the order is the
    // contract, not a preference.** `Begin` moves the two in opposite
    // directions in one step: it lowers this core's oldest unresolved id to
    // the id it has just issued, and raises the cursor past that id. A
    // concurrent `Reclaim()` on another core that read the *raised* cursor
    // beside the *old* unresolved bound would compute a floor above a
    // transaction that is live, and the floor's branch would then answer
    // "committed" for it - H2 reintroduced through the publication order
    // rather than through the predicate.
    //
    // Storing the bound that moves *down* first closes it. Both stores are
    // release and both loads are acquire, so a reader that sees the new
    // cursor sees the new bound with it; and a reader that sees the old
    // cursor is bounded by the old cursor, which is the id just issued
    // (`peek()` is exclusive) and so still at or below every live id.
    // `PublishBounds` is that order made one call.
    visibility_->PublishBounds(core_, OldestActiveTrxId(), ids_.peek());
}

HeldBound TransactionManager::LocalSnapshotBound() const noexcept {
    HeldBound bound;
    for (const std::unique_ptr<Transaction>& t : live_) {
        if (!t->active_) continue;
        bound.Take(t->view_.snapshot_lsn, t->view_minted_ns_);
    }
    for (std::uint64_t words = reader_words_; words != 0; words &= words - 1) {
        const std::size_t word = static_cast<std::size_t>(std::countr_zero(words));
        std::uint64_t used = reader_used_[word];
        while (used != 0) {
            const unsigned bit = static_cast<unsigned>(std::countr_zero(used));
            used &= used - 1;
            const std::size_t slot = word * 64 + bit;
            bound.Take(reader_slots_[slot], reader_minted_ns_[slot]);
        }
    }
    return bound;
}

std::vector<wal::CheckpointActiveTxn> TransactionManager::Snapshot() const {
    // Active only: a transaction that has ended but whose handle the caller
    // has not dropped yet is not in flight, and listing it would make
    // recovery roll back writes that were committed.
    //
    // Each carries the head of its undo chain (RV10). That pointer is the
    // whole reason a checkpoint is sufficient for undo: it lets recovery
    // walk a loser's records backwards from here, however far below the
    // redo start they were written.
    //
    // **Nor a deferred commit whose record is appended** (BA-S7 part 2): it
    // stays active across its park, but its TXN_COMMIT lies below this
    // checkpoint's BEGIN, and a scan that starts above that record would
    // read the BEGIN's entry as a loser and undo a committed transaction.
    // Leaving it out is sound: any mount that starts from this checkpoint
    // found the log durable past BEGIN, so the commit record is durable too.
    std::vector<wal::CheckpointActiveTxn> out;
    out.reserve(live_.size());
    for (const std::unique_ptr<Transaction>& t : live_) {
        if (t->active_ && t->deferred_lsn_ == wal::kNoLsn) {
            out.push_back({t->id_, t->last_undo_ptr_});
        }
    }
    return out;
}

StatusOr<std::uint64_t> TransactionManager::AppendUndo(Transaction& txn,
                                                       UndoRecordFields fields, std::uint64_t tuple_key,
                                                       std::span<const std::byte> image) {
    // Both set here and nowhere else - manager.hpp says why.
    fields.txn_prev_undo_ptr = txn.last_undo_ptr_;
    fields.tuple_key = tuple_key;

    if (before_undo_append_for_test_) {
        if (Status s = before_undo_append_for_test_(fields); !s.ok()) return s;
    }
    auto ptr = undo_.Append(txn.id_, fields, image);
    if (!ptr.ok()) return ptr.status();

    // Advanced only on success. A failed append wrote no record, so leaving
    // the head where it was keeps the chain a chain - the next record links
    // past the gap rather than to a pointer nothing backs.
    txn.last_undo_ptr_ = ptr.value();
    return ptr.value();
}

StatusOr<TransactionManager::UndoReservation> TransactionManager::ReserveUndo(
    Transaction& txn, UndoRecordFields fields, std::uint64_t tuple_key,
    std::span<const std::byte> image) {
    fields.txn_prev_undo_ptr = txn.last_undo_ptr_;
    fields.tuple_key = tuple_key;
    if (before_undo_append_for_test_) {
        if (Status s = before_undo_append_for_test_(fields); !s.ok()) return s;
    }
    auto reserved = undo_.Reserve(txn.id_, fields, image);
    if (!reserved.ok()) return reserved.status();
    return UndoReservation{std::move(reserved.value()), fields};
}

void TransactionManager::PublishUndo(Transaction& txn, std::uint64_t ptr) noexcept {
    txn.last_undo_ptr_ = ptr;
}

void TransactionManager::EndStamp(Transaction& txn) noexcept {
    if (!txn.unit_stamp_.has_value()) return;
    live_stamps_.Leave(*txn.unit_stamp_);
    txn.unit_stamp_.reset();
    if (unit_stamps_ != nullptr) unit_stamps_->PublishTxns(core_, live_stamps_.Min());
}

void TransactionManager::Release(Transaction& txn) {
    // Ending a transaction does **not** free it: the caller holds a
    // pointer, and Commit/Abort deliberately leave the object standing so
    // that reading its id or its level afterwards is defined. This is the
    // separate step that frees it, called when the holder drops the handle.
    //
    // An inactive transaction is already invisible to MintReadView, so a
    // handle held past its end costs memory and never correctness.
    if (txn.active_) return;  // still running; freeing it now would dangle
    live_.erase(std::remove_if(live_.begin(), live_.end(),
                               [&](const std::unique_ptr<Transaction>& t) {
                                   return t.get() == &txn;
                               }),
                live_.end());
}

std::size_t TransactionManager::ActiveCount() const noexcept {
    std::size_t n = 0;
    for (const std::unique_ptr<Transaction>& t : live_) {
        if (t->active_) ++n;
    }
    return n;
}

std::uint64_t TransactionManager::OldestActiveTrxId() const noexcept {
    std::uint64_t oldest = std::numeric_limits<std::uint64_t>::max();
    for (const std::unique_ptr<Transaction>& t : live_) {
        if (t->active_ && t->id_ < oldest) oldest = t->id_;
    }
    return oldest;
}

bool TransactionManager::IsInFlight(std::uint64_t trx_id) const noexcept {
    return visibility_->InFlight(trx_id, core_);
}

StatusOr<ReaderLease> TransactionManager::RegisterReader(const ReadView& view,
                                                         std::uint64_t now_ns) {
    // The first word with a free slot is the first zero of `reader_full_`;
    // past the bitmap's words there is none.
    const std::size_t word = static_cast<std::size_t>(std::countr_one(reader_full_));
    if (word < reader_used_.size()) {
        const unsigned bit = static_cast<unsigned>(std::countr_one(reader_used_[word]));
        const std::uint32_t slot = static_cast<std::uint32_t>(word * 64 + bit);
        reader_used_[word] |= std::uint64_t{1} << bit;
        reader_words_ |= std::uint64_t{1} << word;
        if (reader_used_[word] == ~std::uint64_t{0}) reader_full_ |= std::uint64_t{1} << word;
        // Stored as-is, zero included: a fresh instance that has published
        // no commit mints `snapshot_lsn == 0`, and a bound of 0 simply
        // holds the horizon below every commit - which is what that view
        // means.
        reader_slots_[slot] = view.snapshot_lsn;
        reader_minted_ns_[slot] = now_ns;
        // Published before the lease is handed back, so the slot is never
        // held by a reader the instance cannot see. AN-R1 says why the gap
        // between the mint and this store is harmless anyway.
        PublishCoreBounds();
        return ReaderLease(this, slot);
    }
    return Status::OutOfSpace("more than " + std::to_string(kMaxRegisteredReaders) +
                              " registered readers on this core");
}

void TransactionManager::RefreshReader(const ReaderLease& lease, const ReadView& view,
                                       std::uint64_t now_ns) noexcept {
    assert(lease.mgr_ == this);
    reader_slots_[lease.slot_] = view.snapshot_lsn;
    reader_minted_ns_[lease.slot_] = now_ns;
    PublishCoreBounds();
}

void TransactionManager::UnregisterReader(std::uint32_t slot) noexcept {
    const std::size_t word = slot / 64;
    reader_used_[word] &= ~(std::uint64_t{1} << (slot % 64));
    reader_full_ &= ~(std::uint64_t{1} << word);
    if (reader_used_[word] == 0) reader_words_ &= ~(std::uint64_t{1} << word);
    PublishCoreBounds();
}

std::uint64_t TransactionManager::ReadHorizon() const noexcept {
    return visibility_->HorizonLsn();
}

TransactionManager::Settlement TransactionManager::SettlementNow() const noexcept {
    return {visibility_->Floor(),
            std::min(visibility_->HorizonLsn(), visibility_->SnapshotCeiling()),
            visibility_->PendingCommitBound()};
}

bool TransactionManager::ResolvedForEveryReader(std::uint64_t trx_id) const {
    if (trx_id == kAlwaysVisibleTrxId) return true;
    if (trx_id < visibility_->Floor()) return true;
    const InstanceVisibility::CommitLookup found = visibility_->LookupCommit(trx_id);
    if (trx_id < found.floor) return true;
    if (found.commit_lsn == kNoCommitLsn) return false;
    // **The bound after the lookup, and the order is the whole argument.**
    // What may still need this deleter invisible is a snapshot below its
    // commit: one published (the horizon), one a commit in flight may cap
    // a future mint to (the pending-commit markers), or one minted and not
    // yet published - which lowered its core's slot *before* it read the
    // ceiling (`MintReadView`). Read after the lookup, the bound is ordered
    // after the commit's publication; a mint that this read does not see
    // stored its slot after this read, and so read the ceiling after the
    // publication too, and covers the commit. Read *before* the lookup the
    // same mint could sit between the two reads and take a ceiling below
    // the commit while this sweep, having seen no reader, retires the
    // mark: a row physically gone from a snapshot that was owed it.
    //
    // This is `ReadView::Visible`'s branch 4 with the bound in place of
    // the snapshot, and it is not written as one because `Visible` reads
    // the snapshot first - which is right for a fixed snapshot and wrong
    // for a bound read live.
    return found.commit_lsn <= visibility_->EveryReaderBound();
}

UndoWriters TransactionManager::UndoWritersSettled(
    std::span<const std::uint64_t> writers) const {
    const InstanceVisibility::NewestCommit newest = visibility_->LookupNewestCommit(writers);
    if (newest.without != kNoTrxId) {
        // This core's own transaction, so nothing moves between the two reads.
        return IsInFlight(newest.without) ? UndoWriters::kOpen : UndoWriters::kRolledBack;
    }
    // The bound after the lookup, as in `ResolvedForEveryReader`.
    if (newest.commit_lsn > visibility_->EveryReaderBound()) return UndoWriters::kOpen;
    // **And no DDL open, asked last.** An index build asks
    // `ResolvedForEveryReader` about a writer, then reads its record, held
    // only by the build's own id. It opened before it asked, so where it was
    // answered "not resolved" and this says settled, the count is seen raised
    // (`seq_cst` on the count and on the slots); one that opens later is
    // answered "resolved" and reads no record of the page.
    return visibility_->AnyDdlOpen() ? UndoWriters::kOpen : UndoWriters::kSettled;
}

}  // namespace kds::txn
