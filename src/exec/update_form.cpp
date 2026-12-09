#include "kds/exec/update_form.hpp"

#include <string>
#include <utility>

#include "kds/catalog/well_known.hpp"

// The header argues every rule; this file is the walks and the checks.

namespace kds::exec {

namespace {

using SiteClass = UpdateForm::SiteClass;

// The largest tuple key (invariant 11: 48 bits).
constexpr std::int64_t kMaxTupleKey = (std::int64_t{1} << 48) - 1;

// Whether `value` is of `klass`: what the compile leaves as written there
// and reads nothing of (the header).
bool OfClass(const parser::HoleValue& value, SiteClass klass) noexcept {
    const parser::AstValue& v = value.value;
    const bool integer = v.type == parser::ValueType::kInt && !parser::IntLiteralWrapped(v);
    switch (klass) {
        case SiteClass::kAny: return true;
        case SiteClass::kTupleKey: return integer && v.int_val >= 1 && v.int_val <= kMaxTupleKey;
        case SiteClass::kInt64: return integer;
        case SiteClass::kString: return v.type == parser::ValueType::kStr;
        // A bare number with a point is a string to the lexer and a numeric
        // to an expression's typer, which refuses it as text.
        case SiteClass::kText: return v.type == parser::ValueType::kStr && !value.bare_numeric;
    }
    return false;
}

// Whether the compile left `in_products` as the value bound into its hole.
bool AsWritten(const parser::AstValue& in_products, const parser::AstValue& bound) noexcept {
    return in_products.type == bound.type && in_products.int_val == bound.int_val &&
           in_products.str_val == bound.str_val && in_products.raw_int_text == bound.raw_int_text;
}

std::size_t ValueBytes(const parser::AstValue& v) noexcept {
    return v.str_val.capacity() + v.raw_int_text.capacity();
}

// The finder's state: each hole's byte, and how often each was met in the
// statement and in the products.
class Finder {
public:
    Finder(const parser::BoundStatement& bound, std::vector<UpdateForm::Site>& sites)
        : bound_(bound),
          offsets_(bound.kept->hole_offsets()),
          sites_(sites),
          in_statement_(offsets_.size(), 0),
          in_products_(offsets_.size(), 0) {}

    // The hole whose marker stands at `byte`, or -1. A value the compile
    // built itself carries no byte.
    int HoleAt(std::uint32_t byte) const noexcept {
        if (byte == 0) return -1;
        for (std::size_t h = 0; h < offsets_.size(); ++h) {
            if (offsets_[h] == byte) return static_cast<int>(h);
        }
        return -1;
    }
    void MetInStatement(int hole) { ++in_statement_[static_cast<std::size_t>(hole)]; }

    // A place of the products that holds `hole`'s value: false where the
    // compile did not leave it as written.
    bool Site(parser::AstValue* at, int hole, SiteClass klass) {
        const auto h = static_cast<std::size_t>(hole);
        if (!AsWritten(*at, bound_.values[h].value)) return false;
        sites_.push_back({at, static_cast<std::uint32_t>(h), klass});
        ++in_products_[h];
        return true;
    }
    // A place the statement's own WHERE holds it at: patched with the
    // products, and no place of them.
    void StatementSite(parser::AstValue* at, int hole) {
        sites_.push_back({at, static_cast<std::uint32_t>(hole), SiteClass::kAny});
    }

    // Every hole met once in the statement and somewhere in the products.
    bool AllCovered() const noexcept {
        for (std::size_t h = 0; h < offsets_.size(); ++h) {
            if (in_statement_[h] != 1 || in_products_[h] == 0) return false;
        }
        return true;
    }
private:
    const parser::BoundStatement& bound_;
    const std::vector<std::uint32_t>& offsets_;
    std::vector<UpdateForm::Site>& sites_;
    std::vector<std::uint32_t> in_statement_;
    std::vector<std::uint32_t> in_products_;
};

// The holes of a SET expression as written. False for a node whose value is
// not the tree's own: a subquery, an aggregate, a query-grammar node.
bool StatementHoles(const parser::Expr& e, Finder& finder) {
    if (e.kind == parser::Expr::Kind::kSubquery || e.kind == parser::Expr::Kind::kAggregate ||
        e.subquery != nullptr || e.query != nullptr) {
        return false;
    }
    if (e.kind == parser::Expr::Kind::kLiteral) {
        if (const int h = finder.HoleAt(e.literal.byte_offset); h >= 0) finder.MetInStatement(h);
    }
    if (e.lhs != nullptr && !StatementHoles(*e.lhs, finder)) return false;
    if (e.rhs != nullptr && !StatementHoles(*e.rhs, finder)) return false;
    for (const auto& arg : e.args) {
        if (arg != nullptr && !StatementHoles(*arg, finder)) return false;
    }
    return true;
}

// The sites of a typed SET expression: each literal node that holds a hole's
// value, typed `int64` or `varchar` by its context. False for any other.
bool TypedSites(TypedSetExpr& n, Finder& finder) {
    if (n.kind == parser::Expr::Kind::kSubquery) return false;
    if (n.kind == parser::Expr::Kind::kLiteral) {
        if (const int h = finder.HoleAt(n.literal.byte_offset); h >= 0) {
            if (!n.type.concrete()) return false;
            SiteClass klass;
            if (n.type.type_val == catalog::kTypeValInt64) {
                klass = SiteClass::kInt64;
            } else if (n.type.type_val == catalog::kTypeValVarchar) {
                klass = SiteClass::kText;
            } else {
                return false;
            }
            if (!finder.Site(&n.literal, h, klass)) return false;
        }
    }
    if (n.lhs != nullptr && !TypedSites(*n.lhs, finder)) return false;
    if (n.rhs != nullptr && !TypedSites(*n.rhs, finder)) return false;
    for (const auto& arg : n.args) {
        if (arg != nullptr && !TypedSites(*arg, finder)) return false;
    }
    return true;
}

}  // namespace

bool UpdateForm::Admits(const std::vector<parser::HoleValue>& values) const noexcept {
    for (const Site& site : sites) {
        if (site.hole >= values.size() || !OfClass(values[site.hole], site.klass)) return false;
    }
    return true;
}

void UpdateForm::Patch(const std::vector<parser::HoleValue>& values) {
    for (const Site& site : sites) {
        const std::uint32_t at = site.at->byte_offset;
        *site.at = values[site.hole].value;
        site.at->byte_offset = at;  // the marker's byte (EA-R3)
    }
}

void FillUpdateSlots(const std::vector<parser::Assignment>& assignments, UpdateForm::Parts& parts) {
    const std::vector<CompiledAssignment>& compiled = parts.assignments;
    parts.values.resize(compiled.size());
    parts.assigned.reserve(compiled.size());
    parts.expression_bytes.assign(compiled.size(), 0);
    for (std::size_t i = 0; i < compiled.size(); ++i) {
        if (compiled[i].expr == nullptr) {
            parts.values[i] = assignments[i].val;
        } else {
            parts.expression_bytes[i] = assignments[i].expr->byte_offset;
        }
        if (!compiled[i].key) parts.assigned.push_back({compiled[i].column_no, &parts.values[i]});
    }
}

std::optional<std::vector<UpdateForm::Site>> UpdateSitesOf(
    const catalog::TableAccess& access, const std::vector<parser::Assignment>& assignments,
    std::vector<parser::Condition>& where, UpdateForm::Parts& parts,
    const parser::BoundStatement& bound, UpdateFormDecline& why) {
    why = UpdateFormDecline::kShape;
    std::vector<UpdateForm::Site> sites;
    Finder finder(bound, sites);

    // ---- The filter: a walk's residual of plain comparisons, nothing else
    //
    // `CompileWhere` sets no key, range, Cabin, index, build or key set on a
    // write's filter today (the arms are derived from the residual at each
    // execution); they are refused here so that a compile that starts to
    // set one keeps no form until its sites are traced.
    const Step& filter = parts.filter;
    if (filter.kind != AccessKind::kScan || filter.key.has_value() || filter.range.has_value() ||
        filter.cabin.has_value() || filter.index.has_value() || filter.build.has_value() ||
        filter.key_set.has_value() || !filter.sub_chains.empty() || !filter.fn_residual.empty() ||
        !filter.bool_residual.empty()) {
        return std::nullopt;
    }
    for (parser::Condition& cond : where) {
        if ((cond.kind != parser::PredicateKind::kCompareValue &&
             cond.kind != parser::PredicateKind::kBetween) ||
            cond.val_expr != nullptr || cond.val_high_expr != nullptr ||
            cond.lhs_fn.has_value() || cond.rhs_fn.has_value() || cond.subquery != nullptr ||
            cond.tree != nullptr) {
            return std::nullopt;
        }
        for (parser::AstValue* v : {&cond.val, &cond.val_high}) {
            if (const int h = finder.HoleAt(v->byte_offset); h >= 0) {
                finder.MetInStatement(h);
                finder.StatementSite(v, h);
            }
        }
    }
    const auto& columns = access.schema.columns;
    for (StepPredicate& pred : parts.filter.residual) {
        if (pred.rhs.kind != OperandKind::kLiteral) continue;
        const int h = finder.HoleAt(pred.rhs.literal.byte_offset);
        if (h < 0) continue;
        if (pred.lhs.up != 0 || pred.lhs.rel_slot != 0 || pred.lhs.col_pos >= columns.size()) {
            return std::nullopt;
        }
        const std::uint32_t type_val = columns[pred.lhs.col_pos].type_val;
        SiteClass klass;
        if (type_val == catalog::kTypeValInt64) {
            klass = pred.lhs.col_pos == 0 ? SiteClass::kTupleKey : SiteClass::kInt64;
        } else if (type_val == catalog::kTypeValVarchar && pred.lhs.col_pos != 0) {
            klass = SiteClass::kString;
        } else {
            return std::nullopt;
        }
        if (!finder.Site(&pred.rhs.literal, h, klass)) return std::nullopt;
    }

    // ---- The SET list ------------------------------------------------------
    if (assignments.size() != parts.assignments.size() ||
        parts.values.size() != assignments.size() ||
        parts.expression_bytes.size() != assignments.size()) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < assignments.size(); ++i) {
        const parser::Assignment& written = assignments[i];
        const CompiledAssignment& compiled = parts.assignments[i];
        // A foreign-key column's value is hoisted at the compile - its
        // constant folded there, where a fold that fails for one call's
        // values leaves none and succeeds for another's - and a key
        // assignment moves its row.
        if (compiled.constant.has_value() || compiled.key) return std::nullopt;
        for (const catalog::ForeignKeyRef& fk : access.fkeys_out) {
            if (fk.column_no == compiled.column_no) return std::nullopt;
        }
        if (written.expr == nullptr) {
            if (compiled.expr != nullptr) return std::nullopt;
            if (const int h = finder.HoleAt(written.val.byte_offset); h >= 0) {
                finder.MetInStatement(h);
                if (!finder.Site(&parts.values[i], h, SiteClass::kAny)) return std::nullopt;
            }
            continue;
        }
        if (compiled.expr == nullptr || !StatementHoles(*written.expr, finder)) {
            return std::nullopt;
        }
        // The tree is this form's own from here on; a compiled assignment
        // holds it `const` because nothing else may write it.
        if (!TypedSites(const_cast<TypedSetExpr&>(*compiled.expr), finder)) return std::nullopt;
    }
    // A hole the statement holds twice or not at all, or one the products
    // hold nowhere this walk reads - folded away by a typer, say - is not
    // one this form patches.
    if (!finder.AllCovered()) return std::nullopt;
    // The build's own values are of their sites' classes, or this execution
    // is one the compile judged and no form is made of it.
    for (const UpdateForm::Site& site : sites) {
        if (!OfClass(bound.values[site.hole], site.klass)) {
            why = UpdateFormDecline::kValue;
            return std::nullopt;
        }
    }
    return sites;
}

std::size_t TypedExpressionBytes(const TypedSetExpr& expr) {
    std::size_t bytes = sizeof(TypedSetExpr) + ValueBytes(expr.literal) +
                        expr.args.capacity() * sizeof(std::unique_ptr<TypedSetExpr>);
    if (expr.lhs != nullptr) bytes += TypedExpressionBytes(*expr.lhs);
    if (expr.rhs != nullptr) bytes += TypedExpressionBytes(*expr.rhs);
    for (const auto& arg : expr.args) {
        if (arg != nullptr) bytes += TypedExpressionBytes(*arg);
    }
    return bytes;
}

std::size_t UpdateFormBytes(const UpdateForm& form) {
    const UpdateForm::Parts& parts = form.parts;
    std::size_t bytes = sizeof(UpdateForm);
    bytes += parts.assignments.capacity() * sizeof(CompiledAssignment);
    for (const CompiledAssignment& a : parts.assignments) {
        if (a.expr != nullptr) bytes += TypedExpressionBytes(*a.expr);
    }
    bytes += parts.values.capacity() * sizeof(parser::AstValue);
    for (const parser::AstValue& v : parts.values) bytes += ValueBytes(v);
    bytes += parts.assigned.capacity() * sizeof(AssignedCell);
    bytes += parts.expression_bytes.capacity() * sizeof(std::uint32_t);
    bytes += parts.filter.rel_name.capacity();
    bytes += parts.filter.access_columns.capacity() * sizeof(std::uint16_t);
    bytes += parts.filter.residual.capacity() * sizeof(StepPredicate);
    for (const StepPredicate& p : parts.filter.residual) bytes += ValueBytes(p.rhs.literal);
    bytes += form.where.capacity() * sizeof(parser::Condition);
    for (const parser::Condition& c : form.where) {
        bytes += c.col.qualifier.capacity() + c.col.name.capacity() + ValueBytes(c.val) +
                 ValueBytes(c.val_high) + c.rhs_col.qualifier.capacity() +
                 c.rhs_col.name.capacity();
    }
    bytes += form.sites.capacity() * sizeof(UpdateForm::Site);
    return bytes;
}

}  // namespace kds::exec
