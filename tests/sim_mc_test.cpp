// EC-S1 (`instructions/v3.6.0/workorder-ec-multi-core-crash-harness.md`): the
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

TEST(SimMcTest, AReadOfACommitTheCutLostIsNoAnomalyForAnUnansweredReader) {
    // The smallest seed the checker once failed as G1a
    // (`docs/inflight/bugs/mc-crash-run-reads-an-aborted-append.md`, closed,
    // `git show 7526aea18:<path>`): one session's `COMMIT` is in
    // flight, published at its append (`txn.md` §1, EQ-R2), another reads
    // its element and sends a `COMMIT` that is never answered, and the cut
    // loses both. The history checker read that as G1a.
    McConfig config;
    config.seed = 1000000091954ull;
    config.cores = 2;
    config.sessions = 4;
    const McResult r = RunMc(config);
    EXPECT_TRUE(r.ok) << r.failure;
    EXPECT_TRUE(r.crashed);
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

TEST(SimMcTest, ACrashAfterARunBoundedByTheCoresTermsMountsToTheOraclesState) {
    // WAL-AI-001 H1 `[quiet-wrong]`: with no assertion declared every cadence
    // landing is bounded by the run's begin record and each other core's
    // `max(B_c, W_c)`, not by the oldest core's checkpoint. The cut is taken
    // after k runs with a transaction open on every core, one a core held
    // open and idle across runs (`holder_think`), short ones beside it and
    // rollbacks among them, and mounted at another core count: every
    // committed row there, every aborted and open one gone.
    std::uint64_t bounded = 0;
    std::uint32_t reached = 0;
    for (const std::uint32_t holder_think : {0u, 40u}) {
        for (std::uint32_t k = 1; k <= 3; ++k) {
            for (std::uint64_t seed = 1; seed <= 12; ++seed) {
                McConfig config;
                config.seed = seed;
                config.cores = 3;
                config.sessions = 6;
                config.txns = 8;
                config.assertion = false;
                config.holder_think = holder_think;
                config.crash_after_runs = k;
                config.mount_cores = 1 + static_cast<std::uint32_t>(seed % 4);
                const McResult r = RunMc(config);
                ASSERT_TRUE(r.ok) << "think " << holder_think << " k " << k << " seed " << seed
                                  << ": " << r.failure;
                bounded += r.bounded_landings;
                if (r.crashed) ++reached;
            }
        }
    }
    EXPECT_GT(reached, 0u);
    // The corpus reaches the bound: landings were the cores' terms, not the fold.
    EXPECT_GT(bounded, 0u);
}

TEST(SimMcTest, AnIdleCoreDoesNotHoldTheLogAndACrashPastItsLastRunMountsWhole) {
    // WAL-AI-001 `[quiet-wrong]`: a core that ends no transaction raises its
    // word at its ticks. With one session on three cores every landing has an
    // idle core among its terms, so one past every other core's begin record
    // was reached by a raised word alone; with three, each core's one session
    // holds its transaction open across runs, and the raise stops at its
    // begin record.
    std::uint64_t past = 0;
    std::uint32_t crashed = 0;
    for (const std::uint32_t sessions : {1u, 3u}) {
        for (std::uint64_t seed = 1; seed <= 16; ++seed) {
            McConfig config;
            config.seed = seed;
            config.cores = 3;
            config.sessions = sessions;
            config.txns = 24;
            config.assertion = false;
            config.holder_think = sessions == 1 ? 0 : 40;
            config.mount_cores = 1 + static_cast<std::uint32_t>(seed % 4);
            const McResult r = RunMc(config);
            ASSERT_TRUE(r.ok) << "sessions " << sessions << " seed " << seed << ": " << r.failure;
            if (sessions == 1) past += r.landings_past_every_begin;
            if (r.crashed) ++crashed;
        }
    }
    EXPECT_GT(crashed, 0u);
    EXPECT_GT(past, 0u) << "no landing passed an idle core's last run";
}

TEST(SimMcTest, PagesTornAfterABoundedLandingHealFromTheLogItKeeps) {
    // WAL-AI-001 `[quiet-wrong]`: a bounded landing starts redo at its begin
    // record and recycles what lies below, so the image a torn page heals
    // from must lie above it. Every cut keeps some of the page writes no sync
    // covered and tears about half of the logged ones; the churn makes the
    // runs long enough for a cut to fall between a write and its sync. The
    // seeds hold 45, whose torn page only its last copy's image debt heals:
    // with `DevicePageStore`'s copy not setting `owes_image`, it fails.
    std::uint64_t bounded = 0, torn = 0;
    for (std::uint64_t seed = 36; seed <= 47; ++seed) {
        McConfig config;
        config.seed = seed;
        config.cores = 3;
        config.sessions = 6;
        config.txns = 8;
        config.assertion = false;
        config.churn = true;
        config.tear = true;
        config.mount_cores = 4;
        const McResult r = RunMc(config);
        ASSERT_TRUE(r.ok) << "seed " << seed << ": " << r.failure;
        bounded += r.bounded_landings;
        torn += r.torn_pages;
    }
    EXPECT_GT(bounded, 0u);
    EXPECT_GT(torn, 0u);
}

TEST(SimMcTest, ACrashAmongLeafFreesAndRelationReclaimsUnderTheCoresBoundMountsWhole) {
    // WAL-AI-001 H1, census 8.4 `[quiet-wrong]`: an unlinked leaf's page and a
    // dropped relation's pages are freed once the durable redo start passes
    // the last record naming them, so a landing above a record recovery still
    // needs would replay it into a page another owner took. Every core inserts
    // wide rows, deletes whole blocks of them and creates and drops tables
    // beside the sessions' transactions; after the cut every row and table
    // is as it was acknowledged.
    std::uint64_t bounded = 0, leaves = 0, relations = 0;
    std::uint32_t crashed = 0;
    for (const std::uint32_t holder_think : {0u, 40u}) {
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            McConfig config;
            config.seed = seed;
            config.cores = 3;
            config.sessions = 6;
            config.assertion = false;
            config.holder_think = holder_think;
            config.churn = true;
            config.mount_cores = 1 + static_cast<std::uint32_t>(seed % 4);
            const McResult r = RunMc(config);
            ASSERT_TRUE(r.ok) << "think " << holder_think << " seed " << seed << ": " << r.failure;
            if (!r.crashed) continue;
            ++crashed;
            bounded += r.bounded_landings;
            leaves += r.leaves_freed;
            relations += r.relations_reclaimed;
        }
    }
    // Each before a cut, or the cell pins nothing.
    EXPECT_GT(crashed, 0u);
    EXPECT_GT(bounded, 0u);
    EXPECT_GT(leaves, 0u);
    EXPECT_GT(relations, 0u);
}

TEST(SimMcTest, ACrashWithAnAssertionDeclaredKeepsTheFoldAfterAPeersRun) {
    // Census A1 (b): the snapshot run an assertion resumes from is core 0's
    // checkpoint alone. With one declared no landing is bounded by the cores'
    // terms, so after a peer's run too the mount finds a base and enforces -
    // the verdict asks each group for the room it has and one unit more.
    std::uint32_t after_a_peer = 0;
    for (std::uint32_t k = 2; k <= 4; ++k) {
        for (std::uint64_t seed = 31; seed <= 42; ++seed) {
            McConfig config;
            config.seed = seed;
            config.cores = 3;
            config.sessions = 6;
            config.txns = 8;
            config.crash_after_runs = k;
            const McResult r = RunMc(config);
            ASSERT_TRUE(r.ok) << "k " << k << " seed " << seed << ": " << r.failure;
            EXPECT_EQ(r.bounded_landings, 0u);
            if (r.crashed && r.last_run_core > 0) ++after_a_peer;
        }
    }
    EXPECT_GT(after_a_peer, 0u);
}

TEST(SimMcTest, ACrashInsideSkippedPeriodsMountsToTheOraclesState) {
    // WAL-AG-001 H4 `[quiet-wrong]`, Q10 (a): with the idle test on, cadence
    // periods are not taken while a core's log since its last run is within
    // the threshold; a crash after such periods recovers from the last
    // published anchor, and the oracle reconciles the mount. The threshold
    // is a fifth of the harness's base, its 512 KiB segment.
    std::uint32_t crashed_after_skips = 0;
    for (const std::uint32_t cores : {1u, 2u, 3u}) {
        for (std::uint64_t seed = 1; seed <= 16; ++seed) {
            McConfig config;
            config.seed = seed;
            config.cores = cores;
            config.checkpoint_skip_log_percent = 20;
            const McResult r = RunMc(config);
            ASSERT_TRUE(r.ok) << "cores " << cores << " seed " << seed << ": " << r.failure;
            if (r.crashed && r.idle_skipped_before_crash > 0) ++crashed_after_skips;
        }
    }
    // The corpus reaches the case: some seeds crash after a skipped period.
    EXPECT_GT(crashed_after_skips, 0u);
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

TEST(SimMcTest, HeapsReadAlikeByScanByKeyAndByIndexAcrossACrash) {
    // `--heap`: every relation a heap, its keys deleted and named again, its
    // slots released and reused under one to four cores' sessions.
    std::uint64_t reused = 0, rebound = 0, compared = 0, delivered = 0;
    std::uint32_t crashed = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        McConfig config;
        config.seed = seed;
        config.cores = 1 + static_cast<std::uint32_t>(seed % 4);
        config.heap = true;
        config.churn = seed % 3 == 0;
        config.tear = seed % 2 == 0;
        const McResult r = RunMc(config);
        EXPECT_TRUE(r.ok) << "seed " << seed << ": " << r.failure;
        reused += r.slots_reused;
        rebound += r.keys_rebound;
        compared += r.reads_compared;
        delivered += r.rows_delivered;
        crashed += r.crashed ? 1 : 0;
    }
    EXPECT_GT(reused, 0u);
    EXPECT_GT(rebound, 0u);
    EXPECT_GT(compared, 0u);
    EXPECT_GT(delivered, 0u);
    EXPECT_GT(crashed, 0u);
}

}  // namespace
}  // namespace kds::sim
