#include <algorithm>
#include <string>

#include "kds/catalog/schema.hpp"

#include "kds/catalog/well_known.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/tagged_cell.hpp"

namespace kds::catalog {

StatusOr<std::uint32_t> RowLayout::ColumnWidth(const SysColumnRow& col,
                                                std::uint32_t inline_cell_width) {
    switch (col.type_val) {
        case kTypeValInt8: return 1;
        case kTypeValInt16: return 2;
        case kTypeValInt32: return 4;
        case kTypeValInt64: return 8;
        case kTypeValUint64: return 8;
        case kTypeValBool: return 1;
        // Already fixed-width by declaration - the one variable-width type
        // that never needed a tagged cell.
        case kTypeValChar: return col.len;
        // The tagged cell: one width for every value, whatever it holds -
        // and since 2026-08-28 that width is the column's when it declared
        // one. **`len == 0` is not a missing width, it is the instance's**,
        // which is what every varchar column written before `varchar(N)`
        // has always carried (docs/spec/types.md §2b).
        case kTypeValVarchar:
        case kTypeValBytea: return col.len != 0 ? col.len : inline_cell_width;
        // `[quiet-wrong]` Its `len` is N and its place, never a width. In the
        // row, the cell a value fills, and no cell is under the floor, which
        // one to three dimensions are; out of it, the floor.
        case kTypeValVector:
            if (Status s = CheckVectorLen(col); !s.ok()) return s;
            return VectorIsOutOfRow(col.len)
                       ? storage::kMinInlineCellWidth
                       : std::max(storage::kMinInlineCellWidth,
                                  VectorBytesOf(col.len) + static_cast<std::uint32_t>(
                                                               storage::kCellInlineBytesOffset));
        // docs/spec/types.md TY1/TY2/TY4. All three are fixed-width by
        // construction, which is why they are expressible at all: a
        // relation's row size is a schema constant (invariant 13), so a
        // type with no decided width cannot be part of one.
        case kTypeValDate: return 4;        // int32 epoch days
        case kTypeValTimestamp: return 8;   // int64 UTC micros
        case kTypeValDecimal: return 8;      // int64 unscaled, 1 <= p <= 18
        case kTypeValDecimalWide: return 16; // int128 unscaled, 19 <= p <= 38
        case kTypeValUuid: return 16;        // its bytes, in text order
        case kTypeValFloat: return 8;        // binary64, finite
        case kTypeValInterval: return 16;    // months and microseconds
        default:
            return Status::InvalidArgument("column '" + std::string(NameView(col.name)) +
                                            "' has an unrecognized type_val " +
                                            std::to_string(col.type_val));
    }
}

StatusOr<RowLayout> RowLayout::Build(const Schema& schema, std::uint32_t inline_cell_width) {
    if (Status s = CheckKeystoneColumn(schema); !s.ok()) return s;
    if (Status s = storage::CheckInlineCellWidth(inline_cell_width); !s.ok()) return s;

    RowLayout layout;
    layout.inline_cell_width = inline_cell_width;
    layout.offsets.reserve(schema.columns.size());
    layout.cell_ends.reserve(schema.columns.size());
    layout.null_bits.reserve(schema.columns.size());

    // The Keystone word leads every tuple and the tuple key is carried *only*
    // there, never also as a body column (invariant 11), so column 0
    // occupies the word and the body starts after it - and it can never
    // be nullable, because the word has no NULL encoding. CREATE TABLE
    // refuses the declaration with its byte position; this is the layout's
    // own defense for a schema that arrives by another door.
    if (!schema.columns.empty() && !schema.columns[0].notnull) {
        return Status::InvalidArgument(
            "the first column is the tuple key and cannot be nullable (invariant 11: the "
            "Keystone word has no NULL encoding)");
    }
    layout.offsets.push_back(0);
    layout.cell_ends.push_back(kKeystoneWordSize);
    layout.null_bits.push_back(kNoNullBit);
    layout.live_columns = 1;  // the tuple key, which no drop reaches
    std::uint32_t offset = kKeystoneWordSize;
    std::uint16_t next_bit = 0;

    // Two regions (BW-R2): the columns `CREATE TABLE` declared, packed as
    // they always were, then `spare_slots` 16-byte slots, the j-th column
    // `ADD COLUMN` placed taking slot j. Slot j's bit is the declared bits'
    // count plus j, held or not, so the bitmap is fixed at CREATE with the
    // row. A dropped column keeps its offset and its bit - its bytes are
    // still in every row - so nothing below asks whether a column is
    // dropped. The slot shape is on-disk data, so a breach is Corruption.
    if (schema.spare_slots > kMaxSpareSlots) {
        return Status::Corruption("the relation declares " + std::to_string(schema.spare_slots) +
                                  " spare slots; at most " + std::to_string(kMaxSpareSlots) +
                                  " exist");
    }
    std::uint32_t slot_region = 0;   // set at the first slot column
    std::uint16_t first_slot_bit = 0;
    std::uint16_t slots_held = 0;
    for (std::size_t i = 1; i < schema.columns.size(); ++i) {
        const SysColumnRow& col = schema.columns[i];
        auto width = ColumnWidth(col, inline_cell_width);
        if (!width.ok()) return width.status();
        if (!col.dropped()) ++layout.live_columns;

        if (slots_held == 0 && !col.in_slot()) {
            // A zero-width column would give two columns the same offset,
            // which makes the layout ambiguous rather than merely useless.
            // `char` with len 0 is the only way to reach it.
            if (width.value() == 0) {
                return Status::InvalidArgument("column '" + std::string(NameView(col.name)) +
                                                "' has zero width; every column must occupy "
                                                "bytes");
            }
            // Refused here, before the add, and not only by the bound after
            // the loop: `offset` is 32 bits, and enough wide columns - or
            // one damaged `len` - would wrap it back under that bound, a
            // row size the page check then passes (the audit's G29). The
            // subtraction cannot wrap: `offset` never passes the page's
            // capacity. It also bounds the declared column count at that
            // capacity, so every 16-bit position and null bit below holds.
            if (width.value() > heap::kMaxTuplePayloadSize - offset) {
                return Status::Unsupported(
                    "row size exceeds the " + std::to_string(heap::kMaxTuplePayloadSize) +
                    " bytes a heap page can hold, at column '" + std::string(NameView(col.name)) +
                    "'; no row of this relation could ever be inserted");
            }
            layout.offsets.push_back(offset);
            offset += width.value();
            layout.cell_ends.push_back(offset);
            // One bit per nullable column, in ascending schema position
            // (null.md §2); NOT NULL columns consume no bit, which is
            // what keeps every existing relation's bitmap at zero bytes.
            layout.null_bits.push_back(col.notnull ? kNoNullBit : next_bit++);
            continue;
        }

        if (slots_held == 0) {
            slot_region = offset;
            first_slot_bit = next_bit;
        }
        // A slot has its bit whether its column is nullable or not: a `NOT
        // NULL` one's (AL12's conversion places it) is clear in every row,
        // and what refuses a NULL there is `EncodeColumn`, by the flag.
        if (!col.in_slot() || slots_held == schema.spare_slots ||
            width.value() == 0 || width.value() > kColumnSlotWidth) {
            return Status::Corruption("column '" + std::string(NameView(col.name)) +
                                      "' is not a column of 1.." +
                                      std::to_string(kColumnSlotWidth) +
                                      " bytes in a free slot of a relation with " +
                                      std::to_string(schema.spare_slots));
        }
        const std::uint32_t slot_offset = slot_region + slots_held * kColumnSlotWidth;
        layout.offsets.push_back(slot_offset);
        layout.cell_ends.push_back(slot_offset + width.value());
        layout.null_bits.push_back(static_cast<std::uint16_t>(first_slot_bit + slots_held));
        ++slots_held;
    }
    if (slots_held == 0) {
        slot_region = offset;
        first_slot_bit = next_bit;
    }
    offset = slot_region + static_cast<std::uint32_t>(schema.spare_slots) * kColumnSlotWidth;
    next_bit = static_cast<std::uint16_t>(first_slot_bit + schema.spare_slots);
    layout.slots_held = slots_held;
    layout.vacant_slot_bit_begin = static_cast<std::uint16_t>(first_slot_bit + slots_held);
    layout.vacant_slot_bit_end = next_bit;

    // Appended after the last column, so every offset above is unchanged
    // and a zero-filled payload still means "nothing is NULL".
    layout.null_bitmap_bytes = (static_cast<std::uint32_t>(next_bit) + 7) / 8;
    offset += layout.null_bitmap_bytes;

    if (offset > heap::kMaxTuplePayloadSize) {
        return Status::Unsupported(
            "row size " + std::to_string(offset) + " exceeds the " +
            std::to_string(heap::kMaxTuplePayloadSize) +
            " bytes a heap page can hold; no row of this relation could ever be inserted");
    }

    layout.row_size = offset;
    return layout;
}

}  // namespace kds::catalog
