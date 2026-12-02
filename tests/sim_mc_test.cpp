// EC-S1 (`instructions/v3.2.0/workorder-ec-multi-core-crash-harness.md`): the
// multi-core harness's cells in the suite. The corpus is `ckdbs-sim-mc`'s
// (`scripts/sim.sh`'s smoke, `scripts/bs/nightly.sh`'s `mc-sim`); these pin
// what the corpus stands on.

#include <set>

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

TEST(SimMcTest, ACrashBetweenEveryPairOfCheckpointRunsWithATransactionOpenOnEveryCore) {
    // EC-S2, `known-gaps.md`'s "No cell crashes a multi-core instance under
    // the rotated checkpoint gate and mounts it": three cores under the
    // rotated gate, the cut taken where exactly k cadence runs have completed
    // and every core has a transaction open, for k = 1, 2, 3 - so after a
    // run of each core in its turn - and the image mounted at another core
    // count. Every seed that reaches its cut must pass the whole verdict.
    std::set<std::int32_t> last_run_cores;
    for (std::uint32_t k = 1; k <= 3; ++k) {
        std::uint32_t reached = 0;
        for (std::uint64_t seed = 1; seed <= 30; ++seed) {
            McConfig config;
            config.seed = seed;
            config.cores = 3;
            config.sessions = 6;
            config.txns = 8;
            config.crash_after_runs = k;
            config.mount_cores = 1 + static_cast<std::uint32_t>(seed % 4);
            const McResult r = RunMc(config);
            ASSERT_TRUE(r.ok) << "k " << k << " seed " << seed << ": " << r.failure;
            if (!r.crashed) continue;
            ++reached;
            EXPECT_EQ(r.checkpoints_before_crash, k);
            EXPECT_EQ(r.cores_open_at_crash, 3u);
            last_run_cores.insert(r.last_run_core);
        }
        EXPECT_GT(reached, 0u) << "no seed cut after exactly " << k << " runs";
    }
    // Between every pair: over these 90 seeds the cut followed a run of each
    // core. A claim about this corpus's reach, not about the gate - which may
    // pass a core over (`McResult::runs_rotated`); if a scheduling change
    // thins it, widen the seeds.
    EXPECT_EQ(last_run_cores, (std::set<std::int32_t>{0, 1, 2}));
}

TEST(SimMcTest, ACrashWithALogSegmentEnteredAndNotYetNamedMountsAtEveryCut) {
    // DY-R5 (`workorder-dy-segment-roll-off-the-latch.md` §7, P3): the log
    // is filled to a segment's end, the workload rolls it - a shared
    // stream's roll enters the next segment under no name - and the cut is
    // taken while that segment waits for the sync that names it: whole, the
    // unsynced run cut inside, a process kill, and the power cut inside the
    // naming sync. Every seed that reaches its cut passes the whole verdict:
    // what was acknowledged is there, at another core count too.
    std::set<std::uint32_t> cuts;
    std::uint32_t reached = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        McConfig config;
        config.seed = seed;
        config.cores = 2 + static_cast<std::uint32_t>(seed % 2);
        config.crash_at_unnamed_log = true;
        config.mount_cores = 1 + static_cast<std::uint32_t>(seed % 4);
        const McResult r = RunMc(config);
        ASSERT_TRUE(r.ok) << "seed " << seed << ": " << r.failure;
        if (!r.crashed) continue;
        ++reached;
        EXPECT_GT(r.unnamed_at_crash, 0u) << "seed " << seed;
        EXPECT_GT(r.log_segments, 1u) << "seed " << seed;
        cuts.insert(r.cut);
    }
    EXPECT_GT(reached, 10u) << "the fill no longer makes the workload roll the log";
    // A claim about this corpus's reach: the kill (3) and the cut inside the
    // naming sync before its first name (4) are both taken. Widen the seeds
    // if a scheduling change thins it.
    EXPECT_TRUE(cuts.count(3) == 1 && cuts.count(4) == 1)
        << "cuts taken: " << ::testing::PrintToString(cuts);
}

TEST(SimMcTest, AnInstanceCrashedAtTwoCoresMountsAtOneAndAtFour) {
    // Nothing on disk names a core (`crosscore.md` CC7-CC10): the image a
    // two-core run left is mounted at one core and at four, and the second
    // phase runs there.
    for (const std::uint32_t mount : {1u, 4u}) {
        std::uint32_t crashed = 0;
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            McConfig config;
            config.seed = seed;
            config.mount_cores = mount;
            const McResult r = RunMc(config);
            EXPECT_TRUE(r.ok) << "mount " << mount << " seed " << seed << ": " << r.failure;
            crashed += r.crashed ? 1 : 0;
        }
        EXPECT_GT(crashed, 0u);
    }
}

}  // namespace
}  // namespace kds::sim
