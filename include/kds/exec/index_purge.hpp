#pragma once

#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/txn/lock_table.hpp"

// An index entry purge (DD, `instructions/v3.5.0/workorder-dd-index-entry-
// purge.md`): the entries of a live secondary index that no reader can
// reach and no writer can need, taken out of the tree in place.
//
// ---- The protocol ---------------------------------------------------------
//
// One attempt walks a bounded run of leaves. Per leaf, three phases, as the
// backfill works (DD-R5, `parser-v2.md` I15's R1):
//
//   1. copy the leaf's entries out under a shared hold, and drop it;
//   2. for each tuple key the copy names, take that row's tuple unit in `U`,
//      try-only (a refusal skips the row), and judge it with no
//      page held: `OwedIndexEntries`, the rebuild's own walk (DD-R1). An
//      entry naming the row that serves no owed entry (`SameOwedEntry`) is
//      dead;
//   3. take the dead entries out (`IndexRemoveEntries`: a write descent per
//      leaf, the leaf held exclusive, a leaf's first entry never removed),
//      each rewritten leaf logged as one `FULL_PAGE_IMAGE` at `kNoTxnId`
//      under the hold that changed it (DD-R6), then give the units back.
//
// **The fence** (DD-Q2 (a), DD-R3): every writer that puts a version of a
// row on a page holds the row's tuple unit in `U` or `X`, or a range or
// relation unit over it, from before its page write to its decide, and a
// rollback compensates before it releases. So while the purge holds a row's
// `U` no version of it is written, and no append of its - including one
// `IndexInsert` absorbs as a byte-identical duplicate (§1.2 F) - can rely
// on an entry being removed. The caller holds the relation's `IX` across
// the attempt (DD-R10).
//
// **The horizon** (DD-R2): a version is owed nothing only once its
// superseding writer is resolved for every reader, and every view an index
// is probed under is registered with the horizon or reads latest state
// (DD-S0's census).

namespace kds::txn {
class TransactionManager;
}
namespace kds::wal {
class WalManager;
}

namespace kds::exec {

struct IndexPurgeAttempt {
    std::uint64_t read = 0;      // entries the walked leaves held, those judged under `only`
    std::uint64_t removed = 0;   // entries taken out
    std::uint64_t skipped = 0;   // rows whose unit was refused: their entries stay
    // The first entry of the leaf the next attempt starts at, or empty when
    // the walk reached the rightmost leaf. A leaf's first entry is never
    // removed, so the key still names a leaf when the next attempt seeks it.
    std::vector<std::byte> resume;
};

// One attempt over `ix` of relation `access`, from the leaf `from` seeks to
// (empty: the leftmost) across at most `max_leaves` leaves, by holder `txn`
// (`PurgeIndexRun`'s read-holder id, no transaction), whose `holdings`
// already carry the relation's `IX`. Each row's
// tuple unit is asked in `U` without waiting, and every unit granted is given
// back before the next leaf. `out` counts what was done **whatever the
// answer**: a refusal part-way keeps every leaf already rewritten, and says
// how many entries went (DD-R9). `wal` null logs nothing (tests).
// `only`, on a heap: the rowids whose entries are judged, every other entry
// passed over and its row's unit not asked.
Status PurgeIndexLeaves(storage::PageStore& store, catalog::Catalog& catalog,
                        const catalog::TableAccess& access, const txn::TransactionManager* txns,
                        wal::WalManager* wal, txn::LockTable& locks, std::uint64_t holder,
                        txn::LockHoldings& holdings, const catalog::TableAccess::IndexRef& ix,
                        std::span<const std::byte> from, std::uint32_t max_leaves,
                        IndexPurgeAttempt& out, const std::set<std::uint64_t>* only = nullptr);

// **The Keystone entries of `keys`, ascending, on heap `access`**, judged and
// removed as `PurgeIndexLeaves` does a leaf's: the same units, the same judge,
// the same record, asked of the entries of those keys alone. An entry a
// reader is still owed, a unit refused and a leaf's first entry stay, for the
// slot release's own purge.
Status PurgeKeystoneEntries(storage::PageStore& store, catalog::Catalog& catalog,
                            const catalog::TableAccess& access, const txn::TransactionManager* txns,
                            wal::WalManager* wal, txn::LockTable& locks, std::uint64_t holder,
                            txn::LockHoldings& holdings, std::span<const std::uint64_t> keys,
                            IndexPurgeAttempt& out);

// The first index of `access` with an oid above `after`, or null: creation
// order (`TableAccess::indexes` is sorted by oid). And the one with `oid`.
const catalog::TableAccess::IndexRef* IndexAfter(const catalog::TableAccess& access,
                                                 std::uint64_t after);
const catalog::TableAccess::IndexRef* IndexById(const catalog::TableAccess& access,
                                                std::uint64_t oid);

// **Every index of one relation, purged once** - what a heap's slot release
// runs before it verifies (`heap_release.hpp`) and what the unasked driver
// runs on its own (`index_purge_driver.hpp`): the indexes in creation order,
// each walked left to right, one `PurgeIndexLeaves` attempt a step. Its place
// is an index's oid and a resume entry, so an index created or dropped
// between two steps moves it nowhere, and nothing is held between steps. An
// index dropped or still being built (DD-R8) is passed over.
class RelationIndexPurge {
public:
    // One attempt of at most `max_leaves` leaves on the index the pass is at,
    // the caller's arguments as `PurgeIndexLeaves` takes them; `out` counts
    // what it did whatever the answer. `done()` once no index is left.
    Status Step(storage::PageStore& store, catalog::Catalog& catalog,
                const catalog::TableAccess& access, const txn::TransactionManager* txns,
                wal::WalManager* wal, txn::LockTable& locks, std::uint64_t holder,
                txn::LockHoldings& holdings, std::uint32_t max_leaves, IndexPurgeAttempt& out,
                const std::set<std::uint64_t>* only = nullptr);
    bool done() const noexcept { return done_; }

private:
    std::uint64_t index_oid_ = 0;  // the index the pass is on; 0: the next after `done_oid_`
    std::uint64_t done_oid_ = 0;
    std::vector<std::byte> resume_;
    bool done_ = false;
};

}  // namespace kds::exec
