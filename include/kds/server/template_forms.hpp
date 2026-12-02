#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "kds/catalog/catalog.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/exec/template_table.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/kept_parse.hpp"
#include "kds/txn/manager.hpp"
#include "kds/wire/row_codec.hpp"

// **A templated transaction's body statement, kept compiled** (GB-S4,
// `instructions/v3.2.0/workorder-gb-template-read-modify-write.md` §5.6,
// `docs/spec/template.md` §6a).
//
// A call's body statement compiles what an unregistered statement compiles.
// For the kinds below, the products of that compile are kept and the next
// call of the template on this core runs from them, each hole's value put
// where the compile put the literal it was compiled with.
//
// **What a form is keyed by** (GB-R9, `[quiet-wrong]`): a `TemplateForms` is
// one template's under one definition and one catalog state.
//
//   - **The definition's identity** (`owner`). A definition is read from the
//     template's newest row - its statements, its stored plans, its
//     revision - under the instance's schema word, and is never changed
//     (`exec/template_table.hpp`); `CREATE`, `ALTER ... REPLAN` and `DROP
//     TEMPLATE` move the word, so a row that changed is another definition.
//   - **The instance's schema word**, which every core's DDL moves before
//     its `X` is released (`catalog.md` CT2), and **this core's catalog
//     version**, the one a catalog with no instance word moves: both as
//     they stood when the forms were made, compared at every use after the
//     statement has declared its relation (EU-R2's order). Any DDL of the
//     instance therefore drops every form: coarser than a template's own
//     relations, never wrong (`known-gaps.md` KG-483).
//   - **No view minted**: a form is neither kept nor served while a
//     transaction holds uncommitted DDL (`CommandDispatcher::ViewFor`).
//   - The namespace is the template's, the only one it is called from; the
//     statement's plan clause is part of the definition's text, and an
//     administrator's plan is asked at every execution, never kept.
//
// **Where a hole's value goes** (GB-R10, `[quiet-wrong]`). A form is kept
// only where every hole of the statement is in a place this file reads, and
// each place takes the new value through the routine the compile took the
// literal through - so what a form answers is what a compile of the bound
// statement produces, value for value, or the form is not used:
//
//   - a `WHERE` conjunct that is a plain comparison of one of the
//     relation's columns with the hole: the value is coerced to that
//     column by `exec::CoerceLiteralToColumn`, `CoercePredicate`'s routine;
//   - a `SET` value's literal whose every ancestor in the expression is
//     `+ - * / %` or a sign: the value is typed by `exec::RetypeSetLiteral`
//     to the type the typer gave the node, and only where it is the kind of
//     literal - integer, numeric, string - the form was typed with (under
//     `*` and `/` an integer beside a decimal is a scalar and a numeric is
//     not, so the kind is shape);
//   - a bare `SET c = <hole>`, which the statement reads from its parse at
//     every execution and no form holds.
//
// Anything else keeps no form: a subquery, a function or boolean conjunct,
// `LIKE`, a hole under a `CAST`, a `CASE`, a function's argument (a
// `ROUND`'s places are part of its type) or a comparison, a foreign key
// column's assignment (its constant is folded at the compile), a hole found
// nowhere. A value the routine refuses, or of another kind, sends that one
// execution to its compile, whose refusal is the statement's.
//
// **Protocol**: no lock and no atomic. A dispatcher's forms are its core's
// alone, and a call is one core's for its length. A form is patched in
// place before each use and read only inside the synchronous statement
// that patched it; `in_use` keeps a statement entered again beneath itself
// from being served the same form.

namespace kds::server {

// A keyed `UPDATE`'s compile: `exec::CompileWhere`'s step and
// `exec::CompileAssignments`' list.
struct KeptUpdateForm {
    catalog::Oid oid = 0;
    exec::Step where;
    std::vector<exec::CompiledAssignment> assignments;

    struct WhereSlot {
        std::uint32_t residual = 0;  // index into `where.residual`
        std::uint32_t hole = 0;
    };
    struct SetSlot {
        exec::TypedSetExpr* node = nullptr;  // a literal of `assignments`' trees
        std::uint32_t hole = 0;
        exec::SetType want;                  // the type the typer gave it
        exec::SetType::Kind as = exec::SetType::Kind::kNull;  // the literal's kind
    };
    std::vector<WhereSlot> where_slots;
    std::vector<SetSlot> set_slots;
    bool in_use = false;
};

// A write's `RETURNING` list, typed over its relation's columns: no hole
// stands in one (`parser/kept_parse.hpp`), so nothing of it is a call's.
struct KeptReturningForm {
    catalog::Oid oid = 0;
    // What the statement's kind writes to the trail, and whether an `ON
    // CONFLICT DO UPDATE` arm writes overwrites beside it.
    txn::TrailAction wrote = txn::TrailAction::kInsert;
    bool also_overwrites = false;
    std::vector<std::unique_ptr<exec::TypedSetExpr>> items;
    std::vector<wire::FieldDescription> fields;
    std::vector<std::uint32_t> wire_types;
};

// One body statement's forms. A `*_declined` flag says the statement's
// shape keeps none under this definition and catalog state, so the question
// is asked once and not at every call.
struct TemplateStatementForms {
    std::unique_ptr<KeptUpdateForm> update;
    bool update_declined = false;
    std::unique_ptr<KeptReturningForm> returning;
    bool returning_declined = false;
};

struct TemplateForms {
    std::shared_ptr<const exec::KeptTemplate> owner;
    std::uint64_t catalog_version = 0;
    std::vector<TemplateStatementForms> statements;  // one per body statement

    std::size_t kept() const noexcept {
        std::size_t n = 0;
        for (const TemplateStatementForms& s : statements) {
            n += (s.update != nullptr ? 1 : 0) + (s.returning != nullptr ? 1 : 0);
        }
        return n;
    }
};

// Whether `form` - holding a compile of `stmt`, the statement `bound` fills,
// over `access` - may be kept, and its slots if so (the header's rules).
// False leaves `form` usable for the execution that compiled it.
bool AdmitUpdateForm(KeptUpdateForm& form, const catalog::TableAccess& access,
                     const parser::UpdateStmt& stmt, const parser::BoundStatement& bound);

// `bound`'s values into every slot of `form`. False where a value is not one
// its slot takes: the form is then not to be used for this execution, and
// the next patch writes every slot again.
bool PatchUpdateForm(KeptUpdateForm& form, const catalog::TableAccess& access,
                     const parser::BoundStatement& bound);

}  // namespace kds::server
