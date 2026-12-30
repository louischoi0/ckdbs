// **Column statistics gathered behind the workload** (PLAN-AE-002-S1;
// `docs/spec/plan-stats.md` §10; work order `instructions/v3.7.0/
// workorder-plan-ae-002-column-statistics-behind-the-workload.md`). What this
// file pins: a sample's figures against a count; that a step gives way to
// every signal of a busy instance and holds nothing once it returns; that a
// refused read of a step is seen by no statement; what `statistics_update`
// admits; and each statement's refusals. The gather's no-wait cells are
// `statistics_no_wait_contract_test.cpp`'s.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "frame_budget_override.hpp"
#include "kds/exec/column_gather.hpp"
#include "kds/sched/checkpoint_census.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/sched/disk_queue.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/gather_look.hpp"
#include "kds/stats/column_statistics.hpp"
#include "kds/stats/plan_stats.hpp"
#include "kds/stats/relation_stats.hpp"
#include "kds/storage/miss_refusal.hpp"
#include "lock_family_fixture.hpp"
#include "sim/instance.hpp"

namespace kds::server {
namespace {

using stats::ColumnStatistic;
using stats::GatherRecord;
using stats::GatherState;
using stats::StatisticsUpdate;

constexpr std::uint64_t kMs = 1'000'000;

// A disk queue whose counts the cell sets: requests in flight, or none.
class CountedDiskQueue final : public sched::DiskQueue {
public:
    Ticket SubmitWarm(PageId, std::uint32_t) override { return Ticket(); }
    bool completes_later() const noexcept override { return false; }
    const char* backend() const noexcept override { return "counted"; }
    void SetInFlight(bool on) {
        submitted_.store(completed_.load() + (on ? 1 : 0));
    }
};

class ColumnGatherTest : public LockFamilyTest {
protected:
    void SetUp() override {
        sched::CoreLoad::SetCores(0);
        stats::RelationStats::ResetForTest();
        LockFamilyTest::SetUp();
        clock_.Advance(kMs);  // zero reads as "no window yet"
        dispatcher_->set_plan_stats(&plan_);  // the statistics statements' gate
        store().set_driven(true);
        store().set_update(StatisticsUpdate::kManual);
    }
    void TearDown() override {
        dispatcher_->set_plan_stats(nullptr);
        sched::CoreLoad::SetCores(0);
        LockFamilyTest::TearDown();
    }

    stats::PlanStats plan_{1};
    stats::ColumnStatistics& store() { return dispatcher_->column_statistics(); }

    void Ok(const std::string& sql) {
        const std::string out = Local(sql);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql.substr(0, 120) << " -> " << out;
    }
    Status Refusal(const std::string& sql) {
        const DispatchOutcome out = dispatcher_->Dispatch(sql);
        EXPECT_EQ(out.response.rfind("ERR", 0), 0u) << sql << " -> " << out.response;
        return out.status;
    }
    // Rows `from`..`to`, each `(i, <rest(i)>)`.
    void Fill(const std::string& table, int from, int to,
              const std::function<std::string(int)>& rest) {
        std::string sql;
        for (int i = from; i <= to; ++i) {
            sql += sql.empty() ? "INSERT INTO " + table + " VALUES " : ", ";
            sql += "(" + std::to_string(i) + ", " + rest(i) + ")";
            if ((i - from) % 200 == 199 || i == to) {
                Ok(sql);
                sql.clear();
            }
        }
    }
    catalog::Oid OidOf(const std::string& name) {
        auto oid = boot_->catalog.ResolveRelation("", name, catalog::kNamespacePublic, 0, nullptr);
        EXPECT_TRUE(oid.ok()) << name;
        return oid.ok() ? oid.value() : 0;
    }

    // One tick of the core's drain, `ms` later.
    void Tick(std::uint64_t ms = 20) {
        clock_.Advance(ms * kMs);
        (void)wal_->DrainOnce();
        dispatcher_->TickColumnGather(*scheduler_);
        scheduler_->RunOnce();
    }
    // Ticks until nothing runs or waits; the last gather's record.
    GatherRecord Settle(int most = 20000) {
        for (int i = 0; i < most && !store().idle(); ++i) Tick();
        EXPECT_TRUE(store().idle()) << "a gather was still going after " << most << " ticks";
        const std::vector<GatherRecord> all = store().Gathers();
        EXPECT_FALSE(all.empty());
        return all.empty() ? GatherRecord{} : all.back();
    }
    std::uint64_t Steps() { return store().counters().slices.load(); }
    // Ticks until the gather has taken `n` steps.
    void RunSteps(std::uint64_t n) {
        const std::uint64_t until = Steps() + n;
        for (int i = 0; i < 1000 && Steps() < until; ++i) Tick();
        ASSERT_GE(Steps(), until);
    }
    // A column's published statistic by its name.
    std::shared_ptr<const ColumnStatistic> Of(const std::string& table,
                                              const std::string& column) {
        const catalog::Oid oid = OidOf(table);
        auto access = boot_->catalog.InitTableAccess(oid);
        EXPECT_TRUE(access.ok());
        for (const catalog::SysColumnRow& c : access.value()->schema.columns) {
            if (c.dropped() || catalog::NameView(c.name) != column) continue;
            for (const auto& row : store().Results()) {
                if (row.relation == oid && row.statistic->column.oid == c.oid) {
                    return row.statistic;
                }
            }
        }
        return nullptr;
    }
};

// ---- What a sample says, against a count --------------------------------------

TEST_F(ColumnGatherTest, ARelationReadWholeIsCountedExactly) {
    Ok("CREATE TABLE s (id int64, n int64 NULL, c char(8), w varchar(16), d decimal(38,2), "
       "f float64, b bool, day date) BTREE");
    const std::string spilled(400, 'z');
    Fill("s", 1, 300, [&](int i) {
        return (i % 10 == 0 ? std::string("NULL") : std::to_string(i % 7)) + ", 'c" +
               std::to_string(i % 3) + "', '" +
               (i % 50 == 0 ? spilled + std::to_string(i) : "w" + std::to_string(i % 5)) + "', " +
               std::to_string(i % 4) + ".25, " + std::to_string(i % 6) + ".5, " +
               (i % 2 == 0 ? "1" : "0") + ", '2026-01-0" + std::to_string(1 + i % 9) + "'";
    });
    Ok("DELETE FROM s WHERE id <= 20");
    const std::string queued = Local("GATHER STATISTICS ON s ALL COLUMNS");
    ASSERT_EQ(queued, "QUEUED GATHER id=1 relation=s columns=8");
    EXPECT_EQ(store().Results().size(), 0u) << "the statement ran no step";
    const GatherRecord done = Settle();
    ASSERT_EQ(done.state, GatherState::kPublished) << done.detail;

    const auto id = Of("s", "id");
    ASSERT_NE(id, nullptr);
    EXPECT_EQ(id->rows_read, 280u) << "a deleted row is no row";
    EXPECT_EQ(id->rows, 280.0);
    EXPECT_EQ(static_cast<double>(id->leaves_read), id->leaves);
    EXPECT_EQ(id->distinct, 280.0);
    EXPECT_TRUE(id->common.empty()) << "no value of a unique column is common";
    ASSERT_EQ(id->bounds.size(), 101u);
    EXPECT_EQ(id->bounds.front().int_val, 21);
    EXPECT_EQ(id->bounds.back().int_val, 300);
    EXPECT_NEAR(static_cast<double>(id->bounds[50].int_val), 160.0, 3.0) << "equi-depth";

    const auto n = Of("s", "n");
    ASSERT_NE(n, nullptr);
    EXPECT_EQ(n->nulls, 28u);
    EXPECT_EQ(n->distinct, 7.0);
    ASSERT_EQ(n->common.size(), 7u);
    std::uint64_t counted = 0;
    for (std::size_t i = 0; i < n->common.size(); ++i) {
        std::uint64_t want = 0;
        for (int k = 21; k <= 300; ++k) want += k % 10 != 0 && k % 7 == n->common[i].value.int_val;
        EXPECT_EQ(n->common[i].rows, want);
        if (i > 0) {
            EXPECT_GE(n->common[i - 1].rows, n->common[i].rows) << "the most first";
        }
        counted += n->common[i].rows;
    }
    EXPECT_EQ(counted, 252u);
    EXPECT_TRUE(n->bounds.empty()) << "nothing is left for the histogram";

    EXPECT_EQ(Of("s", "c")->distinct, 3.0);
    EXPECT_EQ(Of("s", "w")->spilled, 6u) << "a spilled value is counted, not read";
    EXPECT_EQ(Of("s", "w")->distinct, 5.0);
    EXPECT_TRUE(Of("s", "w")->bounds.empty());
    EXPECT_EQ(Of("s", "d")->distinct, 4.0);
    EXPECT_EQ(Of("s", "f")->distinct, 6.0);
    EXPECT_EQ(Of("s", "b")->distinct, 2.0);
    EXPECT_EQ(Of("s", "day")->distinct, 9.0);

    const std::string view = Local(
        "SELECT name, column, gathered_by, rows, nulls, distinct_values, common, buckets "
        "FROM sys.column_statistics");
    EXPECT_NE(view.find("s,id,user,280,0,280,0,100"), std::string::npos) << view;
    EXPECT_NE(view.find("s,n,user,280,28,7,7,0"), std::string::npos) << view;
}

TEST_F(ColumnGatherTest, TwoHundredLeavesOfALargeRelationEstimateTheWhole) {
    for (const bool heap : {false, true}) {
        const std::string name = heap ? "h" : "b";
        Ok("CREATE TABLE " + name +
           " (id int64 PRIMARY KEY, grp int64, uniq int64, pad varchar(700)) " +
           (heap ? "HEAP" : "BTREE"));
        constexpr int kRows = 5000;  // some ten rows a leaf
        const std::string pad(600, 'p');
        Fill(name, 1, kRows, [&](int i) {
            return std::to_string(i % 40) + ", " + std::to_string(i * 3) + ", '" + pad + "'";
        });
        Ok("GATHER STATISTICS ON " + name + " (id, grp, uniq)");
        const GatherRecord done = Settle();
        ASSERT_EQ(done.state, GatherState::kPublished) << done.detail;
        const auto uniq = Of(name, "uniq");
        ASSERT_NE(uniq, nullptr);
        EXPECT_LE(uniq->leaves_read, exec::ColumnGather::kSampleLeaves);
        EXPECT_GE(uniq->leaves_read, heap ? 150u : 195u) << name;
        EXPECT_GT(uniq->leaves, 300.0) << name << ": the cell needs a sample, not a count";
        EXPECT_NEAR(uniq->rows, kRows, kRows * 0.15) << name;
        EXPECT_NEAR(uniq->distinct, kRows, kRows * 0.15) << name;
        ASSERT_EQ(uniq->bounds.size(), 101u);
        EXPECT_NEAR(static_cast<double>(uniq->bounds[50].int_val), kRows * 3 / 2.0,
                    kRows * 3 * 0.1)
            << name << ": leaves are taken evenly over the key";
        EXPECT_TRUE(std::is_sorted(uniq->bounds.begin(), uniq->bounds.end(),
                                   [](const auto& a, const auto& b) {
                                       return a.int_val < b.int_val;
                                   }));
        const auto grp = Of(name, "grp");
        EXPECT_EQ(grp->distinct, 40.0) << name;
        EXPECT_EQ(grp->common.size(), 40u);
        EXPECT_EQ(Of(name, "pad"), nullptr) << "not asked for";
        // A descent a step, and folding steps that are no long sort.
        EXPECT_GT(done.slices, exec::ColumnGather::kSampleLeaves);
    }
}

TEST_F(ColumnGatherTest, ASkewedColumnKeepsItsCommonValueAndAHistogramOfTheRest) {
    Fill("t", 1, 2000, [](int i) { return i % 2 == 0 ? "7" : std::to_string(1000 + i); });
    Ok("GATHER STATISTICS ON t (v)");
    ASSERT_EQ(Settle().state, GatherState::kPublished);
    const auto v = Of("t", "v");
    ASSERT_NE(v, nullptr);
    ASSERT_EQ(v->common.size(), 1u);
    EXPECT_EQ(v->common[0].value.int_val, 7);
    EXPECT_EQ(v->common[0].rows, 1000u);
    EXPECT_EQ(v->distinct, 1001.0);
    ASSERT_EQ(v->bounds.size(), 101u);
    EXPECT_EQ(v->bounds.front().int_val, 1001) << "the common value is in no bucket";
    EXPECT_EQ(v->bounds.back().int_val, 2999);
}

TEST_F(ColumnGatherTest, AnEmptyRelationIsPublishedAsEmpty) {
    Ok("GATHER STATISTICS ON t ALL COLUMNS");
    ASSERT_EQ(Settle().state, GatherState::kPublished);
    EXPECT_EQ(Of("t", "v")->rows, 0.0);
    EXPECT_EQ(Of("t", "v")->distinct, 0.0);
    Ok("CREATE TABLE eh (id int64 PRIMARY KEY, v int64) HEAP");
    Ok("GATHER STATISTICS ON eh (v)");
    ASSERT_EQ(Settle().state, GatherState::kPublished);
    EXPECT_EQ(Of("eh", "v")->rows, 0.0);
}

// ---- What changes under a gather --------------------------------------------------

TEST_F(ColumnGatherTest, AColumnDroppedOrARelationDroppedMidGatherPublishesNothing) {
    Ok("CREATE TABLE g (id int64, a int64 NULL, b int64 NULL) BTREE SPARE 1");
    Fill("g", 1, 4000, [](int i) { return std::to_string(i) + ", 1"; });
    Ok("GATHER STATISTICS ON g (a, b)");
    RunSteps(6);
    Ok("ALTER TABLE g DROP COLUMN b");
    GatherRecord done = Settle();
    EXPECT_EQ(done.state, GatherState::kFailed);
    EXPECT_NE(done.detail.find("columns changed"), std::string::npos) << done.detail;
    EXPECT_TRUE(store().Results().empty());

    Ok("GATHER STATISTICS ON g (a)");
    RunSteps(6);
    Ok("DROP TABLE g");
    done = Settle();
    EXPECT_EQ(done.state, GatherState::kFailed);
    EXPECT_TRUE(store().Results().empty());
}

TEST_F(ColumnGatherTest, ARelationDroppedAfterItsPagesWereReadLeavesNoResult) {
    Fill("t", 1, 2000, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    // Past the last page read, so no step resolves the relation again: the
    // gather ends `published`, and the drop's owed forget takes the result.
    RunSteps(30);
    ASSERT_FALSE(store().idle()) << "the drop must land inside the gather";
    Ok("DROP TABLE t");
    EXPECT_EQ(Settle().state, GatherState::kPublished);
    EXPECT_TRUE(store().Results().empty());
    EXPECT_EQ(store().bytes(), 0u);
}

TEST_F(ColumnGatherTest, ADdlsHoldStopsAStepAndItsEndLetsItGoOn) {
    Fill("t", 1, 2000, [](int i) { return std::to_string(i); });
    const catalog::Oid t = OidOf("t");
    Ok("GATHER STATISTICS ON t (v)");
    txn::LockHoldings held;
    auto took = locks_->TryAcquire(777, txn::LockKey::Relation(t), txn::LockMode::kExclusive, held);
    ASSERT_TRUE(took.ok() && took.value());
    for (int i = 0; i < 50; ++i) Tick();
    EXPECT_GT(Steps(), 0u);
    EXPECT_EQ(store().counters().leaves.load(), 0u) << "a step read under a DDL's X";
    EXPECT_FALSE(store().idle());
    locks_->Release(777, held);
    EXPECT_EQ(Settle().state, GatherState::kPublished);
}

TEST_F(ColumnGatherTest, AGatherWhoseEveryStepIsRefusedEndsOnAQuietInstanceToo) {
    Fill("t", 1, 500, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    txn::LockHoldings held;
    auto took = locks_->TryAcquire(777, txn::LockKey::Relation(OidOf("t")),
                                   txn::LockMode::kExclusive, held);
    ASSERT_TRUE(took.ok() && took.value());
    for (int i = 0; i < 700 && !store().idle(); ++i) Tick(1000);
    EXPECT_TRUE(store().idle()) << "it would hold the queue for ever";
    EXPECT_EQ(store().Gathers().back().state, GatherState::kNoQuietTime);
    locks_->Release(777, held);
}

TEST_F(ColumnGatherTest, NothingIsHeldBetweenTwoSteps) {
    // R5: a DDL's X is granted after every step, so it never waits for a
    // gather, only for at most one step.
    Fill("t", 1, 4000, [](int i) { return std::to_string(i); });
    const catalog::Oid t = OidOf("t");
    Ok("GATHER STATISTICS ON t ALL COLUMNS");
    int asked = 0;
    while (!store().idle()) {
        Tick();
        txn::LockHoldings held;
        auto took =
            locks_->TryAcquire(777, txn::LockKey::Relation(t), txn::LockMode::kExclusive, held);
        ASSERT_TRUE(took.ok());
        ASSERT_TRUE(took.value()) << "after step " << Steps();
        locks_->Release(777, held);
        ASSERT_FALSE(storage::MissRefusalArmed());
        ASSERT_LT(++asked, 20000);
    }
    EXPECT_GT(asked, 20);
}

// ---- Giving way ---------------------------------------------------------------------

TEST_F(ColumnGatherTest, AStatementInProgressStopsEveryStepUntilItEnds) {
    Fill("t", 1, 2000, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    RunSteps(2);
    bool busy = true;
    scheduler_->Submit(std::make_unique<sched::FunctionTask>(
        sched::SchedulingGroup::kForeground,
        [&busy] { return busy ? sched::PollResult::kSuspended : sched::PollResult::kDone; }));
    const std::uint64_t before = Steps();
    for (int i = 0; i < 100; ++i) Tick();
    EXPECT_EQ(Steps(), before);
    EXPECT_GE(store().counters().gave_way[0].load(), 100u);
    busy = false;
    EXPECT_EQ(Settle().state, GatherState::kPublished);
}

TEST_F(ColumnGatherTest, AnInstanceThatStaysBusyEndsTheGatherWithNothingPublished) {
    Fill("t", 1, 500, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    RunSteps(2);
    bool busy = true;
    scheduler_->Submit(std::make_unique<sched::FunctionTask>(
        sched::SchedulingGroup::kForeground,
        [&busy] { return busy ? sched::PollResult::kSuspended : sched::PollResult::kDone; }));
    for (int i = 0; i < 700 && !store().idle(); ++i) Tick(1000);
    ASSERT_TRUE(store().idle());
    const GatherRecord done = store().Gathers().back();
    EXPECT_EQ(done.state, GatherState::kNoQuietTime);
    EXPECT_NE(done.detail.find("statements"), std::string::npos) << done.detail;
    EXPECT_TRUE(store().Results().empty());
    busy = false;
}

TEST_F(ColumnGatherTest, AStepIsFollowedByARestOfManyTimesItsOwnTime) {
    // R4's cap: the clock moves 0.1 ms at every read, so a step takes at
    // least that, and the next is 200 times as far away.
    Fill("t", 1, 4000, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    RunSteps(1);
    clock_.StepEveryRead(kMs / 10);
    const std::uint64_t start = clock_.Now();
    const std::uint64_t steps = Steps();
    const std::uint64_t spent = store().counters().slice_ns.load();
    for (int i = 0; i < 200; ++i) Tick(1);
    clock_.StepEveryRead(0);
    ASSERT_FALSE(store().idle()) << "it ended, so no rest bounded it";
    const std::uint64_t took = store().counters().slice_ns.load() - spent;
    EXPECT_GT(Steps(), steps);
    // The last step's rest is still running, so one step more than were rested for.
    const std::uint64_t least = kMs / 10 * CommandDispatcher::kGatherRest;
    EXPECT_GE(took, (Steps() - steps) * (kMs / 10));
    EXPECT_LE(Steps() - steps, (clock_.Now() - start) / least + 1);
}

TEST_F(ColumnGatherTest, ABusyInstanceIsLookedAtNoMoreThanEveryTenMilliseconds) {
    Fill("t", 1, 500, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    RunSteps(1);
    bool busy = true;
    scheduler_->Submit(std::make_unique<sched::FunctionTask>(
        sched::SchedulingGroup::kForeground,
        [&busy] { return busy ? sched::PollResult::kSuspended : sched::PollResult::kDone; }));
    Tick(20);
    const std::uint64_t looks = store().counters().looks.load();
    for (int i = 0; i < 200; ++i) Tick(1);
    const std::uint64_t more = store().counters().looks.load() - looks;
    EXPECT_GE(more, 15u);
    EXPECT_LE(more, 21u);
    busy = false;
    EXPECT_EQ(Settle().state, GatherState::kPublished);
}

// Each signal by itself, on the look alone.
class PressedStore final : public storage::PageStore {
public:
    StatusOr<std::span<std::byte, kPageSize>> CreateAtUnpinned(PageId) override { return None(); }
    StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> CreateNewUnpinned() override {
        return None();
    }
    StatusOr<std::span<std::byte, kPageSize>> GetUnpinned(PageId) override { return None(); }
    std::uint64_t pressure_events() const noexcept override { return events; }
    std::uint64_t events = 0;

private:
    static Status None() { return Status::NotFound("no page here"); }
};

TEST_F(ColumnGatherTest, EachSignalOfABusyInstanceIsSeen) {
    using Found = GatherLook::Found;
    PressedStore pool;
    CountedDiskQueue disk;
    GatherLook look;
    (void)wal_->DrainOnce();
    const auto see = [&](std::uint64_t ms = 1) {
        clock_.Advance(ms * kMs);
        return look.Look(*scheduler_, &disk, wal_.get(), pool);
    };
    EXPECT_EQ(see(), Found::kShare) << "no window yet reads as busy";
    EXPECT_EQ(see(60), Found::kQuiet);

    pool.events = 1;
    EXPECT_EQ(see(), Found::kPool);
    EXPECT_EQ(see(), Found::kQuiet) << "one look is owed for one event";
    pool.events = 2;
    disk.SetInFlight(true);
    EXPECT_EQ(see(), Found::kReads);
    disk.SetInFlight(false);
    EXPECT_EQ(see(), Found::kPool) << "an event another reason hid is still owed";
    pool.events = 3;
    look.SeePool(pool);
    EXPECT_EQ(see(), Found::kQuiet) << "a step's own event is taken as seen";

    disk.SetInFlight(true);
    EXPECT_EQ(see(), Found::kReads);
    disk.SetInFlight(false);

    CheckpointCensus::RunEdge(0);
    EXPECT_EQ(see(), Found::kCheckpoint);
    CheckpointCensus::RunEdge(0);
    EXPECT_EQ(see(), Found::kQuiet);

    // The other cores' words.
    sched::CoreLoad::SetCores(2);
    sched::CoreLoad::Reset(1);
    sched::CoreLoad::Slot& peer = sched::CoreLoad::Of(1);
    EXPECT_EQ(see(500), Found::kStale) << "a core that published no window is in a hold";
    const auto publish = [&] { peer.window_end_ns.store(clock_.Now() + kMs); };
    publish();
    EXPECT_EQ(see(), Found::kQuiet);
    peer.queued_foreground.store(1);
    publish();
    EXPECT_EQ(see(), Found::kStatements);
    peer.queued_foreground.store(0);
    peer.foreground_ppm.store(GatherLook::kBusySharePpm + 1);
    publish();
    EXPECT_EQ(see(), Found::kShare);
    peer.foreground_ppm.store(0);
    publish();
    EXPECT_EQ(see(), Found::kQuiet);
    sched::CoreLoad::SetCores(0);
}

TEST_F(ColumnGatherTest, ALogWithBytesNoSyncCoveredStopsAStep) {
    Fill("t", 1, 500, [](int i) { return std::to_string(i); });
    (void)wal_->DrainOnce();
    GatherLook look;
    const auto see = [&] {
        clock_.Advance(60 * kMs);
        return look.Look(*scheduler_, nullptr, wal_.get(), store_);
    };
    (void)see();
    ASSERT_EQ(see(), GatherLook::Found::kQuiet);
    Ok("SET DURABILITY relaxed");
    Ok("INSERT INTO t VALUES (9001, 1)");
    ASSERT_GT(wal_->stream()->append_lsn(), wal_->stream()->durable_lsn());
    EXPECT_EQ(see(), GatherLook::Found::kLog);
    ASSERT_TRUE(wal_->RequestSyncNow().ok());
    EXPECT_EQ(see(), GatherLook::Found::kQuiet);
}

TEST_F(ColumnGatherTest, TheCoreChosenIsTheLeastLoadedAndNotCoreZeroWhereAnotherIs) {
    EXPECT_EQ(ChooseGatherCore(0, 1), 0u);
    EXPECT_EQ(ChooseGatherCore(1, 1), 0u);
    for (std::uint32_t k = 0; k < 4; ++k) {
        sched::CoreLoad::Reset(k);
        sched::CoreLoad::Of(k).window_end_ns.store(100);
    }
    const auto share = [](std::uint32_t k, std::uint32_t ppm) {
        sched::CoreLoad::Of(k).foreground_ppm.store(ppm);
    };
    EXPECT_EQ(ChooseGatherCore(2, 100), 1u);
    share(1, 50);
    share(2, 10);
    share(3, 40);
    // Below eight cores the one batch core is core 0, so the least loaded of
    // the rest; from eight on, a batch core other than 0.
    EXPECT_EQ(ChooseGatherCore(4, 100), 2u);
    EXPECT_EQ(ChooseGatherCore(8, 100), 7u);
    for (std::uint32_t k = 0; k < 4; ++k) sched::CoreLoad::Reset(k);
}

// ---- The setting ------------------------------------------------------------------------

TEST_F(ColumnGatherTest, UnderAutoTheEngineGathersWhatAnIndexNamesAndAgainOnceEnoughWasWritten) {
    Ok("CREATE TABLE o (id int64, k int64, free int64) BTREE");
    Ok("CREATE INDEX o_k ON o (k)");
    Fill("o", 1, 3000, [](int i) { return std::to_string(i % 100) + ", 0"; });
    store().set_update(StatisticsUpdate::kAuto);
    const auto offer = [&](int times) {
        for (int i = 0; i < times && store().idle(); ++i) {
            clock_.Advance(1000 * kMs);
            (void)wal_->DrainOnce();
            scheduler_->RunOnce();
            dispatcher_->OfferColumnGather(*scheduler_);
        }
        return !store().idle();
    };
    ASSERT_TRUE(offer(40)) << "nobody asked, and the engine did not either";
    GatherRecord done = Settle();
    ASSERT_EQ(done.state, GatherState::kPublished) << done.detail;
    EXPECT_TRUE(done.request.by_engine);
    EXPECT_EQ(done.request.relation, OidOf("o"));
    ASSERT_NE(Of("o", "k"), nullptr);
    EXPECT_TRUE(Of("o", "k")->by_engine);
    EXPECT_EQ(Of("o", "free"), nullptr) << "no key names it, and nobody gathered it (Q13)";
    EXPECT_EQ(Of("o", "id"), nullptr) << "the Keystone needs none";

    // Nothing written: nothing more is asked for, however long (H6).
    EXPECT_FALSE(offer(2000));
    const std::uint64_t steps = Steps();

    // Fewer writes than make it stale, then enough, a fifth of its rows
    // counted past the least 1000 (Q12).
    Fill("o", 3001, 3900, [](int) { return "5, 0"; });
    EXPECT_FALSE(offer(700));
    EXPECT_EQ(Steps(), steps);
    Fill("o", 3901, 4100, [](int) { return "5, 0"; });
    ASSERT_TRUE(offer(100));
    done = Settle();
    EXPECT_EQ(done.state, GatherState::kPublished);

    // And not again inside the gap, whatever is written.
    Fill("o", 4101, 6500, [](int) { return "5, 0"; });
    EXPECT_FALSE(offer(300));
    EXPECT_TRUE(offer(400));
    (void)Settle();
}

TEST_F(ColumnGatherTest, AFailedGatherIsAskedForAgainOnlyOnceEnoughWasWritten) {
    // H6: the gap alone would gather a relation that always fails for ever.
    Ok("CREATE INDEX t_v ON t (v)");
    Fill("t", 1, 1500, [](int i) { return std::to_string(i); });
    const catalog::Oid t = OidOf("t");
    stats::GatherRequest asked;
    asked.relation = t;
    ASSERT_TRUE(store().Request(asked, /*core=*/5).ok());  // no tick of core 0's
    ASSERT_TRUE(store().Take(5, 1, asked));
    GatherRecord record;
    record.request = asked;
    record.state = GatherState::kFailed;
    std::vector<ColumnStatistic> none;
    stats::GatheredRelation end;
    end.writes_at = stats::RelationStats::Written(t);
    end.ended_ns = clock_.Now();
    ASSERT_TRUE(store().Finish(record, none, end, 0));

    store().set_update(StatisticsUpdate::kAuto);
    const auto offer = [&](int times) {
        for (int i = 0; i < times && store().idle(); ++i) {
            clock_.Advance(1000 * kMs);
            (void)wal_->DrainOnce();
            scheduler_->RunOnce();
            dispatcher_->OfferColumnGather(*scheduler_);
        }
        return !store().idle();
    };
    EXPECT_FALSE(offer(2000));
    Fill("t", 1501, 2600, [](int i) { return std::to_string(i); });
    EXPECT_TRUE(offer(100));
    EXPECT_EQ(Settle().state, GatherState::kPublished);
}

TEST_F(ColumnGatherTest, UnderManualTheEngineAsksForNothingAndAUsersGatherStillRuns) {
    Ok("CREATE INDEX t_v ON t (v)");
    Fill("t", 1, 3000, [](int i) { return std::to_string(i); });
    for (int i = 0; i < 1000; ++i) {
        clock_.Advance(1000 * kMs);
        (void)wal_->DrainOnce();
        dispatcher_->OfferColumnGather(*scheduler_);
        dispatcher_->TickColumnGather(*scheduler_);
        scheduler_->RunOnce();
    }
    const auto& c = store().counters();
    EXPECT_EQ(c.requested.load(), 0u);
    EXPECT_EQ(c.looks.load(), 0u) << "the second rule: a switched-off consumer reads nothing";
    EXPECT_EQ(c.slices.load(), 0u);
    Ok("GATHER STATISTICS ON t (v)");
    EXPECT_EQ(Settle().state, GatherState::kPublished);
}

TEST_F(ColumnGatherTest, TurnedToManualTheEnginesOwnGatherEndsAndAUsersGoesOn) {
    Ok("CREATE INDEX t_v ON t (v)");
    Fill("t", 1, 3000, [](int i) { return std::to_string(i); });
    EXPECT_EQ(Local("SET STATISTICS_UPDATE = auto"), "OK statistics_update=auto");
    for (int i = 0; i < 40 && store().idle(); ++i) {
        clock_.Advance(1000 * kMs);
        (void)wal_->DrainOnce();
        scheduler_->RunOnce();
        dispatcher_->OfferColumnGather(*scheduler_);
    }
    ASSERT_FALSE(store().idle());
    RunSteps(3);
    Ok("GATHER STATISTICS ON t (v)");
    EXPECT_EQ(Local("SET STATISTICS_UPDATE manual"), "OK statistics_update=manual");
    (void)Settle();
    const std::vector<GatherRecord> all = store().Gathers();
    ASSERT_EQ(all.size(), 2u);
    EXPECT_EQ(all[0].state, GatherState::kCancelled);
    EXPECT_EQ(all[1].state, GatherState::kPublished);
    EXPECT_FALSE(all[1].request.by_engine);
}

// ---- The statements -----------------------------------------------------------------------

TEST_F(ColumnGatherTest, ACancelTakesAQueuedGatherAndEndsARunningOne) {
    Fill("t", 1, 3000, [](int i) { return std::to_string(i); });
    Ok("GATHER STATISTICS ON t (v)");
    Ok("GATHER STATISTICS ON t (id)");
    RunSteps(3);
    EXPECT_EQ(Local("CANCEL GATHER 2"), "CANCELLED GATHER id=2");
    const std::string view = Local("SELECT gather_id, state FROM sys.statistics_gathers");
    EXPECT_NE(view.find("2,cancelled"), std::string::npos) << view;
    EXPECT_NE(view.find("1,running"), std::string::npos) << view;
    EXPECT_EQ(Local("CANCEL GATHER 1;"), "CANCELLED GATHER id=1");
    EXPECT_EQ(Settle().state, GatherState::kCancelled);
    EXPECT_TRUE(store().Results().empty());
    EXPECT_EQ(Refusal("CANCEL GATHER 1").code(), StatusCode::kNotFound);
    const Status bad = Refusal("CANCEL GATHER soon");
    EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(bad.message().find("(byte 14)"), std::string::npos) << bad.message();
    EXPECT_EQ(Refusal("CANCEL GATHER").code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(Refusal("CANCEL GATHER 1 2").code(), StatusCode::kInvalidArgument);
}

TEST(ColumnStatisticsStoreTest, ACancelAnsweredAfterTheLastStepStillPublishesNothing) {
    stats::ColumnStatistics store;
    stats::GatherRequest request;
    request.relation = 7;
    ASSERT_TRUE(store.Request(request, 0).ok());
    ASSERT_TRUE(store.Take(0, 1, request));
    ASSERT_TRUE(store.Cancel(request.id, 2).ok());
    GatherRecord record;
    record.request = request;
    record.state = GatherState::kPublished;
    std::vector<ColumnStatistic> results(1);
    results[0].column = {70, 0};
    ASSERT_TRUE(store.Finish(record, results, stats::GatheredRelation{}, 0));
    EXPECT_TRUE(store.Results().empty());
    EXPECT_EQ(store.Gathers().back().state, GatherState::kCancelled);
}

TEST_F(ColumnGatherTest, EachRefusalNamesItsByteAndQueuesNothing) {
    const auto at = [&](const std::string& sql, StatusCode code, const std::string& byte) {
        const Status s = Refusal(sql);
        EXPECT_EQ(s.code(), code) << sql << " -> " << s.message();
        EXPECT_NE(s.message().find("(byte " + byte + ")"), std::string::npos)
            << sql << " -> " << s.message();
    };
    at("GATHER STATISTICS ON t (nope)", StatusCode::kNotFound, "24");
    at("GATHER STATISTICS ON t (v, v)", StatusCode::kInvalidArgument, "27");
    at("GATHER STATISTICS ON t (, v)", StatusCode::kInvalidArgument, "24");
    at("GATHER STATISTICS ON t (v,)", StatusCode::kInvalidArgument, "26");
    at("GATHER STATISTICS ON t (v", StatusCode::kInvalidArgument, "25");
    at("GATHER STATISTICS ON t (v) PENDING", StatusCode::kNotImplemented, "27");
    at("GATHER STATISTICS ON t ALL ROWS", StatusCode::kInvalidArgument, "27");
    at("GATHER STATISTICS ON t SAMPLE 5", StatusCode::kNotImplemented, "23");
    at("LOCK STATISTICS ON t (v)", StatusCode::kNotImplemented, "21");
    at("SET STATISTICS_UPDATE sometimes", StatusCode::kInvalidArgument, "22");
    at("SET STATISTICS_UPDATE", StatusCode::kInvalidArgument, "21");
    EXPECT_TRUE(store().idle());
    Ok("BEGIN");
    EXPECT_EQ(Refusal("GATHER STATISTICS ON t (v)").code(), StatusCode::kNotImplemented);
    Ok("ROLLBACK");

    store().set_driven(false);
    EXPECT_EQ(Refusal("GATHER STATISTICS ON t (v)").code(), StatusCode::kNotImplemented)
        << "no tick would ever run it";
    store().set_driven(true);
    for (std::size_t i = 0; i < stats::ColumnStatistics::kMaxQueued; ++i) {
        Ok("GATHER STATISTICS ON t (v)");
    }
    EXPECT_EQ(Refusal("GATHER STATISTICS ON t (v)").code(), StatusCode::kResourceExhausted);

    Session writer;
    writer.set_role(Role::kReadWrite);
    for (const std::string sql : {"GATHER STATISTICS ON t (v)", "CANCEL GATHER 1",
                                  "SET STATISTICS_UPDATE = manual"}) {
        EXPECT_EQ(dispatcher_->Dispatch(sql, &writer).response.rfind("ERR permission", 0), 0u)
            << sql;
    }
}

// ---- A page that would be waited for ---------------------------------------------------------

TEST(ColumnGatherMissTest, ARefusedReadOfAStepIsAskedForAndNoStatementObeysIt) {
    // `[quiet-wrong]`: a refusal left noted on the reactor's thread is taken
    // for the next statement's own, whose outcome is thrown away and which
    // runs again - an `INSERT` twice.
    const WithoutFrameBudgetOverride exact_capacity;
    sched::CoreLoad::SetCores(0);
    sim::SimInstance::Options options;
    options.buffer_pool_frames = 256;
    options.read_off_reactor = true;
    options.lock_table = true;
    auto made = sim::SimInstance::Create(options);
    ASSERT_TRUE(made.ok()) << made.status().message();
    sim::SimInstance& db = *made.value();
    const auto ok = [&](const std::string& sql) {
        const std::string out = db.Execute(sql);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql.substr(0, 100) << " -> " << out;
    };
    ok("CREATE TABLE t (id int64, v int64, pad varchar(2000)) BTREE");
    ok("CREATE TABLE u (id int64, v int64) BTREE");
    const std::string pad(1900, 'x');
    for (int at = 1; at <= 1600;) {
        std::string sql = "INSERT INTO t VALUES ";
        for (int n = 0; n < 40; ++n, ++at) {
            if (n != 0) sql += ", ";
            sql += "(" + std::to_string(at) + ", " + std::to_string(at % 9) + ", '" + pad + "')";
        }
        ok(sql);
        if (at % 120 == 1) {
            ASSERT_TRUE(db.RunCheckpoint().ok());
        }
    }
    ASSERT_TRUE(db.RunCheckpoint().ok());

    sched::ManualClock clock(kMs);
    sched::NullIoBackend io;
    sched::Scheduler scheduler(clock, io);
    CommandDispatcher& dispatcher = db.dispatcher();
    stats::PlanStats plan(1);
    dispatcher.set_plan_stats(&plan);
    stats::ColumnStatistics& store = dispatcher.column_statistics();
    store.set_driven(true);
    store.set_update(StatisticsUpdate::kManual);
    ok("GATHER STATISTICS ON t (v)");
    int inserted = 0;
    for (int i = 0; i < 20000 && !store.idle(); ++i) {
        clock.Advance(20 * kMs);
        dispatcher.TickColumnGather(scheduler);
        scheduler.RunOnce();
        ASSERT_FALSE(storage::MissRefusalArmed());
        ASSERT_FALSE(storage::MissRefusalNoted());
        ASSERT_FALSE(storage::PoolRefusalNoted());
        ASSERT_EQ(storage::PinsHeldOnThisThread(), 0u);  // a step gives its page back
        if (i % 3 == 0 && inserted < 300) {
            ++inserted;
            ok("INSERT INTO u VALUES (" + std::to_string(inserted) + ", 1)");
        }
    }
    ASSERT_TRUE(store.idle());
    EXPECT_EQ(store.Gathers().back().state, GatherState::kPublished)
        << store.Gathers().back().detail;
    EXPECT_GT(store.counters().warm_reads.load(), 0u) << "no read was refused, so nothing was shown";
    const std::string count = db.Execute("SELECT COUNT(*) FROM u");
    EXPECT_NE(count.find(std::to_string(inserted)), std::string::npos) << count;
    const auto rows = store.Results();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_NEAR(rows[0].statistic->rows, 1600, 240);
    EXPECT_EQ(rows[0].statistic->distinct, 9.0);
    dispatcher.set_plan_stats(nullptr);
}

}  // namespace
}  // namespace kds::server
