#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "kds/catalog/catalog.hpp"
#include "kds/exec/form_sites.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/kept_parse.hpp"

// **A templated transaction's keyed `UPDATE`, kept compiled** (TMPL-AB-001-S2,
// `instructions/v3.6.0/workorder-tmpl-ab-001-a-body-kept-compiled.md` H1, R2;
// `docs/spec/template.md` §6).
//
// One execution of an `UPDATE` compiles its SET list and its WHERE into the
// products below (`Parts`) and reads its statement's WHERE again for the key
// window and the declared range. A **form** is those products and that WHERE
// as one compile left them, with **the places each hole's value stands in
// them** (`FormSite`). A later execution of the statement by another call
// writes its own values into those places and runs, with no parse filled and
// nothing compiled.
//
// **Why the patched products are what a compile of the new values would
// give** `[quiet-wrong]` is `exec/form_sites.hpp`'s argument (R2: a hole is
// patched only where the compile left it as written). What is an `UPDATE`'s
// own of it:
//
// - `UpdateSitesOf` admits a statement only where its filter is a walk's
//   residual of plain comparisons and nothing else - no key, range, key set,
//   Cabin, index, build, sub-chain, function or boolean conjunct, the members
//   of `Step` that hold a value in another form - where no SET value is a
//   foreign-key column's (its parent is hoisted from a constant the compile
//   folds) and none assigns the key;
// - a WHERE hole stands in the residual, a bare SET hole in its value slot, a
//   hole inside a SET expression in that expression's typed tree.
//
// **What a form does not cover is asked at every execution, as before**: the
// relation's name and borrow, its table access, the write's admission, the
// assertion registry, the point key and the key window (re-derived from the
// patched filter and WHERE), the plan an administrator gave the shape.
// Whether the catalog is the one the form was compiled under is the
// keeper's to know (`CommandDispatcher::KeptForms`).
//
// **Protocol**: no lock and no atomic. A form belongs to one core's
// dispatcher and is patched in place by the execution about to run from it.
// **One execution runs from a form at a time**, by construction: an `UPDATE`
// neither parks nor yields inside one run of its statement function - a wait
// or a slice's end ends the run, and the statement is dispatched again and
// patches again - and nothing a run from a form calls runs an `UPDATE` (a
// SET subquery keeps no form; an `ON CONFLICT` arm is handed none).

namespace kds::exec {

struct UpdateForm : FormSites {
    // One compile's products, as `CommandDispatcher::UpdateParsed` holds them
    // for one execution.
    struct Parts {
        std::vector<CompiledAssignment> assignments;
        // One value an assignment: a bare literal's, or the slot its
        // expression's value is written into for the row in hand.
        std::vector<parser::AstValue> values;
        // The cells a row's new image re-encodes, pointing into `values`.
        std::vector<AssignedCell> assigned;
        // Each expression's first byte in the statement, 0 for a bare
        // literal: what an evaluation's refusal names.
        std::vector<std::uint32_t> expression_bytes;
        Step filter;
    };

    Parts parts;
    // The statement's WHERE as the compile read it: what the key window and
    // the declared range are folded from.
    std::vector<parser::Condition> where;
};

// `parts`' value slots, assigned cells and expression bytes, from its compiled
// assignments and the statement's own (`CommandDispatcher::UpdateParsed`). A
// bare literal's slot is filled once, here; an expression's is overwritten
// for every row. `assigned` names the cells a row's new image re-encodes,
// pointing into `values`: a key cell is never one of them (KEY-AA-001).
void FillUpdateSlots(const std::vector<parser::Assignment>& assignments, UpdateForm::Parts& parts);

// The sites of one compile's products, or why it keeps no form (the header).
// `assignments` and `where` are the statement's own, its holes filled with
// `bound`'s values, as the compile read them; `parts` what it compiled them
// to. The sites point into `parts` and `where`, and stay true when either is
// moved whole (a vector's elements and a tree's nodes do not move with it).
std::optional<std::vector<FormSite>> UpdateSitesOf(
    const catalog::TableAccess& access, const std::vector<parser::Assignment>& assignments,
    std::vector<parser::Condition>& where, UpdateForm::Parts& parts,
    const parser::BoundStatement& bound, FormDecline& why);

// The heap bytes a form's own containers hold as it is built, and itself
// (R9): what a core's ceiling counts. A string a later call patches in may
// be longer than the one counted here; nothing counts it again.
std::size_t UpdateFormBytes(const UpdateForm& form);

}  // namespace kds::exec
