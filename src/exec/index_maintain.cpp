#include "kds/exec/index_maintain.hpp"
#include "kds/exec/heap_store.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

#include "kds/exec/index_key.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/insert_placement.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/index/index_tree.hpp"
#include "kds/storage/tagged_cell.hpp"
#include "kds/txn/visibility.hpp"

namespace kds::exec {

namespace {

// The value for schema column `col`, coerced into its column's storage form.
//
// The coercion is the whole reason this is a function rather than an index
// into `values`: `values` holds literals as written on an INSERT, so a DATE
// column's value is still the string, while the key encoding compares epoch
// integers. `CoerceLiteralToColumn` (row_codec.hpp) says why it is the only
// coercion path.
StatusOr<parser::AstValue> ValueFor(const catalog::TableAccess& access,
                                    std::span<const parser::AstValue> values,
                                    std::uint16_t first_col_pos, std::uint16_t col,
                                    std::optional<std::uint64_t> tuple_key = std::nullopt) {
    // An INSERT's values start after the tuple key, which the caller holds:
    // what a heap's Keystone index is keyed on (DN-Q2 (a)).
    if (col == 0 && first_col_pos > 0 && tuple_key.has_value()) {
        parser::AstValue keystone;
        keystone.type = parser::ValueType::kInt;
        keystone.int_val = static_cast<std::int64_t>(*tuple_key);
        return keystone;
    }
    if (col < first_col_pos) {
        return Status::InvalidArgument("index maintenance has no value for column " +
                                       std::to_string(col));
    }
    const std::size_t at = static_cast<std::size_t>(col - first_col_pos);
    if (at >= values.size()) {
        return Status::InvalidArgument("index maintenance has no value for column " +
                                       std::to_string(col));
    }
    parser::AstValue value = values[at];
    if (Status s = CoerceLiteralToColumn(access.schema.columns[col], value); !s.ok()) {
        return s.WithContext("index key column '" +
                             std::string(catalog::NameView(access.schema.columns[col].name)) +
                             "'");
    }
    return value;
}

// Whether an UPDATE moved `col`. `previous` is the decoded row before the
// write, so it is already in storage form and the comparison is against the
// coerced new value - against the raw literal a decoded date never compares
// equal to the string it was written as, and the check silently never fires.
bool Moved(const catalog::TableAccess& access, std::span<const parser::AstValue> previous,
           std::uint16_t col, const parser::AstValue& now) {
    if (col >= previous.size()) return true;  // nothing to compare against
    return !CompareValues(access.schema.columns[col].type_val, previous[col], now,
                          parser::CompareOp::kEq);
}

// The covered half of an entry, verbatim from the encoded tuple `row` -
// byte-identical to the page by construction, spill pointer included - into
// `out`, exactly `covered_width` bytes. The one copy the write hook and the
// purge's judge both make (DD-R1).
Status CopyCoveredInto(const catalog::TableAccess& access,
                       const catalog::TableAccess::IndexRef& ix, std::span<const std::byte> row,
                       std::span<std::byte> out) {
    std::size_t at = 0;
    for (std::uint16_t col : ix.covered()) {
        auto width = catalog::RowLayout::ColumnWidth(access.schema.columns[col],
                                                      access.layout.inline_cell_width);
        if (!width.ok()) return width.status();
        const std::size_t offset = access.layout.offsets[col];
        if (offset + width.value() > row.size() || at + width.value() > out.size()) {
            return Status::Corruption("index '" + std::to_string(ix.index_oid) +
                                      "' covered column " + std::to_string(col) +
                                      " does not fit the row it was written from");
        }
        std::memcpy(out.data() + at, row.data() + offset, width.value());
        at += width.value();
    }
    // The covered half's twin of the key's check in `EncodeKeyInto`. The
    // loop refuses an overrun only; an underrun - a damaged `sys.indexes`
    // row covering less than its `entry_width` counts - would leave the
    // tail of the caller's buffer uninitialized for `IndexInsert` to store
    // (the audit's G36; index.md §4.2).
    if (at != out.size()) {
        return Status::Corruption("index '" + std::to_string(ix.index_oid) +
                                  "' covered columns encoded to " + std::to_string(at) +
                                  " bytes, but its catalog row declares " +
                                  std::to_string(out.size()));
    }
    return Status::OK();
}

// Encodes `ix`'s key from `values` into `out` (`key_width` bytes), and
// answers whether the write moved a key column - always, for an INSERT's
// empty `previous`. `coerced`, when given, receives each key column's value
// in its column's storage form, in declared order: what a unique check
// compares a resolved row against.
StatusOr<bool> EncodeKeyInto(const catalog::TableAccess& access,
                             const catalog::TableAccess::IndexRef& ix,
                             std::span<const parser::AstValue> values,
                             std::uint16_t first_col_pos,
                             std::span<const parser::AstValue> previous, std::span<std::byte> out,
                             std::vector<parser::AstValue>* coerced,
                             std::optional<std::uint64_t> tuple_key = std::nullopt) {
    bool moved = previous.empty();
    std::size_t at = 0;
    for (std::uint16_t col : ix.keys()) {
        auto value = ValueFor(access, values, first_col_pos, col, tuple_key);
        if (!value.ok()) return value.status();

        auto width = IndexKeyColumnWidth(access.schema.columns[col]);
        if (!width.ok()) return width.status();
        if (at + width.value() > out.size()) {
            return Status::Corruption(
                "index '" + std::to_string(ix.index_oid) + "' declares key_width " +
                std::to_string(ix.key_width) +
                " but its columns encode to more; the catalog row and the schema disagree");
        }
        if (Status s = EncodeIndexKeyColumn(access.schema.columns[col], value.value(),
                                            out.subspan(at, width.value()));
            !s.ok()) {
            return s;
        }
        at += width.value();

        if (!moved) moved = Moved(access, previous, col, value.value());
        if (coerced != nullptr) coerced->push_back(std::move(value.value()));
    }
    if (at != out.size()) {
        return Status::Corruption("index '" + std::to_string(ix.index_oid) +
                                  "' key encoded to " + std::to_string(at) +
                                  " bytes, but its catalog row declares " +
                                  std::to_string(ix.key_width));
    }
    return moved;
}

}  // namespace

StatusOr<PageId> SlotRoot(storage::PageStore& store, PageId anchor, std::uint64_t index_oid) {
    auto bytes = store.GetForRead(anchor);
    if (!bytes.ok()) return bytes.status();
    auto root = storage::AnchorIndexRoot(bytes.value().bytes(), index_oid);
    if (!root.ok()) return root.status();
    if (root.value() == kInvalidPageId) {
        return Status::Corruption("index oid " + std::to_string(index_oid) +
                                  " has no slot in its relation's anchor page " +
                                  std::to_string(anchor));
    }
    return root.value();
}

StatusOr<PageId> AppendIndexEntry(storage::PageStore& store,
                                  const catalog::TableAccess& access,
                                  const catalog::TableAccess::IndexRef& ix,
                                  std::span<const parser::AstValue> values,
                                  std::uint16_t first_col_pos, std::span<const std::byte> row,
                                  std::uint64_t tuple_key,
                                  std::span<const parser::AstValue> previous,
                                  const IndexWriteLog* log, catalog::Catalog* publish,
                                  std::uint64_t rowid, bool* appended) {
    const bool is_update = !previous.empty();
    const index::IndexLayout layout = IndexLayoutOf(ix);

    // Uninitialized on purpose: every byte of the key is written by the
    // encoder, which errors if the widths disagree, and zeroing 4 KB per
    // index per row to satisfy a habit is not free.
    std::array<std::byte, index::kMaxIndexEntryWidth> key_buf;
    std::span<std::byte> key(key_buf.data(), layout.key_width);

    // One pass: encode the key and decide whether the write touched it.
    // Encoding unconditionally wastes a stack memcpy on the untouched
    // path and costs no allocation; testing first would coerce every
    // value twice on the path that does append.
    auto key_moved = EncodeKeyInto(access, ix, values, first_col_pos, previous, key,
                                   /*coerced=*/nullptr, tuple_key);
    if (!key_moved.ok()) return key_moved.status();
    bool touched = key_moved.value();

    // A covered column moving matters too: the entry carries its value,
    // and the read path filters on it, so an entry with the old value
    // would drop a row that now matches.
    std::array<std::byte, index::kMaxIndexEntryWidth> covered_buf;
    std::span<std::byte> covered(covered_buf.data(), layout.covered_width);
    if (Status s = CopyCoveredInto(access, ix, row, covered); !s.ok()) return s;
    if (is_update && !touched) {
        for (std::uint16_t col : ix.covered()) {
            auto value = ValueFor(access, values, first_col_pos, col);
            if (!value.ok()) return value.status();
            touched = Moved(access, previous, col, value.value());
            if (touched) break;
        }
    }

    // **§2's rule: an UPDATE that moved nothing this index cares about
    // appends nothing.** Correct either way by IX1's superset rule, and
    // unbounded the other way - one entry per write, forever.
    if (!touched) return kInvalidPageId;

    const PageId anchor =
        log != nullptr || publish != nullptr ? access.anchor_page_id : kInvalidPageId;
    PageId root = ix.root_page_id;
    auto placed = index::IndexInsert(store, root, layout, key, tuple_key, covered, ix.index_oid,
                                     anchor, rowid);
    // CI-Q11 (b): a root another core grew past this one's memo - an online
    // build's backfill, or a writer - refuses the descent with nothing
    // written; the slot names the tree's root now.
    for (int retry = 0; anchor != kInvalidPageId && !placed.ok() &&
                        placed.status().code() == StatusCode::kTxnConflict &&
                        retry < storage::kMaxDescentRestarts;
         ++retry) {
        auto current = SlotRoot(store, anchor, ix.index_oid);
        if (!current.ok() || current.value() == root) break;
        root = current.value();
        placed = index::IndexInsert(store, root, layout, key, tuple_key, covered, ix.index_oid,
                                    anchor, rowid);
    }
    if (!placed.ok()) {
        // Failed shut. An index missing an entry is a row lost to every
        // later probe, so unlike the Cabin's hook there is nothing to
        // absorb this with.
        return placed.status().WithContext("maintaining index " +
                                           std::to_string(ix.index_oid));
    }
    if (appended != nullptr && !placed.value().already_present) *appended = true;

    // A byte-identical entry was already there, so no page changed and there
    // is nothing to log (index_tree.hpp).
    if (log != nullptr && !placed.value().already_present) {
        IndexWrite write;
        write.page_id = placed.value().page_id;
        write.slot = placed.value().slot;
        // The entry as the tree composed it - tuple key and covered bytes included -
        // read at its slot **under the hold the tree handed out** (AT-S21),
        // so the slot is still this entry's and the record and the page
        // cannot disagree about what was written.
        auto page = store.GetForRead(placed.value().page_id);
        if (!page.ok()) return page.status();
        index::IndexLeafView leaf(page.value().bytes());
        auto stored = leaf.Entry(placed.value().slot);
        if (!stored.ok()) return stored.status();
        write.entry.assign(stored.value().begin(), stored.value().end());
        page.value().Release();
        const std::span<const PageId> changed = placed.value().changes();
        write.restructured.assign(changed.begin(), changed.end());
        write.new_root = placed.value().new_root;
        write.rel_oid = access.oid;
        write.index_oid = ix.index_oid;
        write.anchor_page_id = access.anchor_page_id;
        write.anchor_pin = &placed.value().anchor;
        write.held = placed.value().held;
        if (Status s = (*log)(write); !s.ok()) return s;
        // The log publishes a root it carries, so there is none to report.
        return kInvalidPageId;
    }
    if (publish == nullptr || placed.value().new_root == kInvalidPageId) {
        return placed.value().new_root;  // the holds drop here, after the log
    }
    // A split grew the tree with no log to carry the root, so it is
    // republished here, under the divide's holds and its pin on the anchor.
    // The catalog updates the cached entry **in place**, so `access`, and
    // `ix` inside it, stay valid for the next index and for the caller.
    if (Status s = publish->PublishRoot(access.oid, ix.index_oid, placed.value().new_root,
                                        access.anchor_page_id);
        !s.ok()) {
        return s.WithContext("republishing the root of index " +
                             std::to_string(ix.index_oid));
    }
    return kInvalidPageId;
}

StatusOr<std::vector<std::byte>> EncodeIndexEntry(const catalog::TableAccess& access,
                                                  const catalog::TableAccess::IndexRef& ix,
                                                  std::span<const parser::AstValue> values,
                                                  std::span<const std::byte> row,
                                                  std::uint64_t tuple_key, std::uint64_t rowid) {
    const index::IndexLayout layout = IndexLayoutOf(ix);
    std::array<std::byte, index::kMaxIndexEntryWidth> key_buf;
    std::span<std::byte> key(key_buf.data(), layout.key_width);
    auto keyed = EncodeKeyInto(access, ix, values, /*first_col_pos=*/0, /*previous=*/{}, key,
                               /*coerced=*/nullptr);
    if (!keyed.ok()) return keyed.status();
    // `key || tuple key` by the tree's own composer, as `IndexInsert` makes
    // it (the sort key is the whole entry, IX4b, its covered tail zeroed),
    // then the covered half by the write hook's own copy.
    std::vector<std::byte> entry(layout.leaf_entry_width());
    const std::span<std::byte> out(entry);
    if (Status s = index::EncodeIndexSortKey(layout, key, tuple_key, out); !s.ok()) return s;
    if (layout.rowid_width != 0) {
        if (Status s = index::PutIndexRowid(layout, out, rowid); !s.ok()) return s;
    }
    if (Status s = CopyCoveredInto(access, ix, row, out.subspan(layout.covered_offset()));
        !s.ok()) {
        return s;
    }
    return entry;
}

bool SameOwedEntry(const catalog::TableAccess& access, const catalog::TableAccess::IndexRef& ix,
                   std::span<const std::byte> stored, std::span<const std::byte> owed) {
    if (stored.size() != owed.size()) return false;
    // Key, tuple key and a heap's rowid compared whole; the covered cells
    // one by one.
    std::size_t at = IndexLayoutOf(ix).covered_offset();
    if (std::memcmp(stored.data(), owed.data(), at) != 0) return false;
    for (std::uint16_t col : ix.covered()) {
        const catalog::SysColumnRow& column = access.schema.columns[col];
        auto width = catalog::RowLayout::ColumnWidth(column, access.layout.inline_cell_width);
        if (!width.ok() || at + width.value() > stored.size()) return false;
        const auto a = stored.subspan(at, width.value());
        const auto b = owed.subspan(at, width.value());
        at += width.value();
        if (std::memcmp(a.data(), b.data(), a.size()) == 0) continue;
        if (!catalog::IsTaggedCellType(column.type_val)) return false;
        // DD-S0's finding: an UPDATE that assigns a spilled value it held
        // again moves nothing by value and appends nothing, while the
        // version's cell names the new spill. Two spilled cells of one
        // length are taken as one value: kept, never removed.
        auto ca = storage::DecodeCell(a);
        auto cb = storage::DecodeCell(b);
        if (!ca.ok() || !cb.ok()) return false;
        if (ca.value().tag != storage::CellTag::kSpilled ||
            cb.value().tag != storage::CellTag::kSpilled || ca.value().len != cb.value().len) {
            return false;
        }
    }
    return at == stored.size();
}

// ---- Unique indexes (BX) --------------------------------------------------

StatusOr<std::optional<UniqueKey>> EncodeUniqueKey(const catalog::TableAccess& access,
                                                   const catalog::TableAccess::IndexRef& ix,
                                                   std::span<const parser::AstValue> values,
                                                   std::uint16_t first_col_pos,
                                                   std::span<const parser::AstValue> previous) {
    UniqueKey out;
    out.encoded.resize(ix.key_width);
    out.values.reserve(ix.nkeys);
    auto moved =
        EncodeKeyInto(access, ix, values, first_col_pos, previous, out.encoded, &out.values);
    if (!moved.ok()) return moved.status();
    if (!moved.value()) return std::optional<UniqueKey>{};
    return std::optional<UniqueKey>{std::move(out)};
}

bool SameUniqueKey(const catalog::TableAccess& access, const catalog::TableAccess::IndexRef& ix,
                   const UniqueKey& a, const UniqueKey& b) {
    for (std::size_t i = 0; i < ix.nkeys; ++i) {
        if (!CompareValues(access.schema.columns[ix.key_cols[i]].type_val, a.values[i],
                           b.values[i], parser::CompareOp::kEq)) {
            return false;
        }
    }
    return true;
}

txn::LockKey UniqueKeyUnit(const catalog::TableAccess& access,
                           const catalog::TableAccess::IndexRef& ix, const UniqueKey& key) {
    // FNV-1a over the index oid and the encoded key. Not a persisted format:
    // the unit lives and dies in memory, and the lock table mixes `lo` again
    // when it picks a partition.
    std::uint64_t h = 0xCBF29CE484222325ULL;
    const auto feed = [&h](std::uint8_t b) {
        h ^= b;
        h *= 0x100000001B3ULL;
    };
    for (int i = 0; i < 8; ++i) {
        feed(static_cast<std::uint8_t>(std::uint64_t{ix.index_oid} >> (8 * i)));
    }
    for (std::byte b : key.encoded) feed(static_cast<std::uint8_t>(b));
    return txn::LockKey::IndexKey(access.oid, h);
}

StatusOr<std::vector<std::uint64_t>> IndexRunTupleKeys(storage::PageStore& store,
                                                       const catalog::TableAccess::IndexRef& ix,
                                                       std::span<const std::byte> encoded_key,
                                                       std::uint64_t* entries_read) {
    // The run is the entries between `(key, 0x00...)` and `(key, 0xFF...)`:
    // the tuple key and everything after it are the sort key's tail (IX4b).
    const index::IndexLayout layout = IndexLayoutOf(ix);
    std::vector<std::byte> low(layout.sort_key_width(), std::byte{0x00});
    std::vector<std::byte> high(layout.sort_key_width(), std::byte{0xFF});
    std::memcpy(low.data(), encoded_key.data(), encoded_key.size());
    std::memcpy(high.data(), encoded_key.data(), encoded_key.size());
    std::vector<std::uint64_t> named;
    auto read = AppendIndexRangeTupleKeys(store, ix, low, high, named);
    if (!read.ok()) return read.status();
    if (entries_read != nullptr) *entries_read = read.value();
    std::sort(named.begin(), named.end());
    named.erase(std::unique(named.begin(), named.end()), named.end());
    return named;
}

StatusOr<std::size_t> AppendIndexRangeTupleKeys(storage::PageStore& store,
                                                const catalog::TableAccess::IndexRef& ix,
                                                std::span<const std::byte> low,
                                                std::span<const std::byte> high,
                                                std::vector<std::uint64_t>& named, std::size_t limit,
                                                std::vector<std::uint64_t>* rowids,
                                                std::span<const EntryTest> tests) {
    const index::IndexLayout layout = IndexLayoutOf(ix);
    const std::size_t width = layout.sort_key_width();
    if (low.size() != width || high.size() != width) {
        return Status::InvalidArgument("an index range's bounds are not whole entries of index " +
                                       ix.name);
    }
    // The walk stops at the first entry past `high`: the leaves to its right
    // are never fetched.
    std::size_t read = 0;
    Status walked = index::IndexVisitAtOrAbove(
        store, ix.root_page_id, layout, low,
        [&](PageId, index::IndexLeafView& leaf,
            std::uint16_t at) -> StatusOr<storage::VisitControl> {
            auto entry = leaf.Entry(at);
            if (!entry.ok()) return entry.status();
            if (std::memcmp(entry.value().data(), high.data(), width) > 0) {
                return storage::VisitControl::kStop;
            }
            if (EntryPasses(tests, entry.value())) {
                named.push_back(index::GetIndexTupleKey(entry.value().subspan(ix.key_width)));
                if (rowids != nullptr) {
                    rowids->push_back(index::GetIndexRowid(layout, entry.value()));
                }
            }
            return ++read > limit ? storage::VisitControl::kStop
                                  : storage::VisitControl::kContinue;
        });
    if (!walked.ok()) return walked;
    return read;
}

StatusOr<UniqueVerdict> CheckUniqueKey(storage::PageStore& store,
                                       const catalog::TableAccess& access,
                                       const catalog::TableAccess::IndexRef& ix,
                                       const UniqueKey& key, const txn::ReadView& check_view,
                                       std::uint64_t self) {
    // Phase 1: the tuple keys the run names, distinct. Collected before any
    // is resolved, so no clustered page is fetched under an index leaf's
    // span (`parser-v2.md` I15's R1).
    auto run = IndexRunTupleKeys(store, ix, key.encoded);
    if (!run.ok()) return run.status();
    const std::vector<std::uint64_t>& named = run.value();

    // Phase 2: each named row at latest state, its key columns compared in
    // full - the encoded key matched at most a prefix (IX6).
    std::uint64_t mask = 0;
    for (std::uint16_t col : ix.keys()) {
        mask |= ColumnMaskOf(col);
    }
    std::vector<parser::AstValue> row(access.schema.columns.size());
    std::vector<std::byte> payload;
    std::vector<PendingSpill> spills;
    for (std::uint64_t tuple_key : named) {
        if (tuple_key == self) continue;
        auto at = exec::LocateRow(store, access, tuple_key);
        if (!at.ok()) {
            // Rolled back, purged, or never placed: it holds nothing.
            if (at.status().code() == StatusCode::kNotFound) continue;
            return at.status();
        }
        auto version = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
        if (!version.ok()) return version.status();
        const txn::CheckVerdict verdict = txn::CheckVisibility(check_view, version.value());
        if (verdict == txn::CheckVerdict::kAbsent) continue;
        if (verdict == txn::CheckVerdict::kBusy) {
            return UniqueVerdict{UniqueVerdict::Kind::kBusy, tuple_key, version.value().trx_id};
        }
        // Copied out and the leaf released before the decode: a spilled key
        // value is a var-heap fetch, never taken under a live span.
        payload.assign(version.value().payload.begin(), version.value().payload.end());
        at.value().leaf.Release();
        if (Status s = DecodeAndResolve(store, access.schema, access.layout, payload, row, mask,
                                        spills);
            !s.ok()) {
            return s;
        }
        bool equal = true;
        for (std::size_t i = 0; i < ix.nkeys && equal; ++i) {
            const std::uint16_t col = ix.key_cols[i];
            equal = CompareValues(access.schema.columns[col].type_val, row[col], key.values[i],
                                  parser::CompareOp::kEq);
        }
        if (equal) return UniqueVerdict{UniqueVerdict::Kind::kHeld, tuple_key, 0};
    }
    return UniqueVerdict{};
}

// What `UniqueKeyText` shows of a key value longer than a page.
constexpr std::size_t kLongKeyShown = 64;

std::string UniqueKeyText(const catalog::TableAccess& access,
                          const catalog::TableAccess::IndexRef& ix, const UniqueKey& key) {
    std::string columns;
    std::string values;
    for (std::size_t i = 0; i < ix.nkeys; ++i) {
        const catalog::SysColumnRow& col = access.schema.columns[ix.key_cols[i]];
        if (i > 0) {
            columns += ", ";
            values += ", ";
        }
        columns += catalog::NameView(col.name);
        std::string text = FormatValue(col.type_val, key.values[i]);
        if (varheap::IsChained(key.values[i].str_val.size())) {
            std::size_t cut = kLongKeyShown;
            // Never inside a UTF-8 character.
            while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
            text.resize(cut);
            text += "... (" + std::to_string(key.values[i].str_val.size()) + " bytes)";
        }
        values += text;
    }
    return "unique index '" + ix.name + "' on (" + columns + "): (" + values + ")";
}

Status UniqueViolation(const catalog::TableAccess& access,
                       const catalog::TableAccess::IndexRef& ix, const UniqueKey& key,
                       std::uint64_t holder, std::uint32_t byte) {
    return Status::AlreadyExists(UniqueKeyText(access, ix, key) +
                                 " is already held by tuple key " + std::to_string(holder) +
                                 " (byte " + std::to_string(byte) + ")");
}

std::uint64_t IndexReads(const catalog::TableAccess::IndexRef& ix) {
    std::uint64_t reads = 0;
    for (const std::uint16_t col : ix.keys()) reads |= ColumnMaskOf(col);
    for (const std::uint16_t col : ix.covered()) reads |= ColumnMaskOf(col);
    return reads;
}

Status MaintainIndexes(catalog::Catalog& catalog, storage::PageStore& store,
                       const catalog::TableAccess& access,
                       std::span<const parser::AstValue> values, std::uint16_t first_col_pos,
                       std::span<const std::byte> row, std::uint64_t tuple_key,
                       std::span<const parser::AstValue> previous,
                       const IndexWriteLog* log, std::uint64_t rowid, bool* appended,
                       std::uint64_t assigned) {
    // The one test a relation with no index pays.
    if (access.indexes.empty()) return Status::OK();

    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        if (!previous.empty() && (IndexReads(ix) & assigned) == 0) continue;
        // With a log the root rides in the split's record
        // (`IndexWrite::new_root`); without one it is published inside.
        auto moved = AppendIndexEntry(store, access, ix, values, first_col_pos, row, tuple_key,
                                      previous, log, &catalog, rowid, appended);
        if (!moved.ok()) return moved.status();
    }
    return Status::OK();
}

}  // namespace kds::exec
