#include "kds/exec/column_estimate.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "kds/base/int128.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/exec/column_gather.hpp"
#include "kds/exec/row_codec.hpp"

namespace kds::exec {

namespace {

using parser::AstValue;
using parser::CompareOp;
using parser::ValueType;
using stats::ColumnStatistic;

double Share(const ColumnStatistic& s, double rows) noexcept {
    return std::clamp(rows / static_cast<double>(s.rows_read), 0.0, 1.0);
}

// The sampled rows the common list leaves out, NULLs apart.
double Unlisted(const ColumnStatistic& s) noexcept {
    double rows = static_cast<double>(s.rows_read) - static_cast<double>(s.nulls);
    for (const ColumnStatistic::Common& c : s.common) rows -= static_cast<double>(c.rows);
    return std::max(rows, 0.0);
}

// Whether the statistic saw a value at or below `v` and one at or above it.
bool Within(const ColumnStatistic& s, const AstValue& v) {
    bool below = false;
    bool above = false;
    const auto see = [&](const AstValue& seen) {
        below = below || CompareValues(s.type_val, seen, v, CompareOp::kLte);
        above = above || CompareValues(s.type_val, seen, v, CompareOp::kGte);
    };
    for (const ColumnStatistic::Common& c : s.common) see(c.value);
    if (!s.bounds.empty()) {
        see(s.bounds.front());
        see(s.bounds.back());
    }
    return below && above;
}

// A value on a number line, for interpolation alone; nullopt for a type with
// none (a uuid).
std::optional<double> Number(std::uint32_t type_val, const AstValue& v) {
    switch (v.type) {
        case ValueType::kInt:
            if (type_val == catalog::kTypeValUint64) {
                const auto wide = ValueAsUint64(v);
                if (!wide.ok()) return std::nullopt;
                return static_cast<double>(wide.value());
            }
            return static_cast<double>(v.int_val);
        case ValueType::kDecimal: return static_cast<double>(v.int_val);
        case ValueType::kDecimalWide:
            return static_cast<double>(Int128FromHalves(v.dec_hi, v.int_val));
        case ValueType::kFloat: return std::bit_cast<double>(v.int_val);
        default: return std::nullopt;
    }
}

// The share of the histogram's rows below `v`: the buckets under it, and the
// part of its own. A bucket is entered only where its bounds differ, and the
// doubles may still agree where the values do not: half of it then.
double Below(const ColumnStatistic& s, const AstValue& v) {
    const auto above =
        std::upper_bound(s.bounds.begin(), s.bounds.end(), v, [&](const auto& a, const auto& b) {
            return CompareValues(s.type_val, a, b, CompareOp::kLt);
        });
    if (above == s.bounds.begin()) return 0;
    if (above == s.bounds.end()) return 1;
    const auto from = Number(s.type_val, *(above - 1));
    const auto to = Number(s.type_val, *above);
    const auto at = Number(s.type_val, v);
    double part = 0.5;
    if (from.has_value() && to.has_value() && at.has_value() && *to > *from &&
        std::isfinite(*to - *from)) {
        part = std::clamp((*at - *from) / (*to - *from), 0.0, 1.0);
    }
    const auto whole = static_cast<double>(above - 1 - s.bounds.begin());
    return (whole + part) / static_cast<double>(s.bounds.size() - 1);
}

// The rows between two ends, either absent, each inside what was seen.
double Between(const ColumnStatistic& s, const StepPredicate* low, const StepPredicate* high) {
    double rows = 0;
    for (const ColumnStatistic::Common& c : s.common) {
        const auto passes = [&](const StepPredicate* end) {
            return end == nullptr ||
                   CompareValues(s.type_val, c.value, end->rhs.literal, end->op);
        };
        if (passes(low) && passes(high)) rows += static_cast<double>(c.rows);
    }
    double part = 0.5;  // a rest with no histogram: nothing says where it lies
    if (s.bounds.size() >= 2) {
        part = (high == nullptr ? 1.0 : Below(s, high->rhs.literal)) -
               (low == nullptr ? 0.0 : Below(s, low->rhs.literal));
    }
    return Share(s, rows + Unlisted(s) * std::max(part, 0.0));
}

// The rows a window as wide as `low`..`high` holds on average, laid round
// each value the statistic lists and each bucket's middle, by their rows. The
// rows up to a point are looked up, not summed: a search prices its window
// once an order.
std::optional<double> AverageWindow(const ColumnStatistic& s, const AstValue& low,
                                    const AstValue& high) {
    const auto from = Number(s.type_val, low);
    const auto to = Number(s.type_val, high);
    if (!from.has_value() || !to.has_value()) return std::nullopt;
    const double half = std::max(*to - *from, 0.0) / 2;
    std::vector<std::pair<double, double>> listed;  // a value, and the rows up to it
    listed.reserve(s.common.size());
    for (const ColumnStatistic::Common& c : s.common) {
        const auto at = Number(s.type_val, c.value);
        if (!at.has_value()) return std::nullopt;
        listed.emplace_back(*at, static_cast<double>(c.rows));
    }
    std::sort(listed.begin(), listed.end());
    for (std::size_t i = 1; i < listed.size(); ++i) listed[i].second += listed[i - 1].second;
    std::vector<double> edges;
    edges.reserve(s.bounds.size());
    for (const AstValue& bound : s.bounds) {
        const auto at = Number(s.type_val, bound);
        if (!at.has_value()) return std::nullopt;
        edges.push_back(*at);
    }
    const double each =
        edges.size() < 2 ? 0 : Unlisted(s) / static_cast<double>(edges.size() - 1);

    // The rows below `x`, and with `at_too` those at it.
    const auto upto = [&](double x, bool at_too) {
        const auto value = std::partition_point(
            listed.begin(), listed.end(),
            [&](const auto& v) { return at_too ? v.first <= x : v.first < x; });
        double rows = value == listed.begin() ? 0 : (value - 1)->second;
        const auto edge = std::partition_point(
            edges.begin(), edges.end(), [&](double e) { return at_too ? e <= x : e < x; });
        if (edge == edges.begin()) return rows;
        rows += each * static_cast<double>(edge - 1 - edges.begin());
        if (edge != edges.end()) rows += each * (x - *(edge - 1)) / (*edge - *(edge - 1));
        return rows;
    };
    double weight = 0;
    double sum = 0;
    const auto centre = [&](double at, double rows) {
        weight += rows;
        sum += rows * (upto(at + half, true) - upto(at - half, false));
    };
    for (std::size_t i = 0; i < listed.size(); ++i) {
        centre(listed[i].first, listed[i].second - (i == 0 ? 0 : listed[i - 1].second));
    }
    for (std::size_t i = 1; i < edges.size(); ++i) {
        centre(edges[i - 1] / 2 + edges[i] / 2, each);
    }
    if (weight <= 0 || !std::isfinite(sum)) return std::nullopt;
    return Share(s, sum / weight);
}

std::optional<double> EqualityShare(const ColumnStatistic& s, const AstValue& v, bool average) {
    // A spilled value was counted and not read, so what is not listed may be
    // any number of rows.
    if (average || v.type == ValueType::kParam) {
        if (s.spilled != 0 || s.distinct < 1) return std::nullopt;
        return (1.0 - NullShare(s)) / s.distinct;
    }
    for (const ColumnStatistic::Common& c : s.common) {
        if (CompareValues(s.type_val, c.value, v, CompareOp::kEq)) {
            return Share(s, static_cast<double>(c.rows));
        }
    }
    const double rest = Unlisted(s);
    const double values = s.distinct - static_cast<double>(s.common.size());
    // **A value the statistic never saw** (CY-Q17): beside a list that is the
    // whole of it, or outside its range, it may be the one written since.
    if (s.spilled != 0 || rest <= 0 || values <= 0) return std::nullopt;
    if (HasHistogram(s.type_val) && !Within(s, v)) return std::nullopt;
    return Share(s, rest / std::max(values, 1.0));
}

}  // namespace

double NullShare(const ColumnStatistic& s) noexcept {
    return Share(s, static_cast<double>(s.nulls));
}

std::optional<TruthShare> CompareShare(const ColumnStatistic& s, CompareOp op,
                                       const AstValue& literal, bool average) {
    if (s.rows_read == 0) return std::nullopt;
    const double null = NullShare(s);
    if (op == CompareOp::kIsNull) return TruthShare{null, 0};
    if (op == CompareOp::kIsNotNull) return TruthShare{1.0 - null, 0};
    if (literal.type == ValueType::kNull) return std::nullopt;
    std::optional<double> matched;
    switch (op) {
        case CompareOp::kEq:
        case CompareOp::kNeq:
            matched = EqualityShare(s, literal, average);
            if (matched.has_value() && op == CompareOp::kNeq) {
                matched = std::max(1.0 - null - *matched, 0.0);
            }
            break;
        case CompareOp::kLt:
        case CompareOp::kLte:
        case CompareOp::kGt:
        case CompareOp::kGte: {
            // One open end has no width to average.
            if (average || !HasHistogram(s.type_val) || !Within(s, literal)) return std::nullopt;
            StepPredicate end;
            end.op = op;
            end.rhs.kind = OperandKind::kLiteral;
            end.rhs.literal = literal;
            const bool low = op == CompareOp::kGt || op == CompareOp::kGte;
            matched = Between(s, low ? &end : nullptr, low ? nullptr : &end);
            break;
        }
        default: return std::nullopt;
    }
    if (!matched.has_value()) return std::nullopt;
    return TruthShare{*matched, null};
}

std::optional<double> WindowShare(const ColumnStatistic& s, const StepPredicate& low,
                                  const StepPredicate& high, bool average) {
    if (s.rows_read == 0 || !HasHistogram(s.type_val)) return std::nullopt;
    if (average) return AverageWindow(s, low.rhs.literal, high.rhs.literal);
    if (!Within(s, low.rhs.literal) || !Within(s, high.rhs.literal)) return std::nullopt;
    return Between(s, &low, &high);
}

}  // namespace kds::exec
