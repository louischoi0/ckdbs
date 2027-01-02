#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <string>
#include <utility>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/storage/heap/rowid.hpp"
#include "kds/storage/keystone.hpp"

namespace kds::exec {
// An expression or predicate Cabin's compiled key function
// (`exec/cabin_expr.hpp`), held by `TableAccess::ExprCabinRef`.
struct CompiledCabinExpr;
}  // namespace kds::exec

// In-memory schema, built from the sys.columns rows for a given rel_id,
// plus the per-relation access handles the cache hands out.

namespace kds::catalog {

// The positions of an embedded primary key's columns, in key order
// (DR-S3e): at most `kMaxEmbeddedKeyColumns`, each below 256, which is what
// the `sys.tables` row holds of them.
//
// **Nine bytes, inline**: with the slot count and the key form it is the 16
// bytes a `Schema` has after its vector, `static_assert`ed below.
class EmbeddedKeyColumns {
public:
    bool empty() const noexcept { return count_ == 0; }
    std::size_t size() const noexcept { return count_; }
    std::uint16_t operator[](std::size_t i) const noexcept { return cols_[i]; }
    std::uint16_t front() const noexcept { return cols_[0]; }
    const std::uint8_t* begin() const noexcept { return cols_.data(); }
    const std::uint8_t* end() const noexcept { return cols_.data() + count_; }
    bool contains(std::uint16_t pos) const noexcept {
        for (const std::uint8_t col : *this) {
            if (col == pos) return true;
        }
        return false;
    }
    // False, and nothing added, where the key is full or `pos` is not a
    // position this can hold: such a key does not embed.
    bool push_back(std::uint16_t pos) noexcept {
        if (count_ == cols_.size() || pos == 0 || pos > 0xFF) return false;
        cols_[count_++] = static_cast<std::uint8_t>(pos);
        return true;
    }

private:
    std::array<std::uint8_t, kMaxEmbeddedKeyColumns> cols_{};
    std::uint8_t count_ = 0;
};

struct Schema {
    // Every physical column in `pos` order, a dropped one included: the
    // vector index is the position every index, foreign key, Cabin,
    // Transition and assertion stores (BW-R6).
    std::vector<SysColumnRow> columns;

    // The relation's reserved 16-byte slots, from its `sys.tables` row
    // (BW-R2). Part of the schema because the row size is derived from the
    // schema alone (RowLayout below).
    std::uint16_t spare_slots = 0;

    // **The embedded primary key** (DR-S3e, `exec/embedded_key.hpp`): the
    // positions of the key's columns, in key order, where the relation's
    // Keystone id is the code of its key - a btree with a hidden Keystone
    // and no index for the key. Empty for every other relation. From the
    // `sys.tables` row, fixed at `CREATE TABLE` (DR-R12). Each column's
    // bound is its own (`SysColumnRow::key_bits`).
    EmbeddedKeyColumns embedded_key;

    // How the relation's Keystone id is chosen (`SysTableRow::key_form`):
    // `kKeyFormEmbedded` exactly where `embedded_key` is not empty,
    // `kKeyFormIssued` for every other relation.
    std::uint8_t key_form = kKeyFormIssued;

    // A hidden Keystone (DN-D3; BZ-R1 before it): column 0 is the engine's
    // own `int64`, no statement names it but by `keyidentity`, and the
    // declared columns start at position 1. A relation whose declared
    // primary key is not a single `int64` first column has one - a heap
    // since DN, a btree since DR-S3d - and so has a heap with no declared
    // key; a relation whose key is that column, and a btree with no
    // declared key, has none. Whether a relation is a heap is its storage's
    // fact, `TableAccess::clustered_type`, not this one.
    bool hidden_keystone() const noexcept {
        return !columns.empty() && columns.front().hidden();
    }

    // The live column whose name equals `name` ignoring case
    // (`ColumnNamesCollide`), or nullptr when there is none; a dropped
    // column has no name a statement can reach (BW-R6), nor has a hidden
    // Keystone (BZ-R3) but by `keyidentity`, which names column 0 - the
    // Keystone - on every relation (DN-D6, `IsKeyIdentity`). The one resolver of
    // a column name a statement writes - a read, a SET target, an INSERT
    // column list, DROP and RENAME COLUMN's old name, and the column CREATE
    // INDEX, CABIN, ASSERTION or TRANSITION names, a stored assertion canon
    // re-parsed at mount included (raft-marks-2026-10-15.md section 1). Two
    // or more matches - which only a relation created before names were
    // unique ignoring case can hold - are refused as ambiguous
    // (InvalidArgument at `byte_offset`, naming each match), never resolved
    // to the first.
    StatusOr<const SysColumnRow*> FindColumn(std::string_view name,
                                             std::uint32_t byte_offset) const;
};

// A heap's tuple key column (BZ-R1 of
// `instructions/v3.4.0/workorder-bz-heap-hidden-key.md`): position 0,
// `int64 NOT NULL`, flagged hidden, named `kHiddenTupleKeyName` - `$` and an
// identifier lex as a parameter, which every statement refuses, so no
// statement spells it and no declared column can collide with it.
inline constexpr std::string_view kHiddenTupleKeyName = "$tuple_key";
SysColumnRow HiddenTupleKeyColumn();

// ---- Which primary keys embed (DR-S3e, DR-Q7 (a) as revised) ----------------
//
// The bits `col` takes in an embedded key's code (`exec/embedded_key.hpp`):
// its bound where it has one (`key_bits`), else its type's whole width -
// `int8` and `bool` 8, `int16` 16, `int32` and `date` 32. nullopt for a type
// that never embeds, an `int64` with no bound among them, and for a bound
// the type cannot have (`MaxKeyBoundBits`). A `char(N)` does not embed: its
// comparison against its code was not read, so such a key is a heap's.
inline constexpr std::uint32_t kEmbeddedKeyMaxBits = kKeystoneIdBits;
std::optional<std::uint32_t> EmbeddedKeyColumnBits(const SysColumnRow& col);

// The most bits a key column of `type_val` may be bounded to: the type's
// count of non-negative bits, and the whole id for a 64-bit one. nullopt for
// a type that takes no bound: every one but the integers.
std::optional<std::uint32_t> MaxKeyBoundBits(std::uint32_t type_val);

// Whether a primary key over `key_cols`, in key order, embeds: at most
// `kMaxEmbeddedKeyColumns` columns - what the `sys.tables` row can name -
// every one of an embeddable type, and at most `kEmbeddedKeyMaxBits`
// together. Decided once, at `CREATE TABLE`, from the declaration alone
// (DR-R12), and asked again of every row the catalog loads.
bool KeyEmbeds(std::span<const SysColumnRow> key_cols);

// The name of the unique index `CREATE TABLE` builds for a declared primary
// key that is not the Keystone (DN-Q22): a parameter's spelling, which no
// statement can write as an index name, so the index is created, dropped
// and found only as the relation's key (`TableAccess::PrimaryKeyColumns`).
std::string PrimaryKeyIndexName(Oid table_oid);

// **The reserved word that reads a relation's Keystone** (DN-D6, DN-R5,
// DN-Q1 (a)): column 0 on every relation, hidden or declared. No relation,
// column, index, namespace or alias is declared with it (the parser's
// `RefuseReservedName`); every column reference resolves it.
inline constexpr std::string_view kKeyIdentityName = "keyidentity";
bool IsKeyIdentity(std::string_view name) noexcept;

// The one rule deciding whether two column names are the same name:
// equal ignoring ASCII case. A relation's live column names are unique
// under it (CREATE TABLE, ADD COLUMN and RENAME COLUMN refuse a twin), and
// every statement resolves a written column name under it (`FindColumn`).
bool ColumnNamesCollide(std::string_view a, std::string_view b) noexcept;

// Refuses a schema two of whose live columns' names collide - the catalog
// door's own defense of CREATE TABLE's check (InvalidArgument; the
// dispatcher's check, which runs first, carries the byte).
Status CheckColumnNamesUnique(const Schema& schema);

// One reserved column slot's width (BW-R2, D-a): the narrowest tagged cell
// (`storage::CheckInlineCellWidth`'s floor), so `varchar(16)` fits one and
// so does every fixed-width type but a wide `char`.
inline constexpr std::uint32_t kColumnSlotWidth = 16;

// `CREATE TABLE ... SPARE n`'s ceiling (BW-R1): 64, chosen to keep every
// slot inside a 64-bit column mask that CI deleted; nothing depends on it.
inline constexpr std::uint16_t kMaxSpareSlots = 64;

// True for the integer types a Keystone id can be declared as. Float,
// decimal, bool, char and varchar are not among them: none can represent a
// Keystone id, and a tuple key that cannot hold its own value is a table no row can
// be written to.
bool IsIntegerTypeVal(std::uint32_t type_val) noexcept;

// Rejects a schema that cannot carry a Keystone word: no columns at all,
// or a first column whose declared type is not an integer one. Every
// relation's first column is its system-generated tuple key
// (heap-and-tuple.md section 4), so this is a property of the schema
// itself, checked at CREATE TABLE rather than at the first INSERT.
Status CheckKeystoneColumn(const Schema& schema);

// Refuses a column whose declared type this build cannot yet complete.
//
// Separate from CheckKeystoneColumn because it asks a different question:
// that one is about the *relation's* shape (invariant 11), this one about
// whether each column's type is finished. `RowLayout::ColumnWidth` answers
// "how wide", which a type can have before it has an encoding - and a
// column that is sized but not encodable is a column no INSERT can fill.
//
// Checked at CREATE TABLE only. A relation already on disk was accepted by
// the build that created it.
Status CheckDeclarableColumnTypes(const Schema& schema);

// Whether this build reads the vector column's `len` (`IsVectorLen`): a bit it
// does not know may say the value is stored some other way.
Status CheckVectorLen(const SysColumnRow& col);

// A column with no null bit - every `NOT NULL` column, which is every
// column of a relation that declared nothing (null.md §2.2).
inline constexpr std::uint16_t kNoNullBit = 0xFFFF;

// ---- RowLayout -----------------------------------------------------------
//
// The per-relation row-size constant and its column offsets - invariant 13
// made computable (docs/spec/heap-and-tuple.md section 3.3,
// docs/rules/rule-fixed-length-tuple.md section 2).
//
// **Every tuple is fixed-length.** A relation's tuple layout is a sequence
// of fixed-size cells at offsets computable from the schema *alone*, so the
// row size is a property of the relation, never of the values in a row. A
// RowLayout is that property, computed once when the relation is opened and
// carried on its TableAccess.
//
// It lives here, beside CheckKeystoneColumn(), because it is derived from
// the schema and nothing else. The row codec consumes it; it does not own
// it. That is also what keeps a second, disagreeing copy of "how wide is
// this row" from being computed on an execute path.
//
// One of Build()'s refusals is a relation whose rows can never be written,
// refused at CREATE TABLE rather than at the first INSERT:
//
//   - **A row wider than a heap page can hold**
//     (heap::kMaxTuplePayloadSize).
//
// Concurrency: a plain value, built on the catalog path under whatever
// discipline the caller already has, then read-only for the life of the
// TableAccess holding it.
struct RowLayout {
    // The schema constant. Every payload this relation's codec produces is
    // exactly this many bytes, and a stored tuple whose length disagrees is
    // Corruption, never interpreted (invariant 13's "checked redundancy").
    // Includes `null_bitmap_bytes`, which is 0 for an all-NOT NULL schema -
    // the property that makes this feature free for every relation that
    // never asks for it (null.md §2.2's no-migration argument).
    std::uint32_t row_size = 0;

    // Byte offset of each column within the payload, one per schema column
    // and positionally aligned with Schema::columns. offsets[0] is always 0:
    // the Keystone word leads every tuple. **Unchanged by the null bitmap**,
    // which is appended after the last column (null.md §2.1).
    std::vector<std::uint32_t> offsets;

    // One past each column's last byte: `offsets[i] + ColumnWidth`, aligned
    // with `offsets`. A cell is exactly its column's width, never "up to the
    // next offset": with slots (BW-R2) the last declared column is followed
    // by the slot region and a slot column by vacant slots, and a char or
    // tagged cell sized by its span would take those bytes as its own.
    std::vector<std::uint32_t> cell_ends;

    // The null-bit index of each column, positionally aligned with
    // Schema::columns; kNoNullBit for a NOT NULL column. Bit i lives in
    // bitmap byte i/8 at bit i%8 from the least significant end - explicit
    // shift/mask per invariant 6, in the two helpers below and nowhere
    // else. Derived in Build() from the schema alone, so no execute path
    // ever computes a second, disagreeing notion of "which bit is mine".
    std::vector<std::uint16_t> null_bits;

    // ceil(nullable columns / 8); 0 when none is nullable. The bitmap sits
    // at `row_size - null_bitmap_bytes`, zero-filled meaning all-present -
    // which is exactly what a row written before this feature means.
    std::uint32_t null_bitmap_bytes = 0;

    // The null bits of the slots no column holds yet, `[begin, end)`
    // (BW-R3). Slots are taken lowest first and a dropped column keeps its
    // slot, so the vacant ones are always the suffix. `EncodeRow` sets these
    // bits in every row it builds, so a column a later `ADD` places in one
    // reads NULL in every row that predates it. **`[quiet-wrong]`**: without
    // them a vacant slot's zero bytes would read as a present 0. A dropped
    // column's slot is not in this range; `EncodeRow` sets its bit by the
    // column (CD-S1).
    std::uint16_t vacant_slot_bit_begin = 0;
    std::uint16_t vacant_slot_bit_end = 0;

    // The columns a statement can see, the tuple key included: every column but a
    // dropped one (BW-R6). Positional `VALUES` count these.
    std::uint32_t live_columns = 0;

    // Whether any column is dropped - the codec's gate, as
    // `null_bitmap_bytes` is the bitmap's: a relation with no dropped column
    // asks no column whether it is. A dropped column's cell is written zero
    // with its null bit set where it has one (CD-S1), and never interpreted -
    // its bytes may be a NOT NULL varchar's zero `kNull` tag, which a decode
    // would otherwise refuse.
    bool has_dropped() const noexcept { return live_columns != offsets.size(); }

    // The slots a column holds, a dropped one's included (BW-R2).
    std::uint16_t slots_held = 0;

    // Whether the relation's column set has changed since `CREATE TABLE` - a
    // column added or dropped. **`[quiet-wrong]`** (BW-Q9): on such a
    // relation a positional row carries every live column, the tuple key `NULL` to
    // have it issued, because after an `ADD` the short form's length is that
    // of a row written for the old columns with its key named, and admitting
    // it would shift every value one column over. A `DROP` leaves a case no
    // length catches (BW-Q11, `known-gaps.md`).
    bool column_set_changed() const noexcept { return has_dropped() || slots_held != 0; }

    // The instance-pinned kds.inline_cell_width this layout was built for.
    // Carried so the codec never has to be told twice.
    std::uint32_t inline_cell_width = 0;

    // Computes the layout for `schema` under `inline_cell_width`.
    //
    // Fails with InvalidArgument for whatever CheckKeystoneColumn() rejects
    // or an out-of-range width or an unrecognized type, and with Unsupported
    // for a row wider than a heap page (see above).
    static StatusOr<RowLayout> Build(const Schema& schema, std::uint32_t inline_cell_width);

    // Width of one column's cell under `inline_cell_width`. Fails with
    // InvalidArgument for an unrecognized type. Exposed because the row codec checks
    // against it per column, which is what keeps a codec change from
    // silently disagreeing with the layout it is writing into.
    static StatusOr<std::uint32_t> ColumnWidth(const SysColumnRow& col,
                                                std::uint32_t inline_cell_width);
};

// The bitmap is the sole authority on nullness (null.md §3), and these
// four are its only reader and writers - explicit shift and mask, invariant
// 6, with the byte's address computed in exactly one place. `payload` is
// the whole tuple payload of exactly `layout.row_size` bytes; a column with
// kNoNullBit is never NULL by construction, and callers of SetNullBit
// branch on `null_bits[col] != kNoNullBit` before calling - the same field
// the helper reads, so writer and layout cannot disagree.
inline std::size_t NullByteOf(const RowLayout& layout, std::uint16_t bit) noexcept {
    return layout.row_size - layout.null_bitmap_bytes + bit / 8;
}

// **Which columns hold which positions** (CD-OI-5 (a)): FNV-1a over each
// `sys.columns` row's (pos, oid, generation, flags), the clean flag left
// out - a clean moves no value - and its type, width and name. A KWP load
// compares it at every chunk. A reusing ADD keeps the row's oid and moves
// its generation, which separates the column that holds a slot now from the
// one dropped out of it; a rollback moves the generation back, so a second
// reuse after a rolled-back one can repeat it, and only a same-named
// same-typed column - the same column to the load - is then admitted.
inline std::uint64_t ColumnSetDigest(const Schema& schema) noexcept {
    std::uint64_t h = 14695981039346656037ull;  // FNV-1a 64 offset basis
    const auto mix = [&h](std::uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            h ^= (v >> (8 * i)) & 0xFF;
            h *= 1099511628211ull;  // FNV-1a 64 prime
        }
    };
    for (const SysColumnRow& c : schema.columns) {
        mix(c.pos);
        mix(c.oid);
        mix(c.generation);
        mix(c.flags & ~SysColumnRow::kColumnSlotClean);
        mix(c.type_val);
        mix(c.len);
        for (const char ch : NameView(c.name)) mix(static_cast<unsigned char>(ch));
    }
    return h;
}

inline bool NullBitIsSet(std::span<const std::byte> payload, const RowLayout& layout,
                         std::size_t col) noexcept {
    const std::uint16_t bit = layout.null_bits[col];
    if (bit == kNoNullBit) return false;
    return (std::to_integer<std::uint8_t>(payload[NullByteOf(layout, bit)]) >> (bit % 8)) & 1u;
}

inline void SetNullBit(std::span<std::byte> payload, const RowLayout& layout,
                       std::size_t col) noexcept {
    const std::uint16_t bit = layout.null_bits[col];
    payload[NullByteOf(layout, bit)] |= std::byte{static_cast<unsigned char>(1u << (bit % 8))};
}

// The bit cleared, for a column re-encoded inside a copied row
// (`exec::EncodeAssigned`, BN-R3 of `workorder-bn-opt-read-update-path.md`);
// a column with kNoNullBit has none to clear.
inline void ClearNullBit(std::span<std::byte> payload, const RowLayout& layout,
                         std::size_t col) noexcept {
    const std::uint16_t bit = layout.null_bits[col];
    if (bit == kNoNullBit) return;
    payload[NullByteOf(layout, bit)] &= ~std::byte{static_cast<unsigned char>(1u << (bit % 8))};
}

// Every vacant slot's bit set (BW-R3): a slot no column holds is NULL in
// every row, so the column a later `ADD COLUMN` places there reads NULL in
// the rows that predate it. `EncodeRow` calls it on every row it builds;
// `EncodeAssigned` copies the bits with the before-image.
inline void SetVacantSlotBits(std::span<std::byte> payload, const RowLayout& layout) noexcept {
    for (std::uint16_t bit = layout.vacant_slot_bit_begin; bit < layout.vacant_slot_bit_end;
         ++bit) {
        payload[NullByteOf(layout, bit)] |= std::byte{static_cast<unsigned char>(1u << (bit % 8))};
    }
}

// True if any column of `schema` can produce a spilled value - i.e. any
// column occupies a tagged cell. Decides whether CREATE TABLE allocates the
// relation a var-heap chain at all, so a relation of plain integers costs
// no var-heap page.
bool SchemaCanSpill(const Schema& schema) noexcept;

// One end of a foreign key, as the relation at the *other* end holds it
// (docs/spec/foreign-keys.md §1). Which end `rel_oid` names depends on
// which list it is in - the parent in `fkeys_out`, the child in `fkeys_in`
// - because a relation reading its own list already knows which side it is
// on, and a field saying so again is a field that can disagree.
struct ForeignKeyRef {
    std::uint64_t fk_id = 0;
    Oid rel_oid = 0;
    std::uint16_t column_no = 0;
    std::uint16_t flags = 0;
};

// A `Schema` is its columns, its slot count, its embedded key and its key
// form. Eight key columns cost it 8 bytes (KEY-AB-001-S0 census §1.4).
static_assert(sizeof(Schema) == sizeof(std::vector<SysColumnRow>) + 16,
              "Schema grew: every TableAccess field after it moves");

// One Transition on a relation, parsed from its `sys.transitions` row
// (`exec/transition.hpp` builds it, BV-S2). Every state is held as its
// **state key**: a string column's value as its bytes, an integer column's
// as its decimal spelling - one canonical spelling per value, so a check is
// a comparison of two strings whatever the column's type.
struct TransitionRef {
    std::uint64_t id = 0;
    std::string name;
    std::uint16_t column_no = 0;
    std::vector<std::string> initial;
    std::vector<std::pair<std::string, std::string>> edges;
    // Absent `ON DELETE FROM`: every delete is allowed (CN-4 T10).
    bool delete_declared = false;
    std::vector<std::string> deletable;
};

struct TableAccess {
    Oid oid;
    Schema schema;
    PageId desc_page_id;
    ClusteredType clustered_type;
    // A heap of data pages addressed by rowid (DN), not a clustered tree.
    bool heap() const noexcept { return clustered_type == ClusteredType::kHeap; }

    // A heap's rows as this core last located them (`heap::RowidHints`), made
    // at the first one and gone with this entry. **A hint alone**: the row's
    // page answers whether it holds the key, so it needs no invalidation. The
    // catalog memo is one core's, and so is this.
    mutable std::shared_ptr<heap::RowidHints> rowid_hints;

    // Root of this relation's var-heap chain, or kInvalidPageId when the
    // schema has nothing that could spill. Cacheable for the reason
    // rows.hpp gives: it is fixed at CREATE TABLE and the chain grows
    // through the pages' own links, never by moving the root.
    PageId varheap_page_id = kInvalidPageId;

    // **No `owner_core`** (AT-S9, D17): nothing reads a relation's core,
    // because every read and write runs where its session is and every page
    // is every core's to fault.

    // The relation's anchor page - rows.hpp owns what it is and the
    // system-relation sentinel. Cacheable for varheap_page_id's reason
    // exactly: fixed at CREATE TABLE, and the page's *contents* move so
    // this fact never does. PW2-2 is what starts reading it.
    PageId anchor_page_id = kInvalidPageId;

    // The relation's fixed row size and column offsets (row_layout.hpp),
    // computed once when the entry is filled. It belongs here for the same
    // reason the schema does and by the same test the rest of this struct
    // passes: it is a function of the schema and the instance-pinned
    // inline_cell_width, neither of which can change without DDL.
    RowLayout layout;

    // ---- Cabins on this relation (docs/spec/cabin.md) -------------------
    //
    // Which columns carry a Cabin, and which Cabin each is. Both are DDL
    // facts - `CREATE CABIN` and `DROP CABIN` bump the catalog version -
    // so they pass this struct's admission test, and they are here rather
    // than probed per step because the compiler asks "is this column
    // cabined" once per equality per compile.
    //
    // It is deliberately a **positive** fact. Asking the catalog per step
    // would mean caching an *absence* for the common case, which
    // catalog_cache.hpp forbids outright; the list says which columns do
    // have one and says nothing about the rest.
    //
    // `cabin_columns` holds the `col_pos` of every column Cabin, ascending,
    // at any position. Never 0: the tuple key's Cabin is the clustered tree
    // itself (spec section 2), so CreateCabin() refuses column 0. **Every
    // position, not a bit per position**: the write hook witnesses exactly
    // this list, and both readers - the compiled probe and the foreign-key
    // reverse check - serve whatever `CabinOn` names, so a Cabin left out of
    // it would be served while never witnessed.
    std::vector<std::uint16_t> cabin_columns;

    // One per schema column, positionally aligned with `schema.columns`;
    // `id == 0` - never a real cabin_id - for a column with no Cabin.
    // Parallel to `cabin_columns` rather than folded into it because the
    // write hook walks the cabined positions, while a reader needs the id
    // (to find the entry sets) and the origin (to know whether the Cabin was *declared*,
    // which is what decides n=1 versus n=2).
    struct CabinRef {
        std::uint64_t id = 0;
        std::uint8_t origin = kCabinOriginUnset;
    };
    std::vector<CabinRef> cabin_ids;

    // The Cabin on `col_pos`, or a zeroed ref. One accessor, so no caller
    // re-derives the relationship between the list and the vector.
    CabinRef CabinOn(std::uint16_t col_pos) const noexcept {
        return col_pos < cabin_ids.size() ? cabin_ids[col_pos] : CabinRef{};
    }

    // The relation's **expression and predicate** Cabins (AQ-R3): a list
    // beside the column map, which keeps the column shape's path byte for
    // byte. Each carries its compiled key function `F`, filled by the
    // declaration loader from `sys.cabin_exprs` - `exec/`'s, which is why
    // `F` is a pointer to a type this layer only names. A relation with
    // none pays one `empty()` test on the write path.
    struct ExprCabinRef {
        std::uint64_t id = 0;
        std::uint8_t origin = kCabinOriginUnset;
        std::uint8_t shape = kCabinShapeUnset;
        std::uint64_t expr_id = 0;
        std::shared_ptr<const exec::CompiledCabinExpr> f;
        // The extension whose function keys this Cabin when the instance
        // cannot resolve it (FP-R7, FP-Q8): `f` is then null and **the
        // relation takes no write** (`CheckWriteAdmission`), since a write
        // that did not evaluate the key would leave the set missing a row.
        // Empty otherwise.
        std::string blocked_by;
    };
    std::vector<ExprCabinRef> expr_cabins;

    // ---- Foreign keys at both ends (docs/spec/foreign-keys.md §1) -------
    //
    // `fkeys_out` is this relation as the **child**: each entry names the
    // parent it references and the local column holding the reference. The
    // forward check (§2) reads it when a row is inserted or an fk column is
    // updated.
    //
    // `fkeys_in` is this relation as the **parent**: each entry names a
    // child that references it and that child's column. The reverse check
    // (§3) reads it when a row is deleted.
    //
    // Both are DDL facts by the same test the rest of this struct passes -
    // a foreign key is declared at CREATE TABLE and there is no ALTER - so
    // they are cached here and dropped by the same BumpVersion() that drops
    // everything else. Note the direction that makes the bump necessary
    // rather than tidy: creating a *child* changes the **parent's**
    // `fkeys_in`, so an FK-creating DDL stales an entry for a relation it
    // does not name.
    //
    // Neither is consulted per tuple. A write path reads the list once and
    // then works from what it compiled, exactly as §1 requires.
    std::vector<ForeignKeyRef> fkeys_out;
    std::vector<ForeignKeyRef> fkeys_in;

    // ---- Transitions on this relation (BV-S2) ---------------------------
    //
    // At most one per column (CN-4 T6). A DDL fact by the foreign key's
    // test, cached here and dropped by the schema word. **The fence is the
    // memo** (BV-R4): `CREATE TRANSITION` writes its row under the relation
    // `X` and moves the word before release, so a writer's first relation
    // intention (`MemoIsCurrent`) re-runs a statement compiled against an
    // entry without it. Filled by the catalog's transition loader; a fill
    // that cannot read sys.transitions fails, as one that cannot read
    // sys.fkeys does - a constraint the write path cannot see does not run.
    std::vector<TransitionRef> transitions;

    // The Transition on `col_pos`, or nullptr.
    const TransitionRef* TransitionOn(std::uint16_t col_pos) const noexcept {
        for (const TransitionRef& t : transitions) {
            if (t.column_no == col_pos) return &t;
        }
        return nullptr;
    }

    // The foreign key on `col_pos`, or nullptr. Linear over a list whose
    // length is the number of references a relation declares - single
    // digits - so no index is built for it.
    const ForeignKeyRef* ForeignKeyOn(std::uint16_t col_pos) const noexcept {
        for (const ForeignKeyRef& fk : fkeys_out) {
            if (fk.column_no == col_pos) return &fk;
        }
        return nullptr;
    }

    // ---- Secondary indexes on this relation (docs/spec/index.md) --------
    //
    // One entry per index, everything a compiler or a write hook needs to
    // reach the tree without going back to sys.indexes.
    //
    // **This is the one field on this struct that can move without DDL, and
    // the exception is deliberate rather than overlooked.** A root split
    // during an ordinary INSERT republishes `root_page_id` through
    // `Catalog::AdoptRoot()`, which writes the anchor and updates this field
    // **in place** (PW2-4), so the running statement's `const TableAccess*`
    // survives - the same one-field/one-owner license as the other in-place
    // updates (catalog_cache.hpp). What remains is that `root_page_id` read
    // before an index insert that grows a level is behind afterwards, which
    // is why `InsertInner` does its relink last and uses only plain ids
    // after it, and why the index write hook must do the same. `desc_page_id` has exactly the same property for a
    // clustered btree and takes the same treatment. The alternative - not
    // caching the root - costs a sys.indexes scan per statement, which is
    // what this whole struct exists to avoid.
    struct IndexRef {
        Oid index_oid = 0;
        PageId root_page_id = kInvalidPageId;
        // The index's schema constants: `key_width` is the key columns'
        // `exec::EncodeIndexKeyColumn` encodings end to end, `entry_width`
        // the whole leaf entry.
        std::uint16_t key_width = 0;
        std::uint16_t entry_width = 0;
        std::uint8_t nkeys = 0;
        std::uint8_t ncovered = 0;
        // `kIndexFlagUnique`: every write that moves a key is checked (BX).
        bool unique = false;
        // `kIndexFlagBuilding`: an online build has not finished (CI). Every
        // write maintains it; no path that chooses an index for a read may
        // choose it, because its entries are not yet complete.
        bool building = false;
        // `kIndexFlagKeystone`: the heap's Keystone index (DN-Q2 (a)).
        bool keystone = false;
        // Every entry carries the row's rowid after its tuple key
        // (`index::IndexLayout::rowid_width`): an index of a `kHeap`
        // relation (DN, IX1).
        bool rowid = false;
        // For a unique index's refusal, which names it.
        std::string name;
        // In **declared index order**, which is the order the key encoding
        // concatenates them in - part of the format, not a presentation
        // choice.
        std::array<std::uint16_t, kMaxIndexKeyColumns> key_cols{};
        std::array<std::uint16_t, kMaxIndexCoveredColumns> covered_cols{};

        std::span<const std::uint16_t> keys() const noexcept {
            return std::span<const std::uint16_t>(key_cols.data(), nkeys);
        }
        std::span<const std::uint16_t> covered() const noexcept {
            return std::span<const std::uint16_t>(covered_cols.data(), ncovered);
        }
        // The only column an equality can enter this index by.
        std::uint16_t leading_column() const noexcept { return key_cols[0]; }
    };

    // **Sorted by `index_oid`**, which is creation order. That is not
    // tidiness: spec §9 breaks a tie between two equally-usable indexes by
    // lowest oid, and a plan that depended on scan order would compile the
    // same statement differently as rows moved on the catalog page - which
    // is exactly what a recorded `pattern_id` must not do.
    std::vector<IndexRef> indexes;

    // The index an equality on `col_pos` may enter, or nullptr. The
    // lowest-oid one when several qualify, matching §9's tie-break.
    //
    // **Leading** key column only, the distinction `Catalog::
    // FindIndexOnColumn` makes for the same reason: an index on `(a, b)`
    // cannot serve an equality on `b`. A building index (CI) is not one an
    // equality may enter.
    //
    // Linear over a list whose length is the number of indexes a relation
    // declares - single digits - so nothing is built for it. A caller that
    // needs the *longest matching prefix* rather than any match walks
    // `indexes` itself; this answers the one-column question.
    const IndexRef* IndexOn(std::uint16_t col_pos) const noexcept {
        for (const IndexRef& ix : indexes) {
            if (!ix.building && ix.nkeys > 0 && ix.leading_column() == col_pos) return &ix;
        }
        return nullptr;
    }

    // **The relation's primary key, as column positions in key order**
    // (DR-Q24): the first column where it is the Keystone - a relation's
    // `int64` first column - else the embedded key's columns
    // (`Schema::embedded_key`), else the key columns of the unique index
    // `CREATE TABLE` built for a declared key (`PrimaryKeyIndexName`), and
    // empty where the Keystone is hidden and no key was declared. The catalog stores a primary key nowhere else: it
    // is that index, found by the name no statement can write.
    std::vector<std::uint16_t> PrimaryKeyColumns() const;

    // Which fill of a catalog's cache this entry is
    // (`CatalogCache::PutTableAccess`): never 0 there and never used twice in
    // a process. An entry's schema is not written after its fill - only a
    // root page moves in place - so one number is one schema, whatever moved
    // the schema word or this core's catalog version in between. 0 is an
    // entry no cache filled.
    std::uint64_t fill = 0;
};

// A pattern as the cache holds it (docs/spec/waystone-concpets.md section 4):
// everything about a `sys.patterns` row that DDL alone can change.
//
// **The omissions are the point.** `use_count` and `last_seen` are not
// here, and neither may ever be added: they are heat, which moved on every
// execution until BL-S4's ruling 1 retired its writer (rows.hpp), and a
// fact that moves without DDL would be stale in a cache the moment it was
// taken, with no invalidation that could fix it. This is exactly why
// TableAccess carries no `next_id` (catalog_cache.hpp), and for exactly
// the same reason - a fact that moves without DDL is not a
// cacheable fact. A caller that wants heat reads the row from the page
// through Catalog::GetSysPatternRow().
//
// What is here divides in three. The identity - `oid`, `fetch_id`,
// `fingerprint_version`, `stmt_class` - is written once, by the first
// `WAYSTONE ON`, and never changes. The location - `waystone_root`,
// `dir_depth` - and the policy - `flags` - move only through
// Catalog::SetPatternWaystone() and the mount's
// Catalog::RenewPatternDirectories(): the first moves the schema word and
// the second drops the cache, so no entry outlives a change to either
// (CF-S1b). All three pass this header's test: nothing here moves without
// an explicit DDL-shaped call.
struct PatternAccess {
    Oid oid = 0;
    std::uint64_t fetch_id = 0;
    // What the opted statement bound (DI-S3, `rows.hpp`): with `fetch_id`,
    // the entry's key.
    stats::StatementBinding binding;
    std::uint32_t fingerprint_version = 0;
    PageId waystone_root = kInvalidPageId;
    std::uint8_t stmt_class = 0;
    std::uint8_t dir_depth = 0;

    // The row's policy bits (rows.hpp), carried for inspection. Since
    // CF-S1c no engine path reads them: an entry exists only in the opted
    // map, which holds current-version rows with `kPatternWaystone` set, so
    // membership is the opt-in and the bit is always set here.
    std::uint16_t flags = 0;

    // Same rule as SysPatternRow's: depth is the authority, never the
    // root. Restated rather than shared because a caller holding a
    // PatternAccess has no row to pass to HasWaystoneDirectory().
    bool has_waystone_directory() const noexcept { return dir_depth >= 1; }
};

}  // namespace kds::catalog
