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
             // `CAP`'s bound is the plan's own integer, 1 or more, and an
             // index pin's alone (PLAN-AG-001).
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP 0)", StatusCode::kInvalidArgument,
              "(byte 43)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP -4)", StatusCode::kInvalidArgument,
              "(byte 43)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP 4294967296)",
              StatusCode::kInvalidArgument, "(byte 43)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP 1.5)", StatusCode::kInvalidArgument,
              "(byte 43)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP '5')", StatusCode::kInvalidArgument,
              "(byte 43)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX CAP ?)", StatusCode::kInvalidArgument,
              "(byte 41)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP)", StatusCode::kInvalidArgument,
              "(byte 39)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP 5 (PROBE))",
              StatusCode::kInvalidArgument, "(byte 45)"},
             {"SELECT a FROM t PLAN (ACCESS t INDEX i CAP 5 CAP 6)",
              StatusCode::kInvalidArgument, "(byte 45)"},
             {"SELECT a FROM t PLAN (ACCESS t SCAN CAP 5)", StatusCode::kInvalidArgument,
              "(byte 36)"},
             {"SELECT a FROM t PLAN (ACCESS t TUPLE_KEY (RANGE) CAP 5)",
              StatusCode::kInvalidArgument, "(byte 49)"},
             {"SELECT a FROM t PLAN (ACCESS t NOT INDEX CAP 5)", StatusCode::kInvalidArgument,
              "(byte 41)"},
             {"SELECT a FROM t PLAN (ACCESS t TUPLE_KEY (SKIP))", StatusCode::kInvalidArgument,
              "(byte 42)"},
             {"SELECT a FROM t PLAN (ACCESS t NOT INDEX (SKIP))", StatusCode::kInvalidArgument,
              "(byte 41)"},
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

// PLAN-AG-001-Q4: `CAP`'s integer is the plan's own. It is folded into
// `plan_id`, or two bounds would be one row of `sys.statement_stats`, and is
// counted by none of the readers of a statement's arguments.
TEST(PlanClauseFingerprintTest, ACapIsThePlansAndNoArgument) {
    const std::string bare = "SELECT a FROM t WHERE a = 5 AND b = 'x' LIMIT 3";
    const auto capped = [&](const char* n) { return bare + " PLAN (ACCESS t INDEX i CAP " + n + ")"; };
    const auto none = parser::FingerprintOf(bare);
    const auto small = parser::FingerprintOf(capped("500"));
    const auto large = parser::FingerprintOf(capped("5000"));
    ASSERT_TRUE(none && small && large);
    EXPECT_NE(small->plan_id, large->plan_id);
    for (const auto* fp : {&*small, &*large}) {
        EXPECT_EQ(fp->pattern_id, none->pattern_id);
        EXPECT_EQ(fp->fetch_id, none->fetch_id);
        EXPECT_EQ(fp->arg_hash, none->arg_hash);
        EXPECT_EQ(fp->literal_count, none->literal_count);
    }
    EXPECT_TRUE(parser::ArgumentsOf(capped("500")).size() == 3u);
    const std::string text = capped("500");
    parser::Parser collecting(text);
    collecting.CollectArguments();
    ASSERT_TRUE(collecting.Parse().ok());
    ASSERT_NE(collecting.arguments(), nullptr);
    EXPECT_EQ(collecting.arguments()->size(), 3u);
    EXPECT_EQ(parser::ShapeText(capped("500")),
              "SELECT a FROM t WHERE a = ? AND b = ? LIMIT ? PLAN (ACCESS t INDEX i CAP 500)");
    // A write's clause stands before its RETURNING; what follows still counts.
    const std::string write = "UPDATE t SET a = 1 WHERE a = 5 PLAN (ACCESS t INDEX CAP 9)";
    EXPECT_EQ(parser::ArgumentsOf(write).size(), 2u);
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

// PLAN-AG-001's `CAP`: where a step takes it, what the reply says of it, and
// that a fall to the walk is the plan and no decline (R7).
TEST_F(PlanClauseTest, ACapIsTakenByTheDrivingIndexStepAndAFallIsNoDecline) {
    const std::string q = "SELECT pnl FROM results WHERE model_id = 3";  // 8 rows of 64
    const auto with = [&](const std::string& clause) { return q + " PLAN " + clause; };
    const std::string held = Plan(with("STRICT (ACCESS results INDEX results_model CAP 8)"));
    EXPECT_NE(held.find(" cap=8"), std::string::npos) << held;
    EXPECT_EQ(held.find("cap_declined"), std::string::npos) << held;
    EXPECT_EQ(ClauseLine(held), "PLAN (ACCESS results INDEX results_model (PROBE) CAP 8)");
    const std::string fell = Plan(with("STRICT (ACCESS results INDEX results_model CAP 7)"));
    EXPECT_NE(fell.find("cap_declined=1"), std::string::npos) << fell;
    EXPECT_NE(fell.find("planned order=clause\\n"), std::string::npos) << fell;
    EXPECT_EQ(fell.find("clause_declined"), std::string::npos) << fell;
    EXPECT_NE(fell.find("examined=64 "), std::string::npos) << fell;
    // The printed clause asks for the same plan.
    const std::string again = Plan(q + " " + ClauseLine(fell));
    EXPECT_EQ(ClauseLine(again), ClauseLine(fell));
    for (const char* n : {"1", "7", "8", "4294967295"}) {
        EXPECT_EQ(Rows(with("(ACCESS results INDEX CAP " + std::string(n) + ")")), Rows(q)) << n;
    }

    // Unmet: an inner step, a step that stops as it reads, an index union.
    const auto unmet = [&](const std::string& sql, const std::string& clause) {
        EXPECT_EQ(Do(sql + " PLAN STRICT " + clause).status.code(), StatusCode::kPlanUnmet)
            << sql << clause;
        const std::string plan = Plan(sql + " PLAN " + clause);
        EXPECT_NE(plan.find("clause_declined=1"), std::string::npos) << plan;
        EXPECT_EQ(plan.find(" cap="), std::string::npos) << plan;
        EXPECT_EQ(Rows(sql + " PLAN " + clause), Rows(sql)) << sql << clause;
    };
    const std::string join =
        "SELECT results.pnl FROM models JOIN results ON results.model_id = models.id "
        "WHERE models.id = 3";
    unmet(join, "(ORDER (models, results) ACCESS results INDEX CAP 5)");
    unmet(q + " LIMIT 2", "(ACCESS results INDEX (ORDERED) CAP 5)");
    unmet("SELECT pnl FROM results WHERE model_id = 3 OR id = 5", "(ACCESS results INDEX CAP 5)");
    // With no form written the step stops as it would, and no bound is read.
    const std::string stops = Plan(q + " LIMIT 2 PLAN STRICT (ACCESS results INDEX CAP 1)");
    EXPECT_NE(stops.find("order=index_asc"), std::string::npos) << stops;
    EXPECT_EQ(stops.find(" cap="), std::string::npos) << stops;
    EXPECT_EQ(ClauseLine(stops), "PLAN (ACCESS results INDEX results_model (ORDERED))");
    // The driving step of a join takes it.
    const std::string driven =
        "SELECT models.name FROM results JOIN models ON results.model_id = models.id "
        "WHERE results.model_id = 3";
    const std::string driving =
        Plan(driven + " PLAN STRICT (ORDER (results, models) ACCESS results INDEX CAP 7)");
    EXPECT_NE(driving.find("cap_declined=1"), std::string::npos) << driving;
    EXPECT_EQ(Rows(driven + " PLAN (ORDER (results, models) ACCESS results INDEX CAP 7)"),
              Rows(driven));

    // A heap's walk is in page order, so under a LIMIT the fall would let out
    // other rows (R1): there it is unmet, a sort beside it or not.
    Ok("CREATE TABLE h (id int64 PRIMARY KEY, w int64, v int64) HEAP");
    Ok("CREATE INDEX h_w ON h (w)");
    for (int i = 1; i <= 10; ++i) {
        Ok("INSERT INTO h (id, w, v) VALUES (" + std::to_string(i) + ", 1, 0)");
    }
    const std::string heap = "SELECT id FROM h WHERE w = 1";
    EXPECT_NE(Plan(heap + " PLAN STRICT (ACCESS h INDEX CAP 3)").find("cap_declined=1"),
              std::string::npos);
    unmet(heap + " LIMIT 2", "(ACCESS h INDEX CAP 3)");
    unmet(heap + " ORDER BY v LIMIT 2", "(ACCESS h INDEX CAP 3)");

    // A write's collection has a bound of its own (Q10).
    const DispatchOutcome write =
        Do("UPDATE results SET pnl = pnl WHERE model_id = 3 PLAN (ACCESS results INDEX CAP 5)");
    EXPECT_EQ(write.status.code(), StatusCode::kNotImplemented) << write.response;
    EXPECT_NE(write.response.find("takes no CAP (byte 75)"), std::string::npos) << write.response;
    EXPECT_EQ(Do("CREATE PLAN w FOR DELETE FROM results WHERE model_id = 3 VARIANT v ELSE ORDER "
                 "(results) ACCESS results INDEX CAP 5")
                  .status.code(),
              StatusCode::kNotImplemented);

    // `cap` names an index anywhere but before a value.
    Ok("CREATE INDEX cap ON results (pnl)");
    const std::string named = Plan("SELECT id FROM results WHERE pnl = 9 PLAN STRICT (ACCESS results "
                                   "INDEX cap CAP 2)");
    EXPECT_EQ(ClauseLine(named), "PLAN (ACCESS results INDEX cap (PROBE) CAP 2)");
    Ok("SELECT id FROM results WHERE pnl = 9 PLAN STRICT (ACCESS results INDEX cap)");
}

// PLAN-AG-001's `SKIP`: where a step takes it, and that nothing else does.
TEST_F(PlanClauseTest, ASkipIsTakenOnlyWhereAPlanAsksAndTheFirstColumnIsOpen) {
    Ok("CREATE INDEX results_both ON results (model_id, pnl)");
    const std::string q = "SELECT id FROM results WHERE pnl = 9";
    EXPECT_EQ(Plan(q).find("skip"), std::string::npos) << Plan(q);
    EXPECT_NE(Plan(q + " PLAN (ACCESS results INDEX)").find("clause_declined=1"), std::string::npos);
    for (const std::string clause :
         {"STRICT (ACCESS results INDEX (SKIP))", "STRICT (ACCESS results INDEX results_both (skip) CAP 9)"}) {
        const std::string plan = Plan(q + " PLAN " + clause);
        EXPECT_NE(plan.find(" skip=col1"), std::string::npos) << plan;
        EXPECT_NE(plan.find(" skip_values=8"), std::string::npos) << plan;
        EXPECT_EQ(plan.find("cap_declined"), std::string::npos) << plan;
        EXPECT_EQ(Rows(q + " PLAN " + clause), Rows(q));
        EXPECT_EQ(ClauseLine(Plan(q + " " + ClauseLine(plan))), ClauseLine(plan));
    }
    EXPECT_EQ(ClauseLine(Plan(q + " PLAN (ACCESS results INDEX (SKIP))")),
              "PLAN (ACCESS results INDEX results_both (SKIP))");
    // An order the index holds, or the tuple key's, keeps its sort beside it.
    const std::string sorted = "SELECT id FROM results WHERE pnl > 9 ORDER BY pnl LIMIT 3";
    Ok("CREATE INDEX results_pnl ON results (pnl)");
    EXPECT_NE(Plan(sorted + " PLAN STRICT (ACCESS results INDEX (SKIP))").find(" skip=col1"),
              std::string::npos);

    const auto unmet = [&](const std::string& sql, const std::string& clause) {
        EXPECT_EQ(Do(sql + " PLAN STRICT " + clause).status.code(), StatusCode::kPlanUnmet)
            << sql << clause;
        EXPECT_NE(Plan(sql + " PLAN " + clause).find("clause_declined=1"), std::string::npos) << sql;
        EXPECT_EQ(Rows(sql + " PLAN " + clause), Rows(sql)) << sql << clause;
    };
    const std::string both = "(ACCESS results INDEX results_both (SKIP))";
    unmet(q + " AND model_id = 2", both);
    unmet(q + " AND model_id IN (2, 3)", both);
    unmet(q + " AND model_id BETWEEN 2 AND 3", both);
    unmet(q + " AND model_id > 2 AND model_id < 4", both);
    unmet("SELECT id FROM results WHERE pnl IN (9, 10)", both);
    unmet("SELECT id FROM results WHERE id = 9", both);
    unmet("SELECT id FROM results", both);
    unmet(q, "(ACCESS results INDEX results_model (SKIP))");  // of one column
    unmet("SELECT results.id FROM models JOIN results ON results.model_id = models.id "
          "WHERE results.pnl = 9",
          "(ORDER (models, results) ACCESS results INDEX results_both (SKIP))");
    // A join's first step takes it.
    const std::string driven = "SELECT results.id, models.name FROM results JOIN models ON "
                               "results.model_id = models.id WHERE results.pnl < 9";
    const std::string first =
        " PLAN STRICT (ORDER (results, models) ACCESS results INDEX results_both (SKIP))";
    EXPECT_NE(Plan(driven + first).find(" skip_values=8"), std::string::npos) << Plan(driven + first);
    EXPECT_EQ(Rows(driven + first), Rows(driven));

    // A heap's walk is in page order: under a LIMIT the fall would let out other
    // rows (R1), whether the pin has a bound of its own or not.
    Ok("CREATE TABLE h (id int64 PRIMARY KEY, a int64, b int64) HEAP");
    Ok("CREATE INDEX h_ab ON h (a, b)");
    for (int i = 1; i <= 10; ++i) {
        Ok("INSERT INTO h (id, a, b) VALUES (" + std::to_string(i) + ", " + std::to_string(i % 3) +
           ", 1)");
    }
    Ok("SELECT id FROM h WHERE b = 1 PLAN STRICT (ACCESS h INDEX (SKIP))");
    unmet("SELECT id FROM h WHERE b = 1 LIMIT 2", "(ACCESS h INDEX (SKIP))");
    unmet("SELECT id FROM h WHERE b = 1 ORDER BY a LIMIT 2", "(ACCESS h INDEX (SKIP) CAP 100)");

    // No write takes a form (Q10), and `ADVISE PLAN` prices none.
    EXPECT_EQ(Do("UPDATE results SET pnl = pnl WHERE pnl = 9 PLAN " + both).status.code(),
              StatusCode::kNotImplemented);
    EXPECT_NE(Run("ADVISE PLAN FOR " + q + " PLAN " + both).rfind("ERR", 0), 0u);
}

// A clause that orders the join itself leaves the plan's `SKIP` where its
// relation is not the first one read: no inner step takes one.
TEST_F(PlanClauseTest, AStoredSkipReadsBackAndIsInheritedByTheFirstStepAlone) {
    Ok("CREATE INDEX results_both ON results (model_id, pnl)");
    const std::string q = "SELECT models.id, results.pnl FROM models JOIN results ON models.id = "
                          "results.model_id WHERE results.pnl < 9";
    Ok("CREATE PLAN p FOR " + q +
       " VARIANT v ELSE ORDER (results, models) ACCESS results INDEX results_both (SKIP)");
    const std::string shown = Run("SELECT variants FROM sys.plans WHERE name = 'p'");
    EXPECT_NE(shown.find("INDEX results_both (SKIP)"), std::string::npos) << shown;
    EXPECT_NE(Plan(q).find(" skip_values=8"), std::string::npos) << Plan(q);
    const std::string inner = Plan(q + " PLAN STRICT (ORDER (models, results))");
    EXPECT_EQ(inner.rfind("ERR", 0), std::string::npos) << inner;
    EXPECT_EQ(inner.find("skip"), std::string::npos) << inner;
    EXPECT_NE(Plan(q + " PLAN STRICT (ORDER (results, models))").find(" skip_values=8"),
              std::string::npos);
}

TEST_F(PlanClauseTest, AStoredCapReadsBackAndRuns) {
    const std::string q = "SELECT pnl FROM results WHERE model_id = 3";
    Ok("CREATE PLAN p FOR " + q + " VARIANT few WHEN ARG(1) = 3 ORDER (results) ACCESS results "
       "INDEX results_model CAP 7 VARIANT v ELSE ORDER (results) ACCESS results INDEX CAP 500");
    auto rows = exec::ListPlans(boot_->catalog, store_);
    ASSERT_TRUE(rows.ok()) << rows.status().message();
    ASSERT_EQ(rows.value().size(), 1u);
    EXPECT_EQ(rows.value()[0].variants[0].access[0].cap, 7u);
    EXPECT_EQ(rows.value()[0].variants[1].access[0].cap, 500u);
    const std::string shown = Run("SELECT variants FROM sys.plans WHERE name = 'p'");
    EXPECT_NE(shown.find("ACCESS results INDEX results_model CAP 7"), std::string::npos) << shown;
    const std::string fell = Plan(q);
    EXPECT_NE(fell.find("planned order=plan plan=p/few\\n"), std::string::npos) << fell;
    EXPECT_NE(fell.find("cap_declined=1"), std::string::npos) << fell;
    const std::string held = Plan("SELECT pnl FROM results WHERE model_id = 4");
    EXPECT_NE(held.find("plan=p/v"), std::string::npos) << held;
    EXPECT_EQ(held.find("cap_declined"), std::string::npos) << held;
    // The fall is the plan: nothing counts it as declined.
    EXPECT_NE(Run("SHOW META").find("join_order,plan_declined,0"), std::string::npos) << Run("SHOW META");
    Ok("ALTER PLAN p REPLACE VARIANT few WHEN ARG(1) = 3 ORDER (results) ACCESS results INDEX "
       "CAP 8");
    EXPECT_EQ(Plan(q).find("cap_declined"), std::string::npos) << Plan(q);
}

// A clause that orders the join itself inherits the plan's pin and not its
// bound where its order does not drive the relation: no inner step takes one.
TEST_F(PlanClauseTest, AnInheritedPinLeavesItsCapWhereItsRelationDoesNotDrive) {
    const std::string q =
        "SELECT models.id, results.pnl FROM models JOIN results ON models.id = results.model_id "
        "WHERE results.model_id = 3";
    Ok("CREATE PLAN p FOR " + q +
       " VARIANT v ELSE ORDER (results, models) ACCESS results INDEX results_model CAP 7");
    const std::string planned = Plan(q);
    EXPECT_NE(planned.find("plan=p/v"), std::string::npos) << planned;
    EXPECT_NE(planned.find("cap_declined=1"), std::string::npos) << planned;
    const std::string inner = Plan(q + " PLAN STRICT (ORDER (models, results))");
    EXPECT_NE(inner.find("results_model"), std::string::npos) << inner;
    EXPECT_EQ(inner.find("CAP"), std::string::npos) << inner;
    EXPECT_EQ(inner.find("cap_declined"), std::string::npos) << inner;
    const std::string driving = Plan(q + " PLAN STRICT (ORDER (results, models))");
    EXPECT_NE(driving.find("cap_declined=1"), std::string::npos) << driving;
}

TEST_F(PlanClauseTest, AStatementsFallsAreCountedByItsPlan) {
    stats::StatementStats::ResetForTest();
    const std::string q = "SELECT pnl FROM results WHERE model_id = 3";
    for (int i = 0; i < 3; ++i) Ok(q + " PLAN (ACCESS results INDEX CAP 7)");
    for (int i = 0; i < 2; ++i) Ok(q + " PLAN (ACCESS results INDEX CAP 9)");
    const auto row = [&](const char* cap) {
        const auto fp = parser::FingerprintOf(q + " PLAN (ACCESS results INDEX CAP " + cap + ")");
        return Rows("SELECT calls, cap_declined FROM sys.statement_stats WHERE plan_id = " +
                    std::to_string(fp->plan_id));
    };
    EXPECT_EQ(row("7"), std::vector<std::string>{"3,3"});
    EXPECT_EQ(row("9"), std::vector<std::string>{"2,0"});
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
