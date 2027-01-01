#include "kds/exec/statistics_document.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>
#include <vector>

#include "kds/catalog/well_known.hpp"
#include "kds/exec/column_gather.hpp"
#include "kds/exec/row_codec.hpp"

namespace kds::exec {
namespace {

constexpr std::string_view kMagic = "KDS-STATISTICS";
constexpr std::string_view kVersion = "1";

std::string Head(std::string_view kind) {
    return std::string(kMagic) + " " + std::string(kVersion) + " " + std::string(kind);
}

template <typename T>
void Field(std::string& doc, std::string_view key, T value) {
    char buffer[32];
    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), value).ptr;
    doc.append(" ").append(key).append("=").append(buffer, end);
}
void Text(std::string& doc, std::string_view key, std::string_view value) {
    doc.append(" ").append(key).append("=").append(value);
}

// A column's type as the one word it is in a document: a vector's place has
// blanks in it, written as a value's are (`Escape`).
std::string TypeWord(std::string_view type) {
    std::string out;
    for (const char c : type) {
        if (c == ' ') {
            out += "%20";
        } else {
            out += c;
        }
    }
    return out;
}

// The document's words apart by spaces, `at` the byte the last one begins at.
struct Words {
    std::string_view doc;
    std::size_t& at;
    std::size_t next = 0;

    std::string_view Next() {
        while (next < doc.size() && doc[next] == ' ') ++next;
        at = next;
        while (next < doc.size() && doc[next] != ' ') ++next;
        return doc.substr(at, next - at);
    }
};

Status ReadHead(Words& words, std::string_view kind) {
    if (words.Next() != kMagic) {
        return Status::InvalidArgument("a statistics document starts with KDS-STATISTICS");
    }
    if (const std::string_view v = words.Next(); v != kVersion) {
        return Status::NotImplemented("statistics document version '" + std::string(v) +
                                      "' is not one this build reads (it reads 1)");
    }
    std::string got(words.Next());
    for (char& c : got) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (got == kind) return Status::OK();
    if (got == "RELATION" || got == "COLUMN") {
        return Status::InvalidArgument(
            "the document is of a " + std::string(got == "COLUMN" ? "column" : "relation") +
            ", and the statement names a " + (got == "COLUMN" ? "relation" : "column"));
    }
    return Status::NotImplemented("a statistics document of kind '" + got +
                                  "' is not implemented; RELATION and COLUMN are");
}

// Each `key=value` word handed to `take`, which answers false for a key it does
// not know; a key at most once.
template <typename Take>
Status ReadFields(Words& words, Take&& take) {
    std::vector<std::string_view> seen;
    for (std::string_view word = words.Next(); !word.empty(); word = words.Next()) {
        const std::size_t eq = word.find('=');
        const std::string_view key = word.substr(0, eq);
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            return Status::InvalidArgument("a statistics document names '" + std::string(key) +
                                           "' twice");
        }
        seen.push_back(key);
        // Without an `=` the empty end of the word, and no literal: a list's
        // refusal takes its byte from where this points.
        const std::string_view value =
            word.substr(eq == std::string_view::npos ? word.size() : eq + 1);
        StatusOr<bool> known = take(key, value);
        if (!known.ok()) return known.status();
        if (!known.value()) {
            return Status::InvalidArgument("a statistics document has no field '" +
                                           std::string(key) + "'");
        }
    }
    return Status::OK();
}

bool IsProvenance(std::string_view key) {
    return key == "origin" || key == "version" || key == "made_at" || key == "relation" ||
           key == "column";
}

StatusOr<bool> ReadCount(std::string_view key, std::string_view value, std::uint64_t& into) {
    const char* end = value.data() + value.size();
    const auto [ptr, ec] = std::from_chars(value.data(), end, into);
    if (value.empty() || ec != std::errc() || ptr != end) {
        return Status::InvalidArgument("'" + std::string(key) + "' takes an unsigned integer");
    }
    return true;
}

StatusOr<bool> ReadEstimate(std::string_view key, std::string_view value, double& into) {
    const char* end = value.data() + value.size();
    const auto [ptr, ec] = std::from_chars(value.data(), end, into);
    if (value.empty() || ec != std::errc() || ptr != end || !std::isfinite(into) || into < 0 ||
        into >= 0x1p63) {  // read back as an integer (`sys.column_statistics`)
        return Status::InvalidArgument("'" + std::string(key) +
                                       "' takes a number from 0 to below 2^63");
    }
    return true;
}

constexpr std::string_view kHex = "0123456789abcdef";

void Escape(std::string& doc, std::string_view text) {
    for (const char c : text) {
        const auto b = static_cast<unsigned char>(c);
        if (b <= 0x20 || b >= 0x7f || c == '%' || c == ',' || c == '=') {
            doc.push_back('%');
            doc.push_back(kHex[b >> 4]);
            doc.push_back(kHex[b & 15]);
        } else {
            doc.push_back(c);
        }
    }
}

std::optional<std::string> Unescape(std::string_view text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '%') {
            out.push_back(text[i]);
            continue;
        }
        if (i + 2 >= text.size()) return std::nullopt;
        const std::size_t high = kHex.find(text[i + 1]);
        const std::size_t low = kHex.find(text[i + 2]);
        if (high == std::string_view::npos || low == std::string_view::npos) return std::nullopt;
        out.push_back(static_cast<char>(high << 4 | low));
        i += 2;
    }
    return out;
}

// Whether the type's literal is written as a number and not in quotes, which
// is the kind `CoerceLiteralToColumn` asks for.
bool TakesNumber(std::uint32_t type_val) {
    switch (type_val) {
        case catalog::kTypeValInt8:
        case catalog::kTypeValInt16:
        case catalog::kTypeValInt32:
        case catalog::kTypeValInt64:
        case catalog::kTypeValUint64:
        case catalog::kTypeValBool:
            return true;
        default:
            return false;
    }
}

StatusOr<parser::AstValue> ReadValue(std::string_view written, const catalog::SysColumnRow& row) {
    std::optional<std::string> text = Unescape(written);
    if (!text.has_value()) {
        return Status::InvalidArgument("'%' is followed by two hexadecimal digits, lower case");
    }
    parser::AstValue value;
    if (TakesNumber(row.type_val)) {
        value.type = parser::ValueType::kInt;
        const char* end = text->data() + text->size();
        const auto [ptr, ec] = std::from_chars(text->data(), end, value.int_val);
        const bool big = ec == std::errc::result_out_of_range &&
                         row.type_val == catalog::kTypeValUint64 && text->front() != '-';
        if (text->empty() || ptr != end || (ec != std::errc() && !big)) {
            return Status::InvalidArgument("'" + *text + "' is not an integer of the column's");
        }
        if (row.type_val == catalog::kTypeValUint64) value.raw_int_text = *text;
        if (row.type_val != catalog::kTypeValBool) {
            if (Status s = CheckIntegerLiteralFits(row, value); !s.ok()) return s;
        }
    } else {
        if (row.type_val == catalog::kTypeValChar && text->size() > row.len) {
            return Status::OutOfRange("a value of " + std::to_string(text->size()) +
                                      " bytes is longer than the column's " +
                                      std::to_string(row.len));
        }
        value.type = parser::ValueType::kStr;
        value.str_val = std::move(*text);
    }
    if (Status s = CoerceLiteralToColumn(row, value); !s.ok()) return s;
    return value;
}

}  // namespace

std::string RelationStatisticsDocument(std::string_view label,
                                       const stats::RelationStatistic* stat,
                                       std::uint64_t observed_rows) {
    std::string doc = Head("RELATION");
    if (stat != nullptr) {
        Field(doc, "rows", stat->rows);
        Field(doc, "leaves", stat->leaves);
        Text(doc, "origin", stats::StatisticsOriginName(stat->origin));
        Field(doc, "version", stat->version);
        Field(doc, "made_at", stat->made_us);
    } else {
        Field(doc, "rows", observed_rows);
        Text(doc, "origin", "observed");
    }
    Text(doc, "relation", label);
    return doc;
}

StatusOr<stats::RelationStatistic> ParseRelationStatistics(std::string_view document,
                                                           std::size_t& bad_at) {
    Words words{document, bad_at};
    if (Status s = ReadHead(words, "RELATION"); !s.ok()) return s;
    stats::RelationStatistic out;
    bool rows_seen = false;
    Status read = ReadFields(words, [&](std::string_view key, std::string_view value)
                                        -> StatusOr<bool> {
        if (key == "rows") {
            rows_seen = true;
            return ReadCount(key, value, out.rows);
        }
        if (key == "leaves") return ReadCount(key, value, out.leaves);
        return IsProvenance(key) && key != "column";
    });
    if (!read.ok()) return read;
    if (!rows_seen) {
        bad_at = document.size();
        return Status::InvalidArgument("a relation's statistics document needs rows=");
    }
    return out;
}

std::string ColumnStatisticsDocument(std::string_view label, std::string_view column,
                                     std::string_view type, const stats::ColumnStatistic& stat) {
    std::string doc = Head("COLUMN");
    Text(doc, "type", TypeWord(type));
    Field(doc, "rows", stat.rows);
    Field(doc, "distinct", stat.distinct);
    Field(doc, "leaves", stat.leaves);
    Field(doc, "leaves_read", stat.leaves_read);
    Field(doc, "rows_read", stat.rows_read);
    Field(doc, "nulls", stat.nulls);
    Field(doc, "spilled", stat.spilled);
    if (!stat.common.empty()) {
        doc.append(" common=");
        for (std::size_t i = 0; i < stat.common.size(); ++i) {
            if (i != 0) doc.push_back(',');
            Escape(doc, FormatValue(stat.type_val, stat.common[i].value));
            doc.append("=").append(std::to_string(stat.common[i].rows));
        }
    }
    if (!stat.bounds.empty()) {
        doc.append(" bounds=");
        for (std::size_t i = 0; i < stat.bounds.size(); ++i) {
            if (i != 0) doc.push_back(',');
            Escape(doc, FormatValue(stat.type_val, stat.bounds[i]));
        }
    }
    Text(doc, "origin", stats::StatisticsOriginName(stat.origin));
    Field(doc, "version", stat.version);
    Field(doc, "made_at", stat.made_us);
    Text(doc, "relation", label);
    Text(doc, "column", column);
    return doc;
}

StatusOr<stats::ColumnStatistic> ParseColumnStatistics(std::string_view document,
                                                       const catalog::SysColumnRow& row,
                                                       std::string_view type,
                                                       std::size_t& bad_at) {
    Words words{document, bad_at};
    if (Status s = ReadHead(words, "COLUMN"); !s.ok()) return s;
    stats::ColumnStatistic out;
    out.column = {row.oid, row.generation};
    out.type_val = row.type_val;
    out.type_len = row.len;
    out.origin = stats::StatisticsOrigin::kImported;
    std::vector<std::string_view> needed{"type", "rows", "distinct", "rows_read"};
    // Each item of a list, the refusal at its own byte.
    const auto each = [&](std::string_view list, std::size_t most, auto&& take) -> Status {
        for (std::size_t n = 0;; ++n) {
            const std::size_t comma = list.find(',');
            const std::string_view item = list.substr(0, comma);
            bad_at = static_cast<std::size_t>(item.data() - document.data());
            if (n == most) {
                return Status::InvalidArgument("a list of more than " + std::to_string(most) +
                                               " values");
            }
            if (Status s = take(item); !s.ok()) return s;
            if (comma == std::string_view::npos) return Status::OK();
            list = list.substr(comma + 1);
        }
    };
    const auto read_common = [&](std::string_view item) -> Status {
        const std::size_t eq = item.rfind('=');
        if (eq == std::string_view::npos) {
            return Status::InvalidArgument("a common value is written <value>=<rows>");
        }
        stats::ColumnStatistic::Common& c = out.common.emplace_back();
        auto value = ReadValue(item.substr(0, eq), row);
        if (!value.ok()) return value.status();
        c.value = std::move(value.value());
        if (auto n = ReadCount("common", item.substr(eq + 1), c.rows); !n.ok()) return n.status();
        if (c.rows == 0 || (out.common.size() > 1 && out.common.end()[-2].rows < c.rows)) {
            return Status::InvalidArgument("common values are of 1 row or more, the most first");
        }
        for (std::size_t i = 0; i + 1 < out.common.size(); ++i) {
            if (FormatValue(row.type_val, out.common[i].value) ==
                FormatValue(row.type_val, c.value)) {
                return Status::InvalidArgument("a common value is written twice");
            }
        }
        return Status::OK();
    };
    std::optional<OrderKey> before;
    const auto read_bound = [&](std::string_view item) -> Status {
        auto value = ReadValue(item, row);
        if (!value.ok()) return value.status();
        auto key = OrderKeyOf(row.type_val, value.value());
        if (!key.ok()) return key.status();
        if (before.has_value() && before->Compare(key.value()) > 0) {
            return Status::InvalidArgument("a histogram's bounds ascend");
        }
        before = key.value();
        out.bounds.push_back(std::move(value.value()));
        return Status::OK();
    };
    Status read = ReadFields(words, [&](std::string_view key, std::string_view value)
                                        -> StatusOr<bool> {
        std::erase(needed, key);
        if (key == "type") {
            if (value == TypeWord(type)) return true;
            return Status::InvalidArgument("the document is of a column of type " +
                                           std::string(value) + ", and this one is " +
                                           std::string(type));
        }
        if (key == "rows") return ReadEstimate(key, value, out.rows);
        if (key == "distinct") return ReadEstimate(key, value, out.distinct);
        if (key == "leaves") return ReadEstimate(key, value, out.leaves);
        if (key == "leaves_read") return ReadCount(key, value, out.leaves_read);
        if (key == "rows_read") return ReadCount(key, value, out.rows_read);
        if (key == "nulls") return ReadCount(key, value, out.nulls);
        if (key == "spilled") return ReadCount(key, value, out.spilled);
        if (key == "common") {
            const std::size_t at = bad_at;
            if (Status s = each(value, ColumnGather::kCommonValues, read_common); !s.ok()) return s;
            bad_at = at;
            return true;
        }
        if (key == "bounds") {
            if (!HasHistogram(row.type_val)) {
                return Status::InvalidArgument("a column of type " + std::string(type) +
                                               " has no histogram");
            }
            const std::size_t at = bad_at;
            if (Status s = each(value, ColumnGather::kHistogramBuckets + 1, read_bound); !s.ok()) {
                return s;
            }
            bad_at = at;
            if (out.bounds.size() < 2) {
                return Status::InvalidArgument("a histogram has two bounds or more");
            }
            return true;
        }
        return IsProvenance(key);
    });
    if (!read.ok()) return read;
    bad_at = document.size();
    if (!needed.empty()) {
        return Status::InvalidArgument("a column's statistics document needs " +
                                       std::string(needed.front()) + "=");
    }
    // The parts are of the rows read, each subtracted so that no sum wraps.
    std::uint64_t left = out.rows_read;
    const auto part = [&left](std::uint64_t rows) {
        if (rows > left) return false;
        left -= rows;
        return true;
    };
    bool fits = part(out.nulls) && part(out.spilled);
    for (const stats::ColumnStatistic::Common& c : out.common) fits = fits && part(c.rows);
    if (!fits) {
        return Status::InvalidArgument(
            "the NULLs, the spilled values and the common values are more than rows_read");
    }
    return out;
}

}  // namespace kds::exec
