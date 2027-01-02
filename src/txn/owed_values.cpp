#include "kds/txn/owed_values.hpp"

#include <algorithm>
#include <functional>
#include <utility>

#include "kds/sched/unit_stamps.hpp"
#include "kds/txn/manager.hpp"

namespace kds::txn {

void OwedValues::Add(std::uint64_t writer, std::vector<OwedValue> values) {
    // In parts, the latch let go between them: every owing commit takes it with
    // its borrows held, and one commit can owe any number.
    for (std::size_t at = 0; at < values.size();) {
        const std::size_t stop = std::min(values.size(), at + kAddALatch);
        LatchGuard hold(armed_);
        for (; at < stop; ++at) {
            const OwedValue& v = values[at];
            if (counters_.pending.values >= kMaxValues) {
                counters_.dropped.Add(v.len);
                continue;
            }
            counters_.noted.Add(v.len);
            counters_.pending.Add(v.len);
            inbox_.push_back(Entry{writer, v});
        }
    }
}

void OwedValues::Enter(std::deque<Batch>& stage, std::vector<Entry> entries,
                       sched::UnitStamps& stamps) {
    // Joined to the last batch while that has room, and is not the front, whose
    // stamp would then never be past: a stage held up does not fill with batches
    // of one. A later stamp covers what an earlier one did.
    if (stage.size() >= 2 && stage.back().entries.size() + entries.size() <= kBatchValues) {
        std::vector<Entry>& last = stage.back().entries;
        last.insert(last.end(), entries.begin(), entries.end());
    } else {
        stage.push_back(Batch{0, std::move(entries)});
    }
    stage.back().stamp = stamps.Advance();
}

void OwedValues::Advance(const TransactionManager& txns, sched::UnitStamps& stamps) {
    if (owed_at_ == owed_.size()) {
        owed_.clear();
        owed_at_ = 0;
        LatchGuard hold(armed_);
        owed_.swap(inbox_);  // both keep their room: no commit grows one from none
    }
    // The oldest stage first, so a batch moves one stage a step and a stamp
    // taken here is asked of in a later one.
    if (!second_.empty() && stamps.AllPast(second_.front().stamp)) {
        for (const Entry& e : second_.front().entries) ready_[e.value.rel_oid].push_back(e.value);
        second_.pop_front();
    }
    // **Resolved, then no DDL open, then the stamp** (RL1). Asked again, a
    // verdict can be "not resolved" only for the instant a mint under way
    // holds the horizon back: the batch waits for the next step.
    std::uint64_t judged = 0;  // no transaction's id
    const auto resolved = [&txns, &judged](const Entry& e) {
        if (e.writer == judged) return true;
        if (!txns.ResolvedForEveryReader(e.writer)) return false;
        judged = e.writer;
        return true;
    };
    if (!first_.empty() && stamps.AllPast(first_.front().stamp) &&
        std::ranges::all_of(first_.front().entries, std::ref(resolved)) &&
        !txns.visibility().AnyDdlOpen()) {
        Enter(second_, std::move(first_.front().entries), stamps);
        first_.pop_front();
    }
    // The resolved front of the queue. It is in commit order but for commits
    // of two cores side by side, so what stands behind one not resolved is not
    // resolved either, or waits a step for nothing worse than that.
    const auto begin = owed_.begin() + static_cast<std::ptrdiff_t>(owed_at_);
    const auto end =
        begin + static_cast<std::ptrdiff_t>(std::min(owed_.size() - owed_at_, kBatchValues));
    const auto stop = std::find_if_not(begin, end, std::ref(resolved));
    if (stop == begin || txns.visibility().AnyDdlOpen()) return;
    Enter(first_, std::vector<Entry>(begin, stop), stamps);
    owed_at_ += static_cast<std::size_t>(stop - begin);
}

std::vector<std::uint32_t> OwedValues::ReadyRelations() const {
    std::vector<std::uint32_t> out;
    out.reserve(ready_.size());
    const auto next = ready_.upper_bound(last_served_);
    for (auto rel = next; rel != ready_.end(); ++rel) out.push_back(rel->first);
    for (auto rel = ready_.begin(); rel != next; ++rel) out.push_back(rel->first);
    return out;
}

std::optional<OwedValue> OwedValues::TakeReady(std::uint32_t rel_oid) {
    const auto rel = ready_.find(rel_oid);
    if (rel == ready_.end()) return std::nullopt;
    last_served_ = rel_oid;
    const OwedValue value = rel->second.front();
    rel->second.pop_front();
    if (rel->second.empty()) ready_.erase(rel);
    return value;
}

void OwedValues::Settle(const Tally& released, const Tally& refused, const Tally& forgotten) {
    LatchGuard hold(armed_);
    counters_.forgotten.Add(forgotten);
    counters_.pending.Take(forgotten);
    counters_.released.Add(released);
    counters_.refused.Add(refused);
    counters_.pending.Take(released);
    counters_.pending.Take(refused);
}

void OwedValues::Forget(std::uint32_t rel_oid) {
    const auto rel = ready_.find(rel_oid);
    if (rel == ready_.end()) return;
    Tally gone;
    for (const OwedValue& v : rel->second) gone.Add(v.len);
    ready_.erase(rel);
    LatchGuard hold(armed_);
    counters_.forgotten.Add(gone);
    counters_.pending.Take(gone);
}

OwedValues::Counters OwedValues::counters() const {
    LatchGuard hold(armed_);
    return counters_;
}

}  // namespace kds::txn
