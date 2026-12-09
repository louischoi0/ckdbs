#include "kds/exec/insert_form.hpp"

#include <utility>

// The headers argue every rule (`insert_form.hpp`, `form_sites.hpp`); this
// file is the walk over an `INSERT`'s row and its typed trees.

namespace kds::exec {

Status InsertForm::Fold(const StatementContext& context) {
    std::vector<parser::AstValue>& row = head.rows.front();
    for (const Expression& e : expressions) {
        auto value = EvaluateSetExpression(*e.typed, {}, context);
        if (!value.ok()) return value.status();
        value.value().byte_offset = e.byte;
        row[e.col] = std::move(value.value());
    }
    return Status::OK();
}

std::optional<InsertForm> MakeInsertForm(const parser::InsertStmt& written,
                                         std::vector<InsertForm::Expression> typed,
                                         const parser::BoundStatement& bound, FormDecline& why) {
    why = FormDecline::kShape;
    // One row of the statement's own, placed by the plain pipeline. An
    // expression whose position reaches no column was typed by nothing (the
    // arity refusal answers its row), so the counts then differ.
    if (written.rows.size() != 1 || written.select != nullptr || written.on_conflict_do_nothing ||
        written.on_conflict_do_update || written.described.oid != 0 ||
        typed.size() != written.value_exprs.size()) {
        return std::nullopt;
    }
    InsertForm form;
    form.head.table_name = written.table_name;
    form.head.schema = written.schema;
    form.head.table_byte_offset = written.table_byte_offset;
    form.head.columns = written.columns;
    form.head.columns_byte_offset = written.columns_byte_offset;
    form.head.rows.push_back(written.rows.front());
    form.head.returning = written.returning;
    form.expressions = std::move(typed);
    // The row is not resized from here on: its sites point into it.
    std::vector<parser::AstValue>& row = form.head.rows.front();

    FormSiteFinder finder(bound, form.sites);
    // An expression's position holds a placeholder carrying the expression's
    // first byte, which may be a hole's: it is no place of that hole.
    std::vector<bool> folded(row.size(), false);
    for (std::size_t i = 0; i < written.value_exprs.size(); ++i) {
        const parser::InsertStmt::ValueExpr& as_written = written.value_exprs[i];
        InsertForm::Expression& e = form.expressions[i];
        if (as_written.row != 0 || as_written.col >= row.size() || e.col != as_written.col ||
            e.typed == nullptr || folded[e.col] || !finder.StatementHoles(*as_written.expr) ||
            !finder.TypedSites(*e.typed)) {
            return std::nullopt;
        }
        folded[e.col] = true;
    }
    for (std::size_t c = 0; c < row.size(); ++c) {
        if (folded[c]) continue;
        if (const int h = finder.HoleAt(row[c].byte_offset); h >= 0) {
            finder.MetInStatement(h);
            if (!finder.Site(&row[c], h, FormSiteClass::kAny)) return std::nullopt;
        }
    }
    // A hole the statement holds twice or not at all, or one the trees hold
    // nowhere this walk reads - folded away by a typer, say - is not one
    // this form patches.
    if (!finder.AllCovered()) return std::nullopt;
    if (!finder.BuiltOfItsClasses()) {
        why = FormDecline::kValue;
        return std::nullopt;
    }
    return form;
}

std::size_t InsertFormBytes(const InsertForm& form) {
    std::size_t bytes = sizeof(InsertForm);
    bytes += form.head.rows.capacity() * sizeof(std::vector<parser::AstValue>);
    for (const std::vector<parser::AstValue>& row : form.head.rows) {
        bytes += row.capacity() * sizeof(parser::AstValue);
        for (const parser::AstValue& v : row) bytes += FormValueBytes(v);
    }
    bytes += form.expressions.capacity() * sizeof(InsertForm::Expression);
    for (const InsertForm::Expression& e : form.expressions) {
        bytes += TypedExpressionBytes(*e.typed);
    }
    bytes += form.sites.capacity() * sizeof(FormSite);
    return bytes;
}

}  // namespace kds::exec
