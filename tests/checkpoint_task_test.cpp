#include "kds/wal/checkpointer.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/stats/checkpoint_log.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/page_store_checkpoint_target.hpp"
#include "kds/wal/memory_log_device.hpp"

// BI-S2 (BI-R1, BI-R3, BI-R4): the cadence's checkpoint run is a `system`
// task that takes one step per poll, the gate's hold lives in the
// checkpointer, and shutdown abandons a parked run and starts fresh.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegmentSize = 1024 * 1024;

class ScriptedTarget : public CheckpointTarget {
public:
    std::vector<CheckpointDirtyPage> DirtyTable() const override { return dirty_; }
    Status FlushPages(std::span<const PageId> page_ids) override {
        ++batches_;
        for (PageId id : page_ids) {
            std::erase_if(dirty_, [id](const CheckpointDirtyPage& p) { return p.page_id == id; });
        }
        return Status::OK();
    }
    void SetDirty(std::vector<CheckpointDirtyPage> dirty) { dirty_ = std::move(dirty); }
    std::uint64_t batches() const noexcept { return batches_; }

private:
    std::vector<CheckpointDirtyPage> dirty_;
    std::uint64_t batches_ = 0;
};

// A target whose first data sync is held until `Release`, and then failed:
// what parks a run's frame on a wait that ends in an error (KG-216).
class HeldSyncTarget final : public ScriptedTarget {
public:
    std::uint64_t RequestSync() override { return ++tickets_; }
    bool SyncDone(std::uint64_t ticket) override {
        ++polls_;
        return ticket != 1 || released_;
    }
    Status SyncResult(std::uint64_t ticket) override {
        return ticket == 1 ? Status::IoError("the held sync failed") : Status::OK();
    }
    void Release() noexcept { released_ = true; }
    std::uint64_t tickets() const noexcept { return tickets_; }
    // How often a parked frame asked whether its sync was done.
    std::uint64_t polls() const noexcept { return polls_; }

private:
    std::uint64_t tickets_ = 0;
    std::uint64_t polls_ = 0;
    bool released_ = false;
};

// A target whose pages stay dirty when written, so the publish's collection
// holds every one of them again, and that counts the backlog syncs asked of
// it (WAL-AF-001-S3).
class StickyTarget final : public ScriptedTarget {
public:
    Status FlushPages(std::span<const PageId>) override {
        ++flushes_;
        return Status::OK();
    }
    // Reports what it wrote, as a store does: a scripted target's default
    // answers 0, and a run asks for a backlog sync only behind a write.
    StatusOr<std::size_t> WritePages(std::span<const PageId> page_ids, Lsn* /*defer*/) override {
        ++flushes_;
        return writes ? page_ids.size() : 0;
    }
    // False: every page is found clean, by another writer's hand.
    bool writes = true;
    void RequestBacklogSync() override { ++backlogs_; }
    std::vector<PageId> DirtyPages() override {
        std::vector<PageId> ids;
        for (const CheckpointDirtyPage& page : DirtyTable()) ids.push_back(page.page_id);
        return ids;
    }
    std::uint64_t flushes() const noexcept { return flushes_; }
    std::uint64_t backlogs() const noexcept { return backlogs_; }

private:
    std::uint64_t flushes_ = 0;
    std::uint64_t backlogs_ = 0;
};

// A target whose publish collection is scripted, recLSNs and all, with
// nothing in its snapshot, and that records the pages written
// (WAL-AF-001-S4).
class PublishTarget final : public ScriptedTarget {
public:
    std::function<std::vector<CheckpointDirtyPage>()> at_publish;
    std::unique_ptr<DirtyCollection> CollectDirty(DirtyCollectionFor use) override {
        if (use == DirtyCollectionFor::kStart) return ScriptedTarget::CollectDirty(use);
        return std::make_unique<Scripted>(at_publish());
    }
    Status FlushPages(std::span<const PageId> page_ids) override {
        written_.insert(written_.end(), page_ids.begin(), page_ids.end());
        return Status::OK();
    }
    const std::vector<PageId>& written() const noexcept { return written_; }

private:
    class Scripted final : public DirtyCollection {
    public:
        explicit Scripted(std::vector<CheckpointDirtyPage> table) : table_(std::move(table)) {}
        bool Advance() override { return true; }
        std::vector<CheckpointDirtyPage>& Table() override { return table_; }

    private:
        std::vector<CheckpointDirtyPage> table_;
    };
    std::vector<PageId> written_;
};

// `n` dirty pages, each with a recLSN of `rec_lsn`.
std::vector<CheckpointDirtyPage> Pages(int n, Lsn rec_lsn) {
    std::vector<CheckpointDirtyPage> out;
    for (int i = 0; i < n; ++i) out.push_back({static_cast<PageId>(100 + i), rec_lsn});
    return out;
}

class CheckpointTaskTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto device = MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(device.ok());
        device_ = std::move(device.value());
        auto wal = WalManager::Open(device_.get(), clock_, 0);
        ASSERT_TRUE(wal.ok()) << wal.status().message();
        wal_ = std::move(wal.value());
    }

    std::unique_ptr<Checkpointer> Make(ScriptedTarget& target, CheckpointAnchor& anchor,
                                       std::size_t pages_per_step = 2) {
        return std::make_unique<Checkpointer>(*wal_, target, txns_, anchor,
                                              CheckpointerConfig{.pages_per_step = pages_per_step});
    }

    // A run of two pages a step spread over `spread_ns` (WAL-AF-001-S3).
    std::unique_ptr<Checkpointer> MakePaced(CheckpointTarget& target,
                                            InMemoryCheckpointAnchor& anchor,
                                            std::uint64_t spread_ns) {
        return std::make_unique<Checkpointer>(
            *wal_, target, txns_, anchor,
            CheckpointerConfig{.pages_per_step = 2, .backlog_pages = 2, .spread_ns = spread_ns});
    }

    // Far more turns than one step needs, on a clock that stands still: what
    // the run can do without the clock moving, it has done.
    void Settle(Checkpointer& c) {
        for (int turn = 0; turn < 64 && c.run_in_flight(); ++turn) scheduler_.RunOnce();
    }

    // Turns the reactor until the run task is gone, returning the turns.
    int Drain(Checkpointer& c) {
        int turns = 0;
        while (c.run_in_flight() && turns < 1000) {
            scheduler_.RunOnce();
            ++turns;
        }
        return turns;
    }

    CurrentCoreGuard as_core_0_{0};
    sched::ManualClock clock_{1'000};
    sched::NullIoBackend io_;
    sched::Scheduler scheduler_{clock_, io_};
    std::unique_ptr<MemoryLogDevice> device_;
    std::unique_ptr<WalManager> wal_;
    NoActiveTransactions txns_;
    CheckpointGate gate_;
};

TEST_F(CheckpointTaskTest, TheCallbackReturnsWithoutRunningAStep) {
    ScriptedTarget target;
    target.SetDirty(Pages(6, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    c->SubmitRun(scheduler_, &gate_, 0);
    EXPECT_TRUE(c->run_in_flight());
    EXPECT_EQ(c->stats().started, 0u) << "the submit ran the checkpoint's Start inline";
    EXPECT_EQ(target.batches(), 0u) << "the submit ran a step inline";
}

// WAL-AF-001-S4 (Q10 (b) `[quiet-wrong]`): the publish writes the pages its
// anchor needs - no recLSN, or one below the run's begin record - and leaves
// a page at or above it, whose every change redo from the anchor replays.
TEST_F(CheckpointTaskTest, ThePublishWritesWhatItsAnchorNeeds) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());  // an LSN below the begin record
    const Lsn begin = wal_->appended_lsn();
    PublishTarget target;
    target.at_publish = [begin] {
        return std::vector<CheckpointDirtyPage>{
            {200, kNoLsn}, {201, begin - 1}, {202, begin}, {203, begin + 1}};
    };
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    ASSERT_EQ(anchor.anchor().checkpoint_lsn, begin) << "the cell's reading of the begin record";
    ASSERT_LE(anchor.anchor().redo_start_lsn, begin);
    EXPECT_EQ(target.written(), (std::vector<PageId>{200, 201}));
}

// An anchor that states the cores' bound of a one-core instance, as
// `SuperBlockCheckpointAnchor::CoresBound` does there once the warm-up has
// passed: no other core, so no term, and the bound lowers nothing. (Before
// its first publish the server's anchor answers `kNoLsn` and the run keeps
// the fold.)
class OneCoreAnchor final : public CheckpointAnchor {
public:
    Status Publish(const CheckpointAnchorRecord& anchor) override {
        if (on_publish) on_publish();
        anchor_ = anchor;
        ++publishes_;
        return Status::OK();
    }
    std::function<void()> on_publish;
    Lsn CoresBound(std::uint32_t /*publishing_core*/) const override {
        return std::numeric_limits<Lsn>::max();
    }
    const CheckpointAnchorRecord& anchor() const noexcept { return anchor_; }
    std::uint64_t publishes() const noexcept { return publishes_; }

private:
    CheckpointAnchorRecord anchor_{};
    std::uint64_t publishes_ = 0;
};

// No assertion declared: the run takes the cores' bound (census A1 (b)).
class NoAssertionDeclared final : public AssertionSnapshotSource {
public:
    Status VisitSnapshots(std::size_t, const SnapshotVisitor&) override { return Status::OK(); }
    bool AnyDeclared() const override { return false; }
};

// WAL-AI-001 `[quiet-wrong]`: a bounded landing starts redo at the run's
// begin record, not at the oldest recLSN of its snapshot, because every page
// logged below that record was written before the anchor: the snapshot's by
// the steps, and one still below it at the publish by the publish. At one
// core the begin record is the landing's only term; the cores' bound alone
// would put the redo start at the largest LSN, past every record.
TEST_F(CheckpointTaskTest, ABoundedLandingStartsAtTheBeginRecordBehindItsPublish) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    const Lsn oldest = wal_->appended_lsn();  // a dirty page's recLSN, below the begin record
    ASSERT_TRUE(wal_->Commit(8, DurabilityClass::kGroup).ok());
    const Lsn begin = wal_->appended_lsn();
    ASSERT_LT(oldest, begin);
    PublishTarget target;
    target.SetDirty({{100, oldest}});
    target.at_publish = [oldest, begin] {
        return std::vector<CheckpointDirtyPage>{{200, oldest}, {201, begin}};
    };
    OneCoreAnchor anchor;
    std::vector<PageId> written_at_landing;
    anchor.on_publish = [&] { written_at_landing = target.written(); };
    NoAssertionDeclared none_declared;
    auto c = std::make_unique<Checkpointer>(*wal_, target, txns_, anchor,
                                            CheckpointerConfig{.pages_per_step = 2});
    c->SetAssertionPresence(&none_declared);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    ASSERT_TRUE(anchor.anchor().cores_bounded) << "the run did not take the bounded landing";
    ASSERT_EQ(anchor.anchor().checkpoint_lsn, begin) << "the cell's reading of the begin record";
    EXPECT_EQ(anchor.anchor().redo_start_lsn, begin);
    EXPECT_EQ(anchor.anchor().segment_no, begin / kSegmentSize);
    EXPECT_EQ(c->redo_start_lsn(), begin);
    EXPECT_EQ(written_at_landing, (std::vector<PageId>{100, 200}))
        << "the anchor landed ahead of a page logged below it";
}

// The landings that are not bounded keep the snapshot's oldest recLSN: a run
// whose anchor states no cores' bound (the warm-up), and a synchronous run,
// which does not pass through the task's publish.
TEST_F(CheckpointTaskTest, AnUnboundedLandingKeepsTheSnapshotsOldestRecLsn) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    const Lsn oldest = wal_->appended_lsn();
    ASSERT_TRUE(wal_->Commit(8, DurabilityClass::kGroup).ok());
    NoAssertionDeclared none_declared;
    ScriptedTarget target;
    target.SetDirty({{100, oldest}});

    InMemoryCheckpointAnchor warming;
    auto task = Make(target, warming);
    task->SetAssertionPresence(&none_declared);
    task->SubmitRun(scheduler_, &gate_, 0);
    Drain(*task);
    ASSERT_EQ(warming.publishes(), 1u);
    EXPECT_EQ(warming.anchor().redo_start_lsn, oldest);

    target.SetDirty({{100, oldest}});
    OneCoreAnchor anchor;
    Checkpointer synchronous(*wal_, target, txns_, anchor, CheckpointerConfig{.pages_per_step = 2});
    synchronous.SetAssertionPresence(&none_declared);
    ASSERT_TRUE(synchronous.RunToCompletion().ok());
    ASSERT_FALSE(anchor.anchor().cores_bounded);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, oldest);
}

// `[quiet-wrong]`: a page whose first unlanded change is inside the log the
// gate allows is left by the steps and by the publish, and the landing starts
// at the lowest such change - not at the begin record, whose replay would lose
// it. A page below that change, met only by the publish, is written.
TEST_F(CheckpointTaskTest, AYoungPageIsLeftAndTheLandingStartsAtIt) {
    const auto commit = [&](std::uint64_t txn) {
        EXPECT_TRUE(wal_->Commit(txn, DurabilityClass::kGroup).ok());
        return wal_->appended_lsn();
    };
    const Lsn old = commit(7);
    const Lsn between = commit(8);
    const Lsn young = commit(9);
    const Lsn younger = commit(10);
    const Lsn begin = commit(11);
    PublishTarget target;
    target.SetDirty({{100, old}, {101, younger}, {102, young}, {103, kNoLsn}});
    target.at_publish = [=] {
        return std::vector<CheckpointDirtyPage>{
            {101, younger}, {102, young}, {200, between}, {201, kNoLsn}, {202, begin}};
    };
    OneCoreAnchor anchor;
    std::vector<PageId> written_at_landing;
    anchor.on_publish = [&] { written_at_landing = target.written(); };
    NoAssertionDeclared none_declared;
    auto c = Make(target, anchor);
    c->SetAssertionPresence(&none_declared);
    gate_.SetVolumeAsk(begin - young, /*appended=*/0);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    ASSERT_EQ(anchor.anchor().checkpoint_lsn, begin);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, young);
    EXPECT_EQ(anchor.anchor().segment_no, young / kSegmentSize);
    EXPECT_EQ(written_at_landing, (std::vector<PageId>{100, 103, 200, 201}));

    // An instance gone quiet: the log since the last run is within the idle
    // test's bytes, and everything left lands.
    CheckpointGate quiet;
    quiet.SetVolumeAsk(begin, /*appended=*/0);
    quiet.SetIdleSkip(/*percent=*/100, /*base_bytes=*/begin * 100, /*period_ns=*/1);
    target.SetDirty({{101, younger}, {102, young}});
    target.at_publish = [] { return std::vector<CheckpointDirtyPage>{}; };
    c->SubmitRun(scheduler_, &quiet, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 2u);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, anchor.anchor().checkpoint_lsn);
    EXPECT_EQ(written_at_landing, (std::vector<PageId>{100, 103, 200, 201, 101, 102}));
}

// A landing that keeps the fold answers for the pages left too, and a
// synchronous run after a task's leaves none.
TEST_F(CheckpointTaskTest, AFoldLandingIsAtOrBelowEveryPageLeftAndASynchronousRunLeavesNone) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    const Lsn young = wal_->appended_lsn();
    ASSERT_TRUE(wal_->Commit(8, DurabilityClass::kGroup).ok());
    ScriptedTarget target;
    target.SetDirty({{100, young}});
    InMemoryCheckpointAnchor anchor;  // states no cores' bound
    auto c = Make(target, anchor);
    gate_.SetVolumeAsk(1u << 20, /*appended=*/0);
    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, young);
    EXPECT_EQ(target.batches(), 0u);

    ASSERT_TRUE(c->RunGated(&gate_, 0).ok());
    EXPECT_EQ(target.batches(), 1u);
}

// The same with nothing dirty: the landing is the run's begin record.
TEST_F(CheckpointTaskTest, AtOneCoreABoundedLandingOfACleanPoolIsTheBeginRecord) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    const Lsn begin = wal_->appended_lsn();
    ScriptedTarget target;
    OneCoreAnchor anchor;
    NoAssertionDeclared none_declared;
    auto c = std::make_unique<Checkpointer>(*wal_, target, txns_, anchor,
                                            CheckpointerConfig{.pages_per_step = 2});
    c->SetAssertionPresence(&none_declared);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    ASSERT_TRUE(anchor.anchor().cores_bounded);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, begin);
    EXPECT_EQ(anchor.anchor().segment_no, begin / kSegmentSize);
}

// `publish_all`: every dirty page, as before S4.
TEST_F(CheckpointTaskTest, APublishOfEveryPageWritesThoseItsAnchorDoesNotNeed) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    const Lsn begin = wal_->appended_lsn();
    PublishTarget target;
    target.at_publish = [begin] {
        return std::vector<CheckpointDirtyPage>{
            {200, kNoLsn}, {201, begin - 1}, {202, begin}, {203, begin + 1}};
    };
    InMemoryCheckpointAnchor anchor;
    Checkpointer c(*wal_, target, txns_, anchor,
                   CheckpointerConfig{.pages_per_step = 2, .publish_all = true});

    c.SubmitRun(scheduler_, &gate_, 0);
    Drain(c);
    ASSERT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(target.written(), (std::vector<PageId>{200, 201, 202, 203}));
}

// WAL-AF-001-S3, and goal run G1796950862829 for the share: a spread run
// holds its steps to a line over the spread less the publish's tenth - here
// five steps over 900 us, one each 180 us.
TEST_F(CheckpointTaskTest, APacedRunHoldsItsStepsToTheLine) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));  // five steps of two
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);
    stats::CheckpointLog::ResetForTest();  // the process's log: this cell's row alone

    c->SubmitRun(scheduler_, &gate_, 0);
    for (std::uint64_t step = 1; step <= 5; ++step) {
        Settle(*c);
        ASSERT_EQ(target.batches(), step) << "a step ran ahead of its line, or not at all";
        if (step == 5) break;
        ASSERT_TRUE(c->run_in_flight());
        clock_.Advance(179'999);
        Settle(*c);
        ASSERT_EQ(target.batches(), step) << "the park ended short of its line";
        clock_.Advance(1);
    }
    // Nothing is left to hold back after the last step: the run ends with
    // the clock where the fourth park left it.
    EXPECT_FALSE(c->run_in_flight());
    EXPECT_EQ(anchor.publishes(), 1u);
    const std::vector<stats::CheckpointRecord> rows = stats::CheckpointLog::Snapshot();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].pace_wait_us, 720u);
}

// The line is of progress against the clock, never a gap between two steps:
// a run that fell behind it parks no more until it is ahead again.
TEST_F(CheckpointTaskTest, APacedRunBehindItsLineTakesNoPark) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);

    c->SubmitRun(scheduler_, &gate_, 0);
    Settle(*c);
    ASSERT_EQ(target.batches(), 1u);
    clock_.Advance(10'000'000);  // ten spreads late
    Settle(*c);
    EXPECT_FALSE(c->run_in_flight()) << "a late run parked for its pace";
    EXPECT_EQ(target.batches(), 5u);
    EXPECT_EQ(anchor.publishes(), 1u);
}

// R5: a synchronous run - mount's, shutdown's - reads no spread.
TEST_F(CheckpointTaskTest, ASynchronousRunTakesNoPace) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);
    stats::CheckpointLog::ResetForTest();

    ASSERT_TRUE(c->RunGated(&gate_, 0).ok());
    EXPECT_EQ(target.batches(), 5u);
    EXPECT_EQ(anchor.publishes(), 1u);
    const std::vector<stats::CheckpointRecord> rows = stats::CheckpointLog::Snapshot();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].pace_wait_us, 0u);
}

// The publish's batches take the rest of the line: from its collection to
// the spread's end. Five steps leave the clock at 720 us of a 1,000 us
// spread, so five batches have 280 us: one each 56 us. A paced batch asks
// for a backlog sync, the last for none - the publish's own sync follows it.
TEST_F(CheckpointTaskTest, APacedPublishHoldsItsBatchesToTheRestOfTheLine) {
    StickyTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);

    c->SubmitRun(scheduler_, &gate_, 0);
    for (std::uint64_t step = 1; step <= 4; ++step) {
        Settle(*c);
        ASSERT_EQ(target.flushes(), step);
        clock_.Advance(180'000);
    }
    const std::uint64_t asked_by_steps = 5;
    for (std::uint64_t batch = 1; batch <= 5; ++batch) {
        Settle(*c);
        ASSERT_EQ(target.flushes(), 5 + batch) << "a publish batch ran ahead of its line";
        if (batch == 5) break;
        ASSERT_TRUE(c->run_in_flight());
        EXPECT_EQ(target.backlogs(), asked_by_steps + batch);
        clock_.Advance(55'999);
        Settle(*c);
        ASSERT_EQ(target.flushes(), 5 + batch) << "the park ended short of its line";
        clock_.Advance(1);
    }
    EXPECT_FALSE(c->run_in_flight());
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(target.backlogs(), asked_by_steps + 4) << "the last batch asked for a backlog sync";
}

// A batch that wrote nothing - another writer carried its pages - asks for no
// backlog sync: a sync with nothing to push is a cache flush beside the log.
TEST_F(CheckpointTaskTest, APacedBatchThatWroteNothingAsksForNoBacklogSync) {
    StickyTarget target;
    target.writes = false;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);

    c->SubmitRun(scheduler_, &gate_, 0);
    for (int turn = 0; turn < 1000 && c->run_in_flight(); ++turn) {
        clock_.Advance(100'000);
        scheduler_.RunOnce();
    }
    ASSERT_FALSE(c->run_in_flight());
    EXPECT_EQ(target.flushes(), 10u);
    EXPECT_EQ(target.backlogs(), 0u);
}

// WAL-AF-003-S1: a run asks for a backlog sync by the pages it wrote since
// its last request, here at the server's step of 64 pages. A written page
// leaves the scripted table, so the publish finds nothing to write and every
// request counted is a step's or the steps' last (R4).
class BacklogByPagesTest : public CheckpointTaskTest {
protected:
    std::uint64_t Requests(std::size_t pages, std::size_t backlog_pages) {
        CountingTarget target;
        target.SetDirty(Pages(static_cast<int>(pages), 1));
        InMemoryCheckpointAnchor anchor;
        Checkpointer c(*wal_, target, txns_, anchor,
                       CheckpointerConfig{.pages_per_step = 64, .backlog_pages = backlog_pages});
        c.SubmitRun(scheduler_, &gate_, 0);
        Drain(c);
        EXPECT_FALSE(c.run_in_flight());
        EXPECT_EQ(anchor.publishes(), 1u);
        EXPECT_EQ(target.batches(), (pages + 63) / 64) << "the publish wrote, or a step did not";
        return target.backlogs;
    }

private:
    // Reports what it wrote, as a store does, and counts the requests.
    class CountingTarget final : public ScriptedTarget {
    public:
        StatusOr<std::size_t> WritePages(std::span<const PageId> ids, Lsn* /*defer*/) override {
            if (Status s = FlushPages(ids); !s.ok()) return s;
            return ids.size();
        }
        void RequestBacklogSync() override { ++backlogs; }
        std::uint64_t backlogs = 0;
    };
};

// At 64, the default, a request after every full step, as before the setting.
TEST_F(BacklogByPagesTest, AtOneStepEveryStepAsks) {
    EXPECT_EQ(Requests(320, 64), 5u);
}

// At 128 every other step asks; the fifth step's 64 pages are asked about
// once when the steps end (R4).
TEST_F(BacklogByPagesTest, AtTwoStepsEveryOtherStepAsksAndTheRestOnceAtTheEnd) {
    EXPECT_EQ(Requests(320, 128), 3u);
    EXPECT_EQ(Requests(256, 128), 2u) << "the steps ended on a request and asked again";
}

// A partial last step counts what it wrote: at 64 its 44 pages ask at the
// steps' end, as the step asked before the setting; at 128 they join the
// fourth step's count below the setting and ask once at the end.
TEST_F(BacklogByPagesTest, APartialLastStepIsAskedAboutOnce) {
    EXPECT_EQ(Requests(300, 64), 5u);
    EXPECT_EQ(Requests(300, 128), 3u);
    EXPECT_EQ(Requests(44, 128), 1u);
}

// R3: the log's stop ends a paced park, and the run with it - no anchor.
TEST_F(CheckpointTaskTest, AStoppedLogEndsAPacedPark) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);

    c->SubmitRun(scheduler_, &gate_, 0);
    Settle(*c);
    ASSERT_EQ(target.batches(), 1u);
    ASSERT_TRUE(c->run_in_flight());
    device_->FailNextSync(Status::IoError("injected: the log's sync failed"));
    EXPECT_FALSE(wal_->Commit(7, DurabilityClass::kStrict).ok());
    ASSERT_TRUE(wal_->stopped());
    Settle(*c);  // the clock has not moved
    EXPECT_FALSE(c->run_in_flight()) << "the park outlived the log's stop";
    EXPECT_EQ(target.batches(), 1u);
    EXPECT_EQ(anchor.publishes(), 0u);
}

// A run whose steps ran past the spread publishes with no park.
TEST_F(CheckpointTaskTest, APublishPastTheSpreadTakesNoPark) {
    StickyTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);

    c->SubmitRun(scheduler_, &gate_, 0);
    Settle(*c);
    ASSERT_EQ(target.flushes(), 1u);
    clock_.Advance(1'000'000);  // the whole spread, inside the steps
    Settle(*c);
    EXPECT_FALSE(c->run_in_flight());
    EXPECT_EQ(target.flushes(), 10u);
    EXPECT_EQ(anchor.publishes(), 1u);
}

// R3: a paced park holds nothing, and shutdown's abandon leaves it behind -
// the synchronous run after it starts fresh and goes straight through.
TEST_F(CheckpointTaskTest, AnAbandonedPacedParkHoldsNothing) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = MakePaced(target, anchor, 1'000'000);

    c->SubmitRun(scheduler_, &gate_, 0);
    Settle(*c);
    ASSERT_EQ(target.batches(), 1u);
    ASSERT_TRUE(c->run_in_flight());
    c->Abandon();
    ASSERT_TRUE(c->RunGated(&gate_, 0).ok());
    EXPECT_EQ(anchor.publishes(), 1u);
    // The parked frame, polled once its deadline passes, ends nothing.
    clock_.Advance(1'000'000);
    for (int turn = 0; turn < 8; ++turn) scheduler_.RunOnce();
    EXPECT_EQ(anchor.publishes(), 1u);
}

TEST_F(CheckpointTaskTest, ARunOfNStepsSpansAtLeastNIterations) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));  // five steps of two
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    c->SubmitRun(scheduler_, &gate_, 0);
    const int turns = Drain(*c);
    EXPECT_EQ(target.batches(), 5u);
    EXPECT_GE(turns, 5) << "steps were taken more than one per reactor iteration";
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(c->stats().completed, 1u);
}

TEST_F(CheckpointTaskTest, AForegroundTaskIsPolledBetweenTwoSteps) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    c->SubmitRun(scheduler_, &gate_, 0);
    scheduler_.RunOnce();  // the run's Start
    std::vector<std::uint64_t> seen;
    Checkpointer* run = c.get();
    auto foreground = [](ScriptedTarget* t, Checkpointer* r,
                         std::vector<std::uint64_t>* out) -> sched::Coro {
        while (r->run_in_flight()) {
            out->push_back(t->batches());
            co_await sched::Yield{};
        }
        co_return Status::OK();
    };
    scheduler_.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                          foreground(&target, run, &seen)));
    Drain(*c);
    const bool between = std::any_of(seen.begin(), seen.end(), [](std::uint64_t b) {
        return b > 0 && b < 5;
    });
    EXPECT_TRUE(between) << "the foreground task never ran while the run was between steps";
}

TEST_F(CheckpointTaskTest, ATickDuringARunSubmitsNothing) {
    ScriptedTarget target;
    target.SetDirty(Pages(10, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    const std::uint64_t edges_before = CheckpointCensus::Of(0).run_edges.load();
    c->SubmitRun(scheduler_, &gate_, 0);
    scheduler_.RunOnce();
    c->SubmitRun(scheduler_, &gate_, 0);  // the next tick, mid-run
    Drain(*c);
    for (int i = 0; i < 10; ++i) scheduler_.RunOnce();  // anything a second task would do
    EXPECT_EQ(c->stats().started, 1u);
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(CheckpointCensus::Of(0).run_edges.load() - edges_before, 2u)
        << "a second task ran: one run is two edges";
    EXPECT_TRUE(CheckpointCensus::Of(0).last_completed.load());
}

TEST_F(CheckpointTaskTest, ShutdownCheckpointsPublishWithARunParkedOnAnotherCore) {
    ScriptedTarget parked_target;
    parked_target.SetDirty(Pages(10, 1));
    ScriptedTarget other_target;
    InMemoryCheckpointAnchor parked_anchor;
    InMemoryCheckpointAnchor core1_anchor;
    InMemoryCheckpointAnchor core0_anchor;
    auto core2 = Make(parked_target, parked_anchor);
    auto core1 = Make(other_target, core1_anchor);
    auto core0 = Make(other_target, core0_anchor);

    // Core 2's run takes the gate and parks mid-steps; its reactor stops.
    core2->SubmitRun(scheduler_, &gate_, 2);
    scheduler_.RunOnce();
    scheduler_.RunOnce();
    ASSERT_TRUE(core2->run_in_flight());
    ASSERT_EQ(parked_target.batches(), 1u);

    // Shutdown: every core's run abandoned first, then each checkpoint.
    core2->Abandon();
    core1->Abandon();
    core0->Abandon();
    ASSERT_TRUE(core1->RunGated(&gate_, 1).ok());
    ASSERT_TRUE(core0->RunGated(&gate_, 0).ok());
    EXPECT_EQ(core1_anchor.publishes(), 1u) << "core 1's shutdown checkpoint skipped";
    EXPECT_EQ(core0_anchor.publishes(), 1u) << "core 0's shutdown checkpoint skipped";
    EXPECT_FALSE(core2->run_in_flight());
    EXPECT_FALSE(core2->in_progress());

    // The parked frame, polled after all, touches nothing.
    scheduler_.RunOnce();
    EXPECT_EQ(parked_target.batches(), 1u);
    EXPECT_EQ(parked_anchor.publishes(), 0u);
}

// KG-216 (EY-S5): a frame `Abandon` left parked, whose park then fails, is
// polled again. It reads its generation before the park's status, so it
// ends no run: not a newer task's, and not the one `Abandon` already closed,
// whose report is null.
TEST_F(CheckpointTaskTest, AnAbandonedFramesFailedParkEndsNoRunWhereNoneIsRunning) {
    HeldSyncTarget target;
    target.SetDirty(Pages(2, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    c->SubmitRun(scheduler_, &gate_, 0);
    for (int i = 0; i < 1000 && target.tickets() == 0; ++i) scheduler_.RunOnce();
    ASSERT_EQ(target.tickets(), 1u) << "the run did not reach its data sync";
    ASSERT_TRUE(c->run_in_flight());

    c->Abandon();
    ASSERT_FALSE(c->run_in_flight());
    // The abandoned frame is still parked on its sync, and is polled.
    const std::uint64_t parked = target.polls();
    scheduler_.RunOnce();
    ASSERT_GT(target.polls(), parked) << "the abandoned frame is not parked on the held sync";
    target.Release();  // its park ends, failed
    for (int i = 0; i < 10; ++i) scheduler_.RunOnce();
    // It was polled past the park and is gone: nothing asks the sync again.
    const std::uint64_t ended = target.polls();
    scheduler_.RunOnce();
    EXPECT_EQ(target.polls(), ended) << "the abandoned frame never left its park";
    EXPECT_FALSE(c->run_in_flight());
    EXPECT_EQ(anchor.publishes(), 0u);
    EXPECT_EQ(c->stats().completed, 0u);
}

TEST_F(CheckpointTaskTest, AnAbandonedFramesFailedParkDoesNotEndANewerTasksRun) {
    HeldSyncTarget target;
    target.SetDirty(Pages(2, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    c->SubmitRun(scheduler_, &gate_, 0);
    for (int i = 0; i < 1000 && target.tickets() == 0; ++i) scheduler_.RunOnce();
    ASSERT_EQ(target.tickets(), 1u) << "the run did not reach its data sync";
    c->Abandon();

    // A newer task, mid-run when the abandoned frame's park fails.
    target.SetDirty(Pages(10, 1));
    c->SubmitRun(scheduler_, &gate_, 0);
    scheduler_.RunOnce();
    scheduler_.RunOnce();
    ASSERT_TRUE(c->run_in_flight());
    ASSERT_EQ(anchor.publishes(), 0u) << "the newer run ended before the cell's window";
    target.Release();
    scheduler_.RunOnce();
    EXPECT_TRUE(c->run_in_flight()) << "the abandoned frame ended the newer task's run";

    Drain(*c);
    EXPECT_FALSE(c->run_in_flight());
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(c->stats().completed, 1u);
    EXPECT_TRUE(CheckpointCensus::Of(0).last_completed.load());
}

TEST_F(CheckpointTaskTest, AShutdownCheckpointStartsFromItsOwnBegin) {
    ScriptedTarget target;
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);

    // A real record for the parked snapshot's oldest page to point at.
    auto old = wal_->Append({RecordType::kCheckpointEnd, kNoTxnId, kInvalidPageId, 0},
                            std::vector<std::byte>(kCheckpointEndPayloadSize));
    ASSERT_TRUE(old.ok());
    target.SetDirty(Pages(10, old.value()));
    c->SubmitRun(scheduler_, &gate_, 0);
    scheduler_.RunOnce();
    scheduler_.RunOnce();
    ASSERT_TRUE(c->in_progress());

    // Shutdown: abandoned, the store synced (nothing dirty), then a fresh run.
    c->Abandon();
    target.SetDirty({});
    ASSERT_TRUE(c->RunGated(&gate_, 0).ok());
    ASSERT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, anchor.anchor().checkpoint_lsn)
        << "the shutdown checkpoint published the parked snapshot's redo start";
    EXPECT_GT(anchor.anchor().redo_start_lsn, old.value());
}

TEST_F(CheckpointTaskTest, AParkedRunHoldsNoPin) {
    // BI-R3's pin half, which the suspend audit checks on core 0 only.
    auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/512, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    auto store = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{4096},
                                                /*first_new_page_id=*/16);
    ASSERT_TRUE(store.ok());
    for (int i = 0; i < 12; ++i) {
        auto made = store.value()->CreateNew();
        ASSERT_TRUE(made.ok());
        storage::FormatPage(made.value().second.bytes(), PageType::kHeap);
    }
    storage::PageStoreCheckpointTarget target(*store.value());
    InMemoryCheckpointAnchor anchor;
    Checkpointer c(*wal_, target, txns_, anchor, CheckpointerConfig{.pages_per_step = 3});
    c.SubmitRun(scheduler_, &gate_, 0);
    int turns = 0;
    while (c.run_in_flight() && turns < 100) {
        scheduler_.RunOnce();
        ++turns;
        EXPECT_EQ(store.value()->live_pins(), 0u) << "a pin outlived the poll, at turn " << turns;
    }
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_GE(turns, 4);
}

// ---- The gate's rotation (BI-Q7 (a)) ---------------------------------------

// Four cores staggered over a 5 s period, each run 2 s long: the shape that
// let cores 0 and 2 win every period and cores 1 and 3 skip for good.
std::vector<int> EntriesOverTime(std::uint64_t rotation) {
    CheckpointGate gate;
    gate.SetRotation(rotation);
    constexpr std::uint64_t kSec = 1'000'000'000;
    constexpr std::uint64_t kPeriod = 5 * kSec;
    constexpr std::uint64_t kRun = 2 * kSec;
    std::vector<int> entries(4, 0);
    std::optional<CheckpointGate::Hold> running;  // the run in progress, if any
    std::uint64_t running_until = 0;
    for (std::uint64_t t = 0; t < 60 * kSec; t += kSec / 4) {
        if (running.has_value() && t >= running_until) running.reset();
        for (std::uint32_t core = 0; core < 4; ++core) {
            if (t % kPeriod != core * kPeriod / 4) continue;  // this core's tick
            if (running.has_value()) {
                const CheckpointGate::Hold attempt(&gate, core, t);  // refused; the ask counts
                continue;
            }
            running.emplace(&gate, core, t);
            if (!running->entered()) {
                running.reset();
                continue;
            }
            ++entries[core];
            running_until = t + kRun;
        }
    }
    return entries;
}

TEST(CheckpointGateRotationTest, EveryCoreRunsWhenRunsOutlastTheStagger) {
    const std::vector<int> fixed = EntriesOverTime(5'000'000'000);
    for (int core = 0; core < 4; ++core) {
        EXPECT_GE(fixed[core], 2) << "core " << core << " ran " << fixed[core] << " times in 60 s";
    }
}

TEST(CheckpointGateRotationTest, ACoreThatStoppedAskingDoesNotHoldTheRestBack) {
    CheckpointGate gate;
    constexpr std::uint64_t kPeriod = 1000;
    gate.SetRotation(kPeriod);
    { const CheckpointGate::Hold first(&gate, 1, 0); ASSERT_TRUE(first.entered()); }
    // Core 0 asks while core 1 has the run, and never asks again: inside the
    // period it is owed the next turn ...
    {
        const CheckpointGate::Hold held(&gate, CheckpointGate::kAnyCore, 0);
        const CheckpointGate::Hold refused(&gate, 0, 10);
        ASSERT_FALSE(refused.entered());
    }
    { const CheckpointGate::Hold early(&gate, 1, 500); EXPECT_FALSE(early.entered()); }
    // ... through the second period too (DH: a tick that fires late is not a
    // core that stopped asking) ...
    { const CheckpointGate::Hold still(&gate, 1, 10 + kPeriod + 1); EXPECT_FALSE(still.entered()); }
    // ... and past that, core 1 goes again.
    {
        const CheckpointGate::Hold late(&gate, 1,
                                        10 + CheckpointGate::kRecentAskPeriods * kPeriod + 1);
        EXPECT_TRUE(late.entered());
    }
}

TEST(CheckpointGateRotationTest, AnAttemptNamingNoCoreIsNeverRotatedAway) {
    // Shutdown's and mount's attempt must not skip because a cadence turn is
    // owed to another core.
    CheckpointGate gate;
    gate.SetRotation(1000);
    { const CheckpointGate::Hold owed(&gate, 3, 0); }  // core 3 asked and ran: entry at 0
    { const CheckpointGate::Hold asked(&gate, 2, 5); } // core 2 asked: owed the turn, too soon
    const CheckpointGate::Hold shutdown(&gate);
    EXPECT_TRUE(shutdown.entered());
}

TEST(CheckpointGateRotationTest, AnAskStampedAfterThisCoresReadingStillCounts) {
    // Two cores read one clock at different instants: core 1's ask, stamped
    // later than core 0's reading, is recent, not ancient.
    CheckpointGate gate;
    gate.SetRotation(1000);
    { const CheckpointGate::Hold ran(&gate, 0, 100); ASSERT_TRUE(ran.entered()); }
    {
        const CheckpointGate::Hold held(&gate, CheckpointGate::kAnyCore, 0);
        const CheckpointGate::Hold asked(&gate, 1, 900);  // refused: the run is held
        ASSERT_FALSE(asked.entered());
    }
    // Core 0's reading predates core 1's ask, and is past the spacing (DH),
    // so it is the turn, not the spacing, that refuses it.
    const CheckpointGate::Hold behind(&gate, 0, 800);
    EXPECT_FALSE(behind.entered()) << "core 1, which never ran, is owed the turn";
}

// ---- The cadence is the instance's (DH-Q10 (a)) -----------------------------

// Four cores ticking in phase, `skew` apart in `order`, each run `run` long:
// how often each core entered over `periods` periods, and when.
struct InPhase {
    std::vector<int> entries = std::vector<int>(4, 0);
    std::vector<std::uint64_t> at;
};
InPhase InPhaseEntries(std::uint64_t period, std::uint64_t skew, std::uint64_t run, int periods,
                       const std::vector<std::uint32_t>& order = {0, 1, 2, 3}) {
    CheckpointGate gate;
    gate.SetRotation(period);
    InPhase out;
    std::uint64_t running_until = 0;
    std::optional<CheckpointGate::Hold> running;
    for (int n = 1; n <= periods; ++n) {
        for (std::size_t i = 0; i < order.size(); ++i) {
            const std::uint64_t t = static_cast<std::uint64_t>(n) * period + i * skew;
            if (running.has_value() && t >= running_until) running.reset();
            if (running.has_value()) {
                const CheckpointGate::Hold attempt(&gate, order[i], t);  // refused; the ask counts
                EXPECT_FALSE(attempt.entered());
                continue;
            }
            running.emplace(&gate, order[i], t);
            if (!running->entered()) {
                running.reset();
                continue;
            }
            ++out.entries[order[i]];
            out.at.push_back(t);
            running_until = t + run;
        }
    }
    return out;
}

TEST(CheckpointGateCadenceTest, OneRunAPeriodEachCoreInTurn) {
    constexpr std::uint64_t kMs = 1'000'000;
    // A run (2 ms) shorter than the skew between two cores' ticks (3 ms):
    // the next core in turn asks after it has ended, and still waits.
    const InPhase ran = InPhaseEntries(5000 * kMs, 3 * kMs, 2 * kMs, /*periods=*/12);
    ASSERT_EQ(ran.at.size(), 12u) << "one run a period";
    for (int core = 0; core < 4; ++core) EXPECT_EQ(ran.entries[core], 3) << "core " << core;
    for (std::size_t i = 1; i < ran.at.size(); ++i) {
        EXPECT_GE(ran.at[i] - ran.at[i - 1], 5000 * kMs - 9 * kMs) << "run " << i;
        EXPECT_LE(ran.at[i] - ran.at[i - 1], 5000 * kMs + 9 * kMs) << "run " << i;
    }
}

TEST(CheckpointGateCadenceTest, TheOrderOfArrivalDoesNotChooseTheCore) {
    constexpr std::uint64_t kMs = 1'000'000;
    // Core 3 always asks first, and the turn still goes round: the first
    // asker is refused when the turn is another core's.
    const InPhase ran = InPhaseEntries(5000 * kMs, 3 * kMs, 2 * kMs, /*periods=*/12, {3, 2, 1, 0});
    ASSERT_EQ(ran.at.size(), 12u);
    for (int core = 0; core < 4; ++core) EXPECT_EQ(ran.entries[core], 3) << "core " << core;
}

TEST(CheckpointGateCadenceTest, ATickThatFiresLateDoesNotTakeAnotherCoresTurn) {
    // Core 0's second tick fires 10 late, by which time core 1's ask of the
    // first period is more than one period old. Were "recent" one period,
    // core 0 would read core 1 as a core that stopped asking and run again.
    CheckpointGate gate;
    gate.SetRotation(1000);
    { const CheckpointGate::Hold first(&gate, 0, 1000); ASSERT_TRUE(first.entered()); }
    { const CheckpointGate::Hold soon(&gate, 1, 1003); ASSERT_FALSE(soon.entered()); }
    { const CheckpointGate::Hold late(&gate, 0, 2010); EXPECT_FALSE(late.entered()); }
    { const CheckpointGate::Hold owed(&gate, 1, 2020); EXPECT_TRUE(owed.entered()); }
}

TEST(CheckpointGateCadenceTest, ARunThatOutlastsThePeriodCostsATurnNotACore) {
    constexpr std::uint64_t kMs = 1'000'000;
    // Every run is 1.2 periods long, so every second period meets it: the
    // cores still take turns, at half the rate.
    const InPhase ran = InPhaseEntries(5000 * kMs, 3 * kMs, 6000 * kMs, /*periods=*/16);
    EXPECT_EQ(ran.at.size(), 8u);
    for (int core = 0; core < 4; ++core) EXPECT_EQ(ran.entries[core], 2) << "core " << core;
}

TEST(CheckpointGateCadenceTest, AnAttemptNamingNoCoreIsNotSpaced) {
    // Shutdown's, mount's and SYNC's runs are not the cadence's: one is
    // admitted right behind a cadence run and does not push the next back.
    CheckpointGate gate;
    gate.SetRotation(1000);
    { const CheckpointGate::Hold cadence(&gate, 0, 1000); ASSERT_TRUE(cadence.entered()); }
    { const CheckpointGate::Hold sync(&gate); EXPECT_TRUE(sync.entered()); }
    { const CheckpointGate::Hold soon(&gate, 1, 1400); EXPECT_FALSE(soon.entered()); }
    { const CheckpointGate::Hold next(&gate, 1, 2000); EXPECT_TRUE(next.entered()); }
}

TEST(CheckpointGateRotationTest, FirstComeStarvesHalfTheCores) {
    // The defect the rotation exists for, shown on the unrotated gate.
    const std::vector<int> first_come = EntriesOverTime(0);
    EXPECT_EQ(first_come[1], 0);
    EXPECT_EQ(first_come[3], 0);
}

// ---- WAL-AG-001: a cadence period with little log is not taken -------------

// The tests' cadence period for the time bound: far longer than any cell's
// clock moves, unless a cell moves it on purpose.
constexpr std::uint64_t kIdlePeriod = 1'000'000'000;

// A core with no mark - before its first cadence publish - always runs (R1).
TEST(CheckpointGateIdleTest, ACoreWithNoMarkAlwaysEnters) {
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * (100), kIdlePeriod);
    const CheckpointGate::Hold first(&gate, 0, 0, /*appended=*/0);
    EXPECT_TRUE(first.entered());
    EXPECT_EQ(gate.idle_skipped(), 0u);
}

// At the threshold the period is not taken; one byte over, it is (R1).
TEST(CheckpointGateIdleTest, AtTheThresholdSkipsAndOneByteOverEnters) {
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * (100), kIdlePeriod);
    gate.Mark(0, 1000, 0);
    {
        const CheckpointGate::Hold same(&gate, 0, 0, 1000);
        EXPECT_FALSE(same.entered());
        EXPECT_TRUE(same.idle()) << "an idle instance - nothing appended - is the case of zero";
    }
    {
        const CheckpointGate::Hold at(&gate, 0, 0, 1100);
        EXPECT_FALSE(at.entered());
        EXPECT_TRUE(at.idle());
    }
    EXPECT_EQ(gate.idle_skipped(), 2u);
    const CheckpointGate::Hold over(&gate, 0, 0, 1101);
    EXPECT_TRUE(over.entered());
    EXPECT_EQ(gate.skipped(), 0u) << "an idle skip is not counted as another run's or turn's";
}

// `checkpoint_skip_log_percent = 0` takes every period.
TEST(CheckpointGateIdleTest, OffTakesEveryPeriod) {
    CheckpointGate gate;
    gate.SetIdleSkip(0, 1u << 20, kIdlePeriod);
    gate.Mark(0, 1000, 0);
    const CheckpointGate::Hold same(&gate, 0, 0, 1000);
    EXPECT_TRUE(same.entered());
}

// An attempt naming no core - mount's, shutdown's, `SYNC`'s - is never
// idle (R4).
TEST(CheckpointGateIdleTest, AnAttemptNamingNoCoreIsNeverIdle) {
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * (100), kIdlePeriod);
    gate.Mark(0, 1000, 0);
    const CheckpointGate::Hold sync(&gate);
    EXPECT_TRUE(sync.entered());
}

// Q5 (a): the skipped turn is not an entry, so the core in turn is the one
// due next period, and the other core is not let in ahead of it.
TEST(CheckpointGateIdleTest, ASkippedTurnStaysWithItsCore) {
    constexpr std::uint64_t kPeriod = 1000;
    CheckpointGate gate;
    gate.SetRotation(kPeriod);
    gate.SetIdleSkip(1, 100 * (100), kIdlePeriod);
    // Core 0 runs at t=1000, core 1 at t=2000; both publish at append 500.
    { const CheckpointGate::Hold r(&gate, 0, 1000, 0); ASSERT_TRUE(r.entered()); }
    { const CheckpointGate::Hold r(&gate, 1, 2000, 0); ASSERT_TRUE(r.entered()); }
    gate.Mark(0, 500, 0);
    gate.Mark(1, 500, 0);
    // Periods 3 and 4: core 0 is in turn and idle; core 1 is refused its
    // ask as not its turn.
    for (std::uint64_t t : {3000ULL, 4000ULL}) {
        const CheckpointGate::Hold zero(&gate, 0, t, 550);
        EXPECT_TRUE(zero.idle()) << t;
        const CheckpointGate::Hold one(&gate, 1, t + 1, 550);
        EXPECT_FALSE(one.entered()) << t;
        EXPECT_FALSE(one.idle()) << "core 1's refusal is the turn's, read before its log";
    }
    // Period 5: the log passed the threshold; core 0, still in turn, runs.
    { const CheckpointGate::Hold one(&gate, 1, 5000, 700); EXPECT_FALSE(one.entered()); }
    const CheckpointGate::Hold zero(&gate, 0, 5001, 700);
    EXPECT_TRUE(zero.entered());
    EXPECT_EQ(gate.idle_skipped(), 2u);
}

// R7's figure: the log since the oldest mark, 0 before any.
TEST(CheckpointGateIdleTest, TheLogSinceTheOldestMark) {
    CheckpointGate gate;
    EXPECT_EQ(gate.LogSinceOldestMark(5000), 0u);
    gate.Mark(1, 3000, 0);
    gate.Mark(0, 1000, 0);
    EXPECT_EQ(gate.LogSinceOldestMark(5000), 4000u);
}

// ---- WAL-AH-001: a run asked for by the log accumulated --------------------

// Off by default: no threshold, nothing due at any amount of log.
TEST(CheckpointGateVolumeTest, WithNoThresholdNothingIsDue) {
    CheckpointGate gate;
    EXPECT_FALSE(gate.VolumeDue(1u << 30));
    EXPECT_EQ(gate.LogSinceNewestMark(1u << 30), 0u) << "no mark and no base";
    const CheckpointGate::Hold asked(&gate, 0, 0, 1u << 30, /*by_volume=*/true);
    EXPECT_FALSE(asked.entered()) << "a volume ask entered a gate with no threshold";
}

TEST(CheckpointGateVolumeTest, ARunLeavesNoMoreThanTheThresholdAndNothingOnceQuiet) {
    CheckpointGate gate;
    EXPECT_EQ(gate.LeaveBytes(1'000), 0u) << "no threshold, nothing left";
    gate.SetVolumeAsk(/*threshold_bytes=*/500, /*appended=*/0);
    gate.SetIdleSkip(/*percent=*/10, /*base_bytes=*/500, /*period_ns=*/1'000);
    gate.Mark(0, /*appended=*/1'000, /*now=*/1);
    EXPECT_EQ(gate.LeaveBytes(1'050), 0u);
    EXPECT_EQ(gate.LeaveBytes(1'051), 500u);
}

// At one core, with nothing appended after it, a run that left pages is owed
// one more after the forced periods; that one leaves none and ends it.
TEST(CheckpointGateVolumeTest, ARunThatLeftPagesIsOwedOneMoreOnAQuietLog) {
    CheckpointGate gate;
    gate.SetVolumeAsk(/*threshold_bytes=*/500, /*appended=*/0);
    gate.SetIdleSkip(/*percent=*/10, /*base_bytes=*/500, kIdlePeriod);
    constexpr std::uint64_t kForced = CheckpointGate::kIdleSkipMaxPeriods * kIdlePeriod;
    gate.Mark(0, /*appended=*/1'000, /*now=*/0, /*wrote_inside=*/false, /*left=*/true);
    { const CheckpointGate::Hold r(&gate, 0, kForced - 1, 1'000); EXPECT_TRUE(r.idle()); }
    {
        const CheckpointGate::Hold r(&gate, 0, kForced, 1'000);
        ASSERT_TRUE(r.entered()) << "the pages left stay dirty for as long as the log is quiet";
        EXPECT_EQ(gate.LeaveBytes(1'000), 0u);
        gate.Mark(0, /*appended=*/1'010, /*now=*/kForced);  // the run's own records
    }
    const CheckpointGate::Hold after(&gate, 0, 10 * kForced, 1'010);
    EXPECT_TRUE(after.idle()) << "the owed run was taken and still another is";
}

// Before any publish the log is measured from where the ask was set; after
// one, from the newest mark of any core (Q2 (a)). Due at the threshold.
TEST(CheckpointGateVolumeTest, DueAtTheThresholdSinceTheNewestMark) {
    CheckpointGate gate;
    gate.SetVolumeAsk(1000, /*appended=*/500);
    EXPECT_EQ(gate.LogSinceNewestMark(500), 0u);
    EXPECT_FALSE(gate.VolumeDue(1499));
    EXPECT_TRUE(gate.VolumeDue(1500));
    gate.Mark(1, 1200, 0);
    gate.Mark(0, 2000, 0);
    EXPECT_EQ(gate.LogSinceNewestMark(2600), 600u);
    EXPECT_EQ(gate.LogSinceOldestMark(2600), 1400u) << "the oldest mark's is the other figure (Q7)";
    EXPECT_FALSE(gate.VolumeDue(2999));
    EXPECT_TRUE(gate.VolumeDue(3000));
}

// A volume ask is admitted inside half a period of the last entry, where the
// clock's ask is refused (the spacing), and the clock's next ask is spaced
// off the volume entry.
TEST(CheckpointGateVolumeTest, AVolumeAskIsAdmittedPastTheSpacingAndStampsTheEntry) {
    constexpr std::uint64_t kPeriod = 1000;
    CheckpointGate gate;
    gate.SetRotation(kPeriod);
    gate.SetVolumeAsk(100, 0);
    { const CheckpointGate::Hold first(&gate, 0, 0, 10); ASSERT_TRUE(first.entered()); }
    gate.Mark(0, 10, 0);
    { const CheckpointGate::Hold clock(&gate, 0, 100, 200); EXPECT_FALSE(clock.entered()); }
    {
        const CheckpointGate::Hold volume(&gate, 0, 100, 200, /*by_volume=*/true);
        EXPECT_TRUE(volume.entered());
    }
    EXPECT_EQ(gate.volume_entered(), 1u);
    gate.Mark(0, 200, 100);
    // 400 past the volume entry: inside half a period of it.
    { const CheckpointGate::Hold clock(&gate, 0, 500, 900); EXPECT_FALSE(clock.entered()); }
    { const CheckpointGate::Hold clock(&gate, 0, 600, 900); EXPECT_TRUE(clock.entered()); }
}

// An ask that finds a run in flight is not due, is refused if made anyway,
// and is not queued; and the threshold is read again under the hold, so two
// cores asking on one tick's reading get one run.
TEST(CheckpointGateVolumeTest, OneRunForOneThreshold) {
    CheckpointGate gate;
    gate.SetVolumeAsk(100, 0);
    {
        const CheckpointGate::Hold running(&gate, 0, 0, 150, /*by_volume=*/true);
        ASSERT_TRUE(running.entered());
        EXPECT_FALSE(gate.VolumeDue(150)) << "due while a run holds the gate";
        const CheckpointGate::Hold second(&gate, 1, 0, 150, /*by_volume=*/true);
        EXPECT_FALSE(second.entered());
    }
    gate.Mark(0, 160, 0);
    // Core 1 read 150 before core 0's publish moved the mark to 160.
    {
        const CheckpointGate::Hold stale(&gate, 1, 0, 150, /*by_volume=*/true);
        EXPECT_FALSE(stale.entered()) << "a second run for the threshold the first answered";
    }
    EXPECT_EQ(gate.volume_entered(), 1u);
    EXPECT_EQ(gate.skipped(), 2u) << "a refused volume ask is counted as any refused attempt";
    // The refusal left the gate free: the next threshold's ask enters.
    const CheckpointGate::Hold next(&gate, 1, 0, 300, /*by_volume=*/true);
    EXPECT_TRUE(next.entered());
}

// The rotation holds for a volume ask: the core in turn takes it.
TEST(CheckpointGateVolumeTest, TheCoreInTurnTakesTheVolumeRun) {
    constexpr std::uint64_t kPeriod = 1000;
    CheckpointGate gate;
    gate.SetRotation(kPeriod);
    gate.SetVolumeAsk(100, 0);
    { const CheckpointGate::Hold a(&gate, 0, 0, 10); ASSERT_TRUE(a.entered()); }  // core 0 runs
    gate.Mark(0, 10, 0);
    // Core 1 asks by the clock inside the spacing: refused, and now in turn.
    { const CheckpointGate::Hold a(&gate, 1, 0, 10); EXPECT_FALSE(a.entered()); }
    {
        const CheckpointGate::Hold zero(&gate, 0, 100, 200, /*by_volume=*/true);
        EXPECT_FALSE(zero.entered()) << "core 0 took a second turn";
    }
    const CheckpointGate::Hold one(&gate, 1, 100, 200, /*by_volume=*/true);
    EXPECT_TRUE(one.entered());
}

// A volume ask is past the idle test: at an idle percent of 100 the core's
// log equals the idle bytes at the threshold, and the clock's ask reads idle.
TEST(CheckpointGateVolumeTest, AVolumeAskIsNotReadAsIdle) {
    CheckpointGate gate;
    gate.SetIdleSkip(100, 100, kIdlePeriod);
    gate.SetVolumeAsk(100, 0);
    gate.Mark(0, 1000, 0);
    { const CheckpointGate::Hold clock(&gate, 0, 0, 1100); EXPECT_TRUE(clock.idle()); }
    const CheckpointGate::Hold volume(&gate, 0, 0, 1100, /*by_volume=*/true);
    EXPECT_TRUE(volume.entered());
}

// The task (H1): a check below the threshold submits nothing and appends
// nothing; at the threshold it runs, publishes and marks, so the next check
// finds nothing due until the threshold's bytes are appended again.
TEST_F(CheckpointTaskTest, ACheckAsksForARunOnlyAtTheThreshold) {
    constexpr std::uint64_t kThreshold = 4096;
    ScriptedTarget target;
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);
    gate_.SetVolumeAsk(kThreshold, wal_->appended_lsn());
    const Lsn from = wal_->appended_lsn();

    c->SubmitRunIfLogDue(scheduler_, &gate_, 0);
    EXPECT_FALSE(c->run_in_flight()) << "a check below the threshold submitted a task";
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 0u);
    EXPECT_EQ(wal_->appended_lsn(), from) << "a check appended a record";

    while (wal_->appended_lsn() - from < kThreshold) {
        ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    }
    c->SubmitRunIfLogDue(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u) << "the threshold was reached and no run was taken";
    EXPECT_EQ(gate_.volume_entered(), 1u);
    EXPECT_TRUE(c->task_report().by_volume);
    EXPECT_GE(c->task_report().log_since_newest_mark, kThreshold);

    const Lsn marked = wal_->appended_lsn();
    c->SubmitRunIfLogDue(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 1u) << "a second run with nothing appended since the mark";
    EXPECT_EQ(wal_->appended_lsn(), marked);

    // The clock's run is the other condition (Q3 (a)): taken as before, and
    // reported as the clock's.
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 2u);
    EXPECT_FALSE(c->task_report().by_volume);
    EXPECT_EQ(gate_.volume_entered(), 1u);
}

// A check with no gate, or while this checkpointer's task is in flight,
// submits nothing.
TEST_F(CheckpointTaskTest, ACheckWithNoGateSubmitsNothing) {
    ScriptedTarget target;
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);
    c->SubmitRunIfLogDue(scheduler_, nullptr, 0);
    EXPECT_FALSE(c->run_in_flight());
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 0u);
}

// The task: one cadence run publishes and marks; a period with nothing
// appended since is not taken - no record, no anchor (R2); once the log
// passes the threshold a run is taken.
TEST_F(CheckpointTaskTest, AnIdleCoreTakesNoRunUntilItsLogPassesTheThreshold) {
    ScriptedTarget target;
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);
    gate_.SetIdleSkip(1, 100 * (256), kIdlePeriod);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    const Lsn after_first = wal_->appended_lsn();

    for (int period = 0; period < 3; ++period) {
        c->SubmitRun(scheduler_, &gate_, 0);
        Drain(*c);
    }
    EXPECT_EQ(anchor.publishes(), 1u) << "an idle period was taken";
    EXPECT_EQ(wal_->appended_lsn(), after_first) << "a skipped period appended a record";
    EXPECT_EQ(gate_.idle_skipped(), 3u);
    EXPECT_EQ(c->stats().started, 1u);

    while (wal_->appended_lsn() - after_first <= 256) {
        ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    }
    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 2u) << "the log passed the threshold and no run was taken";
}

// A run that left a page tells the gate: at one core, with the log unmoved
// since, one more run is taken after the forced periods, the page lands, the
// landing passes it, and no further run is owed.
TEST_F(CheckpointTaskTest, AQuietInstanceLandsThePagesARunLeft) {
    ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
    const Lsn young = wal_->appended_lsn();
    ASSERT_TRUE(wal_->Commit(8, DurabilityClass::kGroup).ok());
    ScriptedTarget target;
    target.SetDirty({{100, young}});
    OneCoreAnchor anchor;
    NoAssertionDeclared none_declared;
    auto c = Make(target, anchor);
    c->SetAssertionPresence(&none_declared);
    gate_.SetVolumeAsk(1u << 20, /*appended=*/0);
    gate_.SetIdleSkip(/*percent=*/1, 100 * 256, kIdlePeriod);
    while (wal_->appended_lsn() <= 256) {
        ASSERT_TRUE(wal_->Commit(9, DurabilityClass::kGroup).ok());
    }
    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 1u);
    ASSERT_EQ(anchor.anchor().redo_start_lsn, young);
    ASSERT_EQ(target.batches(), 0u);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 1u) << "taken before the forced periods";
    clock_.Advance(CheckpointGate::kIdleSkipMaxPeriods * kIdlePeriod);
    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 2u) << "a quiet instance keeps the page it left";
    EXPECT_EQ(target.batches(), 1u);
    EXPECT_EQ(anchor.anchor().redo_start_lsn, anchor.anchor().checkpoint_lsn);
    clock_.Advance(100 * CheckpointGate::kIdleSkipMaxPeriods * kIdlePeriod);
    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 2u) << "an idle instance went on writing";
}

// A run that failed published nothing and sets no mark: the next period is
// taken, though nothing was appended since (R1).
TEST_F(CheckpointTaskTest, AFailedRunSetsNoMark) {
    HeldSyncTarget target;
    target.SetDirty(Pages(2, 1));
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);
    gate_.SetIdleSkip(1, 100 * (1u << 20), kIdlePeriod);

    c->SubmitRun(scheduler_, &gate_, 0);
    Settle(*c);
    target.Release();  // the held sync ends, failed
    Drain(*c);
    ASSERT_EQ(anchor.publishes(), 0u);

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(gate_.idle_skipped(), 0u) << "a failed run set a mark";
    EXPECT_EQ(anchor.publishes(), 1u);
}

// A synchronous run is never skipped and sets no mark (R4, R1).
TEST_F(CheckpointTaskTest, ASynchronousRunIsNotSkippedAndSetsNoMark) {
    ScriptedTarget target;
    InMemoryCheckpointAnchor anchor;
    auto c = Make(target, anchor);
    gate_.SetIdleSkip(1, 100 * (1u << 20), kIdlePeriod);

    ASSERT_TRUE(c->RunGated(&gate_, 0).ok());
    ASSERT_TRUE(c->RunGated(&gate_, 0).ok());
    EXPECT_EQ(anchor.publishes(), 2u);
    EXPECT_EQ(gate_.LogSinceOldestMark(wal_->appended_lsn()), 0u) << "a synchronous run marked";

    c->SubmitRun(scheduler_, &gate_, 0);
    Drain(*c);
    EXPECT_EQ(anchor.publishes(), 3u) << "the first cadence period after synchronous runs only";
}

// Q3 (b'): a moved log is left without a run at most `kIdleSkipMaxPeriods`
// periods after the instance's newest cadence publish; the core in turn runs
// then, whatever its log.
TEST(CheckpointGateIdleTest, AMovedLogIsTakenAfterTheMaxPeriods) {
    constexpr std::uint64_t kPeriod = 1000;
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * (100), kPeriod);
    gate.Mark(0, 1000, /*now=*/10'000);
    const std::uint64_t bound = 10'000 + CheckpointGate::kIdleSkipMaxPeriods * kPeriod;
    { const CheckpointGate::Hold early(&gate, 0, bound - 1, 1010); EXPECT_TRUE(early.idle()); }
    const CheckpointGate::Hold due(&gate, 0, bound, 1010);
    EXPECT_TRUE(due.entered()) << "a moved log was left past the bound";
}

// The idle instance is never forced: nothing appended since the newest mark.
TEST(CheckpointGateIdleTest, AnUnmovedLogIsNeverForced) {
    constexpr std::uint64_t kPeriod = 1000;
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * (100), kPeriod);
    gate.Mark(1, 900, 0);   // core 1's run, older
    gate.Mark(0, 1000, 0);  // the newest run; nothing appended since
    for (std::uint64_t t : {100'000ULL, 10'000'000ULL}) {
        const CheckpointGate::Hold one(&gate, 1, t, 1000);
        EXPECT_TRUE(one.idle()) << t;
    }
}

// Review L1: after a write and idleness, every core whose mark predates the
// write is forced in turn, four periods apart - not only the first - and
// once each has run past the write, none is.
TEST(CheckpointGateIdleTest, AWriteIsCarriedPastEveryCoresMark) {
    constexpr std::uint64_t kPeriod = 1000;
    constexpr std::uint64_t kForce = CheckpointGate::kIdleSkipMaxPeriods * kPeriod;
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * 100, kPeriod);
    gate.Mark(1, 980, 0);
    gate.Mark(0, 1000, 0);
    // A write of 50 bytes: core 1, in turn, is forced once four periods pass.
    { const CheckpointGate::Hold early(&gate, 1, kForce - 1, 1050); EXPECT_TRUE(early.idle()); }
    { const CheckpointGate::Hold r(&gate, 1, kForce, 1050); ASSERT_TRUE(r.entered()); }
    gate.Mark(1, 1100, kForce);
    // Core 0's mark (1000) predates the write: it is owed a run, four periods on.
    { const CheckpointGate::Hold early(&gate, 0, 2 * kForce - 1, 1100); EXPECT_TRUE(early.idle()); }
    { const CheckpointGate::Hold r(&gate, 0, 2 * kForce, 1100); ASSERT_TRUE(r.entered()); }
    gate.Mark(0, 1150, 2 * kForce);
    // Both past the write: nothing more is forced, however long.
    for (std::uint32_t core : {0u, 1u}) {
        const CheckpointGate::Hold quiet(&gate, core, 100 * kForce, 1150);
        EXPECT_TRUE(quiet.idle()) << core;
    }
}

// Review cut 1: an attempt naming no append point is never idle.
TEST(CheckpointGateIdleTest, AnAttemptNamingNoAppendPointIsNeverIdle) {
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * 100, kIdlePeriod);
    gate.Mark(0, 1000, 0);
    const CheckpointGate::Hold attempt(&gate, 0, 0);
    EXPECT_TRUE(attempt.entered());
}

// S2's eight-core idle cell: an ask that meets another core's run mid-way
// reads that run's own records as a moved log; refused by the hold, it must
// raise no floor, or every run re-arms the force and the idle instance runs
// one every five periods for good.
TEST(CheckpointGateIdleTest, AnAskRefusedByARunInProgressRaisesNoFloor) {
    constexpr std::uint64_t kPeriod = 1000;
    constexpr std::uint64_t kForce = CheckpointGate::kIdleSkipMaxPeriods * kPeriod;
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * 100, kPeriod);
    gate.Mark(1, 1000, 0);
    gate.Mark(0, 1000, 0);
    {
        // Core 0 runs at 1000 (a SYNC's run, naming no core, stands in for
        // any run in progress) and appends its records to 1088.
        const CheckpointGate::Hold running(&gate);
        ASSERT_TRUE(running.entered());
        // Core 1 asks mid-run, forced by time: refused by the hold.
        const CheckpointGate::Hold asked(&gate, 1, kForce, 1088);
        EXPECT_FALSE(asked.entered());
    }
    gate.Mark(0, 1088, kForce);
    // Core 1's mark (1000) is not owed a run: no write happened.
    for (std::uint64_t t : {2 * kForce, 10 * kForce}) {
        const CheckpointGate::Hold quiet(&gate, 1, t, 1088);
        EXPECT_TRUE(quiet.idle()) << t;
    }
}

// B1: a write that lands inside a run is absorbed by its mark; told so, the
// gate raises the floor there, and the other core is owed a run past it.
TEST(CheckpointGateIdleTest, AWriteInsideARunIsCarriedPastTheOtherCores) {
    constexpr std::uint64_t kPeriod = 1000;
    constexpr std::uint64_t kForce = CheckpointGate::kIdleSkipMaxPeriods * kPeriod;
    CheckpointGate gate;
    gate.SetIdleSkip(1, 100 * 100, kPeriod);
    gate.Mark(1, 1000, 0);
    gate.Mark(0, 1050, 0, /*wrote_inside=*/true);  // a 50-byte write inside core 0's run
    { const CheckpointGate::Hold zero(&gate, 0, 10 * kForce, 1050); EXPECT_TRUE(zero.idle()); }
    const CheckpointGate::Hold one(&gate, 1, kForce, 1050);
    EXPECT_TRUE(one.entered()) << "core 1's contribution was left below the write";
}

// The task: a commit that lands while a run is parked is reported to the
// gate, and core 1, marked before the run, is owed a run past it; with no
// commit, core 1 stays idle (the control). `kBeforeEnd` commits at a step's
// pace park (caught by the end record's place), `kAfterEnd` at the
// publish's, once the end record is in (caught only by the mark's place).
TEST_F(CheckpointTaskTest, AWriteInsideARunRaisesTheFloor) {
    enum Write { kNone, kBeforeEnd, kAfterEnd };
    for (const Write w : {kNone, kBeforeEnd, kAfterEnd}) {
        const bool write = w != kNone;
        CheckpointGate gate;
        gate.SetIdleSkip(1, 100 * (1u << 20), kIdlePeriod);
        gate.Mark(1, wal_->appended_lsn(), clock_.Now());
        StickyTarget target;  // its pages stay dirty: the publish has batches to pace
        target.SetDirty(Pages(10, 1));
        InMemoryCheckpointAnchor anchor;
        auto c = MakePaced(target, anchor, 1'000'000);
        c->SubmitRun(scheduler_, &gate, 0);  // core 0 has no mark: it runs
        Settle(*c);
        ASSERT_TRUE(c->run_in_flight()) << "the run did not park on its pace";
        if (w == kBeforeEnd) ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
        const Lsn steps_end = wal_->appended_lsn();
        bool committed = w != kAfterEnd;
        for (int turn = 0; turn < 1000 && c->run_in_flight(); ++turn) {
            clock_.Advance(10'000);
            Settle(*c);
            if (!committed && c->run_in_flight() && wal_->appended_lsn() > steps_end) {
                ASSERT_TRUE(wal_->Commit(7, DurabilityClass::kGroup).ok());
                committed = true;
            }
        }
        ASSERT_TRUE(committed) << "the run published with no park after its end record";
        ASSERT_EQ(anchor.publishes(), 1u) << w;
        const CheckpointGate::Hold one(&gate, 1, clock_.Now() + 4 * kIdlePeriod,
                                       wal_->appended_lsn());
        EXPECT_EQ(one.entered(), write) << (write ? "a write inside the run raised no floor"
                                                  : "a run with no other writer raised one");
    }
}

}  // namespace
}  // namespace kds::wal
