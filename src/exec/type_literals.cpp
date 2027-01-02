#include "kds/exec/type_literals.hpp"

#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <optional>
#include <utility>

#include "kds/base/float64.hpp"
#include "kds/base/uuid.hpp"
#include "kds/catalog/rows.hpp"

// See type_literals.hpp for why these are free functions and why they are
// the only gate.

namespace kds::exec {

namespace {

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// Reads exactly `count` digits, rejecting anything else. Zero-padding is
// required rather than tolerated: accepting `2026-2-3` would make the
// literal's width depend on the value, and a fixed shape is what lets the
// whole parse be a sequence of position checks.
bool ReadFixedDigits(std::string_view text, std::size_t at, std::size_t count, int& out) {
    if (at + count > text.size()) return false;
    int value = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const char c = text[at + i];
        if (!IsDigit(c)) return false;
        value = value * 10 + (c - '0');
    }
    out = value;
    return true;
}

bool IsLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int DaysInMonth(int y, int m) {
    static constexpr std::array<int, 12> kDays{31, 28, 31, 30, 31, 30,
                                               31, 31, 30, 31, 30, 31};
    if (m == 2 && IsLeapYear(y)) return 29;
    return kDays[static_cast<std::size_t>(m - 1)];
}

// Days from 1970-01-01 to y-m-d, proleptic Gregorian. Howard Hinnant's
// `days_from_civil`: exact for the whole range this type admits, and
// branch-free apart from the era split.
//
// Written out rather than taken from <chrono>'s calendar types, which are
// C++20 but arrive with a locale and a formatting machinery this engine has
// no use for - and which would put a per-value allocation on a path that
// must not have one.
std::int32_t DaysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<std::int32_t>(era * 146097 + static_cast<int>(doe) - 719468);
}

// The inverse, for rendering.
void CivilFromDays(std::int32_t epoch_day, int& y, unsigned& m, unsigned& d) {
    // 64 bits: a client's day count near the top of int32 passes it here.
    const std::int64_t z = std::int64_t{epoch_day} + 719468;
    const int era = static_cast<int>((z >= 0 ? z : z - 146096) / 146097);
    const unsigned doe = static_cast<unsigned>(z - std::int64_t{era} * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int yr = static_cast<int>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y = yr + (m <= 2);
}

Status BadLiteral(std::string_view text, std::string_view want) {
    return Status::InvalidArgument("'" + std::string(text) + "' is not a valid " +
                                    std::string(want));
}

std::string Pad(int value, int width) {
    std::string digits = std::to_string(value);
    if (static_cast<int>(digits.size()) >= width) return digits;
    return std::string(static_cast<std::size_t>(width) - digits.size(), '0') + digits;
}

// The date half of a timestamp, shared so the two parsers cannot disagree
// about what a calendar date is.
Status ParseCivilDate(std::string_view text, std::int32_t& out) {
    int y = 0, m = 0, d = 0;
    if (text.size() < 10 || text[4] != '-' || text[7] != '-' ||
        !ReadFixedDigits(text, 0, 4, y) || !ReadFixedDigits(text, 5, 2, m) ||
        !ReadFixedDigits(text, 8, 2, d)) {
        return BadLiteral(text, "date (expected YYYY-MM-DD)");
    }
    if (m < 1 || m > 12) {
        return Status::InvalidArgument("month " + std::to_string(m) + " in '" +
                                        std::string(text) + "' is out of range 1..12");
    }
    if (d < 1 || d > DaysInMonth(y, m)) {
        return Status::InvalidArgument(
            "day " + std::to_string(d) + " in '" + std::string(text) +
            "' is out of range for that month (" + std::to_string(DaysInMonth(y, m)) +
            " days)");
    }
    out = DaysFromCivil(y, static_cast<unsigned>(m), static_cast<unsigned>(d));
    return Status::OK();
}

}  // namespace

StatusOr<std::int32_t> ParseDateLiteral(std::string_view text) {
    if (text.size() != 10) {
        return BadLiteral(text, "date (expected exactly YYYY-MM-DD)");
    }
    std::int32_t day = 0;
    if (Status s = ParseCivilDate(text, day); !s.ok()) return s;
    if (day < kMinEpochDay || day > kMaxEpochDay) {
        return Status::OutOfRange("date '" + std::string(text) +
                                   "' is outside the supported range 1900-01-01..2999-12-31");
    }
    return day;
}

StatusOr<std::int64_t> ParseTimestampLiteral(std::string_view text) {
    std::int32_t day = 0;
    if (Status s = ParseCivilDate(text, day); !s.ok()) return s;

    // `YYYY-MM-DD HH:MM:SS` is nineteen characters; anything shorter is not
    // a timestamp. A date alone is deliberately *not* accepted and promoted
    // to midnight: the two types are different columns, and silently
    // widening one literal into the other is how a schema change stops
    // being visible.
    if (text.size() < 19 || (text[10] != ' ' && text[10] != 'T') || text[13] != ':' ||
        text[16] != ':') {
        return BadLiteral(text, "timestamp (expected YYYY-MM-DD HH:MM:SS[.ffffff])");
    }
    int hh = 0, mm = 0, ss = 0;
    if (!ReadFixedDigits(text, 11, 2, hh) || !ReadFixedDigits(text, 14, 2, mm) ||
        !ReadFixedDigits(text, 17, 2, ss)) {
        return BadLiteral(text, "timestamp (expected YYYY-MM-DD HH:MM:SS[.ffffff])");
    }
    // 24:00:00 is not accepted, and no leap second is: both are spellings
    // of an instant that already has one, and admitting a second spelling
    // means two stored values that render alike.
    if (hh > 23 || mm > 59 || ss > 59) {
        return Status::InvalidArgument("time in '" + std::string(text) +
                                        "' is out of range (00:00:00..23:59:59)");
    }

    std::int64_t micros = 0;
    if (text.size() > 19) {
        if (text[19] != '.') {
            return BadLiteral(text, "timestamp (expected '.' before fractional seconds)");
        }
        const std::string_view frac = text.substr(20);
        if (frac.empty() || frac.size() > 6) {
            return Status::InvalidArgument(
                "'" + std::string(text) +
                "' has " + std::to_string(frac.size()) +
                " fractional digits; a timestamp carries one to six (microseconds)");
        }
        for (char c : frac) {
            if (!IsDigit(c)) return BadLiteral(text, "timestamp (fractional part)");
            micros = micros * 10 + (c - '0');
        }
        // `.5` is half a second, not five microseconds - the fraction is
        // positional, so a short one scales up.
        for (std::size_t i = frac.size(); i < 6; ++i) micros *= 10;
    }

    const std::int64_t seconds =
        static_cast<std::int64_t>(day) * 86'400 + hh * 3'600 + mm * 60 + ss;
    const std::int64_t value = seconds * 1'000'000 + micros;
    if (value < kMinEpochMicros || value > kMaxEpochMicros) {
        return Status::OutOfRange("timestamp '" + std::string(text) +
                                   "' is outside the supported range");
    }
    return value;
}

Status CheckDecimalPrecisionScale(std::uint32_t precision, std::uint32_t scale) {
    if (precision < kMinDecimalPrecision || precision > kMaxDecimalPrecision) {
        return Status::InvalidArgument(
            "decimal precision " + std::to_string(precision) + " is outside 1.." +
            std::to_string(kMaxDecimalPrecision) +
            "; a wider decimal needs an int128 representation, which is a separate type "
            "rather than a widening of this one (docs/spec/types.md TY2)");
    }
    if (scale > precision) {
        return Status::InvalidArgument("decimal scale " + std::to_string(scale) +
                                        " exceeds its precision " + std::to_string(precision));
    }
    return Status::OK();
}

Status CheckDecimalWidePrecisionScale(std::uint32_t precision, std::uint32_t scale) {
    // Exclusive of the narrow bounds on purpose: one declaration selects
    // exactly one type, so a `decimal128(10, 2)` is refused toward the
    // 8-byte type rather than stored twice as wide.
    if (precision < kMinDecimalPrecisionWide || precision > kMaxDecimalPrecisionWide) {
        return Status::InvalidArgument(
            "wide decimal precision " + std::to_string(precision) + " is outside " +
            std::to_string(kMinDecimalPrecisionWide) + ".." +
            std::to_string(kMaxDecimalPrecisionWide) + "; up to " +
            std::to_string(kMaxDecimalPrecision) +
            " digits is the 8-byte decimal(p, s), and beyond " +
            std::to_string(kMaxDecimalPrecisionWide) + " digits exceeds an int128");
    }
    if (scale > precision) {
        return Status::InvalidArgument("decimal scale " + std::to_string(scale) +
                                        " exceeds its precision " + std::to_string(precision));
    }
    return Status::OK();
}

namespace {

// The one digit walk, shared by both widths (TY01's one-parser rule
// holding across the width split). `Acc` is the accumulator - int64 for
// the 8-byte type, Int128 for the 16-byte one - and `digit_cap` the
// representation's own ceiling, which backstops the column's `precision`
// so the multiply below can never overflow: an Acc that holds 10^cap - 1
// gains one decimal digit at a time and is range-checked before each.
template <typename Acc>
StatusOr<Acc> ParseDecimalInto(std::string_view text, std::uint8_t precision,
                               std::uint8_t scale, std::uint8_t digit_cap) {
    if (text.empty()) return BadLiteral(text, "decimal");

    std::size_t at = 0;
    bool negative = false;
    if (text[at] == '+' || text[at] == '-') {
        negative = text[at] == '-';
        ++at;
    }

    std::string_view whole = text.substr(at);
    std::string_view frac;
    if (const std::size_t dot = whole.find('.'); dot != std::string_view::npos) {
        frac = whole.substr(dot + 1);
        whole = whole.substr(0, dot);
    }
    if (whole.empty() && frac.empty()) return BadLiteral(text, "decimal");

    // **More fractional digits than the column's scale is an error.** The
    // alternative is rounding, and rounding a literal so it fits is a
    // silent wrong answer about a value someone wrote down exactly (TY6).
    if (frac.size() > scale) {
        return Status::InvalidArgument(
            "'" + std::string(text) + "' has " + std::to_string(frac.size()) +
            " fractional digits but the column's scale is " + std::to_string(scale) +
            "; this engine does not round a literal to make it fit");
    }

    Acc unscaled = 0;
    std::uint32_t digits = 0;
    const auto absorb = [&](std::string_view run) -> Status {
        for (char c : run) {
            if (!IsDigit(c)) return BadLiteral(text, "decimal");
            // Leading zeros are not significant, so `'0.05'` at scale 2 is
            // two digits and fits a decimal(2,2).
            if (digits != 0 || c != '0') ++digits;
            if (digits > digit_cap) {
                return Status::OutOfRange("'" + std::string(text) +
                                           "' has more significant digits than a decimal can "
                                           "hold (max " + std::to_string(digit_cap) + ")");
            }
            unscaled = unscaled * 10 + (c - '0');
        }
        return Status::OK();
    };
    if (Status s = absorb(whole); !s.ok()) return s;
    if (Status s = absorb(frac); !s.ok()) return s;

    // A literal shorter than the scale is exact and scales up: `'12.3'` at
    // scale 2 is 1230, because the scale is part of the value's meaning.
    // The digits it scales to are checked against the precision before any
    // multiply: the precision is at most `digit_cap`, so a value that passes
    // scales up inside Acc, where one refused here could overflow it.
    digits += static_cast<std::uint32_t>(scale - frac.size());
    if (digits > precision) {
        return Status::OutOfRange("'" + std::string(text) + "' needs " +
                                   std::to_string(digits) +
                                   " significant digits, more than the column's precision " +
                                   std::to_string(precision));
    }
    for (std::size_t i = frac.size(); i < scale; ++i) unscaled *= 10;
    return negative ? -unscaled : unscaled;
}

}  // namespace

StatusOr<std::int64_t> ParseDecimalLiteral(std::string_view text, std::uint8_t precision,
                                            std::uint8_t scale) {
    if (Status s = CheckDecimalPrecisionScale(precision, scale); !s.ok()) return s;
    return ParseDecimalInto<std::int64_t>(text, precision, scale, kMaxDecimalPrecision);
}

StatusOr<Int128> ParseDecimalLiteralWide(std::string_view text, std::uint8_t precision,
                                         std::uint8_t scale) {
    if (Status s = CheckDecimalWidePrecisionScale(precision, scale); !s.ok()) return s;
    return ParseDecimalInto<Int128>(text, precision, scale, kMaxDecimalPrecisionWide);
}

std::string FormatDate(std::int32_t epoch_day) {
    int y = 0;
    unsigned m = 0, d = 0;
    CivilFromDays(epoch_day, y, m, d);
    return Pad(y, 4) + "-" + Pad(static_cast<int>(m), 2) + "-" + Pad(static_cast<int>(d), 2);
}

std::string FormatTimestamp(std::int64_t epoch_micros) {
    // Floor division, so an instant before the epoch renders as the day it
    // falls in rather than the one after it.
    std::int64_t day = epoch_micros / (86'400LL * 1'000'000);
    std::int64_t rest = epoch_micros % (86'400LL * 1'000'000);
    if (rest < 0) {
        rest += 86'400LL * 1'000'000;
        --day;
    }
    const std::int64_t micros = rest % 1'000'000;
    const std::int64_t seconds = rest / 1'000'000;

    std::string out = FormatDate(static_cast<std::int32_t>(day)) + " " +
                      Pad(static_cast<int>(seconds / 3600), 2) + ":" +
                      Pad(static_cast<int>((seconds / 60) % 60), 2) + ":" +
                      Pad(static_cast<int>(seconds % 60), 2);
    // Six digits when non-zero, none when zero (spec §3.3 `[PROPOSED]`).
    if (micros != 0) out += "." + Pad(static_cast<int>(micros), 6);
    return out;
}

std::string FormatDecimal(std::int64_t unscaled, std::uint8_t scale) {
    const bool negative = unscaled < 0;
    // Through unsigned, so INT64_MIN does not overflow its own negation.
    std::uint64_t magnitude = negative ? (~static_cast<std::uint64_t>(unscaled) + 1)
                                       : static_cast<std::uint64_t>(unscaled);
    std::string digits = std::to_string(magnitude);
    if (scale == 0) return negative ? "-" + digits : digits;

    if (digits.size() <= scale) {
        digits.insert(0, static_cast<std::size_t>(scale) + 1 - digits.size(), '0');
    }
    // **Exactly `scale` fractional digits, trailing zeros included.** `12.30`
    // and `12.3` are the same number and not the same value here: the scale
    // is part of what the column declared.
    digits.insert(digits.size() - scale, ".");
    return negative ? "-" + digits : digits;
}

std::string FormatDecimalWide(Int128 unscaled, std::uint8_t scale) {
    const bool negative = unscaled < 0;
    // Through unsigned, so the minimum value does not overflow its own
    // negation - the same trick the narrow formatter uses, one type wider.
    unsigned __int128 magnitude = negative
                                      ? (~static_cast<unsigned __int128>(unscaled) + 1)
                                      : static_cast<unsigned __int128>(unscaled);
    // std::to_string has no int128 overload, so the digits are peeled by
    // hand - at most 39 of them, and rendering runs once per emitted value
    // at the boundary, never per row scanned.
    std::string digits;
    do {
        digits.insert(digits.begin(), static_cast<char>('0' + static_cast<int>(magnitude % 10)));
        magnitude /= 10;
    } while (magnitude != 0);

    if (scale == 0) return negative ? "-" + digits : digits;
    if (digits.size() <= scale) {
        digits.insert(0, static_cast<std::size_t>(scale) + 1 - digits.size(), '0');
    }
    digits.insert(digits.size() - scale, ".");
    return negative ? "-" + digits : digits;
}


namespace {

// Where a uuid's text has its dashes.
constexpr bool IsUuidDash(std::size_t at) {
    return at == 8 || at == 13 || at == 18 || at == 23;
}

constexpr char kHexDigits[] = "0123456789abcdef";

int HexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

}  // namespace

Status ParseUuidLiteral(std::string_view text, std::int64_t& high, std::int64_t& low) {
    std::array<std::byte, kUuidBytes> bytes{};
    std::size_t digits = 0;
    bool valid = text.size() == kUuidTextSize;
    for (std::size_t at = 0; valid && at < text.size(); ++at) {
        if (IsUuidDash(at)) {
            valid = text[at] == '-';
            continue;
        }
        const int digit = HexDigit(text[at]);
        if (digit < 0) {
            valid = false;
            continue;
        }
        bytes[digits / 2] = static_cast<std::byte>((std::to_integer<int>(bytes[digits / 2]) << 4) |
                                                   digit);
        ++digits;
    }
    if (!valid) {
        return BadLiteral(text, "uuid (expected 36 characters, "
                                "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, in hexadecimal digits)");
    }
    LoadUuid(bytes, high, low);
    return Status::OK();
}

StatusOr<std::string> ParseBytesLiteral(std::string_view text) {
    if (text.size() % 2 != 0) {
        return Status::InvalidArgument(
            "a bytea is written in pairs of hexadecimal digits, and this one has " +
            std::to_string(text.size()) + " character(s)");
    }
    std::string out(text.size() / 2, '\0');
    for (std::size_t at = 0; at < text.size(); at += 2) {
        const int high = HexDigit(text[at]);
        const int low = HexDigit(text[at + 1]);
        if (high < 0 || low < 0) {
            return Status::InvalidArgument(
                "a bytea is written in pairs of hexadecimal digits, and character " +
                std::to_string(high < 0 ? at + 1 : at + 2) + " of this one is no digit");
        }
        out[at / 2] = static_cast<char>((high << 4) | low);
    }
    return out;
}

std::string FormatBytes(std::string_view bytes) {
    std::string out;
    out.reserve(2 * bytes.size());
    for (const char c : bytes) {
        out += kHexDigits[static_cast<unsigned char>(c) >> 4];
        out += kHexDigits[static_cast<unsigned char>(c) & 0xF];
    }
    return out;
}

std::string FormatUuid(std::int64_t high, std::int64_t low) {
    std::array<std::byte, kUuidBytes> bytes{};
    StoreUuid(bytes, high, low);
    std::string out;
    out.reserve(kUuidTextSize);
    for (const std::byte b : bytes) {
        if (IsUuidDash(out.size())) out += '-';
        out += kHexDigits[std::to_integer<unsigned>(b) >> 4];
        out += kHexDigits[std::to_integer<unsigned>(b) & 0xF];
    }
    return out;
}

namespace {

// The units, largest first: what one of each adds to a field.
struct IntervalUnit {
    std::string_view name;
    bool months;
    std::int64_t size;
};
constexpr std::int64_t kMicrosASecond = 1'000'000;
constexpr IntervalUnit kIntervalUnits[] = {
    {"year", true, 12},
    {"month", true, 1},
    {"day", false, 86'400 * kMicrosASecond},
    {"hour", false, 3'600 * kMicrosASecond},
    {"minute", false, 60 * kMicrosASecond},
    {"second", false, kMicrosASecond},
};
constexpr std::size_t kSecondUnit = std::size(kIntervalUnits) - 1;

// The unit `word` names, singular or plural, or the table's size for none.
std::size_t IntervalUnitOf(std::string_view word) {
    std::string lower(word);
    for (char& c : lower) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    std::string_view name = lower;
    if (!name.empty() && name.back() == 's') name.remove_suffix(1);
    std::size_t at = 0;
    while (at < std::size(kIntervalUnits) && kIntervalUnits[at].name != name) ++at;
    return at;
}

}  // namespace

Status ParseIntervalLiteral(std::string_view text, std::int64_t& months, std::int64_t& micros) {
    const auto bad = [&] {
        return BadLiteral(text,
                          "interval (expected '<number> <unit>' items, each unit once: years, "
                          "months, days, hours, minutes, seconds; e.g. '1 day 2.5 seconds')");
    };
    const auto too_wide = [&] {
        return Status::OutOfRange("interval '" + std::string(text) +
                                  "' is outside the supported range (months in an int32, "
                                  "microseconds in an int64)");
    };
    Int128 total_months = 0;
    Int128 total_micros = 0;
    std::array<bool, std::size(kIntervalUnits)> seen{};
    std::size_t at = 0;
    const auto blanks = [&] {
        const std::size_t first = at;
        while (at < text.size() && text[at] == ' ') ++at;
        return at > first;
    };
    do {
        const bool negative = at < text.size() && text[at] == '-';
        if (at < text.size() && (text[at] == '-' || text[at] == '+')) ++at;
        // With a fraction, in millionths, so a second's places are whole.
        Int128 value = 0;
        std::size_t digits = 0;
        bool fraction = false;
        for (; at < text.size() && IsDigit(text[at]); ++at, ++digits) {
            value = value * 10 + (text[at] - '0');
            if (value > INT64_MAX) return too_wide();
        }
        if (digits == 0) return bad();
        if (at < text.size() && text[at] == '.') {
            ++at;
            fraction = true;
            std::size_t places = 0;
            for (; at < text.size() && IsDigit(text[at]); ++at, ++places) {
                if (places == 6) {
                    return Status::InvalidArgument(
                        "'" + std::string(text) +
                        "' has more than 6 fractional digits; an interval carries one to six "
                        "(microseconds)");
                }
                value = value * 10 + (text[at] - '0');
            }
            if (places == 0) return bad();
            for (; places < 6; ++places) value *= 10;
        }
        if (!blanks()) return bad();
        const std::size_t word = at;
        while (at < text.size() && text[at] != ' ') ++at;
        const std::size_t unit = IntervalUnitOf(text.substr(word, at - word));
        if (unit == std::size(kIntervalUnits) || seen[unit]) return bad();
        if (fraction && unit != kSecondUnit) {
            return Status::InvalidArgument("'" + std::string(text) +
                                           "' has a fraction on a unit other than seconds");
        }
        seen[unit] = true;
        if (negative) value = -value;
        const IntervalUnit& u = kIntervalUnits[unit];
        // An int64 by at most a day's microseconds, six times over: inside Int128.
        if (u.months) {
            total_months += value * u.size;
        } else {
            total_micros += fraction ? value : value * u.size;
        }
    } while (blanks());
    if (at != text.size()) return bad();
    if (total_months < INT32_MIN || total_months > INT32_MAX || total_micros < INT64_MIN ||
        total_micros > INT64_MAX) {
        return too_wide();
    }
    months = static_cast<std::int64_t>(total_months);
    micros = static_cast<std::int64_t>(total_micros);
    return Status::OK();
}

std::string FormatInterval(std::int64_t months, std::int64_t micros) {
    // Magnitudes through unsigned, so INT64_MIN does not overflow its negation.
    const auto magnitude = [](std::int64_t v) {
        return v < 0 ? ~static_cast<std::uint64_t>(v) + 1 : static_cast<std::uint64_t>(v);
    };
    std::uint64_t rest_months = magnitude(months);
    std::uint64_t rest_micros = magnitude(micros);
    std::string out;
    for (std::size_t i = 0; i < std::size(kIntervalUnits); ++i) {
        const IntervalUnit& u = kIntervalUnits[i];
        std::uint64_t& rest = u.months ? rest_months : rest_micros;
        const std::uint64_t count = rest / static_cast<std::uint64_t>(u.size);
        rest %= static_cast<std::uint64_t>(u.size);
        const bool fraction = i == kSecondUnit && rest != 0;
        if (count == 0 && !fraction) continue;
        if (!out.empty()) out += ' ';
        if ((u.months ? months : micros) < 0) out += '-';
        out += std::to_string(count);
        if (fraction) {
            std::string places = Pad(static_cast<int>(rest), 6);
            while (places.back() == '0') places.pop_back();
            out += '.' + places;
        }
        out += ' ';
        out += u.name;
        if (count != 1 || fraction) out += 's';
    }
    return out.empty() ? "0 seconds" : out;
}

std::optional<std::int64_t> MoveTimestamp(std::int64_t epoch_micros, Int128 months,
                                          Int128 micros) {
    constexpr std::int64_t kMicrosADay = 86'400 * kMicrosASecond;
    const std::int64_t day = FloorEpochDay(epoch_micros);
    Int128 moved = epoch_micros;
    if (months != 0) {
        int y = 0;
        unsigned m = 0, d = 0;
        CivilFromDays(static_cast<std::int32_t>(day), y, m, d);
        const Int128 month_no = static_cast<Int128>(y) * 12 + (m - 1) + months;
        // A year no calendar arithmetic below can hold. The microseconds could
        // bring it back only from within an int64 of them, 292,471 years.
        constexpr int kYears = 400'000;
        if (month_no < -static_cast<Int128>(kYears) * 12 ||
            month_no > static_cast<Int128>(kYears) * 12) {
            return std::nullopt;
        }
        const int no = static_cast<int>(month_no);
        const int year = no >= 0 ? no / 12 : (no - 11) / 12;
        const int month = no - year * 12 + 1;
        const int last = DaysInMonth(year, month);
        const unsigned held = d < static_cast<unsigned>(last) ? d : static_cast<unsigned>(last);
        moved = static_cast<Int128>(DaysFromCivil(year, static_cast<unsigned>(month), held)) *
                    kMicrosADay +
                (epoch_micros - day * kMicrosADay);
    }
    moved += micros;
    if (moved < kMinEpochMicros || moved > kMaxEpochMicros) return std::nullopt;
    return static_cast<std::int64_t>(moved);
}

StatusOr<std::int64_t> AdmitFloat64(double v) {
    if (!std::isfinite(v)) {
        return Status::OutOfRange("a float64 is a finite number: no infinity and no NaN");
    }
    return Float64Bits(v == 0 ? 0.0 : v);  // -0 is 0
}

namespace {

// The decimal number that starts at `at`, which moves past it: digits with an
// optional sign, point and exponent - the shape alone, whose value is
// `from_chars`'s, which rounds once and reads no locale but also takes `inf`
// and `nan`, and no '+', which is left out of what is answered. `nonzero` is
// whether its digits name a number that is not zero.
std::optional<std::string_view> TakeNumber(std::string_view text, std::size_t& at,
                                           bool& nonzero) {
    nonzero = false;
    std::size_t begin = at;
    if (at < text.size() && (text[at] == '+' || text[at] == '-')) {
        begin += text[at] == '+' ? 1 : 0;
        ++at;
    }
    std::size_t digits = 0;
    const auto run = [&] {
        for (; at < text.size() && IsDigit(text[at]); ++at, ++digits) nonzero |= text[at] != '0';
    };
    run();
    if (at < text.size() && text[at] == '.') {
        ++at;
        run();
    }
    if (digits == 0) return std::nullopt;
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        ++at;
        if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
        const std::size_t first = at;
        while (at < text.size() && IsDigit(text[at])) ++at;
        if (at == first) return std::nullopt;
    }
    return text.substr(begin, at - begin);
}

}  // namespace

StatusOr<std::int64_t> ParseFloat64Literal(std::string_view text) {
    std::size_t at = 0;
    bool nonzero = false;
    const std::optional<std::string_view> number = TakeNumber(text, at, nonzero);
    if (!number.has_value() || at != text.size()) {
        return BadLiteral(text, "float64 (expected a finite decimal number, e.g. '-12.5' or '1e-3')");
    }
    double v = 0;
    const auto read = std::from_chars(number->data(), number->data() + number->size(), v);
    if (read.ec != std::errc() || (v == 0 && nonzero)) {
        return Status::OutOfRange("'" + std::string(text) +
                                  "' is outside the range of a float64 (magnitudes from 5e-324 to "
                                  "1.7976931348623157e+308, and zero)");
    }
    return AdmitFloat64(v);
}

namespace {

std::string Float64Text(double v, std::chars_format format) {
    // 344 is the longest: a sign, `0.`, 323 zeros and 17 digits.
    std::array<char, 400> buffer;
    const auto end = std::to_chars(buffer.data(), buffer.data() + buffer.size(), v, format).ptr;
    return std::string(buffer.data(), end);
}

}  // namespace

std::string FormatFloat64(std::int64_t bits) {
    const double v = Float64Of(bits);
    const double magnitude = std::fabs(v);
    const bool plain = v == 0 || (magnitude >= 1e-4 && magnitude < 1e16);
    return Float64Text(v, plain ? std::chars_format::fixed : std::chars_format::scientific);
}

std::string FormatFloat64Bare(std::int64_t bits) {
    std::string text = Float64Text(Float64Of(bits), std::chars_format::fixed);
    if (text.find('.') == std::string::npos) text += ".0";
    return text;
}

namespace {

// One element of a vector, little-endian whatever the host is.
std::uint32_t LoadLe32(const std::byte* at) {
    std::uint32_t v = 0;
    for (int i = 3; i >= 0; --i) v = (v << 8) | std::to_integer<std::uint32_t>(at[i]);
    return v;
}
void StoreLe32(std::byte* at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) at[i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
}

Status NoFiniteElement(std::size_t element) {
    return Status::OutOfRange("element " + std::to_string(element) +
                              " of the vector is outside the range of a float32 (magnitudes from "
                              "1e-45 to 3.4028235e+38, and zero)");
}

}  // namespace

StatusOr<std::string> AdmitVector(std::string bytes, std::uint32_t dimensions) {
    if (bytes.size() != std::size_t{dimensions} * catalog::kVectorElementBytes) {
        return Status::InvalidArgument(
            "a vector(" + std::to_string(dimensions) + ") is " +
            std::to_string(std::size_t{dimensions} * catalog::kVectorElementBytes) +
            " bytes, not " + std::to_string(bytes.size()));
    }
    for (std::size_t i = 0; i < dimensions; ++i) {
        std::byte* at = reinterpret_cast<std::byte*>(bytes.data()) + i * catalog::kVectorElementBytes;
        const std::uint32_t bits = LoadLe32(at);
        // An exponent of all ones is an infinity or a NaN; a sign alone is -0.
        if ((bits & 0x7F800000u) == 0x7F800000u) return NoFiniteElement(i + 1);
        if (bits == 0x80000000u) StoreLe32(at, 0);
    }
    return bytes;
}

StatusOr<std::string> ParseVectorLiteral(std::string_view text, std::uint32_t dimensions) {
    static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float) == 4);
    std::size_t at = 0;
    const auto blanks = [&] {
        while (at < text.size() && text[at] == ' ') ++at;
    };
    const auto expected = [&](const char* what) {
        return Status::InvalidArgument(
            "a vector is written '[0.1, -2, 3e-4]': expected " + std::string(what) +
            " at character " + std::to_string(at + 1) + " of " + std::to_string(text.size()));
    };
    if (text.empty() || text[at] != '[') return expected("'['");
    ++at;
    std::string bytes;
    bytes.reserve(std::size_t{dimensions} * catalog::kVectorElementBytes);
    std::size_t count = 0;
    for (;;) {
        blanks();
        const std::size_t first = at;
        bool nonzero = false;
        const std::optional<std::string_view> number = TakeNumber(text, at, nonzero);
        if (!number.has_value()) {
            at = first;
            return expected("a number");
        }
        // Past the last dimension the numbers are counted and not kept.
        if (++count <= dimensions) {
            float v = 0;
            const auto read = std::from_chars(number->data(), number->data() + number->size(), v);
            if (read.ec != std::errc() || (v == 0 && nonzero)) return NoFiniteElement(count);
            std::byte element[catalog::kVectorElementBytes];
            StoreLe32(element, std::bit_cast<std::uint32_t>(v));
            bytes.append(reinterpret_cast<const char*>(element), sizeof element);
        }
        blanks();
        if (at < text.size() && text[at] == ',') {
            ++at;
            continue;
        }
        if (at >= text.size() || text[at] != ']') return expected("',' or ']'");
        ++at;
        break;
    }
    if (at != text.size()) return expected("nothing after ']'");
    if (count != dimensions) {
        return Status::InvalidArgument("a vector(" + std::to_string(dimensions) + ") takes " +
                                       std::to_string(dimensions) + " number(s), not " +
                                       std::to_string(count));
    }
    return AdmitVector(std::move(bytes), dimensions);
}

std::string FormatVector(std::string_view bytes) {
    std::string out = "[";
    out.reserve(bytes.size() * 3);
    for (std::size_t at = 0; at + catalog::kVectorElementBytes <= bytes.size();
         at += catalog::kVectorElementBytes) {
        if (at > 0) out += ',';
        const float v = std::bit_cast<float>(
            LoadLe32(reinterpret_cast<const std::byte*>(bytes.data()) + at));
        std::array<char, 32> buffer;  // the longest is 15: `-1.17549435e-38`
        const auto end = std::to_chars(buffer.data(), buffer.data() + buffer.size(), v).ptr;
        out.append(buffer.data(), end);
    }
    return out += ']';
}

}  // namespace kds::exec
