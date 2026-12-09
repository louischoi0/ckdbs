#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "kds/exec/set_expr.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/kept_parse.hpp"

// **The places a hole's value stands in a kept form** (TMPL-AB-001-S2, S3;
// `instructions/v3.6.0/workorder-tmpl-ab-001-a-body-kept-compiled.md` R2).
//
// A form is one execution's products kept for the next call of its statement
// (`exec/update_form.hpp`, `exec/insert_form.hpp`). What makes a patched form
// the products a compile of the new values would give `[quiet-wrong]` is the
// same for every kind, and is here:
//
// - **Every place a value can stand is found, or no form is kept.** A hole's
//   value carries its marker's byte through the compile
//   (`AstValue::byte_offset`, EA-R3), which is how a place is traced to its
//   hole (`FormSiteFinder`). Each hole is met exactly once in the statement
//   and at least once in the products; a hole met anywhere else, or not met -
//   folded away by a typer, say - keeps no form.
// - **A value is argument, never shape, at an admitted place.** Each site has
//   a class, and both the value the form was built with and every value
//   patched later are of it (`FormSitesAdmit`): the tuple key compared with
//   an integer of `[1, 2^48 - 1]`; an `int64` column or an `int64` operand
//   with an integer that did not wrap in the lexer; a `varchar` column or
//   operand with a string. For those the compile's coercion is the identity
//   and reads nothing of the value (`CoerceLiteralToColumn`'s integer and
//   text arms, `TypeSetExpression`'s `CoerceInto`), which the build checks
//   once more by comparing the place with the bound value. A date, timestamp,
//   decimal, bool, `char` or narrower integer place - where the compile
//   rewrites the literal or judges its range - keeps no form. A bare literal
//   of a row or a SET list is typed at the row's encode, not at the compile,
//   so its place takes any value.
// - **A value out of its site's class sends that execution to the compile**,
//   the form left as it was: the compile then refuses or reshapes as it
//   always did.
//
// **Protocol**: no lock and no atomic; a form's sites are its owner's.

namespace kds::exec {

enum class FormSiteClass : std::uint8_t {
    kAny,       // a bare literal's place, a WHERE condition's own value
    kTupleKey,  // compared with the tuple key
    kInt64,     // compared with an `int64` column, or an `int64` operand
    kString,    // compared with a `varchar` column
    kText,      // a `varchar` operand of an expression: a quoted string
};

struct FormSite {
    parser::AstValue* at = nullptr;
    std::uint32_t hole = 0;
    FormSiteClass klass = FormSiteClass::kAny;
};

// Why a statement kept no form: its shape, which no value changes, or a
// bound value out of its site's class.
enum class FormDecline : std::uint8_t { kShape, kValue };

// Whether each value is of its sites' classes.
bool FormSitesAdmit(const std::vector<FormSite>& sites,
                    const std::vector<parser::HoleValue>& values) noexcept;
// Writes each hole's value at its sites, each keeping its marker's byte. Only
// for values `FormSitesAdmit` passed.
void PatchFormSites(const std::vector<FormSite>& sites,
                    const std::vector<parser::HoleValue>& values);

// A form's sites, and the two things a later call does with them.
struct FormSites {
    std::vector<FormSite> sites;

    bool Admits(const std::vector<parser::HoleValue>& values) const noexcept {
        return FormSitesAdmit(sites, values);
    }
    void Patch(const std::vector<parser::HoleValue>& values) { PatchFormSites(sites, values); }
};

// The sites of one statement's products as its form's builder walks them:
// each hole's byte, and how often each was met in the statement and in the
// products.
class FormSiteFinder {
public:
    FormSiteFinder(const parser::BoundStatement& bound, std::vector<FormSite>& sites);

    // The hole whose marker stands at `byte`, or -1. A value the compile
    // built itself carries no byte.
    int HoleAt(std::uint32_t byte) const noexcept;
    void MetInStatement(int hole) { ++in_statement_[static_cast<std::size_t>(hole)]; }

    // A place of the products that holds `hole`'s value: false where the
    // compile did not leave it as written.
    bool Site(parser::AstValue* at, int hole, FormSiteClass klass);
    // A place the statement's own WHERE holds it at: patched with the
    // products, and no place of them.
    void StatementSite(parser::AstValue* at, int hole);

    // The holes of an expression as written, each met. False for a node whose
    // value is not the tree's own: a subquery, an aggregate, a query-grammar
    // node.
    bool StatementHoles(const parser::Expr& e);
    // The sites of a typed expression: each literal node that holds a hole's
    // value, typed `int64` or `varchar` by its context. False for any other.
    bool TypedSites(TypedSetExpr& n);

    // Every hole met once in the statement and somewhere in the products.
    bool AllCovered() const noexcept;
    // Whether the build's own values are of their sites' classes: where not,
    // this execution is one the compile judged and no form is made of it.
    bool BuiltOfItsClasses() const noexcept;

private:
    const parser::BoundStatement& bound_;
    const std::vector<std::uint32_t>& offsets_;
    std::vector<FormSite>& sites_;
    std::vector<std::uint32_t> in_statement_;
    std::vector<std::uint32_t> in_products_;
};

// The heap bytes a value's strings hold, and a typed expression's tree: what
// a form's bytes are summed from (R9).
std::size_t FormValueBytes(const parser::AstValue& v) noexcept;
std::size_t TypedExpressionBytes(const TypedSetExpr& expr);

// **The most bytes of forms one core keeps** (R9): 32 MiB. Derivation
// (`instructions/v3.6.0/tmpl-ab-001-s0-census.md` §6, measured on a spike at
// `55f069866`): the perf archive's whole template set - 100 NewOrder
// templates of 5 to 14 lines and the small bodies a mode registers - is about
// 10 MiB of compiled parts a core, its inserts' typed trees at most 11 MiB
// more and the kept WHEREs about 1 MiB, under 22 MiB together; 32 MiB holds
// that with half as much again. A form that would pass it is not kept and
// its statement compiles at every call, as before; nothing is evicted to
// make room - a moved catalog empties the core's forms and they fill again
// in call order.
inline constexpr std::size_t kFormBytesACore = std::size_t{32} << 20;

}  // namespace kds::exec
