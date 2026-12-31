// PLAN-AC-001-S3: what every branch of an OR shares is drawn beside it
// (instructions/v3.7.0/workorder-plan-ac-001-a-where-normalised.md part B;
// docs/spec/parser-v2.md §5).
//
// Pinned: the **answer** `[quiet-wrong]`, against a model outside the engine
// (`where_model.hpp`); that the chain is the one the common conjunct written
// flat gives; what is not drawn; and that a template's registration takes two
// names for two values.

#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "where_model.hpp"

namespace kds::server {
namespace {

class WhereCommonTest : public WhereModelTest {
protected:
    static std::string Without(std::string text, const std::string& what) {
        for (std::size_t at; (at = text.find(what)) != std::string::npos;) text.erase(at, what.size());
        return text;
    }
    static std::size_t Drawn(const std::string& plan) {
        std::size_t n = 0;
        for (std::size_t at = 0; (at = plan.find(" derived", at)) != std::string::npos; ++at) ++n;
        return n;
    }
    // `where`, an OR sharing `common`, runs the chain of `common AND (where)`.
    void SameAsFlat(const std::string& head, const std::string& where, const std::string& common) {
        const std::string drawn = Analyzed(head + where);
        if (head.rfind("SELECT", 0) == 0) EXPECT_GT(Drawn(drawn), 0u) << where << drawn;
        EXPECT_EQ(Without(drawn, " derived"),
                  Without(Analyzed(head + common + " AND (" + where + ")"), " derived"))
            << where;
    }
    void NotDrawn(const std::string& where) {
        const std::string plan = Analyzed("SELECT id FROM t WHERE " + where);
        EXPECT_EQ(Drawn(plan), 0u) << where << plan;
    }
    bool Refused(const std::string& sql) { return Local(sql).rfind("ERR", 0) == 0; }
};

// ---- H1: the answer -------------------------------------------------------

TEST_F(WhereCommonTest, AnOrWithACommonConjunctAnswersAsTheModel) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(4321);
        Load(model, placement);
        int drawn = 0;
        int some = 0;
        for (int i = 0; i < 2500; ++i) {
            const Model::Tree tree = model.Shared("");
            const std::string sql = "SELECT id FROM d WHERE " + tree.text;
            ASSERT_EQ(Local(sql + " ORDER BY id"), Model::Ids(tree)) << placement << sql;
            drawn += Drawn(Local("ANALYZE " + sql)) > 0;
            some += Model::Count(tree) > 0;
        }
        EXPECT_GT(drawn, 1500);
        EXPECT_GT(some, 700);
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

TEST_F(WhereCommonTest, ItAnswersInABlockAJoinAViewAndTheLayer) {
    Model model(4322);
    Load(model, "BTREE");
    int layered = 0;
    for (int i = 0; i < 400; ++i) {
        const Model::Tree x = model.Shared("x.");
        const std::string want = Model::Ids(x);
        const std::string rows = " FROM d AS x WHERE (" + x.text + ")";
        ASSERT_EQ(Local("SELECT id FROM d WHERE id IN (SELECT id" + rows + ") ORDER BY id"), want)
            << rows;
        ASSERT_EQ(Local("SELECT id FROM d AS o WHERE EXISTS (SELECT id" + rows +
                        " AND x.id = o.id) ORDER BY id"),
                  want)
            << rows;
        // On the enclosing row.
        ASSERT_EQ(Local("SELECT id FROM d AS x WHERE EXISTS (SELECT id FROM e WHERE e.id > 0 AND (" +
                        x.text + ")) ORDER BY id"),
                  want)
            << rows;
        ASSERT_EQ(Local("SELECT o.id FROM d AS o JOIN d AS x ON x.id = o.id WHERE " + x.text +
                        " ORDER BY o.id"),
                  "o." + want)
            << rows;
        // On the enclosing row beside a build's map, which every enclosing row
        // is answered from.
        const Model::Tree on_outer = model.OnOneColumn("x.").tree;
        ASSERT_EQ(Local("SELECT id FROM d AS x WHERE EXISTS (SELECT b.id FROM d AS b JOIN e ON "
                        "e.id = b.id WHERE b.mark = x.mark AND ((" + on_outer.text +
                        " AND e.id > 0) OR (e.id < 99 AND " + on_outer.text + "))) ORDER BY id"),
                  Model::Ids(on_outer))
            << on_outer.text;
        // The join's own key among what the branches share.
        const Model::Tree y = model.Any("o.", 1);
        const Model::Tree z = model.Any("x.", 1);
        ASSERT_EQ(Local("SELECT o.id FROM d AS o JOIN d AS x ON x.c0 = o.c0 WHERE "
                        "(x.id = o.id AND (" + y.text + ")) OR ((" + z.text +
                        ") AND o.id = x.id) ORDER BY o.id"),
                  "o." + Model::Ids(Model::Join(true, {y, z})))
            << y.text << z.text;
        const std::string layer = Local("SELECT x.id * 1" + rows + " ORDER BY x.id");
        if (layer.rfind("ERR", 0) != 0) {
            ++layered;
            ASSERT_EQ(layer, "x.id * 1" + want.substr(2)) << rows;
        }
        const Model::Tree body = model.Shared("");
        Ok("CREATE VIEW w AS SELECT id FROM d WHERE " + body.text);
        ASSERT_EQ(Local("SELECT id FROM w ORDER BY id"), Model::Ids(body)) << body.text;
        Ok("DROP VIEW w");
    }
    EXPECT_GT(layered, 150);
}

TEST_F(WhereCommonTest, ItWritesAndLocksTheModelsRows) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(4323);
        Load(model, placement);
        for (int i = 0; i < 400; ++i) {
            const Model::Tree tree = model.Shared("");
            const std::string n = std::to_string(Model::Count(tree));
            Session s;
            In(s, "BEGIN");
            ASSERT_EQ(Sorted(In(s, "SELECT id FROM d WHERE " + tree.text + " FOR UPDATE")),
                      Sorted(Model::Ids(tree)))
                << tree.text;
            ASSERT_EQ(In(s, "UPDATE d SET mark = 1 WHERE " + tree.text), "UPDATED " + n)
                << tree.text;
            ASSERT_EQ(In(s, "DELETE FROM d WHERE " + tree.text), "DELETED " + n) << tree.text;
            In(s, "ROLLBACK");
        }
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

// ---- H3: the arm ----------------------------------------------------------

TEST_F(WhereCommonTest, TheChainIsTheOneTheCommonConjunctGives) {
    Small();
    for (const auto& [where, common] : {
             std::pair<const char*, const char*>{
                 "(v = 20 AND n = 1) OR (v = 20 AND n IS NULL)", "v = 20"},
             {"(n = 1 AND id = 3) OR (id = 3 AND sym = 'a')", "id = 3"},
             {"(id >= 2 AND id <= 4 AND n = 1) OR (id <= 4 AND n = 3 AND id >= 2)",
              "id >= 2 AND id <= 4"},
             {"(v BETWEEN 20 AND 40 AND n = 1) OR (v BETWEEN 20 AND 40 AND sym = 'b')",
              "v BETWEEN 20 AND 40"},
             {"(v = 20 AND n = 1) OR (v = 20 AND (n = 3 OR sym = 'b'))", "v = 20"},
             {"(v = 20 AND n = 1) OR ((v = 20 AND n = 3) OR (sym = 'b' AND v = 20))", "v = 20"},
             {"(v = 20 AND n = 1) OR v = 20", "v = 20"},
             // Part A's conjuncts, a coerced spelling, a literal on the left.
             {"NOT ((v != 20 OR n = 1) AND (n = 3 OR v != 20))", "v = 20"},
             {"(v = 020 AND n = 1) OR (20 = v AND n = 3)", "v = 020"},
         }) {
        const std::string tree = where;
        SameAsFlat("SELECT id FROM t WHERE ", tree, common);
        SameAsFlat("UPDATE t SET n = n WHERE ", tree, common);
        SameAsFlat("DELETE FROM t WHERE sym = 'zz' AND ", "(" + tree + ")", common);
    }
    const std::string open = Local("ANALYZE DELETE FROM t WHERE (id > 4 AND n = 99) OR (id > 4 AND n = 98)");
    EXPECT_NE(open.find("examined rows=2 "), std::string::npos) << open;
    const std::string plan = Analyzed("SELECT id FROM t WHERE (v = 20 AND n = 1) OR (v = 20 AND n = 3)");
    EXPECT_NE(plan.find("IndexProbe t"), std::string::npos) << plan;
    // One value of a list written twice.
    EXPECT_NE(Analyzed("SELECT v FROM t WHERE id IN (3, 3)").find("Lookup t"), std::string::npos);
}

TEST_F(WhereCommonTest, ADrawnConjunctCrossesAJoinAndMayBeItsKey) {
    Small();
    const std::string join = "SELECT t.id FROM t JOIN u ON t.id = u.id WHERE ";
    SameAsFlat(join, "(t.id = 2 AND u.w = 2) OR (t.id = 2 AND u.w = 3)", "t.id = 2");
    const std::string plan = Analyzed(join + "(t.id = 2 AND u.w = 2) OR (t.id = 2 AND u.w = 3)");
    EXPECT_NE(plan.find("0:1.0 = 2 derived"), std::string::npos) << plan;
    SameAsFlat("SELECT t.id FROM t JOIN u ON t.v = u.w WHERE ",
               "(t.id = u.id AND t.n = 1) OR (u.id = t.id AND t.n = 3)", "t.id = u.id");
    // A correlated equality, the sub-block's arm.
    const std::string block = Analyzed(
        "SELECT id FROM u WHERE EXISTS (SELECT id FROM t WHERE (t.id = u.id AND t.n = 1) OR "
        "(t.n = 3 AND u.id = t.id))");
    EXPECT_EQ(block.find("Scan t"), std::string::npos) << block;
}

// A drawn conjunct opens an arm where the written ones open none: the ladder
// ranks a key range over an index's one row, and an index over a build.
TEST_F(WhereCommonTest, AWrittenConjunctsArmIsNotDisplaced) {
    Small();
    const auto arm = [&](const std::string& sql, const std::string& want) {
        const std::string plan = Local("ANALYZE " + sql);
        EXPECT_NE(plan.find(want), std::string::npos) << sql << plan;
    };
    const std::string range = "((id >= 1 AND id <= 6 AND n = 1) OR (id >= 1 AND id <= 6 AND sym = 'b'))";
    arm("SELECT id FROM t WHERE v = 20 AND " + range, "IndexProbe t");
    arm("UPDATE t SET n = n WHERE v = 20 AND " + range, "write IndexProbe t index=t_by_v");
    arm("SELECT id FROM t WHERE id >= 2 AND id <= 3 AND ((v = 20 AND n = 1) OR (v = 20 AND sym = 'b'))",
        "Range t");
    arm("UPDATE t SET n = n WHERE id > 1 AND id < 4 AND ((v = 20 AND n = 1) OR (v = 20 AND sym = 'b'))",
        "write Range t range=[2, 3]");
    // An open end bounds nothing.
    arm("SELECT id FROM t WHERE id > 1 AND ((v = 20 AND n = 1) OR (v = 20 AND sym = 'b'))",
        "IndexProbe t");
    arm("UPDATE t SET n = n WHERE id > 1 AND ((v = 20 AND n = 1) OR (v = 20 AND sym = 'b'))",
        "write IndexProbe t index=t_by_v");
    // The tuple key itself is one row and goes before any.
    arm("SELECT id FROM t WHERE v = 20 AND ((id = 2 AND n = 1) OR (id = 2 AND sym = 'b'))", "Lookup t");
    // A block's correlated index, under a drawn range and a drawn literal.
    Ok("CREATE TABLE b (id int64, k int64, n int64, w int64) BTREE");
    Ok("CREATE INDEX b_by_k ON b (k)");
    Ok("INSERT INTO b VALUES (1, 1, 1), (2, 1, 2), (3, 2, 1), (3, 3, 1), (2, 4, 3)");
    const std::string sub = "SELECT id FROM u WHERE EXISTS (SELECT id FROM b WHERE b.k = u.w AND ";
    const std::string both = sub + "((b.id >= 1 AND b.id <= 5 AND b.n = 1) OR (b.id >= 1 AND b.id "
                                   "<= 5 AND b.w = 3)))";
    arm(both, "IndexProbe b");
    EXPECT_EQ(Local(both), "id\\n1\\n2");
}

// A build's map is every outer row's: a literal drawn may filter it, and an
// equality with an earlier relation may not stand in it `[quiet-wrong]`.
TEST_F(WhereCommonTest, ABuildStaysAndHoldsNoSecondKey) {
    Ok("CREATE TABLE a (id int64, x int64, y int64) BTREE");
    Ok("CREATE TABLE b (id int64, x int64, y int64) BTREE");
    Ok("CREATE TABLE c (id int64, z int64) BTREE");
    for (int i = 0; i < 12; ++i) {
        const std::string n = std::to_string(i % 3) + ", " + std::to_string(i % 4);
        Ok("INSERT INTO a VALUES (" + n + ")");
        Ok("INSERT INTO b VALUES (" + n + ")");
        Ok("INSERT INTO c VALUES (" + std::to_string(i) + ")");
    }
    const std::string from =
        "SELECT COUNT(*) FROM a JOIN b ON a.x = b.x JOIN c ON c.id = b.id WHERE ";
    for (const auto& [where, equal] : {
             std::pair<const char*, const char*>{"(b.y = 1 AND c.z < 6) OR (b.y = 1 AND c.z > 8)",
                                                 "b.y = 1 AND (c.z < 6 OR c.z > 8)"},
             {"(a.y = b.y AND c.z < 6) OR (b.y = a.y AND c.z > 8)",
              "a.y = b.y AND (c.z < 6 OR c.z > 8)"}}) {
        EXPECT_EQ(Local(from + where), Local(from + equal)) << where;
        EXPECT_NE(Local(from + where), "count(*)\\n0");
        EXPECT_NE(Local("ANALYZE " + from + where).find("build"), std::string::npos)
            << Local("ANALYZE " + from + where);
    }
}

// `[quiet-wrong]` Nor what reads the enclosing row, on its left side or alone:
// the map is made at the first enclosing row and answers the rest.
TEST_F(WhereCommonTest, ABuildHoldsNothingOfTheEnclosingRow) {
    Ok("CREATE TABLE o (id int64, k int64, n int64 NULL) BTREE");
    Ok("CREATE TABLE b (id int64, k int64) BTREE");
    Ok("CREATE TABLE c (id int64, w int64) BTREE");
    Ok("INSERT INTO o VALUES (0, 2), (1, 1), (1, NULL), (0, 1), (2, 1), (0, NULL)");
    Ok("INSERT INTO b VALUES (0), (1), (0), (1)");
    Ok("INSERT INTO c VALUES (1), (2), (3), (3)");
    for (const auto& [shared, rows, others] : {
             std::tuple<const char*, const char*, const char*>{"o.n = 1", "\\n2\\n4",
                                                               "\\n1\\n3\\n5\\n6"},
             {"o.n IS NULL", "\\n3\\n6", "\\n1\\n2\\n4\\n5"},
             {"o.n >= 1", "\\n1\\n2\\n4", "\\n3\\n5\\n6"},
             {"o.id = 4", "\\n4", "\\n1\\n2\\n3\\n5\\n6"}}) {
        const std::string block = std::string("EXISTS (SELECT b.id FROM b JOIN c ON c.id = b.id "
                                              "WHERE b.k = o.k AND ((") +
                                  shared + " AND c.w = 1) OR (" + shared + " AND c.w = 2)))";
        EXPECT_EQ(Local("SELECT id FROM o WHERE " + block + " ORDER BY id"),
                  std::string("id") + rows)
            << shared;
        EXPECT_EQ(Local("SELECT id FROM o WHERE NOT " + block + " ORDER BY id"),
                  std::string("id") + others)
            << shared;
        EXPECT_NE(Local("ANALYZE SELECT id FROM o WHERE " + block).find("build"), std::string::npos)
            << Local("ANALYZE SELECT id FROM o WHERE " + block);
    }
}

// What the written conjuncts already say is not said again: a looser bound
// drawn last would take the tighter one's place.
TEST_F(WhereCommonTest, AWrittenConjunctIsNotLoosened) {
    Small();
    NotDrawn("v >= 40 AND v <= 60 AND ((v >= 10 AND n = 1) OR (v >= 10 AND n = 6))");
    NotDrawn("v > 40 AND v <= 60 AND ((v >= 40 AND n = 1) OR (v >= 40 AND n = 6))");
    NotDrawn("v = 40 AND ((v >= 10 AND n = 1) OR (v >= 10 AND n = 6))");
    NotDrawn("v = 40 AND ((v = 40 AND n = 1) OR (v = 40 AND n = 6))");
    const std::string plan = Analyzed(
        "SELECT id FROM t WHERE v >= 10 AND v <= 60 AND ((v >= 40 AND n = 1) OR (v >= 40 AND n = 6))");
    EXPECT_NE(plan.find("0:0.1 >= 40 derived"), std::string::npos) << plan;
    // Nor one a join carries over.
    const std::string crossed = Analyzed(
        "SELECT t.id FROM t JOIN u ON t.id = u.id WHERE u.id >= 3 AND "
        "((t.id >= 1 AND u.w = 1) OR (t.id >= 1 AND u.w = 3))");
    EXPECT_NE(crossed.find("0:0.0 >= 3 derived"), std::string::npos) << crossed;
    EXPECT_EQ(crossed.find("0:0.0 >= 1 derived"), std::string::npos) << crossed;
}

TEST_F(WhereCommonTest, WhatIsNotDrawn) {
    Small();
    NotDrawn("(v = 20 AND n = 1) OR (v = 30 AND n = 1 AND id = 2) OR sym = 'a'");
    NotDrawn("(v = 20 AND n = 1) OR (v >= 20 AND n = 3)");
    NotDrawn("(v = 20 AND n = 1) OR (id = 20 AND n = 3)");
    NotDrawn("(sym LIKE 'a%' AND n = 1) OR (sym LIKE 'a%' AND n = 3)");
    NotDrawn("sym LIKE 'a%'");
    NotDrawn("(v < id AND n = 1) OR (v < id AND n = 3)");
    NotDrawn("(NOT (v BETWEEN 20 AND 30) AND n = 1) OR (NOT (v BETWEEN 20 AND 30) AND n = 3)");
    NotDrawn("v IN (20, 30)");
}

// The search is bounded: candidates past the first 64 are left in the tree,
// an equality never behind the rest.
TEST_F(WhereCommonTest, ATreeAtTheConditionCap) {
    Small();
    std::string branch = "v != 0";
    for (int i = 1; i < 2000; ++i) branch += " AND v != " + std::to_string(i + 1000);
    const std::string where = "(" + branch + ") OR (" + branch + " AND n = 1)";
    EXPECT_EQ(Local("SELECT COUNT(*) FROM t WHERE " + where), "count(*)\\n6");
    EXPECT_EQ(Drawn(Analyzed("SELECT id FROM t WHERE " + where)), 64u);
    const std::string keyed = "(" + branch + " AND id = 3) OR (" + branch + " AND id = 3 AND n = 1)";
    EXPECT_NE(Analyzed("SELECT id FROM t WHERE " + keyed).find("Lookup t"), std::string::npos);
}

// ---- Q5: a value moves the arm --------------------------------------------

TEST_F(WhereCommonTest, AStrictPinIsMetByTheValuesThatShare) {
    Small();
    const auto pinned = [&](const char* a, const char* b) {
        return Local(std::string("SELECT id FROM t WHERE (v = ") + a + " AND n = 1) OR (v = " + b +
                     " AND n = 3) PLAN STRICT (ACCESS t INDEX t_by_v)");
    };
    EXPECT_EQ(pinned("30", "30"), "id\\n3");
    EXPECT_EQ(pinned("30", "10").rfind("ERR PLAN_UNMET", 0), 0u);
    EXPECT_EQ(pinned("40", "40"), "id\\n4");
}

// R9: what a write declares is read off its text, wider than what it walks.
TEST_F(WhereCommonTest, AWriteBoundedByItsBranchesHoldsItsRowsAlone) {
    Small();
    Session holder;
    In(holder, "BEGIN");
    EXPECT_EQ(In(holder, "UPDATE t SET n = 7 WHERE (id >= 2 AND id <= 4 AND sym = 'b') OR "
                         "(id >= 2 AND id <= 4 AND sym = 'a')"),
              "UPDATED 3");
    Session other;
    EXPECT_EQ(RunAsync("UPDATE t SET n = 8 WHERE id = 5", other).response, "UPDATED 1");
    const Started held = Start("UPDATE t SET n = 8 WHERE id = 4", other);
    Pump();
    EXPECT_FALSE(*held.done) << held.out->response;
    In(holder, "ROLLBACK");
    Pump();
    EXPECT_TRUE(*held.done);
    EXPECT_EQ(held.out->response, "UPDATED 1");
}

TEST_F(WhereCommonTest, AKeyUpdateTakesTheKeyTheBranchesShare) {
    Small();
    EXPECT_EQ(Local("UPDATE t SET id = 50 WHERE (id = 3 AND n = 3) OR (id = 3 AND sym = 'z')"),
              "UPDATED 1");
    EXPECT_EQ(Local("SELECT id FROM t WHERE v = 30"), "id\\n50");
    RefusedAt("UPDATE t SET id = 51 WHERE (id = 1 AND n = 1) OR (id = 4 AND n = 1)", "id = 51");
}

// ---- The template `[quiet-wrong]` -----------------------------------------
//
// Every integer placeholder of a registration is `1`.

TEST_F(WhereCommonTest, ATemplatesNameEqualsItselfAlone) {
    Small();
    const auto carrying = [](const std::string& name, const std::string& where) {
        return "CREATE TEMPLATE " + name + " (a int64, b int64) AS SELECT v INTO $x FROM t WHERE " +
               where + " FOR UPDATE; UPDATE t SET v = $x + 1 WHERE id = $a; END";
    };
    Ok(carrying("same", "(id = $a AND n = 1) OR (n = $b AND id = $a)"));
    EXPECT_EQ(Local("CALL same(3, 3)").rfind("ERR", 0), std::string::npos);
    EXPECT_EQ(Local("SELECT v FROM t WHERE id = 3"), "v\\n31");
    Ok(carrying("literal", "(id = 5 AND n = $a) OR (id = 5 AND n = $b) OR id = 5"));
    for (const char* where :
         {"(id = $a AND n = 1) OR (id = $b AND n = 3)", "(id = $a AND n = 1) OR (id = 1 AND n = 3)",
          "(id = 1 AND n = 1) OR (id = $a AND n = 3)",
          "(id = $a + 1 AND n = 1) OR (id = $b + 1 AND n = 3)",
          "(id = $a + 1 AND n = 1) OR (id = 2 AND n = 3)",
          "(id = $a * 1 AND n = 1) OR (id = $a AND n = 3)",
          // Folds a call alone can make: `1` stands in for both.
          "(id = $a / ($b - 1) AND n = 1) OR (id = $b / ($a - 1) AND n = 3)", "id IN ($a, $b)"}) {
        const std::string reply = Local(carrying("two", where));
        EXPECT_NE(reply.find("names one row"), std::string::npos) << where << " -> " << reply;
    }
    // A name of a type whose placeholder is no `1`, on a unique key.
    Ok("CREATE TABLE q (id int64, day date, code varchar, amount decimal(8,2)) BTREE");
    for (const char* column : {"day", "code", "amount"}) {
        const std::string type = column[0] == 'd' ? "date" : column[0] == 'c' ? "varchar" : "decimal(8,2)";
        Ok(std::string("CREATE UNIQUE INDEX q_") + column + " ON q (" + column + ")");
        const auto one = [&](const std::string& name, const std::string& other) {
            return Local("CREATE TEMPLATE " + name + column + " (a " + type + ", b " + type +
                         ") AS SELECT id INTO $x FROM q WHERE (" + column + " = $a AND id > 1) OR (" +
                         column + " = " + other + " AND id < 9) FOR UPDATE; UPDATE q SET code = 'z' "
                         "WHERE id = $x; END");
        };
        EXPECT_NE(one("n", "$b").find("names one row"), std::string::npos) << column;
        EXPECT_NE(one("y", "$a").rfind("ERR", 0), 0u) << column << one("y", "$a");
    }
    // Time arithmetic is computed, whatever it holds.
    const std::string clock = Local(
        "CREATE TEMPLATE t1 (a int64) AS SELECT id INTO $x FROM q WHERE (day = CAST('2026-01-01' AS "
        "date) AND id > 1) OR (day = CAST('2026-01-01' AS date) AND id < 9) FOR UPDATE; UPDATE q SET "
        "code = 'z' WHERE id = $x; END");
    EXPECT_NE(clock.find("names one row"), std::string::npos) << clock;
    // A key UPDATE's one row, by the same proof.
    EXPECT_TRUE(Refused("CREATE TEMPLATE mv (a int64, b int64) AS UPDATE t SET id = 90 WHERE "
                        "(id = $a AND n = 1) OR (id = $b AND n = 3); END"));
    Ok("CREATE TEMPLATE mv (a int64, b int64) AS UPDATE t SET id = 90 WHERE "
       "(id = $a AND n = $b) OR (id = $a AND sym = 'c'); END");
    EXPECT_EQ(Local("CALL mv(6, 0)"), "CALLED mv statements=1 rows=1");
    EXPECT_EQ(Local("SELECT id FROM t WHERE v = 60"), "id\\n90");
}

// A carried name's placeholder is a constant as well.
TEST_F(WhereCommonTest, ACarriedNameIsANameHere) {
    Small();
    const auto two = [](const char* name, const char* other) {
        return std::string("CREATE TEMPLATE ") + name +
               " (a int64) AS SELECT n INTO $x FROM t WHERE id = $a FOR UPDATE; "
               "SELECT v INTO $y FROM t WHERE (id = $x AND n = 1) OR (id = " + other +
               " AND n = 3) FOR UPDATE; UPDATE t SET v = $y WHERE id = $a; END";
    };
    EXPECT_TRUE(Refused(two("c1", "$a")));
    EXPECT_TRUE(Refused(two("c2", "0")));
    EXPECT_TRUE(Refused(two("c3", "1")));
}

// A view's literal is at a byte of the view's own text, which a name of the
// statement over it may share: neither one name nor a kept chain's hole.
TEST_F(WhereCommonTest, AViewsLiteralIsNoName) {
    Small();
    Ok("CREATE VIEW three AS SELECT id, v FROM t WHERE v = 30");
    for (std::size_t pad = 0; pad < 40; ++pad) {
        const std::string name = "p" + std::to_string(pad);
        Ok("CREATE TEMPLATE " + name + " (a int64, b int64) AS SELECT id FROM three WHERE" +
           std::string(pad + 1, ' ') + "id = $a AND v = $b; END");
        const std::string call = "CALL " + name;
        for (int i = 0; i < 3; ++i) {
            EXPECT_EQ(Local(call + "(3, 30)").rfind("id\\n3\\n", 0), 0u) << pad;
        }
        EXPECT_EQ(Local(call + "(4, 40)").rfind("id\\nCALLED", 0), 0u) << pad << Local(call + "(4, 40)");
    }
}

TEST_F(WhereCommonTest, AStoredPlanIsOfTheNamesAndACallOfItsValues) {
    Small();
    const auto stored = [&](const std::string& name) {
        return Local("SELECT plans FROM sys.templates WHERE name = '" + name + "'");
    };
    const auto look = [](const std::string& name, const std::string& b) {
        return "CREATE TEMPLATE " + name + " (a int64, b int64) AS SELECT id FROM t WHERE (v = $a "
               "AND n = 1) OR (v = " + b + " AND n = 3); END";
    };
    Ok(look("one", "$a"));
    Ok(look("two", "$b"));
    EXPECT_NE(stored("one").find("INDEX t_by_v"), std::string::npos) << stored("one");
    EXPECT_EQ(stored("two").find("INDEX t_by_v"), std::string::npos) << stored("two");
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(Local("CALL two(10, 30)"), "id\\n1\\n3\\nCALLED two statements=1 rows=2");
        EXPECT_EQ(Local("CALL two(30, 30)"), "id\\n3\\nCALLED two statements=1 rows=1");
        EXPECT_EQ(Local("CALL two(30, 10)"), "id\\nCALLED two statements=1 rows=0");
        EXPECT_EQ(Local("CALL one(30, 10)"), "id\\n3\\nCALLED one statements=1 rows=1");
        EXPECT_EQ(Local("CALL one(NULL, 10)"), "id\\nCALLED one statements=1 rows=0");
        EXPECT_EQ(Local("CALL one(10, 10)"), "id\\n1\\nCALLED one statements=1 rows=1");
    }
}

}  // namespace
}  // namespace kds::server
