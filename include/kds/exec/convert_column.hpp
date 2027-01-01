#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/parser/ast.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/heap/rowid.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/manager.hpp"

// **One row's step of `ALTER COLUMN ... TYPE` through a slot** (AL12,
// `docs/spec/alter.md` §12): the old column's value read, converted by `CAST`,
// and written into the slot column the statement placed.
//
// Protocol. The caller holds the relation's `X` from before the first read to
// after the tail's commit, so no row's bytes move between two calls here, and
// it has judged every row's writer resolved for every reader: an in-place
// write reaches no older version, so a reader that had to go below the head
// would find the slot's NULL there (`[quiet-wrong]`).
//
//   1. `ReadOldValue` copies the value under the walk's shared leaf hold.
//   2. `ConvertValue` runs with no page held: it fetches an old spilled value
//      and appends a new one, each a var-heap page, which is never asked for
//      under a leaf (`clean_dropped.hpp`).
//   3. `WriteConvertedCell` takes the row's page again, exclusive, and
//      overwrites the one cell and its null bit: `HEAP_OVERWRITE` at
//      `wal::kNoTxnId`, the header's writer and undo pointer kept, so there is
//      no version and nothing for recovery to undo. **The row is found where it
//      was read, never by its key** (`[quiet-wrong]`): a heap's slot release
//      can take the index entry of a deleted row still in its slot, so its key
//      names no row, or the live row that has taken it.
//
// A crash between 2 and 3 leaks the new spill, as an `UPDATE`'s does.

namespace kds::exec {

struct ColumnConversion {
    std::uint16_t from = 0;       // the old column's position
    catalog::SysColumnRow to{};   // the new column: its type, `len` and `notnull`
    std::unique_ptr<TypedSetExpr> cast;
    StatementContext context;
    std::vector<parser::AstValue> row;  // the evaluator's row, `from` alone filled
};

// `CAST(<from> AS <declared>)` typed over the relation, or `CAST`'s own refusal
// at the type's byte. A text type is cast to without its cell width, which a
// `CAST` has none of, and a vector with its N; `to` is `declared` as a catalog
// row.
StatusOr<ColumnConversion> PlanConversion(const catalog::TableAccess& access, std::uint16_t from,
                                          const catalog::SysColumnRow& to,
                                          const parser::ColumnDef& declared);

struct OldValue {
    heap::Rowid at;  // page and slot, a btree leaf's as a heap page's
    std::uint64_t tuple_key = 0;
    std::uint64_t trx_id = 0;  // the header's writer, or a marked row's deleter
    bool deleted = false;
    parser::AstValue value;
    std::vector<PendingSpill> spill;
};

StatusOr<OldValue> ReadOldValue(const catalog::TableAccess& access, std::uint16_t from,
                                heap::Rowid at, std::uint64_t tuple_key,
                                const heap::PageView::Tuple& tuple);

// The new column's cell. A NULL has no bytes to write: the slot reads NULL in
// every row already.
struct ConvertedCell {
    bool null = false;
    std::array<std::byte, catalog::kColumnSlotWidth> bytes{};
};

// Converts `old`. **With no `spill` it only judges**, writing nothing: every
// refusal the encode could make is made here, so the pass that writes meets
// none. A refused value of a delete-marked row, which no reader reaches, is
// NULL - or the type's empty value under `NOT NULL`, a vector's its zeros,
// since an index build may still read the row - and never the statement's
// refusal.
StatusOr<ConvertedCell> ConvertValue(storage::PageStore& store, ColumnConversion& conversion,
                                     const catalog::RowLayout& layout, OldValue& old,
                                     const VarHeapSink* spill);

// Writes `cell` into the column at `to` of the row `old` was read from.
Status WriteConvertedCell(storage::PageStore& store, wal::WalManager* wal,
                          const catalog::TableAccess& access, std::uint16_t to,
                          const OldValue& old, const ConvertedCell& cell);

}  // namespace kds::exec
