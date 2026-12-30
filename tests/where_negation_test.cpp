// PLAN-AC-001-S1: `NOT` pushed to the leaves of a WHERE
// (instructions/v3.7.0/workorder-plan-ac-001-a-where-normalised.md part A;
// docs/spec/parser-v2.md I10, §5).
//
// Three things are pinned. The **answer** `[quiet-wrong]`: random trees over a
// nullable and a `NOT NULL` column of every type, each answered by the engine
// and by `Model` below, which holds the rows as ranks and shares no code with
// the engine. The **chain**: what `ANALYZE` prints is the hand-written equal's.
// And what the rewrite leaves alone: the subquery's place, the refusal's byte,
// a Cabin's definition.

#include <algorithm>
#include <array>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/parser/parser.hpp"
#include "lock_family_fixture.hpp"
#include "where_constant_null_trees.hpp"

namespace kds::server {
namespace {

enum class Truth { kFalse, kUnknown, kTrue };

Truth NotOf(Truth t) {
    return t == Truth::kUnknown ? t : t == Truth::kTrue ? Truth::kFalse : Truth::kTrue;
}
Truth Of(bool b) { return b ? Truth::kTrue : Truth::kFalse; }

// One type: its literals in ascending order, so a value is its rank.
struct TypeOf {
    const char* name;
    std::array<const char*, 4> literals;
    bool ordered = true;  // an interval takes `=` and `!=` alone
};

const std::vector<TypeOf> kTypes = {
    {"int64", {"-7", "0", "3", "900"}},
    {"int32", {"-7", "0", "3", "900"}},
    {"int8", {"-7", "0", "3", "90"}},
    {"uint64", {"0", "3", "9223372036854775807", "18446744073709551615"}},
    {"bool", {"0", "0", "1", "1"}},
    {"decimal(8,2)", {"'-1.50'", "'0.00'", "'0.01'", "'12.00'"}},
    {"decimal(30,2)", {"'-1.50'", "'0.00'", "'0.01'", "'12345678901234567890.00'"}},
    {"float64", {"-1.5", "0", "0.25", "'1e30'"}},
    {"date", {"'2025-12-31'", "'2026-01-01'", "'2026-01-02'", "'2027-01-01'"}},
    {"timestamp",
     {"'2025-12-31 23:59:59'", "'2026-01-01 00:00:00'", "'2026-01-01 00:00:01'",
      "'2027-01-01 00:00:00'"}},
    {"char(4)", {"'a'", "'ab'", "'b'", "'zz'"}},
    {"varchar(16)",
     {"'a'", "'a-value-longer-than-its-inline-cell'",
      "'a-value-longer-than-its-inline-cell-2'", "'b'"}},
    {"uuid",
     {"'00000000-0000-0000-0000-000000000001'", "'10000000-0000-0000-0000-000000000000'",
      "'a0000000-0000-0000-0000-000000000000'", "'ffffffff-ffff-ffff-ffff-ffffffffffff'"}},
    {"bytea", {"'00'", "'0001'", "'7f'", "'ff'"}},
    {"interval",
     {"CAST('1 day' AS interval)", "CAST('2 days' AS interval)", "CAST('1 month' AS interval)",
      "CAST('1 year' AS interval)"},
     false},
};

// The rows, and the statement's truth on each, computed here. Columns `c<i>`
// (NOT NULL) and `n<i>` (nullable) are of `kTypes[i]`.
class Model {
public:
    static constexpr int kRows = 24;
    static constexpr int kInner = 9;  // `e` holds ids 1..kInner

    struct Tree {
        std::string text;
        std::vector<Truth> truth;  // of each row
    };

    explicit Model(unsigned seed) : rng_(seed) {
        rank_.resize(kTypes.size() * 2);
        for (std::size_t c = 0; c < rank_.size(); ++c) {
            for (int r = 0; r < kRows; ++r) {
                const bool null = c % 2 == 1 && Pick(3) == 0;
                rank_[c].push_back(null ? std::nullopt : std::optional<int>(Pick(4)));
            }
        }
    }

    static std::string Column(std::size_t c) {
        return (c % 2 == 0 ? "c" : "n") + std::to_string(c / 2);
    }

    static std::string Create(const std::string& name, const std::string& placement) {
        std::string sql = "CREATE TABLE " + name + " (id int64 PRIMARY KEY, mark int64";
        for (std::size_t c = 0; c < kTypes.size() * 2; ++c) {
            sql += ", " + Column(c) + " " + kTypes[c / 2].name + (c % 2 == 1 ? " NULL" : "");
        }
        return sql + ") " + placement;
    }
    std::string Insert(const std::string& name, int row) const {
        std::string sql = "INSERT INTO " + name + " VALUES (" + std::to_string(row + 1) + ", 0";
        for (std::size_t c = 0; c < rank_.size(); ++c) {
            const auto& rank = rank_[c][static_cast<std::size_t>(row)];
            sql += ", " + (rank.has_value() ? std::string(kTypes[c / 2].literals[*rank]) : "NULL");
        }
        return sql + ")";
    }

    // A tree whose columns are `p`'s, a binding's prefix.
    Tree Any(const std::string& p, int depth = 4) {
        const int shape = depth == 0 ? 0 : Pick(7);
        if (shape <= 1) return Leaf(p);
        if (shape <= 4) {
            Tree x = Any(p, depth - 1);
            for (Truth& t : x.truth) t = NotOf(t);
            x.text = "NOT (" + x.text + ")";
            return x;
        }
        const bool is_or = shape == 5;
        Tree out = Any(p, depth - 1);
        out.text = "(" + out.text + ")";
        for (int more = 1 + Pick(2); more > 0; --more) {
            const Tree x = Any(p, depth - 1);
            out.text += (is_or ? " OR (" : " AND (") + x.text + ")";
            for (int r = 0; r < kRows; ++r) {
                Truth& t = out.truth[static_cast<std::size_t>(r)];
                const Truth o = x.truth[static_cast<std::size_t>(r)];
                t = is_or ? std::max(t, o) : std::min(t, o);
            }
        }
        return out;
    }

    static std::string Ids(const Tree& tree) {
        std::string out = "id";
        for (int r = 0; r < kRows; ++r) {
            if (tree.truth[static_cast<std::size_t>(r)] == Truth::kTrue) {
                out += "\\n" + std::to_string(r + 1);
            }
        }
        return out;
    }
    static int Count(const Tree& tree) {
        return static_cast<int>(std::count(tree.truth.begin(), tree.truth.end(), Truth::kTrue));
    }

private:
    int Pick(int n) { return static_cast<int>(rng_() % static_cast<unsigned>(n)); }

    template <typename F>
    static Tree Each(std::string text, F&& truth) {
        Tree out{std::move(text), {}};
        for (int r = 0; r < kRows; ++r) out.truth.push_back(truth(static_cast<std::size_t>(r)));
        return out;
    }

    static constexpr std::array<const char*, 6> kOps = {" = ", " != ", " < ", " <= ", " > ", " >= "};
    // Two literals of one type may be one value (bool's), so ranks are compared
    // through the first of its spelling.
    static int Norm(const TypeOf& type, int rank) {
        while (rank > 0 && std::string(type.literals[static_cast<std::size_t>(rank)]) ==
                               type.literals[static_cast<std::size_t>(rank - 1)]) {
            --rank;
        }
        return rank;
    }
    static Truth Compare(const TypeOf& type, std::optional<int> a, int op, std::optional<int> b) {
        if (!a.has_value() || !b.has_value()) return Truth::kUnknown;
        const int x = Norm(type, *a);
        const int y = Norm(type, *b);
        const std::array<bool, 6> holds = {x == y, x != y, x < y, x <= y, x > y, x >= y};
        return Of(holds[static_cast<std::size_t>(op)]);
    }

    Tree Leaf(const std::string& p) {
        const std::size_t c = static_cast<std::size_t>(Pick(static_cast<int>(rank_.size())));
        const TypeOf& type = kTypes[c / 2];
        const std::vector<std::optional<int>>& at = rank_[c];
        const std::string col = p + Column(c);
        const auto literal = [&](int rank) {
            return std::string(type.literals[static_cast<std::size_t>(rank)]);
        };
        const int k = Pick(4);
        const int op = Pick(type.ordered ? 6 : 2);
        // The native grammar reads an interval as time arithmetic, which the
        // list, BETWEEN and mirrored forms do not take.
        switch (Pick(type.ordered ? 12 : 3)) {
            case 0: {
                const bool null = Pick(2) == 0;
                return Each(col + (null ? " IS NULL" : " IS NOT NULL"),
                            [&](std::size_t r) { return Of(at[r].has_value() != null); });
            }
            case 1: {  // the type's other column
                const std::size_t d = c ^ 1u;
                return Each(col + kOps[static_cast<std::size_t>(op)] + p + Column(d),
                            [&](std::size_t r) { return Compare(type, at[r], op, rank_[d][r]); });
            }
            case 3: {
                const bool negated = Pick(2) == 0;
                const int hi = Pick(4);
                return Each(col + (negated ? " NOT BETWEEN " : " BETWEEN ") + literal(k) + " AND " +
                                literal(hi),
                            [&](std::size_t r) {
                                const Truth t = std::min(Compare(type, at[r], 5, k),
                                                         Compare(type, at[r], 3, hi));
                                return negated ? NotOf(t) : t;
                            });
            }
            case 4: {
                const bool negated = Pick(2) == 0;
                const bool null = Pick(4) == 0;
                const int j = Pick(4);
                return Each(col + (negated ? " NOT IN (" : " IN (") + literal(k) + ", " + literal(j) +
                                (null ? ", NULL)" : ")"),
                            [&](std::size_t r) {
                                Truth t = std::max(Compare(type, at[r], 0, k),
                                                   Compare(type, at[r], 0, j));
                                if (null) t = std::max(t, Truth::kUnknown);
                                return negated ? NotOf(t) : t;
                            });
            }
            case 5:
                return Each(col + kOps[static_cast<std::size_t>(op)] + "NULL",
                            [](std::size_t) { return Truth::kUnknown; });
            case 6:  // the literal first
                return Each(literal(k) + kOps[static_cast<std::size_t>(op)] + col,
                            [&](std::size_t r) { return Compare(type, k, op, at[r]); });
            case 7: return Subquery(p);
            case 8: return Text(p);
            case 9: {  // the tuple key, where a freed bound finds an arm
                const int id = 1 + Pick(kRows);
                return Each(p + "id" + kOps[static_cast<std::size_t>(op)] + std::to_string(id),
                            [&](std::size_t r) {
                                const int x = static_cast<int>(r) + 1;
                                const std::array<bool, 6> holds = {x == id, x != id, x < id,
                                                                   x <= id, x > id,  x >= id};
                                return Of(holds[static_cast<std::size_t>(op)]);
                            });
            }
            default:
                return Each(col + kOps[static_cast<std::size_t>(op)] + literal(k),
                            [&](std::size_t r) { return Compare(type, at[r], op, k); });
        }
    }

    // `e` holds ids 1..kInner, `m` NULL at 1 and `id` elsewhere.
    Tree Subquery(const std::string& p) {
        const std::string outer = (p.empty() ? "d." : p) + "id";
        const auto id = [](std::size_t r) { return static_cast<int>(r) + 1; };
        switch (Pick(6)) {
            case 0:
                return Each("EXISTS (SELECT id FROM e WHERE e.id = " + outer + ")",
                            [&](std::size_t r) { return Of(id(r) <= kInner); });
            case 1:
                return Each("NOT EXISTS (SELECT id FROM e WHERE NOT (e.id != " + outer + "))",
                            [&](std::size_t r) { return Of(id(r) > kInner); });
            case 2:
                return Each(p + "id IN (SELECT m FROM e)", [&](std::size_t r) {
                    return id(r) > 1 && id(r) <= kInner ? Truth::kTrue : Truth::kUnknown;
                });
            case 3:
                return Each(p + "id NOT IN (SELECT id FROM e WHERE NOT (id < 3 OR id > 5))",
                            [&](std::size_t r) { return Of(id(r) < 3 || id(r) > 5); });
            case 4:
                return Each(p + "id < (SELECT id FROM e WHERE id = 6)",
                            [&](std::size_t r) { return Of(id(r) < 6); });
            default:  // uncorrelated: hoisted where it is written flat, and there alone
                return Each("EXISTS (SELECT id FROM e WHERE id = 99)",
                            [](std::size_t) { return Truth::kFalse; });
        }
    }

    // A LIKE, or a function's comparison.
    Tree Text(const std::string& p) {
        const bool nullable = Pick(2) == 0;
        const auto column = [&](const char* type) {
            for (std::size_t i = 0; i < kTypes.size(); ++i) {
                if (std::string(kTypes[i].name) == type) return i * 2 + (nullable ? 1 : 0);
            }
            return std::size_t{0};
        };
        if (Pick(2) == 0) {
            const std::size_t c = column("varchar(16)");
            const bool negated = Pick(2) == 0;
            return Each(p + Column(c) + (negated ? " NOT LIKE 'a-%'" : " LIKE 'a-%'"),
                        [&](std::size_t r) {
                            if (!rank_[c][r].has_value()) return Truth::kUnknown;
                            const Truth t = Of(*rank_[c][r] == 1 || *rank_[c][r] == 2);
                            return negated ? NotOf(t) : t;
                        });
        }
        const std::size_t c = column("timestamp");
        const int op = Pick(6);
        return Each("DATE(" + p + Column(c) + ")" + kOps[static_cast<std::size_t>(op)] +
                        "'2026-01-01'",
                    [&](std::size_t r) -> Truth {
                        if (!rank_[c][r].has_value()) return Truth::kUnknown;
                        const int day = *rank_[c][r] == 0 ? 0 : *rank_[c][r] == 3 ? 2 : 1;
                        return Compare(kTypes[0], day, op, 1);
                    });
    }

    std::mt19937 rng_;
    std::vector<std::vector<std::optional<int>>> rank_;  // by column, then row
};

class WhereNegationTest : public LockFamilyTest {
protected:
    std::string In(Session& session, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &session).response;
    }
    void Ok(const std::string& sql) {
        const std::string reply = Local(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }

    // `e` beside `d`, the model's relation.
    void Load(const Model& model, const std::string& placement) {
        Ok(Model::Create("d", placement));
        Ok("CREATE INDEX d_by_int ON d (c0)");
        Ok("CREATE INDEX d_by_text ON d (c11, c8)");
        for (int r = 0; r < Model::kRows; ++r) Ok(model.Insert("d", r));
        Ok("CREATE TABLE e (id int64 PRIMARY KEY, m int64 NULL) " + placement);
        for (int i = 1; i <= Model::kInner; ++i) {
            Ok("INSERT INTO e VALUES (" + std::to_string(i) + ", " +
               (i == 1 ? "NULL" : std::to_string(i)) + ")");
        }
    }

    // t: ids 1..6, v = 10*id (indexed), n nullable: NULL on 2 and 5. u: 1..4.
    void Small() {
        Ok("DROP TABLE t");
        Ok("CREATE TABLE t (id int64, v int64, sym varchar, n int64 NULL) BTREE");
        Ok("CREATE INDEX t_by_v ON t (v)");
        Ok("INSERT INTO t VALUES (1, 10, 'a', 1), (2, 20, 'b', NULL), (3, 30, 'a', 3), "
           "(4, 40, 'b', 1), (5, 50, 'a', NULL), (6, 60, 'c', 6)");
        Ok("CREATE TABLE u (id int64, w int64) BTREE");
        Ok("INSERT INTO u VALUES (1, 1), (2, 2), (3, 3), (4, 4)");
    }

    // A reply's rows in one order.
    static std::vector<std::string> Sorted(const std::string& reply) {
        std::vector<std::string> rows;
        for (std::size_t from = 0; from <= reply.size();) {
            const std::size_t to = std::min(reply.find("\\n", from), reply.size());
            rows.push_back(reply.substr(from, to - from));
            from = to + 2;
        }
        std::sort(rows.begin(), rows.end());
        return rows;
    }

    // `ANALYZE`'s report less its fingerprints.
    std::string Analyzed(const std::string& sql) {
        const std::string out = Local("ANALYZE " + sql);
        EXPECT_EQ(out.rfind("analyze ", 0), 0u) << sql << " -> " << out;
        return LessToLineEnd(out, " pattern_id=");
    }
    void SameChain(const std::string& written, const std::string& equal) {
        EXPECT_EQ(Analyzed(written), Analyzed(equal)) << written;
    }
    void RefusedAt(const std::string& sql, const std::string& token) {
        const std::string reply = Local(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        const std::string byte = "byte " + std::to_string(sql.find(token));
        const std::size_t at = reply.find(byte);
        ASSERT_NE(at, std::string::npos) << sql << " -> " << reply;
        const std::string after = reply.substr(at + byte.size(), 1);
        EXPECT_TRUE(after < "0" || after > "9") << sql << " -> " << reply;
    }
};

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
        for (const char* write : {"UPDATE t SET n = 1 WHERE ", "DELETE FROM t WHERE id = 99 AND "}) {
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
