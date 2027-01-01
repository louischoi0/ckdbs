#include "kds/exec/convert_column.hpp"

#include <algorithm>
#include <string>

#include "kds/exec/wal_row_log.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/tagged_cell.hpp"

namespace kds::exec {

StatusOr<ColumnConversion> PlanConversion(const catalog::TableAccess& access, std::uint16_t from,
                                          const catalog::SysColumnRow& to,
                                          const parser::ColumnDef& declared) {
    auto column = std::make_shared<parser::Expr>();
    column->kind = parser::Expr::Kind::kColumn;
    column->column = catalog::NameView(access.schema.columns[from].name);
    column->byte_offset = declared.type_byte_offset;

    parser::Expr cast;
    cast.kind = parser::Expr::Kind::kUnary;
    cast.op = parser::ExprOp::kCast;
    cast.byte_offset = declared.type_byte_offset;
    cast.op_byte_offset = declared.type_byte_offset;
    cast.lhs = column;
    cast.cast_to.name = declared.type_name;
    cast.cast_to.has_precision = declared.has_precision;
    cast.cast_to.precision = declared.precision;
    cast.cast_to.scale = declared.scale;
    // A vector's is its N, which the `CAST` holds the value to `[quiet-wrong]`;
    // any other tagged cell's is its column's alone.
    cast.cast_to.has_width =
        declared.has_width && (!catalog::IsTaggedCellType(to.type_val) ||
                               to.type_val == catalog::kTypeValVector);
    cast.cast_to.width = declared.width;
    cast.cast_to.byte_offset = declared.type_byte_offset;
    cast.cast_to.arg_byte_offset = declared.type_arg_byte_offset;

    auto typed = TypeSetExpression(access, cast, to);
    if (!typed.ok()) return typed.status();
    ColumnConversion out;
    out.from = from;
    out.to = to;
    out.cast = std::move(typed.value());
    out.context = StatementContextNow();
    out.row.resize(access.schema.columns.size());
    return out;
}

StatusOr<OldValue> ReadOldValue(const catalog::TableAccess& access, std::uint16_t from,
                                heap::Rowid at, std::uint64_t tuple_key,
                                const heap::PageView::Tuple& tuple) {
    const catalog::RowLayout& layout = access.layout;
    if (tuple.payload.size() != layout.row_size) {
        return Status::Corruption("tuple key " + std::to_string(tuple_key) + ": its payload is " +
                                  std::to_string(tuple.payload.size()) +
                                  " bytes for a relation whose row size is " +
                                  std::to_string(layout.row_size));
    }
    OldValue old;
    old.at = at;
    old.tuple_key = tuple_key;
    old.trx_id = tuple.trx_id;
    old.deleted = tuple.deleted;
    if (catalog::NullBitIsSet(tuple.payload, layout, from)) return old;  // kNull
    const auto cell = tuple.payload.subspan(layout.offsets[from],
                                            layout.cell_ends[from] - layout.offsets[from]);
    if (Status s = DecodeOneValueInto(access.schema.columns[from], cell, from, old.value,
                                      &old.spill);
        !s.ok()) {
        return s;
    }
    return old;
}

StatusOr<ConvertedCell> ConvertValue(storage::PageStore& store, ColumnConversion& conversion,
                                     const catalog::RowLayout& layout, OldValue& old,
                                     const VarHeapSink* spill) {
    const catalog::SysColumnRow& to = conversion.to;
    ConvertedCell out;
    auto width = catalog::RowLayout::ColumnWidth(to, layout.inline_cell_width);
    if (!width.ok()) return width.status();
    const std::span<std::byte> cell = std::span(out.bytes).first(width.value());

    parser::AstValue& slot = conversion.row[conversion.from];
    slot = std::move(old.value);
    if (!old.spill.empty()) {
        if (Status s = ResolveSpills(store, old.spill, conversion.row); !s.ok()) return s;
    }

    const auto encode = [&](const parser::AstValue& value) -> Status {
        auto pages = SpillPages(to, layout, value);
        if (!pages.ok()) return pages.status();
        if (pages.value() == 0) return EncodeOneValue(to, value, cell, VarHeapSink{});
        if (spill == nullptr) return Status::OK();
        // One value's appends are one mutation, refused before its first page
        // or not at all (`eviction.md` §3.3); the chain's walk to its tail,
        // which no share bounds, before the window.
        if (Status found = varheap::FindTail(store, spill->root, spill->owner_oid); !found.ok()) {
            return found;
        }
        auto window =
            storage::NoRefuseWindow::Open(store, storage::kWindowFrames + pages.value());
        if (!window.ok()) return window.status();
        return EncodeOneValue(to, value, cell, *spill);
    };
    const auto encoded = [&]() -> Status {
        auto value = EvaluateSetExpression(*conversion.cast, conversion.row, conversion.context);
        if (!value.ok()) return value.status();
        if (value.value().type == parser::ValueType::kNull) {
            if (to.notnull && !old.deleted) {
                return Status::Corruption("a NOT NULL column holds or converts to NULL");
            }
            out.null = !to.notnull;
            return Status::OK();
        }
        return encode(value.value());
    }();
    if (encoded.ok()) return out;
    if (!old.deleted || !RefusesTheValue(encoded.code())) return encoded;

    out.null = !to.notnull;
    out.bytes.fill(std::byte{0});  // every fixed type's zero is a value of it
    if (!out.null && to.type_val == catalog::kTypeValVector) {
        // No empty one exists, and a decode of this row's cell - an index
        // build's - calls any length but 4N `Corruption`: N zeros.
        parser::AstValue zeros;
        zeros.type = parser::ValueType::kVector;
        zeros.str_val.assign(catalog::VectorBytesOf(to.len), '\0');
        if (Status s = encode(zeros); !s.ok()) return s;
    } else if (!out.null && catalog::IsTaggedCellType(to.type_val)) {
        if (Status s = storage::EncodeInlineCell(cell, {}); !s.ok()) return s;
    }
    return out;
}

Status WriteConvertedCell(storage::PageStore& store, wal::WalManager* wal,
                          const catalog::TableAccess& access, std::uint16_t to,
                          const OldValue& old, const ConvertedCell& cell) {
    auto page = store.Get(old.at.page_id);
    if (!page.ok()) return page.status();
    heap::PageView leaf(page.value().bytes());
    auto tuple = leaf.ReadTuple(old.at.slot);
    if (!tuple.ok()) return tuple.status();
    const catalog::RowLayout& layout = access.layout;
    const auto tuple_key = KeystoneIdOfPayload(tuple.value().payload);
    if (!tuple_key.ok()) return tuple_key.status();
    if (tuple_key.value() != old.tuple_key || tuple.value().trx_id != old.trx_id ||
        tuple.value().payload.size() != layout.row_size) {
        return Status::Corruption("tuple key " + std::to_string(old.tuple_key) +
                                  " is not the row read at page " +
                                  std::to_string(old.at.page_id) + " slot " +
                                  std::to_string(old.at.slot) + " under the relation's X");
    }
    std::vector<std::byte> image(tuple.value().payload.begin(), tuple.value().payload.end());
    const std::uint64_t undo_ptr = tuple.value().undo_ptr;
    std::copy_n(cell.bytes.begin(), layout.cell_ends[to] - layout.offsets[to],
                image.begin() + layout.offsets[to]);
    catalog::ClearNullBit(image, layout, to);

    // The write and its record, under the hold (AT-S21).
    if (Status s = leaf.OverwriteTuple(old.at.slot, image, old.trx_id, undo_ptr); !s.ok()) return s;
    return LogHeapWrite(wal, store, wal::RecordType::kHeapOverwrite, wal::kNoTxnId,
                        old.at.page_id, old.at.slot, image, old.trx_id, undo_ptr);
}

}  // namespace kds::exec
