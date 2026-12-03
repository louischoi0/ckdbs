// FO-S1: a statement's own `PLAN [STRICT] (...)` clause
// (instructions/v3.6.0/workorder-fo-plan-clause-templated-transaction.md §3):
// the production, the fingerprint's window, the clause as the first plan
// source, its refusals at their bytes, its decline, and `ANALYZE`'s
// `plan_clause=` read back.

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/plan_catalog.hpp"
#include "kds/stats/statement_stats.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/plan_stats.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"

namespace kds {
namespace {

using server::CommandDispatcher;
using server::DispatchOutcome;
using server::kFirstUserPageId;

Status ParseStatus(const std::string& sql) {
    parser::Parser p(sql);
    auto r = p.Parse();
    return r.ok() ? Status::OK() : r.status();
}

TEST(PlanClauseParseTest, TheClauseClosesItsBlockAndPlanStaysAName) {
    for (const char* sql : {
             "SELECT a FROM t WHERE a = 1 PLAN (ACCESS t SCAN)",
             "SELECT a FROM t ORDER BY a LIMIT 3 OFFSET 1 PLAN (ACCESS t TUPLE_KEY)",
             "SELECT a FROM t PLAN STRICT (ACCESS t NOT INDEX)",
             "SELECT t.a FROM t JOIN u ON t.a = u.a PLAN (ORDER (u, t) ACCESS u INDEX u_a "
             "BUILD t OFF)",
             "SELECT a FROM t PLAN (BUILD t ON ACCESS t SCAN)",
             "UPDATE t SET a = 1 WHERE a = 2 PLAN (ACCESS t SCAN)",
             "DELETE FROM t WHERE a = 2 PLAN (ACCESS t SCAN) RETURNING a",
             "SELECT plan FROM t WHERE plan = 1",
         }) {
        EXPECT_TRUE(ParseStatus(sql).ok()) << sql << " -> " << ParseStatus(sql).message();
    }
    parser::Parser p("SELECT a FROM t PLAN STRICT (ORDER (t) ACCESS t INDEX ix)");
    auto parsed = p.Parse();
    ASSERT_TRUE(parsed.ok());
    const auto& select = std::get<parser::SelectStmt>(parsed.value());
    ASSERT_TRUE(select.plan.has_value());
    EXPECT_TRUE(select.plan->strict);
    EXPECT_EQ(select.plan->byte_offset, 16u);
    ASSERT_EQ(select.plan->items.access.size(), 1u);
    EXPECT_EQ(select.plan->items.access[0].name, "ix");
}

TEST(PlanClauseParseTest, WhatTheClauseIsNotRefusesAtItsByte) {
    struct Case {
        const char* sql;
        StatusCode code;
        const char* byte;
    };
    for (const Case& c : std::vector<Case>{
             {"SELECT a FROM t PLAN ()", StatusCode::kInvalidArgument, "(byte 22)"},
             {"SELECT a FROM t PLAN (ACCESS t SCAN ACCESS t SCAN)", StatusCode::kInvalidArgument,
              "(byte 36)"},
             {"SELECT a FROM t PLAN (ACCESS t NOT SCAN)", StatusCode::kInvalidArgument,
              "(byte 35)"},
             // FO-R7: no value in a clause.
             {"SELECT a FROM t PLAN (ACCESS t 1)", StatusCode::kInvalidArgument, "(byte 31)"},
             {"SELECT a FROM t PLAN (ACCESS t SCAN", StatusCode::kInvalidArgument, "(byte 35)"},
             // FO-R8's subquery clause, FO-Q7 (b) and FO-Q6 (a): not built.
             {"SELECT a FROM t WHERE EXISTS (SELECT a FROM u PLAN (ACCESS u SCAN))",
              StatusCode::kNotImplemented, "(byte 46)"},
             {"SELECT a FROM t WHERE a = 1 FOR UPDATE PLAN (ACCESS t SCAN)",
              StatusCode::kNotImplemented, "(byte 39)"},
         }) {
        const Status s = ParseStatus(c.sql);
        EXPECT_EQ(s.code(), c.code) << c.sql << " -> " << s.message();
        EXPECT_NE(s.message().find(c.byte), std::string::npos) << c.sql << " -> " << s.message();
    }
}

TEST(PlanClauseFingerprintTest, TheClauseMovesNoHashButItsOwn) {
    const auto bare = parser::FingerprintOf("SELECT a FROM t WHERE a = 5");
    const auto one = parser::FingerprintOf("SELECT a FROM t WHERE a = 5 PLAN (ACCESS t SCAN)");
    const auto two = parser::FingerprintOf("SELECT a FROM t WHERE a = 5 PLAN STRICT (ACCESS t SCAN)");
    const auto three = parser::FingerprintOf("select a from t where a = 5 plan (access T scan);");
    ASSERT_TRUE(bare && one && two && three);
    EXPECT_EQ(bare->plan_id, 0u);
    for (const auto* fp : {&*one, &*two}) {
        EXPECT_EQ(fp->pattern_id, bare->pattern_id);
        EXPECT_EQ(fp->fetch_id, bare->fetch_id);
        EXPECT_EQ(fp->arg_hash, bare->arg_hash);
        EXPECT_EQ(fp->literal_count, bare->literal_count);
        EXPECT_NE(fp->plan_id, 0u);
    }
    EXPECT_NE(one->plan_id, two->plan_id);
    EXPECT_EQ(one->plan_id, three->plan_id);  // folded as the shape is
    // A write's clause stands before its RETURNING, which keeps folding.
    const auto w0 = parser::FingerprintOf("DELETE FROM t WHERE a = 2 RETURNING a");
    const auto w1 = parser::FingerprintOf("DELETE FROM t WHERE a = 2 PLAN (ACCESS t SCAN) RETURNING a");
    ASSERT_TRUE(w0 && w1);
    EXPECT_EQ(w0->pattern_id, w1->pattern_id);
    // `plan` that opens no clause folds as it always did.
    const auto col = parser::FingerprintOf("SELECT plan FROM t WHERE plan = 1");
    const auto other = parser::FingerprintOf("SELECT plan FROM t WHERE plan = 2");
    ASSERT_TRUE(col && other);
    EXPECT_EQ(col->plan_id, 0u);
    EXPECT_EQ(col->pattern_id, other->pattern_id);
    EXPECT_NE(col->pattern_id, parser::FingerprintOf("SELECT b FROM t WHERE b = 1")->pattern_id);
    // A relation named `plan` keeps its INSERT's shape and arguments: no
    // INSERT takes a clause, so `plan (` there opens no window.
    const auto ins = parser::FingerprintOf("INSERT INTO plan (a) VALUES (1)");
    const auto ins2 = parser::FingerprintOf("INSERT INTO plan (b) VALUES (1)");
    const auto ins3 = parser::FingerprintOf("INSERT INTO plan (a) VALUES (2)");
    ASSERT_TRUE(ins && ins2 && ins3);
    EXPECT_EQ(ins->plan_id, 0u);
    EXPECT_NE(ins->pattern_id, ins2->pattern_id);
    EXPECT_EQ(ins->pattern_id, ins3->pattern_id);
    EXPECT_NE(ins->arg_hash, ins3->arg_hash);
}

class PlanClauseTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/true, /*cabins=*/nullptr, &*mgr_);
        dispatcher_->set_plan_stats(&stats_);
        dispatcher_->set_join_order(exec::JoinOrder::kFixed);
        Ok("CREATE TABLE models (id int64, name int64) BTREE");
        Ok("CREATE TABLE results (id int64, model_id int64, pnl int64) BTREE");
        Ok("CREATE INDEX results_model ON results (model_id)");
        for (int m = 1; m <= 8; ++m) Ok("INSERT INTO models VALUES (" + std::to_string(m) + ")");
        for (int r = 0; r < 64; ++r) {
            Ok("INSERT INTO results VALUES (" + std::to_string(r + 1) + ", " +
               std::to_string(1 + r % 8) + ", " + std::to_string(r) + ")");
        }
        models_ = OidOf("models");
        results_ = OidOf("results");
        stats_.PublishForTest({{models_, stats::BandOf(8)}, {results_, stats::BandOf(2872)}}, {});
    }
    void TearDown() override { dispatcher_->set_plan_stats(nullptr); }

    DispatchOutcome Do(const std::string& sql) { return dispatcher_->Dispatch(sql); }
    std::string Run(const std::string& sql) { return Do(sql).response; }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }
    std::string Plan(const std::string& sql) { return Run("ANALYZE " + sql); }
    std::vector<std::string> Rows(const std::string& sql) {
        const std::string out = Run(sql);
        EXPECT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        std::vector<std::string> rows;
        std::size_t at = out.find("\\n");
        while (at != std::string::npos) {
            const std::size_t next = out.find("\\n", at + 2);
            rows.push_back(out.substr(at + 2, next == std::string::npos ? next : next - at - 2));
            at = next;
        }
        std::sort(rows.begin(), rows.end());
        return rows;
    }
    catalog::Oid OidOf(const std::string& name) {
        auto oid = boot_->catalog.ResolveRelation("", name, catalog::kNamespacePublic, 0, nullptr);
        EXPECT_TRUE(oid.ok()) << name;
        return oid.ok() ? oid.value() : 0;
    }
    // The `plan_clause=` line of an `ANALYZE` reply.
    static std::string ClauseLine(const std::string& plan) {
        const std::size_t at = plan.find("plan_clause=");
        if (at == std::string::npos) return {};
        const std::size_t end = plan.find("\\n", at);
        return plan.substr(at + 12, end == std::string::npos ? end : end - at - 12);
    }

    static constexpr const char* kJoin =
        "SELECT results.pnl, models.name FROM results JOIN models ON results.model_id = "
        "models.id WHERE results.pnl > 5";

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    stats::PlanStats stats_{1};
    std::optional<CommandDispatcher> dispatcher_;
    catalog::Oid models_ = 0;
    catalog::Oid results_ = 0;
};

TEST_F(PlanClauseTest, TheClauseIsTheFirstSourceAndEveryClauseReturnsTheSameRows) {
    const std::vector<std::string> before = Rows(kJoin);
    ASSERT_EQ(before.size(), 58u);
    // FO-R2: every order, arm class and build a clause can ask for returns
    // the unclaused statement's rows, under every `join_order`.
    for (const char* value : {"fixed", "planned", "written"}) {
        Ok(std::string("SET JOIN_ORDER ") + value);
        for (const char* clause : {
                 " PLAN (ORDER (models, results))",
                 " PLAN (ORDER (results, models))",
                 " PLAN (ORDER (models, results) ACCESS results INDEX results_model)",
                 " PLAN (ORDER (models, results) ACCESS results SCAN BUILD results ON)",
                 " PLAN (ORDER (models, results) ACCESS results SCAN BUILD results OFF)",
                 " PLAN (ORDER (results, models) ACCESS models TUPLE_KEY)",
                 " PLAN (ORDER (results, models) ACCESS models SCAN, results NOT INDEX)",
                 " PLAN (ACCESS results SCAN)",
             }) {
            EXPECT_EQ(Rows(std::string(kJoin) + clause), before) << value << clause;
        }
        const std::string plan = Plan(std::string(kJoin) + " PLAN (ORDER (models, results))");
        EXPECT_NE(plan.find("reordered=1"), std::string::npos) << value << ": " << plan;
        EXPECT_NE(plan.find("planned order=clause\\n"), std::string::npos) << value << ": " << plan;
    }
}

TEST_F(PlanClauseTest, TheClauseOutranksAnAdministratorsPlan) {
    Ok(std::string("CREATE PLAN p FOR ") + kJoin + " VARIANT v ELSE ORDER (models, results)");
    EXPECT_NE(Plan(kJoin).find("planned order=plan plan=p/v"), std::string::npos);
    const std::string plan = Plan(std::string(kJoin) + " PLAN (ORDER (results, models))");
    EXPECT_EQ(plan.find("reordered=1"), std::string::npos) << plan;
    EXPECT_NE(plan.find("planned order=clause\\n"), std::string::npos) << plan;
}

TEST_F(PlanClauseTest, AClauseCapturesNothing) {
    // Under `fixed`, a clause whose order is the other sources' asks them
    // with capture off, so the shape's first unclaused run still captures.
    Ok(std::string(kJoin) + " PLAN (ACCESS results SCAN)");
    EXPECT_NE(Plan(kJoin).find("capture=first"), std::string::npos) << Plan(kJoin);
}

TEST_F(PlanClauseTest, AWrongClauseIsRefusedAtItsByte) {
    const auto expect = [&](const std::string& sql, StatusCode code, std::size_t byte) {
        const DispatchOutcome outcome = Do(sql);
        const std::string& out = outcome.response;
        EXPECT_EQ(outcome.status.code(), code) << sql << " -> " << out;
        EXPECT_NE(out.find("(byte " + std::to_string(byte) + ")"), std::string::npos)
            << sql << " -> " << out;
    };
    const std::string q = "SELECT pnl FROM results WHERE pnl > 60";  // 38 bytes
    expect(q + " PLAN (ACCESS models SCAN)", StatusCode::kInvalidArgument, 52);
    expect(q + " PLAN (ACCESS results INDEX no_such_idx)", StatusCode::kInvalidArgument, 66);
    expect(q + " PLAN (ACCESS results SCAN, results SCAN)", StatusCode::kInvalidArgument, 66);
    expect(q + " PLAN (ORDER (results, results))", StatusCode::kInvalidArgument, 51);
    expect(q + " PLAN (ACCESS results CABIN (no_col))", StatusCode::kInvalidArgument, 67);
    expect("SELECT pnl FROM sys.tables PLAN (ACCESS tables SCAN)", StatusCode::kNotImplemented, 27);
    // FO-R3: nothing stores a clause to apply later.
    EXPECT_EQ(Do("CREATE VIEW v AS SELECT pnl FROM results PLAN (ACCESS results SCAN)")
                  .status.code(),
              StatusCode::kNotImplemented);
    expect(std::string("CREATE PLAN p FOR ") + q + " PLAN (ACCESS results SCAN) VARIANT v ELSE "
           "ORDER (results)",
           StatusCode::kNotImplemented, 57);
    expect("UPDATE results SET pnl = pnl WHERE id = 3 PLAN (ACCESS results CABIN)",
           StatusCode::kInvalidArgument, 55);
    // FO-Q6 (a): a statement the query layer would answer is refused, never
    // run with its clause dropped (FO-R3).
    for (const char* sql : {"SELECT DISTINCT pnl FROM results PLAN (ACCESS results SCAN)",
                            "SELECT pnl FROM results LEFT JOIN models ON results.model_id = "
                            "models.id PLAN (ACCESS results SCAN)",
                            "SELECT pnl + 1 FROM results PLAN (ACCESS results SCAN)"}) {
        EXPECT_EQ(Run(sql).rfind("ERR", 0), 0u) << sql << " -> " << Run(sql);
    }
}

TEST_F(PlanClauseTest, AnUnmetClauseIsDeclinedAndStrictRefusesIt) {
    const std::string q = "SELECT pnl FROM results WHERE pnl > 60";
    const std::vector<std::string> before = Rows(q);
    ASSERT_EQ(before.size(), 3u);
    // No tuple key predicate: the pin leaves the step nothing.
    const std::string declined = q + " PLAN (ACCESS results TUPLE_KEY)";
    EXPECT_EQ(Rows(declined), before);
    const std::string plan = Plan(declined);
    EXPECT_NE(plan.find("clause_declined=1"), std::string::npos) << plan;
    const DispatchOutcome strict = Do(q + " PLAN STRICT (ACCESS results TUPLE_KEY)");
    EXPECT_EQ(strict.status.code(), StatusCode::kPlanUnmet) << strict.response;
    EXPECT_EQ(strict.response.rfind("ERR PLAN_UNMET retryable=0 ", 0), 0u) << strict.response;
    // A write: refused before a row is written.
    const DispatchOutcome write =
        Do("UPDATE results SET pnl = 0 WHERE pnl > 60 PLAN STRICT (ACCESS results TUPLE_KEY)");
    EXPECT_EQ(write.status.code(), StatusCode::kPlanUnmet) << write.response;
    EXPECT_EQ(Rows(q), before);
    // Met, the write runs.
    Ok("UPDATE results SET pnl = pnl WHERE id = 3 PLAN STRICT (ACCESS results TUPLE_KEY)");
    Ok("DELETE FROM results WHERE pnl = 63 PLAN STRICT (ACCESS results SCAN)");
    EXPECT_EQ(Rows(q).size(), 2u);
}

TEST_F(PlanClauseTest, AnalyzePrintsTheClauseThatReproducesThePlan) {
    for (const std::string sql : {std::string(kJoin),
                                  std::string("SELECT pnl FROM results WHERE id = 5"),
                                  std::string("SELECT pnl FROM results WHERE model_id = 3")}) {
        const std::string first = Plan(sql);
        const std::string clause = ClauseLine(first);
        ASSERT_FALSE(clause.empty()) << first;
        // FO-R4: pasted onto the statement, the line is read back, runs, and
        // prints itself.
        const std::string again = Plan(sql + " " + clause);
        EXPECT_EQ(ClauseLine(again), clause) << again;
        EXPECT_NE(again.find("planned order=clause"), std::string::npos) << again;
        EXPECT_EQ(Rows(sql + " " + clause), Rows(sql));
    }
    EXPECT_EQ(ClauseLine(Plan("SELECT pnl FROM results WHERE model_id = 3")),
              "PLAN (ACCESS results INDEX results_model (PROBE))");
}

TEST_F(PlanClauseTest, LevelTwoFormsAreMetByTheirArmAlone) {
    const auto source = [&](const std::string& sql) {
        const std::string plan = Plan(sql);
        if (plan.find("clause_declined=1") != std::string::npos) return std::string("declined");
        if (plan.find("planned order=clause") != std::string::npos) return std::string("ran");
        return plan;
    };
    const std::string point = "SELECT pnl FROM results WHERE id = 5";
    const std::string set = "SELECT pnl FROM results WHERE id IN (3, 5, 9)";
    const std::string range = "SELECT pnl FROM results WHERE id BETWEEN 3 AND 9";
    EXPECT_EQ(source(point + " PLAN (ACCESS results TUPLE_KEY (POINT))"), "ran");
    EXPECT_EQ(source(point + " PLAN (ACCESS results TUPLE_KEY (RANGE))"), "declined");
    EXPECT_EQ(source(set + " PLAN (ACCESS results TUPLE_KEY (SET))"), "ran");
    EXPECT_EQ(source(set + " PLAN (ACCESS results TUPLE_KEY (POINT))"), "declined");
    EXPECT_EQ(source(range + " PLAN (ACCESS results TUPLE_KEY (RANGE))"), "ran");
    const std::string probe = "SELECT pnl FROM results WHERE model_id = 3";
    EXPECT_EQ(source(probe + " PLAN (ACCESS results INDEX results_model (PROBE))"), "ran");
    EXPECT_EQ(source(probe + " PLAN (ACCESS results INDEX (ORDERED))"), "declined");
    const std::string ordered = "SELECT model_id FROM results ORDER BY model_id LIMIT 3";
    EXPECT_EQ(source(ordered + " PLAN (ACCESS results INDEX (ORDERED))"), "ran");
    for (const std::string sql : {point, set, range, probe, ordered}) {
        for (const char* clause : {" PLAN (ACCESS results TUPLE_KEY (POINT))",
                                   " PLAN (ACCESS results TUPLE_KEY (SET))",
                                   " PLAN (ACCESS results TUPLE_KEY (RANGE))",
                                   " PLAN (ACCESS results INDEX (PROBE))",
                                   " PLAN (ACCESS results INDEX (RANGE))",
                                   " PLAN (ACCESS results INDEX (ORDERED))"}) {
            EXPECT_EQ(Rows(sql + clause), Rows(sql)) << sql << clause;  // FO-R2
        }
    }
    EXPECT_EQ(Do(point + " PLAN STRICT (ACCESS results TUPLE_KEY (RANGE))").status.code(),
              StatusCode::kPlanUnmet);
}

TEST_F(PlanClauseTest, AnOrderPrefixFixesTheDriverAndTheRestIsTheEngines) {
    const std::string plan = Plan(std::string(kJoin) + " PLAN (ORDER (models, *))");
    EXPECT_NE(plan.find("reordered=1"), std::string::npos) << plan;
    EXPECT_NE(plan.find("planned order=clause"), std::string::npos) << plan;
    EXPECT_EQ(Rows(std::string(kJoin) + " PLAN (ORDER (results, *))"), Rows(kJoin));
    const DispatchOutcome nobody = Do(std::string(kJoin) + " PLAN (ORDER (nobody, *))");
    EXPECT_EQ(nobody.status.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(nobody.response.find("'nobody', which the statement does not bind"),
              std::string::npos)
        << nobody.response;
}

TEST_F(PlanClauseTest, TrailAndWhatLevelTwoIsNotYetRefuse) {
    // TRAIL ON opts nothing in: with no opted shape it is refused.
    EXPECT_EQ(Do("SELECT pnl FROM results WHERE id = 5 PLAN (TRAIL ON)").status.code(),
              StatusCode::kUnsupported);
    Ok("SELECT pnl FROM results WHERE id = 5 PLAN (TRAIL OFF)");
    EXPECT_EQ(Do("DELETE FROM results WHERE id = 5 PLAN (TRAIL ON)").status.code(),
              StatusCode::kNotImplemented);
    EXPECT_EQ(Do("SELECT pnl FROM results WHERE id = 5 PLAN STRICT (ACCESS results TUPLE_KEY "
                 "(POINT))")
                  .status.code(),
              StatusCode::kOk);
    // A write's arms are its own; a variant's row holds no Level 2 word yet.
    EXPECT_EQ(Do("UPDATE results SET pnl = pnl WHERE id = 3 PLAN (ACCESS results TUPLE_KEY "
                 "(POINT))")
                  .status.code(),
              StatusCode::kNotImplemented);
    EXPECT_EQ(Do(std::string("CREATE PLAN p FOR ") + kJoin +
                 " VARIANT v ELSE ORDER (models, *)")
                  .status.code(),
              StatusCode::kNotImplemented);
    EXPECT_EQ(Do(std::string("CREATE PLAN p FOR ") + kJoin +
                 " VARIANT v ELSE ORDER (models, results) TRAIL OFF")
                  .status.code(),
              StatusCode::kNotImplemented);
    EXPECT_EQ(ParseStatus("SELECT a FROM t PLAN (ACCESS t TUPLE_KEY (HOME))").code(),
              StatusCode::kNotImplemented);
    EXPECT_EQ(ParseStatus("SELECT a FROM t PLAN (ACCESS t NOT INDEX (PROBE))").code(),
              StatusCode::kInvalidArgument);
    EXPECT_EQ(ParseStatus("SELECT a FROM t PLAN (ACCESS t TUPLE_KEY (PROBE))").code(),
              StatusCode::kInvalidArgument);
}

TEST_F(PlanClauseTest, AStoredVariantHoldsLevelTwoAndItsRowReadsBack) {
    const std::string probe = "SELECT pnl FROM results WHERE model_id = 3";
    const std::string created = Run("CREATE PLAN p FOR " + probe +
                                    " VARIANT v ELSE ORDER (results) ACCESS results INDEX "
                                    "results_model (PROBE)");
    ASSERT_EQ(created.rfind("CREATED PLAN", 0), 0u) << created;
    auto rows = exec::ListPlans(boot_->catalog, store_);
    ASSERT_TRUE(rows.ok()) << rows.status().message();
    ASSERT_EQ(rows.value().size(), 1u);
    const exec::ArmPin& pin = rows.value()[0].variants[0].access[0];
    EXPECT_EQ(pin.arm, exec::ArmPin::Arm::kIndex);
    EXPECT_EQ(pin.form, exec::ArmPin::Form::kProbe);
    EXPECT_EQ(pin.name, "results_model");
    EXPECT_NE(Plan(probe).find("planned order=plan plan=p/v"), std::string::npos) << Plan(probe);
    // A form the example cannot meet is no plan for it (CX-R2).
    const DispatchOutcome unmet = Do(
        "CREATE PLAN q FOR SELECT pnl FROM results WHERE id = 4 VARIANT v ELSE ORDER (results) "
        "ACCESS results TUPLE_KEY (RANGE)");
    EXPECT_EQ(unmet.response.rfind("ERR", 0), 0u) << unmet.response;
    // ALTER PLAN replaces a variant with a form too.
    Ok("ALTER PLAN p REPLACE VARIANT v ELSE ORDER (results) ACCESS results INDEX (PROBE)");
}

TEST_F(PlanClauseTest, OneShapeUnderTwoClausesIsTwoStatisticsRows) {
    stats::StatementStats::ResetForTest();
    const std::string q = "SELECT pnl FROM results WHERE model_id = 3";
    Ok(q);
    Ok(q + " PLAN (ACCESS results SCAN)");
    Ok(q + " PLAN (ACCESS results SCAN)");
    Ok(q + " PLAN (ACCESS results INDEX (PROBE))");
    const std::string out = Run(
        "SELECT plan_id, calls, plan_source FROM sys.statement_stats WHERE kind = 'SELECT'");
    // Three rows: the unclaused one (plan_id 0) and one per clause.
    std::size_t rows = 0;
    for (std::size_t at = out.find("\\n"); at != std::string::npos; at = out.find("\\n", at + 2)) {
        ++rows;
    }
    EXPECT_GE(rows, 3u) << out;
    EXPECT_NE(out.find("\\n0,1,"), std::string::npos) << out;
    EXPECT_NE(out.find(",2,clause"), std::string::npos) << out;
    // Each clause's row carries its own clause's hash.
    const auto scan = parser::FingerprintOf(q + " PLAN (ACCESS results SCAN)");
    ASSERT_TRUE(scan.has_value());
    EXPECT_NE(out.find(std::to_string(scan->plan_id) + ",2,clause"),
              std::string::npos)
        << out;
}

TEST_F(PlanClauseTest, AdviceOverAClauseIsPricedAgainstTheClause) {
    const std::string advised = Run(std::string("ADVISE PLAN FOR ") + kJoin +
                                    " PLAN (ORDER (results, models))");
    ASSERT_EQ(advised.rfind("ADVISED PLAN", 0), 0u) << advised;
    EXPECT_NE(advised.find(" in_force=clause "), std::string::npos) << advised;
    // The proposal names the statement without the clause, so it is a
    // CREATE PLAN the engine takes.
    const std::size_t at = advised.find(" plan=");
    ASSERT_NE(at, std::string::npos) << advised;
    const std::string proposal = advised.substr(at + 6);
    EXPECT_EQ(proposal.find("PLAN ("), std::string::npos) << proposal;
    Ok(proposal);
    EXPECT_EQ(Do(std::string("ADVISE PLAN FOR ") + kJoin + " PLAN (ORDER (nobody, models))")
                  .status.code(),
              StatusCode::kInvalidArgument);
}

}  // namespace
}  // namespace kds
