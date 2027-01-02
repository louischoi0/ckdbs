#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/parser/lexer.hpp"
#include "kds/parser/parser.hpp"

// **A prepared statement's parse, kept and bound by value** (EA-S1,
// `instructions/v3.5.0/workorder-ea-prepared-statement-reuse.md` §2).
//
// `KeptParse::Of` parses a statement's text once with each `?` a typed hole
// (`Parser::AdmitHoles`): a `kParam` value carrying the marker's byte and its
// ordinal. `Bind` takes one value per hole, already in the form the
// substituted literal would have lexed to (`HoleValue`), and gives a
// `BoundStatement`, whose `Materialize()` is the statement's AST with every
// hole filled - **what `Parse()` of the substituted text answers, value for
// value and type for type** (EA-R1 `[quiet-wrong]`), with each bound value's
// byte the marker's, the byte of the text the client sent (EA-R3).
//
// **A write's expressions are read in place**: an `UPDATE`'s SET expressions
// (`MaterializeWrite`) and an `INSERT`'s whole statement
// (`CommandDispatcher::InsertInner`) are the kept parse's own, each hole
// answered from the bound values where the expression is typed. What is typed
// is a literal of the same value, type and byte as the filled copy's. One
// write takes the filled copy: an `INSERT ... ON CONFLICT DO UPDATE`.
//
// **A compared value written as integer arithmetic over a hole is a value of
// its own** (TMPL-AA-001-S3): the parse keeps the expression apart and a
// `kParam` in its place, at its operator's byte, whose ordinal follows the
// holes'; `Bind` computes it from the holes and binds it behind them.
//
// **A vector is the one value a hole takes in two forms** (TYPE-AC-001-S2): as
// its literal, and - where the hole is a whole value a write gives a column, a
// VALUES row's or a SET's (`TakesBytes`) - as the bytes that literal parses to,
// admitted by the one gate (`exec::AdmitVector`). **The value is still its
// literal to every reader** `[quiet-wrong]`: a column that is no vector is given
// its text (`exec::SpellBoundVector`), and so is an argument (`arguments()`).
//
// **Kept only where the two can be shown to agree**, and otherwise not kept,
// so the statement runs its substituted text exactly as before:
//
// - a `SELECT`, `INSERT`, `UPDATE` or `DELETE` the native grammar reads with
//   its holes (the query grammar's forms and every other statement are not
//   kept);
// - every hole reached by the bind's walk (`ast.hpp`'s value positions, a
//   predicate subquery's included): a `?` in a `RETURNING` item, a SET value's
//   scalar subquery or a query-grammar node is not, and the parse is not
//   kept, since those are read again from text, whose `?` has no value;
// - every `?` delimited in its text, so its substituted literal could not
//   have fused with a neighbouring byte into another token: no `-`, `.`,
//   quote, digit, letter, `_`, `$` or `?` against it (`x-?` bound with 5 is
//   `x-5`, one signed literal, and a fingerprint of other tokens).
//
// **A `LIMIT`'s, an `OFFSET`'s and a `LIKE`'s hole take only what the grammar
// takes there** - an unsigned integer, a string literal - so `Bind` refuses
// another value and its text, where there is one, answers it.
//
// A bind carrying a NULL is not served either (`kwp_session.cpp`): a `NULL`
// literal is shape where a value is argument (`fingerprint.hpp`), so its
// substituted text has another `pattern_id`, and the text path is the one
// that answers it.
//
// **The fingerprint is the substituted text's** (EA-R2): `pattern_id` and
// `fetch_id` are the held text's, since a `?` and a literal are one shape
// marker, and `arg_hash` is folded from the argument stream with each hole's
// literal in place (`ArgumentHashOf`), where it is asked for; `param_count`
// is 0 and `literal_count` every value's, as the substituted text's.
//
// **Nothing here holds catalog state**: names are resolved at every compile
// under the relation `IS` the bind declares, so a kept parse cannot go stale
// (§2.4). No lock or atomic: a `KeptParse` is immutable once built and a
// `BoundStatement` once bound but for `arguments()`'s first call; both are
// shared by `shared_ptr`.
//
// **Two exceptions. The exec layer's kept chain** (EU P3-K,
// `exec/kept_chain.hpp`): `KeptParse::kept_chain` is a slot the exec layer
// fills and reads, opaque here. It is mutable on a `const` parse and is
// touched by one thread at a time because a `KeptParse` belongs to one named
// statement of one session (`kwp_session.cpp`, C_PARSE), and a session runs
// one statement at a time on one core. What it holds is state derived from
// the catalog, and `exec/kept_chain.hpp` says what keeps it true. And
// `KeptParse::core_slots`, a template's, each touched by its own core's
// thread alone (`exec/kept_write.hpp`, `exec/kept_chain.hpp`).

namespace kds::parser {

// One bound value, as the literal `C_BIND` would have substituted for it
// lexes: an integer (`kInt`, its digits as written in `raw_int_text`), a
// numeric with a point (`kStr` holding its spelling, `bare_numeric`), or a
// string (`kStr`, the value without quotes - a quote included, which no
// literal can spell). A vector's string may be held as its bytes, `kVector`,
// where the hole takes them (`KeptParse::TakesBytes`).
struct HoleValue {
    AstValue value;
    bool bare_numeric = false;
};

// The value of one literal as spelled - `-5`, `12.50`, `'2026-01-27'` - read
// by the lexer and taken as `ParseValue` takes its token. InvalidArgument for
// anything that is not one integer, numeric or string literal (NULL is never
// a hole's value). A string value whose bytes hold a quote has no spelling:
// it is `HoleValueOfString`'s.
StatusOr<HoleValue> HoleValueOfLiteral(std::string_view literal);

// `HoleValueOfLiteral(digits)` where `digits` is `std::to_string(value)`, not
// lexed.
HoleValue HoleValueOfInteger(std::int64_t value, std::string digits);

// The value of a string literal holding `value`, quotes and all.
HoleValue HoleValueOfString(std::string value);

// The value bound into `hole` (a `kParam` value, whose `int_val` is its
// ordinal), carrying the marker's byte (EA-R3).
AstValue ValueOfHole(const AstValue& hole, const std::vector<HoleValue>& values);

struct BoundStatement;

// What the exec layer keeps with a parse (above): a base the parser layer
// can own without knowing the exec types.
struct KeptExtension {
    virtual ~KeptExtension() = default;
};

class KeptParse {
public:
    // A text longer than this keeps no parse (EA-R6): a kept parse's memory
    // goes with its text, so the session's 64 statements bound it.
    static constexpr std::size_t kMaxText = 64 * 1024;

    // The statement's kept parse, or nullopt where it keeps none (above).
    static std::optional<KeptParse> Of(std::string_view sql);

    std::uint32_t holes() const noexcept { return holes_; }
    // The holes and, behind them, the values `Bind` computes (above): how
    // many `BoundStatement::values` holds.
    std::uint32_t values() const noexcept {
        return holes_ + static_cast<std::uint32_t>(computed_.size());
    }

    // The statement as parsed, its holes unfilled: for what no hole can be
    // in - the relation's name, a RETURNING clause, whose `?` keeps no parse
    // (above). Whoever reads a value here answers each `kParam` from the
    // bound values (`ValueOfHole`), or takes `BoundStatement::Materialize`.
    const Statement& statement() const noexcept { return statement_; }

    // The held text's fingerprint. Its shape ids are every bind's (EA-R2);
    // its `arg_hash` is of the text with its holes, and no bind's.
    const Fingerprint& fingerprint() const noexcept { return fingerprint_; }

    // Whether `hole` is a whole value an `INSERT`'s VALUES row or an `UPDATE`'s
    // SET gives its column, so a vector may be bound there as its bytes (above).
    // Not under `ON CONFLICT DO UPDATE`, whose statement is run filled.
    bool TakesBytes(std::size_t hole) const noexcept { return takes_bytes_[hole]; }

    // Each hole's `?` byte, by hole ordinal.
    const std::vector<std::uint32_t>& hole_offsets() const noexcept { return hole_offsets_; }

    // The byte each bound value carries through the compile (EA-R3), by its
    // ordinal: which is how a compiled chain's literal is traced back to its
    // value (`exec/kept_chain.hpp`). A hole's own, a computed value's
    // operator's; **0 for a hole only a computed value reads**, which stands
    // nowhere in the statement.
    const std::vector<std::uint32_t>& value_offsets() const noexcept { return value_offsets_; }

    // The exec layer's slot (above). Freed with the statement.
    mutable std::shared_ptr<KeptExtension> kept_chain;

    // What each core keeps to run a template's statement again, by core: a
    // write's (`exec/kept_write.hpp`) or a `SELECT`'s chain
    // (`exec/kept_chain.hpp`). Sized before the parse is shared
    // (`exec::KeepStatementParses`) and never resized; empty for a named
    // statement's parse, which keeps nothing here.
    mutable std::vector<std::unique_ptr<KeptExtension>> core_slots;

private:
    friend struct BoundStatement;
    friend StatusOr<std::shared_ptr<const BoundStatement>> Bind(
        std::shared_ptr<const KeptParse> kept, std::vector<HoleValue> values, std::string text);

    // The walk that fills the holes of a copy of `statement_`; with no
    // values it fills nothing. Whether every hole was reached, less the SET
    // expressions' where `leave_set_expressions`.
    bool Fill(Statement& stmt, const std::vector<HoleValue>* values,
              bool leave_set_expressions = false) const;

    Statement statement_;
    std::uint32_t holes_ = 0;
    std::vector<std::shared_ptr<const Expr>> computed_;  // over the holes alone
    std::vector<std::uint32_t> hole_offsets_;
    std::vector<std::uint32_t> value_offsets_;
    std::vector<bool> takes_bytes_;
    std::vector<Parser::HoleTakes> takes_;
    Fingerprint fingerprint_;
    // `ArgumentsOf` of the text, owned: inline literals as written, holes
    // `kUnbound`, in token order.
    std::vector<std::pair<StatementArgument::Kind, std::string>> arguments_;
};

// An `UPDATE`'s copy, filled once and filled again by each later bind of its
// parse (`BoundStatement::FillUpdate`). `holes` points into `stmt`'s own
// vectors, so a filled one is not copied.
struct FilledUpdate {
    FilledUpdate() = default;
    FilledUpdate(const FilledUpdate&) = delete;
    FilledUpdate& operator=(const FilledUpdate&) = delete;

    std::optional<Statement> stmt;
    // Each value a hole fills, and the hole's ordinal.
    std::vector<std::pair<AstValue*, std::uint32_t>> holes;
};

struct BoundStatement {
    // Made only by `Bind`, in place, and never copied or moved: `arguments()`
    // views `values`.
    struct Key {};
    explicit BoundStatement(Key) {}
    BoundStatement(const BoundStatement&) = delete;
    BoundStatement& operator=(const BoundStatement&) = delete;

    // The text the dispatch is handed and the dispatcher matches against
    // (`CommandDispatcher::KeptFor`): the substituted text, a value with no
    // spelling, or a vector held as its bytes, left as its `?` - which a form
    // that reads the text again then refuses by name (`Parser::ParseValue`).
    std::string text;
    // The substituted text's fingerprint (above), its `arg_hash` folded at
    // the call: a write's shape ids are `KeptParse::fingerprint`'s, and it
    // pays for no hash.
    Fingerprint fingerprint() const;
    // The substituted text's arguments, holes in place: what a managed plan's
    // `ARG(k)` reads (EA-S2). Built at the first call and viewing `kept` and
    // `values`, both this statement's for its life.
    const std::vector<StatementArgument>& arguments() const;

    // The AST, holes filled. A copy per call, as a parse is one per call: the
    // dispatcher owns and edits what it is given (`AbsorbViews`).
    Statement Materialize() const;

    // `Materialize` for a write's run, which copies no expression to fill it:
    // an `UPDATE`'s SET expressions are the kept parse's own nodes, holes and
    // all, and `UpdateStmt::expr_holes` names the holes' values - this
    // statement's, so it must outlive what is returned. Every other value is
    // filled, and any other statement is `Materialize`'s.
    Statement MaterializeWrite() const;

    // `MaterializeWrite` for an `UPDATE`, into the copy an earlier bind of the
    // same parse filled: only the holes' values are written again. Null where
    // the statement is no `UPDATE`, or its WHERE holds a boolean tree (`OR`,
    // `LIKE`, an `IN` list), time arithmetic or a subquery: those nodes are
    // shared and never written twice. The answer is good until `into` is filled
    // again.
    const UpdateStmt* FillUpdate(FilledUpdate& into) const;

    std::shared_ptr<const KeptParse> kept;
    std::vector<HoleValue> values;  // `KeptParse::values()` of them

private:
    // `arguments()`'s. Mutable with no lock: a bound statement is its
    // session's, which runs one statement at a time on one core.
    mutable std::vector<StatementArgument> arguments_;
    mutable std::deque<std::string> vector_texts_;  // what `arguments_` views of a `kVector`
};

// `kept` bound with one value per hole, in marker order; `text` is what the
// statement's dispatch is handed (`BoundStatement::text`). InvalidArgument
// when the count disagrees, or a value is none its hole's production takes.
StatusOr<std::shared_ptr<const BoundStatement>> Bind(std::shared_ptr<const KeptParse> kept,
                                                     std::vector<HoleValue> values,
                                                     std::string text);

}  // namespace kds::parser
