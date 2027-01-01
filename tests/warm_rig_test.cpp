// **`WARM` on two reactors** (IO-AE-001-S3; `docs/spec/page.md` §12.3): the
// whole engine on the two-core rig over a pool smaller than the relation, the
// device answering "would wait" until a reader's thread has named the page.
// `warm_test.cpp` holds what one thread can show; here a warm parks on its
// session's core, is woken by the thread that made its read, and runs beside
// the other core's reads and writes of the same relation.
//
// The reactors run under the suspend audit and strict wait scopes
// (`CoreRuntime::Run`): a pin or a span held across a warm's park aborts the
// cell (R6).

#include "two_core_rig.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "frame_budget_override.hpp"
#include "kds/sched/coro.hpp"
#include "kds/server/session.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/thread_disk_queue.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

constexpr int kRows = 1200;
constexpr std::size_t kFrames = 320;

struct Script {
    Session session;
    std::vector<std::string> lines;
    std::vector<std::string> replies;
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        DispatchOutcome out;
        co_await d.DispatchAsync(s.lines[i], &s.session, &out);
        s.replies.push_back(out.response);
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

TEST(WarmRigTest, WarmsParkBesideReadsSplitsAndDeletesOfBothCoresAndChangeNoAnswer) {
    const WithoutFrameBudgetOverride exact_capacity;
    TwoCoreRig::Options options;
    options.buffer_pool_frames = kFrames;
    options.unit_stamps = true;
    auto opened = TwoCoreRig::Open(options);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    TwoCoreRig& rig = *opened.value();
    CommandDispatcher& d0 = rig.core(0).dispatcher();
    ASSERT_EQ(d0.Dispatch("CREATE TABLE t (id int64 PRIMARY KEY, grp int64, name varchar(2000))")
                  .response.rfind("CREATED", 0),
              0u);
    const std::string wide(1900, 'x');
    for (int at = 2; at <= kRows * 2;) {  // the even keys
        std::string sql = "INSERT INTO t VALUES ";
        for (int n = 0; n < 40 && at <= kRows * 2; ++n, at += 2) {
            sql += (n != 0 ? ", (" : "(") + std::to_string(at) + ", " + std::to_string(at % 97) +
                   ", '" + wide + "')";
        }
        const std::string reply = d0.Dispatch(sql).response;
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
        ASSERT_TRUE(rig.wal().DrainOnce().ok());
        ASSERT_TRUE(rig.store().Sync().ok());
    }

    rig.memory_device()->SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
    std::optional<storage::ThreadDiskQueue> queue(std::in_place, rig.device());
    queue->Start(4, &rig.wakers());
    for (std::uint32_t core : {0u, 1u}) rig.core(core).dispatcher().set_disk_queue(&*queue);
    for (std::uint32_t core : {0u, 1u}) rig.core(core).dispatcher().warm_rate().Set(1'000'000);

    // Core 0: a warm of sixteen keys, then a read of one of them, over and
    // over. Core 1: inserts between those keys, whose splits move them, and
    // deletes, with warms of its own.
    Script reads, writes;
    std::vector<int> keys;
    for (int k = 2; k + 16 * 74 <= kRows * 2; k += 38) {
        std::string warm = "WARM t WHERE id IN (" + std::to_string(k);
        for (int n = 1; n < 16; ++n) warm += ", " + std::to_string(k + n * 74);
        reads.lines.push_back(warm + ")");
        reads.lines.push_back("SELECT id, grp FROM t WHERE id = " + std::to_string(k + 74));
        keys.push_back(k + 74);
        writes.lines.push_back("INSERT INTO t VALUES (" + std::to_string(k + 75) + ", 1, '" +
                               wide + "')");
        writes.lines.push_back("WARM t WHERE id IN (" + std::to_string(k + 75) + ", " +
                               std::to_string(k + 700) + ")");
        writes.lines.push_back("DELETE FROM t WHERE id = " + std::to_string(k + 75));
    }
    for (auto [core, script] : {std::pair{0u, &reads}, std::pair{1u, &writes}}) {
        rig.core(core).scheduler().Submit(
            sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                RunScript(rig.core(core).dispatcher(), *script)));
    }
    rig.Start();
    const bool ended = Within(60000ms, [&] {
        return reads.done.load() == reads.lines.size() && writes.done.load() == writes.lines.size();
    });
    // Every warm's own end too: each key it named is counted once, reached or
    // let go, and its hints are given back. The scripts can end before it.
    const auto settled = [](const WarmCounters& c) {
        std::uint64_t ended = c.keys_no_read.load() + c.keys_read.load();
        for (const auto& let_go : c.dropped) ended += let_go.load();
        return ended == c.keys.load();
    };
    const WarmCounters& a = d0.warm_counters();
    const WarmCounters& b = rig.core(1).dispatcher().warm_counters();
    const bool drained = Within(10000ms, [&] {
        return settled(a) && settled(b) && queue->hints_in_flight() == 0;
    });
    queue->Stop();
    rig.Stop();
    for (std::uint32_t core : {0u, 1u}) rig.core(core).dispatcher().set_disk_queue(nullptr);
    ASSERT_TRUE(ended) << "core 0 at " << reads.done.load() << ", core 1 at "
                       << writes.done.load();
    EXPECT_TRUE(drained);

    for (std::size_t i = 0; i < reads.replies.size(); i += 2) {
        EXPECT_EQ(reads.replies[i], "WARM");
        const int key = keys[i / 2];
        EXPECT_NE(reads.replies[i + 1].find(std::to_string(key) + "," + std::to_string(key % 97)),
                  std::string::npos)
            << reads.lines[i + 1] << " -> " << reads.replies[i + 1];
    }
    for (std::size_t i = 0; i < writes.replies.size(); ++i) {
        EXPECT_EQ(writes.replies[i].rfind("ERR", 0), std::string::npos)
            << writes.lines[i].substr(0, 60) << " -> " << writes.replies[i];
    }
    EXPECT_GT(a.parks.load(), 0u) << "no warm parked on core 0";
    EXPECT_GT(b.parks.load(), 0u) << "no warm parked on core 1";
    EXPECT_GT(a.keys_read.load(), 0u);
    for (const WarmCounters* c : {&a, &b}) {
        EXPECT_EQ(c->dropped[static_cast<std::size_t>(WarmDrop::kFailed)].load(), 0u);
    }
    // Whether a read of the scripts met a warmed page is their race to win. A
    // walk after them meets the ones still resident, whoever won.
    const std::string walked = d0.Dispatch("SELECT COUNT(*) FROM t WHERE grp >= 0").response;
    EXPECT_NE(walked.find(std::to_string(kRows)), std::string::npos) << walked;
    const auto pool = rig.store().pool_counters();
    EXPECT_GT(pool.hinted, 0u);
    EXPECT_GT(pool.hinted_used, 0u) << "no read met a page a warm had brought";
}

}  // namespace
}  // namespace kds::server
