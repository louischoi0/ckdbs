#include "kds/exec/embedded_key.hpp"

#include <array>
#include <cstddef>

#include "kds/catalog/well_known.hpp"
#include "kds/exec/index_key.hpp"
#include "kds/storage/keystone.hpp"

namespace kds::exec {

namespace {

// One column's code and its width in bits: the index key encoding's payload
// read as a big-endian unsigned, or, for a bounded column, the value itself
// (KEY-AB-001-R2). The encoder is the one authority for what a value of the
// column's type orders as (IX5), and for refusing a value the column cannot
// hold.
struct ColumnCode {
    std::uint64_t code = 0;
    std::uint32_t bits = 0;
};

StatusOr<ColumnCode> CodeOf(const catalog::SysColumnRow& col, const parser::AstValue& value) {
    const std::optional<std::uint32_t> bits = EmbeddedKeyColumnBits(col);
    if (!bits.has_value()) {
        return Status::Corruption("embedded key column '" +
                                  std::string(catalog::NameView(col.name)) +
                                  "' is of a type that never embeds");
    }
    if (Status s = CheckKeyBound(col, value); !s.ok()) return s;
    if (col.key_bits != 0 && value.type == parser::ValueType::kInt) {
        return ColumnCode{static_cast<std::uint64_t>(value.int_val), *bits};
    }
    // The widest payload is a bounded `int64`'s 8 bytes, for a value the
    // encoder refuses.
    std::array<std::byte, kIndexKeyDiscriminatorSize + 8> buf{};
    auto width = IndexKeyColumnWidth(col);
    if (!width.ok()) return width.status();
    if (Status s = EncodeIndexKeyColumn(col, value, std::span<std::byte>(buf).first(width.value()));
        !s.ok()) {
        return s;
    }
    ColumnCode out;
    out.bits = *bits;
    for (std::size_t i = kIndexKeyDiscriminatorSize; i < width.value(); ++i) {
        out.code = (out.code << 8) | static_cast<std::uint64_t>(buf[i]);
    }
    return out;
}

// The range `[low, high]` cut to the values `col` holds; false where it lies
// outside them whole. An end that is no integer, and a column that is none, is
// left to the encoder. **Unbounded columns too** `[quiet-wrong]`: an end the
// encoder refused `OutOfRange` would read as "no key can match"
// (`EmbeddedKeyWindowOnStep`), and `BETWEEN 5 AND 300` on an `int8` has rows.
bool CutToColumn(const catalog::SysColumnRow& col, parser::AstValue& low,
                 parser::AstValue& high) {
    const std::optional<std::uint32_t> bits = EmbeddedKeyColumnBits(col);
    if (!bits.has_value() || !catalog::MaxKeyBoundBits(col.type_val).has_value() ||
        low.type != parser::ValueType::kInt || high.type != parser::ValueType::kInt) {
        return true;
    }
    // An unbounded one is `int8` to `int32`, signed over its whole width.
    const std::int64_t least = col.key_bits != 0 ? 0 : -(std::int64_t{1} << (*bits - 1));
    const std::int64_t most =
        col.key_bits != 0 ? MaxBoundedKeyValue(*bits) : (std::int64_t{1} << (*bits - 1)) - 1;
    if (KeyBoundValue(high) < least || KeyBoundValue(low) > most) return false;
    const auto set = [](parser::AstValue& end, std::int64_t value) {
        end.int_val = value;
        end.raw_int_text.clear();
    };
    if (KeyBoundValue(low) < least) set(low, least);
    if (KeyBoundValue(high) > most) set(high, most);
    return true;
}

}  // namespace

Status CheckKeyBound(const catalog::SysColumnRow& col, const parser::AstValue& value) {
    if (col.key_bits == 0 || value.type != parser::ValueType::kInt) return Status::OK();
    const std::int64_t most = MaxBoundedKeyValue(col.key_bits);
    const std::int64_t judged = KeyBoundValue(value);
    if (judged >= 0 && judged <= most) return Status::OK();
    return Status::OutOfRange(
        "primary key column '" + std::string(catalog::NameView(col.name)) + "' is BITS " +
        std::to_string(col.key_bits) + ", 0 to " + std::to_string(most) + ", and cannot hold " +
        (parser::IntLiteralWrapped(value) ? value.raw_int_text : std::to_string(value.int_val)));
}

StatusOr<std::uint64_t> EmbeddedKeyId(const catalog::Schema& schema,
                                      std::span<const parser::AstValue> key_values) {
    if (key_values.size() != schema.embedded_key.size() || key_values.empty()) {
        return Status::InvalidArgument("an embedded key takes one value per key column");
    }
    // The whole key's window is one id, so an insert is placed exactly
    // where a read by the key looks - by construction, not by two codes
    // kept alike. An empty window is the one key past the id space.
    std::array<const parser::AstValue*, catalog::kMaxEmbeddedKeyColumns> named{};
    for (std::size_t i = 0; i < key_values.size(); ++i) named[i] = &key_values[i];
    auto window = EmbeddedKeyWindowOf(schema, std::span(named).first(key_values.size()), nullptr,
                                      nullptr);
    if (!window.ok()) return window.status();
    if (!window.value().has_value()) {
        return Status::OutOfRange(
            "the largest value of every primary key column together is the one key this "
            "relation cannot hold: its key fills the Keystone id's " +
            std::to_string(kKeystoneIdBits) + " bits, and id 0 is no id");
    }
    return window.value()->lo;
}

StatusOr<std::optional<EmbeddedKeyWindow>> EmbeddedKeyWindowOf(
    const catalog::Schema& schema, std::span<const parser::AstValue* const> prefix,
    const parser::AstValue* low, const parser::AstValue* high) {
    const catalog::EmbeddedKeyColumns& key = schema.embedded_key;
    const bool ranged = low != nullptr && high != nullptr;
    if ((low == nullptr) != (high == nullptr) ||
        prefix.size() + (ranged ? 1 : 0) > key.size() || (prefix.empty() && !ranged)) {
        return Status::InvalidArgument(
            "an embedded key's window is its leading columns' values and an inclusive range "
            "on the next");
    }
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        auto column = CodeOf(schema.columns[key[i]], *prefix[i]);
        if (!column.ok()) return column.status();
        lo = (lo << column.value().bits) | column.value().code;
    }
    hi = lo;
    std::size_t bound = prefix.size();
    if (ranged) {
        const catalog::SysColumnRow& col = schema.columns[key[bound]];
        parser::AstValue least = *low;
        parser::AstValue most = *high;
        if (!CutToColumn(col, least, most)) return std::optional<EmbeddedKeyWindow>{};
        auto from = CodeOf(col, least);
        auto to = CodeOf(col, most);
        if (!from.ok()) return from.status();
        if (!to.ok()) return to.status();
        if (from.value().code > to.value().code) return std::optional<EmbeddedKeyWindow>{};
        lo = (lo << from.value().bits) | from.value().code;
        hi = (hi << to.value().bits) | to.value().code;
        ++bound;
    }
    // Every column after the bound: its least code below, its greatest above.
    for (; bound < key.size(); ++bound) {
        const std::uint32_t bits = *EmbeddedKeyColumnBits(schema.columns[key[bound]]);
        lo <<= bits;
        hi = (hi << bits) | ((std::uint64_t{1} << bits) - 1);
    }
    // id = code + 1; the one code past the id space names no row.
    EmbeddedKeyWindow window;
    window.lo = lo + 1;
    window.hi = hi >= kMaxKeystoneId ? kMaxKeystoneId : hi + 1;
    if (window.lo > window.hi) return std::optional<EmbeddedKeyWindow>{};
    return std::optional<EmbeddedKeyWindow>{window};
}

}  // namespace kds::exec
