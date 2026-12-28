#include "kds/server/command_dispatcher.hpp"

#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "act_on_fetch_store.hpp"
#include "kds/base/log.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/heap_store.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/trail_recorder.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "retire_keys.hpp"
#include "view_text.hpp"

// **A deleted key named again, as every structure that keeps a tuple key
// reads it** (BH-S1's Census B; KEY-AA-001's H1), and the retire an `INSERT`
// makes, through SQL, on one core.
//
// Three groups of cells:
//
//   - **The consumers**: every structure that keeps a deleted row's tuple
//     key - a secondary index, a Cabin, the foreign-key reverse check through
//     a Cabin, the inner build, an assertion's directory and a Waystone trail
//     - reads a key that was deleted and placed again with different values
//     as the new row, once. Each cell runs twice: the `INSERT` retires the
//     tombstone first and is placed plain (`heap-and-tuple.md` §4.1e), or it
//     is placed over the tombstone as its slot's next version (§4.1d). The
//     assertion cell is BH-R8's: a retire writes no second departure.
//   - **Census D**: what `DELETE` answers for a system relation.
//   - **The retire at an `INSERT`**: a wide varchar's spill released, a leaf
//     whose every row was deleted filled again, a release refused after its
//     retire - and `PURGE FROM`, which is no statement (KEY-AA-001-S4).
//
// The driver's retire, its waits and its races are
// `tombstone_retire_test.cpp`'s; the crash cells are
// `purge_key_crash_test.cpp`'s and `key_rebind_crash_test.cpp`'s.

namespace kds::server {
namespace {

// The first field of every row a reply carries, in reply order: rows are
// comma-separated fields, separated by an escaped newline.
std::vector<std::uint64_t> Ids(const std::string& response) {
    std::vector<std::uint64_t> ids;
    for (std::size_t i = 0; i < response.size();) {
        const std::size_t line_end = std::min(response.find("\\n", i), response.size());
        const std::size_t comma = response.find(',', i);
        if (comma != std::string::npos && comma < line_end) {
            const std::string digits = response.substr(i, comma - i);
            if (!digits.empty() &&
                std::all_of(digits.begin(), digits.end(),
                            [](unsigned char c) { return std::isdigit(c) != 0; })) {
                ids.push_back(std::stoull(digits));
            }
        }
        i = line_end + 2;
    }
    return ids;
}

std::size_t Count(const std::vector<std::uint64_t>& ids, std::uint64_t id) {
    return static_cast<std::size_t>(std::count(ids.begin(), ids.end(), id));
}

bool Placed(const std::string& response) { return response.rfind("INSERTED", 0) == 0; }

// Every consumer Census B reads is wired: a transaction manager, the
// instance's one Cabin store, a trail recorder with replay on, and a lock
// table - an `INSERT` retires a tombstone only under its relation's `IX`
// (RT4), so without one every named key is placed over. Nothing steps the
// driver here: every retire is an `INSERT`'s.
class RetireAtInsertTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto table = txn::LockTable::Create(/*core_count=*/1);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        // The table goes to the manager and the dispatcher both: the one
        // borrows, the other gives back at the decide.
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                     locks_.get());
        recorder_.emplace(boot_->catalog, store_);
        d_.emplace(boot_->superblock, boot_->catalog, store_, &log_,
                   /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                   exec::Budget(), &*recorder_, /*replay_enabled=*/true,
                   /*access_statistics=*/true, &cabins_, &*mgr_);
        d_->set_locks(locks_.get());
        d_->set_join_order(exec::JoinOrder::kWritten);  // the chains as written (CB-S2)
    }

    std::string Run(const std::string& sql) { return d_->Dispatch(sql).response; }
    void Ok(const std::string& sql, const char* prefix) {
        const std::string out = Run(sql);
        ASSERT_EQ(out.rfind(prefix, 0), 0u) << sql << " -> " << out;
    }

    // Whether an `INSERT` naming a deleted key retires its tombstone first.
    virtual bool RetiresFirst() const { return true; }
    std::uint64_t Retired(const std::string& table) {
        return std::stoull(
            testing_view::RelationField(*d_, "relation_stats", table, "purged").value_or("0"));
    }

    // `DELETE` of `tuple_key`, then `insert` naming `tuple_key` again - by
    // the arm the fixture says, which a declined retire would otherwise
    // swap for the other without a sign.
    void DeleteAndPlaceAgain(const std::string& table, std::uint64_t tuple_key,
                             const std::string& insert) {
        const std::string where = " WHERE id = " + std::to_string(tuple_key);
        Ok("DELETE FROM " + table + where, "DELETED 1");
        const std::uint64_t retired = Retired(table);
        const std::string placed = Run(insert);
        ASSERT_TRUE(Placed(placed)) << insert << " -> " << placed;
        EXPECT_EQ(Retired(table) - retired, RetiresFirst() ? 1u : 0u)
            << insert << (RetiresFirst() ? " did not retire first" : " was not placed over");
    }

    // What `key`'s slot in btree `table` is: 'L' live, 'D' delete-marked,
    // '-' no keyed slot (never placed, or retired).
    char SlotOf(const std::string& table, std::uint64_t key) {
        return testing_retire::SlotOf(boot_->catalog, store_, table, key);
    }

    // A refusal's code and the byte its text names.
    void Refused(const std::string& sql, StatusCode code, std::uint32_t byte) {
        const DispatchOutcome out = d_->Dispatch(sql);
        EXPECT_EQ(out.status.code(), code) << sql << " -> " << out.response;
        EXPECT_NE(out.response.find("(byte " + std::to_string(byte) + ")"), std::string::npos)
            << sql << " -> " << out.response;
    }

    // Every fetch through a store that can refuse one (`FailFetch`), for the
    // refused-release cell.
    // Above `mgr_`, which releases its live transactions' borrows through
    // it when it dies (`lock_family_fixture.hpp`).
    std::unique_ptr<txn::LockTable> locks_;
    storage::InMemoryPageStore backing_{kFirstUserPageId};
    testing_race::ActOnFetchStore store_{backing_};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    stats::CabinStore cabins_;
    std::optional<stats::TrailRecorder> recorder_;
    MemoryLogSink sink_;
    ManualWallClock wall_clock_{1000};
    Logger log_{&sink_, wall_clock_, LogLevel::kWarn};
    std::optional<CommandDispatcher> d_;
};

// The consumers' fixture: true, the `INSERT` retires the tombstone first;
// false, it is placed over the tombstone.
class KeyRebindConsumersTest : public RetireAtInsertTest,
                               public ::testing::WithParamInterface<bool> {
protected:
    void SetUp() override {
        RetireAtInsertTest::SetUp();
        ASSERT_TRUE(d_.has_value());
        d_->SetRetireOnInsert(GetParam());
    }
    bool RetiresFirst() const override { return GetParam(); }
};

INSTANTIATE_TEST_SUITE_P(RetiredFirstOrPlacedOver, KeyRebindConsumersTest, ::testing::Bool(),
                         [](const ::testing::TestParamInfo<bool>& info) {
                             return info.param ? "RetiredFirst" : "PlacedOver";
                         });

// ---- The consumers: each reads a deleted and re-placed key as the new row ---

TEST_P(KeyRebindConsumersTest, CensusBAnIndexProbeAnswersTheReplacedKeyOnceUnderItsNewValue) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE u (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE INDEX ix ON t (v)", "CREATED");
    for (int id : {1, 2, 3, 5}) {
        Ok("INSERT INTO t VALUES (" + std::to_string(id) + ", 10)", "INSERTED");
    }
    Ok("INSERT INTO u VALUES (1, 20)", "INSERTED");
    // The probe on the old value, before, so the index entry `(10, 5)` is
    // the one a stale reader would follow.
    ASSERT_EQ(Count(Ids(Run("SELECT * FROM t WHERE v = 10")), 5), 1u);

    DeleteAndPlaceAgain("t", 5, "INSERT INTO t VALUES (5, 20)");

    const std::string probe = Run("ANALYZE SELECT * FROM t WHERE v = 10");
    ASSERT_NE(probe.find("index_scanned="), std::string::npos) << "not an index probe: " << probe;
    EXPECT_EQ(Count(Ids(Run("SELECT * FROM t WHERE v = 10")), 5), 0u)
        << "the old key's entry answered the re-placed row";
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE v = 20")), (std::vector<std::uint64_t>{5}));
    EXPECT_EQ(Count(Ids(Run("SELECT * FROM t WHERE v BETWEEN 0 AND 100")), 5), 1u)
        << "a range over both entries counted the row twice";
    // A join probing `t` by the index, from `u`'s row.
    const std::string joined = Run("SELECT t.id, u.id FROM u JOIN t ON t.v = u.v");
    EXPECT_EQ(Ids(joined), (std::vector<std::uint64_t>{5})) << joined;
}

TEST_P(KeyRebindConsumersTest, CensusBACabinServesTheReplacedKeyOnceUnderItsNewValue) {
    Ok("CREATE TABLE t (id int64, sym varchar, qty int64) BTREE", "CREATED");
    Ok("CREATE CABIN ON t(sym)", "CREATED");
    for (int id : {1, 2, 5}) {
        Ok("INSERT INTO t VALUES (" + std::to_string(id) + ", 'a', 1)", "INSERTED");
    }
    // Observed, so the set for 'a' holds 5 when the key is re-placed.
    ASSERT_EQ(Count(Ids(Run("SELECT * FROM t WHERE sym = 'a'")), 5), 1u);
    ASSERT_EQ(Count(Ids(Run("SELECT * FROM t WHERE sym = 'a'")), 5), 1u);

    DeleteAndPlaceAgain("t", 5, "INSERT INTO t VALUES (5, 'b', 2)");

    // Served, not walked: the set for 'a' still names 5, which is the
    // entry this cell exists to read.
    const std::uint64_t hits_before = cabins_.stats().hits;
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE sym = 'a'")), (std::vector<std::uint64_t>{1, 2}))
        << "the stale entry served the re-placed row under its old value";
    EXPECT_GT(cabins_.stats().hits, hits_before) << "the set for 'a' was not served";
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE sym = 'b'")), (std::vector<std::uint64_t>{5}));
}

TEST_P(KeyRebindConsumersTest, CensusBTheReverseCheckThroughACabinReadsTheReplacedChildsNewParent) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE c (id int64, pid int64 REFERENCES p) BTREE", "CREATED");
    Ok("CREATE CABIN ON c(pid)", "CREATED");
    Ok("INSERT INTO p VALUES (1, 0)", "INSERTED");
    Ok("INSERT INTO p VALUES (2, 0)", "INSERTED");
    Ok("INSERT INTO c VALUES (5, 1)", "INSERTED");
    ASSERT_EQ(Count(Ids(Run("SELECT * FROM c WHERE pid = 1")), 5), 1u);
    ASSERT_EQ(Count(Ids(Run("SELECT * FROM c WHERE pid = 1")), 5), 1u);

    DeleteAndPlaceAgain("c", 5, "INSERT INTO c VALUES (5, 2)");

    // The set for pid = 1 still names child 5, which now references 2.
    const std::uint64_t hits_before = cabins_.stats().hits;
    const std::string freed = Run("DELETE FROM p WHERE id = 1");
    EXPECT_EQ(freed, "DELETED 1") << "a stale Cabin entry kept a parent with no child";
    EXPECT_GT(cabins_.stats().hits, hits_before) << "the reverse check walked, not the set";
    const std::string kept = Run("DELETE FROM p WHERE id = 2");
    EXPECT_EQ(kept.rfind("ERR FK_VIOLATION", 0), 0u) << "the re-placed child was not found: "
                                                     << kept;
}

TEST_P(KeyRebindConsumersTest, CensusBTheInnerBuildBucketsTheReplacedRowUnderItsNewKey) {
    Ok("CREATE TABLE au (id int64, name varchar) BTREE", "CREATED");
    Ok("CREATE TABLE tr (id int64, au_id int64, qty int64) BTREE", "CREATED");
    Ok("INSERT INTO au VALUES (1, 'one')", "INSERTED");
    Ok("INSERT INTO au VALUES (2, 'two')", "INSERTED");
    for (int id : {3, 4, 5}) {
        const std::string k = std::to_string(id);
        Ok("INSERT INTO tr VALUES (" + k + ", 1, " + k + ")", "INSERTED");
    }

    DeleteAndPlaceAgain("tr", 5, "INSERT INTO tr VALUES (5, 2, 50)");

    const std::string sql = "SELECT tr.id, au.name, tr.qty FROM au JOIN tr ON tr.au_id = au.id";
    const std::string plan = Run("ANALYZE " + sql);
    ASSERT_NE(plan.find("inner_built=1"), std::string::npos) << "the join did not build: " << plan;
    const std::string joined = Run(sql);
    EXPECT_EQ(Count(Ids(joined), 5), 1u) << joined;
    EXPECT_NE(joined.find("5,two,50"), std::string::npos) << joined;
    EXPECT_EQ(joined.find("5,one"), std::string::npos) << joined;
}

TEST_P(KeyRebindConsumersTest, CensusBAnAssertionCountsAndSumsTheReplacedRowOnce) {
    // BH-R8's premise: `DELETE` wrote the departure, the retire writes none,
    // and the re-insert writes one arrival - so the group's aggregate is a
    // recount's, and the cap refuses the next row exactly as it should. A
    // second departure would leave room for it.
    struct Case {
        const char* check;
        const char* rows[2];  // the second is deleted, retired and placed again
        const char* over;
    };
    const Case cases[] = {
        {"COUNT(*) <= 2", {"(1, 7, 1)", "(2, 7, 1)"}, "(3, 7, 1)"},
        {"SUM(qty) <= 10", {"(1, 7, 6)", "(2, 7, 4)"}, "(3, 7, 1)"},
    };
    int n = 0;
    for (const Case& c : cases) {
        const std::string t = "trades" + std::to_string(n++);
        Ok("CREATE TABLE " + t + " (id int64, account int64, qty int64) BTREE", "CREATED");
        Ok("CREATE ASSERTION cap_" + t + " ON " + t + " GROUP BY (account) CHECK " + c.check,
           "CREATED");
        for (const char* row : c.rows) Ok("INSERT INTO " + t + " VALUES " + row, "INSERTED");

        DeleteAndPlaceAgain(t, 2, "INSERT INTO " + t + " VALUES " + c.rows[1]);

        const std::string over = Run("INSERT INTO " + t + " VALUES " + c.over);
        EXPECT_EQ(over.rfind("ERR ASSERTION_VIOLATION", 0), 0u)
            << c.check << ": the next row was admitted: " << over;
        EXPECT_EQ(Ids(Run("SELECT * FROM " + t + " WHERE account = 7")),
                  (std::vector<std::uint64_t>{1, 2}))
            << c.check;
    }
}

TEST_P(KeyRebindConsumersTest, CensusBAWaystoneReplayLandsWhereAFreshDescentWould) {
    Ok("CREATE TABLE t (id int64, v int64, label varchar) BTREE", "CREATED");
    for (int id : {1, 2, 5}) {
        Ok("INSERT INTO t VALUES (" + std::to_string(id) + ", 10, 'x')", "INSERTED");
    }
    // **A tuple key lookup, because only a lookup replays**: a trail never serves a
    // search (invariant 9, `IsTrailReplayable`), so a `WHERE v = ...` cell
    // would read no trail at all. Opted in first (CF-S1b); the first run
    // counts, the second records, the third replays - and `replays=` is the
    // evidence it did.
    const std::string keyed = "SELECT * FROM t WHERE id = 5";
    const std::string opted = Run("WAYSTONE ON " + keyed);
    ASSERT_EQ(opted.rfind("OK WAYSTONE ON", 0), 0u) << opted;
    for (int i = 0; i < 3; ++i) ASSERT_EQ(Ids(Run(keyed)), (std::vector<std::uint64_t>{5}));
    const std::string before = Run("ANALYZE " + keyed);
    ASSERT_NE(before.find("replays="), std::string::npos) << "no trail to replay: " << before;

    DeleteAndPlaceAgain("t", 5, "INSERT INTO t VALUES (5, 20, 'y')");

    // The trail still names the key's old slot. It is consulted - a replay or
    // a miss, whichever the slot now holds - and answers as a descent would.
    const std::string after = Run("ANALYZE " + keyed);
    EXPECT_TRUE(after.find("replays=") != std::string::npos ||
                after.find("trail_misses=") != std::string::npos)
        << "the trail was not consulted: " << after;
    const std::string row = Run(keyed);
    EXPECT_EQ(Ids(row), (std::vector<std::uint64_t>{5})) << row;
    EXPECT_NE(row.find("5,20,y"), std::string::npos)
        << "the trail's entry answered the re-placed key with its old row: " << row;
}

// ---- Census D: how `DELETE` refuses a system relation ---------------------

TEST_F(RetireAtInsertTest, CensusDADeleteOfASystemRelationIsRefusedByDesign) {
    // Until the namespace resolution of NS5 it refused by accident - the name
    // resolved and `InitTableAccess` found no `sys.columns` rows ("no columns
    // for this rel_id"). `sys` now never resolves for a statement.
    const DispatchOutcome out = d_->Dispatch("DELETE FROM sys.tables WHERE id = 1");
    EXPECT_EQ(out.status.code(), StatusCode::kUnsupported) << out.response;
    EXPECT_NE(out.response.find("is a catalog relation"), std::string::npos) << out.response;
    EXPECT_NE(out.response.find("(byte 12)"), std::string::npos) << out.response;
}

// ---- The retire at an INSERT ------------------------------------------------

// A varchar cell is read for its column's width, not to the row's end: a
// wide varchar before another column, beside a null bitmap, or before a wide
// char was refused "tagged cell of N byte(s) is outside the legal width
// range" for every key. Each row here spills, so the cell is a reference the
// retire must release, and the surviving row's value still reads whole.
TEST_F(RetireAtInsertTest, AVarcharCellIsReadForItsWidthWhateverFollowsIt) {
    const std::string wide(5000, 'w');
    const std::string narrow(100, 'n');
    const struct {
        const char* columns;
        std::string value;  // the row after its key
        std::string small;  // a row that spills nothing, placed at the freed key
        std::string expect;  // the surviving row as SELECT shows it
    } cases[] = {
        {"v varchar(4096), n int64", "'" + wide + "', 1", "'s', 1", "2," + wide + ",1"},
        {"d int64 NULL, v varchar(4096)", "NULL, '" + wide + "'", "NULL, 's'", "2,NULL," + wide},
        {"v varchar(64), c char(4090)", "'" + narrow + "', 'y'", "'s', 'y'", "2," + narrow + ",y"},
    };
    int n = 0;
    for (const auto& c : cases) {
        SCOPED_TRACE(c.columns);
        const std::string t = "t" + std::to_string(n++);
        Ok("CREATE TABLE " + t + " (id int64, " + c.columns + ") BTREE", "CREATED");
        Ok("INSERT INTO " + t + " VALUES (1, " + c.value + "), (2, " + c.value + ")", "INSERTED");

        // Row 1's spill, read off its leaf before the retire.
        const auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, t);
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok()) << access.status().message();
        std::vector<exec::SpillRef> spills;
        {
            auto at = btree::BtreeLookup(store_, access.value()->desc_page_id, 1);
            ASSERT_TRUE(at.ok()) << at.status().message();
            auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
            ASSERT_TRUE(tuple.ok()) << tuple.status().message();
            ASSERT_TRUE(exec::RowSpills(*access.value(), tuple.value().payload, spills).ok());
        }
        ASSERT_EQ(spills.size(), 1u);

        Ok("DELETE FROM " + t + " WHERE id = 1", "DELETED 1");
        // The key named again by a row that appends no value: its `INSERT`
        // retires the tombstone first, and the slot the value held stays free.
        EXPECT_TRUE(Placed(Run("INSERT INTO " + t + " VALUES (1, " + c.small + ")")));
        storage::PageRef pin;
        EXPECT_FALSE(
            varheap::Fetch(store_, varheap::VarHeapPtr{spills[0].page_id, spills[0].slot}, pin)
                .ok())
            << "the retired row's spill is released";
        EXPECT_NE(Run("SELECT * FROM " + t + " WHERE id = 2").find(c.expect), std::string::npos);
    }
}

TEST_F(RetireAtInsertTest, EveryKeyOfAWhollyDeletedLeafIsPlacedAgain) {
    // BH's close measurement found it (`bench/v3.0.0/results-bh-close-*`):
    // a non-first leaf whose every slot was retired is full of retired slots
    // and holds no key, so naming its low key again split it as an append
    // and promoted a separator its parent already held - refused, for good.
    // A full leaf with retired slots or resolved tombstones is compacted
    // first (BH-S5, RT6).
    Ok("CREATE TABLE t (id int64, qty int64) BTREE", "CREATED");
    std::string load = "INSERT INTO t VALUES ";
    for (int id = 1; id <= 1000; ++id) {
        load += "(" + std::to_string(id) + ", 1)" + (id < 1000 ? ", " : "");
    }
    Ok(load, "INSERTED");
    Ok("DELETE FROM t WHERE id >= 1 AND id <= 1000", "DELETED 1000");
    for (int id = 1; id <= 1000; ++id) {
        const std::string again = Run("INSERT INTO t VALUES (" + std::to_string(id) + ", 2)");
        ASSERT_TRUE(Placed(again)) << id << ": " << again;
    }
    const std::vector<std::uint64_t> walked = Ids(Run("SELECT * FROM t"));
    ASSERT_EQ(walked.size(), 1000u);
    EXPECT_TRUE(std::is_sorted(walked.begin(), walked.end()));
    for (int id : {1, 167, 333, 500, 834, 1000}) {
        EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE id = " + std::to_string(id))),
                  (std::vector<std::uint64_t>{static_cast<std::uint64_t>(id)}));
    }
}

TEST_F(RetireAtInsertTest, APartlyDeletedLeafTakesKeysBelowItsLastOneDescending) {
    // The other shape a retire leaves: a full leaf with one keyed slot among
    // retired ones. A key below it sorts inside the leaf, so it would divide
    // - and a divide needs two keys, so it was refused `OutOfSpace`. The
    // compaction takes it, and the keys go back in descending order.
    Ok("CREATE TABLE t (id int64, qty int64) BTREE", "CREATED");
    std::string load = "INSERT INTO t VALUES ";
    for (int id = 1; id <= 600; ++id) {
        load += "(" + std::to_string(id) + ", 1)" + (id < 600 ? ", " : "");
    }
    Ok(load, "INSERTED");
    // The second leaf's keys, read off the tree: `[low, high]`.
    auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "t");
    ASSERT_TRUE(oid.ok());
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    auto first = btree::BtreeLeftmostLeaf(store_, access.value()->desc_page_id);
    ASSERT_TRUE(first.ok());
    std::uint64_t low = 0;
    std::uint64_t high = 0;
    {
        auto page = store_.GetForRead(first.value());
        ASSERT_TRUE(page.ok());
        const PageId second = heap::PageView(page.value().bytes()).next_page_id();
        ASSERT_NE(second, kInvalidPageId);
        auto leaf = store_.GetForRead(second);
        ASSERT_TRUE(leaf.ok());
        low = heap::PageView(leaf.value().bytes()).min_key();
        const PageId third = heap::PageView(leaf.value().bytes()).next_page_id();
        ASSERT_NE(third, kInvalidPageId);
        auto next = store_.GetForRead(third);
        ASSERT_TRUE(next.ok());
        high = heap::PageView(next.value().bytes()).min_key() - 1;
    }
    // Every key of it deleted but its last.
    const std::string window =
        " WHERE id BETWEEN " + std::to_string(low) + " AND " + std::to_string(high - 1);
    Ok("DELETE FROM t" + window, "DELETED");
    for (std::uint64_t id = high - 1; id >= low; --id) {
        const std::string again = Run("INSERT INTO t VALUES (" + std::to_string(id) + ", 2)");
        ASSERT_TRUE(Placed(again)) << id << ": " << again;
    }
    const std::vector<std::uint64_t> walked = Ids(Run("SELECT * FROM t"));
    EXPECT_EQ(walked.size(), 600u);
    EXPECT_TRUE(std::is_sorted(walked.begin(), walked.end()));
}

TEST_F(RetireAtInsertTest, AReleaseRefusedAfterItsRetireIsReportedAndTheInsertStands) {
    // RT3: the retire is logged before any value is released, so a release the
    // var-heap page refuses leaves the slot retired and its value leaked -
    // never a tombstone standing over a released value. The release comes after
    // the row is placed and its window closed (TYPE-AA-001-S5), so the refusal
    // is the log's to tell and not the `INSERT`'s: failing it would undo a good
    // row and give the value back to nobody.
    const std::string spilled(100, 'x');
    for (const char* kind : {"BTREE", "HEAP"}) {
        SCOPED_TRACE(kind);
        const std::string t = std::string("t_") + kind;
        Ok("CREATE TABLE " + t + " (id int64 PRIMARY KEY, s varchar(16)) " + kind, "CREATED");
        Ok("INSERT INTO " + t + " VALUES (1, '" + spilled + "')", "INSERTED");
        auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, t);
        ASSERT_TRUE(oid.ok());
        auto access = boot_->catalog.InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok());
        std::vector<exec::SpillRef> spills;
        {
            auto at = exec::LocateRow(store_, *access.value(), 1);
            ASSERT_TRUE(at.ok()) << at.status().message();
            auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
            ASSERT_TRUE(tuple.ok()) << tuple.status().message();
            ASSERT_TRUE(exec::RowSpills(*access.value(), tuple.value().payload, spills).ok());
        }
        ASSERT_EQ(spills.size(), 1u);
        Ok("DELETE FROM " + t + " WHERE id = 1", "DELETED 1");
        const std::uint64_t retired = Retired(t);
        sink_.lines.clear();
        store_.FailFetch(spills[0].page_id, 1);

        EXPECT_TRUE(Placed(Run("INSERT INTO " + t + " VALUES (1, 'a')")));
        EXPECT_EQ(std::count_if(sink_.lines.begin(), sink_.lines.end(),
                                [](const std::string& line) {
                                    return line.find("spilled value was not released") !=
                                           std::string::npos;
                                }),
                  1);
        if (std::string_view(kind) == "BTREE") EXPECT_EQ(Retired(t) - retired, 1u);
        storage::PageRef pin;
        EXPECT_TRUE(varheap::Fetch(store_, {spills[0].page_id, spills[0].slot}, pin).ok())
            << "the refused release let the value go";
        const std::string row = Run("SELECT * FROM " + t);
        EXPECT_EQ(Ids(row), (std::vector<std::uint64_t>{1})) << row;
        EXPECT_NE(row.find("1,a"), std::string::npos) << row;
    }
}

TEST_F(RetireAtInsertTest, PurgeFromIsNoStatementAndRetiresNothing) {
    // KEY-AA-001-S4: the spelling is refused as an unknown statement is, at
    // the head's byte, whatever follows it - and inside a transaction too,
    // which it does not poison. The head's two statements are still read.
    Ok("CREATE TABLE t (id int64, qty int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1)", "INSERTED");
    Ok("DELETE FROM t WHERE id = 5", "DELETED 1");
    for (const char* sql : {"PURGE FROM t WHERE id = 5", "purge from t",
                            "PURGE FROM t WHERE id BETWEEN 1 AND 9", "PURGE t WHERE id = 5",
                            "PURGE"}) {
        const DispatchOutcome out = d_->Dispatch(sql);
        EXPECT_EQ(out.status.code(), StatusCode::kInvalidArgument) << sql << " -> " << out.response;
        EXPECT_NE(out.response.find("unknown statement 'PURGE"), std::string::npos)
            << sql << " -> " << out.response;
        EXPECT_NE(out.response.find("(byte 0)"), std::string::npos)
            << sql << " -> " << out.response;
    }
    EXPECT_EQ(SlotOf("t", 5), 'D') << "a refused statement retired the tombstone";

    Session s;
    ASSERT_EQ(d_->Dispatch("BEGIN", &s).response.rfind("BEGIN", 0), 0u);
    const DispatchOutcome in_txn = d_->Dispatch("PURGE FROM t WHERE id = 5", &s);
    EXPECT_EQ(in_txn.status.code(), StatusCode::kInvalidArgument) << in_txn.response;
    EXPECT_TRUE(Placed(d_->Dispatch("INSERT INTO t VALUES (6, 1)", &s).response))
        << "the refusal poisoned the transaction";
    EXPECT_EQ(d_->Dispatch("COMMIT", &s).response.rfind("COMMIT", 0), 0u);

    for (const char* sql : {"PURGE INDEX nosuch", "PURGE DROPPED COLUMNS FROM t"}) {
        const std::string out = Run(sql);
        EXPECT_EQ(out.find("unknown statement"), std::string::npos) << sql << " -> " << out;
    }
}

}  // namespace
}  // namespace kds::server
