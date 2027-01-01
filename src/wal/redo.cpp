#include "kds/wal/redo.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <vector>

#include "kds/base/function_ref.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/cabin_bound_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/undo_page.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/payload.hpp"

namespace kds::wal {
namespace {

// A record with no page target changes no page: transaction boundaries and
// checkpoint control. Analysis read them; redo has nothing to apply.
bool TouchesNoPage(RecordType type) noexcept {
    switch (type) {
        case RecordType::kTxnBegin:
        case RecordType::kTxnCommit:
        case RecordType::kTxnAbort:
        case RecordType::kCheckpointBegin:
        case RecordType::kCheckpointEnd:
        case RecordType::kPad:
        // A backup's bounds (BR-S2) describe a window, not a page.
        case RecordType::kBackupBegin:
        case RecordType::kBackupEnd:
            return true;
        default:
            return false;
    }
}

// Formats the page the record describes.
Status ApplyPageInit(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto fields = DecodePageInit(record.payload);
    if (!fields.ok()) {
        return fields.status();
    }
    const auto type = static_cast<PageType>(fields.value().page_type);

    // A heap page (and a btree leaf, which is one) needs its min_key set at
    // format time and never again - invariant 2. Every other class formats
    // through the common header alone.
    // The owner rides the record (page.md §2a): a 12-byte pre-§2a record
    // decodes as owner 0, so replaying old log leaves old pages exactly as
    // unattributed as the build that wrote them did.
    const std::uint64_t owner_oid = fields.value().owner_oid;
    if (type == PageType::kHeap || type == PageType::kBtreeLeaf || type == PageType::kHeapData) {
        auto view = heap::PageView::CreateEmptyAs(page, fields.value().min_key, type, owner_oid);
        if (!view.ok()) {
            return view.status();
        }
        return Status::OK();
    }
    if (type == PageType::kVarHeap) {
        if (Status s = varheap::FormatPage(page, owner_oid); !s.ok()) {
            return s;
        }
        return Status::OK();
    }
    if (type == PageType::kCabinBound) {
        // Not the generic arm below: BoundCabinPage::Format writes a body -
        // entry_count 0 and next_page_id = kInvalidPageId - and a zeroed
        // body reads next_page_id as page 0, the superblock. The record's owner_oid is deliberately ignored: Format stamps 0,
        // Grow logs 0, and honoring a nonzero one here would be the
        // divergence, not the fidelity.
        if (Status s = storage::cabin::BoundCabinPage::Format(page); !s.ok()) {
            return s;
        }
        return Status::OK();
    }
    storage::FormatPage(page, type, /*flags=*/0, owner_oid);
    return Status::OK();
}

Status ApplyHeapWrite(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    // A B+ tree leaf's rows arrive as BTREE_INSERT (BD-R3 E2): a HEAP_INSERT
    // naming one would replay a mid-leaf row over its neighbour through the
    // overwrite arm below, so it is not this page's record.
    if (record.type() == RecordType::kHeapInsert &&
        storage::RawPageType(page) == static_cast<std::uint8_t>(PageType::kBtreeLeaf)) {
        return Status::Corruption("HEAP_INSERT names a B+ tree leaf, whose rows are BTREE_INSERTs");
    }
    auto decoded = DecodeHeapWrite(record.payload);
    if (!decoded.ok()) {
        return decoded.status();
    }
    heap::PageView view(page);
    const std::uint16_t slot = decoded.value().fields.slot;
    // RedoWriteTuple takes a heap data page's free slot as a reused insert
    // (DN-R2). An overwrite names a live row, so one meeting a free slot is
    // not this page's record - Corruption, as a dead slot is.
    if (record.type() == RecordType::kHeapOverwrite) {
        auto info = view.DebugSlotInfo(slot);
        if (info.ok() && (info.value().flags & heap::kSlotFlagFree) != 0) {
            return Status::Corruption("HEAP_OVERWRITE names free slot " + std::to_string(slot) +
                                      "; only a reused insert takes a free slot");
        }
    }
    // **DN-R10 again at redo**: a heap data page holds no row below its
    // `min_key` (invariant 3), whichever slot the row took.
    if (record.type() == RecordType::kHeapInsert &&
        storage::RawPageType(page) == static_cast<std::uint8_t>(PageType::kHeapData)) {
        auto id = KeystoneIdOfPayload(decoded.value().tuple);
        if (!id.ok()) return id.status();
        if (id.value() < view.min_key()) {
            return Status::Corruption("HEAP_INSERT places Keystone " + std::to_string(id.value()) +
                                      " on a data page whose min_key is " +
                                      std::to_string(view.min_key()));
        }
    }
    return view.RedoWriteTuple(slot, decoded.value().tuple, decoded.value().fields.trx_id,
                               decoded.value().fields.undo_ptr);
}

Status ApplyDeleteMark(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto fields = DecodeHeapDeleteMark(record.payload);
    if (!fields.ok()) {
        return fields.status();
    }
    heap::PageView view(page);
    // DeleteMark re-stamps rather than failing on an already-marked slot,
    // so this is idempotent without a special case - and rollback's clear
    // is HEAP_DELETE_UNMARK, a *different* record, so redo never has to
    // guess which direction a mark record meant (RC05, 2026-08-11).
    return view.DeleteMark(fields.value().slot, fields.value().trx_id);
}

Status ApplyDeleteUnmark(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto fields = DecodeHeapDeleteUnmark(record.payload);
    if (!fields.ok()) {
        return fields.status();
    }
    heap::PageView view(page);
    // Idempotent for the same reason its counterpart is: clearing a mark
    // that is already clear re-stamps the same header and moves no other
    // byte.
    return view.ClearDeleteMark(fields.value().slot, fields.value().trx_id,
                                fields.value().undo_ptr);
}

Status ApplySlotFree(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto fields = DecodeSlotRetire(record.payload);
    if (!fields.ok()) {
        return fields.status();
    }
    heap::PageView view(page);
    // Idempotent: FreeSlot answers OK on a slot already free.
    return view.FreeSlot(fields.value().slot);
}

Status ApplySlotRetire(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto fields = DecodeSlotRetire(record.payload);
    if (!fields.ok()) {
        return fields.status();
    }
    heap::PageView view(page);
    Status s = view.RetireSlot(fields.value().slot);
    // Already dead is the re-application case, not a failure: RetireSlot
    // answers NotFound for both "out of range" and "already dead", and
    // only the first is a real problem here. The slot count tells them
    // apart.
    if (s.code() == StatusCode::kNotFound && fields.value().slot < view.slot_count()) {
        return Status::OK();
    }
    return s;
}

// The record carries the undo record's **tail** - its bytes from
// `target_page_id` onward - plus the two chain links as payload fields
// (docs/spec/txn.md §3.5). Reassembling those two halves is the whole
// applier; the tail carries the fields naming *which tuple* a before-image
// belongs to, so the log alone rebuilds the chain.
Status ApplyUndoWrite(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto decoded = DecodeUndoWrite(record.payload);
    if (!decoded.ok()) {
        return decoded.status();
    }
    auto tail = txn::DecodeUndoRecordTail(decoded.value().tail);
    if (!tail.ok()) {
        return tail.status();
    }

    // The links are the payload's; everything else is the tail's. One
    // assembly point, so neither half can be read from the wrong place.
    txn::UndoRecordFields fields = tail.value().fields;
    fields.prior_trx_id = decoded.value().fields.prior_trx_id;
    fields.prior_undo_ptr = decoded.value().fields.prior_undo_ptr;

    return txn::UndoPageWriteAt(page, decoded.value().fields.offset, fields, tail.value().image);
}

Status ApplyVarHeapAppend(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto decoded = DecodeVarHeapAppend(record.payload);
    if (!decoded.ok()) {
        return decoded.status();
    }
    return varheap::PageWriteAt(page, decoded.value().fields.slot, decoded.value().value);
}

Status ApplyVarHeapRefill(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto decoded = DecodeVarHeapAppend(record.payload);
    if (!decoded.ok()) return decoded.status();
    const std::uint16_t slot = decoded.value().fields.slot;
    // Re-application, reachable as ApplyVarHeapAppend's is: the value is there
    // and the page's LSN is not. The same bytes, or the record is refused.
    if (auto held = varheap::PageRead(page, slot);
        held.ok() && std::ranges::equal(held.value(), decoded.value().value)) {
        return Status::OK();
    }
    return varheap::PageRefill(page, slot, decoded.value().value,
                               /*superseded=*/record.type() == RecordType::kVarHeapReplace);
}

Status ApplyVarHeapRelease(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto decoded = DecodeVarHeapRelease(record.payload);
    if (!decoded.ok()) {
        return decoded.status();
    }
    // No re-application test, because the applier *is* one (PageRelease is
    // idempotent). Every other applier here needs one because it writes
    // bytes that differ from what a second application would write.
    return varheap::PageRelease(page, decoded.value().slot);
}

Status ApplyIndexInsert(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    auto decoded = DecodeIndexInsert(record.payload);
    if (!decoded.ok()) {
        return decoded.status();
    }
    index::IndexLeafView leaf(page);

    // An index entry's position is a function of its bytes (entries sort by
    // the whole entry, IX4b), so re-inserting reproduces the same slot rather
    // than appending a duplicate. The re-application check is therefore a
    // comparison against what is already there.
    const std::uint16_t slot = decoded.value().fields.slot;
    if (slot < leaf.entry_count()) {
        auto existing = leaf.Entry(slot);
        if (!existing.ok()) {
            return existing.status();
        }
        if (existing.value().size() == decoded.value().entry.size() &&
            std::memcmp(existing.value().data(), decoded.value().entry.data(),
                        existing.value().size()) == 0) {
            return Status::OK();
        }
    }

    auto landed = leaf.InsertEntry(decoded.value().entry);
    if (!landed.ok()) {
        return landed.status();
    }
    if (landed.value() != slot) {
        // The sort order put it somewhere the writer did not - so the leaf
        // is not in the state the record was written against.
        return Status::Corruption("redo placed an index entry at slot " +
                                  std::to_string(landed.value()) + ", but the record names " +
                                  std::to_string(slot));
    }
    return Status::OK();
}

// The siblings' stance (3f07eda's review, C2): a record that is not this
// page's is refused, never applied - a heap page's body+4 read as an entry
// count is exactly the forged bound the anchor accessors refuse.
Status ApplyAnchorUpdate(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kAnchor)) {
        return Status::Corruption("ANCHOR_UPDATE names page type " +
                                  std::to_string(storage::RawPageType(page)) + ", not an anchor");
    }
    auto decoded = DecodeAnchorUpdate(record.payload);
    if (!decoded.ok()) {
        return decoded.status();
    }
    if (decoded.value().index_oid == 0) {
        storage::SetAnchorClusteredRoot(page, decoded.value().root);
        return Status::OK();
    }
    // A full or forged table here means the log and the page disagree -
    // Corruption whatever the accessor's own spelling (its
    // ResourceExhausted is a live-path answer, not a replay one).
    if (Status s = storage::SetAnchorIndexRoot(page, decoded.value().index_oid,
                                               decoded.value().root);
        !s.ok()) {
        return Status::Corruption(s.message());
    }
    return Status::OK();
}

// **A slot removed** (ANCHOR_SLOT_REMOVE, BY-R5). Strict: the page is below
// the record's LSN, so every ANCHOR_UPDATE that named the oid has been
// applied to it, and a slot it does not hold is a record that is not this
// page's.
Status ApplyAnchorSlotRemove(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kAnchor)) {
        return Status::Corruption("ANCHOR_SLOT_REMOVE names page type " +
                                  std::to_string(storage::RawPageType(page)) + ", not an anchor");
    }
    auto index_oid = DecodeAnchorSlotRemove(record.payload);
    if (!index_oid.ok()) return index_oid.status();
    if (Status s = storage::RemoveAnchorIndexSlot(page, index_oid.value()); !s.ok()) {
        return Status::Corruption("ANCHOR_SLOT_REMOVE: " + s.message());
    }
    return Status::OK();
}

// **A row placed where its key sorts** (BTREE_INSERT, BD-R3 E2). Strict:
// redo reaches this only for a page below the record's LSN, so the leaf is
// the one the record was written against, and the slot the record names is
// the one the live placement's search answered - `btree::SearchLeaf` on the
// same leaf. Anything else is a record that is not this page's, and is
// refused rather than placed.
Status ApplyBtreeInsert(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kBtreeLeaf)) {
        return Status::Corruption("BTREE_INSERT names page type " +
                                  std::to_string(storage::RawPageType(page)) +
                                  ", not a B+ tree leaf");
    }
    auto decoded = DecodeHeapWrite(record.payload);
    if (!decoded.ok()) return decoded.status();
    auto key = KeystoneIdOfPayload(decoded.value().tuple);
    if (!key.ok()) return key.status();
    heap::PageView view(page);
    auto at = btree::SearchLeaf(view, key.value());
    if (!at.ok()) return at.status();
    const std::uint16_t slot = decoded.value().fields.slot;
    if (at.value().present || at.value().at != slot) {
        return Status::Corruption("BTREE_INSERT of key " + std::to_string(key.value()) +
                                  " names slot " + std::to_string(slot) + ", where the leaf " +
                                  (at.value().present ? std::string("already holds the key")
                                                      : "sorts it at slot " +
                                                            std::to_string(at.value().at)));
    }
    auto placed = view.InsertTupleAt(slot, decoded.value().tuple, decoded.value().fields.trx_id,
                                     decoded.value().fields.undo_ptr);
    return placed.ok() ? Status::OK() : placed.status();
}

// The applier for a record that changes the one page its envelope names,
// or null for a type redo does not know (wal.md §5.2: a hard error, never
// skipped). FULL_PAGE_IMAGE and BTREE_SPLIT are whole-page records and are
// handled by the visitor itself.
using Applier = Status (*)(std::span<std::byte, kPageSize>, const DecodedRecord&);
Applier ApplierFor(RecordType type) noexcept {
    switch (type) {
        case RecordType::kPageInit: return ApplyPageInit;
        case RecordType::kHeapInsert:
        case RecordType::kHeapOverwrite: return ApplyHeapWrite;
        case RecordType::kBtreeInsert: return ApplyBtreeInsert;
        case RecordType::kHeapDeleteMark: return ApplyDeleteMark;
        case RecordType::kHeapDeleteUnmark: return ApplyDeleteUnmark;
        case RecordType::kSlotRetire: return ApplySlotRetire;
        case RecordType::kSlotFree: return ApplySlotFree;
        case RecordType::kUndoWrite: return ApplyUndoWrite;
        case RecordType::kVarHeapAppend: return ApplyVarHeapAppend;
        case RecordType::kVarHeapRelease: return ApplyVarHeapRelease;
        case RecordType::kVarHeapRefill:
        case RecordType::kVarHeapReplace: return ApplyVarHeapRefill;
        case RecordType::kIndexInsert: return ApplyIndexInsert;
        case RecordType::kAnchorUpdate: return ApplyAnchorUpdate;
        case RecordType::kAnchorSlotRemove: return ApplyAnchorSlotRemove;
        default: return nullptr;
    }
}

// **R5's second check and Q3 (a)** (WAL-AE-001 proof §4), on the two pages
// the gates admitted, before either is laid: `undo` (null when not admitted)
// is an undo page, `data` (null likewise) a heap data page or a B+ tree leaf
// whose tuple at the slot carries the undo part's Keystone id and `trx_id`.
// **`undo_ptr` is never compared**: a `DELETE` rewrites it unlogged.
Status CheckUpdateRowPages(const UpdateRowPair& pair, const std::byte* undo,
                           const std::byte* data) {
    if (undo != nullptr && storage::RawPageType(std::span<const std::byte, kPageSize>(
                               undo, kPageSize)) != static_cast<std::uint8_t>(PageType::kUndo)) {
        return Status::Corruption("UPDATE_ROW names undo page " +
                                  std::to_string(pair.undo.header.page_id) +
                                  ", which is not an undo page");
    }
    if (data == nullptr) return Status::OK();
    const std::span<const std::byte, kPageSize> d(data, kPageSize);
    const std::uint8_t type = storage::RawPageType(d);
    if (type != static_cast<std::uint8_t>(PageType::kHeapData) &&
        type != static_cast<std::uint8_t>(PageType::kBtreeLeaf)) {
        return Status::Corruption("UPDATE_ROW names data page " +
                                  std::to_string(pair.row.header.page_id) + " of page type " +
                                  std::to_string(type) + ", neither a heap data page nor a leaf");
    }
    const std::uint16_t slot = pair.slot;
    // `PageView` takes a mutable span; nothing below writes through it.
    heap::PageView view(std::span<std::byte, kPageSize>(const_cast<std::byte*>(data), kPageSize));
    auto tuple = view.ReadTuple(slot);
    if (!tuple.ok()) {
        return Status::Corruption("UPDATE_ROW names slot " + std::to_string(slot) +
                                  ", which holds no tuple: " + tuple.status().message());
    }
    auto key = KeystoneIdOfPayload(tuple.value().payload);
    if (!key.ok()) return key.status();
    if (key.value() != pair.tuple_key || tuple.value().trx_id != pair.prior_trx_id) {
        return Status::Corruption(
            "UPDATE_ROW names slot " + std::to_string(slot) + " holding key " +
            std::to_string(key.value()) + " written by " + std::to_string(tuple.value().trx_id) +
            ", expected key " + std::to_string(pair.tuple_key) + " written by " +
            std::to_string(pair.prior_trx_id));
    }
    // The one refusal `OverwriteTuple` can still give once the slot is live:
    // a tuple longer than the slot's reservation. Asked here so it refuses
    // before the undo page is laid, not after.
    auto capacity = view.SlotCapacity(slot);
    if (!capacity.ok() || capacity.value() < pair.tuple_len) {
        return Status::Corruption("UPDATE_ROW names slot " + std::to_string(slot) +
                                  ", whose reservation does not hold a tuple of " +
                                  std::to_string(pair.tuple_len) + " bytes");
    }
    return Status::OK();
}

// The four `ASSERT_*` kinds that change the page they name. A pending
// record names an entry it does not touch, and a drop names a root.
bool WritesAssertionPage(RecordType type) noexcept {
    return IsAssertionRecord(type) && type != RecordType::kAssertPending &&
           type != RecordType::kAssertDrop;
}

auto CopyImage(std::span<const std::byte> image) {
    return [image](std::span<std::byte, kPageSize> page) {
        std::memcpy(page.data(), image.data(), kPageSize);
        return Status::OK();
    };
}

}  // namespace

Status ApplyAssertionPage(std::span<std::byte, kPageSize> page, const DecodedRecord& record) {
    using storage::cabin::BoundCabinEntry;
    using storage::cabin::kEntryBytes;
    auto opened = storage::cabin::BoundCabinPage::Open(page);
    if (!opened.ok()) return opened.status().WithContext("assert replay: opening the entry page");
    storage::cabin::BoundCabinPage& view = opened.value();

    switch (record.type()) {
        case RecordType::kAssertReserve:
        case RecordType::kAssertBuild: {
            auto decoded = DecodeAssertEntry(record.payload);
            if (!decoded.ok()) return decoded.status();
            const DecodedAssertEntry& d = decoded.value();
            if (d.fields.entry_len != kEntryBytes) {
                return Status::Corruption("assert replay: entry is " +
                                          std::to_string(d.fields.entry_len) +
                                          " bytes, the format is " + std::to_string(kEntryBytes));
            }
            const BoundCabinEntry entry = storage::cabin::DecodeEntry(
                std::span<const std::byte, kEntryBytes>(d.entry.data(), kEntryBytes));
            const std::uint16_t count = view.entry_count();
            if (d.fields.index > count) {
                return Status::Corruption("assert replay: entry index " +
                                          std::to_string(d.fields.index) +
                                          " is past the append point " + std::to_string(count));
            }
            if (d.fields.index == count) {
                auto at = view.Append(entry);
                return at.status().WithContext("assert replay: appending the entry");
            }
            // Already on the page: a fold that restores the directory over a
            // page flushed after the write. The bytes are the same bytes.
            return view.Write(d.fields.index, entry)
                .WithContext("assert replay: rewriting the entry");
        }
        case RecordType::kAssertCommit: {
            auto decoded = DecodeAssertCommit(record.payload);
            if (!decoded.ok()) return decoded.status();
            for (std::uint16_t i = 0; i < decoded.value().fields.count; ++i) {
                if (Status s = view.ClearReserved(decoded.value().index_at(i)); !s.ok()) {
                    return s.WithContext("assert replay: clearing the reserved flag");
                }
            }
            return Status::OK();
        }
        case RecordType::kAssertRollback: {
            auto decoded = DecodeAssertRollback(record.payload);
            if (!decoded.ok()) return decoded.status();
            return view.MarkOrphaned(decoded.value().fields.index)
                .WithContext("assert replay: marking the entry orphaned");
        }
        default:
            return Status::InvalidArgument(std::string("assert replay: ") +
                                           RecordTypeName(record.type()) +
                                           " changes no assertion page");
    }
}

StatusOr<UpdateRowPair> SplitUpdateRow(const DecodedRecord& record, std::vector<std::byte>& undo_buf,
                                       std::vector<std::byte>& row_buf, bool rebuilt) {
    const auto refuse = [&record](const Status& s) {
        return Status::Corruption(std::string("UPDATE_ROW at lsn ") +
                                  std::to_string(record.header.lsn) + ": " + s.message());
    };
    if (record.type() != RecordType::kUpdateRow) {
        return refuse(Status::Corruption(std::string("record is ") +
                                         RecordTypeName(record.type())));
    }
    auto decoded = DecodeUpdateRow(record.payload, rebuilt);
    if (!decoded.ok()) return refuse(decoded.status());
    const UpdateRowFields& f = decoded.value().fields;
    if (f.undo_type != static_cast<std::uint8_t>(txn::UndoRecordType::kOverwrite)) {
        return refuse(Status::Corruption("undo type " + std::to_string(f.undo_type) +
                                         " is not an overwrite's"));
    }
    if (record.header.txn_id == kNoTxnId) {
        return refuse(Status::Corruption("names no transaction"));
    }
    if (record.header.page_id == kInvalidPageId || f.undo_page_id == record.header.page_id) {
        return refuse(Status::Corruption("undo page " + std::to_string(f.undo_page_id) +
                                         " beside data page " +
                                         std::to_string(record.header.page_id)));
    }

    // The undo record, as `UndoLog::Append` built it: the tail's target is
    // the envelope's page and slot, the links ride as UNDO_WRITE's fields.
    txn::UndoRecordFields undo{};
    undo.prior_trx_id = f.prior_trx_id;
    undo.prior_undo_ptr = f.prior_undo_ptr;
    undo.target_page_id = record.header.page_id;
    undo.target_slot = f.slot;
    undo.type = f.undo_type;
    undo.flags = f.undo_flags;
    undo.reserved = f.undo_reserved;
    undo.txn_prev_undo_ptr = f.txn_prev_undo_ptr;
    undo.tuple_key = f.tuple_key;
    if (Status s = txn::CheckUndoWriteAt(f.undo_offset, undo, decoded.value().before); !s.ok()) {
        return refuse(s);
    }
    std::vector<std::byte> tail(txn::UndoRecordTailSize(decoded.value().before.size()));
    if (Status s = txn::EncodeUndoRecordTail(tail, undo, decoded.value().before); !s.ok()) {
        return refuse(s);
    }
    undo_buf.resize(kUndoWriteFixedSize + tail.size());
    const UndoWritePayload undo_fields{f.prior_trx_id, f.prior_undo_ptr, f.undo_offset,
                                       static_cast<std::uint16_t>(tail.size())};
    if (auto n = EncodeUndoWrite(undo_buf, undo_fields, tail); !n.ok()) return refuse(n.status());

    row_buf.resize(kHeapWriteFixedSize + decoded.value().tuple.size());
    const HeapWritePayload row_fields{record.header.txn_id,
                                      txn::EncodeUndoPtr(f.undo_page_id, f.undo_offset), f.slot,
                                      f.tuple_len};
    if (auto n = EncodeHeapWrite(row_buf, row_fields, decoded.value().tuple); !n.ok()) {
        return refuse(n.status());
    }

    UpdateRowPair pair;
    pair.undo = record;
    pair.undo.header.type = static_cast<std::uint8_t>(RecordType::kUndoWrite);
    pair.undo.header.page_id = f.undo_page_id;
    pair.undo.payload = undo_buf;
    pair.row = record;
    pair.row.header.type = static_cast<std::uint8_t>(RecordType::kHeapOverwrite);
    pair.row.payload = row_buf;
    pair.slot = f.slot;
    pair.tuple_len = f.tuple_len;
    pair.tuple_key = f.tuple_key;
    pair.prior_trx_id = f.prior_trx_id;
    return pair;
}

// One page's share of one record: the load (or the creation a
// whole-page record may make), the poison and `page_lsn` gates, `apply`,
// and the stamp. **No record is skipped before the load**: every record
// read here is at or above its page's entry in `analysis.dirty_pages`
// (redo.hpp, "What the caller owes"), so `page_lsn` is the one gate. A
// record names one page in its envelope, except BTREE_SPLIT, whose
// payload names every page it writes and which runs this once per page
// (BD-R12).
Status RedoPass::ApplyPage(const DecodedRecord& record, PageId page_id, bool is_image,
                           FunctionRef<Status(std::span<std::byte, kPageSize>)> apply) {
    // A page the log names may not exist in the store at all - the
    // crash can have lost the allocation that created it. PAGE_INIT and
    // an image both describe a whole page, so either can create one;
    // anything else needs the page to be there already.
    // Dynamic extent while the branches below decide *which* page this
    // is, narrowed to the fixed extent once past them. A
    // `span<byte, kPageSize>` cannot be declared here and assigned
    // there: a fixed-extent span has no default constructor.
    std::span<std::byte> page_bytes;
    // The pin outlives the branch that took it. A `PageRef` local
    // declared inside one of the `CreateAt` arms below would unpin at
    // that arm's closing brace, leaving `page_bytes` pointing into a
    // frame nothing holds (page.md §3's pin model).
    storage::PageRef created_ref;
    bool healing = false;  // this record is laid over a torn page
    // **A whole-page record heals a tear** (page.md §10): an image, and a
    // PAGE_INIT (DB), which formats a zeroed page as its creation did.
    // A page created and never copied owes no image (the store's
    // `Frame::owes_image`), and its PAGE_INIT is in this replay range:
    // the last anchor's publish either wrote and synced it or left it,
    // and it leaves a created frame only once a whole-page record's
    // stamp cleared its creation mark (`DevicePageStore::Frame::
    // never_landed`, WAL-AF-002-S2) with recLSN at or above the run's
    // begin record - so that record, at or above the recLSN, is at or
    // above the redo start. The PAGE_INIT and every record after it
    // rebuild it. **Every
    // PAGE_INIT applier is a whole-page format** - `FormatPage` zeroes the
    // page, and the heap, var-heap and Bound Cabin formats go through it -
    // so a PAGE_INIT laid over a torn page yields what replaying it over
    // an untorn one does, a re-format in place (the undo recycle)
    // included.
    const bool heals = is_image || record.type() == RecordType::kPageInit;
    auto got = store_.Get(page_id);
    if (got.ok()) {
        page_bytes = got.value().bytes();
    } else if (got.status().code() == StatusCode::kCorruption) {
        // Checksum failure. Held, not failed: a whole-page record later
        // in the stream is exactly what heals this (page.md §10). The id
        // is allocated and its bytes are not zeros, which `CreateAt`
        // refuses as in use; `CreateOverTorn` takes it.
        if (!heals) {
            poisoned_.insert(page_id);
            return Status::OK();
        }
        auto created = store_.CreateOverTorn(page_id);
        if (!created.ok()) {
            return created.status();
        }
        created_ref = std::move(created.value());
        page_bytes = created_ref.bytes();
        healing = true;
    } else if (record.type() == RecordType::kPageInit || is_image) {
        auto created = store_.CreateAt(page_id);
        if (!created.ok()) {
            return created.status();
        }
        created_ref = std::move(created.value());
        page_bytes = created_ref.bytes();
        ++stats_.pages_created;
    } else {
        // Named, because "page id not found" alone says nothing about
        // which record described a page nobody has. Every logged
        // creation's first record is a PAGE_INIT or a page image (BF-S1's
        // Census A, CREATE TABLE's three pages included), so this is
        // reached by a page whose bit a reclaim cleared while the log
        // still named it - which BF-R4's gate exists to rule out - or by
        // damage.
        return got.status().WithContext(
            std::string("redo: ") + RecordTypeName(record.type()) + " at lsn " +
            std::to_string(record.header.lsn) + " names page " + std::to_string(page_id) +
            ", which the store does not hold and no PAGE_INIT or full page image in the "
            "replay range creates");
    }

    // Every path that reaches here assigned a whole page.
    const std::span<std::byte, kPageSize> page(page_bytes.data(), kPageSize);

    // A page still poisoned is one no image has healed yet; its
    // ordinary records cannot be applied to bytes nobody trusts.
    if (poisoned_.count(page_id) != 0 && !heals) {
        return Status::OK();
    }

    // No stream-stamp check: there is one log for the instance, and no
    // branch reads the page's old stream stamp (BP-H5, `page_header.hpp`).
    //
    // RV5, the whole of idempotence. An image is gated too: a page
    // already at or past this LSN does not need its image restored.
    if (storage::GetPageLsn(page) >= record.header.lsn) {
        ++stats_.skipped_by_lsn;
        return Status::OK();
    }

    if (Status applied = apply(page); !applied.ok()) {
        return applied.WithContext("redo of " + std::string(RecordTypeName(record.type())) +
                                   " at lsn " + std::to_string(record.header.lsn) +
                                   " on page " + std::to_string(page_id));
    }
    if (is_image) ++stats_.page_images;
    if (heals) {
        // Counted by what this record did - it was laid over a page that
        // failed its checksum - and not by whether an earlier record had
        // met the tear first (the audit's G33): a torn page whose first
        // record in range is its image is healed all the same, and used
        // to count as nothing. One heal either way: a poisoned page is
        // never created, so its whole-page record arrives through the
        // same arm.
        poisoned_.erase(page_id);
        if (healing) {
            ++stats_.pages_healed;
        }
    }

    // The page_lsn is what makes the next pass skip this record, and it
    // must follow the mutation: a stamp written first would mark the
    // page done for a change that then failed.
    storage::SetPageLsn(page, record.header.lsn);
    ++stats_.applied;
    return Status::OK();
}

// **An UPDATE_ROW** (WAL-AE-001, proof §4): split into the UNDO_WRITE
// and HEAP_OVERWRITE it stands for (R5's payload checks), then a
// pre-pass reads each page through `apply_page`'s own gates without
// laying it - a page torn, poisoned or at or past the record is not
// admitted and not read - and checks the admitted ones (R5's page check,
// Q3 (a)). Only then is each part laid through `apply_page`, the undo
// page first, so a refusal changes neither page. The pre-pass's pins
// are held across both parts.
StatusOr<const std::byte*> RedoPass::Admit(PageId page_id, Lsn lsn, storage::PageRef& ref) {
    auto got = store_.Get(page_id);
    if (!got.ok()) {
        // A torn page is poisoned by `apply_page` and its part skipped;
        // any other failure is the refusal `apply_page` would give, given
        // here before the other page is laid.
        if (got.status().code() == StatusCode::kCorruption) return nullptr;
        return got.status().WithContext("redo: UPDATE_ROW at lsn " + std::to_string(lsn) +
                                        " names page " + std::to_string(page_id));
    }
    ref = std::move(got.value());
    const std::span<std::byte, kPageSize> page(ref.bytes().data(), kPageSize);
    if (poisoned_.count(page_id) != 0 || storage::GetPageLsn(page) >= lsn) return nullptr;
    return page.data();
}

Status RedoPass::RedoUpdateRow(const DecodedRecord& record, bool rebuilt) {
    auto pair = SplitUpdateRow(record, update_undo_payload_, update_row_payload_, rebuilt);
    if (!pair.ok()) return pair.status();
    const UpdateRowPair& p = pair.value();
    storage::PageRef undo_ref;
    storage::PageRef data_ref;
    auto undo = Admit(p.undo.header.page_id, record.header.lsn, undo_ref);
    if (!undo.ok()) return undo.status();
    auto data = Admit(p.row.header.page_id, record.header.lsn, data_ref);
    if (!data.ok()) return data.status();
    if (Status s = CheckUpdateRowPages(p, undo.value(), data.value()); !s.ok()) {
        return s.WithContext("redo: UPDATE_ROW at lsn " + std::to_string(record.header.lsn));
    }
    if (Status s = ApplyPage(p.undo, p.undo.header.page_id, /*is_image=*/false,
                              [&](std::span<std::byte, kPageSize> page) {
                                  return ApplyUndoWrite(page, p.undo);
                              });
        !s.ok()) {
        return s;
    }
    return ApplyPage(p.row, p.row.header.page_id, /*is_image=*/false,
                      [&](std::span<std::byte, kPageSize> page) {
                          return ApplyHeapWrite(page, p.row);
                      });
}

Status RedoPass::Visit(const DecodedRecord& record) {
    ++stats_.records;
    // Analysis refuses a retired kind first; redo refuses it too, so no
    // caller that runs redo alone replays one (BP-R4).
    if (IsRetiredRecordType(record.type())) {
        return RetiredRecordRefusal("redo", record.type(), record.header.lsn);
    }

    if (TouchesNoPage(record.type())) {
        ++stats_.no_page;
        return Status::OK();
    }
    if (IsAssertionRecord(record.type())) {
        // Not a mount's redo: `ASSERT_*` records are folded by assertion
        // recovery (`exec/assertion_recover.hpp`, RC07).
        if (!assertion_pages_ || !WritesAssertionPage(record.type())) return Status::OK();
        return ApplyPage(record, record.header.page_id, /*is_image=*/false,
                         [&](std::span<std::byte, kPageSize> page) {
                             return ApplyAssertionPage(page, record);
                         });
    }
    if (record.header.page_id == kInvalidPageId) {
        ++stats_.no_page;
        return Status::OK();
    }

    const PageId page_id = record.header.page_id;
    if (record.type() == RecordType::kFullPageImage) {
        auto image = DecodeFullPageImage(record.payload);
        if (!image.ok()) {
            return image.status();
        }
        return ApplyPage(record, page_id, /*is_image=*/true, CopyImage(image.value()));
    }
    if (record.type() == RecordType::kPackedPageImage) {
        // Unpacked whole, into a buffer of this frame, before the page
        // is touched: a refusal leaves the page as it was (DH-R2), and
        // what is laid is an image like any other, a tear's heal
        // included.
        std::array<std::byte, kPageSize> unpacked;
        if (Status s = DecodePackedPageImage(record.payload, unpacked); !s.ok()) {
            return s.WithContext("redo: page " + std::to_string(page_id) + " at lsn " +
                                 std::to_string(record.header.lsn));
        }
        return ApplyPage(record, page_id, /*is_image=*/true, CopyImage(unpacked));
    }
    if (IsPageListRecord(record.type())) {
        // Whole or not at all is the record's CRC's to give (a torn
        // record ends the log before it); here each page it names is
        // applied through its own gates, as if it were an image of its
        // own. A packed split's pages are all unpacked, into buffers of
        // their own, before the first is laid (FY-R2): a refusal changes
        // no page.
        std::vector<std::byte> unpacked;
        auto images = DecodeSplitPages(record.type(), record.payload, unpacked);
        if (!images.ok()) {
            return images.status();
        }
        for (const BtreeSplitImage& image : images.value()) {
            if (Status s = ApplyPage(record, image.page_id, /*is_image=*/true,
                                      CopyImage(image.image));
                !s.ok()) {
                return s;
            }
        }
        return Status::OK();
    }
    // **A packed row record is read as its row kind** (GA-R6): its
    // payload is rebuilt whole, into a buffer of this pass, before the
    // page is touched, so a record that is not one encoding of one
    // payload ends recovery by name and changes no page (GA-R5), and the
    // row kind's applier is the one that runs, on the payload it would
    // have been handed verbatim (GA-R3).
    auto row = AsRowRecord(record, row_payload_);
    if (!row.ok()) {
        return row.status().WithContext("redo: " +
                                        std::string(RecordTypeName(record.type())) +
                                        " at lsn " + std::to_string(record.header.lsn) +
                                        " on page " + std::to_string(page_id));
    }
    if (row.value().type() == RecordType::kUpdateRow) {
        return RedoUpdateRow(row.value(), record.type() != RecordType::kUpdateRow);
    }
    const Applier applier = ApplierFor(row.value().type());
    if (applier == nullptr) {
        // wal.md §5.2: an unknown type during replay is a hard error,
        // never skipped. ALLOC/FREE land here too - both are reserved and
        // emitted by nothing, a page being freed without a record (BF-R4)
        // - so one in a stream means the stream was written by something
        // this build does not know.
        return Status::Corruption("redo: no applier for record type " +
                                  std::string(RecordTypeName(record.type())) + " at lsn " +
                                  std::to_string(record.header.lsn));
    }
    return ApplyPage(record, page_id, /*is_image=*/false,
                      [&](std::span<std::byte, kPageSize> page) {
                          return applier(page, row.value());
                      });
}

StatusOr<RedoStats> Redo(LogDevice& device, std::uint32_t core_id, storage::PageStore& store,
                         const AnalysisResult& analysis) {
    RedoPass pass(store, /*assertion_pages=*/false);

    // **Nothing at or past the scan's end is redo's**: with no page dirtied in
    // the window, analysis puts the redo start at the end it reached, and a
    // log whose last segment is sealed ends at that segment's boundary - the
    // first LSN of a segment that does not exist, which a scan refuses. A
    // backup whose window wrote no page ends so (BR), and so does a crash
    // between a roll's seal and the next segment's creation.
    if (analysis.redo_start_lsn >= analysis.end_lsn) return pass.stats();
    auto scan = ScanLog(device, core_id, analysis.redo_start_lsn,
                        [&pass](const DecodedRecord& record) { return pass.Visit(record); });
    if (!scan.ok()) {
        return scan.status();
    }

    if (Status s = pass.CheckHealed(); !s.ok()) return s;
    return pass.stats();
}

Status RedoPass::CheckHealed() const {
    if (!poisoned_.empty()) {
        return Status::Corruption(
            "redo: page " + std::to_string(*poisoned_.begin()) +
            " failed its checksum and no full page image restored it; the log cannot heal this "
            "page (docs/spec/page.md §10)");
    }
    return Status::OK();
}

}  // namespace kds::wal
