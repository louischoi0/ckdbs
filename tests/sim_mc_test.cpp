// EC-S1 (`instructions/v3.2.0/workorder-ec-multi-core-crash-harness.md`): the
// multi-core harness's cells in the suite. The corpus is `ckdbs-sim-mc`'s
// (`scripts/sim.sh`'s smoke, `scripts/bs/nightly.sh`'s `mc-sim`); these pin
// what the corpus stands on.

#include <gtest/gtest.h>

#include "sim/mc_instance.hpp"
#include "sim/mc_loop.hpp"

namespace kds::sim {
namespace {

TEST(SimMcTest, ASeedIsARun) {
    // EC-R1: the same seed gives the same schedule, the same crash and the
    // same verdict - here, in one process; `ckdbs-sim-mc` run twice and
    // compared is the same claim across two.
    std::uint32_t crashed = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        McConfig config;
        config.seed = seed;
        const McResult a = RunMc(config);
        const McResult b = RunMc(config);
        EXPECT_TRUE(a.ok) << "seed " << seed << ": " << a.failure;
        EXPECT_EQ(a.trace, b.trace) << "seed " << seed;
        EXPECT_EQ(a.ok, b.ok) << "seed " << seed;
        EXPECT_EQ(a.steps, b.steps) << "seed " << seed;
        crashed += a.crashed ? 1 : 0;
    }
    // The corpus is not vacuous: some of these seeds crash mid-run.
    EXPECT_GT(crashed, 0u);
}

TEST(SimMcTest, ACleanRunEndsWithEveryTransactionSettled) {
    McConfig config;
    config.seed = 7;
    config.crash = false;
    const McResult r = RunMc(config);
    EXPECT_TRUE(r.ok) << r.failure;
    EXPECT_FALSE(r.crashed);
    EXPECT_EQ(r.indeterminate, 0u);
    EXPECT_EQ(r.committed + r.aborted, std::uint64_t{config.sessions} * config.txns);
}

TEST(SimMcTest, TheWriterMakesNoPassUntilTheScheduleAsksForOne) {
    // EC-Q3 (a): the WAL writer has no thread here. A commit staged on a
    // core is not durable, however many turns its core takes, until
    // `StepWriter()` - so when a sync happens is the schedule's.
    auto made = McInstance::Create(McOptions{});
    ASSERT_TRUE(made.ok()) << made.status().message();
    McInstance& in = *made.value();
    ASSERT_EQ(in.core(0).dispatcher().Dispatch("CREATE TABLE w (id int64, v int64) BTREE")
                  .response.rfind("CREATED", 0),
              0u);
    server::Session session;
    server::DispatchOutcome out;
    bool done = false;
    struct Body {
        static sched::Coro Run(server::CommandDispatcher& d, server::Session& s,
                               server::DispatchOutcome& out, bool& done) {
            co_await d.DispatchAsync("INSERT INTO w VALUES (1, 1)", &s, &out);
            done = true;
            co_return Status::OK();
        }
    };
    {
        const CurrentCoreGuard as(1);
        in.core(1).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground,
            Body::Run(in.core(1).dispatcher(), session, out, done)));
    }
    for (int i = 0; i < 200; ++i) {
        in.TurnCore(0);
        in.TurnCore(1);
        in.clock().Advance(100'000);
    }
    EXPECT_FALSE(done) << "a group commit was answered with no writer pass: " << out.response;
    for (int i = 0; i < 200 && !done; ++i) {
        in.StepWriter();
        in.TurnCore(1);
    }
    EXPECT_TRUE(done);
    EXPECT_EQ(out.response.rfind("INSERTED", 0), 0u) << out.response;
}

}  // namespace
}  // namespace kds::sim
