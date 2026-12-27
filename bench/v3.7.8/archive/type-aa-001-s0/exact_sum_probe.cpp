// TYPE-AA-001-S0's probe for Q4 (c): what an exactly rounded float64 sum
// costs a row and a group beside the folds the engine has.
//
//   g++ -O3 -std=c++20 -o exact_sum_probe exact_sum_probe.cpp
//   exact_sum_probe [values, default 10000000] [file: the first 200000 values]
//
// The exact fold is a long accumulator: a fixed-point integer wide enough
// for every finite double (2^-1074 to 2^1024), in 32-bit digits held in
// int64 limbs, so that additions carry nothing for 2^30 rows. Its state
// after any fold order is one integer, so the one rounding at the end is
// one answer. Standalone: it links nothing of the engine.
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace {

constexpr int kBias = 1074;                           // bit 0 is 2^-1074
constexpr int kLimbs = (1074 + 1024 + 64) / 32 + 2;   // 64 bits of row count

struct Exact {
    std::int64_t limb[kLimbs] = {};
    std::uint32_t pending = 0;

    void Add(double v) {
        const std::uint64_t bits = std::bit_cast<std::uint64_t>(v);
        const int exp = static_cast<int>((bits >> 52) & 0x7FF);
        std::uint64_t mant = bits & ((std::uint64_t{1} << 52) - 1);
        if (exp != 0) mant |= std::uint64_t{1} << 52;
        const int at = exp == 0 ? 0 : exp - 1;  // the mantissa's low bit over 2^-1074
        const int k = at >> 5;
        const unsigned __int128 wide = static_cast<unsigned __int128>(mant) << (at & 31);
        const std::int64_t sign = (bits >> 63) != 0 ? -1 : 1;
        limb[k] += sign * static_cast<std::int64_t>(static_cast<std::uint32_t>(wide));
        limb[k + 1] += sign * static_cast<std::int64_t>(static_cast<std::uint32_t>(wide >> 32));
        limb[k + 2] += sign * static_cast<std::int64_t>(static_cast<std::uint32_t>(wide >> 64));
        if (++pending == (1u << 30)) Carry();
    }
    void Carry() {
        std::int64_t c = 0;
        for (int i = 0; i < kLimbs - 1; ++i) {
            const std::int64_t t = limb[i] + c;
            c = t >> 32;
            limb[i] = t & 0xFFFFFFFF;
        }
        limb[kLimbs - 1] += c;
        pending = 0;
    }
    // Round half to even; a total past the finite range answers infinity,
    // which the engine would refuse.
    double Round() {
        Carry();
        const bool neg = limb[kLimbs - 1] < 0;
        if (neg) {
            for (auto& l : limb) l = -l;
            Carry();
        }
        int top = kLimbs - 1;
        while (top >= 0 && limb[top] == 0) --top;
        if (top < 0) return 0.0;
        const int high = top * 32 + 63 - std::countl_zero(static_cast<std::uint64_t>(limb[top]));
        const auto bit = [&](int i) { return i < 0 ? 0u : unsigned((limb[i >> 5] >> (i & 31)) & 1); };
        const int low = std::max(high - 52, 0);
        std::uint64_t mant = 0;
        for (int i = high; i >= low; --i) mant = (mant << 1) | bit(i);
        if (low > 0 && bit(low - 1) != 0) {
            bool sticky = false;
            for (int i = low - 2; i >= 0 && !sticky; --i) sticky = bit(i) != 0;
            if (sticky || (mant & 1) != 0) ++mant;
        }
        const double out = std::ldexp(static_cast<double>(mant), low - kBias);
        return neg ? -out : out;
    }
};

template <typename F>
double NsPerRow(std::size_t n, F&& body) {
    double best = 1e30;
    for (int rep = 0; rep < 5; ++rep) {
        const auto t0 = std::chrono::steady_clock::now();
        body();
        const std::chrono::duration<double, std::nano> d = std::chrono::steady_clock::now() - t0;
        best = std::min(best, d.count() / static_cast<double>(n));
    }
    return best;
}

}  // namespace

int main(int argc, char** argv) {
    const std::size_t n = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 10'000'000;
    std::mt19937_64 rng(1);
    std::vector<double> v(n);
    std::vector<std::int64_t> ints(n);
    std::uniform_real_distribution<double> mant(-1.0, 1.0);
    for (std::size_t i = 0; i < n; ++i) {
        v[i] = std::ldexp(mant(rng), static_cast<int>(rng() % 60) - 30);
        ints[i] = static_cast<std::int64_t>(rng() % 2'000'000) - 1'000'000;
    }
    if (argc > 2) {
        std::FILE* f = std::fopen(argv[2], "wb");
        const std::size_t m = std::min<std::size_t>(n, 200'000);
        if (f == nullptr || std::fwrite(v.data(), 8, m, f) != m || std::fclose(f) != 0) return 1;
        Exact e;
        for (std::size_t i = 0; i < m; ++i) e.Add(v[i]);
        std::printf("exact sum of the first %zu values: %a\n", m, e.Round());
    }

    volatile std::int64_t isink = 0;
    volatile double dsink = 0;
    bool overflow = false;
    std::printf("rows %zu, best of 5\n", n);
    std::printf("int64 checked add      %6.2f ns a row, %4d bytes a group\n", NsPerRow(n, [&] {
        std::int64_t s = 0;
        for (const std::int64_t x : ints) overflow |= __builtin_add_overflow(s, x, &s);
        isink = s;
    }), 8);
    std::printf("double add             %6.2f ns a row, %4d bytes a group\n", NsPerRow(n, [&] {
        double s = 0;
        for (const double x : v) s += x;
        dsink = s;
    }), 8);
    std::printf("exact accumulator      %6.2f ns a row, %4zu bytes a group\n", NsPerRow(n, [&] {
        Exact e;
        for (const double x : v) e.Add(x);
        dsink = e.Round();
    }), sizeof(Exact));
    {
        // Ten rows a group: the state's zeroing and its rounding, amortised.
        const std::size_t groups = std::min<std::size_t>(n / 10, 100'000);
        std::printf("exact, 10 rows a group %6.2f ns a row\n", NsPerRow(groups * 10, [&] {
            for (std::size_t g = 0; g < groups; ++g) {
                Exact e;
                for (std::size_t i = 0; i < 10; ++i) e.Add(v[g * 10 + i]);
                dsink = e.Round();
            }
        }));
    }

    std::printf("\nfold order moves the answer:\n");
    for (int order = 0; order < 4; ++order) {
        double s = 0;
        Exact e;
        for (const double x : v) {
            s += x;
            e.Add(x);
        }
        std::printf("  order %d  plain %a  exact %a\n", order, s, e.Round());
        std::shuffle(v.begin(), v.end(), rng);
    }
    return overflow ? 2 : 0;
}
