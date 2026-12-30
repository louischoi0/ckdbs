// PLAN-AC-001-S2: a WHERE its values leave no row reads no relation
// (instructions/v3.7.0/workorder-plan-ac-001-a-where-normalised.md part C;
// docs/spec/parser-v2.md §5).
//
// Pinned: the **answer** `[quiet-wrong]`, against a model outside the engine
// (`where_model.hpp`), and that a WHERE is called empty exactly where no value
// passes it; that nothing is opened, locked or recorded then; and that the
// emptiness is one bind's - of no kept chain, no template and no plan.

#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "where_constant_null_trees.hpp"
#include "where_model.hpp"

namespace kds::server {
namespace {

class WhereEmptyTest : public WhereModelTest {
protected:
    static constexpr const char* kOpenedNothing = "examined=0 pages=0 opens=0";

    // The statement is known empty by the conjuncts at `tokens`, and reads
    // nothing.
    void Empty(const std::string& sql, const std::vector<std::string>& tokens) {
        const std::string plan = Analyzed(sql);
        std::string by = " empty=";
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            by += (i == 0 ? "" : ",") + std::to_string(sql.find(tokens[i]));
        }
        // On the statement's own line: a sub-block's says nothing of it.
        const std::size_t at = plan.find("\\nclass=");
        ASSERT_NE(at, std::string::npos) << sql << " -> " << plan;
        const std::string line = plan.substr(at, plan.find("\\n", at + 2) - at);
        EXPECT_TRUE(line.ends_with(by)) << sql << by << " -> " << plan;
        EXPECT_NE(plan.find(kOpenedNothing), std::string::npos) << sql << " -> " << plan;
    }
    void Walked(const std::string& sql) {
        const std::string plan = Analyzed(sql);
        EXPECT_EQ(plan.find("empty="), std::string::npos) << sql << " -> " << plan;
        EXPECT_EQ(plan.find(kOpenedNothing), std::string::npos) << sql << " -> " << plan;
    }
    std::string Ids(const std::string& where) { return Local("SELECT id FROM t WHERE " + where); }
};

// ---- H1 and H4: the answer, and what is read for it -----------------------

TEST_F(WhereEmptyTest, OneColumnsConjunctsAreEmptyExactlyWhereNoValuePasses) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(1234);
        Load(model, placement);
        int empty = 0;
        int some = 0;
        for (int i = 0; i < 2500; ++i) {
            const Model::OneColumn one = model.OnOneColumn("");
            const std::string sql = "SELECT id FROM d WHERE " + one.tree.text;
            ASSERT_EQ(Local(sql + " ORDER BY id"), Model::Ids(one.tree)) << placement << sql;
            const std::string plan = Local("ANALYZE " + sql);
            ASSERT_EQ(plan.find(" empty=") != std::string::npos, one.empty) << sql << plan;
            ASSERT_EQ(plan.find(kOpenedNothing) != std::string::npos, one.empty) << sql << plan;
            (one.empty ? empty : some)++;
        }
        EXPECT_GT(empty, 500);
        EXPECT_GT(some, 500);
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

TEST_F(WhereEmptyTest, OneColumnsConjunctsAnswerInABlockAJoinAViewAndTheLayer) {
    Model model(1235);
    Load(model, "BTREE");
    std::string every = "id";
    for (int r = 1; r <= Model::kRows; ++r) every += "\\n" + std::to_string(r);
    int layered = 0;
    for (int i = 0; i < 400; ++i) {
        const Model::OneColumn x = model.OnOneColumn("x.");
        const std::string want = Model::Ids(x.tree);
        const std::string rows = " FROM d AS x WHERE " + x.tree.text;
        const std::string of = " IN (SELECT id" + rows + ") ORDER BY id";
        ASSERT_EQ(Local("SELECT id FROM d WHERE id" + of), want) << rows;
        const bool none = Model::Count(x.tree) == 0;
        if (none) {
            ASSERT_EQ(Local("SELECT id FROM d WHERE id NOT" + of), every) << rows;
            ASSERT_EQ(Local("SELECT id FROM d WHERE id = (SELECT id" + rows + ")"), "id") << rows;
        }
        ASSERT_EQ(Local("SELECT id FROM d WHERE EXISTS (SELECT id" + rows + ") ORDER BY id"),
                  none ? "id" : every)
            << rows;
        ASSERT_EQ(Local("SELECT id FROM d AS o WHERE EXISTS (SELECT id" + rows +
                        " AND x.id = o.id) ORDER BY id"),
                  want)
            << rows;
        // The conjuncts on the enclosing row.
        ASSERT_EQ(Local("SELECT id FROM d AS x WHERE EXISTS (SELECT id FROM e WHERE e.id > 0 AND " +
                        x.tree.text + ") ORDER BY id"),
                  want)
            << rows;
        ASSERT_EQ(Local("SELECT o.id FROM d AS o JOIN d AS x ON x.id = o.id WHERE " + x.tree.text +
                        " ORDER BY o.id"),
                  "o." + want)
            << rows;
        const std::string layer = Local("SELECT x.id * 1" + rows + " ORDER BY x.id");
        if (layer.rfind("ERR", 0) != 0) {
            ++layered;
            ASSERT_EQ(layer, "x.id * 1" + want.substr(2)) << rows;
        }
        const Model::OneColumn body = model.OnOneColumn("");
        Ok("CREATE VIEW w AS SELECT id FROM d WHERE " + body.tree.text);
        ASSERT_EQ(Local("SELECT id FROM w ORDER BY id"), Model::Ids(body.tree)) << body.tree.text;
        Ok("DROP VIEW w");
    }
    EXPECT_GT(layered, 150);
}

TEST_F(WhereEmptyTest, OneColumnsConjunctsWriteAndLockTheModelsRows) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(1236);
        Load(model, placement);
        for (int i = 0; i < 400; ++i) {
            const Model::OneColumn one = model.OnOneColumn("");
            const std::string& where = one.tree.text;
            const std::string n = std::to_string(Model::Count(one.tree));
            Session s;
            In(s, "BEGIN");
            ASSERT_EQ(Sorted(In(s, "SELECT id FROM d WHERE " + where + " FOR UPDATE")),
                      Sorted(Model::Ids(one.tree)))
                << where;
            ASSERT_EQ(In(s, "UPDATE d SET mark = 1 WHERE " + where), "UPDATED " + n) << where;
            ASSERT_EQ(In(s, "DELETE FROM d WHERE " + where), "DELETED " + n) << where;
            In(s, "ROLLBACK");
        }
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

TEST_F(WhereEmptyTest, WhatIsReadForTheForms) {
    Small();
    const std::string t = "SELECT id FROM t WHERE ";
    Empty(t + "sym = NULL", {"NULL"});
    Empty(t + "v = NULL", {"NULL"});
    Empty(t + "id != NULL", {"NULL"});
    Empty(t + "id IS NULL", {"id IS"});
    Empty(t + "id >= 9 AND id <= 1", {"9", "1"});
    Empty(t + "id > 5 AND id <= 05", {"5 ", "05"});
    Empty(t + "v BETWEEN 90 AND 10", {"90", "10"});
    Empty(t + "n = 1 AND sym = 'a' AND n = 2", {"1", "2"});
    Empty(t + "v = 1 AND v = 2", {"1", "2"});
    Empty(t + "n = 7 AND n > 8", {"7", "8"});
    // Part A's bounds are read; of three on one side the tightest.
    Empty(t + "NOT (v < 50 OR v > 40)", {"50", "40"});
    Empty(t + "v > 10 AND v > 30 AND v > 20 AND v < 25", {"30", "25"});
    // Of either relation of a join, and one an equality carried across it.
    const std::string join = "SELECT t.id FROM t JOIN u ON t.id = u.id WHERE ";
    Empty(join + "u.w = 1 AND u.w = 2", {"1", "2"});
    Empty(join + "t.id > 3 AND u.id < 2", {"3", "2"});

    Walked(t + "n IS NULL");
    Walked(t + "id IS NOT NULL");
    Walked(t + "id >= 5 AND id <= 5");
    // Of an `OR`, what its branches share (part B) and no more.
    Empty(t + "v = NULL OR v = NULL", {"NULL"});
    Empty(t + "v = 7 AND (v = 8 AND n = 1 OR n = 2 AND v = 8)", {"7", "8"});
    // Not read: an `OR`'s branches, a `!=`, a range no integer lies in, a NULL
    // under a `NOT` that stays, two columns.
    Walked(t + "v = NULL OR n = NULL");
    Walked(t + "v = 10 AND v != 10");
    Walked(t + "v > 10 AND v < 11");
    Walked(t + "NOT (n BETWEEN NULL AND 0)");
    EXPECT_EQ(Ids("NOT (n BETWEEN NULL AND 3) ORDER BY id"), "id\\n6");
    Walked(join + "t.v = 1 AND u.w = 2");
}

TEST_F(WhereEmptyTest, AnEmptyStatementAnswersAsOneThatMetNoRow) {
    Small();
    const std::string access = Local("SELECT * FROM sys.access_stats");
    EXPECT_EQ(Local("SELECT * FROM t WHERE v = NULL"), "id,v,sym,n");
    EXPECT_EQ(Local("SELECT COUNT(*) FROM t WHERE v = 1 AND v = 2"), "count(*)\\n0");
    EXPECT_EQ(Local("SELECT sym, COUNT(*) FROM t WHERE id IS NULL GROUP BY sym"), "sym,count(*)");
    EXPECT_EQ(Local("SELECT id FROM t WHERE n = NULL ORDER BY v DESC LIMIT 2"), "id");
    EXPECT_EQ(Local("SELECT * FROM sys.access_stats"), access);
    // What it names is checked still.
    RefusedAt("SELECT id FROM t WHERE v = NULL AND nosuch = 1", "nosuch");
    RefusedAt("SELECT id FROM t WHERE v = 1 AND v = 'x'", "'x'");
}

// R7, and what its enclosing block reads for it.
TEST_F(WhereEmptyTest, AnEmptySubBlockAnswersItsPredicate) {
    Small();
    const std::string all = Local("SELECT id FROM t");
    EXPECT_EQ(Ids("EXISTS (SELECT id FROM u WHERE w = NULL)"), "id");
    EXPECT_EQ(Ids("NOT EXISTS (SELECT id FROM u WHERE w = NULL)"), all);
    EXPECT_EQ(Ids("n IN (SELECT id FROM u WHERE w = 1 AND w = 2)"), "id");
    EXPECT_EQ(Ids("n NOT IN (SELECT id FROM u WHERE w = 1 AND w = 2)"), all);
    EXPECT_EQ(Ids("id = (SELECT id FROM u WHERE id IS NULL)"), "id");
    // An ungrouped aggregate's block is one row though its WHERE is empty.
    EXPECT_EQ(Ids("EXISTS (SELECT COUNT(*) FROM u WHERE w = NULL)"), all);
    EXPECT_EQ(Ids("id > (SELECT COUNT(*) FROM u WHERE w = 1 AND w = 2)"), all);
    const std::string sql = "SELECT id FROM t WHERE NOT EXISTS (SELECT id FROM u WHERE w = NULL)";
    const std::string plan = Analyzed(sql);
    EXPECT_NE(plan.find("NOT EXISTS [uncorrelated] empty=" + std::to_string(sql.find("NULL"))),
              std::string::npos)
        << plan;
    EXPECT_NE(plan.find("step 1 FilterScan u opens=0 examined=0"), std::string::npos) << plan;
    // A flat `EXISTS` empties its block, hoisted or correlated, and nothing is
    // recorded for either; under an `OR` it is one branch.
    const std::string access = Local("SELECT * FROM sys.access_stats");
    EXPECT_EQ(Ids("EXISTS (SELECT id FROM u WHERE w = NULL)"), "id");
    EXPECT_EQ(Local("SELECT * FROM sys.access_stats"), access);
    Empty("SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE w = NULL)", {"NULL"});
    Empty("SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE u.id = t.id AND w = NULL)",
          {"NULL"});
    EXPECT_EQ(Ids("id = 2 OR EXISTS (SELECT id FROM u WHERE u.id = t.id AND w = NULL)"),
              "id\\n2");
}

// A byte is of the statement's text: a view's conjunct points at the view.
TEST_F(WhereEmptyTest, ThroughAView) {
    Small();
    Ok("CREATE VIEW big AS SELECT id, v FROM t WHERE v > 20");
    Ok("CREATE VIEW none AS SELECT id, v FROM t WHERE v = NULL");
    Empty("SELECT id FROM big WHERE v < 10", {"10", "big"});
    Empty("SELECT id FROM none", {"none"});
    Session s;
    In(s, "BEGIN");
    EXPECT_EQ(In(s, "SELECT id FROM big WHERE v < 10 FOR UPDATE"), "id");
    In(s, "COMMIT");
    EXPECT_EQ(Local("SELECT id FROM t WHERE id NOT IN (SELECT id FROM none)"),
              Local("SELECT id FROM t"));
}

// ---- R6: a bind's fact, and no other's `[quiet-wrong]` --------------------

TEST_F(WhereEmptyTest, ACallsEmptinessIsItsOwn) {
    Small();
    Ok("CREATE TEMPLATE look (a int64, b int64) AS SELECT v FROM t WHERE id = $a AND id = $b; END");
    Ok("CREATE TEMPLATE bump (a int64, b int64) AS "
       "UPDATE t SET n = 9 WHERE id >= $a AND id <= $b AND id = $a; END");
    const auto look = [&](const char* args) { return Local(std::string("CALL look") + args); };
    const std::uint64_t served = dispatcher_->kept_chains_served();
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(look("(1, 1)"), "v\\n10\\nCALLED look statements=1 rows=1");
        EXPECT_EQ(look("(1, 2)"), "v\\nCALLED look statements=1 rows=0");
        EXPECT_EQ(look("(2, 2)"), "v\\n20\\nCALLED look statements=1 rows=1");
        EXPECT_EQ(Local("CALL bump(4, 3)"), "CALLED bump statements=1 rows=0");
        EXPECT_EQ(Local("CALL bump(4, 4)"), "CALLED bump statements=1 rows=1");
    }
    EXPECT_GT(dispatcher_->kept_chains_served(), served + 5);  // the kept chain was asked
    // Registration asks for no emptiness: every placeholder is one value.
    EXPECT_EQ(Local("CREATE TEMPLATE two (a int64, b int64) AS "
                    "UPDATE t SET id = 50 WHERE id > $a AND id < $b; END")
                  .rfind("ERR", 0),
              0u);
}

TEST_F(WhereEmptyTest, APlanAndATrailAreMadeOfAContradictoryExample) {
    Small();
    const std::string tail = " VARIANT only ELSE ORDER (t) ACCESS t SCAN";
    Ok("CREATE PLAN p FOR SELECT id FROM t WHERE v = 1 AND v = 2" + tail);
    EXPECT_NE(Analyzed("SELECT id FROM t WHERE v = 20 AND v = 20").find("plan=p/only"),
              std::string::npos);
    Ok("CREATE PLAN q FOR DELETE FROM t WHERE n = 1 AND n = 2" + tail);
    Ok("ADVISE PLAN FOR SELECT t.id FROM t JOIN u ON t.id = u.id WHERE t.v = 1 AND t.v = 2");
    const std::string keyed = "SELECT v FROM t WHERE id = 2 AND n = 1 AND n = 3";
    Ok("WAYSTONE ON " + keyed);
    EXPECT_EQ(Local(keyed), "v");
    EXPECT_EQ(Local("SELECT v FROM t WHERE id = 3 AND n = 3 AND n = 3"), "v\\n30");
    EXPECT_EQ(Local(keyed), "v");
    // The clause is held to its pin whatever the values say.
    EXPECT_EQ(Local("SELECT id FROM t WHERE id = 1 AND id = 2 PLAN STRICT (ACCESS t TUPLE_KEY)"),
              "id");
    for (const char* sql : {"SELECT id FROM t WHERE sym = 'a' AND sym = 'b'",
                            "UPDATE t SET n = 1 WHERE sym = 'a' AND sym = 'b'",
                            "DELETE FROM t WHERE sym = 'a' AND sym = 'b'"}) {
        EXPECT_EQ(Local(std::string(sql) + " PLAN STRICT (ACCESS t TUPLE_KEY)")
                      .rfind("ERR PLAN_UNMET", 0),
                  0u)
            << sql;
    }
}

// ---- A write and a locking read -------------------------------------------

TEST_F(WhereEmptyTest, AnEmptyWriteFetchesNothing) {
    Small();
    const std::string rows = Local("SELECT * FROM t");
    for (const std::string head : {"UPDATE t SET n = 1 WHERE ", "DELETE FROM t WHERE "}) {
        for (const auto& [where, a, b] :
             {std::tuple<const char*, const char*, const char*>{"n = NULL", "NULL", nullptr},
              {"id = 77 AND id = 88", "77", "88"},
              {"v = 77 AND v = 88", "77", "88"},
              {"id >= 88 AND id <= 77", "88", "77"},
              {"sym IS NULL", "sym", nullptr}}) {
            const std::string sql = head + where;
            std::string by = "write Nothing t empty=" + std::to_string(sql.find(a));
            if (b != nullptr) by += "," + std::to_string(sql.find(b));
            const std::string plan = Local("ANALYZE " + sql);
            EXPECT_NE(plan.find("analyze rows=0"), std::string::npos) << sql << plan;
            EXPECT_NE(plan.find(by + "\\n"), std::string::npos) << sql << plan;
            EXPECT_NE(plan.find("examined rows=0 pages=0"), std::string::npos) << sql << plan;
        }
    }
    // The joined forms, whose WHERE is an EXISTS over the other relation.
    for (const char* sql :
         {"UPDATE t SET n = 1 FROM u WHERE t.id = u.id AND t.v = 77 AND t.v = 88",
          "UPDATE t SET n = 1 FROM u WHERE t.id = u.id AND u.w = NULL",
          "DELETE FROM t USING u WHERE t.id = u.id AND u.w > 88 AND u.w < 77"}) {
        const std::string plan = Local(std::string("ANALYZE ") + sql);
        EXPECT_NE(plan.find("write Nothing t empty="), std::string::npos) << sql << plan;
        EXPECT_NE(plan.find("examined rows=0 pages=0"), std::string::npos) << sql << plan;
    }
    EXPECT_EQ(Local("UPDATE t SET n = 1 WHERE v = NULL RETURNING id, n"),
              Local("UPDATE t SET n = 1 WHERE v = 999 RETURNING id, n"));
    EXPECT_EQ(Local("DELETE FROM t WHERE v = NULL RETURNING id"),
              Local("DELETE FROM t WHERE v = 999 RETURNING id"));
    EXPECT_EQ(Local("UPDATE t SET id = 9 WHERE id = 1 AND id = 2"), "UPDATED 0");
    // No name for a key UPDATE's one row, as before.
    RefusedAt("UPDATE t SET id = 9 WHERE v = NULL", "id = 9");
    EXPECT_EQ(Local("SELECT * FROM t"), rows);
}

// It waits on no one and holds no one off: no window, row or parent is taken.
TEST_F(WhereEmptyTest, AnEmptyWriteTakesNoLock) {
    Small();
    Ok("CREATE TABLE p (id int64 PRIMARY KEY, a int64) BTREE");
    Ok("INSERT INTO p VALUES (1, 0)");
    Ok("CREATE TABLE c (id int64 PRIMARY KEY, p_id int64 REFERENCES p, k int64) BTREE");
    Ok("INSERT INTO c VALUES (1, 1, 5)");
    Session holder;
    In(holder, "BEGIN");
    EXPECT_EQ(In(holder, "UPDATE t SET n = 7 WHERE id >= 1 AND id <= 6"), "UPDATED 6");
    EXPECT_EQ(In(holder, "INSERT INTO p VALUES (2, 0)").rfind("INSERTED", 0), 0u);
    const std::string empty = " WHERE id >= 2 AND id <= 5 AND v = 1 AND v = 2";
    Session other;
    EXPECT_EQ(RunAsync("BEGIN", other).response.rfind("ERR", 0), std::string::npos);
    EXPECT_EQ(RunAsync("UPDATE t SET n = 1" + empty, other).response, "UPDATED 0");
    EXPECT_EQ(RunAsync("DELETE FROM t" + empty, other).response, "DELETED 0");
    EXPECT_EQ(RunAsync("SELECT id FROM t" + empty + " FOR UPDATE", other).response, "id");
    EXPECT_EQ(RunAsync("SELECT id FROM t" + empty + " ORDER BY id LIMIT 1 FOR UPDATE", other)
                  .response,
              "id");
    EXPECT_EQ(RunAsync("UPDATE c SET p_id = 2 WHERE k = NULL", other).response, "UPDATED 0");
    In(holder, "ROLLBACK");
    // `other` stands open, and its window over [2, 5] was never declared.
    Session third;
    EXPECT_EQ(RunAsync("UPDATE t SET n = 3 WHERE id >= 2 AND id <= 5", third).response,
              "UPDATED 4");
    EXPECT_EQ(RunAsync("COMMIT", other).response.rfind("ERR", 0), std::string::npos);
}

}  // namespace
}  // namespace kds::server
