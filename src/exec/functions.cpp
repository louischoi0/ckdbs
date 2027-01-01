#include "kds/exec/functions.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <optional>
#include <cctype>
#include <cstdlib>
#include <vector>

#include "kds/base/float64.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/exec/vector_distance.hpp"

namespace kds::exec {

namespace {

// Microseconds in a day: 86,400 s x 1,000,000. TY4 stores a DATE as days and
// a TIMESTAMP as microseconds, both since 1970-01-01 UTC.
constexpr std::int64_t kMicrosPerDay = 86'400LL * 1'000'000LL;

parser::AstValue IntValue(std::int64_t v) {
    parser::AstValue out;
    out.type = parser::ValueType::kInt;
    out.int_val = v;
    return out;
}

// DATE(timestamp): the UTC day the instant falls on. **Floor**, not
// truncation: 1969-12-31 23:00 is day -1, and C++'s `/` would give 0.
parser::AstValue EvaluateDate(std::span<const parser::AstValue* const> args,
                              const StatementContext&) {
    return IntValue(FloorEpochDay(args[0]->int_val));
}

// DATE's cover: the days an interval of instants touches. `FloorEpochDay` is
// monotone, so the interval's two floors bound every day in it; an open
// bound's own day is kept, a superset the statement's residual trims.
void CoverDate(std::int64_t low, std::int64_t high, std::int64_t& first, std::int64_t& last) {
    first = FloorEpochDay(low);
    last = FloorEpochDay(high);
}

// NOW(): the statement's instant, the same for every call in it.
parser::AstValue EvaluateNow(std::span<const parser::AstValue* const>,
                             const StatementContext& context) {
    return IntValue(context.now_us);
}

// A distance between two vectors of one length, as a `float64`.
template <VectorDistance D>
StatusOr<parser::AstValue> EvaluateDistance(std::span<const parser::AstValue* const> args,
                                            const StatementContext&) {
    auto distance = DistanceOf(D, args[0]->str_val, args[1]->str_val);
    if (!distance.ok()) return distance.status();
    parser::AstValue out;
    out.type = parser::ValueType::kFloat;
    out.int_val = Float64Bits(distance.value());
    return out;
}

template <VectorDistance D>
constexpr FunctionEntry DistanceEntry(std::string_view name, SetFunction form) {
    FunctionEntry e;
    e.name = name;
    e.arity = 2;
    e.purity = Purity::kImmutable;
    e.arg_type_val = catalog::kTypeValVector;
    e.result_type_val = catalog::kTypeValFloat;
    e.evaluate_or_refuse = &EvaluateDistance<D>;
    e.value_form = form;
    return e;
}

// A value-form entry: its purity, its value form and its argument range. It
// declares no row form, so it types and evaluates only in a value expression
// (FP-M1).
constexpr FunctionEntry ValueEntry(std::string_view name, Purity purity, SetFunction form,
                                   std::uint8_t fewest, std::uint8_t most) {
    FunctionEntry e;
    e.name = name;
    e.arity = fewest;
    e.purity = purity;
    e.value_form = form;
    e.max_arity = most;
    return e;
}

// **Every purity here is load-bearing** (FP §8): it folds a statement's
// determinism class, and only a `kImmutable` row form may key a Cabin.
// `function_catalog_test.cpp` pins each one.
constexpr FunctionEntry kDateEntry = [] {
    FunctionEntry e;
    e.name = "date";
    e.arity = 1;
    e.purity = Purity::kImmutable;
    e.arg_type_val = catalog::kTypeValTimestamp;
    e.result_type_val = catalog::kTypeValDate;
    e.evaluate = &EvaluateDate;
    e.cover = &CoverDate;
    e.value_form = SetFunction::kDate;
    return e;
}();
constexpr FunctionEntry kNowEntry = [] {
    FunctionEntry e;
    e.name = "now";
    e.arity = 0;
    e.purity = Purity::kStable;
    e.result_type_val = catalog::kTypeValTimestamp;
    e.evaluate = &EvaluateNow;
    e.value_form = SetFunction::kNow;
    return e;
}();

constexpr Purity kPure = Purity::kImmutable;
constexpr std::array<FunctionEntry, 24> kBuiltins = {{
    kDateEntry,
    kNowEntry,
    ValueEntry("abs", kPure, SetFunction::kAbs, 1, 1),
    ValueEntry("sign", kPure, SetFunction::kSign, 1, 1),
    ValueEntry("ceil", kPure, SetFunction::kCeil, 1, 1),
    ValueEntry("ceiling", kPure, SetFunction::kCeil, 1, 1),
    ValueEntry("floor", kPure, SetFunction::kFloor, 1, 1),
    ValueEntry("round", kPure, SetFunction::kRound, 1, 2),
    ValueEntry("trunc", kPure, SetFunction::kTrunc, 1, 2),
    ValueEntry("upper", kPure, SetFunction::kUpper, 1, 1),
    ValueEntry("lower", kPure, SetFunction::kLower, 1, 1),
    ValueEntry("length", kPure, SetFunction::kLength, 1, 1),
    ValueEntry("substring", kPure, SetFunction::kSubstring, 2, 3),
    ValueEntry("trim", kPure, SetFunction::kTrim, 1, 2),
    ValueEntry("ltrim", kPure, SetFunction::kLtrim, 1, 2),
    ValueEntry("rtrim", kPure, SetFunction::kRtrim, 1, 2),
    ValueEntry("position", kPure, SetFunction::kPosition, 2, 2),
    ValueEntry("replace", kPure, SetFunction::kReplace, 3, 3),
    ValueEntry("lpad", kPure, SetFunction::kLpad, 2, 3),
    ValueEntry("rpad", kPure, SetFunction::kRpad, 2, 3),
    ValueEntry("concat", kPure, SetFunction::kConcat, 1, 128),
    DistanceEntry<VectorDistance::kL2>("l2_distance", SetFunction::kL2Distance),
    DistanceEntry<VectorDistance::kCosine>("cosine_distance", SetFunction::kCosineDistance),
    DistanceEntry<VectorDistance::kInnerProduct>("inner_product", SetFunction::kInnerProduct),
}};

// A row form keeps its arguments in an array `kMaxFunctionArgs` wide.
constexpr bool RowFormFits(const FunctionEntry& e) {
    return !e.has_row_form() || e.arity <= kMaxFunctionArgs;
}
static_assert(std::all_of(kBuiltins.begin(), kBuiltins.end(), RowFormFits));

// Registered by `ScopedTestFunction` only. Searched after the built-ins, so a
// test cannot shadow a shipped function.
std::vector<const FunctionEntry*>& TestEntries() {
    static std::vector<const FunctionEntry*> entries;
    return entries;
}

// ScopedStatementClockForTest's pin; empty means the wall clock.
std::optional<std::int64_t>& PinnedClock() {
    static std::optional<std::int64_t> pinned;
    return pinned;
}

bool IEquals(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) ==
                      std::tolower(static_cast<unsigned char>(y));
           });
}

}  // namespace

DeterminismClass ClassOf(Purity purity) noexcept {
    switch (purity) {
        case Purity::kImmutable: return DeterminismClass::kD0;
        case Purity::kStable:
        case Purity::kVolatileStatement: return DeterminismClass::kD1;
        case Purity::kVolatileRow: return DeterminismClass::kD2;
    }
    return DeterminismClass::kD2;  // an unknown purity is the conservative end
}

const FunctionEntry* FindFunction(std::string_view name) noexcept {
    for (const FunctionEntry& entry : kBuiltins) {
        if (IEquals(entry.name, name)) return &entry;
    }
    for (const FunctionEntry* entry : TestEntries()) {
        if (IEquals(entry->name, name)) return entry;
    }
    return nullptr;
}

std::span<const FunctionEntry> BuiltinFunctions() noexcept { return kBuiltins; }

StatementContext StatementContextNow() {
    StatementContext out;
    if (PinnedClock().has_value()) {
        out.now_us = *PinnedClock();
        return out;
    }
    out.now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                     std::chrono::system_clock::now().time_since_epoch())
                     .count();
    return out;
}

ScopedStatementClockForTest::ScopedStatementClockForTest(std::int64_t now_us) {
    PinnedClock() = now_us;
}
ScopedStatementClockForTest::~ScopedStatementClockForTest() { PinnedClock().reset(); }
void ScopedStatementClockForTest::Set(std::int64_t now_us) { PinnedClock() = now_us; }

ScopedTestFunction::ScopedTestFunction(const FunctionEntry& entry) {
    // A test entry is held to the same bound the built-ins are asserted to.
    if (!RowFormFits(entry)) std::abort();
    TestEntries().push_back(&entry);
}

ScopedTestFunction::~ScopedTestFunction() { TestEntries().pop_back(); }

}  // namespace kds::exec
