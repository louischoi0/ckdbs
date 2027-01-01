#include "kds/txn/varheap_release.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>

#include "kds/storage/varheap.hpp"
#include "kds/storage/varheap_reuse.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

namespace kds::txn {

StatusOr<ReleaseOutcome> ReleaseVarHeapSlot(storage::PageStore& store, wal::WalManager* wal,
                                            std::uint64_t txn_id, PageId page_id,
                                            std::uint16_t slot) {
    auto page = store.Get(page_id);
    if (!page.ok()) {
        // The page the append landed in does not exist. Under recovery that
        // means its PAGE_INIT was never redone, so neither was the append -
        // see ReleaseOutcome::kNothingToRelease. Any other failure of the
        // store is reported as itself.
        if (page.status().code() == StatusCode::kNotFound) {
            return ReleaseOutcome::kNothingToRelease;
        }
        return page.status().WithContext("var-heap page " + std::to_string(page_id) +
                                         " named by a release");
    }

    // The slot's absence is distinguished from a damaged page here, and only
    // here: `PageRelease` answers Corruption for both "not a kVarHeap page"
    // and "slot past the directory", and only the second is a legitimate
    // recovery state. So the count is read first and the guard is left to
    // do the rest.
    if (slot >= varheap::PageSlotCount(page.value().bytes())) {
        return ReleaseOutcome::kNothingToRelease;
    }

    // Read before it goes: a slot released already holds nothing new to offer.
    std::optional<std::uint16_t> freed;
    if (const auto held = varheap::PageRead(page.value().bytes(), slot); held.ok()) {
        freed = static_cast<std::uint16_t>(held.value().size());
    }
    if (Status s = varheap::PageRelease(page.value().bytes(), slot); !s.ok()) return s;
    if (wal != nullptr) {
        std::array<std::byte, wal::kVarHeapReleasePayloadSize> buf{};
        if (auto n = wal::EncodeVarHeapRelease(buf, wal::VarHeapReleasePayload{slot}); !n.ok()) {
            return n.status();
        }
        auto record = wal->Append(
            wal::RecordSpec{wal::RecordType::kVarHeapRelease, txn_id, page_id}, buf);
        if (!record.ok()) return record.status();
        if (Status s = store.StampPageLsn(page_id, record.value()); !s.ok()) return s;
    }
    // Under the hold that emptied it. Whoever released - a rollback, a retire,
    // the driver, a clean - the slot and the page each take a grace of their
    // own. The slot is noted beside an emptied page's note: a value may land
    // in the page before the look, and the look takes the slot back.
    if (varheap::PageReuse* const reuse = store.varheap_reuse(); reuse != nullptr) {
        const std::uint64_t owner = storage::GetOwnerOid(page.value().bytes());
        if (freed.has_value()) reuse->NoteSlot(owner, *freed, {page_id, slot});
        if (varheap::PageReusable(page.value().bytes(), owner)) reuse->Note(owner, page_id);
    }
    return ReleaseOutcome::kReleased;
}

StatusOr<ReleaseOutcome> ReleaseVarHeapValue(storage::PageStore& store, wal::WalManager* wal,
                                             std::uint64_t txn_id, varheap::VarHeapPtr first,
                                             std::uint32_t len) {
    if (!varheap::IsChained(len)) {
        return ReleaseVarHeapSlot(store, wal, txn_id, first.page_id, first.slot);
    }
    for (varheap::SpillWalk walk(first, len); !walk.done();) {
        const varheap::VarHeapPtr chunk = walk.at();
        {
            // The link, under a shared hold let go before the release takes
            // the page exclusive: a page latch is never upgraded.
            storage::PageRef pin;
            if (auto part = walk.Next(store, pin); !part.ok()) return part.status();
        }
        auto released = ReleaseVarHeapSlot(store, wal, txn_id, chunk.page_id, chunk.slot);
        if (!released.ok()) return released.status();
    }
    return ReleaseOutcome::kReleased;
}

StatusOr<bool> SetBackVarHeapPage(storage::PageStore& store, wal::WalManager* wal,
                                  std::uint64_t owner_oid, PageId page_id) {
    // The image below is the whole-page record that pays what the frame owes:
    // logged here, a page's dead bytes would go in just ahead of it.
    auto page = store.GetForReformat(page_id);
    if (!page.ok()) return page.status();
    const std::span<std::byte, kPageSize> bytes = page.value().bytes();
    if (!varheap::PageReusable(bytes, owner_oid)) return false;
    // Empty already, set back before the last stop and found again since: no
    // byte would change, and an image of each would go in at every mount.
    if (varheap::PageSlotCount(bytes) == 0) return true;
    std::array<std::byte, kPageSize> emptied;
    if (Status s = varheap::BuildEmptied(bytes, emptied); !s.ok()) return s;
    wal::Lsn lsn = wal::kNoLsn;
    if (wal != nullptr) {
        auto logged = wal->LogPageImage(page_id, emptied);
        if (!logged.ok()) return logged.status();
        lsn = logged.value().lsn;
    }
    std::ranges::copy(emptied, bytes.begin());
    if (lsn == wal::kNoLsn) return true;
    if (Status s = store.StampReformat(page_id, lsn); !s.ok()) return s;
    return true;
}

}  // namespace kds::txn
