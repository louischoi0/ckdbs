#include "column_cycle.hpp"
#include "inner_build_fixture.hpp"
#include "learn_plan_stats.hpp"
#include "unordered_reply.hpp"

#include "kds/server/command_dispatcher.hpp"
#include "kds/wal/manager.hpp"

// JB5's contract (docs/workplan-join-inner-build.md): the build is a
// shortcut with the walk always underneath, so **every configuration of
// `join_build_max_rows` answers the same bytes** — the default (builds and
// probes), 0 (the off-switch: the pure walk), and caps the fixture
// exceeds (the Cabin's fall-back refusal mid-build). No statement errors
// at any value. The cap-0 reference's soundness is the sibling exec
// suite's hand-computed pins over the same fixture — structural, because
// both files include inner_build_fixture.hpp.

namespace kds::exec {
namespace {

class InnerBuildContractTest : public InnerBuildFixture {};

TEST_F(InnerBuildContractTest, EveryCapAnswersTheSameBytes) {
    // The whole contract in one sweep: default (build + probe), 0 (pure
    // walk), 1 and 2 (capped mid-build), 5 (exactly the inner row count -
    // the boundary that must still publish). Byte-for-byte, order
    // included, the EXISTS row's prefix map (spec §6) among them.
    const char* statements[] = {
        "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id",
        "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id WHERE tr.qty <= 30",
        "SELECT au.name, tr.qty, ln.amt FROM au JOIN tr ON tr.au_id = au.id "
        "JOIN ln ON ln.tr_qty = tr.qty",
        "SELECT au.name FROM au WHERE EXISTS (SELECT tr.id FROM tr WHERE tr.au_id = au.id)",
    };
    for (const char* sql : statements) {
        const std::vector<std::string> reference = Run(sql, nullptr, /*cap=*/0);
        for (std::size_t cap : {std::size_t{1}, std::size_t{2}, std::size_t{5},
                                kDefaultJoinBuildMaxRows}) {
            EXPECT_EQ(Run(sql, nullptr, cap), reference) << sql << " at cap " << cap;
        }
    }
}

// BM-S3: the scan kernel off and on answer the same rows at every cap. The
// kernel never holds the build's correlated conjunct, and a row it rejects
// is one no bucket and no emission would have kept.
TEST_F(InnerBuildContractTest, TheScanKernelSwitchChangesNoRowAtAnyCap) {
    const char* statements[] = {
        "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id WHERE tr.qty <= 30",
        "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id WHERE tr.qty > 10",
        "SELECT au.name FROM au WHERE EXISTS (SELECT tr.id FROM tr WHERE tr.au_id = au.id "
        "AND tr.qty >= 20)",
    };
    for (const char* sql : statements) {
        for (std::size_t cap : {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{5},
                                kDefaultJoinBuildMaxRows}) {
            ExecStats on_stats;
            ExecStats off_stats;
            const auto on = Run(sql, &on_stats, cap, 0, /*scan_kernel=*/true);
            const auto off = Run(sql, &off_stats, cap, 0, /*scan_kernel=*/false);
            EXPECT_EQ(on, off) << sql << " at cap " << cap;
            EXPECT_EQ(on_stats.Total().rows_examined, off_stats.Total().rows_examined)
                << sql << " at cap " << cap;
            EXPECT_EQ(on_stats.Total().rows_matched, off_stats.Total().rows_matched)
                << sql << " at cap " << cap;
            EXPECT_EQ(on_stats.Total().build_rows, off_stats.Total().build_rows)
                << sql << " at cap " << cap;
        }
    }
}

TEST_F(InnerBuildContractTest, TheCapDeclinesMidBuildAndNeverErrors) {
    // Cap 2 against a 5-row inner: the first walk buckets two entries,
    // trips, and the publish site declines the step - later outer rows
    // walk plain (the examined count is the pure walk's), nothing
    // rebuilds, nothing errors.
    ExecStats stats;
    const std::vector<std::string> rows =
        Run("SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id", &stats, /*cap=*/2);
    EXPECT_EQ(rows, (std::vector<std::string>{"alice|10", "alice|30", "bob|20", "bob|50"}));
    const StepStats total = stats.Total();
    EXPECT_EQ(total.inner_builds, 0u);
    EXPECT_EQ(total.build_rows, 2u) << "bucketed to the cap once, never re-attempted";
    EXPECT_EQ(total.build_probes, 0u);
    ASSERT_GE(stats.steps.size(), 2u);
    EXPECT_EQ(stats.steps[1].rows_examined, 15u) << "per-row walks for the rest, k*N";
}

TEST_F(InnerBuildContractTest, CapZeroIsThePureWalk) {
    // The off-switch: nothing arms, nothing buckets, the statement is the
    // pre-build executor's byte for byte and cost for cost.
    ExecStats stats;
    const std::vector<std::string> rows =
        Run("SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id", &stats, /*cap=*/0);
    EXPECT_EQ(rows, (std::vector<std::string>{"alice|10", "alice|30", "bob|20", "bob|50"}));
    const StepStats total = stats.Total();
    EXPECT_EQ(total.inner_builds, 0u);
    EXPECT_EQ(total.build_rows, 0u);
    EXPECT_EQ(total.build_probes, 0u);
    ASSERT_GE(stats.steps.size(), 2u);
    EXPECT_EQ(stats.steps[1].rows_examined, 15u);
}

TEST_F(InnerBuildContractTest, TheExactFitCapStillPublishes) {
    // Five rows, cap five: the trip fires only on a row that would
    // *exceed* the cap, so an exact fit publishes and probes - the
    // boundary the off-by-one would break.
    ExecStats stats;
    Run("SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id", &stats, /*cap=*/5);
    const StepStats total = stats.Total();
    EXPECT_EQ(total.inner_builds, 1u);
    EXPECT_EQ(total.build_rows, 5u);
    EXPECT_EQ(total.build_probes, 2u);
}

// The config route, dispatcher-level (the house contract suites'
// convention): `set_join_build_max_rows` mutates the dispatcher's budget
// template - the same path an expeditor-parsed kds.conf key takes - and
// the template rides into every Execute. The VM-level tests above cannot
// see this plumbing; this one drives it end to end.
//
// `captured` runs the statement under `join_order = fixed` with its order
// captured (CX-S0) instead of as written, and answers the rows sorted: the
// order the search fixes with the build off need not be the one it fixes
// with it on.
std::string RunThroughDispatcher(bool knob_off, bool with_null_row,
                                 testing_cycle::Added added = testing_cycle::Added::kNone,
                                 bool captured = false,
                                 std::optional<testing_plan::ColumnModel> model = {}) {
    storage::InMemoryPageStore store{server::kFirstUserPageId};
    auto boot = bootstrap::BootstrapDatabase(store, 1000);
    EXPECT_TRUE(boot.ok()) << boot.status().message();
    server::CommandDispatcher dispatcher(
        boot.value().superblock, boot.value().catalog, store, /*log=*/nullptr,
        /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup, exec::Budget(),
        /*recorder=*/nullptr, /*replay_enabled=*/false, /*access_statistics=*/true,
        /*cabins=*/nullptr);
    if (knob_off) dispatcher.set_join_build_max_rows(0);
    // The build is compared against its walk, so both run one order (CB-S2).
    if (!captured && !model.has_value()) dispatcher.set_join_order(exec::JoinOrder::kWritten);

    EXPECT_EQ(dispatcher.Dispatch("CREATE TABLE au (id int64, name varchar)")
                  .response.substr(0, 7),
              "CREATED");
    EXPECT_EQ(dispatcher
                  .Dispatch(std::string("CREATE TABLE tr (id int64, au_id int64 NULL, qty int64)") +
                            testing_cycle::Spare(added))
                  .response.substr(0, 7),
              "CREATED");
    // Single-row inserts: the bare dispatcher here has no transaction
    // manager, and a multi-row INSERT refuses without one.
    for (const char* insert : {"INSERT INTO au VALUES ('alice')", "INSERT INTO au VALUES ('bob')",
                               "INSERT INTO tr VALUES (1, 10)", "INSERT INTO tr VALUES (2, 20)",
                               "INSERT INTO tr VALUES (1, 30)"}) {
        EXPECT_EQ(dispatcher.Dispatch(insert).response.substr(0, 8), "INSERTED") << insert;
    }
    if (with_null_row) {
        EXPECT_EQ(dispatcher.Dispatch("INSERT INTO tr VALUES (NULL, 40)").response.substr(0, 8),
                  "INSERTED");
    }
    testing_cycle::AddColumn(
        [&dispatcher](const std::string& sql) { return dispatcher.Dispatch(sql).response; }, "tr",
        added);
    const std::string sql = "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id";
    if (!captured && !model.has_value()) return dispatcher.Dispatch(sql).response;
    stats::PlanStats plan_stats{1};
    if (model.has_value()) {  // gathered over what is here, and stale by a row
        testing_plan::PublishColumns(dispatcher, plan_stats, boot.value().catalog, store, *model);
        EXPECT_EQ(testing_plan::PricedByAStatistic(dispatcher, {sql}), 1u);
        EXPECT_EQ(dispatcher.Dispatch("INSERT INTO tr VALUES (2, 60)").response.substr(0, 8),
                  "INSERTED");
        if (captured) dispatcher.set_join_order(exec::JoinOrder::kFixed);
        const std::string reply = testing_reply::Unordered(dispatcher.Dispatch(sql).response, sql);
        dispatcher.set_plan_stats(nullptr);
        return reply;
    }
    testing_plan::CapturePlans(dispatcher, plan_stats, boot.value().catalog, store, {sql});
    const std::string reply = testing_reply::Unordered(dispatcher.Dispatch(sql).response, sql);
    dispatcher.set_plan_stats(nullptr);  // `plan_stats` goes first
    return reply;
}

// CX-S0: under `join_order = fixed`, the server's default, a captured order
// answers the same rows built or walked, a NULL join value among them.
TEST_F(InnerBuildContractTest, ACapturedOrderAnswersTheSameRowsBuiltOrWalked) {
    const auto none = testing_cycle::Added::kNone;
    for (const bool with_null_row : {false, true}) {
        const std::string built = RunThroughDispatcher(false, with_null_row, none, true);
        const std::string walked = RunThroughDispatcher(true, with_null_row, none, true);
        EXPECT_EQ(built, walked) << "with_null_row=" << with_null_row;
        EXPECT_NE(built.find("alice"), std::string::npos) << built;
        // And what the written order answers.
        const std::string sql = "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id";
        EXPECT_EQ(built, testing_reply::Unordered(
                             RunThroughDispatcher(false, with_null_row, none), sql));
    }
}

// PLAN-AE-002-S3, H4 `[quiet-wrong]`: built or walked, whatever the columns'
// statistics say.
TEST_F(InnerBuildContractTest, AnyColumnStatisticAnswersTheSameRowsBuiltOrWalked) {
    const auto none = testing_cycle::Added::kNone;
    for (const testing_plan::ColumnModel model : testing_plan::kColumnModels) {
        for (const bool captured : {false, true}) {
            for (const bool knob_off : {false, true}) {
                EXPECT_EQ(RunThroughDispatcher(knob_off, /*with_null_row=*/true, none, captured,
                                               model),
                          "au.name,tr.qty\\nalice,10\\nalice,30\\nbob,20\\nbob,60")
                    << "model " << static_cast<int>(model) << " captured " << captured
                    << " walked " << knob_off;
            }
        }
    }
}

TEST_F(InnerBuildContractTest, TheDispatcherKnobReachesTheExecutor) {
    const std::string built = RunThroughDispatcher(/*knob_off=*/false, /*with_null_row=*/false);
    const std::string walked = RunThroughDispatcher(/*knob_off=*/true, /*with_null_row=*/false);
    EXPECT_EQ(built, walked);
    EXPECT_NE(built.find("alice"), std::string::npos) << built;
}

// CD-S4: the build side's last column took a cleaned dropped slot; built
// and walked agree, and both answer what the relation answered before it.
TEST_F(InnerBuildContractTest, AReusedColumnSlotAnswersTheSameBuiltOrWalked) {
    const auto reused = testing_cycle::Added::kReused;
    const std::string built = RunThroughDispatcher(/*knob_off=*/false, /*with_null_row=*/true, reused);
    const std::string walked = RunThroughDispatcher(/*knob_off=*/true, /*with_null_row=*/true, reused);
    EXPECT_EQ(built, walked);
    EXPECT_EQ(built, RunThroughDispatcher(/*knob_off=*/true, /*with_null_row=*/true));
    EXPECT_NE(built.find("alice"), std::string::npos) << built;
}

TEST_F(InnerBuildContractTest, ANullJoinValueAnswersTheSameBuiltOrWalked) {
    // NULL storage landed upstream (NU1-NU8) the same day as the build,
    // which makes the once-unreachable paths real: a NULL inner join
    // value enters no bucket (MakeValueKey refuses kNull) and matches no
    // equality on the walk - three-valued WHERE filters it either way -
    // so the built and walked replies must agree byte for byte, and the
    // NULL row's qty must appear in neither.
    const std::string built = RunThroughDispatcher(/*knob_off=*/false, /*with_null_row=*/true);
    const std::string walked = RunThroughDispatcher(/*knob_off=*/true, /*with_null_row=*/true);
    EXPECT_EQ(built, walked);
    EXPECT_NE(built.find("alice"), std::string::npos) << built;
    EXPECT_EQ(built.find("40"), std::string::npos)
        << "a NULL key matches no equality: " << built;
}

TEST_F(InnerBuildContractTest, ANullProbeNotInStopsItsWalkAndAnswersTheSameBuiltOrWalked) {
    // A NULL probe settles NOT IN at the first inner row of its bucket, so
    // the first outer row's walk stops early and leaves a partial build;
    // the next outer row's match (tr (2,50)) lies past where it stopped.
    // np = (1, NULL) (2, 50) (3, 99): row 1 is unknown, row 2 matches,
    // row 3's bucket is empty - only 3 is admitted, at every cap.
    catalog::Schema schema;
    for (std::uint32_t pos : {0u, 1u}) {
        catalog::SysColumnRow row{};
        row.pos = pos;
        catalog::SetName(row.name, pos == 0 ? "id" : "v");
        row.type_val = catalog::kTypeValInt64;
        row.len = 8;
        row.notnull = pos == 0;
        schema.columns.push_back(row);
    }
    ASSERT_TRUE(boot_->catalog
                    .CreateTable(catalog::kNamespacePublic, "np", schema)
                    .ok());
    parser::AstValue null_value;
    null_value.type = parser::ValueType::kNull;
    Insert("np", {null_value});
    Insert("np", {Int(50)});
    Insert("np", {Int(99)});

    const char* sql =
        "SELECT np.id FROM np WHERE np.v NOT IN (SELECT tr.qty FROM tr WHERE tr.au_id = np.id)";
    const std::vector<std::string> reference = Run(sql, nullptr, /*cap=*/0);
    EXPECT_EQ(reference, (std::vector<std::string>{"3"}));
    for (std::size_t cap : {std::size_t{1}, std::size_t{2}, std::size_t{5},
                            kDefaultJoinBuildMaxRows}) {
        EXPECT_EQ(Run(sql, nullptr, cap), reference) << "cap " << cap;
    }
}

// A conjunct beside the keyed equality that reads an earlier step's or the
// enclosing row's column is a property of the outer row, not of the inner
// relation: bucketed against the first outer row, it dropped every later
// row's matches (`join-inner-build.md` §8). The step takes no build, and
// every cap answers the walk's rows, pinned by hand.
TEST_F(InnerBuildContractTest, AConjunctOnTheOuterRowDeclinesTheBuild) {
    const std::pair<const char*, std::vector<std::string>> cases[] = {
        // The enclosing row's column against a literal: alice's walk would
        // bucket nothing, and bob's probe would answer an empty bucket.
        {"SELECT au.name FROM au WHERE EXISTS (SELECT tr.id FROM tr WHERE au.name = 'bob' "
         "AND tr.au_id = au.id)",
         {"bob"}},
        // An earlier step's column in a non-equality: alice's walk would
        // bucket tr id 1 alone, and bob's (2,20) would be missed.
        {"SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id WHERE tr.id <= au.id",
         {"alice|10", "bob|20"}},
    };
    for (const auto& [sql, expected] : cases) {
        for (std::size_t cap : {std::size_t{0}, std::size_t{1}, std::size_t{5},
                                kDefaultJoinBuildMaxRows}) {
            ExecStats stats;
            EXPECT_EQ(Run(sql, &stats, cap), expected) << sql << " at cap " << cap;
            EXPECT_EQ(stats.Total().build_rows, 0u) << sql << " at cap " << cap;
            EXPECT_EQ(stats.Total().inner_builds, 0u) << sql << " at cap " << cap;
            EXPECT_EQ(stats.Total().build_probes, 0u) << sql << " at cap " << cap;
        }
    }
}

TEST_F(InnerBuildContractTest, OneCappedStepDoesNotDeclineItsSibling) {
    // The [OPEN] scoping question's built behavior, pinned: one knob,
    // checked per build (CLAUDE.md's index carries the open half). Cap 4
    // against tr (5 rows) and ln (4): the tr step trips and declines to
    // per-row walks; the ln step is an exact fit, publishes, and probes -
    // independently, with the reply byte-identical to the walk's.
    ExecStats stats;
    const std::vector<std::string> rows =
        Run("SELECT au.name, tr.qty, ln.amt FROM au JOIN tr ON tr.au_id = au.id "
            "JOIN ln ON ln.tr_qty = tr.qty",
            &stats, /*cap=*/4);
    EXPECT_EQ(rows, (std::vector<std::string>{"alice|10|100", "alice|10|101", "alice|30|300",
                                              "bob|50|500"}));
    ASSERT_GE(stats.steps.size(), 3u);
    EXPECT_EQ(stats.steps[1].inner_builds, 0u);
    EXPECT_EQ(stats.steps[1].build_rows, 4u) << "capped: bucketed to 4 of 5, once";
    EXPECT_EQ(stats.steps[1].build_probes, 0u);
    EXPECT_EQ(stats.steps[1].rows_examined, 15u) << "declined: the k*N walk";
    EXPECT_EQ(stats.steps[2].inner_builds, 1u);
    EXPECT_EQ(stats.steps[2].build_rows, 4u) << "exact fit: published";
    EXPECT_EQ(stats.steps[2].build_probes, 3u);
    EXPECT_EQ(stats.steps[2].rows_examined, 6u) << "one build walk plus bucket entries";
}

// DQ-R1: a Cabin on the join column puts the probe ahead of the build and
// carries the build as its miss's fallback (join-inner-build.md §5a). Every
// cap, with the Cabin's sets filling round by round - first sightings
// answered by the map, then recordings, then serves - answers the bytes the
// uncabined statement answers.
TEST_F(InnerBuildContractTest, ACabinedJoinAnswersTheSameBytesAtEveryCapAndEveryRound) {
    // The sub-chains first, so round 0 meets their prefix map - frozen
    // under caps 1 and 2 - before the joins' recordings fill the sets.
    const char* statements[] = {
        "SELECT au.name FROM au WHERE EXISTS (SELECT tr.id FROM tr WHERE tr.au_id = au.id)",
        "SELECT au.name FROM au WHERE NOT EXISTS "
        "(SELECT tr.id FROM tr WHERE tr.au_id = au.id AND tr.qty > 20)",
        "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id",
        "SELECT au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id WHERE tr.qty <= 30",
        "SELECT au.name, tr.qty, ln.amt FROM au JOIN tr ON tr.au_id = au.id "
        "JOIN ln ON ln.tr_qty = tr.qty",
    };
    std::vector<std::vector<std::string>> reference;
    for (const char* sql : statements) reference.push_back(Run(sql, nullptr, /*cap=*/0));

    auto tr = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "tr");
    ASSERT_TRUE(tr.ok());
    ASSERT_TRUE(boot_->catalog.CreateCabin(tr.value(), /*col_pos=*/1).ok());
    for (std::size_t cap : {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{5},
                            kDefaultJoinBuildMaxRows}) {
        stats::CabinStore cabins;
        for (int round = 0; round < 4; ++round) {
            for (std::size_t i = 0; i < std::size(statements); ++i) {
                EXPECT_EQ(Run(statements[i], nullptr, cap, 0, true, &cabins), reference[i])
                    << statements[i] << " at cap " << cap << ", round " << round;
            }
        }
    }
}

}  // namespace
}  // namespace kds::exec
