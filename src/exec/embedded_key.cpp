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
    // The widest payload is a bounded `int64`'s 8 bytes.
    std::array<std::byte, kIndexKeyDiscriminatorSize + 8> buf{};
    auto width = IndexKeyColumnWidth(col);
    if (!width.ok()) return width.status();
    if (Status s = EncodeIndexKeyColumn(col, value, std::span<std::byte>(buf).first(width.value()));
        !s.ok()) {
        return s;
    }
    // A bounded column's code is its value. An integer whose digits passed
    // int64 is past every bound, whatever its `int_val` wrapped to.
    if (col.key_bits != 0) {
        if (parser::IntLiteralWrapped(value) || value.int_val < 0 ||
            (static_cast<std::uint64_t>(value.int_val) >> *bits) != 0) {
            return Status::OutOfRange("primary key column '" +
                                      std::string(catalog::NameView(col.name)) + "' is " +
                                      std::to_string(*bits) + " bits, 0 to " +
                                      std::to_string((std::uint64_t{1} << *bits) - 1));
        }
        return ColumnCode{static_cast<std::uint64_t>(value.int_val), *bits};
    }
    ColumnCode out;
    out.bits = *bits;
    for (std::size_t i = kIndexKeyDiscriminatorSize; i < width.value(); ++i) {
        out.code = (out.code << 8) | static_cast<std::uint64_t>(buf[i]);
    }
    return out;
}

}  // namespace

StatusOr<std::uint64_t> EmbeddedKeyId(const catalog::Schema& schema,
                                      std::span<const parser::AstValue> key_values) {
    if (key_values.size() != schema.embedded_key.size() || key_values.empty()) {
        return Status::InvalidArgument("an embedded key takes one value per key column");
    }
    // The whole key's window is one id, so an insert is placed exactly
    // where a read by the key looks - by construction, not by two codes
    // kept alike. An empty window is the one key past the id space.
    auto window = EmbeddedKeyWindowOf(schema, key_values, nullptr, nullptr);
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
    const catalog::Schema& schema, std::span<const parser::AstValue> prefix,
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
        auto column = CodeOf(schema.columns[key[i]], prefix[i]);
        if (!column.ok()) return column.status();
        lo = (lo << column.value().bits) | column.value().code;
    }
    hi = lo;
    std::size_t bound = prefix.size();
    if (ranged) {
        auto from = CodeOf(schema.columns[key[bound]], *low);
        auto to = CodeOf(schema.columns[key[bound]], *high);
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
