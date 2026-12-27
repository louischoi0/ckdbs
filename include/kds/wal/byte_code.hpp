#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

// **A byte stream under its own prefix code**: a canonical Huffman code over
// the bytes that occur, carried in front of the coded bits. What a log
// record's payload is coded by where it pays (`payload.hpp`, a packed page
// image's format 2). Pure functions; a coded stream is read from itself
// alone.
//
//   [ 32 bytes: bit `s % 8` of byte `s / 8` set when byte value `s` occurs ]
//   [ a nibble for each such value, ascending, the low nibble of a byte
//     first: its code's length, 1 to 12; a last odd nibble's partner is 0 ]
//   [ the codes, each with its first bit lowest, packed from bit 0 of the
//     first byte up; the last byte's unused bits are 0 ]
//
// Codes are canonical: ascending by length, then by value. One value alone
// has the one-bit code 0. The count of coded bytes is the caller's to carry.

namespace kds::wal {

inline constexpr unsigned kByteCodeMaxBits = 12;
inline constexpr std::size_t kByteCodeMapSize = 256 / 8;

// The coded stream's size, or 0 where `in` is empty or the stream does not
// fit `out`, of which nothing is then to be read.
std::size_t EncodeByteCode(std::span<const std::byte> in, std::span<std::byte> out) noexcept;

// Rebuilds exactly `out.size()` bytes from `in`, all of which must be spent.
// False on anything that is not one whole stream of that many bytes; `out`
// then holds nothing to keep.
bool DecodeByteCode(std::span<const std::byte> in, std::span<std::byte> out) noexcept;

}  // namespace kds::wal
