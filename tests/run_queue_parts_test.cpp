#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/sched/wait_state.hpp"
#include "sim/instance.hpp"
#include "view_text.hpp"

#include "coro_wait_for.hpp"

// FZ-S1 (`instructions/v3.6.0/workorder-fz-run-queue-wait.md` FZ-Q1 to
// FZ-Q3): `sched.run_queue` cut at its cause - a submission's first poll, a
// yield's resume - a parked task's wait inside the round that resumes it, a
// poll's length a group, and the queue's parameters while a task waits. A
// scheduler driven by hand on a logical clock the wait hooks read too.

#ifndef KDS_WAIT_INSTRUMENTATION_OFF

namespace kds::sched {
namespace {

using stats::WaitEvent;

constexpr std::size_t Ix(WaitEvent e) { return static_cast<std::size_t>(e); }
constexpr std::size_t Part(RunQueuePart p) { return static_cast<std::size_t>(p); }

class RunQueuePartsTest : public ::testing::Test {
protected:
    void SetUp() override {
        ResetWaitContext();
        SetWaitClock(&clock_);
        clock_.SetNow(1'000);  // a round started at 0 reads as no round
    }
    void TearDown() override {
        SetWaitClock(nullptr);
        ResetWaitContext();
    }

    const EventTotals& PartOf(RunQueuePart p) { return WaitTotals().run_queue.parts[Part(p)]; }

    ManualClock clock_;
    NullIoBackend io_;
    Scheduler scheduler_{clock_, io_};
};

Coro RunThenYield(ManualClock* clock, MonoTimeNs before, MonoTimeNs after) {
    clock->Advance(before);
    co_await Yield{};
    clock->Advance(after);
    co_return Status::OK();
}

Coro RunFor(ManualClock* clock, MonoTimeNs ns) {
    clock->Advance(ns);
    co_return Status::OK();
}

TEST_F(RunQueuePartsTest, ASubmissionAndAYieldAreTwoPartsOfTheEventAndSumToIt) {
    auto a = MakeCoroTask(SchedulingGroup::kForeground, RunThenYield(&clock_, 30, 0));
    auto b = MakeCoroTask(SchedulingGroup::kForeground, RunFor(&clock_, 5));
    TaskWaitState* b_wait = b->wait_state_for_sampling();
    scheduler_.Submit(std::move(a));
    scheduler_.Submit(std::move(b));
    // While it waits: its group, and the one task queued ahead of it.
    EXPECT_EQ(b_wait->p1, 0u);
    EXPECT_EQ(b_wait->p2, 1u);

    clock_.Advance(100);
    scheduler_.RunOnce();  // a: queued 100, runs 30, yields; b: queued 130, runs 5
    scheduler_.RunOnce();  // a: queued 5 since its yield, ends

    EXPECT_EQ(PartOf(RunQueuePart::kSubmitted).count.get(), 2u);
    EXPECT_EQ(PartOf(RunQueuePart::kSubmitted).total_ns.get(), 230u);
    EXPECT_EQ(PartOf(RunQueuePart::kSubmitted).max_ns.get(), 130u);
    EXPECT_EQ(PartOf(RunQueuePart::kYielded).count.get(), 1u);
    EXPECT_EQ(PartOf(RunQueuePart::kYielded).total_ns.get(), 5u);
    const EventTotals& event = WaitTotals().totals[Ix(WaitEvent::kSchedRunQueue)];
    EXPECT_EQ(event.count.get(), 3u);
    EXPECT_EQ(event.total_ns.get(), 235u);
    EXPECT_EQ(PartOf(RunQueuePart::kResumed).count.get(), 0u);

    // Every poll's length, by its group: 30, 5 and 0 ns in `foreground`.
    const EventTotals& fg = WaitTotals().run_queue.polls[0];
    EXPECT_EQ(fg.count.get(), 3u);
    EXPECT_EQ(fg.total_ns.get(), 35u);
    EXPECT_EQ(WaitTotals().run_queue.polls[2].count.get(), 0u);
}

Coro YieldThenRelease(ManualClock* clock, bool* ready) {
    co_await Yield{};
    *ready = true;
    clock->Advance(40);
    co_await Yield{};
    co_return Status::OK();
}

Coro ParkInScope(bool* ready) {
    {
        WaitScope w(WaitEvent::kCommitWalFlush);
        co_await WaitFor{ready};
    }
    co_return Status::OK();
}

TEST_F(RunQueuePartsTest, AParkedTasksWaitInsideItsRoundIsResumedAndNotTheQueuesEvent) {
    bool ready = false;
    scheduler_.Submit(MakeCoroTask(SchedulingGroup::kForeground, YieldThenRelease(&clock_, &ready)));
    scheduler_.Submit(MakeCoroTask(SchedulingGroup::kForeground, ParkInScope(&ready)));
    scheduler_.RunOnce();  // the releaser yields; the waiter parks
    const std::uint64_t queued_before = WaitTotals().totals[Ix(WaitEvent::kSchedRunQueue)].count.get();
    scheduler_.RunOnce();  // the releaser runs 40 ns ahead of the waiter, which resumes
    EXPECT_EQ(PartOf(RunQueuePart::kResumed).count.get(), 1u);
    EXPECT_EQ(PartOf(RunQueuePart::kResumed).total_ns.get(), 40u);
    // The resume is the parked event's to end, not the queue's: the round
    // added the releaser's yield to `sched.run_queue` and nothing of the waiter.
    EXPECT_EQ(WaitTotals().totals[Ix(WaitEvent::kSchedRunQueue)].count.get(), queued_before + 1);
    EXPECT_EQ(WaitTotals().totals[Ix(WaitEvent::kCommitWalFlush)].count.get(), 1u);
    EXPECT_EQ(WaitTotals().totals[Ix(WaitEvent::kCommitWalFlush)].total_ns.get(), 40u);
}

Coro ParkInScopeWith(bool* ready, std::uint64_t p1, std::uint32_t p2) {
    {
        WaitScope w(WaitEvent::kCommitWalFlush, p1, p2);
        co_await WaitFor{ready};
    }
    co_return Status::OK();
}

TEST_F(RunQueuePartsTest, AYieldsRequeueSetsTheQueuesParametersAndAParkKeepsItsEvents) {
    bool ready = false;
    auto yielder = MakeCoroTask(SchedulingGroup::kMaintenance, RunThenYield(&clock_, 0, 0));
    auto first = MakeCoroTask(SchedulingGroup::kMaintenance, RunFor(&clock_, 0));
    auto parker = MakeCoroTask(SchedulingGroup::kForeground, ParkInScopeWith(&ready, 77, 9));
    TaskWaitState* y = yielder->wait_state_for_sampling();
    TaskWaitState* p = parker->wait_state_for_sampling();
    scheduler_.Submit(std::move(first));
    scheduler_.Submit(std::move(yielder));
    scheduler_.Submit(std::move(parker));
    EXPECT_EQ(y->p1, 1u) << "maintenance's index";
    EXPECT_EQ(y->p2, 1u);
    scheduler_.RunOnce();
    // The yielder went back behind nothing: `first` ended in the same round.
    EXPECT_EQ(y->state, TaskState::kRunnable);
    EXPECT_EQ(y->p1, 1u);
    EXPECT_EQ(y->p2, 0u);
    // A parked task's parameters are its event's, untouched by its re-queue.
    EXPECT_EQ(p->event, WaitEvent::kCommitWalFlush);
    EXPECT_EQ(p->p1, 77u);
    EXPECT_EQ(p->p2, 9u);
}

Coro AdvanceReleaseAdvance(ManualClock* clock, bool* ready) {
    co_await Yield{};
    clock->Advance(25);
    *ready = true;
    clock->Advance(15);
    co_await Yield{};
    co_return Status::OK();
}

TEST_F(RunQueuePartsTest, AWakeByAnEarlierPollOfTheRoundIsMeasuredFromTheRoundsStart) {
    // `resumed` is from the round's start, not the wake: here 40 ns, of which
    // the wake-to-resume is the last 15 (sys-views.md 6.6b says so).
    bool ready = false;
    scheduler_.Submit(MakeCoroTask(SchedulingGroup::kForeground, AdvanceReleaseAdvance(&clock_, &ready)));
    scheduler_.Submit(MakeCoroTask(SchedulingGroup::kForeground, ParkInScope(&ready)));
    scheduler_.RunOnce();
    scheduler_.RunOnce();
    EXPECT_EQ(PartOf(RunQueuePart::kResumed).count.get(), 1u);
    EXPECT_EQ(PartOf(RunQueuePart::kResumed).total_ns.get(), 40u);
}

TEST_F(RunQueuePartsTest, NoRoundNoResumedAndTheQueuesParametersEndAtThePoll) {
    // The queue's parameters, as `Submit` leaves them, end at the poll.
    auto runs = MakeCoroTask(SchedulingGroup::kForeground, RunFor(&clock_, 0));
    runs->wait_state_mut().p1 = 2;
    runs->wait_state_mut().p2 = 7;
    runs->Poll();
    EXPECT_EQ(runs->wait_state_mut().p1, 0u);
    EXPECT_EQ(runs->wait_state_mut().p2, 0u);

    // A park's resume polled by hand, with no scheduler round, books no
    // `resumed`.
    bool ready = false;
    auto parks = MakeCoroTask(SchedulingGroup::kForeground, ParkInScope(&ready));
    parks->Poll();
    ready = true;
    parks->Poll();
    EXPECT_EQ(PartOf(RunQueuePart::kResumed).count.get(), 0u);
    EXPECT_EQ(PartOf(RunQueuePart::kSubmitted).count.get(), 2u);
}

// The views and `sys.meta` on a served instance. A simulator's statements
// run on a thread bound to no core, so the views carry no core's rows and
// the total rows read 0; `sys.meta`'s fields are that thread's own.
TEST(RunQueuePartsViewTest, AnInstanceServesTheTwoViewsAndTheMetaFields) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();

    const testing_view::ViewText waits =
        testing_view::ReadViewText(db.Execute("SELECT * FROM sys.run_queue_waits"));
    EXPECT_EQ(waits.columns,
              (std::vector<std::string>{"core", "part", "count", "total_us", "max_us"}));
    std::vector<std::string> parts;
    for (const auto& row : waits.rows) {
        if (row[waits.Col("core")] == "NULL") parts.push_back(row[waits.Col("part")]);
    }
    EXPECT_EQ(parts, (std::vector<std::string>{"submitted", "yielded", "resumed", "poll.foreground",
                                               "poll.maintenance", "poll.system"}));

    const testing_view::ViewText histogram =
        testing_view::ReadViewText(db.Execute("SELECT * FROM sys.run_queue_histogram"));
    EXPECT_EQ(histogram.columns,
              (std::vector<std::string>{"core", "part", "bucket", "lo_us", "count"}));
}

}  // namespace
}  // namespace kds::sched

#endif
