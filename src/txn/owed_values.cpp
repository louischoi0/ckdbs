#include "kds/txn/owed_values.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "kds/sched/unit_stamps.hpp"
#include "kds/txn/manager.hpp"

namespace kds::txn {

void OwedValues::Add(std::uint64_t writer, std::vector<OwedValue> values) {
    if (values.empty()) return;
    // Summed before the latch, which every owing commit takes with its
    // borrows held: only a queue out of room walks the values under it.
    Tally taken;
    for (const OwedValue& v : values) taken.Add(v);
    LatchGuard hold(armed_);
    const std::size_t room = kMaxValues - static_cast<std::size_t>(counters_.pending.values);
    for (; values.size() > room; values.pop_back()) {
        counters_.dropped.Add(values.back());
        taken.Take(values.back());
    }
    if (values.empty()) return;
    counters_.noted.Add(taken);
    counters_.pending.Add(taken);
    inbox_.push_back(Group{writer, std::move(values)});
}

void OwedValues::Advance(const TransactionManager& txns, sched::UnitStamps& stamps) {
    {
        std::vector<Group> taken;
        {
            LatchGuard hold(armed_);
            taken.swap(inbox_);
        }
        std::ranges::move(taken, std::back_inserter(owed_));
    }
    // The oldest stage first, so a batch moves one stage a step and a stamp
    // taken here is asked of in a later one.
    if (second_.has_value() && stamps.AllPast(second_->stamp)) {
        std::vector<Group>& groups = second_->groups;
        for (std::size_t n = 0; n < kReadyAStep && !groups.empty(); ++n) {
            std::vector<OwedValue>& values = groups.back().values;
            ready_[values.back().rel_oid].push_back(values.back());
            values.pop_back();
            if (values.empty()) groups.pop_back();
        }
        if (groups.empty()) second_.reset();
    }
    // **Resolved, then no DDL open, then the stamp** (RL1). Asked again, a
    // verdict can be "not resolved" only for the instant a mint under way
    // holds the horizon back: the batch waits for the next step.
    const auto resolved = [&txns](const Group& group) {
        return txns.ResolvedForEveryReader(group.writer);
    };
    if (first_.has_value() && !second_.has_value() && stamps.AllPast(first_->stamp) &&
        std::ranges::all_of(first_->groups, resolved) && !txns.visibility().AnyDdlOpen()) {
        second_ = std::move(first_);
        first_.reset();
        second_->stamp = stamps.Advance();
    }
    if (first_.has_value() || owed_.empty()) return;
    // The resolved front of the queue. It is in commit order but for commits
    // of two cores side by side, so what stands behind one not resolved is not
    // resolved either, or waits a step for nothing worse than that.
    const auto end = owed_.begin() + static_cast<std::ptrdiff_t>(
                                         std::min(owed_.size(), kWritersAStep));
    const auto stop = std::find_if_not(owed_.begin(), end, resolved);
    if (stop == owed_.begin() || txns.visibility().AnyDdlOpen()) return;
    first_.emplace();
    first_->groups.assign(std::make_move_iterator(owed_.begin()), std::make_move_iterator(stop));
    owed_.erase(owed_.begin(), stop);
    first_->stamp = stamps.Advance();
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

void OwedValues::Settle(const Tally& released, const Tally& refused) {
    LatchGuard hold(armed_);
    counters_.released.Add(released);
    counters_.refused.Add(refused);
    counters_.pending.Take(released);
    counters_.pending.Take(refused);
}

void OwedValues::Forget(std::uint32_t rel_oid) {
    const auto rel = ready_.find(rel_oid);
    if (rel == ready_.end()) return;
    Tally gone;
    for (const OwedValue& v : rel->second) gone.Add(v);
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
