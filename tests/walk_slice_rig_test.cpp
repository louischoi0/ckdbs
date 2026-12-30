// **A statement yields at its walk boundary** (BA-S15, BA-R12, BA-Q11,
// `instructions/v3.0.0/workorder-ba-parallelism.md`).
//
// A `SELECT`'s outermost walk gives its core back every
// `SlicePolicy::pages_per_slice` pages, so a second statement on the same
// core runs inside the first one's walk. Each cell below puts that second
// statement there - one core, both tasks submitted before the reactor starts,
// the long walk first - and asks what the walk held across the gap: the
// point read is answered before the walk ends; a schema-word move frees no
// memo the walk bound and the core's epoch stays at the walk's word; a split
// leaves the walk missing and repeating nothing; a cancel ends it. The
// registry and the two bookkeeping halves have cells of their own.

#include "two_core_rig.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "retire_keys.hpp"

#include "kds/base/current_core.hpp"
#include "kds/catalog/catalog_cache.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/cancel_registry.hpp"
#include "kds/server/session.hpp"
#include "kds/server/statement_epoch.hpp"
#include "kds/wal/durability.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

// A `varchar(2000)` cell makes a row ~2 KB, so a leaf holds about four and
// `kRows` rows are ~`kRows / 4` leaves - several slices of 64 pages.
constexpr int kRows = 1600;

struct Script {
    Session* session = nullptr;
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::atomic<std::size_t> done{0};
    // Run inside the script, on the core's thread, after its last line.
    std::function<void()> after;
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], s.session, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    if (s.after) s.after();
    co_return Status::OK();
}

// The ids a `SELECT id ...` reply carries, from the newline protocol's
// rendering: a header line, then one escaped section per row.
std::vector<std::int64_t> Ids(const std::string& reply) {
    std::vector<std::int64_t> ids;
    std::size_t at = reply.find("\\n");
    while (at != std::string::npos) {
        at += 2;
        const std::size_t end = reply.find("\\n", at);
        const std::string cell = reply.substr(at, end == std::string::npos ? std::string::npos
                                                                            : end - at);
        if (!cell.empty()) ids.push_back(std::stoll(cell));
        at = end;
    }
    return ids;
}

class WalkSliceRigTest : public ::testing::Test {
protected:
    virtual TwoCoreRig::Options RigOptions() {
        TwoCoreRig::Options options;
        options.max_idle_block_ms = 20;
        return options;
    }
    void SetUp() override {
        auto opened = TwoCoreRig::Open(RigOptions());
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        ASSERT_EQ(d().Dispatch("CREATE TABLE t (id int64, name varchar(2000))").response.rfind(
                      "CREATED", 0),
                  0u);
        for (Session* s : {&long_, &other_}) s->set_durability(wal::DurabilityClass::kRelaxed);
    }
    void TearDown() override {
        if (rig_ != nullptr) rig_->Stop();
    }

    CommandDispatcher& d() { return rig_->core(0).dispatcher(); }

    // `ids` named, a hundred rows a statement.
    void Load(int first, int step, int count) {
        for (int i = 0; i < count;) {
            std::string sql = "INSERT INTO t VALUES ";
            for (int k = 0; k < 100 && i < count; ++k, ++i) {
                if (k != 0) sql += ", ";
                sql += "(" + std::to_string(first + i * step) + ", 'x')";
            }
            const std::string reply = d().Dispatch(sql).response;
            ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
        }
    }

    // Both scripts on core 0, the long one first: it runs to its first
    // slice boundary, and `other` runs there.
    void RunBoth(Script& walk, Script& other) {
        rig_->core(0).scheduler().Submit(
            sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d(), walk)));
        rig_->core(0).scheduler().Submit(
            sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d(), other)));
        rig_->Start();
        ASSERT_TRUE(Within(60000ms, [&] {
            return walk.done.load() == walk.lines.size() && other.done.load() == other.lines.size();
        })) << "the scripts never finished";
    }

    // **For a cell whose writer walks** (DT): a walked `UPDATE` or `DELETE`
    // gives its core back every 64 leaves as the read walk does, so a writer
    // of several walks no longer ends inside the reader's first suspension.
    // At the `analytic` level the read walk's slice is 16 leaves, and it is
    // still walking when the writer's last statement ends - which is what
    // these cells assert before they read the reply.
    void SliceTheReadWalkFiner() {
        ASSERT_EQ(d().Dispatch("SET PRIORITY analytic", &long_).response,
                  "SET priority=analytic");
    }

    std::unique_ptr<TwoCoreRig> rig_;
    Session long_, other_;
};

TEST_F(WalkSliceRigTest, APointReadSharingACoreWithALongWalkIsAnsweredInsideIt) {
    Load(1, 1, kRows);
    Script walk{&long_, {"SELECT id FROM t WHERE name = 'none'"}};
    Script point{&other_, {"SELECT id FROM t WHERE id = 5"}};
    std::atomic<bool> walk_done_at_point{true};
    point.after = [&] { walk_done_at_point.store(walk.done.load() == 1); };
    RunBoth(walk, point);

    EXPECT_FALSE(walk_done_at_point.load())
        << "the point read waited for the whole walk: nothing yielded";
    EXPECT_EQ(Ids(point.outs[0].response), std::vector<std::int64_t>{5});
    EXPECT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    EXPECT_TRUE(Ids(walk.outs[0].response).empty());
}

TEST_F(WalkSliceRigTest, ASchemaWordMoveDuringASuspensionFreesNoMemoTheWalkHolds) {
    Load(1, 1, kRows);
    StatementEpochs epochs(2);
    d().SetStatementEpochs(&epochs);
    catalog::Catalog& catalog = rig_->core(0).dispatcher().catalog();

    Script walk{&long_, {"SELECT id FROM t"}};
    // A DDL moves the schema word; the next statement's head revalidates,
    // which frees the memo the suspended walk is bound into - or, pinned,
    // retires it.
    Script other{&other_, {"CREATE TABLE u (id int64)", "SELECT id FROM t WHERE id = 1"}};
    std::atomic<bool> walk_running{false};
    std::atomic<std::size_t> retired{0};
    std::atomic<bool> epoch_held{false};
    other.after = [&] {
        walk_running.store(walk.done.load() == 0);
        retired.store(catalog.cache_retired_generations());
        // The walk's word is below the word the DDL published, so the
        // core's slot is too: a drop's reclaim waits for the walk.
        epoch_held.store(!epochs.AllAtLeast(catalog.schema_word_now()));
    };
    RunBoth(walk, other);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the DDL ran: nothing yielded";
    EXPECT_GT(retired.load(), 0u) << "the revalidation freed the memo under the walk";
    EXPECT_TRUE(epoch_held.load()) << "the core published a word above the suspended walk's";
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    EXPECT_EQ(Ids(walk.outs[0].response).size(), static_cast<std::size_t>(kRows));
    // Given back with the walk.
    EXPECT_EQ(catalog.cache_retired_generations(), 0u);
    EXPECT_TRUE(epochs.AllAtLeast(catalog.schema_word_now()));
    d().SetStatementEpochs(nullptr);
}

TEST_F(WalkSliceRigTest, ASplitBetweenTwoSlicesMissesAndRepeatsNoRow) {
    // Even ids; the odd ones arrive inside the walk's first suspension and
    // split leaves behind it, at it and ahead of it.
    Load(2, 2, kRows);
    Script walk{&long_, {"SELECT id FROM t"}};
    Script writer{&other_, {}};
    for (int i = 0; i < kRows; ++i) {
        writer.lines.push_back("INSERT INTO t VALUES (" + std::to_string(2 * i + 1) + ", 'x')");
    }
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the splits: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> ids = Ids(walk.outs[0].response);
    std::sort(ids.begin(), ids.end());
    std::vector<std::int64_t> expected;
    for (int i = 1; i <= kRows; ++i) expected.push_back(2 * i);
    EXPECT_EQ(ids, expected) << "the walk read under its own view and walked every row once";
}

// PLAN-AD-001-S1: an index union yields while it collects and while it
// resolves, and a decline is the walk that yields. The writer runs in its
// first suspension, inside the first branch's list: it moves the second
// branch's rows to a value the first has read, and deletes rows not reached.
TEST_F(WalkSliceRigTest, AnIndexUnionYieldsAndAnswersUnderItsOwnView) {
    ASSERT_EQ(d().Dispatch("CREATE TABLE u (id int64, v int64, w int64) BTREE").response.rfind("ERR", 0),
              std::string::npos);
    std::string rows[2];
    std::string list;
    for (int id = 1; id <= kRows; ++id) {
        const std::string i = std::to_string(id);
        std::string& half = rows[id > 800];
        half += (half.empty() ? "(" : ", (") + i + ", " + i + ", " + (id > 1500 ? "7)" : "0)");
        if (id <= 900) list += (id == 1 ? "" : ", ") + i;
    }
    for (const std::string& sql : {"INSERT INTO u VALUES " + rows[0], "INSERT INTO u VALUES " + rows[1],
                                   std::string("CREATE INDEX u_v ON u (v)"),
                                   std::string("CREATE INDEX u_w ON u (w)")}) {
        const std::string reply = d().Dispatch(sql).response;
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
    }
    SliceTheReadWalkFiner();
    const std::string held = "SELECT id FROM u WHERE v IN (" + list + ") OR w = 7";
    // A read more than its allowance: the list twice over, and every key.
    const std::string past = held + " OR id BETWEEN 1 AND 1600 OR v BETWEEN 1 AND 1600";
    Script walk{&long_, {held}};
    Script writer{&other_, {"UPDATE u SET v = 1, w = 0 WHERE id BETWEEN 1501 AND 1600",
                            "DELETE FROM u WHERE id BETWEEN 801 AND 900"}};
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the union ended before the writer: nothing yielded";
    std::vector<std::int64_t> expected;
    for (int id = 1; id <= kRows; ++id) {
        if (id <= 900 || id > 1500) expected.push_back(id);
    }
    EXPECT_EQ(Ids(walk.outs[0].response), expected);

    rig_->Stop();
    ASSERT_NE(d().Dispatch("ANALYZE " + held).response.find("IndexUnion"), std::string::npos);
    ASSERT_NE(d().Dispatch("ANALYZE " + past).response.find("union_declined=1"), std::string::npos);
    EXPECT_EQ(Ids(d().Dispatch(past).response).size(), 1500u);
}

// BTREE-AB-001 F1: with `pass_emptied_leaves` on, a leaf every slot of which
// is retired is passed whole - and still counted toward the slice, so the
// walk yields across a run of them and resumes at the leaf it named. Rows
// placed in emptied leaves ahead of the walk while it is away walk those
// leaves slot by slot again, and are past its view.
TEST_F(WalkSliceRigTest, EmptiedLeavesArePassedAcrossSlices) {
    Load(1, 1, kRows);
    ASSERT_EQ(d().Dispatch("DELETE FROM t WHERE id BETWEEN 101 AND 1500").response.rfind("ERR", 0),
              std::string::npos);
    ASSERT_EQ(testing_retire::RetireKeys(d().catalog(), rig_->store(), &rig_->wal(), "t", 101, 1500),
              1400u);
    StatementLimits limits;
    limits.pass_emptied_leaves = true;
    d().set_statement_limits(limits);
    SliceTheReadWalkFiner();
    Script walk{&long_, {"SELECT id FROM t"}};
    Script writer{&other_, {}};
    for (int id = 1200; id < 1210; ++id) {
        writer.lines.push_back("INSERT INTO t VALUES (" + std::to_string(id) + ", 'x')");
    }
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the inserts: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> ids = Ids(walk.outs[0].response);
    std::sort(ids.begin(), ids.end());
    std::vector<std::int64_t> expected;
    for (int i = 1; i <= 100; ++i) expected.push_back(i);
    for (int i = 1501; i <= kRows; ++i) expected.push_back(i);
    EXPECT_EQ(ids, expected) << "the walk passed the emptied leaves and read under its own view";
    std::vector<std::int64_t> after = Ids(d().Dispatch("SELECT id FROM t").response);
    EXPECT_EQ(after.size(), expected.size() + 10) << "a later walk finds the rows placed in them";
}

// BTREE-AB-001 F3 (the proof's §8 multi-task cell): walks parked inside a
// run of emptied leaves while the retire unlinks them and rows are placed in
// the unlinked leaves' intervals - in their left siblings, which a forward
// walk may already have passed. Both answer under their own view. The walk
// is parked at its first slice boundary, inside the run of leaves the
// retire unlinks; that the leaf id it holds is a removed one is where the
// slice falls, not read by the cell.
class WalkSliceUnlinkTest : public WalkSliceRigTest {
protected:
    // `t` loaded with `rows` named rows, 21 to 1500 deleted: the run of
    // leaves the retire empties.
    void LoadAndDelete(int rows) {
        Load(1, 1, rows);
        ASSERT_EQ(d().Dispatch("DELETE FROM t WHERE id BETWEEN 21 AND 1500").response.rfind(
                      "ERR", 0),
                  std::string::npos);
        SliceTheReadWalkFiner();
    }
    // The retire stepped with the unlink on, on core 0's reactor.
    void UnlinkTheEmptied() {
        d().SetUnlinkEmptiedLeaves(true);
        for (int step = 0; step < 64; ++step) {
            auto owed = d().StepTombstoneRetire(64);
            if (!owed.ok() || !owed.value()) break;
        }
    }
    void PlaceInTheUnlinkedIntervals() {
        for (int id = 1000; id < 1010; ++id) {
            (void)d().Dispatch("INSERT INTO t VALUES (" + std::to_string(id) + ", 'x')");
        }
    }
    static std::vector<std::int64_t> ExpectedAfterDelete(int rows) {
        std::vector<std::int64_t> expected;
        for (int i = 1; i <= 20; ++i) expected.push_back(i);
        for (int i = 1501; i <= rows; ++i) expected.push_back(i);
        return expected;
    }

    void ParkAcrossTheUnlink(const std::string& select) {
        LoadAndDelete(kRows);
        Script walk{&long_, {select}};
        Script writer{&other_, {}};
        std::atomic<bool> walk_running{false};
        std::uint64_t unlinked = 0;
        writer.after = [&] {
            walk_running.store(walk.done.load() == 0);
            UnlinkTheEmptied();
            unlinked = d().retire_queue().counters().pending_leaves;
            PlaceInTheUnlinkedIntervals();
        };
        RunBoth(walk, writer);
        ASSERT_TRUE(walk_running.load()) << "the walk ended before the unlink: nothing yielded";
        ASSERT_GT(unlinked, 0u) << "the retire unlinked nothing, so the cell tests nothing";
        ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
        std::vector<std::int64_t> ids = Ids(walk.outs[0].response);
        std::sort(ids.begin(), ids.end());
        const std::vector<std::int64_t> expected = ExpectedAfterDelete(kRows);
        EXPECT_EQ(ids, expected) << "the walk read a row of its view twice, missed one, or read "
                                    "one placed after it began";
        std::vector<std::int64_t> now = Ids(d().Dispatch("SELECT id FROM t").response);
        EXPECT_EQ(now.size(), expected.size() + 10) << "a later walk finds the rows placed";
    }
};

TEST_F(WalkSliceUnlinkTest, AForwardWalkParkedAcrossTheUnlinkAnswersUnderItsView) {
    ParkAcrossTheUnlink("SELECT id FROM t");
}

TEST_F(WalkSliceUnlinkTest, AReverseWalkParkedAcrossTheUnlinkAnswersUnderItsView) {
    ParkAcrossTheUnlink("SELECT id FROM t ORDER BY id DESC LIMIT 100000");
}

// **R3's multi-core case** (BTREE-AB-001): a walk parked inside the run of
// leaves the retire unlinks, on a two-core instance whose reactors publish
// their start stamps. The free is asked by a probe task submitted after the
// unlink (its own stamp at or past `s_L`) once core 1 has published past the
// unlink twice, so the parked walk is the only thing left below `s_L`: no
// unlinked leaf is freed and another relation's pages take none of their ids,
// and the walk answers under its view. Once it ends, the leaves are freed, a
// new relation's rows take the ids, and the old relation reads whole. Gate 3
// (the redo start) is opened by its bound; `EmptiedLeafFreeTest` pins it.
class WalkSliceUnlinkFreeTest : public WalkSliceUnlinkTest {
protected:
    // Long enough a walk that it is still parked when core 1 has answered.
    static constexpr int kFreeRows = 8000;
    static constexpr wal::Lsn kGate3Open = std::numeric_limits<wal::Lsn>::max();

    TwoCoreRig::Options RigOptions() override {
        TwoCoreRig::Options options = WalkSliceUnlinkTest::RigOptions();
        options.unit_stamps = true;
        return options;
    }
    // The ids of `pages` that are allocated, removed btree leaves of `oid`.
    std::size_t StillRemovedLeavesOf(const std::vector<PageId>& pages, std::uint64_t oid) {
        std::size_t n = 0;
        for (const PageId page : pages) {
            if (!rig_->store().IsAllocated(page)) continue;
            auto bytes = rig_->store().GetForRead(page);
            if (!bytes.ok()) continue;
            if (heap::PageView(bytes.value().bytes()).removed() &&
                storage::GetOwnerOid(bytes.value().bytes()) == oid) {
                ++n;
            }
        }
        return n;
    }
    std::uint64_t OidOf(const std::string& name) {
        const std::vector<std::int64_t> oid = Ids(
            d().Dispatch("SELECT oid FROM sys.tables WHERE name = '" + name + "'").response);
        return oid.empty() ? 0 : static_cast<std::uint64_t>(oid.front());
    }
    // `count` rows of `table` (id, s) from id `first`, ten a statement; the
    // rows placed.
    int InsertRows(const std::string& table, int first, int count) {
        int placed = 0;
        for (int i = 0; i < count; i += 10) {
            std::string sql = "INSERT INTO " + table + " VALUES ";
            for (int k = 0; k < 10; ++k) {
                if (k != 0) sql += ", ";
                sql += "(" + std::to_string(first + i + k) + ", 'r')";
            }
            if (d().Dispatch(sql).response.rfind("ERR", 0) != 0) placed += 10;
        }
        return placed;
    }

    struct Probe {
        WalkSliceUnlinkFreeTest* cell = nullptr;
        Script* walk = nullptr;
        std::vector<PageId> pages;
        std::uint64_t t_oid = 0;
        std::atomic<int> core1_ran{0};
        int round = 0;
        std::function<bool()> core1_past = [this] { return core1_ran.load() >= round; };
        bool walk_running = false;
        Status free_status;
        std::uint64_t freed = 0;
        int u_rows = 0;
        std::size_t removed_after_reuse = 0;
        std::atomic<bool> done{false};
    };
    static sched::Coro Bump(std::atomic<int>& n) {
        n.fetch_add(1);
        co_return Status::OK();
    }
    static sched::Coro RunProbe(Probe& p) {
        // Each no-op runs on core 1 in an iteration that began after the one
        // its predecessor ran in, so after the second, core 1's word was
        // published after the unlink with nothing older live there.
        for (p.round = 1; p.round <= 2; ++p.round) {
            p.cell->rig_->Post(1, sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                                      Bump(p.core1_ran)));
            sched::WaitScope idle(stats::WaitEvent::kIdleBackground);
            co_await sched::WaitUntil{&p.core1_past};
        }
        // And core 0 has published at least once since the probe began: only
        // the walk's stamp is below `s_L` on either core now.
        {
            sched::WaitScope idle(stats::WaitEvent::kIdleBackground);
            co_await sched::Yield{};
        }
        p.walk_running = p.walk->done.load() == 0;
        CommandDispatcher& d = p.cell->d();
        auto freed = exec::FreePendingLeaves(p.cell->rig_->store(), d.retire_queue(),
                                             p.cell->rig_->unit_stamps(), kGate3Open, /*wal=*/nullptr);
        p.free_status = freed.status();
        p.freed = freed.ok() ? freed.value().freed : 0;
        // Pages offered to another relation while the walk is parked.
        (void)d.Dispatch("CREATE TABLE u (id int64, s varchar(2000))");
        p.u_rows = p.cell->InsertRows("u", 1, 400);
        p.removed_after_reuse = p.cell->StillRemovedLeavesOf(p.pages, p.t_oid);
        p.cell->PlaceInTheUnlinkedIntervals();
        p.done.store(true);
        co_return Status::OK();
    }
};

TEST_F(WalkSliceUnlinkFreeTest, AParkedWalkHoldsTheFreeAndTheIdsReuseUntilItEnds) {
    LoadAndDelete(kFreeRows);
    Probe probe;
    probe.cell = this;
    probe.t_oid = OidOf("t");
    ASSERT_NE(probe.t_oid, 0u);
    Script walk{&long_, {"SELECT id FROM t"}};
    Script writer{&other_, {}};
    probe.walk = &walk;
    std::uint64_t s_max = 0;
    writer.after = [&] {
        UnlinkTheEmptied();
        for (const exec::RetireQueue::PendingLeaf& leaf : d().retire_queue().PendingLeaves()) {
            probe.pages.push_back(leaf.page);
            s_max = std::max(s_max, leaf.stamp);
        }
        rig_->core(0).scheduler().Submit(
            sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunProbe(probe)));
    };
    RunBoth(walk, writer);
    ASSERT_TRUE(Within(60000ms, [&] { return probe.done.load(); })) << "the probe never ended";
    ASSERT_FALSE(probe.pages.empty()) << "the retire unlinked nothing, so the cell tests nothing";
    ASSERT_TRUE(probe.walk_running) << "the walk ended before the probe asked: it tests nothing";
    ASSERT_TRUE(probe.free_status.ok()) << probe.free_status.message();
    EXPECT_EQ(probe.freed, 0u) << "a leaf was freed under a walk parked before its unlink";
    EXPECT_EQ(probe.u_rows, 400);
    EXPECT_EQ(probe.removed_after_reuse, probe.pages.size())
        << "an unlinked leaf's id was reissued while the walk was parked";
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> ids = Ids(walk.outs[0].response);
    std::sort(ids.begin(), ids.end());
    std::vector<std::int64_t> expected = ExpectedAfterDelete(kFreeRows);
    EXPECT_EQ(ids, expected) << "the parked walk answered other than its view";

    // The walk ended: both reactors publish past the unlinks' stamps.
    sched::UnitStamps& stamps = *rig_->unit_stamps();
    ASSERT_TRUE(Within(5000ms, [&] { return stamps.AllPast(s_max); }))
        << "a core's word stayed below the unlinks after the walk ended";
    rig_->Stop();
    CurrentCoreGuard as(0);
    // Gate 5: every unit ended, and the log holds a record not yet durable -
    // the terminal record of one of them, for all the free can know.
    auto device = wal::MemoryLogDevice::Create(1u << 20);
    ASSERT_TRUE(device.ok()) << device.status().message();
    sched::ManualClock clock;
    auto wal = wal::WalManager::Open(device.value().get(), clock);
    ASSERT_TRUE(wal.ok()) << wal.status().message();
    auto terminal = wal.value()->Append(
        wal::RecordSpec{wal::RecordType::kTxnCommit, 1, kInvalidPageId, 0}, {});
    ASSERT_TRUE(terminal.ok()) << terminal.status().message();
    auto held = exec::FreePendingLeaves(rig_->store(), d().retire_queue(), &stamps, kGate3Open,
                                        wal.value().get());
    ASSERT_TRUE(held.ok()) << held.status().message();
    EXPECT_EQ(held.value().freed, 0u) << "a leaf was freed ahead of a terminal record";
    EXPECT_EQ(d().retire_queue().counters().pending_leaves, probe.pages.size());
    ASSERT_TRUE(wal.value()->SyncAll().ok());
    auto freed = exec::FreePendingLeaves(rig_->store(), d().retire_queue(), &stamps, kGate3Open,
                                         wal.value().get());
    ASSERT_TRUE(freed.ok()) << freed.status().message();
    EXPECT_EQ(freed.value().freed, probe.pages.size());
    EXPECT_EQ(d().retire_queue().counters().pending_leaves, 0u);
    // The freed ids reissued to another relation's rows; `t` reads whole.
    ASSERT_EQ(d().Dispatch("CREATE TABLE w (id int64, s varchar(2000))").response.rfind(
                  "CREATED", 0),
              0u);
    const auto reused = [&] {
        for (const PageId page : probe.pages) {
            if (rig_->store().IsAllocated(page)) return true;
        }
        return false;
    };
    int rows = 0;
    while (!reused() && rows < 4000) {
        const int placed = InsertRows("w", rows + 1, 100);
        ASSERT_EQ(placed, 100);
        rows += placed;
    }
    ASSERT_TRUE(reused()) << "no freed id was reissued";
    EXPECT_EQ(StillRemovedLeavesOf(probe.pages, probe.t_oid), 0u);
    std::vector<std::int64_t> now = Ids(d().Dispatch("SELECT id FROM t").response);
    std::sort(now.begin(), now.end());
    for (int id = 1000; id < 1010; ++id) expected.push_back(id);
    std::sort(expected.begin(), expected.end());
    EXPECT_EQ(now, expected) << "the old relation read rows of the ids' next owner";
}

// ---- The reverse walk (CV O2, CV-R3, CV-R4) --------------------------------
//
// `ORDER BY id DESC LIMIT <more than the relation>` is elided onto a walk
// from the high end down, which yields where the forward walk yields and
// steps left by a seek from the last leaf's `min_key`.

int Height(CommandDispatcher& d) {
    const std::vector<std::int64_t> h =
        Ids(d.Dispatch("SELECT height FROM sys.relation_stats WHERE name = 't'").response);
    return h.empty() ? 0 : static_cast<int>(h.front());
}

TEST_F(WalkSliceRigTest, AReverseWalkYieldsAndAPointReadIsAnsweredInsideIt) {
    Load(1, 1, kRows);
    const std::string reverse = "SELECT id FROM t ORDER BY id DESC LIMIT 100000";
    ASSERT_NE(d().Dispatch("ANALYZE " + reverse).response.find("order=tuple_key_desc"),
              std::string::npos);
    Script walk{&long_, {reverse}};
    Script point{&other_, {"SELECT id FROM t WHERE id = 5"}};
    std::atomic<bool> walk_done_at_point{true};
    point.after = [&] { walk_done_at_point.store(walk.done.load() == 1); };
    RunBoth(walk, point);

    EXPECT_FALSE(walk_done_at_point.load())
        << "the point read waited for the whole reverse walk: nothing yielded";
    EXPECT_EQ(Ids(point.outs[0].response), std::vector<std::int64_t>{5});
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> expected;
    for (int i = kRows; i >= 1; --i) expected.push_back(i);
    EXPECT_EQ(Ids(walk.outs[0].response), expected);
}

TEST_F(WalkSliceRigTest, SplitsAndARootGrowthBehindAReverseWalkMissAndRepeatNoRow) {
    // Even ids; the odd ones arrive inside the walk's suspensions, splitting
    // leaves at, behind and ahead of the walk's position, and enough of them
    // that the tree grows a level.
    Load(2, 2, kRows);
    const int height_before = Height(d());
    Script walk{&long_, {"SELECT id FROM t ORDER BY id DESC LIMIT 100000"}};
    Script writer{&other_, {}};
    for (int i = 0; i < 2 * kRows; ++i) {
        writer.lines.push_back("INSERT INTO t VALUES (" + std::to_string(2 * i + 1) + ", 'x')");
    }
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the splits: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    EXPECT_GT(Height(d()), height_before) << "no root growth happened under the walk";
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> expected;
    for (int i = kRows; i >= 1; --i) expected.push_back(2 * i);
    EXPECT_EQ(Ids(walk.outs[0].response), expected)
        << "the reverse walk read under its own view, in order, every row once";
}

TEST_F(WalkSliceRigTest, UpdatesAndDeletesInsideAReverseWalkLeaveItsViewWhole) {
    // Rows the walk has not reached yet are updated and deleted inside its
    // suspensions, so the walk reads them through their undo under a held
    // leaf: it still returns every row, in order, as its view saw them.
    Load(1, 1, kRows);
    SliceTheReadWalkFiner();
    Script walk{&long_, {"SELECT id FROM t WHERE name = 'x' ORDER BY id DESC LIMIT 100000"}};
    Script writer{&other_,
                  {"UPDATE t SET name = 'y' WHERE id BETWEEN 1 AND 400",
                   "DELETE FROM t WHERE id BETWEEN 401 AND 800",
                   "UPDATE t SET name = 'z' WHERE id BETWEEN 1500 AND 1600"}};
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the writes: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> expected;
    for (int i = kRows; i >= 1; --i) expected.push_back(i);
    EXPECT_EQ(Ids(walk.outs[0].response), expected);
}

TEST_F(WalkSliceRigTest, RetiredSlotsAreNoRowsToAReverseWalk) {
    Load(1, 1, 400);
    ASSERT_EQ(d().Dispatch("DELETE FROM t WHERE id BETWEEN 100 AND 299").response.rfind("ERR", 0),
              std::string::npos);
    ASSERT_EQ(testing_retire::RetireKeys(d().catalog(), rig_->store(), &rig_->wal(), "t", 100, 299),
              200u);
    std::vector<std::int64_t> expected;
    for (int i = 400; i >= 300; --i) expected.push_back(i);
    for (int i = 99; i >= 1; --i) expected.push_back(i);
    EXPECT_EQ(Ids(d().Dispatch("SELECT id FROM t ORDER BY id DESC LIMIT 1000").response), expected);
}

TEST_F(WalkSliceRigTest, ACancelEndsAReverseWalkAtItsNextBoundary) {
    Load(1, 1, kRows);
    Script walk{&long_, {"BEGIN", "SELECT id FROM t ORDER BY id DESC LIMIT 100000"}};
    Script canceller{&other_, {}};
    std::atomic<bool> walk_running{false};
    canceller.after = [&] {
        walk_running.store(walk.done.load() == 1);
        long_.RequestCancel();
    };
    RunBoth(walk, canceller);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the cancel: nothing yielded";
    EXPECT_EQ(walk.outs[1].status.code(), StatusCode::kCancelled) << walk.outs[1].response;
    EXPECT_TRUE(long_.failed());
    EXPECT_FALSE(long_.TakeCancel());
}

// ---- The ordered index run (CV O1, CV-R3, CV-R4) ---------------------------
//
// An index covering a ~2 KB cell holds about four entries a leaf, so the
// walk of 1,600 entries crosses many slice boundaries. `k` runs against the
// tuple key, so the index order is the reply's and not the relation's.

void LoadOrdered(CommandDispatcher& d, int rows) {
    ASSERT_EQ(d.Dispatch("CREATE TABLE o (id int64, k int64, name varchar(2000))")
                  .response.rfind("CREATED", 0),
              0u);
    ASSERT_EQ(d.Dispatch("CREATE INDEX o_k ON o (k) COVERING (name)").response.rfind("CREATED", 0),
              0u);
    for (int i = 0; i < rows;) {
        std::string sql = "INSERT INTO o VALUES ";
        for (int n = 0; n < 100 && i < rows; ++n, ++i) {
            if (n != 0) sql += ", ";
            sql += "(" + std::to_string(i + 1) + ", " + std::to_string(2 * (rows - i)) + ", 'x')";
        }
        const std::string reply = d.Dispatch(sql).response;
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
    }
}

TEST_F(WalkSliceRigTest, AnOrderedIndexWalkYieldsAndMissesAndRepeatsNoRowUnderDivides) {
    LoadOrdered(d(), kRows);
    const std::string ordered = "SELECT id FROM o ORDER BY k LIMIT 100000";
    ASSERT_NE(d().Dispatch("ANALYZE " + ordered).response.find("order=index_asc"),
              std::string::npos);
    Script walk{&long_, {ordered}};
    // Odd keys between every two the walk will read, each a divide of a
    // leaf behind, at or ahead of it, and moves of keys it has not reached.
    Script writer{&other_, {"SELECT id FROM o WHERE id = 5"}};
    for (int i = 0; i < kRows; ++i) {
        writer.lines.push_back("INSERT INTO o VALUES (" + std::to_string(kRows + 1 + i) + ", " +
                               std::to_string(2 * i + 1) + ", 'x')");
    }
    writer.lines.push_back("UPDATE o SET k = 0 WHERE id BETWEEN 1 AND 50");
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the writes: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> expected;
    for (int i = kRows; i >= 1; --i) expected.push_back(i);
    EXPECT_EQ(Ids(walk.outs[0].response), expected)
        << "the ordered walk read under its own view, in its order, every row once";
}

TEST_F(WalkSliceRigTest, AReverseOrderedIndexWalkYieldsAndMissesAndRepeatsNoRowUnderDivides) {
    LoadOrdered(d(), kRows);
    const std::string ordered = "SELECT id FROM o ORDER BY k DESC LIMIT 100000";
    ASSERT_NE(d().Dispatch("ANALYZE " + ordered).response.find("order=index_desc"),
              std::string::npos);
    SliceTheReadWalkFiner();
    Script walk{&long_, {ordered}};
    Script writer{&other_, {"SELECT id FROM o WHERE id = 5"}};
    for (int i = 0; i < kRows; ++i) {
        writer.lines.push_back("INSERT INTO o VALUES (" + std::to_string(kRows + 1 + i) + ", " +
                               std::to_string(2 * i + 1) + ", 'x')");
    }
    writer.lines.push_back("UPDATE o SET k = 99999 WHERE id BETWEEN 1500 AND 1600");
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the writes: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> expected;
    for (int i = 1; i <= kRows; ++i) expected.push_back(i);  // k = 2 * (kRows + 1 - id)
    EXPECT_EQ(Ids(walk.outs[0].response), expected)
        << "the reverse ordered walk read under its own view, in order, every row once";
}

// ---- The tuple key alone over an index pinned whole (PLAN-AA-001) -----------
//
// Odd ids under `g = 1`, even ids under `g = 2`, each entry ~2 KB wide. The
// writer moves every even id to `g = 1` - an entry between every two the walk
// reads, a divide at each - and adds rows above the high end, while the walk
// reads `g = 1` in tuple key order under its own view: the odd ids, once each.

void LoadPinned(CommandDispatcher& d, int rows) {
    ASSERT_EQ(d.Dispatch("CREATE TABLE p (id int64, g int64, name varchar(2000))")
                  .response.rfind("CREATED", 0),
              0u);
    ASSERT_EQ(d.Dispatch("CREATE INDEX p_g ON p (g) COVERING (name)").response.rfind("CREATED", 0),
              0u);
    for (int i = 1; i <= rows;) {
        std::string sql = "INSERT INTO p VALUES ";
        for (int n = 0; n < 100 && i <= rows; ++n, ++i) {
            if (n != 0) sql += ", ";
            sql += "(" + std::to_string(i) + ", " + std::to_string(i % 2 == 1 ? 1 : 2) + ", 'x')";
        }
        const std::string reply = d.Dispatch(sql).response;
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
    }
}

class PinnedOrderRigTest : public WalkSliceRigTest {
protected:
    void WalkUnderDivides(bool descending) {
        LoadPinned(d(), kRows);
        const std::string ordered = std::string("SELECT id FROM p WHERE g = 1 ORDER BY id") +
                                    (descending ? " DESC" : "") + " LIMIT 100000";
        ASSERT_NE(d().Dispatch("ANALYZE " + ordered)
                      .response.find(descending ? "order=index_desc" : "order=index_asc"),
                  std::string::npos);
        if (descending) SliceTheReadWalkFiner();
        Script walk{&long_, {ordered}};
        Script writer{&other_, {"SELECT id FROM p WHERE id = 5"}};
        for (int i = 2; i <= kRows; i += 2) {
            writer.lines.push_back("UPDATE p SET g = 1 WHERE id = " + std::to_string(i));
        }
        for (int i = 1; i <= 200; ++i) {
            writer.lines.push_back("INSERT INTO p VALUES (" + std::to_string(kRows + i) +
                                   ", 1, 'x')");
        }
        std::atomic<bool> walk_running{false};
        writer.after = [&] { walk_running.store(walk.done.load() == 0); };
        RunBoth(walk, writer);

        ASSERT_TRUE(walk_running.load()) << ordered << ": the walk ended before the writes";
        for (const DispatchOutcome& out : writer.outs) {
            ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
        }
        ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
        std::vector<std::int64_t> expected;
        for (int i = 1; i <= kRows; i += 2) expected.push_back(i);
        if (descending) std::reverse(expected.begin(), expected.end());
        EXPECT_EQ(Ids(walk.outs[0].response), expected)
            << ordered << ": read under its own view, in tuple key order, every row once";
    }
};

TEST_F(PinnedOrderRigTest, AscendingMissesAndRepeatsNoRowUnderDivides) {
    WalkUnderDivides(/*descending=*/false);
}

TEST_F(PinnedOrderRigTest, DescendingMissesAndRepeatsNoRowUnderDivides) {
    WalkUnderDivides(/*descending=*/true);
}

TEST_F(WalkSliceRigTest, AnIndexRangeReadYieldsBetweenItsDescentsAndReadsUnderItsView) {
    // FA-S1: the outermost index step collects its range's entries, then
    // resolves each row by a descent - and gives its core back every
    // `SlicePolicy::descents_per_slice()` of them, so the statements of
    // another session run inside it. What they write is not in its answer:
    // the keys were collected and the view minted before the first yield.
    // **Mutation**, measured: the boundary taken out of `RunIndexStep`'s
    // resolve loop - killed 1 in 1.
    LoadOrdered(d(), kRows);
    const std::string ranged = "SELECT id FROM o WHERE k BETWEEN 2 AND " + std::to_string(2 * kRows);
    ASSERT_NE(d().Dispatch("ANALYZE " + ranged).response.find("IndexRange"), std::string::npos)
        << d().Dispatch("ANALYZE " + ranged).response;
    SliceTheReadWalkFiner();
    Script walk{&long_, {ranged}};
    Script writer{&other_,
                  {"SELECT id FROM o WHERE id = 5",
                   "DELETE FROM o WHERE id BETWEEN 1500 AND 1600",
                   "INSERT INTO o VALUES (" + std::to_string(kRows + 1) + ", 4, 'x')",
                   "UPDATE o SET k = 99999 WHERE id BETWEEN 1400 AND 1499"}};
    std::atomic<bool> walk_running{false};
    writer.after = [&] { walk_running.store(walk.done.load() == 0); };
    RunBoth(walk, writer);

    ASSERT_TRUE(walk_running.load()) << "the read ended before the writes: nothing yielded";
    for (const DispatchOutcome& out : writer.outs) {
        ASSERT_EQ(out.response.rfind("ERR", 0), std::string::npos) << out.response;
    }
    ASSERT_TRUE(walk.outs[0].status.ok()) << walk.outs[0].response;
    std::vector<std::int64_t> expected;
    for (int i = 1; i <= kRows; ++i) expected.push_back(i);
    EXPECT_EQ(Ids(walk.outs[0].response), expected)
        << "the range read under its own view, in tuple key order, every row once";
}

TEST_F(WalkSliceRigTest, ARetiredKeyNamedAgainIsReadAtItsNewKeyOnly) {
    // The retired rows' entries stay (IX1) and name tuple keys a named INSERT
    // binds again, under another order value: each row comes out once, at
    // the key its visible version holds (CV-R2's key check).
    LoadOrdered(d(), 300);
    ASSERT_EQ(d().Dispatch("DELETE FROM o WHERE id BETWEEN 1 AND 100").response.rfind("ERR", 0),
              std::string::npos);
    ASSERT_EQ(testing_retire::RetireKeys(d().catalog(), rig_->store(), &rig_->wal(), "o", 1, 100),
              100u);
    for (int id = 1; id <= 100; ++id) {
        const std::string reply = d().Dispatch("INSERT INTO o VALUES (" + std::to_string(id) +
                                               ", " + std::to_string(10000 + id) + ", 'x')")
                                      .response;
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
    }
    std::vector<std::int64_t> expected;
    for (int id = 300; id >= 101; --id) expected.push_back(id);  // k = 2 * (301 - id)
    for (int id = 1; id <= 100; ++id) expected.push_back(id);    // k = 10000 + id
    EXPECT_EQ(Ids(d().Dispatch("SELECT id FROM o ORDER BY k LIMIT 1000").response), expected);
}

TEST_F(WalkSliceRigTest, ACancelEndsTheWalkAtItsNextBoundaryAndFailsTheTransaction) {
    Load(1, 1, kRows);
    Script walk{&long_, {"BEGIN", "SELECT id FROM t"}};
    Script canceller{&other_, {}};
    std::atomic<bool> walk_running{false};
    canceller.after = [&] {
        walk_running.store(walk.done.load() == 1);
        long_.RequestCancel();
    };
    RunBoth(walk, canceller);

    ASSERT_TRUE(walk_running.load()) << "the walk ended before the cancel: nothing yielded";
    EXPECT_EQ(walk.outs[1].status.code(), StatusCode::kCancelled) << walk.outs[1].response;
    EXPECT_EQ(walk.outs[1].response.rfind("ERR", 0), 0u);
    EXPECT_TRUE(long_.failed()) << "a cancelled statement leaves its transaction failed";
    EXPECT_FALSE(long_.TakeCancel()) << "the walk took the cancel: one cancel, one statement";
}

TEST_F(WalkSliceRigTest, AShortWalkNeverSeesACancel) {
    // No boundary, no observation: the flag waits for the session's next
    // frame (`KwpSession::OnFrame`).
    Load(1, 1, 8);
    long_.RequestCancel();
    const DispatchOutcome out = d().Dispatch("SELECT id FROM t", &long_);
    EXPECT_TRUE(out.status.ok()) << out.response;
    EXPECT_TRUE(long_.TakeCancel());
}

// The polls of core 0's `foreground` group one walk took, at each level in
// `levels`, run in turn by one task on the core's own thread: a walk's poll
// count is its yields plus one, so the ratio is the slices'.
sched::Coro CountWalkPolls(CommandDispatcher& d, sched::Scheduler& core, Session& s,
                           std::vector<Priority> levels, std::vector<std::uint64_t>* polls,
                           std::atomic<bool>* done) {
    for (const Priority level : levels) {
        s.set_priority(level);
        DispatchOutcome out;
        const std::uint64_t before = core.polls_total(sched::SchedulingGroup::kForeground);
        co_await d.DispatchAsync("SELECT id FROM t WHERE name = 'none'", &s, &out);
        polls->push_back(core.polls_total(sched::SchedulingGroup::kForeground) - before);
    }
    s.set_priority(Priority::kNormal);
    done->store(true, std::memory_order_release);
    co_return Status::OK();
}

// **The walk slice is the walking session's level's** (BL-R2, BL-S4): an
// `analytic` walk yields every 16 pages, four times as often as a `normal`
// one at 64, which is `exec::SlicePolicy::pages_per_slice` re-scoped.
//
// **The mutation**: drop `PagesPerSlice` from `SelectRun` and both walks
// take the same polls.
TEST_F(WalkSliceRigTest, AnAnalyticWalkYieldsFourTimesAsOftenAsANormalOne) {
    Load(1, 1, kRows);
    std::vector<std::uint64_t> polls;
    std::atomic<bool> done{false};
    rig_->core(0).scheduler().Submit(sched::MakeCoroTask(
        sched::SchedulingGroup::kForeground,
        CountWalkPolls(d(), rig_->core(0).scheduler(), long_,
                       {Priority::kNormal, Priority::kAnalytic}, &polls, &done)));
    rig_->Start();
    ASSERT_TRUE(Within(60000ms, [&] { return done.load(std::memory_order_acquire); }))
        << "the walks never finished";
    ASSERT_EQ(polls.size(), 2u);
    EXPECT_GE(polls[0], 3u) << "a normal walk over ~400 leaves did not yield";
    EXPECT_GE(polls[1], 3 * polls[0]) << "normal " << polls[0] << " polls, analytic " << polls[1];
}

// ---- EH-Sy: an aggregated walk is handed to the slices too ---------------

// A fold over the whole relation yields as a plain walk does, so a point
// read on its core is answered before the fold ends. **The mutation**: route
// every aggregated statement back to `RunAggregated` and the point read
// waits for the whole fold.
TEST_F(WalkSliceRigTest, APointReadSharingACoreWithALongFoldIsAnsweredInsideIt) {
    Load(1, 1, kRows);
    Script fold{&long_, {"SELECT COUNT(*), SUM(id), MIN(id), MAX(id) FROM t"}};
    Script point{&other_, {"SELECT id FROM t WHERE id = 5"}};
    std::atomic<bool> fold_done_at_point{true};
    point.after = [&] { fold_done_at_point.store(fold.done.load() == 1); };
    RunBoth(fold, point);

    EXPECT_FALSE(fold_done_at_point.load())
        << "the point read waited for the whole fold: nothing yielded";
    EXPECT_EQ(Ids(point.outs[0].response), std::vector<std::int64_t>{5});
    const std::string want = "count(*),sum(id),min(id),max(id)\\n" + std::to_string(kRows) + "," +
                             std::to_string(std::int64_t{kRows} * (kRows + 1) / 2) + ",1," +
                             std::to_string(kRows);
    EXPECT_EQ(fold.outs[0].response, want);
}

// **EH-R7, `[quiet-wrong]`**: two folds parked on one core at once, each in
// the other's suspension, must each answer as it would alone. Each owns its
// accumulator; on the dispatcher's one shared aggregator the second fold's
// `Reset` would point the first's state at another statement mid-walk.
// Different shapes on purpose - a global fold over the whole relation, which
// takes its rows from their bytes, and a grouped fold over its first half,
// which takes them through the frame - so a fold fed the other's rows or
// spec answers visibly wrong; the second is half the first's walk, so it
// ends inside it.
TEST_F(WalkSliceRigTest, TwoFoldsInterleavedOnOneCoreEachAnswerAsAlone) {
    Load(1, 1, kRows);
    const std::string global = "SELECT COUNT(*), SUM(id), MAX(id) FROM t";
    const std::string grouped =
        "SELECT name, COUNT(*), SUM(id) FROM t WHERE id <= " + std::to_string(kRows / 2) +
        " GROUP BY name";
    const std::string global_alone = d().Dispatch(global).response;
    const std::string grouped_alone = d().Dispatch(grouped).response;
    ASSERT_EQ(grouped_alone.rfind("ERR", 0), std::string::npos) << grouped_alone;

    SliceTheReadWalkFiner();  // `long_` yields every 16 pages
    ASSERT_EQ(d().Dispatch("SET PRIORITY analytic", &other_).response, "SET priority=analytic");
    Script first{&long_, {global}};
    Script second{&other_, {grouped}};
    std::atomic<bool> first_done_at_second{true};
    second.after = [&] { first_done_at_second.store(first.done.load() == 1); };
    RunBoth(first, second);

    EXPECT_FALSE(first_done_at_second.load())
        << "the second fold ran after the first ended: the two never shared the core";
    EXPECT_EQ(first.outs[0].response, global_alone);
    EXPECT_EQ(second.outs[0].response, grouped_alone);
}

// A cancel ends a fold at its next slice boundary as it ends a walk.
TEST_F(WalkSliceRigTest, ACancelEndsAFoldAtItsNextBoundary) {
    Load(1, 1, kRows);
    Script fold{&long_, {"BEGIN", "SELECT COUNT(*), SUM(id) FROM t"}};
    Script canceller{&other_, {}};
    std::atomic<bool> fold_running{false};
    canceller.after = [&] {
        fold_running.store(fold.done.load() == 1);
        long_.RequestCancel();
    };
    RunBoth(fold, canceller);

    ASSERT_TRUE(fold_running.load()) << "the fold ended before the cancel: nothing yielded";
    EXPECT_EQ(fold.outs[1].status.code(), StatusCode::kCancelled) << fold.outs[1].response;
    EXPECT_TRUE(long_.failed()) << "a cancelled statement leaves its transaction failed";
}

TEST_F(WalkSliceRigTest, ACoreTornDownWithAWalkBetweenSlicesReleasesItFirst) {
    // A peer's walk, run by hand to its first boundary and left queued; the
    // rig is then destroyed with it there. The scheduler goes last of the
    // runtime's members, so the walk's frame must be destroyed before the
    // dispatcher, catalog and transaction manager it releases into.
    Load(1, 1, kRows);
    CommandDispatcher& peer = rig_->core(1).dispatcher();
    Script walk{&long_, {"SELECT id FROM t"}};
    rig_->core(1).scheduler().Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(peer, walk)));
    // `RunOnce` declares its core on the calling thread and leaves it
    // declared, as a reactor's own thread wants; this one is the test's, and
    // a later cell in the same process must not run as core 1.
    const CurrentCoreGuard as_test_thread(CurrentCore());
    for (int i = 0; i < 4; ++i) (void)rig_->core(1).scheduler().RunOnce();
    ASSERT_EQ(walk.done.load(), 0u) << "the walk finished before the teardown";
    rig_.reset();
}

// ---- The bookkeeping, alone ----------------------------------------------

TEST(StatementEpochHoldTest, TheSlotPublishesTheLowestWordItsCoreHolds) {
    StatementEpochs epochs(1);
    epochs.Enter(0);
    epochs.Publish(0, 5);
    epochs.Hold(0, 5);
    epochs.Leave(0);
    EXPECT_FALSE(epochs.AllAtLeast(6)) << "a held walk is still a statement on the core";
    EXPECT_TRUE(epochs.AllAtLeast(5));

    epochs.Enter(0);
    epochs.Publish(0, 9);
    epochs.Hold(0, 9);
    epochs.Hold(0, 9);
    epochs.Leave(0);
    epochs.Release(0, 5);
    EXPECT_FALSE(epochs.AllAtLeast(10));
    EXPECT_TRUE(epochs.AllAtLeast(9));
    epochs.Release(0, 9);
    EXPECT_FALSE(epochs.AllAtLeast(10)) << "one of two holds of a word was given back";
    epochs.Release(0, 9);
    EXPECT_TRUE(epochs.AllAtLeast(StatementEpochs::kIdle));
}

TEST(CatalogCachePinTest, AnInvalidateUnderAPinRetiresTheMemoWithItsAddresses) {
    catalog::CatalogCache cache;
    catalog::TableAccess access;
    access.oid = 4000;
    const catalog::TableAccess* bound = cache.PutTableAccess(access);
    const std::uint64_t first = cache.Pin();
    cache.Invalidate();
    EXPECT_EQ(cache.FindTableAccess(4000), nullptr) << "the next statement fills afresh";
    EXPECT_EQ(cache.retired_generations(), 1u);
    EXPECT_EQ(bound->oid, 4000u) << "the pinned walk's pointer still names its entry";

    // A later walk overlapping the first pins its own generation; the first
    // generation goes when *its* walk ends, not when the core goes idle.
    cache.PutTableAccess(access);
    const std::uint64_t second = cache.Pin();
    cache.Invalidate();
    EXPECT_EQ(cache.retired_generations(), 2u);
    cache.Unpin(first);
    EXPECT_EQ(cache.retired_generations(), 1u) << "the first walk's generation outlived it";
    cache.Unpin(second);
    EXPECT_EQ(cache.retired_generations(), 0u);

    cache.PutTableAccess(access);
    cache.Invalidate();
    EXPECT_EQ(cache.retired_generations(), 0u) << "with no pin, an invalidate frees at once";
}

TEST(CancelRegistryTest, OnlyTheRightKeySetsTheFlagAndAClosedSessionIsGone) {
    CancelRegistry registry;
    auto flag = std::make_shared<std::atomic<bool>>(false);
    registry.Register(7, 0xABCD, flag);
    EXPECT_FALSE(registry.Cancel(7, 0xABCE));
    EXPECT_FALSE(registry.Cancel(8, 0xABCD));
    EXPECT_FALSE(flag->load());
    EXPECT_TRUE(registry.Cancel(7, 0xABCD));
    EXPECT_TRUE(flag->load());
    flag->store(false);
    registry.Unregister(7);
    EXPECT_FALSE(registry.Cancel(7, 0xABCD));
    EXPECT_FALSE(flag->load());
}

}  // namespace
}  // namespace kds::server
