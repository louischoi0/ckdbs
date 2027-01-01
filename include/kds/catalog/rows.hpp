#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/oid.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/stats/statement_binding.hpp"

// Fixed-layout catalog rows. Each is inserted and read as a single heap
// tuple payload (kds::heap::PageView::InsertTuple()/ReadTuple()), so no
// further serialization layer is needed.
//
// Same field-wise-memcpy, no-reinterpret_cast, no-bitfields discipline as
// heap_page.hpp/keystone.hpp/superblock.hpp: each row has named offset
// constants pinned by offsetof static_asserts, and Encode()/Decode() copy
// one field at a time through those offsets rather than casting the
// buffer to the struct type. Unlike Keystone::Decode() (never fails, any
// bit pattern is valid), Row::Decode() here validates the input span is
// exactly kOnDiskSize bytes - the payload comes back from a heap tuple
// whose data_len is caller-supplied at read time, so a length mismatch is
// a real corruption signal worth catching rather than reading garbage.

namespace kds::catalog {

// ---- sys.objects ---------------------------------------------------------

struct SysObjectRow {
    Oid oid;
    Oid namespace_oid;
    Oid type_oid;
    // **Two meanings, one word** (BF-R2, superblock 21). On a live row it is
    // 0 - it was `rel_id`, written 0 for every table and read by nothing. On
    // a `kTypeDroppedTable` tombstone it is what the drop still owes: the
    // relation's anchor page and var-heap root, packed by `PackPendingRoots`
    // and written by the drop's retype, so a rollback restores 0 with the
    // rest of the row. A tombstone whose word is nonzero is a pending
    // reclaim; the reclaim overwrites it to 0 once its frees are durable
    // (BF-R7). Explicit shift and mask, never a bitfield (invariant 6).
    std::uint64_t pending_roots;
    Name name;

    static constexpr std::size_t kOidOffset = 0;
    static constexpr std::size_t kNamespaceOidOffset = 8;
    static constexpr std::size_t kTypeOidOffset = 16;
    static constexpr std::size_t kPendingRootsOffset = 24;
    static constexpr std::size_t kNameOffset = 32;
    static constexpr std::size_t kOnDiskSize = kNameOffset + kCatalogNameMax;

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysObjectRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysObjectRow, oid) == SysObjectRow::kOidOffset);
static_assert(offsetof(SysObjectRow, namespace_oid) == SysObjectRow::kNamespaceOidOffset);
static_assert(offsetof(SysObjectRow, type_oid) == SysObjectRow::kTypeOidOffset);
static_assert(offsetof(SysObjectRow, pending_roots) == SysObjectRow::kPendingRootsOffset);

// The roots a tombstone owes (BF-R2): the anchor in the high half, the
// var-heap root in the low. `kInvalidPageId` - no var-heap - is carried as
// itself, and an anchor is never 0 (a user page sits at or above 128), so a
// packed word is never the 0 that means "nothing owed".
struct PendingRoots {
    PageId anchor = kInvalidPageId;
    PageId varheap = kInvalidPageId;
};
inline constexpr std::uint64_t PackPendingRoots(PendingRoots roots) noexcept {
    return (static_cast<std::uint64_t>(roots.anchor) << 32) | roots.varheap;
}
inline constexpr PendingRoots UnpackPendingRoots(std::uint64_t word) noexcept {
    return PendingRoots{static_cast<PageId>(word >> 32),
                        static_cast<PageId>(word & 0xFFFF'FFFFull)};
}
static_assert(offsetof(SysObjectRow, name) == SysObjectRow::kNameOffset);

// ---- sys.tables -----------------------------------------------------------

// `SysTableRow::key_form`'s values, and how many columns an embedded key may
// have. Eight is also a unique index's cap (`kMaxIndexKeyColumns`), so no
// primary key has more.
//
// 2 was a btree's key kept in an index, its rows placed by a hash of it (DR);
// no relation is made with it since KEY-AB-001-S3 and none loads. Not reused.
inline constexpr std::uint8_t kKeyFormIssued = 0;
inline constexpr std::uint8_t kKeyFormEmbedded = 1;
inline constexpr std::size_t kMaxEmbeddedKeyColumns = 8;

struct SysTableRow {
    Oid oid;
    Oid namespace_oid;
    // **No `name`.** The relation's name is its `sys.objects` row's alone:
    // a copy here was written at CREATE TABLE and never rewritten, so a
    // `RENAME TO` left `sys.tables` on the old name. The embedded key took
    // 16 of the copy's 64 bytes at superblock 45; the 48 at
    // `kRetiredNameOffset` are written 0 and never read.
    PageId desc_page_id;
    ClusteredType clustered_type;

    // **How the relation's Keystone id is chosen** (DR-S3e, DR-R12; fixed at
    // `CREATE TABLE`): `kKeyFormIssued` - a row names its id or the engine
    // issues one, every relation's until superblock 41 - or
    // `kKeyFormEmbedded` - the id is the code of the row's primary key
    // columns (`exec/embedded_key.hpp`). The byte was the retired key-order
    // byte, written 0 since BD-R8's superblock 20, so every row from before
    // reads as `kKeyFormIssued`. `CheckKeyForm` refuses any other value.
    std::uint8_t key_form = kKeyFormIssued;

    // Next Keystone id this relation will issue. The relation's tuple key is
    // system-generated and autoincrement (heap-and-tuple.md section 4,
    // CLAUDE.md invariant 10), and the sequence has to be *persistent*
    // rather than derived: deriving it as max(id)+1 would reissue an id
    // after the highest tuple is deleted, and an id is the tuple's
    // identity, not a free slot to hand out twice. First id issued is 1,
    // keeping 0 free as "unset".
    std::uint64_t next_id;

    // Root of this relation's var-heap chain (storage/varheap.hpp), or
    // kInvalidPageId for a relation that has no spillable column.
    //
    // Allocated once, at CREATE TABLE, and never changed: the chain grows
    // by tail append through the pages' own links, so the *root* is fixed
    // by DDL. That is deliberate rather than incidental - a root that moved
    // would be a fact changing without DDL, which catalog_cache.hpp's rule
    // says may not be cached, and this one is cached on every TableAccess.
    PageId varheap_page_id;

    // The relation's anchor page (storage/anchor_page.hpp; PW2-1,
    // workplan-peer-writer.md §7a), or kInvalidPageId for a **system**
    // relation - a bootstrap table lives on a fixed catalog page whose
    // root never moves, so it carries no anchor and PW2-2 reads
    // kInvalidPageId as "desc_page_id is the root". Every user relation
    // gets one at CREATE TABLE, and the field never changes after: the
    // anchor is the page whose *contents* move so this row never has to.
    // The four bytes are a format-version event (superblock 14 -> 15;
    // Decode refuses any size but the exact one - the key-order byte's precedent).
    // Appended after the key-order byte because every offset below is a fixed
    // on-disk position.
    PageId anchor_page_id;

    // The relation's reserved 16-byte column slots (BW-R2 of
    // `instructions/v3.3.0/workorder-bw-instant-add-drop-column.md`):
    // `CREATE TABLE ... SPARE n` fixes `n`, and it never changes, so the
    // row size never does (invariant 13). `ALTER TABLE ADD COLUMN` places a
    // column in the lowest slot no column holds. 0 for a relation that
    // declared none, which lays out byte-identical to a relation from
    // before slots existed. Appended after the anchor (superblock 25).
    std::uint16_t spare_slots = 0;

    // **The embedded key's columns** (DR-S3e; eight since superblock 45):
    // where `key_form` is `kKeyFormEmbedded`, the positions of the primary
    // key's columns, in key order, one byte each, 0 past the last - position
    // 0 is the hidden Keystone, never a key column. All 0 for every other
    // relation. The four bytes at `kRetiredKeyColsOffset` held them until
    // superblock 45 and are written 0 and never read.
    std::array<std::uint8_t, kMaxEmbeddedKeyColumns> embedded_key_cols{};

    // **The bits each of those columns is bounded to** (KEY-AB-001-R2):
    // `BITS n`'s n, or 0 for a column declared without it, which takes its
    // type's whole width. Beside the positions, so one row says the whole
    // key and one check refuses it; in memory a byte of the column
    // (`SysColumnRow::key_bits`), which is what the encoder reads.
    std::array<std::uint8_t, kMaxEmbeddedKeyColumns> embedded_key_bits{};

    static constexpr std::size_t kOidOffset = 0;
    static constexpr std::size_t kNamespaceOidOffset = 8;
    static constexpr std::size_t kEmbeddedKeyColsOffset = 16;
    static constexpr std::size_t kEmbeddedKeyBitsOffset =
        kEmbeddedKeyColsOffset + kMaxEmbeddedKeyColumns;
    static constexpr std::size_t kRetiredNameOffset =
        kEmbeddedKeyBitsOffset + kMaxEmbeddedKeyColumns;
    static constexpr std::size_t kRetiredNameSize = 48;
    static constexpr std::size_t kDescPageIdOffset = kRetiredNameOffset + kRetiredNameSize;
    static constexpr std::size_t kClusteredTypeOffset = kDescPageIdOffset + sizeof(PageId);
    // uint64 rather than 8-byte-aligned: catalog rows are packed byte
    // streams read through memcpy, never overlaid on the buffer.
    static constexpr std::size_t kNextIdOffset = kClusteredTypeOffset + sizeof(std::uint8_t);
    static constexpr std::size_t kVarHeapPageIdOffset = kNextIdOffset + sizeof(std::uint64_t);
    static constexpr std::size_t kRetiredKeyColsOffset = kVarHeapPageIdOffset + sizeof(PageId);
    static constexpr std::size_t kKeyFormOffset = kRetiredKeyColsOffset + 4;
    static constexpr std::size_t kAnchorPageIdOffset = kKeyFormOffset + sizeof(std::uint8_t);
    static constexpr std::size_t kSpareSlotsOffset = kAnchorPageIdOffset + sizeof(PageId);
    static constexpr std::size_t kOnDiskSize = kSpareSlotsOffset + sizeof(std::uint16_t);

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysTableRow> Decode(std::span<const std::byte> bytes);

    // **A key form this build never writes is `Corruption`** (DR-R12): a
    // form it does not know, key columns without the form that carries
    // them, or a bound on no key column. Asked where a relation's row is loaded for use
    // (`Catalog::InitTableAccess`, `BuildSchemaFromColumns`), never in
    // `Decode`.
    Status CheckKeyForm() const;
};

// **The on-disk layout, pinned** (AT-S9, AT-R7). The row is a packed byte
// stream, not a mirror struct, so `offsetof` cannot check it; these do.
// They were absent, which is how the one place a layout mistake would show
// had nothing to show it. A change here is a format event.
static_assert(SysTableRow::kEmbeddedKeyColsOffset == 16);
static_assert(SysTableRow::kEmbeddedKeyBitsOffset == 24);
static_assert(SysTableRow::kRetiredNameOffset == 32, "what is left of the name copy");
static_assert(SysTableRow::kDescPageIdOffset == 80);
static_assert(SysTableRow::kClusteredTypeOffset == 84);
static_assert(SysTableRow::kNextIdOffset == 85);
static_assert(SysTableRow::kVarHeapPageIdOffset == 93);
static_assert(SysTableRow::kRetiredKeyColsOffset == 97, "where four key columns were");
static_assert(SysTableRow::kKeyFormOffset == 101, "where the key-order byte was");
static_assert(SysTableRow::kAnchorPageIdOffset == 102);
static_assert(SysTableRow::kSpareSlotsOffset == 106);
static_assert(SysTableRow::kOnDiskSize == 108);

static_assert(offsetof(SysTableRow, oid) == SysTableRow::kOidOffset);
static_assert(offsetof(SysTableRow, namespace_oid) == SysTableRow::kNamespaceOidOffset);
// No field from `desc_page_id` on gets an offsetof assert: the retired name
// has no member, the members are not in on-disk order (`key_form` sits where
// the struct had padding), and everything from `next_id`
// on sits behind the compiler's alignment padding, so its in-memory offset
// and its on-disk offset are different numbers by design. Encode/Decode
// address the buffer through the constants above, field by field, which is
// what makes that difference harmless - this file's discipline, stated at
// the top.

// The first id any relation issues. Zero stays reserved for "no id".
inline constexpr std::uint64_t kFirstRowId = 1;

// ---- sys.columns ----------------------------------------------------------

struct SysColumnRow {
    Oid oid;
    Oid rel_id;
    std::uint32_t pos;
    Name name;
    std::uint32_t type_val;

    // What `len` means depends on the type, and only two types read it.
    //
    //   `char`     the declared width, which is what it has always meant.
    //   `decimal`  the packed **(precision, scale)** pair - see
    //              `PackDecimalLen` below.
    //   anything else
    //              the type's width, stored and **never consulted**:
    //              `RowLayout::ColumnWidth` derives every other width from
    //              `type_val` alone.
    //
    // The decimal reading is an **overload of an existing field, chosen
    // over widening this row** (docs/spec/types.md TY9): `SysColumnRow` has
    // no spare byte, and `len` was dead weight for a decimal column.
    //
    // The price: `len` is not readable as "a width" without knowing the
    // type; `sys.columns` and `DESCRIBE` render the type instead.
    std::uint32_t len;

    // Defaulted true, which is D1's ratified semantics (`workplan-null.md`):
    // a column is NOT NULL unless declared otherwise - so a hand-built row
    // that never thinks about nullness means what every column meant before
    // the feature existed, instead of silently growing a bitmap. A member
    // default changes no layout and no offset; the static_asserts below
    // still hold.
    bool notnull = true;

    // Whether this column may carry a Cabin, and on whose initiative
    // (docs/spec/cabin.md). One of the kCabinPolicy* values below.
    //
    // **A schema property, not a Cabin's property.** A Cabin can be created
    // and dropped; the policy says what is *permitted* for this column and
    // outlives any particular Cabin on it - which is why it belongs here and
    // not on the `sys.cabins` row.
    std::uint8_t cabin_policy;

    // kColumnDropped / kColumnInSlot / kColumnHidden below (BW-R6, BW-R9 of
    // `workorder-bw-instant-add-drop-column.md`; BZ-R2 of
    // `workorder-bz-heap-hidden-key.md`). Explicit masks, never a bitfield
    // (invariant 6). 0 for every column `CREATE TABLE` declared and nothing
    // dropped.
    std::uint8_t flags = 0;

    // **In memory alone, and not this row's fact**: the bits an embedded
    // key's column is bounded to (`SysTableRow::embedded_key_bits`), put
    // here by the catalog's load because every reader of the bound holds the
    // column. 0 for a column with no bound and one outside the key. Never in
    // `len`: two columns are matched for a join by `len` whole. In padding,
    // so a `SysColumnRow` is the size it was.
    std::uint8_t key_bits = 0;

    // How many times an `ADD COLUMN` has taken this row's slot (CD-OI-5 (a),
    // `instructions/v3.4.0/workorder-cd-dropped-column-cleaning.md`): a
    // reuse keeps the row's oid and position, so only this tells the column
    // that holds the slot now from the one dropped out of it. 0 at creation.
    std::uint32_t generation = 0;

    // A dropped column: its row stays at its `pos`, so every stored position
    // stays valid, and its bytes stay in every tuple. Storage walks it; no
    // name, `SELECT *`, `DESCRIBE` or positional `VALUES` reaches it.
    bool dropped() const noexcept { return (flags & kColumnDropped) != 0; }
    // A column `ALTER TABLE ADD COLUMN` placed in one of the relation's
    // 16-byte slots, rather than one `CREATE TABLE` packed.
    bool in_slot() const noexcept { return (flags & kColumnInSlot) != 0; }
    // A heap's tuple key (BZ-R1): column 0, which the engine added and no
    // statement names. Unlike a dropped column it is read and written on
    // every row; only the surface leaves it out (BZ-R3).
    bool hidden() const noexcept { return (flags & kColumnHidden) != 0; }
    // What a user sees of the relation: no dropped and no hidden column.
    bool visible() const noexcept { return (flags & (kColumnDropped | kColumnHidden)) == 0; }
    // A dropped column whose cell `PURGE DROPPED COLUMNS` found clean in
    // every version any reader can reach, and whose spills it released
    // (CD-S3): zero, its null bit set where it has one. Never without
    // `kColumnDropped`.
    bool slot_clean() const noexcept { return (flags & kColumnSlotClean) != 0; }

    static constexpr std::uint8_t kColumnDropped = 0x01;
    static constexpr std::uint8_t kColumnInSlot = 0x02;
    static constexpr std::uint8_t kColumnHidden = 0x04;
    static constexpr std::uint8_t kColumnSlotClean = 0x08;

    static constexpr std::size_t kOidOffset = 0;
    static constexpr std::size_t kRelIdOffset = 8;
    static constexpr std::size_t kPosOffset = 16;
    static constexpr std::size_t kNameOffset = 20;
    static constexpr std::size_t kTypeValOffset = kNameOffset + kCatalogNameMax;
    static constexpr std::size_t kLenOffset = kTypeValOffset + sizeof(std::uint32_t);
    static constexpr std::size_t kNotNullOffset = kLenOffset + sizeof(std::uint32_t);
    static constexpr std::size_t kCabinPolicyOffset = kNotNullOffset + sizeof(std::uint8_t);
    static constexpr std::size_t kFlagsOffset = kCabinPolicyOffset + sizeof(std::uint8_t);
    // Unaligned on disk, as `SysTableRow`'s late fields are: written and read
    // by explicit offset, so the struct's own padding never reaches a page.
    static constexpr std::size_t kGenerationOffset = kFlagsOffset + sizeof(std::uint8_t);
    static constexpr std::size_t kOnDiskSize = kGenerationOffset + sizeof(std::uint32_t);

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysColumnRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysColumnRow, oid) == SysColumnRow::kOidOffset);
static_assert(offsetof(SysColumnRow, rel_id) == SysColumnRow::kRelIdOffset);
static_assert(offsetof(SysColumnRow, pos) == SysColumnRow::kPosOffset);
static_assert(offsetof(SysColumnRow, name) == SysColumnRow::kNameOffset);
static_assert(offsetof(SysColumnRow, type_val) == SysColumnRow::kTypeValOffset);
static_assert(offsetof(SysColumnRow, len) == SysColumnRow::kLenOffset);
static_assert(offsetof(SysColumnRow, notnull) == SysColumnRow::kNotNullOffset);
static_assert(offsetof(SysColumnRow, cabin_policy) == SysColumnRow::kCabinPolicyOffset);
static_assert(offsetof(SysColumnRow, flags) == SysColumnRow::kFlagsOffset);
static_assert(offsetof(SysColumnRow, generation) == 96, "`key_bits` fills the byte before it");
static_assert(SysColumnRow::kGenerationOffset == 95);
static_assert(SysColumnRow::kOnDiskSize == 99, "a change here is a format event (superblock)");

// ---- decimal(p, s) packed into `len` (docs/spec/types.md TY9) ----------
//
// Explicit shift and mask, never a compiler bitfield: invariant 6 forbids
// one for any persisted format, because their layout is
// implementation-defined and this engine must be architecture-portable.
//
// Precision in the high byte, scale in the low one. Both are bounded well
// under 255 by TY2 (1 <= p <= 18, 0 <= s <= p), so sixteen of `len`'s
// thirty-two bits are used and the rest stay zero and available.
// **A column's `type_mod` as a description carries it** - the packed
// `(p, s)` for the two decimal types, a vector's N, zero for everything else.
//
// One function because the rule is one rule and was written out at eight
// sites: `len` means a *storage* width for `char`/`varchar` and a packed
// pair for `decimal`, so "carry `len`" is wrong and "carry 0" is wrong, and
// which one applies is decided by `type_val` alone. A description that
// leaked a char column's width has clients padding.
constexpr std::uint32_t TypeModOf(std::uint32_t type_val, std::uint32_t len) noexcept;

inline constexpr std::uint32_t PackDecimalLen(std::uint8_t precision,
                                              std::uint8_t scale) noexcept {
    return (static_cast<std::uint32_t>(precision) << 8) | static_cast<std::uint32_t>(scale);
}

inline constexpr std::uint8_t DecimalPrecisionOf(std::uint32_t len) noexcept {
    return static_cast<std::uint8_t>((len >> 8) & 0xFF);
}

// ---- A vector column's `len` (TYPE-AC-001) -----------------------------
//
//     bits 0 to 12    N, the dimensions, 1 to 4,096
//     bit 16          1 where the column's values are out of the row
//     bits 24 to 27   the element: 0, `float32`, is the only one
//     the rest        zero
//
// `[quiet-wrong]` **The place is read from here and never from N** (R5): which
// N is kept in the row by default may move between builds, and a stored row's
// cell is the one its column was declared with.
inline constexpr std::uint32_t kMaxVectorDimensions = 4096;
inline constexpr std::uint32_t kVectorElementBytes = 4;
inline constexpr std::uint32_t kVectorDimensionBits = 0x1FFF;
inline constexpr std::uint32_t kVectorOutOfRowBit = 1u << 16;
// A declaration that names no place keeps its values in the row to this many
// dimensions. Provisional (M2): TYPE-AC-001-S4 sets it.
inline constexpr std::uint32_t kVectorInRowDefault = 128;

inline constexpr std::uint32_t PackVectorLen(std::uint32_t dimensions, bool out_of_row) noexcept {
    return dimensions | (out_of_row ? kVectorOutOfRowBit : 0);
}
inline constexpr std::uint32_t VectorDimensionsOf(std::uint32_t len) noexcept {
    return len & kVectorDimensionBits;
}
inline constexpr bool VectorIsOutOfRow(std::uint32_t len) noexcept {
    return (len & kVectorOutOfRowBit) != 0;
}
// The bytes of one value, 4N.
inline constexpr std::uint32_t VectorBytesOf(std::uint32_t len) noexcept {
    return VectorDimensionsOf(len) * kVectorElementBytes;
}
inline constexpr bool IsVectorDimensions(std::uint64_t n) noexcept {
    return n >= 1 && n <= kMaxVectorDimensions;
}
// Whether `len` is one this build writes. Any other is a column it refuses.
inline constexpr bool IsVectorLen(std::uint32_t len) noexcept {
    return (len & ~(kVectorDimensionBits | kVectorOutOfRowBit)) == 0 &&
           IsVectorDimensions(VectorDimensionsOf(len));
}

// Defined here, after `PackDecimalLen`, because it is the same word read
// the other way round. The type numbers are spelled literally
// rather than through `well_known.hpp`, which includes this header - the
// values are frozen (`kTypeValDecimal` = 7, `kTypeValDecimalWide` = 13,
// `kTypeValVector` = 17) and a static_assert in `well_known.hpp` pins the
// spellings together.
//
// A vector's is its N **without its place**: two columns of one N kept in two
// places are one type.
constexpr std::uint32_t TypeModOf(std::uint32_t type_val, std::uint32_t len) noexcept {
    if (type_val == 17) return len & ~kVectorOutOfRowBit;
    return (type_val == 7 || type_val == 13) ? len : 0;
}

inline constexpr std::uint8_t DecimalScaleOf(std::uint32_t len) noexcept {
    return static_cast<std::uint8_t>(len & 0xFF);
}

// **Whether `to` is `from` with only its decimal precision raised**
// (docs/spec/alter.md AL12): one type - both precisions on one side of 18 -
// and one scale, so every stored cell already is the value under `to`. The one
// type change that needs no row rewritten.
constexpr bool RaisesDecimalPrecision(const SysColumnRow& from, const SysColumnRow& to) noexcept {
    return (from.type_val == 7 || from.type_val == 13) && from.type_val == to.type_val &&
           DecimalScaleOf(from.len) == DecimalScaleOf(to.len) &&
           DecimalPrecisionOf(from.len) < DecimalPrecisionOf(to.len);
}

// How a column's declared type reads back to a client: `int64`, `varchar`,
// `char(8)`, `decimal(10,2)`, `date`. `base_name` is the `sys.types` name
// for the column's `type_val`, which the caller has already resolved.
//
// Here rather than at each display site because `len`'s meaning is this
// header's to know, and two callers rendering it differently is how a
// `DESCRIBE` and a `sys.columns` come to disagree about one column.
std::string ColumnTypeText(const SysColumnRow& col, std::string_view base_name);

// ---- Per-column cabin policy (docs/spec/cabin.md §8) -------------------
//
// Declared at `CREATE TABLE`, per column, and fixed for the relation's life
// (there is no `ALTER TABLE`). It answers one question: **who is allowed to
// decide that this column carries a Cabin?**
//
// The three answers are deliberately not "on/off". A Cabin is a standing
// cost - a directory probe on every write to the relation - paid against a
// benefit that depends on the workload, so the useful axis is *who judges*:
// the operator, the engine, or nobody.
inline constexpr std::uint8_t kCabinPolicyUnset = 0;

// **Disabled.** No Cabin on this column, ever, by any route: `CREATE CABIN`
// is refused and auto-creation will never consider it. For a column an
// operator knows is never filtered by equality, or one whose write rate
// makes the hook a bad trade at any hit rate.
inline constexpr std::uint8_t kCabinPolicyDisabled = 1;

// **Auto.** The engine may create a Cabin on this column when its own
// signals say the column has earned one - Waystone's per-instance
// `use_count` and the recording scan's measured cardinality, the promotion
// pipeline of §7: `cold → trail (advisory, free) → Cabin (authoritative,
// earns its write hook)`.
//
// **What creates one is the cabin optimizer, and only while it is on**
// (`docs/spec/cabin-controller.md`, `SET CABIN_OPTIMIZER`, off by
// default). Its `ApplyCreate` makes an auto-origin Cabin on a column that
// is not `NO CABIN` (`exec/cabin_optimizer_exec.cpp`; `Catalog::CreateCabin`
// refuses only a disabled column), so an auto column and an undeclared one
// are alike to it. With the optimizer off, neither has a Cabin until someone
// writes `CREATE CABIN`. The promotion pipeline of §7 is not what decides.
inline constexpr std::uint8_t kCabinPolicyAuto = 2;

// **Enabled.** A Cabin is created on this column at `CREATE TABLE`, and its
// values are observed **on first selection** rather than on second.
//
// The n=1 half rests on the argument `CREATE PATTERN` settled first, and
// keeps it now that the pattern half is gone (withdrawn 2026-08-31;
// `TrailRecorder` has one threshold, n=2, for every opted pattern since
// CF-S1b's `WAYSTONE ON`): a declaration
// *is* the evidence that waiting exists to gather. An operator who wrote
// `CABIN` on the column has already said it is probed by value, and making
// them prove it with traffic asks a question that was answered.
inline constexpr std::uint8_t kCabinPolicyEnabled = 3;

// The policy a column carries when nothing said otherwise - including every
// row written before this field existed, which decodes to 0.
//
// `kCabinPolicyUnset` is treated as `kCabinPolicyAuto` by every reader, and
// the mapping is here so no caller invents its own. The two are stored
// distinctly because they are different statements - "nothing was said" and
// "the engine may decide" - and an operator reading a column the cabin
// optimizer gave a Cabin will want to know which of the two it carried.
constexpr std::uint8_t EffectiveCabinPolicy(std::uint8_t stored) noexcept {
    return stored == kCabinPolicyUnset ? kCabinPolicyAuto : stored;
}

// Whether a Cabin may be created on a column carrying this policy, by an
// operator asking for one. The single test, so `CREATE CABIN` and any
// future auto-creation cannot come to disagree about what disabled means.
constexpr bool CabinPolicyPermitsCreation(std::uint8_t stored) noexcept {
    return EffectiveCabinPolicy(stored) != kCabinPolicyDisabled;
}

// ---- sys.types --------------------------------------------------------

struct SysTypeRow {
    Oid oid;
    Name name;
    std::uint32_t type_val;
    std::uint32_t len;

    static constexpr std::size_t kOidOffset = 0;
    static constexpr std::size_t kNameOffset = 8;
    static constexpr std::size_t kTypeValOffset = kNameOffset + kCatalogNameMax;
    static constexpr std::size_t kLenOffset = kTypeValOffset + sizeof(std::uint32_t);
    static constexpr std::size_t kOnDiskSize = kLenOffset + sizeof(std::uint32_t);

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysTypeRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysTypeRow, oid) == SysTypeRow::kOidOffset);
static_assert(offsetof(SysTypeRow, name) == SysTypeRow::kNameOffset);
static_assert(offsetof(SysTypeRow, type_val) == SysTypeRow::kTypeValOffset);
static_assert(offsetof(SysTypeRow, len) == SysTypeRow::kLenOffset);

// ---- sys.indexes -----------------------------------------------------
//
// One row per secondary index (docs/spec/index.md §12, workplan IX03).
//
// The row this replaces described a **single-column** index: one `col_pos`,
// no root page, no name. Nothing ever wrote it - `HasUnindexedEqualityFilter`
// was its only reader and every answer was "unindexed" - so widening it costs
// no migration of live data. What it does cost is a superblock version bump,
// for a reason worth stating exactly because it is *not* the reason the four
// previous bumps had: no pre-existing file misparses anything here, since no
// pre-existing file has an index row at all. The bump protects the other
// direction - an **older binary opening a newer file**, which would find rows
// of a size its `Decode` rejects and fail on every SELECT compile rather than
// refusing to mount. That refusal is what a version is for.

// A **cap refuses, never truncates** (spec §11): an index declared with more
// columns than fit is rejected at CREATE INDEX, because a truncated index
// marked complete is a wrong answer with a right answer's shape. Both are
// `[PROPOSED]`, chosen to keep the row inside one catalog slot; nothing may
// depend on either number, only on the rule.
inline constexpr std::size_t kMaxIndexKeyColumns = 8;
inline constexpr std::size_t kMaxIndexCoveredColumns = 8;

// `CREATE UNIQUE INDEX` (spec IX11, BX): a write that would give two live
// rows one key value is refused. Written since superblock 27, so no binary
// that ignores the bit can mount a volume carrying it.
inline constexpr std::uint8_t kIndexFlagUnique = 0x1;

// An online `CREATE INDEX` that has not finished (CI,
// `instructions/v3.4.0/workorder-ci-online-index-build.md`): every write
// maintains the index, and no read chooses it, because its backfill has
// not finished. Cleared in place before the create decides. Written since
// superblock 34, so no binary that reads it as an ordinary index can mount
// a volume carrying it.
inline constexpr std::uint8_t kIndexFlagBuilding = 0x2;
// **A heap's Keystone index** (DN-Q2 (a), `docs/spec/heap-and-tuple.md`
// §3.1b): unique, keyed on column 0 - the Keystone - and built with the
// relation, it is the one authoritative structure a heap finds a row by
// its Keystone through (K3), a miss there the row's absence. No statement
// drops or rebuilds it; it goes with its relation. Only a `kHeap` relation
// carries one, and every one does. Written since superblock 39.
inline constexpr std::uint8_t kIndexFlagKeystone = 0x4;
inline constexpr std::uint8_t kIndexFlagsDefined =
    kIndexFlagUnique | kIndexFlagBuilding | kIndexFlagKeystone;

struct SysIndexRow {
    // From AllocateRowId(kSysIndexesTable) - this relation's own persistent
    // sequence, like a cabin_id or an fk_id, and not GenerateUserOid(),
    // which counts objects rather than rows of this relation.
    Oid index_oid;
    Oid table_oid;

    // The index tree's root (storage/index/index_tree.hpp). Allocated
    // eagerly at CREATE INDEX and **never moved by growth**: a root split
    // publishes its new root in the relation's anchor slot for the index
    // (`Catalog::AdoptRoot`), not in this row, which is why the id may
    // live on a cached TableAccess at all (catalog_cache.hpp's rule).
    PageId root_page_id;

    // The index's schema constants, in the sense RowLayout::row_size is a
    // relation's: `key_width` from exec::IndexKeyWidth over the key columns,
    // `entry_width` the whole leaf entry. Stored rather than recomputed so
    // every page the tree touches can be **checked** against them, and a
    // page that disagrees is Corruption rather than a reinterpretation.
    std::uint16_t key_width;
    std::uint16_t entry_width;

    Name name;

    std::uint8_t nkeys;
    std::uint8_t ncovered;
    std::uint8_t flags;
    std::uint8_t reserved0;

    // Positions into the relation's schema, in **declared index order** -
    // which is the order the key encoding concatenates them in, so it is
    // part of the format and not a presentation detail. Entries past
    // `nkeys`/`ncovered` are written 0 and never read.
    std::array<std::uint16_t, kMaxIndexKeyColumns> key_cols;
    std::array<std::uint16_t, kMaxIndexCoveredColumns> covered_cols;

    static constexpr std::size_t kIndexOidOffset = 0;
    static constexpr std::size_t kTableOidOffset = 8;
    static constexpr std::size_t kRootPageIdOffset = 16;
    static constexpr std::size_t kKeyWidthOffset = 20;
    static constexpr std::size_t kEntryWidthOffset = 22;
    static constexpr std::size_t kNameOffset = 24;
    static constexpr std::size_t kNkeysOffset = kNameOffset + kCatalogNameMax;      // 88
    static constexpr std::size_t kNcoveredOffset = kNkeysOffset + 1;                // 89
    static constexpr std::size_t kFlagsOffset = kNcoveredOffset + 1;                // 90
    static constexpr std::size_t kReserved0Offset = kFlagsOffset + 1;               // 91
    static constexpr std::size_t kKeyColsOffset = kReserved0Offset + 1;             // 92
    static constexpr std::size_t kCoveredColsOffset =
        kKeyColsOffset + kMaxIndexKeyColumns * sizeof(std::uint16_t);               // 108
    static constexpr std::size_t kOnDiskSize =
        kCoveredColsOffset + kMaxIndexCoveredColumns * sizeof(std::uint16_t);       // 124

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysIndexRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysIndexRow, index_oid) == SysIndexRow::kIndexOidOffset);
static_assert(offsetof(SysIndexRow, table_oid) == SysIndexRow::kTableOidOffset);
static_assert(offsetof(SysIndexRow, root_page_id) == SysIndexRow::kRootPageIdOffset);
static_assert(offsetof(SysIndexRow, key_width) == SysIndexRow::kKeyWidthOffset);
static_assert(offsetof(SysIndexRow, entry_width) == SysIndexRow::kEntryWidthOffset);
static_assert(offsetof(SysIndexRow, name) == SysIndexRow::kNameOffset);
static_assert(offsetof(SysIndexRow, nkeys) == SysIndexRow::kNkeysOffset);
static_assert(offsetof(SysIndexRow, ncovered) == SysIndexRow::kNcoveredOffset);
static_assert(offsetof(SysIndexRow, flags) == SysIndexRow::kFlagsOffset);
static_assert(offsetof(SysIndexRow, reserved0) == SysIndexRow::kReserved0Offset);
static_assert(offsetof(SysIndexRow, key_cols) == SysIndexRow::kKeyColsOffset);
static_assert(offsetof(SysIndexRow, covered_cols) == SysIndexRow::kCoveredColsOffset);
static_assert(SysIndexRow::kOnDiskSize == 124, "a change here is a format event (superblock)");

// ---- sys.patterns ----------------------------------------------------
//
// One row per fetch shape ever opted in to Waystone
// (docs/spec/waystone-concpets.md section 4; CF-S1b). **The table is the
// trail directory's and nothing else's**: `WAYSTONE ON` is its one inserter,
// a row holds the opt-in bit and the directory's root, and `WAYSTONE OFF`
// clears both and keeps the row. So it
// is keyed by `fetch_id` - the statement's pattern_id with the select list
// left out - and two statements differing only in what they project share
// one row (AP-S2, AP-Q2 (b)). The bytes at `kFetchIdOffset` held a
// pattern_id before AP-S2, which is why the fingerprint version moved
// 1 -> 2: every such row is another version's, and the version filter
// hides it by construction.
//
// `fetch_id` is the lookup key, not `oid`: callers arrive holding a
// fingerprint computed at parse (parser/fingerprint.hpp) and never an oid,
// which is the reverse of every other catalog relation here.
//
// The row carries three separable things, and it is worth naming them
// because they change at different rates: the pattern's *identity*
// (`fetch_id` + `fingerprint_version`), the *location* of its waystones
// (`waystone_root` + `dir_depth`), and its *heat* (`use_count`,
// `last_seen`). Only the first is stable; the second changes at an opt-in,
// an opt-out and every mount. The third is reserved: written 0 at insert and
// advanced by nothing since BL-S4's ruling 1 deleted the logged bump a
// recorded execution made (`instructions/v3.0.0/raft-marks-2026-10-12.md`
// §11) - read as zero, like `origin`.
//
// Field order below is by descending alignment so that the on-disk offsets
// and the struct's own offsets coincide, which is what lets every field
// carry an offsetof static_assert. SysTableRow gave that up past `next_id`
// and has to be read more carefully as a result; there was no reason to
// repeat it in a new row.
struct SysPatternRow {
    Oid oid;

    // The parse-time fingerprint of the statement's fetch shape
    // (parser/fingerprint.hpp `fetch_id`). **With the binding below, the
    // key every lookup arrives with** (DI-S3, superblock 38): a fetch id is
    // a hash of the statement's text and holds no namespace and no relation,
    // so one text is as many shapes as the relations it resolves to, and a
    // row is one of them.
    std::uint64_t fetch_id;

    // Reserved: written 0, advanced by nothing (the heat note above). It
    // was the last execution's timestamp.
    std::uint64_t last_seen;

    // **What the opted statement bound** (`stats/statement_binding.hpp`):
    // the namespace its unqualified names were resolved in, 0 where it
    // wrote none, and its `binding_n` distinct relations in first-declared
    // order, the rest 0. Written once, by the `WAYSTONE ON` that made the
    // row, from the compile of its example; never changed. `BindingOf` and
    // `SetBinding` below are the only readers and writers.
    Oid binding_namespace;
    std::array<Oid, stats::StatementBinding::kMaxRelations> binding_oids;

    // Which revision of the fingerprinting algorithm produced
    // `fetch_id` (parser/fingerprint.hpp kFingerprintVersion). A row
    // whose version is not the running build's is ignored - its hash names
    // a shape computed under different rules - and that is a miss, never
    // an error. 0 means unset, which a zeroed page decodes to and which is
    // never current.
    std::uint32_t fingerprint_version;

    // Root of this pattern's arg_hash directory (spec section 5).
    // **Meaningful only when dir_depth >= 1** - see the note there.
    // Written together with dir_depth and never separately: a root without
    // its depth is unwalkable, and a depth that disagrees with the root
    // sends every walk to the wrong leaf.
    PageId waystone_root;

    // Reserved: written 0, advanced by nothing (the heat note above). It
    // was the count of recorded executions.
    std::uint32_t use_count;

    // The parser's execution-class tag for this shape (docs/parser.md I2).
    // **Deliberately a raw byte, not an enum.** The v1 class list is
    // `[PROPOSED]` and its ratification is an open decision in CLAUDE.md;
    // defining the enum here would be deciding it. The field exists now
    // because this is an on-disk format and adding one later is a format
    // break, and 0 means "unclassified" so a row written before the parser
    // can classify anything is honest rather than wrong.
    std::uint8_t stmt_class;

    // Levels the directory walk traverses, and **the authority on whether
    // a directory exists at all**: 0 means none, and any real directory
    // has depth >= 1.
    //
    // Depth rather than `waystone_root == kInvalidPageId` carries that
    // fact on purpose. A row read out of a zeroed or never-written page
    // decodes every field to 0, which would make its root look like page
    // 0 - a valid-looking PageId, and one that happens to be the
    // superblock. Keying "no directory" on the field whose zero value
    // already means it leaves no way to spell the state wrong. Writers
    // should still store kInvalidPageId when clearing a directory, but no
    // reader may depend on it; `HasWaystoneDirectory()` below is the only
    // test any of them should use.
    //
    // Persisted rather than derived, for the reason SysTableRow's deleted
    // equivalent recorded - a derived depth changes the instant the key
    // space crosses a coverage boundary, which is before the root is
    // relinked, and every walk in that window lands on the wrong leaf.
    std::uint8_t dir_depth;

    // Policy bits. Today only kPatternWaystone, the opt-in `WAYSTONE ON`
    // sets and `WAYSTONE OFF` clears (CF-S1b): whether this shape records
    // and replays at all. Every other bit is written 0.
    std::uint16_t flags;

    // **Reserved since CF-S1b, written 0 and read by nothing.** It said who
    // created the row - auto-registration or the withdrawn `CREATE PATTERN`
    // - and since CF-S1b `WAYSTONE ON` is the only writer of a row, so it
    // has no second value to carry. Kept rather than dropped because the row
    // is an on-disk format: removing the byte would move no offset (it is
    // the last field) but would change the row's size for nothing.
    //
    // The field order below is not cosmetic. `flags` (u16) sits before
    // `origin` (u8) because `dir_depth` ends at an even offset: a u16 next
    // needs no padding and the u8 after it follows at once, so both keep
    // the offsetof static_assert this file's layout rule depends on.
    // Reversing them puts the u16 one byte past its on-disk offset and the
    // assert stops holding.
    std::uint8_t origin;

    // How many of `binding_oids` are the binding's (DI-S3). A byte after
    // `origin`, the row's last.
    std::uint8_t binding_n;

    static constexpr std::size_t kOidOffset = 0;
    static constexpr std::size_t kFetchIdOffset = 8;
    static constexpr std::size_t kLastSeenOffset = 16;
    static constexpr std::size_t kBindingNamespaceOffset = 24;
    static constexpr std::size_t kBindingOidsOffset = 32;
    // 32 + 16 relations of 8 bytes.
    static constexpr std::size_t kFingerprintVersionOffset =
        kBindingOidsOffset + stats::StatementBinding::kMaxRelations * sizeof(Oid);
    static constexpr std::size_t kWaystoneRootOffset = kFingerprintVersionOffset + 4;
    static constexpr std::size_t kUseCountOffset = kWaystoneRootOffset + 4;
    static constexpr std::size_t kStmtClassOffset = kUseCountOffset + 4;
    static constexpr std::size_t kDirDepthOffset = kStmtClassOffset + 1;
    static constexpr std::size_t kFlagsOffset = kDirDepthOffset + 1;
    static constexpr std::size_t kOriginOffset = kFlagsOffset + 2;
    static constexpr std::size_t kBindingCountOffset = kOriginOffset + 1;
    static constexpr std::size_t kOnDiskSize = kBindingCountOffset + sizeof(std::uint8_t);

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysPatternRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysPatternRow, oid) == SysPatternRow::kOidOffset);
static_assert(offsetof(SysPatternRow, fetch_id) == SysPatternRow::kFetchIdOffset);
static_assert(offsetof(SysPatternRow, last_seen) == SysPatternRow::kLastSeenOffset);
static_assert(offsetof(SysPatternRow, fingerprint_version) ==
              SysPatternRow::kFingerprintVersionOffset);
static_assert(offsetof(SysPatternRow, waystone_root) == SysPatternRow::kWaystoneRootOffset);
static_assert(offsetof(SysPatternRow, use_count) == SysPatternRow::kUseCountOffset);
static_assert(offsetof(SysPatternRow, stmt_class) == SysPatternRow::kStmtClassOffset);
static_assert(offsetof(SysPatternRow, dir_depth) == SysPatternRow::kDirDepthOffset);
static_assert(offsetof(SysPatternRow, flags) == SysPatternRow::kFlagsOffset);
static_assert(offsetof(SysPatternRow, origin) == SysPatternRow::kOriginOffset);
static_assert(offsetof(SysPatternRow, binding_namespace) ==
              SysPatternRow::kBindingNamespaceOffset);
static_assert(offsetof(SysPatternRow, binding_oids) == SysPatternRow::kBindingOidsOffset);
static_assert(offsetof(SysPatternRow, binding_n) == SysPatternRow::kBindingCountOffset);
// 41 bytes until superblock 38, which added the binding's 137.
static_assert(SysPatternRow::kOnDiskSize == 178);

// The binding a row names, and the one way a row is given it. A row never
// holds an overflow: `WAYSTONE ON` refuses a statement whose binding is not
// held, so `binding_n` is at least 1 on every row a build wrote.
inline stats::StatementBinding BindingOf(const SysPatternRow& row) noexcept {
    stats::StatementBinding binding;
    binding.namespace_oid = row.binding_namespace;
    binding.n = static_cast<std::uint8_t>(
        row.binding_n <= stats::StatementBinding::kMaxRelations
            ? row.binding_n
            : stats::StatementBinding::kMaxRelations);
    for (std::size_t i = 0; i < binding.n; ++i) binding.oids[i] = row.binding_oids[i];
    return binding;
}
inline void SetBinding(SysPatternRow& row, const stats::StatementBinding& binding) noexcept {
    row.binding_namespace = binding.namespace_oid;
    row.binding_n = binding.n;
    row.binding_oids = {};
    for (std::size_t i = 0; i < binding.n; ++i) row.binding_oids[i] = binding.oids[i];
}

// `flags` bit 0: **the shape is opted in to Waystone** (CF-S1b,
// `instructions/v3.4.0/workorder-cf-waystone-premise.md` §8.3). Set by
// `WAYSTONE ON`, cleared by `WAYSTONE OFF`, and read by the trail recorder,
// which records only for a row carrying it. Re-scoped from `kPatternPinned`,
// which had no writer since 2026-08-31; superblock 33 is what keeps a
// version-32 binary from reading it as that.
//
// A policy bit, not a correctness requirement - invariant 8 holds whatever
// it says, so losing it costs performance rather than answers.
inline constexpr std::uint16_t kPatternWaystone = 0x1;

// One column's bit in an access shape's column mask
// (`stats/access_stats.hpp`), 0 past 63: a relation wider than 64 columns
// folds its high columns into no bit, which makes the shape coarser rather
// than wrong. The one shift, so no site shifts by a position >= 64.
constexpr std::uint64_t ColumnBit(std::uint16_t col) noexcept {
    return col < 64 ? std::uint64_t{1} << col : 0;
}

// The class value a row carries when nothing has classified the statement
// - which is every row until the parser gains its class tags. Named so no
// call site writes a bare 0 and leaves the next reader guessing whether it
// meant "unclassified" or "the first class in some list".
inline constexpr std::uint8_t kStmtClassUnclassified = 0;

// ---- sys.statistics ---------------------------------------------------
//
// The planner's statistics as a completed shutdown wrote them
// (`docs/spec/plan-stats.md` §8, PS14-PS16, and §9). **Unlogged** (CR6):
// the steward's relation priors (`kStatisticsRelation`, one a relation),
// the operator's managed objects (`kStatisticsVersion`, one a published,
// pending or replaced version; `kStatisticsSlot`, one a relation with a
// lock or a version counter), the columns' objects (`kStatisticsColumns`, a
// byte stream cut into rows: `stats/column_statistics.hpp`), then one
// `kStatisticsWhole` row counting every row before it. Advisory - a row prices a join order and nothing else
// (PS9) - which is what lets it be kept with no log and believed on a
// count.
//
// A mount empties the chain, so the layout can change with no migration: a
// row of another size does not decode and the chain reads as not whole.
struct SysStatisticsRow {
    // The relation; 0 on the closing mark.
    Oid rel_oid;

    // On the closing mark, the rows before it; on a slot row, the relation's
    // last version number (CY-R6); on a replaced version row, its place in
    // the relation's history, oldest 0 (replacement order is not version
    // order, and a chain keeps no row order); on a columns row, its place in
    // the stream; 0 on every other row.
    std::uint64_t count;

    // A relation row's prior band (PS5), which is what the planner read and
    // what a mount seeds, so a prior comes back at the band it left at.
    std::int16_t band;

    // `kStatisticsRelation`, `kStatisticsWhole`, `kStatisticsVersion`,
    // `kStatisticsSlot` or `kStatisticsColumns`; 0 is a zeroed row and names
    // none.
    std::uint8_t kind;

    // A version row's: `kStatisticsPublished`, `kStatisticsPending` or
    // `kStatisticsReplaced`, and its `stats::StatisticsOrigin`.
    std::uint8_t state;
    std::uint8_t origin;

    // A slot row's: `kStatisticsLocked`.
    std::uint8_t flags;

    // A version row's object (`stats::RelationStatistic`). A columns row's
    // `rows` is the whole stream's length in bytes.
    std::uint64_t version;
    std::uint64_t rows;
    std::uint64_t leaves;
    std::int64_t made_us;

    // A columns row's piece of the stream, zero past its end; zero on every
    // other row, which is what keeps the relation's one row size (invariant
    // 13). 200 bytes put 28 rows on a page: a numeric column's object is some
    // 13 rows, and a relation's prior costs its page a quarter of a kilobyte.
    static constexpr std::size_t kPieceBytes = 200;
    std::array<std::byte, kPieceBytes> piece;

    static constexpr std::size_t kRelOidOffset = 0;
    static constexpr std::size_t kCountOffset = 8;
    static constexpr std::size_t kBandOffset = 16;
    static constexpr std::size_t kKindOffset = 18;
    static constexpr std::size_t kStateOffset = 19;
    static constexpr std::size_t kOriginOffset = 20;
    static constexpr std::size_t kFlagsOffset = 21;
    // 22..23 unused, the version's 8-byte alignment.
    static constexpr std::size_t kVersionOffset = 24;
    static constexpr std::size_t kRowsOffset = 32;
    static constexpr std::size_t kLeavesOffset = 40;
    static constexpr std::size_t kMadeUsOffset = 48;
    static constexpr std::size_t kPieceOffset = 56;
    static constexpr std::size_t kOnDiskSize = kPieceOffset + kPieceBytes;

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysStatisticsRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysStatisticsRow, rel_oid) == SysStatisticsRow::kRelOidOffset);
static_assert(offsetof(SysStatisticsRow, count) == SysStatisticsRow::kCountOffset);
static_assert(offsetof(SysStatisticsRow, band) == SysStatisticsRow::kBandOffset);
static_assert(offsetof(SysStatisticsRow, kind) == SysStatisticsRow::kKindOffset);
static_assert(offsetof(SysStatisticsRow, state) == SysStatisticsRow::kStateOffset);
static_assert(offsetof(SysStatisticsRow, origin) == SysStatisticsRow::kOriginOffset);
static_assert(offsetof(SysStatisticsRow, flags) == SysStatisticsRow::kFlagsOffset);
static_assert(offsetof(SysStatisticsRow, version) == SysStatisticsRow::kVersionOffset);
static_assert(offsetof(SysStatisticsRow, rows) == SysStatisticsRow::kRowsOffset);
static_assert(offsetof(SysStatisticsRow, leaves) == SysStatisticsRow::kLeavesOffset);
static_assert(offsetof(SysStatisticsRow, made_us) == SysStatisticsRow::kMadeUsOffset);
static_assert(offsetof(SysStatisticsRow, piece) == SysStatisticsRow::kPieceOffset);
static_assert(SysStatisticsRow::kOnDiskSize == 256);

inline constexpr std::uint8_t kStatisticsRelation = 1;
inline constexpr std::uint8_t kStatisticsWhole = 2;
inline constexpr std::uint8_t kStatisticsVersion = 3;
inline constexpr std::uint8_t kStatisticsSlot = 4;
inline constexpr std::uint8_t kStatisticsColumns = 5;

inline constexpr std::uint8_t kStatisticsPublished = 1;
inline constexpr std::uint8_t kStatisticsPending = 2;
inline constexpr std::uint8_t kStatisticsReplaced = 3;

inline constexpr std::uint8_t kStatisticsLocked = 1;

// ---- sys.cabins -------------------------------------------------------
//
// One row per Cabin: a per-`(relation, F)` store that is **authoritative for
// the values queries have observed** and for nothing else
// (`docs/spec/cabin.md` §10, C1). `F` is a non-tuple-key column, an
// expression over one, or a predicate (AQ, superblock 26).
//
// What is *in* this row is the whole of what survives a restart, and that
// is deliberate. §9 makes Cabin pages unlogged-authoritative: the
// completeness promise holds only while the write hook is live, so a crash
// declares every Cabin fully unobserved and traffic rebuilds it. So the
// catalog stores the Cabin's **existence** - which is DDL, and durable -
// and never its observed set, which is neither.
//
// `observed_ct` is the one field that describes runtime state, and it is
// therefore **best-effort**: nothing reads it back to make a decision,
// and a stale value costs an
// inaccurate `SHOW CABINS` line and never an answer. v1 does not write it
// at all - the runtime store owns the live count - and it is present so
// that persisting the sets (phase 2) does not need a row format change,
// which by the rule above is a format-version event.
//
// Field order by descending alignment, so the on-disk offsets and the
// struct's coincide and every field carries an offsetof assert.
struct SysCabinRow {
    // From AllocateRowId(kSysCabinsTable) - the persistent sequence in
    // sys.cabins' own sys.tables row, as a sys.patterns row's oid is:
    // GenerateUserOid() numbers *objects*, not this relation's rows, and
    // this row is persisted.
    std::uint64_t cabin_id;

    Oid rel_oid;

    // Live values, best-effort. See the note above.
    std::uint64_t observed_ct;

    // The lookup key of the Cabin's key function `F` (AQ-R2): the
    // fingerprint of `F`'s canonical form with every literal folded to its
    // type, so two `F`s that differ only in a literal share one. **A key,
    // never an identity**: a probe or a write finds candidates by
    // `(rel_oid, expr_id)` and confirms each against the compiled `F`
    // (`exec/cabin_expr.hpp`), because a 64-bit hash can collide and a
    // Cabin answers authoritatively. 0 for a column Cabin, whose identity
    // is `column_no`.
    std::uint64_t expr_id;

    // The key column's schema position, for the **column** shape. **Never
    // 0** there: the tuple key's Cabin is the clustered tree itself (§2), so
    // a 0 is a row no writer produces. 0 for an expression or predicate
    // Cabin, whose inputs are named by its `sys.cabin_exprs` text.
    std::uint16_t column_no;

    // kCabinOriginAuto / kCabinOriginUser: an operator-declared Cabin and
    // one a future promotion pipeline created have different lifecycle
    // rights. It mirrored sys.patterns' origin axis until CF-S1b made that
    // byte reserved (`WAYSTONE ON` is the only creator of a pattern row);
    // this one keeps both values.
    std::uint8_t origin;

    // kCabinStatusActive / kCabinStatusBuilding / kCabinStatusDemoted.
    std::uint8_t status;

    // kCabinShapeColumn / kCabinShapeExpression / kCabinShapePredicate
    // (AR1-4: column, expression and predicate are shapes of one `F`).
    std::uint8_t shape;

    static constexpr std::size_t kCabinIdOffset = 0;
    static constexpr std::size_t kRelOidOffset = 8;
    static constexpr std::size_t kObservedCtOffset = 16;
    static constexpr std::size_t kExprIdOffset = 24;
    static constexpr std::size_t kColumnNoOffset = 32;
    static constexpr std::size_t kOriginOffset = 34;
    static constexpr std::size_t kStatusOffset = 35;
    static constexpr std::size_t kShapeOffset = 36;
    static constexpr std::size_t kOnDiskSize = kShapeOffset + sizeof(std::uint8_t);

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysCabinRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysCabinRow, cabin_id) == SysCabinRow::kCabinIdOffset);
static_assert(offsetof(SysCabinRow, rel_oid) == SysCabinRow::kRelOidOffset);
static_assert(offsetof(SysCabinRow, observed_ct) == SysCabinRow::kObservedCtOffset);
static_assert(offsetof(SysCabinRow, expr_id) == SysCabinRow::kExprIdOffset);
static_assert(offsetof(SysCabinRow, column_no) == SysCabinRow::kColumnNoOffset);
static_assert(offsetof(SysCabinRow, origin) == SysCabinRow::kOriginOffset);
static_assert(offsetof(SysCabinRow, status) == SysCabinRow::kStatusOffset);
static_assert(offsetof(SysCabinRow, shape) == SysCabinRow::kShapeOffset);
static_assert(SysCabinRow::kOnDiskSize == 37);

// `shape`'s values are `kCabinShape*` (well_known.hpp, where the parser
// reads them too).

// `origin` and `status`, with **0 reserved for "unset"** in both.
//
// The same collision `StoredStatementClass` and a stored access kind were
// each taught to avoid: a zeroed or never-written row decodes to 0, so a
// 0 that also named a real value would make every absent row read as a
// real one. Here that would be an active user-declared Cabin conjured out
// of empty page bytes.
inline constexpr std::uint8_t kCabinOriginUnset = 0;
inline constexpr std::uint8_t kCabinOriginAuto = 1;
inline constexpr std::uint8_t kCabinOriginUser = 2;

inline constexpr std::uint8_t kCabinStatusUnset = 0;
inline constexpr std::uint8_t kCabinStatusActive = 1;
// Declared but not yet serving: the catalog row exists and the read path
// must not consult it. No writer produces it in v1 - a Cabin is active the
// moment it is created, because creating one observes nothing (§4's miss
// path is what fills it) - and it is named so that a phase-2 background
// build has a status to occupy rather than inventing one.
inline constexpr std::uint8_t kCabinStatusBuilding = 2;
// Kept in the catalog, not served: the §8 budget's answer to a write-hot
// Cabin whose sets churn faster than they pay. Un-observing is always
// legal (§1), so demotion is a performance decision and never a
// correctness one - which is what lets it be a status rather than a drop.
inline constexpr std::uint8_t kCabinStatusDemoted = 3;

// Whether the read path may serve from this Cabin at all. One test, here,
// so a status value added later cannot mean "servable" in one caller and
// "not" in another.
constexpr bool IsCabinServing(const SysCabinRow& row) noexcept {
    return row.status == kCabinStatusActive;
}

// ---- sys.fkeys --------------------------------------------------------
//
// One row per foreign key: a column of a child relation whose value is a
// **parent relation's Keystone id** (`docs/spec/foreign-keys.md` §1, F1).
//
// The row is what a foreign key *is*; the checks it drives are FK-M2 and
// FK-M3 and read nothing else. Two fields that a reader expects and will
// not find, both by decision rather than by omission:
//
//   - **no parent column.** F1 fixes the parent side to the Keystone id
//     for every foreign key there can be. That is what makes ON UPDATE
//     CASCADE unnecessary rather than deferred - the referenced key is
//     immutable (invariant 11) - and what makes a stale reference able to
//     dangle, and to name a different row only after a `DELETE` freed its
//     key, which RESTRICT keeps from happening under a live child (K1).
//   - **no action.** v1 is RESTRICT / NO ACTION only (F2), so an action
//     field would have exactly one legal value. CASCADE and SET NULL need
//     the budget-interaction design F2 defers, and adding the field then is
//     a format-version event like any other - the same trade `SysCabinRow`
//     made in the other direction with `observed_ct`, and here the field
//     that would be speculative is the one left out.
//
// Field order by descending alignment, so the on-disk offsets and the
// struct's coincide and every field carries an offsetof assert.
struct SysFkeyRow {
    // From AllocateRowId(kSysFkeysTable) - the persistent sequence in
    // sys.fkeys' own sys.tables row, for the reason SysCabinRow records:
    // GenerateUserOid() numbers objects rather than this relation's rows, and this row
    // is persisted.
    std::uint64_t fk_id;

    // The relation holding the reference, and the one referenced. Both are
    // needed on the row because both directions are read: the forward check
    // (child INSERT/UPDATE) starts from the child, the reverse check
    // (parent DELETE) from the parent.
    Oid child_rel_oid;
    Oid parent_rel_oid;

    // The referencing column's schema position. **Never 0**: column 0 is
    // the Keystone tuple key, which is the child's own identity and not a field of
    // it, so a 0 here is a row no writer produces.
    std::uint16_t child_column_no;

    // kFkNullable and whatever joins it. A never-written row decodes to 0,
    // which reads as "not nullable" - the reading under which the check
    // always runs. That direction is deliberate: a zeroed row must not be
    // able to switch a constraint off.
    std::uint16_t flags;

    static constexpr std::size_t kFkIdOffset = 0;
    static constexpr std::size_t kChildRelOidOffset = 8;
    static constexpr std::size_t kParentRelOidOffset = 16;
    static constexpr std::size_t kChildColumnNoOffset = 24;
    static constexpr std::size_t kFlagsOffset = 26;
    static constexpr std::size_t kOnDiskSize = kFlagsOffset + sizeof(std::uint16_t);

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysFkeyRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysFkeyRow, fk_id) == SysFkeyRow::kFkIdOffset);
static_assert(offsetof(SysFkeyRow, child_rel_oid) == SysFkeyRow::kChildRelOidOffset);
static_assert(offsetof(SysFkeyRow, parent_rel_oid) == SysFkeyRow::kParentRelOidOffset);
static_assert(offsetof(SysFkeyRow, child_column_no) == SysFkeyRow::kChildColumnNoOffset);
static_assert(offsetof(SysFkeyRow, flags) == SysFkeyRow::kFlagsOffset);
static_assert(SysFkeyRow::kOnDiskSize == 28);

// MATCH SIMPLE: a NULL fk value skips the check (§2).
//
// Written by `Catalog::CreateForeignKey` from the child column's declared
// nullability - the one writer, at the one moment the fact is known.
// Enforcement never consults it: a NULL value skips the forward probe by
// being a NULL, a NULL child cell matches no parent tuple key on the reverse walk,
// and a NOT NULL column refuses the NULL in the row codec before any row
// lands. The bit records the declaration so `SHOW` prints it without a
// second catalog read, and a stored 0 keeps its one reading: the check runs.
inline constexpr std::uint16_t kFkNullable = 1u << 0;

// Whether this pattern has a waystone directory to walk. The one test for
// it: `dir_depth`, never the root, for the reason recorded at that field.
// A zeroed row answers false, which is the whole point.
constexpr bool HasWaystoneDirectory(const SysPatternRow& row) noexcept {
    return row.dir_depth >= 1;
}

// Whether this row is an opt-in the instance counts (CF-S1c): the bit set,
// on a row of the current fingerprint version. The one test for it - the
// opted count, the opted map, the mount's renewal and the view's
// `waystone` column each ask it, so none of them can drift from the
// others, and a drift would leave the count or the map out of step with
// the view with no error.
constexpr bool IsCurrentOptIn(const SysPatternRow& row) noexcept {
    return (row.flags & kPatternWaystone) != 0 &&
           parser::IsCurrentFingerprintVersion(row.fingerprint_version);
}

// ---- sys.views ------------------------------------------------------------
//
// A view (`instructions/v3.5.0/workorder-dp-view.md`, DP-Q3, DP-Q14): its
// name is a `kTypeView` row in sys.objects, and everything else is rows of
// this one shape - a header, the text in chunks, one row a column name, one
// row a dependency - all keyed by `view_oid`. **Fixed-width, so the catalog's
// typed-row writer places them under the DDL's transaction** and `ScanAll`
// filters them by the reader's view (DT3), which is what makes `CREATE VIEW`
// and `DROP VIEW` transactional (DP-Q4); no text-bearing catalog writer is
// transactional (`declaration_relation.hpp`). A drop delete-marks every row.
//
// `row_id` is first because a rollback's compensation re-reads a row's
// identity from its first word (`KeystoneIdOfPayload`); it comes from
// sys.views' own `next_id`, as an `fk_id` does.
inline constexpr std::uint8_t kViewRowHeader = 1;      // `flags`; `seq` = column count
inline constexpr std::uint8_t kViewRowText = 2;        // `seq`-th chunk of the text
inline constexpr std::uint8_t kViewRowColumn = 3;      // `seq`-th column's name
inline constexpr std::uint8_t kViewRowDependency = 4;  // `ref_oid`, `ref_column`

// A header's `flags`: the body is one native block absorbed into its reader
// (DP-Q1); clear, it is answered by the query layer as a derived table (DP-Q2).
inline constexpr std::uint8_t kViewAbsorbable = 1u << 0;
// A header's `flags`: a query-layer body whose width is its relations' - a
// `*` the native grammar did not expand at the create (DP-Q11) - so no column
// may be added under it (DP-Q16).
inline constexpr std::uint8_t kViewStarWidth = 1u << 1;
// A dependency row naming the relation alone - a view's dependency on
// another view.
inline constexpr std::uint16_t kViewNoColumn = 0xFFFF;

// The chunk a text row carries, and so a column name's room too (64 bytes,
// `kCatalogNameMax`, fits). 192 keeps the row at 224 bytes.
inline constexpr std::size_t kViewChunkBytes = 192;
// A body's longest text: 86 chunks. A bound on a format, not a tuned
// constant - a longer body is refused at `CREATE VIEW` by name.
inline constexpr std::size_t kMaxViewTextBytes = 16384;

struct SysViewRow {
    std::uint64_t row_id;
    Oid view_oid;
    Oid ref_oid;               // kViewRowDependency: the relation or view read
    std::uint16_t seq;         // order within the kind; a header's column count
    std::uint16_t ref_column;  // kViewRowDependency: a schema position, or kViewNoColumn
    std::uint16_t len;         // bytes of `bytes` in use
    std::uint8_t kind;
    std::uint8_t flags;
    std::array<char, kViewChunkBytes> bytes;

    static constexpr std::size_t kRowIdOffset = 0;
    static constexpr std::size_t kViewOidOffset = 8;
    static constexpr std::size_t kRefOidOffset = 16;
    static constexpr std::size_t kSeqOffset = 24;
    static constexpr std::size_t kRefColumnOffset = 26;
    static constexpr std::size_t kLenOffset = 28;
    static constexpr std::size_t kKindOffset = 30;
    static constexpr std::size_t kFlagsOffset = 31;
    static constexpr std::size_t kBytesOffset = 32;
    static constexpr std::size_t kOnDiskSize = kBytesOffset + kViewChunkBytes;

    std::string_view text() const noexcept { return {bytes.data(), len}; }

    std::array<std::byte, kOnDiskSize> Encode() const;
    static StatusOr<SysViewRow> Decode(std::span<const std::byte> bytes);
};

static_assert(offsetof(SysViewRow, row_id) == SysViewRow::kRowIdOffset);
static_assert(offsetof(SysViewRow, view_oid) == SysViewRow::kViewOidOffset);
static_assert(offsetof(SysViewRow, ref_oid) == SysViewRow::kRefOidOffset);
static_assert(offsetof(SysViewRow, seq) == SysViewRow::kSeqOffset);
static_assert(offsetof(SysViewRow, ref_column) == SysViewRow::kRefColumnOffset);
static_assert(offsetof(SysViewRow, len) == SysViewRow::kLenOffset);
static_assert(offsetof(SysViewRow, kind) == SysViewRow::kKindOffset);
static_assert(offsetof(SysViewRow, flags) == SysViewRow::kFlagsOffset);
static_assert(offsetof(SysViewRow, bytes) == SysViewRow::kBytesOffset);
static_assert(SysViewRow::kOnDiskSize == 224, "a change here is a format event (superblock)");

// A view as its sys.views rows hold it (DP-Q3): the body's text verbatim,
// the view's column names in order, whether the body is absorbed into its
// reader (DP-Q1) or answered as a derived table (DP-Q2), and what it reads
// - each relation or view with the schema position of a column the body
// names, or `kViewNoColumn` for the relation alone (DP-Q16).
struct ViewDef {
    Oid oid = 0;
    Oid namespace_oid = 0;
    std::string name;
    std::string text;
    std::vector<std::string> columns;
    bool absorbable = false;
    bool star_width = false;  // kViewStarWidth
    struct Dependency {
        Oid oid = 0;
        std::uint16_t column = kViewNoColumn;
    };
    std::vector<Dependency> dependencies;
};

}  // namespace kds::catalog
