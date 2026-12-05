#include "kds/storage/heap/heap_page.hpp"

#include <cstring>
#include <string>

#include "kds/storage/keystone.hpp"

// rules.md #2: all access to on-disk page bytes goes through field-wise
// memcpy helpers; reinterpret_cast of struct types onto page buffers is
// forbidden. Every read/write below copies one field at a time through an
// explicit byte offset into page_, never the mirror structs directly.

namespace kds::heap {

HeapPageHeaderFields PageView::ReadHeader() const {
    HeapPageHeaderFields h{};
    const std::byte* base = page_.data() + kHeapHeaderOffset;
    std::memcpy(&h.flags, base + kHeaderFlagsOffset, sizeof(h.flags));
    std::memcpy(&h.nr_slots, base + kHeaderNrSlotsOffset, sizeof(h.nr_slots));
    std::memcpy(&h.lower, base + kHeaderLowerOffset, sizeof(h.lower));
    std::memcpy(&h.upper, base + kHeaderUpperOffset, sizeof(h.upper));
    std::memcpy(&h.min_key, base + kHeaderMinKeyOffset, sizeof(h.min_key));
    return h;
}

void PageView::WriteHeader(const HeapPageHeaderFields& h) {
    std::byte* base = page_.data() + kHeapHeaderOffset;
    std::memcpy(base + kHeaderFlagsOffset, &h.flags, sizeof(h.flags));
    std::memcpy(base + kHeaderNrSlotsOffset, &h.nr_slots, sizeof(h.nr_slots));
    std::memcpy(base + kHeaderLowerOffset, &h.lower, sizeof(h.lower));
    std::memcpy(base + kHeaderUpperOffset, &h.upper, sizeof(h.upper));
    std::memcpy(base + kHeaderMinKeyOffset, &h.min_key, sizeof(h.min_key));
}

void PageView::WriteSlot(std::uint16_t idx, const HeapSlotFields& s) {
    std::byte* p = page_.data() + SlotOffset(idx);
    std::memcpy(p + kSlotOffsetOffset, &s.offset, sizeof(s.offset));
    std::memcpy(p + kSlotLengthOffset, &s.length, sizeof(s.length));
    std::memcpy(p + kSlotFlagsOffset, &s.flags, sizeof(s.flags));
}

StatusOr<PageView> PageView::CreateEmpty(std::span<std::byte, kPageSize> page,
                                          std::uint64_t min_key, std::uint64_t owner_oid) {
    return CreateEmptyAs(page, min_key, PageType::kHeap, owner_oid);
}

StatusOr<PageView> PageView::CreateEmptyAs(std::span<std::byte, kPageSize> page,
                                            std::uint64_t min_key, PageType type,
                                            std::uint64_t owner_oid) {
    if (type != PageType::kHeap && type != PageType::kBtreeLeaf && type != PageType::kHeapData) {
        return Status::InvalidArgument(
            "only kHeap, kBtreeLeaf and kHeapData pages carry a heap page body");
    }
    // The one Keystone constant the page layer reads (BK-R2): a min_key is an
    // id, and an id's ceiling is spelt in keystone.hpp alone.
    if (min_key > kMaxKeystoneId) {
        return Status::InvalidArgument("min_key " + std::to_string(min_key) +
                                       " exceeds the Keystone id space (max " +
                                       std::to_string(kMaxKeystoneId) + ")");
    }

    // Zeroes the page and writes the common header (the requested page
    // type, page_lsn 0, checksum 0 - the checksum is stamped at flush
    // time, page.md section 8). Everything this file writes lives above it.
    storage::FormatPage(page, type, /*flags=*/0, owner_oid);

    PageView view(page);

    HeapPageHeaderFields h{};
    h.flags = kHeaderFlagInitialized;
    h.nr_slots = 0;
    h.lower = static_cast<std::uint16_t>(kHeapHeaderOffset + kHeaderSize);
    // Stops short of kPageSize by sizeof(PageId): that tail is permanently
    // reserved for the next_page_id link, never counted as free space.
    h.upper = static_cast<std::uint16_t>(kNextPageIdOffset);
    h.min_key = min_key;
    view.WriteHeader(h);

    // kInvalidPageId, not 0, marks "no next page": 0xFFFFFFFF is the
    // engine-wide invalid page id (common.hpp), and 0 is a real page - the
    // superblock.
    view.set_next_page_id(kInvalidPageId);

    return view;
}

std::uint64_t PageView::min_key() const { return ReadHeader().min_key; }

std::uint16_t PageView::slot_count() const { return ReadHeader().nr_slots; }

std::uint16_t PageView::lower() const { return ReadHeader().lower; }

std::uint16_t PageView::upper() const { return ReadHeader().upper; }

std::uint16_t PageView::free_space() const {
    HeapPageHeaderFields h = ReadHeader();
    return h.upper > h.lower ? static_cast<std::uint16_t>(h.upper - h.lower) : 0;
}

PageId PageView::next_page_id() const {
    PageId id;
    std::memcpy(&id, page_.data() + kNextPageIdOffset, sizeof(id));
    return id;
}

void PageView::set_next_page_id(PageId next) {
    std::memcpy(page_.data() + kNextPageIdOffset, &next, sizeof(next));
}

bool PageView::grown_over() const { return (ReadHeader().flags & kHeaderFlagGrownOver) != 0; }

void PageView::MarkGrownOver() {
    HeapPageHeaderFields h = ReadHeader();
    h.flags = static_cast<std::uint16_t>(h.flags | kHeaderFlagGrownOver);
    WriteHeader(h);
}

bool PageView::removed() const { return (ReadHeader().flags & kHeaderFlagRemoved) != 0; }

void PageView::MarkRemoved() {
    HeapPageHeaderFields h = ReadHeader();
    h.flags = static_cast<std::uint16_t>(h.flags | kHeaderFlagRemoved);
    WriteHeader(h);
}

StatusOr<std::uint16_t> PageView::InsertTuple(std::span<const std::byte> payload,
                                               std::uint64_t trx_id, std::uint64_t undo_ptr) {
    return InsertTupleAt(slot_count(), payload, trx_id, undo_ptr);
}

StatusOr<std::uint16_t> PageView::InsertTupleAt(std::uint16_t at,
                                                 std::span<const std::byte> payload,
                                                 std::uint64_t trx_id, std::uint64_t undo_ptr) {
    if (payload.size() > kPageSize) {
        return Status::InvalidArgument("payload larger than a page");
    }
    if (trx_id > kMaxTrxId) {
        return Status::InvalidArgument("trx_id exceeds 48 bits");
    }

    auto payload_len = static_cast<std::uint16_t>(payload.size());
    std::size_t needed = kSlotOnDiskSize + kTupleHeaderOnDiskSize + payload_len;

    HeapPageHeaderFields h = ReadHeader();
    if (at > h.nr_slots) {
        return Status::InvalidArgument("insert at slot " + std::to_string(at) +
                                       " on a page holding " + std::to_string(h.nr_slots) +
                                       "; slots are dense");
    }
    // **A heap data page's slots never shift** (DN): a slot is a rowid an
    // index entry names, so a data page only appends.
    if (at < h.nr_slots &&
        storage::RawPageType(page_) == static_cast<std::uint8_t>(PageType::kHeapData)) {
        return Status::InvalidArgument("a heap data page only appends a slot; slot " +
                                       std::to_string(at) + " is a rowid already");
    }
    std::size_t avail = h.upper > h.lower ? (h.upper - h.lower) : 0;
    if (avail < needed) {
        return Status::OutOfSpace("heap page has no room for this tuple");
    }

    auto new_upper = static_cast<std::uint16_t>(h.upper - (kTupleHeaderOnDiskSize + payload_len));
    const std::uint16_t new_slot_idx = at;
    // The directory entries at and after `at` move up one; no tuple byte
    // moves (BD-R2). At `nr_slots` this moves nothing - the append.
    std::memmove(page_.data() + SlotOffset(static_cast<std::uint16_t>(at + 1)),
                 page_.data() + SlotOffset(at),
                 static_cast<std::size_t>(h.nr_slots - at) * kSlotOnDiskSize);

    WriteNewTuple(new_upper, payload, trx_id, undo_ptr);

    HeapSlotFields slot{};
    slot.offset = new_upper;
    slot.length = static_cast<std::uint16_t>(kTupleHeaderOnDiskSize + payload_len);
    slot.flags = 0;
    WriteSlot(new_slot_idx, slot);

    h.nr_slots = static_cast<std::uint16_t>(h.nr_slots + 1);
    h.lower = static_cast<std::uint16_t>(h.lower + kSlotOnDiskSize);
    h.upper = new_upper;
    WriteHeader(h);

    return new_slot_idx;
}

Status PageView::UnInsertTuple(std::uint16_t slot_idx) {
    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::InvalidArgument("UnInsertTuple: slot " + std::to_string(slot_idx) +
                                       " is past the page's last");
    }
    const HeapSlotFields slot = ReadSlot(slot_idx);
    // InsertTupleAt's arithmetic in reverse: its tuple is the lowest on the
    // page, at `upper`, and nothing dead or retired sits there.
    if (slot.offset != h.upper || slot.flags != 0 || slot.length == 0) {
        return Status::InvalidArgument("UnInsertTuple: slot " + std::to_string(slot_idx) +
                                       " is not a tuple InsertTupleAt just placed");
    }
    // On a heap data page only the last slot, which shifts no rowid (DN).
    if (slot_idx + 1 != h.nr_slots &&
        storage::RawPageType(page_) == static_cast<std::uint8_t>(PageType::kHeapData)) {
        return Status::InvalidArgument("UnInsertTuple: slot " + std::to_string(slot_idx) +
                                       " is not a heap data page's last");
    }
    // The entries after it move back down - the shift InsertTupleAt made.
    std::memmove(page_.data() + SlotOffset(slot_idx),
                 page_.data() + SlotOffset(static_cast<std::uint16_t>(slot_idx + 1)),
                 static_cast<std::size_t>(h.nr_slots - slot_idx - 1) * kSlotOnDiskSize);
    h.nr_slots = static_cast<std::uint16_t>(h.nr_slots - 1);
    h.lower = static_cast<std::uint16_t>(h.lower - kSlotOnDiskSize);
    h.upper = static_cast<std::uint16_t>(h.upper + slot.length);
    WriteHeader(h);
    return Status::OK();
}

StatusOr<PageView::Tuple> PageView::ReadTuple(std::uint16_t slot_idx) const {
    return ReadTupleIn(slot_idx, slot_count());
}

StatusOr<PageView::Tuple> PageView::ReadTupleIn(std::uint16_t slot_idx,
                                                std::uint16_t nr_slots) const {
    Tuple t{};
    switch (TryReadTupleIn(slot_idx, nr_slots, t)) {
        case TupleRead::kRead:
            return t;
        case TupleRead::kOutOfRange:
            return Status::NotFound("slot index out of range");
        case TupleRead::kRetired:
            return Status::NotFound("slot is dead");
        case TupleRead::kLeavesPage: {
            // **The slot must lie inside the page, header and payload both**
            // (BF-R10). A page this store hands out is one the slot
            // directory describes, but a stale location on a reused id can
            // name a page of another class - a var-heap or an index page -
            // whose bytes read as a directory entry pointing anywhere.
            // Corruption, never a read past the frame.
            const HeapSlotFields slot = ReadSlot(slot_idx);
            return Status::Corruption("heap page: slot " + std::to_string(slot_idx) +
                                      " at offset " + std::to_string(slot.offset) + " length " +
                                      std::to_string(slot.length) + " leaves the page");
        }
        case TupleRead::kOverlongPayload:
            break;
    }
    return Status::Corruption("heap page: slot " + std::to_string(slot_idx) +
                              " carries a payload longer than its tuple");
}

StatusOr<std::span<const std::byte>> PageView::PayloadAt(std::uint16_t slot_idx,
                                                          std::uint16_t nr_slots) const {
    Tuple t{};
    if (TryReadTupleIn(slot_idx, nr_slots, t) == TupleRead::kRead) return t.payload;
    return ReadTupleIn(slot_idx, nr_slots).status();  // the refusal's wording
}

StatusOr<std::uint16_t> PageView::SlotCapacity(std::uint16_t slot_idx) const {
    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::NotFound("slot index out of range");
    }

    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagDead) != 0 || slot.length == 0) {
        return Status::NotFound("slot is dead");
    }

    return static_cast<std::uint16_t>(slot.length - kTupleHeaderOnDiskSize);
}

Status PageView::OverwriteTuple(std::uint16_t slot_idx, std::span<const std::byte> payload,
                                std::uint64_t trx_id, std::uint64_t undo_ptr) {
    if (trx_id > kMaxTrxId) {
        return Status::InvalidArgument("trx_id exceeds 48 bits");
    }

    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::NotFound("slot index out of range");
    }

    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagDead) != 0 || slot.length == 0) {
        return Status::NotFound("slot is dead");
    }

    auto payload_len = static_cast<std::uint16_t>(payload.size());
    if (static_cast<std::size_t>(kTupleHeaderOnDiskSize + payload_len) > slot.length) {
        return Status::OutOfSpace("new payload does not fit the slot's existing reservation");
    }

    std::byte* tuple_base = page_.data() + slot.offset;
    std::memcpy(tuple_base + kTupleTrxIdOffset, &trx_id, sizeof(trx_id));
    std::memcpy(tuple_base + kTupleUndoPtrOffset, &undo_ptr, sizeof(undo_ptr));
    std::memcpy(tuple_base + kTupleDataLenOffset, &payload_len, sizeof(payload_len));
    if (payload_len > 0) {
        std::memcpy(tuple_base + kTupleHeaderOnDiskSize, payload.data(), payload_len);
    }

    return Status::OK();
}

Status PageView::DeleteMark(std::uint16_t slot_idx, std::uint64_t trx_id) {
    if (trx_id > kMaxTrxId) {
        return Status::InvalidArgument("trx_id exceeds 48 bits");
    }

    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::NotFound("slot index out of range");
    }

    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagDead) != 0 || slot.length == 0) {
        return Status::NotFound("slot is dead");
    }

    // The deleter goes in the same writer field an insert or overwrite
    // would stamp - that field, plus the mark, is all DELETE is here.
    std::memcpy(page_.data() + slot.offset + kTupleTrxIdOffset, &trx_id, sizeof(trx_id));

    slot.flags |= kSlotFlagDeleted;
    WriteSlot(slot_idx, slot);
    return Status::OK();
}

Status PageView::ClearDeleteMark(std::uint16_t slot_idx, std::uint64_t trx_id,
                                 std::uint64_t undo_ptr) {
    if (trx_id > kMaxTrxId) {
        return Status::InvalidArgument("trx_id exceeds 48 bits");
    }

    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::NotFound("slot index out of range");
    }

    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagDead) != 0 || slot.length == 0) {
        return Status::NotFound("slot is dead");
    }

    // The exact inverse of DeleteMark, plus the header link: rollback
    // restores the writer the tuple carried *before* the deleter stamped
    // it, which is what the aborting transaction's trail entry holds.
    std::memcpy(page_.data() + slot.offset + kTupleTrxIdOffset, &trx_id, sizeof(trx_id));
    std::memcpy(page_.data() + slot.offset + kTupleUndoPtrOffset, &undo_ptr, sizeof(undo_ptr));

    slot.flags &= static_cast<std::uint8_t>(~kSlotFlagDeleted);
    WriteSlot(slot_idx, slot);
    return Status::OK();
}

StatusOr<PageView::SlotInfo> PageView::DebugSlotInfo(std::uint16_t slot_idx) const {
    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::NotFound("slot index out of range");
    }

    HeapSlotFields slot = ReadSlot(slot_idx);
    SlotInfo info{};
    info.offset = slot.offset;
    info.length = slot.length;
    info.flags = slot.flags;
    info.dead = (slot.flags & kSlotFlagDead) != 0 || slot.length == 0;
    return info;
}

Status PageView::RetireSlot(std::uint16_t slot_idx) {
    HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) {
        return Status::NotFound("slot index out of range");
    }

    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagDead) != 0 || slot.length == 0) {
        return Status::NotFound("slot is already dead");
    }

    slot.flags |= kSlotFlagDead;
    slot.length = 0;
    WriteSlot(slot_idx, slot);
    return Status::OK();
}

namespace {

Status RefuseOffDataPage(std::span<const std::byte, kPageSize> page, const char* what) {
    if (storage::RawPageType(page) == static_cast<std::uint8_t>(PageType::kHeapData)) {
        return Status::OK();
    }
    return Status::InvalidArgument(std::string(what) +
                                      " is a heap data page's, and this page is of type " +
                                      std::to_string(storage::RawPageType(page)));
}

}  // namespace

void PageView::WriteNewTuple(std::uint16_t offset, std::span<const std::byte> payload,
                             std::uint64_t trx_id, std::uint64_t undo_ptr) {
    const auto payload_len = static_cast<std::uint16_t>(payload.size());
    std::byte* tuple_base = page_.data() + offset;
    std::memcpy(tuple_base + kTupleTrxIdOffset, &trx_id, sizeof(trx_id));
    std::memcpy(tuple_base + kTupleUndoPtrOffset, &undo_ptr, sizeof(undo_ptr));
    std::memcpy(tuple_base + kTupleDataLenOffset, &payload_len, sizeof(payload_len));
    const std::uint8_t zero = 0;
    std::memcpy(tuple_base + kTupleFlagsOffset, &zero, sizeof(zero));
    std::memcpy(tuple_base + kTupleReservedOffset, &zero, sizeof(zero));
    if (payload_len > 0) {
        std::memcpy(tuple_base + kTupleHeaderOnDiskSize, payload.data(), payload_len);
    }
}

Status PageView::FreeSlot(std::uint16_t slot_idx) {
    if (Status s = RefuseOffDataPage(page_, "a slot release"); !s.ok()) return s;
    const HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) return Status::NotFound("slot index out of range");
    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagFree) != 0) return Status::OK();
    if ((slot.flags & kSlotFlagDead) == 0) {
        return Status::InvalidArgument("slot " + std::to_string(slot_idx) +
                                          " holds a tuple; only a retired slot is freed");
    }
    // The reservation: from this tuple's offset to the nearest tuple above
    // it, or to the tail reservation. A retired slot keeps its offset.
    if (slot.offset < h.upper || slot.offset >= kNextPageIdOffset) {
        return Status::Corruption("retired slot " + std::to_string(slot_idx) +
                                  " carries offset " + std::to_string(slot.offset) +
                                  ", outside the page's tuple area");
    }
    std::size_t end = kNextPageIdOffset;
    for (std::uint16_t i = 0; i < h.nr_slots; ++i) {
        const std::uint16_t other = ReadSlot(i).offset;
        if (other > slot.offset && other < end) end = other;
    }
    if (end - slot.offset < kTupleHeaderOnDiskSize) {
        return Status::Corruption("retired slot " + std::to_string(slot_idx) +
                                  " reserves fewer bytes than a tuple header");
    }
    slot.flags = static_cast<std::uint8_t>(kSlotFlagDead | kSlotFlagFree);
    slot.length = static_cast<std::uint16_t>(end - slot.offset);
    WriteSlot(slot_idx, slot);
    return Status::OK();
}

std::optional<std::uint16_t> PageView::FindFreeSlot(std::size_t payload_size) const {
    const std::uint16_t n = slot_count();
    for (std::uint16_t i = 0; i < n; ++i) {
        const HeapSlotFields s = ReadSlot(i);
        if ((s.flags & kSlotFlagFree) != 0 &&
            static_cast<std::size_t>(s.length) >= kTupleHeaderOnDiskSize + payload_size) {
            return i;
        }
    }
    return std::nullopt;
}

Status PageView::ReuseSlot(std::uint16_t slot_idx, std::span<const std::byte> payload,
                           std::uint64_t trx_id, std::uint64_t undo_ptr) {
    if (Status s = RefuseOffDataPage(page_, "a slot reuse"); !s.ok()) return s;
    if (trx_id > kMaxTrxId) return Status::InvalidArgument("trx_id exceeds 48 bits");
    const HeapPageHeaderFields h = ReadHeader();
    if (slot_idx >= h.nr_slots) return Status::NotFound("slot index out of range");
    HeapSlotFields slot = ReadSlot(slot_idx);
    if ((slot.flags & kSlotFlagFree) == 0) {
        return Status::InvalidArgument("slot " + std::to_string(slot_idx) + " is not free");
    }
    const std::size_t need = kTupleHeaderOnDiskSize + payload.size();
    if (need > slot.length) {
        return Status::OutOfSpace("payload does not fit the free slot's reservation");
    }
    // The reservation `FreeSlot` set, checked as a read checks a slot
    // (BF-R10): one that leaves the tuple area is damage.
    if (slot.offset < h.upper ||
        static_cast<std::size_t>(slot.offset) + slot.length > kNextPageIdOffset) {
        return Status::Corruption("free slot " + std::to_string(slot_idx) +
                                  " reserves bytes outside the page's tuple area");
    }
    WriteNewTuple(slot.offset, payload, trx_id, undo_ptr);
    slot.flags = 0;
    slot.length = static_cast<std::uint16_t>(need);
    WriteSlot(slot_idx, slot);
    return Status::OK();
}

Status PageView::RedoWriteTuple(std::uint16_t slot_idx, std::span<const std::byte> payload,
                                std::uint64_t trx_id, std::uint64_t undo_ptr) {
    if (payload.size() > kPageSize) {
        return Status::InvalidArgument("payload larger than a page");
    }
    if (trx_id > kMaxTrxId) {
        return Status::InvalidArgument("trx_id exceeds 48 bits");
    }

    HeapPageHeaderFields h = ReadHeader();

    if (slot_idx > h.nr_slots) {
        // Slots are dense and allocated in order, so no writer produced
        // this. Replaying it would leave the skipped slots as garbage the
        // directory claims exist.
        return Status::Corruption("redo names slot " + std::to_string(slot_idx) +
                                  " on a page holding " + std::to_string(h.nr_slots) +
                                  "; heap slots are dense, so this record is not this page's");
    }

    // Re-application: the slot already exists, so write the same bytes into
    // the same place. Idempotent by construction - no header field moves.
    if (slot_idx < h.nr_slots) {
        HeapSlotFields existing = ReadSlot(slot_idx);
        if ((existing.flags & kSlotFlagFree) != 0 &&
            storage::RawPageType(page_) == static_cast<std::uint8_t>(PageType::kHeapData)) {
            return ReuseSlot(slot_idx, payload, trx_id, undo_ptr);
        }
        if ((existing.flags & kSlotFlagDead) != 0 || existing.length == 0) {
            return Status::Corruption("redo names retired slot " + std::to_string(slot_idx) +
                                      "; retirement follows its insert in LSN order");
        }
        return OverwriteTuple(slot_idx, payload, trx_id, undo_ptr);
    }

    // Append: slot_idx == nr_slots, checked above, so InsertTupleAt moves no
    // directory entry and takes slot_idx - one writer of the tuple layout,
    // live and replayed.
    auto placed = InsertTupleAt(slot_idx, payload, trx_id, undo_ptr);
    return placed.ok() ? Status::OK() : placed.status();
}

}  // namespace kds::heap
