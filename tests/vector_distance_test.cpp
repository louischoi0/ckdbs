#include "kds/exec/vector_distance.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

// TYPE-AC-001, R2 and R3, `[quiet-wrong]`: one distance, one answer. Every
// kernel this CPU has is held to the specification bit for bit, over every
// length at which a block, a tail or a page ends, and over elements at
// float32's edges. A kernel whose compiler fused a multiply with an add fails
// here; nothing else in the suite would say so.

namespace kds::exec {
namespace {

// The specification as `vector_distance.hpp` words it, element by element.
// Each step is stored through a volatile, so no compiler fuses this one.
float SpecifiedSum(const std::vector<float>& a, const std::vector<float>& b, bool squares) {
    std::array<float, 32> lane{};
    for (std::size_t i = 0; i < a.size(); ++i) {
        volatile float term = 0;
        if (squares) {
            volatile float d = a[i] - b[i];
            term = d * d;
        } else {
            term = a[i] * b[i];
        }
        volatile float sum = lane[i % 32] + term;
        lane[i % 32] = sum;
    }
    for (std::size_t n = 32; n > 1; n /= 2) {
        for (std::size_t j = 0; j < n / 2; ++j) lane[j] += lane[j + n / 2];
    }
    return lane[0];
}

std::string Bytes(const std::vector<float>& v) {
    std::string out(v.size() * sizeof(float), '\0');
    std::memcpy(out.data(), v.data(), out.size());
    return out;
}

bool SameBits(float a, float b) {
    return (std::isnan(a) && std::isnan(b)) ||
           std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

std::vector<std::size_t> Lengths() {
    std::vector<std::size_t> out;
    for (std::size_t n = 1; n <= 96; ++n) out.push_back(n);
    for (const std::size_t n : {1023, 1024, 2036, 2037, 4068, 4069, 4096}) out.push_back(n);
    return out;
}

// Finite, and no negative zero: what the gate admits.
std::vector<float> Draw(std::mt19937& gen, std::size_t n, int kind) {
    std::normal_distribution<float> normal;
    std::uniform_int_distribution<std::uint32_t> bits;
    std::vector<float> v(n);
    for (float& x : v) {
        const int k = kind == 5 ? static_cast<int>(gen() % 5) : kind;
        switch (k) {
            case 0: x = normal(gen); break;
            case 1: x = std::bit_cast<float>(bits(gen) & 0x807FFFFFu); break;  // denormal
            case 2: x = normal(gen) * 1e18f; break;   // a square near the range's end
            case 3: x = normal(gen) * 1e-20f; break;  // a square that is denormal
            default:
                do {
                    x = std::bit_cast<float>(bits(gen));
                } while (!std::isfinite(x));
        }
        if (x == 0) x = 0;
    }
    return v;
}

TEST(VectorDistance, EveryKernelAnswersTheSpecificationsBits) {
    std::mt19937 gen(20270101);
    std::size_t compared = 0;
    std::size_t finite = 0;
    for (const std::size_t n : Lengths()) {
        for (int kind = 0; kind <= 5; ++kind) {
            const std::vector<float> a = Draw(gen, n, kind);
            const std::vector<float> b = Draw(gen, n, kind);
            // Off a boundary: a value lies where its string is.
            const std::string x = "." + Bytes(a);
            const std::string y = "..." + Bytes(b);
            const float l2 = SpecifiedSum(a, b, true);
            const float ab = SpecifiedSum(a, b, false);
            const float aa = SpecifiedSum(a, a, false);
            const float bb = SpecifiedSum(b, b, false);
            finite += std::isfinite(l2) ? 1 : 0;
            for (const VectorKernel& k : VectorKernels()) {
                if (!k.supported) continue;
                VectorSums sums;
                k.l2(x.data() + 1, y.data() + 3, n, sums);
                EXPECT_TRUE(SameBits(sums.ab, l2)) << k.name << " l2 " << n << " kind " << kind;
                k.inner(x.data() + 1, y.data() + 3, n, sums);
                EXPECT_TRUE(SameBits(sums.ab, ab)) << k.name << " inner " << n << " " << kind;
                k.cosine(x.data() + 1, y.data() + 3, n, sums);
                EXPECT_TRUE(SameBits(sums.ab, ab) && SameBits(sums.aa, aa) &&
                            SameBits(sums.bb, bb))
                    << k.name << " cosine " << n << " " << kind;
                ++compared;
            }
        }
    }
    EXPECT_GE(compared, Lengths().size() * 6);  // the scalar, on every CPU
    EXPECT_GT(finite, Lengths().size() * 3) << "the corpus is mostly sums no answer uses";
}

// The corpus above would pass a fused kernel if fusing changed none of it.
TEST(VectorDistance, TheCorpusWouldNoticeAFusedStep) {
    std::mt19937 gen(7);
    int differ = 0;
    for (int i = 0; i < 64; ++i) {
        const std::vector<float> a = Draw(gen, 768, 0);
        const std::vector<float> b = Draw(gen, 768, 0);
        std::array<float, 32> lane{};
        for (std::size_t e = 0; e < a.size(); ++e) {
            lane[e % 32] = std::fma(a[e], b[e], lane[e % 32]);
        }
        for (std::size_t n = 32; n > 1; n /= 2) {
            for (std::size_t j = 0; j < n / 2; ++j) lane[j] += lane[j + n / 2];
        }
        differ += SameBits(lane[0], SpecifiedSum(a, b, false)) ? 0 : 1;
    }
    EXPECT_GT(differ, 0);
}

StatusOr<double> Of(VectorDistance d, const std::vector<float>& a, const std::vector<float>& b) {
    return DistanceOf(d, Bytes(a), Bytes(b));
}

TEST(VectorDistance, TheThreeAnswerTheirDefinitions) {
    EXPECT_EQ(Of(VectorDistance::kL2, {0, 0}, {3, 4}).value(), 5.0);
    EXPECT_EQ(Of(VectorDistance::kL2, {1, 2, 3}, {1, 2, 3}).value(), 0.0);
    EXPECT_EQ(Of(VectorDistance::kInnerProduct, {1, 2, 3}, {4, -5, 6}).value(), 12.0);
    EXPECT_EQ(Of(VectorDistance::kCosine, {2, 0}, {0, 7}).value(), 1.0);
    EXPECT_EQ(Of(VectorDistance::kCosine, {2, 0}, {-3, 0}).value(), 2.0);
    EXPECT_FALSE(std::signbit(Of(VectorDistance::kInnerProduct, {0}, {-1}).value()));
    // A vector against itself is at 0, and no quotient leaves [-1, 1].
    std::mt19937 gen(3);
    for (std::size_t n = 1; n < 200; ++n) {
        const std::vector<float> a = Draw(gen, n, 0);
        std::vector<float> b = a;
        EXPECT_EQ(Of(VectorDistance::kCosine, a, a).value(), 0.0) << n;
        for (float& x : b) x *= -1.7f;
        const double away = Of(VectorDistance::kCosine, a, b).value();
        EXPECT_LE(away, 2.0) << n;
        EXPECT_GT(away, 1.9999) << n;
    }
}

TEST(VectorDistance, WhatHasNoAnswerIsRefused) {
    const float huge = std::numeric_limits<float>::max();
    for (const VectorDistance d :
         {VectorDistance::kL2, VectorDistance::kCosine, VectorDistance::kInnerProduct}) {
        EXPECT_EQ(Of(d, {huge, 1}, {-huge, 1}).status().code(), StatusCode::kOutOfRange);
        EXPECT_EQ(Of(d, {1, 2}, {1}).status().code(), StatusCode::kCorruption);
        EXPECT_EQ(Of(d, {}, {}).status().code(), StatusCode::kCorruption);
    }
    // An infinity of each sign in two lanes folds to no number.
    EXPECT_EQ(Of(VectorDistance::kInnerProduct, {huge, huge}, {huge, -huge}).status().code(),
              StatusCode::kOutOfRange);
    EXPECT_EQ(Of(VectorDistance::kCosine, {0, 0}, {1, 2}).status().code(),
              StatusCode::kInvalidArgument);
    EXPECT_EQ(Of(VectorDistance::kCosine, {1, 2}, {0, 0}).status().code(),
              StatusCode::kInvalidArgument);
    EXPECT_EQ(Of(VectorDistance::kCosine, {1e-30f, 0}, {1, 2}).status().code(),
              StatusCode::kOutOfRange);
    // `[quiet-wrong]` One square a denormal and a hundred lost: the quotient
    // would answer 0.01 where the distance is 0.86.
    std::vector<float> faint(101, 2.6e-23f);
    faint[0] = 3.7e-23f;
    std::vector<float> axis(101, 0.0f);
    axis[0] = 1;
    EXPECT_EQ(Of(VectorDistance::kCosine, faint, axis).status().code(), StatusCode::kOutOfRange);
    EXPECT_EQ(Of(VectorDistance::kCosine, axis, faint).status().code(), StatusCode::kOutOfRange);
    EXPECT_NEAR(Of(VectorDistance::kCosine, {2e-19f, 0}, {1e-18f, 0}).value(), 0.0, 1e-6);
}

}  // namespace
}  // namespace kds::exec
