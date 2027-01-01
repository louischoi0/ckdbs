// **`WARM`** (IO-AE-001-S3,
// `instructions/v3.7.0/workorder-io-ae-001-a-key-warmed-ahead.md`;
// `docs/spec/page.md` §12.3), each piece on one thread where one will do:
//
// - the disk queue's refusing submit (`DiskQueue::TrySubmitHint`): a hint
//   never reads where it is asked, never takes a statement's last room and
//   gives its place in the budget back once;
// - the pool's hint fetch (`PageAccess::kHint`): a fault enters as a read's,
//   a hit is left alone, and each hinted page is counted used or untouched;
// - the statement: what of a WHERE it takes, each refusal at its byte, who
//   may send it and where;
// - the task, over a simulator instance whose reads complete when the cell
//   says: it reads nothing in place, holds nothing while parked, and a drop
//   under it ends it.
//
// The paired and crashed schedules are `sim_loop_test.cpp`'s, two reactors
// `warm_rig_test.cpp`'s.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include <unistd.h>

#include "frame_budget_override.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/miss_refusal.hpp"
#include "kds/storage/ring_disk_queue.hpp"
#include "kds/storage/sim_disk_queue.hpp"
#include "kds/storage/thread_disk_queue.hpp"
#include "sim/instance.hpp"
#include "view_text.hpp"

namespace kds::storage {
namespace {

using Ticket = sched::DiskQueue::Ticket;

template <typename Pred>
bool Within(std::chrono::milliseconds limit, Pred&& pred) {
    const auto until = std::chrono::steady_clock::now() + limit;
    while (!pred()) {
        if (std::chrono::steady_clock::now() >= until) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

std::unique_ptr<MemoryPageDevice> Device() {
    auto made = MemoryPageDevice::Create(/*extent_pages=*/128, /*initial_pages=*/128);
    EXPECT_TRUE(made.ok()) << made.status().message();
    made.value()->SetNoWait(MemoryPageDevice::NoWait::kUntilWarmed);
    return std::move(made.value());
}

bool Warmed(MemoryPageDevice& device, PageId id) {
    std::array<std::byte, kPageSize> out{};
    bool would_wait = true;
    EXPECT_TRUE(device.ReadPageNoWait(id, out, &would_wait).ok());
    return !would_wait;
}

// A device whose warm reads wait at a gate.
class GatedDevice final : public PageDevice {
public:
    std::uint32_t page_capacity() const noexcept override { return 128; }
    Status ReadPage(PageId, std::span<std::byte, kPageSize>) override { return Status::OK(); }
    Status WritePage(PageId, std::span<const std::byte, kPageSize>) override {
        return Status::OK();
    }
    Status EnsureCapacity(std::uint32_t) override { return Status::OK(); }
    Status Sync() override { return Status::OK(); }
    void WarmPage(PageId id) noexcept override {
        std::unique_lock lock(mu_);
        reading_.push_back(id);
        cv_.wait(lock, [this] { return open_; });
    }
    void Open() {
        {
            std::lock_guard lock(mu_);
            open_ = true;
        }
        cv_.notify_all();
    }
    std::vector<PageId> reading() const {
        std::lock_guard lock(mu_);
        return reading_;
    }

private:
    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::vector<PageId> reading_;
    bool open_ = false;
};

// ---- The refusing submit ----------------------------------------------------

TEST(WarmQueueTest, AHintIsRefusedUnreadWhereNothingCompletesLater) {
    auto device = Device();
    Ticket ticket;
    SimDiskQueue inline_queue(*device, /*seed=*/0, /*deferred=*/false);
    EXPECT_FALSE(inline_queue.TrySubmitHint(3, 0, &ticket));
    ThreadDiskQueue threads(*device);
    EXPECT_FALSE(threads.TrySubmitHint(3, 0, &ticket)) << "no thread runs";
    threads.Start(1, nullptr);
    EXPECT_FALSE(threads.TrySubmitHint(3, 0, &ticket)) << "the one thread is the statements'";
    threads.Stop();
    EXPECT_FALSE(threads.TrySubmitHint(3, 0, &ticket)) << "stopped";
    EXPECT_FALSE(Warmed(*device, 3)) << "a refused hint read its page";
    EXPECT_EQ(threads.hints_refused(), 3u);
    EXPECT_EQ(threads.hints_in_flight(), 0u);
    EXPECT_EQ(threads.submitted(), 0u);
}

TEST(WarmQueueTest, TheBudgetIsTheInstancesAndAPlaceComesBackAtTheCompletion) {
    auto device = Device();
    SimDiskQueue queue(*device, /*seed=*/0, /*deferred=*/true);
    queue.set_hint_budget(3);
    std::vector<Ticket> tickets(3);
    for (PageId p = 0; p < 3; ++p) ASSERT_TRUE(queue.TrySubmitHint(p, /*core=*/p, &tickets[p]));
    Ticket over;
    EXPECT_FALSE(queue.TrySubmitHint(9, /*core=*/7, &over)) << "another core's hint passed it";
    const Ticket read = queue.SubmitWarm(9, 0);
    EXPECT_FALSE(read.done()) << "a statement's read is outside the hints' budget";
    EXPECT_EQ(queue.hints_in_flight(), 3u);
    queue.Drain();
    for (const Ticket& t : tickets) EXPECT_TRUE(t.done());
    EXPECT_EQ(queue.hints_in_flight(), 0u);
    EXPECT_EQ(queue.hints_submitted(), 3u);
    EXPECT_EQ(queue.submitted(), 4u);
    EXPECT_TRUE(queue.TrySubmitHint(9, 0, &over));
    queue.Drain();
    queue.set_hint_budget(0);
    EXPECT_FALSE(queue.TrySubmitHint(9, 0, &over)) << "a budget of none admitted one";
}

TEST(WarmQueueTest, AStatementsReadFindsAThreadAndGoesAheadOfEveryQueuedHint) {
    // R10, under more hints than threads: three of the four threads are on
    // hints, the fourth waits for a statement; and a read queued behind a
    // hint is taken first.
    GatedDevice device;
    ThreadDiskQueue queue(device);
    queue.Start(4, nullptr);
    std::vector<Ticket> hints(10);
    for (PageId p = 0; p < 10; ++p) ASSERT_TRUE(queue.TrySubmitHint(p, 0, &hints[p]));
    ASSERT_TRUE(Within(std::chrono::seconds(10), [&] { return device.reading().size() == 3; }));
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    EXPECT_EQ(device.reading().size(), 3u) << "a hint took the statements' thread";
    const Ticket first = queue.SubmitWarm(100, 0);
    ASSERT_TRUE(Within(std::chrono::seconds(10), [&] { return device.reading().size() == 4; }));
    EXPECT_EQ(device.reading().back(), 100u);
    const Ticket second = queue.SubmitWarm(101, 0);
    device.Open();
    ASSERT_TRUE(Within(std::chrono::seconds(10), [&] {
        return first.done() && second.done() &&
               std::all_of(hints.begin(), hints.end(), [](const Ticket& t) { return t.done(); });
    }));
    EXPECT_EQ(device.reading().size(), 12u) << "a queued hint was never taken";
    EXPECT_EQ(queue.hints_in_flight(), 0u);
}

TEST(WarmQueueTest, AStopFinishesTheHintsItNeverReadAndGivesTheirPlacesBack) {
    GatedDevice device;
    ThreadDiskQueue queue(device);
    queue.Start(2, nullptr);
    std::vector<Ticket> hints(5);
    for (PageId p = 0; p < 5; ++p) ASSERT_TRUE(queue.TrySubmitHint(p, 0, &hints[p]));
    ASSERT_TRUE(Within(std::chrono::seconds(10), [&] { return device.reading().size() == 1; }));
    std::thread stopping([&] { queue.Stop(); });
    ASSERT_TRUE(Within(std::chrono::seconds(10), [&] { return !queue.completes_later(); }));
    device.Open();
    stopping.join();
    for (const Ticket& t : hints) EXPECT_TRUE(t.done());
    EXPECT_EQ(device.reading().size(), 1u);
    EXPECT_EQ(queue.hints_in_flight(), 0u);
}

TEST(WarmQueueTest, OnARingAHintLeavesTheReserveToStatements) {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / ("kds-warm-ring-" + std::to_string(::getpid()));
    std::filesystem::create_directories(dir);
    struct Cleanup {
        std::filesystem::path dir;
        ~Cleanup() { std::filesystem::remove_all(dir); }
    } cleanup{dir};
    auto opened = FilePageDevice::Open((dir / "d.db").string(), /*extent_pages=*/16);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    ASSERT_TRUE(opened.value()->EnsureCapacity(16).ok());
    auto made = RingDiskQueue::Create(*opened.value(), /*cores=*/1, /*depth=*/8);
    if (!made.ok()) GTEST_SKIP() << "no queue here: " << made.status().message();
    RingDiskQueue& queue = *made.value();
    ASSERT_EQ(RingDiskQueue::HintReserve(8), 2u);

    Ticket ticket;
    for (PageId p = 0; p < 6; ++p) ASSERT_TRUE(queue.TrySubmitHint(p, 0, &ticket)) << p;
    EXPECT_FALSE(queue.TrySubmitHint(6, 0, &ticket)) << "a hint took a statement's slot";
    EXPECT_FALSE(queue.TrySubmitHint(6, /*core=*/5, &ticket)) << "a core with no queue";
    EXPECT_FALSE(queue.TrySubmitHint(99'999, 0, &ticket)) << "a page past the device";
    EXPECT_FALSE(queue.SubmitWarm(7, 0).done());
    EXPECT_FALSE(queue.SubmitWarm(8, 0).done());
    EXPECT_EQ(queue.full(), 0u);
    EXPECT_EQ(queue.hints_in_flight(), 6u);
    queue.Stop();
    EXPECT_EQ(queue.hints_in_flight(), 0u) << "the stop's drain gave no place back";
    EXPECT_FALSE(queue.TrySubmitHint(6, 0, &ticket)) << "stopped";
    // Depths too small to share leave hints none.
    EXPECT_EQ(RingDiskQueue::HintReserve(1), 1u);
}

// ---- The pool's hint fetch --------------------------------------------------

class WarmStoreTest : public ::testing::Test {
protected:
    // `n` pages written, synced, and a pool holding none of them.
    void SetUp() override {
        auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
        ASSERT_TRUE(device.ok());
        device_ = std::move(device.value());
        Open();
        for (int i = 0; i < 3; ++i) {
            auto created = store_->CreateNew();
            ASSERT_TRUE(created.ok()) << created.status().message();
            FormatPage(created.value().second.bytes(), PageType::kHeap);
            pages_.push_back(created.value().first);
        }
        ASSERT_TRUE(store_->Sync().ok());
        store_.reset();
        Open();
    }
    void Open() {
        auto store = DevicePageStore::Open(*device_, FrameCapacity{4096}, /*first_new_page_id=*/16);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
    }
    void Touch(PageId id, PageAccess access) {
        auto ref = store_->Fetch(id, access);
        ASSERT_TRUE(ref.ok()) << ref.status().message();
    }
    // The page of `pages_` a sweep that wants one frame takes. The probe is a
    // fetch, so a cell asks once.
    PageId Evicted() {
        EXPECT_EQ(store_->EvictColdFrames(1), 1u);
        for (const PageId id : pages_) {
            const std::uint64_t hits = store_->pool_counters().hits;
            Touch(id, PageAccess::kHint);
            if (store_->pool_counters().hits == hits) return id;
        }
        return kInvalidPageId;
    }

    std::unique_ptr<MemoryPageDevice> device_;
    std::unique_ptr<DevicePageStore> store_;
    std::vector<PageId> pages_;
};

TEST_F(WarmStoreTest, AHintsFaultOutlivesAScans) {
    // R8: usage 1 against a scan's 0.
    Touch(pages_[0], PageAccess::kHint);
    Touch(pages_[1], PageAccess::kScan);
    Touch(pages_[2], PageAccess::kHint);
    EXPECT_EQ(Evicted(), pages_[1]);
}

TEST_F(WarmStoreTest, AHintsHitMovesNoHeatHoweverOften) {
    // Four hits of a hint's leave usage 1, where one read's hit makes 2.
    for (const PageId id : pages_) Touch(id, PageAccess::kRead);
    Touch(pages_[0], PageAccess::kRead);
    Touch(pages_[1], PageAccess::kRead);
    for (int i = 0; i < 4; ++i) Touch(pages_[2], PageAccess::kHint);
    EXPECT_EQ(Evicted(), pages_[2]);
}

TEST_F(WarmStoreTest, EveryHintedPageIsCountedUsedOnceOrUntouched) {
    Touch(pages_[0], PageAccess::kRead);  // resident before its hint: none of a hint's
    for (const PageId id : pages_) Touch(id, PageAccess::kHint);
    auto pool = store_->pool_counters();
    EXPECT_EQ(pool.hinted, 2u);
    EXPECT_EQ(pool.hinted_used, 0u);
    Touch(pages_[1], PageAccess::kHint);
    EXPECT_EQ(store_->pool_counters().hinted_used, 0u) << "a hint used another hint's page";
    Touch(pages_[1], PageAccess::kScan);
    Touch(pages_[1], PageAccess::kRead);
    EXPECT_EQ(store_->pool_counters().hinted_used, 1u);
    EXPECT_EQ(store_->EvictColdFrames(3), 3u);
    pool = store_->pool_counters();
    EXPECT_EQ(pool.hinted_used, 1u);
    EXPECT_EQ(pool.hinted_untouched, 1u);
}

}  // namespace
}  // namespace kds::storage

namespace kds::sim {
namespace {

using server::WarmCounters;
using server::WarmDrop;

constexpr int kRows = 600;

class WarmTest : public ::testing::Test {
protected:
    const WithoutFrameBudgetOverride exact_capacity_;  // residency is the subject

    void Make(bool unlink = false) {
        SimInstance::Options options;
        options.buffer_pool_frames = 1024;
        options.warm = true;
        options.lock_table = true;
        options.unlink_emptied_leaves = unlink;
        auto made = SimInstance::Create(options);
        ASSERT_TRUE(made.ok()) << made.status().message();
        db_ = std::move(made.value());
        Ok("CREATE TABLE t (id int64 PRIMARY KEY, grp int64, name varchar(2000))");
        Ok("CREATE TABLE e (a int32, b int32, v int64, PRIMARY KEY (a BITS 20, b BITS 20))");
        Ok("CREATE TABLE h (id int64 PRIMARY KEY, v int64) HEAP");
        Ok("INSERT INTO e VALUES (3, 4, 5)");
        const std::string wide(1900, 'x');
        for (int at = 1; at <= kRows;) {
            std::string sql = "INSERT INTO t VALUES ";
            for (int n = 0; n < 40 && at <= kRows; ++n, ++at) {
                if (n != 0) sql += ", ";
                sql += "(" + std::to_string(at) + ", " + std::to_string(at % 97) + ", '" + wide +
                       "')";
            }
            Ok(sql);
        }
    }
    // A restart: nothing of the relations is in the pool.
    void Cold() {
        ASSERT_TRUE(db_->CleanShutdown().ok());
        ASSERT_TRUE(db_->Reboot().ok());
    }
    void Ok(const std::string& sql) {
        const std::string reply = db_->Execute(sql);
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << sql.substr(0, 80) << " -> " << reply;
    }
    void Refused(const std::string& sql, StatusCode code, std::size_t byte) {
        const auto out = db_->dispatcher().Dispatch(sql, &db_->session());
        EXPECT_EQ(out.status.code(), code) << sql << " -> " << out.response;
        EXPECT_NE(out.response.find("byte " + std::to_string(byte)), std::string::npos)
            << sql << " -> " << out.response << " (wanted byte " << byte << ")";
    }
    std::uint64_t Dropped(WarmDrop why) const {
        return db_->warm_counters().dropped[static_cast<std::size_t>(why)].load();
    }
    std::uint64_t N(const WarmCounters::Count& c) const { return c.load(); }
    void Settle(int turns = 40) {
        for (int i = 0; i < turns; ++i) db_->TurnWarms(64);
    }

    std::unique_ptr<SimInstance> db_;
};

// ---- The statement ------------------------------------------------------------

TEST_F(WarmTest, ItTakesTheKeyAndNothingElseAndRefusesTheRestAtTheTokensByte) {
    Make();
    for (const char* sql :
         {"WARM t WHERE id = 5", "warm public.t where id in (1, 2, 2, 900000);",
          "WARM t WHERE id = 1 OR id = 9", "WARM t WHERE t.id = 5", "WARM t WHERE id = -5",
          "WARM t WHERE id = NULL", "WARM e WHERE b = 4 AND a = 3",
          "WARM e WHERE a = 3 AND b = 99999999"}) {
        EXPECT_EQ(db_->Execute(sql), "WARM") << sql;
    }
    EXPECT_EQ(N(db_->warm_counters().keys), 8u) << "a key was lost or one no row has was kept";
    Refused("WARM t WHERE id = 5 AND grp = 3", StatusCode::kNotImplemented, 24);
    Refused("WARM t WHERE grp = 3", StatusCode::kNotImplemented, 13);
    Refused("WARM t WHERE id > 5", StatusCode::kNotImplemented, 13);
    Refused("WARM t WHERE id BETWEEN 1 AND 5", StatusCode::kNotImplemented, 13);
    Refused("WARM t WHERE id = grp", StatusCode::kNotImplemented, 13);
    Refused("WARM t WHERE id = 1 OR grp = 1", StatusCode::kNotImplemented, 13);
    // Drawn out beside the OR at the compile, it would read as `id = 1`.
    Refused("WARM t WHERE (id = 1 AND grp = 1) OR (id = 1 AND grp = 2)", StatusCode::kNotImplemented, 13);
    Refused("WARM t WHERE id = 1 AND id = 2", StatusCode::kNotImplemented, 24);
    Refused("WARM t WHERE id IN (SELECT a FROM e)", StatusCode::kNotImplemented, 13);
    Refused("WARM e WHERE a = 3", StatusCode::kNotImplemented, 7);
    Refused("WARM e WHERE a = 3 AND v = 3", StatusCode::kNotImplemented, 23);
    Refused("WARM h WHERE id = 5", StatusCode::kNotImplemented, 5);
    Ok("CREATE VIEW seen AS SELECT id FROM t");
    Refused("WARM seen WHERE id = 5", StatusCode::kNotImplemented, 5);
    Refused("WARM t", StatusCode::kInvalidArgument, 6);
    Refused("WARM t WHERE id = 5 LIMIT 1", StatusCode::kInvalidArgument, 20);
    Refused("WARM t WHERE nosuch = 5", StatusCode::kInvalidArgument, 13);
    Refused("WARM nosuch WHERE id = 5", StatusCode::kNotFound, 5);
    Refused("WARM sys.tables WHERE id = 5", StatusCode::kUnsupported, 5);
    EXPECT_EQ(N(db_->warm_counters().statements), 8u) << "a refused WARM was counted accepted";
}

TEST_F(WarmTest, AReaderMaySendItInAnyTransactionAndNeverInAFailedOne) {
    Make();
    server::Session& session = db_->session();
    session.set_role(server::Role::kReadOnly);
    EXPECT_EQ(db_->Execute("WARM t WHERE id = 5"), "WARM");
    session.set_role(server::Role::kAdmin);
    for (const char* begin : {"BEGIN", "BEGIN READ ONLY", "BEGIN ISOLATION LEVEL REPEATABLE READ"}) {
        Ok(begin);
        EXPECT_EQ(db_->Execute("WARM t WHERE id = 5"), "WARM") << begin;
        // A refused one is no write that failed: the transaction goes on.
        EXPECT_EQ(db_->Execute("WARM t WHERE grp = 5").rfind("ERR", 0), 0u);
        EXPECT_EQ(db_->Execute("SELECT id FROM t WHERE id = 5").rfind("ERR", 0), std::string::npos);
        Ok("COMMIT");
    }
    Ok("BEGIN");
    EXPECT_EQ(db_->Execute("INSERT INTO t VALUES (5, 1, 'x')").rfind("ERR", 0), 0u);
    EXPECT_EQ(db_->Execute("WARM t WHERE id = 5").rfind("ERR", 0), 0u);
    Ok("ROLLBACK");
}

TEST_F(WarmTest, ItIsNoStatementOfATemplateNorOfAnalyze) {
    Make();
    EXPECT_EQ(db_->Execute("CREATE TEMPLATE w ($k int64) AS WARM t WHERE id = $k; END")
                  .rfind("ERR", 0),
              0u);
    EXPECT_EQ(db_->Execute("ANALYZE WARM t WHERE id = 5").rfind("ERR", 0), 0u);
    // And the word is reserved nowhere.
    Ok("CREATE TABLE warm (id int64 PRIMARY KEY, warm int64)");
    EXPECT_EQ(db_->Execute("WARM warm WHERE id = 1"), "WARM");
}

TEST_F(WarmTest, WithoutAReactorOrAQueueItIsAcceptedAndDropped) {
    Make();
    db_->dispatcher().set_scheduler(nullptr);
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (5, 6)"), "WARM");
    EXPECT_EQ(Dropped(WarmDrop::kNoReader), 2u);
}

TEST_F(WarmTest, SwitchedOffItIsAcceptedInATransactionAndAsksForNothing) {
    // `warm_keys_per_second = 0`, the server's default: no client's
    // transaction fails for it, a bad WARM is still told why, no task is made.
    Make();
    Cold();
    db_->dispatcher().warm_rate().Set(0);
    Ok("BEGIN");
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (7, 300)"), "WARM");
    Ok("COMMIT");
    Refused("WARM t WHERE grp = 3", StatusCode::kNotImplemented, 13);
    Settle(4);
    EXPECT_EQ(Dropped(WarmDrop::kOff), 2u);
    EXPECT_EQ(N(db_->warm_counters().parks), 0u);
    EXPECT_EQ(db_->store().pool_counters().hinted, 0u);
    EXPECT_EQ(db_->dispatcher().disk_queue()->hints_refused(), 0u) << "its task ran";
    const std::string meta = db_->Execute("SELECT * FROM sys.meta");
    EXPECT_EQ(testing_view::MetaField(meta, "warm_keys_per_second"), "0");
    EXPECT_EQ(testing_view::MetaField(meta, "warm_dropped_off"), "2");
}

TEST_F(WarmTest, KeysPastTheRateAreLetGoAndTheRateComesBackWithTheClock) {
    // 1,000 keys a second: a full statement at once, then one key a millisecond
    // whoever asks, and an idle second earns one statement and no more.
    Make();
    Cold();
    db_->dispatcher().warm_rate().Set(1'000);
    std::string many = "WARM t WHERE id IN (1";
    for (int k = 2; k <= 128; ++k) many += ", " + std::to_string(k);
    many += ")";
    EXPECT_EQ(db_->Execute(many), "WARM");
    EXPECT_EQ(Dropped(WarmDrop::kRate), 0u);
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (201, 202)"), "WARM");
    EXPECT_EQ(Dropped(WarmDrop::kRate), 2u);
    Settle(50);  // 5 ms of the clock
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (301, 302, 303, 304, 305, 306, 307)"), "WARM");
    EXPECT_EQ(Dropped(WarmDrop::kRate), 4u);
    Settle(10'000);
    EXPECT_EQ(db_->Execute(many), "WARM");
    EXPECT_EQ(db_->Execute("WARM t WHERE id = 400"), "WARM");
    EXPECT_EQ(Dropped(WarmDrop::kRate), 5u) << "idle time earned more than one statement";
    Settle();
    const WarmCounters& c = db_->warm_counters();
    std::uint64_t ended = N(c.keys_read) + N(c.keys_no_read);
    for (const WarmCounters::Count& dropped : c.dropped) ended += N(dropped);
    EXPECT_EQ(ended, N(c.keys)) << "a key was accounted for twice or never";
}

TEST(WarmRateTest, CoresTakingTogetherGetOneBurstAndAnEarlierClockEarnsNothing) {
    constexpr std::uint64_t kNow = 1'000'000'000;
    for (int round = 0; round < 50; ++round) {
        server::WarmRate rate;
        rate.Set(1'000);
        std::atomic<bool> go{false};
        std::atomic<std::size_t> taken{0};
        std::vector<std::thread> cores;
        for (int core = 0; core < 4; ++core) {
            cores.emplace_back([&] {
                while (!go.load()) std::this_thread::yield();
                for (int i = 0; i < 100; ++i) taken += rate.Take(1, kNow);
            });
        }
        go = true;
        for (std::thread& core : cores) core.join();
        ASSERT_EQ(taken.load(), server::WarmRate::kBurst);
        EXPECT_EQ(rate.Take(1, kNow - 1), 0u);
        EXPECT_EQ(rate.Take(2, kNow + 1'000'000), 1u) << "the earlier clock moved the rate";
    }
}

// ---- The task -----------------------------------------------------------------

TEST_F(WarmTest, ItAnswersBeforeItReadsAndTheReadAfterItWaitsForNothing) {
    // R2, R5, R7 and H6: no page is asked for in the statement, none is read
    // on the reactor, and the keys' leaves are then in the pool.
    Make();
    Cold();
    Ok("SELECT v FROM e WHERE a = 1 AND b = 1");  // the catalog is read; `t` is not
    const std::uint64_t asked_before = db_->store().pool_counters().would_wait;
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (7, 300, 595)"), "WARM");
    EXPECT_EQ(db_->store().pool_counters().would_wait, asked_before);
    EXPECT_EQ(db_->store().pool_counters().hinted, 0u);

    Settle();
    const WarmCounters& c = db_->warm_counters();
    EXPECT_EQ(N(c.keys_read), 3u);
    EXPECT_GT(N(c.parks), 0u);
    const auto pool = db_->store().pool_counters();
    EXPECT_GE(pool.hinted, 4u) << "a root and three leaves";
    EXPECT_EQ(pool.hinted_used, 0u);
    EXPECT_EQ(db_->reads_waited_in_turns(), 0u);

    const std::uint64_t waited = db_->page_device().waited_reads();
    for (const char* key : {"7", "300", "595"}) {
        const std::string reply = db_->Execute(std::string("SELECT id FROM t WHERE id = ") + key);
        EXPECT_NE(reply.find(key), std::string::npos) << reply;
    }
    EXPECT_EQ(db_->page_device().waited_reads(), waited) << "a warmed key's read waited";
    EXPECT_EQ(db_->store().pool_counters().hinted_used, pool.hinted);

    // Resident now: nothing is asked of the queue.
    const std::uint64_t parks = N(c.parks);
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (7, 300)"), "WARM");
    Settle(4);
    EXPECT_EQ(N(c.keys_no_read), 2u);
    EXPECT_EQ(N(c.parks), parks);
    const std::string meta = db_->Execute("SELECT * FROM sys.meta");
    for (const auto& [field, value] :
         {std::pair{"warm_statements", "2"}, {"warm_keys", "5"}, {"warm_keys_read", "3"},
          {"warm_keys_no_read", "2"}, {"warm_pages_untouched", "0"}, {"warm_dropped_room", "0"}}) {
        EXPECT_EQ(testing_view::MetaField(meta, field), value) << field;
    }
}

TEST_F(WarmTest, APassAsksForEveryKeysPageBeforeItWaitsAndAPageOnce) {
    // R7: with the root resident, 40 keys of 40 leaves are one pass's asks.
    Make();
    Cold();
    Ok("SELECT id FROM t WHERE id = 1");
    std::string sql = "WARM t WHERE id IN (1";
    for (int k = 11; k <= 591; k += 20) sql += ", " + std::to_string(k);
    EXPECT_EQ(db_->Execute(sql + ")"), "WARM");
    db_->TurnWarms(0);
    EXPECT_EQ(db_->dispatcher().disk_queue()->hints_in_flight(), 30u);
    EXPECT_EQ(N(db_->warm_counters().parks), 1u);
    // Two keys of one leaf are one read.
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (403, 404)"), "WARM");
    db_->TurnWarms(0);
    EXPECT_LE(db_->dispatcher().disk_queue()->hints_in_flight(), 32u);
    Settle();
    EXPECT_EQ(db_->dispatcher().disk_queue()->hints_in_flight(), 0u);
}

TEST_F(WarmTest, AKeyRefusedForRoomIsAskedAgainAndLetGoAfterThePasses) {
    Make();
    Cold();
    Ok("SELECT id FROM t WHERE id = 1");
    auto* queue = const_cast<sched::DiskQueue*>(db_->dispatcher().disk_queue());
    queue->set_hint_budget(1);
    // As a Debug reactor runs: a park outside every wait scope aborts, the
    // back-off's of a warm with no room included.
    struct Strict {
        Strict() { sched::SetStrictWaitScopes(true); }
        ~Strict() { sched::SetStrictWaitScopes(false); }
    } strict;
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (101, 301, 501)"), "WARM");
    Settle();
    EXPECT_EQ(N(db_->warm_counters().keys_read), 3u) << "one read a pass, three passes";
    // The budget's one place held by a read that does not end.
    sched::DiskQueue::Ticket held;
    ASSERT_TRUE(queue->TrySubmitHint(0, 0, &held));
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (151, 351)"), "WARM");
    for (int i = 0; i < 40; ++i) db_->TurnWarms(0);
    EXPECT_EQ(Dropped(WarmDrop::kRoom), 2u);
    EXPECT_EQ(db_->reads_waited_in_turns(), 0u) << "with no room the page was read in place (H6)";
}

TEST_F(WarmTest, KeysPastTheStatementsBoundAreDroppedAndAStuckReadEndsAtTheDeadline) {
    Make();
    Cold();
    std::string sql = "WARM t WHERE id IN (1";
    for (int k = 2; k <= 140; ++k) sql += ", " + std::to_string(k);
    EXPECT_EQ(db_->Execute(sql + ")"), "WARM");
    EXPECT_EQ(Dropped(WarmDrop::kKeyCap), 12u);
    for (int i = 0; i < 10'100; ++i) db_->TurnWarms(0);  // a second and more
    EXPECT_EQ(Dropped(WarmDrop::kDeadline), 128u);
}

TEST_F(WarmTest, ACoreHoldsABoundedNumberOfWarmsAndTakesMoreOnceTheyEnd) {
    Make();
    Cold();
    for (int i = 0; i < 40; ++i) {
        EXPECT_EQ(db_->Execute("WARM t WHERE id IN (1, 2)"), "WARM");
    }
    EXPECT_EQ(Dropped(WarmDrop::kBusy), 16u) << "32 live, the 8 after them let go";
    Settle();
    EXPECT_EQ(N(db_->warm_counters().keys_read) + N(db_->warm_counters().keys_no_read), 64u);
    EXPECT_EQ(db_->Execute("WARM t WHERE id = 300"), "WARM");
    Settle();
    EXPECT_EQ(Dropped(WarmDrop::kBusy), 16u) << "a place comes back when its warm ends";
}

TEST_F(WarmTest, ADeviceThatCannotRefuseAReadIsNeverAskedForOne) {
    Make();
    Cold();
    db_->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kNever);
    EXPECT_EQ(db_->Execute("WARM t WHERE id = 300"), "WARM");
    Settle(4);
    EXPECT_EQ(Dropped(WarmDrop::kDevice), 1u);
    EXPECT_EQ(db_->store().pool_counters().hinted, 0u);
}

TEST_F(WarmTest, ParkedItHoldsNothingAndADropUnderItEndsIt) {
    // R6: the relation `X` of the DROP is granted while the warm is parked.
    Make();
    Cold();
    EXPECT_EQ(db_->Execute("WARM t WHERE id IN (7, 300)"), "WARM");
    db_->TurnWarms(0);
    ASSERT_EQ(N(db_->warm_counters().parks), 1u);
    EXPECT_EQ(db_->store().pinned_frames(), 0u);
    Ok("DROP TABLE t");
    Settle();
    EXPECT_EQ(Dropped(WarmDrop::kRelation), 2u);
    EXPECT_EQ(db_->reads_waited_in_turns(), 0u);
}

TEST_F(WarmTest, ARefusalInItsPassIsNoLaterStatements) {
    // `[quiet-wrong]`: a miss noted on the thread and obeyed by the next
    // statement would run an INSERT twice.
    Make();
    Cold();
    Ok("CREATE TABLE n (id int64 PRIMARY KEY, v int64)");
    for (int k = 1; k <= 20; ++k) {
        EXPECT_EQ(db_->Execute("WARM t WHERE id = " + std::to_string(k * 29)), "WARM");
        db_->TurnWarms(0);  // refused a page, parked
        EXPECT_FALSE(storage::MissRefusalArmed());
        EXPECT_EQ(storage::MissRefusalPage(), kInvalidPageId);
        Ok("INSERT INTO n VALUES (" + std::to_string(k) + ", 1)");
    }
    const std::string count = db_->Execute("SELECT COUNT(*) FROM n");
    EXPECT_NE(count.find("20"), std::string::npos) << count;
}

TEST_F(WarmTest, AParkedWarmHoldsTheFreeOfALeafUnlinkedUnderIt) {
    // The awaited page's id is held across the park, so the page is not
    // freed - and reused - until the task that may name it has gone.
    Make(/*unlink=*/true);
    Cold();
    EXPECT_EQ(db_->Execute("WARM t WHERE id = 300"), "WARM");
    db_->TurnWarms(0);
    ASSERT_EQ(N(db_->warm_counters().parks), 1u);
    for (int k = 200; k <= 400; ++k) Ok("DELETE FROM t WHERE id = " + std::to_string(k));
    const std::uint64_t freed = db_->leaves_freed();
    // The clock stands still, so the warm stays parked over every step.
    for (int i = 0; i < 40; ++i) {
        ASSERT_TRUE(db_->ReclaimStep().ok());
        if (i % 10 == 0) {
            ASSERT_TRUE(db_->RunCheckpoint().ok());
        }
    }
    ASSERT_GT(db_->leaves_unlinked(), 0u) << "no leaf was unlinked: the cell shows nothing";
    EXPECT_EQ(db_->leaves_freed(), freed) << "a leaf was freed under a parked warm";
    Settle();
    for (int i = 0; i < 40; ++i) {
        ASSERT_TRUE(db_->ReclaimStep().ok());
        if (i % 10 == 0) {
            ASSERT_TRUE(db_->RunCheckpoint().ok());
        }
    }
    EXPECT_GT(db_->leaves_freed(), freed);
}

}  // namespace
}  // namespace kds::sim
