#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "where_constant_null_trees.hpp"

// PLAN-AB-001: `<literal> IS [NOT] NULL` folded out of a SELECT's WHERE - the
// writes' are `where_constant_null_write_test.cpp`'s -
// (instructions/v3.7.0/workorder-plan-ab-001-constant-null-tests-folded.md;
// docs/spec/parser-v2.md I10, §5).
//
// Three things are pinned. The **answer** `[quiet-wrong]`: a folded statement
// returns what the same tree returns with each constant written as a test of
// a column that is never NULL, which nothing folds. The **chain**: what
// `ANALYZE` prints is the hand-reduced statement's. And what a fold must not
// become: a FALSE WHERE that reads as no WHERE, a dropped condition that is
// evaluated, or one whose error is no longer refused.

namespace kds::server {
namespace {

class WhereConstantNullTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        cabins_.emplace();
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/true, &*cabins_);
        // t: ids 1..6, v = 10*id (indexed), n nullable: NULL on 2 and 5.
        Ok("CREATE TABLE t (id int64, v int64, sym varchar, n int64 NULL) BTREE");
        Ok("CREATE INDEX t_by_v ON t (v)");
        Ok("INSERT INTO t VALUES (10, 'a', 1)");
        Ok("INSERT INTO t VALUES (20, 'b', NULL)");
        Ok("INSERT INTO t VALUES (30, 'a', 3)");
        Ok("INSERT INTO t VALUES (40, 'b', 1)");
        Ok("INSERT INTO t VALUES (50, 'a', NULL)");
        Ok("INSERT INTO t VALUES (60, 'c', 6)");
        Ok("CREATE TABLE u (id int64, w int64) BTREE");
        for (int i = 1; i <= 4; ++i) Ok("INSERT INTO u VALUES (" + std::to_string(i) + ")");
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    void Ok(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    std::string Ids(const std::string& where) { return Run("SELECT id FROM t WHERE " + where); }

    // What `ANALYZE` says of a statement, less the line holding its
    // fingerprints: the counters, the plan and the per-step lines.
    std::string Analyzed(const std::string& sql) {
        std::string out = Run("ANALYZE " + sql);
        EXPECT_EQ(out.rfind("analyze ", 0), 0u) << sql << " -> " << out;
        const std::size_t at = out.find(" pattern_id=");
        return at == std::string::npos ? out : out.erase(at, out.find("\\n", at) - at);
    }
    void SameChain(const std::string& folded, const std::string& reduced) {
        EXPECT_EQ(Analyzed(folded), Analyzed(reduced)) << folded;
        EXPECT_EQ(Run(folded), Run(reduced)) << folded;
    }
    // Refused, naming `token`'s byte in the statement.
    void RefusedAt(const std::string& sql, const std::string& token) {
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find("byte " + std::to_string(sql.find(token))), std::string::npos)
            << sql << " -> " << reply;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<CommandDispatcher> dispatcher_;
};

// ---- The grammar ----------------------------------------------------------

parser::SelectStmt Folded(const std::string& where) {
    const std::string sql = "SELECT id FROM t WHERE " + where;
    parser::Parser parser(sql);
    parser.AdmitConstantNullTests();
    auto parsed = parser.Parse();
    EXPECT_TRUE(parsed.ok()) << where << ": " << parsed.status().message();
    if (!parsed.ok()) return {};
    EXPECT_FALSE(parser.null_tests().empty());
    return std::get<parser::SelectStmt>(parsed.value());
}

TEST(ConstantNullTestParse, OnlyACallerThatAsksGetsTheForm) {
    for (const char* sql : {"SELECT id FROM t WHERE NULL IS NULL",
                            "DELETE FROM t WHERE 5 IS NULL",
                            "UPDATE t SET v = 1 WHERE 5 IS NOT NULL"}) {
        EXPECT_FALSE(parser::Parse(sql).ok()) << sql;
    }
}

TEST(ConstantNullTestParse, AWriteFoldsAndMovesWhatItDroppedUnderItsExists) {
    const auto remove = [](const std::string& sql) {
        parser::Parser parser(sql);
        parser.AdmitConstantNullTests();
        auto parsed = parser.Parse();
        EXPECT_TRUE(parsed.ok()) << sql << ": " << parsed.status().message();
        return parsed.ok() ? std::get<parser::DeleteStmt>(parsed.value()) : parser::DeleteStmt{};
    };
    const parser::DeleteStmt never = remove("DELETE FROM t WHERE 7 IS NULL AND v = 1");
    EXPECT_TRUE(parser::IsFalse(never.where));
    EXPECT_EQ(never.where_dropped.size(), 1u);

    const parser::DeleteStmt joined =
        remove("DELETE FROM t USING u WHERE (NULL IS NULL OR u.w = 1) AND u.id = t.id");
    ASSERT_EQ(joined.where.size(), 1u);
    EXPECT_TRUE(joined.where_dropped.empty());
    EXPECT_EQ(joined.where[0].subquery->where.size(), 1u);
    EXPECT_EQ(joined.where[0].subquery->where_dropped.size(), 1u);

    // A FALSE one is the statement's own, and the EXISTS is what it dropped.
    const parser::DeleteStmt none = remove("DELETE FROM t USING u WHERE 7 IS NULL AND u.w = 1");
    ASSERT_EQ(none.where.size(), 1u);
    EXPECT_TRUE(parser::IsFalse(none.where));
    ASSERT_EQ(none.where_dropped.size(), 1u);
    EXPECT_EQ(none.where_dropped[0].subquery->where_dropped.size(), 1u);
}

TEST(ConstantNullTestParse, ANestedBlockFoldsItsOwnWhere) {
    const parser::SelectStmt stmt =
        Folded("EXISTS (SELECT id FROM u WHERE 5 IS NULL AND w = 1) AND v = 2");
    ASSERT_EQ(stmt.where.size(), 2u);
    EXPECT_TRUE(stmt.where_dropped.empty());
    EXPECT_TRUE(parser::IsFalse(stmt.where[0].subquery->where));
    EXPECT_EQ(stmt.where[0].subquery->where_dropped.size(), 1u);
}

TEST(ConstantNullTestParse, FalseIsAConjunctAndTrueIsNone) {
    const parser::SelectStmt never = Folded("7 IS NULL AND v = 1 AND n = 2");
    ASSERT_EQ(never.where.size(), 1u);  // an empty list would be every row
    EXPECT_EQ(never.where[0].kind, parser::PredicateKind::kFalse);
    EXPECT_EQ(never.where_dropped.size(), 2u);

    const parser::SelectStmt always = Folded("NULL IS NULL OR v = 1");
    EXPECT_TRUE(always.where.empty());
    EXPECT_EQ(always.where_dropped.size(), 1u);
}

TEST(ConstantNullTestParse, WhatRemainsIsFlat) {
    const parser::SelectStmt keyed = Folded("(5 IS NULL OR v = 5) AND n = 2");
    ASSERT_EQ(keyed.where.size(), 2u);
    EXPECT_EQ(keyed.where[0].kind, parser::PredicateKind::kCompareValue);
    EXPECT_EQ(keyed.where[0].col.name, "v");
    EXPECT_TRUE(keyed.where_dropped.empty());
    // A conjunction freed from its group is flat conjuncts.
    EXPECT_EQ(Folded("5 IS NULL OR (v = 5 AND n = 2)").where.size(), 2u);
    // Two open branches stay one boolean conjunct.
    EXPECT_EQ(Folded("5 IS NULL OR v = 5 OR n = 2").where.size(), 1u);
}

TEST(ConstantNullTestParse, TheSizeCapCountsTheWrittenTree) {
    std::string where = "NULL IS NULL";
    for (int i = 0; i < 4096; ++i) where += " OR v = 1";
    const std::string sql = "SELECT id FROM t WHERE " + where;
    parser::Parser parser(sql);
    parser.AdmitConstantNullTests();
    EXPECT_EQ(parser.Parse().status().code(), StatusCode::kUnsupported);
}

// ---- The answer -----------------------------------------------------------

TEST_F(WhereConstantNullTest, AnOptionalFilterUnderEachTruth) {
    EXPECT_EQ(Ids("(NULL IS NULL OR v = NULL) AND id < 3"), "id\\n1\\n2");
    EXPECT_EQ(Ids("(30 IS NULL OR v = 30) AND id < 5"), "id\\n3");
    EXPECT_EQ(Ids("NULL IS NULL AND v = 20"), "id\\n2");
    EXPECT_EQ(Ids("7 IS NULL AND v = 20"), "id");
    EXPECT_EQ(Ids("'x' IS NOT NULL AND v = 20"), "id\\n2");
    EXPECT_EQ(Ids("1.5 IS NOT NULL AND v = 20"), "id\\n2");
    EXPECT_EQ(Ids("-5 IS NULL OR v = 20"), "id\\n2");
    EXPECT_EQ(Ids("NULL IS NULL"), Run("SELECT id FROM t"));
}

// H1 for a SELECT and its sub-blocks.
TEST_F(WhereConstantNullTest, ARandomTreeAnswersAsItsUnfoldedTwin) {
    TwinWhereTrees trees(20261217);
    int rows = 0;
    int none = 0;
    for (int i = 0; i < 1500; ++i) {
        const TwinWhere p = trees.Tree();
        const std::string answer = Ids(p.folded + " ORDER BY id");
        ASSERT_EQ(answer, Ids(p.twin + " ORDER BY id")) << p.folded;
        ASSERT_NE(answer.rfind("ERR", 0), 0u) << p.folded << " -> " << answer;
        (answer == "id" ? none : rows)++;
    }
    EXPECT_GT(rows, 200);
    EXPECT_GT(none, 200);
}

// ---- The chain (H2) -------------------------------------------------------

TEST_F(WhereConstantNullTest, TheChainIsTheStatementWrittenWithoutIt) {
    SameChain("SELECT id FROM t WHERE (20 IS NULL OR v = 20)", "SELECT id FROM t WHERE v = 20");
    SameChain("SELECT id FROM t WHERE (NULL IS NULL OR v = 9) AND id = 3",
              "SELECT id FROM t WHERE id = 3");
    SameChain("SELECT t.id FROM t JOIN u ON t.id = u.id WHERE t.v = 20 AND NULL IS NULL",
              "SELECT t.id FROM t JOIN u ON t.id = u.id WHERE t.v = 20");
    SameChain("SELECT id FROM t WHERE v = 20 AND NULL IS NULL ORDER BY id LIMIT 1",
              "SELECT id FROM t WHERE v = 20 ORDER BY id LIMIT 1");
    SameChain("SELECT id FROM t WHERE EXISTS "
              "(SELECT id FROM u WHERE (NULL IS NULL OR w = 3) AND u.id = t.id)",
              "SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE u.id = t.id)");
    // A dropped subquery takes no step id and orders no join.
    SameChain("SELECT t.id FROM t JOIN u ON t.id = u.id "
              "WHERE (NULL IS NULL OR t.id IN (SELECT id FROM u)) AND t.v > 10",
              "SELECT t.id FROM t JOIN u ON t.id = u.id WHERE t.v > 10");
}

TEST_F(WhereConstantNullTest, ADroppedConditionSelectsNoPredicateCabin) {
    Ok("CREATE CABIN ON t (sym = 'a')");
    const std::string cabined = Analyzed("SELECT id FROM t WHERE sym = 'a'");
    ASSERT_NE(cabined.find("CabinProbe"), std::string::npos) << cabined;
    const std::string sql = "SELECT id FROM t WHERE n = 1 AND (NULL IS NULL OR sym = 'a')";
    EXPECT_EQ(Analyzed(sql).find("CabinProbe"), std::string::npos);
    EXPECT_EQ(Run(sql), "id\\n1\\n4");
    EXPECT_EQ(Run(sql), "id\\n1\\n4");
}

// ---- A FALSE WHERE (R5) ---------------------------------------------------

TEST_F(WhereConstantNullTest, FalseReadsNothingAndAnswersAsAStatement) {
    const std::string access = Run("SELECT * FROM sys.access_stats");
    EXPECT_EQ(Run("SELECT * FROM t WHERE 7 IS NULL"), "id,v,sym,n");
    EXPECT_EQ(Run("SELECT t.id FROM t JOIN u ON t.id = u.id WHERE 7 IS NULL"), "t.id");
    // A run that opened nothing records no access (the twins below do).
    EXPECT_EQ(Run("SELECT * FROM sys.access_stats"), access);
    EXPECT_EQ(Run("SELECT COUNT(*) FROM t WHERE 7 IS NULL"),
              Run("SELECT COUNT(*) FROM t WHERE id IS NULL"));
    EXPECT_EQ(Run("SELECT SUM(v), MAX(v) FROM t WHERE 7 IS NULL"),
              Run("SELECT SUM(v), MAX(v) FROM t WHERE id IS NULL"));
    EXPECT_EQ(Run("SELECT sym, COUNT(*) FROM t WHERE 7 IS NULL GROUP BY sym"), "sym,count(*)");
    EXPECT_EQ(Run("SELECT id FROM t WHERE 7 IS NULL ORDER BY v DESC LIMIT 2"), "id");
    EXPECT_EQ(Run("SELECT t.id FROM t JOIN u ON t.id = u.id WHERE 7 IS NULL AND t.v = 1"), "t.id");
    const std::string plan = Analyzed("SELECT t.id FROM t JOIN u ON t.id = u.id WHERE 7 IS NULL");
    EXPECT_NE(plan.find("rows=0"), std::string::npos) << plan;
    EXPECT_NE(plan.find("examined=0 pages=0 opens=0"), std::string::npos) << plan;
    EXPECT_NE(plan.find("reads_nothing=1"), std::string::npos) << plan;
}

TEST_F(WhereConstantNullTest, AFalseStatementStillRefusesWhatItNames) {
    RefusedAt("SELECT id FROM nosuch WHERE 7 IS NULL", "nosuch");
    RefusedAt("SELECT nosuch FROM t WHERE 7 IS NULL", "nosuch");
}

// ---- What a dropped branch may not hide, and what goes with it ------------

TEST_F(WhereConstantNullTest, ADroppedBranchIsStillChecked) {
    RefusedAt("SELECT id FROM t WHERE NULL IS NULL OR nosuch = 1", "nosuch");
    RefusedAt("SELECT id FROM t WHERE 7 IS NULL AND nosuch = 1", "nosuch");
    RefusedAt("SELECT id FROM t WHERE NULL IS NULL OR v = 'abc'", "'abc'");
    RefusedAt("SELECT id FROM t WHERE NULL IS NULL OR id IN (SELECT id FROM nosuch)", "nosuch");
    RefusedAt("SELECT id FROM t WHERE NULL IS NULL OR id = 1 AND NOT (v = 1 OR nosuch = 1)",
              "nosuch");
}

TEST_F(WhereConstantNullTest, ADroppedBranchIsNotEvaluated) {
    // A scalar subquery of four rows is a row's error, and no row asks it
    // (Q4), whichever side of the test it is written on.
    EXPECT_EQ(Ids("NULL IS NULL OR id = (SELECT id FROM u)"), Run("SELECT id FROM t"));
    EXPECT_EQ(Ids("id = (SELECT id FROM u) OR NULL IS NULL"), Run("SELECT id FROM t"));
}

// A sub-block that is FALSE answers as one that met no row, under each form,
// and its relation is not opened.
TEST_F(WhereConstantNullTest, AFalseSubBlockReadsNothing) {
    EXPECT_EQ(Ids("EXISTS (SELECT id FROM u WHERE 5 IS NULL)"), "id");
    EXPECT_EQ(Ids("NOT EXISTS (SELECT id FROM u WHERE 5 IS NULL)"), Run("SELECT id FROM t"));
    EXPECT_EQ(Ids("n IN (SELECT id FROM u WHERE 5 IS NULL)"), "id");
    EXPECT_EQ(Ids("n NOT IN (SELECT id FROM u WHERE 5 IS NULL)"), Run("SELECT id FROM t"));
    EXPECT_EQ(Ids("id = (SELECT id FROM u WHERE 5 IS NULL)"), "id");
    const std::string plan =
        Analyzed("SELECT id FROM t WHERE NOT EXISTS (SELECT id FROM u WHERE 5 IS NULL)");
    EXPECT_NE(plan.find("NOT EXISTS [uncorrelated] reads_nothing=1"), std::string::npos) << plan;
    // `t`'s six rows alone were examined.
    EXPECT_NE(plan.find("rows=6"), std::string::npos) << plan;
    EXPECT_NE(plan.find("step 1 Scan u opens=0 examined=0"), std::string::npos) << plan;
    // A name in a dropped condition of it is still resolved, outward too.
    RefusedAt("SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE 5 IS NULL AND nosuch = 1)",
              "nosuch");
    RefusedAt("SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE 5 IS NULL AND t.nope = 1)",
              "t.nope");
}

// ---- The statements that take it elsewhere --------------------------------

TEST_F(WhereConstantNullTest, WhatTheNativeCompileDeclinesTheLayerStillAnswers) {
    EXPECT_EQ(Run("SELECT sym FROM t WHERE NULL IS NULL GROUP BY sym HAVING COUNT(*) > 2"),
              "sym\\na");
}

// A view of the catalog reads its own conjuncts, by kind: refused whole
// before the fold, answered now.
TEST_F(WhereConstantNullTest, OverACatalogView) {
    EXPECT_EQ(Run("SELECT name FROM sys.tables WHERE (NULL IS NULL OR oid = 1) AND name = 't'"),
              "name\\nt");
    EXPECT_EQ(Run("SELECT name FROM sys.tables WHERE (5 IS NULL OR name = 't')"), "name\\nt");
    EXPECT_EQ(Run("SELECT name FROM sys.tables WHERE 7 IS NULL"), "name");
    EXPECT_EQ(Run("SELECT name FROM sys.tables WHERE 7 IS NULL AND name = 't'"), "name");
    RefusedAt("SELECT name FROM sys.tables WHERE NULL IS NULL OR nosuch = 1", "nosuch");
    RefusedAt("SELECT name FROM sys.tables WHERE 7 IS NULL AND name = 5", "5");
    // A view read one key at a time: its key counts where the WHERE is FALSE,
    // and not where the fold took it out of a true one.
    EXPECT_EQ(Run("SELECT name FROM sys.columns WHERE 7 IS NULL AND rel_name = 't'"), "name");
    const std::string page = "page_id = " + std::to_string(kFirstUserPageId);
    EXPECT_NE(Run("SELECT slot FROM sys.page_slots WHERE " + page), "slot");
    EXPECT_EQ(Run("SELECT slot FROM sys.page_slots WHERE 7 IS NULL AND " + page), "slot");
    RefusedAt("SELECT slot FROM sys.page_slots WHERE NULL IS NULL OR " + page, "sys.page_slots");
}

TEST_F(WhereConstantNullTest, ThroughAView) {
    Ok("CREATE VIEW big AS SELECT id, v FROM t WHERE v > 20");
    EXPECT_EQ(Run("SELECT id FROM big WHERE (NULL IS NULL OR v = 1) AND id < 5"), "id\\n3\\n4");
    EXPECT_EQ(Run("SELECT id FROM big WHERE (40 IS NULL OR v = 40)"), "id\\n4");
    EXPECT_EQ(Run("SELECT id FROM big WHERE 7 IS NULL"), "id");
    // A name only the base relation has is not the view's, dropped or not.
    EXPECT_EQ(Run("SELECT id FROM big WHERE NULL IS NULL OR sym = 'a'").rfind("ERR", 0), 0u);
}

TEST_F(WhereConstantNullTest, AViewsBodyFoldsAndIsAbsorbed) {
    const auto absorbable = [&](const std::string& name) {
        return Run("SELECT absorbable FROM sys.views WHERE name = '" + name + "'");
    };
    Ok("CREATE VIEW none AS SELECT id, v FROM t WHERE 7 IS NULL AND n = 1");
    Ok("CREATE VIEW some AS SELECT id, v FROM t WHERE (NULL IS NULL OR sym = 'a') AND v > 20");
    Ok("CREATE VIEW over AS SELECT id FROM some WHERE (40 IS NULL OR v = 40)");
    for (const char* name : {"none", "some", "over"}) {
        EXPECT_EQ(absorbable(name), "absorbable\\n1") << name;
    }
    EXPECT_EQ(Run("SELECT id FROM none"), "id");
    EXPECT_EQ(Run("SELECT id FROM none WHERE v = 10"), "id");
    EXPECT_EQ(Run("SELECT COUNT(*) FROM none"), "count(*)\\n0");
    EXPECT_EQ(Run("SELECT t.id FROM t JOIN none ON none.id = t.id"), "t.id");
    EXPECT_NE(Analyzed("SELECT id FROM none WHERE v = 10").find("reads_nothing=1"),
              std::string::npos);
    EXPECT_EQ(Run("SELECT id FROM some WHERE id < 5"), "id\\n3\\n4");
    EXPECT_EQ(Run("SELECT id FROM over"), "id\\n4");
    EXPECT_EQ(Run("SELECT id FROM t WHERE id IN (SELECT id FROM none)"), "id");
    EXPECT_EQ(Run("SELECT id FROM t WHERE id NOT IN (SELECT id FROM none)"),
              Run("SELECT id FROM t"));
    // What the body dropped is still what the view reads.
    EXPECT_EQ(Run("ALTER TABLE t DROP COLUMN n").rfind("ERR", 0), 0u);
    EXPECT_EQ(Run("CREATE VIEW bad AS SELECT id FROM t WHERE NULL IS NULL OR nosuch = 1")
                  .rfind("ERR", 0),
              0u);
}

// ---- Plans and trails -----------------------------------------------------

TEST_F(WhereConstantNullTest, APlanAndATrailAreForAWhereThatReads) {
    const std::string folded = "SELECT id FROM t WHERE NULL IS NULL AND v = 20";
    const std::string never = "SELECT id FROM t WHERE 7 IS NULL AND v = 20";
    Ok("CREATE PLAN p FOR " + folded + " VARIANT only ELSE ORDER (t) ACCESS t SCAN");
    EXPECT_EQ(Run(folded), "id\\n2");
    EXPECT_NE(Analyzed(folded).find("plan=p/only"), std::string::npos) << Analyzed(folded);
    // The shape of a value is another, and no plan is made for it.
    EXPECT_EQ(Analyzed(never).find("plan=p/only"), std::string::npos);
    const std::string tail = " VARIANT only ELSE ORDER (t) ACCESS t SCAN";
    RefusedAt("CREATE PLAN q FOR " + never + tail, "SELECT");
    RefusedAt("CREATE PLAN q FOR DELETE FROM t WHERE 7 IS NULL" + tail, "DELETE");
    Ok("CREATE PLAN w FOR DELETE FROM t WHERE NULL IS NULL AND v = 999" + tail);
    EXPECT_EQ(Run("DELETE FROM t WHERE NULL IS NULL AND v = 999"), "DELETED 0");
    RefusedAt("ADVISE PLAN FOR SELECT t.id FROM t JOIN u ON t.id = u.id WHERE 7 IS NULL",
              "SELECT");
    const std::string keyed = "SELECT v FROM t WHERE (NULL IS NULL OR n = 1) AND id = 2";
    Ok("WAYSTONE ON " + keyed);
    EXPECT_EQ(Run(keyed), "v\\n20");
    EXPECT_EQ(Run(keyed), "v\\n20");
    Ok("WAYSTONE OFF " + keyed);
    RefusedAt("WAYSTONE ON SELECT v FROM t WHERE 7 IS NULL AND id = 2", "SELECT");
}

}  // namespace
}  // namespace kds::server
