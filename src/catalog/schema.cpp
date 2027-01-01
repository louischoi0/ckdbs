#include "kds/catalog/schema.hpp"

#include <algorithm>
#include <string>

#include "kds/catalog/well_known.hpp"
#include "kds/storage/tagged_cell.hpp"  // varchar(N)'s bounds are the cell width's

namespace kds::catalog {

namespace {

// The refusal of a written name that resolves to more than one live column
// (`matches`: positions, two or more), naming each match with its position.
Status AmbiguousColumnName(const Schema& schema, std::string_view written,
                           const std::vector<std::uint16_t>& matches, std::uint32_t byte_offset) {
    std::string listed;
    for (std::size_t i = 0; i < matches.size(); ++i) {
        if (i > 0) listed += i + 1 == matches.size() ? " and " : ", ";
        listed += "'" + std::string(NameView(schema.columns[matches[i]].name)) + "' (position " +
                  std::to_string(matches[i]) + ")";
    }
    return Status::InvalidArgument("column name '" + std::string(written) +
                                   "' is ambiguous: it matches " + listed +
                                   " ignoring case (byte " + std::to_string(byte_offset) + ")");
}

// Every visible column of `schema` whose name equals `name` ignoring case,
// in `pos` order.
std::vector<std::uint16_t> MatchColumns(const Schema& schema, std::string_view name) {
    std::vector<std::uint16_t> out;
    for (std::size_t i = 0; i < schema.columns.size(); ++i) {
        if (schema.columns[i].visible() &&
            ColumnNamesCollide(NameView(schema.columns[i].name), name)) {
            out.push_back(static_cast<std::uint16_t>(i));
        }
    }
    return out;
}

}  // namespace

bool IsKeyIdentity(std::string_view name) noexcept {
    return ColumnNamesCollide(name, kKeyIdentityName);
}

StatusOr<const SysColumnRow*> Schema::FindColumn(std::string_view name,
                                                std::uint32_t byte_offset) const {
    // No declared column carries the word (it is refused at declaration),
    // so it names the Keystone and nothing else.
    if (IsKeyIdentity(name) && !columns.empty()) return &columns.front();
    const SysColumnRow* match = nullptr;
    for (const SysColumnRow& column : columns) {
        // A stored name longer than `name` cannot be it, told by one byte.
        if (name.size() < column.name.size() && column.name[name.size()] != '\0') continue;
        if (!column.visible() || !ColumnNamesCollide(NameView(column.name), name)) continue;
        if (match != nullptr) {
            return AmbiguousColumnName(*this, name, MatchColumns(*this, name), byte_offset);
        }
        match = &column;
    }
    return match;
}

std::optional<std::uint32_t> MaxKeyBoundBits(std::uint32_t type_val) {
    switch (type_val) {
        case kTypeValInt8:
            return 7;
        case kTypeValInt16:
            return 15;
        case kTypeValInt32:
            return 31;
        case kTypeValInt64:
        case kTypeValUint64:
            return kEmbeddedKeyMaxBits;
        default:
            return std::nullopt;
    }
}

std::optional<std::uint32_t> EmbeddedKeyColumnBits(const SysColumnRow& col) {
    if (col.key_bits != 0) {
        const std::optional<std::uint32_t> most = MaxKeyBoundBits(col.type_val);
        if (!most.has_value() || col.key_bits > *most) return std::nullopt;
        return col.key_bits;
    }
    switch (col.type_val) {
        case kTypeValInt8:
        case kTypeValBool:
            return 8;
        case kTypeValInt16:
            return 16;
        case kTypeValInt32:
        case kTypeValDate:
            return 32;
        default:
            return std::nullopt;
    }
}

bool KeyEmbeds(std::span<const SysColumnRow> key_cols) {
    if (key_cols.empty() || key_cols.size() > kMaxEmbeddedKeyColumns) return false;
    std::uint32_t total = 0;
    for (const SysColumnRow& col : key_cols) {
        // A position the catalog row's one byte cannot name does not embed.
        if (col.pos == 0 || col.pos > 0xFF) return false;
        const std::optional<std::uint32_t> bits = EmbeddedKeyColumnBits(col);
        if (!bits.has_value()) return false;
        total += *bits;
    }
    return total <= kEmbeddedKeyMaxBits;
}

std::string PrimaryKeyIndexName(Oid table_oid) { return "$pkey_" + std::to_string(table_oid); }

std::vector<std::uint16_t> TableAccess::PrimaryKeyColumns() const {
    if (schema.columns.empty()) return {};
    if (!schema.hidden_keystone()) return {0};
    // An embedded key has no index: it is the Keystone id (DR-S3e).
    if (!schema.embedded_key.empty()) {
        return {schema.embedded_key.begin(), schema.embedded_key.end()};
    }
    const std::string name = PrimaryKeyIndexName(oid);
    for (const IndexRef& ix : indexes) {
        if (ix.name == name) return {ix.keys().begin(), ix.keys().end()};
    }
    return {};
}

SysColumnRow HiddenTupleKeyColumn() {
    SysColumnRow row{};
    row.pos = 0;
    SetName(row.name, kHiddenTupleKeyName);
    row.type_val = kTypeValInt64;
    row.len = 8;
    row.notnull = true;
    row.cabin_policy = kCabinPolicyUnset;
    row.flags = SysColumnRow::kColumnHidden;
    return row;
}

// ASCII only, and not `std::tolower`, whose answer is the locale's: whether
// two names are one must not move with the process's locale. No other
// identifier byte reaches a resolver only because the lexer's `std::isalpha`
// runs in the C locale - nothing calls `setlocale` - so a non-ASCII letter
// is never an identifier byte.
bool ColumnNamesCollide(std::string_view a, std::string_view b) noexcept {
    const auto fold = [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    };
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) {
               return fold(x) == fold(y);
           });
}

Status CheckColumnNamesUnique(const Schema& schema) {
    for (std::size_t i = 0; i < schema.columns.size(); ++i) {
        if (schema.columns[i].dropped()) continue;
        const std::string_view later = NameView(schema.columns[i].name);
        for (std::size_t j = 0; j < i; ++j) {
            if (schema.columns[j].dropped()) continue;
            const std::string_view earlier = NameView(schema.columns[j].name);
            if (ColumnNamesCollide(earlier, later)) {
                return Status::InvalidArgument("column '" + std::string(later) +
                                               "' repeats column '" + std::string(earlier) +
                                               "' (names are unique ignoring case)");
            }
        }
    }
    return Status::OK();
}

bool IsIntegerTypeVal(std::uint32_t type_val) noexcept {
    switch (type_val) {
        case kTypeValInt8:
        case kTypeValInt16:
        case kTypeValInt32:
        case kTypeValInt64:
        case kTypeValUint64: return true;
        default: return false;
    }
}

bool SchemaCanSpill(const Schema& schema) noexcept {
    for (const auto& col : schema.columns) {
        if (IsTaggedCellType(col.type_val)) return true;
    }
    return false;
}

Status CheckVectorLen(const SysColumnRow& col) {
    if (IsVectorLen(col.len)) return Status::OK();
    return Status::Unsupported("column '" + std::string(NameView(col.name)) +
                               "' is a vector whose description (" + std::to_string(col.len) +
                               ") this build does not read: it holds 1 to " +
                               std::to_string(kMaxVectorDimensions) + " float32 dimensions");
}

Status CheckDeclarableColumnTypes(const Schema& schema) {
    for (const auto& col : schema.columns) {
        // A declared varchar or bytea cell width, checked at the catalog's own door
        // for the reason the decimal check below is here: the dispatcher
        // bounds it and the parser does not, so a schema built by neither -
        // a tool, a test, a future caller - is exactly what this is for.
        // **And nothing else catches it**: `RowLayout::Build` accepts an
        // 8-byte varchar cell happily, and the relation then refuses every
        // INSERT with a message about a cell width nobody can trace to a
        // declaration.
        //
        // `char` needs no arm here, deliberately: `Build` runs on the same
        // schema seven lines after this function and already refuses a
        // zero-width column, so a second refusal would be a third wording
        // of one condition (the phase-A review's S-1).
        //
        // A varchar's `len` of 0 is not unset: it is "the instance's
        // width", which every pre-v2.5.0 column carries, so only a
        // *declared* width is checked.
        if (col.type_val == kTypeValVector) {
            if (Status s = CheckVectorLen(col); !s.ok()) return s;
        } else if (IsTaggedCellType(col.type_val) && col.len != 0) {
            if (Status s = storage::CheckInlineCellWidth(col.len); !s.ok()) {
                return s.WithContext("column '" + std::string(NameView(col.name)) + "'");
            }
        }
        // A decimal with no scale stored has values with no defined
        // meaning. The parser refuses a bare `decimal` and the dispatcher
        // packs the pair, so reaching here with an unset one means the
        // schema was built by neither - which is exactly the case a check
        // at the catalog's own door is for.
        if ((col.type_val == kTypeValDecimal || col.type_val == kTypeValDecimalWide) &&
            DecimalPrecisionOf(col.len) == 0) {
            return Status::InvalidArgument(
                "column '" + std::string(NameView(col.name)) +
                "' is decimal with no precision recorded (docs/spec/types.md TY2)");
        }
    }
    return Status::OK();
}

Status CheckKeystoneColumn(const Schema& schema) {
    if (schema.columns.empty()) {
        return Status::InvalidArgument(
            "relation has no columns; the first column is the mandatory Keystone tuple key");
    }
    if (!IsIntegerTypeVal(schema.columns.front().type_val)) {
        return Status::InvalidArgument("tuple key column '" +
                                        std::string(NameView(schema.columns.front().name)) +
                                        "' must be an integer type - it carries the Keystone id");
    }
    return Status::OK();
}

}  // namespace kds::catalog
