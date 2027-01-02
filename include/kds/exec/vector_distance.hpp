#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "kds/base/status.hpp"

// The distances between two vectors (TYPE-AC-001, `types.md`).
//
// `[quiet-wrong]` **One specification, the same bits on every CPU** (M5):
// - a sum runs in `float32` over 32 lanes, element `i` in lane `i mod 32`,
//   each step a multiply and then an add, **never fused**;
// - elements past the last whole 32 fill the first lanes;
// - the lanes fold in halves, lane `j` taking lane `j + n/2`;
// - what follows a sum is done once in `float64`, by operations IEEE 754
//   rounds one way: add, subtract, multiply, divide, square root.
//
// Every kernel answers those bits, so which one runs is a matter of speed
// alone. The file is built with contraction off (CMakeLists.txt): a compiler
// may otherwise fuse a multiply and an add unasked. A kernel is listed only
// where a host has run `vector_distance_test.cpp`'s corpus on it.
//
// No state but the kernel chosen once at start; no lock, no allocation.

namespace kds::exec {

// The elements are `float32` little-endian, as a vector's value holds them
// (`AdmitVector`): finite, and no negative zero.

enum class VectorDistance : unsigned char { kL2, kCosine, kInnerProduct };

// The distance of two values of one length, the length one or more elements'.
//   kL2            the square root of the sum of squared differences
//   kCosine        1 - a.b / sqrt(a.a * b.b), the quotient held to [-1, 1]
//   kInnerProduct  a.b itself, larger being nearer
// A sum that is not finite is `OutOfRange`. A cosine with a vector of zeros,
// which has no direction, is `InvalidArgument` (Q3), and with one whose squares
// sum to less than float32's least normal number, `OutOfRange`. No refusal carries a byte: the caller adds it.
StatusOr<double> DistanceOf(VectorDistance distance, std::string_view a, std::string_view b);

// The three sums a distance is made of; a kernel fills those its form reads.
struct VectorSums {
    float ab = 0;  // the products, or for kL2 the squared differences
    float aa = 0;  // kCosine alone
    float bb = 0;
};

struct VectorKernel {
    std::string_view name;
    bool supported = false;  // by this CPU
    void (*l2)(const char* a, const char* b, std::size_t n, VectorSums& out) = nullptr;
    void (*inner)(const char* a, const char* b, std::size_t n, VectorSums& out) = nullptr;
    void (*cosine)(const char* a, const char* b, std::size_t n, VectorSums& out) = nullptr;
};

// Every kernel this build has, the scalar first and the fastest last.
std::span<const VectorKernel> VectorKernels() noexcept;

}  // namespace kds::exec
