#include "kds/exec/wal_row_log.hpp"

#include <array>

#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/log_page_image.hpp"
#include "kds/wal/log_page_init.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

namespace kds::exec {

Status LogSpills(wal::WalManager* wal, storage::PageStore& store,
                 const std::vector<AppendedSpill>& spills, std::uint64_t env_txn,
                 std::uint64_t owner_oid) {
    for (const AppendedSpill& spill : spills) {
        if (Status s = LogSpill(wal, store, spill, env_txn, owner_oid); !s.ok()) return s;
    }
    return Status::OK();
}

Status LogSpill(wal::WalManager* wal, storage::PageStore& store, const AppendedSpill& spill,
                std::uint64_t env_txn, std::uint64_t owner_oid) {
    if (wal == nullptr) return Status::OK();
    // ---- The page the append created ---------------------------------
    //
    // `varheap::ChainAppend` grows a chain through the store's plain
    // allocation path, and a VARHEAP_APPEND does not say its page is new -
    // so without this record redo meets an append naming a page nothing
    // creates, and refuses the mount. `wal::ApplyPageInit` already formats
    // a kVarHeap page, so this is the record nobody wrote rather than an
    // applier nobody built.
    //
    // Stamped whole after the append below, as `LogChainInsert` stamps its
    // growth (WAL-AF-002-S2): the value is already in the page, which a
    // spill without a transaction does not hold here, so a `page_lsn` set
    // now could land the value under the creation's LSN, ahead of its record.
    wal::Lsn created_at = wal::kNoLsn;
    if (spill.created_page_id != kInvalidPageId) {
        auto init = wal::LogPageInit(wal, env_txn, spill.created_page_id, PageType::kVarHeap,
                                     /*min_key=*/0, owner_oid);
        if (!init.ok()) return init.status();
        created_at = init.value();
    }

    // ---- The link that made it reachable -----------------------------
    //
    // A full page image, because no record type describes a next-page
    // link. Losing it is the quieter half of the same defect: the value
    // page survives redo and no chain walk ever reaches it.
    if (spill.linked_page_id != kInvalidPageId) {
        if (Status s = storage::LogFullPageImage(wal, store, env_txn, spill.linked_page_id);
            !s.ok()) {
            return s;
        }
    }

    // ---- The value itself --------------------------------------------
    std::vector<std::byte> vh(wal::kVarHeapAppendFixedSize + spill.value.size());
    const wal::VarHeapAppendPayload vh_fields{
        spill.ptr.slot, 0, static_cast<std::uint32_t>(spill.value.size())};
    if (auto n = wal::EncodeVarHeapAppend(vh, vh_fields, spill.value); !n.ok()) {
        return n.status();
    }
    // `[quiet-wrong]` A slot filled again under VARHEAP_APPEND would be lost at
    // the next recovery: that record's redo skips a released slot.
    const wal::RecordType kind =
        spill.use == varheap::SlotUse::kReplaced   ? wal::RecordType::kVarHeapReplace
        : spill.use == varheap::SlotUse::kRefilled ? wal::RecordType::kVarHeapRefill
                                                   : wal::RecordType::kVarHeapAppend;
    auto rec = wal->Append(wal::RecordSpec{kind, env_txn, spill.ptr.page_id}, vh);
    if (!rec.ok()) return rec.status();
    if (Status s = store.StampPageLsn(spill.ptr.page_id, rec.value()); !s.ok()) return s;
    if (created_at == wal::kNoLsn) return Status::OK();
    return store.StampWholePage(spill.created_page_id, created_at);
}

Status LogChainInsert(wal::WalManager* wal, storage::PageStore& store,
                      const heap::ChainInsertResult& placed, std::span<const std::byte> tuple,
                      std::uint64_t hdr_trx, std::uint64_t owner_oid) {
    if (wal == nullptr) return Status::OK();

    wal::Lsn created_at = wal::kNoLsn;
    if (placed.grew_chain) {
        // Read back off the landed page rather than derived from the
        // tuple's Keystone id (which is what ChainInsert sets it to
        // today): a change in ChainInsert's min_key choice then cannot
        // silently diverge redo from the live format (invariant 2).
        std::uint64_t min_key = 0;
        {
            auto bytes = store.GetForRead(placed.page_id);
            if (!bytes.ok()) return bytes.status();
            min_key = heap::PageView(bytes.value().bytes()).min_key();
        }
        // Stamped whole only after the HEAP_INSERT below (WAL-AF-002-S2):
        // `ChainInsert` placed the row before this record, and the page is
        // not held here, so a `page_lsn` set now would let a writeback copy
        // land the row under the creation's LSN alone, ahead of its record.
        auto rec = wal::LogPageInit(wal, wal::kNoTxnId, placed.page_id, PageType::kHeap, min_key,
                                    owner_oid);
        if (!rec.ok()) return rec.status();
        created_at = rec.value();
        if (placed.linked_from != kInvalidPageId) {
            if (Status s =
                    storage::LogFullPageImage(wal, store, wal::kNoTxnId, placed.linked_from);
                !s.ok()) {
                return s;
            }
        }
    }

    if (Status s = LogHeapWrite(wal, store, wal::RecordType::kHeapInsert, wal::kNoTxnId,
                                placed.page_id, placed.slot, tuple, hdr_trx, /*hdr_undo=*/0);
        !s.ok()) {
        return s;
    }
    // The creation's stamp: recLSN lowered to the `PAGE_INIT`, `page_lsn`
    // kept at the row's.
    if (created_at == wal::kNoLsn) return Status::OK();
    return store.StampWholePage(placed.page_id, created_at);
}

namespace {

// A record whose payload is one slot - SLOT_RETIRE's or SLOT_FREE's -
// appended and stamped.
Status LogSlotRecord(wal::WalManager* wal, storage::PageStore& store, wal::RecordType type,
                     std::uint64_t env_txn, PageId page_id, std::uint16_t slot) {
    if (wal == nullptr) return Status::OK();
    std::array<std::byte, wal::kSlotRetirePayloadSize> buf{};
    const wal::SlotRetirePayload fields{slot};
    if (auto n = wal::EncodeSlotRetire(buf, fields); !n.ok()) return n.status();
    auto rec = wal->Append(wal::RecordSpec{type, env_txn, page_id}, buf);
    if (!rec.ok()) return rec.status();
    return store.StampPageLsn(page_id, rec.value());
}

}  // namespace

Status LogSlotRetire(wal::WalManager* wal, storage::PageStore& store, std::uint64_t env_txn,
                     PageId page_id, std::uint16_t slot) {
    return LogSlotRecord(wal, store, wal::RecordType::kSlotRetire, env_txn, page_id, slot);
}

Status LogSlotFree(wal::WalManager* wal, storage::PageStore& store, PageId page_id,
                   std::uint16_t slot) {
    return LogSlotRecord(wal, store, wal::RecordType::kSlotFree, wal::kNoTxnId, page_id, slot);
}

Status LogHeapWrite(wal::WalManager* wal, storage::PageStore& store, wal::RecordType type,
                    std::uint64_t env_txn, PageId page_id, std::uint16_t slot,
                    std::span<const std::byte> bytes, std::uint64_t hdr_trx,
                    std::uint64_t hdr_undo) {
    if (wal == nullptr) return Status::OK();
    std::vector<std::byte> payload(wal::kHeapWriteFixedSize + bytes.size());
    const wal::HeapWritePayload fields{hdr_trx, hdr_undo, slot,
                                       static_cast<std::uint16_t>(bytes.size())};
    if (auto n = wal::EncodeHeapWrite(payload, fields, bytes); !n.ok()) return n.status();
    auto rec = wal->AppendRow(wal::RecordSpec{type, env_txn, page_id}, payload);
    if (!rec.ok()) return rec.status();
    return store.StampPageLsn(page_id, rec.value());
}

}  // namespace kds::exec
