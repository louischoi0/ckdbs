#include "kds/wal/payload.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <string>

#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/wal/byte_code.hpp"

// rules.md #2: every read/write of on-disk bytes goes field-by-field
// through a named offset. The mirror structs in the header pin those
// offsets with static_asserts; they are never memcpy'd whole.

namespace kds::wal {
namespace {

template <typename T>
T Load(std::span<const std::byte> bytes, std::size_t offset) {
    T value{};
    std::memcpy(&value, bytes.data() + offset, sizeof(T));
    return value;
}

template <typename T>
void Store(std::span<std::byte> bytes, std::size_t offset, T value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(T));
}

Status CheckOutputSize(std::span<std::byte> out, std::size_t needed, const char* what) {
    if (out.size() < needed) {
        return Status::InvalidArgument(std::string("wal payload: output buffer smaller than a ") +
                                       what + " payload");
    }
    return Status::OK();
}

// A payload shorter than its own fixed part cannot be read at all. This is
// Corruption, not a torn tail: the envelope's CRC already vouched for these
// bytes, so they are intact and wrong.
Status CheckInputSize(std::span<const std::byte> in, std::size_t needed, const char* what) {
    if (in.size() < needed) {
        return Status::Corruption(std::string("wal payload: ") + what + " payload is " +
                                  std::to_string(in.size()) + " bytes, needs " +
                                  std::to_string(needed));
    }
    return Status::OK();
}

// PageType is a frozen append-only enum (common.hpp); 0 is the invalid
// sentinel and anything above the assigned range was written by a newer
// build.
bool IsKnownPageType(std::uint8_t raw) noexcept {
    return raw != static_cast<std::uint8_t>(PageType::kInvalid) && raw <= kMaxAssignedPageType;
}

Status CheckTxnId(std::uint64_t txn_id, const char* what) {
    if (txn_id > kMaxTxnId) {
        return Status::Corruption(std::string("wal payload: ") + what +
                                  " exceeds 48 bits (upper bits must be zero)");
    }
    return Status::OK();
}

}  // namespace

// ---- PAGE_INIT -----------------------------------------------------------

StatusOr<std::size_t> EncodePageInit(std::span<std::byte> out, const PageInitPayload& fields) {
    if (Status s = CheckOutputSize(out, kPageInitPayloadSize, "PAGE_INIT"); !s.ok()) {
        return s;
    }
    if (fields.min_key > kMaxKeystoneId) {
        return Status::InvalidArgument("wal payload: PAGE_INIT min_key " +
                                       std::to_string(fields.min_key) +
                                       " exceeds the Keystone id space (max " +
                                       std::to_string(kMaxKeystoneId) + ")");
    }
    if (!IsKnownPageType(fields.page_type)) {
        return Status::InvalidArgument("wal payload: PAGE_INIT page_type is unassigned");
    }

    Store<std::uint64_t>(out, kPageInitMinKeyOffset, fields.min_key);
    Store<std::uint8_t>(out, kPageInitPageTypeOffset, fields.page_type);
    std::memset(out.data() + kPageInitReservedOffset, 0, 3);
    Store<std::uint32_t>(out, kPageInitReserved2Offset, 0);
    Store<std::uint64_t>(out, kPageInitOwnerOidOffset, fields.owner_oid);
    return kPageInitPayloadSize;
}

StatusOr<PageInitPayload> DecodePageInit(std::span<const std::byte> in) {
    // Two forms (page.md §2a): the 24-byte one carrying `owner_oid`, and the
    // 12-byte pre-owner one whose owner reads as 0. **Discriminated by `>=`,
    // never by `==`**: `DecodeRecord` hands back the record's 8-byte-aligned
    // tail, not the exact payload, so a 12-byte payload arrives here as 16
    // bytes of payload-plus-zero-padding while a 24-byte one arrives as
    // exactly 24. An equality test would refuse every legacy record read
    // through the envelope - which is the one case the compatibility exists
    // for. Same `>=` rule every other codec in this file uses, and it also
    // keeps a future longer form readable at these offsets.
    if (Status s = CheckInputSize(in, kPageInitPayloadSizeLegacy, "PAGE_INIT"); !s.ok()) {
        return s;
    }

    PageInitPayload fields{};
    fields.min_key = Load<std::uint64_t>(in, kPageInitMinKeyOffset);
    fields.page_type = Load<std::uint8_t>(in, kPageInitPageTypeOffset);
    if (in.size() >= kPageInitPayloadSize) {
        fields.owner_oid = Load<std::uint64_t>(in, kPageInitOwnerOidOffset);
    }
    if (fields.min_key > kMaxKeystoneId) {
        return Status::Corruption("wal payload: PAGE_INIT min_key " +
                                  std::to_string(fields.min_key) +
                                  " exceeds the Keystone id space (max " +
                                  std::to_string(kMaxKeystoneId) + ")");
    }
    if (!IsKnownPageType(fields.page_type)) {
        // A page type this build does not know is the same hard error an
        // unknown record type is: replaying it would format a page wrong.
        return Status::Corruption("wal payload: PAGE_INIT page_type " +
                                  std::to_string(fields.page_type) +
                                  " is not known to this build");
    }
    return fields;
}

// ---- ANCHOR_UPDATE -------------------------------------------------------

StatusOr<std::size_t> EncodeAnchorUpdate(std::span<std::byte> out,
                                         const AnchorUpdatePayload& fields) {
    if (Status s = CheckOutputSize(out, kAnchorUpdatePayloadSize, "ANCHOR_UPDATE"); !s.ok()) {
        return s;
    }
    Store<std::uint64_t>(out, kAnchorUpdateIndexOidOffset, fields.index_oid);
    Store<std::uint32_t>(out, kAnchorUpdateRootOffset, fields.root);
    return kAnchorUpdatePayloadSize;
}

StatusOr<AnchorUpdatePayload> DecodeAnchorUpdate(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAnchorUpdatePayloadSize, "ANCHOR_UPDATE"); !s.ok()) {
        return s;
    }
    AnchorUpdatePayload fields{};
    fields.index_oid = Load<std::uint64_t>(in, kAnchorUpdateIndexOidOffset);
    fields.root = Load<std::uint32_t>(in, kAnchorUpdateRootOffset);
    return fields;
}

// ---- ANCHOR_SLOT_REMOVE --------------------------------------------------

StatusOr<std::size_t> EncodeAnchorSlotRemove(std::span<std::byte> out, std::uint64_t index_oid) {
    if (Status s = CheckOutputSize(out, kAnchorSlotRemovePayloadSize, "ANCHOR_SLOT_REMOVE");
        !s.ok()) {
        return s;
    }
    // Refused at the writer, not left to fail at replay.
    if (index_oid == 0) {
        return Status::InvalidArgument("wal payload: ANCHOR_SLOT_REMOVE names index oid 0, the "
                                       "clustered root, which is never removed");
    }
    Store<std::uint64_t>(out, 0, index_oid);
    return kAnchorSlotRemovePayloadSize;
}

StatusOr<std::uint64_t> DecodeAnchorSlotRemove(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAnchorSlotRemovePayloadSize, "ANCHOR_SLOT_REMOVE");
        !s.ok()) {
        return s;
    }
    const auto index_oid = Load<std::uint64_t>(in, 0);
    // No index oid is 0 - 0 names the clustered root, which is never removed.
    if (index_oid == 0) {
        return Status::Corruption("wal payload: ANCHOR_SLOT_REMOVE names index oid 0");
    }
    return index_oid;
}

// ---- BACKUP_BEGIN / BACKUP_END ------------------------------------------

StatusOr<std::size_t> EncodeBackupMark(std::span<std::byte> out, const BackupMarkPayload& fields) {
    if (Status s = CheckOutputSize(out, kBackupMarkPayloadSize, "BACKUP_MARK"); !s.ok()) {
        return s;
    }
    Store<std::uint64_t>(out, kBackupMarkIdOffset, fields.backup_id);
    Store<std::uint64_t>(out, kBackupMarkStartOffset, fields.start_lsn);
    return kBackupMarkPayloadSize;
}

// ---- HEAP_INSERT / HEAP_OVERWRITE ---------------------------------------

StatusOr<std::size_t> EncodeHeapWrite(std::span<std::byte> out, const HeapWritePayload& fields,
                                      std::span<const std::byte> tuple) {
    if (tuple.size() > 0xFFFFu) {
        return Status::InvalidArgument("wal payload: heap tuple longer than a uint16 length field");
    }
    const std::size_t total = kHeapWriteFixedSize + tuple.size();
    if (Status s = CheckOutputSize(out, total, "heap write"); !s.ok()) {
        return s;
    }
    if (fields.trx_id > kMaxTxnId) {
        return Status::InvalidArgument("wal payload: heap write trx_id exceeds 48 bits");
    }

    Store<std::uint64_t>(out, kHeapWriteTrxIdOffset, fields.trx_id);
    Store<std::uint64_t>(out, kHeapWriteUndoPtrOffset, fields.undo_ptr);
    Store<std::uint16_t>(out, kHeapWriteSlotOffset, fields.slot);
    // Taken from the span, never from the caller's field, so the length on
    // disk and the bytes on disk cannot disagree.
    Store<std::uint16_t>(out, kHeapWriteTupleLenOffset, static_cast<std::uint16_t>(tuple.size()));
    if (!tuple.empty()) {
        std::memcpy(out.data() + kHeapWriteFixedSize, tuple.data(), tuple.size());
    }
    return total;
}

StatusOr<DecodedHeapWrite> DecodeHeapWrite(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kHeapWriteFixedSize, "heap write"); !s.ok()) {
        return s;
    }

    DecodedHeapWrite decoded{};
    decoded.fields.trx_id = Load<std::uint64_t>(in, kHeapWriteTrxIdOffset);
    decoded.fields.undo_ptr = Load<std::uint64_t>(in, kHeapWriteUndoPtrOffset);
    decoded.fields.slot = Load<std::uint16_t>(in, kHeapWriteSlotOffset);
    decoded.fields.tuple_len = Load<std::uint16_t>(in, kHeapWriteTupleLenOffset);

    if (Status s = CheckTxnId(decoded.fields.trx_id, "heap write trx_id"); !s.ok()) {
        return s;
    }
    // Trailing bytes are allowed - the envelope pads to 8 - but a length
    // that claims more than was written is not.
    if (in.size() - kHeapWriteFixedSize < decoded.fields.tuple_len) {
        return Status::Corruption("wal payload: heap write tuple_len runs past the payload");
    }
    decoded.tuple = in.subspan(kHeapWriteFixedSize, decoded.fields.tuple_len);
    return decoded;
}

// ---- VARHEAP_APPEND ------------------------------------------------------

StatusOr<std::size_t> EncodeVarHeapAppend(std::span<std::byte> out,
                                           const VarHeapAppendPayload& fields,
                                           std::span<const std::byte> value) {
    if (value.size() > 0xFFFFFFFFull) {
        return Status::InvalidArgument("wal payload: var-heap value longer than a uint32 length");
    }
    const std::size_t total = kVarHeapAppendFixedSize + value.size();
    if (Status s = CheckOutputSize(out, total, "VARHEAP_APPEND"); !s.ok()) {
        return s;
    }

    Store<std::uint16_t>(out, kVarHeapAppendSlotOffset, fields.slot);
    Store<std::uint16_t>(out, kVarHeapAppendReservedOffset, 0);
    // From the span, never the caller's field, so the length on disk and
    // the bytes on disk cannot disagree.
    Store<std::uint32_t>(out, kVarHeapAppendValueLenOffset,
                         static_cast<std::uint32_t>(value.size()));
    if (!value.empty()) {
        std::memcpy(out.data() + kVarHeapAppendFixedSize, value.data(), value.size());
    }
    return total;
}

StatusOr<DecodedVarHeapAppend> DecodeVarHeapAppend(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kVarHeapAppendFixedSize, "VARHEAP_APPEND"); !s.ok()) {
        return s;
    }

    DecodedVarHeapAppend decoded{};
    decoded.fields.slot = Load<std::uint16_t>(in, kVarHeapAppendSlotOffset);
    decoded.fields.reserved = Load<std::uint16_t>(in, kVarHeapAppendReservedOffset);
    decoded.fields.value_len = Load<std::uint32_t>(in, kVarHeapAppendValueLenOffset);

    // Trailing bytes are allowed - the envelope pads to 8 - but a length
    // claiming more than was written is not.
    if (in.size() - kVarHeapAppendFixedSize < decoded.fields.value_len) {
        return Status::Corruption("wal payload: VARHEAP_APPEND value_len runs past the payload");
    }
    decoded.value = in.subspan(kVarHeapAppendFixedSize, decoded.fields.value_len);
    return decoded;
}

StatusOr<std::size_t> EncodeVarHeapRelease(std::span<std::byte> out,
                                           const VarHeapReleasePayload& fields) {
    if (Status s = CheckOutputSize(out, kVarHeapReleasePayloadSize, "VARHEAP_RELEASE"); !s.ok()) {
        return s;
    }
    Store<std::uint16_t>(out, kVarHeapReleaseSlotOffset, fields.slot);
    return kVarHeapReleasePayloadSize;
}

StatusOr<VarHeapReleasePayload> DecodeVarHeapRelease(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kVarHeapReleasePayloadSize, "VARHEAP_RELEASE"); !s.ok()) {
        return s;
    }
    VarHeapReleasePayload fields{};
    fields.slot = Load<std::uint16_t>(in, kVarHeapReleaseSlotOffset);
    return fields;
}

// ---- INDEX_INSERT --------------------------------------------------------

StatusOr<std::size_t> EncodeIndexInsert(std::span<std::byte> out,
                                         const IndexInsertPayload& fields,
                                         std::span<const std::byte> entry) {
    if (entry.empty() || entry.size() > 0xFFFFull) {
        return Status::InvalidArgument(
            "wal payload: INDEX_INSERT entry is empty or longer than a uint16 length");
    }
    const std::size_t total = kIndexInsertFixedSize + entry.size();
    if (Status s = CheckOutputSize(out, total, "INDEX_INSERT"); !s.ok()) return s;

    Store<std::uint16_t>(out, kIndexInsertSlotOffset, fields.slot);
    // From the span, never the caller's field, so the length on disk and the
    // bytes on disk cannot disagree.
    Store<std::uint16_t>(out, kIndexInsertEntryLenOffset,
                         static_cast<std::uint16_t>(entry.size()));
    std::memcpy(out.data() + kIndexInsertFixedSize, entry.data(), entry.size());
    return total;
}

StatusOr<DecodedIndexInsert> DecodeIndexInsert(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kIndexInsertFixedSize, "INDEX_INSERT"); !s.ok()) return s;

    DecodedIndexInsert decoded{};
    decoded.fields.slot = Load<std::uint16_t>(in, kIndexInsertSlotOffset);
    decoded.fields.entry_len = Load<std::uint16_t>(in, kIndexInsertEntryLenOffset);

    if (in.size() - kIndexInsertFixedSize < decoded.fields.entry_len) {
        return Status::Corruption("wal payload: INDEX_INSERT entry_len runs past the payload");
    }
    decoded.entry = in.subspan(kIndexInsertFixedSize, decoded.fields.entry_len);
    return decoded;
}

// ---- HEAP_DELETE_MARK ----------------------------------------------------

StatusOr<std::size_t> EncodeHeapDeleteMark(std::span<std::byte> out,
                                           const HeapDeleteMarkPayload& fields) {
    if (Status s = CheckOutputSize(out, kDeleteMarkPayloadSize, "HEAP_DELETE_MARK"); !s.ok()) {
        return s;
    }
    if (fields.trx_id > kMaxTxnId) {
        return Status::InvalidArgument("wal payload: delete-mark trx_id exceeds 48 bits");
    }

    Store<std::uint64_t>(out, kDeleteMarkTrxIdOffset, fields.trx_id);
    Store<std::uint16_t>(out, kDeleteMarkSlotOffset, fields.slot);
    return kDeleteMarkPayloadSize;
}

StatusOr<HeapDeleteMarkPayload> DecodeHeapDeleteMark(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kDeleteMarkPayloadSize, "HEAP_DELETE_MARK"); !s.ok()) {
        return s;
    }

    HeapDeleteMarkPayload fields{};
    fields.trx_id = Load<std::uint64_t>(in, kDeleteMarkTrxIdOffset);
    fields.slot = Load<std::uint16_t>(in, kDeleteMarkSlotOffset);
    if (Status s = CheckTxnId(fields.trx_id, "delete-mark trx_id"); !s.ok()) {
        return s;
    }
    return fields;
}

StatusOr<std::size_t> EncodeHeapDeleteUnmark(std::span<std::byte> out,
                                             const HeapDeleteUnmarkPayload& fields) {
    if (Status s = CheckOutputSize(out, kDeleteUnmarkPayloadSize, "HEAP_DELETE_UNMARK"); !s.ok()) {
        return s;
    }
    if (fields.trx_id > kMaxTxnId) {
        return Status::InvalidArgument("wal payload: delete-unmark trx_id exceeds 48 bits");
    }

    Store<std::uint64_t>(out, kDeleteUnmarkTrxIdOffset, fields.trx_id);
    Store<std::uint64_t>(out, kDeleteUnmarkUndoPtrOffset, fields.undo_ptr);
    Store<std::uint16_t>(out, kDeleteUnmarkSlotOffset, fields.slot);
    return kDeleteUnmarkPayloadSize;
}

StatusOr<HeapDeleteUnmarkPayload> DecodeHeapDeleteUnmark(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kDeleteUnmarkPayloadSize, "HEAP_DELETE_UNMARK"); !s.ok()) {
        return s;
    }

    HeapDeleteUnmarkPayload fields{};
    fields.trx_id = Load<std::uint64_t>(in, kDeleteUnmarkTrxIdOffset);
    fields.undo_ptr = Load<std::uint64_t>(in, kDeleteUnmarkUndoPtrOffset);
    fields.slot = Load<std::uint16_t>(in, kDeleteUnmarkSlotOffset);
    // **kNoTxnId is legal here and is not in the mark's payload.** Clearing
    // a delete restores whatever writer preceded it, and for a row that no
    // transaction had written since bootstrap that is the pre-existing
    // writer, not a live id. CheckTxnId would refuse it.
    if (fields.trx_id > kMaxTxnId) {
        return Status::Corruption("wal payload: delete-unmark trx_id exceeds 48 bits");
    }
    return fields;
}

// ---- SLOT_RETIRE ---------------------------------------------------------

StatusOr<std::size_t> EncodeSlotRetire(std::span<std::byte> out, const SlotRetirePayload& fields) {
    if (Status s = CheckOutputSize(out, kSlotRetirePayloadSize, "SLOT_RETIRE"); !s.ok()) {
        return s;
    }
    Store<std::uint16_t>(out, kSlotRetireSlotOffset, fields.slot);
    return kSlotRetirePayloadSize;
}

StatusOr<SlotRetirePayload> DecodeSlotRetire(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kSlotRetirePayloadSize, "SLOT_RETIRE"); !s.ok()) {
        return s;
    }
    SlotRetirePayload fields{};
    fields.slot = Load<std::uint16_t>(in, kSlotRetireSlotOffset);
    return fields;
}

// ---- UNDO_WRITE ----------------------------------------------------------

StatusOr<std::size_t> EncodeUndoWrite(std::span<std::byte> out, const UndoWritePayload& fields,
                                      std::span<const std::byte> tail) {
    if (tail.size() > 0xFFFFu) {
        return Status::InvalidArgument(
            "wal payload: undo record tail longer than a uint16 length field");
    }
    const std::size_t total = kUndoWriteFixedSize + tail.size();
    if (Status s = CheckOutputSize(out, total, "UNDO_WRITE"); !s.ok()) {
        return s;
    }
    if (fields.prior_trx_id > kMaxTxnId) {
        return Status::InvalidArgument("wal payload: UNDO_WRITE prior_trx_id exceeds 48 bits");
    }
    // A sanity bound, not the authority: the record also occupies the 16
    // bytes of chain links before its tail, and the exact extent check
    // belongs to txn::UndoPageWriteAt, which holds the page. Stating the
    // precise bound here would mean this layer including txn/, and wal
    // sits below it.
    if (static_cast<std::size_t>(fields.offset) + tail.size() > kPageSize) {
        return Status::InvalidArgument("wal payload: UNDO_WRITE tail runs past the undo page");
    }

    Store<std::uint64_t>(out, kUndoPriorTrxIdOffset, fields.prior_trx_id);
    Store<std::uint64_t>(out, kUndoPriorUndoPtrOffset, fields.prior_undo_ptr);
    Store<std::uint16_t>(out, kUndoOffsetOffset, fields.offset);
    Store<std::uint16_t>(out, kUndoTailLenOffset, static_cast<std::uint16_t>(tail.size()));
    if (!tail.empty()) {
        std::memcpy(out.data() + kUndoWriteFixedSize, tail.data(), tail.size());
    }
    return total;
}

StatusOr<DecodedUndoWrite> DecodeUndoWrite(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kUndoWriteFixedSize, "UNDO_WRITE"); !s.ok()) {
        return s;
    }

    DecodedUndoWrite decoded{};
    decoded.fields.prior_trx_id = Load<std::uint64_t>(in, kUndoPriorTrxIdOffset);
    decoded.fields.prior_undo_ptr = Load<std::uint64_t>(in, kUndoPriorUndoPtrOffset);
    decoded.fields.offset = Load<std::uint16_t>(in, kUndoOffsetOffset);
    decoded.fields.tail_len = Load<std::uint16_t>(in, kUndoTailLenOffset);

    if (Status s = CheckTxnId(decoded.fields.prior_trx_id, "UNDO_WRITE prior_trx_id"); !s.ok()) {
        return s;
    }
    if (in.size() - kUndoWriteFixedSize < decoded.fields.tail_len) {
        return Status::Corruption("wal payload: UNDO_WRITE tail_len runs past the payload");
    }
    if (static_cast<std::size_t>(decoded.fields.offset) + decoded.fields.tail_len > kPageSize) {
        // Replaying this would write outside the undo page (see the note
        // in EncodeUndoWrite: a sanity bound, not the authority).
        return Status::Corruption("wal payload: UNDO_WRITE tail runs past the undo page");
    }
    decoded.tail = in.subspan(kUndoWriteFixedSize, decoded.fields.tail_len);
    return decoded;
}

// ---- UPDATE_ROW ----------------------------------------------------------

StatusOr<std::size_t> EncodeUpdateRow(std::span<std::byte> out, const UpdateRowFields& fields,
                                      std::span<const std::byte> before,
                                      std::span<const std::byte> tuple) {
    if (tuple.size() > 0xFFFFu) {
        return Status::InvalidArgument("wal payload: UPDATE_ROW tuple longer than a u16 length");
    }
    // One length for both images (invariant 13): the writer's before-image
    // is the version it read from the same slot.
    if (before.size() != tuple.size()) {
        return Status::InvalidArgument("wal payload: UPDATE_ROW before-image of " +
                                       std::to_string(before.size()) + " bytes beside a tuple of " +
                                       std::to_string(tuple.size()));
    }
    if (fields.prior_trx_id > kMaxTxnId) {
        return Status::InvalidArgument("wal payload: UPDATE_ROW prior_trx_id exceeds 48 bits");
    }
    const std::size_t total = UpdateRowSize(tuple.size());
    if (Status s = CheckOutputSize(out, total, "UPDATE_ROW"); !s.ok()) return s;

    Store<PageId>(out, kUpdateRowUndoPageOffset, fields.undo_page_id);
    Store<std::uint16_t>(out, kUpdateRowUndoOffsetOffset, fields.undo_offset);
    Store<std::uint16_t>(out, kUpdateRowSlotOffset, fields.slot);
    Store<std::uint16_t>(out, kUpdateRowTupleLenOffset, static_cast<std::uint16_t>(tuple.size()));
    Store<std::uint8_t>(out, kUpdateRowUndoTypeOffset, fields.undo_type);
    Store<std::uint8_t>(out, kUpdateRowUndoFlagsOffset, fields.undo_flags);
    Store<std::uint16_t>(out, kUpdateRowUndoReservedOffset, fields.undo_reserved);
    Store<std::uint16_t>(out, kUpdateRowZeroOffset, 0);
    Store<std::uint64_t>(out, kUpdateRowPriorTrxIdOffset, fields.prior_trx_id);
    Store<std::uint64_t>(out, kUpdateRowPriorUndoPtrOffset, fields.prior_undo_ptr);
    Store<std::uint64_t>(out, kUpdateRowTxnPrevUndoPtrOffset, fields.txn_prev_undo_ptr);
    Store<std::uint64_t>(out, kUpdateRowTupleKeyOffset, fields.tuple_key);
    if (!tuple.empty()) {
        std::memcpy(out.data() + kUpdateRowFixedSize, before.data(), before.size());
        std::memcpy(out.data() + kUpdateRowFixedSize + before.size(), tuple.data(), tuple.size());
    }
    return total;
}

StatusOr<DecodedUpdateRow> DecodeUpdateRow(std::span<const std::byte> in, bool rebuilt) {
    if (Status s = CheckInputSize(in, kUpdateRowFixedSize, "UPDATE_ROW"); !s.ok()) return s;
    DecodedUpdateRow decoded{};
    UpdateRowFields& f = decoded.fields;
    f.undo_page_id = Load<PageId>(in, kUpdateRowUndoPageOffset);
    f.undo_offset = Load<std::uint16_t>(in, kUpdateRowUndoOffsetOffset);
    f.slot = Load<std::uint16_t>(in, kUpdateRowSlotOffset);
    f.tuple_len = Load<std::uint16_t>(in, kUpdateRowTupleLenOffset);
    f.undo_type = Load<std::uint8_t>(in, kUpdateRowUndoTypeOffset);
    f.undo_flags = Load<std::uint8_t>(in, kUpdateRowUndoFlagsOffset);
    f.undo_reserved = Load<std::uint16_t>(in, kUpdateRowUndoReservedOffset);
    f.prior_trx_id = Load<std::uint64_t>(in, kUpdateRowPriorTrxIdOffset);
    f.prior_undo_ptr = Load<std::uint64_t>(in, kUpdateRowPriorUndoPtrOffset);
    f.txn_prev_undo_ptr = Load<std::uint64_t>(in, kUpdateRowTxnPrevUndoPtrOffset);
    f.tuple_key = Load<std::uint64_t>(in, kUpdateRowTupleKeyOffset);

    // Exactly one encoding (WAL-AE-001-R5): the payload is its size, or that
    // size padded with zeros to the record alignment as a verbatim record
    // arrives; a packed one is rebuilt to its size exactly.
    const std::size_t need = UpdateRowSize(f.tuple_len);
    if (in.size() < need || in.size() > (rebuilt ? need : AlignToRecord(need))) {
        return Status::Corruption("wal payload: UPDATE_ROW of tuple_len " +
                                  std::to_string(f.tuple_len) + " is " +
                                  std::to_string(in.size()) + " bytes, not " + std::to_string(need));
    }
    for (std::size_t i = need; i < in.size(); ++i) {
        if (in[i] != std::byte{0}) {
            return Status::Corruption("wal payload: UPDATE_ROW padding holds a nonzero byte");
        }
    }
    if (Load<std::uint16_t>(in, kUpdateRowZeroOffset) != 0) {
        return Status::Corruption("wal payload: UPDATE_ROW zero field holds a nonzero byte");
    }
    if (Status s = CheckTxnId(f.prior_trx_id, "UPDATE_ROW prior_trx_id"); !s.ok()) return s;
    if (f.undo_page_id == 0 || f.undo_page_id == kInvalidPageId) {
        return Status::Corruption("wal payload: UPDATE_ROW names undo page " +
                                  std::to_string(f.undo_page_id));
    }
    decoded.before = in.subspan(kUpdateRowFixedSize, f.tuple_len);
    decoded.tuple = in.subspan(kUpdateRowFixedSize + f.tuple_len, f.tuple_len);
    return decoded;
}

// ---- FULL_PAGE_IMAGE -----------------------------------------------------

StatusOr<std::size_t> EncodeFullPageImage(std::span<std::byte> out,
                                          std::span<const std::byte, kPageSize> page) {
    if (Status s = CheckOutputSize(out, kFullPageImagePayloadSize, "FULL_PAGE_IMAGE"); !s.ok()) {
        return s;
    }
    std::memcpy(out.data(), page.data(), kFullPageImagePayloadSize);
    return kFullPageImagePayloadSize;
}

StatusOr<std::span<const std::byte>> DecodeFullPageImage(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kFullPageImagePayloadSize, "FULL_PAGE_IMAGE"); !s.ok()) {
        return s;
    }
    return in.first(kFullPageImagePayloadSize);
}

// ---- PACKED_PAGE_IMAGE ---------------------------------------------------

namespace {

static_assert(kPackedImageWordSize == 8 && kPackedRowWordSize == 8);
static_assert(std::endian::native == std::endian::little);

// One bit a byte of `word`, its low one, set where the byte is nonzero.
std::uint64_t NonzeroBytes(std::uint64_t word) noexcept {
    constexpr std::uint64_t kLow7 = 0x7F7F7F7F7F7F7F7FULL;
    return (((word & kLow7) + kLow7) | word) >> 7 & 0x0101010101010101ULL;
}

// A nonzero word as both packers write it: a mask byte, bit b for byte b, and
// its nonzero bytes in order. Stores up to nine bytes at `at` whatever it
// keeps, and returns the end of what it keeps.
unsigned char* PackWord(std::uint64_t word, unsigned char* at) noexcept {
    // Bit 8b of the eight moved to bit 56 + b.
    const auto mask =
        static_cast<unsigned char>(NonzeroBytes(word) * 0x0102040810204080ULL >> 56);
    *at++ = mask;
    if (mask == 0xFF) {  // every byte kept: the word as it stands
        std::memcpy(at, &word, sizeof(word));
        return at + sizeof(word);
    }
    for (unsigned b = 0; b < sizeof(word); ++b) {
        // Stored unconditionally and kept only if nonzero; a slot not kept is
        // overwritten by whatever comes next.
        *at = static_cast<unsigned char>(word >> 8 * b);
        at += mask >> b & 1u;
    }
    return at;
}

// Format 1's body of `in`, into `body`: its size, or 0 where a word's nine
// bytes may pass `room`.
std::size_t PackWords(const unsigned char* in, unsigned char* const body,
                      std::size_t room) noexcept {
    std::memset(body, 0, kPackedImageBitmapSize);
    unsigned char* at = body + kPackedImageBitmapSize;
    // A word adds at most a mask byte and its eight bytes, so one check a
    // word keeps every store below inside `room`.
    const unsigned char* const limit = body + room - (1 + kPackedImageWordSize);
    for (std::size_t w = 0; w < kPackedImageWords; ++w) {
        std::uint64_t word;
        std::memcpy(&word, in + w * kPackedImageWordSize, sizeof(word));
        if (word == 0) continue;
        if (at > limit) return 0;
        body[w / 8] = static_cast<unsigned char>(body[w / 8] | (1u << (w % 8)));
        at = PackWord(word, at);
    }
    return static_cast<std::size_t>(at - body);
}

// What `PackWords` makes of `in`, given room: a word's mask byte and its
// nonzero bytes.
std::size_t PackedWordsSize(const unsigned char* in) noexcept {
    std::size_t size = kPackedImageBitmapSize;
    for (std::size_t w = 0; w < kPackedImageWords; ++w) {
        std::uint64_t word;
        std::memcpy(&word, in + w * kPackedImageWordSize, sizeof(word));
        size += (word != 0) +
                static_cast<std::size_t>(NonzeroBytes(word) * 0x0101010101010101ULL >> 56);
    }
    return size;
}

// The distance between two like bytes on `page`: a row's length where the
// rows are one relation's, which is one length (invariant 13), a live slot's;
// an entry's on a tree's other pages, whose arrays are packed at one width.
// 0 for a page of anything else, or a length no XOR gains by. A wrong answer
// costs size, never the page.
std::size_t RowStride(std::span<const std::byte, kPageSize> page) noexcept {
    const auto type = static_cast<PageType>(Load<std::uint8_t>(page, storage::kPageTypeOffset));
    if (type == PageType::kBtreeInternal) return btree::kInternalEntrySize;
    if (type == PageType::kIndexLeaf || type == PageType::kIndexInternal) {
        const std::size_t width =
            type == PageType::kIndexLeaf
                ? Load<std::uint16_t>(page, index::kIndexHeaderOffset +
                                                index::kIndexLeafEntryWidthOffset)
                : Load<std::uint16_t>(page, index::kIndexHeaderOffset +
                                                index::kIndexInternalSortKeyWidthOffset) +
                      sizeof(PageId);
        return width < kPageSize / 2 ? width : 0;
    }
    if (type != PageType::kBtreeLeaf && type != PageType::kHeapData && type != PageType::kHeap) {
        return 0;
    }
    constexpr std::size_t kSlots = heap::kHeapHeaderOffset + heap::kHeaderSize;
    const std::size_t slots = std::min<std::size_t>(
        Load<std::uint16_t>(page, heap::kHeapHeaderOffset + heap::kHeaderNrSlotsOffset),
        (kPageSize - kSlots) / heap::kSlotOnDiskSize);
    for (std::size_t slot = 0; slot < slots; ++slot) {
        const std::size_t at = kSlots + slot * heap::kSlotOnDiskSize;
        const std::size_t length = Load<std::uint16_t>(page, at + heap::kSlotLengthOffset);
        if (length != 0) return length < kPageSize / 2 ? length : 0;
    }
    return 0;
}

}  // namespace

std::size_t EncodePackedPageImage(std::span<const std::byte, kPageSize> page,
                                  std::span<std::byte> out) noexcept {
    if (out.size() < kPackedImageMaxPayload) return 0;
    const std::size_t packed_len =
        PackWords(reinterpret_cast<const unsigned char*>(page.data()),
                  reinterpret_cast<unsigned char*>(out.data()) + kPackedImagePrefixSize,
                  kPackedImageMaxPayload - kPackedImagePrefixSize);
    if (packed_len == 0) return 0;
    Store<std::uint16_t>(out, kPackedImageLenOffset, static_cast<std::uint16_t>(packed_len));
    Store<std::uint8_t>(out, kPackedImageFormatOffset, kPackedImageZeroWords);
    Store<std::uint8_t>(out, kPackedImageReserved8Offset, 0);
    Store<std::uint32_t>(out, kPackedImageReserved32Offset, 0);
    return kPackedImagePrefixSize + packed_len;
}

std::size_t EncodeShortestPageImage(std::span<const std::byte, kPageSize> page,
                                    std::span<std::byte> out) noexcept {
    if (out.size() < kPackedImageMaxPayload) return 0;
    const auto* const in = reinterpret_cast<const unsigned char*>(page.data());
    const std::size_t plain_len = PackedWordsSize(in);
    std::size_t stride = RowStride(page);
    std::array<unsigned char, kPageSize> rows;
    if (stride != 0) {
        std::memcpy(rows.data(), in, stride);
        for (std::size_t i = stride; i < kPageSize; ++i) {
            rows[i] = static_cast<unsigned char>(in[i] ^ in[i - stride]);
        }
        if (PackedWordsSize(rows.data()) >= plain_len) stride = 0;
    }
    std::array<unsigned char, kPackedImageMaxBody> words;  // room for any page's
    const std::span<const unsigned char> body(
        words.data(), PackWords(stride != 0 ? rows.data() : in, words.data(), words.size()));
    const std::size_t coded_len =
        EncodeByteCode(std::as_bytes(body), out.first(kPackedImageMaxPayload)
                                                .subspan(kPackedImagePrefixSize));
    if (coded_len == 0 || coded_len >= plain_len) return EncodePackedPageImage(page, out);
    Store<std::uint16_t>(out, kPackedImageLenOffset, static_cast<std::uint16_t>(coded_len));
    Store<std::uint8_t>(out, kPackedImageFormatOffset, kPackedImageCoded);
    Store<std::uint8_t>(out, kPackedImageReserved8Offset, 0);
    Store<std::uint16_t>(out, kPackedImageBodyLenOffset, static_cast<std::uint16_t>(body.size()));
    Store<std::uint16_t>(out, kPackedImageStrideOffset, static_cast<std::uint16_t>(stride));
    return kPackedImagePrefixSize + coded_len;
}

Status DecodePackedPageImage(std::span<const std::byte> in, std::span<std::byte, kPageSize> page) {
    const auto refuse = [](const std::string& why) {
        return Status::Corruption("wal payload: PACKED_PAGE_IMAGE " + why);
    };
    if (Status s = CheckInputSize(in, kPackedImagePrefixSize, "PACKED_PAGE_IMAGE"); !s.ok()) {
        return s;
    }
    const std::size_t packed_len = Load<std::uint16_t>(in, kPackedImageLenOffset);
    const std::uint8_t format = Load<std::uint8_t>(in, kPackedImageFormatOffset);
    if (format != kPackedImageZeroWords && format != kPackedImageCoded) {
        return refuse("format " + std::to_string(format) + " is not one this build reads");
    }
    const bool coded = format == kPackedImageCoded;
    if (Load<std::uint8_t>(in, kPackedImageReserved8Offset) != 0 ||
        (!coded && Load<std::uint32_t>(in, kPackedImageReserved32Offset) != 0)) {
        return refuse("has a nonzero reserved field");
    }
    // The body is the payload less its prefix and the envelope's padding,
    // which is under one alignment unit and zero.
    const std::size_t end = kPackedImagePrefixSize + packed_len;
    if (end > in.size() || in.size() - end >= kRecordAlignment || end > kPackedImageMaxPayload) {
        return refuse("names a body of " + std::to_string(packed_len) + " bytes in a payload of " +
                      std::to_string(in.size()));
    }
    for (std::size_t i = end; i < in.size(); ++i) {
        if (in[i] != std::byte{0}) return refuse("has nonzero padding");
    }
    std::span<const std::byte> words = in.subspan(kPackedImagePrefixSize, packed_len);
    std::array<std::byte, kPackedImageMaxBody> uncoded;
    std::size_t stride = 0;
    if (coded) {
        const std::size_t body_len = Load<std::uint16_t>(in, kPackedImageBodyLenOffset);
        stride = Load<std::uint16_t>(in, kPackedImageStrideOffset);
        if (body_len > uncoded.size() || stride >= kPageSize) {
            return refuse("names " + std::to_string(body_len) + " bytes of words at a stride of " +
                          std::to_string(stride));
        }
        const auto rebuilt = std::span<std::byte>(uncoded).first(body_len);
        if (!DecodeByteCode(words, rebuilt)) {
            return refuse("is not one coded stream of " + std::to_string(body_len) + " bytes");
        }
        words = rebuilt;
    }
    if (words.size() < kPackedImageBitmapSize) {
        return refuse("holds " + std::to_string(words.size()) + " bytes, under a bitmap's");
    }
    const auto* const body = reinterpret_cast<const unsigned char*>(words.data());
    auto* const out = reinterpret_cast<unsigned char*>(page.data());
    std::memset(out, 0, kPageSize);
    std::size_t at = kPackedImageBitmapSize;
    for (std::size_t w = 0; w < kPackedImageWords; ++w) {
        if ((body[w / 8] & (1u << (w % 8))) == 0) continue;
        if (at == words.size()) return refuse("ends inside word " + std::to_string(w));
        const unsigned mask = body[at++];
        if (mask == 0) return refuse("names word " + std::to_string(w) + " and gives it no byte");
        for (unsigned b = 0; b < kPackedImageWordSize; ++b) {
            if ((mask & (1u << b)) == 0) continue;
            if (at == words.size()) return refuse("ends inside word " + std::to_string(w));
            const unsigned char c = body[at++];
            if (c == 0) return refuse("stores a zero byte in word " + std::to_string(w));
            out[w * kPackedImageWordSize + b] = c;
        }
    }
    if (at != words.size()) {
        return refuse("carries " + std::to_string(words.size() - at) + " bytes past its last word");
    }
    if (stride != 0) {
        for (std::size_t i = stride; i < kPageSize; ++i) {
            out[i] = static_cast<unsigned char>(out[i] ^ out[i - stride]);
        }
    }
    return Status::OK();
}

// ---- The packed row records ----------------------------------------------

std::size_t EncodePackedRowPayload(std::span<const std::byte> raw, std::span<std::byte> out,
                                   std::size_t max_size) noexcept {
    const std::size_t raw_len = raw.size();
    // The largest packed payload whose record is shorter than the verbatim
    // one: an alignment unit under the verbatim payload's aligned size.
    const std::size_t verbatim = AlignToRecord(raw_len);
    if (raw_len == 0 || raw_len > kMaxPackedRowRawLen || out.size() < verbatim ||
        verbatim < 2 * kRecordAlignment) {
        return 0;
    }
    const std::size_t max_packed = verbatim - kRecordAlignment;
    const std::size_t words = (raw_len + kPackedRowWordSize - 1) / kPackedRowWordSize;
    const std::size_t bitmap_size = (words + 7) / 8;
    if (kPackedRowPrefixSize + bitmap_size > max_packed) return 0;
    const auto* const in = reinterpret_cast<const unsigned char*>(raw.data());
    auto* const base = reinterpret_cast<unsigned char*>(out.data());
    unsigned char* const bitmap = base + kPackedRowPrefixSize;
    std::memset(bitmap, 0, bitmap_size);
    unsigned char* at = bitmap + bitmap_size;
    // A word adds at most a mask byte and its eight bytes, so one check a
    // word keeps every store below inside the first `max_packed` bytes. The
    // check asks for a whole word's room, so the caller's bound stands one
    // word further on: stopped there, the payload is past `max_size` already.
    constexpr std::size_t kWordRoom = 1 + kPackedRowWordSize;
    const unsigned char* const end =
        base + (max_size < max_packed && max_packed - max_size > kWordRoom ? max_size + kWordRoom
                                                                          : max_packed);
    for (std::size_t w = 0; w < words; ++w) {
        const std::size_t begin = w * kPackedRowWordSize;
        std::uint64_t word = 0;
        if (raw_len - begin >= kPackedRowWordSize) {  // a constant size is one load
            std::memcpy(&word, in + begin, kPackedRowWordSize);
        } else {
            std::memcpy(&word, in + begin, raw_len - begin);  // the missing bytes read zero
        }
        if (word == 0) continue;
        if (end - at < static_cast<std::ptrdiff_t>(kWordRoom)) return 0;
        bitmap[w / 8] = static_cast<unsigned char>(bitmap[w / 8] | (1u << (w % 8)));
        at = PackWord(word, at);
    }
    const auto size = static_cast<std::size_t>(at - base);
    if (size > max_size) return 0;
    Store<std::uint16_t>(out, kPackedRowRawLenOffset, static_cast<std::uint16_t>(raw_len));
    Store<std::uint8_t>(out, kPackedRowFormatOffset, kPackedRowZeroWords);
    Store<std::uint8_t>(out, kPackedRowReservedOffset, 0);
    return size;
}

Status DecodePackedRowPayload(std::span<const std::byte> in, std::vector<std::byte>& raw) {
    const auto refuse = [](const std::string& why) {
        return Status::Corruption("wal payload: a packed row record " + why);
    };
    if (Status s = CheckInputSize(in, kPackedRowPrefixSize, "a packed row record"); !s.ok()) {
        return s;
    }
    const std::size_t raw_len = Load<std::uint16_t>(in, kPackedRowRawLenOffset);
    const std::uint8_t format = Load<std::uint8_t>(in, kPackedRowFormatOffset);
    if (format != kPackedRowZeroWords) {
        return refuse("is of format " + std::to_string(format) + ", not one this build reads");
    }
    if (Load<std::uint8_t>(in, kPackedRowReservedOffset) != 0) {
        return refuse("has a nonzero reserved byte");
    }
    if (raw_len == 0) return refuse("names an empty payload");
    // A packed record is written only where it is shorter than the verbatim
    // one. `DecodeRecord` hands `in` to the record's aligned end; it is
    // judged as its record either way, so a caller's unpadded span cannot
    // pass a packed form the record's would not.
    if (AlignToRecord(in.size()) >= AlignToRecord(raw_len)) {
        return refuse("of " + std::to_string(in.size()) + " bytes is not shorter than the " +
                      std::to_string(raw_len) + "-byte payload it names");
    }
    const std::size_t words = (raw_len + kPackedRowWordSize - 1) / kPackedRowWordSize;
    const std::size_t bitmap_size = (words + 7) / 8;
    const std::size_t body_size = in.size() - kPackedRowPrefixSize;
    if (body_size < bitmap_size) return refuse("ends inside its bitmap");
    const auto* const body =
        reinterpret_cast<const unsigned char*>(in.data()) + kPackedRowPrefixSize;
    for (std::size_t w = words; w < bitmap_size * 8; ++w) {
        if ((body[w / 8] & (1u << (w % 8))) != 0) {
            return refuse("names word " + std::to_string(w) + " of a payload of " +
                          std::to_string(words));
        }
    }
    raw.assign(raw_len, std::byte{0});
    auto* const out = reinterpret_cast<unsigned char*>(raw.data());
    std::size_t at = bitmap_size;
    for (std::size_t w = 0; w < words; ++w) {
        if ((body[w / 8] & (1u << (w % 8))) == 0) continue;
        if (at == body_size) return refuse("ends inside word " + std::to_string(w));
        const std::size_t begin = w * kPackedRowWordSize;
        const std::size_t len = std::min(kPackedRowWordSize, raw_len - begin);
        const unsigned mask = body[at++];
        if (mask == 0) return refuse("names word " + std::to_string(w) + " and gives it no byte");
        if ((mask >> len) != 0) {
            return refuse("gives word " + std::to_string(w) + " a byte past the payload's end");
        }
        for (std::size_t b = 0; b < len; ++b) {
            if ((mask & (1u << b)) == 0) continue;
            if (at == body_size) return refuse("ends inside word " + std::to_string(w));
            const unsigned char c = body[at++];
            if (c == 0) return refuse("stores a zero byte in word " + std::to_string(w));
            out[begin + b] = c;
        }
    }
    // What follows the last word is the envelope's padding: under one
    // alignment unit, and zero.
    if (body_size - at >= kRecordAlignment) {
        return refuse("carries " + std::to_string(body_size - at) + " bytes past its last word");
    }
    for (std::size_t i = at; i < body_size; ++i) {
        if (body[i] != 0) return refuse("has nonzero padding");
    }
    return Status::OK();
}

Status XorUpdateRowTuple(std::span<std::byte> payload) {
    if (payload.size() < kUpdateRowFixedSize) {
        return Status::Corruption("wal payload: an UPDATE_ROW delta of " +
                                  std::to_string(payload.size()) + " bytes is under its fixed part");
    }
    const std::size_t tuple_len = Load<std::uint16_t>(payload, kUpdateRowTupleLenOffset);
    if (payload.size() != UpdateRowSize(tuple_len)) {
        return Status::Corruption("wal payload: an UPDATE_ROW delta of tuple_len " +
                                  std::to_string(tuple_len) + " is " +
                                  std::to_string(payload.size()) + " bytes, not " +
                                  std::to_string(UpdateRowSize(tuple_len)));
    }
    std::byte* const before = payload.data() + kUpdateRowFixedSize;
    std::byte* const tuple = before + tuple_len;
    for (std::size_t i = 0; i < tuple_len; ++i) tuple[i] ^= before[i];
    return Status::OK();
}

std::size_t EncodeDeltaUpdateRowPayload(std::span<const std::byte> raw,
                                        std::span<std::byte> scratch,
                                        std::span<std::byte> out) noexcept {
    if (raw.size() > scratch.size()) return 0;
    const std::span<std::byte> delta = scratch.first(raw.size());
    std::memcpy(delta.data(), raw.data(), raw.size());
    if (!XorUpdateRowTuple(delta).ok()) return 0;
    return EncodePackedRowPayload(delta, out);
}

StatusOr<DecodedRecord> AsRowRecord(const DecodedRecord& record, std::vector<std::byte>& buf) {
    if (record.type() == RecordType::kDeltaUpdateRow) {
        if (Status s = DecodePackedRowPayload(record.payload, buf); !s.ok()) return s;
        if (Status s = XorUpdateRowTuple(buf); !s.ok()) return s;
        DecodedRecord row = record;
        row.header.type = static_cast<std::uint8_t>(RecordType::kUpdateRow);
        row.payload = buf;
        return row;
    }
    const RecordType row_kind = RowKindOfPacked(record.type());
    if (row_kind == RecordType::kInvalid) return record;
    if (Status s = DecodePackedRowPayload(record.payload, buf); !s.ok()) return s;
    DecodedRecord row = record;
    row.header.type = static_cast<std::uint8_t>(row_kind);
    row.payload = buf;
    return row;
}

// ---- BTREE_SPLIT ---------------------------------------------------------

StatusOr<std::size_t> EncodeBtreeSplit(std::span<std::byte> out,
                                       std::span<const BtreeSplitImage> images) {
    if (images.empty()) {
        return Status::InvalidArgument("wal payload: a BTREE_SPLIT names at least one page");
    }
    if (images.size() > kMaxBtreeSplitPages) {
        return Status::InvalidArgument("wal payload: a BTREE_SPLIT names more than " +
                                       std::to_string(kMaxBtreeSplitPages) + " pages");
    }
    const std::size_t size = BtreeSplitSize(images.size());
    if (Status s = CheckOutputSize(out, size, "BTREE_SPLIT"); !s.ok()) return s;
    Store<std::uint32_t>(out, 0, static_cast<std::uint32_t>(images.size()));
    Store<std::uint32_t>(out, 4, 0);
    std::size_t at = kBtreeSplitFixedSize;
    for (const BtreeSplitImage& image : images) {
        if (image.image.size() != kPageSize) {
            return Status::InvalidArgument("wal payload: a BTREE_SPLIT image is not one page");
        }
        Store<PageId>(out, at, image.page_id);
        Store<std::uint32_t>(out, at + 4, 0);
        std::memcpy(out.data() + at + 8, image.image.data(), kPageSize);
        at += kBtreeSplitEntrySize;
    }
    return size;
}

StatusOr<std::vector<BtreeSplitImage>> DecodeBtreeSplit(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kBtreeSplitFixedSize, "BTREE_SPLIT"); !s.ok()) return s;
    const std::uint32_t count = Load<std::uint32_t>(in, 0);
    if (count == 0 || count > kMaxBtreeSplitPages || in.size() != BtreeSplitSize(count)) {
        return Status::Corruption("wal payload: BTREE_SPLIT names " + std::to_string(count) +
                                  " pages in " + std::to_string(in.size()) + " bytes");
    }
    std::vector<BtreeSplitImage> images;
    images.reserve(count);
    for (std::size_t at = kBtreeSplitFixedSize; at < in.size(); at += kBtreeSplitEntrySize) {
        images.push_back({Load<PageId>(in, at), in.subspan(at + 8, kPageSize)});
    }
    return images;
}

// ---- PACKED_BTREE_SPLIT --------------------------------------------------

StatusOr<std::size_t> EncodePackedBtreeSplit(std::span<std::byte> out,
                                                     std::span<const BtreeSplitImage> images) {
    if (images.empty()) {
        return Status::InvalidArgument("wal payload: a PACKED_BTREE_SPLIT names at least one page");
    }
    if (images.size() > kMaxBtreeSplitPages) {
        return Status::InvalidArgument("wal payload: a PACKED_BTREE_SPLIT names more than " +
                                       std::to_string(kMaxBtreeSplitPages) + " pages");
    }
    // The verbatim record's size bounds this one's (FY-R6), and leaves at
    // least a page of `out` past every entry's header for the packer.
    if (Status s = CheckOutputSize(out, BtreeSplitSize(images.size()), "PACKED_BTREE_SPLIT");
        !s.ok()) {
        return s;
    }
    Store<std::uint32_t>(out, 0, static_cast<std::uint32_t>(images.size()));
    Store<std::uint32_t>(out, 4, 0);
    std::size_t at = kPackedSplitFixedSize;
    for (const BtreeSplitImage& image : images) {
        if (image.image.size() != kPageSize) {
            return Status::InvalidArgument("wal payload: a PACKED_BTREE_SPLIT image is not one page");
        }
        Store<PageId>(out, at, image.page_id);
        Store<std::uint32_t>(out, at + 4, 0);  // form, then the reserved byte and u16
        const std::size_t body = at + kPackedSplitEntryHeaderSize;
        const std::size_t packed = EncodeShortestPageImage(
            std::span<const std::byte, kPageSize>(image.image.data(), kPageSize), out.subspan(body));
        if (packed == 0) {
            std::memcpy(out.data() + body, image.image.data(), kPageSize);
            at = body + kPageSize;
            continue;
        }
        Store<std::uint8_t>(out, at + 4, kSplitPagePacked);
        const std::size_t end = body + AlignToRecord(packed);
        // The packer may leave a byte it stored and did not keep past its
        // answer: the padding is zeroed here, never assumed.
        std::memset(out.data() + body + packed, 0, end - body - packed);
        at = end;
    }
    return at;
}

StatusOr<std::vector<BtreeSplitImage>> DecodePackedBtreeSplit(std::span<const std::byte> in,
                                                              std::vector<std::byte>& pages,
                                                              bool needs_a_packed_page) {
    const auto refuse = [](const std::string& why) {
        return Status::Corruption("wal payload: PACKED_BTREE_SPLIT " + why);
    };
    // Built on a refusal only: redo decodes every split it replays.
    const auto refuse_entry = [&refuse](std::uint32_t k, const std::string& why) {
        return refuse("entry " + std::to_string(k) + " " + why);
    };
    if (Status s = CheckInputSize(in, kPackedSplitFixedSize, "PACKED_BTREE_SPLIT"); !s.ok()) {
        return s;
    }
    const std::uint32_t count = Load<std::uint32_t>(in, 0);
    if (count == 0 || count > kMaxBtreeSplitPages) {
        return refuse("names " + std::to_string(count) + " pages");
    }
    if (Load<std::uint32_t>(in, 4) != 0) return refuse("has a nonzero reserved field");
    pages.assign(std::size_t{count} * kPageSize, std::byte{0});
    std::vector<BtreeSplitImage> images;
    images.reserve(count);
    std::size_t packed_pages = 0;
    std::size_t at = kPackedSplitFixedSize;
    for (std::uint32_t k = 0; k < count; ++k) {
        if (in.size() - at < kPackedSplitEntryHeaderSize) return refuse_entry(k, "runs past its payload");
        const PageId page_id = Load<PageId>(in, at);
        const std::uint8_t form = Load<std::uint8_t>(in, at + 4);
        if (Load<std::uint8_t>(in, at + 5) != 0 || Load<std::uint16_t>(in, at + 6) != 0) {
            return refuse_entry(k, "has a nonzero reserved field");
        }
        const std::size_t body = at + kPackedSplitEntryHeaderSize;
        const auto page = std::span<std::byte, kPageSize>(pages.data() + std::size_t{k} * kPageSize,
                                                          kPageSize);
        std::size_t len;
        if (form == kSplitPageVerbatim) {
            len = kPageSize;
            if (in.size() - body < len) return refuse_entry(k, "runs past its payload");
            std::memcpy(page.data(), in.data() + body, kPageSize);
        } else if (form == kSplitPagePacked) {
            if (in.size() - body < kPackedImagePrefixSize) {
                return refuse_entry(k, "cuts its packed prefix short");
            }
            len = AlignToRecord(kPackedImagePrefixSize +
                                Load<std::uint16_t>(in, body + kPackedImageLenOffset));
            if (in.size() - body < len) return refuse_entry(k, "runs past its payload");
            if (Status s = DecodePackedPageImage(in.subspan(body, len), page); !s.ok()) {
                return s.WithContext("PACKED_BTREE_SPLIT entry " + std::to_string(k));
            }
            ++packed_pages;
        } else {
            return refuse_entry(k, "has form " + std::to_string(form) + ", not one this build reads");
        }
        images.push_back({page_id, page});
        at = body + len;
    }
    if (at != in.size()) {
        return refuse("carries " + std::to_string(in.size() - at) + " bytes past its last entry");
    }
    if (packed_pages == 0 && needs_a_packed_page) return refuse("packs no page");
    return images;
}

StatusOr<std::vector<BtreeSplitImage>> DecodeSplitPages(RecordType type,
                                                        std::span<const std::byte> in,
                                                        std::vector<std::byte>& pages) {
    if (type == RecordType::kPackedBtreeSplit) return DecodePackedBtreeSplit(in, pages);
    // BTREE_UNLINK has one form, the packed page list, whose pages may all
    // be carried verbatim inside it.
    if (type == RecordType::kBtreeUnlink) {
        return DecodePackedBtreeSplit(in, pages, /*needs_a_packed_page=*/false);
    }
    return DecodeBtreeSplit(in);
}

// ---- CHECKPOINT_BEGIN ----------------------------------------------------

std::size_t CheckpointBeginSize(std::size_t txn_count, std::size_t dirty_count,
                                std::size_t pending_count) noexcept {
    return kCheckpointBeginFixedSize + txn_count * kActiveTxnEntrySize +
           dirty_count * kDirtyEntrySize +
           (pending_count == 0 ? 0
                               : kPendingLeafCountSize + pending_count * kPendingLeafEntrySize);
}

StatusOr<std::size_t> EncodeCheckpointBegin(std::span<std::byte> out,
                                            std::span<const CheckpointActiveTxn> active_txns,
                                            std::span<const CheckpointDirtyPage> dirty_pages,
                                            std::span<const CheckpointPendingLeaf> pending_leaves) {
    if (active_txns.size() > 0xFFFFFFFFull || dirty_pages.size() > 0xFFFFFFFFull ||
        pending_leaves.size() > 0xFFFFFFFFull) {
        return Status::InvalidArgument("wal payload: CHECKPOINT_BEGIN table longer than a uint32");
    }
    const std::size_t total =
        CheckpointBeginSize(active_txns.size(), dirty_pages.size(), pending_leaves.size());
    if (Status s = CheckOutputSize(out, total, "CHECKPOINT_BEGIN"); !s.ok()) {
        return s;
    }
    for (const CheckpointActiveTxn& entry : active_txns) {
        if (entry.txn_id > kMaxTxnId) {
            return Status::InvalidArgument("wal payload: CHECKPOINT_BEGIN txn_id exceeds 48 bits");
        }
        if (entry.txn_id == kNoTxnId) {
            return Status::InvalidArgument("wal payload: CHECKPOINT_BEGIN lists txn_id 0");
        }
    }

    Store<std::uint32_t>(out, kCheckpointTxnCountOffset,
                         static_cast<std::uint32_t>(active_txns.size()));
    Store<std::uint32_t>(out, kCheckpointDirtyCountOffset,
                         static_cast<std::uint32_t>(dirty_pages.size()));

    std::size_t at = kCheckpointBeginFixedSize;
    for (const CheckpointActiveTxn& entry : active_txns) {
        Store<std::uint64_t>(out, at + kActiveTxnIdOffset, entry.txn_id);
        // No validation of last_undo_ptr here. `UndoPtrIsPlausible` lives in
        // txn/ and this layer must not reach up for it; the value is checked
        // where it is *followed*, which is recovery's undo phase (RC05), and
        // kNoUndoPtr is legal and means "wrote nothing yet".
        Store<std::uint64_t>(out, at + kActiveTxnLastUndoPtrOffset, entry.last_undo_ptr);
        at += kActiveTxnEntrySize;
    }
    for (const CheckpointDirtyPage& entry : dirty_pages) {
        Store<PageId>(out, at + kDirtyPageIdOffset, entry.page_id);
        Store<Lsn>(out, at + kDirtyRecLsnOffset, entry.rec_lsn);
        at += kDirtyEntrySize;
    }
    if (!pending_leaves.empty()) {
        Store<std::uint32_t>(out, at, static_cast<std::uint32_t>(pending_leaves.size()));
        at += kPendingLeafCountSize;
        for (const CheckpointPendingLeaf& entry : pending_leaves) {
            Store<PageId>(out, at + kPendingLeafPageIdOffset, entry.page_id);
            Store<Lsn>(out, at + kPendingLeafLsnOffset, entry.unlink_lsn);
            at += kPendingLeafEntrySize;
        }
    }
    return total;
}

StatusOr<DecodedCheckpointBegin> DecodeCheckpointBegin(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kCheckpointBeginFixedSize, "CHECKPOINT_BEGIN"); !s.ok()) {
        return s;
    }

    const auto txn_count = Load<std::uint32_t>(in, kCheckpointTxnCountOffset);
    const auto dirty_count = Load<std::uint32_t>(in, kCheckpointDirtyCountOffset);
    // Sized from the payload before anything is reserved, so a corrupt count
    // cannot ask for an allocation the record does not back with bytes.
    const std::size_t needed = CheckpointBeginSize(txn_count, dirty_count);
    if (in.size() < needed) {
        return Status::Corruption("wal payload: CHECKPOINT_BEGIN counts run past the payload");
    }

    DecodedCheckpointBegin decoded{};
    decoded.active_txns.reserve(txn_count);
    decoded.dirty_pages.reserve(dirty_count);

    std::size_t at = kCheckpointBeginFixedSize;
    for (std::uint32_t i = 0; i < txn_count; ++i) {
        CheckpointActiveTxn entry{};
        entry.txn_id = Load<std::uint64_t>(in, at + kActiveTxnIdOffset);
        entry.last_undo_ptr = Load<std::uint64_t>(in, at + kActiveTxnLastUndoPtrOffset);
        if (Status s = CheckTxnId(entry.txn_id, "CHECKPOINT_BEGIN txn_id"); !s.ok()) {
            return s;
        }
        decoded.active_txns.push_back(entry);
        at += kActiveTxnEntrySize;
    }
    for (std::uint32_t i = 0; i < dirty_count; ++i) {
        CheckpointDirtyPage entry{};
        entry.page_id = Load<PageId>(in, at + kDirtyPageIdOffset);
        entry.rec_lsn = Load<Lsn>(in, at + kDirtyRecLsnOffset);
        if (entry.page_id == kInvalidPageId) {
            return Status::Corruption("wal payload: CHECKPOINT_BEGIN dirty table names the "
                                      "invalid page id");
        }
        decoded.dirty_pages.push_back(entry);
        at += kDirtyEntrySize;
    }
    // The pending leaves' section, where the record carries one.
    if (in.size() >= at + kPendingLeafCountSize) {
        const auto pending_count = Load<std::uint32_t>(in, at);
        at += kPendingLeafCountSize;
        if ((in.size() - at) / kPendingLeafEntrySize < pending_count) {
            return Status::Corruption(
                "wal payload: CHECKPOINT_BEGIN pending-leaf count runs past the payload");
        }
        decoded.pending_leaves.reserve(pending_count);
        for (std::uint32_t i = 0; i < pending_count; ++i) {
            CheckpointPendingLeaf entry{};
            entry.page_id = Load<PageId>(in, at + kPendingLeafPageIdOffset);
            entry.unlink_lsn = Load<Lsn>(in, at + kPendingLeafLsnOffset);
            if (entry.page_id == kInvalidPageId) {
                return Status::Corruption("wal payload: CHECKPOINT_BEGIN pending leaves name the "
                                          "invalid page id");
            }
            decoded.pending_leaves.push_back(entry);
            at += kPendingLeafEntrySize;
        }
    }
    return decoded;
}

// ---- CHECKPOINT_END ------------------------------------------------------

StatusOr<std::size_t> EncodeCheckpointEnd(std::span<std::byte> out,
                                          const CheckpointEndPayload& fields) {
    if (Status s = CheckOutputSize(out, kCheckpointEndPayloadSize, "CHECKPOINT_END"); !s.ok()) {
        return s;
    }
    Store<Lsn>(out, kCheckpointEndRedoStartOffset, fields.redo_start_lsn);
    Store<std::uint64_t>(out, kCheckpointEndWallTimeOffset, fields.wall_time_us);
    return kCheckpointEndPayloadSize;
}

StatusOr<CheckpointEndPayload> DecodeCheckpointEnd(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kCheckpointEndBaseSize, "CHECKPOINT_END"); !s.ok()) {
        return s;
    }
    CheckpointEndPayload fields{};
    fields.redo_start_lsn = Load<Lsn>(in, kCheckpointEndRedoStartOffset);
    if (in.size() >= kCheckpointEndPayloadSize) {
        fields.wall_time_us = Load<std::uint64_t>(in, kCheckpointEndWallTimeOffset);
    }
    return fields;
}

// ---- ASSERT_RESERVE / ASSERT_BUILD ---------------------------------------

StatusOr<std::size_t> EncodeAssertEntry(std::span<std::byte> out,
                                        const AssertEntryPayload& fields,
                                        std::span<const std::byte> entry,
                                        std::span<const std::byte> key) {
    if (entry.size() > 0xFFFF) {
        return Status::InvalidArgument("wal payload: assert entry longer than a uint16 length");
    }
    if (key.size() > kMaxAssertKeyBytes) {
        return Status::InvalidArgument("wal payload: assert group key longer than a uint16 length");
    }
    const std::size_t total = kAssertEntryFixedSize + entry.size() + key.size();
    if (Status s = CheckOutputSize(out, total, "ASSERT_RESERVE"); !s.ok()) {
        return s;
    }

    Store<std::uint64_t>(out, kAssertEntryAssertionIdOffset, fields.assertion_id);
    Store<std::uint16_t>(out, kAssertEntryIndexOffset, fields.index);
    // From the spans, never the caller's fields, so the lengths on disk and
    // the bytes on disk cannot disagree.
    Store<std::uint16_t>(out, kAssertEntryEntryLenOffset,
                         static_cast<std::uint16_t>(entry.size()));
    Store<std::uint16_t>(out, kAssertEntryKeyLenOffset, static_cast<std::uint16_t>(key.size()));
    Store<std::uint16_t>(out, kAssertEntryReservedOffset, 0);
    Store<std::uint32_t>(out, kAssertEntryGroupIdOffset, fields.group_id);
    if (!entry.empty()) {
        std::memcpy(out.data() + kAssertEntryFixedSize, entry.data(), entry.size());
    }
    if (!key.empty()) {
        std::memcpy(out.data() + kAssertEntryFixedSize + entry.size(), key.data(), key.size());
    }
    return total;
}

StatusOr<DecodedAssertEntry> DecodeAssertEntry(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAssertEntryFixedSize, "ASSERT_RESERVE"); !s.ok()) {
        return s;
    }

    DecodedAssertEntry decoded{};
    decoded.fields.assertion_id = Load<std::uint64_t>(in, kAssertEntryAssertionIdOffset);
    decoded.fields.index = Load<std::uint16_t>(in, kAssertEntryIndexOffset);
    decoded.fields.entry_len = Load<std::uint16_t>(in, kAssertEntryEntryLenOffset);
    decoded.fields.key_len = Load<std::uint16_t>(in, kAssertEntryKeyLenOffset);
    decoded.fields.reserved = Load<std::uint16_t>(in, kAssertEntryReservedOffset);
    decoded.fields.group_id = Load<std::uint32_t>(in, kAssertEntryGroupIdOffset);

    const std::size_t tail =
        std::size_t{decoded.fields.entry_len} + std::size_t{decoded.fields.key_len};
    if (Status s = CheckInputSize(in, kAssertEntryFixedSize + tail, "ASSERT_RESERVE"); !s.ok()) {
        return s;
    }
    decoded.entry = in.subspan(kAssertEntryFixedSize, decoded.fields.entry_len);
    decoded.key =
        in.subspan(kAssertEntryFixedSize + decoded.fields.entry_len, decoded.fields.key_len);
    return decoded;
}

// ---- ASSERT_COMMIT -------------------------------------------------------

std::uint16_t DecodedAssertCommit::index_at(std::uint16_t i) const noexcept {
    return Load<std::uint16_t>(indexes, std::size_t{i} * sizeof(std::uint16_t));
}

StatusOr<std::size_t> EncodeAssertCommit(std::span<std::byte> out,
                                         const AssertCommitPayload& fields,
                                         std::span<const std::uint16_t> indexes) {
    if (indexes.size() > 0xFFFF) {
        return Status::InvalidArgument("wal payload: assert commit names more entries than a "
                                       "uint16 count");
    }
    const std::size_t total = kAssertCommitFixedSize + indexes.size() * sizeof(std::uint16_t);
    if (Status s = CheckOutputSize(out, total, "ASSERT_COMMIT"); !s.ok()) {
        return s;
    }

    Store<std::uint64_t>(out, kAssertCommitAssertionIdOffset, fields.assertion_id);
    Store<std::uint16_t>(out, kAssertCommitCountOffset,
                         static_cast<std::uint16_t>(indexes.size()));
    Store<std::uint16_t>(out, kAssertCommitReservedOffset, 0);
    for (std::size_t i = 0; i < indexes.size(); ++i) {
        Store<std::uint16_t>(out, kAssertCommitFixedSize + i * sizeof(std::uint16_t),
                             indexes[i]);
    }
    return total;
}

StatusOr<DecodedAssertCommit> DecodeAssertCommit(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAssertCommitFixedSize, "ASSERT_COMMIT"); !s.ok()) {
        return s;
    }

    DecodedAssertCommit decoded{};
    decoded.fields.assertion_id = Load<std::uint64_t>(in, kAssertCommitAssertionIdOffset);
    decoded.fields.count = Load<std::uint16_t>(in, kAssertCommitCountOffset);
    decoded.fields.reserved = Load<std::uint16_t>(in, kAssertCommitReservedOffset);

    const std::size_t tail = std::size_t{decoded.fields.count} * sizeof(std::uint16_t);
    if (Status s = CheckInputSize(in, kAssertCommitFixedSize + tail, "ASSERT_COMMIT"); !s.ok()) {
        return s;
    }
    decoded.indexes = in.subspan(kAssertCommitFixedSize, tail);
    return decoded;
}

// ---- ASSERT_ROLLBACK -----------------------------------------------------

StatusOr<std::size_t> EncodeAssertRollback(std::span<std::byte> out,
                                           const AssertRollbackPayload& fields,
                                           std::span<const std::byte> key) {
    if (key.size() > kMaxAssertKeyBytes) {
        return Status::InvalidArgument("wal payload: assert group key longer than a uint16 length");
    }
    const std::size_t total = kAssertRollbackFixedSize + key.size();
    if (Status s = CheckOutputSize(out, total, "ASSERT_ROLLBACK"); !s.ok()) {
        return s;
    }

    Store<std::uint64_t>(out, kAssertRollbackAssertionIdOffset, fields.assertion_id);
    Store<std::int64_t>(out, kAssertRollbackDeltaOffset, fields.delta);
    Store<std::uint16_t>(out, kAssertRollbackIndexOffset, fields.index);
    Store<std::uint16_t>(out, kAssertRollbackKeyLenOffset,
                         static_cast<std::uint16_t>(key.size()));
    Store<std::uint32_t>(out, kAssertRollbackReservedOffset, 0);
    if (!key.empty()) {
        std::memcpy(out.data() + kAssertRollbackFixedSize, key.data(), key.size());
    }
    return total;
}

StatusOr<DecodedAssertRollback> DecodeAssertRollback(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAssertRollbackFixedSize, "ASSERT_ROLLBACK"); !s.ok()) {
        return s;
    }

    DecodedAssertRollback decoded{};
    decoded.fields.assertion_id = Load<std::uint64_t>(in, kAssertRollbackAssertionIdOffset);
    decoded.fields.delta = Load<std::int64_t>(in, kAssertRollbackDeltaOffset);
    decoded.fields.index = Load<std::uint16_t>(in, kAssertRollbackIndexOffset);
    decoded.fields.key_len = Load<std::uint16_t>(in, kAssertRollbackKeyLenOffset);
    decoded.fields.reserved = Load<std::uint32_t>(in, kAssertRollbackReservedOffset);

    if (Status s = CheckInputSize(in, kAssertRollbackFixedSize + decoded.fields.key_len,
                                  "ASSERT_ROLLBACK");
        !s.ok()) {
        return s;
    }
    decoded.key = in.subspan(kAssertRollbackFixedSize, decoded.fields.key_len);
    return decoded;
}

// ---- ASSERT_DROP ---------------------------------------------------------

StatusOr<std::size_t> EncodeAssertDrop(std::span<std::byte> out,
                                       const AssertDropPayload& fields) {
    if (Status s = CheckOutputSize(out, kAssertDropPayloadSize, "ASSERT_DROP"); !s.ok()) {
        return s;
    }
    Store<std::uint64_t>(out, kAssertDropAssertionIdOffset, fields.assertion_id);
    return kAssertDropPayloadSize;
}

StatusOr<AssertDropPayload> DecodeAssertDrop(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAssertDropPayloadSize, "ASSERT_DROP"); !s.ok()) {
        return s;
    }
    AssertDropPayload fields{};
    fields.assertion_id = Load<std::uint64_t>(in, kAssertDropAssertionIdOffset);
    return fields;
}

// ---- ASSERT_SNAPSHOT -----------------------------------------------------

StatusOr<std::size_t> EncodeAssertSnapshot(std::span<std::byte> out,
                                          const AssertSnapshotPayload& fields,
                                          std::span<const SnapshotGroupEntry> groups) {
    if (fields.chunk_count == 0 || fields.chunk_index >= fields.chunk_count) {
        return Status::InvalidArgument("wal payload: assert snapshot chunk " +
                                       std::to_string(fields.chunk_index) + " of " +
                                       std::to_string(fields.chunk_count) +
                                       " is no place in a run");
    }
    std::size_t total = kAssertSnapshotFixedSize;
    for (const SnapshotGroupEntry& group : groups) {
        if (group.key.size() > 0xFFFFFFFFull) {
            return Status::InvalidArgument(
                "wal payload: assert snapshot group key longer than a uint32 length");
        }
        total += AssertSnapshotGroupBytes(group.key.size());
    }
    if (Status s = CheckOutputSize(out, total, "ASSERT_SNAPSHOT"); !s.ok()) {
        return s;
    }

    Store<std::uint64_t>(out, kAssertSnapshotAssertionIdOffset, fields.assertion_id);
    // From the span, never the caller's field, so the count on disk and the
    // blocks on disk cannot disagree.
    Store<std::uint32_t>(out, kAssertSnapshotGroupCountOffset,
                         static_cast<std::uint32_t>(groups.size()));
    Store<std::uint16_t>(out, kAssertSnapshotChunkIndexOffset, fields.chunk_index);
    Store<std::uint16_t>(out, kAssertSnapshotChunkCountOffset, fields.chunk_count);

    std::size_t at = kAssertSnapshotFixedSize;
    for (const SnapshotGroupEntry& group : groups) {
        Store<std::uint32_t>(out, at + kAssertSnapshotGroupIdOffset, group.group_id);
        Store<std::uint32_t>(out, at + kAssertSnapshotGroupKeyLenOffset,
                             static_cast<std::uint32_t>(group.key.size()));
        Store<std::uint64_t>(out, at + kAssertSnapshotGroupCountValueOffset,
                             static_cast<std::uint64_t>(group.count));
        Store<std::uint64_t>(out, at + kAssertSnapshotGroupSumOffset,
                             static_cast<std::uint64_t>(group.sum));
        if (!group.key.empty()) {
            std::memcpy(out.data() + at + kAssertSnapshotGroupFixedSize, group.key.data(),
                        group.key.size());
        }
        at += AssertSnapshotGroupBytes(group.key.size());
    }
    return total;
}

StatusOr<DecodedAssertSnapshot> DecodeAssertSnapshot(std::span<const std::byte> in) {
    if (Status s = CheckInputSize(in, kAssertSnapshotFixedSize, "ASSERT_SNAPSHOT"); !s.ok()) {
        return s;
    }

    DecodedAssertSnapshot decoded{};
    decoded.fields.assertion_id = Load<std::uint64_t>(in, kAssertSnapshotAssertionIdOffset);
    decoded.fields.group_count = Load<std::uint32_t>(in, kAssertSnapshotGroupCountOffset);
    decoded.fields.chunk_index = Load<std::uint16_t>(in, kAssertSnapshotChunkIndexOffset);
    decoded.fields.chunk_count = Load<std::uint16_t>(in, kAssertSnapshotChunkCountOffset);
    // A count of 0 is a pre-AY-S8 writer's word (payload.hpp) or wrong bytes;
    // an index past the count is wrong bytes. Neither is read as a chunk.
    if (decoded.fields.chunk_count == 0 ||
        decoded.fields.chunk_index >= decoded.fields.chunk_count) {
        return Status::Corruption("wal payload: ASSERT_SNAPSHOT names chunk " +
                                  std::to_string(decoded.fields.chunk_index) + " of " +
                                  std::to_string(decoded.fields.chunk_count) +
                                  ", which no run has");
    }

    // Sized from the payload before anything is reserved, the rule
    // `DecodeCheckpointBegin` above follows and for the same reason: the count
    // is bytes off a device, and a corrupt `group_count` must not ask for an
    // allocation the record does not back with bytes. Each block costs at least
    // its fixed part, so that is the bound.
    const std::size_t max_groups =
        (in.size() - kAssertSnapshotFixedSize) / kAssertSnapshotGroupFixedSize;
    if (decoded.fields.group_count > max_groups) {
        return Status::Corruption("wal payload: ASSERT_SNAPSHOT claims " +
                                  std::to_string(decoded.fields.group_count) +
                                  " groups, more than its " + std::to_string(in.size()) +
                                  " bytes can hold");
    }

    std::size_t at = kAssertSnapshotFixedSize;
    decoded.groups.reserve(decoded.fields.group_count);
    for (std::uint32_t i = 0; i < decoded.fields.group_count; ++i) {
        // Every block is bounds-checked before it is read, because
        // `group_count` is bytes off a device: a record claiming more groups
        // than it carries must be Corruption and never a read past the end.
        if (Status s = CheckInputSize(in, at + kAssertSnapshotGroupFixedSize, "ASSERT_SNAPSHOT");
            !s.ok()) {
            return s;
        }
        SnapshotGroupEntry group;
        group.group_id = Load<std::uint32_t>(in, at + kAssertSnapshotGroupIdOffset);
        const std::uint32_t key_len = Load<std::uint32_t>(in, at + kAssertSnapshotGroupKeyLenOffset);
        group.count = static_cast<std::int64_t>(
            Load<std::uint64_t>(in, at + kAssertSnapshotGroupCountValueOffset));
        group.sum = static_cast<std::int64_t>(
            Load<std::uint64_t>(in, at + kAssertSnapshotGroupSumOffset));

        const std::size_t key_at = at + kAssertSnapshotGroupFixedSize;
        if (Status s = CheckInputSize(in, key_at + key_len, "ASSERT_SNAPSHOT"); !s.ok()) {
            return s;
        }
        group.key = in.subspan(key_at, key_len);
        decoded.groups.push_back(group);
        at = key_at + key_len;
    }
    return decoded;
}

}  // namespace kds::wal
