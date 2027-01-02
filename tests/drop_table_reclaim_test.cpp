// **BF: DROP TABLE page reclamation**
// (`instructions/v3.0.0/workorder-bf-drop-table-page-reclaim.md`).
//
// BF-S1's cells, written before anything is built:
//
// - **The warm-up premise** (§1.4, §1.9 item 1, BF-R4's `cores > 1` arm). A
//   mount's completion checkpoint moves the durable redo start `D` past the
//   replayed log at `cores = 1`, and leaves the mount's anchor where it was
//   at `cores = 2` until every core has published. The cell shows it the
//   only way a free could be hurt by it: a dropped relation's bit is
//   cleared in the image a crash right after that checkpoint leaves, and
//   the next mount is refused at `cores = 2` and mounts at `cores = 1`. No
//   store code is touched - the bit is cleared by editing the map page's
//   bytes in the copied file.
// - **Red at `df741e3c`**, each for the reason it names: a dropped
//   relation's pages stay allocated across a restart; five create-fill-drop
//   rounds grow the volume by four rounds' pages; a new relation never
//   lands on a dropped one's ids; the verifier accepts another owner's
//   page; `ReadTuple` reads a slot that leaves the page.
// - **Guards, green and kept green:** a rolled-back drop leaves the
//   relation whole across a restart.
//
// Every cell drives an `Expeditor` without `Start()`: the dispatcher runs on
// the calling thread, and a mount is `Expeditor::Open`, production's own.

#include <algorithm>
#include <thread>
#include <chrono>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <gtest/gtest.h>

#include "reclaim_census.hpp"

#include "kds/base/current_core.hpp"
#include "kds/exec/tuple_verify.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/stats/statement_stats.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/free_map.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"

namespace kds::server {
namespace {

namespace fs = std::filesystem;
using reclaim_census::AllocatedPages;
using reclaim_census::CleanShutdownCheckpoint;
using reclaim_census::CrashImage;
using reclaim_census::DescribeField;
using reclaim_census::Fill;
using reclaim_census::Mount;
using reclaim_census::PagesOf;
using reclaim_census::Settle;

bool StartsWith(const std::string& s, const std::string& prefix) {
    return s.rfind(prefix, 0) == 0;
}

struct TempDir {
    fs::path path;
    TempDir() {
        static int counter = 0;
        path = fs::temp_directory_path() /
               ("kds_bf_" + std::to_string(::getpid()) + "_" + std::to_string(counter++));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

void Ok(Expeditor& db, const std::string& sql) {
    const std::string reply = db.dispatcher().Dispatch(sql).response;
    ASSERT_FALSE(StartsWith(reply, "ERR")) << sql << " -> " << reply;
}

// Clears `id`'s allocation bit in the data file at `file`: the region's map
// page is read, its bit cleared, its checksum restamped, and written back.
void ClearMapBit(const fs::path& file, PageId id) {
    const PageId map_page = storage::FreeMapPageIdFor(id);
    alignas(8) std::array<std::byte, kPageSize> page{};
    std::fstream f(file, std::ios::binary | std::ios::in | std::ios::out);
    ASSERT_TRUE(f.good());
    f.seekg(static_cast<std::streamoff>(map_page) * kPageSize);
    f.read(reinterpret_cast<char*>(page.data()), kPageSize);
    ASSERT_TRUE(f.good());
    std::span<std::byte, kPageSize> bytes(page);
    ASSERT_TRUE(storage::ValidateFreeMapPage(bytes).ok());
    const std::uint32_t index = storage::FreeMapBitIndexOf(id);
    ASSERT_TRUE(storage::FreeMapIsAllocated(bytes, index));
    storage::FreeMapRelease(bytes, index);
    ASSERT_FALSE(storage::FreeMapIsAllocated(bytes, index));
    storage::StampPageChecksum(bytes);
    f.seekp(static_cast<std::streamoff>(map_page) * kPageSize);
    f.write(reinterpret_cast<const char*>(page.data()), kPageSize);
    ASSERT_TRUE(f.good());
}

// ---- The warm-up premise (BF-R4's `cores > 1` arm) -------------------------

// A volume whose log, from its anchor on, still names a dropped relation's
// leaf by a record that is not its creation: the relation is created and
// filled, a checkpoint moves the anchor past its `PAGE_INIT`s, more rows
// land on the same leaf, and the relation is dropped. Then the crash.
// Returns the leaf.
PageId VolumeWithADroppedLeafInItsReplayRange(const fs::path& dir) {
    PageId leaf = kInvalidPageId;
    auto opened = Mount(dir, /*cores=*/1);
    EXPECT_TRUE(opened.ok()) << opened.status().message();
    if (!opened.ok()) return leaf;
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Ok(db, "CREATE TABLE t (id int64, v varchar)");
    Fill(db.dispatcher(), "t", 3);
    leaf = static_cast<PageId>(DescribeField(db.dispatcher(), "t", "root_page_id"));
    CleanShutdownCheckpoint(db);
    Fill(db.dispatcher(), "t", 3);
    Ok(db, "DROP TABLE t");
    EXPECT_TRUE(db.wal().Flush().ok());
    TempDir crash;
    CrashImage(dir, crash.path);
    opened.value().reset();
    // The volume is the crash image, not the closed instance's files.
    fs::remove_all(dir / "wal");
    CrashImage(crash.path, dir);
    return leaf;
}

// Mounts the volume at `cores`, takes the crash image its completion
// checkpoint leaves, clears `leaf`'s bit in it, and mounts that. Answers
// whether the second mount holds `leaf` allocated again.
StatusOr<bool> MountAfterTheBitIsClearedAtTheCompletionCheckpoint(const fs::path& volume,
                                                                  PageId leaf,
                                                                  std::uint32_t cores) {
    TempDir cut;
    {
        auto first = Mount(volume, cores);
        if (!first.ok()) return first.status();
        EXPECT_TRUE(first.value()->store().IsAllocated(leaf))
            << "the first mount must still hold the dropped leaf";
        CrashImage(volume, cut.path);
    }
    ClearMapBit(cut.path / "kds.db", leaf);
    auto second = Mount(cut.path, cores);
    if (!second.ok()) return second.status();
    return second.value()->store().IsAllocated(leaf);
}

TEST(DropTableReclaimPremiseTest, AClearedBitRefusesTheNextMountUntilEveryCoreHasPublished) {
    // Repeated: the cut is deterministic - no cadence, no peer reactor - so
    // a run that disagreed with another would be a finding in itself.
    constexpr int kRuns = 5;
    for (int run = 0; run < kRuns; ++run) {
        SCOPED_TRACE("run " + std::to_string(run));
        TempDir two;
        const PageId leaf2 = VolumeWithADroppedLeafInItsReplayRange(two.path);
        ASSERT_NE(leaf2, kInvalidPageId);
        // **At cores = 2 the anchor stays where it was, so the next mount
        // replays a record that names the cleared leaf.** Before DB that
        // record was a row's, and the mount refused it naming the page; since
        // DB the leaf's first write fetch after the checkpoint logged its
        // image, so the first record naming it is a whole page, which
        // recreates the cleared id over a relation nobody names: a leak where
        // the gate is missing, the refusal no longer. Either way BF-R4's gate
        // is what keeps the reclaim from reaching a page the log can replay.
        auto at_two = MountAfterTheBitIsClearedAtTheCompletionCheckpoint(two.path, leaf2, 2);
        ASSERT_TRUE(at_two.ok()) << at_two.status().message();
        EXPECT_TRUE(at_two.value())
            << "at cores = 2 the completion checkpoint left the anchor where it was, so the "
               "next mount replays the leaf's image and holds it again";

        TempDir one;
        const PageId leaf1 = VolumeWithADroppedLeafInItsReplayRange(one.path);
        ASSERT_NE(leaf1, kInvalidPageId);
        auto at_one = MountAfterTheBitIsClearedAtTheCompletionCheckpoint(one.path, leaf1, 1);
        ASSERT_TRUE(at_one.ok())
            << "at cores = 1 the completion checkpoint moves D past the replayed log: "
            << at_one.status().message();
        EXPECT_FALSE(at_one.value()) << "at cores = 1 nothing in the replay range names the leaf";
    }
}

// ---- Red first: the leak ---------------------------------------------------

struct Dropped {
    std::uint64_t oid = 0;
    std::set<PageId> pages;
};

// One round: create, fill, drop, and a clean shutdown. Returns what the
// drop left behind.
Dropped CreateFillDrop(const fs::path& dir, const std::string& table, int rows,
                       const std::string& storage = "") {
    Dropped out;
    auto opened = Mount(dir, /*cores=*/1);
    EXPECT_TRUE(opened.ok()) << opened.status().message();
    if (!opened.ok()) return out;
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Settle(db);
    Ok(db, "CREATE TABLE " + table + " (id int64, v varchar)" + storage);
    Fill(db.dispatcher(), table, rows);
    out.oid = DescribeField(db.dispatcher(), table, "oid");
    out.pages = PagesOf(db.store(), out.oid);
    Ok(db, "DROP TABLE " + table);
    CleanShutdownCheckpoint(db);
    return out;
}

TEST(DropTableReclaimTest, ADroppedRelationsPagesAreFreeAfterTheNextMount) {
    // Red at `df741e3c`: `DROP TABLE` writes catalog rows only, and nothing
    // clears a free-map bit (DT1).
    TempDir dir;
    const Dropped dropped = CreateFillDrop(dir.path, "t", 1000);
    ASSERT_GE(dropped.pages.size(), 4u) << "the anchor, a var-heap root and two leaves at least";

    auto opened = Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Settle(db);
    for (const PageId id : dropped.pages) {
        EXPECT_FALSE(db.store().IsAllocated(id)) << "page " << id << " of the dropped relation";
    }
    EXPECT_TRUE(PagesOf(db.store(), dropped.oid).empty());
}

// FE-S3 (FE-Q2 (a), KG-246, KG-369): a dropped relation's statistics rows go
// when its pages are reclaimed, on core 0's tick. The statement store is the
// process's (KG-215), so the rows the first instance wrote are still there for
// the second's reclaim to forget.
TEST(DropTableReclaimTest, ADroppedRelationsStatementRowsGoWithItsPages) {
    stats::StatementStats::ResetForTest();
    TempDir dir;
    const Dropped dropped = CreateFillDrop(dir.path, "t", 200);
    const auto naming = [&] {
        std::size_t n = 0;
        for (const stats::StatementShape& row : stats::StatementStats::Snapshot()) {
            n += row.binding.Holds(dropped.oid) ? 1 : 0;
        }
        return n;
    };
    ASSERT_GT(naming(), 0u) << "the fill's INSERTs are rows of the relation";

    auto opened = Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Settle(db);
    ASSERT_EQ(db.reclaim_counters().pending.load(), 0u);
    EXPECT_EQ(naming(), 0u);
}

// What five create-fill-drop rounds leave allocated, read after each round's
// reclaim settled: every allocated page, the undo pages among them, and the
// pages still stamped with the round's dropped relation.
struct RoundCensus {
    std::uint32_t allocated = 0;
    std::size_t undo = 0;
    std::size_t of_dropped = 0;
};

struct FiveRounds {
    std::vector<RoundCensus> rounds;
    std::size_t round_pages = 0;  // one round's relation, before its drop
};

FiveRounds RunFiveCreateFillDropRounds(const fs::path& dir, std::uint64_t reclaim_skip_ids) {
    constexpr int kRounds = 5;
    const auto mount = [&] {
        return Mount(dir, /*cores=*/1, Expeditor::Config{}.durability,
                     Expeditor::Config{}.waystone_recording, reclaim_skip_ids);
    };
    FiveRounds out;
    for (int round = 0; round < kRounds; ++round) {
        Dropped dropped;
        {
            // `CreateFillDrop`, under this cell's `reclaim_skip_ids`.
            auto opened = mount();
            EXPECT_TRUE(opened.ok()) << opened.status().message();
            if (!opened.ok()) return out;
            Expeditor& db = *opened.value();
            CurrentCoreGuard as(0);
            Settle(db);
            Ok(db, "CREATE TABLE t (id int64, v varchar)");
            Fill(db.dispatcher(), "t", 3000);
            dropped.oid = DescribeField(db.dispatcher(), "t", "oid");
            dropped.pages = PagesOf(db.store(), dropped.oid);
            Ok(db, "DROP TABLE t");
            CleanShutdownCheckpoint(db);
        }
        if (round == 0) out.round_pages = dropped.pages.size();
        auto opened = mount();
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        if (!opened.ok()) return out;
        CurrentCoreGuard as(0);
        Settle(*opened.value());
        auto& store = opened.value()->store();
        out.rounds.push_back(RoundCensus{store.allocated_pages(), reclaim_census::UndoPages(store),
                                         PagesOf(store, dropped.oid).size()});
    }
    return out;
}

std::string Describe(const FiveRounds& five) {
    std::string out = "one round's relation holds " + std::to_string(five.round_pages) + " pages;";
    for (std::size_t r = 0; r < five.rounds.size(); ++r) {
        out += " round " + std::to_string(r + 1) + ": " + std::to_string(five.rounds[r].allocated) +
               " allocated, " + std::to_string(five.rounds[r].undo) + " undo, " +
               std::to_string(five.rounds[r].of_dropped) + " of the dropped relation;";
    }
    return out;
}

TEST(DropTableReclaimTest, FiveCreateFillDropRoundsLeaveNoPageOfADroppedRelation) {
    // Red at `df741e3c`: every round's pages stay allocated, so five rounds
    // hold five relations' worth.
    //
    // **What the volume still grows by is undo, and the bound is stated on
    // what is not undo.** A previous run's undo pages are not reclaimed at
    // mount (UP4, `txn.md` section 4.1), and BF does not reclaim them. How
    // many a run leaves is the undo purge's matter, not the drop's. The cell
    // below holds the same rounds with every purge ask running its pass.
    TempDir dir;
    const FiveRounds five =
        RunFiveCreateFillDropRounds(dir.path, Expeditor::Config{}.reclaim_skip_ids);
    RecordProperty("census", Describe(five));
    ASSERT_EQ(five.rounds.size(), 5u);
    ASSERT_GE(five.round_pages, 10u);
    for (const RoundCensus& round : five.rounds) {
        EXPECT_EQ(round.of_dropped, 0u) << Describe(five);
    }
    const RoundCensus& first = five.rounds.front();
    const RoundCensus& last = five.rounds.back();
    ASSERT_GE(last.allocated, first.allocated) << Describe(five);
    ASSERT_GE(last.undo, first.undo) << Describe(five);
    const std::size_t growth = last.allocated - first.allocated;
    const std::size_t undo_growth = last.undo - first.undo;
    ASSERT_GE(growth, undo_growth) << Describe(five);
    // What four more rounds add outside undo stays below one round's
    // relation, BF's bound on what the drop owes: the relation's ids are
    // reused round after round (0 pages at `16ae6c901`; the catalog's own
    // pages may grow by a tombstone's worth).
    EXPECT_LT(growth - undo_growth, five.round_pages) << Describe(five);
    // And the undo a round leaves is bounded by its fill, not by the rounds
    // before it: a round's share stays below one round's relation.
    EXPECT_LT(undo_growth / (five.rounds.size() - 1), five.round_pages) << Describe(five);
}

TEST(DropTableReclaimTest, FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRoundWhenEveryPurgeAskRunsItsPass) {
    // The bound BF wrote, under the purge it was written against
    // (`reclaim_skip_ids = 0`: every undo growth's ask runs a reclamation
    // pass): a run's chain plateaus by reuse, so a round leaves a few undo
    // pages and four rounds stay below one round's relation.
    TempDir dir;
    const FiveRounds five = RunFiveCreateFillDropRounds(dir.path, /*reclaim_skip_ids=*/0);
    RecordProperty("census", Describe(five));
    ASSERT_EQ(five.rounds.size(), 5u);
    ASSERT_GE(five.round_pages, 10u);
    const std::uint32_t growth = five.rounds.back().allocated - five.rounds.front().allocated;
    EXPECT_LT(growth, five.round_pages) << Describe(five);
    for (const RoundCensus& round : five.rounds) {
        EXPECT_EQ(round.of_dropped, 0u) << Describe(five);
    }
}

TEST(DropTableReclaimTest, ANewRelationLandsOnIdsADroppedRelationHeld) {
    // Red at `df741e3c`: the cursor starts at 128 after a clean restart and
    // finds no cleared bit, so a new relation goes past every dropped page.
    TempDir dir;
    const Dropped dropped = CreateFillDrop(dir.path, "t", 1000);
    ASSERT_FALSE(dropped.pages.empty());

    auto opened = Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Settle(db);
    Ok(db, "CREATE TABLE u (id int64, v varchar)");
    Fill(db.dispatcher(), "u", 1000);
    const std::set<PageId> reused = PagesOf(db.store(), DescribeField(db.dispatcher(), "u", "oid"));
    std::vector<PageId> common;
    std::set_intersection(dropped.pages.begin(), dropped.pages.end(), reused.begin(), reused.end(),
                          std::back_inserter(common));
    EXPECT_FALSE(common.empty()) << "no page of u is on an id t held";
}

// ---- BF-S3: the mount-time reclaim, its gate and its crash cuts -----------

// A relation of two tree levels with a var-heap chain - values past the
// inline width spill - beside a live relation the reclaim must not touch.
// Dropped, and the instance shut down cleanly. Returns the ledger.
struct Ledger {
    Dropped dropped;
    std::uint64_t keep_rows = 0;
};
Ledger TwoRelationsOneDropped(const fs::path& dir, bool heap = false) {
    Ledger out;
    auto opened = Mount(dir, /*cores=*/1);
    EXPECT_TRUE(opened.ok()) << opened.status().message();
    if (!opened.ok()) return out;
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Ok(db, "CREATE TABLE keep (id int64, v varchar)");
    Fill(db.dispatcher(), "keep", 500);
    out.keep_rows = 500;
    Ok(db, heap ? "CREATE TABLE t (id int64 PRIMARY KEY, n int64, v varchar) HEAP"
                : "CREATE TABLE t (id int64, n int64, v varchar)");
    for (int done = 0; done < 1500;) {
        std::string sql = "INSERT INTO t VALUES ";
        for (int k = 0; k < 100 && done < 1500; ++k, ++done) {
            if (k > 0) sql += ", ";
            sql += "(" + std::to_string(done) + ", 'row" + std::to_string(done) + "')";
        }
        Ok(db, sql);
    }
    // Past the inline width, so the values spill and the var-heap chain grows.
    const std::string spill(300, 's');
    for (int k = 0; k < 80; ++k) Ok(db, "INSERT INTO t VALUES (" + std::to_string(k) + ", '" + spill + "')");
    Ok(db, "CREATE INDEX t_n ON t (n)");
    out.dropped.oid = DescribeField(db.dispatcher(), "t", "oid");
    out.dropped.pages = PagesOf(db.store(), out.dropped.oid);
    Ok(db, "DROP TABLE t");
    CleanShutdownCheckpoint(db);
    return out;
}

// What a reclaim must leave, however a crash cut it: every page of the
// dropped relation's ledger free once a mount has driven it to the end, the
// live relation whole, and nothing refused.
void ExpectReclaimedAndWhole(Expeditor& db, const Ledger& ledger, const std::string& where) {
    Settle(db);
    EXPECT_EQ(db.reclaim_counters().pending.load(), 0u) << where;
    EXPECT_EQ(db.reclaim_counters().refused.load(), 0u) << where;
    for (const PageId id : ledger.dropped.pages) {
        // An index page carries the index's oid, so the ledger holds the
        // relation-owned pages; each must be free.
        EXPECT_FALSE(db.store().IsAllocated(id)) << where << ": page " << id << " still allocated";
    }
    EXPECT_EQ(db.dispatcher().Dispatch("SELECT COUNT(*) FROM keep").response,
              "count(*)\\n" + std::to_string(ledger.keep_rows))
        << where;
}

TEST(DropTableReclaimGateTest, AMountAtTwoCoresFreesNothingBeforeEveryCoreHasPublished) {
    // BF-R4's `cores > 1` arm, and the premise cell's other half: the
    // completion checkpoint left `D` at the mount's anchor, so the reclaim
    // must wait - and a crash in the wait must find a volume that mounts.
    TempDir dir;
    const PageId leaf = VolumeWithADroppedLeafInItsReplayRange(dir.path);
    ASSERT_NE(leaf, kInvalidPageId);
    TempDir cut;
    {
        auto opened = Mount(dir.path, /*cores=*/2);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        ASSERT_EQ(db.reclaim_counters().pending.load(), 1u);
        for (int step = 0; step < 32; ++step) ASSERT_TRUE(db.ReclaimStep().ok());
        EXPECT_TRUE(db.store().IsAllocated(leaf)) << "freed before every core published";
        EXPECT_EQ(db.reclaim_counters().pending.load(), 1u);
        EXPECT_TRUE(db.store().PersistMaps().ok());
        CrashImage(dir.path, cut.path);
    }
    auto again = Mount(cut.path, /*cores=*/2);
    EXPECT_TRUE(again.ok()) << "the crash in the wait refused the mount: "
                            << again.status().message();
}

void CutAReclaimEverywhere(bool heap) {
    // Every cut a crash can make in a reclaim - after each free, after each
    // map sync, after the tombstone's clear - taken as a crash image and
    // mounted: the next mount drives the reclaim again and it ends with every
    // page free, the live relation whole and nothing refused (BF-R7). A
    // chain - the var-heap's, a heap's data pages - is freed tail-first, so a
    // cut inside it leaves a prefix still linked from its head.
    TempDir dir;
    const Ledger ledger = TwoRelationsOneDropped(dir.path, heap);
    ASSERT_GE(ledger.dropped.pages.size(), 20u);

    // Two passes over the same volume. The first takes each image as the
    // reclaim left the device. The second also flushes the map at every free
    // first - another core's checkpoint landing the map mid-plan - which is
    // what shows a chain freed head-first with one sync at its end: its head
    // reaches the device before its tail (the review's mutation).
    // Each pass's images are mounted and removed before the next takes its
    // own: a log is copied with each, and /tmp is small.
    TempDir images;
    std::size_t taken = 0;
    TempDir again;
    fs::copy(dir.path, again.path, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    for (const bool flush_maps : {false, true}) {
        std::vector<std::pair<fs::path, std::string>> cuts;
        const fs::path volume = flush_maps ? again.path : dir.path;
        auto opened = Mount(volume, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        db.SetReclaimCutForTest([&, flush_maps, volume](const char* what) {
            if (flush_maps && std::string(what) == "after a free") {
                ASSERT_TRUE(db.store().PersistMaps().ok());
            }
            ASSERT_TRUE(db.wal().Flush().ok());
            const fs::path image = images.path / std::to_string(cuts.size());
            CrashImage(volume, image);
            cuts.emplace_back(image, std::string(flush_maps ? "map-flushed " : "") + "cut " +
                                         std::to_string(cuts.size()) + " (" + what + ")");
        });
        ExpectReclaimedAndWhole(db, ledger, "the run that cut");
        db.SetReclaimCutForTest(nullptr);
        EXPECT_GT(db.store().pages_freed(), ledger.dropped.pages.size())
            << "the index's pages, which carry the index's oid, were not freed";
        opened.value().reset();
        taken += cuts.size();
        for (const auto& [image, where] : cuts) {
            {
                auto mounted = Mount(image, /*cores=*/1);
                ASSERT_TRUE(mounted.ok())
                    << where << ": the mount refused: " << mounted.status().message();
                ExpectReclaimedAndWhole(*mounted.value(), ledger, where);
            }
            fs::remove_all(image);
        }
    }  // both passes
    ASSERT_GE(taken, 2 * ledger.dropped.pages.size());
}

TEST(DropTableReclaimCrashTest, AReclaimCutAnywhereIsFinishedByTheNextMount) {
    CutAReclaimEverywhere(/*heap=*/false);
}

TEST(DropTableReclaimCrashTest, AHeapsReclaimCutAnywhereIsFinishedByTheNextMount) {
    CutAReclaimEverywhere(/*heap=*/true);
}

TEST(DropTableReclaimCrashTest, APageReusedBeforeTheClearIsNotFreedByTheRedrive) {
    // A crash after the frees and before the tombstone's clear, with the
    // freed ids already handed to a new relation: the re-drive walks from the
    // same roots, meets pages another owner holds, and frees none of them
    // (BF-R3's owner check).
    TempDir dir;
    const Ledger ledger = TwoRelationsOneDropped(dir.path);
    TempDir image;
    std::uint64_t reuse_rows = 0;
    {
        auto opened = Mount(dir.path, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        bool taken = false;
        db.SetReclaimCutForTest([&](const char* what) {
            if (taken || std::string(what) != "before the clear") return;
            taken = true;
            Ok(db, "CREATE TABLE u (id int64, v varchar)");
            Fill(db.dispatcher(), "u", 1500);
            reuse_rows = 1500;
            ASSERT_TRUE(db.Sync().ok());
            CrashImage(dir.path, image.path);
        });
        Settle(db);
        db.SetReclaimCutForTest(nullptr);
        ASSERT_TRUE(taken);
        ASSERT_GT(db.store().pages_reused(), 0u) << "u reused no freed id; the cell proves nothing";
    }
    auto mounted = Mount(image.path, /*cores=*/1);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    Expeditor& db = *mounted.value();
    CurrentCoreGuard as(0);
    ASSERT_EQ(db.reclaim_counters().pending.load(), 1u) << "the clear was not cut";
    Settle(db);
    EXPECT_GT(db.reclaim_counters().skipped.load(), 0u)
        << "the re-drive met none of u's pages, so the owner check was not exercised";
    EXPECT_EQ(db.reclaim_counters().pending.load(), 0u);
    EXPECT_EQ(db.dispatcher().Dispatch("SELECT COUNT(*) FROM u").response,
              "count(*)\\n" + std::to_string(reuse_rows));
    for (const PageId id : PagesOf(db.store(), DescribeField(db.dispatcher(), "u", "oid"))) {
        EXPECT_TRUE(db.store().IsAllocated(id)) << "u's page " << id << " was freed by the re-drive";
    }
}

TEST(DropTableReclaimCrashTest, AChainPageReusedMidReclaimStrandsNoPageBehindIt) {
    // Another relation grows while a chain's frees wait for their map sync, and
    // the crash comes with its rows in the log. Given a page of the chain, it
    // would end the re-drive's walk there, and the freed pages behind it would
    // stay allocated with no root (`FreePageWithheld`).
    TempDir dir;
    const Ledger ledger = TwoRelationsOneDropped(dir.path);
    TempDir image;
    bool taken = false;
    {
        auto opened = Mount(dir.path, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        std::vector<PageId> chain;
        for (const PageId id : ledger.dropped.pages) {
            auto page = db.store().GetForRead(id);
            ASSERT_TRUE(page.ok()) << page.status().message();
            if (storage::RawPageType(page.value().bytes()) ==
                static_cast<std::uint8_t>(PageType::kVarHeap)) {
                chain.push_back(id);
            }
        }
        ASSERT_GE(chain.size(), 3u);
        db.SetReclaimCutForTest([&](const char* what) {
            if (taken || std::string(what) != "after a free") return;
            if (std::ranges::count_if(chain, [&](PageId id) {
                    return db.store().IsAllocated(id);
                }) != 1) {
                return;
            }
            taken = true;
            Ok(db, "CREATE TABLE u (id int64, v varchar)");
            // u takes the lowest listed id each time it grows, and stops at the
            // first page of the chain it is given: none, while they are withheld.
            const std::uint64_t u = DescribeField(db.dispatcher(), "u", "oid");
            const auto holds_one = [&] {
                const auto held = PagesOf(db.store(), u);
                return std::ranges::any_of(chain, [&](PageId id) { return held.contains(id); });
            };
            for (int round = 0; round < 80 && !holds_one(); ++round) {
                Fill(db.dispatcher(), "u", 50);
            }
            ASSERT_TRUE(db.wal().Flush().ok());
            CrashImage(dir.path, image.path);
        });
        Settle(db);
        db.SetReclaimCutForTest(nullptr);
        ASSERT_TRUE(taken);
    }
    auto mounted = Mount(image.path, /*cores=*/1);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    Expeditor& db = *mounted.value();
    CurrentCoreGuard as(0);
    Settle(db);
    EXPECT_EQ(db.reclaim_counters().pending.load(), 0u);
    EXPECT_TRUE(PagesOf(db.store(), ledger.dropped.oid).empty())
        << "a page of the dropped chain is allocated and no root reaches it";
}

TEST(DropTableReclaimCrashTest, ARelaxedDropCrashedBeforeItsCommitIsDurableFreesNothing) {
    // BF-R1: under relaxed durability the drop's commit is acknowledged before
    // it is on the device. A crash there makes it a loser: the retype's undo
    // restores the tombstone word to 0 with the row, and nothing is owed.
    TempDir dir;
    std::set<PageId> pages;
    TempDir image;
    {
        Expeditor::Config config;
        config.buffer_pool_frames = 4096;  // required (BE-R3)
        config.data_file = (dir.path / "kds.db").string();
        config.wal_dir = (dir.path / "wal").string();
        config.log_file = {};
        config.cores = 1;
        config.debug_text_port = 0;
        config.checkpoint_interval_ns = 0;
        config.wal_drain_interval_ns = 0;
        config.durability = wal::DurabilityClass::kRelaxed;
        auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v varchar)");
        Fill(db.dispatcher(), "t", 1000);
        pages = PagesOf(db.store(), DescribeField(db.dispatcher(), "t", "oid"));
        ASSERT_TRUE(db.Sync().ok());
        // The drop's records reach the log file, and its commit - relaxed,
        // so acknowledged before it is written - does not.
        Ok(db, "BEGIN");
        Ok(db, "DROP TABLE t");
        ASSERT_TRUE(db.wal().Flush().ok());
        Ok(db, "COMMIT");
        // The crash: what the device holds, the drop's commit not among it.
        CrashImage(dir.path, image.path);
    }
    auto mounted = Mount(image.path, /*cores=*/1);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    Expeditor& db = *mounted.value();
    CurrentCoreGuard as(0);
    EXPECT_GE(db.recovery().losers, 1u) << "the drop never reached the log; the cell tests nothing";
    EXPECT_EQ(db.reclaim_counters().pending.load(), 0u);
    Settle(db);
    EXPECT_EQ(db.dispatcher().Dispatch("SELECT COUNT(*) FROM t").response, "count(*)\\n1000");
    for (const PageId id : pages) EXPECT_TRUE(db.store().IsAllocated(id)) << "page " << id;
}

// ---- BF-S4: a mount-found reclaim at two cores, while serving --------------

// Two loopback ports nobody holds: the KWP port and the debug text port
// `STOP` is reachable on (`protocol.md` §12).
std::pair<std::uint16_t, std::uint16_t> TwoFreePorts() {
    std::uint16_t out[2] = {0, 0};
    int fds[2] = {-1, -1};
    for (int i = 0; i < 2; ++i) {
        fds[i] = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fds[i] < 0) break;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (::bind(fds[i], reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) break;
        socklen_t len = sizeof(addr);
        if (::getsockname(fds[i], reinterpret_cast<sockaddr*>(&addr), &len) != 0) break;
        out[i] = ntohs(addr.sin_port);
    }
    for (const int fd : fds) {
        if (fd >= 0) ::close(fd);
    }
    return {out[0], out[1]};
}

int ConnectLoopback(std::uint16_t port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) return fd;
    ::close(fd);
    return -1;
}

std::string SendLine(int fd, const std::string& line) {
    const std::string out = line + "\n";
    if (::write(fd, out.data(), out.size()) < 0) return "ERR write failed";
    std::string response;
    char buf[512];
    while (response.find('\n') == std::string::npos) {
        const ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n <= 0) break;
        response.append(buf, static_cast<std::size_t>(n));
    }
    if (!response.empty() && response.back() == '\n') response.pop_back();
    return response;
}

TEST(DropTableReclaimServingTest, ATwoCoreMountReclaimsOnceEveryCoreHasCheckpointedWhileServing) {
    // BF-R12's rig cell: the tombstone a two-core mount found is freed on
    // core 0's tick once every core's cadence checkpoint has moved `D` past
    // the mount (BF-R4's `cores > 1` arm), while a client writes another
    // relation through the text port the whole time.
    TempDir dir;
    const Dropped dropped = CreateFillDrop(dir.path, "t", 1000);
    ASSERT_FALSE(dropped.pages.empty());
    {
        auto opened = Mount(dir.path, /*cores=*/1);  // a live relation to serve
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        CurrentCoreGuard as(0);
        Ok(*opened.value(), "CREATE TABLE live (id int64, v varchar)");
        CleanShutdownCheckpoint(*opened.value());
    }

    Expeditor::Config config;
    config.buffer_pool_frames = 4096;  // required (BE-R3)
    config.data_file = (dir.path / "kds.db").string();
    config.wal_dir = (dir.path / "wal").string();
    config.log_file = {};
    config.cores = 2;
    config.checkpoint_interval_ns = 100'000'000;  // 100 ms: the warm-up ends quickly
    const auto [port, text_port] = TwoFreePorts();
    ASSERT_NE(port, 0);
    ASSERT_NE(text_port, 0);
    config.port = port;
    config.debug_text_port = text_port;
    auto opened = Expeditor::Open(config, /*now_unix_seconds=*/1000);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    EXPECT_EQ(db.reclaim_counters().pending.load(), 1u);
    ASSERT_TRUE(db.Start().ok());
    const int client = ConnectLoopback(text_port);
    ASSERT_GE(client, 0);
    Status ran = Status::OK();
    std::thread reactor([&] { ran = db.RunUntilStopped(); });

    int written = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (db.reclaim_counters().pending.load() != 0 &&
           std::chrono::steady_clock::now() < deadline) {
        const std::string reply = SendLine(client, "INSERT INTO live VALUES ('w')");
        EXPECT_FALSE(StartsWith(reply, "ERR")) << reply;
        ++written;
    }
    EXPECT_EQ(db.reclaim_counters().pending.load(), 0u) << "the reclaim never ran";
    EXPECT_EQ(db.reclaim_counters().refused.load(), 0u);
    const std::string counted = SendLine(client, "SELECT COUNT(*) FROM live");
    EXPECT_EQ(counted, "count(*)\\n" + std::to_string(written));
    (void)SendLine(client, "STOP");
    ::close(client);
    reactor.join();
    EXPECT_TRUE(ran.ok()) << ran.message();
    opened.value().reset();

    auto again = Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(again.ok()) << again.status().message();
    CurrentCoreGuard as(0);
    // **Freed, or somebody else's since.** A freed id returns through the
    // store's free list ahead of the cursor (`page.md` §5), and `live` is
    // still being written when the reclaim ends, so its next leaf, internal
    // node or undo page may take one. What a dropped page may not be is the
    // dropped relation's still.
    for (const PageId id : dropped.pages) {
        if (!again.value()->store().IsAllocated(id)) continue;
        auto bytes = again.value()->store().GetForRead(id);
        ASSERT_TRUE(bytes.ok()) << "page " << id << ": " << bytes.status().message();
        EXPECT_NE(storage::GetOwnerOid(bytes.value().bytes()), dropped.oid)
            << "page " << id << " is allocated and still the dropped relation's";
    }
    EXPECT_EQ(again.value()->dispatcher().Dispatch("SELECT COUNT(*) FROM live").response,
              "count(*)\\n" + std::to_string(written));
}

// ---- Red first: the defence checks (BF-R10) --------------------------------

// A leaf of relation `owner` holding one row whose Keystone id is `tuple_key`.
PageId LeafHolding(storage::InMemoryPageStore& store, std::uint64_t owner, std::uint64_t tuple_key) {
    auto created = store.CreateNew();
    EXPECT_TRUE(created.ok());
    auto view = heap::PageView::CreateEmptyAs(created.value().second.bytes(), /*min_key=*/1,
                                              PageType::kBtreeLeaf, owner);
    EXPECT_TRUE(view.ok());
    std::array<std::byte, 16> payload{};
    const std::uint64_t word = Keystone::Encode(tuple_key, 0, 0).value();
    std::memcpy(payload.data(), &word, sizeof(word));
    EXPECT_TRUE(view.value().InsertTuple(payload, /*trx_id=*/1).ok());
    return created.value().first;
}

// `VerifyTupleAt` for a location remembered for relation `owner`. The
// verifier takes no owner at `df741e3c`; BF-R10 adds it, and passing
// `owner` through is the one line BF-S3 changes here.
exec::VerifiedTuple VerifyFor(storage::PageStore& store, PageId page, std::uint64_t tuple_key,
                              std::uint64_t owner) {
    return exec::VerifyTupleAt(store, page, /*slot=*/0, tuple_key, /*recorded_epoch=*/0, owner);
}

TEST(DropTableReclaimDefenceTest, TheVerifierMissesOnAnotherOwnersPage) {
    // Red at `df741e3c`: `VerifyTupleAt` checks the epoch and the Keystone
    // id, never the owner (`tuple_verify.hpp`). Keystone ids collide across
    // relations by design, so a location remembered for relation 88 that
    // names a page now owned by relation 77 - a reused id - validates
    // whenever 77's row there carries the tuple key 88's entry expects.
    storage::InMemoryPageStore store{kFirstUserPageId};
    const PageId page = LeafHolding(store, /*owner=*/77, /*tuple_key=*/5);
    EXPECT_TRUE(VerifyFor(store, page, /*tuple_key=*/5, /*owner=*/77).ok())
        << "the owner's own location must still verify";
    EXPECT_FALSE(VerifyFor(store, page, /*tuple_key=*/5, /*owner=*/88).ok())
        << "a location remembered for relation 88 validated on 77's page";
}

TEST(DropTableReclaimDefenceTest, ReadTupleRefusesASlotThatLeavesThePage) {
    // Red at `df741e3c`: `ReadTuple` bounds the slot index and nothing else,
    // so a slot whose offset and length leave the page is read past it. On a
    // reused id a stale location can name such a slot. The page sits at the
    // front of a buffer twice its size, so today's read past it stays inside
    // memory the cell owns.
    alignas(8) std::array<std::byte, 2 * kPageSize> buffer{};
    std::span<std::byte, kPageSize> bytes(buffer.data(), kPageSize);
    auto view = heap::PageView::CreateEmptyAs(bytes, /*min_key=*/1, PageType::kBtreeLeaf, 77);
    ASSERT_TRUE(view.ok());
    std::array<std::byte, 16> payload{};
    ASSERT_TRUE(view.value().InsertTuple(payload, /*trx_id=*/1).ok());
    // The page's one directory entry ends at `lower`; its offset word is the
    // entry's first two bytes and names the one tuple, at `upper`.
    const std::size_t entry = view.value().lower() - heap::kSlotOnDiskSize;
    std::uint16_t was = 0;
    std::memcpy(&was, bytes.data() + entry + heap::kSlotOffsetOffset, sizeof(was));
    ASSERT_EQ(was, view.value().upper()) << "not slot 0's offset word";
    const std::uint16_t past = static_cast<std::uint16_t>(kPageSize - 8);
    std::memcpy(bytes.data() + entry + heap::kSlotOffsetOffset, &past, sizeof(past));

    auto tuple = view.value().ReadTuple(0);
    EXPECT_FALSE(tuple.ok()) << "a slot at offset " << past << " was read past the page";
    if (!tuple.ok()) EXPECT_EQ(tuple.status().code(), StatusCode::kCorruption);
}

// ---- Guards: green at `df741e3c`, kept green -------------------------------

TEST(DropTableReclaimGuardTest, ARolledBackDropLeavesTheRelationWholeAcrossARestart) {
    TempDir dir;
    std::set<PageId> pages;
    std::uint64_t oid = 0;
    {
        auto opened = Mount(dir.path, /*cores=*/1);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        Ok(db, "CREATE TABLE t (id int64, v varchar)");
        Fill(db.dispatcher(), "t", 1000);
        oid = DescribeField(db.dispatcher(), "t", "oid");
        pages = PagesOf(db.store(), oid);
        Ok(db, "BEGIN");
        Ok(db, "DROP TABLE t");
        Ok(db, "ROLLBACK");
        CleanShutdownCheckpoint(db);
    }
    auto opened = Mount(dir.path, /*cores=*/1);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    Expeditor& db = *opened.value();
    CurrentCoreGuard as(0);
    Settle(db);
    EXPECT_EQ(PagesOf(db.store(), oid), pages);
    EXPECT_EQ(db.dispatcher().Dispatch("SELECT COUNT(*) FROM t").response, "count(*)\\n1000");
}

}  // namespace
}  // namespace kds::server
