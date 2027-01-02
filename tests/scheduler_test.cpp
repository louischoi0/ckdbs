#include "kds/sched/scheduler.hpp"
#include "kds/sched/unit_stamps.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/sched/waker.hpp"
#include "kds/sched/waker_table.hpp"

#include "coro_wait_for.hpp"

// Phase-2 timers, driven off a ManualClock so "an interval elapsed" is a
// statement about the injected clock and never about wall time (rules.md
// section 4). The reactor's whole periodic-work story - the checkpoint
// cadence of wal.md section 11 above all - rests on these.

namespace kds::sched {
namespace {

// Records the timeout the reactor asked to wait for - the observable side
// of the idle policy, which is otherwise invisible from outside.
class RecordingIoBackend final : public IoBackend {
public:
    Status Register(IoHandle, IoInterest) override { return Status::OK(); }
    Status Modify(IoHandle, IoInterest) override { return Status::OK(); }
    Status Unregister(IoHandle) override { return Status::OK(); }
    Status PollReady(int timeout_ms, std::vector<IoEvent>&) override {
        timeouts.push_back(timeout_ms);
        return Status::OK();
    }

    std::vector<int> timeouts;
};

class SchedulerTimerTest : public ::testing::Test {
protected:
    ManualClock clock_;
    NullIoBackend io_;
    Scheduler scheduler_{clock_, io_};
};

// A statement that outlives the window it began in is its session's in every
// window it runs through: `active_now` is counted at a dispatch, and a long
// statement has none (`core_load.hpp`). The fraction that reads a lone long
// session's core as having no owner kept every other session on it.
TEST_F(SchedulerTimerTest, AWindowCountsTheStatementsStillRunningFromTheLast) {
    WakerTable wakers(2);
    Scheduler scheduler(clock_, io_);  // ends before its wake table
    ASSERT_TRUE(scheduler.AttachWakerTable(&wakers, /*core_id=*/1).ok());
    CoreLoad::Slot& load = CoreLoad::Of(1);
    load.running.store(1);
    load.active_now.store(1);  // as the dispatch counted it
    MonoTimeNs now = 0;
    // An iteration as long as a window: its timer moves the clock.
    const auto window = [&] {
        scheduler.SubmitAt(now, [&] { clock_.SetNow(now += CoreLoad::kWindowNs); });
        scheduler.RunOnce();
        ASSERT_EQ(load.window_end_ns.load(), now);
    };
    window();
    EXPECT_EQ(load.active_sessions.load(), 1u);
    window();  // no dispatch in this one
    EXPECT_EQ(load.active_sessions.load(), 1u);
    load.running.store(0);
    window();
    window();
    EXPECT_EQ(load.active_sessions.load(), 0u);
    CoreLoad::Reset(1);
}

TEST_F(SchedulerTimerTest, AOneShotFiresOnceItsDeadlinePasses) {
    int fired = 0;
    scheduler_.SubmitAt(100, [&] { ++fired; });

    scheduler_.RunOnce();
    EXPECT_EQ(fired, 0) << "fired before its deadline";

    clock_.SetNow(99);
    scheduler_.RunOnce();
    EXPECT_EQ(fired, 0);

    clock_.SetNow(100);  // deadline is inclusive
    scheduler_.RunOnce();
    EXPECT_EQ(fired, 1);

    // And never again - a one-shot is disarmed by firing.
    clock_.SetNow(1000);
    scheduler_.RunOnce();
    EXPECT_EQ(fired, 1);
    EXPECT_EQ(scheduler_.armed_timers(), 0u);
}

TEST_F(SchedulerTimerTest, ADeadlineAlreadyPastFiresNextIterationNotRetroactively) {
    clock_.SetNow(500);
    int fired = 0;
    scheduler_.SubmitAt(100, [&] { ++fired; });

    scheduler_.RunOnce();
    EXPECT_EQ(fired, 1) << "a past deadline should fire once, not once per missed instant";
}

TEST_F(SchedulerTimerTest, APhaseKeepsTwoTimersOfOnePeriodInDifferentTurns) {
    // AUDIT_001 25-2. Turns 10 apart: the second timer trails by its phase,
    // after a stall of several periods as before it.
    int turn = 0;
    std::vector<int> first, second;
    scheduler_.SubmitEvery(100, [&] { first.push_back(turn); });
    scheduler_.SubmitEvery(100, [&] { second.push_back(turn); }, /*phase_ns=*/20);
    for (; turn < 50; ++turn) {
        scheduler_.RunOnce();
        clock_.Advance(10);
    }
    EXPECT_EQ(first, (std::vector<int>{10, 20, 30, 40}));
    EXPECT_EQ(second, (std::vector<int>{12, 22, 32, 42}));
    clock_.Advance(500);
    scheduler_.RunOnce();  // both due: the one turn a stall makes them share
    first.clear();
    second.clear();
    for (turn = 0; turn < 20; ++turn) {
        clock_.Advance(10);
        scheduler_.RunOnce();
    }
    ASSERT_EQ(first.size(), 2u);
    ASSERT_EQ(second.size(), 2u);
    EXPECT_EQ((second[0] - first[0] + 10) % 10, 2);
}

TEST_F(SchedulerTimerTest, APeriodicTimerFiresOncePerElapsedPeriod) {
    int fired = 0;
    scheduler_.SubmitEvery(100, [&] { ++fired; });

    scheduler_.RunOnce();
    EXPECT_EQ(fired, 0) << "first firing is one period out, not immediate";

    for (int tick = 1; tick <= 5; ++tick) {
        clock_.SetNow(static_cast<MonoTimeNs>(tick) * 100);
        scheduler_.RunOnce();
        EXPECT_EQ(fired, tick);
    }
    EXPECT_EQ(scheduler_.armed_timers(), 1u) << "a periodic timer stays armed";
}

TEST_F(SchedulerTimerTest, APeriodicTimerDoesNotDriftFromASlowCallback) {
    std::vector<MonoTimeNs> deadlines;
    // The callback "takes" 60ns of clock each time it runs.
    scheduler_.SubmitEvery(100, [&] {
        deadlines.push_back(clock_.Now());
        clock_.Advance(60);
    });

    clock_.SetNow(100);
    scheduler_.RunOnce();
    clock_.SetNow(200);
    scheduler_.RunOnce();
    clock_.SetNow(300);
    scheduler_.RunOnce();

    // Re-armed from the deadline, not from completion: firings land on
    // 100/200/300, not 100/260/420.
    ASSERT_EQ(deadlines.size(), 3u);
    EXPECT_EQ(deadlines[0], 100u);
    EXPECT_EQ(deadlines[1], 200u);
    EXPECT_EQ(deadlines[2], 300u);
}

TEST_F(SchedulerTimerTest, MissedPeriodsCoalesceIntoASingleFiring) {
    int fired = 0;
    scheduler_.SubmitEvery(100, [&] { ++fired; });

    // Jump four periods in one go, as a stalled reactor would. The timer
    // fires once, not four times - a burst of back-to-back checkpoints on
    // recovery is the opposite of what a cadence is for.
    clock_.SetNow(400);
    scheduler_.RunOnce();
    EXPECT_EQ(fired, 1);

    scheduler_.RunOnce();
    EXPECT_EQ(fired, 1) << "the skipped periods must not be replayed";

    // And the schedule resumes on the original phase, not offset by the
    // stall: the next deadline is 500, not 400 + 100.
    clock_.SetNow(500);
    scheduler_.RunOnce();
    EXPECT_EQ(fired, 2);
}

TEST_F(SchedulerTimerTest, CancelDisarmsBeforeFiring) {
    int fired = 0;
    TimerId id = scheduler_.SubmitAt(100, [&] { ++fired; });
    scheduler_.CancelTimer(id);

    clock_.SetNow(1000);
    scheduler_.RunOnce();
    EXPECT_EQ(fired, 0);
    EXPECT_EQ(scheduler_.armed_timers(), 0u);
}

TEST_F(SchedulerTimerTest, CancelStopsAPeriodicTimerFromInsideItsOwnCallback) {
    int fired = 0;
    TimerId id = kInvalidTimerId;
    id = scheduler_.SubmitEvery(100, [&] {
        ++fired;
        if (fired == 2) scheduler_.CancelTimer(id);
    });

    for (int tick = 1; tick <= 5; ++tick) {
        clock_.SetNow(static_cast<MonoTimeNs>(tick) * 100);
        scheduler_.RunOnce();
    }
    EXPECT_EQ(fired, 2);
    EXPECT_EQ(scheduler_.armed_timers(), 0u);
}

TEST_F(SchedulerTimerTest, CancellingAnAlreadyFiredOrUnknownIdIsHarmless) {
    int fired = 0;
    TimerId id = scheduler_.SubmitAt(100, [&] { ++fired; });
    clock_.SetNow(100);
    scheduler_.RunOnce();
    ASSERT_EQ(fired, 1);

    scheduler_.CancelTimer(id);            // already fired
    scheduler_.CancelTimer(kInvalidTimerId);
    scheduler_.CancelTimer(999999);        // never issued

    int other = 0;
    scheduler_.SubmitAt(200, [&] { ++other; });
    clock_.SetNow(200);
    scheduler_.RunOnce();
    EXPECT_EQ(other, 1) << "a stale cancel must not disarm somebody else's timer";
}

TEST_F(SchedulerTimerTest, TimersFireInDeadlineOrderNotSubmissionOrder) {
    std::vector<int> order;
    scheduler_.SubmitAt(300, [&] { order.push_back(3); });
    scheduler_.SubmitAt(100, [&] { order.push_back(1); });
    scheduler_.SubmitAt(200, [&] { order.push_back(2); });

    clock_.SetNow(1000);
    scheduler_.RunOnce();
    EXPECT_EQ(order, (std::vector<int>{1, 2, 3}));
}

TEST_F(SchedulerTimerTest, ATimerCallbackCanArmAnotherTimer) {
    int inner = 0;
    scheduler_.SubmitAt(100, [&] { scheduler_.SubmitAt(200, [&] { ++inner; }); });

    clock_.SetNow(100);
    scheduler_.RunOnce();
    EXPECT_EQ(inner, 0);

    clock_.SetNow(200);
    scheduler_.RunOnce();
    EXPECT_EQ(inner, 1);
}

TEST_F(SchedulerTimerTest, ATimerCallbackCanSubmitATaskThatRunsTheSameIteration) {
    int ran = 0;
    scheduler_.SubmitAt(100, [&] {
        scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
            ++ran;
            return PollResult::kDone;
        }));
    });

    clock_.SetNow(100);
    // Phase 2 runs before phase 4, so work a timer submits is picked up in
    // the same iteration rather than waiting for the next one.
    scheduler_.RunOnce();
    EXPECT_EQ(ran, 1);
}

TEST_F(SchedulerTimerTest, AParkedTaskIsPolledAtMostOncePerIteration) {
    // The lease-refill trace (docs/inflight/in-progress/workplan-peer-writer.md PW7): a parked
    // coroutine answers kSuspended in nanoseconds, and the loop budget used
    // to re-poll it until the budget ran out - 64 polls an iteration, every
    // one charged to its group's share.
    int polls = 0;
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
        ++polls;
        return PollResult::kSuspended;
    }));
    scheduler_.RunOnce();
    EXPECT_EQ(polls, 1);
    scheduler_.RunOnce();
    EXPECT_EQ(polls, 2);
}

TEST_F(SchedulerTimerTest, AGroupInDebtStillGetsOnePollPerIteration) {
    // The same trace's other half. A system task that consumed 10 ms leaves
    // its group (share 50) owing the foreground (share 1000) two hundred
    // milliseconds of polls, and a cheap foreground task that never
    // finishes would, under the share law alone, keep the *next* system
    // task from its first poll until that debt was paid - hundreds of
    // iterations on a peer whose statements spend their time in the
    // drain's fdatasync, outside every group's account. One poll per ready
    // group per iteration is the floor.
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
        clock_.Advance(10'000'000);  // 10 ms of system-group runtime
        return PollResult::kDone;
    }));
    scheduler_.RunOnce();

    int fg_polls = 0;
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground, [&] {
        ++fg_polls;
        clock_.Advance(1'000);
        return PollResult::kSuspended;
    }));
    int sys_polls = 0;
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
        ++sys_polls;
        return PollResult::kDone;
    }));
    scheduler_.RunOnce();
    EXPECT_EQ(sys_polls, 1) << "the new system task must be polled in the iteration it was "
                               "ready for, whatever its group's ratio says";
    EXPECT_EQ(fg_polls, 1) << "and the suspended foreground task is polled once, not 64 times";
}

// ---- Group accounting read from outside (sched.md §4, T4) --------------
//
// §4's last bullet - "reactor time spent outside task polls (the drain, the
// idle block) is charged to no group" - was unmeasurable from outside the
// process until these accessors existed: `bench/v2.1.0` §11-5 records that
// the counter was private and `SHOW META` never printed it.

TEST_F(SchedulerTimerTest, PolledTimeAndPollCountsAreChargedToTheTasksGroup) {
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
        clock_.Advance(5'000);
        return PollResult::kDone;
    }));
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground, [&] {
        clock_.Advance(2'000);
        return PollResult::kDone;
    }));
    scheduler_.RunOnce();

    EXPECT_EQ(scheduler_.polls_total(SchedulingGroup::kSystem), 1u);
    EXPECT_EQ(scheduler_.polls_total(SchedulingGroup::kForeground), 1u);
    EXPECT_EQ(scheduler_.polls_total(SchedulingGroup::kMaintenance), 0u);
    EXPECT_EQ(scheduler_.polled_ns_total(SchedulingGroup::kSystem), 5'000u);
    EXPECT_EQ(scheduler_.polled_ns_total(SchedulingGroup::kForeground), 2'000u);
    EXPECT_EQ(scheduler_.polled_ns_total(SchedulingGroup::kMaintenance), 0u);
}

TEST_F(SchedulerTimerTest, TheCumulativeCounterSurvivesTheDecayTheShareLawApplies) {
    // The whole reason there are two counters. `consumed_ns_` is halved once
    // it passes `decay_threshold_ns` so history does not dominate the pick;
    // an accounting total that halved itself would understate every group it
    // described, and by an amount that depends on when it was read.
    SchedulerConfig config;
    config.decay_threshold_ns = 1'000;
    Scheduler sched(clock_, io_, config);
    sched.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
        clock_.Advance(4'000);   // past the threshold, so the decay fires
        return PollResult::kDone;
    }));
    sched.RunOnce();

    EXPECT_EQ(sched.polled_ns_total(SchedulingGroup::kSystem), 4'000u)
        << "the accounting total is cumulative and never decays";
    EXPECT_EQ(sched.consumed_ns(SchedulingGroup::kSystem), 2'000u)
        << "the share law's own counter is halved past the threshold";
}

TEST_F(SchedulerTimerTest, WallTimeIsZeroBeforeTheFirstIterationAndSpansItAfter) {
    // A clock that legally reads 0 at its first tick is why the start is
    // flagged rather than sentinelled on a zero timestamp.
    EXPECT_EQ(scheduler_.run_wall_ns(), 0u);
    clock_.SetNow(0);
    scheduler_.RunOnce();
    EXPECT_EQ(scheduler_.run_wall_ns(), 0u) << "started at t=0, no time has passed yet";
    clock_.SetNow(7'000);
    EXPECT_EQ(scheduler_.run_wall_ns(), 7'000u);
    scheduler_.RunOnce();
    clock_.SetNow(9'000);
    EXPECT_EQ(scheduler_.run_wall_ns(), 9'000u) << "the origin is the FIRST iteration";
}

TEST_F(SchedulerTimerTest, TimeOutsideTaskPollsIsWhatTheAccountingGapMeasures) {
    // The measurement §4 owes, in miniature: a reactor iteration that
    // advances the clock outside any poll - which is what the WAL drain's
    // fdatasync does on a real core - leaves wall time above the sum of the
    // groups' polled time, and the difference is charged to nobody.
    clock_.SetNow(0);
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground, [&] {
        clock_.Advance(1'000);
        return PollResult::kDone;
    }));
    scheduler_.RunOnce();
    clock_.Advance(9'000);   // stands in for the drain: outside every poll

    std::uint64_t polled = 0;
    for (SchedulingGroup g : {SchedulingGroup::kForeground, SchedulingGroup::kMaintenance,
                              SchedulingGroup::kSystem}) {
        polled += scheduler_.polled_ns_total(g);
    }
    EXPECT_EQ(polled, 1'000u);
    EXPECT_EQ(scheduler_.run_wall_ns(), 10'000u);
    EXPECT_EQ(scheduler_.run_wall_ns() - polled, 9'000u)
        << "the gap is exactly the time no group was charged for";
}

TEST_F(SchedulerTimerTest, RunStopsWhenATimerCallbackCallsStop) {
    int fired = 0;
    scheduler_.SubmitEvery(100, [&] {
        ++fired;
        if (fired == 3) scheduler_.Stop();
    });

    // Under a ManualClock nothing moves time on its own, so a resident
    // task drives it - standing in for the wall clock a real reactor runs
    // against. It also keeps a ready task in the queue, which is what
    // holds the idle timeout at 0 so Run() keeps iterating.
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground, [&] {
        clock_.Advance(40);
        return PollResult::kSuspended;
    }));

    scheduler_.Run();  // must terminate
    EXPECT_EQ(fired, 3);
}

TEST_F(SchedulerTimerTest, AnIdleReactorWithNoTimersDoesNotSpinOnAZeroTimeout) {
    // Nothing armed and nothing ready: the poll should be allowed to block
    // up to the configured cap rather than returning immediately forever,
    // which is what made the old Phase-1 loop burn a core while idle.
    SchedulerConfig config;
    config.max_idle_block_ms = 7;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    scheduler.RunOnce();
    ASSERT_EQ(io.timeouts.size(), 1u);
    EXPECT_EQ(io.timeouts[0], 7);
}

TEST_F(SchedulerTimerTest, APendingTimerShortensTheIdleBlockToItsDeadline) {
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    scheduler.SubmitAt(3'000'000, [] {});  // 3 ms out
    scheduler.RunOnce();
    ASSERT_EQ(io.timeouts.size(), 1u);
    EXPECT_EQ(io.timeouts[0], 3) << "the reactor must wake for its own timer, not sleep past it";
}

TEST_F(SchedulerTimerTest, AReadyTaskDropsTheIdleBlockToZero) {
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    scheduler.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground,
                                                     [] { return PollResult::kDone; }));
    scheduler.RunOnce();
    ASSERT_EQ(io.timeouts.size(), 1u);
    EXPECT_EQ(io.timeouts[0], 0) << "runnable work must never wait on the io backend";
}

// ---- The wake path (sched/waker.hpp) ------------------------------------
//
// A reactor with nothing to run blocks in its I/O backend, and until this
// existed a ring message could not interrupt that block: sockets and timers
// are things the kernel knows about, a store to shared memory is not. The
// cost was measured rather than guessed - SS-B put a flat 1,064 µs on every
// shipped statement, tracking the idle block over a fivefold range
// (`bench/v2.2.0/results-shipping-ssb-v2.2.0-11-g982e133.md` §4a).
//
// These tests use the **real** epoll backend, because the thing under test
// is an fd and a block; a NullIoBackend never blocks and would pass them
// without the feature existing.

class SchedulerWakeTest : public ::testing::Test {
protected:
    SystemClock clock_;
};

TEST_F(SchedulerWakeTest, AWakerIsReadableOnceWrittenAndNotBefore) {
    auto waker = Waker::Create();
    ASSERT_TRUE(waker.ok()) << waker.status().message();
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok()) << backend.status().message();
    ASSERT_TRUE(backend.value().Register(waker.value().handle(), IoInterest::kReadable).ok());

    std::vector<IoEvent> events;
    ASSERT_TRUE(backend.value().PollReady(0, events).ok());
    EXPECT_TRUE(events.empty()) << "an unwritten waker must not report readable";

    waker.value().Wake();
    ASSERT_TRUE(backend.value().PollReady(0, events).ok());
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].handle, waker.value().handle());
    EXPECT_EQ(waker.value().wakes(), 1u);
    EXPECT_EQ(waker.value().wake_failures(), 0u);

    // Drained, it goes quiet again - and N wakes before a drain are one
    // wake, which is the correct reading: the shared state is the queue and this
    // only says "look at it".
    waker.value().Wake();
    waker.value().Wake();
    waker.value().Drain();
    events.clear();
    ASSERT_TRUE(backend.value().PollReady(0, events).ok());
    EXPECT_TRUE(events.empty());
}

TEST_F(SchedulerWakeTest, ASingleCoreReactorArmsNoWakeAtAll) {
    // G2: no registry, no fd, no flag stores, no syscalls. The
    // fast path is what it was.
    NullIoBackend io;
    Scheduler scheduler(clock_, io);
    EXPECT_FALSE(scheduler.wake_armed());
    scheduler.RunOnce();
    EXPECT_EQ(scheduler.idle_blocks(), 0u);
}

// Four cells stood here until AT-S10d retired the ring transport, each
// driving the wake with a ring send: `AMessageAlreadyQueuedIsNotSleptThrough`
// pinned the pre-block re-check, which went with the queue it asked;
// `AMessageToABlockedReactorArrivesWithoutWaitingOutTheBlock` is carried by
// `WakerTableTest.AKickEndsAPeersIdleBlockWithNoTransportAttached` and, for
// D7's pair, by the parked-coroutine cell below; `AnAwakeTargetIsNeverWoken`
// by `WakerTableTest.AKickToABusyReactorWritesNothing`; and
// `ARefusedSendWakesNobody` had no refusal left to pin. The inbox suite
// (`SchedulerInboxTest`, seven cells) retired with phase 3.

TEST_F(SchedulerWakeTest, TheBlockAndTheWakesAroundItAreCounted) {
    // D7 of `instructions/v2.3.0-reactor-wake.md`: the idle block used to
    // be invisible from outside the process, so `sched_wall_us - sum(
    // polled_us)` was sleep and work in one lump. These counters are what
    // separate them, and each is asserted against a fact the test arranges
    // rather than against itself. Its second half sent a ring message and
    // read `spurious_wakes` until AT-S10d retired both.
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok());

    SchedulerConfig config;
    config.max_idle_block_ms = 50;
    WakerTable wakers(2);
    Scheduler scheduler(clock_, backend.value(), config);
    ASSERT_TRUE(scheduler.AttachWakerTable(&wakers, /*core_id=*/1).ok());

    EXPECT_EQ(scheduler.idle_block_ns(), 0u);
    EXPECT_EQ(scheduler.wakes_received(), 0u);
    EXPECT_EQ(scheduler.wakes_sent(), 0u);

    // One iteration with nothing to do: it blocks for the configured 50 ms
    // and the counter must show it. The bound is loose on purpose - this
    // asserts the block is *measured*, not how long a kernel sleeps.
    scheduler.RunOnce();
    EXPECT_GE(scheduler.idle_blocks(), 1u);
    EXPECT_GE(scheduler.idle_block_ns(), 10'000'000u)
        << "a 50 ms block was not accounted for";

    // Now the wake side. The reactor is not running, so it is not asleep -
    // which is the claim: the block above lowered its flag on the way out
    // (`WakerTableTest.AKickToABusyReactorWritesNothing` pins the skip
    // itself). A kick must write nothing, and neither end's counter moves.
    wakers.Kick(1);
    EXPECT_EQ(scheduler.wakes_sent(), 0u) << "an awake target was woken";
    EXPECT_EQ(scheduler.wakes_received(), 0u);
}

// ---- Parked is not ready (sched.md §7) ---------------------------------
//
// A task that suspends goes back on its queue, so "the queue is non-empty"
// was never the same question as "there is work to do". Reading one for the
// other is what made a reactor holding one parked coroutine spin at ~90% of
// a core, asking a predicate three million times a second
// (`bench/v2.2.0/results-shipping-ssb-v2.2.0-11-g982e133.md` §7).
//
// The rule these pin: the reactor may block only after a full iteration in
// which **nothing advanced** - no event, no timer, no task that
// ran a line or finished, no task newly queued, and no work from the
// post-task hook. The last clause has its own test, because getting it
// wrong would put the WAL drain interval on every commit, which is a worse
// engine than the spin.

class SchedulerParkTest : public ::testing::Test {
protected:
    ManualClock clock_;
};

TEST_F(SchedulerParkTest, AReactorWhoseOnlyTaskIsParkedBlocks) {
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    bool never = false;
    auto waiter = [&never]() -> Coro {
        co_await WaitFor{&never};
        co_return Status::OK();
    };
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, waiter()));

    // The block arrives one iteration after the last advancing one, and
    // that lag is the rule working rather than a rough edge: the reactor
    // sleeps on evidence it has collected, never on a prediction.
    //
    // 1: the task has never been polled - not parked, merely unexamined.
    //    The poll starts the coroutine, which runs to its `co_await`.
    // 2: still awake, because iteration 1 ran code.
    // 3: iteration 2's poll executed nothing, so now it may sleep.
    for (int i = 0; i < 3; ++i) scheduler.RunOnce();

    ASSERT_EQ(io.timeouts.size(), 3u);
    EXPECT_EQ(io.timeouts[0], 0) << "a task nobody has polled yet is not a parked one";
    EXPECT_EQ(io.timeouts[1], 0) << "the iteration that started the coroutine was progress";
    EXPECT_EQ(io.timeouts[2], 1000) << "the reactor spun on a parked coroutine";
    EXPECT_GE(scheduler.parked_idle_blocks(), 1u);

    // And it stays asleep: nothing about the next iteration is different.
    scheduler.RunOnce();
    ASSERT_EQ(io.timeouts.size(), 4u);
    EXPECT_EQ(io.timeouts[3], 1000);
}

TEST_F(SchedulerParkTest, ATaskThatRunsKeepsTheReactorAwake) {
    // The other direction, and the one a wrong rule breaks silently: a
    // coroutine that resumes, does work and parks again has advanced, and
    // sleeping on it would stall a chain mid-flight.
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    int steps = 0;
    auto stepper = [&steps]() -> Coro {
        for (int i = 0; i < 3; ++i) {
            ++steps;
            co_await Yield{};
        }
        co_return Status::OK();
    };
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, stepper()));

    for (int i = 0; i < 4; ++i) scheduler.RunOnce();
    EXPECT_EQ(steps, 3);
    for (std::size_t i = 0; i < io.timeouts.size() && i < 4; ++i) {
        EXPECT_EQ(io.timeouts[i], 0) << "iteration " << i << " slept while a task was advancing";
    }
}

TEST_F(SchedulerParkTest, APollThatFinishesATaskCountsAsProgress) {
    // A parked coroutine alongside a task that completes. The completion is
    // progress, so the iteration after it must not sleep even though the
    // only thing left in the queue is a park - something finished, and what
    // it did may be what the parked task is waiting for.
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    bool never = false;
    auto waiter = [&never]() -> Coro {
        co_await WaitFor{&never};
        co_return Status::OK();
    };
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, waiter()));
    scheduler.RunOnce();  // 1: coroutine starts and parks
    scheduler.RunOnce();  // 2: parked, nothing else - the last awake one

    scheduler.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground,
                                                     [] { return PollResult::kDone; }));
    scheduler.RunOnce();  // 3: the new task completes; the park is still there
    scheduler.RunOnce();  // 4: must not have slept on the way in

    ASSERT_EQ(io.timeouts.size(), 4u);
    EXPECT_EQ(io.timeouts[3], 0)
        << "the iteration that finished a task was not counted as progress";
}

TEST_F(SchedulerParkTest, ANonCoroutineTaskIsNeverTreatedAsParked) {
    // `Task::advanced_in_last_poll` defaults to true, and the default is
    // the safety margin: a task type that does not track parking keeps the
    // reactor awake rather than being slept through.
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    scheduler.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kForeground,
                                                     [] { return PollResult::kSuspended; }));
    for (int i = 0; i < 3; ++i) scheduler.RunOnce();
    for (int timeout : io.timeouts) {
        EXPECT_EQ(timeout, 0) << "a task that does not report parking was slept through";
    }
    EXPECT_EQ(scheduler.parked_idle_blocks(), 0u);
}

TEST_F(SchedulerParkTest, TheHooksWorkIsProgressSoACommitDoesNotWaitOutABlock) {
    // **D5's hazard, and the reason the hook returns a bool.** This is the
    // group commit's shape: a statement stages, parks on a durability
    // watermark, and the *only* thing that moves that watermark is the
    // post-task hook running after phase 4. If a hook that synced were
    // counted as "nothing happened", the next iteration would block before
    // re-polling the waiter, and every commit would gain the drain
    // interval - here, a full second.
    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    RecordingIoBackend io;
    Scheduler scheduler(clock_, io, config);

    bool durable = false;
    bool finished = false;
    const std::function<bool()> is_durable = [&durable] { return durable; };
    auto committer = [&is_durable]() -> Coro {
        co_await WaitUntil{&is_durable};
        co_return Status::OK();
    };
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, committer(),
                                  [&finished](const Status&) { finished = true; }));

    // The hook syncs on the iteration after the statement has staged, and
    // says so. One tick, then nothing more to do.
    int hook_calls = 0;
    scheduler.SetPostTaskHook([&] {
        ++hook_calls;
        if (hook_calls == 2 && !durable) {
            durable = true;
            return true;  // this tick did the work the waiter is parked on
        }
        return false;
    });

    scheduler.RunOnce();  // 1: task polled, parks
    scheduler.RunOnce();  // 2: still parked; hook makes it durable and says so
    ASSERT_FALSE(finished) << "the waiter is only re-polled on the next iteration";
    scheduler.RunOnce();  // 3: must not have blocked on the way in
    EXPECT_TRUE(finished) << "the commit waited out an idle block the hook should have prevented";

    ASSERT_GE(io.timeouts.size(), 3u);
    EXPECT_EQ(io.timeouts[2], 0)
        << "the reactor blocked between the hook's work and the waiter's next poll";
}

// ---- The two halves together (the v2.3.0 order's RW4) -------------------

TEST_F(SchedulerWakeTest, AParkedCoroutineWithOnlyAKickIsResumedPromptly) {
    // **The shape the two halves exist for, and the one that hangs if
    // either is wrong.** A coroutine parked on state only another thread
    // changes; a reactor that - since RW3 - is allowed to sleep on exactly
    // that; and a block long enough that waiting it out would be
    // unmistakable. Before "parked is not ready" this reactor would have
    // spun instead of sleeping and noticed the change by luck; without the
    // kick it would sleep through it.
    //
    // It was a peer's ring message setting a flag until AT-S10d retired the
    // transport (`AParkedCoroutineWithOnlyARingWakeIsResumedPromptly`). The
    // shape is AR0-6-R1's own now - write the shared state, then kick -
    // which is what the lock table's decide and the connection handoff do.
    // It also carries D7's pair from both ends, which the retired
    // `AMessageToABlockedReactorArrivesWithoutWaitingOutTheBlock` did.
    //
    // **The kick repeats until the resume**, because nothing closes the
    // window between the park counter moving and the flag being raised
    // (`WakerTable::Kick`): a single kick landing in it is skipped and costs
    // the block, which is the stated price and not what this cell measures.
    // A kick every 200 µs still cannot end a 1 s block that the flag never
    // reached, so a latency under 100 ms is a wake and never the timeout.
    //
    // The deadline is the test's own, never CI's: a hang here must fail
    // this test with a message, not time out a suite.
    auto backend = EpollIoBackend::Create();
    ASSERT_TRUE(backend.ok());

    SchedulerConfig config;
    config.max_idle_block_ms = 1000;
    WakerTable wakers(2);
    Scheduler scheduler(clock_, backend.value(), config);
    ASSERT_TRUE(scheduler.AttachWakerTable(&wakers, /*core_id=*/1).ok());

    std::atomic<bool> resumed{false};
    std::atomic<bool> released{false};
    const std::function<bool()> is_released = [&released] {
        return released.load(std::memory_order_acquire);
    };
    auto waiter = [&is_released]() -> Coro {
        co_await WaitUntil{&is_released};
        co_return Status::OK();
    };
    scheduler.Submit(MakeCoroTask(SchedulingGroup::kForeground, waiter(),
                                  [&resumed](const Status&) { resumed.store(true); }));

    std::atomic<bool> exited{false};
    std::thread reactor([&] {
        scheduler.Run();
        exited.store(true);
    });

    // Wait for the reactor to be asleep **on the park** - which is what
    // `parked_idle_blocks` counts and what nothing before RW3 could have
    // produced. Bounded, so a reactor that never sleeps fails here rather
    // than hanging.
    const auto armed = std::chrono::steady_clock::now();
    while (scheduler.parked_idle_blocks() == 0 &&
           std::chrono::steady_clock::now() - armed < std::chrono::seconds(2)) {
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    ASSERT_GE(scheduler.parked_idle_blocks(), 1u)
        << "the reactor never slept on the parked coroutine; the test proves nothing";

    // Write, then kick.
    released.store(true, std::memory_order_release);
    const auto kicked = std::chrono::steady_clock::now();
    while (!resumed.load() &&
           std::chrono::steady_clock::now() - kicked < std::chrono::milliseconds(900)) {
        wakers.Kick(1);
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    const auto latency = std::chrono::steady_clock::now() - kicked;

    // Bounded teardown, as `WakerTableTest`'s: a stop is a flag plus a kick,
    // and the kick is repeated for the same reason as above.
    scheduler.Stop();
    const auto stopping = std::chrono::steady_clock::now();
    while (!exited.load() && std::chrono::steady_clock::now() - stopping < std::chrono::seconds(2)) {
        wakers.Kick(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    reactor.join();

    ASSERT_TRUE(resumed.load()) << "the parked coroutine was never resumed";
    EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(latency).count(), 100)
        << "the park waited out the idle block instead of being woken";
    EXPECT_GE(wakers.kicks(), 1u)
        << "nothing wrote a wake, so the resume was the block expiring";
    // D7's pair, from the two ends: what the kicker wrote is what this
    // reactor's own eventfd received, and `SHOW META` prints both so the
    // sum over cores can be checked against the instance total. One
    // destination, so the sum is this reactor's count alone.
    EXPECT_GE(scheduler.wakes_received(), 1u) << "the wake reached no eventfd";
    EXPECT_EQ(scheduler.wakes_received(), scheduler.wakes_sent())
        << "the instance's sent count and the one destination's received count disagree";
}


// **Gate 1's word** (BTREE-AB-001 Q5 (a'), `unit_stamps.hpp`): a stamped
// task holds the core's word at its stamp from its submit to its end, across
// iterations; a host does not; an empty core publishes the counter.
TEST_F(SchedulerTimerTest, AUnitHoldsItsCoresWordUntilItEndsAndAHostDoesNot) {
    UnitStamps stamps(1);
    scheduler_.AttachUnitStamps(&stamps, 0);
    EXPECT_FALSE(stamps.AllPast(1)) << "an unpublished core passed";
    scheduler_.RunOnce();
    EXPECT_TRUE(stamps.AllPast(1));

    bool finish = false;
    scheduler_.Submit(std::make_unique<FunctionTask>(SchedulingGroup::kSystem, [&] {
        return finish ? PollResult::kDone : PollResult::kSuspended;
    }));
    auto host = std::make_unique<FunctionTask>(SchedulingGroup::kSystem,
                                               [] { return PollResult::kSuspended; });
    host->set_unit(false);
    scheduler_.Submit(std::move(host));
    const std::uint64_t s_l = stamps.Advance();  // an unlink after the submits
    scheduler_.RunOnce();
    scheduler_.RunOnce();
    EXPECT_FALSE(stamps.AllPast(s_l)) << "a unit begun before the unlink was not counted";
    finish = true;
    scheduler_.RunOnce();  // the unit ends here
    scheduler_.RunOnce();  // and the next iteration publishes past it
    EXPECT_TRUE(stamps.AllPast(s_l)) << "the host held the word";
}

TEST(UnitStampsTest, ATransactionWordHoldsEveryGateItIsBelow) {
    UnitStamps stamps(2);
    stamps.PublishUnits(0, stamps.Now());
    stamps.PublishUnits(1, stamps.Now());
    EXPECT_TRUE(stamps.AllPast(1));
    stamps.PublishTxns(1, stamps.Now());  // core 1 begins a transaction
    const std::uint64_t s_l = stamps.Advance();
    stamps.PublishUnits(0, stamps.Now());
    stamps.PublishUnits(1, stamps.Now());
    EXPECT_FALSE(stamps.AllPast(s_l));
    stamps.PublishTxns(1, UnitStamps::kNone);  // and ends it
    EXPECT_TRUE(stamps.AllPast(s_l));

    LiveStamps live;
    live.Enter(5);
    live.Enter(3);
    live.Enter(5);
    EXPECT_EQ(live.Min(), 3u);
    live.Leave(3);
    EXPECT_EQ(live.Min(), 5u);
    live.Leave(5);
    EXPECT_EQ(live.Min(), 5u);
    live.Leave(5);
    EXPECT_EQ(live.Min(), LiveStamps::kNone);
}

}  // namespace
}  // namespace kds::sched
