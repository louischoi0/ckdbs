#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/oid.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/parser/ast.hpp"
#include "kds/stats/managed_statistics.hpp"

// **Column statistics, and the requests that gather them** (PLAN-AE-002-S1,
// -S2; `docs/spec/plan-stats.md` §10; work order `instructions/v3.7.0/
// workorder-plan-ae-002-column-statistics-behind-the-workload.md`). One store
// for the instance: what is asked for, what was gathered, and which core the
// one gather in progress runs on. The gather is `exec::ColumnGather`; the
// slices that drive it are `CommandDispatcher::TickColumnGather`'s.
//
// **A column's object is what a relation's is** (`managed_statistics.hpp`): a
// published version, a pending one, the replaced versions (the last eight, the
// engine's own never among them, Q14), a lock and a version counter that only
// grows. **A version speaks for one column definition** (R11,
// `[quiet-wrong]`): keyed by the column's oid and generation and carrying its
// type, it is no statistic of a column whose type has moved (`Describes`),
// which every reader and every act asks; nothing else has to be told of an
// `ALTER`. Memory during a run; a clean shutdown writes the store beside the
// relations' (`Export`) and the next mount reads it back (`Load`).
//
// **Who reads a version**: `sys.column_statistics`, and the join planner's cost
// model off the snapshot `PlanStats` publishes (`Published`; S3), never off
// this store. Nothing that runs a statement reads one.
//
// ---- The latch protocol --------------------------------------------------
//
// One latch over the queue, the finished requests and the objects. A
// statistics statement and a view's copy take it; **a reactor's tick
// only tries it** (`docs/rules/rules.md` §3a) and leaves a busy one to its
// next turn, and so does a relation's drop, whose oid is then kept in
// `owed_forgets_` for the next holder. Nothing is read, sorted or decoded
// under it. It is a leaf: nothing holding it asks for another latch. What
// publishes over a version or takes one away is called under the relation
// store's latch, which its `relation_locked` was read under
// (`ManagedStatistics::WithLockState`).
//
// **What a core reads with no latch**: `assigned_`, one acquire load a tick -
// the whole of what an instance with nothing to gather pays (R7) - and the
// setting. The request in progress is its core's alone: the store hands it
// out under the latch (`Take`) and takes its result back under it (`Finish`).

namespace kds::stats {

// **Who updates a column statistic** (`statistics_update`; R13): the engine
// by itself, or a user's statement alone.
enum class StatisticsUpdate : std::uint8_t { kAuto = 0, kManual = 1 };
const char* StatisticsUpdateName(StatisticsUpdate value) noexcept;
std::optional<StatisticsUpdate> ParseStatisticsUpdate(std::string_view text) noexcept;

// A column as a statistic is keyed (R11): never by name or position. A slot
// taken again by `ADD COLUMN` keeps the oid and moves the generation.
struct ColumnKey {
    catalog::Oid oid = 0;
    std::uint32_t generation = 0;
    friend auto operator<=>(const ColumnKey&, const ColumnKey&) = default;
};

// One version of one column's statistic, off a sample of the relation's leaves.
struct ColumnStatistic {
    ColumnKey column;
    // The type its values are of, as `SysColumnRow` spells one.
    std::uint32_t type_val = 0;
    std::uint32_t type_len = 0;
    std::uint64_t version = 0;    // only grows, per column (CY-R6)
    std::uint64_t gather_id = 0;  // 0 for an imported one
    StatisticsOrigin origin = StatisticsOrigin::kGathered;  // who made it (R6)
    std::int64_t made_us = 0;
    // The sample's coverage (R6): leaves read of the leaves estimated.
    std::uint64_t leaves_read = 0;
    double leaves = 0;
    // The sample's live rows, and of them the NULLs and the values kept in
    // the var-heap, which are counted and not read (CY-Q6).
    std::uint64_t rows_read = 0;
    std::uint64_t nulls = 0;
    std::uint64_t spilled = 0;
    double rows = 0;  // the relation's, estimated
    // Distinct values of the relation, estimated from the inline ones read;
    // exact for a relation read whole.
    double distinct = 0;
    // The commonest values and how many sampled rows hold each, the most
    // first; every value where the sample holds no more than the list does.
    struct Common {
        parser::AstValue value;
        std::uint64_t rows = 0;
    };
    std::vector<Common> common;
    // An equi-depth histogram's bounds over the values `common` leaves out,
    // ascending; empty for a type with no range to price (CY-Q6).
    std::vector<parser::AstValue> bounds;

    std::size_t bytes = 0;  // `Bytes()` as it was stored
    std::size_t Bytes() const noexcept;
    // Whether this is a statistic of `row` as it is defined now (R11).
    bool Describes(const catalog::SysColumnRow& row) const noexcept {
        return !row.dropped() && column == ColumnKey{row.oid, row.generation} &&
               type_val == row.type_val && type_len == row.len;
    }
};
using ColumnVersion = std::shared_ptr<const ColumnStatistic>;

// A column's object, as the views and the shutdown read it.
struct ColumnObject {
    catalog::Oid relation = 0;
    ColumnKey column;
    ColumnVersion published;
    ColumnVersion pending;
    std::deque<ColumnVersion> history;  // oldest first
    bool locked = false;
    std::uint64_t last_version = 0;
    // The relation's counted writes the published version is taken to know of:
    // a gather's as it began, any other's as it was put there.
    std::uint64_t writes_at = 0;
};

struct GatherRequest {
    std::uint64_t id = 0;
    catalog::Oid relation = 0;
    std::vector<ColumnKey> columns;
    bool by_engine = false;
    bool pending = false;  // stored beside the published version, not over it
    bool force = false;    // over a lock
    std::int64_t requested_us = 0;
};

enum class GatherState : std::uint8_t {
    kQueued,
    kRunning,
    kPublished,
    kCancelled,
    kNoQuietTime,  // the instance stayed busy: nothing published (R4)
    kFailed,
};
const char* GatherStateName(GatherState state) noexcept;

struct GatherRecord {
    GatherRequest request;
    GatherState state = GatherState::kQueued;
    std::optional<std::uint32_t> core;
    std::uint64_t leaves_read = 0;
    double leaves = 0;
    std::uint64_t slices = 0;
    std::int64_t finished_us = 0;
    std::string detail;
};

// What the engine's own look at a relation needs of its last gather (Q12).
struct GatheredRelation {
    std::uint64_t writes_at = 0;  // the relation's counted writes as it began
    double rows = 0;              // estimated
    std::uint64_t ended_ns = 0;   // the last try's end, published or not; 0 for none
    bool failed = false;          // the last try: due again by new writes alone
    // The relation's objects, for the look; the store keeps none here.
    std::vector<ColumnObject> columns;
};

class ColumnStatistics {
public:
    static constexpr std::size_t kMaxQueued = 64;
    static constexpr std::size_t kMaxFinished = 64;
    // The results' ceiling (CY-Q22 (a)): a gather past it publishes nothing.
    // A column's statistic is some 25 KiB, and up to some 430 KiB for a
    // `varchar(4096)`, whose 100 common values are kept whole.
    static constexpr std::size_t kMaxBytes = 16u << 20;
    static constexpr std::uint32_t kNoCore = 0xFFFFFFFFu;

    ColumnStatistics() = default;
    ColumnStatistics(const ColumnStatistics&) = delete;
    ColumnStatistics& operator=(const ColumnStatistics&) = delete;

    StatisticsUpdate update() const noexcept { return update_.load(std::memory_order_relaxed); }
    void set_update(StatisticsUpdate v) noexcept { update_.store(v, std::memory_order_relaxed); }

    // Whether some reactor's tick drives gathers here. Off until the instance
    // says so, and off for good at `wal_drain_interval_us = 0`, whose tick it
    // is: a request would wait for ever and is refused instead.
    bool driven() const noexcept { return driven_.load(std::memory_order_relaxed); }
    void set_driven(bool on) noexcept { driven_.store(on, std::memory_order_relaxed); }

    // ---- Requests ---------------------------------------------------------

    // Queues a request and answers its id; `core` runs it where nothing is
    // running. `ResourceExhausted` past `kMaxQueued`, or for a user's request
    // past the results' ceiling.
    StatusOr<std::uint64_t> Request(GatherRequest request, std::uint32_t core);
    // The engine's own: tried, and nothing where a gather runs or is queued.
    bool TryRequestIdle(GatherRequest request, std::uint32_t core);
    // A queued request goes; the running one ends at its next tick.
    Status Cancel(std::uint64_t id, std::int64_t now_us);

    // ---- The assigned core's side -------------------------------------------

    bool AssignedTo(std::uint32_t core) const noexcept {
        // Acquire: what `Finish` and `Request` wrote for this core is seen.
        return assigned_.load(std::memory_order_acquire) == core;
    }
    // Whether anything runs or waits: one load.
    bool idle() const noexcept {
        return assigned_.load(std::memory_order_relaxed) == kNoCore;
    }
    // The next request for `core` to run. The engine's own are dropped where
    // the setting is `manual`. False where the latch was met, or nothing is
    // left, which unassigns the core.
    bool Take(std::uint32_t core, std::int64_t now_us, GatherRequest& out);
    bool cancelled(std::uint64_t id) const noexcept {
        return cancel_.load(std::memory_order_relaxed) == id;
    }
    void Progress(std::uint64_t leaves_read, std::uint64_t slices) noexcept {
        running_leaves_.store(leaves_read, std::memory_order_relaxed);
        running_slices_.store(slices, std::memory_order_relaxed);
    }
    // The running gather's end: its record, its results where it published,
    // and `next_core` for what is queued behind it. False where the latch was
    // met: nothing was taken, and the caller asks again. A locked column is
    // passed by unless the request says `FORCE` or `PENDING`, and an imported
    // one by the engine's gather (R15, Q14).
    bool Finish(GatherRecord& record, std::vector<ColumnStatistic>& results,
                const GatheredRelation& relation, std::uint32_t next_core,
                bool relation_locked = false);
    // What the relation no longer has goes: called under its `IS`, so no
    // `ALTER` is in the middle. Tried, and left to the next gather.
    void TryPrune(catalog::Oid relation, std::span<const catalog::SysColumnRow> columns);

    // ---- An operator's acts (S2) ------------------------------------------------
    //
    // Each over `columns` whole or refused with nothing done, `bad` then the
    // place of the column at fault; `any`, `ALL COLUMNS`' reading, passes by
    // the ones with nothing to act on and is refused only where every one is.
    // Answers how many were acted on.
    enum class Act : std::uint8_t { kPublish, kDiscardPending, kLock, kUnlock, kDelete };
    StatusOr<std::size_t> Do(Act act, catalog::Oid relation,
                             std::span<const catalog::SysColumnRow> columns, bool any, bool force,
                             bool relation_locked, std::size_t& bad);
    // An `IMPORT`'s version, numbered here.
    StatusOr<std::uint64_t> Store(catalog::Oid relation, ColumnStatistic stat, bool pending,
                                  bool force, bool relation_locked);
    // A replaced version, or the published one, published again as a new one.
    StatusOr<std::uint64_t> Restore(catalog::Oid relation, const catalog::SysColumnRow& column,
                                    std::uint64_t version, bool force, bool relation_locked);
    // The lock's refusal for a gather about to be queued; OK with `force`.
    Status CheckPublishable(catalog::Oid relation, std::span<const catalog::SysColumnRow> columns,
                            bool force, bool relation_locked, std::size_t& bad) const;

    // ---- Across a clean shutdown (`plan-stats.md` PS15, PS16) ---------------------
    //
    // The store as rows of `sys.statistics`: one stream of bytes, numbered
    // pieces of it a row (`SysStatisticsRow::piece`). `columns` answers a
    // relation's columns now, nullopt for one that is gone: what they no
    // longer have is not written. No statement and no gather is running.
    using ColumnsOf = std::function<std::optional<std::vector<catalog::SysColumnRow>>(
        catalog::Oid)>;
    std::vector<catalog::SysStatisticsRow> Export(const ColumnsOf& columns) const;
    // Replaces the store by what a mount's rows hold, every other kind of row
    // passed by. False, and an empty store, where the stream does not read whole.
    bool Load(std::span<const catalog::SysStatisticsRow> rows);

    // ---- The engine's look (Q12) ----------------------------------------------

    // False where the latch was met. `out` is empty for a relation never tried
    // and holding no object.
    bool TryGathered(catalog::Oid relation, std::optional<GatheredRelation>& out) const;

    // ---- Readers and DDL ----------------------------------------------------

    // A relation's drop (DL-Q19): waits for nothing.
    void Forget(catalog::Oid relation) noexcept;
    // Every published version.
    struct Row {
        catalog::Oid relation = 0;
        ColumnVersion statistic;
    };
    std::vector<Row> Results() const;
    // How many times the published versions have changed, any of them: one load
    // tells the planner's steward whether its snapshot has them.
    std::uint64_t published_moves() const noexcept {
        return published_moves_.load(std::memory_order_acquire);
    }
    // The published versions, by relation and column, and the count they stand
    // at. Tried with `wait` false: false, and `out` untouched, where the latch
    // was met.
    bool Published(bool wait, std::vector<Row>* out, std::uint64_t* moves) const;
    // Every object, by relation and column.
    std::vector<ColumnObject> Objects() const;
    // Finished ones oldest first, then the running one, then the queue.
    std::vector<GatherRecord> Gathers() const;

    // ---- Counters (`sys.meta`) ------------------------------------------------

    struct Counters {
        std::atomic<std::uint64_t> requested{0};
        std::atomic<std::uint64_t> requested_by_engine{0};
        std::atomic<std::uint64_t> published{0};
        std::atomic<std::uint64_t> slices{0};
        std::atomic<std::uint64_t> slice_ns{0};
        std::atomic<std::uint64_t> slice_ns_max{0};
        std::atomic<std::uint64_t> leaves{0};
        std::atomic<std::uint64_t> warm_reads{0};  // pages a slice did not wait for
        std::atomic<std::uint64_t> looks{0};
        // Looks that found the instance busy, by what they found
        // (`server::GatherLook::Found`'s order after `kQuiet`).
        std::array<std::atomic<std::uint64_t>, 7> gave_way{};
    };
    Counters& counters() noexcept { return counters_; }
    const Counters& counters() const noexcept { return counters_; }
    std::size_t bytes() const noexcept { return bytes_.load(std::memory_order_relaxed); }

    // The latch, for the contract suite to hold.
    Latch* LatchForTest() const noexcept { return &latch_; }

private:
    void AddFinishedLocked(GatherRecord record);
    void ForgetLocked(catalog::Oid relation);
    void DrainForgetsLocked();
    GatherRequest& EnqueueLocked(GatherRequest request, std::uint32_t core);
    using Key = std::pair<catalog::Oid, ColumnKey>;
    // A copy of the object to change, a new one where there is none.
    ColumnObject CopyLocked(catalog::Oid relation, const ColumnKey& column) const;
    // `version` becomes the published one of `object`, the version it replaces
    // entering the history unless the engine made it (Q14).
    static void Publish(ColumnObject& object, ColumnVersion version, std::uint64_t writes_at);
    static ColumnVersion Numbered(ColumnObject& object, ColumnStatistic stat);
    static std::size_t BytesOf(const ColumnObject& object) noexcept;
    // Puts `changed` in place of what the store holds, or refuses with nothing
    // done where that would pass the ceiling. What it replaces is left in
    // `changed`, to be freed after the latch.
    Status PutLocked(std::vector<ColumnObject>& changed);
    void PublishedMovedLocked() noexcept {
        published_moves_.fetch_add(1, std::memory_order_release);
    }

    mutable Latch latch_{LatchKind::kStatsRing};
    std::deque<GatherRequest> queue_;
    std::optional<GatherRecord> running_;
    std::deque<GatherRecord> finished_;
    std::map<Key, ColumnObject> objects_;
    std::map<catalog::Oid, GatheredRelation> relations_;
    std::uint64_t next_id_ = 1;

    std::atomic<StatisticsUpdate> update_{StatisticsUpdate::kAuto};
    std::atomic<bool> driven_{false};
    std::atomic<std::uint32_t> assigned_{kNoCore};
    std::atomic<std::uint64_t> cancel_{0};
    std::atomic<std::uint64_t> running_leaves_{0};
    std::atomic<std::uint64_t> running_slices_{0};
    std::atomic<std::size_t> bytes_{0};
    std::atomic<std::uint64_t> published_moves_{0};
    // Drops that met the latch held; one past the array costs its relation's
    // rows until the stop, which no reader can name.
    std::array<std::atomic<catalog::Oid>, 16> owed_forgets_{};
    Counters counters_;
};

}  // namespace kds::stats
