#pragma once

#include <functional>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/parser/token.hpp"
#include "kds/storage/page_store.hpp"

namespace kds::wal {
class WalManager;
}

// Templated transactions (FQ-S1, `docs/spec/template.md`): `sys.templates`,
// the sixth declaration relation (`declaration_relation.hpp`; oid 176, root
// page 21), and the reading of a template's source.
//
// A row's `name` is the template's, unique in the instance; its `aux` the
// namespace the template was created in, whose unqualified names its body
// means; its `source_text` a head line and the `CREATE TEMPLATE` statement
// verbatim. The parsed form is recovered by `ParseTemplate`, at every call
// (FQ-R3: the stored source is the authority, and FQ-S1 keeps nothing
// compiled).
//
// **The head line is what registration bound** (GB-S1):
//
//   v1 oids=<o>,<o> unbound=<n>\n
//
// `oids` are the relations and views the body's statements were bound to
// when each was compiled at `CREATE TEMPLATE`, each once, in the order met;
// `unbound` counts the statements registration could not bind (a `SELECT`
// the query layer answers, an `INSERT ... SELECT`, an `UPDATE` whose `SET`
// holds a subquery), whose relations no oid stands for. A row with no head
// is one registered before GB-S1: nothing of it was bound. **No superblock
// version moves for the head** (`plan_catalog.hpp`'s `by=` precedent): the
// relation's row is unchanged, and a build that does not know the head
// cannot parse the text and refuses the template's calls - a refusal, never
// another body.
//
// **The plan fixed and stored** (GB-S3, `template.md` §4b). Since GB-S3 the
// head is
//
//   v2 oids=<o>,<o> unbound=<n> rev=<r> plans=<k> indexes=<name>,<name>\n
//   <ordinal> <by> <clause>\n                                  (k lines)
//
// `rev` is the row's revision, 1 at `CREATE TEMPLATE` and one more at each
// `ALTER TEMPLATE ... REPLAN`; each plan line is a statement's ordinal (from
// 1), who set its plan (`registration`, `replan`, `admin`) and the `PLAN
// (...)` clause the statement runs under, which `ApplyTemplatePlans` puts in
// the statement's text where its own clause stands or would; `indexes` are
// the indexes the row holds in place - one a clause pins by name, and the
// unique index a carrying statement's one row is proved by (GB-R2). A `v1`
// head reads as before, with no plan; no superblock version moves.
//
// **Carriage and the guard** (GB-S2, `template.md` §4a). A body statement
// may bind **carried names**: `SELECT <columns> INTO $a, ... FROM ... FOR
// UPDATE` and `<write> RETURNING <columns> INTO $a, ...`, each name one
// column of the one row the statement holds. A carried name shares the
// parameters' sigil and their one name space (GB-Q2): in a hole, an index
// below `parameters.size()` is a parameter and one at or above it carried
// name `index - parameters.size()`. A name is bound once, by one statement,
// and read only by later ones (GB-R3). `CHECK (<predicate>)` is a statement
// of its own kind: it reads parameters and carried names and no row. The
// `INTO` clause is blanked out of the statement's `text`, byte for byte, so
// a byte of the text is still its byte of the source.
//
// A write commits at its statement (`kBootstrapXid`), as every declaration
// does, so `CREATE TEMPLATE` and `DROP TEMPLATE` are autocommit only.
//
// **A statement that is not `CALL`, `CREATE TEMPLATE`, `DROP TEMPLATE`, a
// `DROP TABLE`, a `DROP VIEW` or an `ALTER TABLE` never reads this relation**
// (FQ-R7).
//
// Concurrency: no state of its own. The row functions take what
// `declaration_relation.hpp` takes; the parsing functions are pure.

namespace kds::exec {

// FQ-Q7's bounds.
inline constexpr std::size_t kMaxTemplateStatements = 64;
inline constexpr std::size_t kMaxTemplateParameters = 16;
// Carried names a body binds, over all its statements (GB-S2): two a
// statement at FQ-Q7's 16 parameters' scale, and a hole's index stays far
// inside its `uint16_t`.
inline constexpr std::size_t kMaxTemplateCarried = 32;

// What literal a parameter's declared type admits as an argument. The
// statement the value lands in types it against its column, with no implicit
// conversion, as it types a literal a client wrote; this is the argument's
// lexical class only.
enum class TemplateValueClass : std::uint8_t {
    kInteger,  // int8, int16, int32, int64: an integer literal
    kDecimal,  // decimal, decimal128: an integer or a numeric literal
    kFloat,    // float64: an integer, a numeric or a string literal
    kString,   // char, varchar, date, timestamp, uuid, interval, bytea, vector: a string literal
    kBool,     // bool: TRUE or FALSE
};

struct TemplateParameter {
    std::string name;  // as written, without the sigil
    std::string type;  // as written, with its arguments: `decimal(18,2)`
    TemplateValueClass value_class = TemplateValueClass::kInteger;
    std::uint32_t dimensions = 0;  // a `vector(N)`'s N, 0 for every other type
    std::uint32_t byte_offset = 0;
};

enum class TemplateStatementKind : std::uint8_t { kInsert, kUpdate, kDelete, kSelect, kCheck };

// A name a body statement binds with `INTO` (GB-S2).
struct TemplateCarried {
    std::string name;             // as written, without the sigil
    std::uint16_t statement = 0;  // the body statement that binds it
};

struct TemplateStatement {
    // One `$name` in `text`.
    struct Hole {
        std::uint32_t at = 0;      // of the sigil, in `text`
        std::uint32_t length = 0;  // the sigil and the name
        // Below the template's parameter count, a parameter; else carried
        // name `parameter - parameters.size()`.
        std::uint16_t parameter = 0;
    };

    TemplateStatementKind kind = TemplateStatementKind::kSelect;
    // An `INSERT`, an `UPDATE` or a `DELETE`: what needs the read-write rank
    // and what a call's `rows_affected` counts.
    bool row_write() const noexcept {
        return kind == TemplateStatementKind::kInsert || kind == TemplateStatementKind::kUpdate ||
               kind == TemplateStatementKind::kDelete;
    }
    // The carried names it binds, as indices into `TemplateDef::carried`, in
    // its `INTO` list's order; empty where it carries nothing.
    std::vector<std::uint16_t> into;
    // Of the `INTO` word, in the stored source; 0 where there is none.
    std::uint32_t into_byte = 0;
    // `INTO ... OPTIONAL` (TMPL-AA-001-S2, `template.md` §4a): a statement
    // that finds no row binds nothing and the call goes on. A statement that
    // reads a name not bound - one such a statement left unbound, or one a
    // statement not run would have bound - is not run (R2).
    bool into_optional = false;
    // `UPDATE ... RETURNING SUM(col) INTO $x` (TMPL-AA-001-S4): the one name
    // is the `int64` sum of `col` over the rows written; `SUM(` and `)` are
    // blanked out of `text`, which returns the column.
    bool into_sum = false;
    // Whether a hole of it is a carried name's.
    bool reads_carried = false;
    // A `SELECT` carrying `FOR UPDATE`: its call's transaction is READ WRITE.
    bool locking = false;
    // Of the statement's first token, in the stored source.
    std::uint32_t byte_offset = 0;
    // As stored, from its first token to before its `;` - but a stored
    // plan's clause, which `ApplyTemplatePlans` writes in (below).
    std::string text;
    std::vector<Hole> holes;  // ascending by `at`

    // **The statement's plan clause** (GB-S3). `takes_plan`: whether a
    // `PLAN (...)` clause stands in a statement of this kind - an `UPDATE`,
    // a `DELETE`, a `SELECT` that neither locks nor carries. The clause in
    // force is `text[plan_at, plan_at + plan_length)`: the statement's own,
    // or the stored one put in its place; with none, `plan_length` is 0 and
    // `plan_at` is where one would stand (before a write's `RETURNING`, else
    // the text's end).
    bool takes_plan = false;
    std::uint32_t plan_at = 0;
    std::uint32_t plan_length = 0;
    // Who set the clause in force: `written` for the statement's own, a
    // stored plan's setter, empty with none.
    std::string plan_by;
    // Set by `ApplyTemplatePlans`: from `plan_at` on, `text` is not the
    // source's bytes - `plan_source_length` of the source's (its own clause,
    // or none) stand where `plan_length` of `text` do.
    bool plan_stored = false;
    std::uint32_t plan_source_length = 0;

    std::string_view plan_clause() const noexcept {
        return std::string_view(text).substr(plan_at, plan_length);
    }
    // A byte of `text` as a byte of the source's statement, and back; a byte
    // of a stored clause is the place it stands at.
    std::uint32_t source_at(std::uint32_t text_at) const noexcept {
        if (!plan_stored || text_at < plan_at) return text_at;
        if (text_at < plan_at + plan_length) return plan_at;
        return text_at - plan_length + plan_source_length;
    }
    std::uint32_t text_at(std::uint32_t source_at) const noexcept {
        if (!plan_stored || source_at < plan_at) return source_at;
        if (source_at < plan_at + plan_source_length) return plan_at;
        return source_at - plan_source_length + plan_length;
    }
};

// A statement's stored plan (the row's head, GB-S3).
struct TemplatePlan {
    std::uint16_t statement = 0;  // the statement's ordinal, from 1
    std::string by;               // `registration`, `replan`, `admin`
    std::string clause;           // `PLAN [STRICT] (...)`, one line
};

struct TemplateDef {
    std::string name;
    std::uint32_t name_byte = 0;
    std::vector<TemplateParameter> parameters;
    std::vector<TemplateCarried> carried;
    std::vector<TemplateStatement> statements;

    // The parameters and the carried names: what a hole's index ranges over.
    std::size_t names() const noexcept { return parameters.size() + carried.size(); }
    // A hole's name, for a refusal.
    const std::string& name_of(std::uint16_t index) const noexcept {
        return index < parameters.size() ? parameters[index].name
                                         : carried[index - parameters.size()].name;
    }
    bool writes() const noexcept;
};

// Reads `CREATE TEMPLATE <name> ( [<parameter> <type>, ...] ) AS
// <statement>; ... END [;]`. Every refusal carries its byte in `source`:
// `Unsupported` for a body statement the concept refuses (transaction
// control, `SET`, a DDL, a `CALL`: CN-11 §3), `NotImplemented` for a `SELECT`
// that is not the body's last statement and carries nothing (its rows would
// reach nobody, FQ-S1) and for a type no parameter takes, `InvalidArgument`
// for the rest - a carried name bound twice, read before it is bound or
// clashing with a parameter among them (GB-R3).
StatusOr<TemplateDef> ParseTemplate(std::string_view source);

// One `CALL` argument: a literal, as written.
struct TemplateArgument {
    std::string text;  // the literal's bytes, quotes included
    parser::TokenType type = parser::TokenType::kEof;
    std::uint32_t byte_offset = 0;
};

struct TemplateCall {
    std::string name;
    std::uint32_t name_byte = 0;
    std::vector<TemplateArgument> arguments;
    std::uint32_t arguments_byte = 0;  // of the `(`
};

// Reads `CALL <name> ( [<literal>, ...] ) [;]`.
StatusOr<TemplateCall> ParseTemplateCall(std::string_view line);

// Whether `argument` is a literal `parameter`'s type admits. NULL is
// admitted for every type; the column it lands in decides.
Status CheckTemplateArgument(const TemplateParameter& parameter,
                             const TemplateArgument& argument);

// `statement`'s text with every hole replaced by its argument's literal.
std::string BindTemplateStatement(const TemplateStatement& statement,
                                  std::span<const TemplateArgument> arguments);

// One `?` per name - `TemplateDef::names()` of them (FQ-S3): the arguments under which
// `BindTemplateStatement` gives a statement's text with every hole a `?`
// marker between its two spaces - the text a statement's kept parse is of
// (`template_table.hpp`) - and under which `TemplateSourceByte` maps a byte
// of that text, which is what a statement run from its kept parse names.
std::vector<TemplateArgument> TemplateHoleMarks(std::size_t names);

// The byte of `statement.text` that byte `bound_byte` of
// `BindTemplateStatement`'s text came from; a byte inside a substituted
// literal maps to its name's sigil.
std::uint32_t TemplateTextByte(const TemplateStatement& statement,
                               std::span<const TemplateArgument> arguments,
                               std::uint32_t bound_byte);

// The byte of the stored source that byte `bound_byte` of
// `BindTemplateStatement`'s text came from; a byte inside a substituted
// literal maps to its parameter's sigil, and one inside a stored plan's
// clause to the place the clause stands at.
std::uint32_t TemplateSourceByte(const TemplateStatement& statement,
                                 std::span<const TemplateArgument> arguments,
                                 std::uint32_t bound_byte);

// The other way: the byte of `BindTemplateStatement`'s text that byte
// `source_byte` of the stored source lands on - a byte of the statement
// outside its holes.
std::uint32_t TemplateBoundByte(const TemplateStatement& statement,
                                std::span<const TemplateArgument> arguments,
                                std::uint32_t source_byte);
// The same for a byte of `statement.text` - which is how a byte inside a
// stored plan's clause is named, the source holding none of it.
std::uint32_t TemplateBoundByteOfText(const TemplateStatement& statement,
                                      std::span<const TemplateArgument> arguments,
                                      std::uint32_t text_byte);

// `message` - a refusal of `BindTemplateStatement`'s text - with the last
// byte it names (`(byte N)` or `at byte N`) rewritten to the stored source's
// byte (FQ-R8), `of_what` after the number: empty at `CREATE TEMPLATE`, whose
// statement is the source, and `" of the template's source"` at a call. A
// message naming no byte is answered as it is.
std::string TemplateRefusalMessage(std::string_view message, const TemplateStatement& statement,
                                   std::span<const TemplateArgument> arguments,
                                   std::string_view of_what);
// The same rewrite with the byte's new spelling the caller's: `to` is handed
// the last byte `message` names and answers what stands in its place.
std::string RewriteRefusalByte(std::string_view message,
                               const std::function<std::string(std::uint32_t)>& to);
// ---- sys.templates --------------------------------------------------------

// What `CREATE TEMPLATE` bound a body to, and the plans it runs under (the
// row's head).
struct TemplateBinding {
    std::vector<catalog::Oid> oids;  // each relation or view once
    std::uint32_t unbound = 0;       // statements registration did not bind
    // GB-S3; 0 for a `v1` head, which holds no plan and no index.
    std::uint32_t revision = 0;
    std::vector<TemplatePlan> plans;   // ascending by statement, one each
    std::vector<std::string> indexes;  // names, each once
};

// Writes each plan's clause into its statement's text, in place of the
// statement's own clause or where one would stand, and moves the holes
// after it. `Corruption` for a plan of a statement the body does not hold
// or that takes no clause: a row this build did not write.
Status ApplyTemplatePlans(TemplateDef& def, std::span<const TemplatePlan> plans);

// The indexes a `PLAN [STRICT] (...)` clause pins by name (`ACCESS <binding>
// INDEX <name>`, not `NOT INDEX`); none where the clause does not parse.
std::vector<std::string> PinnedIndexNames(std::string_view clause);

// `ALTER TEMPLATE <name> REPLAN [STATEMENT <n>] [PLAN [STRICT] (...)] [;]`.
struct TemplateReplan {
    std::string name;
    std::uint32_t name_byte = 0;
    std::uint16_t statement = 0;  // the ordinal, from 1; 0 for every statement
    std::uint32_t statement_byte = 0;
    std::string clause;  // one line; empty for a plan derived again
    std::uint32_t clause_byte = 0;
};
StatusOr<TemplateReplan> ParseAlterTemplate(std::string_view line);

struct TemplateRow {
    std::uint64_t id = 0;
    std::string name;
    catalog::Oid namespace_oid = 0;
    // The `CREATE TEMPLATE` statement, without the head line.
    std::string source;
    // Nullopt for a row registered before GB-S1.
    std::optional<TemplateBinding> binding;
    // Why the head line does not read, or empty.
    std::string head_problem;
};

StatusOr<std::vector<TemplateRow>> ListTemplates(catalog::Catalog& catalog,
                                                 storage::PageStore& store);

// The row named `name`, case-insensitively, or nullopt.
StatusOr<std::optional<TemplateRow>> FindTemplate(catalog::Catalog& catalog,
                                                  storage::PageStore& store,
                                                  std::string_view name);

// Records the template under `binding`'s head line, or with none where
// `binding` is null (a row as FQ wrote it, for the tests of such a row).
// `AlreadyExists` where the name is taken; `NotImplemented` where the head
// and the source are longer than one var-heap value.
Status CreateTemplateRow(catalog::Catalog& catalog, storage::PageStore& store,
                         wal::WalManager* wal, std::string_view name,
                         catalog::Oid namespace_oid, std::string_view source,
                         const TemplateBinding* binding);

// `ALTER TEMPLATE`'s write: a row of `binding` and `source` under `name`, then
// the removal of every older row of the name - `ALTER PLAN`'s order, so a
// crash between the two leaves both and **the newest row of a name is the
// template** (`FindTemplate`, `ListTemplates`). `replaces` is the id of the
// row the caller read; `TxnConflict` where it is no longer the newest row of
// the name.
Status ReplaceTemplateRow(catalog::Catalog& catalog, storage::PageStore& store,
                          wal::WalManager* wal, std::string_view name,
                          catalog::Oid namespace_oid, std::string_view source,
                          const TemplateBinding& binding, std::uint64_t replaces);

// Removes every row named `name`; `NotFound` if there is none.
Status DropTemplateRow(catalog::Catalog& catalog, storage::PageStore& store,
                       wal::WalManager* wal, std::string_view name);

// The template that holds index `index` of relation `relation` in place, or
// nullopt: what RESTRICTs its `DROP INDEX` (GB-S3). A row whose head names
// the relation and the index - one a statement's plan pins, or the unique
// index a carrying statement's one row is proved by.
StatusOr<std::optional<std::string>> TemplateHoldingIndex(catalog::Catalog& catalog,
                                                          storage::PageStore& store,
                                                          catalog::Oid relation,
                                                          std::string_view index);

// The template that holds relation or view `oid` - `relation_name` of
// namespace `namespace_oid` (named `namespace_name`) - or nullopt: what
// RESTRICTs that relation's `DROP` and `RENAME` and its columns' `RENAME` and
// `DROP` (CN-11 O9). **By oid where the body was bound** (GB-S1, KG-485):
// a row whose head names `oid`. **By the body's text where it was not** - a
// row with no head, or one with unbound statements: such a body names a
// relation where it writes the relation's name as an identifier - as a
// relation or as anything else, a column of that name included - and the
// template was created in the relation's namespace or writes the
// namespace's name too. The text rule errs toward refusing.
StatusOr<std::optional<std::string>> TemplateNaming(catalog::Catalog& catalog,
                                                    storage::PageStore& store,
                                                    catalog::Oid oid,
                                                    std::string_view relation_name,
                                                    catalog::Oid namespace_oid,
                                                    std::string_view namespace_name);

}  // namespace kds::exec
