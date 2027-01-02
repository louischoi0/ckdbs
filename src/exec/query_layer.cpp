#include "kds/exec/query_layer.hpp"
#include "kds/exec/view_absorb.hpp"

// The query layer (BU-S4); `query_layer.hpp` states its contract.
//
// **Compile, then execute.** A `parser::Query` is compiled once into a
// `CompiledQuery` tree - every relation described, every expression typed,
// every `WHERE` term either handed to its relation's walk or kept as a
// residual - before any row is read. Execution then walks the tree; a
// correlated subquery is executed once per outer row against the same
// compiled tree, an uncorrelated one once per statement.
//
// **One evaluation row per context**: the row an expression reads is the
// context's own columns followed by the enclosing query's evaluation row,
// so a column a subquery resolves outward is `own width + its index there`.
// A block's own columns are its joined relations' (the "wide" row) for
// `ON`, `WHERE` and an ungrouped select list, and its group row - keys,
// then aggregates - for a grouped select list, `HAVING` and `ORDER BY`.
//
// No locks or atomics: one statement's state, on its own thread.

#include <algorithm>
#include <cctype>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>

#include "kds/base/int128.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/functions.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/parser/parser.hpp"

namespace kds::exec {

namespace {

using parser::AggFunc;
using parser::AstValue;
using parser::Expr;
using parser::ExprOp;
using parser::JoinKind;
using parser::Query;
using parser::QueryBlock;
using parser::ValueType;
using Row = std::vector<AstValue>;

std::string At(std::uint32_t byte) { return " (byte " + std::to_string(byte) + ")"; }

SetType Concrete(std::uint32_t type_val, std::uint32_t len) {
    SetType t;
    t.kind = SetType::Kind::kConcrete;
    t.type_val = type_val;
    t.len = len;
    return t;
}

bool IsText(std::uint32_t t) { return TypeFamilyOf(t) == TypeFamily::kText; }
bool IsDecimalType(std::uint32_t t) {
    return t == catalog::kTypeValDecimal || t == catalog::kTypeValDecimalWide;
}
bool IsNull(const AstValue& v) { return v.type == ValueType::kNull; }
bool IsTrue(const AstValue& v) { return v.type == ValueType::kInt && v.int_val != 0; }

// ---- Values as keys --------------------------------------------------------

// Appends a value's identity to `out`: equal values - two NULLs included,
// as grouping, DISTINCT and the set operations need - append equal bytes.
Status AppendKey(std::string& out, const AstValue& v, const SetType& t) {
    auto key = OrderKeyOf(t.type_val, v);
    if (!key.ok()) return key.status();
    const OrderKey& k = key.value();
    if (k.is_null) {
        out.push_back('\0');
    } else if (k.is_str) {
        out.push_back('\2');
        const std::uint32_t n = static_cast<std::uint32_t>(k.str.size());
        out.append(reinterpret_cast<const char*>(&n), sizeof n);
        out += k.str;
    } else {
        out.push_back('\1');
        out.append(reinterpret_cast<const char*>(&k.num), sizeof k.num);
    }
    return Status::OK();
}

StatusOr<std::string> KeyOf(const Row& row, std::size_t from, std::size_t count,
                            const std::vector<SetType>& types) {
    std::string out;
    for (std::size_t i = 0; i < count; ++i) {
        if (Status s = AppendKey(out, row[from + i], types[i]); !s.ok()) return s;
    }
    return out;
}

// ---- Numbers ---------------------------------------------------------------

StatusOr<Int128> NumberOf(const AstValue& v) {
    switch (v.type) {
        case ValueType::kInt:
        case ValueType::kDecimal: return static_cast<Int128>(v.int_val);
        case ValueType::kDecimalWide: return Int128FromHalves(v.dec_hi, v.int_val);
        default: return Status::Corruption("an aggregate read a value that is not a number");
    }
}

// A SUM's or AVG's answer `v` as a value of `t` (an int64 or a decimal).
// No precision bound: the accumulator was checked at every addition
// (int64, int128 for a DECIMAL128), and the native fold answers any sum
// that fits it - a decimal(18) SUM may carry 19 digits there too
// (`AggregateOutputType`, aggregate.md AG3).
AstValue AggregateValue(Int128 v, const SetType& t) {
    AstValue out;
    if (t.type_val == catalog::kTypeValDecimalWide) {
        out.type = ValueType::kDecimalWide;
        out.int_val = Int128Low(v);
        out.dec_hi = Int128High(v);
    } else {
        out.type = t.type_val == catalog::kTypeValDecimal ? ValueType::kDecimal : ValueType::kInt;
        out.int_val = static_cast<std::int64_t>(v);
    }
    if (out.type != ValueType::kInt) out.scale = catalog::DecimalScaleOf(t.len);
    return out;
}

// ---- Structure -------------------------------------------------------------

// The top-level `AND` terms of a WHERE as `ParseQueryBlock` built it: a
// left-deep chain, one term per recorded span.
std::vector<const Expr*> WhereTerms(const QueryBlock& b) {
    std::vector<const Expr*> terms;
    if (b.where == nullptr) return terms;
    if (b.where_spans.size() <= 1) {
        terms.push_back(b.where.get());
        return terms;
    }
    const Expr* node = b.where.get();
    for (std::size_t i = b.where_spans.size() - 1; i > 0; --i) {
        terms.push_back(node->rhs.get());
        node = node->lhs.get();
    }
    terms.push_back(node);
    std::reverse(terms.begin(), terms.end());
    return terms;
}

// Calls `f` on every aggregate under `e`, never descending into a subquery
// (its aggregates are its own) or into an aggregate's argument.
template <typename F>
void ForEachAggregate(const Expr& e, F&& f) {
    if (e.kind == Expr::Kind::kAggregate) {
        f(e);
        return;
    }
    if (e.kind == Expr::Kind::kSubquery) {
        if (e.lhs != nullptr) ForEachAggregate(*e.lhs, f);
        return;
    }
    if (e.lhs != nullptr) ForEachAggregate(*e.lhs, f);
    if (e.rhs != nullptr) ForEachAggregate(*e.rhs, f);
    for (const auto& a : e.args) ForEachAggregate(*a, f);
}

bool HasAggregate(const Expr* e) {
    if (e == nullptr) return false;
    bool found = false;
    ForEachAggregate(*e, [&](const Expr&) { found = true; });
    return found;
}

bool SameValue(const AstValue& a, const AstValue& b) {
    return a.type == b.type && a.int_val == b.int_val && a.str_val == b.str_val &&
           a.scale == b.scale && a.dec_hi == b.dec_hi && a.raw_int_text == b.raw_int_text;
}

bool IEq(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

// Whether two expressions are the same computation: what a GROUP BY key, an
// aggregate or an ORDER BY expression is matched by. A column is compared
// by what it resolves to (`same_column`), so `x` and `t.x` are one key.
template <typename SameColumn>
bool SameExpr(const Expr& a, const Expr& b, SameColumn&& same_column) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        case Expr::Kind::kLiteral:
            return a.bare_numeric == b.bare_numeric && SameValue(a.literal, b.literal);
        case Expr::Kind::kColumn: return same_column(a, b);
        // A subquery is the same computation only as the same node: an
        // aggregate over one is matched back to itself (HAVING
        // `SUM((SELECT ...))`), never to another spelling of it.
        case Expr::Kind::kSubquery: return &a == &b;
        case Expr::Kind::kAggregate:
            if (a.agg_func != b.agg_func || a.agg_distinct != b.agg_distinct) return false;
            if ((a.lhs == nullptr) != (b.lhs == nullptr)) return false;
            return a.lhs == nullptr || SameExpr(*a.lhs, *b.lhs, same_column);
        case Expr::Kind::kUnary:
            if (a.op != b.op) return false;
            if (a.op == ExprOp::kCast &&
                (!IEq(a.cast_to.name, b.cast_to.name) || a.cast_to.precision != b.cast_to.precision ||
                 a.cast_to.scale != b.cast_to.scale || a.cast_to.width != b.cast_to.width ||
                 a.cast_to.has_width != b.cast_to.has_width ||
                 a.cast_to.has_precision != b.cast_to.has_precision)) {
                return false;
            }
            return SameExpr(*a.lhs, *b.lhs, same_column);
        case Expr::Kind::kBinary:
            return a.op == b.op && SameExpr(*a.lhs, *b.lhs, same_column) &&
                   SameExpr(*a.rhs, *b.rhs, same_column);
        case Expr::Kind::kCall:
            if (a.op != b.op || a.args.size() != b.args.size()) return false;
            if (a.op == ExprOp::kFunction && !IEq(a.function, b.function)) return false;
            for (std::size_t i = 0; i < a.args.size(); ++i) {
                if (!SameExpr(*a.args[i], *b.args[i], same_column)) return false;
            }
            return true;
    }
    return false;
}

// A heading with no text to fall back on: a column's name, a function's or
// an aggregate's, and otherwise PostgreSQL's `?column?`.
std::string NameOf(const Expr& e) {
    switch (e.kind) {
        case Expr::Kind::kColumn: return e.column;
        case Expr::Kind::kAggregate: return std::string(parser::AggFuncText(e.agg_func));
        case Expr::Kind::kCall:
            if (e.op == ExprOp::kFunction) {
                std::string out;
                for (char c : e.function) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                return out;
            }
            if (e.op == ExprOp::kCase) return "case";
            if (e.op == ExprOp::kCoalesce) return "coalesce";
            if (e.op == ExprOp::kNullif) return "nullif";
            if (e.op == ExprOp::kGreatest) return "greatest";
            if (e.op == ExprOp::kLeast) return "least";
            return "?column?";
        case Expr::Kind::kUnary:
            if (e.op == ExprOp::kCast) return NameOf(*e.lhs);
            return "?column?";
        case Expr::Kind::kSubquery: return e.op == ExprOp::kExists ? "exists" : "?column?";
        default: return "?column?";
    }
}

// The heading an unaliased item gets: a column as written (`o.id`), as the
// native path heads one; an aggregate over a column or `*` in the native
// fold's canonical form (`count(*)`, `sum(amount)`); anything else its text
// as written.
std::string HeadingOf(const Expr& e, const std::string& text) {
    if (e.kind == Expr::Kind::kColumn) {
        return e.qualifier.empty() ? e.column : e.qualifier + "." + e.column;
    }
    if (e.kind == Expr::Kind::kAggregate &&
        (e.lhs == nullptr || e.lhs->kind == Expr::Kind::kColumn)) {
        std::string out = std::string(parser::AggFuncText(e.agg_func)) + "(";
        if (e.agg_distinct) out += "distinct ";
        out += e.lhs == nullptr ? "*" : HeadingOf(*e.lhs, {});
        return out + ")";
    }
    return text.empty() ? NameOf(e) : text;
}

// Calls `f(index)` for every column node of a typed tree.
template <typename F>
void ForEachColumn(const TypedSetExpr& e, F&& f) {
    if (e.kind == Expr::Kind::kColumn) f(e.column_no);
    if (e.lhs != nullptr) ForEachColumn(*e.lhs, f);
    if (e.rhs != nullptr) ForEachColumn(*e.rhs, f);
    for (const auto& a : e.args) ForEachColumn(*a, f);
}

// **A WHERE term's constant null tests folded out of it** (PLAN-AB-001-Q5)
// `[quiet-wrong]`: the parser's `FoldConstants`, by its rules, over a typed
// term. The answer is the term's truth where the tests decide it; nullopt
// where they do not, and then none that could decide is left in it.
std::optional<bool> FoldNullTests(std::unique_ptr<TypedSetExpr>& node) {
    if (node->kind == Expr::Kind::kUnary) {
        if (node->op == ExprOp::kNot) {
            const std::optional<bool> operand = FoldNullTests(node->lhs);
            if (!operand.has_value()) return std::nullopt;
            return !*operand;
        }
        if ((node->op == ExprOp::kIsNull || node->op == ExprOp::kIsNotNull) &&
            node->lhs->kind == Expr::Kind::kLiteral) {
            return IsNull(node->lhs->literal) == (node->op == ExprOp::kIsNull);
        }
        return std::nullopt;
    }
    if (node->kind != Expr::Kind::kBinary ||
        (node->op != ExprOp::kAnd && node->op != ExprOp::kOr)) {
        return std::nullopt;
    }
    const bool deciding = node->op == ExprOp::kOr;
    const std::optional<bool> lhs = FoldNullTests(node->lhs);
    const std::optional<bool> rhs = FoldNullTests(node->rhs);
    if (lhs == deciding || rhs == deciding) return deciding;
    if (lhs.has_value() && rhs.has_value()) return !deciding;
    if (lhs.has_value() || rhs.has_value()) {
        std::unique_ptr<TypedSetExpr> open = std::move(lhs.has_value() ? node->rhs : node->lhs);
        node = std::move(open);
    }
    return std::nullopt;
}

bool HasSubquery(const TypedSetExpr& e) {
    if (e.kind == Expr::Kind::kSubquery) return true;
    if (e.lhs != nullptr && HasSubquery(*e.lhs)) return true;
    if (e.rhs != nullptr && HasSubquery(*e.rhs)) return true;
    for (const auto& a : e.args) {
        if (HasSubquery(*a)) return true;
    }
    return false;
}

// Whether a native conjunct may ride a relation's walk: a comparison, a
// range, a function comparison, or a boolean tree of them - never one that
// carries a subquery, whose correlation the walk could not resolve.
// Nor one calling a function with no row form: the native compile declines
// it (`step_compiler.cpp`'s `ResolveCall`, FP-M1), so the term is the
// layer's to evaluate, not the walk's.
bool HasRowForm(const std::string& name) {
    // A qualified name is an extension function (FP-S2): its row form is the
    // native compile's to resolve, and to refuse by name where it cannot.
    if (name.find('.') != std::string::npos) return true;
    const FunctionEntry* fn = FindFunction(name);
    return fn != nullptr && fn->has_row_form();
}

bool CallsNative(const parser::Condition& c) {
    // Time arithmetic stays the layer's own (types.md §3.2a): pushed, it would
    // be folded at the compile, and one past the range refused with no row met.
    return c.rhs_expr() == nullptr &&
           (!c.lhs_fn.has_value() || HasRowForm(c.lhs_fn->name)) &&
           (!c.rhs_fn.has_value() || HasRowForm(c.rhs_fn->name));
}

bool BoolTreeWalkable(const parser::BoolExpr& node) {
    if (node.op == parser::BoolExpr::Op::kLeaf) {
        return !node.leaf.has_subquery() && CallsNative(node.leaf);
    }
    return std::all_of(node.children.begin(), node.children.end(), BoolTreeWalkable);
}

// Whether a value of `c` folded from arithmetic is compared with a call, or
// with any column where `reads_float`: a float64 refuses one natively and the
// layer's own typer reads it (types.md §2d).
bool HoldsComputed(const parser::Condition& c, bool reads_float) {
    const auto in_tree = [&](const auto& self, const parser::BoolExpr& node) -> bool {
        return HoldsComputed(node.leaf, reads_float) ||
               std::any_of(node.children.begin(), node.children.end(),
                           [&](const parser::BoolExpr& child) { return self(self, child); });
    };
    return ((c.val.computed || c.val_high.computed) &&
            (reads_float || c.lhs_fn.has_value() || c.rhs_fn.has_value())) ||
           (c.tree != nullptr && in_tree(in_tree, *c.tree));
}

bool Walkable(const parser::Condition& c) {
    switch (c.kind) {
        case parser::PredicateKind::kCompareValue:
        case parser::PredicateKind::kBetween: return true;
        case parser::PredicateKind::kCompareFunction: return CallsNative(c);
        case parser::PredicateKind::kBoolTree: return BoolTreeWalkable(*c.tree);
        default: return false;
    }
}

// ---- The compiled tree -----------------------------------------------------

struct CompiledQuery;

struct Source {
    parser::RelationRef rel;
    std::unique_ptr<CompiledQuery> derived;  // a derived table, a view's among them
    // A view's body, kept for the run: the compiled query points into it.
    std::shared_ptr<const parser::Query> view_body;
    std::shared_ptr<const std::string> view_text;
    std::vector<LayerColumn> columns;
    std::size_t offset = 0;
    bool nullable = false;  // on an outer join's nullable side
    std::vector<parser::Condition> pushed;
    std::string pushed_key;  // the pushed terms' text, which keys the walk's cache
};

struct Join {
    JoinKind kind = JoinKind::kInner;
    std::unique_ptr<TypedSetExpr> on;  // null for a cross join
    std::size_t left_width = 0;
    std::size_t right_width = 0;
    // Equalities of a left column and a right column of one type among the
    // top-level `AND` terms of `on`, and of the `WHERE` where neither side is
    // nullable, which the join hashes on: (left, right) column nodes.
    std::vector<std::pair<const TypedSetExpr*, const TypedSetExpr*>> eq;
};

struct Agg {
    AggFunc func = AggFunc::kCount;
    bool distinct = false;
    const Expr* node = nullptr;
    std::unique_ptr<TypedSetExpr> arg;  // null for COUNT(*)
    SetType out;
};

struct CompiledBlock {
    std::vector<Source> sources;
    std::vector<Join> joins;  // joins[i] attaches sources[i + 1]
    std::vector<LayerColumn> wide;
    // A USING pair's column a bare name does not read - the right one, the
    // left one under RIGHT; a qualified name still reaches it.
    std::set<std::size_t> hidden;
    std::vector<std::unique_ptr<TypedSetExpr>> where;
    // The WHERE is FALSE by a constant null test: no source is read and the
    // block answers as one that met no row (PLAN-AB-001-R5).
    bool reads_nothing = false;
    bool grouped = false;
    std::vector<std::unique_ptr<TypedSetExpr>> keys;  // GROUP BY's; empty for one global group
    std::vector<Agg> aggs;
    std::vector<LayerColumn> group_columns;  // keys, then aggregates
    std::unique_ptr<TypedSetExpr> having;
    std::vector<std::unique_ptr<TypedSetExpr>> items;  // visible, then ORDER BY's hidden keys
    std::size_t visible = 0;
    bool distinct = false;
    std::vector<std::unique_ptr<CompiledQuery>> subqueries;
};

struct CompiledQuery {
    Query::Op op = Query::Op::kBlock;
    bool all = false;
    std::unique_ptr<CompiledBlock> block;
    std::unique_ptr<CompiledQuery> lhs;
    std::unique_ptr<CompiledQuery> rhs;
    std::vector<LayerColumn> columns;  // what it returns
    // Sort keys over the row a block emits (visible, then hidden) or over a
    // set operation's output row.
    std::vector<std::pair<std::size_t, bool>> sort;
    std::optional<std::uint64_t> limit;
    std::uint64_t offset = 0;
    bool correlated = false;  // reads a column of an enclosing query
    std::shared_ptr<RowSet> cached;

    // A set operation's left operands are a chain as long as the statement
    // writes: freed one by one, not one nested call each.
    ~CompiledQuery() {
        while (lhs != nullptr) lhs = std::move(lhs->lhs);
    }
};

// A binding as a qualifier matches it (`IEq`): ASCII case folded.
std::string FoldName(std::string name) {
    for (char& c : name) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return name;
}

// How a context resolves a column name - ignoring case, as every read does
// (`catalog::ColumnNamesCollide`): its own columns, then its parent's.
struct Scope {
    const std::vector<LayerColumn>* columns = nullptr;
    std::size_t width = 0;  // the context's own part of the evaluation row
    const Scope* parent = nullptr;
    CompiledQuery* owner = nullptr;
    const std::set<std::size_t>* hidden = nullptr;
    // A grouped context: a subquery may not reach into it for a column.
    bool grouped = false;
    // A derived table's edge: it holds no columns, and a name found beyond
    // it is refused - a derived table is never correlated (I19).
    bool barrier = false;
};

StatusOr<std::optional<ResolvedColumn>> ResolveIn(const Scope& s, const Expr& e) {
    if (s.barrier) {
        auto beyond = ResolveIn(*s.parent, e);
        if (!beyond.ok() || !beyond.value().has_value()) return beyond;
        return Status::NotImplemented("a derived table that reads column '" + e.column +
                                      "' of an enclosing query is not supported" +
                                      At(e.byte_offset));
    }
    std::vector<std::size_t> hits;
    if (s.columns != nullptr) {
        for (std::size_t i = 0; i < s.columns->size(); ++i) {
            const LayerColumn& c = (*s.columns)[i];
            if (catalog::ColumnNamesCollide(c.name, e.column) &&
                (e.qualifier.empty() || IEq(c.qualifier, e.qualifier))) {
                hits.push_back(i);
            }
        }
    }
    if (e.qualifier.empty() && s.hidden != nullptr) {
        std::erase_if(hits, [&](std::size_t i) { return s.hidden->count(i) != 0; });
    }
    if (hits.size() > 1) {
        return Status::InvalidArgument("column reference '" + e.column + "' is ambiguous" +
                                       At(e.byte_offset) + "; qualify it");
    }
    if (hits.size() == 1) {
        if (s.grouped) {
            return Status::NotImplemented(
                "a subquery that reads a column of a grouped query is not supported" +
                At(e.byte_offset));
        }
        return std::optional<ResolvedColumn>(ResolvedColumn{hits[0], (*s.columns)[hits[0]].type});
    }
    if (s.parent == nullptr) return std::optional<ResolvedColumn>();
    auto outer = ResolveIn(*s.parent, e);
    if (!outer.ok() || !outer.value().has_value()) return outer;
    if (s.owner != nullptr) s.owner->correlated = true;
    return std::optional<ResolvedColumn>(
        ResolvedColumn{s.width + outer.value()->index, outer.value()->type});
}

// Whether two column references in `scope` name one column of its own -
// asked of the context alone, so a comparison never marks a query
// correlated.
auto SameColumnIn(const Scope& scope) {
    Scope local = scope;
    local.parent = nullptr;
    return [local](const Expr& x, const Expr& y) {
        auto rx = ResolveIn(local, x);
        auto ry = ResolveIn(local, y);
        return rx.ok() && ry.ok() && rx.value().has_value() && ry.value().has_value() &&
               rx.value()->index == ry.value()->index;
    };
}

// ---- The runner ------------------------------------------------------------


class Runner {
public:
    Runner(std::string_view sql, LayerHost& host, const StatementContext& context,
           const LayerLimits& limits)
        : sql_(sql), host_(host), context_(context), limits_(limits) {}

    StatusOr<std::unique_ptr<CompiledQuery>> Compile(const Query& q, const Scope* parent);
    // What the finished tree asks of each walk; called once, before any.
    void NoteReads(CompiledQuery& q);
    // Shared with the query's cache where it keeps one: read, or `Take`n.
    StatusOr<std::shared_ptr<RowSet>> Execute(CompiledQuery& q, const Row& outer);

private:
    // The keys of the rows a chain of set operations has come to, while they
    // are all distinct (`hold`) and keyed as `type_vals`: the next `UNION` adds
    // to them instead of keying every row again.
    struct SeenKeys {
        bool hold = false;
        std::vector<std::uint32_t> type_vals;
        std::set<std::string> keys;
    };

    // `q`, a set operation, over its left operand compiled.
    StatusOr<std::unique_ptr<CompiledQuery>> CompileSetOperation(
        const Query& q, std::unique_ptr<CompiledQuery> lhs, const Scope* parent);
    // `q`, a set operation, over its left operand's `rows`, in place.
    Status ExecuteSetOperation(CompiledQuery& q, const Row& outer, std::vector<Row>& rows,
                               SeenKeys& seen);
    Status CompileBlock(const QueryBlock& b, const std::vector<parser::OrderItem>& order,
                        const Scope* parent, CompiledQuery& q);
    Status CompileSources(const QueryBlock& b, const Scope* parent, CompiledQuery& q,
                          CompiledBlock& cb);
    Status CompileWhere(const QueryBlock& b, const Scope& wide, CompiledBlock& cb);
    Status CompileGrouping(const QueryBlock& b, const std::vector<parser::OrderItem>& order,
                           const Scope& wide, CompiledBlock& cb);
    StatusOr<std::unique_ptr<TypedSetExpr>> Type(const Expr& e, const Scope& scope,
                                                 CompiledBlock& cb, const char* clause,
                                                 const std::function<std::optional<ResolvedColumn>(
                                                     const Expr&)>& computed = {});
    Status CompileSetOrder(const Query& q, CompiledQuery& cq);
    std::function<StatusOr<SetType>(const Expr&, std::size_t&)> SubqueryTyper(const Scope& scope,
                                                                              CompiledBlock& cb);

    StatusOr<std::vector<Row>> ExecuteBlock(CompiledBlock& b, const Row& outer);
    StatusOr<std::shared_ptr<const std::vector<Row>>> SourceRows(Source& s);
    StatusOr<std::vector<Row>> JoinRows(const Join& j, const std::vector<Row>& left,
                                        const std::vector<Row>& right, CompiledBlock& b,
                                        const Row& outer);
    StatusOr<std::vector<Row>> GroupRows(CompiledBlock& b, const std::vector<Row>& rows,
                                         const Row& outer);
    StatusOr<AstValue> Eval(const TypedSetExpr& e, const Row& row, CompiledBlock& b);
    StatusOr<bool> Holds(const TypedSetExpr& e, const Row& row, CompiledBlock& b);
    StatusOr<AstValue> AnswerSubquery(CompiledBlock& b, const TypedSetExpr& node, const Row& row,
                                      const AstValue* operand);
    Status SortAndCut(CompiledQuery& q, std::vector<Row>& rows);
    Status Cap(std::size_t n, const char* what) const;

    // The text the block being compiled indexes: the statement's, or a
    // view's body's while that body compiles (its `where_spans` are its own).
    std::string_view sql_;
    // While a view's body compiles: the namespace its unqualified relation
    // names mean (DP-Q21), what it was created over, and how deep views nest.
    std::uint64_t view_namespace_ = 0;
    std::shared_ptr<const parser::ViewReads> view_reads_;
    std::uint32_t view_depth_ = 0;
    LayerHost& host_;
    const StatementContext& context_;
    LayerLimits limits_;
    // A relation's rows under the statement's snapshot, keyed by relation
    // and pushed terms: a correlated subquery re-reads them per outer row.
    // `[quiet-wrong]` One walk answers every source of its key, so it reads
    // what any of them reads and stops only where all of them may.
    struct Walk {
        std::vector<bool> reads;  // the columns some source reads
        // The rows after which no source needs another; nullopt is every row.
        std::optional<std::uint64_t> enough = 0;
        std::shared_ptr<const std::vector<Row>> rows;
    };
    std::map<std::string, Walk> walks_;
};

// The namespace too: a view's body names its relations in its own (DP-Q21),
// so one written name can be two relations in one statement.
std::string WalkKey(const Source& s) {
    return s.rel.schema + "." + s.rel.table_name + "\x1d" + std::to_string(s.rel.namespace_oid) +
           "\x1e" + s.pushed_key;
}

// The rows of `set`, moved out where nothing else holds it.
std::vector<Row> Take(std::shared_ptr<RowSet> set) {
    return set.use_count() == 1 ? std::move(set->rows) : set->rows;
}

// Calls `f(lower, higher)`, by column number, for each equality of two bare
// columns of one type among `root`'s top-level `AND` terms.
template <typename F>
void ForEachHashable(const TypedSetExpr& root, F&& f) {
    std::vector<const TypedSetExpr*> stack{&root};
    while (!stack.empty()) {
        const TypedSetExpr* t = stack.back();
        stack.pop_back();
        if (t->kind == Expr::Kind::kBinary && t->op == ExprOp::kAnd) {
            stack.push_back(t->lhs.get());
            stack.push_back(t->rhs.get());
            continue;
        }
        if (t->kind != Expr::Kind::kBinary || t->op != ExprOp::kEq) continue;
        const TypedSetExpr* a = t->lhs.get();
        const TypedSetExpr* c = t->rhs.get();
        if (a->kind != Expr::Kind::kColumn || c->kind != Expr::Kind::kColumn) continue;
        if (a->column_no > c->column_no) std::swap(a, c);
        // The key is the value's by its `type_val` (`AppendKey`), so a `len`
        // matters only where it changes what the value means: a decimal's
        // scale, and a char's width, kept apart because its padding is the
        // width's. Any other `len` is a stored width a computed column
        // carries as 0.
        const std::uint32_t tv = a->type.type_val;
        if (tv != c->type.type_val || ((IsDecimalType(tv) || tv == catalog::kTypeValChar) &&
                                       a->type.len != c->type.len)) {
            continue;
        }
        f(a, c);
    }
}

Status Runner::Cap(std::size_t n, const char* what) const {
    if (n <= limits_.max_rows) return Status::OK();
    return Status::ResourceExhausted(
        std::string("this statement's ") + what + " would hold more than sort_max_rows (" +
        std::to_string(limits_.max_rows) +
        ") rows; the query layer answers from rows it holds (BU-Q10) - raise sort_max_rows, or "
        "narrow the statement");
}

StatusOr<std::unique_ptr<TypedSetExpr>> Runner::Type(
    const Expr& e, const Scope& scope, CompiledBlock& cb, const char* clause,
    const std::function<std::optional<ResolvedColumn>(const Expr&)>& computed) {
    ExprScope es;
    es.clause = clause;
    es.computed = computed;
    es.resolve = [&scope](const Expr& col) { return ResolveIn(scope, col); };
    es.subquery = SubqueryTyper(scope, cb);
    return TypeQueryExpression(e, es);
}

// Types a subquery `node` names as a block of `scope`'s, and files it in
// `cb.subqueries` under `id`.
std::function<StatusOr<SetType>(const Expr&, std::size_t&)> Runner::SubqueryTyper(
    const Scope& scope, CompiledBlock& cb) {
    return [this, &scope, &cb](const Expr& node, std::size_t& id) -> StatusOr<SetType> {
        auto sub = Compile(*node.query, &scope);
        if (!sub.ok()) return sub.status();
        const CompiledQuery& q = *sub.value();
        if (node.op != ExprOp::kExists && q.columns.size() != 1) {
            return Status::InvalidArgument("a subquery used as a value returns one column, not " +
                                           std::to_string(q.columns.size()) +
                                           At(node.op_byte_offset));
        }
        // One row answers it, so the walk below may stop there.
        if (node.op == ExprOp::kExists) {
            sub.value()->limit = std::min<std::uint64_t>(q.limit.value_or(1), 1);
        }
        id = cb.subqueries.size();
        SetType t = q.columns.front().type;
        cb.subqueries.push_back(std::move(sub.value()));
        return t;
    };
}

StatusOr<std::unique_ptr<CompiledQuery>> Runner::Compile(const Query& q, const Scope* parent) {
    // A chain of set operations leans left and no cap bounds its length, so it
    // is walked and not recursed: what nests is bounded (`kMaxSubqueryDepth`).
    std::vector<const Query*> chain;
    const Query* at = &q;
    for (; at->op != Query::Op::kBlock; at = at->lhs.get()) chain.push_back(at);
    auto cq = std::make_unique<CompiledQuery>();
    cq->limit = at->limit;
    cq->offset = at->offset;
    if (Status s = CompileBlock(*at->block, at->order_by, parent, *cq); !s.ok()) return s;
    for (; !chain.empty(); chain.pop_back()) {
        auto next = CompileSetOperation(*chain.back(), std::move(cq), parent);
        if (!next.ok()) return next;
        cq = std::move(next.value());
    }
    return cq;
}

StatusOr<std::unique_ptr<CompiledQuery>> Runner::CompileSetOperation(
    const Query& q, std::unique_ptr<CompiledQuery> lhs, const Scope* parent) {
    auto cq = std::make_unique<CompiledQuery>();
    cq->op = q.op;
    cq->all = q.all;
    cq->limit = q.limit;
    cq->offset = q.offset;
    auto rhs = Compile(*q.rhs, parent);
    if (!rhs.ok()) return rhs.status();
    cq->lhs = std::move(lhs);
    cq->rhs = std::move(rhs.value());
    cq->correlated = cq->lhs->correlated || cq->rhs->correlated;
    const auto& l = cq->lhs->columns;
    const auto& r = cq->rhs->columns;
    if (l.size() != r.size()) {
        return Status::InvalidArgument("each side of a set operation returns the same number of "
                                       "columns, not " + std::to_string(l.size()) + " and " +
                                       std::to_string(r.size()) + At(q.rhs->byte_offset));
    }
    for (std::size_t i = 0; i < l.size(); ++i) {
        LayerColumn c = l[i];
        c.qualifier.clear();
        c.keystone = l[i].keystone && r[i].keystone;
        c.driving_keystone = l[i].driving_keystone && r[i].driving_keystone;
        const SetType& a = l[i].type;
        const SetType& b = r[i].type;
        // Every form but `UNION ALL` keys whole rows (`KeyOf`).
        const bool keys_rows = q.op != Query::Op::kUnion || !q.all;
        if (keys_rows && (a.type_val == catalog::kTypeValVector ||
                          b.type_val == catalog::kTypeValVector)) {
            return VectorIsNoKey("a set operation but UNION ALL", At(q.rhs->byte_offset));
        }
        // set_expr's `SameType`. A stored column carries its raw `sys.columns`
        // `len` and a computed value 0, so comparing `len` itself makes one
        // type two.
        const bool same =
            a.type_val == b.type_val &&
            catalog::TypeModOf(a.type_val, a.len) == catalog::TypeModOf(b.type_val, b.len);
        const bool text = IsText(a.type_val) && IsText(b.type_val);
        if (!same && !text) {
            return Status::InvalidArgument(
                "column " + std::to_string(i + 1) + " of a set operation is " + SetTypeName(a) +
                " on one side and " + SetTypeName(b) +
                " on the other; there is no implicit conversion (BJ-R3), CAST one" +
                At(q.rhs->byte_offset));
        }
        if (text && a.type_val != b.type_val) {
            c.type = Concrete(catalog::kTypeValVarchar, 0);
        } else if (text) {
            c.type.len = std::max(a.len, b.len);
        }
        cq->columns.push_back(std::move(c));
    }
    if (Status s = CompileSetOrder(q, *cq); !s.ok()) return s;
    return cq;
}

// An ORDER BY key that names an output column: a position, or a bare name
// matching one of the first `visible` columns. Two hits are ambiguous unless
// `same(a, b)` says they read one column.
template <typename Same>
StatusOr<std::optional<std::size_t>> OutputColumn(const Expr& e,
                                                  const std::vector<LayerColumn>& columns,
                                                  std::size_t visible, Same&& same) {
    std::optional<std::size_t> index;
    if (e.kind == Expr::Kind::kLiteral && e.literal.type == ValueType::kInt && !e.bare_numeric) {
        if (parser::IntLiteralWrapped(e.literal)) {
            return Status::OutOfRange("ORDER BY position " + e.literal.raw_int_text +
                                      " is outside int64" + At(e.byte_offset));
        }
        const std::int64_t k = e.literal.int_val;
        if (k < 1 || static_cast<std::size_t>(k) > visible) {
            return Status::InvalidArgument("ORDER BY position " + std::to_string(k) +
                                           " is not in the select list" + At(e.byte_offset));
        }
        index = static_cast<std::size_t>(k - 1);
    } else if (e.kind == Expr::Kind::kColumn && e.qualifier.empty()) {
        for (std::size_t i = 0; i < visible; ++i) {
            if (!catalog::ColumnNamesCollide(columns[i].name, e.column)) continue;
            if (index.has_value() && !same(*index, i)) {
                return Status::InvalidArgument("ORDER BY '" + e.column + "' is ambiguous" +
                                               At(e.byte_offset));
            }
            if (!index.has_value()) index = i;
        }
    }
    return index;
}

Status Runner::CompileSetOrder(const Query& q, CompiledQuery& cq) {
    for (const parser::OrderItem& item : q.order_by) {
        const Expr& e = *item.expr;
        auto found = OutputColumn(e, cq.columns, cq.columns.size(),
                                  [](std::size_t, std::size_t) { return false; });
        if (!found.ok()) return found.status();
        const std::optional<std::size_t> index = found.value();
        if (!index.has_value()) {
            return Status::NotImplemented(
                "ORDER BY over a set operation takes an output column's name or position" +
                At(e.byte_offset));
        }
        if (const std::uint32_t tv = cq.columns[*index].type.type_val;
            catalog::IsUnorderedType(tv)) {
            return HasNoOrder(tv, "ORDER BY", At(e.byte_offset));
        }
        cq.sort.emplace_back(*index, item.descending);
    }
    return Status::OK();
}

Status Runner::CompileSources(const QueryBlock& b, const Scope* parent, CompiledQuery& q,
                              CompiledBlock& cb) {
    // A FROM item cannot read an enclosing query (no LATERAL); an ON can.
    std::vector<const parser::FromItem*> items{&b.from};
    for (const parser::FromJoin& j : b.joins) items.push_back(&j.item);
    std::set<std::string> bindings;
    for (const parser::FromItem* item : items) {
        Source s;
        s.rel = item->rel;
        // A name inside a view's body is resolved as the body's (DP-Q21).
        if (item->derived == nullptr && s.rel.schema.empty() && view_namespace_ != 0) {
            s.rel.namespace_oid = view_namespace_;
        }
        if (item->derived == nullptr) s.rel.reads = view_reads_;
        std::vector<LayerColumn> columns;
        Scope barrier;  // see ResolveIn
        barrier.parent = parent;
        barrier.barrier = true;
        std::optional<LayerView> as_view;
        if (item->derived == nullptr) {
            auto asked = host_.ViewOf(s.rel);
            if (!asked.ok()) return asked.status();
            as_view = std::move(asked.value());
        }
        if (item->derived != nullptr) {
            auto sub = Compile(*item->derived, parent != nullptr ? &barrier : nullptr);
            if (!sub.ok()) return sub.status();
            s.derived = std::move(sub.value());
            columns = s.derived->columns;
        } else if (as_view.has_value()) {
            // **A view is a derived table here** (DP-Q2): its body compiled
            // over its own text and namespace, nothing pushed into it.
            if (view_depth_ >= kMaxViewDepth) {
                return Status::Unsupported("views nest deeper than " +
                                           std::to_string(kMaxViewDepth) +
                                           At(item->byte_offset));
            }
            const std::string_view outer_sql = sql_;
            const std::uint64_t outer_namespace = view_namespace_;
            auto outer_reads = view_reads_;
            sql_ = *as_view->text;
            view_namespace_ = as_view->namespace_oid;
            view_reads_ = as_view->reads;
            ++view_depth_;
            auto sub = Compile(*as_view->query, parent != nullptr ? &barrier : nullptr);
            --view_depth_;
            sql_ = outer_sql;
            view_namespace_ = outer_namespace;
            view_reads_ = std::move(outer_reads);
            if (!sub.ok()) return sub.status();
            s.derived = std::move(sub.value());
            if (s.derived->columns.size() != as_view->columns.size()) {
                return Status::Corruption("view '" + s.rel.table_name + "' names " +
                                          std::to_string(as_view->columns.size()) +
                                          " columns and its body returns " +
                                          std::to_string(s.derived->columns.size()));
            }
            columns = s.derived->columns;
            for (std::size_t c = 0; c < columns.size(); ++c) {
                columns[c].name = as_view->columns[c];
                columns[c].heading.clear();
            }
            s.view_body = std::move(as_view->query);
            s.view_text = std::move(as_view->text);
        } else {
            auto described = host_.DescribeRelation(s.rel);
            if (!described.ok()) return described.status();
            columns = std::move(described.value());
        }
        const std::string binding = item->rel.binding();
        if (!bindings.insert(FoldName(binding)).second) {
            return Status::InvalidArgument("the name '" + binding +
                                           "' is bound twice in FROM; give one an alias with AS" +
                                           At(item->byte_offset));
        }
        // A derived table's column is the tuple key only if its own output
        // flagged it: `keystone` alone holds for a column 0 read off an outer
        // join's nullable side or a later relation, which may be NULL.
        for (LayerColumn& c : columns) {
            c.qualifier = binding;
            c.driving_keystone =
                (item->derived != nullptr ? c.driving_keystone : c.keystone) && cb.sources.empty();
        }
        s.columns = std::move(columns);
        s.offset = cb.wide.size();
        cb.wide.insert(cb.wide.end(), s.columns.begin(), s.columns.end());
        cb.sources.push_back(std::move(s));
    }
    // Nullable sides: a LEFT join's right relation, a RIGHT join's every
    // relation left of it, both sides of a FULL one. Read left-deep, which a
    // comma is not - it binds looser than JOIN, so `x, a RIGHT JOIN b` is
    // `x CROSS JOIN (a RIGHT JOIN b)` and must not null-extend `x`.
    bool after_comma = false;
    for (std::size_t i = 0; i < b.joins.size(); ++i) {
        const JoinKind k = b.joins[i].kind;
        after_comma |= b.joins[i].comma;
        if (after_comma && (k == JoinKind::kRight || k == JoinKind::kFull)) {
            return Status::NotImplemented(
                std::string(k == JoinKind::kRight ? "RIGHT" : "FULL") +
                " JOIN after a comma in FROM is not supported" + At(b.joins[i].byte_offset) +
                "; name the comma-joined relation after the outer join");
        }
        if (k == JoinKind::kLeft || k == JoinKind::kFull) cb.sources[i + 1].nullable = true;
        if (k == JoinKind::kRight || k == JoinKind::kFull) {
            for (std::size_t j = 0; j <= i; ++j) cb.sources[j].nullable = true;
        }
    }
    // The wire's tuple-key flag promises a value that is never NULL.
    if (cb.sources[0].nullable) {
        for (std::size_t c = 0; c < cb.sources[0].columns.size(); ++c) {
            cb.wide[c].driving_keystone = false;
        }
    }

    // The joins, each typed over the relations it joins.
    for (std::size_t i = 0; i < b.joins.size(); ++i) {
        const parser::FromJoin& fj = b.joins[i];
        const Source& right = cb.sources[i + 1];
        Join j;
        j.kind = fj.kind;
        j.left_width = right.offset;
        j.right_width = right.columns.size();
        auto prefix = std::make_shared<std::vector<LayerColumn>>(
            cb.wide.begin(), cb.wide.begin() + static_cast<std::ptrdiff_t>(right.offset + right.columns.size()));

        std::shared_ptr<const Expr> on = fj.on;
        if (!fj.using_columns.empty()) {
            if (fj.kind == JoinKind::kFull) {
                return Status::NotImplemented("FULL JOIN ... USING is not supported" +
                                              At(fj.byte_offset) + "; write the ON condition");
            }
            std::vector<std::shared_ptr<const Expr>> equalities;
            for (std::size_t u = 0; u < fj.using_columns.size(); ++u) {
                const parser::ColumnName& col = fj.using_columns[u];
                for (std::size_t e = 0; e < u; ++e) {
                    if (catalog::ColumnNamesCollide(fj.using_columns[e].name, col.name)) {
                        return Status::InvalidArgument("USING column '" + col.name +
                                                       "' is named twice" + At(col.byte_offset));
                    }
                }
                std::optional<std::size_t> left_hit;
                for (std::size_t c = 0; c < right.offset; ++c) {
                    if (cb.hidden.count(c) != 0 ||
                        !catalog::ColumnNamesCollide(cb.wide[c].name, col.name)) {
                        continue;
                    }
                    if (left_hit.has_value()) {
                        return Status::InvalidArgument("USING column '" + col.name +
                                                       "' is ambiguous on the left" +
                                                       At(col.byte_offset));
                    }
                    left_hit = c;
                }
                std::optional<std::size_t> right_hit;
                for (std::size_t c = 0; c < right.columns.size(); ++c) {
                    if (catalog::ColumnNamesCollide(right.columns[c].name, col.name)) {
                        right_hit = right.offset + c;
                    }
                }
                if (!left_hit.has_value() || !right_hit.has_value()) {
                    return Status::InvalidArgument("USING column '" + col.name +
                                                   "' is not on both sides of the join" +
                                                   At(col.byte_offset));
                }
                auto l = std::make_shared<Expr>();
                l->kind = Expr::Kind::kColumn;
                l->qualifier = cb.wide[*left_hit].qualifier;
                l->column = col.name;
                l->byte_offset = col.byte_offset;
                auto r = std::make_shared<Expr>(*l);
                r->qualifier = cb.wide[*right_hit].qualifier;
                auto eq = std::make_shared<Expr>();
                eq->kind = Expr::Kind::kBinary;
                eq->op = ExprOp::kEq;
                eq->byte_offset = col.byte_offset;
                eq->op_byte_offset = col.byte_offset;
                eq->lhs = l;
                eq->rhs = r;
                equalities.push_back(std::move(eq));
                cb.hidden.insert(fj.kind == JoinKind::kRight ? *left_hit : *right_hit);
            }
            // Their conjunction, halved until one term is left: a list of any
            // length is then a tree of little height, which typing and
            // evaluation recurse over.
            while (equalities.size() > 1) {
                std::vector<std::shared_ptr<const Expr>> half;
                for (std::size_t e = 0; e + 1 < equalities.size(); e += 2) {
                    auto both = std::make_shared<Expr>();
                    both->kind = Expr::Kind::kBinary;
                    both->op = ExprOp::kAnd;
                    both->byte_offset = equalities[e]->byte_offset;
                    both->op_byte_offset = equalities[e + 1]->byte_offset;
                    both->lhs = std::move(equalities[e]);
                    both->rhs = std::move(equalities[e + 1]);
                    half.push_back(std::move(both));
                }
                if (equalities.size() % 2 != 0) half.push_back(std::move(equalities.back()));
                equalities = std::move(half);
            }
            on = std::move(equalities.front());
        }
        if (on != nullptr) {
            Scope scope;
            scope.columns = prefix.get();
            scope.width = prefix->size();
            scope.parent = parent;
            scope.owner = &q;
            scope.hidden = &cb.hidden;
            auto typed = Type(*on, scope, cb, "in an ON condition");
            if (!typed.ok()) return typed.status();
            if (typed.value()->type.type_val != catalog::kTypeValBool) {
                return Status::InvalidArgument("ON needs a bool, not " +
                                               SetTypeName(typed.value()->type) +
                                               At(on->byte_offset));
            }
            j.on = std::move(typed.value());
            ForEachHashable(*j.on, [&](const TypedSetExpr* a, const TypedSetExpr* c) {
                if (a->column_no < right.offset && c->column_no >= right.offset &&
                    c->column_no < right.offset + right.columns.size()) {
                    j.eq.emplace_back(a, c);
                }
            });
        }
        cb.joins.push_back(std::move(j));
    }
    return Status::OK();
}

Status Runner::CompileWhere(const QueryBlock& b, const Scope& wide, CompiledBlock& cb) {
    const std::vector<const Expr*> terms = WhereTerms(b);
    for (std::size_t t = 0; t < terms.size(); ++t) {
        auto typed = Type(*terms[t], wide, cb, "in WHERE");
        if (!typed.ok()) return typed.status();
        if (typed.value()->type.type_val != catalog::kTypeValBool) {
            return Status::InvalidArgument("WHERE needs a bool, not " +
                                           SetTypeName(typed.value()->type) +
                                           At(terms[t]->byte_offset));
        }
        // Typed whole first, so a branch the fold drops is checked still.
        if (const std::optional<bool> truth = FoldNullTests(typed.value()); truth.has_value()) {
            cb.reads_nothing |= !*truth;
            continue;
        }
        const auto source_of = [&cb](std::size_t index) {
            std::size_t at = 0;
            while (at + 1 < cb.sources.size() && cb.sources[at + 1].offset <= index) ++at;
            return at;
        };
        // Which relation the term reads, if one: then its walk may carry it.
        std::optional<std::size_t> only;
        bool several = false;
        bool reads_float = false;
        ForEachColumn(*typed.value(), [&](std::size_t index) {
            if (index >= cb.wide.size()) {
                several = true;  // an enclosing query's column
                return;
            }
            reads_float |= cb.wide[index].type.type_val == catalog::kTypeValFloat;
            const std::size_t s = source_of(index);
            if (only.has_value() && *only != s) several = true;
            only = s;
        });
        bool pushed = false;
        if (only.has_value() && !several && b.where_spans.size() == terms.size() &&
            !HasSubquery(*typed.value())) {
            Source& s = cb.sources[*only];
            if (s.derived == nullptr && !s.nullable) {
                const auto [begin, end] = b.where_spans[t];
                std::string text(begin, ' ');
                text.append(sql_.substr(begin, end - begin));
                parser::Parser native(text);
                native.AdmitConstantNullTests();
                auto conds = native.ParseConditions();
                if (conds.ok() &&
                    std::all_of(conds.value().begin(), conds.value().end(), Walkable) &&
                    std::none_of(conds.value().begin(), conds.value().end(),
                                 [&](const parser::Condition& c) {
                                     return HoldsComputed(c, reads_float);
                                 })) {
                    for (parser::Condition& c : conds.value()) s.pushed.push_back(std::move(c));
                    s.pushed_key += text.substr(begin);
                    s.pushed_key.push_back('\x1f');
                    pushed = true;
                }
            }
        }
        if (pushed) continue;
        // An equality of two relations is also the join's that brings the
        // later one in, where neither is nullable: no RIGHT or FULL join then
        // follows that could null-extend for a pair dropped early, and the
        // term is still tested below (BU-Q7).
        ForEachHashable(*typed.value(), [&](const TypedSetExpr* a, const TypedSetExpr* c) {
            if (c->column_no >= cb.wide.size()) return;  // an enclosing query's column
            const std::size_t l = source_of(a->column_no);
            const std::size_t r = source_of(c->column_no);
            if (l == r || cb.sources[l].nullable || cb.sources[r].nullable) return;
            cb.joins[r - 1].eq.emplace_back(a, c);
        });
        cb.where.push_back(std::move(typed.value()));
    }
    return Status::OK();
}

// A decimal SUM's or AVG's type: the argument's scale at its family's
// widest precision, as the native fold answers (aggregate.md AG3).
SetType DecimalResult(const SetType& arg) {
    const bool wide = arg.type_val == catalog::kTypeValDecimalWide;
    return Concrete(arg.type_val,
                    catalog::PackDecimalLen(wide ? kMaxDecimalPrecisionWide : kMaxDecimalPrecision,
                                            catalog::DecimalScaleOf(arg.len)));
}

Status Runner::CompileGrouping(const QueryBlock& b, const std::vector<parser::OrderItem>& order,
                               const Scope& wide, CompiledBlock& cb) {
    const auto same_column = SameColumnIn(wide);
    for (const auto& g : b.group_by) {
        if (g->kind == Expr::Kind::kLiteral) {
            return Status::NotImplemented("GROUP BY a position or a constant is not supported" +
                                          At(g->byte_offset) + "; name the expression");
        }
        if (HasAggregate(g.get())) {
            return Status::InvalidArgument("an aggregate is not allowed in GROUP BY" +
                                           At(g->byte_offset));
        }
        // A key named twice is the native compile's slip (aggregate.md §2).
        for (const auto& earlier : b.group_by) {
            if (earlier.get() == g.get()) break;
            if (SameExpr(*earlier, *g, same_column)) {
                return Status::InvalidArgument("'" + NameOf(*g) + "' appears twice in GROUP BY" +
                                               At(g->byte_offset));
            }
        }
        auto typed = Type(*g, wide, cb, "in GROUP BY");
        if (!typed.ok()) return typed.status();
        if (typed.value()->type.type_val == catalog::kTypeValVector) {
            return VectorIsNoKey("GROUP BY", At(g->byte_offset));
        }
        LayerColumn col;
        col.name = NameOf(*g);
        if (g->kind == Expr::Kind::kColumn) col.qualifier = cb.wide[typed.value()->column_no].qualifier;
        col.type = typed.value()->type;
        cb.group_columns.push_back(col);
        cb.keys.push_back(std::move(typed.value()));
    }

    // Every aggregate the select list, HAVING and ORDER BY name, once each.
    std::vector<const Expr*> agg_nodes;
    const auto collect = [&](const Expr* e) {
        if (e == nullptr) return;
        ForEachAggregate(*e, [&](const Expr& a) {
            for (const Expr* seen : agg_nodes) {
                if (SameExpr(*seen, a, same_column)) return;
            }
            agg_nodes.push_back(&a);
        });
    };
    for (const parser::OutputItem& item : b.items) collect(item.expr.get());
    collect(b.having.get());
    for (const parser::OrderItem& o : order) collect(o.expr.get());

    for (const Expr* node : agg_nodes) {
        Agg agg;
        agg.func = node->agg_func;
        agg.distinct = node->agg_distinct;
        agg.node = node;
        SetType arg_type;
        if (node->lhs != nullptr) {
            auto typed = Type(*node->lhs, wide, cb, "inside another aggregate");
            if (!typed.ok()) return typed.status();
            arg_type = typed.value()->type;
            agg.arg = std::move(typed.value());
        }
        const std::string label = std::string(parser::AggFuncText(agg.func));
        const std::uint32_t tv = arg_type.type_val;
        if (tv == catalog::kTypeValFloat &&
            (agg.func == AggFunc::kSum || agg.func == AggFunc::kAvg)) {
            return Float64FoldNotBuilt(label, At(node->byte_offset));
        }
        if (catalog::IsUnorderedType(tv) &&
            (agg.func == AggFunc::kMin || agg.func == AggFunc::kMax)) {
            return HasNoOrder(tv, label, At(node->byte_offset));
        }
        if (tv == catalog::kTypeValVector && agg.func == AggFunc::kCount && agg.distinct) {
            return VectorIsNoKey(label + "(DISTINCT)", At(node->byte_offset));
        }
        switch (agg.func) {
            case AggFunc::kCount: agg.out = Concrete(catalog::kTypeValInt64, 0); break;
            case AggFunc::kMin:
            case AggFunc::kMax: agg.out = arg_type; break;
            case AggFunc::kSum:
                if (tv == catalog::kTypeValUint64) {
                    return Status::Unsupported("SUM over a uint64 value is not supported" +
                                               At(node->byte_offset) +
                                               "; half its range does not fit the int64 "
                                               "accumulator");
                }
                if (catalog::IsIntegerTypeVal(tv)) {
                    agg.out = Concrete(catalog::kTypeValInt64, 0);
                } else if (IsDecimalType(tv)) {
                    agg.out = DecimalResult(arg_type);
                } else {
                    return Status::InvalidArgument("SUM requires a signed integer or decimal "
                                                   "value, not " + SetTypeName(arg_type) +
                                                   At(node->byte_offset));
                }
                break;
            case AggFunc::kAvg:
                if (!IsDecimalType(tv)) {
                    return Status::InvalidArgument(
                        "AVG requires a decimal value, not " + SetTypeName(arg_type) +
                        At(node->byte_offset) +
                        "; the answer is given at the value's declared scale - CAST it to "
                        "DECIMAL(p, s), or compute SUM and COUNT");
                } else {
                    agg.out = DecimalResult(arg_type);
                }
                break;
        }
        LayerColumn col;
        col.name = label;
        col.type = agg.out;
        cb.group_columns.push_back(col);
        cb.aggs.push_back(std::move(agg));
    }

    return Status::OK();
}

Status Runner::CompileBlock(const QueryBlock& b, const std::vector<parser::OrderItem>& order,
                            const Scope* parent, CompiledQuery& q) {
    auto cbp = std::make_unique<CompiledBlock>();
    CompiledBlock& cb = *cbp;
    cb.distinct = b.distinct;
    if (b.has_from) {
        if (Status s = CompileSources(b, parent, q, cb); !s.ok()) return s;
    }

    Scope wide;
    wide.columns = &cb.wide;
    wide.width = cb.wide.size();
    wide.parent = parent;
    wide.owner = &q;
    wide.hidden = &cb.hidden;

    if (Status s = CompileWhere(b, wide, cb); !s.ok()) return s;

    bool aggregated = !b.group_by.empty() || b.having != nullptr;
    for (const parser::OutputItem& item : b.items) aggregated |= HasAggregate(item.expr.get());
    for (const parser::OrderItem& o : order) aggregated |= HasAggregate(o.expr.get());
    cb.grouped = aggregated;

    // The context the select list, HAVING and ORDER BY are typed in.
    Scope grouped_scope;
    std::function<std::optional<ResolvedColumn>(const Expr&)> computed;
    const auto same_column = SameColumnIn(wide);
    if (cb.grouped) {
        if (Status s = CompileGrouping(b, order, wide, cb); !s.ok()) return s;
        grouped_scope.columns = &cb.wide;  // names to refuse, see `resolve` below
        grouped_scope.width = cb.group_columns.size();
        grouped_scope.parent = parent;
        grouped_scope.owner = &q;
        grouped_scope.hidden = &cb.hidden;
        grouped_scope.grouped = true;
        computed = [&cb, &b, same_column](const Expr& e) -> std::optional<ResolvedColumn> {
            for (std::size_t i = 0; i < b.group_by.size(); ++i) {
                if (SameExpr(*b.group_by[i], e, same_column)) {
                    return ResolvedColumn{i, cb.keys[i]->type};
                }
            }
            if (e.kind == Expr::Kind::kAggregate) {
                for (std::size_t i = 0; i < cb.aggs.size(); ++i) {
                    if (SameExpr(*cb.aggs[i].node, e, same_column)) {
                        return ResolvedColumn{b.group_by.size() + i, cb.aggs[i].out};
                    }
                }
            }
            return std::nullopt;
        };
    }
    // A grouped context's typer: a column of this block that is not a key.
    const auto type_in_context = [&](const Expr& e, const char* clause)
        -> StatusOr<std::unique_ptr<TypedSetExpr>> {
        if (!cb.grouped) return Type(e, wide, cb, clause);
        ExprScope es;
        es.clause = clause;
        es.computed = computed;
        es.resolve = [&](const Expr& col) -> StatusOr<std::optional<ResolvedColumn>> {
            Scope local = wide;
            local.parent = nullptr;
            auto here = ResolveIn(local, col);
            if (!here.ok()) return here.status();
            if (here.value().has_value()) {
                return Status::InvalidArgument(
                    "column '" + (col.qualifier.empty() ? "" : col.qualifier + ".") + col.column +
                    "' must appear in GROUP BY or be used in an aggregate" + At(col.byte_offset));
            }
            if (parent == nullptr) return std::optional<ResolvedColumn>();
            auto outer = ResolveIn(*parent, col);
            if (!outer.ok() || !outer.value().has_value()) return outer;
            q.correlated = true;
            return std::optional<ResolvedColumn>(
                ResolvedColumn{cb.group_columns.size() + outer.value()->index,
                               outer.value()->type});
        };
        es.subquery = SubqueryTyper(grouped_scope, cb);
        return TypeQueryExpression(e, es);
    };
    if (b.having != nullptr) {
        auto typed = type_in_context(*b.having, "in HAVING");
        if (!typed.ok()) return typed.status();
        if (typed.value()->type.type_val != catalog::kTypeValBool) {
            return Status::InvalidArgument("HAVING needs a bool, not " +
                                           SetTypeName(typed.value()->type) +
                                           At(b.having->byte_offset));
        }
        cb.having = std::move(typed.value());
    }

    // ---- The select list ------------------------------------------------
    std::vector<const Expr*> item_exprs;  // per visible item, null for a star column
    for (const parser::OutputItem& item : b.items) {
        if (item.star) {
            if (cb.grouped) {
                return Status::InvalidArgument("* cannot be combined with GROUP BY or an "
                                               "aggregate" + At(item.byte_offset) +
                                               "; name the columns");
            }
            if (!b.has_from) {
                return Status::InvalidArgument("SELECT * needs a FROM" + At(item.byte_offset));
            }
            if (!cb.hidden.empty()) {
                return Status::NotImplemented("* over a join with USING is not supported" +
                                              At(item.byte_offset) + "; name the columns");
            }
            bool any = false;
            for (std::size_t c = 0; c < cb.wide.size(); ++c) {
                if (!item.star_qualifier.empty() && !IEq(cb.wide[c].qualifier, item.star_qualifier)) {
                    continue;
                }
                any = true;
                auto n = std::make_unique<TypedSetExpr>();
                n->kind = Expr::Kind::kColumn;
                n->column_no = c;
                n->type = cb.wide[c].type;
                n->byte_offset = item.byte_offset;
                LayerColumn out = cb.wide[c];
                out.qualifier.clear();
                q.columns.push_back(out);
                cb.items.push_back(std::move(n));
                item_exprs.push_back(nullptr);
            }
            if (!any) {
                return Status::InvalidArgument("no relation named '" + item.star_qualifier +
                                               "' in FROM" + At(item.byte_offset));
            }
            continue;
        }
        auto typed = type_in_context(*item.expr, "here");
        if (!typed.ok()) return typed.status();
        LayerColumn out;
        if (!item.alias.empty()) {
            out.name = item.alias;
        } else {
            const std::string heading = HeadingOf(*item.expr, item.text);
            const Expr& x = *item.expr;
            out.name = x.kind == Expr::Kind::kColumn      ? x.column
                       : x.kind == Expr::Kind::kAggregate ? std::string(parser::AggFuncText(x.agg_func))
                                                          : heading;
            if (heading != out.name) out.heading = heading;
        }
        out.type = typed.value()->type;
        if (!cb.grouped && item.expr->kind == Expr::Kind::kColumn &&
            typed.value()->column_no < cb.wide.size()) {
            out.keystone = cb.wide[typed.value()->column_no].keystone;
            out.driving_keystone = cb.wide[typed.value()->column_no].driving_keystone;
        }
        q.columns.push_back(out);
        cb.items.push_back(std::move(typed.value()));
        item_exprs.push_back(item.expr.get());
    }
    cb.visible = cb.items.size();
    if (cb.distinct) {
        for (const auto& item : cb.items) {
            if (item->type.type_val == catalog::kTypeValVector) {
                return VectorIsNoKey("SELECT DISTINCT", At(item->byte_offset));
            }
        }
    }

    // ---- ORDER BY: a position, an output name, or an expression -----------
    for (const parser::OrderItem& o : order) {
        const Expr& e = *o.expr;
        // A star column or a bare column item of that name is the same column
        // the input name reads; only two different output columns of one
        // name are ambiguous.
        auto found = OutputColumn(e, q.columns, cb.visible, [&](std::size_t x, std::size_t y) {
            const TypedSetExpr& a = *cb.items[x];
            const TypedSetExpr& c = *cb.items[y];
            return a.kind == Expr::Kind::kColumn && c.kind == Expr::Kind::kColumn &&
                   a.column_no == c.column_no;
        });
        if (!found.ok()) return found.status();
        std::optional<std::size_t> index = found.value();
        if (!index.has_value()) {
            for (std::size_t i = 0; i < cb.visible; ++i) {
                if (item_exprs[i] != nullptr && SameExpr(*item_exprs[i], e, same_column)) {
                    index = i;
                    break;
                }
            }
        }
        if (!index.has_value()) {
            if (cb.distinct) {
                return Status::InvalidArgument(
                    "for SELECT DISTINCT, an ORDER BY expression must appear in the select list" +
                    At(e.byte_offset));
            }
            auto typed = type_in_context(e, "here");
            if (!typed.ok()) return typed.status();
            index = cb.items.size();
            cb.items.push_back(std::move(typed.value()));
        }
        if (const std::uint32_t tv = cb.items[*index]->type.type_val;
            catalog::IsUnorderedType(tv)) {
            return HasNoOrder(tv, "ORDER BY", At(e.byte_offset));
        }
        q.sort.emplace_back(*index, o.descending);
    }
    q.block = std::move(cbp);
    return Status::OK();
}

// ---- Execution -------------------------------------------------------------

StatusOr<AstValue> Runner::AnswerSubquery(CompiledBlock& b, const TypedSetExpr& node,
                                          const Row& row, const AstValue* operand) {
    CompiledQuery& q = *b.subqueries[node.subquery_id];
    auto result = Execute(q, row);
    if (!result.ok()) return result.status();
    const RowSet& rs = *result.value();
    AstValue out;
    switch (node.op) {
        case ExprOp::kExists:
            out.type = ValueType::kInt;
            out.int_val = rs.rows.empty() ? 0 : 1;
            return out;
        case ExprOp::kScalarSubquery:
            if (rs.rows.size() > 1) {
                return Status::CardinalityViolation(
                    "a subquery used as a value returned " + std::to_string(rs.rows.size()) +
                    " rows" + At(node.byte_offset) + "; it may return at most one");
            }
            return rs.rows.empty() ? AstValue{} : rs.rows.front().front();
        case ExprOp::kInSubquery: {
            out.type = ValueType::kInt;
            out.int_val = 0;
            // Over no rows `IN` is false whatever its operand, so
            // `NULL NOT IN (empty)` is true; only then does a NULL operand
            // make the answer unknown.
            if (rs.rows.empty()) return out;
            if (IsNull(*operand)) return AstValue{};
            bool unknown = false;
            auto want = OrderKeyOf(node.lhs->type.type_val, *operand);
            if (!want.ok()) return want.status();
            for (const Row& r : rs.rows) {
                if (IsNull(r.front())) {
                    unknown = true;
                    continue;
                }
                auto got = OrderKeyOf(rs.columns.front().type.type_val, r.front());
                if (!got.ok()) return got.status();
                if (want.value().Compare(got.value()) == 0) {
                    out.int_val = 1;
                    return out;
                }
            }
            if (unknown) return AstValue{};
            return out;
        }
        default: return Status::Corruption("a subquery node of an unknown form");
    }
}

StatusOr<AstValue> Runner::Eval(const TypedSetExpr& e, const Row& row, CompiledBlock& b) {
    const SubqueryEvaluator sub = [this, &b](const TypedSetExpr& node, const Row& r,
                                             const AstValue* operand) {
        return AnswerSubquery(b, node, r, operand);
    };
    return EvaluateQueryExpression(e, row, context_, b.subqueries.empty() ? nullptr : &sub);
}

StatusOr<bool> Runner::Holds(const TypedSetExpr& e, const Row& row, CompiledBlock& b) {
    auto v = Eval(e, row, b);
    if (!v.ok()) return v.status();
    return IsTrue(v.value());  // UNKNOWN keeps no row (BU-R4)
}

Row Concat(const Row& a, const Row& b) {
    Row out;
    out.reserve(a.size() + b.size());
    out.insert(out.end(), a.begin(), a.end());
    out.insert(out.end(), b.begin(), b.end());
    return out;
}

void Runner::NoteReads(CompiledQuery& root) {
    std::vector<CompiledQuery*> open{&root};
    while (!open.empty()) {
        CompiledQuery& q = *open.back();
        open.pop_back();
        if (q.op != Query::Op::kBlock) {
            open.push_back(q.lhs.get());
            open.push_back(q.rhs.get());
            continue;
        }
        CompiledBlock& b = *q.block;
        for (const auto& sub : b.subqueries) open.push_back(sub.get());
        std::vector<bool> reads(b.wide.size(), false);
        // A subquery may read a column of this block as an outer one.
        const bool all = std::any_of(b.subqueries.begin(), b.subqueries.end(),
                                     [](const auto& sub) { return sub->correlated; });
        const auto note = [&reads](const TypedSetExpr* e) {
            if (e == nullptr) return;
            ForEachColumn(*e, [&reads](std::size_t c) {
                if (c < reads.size()) reads[c] = true;  // past it, an enclosing query's
            });
        };
        for (const Join& j : b.joins) note(j.on.get());
        for (const auto& w : b.where) note(w.get());
        for (const auto& k : b.keys) note(k.get());
        for (const Agg& a : b.aggs) note(a.arg.get());
        // Over a grouped block these read the group's row.
        if (!b.grouped) {
            for (const auto& item : b.items) note(item.get());
        }
        // Each row of the one walk is a row of the answer, in its order.
        std::optional<std::uint64_t> enough;
        if (b.joins.empty() && b.where.empty() && !b.grouped && !b.distinct && q.sort.empty() &&
            q.limit.has_value() && *q.limit <= UINT64_MAX - q.offset) {
            enough = q.offset + *q.limit;
        }
        for (Source& s : b.sources) {
            if (s.derived != nullptr) {
                open.push_back(s.derived.get());
                continue;
            }
            Walk& walk = walks_[WalkKey(s)];
            walk.reads.resize(s.columns.size(), false);
            for (std::size_t c = 0; c < s.columns.size(); ++c) {
                if (all || reads[s.offset + c]) walk.reads[c] = true;
            }
            if (!enough.has_value()) {
                walk.enough.reset();
            } else if (walk.enough.has_value()) {
                walk.enough = std::max(*walk.enough, *enough);
            }
        }
    }
}

StatusOr<std::shared_ptr<const std::vector<Row>>> Runner::SourceRows(Source& s) {
    if (s.derived != nullptr) {
        auto rs = Execute(*s.derived, Row{});
        if (!rs.ok()) return rs.status();
        return std::shared_ptr<const std::vector<Row>>(rs.value(), &rs.value()->rows);
    }
    Walk& walk = walks_[WalkKey(s)];
    if (walk.rows != nullptr) return walk.rows;
    auto walked = host_.WalkRelation(s.rel, s.pushed, s.columns, walk.reads, walk.enough);
    if (!walked.ok()) return walked.status();
    if (Status c = Cap(walked.value().rows.size(), "relation walk"); !c.ok()) return c;
    // Every expression was typed against the description; a row of another
    // width - a relation changed under the statement - would be read out of
    // bounds, so it is refused instead.
    for (const Row& r : walked.value().rows) {
        if (r.size() != s.columns.size()) {
            return Status::TxnConflict("relation '" + s.rel.table_name +
                                       "' changed while the statement read it" +
                                       At(s.rel.byte_offset) + "; run it again");
        }
    }
    walk.rows = std::make_shared<const std::vector<Row>>(std::move(walked.value().rows));
    return walk.rows;
}

StatusOr<std::vector<Row>> Runner::JoinRows(const Join& j, const std::vector<Row>& left,
                                            const std::vector<Row>& right, CompiledBlock& b,
                                            const Row& outer) {
    std::vector<Row> out;
    std::vector<bool> right_matched(right.size(), false);
    const Row left_nulls(j.left_width);
    const Row right_nulls(j.right_width);

    // Candidates by the hashed equalities; every pair when there are none.
    // A NULL key matches nothing: its `=` is unknown, so the `AND` is not true.
    const auto key_of = [&j](const Row& row, bool left_side) -> StatusOr<std::optional<std::string>> {
        std::string key;
        for (const auto& [l, r] : j.eq) {
            const AstValue& v = left_side ? row[l->column_no] : row[r->column_no - j.left_width];
            if (IsNull(v)) return std::optional<std::string>();
            if (Status s = AppendKey(key, v, l->type); !s.ok()) return s;
        }
        return std::optional<std::string>(std::move(key));
    };
    std::unordered_map<std::string, std::vector<std::size_t>> index;
    if (!j.eq.empty()) {
        for (std::size_t r = 0; r < right.size(); ++r) {
            auto key = key_of(right[r], false);
            if (!key.ok()) return key.status();
            if (key.value().has_value()) index[*key.value()].push_back(r);
        }
    }
    std::vector<std::size_t> all;
    if (j.eq.empty()) {
        all.resize(right.size());
        for (std::size_t r = 0; r < right.size(); ++r) all[r] = r;
    }
    static const std::vector<std::size_t> kNone;
    for (const Row& l : left) {
        const std::vector<std::size_t>* candidates = &all;
        if (!j.eq.empty()) {
            auto key = key_of(l, true);
            if (!key.ok()) return key.status();
            auto it = key.value().has_value() ? index.find(*key.value()) : index.end();
            candidates = it == index.end() ? &kNone : &it->second;
        }
        bool matched = false;
        for (std::size_t r : *candidates) {
            Row combined = Concat(l, right[r]);
            if (j.on != nullptr) {
                auto ok = Holds(*j.on, outer.empty() ? combined : Concat(combined, outer), b);
                if (!ok.ok()) return ok.status();
                if (!ok.value()) continue;
            }
            matched = true;
            right_matched[r] = true;
            out.push_back(std::move(combined));
            if (Status c = Cap(out.size(), "join"); !c.ok()) return c;
        }
        if (!matched && (j.kind == JoinKind::kLeft || j.kind == JoinKind::kFull)) {
            out.push_back(Concat(l, right_nulls));
            if (Status c = Cap(out.size(), "join"); !c.ok()) return c;
        }
    }
    if (j.kind == JoinKind::kRight || j.kind == JoinKind::kFull) {
        for (std::size_t r = 0; r < right.size(); ++r) {
            if (right_matched[r]) continue;
            out.push_back(Concat(left_nulls, right[r]));
            if (Status c = Cap(out.size(), "join"); !c.ok()) return c;
        }
    }
    return out;
}

// One group's running state for one aggregate.
struct AggState {
    std::int64_t count = 0;
    Int128 sum = 0;
    AstValue best;  // MIN/MAX
    std::set<std::string> seen;  // DISTINCT
};

StatusOr<std::vector<Row>> Runner::GroupRows(CompiledBlock& b, const std::vector<Row>& rows,
                                             const Row& outer) {
    struct Group {
        Row keys;
        std::vector<AggState> states;
    };
    std::vector<Group> groups;
    std::unordered_map<std::string, std::size_t> by_key;
    // The global group is founded uncapped, as the native fold founds it
    // (`Aggregator::Reset`): only a GROUP BY's groups count, so 0 refuses
    // every grouped statement and no global one.
    if (b.keys.empty()) groups.push_back(Group{{}, std::vector<AggState>(b.aggs.size())});
    std::size_t distinct_entries = 0;  // summed over every set (aggregate.md AG11)
    for (const Row& wide_row : rows) {
        const Row eval = outer.empty() ? wide_row : Concat(wide_row, outer);
        std::size_t g = 0;
        if (!b.keys.empty()) {
            Row keys;
            keys.reserve(b.keys.size());
            std::string key;
            for (const auto& k : b.keys) {
                auto v = Eval(*k, eval, b);
                if (!v.ok()) return v.status();
                if (Status s = AppendKey(key, v.value(), k->type); !s.ok()) return s;
                keys.push_back(std::move(v.value()));
            }
            auto it = by_key.find(key);
            if (it == by_key.end()) {
                if (groups.size() >= limits_.max_groups) {
                    return Status::ResourceExhausted(
                        "this statement would hold more than aggregate_max_groups (" +
                        std::to_string(limits_.max_groups) + ") groups (BU-Q10)");
                }
                groups.push_back(Group{std::move(keys), std::vector<AggState>(b.aggs.size())});
                it = by_key.emplace(std::move(key), groups.size() - 1).first;
            }
            g = it->second;
        }
        for (std::size_t a = 0; a < b.aggs.size(); ++a) {
            const Agg& agg = b.aggs[a];
            AggState& st = groups[g].states[a];
            if (agg.arg == nullptr) {  // COUNT(*)
                ++st.count;
                continue;
            }
            auto v = Eval(*agg.arg, eval, b);
            if (!v.ok()) return v.status();
            if (IsNull(v.value())) continue;
            if (agg.distinct) {
                std::string key;
                if (Status s = AppendKey(key, v.value(), agg.arg->type); !s.ok()) return s;
                if (st.seen.count(key) != 0) continue;
                if (distinct_entries >= limits_.max_distinct) {
                    return Status::ResourceExhausted(
                        "this statement exceeded aggregate_max_distinct (" +
                        std::to_string(limits_.max_distinct) + ")" + At(agg.node->byte_offset) +
                        "; no partial answer is emitted");
                }
                ++distinct_entries;
                st.seen.insert(std::move(key));
            }
            ++st.count;
            switch (agg.func) {
                case AggFunc::kCount: break;
                case AggFunc::kSum:
                case AggFunc::kAvg: {
                    auto n = NumberOf(v.value());
                    if (!n.ok()) return n.status();
                    // Checked at every step in the native fold's accumulator
                    // (aggregate.md AG3): int64, int128 for a DECIMAL128 -
                    // so a sum crossing INT64_MAX fails even if it comes back.
                    const bool wide = agg.out.type_val == catalog::kTypeValDecimalWide;
                    if (__builtin_add_overflow(st.sum, n.value(), &st.sum) ||
                        (!wide && (st.sum > std::numeric_limits<std::int64_t>::max() ||
                                   st.sum < std::numeric_limits<std::int64_t>::min()))) {
                        return Status::OutOfRange("SUM overflow in " +
                                                  std::string(parser::AggFuncText(agg.func)) +
                                                  At(agg.node->byte_offset));
                    }
                    break;
                }
                case AggFunc::kMin:
                case AggFunc::kMax: {
                    if (IsNull(st.best)) {
                        st.best = v.value();
                        break;
                    }
                    auto x = OrderKeyOf(agg.arg->type.type_val, v.value());
                    if (!x.ok()) return x.status();
                    auto y = OrderKeyOf(agg.arg->type.type_val, st.best);
                    if (!y.ok()) return y.status();
                    const int c = x.value().Compare(y.value());
                    if (agg.func == AggFunc::kMin ? c < 0 : c > 0) st.best = v.value();
                    break;
                }
            }
        }
    }

    std::vector<Row> out;
    for (Group& grp : groups) {
        Row group_row = std::move(grp.keys);
        for (std::size_t a = 0; a < b.aggs.size(); ++a) {
            const Agg& agg = b.aggs[a];
            const AggState& st = grp.states[a];
            switch (agg.func) {
                case AggFunc::kCount: {
                    AstValue v;
                    v.type = ValueType::kInt;
                    v.int_val = st.count;
                    group_row.push_back(v);
                    break;
                }
                case AggFunc::kSum: {
                    if (st.count == 0) {
                        group_row.emplace_back();
                        break;
                    }
                    group_row.push_back(AggregateValue(st.sum, agg.out));
                    break;
                }
                case AggFunc::kAvg: {
                    if (st.count == 0) {
                        group_row.emplace_back();
                        break;
                    }
                    // Half to even at the value's own scale (aggregate.md §3.4).
                    const Int128 n = st.count;
                    Int128 q = st.sum / n;
                    const Int128 r = st.sum % n;
                    const Int128 twice = (r < 0 ? -r : r) * 2;
                    if (twice > n || (twice == n && (q % 2 != 0))) q += st.sum < 0 ? -1 : 1;
                    group_row.push_back(AggregateValue(q, agg.out));
                    break;
                }
                case AggFunc::kMin:
                case AggFunc::kMax: group_row.push_back(st.best); break;
            }
        }
        out.push_back(std::move(group_row));
    }
    return out;
}

StatusOr<std::vector<Row>> Runner::ExecuteBlock(CompiledBlock& b, const Row& outer) {
    // The rows in hand: `own`, or a walk's or a derived table's held for the
    // statement, which are read in place and copied only where kept.
    std::vector<Row> own;
    std::shared_ptr<const std::vector<Row>> held;
    const std::vector<Row>* rows = &own;
    if (b.reads_nothing) {
        // No row, whatever the FROM; an ungrouped aggregate still has its one.
    } else if (b.sources.empty()) {
        own.emplace_back();  // SELECT without FROM: one row of no columns
    } else {
        auto first = SourceRows(b.sources[0]);
        if (!first.ok()) return first.status();
        held = std::move(first.value());
        rows = held.get();
        for (std::size_t j = 0; j < b.joins.size(); ++j) {
            auto right = SourceRows(b.sources[j + 1]);
            if (!right.ok()) return right.status();
            auto joined = JoinRows(b.joins[j], *rows, *right.value(), b, outer);
            if (!joined.ok()) return joined.status();
            own = std::move(joined.value());
            rows = &own;
        }
    }
    if (!b.where.empty()) {
        std::vector<Row> kept;
        for (std::size_t i = 0; i < rows->size(); ++i) {
            const Row& r = (*rows)[i];
            const Row with_outer = outer.empty() ? Row{} : Concat(r, outer);
            const Row& eval = outer.empty() ? r : with_outer;
            bool keep = true;
            for (const auto& w : b.where) {
                auto ok = Holds(*w, eval, b);
                if (!ok.ok()) return ok.status();
                if (!ok.value()) {
                    keep = false;
                    break;
                }
            }
            if (!keep) continue;
            if (rows == &own) {
                kept.push_back(std::move(own[i]));
            } else {
                kept.push_back(r);
            }
        }
        own = std::move(kept);
        rows = &own;
    }
    if (b.grouped) {
        auto grouped = GroupRows(b, *rows, outer);
        if (!grouped.ok()) return grouped.status();
        own = std::move(grouped.value());
        rows = &own;
        if (b.having != nullptr) {
            std::vector<Row> kept;
            for (Row& r : own) {
                auto ok = Holds(*b.having, outer.empty() ? r : Concat(r, outer), b);
                if (!ok.ok()) return ok.status();
                if (ok.value()) kept.push_back(std::move(r));
            }
            own = std::move(kept);
        }
    }
    std::vector<Row> out;
    out.reserve(rows->size());
    std::set<std::string> seen;
    for (const Row& r : *rows) {
        const Row with_outer = outer.empty() ? Row{} : Concat(r, outer);
        const Row& eval = outer.empty() ? r : with_outer;
        Row item_row;
        item_row.reserve(b.items.size());
        for (const auto& item : b.items) {
            auto v = Eval(*item, eval, b);
            if (!v.ok()) return v.status();
            item_row.push_back(std::move(v.value()));
        }
        if (b.distinct) {
            std::string key;
            for (std::size_t i = 0; i < b.visible; ++i) {
                if (Status s = AppendKey(key, item_row[i], b.items[i]->type); !s.ok()) return s;
            }
            if (!seen.insert(std::move(key)).second) continue;
        }
        out.push_back(std::move(item_row));
    }
    return out;
}

Status Runner::SortAndCut(CompiledQuery& q, std::vector<Row>& rows) {
    if (!q.sort.empty()) {
        if (Status c = Cap(rows.size(), "ORDER BY"); !c.ok()) return c;
        std::vector<std::vector<OrderKey>> keys(rows.size());
        for (std::size_t r = 0; r < rows.size(); ++r) {
            for (std::size_t k = 0; k < q.sort.size(); ++k) {
                const std::size_t at = q.sort[k].first;
                const SetType& type = q.block != nullptr ? q.block->items[at]->type : q.columns[at].type;
                auto key = OrderKeyOf(type.type_val, rows[r][at]);
                if (!key.ok()) return key.status();
                keys[r].push_back(std::move(key.value()));
            }
        }
        std::vector<std::size_t> order(rows.size());
        for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            for (std::size_t k = 0; k < q.sort.size(); ++k) {
                const int c = keys[a][k].Compare(keys[b][k]);
                if (c != 0) return q.sort[k].second ? c > 0 : c < 0;
            }
            return false;
        });
        std::vector<Row> sorted;
        sorted.reserve(rows.size());
        for (std::size_t i : order) sorted.push_back(std::move(rows[i]));
        rows = std::move(sorted);
    }
    const std::size_t skip = static_cast<std::size_t>(std::min<std::uint64_t>(q.offset, rows.size()));
    rows.erase(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(skip));
    if (q.limit.has_value() && rows.size() > *q.limit) rows.resize(static_cast<std::size_t>(*q.limit));
    return Status::OK();
}

Status Runner::ExecuteSetOperation(CompiledQuery& q, const Row& outer, std::vector<Row>& rows,
                                   SeenKeys& seen) {
    auto r = Execute(*q.rhs, outer);
    if (!r.ok()) return r.status();
    std::vector<Row> theirs = Take(std::move(r.value()));
    std::vector<SetType> types;
    std::vector<std::uint32_t> type_vals;
    for (const LayerColumn& c : q.columns) {
        types.push_back(c.type);
        type_vals.push_back(c.type.type_val);
    }
    const std::size_t width = types.size();
    const auto key_of = [&](const Row& row) { return KeyOf(row, 0, width, types); };
    if (q.op == Query::Op::kUnion) {
        if (Status c = Cap(rows.size() + theirs.size(), "UNION"); !c.ok()) return c;
        if (q.all) {
            for (Row& row : theirs) rows.push_back(std::move(row));
            seen.hold = false;
        } else {
            const auto keep_new = [&](std::vector<Row>& from, std::vector<Row>& into) -> Status {
                for (Row& row : from) {
                    auto k = key_of(row);
                    if (!k.ok()) return k.status();
                    if (seen.keys.insert(std::move(k.value())).second) into.push_back(std::move(row));
                }
                return Status::OK();
            };
            if (!seen.hold || seen.type_vals != type_vals) {
                seen.keys.clear();
                std::vector<Row> kept;
                if (Status s = keep_new(rows, kept); !s.ok()) return s;
                rows = std::move(kept);
            }
            if (Status s = keep_new(theirs, rows); !s.ok()) return s;
            seen.hold = true;
        }
    } else {
        // INTERSECT and EXCEPT: by multiplicity on the right.
        std::map<std::string, std::size_t> right;
        for (const Row& row : theirs) {
            auto k = key_of(row);
            if (!k.ok()) return k.status();
            ++right[k.value()];
        }
        std::set<std::string> emitted;
        std::vector<Row> out;
        for (Row& row : rows) {
            auto k = key_of(row);
            if (!k.ok()) return k.status();
            auto it = right.find(k.value());
            const bool present = it != right.end() && it->second > 0;
            const bool keep = q.op == Query::Op::kIntersect ? present : !present;
            if (q.all) {
                if (present) --it->second;  // each right row answers one left row
                if (keep) out.push_back(std::move(row));
            } else if (keep && emitted.insert(k.value()).second) {
                out.push_back(std::move(row));
            }
        }
        rows = std::move(out);
        seen.keys = std::move(emitted);
        seen.hold = !q.all;
    }
    seen.type_vals = std::move(type_vals);
    const std::size_t before = rows.size();
    if (Status s = SortAndCut(q, rows); !s.ok()) return s;
    if (rows.size() != before) seen.hold = false;
    return Status::OK();
}

StatusOr<std::shared_ptr<RowSet>> Runner::Execute(CompiledQuery& q, const Row& outer) {
    if (!q.correlated && q.cached != nullptr) return q.cached;
    // Down the left operands to the first this run holds the rows of, then up
    // again one operation at a time (`Compile`'s chain).
    std::vector<CompiledQuery*> chain;
    CompiledQuery* at = &q;
    while (at->op != Query::Op::kBlock && (at->correlated || at->cached == nullptr)) {
        chain.push_back(at);
        at = at->lhs.get();
    }
    std::vector<Row> rows;
    SeenKeys seen;
    // Kept where it is read again: the query's own result, below, and under a
    // correlated operation the uncorrelated chain it starts from. A result per
    // operation would be quadratic in the chain.
    const auto keep = [&](CompiledQuery& done) {
        if (done.correlated || chain.empty() || !chain.back()->correlated) return;
        done.cached = std::make_shared<RowSet>(RowSet{done.columns, rows});
    };
    if (!at->correlated && at->cached != nullptr) {
        rows = at->cached->rows;
    } else {
        auto r = ExecuteBlock(*at->block, at->correlated ? outer : Row{});
        if (!r.ok()) return r.status();
        rows = std::move(r.value());
        if (Status s = SortAndCut(*at, rows); !s.ok()) return s;
        for (Row& row : rows) row.resize(at->block->visible);
        keep(*at);
    }
    while (!chain.empty()) {
        CompiledQuery& next = *chain.back();
        chain.pop_back();
        if (Status s = ExecuteSetOperation(next, outer, rows, seen); !s.ok()) return s;
        keep(next);
    }
    auto out = std::make_shared<RowSet>(RowSet{q.columns, std::move(rows)});
    if (!q.correlated) q.cached = out;
    return out;
}

}  // namespace

StatusOr<RowSet> RunQuery(const parser::Query& query, std::string_view sql, LayerHost& host,
                          const StatementContext& context, const LayerLimits& limits) {
    Runner runner(sql, host, context, limits);
    auto compiled = runner.Compile(query, nullptr);
    if (!compiled.ok()) return compiled.status();
    runner.NoteReads(*compiled.value());
    auto out = runner.Execute(*compiled.value(), Row{});
    if (!out.ok()) return out.status();
    // The outermost result is read once, so its cache gives it up.
    return std::move(*out.value());
}

StatusOr<std::vector<LayerColumn>> DescribeQuery(const parser::Query& query, std::string_view sql,
                                                 LayerHost& host, const StatementContext& context,
                                                 const LayerLimits& limits) {
    Runner runner(sql, host, context, limits);
    auto compiled = runner.Compile(query, nullptr);
    if (!compiled.ok()) return compiled.status();
    return compiled.value()->columns;
}

}  // namespace kds::exec
