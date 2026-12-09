#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/exec/form_sites.hpp"
#include "kds/exec/functions.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/kept_parse.hpp"

// **A templated transaction's `INSERT ... VALUES`, kept typed**
// (TMPL-AB-001-S3,
// `instructions/v3.6.0/workorder-tmpl-ab-001-a-body-kept-compiled.md` H3, R2;
// `docs/spec/template.md` §6).
//
// An `INSERT` compiles to no structure. What one execution makes before its
// row's pipeline is the statement's AST with its holes filled, each `VALUES`
// expression typed for its column, and each folded into its position of the
// row. A **form** is the statement's one row and those typed trees as one
// execution left them, with the places each hole's value stands in them
// (`FormSite`). A later execution writes its own values into those places,
// folds each tree again and hands the row to the same pipeline, with no
// parse filled, no statement copied and nothing typed.
//
// **Why the patched row is the one a fresh typing and fold would give**
// `[quiet-wrong]` is `exec/form_sites.hpp`'s argument. What is an `INSERT`'s
// own of it:
//
// - A bare value of the row is typed by nothing before the row's encode, so
//   its place takes any value (`kAny`): the named key's range, an embedded or
//   hashed key, the foreign-key, unique, transition and assertion checks and
//   the encode all read the patched row, at every execution, as they read a
//   filled parse's.
// - A hole inside a `VALUES` expression stands in that expression's typed
//   tree, admitted as an `int64` or a `varchar` operand only.
// - **The fold runs at every execution, in the statement's order**
//   (`Fold`), so a value's refusal - a division by zero, an overflow - is
//   this call's and the first one the statement's order meets, as before.
// - **No form** for a statement of more than one row, an `ON CONFLICT`
//   clause (its `RETURNING` is not the row the statement built), `INSERT ...
//   SELECT`, or a KWP load's rows.
//
// **What a form does not cover is asked at every execution, as before**:
// the relation's name and borrow, its table access, the write's admission
// and intention, the column list's resolution and the row's reshape
// (`NormalizeInsertRows`), and the whole of the row's pipeline.
//
// **Protocol**: no lock and no atomic. A form belongs to one core's
// dispatcher and is patched and folded in place by the execution about to
// run from it. **One execution runs from a form at a time**, by construction:
// `CommandDispatcher::InsertParsed` is a plain function - a wait ends it and
// the statement is dispatched again, patching and folding again - and
// nothing it calls runs an `INSERT` of a call's body.

namespace kds::exec {

struct InsertForm : FormSites {
    // One `VALUES` expression typed for its column: the row position its
    // value is folded into and its first byte in the statement, which the
    // folded value carries.
    struct Expression {
        std::size_t col = 0;
        std::uint32_t byte = 0;
        std::unique_ptr<TypedSetExpr> typed;
    };

    // The statement less its expressions' trees: the relation as written,
    // the column list, the `RETURNING` list, and its one row - a bare
    // value's place patched, an expression's overwritten by each `Fold`.
    parser::InsertStmt head;
    std::vector<Expression> expressions;

    // Each expression evaluated into its position of the row, in the
    // statement's order; the first failure is the statement's refusal.
    Status Fold(const StatementContext& context);
};

// One execution's products made a form, or why the statement keeps none (the
// header). `written` is the statement with its holes filled with `bound`'s
// values, as its typing read it; `typed` is every `VALUES` expression of it
// typed, in the statement's order.
std::optional<InsertForm> MakeInsertForm(const parser::InsertStmt& written,
                                         std::vector<InsertForm::Expression> typed,
                                         const parser::BoundStatement& bound, FormDecline& why);

// The heap bytes a form's row, trees and sites hold as it is built, and
// itself (R9): what a core's ceiling counts. Not counted: the head's names,
// column list and `RETURNING` list, and a string a later call patches in
// longer than the one counted here.
std::size_t InsertFormBytes(const InsertForm& form);

}  // namespace kds::exec
