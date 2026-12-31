// PLAN-AE-002-S0: what a look at each signal a column gather could read costs.
// Not a build input of the tree. Built by hand:
//   g++ -std=c++20 -O3 -DNDEBUG -I include read_cost.cpp src/stats/relation_stats.cpp
// Each figure is the median of kRounds rounds, nothing writing beside it but in the last row.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <atomic>
#include <thread>
#include <vector>

#include "kds/sched/core_load.hpp"
#include "kds/stats/relation_stats.hpp"

using Clock = std::chrono::steady_clock;
static volatile std::uint64_t g_sink;

template <typename Fn>
void Time(const char* what, int calls, Fn&& fn) {
    constexpr int kRounds = 201;
    std::vector<double> ns;
    for (int r = 0; r < kRounds; ++r) {
        const auto t0 = Clock::now();
        for (int i = 0; i < calls; ++i) fn(i);
        ns.push_back(std::chrono::duration<double, std::nano>(Clock::now() - t0).count() / calls);
    }
    std::sort(ns.begin(), ns.end());
    std::printf("%-58s median %10.1f ns   p99 %10.1f ns\n", what, ns[ns.size() / 2],
                ns[ns.size() * 99 / 100]);
}

int main() {
    using kds::sched::CoreLoad;
    using kds::stats::RelationStats;
    using kds::stats::RelationWrite;
    std::printf("sizeof(RelationActivity) = %zu\n", sizeof(kds::stats::RelationActivity));

    Time("one core's load slot, four fields", 1000, [](int i) {
        const CoreLoad::Slot& s = CoreLoad::Of(static_cast<std::uint32_t>(i) & 3u);
        g_sink = s.busy_ppm.load(std::memory_order_relaxed) +
                 s.foreground_ppm.load(std::memory_order_relaxed) +
                 s.queued_foreground.load(std::memory_order_relaxed) +
                 s.window_end_ns.load(std::memory_order_relaxed);
    });
    Time("steady_clock read", 1000, [](int) {
        g_sink = static_cast<std::uint64_t>(Clock::now().time_since_epoch().count());
    });

    // Cores that have written, each the same 20 relations; then 1,000.
    std::uint32_t cores = 0;
    for (const std::uint32_t upto : {1u, 4u, 8u}) {
        for (; cores < upto; ++cores) {
            for (kds::catalog::Oid oid = 1000; oid < 1020; ++oid) {
                RelationStats::Record(cores, oid, RelationWrite::kInsert, 1);
            }
        }
        char what[96];
        std::snprintf(what, sizeof what, "RelationStats::Snapshot, %u cores wrote 20 relations", upto);
        Time(what, 5, [](int) { g_sink = RelationStats::Snapshot().size(); });
    }
    for (std::uint32_t c = 0; c < 8; ++c) {
        for (kds::catalog::Oid oid = 2000; oid < 2980; ++oid) {
            RelationStats::Record(c, oid, RelationWrite::kInsert, 1);
        }
    }
    Time("RelationStats::Snapshot, 8 cores wrote 1,000 relations", 5,
         [](int) { g_sink = RelationStats::Snapshot().size(); });

    // The lookup of one relation in one part, which `Snapshot` could be
    // replaced by: `CounterTable::Peek`, which no caller reaches today.
    static kds::stats::CounterTable<kds::stats::RelationActivity, RelationStats::kRelationsPerCore> part;
    for (std::uint64_t oid = 1000; oid < 2000; ++oid) part.CountsOf(oid)->inserts.add(1);
    Time("CounterTable::Peek, one relation in one core's part", 1000, [](int i) {
        const auto* a = part.Peek(1000 + (static_cast<std::uint64_t>(i) * 37) % 1000);
        g_sink = a->inserts.get() + a->updates.get() + a->deletes.get();
    });

    // A leaf copied out, so that no latch is held while its values are read:
    // from pages the last-level cache holds, then from ones it does not.
    alignas(64) static std::byte page[8192];
    for (const std::size_t mib : {std::size_t{4}, std::size_t{1024}}) {
        std::vector<std::byte> pool(mib << 20, std::byte{1});
        const std::size_t pages = pool.size() / 8192;
        std::uint64_t at = 1;
        char what[96];
        std::snprintf(what, sizeof what, "8 KiB page copied out of %zu MiB, random page", mib);
        Time(what, 1000, [&](int) {
            at = at * 6364136223846793005ull + 1442695040888963407ull;
            std::memcpy(page, pool.data() + (at >> 33) % pages * 8192, 8192);
            g_sink = static_cast<std::uint64_t>(page[100]);
        });
    }

    // One word a second thread keeps writing: what a look at a counter pays
    // where its writer is another core (the log's append point, the disk
    // queue's counts, a peer's load slot). Unpinned by this file: the run's
    // taskset names the two CPUs. The pause lets the writer take the line back.
    alignas(64) static std::atomic<std::uint64_t> word{0};
    const auto look = [](int) {
        g_sink = word.load(std::memory_order_acquire);
        for (int i = 0; i < 1000; ++i) asm volatile("" ::: "memory");
    };
    Time("one word nobody writes, and a pause", 1000, look);
    std::atomic<bool> done{false};
    std::thread writer([&] {
        while (!done.load(std::memory_order_relaxed)) word.fetch_add(1, std::memory_order_relaxed);
    });
    Time("one word another core keeps writing, and the pause", 1000, look);
    done.store(true);
    writer.join();
    return 0;
}
