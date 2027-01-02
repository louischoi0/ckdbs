#include "kds/sched/coro.hpp"

#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"

#include "coro_wait_for.hpp"

// C++20 stackless coroutines as the task representation (docs/spec/sched.md §3,
// settled 2026-08-05).
//
// The last test is the one that matters: a **cross-core request/response**,
// which is the thing that could not be written at all before this and which
// blocks the whole of workplan P4. Everything above it is the machinery that
// has to be right for that one to mean anything.

namespace kds::sched {
namespace {

TEST(CoroTest, ACoroutineDoesNotRunUntilItIsPolled) {
    // Lazy start: creating the frame and running the body are two acts, as
    // they are for every other task.
    int ran = 0;
    auto body = [&ran]() -> Coro {
        ++ran;
        co_return Status::OK();
    };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    EXPECT_EQ(ran, 0) << "the body ran at construction";

    EXPECT_EQ(task->Poll(), PollResult::kDone);
    EXPECT_EQ(ran, 1);
}

TEST(CoroTest, AYieldSuspendsAndResumesWhereItLeftOff) {
    std::vector<int> marks;
    auto body = [&marks]() -> Coro {
        marks.push_back(1);
        co_await Yield{};
        marks.push_back(2);
        co_await Yield{};
        marks.push_back(3);
        co_return Status::OK();
    };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    EXPECT_EQ(task->Poll(), PollResult::kSuspended);
    EXPECT_EQ(marks, (std::vector<int>{1}));
    EXPECT_EQ(task->Poll(), PollResult::kSuspended);
    EXPECT_EQ(marks, (std::vector<int>{1, 2}));
    EXPECT_EQ(task->Poll(), PollResult::kDone);
    EXPECT_EQ(marks, (std::vector<int>{1, 2, 3}));
}

TEST(CoroTest, TheReturnedStatusReachesTheCompletionCallback) {
    Status reported = Status::OK();
    auto body = []() -> Coro { co_return Status::Unsupported("nope"); };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, body(),
                             [&reported](const Status& s) { reported = s; });
    EXPECT_EQ(task->Poll(), PollResult::kDone);
    EXPECT_EQ(reported.code(), StatusCode::kUnsupported);
    EXPECT_EQ(reported.message(), "nope");
}

TEST(CoroTest, AWaitDoesNotResumeUntilItsFlagIsSet) {
    // The bug this exists to prevent: `await_ready` runs once, at the
    // co_await, so a naive awaitable suspends once and then resumes on the
    // next poll whatever the condition says. The re-test lives in Poll().
    bool ready = false;
    bool past_the_wait = false;
    auto body = [&]() -> Coro {
        co_await WaitFor{&ready};
        past_the_wait = true;
        co_return Status::OK();
    };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(task->Poll(), PollResult::kSuspended);
        EXPECT_FALSE(past_the_wait) << "resumed on poll " << i << " with the flag still false";
    }

    ready = true;
    EXPECT_EQ(task->Poll(), PollResult::kDone);
    EXPECT_TRUE(past_the_wait);
}

TEST(CoroTest, AWaitOnAnAlreadySetFlagNeverSuspends) {
    // A reply that arrived before the wait began must cost nothing.
    bool ready = true;
    auto body = [&ready]() -> Coro {
        co_await WaitFor{&ready};
        co_return Status::OK();
    };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    EXPECT_EQ(task->Poll(), PollResult::kDone) << "an already-satisfied wait suspended";
    EXPECT_EQ(task->resumes(), 1u);
}

TEST(CoroTest, WaitingCostsNoResumes) {
    // The claim the header makes: a long wait is a predicate call per
    // reactor turn, not a resumed frame.
    bool ready = false;
    auto body = [&ready]() -> Coro {
        co_await WaitFor{&ready};
        co_return Status::OK();
    };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    task->Poll();  // runs to the co_await and parks
    const std::uint64_t after_park = task->resumes();
    for (int i = 0; i < 20; ++i) task->Poll();
    EXPECT_EQ(task->resumes(), after_park) << "a parked coroutine was resumed while waiting";
}

TEST(CoroTest, DroppingASuspendedTaskDestroysItsFrame) {
    // What makes a cancelled or abandoned statement leak nothing. The
    // destructor of a local inside the coroutine body runs when the frame
    // is destroyed, which is what this observes.
    struct Tracker {
        bool* destroyed;
        ~Tracker() { *destroyed = true; }
    };

    bool destroyed = false;
    auto body = [&destroyed]() -> Coro {
        Tracker t{&destroyed};
        co_await Yield{};
        co_return Status::OK();
    };

    {
        auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
        EXPECT_EQ(task->Poll(), PollResult::kSuspended);
        EXPECT_FALSE(destroyed);
    }
    EXPECT_TRUE(destroyed) << "a suspended coroutine's frame leaked";
}

TEST(CoroTest, ACoroutineNeverPolledIsStillCleanedUp) {
    bool destroyed = false;
    struct Tracker {
        bool* destroyed;
        ~Tracker() { *destroyed = true; }
    };
    auto body = [&destroyed]() -> Coro {
        Tracker t{&destroyed};
        co_await Yield{};
        co_return Status::OK();
    };

    { auto task = MakeCoroTask(SchedulingGroup::kForeground, body()); }
    // Never started, so the Tracker was never constructed - what matters is
    // that destroying the frame does not crash or assert.
    EXPECT_FALSE(destroyed);
}

// ---- On a real reactor -------------------------------------------------

TEST(CoroTest, TheSchedulerRunsACoroutineToCompletionAcrossIterations) {
    // No change to Scheduler was needed for any of this: kSuspended/kDone
    // was already a coroutine's resume protocol.
    ManualClock clock;
    NullIoBackend io;
    Scheduler scheduler(clock, io);

    int steps = 0;
    bool finished = false;
    auto body = [&steps]() -> Coro {
        for (int i = 0; i < 3; ++i) {
            ++steps;
            co_await Yield{};
        }
        co_return Status::OK();
    };

    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, body(),
                                  [&finished](const Status&) { finished = true; }));
    for (int i = 0; i < 10 && !finished; ++i) scheduler.RunOnce();

    EXPECT_TRUE(finished);
    EXPECT_EQ(steps, 3);
}

TEST(CoroTest, AWaitingCoroutineDoesNotBlockTheCore) {
    // sched.md §3's whole point: waiting is suspension, not occupation.
    ManualClock clock;
    NullIoBackend io;
    Scheduler scheduler(clock, io);

    bool ready = false;
    bool finished = false;
    auto waiter = [&ready]() -> Coro {
        co_await WaitFor{&ready};
        co_return Status::OK();
    };
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, waiter(),
                                  [&finished](const Status&) { finished = true; }));

    int other_work = 0;
    for (int i = 0; i < 5; ++i) {
        scheduler.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground, [&] {
            ++other_work;
            return PollResult::kDone;
        }));
    }

    for (int i = 0; i < 10; ++i) scheduler.RunOnce();
    EXPECT_FALSE(finished);
    EXPECT_EQ(other_work, 5) << "a waiting coroutine held the core";

    ready = true;
    for (int i = 0; i < 5 && !finished; ++i) scheduler.RunOnce();
    EXPECT_TRUE(finished);
}

// `ACoroutineDoesACrossCoreRequestAndResponse` stood here until AT-S10d: it
// sent a request over the ring and parked on the reply, the shape the id
// leases and the step pipeline used. The ring retired with the last of
// them; a coroutine that waits on another core now parks on shared state
// and is kicked (`scheduler_test.cpp`'s parked-coroutine cell).

// ---- Suspension safety -------------------------------------------------
//
// The rule the executor's coming suspension points have to obey, made
// mechanical *before* any of them exists. R1 already forbids a page fetch
// under a live span; suspending under one is worse, because the span stays
// live across every other statement that runs on this core in between.

TEST(CoroSuspendAuditTest, NoAuditInstalledMeansNothingIsReported) {
    ResetSuspendAudit();
    SetSuspendAudit(nullptr);

    auto body = []() -> Coro {
        co_await Yield{};
        co_return Status::OK();
    };
    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    task->Poll();
    EXPECT_FALSE(SuspendAuditTripped());
}

TEST(CoroSuspendAuditTest, ASuspensionUnderAnUnsafeConditionIsReported) {
    ResetSuspendAudit();
    static bool unsafe = false;
    SetSuspendAudit([]() -> std::string_view {
        return unsafe ? std::string_view("holding something it must not hold")
                      : std::string_view();
    });

    auto body = []() -> Coro {
        co_await Yield{};
        co_return Status::OK();
    };

    // Safe: suspending reports nothing.
    auto ok_task = MakeCoroTask(SchedulingGroup::kForeground, body());
    ok_task->Poll();
    EXPECT_FALSE(SuspendAuditTripped());

    // Unsafe: the same suspension is caught.
    unsafe = true;
    auto bad_task = MakeCoroTask(SchedulingGroup::kForeground, body());
    bad_task->Poll();
#ifndef NDEBUG
    EXPECT_TRUE(SuspendAuditTripped()) << "a suspension under an unsafe condition went unnoticed";
    EXPECT_EQ(SuspendAuditReason(), "holding something it must not hold");
#endif

    unsafe = false;
    SetSuspendAudit(nullptr);
    ResetSuspendAudit();
}

TEST(CoroSuspendAuditTest, ACompletedCoroutineIsNeverAudited) {
    // The audit is about being *parked*, not about running. A coroutine
    // that finishes in one poll held nothing across anything.
    ResetSuspendAudit();
    SetSuspendAudit([]() -> std::string_view { return "should not be consulted"; });

    auto body = []() -> Coro { co_return Status::OK(); };
    auto task = MakeCoroTask(SchedulingGroup::kForeground, body());
    EXPECT_EQ(task->Poll(), PollResult::kDone);
    EXPECT_FALSE(SuspendAuditTripped());

    SetSuspendAudit(nullptr);
    ResetSuspendAudit();
}


// ---- Nested awaits (P4d-1): the executor conversion's primitive ----------

TEST(CoroNestedTest, AThreeDeepChainCompletesAndStatusesPropagate) {
    // The executor's spine is mutually recursive, so the chain shape is the
    // contract: parent awaits child awaits grandchild, each contributing to
    // one observable order, and the grandchild's error surfacing at the top
    // exactly as a return value would have.
    std::vector<int> order;

    auto grandchild = [&]() -> Coro {
        order.push_back(3);
        co_return Status::NotFound("bottom says no");
    };
    auto child = [&]() -> Coro {
        order.push_back(2);
        Status inner = co_await grandchild();
        EXPECT_EQ(inner.code(), StatusCode::kNotFound);
        co_return inner;  // propagated, as the executor's Status returns will be
    };
    auto parent = [&]() -> Coro {
        order.push_back(1);
        co_return co_await child();
    };

    Status final_status = Status::OK();
    auto task = MakeCoroTask(SchedulingGroup::kForeground, parent(),
                             [&](const Status& s) { final_status = s; });
    while (task->Poll() != PollResult::kDone) {
    }
    EXPECT_EQ(order, (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(final_status.code(), StatusCode::kNotFound);
    EXPECT_NE(final_status.message().find("bottom says no"), std::string::npos);
}

TEST(CoroNestedTest, AChildParkedOnAFlagParksTheWholeChain) {
    // The pipeline's shape: a step three frames down awaits a remote batch.
    // Until the flag flips, polls cost predicate checks and no resumes; when
    // it flips, the chain finishes without re-entering finished frames.
    bool batch_ready = false;
    std::vector<int> order;

    auto leaf = [&]() -> Coro {
        order.push_back(1);
        co_await WaitFor{&batch_ready};
        order.push_back(3);
        co_return Status::OK();
    };
    auto spine = [&]() -> Coro { co_return co_await leaf(); };

    auto task = MakeCoroTask(SchedulingGroup::kForeground, spine());
    EXPECT_EQ(task->Poll(), PollResult::kSuspended);  // ran to the wait
    EXPECT_EQ(task->Poll(), PollResult::kSuspended);  // parked: no resume
    EXPECT_EQ(task->Poll(), PollResult::kSuspended);
    order.push_back(2);
    batch_ready = true;
    EXPECT_EQ(task->Poll(), PollResult::kDone);
    EXPECT_EQ(order, (std::vector<int>{1, 2, 3}));
}

TEST(CoroNestedTest, DroppingATaskMidAwaitDestroysTheWholeChain) {
    // CoroTask's owning destructor, extended transitively: the awaiter in
    // each parent frame owns its child frame, so destroying the top frame
    // unwinds every level - a cancelled statement leaks no step.
    bool never_set = false;
    bool leaf_destroyed = false;
    struct MarkOnDestroy {
        bool* flag;
        ~MarkOnDestroy() { *flag = true; }
    };

    auto leaf = [&]() -> Coro {
        MarkOnDestroy mark{&leaf_destroyed};
        co_await WaitFor{&never_set};
        co_return Status::OK();
    };
    auto spine = [&]() -> Coro { co_return co_await leaf(); };

    {
        auto task = MakeCoroTask(SchedulingGroup::kForeground, spine());
        EXPECT_EQ(task->Poll(), PollResult::kSuspended);
        EXPECT_FALSE(leaf_destroyed);
    }
    EXPECT_TRUE(leaf_destroyed) << "the chain's frames must die with the task";
}

TEST(CoroNestedTest, TryResumeDeepestRefusesAnUnsatisfiedWait) {
    // The synchronous boundary drivers' contract (P4d-3): a caller that
    // cannot wait must not resume a coroutine parked on a wait, because
    // entering the body acts as though the reply had arrived. `false` and
    // no resume - never a fabricated wake-up.
    bool batch_ready = false;
    int leaf_entries = 0;

    auto leaf = [&]() -> Coro {
        ++leaf_entries;
        co_await WaitFor{&batch_ready};
        ++leaf_entries;
        co_return Status::OK();
    };
    auto spine = [&]() -> Coro { co_return co_await leaf(); };

    Coro coro = spine();
    EXPECT_TRUE(coro.TryResumeDeepest());  // spine runs to co_await leaf()
    EXPECT_TRUE(coro.TryResumeDeepest());  // leaf runs to its wait
    EXPECT_EQ(leaf_entries, 1);

    // Parked and unsatisfied: refused, repeatedly, with no body re-entry.
    EXPECT_FALSE(coro.TryResumeDeepest());
    EXPECT_FALSE(coro.TryResumeDeepest());
    EXPECT_EQ(leaf_entries, 1);
    EXPECT_FALSE(coro.done());

    // Satisfied: consumed exactly as CoroTask::Poll consumes one, and the
    // chain then drives to completion.
    batch_ready = true;
    while (!coro.done()) {
        EXPECT_TRUE(coro.TryResumeDeepest());
    }
    EXPECT_EQ(leaf_entries, 2);
    EXPECT_TRUE(coro.result().ok());
}

TEST(CoroNestedTest, TryResumeDeepestRefusesAnUnsatisfiedPredicateToo) {
    // The WaitUntil half of the same contract - it shares
    // ConsumeWaitIfSatisfied with Poll, and this is the test that keeps
    // the predicate form from drifting out of that sharing.
    bool durable = false;
    const std::function<bool()> pred = [&] { return durable; };
    int entries = 0;

    auto leaf = [&]() -> Coro {
        ++entries;
        co_await WaitUntil{&pred};
        ++entries;
        co_return Status::OK();
    };
    Coro coro = leaf();
    EXPECT_TRUE(coro.TryResumeDeepest());  // runs to the wait
    EXPECT_FALSE(coro.TryResumeDeepest());
    EXPECT_FALSE(coro.TryResumeDeepest());
    EXPECT_EQ(entries, 1);

    durable = true;
    while (!coro.done()) {
        EXPECT_TRUE(coro.TryResumeDeepest());
    }
    EXPECT_EQ(entries, 2);
    EXPECT_TRUE(coro.result().ok());
}

// ---- The frame cache (GD-S3, coro.hpp's CoroFrameCache) -------------------
//
// The cache is compiled in every build and called by a `Coro` frame only
// under KDS_CORO_FRAME_CACHE, so these cells run it directly; the last one
// reads which of the two this build is.

class CoroFrameCacheTest : public ::testing::Test {
protected:
    void SetUp() override { CoroFrameCache::ReleaseIdleOnThisThread(); }
    void TearDown() override { CoroFrameCache::ReleaseIdleOnThisThread(); }
};

TEST_F(CoroFrameCacheTest, ABlockFreedOnItsThreadIsTheNextOneOfItsClass) {
    const CoroFrameCacheStats before = CoroFrameCache::StatsOfThisThread();
    void* first = CoroFrameCache::Allocate(376);
    std::memset(first, 0xAB, 376);
    CoroFrameCache::Free(first, 376);
    CoroFrameCacheStats mid = CoroFrameCache::StatsOfThisThread();
    EXPECT_EQ(mid.cached_blocks, 1u);
    EXPECT_EQ(mid.cached_bytes, 384u + CoroFrameCache::kHeaderBytes);

    // 380 bytes is 376's class (257 to 384); 385 is the next one.
    void* second = CoroFrameCache::Allocate(380);
    EXPECT_EQ(second, first);
    void* other = CoroFrameCache::Allocate(385);
    EXPECT_NE(other, first);
    const CoroFrameCacheStats after = CoroFrameCache::StatsOfThisThread();
    EXPECT_EQ(after.recycled - before.recycled, 1u);
    EXPECT_EQ(after.global_allocs - before.global_allocs, 2u);
    EXPECT_EQ(after.cached_blocks, 0u);
    EXPECT_EQ(after.cached_bytes, 0u);
    EXPECT_EQ(after.foreign_frees, before.foreign_frees);
    CoroFrameCache::Free(second, 380);
    CoroFrameCache::Free(other, 385);
}

TEST_F(CoroFrameCacheTest, ASteadyRunOfFramesReachesTheGlobalAllocatorOnceAClass) {
    // A statement's four frames, made nested and freed in reverse, 1,000
    // times: the first round makes each block and no later round makes one.
    const std::size_t sizes[] = {1552, 1304, 416, 376};
    const CoroFrameCacheStats before = CoroFrameCache::StatsOfThisThread();
    for (int round = 0; round < 1000; ++round) {
        void* frames[4];
        for (int i = 0; i < 4; ++i) frames[i] = CoroFrameCache::Allocate(sizes[i]);
        for (int i = 3; i >= 0; --i) CoroFrameCache::Free(frames[i], sizes[i]);
    }
    const CoroFrameCacheStats after = CoroFrameCache::StatsOfThisThread();
    EXPECT_EQ(after.global_allocs - before.global_allocs, 4u);
    EXPECT_EQ(after.recycled - before.recycled, 3996u);
    EXPECT_EQ(after.cached_blocks, 4u);
}

TEST_F(CoroFrameCacheTest, ABlockFreedOnAnotherThreadIsCountedAndNotKept) {
    void* frame = CoroFrameCache::Allocate(1552);
    CoroFrameCacheStats theirs;
    std::thread other([&] {
        const CoroFrameCacheStats before = CoroFrameCache::StatsOfThisThread();
        CoroFrameCache::Free(frame, 1552);
        theirs = CoroFrameCache::StatsOfThisThread();
        EXPECT_EQ(theirs.foreign_frees - before.foreign_frees, 1u);
    });
    other.join();
    EXPECT_EQ(theirs.cached_blocks, 0u) << "a foreign block was put on a list";
}

TEST_F(CoroFrameCacheTest, IdleMemoryNeverExceedsItsStatedBound) {
    // Every class filled eight blocks past its cap, then all freed.
    std::vector<std::pair<void*, std::size_t>> blocks;
    for (std::size_t cls = 0; cls < CoroFrameCache::kClassCount; ++cls) {
        const std::size_t bytes = (cls + 1) * CoroFrameCache::kClassStepBytes;
        for (std::size_t i = 0; i < CoroFrameCache::kMaxBlocksPerClass + 8; ++i) {
            blocks.emplace_back(CoroFrameCache::Allocate(bytes), bytes);
        }
    }
    for (const auto& [frame, bytes] : blocks) {
        CoroFrameCache::Free(frame, bytes);
        EXPECT_LE(CoroFrameCache::StatsOfThisThread().cached_bytes, CoroFrameCache::kMaxIdleBytes);
    }
    const CoroFrameCacheStats full = CoroFrameCache::StatsOfThisThread();
    EXPECT_EQ(full.cached_bytes, CoroFrameCache::kMaxIdleBytes);
    EXPECT_EQ(full.cached_blocks, CoroFrameCache::kClassCount * CoroFrameCache::kMaxBlocksPerClass);

    CoroFrameCache::ReleaseIdleOnThisThread();
    EXPECT_EQ(CoroFrameCache::StatsOfThisThread().cached_bytes, 0u);
}

TEST_F(CoroFrameCacheTest, AFrameAboveTheLargestClassIsAPlainAllocation) {
    const CoroFrameCacheStats before = CoroFrameCache::StatsOfThisThread();
    void* big = CoroFrameCache::Allocate(CoroFrameCache::kMaxFrameBytes + 1);
    std::memset(big, 0, CoroFrameCache::kMaxFrameBytes + 1);
    CoroFrameCache::Free(big, CoroFrameCache::kMaxFrameBytes + 1);
    const CoroFrameCacheStats after = CoroFrameCache::StatsOfThisThread();
    EXPECT_EQ(after.global_allocs - before.global_allocs, 1u);
    EXPECT_EQ(after.cached_blocks, 0u);
    EXPECT_EQ(after.recycled, before.recycled);
}

TEST_F(CoroFrameCacheTest, AThreadThatEndsReleasesWhatItKept) {
    // Nothing to read from outside but the counters the thread saw before
    // it ended: the release itself is read by the sanitizer builds' leak
    // checker, which this cell exists to give a kept block to.
    std::thread worker([] {
        void* frame = CoroFrameCache::Allocate(416);
        CoroFrameCache::Free(frame, 416);
        EXPECT_EQ(CoroFrameCache::StatsOfThisThread().cached_blocks, 1u);
    });
    worker.join();
}

Coro FrameCacheProbe(int* ran) {
    ++*ran;
    co_return Status::OK();
}

TEST_F(CoroFrameCacheTest, ACoroFrameIsRecycledOnlyInABuildWithTheCache) {
    // The first frame makes the block (made as the others are: a frame
    // whose owner the compiler can see whole may be elided and make none).
    int ran = 0;
    const auto run_one = [&ran] {
        auto task = MakeCoroTask(SchedulingGroup::kForeground, FrameCacheProbe(&ran));
        EXPECT_EQ(task->Poll(), PollResult::kDone);
    };
    run_one();
    const CoroFrameCacheStats before = CoroFrameCache::StatsOfThisThread();
    for (int i = 0; i < 100; ++i) run_one();
    const CoroFrameCacheStats after = CoroFrameCache::StatsOfThisThread();
    EXPECT_EQ(ran, 101);
    EXPECT_EQ(after.global_allocs, before.global_allocs);
    EXPECT_EQ(after.foreign_frees, before.foreign_frees);
    if (CoroFramesAreCached()) {
        EXPECT_EQ(after.recycled - before.recycled, 100u);
        EXPECT_EQ(after.cached_blocks, 1u);
    } else {
        // GD-R5: a Debug or sanitizer build's frame is a global allocation
        // of its own, which the sanitizer tracks; the cache sees none.
        EXPECT_EQ(after.recycled, before.recycled);
        EXPECT_EQ(after.cached_blocks, 0u);
    }
}

}  // namespace
}  // namespace kds::sched
