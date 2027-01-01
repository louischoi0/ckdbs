#include "kds/exec/vector_distance.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#define KDS_VECTOR_X86 1
#else
#define KDS_VECTOR_X86 0
#endif

// Every register of a block in the loop's body, so the sums stay in registers.
#if defined(__clang__)
#define KDS_UNROLL _Pragma("clang loop unroll(full)")
#elif defined(__GNUC__)
#define KDS_UNROLL _Pragma("GCC unroll 32")
#else
#define KDS_UNROLL
#endif

namespace kds::exec {
namespace {

static_assert(std::endian::native == std::endian::little);  // elements are read in place
// `[quiet-wrong]` A wider intermediate would round a sum twice.
static_assert(FLT_EVAL_METHOD == 0);
#ifdef __FAST_MATH__
#error "a distance is one specification: this file is not built with fast math"
#endif

constexpr std::size_t kLanes = 32;

enum class Form { kL2, kInner, kCosine };

// The lanes folded in halves, lane `j` taking lane `j + n/2`. While a half is
// whole registers that is one register added to another, the same additions of
// the same pairs; the last register's lanes are then folded one by one.
template <typename V, std::size_t kRegisters>
[[gnu::always_inline]] inline float Fold(V (&registers)[kRegisters]) {
    KDS_UNROLL
    for (std::size_t n = kRegisters; n > 1; n /= 2) {
        KDS_UNROLL
        for (std::size_t r = 0; r < n / 2; ++r) registers[r] += registers[r + n / 2];
    }
    constexpr std::size_t kWidth = sizeof(V) / sizeof(float);
    float lane[kWidth];
    std::memcpy(lane, &registers[0], sizeof(V));
    KDS_UNROLL
    for (std::size_t n = kWidth; n > 1; n /= 2) {
        KDS_UNROLL
        for (std::size_t j = 0; j < n / 2; ++j) lane[j] += lane[j + n / 2];
    }
    return lane[0];
}

// The specification, written once over a register `V` of one or more lanes.
// An element absent from the last block is a pair of zeros there, and adds a
// zero: no lane is ever a negative zero, so the addition changes no bit.
template <typename V, Form F>
[[gnu::always_inline]] inline void Sum(const char* a, const char* b, std::size_t n,
                                       VectorSums& out) {
    constexpr std::size_t kRegisters = kLanes * sizeof(float) / sizeof(V);
    constexpr std::size_t kBlockBytes = kLanes * sizeof(float);
    V ab[kRegisters] = {};
    V aa[kRegisters] = {};
    V bb[kRegisters] = {};
    char last_a[kBlockBytes];
    char last_b[kBlockBytes];
    for (std::size_t i = 0; i < n; i += kLanes, a += kBlockBytes, b += kBlockBytes) {
        if (n - i < kLanes) {
            std::memset(last_a, 0, kBlockBytes);
            std::memset(last_b, 0, kBlockBytes);
            std::memcpy(last_a, a, (n - i) * sizeof(float));
            std::memcpy(last_b, b, (n - i) * sizeof(float));
            a = last_a;
            b = last_b;
        }
        KDS_UNROLL
        for (std::size_t r = 0; r < kRegisters; ++r) {
            V x;
            V y;
            std::memcpy(&x, a + r * sizeof(V), sizeof(V));
            std::memcpy(&y, b + r * sizeof(V), sizeof(V));
            if constexpr (F == Form::kL2) {
                const V d = x - y;
                ab[r] += d * d;
            } else {
                ab[r] += x * y;
            }
            if constexpr (F == Form::kCosine) {
                aa[r] += x * x;
                bb[r] += y * y;
            }
        }
    }
    out.ab = Fold(ab);
    if constexpr (F == Form::kCosine) {
        out.aa = Fold(aa);
        out.bb = Fold(bb);
    }
}

template <Form F>
void Scalar(const char* a, const char* b, std::size_t n, VectorSums& out) {
    Sum<float, F>(a, b, n, out);
}

#if KDS_VECTOR_X86
using V4 [[gnu::vector_size(16)]] = float;
using V8 [[gnu::vector_size(32)]] = float;

// SSE2 is x86-64's own, so this kernel asks the CPU nothing.
template <Form F>
void Sse2(const char* a, const char* b, std::size_t n, VectorSums& out) {
    Sum<V4, F>(a, b, n, out);
}

template <Form F>
__attribute__((target("avx2"))) void Avx2(const char* a, const char* b, std::size_t n,
                                          VectorSums& out) {
    Sum<V8, F>(a, b, n, out);
}
#endif

const std::array kKernels = {
    VectorKernel{"scalar", true, &Scalar<Form::kL2>, &Scalar<Form::kInner>,
                 &Scalar<Form::kCosine>},
#if KDS_VECTOR_X86
    VectorKernel{"sse2", true, &Sse2<Form::kL2>, &Sse2<Form::kInner>, &Sse2<Form::kCosine>},
    VectorKernel{"avx2", __builtin_cpu_supports("avx2") != 0, &Avx2<Form::kL2>,
                 &Avx2<Form::kInner>, &Avx2<Form::kCosine>},
#endif
};

// Chosen once at start, as the checksum's is (`storage/crc32c.cpp`).
const VectorKernel& kFastest = *std::find_if(kKernels.rbegin(), kKernels.rend(),
                                             [](const VectorKernel& k) { return k.supported; });

Status NotFinite() {
    return Status::OutOfRange("a distance's sum is outside float32's range");
}

// Why a vector whose squares sum to less than `kLeastNorm` has no cosine.
// `[quiet-wrong]` Below float32's least normal number a square is rounded to a
// few bits or to zero, and a sum of such squares is no norm: the quotient would
// be wrong by any amount and say nothing. At or above it, what 4,096 lost
// squares can add is under three parts in ten thousand of the sum.
constexpr float kLeastNorm = FLT_MIN;

Status NoDirection(std::string_view v) {
    if (std::all_of(v.begin(), v.end(), [](char c) { return c == 0; })) {
        return Status::InvalidArgument(
            "a vector of zeros has no direction, and so no cosine distance");
    }
    return Status::OutOfRange("a vector's elements are too small for a cosine distance: the "
                              "sum of their squares is below float32's normal range");
}

}  // namespace

std::span<const VectorKernel> VectorKernels() noexcept { return kKernels; }

StatusOr<double> DistanceOf(VectorDistance distance, std::string_view a, std::string_view b) {
    // The compile refuses two dimensions and the decode a wrong length, so
    // this is neither's message: reading on would pass a value's end.
    if (a.size() != b.size() || a.empty() || a.size() % sizeof(float) != 0) {
        return Status::Corruption("a distance between values of " + std::to_string(a.size()) +
                                  " and " + std::to_string(b.size()) + " bytes");
    }
    const std::size_t n = a.size() / sizeof(float);
    VectorSums sums;
    switch (distance) {
        case VectorDistance::kL2:
            kFastest.l2(a.data(), b.data(), n, sums);
            if (!std::isfinite(sums.ab)) return NotFinite();
            return std::sqrt(static_cast<double>(sums.ab));
        case VectorDistance::kInnerProduct:
            kFastest.inner(a.data(), b.data(), n, sums);
            if (!std::isfinite(sums.ab)) return NotFinite();
            return static_cast<double>(sums.ab);
        case VectorDistance::kCosine: {
            kFastest.cosine(a.data(), b.data(), n, sums);
            if (!std::isfinite(sums.ab) || !std::isfinite(sums.aa) || !std::isfinite(sums.bb)) {
                return NotFinite();
            }
            if (sums.aa < kLeastNorm) return NoDirection(a);
            if (sums.bb < kLeastNorm) return NoDirection(b);
            // The product of two `float32` is exact in `float64`, so a vector
            // against itself is 0 and not nearly 0.
            const double norms =
                std::sqrt(static_cast<double>(sums.aa) * static_cast<double>(sums.bb));
            return 1.0 - std::clamp(static_cast<double>(sums.ab) / norms, -1.0, 1.0);
        }
    }
    return Status::Corruption("a distance of an unknown form");
}

}  // namespace kds::exec
