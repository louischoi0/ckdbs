// BTREE-AB-001-S0's spike: of a dead leaf's cost in a range walk, how much
// is the fetch and how much the slot loop (H1,
// `instructions/v3.6.0/workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md`
// section 1).
//
// One `DevicePageStore` over one `MemoryPageDevice` (the engine's frame
// table and page latch, no device wait: every page stays resident), one
// thread, no log. A btree relation of three `int64` columns (168 rows a
// `--leaves` unit, about 166 slots a leaf; `oc_new_order` reads about 168) is
// loaded with `--leaves` units' worth of rows and one live row above them; every row below is deleted in one
// autocommit statement, and every leaf is passed to the engine's own retire
// (`exec::RetireLeafTombstones`), so the walk meets leaves whose every slot
// is retired - the leaves the C02 record measured at 2.03 to 2.28 us each.
//
// Timed, each the median of `--repeats` passes over the chain, ns a leaf:
//
//   walk    `SELECT id FROM dl WHERE id >= 1 ORDER BY id LIMIT 1` through
//           `CommandDispatcher::Dispatch`, less the same statement over a
//           one-row relation, divided by the chain's leaves (all dead but
//           the last, which holds the live row): the walk's whole
//           cost a dead leaf (fetch, slot loop, page bookkeeping);
//   fetch   `btree::BtreeFetchLeaf(kScan)`, the slot count and the right
//           link, leaf after leaf: the fetch alone;
//   scan    `fetch` plus `TryReadTupleIn` of every slot until one is not
//           retired: the price of F1's directory scan.
//
// So `walk - fetch` is the slot loop plus the walk's per-page bookkeeping
// (cycle guard, fetch note; a few ns), and H1 holds where it is the larger
// part. F1's saving is at most `walk - scan` (`scan` includes the fetch).
// A chain larger than the last-level cache (`--leaves 6270`, C02's
// rep 1 end, 51 MB) reads the walk with the pages cold in the CPU's cache
// as the cell's are. Not measured: a fault (no page is read from a device), more than one
// core (the frame table's sharing), the C02 cell's cache state.
//
// Run (Release, `bench/README.md` rule 1):
//     cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_BENCH=ON
//     cmake --build build-release -j --target kds_btree_ab_001_s0_dead_leaf_spike
//     taskset -c 2 ./build-release/kds_btree_ab_001_s0_dead_leaf_spike [--leaves N] [--repeats K]
//         [--armed P]
//
// `--armed P` arms the page latch for P pinners before the timed passes (a
// `cores = P` instance's latch; the threads are still one).

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/txn/manager.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using namespace kds;

[[noreturn]] void Die(const std::string& what, const std::string& why) {
    std::fprintf(stderr, "%s: %s\n", what.c_str(), why.c_str());
    std::exit(1);
}

class Instance {
public:
    Instance() {
        auto device = storage::MemoryPageDevice::Create();
        if (!device.ok()) Die("device", device.status().message());
        device_ = std::move(device.value());
        auto store = storage::DevicePageStore::Open(*device_, storage::FrameCapacity{1u << 18},
                                                    server::kFirstUserPageId);
        if (!store.ok()) Die("store", store.status().message());
        store_ = std::move(store.value());
        auto boot = bootstrap::BootstrapDatabase(*store_, 1000);
        if (!boot.ok()) Die("bootstrap", boot.status().message());
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(*store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, *store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, *store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/false, /*cabins=*/nullptr, &*mgr_);
    }
    std::string Must(const std::string& sql) {
        std::string out = dispatcher_->Dispatch(sql).response;
        if (out.rfind("ERR", 0) == 0) Die(sql, out);
        return out;
    }
    const catalog::TableAccess& Access(const char* table) {
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, table);
        if (!oid.ok()) Die(table, oid.status().message());
        auto ta = boot_->catalog.InitTableAccess(oid.value());
        if (!ta.ok()) Die(table, ta.status().message());
        return *ta.value();
    }
    storage::PageStore& store() { return *store_; }
    void ArmLatch(std::uint32_t pinners) { store_->SetLatchArmed(true, pinners); }
    txn::TransactionManager& txns() { return *mgr_; }

private:
    std::unique_ptr<storage::MemoryPageDevice> device_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<server::CommandDispatcher> dispatcher_;
};

double Median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// The chain from the leftmost leaf, its live-slot count beside each leaf.
struct Chain {
    std::vector<PageId> leaves;
    std::size_t dead_leaves = 0;
    std::size_t slots = 0;
};

Chain ReadChain(storage::PageStore& store, PageId root) {
    Chain chain;
    auto first = btree::BtreeLeftmostLeaf(store, root);
    if (!first.ok()) Die("leftmost", first.status().message());
    for (PageId at = first.value(); at != kInvalidPageId;) {
        auto ref = btree::BtreeFetchLeaf(store, at, storage::PageAccess::kRead);
        if (!ref.ok()) Die("fetch", ref.status().message());
        heap::PageView leaf(ref.value().bytes());
        const std::uint16_t n = leaf.slot_count();
        bool keyed = false;
        for (std::uint16_t i = 0; i < n; ++i) {
            heap::PageView::Tuple t{};
            if (leaf.TryReadTupleIn(i, n, t) != heap::PageView::TupleRead::kRetired) keyed = true;
        }
        chain.leaves.push_back(at);
        chain.slots += n;
        if (!keyed) ++chain.dead_leaves;
        at = leaf.next_page_id();
    }
    return chain;
}

}  // namespace

int main(int argc, char** argv) {
    std::size_t leaves = 1000;
    int repeats = 31;
    std::uint32_t armed = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--leaves" && i + 1 < argc) leaves = std::strtoull(argv[++i], nullptr, 10);
        if (arg == "--repeats" && i + 1 < argc) repeats = std::atoi(argv[++i]);
        if (arg == "--armed" && i + 1 < argc) armed = std::strtoul(argv[++i], nullptr, 10);
    }

    Instance db;
    db.Must("CREATE TABLE dl (id int64, a int64, b int64) BTREE");
    db.Must("CREATE TABLE one (id int64, a int64, b int64) BTREE");
    db.Must("INSERT INTO one VALUES (1, 0, 0)");

    // About 168 rows a leaf; one row more than the dead rows, kept live.
    const std::uint64_t dead_rows = leaves * 168;
    constexpr std::uint64_t kBatch = 500;
    for (std::uint64_t at = 1; at <= dead_rows + 1; at += kBatch) {
        std::string sql = "INSERT INTO dl VALUES ";
        const std::uint64_t end = std::min(at + kBatch, dead_rows + 2);
        for (std::uint64_t k = at; k < end; ++k) {
            if (k != at) sql += ", ";
            sql += "(" + std::to_string(k) + ", 0, 0)";
        }
        db.Must(sql);
    }
    db.Must("DELETE FROM dl WHERE id <= " + std::to_string(dead_rows));

    const catalog::TableAccess& dl = db.Access("dl");
    const PageId root = dl.desc_page_id;
    {
        Chain before = ReadChain(db.store(), root);
        std::size_t retired = 0;
        for (PageId leaf : before.leaves) {
            std::uint64_t key = 0;
            {
                auto ref = btree::BtreeFetchLeaf(db.store(), leaf, storage::PageAccess::kRead);
                if (!ref.ok()) Die("fetch", ref.status().message());
                key = heap::PageView(ref.value().bytes()).min_key();
            }
            auto r = exec::RetireLeafTombstones(db.store(), /*wal=*/nullptr, db.txns(), dl, key);
            if (!r.ok()) Die("retire", r.status().message());
            if (r.value().again) Die("retire", "a tombstone was left");
            retired += r.value().retired;
        }
        std::printf("retired %zu slots\n", retired);
    }
    const Chain chain = ReadChain(db.store(), root);
    std::printf("leaves %zu, dead %zu, slots %zu (%.1f a leaf)\n", chain.leaves.size(),
                chain.dead_leaves, chain.slots,
                static_cast<double>(chain.slots) / static_cast<double>(chain.leaves.size()));
    const std::string answer = db.Must("SELECT id FROM dl WHERE id >= 1 ORDER BY id LIMIT 1");
    std::printf("walk answers: %s\n", answer.c_str());

    const auto time_statement = [&](const std::string& sql) {
        std::vector<double> runs;
        for (int r = 0; r < repeats; ++r) {
            const auto t0 = Clock::now();
            db.Must(sql);
            runs.push_back(std::chrono::duration<double, std::nano>(Clock::now() - t0).count());
        }
        return Median(runs);
    };
    if (armed != 0) db.ArmLatch(armed);
    const double fixed = time_statement("SELECT id FROM one WHERE id >= 1 ORDER BY id LIMIT 1");
    const double walked = time_statement("SELECT id FROM dl WHERE id >= 1 ORDER BY id LIMIT 1");

    std::uint64_t checksum = 0;
    const auto time_chain = [&](bool scan) {
        std::vector<double> runs;
        for (int r = 0; r < repeats; ++r) {
            const auto t0 = Clock::now();
            for (PageId at = chain.leaves.front(); at != kInvalidPageId;) {
                auto ref = btree::BtreeFetchLeaf(db.store(), at, storage::PageAccess::kScan);
                if (!ref.ok()) Die("fetch", ref.status().message());
                heap::PageView leaf(ref.value().bytes());
                const std::uint16_t n = leaf.slot_count();
                checksum += n;
                if (scan) {
                    for (std::uint16_t i = 0; i < n; ++i) {
                        heap::PageView::Tuple t{};
                        if (leaf.TryReadTupleIn(i, n, t) != heap::PageView::TupleRead::kRetired) {
                            ++checksum;
                            break;
                        }
                    }
                }
                at = leaf.next_page_id();
            }
            runs.push_back(std::chrono::duration<double, std::nano>(Clock::now() - t0).count());
        }
        return Median(runs);
    };
    const double fetch = time_chain(false);
    const double scan = time_chain(true);

    const double n = static_cast<double>(chain.leaves.size());
    const double walk_leaf = (walked - fixed) / n;
    const double fetch_leaf = fetch / n;
    const double scan_leaf = scan / n;
    std::printf("statement over one row: %.0f ns\n", fixed);
    std::printf("statement over the chain: %.0f ns\n", walked);
    std::printf("a leaf: walk %.1f ns, fetch %.1f ns (%.1f %%), slot loop %.1f ns (%.1f %%), "
                "F1 scan %.1f ns (%.1f %% of walk)\n",
                walk_leaf, fetch_leaf, 100.0 * fetch_leaf / walk_leaf, walk_leaf - fetch_leaf,
                100.0 * (walk_leaf - fetch_leaf) / walk_leaf, scan_leaf,
                100.0 * scan_leaf / walk_leaf);
    std::fprintf(stderr, "checksum %llu\n", static_cast<unsigned long long>(checksum));
    return 0;
}
