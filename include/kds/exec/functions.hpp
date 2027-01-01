#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/parser/ast.hpp"

// The function catalog (instructions/v3.0.0/ar1-architecture-revision-cabin-
// function.md §2 and §3; workorder-ap-function-catalog-fetch-id.md AP-R4).
//
// Every scalar function the grammar admits is an entry here, and no function
// exists without one. An entry declares its **purity**, and the purity of the
// functions a statement's predicates call folds to the statement's
// **determinism class** - which decides whether the statement may be recorded
// as a Waystone trail at all.
//
// ---- What is built, and what is not -------------------------------------
//
// **One catalog** (FP-S1, `instructions/v3.6.0/workorder-fp-extension-
// interface.md` FP-R9): every scalar function a WHERE comparison, a SET
// value, a query-layer expression or a Cabin's key names is one entry here,
// found by one `FindFunction`. An entry has up to two forms:
//
// - its **row form**, `evaluate` over `AstValue`s of the declared types:
//   what a native WHERE function conjunct and a Cabin's key run. Two entries
//   ship one (AP-Q1): `DATE(timestamp) -> date`, `kImmutable`, and
//   `NOW() -> timestamp`, `kStable`. The three distances between vectors
//   ship `evaluate_or_refuse`, a row form that may refuse its row, which a
//   WHERE runs and a Cabin's key does not.
// - its **value form**, `value_form`: the `SetFunction` the value-expression
//   typer and evaluator (`set_expr.cpp`, types.md §3.2b) dispatch on, with
//   the polymorphic typing a SET value and the query layer need.
//
// **A position admits an entry by its form, never by its name** (FP-M1):
// `UPPER` has a value form and no row form, so a native WHERE refuses it
// `NotImplemented` and a SELECT's query layer answers it, as before FP-S1.
//
// The row form is evaluated where a WHERE conjunct is: as a **function
// conjunct** of its own residual kind
// (step_chain.hpp's `FunctionPredicate`), which no key, bound, index, join,
// build reader walks. A function's predicate is filtered on a row the step
// already located, and the one structure that locates rows by one is a
// Cabin: an expression Cabin's probe serves `f(x) = v` (AQ-R5), and its
// **cover** serves a range of `x` from the keys `f` maps it to (AQ-R8,
// `cover` below). AR1 §9.2's monotone method is not built and declares no
// field: a field with no reader is a promise nothing checks.
//
// ---- Purity, and the default (AR1 D2, `[quiet-wrong]`, ratified) --------
//
// **An entry that declares nothing is `kVolatileRow`**, the conservative end:
// a statement calling one is D2, which is never registered, recorded or
// sighted. The default is the struct's own initializer, so an entry written
// without a purity gets it by construction rather than by a reviewer noticing.
// Inside AP the class guards cost rather than answers - a mis-recorded D2 trail
// still replays through rules 0, 0' and 1 and misses - and it becomes a guard
// on answers once AQ evaluates a function on the write path (AR1 §10).

namespace kds::exec {

enum class Purity : std::uint8_t {
    kImmutable,          // a function of its arguments, forever
    kStable,             // constant within one statement: NOW()
    kVolatileStatement,  // one fresh value per statement, not from its arguments
    kVolatileRow,        // one fresh value per row - the default
};

// A statement's class, the most volatile purity among the functions in its
// predicates (AR1 §3). Ordered, so the fold is a max.
//
// **D1 is folded into the instance key nowhere** (AP-Q5, deferred to AQ): a D1
// statement is treated as D0 by every consumer AP has. That is sound for the
// trail - a replayed row is re-filtered by the function conjunct with this
// statement's value - and the fold buys nothing until AQ observes into a Cabin.
enum class DeterminismClass : std::uint8_t { kD0 = 0, kD1 = 1, kD2 = 2 };

DeterminismClass ClassOf(Purity purity) noexcept;

// Where a template's name stands in the text its registration compiles: the
// byte of the literal in its place.
struct TemplateNameAt {
    std::uint32_t byte = 0;
    std::uint16_t name = 0;
};

// The statement's own constants a function may read. Taken once per statement,
// so `NOW()` is one value however many times a statement calls it and however
// many rows it filters. **Once per statement, not once per compile**: a write
// parked mid-walk (AO-S3b) is compiled again when it resumes, so the dispatcher
// takes the context when the statement starts and carries it across the park
// (Session::ParkedWrite).
//
// `default_namespace` is the other such constant: the namespace an unqualified
// relation name means (`USE`, namespace.md NS8), read off the session when the
// statement starts, so a parked write resumes against the namespace it began
// in. `public` for a statement with no session.
struct StatementContext {
    std::int64_t now_us = 0;  // microseconds since the epoch, UTC (types.md TY4)
    catalog::Oid default_namespace = catalog::kNamespacePublic;
    // Set by a template's registration alone, for the compile: its literals
    // stand in for the calls' values, so two are one value only where they are
    // one name (`SameLiteral`, step_compiler.cpp) `[quiet-wrong]`.
    const std::vector<TemplateNameAt>* template_names = nullptr;
};

// The context of a statement starting now: the wall clock, UTC.
StatementContext StatementContextNow();

// Pins what StatementContextNow() reads, for this object's lifetime - **tests
// only**, so a cell can move the clock between a park and its resume.
class ScopedStatementClockForTest {
public:
    explicit ScopedStatementClockForTest(std::int64_t now_us);
    ~ScopedStatementClockForTest();
    void Set(std::int64_t now_us);
    ScopedStatementClockForTest(const ScopedStatementClockForTest&) = delete;
    ScopedStatementClockForTest& operator=(const ScopedStatementClockForTest&) = delete;
};

// The most arguments an entry may take. The evaluator keeps a call's
// arguments on the stack in an array this wide, so an entry declaring more
// fails its own static_assert in functions.cpp.
inline constexpr std::size_t kMaxFunctionArgs = 4;

// The value form of a catalog entry (FP-S1): which arm of the value-
// expression typer and evaluator (`set_expr.cpp`) the entry is. `kNone` is an
// entry with no value form - a SET value or a query-layer expression refuses
// it as an unknown function. `kCurrentDate` is the `CURRENT_DATE` keyword's,
// which is never written as a call and so is no entry (FP-M2).
enum class SetFunction : std::uint8_t {
    kNone, kAbs, kSign, kCeil, kFloor, kRound, kTrunc, kUpper, kLower, kLength, kSubstring,
    kTrim, kLtrim, kRtrim, kPosition, kReplace, kLpad, kRpad, kConcat, kNow, kCurrentDate, kDate,
    kL2Distance, kCosineDistance, kInnerProduct,
};

struct FunctionEntry {
    std::string_view name;  // compared case-insensitively
    // The fewest arguments; for an entry with a row form, exactly its
    // arguments (`evaluate` takes `arity` values).
    std::uint8_t arity = 0;

    // **The default is the ratified one (D2).** Do not reorder this field's
    // initializer away from kVolatileRow.
    Purity purity = Purity::kVolatileRow;

    // Every argument's required catalog type (`kTypeVal*`), and the result's.
    // One type for all arguments: neither shipped function takes two.
    std::uint32_t arg_type_val = 0;
    std::uint32_t result_type_val = 0;

    // A NULL argument yields NULL before this is called, so it never sees one.
    // The arguments are the frame's own values, by pointer: this runs per
    // filtered row, and a copy would copy each value's strings.
    parser::AstValue (*evaluate)(std::span<const parser::AstValue* const> args,
                                 const StatementContext& context) = nullptr;

    // **Cover** (AR1 §9.2, AQ-R8): for a one-argument entry, the keys `f`
    // maps the closed argument interval `[low, high]` to, as the closed
    // interval `[first, last]` of its integer results - every `x` in the
    // interval has `f(x)` in it. Null for an entry that has none. Both bounds
    // are integer-valued (a timestamp's microseconds, a date's days).
    void (*cover)(std::int64_t low, std::int64_t high, std::int64_t& first,
                  std::int64_t& last) = nullptr;

    // The value form (above), and the most arguments it takes where that is
    // more than `arity` (`ROUND(x [, places])`, `CONCAT`'s list); 0 means
    // `arity`. A row form ignores both.
    SetFunction value_form = SetFunction::kNone;
    std::uint8_t max_arity = 0;

    // A row form that may refuse its row - a cosine distance with a vector of
    // zeros - in `evaluate`'s place: an entry has at most one of the two. The
    // refusal carries no byte; the caller adds the call's. **It keys no
    // Cabin**, whose maintenance has no statement to refuse.
    StatusOr<parser::AstValue> (*evaluate_or_refuse)(
        std::span<const parser::AstValue* const> args, const StatementContext& context) = nullptr;

    constexpr bool has_row_form() const noexcept {
        return evaluate != nullptr || evaluate_or_refuse != nullptr;
    }
    constexpr std::uint8_t most_args() const noexcept {
        return max_arity > arity ? max_arity : arity;
    }
};

// The entry `name` names, or nullptr. Looked up case-insensitively, the way
// every other name in the grammar is.
const FunctionEntry* FindFunction(std::string_view name) noexcept;

// Every built-in entry, in the catalog's order (`sys.functions`).
std::span<const FunctionEntry> BuiltinFunctions() noexcept;

// Adds `entry` to the catalog for this object's lifetime - **tests only**.
//
// The catalog is compiled into the binary and no `kVolatileRow` function ships
// (AP-Q1), so this is how the D2 path is reached at all. A test entry is
// searched after every built-in, so it cannot shadow one. Registrations nest
// and unregister in reverse; nothing else may hold one across a statement
// another thread runs.
class ScopedTestFunction {
public:
    explicit ScopedTestFunction(const FunctionEntry& entry);
    ~ScopedTestFunction();
    ScopedTestFunction(const ScopedTestFunction&) = delete;
    ScopedTestFunction& operator=(const ScopedTestFunction&) = delete;
};

}  // namespace kds::exec
