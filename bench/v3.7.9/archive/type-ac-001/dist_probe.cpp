// L2 squared distance, 768 float32: one specification of 32 lanes and a
// pairwise fold, with a fused multiply-add and without one, at three vector widths.
#include <immintrin.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
constexpr int L = 32;
static float Fold(float* a) { for (int n = L; n > 1; n /= 2) for (int i = 0; i < n / 2; i++) a[i] += a[i + n / 2]; return a[0]; }
#define BODY(V, W, ZERO, LOAD, SUB, STEP, STORE) \
  V a[L / W]; for (auto& v : a) v = ZERO(); \
  for (int i = 0; i < d; i += L) { _Pragma("GCC unroll 16") for (int j = 0; j < L / W; j++) { V t = SUB(LOAD(x + i + W * j), LOAD(y + i + W * j)); a[j] = STEP; } } \
  alignas(64) float b[L]; for (int j = 0; j < L / W; j++) STORE(b + W * j, a[j]); return Fold(b);
float Sse2(const float* x, const float* y, int d) { BODY(__m128, 4, _mm_setzero_ps, _mm_loadu_ps, _mm_sub_ps, _mm_add_ps(a[j], _mm_mul_ps(t, t)), _mm_store_ps) }
__attribute__((target("avx2"))) float Avx2(const float* x, const float* y, int d) { BODY(__m256, 8, _mm256_setzero_ps, _mm256_loadu_ps, _mm256_sub_ps, _mm256_add_ps(a[j], _mm256_mul_ps(t, t)), _mm256_store_ps) }
__attribute__((target("avx2,fma"))) float Avx2F(const float* x, const float* y, int d) { BODY(__m256, 8, _mm256_setzero_ps, _mm256_loadu_ps, _mm256_sub_ps, _mm256_fmadd_ps(t, t, a[j]), _mm256_store_ps) }
__attribute__((target("avx512f"))) float Avx5(const float* x, const float* y, int d) { BODY(__m512, 16, _mm512_setzero_ps, _mm512_loadu_ps, _mm512_sub_ps, _mm512_add_ps(a[j], _mm512_mul_ps(t, t)), _mm512_store_ps) }
__attribute__((target("avx512f"))) float Avx5F(const float* x, const float* y, int d) { BODY(__m512, 16, _mm512_setzero_ps, _mm512_loadu_ps, _mm512_sub_ps, _mm512_fmadd_ps(t, t, a[j]), _mm512_store_ps) }
__attribute__((optimize("no-tree-vectorize"))) float Scalar(const float* x, const float* y, int d) { float a[L] = {}; for (int i = 0; i < d; i += L) for (int j = 0; j < L; j++) { float t = x[i + j] - y[i + j]; a[j] += t * t; } return Fold(a); }
int main() {
  const int D = 768, N = 256; std::vector<float> X(N * D), q(D); std::mt19937 g(1); std::normal_distribution<float> n;
  for (auto& v : X) v = n(g); for (auto& v : q) v = n(g);
  struct { const char* n; float (*f)(const float*, const float*, int); bool ok; } K[] = {
    {"scalar", Scalar, true}, {"sse2", Sse2, true}, {"avx2", Avx2, (bool)__builtin_cpu_supports("avx2")}, {"avx512", Avx5, (bool)__builtin_cpu_supports("avx512f")},
    {"avx2 fma", Avx2F, (bool)__builtin_cpu_supports("fma")}, {"avx512 fma", Avx5F, (bool)__builtin_cpu_supports("avx512f")}};
  const int M = 6; volatile float sink; std::vector<double> r[M];
  for (int rep = 0; rep < 41; rep++) for (int k = 0; k < M; k++) if (K[k].ok) { auto t = std::chrono::steady_clock::now();
    for (int z = 0; z < 40; z++) for (int i = 0; i < N; i++) sink = K[k].f(&X[i * D], q.data(), D);
    r[k].push_back(std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / (40 * N)); }
  for (int k = 0; k < M; k++) if (K[k].ok) { std::sort(r[k].begin(), r[k].end()); int d = 0;
    for (int i = 0; i < N; i++) { float a = Scalar(&X[i * D], q.data(), D), b = K[k].f(&X[i * D], q.data(), D); d += memcmp(&a, &b, 4) != 0; }
    printf("%-11s median %6.1f ns  min %6.1f ns  bits differing from scalar %d of %d\n", K[k].n, r[k][20], r[k][0], d, N); }
}
