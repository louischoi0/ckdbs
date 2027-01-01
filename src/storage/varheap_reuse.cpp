#include "kds/storage/varheap_reuse.hpp"

#include <algorithm>
#include <limits>

namespace kds::varheap {

void PageReuse::TakeOffList(Relation& rel, PageId page) {
    const auto entry = rel.pages.find(page);
    if (entry == rel.pages.end() || !entry->second.listed) return;
    entry->second.listed = false;
    // The page an append filled last is the front, so this is a step or two.
    rel.listed.erase(std::ranges::find(rel.listed, page));
    --counters_.listed;
    listed_.store(counters_.listed, std::memory_order_relaxed);
}

void PageReuse::DropIfIdle(Relations::iterator rel, PageId page) {
    const auto entry = rel->second.pages.find(page);
    if (entry != rel->second.pages.end() && !entry->second.listed && !entry->second.owing) {
        rel->second.pages.erase(entry);
        --tracked_;
    }
    if (rel->second.pages.empty()) relations_.erase(rel);
}

void PageReuse::Note(std::uint64_t owner, PageId page, bool found) {
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    const bool tracked = rel != relations_.end() && rel->second.pages.contains(page);
    if (tracked && found) return;
    if (!tracked && tracked_ >= kMaxPages) {
        ++counters_.dropped;
        return;
    }
    Relation& at = rel != relations_.end() ? rel->second : relations_[owner];
    Entry& entry = at.pages[page];
    if (!tracked) ++tracked_;
    if (entry.owing) return;
    entry.owing = true;
    at.noted.push_back(page);
    ++counters_.noted;
    ++counters_.pending;
}

std::optional<PageId> PageReuse::Candidate(std::uint64_t owner) const {
    if (listed_.load(std::memory_order_relaxed) == 0) return std::nullopt;
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    if (rel == relations_.end() || rel->second.listed.empty()) return std::nullopt;
    return rel->second.listed.front();
}

bool PageReuse::Listed(std::uint64_t owner, PageId page) const {
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    if (rel == relations_.end()) return false;
    const auto entry = rel->second.pages.find(page);
    return entry != rel->second.pages.end() && entry->second.listed;
}

void PageReuse::Unlist(std::uint64_t owner, PageId page) {
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    if (rel == relations_.end()) return;
    TakeOffList(rel->second, page);
    DropIfIdle(rel, page);
}

void PageReuse::CountSlots() {
    counters_.slots_pending = noted_slots_.size() + awaiting_slots_.size();
    counters_.slots_offered = offered_slots_.size();
    offered_.store(counters_.slots_offered, std::memory_order_relaxed);
}

void PageReuse::NoteSlot(std::uint64_t owner, std::uint16_t len, VarHeapPtr at) {
    LatchGuard hold(armed_);
    if (noted_slots_.size() + awaiting_slots_.size() + offered_slots_.size() >= kMaxSlots) {
        ++counters_.slots_dropped;
        if (offered_slots_.empty()) return;
        auto old = offered_slots_.upper_bound(evicted_);
        if (old == offered_slots_.end()) old = offered_slots_.begin();
        evicted_ = *old;
        offered_slots_.erase(old);
    }
    noted_slots_.insert(Slot{owner, len, at.page_id, at.slot});
    ++counters_.slots_noted;
    CountSlots();
}

std::optional<VarHeapPtr> PageReuse::ClaimSlot(std::uint64_t owner, std::uint16_t len) {
    if (offered_.load(std::memory_order_relaxed) == 0) return std::nullopt;
    LatchGuard hold(armed_);
    const auto at = offered_slots_.lower_bound(Slot{owner, len, 0, 0});
    if (at == offered_slots_.end() || at->owner != owner || at->len != len) return std::nullopt;
    const VarHeapPtr ptr{at->page, at->slot};
    claimed_slots_.insert(offered_slots_.extract(at));
    CountSlots();
    return ptr;
}

bool PageReuse::EndClaim(std::uint64_t owner, std::uint16_t len, VarHeapPtr at) {
    LatchGuard hold(armed_);
    if (claimed_slots_.erase(Slot{owner, len, at.page_id, at.slot}) == 0) return false;
    ++counters_.slots_filled;
    return true;
}

void PageReuse::CountRefused() {
    LatchGuard hold(armed_);
    --counters_.slots_filled;
    ++counters_.slots_refused;
}

VarHeapPtr PageReuse::PopHanded(HandedSlots::iterator rel,
                                std::map<std::uint16_t, std::vector<VarHeapPtr>>::iterator slots) {
    const VarHeapPtr at = slots->second.back();
    slots->second.pop_back();
    if (slots->second.empty()) rel->second.erase(slots);
    if (rel->second.empty()) handed_.erase(rel);
    handed_count_.fetch_sub(1, std::memory_order_relaxed);
    return at;
}

std::optional<VarHeapPtr> PageReuse::TakeHanded(std::uint64_t owner, std::uint16_t len) {
    asked_[AskedWord(owner, len)].fetch_add(1, std::memory_order_relaxed);
    if (handed_count_.load(std::memory_order_relaxed) == 0) return std::nullopt;
    LatchGuard hold(armed_);
    const auto rel = handed_.find(owner);
    if (rel == handed_.end()) return std::nullopt;
    const auto slots = rel->second.find(len);
    if (slots == rel->second.end()) return std::nullopt;
    return PopHanded(rel, slots);
}

void PageReuse::EndHanded(std::uint16_t len, bool filled) {
    LatchGuard hold(armed_);
    (filled ? handed_outcome_.filled : handed_outcome_.refused).Add(len);
    ++(filled ? counters_.slots_filled : counters_.slots_refused);
    if (filled) ++counters_.slots_handed;
}

void PageReuse::SampleAsked() {
    for (std::size_t i = 0; i < kAskedWords; ++i) {
        expected_[i] = asked_[i].load(std::memory_order_relaxed) == 0
                           ? 0
                           : asked_[i].exchange(0, std::memory_order_relaxed);
    }
}

bool PageReuse::Hand(std::uint64_t owner, std::uint16_t len, VarHeapPtr at) {
    std::uint32_t& expected = expected_[AskedWord(owner, len)];
    if (expected == 0) return false;
    --expected;
    LatchGuard hold(armed_);
    handed_[owner][len].push_back(at);
    handed_count_.fetch_add(1, std::memory_order_relaxed);
    return true;
}

std::vector<std::uint64_t> PageReuse::HandedOwners() const {
    std::vector<std::uint64_t> out;
    if (handed_count_.load(std::memory_order_relaxed) == 0) return out;
    LatchGuard hold(armed_);
    for (const auto& [owner, slots] : handed_) out.push_back(owner);
    return out;
}

std::optional<std::pair<VarHeapPtr, std::uint16_t>> PageReuse::TakeBack(std::uint64_t owner) {
    LatchGuard hold(armed_);
    const auto rel = handed_.find(owner);
    if (rel == handed_.end()) return std::nullopt;
    const auto slots = rel->second.begin();
    const std::uint16_t len = slots->first;
    return std::pair{PopHanded(rel, slots), len};
}

PageReuse::Handed PageReuse::TakeHandedOutcome() {
    LatchGuard hold(armed_);
    return std::exchange(handed_outcome_, Handed{});
}

std::optional<std::uint64_t> PageReuse::SlotStamp() const {
    LatchGuard hold(armed_);
    if (awaiting_slots_.empty()) return std::nullopt;
    return slot_stamp_;
}

bool PageReuse::OfferSlots() {
    LatchGuard hold(armed_);
    for (std::size_t i = 0; i < kSlotsALatch && !awaiting_slots_.empty(); ++i) {
        offered_slots_.insert(awaiting_slots_.extract(awaiting_slots_.begin()));
    }
    CountSlots();
    return !awaiting_slots_.empty();
}

void PageReuse::CloseSlotBatch(FunctionRef<std::uint64_t()> advance) {
    LatchGuard hold(armed_);
    if (noted_slots_.empty() || !awaiting_slots_.empty()) return;
    awaiting_slots_.swap(noted_slots_);
    slot_stamp_ = advance();
}

void PageReuse::TakeSlots(std::uint64_t owner, PageId page,
                          std::span<const std::byte, kPageSize> bytes) {
    LatchGuard hold(armed_);
    for (std::uint16_t i = PageSlotCount(bytes); i-- > 0;) {
        const Slot slot{owner, PageSlotLength(bytes, i), page, i};
        for (Slots* stage : {&noted_slots_, &awaiting_slots_, &offered_slots_, &claimed_slots_}) {
            if (stage->erase(slot) != 0) break;
        }
    }
    CountSlots();
}

void PageReuse::Forget(std::uint64_t owner) {
    // In parts, the latch let go between them: no append names a dropped oid.
    for (std::size_t left = 0; left == 0;) {
        left = kSlotsALatch;
        LatchGuard hold(armed_);
        for (Slots* stage : {&noted_slots_, &awaiting_slots_, &offered_slots_, &claimed_slots_}) {
            auto at = stage->lower_bound(Slot{owner, 0, 0, 0});
            for (; left != 0 && at != stage->end() && at->owner == owner; --left) {
                at = stage->erase(at);
            }
        }
        CountSlots();
    }
    LatchGuard hold(armed_);
    if (const auto handed = handed_.find(owner); handed != handed_.end()) {
        for (const auto& [len, slots] : handed->second) {
            handed_outcome_.forgotten.values += slots.size();
            handed_outcome_.forgotten.bytes += std::uint64_t{len} * slots.size();
            handed_count_.fetch_sub(slots.size(), std::memory_order_relaxed);
        }
        handed_.erase(handed);
    }
    const auto rel = relations_.find(owner);
    if (rel == relations_.end()) return;
    for (const auto& [page, entry] : rel->second.pages) {
        if (entry.owing) --counters_.pending;
        if (entry.listed) --counters_.listed;
    }
    listed_.store(counters_.listed, std::memory_order_relaxed);
    tracked_ -= rel->second.pages.size();
    relations_.erase(rel);
}

PageReuse::Counters PageReuse::counters() const {
    LatchGuard hold(armed_);
    return counters_;
}

std::vector<std::uint64_t> PageReuse::Owing() const {
    std::vector<std::uint64_t> out;
    {
        LatchGuard hold(armed_);
        if (counters_.pending == 0) return out;
        for (const auto& [owner, rel] : relations_) {
            if (!rel.noted.empty() || !rel.awaiting.empty()) out.push_back(owner);
        }
    }
    std::ranges::sort(out);
    std::ranges::rotate(out, std::ranges::upper_bound(out, last_served_));
    return out;
}

std::optional<PageId> PageReuse::TakeNoted(std::uint64_t owner) {
    LatchGuard hold(armed_);
    last_served_ = owner;
    const auto rel = relations_.find(owner);
    if (rel == relations_.end() || rel->second.noted.empty()) return std::nullopt;
    const PageId page = rel->second.noted.front();
    rel->second.noted.pop_front();
    return page;
}

void PageReuse::Settle(std::uint64_t owner, PageId page, bool empty) {
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    if (rel == relations_.end()) return;
    if (empty) {
        TakeOffList(rel->second, page);
        // Past nothing until `Stamp`: the batch before left its own behind.
        rel->second.stamp = std::numeric_limits<std::uint64_t>::max();
        rel->second.awaiting.push_back(page);
        return;
    }
    rel->second.pages[page].owing = false;
    --counters_.pending;
    DropIfIdle(rel, page);
}

void PageReuse::Stamp(std::uint64_t owner, std::uint64_t stamp) {
    LatchGuard hold(armed_);
    if (const auto rel = relations_.find(owner); rel != relations_.end()) {
        rel->second.stamp = stamp;
    }
}

std::optional<std::uint64_t> PageReuse::StampOf(std::uint64_t owner) const {
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    if (rel == relations_.end() || rel->second.awaiting.empty()) return std::nullopt;
    return rel->second.stamp;
}

std::optional<PageId> PageReuse::TakeAwaiting(std::uint64_t owner) {
    LatchGuard hold(armed_);
    last_served_ = owner;
    const auto rel = relations_.find(owner);
    if (rel == relations_.end() || rel->second.awaiting.empty()) return std::nullopt;
    const PageId page = rel->second.awaiting.front();
    rel->second.awaiting.pop_front();
    return page;
}

void PageReuse::List(std::uint64_t owner, PageId page) {
    LatchGuard hold(armed_);
    const auto rel = relations_.find(owner);
    if (rel == relations_.end()) return;
    rel->second.pages[page] = Entry{.listed = true, .owing = false};
    rel->second.listed.push_back(page);
    --counters_.pending;
    ++counters_.set_back;
    ++counters_.listed;
    listed_.store(counters_.listed, std::memory_order_relaxed);
}

void PageReuse::Lose(std::uint64_t owner, PageId page) {
    LatchGuard hold(armed_);
    ++counters_.lost;
    const auto rel = relations_.find(owner);
    if (rel == relations_.end()) return;
    rel->second.pages[page].owing = false;
    --counters_.pending;
    DropIfIdle(rel, page);
}

}  // namespace kds::varheap
