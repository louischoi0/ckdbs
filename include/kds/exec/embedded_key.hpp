#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/parser/ast.hpp"

// ---- The embedded primary key (DR-S3e, F1) ----------------------------------
//
// `instructions/v3.5.0/workorder-dr-primary-key-over-keystone.md` §2a. A
// btree relation whose declared primary key is made of columns whose
// order-preserving codes total 52 bits or less carries no index for it: the
// key *is* the Keystone id. The Keystone is left as it is (DR-R1) - a
// 52-bit id in a hidden column 0, placed where it sorts - and the engine
// chooses its value from the key:
//
//     id = code(key) + 1
//
// `code` is each key column's code, in key order, most significant first,
// as one unsigned integer of the key's total bits. A column's code is its
// index key encoding (`index_key.hpp`, IX5) without the discriminator byte:
// big-endian, a signed type's sign bit flipped. A column bounded to `n` bits
// (`SysColumnRow::key_bits`, KEY-AB-001-R2) holds 0 to 2^n - 1, and that
// value is its code. So ids ascend exactly as
// keys do - leaf order is key order - and one key names one id.
//
// The `+ 1` is because 0 is no id. A key whose codes fill all 52 bits has
// one combination too many: the largest value of every column together
// would be id 2^52, and it is refused `OutOfRange` by name.
//
// **A persisted format** (DR-R12): every row of such a relation sits at the
// id this file computes, for the relation's life. `tests/embedded_key_test.cpp`
// pins it by vectors; changing it, or the index key encoding it reads, is a
// format event (DR-R5).
//
// What may embed (DR-Q7 (a) as revised; `catalog::KeyEmbeds`): up to eight
// columns of `int8`, `int16`, `int32`, `date` and `bool`, and of any integer
// type under a bound. A `char(N)` does not: its comparison against its code
// was not read. A btree admits no other primary key but its Keystone
// (KEY-AB-001-R4); a heap keeps any in a unique index.

namespace kds::exec {

// Which keys embed is the catalog's question (`catalog/schema.hpp`): it is
// asked at `CREATE TABLE` and again of every row the catalog loads.
using catalog::EmbeddedKeyColumnBits;
using catalog::kEmbeddedKeyMaxBits;
using catalog::KeyEmbeds;

// The value an integer in storage form is judged by against a bound: its own,
// or the largest `int64` for a `uint64` past it, which is past every bound.
inline std::int64_t KeyBoundValue(const parser::AstValue& value) noexcept {
    return parser::IntLiteralWrapped(value) ? std::numeric_limits<std::int64_t>::max()
                                            : value.int_val;
}

// The largest value a key column bounded to `bits` holds; the least is 0.
constexpr std::int64_t MaxBoundedKeyValue(std::uint32_t bits) noexcept {
    return static_cast<std::int64_t>((std::uint64_t{1} << bits) - 1);
}

// `OutOfRange`, naming the column, its bound and the value, where `value` is
// an integer outside `col`'s bound (KEY-AB-001-R3). OK where it is inside or
// the column has none, and for a NULL or another type, which the encoder
// refuses.
Status CheckKeyBound(const catalog::SysColumnRow& col, const parser::AstValue& value);

// The Keystone id of the key whose column values are `key_values`, one per
// column of `schema.embedded_key` in key order, each in its column's
// storage form (`CoerceLiteralToColumn`).
//
// Fails with `CheckKeyBound`'s refusal, with the index key encoder's for a
// value the column cannot hold - `OutOfRange` an integer outside its width,
// `InvalidArgument` a value of another type, `NotImplemented` a NULL - and
// with `OutOfRange` for the one key an id cannot name.
StatusOr<std::uint64_t> EmbeddedKeyId(const catalog::Schema& schema,
                                      std::span<const parser::AstValue> key_values);

// The ids of every key that begins with `prefix` (the first columns' values,
// in key order, storage form) and whose next column lies in `[low, high]`,
// inclusive; `low` and `high` are both null for a bare prefix. The window is
// `[lo, hi]`, inclusive. `prefix` points at the values where they lie, none
// null: a read by the key asks this at each execution and copies nothing.
//
// **An end is cut to the values its column holds** (KEY-AB-001-R6): `5` and
// `999` on `BITS 4` are 5 to 15, no row being outside its bound (R3).
//
// nullopt where no key can match: `low` above `high`, a range that lies
// outside its column, or a window that holds only the one key an id cannot
// name. A failure where a value does not encode, by `EmbeddedKeyId`'s codes,
// or where the bounds are not this shape (one end alone, nothing bound, more
// values than the key has columns).
struct EmbeddedKeyWindow {
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
};
StatusOr<std::optional<EmbeddedKeyWindow>> EmbeddedKeyWindowOf(
    const catalog::Schema& schema, std::span<const parser::AstValue* const> prefix,
    const parser::AstValue* low, const parser::AstValue* high);

}  // namespace kds::exec
