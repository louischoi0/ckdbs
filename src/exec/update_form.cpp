#include "kds/exec/update_form.hpp"

#include <utility>

#include "kds/catalog/well_known.hpp"

// The headers argue every rule (`update_form.hpp`, `form_sites.hpp`); this
// file is the walk over an `UPDATE`'s products.

namespace kds::exec {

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

std::optional<std::vector<FormSite>> UpdateSitesOf(
    const catalog::TableAccess& access, const std::vector<parser::Assignment>& assignments,
    std::vector<parser::Condition>& where, UpdateForm::Parts& parts,
    const parser::BoundStatement& bound, FormDecline& why) {
    why = FormDecline::kShape;
    std::vector<FormSite> sites;
    FormSiteFinder finder(bound, sites);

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
        FormSiteClass klass;
        if (type_val == catalog::kTypeValInt64) {
            klass = pred.lhs.col_pos == 0 ? FormSiteClass::kTupleKey : FormSiteClass::kInt64;
        } else if (type_val == catalog::kTypeValVarchar && pred.lhs.col_pos != 0) {
            klass = FormSiteClass::kString;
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
                if (!finder.Site(&parts.values[i], h, FormSiteClass::kAny)) return std::nullopt;
            }
            continue;
        }
        if (compiled.expr == nullptr || !finder.StatementHoles(*written.expr)) {
            return std::nullopt;
        }
        // The tree is this form's own from here on; a compiled assignment
        // holds it `const` because nothing else may write it.
        if (!finder.TypedSites(const_cast<TypedSetExpr&>(*compiled.expr))) return std::nullopt;
    }
    // A hole the statement holds twice or not at all, or one the products
    // hold nowhere this walk reads - folded away by a typer, say - is not
    // one this form patches.
    if (!finder.AllCovered()) return std::nullopt;
    // The build's own values are of their sites' classes, or this execution
    // is one the compile judged and no form is made of it.
    if (!finder.BuiltOfItsClasses()) {
        why = FormDecline::kValue;
        return std::nullopt;
    }
    return sites;
}

std::size_t UpdateFormBytes(const UpdateForm& form) {
    const UpdateForm::Parts& parts = form.parts;
    std::size_t bytes = sizeof(UpdateForm);
    bytes += parts.assignments.capacity() * sizeof(CompiledAssignment);
    for (const CompiledAssignment& a : parts.assignments) {
        if (a.expr != nullptr) bytes += TypedExpressionBytes(*a.expr);
    }
    bytes += parts.values.capacity() * sizeof(parser::AstValue);
    for (const parser::AstValue& v : parts.values) bytes += FormValueBytes(v);
    bytes += parts.assigned.capacity() * sizeof(AssignedCell);
    bytes += parts.expression_bytes.capacity() * sizeof(std::uint32_t);
    bytes += parts.filter.rel_name.capacity();
    bytes += parts.filter.access_columns.capacity() * sizeof(std::uint16_t);
    bytes += parts.filter.residual.capacity() * sizeof(StepPredicate);
    for (const StepPredicate& p : parts.filter.residual) bytes += FormValueBytes(p.rhs.literal);
    bytes += form.where.capacity() * sizeof(parser::Condition);
    for (const parser::Condition& c : form.where) {
        bytes += c.col.qualifier.capacity() + c.col.name.capacity() + FormValueBytes(c.val) +
                 FormValueBytes(c.val_high) + c.rhs_col.qualifier.capacity() +
                 c.rhs_col.name.capacity();
    }
    bytes += form.sites.capacity() * sizeof(FormSite);
    return bytes;
}

}  // namespace kds::exec
