#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

#include "kds/base/int128.hpp"

// A `uuid`'s 16 bytes (docs/spec/types.md §2c), in the order its text shows
// them: on a page, in an index key and on the wire alike. A value carries
// them as two halves (`AstValue::dec_hi` the first eight bytes, `int_val`
// the last eight), each read big-endian, and these functions are the one
// spelling of which byte is where.

namespace kds {

inline constexpr std::size_t kUuidBytes = 16;
inline constexpr std::size_t kUuidTextSize = 36;

inline void StoreUuid(std::span<std::byte, kUuidBytes> out, std::int64_t high,
                      std::int64_t low) noexcept {
    for (std::size_t i = 0; i < 8; ++i) {
        const auto shift = 8 * (7 - i);
        out[i] = static_cast<std::byte>((static_cast<std::uint64_t>(high) >> shift) & 0xFF);
        out[8 + i] = static_cast<std::byte>((static_cast<std::uint64_t>(low) >> shift) & 0xFF);
    }
}

inline void LoadUuid(std::span<const std::byte, kUuidBytes> in, std::int64_t& high,
                     std::int64_t& low) noexcept {
    std::uint64_t h = 0;
    std::uint64_t l = 0;
    for (std::size_t i = 0; i < 8; ++i) {
        h = (h << 8) | std::to_integer<std::uint64_t>(in[i]);
        l = (l << 8) | std::to_integer<std::uint64_t>(in[8 + i]);
    }
    high = static_cast<std::int64_t>(h);
    low = static_cast<std::int64_t>(l);
}

// The value's place in the type's one order: signed comparison of two of
// these answers what `memcmp` of the 16 bytes does, and two are equal only
// for one uuid. Every comparison, sort key and layer key is this number.
constexpr Int128 UuidOrder(std::int64_t high, std::int64_t low) noexcept {
    return Int128FromHalves(high ^ std::numeric_limits<std::int64_t>::min(), low);
}

}  // namespace kds
