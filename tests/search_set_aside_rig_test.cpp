// **A search by distance that reads its vectors while its core runs others**
// (PLAN-AF-001-S4, `docs/spec/page.md` §12.2): a row whose vector's page would be
// waited for is set aside, a window of their pages is asked for together, and the
// statement parks once for them.
//
// The whole engine on the two-core rig, a pool smaller than the vectors, and a
// device that answers "would wait" for a page nobody has warmed. The memory device
// warms every other page asked ahead, so a round meets pages that are there and
// pages that are not. The reactors run under the suspend audit and strict wait
// scopes, so a park holding a page aborts the cell (R5).

#include "file_rig_crash.hpp"
#include "two_core_rig.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "frame_budget_override.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/session.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/sim_disk_queue.hpp"
#include "kds/storage/thread_disk_queue.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

constexpr int kRows = 800;            // 768 dimensions: two values a page
constexpr int kChained = 60;          // 4,096 dimensions: a chain of three pages
constexpr std::size_t kFrames = 320;  // under the 400 pages of the first

struct Script {
    Session* session = nullptr;
    std::vector<std::string> lines{};
    std::vector<DispatchOutcome> outs{};
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], s.session, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

std::string Vector(int x, int dimensions) {
    std::string text = "[" + std::to_string(x);
    for (int i = 1; i < dimensions; ++i) text += ",0";
    return text + "]";
}

class SearchSetAsideRigTest : public ::testing::Test {
protected:
    const WithoutFrameBudgetOverride exact_capacity_;  // residency is the subject

    void Open(std::uint32_t window, const std::filesystem::path& dir = {}) {
        TwoCoreRig::Options options;
        options.buffer_pool_frames = kFrames;
        options.unit_stamps = true;  // superseded values are released under the search
        if (!dir.empty()) {
            options.file_backed = true;
            options.dir = dir;
        }
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        Ok("CREATE TABLE r (id int64 PRIMARY KEY, g int64, k int64, v vector(768) NULL, "
           "body varchar(16)) BTREE");
        Ok("CREATE TABLE c (id int64 PRIMARY KEY, g int64, k int64, v vector(4096) NULL, "
           "body varchar(16)) HEAP");
        for (const auto& [table, rows, dimensions] :
             {std::tuple{"c", kChained, 4096}, std::tuple{"r", kRows, 768}}) {
            Ok("CREATE INDEX " + std::string(table) + "_g ON " + table + " (g)");
            Ok("CREATE INDEX " + std::string(table) + "_k ON " + table + " (k)");
            for (int id = 1; id <= rows; ++id) {
                Ok("INSERT INTO " + std::string(table) + " VALUES (" + std::to_string(id) + ", " +
                   std::to_string(id % 4) + ", " + std::to_string(id % 7) + ", " +
                   (X(id) ? "'" + Vector(*X(id), dimensions) + "'" : "NULL") + ", '" + Body(id) +
                   "')");
                // Written back as the load goes: the pool cannot hold it dirty.
                if (id % 20 == 0) Settle();
            }
            Settle();
        }
        rig_->store().SetReadAhead(window);
    }

    void Settle() {
        ASSERT_TRUE(rig_->wal().DrainOnce().ok());
        ASSERT_TRUE(rig_->store().Sync().ok());
    }

    void Ok(const std::string& sql) { crash_rig::Ok(rig_->core(0).dispatcher(), sql); }

    // Every disk read through B-sim, held until the cell completes one.
    void ArmHeld() {
        if (rig_->memory_device() != nullptr) {
            rig_->memory_device()->SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
        }
        sim_.emplace(rig_->device(), /*seed=*/11, /*deferred=*/true, &rig_->wakers());
        for (std::uint32_t core : {0u, 1u}) rig_->core(core).dispatcher().set_disk_queue(&*sim_);
        rig_->core(0).dispatcher().set_lock_wait_fault_net_ns(120'000'000'000);
    }
    void ArmThreads() {
        rig_->memory_device()->SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
        reader_.emplace(rig_->device());
        reader_->Start(2, &rig_->wakers());
        for (std::uint32_t core : {0u, 1u}) rig_->core(core).dispatcher().set_disk_queue(&*reader_);
    }

    void TearDown() override {
        if (reader_.has_value()) reader_->Stop();
        if (rig_ != nullptr) {
            rig_->Stop();
            for (std::uint32_t core : {0u, 1u}) rig_->core(core).dispatcher().set_disk_queue(nullptr);
        }
        rig_.reset();
        if (!dir_.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(dir_, ec);
        }
    }

    sched::TaskPtr TaskOf(std::uint32_t core, Script& script) {
        return sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                   RunScript(rig_->core(core).dispatcher(), script));
    }
    void Submit(std::uint32_t core, Script& s) { rig_->core(core).scheduler().Submit(TaskOf(core, s)); }

    static std::optional<int> X(int id) {
        return id % 12 == 0 ? std::nullopt : std::optional<int>(id * 5 % 13);
    }
    static std::string Body(int id) { return "body-" + std::to_string(id) + std::string(40, 'x'); }

    // `from`'s rows kept by `keep`, by distance to [4, 0, ...] - a NULL the
    // largest - then by id.
    static std::string Expected(int rows, const std::function<bool(int)>& keep, std::size_t limit,
                                const std::map<int, int>& moved = {}) {
        std::vector<std::pair<int, int>> kept;
        for (int id = 1; id <= rows; ++id) {
            if (!keep(id)) continue;
            const auto at = moved.find(id);
            const std::optional<int> x = at != moved.end() ? std::optional<int>(at->second) : X(id);
            kept.emplace_back(x ? std::abs(*x - 4) : 1000, id);
        }
        std::ranges::sort(kept);
        std::string out = "id,d,body";
        for (std::size_t i = 0; i < kept.size() && i < limit; ++i) {
            const auto [d, id] = kept[i];
            out += "\\n" + std::to_string(id) + "," + (d == 1000 ? "NULL" : std::to_string(d)) +
                   "," + Body(id);
        }
        return out;
    }
    static std::string Nearest(const std::string& table, int dimensions, const std::string& rest) {
        return "SELECT id, l2_distance(v, '" + Vector(4, dimensions) + "') AS d, body FROM " +
               table + " " + rest;
    }

    std::uint64_t Asked() { return rig_->store().pool_counters().ahead_asked; }

    std::unique_ptr<TwoCoreRig> rig_;
    std::optional<storage::ThreadDiskQueue> reader_;
    std::optional<storage::SimDiskQueue> sim_;
    std::filesystem::path dir_;
};

class SearchSetAsideWindow : public SearchSetAsideRigTest,
                             public ::testing::WithParamInterface<std::uint32_t> {};

// `[quiet-wrong]` R1, R2: each step that sets rows aside answers the nearest
// rows, ties by tuple key, on two cores at once - a walk, an index step, a union,
// a range; a value of one page and a chain of three; with a `LIMIT`, none, and
// with no column left to ask ahead of.
TEST_P(SearchSetAsideWindow, EveryStepAnswersTheNearestRowsOnBothCores) {
    Open(GetParam());
    struct Cell {
        std::string sql, want;
    };
    std::vector<Cell> cells;
    for (const auto& [table, rows, dimensions] :
         {std::tuple{"r", kRows, 768}, std::tuple{"c", kChained, 4096}}) {
        const auto add = [&](const std::string& where, const std::function<bool(int)>& keep,
                             const std::string& plan) {
            for (const std::size_t limit : {std::size_t{1}, std::size_t{10}, std::size_t{5000}}) {
                cells.push_back({Nearest(table, dimensions,
                                         "WHERE " + where + " ORDER BY d" +
                                             (limit == 5000 ? std::string()
                                                            : " LIMIT " + std::to_string(limit)) +
                                             plan),
                                 Expected(rows, keep, limit)});
            }
        };
        const std::string scan = " PLAN (ACCESS " + std::string(table) + " SCAN)";
        add("g = 3", [](int id) { return id % 4 == 3; }, "");
        add("g = 3", [](int id) { return id % 4 == 3; }, scan);
        add("g = 3 OR k = 5", [](int id) { return id % 4 == 3 || id % 7 == 5; }, "");
        add("id > 20 AND id <= 50", [](int id) { return id > 20 && id <= 50; }, "");
    }
    // A hoisted subquery; and a Cabin's miss, which records beside the rows set aside,
    // and the hit after it, which gathers with no boundary.
    Ok("CREATE CABIN ON r(k)");
    for (const std::string where : {"g = 3 AND EXISTS (SELECT id FROM c WHERE id = 3)", "k = 2", "k = 2"}) {
        const bool g = where[0] == 'g';
        cells.push_back({Nearest("r", 768, "WHERE " + where + " ORDER BY d LIMIT 20"),
                         Expected(kRows, [g](int id) { return g ? id % 4 == 3 : id % 7 == 2; }, 20)});
    }
    // Forms with no text of their own to expect: the run that parks nowhere answers
    // for them, a star and a list that leaves nothing to ask ahead of.
    for (const std::string sql :
         {"SELECT * FROM r WHERE g = 1 ORDER BY l2_distance(v, '" + Vector(4, 768) + "') LIMIT 3",
          "SELECT id FROM r WHERE g = 2 ORDER BY l2_distance(v, '" + Vector(4, 768) +
              "') DESC, k LIMIT 9",
          "SELECT id, inner_product(v, '" + Vector(2, 768) + "') FROM r WHERE g = 2 ORDER BY g, "
          "l2_distance(v, '" + Vector(4, 768) + "') LIMIT 9 OFFSET 4"}) {
        cells.push_back({sql, rig_->core(0).dispatcher().Dispatch(sql).response});
    }
    for (const Cell& cell : cells) ASSERT_EQ(cell.want.rfind("ERR", 0), std::string::npos);

    ArmThreads();
    Session s0, s1;
    Script a{&s0}, b{&s1};
    for (const Cell& cell : cells) a.lines.push_back(cell.sql);
    b.lines.assign(a.lines.rbegin(), a.lines.rend());
    Submit(0, a);
    Submit(1, b);
    rig_->Start();
    ASSERT_TRUE(Within(120000ms, [&] {
        return a.done.load() == a.lines.size() && b.done.load() == b.lines.size();
    })) << "core 0 at " << a.done.load() << ", core 1 at " << b.done.load();
    for (std::size_t i = 0; i < cells.size(); ++i) {
        EXPECT_EQ(a.outs[i].response, cells[i].want) << cells[i].sql.substr(0, 60) << " #" << i;
        EXPECT_EQ(b.outs[cells.size() - 1 - i].response, cells[i].want) << "core 1, #" << i;
    }
    EXPECT_GT(reader_->completed(), 0u) << "no row was set aside";
    if (GetParam() > 1) {
        EXPECT_GT(Asked(), 0u) << "no page was asked beside the one parked for";
    }
}
INSTANTIATE_TEST_SUITE_P(Windows, SearchSetAsideWindow, ::testing::Values(1u, 4u, 16u));

// A device that says "would wait" of every read, whatever was warmed: each row is
// read where it stands after its rounds, or the search would never end.
TEST_F(SearchSetAsideRigTest, ARowWhosePageNeverComesIsReadWhereItStands) {
    Open(4);
    ArmThreads();
    rig_->memory_device()->SetNoWait(storage::MemoryPageDevice::NoWait::kAlways);
    Session s0;
    Script a{&s0};
    a.lines = {Nearest("r", 768, "WHERE g = 3 ORDER BY d LIMIT 10"),
               Nearest("c", 4096, "WHERE g = 3 ORDER BY d LIMIT 10")};
    Submit(0, a);
    rig_->Start();
    ASSERT_TRUE(Within(60000ms, [&] { return a.done.load() == 2; }));
    const auto g3 = [](int id) { return id % 4 == 3; };
    EXPECT_EQ(a.outs[0].response, Expected(kRows, g3, 10));
    EXPECT_EQ(a.outs[1].response, Expected(kChained, g3, 10));
}

// A transaction reads the vectors it wrote itself, set aside or not, and after its
// rollback the ones it replaced.
TEST_F(SearchSetAsideRigTest, ATransactionsOwnVectorsAreReadAcrossTheParks) {
    Open(4);
    ArmThreads();
    Session s0;
    Script a{&s0};
    a.lines = {"BEGIN"};
    std::map<int, int> moved;
    for (int id = 11; id <= kRows; id += 40) {
        a.lines.push_back("UPDATE r SET v = '" + Vector(1, 768) + "' WHERE id = " + std::to_string(id));
        moved[id] = 1;
    }
    a.lines.push_back(Nearest("r", 768, "WHERE g = 3 ORDER BY d"));
    a.lines.push_back("ROLLBACK");
    a.lines.push_back(a.lines[a.lines.size() - 2]);
    Submit(0, a);
    rig_->Start();
    ASSERT_TRUE(Within(60000ms, [&] { return a.done.load() == a.lines.size(); }));
    const auto g3 = [](int id) { return id % 4 == 3; };
    EXPECT_EQ(a.outs[a.outs.size() - 3].response, Expected(kRows, g3, kRows, moved));
    EXPECT_EQ(a.outs.back().response, Expected(kRows, g3, kRows));
    EXPECT_GT(reader_->completed(), 0u);
}

// `read_ahead_pages = 0` reads each vector where the step stands.
TEST_F(SearchSetAsideRigTest, WithNoWindowNothingIsSetAside) {
    Open(0);
    ArmHeld();
    Session s0;
    Script a{&s0};
    a.lines = {Nearest("r", 768, "WHERE g = 3 ORDER BY d LIMIT 10")};
    Submit(0, a);
    rig_->Start();
    ASSERT_TRUE(Within(60000ms, [&] { return a.done.load() == 1; }));
    EXPECT_EQ(a.outs[0].response, Expected(kRows, [](int id) { return id % 4 == 3; }, 10));
    EXPECT_EQ(sim_->submitted(), 0u);
}

// `[quiet-wrong]` The view and the values it names, across the park: another session
// of the core replaces and deletes the rows the search has set aside, and core 0's
// release of superseded values runs at every turn. The search answers under its
// view; what it still names is released only once it has ended.
TEST_F(SearchSetAsideRigTest, WritesDuringTheParkAreNotSeenAndNoValueItNamesIsReleased) {
    Open(4);
    ArmHeld();
    Session s0, s1;
    Script search{&s0}, writes{&s1};
    const std::string sql = Nearest("r", 768, "WHERE g = 3 ORDER BY d LIMIT 10");
    search.lines = {sql, sql};
    const auto g3 = [](int id) { return id % 4 == 3; };
    std::map<int, int> moved;
    for (int id = 3; id <= 120; id += 4) {
        writes.lines.push_back("UPDATE r SET v = '" + Vector(100 + id, 768) +
                               "' WHERE id = " + std::to_string(id));
        moved[id] = 100 + id;
    }
    writes.lines.push_back("DELETE FROM r WHERE id = 127");
    Submit(0, search);
    rig_->Start();
    ASSERT_TRUE(Within(30000ms, [&] { return sim_->pending() == 1; })) << "the search never parked";

    std::atomic<bool> stop{false};
    std::atomic<std::uint64_t> steps{0};
    CommandDispatcher& d0 = rig_->core(0).dispatcher();
    const auto release = [](CommandDispatcher& d, std::atomic<bool>& end,
                            std::atomic<std::uint64_t>& n) -> sched::Coro {
        while (!end.load()) {
            if (auto stepped = d.StepOwedRelease(64); !stepped.ok()) co_return stepped.status();
            n.fetch_add(1);
            co_await sched::Yield{};
        }
        co_return Status::OK();
    };
    rig_->Post(0, TaskOf(0, writes));
    ASSERT_TRUE(Within(60000ms, [&] { return writes.done.load() == writes.lines.size(); }))
        << "the core ran nothing while the search was parked";
    EXPECT_EQ(search.done.load(), 0u);
    for (const DispatchOutcome& out : writes.outs) {
        EXPECT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    // The task's own stamp holds nothing back here: the search's view does.
    sched::TaskPtr releases =
        sched::MakeCoroTask(sched::SchedulingGroup::kSystem, release(d0, stop, steps));
    releases->set_unit(false);
    rig_->Post(0, std::move(releases));
    ASSERT_TRUE(KickUntil(*rig_, 0, [&] { return steps.load() > 50; }, 30000ms));
    EXPECT_EQ(rig_->owed_values()->counters().released.values, 0u)
        << "a value a parked search names was released under it";

    ASSERT_TRUE(Within(60000ms, [&] {
        (void)sim_->CompleteOne();
        return search.done.load() == 2;
    }));
    EXPECT_EQ(search.outs[0].response, Expected(kRows, g3, 10));
    EXPECT_EQ(search.outs[1].response,
              Expected(kRows, [&](int id) { return g3(id) && id != 127; }, 10, moved));
    // The queue moves once the view is gone.
    EXPECT_TRUE(KickUntil(*rig_, 0,
                          [&] { return rig_->owed_values()->counters().released.values > 0; }, 30000ms));
    stop.store(true);
    rig_->Stop();
}

TEST_F(SearchSetAsideRigTest, ACancelEndsTheParkAndTheSearch) {
    Open(4);
    ArmHeld();
    Session s0;
    Script search{&s0};
    const std::string sql = Nearest("r", 768, "WHERE g = 3 ORDER BY d LIMIT 10");
    search.lines = {sql, sql};
    sched::TaskPtr task = TaskOf(0, search);
    const auto* const parked = static_cast<const sched::CoroTask*>(task.get());
    rig_->core(0).scheduler().Submit(std::move(task));
    rig_->Start();
    ASSERT_TRUE(Within(30000ms, [&] { return sim_->pending() == 1; }));
    // What ASH reads of it, read on its core: the event, the page, the relation.
    sched::TaskWaitState seen;
    std::atomic<bool> read{false};
    const auto look = [](const sched::CoroTask* of, sched::TaskWaitState& into,
                         std::atomic<bool>& done) -> sched::Coro {
        into = of->wait_state();
        done.store(true, std::memory_order_release);
        co_return Status::OK();
    };
    rig_->Post(0, sched::MakeCoroTask(sched::SchedulingGroup::kForeground, look(parked, seen, read)));
    ASSERT_TRUE(Within(30000ms, [&] { return read.load(std::memory_order_acquire); }));
    EXPECT_EQ(seen.event, stats::WaitEvent::kIoVarHeapRead);
    EXPECT_LT(seen.p1, rig_->device().page_capacity());
    EXPECT_GT(seen.p2, 0u);
    EXPECT_NE(seen.p1, seen.p2);
    s0.cancel_flag()->store(true, std::memory_order_release);
    ASSERT_TRUE(KickUntil(*rig_, 0, [&] { return search.done.load() == 1; }, 30000ms))
        << "the cancel did not end the park";
    EXPECT_EQ(search.outs[0].status.code(), StatusCode::kCancelled) << search.outs[0].response;
    // One cancel, one statement; the read left behind finishes into nothing.
    ASSERT_TRUE(Within(60000ms, [&] {
        (void)sim_->CompleteOne();
        return search.done.load() == 2;
    }));
    EXPECT_EQ(search.outs[1].response, Expected(kRows, [](int id) { return id % 4 == 3; }, 10));
}

// A search refused in a round - here past `sort_max_rows` - ends there.
TEST_F(SearchSetAsideRigTest, ARefusalInARoundIsTheStatements) {
    Open(4);
    ArmThreads();
    rig_->core(0).dispatcher().set_sort_max_rows(10);
    Session s0;
    Script a{&s0};
    a.lines = {Nearest("r", 768, "WHERE g = 3 ORDER BY d"),
               Nearest("r", 768, "WHERE g = 3 ORDER BY d LIMIT 10")};
    Submit(0, a);
    rig_->Start();
    ASSERT_TRUE(Within(60000ms, [&] { return a.done.load() == 2; }));
    EXPECT_NE(a.outs[0].response.find("sort_max_rows"), std::string::npos) << a.outs[0].response;
    EXPECT_EQ(a.outs[1].response, Expected(kRows, [](int id) { return id % 4 == 3; }, 10));
}

// A crash with a search parked and a writer's commits beside it: the mount answers
// the committed rows, and the search leaves nothing behind it. On disk, in the
// suite's working directory: the kernel drops a file's pages there, and a tmpfs
// has none to drop.
TEST_F(SearchSetAsideRigTest, ACrashInTheParkRecoversTheCommittedVectors) {
    dir_ = std::filesystem::current_path() / ("search-crash-rig-" + std::to_string(::getpid()));
    std::filesystem::remove_all(dir_);
    Open(4, dir_);
    {
        const int fd = ::open((dir_ / "kds.db").c_str(), O_RDONLY | O_CLOEXEC);
        ASSERT_GE(fd, 0);
        EXPECT_EQ(::fdatasync(fd), 0);
        EXPECT_EQ(::posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED), 0);
        ::close(fd);
    }
    ArmHeld();
    Session s0, s1;
    Script search{&s0}, writes{&s1};
    search.lines = {Nearest("r", 768, "WHERE g = 3 ORDER BY d LIMIT 10")};
    Submit(0, search);
    rig_->Start();
    ASSERT_TRUE(Within(30000ms, [&] { return sim_->pending() == 1 || search.done.load() == 1; }));
    if (search.done.load() == 1) GTEST_SKIP() << "no page of this file system would wait";
    std::map<int, int> moved;
    for (int id = 3; id <= 60; id += 4) {
        writes.lines.push_back("UPDATE r SET v = '" + Vector(100 + id, 768) +
                               "' WHERE id = " + std::to_string(id));
        moved[id] = 100 + id;
    }
    rig_->Post(0, TaskOf(0, writes));
    ASSERT_TRUE(Within(60000ms, [&] { return writes.done.load() == writes.lines.size(); }));
    EXPECT_EQ(search.done.load(), 0u);
    crash_rig::TempDir snap;
    const Status copied = rig_->Snapshot(snap.path);
    // The instance the crash was taken of goes on: its search answers under its view.
    ASSERT_TRUE(Within(60000ms, [&] {
        (void)sim_->CompleteOne();
        return search.done.load() == 1;
    }));
    EXPECT_EQ(search.outs[0].response, Expected(kRows, [](int id) { return id % 4 == 3; }, 10));
    ASSERT_TRUE(copied.ok()) << copied.message();

    auto mounted = crash_rig::Mount(snap.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    EXPECT_EQ(mounted.value()->dispatcher().Dispatch(search.lines[0]).response,
              Expected(kRows, [](int id) { return id % 4 == 3; }, 10, moved));
}

}  // namespace
}  // namespace kds::server
