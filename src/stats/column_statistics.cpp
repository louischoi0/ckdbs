#include "kds/stats/column_statistics.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <mutex>

#include "kds/stats/relation_stats.hpp"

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

// ---- The objects -----------------------------------------------------------------

namespace {

Status Locked() {
    return Status::InvalidArgument(
        "the column's statistics are locked, by its own lock or its relation's; UNLOCK "
        "STATISTICS, or write FORCE");
}

const catalog::SysColumnRow* ColumnOf(std::span<const catalog::SysColumnRow> columns,
                                      const ColumnKey& key) {
    for (const catalog::SysColumnRow& row : columns) {
        if (!row.dropped() && ColumnKey{row.oid, row.generation} == key) return &row;
    }
    return nullptr;
}

// Lets go every version that is no statistic of `row` as it is now (R11).
void KeepWhatDescribes(ColumnObject& object, const catalog::SysColumnRow& row) {
    if (object.published != nullptr && !object.published->Describes(row)) {
        object.published.reset();
    }
    if (object.pending != nullptr && !object.pending->Describes(row)) object.pending.reset();
    std::erase_if(object.history, [&](const ColumnVersion& v) { return !v->Describes(row); });
}

bool HoldsAny(const ColumnObject& object) {
    return object.published != nullptr || object.pending != nullptr || !object.history.empty();
}

}  // namespace

std::size_t ColumnStatistics::BytesOf(const ColumnObject& object) noexcept {
    std::size_t bytes = 0;
    if (object.published != nullptr) bytes += object.published->bytes;
    if (object.pending != nullptr) bytes += object.pending->bytes;
    for (const ColumnVersion& v : object.history) bytes += v->bytes;
    return bytes;
}

ColumnVersion ColumnStatistics::Numbered(ColumnObject& object, ColumnStatistic stat) {
    stat.version = ++object.last_version;
    stat.bytes = stat.Bytes();
    return std::make_shared<const ColumnStatistic>(std::move(stat));
}

void ColumnStatistics::Publish(ColumnObject& object, ColumnVersion version,
                               std::uint64_t writes_at) {
    if (object.published != nullptr &&
        object.published->origin != StatisticsOrigin::kEngine) {
        object.history.push_back(std::move(object.published));
        while (object.history.size() > ManagedStatistics::kHistoryVersions) {
            object.history.pop_front();
        }
    }
    object.published = std::move(version);
    object.writes_at = writes_at;
}

ColumnObject ColumnStatistics::CopyLocked(catalog::Oid relation, const ColumnKey& column) const {
    const auto it = objects_.find({relation, column});
    if (it != objects_.end()) return it->second;
    ColumnObject made;
    made.relation = relation;
    made.column = column;
    return made;
}

Status ColumnStatistics::PutLocked(std::vector<ColumnObject>& changed) {
    const std::size_t held = bytes_.load(std::memory_order_relaxed);
    std::size_t bytes = held;
    for (const ColumnObject& object : changed) {
        const auto old = objects_.find({object.relation, object.column});
        if (old != objects_.end()) bytes -= BytesOf(old->second);
        bytes += BytesOf(object);
    }
    // An act that only gives up versions passes under any ceiling.
    if (bytes > kMaxBytes && bytes > held) {
        return Status::ResourceExhausted("the column statistics would pass their ceiling of " +
                                         std::to_string(kMaxBytes >> 20) + " MiB");
    }
    bool moved = false;
    for (ColumnObject& object : changed) {
        ColumnObject& held_now = objects_[{object.relation, object.column}];
        moved = moved || held_now.published != object.published;
        std::swap(held_now, object);
    }
    if (moved) PublishedMovedLocked();
    bytes_.store(bytes, std::memory_order_relaxed);
    return Status::OK();
}

StatusOr<std::size_t> ColumnStatistics::Do(Act act, catalog::Oid relation,
                                           std::span<const catalog::SysColumnRow> columns,
                                           bool any, bool force, bool relation_locked,
                                           std::size_t& bad) {
    std::vector<ColumnObject> changed;  // before the hold: what it frees outlives it
    Status none = Status::NotFound("the relation has no column to act on");
    LatchGuard hold(&latch_);
    DrainForgetsLocked();
    for (std::size_t i = 0; i < columns.size(); ++i) {
        ColumnObject object = CopyLocked(relation, {columns[i].oid, columns[i].generation});
        KeepWhatDescribes(object, columns[i]);
        Status nothing;
        switch (act) {
            case Act::kPublish:
            case Act::kDiscardPending:
                if (object.pending == nullptr) {
                    nothing = Status::NotFound("the column has no pending statistics");
                }
                break;
            case Act::kDelete:
                if (!HoldsAny(object)) {
                    nothing = Status::NotFound("the column has no statistics to delete");
                }
                break;
            case Act::kUnlock:
                if (!object.locked) {
                    nothing = Status::InvalidArgument("the column's own statistics are not locked");
                }
                break;
            case Act::kLock: break;
        }
        if (!nothing.ok()) {
            bad = i;
            if (!any) return nothing;
            none = nothing;
            continue;
        }
        const bool changes_published = act == Act::kPublish || act == Act::kDelete;
        if (changes_published && !force && (object.locked || relation_locked)) {
            bad = i;
            return Locked();
        }
        switch (act) {
            case Act::kPublish:
                Publish(object, std::exchange(object.pending, nullptr),
                        RelationStats::Written(relation));
                break;
            case Act::kDiscardPending: object.pending.reset(); break;
            case Act::kDelete:
                object.published.reset();
                object.pending.reset();
                object.history.clear();
                break;
            case Act::kLock: object.locked = true; break;
            case Act::kUnlock: object.locked = false; break;
        }
        changed.push_back(std::move(object));
    }
    if (changed.empty()) return none;  // `any`, and every column says the same
    const std::size_t acted = changed.size();
    if (Status s = PutLocked(changed); !s.ok()) return s;
    return acted;
}

StatusOr<std::uint64_t> ColumnStatistics::Store(catalog::Oid relation, ColumnStatistic stat,
                                                bool pending, bool force, bool relation_locked) {
    std::vector<ColumnObject> changed;
    LatchGuard hold(&latch_);
    DrainForgetsLocked();
    ColumnObject object = CopyLocked(relation, stat.column);
    if (!pending && !force && (object.locked || relation_locked)) return Locked();
    ColumnVersion version = Numbered(object, std::move(stat));
    const std::uint64_t number = version->version;
    if (pending) {
        object.pending = std::move(version);
    } else {
        Publish(object, std::move(version), RelationStats::Written(relation));
    }
    changed.push_back(std::move(object));
    if (Status s = PutLocked(changed); !s.ok()) return s;
    return number;
}

StatusOr<std::uint64_t> ColumnStatistics::Restore(catalog::Oid relation,
                                                  const catalog::SysColumnRow& column,
                                                  std::uint64_t version, bool force,
                                                  bool relation_locked) {
    std::vector<ColumnObject> changed;
    LatchGuard hold(&latch_);
    DrainForgetsLocked();
    ColumnObject object = CopyLocked(relation, {column.oid, column.generation});
    KeepWhatDescribes(object, column);
    ColumnVersion found;
    if (object.published != nullptr && object.published->version == version) {
        found = object.published;
    }
    for (const ColumnVersion& kept : object.history) {
        if (kept->version == version) found = kept;
    }
    if (found == nullptr) {
        return Status::NotFound("the column keeps no statistics version " +
                                std::to_string(version) + " (the last " +
                                std::to_string(ManagedStatistics::kHistoryVersions) +
                                " replaced are kept, the engine's own never)");
    }
    if (!force && (object.locked || relation_locked)) return Locked();
    ColumnVersion again = Numbered(object, *found);
    const std::uint64_t number = again->version;
    Publish(object, std::move(again), RelationStats::Written(relation));
    changed.push_back(std::move(object));
    if (Status s = PutLocked(changed); !s.ok()) return s;
    return number;
}

Status ColumnStatistics::CheckPublishable(catalog::Oid relation,
                                          std::span<const catalog::SysColumnRow> columns,
                                          bool force, bool relation_locked,
                                          std::size_t& bad) const {
    if (force) return Status::OK();
    LatchGuard hold(&latch_);
    for (std::size_t i = 0; i < columns.size(); ++i) {
        const auto it = objects_.find({relation, {columns[i].oid, columns[i].generation}});
        if (relation_locked || (it != objects_.end() && it->second.locked)) {
            bad = i;
            return Locked();
        }
    }
    return Status::OK();
}

void ColumnStatistics::TryPrune(catalog::Oid relation,
                                std::span<const catalog::SysColumnRow> columns) {
    std::vector<ColumnObject> gone;
    LatchGuard hold(&latch_, std::try_to_lock);
    if (!hold.owns()) return;
    std::size_t bytes = bytes_.load(std::memory_order_relaxed);
    bool moved = false;
    auto it = objects_.lower_bound({relation, ColumnKey{}});
    while (it != objects_.end() && it->first.first == relation) {
        ColumnObject& object = it->second;
        const catalog::SysColumnRow* row = ColumnOf(columns, object.column);
        bytes -= BytesOf(object);
        gone.push_back(object);
        if (row == nullptr) {
            moved = moved || object.published != nullptr;
            it = objects_.erase(it);
            continue;
        }
        KeepWhatDescribes(object, *row);
        moved = moved || object.published != gone.back().published;
        bytes += BytesOf(object);
        ++it;
    }
    bytes_.store(bytes, std::memory_order_relaxed);
    if (moved) PublishedMovedLocked();
}

// ---- The requests ----------------------------------------------------------------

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
                              const GatheredRelation& relation, std::uint32_t next_core,
                              bool relation_locked) {
    std::vector<ColumnObject> changed;  // before the hold: what it frees outlives it
    LatchGuard hold(&latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    const GatherRequest& request = record.request;
    const catalog::Oid oid = request.relation;
    GatheredRelation& known = relations_[oid];
    known.ended_ns = relation.ended_ns;
    // A `CANCEL` answered after the gather's last step still holds.
    if (record.state == GatherState::kPublished && cancelled(request.id)) {
        record.state = GatherState::kCancelled;
    }
    bool kept_off = false;  // nothing stored, and by a lock or an import alone
    if (record.state == GatherState::kPublished) {
        std::size_t passed = 0;
        for (ColumnStatistic& s : results) {
            ColumnObject object = CopyLocked(oid, s.column);
            const bool locked = object.locked || relation_locked;
            const bool imported = request.by_engine && object.published != nullptr &&
                                  object.published->origin == StatisticsOrigin::kImported;
            if (imported || (locked && !request.pending && !request.force)) {
                ++passed;
                continue;
            }
            ColumnVersion version = Numbered(object, std::move(s));
            if (request.pending) {
                object.pending = std::move(version);
            } else {
                Publish(object, std::move(version), relation.writes_at);
            }
            changed.push_back(std::move(object));
        }
        if (passed != 0) {
            record.detail = std::to_string(passed) + " of " + std::to_string(results.size()) +
                            " columns locked or imported meanwhile, and left as they were";
        }
        kept_off = changed.empty() && passed != 0;
        const Status put = PutLocked(changed);
        if (!put.ok() || kept_off) {
            record.state = GatherState::kFailed;
            if (!put.ok()) record.detail = put.message();
        } else {
            counters_.published.fetch_add(1, std::memory_order_relaxed);
        }
    }
    // What failed would fail again: without new writes the engine would ask
    // for it at every gap for ever, on an idle instance too (H6). What was
    // kept off is not asked for again while it is (`StaleColumns`).
    known.failed = record.state == GatherState::kFailed && !kept_off;
    known.writes_at = relation.writes_at;
    known.rows = relation.rows;
    AddFinishedLocked(record);  // copied: the caller reads the state settled on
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
    for (auto at = objects_.lower_bound({relation, ColumnKey{}});
         at != objects_.end() && at->first.first == relation; ++at) {
        if (!out.has_value()) out.emplace();
        out->columns.push_back(at->second);
    }
    return true;
}

void ColumnStatistics::AddFinishedLocked(GatherRecord record) {
    finished_.push_back(std::move(record));
    if (finished_.size() > kMaxFinished) finished_.pop_front();
}

void ColumnStatistics::ForgetLocked(catalog::Oid relation) {
    relations_.erase(relation);
    std::size_t bytes = bytes_.load(std::memory_order_relaxed);
    bool moved = false;
    auto it = objects_.lower_bound({relation, ColumnKey{}});
    while (it != objects_.end() && it->first.first == relation) {
        bytes -= BytesOf(it->second);
        moved = moved || it->second.published != nullptr;
        it = objects_.erase(it);
    }
    bytes_.store(bytes, std::memory_order_relaxed);
    if (moved) PublishedMovedLocked();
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
    std::vector<Row> rows;
    std::uint64_t moves = 0;
    (void)Published(/*wait=*/true, &rows, &moves);
    return rows;
}

bool ColumnStatistics::Published(bool wait, std::vector<Row>* out, std::uint64_t* moves) const {
    LatchGuard hold = wait ? LatchGuard(&latch_) : LatchGuard(&latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    out->clear();
    for (const auto& [key, object] : objects_) {
        if (object.published != nullptr) out->push_back({key.first, object.published});
    }
    *moves = published_moves_.load(std::memory_order_relaxed);
    return true;
}

std::vector<ColumnObject> ColumnStatistics::Objects() const {
    LatchGuard hold(&latch_);
    std::vector<ColumnObject> out;
    out.reserve(objects_.size());
    for (const auto& [key, object] : objects_) out.push_back(object);
    return out;
}

// ---- Across a clean shutdown -------------------------------------------------------
//
// One stream: a version byte, a count of objects, then each object's key,
// lock and counter and its versions, published, pending and replaced in the
// history's order. Little-endian, every length before its bytes, and nothing
// read past the end.

namespace {

constexpr std::uint8_t kStreamVersion = 1;

class Writer {
public:
    template <typename T>
    void Put(T value) {
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            out.push_back(static_cast<std::byte>(static_cast<std::uint64_t>(value) >> (8 * i)));
        }
    }
    void Put(double value) { Put(std::bit_cast<std::uint64_t>(value)); }
    void Put(const std::string& text) {
        Put(static_cast<std::uint32_t>(text.size()));
        const auto bytes = std::as_bytes(std::span(text));
        out.insert(out.end(), bytes.begin(), bytes.end());
    }
    void Put(const parser::AstValue& value) {
        Put(static_cast<std::uint8_t>(value.type));
        Put(value.scale);
        Put(value.int_val);
        Put(value.dec_hi);
        Put(value.str_val);
        Put(value.raw_int_text);
    }
    void Put(const ColumnStatistic& s, std::uint8_t state) {
        Put(state);
        Put(s.type_val);
        Put(s.type_len);
        Put(s.version);
        Put(s.gather_id);
        Put(static_cast<std::uint8_t>(s.origin));
        Put(s.made_us);
        Put(s.leaves_read);
        Put(s.leaves);
        Put(s.rows_read);
        Put(s.nulls);
        Put(s.spilled);
        Put(s.rows);
        Put(s.distinct);
        Put(static_cast<std::uint32_t>(s.common.size()));
        for (const ColumnStatistic::Common& c : s.common) {
            Put(c.value);
            Put(c.rows);
        }
        Put(static_cast<std::uint32_t>(s.bounds.size()));
        for (const parser::AstValue& b : s.bounds) Put(b);
    }
    std::vector<std::byte> out;
};

class Reader {
public:
    explicit Reader(std::span<const std::byte> bytes) : left_(bytes) {}
    bool ok() const noexcept { return ok_; }
    bool done() const noexcept { return ok_ && left_.empty(); }
    template <typename T>
    void Get(T& value) {
        std::uint64_t v = 0;
        if (left_.size() < sizeof(T)) return Fail();
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            v |= std::to_integer<std::uint64_t>(left_[i]) << (8 * i);
        }
        value = static_cast<T>(v);
        left_ = left_.subspan(sizeof(T));
    }
    void Get(double& value) {
        std::uint64_t bits = 0;
        Get(bits);
        value = std::bit_cast<double>(bits);
    }
    void Get(std::string& text) {
        std::uint32_t size = 0;
        Get(size);
        if (!ok_ || left_.size() < size) return Fail();
        text.assign(reinterpret_cast<const char*>(left_.data()), size);
        left_ = left_.subspan(size);
    }
    void Get(parser::AstValue& value) {
        std::uint8_t type = 0;
        Get(type);
        if (type > static_cast<std::uint8_t>(parser::ValueType::kVector)) return Fail();
        value.type = static_cast<parser::ValueType>(type);
        Get(value.scale);
        Get(value.int_val);
        Get(value.dec_hi);
        Get(value.str_val);
        Get(value.raw_int_text);
    }
    void Get(ColumnStatistic& s) {
        Get(s.type_val);
        Get(s.type_len);
        Get(s.version);
        Get(s.gather_id);
        std::uint8_t origin = 0;
        Get(origin);
        if (!IsStatisticsOrigin(origin)) return Fail();
        s.origin = static_cast<StatisticsOrigin>(origin);
        Get(s.made_us);
        Get(s.leaves_read);
        Get(s.leaves);
        Get(s.rows_read);
        Get(s.nulls);
        Get(s.spilled);
        Get(s.rows);
        Get(s.distinct);
        std::uint32_t n = 0;
        Get(n);
        while (ok_ && n-- > 0) {
            ColumnStatistic::Common& c = s.common.emplace_back();
            Get(c.value);
            Get(c.rows);
        }
        Get(n);
        while (ok_ && n-- > 0) Get(s.bounds.emplace_back());
    }

private:
    void Fail() {
        ok_ = false;
        left_ = {};
    }
    std::span<const std::byte> left_;
    bool ok_ = true;
};

}  // namespace

std::vector<catalog::SysStatisticsRow> ColumnStatistics::Export(const ColumnsOf& columns) const {
    std::vector<ColumnObject> kept;
    catalog::Oid relation = 0;
    std::optional<std::vector<catalog::SysColumnRow>> now;
    for (ColumnObject& object : Objects()) {  // by relation
        if (object.relation != relation) {
            relation = object.relation;
            now = columns(relation);
        }
        const catalog::SysColumnRow* row =
            now.has_value() ? ColumnOf(*now, object.column) : nullptr;
        if (row == nullptr) continue;
        KeepWhatDescribes(object, *row);
        // One with nothing left but its counter too: versions only grow (CY-R6).
        if (HoldsAny(object) || object.locked || object.last_version != 0) {
            kept.push_back(std::move(object));
        }
    }
    std::vector<catalog::SysStatisticsRow> rows;
    if (kept.empty()) return rows;

    Writer w;
    w.Put(kStreamVersion);
    w.Put(static_cast<std::uint32_t>(kept.size()));
    for (const ColumnObject& object : kept) {
        w.Put(object.relation);
        w.Put(object.column.oid);
        w.Put(object.column.generation);
        w.Put(static_cast<std::uint8_t>(object.locked));
        w.Put(object.last_version);
        w.Put(static_cast<std::uint8_t>((object.published != nullptr) +
                                        (object.pending != nullptr) + object.history.size()));
        if (object.published != nullptr) w.Put(*object.published, catalog::kStatisticsPublished);
        if (object.pending != nullptr) w.Put(*object.pending, catalog::kStatisticsPending);
        for (const ColumnVersion& v : object.history) w.Put(*v, catalog::kStatisticsReplaced);
    }
    for (std::size_t at = 0; at < w.out.size(); at += catalog::SysStatisticsRow::kPieceBytes) {
        catalog::SysStatisticsRow row{};
        row.kind = catalog::kStatisticsColumns;
        row.count = rows.size();
        row.rows = w.out.size();
        std::memcpy(row.piece.data(), w.out.data() + at,
                    std::min(row.piece.size(), w.out.size() - at));
        rows.push_back(row);
    }
    return rows;
}

bool ColumnStatistics::Load(std::span<const catalog::SysStatisticsRow> rows) {
    // The chain keeps no row order: each piece says its place.
    std::vector<const catalog::SysStatisticsRow*> pieces;
    for (const catalog::SysStatisticsRow& row : rows) {
        if (row.kind == catalog::kStatisticsColumns) pieces.push_back(&row);
    }
    std::sort(pieces.begin(), pieces.end(),
              [](const auto* a, const auto* b) { return a->count < b->count; });
    std::map<Key, ColumnObject> loaded;
    std::size_t bytes = 0;
    std::uint64_t last_gather = 0;
    bool whole = true;
    if (!pieces.empty()) {
        constexpr std::size_t kPiece = catalog::SysStatisticsRow::kPieceBytes;
        const std::uint64_t size = pieces.front()->rows;
        std::vector<std::byte> stream;
        stream.reserve(pieces.size() * kPiece);
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            whole = whole && pieces[i]->count == i && pieces[i]->rows == size;
            stream.insert(stream.end(), pieces[i]->piece.begin(), pieces[i]->piece.end());
        }
        whole = whole && size <= stream.size() && stream.size() - size < kPiece;
        if (whole) stream.resize(size);
        Reader r(stream);
        std::uint8_t version = 0;
        std::uint32_t n = 0;
        r.Get(version);
        r.Get(n);
        whole = whole && version == kStreamVersion;
        while (whole && r.ok() && n-- > 0) {
            ColumnObject object;
            std::uint8_t locked = 0;
            std::uint8_t versions = 0;
            r.Get(object.relation);
            r.Get(object.column.oid);
            r.Get(object.column.generation);
            r.Get(locked);
            r.Get(object.last_version);
            r.Get(versions);
            object.locked = locked != 0;
            object.writes_at = RelationStats::Written(object.relation);
            while (r.ok() && versions-- > 0) {
                std::uint8_t state = 0;
                ColumnStatistic s;
                s.column = object.column;
                r.Get(state);
                r.Get(s);
                s.bytes = s.Bytes();
                last_gather = std::max(last_gather, s.gather_id);
                auto held = std::make_shared<const ColumnStatistic>(std::move(s));
                if (state == catalog::kStatisticsPublished) {
                    object.published = std::move(held);
                } else if (state == catalog::kStatisticsPending) {
                    object.pending = std::move(held);
                } else {
                    object.history.push_back(std::move(held));
                }
            }
            bytes += BytesOf(object);
            const Key key{object.relation, object.column};
            loaded.insert_or_assign(key, std::move(object));
        }
        whole = whole && r.done();
    }
    if (!whole) {
        loaded.clear();
        bytes = 0;
        last_gather = 0;
    }
    LatchGuard hold(&latch_);
    if (!loaded.empty() || !objects_.empty()) PublishedMovedLocked();
    objects_ = std::move(loaded);
    bytes_.store(bytes, std::memory_order_relaxed);
    next_id_ = std::max(next_id_, last_gather + 1);  // an object's gather stays its own
    return whole;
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
