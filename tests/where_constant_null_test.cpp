#include <gtest/gtest.h>

#include <optional>
#include <random>
#include <string>
#include <variant>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"

// PLAN-AB-001-S1: `<literal> IS [NOT] NULL` folded out of a SELECT's WHERE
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
    EXPECT_TRUE(parser.folded_null_test());
    return std::get<parser::SelectStmt>(parsed.value());
}

TEST(ConstantNullTestParse, OnlyACallerThatAsksGetsTheForm) {
    for (const char* sql : {"SELECT id FROM t WHERE NULL IS NULL",
                            "DELETE FROM t WHERE 5 IS NULL",
                            "UPDATE t SET v = 1 WHERE 5 IS NOT NULL"}) {
        EXPECT_FALSE(parser::Parse(sql).ok()) << sql;
    }
    // A write that asks is refused too, never handed on with an empty list.
    parser::Parser del("DELETE FROM t WHERE NULL IS NULL");
    del.AdmitConstantNullTests();
    EXPECT_EQ(del.Parse().status().code(), StatusCode::kNotImplemented);
    // Nor a nested block: its readers come with S2.
    parser::Parser nested("SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE 5 IS NULL)");
    nested.AdmitConstantNullTests();
    EXPECT_FALSE(nested.Parse().ok());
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

// H1 for a SELECT: random trees, each constant against a test of `id`, which
// is never NULL and which nothing folds.
TEST_F(WhereConstantNullTest, ARandomTreeAnswersAsItsUnfoldedTwin) {
    std::mt19937 rng(20261217);
    const auto pick = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    const char* const kOpen[] = {"v = 20",        "n = 1",          "n IS NULL",
                                 "sym = 'a'",     "id IN (1, 5)",   "v BETWEEN 20 AND 40",
                                 "sym LIKE 'b%'", "n NOT IN (1, 3)", "NOT n = 3",
                                 "EXISTS (SELECT id FROM u WHERE u.id = t.id)"};
    struct Pair {
        std::string folded;
        std::string twin;
    };
    const auto tree = [&](auto&& self, int depth) -> Pair {
        const int shape = depth == 0 ? pick(2) : pick(6);
        if (shape == 0) {
            const bool truth = pick(2) == 0;
            const char* const t[] = {"NULL IS NULL", "7 IS NOT NULL"};
            const char* const f[] = {"NULL IS NOT NULL", "'s' IS NULL"};
            return {truth ? t[pick(2)] : f[pick(2)], truth ? "id IS NOT NULL" : "id IS NULL"};
        }
        if (shape == 1) {
            const std::string leaf = kOpen[pick(10)];
            return {leaf, leaf};
        }
        if (shape == 2) {
            Pair x = self(self, depth - 1);
            return {"NOT (" + x.folded + ")", "NOT (" + x.twin + ")"};
        }
        const std::string word = shape == 3 ? " AND " : shape == 4 ? " OR " : pick(2) ? " AND " : " OR ";
        Pair out = self(self, depth - 1);
        out = {"(" + out.folded + ")", "(" + out.twin + ")"};
        for (int i = 1 + pick(2); i > 0; --i) {
            Pair x = self(self, depth - 1);
            out.folded += word + "(" + x.folded + ")";
            out.twin += word + "(" + x.twin + ")";
        }
        return out;
    };
    int rows = 0;
    int none = 0;
    for (int i = 0; i < 1500; ++i) {
        const Pair p = tree(tree, 3);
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

// ---- The statements that take it elsewhere, or not yet --------------------

TEST_F(WhereConstantNullTest, AWriteAndALockingReadAreRefusedAndWriteNothing) {
    EXPECT_EQ(Run("DELETE FROM t WHERE 7 IS NULL").rfind("ERR", 0), 0u);
    EXPECT_EQ(Run("DELETE FROM t WHERE NULL IS NULL").rfind("ERR", 0), 0u);
    EXPECT_EQ(Run("UPDATE t SET v = 0 WHERE 7 IS NULL").rfind("ERR", 0), 0u);
    RefusedAt("SELECT id FROM t WHERE 7 IS NULL FOR UPDATE", "7");
    EXPECT_EQ(Run("SELECT COUNT(*) FROM t WHERE v > 0"), "count(*)\\n6");
}

TEST_F(WhereConstantNullTest, WhatTheNativeCompileDeclinesTheLayerStillAnswers) {
    EXPECT_EQ(Run("SELECT sym FROM t WHERE NULL IS NULL GROUP BY sym HAVING COUNT(*) > 2"),
              "sym\\na");
    EXPECT_EQ(Ids("EXISTS (SELECT id FROM u WHERE 5 IS NULL)"), "id");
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
    // A body is read by a parse that does not fold: the layer's, as before.
    Ok("CREATE VIEW none AS SELECT id FROM t WHERE 7 IS NULL");
    EXPECT_EQ(Run("SELECT id FROM none"), "id");
}

}  // namespace
}  // namespace kds::server
