#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace kds {

// The unsigned value of the `N` little-endian bytes at `at` (rules.md #5: no
// reinterpret_cast over page bytes). Written as one expression over fixed
// offsets because the compiler makes one load of that and not of a loop, and a
// scan does this for each row and conjunct (KEY-AB-001-S5).
template <std::size_t N>
constexpr std::uint64_t LoadLittleEndian(const std::byte* at) noexcept {
    static_assert(N >= 1 && N <= 8);
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
        return ((std::to_integer<std::uint64_t>(at[I]) << (8 * I)) | ...);
    }(std::make_index_sequence<N>{});
}

}  // namespace kds
