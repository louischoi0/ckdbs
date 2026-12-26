#include "kds/wal/byte_code.hpp"

#include <algorithm>
#include <array>
#include <bit>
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
        // Its sixteen bits reversed, less the ones above its length.
        unsigned r = next[l]++;
        r = (r & 0x5555u) << 1 | (r >> 1 & 0x5555u);
        r = (r & 0x3333u) << 2 | (r >> 2 & 0x3333u);
        r = (r & 0x0F0Fu) << 4 | (r >> 4 & 0x0F0Fu);
        r = (r & 0x00FFu) << 8 | r >> 8;
        codes[s] = static_cast<std::uint16_t>(r >> (16 - l));
    }
    return codes;
}

// Orders `value` by its counts, equal ones as they came: counting sorts by a
// byte of the count at a time, as many as the largest count has.
void SortByCount(std::span<std::uint8_t> value,
                 const std::array<std::uint32_t, 256>& count) noexcept {
    std::uint32_t largest = 0;
    for (const std::uint8_t v : value) largest = std::max(largest, count[v]);
    std::array<std::uint8_t, 256> other;
    for (unsigned shift = 0; shift < 32 && largest >> shift != 0; shift += 8) {
        std::array<std::uint16_t, 257> start{};
        for (const std::uint8_t v : value) ++start[(count[v] >> shift & 0xFFu) + 1];
        for (std::size_t d = 1; d < 256; ++d) {
            start[d] = static_cast<std::uint16_t>(start[d] + start[d - 1]);
        }
        for (const std::uint8_t v : value) other[start[count[v] >> shift & 0xFFu]++] = v;
        std::copy_n(other.begin(), value.size(), value.begin());
    }
}

// Huffman's lengths for `count`, none above `kByteCodeMaxBits`: a tree that
// comes out deeper is built again over flattened counts, which end equal and
// so at eight bits. Returns how many values occur.
std::size_t LengthsOf(std::array<std::uint32_t, 256> count, Lengths& length) noexcept {
    std::array<std::uint8_t, 256> ascending;
    std::size_t n = 0;
    for (std::size_t s = 0; s < 256; ++s) {
        if (count[s] != 0) ascending[n++] = static_cast<std::uint8_t>(s);
    }
    length.fill(0);
    if (n == 1) length[ascending[0]] = 1;
    if (n < 2) return n;
    std::array<std::uint8_t, 256> value;  // `ascending` by weight, equal weights by value
    for (;;) {
        std::copy_n(ascending.begin(), n, value.begin());
        SortByCount(std::span(value).first(n), count);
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
    const auto* const bytes = reinterpret_cast<const unsigned char*>(in.data());
    // Four counts taken by turns, so a run of one value does not wait for its
    // own last store.
    std::array<std::array<std::uint32_t, 256>, 4> turn{};
    std::size_t i = 0;
    for (; i + 4 <= in.size(); i += 4) {
        ++turn[0][bytes[i]];
        ++turn[1][bytes[i + 1]];
        ++turn[2][bytes[i + 2]];
        ++turn[3][bytes[i + 3]];
    }
    for (; i < in.size(); ++i) ++turn[0][bytes[i]];
    std::array<std::uint32_t, 256> count;
    for (std::size_t s = 0; s < 256; ++s) {
        count[s] = turn[0][s] + turn[1][s] + turn[2][s] + turn[3][s];
    }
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
    std::array<std::uint32_t, 256> coded;  // a value's code, and its length above bit 16
    for (std::size_t s = 0; s < 256; ++s) coded[s] = codes[s] | std::uint32_t{length[s]} << 16;
    std::byte* at = out.data() + head;
    const std::byte* const end = out.data() + size;
    std::uint64_t held = 0;
    unsigned held_bits = 0;
    const auto hold = [&](unsigned char value) {
        const std::uint32_t code = coded[value];
        held |= std::uint64_t{code & 0xFFFFu} << held_bits;
        held_bits += code >> 16;
    };
    // Four codes, 48 bits at most, over the under eight held, then all eight
    // bytes stored and the whole ones of them kept: no branch on the data. The
    // last bytes of the stream, which eight would run past, go one at a time.
    static_assert(4 * kByteCodeMaxBits + 7 <= 64);
    static_assert(std::endian::native == std::endian::little);
    i = 0;
    for (; i + 4 <= in.size() && end - at >= 8; i += 4) {
        hold(bytes[i]);
        hold(bytes[i + 1]);
        hold(bytes[i + 2]);
        hold(bytes[i + 3]);
        std::memcpy(at, &held, sizeof(held));
        at += held_bits / 8;
        held >>= held_bits & ~7u;
        held_bits &= 7u;
    }
    for (; i < in.size(); ++i) {
        hold(bytes[i]);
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
