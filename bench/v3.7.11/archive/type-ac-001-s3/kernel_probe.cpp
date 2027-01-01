// H4 of TYPE-AC-001: what the one specification costs a kernel against the
// best form its CPU has. The engine's own kernels (src/exec/vector_distance.cpp,
// linked as built) beside free forms of AVX2 that hold no specification: fused,
// at 32, 64 and 96 lanes. Nanoseconds a pair, the median of 41 rounds over 256
// vectors in cache; the forms take turns within a round.
#include <immintrin.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "kds/exec/vector_distance.hpp"

using kds::exec::VectorKernel;
using kds::exec::VectorSums;

enum Form { kL2, kInner, kCosine };

template <int R, Form F>
__attribute__((target("avx2,fma"))) void Fused(const char* a, const char* b, std::size_t n,
                                               VectorSums& out) {
    const float* x = reinterpret_cast<const float*>(a);
    const float* y = reinterpret_cast<const float*>(b);
    __m256 ab[R], aa[R], bb[R];
    for (int r = 0; r < R; ++r) ab[r] = aa[r] = bb[r] = _mm256_setzero_ps();
    std::size_t i = 0;
    for (; i + 8 * R <= n; i += 8 * R) {
#pragma GCC unroll 16
        for (int r = 0; r < R; ++r) {
            const __m256 p = _mm256_loadu_ps(x + i + 8 * r);
            const __m256 q = _mm256_loadu_ps(y + i + 8 * r);
            if constexpr (F == kL2) {
                const __m256 d = _mm256_sub_ps(p, q);
                ab[r] = _mm256_fmadd_ps(d, d, ab[r]);
            } else {
                ab[r] = _mm256_fmadd_ps(p, q, ab[r]);
            }
            if constexpr (F == kCosine) {
                aa[r] = _mm256_fmadd_ps(p, p, aa[r]);
                bb[r] = _mm256_fmadd_ps(q, q, bb[r]);
            }
        }
    }
    for (; i + 8 <= n; i += 8) {
        const __m256 p = _mm256_loadu_ps(x + i);
        const __m256 q = _mm256_loadu_ps(y + i);
        const __m256 d = F == kL2 ? _mm256_sub_ps(p, q) : p;
        ab[0] = _mm256_fmadd_ps(d, F == kL2 ? d : q, ab[0]);
        if constexpr (F == kCosine) {
            aa[0] = _mm256_fmadd_ps(p, p, aa[0]);
            bb[0] = _mm256_fmadd_ps(q, q, bb[0]);
        }
    }
    const auto fold = [](__m256* v) __attribute__((target("avx2,fma"))) {
        for (int r = 1; r < R; ++r) v[0] = _mm256_add_ps(v[0], v[r]);
        alignas(32) float lane[8];
        _mm256_store_ps(lane, v[0]);
        float s = 0;
        for (float f : lane) s += f;
        return s;
    };
    out.ab = fold(ab);
    if constexpr (F == kCosine) {
        out.aa = fold(aa);
        out.bb = fold(bb);
    }
}

using Kernel = void (*)(const char*, const char*, std::size_t, VectorSums&);
struct Entry {
    std::string name;
    Kernel run;
    std::vector<double> ns;
};

int main() {
    constexpr std::size_t kPairs = 256;
    std::mt19937 gen(1);
    std::normal_distribution<float> normal;
    volatile float sink = 0;
    const char* const forms[] = {"l2", "inner", "cosine"};
    for (int f = 0; f < 3; ++f) {
        for (const std::size_t n : {std::size_t{128}, std::size_t{768}, std::size_t{4096}}) {
            std::vector<float> rows(n * kPairs), query(n);
            for (float& v : rows) v = normal(gen);
            for (float& v : query) v = normal(gen);
            std::vector<Entry> entries;
            for (const VectorKernel& k : kds::exec::VectorKernels()) {
                if (!k.supported) continue;
                entries.push_back({"spec " + std::string(k.name),
                                   f == 0 ? k.l2 : f == 1 ? k.inner : k.cosine, {}});
            }
            const Kernel free32[] = {Fused<4, kL2>, Fused<4, kInner>, Fused<4, kCosine>};
            const Kernel free64[] = {Fused<8, kL2>, Fused<8, kInner>, Fused<8, kCosine>};
            const Kernel free96[] = {Fused<12, kL2>, Fused<12, kInner>, Fused<12, kCosine>};
            entries.push_back({"free avx2 fma 32", free32[f], {}});
            entries.push_back({"free avx2 fma 64", free64[f], {}});
            entries.push_back({"free avx2 fma 96", free96[f], {}});
            const int repeat = n == 128 ? 120 : n == 768 ? 24 : 5;
            for (int round = 0; round < 41; ++round) {
                for (Entry& e : entries) {
                    VectorSums sums;
                    const auto t = std::chrono::steady_clock::now();
                    for (int z = 0; z < repeat; ++z) {
                        for (std::size_t i = 0; i < kPairs; ++i) {
                            e.run(reinterpret_cast<const char*>(&rows[i * n]),
                                  reinterpret_cast<const char*>(query.data()), n, sums);
                            sink = sums.ab;
                        }
                    }
                    e.ns.push_back(std::chrono::duration<double, std::nano>(
                                       std::chrono::steady_clock::now() - t)
                                       .count() /
                                   (repeat * kPairs));
                }
            }
            std::printf("%-7s n=%-5zu", forms[f], n);
            for (Entry& e : entries) {
                std::sort(e.ns.begin(), e.ns.end());
                std::printf("  %s %.1f", e.name.c_str(), e.ns[20]);
            }
            std::printf("\n");
        }
    }
    (void)sink;
}
