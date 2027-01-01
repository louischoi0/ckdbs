#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/wal/record.hpp"

// Per-type WAL record payloads (wal.md section 5.2). record.hpp owns the
// envelope - length, CRC, LSN, txn_id, page_id, type - and this file owns
// what rides inside it, one codec per record type.
//
// Encoding rules are record.hpp's, which are page_header.hpp's (rules.md
// sections 2 and 5): mirror struct, offsetof static_asserts, field-wise
// memcpy through named offsets, fixed-width little-endian, no bitfields.
//
// Three conventions hold across every payload here, and they are what make
// redo possible:
//
//   - Nothing is repeated from the envelope. The target page is the
//     record header's `page_id` and the writing transaction is its
//     `txn_id`, so no payload carries either. The one exception is
//     UNDO_WRITE's *prior* writer, which is a different transaction from
//     the one that wrote the record.
//   - Payloads are fixed-size or self-describing. DecodeRecord hands back
//     the whole aligned tail including up to 7 padding bytes (record.cpp),
//     so a variable-length payload that did not carry its own length could
//     not tell its last byte from padding. Every one of them carries a
//     length field for exactly that reason, and every decoder below
//     tolerates trailing bytes rather than requiring an exact size.
//   - Decoders reject what they cannot represent (a length that runs past
//     the payload, a txn_id above 48 bits) with Corruption. During replay a
//     malformed payload inside a CRC-valid record is not a torn tail - the
//     bytes are intact and wrong - so it is a hard recovery error, never
//     something to skip (wal.md section 5.2).
//
// TXN_BEGIN, TXN_COMMIT, TXN_ABORT and PAD have no payload: the envelope's
// txn_id already says everything they carry. No record carries a durability
// class; it is chosen at commit (`WalManager::Commit`, durability.hpp).

namespace kds::wal {

// ---- PAGE_INIT -----------------------------------------------------------
//
// The sole logger of a heap page's min_key (wal.md section 14-2): min_key is
// immutable after creation, so it appears in this record and nowhere else.

struct PageInitPayload {
    std::uint64_t min_key;      // heap pages only; 0 for other page types
    std::uint8_t page_type;     // kds::PageType
    std::uint8_t reserved[3];   // 0
    std::uint32_t reserved2;    // 0 — keeps owner_oid naturally aligned in this mirror
    std::uint64_t owner_oid;    // page.md §2a: owning object's oid; 0 = unattributed
};

inline constexpr std::size_t kPageInitMinKeyOffset = 0;
inline constexpr std::size_t kPageInitPageTypeOffset = 8;
inline constexpr std::size_t kPageInitReservedOffset = 9;
inline constexpr std::size_t kPageInitReserved2Offset = 12;
inline constexpr std::size_t kPageInitOwnerOidOffset = 16;
// 8+1+3+4+8 = 24 bytes on disk. DecodePageInit accepts the pre-§2a
// 12-byte form (2026-08-13), reading owner 0; it is a floor, not an exact
// length, since DecodeRecord returns the 8-byte-aligned tail.
inline constexpr std::size_t kPageInitPayloadSize = 24;
inline constexpr std::size_t kPageInitPayloadSizeLegacy = 12;

static_assert(offsetof(PageInitPayload, min_key) == kPageInitMinKeyOffset);
static_assert(offsetof(PageInitPayload, page_type) == kPageInitPageTypeOffset);
static_assert(offsetof(PageInitPayload, reserved) == kPageInitReservedOffset);
static_assert(offsetof(PageInitPayload, reserved2) == kPageInitReserved2Offset);
static_assert(offsetof(PageInitPayload, owner_oid) == kPageInitOwnerOidOffset);
static_assert(sizeof(PageInitPayload) == kPageInitPayloadSize);

StatusOr<std::size_t> EncodePageInit(std::span<std::byte> out, const PageInitPayload& fields);
StatusOr<PageInitPayload> DecodePageInit(std::span<const std::byte> in);

// ANCHOR_UPDATE (PW2): one anchor slot moved - the clustered root when
// index_oid is 0 (no index oid is ever 0), otherwise that index's root.
// The anchor page itself is the envelope's page_id.
struct AnchorUpdatePayload {
    std::uint64_t index_oid;
    std::uint32_t root;
};

inline constexpr std::size_t kAnchorUpdateIndexOidOffset = 0;
inline constexpr std::size_t kAnchorUpdateRootOffset = 8;
// 12 bytes on disk; a floor, like every size in this file.
inline constexpr std::size_t kAnchorUpdatePayloadSize = 12;

static_assert(offsetof(AnchorUpdatePayload, index_oid) == kAnchorUpdateIndexOidOffset);
static_assert(offsetof(AnchorUpdatePayload, root) == kAnchorUpdateRootOffset);

StatusOr<std::size_t> EncodeAnchorUpdate(std::span<std::byte> out,
                                         const AnchorUpdatePayload& fields);
StatusOr<AnchorUpdatePayload> DecodeAnchorUpdate(std::span<const std::byte> in);

// ANCHOR_SLOT_REMOVE (BY-R5): the index whose slot the envelope's anchor
// page loses. 8 bytes on disk.
inline constexpr std::size_t kAnchorSlotRemovePayloadSize = 8;

StatusOr<std::size_t> EncodeAnchorSlotRemove(std::span<std::byte> out, std::uint64_t index_oid);
StatusOr<std::uint64_t> DecodeAnchorSlotRemove(std::span<const std::byte> in);

// ---- BACKUP_BEGIN / BACKUP_END (BR-S2) ----------------------------------
//
// One shape for both: the backup's id and the start LSN its window opened
// at - the durable redo start `BACKUP START` pinned (BR-R3). The END repeats
// the start so a reader of the log alone can bound the window from either
// record.
struct BackupMarkPayload {
    std::uint64_t backup_id;
    std::uint64_t start_lsn;
};

inline constexpr std::size_t kBackupMarkIdOffset = 0;
inline constexpr std::size_t kBackupMarkStartOffset = 8;
inline constexpr std::size_t kBackupMarkPayloadSize = 16;  // 8 + 8

static_assert(offsetof(BackupMarkPayload, backup_id) == kBackupMarkIdOffset);
static_assert(offsetof(BackupMarkPayload, start_lsn) == kBackupMarkStartOffset);

StatusOr<std::size_t> EncodeBackupMark(std::span<std::byte> out, const BackupMarkPayload& fields);

// ---- HEAP_INSERT / HEAP_OVERWRITE ---------------------------------------
//
// One shape for both: an insert names a new slot, an overwrite names an
// existing one, and the bytes and stamps written are identical either way
// (wal.md section 5.2). `tuple` is the tuple payload as PageView sees it -
// starting at the Keystone word, without the 20-byte MVCC tuple header,
// whose two meaningful fields are `trx_id` and `undo_ptr` right here.
//
// `trx_id` is the writer, and it is *not* taken from the envelope: a redo
// of this record must stamp the tuple even when replayed outside any
// transaction context, so the value is explicit rather than inferred.

struct HeapWritePayload {
    std::uint64_t trx_id;     // writer, 48-bit zero-extended
    std::uint64_t undo_ptr;   // previous version, 0 if none
    std::uint16_t slot;
    std::uint16_t tuple_len;  // bytes of tuple payload that follow
};

inline constexpr std::size_t kHeapWriteTrxIdOffset = 0;
inline constexpr std::size_t kHeapWriteUndoPtrOffset = 8;
inline constexpr std::size_t kHeapWriteSlotOffset = 16;
inline constexpr std::size_t kHeapWriteTupleLenOffset = 18;
// 8+8+2+2 = 20; tuple bytes begin here.
inline constexpr std::size_t kHeapWriteFixedSize = 20;

static_assert(offsetof(HeapWritePayload, trx_id) == kHeapWriteTrxIdOffset);
static_assert(offsetof(HeapWritePayload, undo_ptr) == kHeapWriteUndoPtrOffset);
static_assert(offsetof(HeapWritePayload, slot) == kHeapWriteSlotOffset);
static_assert(offsetof(HeapWritePayload, tuple_len) == kHeapWriteTupleLenOffset);

struct DecodedHeapWrite {
    HeapWritePayload fields;
    std::span<const std::byte> tuple;  // view into the caller's buffer
};

// `fields.tuple_len` is ignored on encode - it is set from `tuple.size()`,
// so the two can never disagree on disk.
StatusOr<std::size_t> EncodeHeapWrite(std::span<std::byte> out, const HeapWritePayload& fields,
                                      std::span<const std::byte> tuple);
StatusOr<DecodedHeapWrite> DecodeHeapWrite(std::span<const std::byte> in);

// ---- VARHEAP_APPEND ------------------------------------------------------
//
// One spilled value landing in a var-heap page (docs/rule-fixed-length-
// tuple.md section 5). The target page is the envelope's `page_id`.
//
// Redo is an append at a *named* slot rather than "append wherever": the
// slot is recorded so replay reproduces the exact pointer the tuple's cell
// already carries. A pointer that resolved to a different slot after
// recovery would be a value silently swapped for another.
//
// VARHEAP_REFILL (46) and VARHEAP_REPLACE (47) carry the same payload for a slot
// used again, and obey the same ordering.
//
// Write ordering, which is the whole of the var-heap's recovery story:
// VARHEAP_APPEND precedes the HEAP_INSERT/HEAP_OVERWRITE whose cell points
// at it, in the same transaction, replayed by the ordinary winner/loser
// machinery. A crash between the two leaves an unreferenced value for
// purge's sweep to collect. **There is deliberately no var-heap-specific
// recovery logic**, and none may be added.

struct VarHeapAppendPayload {
    std::uint16_t slot;
    std::uint16_t reserved;   // 0
    std::uint32_t value_len;  // bytes of value that follow
};

inline constexpr std::size_t kVarHeapAppendSlotOffset = 0;
inline constexpr std::size_t kVarHeapAppendReservedOffset = 2;
inline constexpr std::size_t kVarHeapAppendValueLenOffset = 4;
// 2+2+4 = 8; value bytes begin here.
inline constexpr std::size_t kVarHeapAppendFixedSize = 8;

static_assert(offsetof(VarHeapAppendPayload, slot) == kVarHeapAppendSlotOffset);
static_assert(offsetof(VarHeapAppendPayload, reserved) == kVarHeapAppendReservedOffset);
static_assert(offsetof(VarHeapAppendPayload, value_len) == kVarHeapAppendValueLenOffset);
static_assert(sizeof(VarHeapAppendPayload) == kVarHeapAppendFixedSize);

struct DecodedVarHeapAppend {
    VarHeapAppendPayload fields;
    std::span<const std::byte> value;  // view into the caller's buffer
};

// `fields.value_len` is ignored on encode - it is set from `value.size()`,
// so the two can never disagree on disk.
StatusOr<std::size_t> EncodeVarHeapAppend(std::span<std::byte> out,
                                           const VarHeapAppendPayload& fields,
                                           std::span<const std::byte> value);
StatusOr<DecodedVarHeapAppend> DecodeVarHeapAppend(std::span<const std::byte> in);

// ---- VARHEAP_RELEASE -----------------------------------------------------
//
// One spilled value let go: the slot named here is tombstoned on the
// envelope's `page_id`, and the value's bytes become dead
// (`instructions/v2.5.0/varchar-char-architecture.md` §4.5).
//
// **The value is not in the payload, and that is the point.** A release
// destroys information rather than creating it, so unlike VARHEAP_APPEND
// there is nothing to reconstruct - the slot number is the whole record,
// which is why this is `SLOT_RETIRE`-shaped and not `VARHEAP_APPEND`-shaped.
// What a release does and does not touch is stated once, on
// `varheap::PageRelease`.

struct VarHeapReleasePayload {
    std::uint16_t slot;
};

inline constexpr std::size_t kVarHeapReleaseSlotOffset = 0;
inline constexpr std::size_t kVarHeapReleasePayloadSize = 2;

static_assert(offsetof(VarHeapReleasePayload, slot) == kVarHeapReleaseSlotOffset);

StatusOr<std::size_t> EncodeVarHeapRelease(std::span<std::byte> out,
                                            const VarHeapReleasePayload& fields);
StatusOr<VarHeapReleasePayload> DecodeVarHeapRelease(std::span<const std::byte> in);

// ---- INDEX_INSERT --------------------------------------------------------
//
// One entry appended to one secondary-index leaf (docs/spec/index.md §12.1).
// The record's `page_id` names the leaf, and the leaf's own header carries
// the widths - so redo needs neither the index's oid nor its layout, and
// there is no second place for either to be wrong.

struct IndexInsertPayload {
    std::uint16_t slot;       // the sorted position the entry took
    std::uint16_t entry_len;  // bytes of entry that follow
};

inline constexpr std::size_t kIndexInsertSlotOffset = 0;
inline constexpr std::size_t kIndexInsertEntryLenOffset = 2;
// 2+2 = 4; entry bytes begin here.
inline constexpr std::size_t kIndexInsertFixedSize = 4;

static_assert(offsetof(IndexInsertPayload, slot) == kIndexInsertSlotOffset);
static_assert(offsetof(IndexInsertPayload, entry_len) == kIndexInsertEntryLenOffset);
static_assert(sizeof(IndexInsertPayload) == kIndexInsertFixedSize);

struct DecodedIndexInsert {
    IndexInsertPayload fields;
    std::span<const std::byte> entry;  // view into the caller's buffer
};

// `fields.entry_len` is ignored on encode - it is set from `entry.size()`,
// so the two can never disagree on disk.
StatusOr<std::size_t> EncodeIndexInsert(std::span<std::byte> out,
                                         const IndexInsertPayload& fields,
                                         std::span<const std::byte> entry);
StatusOr<DecodedIndexInsert> DecodeIndexInsert(std::span<const std::byte> in);

// ---- HEAP_DELETE_MARK ----------------------------------------------------
//
// The whole of DELETE in the no-xmax model (wal.md section 5.1): a slot flag
// plus the deleter's id. No tuple bytes move, so none are logged.

struct HeapDeleteMarkPayload {
    std::uint64_t trx_id;  // the deleter
    std::uint16_t slot;
};

inline constexpr std::size_t kDeleteMarkTrxIdOffset = 0;
inline constexpr std::size_t kDeleteMarkSlotOffset = 8;
inline constexpr std::size_t kDeleteMarkPayloadSize = 10;

static_assert(offsetof(HeapDeleteMarkPayload, trx_id) == kDeleteMarkTrxIdOffset);
static_assert(offsetof(HeapDeleteMarkPayload, slot) == kDeleteMarkSlotOffset);

StatusOr<std::size_t> EncodeHeapDeleteMark(std::span<std::byte> out,
                                           const HeapDeleteMarkPayload& fields);
StatusOr<HeapDeleteMarkPayload> DecodeHeapDeleteMark(std::span<const std::byte> in);

// ---- HEAP_DELETE_UNMARK --------------------------------------------------
//
// Rollback's compensation for a DELETE (record.hpp says why it is a type of
// its own and not a flag).
//
// It carries `undo_ptr` where HEAP_DELETE_MARK does not, and that is not
// symmetry for its own sake: `PageView::ClearDeleteMark` restores the
// tuple's writer *and* its version-chain link, because clearing the mark
// puts the row back under the version that preceded the delete. A record
// carrying only the writer would restore half the header and leave the
// chain pointing at the undo record of a change that no longer happened.
struct HeapDeleteUnmarkPayload {
    std::uint64_t trx_id;     // the writer to restore - the pre-delete one
    std::uint64_t undo_ptr;   // and its version-chain link
    std::uint16_t slot;
};

inline constexpr std::size_t kDeleteUnmarkTrxIdOffset = 0;
inline constexpr std::size_t kDeleteUnmarkUndoPtrOffset = 8;
inline constexpr std::size_t kDeleteUnmarkSlotOffset = 16;
inline constexpr std::size_t kDeleteUnmarkPayloadSize = 18;

static_assert(offsetof(HeapDeleteUnmarkPayload, trx_id) == kDeleteUnmarkTrxIdOffset);
static_assert(offsetof(HeapDeleteUnmarkPayload, undo_ptr) == kDeleteUnmarkUndoPtrOffset);
static_assert(offsetof(HeapDeleteUnmarkPayload, slot) == kDeleteUnmarkSlotOffset);

StatusOr<std::size_t> EncodeHeapDeleteUnmark(std::span<std::byte> out,
                                             const HeapDeleteUnmarkPayload& fields);
StatusOr<HeapDeleteUnmarkPayload> DecodeHeapDeleteUnmark(std::span<const std::byte> in);

// ---- SLOT_RETIRE ---------------------------------------------------------
//
// Physical retirement, deliberately a different record from the delete-mark
// above.
//
// **Who owns it depends on who emitted it** (docs/spec/txn.md section 6's
// amendment): a rollback compensation is owned by the aborting transaction -
// kNoTxnId there would hide the rollback from recovery's analysis. So:
//
//   emitted by rollback     the aborting transaction's id
//   emitted by a purge pass kNoTxnId
//
// Several emit at `kNoTxnId`: the catalog's own retires (`LogCatRetire` at
// `kBootstrapXid` - the mark sweep, `sys.cabins`' drop, a non-transactional
// catalog delete), `sys.assertions`' drop of a live row
// (`exec::LogSlotRetire`) and the engine's retire of a delete-marked row
// (`exec/tombstone_retire.hpp`, `exec::PurgeKey`). Every
// other SLOT_RETIRE is a rollback compensation (`txn/row_compensation.cpp`,
// called by `txn/manager.cpp` and `txn/recovery_undo.cpp`).

struct SlotRetirePayload {
    std::uint16_t slot;
};

inline constexpr std::size_t kSlotRetireSlotOffset = 0;
inline constexpr std::size_t kSlotRetirePayloadSize = 2;

static_assert(offsetof(SlotRetirePayload, slot) == kSlotRetireSlotOffset);

StatusOr<std::size_t> EncodeSlotRetire(std::span<std::byte> out, const SlotRetirePayload& fields);
StatusOr<SlotRetirePayload> DecodeSlotRetire(std::span<const std::byte> in);

// ---- UNDO_WRITE ----------------------------------------------------------
//
// An append to an undo page (the envelope's page_id). The payload is the
// before-image plus the chain link - the *prior* writer and the prior
// undo_ptr - which is what lets a reader reconstruct validity intervals with
// no xmax stored anywhere (wal.md sections 5.1, 5.2).
//
// `offset` is a byte offset within the undo page (layout: txn/undo_page.hpp):
// this codec describes the bytes written, not where the allocator put them.

struct UndoWritePayload {
    std::uint64_t prior_trx_id;    // writer of the version being superseded
    std::uint64_t prior_undo_ptr;  // its own predecessor; 0 ends the chain
    std::uint16_t offset;          // byte offset within the undo page
    // Bytes of the undo record's **tail** that follow - its bytes from
    // `target_page_id` onward, not the bare before-image
    // (docs/spec/txn.md section 3.5). So this is
    // `txn::kUndoRecordTailHeaderSize + image_len`, and the fields naming
    // *which tuple* the image belongs to are inside it. Encode/decode the
    // tail through txn::EncodeUndoRecordTail / DecodeUndoRecordTail; there
    // is one shape and one pair of functions for it.
    std::uint16_t tail_len;
};

inline constexpr std::size_t kUndoPriorTrxIdOffset = 0;
inline constexpr std::size_t kUndoPriorUndoPtrOffset = 8;
inline constexpr std::size_t kUndoOffsetOffset = 16;
inline constexpr std::size_t kUndoTailLenOffset = 18;
inline constexpr std::size_t kUndoWriteFixedSize = 20;

static_assert(offsetof(UndoWritePayload, prior_trx_id) == kUndoPriorTrxIdOffset);
static_assert(offsetof(UndoWritePayload, prior_undo_ptr) == kUndoPriorUndoPtrOffset);
static_assert(offsetof(UndoWritePayload, offset) == kUndoOffsetOffset);
static_assert(offsetof(UndoWritePayload, tail_len) == kUndoTailLenOffset);

struct DecodedUndoWrite {
    UndoWritePayload fields;
    // The record tail, per the field note above - feed it to
    // txn::DecodeUndoRecordTail rather than treating it as an image.
    std::span<const std::byte> tail;
};

StatusOr<std::size_t> EncodeUndoWrite(std::span<std::byte> out, const UndoWritePayload& fields,
                                      std::span<const std::byte> image);
StatusOr<DecodedUndoWrite> DecodeUndoWrite(std::span<const std::byte> in);

// ---- UPDATE_ROW ----------------------------------------------------------
//
// An update's undo append and row record as one record (WAL-AE-001, proof
// `instructions/v3.6.0/wal-ae-001-s1-proof.md` §3). The envelope's
// `page_id` is the **data page** and its `txn_id` the writer; the payload
// carries the undo part and the row part, and a field the two share is
// written once:
//
//   offset 0  undo_page_id      u32  the UNDO_WRITE envelope's page_id
//          4  undo_offset       u16  UndoWritePayload::offset
//          6  slot              u16  HeapWritePayload::slot, the tail's target_slot
//          8  tuple_len         u16  the tuple's and the before-image's length
//         10  undo_type         u8   the tail's type; kOverwrite only
//         11  undo_flags        u8   the tail's
//         12  undo_reserved     u16  the tail's
//         14  zero              u16  0, so the 8-byte fields are aligned
//         16  prior_trx_id      u64  UndoWritePayload::prior_trx_id
//         24  prior_undo_ptr    u64  UndoWritePayload::prior_undo_ptr
//         32  txn_prev_undo_ptr u64  the tail's
//         40  tuple_key         u64  the tail's
//         48  before-image      tuple_len bytes
//             new tuple         tuple_len bytes
//
// Rebuilt, not carried: both records' `trx_id` (the envelope's), the row's
// `undo_ptr` (`undo_page_id << 16 | undo_offset`), the tail's
// `target_page_id` (the envelope's page) and `image_len` and `tail_len`
// (from `tuple_len`: a row's size is a schema constant, invariant 13, so
// the before-image and the new tuple are one length). `wal::SplitUpdateRow`
// (`redo.hpp`) is the one rebuild.

struct UpdateRowFields {
    PageId undo_page_id;
    std::uint16_t undo_offset;
    std::uint16_t slot;
    std::uint16_t tuple_len;  // set from the images on encode
    std::uint8_t undo_type;
    std::uint8_t undo_flags;
    std::uint16_t undo_reserved;
    std::uint64_t prior_trx_id;
    std::uint64_t prior_undo_ptr;
    std::uint64_t txn_prev_undo_ptr;
    std::uint64_t tuple_key;
};

inline constexpr std::size_t kUpdateRowUndoPageOffset = 0;
inline constexpr std::size_t kUpdateRowUndoOffsetOffset = 4;
inline constexpr std::size_t kUpdateRowSlotOffset = 6;
inline constexpr std::size_t kUpdateRowTupleLenOffset = 8;
inline constexpr std::size_t kUpdateRowUndoTypeOffset = 10;
inline constexpr std::size_t kUpdateRowUndoFlagsOffset = 11;
inline constexpr std::size_t kUpdateRowUndoReservedOffset = 12;
inline constexpr std::size_t kUpdateRowZeroOffset = 14;
inline constexpr std::size_t kUpdateRowPriorTrxIdOffset = 16;
inline constexpr std::size_t kUpdateRowPriorUndoPtrOffset = 24;
inline constexpr std::size_t kUpdateRowTxnPrevUndoPtrOffset = 32;
inline constexpr std::size_t kUpdateRowTupleKeyOffset = 40;
// 4+2+2+2+1+1+2 = 14, two zero bytes to 16, then four u64s: 48. The images
// start 8-aligned.
inline constexpr std::size_t kUpdateRowFixedSize = 48;

constexpr std::size_t UpdateRowSize(std::size_t tuple_len) noexcept {
    return kUpdateRowFixedSize + 2 * tuple_len;
}

struct DecodedUpdateRow {
    UpdateRowFields fields;
    std::span<const std::byte> before;  // views into the caller's buffer
    std::span<const std::byte> tuple;
};

// `fields.tuple_len` is ignored on encode and set from `tuple.size()`; a
// `before` of another length is refused InvalidArgument, as are a 48-bit
// field above 48 bits and an image longer than a u16 length.
StatusOr<std::size_t> EncodeUpdateRow(std::span<std::byte> out, const UpdateRowFields& fields,
                                      std::span<const std::byte> before,
                                      std::span<const std::byte> tuple);
// Refuses `Corruption` for anything that is not exactly one encoding: a
// payload shorter than `UpdateRowSize(tuple_len)` or longer than its record
// alignment, a nonzero byte in the padding or at `kUpdateRowZeroOffset`, a
// `prior_trx_id` above 48 bits, an `undo_page_id` of 0 or kInvalidPageId.
// The checks that need the envelope or the undo record's own rules are
// `SplitUpdateRow`'s. `rebuilt` is a packed record's payload as
// `AsRowRecord` rebuilt it, which is its size exactly, never padded.
StatusOr<DecodedUpdateRow> DecodeUpdateRow(std::span<const std::byte> in, bool rebuilt = false);

// ---- FULL_PAGE_IMAGE -----------------------------------------------------
//
// The whole page, verbatim, for the first modification of a headered page
// after each checkpoint (wal.md section 10). No fixed prefix: the page id is
// the envelope's, and the length is kPageSize by definition. kPageSize is a
// multiple of the record alignment, so an FPI record never carries padding.

inline constexpr std::size_t kFullPageImagePayloadSize = kPageSize;
static_assert(kFullPageImagePayloadSize % kRecordAlignment == 0);

StatusOr<std::size_t> EncodeFullPageImage(std::span<std::byte> out,
                                          std::span<const std::byte, kPageSize> page);
StatusOr<std::span<const std::byte>> DecodeFullPageImage(std::span<const std::byte> in);

// ---- PACKED_PAGE_IMAGE ---------------------------------------------------
//
// The write fetch's image with its zero bytes left out (DH, wal.md section
// 10). A page of fixed-length rows is mostly the zero high bytes of small
// integers and of 48-bit ids, scattered through it, so what is left out is
// zero *bytes*, word by word, not a free region. Nothing but a zero is ever
// omitted, so the page rebuilt is the page logged, byte for byte, whatever
// its type (DH-R1).
//
//   offset 0  packed_len  u16  bytes of the body
//          2  format      u8   kPackedImageZeroWords, or kPackedImageCoded
//                              (below); any other is refused
//          3  reserved    u8   0
//          4  reserved    u32  0; format 2's two fields
//          8  body        packed_len bytes
//             then the envelope's alignment padding, zeros
//
// Body, format 1. A bitmap of `kPackedImageWords` bits - bit `w % 8` of byte
// `w / 8` is set when the page's 8-byte word `w` holds a nonzero byte - and
// then, for each such word in ascending order, a mask byte (bit `b` set when
// byte `b` of the word is nonzero; never 0) and the word's nonzero bytes in
// ascending order. A word is a position, bytes `[8w, 8w + 8)` of the page,
// never an integer: the format has no byte order.
//
// The length is carried because a decoded record's payload runs to its
// aligned end (`DecodeRecord`). The decoder refuses everything that is not
// exactly one encoding of one page (DH-R2): another format, a nonzero
// reserved field, a length that is not the payload's, a mask of 0, a stored
// byte of 0, a body that ends early or late.

struct PackedPageImagePrefix {
    std::uint16_t packed_len;
    std::uint8_t format;
    std::uint8_t reserved8;
    std::uint32_t reserved32;
};
inline constexpr std::size_t kPackedImageLenOffset = 0;
inline constexpr std::size_t kPackedImageFormatOffset = 2;
inline constexpr std::size_t kPackedImageReserved8Offset = 3;
inline constexpr std::size_t kPackedImageReserved32Offset = 4;
inline constexpr std::size_t kPackedImagePrefixSize = 8;
static_assert(offsetof(PackedPageImagePrefix, packed_len) == kPackedImageLenOffset);
static_assert(offsetof(PackedPageImagePrefix, format) == kPackedImageFormatOffset);
static_assert(offsetof(PackedPageImagePrefix, reserved8) == kPackedImageReserved8Offset);
static_assert(offsetof(PackedPageImagePrefix, reserved32) == kPackedImageReserved32Offset);
static_assert(sizeof(PackedPageImagePrefix) == kPackedImagePrefixSize);

inline constexpr std::uint8_t kPackedImageZeroWords = 1;
// **Format 2: format 1's body under a byte code** (`byte_code.hpp`), made of
// the page or of the page with each byte XORed with the one `stride` before
// it - the row above it, on a page of one relation's fixed-length rows, or the
// entry before it, on a tree's page of one-width entries - so that what
// neighbours share is a zero and is left out. The prefix's
// last word is `[body_len:u16 | stride:u16]`: the length of format 1's body,
// and the distance, 0 for none. `packed_len` counts the coded bytes.
//
// Everything the rebuild needs is in the record, as format 1's is: the code
// is undone, then the words are laid by format 1's decoder with its
// refusals, then the XOR is undone from the front, each byte by one already
// rebuilt. A page that is not of rows only packs worse for its stride, and
// is then logged without one.
inline constexpr std::uint8_t kPackedImageCoded = 2;
inline constexpr std::size_t kPackedImageBodyLenOffset = 4;
inline constexpr std::size_t kPackedImageStrideOffset = 6;
// 8-byte words in a page, and the bytes of the bitmap that names them.
inline constexpr std::size_t kPackedImageWordSize = 8;
inline constexpr std::size_t kPackedImageWords = kPageSize / kPackedImageWordSize;  // 1,024
inline constexpr std::size_t kPackedImageBitmapSize = kPackedImageWords / 8;        // 128
static_assert(kPageSize % kPackedImageWordSize == 0 && kPackedImageWords % 8 == 0);
// Format 1's body of a page with no zero byte, which only format 2 carries.
inline constexpr std::size_t kPackedImageMaxBody =
    kPackedImageBitmapSize + kPackedImageWords * (1 + kPackedImageWordSize);  // 9,344
// The largest payload a packed image is logged with: one alignment unit
// under the page, so a packed record is always a shorter record than the
// verbatim one. A page that packs to more is logged as FULL_PAGE_IMAGE.
inline constexpr std::size_t kPackedImageMaxPayload = kPageSize - kRecordAlignment;

// Packs `page` into `out`, which holds at least `kPackedImageMaxPayload`
// bytes, and returns the payload's size - or 0 when the page does not pack
// into that, and nothing of `out` is to be read. The fit is asked a word at
// a time, for a whole word's nine bytes, so a page that would pack to
// within eight bytes of the limit may be answered 0 as well; either answer
// is a correct image.
std::size_t EncodePackedPageImage(std::span<const std::byte, kPageSize> page,
                                  std::span<std::byte> out) noexcept;
// The same contract, in whichever format is the shorter: what the write
// fetch's image and a split's pages are logged as.
std::size_t EncodeShortestPageImage(std::span<const std::byte, kPageSize> page,
                                    std::span<std::byte> out) noexcept;
// Rebuilds a page of either format into `page`, every byte of it. On a refusal `page` holds
// nothing to keep: the caller unpacks into a buffer of its own and lays the
// image only on OK.
Status DecodePackedPageImage(std::span<const std::byte> in, std::span<std::byte, kPageSize> page);

// ---- BTREE_SPLIT ---------------------------------------------------------
//
// Every page one B+ tree split writes, as full images, in one record
// (BD-R12, record.hpp's kBtreeSplit):
//
//   [ nr_pages:u32 | reserved:u32 = 0 ]
//   nr_pages x [ page_id:u32 | reserved:u32 = 0 | kPageSize bytes ]
//
// Each entry is a multiple of the record alignment, so the record carries
// no padding. A split writes at most two pages per level and a new root, so
// the count is small; zero pages, or a length that disagrees with the
// count, is Corruption.

inline constexpr std::size_t kBtreeSplitFixedSize = 8;
inline constexpr std::size_t kBtreeSplitEntrySize = 8 + kPageSize;
static_assert(kBtreeSplitFixedSize % kRecordAlignment == 0);
static_assert(kBtreeSplitEntrySize % kRecordAlignment == 0);

constexpr std::size_t BtreeSplitSize(std::size_t nr_pages) noexcept {
    return kBtreeSplitFixedSize + nr_pages * kBtreeSplitEntrySize;
}

// The most pages one BTREE_SPLIT carries: the deepest split
// (`storage::kMaxStructuralChanges` and `index::kMaxIndexChanges`, both
// 2 x kMaxBtreeDepth + 1 = 33) and the anchor a root growth images, 34.
// Each tree asserts its bound against this where it logs; the stream's
// floors (`stream.hpp`) are sized from it, so a split's record is never
// refused for its size. More is refused at encode and is Corruption at
// decode.
inline constexpr std::size_t kMaxBtreeSplitPages = 34;

struct BtreeSplitImage {
    PageId page_id = kInvalidPageId;
    std::span<const std::byte> image;  // kPageSize bytes
};

StatusOr<std::size_t> EncodeBtreeSplit(std::span<std::byte> out,
                                       std::span<const BtreeSplitImage> images);
StatusOr<std::vector<BtreeSplitImage>> DecodeBtreeSplit(std::span<const std::byte> in);

// ---- PACKED_BTREE_SPLIT (FY) ---------------------------------------------
//
// BTREE_SPLIT's pages, each packed by PACKED_PAGE_IMAGE's own encoder where
// it packs smaller and verbatim where it does not, in one record (FY-R3: no
// second pack; BD-R12: one record, one CRC):
//
//   [ nr_pages:u32 | reserved:u32 = 0 ]
//   nr_pages x [ page_id:u32 | form:u8 | reserved:u8 = 0 | reserved:u16 = 0 | body ]
//
//   form 0, verbatim: body is the page, kPageSize bytes.
//   form 1, packed:   body is a PACKED_PAGE_IMAGE payload - its 8-byte
//                     prefix, whose `packed_len` sizes it, then its body -
//                     and zeros to the next kRecordAlignment boundary.
//
// A packed entry is at most `8 + kPackedImageMaxPayload` bytes, one alignment
// unit under a verbatim one, so the record is never longer than kind 30's of
// the same pages (FY-R6) and the stream's floors hold it. The decoder refuses
// everything that is not exactly one encoding of its pages (FY-R2): a count
// of 0 or above kMaxBtreeSplitPages, a nonzero reserved field, a form it does
// not know, an entry that runs past the payload or bytes after the last, a
// packed body DecodePackedPageImage refuses, and a record that packs no page
// (the writer logs that split as kind 30).

inline constexpr std::size_t kPackedSplitFixedSize = 8;
inline constexpr std::size_t kPackedSplitEntryHeaderSize = 8;
inline constexpr std::uint8_t kSplitPageVerbatim = 0;
inline constexpr std::uint8_t kSplitPagePacked = 1;
static_assert(kPackedSplitFixedSize % kRecordAlignment == 0);
static_assert(kPackedSplitEntryHeaderSize % kRecordAlignment == 0);
static_assert(kPackedSplitEntryHeaderSize + kPackedImageMaxPayload < kBtreeSplitEntrySize);

// Encodes `images` into `out`, which holds at least
// `BtreeSplitSize(images.size())` bytes, and answers the payload's size. The
// count bounds are kind 30's. **A size of `BtreeSplitSize(images.size())`
// means no page packed**, and the payload is then kind 30's byte for byte
// (`[count | 0]`, and `page_id | form 0 | 0 | 0` is kind 30's
// `page_id | reserved`): the caller logs it as kind 30, encoding nothing
// again. Every packed entry is shorter than a verbatim one, so any smaller
// size carries at least one packed page.
StatusOr<std::size_t> EncodePackedBtreeSplit(std::span<std::byte> out,
                                             std::span<const BtreeSplitImage> images);
// Rebuilds every page into `pages` (resized to `nr_pages x kPageSize`) and
// answers the images, which point into it. On a refusal no image is
// answered, so a caller that applies only on OK lays no page (FY-R2).
// `needs_a_packed_page` refuses a list none of whose pages packed, which
// kind 37 never is (it is logged as kind 30); BTREE_UNLINK's one form may be.
StatusOr<std::vector<BtreeSplitImage>> DecodePackedBtreeSplit(std::span<const std::byte> in,
                                                              std::vector<std::byte>& pages,
                                                              bool needs_a_packed_page = true);

constexpr bool IsBtreeSplitRecord(RecordType type) noexcept {
    return type == RecordType::kBtreeSplit || type == RecordType::kPackedBtreeSplit;
}
// **A record whose payload is a page list**: either split kind, and
// BTREE_UNLINK (44), whose list is the split's packed one. Redo lays each
// page through its own gates, analysis notes each dirty and a backup's log
// check counts each whole, the same for all three (BD-R12; BTREE-AB-001 F3).
constexpr bool IsPageListRecord(RecordType type) noexcept {
    return IsBtreeSplitRecord(type) || type == RecordType::kBtreeUnlink;
}
// The pages of a page-list kind: kind 30's images point into `in`, kinds
// 37's and 44's into `pages`. `type` is one IsPageListRecord admits.
StatusOr<std::vector<BtreeSplitImage>> DecodeSplitPages(RecordType type,
                                                        std::span<const std::byte> in,
                                                        std::vector<std::byte>& pages);

// ---- The packed row records (GA) -----------------------------------------
//
// PACKED_HEAP_INSERT, PACKED_HEAP_OVERWRITE, PACKED_BTREE_INSERT and
// PACKED_UNDO_WRITE: the payload of the row kind each stands beside, whole -
// its fixed fields, an undo append's tail header, the tuple image - with its
// zero bytes left out by PACKED_PAGE_IMAGE's scheme at a payload's size.
// Nothing but a zero is ever omitted, so the payload rebuilt is the row
// kind's payload, byte for byte (GA-R3), and the row kind's decoder and
// applier read it as they read a verbatim one. `WalManager::AppendRow` is
// the one writer and `AsRowRecord` the one step every reader takes.
//
//   offset 0  raw_len   u16  bytes of the row kind's payload; never 0
//          2  format    u8   kPackedRowZeroWords; any other is refused
//          3  reserved  u8   0
//          4  body
//             then the envelope's alignment padding, zeros
//
// Body, format 1. `raw_len` cuts the payload into `ceil(raw_len / 8)` words,
// word `w` its bytes `[8w, min(8w + 8, raw_len))` - the last may be short. A
// bitmap of `ceil(words / 8)` bytes - bit `w % 8` of byte `w / 8` set when
// word `w` holds a nonzero byte, every bit past the last word 0 - and then,
// for each such word in ascending order, a mask byte (bit `b` set when byte
// `b` of the word is nonzero; never 0, and never a bit at or past the word's
// length) and the word's nonzero bytes in ascending order. A word is a
// position, never an integer: the format has no byte order.
//
// The body carries no length of its own: `raw_len` fixes the bitmap, the
// bitmap the words and each mask its bytes, so the decoder knows where the
// body ends and what follows must be the envelope's padding. It refuses
// everything that is not exactly one encoding of one payload (GA-R5):
// another format, a nonzero reserved byte, a `raw_len` of 0, a body that
// ends inside its bitmap or a word, a bitmap bit past the last word, a mask
// of 0 or one naming a byte past `raw_len`, a stored byte of 0, a tail that
// is a whole alignment unit or holds a nonzero byte, and a record that is
// not shorter than the verbatim record of the same payload (the encoder
// answers 0 for that payload). The tail rule makes the encoding unique for
// an `in` padded to the alignment, which is what `DecodeRecord` hands back.

inline constexpr std::size_t kPackedRowRawLenOffset = 0;
inline constexpr std::size_t kPackedRowFormatOffset = 2;
inline constexpr std::size_t kPackedRowReservedOffset = 3;
inline constexpr std::size_t kPackedRowPrefixSize = 4;
inline constexpr std::uint8_t kPackedRowZeroWords = 1;
inline constexpr std::size_t kPackedRowWordSize = kPackedImageWordSize;  // one scheme, one word
// The longest payload a packed row record rebuilds: `raw_len` is 16 bits.
// A row kind's payload is under a page, so every one fits.
inline constexpr std::size_t kMaxPackedRowRawLen = 0xFFFF;

// The packed kind that stands beside a row kind, or kInvalid for a kind
// that has none.
constexpr RecordType PackedRowKindOf(RecordType row_kind) noexcept {
    switch (row_kind) {
        case RecordType::kHeapInsert: return RecordType::kPackedHeapInsert;
        case RecordType::kHeapOverwrite: return RecordType::kPackedHeapOverwrite;
        case RecordType::kBtreeInsert: return RecordType::kPackedBtreeInsert;
        case RecordType::kUndoWrite: return RecordType::kPackedUndoWrite;
        case RecordType::kUpdateRow: return RecordType::kPackedUpdateRow;
        default: return RecordType::kInvalid;
    }
}
// The row kind a packed kind rebuilds the payload of, or kInvalid for a
// kind that is not a packed row record.
constexpr RecordType RowKindOfPacked(RecordType packed) noexcept {
    switch (packed) {
        case RecordType::kPackedHeapInsert: return RecordType::kHeapInsert;
        case RecordType::kPackedHeapOverwrite: return RecordType::kHeapOverwrite;
        case RecordType::kPackedBtreeInsert: return RecordType::kBtreeInsert;
        case RecordType::kPackedUndoWrite: return RecordType::kUndoWrite;
        case RecordType::kPackedUpdateRow: return RecordType::kUpdateRow;
        default: return RecordType::kInvalid;
    }
}
constexpr bool IsPackedRowRecord(RecordType type) noexcept {
    return RowKindOfPacked(type) != RecordType::kInvalid;
}

// ---- DELTA_UPDATE_ROW (45) -------------------------------------------------
//
// An UPDATE_ROW payload is 48 fixed bytes, the before-image and the new
// tuple, the two images one length (`UpdateRowSize`). The delta form is that
// payload with every byte of the new tuple XORed with the byte of the
// before-image at the same offset, then packed as a row kind's payload is
// (`EncodePackedRowPayload`): a byte the update left alone is a zero and is
// left out. XOR with the before-image is its own inverse, and the
// before-image travels in the same record, so the rebuild reads nothing but
// the record. It is not one of the packed row kinds (`PackedRowKindOf` and
// `RowKindOfPacked` do not name it): its unpacked payload is not a row
// kind's until the XOR is undone.
//
// An update's record in any of its three forms.
constexpr bool IsUpdateRowRecord(RecordType type) noexcept {
    return type == RecordType::kUpdateRow || type == RecordType::kPackedUpdateRow ||
           type == RecordType::kDeltaUpdateRow;
}
// XORs the new tuple of the UPDATE_ROW payload `payload` with its
// before-image, in place: applied to an UPDATE_ROW payload it gives the
// delta form's unpacked payload, and applied to that it gives the UPDATE_ROW
// payload back. `payload` must be exactly `UpdateRowSize(tuple_len)` bytes
// for the `tuple_len` it carries; any other size is refused `Corruption` and
// nothing is changed.
Status XorUpdateRowTuple(std::span<std::byte> payload);
// The delta form of the UPDATE_ROW payload `raw`, packed into `out`: the
// packed size, or 0 where `raw` is not an exact UPDATE_ROW payload, does not
// fit `scratch` (which must hold `raw.size()` bytes), or does not pack
// shorter than verbatim (`EncodePackedRowPayload`'s own refusals).
std::size_t EncodeDeltaUpdateRowPayload(std::span<const std::byte> raw,
                                        std::span<std::byte> scratch,
                                        std::span<std::byte> out) noexcept;

// Packs a row kind's payload `raw` into `out`, which holds at least
// `AlignToRecord(raw.size())` bytes, and returns the packed payload's size -
// or 0 when its record would not be shorter than the verbatim record of
// `raw`, and nothing of `out` is to be read: the caller logs `raw` as its
// row kind. The fit is asked a word at a time, for a whole word's nine
// bytes, so a payload that would pack to within eight bytes of the limit
// may be answered 0 as well; either answer is a correct record.
//
// `max_size` is the longest packed payload the caller has a use for: a
// longer one is answered 0 too, and the packing stops once it is certain.
// Every other answer, and every byte of it, is what it is without one.
std::size_t EncodePackedRowPayload(
    std::span<const std::byte> raw, std::span<std::byte> out,
    std::size_t max_size = std::numeric_limits<std::size_t>::max()) noexcept;
// Rebuilds the row kind's payload into `raw` (resized to `raw_len`), every
// byte of it. On a refusal `raw` holds nothing to keep, so a caller that
// applies only on OK changes no page (GA-R5).
Status DecodePackedRowPayload(std::span<const std::byte> in, std::vector<std::byte>& raw);

// **A record as its row kind** (GA-R6): a packed row record with its payload
// rebuilt into `buf` and its kind the row kind it stands beside - the rest of
// its envelope as logged, `total_len` and `crc32c` the packed record's - and
// any other record as it is, `buf` untouched. Every reader of a row record or
// an undo append takes the record through this first - redo, analysis, a
// test that reads a log - so the row kind's decoder and applier are the only
// ones there are. The rebuilt payload is `raw_len` bytes exactly, where a
// verbatim one arrives padded to the record alignment; the row kinds'
// decoders read their own lengths and take either. A packed record that does
// not decode is the refusal `DecodePackedRowPayload` gives (GA-R5). **A
// DELTA_UPDATE_ROW is handed back as the UPDATE_ROW it stands for**: unpacked
// the same way, then its new tuple XORed with its before-image
// (`XorUpdateRowTuple`), a payload of the wrong size refused `Corruption`.
StatusOr<DecodedRecord> AsRowRecord(const DecodedRecord& record, std::vector<std::byte>& buf);

// ---- CHECKPOINT_BEGIN ----------------------------------------------------
//
// The two tables recovery's analysis phase starts from (wal.md sections 11,
// 12): which transactions were live, and which pages were dirty with the LSN
// each first became dirty at. Both are variable-length, so both are counted.

struct CheckpointDirtyPage {
    PageId page_id;
    Lsn rec_lsn;  // oldest LSN that must be replayed to make the page whole
};

// One live transaction, as a checkpoint records it.
//
// `last_undo_ptr` (RV10) is the **head of the transaction's undo chain**,
// which recovery's undo phase walks to learn what a loser wrote: a page
// written back before this checkpoint puts an uncommitted write outside the
// WAL replay range, so without the chain it would survive undo.
//
// `kNoUndoPtr` (0) is legal and means the transaction had written nothing
// when the checkpoint ran. Undo owes such a transaction no compensation.
struct CheckpointActiveTxn {
    std::uint64_t txn_id;
    std::uint64_t last_undo_ptr;
};

inline constexpr std::size_t kCheckpointTxnCountOffset = 0;
inline constexpr std::size_t kCheckpointDirtyCountOffset = 4;
inline constexpr std::size_t kCheckpointBeginFixedSize = 8;
// Then `txn_count` entries of:
inline constexpr std::size_t kActiveTxnIdOffset = 0;
inline constexpr std::size_t kActiveTxnLastUndoPtrOffset = 8;
inline constexpr std::size_t kActiveTxnEntrySize = 16;
// then `dirty_count` entries of:
inline constexpr std::size_t kDirtyPageIdOffset = 0;
inline constexpr std::size_t kDirtyRecLsnOffset = 4;
inline constexpr std::size_t kDirtyEntrySize = 12;

// **The pending leaves** (BTREE-AB-001 Q6 (a), `wal.md` §11 step 1): the
// btree leaves unlinked (`BTREE_UNLINK`) and not yet freed, as core 0's
// list stood. A trailing section, present only when the list is not empty:
// a `u32` count, then `count` entries of a page id and its unlink record's
// LSN. A begin record without it lists none, and a build that predates it
// reads the tables before it and ignores the rest.
struct CheckpointPendingLeaf {
    PageId page_id;
    Lsn unlink_lsn;
};
inline constexpr std::size_t kPendingLeafCountSize = 4;
inline constexpr std::size_t kPendingLeafPageIdOffset = 0;
inline constexpr std::size_t kPendingLeafLsnOffset = 4;
inline constexpr std::size_t kPendingLeafEntrySize = 12;

struct DecodedCheckpointBegin {
    std::vector<CheckpointActiveTxn> active_txns;
    std::vector<CheckpointDirtyPage> dirty_pages;
    std::vector<CheckpointPendingLeaf> pending_leaves;
};

// Bytes these tables need, so a caller can size its buffer before
// deciding whether the checkpoint record fits the segment.
std::size_t CheckpointBeginSize(std::size_t txn_count, std::size_t dirty_count,
                                std::size_t pending_count = 0) noexcept;

StatusOr<std::size_t> EncodeCheckpointBegin(
    std::span<std::byte> out, std::span<const CheckpointActiveTxn> active_txns,
    std::span<const CheckpointDirtyPage> dirty_pages,
    std::span<const CheckpointPendingLeaf> pending_leaves = {});
StatusOr<DecodedCheckpointBegin> DecodeCheckpointBegin(std::span<const std::byte> in);

// ---- CHECKPOINT_END ------------------------------------------------------
//
// The snapshot's redo start - min(rec_lsn) over the dirty table, or the
// checkpoint's own LSN when nothing was dirty. Recovery reads the redo start
// from the superblock anchor, where a bounded landing's differs from this
// one (`Checkpointer::BoundedAnchorRecord`); no reader consumes this field.

//
// **A wall-clock mark rides after it** (ED-S1, `docs/spec/backup.md` B14a):
// the Unix time in microseconds read just before the record is appended,
// which a recovery to a time resolves against. It is a trailing field, so
// no record kind and no superblock moved: every decoder reads `>=` its
// size (`CheckInputSize`), a build that predates it reads the first 8 bytes
// and ignores the rest, and a pre-ED record of 8 bytes decodes with
// `wall_time_us` 0 - "no mark".
struct CheckpointEndPayload {
    Lsn redo_start_lsn;
    std::uint64_t wall_time_us = 0;  // 0: written by a build with no mark
};

inline constexpr std::size_t kCheckpointEndRedoStartOffset = 0;
inline constexpr std::size_t kCheckpointEndWallTimeOffset = 8;
// The record before ED: the redo start alone.
inline constexpr std::size_t kCheckpointEndBaseSize = 8;
inline constexpr std::size_t kCheckpointEndPayloadSize = 16;

static_assert(offsetof(CheckpointEndPayload, redo_start_lsn) == kCheckpointEndRedoStartOffset);

StatusOr<std::size_t> EncodeCheckpointEnd(std::span<std::byte> out,
                                          const CheckpointEndPayload& fields);
StatusOr<CheckpointEndPayload> DecodeCheckpointEnd(std::span<const std::byte> in);

// ---- ASSERT_RESERVE / ASSERT_BUILD ---------------------------------------
//
// One Bound Cabin entry landing in the page the envelope names
// (docs/spec/assertion.md §7, workplan AST05). One shape for both record
// types, HEAP_INSERT/HEAP_OVERWRITE's precedent: a reservation and a build
// row write identical bytes and differ in ownership - RESERVE is txn-owned
// with kEntryReserved set in the entry, BUILD is DDL-owned (kNoTxnId) with
// it clear - and the replay handler (exec/assertion_replay.hpp) checks the
// flag agrees with the type, so the two cannot be confused on disk.
//
// The entry rides as opaque bytes through storage/cabin_bound_page.hpp's
// codec - INDEX_INSERT's rule: the one place that knows the entry layout
// stays the one place. The **group key rides beside it** because an entry
// does not carry its group: the key is the canonical encoding of the GROUP
// BY values (exec::EncodeGroupKey), and carrying it is what lets replay
// rebuild the memory-resident group directory without re-reading any
// relation row.
//
// There is deliberately no delta field: the entry's inline aggregate value
// **is** the group delta (a COUNT assertion writes 1, §5.1) - one number,
// one place to be wrong.

struct AssertEntryPayload {
    std::uint64_t assertion_id;  // the sys.assertions Keystone id
    std::uint16_t index;         // the slot the entry took in the envelope's page
    std::uint16_t entry_len;     // bytes of entry that follow
    std::uint16_t key_len;       // bytes of group key that follow the entry
    std::uint16_t reserved;      // 0

    // The entry's group (AS6a), carried because replay cannot re-derive it:
    // ids are dense per cabin in creation order, and the replayed range may
    // start mid-cabin.
    std::uint32_t group_id;
};

inline constexpr std::size_t kAssertEntryAssertionIdOffset = 0;
inline constexpr std::size_t kAssertEntryIndexOffset = 8;
inline constexpr std::size_t kAssertEntryEntryLenOffset = 10;
inline constexpr std::size_t kAssertEntryKeyLenOffset = 12;
inline constexpr std::size_t kAssertEntryReservedOffset = 14;
inline constexpr std::size_t kAssertEntryGroupIdOffset = 16;
// 8+2+2+2+2+4 = 20; entry bytes begin here, key bytes after them.
inline constexpr std::size_t kAssertEntryFixedSize = 20;
// The longest group key an `ASSERT_RESERVE`/`ASSERT_BUILD` or `ASSERT_ROLLBACK`
// can carry: its length is a `u16` (`key_len`). Admission refuses a key past
// it (AZ-S3), and the encoders refuse one that reaches them anyway.
inline constexpr std::size_t kMaxAssertKeyBytes = 0xFFFF;

static_assert(offsetof(AssertEntryPayload, assertion_id) == kAssertEntryAssertionIdOffset);
static_assert(offsetof(AssertEntryPayload, index) == kAssertEntryIndexOffset);
static_assert(offsetof(AssertEntryPayload, entry_len) == kAssertEntryEntryLenOffset);
static_assert(offsetof(AssertEntryPayload, key_len) == kAssertEntryKeyLenOffset);
static_assert(offsetof(AssertEntryPayload, reserved) == kAssertEntryReservedOffset);
static_assert(offsetof(AssertEntryPayload, group_id) == kAssertEntryGroupIdOffset);

// No `sizeof` assert: the wire form is 20 unpadded bytes while the struct
// pads to 24 for its leading u64, so the offsets the codec uses are asserted
// instead (undo_page.hpp's rule).
static_assert(kAssertEntryFixedSize == 20);

struct DecodedAssertEntry {
    AssertEntryPayload fields;
    std::span<const std::byte> entry;  // view into the caller's buffer
    std::span<const std::byte> key;    // view into the caller's buffer
};

// `fields.entry_len` and `fields.key_len` are ignored on encode - both are
// set from their spans, so the lengths and the bytes cannot disagree on
// disk.
StatusOr<std::size_t> EncodeAssertEntry(std::span<std::byte> out,
                                        const AssertEntryPayload& fields,
                                        std::span<const std::byte> entry,
                                        std::span<const std::byte> key);
StatusOr<DecodedAssertEntry> DecodeAssertEntry(std::span<const std::byte> in);

// ---- ASSERT_COMMIT -------------------------------------------------------
//
// The reserved→committed flag transition for one transaction's entries **on
// one page** - the envelope's. Batched per page rather than per transaction
// because a physiological record describes one page's mutation; the spec's
// "batched per txn" (§7) is met one page at a time, and a transaction whose
// reservations span N pages commits them with N of these. The group
// directory is untouched by replay of one: a reservation counts in the
// aggregate from the moment of admission (§6.2), so commit moves flags and
// never sums.

struct AssertCommitPayload {
    std::uint64_t assertion_id;
    std::uint16_t count;     // how many little-endian u16 indexes follow
    std::uint16_t reserved;  // 0
};

inline constexpr std::size_t kAssertCommitAssertionIdOffset = 0;
inline constexpr std::size_t kAssertCommitCountOffset = 8;
inline constexpr std::size_t kAssertCommitReservedOffset = 10;
// 8+2+2 = 12; the index array begins here.
inline constexpr std::size_t kAssertCommitFixedSize = 12;

static_assert(offsetof(AssertCommitPayload, assertion_id) == kAssertCommitAssertionIdOffset);
static_assert(offsetof(AssertCommitPayload, count) == kAssertCommitCountOffset);
static_assert(offsetof(AssertCommitPayload, reserved) == kAssertCommitReservedOffset);
// No sizeof assert: the struct pads to 16 for its u64's alignment while the
// wire form is 12 - HEAP_DELETE_MARK's situation, handled the same way.

struct DecodedAssertCommit {
    AssertCommitPayload fields;
    std::span<const std::byte> indexes;  // fields.count little-endian u16s

    // The i-th cleared entry's page slot; `i < fields.count` is the
    // caller's to honour, as a span index would be.
    std::uint16_t index_at(std::uint16_t i) const noexcept;
};

// `fields.count` is ignored on encode - it is set from `indexes.size()`.
StatusOr<std::size_t> EncodeAssertCommit(std::span<std::byte> out,
                                         const AssertCommitPayload& fields,
                                         std::span<const std::uint16_t> indexes);
StatusOr<DecodedAssertCommit> DecodeAssertCommit(std::span<const std::byte> in);

// ---- ASSERT_ROLLBACK -----------------------------------------------------
//
// One reserved entry compensated by a live abort (§6.2 step 5): the delta
// leaves the group's aggregate and the directory forgets the entry at
// (envelope page_id, index). The page entry is only marked `kEntryOrphaned`
// (AS6b), never removed or shrunk, and the payload carries the delta because
// since CK the reserved bit says nothing about whether an entry is in flight
// (CK-R1). `ASSERT_PENDING` (34, CL-R1) shares this payload and the flag bit
// below: a checkpoint's statement of a reservation an undecided transaction
// holds, which a mount gives back if the transaction never committed.

// The envelope's per-type `flags` byte, bit 0: the reservation being
// compensated was a **departure** (kEntryDeparture), so replay restores it
// with UnapplyDeparture (+1, +delta) rather than Unapply (-1, -delta). In
// the envelope rather than the payload because the record header already
// reserves per-type flags for exactly this, and the entry whose flag could
// answer instead is orphaned page state a rollback must not depend on.
inline constexpr std::uint8_t kAssertRollbackFlagDeparture = 0x1;

struct AssertRollbackPayload {
    std::uint64_t assertion_id;
    std::int64_t delta;      // the reserved delta as applied; replay reverses it
    std::uint16_t index;     // the orphaned entry's slot in the envelope's page
    std::uint16_t key_len;   // bytes of group key that follow
    std::uint32_t reserved;  // 0
};

inline constexpr std::size_t kAssertRollbackAssertionIdOffset = 0;
inline constexpr std::size_t kAssertRollbackDeltaOffset = 8;
inline constexpr std::size_t kAssertRollbackIndexOffset = 16;
inline constexpr std::size_t kAssertRollbackKeyLenOffset = 18;
inline constexpr std::size_t kAssertRollbackReservedOffset = 20;
// 8+8+2+2+4 = 24; key bytes begin here.
inline constexpr std::size_t kAssertRollbackFixedSize = 24;

static_assert(offsetof(AssertRollbackPayload, assertion_id) == kAssertRollbackAssertionIdOffset);
static_assert(offsetof(AssertRollbackPayload, delta) == kAssertRollbackDeltaOffset);
static_assert(offsetof(AssertRollbackPayload, index) == kAssertRollbackIndexOffset);
static_assert(offsetof(AssertRollbackPayload, key_len) == kAssertRollbackKeyLenOffset);
static_assert(offsetof(AssertRollbackPayload, reserved) == kAssertRollbackReservedOffset);
static_assert(sizeof(AssertRollbackPayload) == kAssertRollbackFixedSize);

struct DecodedAssertRollback {
    AssertRollbackPayload fields;
    std::span<const std::byte> key;  // view into the caller's buffer
};

// `fields.key_len` is ignored on encode - it is set from `key.size()`.
StatusOr<std::size_t> EncodeAssertRollback(std::span<std::byte> out,
                                           const AssertRollbackPayload& fields,
                                           std::span<const std::byte> key);
StatusOr<DecodedAssertRollback> DecodeAssertRollback(std::span<const std::byte> in);

// ---- ASSERT_DROP ---------------------------------------------------------
//
// Teardown: replay forgets everything held for the assertion. Its pages are
// not freed (`drop-table.md` DT1's stated leaks); the envelope's page_id
// names the cabin root as a diagnostic and replay does not touch it.

struct AssertDropPayload {
    std::uint64_t assertion_id;
};

inline constexpr std::size_t kAssertDropAssertionIdOffset = 0;
inline constexpr std::size_t kAssertDropPayloadSize = 8;

static_assert(offsetof(AssertDropPayload, assertion_id) == kAssertDropAssertionIdOffset);

StatusOr<std::size_t> EncodeAssertDrop(std::span<std::byte> out,
                                       const AssertDropPayload& fields);
StatusOr<AssertDropPayload> DecodeAssertDrop(std::span<const std::byte> in);

// ---- ASSERT_SNAPSHOT (AS6a, RC07) ----------------------------------------
//
// One chunk of one Bound Cabin's group headers as of a checkpoint. It is the
// durable base assertion replay folds onto, which is what lets the fold start
// at the last checkpoint instead of at the cabin's birth
// (`docs/spec/assertion.md` §7).
//
// **Headers only, never the entry lists.** A group's entry list is O(all
// writes, forever) - `BoundCabin::Apply` appends one pair per checked write and
// only removes one on abort - so persisting it would mean writing O(all
// entries) at every checkpoint. The entry carries its `group_id` instead
// (`storage/cabin_bound_page.hpp`), so the linkage is rebuilt by scanning the
// cabin's own pages, and this payload stays O(groups).
//
// **Chunked, and each chunk says where it stands in its run** (AY-S8,
// AY-R7). A payload must fit a segment and a cabin's group count is bounded by
// the data, so a cabin may need several records - a *run*, written back to
// back by one `LogAssertionSnapshot` call. The run is whole when it has
// `chunk_count` chunks, indexed from 0. It cannot be told whole by what
// follows it: under one stream another core's record can land between two
// chunks, and a crash can end the log inside a run. A run short of its count
// is never a base (`assertion_recover.cpp`, AY-Q7).
//
// `chunk_count` is at least 1 on every record this build writes - an empty
// cabin still gets one record (`checkpointer.hpp`) - so 0 is the word a
// pre-AY-S8 writer left there. Such a log sits on a version-18 volume, which
// the superblock refuses (AY-Q6); the decoder refuses the record too.
struct AssertSnapshotPayload {
    std::uint64_t assertion_id;
    std::uint32_t group_count;  // groups in *this* chunk
    std::uint16_t chunk_index;  // this chunk's place in its run, from 0
    std::uint16_t chunk_count;  // chunks in the run, >= 1
};

inline constexpr std::size_t kAssertSnapshotAssertionIdOffset = 0;
inline constexpr std::size_t kAssertSnapshotGroupCountOffset = 8;
inline constexpr std::size_t kAssertSnapshotChunkIndexOffset = 12;
inline constexpr std::size_t kAssertSnapshotChunkCountOffset = 14;
// 8+4+2+2 = 16; the groups follow, each one a header block then its key bytes.
inline constexpr std::size_t kAssertSnapshotFixedSize = 16;
// The most chunks one run can say it has. A cabin needing more is refused
// `NotImplemented` at the writer, as a group too large for any record is (AZ-Q2).
inline constexpr std::size_t kMaxAssertSnapshotChunks = 0xFFFF;

static_assert(offsetof(AssertSnapshotPayload, assertion_id) ==
              kAssertSnapshotAssertionIdOffset);
static_assert(offsetof(AssertSnapshotPayload, group_count) ==
              kAssertSnapshotGroupCountOffset);
static_assert(offsetof(AssertSnapshotPayload, chunk_index) == kAssertSnapshotChunkIndexOffset);
static_assert(offsetof(AssertSnapshotPayload, chunk_count) == kAssertSnapshotChunkCountOffset);
static_assert(sizeof(AssertSnapshotPayload) == kAssertSnapshotFixedSize);

// One group inside the payload: `{group_id, key, count, sum}` per AS6a, with
// the key length ahead of the key so the block is self-delimiting.
struct AssertSnapshotGroup {
    std::uint32_t group_id = 0;
    std::uint32_t key_len = 0;
    std::int64_t count = 0;
    std::int64_t sum = 0;
};

inline constexpr std::size_t kAssertSnapshotGroupIdOffset = 0;
inline constexpr std::size_t kAssertSnapshotGroupKeyLenOffset = 4;
inline constexpr std::size_t kAssertSnapshotGroupCountValueOffset = 8;
inline constexpr std::size_t kAssertSnapshotGroupSumOffset = 16;
inline constexpr std::size_t kAssertSnapshotGroupFixedSize = 24;

static_assert(offsetof(AssertSnapshotGroup, group_id) == kAssertSnapshotGroupIdOffset);
static_assert(offsetof(AssertSnapshotGroup, key_len) == kAssertSnapshotGroupKeyLenOffset);
static_assert(offsetof(AssertSnapshotGroup, count) == kAssertSnapshotGroupCountValueOffset);
static_assert(offsetof(AssertSnapshotGroup, sum) == kAssertSnapshotGroupSumOffset);
static_assert(sizeof(AssertSnapshotGroup) == kAssertSnapshotGroupFixedSize);

// What one group looks like to a caller, key included.
struct SnapshotGroupEntry {
    std::uint32_t group_id = 0;
    std::int64_t count = 0;
    std::int64_t sum = 0;
    std::span<const std::byte> key;  // view into the caller's buffer
};

struct DecodedAssertSnapshot {
    AssertSnapshotPayload fields;
    std::vector<SnapshotGroupEntry> groups;  // keys view into `in`
};

// `fields.group_count` is ignored on encode - it is set from `groups`, so the
// count on disk and the blocks on disk cannot disagree. Fails with
// InvalidArgument on a key longer than a uint32 length, an output too small, or
// a chunk place no run has (`chunk_count` 0, or `chunk_index` past it); the
// decoder answers Corruption for a bad chunk place or a short payload.
StatusOr<std::size_t> EncodeAssertSnapshot(std::span<std::byte> out,
                                          const AssertSnapshotPayload& fields,
                                          std::span<const SnapshotGroupEntry> groups);
StatusOr<DecodedAssertSnapshot> DecodeAssertSnapshot(std::span<const std::byte> in);

// Bytes one group costs in the payload, so a chunker can size its records
// without duplicating the layout.
inline std::size_t AssertSnapshotGroupBytes(std::size_t key_len) noexcept {
    return kAssertSnapshotGroupFixedSize + key_len;
}

}  // namespace kds::wal
