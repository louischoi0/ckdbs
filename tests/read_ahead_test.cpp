// **Pages a step already names, asked for ahead of it** (IO-AF-001-S2,
// `instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`,
// `docs/spec/page.md` §12.1): the window over an index step's rows.
//
// - R1 `[quiet-wrong]`: every reply is the one without the window, over a
//   btree and a heap, every step that resolves collected rows, and a device
//   where half the pages asked are not there in time.
// - R2: a page id that no longer means anything starts a read or nothing.
// - R5, and H4's premise: a step whose pages the pool holds names nothing.
// - R7: a `LIMIT` and a statement ended at a row leave at most a window behind.
// - S3: a key set asks before its statement parks, so it parks less often; a
//   write's key loops ask between two rows, across their pauses, and write the
//   same rows.
// - The naming descent reads no page and names the leaf a descent reaches.

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "frame_budget_override.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/file_page_device.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/miss_refusal.hpp"
#include "sim/instance.hpp"

namespace kds::sim {
namespace {

constexpr int kRows = 1200;
constexpr int kGroups = 40;  // 30 rows a value of `grp`, scattered by the key
constexpr std::uint32_t kWindow = 4;

class ReadAheadTest : public ::testing::Test {
protected:
    const WithoutFrameBudgetOverride exact_capacity_;  // residency is the subject

    // `served`: a refused `SELECT` is run again after its page and a write pauses
    // at its slices, as a server's do.
    static std::unique_ptr<SimInstance> Make(std::uint32_t window, std::size_t frames = 256,
                                             bool served = false) {
        SimInstance::Options options;
        options.read_off_reactor = served;
        options.lock_table = served;
        options.buffer_pool_frames = frames;
        options.read_ahead_pages = window;
        auto made = SimInstance::Create(options);
        EXPECT_TRUE(made.ok()) << made.status().message();
        return made.ok() ? std::move(made.value()) : nullptr;
    }

    static void Must(SimInstance& db, const std::string& sql) {
        const std::string reply = db.Execute(sql);
        ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << sql << " -> " << reply;
    }

    // About four rows a page: `t` a btree, `h` a heap, `o` a join's outer.
    static void Load(SimInstance& db) {
        for (const std::string t : {"t", "h"}) {
            Must(db, "CREATE TABLE " + t + " (id int64 PRIMARY KEY, grp int64, run int64, " +
                         "name varchar(2000)) " + (t == "t" ? "BTREE" : "HEAP"));
            Must(db, "CREATE INDEX " + t + "_grp ON " + t + " (grp)");
            Must(db, "CREATE INDEX " + t + "_run ON " + t + " (run)");
            ASSERT_TRUE(db.RunCheckpoint().ok());
            const std::string wide(1900, 'x');
            for (int at = 1; at <= kRows;) {
                std::string sql = "INSERT INTO " + t + " VALUES ";
                for (int n = 0; n < 40 && at <= kRows; ++n, ++at) {
                    sql += (n != 0 ? ", (" : "(") + std::to_string(at) + ", " +
                           std::to_string(at % kGroups) + ", " + std::to_string(at / 50) + ", '" +
                           wide + std::to_string(at) + "')";
                }
                Must(db, sql);
                ASSERT_TRUE(db.RunCheckpoint().ok());
            }
            // Versions and tombstones among the rows a step resolves.
            Must(db, "UPDATE " + t + " SET grp = 7 WHERE id = 408");
            Must(db, "DELETE FROM " + t + " WHERE id = 487");
            ASSERT_TRUE(db.RunCheckpoint().ok());
        }
        Must(db, "CREATE TABLE o (id int64 PRIMARY KEY, grp int64)");
        Must(db, "INSERT INTO o VALUES (1, 3), (2, 7), (3, 11)");
        ASSERT_TRUE(db.RunCheckpoint().ok());
    }

    static std::uint64_t Asked(SimInstance& db) { return db.store().pool_counters().ahead_asked; }

    static std::vector<std::string> Reads(const std::string& t) {
        const std::string from = "SELECT id, grp, name FROM " + t + " WHERE ";
        return {
            from + "grp = 7",
            from + "grp = 8",
            from + "run = 9",
            from + "grp IN (7, 12, 33)",
            from + "grp >= 5 AND grp <= 9",
            from + "grp = 7 OR run = 3",
            from + "grp = 21 LIMIT 3",
            from + "grp = 21 AND id > 600 LIMIT 5",
            from + "grp = 7 ORDER BY id DESC LIMIT 6",
            from + "grp = 7 OR run = 3 ORDER BY id DESC",
            "SELECT COUNT(id), SUM(run) FROM " + t + " WHERE grp = 19",
            "SELECT o.id, i.id, i.run FROM o JOIN " + t + " AS i ON i.grp = o.grp",
            "SELECT id FROM o WHERE EXISTS (SELECT id FROM " + t +
                " AS i WHERE i.grp = o.grp AND i.run = 20)",
            from + KeyList(9),
            from + KeyList(60) + " AND grp < 30 ORDER BY id DESC",
            from + KeyList(60) + " LIMIT 7",
            "SELECT o.id, i.id, i.run FROM " + t + " AS i JOIN o ON o.grp = i.grp WHERE i." +
                KeyList(60),
            "SELECT o.id, i.id FROM o JOIN " + t + " AS i ON i.run = o.grp WHERE i." + KeyList(60),
        };
    }

    // `n` keys scattered over the relation, some of them twice, one deleted
    // (487) and one past the last row, in no order.
    static std::string KeyList(int n) {
        std::string list = "id IN (487, 5000";
        for (int k = 0; k < n; ++k) list += ", " + std::to_string(1 + k * 611 % kRows);
        return list + ", 612, 1)";
    }

    // Everything the two relations hold, by a walk.
    static std::string Contents(SimInstance& db) {
        std::string all;
        for (const std::string t : {"t", "h"}) {
            const std::string rows =
                db.Execute("SELECT id, grp, run, name FROM " + t + " ORDER BY id LIMIT 5000");
            EXPECT_GT(rows.size(), std::size_t{kRows} * 1000) << rows.substr(0, 200);
            all += rows;
        }
        return all;
    }
};

TEST_F(ReadAheadTest, NoReplyDependsOnAPageAskedAhead) {
    auto off = Make(0);
    auto on = Make(kWindow, 256, /*served=*/true);  // a key set's head is refused
    ASSERT_NE(off, nullptr);
    ASSERT_NE(on, nullptr);
    Load(*off);
    Load(*on);
    on->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
    for (const std::string t : {"t", "h"}) {
        const std::uint64_t before = Asked(*on);
        for (int pass = 0; pass < 2; ++pass) {
            for (const std::string& sql : Reads(t)) {
                EXPECT_EQ(on->Execute(sql), off->Execute(sql)) << sql;
                EXPECT_FALSE(storage::MissRefusalNoted()) << sql;
            }
        }
        EXPECT_GT(Asked(*on), before + 50) << t << ": the window hardly opened";
    }
    EXPECT_EQ(Asked(*off), 0u);
    EXPECT_TRUE(off->page_device().started_reads().empty());
}

TEST_F(ReadAheadTest, AKeySetAsksBeforeItsStatementParks) {
    // A top-level key set is refused at its first cold page and run again after
    // it. The refused run asks for the other five leaves before it leaves and the
    // run after the park asks for them again; every second page asked arrives, so
    // the two together bring all five. With either's asks gone it parks again.
    constexpr std::uint32_t kWide = 8;
    const std::string sql = "SELECT id, name FROM t WHERE " + KeyList(4);  // 6 leaves
    std::array<std::uint64_t, 2> refused{};
    std::array<std::string, 2> replies;
    for (const std::uint32_t window : {0u, kWide}) {
        auto db = Make(window, 256, /*served=*/true);
        ASSERT_NE(db, nullptr);
        Load(*db);
        db->Crash();
        ASSERT_TRUE(db->Reboot().ok());
        Must(*db, "SELECT id FROM t WHERE id = 300");  // the inner pages, and its own leaf
        const std::uint64_t before = db->page_device().would_wait_answers();
        const std::uint64_t asked = Asked(*db);
        replies[window != 0] = db->Execute(sql);
        refused[window != 0] = db->page_device().would_wait_answers() - before;
        EXPECT_FALSE(storage::MissRefusalNoted());
        if (window == 0) {
            EXPECT_EQ(Asked(*db), 0u);
            continue;
        }
        EXPECT_EQ(Asked(*db) - asked, 10u);
        // By `ANALYZE`, whose run is not refused: the window opens at a read
        // that waited, and its step says what it asked.
        db->Crash();
        ASSERT_TRUE(db->Reboot().ok());
        const std::string reply = db->Execute("ANALYZE " + sql);
        EXPECT_NE(reply.find(" ahead_asked="), std::string::npos) << reply;
    }
    EXPECT_EQ(replies[0], replies[1]);
    EXPECT_EQ(refused[0], 6u);
    EXPECT_EQ(refused[1], 1u);
}

TEST_F(ReadAheadTest, AWriteAsksBetweenItsRowsAndWritesTheSame) {
    auto off = Make(0, 1024, /*served=*/true);
    auto on = Make(kWindow, 1024, /*served=*/true);
    ASSERT_NE(off, nullptr);
    ASSERT_NE(on, nullptr);
    for (SimInstance* db : {off.get(), on.get()}) {
        Load(*db);
        db->Crash();  // every page cold
        ASSERT_TRUE(db->Reboot().ok());
    }
    for (const std::string t : {"t", "h"}) {
        const std::uint64_t before = Asked(*on);
        for (const std::string& sql : {
                 "UPDATE " + t + " SET run = run + 1000 WHERE grp = 21",
                 "UPDATE " + t + " SET grp = grp + 1 WHERE grp IN (7, 8, 30)",  // moves its key
                 "UPDATE " + t + " SET run = 1 WHERE " + KeyList(60),
                 "UPDATE " + t + " SET run = 2 WHERE grp = 11 OR grp = 12",
                 // 270 rows: past a slice's 64 descents, so it pauses and goes on.
                 "UPDATE " + t + " SET run = run + 1 WHERE grp >= 20 AND grp <= 28",
                 "DELETE FROM " + t + " WHERE grp = 33",
                 "DELETE FROM " + t + " WHERE " + KeyList(9),
             }) {
            const std::string reply = off->Execute(sql);
            EXPECT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
            EXPECT_EQ(on->Execute(sql), reply) << sql;
            EXPECT_FALSE(storage::MissRefusalNoted()) << sql;
            ASSERT_TRUE(on->RunCheckpoint().ok());
            ASSERT_TRUE(off->RunCheckpoint().ok());
        }
        // A heap's rows are named to no window by a write or a key set: their
        // pages are the Keystone index's to say.
        if (t == "t") {
            EXPECT_GT(Asked(*on), before + 150) << "the window hardly opened";
        } else {
            EXPECT_EQ(Asked(*on), before);
        }
    }
    EXPECT_EQ(Asked(*off), 0u);
    EXPECT_EQ(Contents(*on), Contents(*off));
}

TEST_F(ReadAheadTest, ALockingReadAsksAndAnswersTheSame) {
    const std::string from = "SELECT id, grp, run FROM t WHERE ";
    for (const std::string& where : {std::string("grp = 21"), KeyList(60)}) {
        std::array<std::string, 2> replies;
        for (const std::uint32_t window : {0u, kWindow}) {
            auto db = Make(window, 1024, /*served=*/true);
            ASSERT_NE(db, nullptr);
            Load(*db);
            db->Crash();
            ASSERT_TRUE(db->Reboot().ok());
            Must(*db, "BEGIN");
            const std::uint64_t before = Asked(*db);
            replies[window != 0] = db->Execute(from + where + " FOR UPDATE");
            Must(*db, "COMMIT");
            EXPECT_FALSE(storage::MissRefusalNoted());
            if (window == 0) {
                EXPECT_EQ(Asked(*db), 0u);
            } else {
                EXPECT_GE(Asked(*db) - before, 20u) << where;
            }
        }
        EXPECT_NE(replies[0].rfind("ERR", 0), 0u) << replies[0];
        EXPECT_EQ(replies[0], replies[1]) << where;
    }
}

TEST_F(ReadAheadTest, AWritesWindowGoesOnAcrossAPauseAndIsCountedWhole) {
    // Wide, so that a window a pause shut would cost each slice half its rows.
    auto db = Make(32, 1024, /*served=*/true);
    ASSERT_NE(db, nullptr);
    Load(*db);
    db->Crash();
    ASSERT_TRUE(db->Reboot().ok());
    const std::uint64_t pauses = db->dispatcher().write_walk_pauses();
    const std::uint64_t before = Asked(*db);
    const std::uint64_t waited = db->page_device().would_wait_answers();
    const std::string reply =
        db->Execute("ANALYZE UPDATE t SET name = 'z' WHERE grp >= 20 AND grp <= 28");
    EXPECT_GE(db->dispatcher().write_walk_pauses() - pauses, 3u);
    EXPECT_GT(Asked(*db), before + 100);
    // 109 leaves: 29 waits, and 46 where each resume starts with its window shut.
    EXPECT_LE(db->page_device().would_wait_answers() - waited, 37u);
    EXPECT_NE(reply.find(" ahead_asked=" + std::to_string(Asked(*db) - before) + " "),
              std::string::npos)
        << reply;
}

TEST_F(ReadAheadTest, AWriteRefusedAtARowLeavesAtMostAWindowBehind) {
    auto db = Make(kWindow);
    ASSERT_NE(db, nullptr);
    Load(*db);
    // Runs 0 to 4 may become 100 and no later one: the seventh row, of run 5, refuses.
    std::string edges, states = "100";
    for (int run = 0; run <= 24; ++run) {
        edges += (run != 0 ? ", " : "") + std::to_string(run) + " => " +
                 std::to_string(run < 5 ? 100 : run + 1);
        states += ", " + std::to_string(run);
    }
    Must(*db, "CREATE TRANSITION runs ON t(run) ON INSERT (" + states +
                  ") ON UPDATE (" + edges + ")");
    db->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kAlways);
    const std::uint64_t before = Asked(*db);
    const std::string reply = db->Execute("UPDATE t SET run = 100 WHERE grp = 21");
    EXPECT_NE(reply.find("TRANSITION_VIOLATION"), std::string::npos) << reply;
    EXPECT_GT(Asked(*db), before);
    // Rows 2 to 10, asked for behind the six that were written.
    EXPECT_LE(Asked(*db) - before, 5 + kWindow);
}

TEST_F(ReadAheadTest, AStepAsksEachColdPageOnceAndStaysAWindowAhead) {
    auto db = Make(kWindow);
    ASSERT_NE(db, nullptr);
    Load(*db);
    db->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
    for (const std::string t : {"t", "h"}) {
        Must(*db, "SELECT COUNT(id) FROM " + std::string(t == "t" ? "h" : "t") + " WHERE run >= 0");
        const std::size_t from = db->page_device().started_reads().size();
        const std::string reply = db->Execute("ANALYZE SELECT id FROM " + t + " WHERE grp = 21");
        std::vector<PageId> asked = db->page_device().started_reads();
        asked.erase(asked.begin(), asked.begin() + static_cast<std::ptrdiff_t>(from));
        // 30 rows on 30 pages: the first is read alone, the rest asked for.
        EXPECT_GE(asked.size(), 20u) << reply;
        EXPECT_LE(asked.size(), 32u) << reply;
        EXPECT_EQ(std::set<PageId>(asked.begin(), asked.end()).size(), asked.size());
        EXPECT_NE(reply.find("ahead_asked=" + std::to_string(asked.size())), std::string::npos)
            << reply;
    }
}

TEST_F(ReadAheadTest, AColdInnerPageHidesNoLeafBelowIt) {
    // One row a leaf, so 1,500 leaves are under three inner pages or more, and a
    // mount leaves every one cold. An inner page named is asked for and its rows
    // wait for it; were they passed over, each would be read alone.
    auto db = Make(kWindow);
    ASSERT_NE(db, nullptr);
    Must(*db, "CREATE TABLE w (id int64 PRIMARY KEY, grp int64, a char(2500), b char(2500)) BTREE");
    Must(*db, "CREATE INDEX w_grp ON w (grp)");
    for (int at = 1; at <= 1500;) {
        std::string sql = "INSERT INTO w VALUES ";
        for (int n = 0; n < 50; ++n, ++at) {
            sql += (n != 0 ? ", (" : "(") + std::to_string(at) + ", " + std::to_string(at % 25) +
                   ", 'a', 'b')";
        }
        Must(*db, sql);
        ASSERT_TRUE(db->RunCheckpoint().ok());
    }
    db->Crash();
    ASSERT_TRUE(db->Reboot().ok());
    db->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kUntilWarmed);
    const std::uint64_t before = Asked(*db);
    Must(*db, "SELECT id FROM w WHERE grp = 11");  // 60 rows on 60 leaves
    EXPECT_GE(Asked(*db) - before, 50u);
    EXPECT_LE(Asked(*db) - before, 64u);
    std::size_t inner = 0;
    for (const PageId page : db->page_device().started_reads()) {
        std::array<std::byte, kPageSize> bytes;
        ASSERT_TRUE(db->page_device().ReadPage(page, bytes).ok());
        inner += bytes[storage::kPageTypeOffset] == static_cast<std::byte>(PageType::kBtreeInternal);
    }
    EXPECT_GE(inner, 1u) << "every inner page was held: the wait at one was not met";
}

TEST_F(ReadAheadTest, AStepWhosePagesAreHeldNamesNone) {
    auto db = Make(kWindow, /*frames=*/4096);
    ASSERT_NE(db, nullptr);
    Load(*db);
    // Every page a fetch might miss would wait, and none misses.
    db->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kAlways);
    for (const std::string t : {"t", "h"}) {
        const std::string reply = db->Execute("ANALYZE SELECT id FROM " + t + " WHERE grp = 21");
        EXPECT_EQ(reply.find("ahead_"), std::string::npos) << reply;
    }
    EXPECT_EQ(Asked(*db), 0u);
}

TEST_F(ReadAheadTest, APageTheCacheAnswersOpensNoWindow) {
    auto db = Make(kWindow);  // the pool misses; `kNever` never waits
    ASSERT_NE(db, nullptr);
    Load(*db);
    const std::uint64_t misses = db->store().pool_counters().misses;
    Must(*db, "SELECT id FROM t WHERE grp = 21");
    EXPECT_GT(db->store().pool_counters().misses, misses + 10);
    EXPECT_EQ(Asked(*db), 0u);
}

TEST_F(ReadAheadTest, OnlyARowWithAnotherBehindItIsReadWithoutWaitingFirst) {
    auto db = Make(kWindow);
    ASSERT_NE(db, nullptr);
    Load(*db);
    db->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kAlways);
    for (const std::string t : {"t", "h"}) {
        const std::uint64_t answers = db->page_device().would_wait_answers();
        const std::uint64_t misses = db->store().pool_counters().misses;
        // By the key, by an index that names one row, by a write that finds one by it,
        // by a walk.
        Must(*db, "SELECT name FROM " + t + " WHERE id = 300");
        Must(*db, "SELECT name FROM " + t + " WHERE run = 24");
        Must(*db, "UPDATE " + t + " SET run = 30 WHERE id = 700");
        // The other relation walked: this one's pages leave the pool.
        const std::string other = t == "t" ? "h" : "t";
        Must(*db, "SELECT COUNT(id) FROM " + other + " WHERE name = 'x'");
        const std::uint64_t cold = db->page_device().would_wait_answers();
        const std::uint64_t held = db->store().pool_counters().misses;
        Must(*db, "UPDATE " + t + " SET run = 31 WHERE run = 24");
        EXPECT_GT(db->store().pool_counters().misses, held) << t << ": the row was held";
        EXPECT_EQ(db->page_device().would_wait_answers(), cold) << t;
        // A key set's pages held, a deeper step's cold: the set's watch is over by then.
        Must(*db, "SELECT COUNT(id) FROM " + other + " WHERE name = 'x'");
        Must(*db, "SELECT grp FROM o WHERE id = 2");
        const std::uint64_t before = db->store().pool_counters().misses;
        Must(*db, "SELECT o.id, i.id FROM o JOIN " + t + " AS i ON i.id = o.grp WHERE o.id IN (1, 2, 3)");
        EXPECT_GT(db->store().pool_counters().misses, before) << t;
        EXPECT_EQ(db->page_device().would_wait_answers(), cold) << t;
        Must(*db, "INSERT INTO " + t + " VALUES (1300, 50, 50, 'x')");
        Must(*db, "SELECT COUNT(id) FROM " + t + " WHERE name = 'x'");
        EXPECT_GT(db->store().pool_counters().misses, misses + 100) << t;
        EXPECT_EQ(db->page_device().would_wait_answers(), answers) << t;
        Must(*db, "SELECT name FROM " + t + " WHERE grp = 21");
        EXPECT_GT(db->page_device().would_wait_answers(), answers) << t;
    }
}

TEST_F(ReadAheadTest, AStatementThatStopsLeavesAtMostAWindowBehind) {
    auto db = Make(kWindow);
    ASSERT_NE(db, nullptr);
    Load(*db);
    db->page_device().SetNoWait(storage::MemoryPageDevice::NoWait::kAlways);
    for (const std::string t : {"t", "h"}) {
        // Two values keep the collection, so the `LIMIT` ends a step that holds
        // all 60 keys. The row that ends it is on a page of its own and asks
        // for none: the first row's window is all there is.
        std::uint64_t before = Asked(*db);
        Must(*db, "SELECT id FROM " + t + " WHERE grp IN (21, 31) LIMIT 2");
        EXPECT_LE(Asked(*db) - before, kWindow) << t;

        // Ended at its sixth row, as a cancel or a quota ends it.
        int rows = 0;
        db->dispatcher().SetSelectRowEmittedForTest([&](std::uint64_t) {
            return ++rows == 6 ? Status::Cancelled("the cell's") : Status::OK();
        });
        before = Asked(*db);
        const std::string reply = db->Execute("SELECT id FROM " + t + " WHERE grp IN (24, 25)");
        db->dispatcher().SetSelectRowEmittedForTest({});
        EXPECT_NE(reply.find("the cell's"), std::string::npos) << reply;
        EXPECT_GT(Asked(*db), before) << t;
        EXPECT_LE(Asked(*db) - before, 6 + kWindow) << t;
    }
}

TEST_F(ReadAheadTest, APageIdThatMeansNothingIsHarmless) {
    auto db = Make(kWindow);
    ASSERT_NE(db, nullptr);
    Load(*db);
    storage::DevicePageStore& store = db->store();
    auto made = store.CreateNew();
    ASSERT_TRUE(made.ok()) << made.status().message();
    const PageId freed = made.value().first;
    made.value().second.Release();
    ASSERT_TRUE(store.FreePage(freed).ok());
    const std::size_t resident = store.resident_pages();
    for (const PageId id : {freed, PageId{1} << 30, kInvalidPageId}) {
        EXPECT_FALSE(store.IsResident(id));
        auto held = store.GetIfResident(id);
        ASSERT_FALSE(held.ok());
        EXPECT_FALSE(storage::MissRefusalNoted());
        store.AskAhead(id);
    }
    EXPECT_EQ(store.resident_pages(), resident) << "a hand-on took a frame";

    // The file device's half: past the end nothing, below it no failure.
    const std::string path =
        (std::filesystem::temp_directory_path() / ("kds_ahead_" + std::to_string(::getpid())))
            .string();
    ::unlink(path.c_str());
    auto file = storage::FilePageDevice::Open(path, /*extent_pages=*/8);
    ASSERT_TRUE(file.ok()) << file.status().message();
    ASSERT_TRUE(file.value()->EnsureCapacity(8).ok());
    std::array<std::byte, kPageSize> page{};
    page[5] = std::byte{0x5a};
    ASSERT_TRUE(file.value()->WritePage(3, page).ok());
    for (const PageId id : {PageId{3}, PageId{8}, kInvalidPageId}) file.value()->StartRead(id);
    std::array<std::byte, kPageSize> out{};
    ASSERT_TRUE(file.value()->ReadPage(3, out).ok());
    EXPECT_EQ(out, page);
    ::unlink(path.c_str());
}

// The naming descent over a tree of two inner levels, every page cold but those
// a cell reads in.
TEST(BtreeNameColdPageTest, ItNamesTheLeafADescentReachesAndReadsNothing) {
    const WithoutFrameBudgetOverride exact_capacity;
    auto device = storage::MemoryPageDevice::Create(256, 0);
    ASSERT_TRUE(device.ok());
    constexpr std::uint64_t kKeys = 6000;
    PageId root = kInvalidPageId;
    {
        auto store = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{8192}, 16);
        ASSERT_TRUE(store.ok());
        auto made = store.value()->CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        root = made.value().first;
        ASSERT_TRUE(btree::FormatRoot(made.value().second.bytes(), /*owner_oid=*/0).ok());
        made.value().second.Release();
        std::vector<std::byte> payload(3000);
        for (std::uint64_t key = 1; key <= kKeys; ++key) {
            const std::uint64_t word = Keystone::Encode(key * 10, 0, 0).value();
            for (std::size_t i = 0; i < kKeystoneWordSize; ++i) {
                payload[i] = static_cast<std::byte>(word >> (8 * i));
            }
            auto placed = btree::BtreeInsert(*store.value(), root, key * 10, payload,
                                             /*trx_id=*/1, /*owner_oid=*/0);
            ASSERT_TRUE(placed.ok()) << placed.status().message();
            if (placed.value().new_root != kInvalidPageId) root = placed.value().new_root;
        }
        ASSERT_TRUE(store.value()->Sync().ok());
    }
    auto store = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{8192}, 16);
    ASSERT_TRUE(store.ok());
    btree::ColdPage cold;
    const auto name = [&](std::uint64_t key) {
        const std::uint64_t misses = store.value()->pool_counters().misses;
        cold = btree::BtreeNameColdPage(*store.value(), root, key);
        EXPECT_EQ(store.value()->pool_counters().misses, misses) << "naming read a page";
        return cold.page;
    };
    // Nothing resident: the root itself, for every key.
    EXPECT_EQ(name(500), root);
    EXPECT_EQ(cold.low, 0u);
    EXPECT_FALSE(cold.leaf);
    // One path read in: its leaf is held, a far key stops at the inner page.
    ASSERT_TRUE(btree::BtreeSeekLeaf(*store.value(), root, 500).ok());
    EXPECT_EQ(name(500), kInvalidPageId);
    const PageId inner = name(kKeys * 10);
    EXPECT_NE(inner, root);
    EXPECT_NE(inner, kInvalidPageId);
    EXPECT_FALSE(store.value()->IsResident(inner));
    EXPECT_FALSE(cold.leaf);
    // Every inner page read in and most leaves cold.
    ASSERT_TRUE(btree::BtreeSeekLeaf(*store.value(), root, kKeys * 10).ok());
    for (std::uint64_t key = 1; key <= kKeys; key += 100) {
        ASSERT_TRUE(btree::BtreeSeekLeaf(*store.value(), root, key * 10).ok());
    }
    std::vector<std::pair<std::uint64_t, PageId>> named;
    for (std::uint64_t key = 5; key <= kKeys * 10; key += 777) {
        const PageId page = name(key);
        EXPECT_TRUE(cold.leaf);
        EXPECT_LE(cold.low, key);
        EXPECT_GT(cold.end, key);
        if (page == kInvalidPageId) continue;
        const std::uint64_t last = std::min(cold.end - 1, kKeys * 10);
        const std::uint64_t first = cold.low;
        EXPECT_EQ(name(last), page) << key;
        EXPECT_EQ(name(first), page) << key;
        named.emplace_back(key, page);
    }
    EXPECT_GT(named.size(), 40u);
    for (const auto& [key, page] : named) {
        auto leaf = btree::BtreeSeekLeaf(*store.value(), root, key);
        ASSERT_TRUE(leaf.ok());
        EXPECT_EQ(leaf.value(), page) << key;
    }
}

}  // namespace
}  // namespace kds::sim
