#include "kds/txn/recovery_undo.hpp"

#include <optional>
#include <string>

#include "kds/base/cycle_guard.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/visit.hpp"
#include "kds/txn/row_compensation.hpp"
#include "kds/txn/varheap_release.hpp"  // a loser's spill is released, not retired
#include "kds/wal/payload.hpp"

namespace kds::txn {
namespace {

// The tuple key the page currently holds at `slot`, or nullopt when the slot holds
// no readable tuple - out of range, dead, or a payload too short to carry a
// Keystone word. The three are not distinguished here on purpose: the
// caller's next question is always "is this the row I meant", and every one
// of them answers no. A slot that leaves the page or whose data_len runs past
// it is Corruption, passed up: it is damage, and counting it as an undo
// already done would hide it behind a clean mount.
StatusOr<std::optional<std::uint64_t>> TupleKeyAt(heap::PageView& view, std::uint16_t slot) {
    auto payload = view.PayloadAt(slot, view.slot_count());
    if (payload.status().code() == StatusCode::kNotFound) return std::optional<std::uint64_t>{};
    if (!payload.ok()) return payload.status();
    auto id = KeystoneIdOfPayload(payload.value());
    if (!id.ok()) return std::optional<std::uint64_t>{};
    return std::optional<std::uint64_t>{id.value()};
}

Status NotWhereRecorded(std::uint64_t tuple_key, PageId page, std::uint16_t slot,
                        std::optional<std::uint64_t> found) {
    return Status::Corruption(
        "undo: row id " + std::to_string(tuple_key) + " is no longer at page " +
        std::to_string(page) + " slot " + std::to_string(slot) + " (found " +
        (found.has_value() ? std::to_string(*found) : std::string("nothing")) +
        "); a heap or catalog page never moves a row, so the page is not the one "
        "the record was written against - "
        "docs/spec/wal.md");
}

}  // namespace

void RecoveryUndo::FoundNoRow(const UndoVersion& rec, const RowName& row) {
    ++already_done_;
    if (rec.type == UndoRecordType::kInsert || rec.type == UndoRecordType::kInsertOver) {
        missing_.erase(row);
    } else {
        missing_.try_emplace(row, Address{rec.target_page_id, rec.target_slot});
    }
}

Status RecoveryUndo::Compensate(storage::PageStore& store, std::uint64_t txn_id,
                                const UndoVersion& rec) {
    // ---- The var-heap arm, before the page is read as a heap page --------
    //
    // A loser's spill: the record names a kVarHeap slot, not a row, so
    // there is no tuple key at the address and the identity check below neither
    // applies nor could run - `heap::PageView` over var-heap bytes reads a
    // slot directory that is not there. Releasing it is the whole
    // compensation.
    //
    // **This is what closes the orphan `rule-fixed-length-tuple.md` §5 used
    // to hand to a sweep**: a crash between VARHEAP_APPEND and the tuple
    // write leaves a value nothing points at, and the append is now a link
    // in the loser's own chain, so undo reaches it like any other write.
    if (rec.type == UndoRecordType::kVarHeapAppend) {
        // **A page still its former owner's** (AUDIT_001 32-1) is the append
        // that was never redone, met on a reused id: the chain grew onto a
        // page freed since, and the log ends before its PAGE_INIT, so the
        // device holds what the last owner wrote. An append that was redone
        // is on a var-heap page, and that page is freed only by its
        // relation's drop, which waits for this transaction's end. A catalog
        // chain's page (`kHeap`) is never freed, so it is no such page and the
        // release refuses it below; so does a live rollback, whose append is
        // moments old, for every class.
        if (auto page = store.GetForRead(rec.target_page_id); page.ok()) {
            const std::uint8_t type = storage::RawPageType(page.value().bytes());
            if (type != static_cast<std::uint8_t>(PageType::kVarHeap) &&
                type != static_cast<std::uint8_t>(PageType::kHeap)) {
                ++already_done_;
                return Status::OK();
            }
        }
        auto released =
            ReleaseVarHeapSlot(store, wal_, txn_id, rec.target_page_id, rec.target_slot);
        if (!released.ok()) {
            return released.status().WithContext("undo: var-heap page " +
                                                 std::to_string(rec.target_page_id));
        }
        // **The redo that never ran.** This ordering is phase B's own:
        // the UNDO_WRITE is written before the PAGE_INIT/VARHEAP_APPEND
        // that fill the slot, so a log whose readable prefix ends between
        // them leaves this chain naming a slot redo never created. An
        // append that was not redone has nothing to undo, and refusing the
        // mount over it would fail a recovery the WAL is behaving
        // correctly in - which is the same reading kInsert's branch below
        // gives to a slot that reads back nothing. **One rule, two record
        // types** (H1/CH1, 2026-08-29): both answer a missing page and a
        // missing slot the same way.
        if (released.value() == ReleaseOutcome::kNothingToRelease) {
            ++already_done_;
            return Status::OK();
        }
        ++compensations_;
        return Status::OK();
    }

    auto bytes = store.Get(rec.target_page_id);
    if (!bytes.ok()) {
        // **A page redo never created** (H1). Same reading as the slot
        // below and as the var-heap arm above: the UNDO_WRITE precedes the
        // PAGE_INIT that would make this page exist, so a log whose
        // readable prefix ends between them names a page nothing wrote.
        // An insert that was not redone has nothing to retire, and
        // refusing the mount over it would fail a recovery the WAL is
        // behaving correctly in. `NotFound` alone - any other failure of
        // the store is a real one and is reported.
        if (rec.type == UndoRecordType::kInsert &&
            bytes.status().code() == StatusCode::kNotFound) {
            ++already_done_;
            return Status::OK();
        }
        return bytes.status().WithContext("undo: page " + std::to_string(rec.target_page_id) +
                                          " named by an undo record");
    }
    // ---- A B+ tree leaf: the row is re-found by its key (BD-R3 E1) -------
    //
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`,
    // BD-Q8 (a). A leaf places a row where its key sorts, so a later insert
    // below it shifts it right, and a divide moves it to a new right
    // sibling: the record's slot no longer names it, and the identity check
    // below would either refuse the mount or count a shifted row's corpse
    // as done (§1.2's silent case). Keys only move right and leaves never
    // merge, so the row is in the recorded leaf or along the chain to its
    // right while a leaf's `min_key` is at or below the key. Each key is in
    // at most one slot of a leaf (E5's take-back keeps it so), and the WAL
    // keeps order, so what is found is the loser's or nothing.
    //
    // **Only a version the loser wrote is compensated**, judged by the
    // header's `trx_id` - which is also the rule for a crash during undo:
    // a version that no longer names the loser was compensated already.
    // Heap and catalog pages never shift, and keep the exact check below.
    if (storage::RawPageType(bytes.value().bytes()) ==
        static_cast<std::uint8_t>(PageType::kBtreeLeaf)) {
        const std::uint64_t owner = storage::GetOwnerOid(bytes.value().bytes());
        bytes.value().Release();
        return CompensateOnLeaf(store, txn_id, rec, owner);
    }

    // An insert over a tombstone is written on a btree leaf only
    // (KEY-AA-001-Q12 (a)): a heap's arm below compares the key and not the
    // writer, which is not enough to tell a compensated record from a slot
    // freed and taken again.
    if (rec.type == UndoRecordType::kInsertOver) {
        return Status::Corruption("undo: an insert-over record for row id " +
                                  std::to_string(rec.tuple_key) + " names page " +
                                  std::to_string(rec.target_page_id) +
                                  ", which is not a B+ tree leaf");
    }

    heap::PageView view(bytes.value().bytes());
    auto read_here = TupleKeyAt(view, rec.target_slot);
    if (!read_here.ok()) return read_here.status();
    const std::optional<std::uint64_t> here = read_here.value();

    // ---- Nothing to retire? ---------------------------------------------
    //
    // For a kInsert, **the one rule covers two causes** - which is the point
    // of stating it as one (H1/CH1, and the rule `kVarHeapAppend` above
    // already holds). Either the previous undo
    // attempt retired the slot, after which no tuple key is readable there; or
    // redo never created it, because the UNDO_WRITE is written *before*
    // the HEAP_INSERT it can undo and the log's readable prefix ended
    // between the two. The engine cannot tell them apart at this point and
    // does not need to: for a record that says "this transaction inserted
    // here", a slot holding no row is a slot with nothing to retire.
    //
    // **The `slot < slot_count()` clause is gone deliberately.** It made
    // the first cause the only admitted one, so a slot *past* the
    // directory - the second cause's exact signature, since a slot redo
    // never appended is past its end - fell through to the identity check
    // and refused the mount naming a row that was never written. `TupleKeyAt`
    // already answers nullopt for out-of-range, dead and too-short alike,
    // and its own comment says why it does not distinguish them: every one
    // of them answers "not the row I meant".
    //
    // For an overwrite or a delete mark it is done only if an older insert of
    // this row finds it gone too (recovery_undo.hpp, AUDIT_001 18-1).
    if (!here.has_value()) {
        FoundNoRow(rec, {rec.tuple_key, /*on_leaf=*/false,
                         std::uint64_t{rec.target_page_id} << 16 | rec.target_slot});
        return Status::OK();
    }

    // ---- The identity check (§4a) ----------------------------------------
    if (here.value() != rec.tuple_key) {
        // Reported, never guessed - the live path's no-locator branch, and
        // recovery has no locator at all (recovery_undo.hpp). Compensating
        // here would write a row this transaction never touched.
        return NotWhereRecorded(rec.tuple_key, rec.target_page_id, rec.target_slot, here);
    }

    // DV-S2: the row's bytes, copied before its slot is retired, for the
    // mount to read which relation an undone `sys.tables` row named.
    std::vector<std::byte> retired;
    std::uint64_t owner = 0;
    if (insert_retired_ && rec.type == UndoRecordType::kInsert) {
        owner = storage::GetOwnerOid(bytes.value().bytes());
        auto tuple = view.ReadTuple(rec.target_slot);
        if (tuple.ok()) retired.assign(tuple.value().payload.begin(), tuple.value().payload.end());
    }
    if (Status s = Apply(store, txn_id, rec, rec.target_page_id, view, rec.target_slot); !s.ok()) {
        return s;
    }
    if (!retired.empty()) insert_retired_(rec.target_page_id, owner, retired);
    return Status::OK();
}

Status RecoveryUndo::CompensateOnLeaf(storage::PageStore& store, std::uint64_t txn_id,
                                      const UndoVersion& rec, std::uint64_t owner) {
    // A leaf walk like every other (`storage::PageChainGuard`, the audit's
    // G19): bounded by a cycle check, not a budget - the row may have been
    // pushed past any number of leaves by splits while its loser was live,
    // and the mount frees and relinks nothing under the walk.
    PageId page_id = rec.target_page_id;
    storage::PageChainGuard guard("undo's re-find");
    for (;;) {
        if (Status s = guard.Visit(page_id); !s.ok()) return s;
        auto bytes = store.Get(page_id);
        // **An insert whose chain breaks was never redone** (H1's reading).
        // The record can name a page that was freed, then taken again for a
        // division whose BTREE_SPLIT the log's end cut off: the device still
        // holds the leaf that was unlinked, and its right link names whatever
        // that id is now. A redone insert's chain cannot break: no leaf it
        // could reach is freed before its transaction's end is durable
        // (`exec::FreePendingLeaves`, gates 1, 2 and 5), and a mount frees
        // none before undo; a dropped relation's leaf waits for the reclaim's own
        // gate. So a free page, or one that is no leaf, says the
        // row is nowhere.
        const bool insert = rec.type == UndoRecordType::kInsert;
        if (!bytes.ok()) {
            if (insert && bytes.status().code() == StatusCode::kNotFound) break;
            return bytes.status().WithContext("undo: leaf " + std::to_string(page_id));
        }
        if (storage::RawPageType(bytes.value().bytes()) !=
            static_cast<std::uint8_t>(PageType::kBtreeLeaf)) {
            if (insert) break;
            return Status::Corruption("undo: page " + std::to_string(page_id) +
                                      " on the leaf chain from " +
                                      std::to_string(rec.target_page_id) + " is not a leaf");
        }
        heap::PageView view(bytes.value().bytes());
        if (view.min_key() > rec.tuple_key) break;  // keys only move right: past here it is nowhere
        auto at = btree::SearchLeaf(view, rec.tuple_key);
        if (!at.ok()) return at.status();
        if (at.value().present) {
            auto tuple = view.ReadTuple(at.value().at);
            if (!tuple.ok()) return tuple.status();
            if (tuple.value().trx_id != txn_id) {
                // Not the loser's version: an earlier pass compensated it.
                ++already_done_;
                return Status::OK();
            }
            return Apply(store, txn_id, rec, page_id, view, at.value().at);
        }
        const PageId next = view.next_page_id();
        if (next == kInvalidPageId) break;
        page_id = next;
    }
    // In no leaf on the path. An insert that redo never placed, or that an
    // earlier pass retired, has nothing left to undo (H1's reading). A row
    // the loser overwrote or delete-marked is its own, gone with an insert
    // further down the chain (recovery_undo.hpp, AUDIT_001 18-1), or a
    // committed row, whose absence means the log and the tree disagree.
    //
    // **An insert over a tombstone whose key is in no leaf is done too**
    // (KEY-AA-001, proof IO-7, N-3). A slot is retired only as a tombstone
    // whose deleter is decided and resolved for every reader, and while the
    // loser's version was the slot's head it was no such tombstone. So the
    // key is gone only if the tombstone was back, which means the loser's
    // compensation ran and is in the log ahead of the retire: the abort
    // record alone was lost.
    FoundNoRow(rec, {rec.tuple_key, /*on_leaf=*/true, owner});
    return Status::OK();
}

Status RecoveryUndo::Apply(storage::PageStore& store, std::uint64_t txn_id,
                           const UndoVersion& rec, PageId page_id, heap::PageView& view,
                           std::uint16_t slot) {
    switch (rec.type) {
        case UndoRecordType::kInsert:
            if (Status s = CompensateInsert(store, wal_, txn_id, page_id, view, slot); !s.ok()) {
                return s;
            }
            break;

        case UndoRecordType::kOverwrite:
            if (Status s = CompensateOverwrite(store, wal_, txn_id, page_id, view, slot, rec.image,
                                               rec.prior_trx_id, rec.prior_undo_ptr);
                !s.ok()) {
                return s;
            }
            break;

        case UndoRecordType::kDeleteMark:
            if (Status s = CompensateDeleteMark(store, wal_, txn_id, page_id, view, slot,
                                                rec.prior_trx_id, rec.prior_undo_ptr);
                !s.ok()) {
                return s;
            }
            break;

        case UndoRecordType::kInsertOver:
            if (Status s = CompensateInsertOver(store, wal_, txn_id, page_id, view, slot,
                                                rec.image, rec.prior_trx_id, rec.prior_undo_ptr);
                !s.ok()) {
                return s;
            }
            break;

        case UndoRecordType::kInvalid:
        default:
            return Status::Corruption("undo: record at page " +
                                      std::to_string(page_id) + " has type " +
                                      std::to_string(static_cast<int>(rec.type)));
    }

    ++compensations_;
    return Status::OK();
}

Status RecoveryUndo::RollBackOne(storage::PageStore& store, std::uint64_t txn_id,
                                 std::uint64_t head) {
    storage::RequireNoPinsHeld("RecoveryUndo::RollBackOne");  // DX-R2
    missing_.clear();
    // The chain is fixed under the walk: a compensation writes the page its
    // record targets - a heap page, a leaf or a var-heap page - and never an
    // undo page, so the step from a pointer to the next is a function of the
    // pointer and `CycleGuard` applies.
    std::uint64_t ptr = head;
    CycleGuard<std::uint64_t> guard(head);
    while (ptr != kNoUndoPtr) {
        auto rec = undo_.Read(ptr);
        if (!rec.ok()) {
            return rec.status().WithContext("undo: transaction " + std::to_string(txn_id) +
                                            "'s chain at " + std::to_string(ptr));
        }
        if (Status s = Compensate(store, txn_id, rec.value()); !s.ok()) {
            return s;
        }
        // Read before the next step, because the record is copied out and
        // the page it came from may be re-fetched underneath us.
        ptr = rec.value().txn_prev_undo_ptr;
        if (ptr != kNoUndoPtr && guard.Revisits(ptr)) {
            return Status::Corruption("undo: transaction " + std::to_string(txn_id) +
                                      "'s chain revisits record " + std::to_string(ptr) +
                                      "; it does not terminate");
        }
    }

    if (!missing_.empty()) {
        const auto& [row, at] = *missing_.begin();
        if (!row.on_leaf) return NotWhereRecorded(row.tuple_key, at.page, at.slot, std::nullopt);
        return Status::Corruption("undo: row id " + std::to_string(row.tuple_key) +
                                  " is in no leaf from page " + std::to_string(at.page) +
                                  " rightward, where its key sorts");
    }

    // **Last, and after every compensation.** A durable TXN_ABORT is what
    // makes the next analysis call this transaction `kAborted` instead of a
    // loser, so writing it early would strand any compensation a crash cut
    // short - the transaction would look finished and never be revisited.
    if (wal_ != nullptr) {
        auto out = wal_->Append(wal::RecordSpec{wal::RecordType::kTxnAbort, txn_id,
                                                kInvalidPageId},
                                {});
        if (!out.ok()) return out.status();
    }
    ++transactions_;
    return Status::OK();
}

Status RecoveryUndo::RollBack(storage::PageStore& store, const wal::AnalysisResult& analysis) {
    // Ordered iteration, because `AnalysisResult::transactions` is a
    // std::map and sched.md §8 wants a recovery whose work order is a
    // function of its input alone. Losers do not interact - each owns its
    // own writes - so the order is a reproducibility property rather than a
    // correctness one, which is exactly why it must not be left to a hash.
    for (const auto& [txn_id, state] : analysis.transactions) {
        if (state.outcome != wal::TxnOutcome::kLoser) {
            continue;
        }
        // A loser that wrote nothing owes nothing. It still gets its
        // TXN_ABORT, so a second recovery stops calling it a loser.
        if (Status s = RollBackOne(store, txn_id, state.last_undo_ptr); !s.ok()) {
            return s;
        }
    }
    return Status::OK();
}

}  // namespace kds::txn
