#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/exec/functions.hpp"
#include "kds/parser/ast.hpp"

// **Typing a SET value expression at compile** (BJ-S3,
// `instructions/v3.0.0/workorder-bj-expression-update.md` BJ-R3, BJ-R4,
// BJ-R5; the rules as a table in `docs/spec/types.md` §3.2).
//
// `TypeSetExpression` resolves a parsed `parser::Expr` against the target
// relation's schema into a `TypedSetExpr`: every column reference bound to
// its position, every literal coerced to the type its context gives it by
// the routines `EncodeOneValue` and `CoerceLiteralToColumn` already own, and
// every node carrying the type it yields. A tree that does not type is
// refused here, at compile, naming the types and the byte - whether or not
// any row matches (§1.3's point: today a mistyped literal is refused only at
// a row's encode).
//
// **No implicit conversion** (W3, BJ-Q2 (b)): an operator's operands are one
// exact type. The only conversions are the literal's - an untyped literal
// takes the other operand's type, or the target's - and the explicit `CAST`
// BJ-S5 builds. `varchar` and `char` are one family for `||` and for an
// assignment (a `char`'s length is a per-row check, as it is for a bare
// literal), and an integer literal scaling a decimal is scale 0 (BJ-R3).
//
// Pure: no page is read, no state is kept. The tree it returns is what
// BJ-S4's evaluator walks (`EvaluateSetExpression`), once per qualifying row.

namespace kds::exec {

// What a sub-expression yields. A literal has no type until its context
// gives one; everything else is `kConcrete`, meaning a concrete
// `(type_val, len)` exactly as a `sys.columns` row spells it.
struct SetType {
    enum class Kind : std::uint8_t {
        kNull,      // the NULL literal, before a context types it
        kInteger,   // an integer literal
        kNumeric,   // a bare number with a point, `1.5`
        kString,    // a quoted string
        // A decimal of a fixed scale whose precision its context gives: what
        // `ROUND(x, 2)` yields, so `SET price = ROUND(price / 3, 2)` is a
        // `decimal(10, 2)` whatever precision the quotient had (BJ-Q3 (a)).
        // `type_val` and `len` carry the natural type a context-free use takes.
        kScaled,
        kConcrete,  // a column's type: `type_val`, and `len` for char, decimal and vector
    };
    Kind kind = Kind::kNull;
    std::uint32_t type_val = 0;
    std::uint32_t len = 0;

    bool concrete() const noexcept { return kind == Kind::kConcrete; }
    bool operator==(const SetType&) const = default;
};

// `int64`, `decimal(10,2)`, `char(8)`, `integer literal`, ... - what a
// refusal names.
std::string SetTypeName(const SetType& t);

// The scalar functions a SET value may call (BJ-Q5, BJ-Q4) are the function
// catalog's entries with a value form (`functions.hpp`'s `SetFunction`,
// FP-S1): one lookup, and each entry's purity declared there. All are pure
// functions of their arguments except `NOW()` and `CURRENT_DATE`, which are
// stable - one value per statement (`StatementContext`).

// One value two or more nodes of a kept statement yield, computed by the
// first evaluation that reaches one of them (`ShareConstantNodes`).
struct SharedConstant {
    bool computed = false;
    parser::AstValue value;
};

struct TypedSetExpr {
    parser::Expr::Kind kind = parser::Expr::Kind::kLiteral;
    parser::ExprOp op = parser::ExprOp::kAdd;
    SetType type;

    std::uint32_t byte_offset = 0;
    std::uint32_t op_byte_offset = 0;

    // kLiteral: the value coerced to `type` when the context typed it.
    parser::AstValue literal;
    // kLiteral: the ordinal of the `?` this value was bound into, or -1. Also
    // -1 where the node's type was read from the value's digits, which no
    // other value of its kind need share.
    std::int32_t hole = -1;
    // kLiteral: where the value stands instead of in `literal`, or null: a
    // bound value read in place (`RebindHoleLeaves`), which answers for this
    // node until the next rebind. Its byte is not the marker's, which
    // `literal.byte_offset` keeps.
    const parser::AstValue* bound = nullptr;
    // The value this node shares with its equals, or null (`kept_write.hpp`).
    SharedConstant* shared = nullptr;
    // kColumn: the position in the relation's schema (0 is the tuple key, which an
    // expression may read, BJ-R5).
    std::size_t column_no = 0;
    // kCall with kFunction: which one, and ROUND/TRUNC's number of places.
    SetFunction function = SetFunction::kNone;
    std::uint32_t places = 0;

    std::unique_ptr<TypedSetExpr> lhs;  // kUnary's operand, kBinary's left
    std::unique_ptr<TypedSetExpr> rhs;
    // kCall: `kCase`'s `[when, then, ..., else?]`, or the n-ary forms' operands.
    std::vector<std::unique_ptr<TypedSetExpr>> args;
    // kSubquery under the query layer (BU-S4): the handle `ExprScope::subquery`
    // gave, passed back to the `SubqueryEvaluator`; `lhs` is an `IN`'s operand.
    std::size_t subquery_id = 0;
};

// A scalar subquery's answer (BJ-S7): the single value it returned, or NULL
// for no row, and the type of its one column.
struct SubqueryResult {
    SetType type;
    parser::AstValue value;
};

// Runs one `(SELECT ...)` of a SET value and answers it. The dispatcher's,
// because running a query needs the catalog, the pages and a snapshot, none of
// which a typer has; null where a caller has none, and a subquery is then
// refused `NotImplemented`.
using SubqueryResolver = std::function<StatusOr<SubqueryResult>(const parser::Expr& node)>;

// Types `expr` for assignment to `target`. The result is concrete and
// assignable to `target`, or the status says why not. **A subquery is run
// here, once, and its answer is a constant of the tree** (BJ-Q6): every row
// reads the value the statement's snapshot gave before the walk began.
//
// `holes`, where given, holds the values of the `?`s a kept parse's
// expression still carries (`parser/kept_parse.hpp`): a hole is typed as the
// literal bound into it, at the marker's byte. A hole with none is refused as
// no literal of an expression.
StatusOr<std::unique_ptr<TypedSetExpr>> TypeSetExpression(const catalog::TableAccess& access,
                                                          const parser::Expr& expr,
                                                          const catalog::SysColumnRow& target,
                                                          const SubqueryResolver* subqueries = nullptr,
                                                          const std::vector<parser::HoleValue>* holes = nullptr);

// **One hole of a typed tree, for a later run's value** (`kept_write.hpp`).
struct HoleLeaf {
    TypedSetExpr* node = nullptr;  // in the tree, which outlives this
    std::size_t hole = 0;
    // The kind of literal it was typed from (`parser::HoleValue`), and the
    // type its context gave it.
    parser::ValueType kind = parser::ValueType::kNull;
    bool bare_numeric = false;
    SetType type;
};

// Appends `tree`'s hole leaves to `leaves` where `tree`, typed from `expr`
// with `holes`, is a function of the schema and of the holes' *kinds* alone;
// false where it is not. It is not where the typer read a hole's value as
// part of a type (`ROUND(x, ?)`'s places, a `CAST` of a bare numeric), each
// of which leaves the tree without that hole, or where the expression holds
// a subquery, whose answer is one statement's.
bool CollectHoleLeaves(const parser::Expr& expr, TypedSetExpr& tree,
                       const std::vector<parser::HoleValue>& holes,
                       std::vector<HoleLeaf>* leaves);

// Gives every leaf its value of `holes`, coerced to the leaf's type by the
// typer's own routine; a value the type takes as it is stands where it is
// bound, so **`holes` must outlive every reading of the trees** before the
// next rebind. True: the trees are what typing with these values
// yields. False - a value of another kind, or one its type refuses - says
// only that the caller types the expression whole, which words the refusal;
// the leaves may be given values again.
bool RebindHoleLeaves(std::span<const HoleLeaf> leaves,
                      const std::vector<parser::HoleValue>& holes);

// **A constant written twice is computed once.** Finds, among `trees` - one
// statement's, their hole leaves collected - the function, cast and
// arithmetic nodes that read no column and no clock and are equal node for
// node, and gives each group one `SharedConstant` of `into`, whose elements
// must not move while the trees live. The first evaluation that reaches one
// of a group fills it and the others read it, so an operand a `CASE` skips is
// still not evaluated; a refused evaluation fills nothing, and every node
// words its own refusal. The caller clears `computed` at each rebind.
void ShareConstantNodes(std::span<TypedSetExpr* const> trees, std::deque<SharedConstant>* into);

// ---- The query layer's typing (BU-S4, BU-Q11) -------------------------------
//
// The same typer over a row the query layer assembles rather than one
// relation's schema: a column resolves to a position in that row through
// `ExprScope::resolve`, an expression a grouped block has computed already (a
// `GROUP BY` key, an aggregate) answers as a column of the group row through
// `computed`, and a subquery is typed - and later answered - by the layer.

struct ResolvedColumn {
    std::size_t index = 0;
    SetType type;
};

struct ExprScope {
    // A column reference: nullopt when nothing by that name is in scope, a
    // refusal for an ambiguous one.
    std::function<StatusOr<std::optional<ResolvedColumn>>(const parser::Expr& column)> resolve;
    // Asked before a node is typed; may be empty.
    std::function<std::optional<ResolvedColumn>(const parser::Expr& node)> computed;
    // A query-layer subquery node (`Expr::query`): the type of its one
    // column - a scalar's value, an `IN`'s set - with `id` set to the handle
    // evaluation passes back. May be empty, and a subquery is then refused.
    std::function<StatusOr<SetType>(const parser::Expr& node, std::size_t& id)> subquery;
    // Where an aggregate may stand, a refusal names the clause it is in.
    std::string clause = "here";
};

// Types `expr` in `scope` with no target: the result is concrete, an untyped
// literal taking its natural type - an integer `int64`, a string `varchar`, a
// bare decimal the `decimal(p,s)` of its own digits, a NULL `varchar`
// (BU-Q11). No implicit conversion, as for a SET value (BJ-R3).
StatusOr<std::unique_ptr<TypedSetExpr>> TypeQueryExpression(const parser::Expr& expr,
                                                            const ExprScope& scope);

// Answers one query-layer subquery node for `row`: a scalar's value, an
// `EXISTS`, or an `IN` over `*operand` (NULL-aware, three-valued).
using SubqueryEvaluator = std::function<StatusOr<parser::AstValue>(
    const TypedSetExpr& node, const std::vector<parser::AstValue>& row,
    const parser::AstValue* operand)>;

// `EvaluateSetExpression` for a query-layer tree: `subqueries` answers its
// subquery nodes, and may be null when the tree has none.
StatusOr<parser::AstValue> EvaluateQueryExpression(const TypedSetExpr& expr,
                                                   const std::vector<parser::AstValue>& row,
                                                   const StatementContext& context,
                                                   const SubqueryEvaluator* subqueries);

// Whether the expression reads no column - a constant, which BJ-Q10 folds
// at compile so a foreign-key column keeps its hoisted parent.
bool IsConstantSetExpression(const TypedSetExpr& expr);

// The columns the expression reads, as a decode mask (bit `n` is schema
// column `n`), or `kAllColumnsMask` when one sits past bit 63 (BN-R2,
// `workorder-bn-opt-read-update-path.md`). A
// subquery reads none: it is answered once before the walk.
std::uint64_t SetExpressionColumns(const TypedSetExpr& expr);

// Whether `value` - a value of type `t` - lies in `t`'s range: the check an
// evaluated value meets at every step (BJ-R3), for a value that did not come
// through this typer (`INSERT ... SELECT`'s, whose decimal is matched to its
// column by scale only). A NULL and a non-numeric value are in range.
bool ValueInRange(const parser::AstValue& value, const SetType& t);

// Evaluates a typed expression against `row`, the decoded before-image of the
// row being updated (BJ-R2: every assignment reads the row as the walk read
// it, never an earlier assignment's result). The value is in the form
// `EncodeOneValue` takes for the expression's type: `kInt`, `kDecimal`,
// `kDecimalWide`, `kStr` or `kNull`.
//
// Arithmetic is checked (BJ-R3): a result outside its type's range is
// `OutOfRange`, never a wrap, and a division by zero is `InvalidArgument`;
// each names the failing operator's byte. A NULL operand yields NULL (BJ-R4).
// Whether a NULL fits a `NOT NULL` target is the row's verdict, not this
// function's. Pure: no page is read.
StatusOr<parser::AstValue> EvaluateSetExpression(const TypedSetExpr& expr,
                                                 const std::vector<parser::AstValue>& row,
                                                 const StatementContext& context);

}  // namespace kds::exec
