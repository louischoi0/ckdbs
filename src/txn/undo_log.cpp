#include "kds/txn/undo_log.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

#include "kds/base/cycle_guard.hpp"
#include "kds/wal/log_page_init.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

namespace kds::txn {

StatusOr<wal::Lsn> UndoLog::LogPageInit(std::uint64_t trx_id, PageId page_id) {
    // min_key 0 (an undo page has no key space), owner_oid 0 (a system
    // page class, unattributed by page.md §2a - and it must match what
    // UndoPage::Format() stamps on the live path, which is 0).
    return wal::LogPageInit(wal_, trx_id, page_id, PageType::kUndo, /*min_key=*/0,
                            /*owner_oid=*/0);
}

Status UndoLog::StampInit(PageId page_id, wal::Lsn lsn) {
    if (lsn == wal::kNoLsn) return Status::OK();  // the unlogged path
    return store_.StampWholePage(page_id, lsn);  // a PAGE_INIT carries its page whole
}

Status UndoLog::LogUndoWrite(std::uint64_t trx_id, PageId page_id, std::uint16_t offset,
                             const UndoRecordFields& fields,
                             std::span<const std::byte> image) {
    if (wal_ == nullptr) return Status::OK();

    // What the record carries is the undo record's **tail** - its bytes
    // from `target_page_id` onward - and not the bare before-image. The two
    // chain-link fields ride as payload *fields* instead, because
    // prior_trx_id names a different transaction from the envelope's and
    // repeating it inside the bytes would store one fact twice.
    //
    // That split is txn.md section 3.5's `payload.tail = record bytes
    // [+16, +44 + image_len)`: the tail carries `target_page_id`,
    // `target_slot` and `type`, without which redo would rebuild a chain
    // that named no tuple (docs/workplan-wal-recovery.md RC03; the
    // image-only form went 2026-08-10).
    //
    // Both buffers stand on this stack, unzeroed: an append is made for every
    // row written. `Reserve` refused an image over `kMaxUndoImageLen`.
    static_assert(kUndoRecordTailHeaderSize + kMaxUndoImageLen <= kPageSize);
    std::array<std::byte, kPageSize> tail_room;
    const std::span<std::byte> tail =
        std::span(tail_room).first(UndoRecordTailSize(image.size()));
    if (Status s = EncodeUndoRecordTail(tail, fields, image); !s.ok()) return s;

    std::array<std::byte, wal::kUndoWriteFixedSize + kPageSize> buf_room;
    const std::span<std::byte> buf =
        std::span(buf_room).first(wal::kUndoWriteFixedSize + tail.size());
    const wal::UndoWritePayload payload{fields.prior_trx_id, fields.prior_undo_ptr, offset,
                                        static_cast<std::uint16_t>(tail.size())};
    if (auto n = wal::EncodeUndoWrite(buf, payload, tail); !n.ok()) return n.status();

    // The envelope's page_id is the **undo** page, not the heap page the
    // record describes. The heap page gets its own record.
    auto rec =
        wal_->AppendRow(wal::RecordSpec{wal::RecordType::kUndoWrite, trx_id, page_id}, buf);
    if (!rec.ok()) return rec.status();
    return store_.StampPageLsn(page_id, rec.value());
}

void UndoLog::ReclaimSettledPages() {
    if (!horizon_) return;
    const std::uint64_t horizon = horizon_();
    // `settled + 1 < size`: the tail is never taken, whatever its bound -
    // its free space is what the caller is about to write into.
    std::size_t settled = 0;
    while (settled + 1 < pages_.size() && pages_[settled].max_trx_id < horizon) {
        recycle_.push_back(pages_[settled].page_id);
        ++settled;
    }
    if (recycle_.empty() && settled_) {
        std::erase_if(floor_held_, [&](const TrackedPage& page) {
            if (page.max_trx_id >= horizon) return false;
            recycle_.push_back(page.page_id);
            return true;
        });
        const std::size_t end = std::min(pages_.size(), settled + kSettleBatch + 1);
        for (; settled + 1 < end; ++settled) {
            const UndoWriters writers = settled_(pages_[settled].writers);
            if (writers == UndoWriters::kOpen) break;
            if (writers == UndoWriters::kSettled) {
                recycle_.push_back(pages_[settled].page_id);
            } else {
                floor_held_.push_back(std::move(pages_[settled]));
            }
        }
    }
    if (settled > 0) pages_.erase(pages_.begin(), pages_.begin() + settled);
}

StatusOr<storage::PageRef> UndoLog::TailFor(std::uint64_t trx_id, std::size_t need) {
    // The current page, whoever last wrote to it. `trx_id` decides nothing
    // about *which* page is used - only what goes in the new page's
    // `first_trx_id` and in the PAGE_INIT envelope if one has to be created.
    if (tail_ != kInvalidPageId) {
        auto bytes = store_.Get(tail_);
        if (!bytes.ok()) return bytes.status();
        if (UndoPageFreeSpace(std::span<const std::byte, kPageSize>(bytes.value().bytes())) >= need) {
            return std::move(bytes.value());
        }
    }

    // No page yet, or the current one cannot hold this record. Grow - and
    // growth is the purge trigger (D3): reclaim settled pages first, then
    // prefer a reclaimed page to a new one. Work lands exactly where the
    // resource is consumed, and a workload writing no undo pays nothing.
    ReclaimSettledPages();

    if (!recycle_.empty()) {
        const PageId page_id = recycle_.back();
        // **The recycle epoch, raised before anything touches the page**
        // (KG-051; `undo_log.hpp`'s header carries the ordering): the format
        // below wipes it. A walker that holds back no floor reads this word on
        // both sides of its span, so the raise precedes every byte it could
        // misread. Raised on a failure below too: a reuse that did not
        // happen costs such a walker one re-run.
        recycle_epoch_.fetch_add(1, std::memory_order_seq_cst);
        // **The image the frame may owe is not logged**: the PAGE_INIT below
        // is the whole-page record that pays it (`wal.md` §10), and an image
        // here would be wiped by it at redo.
        auto bytes = store_.GetForReformat(page_id);
        if (!bytes.ok()) return bytes.status();
        // The same PAGE_INIT record type as the fresh path below: redo
        // replays the page's old records, then this init wipes them, then
        // the new ones land - the end state is right in every crash
        // position, and the old records were unreachable before the wipe
        // by the header's reachability fact.
        //
        // **Logged before the wipe**, which is the one place this arm must
        // differ from the fresh one. FormatUndoPage memsets the frame,
        // `page_lsn` included, and on a reclaimed page those bytes are the
        // only copy of records a crash loser's `txn_prev_undo_ptr` chain
        // may still name (its writer committed relaxed, so the horizon
        // passed it while its TXN_COMMIT sat undurable). Formatting first
        // would leave a failed append holding a wiped, dirty frame whose
        // `page_lsn` of 0 the WAL gate waves through - the wipe reaching
        // the device with no record describing it. Redo is unaffected: the
        // LSN order is the same either way.
        auto init = LogPageInit(trx_id, page_id);
        if (!init.ok()) return init.status();
        if (Status s = FormatUndoPage(bytes.value().bytes(), trx_id, tail_); !s.ok()) return s;
        if (init.value() != wal::kNoLsn) {
            if (Status s = store_.StampReformat(page_id, init.value()); !s.ok()) return s;
        }
        recycle_.pop_back();  // popped only on success, like tail_ below
        ++pages_recycled_;
        pages_.push_back(TrackedPage{page_id, 0, {}});
        tail_ = page_id;
        return std::move(bytes.value());
    }

    auto created = store_.CreateNew();
    if (!created.ok()) return created.status();
    const PageId page_id = created.value().first;

    // Format first here, unlike the reclaim arm above: a page CreateNew()
    // just handed out holds nothing a failed append could lose, and
    // leaving it unformatted would put an allocated page with no page_type
    // on the device.
    if (Status s = FormatUndoPage(created.value().second.bytes(), trx_id, tail_); !s.ok()) return s;
    auto init = LogPageInit(trx_id, page_id);
    if (!init.ok()) return init.status();
    if (Status s = StampInit(page_id, init.value()); !s.ok()) return s;

    // Published only once the page is formatted and its PAGE_INIT is
    // logged: a failure above leaves the log pointing at the page that was
    // working before, never at one recovery has not been told about.
    pages_.push_back(TrackedPage{page_id, 0, {}});
    tail_ = page_id;
    return std::move(created.value().second);
}

StatusOr<std::uint64_t> UndoLog::Append(std::uint64_t trx_id, const UndoRecordFields& fields,
                                         std::span<const std::byte> image) {
    auto reserved = Reserve(trx_id, fields, image);
    if (!reserved.ok()) return reserved.status();
    const Reservation& r = reserved.value();
    if (Status s = LogUndoWrite(trx_id, r.page_id, r.offset, fields, image); !s.ok()) {
        return s;
    }
    return r.ptr;
}

StatusOr<UndoLog::Reservation> UndoLog::Reserve(std::uint64_t trx_id,
                                                const UndoRecordFields& fields,
                                                std::span<const std::byte> image) {
    if (image.size() > kMaxUndoImageLen) {
        // Refused here rather than after a page has been allocated for it,
        // so an oversize image does not leak a page. The message names the
        // undo page for the reason UndoPageAppend's does.
        return Status::InvalidArgument("undo image of " + std::to_string(image.size()) +
                                       " bytes exceeds the " + std::to_string(kMaxUndoImageLen) +
                                       "-byte undo page capacity");
    }

    auto tail = TailFor(trx_id, kUndoRecordHeaderSize + image.size());
    if (!tail.ok()) return tail.status();
    const PageId page_id = tail.value().page_id();

    // The purge bound, raised before the record lands: a failure below
    // leaves the bound conservatively high, never a record above the
    // bound. TailFor guarantees the tail is tracked.
    TrackedPage& tracked = pages_.back();
    if (tracked.max_trx_id < trx_id) tracked.max_trx_id = trx_id;
    // From the back: a transaction's records stand together.
    if (std::find(tracked.writers.rbegin(), tracked.writers.rend(), trx_id) ==
        tracked.writers.rend()) {
        tracked.writers.push_back(trx_id);
    }

    auto offset = UndoPageAppend(tail.value().bytes(), fields, image);
    if (!offset.ok()) return offset.status();

    return Reservation{std::move(tail.value()), page_id, offset.value(),
                       EncodeUndoPtr(page_id, offset.value())};
}

StatusOr<UndoVersion> UndoLog::Read(std::uint64_t ptr) {
    if (Status s = UndoPtrIsPlausible(ptr); !s.ok()) return s;

    auto bytes = store_.GetForRead(UndoPtrPageId(ptr));
    if (!bytes.ok()) return bytes.status();

    auto rec = UndoPageRead(std::span<const std::byte, kPageSize>(bytes.value().bytes()),
                            UndoPtrOffset(ptr));
    if (!rec.ok()) return rec.status();

    UndoVersion out;
    out.type = static_cast<UndoRecordType>(rec.value().fields.type);
    out.prior_trx_id = rec.value().fields.prior_trx_id;
    out.prior_undo_ptr = rec.value().fields.prior_undo_ptr;
    out.target_page_id = rec.value().fields.target_page_id;
    out.target_slot = rec.value().fields.target_slot;
    out.txn_prev_undo_ptr = rec.value().fields.txn_prev_undo_ptr;
    out.tuple_key = rec.value().fields.tuple_key;
    // Copied, not viewed: the next step of a walk fetches another page.
    out.image.assign(rec.value().image.begin(), rec.value().image.end());
    return out;
}

Status UndoLog::Walk(
    std::uint64_t ptr,
    const std::function<StatusOr<storage::VisitControl>(const UndoVersion&)>& fn) {
    CycleGuard<std::uint64_t> guard(ptr);
    while (ptr != kNoUndoPtr) {
        auto version = Read(ptr);
        if (!version.ok()) return version.status();
        auto control = storage::ResolveVisit(fn(version.value()), "undo chain");
        if (!control.ok()) return control.status();
        if (control.value() == storage::VisitControl::kStop) return Status::OK();
        ptr = version.value().prior_undo_ptr;
        if (ptr != kNoUndoPtr && guard.Revisits(ptr)) {
            return Status::Corruption("undo chain revisits the record at " +
                                      std::to_string(ptr) + "; the links are cyclic");
        }
    }
    return Status::OK();
}

}  // namespace kds::txn
