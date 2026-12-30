#include "kds/storage/data_syncer.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/checkpoint_census.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/log_page_image.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/page_store_checkpoint_target.hpp"
#include "kds/wal/checkpointer.hpp"
#include "kds/wal/commit_span_log.hpp"
#include "kds/wal/log_page_init.hpp"
#include "kds/wal/memory_log_device.hpp"

// BI-S4 (BI-R2's second half, BI-Q2 (a), BI-Q3 (a), BI-Q5 (a)): a checkpoint
// task parks on the data file's sync, which the instance's one thread runs;
// a failed sync is sticky and publishes nothing; and the paced publish puts
// the anchor's page on the device only after a sync of every other page.

namespace kds::storage {
namespace {

constexpr std::uint64_t kSegmentSize = 1024 * 1024;

// A page device whose syncs can be held or failed, and which records the
// order of its writes and of its three calls: 's' a `Sync`, 'd' a `SyncData`,
// 'b' a `StartWriteback` (WAL-AF-001-S2).
class HeldPageDevice final : public PageDevice {
public:
    explicit HeldPageDevice(PageDevice& inner) : inner_(inner) {}
    std::uint32_t page_capacity() const noexcept override { return inner_.page_capacity(); }
    Status ReadPage(PageId id, std::span<std::byte, kPageSize> out) override {
        return inner_.ReadPage(id, out);
    }
    Status WritePage(PageId id, std::span<const std::byte, kPageSize> in) override {
        Note('w', id);
        return inner_.WritePage(id, in);
    }
    Status WritePageRun(PageId first, std::uint32_t n, std::span<const std::byte> in) override {
        for (std::uint32_t k = 0; k < n; ++k) Note('w', first + k);
        return inner_.WritePageRun(first, n, in);
    }
    Status EnsureCapacity(std::uint32_t n) override { return inner_.EnsureCapacity(n); }
    Status Sync() override { return Call('s'); }
    Status SyncData() override { return Call('d'); }
    Status StartWriteback() override { return Call('b'); }

    void Hold() {
        std::lock_guard lock(mu_);
        held_ = true;
    }
    void Release(bool fail = false) {
        std::lock_guard lock(mu_);
        held_ = false;
        fail_ = fail;
        cv_.notify_all();
    }
    std::uint64_t syncs_entered() {
        std::lock_guard lock(mu_);
        return syncs_entered_;
    }
    // The kind of the call entered last, 0 before any.
    char last_entered() {
        std::lock_guard lock(mu_);
        return last_entered_;
    }
    // The calls' kinds in the order they returned, the writes left out.
    std::string calls() {
        std::lock_guard lock(mu_);
        std::string out;
        for (const auto& [kind, id] : trace_) {
            if (kind != 'w') out.push_back(kind);
        }
        return out;
    }
    std::vector<std::pair<char, PageId>> trace() {
        std::lock_guard lock(mu_);
        return trace_;
    }

private:
    void Note(char kind, PageId id) {
        std::lock_guard lock(mu_);
        trace_.push_back({kind, id});
    }
    Status Call(char kind) {
        std::unique_lock lock(mu_);
        ++syncs_entered_;
        last_entered_ = kind;
        cv_.notify_all();
        cv_.wait(lock, [this] { return !held_; });
        trace_.push_back({kind, 0});
        if (fail_) return Status::IoError("injected: data sync failed");
        lock.unlock();
        return kind == 'b' ? Status::OK() : inner_.Sync();
    }
    PageDevice& inner_;
    std::mutex mu_;
    std::condition_variable cv_;
    bool held_ = false;
    bool fail_ = false;
    std::uint64_t syncs_entered_ = 0;
    char last_entered_ = 0;
    std::vector<std::pair<char, PageId>> trace_;
};

// An anchor whose page is one of the store's own, as page 0 is the
// superblock anchor's: `Encode` dirties it, `Commit` counts.
class PageAnchor final : public wal::CheckpointAnchor {
public:
    PageAnchor(DevicePageStore& store, PageId page) : store_(store), page_(page) {}
    Status Publish(const wal::CheckpointAnchorRecord& a) override {
        if (auto e = Encode(a); !e.ok()) return e.status();
        if (Status s = store_.Sync(); !s.ok()) return s;
        Commit();
        return Status::OK();
    }
    StatusOr<PageId> Encode(const wal::CheckpointAnchorRecord&) override {
        auto page = store_.Get(page_);
        if (!page.ok()) return page.status();
        page.value().bytes()[kPageBodyOffset] = std::byte{0x5A};
        return page_;
    }
    wal::RecycleOutcome Commit() override {
        ++commits;
        return wal::RecycleOutcome::kNone;
    }
    std::uint64_t commits = 0;

private:
    DevicePageStore& store_;
    PageId page_;
};

class CheckpointDataSyncTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto mem = MemoryPageDevice::Create(/*extent_pages=*/512, /*initial_pages=*/0);
        ASSERT_TRUE(mem.ok());
        memory_ = std::move(mem.value());
        held_ = std::make_unique<HeldPageDevice>(*memory_);
        auto store = DevicePageStore::Open(*held_, FrameCapacity{4096}, /*first_new_page_id=*/16);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
        auto log = wal::MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(log.ok());
        log_ = std::move(log.value());
        auto wal = wal::WalManager::Open(log_.get(), clock_, 0);
        ASSERT_TRUE(wal.ok());
        wal_ = std::move(wal.value());
        target_ = std::make_unique<PageStoreCheckpointTarget>(*store_);
        // Created as the engine creates a page: formatted, its PAGE_INIT
        // logged and stamped whole (WAL-AF-002-S2), so a landed copy carries
        // a `page_lsn` and clears the creation mark.
        for (int i = 0; i < 10; ++i) {
            auto made = store_->CreateNew();
            ASSERT_TRUE(made.ok());
            FormatPage(made.value().second.bytes(), PageType::kHeap);
            ASSERT_TRUE(LogCreatedPage(wal_.get(), *store_, wal::kNoTxnId, made.value().first,
                                       PageType::kHeap, /*min_key=*/0, /*owner_oid=*/0)
                            .ok());
            pages_.push_back(made.value().first);
        }
    }

    void TearDown() override {
        held_->Release();
        store_->data_sync().Stop();
    }

    static bool TurnUntil(sched::Scheduler& reactor, const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!done()) {
            if (std::chrono::steady_clock::now() > deadline) return false;
            reactor.RunOnce();
        }
        return true;
    }

    sched::ManualClock clock_{1'000};
    sched::NullIoBackend io_;
    sched::Scheduler reactor_{clock_, io_};
    std::unique_ptr<MemoryPageDevice> memory_;
    std::unique_ptr<HeldPageDevice> held_;
    std::unique_ptr<DevicePageStore> store_;
    std::unique_ptr<wal::MemoryLogDevice> log_;
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<PageStoreCheckpointTarget> target_;
    wal::NoActiveTransactions txns_;
    std::vector<PageId> pages_;
};

// WAL-AF-001-S4 (Q10 (b) `[quiet-wrong]`), through the store. A page stamped
// during the run with an LSN below its begin record - logged by another core
// before the record, dirtied after the snapshot passed (CZ-S0) - is written
// by the publish; a page stamped above the begin record is left dirty with
// its recLSN, and the next run's snapshot takes it.
TEST_F(CheckpointDataSyncTest, ThePublishLeavesAPageItsAnchorDoesNotNeed) {
    for (const bool all : {false, true}) {
        SCOPED_TRACE(all ? "publish_all" : "needed");
        auto low = wal_->Commit(7, wal::DurabilityClass::kGroup);  // below the begin record
        ASSERT_TRUE(low.ok());
        wal::InMemoryCheckpointAnchor anchor;
        wal::Checkpointer c(*wal_, *target_, txns_, anchor,
                            wal::CheckpointerConfig{.pages_per_step = 4, .publish_all = all});
        // Every page clean but one, which is the snapshot's and a step's.
        ASSERT_TRUE(store_->Sync().ok());
        ASSERT_TRUE(store_->StampPageLsn(pages_[2], low.value()).ok());
        c.SubmitRun(reactor_, nullptr, 0);
        // Stopped at the turn the begin record was appended in: the task has
        // yielded with its snapshot taken and no step run.
        ASSERT_TRUE(TurnUntil(reactor_, [&] { return c.stats().started == 1; }));
        ASSERT_TRUE(c.run_in_flight());
        auto high = wal_->Commit(7, wal::DurabilityClass::kGroup);  // above the begin record
        ASSERT_TRUE(high.ok());
        ASSERT_TRUE(store_->StampPageLsn(pages_[0], high.value()).ok());
        ASSERT_TRUE(store_->StampPageLsn(pages_[1], low.value()).ok());
        ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
        ASSERT_EQ(anchor.publishes(), 1u);
        ASSERT_GT(high.value(), anchor.anchor().checkpoint_lsn);
        ASSERT_LT(low.value(), anchor.anchor().checkpoint_lsn);

        const auto dirty = store_->DirtyPagesWithRecLsn();
        if (all) {
            EXPECT_TRUE(dirty.empty());
        } else {
            ASSERT_EQ(dirty.size(), 1u) << "the page below the begin record was left, or the one "
                                           "above it written";
            EXPECT_EQ(dirty[0].first, pages_[0]);
            EXPECT_EQ(dirty[0].second, high.value());
            // The next run's snapshot takes it, and its redo start is no
            // higher than the page's recLSN.
            wal::InMemoryCheckpointAnchor next;
            wal::Checkpointer after(*wal_, *target_, txns_, next,
                                    wal::CheckpointerConfig{.pages_per_step = 4});
            after.SubmitRun(reactor_, nullptr, 0);
            ASSERT_TRUE(TurnUntil(reactor_, [&] { return !after.run_in_flight(); }));
            ASSERT_EQ(next.publishes(), 1u);
            EXPECT_LE(next.anchor().redo_start_lsn, high.value());
            EXPECT_TRUE(store_->DirtyPageIds().empty());
        }
    }
}

// S4's review, B1. `PAGE_INIT` stamps no page, so a page created while the
// run's start walked - its creation logged below the begin record, the page
// in no snapshot - and stamped above the record before the publish reads
// "at or above the begin record" by its recLSN, with its creation on no
// device and below the anchor's redo start. The publish's table reads a
// frame no copy of which has landed as recLSN 0, and the publish writes it.
// A page created after the begin record is written with it: the store does
// not know which side of the record a creation fell on.
TEST_F(CheckpointDataSyncTest, APageCreatedDuringTheStartsWalkIsWrittenByThePublish) {
    ASSERT_TRUE(store_->Sync().ok());  // an empty snapshot: the redo start is the begin record
    wal::InMemoryCheckpointAnchor anchor;
    wal::Checkpointer c(*wal_, *target_, txns_, anchor,
                        wal::CheckpointerConfig{.pages_per_step = 4});
    PageId created = kInvalidPageId;
    wal::Lsn init = wal::kNoLsn;
    // After the start's walk passed every slot, before its begin record.
    store_->SetAfterDirtyTableChunkForTest([&](std::size_t) {
        if (created != kInvalidPageId || c.stats().started != 0) return;
        auto made = store_->CreateNew();
        ASSERT_TRUE(made.ok());
        FormatPage(made.value().second.bytes(), PageType::kHeap);
        created = made.value().first;
        auto logged = wal::LogPageInit(wal_.get(), wal::kNoTxnId, created, PageType::kHeap,
                                       /*min_key=*/0, /*owner_oid=*/0);
        ASSERT_TRUE(logged.ok());
        init = logged.value();
    });
    c.SubmitRun(reactor_, nullptr, 0);
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return c.stats().started == 1; }));
    store_->SetAfterDirtyTableChunkForTest(nullptr);
    ASSERT_NE(created, kInvalidPageId) << "the start's walk visited no chunk";
    ASSERT_TRUE(c.run_in_flight());
    // The page's first row, above the begin record and before the publish.
    auto high = wal_->Commit(7, wal::DurabilityClass::kGroup);
    ASSERT_TRUE(high.ok());
    ASSERT_TRUE(store_->StampPageLsn(created, high.value()).ok());
    PageId later = kInvalidPageId;
    {
        auto made = store_->CreateNew();
        ASSERT_TRUE(made.ok());
        FormatPage(made.value().second.bytes(), PageType::kHeap);
        later = made.value().first;
    }
    ASSERT_TRUE(store_->StampPageLsn(later, high.value()).ok());
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
    ASSERT_EQ(anchor.publishes(), 1u);
    ASSERT_LT(init, anchor.anchor().redo_start_lsn)
        << "the cell's premise: this anchor does not replay the creation";
    ASSERT_GT(high.value(), anchor.anchor().checkpoint_lsn);

    EXPECT_TRUE(store_->DirtyPageIds().empty())
        << "a page that never landed was left to a replay that does not hold its creation";
    std::array<std::byte, kPageSize> on_device{};
    ASSERT_TRUE(memory_->ReadPage(created, on_device).ok());
    EXPECT_EQ(std::to_integer<std::uint8_t>(on_device[kPageTypeOffset]),
              static_cast<std::uint8_t>(PageType::kHeap))
        << "the anchor stands over a page whose creation is on no device";
}

TEST_F(CheckpointDataSyncTest, TheRunParksWhileItsDataSyncIsHeld) {
    store_->data_sync().Start();
    wal::InMemoryCheckpointAnchor anchor;
    // A request a step (WAL-AF-003-S1): the first step's backlog sync is the
    // one held, so the later steps' writes land while it is.
    wal::Checkpointer c(*wal_, *target_, txns_, anchor,
                        wal::CheckpointerConfig{.pages_per_step = 4, .backlog_pages = 4});
    held_->Hold();
    const std::uint64_t entered = held_->syncs_entered();
    c.SubmitRun(reactor_, nullptr, 0);

    std::uint64_t polls = 0;
    bool stop = false;
    auto counter = [](std::uint64_t* n, bool* halt) -> sched::Coro {
        while (!*halt) {
            ++*n;
            co_await sched::Yield{};
        }
        co_return Status::OK();
    };
    reactor_.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground, counter(&polls, &stop)));
    // The first request, made at the first step's end, is inside the device
    // before the run turns on: a sync thread slower than the run would find the
    // publish's ticket beside it and serve that first (KG-476).
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return c.stats().steps >= 2; }));
    while (held_->syncs_entered() == entered) std::this_thread::yield();
    // WAL-AF-001-S2: the first call a run makes is a step's backlog request,
    // a data sync - no durable request exists before the publish.
    EXPECT_EQ(held_->last_entered(), 'd');
    const std::uint64_t polls_at_hold = polls;
    const auto writes = [this] {
        std::size_t n = 0;
        for (const auto& [kind, id] : held_->trace()) n += kind == 'w' ? 1 : 0;
        return n;
    };
    // BI-Q13: no step waits for the data file - every snapshot page is
    // written while the first sync is still held - and the run then parks on
    // the publish's sync and writes nothing past it. The writes are the
    // data-sync writer thread's since DZ-S2, so the turns run until they
    // land, not a fixed count.
    const auto all_written = [&] {
        const auto t = held_->trace();
        return std::all_of(pages_.begin(), pages_.end(), [&](PageId id) {
            return std::any_of(t.begin(), t.end(),
                               [id](const auto& e) { return e.first == 'w' && e.second == id; });
        });
    };
    // The run's own pages too (a map's), which `pages_` does not name. A batch
    // is on the device before its job ends, and the run goes on only once it
    // has: so a fence behind the posted job first, then the turns the run
    // takes to its next park, over more parks than it has left.
    const auto settle = [&] {
        for (int park = 0; park < 4; ++park) {
            std::atomic<bool> passed{false};
            store_->data_sync().Post([&] { passed.store(true, std::memory_order_release); });
            while (!passed.load(std::memory_order_acquire)) std::this_thread::yield();
            for (int i = 0; i < 50; ++i) reactor_.RunOnce();
        }
    };
    (void)TurnUntil(reactor_, all_written);
    settle();
    const auto trace = held_->trace();
    for (PageId id : pages_) {
        EXPECT_TRUE(std::any_of(trace.begin(), trace.end(),
                                [id](const auto& e) { return e.first == 'w' && e.second == id; }))
            << "page " << id << " waited for a held sync before it was written";
    }
    const std::size_t writes_after_steps = writes();
    settle();
    EXPECT_EQ(writes(), writes_after_steps) << "the run wrote on past a sync that had not returned";
    EXPECT_GE(polls - polls_at_hold, 50u) << "the reactor waited for the data file's sync";
    EXPECT_TRUE(c.run_in_flight());
    EXPECT_EQ(anchor.publishes(), 0u) << "the run went on past a sync that had not returned";

    held_->Release();
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
    stop = true;
    reactor_.RunOnce();
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(CheckpointCensus::Of(0).last_count[static_cast<std::size_t>(CheckpointPhase::kDataSync)].load(),
              0u)
        << "a step synced the data file on the reactor";
}

TEST_F(CheckpointDataSyncTest, AFailedDataSyncFailsTheRunPublishesNothingAndSticks) {
    store_->data_sync().Start();
    // The syncer's thread calls the handler after it publishes the failure,
    // so the run can be seen failed first: the count is what is waited for
    // (TSan, BS-S1), and it publishes `handed`.
    Status handed;
    std::atomic<int> handler_calls{0};
    store_->data_sync().SetFailureHandler([&](const Status& s) {
        handed = s;
        handler_calls.fetch_add(1, std::memory_order_release);
    });
    wal::InMemoryCheckpointAnchor anchor;
    wal::Checkpointer c(*wal_, *target_, txns_, anchor, wal::CheckpointerConfig{.pages_per_step = 4});
    held_->Hold();
    const std::uint64_t entered = held_->syncs_entered();
    c.SubmitRun(reactor_, nullptr, 0);
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return held_->syncs_entered() > entered; }));
    held_->Release(/*fail=*/true);
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));

    ASSERT_TRUE(
        TurnUntil(reactor_, [&] { return handler_calls.load(std::memory_order_acquire) > 0; }));

    EXPECT_EQ(anchor.publishes(), 0u);
    EXPECT_FALSE(CheckpointCensus::Of(0).last_completed.load());
    EXPECT_EQ(handler_calls.load(std::memory_order_acquire), 1);
    EXPECT_FALSE(handed.ok());
    // Sticky (BI-Q3 (a)): the device is healthy again and still nothing
    // reports OK, and nothing more is written back.
    held_->Release(/*fail=*/false);
    EXPECT_FALSE(store_->data_sync().SyncNow().ok()) << "a healthy device reported the lost sync OK";
    EXPECT_FALSE(store_->Sync().ok());
    auto dirty = store_->CreateNew();
    ASSERT_TRUE(dirty.ok());
    const PageId again[] = {dirty.value().first};
    dirty.value().second = {};
    EXPECT_FALSE(store_->WriteBackPages(again, nullptr).ok());
    EXPECT_EQ(handler_calls.load(std::memory_order_acquire), 1)
        << "the handler is the first failure's alone";
}

TEST_F(CheckpointDataSyncTest, TheAnchorsPageReachesTheDeviceAfterASyncOfEveryOtherPage) {
    store_->data_sync().Start();
    // The anchor's page is one of the store's, clean before the run.
    auto made = store_->CreateNew();
    ASSERT_TRUE(made.ok());
    FormatPage(made.value().second.bytes(), PageType::kHeap);
    const PageId anchor_page = made.value().first;
    made.value().second = {};
    const PageId only[] = {anchor_page};
    ASSERT_TRUE(store_->FlushPages(only).ok());

    PageAnchor anchor(*store_, anchor_page);
    wal::Checkpointer c(*wal_, *target_, txns_, anchor, wal::CheckpointerConfig{.pages_per_step = 4});
    const std::size_t trace_from = held_->trace().size();
    c.SubmitRun(reactor_, nullptr, 0);
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
    ASSERT_EQ(anchor.commits, 1u);

    const auto trace = held_->trace();
    std::size_t anchor_write = trace.size();
    std::size_t last_other_write = 0;
    for (std::size_t i = trace_from; i < trace.size(); ++i) {
        if (trace[i].first != 'w') continue;
        if (trace[i].second == anchor_page) {
            anchor_write = i;
        } else {
            last_other_write = i;
        }
    }
    ASSERT_LT(anchor_write, trace.size()) << "the anchor's page was never written";
    EXPECT_LT(last_other_write, anchor_write);
    bool synced_between = false;
    for (std::size_t i = last_other_write; i < anchor_write; ++i) {
        if (trace[i].first == 's') synced_between = true;
    }
    EXPECT_TRUE(synced_between) << "the anchor's page went out before every other page was synced";
    bool synced_after = false;
    for (std::size_t i = anchor_write; i < trace.size(); ++i) {
        if (trace[i].first == 's') synced_after = true;
    }
    EXPECT_TRUE(synced_after) << "the anchor was committed before its page was synced";
}

TEST_F(CheckpointDataSyncTest, ASnapshotPageAnotherWritebackCarriedIsSyncedBeforeTheAnchor) {
    // Under BI-Q5 (a) only the publish's collection sync covers a snapshot
    // page another writeback wrote before this run's step reached it: the
    // step finds it clean, writes nothing and asks for no sync.
    store_->data_sync().Start();
    auto made = store_->CreateNew();
    ASSERT_TRUE(made.ok());
    FormatPage(made.value().second.bytes(), PageType::kHeap);
    const PageId anchor_page = made.value().first;
    made.value().second = {};
    {
        const PageId only[] = {anchor_page};
        ASSERT_TRUE(store_->FlushPages(only).ok());
    }
    PageAnchor anchor(*store_, anchor_page);
    // One step of 16 covers every snapshot page; the "other core" carries
    // them all after Start, before the step.
    wal::Checkpointer c(*wal_, *target_, txns_, anchor, wal::CheckpointerConfig{.pages_per_step = 16});
    // Maps clean, so they cannot stand in for the sync; no headerless map,
    // so the first half owes no ticket.
    ASSERT_EQ(store_->WriteHeaderlessMaps().value(), 0u);
    ASSERT_TRUE(store_->WriteFreeMaps().ok());
    c.SubmitRun(reactor_, nullptr, 0);
    reactor_.RunOnce();  // Start
    const std::size_t from = held_->trace().size();
    ASSERT_TRUE(store_->WriteBackPages(pages_, nullptr).ok());  // another core's writeback
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
    ASSERT_EQ(anchor.commits, 1u);

    const auto trace = held_->trace();
    std::size_t carried = 0;
    std::size_t anchor_write = trace.size();
    for (std::size_t i = from; i < trace.size(); ++i) {
        if (trace[i].first != 'w') continue;
        if (trace[i].second == anchor_page) anchor_write = i;
        else carried = i;
    }
    ASSERT_LT(anchor_write, trace.size());
    bool synced_between = false;
    for (std::size_t i = carried; i < anchor_write; ++i) synced_between |= trace[i].first == 's';
    EXPECT_TRUE(synced_between) << "the anchor went out with a carried page unsynced";
}

TEST_F(CheckpointDataSyncTest, TheRunSyncsAChangedHeaderlessMapBeforeItWritesTheFreeMap) {
    // The map write order (`DevicePageStore::FlushMaps`) on the run task: a
    // directory page placed since the last flush puts the headerless map
    // out, then a parked sync, then the free map whose bit makes it exist.
    store_->data_sync().Start();
    auto directory = store_->CreateNewHeaderless();
    ASSERT_TRUE(directory.ok()) << directory.status().message();
    std::fill(directory.value().second.bytes().begin(), directory.value().second.bytes().end(),
              std::byte{0xFF});
    directory.value().second = {};
    wal::InMemoryCheckpointAnchor anchor;
    wal::Checkpointer c(*wal_, *target_, txns_, anchor, wal::CheckpointerConfig{.pages_per_step = 4});
    const std::size_t from = held_->trace().size();
    c.SubmitRun(reactor_, nullptr, 0);
    ASSERT_TRUE(TurnUntil(reactor_, [&] { return !c.run_in_flight(); }));
    ASSERT_EQ(anchor.publishes(), 1u);

    const auto trace = held_->trace();
    std::size_t headerless = trace.size();
    std::size_t free = trace.size();
    for (std::size_t i = from; i < trace.size(); ++i) {
        if (trace[i].first != 'w') continue;
        if (trace[i].second == kHeaderlessMapPageId && headerless == trace.size()) headerless = i;
        if (trace[i].second == kFreeMapPageId && free == trace.size()) free = i;
    }
    ASSERT_LT(headerless, trace.size()) << "the run never wrote the headerless map";
    ASSERT_LT(free, trace.size()) << "the run never wrote the free map";
    ASSERT_LT(headerless, free);
    bool synced_between = false;
    for (std::size_t i = headerless; i < free; ++i) synced_between |= trace[i].first == 's';
    EXPECT_TRUE(synced_between) << "the free map went out with the headerless map unsynced";
}

TEST(DataSyncerTest, StopAnswersAWaiterInline) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    syncer.Start();
    held.Hold();
    std::thread first([&] { (void)syncer.SyncNow(); });  // the thread's sync, held
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (held.syncs_entered() == 0 && std::chrono::steady_clock::now() < deadline) {
    }
    std::thread waiter([&] { EXPECT_TRUE(syncer.SyncNow().ok()); });  // queued behind it
    std::thread stopper([&] { syncer.Stop(); });  // joins once the held sync returns
    held.Release();
    stopper.join();
    waiter.join();  // hangs here if Stop strands it
    first.join();
}

// GE-S1: every sync is stamped on the span log it was given, a failed one
// too, and none before it is given one or after it is taken away.
TEST(DataSyncerTest, EachSyncIsStampedOnTheSpanLogItWasGiven) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    DataSyncer syncer(*mem.value());
    wal::CommitSpanLog spans;
    ASSERT_TRUE(syncer.SyncNow().ok());  // inline: no thread
    EXPECT_EQ(spans.data_sync_totals().count.get(), 0u);

    syncer.SetSpanLog(&spans);
    ASSERT_TRUE(syncer.SyncNow().ok());
    EXPECT_EQ(spans.data_sync_totals().count.get(), 1u);
    EXPECT_FALSE(spans.DataSyncNear(spans.Now() + wal::CommitSpanLog::kBesideDataSyncNs +
                                    1'000'000'000))
        << "the sync ended: none is in flight";

    mem.value()->FailNextSync(Status::IoError("injected"));
    EXPECT_FALSE(syncer.SyncNow().ok());
    EXPECT_EQ(spans.data_sync_totals().count.get(), 2u) << "the device was busy with it all the same";

    // Sticky: a refused sync never reaches the device, and stamps nothing.
    EXPECT_FALSE(syncer.SyncNow().ok());
    EXPECT_EQ(spans.data_sync_totals().count.get(), 2u);
    syncer.SetSpanLog(nullptr);
}

// WAL-AF-001-S1: the store's writes are what a sync carries - every page a
// writeback put on the device, and the maps'.
TEST_F(CheckpointDataSyncTest, ASyncCarriesThePagesTheStoreWrote) {
    wal::CommitSpanLog spans;
    store_->data_sync().SetSpanLog(&spans);
    const std::size_t from = held_->trace().size();
    ASSERT_TRUE(store_->Sync().ok());  // every dirty page and the maps, then a sync
    std::uint64_t writes = 0;
    const auto trace = held_->trace();
    for (std::size_t i = from; i < trace.size(); ++i) writes += trace[i].first == 'w' ? 1 : 0;
    ASSERT_GE(writes, pages_.size());
    std::uint64_t bytes = 0;
    for (const sched::RelaxedU64& b : spans.data_sync_bytes()) bytes += b.get();
    EXPECT_EQ(bytes, writes * kPageSize) << "a page reached the device that no sync carried";
    store_->data_sync().SetSpanLog(nullptr);
}

// WAL-AF-001-S1: a sync carries the pages written since the sync before it,
// once.
TEST(DataSyncerTest, ASyncCarriesThePagesWrittenSinceTheOneBefore) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    DataSyncer syncer(*mem.value());
    wal::CommitSpanLog spans;
    syncer.SetSpanLog(&spans);
    const auto bytes = [&] {
        std::uint64_t all = 0;
        for (const sched::RelaxedU64& b : spans.data_sync_bytes()) all += b.get();
        return all;
    };
    syncer.NoteWritten(3);
    syncer.NoteWritten(5);
    ASSERT_TRUE(syncer.SyncNow().ok());
    EXPECT_EQ(bytes(), 8 * kPageSize);
    ASSERT_TRUE(syncer.SyncNow().ok());
    EXPECT_EQ(bytes(), 8 * kPageSize) << "nothing was written between the two";
    syncer.SetSpanLog(nullptr);
}

// ---- WAL-AF-001-S2: the two classes on the one line ---------------------------

// Releases the device when a cell leaves, ahead of the syncer's join.
struct ReleaseAtExit {
    HeldPageDevice& device;
    ~ReleaseAtExit() { device.Release(); }
};

bool WaitFor(const std::function<bool()>& done) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done()) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::yield();
    }
    return true;
}

// Q2 (`[quiet-wrong]`): a backlog request's data sync completes no ticket. A
// ticket issued while it is in flight is answered by an `fsync` that began
// after it, never by the data sync's return.
TEST(DataSyncerTest, ABacklogSyncCompletesNoTicket) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    const ReleaseAtExit release{held};
    syncer.Start();
    held.Hold();
    syncer.RequestBacklog();
    ASSERT_TRUE(WaitFor([&] { return held.syncs_entered() == 1; }));
    EXPECT_EQ(held.last_entered(), 'd');
    const std::uint64_t ticket = syncer.Request();
    EXPECT_FALSE(syncer.Done(ticket));
    held.Release();
    ASSERT_TRUE(WaitFor([&] { return syncer.Done(ticket); }));
    EXPECT_TRUE(syncer.Result(ticket).ok());
    syncer.Stop();
    // Done only once an fsync had returned: a data sync that had moved the
    // ticket would have left the line with nothing more to do.
    EXPECT_EQ(held.calls(), "ds") << "the data sync's return answered a durable ticket";
}

// Q7: a durable request is served ahead of a backlog request pending beside
// it, and its `fsync` is the backlog's answer too - no data sync follows.
TEST(DataSyncerTest, ADurableRequestIsServedFirstAndAbsorbsABacklogRequest) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    const ReleaseAtExit release{held};
    syncer.Start();
    held.Hold();
    std::jthread first([&] { EXPECT_TRUE(syncer.SyncNow().ok()); });  // in the device, held
    const ReleaseAtExit release_first{held};  // ahead of `first`'s join, on any way out
    ASSERT_TRUE(WaitFor([&] { return held.syncs_entered() == 1; }));
    syncer.RequestBacklog();
    const std::uint64_t ticket = syncer.Request();
    held.Release();
    ASSERT_TRUE(WaitFor([&] { return syncer.Done(ticket); }));
    first.join();
    syncer.Stop();  // after the call in flight, if any
    EXPECT_EQ(held.calls(), "ss") << "a backlog request was served beside a durable one";
}

// Q3: with no thread a backlog request is the caller's call - a data sync,
// stamped as a sync is, or under `kWriteback` a start that is not a sync and
// is stamped nowhere.
TEST(DataSyncerTest, ABacklogRequestWithNoThreadIsMadeInline) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    wal::CommitSpanLog spans;
    syncer.SetSpanLog(&spans);
    syncer.RequestBacklog();
    EXPECT_EQ(held.calls(), "d");
    EXPECT_EQ(spans.data_sync_totals().count.get(), 1u);

    syncer.SetBacklogMode(BacklogSync::kWriteback);
    syncer.NoteWritten(4);
    syncer.RequestBacklog();
    EXPECT_EQ(held.calls(), "db");
    EXPECT_EQ(spans.data_sync_totals().count.get(), 1u) << "a writeback start is not a sync";
    // What was written is still the next sync's to carry.
    ASSERT_TRUE(syncer.SyncNow().ok());
    EXPECT_EQ(held.calls(), "dbs");
    std::uint64_t bytes = 0;
    for (const sched::RelaxedU64& b : spans.data_sync_bytes()) bytes += b.get();
    EXPECT_EQ(bytes, 4 * kPageSize);
    syncer.SetSpanLog(nullptr);
}

// A writeback request is a writeback start whatever the backlog mode is, a
// request that pushes more absorbs one waiting beside it, and with no thread
// it is nothing.
TEST(DataSyncerTest, AWritebackRequestIsAStartAndIsAbsorbedByWhatPushesMore) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    const ReleaseAtExit release{held};  // ahead of the syncer's join, on any way out
    syncer.RequestWriteback();  // no thread
    EXPECT_EQ(held.calls(), "");

    syncer.Start();
    syncer.RequestWriteback();
    ASSERT_TRUE(WaitFor([&] { return held.calls() == "b"; })) << "the backlog mode is a data sync";

    // Behind a sync in flight, a backlog request takes the writeback's too.
    held.Hold();
    const std::uint64_t first = syncer.Request();
    ASSERT_TRUE(WaitFor([&] { return held.syncs_entered() == 2; }));
    syncer.RequestWriteback();
    syncer.RequestBacklog();
    held.Release();
    ASSERT_TRUE(WaitFor([&] { return held.calls() == "bsd"; })) << held.calls();
    EXPECT_TRUE(syncer.Done(first));

    // And a durable one does.
    held.Hold();
    (void)syncer.Request();
    ASSERT_TRUE(WaitFor([&] { return held.syncs_entered() == 4; }));
    syncer.RequestWriteback();
    const std::uint64_t second = syncer.Request();
    held.Release();
    ASSERT_TRUE(WaitFor([&] { return syncer.Done(second); }));
    syncer.Stop();
    EXPECT_EQ(held.calls(), "bsdss") << "an absorbed writeback request was served too";
}

// An eviction drain that wrote pages asks for them to be started; one that
// wrote none asks for nothing.
TEST(DataSyncerTest, ADrainStartsTheWritebackOfWhatItWrote) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    auto opened = DevicePageStore::Open(held, FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    DevicePageStore& store = *opened.value();
    {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
    }
    EXPECT_EQ(store.EvictColdFrames(8), 0u);  // dirty at usage zero: queued
    store.data_sync().Start();
    const std::string before = held.calls();
    auto drained = store.DrainDirtyEvictionQueue();
    ASSERT_TRUE(drained.ok()) << drained.status().message();
    ASSERT_GE(drained.value(), 1u);
    ASSERT_TRUE(WaitFor([&] { return held.calls() == before + "b"; })) << held.calls();
    EXPECT_EQ(held.trace().back().first, 'b') << "started before the pages were written";

    auto empty = store.DrainDirtyEvictionQueue();
    ASSERT_TRUE(empty.ok());
    EXPECT_EQ(empty.value(), 0u);
    store.data_sync().Stop();
    EXPECT_EQ(held.calls(), before + "b");
}

// R2: a failed backlog call is as sticky as a failed `fsync` - a data sync
// that failed took the descriptor's error with it, so no later sync may
// report OK - in either mode, and the handler hears it once.
TEST(DataSyncerTest, AFailedBacklogSyncIsSticky) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    int handed = 0;
    syncer.SetFailureHandler([&](const Status&) { ++handed; });
    held.Release(/*fail=*/true);
    syncer.RequestBacklog();
    EXPECT_TRUE(syncer.failed());
    held.Release(/*fail=*/false);  // the device is healthy again
    EXPECT_FALSE(syncer.SyncNow().ok());
    syncer.RequestBacklog();
    EXPECT_EQ(held.calls(), "d") << "a call reached the device after the failure";
    EXPECT_EQ(handed, 1);
}

// Q14: a writeback start is no sync. One that fails has made nothing durable
// and taken no error, so it stops nothing and the next `fsync` is made.
TEST(DataSyncerTest, AFailedWritebackStartStopsNothing) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    syncer.SetBacklogMode(BacklogSync::kWriteback);
    int handed = 0;
    syncer.SetFailureHandler([&](const Status&) { ++handed; });
    held.Release(/*fail=*/true);
    syncer.RequestBacklog();
    EXPECT_FALSE(syncer.failed());
    EXPECT_EQ(handed, 0);
    held.Release(/*fail=*/false);
    EXPECT_TRUE(syncer.SyncNow().ok());
    EXPECT_EQ(held.calls(), "bs");
}

TEST(DataSyncerTest, ATicketIsNotDoneBeforeItsSyncReturns) {
    auto mem = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(mem.ok());
    HeldPageDevice held(*mem.value());
    DataSyncer syncer(held);
    syncer.Start();
    held.Hold();
    const std::uint64_t ticket = syncer.Request();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (held.syncs_entered() == 0 && std::chrono::steady_clock::now() < deadline) {
    }
    EXPECT_FALSE(syncer.Done(ticket));
    held.Release();
    while (!syncer.Done(ticket) && std::chrono::steady_clock::now() < deadline) {
    }
    EXPECT_TRUE(syncer.Done(ticket));
    EXPECT_TRUE(syncer.Result(ticket).ok());
    syncer.Stop();
}

}  // namespace
}  // namespace kds::storage
