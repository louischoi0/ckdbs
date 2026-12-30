// PLAN-AC-001-S1: `NOT` pushed to the leaves of a WHERE
// (instructions/v3.7.0/workorder-plan-ac-001-a-where-normalised.md part A;
// docs/spec/parser-v2.md I10, §5).
//
// Three things are pinned. The **answer** `[quiet-wrong]`: random trees over a
// nullable and a `NOT NULL` column of every type, each answered by the engine
// and by `Model` (`where_model.hpp`), which holds the rows as ranks and shares
// no code with the engine. The **chain**: what `ANALYZE` prints is the hand-written equal's.
// And what the rewrite leaves alone: the subquery's place, the refusal's byte,
// a Cabin's definition.

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/parser/parser.hpp"
#include "where_constant_null_trees.hpp"
#include "where_model.hpp"

namespace kds::server {
namespace {

class WhereNegationTest : public WhereModelTest {};

// ---- H1: the answer -------------------------------------------------------

TEST_F(WhereNegationTest, ARandomTreeAnswersAsTheModel) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(1230);
        Load(model, placement);
        int some = 0;
        for (int i = 0; i < 2500; ++i) {
            const Model::Tree tree = model.Any("");
            ASSERT_EQ(Local("SELECT id FROM d WHERE " + tree.text + " ORDER BY id"),
                      Model::Ids(tree))
                << placement << ": " << tree.text;
            const int n = Model::Count(tree);
            some += n > 0 && n < Model::kRows ? 1 : 0;
        }
        EXPECT_GT(some, 1000);  // a tree that keeps none or all says little
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

TEST_F(WhereNegationTest, ARandomTreeAnswersAsTheModelInABlockAViewAndTheLayer) {
    Model model(1231);
    Load(model, "BTREE");
    int layered = 0;
    for (int i = 0; i < 500; ++i) {
        const Model::Tree inner = model.Any("x.");
        const std::string want = Model::Ids(inner);
        ASSERT_EQ(Local("SELECT id FROM d AS o WHERE EXISTS (SELECT id FROM d AS x WHERE "
                        "x.id = o.id AND (" + inner.text + ")) ORDER BY id"),
                  want)
            << inner.text;
        ASSERT_EQ(Local("SELECT o.id FROM e AS k JOIN d AS o ON o.id = k.id JOIN d AS x "
                        "ON x.id = o.id WHERE " + inner.text + " ORDER BY o.id"),
                  [&] {
                      Model::Tree joined = inner;
                      for (std::size_t r = Model::kInner; r < joined.truth.size(); ++r) {
                          joined.truth[r] = Truth::kFalse;
                      }
                      return "o." + Model::Ids(joined);
                  }())
            << inner.text;
        // An expression in the select list is the query layer's, whose typer
        // refuses some of the trees' literals by name: a bool's 1, for one.
        const std::string layer =
            Local("SELECT x.id * 1 FROM d AS x WHERE " + inner.text + " ORDER BY x.id");
        if (layer.rfind("ERR", 0) != 0) {
            ++layered;
            ASSERT_EQ(layer, "x.id * 1" + want.substr(2)) << inner.text;
        }
        const Model::Tree body = model.Any("");
        Ok("CREATE VIEW w AS SELECT id FROM d WHERE " + body.text);
        ASSERT_EQ(Local("SELECT id FROM w ORDER BY id"), Model::Ids(body)) << body.text;
        Ok("DROP VIEW w");
    }
    EXPECT_GT(layered, 200);
}

TEST_F(WhereNegationTest, ARandomTreeWritesAndLocksTheModelsRows) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(1232);
        Load(model, placement);
        const std::string rows = Local("SELECT * FROM d ORDER BY id");
        for (int i = 0; i < 400; ++i) {
            const Model::Tree tree = model.Any("");
            const std::string want = Model::Ids(tree);
            const std::string n = std::to_string(Model::Count(tree));
            Session s;
            In(s, "BEGIN");
            const std::string locked =
                In(s, "SELECT id FROM d WHERE " + tree.text + " FOR UPDATE");
            EXPECT_EQ(In(s, "UPDATE d SET mark = 1 WHERE " + tree.text), "UPDATED " + n)
                << tree.text;
            ASSERT_EQ(In(s, "SELECT id FROM d WHERE mark = 1 ORDER BY id"), want) << tree.text;
            EXPECT_EQ(In(s, "DELETE FROM d WHERE " + tree.text), "DELETED " + n) << tree.text;
            ASSERT_EQ(In(s, "SELECT id FROM d WHERE mark = 1"), "id") << tree.text;
            In(s, "ROLLBACK");
            // A locking read's order is no contract without an ORDER BY.
            EXPECT_EQ(Sorted(locked), Sorted(want)) << tree.text;
        }
        EXPECT_EQ(Local("SELECT * FROM d ORDER BY id"), rows);
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

// ---- H2: the chain --------------------------------------------------------

TEST_F(WhereNegationTest, TheChainIsTheHandWrittenEquals) {
    Small();
    for (const auto& [written, equal] : {
             std::pair<const char*, const char*>{"NOT (v < 20 OR v > 40)", "v >= 20 AND v <= 40"},
             {"NOT (id != 3)", "id = 3"},
             {"NOT (v NOT IN (20, 30))", "v IN (20, 30)"},
             {"NOT (id NOT IN (2, 3))", "id IN (2, 3)"},
             {"NOT NOT v = 20", "v = 20"},
             {"NOT (NOT (v = 20 AND n IS NULL))", "v = 20 AND n IS NULL"},
             {"v = 20 AND NOT (n IS NOT NULL OR sym != 'b')", "v = 20 AND n IS NULL AND sym = 'b'"},
             {"NOT (v = 20 AND sym = 'b')", "v != 20 OR sym != 'b'"},
             {"NOT (v NOT BETWEEN 20 AND 40)", "v BETWEEN 20 AND 40"},
             {"NOT (sym NOT LIKE 'b%')", "sym LIKE 'b%'"},
             {"NOT (sym LIKE 'b%' OR v != 10)", "sym NOT LIKE 'b%' AND v = 10"},
             {"(NULL IS NULL OR id = 1) AND NOT (v != 20)", "(NULL IS NULL OR id = 1) AND v = 20"},
         }) {
        const std::string select = "SELECT id FROM t WHERE ";
        EXPECT_EQ(LessToLineEnd(Analyzed(select + written), "\\nfolded null_tests="),
                  LessToLineEnd(Analyzed(select + equal), "\\nfolded null_tests="))
            << written;
        EXPECT_EQ(Local(select + written), Local(select + equal)) << written;
        for (const char* write : {"UPDATE t SET n = 1 WHERE ", "DELETE FROM t WHERE n = 999 AND "}) {
            SameChain(std::string(write) + "(" + written + ")",
                      std::string(write) + "(" + equal + ")");
        }
    }
    // A bound crosses a join's equality, and a block's own arm is reached.
    SameChain("SELECT t.id FROM t JOIN u ON t.id = u.id WHERE NOT (u.id < 2 OR u.id > 3)",
              "SELECT t.id FROM t JOIN u ON t.id = u.id WHERE u.id >= 2 AND u.id <= 3");
    SameChain("SELECT id FROM u WHERE EXISTS (SELECT id FROM t WHERE NOT (t.id != u.id))",
              "SELECT id FROM u WHERE EXISTS (SELECT id FROM t WHERE t.id = u.id)");
}

TEST_F(WhereNegationTest, AKeyUpdateTakesTheKeyItNames) {
    Small();
    EXPECT_EQ(Local("UPDATE t SET id = 50 WHERE NOT (id != 3)"), "UPDATED 1");
    EXPECT_EQ(Local("SELECT id FROM t WHERE v = 30"), "id\\n50");
    RefusedAt("UPDATE t SET id = 51 WHERE NOT (id = 3)", "id = 51");
}

// R9: the window is the hand-written one's - it covers what the statement
// could write and leaves the rest of the relation to other writers.
TEST_F(WhereNegationTest, AWritesWindowIsThePushedBounds) {
    Ok("INSERT INTO t VALUES (15, 0)");
    Session holder;
    In(holder, "BEGIN");
    EXPECT_EQ(In(holder, "UPDATE t SET v = 1 WHERE NOT (id < 10 OR id > 20)"), "UPDATED 1");
    Session outside;
    EXPECT_EQ(RunAsync("INSERT INTO t VALUES (9, 0)", outside).response.rfind("INSERTED", 0), 0u);
    EXPECT_EQ(RunAsync("INSERT INTO t VALUES (21, 0)", outside).response.rfind("INSERTED", 0), 0u);
    Session low;
    Session high;
    const Started at_low = Start("INSERT INTO t VALUES (10, 0)", low);
    const Started at_high = Start("INSERT INTO t VALUES (20, 0)", high);
    Pump();
    EXPECT_FALSE(*at_low.done) << at_low.out->response;
    EXPECT_FALSE(*at_high.done) << at_high.out->response;
    In(holder, "ROLLBACK");
    Pump();
    EXPECT_TRUE(*at_low.done);
    EXPECT_TRUE(*at_high.done);
}

// The placeholders of a registration are every call's shape: `NOT (id != $k)`
// names one row whatever `$k` is.
TEST_F(WhereNegationTest, ATemplateProvesOneRowThroughANot) {
    Small();
    Ok("CREATE TEMPLATE one (k int64) AS SELECT v INTO $x FROM t WHERE NOT (id != $k) FOR UPDATE; "
       "UPDATE t SET v = $x + 1 WHERE NOT (id != $k); END");
    Ok("CALL one(3)");
    Ok("CALL one(5)");
    EXPECT_EQ(Local("SELECT id, v FROM t WHERE v > 30 ORDER BY id"),
              "id,v\\n3,31\\n4,40\\n5,51\\n6,60");
    EXPECT_EQ(Local("CREATE TEMPLATE two (k int64) AS SELECT v INTO $x FROM t WHERE "
                    "NOT (id = $k) FOR UPDATE; UPDATE t SET v = $x WHERE id = $k; END")
                  .rfind("ERR", 0),
              0u);
}

// ---- What stays a tree ----------------------------------------------------

std::vector<parser::Condition> Parsed(const std::string& where) {
    auto parsed = parser::Parse("SELECT id FROM t WHERE " + where);
    EXPECT_TRUE(parsed.ok()) << where << ": " << parsed.status().message();
    return parsed.ok() ? std::get<parser::SelectStmt>(parsed.value()).where
                       : std::vector<parser::Condition>{};
}

// R2 `[quiet-wrong]`: flat, an uncorrelated EXISTS is hoisted ahead of the
// statement, and any subquery is asked before the trees.
TEST(WhereNegationParse, AFreedSubqueryStaysATreeOfItsOwnKind) {
    using parser::PredicateKind;
    const auto freed = Parsed("NOT (v = 1 OR NOT (n = 2 AND EXISTS (SELECT id FROM u)))");
    ASSERT_EQ(freed.size(), 3u);
    EXPECT_EQ(freed[0].kind, PredicateKind::kCompareValue);
    EXPECT_EQ(freed[0].op, parser::CompareOp::kNeq);
    EXPECT_EQ(freed[1].kind, PredicateKind::kCompareValue);
    EXPECT_EQ(freed[1].op, parser::CompareOp::kEq);
    ASSERT_EQ(freed[2].kind, PredicateKind::kBoolTree);
    EXPECT_EQ(freed[2].tree->op, parser::BoolExpr::Op::kLeaf);
    EXPECT_EQ(freed[2].tree->leaf.kind, PredicateKind::kExists);

    for (const char* leaf : {"EXISTS (SELECT id FROM u)", "NOT EXISTS (SELECT id FROM u)",
                             "v IN (SELECT id FROM u)", "v NOT IN (SELECT id FROM u)",
                             "v < (SELECT id FROM u)", "v BETWEEN 1 AND 2", "sym LIKE 'a%'"}) {
        const auto kept = Parsed("NOT (" + std::string(leaf) + ")");
        ASSERT_EQ(kept.size(), 1u) << leaf;
        ASSERT_EQ(kept[0].kind, PredicateKind::kBoolTree) << leaf;
        ASSERT_EQ(kept[0].tree->op, parser::BoolExpr::Op::kNot) << leaf;
        EXPECT_EQ(kept[0].tree->children.front().op, parser::BoolExpr::Op::kLeaf) << leaf;
    }
    // As written where no NOT stands over it.
    EXPECT_EQ(Parsed("v = 1 AND EXISTS (SELECT id FROM u)")[1].kind, PredicateKind::kExists);
}

TEST_F(WhereNegationTest, AFreedSubqueryIsNotHoisted) {
    Small();
    const std::string sql = "SELECT id FROM t WHERE NOT (NOT EXISTS (SELECT id FROM u WHERE w = 9))";
    EXPECT_EQ(Local(sql), "id");
    const std::string tree = Analyzed(sql);
    const std::string flat = Analyzed("SELECT id FROM t WHERE EXISTS (SELECT id FROM u WHERE w = 9)");
    EXPECT_NE(flat.find("hoisted=1"), std::string::npos) << flat;
    EXPECT_NE(tree.find("hoisted=0"), std::string::npos) << tree;
}

// ---- R8: the refusals -----------------------------------------------------

TEST_F(WhereNegationTest, ARefusalNamesTheByteItNamed) {
    Small();
    Ok("CREATE TABLE q (id int64, span interval) BTREE");
    RefusedAt("SELECT id FROM t WHERE NOT (v = 'x' OR n = 1)", "'x'");
    RefusedAt("SELECT id FROM t WHERE NOT (n = 1 AND nosuch = 1)", "nosuch");
    RefusedAt("SELECT id FROM t WHERE NOT (v = sym)", "v = sym");
    RefusedAt("SELECT id FROM q WHERE NOT (span < CAST('1 day' AS interval))", "span <");
    RefusedAt("UPDATE t SET n = 1 WHERE NOT (nosuch != 1)", "nosuch");
    // A tree that is left is named by the NOT it stood under.
    RefusedAt("SELECT name FROM sys.tables WHERE oid > 0 AND NOT (oid = 1 AND name = 't')", "NOT");
    RefusedAt("SELECT name FROM sys.tables WHERE oid > 0 AND NOT (oid = 1 OR name LIKE 'a%')",
              "NOT");
    // A conjunct a view does not take, by its own.
    RefusedAt("SELECT name FROM sys.tables WHERE NOT (oid = 1 OR nosuch = 5)", "nosuch");
    RefusedAt("SELECT name FROM sys.tables WHERE NOT (oid = 1 OR name = 5)", "5");
    RefusedAt("SELECT name FROM sys.tables WHERE NOT (oid = fetch_id)", "oid");
    RefusedAt("SELECT name FROM sys.tables WHERE NOT (DATE(name) = '2026-01-01')", "DATE");
    // The size cap is the text's: a NOT over an OR is one group as written.
    std::string wide = "v = 0";
    for (int i = 1; i < 4096; ++i) wide += " OR v = " + std::to_string(i * 100);
    EXPECT_EQ(Local("SELECT id FROM t WHERE NOT (" + wide + ") AND id = 1"), "id\\n1");
    EXPECT_EQ(Local("SELECT id FROM t WHERE NOT (" + wide + " OR v = 1)").rfind("ERR UNSUPPORTED", 0),
              0u);
}

TEST_F(WhereNegationTest, ACatalogViewAnswersWhatItsConjunctsSay) {
    Small();
    EXPECT_EQ(Local("SELECT name FROM sys.tables WHERE NOT (name != 't')"), "name\\nt");
    EXPECT_EQ(Local("SELECT name FROM sys.columns WHERE NOT (rel_name != 'u' OR name = 'id')"),
              "name\\nw");
}

TEST_F(WhereNegationTest, ACabinsDefinitionIsReadAsWritten) {
    Small();
    EXPECT_NE(Local("CREATE CABIN ON t (NOT (n != 1))").find("OR or NOT"), std::string::npos);
    Ok("CREATE CABIN ON t (n = 1)");
}

}  // namespace
}  // namespace kds::server
