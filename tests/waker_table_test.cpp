// AU-S1: the kick, AR0-6's one cross-core primitive.
//
// What these pin is that a reactor is wakeable **without a transport**. Until
// AU-S1 `may_sleep` read `transport_ != nullptr`, so a reactor with no
// transport never raised its `sleeping` flag and could not be woken at all -
// it only ever timed out. Retiring the ring would have taken every cross-core
// wake with it, silently, and the symptom would have been latency rather than
// a failure.
//
// A real `EpollIoBackend` and a real `SystemClock`, deliberately: a
// `NullIoBackend` never blocks, so a wake test against one would assert
// nothing about waking.

#include <atomic>
#include <chrono>
#include <thread>

#include <gtest/gtest.h>

#include <functional>

#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/sched/task.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/sched/waker_table.hpp"

namespace kds::sched {
namespace {

TEST(WakerTableTest, AKickEndsAPeersIdleBlockWithNoTransportAttached) {
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok()) << backend.status().message();
    SystemClock clock;
    SchedulerConfig config;
    // Long enough that timing out rather than waking is a failure, not a
    // slow pass.
    config.max_idle_block_ms = 5000;
    WakerTable table(/*core_count=*/2);
    Scheduler scheduler(clock, backend.value(), config);
    ASSERT_TRUE(scheduler.AttachWakerTable(&table, /*core_id=*/0).ok());

    std::atomic<bool> stop{false};
    std::atomic<int> turns{0};
    std::thread reactor([&] {
        while (!stop.load(std::memory_order_acquire)) {
            scheduler.RunOnce();
            turns.fetch_add(1, std::memory_order_relaxed);
        }
    });

    // Let it reach the block. Without a kick the loop advances about once
    // per five seconds.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const int before = turns.load(std::memory_order_relaxed);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (turns.load(std::memory_order_relaxed) <= before &&
           std::chrono::steady_clock::now() < deadline) {
        table.Kick(0);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    EXPECT_GT(turns.load(std::memory_order_relaxed), before)
        << "the reactor never came out of its idle block, so the kick did not reach it";
    EXPECT_GT(table.kicks(), 0u) << "every kick was skipped, so the reactor never slept";

    // **Bounded teardown, so a broken wake fails rather than hangs.** The
    // first version of this spun until the reactor advanced, which with the
    // wake broken is forever - and a hanging cell says less than a failing
    // one. Mutating `may_sleep` back to requiring a transport was what
    // showed it: the assertions above fire correctly, and then the teardown
    // spun. The reactor leaves its block within `max_idle_block_ms`
    // regardless, so join is safe once the kicks stop.
    stop.store(true, std::memory_order_release);
    const auto teardown_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (std::chrono::steady_clock::now() < teardown_deadline) {
        table.Kick(0);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    reactor.join();
}

TEST(WakerTableTest, AKickToABusyReactorWritesNothing) {
    // The `sleeping` flag's whole job: a reactor that is not blocked costs
    // no syscall. Nothing runs this reactor, so the flag is never raised and
    // every kick must be skipped rather than written.
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok()) << backend.status().message();
    SystemClock clock;
    WakerTable table(/*core_count=*/1);
    Scheduler scheduler(clock, backend.value());
    ASSERT_TRUE(scheduler.AttachWakerTable(&table, /*core_id=*/0).ok());

    for (int i = 0; i < 100; ++i) table.Kick(0);

    EXPECT_EQ(table.kicks(), 0u) << "a kick was written to a reactor that was never asleep";
    EXPECT_EQ(table.kicks_skipped(), 100u);
}

// **EN-R1: a kick that lands after the reactor's last poll and before it
// blocks is not slept through** (EN-S1). The window is forced, not raced
// for: the reactor is driven by hand, so "after its last poll, before it
// raises the sleeping bit" is simply between two `RunOnce` calls. The kick
// finds the reactor not blocking - written as nothing, before EN-S1 lost -
// and the next `RunOnce`, which would block for the whole idle block, must
// instead re-poll the parked task and finish it at once.
sched::Coro WaitFor(const std::function<bool()>* pred, bool* done) {
    co_await WaitUntil{pred};
    *done = true;
    co_return Status::OK();
}

TEST(WakerTableTest, AKickBetweenTheLastPollAndTheBlockIsNotSleptThrough) {
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok()) << backend.status().message();
    SystemClock clock;
    SchedulerConfig config;
    config.max_idle_block_ms = 5000;  // a slept-through kick is a 5 s turn
    WakerTable table(/*core_count=*/1);
    Scheduler scheduler(clock, backend.value(), config);
    ASSERT_TRUE(scheduler.AttachWakerTable(&table, /*core_id=*/0).ok());

    std::atomic<bool> published{false};
    const std::function<bool()> pred = [&] { return published.load(std::memory_order_acquire); };
    bool done = false;
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, WaitFor(&pred, &done)));
    // Two turns: the submit's, which advanced, then one whose every poll
    // found the predicate false - after which the next turn would block.
    const auto turn_ms = [&] {
        const auto t0 = std::chrono::steady_clock::now();
        scheduler.RunOnce();
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now() - t0)
            .count();
    };
    ASSERT_LT(turn_ms(), 1000);
    ASSERT_LT(turn_ms(), 1000);
    ASSERT_FALSE(done);
    const std::uint64_t blocks_before = scheduler.idle_blocks();

    // The window: published, kicked, the reactor not yet blocking.
    published.store(true, std::memory_order_release);
    table.Kick(0);
    EXPECT_EQ(table.kicks(), 0u) << "the reactor was not blocking, so nothing is written";

    EXPECT_LT(turn_ms(), 1000) << "the reactor slept through a kick that landed before its block";
    EXPECT_TRUE(done) << "the parked task was not re-polled after the kick";
    EXPECT_EQ(scheduler.idle_blocks(), blocks_before) << "the turn blocked";
    EXPECT_EQ(scheduler.kicks_found_pending(), 1u);
}

TEST(WakerTableTest, AnUnregisteredCoreIsNeverKickedAndIsNotAnError) {
    // A core that registers nothing falls back to its idle block, which is
    // what every single-core build does. Out of range is the same: the table
    // is not the place to discover a bad core id.
    WakerTable table(/*core_count=*/2);
    table.Kick(0);
    table.Kick(1);
    table.Kick(7);
    EXPECT_EQ(table.kicks(), 0u);
    EXPECT_EQ(table.kicks_skipped(), 0u) << "an unregistered core is not a skipped kick";
}

TEST(WakerTableTest, AReactorGoneIsUnregisteredSoALaterKickTouchesNothing) {
    // Another core's destructor runs after this one's: its transaction
    // manager releases an open transaction's locks and kicks the cores the
    // waiters were on. The scheduler's own entry has to have gone with it,
    // or the kick reads a freed flag (BS-S7's history cells under ASan).
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok()) << backend.status().message();
    SystemClock clock;
    WakerTable table(/*core_count=*/1);
    {
        Scheduler scheduler(clock, backend.value(), SchedulerConfig{});
        ASSERT_TRUE(scheduler.AttachWakerTable(&table, /*core_id=*/0).ok());
    }
    table.Kick(0);
    EXPECT_EQ(table.kicks(), 0u);
    EXPECT_EQ(table.kicks_skipped(), 0u) << "the kick read an entry whose reactor is gone";
}

}  // namespace
}  // namespace kds::sched
