// TYPE-AC-001-S0, H5: what carrying a vector as the literal it spells costs,
// one value at a time, on the engine's own lexer (`HoleValueOfLiteral`).
//
//   carry_probe            prints a table, N by step, median of 5 batches
//
// render: N float32 to '[a,b,...]' by the fewest digits that read back
// lex:    the quoted text read as the kept bind reads it
// parse:  the text to N finite float32, a negative zero stored as zero
// bytes:  the other way, 4N bytes checked finite and copied
// Every value is checked to come back with the same bits.
#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "kds/parser/kept_parse.hpp"

using Clock = std::chrono::steady_clock;

static std::string Render(const std::vector<float>& v) {
    std::string out;
    out.reserve(v.size() * 12 + 4);
    out += "'[";
    char buf[32];
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i != 0) out += ',';
        out.append(buf, std::to_chars(buf, buf + sizeof buf, v[i]).ptr);
    }
    out += "]'";
    return out;
}

static bool Parse(const std::string& s, std::vector<float>& out) {
    out.clear();
    const char* p = s.data();
    const char* const end = p + s.size();
    if (p == end || *p++ != '[') return false;
    while (true) {
        while (p < end && *p == ' ') ++p;
        float f = 0;
        const auto r = std::from_chars(p, end, f);
        if (r.ec != std::errc{} || !std::isfinite(f)) return false;
        out.push_back(f == 0 ? 0.0f : f);
        p = r.ptr;
        while (p < end && *p == ' ') ++p;
        if (p == end) return false;
        if (*p == ']') return p + 1 == end;
        if (*p++ != ',') return false;
    }
}

template <typename F>
static double MedianUs(F&& f) {
    const int inner = 200;
    std::vector<double> us;
    for (int b = 0; b < 5; ++b) {
        const auto t = Clock::now();
        for (int i = 0; i < inner; ++i) f(i);
        us.push_back(std::chrono::duration<double, std::micro>(Clock::now() - t).count() / inner);
    }
    std::sort(us.begin(), us.end());
    return us[2];
}

int main() {
    std::printf("%6s %-9s %8s %10s %10s %10s %10s %10s\n", "N", "elements", "text B", "render us",
                "lex us", "parse us", "sum us", "bytes us");
    for (const bool bits : {false, true}) {
        for (const int n : {128, 768, 1536, 4096}) {
            // unit: a normal draw scaled as a unit vector's elements are;
            // any: any finite bit pattern, the longest text
            std::mt19937_64 rng(7);
            std::normal_distribution<float> normal(0, 1 / std::sqrt(static_cast<float>(n)));
            std::vector<std::vector<float>> values(16);
            for (auto& v : values) {
                while (static_cast<int>(v.size()) < n) {
                    const float f = bits ? std::bit_cast<float>(static_cast<std::uint32_t>(rng()))
                                         : normal(rng);
                    if (std::isfinite(f)) v.push_back(f == 0 ? 0.0f : f);
                }
            }
            std::vector<std::string> texts, inner;
            std::size_t size = 0;
            for (const auto& v : values) {
                texts.push_back(Render(v));
                auto hole = kds::parser::HoleValueOfLiteral(texts.back());
                if (!hole.ok()) return std::puts("the lexer refused the literal"), 1;
                inner.push_back(hole.value().value.str_val);
                size += texts.back().size();
                std::vector<float> back;
                if (!Parse(inner.back(), back) || back.size() != v.size() ||
                    std::memcmp(back.data(), v.data(), 4 * v.size()) != 0) {
                    return std::puts("a value did not read back"), 1;
                }
            }
            volatile std::size_t sink = 0;
            std::vector<float> out;
            const double render = MedianUs([&](int i) { sink = Render(values[i & 15]).size(); });
            const double lex = MedianUs([&](int i) {
                sink = kds::parser::HoleValueOfLiteral(texts[i & 15]).value().value.str_val.size();
            });
            const double parse = MedianUs([&](int i) { sink = Parse(inner[i & 15], out); });
            const double raw = MedianUs([&](int i) {
                const auto& v = values[i & 15];
                bool finite = true;
                for (const float f : v) finite &= std::isfinite(f);
                sink = finite + std::string(reinterpret_cast<const char*>(v.data()), 4 * v.size()).size();
            });
            std::printf("%6d %-9s %8zu %10.2f %10.2f %10.2f %10.2f %10.2f\n", n, bits ? "any" : "unit",
                        size / 16, render, lex, parse, render + lex + parse, raw);
        }
    }
}
