#pragma once

#include <cstddef>
#include <cstdint>

// SipHash-2-4 (Aumasson and Bernstein, 2012): a keyed function of a short
// message under a 128-bit key, used where a value must not be computable by
// a party that does not hold the key - a WAL record's tag
// (`wal/record.hpp`), whose reader must refuse bytes the stream did not
// write (`docs/spec/wal.md` §4.2).
//
// Two forms. `SipHash24Words` takes whole 64-bit words, which is all the
// record tag needs and costs no byte handling; it equals the reference
// function over the words' little-endian bytes. `SipHash24` takes bytes and
// exists so that the reference vectors can be checked against this file
// (`tests/siphash_test.cpp`).
//
// No lock, no state: both are pure functions.

namespace kds {

namespace siphash_detail {

constexpr std::uint64_t Rotl(std::uint64_t x, int b) noexcept {
    return (x << b) | (x >> (64 - b));
}

struct State {
    std::uint64_t v0, v1, v2, v3;

    constexpr State(std::uint64_t k0, std::uint64_t k1) noexcept
        : v0(k0 ^ 0x736F6D6570736575ULL),
          v1(k1 ^ 0x646F72616E646F6DULL),
          v2(k0 ^ 0x6C7967656E657261ULL),
          v3(k1 ^ 0x7465646279746573ULL) {}

    constexpr void Round() noexcept {
        v0 += v1; v1 = Rotl(v1, 13); v1 ^= v0; v0 = Rotl(v0, 32);
        v2 += v3; v3 = Rotl(v3, 16); v3 ^= v2;
        v0 += v3; v3 = Rotl(v3, 21); v3 ^= v0;
        v2 += v1; v1 = Rotl(v1, 17); v1 ^= v2; v2 = Rotl(v2, 32);
    }

    // The two compression rounds of one message word.
    constexpr void Absorb(std::uint64_t m) noexcept {
        v3 ^= m;
        Round();
        Round();
        v0 ^= m;
    }

    // The four finalization rounds.
    constexpr std::uint64_t Finish() noexcept {
        v2 ^= 0xFF;
        Round();
        Round();
        Round();
        Round();
        return v0 ^ v1 ^ v2 ^ v3;
    }
};

}  // namespace siphash_detail

// SipHash-2-4 of `count` 64-bit words, each taken as its eight little-endian
// bytes: the reference function over a message of `8 * count` bytes.
constexpr std::uint64_t SipHash24Words(std::uint64_t k0, std::uint64_t k1,
                                       const std::uint64_t* words, std::size_t count) noexcept {
    siphash_detail::State s(k0, k1);
    for (std::size_t i = 0; i < count; ++i) s.Absorb(words[i]);
    // The last block: no message bytes left, the length's low byte on top.
    s.Absorb(static_cast<std::uint64_t>((8 * count) & 0xFF) << 56);
    return s.Finish();
}

// SipHash-2-4 of `size` bytes.
constexpr std::uint64_t SipHash24(std::uint64_t k0, std::uint64_t k1, const unsigned char* data,
                                  std::size_t size) noexcept {
    siphash_detail::State s(k0, k1);
    const std::size_t whole = size - size % 8;
    for (std::size_t i = 0; i < whole; i += 8) {
        std::uint64_t m = 0;
        for (int b = 0; b < 8; ++b) m |= static_cast<std::uint64_t>(data[i + b]) << (8 * b);
        s.Absorb(m);
    }
    std::uint64_t last = static_cast<std::uint64_t>(size & 0xFF) << 56;
    for (std::size_t b = 0; b < size - whole; ++b) {
        last |= static_cast<std::uint64_t>(data[whole + b]) << (8 * b);
    }
    s.Absorb(last);
    return s.Finish();
}

}  // namespace kds
