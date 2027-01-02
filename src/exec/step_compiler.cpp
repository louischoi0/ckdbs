#include "kds/exec/step_compiler.hpp"

#include "kds/exec/embedded_key.hpp"
#include "kds/base/function_ref.hpp"
#include "kds/exec/set_expr.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <iterator>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

// For `CoerceLiteralToColumn`: the codec owns literal coercion, so the
// value a predicate compares and the value a write keys on are identical by
// construction.
#include "kds/exec/cabin_expr.hpp"
#include "kds/exec/extension_catalog.hpp"
#include "kds/ext/registry.hpp"
#include "kds/exec/admin_plans.hpp"
#include "kds/exec/captured_plans.hpp"
#include "kds/exec/index_key.hpp"
#include "kds/exec/join_order.hpp"
#include "kds/exec/plan_ddl.hpp"
#include "kds/exec/plan_memo.hpp"
#include "kds/exec/plan_printer.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/step_vm.hpp"
#include "kds/exec/view_absorb.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/keystone.hpp"

namespace kds::exec {

namespace {

bool IEquals(std::string_view a, std::string_view b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) ==
                      std::tolower(static_cast<unsigned char>(y));
           });
}

// One relation of the chain being compiled, with everything resolution
// needs: what the statement calls it, and what columns it has.
struct BoundRelation {
    // How a plan, `ANALYZE` and a message name it: the alias if written,
    // else the table name - a view's inner relation behind its view's path
    // (`v.o`, DP-Q7).
    std::string binding;
    const catalog::TableAccess* access = nullptr;
    // An administrator's plan's pin on this relation's step, or null
    // (CX-S3a; `admin_plans.hpp` `ArmPin`). It travels with the relation
    // through a permutation, and restricts the ladder in section 4.
    const ArmPin* pin = nullptr;
    // The name its own text calls it, when that is not `binding` (a view's
    // inner relation's), and that text (`ColumnName::lens`, DP-Q23).
    std::string local{};
    std::uint32_t lens = 0;
    // Its place among the block's relations as written, which a permutation
    // leaves it: a step takes its `step_id` only once its order is compiled.
    std::uint16_t written = 0;

    const catalog::Schema& schema() const noexcept { return access->schema; }
    const std::string& Local() const noexcept { return local.empty() ? binding : local; }
};

// The scope a name resolves against. One per query block; sub-chains
// (V15) push another and resolve outward through `parent`.
struct Scope {
    std::vector<BoundRelation> relations;
    const Scope* parent = nullptr;
    // One name space with the parent (`SelectStmt::shares_parent_names`).
    bool shares_parent_names = false;

    // The views this block absorbed (DP-S2), whose columns its names may
    // read; null for a block that absorbed none.
    const std::vector<parser::AbsorbedView>* views = nullptr;
    // The statement's highest lens (`view_absorb.hpp`), on the root scope:
    // every block's absorption takes its next one from here.
    std::uint32_t* next_lens = nullptr;

    // The statement's constants (exec/functions.hpp), set on the root scope.
    // A SELECT is compiled once per execution, so taking them at compile is
    // taking them once per statement; a parked write hands its own back
    // (CompileWhere). Not part of the chain's identity: it lands in a
    // function conjunct's context, which no step, kind, residual or class
    // reads.
    StatementContext context;

    // The catalog the statement compiles against, set on the root scope: the
    // one thing a qualified call's resolution reads (`ResolveQualified`,
    // FP-S2) - whether its extension is created.
    catalog::Catalog* catalog = nullptr;

    // Set where a comparison's time arithmetic read the clock, on the root
    // scope; null where the caller keeps no chain (`FoldTimeExpression`).
    bool* clock_folded = nullptr;
};

catalog::Catalog* CatalogOf(const Scope& scope) {
    const Scope* s = &scope;
    while (s->parent != nullptr) s = s->parent;
    return s->catalog;
}

const StatementContext& ContextOf(const Scope& scope) {
    const Scope* s = &scope;
    while (s->parent != nullptr) s = s->parent;
    return s->context;
}

bool* ClockMarkOf(const Scope& scope) {
    const Scope* s = &scope;
    while (s->parent != nullptr) s = s->parent;
    return s->clock_folded;
}

std::uint32_t* LensCounterOf(const Scope& scope) {
    const Scope* s = &scope;
    while (s->parent != nullptr) s = s->parent;
    return s->next_lens;
}

// The view `name`'s text reaches by `binding` at one level (DP-Q23).
const parser::AbsorbedView* FindView(const Scope& s, std::uint32_t lens,
                                     std::string_view binding);


std::string Position(std::uint32_t byte_offset) {
    return " at byte " + std::to_string(byte_offset);
}

// Finds `name` among a relation's live columns, ignoring case
// (`catalog::Schema::FindColumn`). Sets `out` to the schema position,
// which is exactly what ColumnRef::col_pos is - BuildSchemaFromColumns()
// returns columns sorted by `pos`, so the vector index is the position -
// and answers whether it matched. Two or more matches is refused rather
// than resolved to the first: column names are unique ignoring case since
// CREATE TABLE, ADD COLUMN and RENAME COLUMN refuse a twin, but a relation
// created before that can still hold `id` beside `ID`, and taking the
// first would answer `SELECT ID` with `id`'s values.
StatusOr<bool> FindColumnPos(const catalog::Schema& schema, const parser::ColumnName& name,
                             std::uint16_t& out) {
    auto found = schema.FindColumn(name.name, name.byte_offset);
    if (!found.ok()) return found.status();
    if (found.value() == nullptr) return false;
    out = static_cast<std::uint16_t>(found.value()->pos);  // the vector index (BW-R6)
    return true;
}

// Resolves one written column name to a compiled reference.
//
// The two rules, from docs/spec/parser-v2.md's resolution section:
//
//   qualified     `a.x` names a relation or alias in this chain's FROM
//                 list or an enclosing one.
//   unqualified   `x` resolves iff **exactly one** visible relation has
//                 that column, searching innermost-first and stopping at
//                 the first level that matches.
//
// Stopping at the first matching level is the part worth stating: it
// means adding a column to an *outer* relation can never silently change
// an inner chain's meaning. Without it, a schema change to an unrelated
// table would quietly repoint a correlated subquery's predicate.
//
// Ambiguity is an error, never a choice. Two relations with the same
// column and no qualifier has no correct reading, and picking the first
// would make the answer depend on written order in a way the client
// never asked for.
StatusOr<ColumnRef> ResolveColumn(const Scope& scope, const parser::ColumnName& name);

// The column heading one fold item carries: `b`, `count(*)`,
// `sum(distinct x)`. Built from what was *written*, so a client sees back
// the shape it sent - which is the one place a name is allowed to survive
// compilation, for the reason `column_names` already existed.
std::string AggregateLabel(const parser::SelectItem& item) {
    const std::string written =
        item.column.qualified() ? item.column.qualifier + "." + item.column.name
                                : item.column.name;
    if (!item.is_aggregate) return written;

    std::string out(parser::AggFuncText(item.func));
    out += '(';
    if (item.distinct) out += "distinct ";
    out += item.star_arg ? "*" : written;
    out += ')';
    return out;
}

// The type a resolved reference points at. The scope holds every relation's
// schema already, so this is an index rather than a catalog read.
const catalog::SysColumnRow& ColumnAt(const Scope& scope, const ColumnRef& ref) {
    const Scope* s = &scope;
    for (std::uint16_t i = 0; i < ref.up; ++i) s = s->parent;
    return s->relations[ref.rel_slot].schema().columns[ref.col_pos];
}

// Whether two columns' values compare at all (types.md §3.1a). Called for a
// column-column conjunct and for an outer column against the value a
// subquery projects, because a pair this refuses would reach CompareValues
// as a kind mismatch and answer false per row - a statement that can only
// ever answer no rows is a statement to refuse with a reason, not to run.
//
// **No conversion is made.** Two columns compare only inside one family
// (`TypeFamilyOf`): every integer width and signedness, by value; a decimal
// of the same width and scale; char and varchar, as the text they hold; a
// date with a date, and so a timestamp, a uuid, a float64, an interval and a
// bytea; a vector with one of its dimensions, wherever either is kept.
Status CheckColumnsCompare(std::uint32_t lhs_type, std::uint32_t lhs_len, std::string_view lhs_name,
                           std::uint32_t rhs_type, std::uint32_t rhs_len, std::string_view rhs_name,
                           std::uint32_t byte_offset) {
    const TypeFamily family = TypeFamilyOf(lhs_type);
    // `[quiet-wrong]` Two dimensions are two types (R4): compared, they would
    // answer false on every row.
    const bool two_dimensions =
        family == TypeFamily::kVector &&
        catalog::VectorDimensionsOf(lhs_len) != catalog::VectorDimensionsOf(rhs_len);
    if (family != TypeFamilyOf(rhs_type) || family == TypeFamily::kOther || two_dimensions) {
        const auto name = [](std::uint32_t type_val, std::uint32_t len) {
            SetType t;
            t.kind = SetType::Kind::kConcrete;
            t.type_val = type_val;
            t.len = len;
            // A subquery's side carries a type mod, which is 0 for char.
            return type_val == catalog::kTypeValChar && len == 0 ? std::string("char")
                                                                 : SetTypeName(t);
        };
        return Status::InvalidArgument("cannot compare '" + std::string(lhs_name) + "' (" +
                                       name(lhs_type, lhs_len) + ") with '" +
                                       std::string(rhs_name) + "' (" + name(rhs_type, rhs_len) +
                                       "); this engine converts no type implicitly" +
                                       Position(byte_offset));
    }
    if (family != TypeFamily::kDec) return Status::OK();
    // Two DECIMALs of different scale compare unscaled integers that mean
    // different things, so `1.50` would equal `1.500`'s stored 1500 only by
    // accident of digits. Refused rather than rescaled, because rescaling
    // either drops digits or invents them - TY6 defers that decision whole.
    // Different *widths* are refused first: an 8-byte and a 16-byte decimal
    // can never share a (p, s) - the width is a function of p.
    if (lhs_type != rhs_type) {
        return Status::Unsupported(
            "cannot compare decimal columns of different width: '" + std::string(lhs_name) +
            "' and '" + std::string(rhs_name) +
            "' are on opposite sides of the 18-digit precision split; this engine does "
            "not rescale" + Position(byte_offset));
    }
    if (catalog::DecimalScaleOf(lhs_len) != catalog::DecimalScaleOf(rhs_len)) {
        return Status::Unsupported(
            "cannot compare decimal columns of different scale: '" + std::string(lhs_name) +
            "' has scale " + std::to_string(catalog::DecimalScaleOf(lhs_len)) + " and '" +
            std::string(rhs_name) + "' has scale " +
            std::to_string(catalog::DecimalScaleOf(rhs_len)) + "; this engine does not rescale" +
            Position(byte_offset));
    }
    return Status::OK();
}

// An outer column against the one value a subquery projects (`IN`, `NOT IN`,
// the scalar form): the same pair rule, with the inner side's type read off
// the compiled sub-chain, whose schemas the outer scope does not hold.
Status CheckSubqueryValue(const Scope& scope, const ColumnRef& lhs, const StepChain& inner,
                          std::uint32_t byte_offset) {
    const catalog::SysColumnRow& outer = ColumnAt(scope, lhs);
    return CheckColumnsCompare(outer.type_val, outer.len, catalog::NameView(outer.name),
                               inner.projection_types[0], inner.projection_type_mods[0],
                               inner.column_names[0], byte_offset);
}

// The whole right-hand side of one lowered conjunct, coerced or refused.
//
// Called from **both** lowering sites - the SELECT chain's and the write
// filter's - because a literal that means one thing in a WHERE and another
// in an UPDATE's WHERE is exactly the drift this is here to stop.
Status CoercePredicate(const Scope& scope, StepPredicate& pred, std::uint32_t byte_offset) {
    const catalog::SysColumnRow& lhs = ColumnAt(scope, pred.lhs);
    if (OrdersTheUnordered(lhs.type_val, pred.op)) {
        return HasNoOrder(lhs.type_val, "this comparison", Position(byte_offset));
    }

    if (pred.rhs.kind == OperandKind::kLiteral) {
        // The shared coercion (row_codec.hpp), so the value a predicate
        // compares and the value the write path keys a Cabin on are
        // produced by one routine (two routines once let a Cabin's write
        // hook and read path key one date differently).
        //
        // Errors come back unpositioned - the parsers have no idea where a
        // literal was written - so the position is added here, where the
        // offset is.
        Status s = CoerceLiteralToColumn(lhs, pred.rhs.literal);
        if (!s.ok()) {
            return s.WithContext("column '" + std::string(catalog::NameView(lhs.name)) +
                                 "' literal" + Position(pred.rhs.literal.byte_offset));
        }
        pred.key_bits = lhs.key_bits;
        return Status::OK();
    }

    const catalog::SysColumnRow& rhs = ColumnAt(scope, pred.rhs.column);
    return CheckColumnsCompare(lhs.type_val, lhs.len, catalog::NameView(lhs.name), rhs.type_val,
                               rhs.len, catalog::NameView(rhs.name), byte_offset);
}

// ---- Time arithmetic folded (types.md §2e) -----------------------------

// Whether `cond` compares a plain column with time arithmetic: lowered as the
// comparison with a literal it folds to, and not as a function conjunct.
bool ComparesWithTime(const parser::Condition& cond) {
    return cond.rhs_expr() != nullptr && !cond.lhs_fn.has_value();
}
bool IsFunctionConjunct(const parser::Condition& cond) {
    return cond.kind == parser::PredicateKind::kCompareFunction && !ComparesWithTime(cond);
}

// A comparison's column-free right side as the one value it has in this
// statement, of type `type_val`; what compares with it converts nothing.
//
// `[quiet-wrong]` The value of an expression that reads the clock is this
// statement's alone, and a literal in a chain does not say so: the root is
// marked, the chain's class becomes `kD1`, and nothing keeps it
// (`kept_chain.cpp`).
StatusOr<parser::AstValue> FoldTimeExpression(const Scope& scope, const parser::Expr& expr,
                                              std::uint32_t type_val) {
    ExprScope names;
    names.resolve = [](const parser::Expr&) { return std::optional<ResolvedColumn>{}; };
    auto typed = TypeQueryExpression(expr, names);
    if (!typed.ok()) return typed.status();
    if (typed.value()->type.type_val != type_val) {
        SetType compared;
        compared.kind = SetType::Kind::kConcrete;
        compared.type_val = type_val;
        return Status::InvalidArgument("cannot compare a value of type " + SetTypeName(compared) +
                                       " with an expression of type " +
                                       SetTypeName(typed.value()->type) +
                                       "; this engine converts no type implicitly" +
                                       Position(expr.byte_offset));
    }
    auto value = EvaluateSetExpression(*typed.value(), {}, ContextOf(scope));
    if (!value.ok()) return value;
    if (bool* const mark = ClockMarkOf(scope);
        mark != nullptr && !IsConstantSetExpression(*typed.value())) {
        *mark = true;
    }
    value.value().byte_offset = expr.byte_offset;
    value.value().computed = true;
    return value;
}

// ---- Function conjuncts (AP-S4) ----------------------------------------
//
// A `kCompareFunction` condition lowered to a FunctionPredicate - never to
// a StepPredicate, which is what keeps it from being a key (step_chain.hpp).
// Called from both lowering sites, for CoercePredicate's reason.

// A qualified call, `ext.fn(...)` (FP-S2): the linked module's entry, once the
// extension is created in this instance. Refusals, each at the name's byte:
// an extension no build links or a function it lacks is `InvalidArgument`; a
// module the registry kept out, or one linked and not created, is
// `Unsupported` (the architecture of FP-R6: present is not active); **an
// extension with a row whose module is absent, invalid or at another interface
// version is `Unsupported` "unavailable" (FP-S3, FP-R7)**, checked before any
// other and for a function the module may not even have. **Only a
// statement naming a qualified call reads `sys.extensions`** (FP-R1).
StatusOr<const FunctionEntry*> ResolveQualified(const Scope& scope,
                                                const parser::FunctionCall& call) {
    // The one resolution a Cabin's key shares (`exec::ResolveExtensionCall`).
    return ResolveExtensionCall(CatalogOf(scope), call.name, Position(call.byte_offset));
}

StatusOr<FunctionTerm> ResolveCall(const Scope& scope, const parser::FunctionCall& call) {
    const FunctionEntry* fn = nullptr;
    if (call.name.find('.') != std::string::npos) {
        auto resolved = ResolveQualified(scope, call);
        if (!resolved.ok()) return resolved.status();
        fn = resolved.value();
    } else {
        fn = FindFunction(call.name);
    }
    if (fn != nullptr && !fn->has_row_form()) {
        // An entry with a value form and no row form is the query layer's
        // (BU-S4, BU-Q9; FP-M1): declined here so the layer is asked. The
        // message is the reply only where no layer answers - an UPDATE's or
        // a DELETE's WHERE, or a SELECT the query grammar refuses too.
        return Status::NotImplemented("function '" + call.name +
                                      "' is not supported in this WHERE comparison" +
                                      Position(call.byte_offset));
    }
    if (fn == nullptr) {
        // AP-Q3: InvalidArgument, as an unknown column is. The parser cannot
        // tell a function this engine lacks from a misspelling.
        return Status::InvalidArgument("unknown function '" + call.name + "'" +
                                       Position(call.byte_offset));
    }
    const std::size_t given = call.args.size() + (call.constant != nullptr ? 1 : 0);
    if (given != fn->arity) {
        return Status::InvalidArgument(
            "function '" + std::string(fn->name) + "' takes " + std::to_string(fn->arity) +
            " argument(s), got " + std::to_string(given) + Position(call.byte_offset));
    }
    FunctionTerm term;
    term.fn = fn;
    term.byte_offset = call.byte_offset;
    for (const parser::ColumnName& arg : call.args) {
        auto ref = ResolveColumn(scope, arg);
        if (!ref.ok()) return ref.status();
        if (ColumnAt(scope, ref.value()).type_val != fn->arg_type_val) {
            return Status::InvalidArgument("function '" + std::string(fn->name) +
                                           "' does not take column '" + arg.name +
                                           "': it is not of the argument's type" +
                                           Position(arg.byte_offset));
        }
        // `[quiet-wrong]` One number of dimensions a call (R4): the entry names
        // the arguments' type and not their N.
        if (fn->arg_type_val == catalog::kTypeValVector && !term.args.empty()) {
            const std::uint32_t first =
                catalog::VectorDimensionsOf(ColumnAt(scope, term.args.front()).len);
            const std::uint32_t here =
                catalog::VectorDimensionsOf(ColumnAt(scope, ref.value()).len);
            if (first != here) {
                return Status::InvalidArgument(
                    "function '" + std::string(fn->name) + "' takes vectors of one number of "
                    "dimensions but is given vector(" + std::to_string(first) + ") and vector(" +
                    std::to_string(here) + ")" + Position(arg.byte_offset));
            }
        }
        term.args.push_back(ref.value());
    }
    // The constant, once a statement and in its column's form (R7): a count of
    // elements that is not the column's is refused at the constant's byte.
    if (call.constant != nullptr) {
        const catalog::SysColumnRow& column = ColumnAt(scope, term.args.front());
        parser::AstValue value = *call.constant;
        if (Status s = CoerceLiteralToColumn(column, value); !s.ok()) {
            return s.WithContext("function '" + std::string(fn->name) + "' literal" +
                                 Position(call.constant->byte_offset));
        }
        term.constant_at = call.constant_at;
        term.constant = std::make_shared<const parser::AstValue>(std::move(value));
    }
    return term;
}

// Whether two calls are one value on every row (PLAN-AF-001 §2.2).
bool SameCall(const FunctionTerm& a, const FunctionTerm& b) {
    return a.fn == b.fn && a.args == b.args &&
           (a.constant == nullptr) == (b.constant == nullptr) &&
           (a.constant == nullptr || (a.constant_at == b.constant_at &&
                                      a.constant->str_val == b.constant->str_val));
}

// The slot of `call` among `chain`'s computed values, which takes it where it
// holds none. Asked with `chain.steps` at their final count.
StatusOr<ColumnRef> ComputedSlotOf(const Scope& scope, const parser::FunctionCall& call,
                                   StepChain& chain) {
    auto term = ResolveCall(scope, call);
    if (!term.ok()) return term.status();
    std::size_t k = 0;
    while (k < chain.computed.size() && !SameCall(chain.computed[k].call, term.value())) ++k;
    if (k == chain.computed.size()) chain.computed.push_back({std::move(term.value())});
    return ColumnRef{0, static_cast<std::uint16_t>(chain.steps.size()),
                     static_cast<std::uint16_t>(k)};
}

// What an `ORDER BY` key reads: a column, or a distance (`call`).
struct OrderTarget {
    ColumnRef column;
    const parser::FunctionCall* call = nullptr;
};

// Resolves a key. **In a statement that computes a distance an unqualified name
// is an output's before it is a column's** `[quiet-wrong]`, the query layer's
// rule (`query_layer.cpp`'s `OutputColumn`): `SELECT id, l2_distance(v, '[0]') AS w ... ORDER BY w` is
// the distance though the relation have a column `w`. Two outputs of one name
// are ambiguous unless they read one column.
StatusOr<OrderTarget> ResolveOrderKey(const Scope& scope, const parser::SelectStmt& stmt,
                                      const parser::SelectItem& key) {
    const auto target_of = [&scope](const parser::SelectItem& item) -> StatusOr<OrderTarget> {
        if (item.call != nullptr) return OrderTarget{{}, &item.call->call};
        auto ref = ResolveColumn(scope, item.column);
        if (!ref.ok()) return ref.status();
        return OrderTarget{ref.value()};
    };
    if (!stmt.distances || key.call != nullptr || key.column.qualified()) return target_of(key);
    std::optional<OrderTarget> named;
    for (const parser::SelectItem& item : stmt.projection) {
        const std::string& name = item.alias.empty() ? item.column.name : item.alias;
        if (!catalog::ColumnNamesCollide(name, key.column.name)) continue;
        auto target = target_of(item);
        if (!target.ok()) return target.status();
        if (named.has_value() && (named->call != nullptr || target.value().call != nullptr ||
                                  named->column != target.value().column)) {
            return Status::InvalidArgument("ORDER BY '" + key.column.name + "' is ambiguous" +
                                           Position(key.column.byte_offset));
        }
        named = target.value();
    }
    if (named.has_value()) return *named;
    return target_of(key);
}

StatusOr<FunctionPredicate> LowerFunctionConjunct(const Scope& scope,
                                                  const parser::Condition& cond) {
    FunctionPredicate out;
    out.op = cond.op;
    out.context = ContextOf(scope);

    // The left side fixes the type both sides compare as. The parser makes a
    // condition a function comparison only when a call stands on a side, so
    // a plain column on the left has a call on the right.
    if (cond.lhs_fn.has_value()) {
        auto term = ResolveCall(scope, *cond.lhs_fn);
        if (!term.ok()) return term.status();
        out.type_val = term.value().fn->result_type_val;
        out.lhs.call = std::move(term.value());
    } else {
        if (!cond.rhs_fn.has_value()) {
            return Status::Corruption("a function comparison with no call on either side");
        }
        auto ref = ResolveColumn(scope, cond.col);
        if (!ref.ok()) return ref.status();
        out.type_val = ColumnAt(scope, ref.value()).type_val;
        out.lhs.plain.kind = OperandKind::kColumn;
        out.lhs.plain.column = ref.value();
    }
    if (parser::IsNullTest(cond.op)) {
        return out;
    }

    const auto mismatch = [](std::uint32_t offset) {
        return Status::InvalidArgument(
            "the two sides of this comparison are of different types" + Position(offset));
    };
    if (cond.rhs_expr() != nullptr) {
        auto value = FoldTimeExpression(scope, *cond.rhs_expr(), out.type_val);
        if (!value.ok()) return value.status();
        out.rhs.plain.kind = OperandKind::kLiteral;
        out.rhs.plain.literal = std::move(value.value());
        return out;
    }
    if (cond.rhs_fn.has_value()) {
        auto term = ResolveCall(scope, *cond.rhs_fn);
        if (!term.ok()) return term.status();
        if (term.value().fn->result_type_val != out.type_val) {
            return mismatch(cond.rhs_fn->byte_offset);
        }
        out.rhs.call = std::move(term.value());
        return out;
    }
    if (cond.rhs_kind == parser::RhsKind::kColumn) {
        auto ref = ResolveColumn(scope, cond.rhs_col);
        if (!ref.ok()) return ref.status();
        if (ColumnAt(scope, ref.value()).type_val != out.type_val) {
            return mismatch(cond.rhs_col.byte_offset);
        }
        out.rhs.plain.kind = OperandKind::kColumn;
        out.rhs.plain.column = ref.value();
        return out;
    }

    // A literal, so the call is on the left: coerced against the call's
    // result type as a column of that type would coerce it. **Only
    // `type_val` is set** - enough for DATE, TIMESTAMP and float64, the result
    // types that exist; a result type that reads `len` (char, decimal)
    // needs its width or scale here before an entry may return one.
    out.rhs.plain.kind = OperandKind::kLiteral;
    out.rhs.plain.literal = cond.val;
    catalog::SysColumnRow result_type{};
    result_type.type_val = out.type_val;
    if (Status s = CoerceLiteralToColumn(result_type, out.rhs.plain.literal); !s.ok()) {
        return s.WithContext("a function comparison's literal" +
                             Position(out.rhs.plain.literal.byte_offset));
    }
    return out;
}

// A plain comparison or a `BETWEEN`, lowered into `out`: one
// `StepPredicate`, or two for a `BETWEEN`. Shared by both WHERE lowerings
// and by a boolean conjunct's leaves, so a comparison means one thing
// wherever it is written.
//
// `BETWEEN` lowers to its two ordinary conjuncts and nothing else. The
// range that may later be put on the step is a hint *on top of* these
// (step_chain.hpp) - so a chain that ignored every range would still return
// the same rows, which is the property that makes the kind safe to add.
Status LowerComparison(const Scope& scope, const parser::Condition& cond,
                       std::vector<StepPredicate>& out) {
    // A FALSE WHERE where it is not handled: refused by name, and
    // `NotImplemented`, so a statement the query layer answers still is.
    // `CompileBound` and `CompileWhere` take theirs out before they lower.
    if (cond.kind == parser::PredicateKind::kFalse) {
        return Status::NotImplemented("a WHERE a constant null test makes false is not "
                                      "supported here" +
                                      Position(cond.col.byte_offset));
    }
    auto lhs = ResolveColumn(scope, cond.col);
    if (!lhs.ok()) return lhs.status();

    if (cond.kind == parser::PredicateKind::kBetween) {
        for (const auto& [op, bound] :
             {std::pair{parser::CompareOp::kGte, &cond.val},
              std::pair{parser::CompareOp::kLte, &cond.val_high}}) {
            StepPredicate pred;
            pred.lhs = lhs.value();
            pred.op = op;
            pred.rhs.kind = OperandKind::kLiteral;
            pred.rhs.literal = *bound;
            pred.byte_offset = cond.col.lens != 0 ? cond.col.byte_offset : bound->byte_offset;
            if (Status s = CoercePredicate(scope, pred, cond.col.byte_offset); !s.ok()) return s;
            pred.rhs.literal.byte_offset = pred.byte_offset;
            out.push_back(std::move(pred));
        }
        return Status::OK();
    }

    if (cond.op == parser::CompareOp::kLike) {
        const std::uint32_t type_val = ColumnAt(scope, lhs.value()).type_val;
        if (type_val != catalog::kTypeValVarchar && type_val != catalog::kTypeValChar) {
            return Status::InvalidArgument("LIKE takes a char or varchar column; '" +
                                           cond.col.name + "' is not one" +
                                           Position(cond.col.byte_offset));
        }
    }

    StepPredicate pred;
    pred.lhs = lhs.value();
    pred.op = cond.op;
    if (ComparesWithTime(cond)) {
        auto value = FoldTimeExpression(scope, *cond.rhs_expr(),
                                        ColumnAt(scope, lhs.value()).type_val);
        if (!value.ok()) return value.status();
        pred.rhs.kind = OperandKind::kLiteral;
        pred.rhs.literal = std::move(value.value());
    } else if (cond.rhs_kind == parser::RhsKind::kColumn) {
        // Resolved against the same scope, so an outward reference here is
        // exactly what makes an enclosing sub-chain correlated.
        auto rhs = ResolveColumn(scope, cond.rhs_col);
        if (!rhs.ok()) return rhs.status();
        pred.rhs.kind = OperandKind::kColumn;
        pred.rhs.column = rhs.value();
    } else {
        pred.rhs.kind = OperandKind::kLiteral;
        pred.rhs.literal = cond.val;
    }
    pred.never = cond.op == parser::CompareOp::kIsNull && ColumnAt(scope, pred.lhs).notnull;
    const bool names_a_value = pred.rhs.kind == OperandKind::kLiteral && !parser::IsNullTest(cond.op);
    pred.byte_offset = names_a_value && cond.col.lens == 0 ? pred.rhs.literal.byte_offset
                                                           : cond.col.byte_offset;
    // A LIKE pattern is not a value of the column - `char(2) LIKE 'a%b'` is a
    // fair question - so it is not coerced to it; the parser took a string.
    if (cond.op != parser::CompareOp::kLike) {
        if (Status s = CoercePredicate(scope, pred, cond.col.byte_offset); !s.ok()) return s;
    }
    // A view's literal stands at a byte of the view's text, which may be a
    // template name's in this one (`SameLiteral`).
    if (cond.col.lens != 0) pred.rhs.literal.byte_offset = pred.byte_offset;
    out.push_back(std::move(pred));
    return Status::OK();
}

// ---- Boolean conjuncts (BU-S1) -----------------------------------------
//
// A `kBoolTree` condition lowered to a BoolPredicate - never to the flat
// residual, which is what keeps every comparison under an `OR` or a `NOT`
// from being a key (step_chain.hpp, BU-R5). Each leaf goes through the
// lowering its flat counterpart takes; a subquery leaf (BU-S3) goes through
// `lower`, and its sub-chain is appended to `subs`, which the leaf indexes.
using SubqueryLowering = FunctionRef<StatusOr<SubChain>(const parser::Condition&)>;

StatusOr<BoolPredicate> LowerBoolTree(const Scope& scope, const parser::BoolExpr& node,
                                      SubqueryLowering lower, std::vector<SubChain>& subs) {
    BoolPredicate out;
    switch (node.op) {
        case parser::BoolExpr::Op::kAnd: out.op = BoolPredicate::Op::kAnd; break;
        case parser::BoolExpr::Op::kOr: out.op = BoolPredicate::Op::kOr; break;
        case parser::BoolExpr::Op::kNot: out.op = BoolPredicate::Op::kNot; break;
        case parser::BoolExpr::Op::kLeaf: {
            const parser::Condition& cond = node.leaf;
            if (cond.kind == parser::PredicateKind::kBoolTree) {
                // The parser flattens no tree into a leaf.
                return Status::Corruption("a boolean conjunct leaf that is a boolean conjunct");
            }
            if (cond.has_subquery()) {
                auto sub = lower(cond);
                if (!sub.ok()) return sub.status();
                sub.value().in_tree = true;
                out.op = BoolPredicate::Op::kSubChain;
                out.sub_chain = static_cast<std::uint32_t>(subs.size());
                out.reads_sub_chain = true;
                subs.push_back(std::move(sub.value()));
                return out;
            }
            if (IsFunctionConjunct(cond)) {
                auto fn = LowerFunctionConjunct(scope, cond);
                if (!fn.ok()) return fn.status();
                out.op = BoolPredicate::Op::kFunction;
                out.fn = std::move(fn.value());
                return out;
            }
            std::vector<StepPredicate> preds;
            if (Status s = LowerComparison(scope, cond, preds); !s.ok()) return s;
            if (preds.size() == 1) {
                out.op = BoolPredicate::Op::kCompare;
                out.compare = std::move(preds.front());
                return out;
            }
            out.op = BoolPredicate::Op::kAnd;  // a BETWEEN's two halves
            for (StepPredicate& pred : preds) {
                BoolPredicate leaf;
                leaf.op = BoolPredicate::Op::kCompare;
                leaf.compare = std::move(pred);
                out.children.push_back(std::move(leaf));
            }
            return out;
        }
    }
    for (const parser::BoolExpr& child : node.children) {
        auto lowered = LowerBoolTree(scope, child, lower, subs);
        if (!lowered.ok()) return lowered.status();
        out.reads_sub_chain = out.reads_sub_chain || lowered.value().reads_sub_chain;
        out.children.push_back(std::move(lowered.value()));
    }
    return out;
}

// A lowered boolean conjunct with the sub-chains its leaves name, not yet
// placed.
struct BoolConjunct {
    BoolPredicate pred;
    std::vector<SubChain> subs;
};

StatusOr<BoolConjunct> LowerBoolConjunct(const Scope& scope, const parser::BoolExpr& tree,
                                         SubqueryLowering lower) {
    BoolConjunct out;
    auto pred = LowerBoolTree(scope, tree, lower, out.subs);
    if (!pred.ok()) return pred.status();
    out.pred = std::move(pred.value());
    return out;
}

// A conjunct list lowered and not yet placed on a step.
struct LoweredConjuncts {
    std::vector<StepPredicate> predicates;
    std::vector<SubChain> sub_chains;
    std::vector<FunctionPredicate> fn_predicates;  // AP-S4
    std::vector<BoolConjunct> bool_conjuncts;      // BU-S1, each with its sub-chains
};

Status LowerConjuncts(const Scope& scope, const std::vector<parser::Condition>& conds,
                      SubqueryLowering lower, LoweredConjuncts& out) {
    for (const parser::Condition& cond : conds) {
        if (cond.has_subquery()) {
            auto sub = lower(cond);
            if (!sub.ok()) return sub.status();
            out.sub_chains.push_back(std::move(sub.value()));
        } else if (IsFunctionConjunct(cond)) {
            auto fn = LowerFunctionConjunct(scope, cond);
            if (!fn.ok()) return fn.status();
            out.fn_predicates.push_back(std::move(fn.value()));
        } else if (cond.kind == parser::PredicateKind::kBoolTree) {
            auto conjunct = LowerBoolConjunct(scope, *cond.tree, lower);
            if (!conjunct.ok()) return conjunct.status();
            out.bool_conjuncts.push_back(std::move(conjunct.value()));
        } else if (Status s = LowerComparison(scope, cond, out.predicates); !s.ok()) {
            return s;
        }
    }
    return Status::OK();
}

// Conditions nothing evaluates, lowered for their refusals and **discarded**
// `[quiet-wrong]` (PLAN-AB-001-R2): a residual holding one could match a
// predicate Cabin the statement does not imply.
Status CheckUnevaluated(const Scope& scope, const std::vector<parser::Condition>& conds,
                        SubqueryLowering lower) {
    LoweredConjuncts discarded;
    return LowerConjuncts(scope, conds, lower, discarded);
}

// What a FALSE WHERE holds beside its `kFalse`: the conjuncts a view's splice
// put there.
std::vector<parser::Condition> BesideFalse(const std::vector<parser::Condition>& where) {
    std::vector<parser::Condition> out;
    std::copy_if(where.begin(), where.end(), std::back_inserter(out),
                 [](const parser::Condition& cond) {
                     return cond.kind != parser::PredicateKind::kFalse;
                 });
    return out;
}

void RebaseSubChains(BoolPredicate& pred, std::uint32_t base) {
    if (!pred.reads_sub_chain) return;
    if (pred.op == BoolPredicate::Op::kSubChain) pred.sub_chain += base;
    for (BoolPredicate& child : pred.children) RebaseSubChains(child, base);
}

// Onto `step`: its sub-chains join the step's, and each leaf is rebased onto
// where they landed.
void AttachBoolConjunct(Step& step, BoolConjunct conjunct) {
    RebaseSubChains(conjunct.pred, static_cast<std::uint32_t>(step.sub_chains.size()));
    for (SubChain& sub : conjunct.subs) step.sub_chains.push_back(std::move(sub));
    step.bool_residual.push_back(std::move(conjunct.pred));
}

// The statement's class: the most volatile purity any function conjunct
// calls, through every sub-chain, hoisted or placed (AR1 §3).
DeterminismClass DeterminismOf(const StepChain& chain) {
    DeterminismClass out = DeterminismClass::kD0;
    ForEachStep(chain, [&](const Step& step) {
        const auto note = [&out](const FunctionPredicate& pred) {
            for (const FunctionSide* side : {&pred.lhs, &pred.rhs}) {
                if (side->call.has_value()) out = std::max(out, ClassOf(side->call->fn->purity));
            }
        };
        for (const FunctionPredicate& pred : step.fn_residual) note(pred);
        for (const BoolPredicate& pred : step.bool_residual) ForEachFunction(pred, note);
        return true;
    });
    return out;
}

// AG3's arithmetic constraints, stated as product facts rather than
// discovered at execute time (spec §3.3).
//
// The accumulator is int64 with checked addition, so the two refusals are
// different in kind and get different codes. A `SUM` over text is a
// statement that does not typecheck - InvalidArgument, the client wrote the
// wrong column. A `SUM` over `uint64` typechecks and is *declined*: half its
// range does not fit the accumulator, and a sum of Keystone ids is a
// statement nobody meant. `MIN`/`MAX` over `uint64` are exact and stay
// allowed, because comparison goes through the digit-text path rather than
// through a signed reading.
Status CheckAggregateArgType(const parser::SelectItem& item, std::uint32_t type_val,
                             const std::string& label) {
    if (type_val == catalog::kTypeValFloat &&
        (item.func == parser::AggFunc::kSum || item.func == parser::AggFunc::kAvg)) {
        return Float64FoldNotBuilt(label, Position(item.byte_offset));
    }
    // ---- AVG (aggregate.md §3.4, decided 2026-08-07) ---------------
    //
    // One principle answers all three of §10's questions: **AVG never
    // invents digits and never drops declared ones** - it answers at
    // exactly the scale the schema declared, rounding half-even. A decimal
    // column declared its scale, `DECIMAL(p, 0)` included, so it averages;
    // an integer column declared none, so any fractional answer would
    // manufacture a scale and a whole-number one would silently discard
    // the remainder - refused, with the client's two honest options named.
    if (item.func == parser::AggFunc::kAvg) {
        if (type_val == catalog::kTypeValDate || type_val == catalog::kTypeValTimestamp) {
            return Status::InvalidArgument(
                "AVG over a date or timestamp column is not a value (" + label + ")" +
                Position(item.byte_offset) +
                "; it is SUM over one wearing a divide, and a sum of dates is a statement "
                "nobody meant");
        }
        if (type_val != catalog::kTypeValDecimal && type_val != catalog::kTypeValDecimalWide) {
            return Status::InvalidArgument(
                "AVG requires a decimal column (" + label + ")" + Position(item.byte_offset) +
                "; the answer is given at the column's declared scale, and this column "
                "declares none - declare DECIMAL(p, s), or compute SUM and COUNT and choose "
                "your own rounding");
        }
        return Status::OK();
    }

    if (item.func == parser::AggFunc::kMin || item.func == parser::AggFunc::kMax) {
        return catalog::IsUnorderedType(type_val)
                   ? HasNoOrder(type_val, label, Position(item.byte_offset))
                   : Status::OK();
    }
    if (item.func != parser::AggFunc::kSum) {
        return item.distinct && type_val == catalog::kTypeValVector
                   ? VectorIsNoKey(label, Position(item.byte_offset))
                   : Status::OK();
    }

    if (type_val == catalog::kTypeValUint64) {
        return Status::Unsupported(
            "SUM over a uint64 column is not supported (" + label + ")" +
            Position(item.byte_offset) +
            "; half its range does not fit the int64 accumulator, and a wrapped sum is wrong "
            "in a way no reader can detect");
    }
    // TY05 / types.md §3.2. A `DECIMAL` sums: its unscaled int64 goes
    // through the same checked adder, and the answer's scale is the
    // column's, so nothing about the accumulator changes. A `DATE` or
    // `TIMESTAMP` does not - both are integers underneath, so summing one
    // would *work* and produce a number that is not a date, a time, or an
    // interval. A sum of dates is a statement nobody meant, and this is
    // the one chance to say so.
    if (type_val == catalog::kTypeValDate || type_val == catalog::kTypeValTimestamp) {
        return Status::InvalidArgument("SUM over a date or timestamp column is not a value (" +
                                        label + ")" + Position(item.byte_offset) +
                                        "; MIN and MAX over one are exact and are what this "
                                        "engine offers");
    }
    // The wide decimal sums too, through an int128 accumulator of its own
    // (aggregate.cpp) - same checked-addition discipline, wider register.
    if (type_val != catalog::kTypeValDecimal && type_val != catalog::kTypeValDecimalWide &&
        !catalog::IsIntegerTypeVal(type_val)) {
        return Status::InvalidArgument("SUM requires a signed integer or decimal column (" +
                                        label + ")" + Position(item.byte_offset));
    }
    return Status::OK();
}

// Resolves the fold: the GROUP BY keys, then the output items (spec §4).
//
// Every check here is positioned, and every one of them is a *compile*
// check on purpose - the compile stays pure, so the same statement over the
// same catalog produces the same spec, which is what keeps the chain
// `f(shape, catalog)` and lets `pattern_id` go on naming it.
StatusOr<AggregateSpec> CompileAggregate(const Scope& scope, const parser::SelectStmt& stmt) {
    AggregateSpec spec;

    for (const parser::ColumnName& key : stmt.group_by) {
        auto ref = ResolveColumn(scope, key);
        if (!ref.ok()) return ref.status();
        if (ColumnAt(scope, ref.value()).type_val == catalog::kTypeValVector) {
            return VectorIsNoKey("GROUP BY", Position(key.byte_offset));
        }

        // A duplicate key is always a slip, and it would double the key
        // encoding for nothing - the same group, named twice.
        for (const ColumnRef& seen : spec.group_keys) {
            if (seen != ref.value()) continue;
            return Status::InvalidArgument("column '" + key.name +
                                            "' appears twice in GROUP BY" +
                                            Position(key.byte_offset));
        }
        spec.group_keys.push_back(ref.value());
    }

    for (const parser::SelectItem& item : stmt.agg_items) {
        AggregateItem out;
        out.is_aggregate = item.is_aggregate;
        out.func = item.func;
        out.star_arg = item.star_arg;
        out.distinct = item.distinct;

        if (item.is_aggregate && item.star_arg) {
            // `COUNT(*)` reads no column, so there is nothing to resolve
            // and no type to carry.
            spec.items.push_back(out);
            continue;
        }

        auto ref = ResolveColumn(scope, item.column);
        if (!ref.ok()) return ref.status();
        out.ref = ref.value();
        const catalog::SysColumnRow& arg = ColumnAt(scope, out.ref);
        out.type_val = arg.type_val;
        if (arg.type_val == catalog::kTypeValDecimal ||
            arg.type_val == catalog::kTypeValDecimalWide) {
            out.decimal_len = arg.len;
        }

        if (item.is_aggregate) {
            if (Status s = CheckAggregateArgType(item, out.type_val, AggregateLabel(item));
                !s.ok()) {
                return s;
            }
        } else {
            // AG5: a bare column in an aggregated select list must be a
            // grouping key. There is no "any row" mode and there will not
            // be one - an answer that depends on scan order is an answer
            // this engine refuses to give.
            //
            // Compared as *resolved* references, so `SELECT a.b ... GROUP
            // BY b` is accepted when both name the same column, and
            // `SELECT b ... GROUP BY c` is refused however they are
            // spelled.
            bool grouped = false;
            for (const ColumnRef& key : spec.group_keys) {
                if (key == out.ref) { grouped = true; break; }
            }
            if (!grouped) {
                return Status::InvalidArgument(
                    "column '" + item.column.name +
                    "' is selected beside an aggregate but is not in GROUP BY" +
                    Position(item.byte_offset) +
                    "; add it to GROUP BY, or aggregate it");
            }
        }
        spec.items.push_back(out);
    }
    return spec;
}

const parser::AbsorbedView* FindView(const Scope& s, std::uint32_t lens,
                                     std::string_view binding) {
    if (s.views == nullptr) return nullptr;
    for (const parser::AbsorbedView& view : *s.views) {
        if (view.lens == lens && IEquals(view.binding, binding)) return &view;
    }
    return nullptr;
}

// `name` at one level of the scope, or nullopt when the level has no match.
// **A name reaches only relations and views of its own text** (DP-Q23): a
// view's column is read through the view - its target resolved at this same
// level, under the body's text - and nothing else of the body is visible.
StatusOr<std::optional<ColumnRef>> ResolveAtLevel(const Scope& s, std::uint16_t up,
                                                  const parser::ColumnName& name) {
    const auto through = [&](const parser::AbsorbedView& view,
                             const parser::ColumnName& target)
        -> StatusOr<std::optional<ColumnRef>> {
        auto ref = ResolveAtLevel(s, up, target);
        if (!ref.ok()) return ref.status();
        if (!ref.value().has_value()) {
            return Status::Corruption("view '" + view.binding + "' column '" + name.name +
                                      "' names nothing in its body" + Position(name.byte_offset));
        }
        return ref;
    };
    if (name.qualified()) {
        if (const parser::AbsorbedView* view = FindView(s, name.lens, name.qualifier)) {
            const parser::ColumnName* target = view->Column(name.name);
            if (target == nullptr) {
                return Status::InvalidArgument("view '" + name.qualifier + "' has no column '" +
                                               name.name + "'" + Position(name.byte_offset));
            }
            return through(*view, *target);
        }
        for (std::size_t i = 0; i < s.relations.size(); ++i) {
            const BoundRelation& rel = s.relations[i];
            if (rel.lens != name.lens || !IEquals(rel.Local(), name.qualifier)) continue;
            std::uint16_t col_pos = 0;
            auto matched = FindColumnPos(rel.access->schema, name, col_pos);
            if (!matched.ok()) return matched.status();
            if (!matched.value()) {
                return Status::InvalidArgument("relation '" + name.qualifier +
                                                "' has no column '" + name.name + "'" +
                                                Position(name.byte_offset));
            }
            return std::optional<ColumnRef>(ColumnRef{up, static_cast<std::uint16_t>(i), col_pos});
        }
        return std::optional<ColumnRef>();  // not at this level
    }

    // Unqualified: count matches at this level only, a view's column among
    // them.
    const auto ambiguous = [&](const char* why) {
        return Status::InvalidArgument("column '" + name.name + "' is ambiguous" +
                                       Position(name.byte_offset) + ": " + why +
                                       "; qualify it (`a." + name.name + "`)");
    };
    std::optional<ColumnRef> found;
    for (std::size_t i = 0; i < s.relations.size(); ++i) {
        if (s.relations[i].lens != name.lens) continue;
        std::uint16_t col_pos = 0;
        auto matched = FindColumnPos(s.relations[i].access->schema, name, col_pos);
        if (!matched.ok()) return matched.status();
        if (!matched.value()) continue;
        if (found.has_value()) return ambiguous("more than one relation in scope has it");
        found = ColumnRef{up, static_cast<std::uint16_t>(i), col_pos};
    }
    if (s.views != nullptr) {
        for (const parser::AbsorbedView& view : *s.views) {
            if (view.lens != name.lens) continue;
            const parser::ColumnName* target = view.Column(name.name);
            if (target == nullptr) continue;
            if (found.has_value()) return ambiguous("more than one relation in scope has it");
            auto ref = through(view, *target);
            if (!ref.ok()) return ref.status();
            found = ref.value();
        }
    }
    if (found.has_value() && s.shares_parent_names && s.parent != nullptr) {
        auto outer = ResolveAtLevel(*s.parent, static_cast<std::uint16_t>(up + 1), name);
        if (!outer.ok()) return outer.status();
        if (outer.value().has_value()) {
            return ambiguous("the statement's relation and its FROM relation both have it");
        }
    }
    return found;
}

StatusOr<ColumnRef> ResolveColumn(const Scope& scope, const parser::ColumnName& name) {
    std::uint16_t up = 0;
    for (const Scope* s = &scope; s != nullptr; s = s->parent, ++up) {
        // The innermost level that has the name decides it: adding a column
        // to an *outer* relation can never silently change an inner chain's
        // meaning.
        auto found = ResolveAtLevel(*s, up, name);
        if (!found.ok()) return found.status();
        if (found.value().has_value()) return *found.value();
    }

    if (name.qualified()) {
        return Status::InvalidArgument("'" + name.qualifier + "." + name.name +
                                        "' names no relation in scope" +
                                        Position(name.byte_offset));
    }
    return Status::InvalidArgument("no relation in scope has a column '" + name.name + "'" +
                                    Position(name.byte_offset));
}

// The step a reference is available at: for `up == 0`, its own rel_slot.
// A reference into an enclosing chain is available immediately, since the
// outer row is already bound before this chain runs.
std::uint16_t AvailableAt(const ColumnRef& ref) { return ref.up == 0 ? ref.rel_slot : 0; }

// The latest step a predicate depends on - the earliest point at which it
// can be evaluated, and therefore where it is attached. Deterministic
// from the predicate alone, which is why this is placement and not
// optimization.
std::uint16_t PredicateReadyAt(const StepPredicate& pred) {
    std::uint16_t at = AvailableAt(pred.lhs);
    if (pred.rhs.kind == OperandKind::kColumn) {
        at = std::max(at, AvailableAt(pred.rhs.column));
    }
    return at;
}

bool IsTupleKey(const ColumnRef& ref) {
    // Invariant 11: a relation's first column is its tuple key, carried by the
    // Keystone word. It is the only column a descent can
    // address, so it is the only one that can make a step a lookup.
    return ref.col_pos == 0;
}

// Whether `ref` names a column of the step at `slot` in this chain.
bool IsOwnColumn(const ColumnRef& ref, std::uint16_t slot) {
    return ref.up == 0 && ref.rel_slot == slot;
}

// The descriptor guard every deferred-value form shares (equality
// propagation states the argument): the value crossing was produced under
// one column's descriptor, and only an identical (type_val, len) makes it
// byte-valid under the other's. A decimal's precision is no part of that: its
// cell and its key are the unscaled integer at the type's width, so two of one
// type and scale share every encoding (alter.md AL12). Nor is a vector's place:
// its value is its bytes wherever a row keeps them.
bool SameDescriptor(const catalog::SysColumnRow& a, const catalog::SysColumnRow& b) {
    if (a.type_val != b.type_val) return false;
    if (a.type_val == catalog::kTypeValDecimal || a.type_val == catalog::kTypeValDecimalWide) {
        return catalog::DecimalScaleOf(a.len) == catalog::DecimalScaleOf(b.len);
    }
    if (a.type_val == catalog::kTypeValVector) {
        return catalog::TypeModOf(a.type_val, a.len) == catalog::TypeModOf(b.type_val, b.len);
    }
    return a.len == b.len;
}

bool IsLowBound(parser::CompareOp op) {
    return op == parser::CompareOp::kGt || op == parser::CompareOp::kGte;
}
bool IsHighBound(parser::CompareOp op) {
    return op == parser::CompareOp::kLt || op == parser::CompareOp::kLte;
}
bool IsStrict(parser::CompareOp op) {
    return op == parser::CompareOp::kLt || op == parser::CompareOp::kGt;
}

// An equality or a bound against a literal: what `Excludes` reads.
bool HoldsToLiteral(const StepPredicate& pred) {
    return pred.rhs.kind == OperandKind::kLiteral &&
           (pred.op == parser::CompareOp::kEq || IsLowBound(pred.op) || IsHighBound(pred.op));
}

// `a <op> b` between two literals coerced to one column, which carry all that
// `CompareValues` reads (a type matters to it only where the kinds differ, and
// it answers no then).
bool Literals(const StepPredicate& a, const StepPredicate& b, parser::CompareOp op) {
    return CompareValues(/*type_val=*/0, a.rhs.literal, b.rhs.literal, op);
}

// ---- Equality propagation (docs/spec/parser-v2.md §5) -------------------------
//
// From `A = B` - two columns of this chain - and `B = <literal>`, append
// the implied `A = <literal>`, so the step owning A can be keyed instead
// of walked - the join whose restriction sits on the other relation,
// bench/results-scenario3-library.md §9's 10,086-page shape. The contract -
// what may be derived, why results cannot change, and what stays out of
// scope - is the §5 amendment; two facts a reader of this function needs
// that the spec cannot supply:
//
//  - The literal is copied bytes-for-bytes, so it crosses only an
//    identical (type_val, len) descriptor: it was coerced against the
//    column it was written on (CoercePredicate), and re-coercing a coerced
//    decimal would rescale it twice.
//  - At most one conjunct is derived per column, and only for a column
//    with no written equality-to-literal of its own. A second literal on
//    one column is plan-inert (a keyed candidate already exists there) and
//    result-inert (the written conjuncts fully express the predicate,
//    contradiction included) - and without the bound, a class of M columns
//    carrying L written literals appends L*(M-1) conjuncts.
//
// Derived conjuncts carry `StepPredicate::derived`, so ANALYZE can mark
// them and name only what the client wrote.
void PropagateEqualities(const Scope& scope, std::vector<StepPredicate>& predicates) {
    // Equivalence classes over this chain's columns (`up == 0` on both
    // sides) connected by written column-column equalities, in first-seen
    // order throughout - same statement, same classes, same appended
    // conjuncts (V14's purity). A merged class is folded into the
    // earlier-seen one and the later left empty rather than erased, because
    // both indices are live within one iteration.
    std::vector<std::vector<ColumnRef>> classes;
    const auto find_class = [&classes](const ColumnRef& ref) -> std::size_t {
        for (std::size_t c = 0; c < classes.size(); ++c) {
            for (const ColumnRef& member : classes[c]) {
                if (member == ref) return c;
            }
        }
        return classes.size();
    };

    const std::size_t written = predicates.size();
    for (std::size_t i = 0; i < written; ++i) {
        const StepPredicate& pred = predicates[i];
        if (pred.op != parser::CompareOp::kEq) continue;
        if (pred.rhs.kind != OperandKind::kColumn) continue;
        if (pred.lhs.up != 0 || pred.rhs.column.up != 0) continue;
        std::size_t a = find_class(pred.lhs);
        if (a == classes.size()) classes.push_back({pred.lhs});
        std::size_t b = find_class(pred.rhs.column);
        if (b == classes.size()) classes.push_back({pred.rhs.column});
        if (a == b) continue;
        if (a > b) std::swap(a, b);
        classes[a].insert(classes[a].end(), classes[b].begin(), classes[b].end());
        classes[b].clear();
    }

    // One derivation rule for the three kinds a literal conjunct can be:
    // an equality (§5), a lower bound and an upper bound (CB-S1,
    // workorder-cb-join-planner.md §3.1). For each member of a class and
    // each kind it carries no conjunct of yet - written, or derived by an
    // earlier kind - the first written conjunct of that kind on another
    // member crosses, under an identical descriptor. Equality runs first,
    // so a member that gains one takes no bound: the equality is the
    // stronger conjunct.
    using Kind = bool (*)(parser::CompareOp);
    const Kind is_equality = [](parser::CompareOp op) { return op == parser::CompareOp::kEq; };
    const auto literal_on = [&predicates](const ColumnRef& ref, Kind kind, std::size_t end) {
        return std::any_of(predicates.begin(), predicates.begin() + static_cast<std::ptrdiff_t>(end),
                           [&](const StepPredicate& p) {
                               return p.rhs.kind == OperandKind::kLiteral && p.lhs == ref &&
                                      kind(p.op);
                           });
    };
    for (const Kind kind : {is_equality, Kind{IsLowBound}, Kind{IsHighBound}}) {
        for (const std::vector<ColumnRef>& cls : classes) {
            for (const ColumnRef& member : cls) {
                // Written conjuncts and those derived so far, so a member
                // given an equality above takes no bound here.
                if (literal_on(member, kind, predicates.size())) continue;
                if (kind != is_equality && literal_on(member, is_equality, predicates.size())) {
                    continue;
                }
                const catalog::SysColumnRow& dst = ColumnAt(scope, member);
                for (std::size_t i = 0; i < written; ++i) {
                    const StepPredicate& p = predicates[i];
                    if (p.rhs.kind != OperandKind::kLiteral || !kind(p.op)) continue;
                    if (std::find(cls.begin(), cls.end(), p.lhs) == cls.end()) continue;
                    if (!SameDescriptor(dst, ColumnAt(scope, p.lhs))) continue;
                    StepPredicate derived;
                    derived.lhs = member;
                    derived.op = p.op;
                    derived.rhs = p.rhs;
                    derived.derived = true;
                    derived.key_bits = dst.key_bits;
                    derived.byte_offset = p.byte_offset;
                    // Constructed whole before the push_back invalidates
                    // `p`, and the break keeps anything dangling from being
                    // read.
                    predicates.push_back(std::move(derived));
                    break;
                }
            }
        }
    }
}

// ---- An `OR`'s common conjunct (PLAN-AC-001-S3, docs/spec/parser-v2.md §5) ----
//
// `(v = 5 AND k = 0) OR (v = 5 AND k = 1)` keeps only rows of `v = 5`, so
// `v = 5` is appended to the flat list, `derived`, and the tree stays whole
// beside it: what is drawn is implied, so it opens an arm and changes no row.

// The most conjuncts one tree gives. It bounds the search, candidates times
// leaves, as well as what each row is asked.
constexpr std::size_t kMaxDrawnConjuncts = 64;

using TemplateNames = std::vector<TemplateNameAt>;

// Whether two coerced literals are one value in **every** execution of what is
// compiled `[quiet-wrong]`. At a template's registration (`names` set) a value
// stands in for the calls': a name equals itself alone, and a value computed,
// from a name or not, equals nothing.
bool SameLiteral(const parser::AstValue& a, const parser::AstValue& b, const TemplateNames* names) {
    if (names != nullptr) {
        const auto name_of = [names](const parser::AstValue& v) -> std::optional<std::uint16_t> {
            for (const TemplateNameAt& at : *names) {
                if (at.byte == v.byte_offset) return at.name;
            }
            return std::nullopt;
        };
        const auto name = name_of(a);
        const auto other = name_of(b);
        if (name.has_value() || other.has_value()) return name == other;
        if (a.computed || b.computed) return false;
    }
    if (a.type == parser::ValueType::kNull || b.type == parser::ValueType::kNull) {
        return a.type == b.type;
    }
    return CompareValues(/*type_val=*/0, a, b, parser::CompareOp::kEq);
}

// A comparison with a literal, a null test, or an equality of two columns. A
// `LIKE` is evaluated inside a boolean conjunct alone.
bool IsDrawable(const StepPredicate& pred) {
    return pred.rhs.kind == OperandKind::kLiteral ? pred.op != parser::CompareOp::kLike
                                                  : pred.op == parser::CompareOp::kEq;
}

// Whether two `IsDrawable` comparisons are one.
bool SameComparison(const StepPredicate& a, const StepPredicate& b, const TemplateNames* names) {
    if (a.op != b.op || a.rhs.kind != b.rhs.kind) return false;
    if (a.rhs.kind == OperandKind::kColumn) {
        return (a.lhs == b.lhs && a.rhs.column == b.rhs.column) ||
               (a.lhs == b.rhs.column && a.rhs.column == b.lhs);
    }
    return a.lhs == b.lhs &&
           (parser::IsNullTest(a.op) || SameLiteral(a.rhs.literal, b.rhs.literal, names));
}

// The comparisons true wherever `node` is: an `AND`'s are its children's, an
// `OR`'s those every branch has.
std::vector<const StepPredicate*> ImpliedBy(const BoolPredicate& node, const TemplateNames* names) {
    using Op = BoolPredicate::Op;
    std::vector<const StepPredicate*> out;
    if (node.op == Op::kCompare && IsDrawable(node.compare)) {
        out.push_back(&node.compare);
    } else if (node.op == Op::kAnd) {
        for (const BoolPredicate& child : node.children) {
            const auto more = ImpliedBy(child, names);
            out.insert(out.end(), more.begin(), more.end());
        }
    } else if (node.op == Op::kOr && !node.children.empty()) {
        out = ImpliedBy(node.children.front(), names);
        if (out.size() > kMaxDrawnConjuncts) {
            // The equalities, which name a row, before what is cut.
            std::stable_partition(out.begin(), out.end(), [](const StepPredicate* pred) {
                return pred->op == parser::CompareOp::kEq;
            });
            out.resize(kMaxDrawnConjuncts);
        }
        // Most `OR`s end here at their second branch.
        for (std::size_t i = 1; i < node.children.size() && !out.empty(); ++i) {
            const auto branch = ImpliedBy(node.children[i], names);
            std::erase_if(out, [&](const StepPredicate* pred) {
                return std::none_of(branch.begin(), branch.end(), [&](const StepPredicate* other) {
                    return SameComparison(*pred, *other, names);
                });
            });
        }
    }
    return out;
}

// Whether `held` leaves `pred` nothing to add: the same comparison, or on the
// same column an equality that passes it or a bound as tight. **A looser bound
// drawn last would displace the written one** (`BoundsOnColumn`).
bool LeavesNothingTo(const StepPredicate& held, const StepPredicate& pred,
                     const TemplateNames* names) {
    if (SameComparison(held, pred, names)) return true;
    if (!(held.lhs == pred.lhs) || !HoldsToLiteral(held) || !HoldsToLiteral(pred)) return false;
    if (held.op == parser::CompareOp::kEq) return Literals(held, pred, pred.op);
    const bool low = IsLowBound(held.op);
    if (!(low ? IsLowBound(pred.op) : IsHighBound(pred.op))) return false;
    return Literals(held, pred, low ? parser::CompareOp::kGt : parser::CompareOp::kLt) ||
           (Literals(held, pred, parser::CompareOp::kEq) &&
            (IsStrict(held.op) || !IsStrict(pred.op)));
}

void MarkDrawn(BoolPredicate& node, const StepPredicate& drawn, const TemplateNames* names) {
    if (node.op == BoolPredicate::Op::kCompare) {
        node.compare.drawn = node.compare.drawn || SameComparison(node.compare, drawn, names);
    }
    for (BoolPredicate& child : node.children) MarkDrawn(child, drawn, names);
}

// Appends to `flat` what `tree`, an `OR`, gives it.
void DrawCommon(BoolPredicate& tree, std::vector<StepPredicate>& flat, const TemplateNames* names) {
    if (tree.op != BoolPredicate::Op::kOr) return;
    for (const StepPredicate* leaf : ImpliedBy(tree, names)) {
        StepPredicate drawn = *leaf;
        drawn.derived = true;
        drawn.drawn = true;
        MarkDrawn(tree, drawn, names);
        if (std::none_of(flat.begin(), flat.end(), [&](const StepPredicate& held) {
                return LeavesNothingTo(held, drawn, names);
            })) {
            flat.push_back(std::move(drawn));
        }
    }
}

// **A drawn conjunct opens an arm where the step has none** (PLAN-AC-001-S3):
// the ladder ranks arms by their form and not by what they read, so one asked
// of every conjunct at once would give a written index probe up for a drawn
// range. Taken off `step`, to be asked after the rest: all but an equality of
// the tuple key, whose one row no arm is better than.
std::vector<StepPredicate> TakeDrawn(Step& step, std::uint16_t slot) {
    const auto waits = [slot](const StepPredicate& pred) {
        const auto is_key = [slot](const ColumnRef& ref) {
            return IsOwnColumn(ref, slot) && IsTupleKey(ref);
        };
        return pred.drawn &&
               !(pred.op == parser::CompareOp::kEq &&
                 (is_key(pred.lhs) ||
                  (pred.rhs.kind == OperandKind::kColumn && is_key(pred.rhs.column))));
    };
    std::vector<StepPredicate> out;
    if (std::none_of(step.residual.begin(), step.residual.end(), waits)) return out;
    std::copy_if(step.residual.begin(), step.residual.end(), std::back_inserter(out), waits);
    std::erase_if(step.residual, waits);
    return out;
}

// Whether nothing bounds what the step reads at both ends.
bool WalksItsRelation(const Step& step) {
    return (step.kind == AccessKind::kScan && !step.build.has_value()) ||
           step.kind == AccessKind::kFilterScan || step.range_open;
}

// A non-negative integer literal, as a tuple key bound. Anything else - a string,
// a NULL, a `$param`, a negative number - is not a tuple key value
// (invariant 7: ids are zero-extended, kKeystoneIdBits wide), so it cannot bound a range.
std::optional<std::uint64_t> TupleKeyBound(const Operand& operand) {
    if (operand.kind != OperandKind::kLiteral) return std::nullopt;
    if (operand.literal.type != parser::ValueType::kInt) return std::nullopt;
    // A literal past int64 wrapped in the lexer, so `int_val` is not its
    // value. Coercion refuses every such literal an integer tuple key cannot hold
    // before this runs; kept so a bound is never keyed at the number one
    // wrapped to, whichever caller reaches here.
    if (parser::IntLiteralWrapped(operand.literal)) return std::nullopt;
    if (operand.literal.int_val < 0) return std::nullopt;
    return static_cast<std::uint64_t>(operand.literal.int_val);
}

// Whether `pred` is a value list on `col_pos` (CU; `KeySet`, step_chain.hpp):
// its root an `OR` and its every leaf `<this step's column> = <literal>`,
// which is what `col IN (...)` and a flat `col = a OR col = b` both lower to.
bool IsListOn(const BoolPredicate& pred, std::uint16_t slot, std::uint16_t col_pos) {
    const auto names_the_column = [slot, col_pos](const BoolPredicate& leaf) {
        return leaf.op == BoolPredicate::Op::kCompare &&
               leaf.compare.op == parser::CompareOp::kEq &&
               leaf.compare.rhs.kind == OperandKind::kLiteral &&
               leaf.compare.rhs.literal.type != parser::ValueType::kParam &&
               IsOwnColumn(leaf.compare.lhs, slot) && leaf.compare.lhs.col_pos == col_pos;
    };
    return pred.op == BoolPredicate::Op::kOr &&
           pred.children.size() <= (std::size_t{1} << kKeySetLeafBits) &&
           !pred.children.empty() &&  // FALSE is no list (`NamesNoRow`)
           std::all_of(pred.children.begin(), pred.children.end(), names_the_column);
}

// `IsListOn` some column of this step.
bool IsValueList(const BoolPredicate& pred, std::uint16_t slot) {
    return !pred.children.empty() && IsListOn(pred, slot, pred.children[0].compare.lhs.col_pos);
}

// The first boolean conjunct at or after `from` that is a value list on
// `col_pos`. An `OR` across columns, one holding a leaf that is not such an
// equality, and one nested under another node are not the shape: the index
// union reads those (`UnionOf`), and nothing else does.
std::optional<std::uint32_t> ListConjunctOn(const Step& step, std::uint16_t slot,
                                            std::uint16_t col_pos, std::size_t from) {
    for (std::size_t c = from; c < step.bool_residual.size(); ++c) {
        if (IsListOn(step.bool_residual[c], slot, col_pos)) return static_cast<std::uint32_t>(c);
    }
    return std::nullopt;
}

// The tuple key set this step's boolean conjuncts name, if any: the first
// value list on the tuple key that names a key.
//
// An item is keyed by `TupleKeyBound`, the single-value arm's own test
// (CU-R3): a NULL or a negative literal names no key, so it is left out and
// stays a leaf of the conjunct. A conjunct none of whose items is a key
// gives no set, and the step keeps its walk.
std::optional<KeySet> TupleKeySetOf(const Step& step, std::uint16_t slot) {
    for (auto c = ListConjunctOn(step, slot, /*col_pos=*/0, 0); c.has_value();
         c = ListConjunctOn(step, slot, /*col_pos=*/0, *c + 1)) {
        const BoolPredicate& pred = step.bool_residual[*c];
        KeySet set;
        set.conjunct = *c;
        for (std::size_t leaf = 0; leaf < pred.children.size(); ++leaf) {
            if (auto key = TupleKeyBound(pred.children[leaf].compare.rhs); key.has_value()) {
                set.items.push_back({*key, static_cast<std::uint32_t>(leaf)});
            }
        }
        if (set.items.empty()) continue;
        // Stable, so of two leaves naming one key the first written is kept.
        std::stable_sort(set.items.begin(), set.items.end(),
                         [](const KeySet::Item& a, const KeySet::Item& b) { return a.key < b.key; });
        set.items.erase(std::unique(set.items.begin(), set.items.end(),
                                    [](const KeySet::Item& a, const KeySet::Item& b) {
                                        return a.key == b.key;
                                    }),
                        set.items.end());
        return set;
    }
    return std::nullopt;
}

// The tuple key bounds this step's residual implies, if any.
//
// Reads the *lowered* conjuncts rather than the AST's `BETWEEN`, which is
// deliberate: it means a hand-written `id >= 1 AND id <= 5` gets the same
// range as `id BETWEEN 1 AND 5`, because they are the same statement once
// the parser is done with them. A range from one spelling and not the other
// would be an optimizer that rewards phrasing. The strict forms are the
// same range with an inclusive end: `id > a` is `id >= a + 1` and `id < b`
// is `id <= b - 1`, so `id >= a AND id < b` walks its window rather than
// the relation. `id < 0` holds for no key and leaves the step a scan.
//
// Both ends, never one: a one-sided range promises nothing about how much
// of the relation it walks.
//
// `strict` says a `>` or `<` set one of the two ends. Such a range ranks
// last, not where an inclusive one does (operator's ruling (a),
// 2026-10-15): it replaces only a step every other arm declined, so it
// never displaces an index, a Cabin or a build. Where a range belongs
// against those arms is undecided; until it is, the spellings rank apart.
//
// **An open end (EB-S1, EB-Q2 (b) as adopted)**: with `open_ends`, a missing
// end is the key space's own - `1` or `kMaxKeystoneId` - so `id >= x` walks
// from `x` to the top and `id < y` from the head to `y - 1`, either way a
// subset of the walk's leaves in the walk's order. Such a range is `open`
// and ranks below a strict one: it replaces a bare walk and nothing else, so
// it never displaces an index, a Cabin or a build, and a two-sided strict
// window on an index is taken before it. The write ladder never asks for
// one (EB-Q9 (a)): `WriteRangeOutranksIndex` keeps both ends.
struct TupleKeyRange {
    RangeBounds bounds;
    bool strict = false;
    bool open = false;
};

std::optional<TupleKeyRange> TupleKeyRangeOf(const Step& step, std::uint16_t slot,
                                             bool open_ends = false) {
    std::optional<std::uint64_t> low;
    std::optional<std::uint64_t> high;
    bool low_strict = false;
    bool high_strict = false;
    for (const StepPredicate& pred : step.residual) {
        if (!IsOwnColumn(pred.lhs, slot) || !IsTupleKey(pred.lhs)) continue;
        auto bound = TupleKeyBound(pred.rhs);
        if (!bound.has_value()) continue;
        std::optional<std::uint64_t> inclusive_low;
        std::optional<std::uint64_t> inclusive_high;
        switch (pred.op) {
            case parser::CompareOp::kGte: inclusive_low = *bound; break;
            // A literal is at most INT64_MAX, so `+ 1` cannot wrap.
            case parser::CompareOp::kGt: inclusive_low = *bound + 1; break;
            case parser::CompareOp::kLte: inclusive_high = *bound; break;
            case parser::CompareOp::kLt:
                if (*bound == 0) return std::nullopt;
                inclusive_high = *bound - 1;
                break;
            default: break;
        }
        // An end is strict only if no conjunct reaching the same bound wrote
        // it inclusively, so the rank does not hang on conjunct order.
        if (inclusive_low && (!low || *inclusive_low >= *low)) {
            const bool strict = pred.op == parser::CompareOp::kGt;
            low_strict = (low && *inclusive_low == *low) ? low_strict && strict : strict;
            low = inclusive_low;
        }
        if (inclusive_high && (!high || *inclusive_high <= *high)) {
            const bool strict = pred.op == parser::CompareOp::kLt;
            high_strict = (high && *inclusive_high == *high) ? high_strict && strict : strict;
            high = inclusive_high;
        }
    }
    const bool open = !low.has_value() || !high.has_value();
    if (open && (!open_ends || (!low.has_value() && !high.has_value()))) return std::nullopt;
    if (!low.has_value()) low = 1;
    if (!high.has_value()) high = kMaxKeystoneId;
    // An inverted range is legal to write and matches nothing. Left as a
    // plain scan, the shape's arm: the residual returns the correct empty
    // answer where the scan is run (`id > 5 AND id < 6`), and a block whose
    // ends exclude one another is not opened (`EmptyBy`).
    if (*low > *high) return std::nullopt;
    return TupleKeyRange{RangeBounds{*low, *high}, low_strict || high_strict, open};
}

// Whether this step has at least one equality against a literal on a
// non-tuple-key column that carries no index - the thing kFilterScan names.
//
// **Asks the cached index list, not the catalog** (`TableAccess::IndexOn`).
// It called `Catalog::FindIndexOnColumn` when nothing created indexes and
// the answer was always "unindexed"; that was a `sys.indexes` scan per
// equality per compile. `IndexOn` names an index's **leading** key column
// only, which is exactly the right question: an index on (a, b) cannot be
// entered by an equality on `b`, so such an equality really is an
// unindexed filter. A building index (CI) is no index here either.
//
// Reached only after `IndexProbeOf` declined, so the two cannot disagree
// about a usable index - they can only disagree about one this step's
// literals could not be encoded into, and then calling it a filter scan is
// the truthful answer: the walk is what will happen.
bool HasUnindexedEqualityFilter(const catalog::TableAccess& access, const Step& step,
                                std::uint16_t slot) {
    for (const StepPredicate& pred : step.residual) {
        if (pred.op != parser::CompareOp::kEq) continue;
        if (pred.rhs.kind != OperandKind::kLiteral) continue;
        if (!IsOwnColumn(pred.lhs, slot) || IsTupleKey(pred.lhs)) continue;
        if (access.IndexOn(pred.lhs.col_pos) != nullptr) continue;
        return true;
    }
    return false;
}

// ---- Index selection (docs/spec/index.md §9) ----------------------------
//
// **`f(shape, catalog)` given the step's predecessors, and nothing else.**
// No statistics, no cardinality estimate, no property of the data chooses
// an index - the join planner's statistics move only a block's order
// (CC-S3), which can change the predecessors. Same argument `CabinProbeOf`
// gives for taking the *first* cabined equality rather than the most
// selective one.

// The inclusive literal bounds the residual pins `col_pos` between, if any.
// `BETWEEN` lowers to `>=` and `<=`, which is the only form the grammar can
// produce, so only those two are read.
struct ColumnBounds {
    const parser::AstValue* low = nullptr;
    const parser::AstValue* high = nullptr;
};

// Which ends of a bound an index's range may be entered by (EB-S1). Every
// caller but the read ladder's last rank and the ordered walk reads
// `kInclusive`, the two-sided `>=` with `<=` it always read - the write
// ladder among them (EB-Q9 (a)). `kStrict` also reads `>` and `<`, each as
// the inclusive end on its own literal, the residual dropping the equal
// entries the range then holds (no successor is computed, so every key type
// has one rule); `kOpen` also takes a range with one end missing, its
// template's padding the key space's own end (`ProbeOverIndex`).
enum class BoundEnds : std::uint8_t { kInclusive, kStrict, kOpen };

// The correlated-equality shape both structure arms select on: a kEq
// column-column conjunct with one side owned by this step and the other
// available before it runs - an earlier slot, or an enclosing chain's row
// (`up > 0`), which is bound before this chain opens. Both orientations
// are examined, as the tuple-key-probe arm does and for its reason; a
// same-relation equality excludes itself through the availability test.
// One home for the rule, so the index and cabin arms cannot drift.
struct CorrelatedEquality {
    ColumnRef own;
    ColumnRef other;
};
std::optional<CorrelatedEquality> CorrelatedEqualityOf(const StepPredicate& pred,
                                                       std::uint16_t slot) {
    if (pred.op != parser::CompareOp::kEq) return std::nullopt;
    if (pred.rhs.kind != OperandKind::kColumn) return std::nullopt;
    CorrelatedEquality out;
    if (IsOwnColumn(pred.lhs, slot)) {
        out.own = pred.lhs;
        out.other = pred.rhs.column;
    } else if (IsOwnColumn(pred.rhs.column, slot)) {
        out.own = pred.rhs.column;
        out.other = pred.lhs;
    } else {
        return std::nullopt;
    }
    if (out.other.up == 0 && AvailableAt(out.other) >= slot) return std::nullopt;
    return out;
}

// Whether a conjunct may choose this step's access. A derived range bound
// (CB-S1) on a column the step already keys per outer row - the own side
// of a correlated equality - may not: the range is a superset of every
// outer row's equality match, so letting it pick an index range or a
// predicate Cabin would walk the whole range per outer row where the
// correlated arm descends to the matches (workorder-cb-join-planner.md
// §3.1: plans may only be strengthened). It still filters, and still
// narrows a build.
bool SteersAccess(const Step& step, std::uint16_t slot, const StepPredicate& pred) {
    if (!pred.derived || pred.op == parser::CompareOp::kEq) return true;
    return std::none_of(step.residual.begin(), step.residual.end(), [&](const StepPredicate& p) {
        const auto eq = CorrelatedEqualityOf(p, slot);
        return eq.has_value() && eq->own == pred.lhs;
    });
}

ColumnBounds BoundsOnColumn(const Step& step, std::uint16_t slot, std::uint16_t col_pos,
                            BoundEnds ends = BoundEnds::kInclusive) {
    ColumnBounds out;
    // An inclusive end overwrites; a strict one fills an end still empty.
    // Either way the range holds every row the conjuncts admit, and the
    // residual decides each.
    for (const StepPredicate& pred : step.residual) {
        if (!IsOwnColumn(pred.lhs, slot) || pred.lhs.col_pos != col_pos) continue;
        if (pred.rhs.kind != OperandKind::kLiteral) continue;
        if (!SteersAccess(step, slot, pred)) continue;
        // Unconstructible since declared patterns were withdrawn, and kept
        // for EqualityOnColumn's reason below.
        if (pred.rhs.literal.type == parser::ValueType::kParam) continue;
        if (pred.op == parser::CompareOp::kGte) {
            out.low = &pred.rhs.literal;
        } else if (pred.op == parser::CompareOp::kLte) {
            out.high = &pred.rhs.literal;
        } else if (ends == BoundEnds::kInclusive) {
            continue;
        } else if (pred.op == parser::CompareOp::kGt && out.low == nullptr) {
            out.low = &pred.rhs.literal;
        } else if (pred.op == parser::CompareOp::kLt && out.high == nullptr) {
            out.high = &pred.rhs.literal;
        }
    }
    return out;
}

// The equality literal the residual pins `col_pos` to, or nullptr.
const parser::AstValue* EqualityOnColumn(const Step& step, std::uint16_t slot,
                                          std::uint16_t col_pos) {
    for (const StepPredicate& pred : step.residual) {
        if (pred.op != parser::CompareOp::kEq) continue;
        if (pred.rhs.kind != OperandKind::kLiteral) continue;
        if (!IsOwnColumn(pred.lhs, slot) || pred.lhs.col_pos != col_pos) continue;
        // A `$param` never enters an index. Unreachable (nothing constructs
        // one since declared patterns were withdrawn, ast.hpp) and kept
        // because the failure it prevents is silent: a kParam borrows
        // `str_val` for the parameter's *name*, so encoding one as a varchar
        // key would index the name and return a wrong answer.
        if (pred.rhs.literal.type == parser::ValueType::kParam) continue;
        return &pred.rhs.literal;
    }
    return nullptr;
}

// **The ids an embedded primary key's conjuncts name** (DR-S3e,
// `embedded_key.hpp`), read as an index probe's are (`IndexChoiceOver`):
// the leading key columns pinned by an equality with a literal, then an
// inclusive range on the next. The whole key pinned is one id; anything
// less is the window of every key that begins so, which is a tuple key
// range because the ids ascend as the keys do. The conjuncts stay in the
// residual. nullopt where no leading column is pinned or ranged.
//
// **`{0, 0}` where no key can match** (KEY-AB-001-R6): no row has id 0, so
// each arm this window opens reads nothing, and none is a walk. A value the
// encoder refuses `OutOfRange` or `NotImplemented` - outside its bound or
// width, a NULL - is one no row was placed with (`RunEmbeddedProbeStep`).
std::optional<EmbeddedKeyWindow> EmbeddedKeyWindowOnStep(const catalog::TableAccess& access,
                                                         const Step& step, std::uint16_t slot) {
    const catalog::EmbeddedKeyColumns& key = access.schema.embedded_key;
    if (key.empty()) return std::nullopt;
    std::array<const parser::AstValue*, catalog::kMaxEmbeddedKeyColumns> pinned{};
    std::size_t at = 0;
    for (; at < key.size(); ++at) {
        pinned[at] = EqualityOnColumn(step, slot, key[at]);
        if (pinned[at] == nullptr) break;
    }
    const std::span prefix = std::span(pinned).first(at);
    ColumnBounds bounds;
    const bool ranged = at < key.size() &&
                        (bounds = BoundsOnColumn(step, slot, key[at])).low != nullptr &&
                        bounds.high != nullptr;
    if (prefix.empty() && !ranged) return std::nullopt;
    auto window = EmbeddedKeyWindowOf(access.schema, prefix, ranged ? bounds.low : nullptr,
                                      ranged ? bounds.high : nullptr);
    if (window.ok()) return window.value().value_or(EmbeddedKeyWindow{});
    const StatusCode code = window.status().code();
    if (code == StatusCode::kOutOfRange || code == StatusCode::kNotImplemented) {
        return EmbeddedKeyWindow{};
    }
    return std::nullopt;  // of another type, which coercion refused before
}

// Whether any conjunct of the step is a correlated equality on its own
// column (EB's close): the whole-key arms' gate, so a step keyed by
// literals alone - every point read - pays one pass over its residual and
// no index's templates, where each arm would otherwise build its probe
// before learning that no outer row pins anything.
bool HasCorrelatedEquality(const Step& step, std::uint16_t slot) {
    return std::any_of(step.residual.begin(), step.residual.end(), [&](const StepPredicate& p) {
        return CorrelatedEqualityOf(p, slot).has_value();
    });
}

// What pins `col_pos` by an equality (EB-S2): a literal - already coerced
// to the column at lowering (`CoercePredicate`) - or, failing one, the first
// correlated equality whose other side is an earlier step's or an enclosing
// chain's column of the same descriptor. nullopt where neither does. The
// one search both whole-key arms ask, so the index probe and the embedded
// probe cannot disagree about what a column is pinned by.
std::optional<Operand> EqualitySourceOn(const Scope& scope, const catalog::TableAccess& access,
                                        const Step& step, std::uint16_t slot,
                                        std::uint16_t col_pos) {
    Operand operand;
    if (const parser::AstValue* lit = EqualityOnColumn(step, slot, col_pos)) {
        operand.kind = OperandKind::kLiteral;
        operand.literal = *lit;
        return operand;
    }
    for (const StepPredicate& pred : step.residual) {
        auto corr = CorrelatedEqualityOf(pred, slot);
        if (corr.has_value() && corr->own.col_pos == col_pos &&
            SameDescriptor(access.schema.columns[col_pos], ColumnAt(scope, corr->other))) {
            operand.kind = OperandKind::kColumn;
            operand.column = corr->other;
            return operand;
        }
    }
    return std::nullopt;
}

// **An embedded primary key pinned whole, by an outer row** (EB-S2): one
// operand a key column, in key order (`EqualitySourceOn`), at least one an
// outer column, or nullopt. Every column pinned, the id is one key's
// (`exec::EmbeddedKeyId`), computed per outer row by the executor
// (`Step::boxed`'s `embedded`).
std::optional<std::vector<Operand>> EmbeddedProbeOnStep(const Scope& scope,
                                                        const catalog::TableAccess& access,
                                                        const Step& step, std::uint16_t slot) {
    const catalog::EmbeddedKeyColumns& key = access.schema.embedded_key;
    if (key.empty() || !HasCorrelatedEquality(step, slot)) return std::nullopt;
    std::vector<Operand> operands;
    bool correlated = false;
    for (const std::uint16_t col_pos : key) {
        auto operand = EqualitySourceOn(scope, access, step, slot, col_pos);
        if (!operand.has_value()) return std::nullopt;
        correlated = correlated || operand->kind == OperandKind::kColumn;
        operands.push_back(std::move(*operand));
    }
    if (!correlated) return std::nullopt;  // a literal key is the lookup's
    return operands;
}

// Everything about a probe that comes from the index alone: the catalog
// fields, the column lists, and the padding templates the bounds are built
// on top of - `low` all 0x00 and `high` all 0xFF, the true tail bounds
// because a key column's discriminator byte is 1 for every value that
// exists. One constructor for both selection paths, so a field added to
// `IndexProbe` cannot be set at one site and forgotten at the other; the
// caller sets only what its own selection decided.
IndexProbe ProbeOverIndex(const catalog::TableAccess::IndexRef& ix) {
    IndexProbe probe;
    probe.index_oid = ix.index_oid;
    probe.root_page_id = ix.root_page_id;
    probe.key_width = ix.key_width;
    probe.entry_width = ix.entry_width;
    probe.key_cols.assign(ix.keys().begin(), ix.keys().end());
    // A bound is a whole sort key: the entry, covered bytes included
    // (index_page.hpp).
    probe.low.assign(ix.entry_width, std::byte{0x00});
    probe.high.assign(ix.entry_width, std::byte{0xFF});
    return probe;
}

// The tests an entry of `probe`'s index is put to (`IndexProbe::entry_tests`):
// each conjunct of `step` that compares a key column with a literal, less
// those the bounds hold already. Asked once of the probe a step ends with, over
// all its conjuncts. A literal the key encoder refuses is no test: the residual
// judges it.
std::vector<EntryTest> EntryTestsOf(const catalog::TableAccess& access, const Step& step,
                                    std::uint16_t slot, const IndexProbe& probe) {
    using parser::CompareOp;
    std::vector<EntryTest> tests;
    for (const StepPredicate& pred : step.residual) {
        if (pred.rhs.kind != OperandKind::kLiteral || !IsOwnColumn(pred.lhs, slot) ||
            pred.rhs.literal.type == parser::ValueType::kParam) {
            continue;
        }
        const auto key = std::find(probe.key_cols.begin(), probe.key_cols.end(), pred.lhs.col_pos);
        const auto nth = static_cast<std::size_t>(key - probe.key_cols.begin());
        if (key == probe.key_cols.end() || (nth < probe.eq_prefix && pred.op == CompareOp::kEq &&
                                            (nth != 0 || probe.skip_width == 0))) {
            continue;
        }
        EntryTest test;
        switch (pred.op) {
            case CompareOp::kEq: test.admits = EntryTest::kEqual; break;
            case CompareOp::kNeq: test.admits = EntryTest::kBelow | EntryTest::kAbove; break;
            case CompareOp::kLt: test.admits = EntryTest::kBelow; break;
            case CompareOp::kLte: test.admits = EntryTest::kBelow | EntryTest::kEqual; break;
            case CompareOp::kGt: test.admits = EntryTest::kAbove; break;
            case CompareOp::kGte: test.admits = EntryTest::kAbove | EntryTest::kEqual; break;
            default: continue;
        }
        const catalog::SysColumnRow& col = access.schema.columns[pred.lhs.col_pos];
        if (catalog::IsPrefixKeyedType(col.type_val)) test.admits |= EntryTest::kEqual;
        if (test.admits == (EntryTest::kBelow | EntryTest::kEqual | EntryTest::kAbove)) continue;
        std::size_t at = 0;
        bool known = true;
        for (std::size_t i = 0; i <= nth && known; ++i) {
            at += test.width;
            const auto width = IndexKeyColumnWidth(access.schema.columns[probe.key_cols[i]]);
            known = width.ok() && width.value() <= test.bytes.size() &&
                    at + width.value() <= probe.key_width;
            if (known) test.width = static_cast<std::uint8_t>(width.value());
        }
        if (!known || !EncodeIndexKeyColumn(col, pred.rhs.literal,
                                            std::span<std::byte>(test.bytes).first(test.width))
                           .ok()) {
            continue;
        }
        test.at = static_cast<std::uint16_t>(at);
        // The range's own end, whose equal entries this test admits too: the
        // bound holds it.
        const auto held_by = [&](const std::vector<std::byte>& bound, std::uint8_t inside) {
            return test.admits == (inside | EntryTest::kEqual) &&
                   std::memcmp(bound.data() + at, test.bytes.data(), test.width) == 0;
        };
        if (held_by(probe.low, EntryTest::kAbove) || held_by(probe.high, EntryTest::kBelow)) {
            continue;
        }
        tests.push_back(test);
    }
    return tests;
}

// An index probe and, where a value list stands as one of its prefix
// columns, the key set that serves it (CU).
struct IndexChoice {
    IndexProbe probe;
    std::optional<KeySet> set;
    int score = 0;  // `IndexChoiceOver`'s rank of it; higher wins
};

// One index's probe over its longest usable key prefix, or nullopt where it
// has none, scores no higher than `best_score`, or cannot be encoded.
//
// `with_list` lets **one** value list stand as an equality column of the
// prefix (CU; `ListConjunctOn`), the first prefix column that has a list and
// no single equality. The probe's bounds then hold every other column of
// the prefix, and the set holds them once per value with the list's column
// encoded in. A NULL item names no row and is left out (`col = NULL` is
// never true). **Any other item the key encoder refuses declines the list
// for this index** (CU-Q11), and the caller's attempt without it stands:
// unlike a negative tuple key, a refused value is not known to match no row.
//
// `ends` is which bounds the range after the prefix may be made of
// (`BoundEnds`); a missing end under `kOpen` stays its template's padding.
//
// `skip` enters the index without its first column (`IndexProbe::skip_width`):
// the prefix is read from the second on, never with a list.
std::optional<IndexChoice> IndexChoiceOver(const catalog::TableAccess& access, const Step& step,
                                           std::uint16_t slot,
                                           const catalog::TableAccess::IndexRef& ix,
                                           bool with_list, int best_score,
                                           BoundEnds ends = BoundEnds::kInclusive,
                                           bool skip = false) {
    // How many leading key columns carry an equality, in the index's
    // declared order. Stops at the first that does not: an index on
    // (a, b) cannot be entered by `b` alone.
    const std::uint8_t first = skip ? 1 : 0;
    std::uint8_t eq = first;
    std::optional<std::uint8_t> list_at;
    std::uint32_t list_conjunct = 0;
    for (; eq < ix.nkeys; ++eq) {
        if (EqualityOnColumn(step, slot, ix.keys()[eq]) != nullptr) continue;
        if (!with_list || list_at.has_value()) break;
        const auto list = ListConjunctOn(step, slot, ix.keys()[eq], 0);
        if (!list.has_value()) break;
        list_at = eq;
        list_conjunct = *list;
    }
    if (with_list && !list_at.has_value()) return std::nullopt;  // the other attempt's

    ColumnBounds bounds;
    if (eq < ix.nkeys) bounds = BoundsOnColumn(step, slot, ix.keys()[eq], ends);
    const bool ranged = ends == BoundEnds::kOpen
                            ? bounds.low != nullptr || bounds.high != nullptr
                            : bounds.low != nullptr && bounds.high != nullptr;

    // A longer equality prefix is worth more than a shorter one; at one
    // length, single equalities are worth more than a prefix a list fills,
    // whatever range follows either (CU-Q10); and then a range on the next
    // column more than none. Among probes with no list this is the order
    // `eq * 2 + ranged` gave before lists were read, so a list takes a
    // statement off an index only by reaching a longer equality prefix.
    const int score =
        static_cast<int>(eq) * 4 + (list_at.has_value() ? 0 : 2) + (ranged ? 1 : 0);
    if ((eq == first && !ranged) || score <= best_score) return std::nullopt;

    // The bounds are encoded into the templates now: coercion is a
    // compile-time act and so is the encoding that follows it.
    IndexChoice choice;
    choice.score = score;
    IndexProbe& probe = choice.probe;
    probe = ProbeOverIndex(ix);
    probe.eq_prefix = eq;
    probe.ranged = ranged;

    std::size_t at = 0;
    std::size_t list_offset = 0;
    std::size_t list_width = 0;
    for (std::uint8_t i = 0; i < eq + (ranged ? 1 : 0); ++i) {
        const catalog::SysColumnRow& col = access.schema.columns[ix.keys()[i]];
        auto width = IndexKeyColumnWidth(col);
        if (!width.ok() || at + width.value() > ix.key_width) return std::nullopt;
        if (i < first) {
            probe.skip_width = static_cast<std::uint16_t>(width.value());
            at += width.value();
            continue;  // padding: the step reads this column's values
        }
        if (list_at.has_value() && i == *list_at) {
            list_offset = at;
            list_width = width.value();
            at += width.value();
            continue;  // encoded per item, below
        }
        const parser::AstValue* low_value =
            i < eq ? EqualityOnColumn(step, slot, ix.keys()[i]) : bounds.low;
        const parser::AstValue* high_value = i < eq ? low_value : bounds.high;
        // A value the key encoder refuses - an integer wider than its
        // column, say - means this index cannot be entered for it. The
        // step falls through to the walk, which returns the identical
        // rows because the residual is untouched. An end left open (only
        // under `kOpen`) keeps its template's padding.
        if ((low_value != nullptr &&
             !EncodeIndexKeyColumn(col, *low_value,
                                   std::span<std::byte>(probe.low).subspan(at, width.value()))
                  .ok()) ||
            (high_value != nullptr &&
             !EncodeIndexKeyColumn(col, *high_value,
                                   std::span<std::byte>(probe.high).subspan(at, width.value()))
                  .ok())) {
            return std::nullopt;
        }
        at += width.value();
    }
    if (!list_at.has_value()) return choice;

    // The list's column, once per value: distinct, in key order.
    const catalog::SysColumnRow& list_col = access.schema.columns[ix.keys()[*list_at]];
    const std::vector<BoolPredicate>& leaves = step.bool_residual[list_conjunct].children;
    struct Encoded {
        std::vector<std::byte> bytes;
        std::uint32_t leaf = 0;
    };
    std::vector<Encoded> values;
    for (std::size_t leaf = 0; leaf < leaves.size(); ++leaf) {
        const parser::AstValue& value = leaves[leaf].compare.rhs.literal;
        if (value.type == parser::ValueType::kNull) continue;
        Encoded item;
        item.bytes.resize(list_width);
        item.leaf = static_cast<std::uint32_t>(leaf);
        if (!EncodeIndexKeyColumn(list_col, value, item.bytes).ok()) return std::nullopt;
        values.push_back(std::move(item));
    }
    if (values.empty()) return std::nullopt;
    // Stable, so of two leaves naming one value the first written is kept.
    std::stable_sort(values.begin(), values.end(),
                     [](const Encoded& a, const Encoded& b) { return a.bytes < b.bytes; });
    values.erase(std::unique(values.begin(), values.end(),
                             [](const Encoded& a, const Encoded& b) { return a.bytes == b.bytes; }),
                 values.end());

    KeySet set;
    set.conjunct = list_conjunct;
    set.col_pos = ix.keys()[*list_at];
    set.bounds.reserve(values.size() * 2 * ix.entry_width);
    for (const Encoded& item : values) {
        set.items.push_back({0, item.leaf});
        for (const std::vector<std::byte>* bound : {&probe.low, &probe.high}) {
            const std::size_t base = set.bounds.size();
            set.bounds.insert(set.bounds.end(), bound->begin(), bound->end());
            std::copy(item.bytes.begin(), item.bytes.end(),
                      set.bounds.begin() + static_cast<std::ptrdiff_t>(base + list_offset));
        }
    }
    choice.set = std::move(set);
    return choice;
}

// The index this step should enter, or nullopt.
//
// Picks the **longest usable key prefix**, ties broken by lowest
// `index_oid` - which is free, because `TableAccess::indexes` is sorted by
// it and this keeps the first index to reach a given score. With
// `with_lists`, each index is first asked with one value list as a prefix
// column: where that form stands it outscores the same index's plain form,
// which is asked only when it does not.
//
// `only`, when not empty, is the one index a plan's pin names (CX-S3a):
// every other index is passed over.
std::optional<IndexChoice> IndexProbeOf(const catalog::TableAccess& access, const Step& step,
                                        std::uint16_t slot, bool with_lists,
                                        std::string_view only = {},
                                        BoundEnds ends = BoundEnds::kInclusive) {
    std::optional<IndexChoice> best;
    int best_score = 0;
    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        // A building index's entries are not complete (CI-R1).
        if (ix.building) continue;
        if (!only.empty() && !SameName(ix.name, only)) continue;
        std::optional<IndexChoice> choice;
        if (with_lists && !step.bool_residual.empty()) {
            choice = IndexChoiceOver(access, step, slot, ix, /*with_list=*/true, best_score, ends);
        }
        if (!choice.has_value()) {
            choice =
                IndexChoiceOver(access, step, slot, ix, /*with_list=*/false, best_score, ends);
        }
        if (!choice.has_value()) continue;
        best_score = choice->score;
        best = std::move(choice);
    }
    return best;
}

// The probe `INDEX (SKIP)` asks for (PLAN-AG-001, index.md IX8f), or nullopt:
// over the index `only` names, or the one with the longest prefix past its
// leading column, that column being one the statement leaves open - no equality,
// no value list, no range with two ends, each of which enters the index as it
// is - and the next ones bound by equalities, by a range of any ends, or both.
std::optional<IndexProbe> SkipProbeOf(const catalog::TableAccess& access, const Step& step,
                                      std::uint16_t slot, std::string_view only) {
    std::optional<IndexChoice> best;
    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        if (ix.building || ix.nkeys < 2) continue;
        if (!only.empty() && !SameName(ix.name, only)) continue;
        const std::uint16_t lead = ix.keys()[0];
        const ColumnBounds range = BoundsOnColumn(step, slot, lead, BoundEnds::kStrict);
        if (EqualityOnColumn(step, slot, lead) != nullptr ||
            ListConjunctOn(step, slot, lead, 0).has_value() ||
            (range.low != nullptr && range.high != nullptr)) {
            continue;
        }
        auto choice = IndexChoiceOver(access, step, slot, ix, /*with_list=*/false,
                                      best.has_value() ? best->score : 0, BoundEnds::kOpen,
                                      /*skip=*/true);
        if (choice.has_value()) best = std::move(choice);
    }
    if (!best.has_value()) return std::nullopt;
    return std::move(best->probe);
}

// ---- The index union (PLAN-AD-001, docs/spec/index.md §8b) -----------------
//
// An `OR` across columns, each of whose branches has a structure of its own.
// **Which branches have one is the shape's, and whether a branch names any row
// is the bind's**: a structure is asked for by the operators alone, and the
// values decide only what is collected from it - else a template registered
// over its placeholders would be planned for them, and one statement would
// change arm from call to call. The one exception is a value a key encoder
// refuses, which declines the union as it declines a list (CU-Q11).

// The conjuncts of one branch that an arm can read, onto `out`: its
// comparisons with a literal and its value lists. Any other - a function, a
// `LIKE`, a nested `OR` - is the residual's to judge, and the branch then
// collects more rows than it admits.
void AddBranchConjuncts(const BoolPredicate& node, std::uint16_t slot, Step& out) {
    using Op = BoolPredicate::Op;
    if (node.op == Op::kCompare) {
        if (node.compare.rhs.kind == OperandKind::kLiteral && IsOwnColumn(node.compare.lhs, slot)) {
            out.residual.push_back(node.compare);
        }
    } else if (node.op == Op::kAnd) {
        for (const BoolPredicate& child : node.children) AddBranchConjuncts(child, slot, out);
    } else if (IsValueList(node, slot)) {
        out.bool_residual.push_back(node);
    }
}

// The branches of the `OR` at `root`: an `OR` directly under it is the root's
// own, unless it is a value list, which is one branch.
void AddBranches(const BoolPredicate& root, std::uint16_t slot,
                 std::vector<const BoolPredicate*>& out) {
    for (const BoolPredicate& child : root.children) {
        if (child.op == BoolPredicate::Op::kOr && !IsValueList(child, slot)) {
            AddBranches(child, slot, out);
        } else {
            out.push_back(&child);
        }
    }
}

// What a literal compared with the tuple key names, or nullopt where that is
// not known: coercion leaves an integer there, or a NULL.
std::optional<std::int64_t> KeyLiteral(const Operand& rhs) {
    if (rhs.literal.type != parser::ValueType::kInt || parser::IntLiteralWrapped(rhs.literal)) {
        return std::nullopt;
    }
    return rhs.literal.int_val;
}

// The structure `node`'s rows are collected from, or nullopt where it has
// none: the read ladder's own arms in its own order, asked of the branch's
// conjuncts and the step's top-level ones, but for a tuple key range open at
// an end, which bounds nothing. The top-level ones come first, so the branch's
// bound is the one `BoundsOnColumn` keeps.
//
// `tuple_key` is whether the plan's pin leaves a branch that class, `widest`
// the loosest range end that counts as one: a read's `kStrict`, a write's
// `kInclusive` (EB-Q9 (a)).
std::optional<UnionBranch> UnionBranchOf(const catalog::TableAccess& access, const Step& step,
                                         std::uint16_t slot, const BoolPredicate& node,
                                         bool tuple_key, BoundEnds widest) {
    using parser::CompareOp;
    Step only;
    only.residual = step.residual;
    for (const BoolPredicate& pred : step.bool_residual) {
        if (IsValueList(pred, slot)) only.bool_residual.push_back(pred);
    }
    AddBranchConjuncts(node, slot, only);

    const auto on_column = [&](const StepPredicate& pred, std::uint16_t col) {
        return pred.rhs.kind == OperandKind::kLiteral &&
               pred.rhs.literal.type != parser::ValueType::kParam &&
               IsOwnColumn(pred.lhs, slot) && pred.lhs.col_pos == col;
    };
    const auto compared = [&](std::uint16_t col, CompareOp op) {
        return std::any_of(only.residual.begin(), only.residual.end(), [&](const auto& pred) {
            return pred.op == op && on_column(pred, col);
        });
    };
    const auto ranged = [&](std::uint16_t col, BoundEnds ends) {
        const bool strict = ends == BoundEnds::kStrict;
        return (compared(col, CompareOp::kGte) || (strict && compared(col, CompareOp::kGt))) &&
               (compared(col, CompareOp::kLte) || (strict && compared(col, CompareOp::kLt)));
    };
    const auto listed = [&](std::uint16_t col) {
        return ListConjunctOn(only, slot, col, 0).has_value();
    };
    // Whether the branch admits no row at these values, whatever the data.
    const auto is_null = [](const BoolPredicate& leaf) {
        return leaf.compare.rhs.literal.type == parser::ValueType::kNull;
    };
    const bool never =
        EmptyBy(only).has_value() ||
        std::any_of(only.bool_residual.begin(), only.bool_residual.end(), [&](const auto& list) {
            return std::all_of(list.children.begin(), list.children.end(), is_null);
        });

    UnionBranch out;
    const auto add_key = [&out](std::int64_t key) {
        if (key >= 1 && static_cast<std::uint64_t>(key) <= kMaxKeystoneId) {
            out.keys.push_back(static_cast<std::uint64_t>(key));
        }
    };
    if (tuple_key && compared(0, CompareOp::kEq)) {
        for (const StepPredicate& pred : only.residual) {
            if (never || pred.op != CompareOp::kEq || !on_column(pred, 0)) continue;
            const auto key = KeyLiteral(pred.rhs);
            if (!key.has_value()) return std::nullopt;
            add_key(*key);
            break;  // another equality names this key, or `never` stands
        }
        return out;
    }
    if (tuple_key && listed(0)) {
        const BoolPredicate& list = only.bool_residual[*ListConjunctOn(only, slot, 0, 0)];
        for (const BoolPredicate& leaf : list.children) {
            if (never || is_null(leaf)) continue;
            const auto key = KeyLiteral(leaf.compare.rhs);
            if (!key.has_value()) return std::nullopt;
            add_key(*key);
        }
        return out;
    }

    // The tuple key's window, over a btree's leaves: a heap's is a range of
    // its Keystone index, below.
    const auto by_key_range = [&]() -> std::optional<UnionBranch> {
        if (never) return out;
        std::int64_t low = 1;
        std::int64_t high = static_cast<std::int64_t>(kMaxKeystoneId);
        for (const StepPredicate& pred : only.residual) {
            if (!on_column(pred, 0) || !(IsLowBound(pred.op) || IsHighBound(pred.op))) continue;
            auto end = KeyLiteral(pred.rhs);
            if (!end.has_value()) return std::nullopt;
            // Held inside the key space first, so a strict end cannot wrap.
            end = std::clamp<std::int64_t>(*end, 0, static_cast<std::int64_t>(kMaxKeystoneId) + 1);
            if (IsLowBound(pred.op)) {
                low = std::max(low, *end + (IsStrict(pred.op) ? 1 : 0));
            } else {
                high = std::min(high, *end - (IsStrict(pred.op) ? 1 : 0));
            }
        }
        if (low <= high) {
            out.range = RangeBounds{static_cast<std::uint64_t>(low), static_cast<std::uint64_t>(high)};
        }
        return out;
    };
    const auto enters_an_index = [&](BoundEnds ends) {
        return std::any_of(access.indexes.begin(), access.indexes.end(), [&](const auto& ix) {
            const std::uint16_t lead = ix.leading_column();
            return !ix.building &&
                   (compared(lead, CompareOp::kEq) || listed(lead) || ranged(lead, ends));
        });
    };
    const auto by_index = [&](BoundEnds ends) -> std::optional<UnionBranch> {
        if (never) return out;
        auto choice = IndexProbeOf(access, only, slot, /*with_lists=*/true, /*only=*/{}, ends);
        if (!choice.has_value()) return std::nullopt;  // a value no index encodes
        out.index = std::move(choice->probe);
        out.index->entry_tests = EntryTestsOf(access, only, slot, *out.index);
        if (choice->set.has_value()) out.bounds = std::move(choice->set->bounds);
        return out;
    };

    const bool key_window = tuple_key && !access.heap();
    const catalog::EmbeddedKeyColumns& embedded = access.schema.embedded_key;
    if (key_window && ranged(0, BoundEnds::kInclusive)) return by_key_range();
    if (key_window && !embedded.empty() &&
        (compared(embedded[0], CompareOp::kEq) || ranged(embedded[0], BoundEnds::kInclusive))) {
        if (never) return out;
        const auto window = EmbeddedKeyWindowOnStep(access, only, slot);
        if (!window.has_value()) return std::nullopt;
        if (window->lo == window->hi) {
            add_key(static_cast<std::int64_t>(window->lo));  // but id 0, no row's
        } else {
            out.range = RangeBounds{window->lo, window->hi};
        }
        return out;
    }
    if (enters_an_index(BoundEnds::kInclusive)) return by_index(BoundEnds::kInclusive);
    if (widest == BoundEnds::kInclusive) return std::nullopt;
    if (key_window && ranged(0, BoundEnds::kStrict)) return by_key_range();
    if (enters_an_index(BoundEnds::kStrict)) return by_index(BoundEnds::kStrict);
    return std::nullopt;
}

// The branches of the first `OR` on the step whose **every** branch has a
// structure, or none: a branch without one asks for the walk, and then the
// walk answers the others too.
std::vector<UnionBranch> UnionOf(const catalog::TableAccess& access, const Step& step,
                                 std::uint16_t slot, bool tuple_key, BoundEnds widest) {
    std::vector<UnionBranch> out;
    for (const BoolPredicate& tree : step.bool_residual) {
        // A value list no arm took has none here, and a tree that reads a
        // sub-chain is not asked (PLAN-AD-001-S0 §4.1).
        if (tree.op != BoolPredicate::Op::kOr || tree.reads_sub_chain || IsValueList(tree, slot)) {
            continue;
        }
        std::vector<const BoolPredicate*> branches;
        AddBranches(tree, slot, branches);
        if (branches.size() > kMaxUnionBranches) continue;
        for (const BoolPredicate* branch : branches) {
            auto arm = UnionBranchOf(access, step, slot, *branch, tuple_key, widest);
            if (!arm.has_value()) {
                out.clear();
                break;
            }
            out.push_back(std::move(*arm));
        }
        if (!out.empty()) return out;
    }
    return out;
}

// **Whether sort keys on slot 0 are an embedded primary key's order**
// (EB-S3): its columns in key order, all ascending - the whole key or a
// prefix - or the whole key all descending. Its id is the columns' code
// (`embedded_key.hpp`), so that order is the tuple key's, which a walk of the
// relation emits for nothing; a descending prefix is not, its ties leaving by
// descending tuple key (EB-Q8 (a)).
bool EmbeddedKeyOrderOf(const catalog::Schema& schema, std::span<const SortKey> keys) {
    const catalog::EmbeddedKeyColumns& key = schema.embedded_key;
    if (key.empty() || keys.empty() || keys.size() > key.size()) return false;
    const bool descending = keys[0].descending;
    if (descending && keys.size() != key.size()) return false;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (keys[i].ref.rel_slot != 0 || keys[i].ref.col_pos != key[i] ||
            keys[i].descending != descending) {
            return false;
        }
    }
    return true;
}

// ---- The ordered index walk (CV O1) ---------------------------------------
//
// What a statement's `ORDER BY` asks of its driving step, where an index
// could hold it: every key a column of the step's relation, in one
// direction, none the tuple key but a last one, under a LIMIT (CV-Q2 (a)).
struct DriverOrder {
    std::vector<std::uint16_t> cols;  // the keys, in written order
    bool descending = false;
    // The one key is the tuple key (PLAN-AA-001): `cols` is then empty, or
    // on a heap the tuple key's own column (EB-S1).
    bool tuple_key_alone = false;
};

// The statement's `DriverOrder`, or nullopt. Resolves the keys as section 5a
// will and refuses nothing: a key that does not resolve is 5a's to refuse.
// A last key on the tuple key in the same direction is dropped, because an
// entry sorts by its whole key and then its tuple key (IX4b).
//
// **A heap's tuple key alone is an order column** (EB-S1): a heap's walk is
// page order, which is no key's, and its Keystone index holds the tuple key
// as its one key, unique, so `ORDER BY keyidentity` is that index walked in
// order - ties are vacuous either way.
std::optional<DriverOrder> DriverOrderOf(const Scope& scope, const parser::SelectStmt& stmt) {
    if (!stmt.limit.has_value() || stmt.order_by.empty() || stmt.aggregated()) return std::nullopt;
    DriverOrder order;
    order.descending = stmt.order_by.front().descending;
    for (std::size_t k = 0; k < stmt.order_by.size(); ++k) {
        const parser::SortKey& written = stmt.order_by[k];
        auto target = ResolveOrderKey(scope, stmt, written.key);
        // No index holds a distance's order.
        if (!target.ok() || target.value().call != nullptr ||
            !IsOwnColumn(target.value().column, 0) || written.descending != order.descending) {
            return std::nullopt;
        }
        const ColumnRef ref = target.value().column;
        if (IsTupleKey(ref)) {
            if (k + 1 != stmt.order_by.size()) return std::nullopt;
            order.tuple_key_alone = k == 0;
            if (k == 0 && !scope.relations.empty() && scope.relations[0].access->heap()) {
                order.cols.push_back(ref.col_pos);
            }
            break;
        }
        order.cols.push_back(ref.col_pos);
    }
    if (order.cols.empty() && !order.tuple_key_alone) return std::nullopt;
    return order;
}

// Whether every conjunct of a bare step bounds `col_pos` by a literal (EB-S1):
// then an index walked in that column's order from the bound resolves only
// rows the reply wants - but for a strict end's equal entries, which the
// residual drops - and the `LIMIT` stops it, so a range with an open end is
// worth taking there and nowhere else (EB-Q2 (b) as adopted).
// A step with no conjunct at all passes too.
bool OnlyBoundsOn(const Step& step, std::uint16_t col_pos) {
    if (!step.fn_residual.empty() || !step.bool_residual.empty() || !step.sub_chains.empty()) {
        return false;
    }
    return std::all_of(step.residual.begin(), step.residual.end(), [&](const StepPredicate& p) {
        const bool bound = p.op == parser::CompareOp::kGte || p.op == parser::CompareOp::kGt ||
                           p.op == parser::CompareOp::kLte || p.op == parser::CompareOp::kLt;
        return bound && IsOwnColumn(p.lhs, 0) && p.lhs.col_pos == col_pos &&
               p.rhs.kind == OperandKind::kLiteral;
    });
}

// Whether an index key column's order is its values' order (CV-Q7 (a)): a
// string or bytea key is truncated (IX6), so two values sharing the prefix sit in
// tuple key order, not their own.
bool OrderPreservingKey(const catalog::SysColumnRow& col) {
    return !catalog::IsPrefixKeyedType(col.type_val);
}

// The index the driving step should walk in order, or nullopt (CV-Q3 (a) as
// revised). Among the indexes whose key columns are exactly the prefix the
// ladder's own index choice used, in any order, and then the `ORDER BY`
// keys, the lowest oid - so it never displaces a lookup, a key set, a
// correlated probe or a longer prefix, and it is still `f(shape, catalog)`.
// Over a bare walk the prefix is empty, and taken only where the step
// carries no conjunct at all, or none but bounds on the first order column
// (`OnlyBoundsOn`): then every entry it resolves is a row the reply wants
// (stale entries apart), where a filter would have it resolve entry after
// entry at random to find its rows.
//
// The probe is `IndexChoiceOver`'s for that index - its prefix's
// equalities and any range on the next column encoded, an open or strict
// end included (`BoundEnds::kOpen`, EB-S1) - or, with no prefix and no
// conjunct, the whole index.
std::optional<IndexProbe> OrderedIndexChoiceOf(const catalog::TableAccess& access,
                                               const Step& step, const DriverOrder& order,
                                               std::string_view only) {
    if (order.cols.empty()) return std::nullopt;  // the tuple key alone: below
    std::vector<std::uint16_t> prefix;
    const bool indexed = (step.kind == AccessKind::kIndexProbe ||
                          step.kind == AccessKind::kIndexRange) &&
                         step.index.has_value() && IndexKeyFromOf(step) == nullptr &&
                         !step.key_set.has_value();
    if (indexed) {
        prefix.assign(step.index->key_cols.begin(),
                      step.index->key_cols.begin() + step.index->eq_prefix);
    } else if (step.kind != AccessKind::kScan || step.build.has_value() ||
               !OnlyBoundsOn(step, order.cols.front())) {
        return std::nullopt;
    } else if (const catalog::EmbeddedKeyColumns& key = access.schema.embedded_key;
               !key.empty() && order.cols.size() <= key.size() &&
               (!order.descending || order.cols.size() == key.size()) &&
               std::equal(order.cols.begin(), order.cols.end(), key.begin())) {
        // A bare walk already emits an embedded key's order (EB-S3, section
        // 5a): an index walked for it would read each row by a descent where
        // the walk reads them in place.
        return std::nullopt;
    }
    for (const std::uint16_t col : order.cols) {
        if (!OrderPreservingKey(access.schema.columns[col])) return std::nullopt;
    }
    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        if (ix.building) continue;
        if (!only.empty() && !SameName(ix.name, only)) continue;
        const std::size_t eq = prefix.size();
        if (ix.nkeys != eq + order.cols.size()) continue;
        const auto keys = ix.keys();
        if (!std::is_permutation(keys.begin(), keys.begin() + eq, prefix.begin())) continue;
        if (!std::equal(order.cols.begin(), order.cols.end(), keys.begin() + eq)) continue;
        // An open or strict end seeds the walk, but never moves a step the
        // ladder put on an index range with no prefix to another index: that
        // range is the narrower entry the statement wrote (EB-S1).
        const bool other_range = indexed && eq == 0 && ix.index_oid != step.index->index_oid;
        if (auto choice = IndexChoiceOver(access, step, 0, ix, /*with_list=*/false, -1,
                                          other_range ? BoundEnds::kInclusive : BoundEnds::kOpen);
            choice.has_value()) {
            if (choice->probe.eq_prefix == eq) return std::move(choice->probe);
            continue;  // an order column bound by equality too: the sort is cheap
        }
        if (!indexed && step.residual.empty()) return ProbeOverIndex(ix);  // the whole index
    }
    return std::nullopt;
}

// Whether the index `step` enters is unique.
bool UniqueIndexOf(const catalog::TableAccess& access, const Step& step) {
    return std::any_of(access.indexes.begin(), access.indexes.end(),
                       [&](const catalog::TableAccess::IndexRef& ix) {
                           return ix.index_oid == step.index->index_oid && ix.unique;
                       });
}

// **Whether the ladder's probe pins its index whole** (PLAN-AA-001): a plain
// index probe whose equalities pin every key column of its index - no range,
// no key set, no correlated key, not a unique index (one row, a lookup's
// work). The entries such a probe admits sort by tuple key (IX4b),
// so the probe walked in entry order is the order of `ORDER BY <tuple key>`
// and the `LIMIT` stops it. A string key column truncated by IX6 interleaves
// other values' entries, each still in tuple key order, and the residual
// drops them (H3). The ladder already took the lowest oid among the indexes
// whose key columns are exactly the equality set (R3), and the walk keeps
// its probe, so nothing it chose is displaced (R4).
bool PinsItsIndexWhole(const catalog::TableAccess& access, const Step& step) {
    if (step.kind != AccessKind::kIndexProbe || !step.index.has_value() || step.index->ranged ||
        IndexKeyFromOf(step) != nullptr || step.key_set.has_value() ||
        step.index->eq_prefix != step.index->key_cols.size()) {
        return false;
    }
    return !UniqueIndexOf(access, step);
}

// **Whether a sub-chain that stops at a row reads its driving step as a
// stream** (PLAN-AG-001, `EmitOrder::kIndexKeyStream`): any index probe or
// range, correlated or not, since no order leaves a sub-chain. Not a value
// list's, which is one walk a value; nor a probe that names one row - a unique
// index pinned whole - which the collection reads as cheaply.
bool StreamsInASubChain(const catalog::TableAccess& access, const Step& step) {
    if ((step.kind != AccessKind::kIndexProbe && step.kind != AccessKind::kIndexRange) ||
        !step.index.has_value() || step.key_set.has_value()) {
        return false;
    }
    if (step.index->ranged || step.index->eq_prefix != step.index->key_cols.size()) return true;
    return !UniqueIndexOf(access, step);
}

// **Which Cabins a step's Cabin ranks may take** (CX-S3b, CX-Q6 (a)). A
// Cabin the cabin optimizer made - `auto` origin, one the engine creates
// and drops on its own judgement - is no input to a plan unless an
// administrator's plan names it: under no pin, and under `CABIN` unnamed,
// every rank reads the relation as though that Cabin were not there, so
// switching the controller on moves no step's arm. A pin that names a
// column (`CABIN (<column>)`) admits the column Cabin on it, whoever made
// it, and nothing else - which is also what makes the pin's met-check the
// class's: the one Cabin arm the ranks can take under it is the named one.
//
// Catalog state and the pin alone, as every rank is: the origin is a
// `sys.cabins` byte on the relation's cache entry.
struct CabinGate {
    // The column a pin names. 0: none named - the tuple key carries no
    // Cabin (cabin.md §2), so no pin can name position 0.
    std::uint16_t named = 0;
    // A named column the relation does not have, or the tuple key: nothing
    // is admitted, and the pin's met-check refuses the variant.
    static constexpr std::uint16_t kNoSuchColumn = 0xFFFF;

    // The gate `pin` sets on a step over `access`.
    static CabinGate For(const ArmPin& pin, const catalog::TableAccess& access) {
        CabinGate gate;
        if (pin.arm != ArmPin::Arm::kCabin || pin.name.empty()) return gate;
        gate.named = kNoSuchColumn;
        const auto column = access.schema.FindColumn(pin.name, 0);
        if (column.ok() && column.value() != nullptr && column.value()->pos != 0) {
            gate.named = static_cast<std::uint16_t>(column.value()->pos);
        }
        return gate;
    }

    // The column Cabin on `col_pos` this step may take, or the empty ref.
    catalog::TableAccess::CabinRef On(const catalog::TableAccess& access,
                                      std::uint16_t col_pos) const noexcept {
        const catalog::TableAccess::CabinRef cabin = access.CabinOn(col_pos);
        if (named != 0) return col_pos == named ? cabin : catalog::TableAccess::CabinRef{};
        return cabin.origin == catalog::kCabinOriginAuto ? catalog::TableAccess::CabinRef{}
                                                         : cabin;
    }
    // Whether this step may take an expression or predicate Cabin: never
    // under a pin naming a column, and never a controller-made one.
    bool Admits(const catalog::TableAccess::ExprCabinRef& ref) const noexcept {
        return named == 0 && ref.origin != catalog::kCabinOriginAuto;
    }
};

// A column Cabin's probe, less what it is keyed by.
CabinProbe ColumnProbeFor(const catalog::TableAccess::CabinRef& cabin, std::uint16_t col_pos) {
    CabinProbe probe;
    probe.cabin_id = cabin.id;
    probe.col_pos = col_pos;
    probe.declared = cabin.origin == catalog::kCabinOriginUser;
    probe.managed = cabin.origin == catalog::kCabinOriginAuto;
    return probe;
}

// The Cabin set this step's boolean conjuncts name, if any (CU; `KeySet`):
// the first value list on one non-tuple-key column that carries a column
// Cabin. Its items are the list's leaves in written order, one per distinct
// Cabin key - the first leaf naming it - less its NULLs, which equal no
// row; the runner makes each value's key again and serves the union
// (`RunCabinSetStep`). A list holding a value the Cabin cannot key is no
// set: that value may still match a row, and only a walk would find it.
struct CabinSetChoice {
    CabinProbe probe;
    KeySet set;
};
std::optional<CabinSetChoice> CabinSetOf(const catalog::TableAccess& access, const Step& step,
                                         std::uint16_t slot, const CabinGate& gate) {
    for (std::size_t c = 0; c < step.bool_residual.size(); ++c) {
        const BoolPredicate& pred = step.bool_residual[c];
        if (pred.op != BoolPredicate::Op::kOr || pred.children.empty() ||
            pred.children.front().op != BoolPredicate::Op::kCompare) {
            continue;
        }
        const ColumnRef& column = pred.children.front().compare.lhs;
        if (!IsOwnColumn(column, slot) || IsTupleKey(column)) continue;
        if (ListConjunctOn(step, slot, column.col_pos, c) != static_cast<std::uint32_t>(c)) continue;
        const catalog::TableAccess::CabinRef cabin = gate.On(access, column.col_pos);
        if (cabin.id == 0) continue;

        CabinSetChoice choice;
        choice.probe = ColumnProbeFor(cabin, column.col_pos);
        choice.set.conjunct = static_cast<std::uint32_t>(c);
        choice.set.col_pos = column.col_pos;
        std::unordered_set<stats::CabinKey, stats::CabinKeyHash> distinct;
        bool keyable = true;
        for (std::size_t leaf = 0; leaf < pred.children.size() && keyable; ++leaf) {
            const parser::AstValue& value = pred.children[leaf].compare.rhs.literal;
            if (value.type == parser::ValueType::kNull) continue;
            auto key = stats::MakeCabinKey(cabin.id, value);
            keyable = key.has_value();
            if (keyable && distinct.insert(std::move(*key)).second) {
                choice.set.items.push_back({0, static_cast<std::uint32_t>(leaf)});
            }
        }
        if (!keyable || choice.set.items.empty()) continue;
        return choice;
    }
    return std::nullopt;
}

// The correlated index probe (docs/spec/index.md §8a), or nullopt: an index
// whose **leading** key column is bound by equality to a column of an
// *earlier* step or an enclosing chain - a join key - so the descent is
// keyed per outer row instead of the relation being walked per outer row:
// an index-served inner join side.
//
// Reached only after `IndexProbeOf` declined, so a literal equality that
// can be encoded at compile time always wins over a deferred one - it
// serves the same descent without the per-row encode. Selection is the
// first index in oid order whose leading column has such an equality,
// taking the first qualifying conjunct in residual order: no score, since
// `eq_prefix` is always exactly 1 here (a deeper prefix would mix deferred
// and literal encoding; out of scope by decision, not omission).
//
// Two guards, each a correctness statement:
//  - **Identical (type_val, len) descriptors** between the outer column and
//    the index key column, for equality propagation's reason read in the
//    other direction: the executor encodes the outer row's decoded value
//    into this column's key format, and only an identical descriptor makes
//    that encoding the one the index was built from.
//  - **The other side must be available before this step runs** (an earlier
//    slot, or `up > 0` - an enclosing chain's row is bound before this
//    chain opens). A reference to this step or a later one has no value
//    when the descent happens; same rule as the tuple-key-probe arm.
// A correlated index probe: the probe, and its prefix's correlated columns
// (`Step::boxed`).
struct CorrelatedIndexProbe {
    IndexProbe probe;
    std::vector<IndexKeyFrom> from;
};

std::optional<CorrelatedIndexProbe> CorrelatedIndexProbeOf(const Scope& scope,
                                                 const catalog::TableAccess& access,
                                                 const Step& step, std::uint16_t slot,
                                                 std::string_view only = {}) {
    if (access.indexes.empty() || !HasCorrelatedEquality(step, slot)) return std::nullopt;

    // **Every prefix column an equality pins** (EB-S2): a key column is
    // pinned by a literal - encoded into the templates now, as a literal
    // probe's is - or by an earlier step's column of the same descriptor,
    // encoded per outer row (`IndexProbe::KeyFrom`), and the prefix stops at
    // the first column neither pins. A prefix with no correlated column is
    // the literal arm's. Of the indexes, the longest prefix, ties to the
    // lowest oid (`TableAccess::indexes` is in oid order): the literal
    // arm's own rule, so a join on every column of a composite key descends
    // by the whole key.
    std::optional<CorrelatedIndexProbe> best;
    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        if (ix.building || ix.nkeys == 0) continue;  // CI-R1
        if (!only.empty() && !SameName(ix.name, only)) continue;  // a plan's pin
        if (best.has_value() && ix.nkeys <= best->probe.eq_prefix) continue;
        IndexProbe probe = ProbeOverIndex(ix);
        std::vector<IndexKeyFrom> from;
        std::size_t at = 0;
        std::uint8_t eq = 0;
        for (; eq < ix.nkeys; ++eq) {
            const std::uint16_t col_pos = ix.keys()[eq];
            const catalog::SysColumnRow& col = access.schema.columns[col_pos];
            auto width = IndexKeyColumnWidth(col);
            if (!width.ok() || at + width.value() > ix.key_width) break;
            const auto source = EqualitySourceOn(scope, access, step, slot, col_pos);
            if (!source.has_value()) break;
            if (source->kind == OperandKind::kColumn) {
                from.push_back({eq, source->column});
            } else {
                if (!EncodeIndexKeyColumn(col, source->literal,
                                          std::span<std::byte>(probe.low).subspan(at, width.value()))
                         .ok()) {
                    break;
                }
                std::memcpy(probe.high.data() + at, probe.low.data() + at, width.value());
            }
            at += width.value();
        }
        if (from.empty()) continue;
        if (best.has_value() && eq <= best->probe.eq_prefix) continue;
        probe.eq_prefix = eq;
        best = CorrelatedIndexProbe{std::move(probe), std::move(from)};
    }
    return best;
}

// The Cabin this step can probe, or nullopt.
//
// The shape is exactly `HasUnindexedEqualityFilter`'s - an own-relation,
// non-tuple-key equality against a literal - and that is the point: a cabined
// column's equality *is* the filter scan, and the Cabin is the reason it
// need not be one.
//
// **Catalog state only.** `TableAccess::CabinOn` reads a DDL fact carried on
// the relation's cache entry (schema.hpp), so this asks no question about
// the data and the plan stays `f(shape, catalog)`. Whether the *value* has
// been observed is runtime state and belongs to the executor's branch, not
// to the kind.
//
// The **first** such equality wins when a statement filters two cabined
// columns. Deterministic and written-order, like everything else here: it
// is not an optimizer choosing the more selective one, because choosing
// would need statistics the compiler does not consult and would make the
// same statement compile differently as the data changed - which is exactly
// what a recorded pattern must not do.
std::optional<CabinProbe> CabinProbeOf(const catalog::TableAccess& access, const Step& step,
                                       std::uint16_t slot, const CabinGate& gate) {
    for (const StepPredicate& pred : step.residual) {
        if (pred.op != parser::CompareOp::kEq) continue;
        if (pred.rhs.kind != OperandKind::kLiteral) continue;
        if (!IsOwnColumn(pred.lhs, slot) || IsTupleKey(pred.lhs)) continue;

        const catalog::TableAccess::CabinRef cabin = gate.On(access, pred.lhs.col_pos);
        if (cabin.id == 0) continue;

        // A `$param` never probes a Cabin. Unreachable for
        // EqualityOnColumn's reason and kept for it, though the exposure
        // here is smaller: `MakeCabinKey` already refuses the kind, so this
        // guard saves the walk rather than the answer.
        if (pred.rhs.literal.type == parser::ValueType::kParam) continue;

        CabinProbe probe = ColumnProbeFor(cabin, pred.lhs.col_pos);
        probe.value = pred.rhs.literal;
        return probe;
    }
    return std::nullopt;
}

// A function conjunct's call as a Cabin term, when every argument is this
// step's own column - never a correlated or another relation's. A call with a
// constant is no term: one made of its columns would be another call
// `[quiet-wrong]`.
std::optional<CabinTerm> OwnCallTerm(const FunctionTerm& call, std::uint16_t slot) {
    if (call.constant != nullptr) return std::nullopt;
    CabinTerm term;
    term.fn = call.fn;
    for (const ColumnRef& arg : call.args) {
        if (!IsOwnColumn(arg, slot)) return std::nullopt;
        term.args.push_back(arg.col_pos);
    }
    return term;
}

CabinProbe ProbeFor(const catalog::TableAccess::ExprCabinRef& ref, parser::AstValue value) {
    CabinProbe probe;
    probe.cabin_id = ref.id;
    probe.col_pos = ref.f->inputs.front();
    probe.value = std::move(value);
    probe.f = ref.f;
    probe.declared = ref.origin == catalog::kCabinOriginUser;
    probe.managed = ref.origin == catalog::kCabinOriginAuto;
    return probe;
}

bool AnyShaped(const catalog::TableAccess& access, std::uint8_t shape) {
    return std::any_of(access.expr_cabins.begin(), access.expr_cabins.end(),
                       [shape](const auto& ref) { return ref.shape == shape && ref.f != nullptr; });
}

// The expression Cabin probe (AQ-R5), or nullopt: a function conjunct
// `F(cols) = literal` over this step's own columns whose `F` is an
// expression Cabin's - **confirmed by its canonical text** (AQ-R2), the
// identity `CREATE CABIN` refused a duplicate of, never by a hash. Reached
// after the column Cabin's arm, at its rank. The conjunct stays in
// `fn_residual`: the probe is a hint on top of it, as every probe is on top
// of its residual, so a served row is re-checked and a step downgraded to a
// walk answers the same.
//
// Never a key, a bound, an index or join key, or a `BuildKey`: this arm
// reads `fn_residual` and writes nothing but `Step::cabin`. The correlated
// form (§4a) is not extended to `F`.
std::optional<CabinProbe> ExprCabinProbeOf(const catalog::TableAccess& access, const Step& step,
                                           std::uint16_t slot, const CabinGate& gate) {
    if (!AnyShaped(access, catalog::kCabinShapeExpression)) return std::nullopt;
    for (const FunctionPredicate& pred : step.fn_residual) {
        if (pred.op != parser::CompareOp::kEq || !pred.lhs.call.has_value()) continue;
        if (pred.rhs.call.has_value() || pred.rhs.plain.kind != OperandKind::kLiteral) continue;
        const std::optional<CabinTerm> term = OwnCallTerm(*pred.lhs.call, slot);
        if (!term.has_value()) continue;
        const std::string text = CabinTermText(*term);
        for (const catalog::TableAccess::ExprCabinRef& ref : access.expr_cabins) {
            if (ref.shape == catalog::kCabinShapeExpression && ref.f != nullptr &&
                ref.f->text == text && gate.Admits(ref)) {
                return ProbeFor(ref, pred.rhs.plain.literal);
            }
        }
    }
    return std::nullopt;
}

// The predicate Cabin probe (AQ-R6, `[quiet-wrong]`), or nullopt: a Cabin
// `p = (c1 AND c2 ...)` serves a step when **every** `ci` equals one of the
// step's own **lowered** conjuncts - a plain comparison with a literal or an
// `IS [NOT] NULL` in `residual`, an immutable call's in `fn_residual` - by
// canonical text: same column positions, same operator, same coerced
// literal. Nothing is normalised beyond the lowering every conjunct already
// gets (no `<` against `>`, no `>= 1001` against `> 1000`); a statement's
// `BETWEEN` lowers exactly to its two bounds, which are therefore its
// conjuncts (AQ-Q15). So the match errs toward the walk: a wrong match
// serves `E(true)` to a statement whose WHERE does not imply `p` and loses
// every row passing it and failing `p`. Every conjunct, `p`'s included,
// stays where it is and re-checks the served rows. After the expression
// arm, at the column Cabin's rank.
std::optional<CabinProbe> PredicateCabinProbeOf(const catalog::TableAccess& access,
                                                const Step& step, std::uint16_t slot,
                                                const CabinGate& gate) {
    if (!AnyShaped(access, catalog::kCabinShapePredicate)) return std::nullopt;
    std::vector<std::string> own;
    for (const StepPredicate& pred : step.residual) {
        if (!IsOwnColumn(pred.lhs, slot)) continue;
        if (TakesLiteral(pred.op) && pred.rhs.kind != OperandKind::kLiteral) continue;
        if (!SteersAccess(step, slot, pred)) continue;
        CabinConjunct c;
        c.term.args.push_back(pred.lhs.col_pos);
        c.op = pred.op;
        c.literal = pred.rhs.literal;
        own.push_back(CabinConjunctText(c));
    }
    for (const FunctionPredicate& pred : step.fn_residual) {
        if (!pred.lhs.call.has_value() || pred.rhs.call.has_value()) continue;
        if (TakesLiteral(pred.op) && pred.rhs.plain.kind != OperandKind::kLiteral) continue;
        std::optional<CabinTerm> term = OwnCallTerm(*pred.lhs.call, slot);
        if (!term.has_value()) continue;
        CabinConjunct c;
        c.term = std::move(*term);
        c.op = pred.op;
        c.literal = pred.rhs.plain.literal;
        own.push_back(CabinConjunctText(c));
    }
    if (own.empty()) return std::nullopt;
    std::sort(own.begin(), own.end());

    for (const catalog::TableAccess::ExprCabinRef& ref : access.expr_cabins) {
        if (ref.shape != catalog::kCabinShapePredicate || ref.f == nullptr ||
            !gate.Admits(ref)) {
            continue;
        }
        const bool implied = std::all_of(
            ref.f->conjuncts.begin(), ref.f->conjuncts.end(), [&](const CabinConjunct& c) {
                return std::binary_search(own.begin(), own.end(), CabinConjunctText(c));
            });
        if (implied) return ProbeFor(ref, PredicateKey());
    }
    return std::nullopt;
}

// The cover probe (AQ-R8), or nullopt: a step whose residual bounds a column
// `x` on both sides - `>=`/`>` and `<=`/`<` against literals, a `BETWEEN`'s two
// halves, or an equality, which is both - where `x` is the one argument of an
// expression Cabin whose function declares a cover. The tightest bound on each
// side is taken; any pair would do, since every bound is a conjunct and the
// cover of any pair is a superset of the rows passing them all. The bounds
// stay in the residual and trim the cover's surplus.
std::optional<CabinProbe> CoverCabinProbeOf(const catalog::TableAccess& access, const Step& step,
                                            std::uint16_t slot, const CabinGate& gate) {
    if (!AnyShaped(access, catalog::kCabinShapeExpression)) return std::nullopt;
    for (const catalog::TableAccess::ExprCabinRef& ref : access.expr_cabins) {
        if (ref.shape != catalog::kCabinShapeExpression || ref.f == nullptr ||
            !gate.Admits(ref)) {
            continue;
        }
        const CabinTerm& term = ref.f->expr;
        if (term.fn->cover == nullptr || term.args.size() != 1) continue;
        std::optional<std::int64_t> low;
        std::optional<std::int64_t> high;
        for (const StepPredicate& pred : step.residual) {
            if (!IsOwnColumn(pred.lhs, slot) || pred.lhs.col_pos != term.args.front()) continue;
            if (pred.rhs.kind != OperandKind::kLiteral ||
                pred.rhs.literal.type != parser::ValueType::kInt ||
                !SteersAccess(step, slot, pred)) {
                continue;
            }
            const std::int64_t v = pred.rhs.literal.int_val;
            const bool lower = pred.op == parser::CompareOp::kGte ||
                               pred.op == parser::CompareOp::kGt ||
                               pred.op == parser::CompareOp::kEq;
            const bool upper = pred.op == parser::CompareOp::kLte ||
                               pred.op == parser::CompareOp::kLt ||
                               pred.op == parser::CompareOp::kEq;
            if (lower) low = low.has_value() ? std::max(*low, v) : v;
            if (upper) high = high.has_value() ? std::min(*high, v) : v;
        }
        if (!low.has_value() || !high.has_value() || *low > *high) continue;
        std::int64_t first = 0;
        std::int64_t last = 0;
        term.fn->cover(*low, *high, first, last);
        if (first > last) continue;
        CabinProbe probe = ProbeFor(ref, parser::AstValue{});
        probe.cover = std::make_pair(first, last);
        return probe;
    }
    return std::nullopt;
}

// The correlated cabin probe (docs/spec/cabin.md §4a), or nullopt: a
// cabined column bound by equality to an earlier step's or an enclosing
// chain's column - the join shape, IX17's selection one trust class over.
// Reached only after the literal form declined; first qualifying conjunct
// in residual order; both ON orientations, the tuple key excluded on either side
// (the tuple key arm already served it better). The identical-descriptor guard is
// what makes the frame value the form the set was keyed on: the write hook
// observes values coerced to the cabin column's type, so only a column of
// the same (type_val, len) produces byte-identical keys.
//
// This is the one *banked* structure a **heap** relation's join column can
// carry at all - IX3 refuses it an index - which is the shape this arm
// exists for. Since JB1 the same shape without a Cabin takes the build
// annotation one arm later (a per-statement map, not a banked structure);
// ladder order is the economics, join-inner-build.md §5: a converged
// serve beats any per-statement rebuild. Since DQ the probe carries that
// annotation too, as its miss's fallback (§5a).
std::optional<CabinProbe> CorrelatedCabinProbeOf(const Scope& scope,
                                                 const catalog::TableAccess& access,
                                                 const Step& step, std::uint16_t slot,
                                                 const CabinGate& gate) {
    for (const StepPredicate& pred : step.residual) {
        auto eq = CorrelatedEqualityOf(pred, slot);
        // The tuple key exclusion is this arm's own: an index's leading column can
        // never be the tuple key (CREATE INDEX refuses it), but a join written on
        // the tuple key reaches here and is already served better by the tuple key arm.
        if (!eq.has_value() || IsTupleKey(eq->own)) continue;

        const catalog::TableAccess::CabinRef cabin = gate.On(access, eq->own.col_pos);
        if (cabin.id == 0) continue;
        if (!SameDescriptor(access.schema.columns[eq->own.col_pos], ColumnAt(scope, eq->other))) {
            continue;
        }

        CabinProbe probe = ColumnProbeFor(cabin, eq->own.col_pos);
        probe.key_from = eq->other;
        return probe;
    }
    return std::nullopt;
}

// The literal index arm's choice for a step: `IndexProbeOf`, reading value
// lists **only where no join key could enter a structure of the step**
// (CU-Q13). A set is asked once per outer row, walking every entry of
// every listed value each time, where the correlated index or Cabin probe
// the step had before lists were read asks for one join key's rows; so
// where either correlated arm stands, the step is compiled as though the
// list were any other filter, and takes whatever it took then.
//
// `cabin` is the Cabins a plan's pin leaves the step (CX-S3a, CX-S3b), null
// where it leaves none: a correlated Cabin probe the pin rules out - or
// over a Cabin the gate does not admit - is not one the step would have
// taken, so it does not stand in a list's way.
std::optional<IndexChoice> LiteralIndexChoiceOf(const Scope& scope,
                                                const catalog::TableAccess& access,
                                                const Step& step, std::uint16_t slot,
                                                std::string_view only, const CabinGate* cabin) {
    auto choice = IndexProbeOf(access, step, slot, /*with_lists=*/true, only);
    if (!choice.has_value()) return choice;
    const auto correlated = CorrelatedIndexProbeOf(scope, access, step, slot, only);
    if (choice->set.has_value() &&
        (correlated.has_value() ||
         (cabin != nullptr &&
          CorrelatedCabinProbeOf(scope, access, step, slot, *cabin).has_value()))) {
        choice = IndexProbeOf(access, step, slot, /*with_lists=*/false, only);
        if (!choice.has_value()) return choice;
    }
    // A correlated probe whose prefix is longer - a literal and a join key
    // together, say - is the better entry to the same class (EB-S2): the
    // literal one would descend by its shorter prefix and filter the run
    // for every outer row. Declined here, it is taken by the correlated arm
    // just below.
    if (correlated.has_value() && correlated->probe.eq_prefix > choice->probe.eq_prefix) {
        return std::nullopt;
    }
    return choice;
}

// Whether `pred` reads the step's own row alone, and so has one answer for
// every outer row: what a build's map may be bucketed under `[quiet-wrong]`.
bool ReadsItsOwnRowAlone(const StepPredicate& pred, std::uint16_t slot) {
    return IsOwnColumn(pred.lhs, slot) &&
           (pred.rhs.kind != OperandKind::kColumn || IsOwnColumn(pred.rhs.column, slot));
}

// The walked-join annotation (docs/spec/join-inner-build.md §5, workplan
// JB1), or nullopt. Still `f(shape, catalog)` - the residual and two schema
// descriptors are all it reads - and declining is never a wrong answer,
// only a forgone build.
//
// **One rule: exactly one conjunct may read a column that is not this
// step's own, and it is the key** - a non-tuple-key correlated equality of
// one descriptor. The map buckets the rows passing every other conjunct
// once, against the first outer row, so each of those must answer the same
// for every outer row: one reading an earlier step's or the enclosing row's
// column would be judged for the first outer row alone, and every later
// probe would miss the rows it admits for theirs (spec §8). The rule also
// declines a multi-column join key (CB12's scope rule) and a
// mixed-descriptor equality. **A tuple key equality is declined here, and
// that decline is load-bearing**: with no pin it became kProbe in the kind
// pass, but under a plan's pin that takes the tuple key class away (`SCAN`,
// `NOT TUPLE_KEY`, `BUILD ON`; CX-S3a, CX-S5) it reaches this arm, and the
// map is never keyed on a tuple key - so a join entered by the inner
// relation's tuple key cannot meet `BUILD ON`.
// The kFilterScan, CompileWhere and scalar-sub-chain declines are the call
// site's - they gate whether this arm runs at all.
std::optional<BuildKey> BuildKeyOf(const Scope& scope, const catalog::TableAccess& access,
                                   const Step& step, std::uint16_t slot) {
    // Nothing bounds a statement's conjunct count - the parser's WHERE loop
    // appends while `AND` follows and stops at no cap - so a position past
    // the field's width is expressible. A truncated `residual_pos` would name
    // a *different* conjunct and partition the residual around the wrong
    // one, so the arm declines rather than narrowing.
    constexpr std::size_t kMaxResidualPos = 0xFFFF;  // BuildKey::residual_pos is uint16_t
    std::optional<BuildKey> out;
    for (std::size_t i = 0; i < step.residual.size(); ++i) {
        const StepPredicate& pred = step.residual[i];
        if (ReadsItsOwnRowAlone(pred, slot)) continue;
        const auto eq = CorrelatedEqualityOf(pred, slot);
        if (out.has_value() || !eq.has_value() || IsTupleKey(eq->own) || i > kMaxResidualPos ||
            !SameDescriptor(access.schema.columns[eq->own.col_pos], ColumnAt(scope, eq->other))) {
            return std::nullopt;
        }
        BuildKey key;
        key.col_pos = eq->own.col_pos;
        key.key_from = eq->other;
        key.residual_pos = static_cast<std::uint16_t>(i);
        out = key;
    }
    return out;
}

// The build annotation a step takes, or nullopt - **the one rule**, asked
// by the walked join's arm and by the correlated Cabin probe as its miss's
// fallback (DQ, spec §5a), so the two cannot drift. The block admits builds
// (`inner_build`: a SELECT's chain, no `CompileWhere`, no scalar
// sub-chain); the plan's pin does not say `BUILD OFF` (CX-S5); the step
// carries no function or boolean conjunct (AP-S4, BU-S1) - the map holds the
// rows passing the *non-correlated* conjuncts, and neither kind is split
// into the two, so one reading an outer row's column would bucket the first
// outer row's answer; no literal equality makes it a filter scan, declined
// by decision (spec §8, DQ-Q12); and `BuildKeyOf` finds its key.
std::optional<BuildKey> BuildAnnotationOf(bool inner_build, const ArmPin& pin, const Scope& scope,
                                          const catalog::TableAccess& access, const Step& step,
                                          std::uint16_t slot) {
    if (!inner_build || pin.build == ArmPin::Build::kOff || !step.fn_residual.empty() ||
        !step.bool_residual.empty() || HasUnindexedEqualityFilter(access, step, slot)) {
        return std::nullopt;
    }
    return BuildKeyOf(scope, access, step, slot);
}

// The columns a step's access is keyed or filtered on, ascending and
// deduplicated. This is the statistics key (stats/access_stats.hpp).
std::vector<std::uint16_t> AccessColumnsOf(const Step& step, std::uint16_t slot) {
    std::vector<std::uint16_t> out;
    const auto add_entered = [&out](const IndexProbe& index) {
        const auto pinned = std::min<std::size_t>(index.eq_prefix + (index.ranged ? 1 : 0),
                                                  index.key_cols.size());
        // Not the leading column of an index entered without it.
        out.insert(out.end(), index.key_cols.begin() + (index.skip_width != 0 ? 1 : 0),
                   index.key_cols.begin() + static_cast<std::ptrdiff_t>(pinned));
    };
    switch (step.kind) {
        case AccessKind::kLookup:
        case AccessKind::kProbe:
        case AccessKind::kRange:
            // All three address the relation by its tuple key and nothing else.
            out.push_back(0);
            return out;
        case AccessKind::kIndexProbe:
        case AccessKind::kIndexRange:
            // The key columns the index was entered by, and only those. The
            // rest of the index's key is not what the statement addressed
            // it on, and the residual's other columns are residual whatever
            // the kind - reporting them would merge this shape with the
            // filter scan below and lose the distinction the statistics
            // exist to draw.
            if (step.index.has_value()) add_entered(*step.index);
            break;
        case AccessKind::kCabinProbe:
            // The cabined column alone, not every filtered column: the
            // access was assigned *for* that one, and the rest are residual
            // whatever the kind. Reporting them all would merge this shape
            // with the filter scan below and lose the distinction the
            // statistics exist to draw. **An expression Cabin's probe reports
            // none** (AQ-Q14): the statistics are keyed by column, `F` is not
            // one, and filing `DATE(ts) = d` under `ts` would merge it with a
            // column Cabin on `ts`.
            if (step.cabin.has_value() && step.cabin->f == nullptr) {
                out.push_back(step.cabin->col_pos);
            }
            return out;
        case AccessKind::kFilterScan:
            for (const StepPredicate& pred : step.residual) {
                if (pred.op != parser::CompareOp::kEq) continue;
                if (pred.rhs.kind != OperandKind::kLiteral) continue;
                if (!IsOwnColumn(pred.lhs, slot) || IsTupleKey(pred.lhs)) continue;
                out.push_back(pred.lhs.col_pos);
            }
            break;
        case AccessKind::kScan:
            // Nothing steered it. A bare walk is one shape however many
            // non-equality conjuncts it happens to carry.
            return out;
        case AccessKind::kIndexUnion:
            // Every column a branch was entered by.
            for (const UnionBranch& branch : UnionBranchesOf(step)) {
                if (!branch.keys.empty() || branch.range.has_value()) out.push_back(0);
                if (branch.index.has_value()) add_entered(*branch.index);
            }
            break;
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// True if any reference inside a compiled sub-chain points outward. This
// is the whole of correlation analysis: structural, not heuristic, so the
// same statement classifies the same way on every execution - which is
// what lets a trail be recorded against the decision.
bool ReferencesAnOuterChain(const std::vector<Step>& steps);

bool OperandEscapes(const Operand& operand) {
    return operand.kind == OperandKind::kColumn && operand.column.up > 0;
}

bool SubChainEscapes(const SubChain& sub) {
    // `lhs` belongs to the enclosing chain by construction (it is the
    // outer column being tested), so it is not what makes the sub-chain
    // correlated - only a reference from *inside* pointing out is.
    return ReferencesAnOuterChain(sub.steps);
}

// The latest relation of an enclosing chain that a nested chain reaches
// into, expressed as that chain's rel_slot. `from_depth` is how many
// levels up the chain in question is: 1 while walking a direct child.
//
// A grandchild referring to the same chain carries a larger `up`, so the
// walk descends with from_depth + 1 rather than ignoring it - otherwise a
// correlated sub-sub-query would be placed a step too early, before the
// row it reads exists. The projected value is such a reference too, and no
// step holds it.
std::uint16_t DeepestReferenceIntoThisChain(const SubChain& sub, std::uint16_t from_depth) {
    std::uint16_t deepest = 0;
    auto consider = [&](const ColumnRef& ref) {
        if (ref.up == from_depth) deepest = std::max(deepest, ref.rel_slot);
    };
    if (sub.has_value) consider(sub.value);
    for (const Step& step : sub.steps) {
        for (const StepPredicate& pred : step.residual) {
            consider(pred.lhs);
            if (pred.rhs.kind == OperandKind::kColumn) consider(pred.rhs.column);
        }
        for (const FunctionPredicate& pred : step.fn_residual) ForEachColumn(pred, consider);
        for (const BoolPredicate& pred : step.bool_residual) ForEachColumn(pred, consider);
        if (step.key.has_value() && step.key->kind == OperandKind::kColumn) {
            consider(step.key->column);
        }
        for (const SubChain& nested : step.sub_chains) {
            if (nested.has_value) consider(nested.lhs);
            deepest = std::max(deepest,
                               DeepestReferenceIntoThisChain(
                                   nested, static_cast<std::uint16_t>(from_depth + 1)));
        }
    }
    return deepest;
}

bool ReferencesAnOuterChain(const std::vector<Step>& steps) {
    for (const Step& step : steps) {
        for (const StepPredicate& pred : step.residual) {
            if (pred.lhs.up > 0) return true;
            if (OperandEscapes(pred.rhs)) return true;
        }
        // A function argument reaching outward correlates the sub-chain as
        // surely as a predicate's column does; missing it would hoist the
        // sub-chain and run it once for every outer row.
        bool escapes = false;
        const auto escape = [&](const ColumnRef& ref) { escapes = escapes || ref.up > 0; };
        for (const FunctionPredicate& pred : step.fn_residual) ForEachColumn(pred, escape);
        for (const BoolPredicate& pred : step.bool_residual) ForEachColumn(pred, escape);
        if (escapes) return true;
        if (step.key.has_value() && OperandEscapes(*step.key)) return true;
        for (const SubChain& sub : step.sub_chains) {
            // A grandchild's reference to *this* level shows up as up==1
            // inside it; anything deeper escapes past us too.
            if (SubChainEscapes(sub)) return true;
            // Its tested column is written in this block's scope, so an
            // `up` above 0 is a reference past this block. `SubChainEscapes`
            // leaves it out for the sub-chain's *own* parent, which is the
            // wrong scope for this question. Its projected column is written
            // one block further in, so there an `up` of 1 is this block's.
            if (sub.has_value && (sub.lhs.up > 0 || sub.value.up > 1)) return true;
        }
    }
    return false;
}

// Compiles one query block. `parent` is the enclosing scope, or nullptr at
// the top level; `next_step_id` is the statement-wide counter every block
// shares, so a step_id is unambiguous without parent linkage.
// Whether any sub-chain exists anywhere in `chain`.
//
// A correlated sub-chain reads outward through the frame stack, and from
// out here those references are invisible - they live inside the sub-chain's
// own steps with `up > 0`. Rather than map them back, a chain containing one
// gives every step `kAllColumns` and keeps every answer. Conservative, and
// the shape AP01 is aimed at (a fold over a walk) carries no sub-chain.
bool HasAnySubChain(const StepChain& chain) {
    if (!chain.hoisted.empty()) return true;
    for (const Step& step : chain.steps) {
        if (!step.sub_chains.empty()) return true;
    }
    return false;
}

// Every column of step `index`'s relation that anything reads (AP01).
//
// Walks the **whole chain**, not this step's residual: a join predicate
// attached to a later step reads an earlier step's columns out of the frame,
// and so does a probe key. Missing one leaves a slot holding the previous
// row's value, which is a wrong answer rather than a crash - so when in
// doubt this answers kAllColumns.
std::uint64_t ReadColumnsOf(const StepChain& chain, const Step& step, std::uint16_t index) {
    std::uint64_t mask = 0;
    bool all = false;
    auto note = [&](const ColumnRef& ref) {
        if (all || ref.up != 0 || ref.rel_slot != index) return;
        if (ref.col_pos >= 64) {
            all = true;
            return;
        }
        mask |= std::uint64_t{1} << ref.col_pos;
    };

    for (const Step& other : chain.steps) {
        for (const StepPredicate& pred : other.residual) {
            note(pred.lhs);
            if (pred.rhs.kind == OperandKind::kColumn) note(pred.rhs.column);
        }
        for (const FunctionPredicate& pred : other.fn_residual) ForEachColumn(pred, note);
        for (const BoolPredicate& pred : other.bool_residual) ForEachColumn(pred, note);
        if (other.key.has_value() && other.key->kind == OperandKind::kColumn) {
            note(other.key->column);
        }
    }

    // The sink. `SELECT *` emits every column of the step it projects, and
    // an aggregated chain reads its items and its grouping keys.
    if (chain.star()) {
        if (index == 0) all = true;
    } else {
        for (const ColumnRef& ref : chain.projection) note(ref);
    }
    if (chain.aggregate.has_value()) {
        for (const AggregateItem& item : chain.aggregate->items) {
            if (!item.star_arg) note(item.ref);
        }
        for (const ColumnRef& key : chain.aggregate->group_keys) note(key);
    }
    // A sort key has to be decoded to be compared, and it need not be
    // projected: `SELECT a FROM t ORDER BY b` orders by a column the client
    // never sees. `note` files each key against its own step, so a join
    // ordered by the inner relation's column decodes it there and not on
    // the driving one.
    for (const SortKey& key : chain.sort_keys) note(key.ref);
    // What a computed value reads, whichever of the two lists names it: its own
    // reference is no step's, and `note` passes it by.
    for (const StepChain::Computed& value : chain.computed) {
        for (const ColumnRef& ref : value.call.args) note(ref);
    }

    // The trail records the Keystone tuple key of every row a replayable step
    // accepts, and reads it from the frame rather than looking it up. The
    // *kind* is a compile-time fact, so this costs a column only on the
    // steps that can record one.
    if (IsTrailReplayable(step)) {
        mask |= 1;  // column 0 is the tuple key (invariant 11)
    }

    // A Cabin's miss walk records the key column and the tuple key. At execute
    // time the walk decodes `filter_columns` per row, plus the tuple key for a
    // row whose key matches (step_vm.cpp), and naming both here keeps the
    // survivors' remaining-columns decode honest about what was already read.
    // An expression Cabin's walk reads every input of `F` (AQ-R5).
    if (step.cabin.has_value()) {
        const auto note = [&mask](std::uint16_t pos) {
            if (pos < 64) mask |= std::uint64_t{1} << pos;
        };
        if (step.cabin->f != nullptr) {
            for (const std::uint16_t pos : step.cabin->f->inputs) note(pos);
        } else {
            note(step.cabin->col_pos);
        }
        mask |= 1;
    }

    return all ? Step::kAllColumns : mask;
}

// The columns of step `index`'s own relation that its residual reads.
//
// Only `up == 0 && rel_slot == index` references count: a predicate reaching
// into an earlier step reads a value that step already put in the frame, and
// an outward reference belongs to an enclosing chain. Both are present when
// this row is filtered and neither costs this row a decode.
//
// A column past bit 63 answers kAllColumns - a relation that wide loses the
// optimization and keeps every answer, which is the right way round.
std::uint64_t FilterColumnsOf(const Step& step, std::uint16_t index) {
    std::uint64_t mask = 0;
    auto note = [&](const ColumnRef& ref) {
        if (ref.up != 0 || ref.rel_slot != index) return;
        if (ref.col_pos >= 64) {
            mask = Step::kAllColumns;
            return;
        }
        if (mask != Step::kAllColumns) mask |= std::uint64_t{1} << ref.col_pos;
    };
    for (const StepPredicate& pred : step.residual) {
        note(pred.lhs);
        if (pred.rhs.kind == OperandKind::kColumn) note(pred.rhs.column);
    }
    // A function conjunct is evaluated beside the residual, on the same
    // decode, so its arguments are what this row must have read too.
    for (const FunctionPredicate& pred : step.fn_residual) ForEachColumn(pred, note);
    for (const BoolPredicate& pred : step.bool_residual) ForEachColumn(pred, note);
    return mask;
}

// `inner_build`: whether steps of this block may take the walked-join
// annotation (workplan JB1). True from `Compile` down; false from
// `CompileWhere` down (v1 is SELECT-only - a DML statement's own writes
// between outer rows are exactly what would invalidate a map, spec §4) and
// from a scalar sub-chain down (conclusiveness needs `Exists` semantics,
// spec §6). Once off it stays off for everything nested, which is the
// conservative reading and costs only a forgone build.
StatusOr<StepChain> CompileBlock(catalog::Catalog& catalog, const parser::SelectStmt& stmt,
                                 const Scope* parent, std::uint32_t& next_step_id,
                                 std::uint32_t depth, const txn::ReadView* view,
                                 bool inner_build, PositionSink* declare,
                                 const StatementContext* context = nullptr,
                                 const PlanOptions* plan = nullptr,
                                 bool* clock_folded = nullptr);

// A predicate-position subquery lowered to its sub-chain (V15), for a flat
// conjunct and a boolean conjunct's leaf alike: compiled against a scope
// whose parent is `scope`, which is what turns an inner reference to an
// outer column into `up == 1` rather than a resolution failure, and
// classified. Where it runs is the caller's.
StatusOr<SubChain> LowerSubquery(catalog::Catalog& catalog, const Scope& scope,
                                 const parser::Condition& cond, std::uint32_t& next_step_id,
                                 std::uint32_t depth, const txn::ReadView* view,
                                 bool inner_build, PositionSink* declare) {
    SubChain sub;
    sub.kind = cond.kind;
    sub.op = cond.op;
    sub.at_most_one = cond.at_most_one;

    // The outer column being tested, for the forms that have one.
    // EXISTS and NOT EXISTS have nothing on their left.
    const bool tests_a_column = cond.kind != parser::PredicateKind::kExists &&
                                cond.kind != parser::PredicateKind::kNotExists;
    if (tests_a_column) {
        auto lhs = ResolveColumn(scope, cond.col);
        if (!lhs.ok()) return lhs.status();
        sub.lhs = lhs.value();
    }

    // A scalar sub-chain's steps never take the build annotation
    // (workplan JB1): its stopping walk has no `Exists` semantics for a
    // prefix map to be conclusive under (spec §6). Off stays off for
    // everything nested.
    const bool sub_inner_build =
        inner_build && cond.kind != parser::PredicateKind::kCompareSubquery;
    auto inner = CompileBlock(catalog, *cond.subquery, &scope, next_step_id, depth, view,
                              sub_inner_build, declare);
    if (!inner.ok()) return inner.status();
    sub.steps = std::move(inner.value().steps);
    // What the inner block hoisted travels with it: only the top-level
    // chain's list is run by the executor itself, so a block lowered to a
    // SubChain keeps the sub-chains it hoisted, or they never run.
    sub.hoisted = std::move(inner.value().hoisted);
    sub.reads_nothing = inner.value().reads_nothing;
    sub.empty = inner.value().empty;
    // The kinds that stop at a row: not `UPDATE ... FROM`'s, which reads for a
    // second one, nor a scalar's, which does too.
    const bool stops = cond.kind == parser::PredicateKind::kInSubquery ||
                       cond.kind == parser::PredicateKind::kNotInSubquery ||
                       cond.kind == parser::PredicateKind::kNotExists ||
                       (cond.kind == parser::PredicateKind::kExists && !cond.at_most_one);
    if (stops && !sub.steps.empty() && sub.steps[0].index.has_value()) {
        auto access = catalog.InitTableAccess(sub.steps[0].rel_oid);
        if (!access.ok()) return access.status();
        if (StreamsInASubChain(*access.value(), sub.steps[0])) {
            sub.steps[0].emit_order = EmitOrder::kIndexKeyStream;
        }
    }

    if (tests_a_column) {
        // IN and the scalar form read a value out of the sub-chain, so it
        // must project exactly one column. `*` over a relation with several
        // columns has no single value to mean, and picking the first would
        // make the answer depend on schema order.
        if (inner.value().projection.size() != 1) {
            return Status::Unsupported("a subquery used as a value must project exactly one column" +
                                       Position(cond.col.byte_offset));
        }
        if (Status s = CheckSubqueryValue(scope, sub.lhs, inner.value(), cond.col.byte_offset);
            !s.ok()) {
            return s;
        }
        if (const std::uint32_t type_val = ColumnAt(scope, sub.lhs).type_val;
            OrdersTheUnordered(type_val, cond.op)) {
            return HasNoOrder(type_val, "this comparison", Position(cond.col.byte_offset));
        }
        sub.value = inner.value().projection[0];
        sub.has_value = true;
    }
    sub.correlated = SubChainEscapes(sub) || (sub.has_value && sub.value.up > 0);
    return sub;
}

// A select list's plain columns as a chain carries them: for each written
// column its reference, its heading as written, its type and its type mod -
// resolved here so the emission boundary never asks the catalog per row
// (TY06) - or, for `*`, the headings of the one relation's visible columns.
//
// `*` leaves the references empty, since the executor emits the whole
// decoded row in that case: a dropped column is not in `*` (BW-R6), nor a
// heap's hidden tuple key (BZ-R3), and the dispatcher's `DescribeStar`
// skips the same columns, so names and values stay aligned.
//
// **Appended to `out`**, whose headings may already hold an aggregated
// statement's labels: a chain's lists are filled in place, and its compile
// builds no list to move. A distance takes a slot of `chain`'s computed
// values, headed by its alias or as it is written; with no chain there is none
// to take, and it is refused - as an alias is, which an `ORDER BY` name reads
// and the locking read's does not `[quiet-wrong]`.
Status ProjectColumns(const Scope& scope, const std::vector<parser::SelectItem>& list, bool star,
                      SelectList& out, StepChain* chain) {
    out.projection.reserve(list.size());
    out.names.reserve(list.size());
    out.types.reserve(list.size());
    out.type_mods.reserve(list.size());
    for (const parser::SelectItem& item : list) {
        if (chain == nullptr && (item.call != nullptr || !item.alias.empty())) {
            return Status::NotImplemented("a distance or an alias in a locking read's select list "
                                          "is not supported" + Position(item.byte_offset));
        }
        if (item.call != nullptr) {
            auto slot = ComputedSlotOf(scope, item.call->call, *chain);
            if (!slot.ok()) return slot.status();
            out.projection.push_back(slot.value());
            out.names.push_back(item.alias.empty() ? item.call->text : item.alias);
            out.types.push_back(chain->computed[slot.value().col_pos].call.fn->result_type_val);
            out.type_mods.push_back(0);
            continue;
        }
        const parser::ColumnName& col = item.column;
        auto ref = ResolveColumn(scope, col);
        if (!ref.ok()) return ref.status();
        out.projection.push_back(ref.value());
        out.names.push_back(!item.alias.empty() ? item.alias
                            : col.qualified()   ? col.qualifier + "." + col.name
                                                : col.name);
        const catalog::SysColumnRow& projected = ColumnAt(scope, ref.value());
        out.types.push_back(projected.type_val);
        out.type_mods.push_back(catalog::TypeModOf(projected.type_val, projected.len));
    }
    if (star) {
        for (const auto& column : scope.relations[0].access->schema.columns) {
            if (!column.visible()) continue;
            out.names.push_back(std::string(catalog::NameView(column.name)));
        }
    }
    return Status::OK();
}

}  // namespace

StatusOr<StepChain> Compile(catalog::Catalog& catalog, const parser::SelectStmt& stmt,
                            const txn::ReadView* view, PositionSink* declare,
                            const StatementContext* context, const PlanOptions* plan) {
    // **No chain is compiled for a locking statement** (DC-R2): a chain's
    // walk claims nothing, so whatever ran one - `ANALYZE`, a Waystone
    // opt-in, a plan's example - would answer the statement with its clause
    // dropped. The dispatcher's locking read never comes here.
    if (stmt.lock.has_value()) {
        return Status::NotImplemented(
            "a SELECT ... FOR UPDATE is not supported here (byte " +
            std::to_string(stmt.lock->byte_offset) +
            "): a locking read runs on the write's row walk and compiles to no step chain, "
            "so it has no plan to analyze, record a trail for, or manage");
    }
    std::uint32_t next_step_id = 0;
    bool clock_folded = false;
    auto chain = CompileBlock(catalog, stmt, /*parent=*/nullptr, next_step_id, /*depth=*/0,
                              view, /*inner_build=*/true, declare, context, plan, &clock_folded);
    if (!chain.ok()) return chain;
    StepChain& out = chain.value();
    out.determinism = DeterminismOf(out);
    if (clock_folded) out.determinism = std::max(out.determinism, DeterminismClass::kD1);
    return chain;
}

void FoldForeignKeyConstant(const parser::Assignment& assignment, CompiledAssignment& entry) {
    if (!entry.foreign_key) return;
    entry.constant.reset();
    if (entry.expr == nullptr) {
        entry.constant = assignment.val;
        SpellBoundVector(catalog::kTypeValInt64, *entry.constant);  // a key is never a vector
    } else if (IsConstantSetExpression(*entry.expr)) {
        auto folded = EvaluateSetExpression(*entry.expr, {}, StatementContext{});
        if (folded.ok()) entry.constant = std::move(folded.value());
    }
}

Status CompileAssignments(const catalog::TableAccess& access,
                          const std::vector<parser::Assignment>& assignments,
                          std::vector<CompiledAssignment>* compiled,
                          const SubqueryResolver* subqueries,
                          std::optional<std::uint32_t>* key_at,
                          const std::vector<parser::HoleValue>* holes) {
    if (key_at != nullptr) key_at->reset();
    // An empty schema cannot happen for a relation the catalog resolved
    // (invariant 11 makes column 0 mandatory), but the tuple key name is read
    // from `front()` and a check costs nothing against a wrong answer.
    if (access.schema.columns.empty()) {
        return Status::Corruption("relation oid " + std::to_string(access.oid) +
                                  " has no columns");
    }
    // A hidden Keystone is spelled by the word that names it (DN-D6), never
    // by the engine's internal column name.
    const std::string_view tuple_key_name =
        access.schema.hidden_keystone() ? catalog::kKeyIdentityName
                                        : catalog::NameView(access.schema.columns.front().name);

    std::vector<const catalog::SysColumnRow*> assigned;
    // A refusal that is only a `NotImplemented` waits until every assignment
    // has been judged, so a later one's own refusal is not hidden behind it.
    std::optional<Status> deferred;
    if (compiled != nullptr) {
        compiled->clear();
        compiled->reserve(assignments.size());
    }
    for (const parser::Assignment& a : assignments) {
        auto found = access.schema.FindColumn(a.col_name, a.byte_offset);
        if (!found.ok()) return found.status();
        const catalog::SysColumnRow* column = found.value();
        if (column == nullptr) {
            return Status::InvalidArgument("unknown column '" + a.col_name + "' at byte " +
                                           std::to_string(a.byte_offset));
        }
        // BJ-R2: one assignment per column; last-wins let the foreign-key
        // hoist check the first value while the write kept the last.
        if (std::find(assigned.begin(), assigned.end(), column) != assigned.end()) {
            return Status::InvalidArgument("column '" + a.col_name +
                                           "' is assigned more than once at byte " +
                                           std::to_string(a.byte_offset));
        }
        assigned.push_back(column);
        // **A tuple key is assigned on a btree that declares it**
        // (KEY-AA-001, K2 lifted; `heap-and-tuple.md` §4.1f): the Keystone
        // column, or a column of an embedded primary key, which is the id
        // spelled out (DR-Q14). Asked of the resolved column, never the
        // written bytes: a name resolves ignoring case, so `SET ID` is the
        // tuple key `id`.
        //
        // Two tuple keys stay refused. A hidden Keystone's `keyidentity` is
        // `Unsupported` (Q16 (a)): the id is the engine's, and the key over
        // it - a heap's primary key - already updates as a column.
        // A heap's declared tuple key is `NotImplemented` (Q13 (b)): its row
        // keeps its rowid, and a Keystone cannot change in place under a
        // reader older than the write.
        const bool keystone = column == &access.schema.columns.front();
        const bool embedded =
            !access.schema.embedded_key.empty() &&
            access.schema.embedded_key.contains(
                static_cast<std::uint16_t>(column - access.schema.columns.data()));
        if (keystone && access.schema.hidden_keystone()) {
            return Status::Unsupported("tuple key column '" + std::string(tuple_key_name) +
                                       "' cannot be updated at byte " +
                                       std::to_string(a.byte_offset) +
                                       "; it is the engine's id for the row, and the relation's "
                                       "key is a column over it");
        }
        if (keystone && access.heap()) {
            return Status::NotImplemented("tuple key column '" + std::string(tuple_key_name) +
                                          "' cannot be updated on a heap yet (byte " +
                                          std::to_string(a.byte_offset) +
                                          "): a heap row keeps its rowid, and a key UPDATE is "
                                          "built for a btree");
        }
        if ((keystone || embedded) && key_at != nullptr && !key_at->has_value()) {
            *key_at = a.byte_offset;
        }

        CompiledAssignment entry;
        entry.key = keystone || embedded;
        entry.column_no = static_cast<std::size_t>(column - access.schema.columns.data());
        entry.foreign_key = std::any_of(
            access.fkeys_out.begin(), access.fkeys_out.end(),
            [&](const catalog::ForeignKeyRef& fk) { return fk.column_no == entry.column_no; });
        // A bare literal keeps today's per-row type gate (BJ-Q3 (c)); a
        // foreign-key column hoists its parent from the value itself.
        if (a.expr != nullptr) {
            // Typed first (BJ-S3): a mistyped expression is refused here by
            // what is wrong with it, whether or not a row matches.
            auto typed = TypeSetExpression(access, *a.expr, *column, subqueries, holes);
            if (!typed.ok()) return typed.status();
            entry.expr = std::move(typed.value());
            entry.reads = SetExpressionColumns(*entry.expr);
            // BJ-Q10: the parent is a per-row value, and resolving it per
            // row under the walk's exclusive leaf would be the page-latch
            // cycle `rules.md` §3's page latch row forbids. Refused rather
            // than checked against a key the row never gets.
            if (entry.foreign_key && !IsConstantSetExpression(*entry.expr) &&
                !deferred.has_value()) {
                deferred = Status::NotImplemented(
                    "an expression that reads a column or the clock cannot be assigned "
                    "to foreign-key column '" +
                    a.col_name + "' yet (BJ-Q10) (byte " + std::to_string(a.expr->byte_offset) +
                    ")");
            }
        }
        FoldForeignKeyConstant(a, entry);
        if (compiled != nullptr) compiled->push_back(std::move(entry));
    }
    if (deferred.has_value()) return *deferred;
    return Status::OK();
}

// One relation's scope, as a write's or a locking read's WHERE and select
// list resolve against: the relation, and - for a block a view absorbed to
// (DP-Q10) - its text and the view's columns.
Scope OneRelationScope(const catalog::TableAccess& access, std::string_view binding,
                       const parser::SelectStmt* absorbed) {
    Scope scope;
    BoundRelation bound{std::string(binding), &access};
    if (absorbed != nullptr && absorbed->from.lens != 0) {
        bound.binding = absorbed->from.display();
        bound.local = absorbed->from.binding();
        bound.lens = absorbed->from.lens;
    }
    scope.relations.push_back(std::move(bound));
    if (absorbed != nullptr && !absorbed->views.empty()) scope.views = &absorbed->views;
    return scope;
}

StatusOr<Step> CompileWhere(catalog::Catalog& catalog, const catalog::TableAccess& access,
                            std::string_view binding,
                            const std::vector<parser::Condition>& where,
                            const std::vector<parser::Condition>& dropped,
                            const txn::ReadView* view, PositionSink* declare,
                            const StatementContext* context,
                            const parser::SelectStmt* absorbed) {
    Scope scope = OneRelationScope(access, binding, absorbed);
    scope.context = context != nullptr ? *context : StatementContextNow();
    scope.catalog = &catalog;
    // The statement's lens counter, for the views its subqueries absorb.
    std::uint32_t lens = absorbed != nullptr ? absorbed->lens_high : 0;
    scope.next_lens = &lens;

    Step out;
    out.rel_oid = access.oid;
    out.kind = AccessKind::kScan;  // the caller walks the relation itself

    std::uint32_t next_step_id = 1;  // 0 is this step
    // `inner_build=false`, v1's SELECT-only rule (workplan JB1,
    // join-inner-build.md §8): its reason was a write's own rows landing
    // between outer rows, which the dispatcher's collection pass has since
    // ruled out - a write's WHERE runs over the relation before its first
    // write (parser-v2.md R2). Lifting the rule is its own decision.
    const auto lower_subquery = [&](const parser::Condition& cond) {
        return LowerSubquery(catalog, scope, cond, next_step_id, /*depth=*/1, view,
                             /*inner_build=*/false, declare);
    };
    if (Status s = CheckUnevaluated(scope, dropped, lower_subquery); !s.ok()) return s;
    if (parser::IsFalse(where)) {
        if (Status s = CheckUnevaluated(scope, BesideFalse(where), lower_subquery); !s.ok()) {
            return s;
        }
        BoolPredicate never;
        never.op = BoolPredicate::Op::kOr;
        out.bool_residual.push_back(std::move(never));
        out.filter_columns = FilterColumnsOf(out, /*index=*/0);
        return out;
    }
    for (const parser::Condition& cond : where) {
        if (cond.has_subquery()) {
            // Every sub-chain is attached to the step here; `correlated`
            // is still classified, for a later reader asking why one is
            // re-run per row.
            auto sub = lower_subquery(cond);
            if (!sub.ok()) return sub.status();
            out.sub_chains.push_back(std::move(sub.value()));
            continue;
        }

        if (IsFunctionConjunct(cond)) {
            auto fn = LowerFunctionConjunct(scope, cond);
            if (!fn.ok()) return fn.status();
            out.fn_residual.push_back(std::move(fn.value()));
            continue;
        }

        if (cond.kind == parser::PredicateKind::kBoolTree) {
            auto conjunct = LowerBoolConjunct(scope, *cond.tree, lower_subquery);
            if (!conjunct.ok()) return conjunct.status();
            AttachBoolConjunct(out, std::move(conjunct.value()));
            continue;
        }

        if (Status s = LowerComparison(scope, cond, out.residual); !s.ok()) return s;
    }
    for (BoolPredicate& tree : out.bool_residual) {
        DrawCommon(tree, out.residual, scope.context.template_names);
    }
    // **The mask the caller keeps** (OPT-001). UPDATE and DELETE need every
    // column of a *matching* row, not of a rejected one, so the dispatcher
    // decodes this mask, tests the predicate, and completes the row only
    // once it matches, exactly as the step VM does.
    //
    // Two gates, both structural, both matching the step VM's:
    //   - a **sub-chain** can correlate to any column of this row and reads
    //     it through the frame, so a step carrying one is unmaskable;
    //   - a relation **wider than 64 columns** cannot be named by a
    //     uint64_t mask, and a partial decode there would leave the tail
    //     holding the previous row's values.
    const bool maskable = out.sub_chains.empty() && access.schema.columns.size() <= 64;
    out.filter_columns = maskable ? FilterColumnsOf(out, /*index=*/0) : Step::kAllColumns;
    return out;
}

bool NamesNoRow(const Step& where) {
    return std::any_of(where.bool_residual.begin(), where.bool_residual.end(),
                       [](const BoolPredicate& pred) {
                           return pred.op == BoolPredicate::Op::kOr && pred.children.empty();
                       });
}

namespace {

// Whether no value passes both, two `HoldsToLiteral` conjuncts of one column.
bool Excludes(const StepPredicate& a, const StepPredicate& b) {
    using parser::CompareOp;
    if (a.op == CompareOp::kEq) {
        // The one value `a` admits, asked `b`; two literals no operator
        // relates say nothing.
        return !Literals(a, b, b.op) &&
               (Literals(a, b, CompareOp::kEq) || Literals(a, b, CompareOp::kNeq));
    }
    if (b.op == CompareOp::kEq || IsHighBound(a.op)) {
        return (b.op == CompareOp::kEq || IsLowBound(b.op)) && Excludes(b, a);
    }
    if (!IsHighBound(b.op)) return false;
    return Literals(a, b, IsStrict(a.op) || IsStrict(b.op) ? CompareOp::kGte : CompareOp::kGt);
}

// Whether no value inside the bound of `pred`'s column passes it, which no
// row's then does (KEY-AB-001-R3) `[quiet-wrong]`: judged by the literal the
// step holds now.
bool OutsideItsBound(const StepPredicate& pred) {
    using parser::CompareOp;
    if (pred.key_bits == 0 || !HoldsToLiteral(pred) ||
        pred.rhs.literal.type != parser::ValueType::kInt) {
        return false;
    }
    const std::int64_t value = KeyBoundValue(pred.rhs.literal);
    const std::int64_t most = MaxBoundedKeyValue(pred.key_bits);
    if (IsLowBound(pred.op)) return IsStrict(pred.op) ? value >= most : value > most;
    if (IsHighBound(pred.op)) return IsStrict(pred.op) ? value <= 0 : value < 0;
    return value < 0 || value > most;
}

// Of flat sub-chains, the first `EXISTS` whose block is empty.
std::optional<EmptyConjuncts> EmptyExistsIn(const std::vector<SubChain>& subs) {
    for (const SubChain& sub : subs) {
        if (!sub.in_tree && sub.kind == parser::PredicateKind::kExists && sub.empty.has_value()) {
            return sub.empty;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<EmptyConjuncts> EmptyBy(const Step& step) {
    // Asked at every execution: a step with one such conjunct a column, which
    // is most, allocates nothing and makes no comparison.
    bool twice = false;
    const std::vector<StepPredicate>& residual = step.residual;
    for (std::size_t i = 0; i < residual.size(); ++i) {
        const StepPredicate& pred = residual[i];
        if (pred.never || (pred.rhs.kind == OperandKind::kLiteral && !parser::IsNullTest(pred.op) &&
                           pred.rhs.literal.type == parser::ValueType::kNull) ||
            OutsideItsBound(pred)) {
            return EmptyConjuncts{pred.byte_offset, pred.byte_offset};
        }
        // Ends at the first pair, so it is quadratic in the columns alone.
        for (std::size_t j = 0; j < i && !twice && HoldsToLiteral(pred); ++j) {
            twice = residual[j].lhs == pred.lhs && HoldsToLiteral(residual[j]);
        }
    }
    if (auto empty = EmptyExistsIn(step.sub_chains); empty.has_value()) return empty;
    if (!twice) return std::nullopt;

    // Each column's equality and tightest bounds so far: a conjunct excludes
    // an earlier one if and only if it excludes one of these.
    struct Held {
        const StepPredicate* equal = nullptr;
        const StepPredicate* low = nullptr;
        const StepPredicate* high = nullptr;
    };
    std::vector<std::pair<ColumnRef, Held>> columns;
    for (const StepPredicate& pred : residual) {
        if (!HoldsToLiteral(pred)) continue;
        auto at = std::find_if(columns.begin(), columns.end(),
                               [&](const auto& column) { return column.first == pred.lhs; });
        if (at == columns.end()) at = columns.insert(at, {pred.lhs, Held{}});
        Held& held = at->second;
        for (const StepPredicate* other : {held.equal, held.low, held.high}) {
            if (other != nullptr && Excludes(*other, pred)) {
                return EmptyConjuncts{other->byte_offset, pred.byte_offset};
            }
        }
        if (pred.op == parser::CompareOp::kEq) {
            held.equal = &pred;
            continue;
        }
        const bool low = IsLowBound(pred.op);
        const StepPredicate*& end = low ? held.low : held.high;
        if (end == nullptr || Literals(pred, *end, low ? parser::CompareOp::kGt
                                                       : parser::CompareOp::kLt) ||
            (IsStrict(pred.op) && Literals(pred, *end, parser::CompareOp::kEq))) {
            end = &pred;
        }
    }
    return std::nullopt;
}

std::optional<EmptyConjuncts> EmptyBy(const StepChain& chain) {
    // Step by step: the conjuncts of one column are all placed at one step.
    for (const Step& step : chain.steps) {
        if (auto empty = EmptyBy(step); empty.has_value()) return empty;
    }
    return EmptyExistsIn(chain.hoisted);
}

std::optional<std::uint64_t> WriteKeyOf(const catalog::TableAccess& access, const Step& where) {
    if (!where.sub_chains.empty()) return std::nullopt;
    for (const StepPredicate& pred : where.residual) {
        if (pred.op != parser::CompareOp::kEq) continue;
        if (!IsOwnColumn(pred.lhs, /*slot=*/0) || !IsTupleKey(pred.lhs)) continue;
        if (auto key = TupleKeyBound(pred.rhs); key.has_value()) return key;
    }
    // An embedded primary key pinned whole is its row's Keystone id (DR-S3e).
    // Asked of the shape: a template's registration and a plan's example ask
    // it under values that are not the calls'.
    const catalog::EmbeddedKeyColumns& key = access.schema.embedded_key;
    if (key.empty() || !std::all_of(key.begin(), key.end(), [&](std::uint16_t col_pos) {
            return EqualityOnColumn(where, /*slot=*/0, col_pos) != nullptr;
        })) {
        return std::nullopt;
    }
    const auto window = EmbeddedKeyWindowOnStep(access, where, /*slot=*/0);
    return window.has_value() ? std::optional<std::uint64_t>{window->lo} : std::nullopt;
}

Status KeyUpdateNamesOneRow(const catalog::TableAccess& access, const Step& where,
                            std::uint32_t byte) {
    if (WriteKeyOf(access, where).has_value()) return Status::OK();
    // No row is none to meet twice: `:a IS NULL AND <key> = :k` under a value.
    if (NamesNoRow(where)) return Status::OK();
    const std::string key =
        access.schema.embedded_key.empty()
            ? "tuple key column '" +
                  std::string(catalog::NameView(access.schema.columns.front().name)) + "'"
            : std::string("a primary key column");
    return Status::NotImplemented(
        "an UPDATE that assigns " + key + " names exactly one row: its WHERE compares the key "
        "whole with '=' (every column of a primary key that is the row's id); a list, a range "
        "or a walk could meet a row the statement placed, and is not built (byte " +
        std::to_string(byte) + ")");
}

std::optional<KeySet> WriteKeySetOf(const Step& where) {
    if (!where.sub_chains.empty()) return std::nullopt;
    return TupleKeySetOf(where, /*slot=*/0);
}

std::optional<EmbeddedKeyWindow> WriteEmbeddedWindowOf(const catalog::TableAccess& access,
                                                       const Step& where) {
    if (!where.sub_chains.empty()) return std::nullopt;
    return EmbeddedKeyWindowOnStep(access, where, /*slot=*/0);
}

std::optional<WriteIndexKey> WriteIndexKeyOf(const catalog::TableAccess& access,
                                             const Step& where) {
    if (!where.sub_chains.empty()) return std::nullopt;
    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        // A building index's entries are not complete (CI-R1), and a heap's
        // Keystone index is the tuple key's own arm (`WriteKeyOf`).
        if (!ix.unique || ix.building || ix.keystone) continue;
        WriteIndexKey out;
        out.index = &ix;
        out.key.assign(ix.key_width, std::byte{0x00});
        std::size_t at = 0;
        bool whole = true;
        for (std::uint16_t col_pos : ix.keys()) {
            const catalog::SysColumnRow& col = access.schema.columns[col_pos];
            const parser::AstValue* value = EqualityOnColumn(where, /*slot=*/0, col_pos);
            auto width = IndexKeyColumnWidth(col);
            // A value the encoder refuses is not known to match no row
            // (CU-Q11's reason): this index is passed over and the walk
            // answers.
            if (value == nullptr || !width.ok() || at + width.value() > ix.key_width ||
                !EncodeIndexKeyColumn(col, *value,
                                      std::span<std::byte>(out.key).subspan(at, width.value()))
                     .ok()) {
                whole = false;
                break;
            }
            at += width.value();
        }
        if (whole && at == ix.key_width) return out;
    }
    return std::nullopt;
}

std::optional<WriteIndexArm> WriteIndexArmOf(const catalog::TableAccess& access,
                                             const Step& where, std::string_view only) {
    if (!where.sub_chains.empty()) return std::nullopt;
    std::optional<IndexChoice> choice =
        IndexProbeOf(access, where, /*slot=*/0, /*with_lists=*/true, only);
    if (!choice.has_value()) return std::nullopt;
    const auto index =
        std::find_if(access.indexes.begin(), access.indexes.end(),
                     [&](const catalog::TableAccess::IndexRef& ix) {
                         return ix.index_oid == choice->probe.index_oid;
                     });
    if (index == access.indexes.end()) return std::nullopt;  // the choice was made of them
    WriteIndexArm arm;
    arm.index = &*index;
    arm.probe = std::move(choice->probe);
    arm.probe.entry_tests = EntryTestsOf(access, where, /*slot=*/0, arm.probe);
    arm.set = std::move(choice->set);
    return arm;
}

std::vector<UnionBranch> WriteUnionOf(const catalog::TableAccess& access, const Step& where,
                                      bool tuple_key) {
    if (!where.sub_chains.empty()) return {};
    return UnionOf(access, where, /*slot=*/0, tuple_key, BoundEnds::kInclusive);
}

bool WriteRangeOutranksIndex(const catalog::TableAccess& access, const Step& where) {
    if (access.heap()) return false;
    const std::optional<TupleKeyRange> range = TupleKeyRangeOf(where, /*slot=*/0);
    return range.has_value() && !range->strict;
}

std::optional<RangeBounds> DrawnKeyRangeOf(const Step& where) {
    if (std::none_of(where.residual.begin(), where.residual.end(), [](const StepPredicate& pred) {
            return pred.drawn && IsOwnColumn(pred.lhs, /*slot=*/0) && IsTupleKey(pred.lhs);
        })) {
        return std::nullopt;
    }
    const std::optional<TupleKeyRange> range = TupleKeyRangeOf(where, /*slot=*/0,
                                                               /*open_ends=*/true);
    return range.has_value() ? std::optional(range->bounds) : std::nullopt;
}

std::optional<Step> WithoutDrawn(const Step& where) {
    if (std::none_of(where.residual.begin(), where.residual.end(),
                     [](const StepPredicate& pred) { return pred.drawn; })) {
        return std::nullopt;
    }
    Step out = where;
    std::erase_if(out.residual, [](const StepPredicate& pred) { return pred.drawn; });
    return out;
}

StatusOr<SelectList> CompileSelectList(const catalog::TableAccess& access,
                                       std::string_view binding,
                                       const std::vector<parser::SelectItem>& list, bool star,
                                       const parser::SelectStmt* absorbed) {
    const Scope scope = OneRelationScope(access, binding, absorbed);
    SelectList out;
    if (Status s = ProjectColumns(scope, list, star, out, /*chain=*/nullptr); !s.ok()) return s;
    return out;
}

namespace {

// A greedy order above this many relations; every permutation at or below
// it (4! = 24 compiles of a statement, against one).
constexpr std::size_t kMaxExhaustiveJoinRelations = stats::kMaxPosteriorRelations;

// A cheaper order must win by more than this fraction, so float noise
// between two equal costs never moves a statement off its written order.
constexpr double kCostTieMargin = 1e-9;
// The margin once a published statistic prices the block (CC-Q8): a band is
// +-30 % wide, and an order that wins by less is inside its noise.
constexpr double kStatsSwitchMargin = 0.10;

bool HasSubquery(const parser::BoolExpr& node) {
    if (node.op == parser::BoolExpr::Op::kLeaf) return node.leaf.has_subquery();
    return std::any_of(node.children.begin(), node.children.end(),
                       [](const parser::BoolExpr& child) { return HasSubquery(child); });
}

// Whether a WHERE carries a subquery anywhere - a flat conjunct or a leaf
// of a boolean one. A block that does is not reordered (CB-Q4 (a)): its
// sub-chains are placed against slots and lowered with side effects.
bool HasSubqueryPredicate(const parser::SelectStmt& stmt) {
    return std::any_of(stmt.where.begin(), stmt.where.end(), [](const parser::Condition& cond) {
        return cond.has_subquery() ||
               (cond.kind == parser::PredicateKind::kBoolTree && cond.tree != nullptr &&
                HasSubquery(*cond.tree));
    });
}

// Why the join planner leaves a block in its written order, or null where
// it orders it: `PlannableBlock`'s rule, and `CompileBlock`'s.
const char* WhyUnplanned(const parser::SelectStmt& stmt) {
    if (stmt.joins.empty()) return "a statement over one relation has no join order";
    if (stmt.star()) return "a SELECT * block is not ordered by the join planner";
    if (HasSubqueryPredicate(stmt)) {
        return "a block with a subquery predicate is not ordered by the join planner";
    }
    return nullptr;
}

StatusOr<StepChain> CompileBound(catalog::Catalog& catalog, const parser::SelectStmt& stmt,
                                 const Scope& scope,
                                 const std::vector<const parser::RelationRef*>& refs,
                                 std::uint32_t& next_step_id, std::uint32_t depth,
                                 const txn::ReadView* view, bool inner_build,
                                 PositionSink* declare);

// A relation's rows as its columns' samples estimated them, for an advice on a
// relation with no prior: nothing seeds one before a join over it has run
// (PS4), and the constant would price a hundred rows as a hundred thousand.
std::optional<double> RowsByColumn(const stats::PlanStatsSnapshot& snapshot,
                                   const catalog::TableAccess& access) {
    for (const catalog::SysColumnRow& column : access.schema.columns) {
        if (const auto* s = snapshot.Column(access.oid, column); s != nullptr) return s->rows;
    }
    return std::nullopt;
}

// **The arms of a statement over one relation** (PLAN-AE-002-S4): the ladder's
// own chain, the walk's and the plan in force's, each compiled by `pinned`
// through the full ladder and priced off one snapshot, into `plan.arms`.
// Nothing here runs a chain or changes the one returned.
void AdviseArms(const PlanOptions& plan, const catalog::TableAccess& access,
                const StepChain& ladder,
                FunctionRef<StatusOr<StepChain>(const std::vector<ArmPin>&)> pinned) {
    ArmAdvice& out = *plan.arms;
    const std::shared_ptr<const stats::PlanStatsSnapshot> snapshot =
        plan.statistics != nullptr ? plan.statistics->Pin() : nullptr;
    double rows = kAssumedRelationRows;
    CostInputs inputs;
    bool by_column = false;
    if (snapshot != nullptr) {
        out.generation = snapshot->generation();
        std::optional<double> known = snapshot->RelationRows(access.oid);
        if (!known.has_value()) {
            known = RowsByColumn(*snapshot, access);
            by_column = known.has_value();
        }
        if (known.has_value()) {
            rows = std::max(*known, 1.0);
            inputs.known_rows = 1;
        }
    }
    const catalog::TableAccess* const relation = &access;
    inputs.limits = plan;
    inputs.written_sorted = ladder.sorted();
    inputs.base_step_id = ladder.steps.front().step_id;
    inputs.written_access = std::span(&relation, 1);
    inputs.written_rows = std::span(&rows, 1);
    inputs.columns = snapshot.get();
    const auto price = [&](const StepChain& chain) {
        std::optional<ArmPrice> arm = PriceArm(chain, inputs);
        if (arm.has_value() && by_column && (arm->priced & kPricedByPrior) != 0) {
            arm->priced = static_cast<std::uint8_t>((arm->priced & ~kPricedByPrior) | kPricedByStat);
        }
        return arm;
    };
    // The chain one pin leaves this statement, or the refusal that would have
    // it run unpinned.
    const auto under = [&](const std::vector<ArmPin>& pins) -> StatusOr<StepChain> {
        auto chain = pinned(pins);
        if (chain.ok() &&
            !AddedSortCannotRefuse(chain.value(), ladder.sorted(), plan.sort_max_rows)) {
            return Status::Unsupported("it would add a sort no LIMIT bounds");
        }
        return chain;
    };

    std::optional<ArmPrice> own = price(ladder);
    if (ArmClassOf(ladder.steps.front().kind) == ArmPin::Arm::kIndex) {
        out.index = own;
    } else if (ArmClassOf(ladder.steps.front().kind) == ArmPin::Arm::kScan) {
        out.walk = own;
    }
    out.in_force = own;
    if (plan.advise_pins != nullptr) {
        if (auto chain = under(*plan.advise_pins); chain.ok()) out.in_force = price(chain.value());
    }
    if (out.walk.has_value()) {
        out.why = "no index serves the statement, so there is one arm";
        return;
    }
    if (!out.index.has_value()) {
        out.why = std::string("the engine reads the relation by ") +
                  AccessKindName(ladder.steps.front().kind) +
                  ", which is not weighed against a walk";
        return;
    }
    ArmPin scan;
    scan.arm = ArmPin::Arm::kScan;
    auto walk = under({scan});
    if (!walk.ok()) {
        out.why = "the walk cannot take the index's place: " + std::string(walk.status().message());
        return;
    }
    // An arm its LIMIT stops costs what lies before the last row it wants,
    // which no count of values says (PLAN-AE-001-S1's clustered cells).
    if (ladder.limit.has_value() && (!ladder.sorted() || !walk.value().sorted())) {
        out.why = "a LIMIT an arm stops at is priced by where the matches lie, which no "
                  "statistic holds";
        return;
    }
    out.walk = price(walk.value());
    const IndexProbe& index = *ladder.steps.front().index;
    if (index.eq_prefix == 1 && !index.ranged && !ladder.steps.front().key_set.has_value()) {
        out.entry_column = index.key_cols.front();
    }
    // R12: from a constant alone nothing is proposed.
    if ((out.index->priced & kPricedByConst) != 0 || (out.index->priced & kPricedByStat) == 0) {
        out.why = "no statistic prices the index's rows: a constant or a bound does";
        return;
    }
    out.walk_wins = out.index->price >= kWalkAdviceMargin * out.walk->price;
}

StatusOr<StepChain> CompileBlock(catalog::Catalog& catalog, const parser::SelectStmt& written_stmt,
                                 const Scope* parent, std::uint32_t& next_step_id,
                                 std::uint32_t depth, const txn::ReadView* view,
                                 bool inner_build, PositionSink* declare,
                                 const StatementContext* context, const PlanOptions* plan,
                                 bool* clock_folded) {
    // The execute-time half of spec I15 R3: recursion is bounded at both
    // ends. The parser caps nesting too, but a chain can also be built by
    // something other than a parse, and a bound that only one producer
    // enforces is not a bound.
    if (depth > parser::kMaxSubqueryDepth) {
        return Status::Unsupported("subquery nesting deeper than " +
                                    std::to_string(parser::kMaxSubqueryDepth) +
                                    " is not supported");
    }

    // ---- 0. Absorb the views the block names (DP-S2, `view_absorb.hpp`) ---
    //
    // Before anything is bound or planned, and with no `PlanOptions` in
    // hand (DP-R2): the block below is the expansion written out by hand.
    Scope scope;
    scope.parent = parent;
    // A nested block reads its outermost's through `parent`.
    std::uint32_t root_lens = written_stmt.lens_high;
    if (parent == nullptr) {
        scope.context = context != nullptr ? *context : StatementContextNow();
        scope.catalog = &catalog;
        scope.next_lens = &root_lens;
        scope.clock_folded = clock_folded;
    }
    std::optional<parser::SelectStmt> absorbed;
    if (!written_stmt.views_settled && catalog.AnyView()) {
        // Every root that lowers a block sets the counter (here, and
        // `CompileWhere`), so a nested block always finds it.
        auto expanded = AbsorbViews(catalog, written_stmt, view,
                                    ContextOf(scope).default_namespace, *LensCounterOf(scope));
        if (!expanded.ok()) return expanded.status();
        absorbed = std::move(expanded.value());
    }
    const parser::SelectStmt& stmt = absorbed.has_value() ? *absorbed : written_stmt;
    if (!stmt.views.empty()) scope.views = &stmt.views;

    // ---- 1. Bind every relation in written order --------------------------
    scope.shares_parent_names = stmt.shares_parent_names;
    std::vector<const parser::RelationRef*> refs;
    refs.push_back(&stmt.from);
    for (const parser::JoinClause& j : stmt.joins) refs.push_back(&j.relation);

    // NS5: an unqualified name means the statement's namespace, which every
    // block reads off the outermost one's context.
    const catalog::Oid default_namespace = ContextOf(scope).default_namespace;
    for (const parser::RelationRef* rel : refs) {
        // One site for FROM, every JOIN and every subquery block - they all
        // bind through this loop. A view's inner relation's unqualified name
        // means its view's namespace (DP-Q21).
        auto oid = catalog.ResolveRelation(
            rel->schema, rel->table_name,
            rel->namespace_oid != 0 ? rel->namespace_oid : default_namespace, rel->byte_offset,
            view);
        if (!oid.ok()) return oid.status();
        // A body binds only what its view was created over (DP-Q22 (b)): a
        // name re-pointed at a relation created later is refused, never read.
        if (Status s = CheckViewReads(*rel, oid.value()); !s.ok()) return s;
        // AT-R1: the declaration, between the name and the schema
        // (`step_compiler.hpp` on `declare`). A bind is a claim on the
        // relation and not on any part of it, and nothing finer is declared
        // by anyone since CP-S2a. **A view is declared before its body's
        // first relation** (DP-R5), and a body's relation with no
        // unqualified namespace of the statement's.
        if (declare != nullptr) {
            for (const parser::OpenedView& opened : rel->opens) {
                declare->Position(opened.oid, opened.unqualified_in);
            }
            declare->Position(oid.value(), rel->lens == 0 && rel->namespace_oid == 0 &&
                                                   rel->schema.empty()
                                               ? default_namespace
                                               : 0);
        }
        auto access = catalog.InitTableAccess(oid.value());
        if (!access.ok()) return access.status();
        BoundRelation bound{rel->display(), access.value()};
        if (rel->lens != 0) {
            bound.local = rel->binding();
            bound.lens = rel->lens;
        }
        bound.written = static_cast<std::uint16_t>(scope.relations.size());
        scope.relations.push_back(std::move(bound));
    }

    // ---- 1'. The conditions a fold dropped (PLAN-AB-001-R2) ---------------
    //
    // Once a block. Their step ids are no chain's.
    if (!stmt.where_dropped.empty()) {
        std::uint32_t ids = next_step_id;
        const auto lower_subquery = [&](const parser::Condition& cond) {
            return LowerSubquery(catalog, scope, cond, ids, depth + 1, view, inner_build,
                                 declare);
        };
        if (Status s = CheckUnevaluated(scope, stmt.where_dropped, lower_subquery); !s.ok()) {
            return s;
        }
    }

    // ---- 1a. The join order (CB-S2, workorder-cb-join-planner.md §3.2) ---
    //
    // A top-level block of two or more relations with no subquery predicate
    // is compiled in the orders below, priced by `EstimateChain`
    // (join_order.hpp), and the cheapest runs if it beats the written order
    // by the margin (CC-Q8). Everything after binding reads slots, so a
    // chain compiled over a permuted binding is that order's chain,
    // unchanged otherwise. The written order is compiled first and its
    // refusal is the statement's.
    //
    // **A statement over one relation (CX-S3b)** has no order and an arm:
    // an administrator's plan for it states `ORDER (<the relation>)` and
    // pins that arm, which is the one way a controller-made Cabin - whose
    // candidates are one-relation filters - is read through (CX-Q6 (a)).
    // It enters only while a one-relation plan is enabled, which
    // `any_single()` answers with one relaxed load, and with a fetch id;
    // then section 1a' asks for its plan, as for a join's, and it leaves
    // there whatever the answer - no search, capture or statistics fold
    // reads a block with no order. A block with a subquery predicate takes
    // none, as it takes no order (CB-Q4 (a)): its sub-chains are lowered
    // with side effects a second compile would repeat.
    const bool single = stmt.joins.empty();
    const parser::PlanClause* const clause = plan != nullptr ? plan->clause : nullptr;
    // A clause over a block with a subquery predicate is not built: such a
    // block is compiled once, its sub-chains lowered with side effects a
    // second compile would repeat (above), so it has no fallback to decline
    // to - and a clause it ignored would enforce nothing (FO-R3).
    if (clause != nullptr && HasSubqueryPredicate(stmt)) {
        return Status::NotImplemented(
            "a PLAN clause on a statement whose WHERE holds a subquery is not implemented "
            "(byte " + std::to_string(clause->byte_offset) + ")");
    }
    const bool single_planned = single && plan != nullptr &&
                                (clause != nullptr || plan->arms != nullptr ||
                                 (plan->admin != nullptr && plan->admin->any_single() &&
                                  plan->fetch_id != 0)) &&
                                !HasSubqueryPredicate(stmt);
    // Nor has a block that reads nothing an order or an arm to choose: it runs
    // as written, no plan source asked, its own clause apart, which is still
    // held to what it names.
    if (plan == nullptr ||
        (single ? !single_planned : clause == nullptr && WhyUnplanned(stmt) != nullptr) ||
        (clause == nullptr && parser::IsFalse(stmt.where))) {
        return CompileBound(catalog, stmt, scope, refs, next_step_id, depth, view, inner_build,
                            declare);
    }
    const std::uint32_t base_step_id = next_step_id;
    // `pins`, when given, is an administrator's plan's variant's, by written
    // position (CX-S3a): each travels with its relation.
    const auto compile_order = [&](const std::vector<std::size_t>& order,
                                   const std::vector<ArmPin>* pins =
                                       nullptr) -> StatusOr<StepChain> {
        Scope permuted = scope;  // whole, so no field is dropped
        permuted.relations.clear();
        std::vector<const parser::RelationRef*> permuted_refs;
        for (const std::size_t written : order) {
            permuted.relations.push_back(scope.relations[written]);
            if (pins != nullptr && written < pins->size() && (*pins)[written].pins()) {
                permuted.relations.back().pin = &(*pins)[written];
            }
            permuted_refs.push_back(refs[written]);
        }
        std::uint32_t ids = base_step_id;
        auto chain = CompileBound(catalog, stmt, permuted, permuted_refs, ids, depth, view,
                                  inner_build, declare);
        if (!chain.ok()) return chain;
        // CB-Q3 (a): a step's id is its relation's written position, so a
        // trail entry names the same relation whatever order recorded it.
        for (std::size_t k = 0; k < order.size(); ++k) {
            chain.value().steps[k].step_id = base_step_id + static_cast<std::uint32_t>(order[k]);
        }
        return chain;
    };

    std::vector<std::size_t> order(refs.size());
    for (std::size_t k = 0; k < order.size(); ++k) order[k] = k;
    const std::vector<std::size_t> written = order;
    auto best = compile_order(order);
    if (!best.ok()) return best;
    next_step_id = base_step_id + static_cast<std::uint32_t>(refs.size());

    // The shape's exact key (CX-R3), which both plan tables are asked by:
    // the fetch id and every relation's oid in written order. A block no key
    // fits - no fetch id (a statement that came with no parse), or more
    // relations than a key holds - has neither kind of plan.
    std::optional<CapturedKey> shape;
    if (plan->fetch_id != 0 && refs.size() <= kMaxPlannedRelations &&
        stmt.views.size() <= kMaxPlannedRelations) {
        shape.emplace();
        shape->fetch_id = plan->fetch_id;
        shape->n = static_cast<std::uint8_t>(refs.size());
        for (std::size_t w = 0; w < refs.size(); ++w) {
            shape->oids[w] = scope.relations[w].access->oid;
        }
        // DP-R4: the views it was made through, beside the relations.
        (void)FillKeyViews(stmt, *shape);  // bounded by the condition above
    }
    const bool written_sorted = best.value().sorted();
    // The key the run's counts fold under and the posteriors are found by
    // (CC-S2): a block of at most `kMaxPosteriorRelations` relations with a
    // fetch id.
    const auto statistics_key = [&]() -> std::optional<stats::PlanKey> {
        if (plan->fetch_id == 0 || refs.size() > stats::kMaxPosteriorRelations) {
            return std::nullopt;
        }
        stats::PlanKey key;
        key.fetch_id = plan->fetch_id;
        key.n = static_cast<std::uint8_t>(refs.size());
        for (std::size_t w = 0; w < refs.size(); ++w) key.oids[w] = scope.relations[w].access->oid;
        return key;
    };

    // ---- 1a0. The statement's own clause (FO-S1; FO-Q3 (a), source 0) ----
    //
    // Resolved against this block's bindings, by alias or by table name
    // where none was written, a view's relation by its path (FO-R8): an
    // unknown binding, a relation pinned twice, an `ORDER` that does not
    // name each relation once, a named index or Cabin column the relation
    // lacks, or an `ORDER` on a block that may not be reordered, is refused
    // at its byte (FO-R3, §3.4). Its order and pins then go through the full
    // ladder as an administrator's variant's do (FO-R2): a pin restricts and
    // never forces. Where this execution cannot meet it - the order or a pin
    // does not compile, or an added sort is one its LIMIT does not bound -
    // `PLAN STRICT` refuses `PlanUnmet`, and a plain clause is declined: the
    // other sources answer and the note says why (FO-Q2 (a)).
    // Kept out of line and cold (FO-S1 close): a statement with no clause -
    // the point read above all - pays one test here, not this block's frame.
    if (clause != nullptr) [[unlikely]] {
        return [&]() __attribute__((noinline, cold)) -> StatusOr<StepChain> {
        PlanVariantSpec spec;
        SpecFromItems(clause->items, spec);
        std::vector<std::string> bindings;
        for (const parser::RelationRef* ref : refs) bindings.push_back(ref->display());
        const bool has_order = clause->items.has_order;
        if (!has_order) spec.order = bindings;  // resolved for the pins alone
        // The clause's other sources, asked with the clause taken away and
        // nothing captured or remembered: the order where the clause wrote
        // none or a prefix of one (FO-S2), and the plan a declined clause
        // leaves to run.
        PlanOptions others = *plan;
        others.clause = nullptr;
        others.capture = false;
        const auto other_sources = [&]() -> StatusOr<StepChain> {
            std::uint32_t ids = base_step_id;
            return CompileBlock(catalog, written_stmt, parent, ids, depth, view, inner_build,
                                declare, context, &others, clock_folded);
        };
        std::optional<StepChain> fallback;
        // `ORDER (a, *)`: the prefix, then every other relation in the order
        // the other sources run them.
        if (has_order && clause->items.order_rest) {
            for (const std::string& name : spec.order) {
                if (BindingPosition(bindings, name) == bindings.size()) {
                    return Status::InvalidArgument("PLAN: ORDER names '" + name +
                                                   "', which the statement does not bind (byte " +
                                                   std::to_string(clause->items.order_at) + ")");
                }
            }
            auto chosen = other_sources();
            if (!chosen.ok()) return chosen;
            for (const Step& step : chosen.value().steps) {
                const std::string& name = bindings[step.step_id - base_step_id];
                if (std::none_of(spec.order.begin(), spec.order.end(),
                                 [&](const std::string& o) { return SameName(o, name); })) {
                    spec.order.push_back(name);
                }
            }
            fallback = std::move(chosen.value());
        }
        auto resolved = ResolvePlanVariant(bindings, /*arguments=*/0, spec);
        if (!resolved.ok()) return resolved.status();
        if (has_order && !single && WhyUnplanned(stmt) != nullptr) {
            return Status::Unsupported(std::string("PLAN: this block's join order is not "
                                                   "the engine's to choose: ") +
                                       WhyUnplanned(stmt) + " (byte " +
                                       std::to_string(clause->items.order_at) + ")");
        }
        for (const PlanVariantSpec::Access& access : spec.access) {
            if (access.pin.name.empty()) continue;
            const catalog::TableAccess& ta =
                *scope.relations[BindingPosition(bindings, access.binding)].access;
            if (Status st = CheckPinNames(ta, access); !st.ok()) return st;
        }
        std::vector<std::size_t> perm;
        std::vector<ArmPin> pins = resolved.value().access;
        if (has_order) {
            perm.assign(resolved.value().order.begin(),
                        resolved.value().order.begin() + refs.size());
        } else if (single) {
            perm = written;
        } else {
            auto chosen = other_sources();
            if (!chosen.ok()) return chosen;
            for (const Step& step : chosen.value().steps) perm.push_back(step.step_id - base_step_id);
            fallback = std::move(chosen.value());
        }
        // A relation the clause leaves unpinned keeps an administrator's
        // variant's pin, where one is in force for the shape (§4.1) - less its
        // `CAP`, and a whole `INDEX (SKIP)`, where the relation is not the first
        // one read here: what no step can take would make the clause unmet.
        if (plan->admin != nullptr && plan->admin->any() && shape.has_value()) {
            if (const auto managed = plan->admin->Find(*shape); managed != nullptr) {
                const PlanVariant& variant = managed->Choose(plan->statement, plan->arguments);
                pins.resize(refs.size());
                for (std::size_t w = 0; w < variant.access.size() && w < pins.size(); ++w) {
                    if (pins[w].pins()) continue;
                    pins[w] = variant.access[w];
                    if (w == perm.front()) continue;
                    pins[w].cap = 0;
                    if (pins[w].form == ArmPin::Form::kSkip) {
                        ArmPin rest;
                        rest.build = pins[w].build;
                        pins[w] = std::move(rest);
                    }
                }
            }
        }
        std::string declined_because;
        auto ordered = compile_order(perm, pins.empty() ? nullptr : &pins);
        if (!ordered.ok()) {
            declined_because = ordered.status().message();
        } else if (!AddedSortCannotRefuse(ordered.value(), written_sorted, plan->sort_max_rows)) {
            declined_because = "it adds a sort the statement's LIMIT does not bound";
        }
        if (declined_because.empty()) {
            StepChain chain = std::move(ordered.value());
            if (plan->search && !single) {
                for (const BoundRelation& relation : scope.relations) {
                    chain.planned_relations.push_back(relation.access->oid);
                }
                chain.planned = statistics_key();
            }
            PlanNote& note = chain.plan_note.emplace();
            note.source = PlanSource::kClause;
            note.clause = PlanNote::Clause::kRan;
            return chain;
        }
        if (clause->strict) {
            return Status::PlanUnmet("PLAN STRICT: this execution cannot meet the clause: " +
                                     declined_because + " (byte " +
                                     std::to_string(clause->byte_offset) + ")");
        }
        if (!fallback.has_value()) {
            auto chosen = other_sources();
            if (!chosen.ok()) return chosen;
            fallback = std::move(chosen.value());
        }
        // The sources that ran instead keep their own note; a written order
        // with none gets one, so the decline is said (FO-Q2 (a)).
        const bool noted = fallback->plan_note.has_value();
        PlanNote& note = noted ? *fallback->plan_note : fallback->plan_note.emplace();
        if (!noted) note.source = PlanSource::kClauseDeclined;
        note.clause = PlanNote::Clause::kDeclined;
        note.clause_declined_because = std::move(declined_because);
        return std::move(*fallback);
        }();
    }

    // ---- 1a'. An administrator's plan (CX-S1b; CX-R1's first source) -----
    //
    // Asked first and under every `join_order`: an enabled plan for the
    // shape outranks its captured order, the search and the written order
    // (CX-R9). **Before the descent skip**, unlike everything below: a plan
    // created and then not applied would enforce nothing of what its
    // administrator wrote, so a tuple key chain is probed too - while a plan
    // is enabled anywhere, which `any()` answers with one relaxed load.
    //
    // The variant is the plan's own choice from this statement's arguments
    // (CX-R4), made here at every compile. Its order goes through the full
    // ladder, as a captured order's does, and is **declined, never forced**
    // (CX-R2): where it does not compile for this statement or adds a sort
    // its LIMIT does not bound (CC-Q10), the written order runs and the note
    // says so. Read under a minted view too - a plan is an administrator's
    // standing word, not a price.
    if (plan->admin != nullptr && plan->admin->any() && shape.has_value()) {
        if (const auto managed = plan->admin->Find(*shape); managed != nullptr) {
            plan->admin->CountServed();
            const PlanVariant& variant = managed->Choose(plan->statement, plan->arguments);
            const std::vector<std::size_t> perm(variant.order.begin(),
                                                variant.order.begin() + refs.size());
            PlanSource source = PlanSource::kAdmin;
            StepChain chain;
            std::string declined_because;
            // The written order with no pin is the chain already at hand;
            // anything else goes through the ladder again, under the
            // variant's pins.
            const std::vector<ArmPin>* const pins =
                variant.access.empty() ? nullptr : &variant.access;
            if (perm == written && pins == nullptr) {
                chain = std::move(best.value());
            } else if (auto ordered = compile_order(perm, pins); !ordered.ok()) {
                declined_because = ordered.status().message();
            } else if (!AddedSortCannotRefuse(ordered.value(), written_sorted,
                                              plan->sort_max_rows)) {
                declined_because = single
                                       ? "its pin adds a sort the statement's LIMIT does not bound"
                                       : "its order adds a sort the statement's LIMIT does not "
                                         "bound";
            } else {
                chain = std::move(ordered.value());
            }
            if (!declined_because.empty()) {
                plan->admin->CountDeclined();
                source = PlanSource::kAdminDeclined;
                chain = std::move(best.value());
            }
            // The relations a run asks priors for and the key its counts
            // fold under, as any planned block's (CX-Q2), so a `DROP PLAN`
            // or an `AS SEARCHED` after it prices from what the shape's runs
            // measured - but under `written`, which gathers nothing, and
            // over one relation, which has no order to price.
            if (plan->search && !single) {
                for (const BoundRelation& relation : scope.relations) {
                    chain.planned_relations.push_back(relation.access->oid);
                }
                chain.planned = statistics_key();
            }
            PlanNote& note = chain.plan_note.emplace();
            note.source = source;
            note.plan_name = managed->name;
            note.variant = variant.name;
            note.declined_because = std::move(declined_because);
            return chain;
        }
    }
    if (single && plan->arms != nullptr) [[unlikely]] {
        AdviseArms(*plan, *scope.relations.front().access, best.value(),
                   [&](const std::vector<ArmPin>& pins) { return compile_order(written, &pins); });
        return best;
    }
    // `join_order = written` with no plan for the shape, or a statement over
    // one relation without one: the written order, as a compile handed no
    // options gives it.
    if (!plan->search || single) return best;

    // A written chain of tuple key descents alone - a lookup, then probes -
    // reads one row per step (a key set, its values' rows), and every order
    // pays at least its driver's descent: no search can repay its compiles. Measured at CB's close: the
    // six orders of a three-relation point join cost 15 us a statement
    // (bench/v3.2.0/results-cb-close-v3.2.0-174-g0640941f.md).
    const auto is_descent = [](const Step& step) {
        return step.kind == AccessKind::kLookup || step.kind == AccessKind::kProbe;
    };
    if (std::all_of(best.value().steps.begin(), best.value().steps.end(), is_descent)) {
        return best;
    }
    const std::optional<stats::PlanKey> key = statistics_key();
    // What a planned block's chain carries whatever chose its order: the
    // relations its run asks priors for and the key its counts fold under,
    // so the statistics are gathered under `fixed` as under `planned`
    // (CX-Q2).
    const auto stamp = [&](StepChain& chain) {
        if (refs.size() <= kMaxPlannedRelations) {
            for (const BoundRelation& relation : scope.relations) {
                chain.planned_relations.push_back(relation.access->oid);
            }
        }
        chain.planned = key;
    };

    // ---- 1b. `join_order = fixed`: the shape's captured order (CX-S0) ----
    //
    // Asked after the descent skip, so a point read and a tuple key chain
    // never reach the table (CX-R6), and before the statistics are pinned:
    // a captured shape's compile reads no fact (plan-stats.md PS9).
    //
    // **Under a minted view a captured order is read and none is made.** A
    // view is minted while a DDL is open anywhere in the instance
    // (`CommandDispatcher::ViewFor`), so an order priced then is priced
    // against a catalog state that may roll back and is not fixed. Reading
    // one is another matter: it was captured outside any view for these
    // exact oids, and it goes through the ladder under this view like any
    // order - were it not read, every captured shape on every core would
    // follow the statistics for as long as one session held a DDL open.
    CapturedPlans* const captured = plan->captured;
    const bool may_capture = view == nullptr && plan->capture;
    const CapturedKey captured_key = shape.value_or(CapturedKey{});
    // A chain this compile did not price: the written order or a captured
    // one.
    const auto unpriced = [&](StepChain chain, PlanSource source) {
        stamp(chain);
        chain.plan_note.emplace().source = source;
        return chain;
    };
    // Runs the order in force for the shape: through the full ladder, as a
    // memo hit's is, so no chain, literal or page id is reused and every
    // refusal stays the written order's. It is declined, and `written_chain`
    // runs, where it does not compile for this statement (CX-Q16, CX-Q26)
    // and where it adds a sort this binding's LIMIT does not bound (CC-Q10):
    // LIMIT is a literal and so outside the key, and a reordered chain's
    // top-N heap under `LIMIT 5` is a full sort under `LIMIT 5000000`, which
    // meets `sort_max_rows` where the written order streams.
    const auto run_captured = [&](const CapturedOrder& in_force, StepChain written_chain) {
        captured->CountServed();
        const std::vector<std::size_t> perm(in_force.begin(), in_force.begin() + refs.size());
        if (perm == written) return unpriced(std::move(written_chain), PlanSource::kCaptured);
        if (auto chain = compile_order(perm);
            chain.ok() &&
            AddedSortCannotRefuse(chain.value(), written_sorted, plan->sort_max_rows)) {
            return unpriced(std::move(chain.value()), PlanSource::kCaptured);
        }
        captured->CountDeclined();
        return unpriced(std::move(written_chain), PlanSource::kDeclined);
    };
    if (captured != nullptr) {
        // CX-Q20: a block no key fits - no fetch id (a statement that came
        // with no parse), or more relations than a key holds - runs as
        // written, since searching it at every compile is the implicit
        // change `fixed` excludes.
        if (!shape.has_value()) {
            captured->CountUnkeyed();
            return unpriced(std::move(best.value()), PlanSource::kUnkeyed);
        }
        if (const auto in_force = captured->Find(captured_key); in_force.has_value()) {
            return run_captured(*in_force, std::move(best.value()));
        }
        // CX-Q21: past the ceiling a new shape runs as written, unsearched.
        if (captured->full()) {
            captured->CountOverCeiling();
            return unpriced(std::move(best.value()), PlanSource::kOverCeiling);
        }
    }

    // The published statistics, pinned here and only here - after the
    // descent skip, so a point read never touches them - and held for the
    // compile (CC-S3).
    const std::shared_ptr<const stats::PlanStatsSnapshot> snapshot =
        plan->statistics != nullptr ? plan->statistics->Pin() : nullptr;

    // The written order's relations, for the identifier bounds (CC-Q11),
    // and their rows: a published prior, or the constant (CC-S3). Resolved
    // once here, not per order.
    std::vector<const catalog::TableAccess*> written_access;
    std::vector<double> written_rows;
    CostInputs inputs;
    // Whether every relation of the block has a published prior: what a
    // capture waits for (below).
    bool every_prior = true;
    for (const BoundRelation& relation : scope.relations) {
        written_access.push_back(relation.access);
        std::optional<double> prior;
        if (snapshot != nullptr) prior = snapshot->RelationRows(relation.access->oid);
        if (!prior.has_value() && snapshot != nullptr && plan->advise_binding.has_value()) {
            prior = RowsByColumn(*snapshot, *relation.access);
        }
        if (prior.has_value()) {
            inputs.informed = true;
            if (written_rows.size() < 64) inputs.known_rows |= std::uint64_t{1} << written_rows.size();
        } else {
            every_prior = false;
        }
        written_rows.push_back(prior.has_value() ? std::max(*prior, 1.0) : kAssumedRelationRows);
    }
    inputs.limits = *plan;
    inputs.written_sorted = written_sorted;
    inputs.base_step_id = base_step_id;
    inputs.written_access = written_access;
    inputs.written_rows = written_rows;
    if (snapshot != nullptr && key.has_value() && !plan->advise_binding.has_value()) {
        inputs.posterior = snapshot->Find(*key);
    }
    if (inputs.posterior != nullptr) inputs.informed = true;
    // The columns' statistics off the same snapshot (PLAN-AE-002-S3). Under
    // `fixed` the answer runs for every binding of the shape, so it is priced
    // for the average one and not for the first (CY-Q18).
    inputs.columns = snapshot.get();
    inputs.average_binding = captured != nullptr;
    if (plan->advise_binding.has_value()) {
        inputs.average_binding = plan->advise_binding->average;
        inputs.literal_columns = plan->advise_binding->but;
    }
    if (!inputs.informed) inputs.informed = ComparesAStatisticsColumn(best.value(), inputs);
    // Once a published fact prices the block an order must beat the
    // written one by `kStatsSwitchMargin`, so a band's movement within its
    // noise does not move a plan (CC-Q8).
    const double margin = inputs.informed ? kStatsSwitchMargin : kCostTieMargin;
    const double written_cost = EstimateChain(best.value(), inputs).cost;

    // CC-S4: the order this block chose before under the same inputs, where
    // the core remembers one - compiled again through the full ladder, so a
    // hit costs two compiles where the search costs up to 24. Never under a
    // minted view: a DDL is in flight and the catalog's stamps are moving.
    // A statement whose literals the fingerprint saw whole: a `?` bound at
    // BIND is outside `arg_hash`, so its block is searched every time.
    PlanMemo* memo = plan->memo != nullptr && key.has_value() && view == nullptr &&
                             plan->literals_known
                         ? plan->memo
                         : nullptr;
    PlanMemoKey memo_key;
    if (memo != nullptr) {
        memo_key.block = *key;
        memo_key.arg_hash = plan->arg_hash;
        memo_key.generation = snapshot != nullptr ? snapshot->generation() : 0;
        memo_key.catalog_word = catalog.cache_built_at();
        memo_key.catalog_version = catalog.catalog_version();
        memo_key.join_build_max_rows = plan->join_build_max_rows;
        memo_key.sort_max_rows = plan->sort_max_rows;
    }
    std::optional<StepChain> cheapest;
    bool from_memo = false;
    if (memo != nullptr) {
        if (const auto remembered = memo->Find(memo_key); remembered.has_value()) {
            std::vector<std::size_t> perm((*remembered).begin(), (*remembered).begin() + refs.size());
            if (perm == order) {  // `order` is still the written order here
                from_memo = true;
            } else if (auto chain = compile_order(perm); chain.ok()) {
                cheapest = std::move(chain.value());
                from_memo = true;
            }
            // A remembered order that no longer compiles is searched again,
            // and the search's answer replaces it.
        }
    }
    if (!from_memo) {
        // CC-Q8: the minimum over every order - the first among equals in
        // permutation order - taken only if it beats the **written** order's
        // cost by the margin, so the threshold starts there. Measured against
        // the written order rather than the best so far, the winner does not
        // depend on enumeration order.
        double cheapest_cost = written_cost * (1.0 - margin);
        const auto cost_of = [&](const std::vector<std::size_t>& candidate)
            -> std::optional<std::pair<double, StepChain>> {
            auto chain = compile_order(candidate);
            if (!chain.ok()) return std::nullopt;  // a refusal is the written order's to give
            const double cost = EstimateChain(chain.value(), inputs).cost;
            return std::make_pair(cost, std::move(chain.value()));
        };
        const auto consider = [&](const std::vector<std::size_t>& candidate) {
            auto costed = cost_of(candidate);
            if (costed.has_value() && costed->first < cheapest_cost) {
                cheapest_cost = costed->first;
                cheapest = std::move(costed->second);
            }
        };
        if (refs.size() <= kMaxExhaustiveJoinRelations) {
            while (std::next_permutation(order.begin(), order.end())) consider(order);
        } else {
            // Greedy: at each position the relation whose placement there - the
            // rest following in written order - costs least.
            std::vector<std::size_t> placed;
            std::vector<std::size_t> rest = order;
            while (!rest.empty()) {
                std::size_t pick = 0;
                std::optional<double> pick_cost;
                for (std::size_t r = 0; r < rest.size(); ++r) {
                    std::vector<std::size_t> candidate = placed;
                    candidate.push_back(rest[r]);
                    for (std::size_t o = 0; o < rest.size(); ++o) {
                        if (o != r) candidate.push_back(rest[o]);
                    }
                    auto costed = cost_of(candidate);
                    if (!costed.has_value()) continue;
                    if (!pick_cost.has_value() || costed->first < *pick_cost) {
                        pick = r;
                        pick_cost = costed->first;
                    }
                }
                placed.push_back(rest[pick]);
                rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(pick));
            }
            consider(placed);
        }
    }
    const bool reordered = cheapest.has_value();
    StepChain chosen = reordered ? std::move(*cheapest) : std::move(best.value());
    // The written position of the chosen chain's k-th step: what the memo,
    // the capture and an advice hold of the order.
    const auto written_position = [&](std::size_t k) {
        return static_cast<std::uint8_t>(chosen.steps[k].step_id - base_step_id);
    };
    if (memo != nullptr && !from_memo && plan->capture) {
        std::array<std::uint8_t, stats::kMaxPosteriorRelations> remembered{};
        for (std::size_t k = 0; k < chosen.steps.size(); ++k) remembered[k] = written_position(k);
        memo->Store(memo_key, remembered);
    }
    PlanSource source = from_memo ? PlanSource::kMemo : PlanSource::kSearched;
    if (captured != nullptr) {
        // **The capture** (CX-R7): the search's answer becomes the shape's
        // order for the life of the instance - once every relation of the
        // block has a published prior, and never under a minted view
        // (above). CX-Q19 (b) defers a capture "until the block's prices
        // read a published fact"; this is tighter - one prior of three
        // leaves two relations priced at the constant, and that order would
        // be fixed half blind. Until then the block is searched at each
        // compile and its answer runs uncaptured; the run names its
        // relations to the steward, which seeds them within its next steps
        // (plan-stats.md PS4).
        if (!every_prior || !may_capture) {
            captured->CountDeferred();
            source = PlanSource::kDeferred;
        } else {
            CapturedOrder mine{};
            for (std::size_t k = 0; k < chosen.steps.size(); ++k) mine[k] = written_position(k);
            const auto in_force = captured->Capture(captured_key, mine, plan->statement);
            if (!in_force.has_value() || *in_force != mine) {
                // The written order's chain: `chosen` itself, or `best`,
                // which a reordered choice left where it was.
                StepChain written_chain =
                    reordered ? std::move(best.value()) : std::move(chosen);
                if (!in_force.has_value()) {
                    // The last free slot went to another shape meanwhile.
                    captured->CountOverCeiling();
                    return unpriced(std::move(written_chain), PlanSource::kOverCeiling);
                }
                // Another core captured the shape while this one searched:
                // its order runs here too, so no shape runs two.
                return run_captured(*in_force, std::move(written_chain));
            }
            source = PlanSource::kCapturing;
        }
    }
    stamp(chosen);
    // What ANALYZE says of the choice: each slot's estimated rows, the
    // generation they read and the chosen cost against the written order's.
    PlanNote note;
    note.generation = snapshot != nullptr ? snapshot->generation() : 0;
    note.source = source;
    inputs.step_rows = &note.estimated_rows;
    inputs.step_sources = &note.estimate_sources;
    const double chosen_cost = EstimateChain(chosen, inputs).cost;
    note.cost_ratio = reordered && written_cost > 0 ? chosen_cost / written_cost : 1.0;
    inputs.step_rows = nullptr;
    inputs.step_sources = nullptr;
    // ---- `ADVISE PLAN` (CX-S7, CX-Q32): the answer against the plan in force
    //
    // The order and pins this statement's next compile would run, through
    // the full ladder and priced by the same inputs, so the ratio compares
    // like with like. A plan in force that does not compile here, or adds a
    // sort the LIMIT does not bound, would be declined, the written order
    // running instead, so that is its price.
    if (plan->advise_against != nullptr) {
        const std::vector<std::size_t> perm(plan->advise_against->begin(),
                                            plan->advise_against->begin() + refs.size());
        std::vector<std::size_t> chosen_order;
        for (std::size_t k = 0; k < chosen.steps.size(); ++k) {
            chosen_order.push_back(written_position(k));
        }
        // An unpinned order the search already compiled is priced as it was.
        double in_force_cost = written_cost;
        if (perm == chosen_order && plan->advise_pins == nullptr) {
            in_force_cost = chosen_cost;
        } else if (perm == written && plan->advise_pins == nullptr) {
            in_force_cost = written_cost;
        } else if (auto in_force = compile_order(perm, plan->advise_pins);
                   in_force.ok() &&
                   AddedSortCannotRefuse(in_force.value(), written_sorted, plan->sort_max_rows)) {
            in_force_cost = EstimateChain(in_force.value(), inputs).cost;
        }
        note.in_force_ratio = in_force_cost > 0 ? chosen_cost / in_force_cost : 1.0;
    }
    chosen.plan_note = std::move(note);
    return chosen;
}

// Everything after binding: the chain of `scope`'s relations in the order
// they stand there (CB-S2 permutes them before calling this).
StatusOr<StepChain> CompileBound(catalog::Catalog& catalog, const parser::SelectStmt& stmt,
                                 const Scope& scope,
                                 const std::vector<const parser::RelationRef*>& refs,
                                 std::uint32_t& next_step_id, std::uint32_t depth,
                                 const txn::ReadView* view, bool inner_build,
                                 PositionSink* declare) {
    StepChain chain;
    chain.reads_nothing = parser::IsFalse(stmt.where);
    chain.steps.resize(scope.relations.size());
    for (std::size_t i = 0; i < scope.relations.size(); ++i) {
        chain.steps[i].step_id = next_step_id++;
        chain.steps[i].rel_oid = scope.relations[i].access->oid;
        // Display only - see Step::rel_name. The written table name, plus
        // the alias when one was given, because a plan naming only the
        // alias cannot be matched back to a table and one naming only the
        // table cannot be matched back to the ON clause.
        chain.steps[i].rel_name = refs[i]->table_name;
        if (scope.relations[i].binding != refs[i]->table_name) {
            chain.steps[i].rel_name += " AS " + scope.relations[i].binding;
        }
        chain.steps[i].kind = AccessKind::kScan;  // upgraded below, never down
    }

    // ---- 2. Lower every conjunct into a StepPredicate ---------------------
    //
    // The ON clauses and the WHERE clause become one flat list. They are
    // the same thing to the executor - a condition a row must satisfy -
    // and keeping them apart would mean two evaluation paths that can
    // disagree. An inner join's ON is not semantically distinct from a
    // WHERE conjunct; only an outer join would make it so, and outer
    // joins are Unsupported (spec I9).
    LoweredConjuncts lowered;
    std::vector<StepPredicate>& predicates = lowered.predicates;

    for (const parser::JoinClause& join : stmt.joins) {
        auto lhs = ResolveColumn(scope, join.left);
        if (!lhs.ok()) return lhs.status();
        auto rhs = ResolveColumn(scope, join.right);
        if (!rhs.ok()) return rhs.status();

        StepPredicate pred;
        pred.lhs = lhs.value();
        pred.op = parser::CompareOp::kEq;
        pred.rhs.kind = OperandKind::kColumn;
        pred.rhs.column = rhs.value();
        // A join on two decimal columns is subject to the same scale rule
        // as any other column-column comparison - joining `decimal(10,2)`
        // to `decimal(10,3)` on unscaled integers would match rows that
        // are not equal. Positioned at the ON clause's left column, which
        // is where a reader looks for the join it wrote.
        if (Status s = CoercePredicate(scope, pred, join.left.byte_offset); !s.ok()) return s;
        predicates.push_back(pred);
    }

    const auto lower_subquery = [&](const parser::Condition& cond) {
        return LowerSubquery(catalog, scope, cond, next_step_id, depth + 1, view, inner_build,
                             declare);
    };
    // A `kFalse` is carried by `reads_nothing` and taken out here alone: the
    // shared lowering refuses one, so no other caller can read it as nothing.
    if (Status s = chain.reads_nothing
                       ? LowerConjuncts(scope, BesideFalse(stmt.where), lower_subquery, lowered)
                       : LowerConjuncts(scope, stmt.where, lower_subquery, lowered);
        !s.ok()) {
        return s;
    }

    // ---- 2a. Close the conjunct list under join-key equality -------------
    //
    // After lowering and before attachment, because the pass reads the
    // whole flat list - ON and WHERE conjuncts alike - and what it appends
    // must go through the same placement as everything written.
    PropagateEqualities(scope, predicates);
    // Then what the `OR`s give, and the closure again over it, so a drawn
    // literal crosses a join and a drawn equality is one. In this order, so a
    // drawn bound never takes the place of a tighter one a join carries over.
    const std::size_t settled = predicates.size();
    for (BoolConjunct& conjunct : lowered.bool_conjuncts) {
        DrawCommon(conjunct.pred, predicates, ContextOf(scope).template_names);
    }
    if (predicates.size() != settled) {
        PropagateEqualities(scope, predicates);
        // What a drawn conjunct carried across is as it is (`TakeDrawn`).
        for (std::size_t i = settled; i < predicates.size(); ++i) predicates[i].drawn = true;
    }

    // ---- 3. Attach each conjunct to the step that makes it evaluable -----
    for (const StepPredicate& pred : predicates) {
        chain.steps[PredicateReadyAt(pred)].residual.push_back(pred);
    }
    // A function conjunct goes to the latest step any of its columns
    // reaches - the first step every argument exists at. One with no
    // columns at all (`NOW() > '...'`) goes to the first step.
    for (FunctionPredicate& pred : lowered.fn_predicates) {
        std::uint16_t ready_at = 0;
        ForEachColumn(pred, [&](const ColumnRef& ref) {
            ready_at = std::max(ready_at, AvailableAt(ref));
        });
        chain.steps[ready_at].fn_residual.push_back(std::move(pred));
    }
    // A boolean conjunct likewise. Equality propagation above read only
    // `predicates`, the top-level conjuncts, so nothing under an `OR` or a
    // `NOT` was ever a source for it (BU-R5) but what `DrawCommon` gave. One
    // reading a sub-chain (BU-S3) waits for it too, by the rule the sub-chains
    // below are placed by - and never hoists it.
    for (BoolConjunct& conjunct : lowered.bool_conjuncts) {
        std::uint16_t ready_at = 0;
        ForEachColumn(conjunct.pred, [&](const ColumnRef& ref) {
            ready_at = std::max(ready_at, AvailableAt(ref));
        });
        for (const SubChain& sub : conjunct.subs) {
            if (sub.has_value) ready_at = std::max(ready_at, AvailableAt(sub.lhs));
            ready_at = std::max(ready_at,
                                DeepestReferenceIntoThisChain(sub, /*from_depth=*/1));
        }
        AttachBoolConjunct(chain.steps[ready_at], std::move(conjunct));
    }

    // Sub-chains are placed by the same rule. An uncorrelated one depends
    // on no outer row at all, so it is hoisted out of the loop entirely;
    // a correlated one attaches to the latest step it reaches into, which
    // is the earliest point its correlation values exist.
    for (SubChain& sub : lowered.sub_chains) {
        // Only a sub-chain with **no outer column** can be lifted out of
        // the row loop entirely - which is EXISTS and NOT EXISTS, the two
        // that ask whether a row appeared and nothing else.
        //
        // A value-bearing form (`IN`, `NOT IN`, scalar) is a different
        // shape even when uncorrelated: its *set* is row-independent, but
        // the comparison against each outer row is not. Spec §2 calls
        // that a "hoisted probe set", which is a materialized set plus a
        // per-row test - not a predicate evaluated once. Until the set is
        // materialized, it attaches to the step carrying its outer
        // column and re-runs per row: correct, and slower than it needs
        // to be for an uncorrelated one.
        if (!sub.correlated && !sub.has_value && !sub.at_most_one) {
            chain.hoisted.push_back(std::move(sub));
            continue;
        }
        std::uint16_t ready_at = sub.has_value ? AvailableAt(sub.lhs) : 0;
        ready_at = std::max(ready_at, DeepestReferenceIntoThisChain(sub, /*from_depth=*/1));
        chain.steps[ready_at].sub_chains.push_back(std::move(sub));
    }
    chain.empty = EmptyBy(chain);

    // ---- 3a. What each step must decode before it can filter ------------
    //
    // Last, because it reads the residual and the residual is only final
    // once every conjunct has been placed. A step carrying a **sub-chain**
    // answers kAllColumns: a sub-chain's correlation can reach any column of
    // this row, and the frame is where it reads them from.
    for (std::size_t i = 0; i < chain.steps.size(); ++i) {
        Step& step = chain.steps[i];
        // **A relation wider than 64 columns gets no mask at all.** A
        // `std::uint64_t` cannot name column 64, and `DecodeColumnsInto`
        // stops at that bound - its comment says "the caller decodes fully",
        // which is true of every caller *except* a partial decode, where the
        // tail would silently keep the previous row's values. Answering
        // kAllColumns here is what makes that comment true: the VM takes the
        // whole-row path and a wide relation is merely slow.
        const bool maskable = scope.relations[i].access->schema.columns.size() <= 64;
        step.filter_columns = (step.sub_chains.empty() && maskable)
                                  ? FilterColumnsOf(step, static_cast<std::uint16_t>(i))
                                  : Step::kAllColumns;
    }

    // ---- 4. Assign an access kind ----------------------------------------
    //
    // One rule, applied per step: the step is a lookup or a probe iff some
    // conjunct attached to it is an equality binding **this relation's tuple key**
    // to a value already available. Anything else is a scan.
    //
    // A step only *locates* a candidate, and every residual is evaluated
    // on the located row before it is accepted, so a conjunct beside the
    // equality does not degrade the step to a scan. A write's point arm
    // reads a literal target the same way (`WriteKeyOf`).
    //
    // **An administrator's plan's pin restricts the ladder below and never
    // replaces it** (CX-S3a, CX-R2; `admin_plans.hpp` `ArmPin`): each rank
    // is tried only where the pin admits its class, by the rank's own rule,
    // so a pinned step takes an arm the ladder could legally take for it
    // and every located row still meets the whole residual. A pin no arm
    // meets refuses this compile - the plan's order and pins - and the
    // caller runs the statement as written, unpinned.
    //
    // The driving step's `ORDER BY`, where an index could hold it (CV O1).
    const std::optional<DriverOrder> driver_order = DriverOrderOf(scope, stmt);
    static const ArmPin kNoPin;
    const auto choose_arm = [&](std::size_t i) {
        Step& step = chain.steps[i];
        const ArmPin& pin = scope.relations[i].pin != nullptr ? *scope.relations[i].pin : kNoPin;
        const bool tuple_key = pin.Admits(ArmPin::Arm::kTupleKey);
        const bool index = pin.Admits(ArmPin::Arm::kIndex);
        const bool cabin = pin.Admits(ArmPin::Arm::kCabin);
        const catalog::TableAccess& rel = *scope.relations[i].access;
        const auto slot = static_cast<std::uint16_t>(i);
        // **A heap holds its rows in no key order** (DN, invariant 4): a
        // tuple key equality or key set still descends - through the
        // Keystone index - but no walk of a heap is bounded, seeked or
        // pruned by a tuple key range: the range's conjuncts stay in the
        // residual, which answers them on every row. A build's resumable
        // prefix marks a heap's walk by place instead (`WalkMark`).
        const bool heap = rel.heap();
        // Which Cabins those ranks may take (CX-S3b).
        const CabinGate gate = CabinGate::For(pin, rel);
        // The walk's own ranks (a filter scan, the build annotation) stand
        // aside under a keyed pin, so the strict tuple key range below them
        // is still the tuple key class's to take.
        const bool walk = pin.Admits(ArmPin::Arm::kScan);
        step.arm_pinned = pin.pins();
        // **An index entered without its leading column** (PLAN-AG-001), the one
        // arm that is no rank: a plan asks for it and nothing else is tried. On
        // the statement's first step alone, as `CAP` is.
        if (pin.form == ArmPin::Form::kSkip) {
            if (i != 0 || scope.parent != nullptr) return;
            if (auto skip = SkipProbeOf(rel, step, slot, pin.name); skip.has_value()) {
                step.kind = skip->ranged ? AccessKind::kIndexRange : AccessKind::kIndexProbe;
                step.index = std::move(skip);
            }
            return;
        }
        for (const StepPredicate& pred : step.residual) {
            if (!tuple_key) break;
            if (pred.op != parser::CompareOp::kEq) continue;

            // Equality is symmetric, and an ON clause can be written
            // either way round - `ON a.b_id = b.id` and `ON b.id = a.b_id`
            // are the same join. Both orientations are examined, or which
            // relation could probe would depend on the order the client
            // happened to type the two sides in.
            const bool lhs_is_key = pred.lhs.up == 0 && pred.lhs.rel_slot == i &&
                                    IsTupleKey(pred.lhs);
            const bool rhs_is_key = pred.rhs.kind == OperandKind::kColumn &&
                                    pred.rhs.column.up == 0 && pred.rhs.column.rel_slot == i &&
                                    IsTupleKey(pred.rhs.column);

            // The value the descent would be keyed on: whichever side is
            // not this step's tuple key.
            std::optional<Operand> candidate;
            if (lhs_is_key) {
                candidate = pred.rhs;
            } else if (rhs_is_key) {
                Operand from_lhs;
                from_lhs.kind = OperandKind::kColumn;
                from_lhs.column = pred.lhs;
                candidate = from_lhs;
            } else {
                continue;  // neither side is this relation's tuple key
            }

            if (candidate->kind == OperandKind::kLiteral) {
                // A negative literal cannot be a tuple key: ids are zero-extended
                // unsigned values (invariant 7), so this equality can never
                // hold. Left as a scan with the residual intact, which
                // returns the correct empty answer rather than probing an
                // enormous unsigned key.
                //
                // A kParam falls through this check like any other
                // non-integer literal (background: it was tuple-key-eligible here
                // until declared patterns were withdrawn, 2026-08-31).
                if (!TupleKeyBound(*candidate).has_value()) continue;
                step.kind = AccessKind::kLookup;
                step.key = candidate;
                break;
            }
            // A column: this is a probe iff the value is produced by an
            // *earlier* step, or by an enclosing chain's row. A reference
            // to this step or a later one is not available when the
            // descent would happen.
            if (candidate->column.up > 0 || AvailableAt(candidate->column) < i) {
                step.kind = AccessKind::kProbe;
                step.key = candidate;
                break;
            }
        }

        // ---- A tuple key set (CU) ----------------------------------------
        //
        // Directly below the single-value descent, which always wins over
        // it, and above every arm that follows: a pure function of the
        // shape, as each of them is. An annotation - the kind is the
        // single-value kind and `Step::key` stays empty (`KeySet`).
        if (tuple_key && step.kind == AccessKind::kScan && !step.bool_residual.empty()) {
            if (auto set = TupleKeySetOf(step, slot); set.has_value()) {
                step.kind = AccessKind::kLookup;
                step.key_set = std::move(set);
            }
        }

        // ---- Range and filter scans -------------------------------------
        //
        // Only reached when the step did not become a keyed descent: a
        // relation with a tuple key equality is already served better than either
        // of these could serve it.
        if (step.kind == AccessKind::kScan) {
            const auto key_range = tuple_key && !heap
                                       ? TupleKeyRangeOf(step, slot, /*open_ends=*/true)
                                       : std::nullopt;
            // A two-sided inclusive range, the one that ranks above every
            // arm below; a strict or an open one ranks at the end.
            const bool inclusive_range =
                key_range.has_value() && !key_range->strict && !key_range->open;
            // **An embedded primary key** (DR-S3e), below the Keystone's own
            // arms and above every other: the key is the Keystone id, so its
            // whole value is a lookup and a prefix or a range of it a tuple
            // key range - the tuple key class, by the kinds that class
            // already has. The conjuncts stay in the residual, so the step
            // downgraded to a walk answers the same rows. Asked only of a
            // step no Keystone arm took, so a relation with no such key pays
            // one test on a walk and none on a keyed read (DR-R9).
            // **The embedded key pinned whole by an outer row** (EB-S2), at
            // the window's rank and above it: the whole key is one row's,
            // where a literal prefix's window is every row of the prefix,
            // walked once per outer row.
            auto embedded_probe = tuple_key && !inclusive_range
                                      ? EmbeddedProbeOnStep(scope, rel, step, slot)
                                      : std::nullopt;
            const auto embedded = tuple_key && !inclusive_range && !embedded_probe.has_value()
                                      ? EmbeddedKeyWindowOnStep(rel, step, slot)
                                      : std::nullopt;
            if (embedded_probe.has_value()) {
                step.kind = AccessKind::kProbe;
                step.boxed.emplace().embedded = std::move(*embedded_probe);
            } else if (inclusive_range) {
                step.kind = AccessKind::kRange;
                step.range = key_range->bounds;
            } else if (embedded.has_value() && embedded->lo == embedded->hi) {
                Operand id;
                id.kind = OperandKind::kLiteral;
                id.literal.type = parser::ValueType::kInt;
                id.literal.int_val = static_cast<std::int64_t>(embedded->lo);
                step.kind = AccessKind::kLookup;
                step.key = id;
            } else if (embedded.has_value()) {
                step.kind = AccessKind::kRange;
                step.range = RangeBounds{embedded->lo, embedded->hi};
            } else if (auto ix = index ? LiteralIndexChoiceOf(scope, rel, step, slot, pin.name,
                                                              cabin ? &gate : nullptr)
                                       : std::nullopt;
                       ix.has_value()) {
                // Ahead of the Cabin, per spec §9: an index is complete for
                // every key value where a Cabin is authoritative only for
                // the observed ones, so a cabined column that also carries
                // an index is served by the index and the Cabin becomes
                // dead weight the operator may drop.
                // A value list may stand as one column of the prefix, and
                // then the step carries its key set (CU) - on a step no
                // join key could enter (`LiteralIndexChoiceOf`).
                step.kind = ix->probe.ranged ? AccessKind::kIndexRange : AccessKind::kIndexProbe;
                step.key_set = std::move(ix->set);
                step.index = std::move(ix->probe);
            } else if (auto cx = index ? CorrelatedIndexProbeOf(scope, rel, step, slot, pin.name)
                                       : std::nullopt;
                       cx.has_value()) {
                // The correlated form, after the literal one for the reason
                // its comment gives, and ahead of the Cabin per spec §9's
                // ordering: an index is complete for every key value.
                // `Step::boxed` is the single authority - the plan
                // printer renders it, and `Step::key` keeps its two-kind
                // contract untouched.
                step.kind = AccessKind::kIndexProbe;
                step.index = std::move(cx->probe);
                step.boxed.emplace().index = std::move(cx->from);
            } else if (auto probe = cabin ? CabinProbeOf(rel, step, slot, gate) : std::nullopt;
                       probe.has_value()) {
                // Ahead of kFilterScan, and only ahead of it: a cabined
                // column's equality is exactly the shape a filter scan
                // names, and the Cabin is the reason it need not be one.
                step.kind = AccessKind::kCabinProbe;
                step.cabin = std::move(probe);
            } else if (auto ep = cabin ? ExprCabinProbeOf(rel, step, slot, gate) : std::nullopt;
                       ep.has_value()) {
                // An expression Cabin at the column Cabin's rank (AQ-R5):
                // a compile-time key, before the correlated form.
                step.kind = AccessKind::kCabinProbe;
                step.cabin = std::move(ep);
            } else if (auto pp = cabin ? PredicateCabinProbeOf(rel, step, slot, gate)
                                       : std::nullopt;
                       pp.has_value()) {
                // A predicate Cabin, after the expression arm: AQ-R6.
                step.kind = AccessKind::kCabinProbe;
                step.cabin = std::move(pp);
            } else if (auto cp = cabin ? CorrelatedCabinProbeOf(scope, rel, step, slot, gate)
                                       : std::nullopt;
                       cp.has_value()) {
                // The correlated form, last of the *banked*-structure arms:
                // after both index forms (an index is complete for every
                // key value where a Cabin is authoritative only for
                // observed ones) and after the literal cabin (a
                // compile-time key needs no per-row read). What it replaces
                // is the walked inner side of a join on a cabined column;
                // ahead of the build annotation below because a converged
                // serve beats any per-statement rebuild (spec §5).
                step.kind = AccessKind::kCabinProbe;
                step.cabin = std::move(cp);
                // **The miss's fallback** (DQ E1, join-inner-build.md §5a):
                // the build arm's own annotation, so a miss that records
                // nothing is answered from the statement's map. The walk
                // class aside: a keyed pin's `ACCESS ... CABIN` keeps it and
                // only `BUILD OFF` takes it (DQ-Q5, DQ-Q9). `BuildKeyOf`
                // accepts only a step whose one conjunct reading another
                // relation is a correlated equality, so its key is the
                // conjunct this probe is keyed on.
                step.build = BuildAnnotationOf(inner_build, pin, scope, rel, step, slot);
            } else if (auto cv = cabin ? CoverCabinProbeOf(rel, step, slot, gate) : std::nullopt;
                       cv.has_value()) {
                // An expression Cabin's cover of a two-sided range (AQ-R8),
                // after the correlated arm (AQ-Q16): a join's inner step keyed
                // per outer row by a Cabin is served one set at a time, where
                // a cover would re-serve its whole union for every outer row.
                step.kind = AccessKind::kCabinProbe;
                step.cabin = std::move(cv);
            } else if (auto cs = (key_range.has_value() && !key_range->open) || !cabin
                                     ? std::nullopt
                                     : CabinSetOf(rel, step, slot, gate);
                       cs.has_value()) {
                // A value list on a cabined column (CU), **last of the Cabin
                // arms and only on a step that would otherwise walk its
                // relation whole** (CU-Q12): a set observes nothing, so
                // while one of its values is unobserved it walks, and no
                // run of the statement changes that. Every arm above
                // records what it misses or is keyed per outer row, and a
                // strict tuple key range (`key_range`, taken below) bounds
                // its walk; a set ranked over any of them would turn a
                // statement they serve into a walk nothing ends. What it
                // replaces is a filter scan or a bare walk, each a whole
                // walk already.
                step.kind = AccessKind::kCabinProbe;
                step.cabin = std::move(cs->probe);
                step.key_set = std::move(cs->set);
            } else if (walk && HasUnindexedEqualityFilter(rel, step, slot)) {
                // Ahead of the build annotation by decision, not
                // impossibility (spec §8): the step's own literal already
                // bounds what a walk visits, and v1 declines to also build
                // for it.
                step.kind = AccessKind::kFilterScan;
            } else if (walk) {
                // The last ladder arm (workplan JB1): every arm above
                // declined, so a correlated equality still on the step is
                // the walked join. An annotation, never a kind - `kind`
                // stays kScan, and `BuildKey` (step_chain.hpp) owns the
                // contract.
                step.build = BuildAnnotationOf(inner_build, pin, scope, rel, step, slot);
            }
            // A strict tuple key range, last (ruling (a), at
            // TupleKeyRangeOf): only a step still a bare walk takes it.
            // Then, as last (EB-S1, EB-Q2 (b) as adopted), a two-sided window
            // with a strict end on an index - a heap's Keystone index among
            // them - and last of all a tuple key range with an open end: each
            // a subset of what the walk it replaces would read, and the
            // window, being bounded at both ends, before the open range,
            // which is bounded at one.
            if (step.kind == AccessKind::kScan && !step.build.has_value()) {
                std::optional<IndexChoice> window;
                if (key_range.has_value() && !key_range->open) {
                    step.kind = AccessKind::kRange;
                    step.range = key_range->bounds;
                } else if (index && (window = IndexProbeOf(rel, step, slot, /*with_lists=*/false,
                                                           pin.name, BoundEnds::kStrict))
                                        .has_value()) {
                    step.kind = window->probe.ranged ? AccessKind::kIndexRange
                                                     : AccessKind::kIndexProbe;
                    step.index = std::move(window->probe);
                } else if (key_range.has_value()) {
                    step.kind = AccessKind::kRange;
                    step.range = key_range->bounds;
                    step.range_open = true;
                }
            }
        }
    };
    for (std::size_t i = 0; i < chain.steps.size(); ++i) {
        Step& step = chain.steps[i];
        const auto slot = static_cast<std::uint16_t>(i);
        std::vector<StepPredicate> drawn = TakeDrawn(step, slot);
        choose_arm(i);
        if (!drawn.empty()) {
            const bool walks = WalksItsRelation(step);
            // `[quiet-wrong]` A build's map serves every outer row, so what
            // reads one - an earlier step's or an enclosing block's, on either
            // side - does not come back beside its key (`BuildKeyOf`). The
            // `OR` it was drawn from decides it.
            if (step.build.has_value()) {
                std::erase_if(drawn, [slot](const StepPredicate& pred) {
                    return !ReadsItsOwnRowAlone(pred, slot);
                });
            }
            step.residual.insert(step.residual.end(), std::make_move_iterator(drawn.begin()),
                                 std::make_move_iterator(drawn.end()));
            if (walks) {
                step.kind = AccessKind::kScan;
                step.range.reset();
                step.range_open = false;
                choose_arm(i);
            }
        }
        const ArmPin& pin = scope.relations[i].pin != nullptr ? *scope.relations[i].pin : kNoPin;
        const bool index = pin.Admits(ArmPin::Arm::kIndex);
        const catalog::TableAccess& rel = *scope.relations[i].access;

        // ---- The index union (PLAN-AD-001) -------------------------------
        //
        // Below every arm of the ladder, the drawn conjuncts' included, and
        // only for a step that would walk its relation whole. On the
        // outermost block's driving step alone: any other step is opened once
        // an outer row and would collect again at each, and an uncorrelated
        // `EXISTS` stops at its first row, which a collection made first
        // delays. A pin that names an index asks for that index's own arm.
        if (i == 0 && scope.parent == nullptr && index && pin.name.empty() &&
            !step.bool_residual.empty() &&
            (step.kind == AccessKind::kFilterScan ||
             (step.kind == AccessKind::kScan && !step.build.has_value()))) {
            const bool tuple_key = !(pin.forbid && pin.arm == ArmPin::Arm::kTupleKey);
            if (auto branches = UnionOf(rel, step, slot, tuple_key, BoundEnds::kStrict);
                !branches.empty()) {
                step.kind = AccessKind::kIndexUnion;
                step.boxed.emplace().branches = std::move(branches);
            }
        }

        // ---- The ordered index walk (CV O1) ------------------------------
        //
        // After the ladder, on the driving step alone: an index whose keys
        // continue the prefix the ladder chose with the `ORDER BY` keys is
        // walked in its order and the sort dropped (section 5a). Only where
        // the pin admits the index class, and only the index it names.
        //
        // The tuple key alone over an index the equalities pin whole
        // (PLAN-AA-001) is asked after CV's choice, which on a heap may
        // already hold it as a column (H6), and only where no pinned form
        // other than `ORDERED` would be left unmet by the walk (R4): the
        // probe stays the ladder's, walked in entry order.
        // An index entered without its leading column keeps its collection, and
        // the statement its sort.
        if (i == 0 && index && driver_order.has_value() && pin.form != ArmPin::Form::kSkip) {
            const EmitOrder walk_order = driver_order->descending ? EmitOrder::kIndexKeyBackward
                                                                  : EmitOrder::kIndexKeyForward;
            if (auto ordered = OrderedIndexChoiceOf(rel, step, *driver_order, pin.name);
                ordered.has_value()) {
                step.kind = ordered->eq_prefix > 0 && !ordered->ranged ? AccessKind::kIndexProbe
                                                                        : AccessKind::kIndexRange;
                step.index = std::move(ordered);
                step.emit_order = walk_order;
            } else if (driver_order->tuple_key_alone &&
                       (pin.form == ArmPin::Form::kAny || pin.form == ArmPin::Form::kOrdered) &&
                       PinsItsIndexWhole(rel, step)) {
                step.emit_order = walk_order;
            }
        }
        // **No order asked for, and a `LIMIT`** (PLAN-AG-001): over an index
        // pinned whole the entries are in tuple key order (IX4b), so a stream
        // emits what the collection would and the `LIMIT` stops it. Over a
        // partial prefix or a range it would let out other rows, so there the
        // collection stays. A pinned `PROBE` keeps it too.
        if (i == 0 && scope.parent == nullptr && index && stmt.limit.has_value() &&
            stmt.order_by.empty() && !stmt.aggregated() &&
            (pin.form == ArmPin::Form::kAny || pin.form == ArmPin::Form::kOrdered) &&
            PinsItsIndexWhole(rel, step)) {
            step.emit_order = EmitOrder::kIndexKeyStream;
        }

        // FO-S2: a form is met only by its arm of the class (`ArmPin::Form`).
        if (pin.form != ArmPin::Form::kAny && !pin.forbid) {
            const bool met = FormOf(step) == pin.form;
            if (!met) {
                return Status::Unsupported("the statement's step over '" +
                                           scope.relations[i].binding +
                                           "' cannot take the pinned form " +
                                           std::string(parser::PlanFormName(
                                               static_cast<parser::PlanForm>(pin.form))));
            }
        }

        // A pin naming one class is met only by an arm of it. The walk is
        // not something the ladder is held to by taking nothing else away,
        // so `SCAN` is met by what is left when no keyed arm is admitted.
        if (pin.arm != ArmPin::Arm::kLadder && !pin.forbid &&
            ArmClassOf(step.kind) != pin.arm) {
            return Status::Unsupported(
                "the statement's step over '" + scope.relations[i].binding +
                "' cannot take the pinned arm " + std::string(ArmName(pin.arm)) +
                (pin.name.empty()                    ? ""
                 : pin.arm == ArmPin::Arm::kCabin ? " (" + pin.name + ")"
                                                   : " " + pin.name));
        }
        // **`CAP n` is met only where a fall to the walk changes no row**
        // (PLAN-AG-001-R1 `[quiet-wrong]`). Under a `LIMIT` or an `OFFSET` a
        // heap's walk, in page order, lets out other rows than its index does
        // in tuple key order; an `ORDER BY` whose keys tie does not cure it. An inner step
        // would walk once an outer row, and an index union has a bound of its
        // own. A step that stops as it reads has let rows out by the time a
        // bound is reached: `ORDERED` beside `CAP` is unmet, and with no form
        // written the step stops and the bound is not read (Q7). **`SKIP` falls
        // to the walk as a cap does**, with a bound of its own where the pin has
        // none, so a heap's `LIMIT` or `OFFSET` leaves it unmet too.
        if (pin.cap != 0 || pin.form == ArmPin::Form::kSkip) {
            const char* why = nullptr;
            if (i != 0 || scope.parent != nullptr) {
                why = "is not the first one read, and CAP bounds that one alone";
            } else if (step.kind == AccessKind::kIndexUnion) {
                why = "reads an index a branch, which CAP does not bound";
            } else if (pin.form == ArmPin::Form::kOrdered) {
                why = "stops as it reads under ORDERED, so CAP has nothing to bound";
            } else if (rel.heap() && (stmt.limit.has_value() || stmt.offset != 0)) {
                why = "reads a HEAP table under a LIMIT or an OFFSET, where the walk that CAP and "
                      "SKIP fall to returns other rows";
            }
            if (why != nullptr) {
                return Status::Unsupported("the statement's step over '" +
                                           scope.relations[i].binding + "' " + why);
            }
            if (pin.cap != 0 && step.emit_order == EmitOrder::kAny) {
                if (!step.boxed.has_value()) step.boxed.emplace();
                step.boxed->cap = pin.cap;
            }
        }
        // `BUILD ON` is met only by a step that builds (CX-S5): the build's
        // own rule declined it - no correlated equality to key on (the
        // first step has none), a conjunct the map cannot bucket - or the
        // filter scan's rank above it took the step.
        // A met pin builds subject to `join_build_max_rows` at run time, as
        // every build does: a cap of 0, or a map that outgrows it, walks
        // per outer row (CX-Q8 (a)), and `ANALYZE` says so.
        if (pin.build == ArmPin::Build::kOn && !step.build.has_value()) {
            return Status::Unsupported("the statement's step over '" +
                                       scope.relations[i].binding +
                                       "' cannot take the pinned BUILD ON");
        }

        // The columns the kind was assigned for. Recorded here because the
        // compiler is the only place that already knows them; the statistics
        // layer would otherwise re-walk the residual per statement to answer
        // a question that was settled at compile time.
        step.access_columns = AccessColumnsOf(step, slot);
        if (step.index.has_value()) {
            step.index->entry_tests = EntryTestsOf(rel, step, slot, *step.index);
        }
    }

    // ---- 5. Projection, or the fold --------------------------------------
    //
    // An aggregated statement names its output through `AggregateSpec` and
    // leaves `projection` empty. Note what is *not* here: nothing above this
    // point read `stmt.agg_items` or `stmt.group_by`, so the steps, kinds,
    // residuals and access columns of an aggregated statement are the ones
    // its unaggregated twin compiles to, bit for bit (AG1). The chain
    // identity test is what keeps that from drifting.
    // ---- The post-fold consumers -----------------------------------------
    //
    // `HAVING` and an aggregated `ORDER BY` parse (HV-1) and are not built.
    // Refused here, positioned, and **never dropped**: a clause parsed and
    // silently ignored answers the client wrongly (parser-v2.md I11).
    //
    // Outside the `aggregated()` arm below, deliberately: a HAVING makes a
    // statement aggregated at parse, and a refusal reachable only through
    // that second fact would stop holding the day it changes.
    if (!stmt.having.empty()) {
        return Status::NotImplemented(
            "HAVING is not supported yet (byte " +
            std::to_string(stmt.having.front().agg.byte_offset) +
            "); filter before the fold with WHERE, or filter the result client-side");
    }
    if (stmt.aggregated() && !stmt.order_by.empty()) {
        return Status::NotImplemented(
            "ORDER BY is not supported yet over an aggregated statement (byte " +
            std::to_string(stmt.order_by.front().key.byte_offset) +
            "); an aggregated statement's output rows are not chain rows");
    }

    if (stmt.aggregated()) {
        auto spec = CompileAggregate(scope, stmt);
        if (!spec.ok()) return spec.status();
        chain.aggregate = std::move(spec.value());
        for (const parser::SelectItem& item : stmt.agg_items) {
            chain.column_names.push_back(AggregateLabel(item));
        }
    }
    // The plain columns, or `SELECT *` - which the grammar admits only for a
    // single relation (V06), so it means every column of the one step, in
    // schema order (`ProjectColumns`).
    //
    // `star()`, not `projection.empty()`: an aggregated statement leaves
    // the projection empty too, and labelling its output with the
    // relation's columns would name a row it never emits.
    // The chain's own lists, lent and taken back: the headings follow an
    // aggregated statement's labels, and nothing is copied or allocated twice.
    SelectList list{std::move(chain.projection), std::move(chain.column_names),
                    std::move(chain.projection_types), std::move(chain.projection_type_mods)};
    const Status projected = ProjectColumns(scope, stmt.projection, stmt.star(), list, &chain);
    chain.projection = std::move(list.projection);
    chain.column_names = std::move(list.names);
    chain.projection_types = std::move(list.types);
    chain.projection_type_mods = std::move(list.type_mods);
    if (!projected.ok()) return projected;

    // ---- 5a. The pagination tail (spec I11, V09; sort per OB3) -----------
    //
    // Every written key is resolved. Any relation in the top-level scope
    // may be named: by the time the sink sees a row the frame holds every
    // step's values, so a joined relation's column costs a sort exactly
    // what the driving relation's does. `up != 0` is unreachable - the
    // parser refuses the clause at depth > 0 - and is refused here anyway
    // so the rule is a property of this function rather than of a
    // guarantee two files away.
    for (const parser::SortKey& written : stmt.order_by) {
        // Every key here is a column or a distance: an aggregate one is
        // parseable only over a fold, and the fold's whole tail is refused
        // above.
        auto target = ResolveOrderKey(scope, stmt, written.key);
        if (!target.ok()) return target.status();
        if (target.value().call != nullptr) {
            auto slot = ComputedSlotOf(scope, *target.value().call, chain);
            if (!slot.ok()) return slot.status();
            chain.sort_keys.push_back(
                SortKey{slot.value(), chain.computed[slot.value().col_pos].call.fn->result_type_val,
                        written.descending});
            continue;
        }
        const ColumnRef ref = target.value().column;
        if (ref.up != 0) {
            return Status::Unsupported("ORDER BY cannot name an outer query's column" +
                                       Position(written.key.column.byte_offset));
        }
        const std::uint32_t type_val = ColumnAt(scope, ref).type_val;
        if (catalog::IsUnorderedType(type_val)) {
            return HasNoOrder(type_val, "ORDER BY", Position(written.key.column.byte_offset));
        }
        chain.sort_keys.push_back(SortKey{ref, type_val, written.descending});
    }
    // **A sort that holds a distance ends in the tuple key of every relation**,
    // ascending, in written order (PLAN-AF-001-R1, Q2 (a)) `[quiet-wrong]`: ties
    // left to arrival would be the access arm's, and under a `LIMIT` an index
    // created would change which rows answer. Every relation's, since two
    // joined rows share the driving one's, and as written and not as run, since
    // the order the steps run in is the planner's.
    const bool by_distance = std::ranges::any_of(
        chain.sort_keys, [&](const SortKey& key) { return key.ref.rel_slot == chain.steps.size(); });
    if (by_distance) {
        std::vector<std::uint16_t> written(chain.steps.size());
        std::iota(written.begin(), written.end(), std::uint16_t{0});
        std::ranges::sort(written, {}, [&](std::uint16_t i) { return scope.relations[i].written; });
        for (const std::uint16_t i : written) {
            const ColumnRef tuple_key{0, i, 0};
            if (std::ranges::find(chain.sort_keys, tuple_key, &SortKey::ref) != chain.sort_keys.end()) {
                continue;  // written by the statement, in its own direction
            }
            chain.sort_keys.push_back(SortKey{tuple_key, ColumnAt(scope, tuple_key).type_val, false});
        }
    }
    // A conjunct that is one of the computed values fills it: every row that
    // leaves the chain passed each step's function conjuncts as it stood, so
    // the slot holds that row's (§2.2). A call inside an `OR` may go unasked
    // and fills nothing.
    for (std::size_t k = 0; k < chain.computed.size(); ++k) {
        StepChain::Computed& value = chain.computed[k];
        for (Step& step : chain.steps) {
            for (FunctionPredicate& pred : step.fn_residual) {
                for (FunctionSide* side : {&pred.lhs, &pred.rhs}) {
                    if (!side->call.has_value() || !SameCall(*side->call, value.call)) continue;
                    side->call->fills = static_cast<std::uint16_t>(k);
                    value.by_conjunct = true;
                }
            }
        }
    }

    // ---- The elision: an order the chain already emits needs no sort -----
    //
    // One key, ascending, on the driving relation's tuple key names the order the
    // chain already emits (V09; I12 - written order across steps, tuple key order
    // within one), so the keys are dropped and the path costs nothing.
    //
    // The premise is that step 0 emits in tuple key order. A walk or range does
    // (page-wise `min_key`, which a division preserves); an index step does
    // because IX8a sorts its tuple keys back into that order deliberately; a
    // lookup or probe emits one row, and a key set descends for its values
    // ascending (`KeySet`), which this elision now rests on too. **A leaf's slot order is its key
    // order** by placement (BD-R1,
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`), which is
    // the premise all of that rests on. A Cabin probe stays excluded by
    // name: a served set is sorted by tuple key into the walk's order, but the
    // exclusion is a fix, not a precaution - the discarding version of this
    // clause answered `ORDER BY <tuple key>` over a Cabin-probed relation with
    // whatever order the entry set happened to hold - and lifting it is not
    // BB's to decide.
    //
    // **And its reverse (CV O2)**: the same key descending, under a LIMIT
    // (CV-Q2 (a)), over a walk or a tuple key range of the driving relation.
    // The step reads its leaves from the high end down
    // (`EmitOrder::kTupleKeyBackward`), so the order is the walk's and the
    // LIMIT stops it; tuple keys are unique, so CV-Q4's tie rule is vacuous.
    // An index union resolves its keys from the high end instead, and its
    // decline is that same walk `[quiet-wrong]`.
    // A build keeps the sort: `RunStep` dispatches a build before it reads
    // the order, so that test is load-bearing. A key set or a Cabin arm is
    // another kind and keeps it too; an index probe pinned whole is section
    // 4's ordered walk (PLAN-AA-001), its sort cleared by the index order arm.
    // Never a heap's (DN, invariant 4): its walk is page order, which is
    // no key's.
    const bool one_tuple_key = chain.sort_keys.size() == 1 &&
                               chain.sort_keys[0].ref.rel_slot == 0 &&
                               IsTupleKey(chain.sort_keys[0].ref) && !chain.steps.empty() &&
                               !scope.relations.empty() && !scope.relations[0].access->heap();
    // **An embedded primary key's columns are the tuple key's order**
    // (EB-S3): the id is the columns' code, ascending as the key does
    // (`embedded_key.hpp`), so the key's columns in key order, all ascending -
    // the whole key or a prefix of it, whose ties the walk returns by
    // ascending tuple key, the sort's own tie order - are elided as the tuple
    // key is, and the whole key descending under a LIMIT is the reverse walk,
    // its ties vacuous. **A descending prefix keeps its sort** (EB-Q8 (a)):
    // its ties would leave by descending tuple key. Asked only of a sort the
    // tuple key's own test did not take.
    // The direction of a sort the tuple key's order is, or nullopt.
    std::optional<bool> key_descending;
    if (one_tuple_key) {
        key_descending = chain.sort_keys[0].descending;
    } else if (!chain.steps.empty() && !scope.relations.empty() &&
               chain.steps[0].emit_order == EmitOrder::kAny &&
               EmbeddedKeyOrderOf(scope.relations[0].access->schema, chain.sort_keys)) {
        key_descending = chain.sort_keys[0].descending;
    }
    if (key_descending == false) {
        if (EmitsTupleKeyOrder(chain.steps[0].kind)) chain.sort_keys.clear();
    } else if (key_descending == true && stmt.limit.has_value()) {
        Step& driver = chain.steps[0];
        const bool walked = driver.kind == AccessKind::kScan ||
                            driver.kind == AccessKind::kFilterScan ||
                            driver.kind == AccessKind::kRange ||
                            driver.kind == AccessKind::kIndexUnion;
        if (walked && !driver.build.has_value()) {
            driver.emit_order = EmitOrder::kTupleKeyBackward;
            chain.sort_keys.clear();
        }
    }
    // **An index order (CV O1)**: section 4 put the driving step on an index
    // holding exactly these keys after its prefix (`OrderedIndexChoiceOf`),
    // so the step emits them in order, ties by ascending tuple key - the
    // sort's own tie order over IX8a's emission - or, descending (O3), from
    // the high end down with ties by descending tuple key (CV-Q4 (a),
    // `parser-v2.md` I12). Or its probe pins its index whole and the one key
    // is the tuple key (`PinsItsIndexWhole`, PLAN-AA-001): the entries are in
    // that key's order, ties vacuous.
    if (!chain.steps.empty() && IsIndexOrder(chain.steps[0].emit_order)) {
        chain.sort_keys.clear();
    }
    chain.limit = stmt.limit;
    chain.offset = stmt.offset;

    // ---- 6. Class --------------------------------------------------------
    //
    // J3: every step-chain statement is kJoinSelect, read as "step-chain
    // select". A single-relation statement keeps its point/range class.
    // Projection shape must never affect this - two statements differing
    // only in which columns they name read the same rows by the same
    // access path - which is why nothing below looks at `projection`.
    if (chain.steps.size() > 1) {
        chain.klass = StatementClass::kJoinSelect;
    } else if (chain.steps[0].kind == AccessKind::kLookup && !chain.steps[0].key_set.has_value()) {
        // A key set names several rows and stays a step-chain select (CU-Q6).
        chain.klass = StatementClass::kPointSelect;
    } else if (chain.steps[0].kind == AccessKind::kRange) {
        chain.klass = StatementClass::kRangeSelect;
    } else {
        chain.klass = StatementClass::kJoinSelect;  // a one-relation scan is a chain of one
    }

    // ---- 7. What each step must decode *after* it has filtered (AP01) ---
    //
    // Last of all, because it reads the projection, the fold and the sort
    // keys, which sections 5 and 5a only just resolved. Everything above
    // this line is unchanged by it - the steps, kinds, residuals and class an aggregated statement
    // compiles to are still its unaggregated twin's, which is AG1 and which
    // the contract suite pins.
    const bool sub_chains_anywhere = HasAnySubChain(chain);
    for (std::size_t i = 0; i < chain.steps.size(); ++i) {
        Step& step = chain.steps[i];
        const bool maskable = scope.relations[i].access->schema.columns.size() <= 64;
        step.read_columns =
            (sub_chains_anywhere || !maskable)
                ? Step::kAllColumns
                : ReadColumnsOf(chain, step, static_cast<std::uint16_t>(i));
        // An ordered index step checks each row's visible key against its
        // entry's (CV-R2), so it decodes its index's key columns.
        if (IsIndexOrder(step.emit_order) && step.read_columns != Step::kAllColumns) {
            for (const std::uint16_t col : step.index->key_cols) {
                step.read_columns |= std::uint64_t{1} << col;
            }
        }
    }
    // `filter_columns` names every column of a relation past 64 of them, which
    // no mask holds: nothing is left to ask ahead of.
    Step& last = chain.steps.back();
    if (by_distance && chain.limit.has_value() && !sub_chains_anywhere &&
        last.filter_columns != Step::kAllColumns) {
        std::uint64_t ask = 0;
        const auto note = [&](const ColumnRef& ref) {
            if (ref.rel_slot + std::size_t{1} == chain.steps.size()) ask |= std::uint64_t{1} << ref.col_pos;
        };
        for (const SortKey& key : chain.sort_keys) note(key.ref);
        for (const StepChain::Computed& value : chain.computed) {
            for (const ColumnRef& ref : value.call.args) note(ref);
        }
        if ((last.read_columns & ~last.filter_columns & ~ask) != 0) last.ask_columns = ask;
    }

    return chain;
}

}  // namespace

Status PlannableBlock(const parser::SelectStmt& stmt) {
    // A statement over one relation has no order and takes a plan for its
    // arm (CX-S3b; `CompileBlock`), unless it holds a subquery predicate.
    const char* why = nullptr;
    if (!stmt.joins.empty()) {
        why = WhyUnplanned(stmt);
    } else if (HasSubqueryPredicate(stmt)) {
        why = "a block with a subquery predicate takes no plan";
    }
    if (why == nullptr) return Status::OK();
    return Status::NotImplemented(std::string("a plan for this statement is not implemented: ") +
                                  why);
}

}  // namespace kds::exec
