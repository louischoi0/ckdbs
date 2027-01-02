#include <cctype>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "kds/parser/kept_parse.hpp"
#include "kds/parser/parser.hpp"

// EA-S1 (`instructions/v3.5.0/workorder-ea-prepared-statement-reuse.md`):
// a kept parse bound with a statement's own literals is that statement's
// parse.
//
// **EA-R1 `[quiet-wrong]`, at the AST**: every statement of the V01 golden
// corpus and of `kExtra` below is taken apart into its `?` form - each
// literal token written `?` - and, where that form keeps a parse, the parse
// is bound with the literals it lost. The bound AST must be the text's
// parse, value for value and type for type. The comparison is `Dump`'s,
// which is written over every field of the statement kinds a parse keeps
// and is not the bind's own walk, so a position the walk missed shows as a
// hole left in the dump. Byte offsets are left out, and only they: a bound
// value's byte is the marker's in the `?` text (EA-R3), and everything
// after a marker sits at another byte than in the text.
//
// **EA-R2 at the fingerprint**: every field of the bound statement's
// fingerprint is the text's.

namespace kds::parser {
namespace {

// ---- An independent rendering of a parsed statement -----------------------

void D(std::ostream& o, const AstValue& v) {
    o << "V(" << static_cast<int>(v.type) << "," << v.int_val << ",'" << v.str_val << "',"
      << v.raw_int_text << "," << static_cast<int>(v.scale) << "," << v.dec_hi << ","
      << v.computed << ")";
}
void D(std::ostream& o, const ColumnName& c) {
    o << "C(" << c.qualifier << "." << c.name << "," << c.lens << ")";
}
void D(std::ostream& o, const SelectStmt& s);
void D(std::ostream& o, const BoolExpr& b);
void D(std::ostream& o, const std::shared_ptr<const Expr>& e);

void D(std::ostream& o, const Condition& c) {
    o << "Cond(" << static_cast<int>(c.kind) << ",";
    D(o, c.col);
    o << "," << static_cast<int>(c.op) << "," << static_cast<int>(c.rhs_kind) << ",";
    D(o, c.val);
    D(o, c.val_high);
    D(o, c.rhs_col);
    for (const auto* fn : {&c.lhs_fn, &c.rhs_fn}) {
        if (!fn->has_value()) {
            o << "fn-";
            continue;
        }
        o << "fn(" << (*fn)->name;
        for (const ColumnName& a : (*fn)->args) D(o, a);
        o << ")";
    }
    if (c.subquery != nullptr) {
        o << "sub[";
        D(o, *c.subquery);
        o << "]";
    }
    if (c.tree != nullptr) {
        o << "tree[";
        D(o, *c.tree);
        o << "]";
    }
    o << c.at_most_one << (c.val_expr != nullptr) << (c.kind_expr != nullptr) << ")";
}
void D(std::ostream& o, const BoolExpr& b) {
    o << "B(" << static_cast<int>(b.op) << ",";
    D(o, b.leaf);
    for (const BoolExpr& child : b.children) D(o, child);
    o << ")";
}
void D(std::ostream& o, const SelectItem& i) {
    o << "I(" << i.is_aggregate << static_cast<int>(i.func) << i.star_arg << i.distinct;
    D(o, i.column);
    o << " " << i.alias;
    if (i.call != nullptr) o << " " << i.call->text << i.call->call.constant->str_val;
    o << ")";
}
void D(std::ostream& o, const RelationRef& r) {
    o << "R(" << r.schema << "." << r.table_name << " " << r.alias << ")";
}
void D(std::ostream& o, const SelectStmt& s) {
    o << "Select(";
    for (const SelectItem& i : s.projection) D(o, i);
    o << s.distances;
    D(o, s.from);
    for (const JoinClause& j : s.joins) {
        D(o, j.relation);
        D(o, j.left);
        D(o, j.right);
    }
    o << s.shares_parent_names;
    for (const Condition& c : s.where) D(o, c);
    for (const SelectItem& i : s.agg_items) D(o, i);
    for (const ColumnName& c : s.group_by) D(o, c);
    for (const HavingCondition& h : s.having) {
        D(o, h.agg);
        o << static_cast<int>(h.op);
        D(o, h.val);
    }
    for (const SortKey& k : s.order_by) {
        D(o, k.key);
        o << k.descending;
    }
    o << "L" << (s.limit.has_value() ? std::to_string(*s.limit) : "-") << "O" << s.offset
      << "F" << s.lock.has_value() << ")";
}
void D(std::ostream& o, const std::shared_ptr<const Expr>& e) {
    if (e == nullptr) {
        o << "E-";
        return;
    }
    o << "E(" << static_cast<int>(e->kind) << ",";
    D(o, e->literal);
    o << e->bare_numeric << "," << e->qualifier << "." << e->column << ","
      << static_cast<int>(e->op) << ",";
    D(o, e->lhs);
    D(o, e->rhs);
    for (const auto& a : e->args) D(o, a);
    o << "T(" << e->cast_to.name << e->cast_to.has_precision << e->cast_to.precision
      << e->cast_to.scale << e->cast_to.has_width << e->cast_to.width << ")" << e->function
      << ",'" << e->subquery_sql << "'," << (e->query != nullptr) << static_cast<int>(e->agg_func)
      << e->agg_distinct << e->height << "/" << e->size;
    if (e->subquery != nullptr) {
        o << "sub[";
        D(o, *e->subquery);
        o << "]";
    }
    o << ")";
}
void D(std::ostream& o, const Assignment& a) {
    o << "A(" << a.col_name << ",";
    D(o, a.val);
    D(o, a.expr);
    o << ")";
}
void D(std::ostream& o, const Returning& r) {
    o << "Ret(";
    for (const OutputItem& i : r.items) {
        D(o, i.expr);
        o << i.alias << i.star << i.star_qualifier << "'" << i.text << "'";
    }
    o << ")";
}

std::string Dump(const Statement& stmt) {
    std::ostringstream o;
    if (const auto* s = std::get_if<SelectStmt>(&stmt)) {
        D(o, *s);
    } else if (const auto* i = std::get_if<InsertStmt>(&stmt)) {
        o << "Insert(" << i->schema << "." << i->table_name;
        for (const IndexColumnRef& c : i->columns) o << "," << c.name;
        for (const auto& row : i->rows) {
            o << "[";
            for (const AstValue& v : row) D(o, v);
            o << "]";
        }
        for (const auto& ve : i->value_exprs) {
            o << "VE" << ve.row << "," << ve.col;
            D(o, ve.expr);
        }
        o << (i->select != nullptr) << "'" << i->select_text << "'" << i->on_conflict_do_nothing
          << (i->conflict_target.empty() ? "-" : "");
        for (const IndexColumnRef& t : i->conflict_target) o << t.name << ",";
        o << i->on_conflict_do_update;
        for (const Assignment& a : i->conflict_assignments) D(o, a);
        D(o, i->returning);
        o << ")";
    } else if (const auto* u = std::get_if<UpdateStmt>(&stmt)) {
        o << "Update(" << u->schema << "." << u->table_name;
        for (const Assignment& a : u->assignments) D(o, a);
        for (const Condition& c : u->where) D(o, c);
        D(o, u->returning);
        o << ")";
    } else if (const auto* d = std::get_if<DeleteStmt>(&stmt)) {
        o << "Delete(" << d->schema << "." << d->table_name;
        for (const Condition& c : d->where) D(o, c);
        D(o, d->returning);
        o << ")";
    } else {
        o << "other";
    }
    return o.str();
}

// ---- A statement taken apart into its `?` form ----------------------------

struct Apart {
    std::string holes;  // the text, each literal token written `?`
    std::vector<HoleValue> values;
    std::vector<std::uint32_t> offsets;  // each `?`'s byte in `holes`
};

std::optional<Apart> TakeApart(const std::string& sql) {
    Apart out;
    Lexer lexer(sql);
    std::size_t copied = 0;
    for (Token tok = lexer.Next(); tok.type != TokenType::kEof; tok = lexer.Next()) {
        // A statement already holding a `?` has no text form to compare with.
        if (tok.type == TokenType::kError || tok.type == TokenType::kParam) return std::nullopt;
        if (tok.type != TokenType::kIntLit && tok.type != TokenType::kNumLit &&
            tok.type != TokenType::kStrLit) {
            continue;
        }
        out.holes += sql.substr(copied, tok.byte_offset - copied);
        out.offsets.push_back(static_cast<std::uint32_t>(out.holes.size()));
        out.holes += "?";
        copied = tok.byte_offset + tok.length;
        if (tok.type == TokenType::kStrLit) {
            out.values.push_back(HoleValueOfString(std::string(tok.text)));
        } else {
            auto v = HoleValueOfLiteral(tok.text);
            if (!v.ok()) return std::nullopt;
            out.values.push_back(std::move(v.value()));
        }
    }
    out.holes += sql.substr(copied);
    return out;
}

// What the comparison found for one statement: whether its `?` form kept a
// parse, and the failure text where the bound statement is not the text's.
struct Verdict {
    bool kept = false;
    std::string failure;
};

Verdict Compare(const std::string& sql) {
    Verdict out;
    auto apart = TakeApart(sql);
    if (!apart.has_value()) return out;
    auto kept = KeptParse::Of(apart->holes);
    if (!kept.has_value()) return out;
    out.kept = true;
    // KWP's bind splices each value's text at its hole's byte, in this order.
    if (kept->hole_offsets() != apart->offsets) {
        out.failure = "the holes' bytes are not the markers', in the text's order";
        return out;
    }
    auto bound = Bind(std::make_shared<const KeptParse>(std::move(*kept)),
                      std::move(apart->values), sql);
    Parser parser(sql);
    auto parsed = parser.Parse();
    if (!bound.ok()) {  // the text answers it, which must refuse too
        if (parsed.ok()) out.failure = "bind refused: " + bound.status().message();
        return out;
    }
    if (!parsed.ok()) {
        out.failure = "the text refuses what the kept parse binds: " + parsed.status().message();
        return out;
    }
    const std::string want = Dump(parsed.value());
    const std::string got = Dump(bound.value()->Materialize());
    if (want != got) out.failure = "AST differs:\n text  " + want + "\n bound " + got;
    const auto fp = parser.fingerprint();
    const Fingerprint b = bound.value()->fingerprint();
    if (!fp.has_value() || fp->pattern_id != b.pattern_id || fp->fetch_id != b.fetch_id ||
        fp->arg_hash != b.arg_hash || fp->literal_count != b.literal_count ||
        fp->param_count != b.param_count) {
        out.failure += " fingerprint differs";
    }
    return out;
}

std::vector<std::string> CorpusStatements() {
    std::ifstream in(KDS_PARSER_CORPUS);
    EXPECT_TRUE(in.is_open());
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        std::size_t pos = 0;
        auto skip_space = [&] {
            while (pos < line.size() && std::isspace(static_cast<unsigned char>(line[pos]))) ++pos;
        };
        skip_space();
        if (pos >= line.size() || line[pos] == '#') continue;
        for (int field = 0; field < 4; ++field) {
            while (pos < line.size() && !std::isspace(static_cast<unsigned char>(line[pos]))) ++pos;
            skip_space();
        }
        std::string sql;
        for (std::size_t i = pos; i < line.size(); ++i) {
            if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == 'n') {
                sql.push_back('\n');
                ++i;
            } else {
                sql.push_back(line[i]);
            }
        }
        if (!sql.empty()) out.push_back(sql);
    }
    return out;
}

// Shapes the corpus holds few of: every value position the walk reaches.
const char* const kExtra[] = {
    // TMPL-AA-001-S3: a compared value's integer arithmetic, folded alike.
    "SELECT * FROM t WHERE id = 5 * 100 + 99",
    "SELECT * FROM t WHERE id >= 7 * 1000000000 + 10000000 AND id <= 7 * 1000000000 + 19999999",
    "UPDATE t SET v = 1 WHERE id BETWEEN 3 * 100 AND 3 * 100 + 99",
    "DELETE FROM t WHERE id = 2 * (3 + 4) - 1 AND v = 10 % 3",
    "SELECT * FROM t WHERE id = 5 -1",
    "SELECT * FROM t WHERE (id = 2 + 2 OR v = 9 / 2)",
    "SELECT * FROM t WHERE id = 5",
    "SELECT a, b FROM t WHERE a = -7 AND b != 'x' AND c >= 12.50",
    "SELECT * FROM t WHERE id IN (1, 2, 3) AND v NOT IN ('a', 'b')",
    "SELECT * FROM t WHERE v BETWEEN 3 AND 9 AND w NOT BETWEEN 1.5 AND 2.5",
    "SELECT * FROM t WHERE name LIKE 'ab%' OR (v = 1 AND NOT w = 2)",
    "SELECT * FROM t WHERE NOT (v < 5 OR v > 9 OR name LIKE 'ab%') AND w = 3",
    "UPDATE t SET v = 1 WHERE NOT (id != 7 OR w IN (3, 4))",
    "SELECT * FROM a JOIN b ON a.x = b.y WHERE a.id = 10 AND b.v < 3",
    "SELECT * FROM t WHERE v IN (SELECT w FROM u WHERE z = 4)",
    "SELECT * FROM t WHERE EXISTS (SELECT 1 FROM u WHERE u.k = 2)",
    "SELECT v, COUNT(*) FROM t WHERE id > 0 GROUP BY v HAVING COUNT(*) > 3",
    "SELECT * FROM t WHERE d = '2026-01-31' AND ts < '2026-01-31 10:00:00'",
    "SELECT * FROM t WHERE id = 5 FOR UPDATE",
    // AUDIT_001 23-5: a count and a pattern.
    "SELECT * FROM t WHERE id > 5 ORDER BY id LIMIT 10",
    "SELECT * FROM t WHERE id > 5 ORDER BY id LIMIT 10 OFFSET 3",
    "SELECT * FROM t OFFSET 0",
    "SELECT * FROM t LIMIT 18446744073709551615",
    "SELECT * FROM t WHERE name NOT LIKE 'ab%' LIMIT 0",
    "DELETE FROM t WHERE name LIKE 'ab%'",
    "SELECT * FROM t WHERE id = 18446744073709551615",
    "UPDATE t SET v = 5, w = 'x' WHERE id = 9",
    "UPDATE t SET v = v + 1.5, w = w || 'y' WHERE id = 9",
    "UPDATE t SET v = CASE WHEN v > 3 THEN 1 ELSE 2 END WHERE id = 1",
    "UPDATE t SET v = COALESCE(w, 4), x = GREATEST(v, 2, 3) WHERE id = 1",
    "UPDATE t SET v = 3 * (w - 2) WHERE id IN (1, 2)",
    "UPDATE t SET v = CAST(7 AS int64) WHERE id = 1",
    "UPDATE t SET v = (SELECT MAX(w) FROM u WHERE k = 3) WHERE id = 1",
    "UPDATE t SET v = 1 WHERE id = 1 RETURNING v + 1",
    "DELETE FROM t WHERE id = 3",
    "DELETE FROM t WHERE v BETWEEN 1 AND 2 RETURNING id",
    "INSERT INTO t VALUES (1, 'a', 2.25)",
    "INSERT INTO t VALUES (1, 'a'), (2, 'b'), (3, 'c')",
    "INSERT INTO t (v, w) VALUES (5, 6 + 1)",
    "INSERT INTO t VALUES (1, 'a') ON CONFLICT (id) DO UPDATE SET v = 3, w = EXCLUDED.w",
    "INSERT INTO t VALUES (1, 2) ON CONFLICT DO NOTHING",
    "INSERT INTO t SELECT * FROM u WHERE k = 1",
    "SELECT * FROM t WHERE v = 'it''s'",
    "UPDATE t SET v = CASE -5 WHEN 1 THEN 10 ELSE 20 END WHERE id = 1",
    "UPDATE t SET v = w - -5, x = w * -3 WHERE id = -1",
    "INSERT INTO t VALUES (-1 + 2, -2.50 * 3, 'x' || 'y')",
};

TEST(KeptParseTest, ArgumentHashOfIsTheLexersFoldOverTheCorpus) {
    std::size_t checked = 0;
    for (const std::string& sql : CorpusStatements()) {
        const auto fp = FingerprintOf(sql);
        if (!fp.has_value()) continue;
        const auto args = ArgumentsOf(sql);
        EXPECT_EQ(ArgumentHashOf(args, fp->list_arg_hash), fp->arg_hash) << sql;
        ++checked;
    }
    EXPECT_GT(checked, 150u);
}

TEST(KeptParseTest, EveryBoundStatementIsItsTextsParse) {
    std::size_t kept = 0;
    std::vector<std::string> statements = CorpusStatements();
    for (const char* extra : kExtra) statements.emplace_back(extra);
    for (const std::string& sql : statements) {
        const Verdict v = Compare(sql);
        if (v.kept) ++kept;
        EXPECT_TRUE(v.failure.empty()) << sql << "\n" << v.failure;
    }
    // Not vacuous: most accepted statements of both sets keep a parse.
    EXPECT_GT(kept, 120u);
}

TEST(KeptParseTest, EachShapeOfTheExtraSetKeepsWhereTheHeaderSaysItDoes) {
    // Kept: every value position the walk reaches.
    for (const char* sql : {"SELECT * FROM t WHERE id = 5",
                            "SELECT * FROM t WHERE v IN (SELECT w FROM u WHERE z = 4)",
                            "UPDATE t SET v = v + 1.5, w = w || 'y' WHERE id = 9",
                            "INSERT INTO t VALUES (1, 'a') ON CONFLICT (id) DO UPDATE SET v = 3, "
                            "w = EXCLUDED.w",
                            "SELECT * FROM t LIMIT 5",
                            "SELECT * FROM t WHERE id > 5 ORDER BY id LIMIT 10 OFFSET 3",
                            "SELECT * FROM t WHERE name LIKE 'ab%'"}) {
        EXPECT_TRUE(Compare(sql).kept) << sql;
    }
    // Not kept: a hole the walk does not reach - a RETURNING item, a SET
    // value's scalar subquery, the query grammar's source - and a form the
    // native grammar does not read with a hole in it.
    for (const char* sql : {"UPDATE t SET v = 1 WHERE id = 1 RETURNING v + 1",
                            "UPDATE t SET v = (SELECT MAX(w) FROM u WHERE k = 3) WHERE id = 1",
                            "INSERT INTO t SELECT * FROM u WHERE k = 1",
                            // A call's constant, wherever the call stands.
                            "SELECT id, l2_distance(v, '[1]') FROM t WHERE id = 5",
                            "SELECT id FROM t WHERE id = 5 ORDER BY l2_distance(v, '[1]')",
                            "DELETE FROM t WHERE id = 5 AND l2_distance(v, '[1]') < 2",
                            // `CASE -5 WHEN` is the column `case` minus 5 to
                            // the grammar, `CASE ? WHEN` a simple CASE.
                            "UPDATE t SET v = CASE -5 WHEN 1 THEN 10 ELSE 20 END WHERE id = 1"}) {
        EXPECT_FALSE(Compare(sql).kept) << sql;
    }
}

// What the grammar refuses after `LIMIT`, `OFFSET` and `LIKE` the bind refuses
// too, and its text is then what answers (`BindKept`).
TEST(KeptParseTest, ACountsAndAPatternsHoleTakeWhatTheGrammarTakes) {
    const auto binds = [](const char* sql, const char* literal) {
        auto kept = KeptParse::Of(sql);
        EXPECT_TRUE(kept.has_value()) << sql;
        auto value = HoleValueOfLiteral(literal);
        EXPECT_TRUE(value.ok()) << literal;
        if (!kept.has_value() || !value.ok()) return false;
        return Bind(std::make_shared<const KeptParse>(std::move(*kept)), {value.value()}, "").ok();
    };
    for (const char* sql : {"SELECT * FROM t LIMIT ?", "SELECT * FROM t OFFSET ?"}) {
        EXPECT_TRUE(binds(sql, "0")) << sql;
        EXPECT_TRUE(binds(sql, "18446744073709551615")) << sql;
        EXPECT_FALSE(binds(sql, "18446744073709551616")) << sql;
        EXPECT_FALSE(binds(sql, "-1")) << sql;
        EXPECT_FALSE(binds(sql, "1.5")) << sql;
        EXPECT_FALSE(binds(sql, "'5'")) << sql;
    }
    EXPECT_TRUE(binds("SELECT * FROM t WHERE name LIKE ?", "'a%'"));
    EXPECT_FALSE(binds("SELECT * FROM t WHERE name LIKE ?", "5"));
    EXPECT_FALSE(binds("SELECT * FROM t WHERE name LIKE ?", "1.5"));
}

// A literal of the select list beside a hole of the WHERE: the bind's
// arguments and its hash are the substituted text's.
TEST(KeptParseTest, ASelectListsLiteralIsHashedAndIsNoArgument) {
    const std::string head = "SELECT id, l2_distance(v, '[1]') FROM t WHERE id = ";
    auto kept = KeptParse::Of(head + "?");
    ASSERT_TRUE(kept.has_value());
    auto id = HoleValueOfLiteral("7");
    ASSERT_TRUE(id.ok());
    const std::string text = head + "7";
    auto bound = Bind(std::make_shared<const KeptParse>(std::move(*kept)), {id.value()}, text);
    ASSERT_TRUE(bound.ok());
    ASSERT_EQ(bound.value()->arguments().size(), 1u);
    EXPECT_EQ(bound.value()->arguments()[0].text, "7");
    EXPECT_TRUE(bound.value()->arguments() == ArgumentsOf(text));
    const auto lexed = FingerprintOf(text);
    ASSERT_TRUE(lexed.has_value());
    EXPECT_EQ(bound.value()->fingerprint().arg_hash, lexed->arg_hash);
    EXPECT_EQ(bound.value()->fingerprint().literal_count, lexed->literal_count);
    EXPECT_NE(lexed->arg_hash,
              FingerprintOf("SELECT id, l2_distance(v, '[2]') FROM t WHERE id = 7")->arg_hash);
}

TEST(KeptParseTest, AHoleAgainstAByteItCouldFuseWithKeepsNoParse) {
    for (const char* sql : {"UPDATE t SET v = 100 -? WHERE id = 1", "SELECT * FROM t WHERE v = ?1",
                            "SELECT * FROM t WHERE v =?.5", "SELECT * FROM t WHERE v = ??"}) {
        EXPECT_FALSE(KeptParse::Of(sql).has_value()) << sql;
    }
    EXPECT_TRUE(KeptParse::Of("UPDATE t SET v = 100 - ? WHERE id = ?").has_value());
    EXPECT_TRUE(KeptParse::Of("SELECT * FROM t WHERE v=?").has_value());
}

TEST(KeptParseTest, AQuoteBindsAndTheMarkersByteIsTheValues) {
    auto kept = KeptParse::Of("SELECT * FROM t WHERE name = ? AND id = ?");
    ASSERT_TRUE(kept.has_value());
    ASSERT_EQ(kept->holes(), 2u);
    auto id = HoleValueOfLiteral("7");
    ASSERT_TRUE(id.ok());
    auto bound = Bind(std::make_shared<const KeptParse>(std::move(*kept)),
                      {HoleValueOfString("O'Brien"), id.value()}, "unused");
    ASSERT_TRUE(bound.ok());
    const Statement stmt = bound.value()->Materialize();
    const auto& select = std::get<SelectStmt>(stmt);
    ASSERT_EQ(select.where.size(), 2u);
    EXPECT_EQ(select.where[0].val.type, ValueType::kStr);
    EXPECT_EQ(select.where[0].val.str_val, "O'Brien");
    EXPECT_EQ(select.where[0].val.byte_offset, 29u) << "the marker's byte (EA-R3)";
    EXPECT_EQ(select.where[1].val.int_val, 7);
    EXPECT_EQ(bound.value()->arguments().size(), 2u);
    EXPECT_EQ(bound.value()->arguments()[0].text, "O'Brien");
}

// A write's own form: the SET expressions stay the kept parse's nodes, their
// holes answered by `expr_holes`, and every other value is filled.
TEST(KeptParseTest, AWritesFormFillsEveryValueButTheSetExpressions) {
    auto kept = KeptParse::Of("UPDATE t SET a = ?, b = b + ? WHERE id = ?");
    ASSERT_TRUE(kept.has_value());
    const auto shared = std::make_shared<const KeptParse>(std::move(*kept));
    auto bound = Bind(shared, {HoleValueOfInteger(1, "1"), HoleValueOfInteger(2, "2"),
                               HoleValueOfInteger(3, "3")}, "unused");
    ASSERT_TRUE(bound.ok());
    const Statement stmt = bound.value()->MaterializeWrite();
    const auto& update = std::get<UpdateStmt>(stmt);
    const auto& held = std::get<UpdateStmt>(shared->statement());
    EXPECT_EQ(update.assignments[0].val.int_val, 1);
    EXPECT_EQ(update.where[0].val.int_val, 3);
    EXPECT_EQ(update.assignments[1].expr, held.assignments[1].expr) << "shared, not copied";
    EXPECT_EQ(update.expr_holes, &bound.value()->values);
    const AstValue& hole = update.assignments[1].expr->rhs->literal;
    ASSERT_EQ(hole.type, ValueType::kParam);
    EXPECT_EQ(ValueOfHole(hole, *update.expr_holes).int_val, 2);
    EXPECT_EQ(ValueOfHole(hole, *update.expr_holes).byte_offset, 28u);
    // Nothing was written through to the parse every other bind reads.
    EXPECT_EQ(held.assignments[0].val.type, ValueType::kParam);
    EXPECT_EQ(held.expr_holes, nullptr);
    // The full form names no hole.
    EXPECT_EQ(std::get<UpdateStmt>(bound.value()->Materialize()).expr_holes, nullptr);
}

// A copy filled again is a bind's own copy, whatever filled it before, each
// value at its marker's byte.
TEST(KeptParseTest, AnUpdateFilledAgainIsItsBindsOwnCopy) {
    const auto filled = [](FilledUpdate& into, const std::shared_ptr<const KeptParse>& parse,
                           std::vector<HoleValue> values) {
        auto bound = Bind(parse, std::move(values), "unused");
        ASSERT_TRUE(bound.ok());
        const UpdateStmt* update = bound.value()->FillUpdate(into);
        ASSERT_NE(update, nullptr);
        EXPECT_EQ(update->expr_holes, &bound.value()->values);
        const Statement own = bound.value()->MaterializeWrite();
        EXPECT_EQ(Dump(*into.stmt), Dump(own));
        EXPECT_EQ(update->where[0].val.byte_offset,
                  std::get<UpdateStmt>(own).where[0].val.byte_offset);
        EXPECT_NE(update->where[0].val.byte_offset, 0u);
    };
    auto kept = KeptParse::Of(
        "UPDATE t SET a = ?, b = b + ?, c = 3 WHERE id = ? AND n BETWEEN ? AND ? RETURNING a");
    ASSERT_TRUE(kept.has_value());
    const auto shared = std::make_shared<const KeptParse>(std::move(*kept));
    const auto of = [](const char* literal) { return HoleValueOfLiteral(literal).value(); };
    FilledUpdate into;
    filled(into, shared, {of("1"), of("2"), of("3"), of("4"), of("5")});
    filled(into, shared, {of("'text'"), of("1.5"), of("-7"), of("99999999999999999999"), of("0")});
    filled(into, shared, {of("2.50"), of("'x'"), of("8"), of("''"), of("9")});
    // A computed value is filled as a hole is, from each bind's own holes.
    kept = KeptParse::Of(
        "UPDATE t SET a = ?, b = b + ? WHERE id = ? / 10 AND n BETWEEN ? * 2 AND 7 - (?)");
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(kept->holes(), 5u);
    EXPECT_EQ(kept->values(), 8u);
    FilledUpdate computed;
    const auto sums = std::make_shared<const KeptParse>(std::move(*kept));
    filled(computed, sums, {of("1"), of("2"), of("39"), of("4"), of("5")});
    EXPECT_EQ(std::get<UpdateStmt>(*computed.stmt).where[0].val.int_val, 3);
    filled(computed, sums, {of("'a'"), of("2.5"), of("-70"), of("6"), of("-9")});
    EXPECT_EQ(std::get<UpdateStmt>(*computed.stmt).where[0].val.int_val, -7);
    EXPECT_EQ(std::get<UpdateStmt>(*computed.stmt).where[1].val.int_val, 12);
    EXPECT_EQ(std::get<UpdateStmt>(*computed.stmt).where[1].val_high.int_val, 16);
    // Nothing was written through to the parse.
    EXPECT_EQ(std::get<UpdateStmt>(shared->statement()).where[0].val.type, ValueType::kParam);
    // What it does not fill in place.
    for (const char* sql :
         {"DELETE FROM t WHERE id = ?", "UPDATE t SET a = 1 WHERE id = ? OR n = ?",
          "UPDATE t SET a = 1 WHERE id IN (SELECT id FROM u WHERE n = ?)"}) {
        auto other = KeptParse::Of(sql);
        ASSERT_TRUE(other.has_value()) << sql;
        std::vector<HoleValue> values(other->holes(), of("5"));
        auto bound = Bind(std::make_shared<const KeptParse>(std::move(*other)), std::move(values),
                          "unused");
        ASSERT_TRUE(bound.ok()) << sql;
        FilledUpdate none;
        EXPECT_EQ(bound.value()->FillUpdate(none), nullptr) << sql;
    }
}

// A vector's bytes are taken where the hole is a column's whole value and
// nowhere else, and what reads the argument reads its text.
TEST(KeptParseTest, AVectorsBytesAreTakenOnlyWhereAWriteGivesAColumnTheHole) {
    const std::vector<std::pair<std::string, std::vector<bool>>> cases = {
        {"INSERT INTO t VALUES (?, ?), (1, ?)", {true, true, true}},
        {"INSERT INTO t (v, id) VALUES (?, ?) RETURNING v", {true, true}},
        {"INSERT INTO t VALUES (?, ?) ON CONFLICT DO NOTHING", {true, true}},
        {"INSERT INTO t VALUES (?, ?) ON CONFLICT (id) DO UPDATE SET v = ?", {false, false, false}},
        {"UPDATE t SET v = ?, n = n + ? WHERE w = ?", {true, false, false}},
        {"DELETE FROM t WHERE v = ?", {false}},
        {"SELECT id FROM t WHERE v = ?", {false}},
    };
    for (const auto& [sql, want] : cases) {
        const auto kept = KeptParse::Of(sql);
        if (!kept.has_value()) {
            ADD_FAILURE() << sql << " keeps no parse";
            continue;
        }
        ASSERT_EQ(kept->holes(), want.size()) << sql;
        for (std::size_t i = 0; i < want.size(); ++i) EXPECT_EQ(kept->TakesBytes(i), want[i]) << sql << i;
    }
}

TEST(KeptParseTest, ACountThatDisagreesIsRefused) {
    auto kept = KeptParse::Of("SELECT * FROM t WHERE id = ?");
    ASSERT_TRUE(kept.has_value());
    auto bound = Bind(std::make_shared<const KeptParse>(std::move(*kept)), {}, "");
    EXPECT_FALSE(bound.ok());
}

TEST(KeptParseTest, AnIntegerNotLexedIsTheValueTheLexerReads) {
    for (const std::int64_t n : {std::int64_t{0}, std::int64_t{7}, std::int64_t{-7},
                                 std::numeric_limits<std::int64_t>::max(),
                                 std::numeric_limits<std::int64_t>::min()}) {
        const std::string digits = std::to_string(n);
        auto lexed = HoleValueOfLiteral(digits);
        ASSERT_TRUE(lexed.ok()) << digits;
        const HoleValue direct = HoleValueOfInteger(n, digits);
        EXPECT_EQ(direct.value.type, lexed.value().value.type) << digits;
        EXPECT_EQ(direct.value.int_val, lexed.value().value.int_val) << digits;
        EXPECT_EQ(direct.value.raw_int_text, lexed.value().value.raw_int_text) << digits;
        EXPECT_EQ(direct.bare_numeric, lexed.value().bare_numeric) << digits;
    }
}

TEST(KeptParseTest, ALiteralIsReadAsTheLexerReadsIt) {
    auto wide = HoleValueOfLiteral("18446744073709551615");
    ASSERT_TRUE(wide.ok());
    EXPECT_EQ(wide.value().value.int_val, -1) << "the lexer's wrap";
    EXPECT_EQ(wide.value().value.raw_int_text, "18446744073709551615");
    auto numeric = HoleValueOfLiteral("-12.50");
    ASSERT_TRUE(numeric.ok());
    EXPECT_EQ(numeric.value().value.type, ValueType::kStr);
    EXPECT_EQ(numeric.value().value.str_val, "-12.50");
    EXPECT_TRUE(numeric.value().bare_numeric);
    auto date = HoleValueOfLiteral("'2026-01-27'");
    ASSERT_TRUE(date.ok());
    EXPECT_EQ(date.value().value.str_val, "2026-01-27");
    EXPECT_FALSE(date.value().bare_numeric);
    for (const char* bad : {"", "-", "1.", ".5", "1e5", "1 2", "NULL", "x"}) {
        EXPECT_FALSE(HoleValueOfLiteral(bad).ok()) << bad;
    }
}

TEST(KeptParseTest, ATextPastTheCapKeepsNoParse) {
    std::string sql = "SELECT * FROM t WHERE id = ? AND name = '";
    sql.append(KeptParse::kMaxText, 'x');
    sql += "'";
    EXPECT_FALSE(KeptParse::Of(sql).has_value()) << "EA-R6";
}

// ---- EM's C3: the arguments a parse collects -----------------------------
//
// A parse asked to collect gives `ArgumentsOf` of its text, kind for kind and
// byte for byte, whenever it succeeds: what an administrator's plan reads as
// `ARG(k)` (`exec/plan_rule.hpp`) is then the same from the parse as from a
// second lex, so a plan chooses the same variant either way. The dispatcher
// checks the same equality at every plan-governed compile of a debug build.

TEST(KeptParseTest, ACollectingParseGivesArgumentsOfItsText) {
    std::vector<std::string> statements = CorpusStatements();
    for (const char* extra : kExtra) statements.emplace_back(extra);
    std::size_t compared = 0;
    for (const std::string& sql : statements) {
        Parser parser(sql);
        parser.CollectArguments();
        if (!parser.Parse().ok()) continue;
        ASSERT_NE(parser.arguments(), nullptr);
        EXPECT_TRUE(*parser.arguments() == ArgumentsOf(sql)) << sql;
        ++compared;
    }
    EXPECT_GT(compared, 200u);  // a `?` text parses only with holes admitted
    Parser unasked("SELECT * FROM t WHERE id = 1");
    ASSERT_TRUE(unasked.Parse().ok());
    EXPECT_EQ(unasked.arguments(), nullptr);
}

// TMPL-AA-001-S3: a value's arithmetic over a hole is folded at the bind,
// standing at its operator's byte and never a hole's, which is where
// `value_offsets` says a chain finds it, and its refusal is the bind's as it
// is the text's parse's.
TEST(KeptParseTest, AValuesArithmeticOverAHoleIsFoldedAtTheBindAtItsOperatorsByte) {
    const std::string sql = "SELECT * FROM t WHERE id = ? % 1000";
    auto kept = KeptParse::Of(sql);
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(kept->hole_offsets(), (std::vector<std::uint32_t>{27}));
    EXPECT_EQ(kept->value_offsets(), (std::vector<std::uint32_t>{0, 29}));
    auto shared = std::make_shared<const KeptParse>(std::move(*kept));
    const std::pair<const char*, std::int64_t> runs[] = {{"5", 5}, {"1005", 5}, {"-7", -7}};
    for (const auto& [arg, want] : runs) {
        auto v = HoleValueOfLiteral(arg);
        ASSERT_TRUE(v.ok());
        auto bound = Bind(shared, {v.value()}, "unused");
        ASSERT_TRUE(bound.ok()) << bound.status().message();
        const Statement stmt = bound.value()->Materialize();
        const Condition& c = std::get<SelectStmt>(stmt).where.at(0);
        EXPECT_EQ(c.val_expr, nullptr);
        EXPECT_EQ(c.val.type, ValueType::kInt);
        EXPECT_EQ(c.val.int_val, want) << arg;
        EXPECT_EQ(c.val.byte_offset, sql.find('%'));
        EXPECT_NE(c.val.byte_offset, sql.find('?'));
    }
    auto zero = HoleValueOfLiteral("0");
    ASSERT_TRUE(zero.ok());
    auto divided = KeptParse::Of("SELECT * FROM t WHERE id = 10 / ?");
    ASSERT_TRUE(divided.has_value());
    auto refused =
        Bind(std::make_shared<const KeptParse>(std::move(*divided)), {zero.value()}, "u");
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(refused.status().code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(Parse("SELECT * FROM t WHERE id = 10 / 0").status().message(),
              refused.status().message());
}

// Both bounds of a BETWEEN, bound twice from one kept parse: the high bound's
// expression shares its member with a compared time arithmetic, and is folded
// only because the condition's kind says whose it is.
TEST(KeptParseTest, ABetweensBoundsAreFoldedAtEachBind) {
    for (const char* sql : {"SELECT * FROM t WHERE id BETWEEN ? * 100 AND ? * 100 + 99",
                            "SELECT * FROM t WHERE id NOT BETWEEN ? * 100 AND ? * 100 + 99"}) {
        auto kept = KeptParse::Of(sql);
        ASSERT_TRUE(kept.has_value()) << sql;
        auto shared = std::make_shared<const KeptParse>(std::move(*kept));
        for (const std::int64_t n : {3, 7}) {
            auto v = HoleValueOfLiteral(std::to_string(n));
            ASSERT_TRUE(v.ok());
            auto bound = Bind(shared, {v.value(), v.value()}, "unused");
            ASSERT_TRUE(bound.ok()) << bound.status().message();
            const Statement stmt = bound.value()->Materialize();
            const Condition& conjunct = std::get<SelectStmt>(stmt).where.at(0);
            // Negated, it is a tree's leaf.
            const BoolExpr* node = conjunct.tree.get();
            while (node != nullptr && !node->children.empty()) node = &node->children.front();
            const Condition& c = node != nullptr ? node->leaf : conjunct;
            ASSERT_EQ(c.kind, PredicateKind::kBetween) << sql;
            EXPECT_EQ(c.val_expr, nullptr);
            EXPECT_EQ(c.kind_expr, nullptr);
            EXPECT_EQ(c.val.int_val, n * 100) << sql;
            EXPECT_EQ(c.val_high.int_val, n * 100 + 99) << sql;
        }
    }
}

}  // namespace
}  // namespace kds::parser
