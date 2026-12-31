#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

#include "kds/base/status.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/parser/ast.hpp"

// The secondary index key encoding (docs/spec/index.md §5, workplan IX01).
//
// One index key is **one order-preserving byte string**: the concatenation
// of its key columns' encodings, compared with `memcmp` and nothing else.
// That is the whole design, and everything below exists to make it true.
//
// ---- Why order-preserving bytes rather than a typed comparator ----------
//
// The index tree (storage/index/) routes a descent and binary-searches a
// leaf. If it compared *values* it would need the schema, a per-type
// dispatch, and a cross-scale/cross-width rule at every node - four things
// that can disagree with `CompareValues`. Encoding the order into the bytes
// once, at the boundary, leaves the tree with a single `memcmp` and no
// opinion about types at all: a key is an opaque byte string to every layer
// below this one.
//
// Big-endian with the sign bit flipped is what buys it. For a
// two's-complement signed integer, XORing the top bit maps the signed order
// onto the unsigned one (INT_MIN -> 0x00.., 0 -> 0x80.., INT_MAX ->
// 0xFF..), and big-endian makes `memcmp` compare the most significant byte
// first. Concatenating columns then yields lexicographic-by-column
// ordering, which is exactly tuple order.
//
// Note this is a **different encoding from `MakeCabinKey` and the aggregate
// group key**, and the difference is the point: those encode *identity*
// (two NULLs are one group), this encodes *order*. One function doing both
// would do one of them badly.
//
// ---- The coercion rule ---------------------------------------------------
//
// **Every value reaching this file must already be in its column's storage
// form.** A `DATE` arrives as an epoch-day integer, a `DECIMAL(10,2)` as an
// unscaled integer carrying scale 2 - never as the text the client wrote.
// The one path from a written literal to a storage value is
// `exec::CoerceLiteralToColumn` (docs/spec/types.md §3.1), and this file
// **refuses** anything else rather than parsing it itself.
//
// A second parser here would reproduce the two-coercions failure
// `CoerceLiteralToColumn`'s comment records (fewer rows, no error) with an
// index's blast radius; a caller holding a literal coerces first or gets an
// InvalidArgument naming the type it was handed.
//
// ---- Truncation (spec §6) ----------------------------------------------
//
// A string column contributes at most `kIndexStringKeyBytes`, zero-padded.
// That makes an equality on the encoded key a **prefix test**: a superset
// of the true matches, so false positives only and never a false negative.
// A superset is what the read path already receives and already subtracts,
// by re-checking the predicate against the MVCC-resolved base row
// (spec §1) - so truncation adds nothing to the read path at all.
//
// Two collapses follow from the same padding, both benign for the same
// reason and both stated so they are not discovered as bugs:
//
//   - two strings sharing a `kIndexStringKeyBytes`-byte prefix encode
//     identically;
//   - `"a"` and `"a\0"` encode identically, because a short value is
//     zero-padded and an embedded NUL is not escaped.
//
// Neither can lose a row. Escaping would buy precision at the cost of a
// variable-width key, which is the fixed-width entry surrendered for one
// column type.
//
// Concurrency: pure functions over caller-owned buffers. No page, no store,
// no latch.

namespace kds::exec {

// How many bytes of a string column's value ride in the key.
//
// `[PROPOSED] 32` and an **open decision** (spec §13), on the same axis as
// `kds.inline_cell_width` and settled by the same measurement: it trades
// entry width - and so leaf fan-out - against how often a probe pays a base
// descent it did not have to. Nothing may depend on the number; every
// caller reads the width back from `IndexKeyColumnWidth`.
inline constexpr std::uint32_t kIndexStringKeyBytes = 32;

// Each column's encoding is preceded by one discriminator byte.
//
// It is always `kIndexKeyPresent`: a nullable column cannot enter an index
// (`docs/spec/null.md` D2), so no NULL reaches a key. The byte is spent
// anyway, so admitting nullable keys would be a *semantic* change, not a
// **format** change that invalidates every index page ever written.
inline constexpr std::uint32_t kIndexKeyDiscriminatorSize = 1;
inline constexpr std::uint8_t kIndexKeyNull = 0x00;
inline constexpr std::uint8_t kIndexKeyPresent = 0x01;

// The encoded width of one key column, discriminator included.
//
// Fails with InvalidArgument for an unrecognized `type_val` or a zero-width
// `char`.
StatusOr<std::uint32_t> IndexKeyColumnWidth(const catalog::SysColumnRow& col);

// The encoded width of a whole composite key: the sum of the above.
//
// This is an index's `key_width` schema constant - computed once at
// `CREATE INDEX`, stored on the catalog row, and checked against every page
// the tree touches. Fails with InvalidArgument for an empty column list.
StatusOr<std::uint32_t> IndexKeyWidth(std::span<const catalog::SysColumnRow> key_cols);

// Encodes one column's value into `out`, which must be exactly
// `IndexKeyColumnWidth(col)` bytes.
//
// Fails with:
//   InvalidArgument  `value` is not in `col`'s storage form (see the
//                    coercion rule above), `out` is the wrong size, or the
//                    value carries a scale the column does not
//   OutOfRange       an integer value outside the column's width. Reachable
//                    only from a written literal - a decoded row cannot
//                    produce one - and a *compile-time* answer for the
//                    caller, never a per-row one
//   NotImplemented   a NULL (unreachable: see kIndexKeyNull)
Status EncodeIndexKeyColumn(const catalog::SysColumnRow& col, const parser::AstValue& value,
                            std::span<std::byte> out);

// The widest encoded key column: the discriminator and a string's prefix.
inline constexpr std::size_t kMaxIndexKeyColumnBytes =
    kIndexKeyDiscriminatorSize + kIndexStringKeyBytes;

// **One conjunct an entry decides by its key** (docs/spec/index.md §7): a key
// column against a literal, kept as the literal's encoding, where in the entry
// the column's stands, and which orders of the two byte strings admit the
// entry.
struct EntryTest {
    static constexpr std::uint8_t kBelow = 1;
    static constexpr std::uint8_t kEqual = 2;
    static constexpr std::uint8_t kAbove = 4;

    std::uint16_t at = 0;
    std::uint8_t width = 0;
    // `kEqual` is always among a string or bytea column's `[quiet-wrong]`: it is
    // cut and zero-padded, so equal bytes decide no comparison - the values may
    // differ past the cut or in the padding - and unequal ones decide any.
    std::uint8_t admits = kBelow | kEqual | kAbove;
    std::array<std::byte, kMaxIndexKeyColumnBytes> bytes{};
};

// A column of eight value bytes: an `int64`, a timestamp, a decimal.
inline constexpr std::size_t kWideKeyColumnBytes = kIndexKeyDiscriminatorSize + 8;

// `memcmp` over `kWideKeyColumnBytes`, without a branch on the bytes: the first
// eight decide, and where they are equal the last eight differ in the ninth
// alone. `memcmp` itself branches on where the two first differ, which a run of
// near keys makes a coin toss.
inline int CompareWideKeyColumn(const std::byte* a, const std::byte* b) {
    const auto load = [](const std::byte* at) {
        std::uint64_t word = 0;
        std::memcpy(&word, at, sizeof word);
        return std::endian::native == std::endian::little ? __builtin_bswap64(word) : word;
    };
    const auto order = [&](std::size_t at) {
        const std::uint64_t x = load(a + at);
        const std::uint64_t y = load(b + at);
        return static_cast<int>(x > y) - static_cast<int>(x < y);
    };
    return 2 * order(0) + order(1);
}

// Whether no test says that a row version with `entry`'s key fails. **It
// judges the entry and never its row** `[quiet-wrong]` (AT-S22): another entry
// of the same tuple key may pass.
inline bool EntryPasses(std::span<const EntryTest> tests, std::span<const std::byte> entry) {
    for (const EntryTest& test : tests) {
        const std::byte* const key = entry.data() + test.at;
        const int order = test.width == kWideKeyColumnBytes
                              ? CompareWideKeyColumn(key, test.bytes.data())
                              : std::memcmp(key, test.bytes.data(), test.width);
        // `kBelow`, `kEqual` or `kAbove`, without a branch on the entry's bytes.
        const unsigned found = 1u << (1 + (order > 0) - (order < 0));
        if ((test.admits & found) == 0) return false;
    }
    return true;
}

}  // namespace kds::exec
