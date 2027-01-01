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

void PageReuse::Forget(std::uint64_t owner) {
    LatchGuard hold(armed_);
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
