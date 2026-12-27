#include "kds/wal/byte_code.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace kds::wal {

namespace {

constexpr unsigned kTableBits = kByteCodeMaxBits;
constexpr std::size_t kTableSize = std::size_t{1} << kTableBits;

using Lengths = std::array<std::uint8_t, 256>;  // 0 for a value that does not occur
using Codes = std::array<std::uint16_t, 256>;   // first bit lowest

// The canonical codes of `length`.
Codes CodesOf(const Lengths& length) noexcept {
    std::array<unsigned, kByteCodeMaxBits + 2> next{};
    for (const std::uint8_t l : length) ++next[l + 1u];
    next[1] = 0;  // the values that do not occur
    unsigned code = 0;
    for (unsigned l = 1; l <= kByteCodeMaxBits; ++l) {
        code = (code + next[l]) << 1;  // `next[l]` still counts length l - 1
        next[l] = code;
    }
    Codes codes{};
    for (std::size_t s = 0; s < 256; ++s) {
        const unsigned l = length[s];
        if (l == 0) continue;
        const unsigned straight = next[l]++;
        unsigned reversed = 0;
        for (unsigned b = 0; b < l; ++b) reversed |= ((straight >> b) & 1u) << (l - 1 - b);
        codes[s] = static_cast<std::uint16_t>(reversed);
    }
    return codes;
}

// Huffman's lengths for `count`, none above `kByteCodeMaxBits`: a tree that
// comes out deeper is built again over flattened counts, which end equal and
// so at eight bits. Returns how many values occur.
std::size_t LengthsOf(std::array<std::uint32_t, 256> count, Lengths& length) noexcept {
    std::array<std::uint8_t, 256> value{};
    std::size_t n = 0;
    for (std::size_t s = 0; s < 256; ++s) {
        if (count[s] != 0) value[n++] = static_cast<std::uint8_t>(s);
    }
    length.fill(0);
    if (n == 1) length[value[0]] = 1;
    if (n < 2) return n;
    for (;;) {
        std::sort(value.begin(), value.begin() + static_cast<std::ptrdiff_t>(n),
                  [&](std::uint8_t a, std::uint8_t b) {
                      return count[a] != count[b] ? count[a] < count[b] : a < b;
                  });
        // Leaves 0 to n - 1 by weight, then the joined nodes in the order
        // made, which is by weight too: the two lightest are always at one of
        // two fronts.
        std::array<std::uint32_t, 511> weight{};
        std::array<std::uint16_t, 511> parent{};
        for (std::size_t i = 0; i < n; ++i) weight[i] = count[value[i]];
        std::size_t leaf = 0;
        std::size_t joined = n;
        const std::size_t root = 2 * n - 2;
        for (std::size_t made = n; made <= root; ++made) {
            for (int side = 0; side < 2; ++side) {
                const bool take_leaf =
                    leaf < n && (joined == made || weight[leaf] <= weight[joined]);
                const std::size_t lightest = take_leaf ? leaf++ : joined++;
                weight[made] += weight[lightest];
                parent[lightest] = static_cast<std::uint16_t>(made);
            }
        }
        std::array<std::uint8_t, 511> depth{};
        unsigned deepest = 0;
        for (std::size_t i = root; i-- > 0;) {
            depth[i] = static_cast<std::uint8_t>(depth[parent[i]] + 1);
            deepest = std::max<unsigned>(deepest, depth[i]);
        }
        if (deepest <= kByteCodeMaxBits) {
            for (std::size_t i = 0; i < n; ++i) length[value[i]] = depth[i];
            return n;
        }
        for (std::size_t i = 0; i < n; ++i) count[value[i]] = (count[value[i]] >> 2) + 1;
    }
}

}  // namespace

std::size_t EncodeByteCode(std::span<const std::byte> in, std::span<std::byte> out) noexcept {
    if (in.empty()) return 0;
    std::array<std::uint32_t, 256> count{};
    for (const std::byte b : in) ++count[static_cast<std::uint8_t>(b)];
    Lengths length;
    const std::size_t values = LengthsOf(count, length);

    std::uint64_t bits = 0;
    for (std::size_t s = 0; s < 256; ++s) bits += std::uint64_t{count[s]} * length[s];
    const std::size_t head = kByteCodeMapSize + (values + 1) / 2;
    const std::size_t size = head + static_cast<std::size_t>((bits + 7) / 8);
    if (size > out.size()) return 0;

    std::memset(out.data(), 0, head);
    std::size_t nibble = 0;
    for (std::size_t s = 0; s < 256; ++s) {
        if (length[s] == 0) continue;
        out[s / 8] |= static_cast<std::byte>(1u << (s % 8));
        out[kByteCodeMapSize + nibble / 2] |=
            static_cast<std::byte>(length[s] << (nibble % 2 == 0 ? 0 : 4));
        ++nibble;
    }

    const Codes codes = CodesOf(length);
    std::byte* at = out.data() + head;
    std::uint64_t held = 0;
    unsigned held_bits = 0;
    for (const std::byte b : in) {
        const auto s = static_cast<std::uint8_t>(b);
        held |= std::uint64_t{codes[s]} << held_bits;
        held_bits += length[s];
        for (; held_bits >= 8; held_bits -= 8, held >>= 8) *at++ = static_cast<std::byte>(held);
    }
    if (held_bits != 0) *at++ = static_cast<std::byte>(held);
    return size;
}

bool DecodeByteCode(std::span<const std::byte> in, std::span<std::byte> out) noexcept {
    if (in.size() < kByteCodeMapSize || out.empty()) return false;
    Lengths length{};
    std::size_t nibble = 0;
    std::uint32_t room = 0;  // of the code space, in codes of the longest length
    for (std::size_t s = 0; s < 256; ++s) {
        if ((static_cast<unsigned>(in[s / 8]) >> (s % 8) & 1u) == 0) continue;
        const std::size_t at = kByteCodeMapSize + nibble / 2;
        if (at >= in.size()) return false;
        const unsigned l = static_cast<unsigned>(in[at]) >> (nibble % 2 == 0 ? 0 : 4) & 0xFu;
        if (l == 0 || l > kByteCodeMaxBits) return false;
        length[s] = static_cast<std::uint8_t>(l);
        room += std::uint32_t{1} << (kByteCodeMaxBits - l);
        ++nibble;
    }
    // A whole code, or the one value whose code is one bit.
    if (nibble == 1 ? room != kTableSize / 2 : room != kTableSize) return false;
    const std::size_t head = kByteCodeMapSize + (nibble + 1) / 2;
    if (nibble % 2 != 0 && static_cast<unsigned>(in[head - 1]) >> 4 != 0) return false;

    // By the next `kTableBits` bits: the value and its length, 0 for bits no
    // code begins.
    std::array<std::uint16_t, kTableSize> table{};
    const Codes codes = CodesOf(length);
    for (std::size_t s = 0; s < 256; ++s) {
        if (length[s] == 0) continue;
        for (std::size_t at = codes[s]; at < kTableSize; at += std::size_t{1} << length[s]) {
            table[at] = static_cast<std::uint16_t>(s << 8 | length[s]);
        }
    }

    std::size_t next = head;
    std::uint64_t held = 0;
    unsigned held_bits = 0;
    for (std::byte& b : out) {
        while (held_bits < kTableBits && next < in.size()) {
            held |= std::uint64_t{static_cast<std::uint8_t>(in[next++])} << held_bits;
            held_bits += 8;
        }
        const std::uint16_t found = table[held & (kTableSize - 1)];
        const unsigned l = found & 0xFFu;
        if (l == 0 || l > held_bits) return false;
        b = static_cast<std::byte>(found >> 8);
        held >>= l;
        held_bits -= l;
    }
    return next == in.size() && held_bits < 8 && held == 0;
}

}  // namespace kds::wal
