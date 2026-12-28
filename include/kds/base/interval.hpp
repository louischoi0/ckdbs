#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "kds/base/int128.hpp"

// An `interval`'s 16 bytes (docs/spec/types.md §2e): microseconds as an
// int64 LE, months as an int32 LE, four bytes zero - on a page and on the
// wire alike. A value carries the microseconds in `AstValue::int_val` and
// the months in `AstValue::dec_hi`, and these functions are the one spelling
// of which byte is where.

namespace kds {

inline constexpr std::size_t kIntervalBytes = 16;

inline void StoreInterval(std::span<std::byte, kIntervalBytes> out, std::int64_t months,
                          std::int64_t micros) noexcept {
    for (std::size_t i = 0; i < 8; ++i) {
        out[i] = static_cast<std::byte>((static_cast<std::uint64_t>(micros) >> (8 * i)) & 0xFF);
        // The upper four are the zero bytes, whatever the sign.
        out[8 + i] = i < 4 ? static_cast<std::byte>(
                                 (static_cast<std::uint64_t>(months) >> (8 * i)) & 0xFF)
                           : std::byte{0};
    }
}

inline void LoadInterval(std::span<const std::byte, kIntervalBytes> in, std::int64_t& months,
                         std::int64_t& micros) noexcept {
    std::uint64_t u = 0;
    std::uint32_t m = 0;
    for (std::size_t i = 0; i < 8; ++i) u |= std::to_integer<std::uint64_t>(in[i]) << (8 * i);
    for (std::size_t i = 0; i < 4; ++i) m |= std::to_integer<std::uint32_t>(in[8 + i]) << (8 * i);
    micros = static_cast<std::int64_t>(u);
    months = static_cast<std::int32_t>(m);
}

// Whether the four bytes no field owns are zero: what a client's 16 bytes are
// asked before they are taken as a value.
inline bool IntervalPadIsZero(std::span<const std::byte, kIntervalBytes> in) noexcept {
    for (std::size_t i = 12; i < kIntervalBytes; ++i) {
        if (in[i] != std::byte{0}) return false;
    }
    return true;
}

// One number a value, equal only for one interval. **An identity and never an
// order**: a month is no fixed number of days, so a caller that puts two
// intervals in an order is refused at its compile (`IntervalHasNoOrder`).
constexpr Int128 IntervalIdentity(std::int64_t months, std::int64_t micros) noexcept {
    return Int128FromHalves(months, micros);
}

}  // namespace kds
