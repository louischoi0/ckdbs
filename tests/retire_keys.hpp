#pragma once

// **A test's retire of a btree's delete-marked rows** (KEY-AA-001-S4).
//
// No statement retires a deleted row: the engine does, once the row's
// deleter is resolved for every reader (`docs/spec/heap-and-tuple.md`
// §4.1e) - on a tick a single-dispatcher test does not run, and through a
// lock table many fixtures do not have. A cell whose subject is what a
// retired slot leaves behind - a keyless slot in a leaf, an index entry
// naming no row, a released value - calls this instead: every delete-marked
// row keyed in `[lo, hi]` is retired through `exec::PurgeKey`, the engine's
// own primitive, as the tombstone its deleter stamped.
//
// **It judges no horizon** (RT1 is the caller's): for a quiescent test only,
// with no open reader and no undecided writer on the window.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/catalog/catalog.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/purge_key.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/manager.hpp"

namespace kds::testing_retire {

// What `key`'s slot in btree `table` is: 'L' live, 'D' delete-marked, '-' no
// keyed slot (never placed, or retired).
inline char SlotOf(catalog::Catalog& catalog, storage::PageStore& store, const std::string& table,
                   std::uint64_t key) {
    auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, table);
    EXPECT_TRUE(oid.ok()) << table << ": " << oid.status().message();
    if (!oid.ok()) return '?';
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << table << ": " << access.status().message();
    if (!access.ok()) return '?';
    auto at = btree::BtreeLookup(store, access.value()->desc_page_id, key);
    if (!at.ok()) return '-';
    auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
    EXPECT_TRUE(tuple.ok()) << tuple.status().message();
    return tuple.ok() && tuple.value().deleted ? 'D' : 'L';
}

// The rows retired. `wal` may be null (an unlogged fixture).
inline std::uint64_t RetireKeys(catalog::Catalog& catalog, storage::PageStore& store,
                                wal::WalManager* wal, const std::string& table,
                                std::uint64_t lo, std::uint64_t hi) {
    auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, table);
    EXPECT_TRUE(oid.ok()) << table << ": " << oid.status().message();
    if (!oid.ok()) return 0;
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << table << ": " << access.status().message();
    if (!access.ok()) return 0;
    std::uint64_t retired = 0;
    for (std::uint64_t key = lo; key <= hi; ++key) {
        std::uint64_t deleter = 0;
        {
            auto at = btree::BtreeLookup(store, access.value()->desc_page_id, key);
            if (!at.ok()) continue;  // never placed, or retired already
            auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
            EXPECT_TRUE(tuple.ok()) << tuple.status().message();
            if (!tuple.ok() || !tuple.value().deleted) continue;
            deleter = tuple.value().trx_id;
        }
        std::vector<exec::SpillRef> values;
        auto one = exec::PurgeKey(store, wal, *access.value(), key, deleter, values);
        EXPECT_TRUE(one.ok()) << table << " key " << key << ": " << one.status().message();
        const Status released = exec::ReleaseRetiredSpills(store, wal, values);
        EXPECT_TRUE(released.ok()) << released.message();
        if (one.ok() && one.value() == exec::PurgeOutcome::kPurged) ++retired;
    }
    return retired;
}

}  // namespace kds::testing_retire
