#include "kds/exec/purge_key.hpp"

#include <vector>

#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/heap_store.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"

namespace kds::exec {

namespace {

// **A write lookup and the verify, under the hold the retire will use**:
// the row keyed `id` - a btree's descent, a heap's Keystone index and rowid
// (DN-Q6 (a)) - held exclusive, and handed back only if it is still the
// tombstone `deleter` stamped; none otherwise (PU12's skip). The hold orders
// the purge against a named `INSERT` of `id`: its duplicate check reads the
// slot under the same page latch, so it meets either the tombstone
// (refused) or a keyless slot (placed), never a half-retired one.
StatusOr<std::optional<btree::Location>> HoldTombstone(storage::PageStore& store,
                                                       const catalog::TableAccess& access,
                                                       std::uint64_t id, std::uint64_t deleter) {
    auto at = LocateRow(store, access, id, storage::PageAccess::kWrite);
    if (!at.ok()) {
        if (at.status().code() == StatusCode::kNotFound) {
            return std::optional<btree::Location>{};
        }
        return at.status();
    }
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    if (!tuple.ok()) return tuple.status();
    if (!tuple.value().deleted || tuple.value().trx_id != deleter) {
        return std::optional<btree::Location>{};
    }
    return std::optional<btree::Location>{std::move(at.value())};
}

}  // namespace

StatusOr<PurgeOutcome> PurgeKey(storage::PageStore& store, wal::WalManager* wal,
                                const catalog::TableAccess& access, std::uint64_t id,
                                std::uint64_t deleter_trx_id, std::vector<SpillRef>& retired) {
    auto held = HoldTombstone(store, access, id, deleter_trx_id);
    if (!held.ok()) return held.status();
    if (!held.value().has_value()) return PurgeOutcome::kSkipped;
    btree::Location& tomb = *held.value();
    heap::PageView leaf(tomb.leaf.bytes());

    // The retire and its record, under the hold (AT-S21); a cell that
    // cannot be read refuses the key with the page untouched.
    if (Status s =
            RetireHeldTombstone(store, wal, access, leaf, tomb.page_id, tomb.slot, retired);
        !s.ok()) {
        return s;
    }
    return PurgeOutcome::kPurged;
}

}  // namespace kds::exec
