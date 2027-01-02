#pragma once

#include <compare>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/recovery.hpp"

// Recovery's undo phase (docs/spec/wal.md §12-3,
// docs/workplan-wal-recovery.md RC05): roll every loser back, so a restart
// yields exactly the acknowledged-commit state.
//
// ---- Why it lives in txn/ and not wal/ -----------------------------------
//
// `wal::UndoPhase` is the seam RC04a's driver calls; this is the
// implementation. It cannot live beside the interface: it needs `UndoLog`,
// `heap::PageView` and the undo record format, and `wal/` sits below `txn/`
// - `txn/undo_log.hpp` already includes `wal/manager.hpp`, so the reverse
// include would be a cycle.
//
// ---- What it walks, and why not the trail --------------------------------
//
// A **per-transaction chain**, newest to oldest, from the head the
// checkpoint recorded (RV10): `UndoVersion::txn_prev_undo_ptr`. Not the
// in-memory trail `TransactionManager::Abort` reads - that dies with the
// process - and **not the records in the replay range**, which is the
// enumeration gap §4b records: a page written back before a checkpoint has
// its recLSN cleared, so the redo start can advance past a still-
// uncommitted write and the record naming it is never scanned. Walking the
// chain reaches every record the transaction wrote, however far below the
// scan it lies.
//
// ---- The identity check, and why there is no locator ---------------------
//
// A btree leaf division moves tuples and renumbers slots, so a record's
// `(target_page_id, target_slot)` is where the row **was**. The live path
// handles this by asking `TransactionManager::RowLocator` for the row's
// current address; recovery cannot, because a locator needs `(rel_oid, tuple key)`
// and the undo record has no `rel_oid` - there is no room for one and
// `page.md` has no page->relation index to derive it from.
//
// **One record type is outside this argument entirely**: kVarHeapAppend
// names a var-heap slot, not a row, so there is no tuple key at the address and
// no locator question to answer. It is compensated before the page is
// opened as a heap page at all, and releasing the slot is the whole of it.
//
// So on a heap or catalog page recovery takes the **no-locator branch** the
// live path already ships: check the tuple key at the address, and on a mismatch
// **fail the mount** rather than compensate a row this transaction never
// wrote - those pages never move a row. **A B+ tree leaf does**: a row
// placed below another shifts it, and a divide moves it to a right sibling
// (BD-R2), so there the row is re-found by its key, in the recorded leaf and
// rightward while a leaf's `min_key` is at or below it, and only a version
// the loser wrote is compensated (BD-Q8 (a), `RecoveryUndo::CompensateOnLeaf`;
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md` BD-R3 E1).
// Keys only move right and leaves never merge, so no catalog is needed.
//
// ---- Crash-restartable, with no CLR --------------------------------------
//
// Compensations are ordinary logged mutations (RV6's surviving half), so a
// crash during undo leaves a prefix of them durable and the next recovery
// replays that prefix through the `page_lsn` gate before walking the chain
// again. Every compensation is therefore written to be a **no-op on
// re-application**: an overwrite puts back bytes already there, a cleared
// mark re-clears, and a retired slot is recognised as already retired
// rather than mistaken for a missing row.
//
// **A row the loser inserted and then wrote again** (AUDIT_001 18-1) is gone
// once that prefix, or a live rollback cut off before its `TXN_ABORT`,
// reached the insert - and the chain meets the newer write first. So an
// overwrite or a delete mark that finds no row waits for an older insert of
// the same row, found gone as well, and is work already done only then. At
// the chain's end one still waiting is `Corruption`: a committed row is
// missing (`missing_`).
//
// `TXN_ABORT` is what ends the loop for good: once it is durable, analysis
// classifies the transaction `kAborted` and undo is never asked again.
//
// **A loser's chain is walked whole, however long** (the audit's G16): a
// cycle in a damaged chain is Corruption, found by `CycleGuard`, and an
// acyclic chain of any length is rolled back, as the live `Abort` rolls back
// a trail of any length. A step budget refused a statement over 2^20 rows at
// every mount after a crash.
//
// Concurrency: core-local, like everything it touches.

namespace kds::txn {

class RecoveryUndo final : public wal::UndoPhase {
public:
    // `wal` may be null, which means compensations mutate pages without
    // being logged - the shape every socket-free test already uses. It is
    // sound only for a caller that will not crash again; a real mount
    // installs one, because an unlogged compensation is a rollback the next
    // recovery cannot see happened.
    RecoveryUndo(UndoLog& undo, wal::WalManager* wal = nullptr) noexcept
        : undo_(undo), wal_(wal) {}

    Status RollBack(storage::PageStore& store, const wal::AnalysisResult& analysis) override;

    // Compensations emitted, and transactions rolled back. For RC09's
    // report and for tests that assert work happened rather than was
    // skipped - a phase that silently did nothing is the failure mode this
    // whole plan is written against.
    std::uint64_t compensations() const noexcept { return compensations_; }
    std::uint64_t transactions() const noexcept { return transactions_; }
    std::uint64_t already_done() const noexcept { return already_done_; }

    // **A row insert the pass retired**, reported after its compensation
    // with the page's owner and the row's bytes as they stood (DV-S2,
    // `instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`): the
    // mount learns from a retired `sys.tables` row which relation a crash
    // loser created, and so which pages no row will ever name. Heap and
    // catalog pages only - a B+ tree leaf's row is a user row. Unset, the
    // pass reports nothing.
    using InsertRetired = std::function<void(PageId page_id, std::uint64_t owner_oid,
                                             std::span<const std::byte> payload)>;
    void SetInsertRetired(InsertRetired hook) { insert_retired_ = std::move(hook); }

private:
    Status RollBackOne(storage::PageStore& store, std::uint64_t txn_id, std::uint64_t head);
    Status Compensate(storage::PageStore& store, std::uint64_t txn_id, const UndoVersion& rec);
    // A record whose page is a B+ tree leaf: the row re-found by its key
    // (BD-R3 E1, BD-Q8 (a); recovery_undo.cpp states the walk). `owner` is
    // the recorded leaf's.
    Status CompensateOnLeaf(storage::PageStore& store, std::uint64_t txn_id,
                            const UndoVersion& rec, std::uint64_t owner);
    // The compensation itself, at the row's page and slot as found.
    Status Apply(storage::PageStore& store, std::uint64_t txn_id, const UndoVersion& rec,
                 PageId page_id, heap::PageView& view, std::uint16_t slot);

    // A row as the records of one chain name it: by page and slot on a heap or
    // catalog page, which moves none; by key and the recorded leaf's owner on a
    // B+ tree leaf, whose rows move.
    struct RowName {
        std::uint64_t tuple_key = 0;
        bool on_leaf = false;
        std::uint64_t place = 0;  // the page and slot, or the owner's oid
        auto operator<=>(const RowName&) const = default;
    };
    struct Address {
        PageId page = kInvalidPageId;
        std::uint16_t slot = 0;
    };
    // A record that found no row, its type saying whether it explains one
    // (an insert) or needs one explained.
    void FoundNoRow(const UndoVersion& rec, const RowName& row);

    // The rows this chain's newer writes found gone, no older insert met yet.
    std::map<RowName, Address> missing_;

    UndoLog& undo_;
    wal::WalManager* wal_;
    std::uint64_t compensations_ = 0;
    std::uint64_t transactions_ = 0;
    std::uint64_t already_done_ = 0;
    InsertRetired insert_retired_;
};

}  // namespace kds::txn
