#include "kds/stats/column_statistics.hpp"

#include <algorithm>
#include <mutex>

namespace kds::stats {

const char* StatisticsUpdateName(StatisticsUpdate value) noexcept {
    return value == StatisticsUpdate::kAuto ? "auto" : "manual";
}

std::optional<StatisticsUpdate> ParseStatisticsUpdate(std::string_view text) noexcept {
    if (text == "auto") return StatisticsUpdate::kAuto;
    if (text == "manual") return StatisticsUpdate::kManual;
    return std::nullopt;
}

const char* GatherStateName(GatherState state) noexcept {
    switch (state) {
        case GatherState::kQueued: return "queued";
        case GatherState::kRunning: return "running";
        case GatherState::kPublished: return "published";
        case GatherState::kCancelled: return "cancelled";
        case GatherState::kNoQuietTime: return "no_quiet_time";
        case GatherState::kFailed: return "failed";
    }
    return "unknown";
}

std::size_t ColumnStatistic::Bytes() const noexcept {
    std::size_t bytes = sizeof(ColumnStatistic);
    for (const Common& c : common) bytes += sizeof(Common) + c.value.str_val.size();
    for (const parser::AstValue& b : bounds) bytes += sizeof(b) + b.str_val.size();
    return bytes;
}

GatherRequest& ColumnStatistics::EnqueueLocked(GatherRequest request, std::uint32_t core) {
    request.id = next_id_++;
    counters_.requested.fetch_add(1, std::memory_order_relaxed);
    if (request.by_engine) counters_.requested_by_engine.fetch_add(1, std::memory_order_relaxed);
    queue_.push_back(std::move(request));
    if (assigned_.load(std::memory_order_relaxed) == kNoCore) {
        assigned_.store(core, std::memory_order_release);
    }
    return queue_.back();
}

StatusOr<std::uint64_t> ColumnStatistics::Request(GatherRequest request, std::uint32_t core) {
    LatchGuard hold(&latch_);
    DrainForgetsLocked();
    if (queue_.size() >= kMaxQueued) {
        return Status::ResourceExhausted(std::to_string(kMaxQueued) +
                                         " gathers of column statistics are queued already");
    }
    if (bytes_.load(std::memory_order_relaxed) >= kMaxBytes) {
        return Status::ResourceExhausted("the column statistics hold their ceiling of " +
                                         std::to_string(kMaxBytes >> 20) + " MiB");
    }
    return EnqueueLocked(std::move(request), core).id;
}

bool ColumnStatistics::TryRequestIdle(GatherRequest request, std::uint32_t core) {
    LatchGuard hold(&latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    DrainForgetsLocked();
    if (running_.has_value() || !queue_.empty() ||
        bytes_.load(std::memory_order_relaxed) >= kMaxBytes) {
        return false;
    }
    (void)EnqueueLocked(std::move(request), core);
    return true;
}

Status ColumnStatistics::Cancel(std::uint64_t id, std::int64_t now_us) {
    LatchGuard hold(&latch_);
    if (running_.has_value() && running_->request.id == id) {
        cancel_.store(id, std::memory_order_relaxed);
        return Status::OK();
    }
    const auto it = std::find_if(queue_.begin(), queue_.end(),
                                 [id](const GatherRequest& r) { return r.id == id; });
    if (it == queue_.end()) {
        return Status::NotFound("no gather " + std::to_string(id) + " is queued or running");
    }
    GatherRecord record;
    record.request = std::move(*it);
    record.state = GatherState::kCancelled;
    record.finished_us = now_us;
    queue_.erase(it);
    AddFinishedLocked(std::move(record));
    return Status::OK();
}

bool ColumnStatistics::Take(std::uint32_t core, std::int64_t now_us, GatherRequest& out) {
    LatchGuard hold(&latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    DrainForgetsLocked();
    while (!queue_.empty()) {
        GatherRecord record;
        record.request = std::move(queue_.front());
        queue_.pop_front();
        if (record.request.by_engine && update() == StatisticsUpdate::kManual) {
            record.state = GatherState::kCancelled;
            record.finished_us = now_us;
            record.detail = "statistics_update is manual";
            AddFinishedLocked(std::move(record));
            continue;
        }
        record.state = GatherState::kRunning;
        record.core = core;
        out = record.request;
        running_ = std::move(record);
        Progress(0, 0);
        return true;
    }
    assigned_.store(kNoCore, std::memory_order_release);
    return false;
}

bool ColumnStatistics::Finish(GatherRecord& record, std::vector<ColumnStatistic>& results,
                              const GatheredRelation& relation, std::uint32_t next_core) {
    LatchGuard hold(&latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    const catalog::Oid oid = record.request.relation;
    GatheredRelation& known = relations_[oid];
    known.ended_ns = relation.ended_ns;
    // A `CANCEL` answered after the gather's last step still holds.
    if (record.state == GatherState::kPublished && cancelled(record.request.id)) {
        record.state = GatherState::kCancelled;
    }
    if (record.state == GatherState::kPublished) {
        std::size_t bytes = bytes_.load(std::memory_order_relaxed);
        for (const ColumnStatistic& s : results) {
            bytes += s.Bytes();
            const auto old = results_.find({oid, s.column});
            if (old != results_.end()) bytes -= old->second->Bytes();
        }
        if (bytes > kMaxBytes) {
            record.state = GatherState::kFailed;
            record.detail = "the column statistics would pass their ceiling of " +
                            std::to_string(kMaxBytes >> 20) + " MiB";
        } else {
            for (ColumnStatistic& s : results) {
                const ColumnKey key = s.column;
                results_.insert_or_assign(
                    {oid, key}, std::make_shared<const ColumnStatistic>(std::move(s)));
                if (std::find(known.columns.begin(), known.columns.end(), key) ==
                    known.columns.end()) {
                    known.columns.push_back(key);
                }
            }
            bytes_.store(bytes, std::memory_order_relaxed);
            known.writes_at = relation.writes_at;
            known.rows = relation.rows;
            known.published = true;
            counters_.published.fetch_add(1, std::memory_order_relaxed);
        }
    }
    // What failed would fail again: without new writes the engine would ask
    // for it at every gap for ever, on an idle instance too (H6).
    known.failed = record.state == GatherState::kFailed;
    if (known.failed) known.writes_at = relation.writes_at;
    AddFinishedLocked(std::move(record));
    running_.reset();
    // After the results: a drop that met this hold or an earlier one takes
    // what was just stored for its relation with it.
    DrainForgetsLocked();
    assigned_.store(queue_.empty() ? kNoCore : next_core, std::memory_order_release);
    return true;
}

bool ColumnStatistics::TryGathered(catalog::Oid relation,
                                   std::optional<GatheredRelation>& out) const {
    LatchGuard hold(&latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    const auto it = relations_.find(relation);
    out = it == relations_.end() ? std::nullopt : std::optional<GatheredRelation>(it->second);
    return true;
}

void ColumnStatistics::AddFinishedLocked(GatherRecord record) {
    finished_.push_back(std::move(record));
    if (finished_.size() > kMaxFinished) finished_.pop_front();
}

void ColumnStatistics::ForgetLocked(catalog::Oid relation) {
    relations_.erase(relation);
    std::size_t bytes = bytes_.load(std::memory_order_relaxed);
    auto it = results_.lower_bound({relation, ColumnKey{}});
    while (it != results_.end() && it->first.first == relation) {
        bytes -= it->second->Bytes();
        it = results_.erase(it);
    }
    bytes_.store(bytes, std::memory_order_relaxed);
}

void ColumnStatistics::DrainForgetsLocked() {
    for (std::atomic<catalog::Oid>& owed : owed_forgets_) {
        const catalog::Oid relation = owed.load(std::memory_order_acquire);
        if (relation == 0) continue;
        // Kept for `Finish`, which would store the relation's results again.
        if (running_.has_value() && running_->request.relation == relation) continue;
        ForgetLocked(relation);
        owed.store(0, std::memory_order_release);
    }
}

void ColumnStatistics::Forget(catalog::Oid relation) noexcept {
    LatchGuard hold(&latch_, std::try_to_lock);
    // A gather of the relation may be past its last look at the catalog, and
    // its `Finish` would store what this forgets: the oid is then owed to it.
    if (hold.owns()) {
        ForgetLocked(relation);
        if (!running_.has_value() || running_->request.relation != relation) return;
    }
    for (std::atomic<catalog::Oid>& owed : owed_forgets_) {
        catalog::Oid none = 0;
        if (owed.compare_exchange_strong(none, relation, std::memory_order_acq_rel)) return;
    }
}

std::vector<ColumnStatistics::Row> ColumnStatistics::Results() const {
    LatchGuard hold(&latch_);
    std::vector<Row> rows;
    rows.reserve(results_.size());
    for (const auto& [key, statistic] : results_) rows.push_back({key.first, statistic});
    return rows;
}

std::vector<GatherRecord> ColumnStatistics::Gathers() const {
    LatchGuard hold(&latch_);
    std::vector<GatherRecord> out(finished_.begin(), finished_.end());
    if (running_.has_value()) {
        out.push_back(*running_);
        out.back().leaves_read = running_leaves_.load(std::memory_order_relaxed);
        out.back().slices = running_slices_.load(std::memory_order_relaxed);
    }
    for (const GatherRequest& request : queue_) {
        GatherRecord record;
        record.request = request;
        out.push_back(std::move(record));
    }
    return out;
}

}  // namespace kds::stats
