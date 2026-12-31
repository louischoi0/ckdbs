#pragma once

// Random WHERE trees and their truth on each row, computed outside the engine
// (PLAN-AC-001): every type's column pair, the rows held as ranks. Shared by the
// cells of each part of that order.

#include <algorithm>
#include <array>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "lock_family_fixture.hpp"
#include "where_constant_null_trees.hpp"

namespace kds::server {

enum class Truth { kFalse, kUnknown, kTrue };

inline Truth NotOf(Truth t) {
    return t == Truth::kUnknown ? t : t == Truth::kTrue ? Truth::kFalse : Truth::kTrue;
}
inline Truth Of(bool b) { return b ? Truth::kTrue : Truth::kFalse; }

// One type: its literals in ascending order, so a value is its rank.
struct TypeOf {
    const char* name;
    std::array<const char*, 4> literals;
    bool ordered = true;  // an interval takes `=` and `!=` alone
};

inline const std::vector<TypeOf> kTypes = {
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

    // Two or three comparisons of one column with literals, and whether no
    // value could pass them, the order taken as dense: what part C reads.
    struct OneColumn {
        Tree tree;
        bool empty = false;
    };
    OneColumn OnOneColumn(const std::string& p) {
        const std::size_t c = static_cast<std::size_t>(Pick(static_cast<int>(rank_.size())));
        const TypeOf& type = kTypes[c / 2];
        OneColumn out;
        out.tree.truth.assign(kRows, Truth::kTrue);
        // A rank `r` stands at `2r + 1`, and an even place between two of them.
        std::array<bool, 9> place;
        place.fill(true);
        const auto add = [&](const Tree& leaf) {
            out.tree.text += (out.tree.text.empty() ? "" : " AND ") + leaf.text;
            for (std::size_t r = 0; r < out.tree.truth.size(); ++r) {
                out.tree.truth[r] = std::min(out.tree.truth[r], leaf.truth[r]);
            }
        };
        for (int more = 2 + Pick(2); more > 0; --more) {
            const int form = Pick(16);
            if (form == 0) {
                add(Each(p + Column(c) + " IS NULL",
                         [&](std::size_t r) { return Of(!rank_[c][r].has_value()); }));
                out.empty |= c % 2 == 0;
                continue;
            }
            const int op = Pick(type.ordered ? 6 : 2);
            const std::string head = p + Column(c) + kOps[static_cast<std::size_t>(op)];
            if (form == 1) {
                add(Each(head + "NULL", [](std::size_t) { return Truth::kUnknown; }));
                out.empty = true;
                continue;
            }
            const int k = Pick(4);
            add(Each(head + type.literals[static_cast<std::size_t>(k)],
                     [&](std::size_t r) { return Compare(type, rank_[c][r], op, k); }));
            if (op == 1) continue;  // a `!=` is no part of a contradiction (Q6)
            for (int at = 0; at < 9; ++at) {
                const int to = 2 * Norm(type, k) + 1;
                const std::array<bool, 6> holds = {at == to, at != to, at < to,
                                                   at <= to, at > to,  at >= to};
                place[static_cast<std::size_t>(at)] =
                    place[static_cast<std::size_t>(at)] && holds[static_cast<std::size_t>(op)];
            }
        }
        out.empty |= std::none_of(place.begin(), place.end(), [](bool open) { return open; });
        return out;
    }

    // Trees under one `AND` or `OR`.
    static Tree Join(bool is_or, const std::vector<Tree>& trees) {
        Tree out;
        for (const Tree& tree : trees) {
            out.text += (out.text.empty() ? "(" : is_or ? " OR (" : " AND (") + tree.text + ")";
            if (out.truth.empty()) out.truth = tree.truth;
            for (std::size_t r = 0; r < out.truth.size(); ++r) {
                out.truth[r] = is_or ? std::max(out.truth[r], tree.truth[r])
                                     : std::min(out.truth[r], tree.truth[r]);
            }
        }
        return out;
    }

    // An `OR` of two or three branches with conjuncts in common, each branch
    // holding them at its own place, and at times a flat conjunct of the same
    // columns beside it: what part B reads.
    Tree Shared(const std::string& p) {
        const Tree common = Pick(4) == 0 ? Leaf(p) : OnOneColumn(p).tree;
        std::vector<Tree> branches;
        for (int more = 2 + Pick(2); more > 0; --more) {
            const Tree own = Any(p, 2);
            switch (Pick(4)) {
                case 0: branches.push_back(Join(false, {common, own})); break;
                case 1: branches.push_back(Join(false, {own, common})); break;
                case 2: branches.push_back(common); break;
                default:  // in common to an `OR` inside the branch
                    branches.push_back(Join(true, {Join(false, {common, own}),
                                                   Join(false, {Any(p, 1), common})}));
            }
        }
        const Tree tree = Join(true, branches);
        return Pick(3) == 0 ? Join(false, {OnOneColumn(p).tree, tree}) : tree;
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

class WhereModelTest : public LockFamilyTest {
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

}  // namespace kds::server
