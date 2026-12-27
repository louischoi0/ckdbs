#pragma once

#include <bit>
#include <cstdint>
#include <limits>

// A `float64`'s stored form (docs/spec/types.md §2d): the 64 bits of a
// **finite** IEEE 754 binary64 with no negative zero. A value carries them in
// `AstValue::int_val`, so two values are equal exactly when their bits are.
// What makes the two exclusions true is `exec::AdmitFloat64`
// (type_literals.hpp), which every new value passes.

namespace kds {

static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8);

constexpr std::int64_t Float64Bits(double v) noexcept { return std::bit_cast<std::int64_t>(v); }
constexpr double Float64Of(std::int64_t bits) noexcept { return std::bit_cast<double>(bits); }

// The value's place in the type's one order: a signed comparison of two of
// these answers what comparing the doubles does. A value at or above zero is
// its bits; below it the magnitude bits are inverted, since a larger
// magnitude is a smaller value. The index key is this number as an `int64`
// key is encoded.
constexpr std::int64_t Float64Order(std::int64_t bits) noexcept {
    return bits < 0 ? bits ^ std::numeric_limits<std::int64_t>::max() : bits;
}

}  // namespace kds
