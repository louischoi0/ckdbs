#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "alloc_counter.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/heap/rowid.hpp"
#include "kds/storage/page_header.hpp"
#include "sim/instance.hpp"
#include "view_text.hpp"

// DN's heap (`instructions/v3.5.0/workorder-dn-heap-rowid.md`): data pages
// addressed by rowid, every key access through an index naming the rowid,
// a full scan that reads the data pages. These cells pin the surface DN-S2
// built - the primary key forms (DN-D3, DN-D5, DN-Q13 (c)), `keyidentity`
// (DN-D6, DN-R5), the Keystone's binding (invariant 11, DN-Q14 (a)) - and
// the write paths over a heap: insert, update in place, delete, rollback,
// an index probe resolved at its rowid, and a crash across page growth.

namespace kds::server {
namespace {

// A lock table, which the slot release's fence needs (DD-R8).
sim::SimInstance::Options WithLocks() {
    sim::SimInstance::Options options;
    options.lock_table = true;
    return options;
}

class HeapRowidTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto created = sim::SimInstance::Create(WithLocks());
        ASSERT_TRUE(created.ok()) << created.status().message();
        db_ = std::move(created.value());
    }

    std::string Run(const std::string& sql) { return db_->Execute(sql); }
    testing_view::ViewText Rows(const std::string& sql) {
        return testing_view::ReadViewText(Run(sql));
    }
    void Ok(const std::string& sql, const char* prefix) {
        const std::string reply = Run(sql);
        ASSERT_EQ(reply.rfind(prefix, 0), 0u) << sql << " -> " << reply;
    }
    // Refused, the reply naming `why` (the text port carries no code).
    void Refused(const std::string& sql, const std::string& why) {
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find(why), std::string::npos) << sql << " -> " << reply;
    }
    // A column's values, sorted: a heap's walk promises no order.
    std::vector<std::string> Sorted(const std::string& sql) {
        std::vector<std::string> out;
        for (const auto& row : Rows(sql).rows) out.push_back(row.at(0));
        std::sort(out.begin(), out.end());
        return out;
    }

    std::unique_ptr<sim::SimInstance> db_;
};

TEST_F(HeapRowidTest, AHeapIsStoredAsAHeapAndHasAKeystoneIndex) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    const auto tables = Rows("SELECT name, clustered_type FROM sys.tables");
    EXPECT_EQ(tables.Find("name", "h", "clustered_type"), "HEAP");
    const auto indexes = Rows("SELECT name FROM sys.indexes");
    bool keystone = false;
    for (const auto& row : indexes.rows) keystone |= row.at(0).rfind("$keystone_", 0) == 0;
    EXPECT_TRUE(keystone) << "no Keystone index was built with the heap";
}

// DN-D5, DN-Q13 (c): a single int64 primary key declared first is the
// Keystone - visible, named by INSERT, unique, never updated.
TEST_F(HeapRowidTest, ASingleInt64PrimaryKeyDeclaredFirstIsTheKeystone) {
    Ok("CREATE TABLE p (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    Ok("INSERT INTO p VALUES (7, 70)", "INSERTED");
    Ok("INSERT INTO p VALUES (3, 30)", "INSERTED");
    EXPECT_EQ(Rows("DESCRIBE p").Column("name"), (std::vector<std::string>{"id", "v"}));
    EXPECT_EQ(Rows("SELECT v FROM p WHERE id = 7").rows,
              (std::vector<std::vector<std::string>>{{"70"}}));
    EXPECT_EQ(Rows("SELECT keyidentity FROM p WHERE v = 30").rows,
              (std::vector<std::vector<std::string>>{{"3"}}));
    Refused("INSERT INTO p VALUES (7, 71)", "duplicate tuple key");
    Refused("UPDATE p SET id = 8 WHERE id = 7", "");
}

TEST_F(HeapRowidTest, AnInt64PrimaryKeyNotDeclaredFirstIsRefused) {
    Refused("CREATE TABLE p (v int64, id int64 PRIMARY KEY) HEAP", "declared first");
    Refused("CREATE TABLE p (v int64, id int64, PRIMARY KEY (id)) HEAP", "declared first");
}

TEST_F(HeapRowidTest, ABtreeTakesTheKeywordOnItsInt64FirstColumn) {
    // A btree takes the keyword too since DR-S3d (`btree_primary_key_test.cpp`):
    // on its `int64` first column it is a spelling of the relation it is.
    Ok("CREATE TABLE b (id int64 PRIMARY KEY, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE b2 (id int64, v int64, PRIMARY KEY (id))", "CREATED");
}

// DN-D3: any other primary key is a unique index beside a hidden Keystone.
TEST_F(HeapRowidTest, AnotherPrimaryKeyIsAUniqueIndexBesideAHiddenKeystone) {
    Ok("CREATE TABLE q (code varchar, region int64, n int64, PRIMARY KEY (code, region)) HEAP",
       "CREATED");
    EXPECT_EQ(Rows("DESCRIBE q").Column("name"),
              (std::vector<std::string>{"code", "region", "n"}));
    Ok("INSERT INTO q VALUES ('a', 1, 10)", "INSERTED");
    Ok("INSERT INTO q VALUES ('a', 2, 20)", "INSERTED");
    Refused("INSERT INTO q VALUES ('a', 1, 30)", "already held");
    EXPECT_EQ(Rows("SELECT n FROM q WHERE code = 'a' AND region = 2").rows,
              (std::vector<std::vector<std::string>>{{"20"}}));
}

TEST_F(HeapRowidTest, OnePrimaryKeyARelationAndNeverNull) {
    Refused("CREATE TABLE p (id int64 PRIMARY KEY, v int64 PRIMARY KEY) HEAP", "one primary key");
    Refused("CREATE TABLE p (id int64 PRIMARY KEY, v int64, PRIMARY KEY (v)) HEAP",
            "one primary key");
    Refused("CREATE TABLE p (v int64 NULL, PRIMARY KEY (v)) HEAP", "NULL");
    Refused("CREATE TABLE p (c varchar NULL, v int64, PRIMARY KEY (c, v)) HEAP", "never NULL");
    Refused("CREATE TABLE p (v int64, PRIMARY KEY (w)) HEAP", "does not declare");
}

// DN-D6, DN-R5: `keyidentity` reads the Keystone on every relation and names
// nothing that is declared.
TEST_F(HeapRowidTest, KeyidentityReadsTheKeystoneAndIsReserved) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    Ok("INSERT INTO h VALUES (1, 2)", "INSERTED");
    const auto star = Rows("SELECT * FROM h");
    EXPECT_EQ(star.columns, (std::vector<std::string>{"a", "b"})) << "* includes no Keystone";
    const auto key = Rows("SELECT keyidentity, a FROM h");
    ASSERT_EQ(key.rows.size(), 1u);
    EXPECT_NE(key.rows[0][0], "") << "the hidden Keystone reads by name";
    Ok("CREATE TABLE b (id int64, v int64)", "CREATED");
    Ok("INSERT INTO b VALUES (42, 1)", "INSERTED");
    EXPECT_EQ(Rows("SELECT keyidentity FROM b").rows,
              (std::vector<std::vector<std::string>>{{"42"}}));
    Refused("CREATE TABLE keyidentity (a int64)", "is reserved");
    Refused("CREATE TABLE c (keyidentity int64)", "is reserved");
    Refused("CREATE INDEX KeyIdentity ON h (b)", "is reserved");
    Refused("SELECT * FROM h AS keyidentity", "is reserved");
    Refused("ALTER TABLE h RENAME COLUMN a TO keyidentity", "is reserved");
}

// DN-Q14 (a): a hidden-Keystone heap names a key only above its mark, so a
// deleted key is never named again; a declared-PK heap's deleted key is
// free, the `INSERT` naming it retiring the tombstone first (Q12 (a)).
TEST_F(HeapRowidTest, ADeletedKeyIsFreeOnADeclaredKeystoneAndBelowTheMarkOnAHiddenOne) {
    Ok("CREATE TABLE h (a int64) HEAP", "CREATED");
    Ok("INSERT INTO h VALUES (1)", "INSERTED");
    Ok("INSERT INTO h VALUES (2)", "INSERTED");
    const std::string first = Rows("SELECT keyidentity FROM h WHERE a = 1").rows.at(0).at(0);
    Ok("DELETE FROM h WHERE a = 1", "DELETED");
    Refused("INSERT INTO h (keyidentity, a) VALUES (" + first + ", 9)", "issue mark");
    Ok("INSERT INTO h (keyidentity, a) VALUES (1000, 9)", "INSERTED");

    Ok("CREATE TABLE p (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    Ok("INSERT INTO p VALUES (5, 1)", "INSERTED");
    Ok("DELETE FROM p WHERE id = 5", "DELETED");
    // A declared Keystone's deleted key is free (KEY-AA-001-S2, Q12 (a)): the
    // INSERT retires the tombstone itself, every reader being past the delete.
    Ok("INSERT INTO p VALUES (5, 2)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM p").rows, (std::vector<std::vector<std::string>>{{"2"}}));
    EXPECT_EQ(Rows("SELECT v FROM p WHERE id = 5").rows,
              (std::vector<std::vector<std::string>>{{"2"}}));
}

TEST_F(HeapRowidTest, UpdateDeleteAndRollbackOverAHeap) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    for (int i = 0; i < 2000; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i % 7) + ")",
           "INSERTED");
    }
    Ok("CREATE INDEX hb ON h (b)", "CREATED");
    Ok("UPDATE h SET b = 100 WHERE a = 1500", "UPDATED");
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b = 100"), (std::vector<std::string>{"1500"}));
    Ok("DELETE FROM h WHERE b = 3", "DELETED");
    EXPECT_TRUE(Rows("SELECT a FROM h WHERE b = 3").rows.empty());
    EXPECT_EQ(Rows("SELECT a FROM h WHERE a = 11").rows,
              (std::vector<std::vector<std::string>>{{"11"}}));
    Ok("BEGIN", "BEGIN");
    Ok("INSERT INTO h VALUES (5000, 100)", "INSERTED");
    Ok("UPDATE h SET b = 100 WHERE a = 1", "UPDATED");
    Ok("DELETE FROM h WHERE a = 2", "DELETED");
    Ok("ROLLBACK", "ROLLBACK");
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b = 100"), (std::vector<std::string>{"1500"}));
    EXPECT_EQ(Rows("SELECT b FROM h WHERE a = 2").rows,
              (std::vector<std::vector<std::string>>{{"2"}}));
    // 2000 rows, 285 or 286 of them with b = 3 deleted.
    const auto count = Rows("SELECT COUNT(*) FROM h");
    EXPECT_EQ(count.rows.at(0).at(0), std::to_string(2000 - (2000 / 7 + (2000 % 7 > 3 ? 1 : 0))));
}

// The index probe resolves at the entry's rowid and agrees with the walk.
TEST_F(HeapRowidTest, AnIndexProbeAndTheWalkAnswerTheSameRows) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    Ok("CREATE INDEX hb ON h (b)", "CREATED");
    for (int i = 0; i < 1000; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i % 10) + ")",
           "INSERTED");
    }
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b = 4"),
              Sorted("SELECT a FROM h WHERE b + 0 = 4"));
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b >= 2 AND b <= 3").size(), 200u);
}

TEST(HeapRowidCrashTest, AGrownHeapAndItsIndexesSurviveACrash) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    std::unique_ptr<sim::SimInstance> db = std::move(created.value());
    ASSERT_EQ(db->Execute("CREATE TABLE h (a int64, b int64) HEAP").substr(0, 7), "CREATED");
    ASSERT_EQ(db->Execute("CREATE INDEX hb ON h (b)").substr(0, 7), "CREATED");
    for (int i = 0; i < 1500; ++i) {
        ASSERT_EQ(db->Execute("INSERT INTO h VALUES (" + std::to_string(i) + ", " +
                              std::to_string(i % 5) + ")")
                      .substr(0, 8),
                  "INSERTED");
    }
    ASSERT_EQ(db->Execute("DELETE FROM h WHERE a < 10").substr(0, 7), "DELETED");
    const std::string all = db->Execute("SELECT a, b FROM h ORDER BY a");
    const std::string probed = db->Execute("SELECT a FROM h WHERE b = 2 ORDER BY a");
    db->Crash();
    ASSERT_TRUE(db->Reboot().ok());
    EXPECT_EQ(db->Execute("SELECT a, b FROM h ORDER BY a"), all);
    EXPECT_EQ(db->Execute("SELECT a FROM h WHERE b = 2 ORDER BY a"), probed);
    ASSERT_EQ(db->Execute("INSERT INTO h VALUES (9999, 2)").substr(0, 8), "INSERTED");
    EXPECT_NE(db->Execute("SELECT a FROM h WHERE b = 2 ORDER BY a").find("9999"),
              std::string::npos);
}

// ---- The slot release (DN-R2; DD-S4's driver, DN-S2) ----------------------

// Every step the driver owes, run to the end as core 0's tick would.
exec::HeapReleaseCounts ReleaseAll(sim::SimInstance& db) {
    for (int i = 0; i < 100000; ++i) {
        auto owed = db.dispatcher().StepHeapRelease(16);
        EXPECT_TRUE(owed.ok()) << owed.status().message();
        if (!owed.ok() || !owed.value()) break;
    }
    return db.dispatcher().last_heap_release();
}

// A heap's data page count, by the btree's leaf count, which walks a heap's
// chain as a leaf chain.
std::size_t DataPages(sim::SimInstance& db, const std::string& table) {
    auto oid = db.catalog().ResolveRelation("", table, catalog::kNamespacePublic);
    EXPECT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok());
    auto leaves = btree::BtreeLeafCount(db.store(), access.value()->desc_page_id);
    EXPECT_TRUE(leaves.ok());
    return leaves.value();
}

// A grown page admits every key (DN-Q11 (b)): keys named out of order fill
// the pages keys named in order do. Under a `min_key` of the first row's key
// the descending load takes a page a row.
TEST_F(HeapRowidTest, KeysNamedInAnyOrderFillTheirPages) {
    constexpr int kRows = 1200;
    const auto load = [&](const std::string& table, const auto& key_of) {
        Ok("CREATE TABLE " + table + " (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
        for (int i = 0; i < kRows; ++i) {
            Ok("INSERT INTO " + table + " VALUES (" + std::to_string(key_of(i)) + ", 1)",
               "INSERTED");
        }
        EXPECT_EQ(Rows("SELECT COUNT(*) FROM " + table).rows.at(0).at(0), std::to_string(kRows));
        return DataPages(*db_, table);
    };
    const std::size_t ascending = load("up", [](int i) { return i + 1; });
    ASSERT_GT(ascending, 4u) << "the load must grow the heap more than once";
    EXPECT_EQ(load("down", [](int i) { return kRows - i; }), ascending);
    EXPECT_EQ(load("districts", [](int i) { return (i * 7 % 10 + 1) * 100000 + i; }), ascending);
}

TEST_F(HeapRowidTest, ADeletedRowsSlotIsFreedAndTakenAgain) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    Ok("CREATE INDEX hb ON h (b)", "CREATED");
    for (int i = 0; i < 1500; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i % 9) + ")",
           "INSERTED");
    }
    const std::size_t pages = DataPages(*db_, "h");
    Ok("DELETE FROM h WHERE a >= 500 AND a < 1000", "DELETED");
    const exec::HeapReleaseCounts counts = ReleaseAll(*db_);
    EXPECT_EQ(counts.retired, 500u);
    EXPECT_GE(counts.freed, 490u) << "at most one slot a leaf of each index stays named";
    EXPECT_EQ(counts.retired, counts.freed + counts.named);
    for (int i = 0; i < 400; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(10000 + i) + ", 7)", "INSERTED");
    }
    EXPECT_EQ(DataPages(*db_, "h"), pages) << "the inserts took the freed slots";
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM h").rows.at(0).at(0), "1400");
    EXPECT_TRUE(Rows("SELECT a FROM h WHERE a >= 500 AND a < 1000").rows.empty());
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b = 7"),
              Sorted("SELECT a FROM h WHERE b + 0 = 7"));
}

// A job judges the entries of the slots it frees alone (AUDIT_001 13-3): an old
// entry of a live row whose key moved waits for the one job in
// `kWholePurgeEvery` that judges every entry.
TEST_F(HeapRowidTest, AReleaseJudgesItsOwnSlotsEntriesAndEveryEntryOnceInSixteenJobs) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    Ok("CREATE INDEX hb ON h (b)", "CREATED");
    for (int i = 0; i < 200; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i) + ")",
           "INSERTED");
    }
    const std::size_t pages = DataPages(*db_, "h");
    int victim = 50;
    const auto one_job = [&] {
        Ok("DELETE FROM h WHERE a = " + std::to_string(victim++), "DELETED");
        const exec::HeapReleaseCounts counts = ReleaseAll(*db_);
        EXPECT_EQ(counts.freed, 1u);
        return counts.removed;
    };
    EXPECT_EQ(one_job(), 2u) << "the row's entry in each of the two indexes";
    Ok("UPDATE h SET b = b + 1000 WHERE a >= 100 AND a < 110", "UPDATED");
    for (std::uint32_t job = 1; job < exec::HeapSpace::kWholePurgeEvery; ++job) {
        EXPECT_EQ(one_job(), 2u) << "job " << job << " judged a live row's entry";
    }
    EXPECT_EQ(one_job(), 12u) << "the whole job takes the ten moved keys' old entries";
    for (int i = 0; i < 17; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(5000 + i) + ", 104)", "INSERTED");
    }
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b = 104"), Sorted("SELECT a FROM h WHERE b + 0 = 104"));
    EXPECT_EQ(Sorted("SELECT a FROM h WHERE b = 1104"), (std::vector<std::string>{"104"}));
    EXPECT_EQ(DataPages(*db_, "h"), pages) << "the inserts took the freed slots";
}

// A declared Keystone's tombstone is retired by the release as a hidden
// one's is - a deleted key is free (KEY-AA-001-S3) - and a rolled-back
// insert's slot is freed.
TEST_F(HeapRowidTest, ADeclaredKeystonesTombstoneIsRetiredAndARolledBackSlotIsFreed) {
    Ok("CREATE TABLE p (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int i = 1; i <= 50; ++i) {
        Ok("INSERT INTO p VALUES (" + std::to_string(i) + ", " + std::to_string(i) + ")",
           "INSERTED");
    }
    Ok("DELETE FROM p WHERE id <= 10", "DELETED");
    Ok("BEGIN", "BEGIN");
    for (int i = 100; i < 120; ++i) {
        Ok("INSERT INTO p VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
    }
    Ok("ROLLBACK", "ROLLBACK");
    const exec::HeapReleaseCounts counts = ReleaseAll(*db_);
    // A deleted key is free, so a declared Keystone's tombstone is the
    // release's as a hidden one's is (KEY-AA-001-S3).
    EXPECT_EQ(counts.retired, 10u) << "a declared Keystone's tombstone was kept by the release";
    EXPECT_EQ(counts.freed + counts.named, 30u) << "the tombstones' and the rolled-back slots";
    EXPECT_GE(counts.freed, 28u);
    // The key the release freed is named again as any absent key is.
    Ok("INSERT INTO p VALUES (3, 33)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM p WHERE id = 3").rows,
              (std::vector<std::vector<std::string>>{{"33"}}));
    Ok("INSERT INTO p VALUES (110, 1)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM p WHERE id = 110").rows,
              (std::vector<std::vector<std::string>>{{"1"}}));
}

// **A tombstone the release could not yet retire is asked again.** The
// delete queues its relation while its deleter is still in flight, and an
// older reader holds the horizon past it; a job that ran then found every
// tombstone owed and ended, and nothing queued the relation again, so the
// rows' slots stayed taken for good - here an explicit transaction's
// delete and a reader's view. A job that defers one queues its relation
// again.
TEST_F(HeapRowidTest, ATombstoneTheReleaseHadToDeferIsReleasedLater) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    for (int i = 0; i < 300; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", " + std::to_string(i) + ")",
           "INSERTED");
    }
    // Delete-marked slots no job has retired yet.
    const auto tombstones = [&]() {
        auto oid = db_->catalog().ResolveRelation("", "h", catalog::kNamespacePublic);
        EXPECT_TRUE(oid.ok());
        auto access = db_->catalog().InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok());
        int marked = 0;
        for (PageId at = access.value()->desc_page_id; at != kInvalidPageId;) {
            auto ref = db_->store().GetForRead(at);
            EXPECT_TRUE(ref.ok());
            if (!ref.ok()) return -1;
            heap::PageView page(ref.value().bytes());
            for (std::uint16_t i = 0; i < page.slot_count(); ++i) {
                auto tuple = page.ReadTuple(i);
                if (tuple.ok() && tuple.value().deleted) ++marked;
            }
            at = page.next_page_id();
        }
        return marked;
    };
    const auto steps = [&](int n) {
        for (int i = 0; i < n; ++i) {
            auto owed = db_->dispatcher().StepHeapRelease(16);
            ASSERT_TRUE(owed.ok()) << owed.status().message();
        }
    };
    // In flight: the deleter is not yet resolved when the job runs.
    Ok("BEGIN", "BEGIN");
    Ok("DELETE FROM h WHERE a >= 50 AND a < 100", "DELETED");
    steps(50);
    Ok("COMMIT", "COMMIT");
    ReleaseAll(*db_);
    EXPECT_EQ(tombstones(), 0) << "a delete committed after the job ran is never retired";

    // An older reader's view: the horizon holds the deleter.
    Session reader;
    ASSERT_EQ(db_->dispatcher().Dispatch("BEGIN ISOLATION LEVEL REPEATABLE READ", &reader).response.rfind("BEGIN", 0),
              0u);
    const std::string before = db_->dispatcher().Dispatch("SELECT COUNT(*) FROM h", &reader).response;
    Ok("DELETE FROM h WHERE a >= 150 AND a < 200", "DELETED");
    steps(50);
    EXPECT_EQ(tombstones(), 50) << "retired under a reader that sees them";
    EXPECT_EQ(db_->dispatcher().Dispatch("SELECT COUNT(*) FROM h", &reader).response, before);
    ASSERT_EQ(db_->dispatcher().Dispatch("COMMIT", &reader).response.rfind("COMMIT", 0), 0u);
    ReleaseAll(*db_);
    EXPECT_EQ(tombstones(), 0) << "a tombstone a reader held is never retired once it ends";
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM h").rows.at(0).at(0), "200");
}

// **A rolled-back insert alone queues its relation**: a rollback's
// compensation retiring a heap slot reports it (`TransactionManager`'s
// heap-retire observer, `HeapSpace::NoteDead`), so its slots are released
// with no later delete on the relation; a mount queues every heap.
// A job that fails is asked again after a growing wait, and one failure is
// returned once; the relation is released once the cause is gone (AUDIT_001
// 13-6).
TEST_F(HeapRowidTest, AReleaseThatFailsWaitsAndSaysItOnce) {
    Ok("CREATE TABLE h (a int64, b int64) HEAP", "CREATED");
    for (int i = 0; i < 100; ++i) {
        Ok("INSERT INTO h VALUES (" + std::to_string(i) + ", 1)", "INSERTED");
    }
    ReleaseAll(*db_);
    Ok("DELETE FROM h WHERE a < 50", "DELETED");
    auto oid = db_->catalog().ResolveRelation("", "h", catalog::kNamespacePublic);
    ASSERT_TRUE(oid.ok());
    auto access = db_->catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    const PageId head = access.value()->desc_page_id;
    const auto set_type = [&](PageType type) {
        auto ref = db_->store().Get(head);
        ASSERT_TRUE(ref.ok());
        ref.value().bytes()[storage::kPageTypeOffset] = static_cast<std::byte>(type);
    };
    set_type(PageType::kHeap);  // no data page of the relation: every job fails at it
    int told = 0;
    const std::uint64_t hits = db_->store().pool_counters().hits;
    for (int i = 0; i < 1000; ++i) {
        auto stepped = db_->dispatcher().StepHeapRelease(16);
        if (!stepped.ok()) {
            ++told;
        } else {
            EXPECT_TRUE(stepped.value()) << "the relation is still owed at step " << i;
        }
    }
    EXPECT_EQ(told, 1);
    EXPECT_LT(db_->store().pool_counters().hits - hits, 1000u) << "a job ran at every step";
    set_type(PageType::kHeapData);
    // All but one: a leaf's first entry keeps its slot (DD-Q3 (a)).
    EXPECT_GE(ReleaseAll(*db_).freed, 49u);
}

TEST_F(HeapRowidTest, ARolledBackInsertAloneQueuesItsRelation) {
    Ok("CREATE TABLE p (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int i = 1; i <= 50; ++i) {
        Ok("INSERT INTO p VALUES (" + std::to_string(i) + ", " + std::to_string(i) + ")",
           "INSERTED");
    }
    Ok("BEGIN", "BEGIN");
    for (int i = 100; i < 120; ++i) {
        Ok("INSERT INTO p VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
    }
    Ok("ROLLBACK", "ROLLBACK");
    auto owed = db_->dispatcher().StepHeapRelease(16);
    ASSERT_TRUE(owed.ok()) << owed.status().message();
    EXPECT_TRUE(owed.value()) << "the rollback queued nothing";
    const exec::HeapReleaseCounts counts = ReleaseAll(*db_);
    EXPECT_EQ(counts.freed + counts.named, 20u);
}

// A release reads its relation whole, and the queued relations take their
// steps in turn: a small one's slots do not wait for a large one's job.
TEST_F(HeapRowidTest, ASmallRelationsReleaseDoesNotWaitForALargeOnes) {
    Ok("CREATE TABLE big (id int64 PRIMARY KEY, v varchar(1000)) HEAP", "CREATED");
    Ok("CREATE TABLE small (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int i = 1; i <= 400; ++i) {
        Ok("INSERT INTO big VALUES (" + std::to_string(i) + ", 'x')", "INSERTED");
    }
    for (int i = 1; i <= 20; ++i) {
        Ok("INSERT INTO small VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
    }
    ReleaseAll(*db_);
    Ok("DELETE FROM big WHERE id = 5", "DELETED");
    Ok("DELETE FROM big WHERE id = 6", "DELETED");
    Ok("DELETE FROM small WHERE id = 5", "DELETED");
    // A page a step: big's job alone is over fifty.
    int steps = 0;
    for (; steps < 1000; ++steps) {
        auto owed = db_->dispatcher().StepHeapRelease(1);
        ASSERT_TRUE(owed.ok()) << owed.status().message();
        ASSERT_TRUE(owed.value());
        if (db_->dispatcher().last_heap_release().freed == 1) break;
    }
    EXPECT_LT(steps, 30);
    Ok("INSERT INTO small VALUES (21, 0)", "INSERTED");
    ReleaseAll(*db_);
    EXPECT_EQ(db_->dispatcher().last_heap_release().freed, 2u) << "big's own slots";
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM small").rows.at(0).at(0), "20");
}

// Two jobs live at once: one relation dropped between its steps, the other
// deleted from again during its own job. The drop ends its job alone, and
// both deletes' slots are freed.
TEST_F(HeapRowidTest, ADropAndADeleteBetweenTwoLiveReleasesStepsAreBothHonoured) {
    for (const std::string name : {"gone", "kept"}) {
        Ok("CREATE TABLE " + name + " (id int64 PRIMARY KEY, v varchar(1000)) HEAP", "CREATED");
        for (int i = 1; i <= 200; ++i) {
            Ok("INSERT INTO " + name + " VALUES (" + std::to_string(i) + ", 'x')", "INSERTED");
        }
    }
    ReleaseAll(*db_);
    Ok("DELETE FROM gone WHERE id = 5", "DELETED");
    Ok("DELETE FROM kept WHERE id = 5", "DELETED");
    for (int step = 0; step < 6; ++step) {
        auto owed = db_->dispatcher().StepHeapRelease(1);
        ASSERT_TRUE(owed.ok()) << owed.status().message();
        ASSERT_TRUE(owed.value());
    }
    Ok("DROP TABLE gone", "DROPPED");
    // On a page its job has passed, and not its leaf's first entry (KG-401).
    Ok("DELETE FROM kept WHERE id = 3", "DELETED");
    Ok("DELETE FROM kept WHERE id = 4", "DELETED");
    for (int step = 0; step < 5000; ++step) {
        auto owed = db_->dispatcher().StepHeapRelease(1);
        ASSERT_TRUE(owed.ok()) << owed.status().message();
        ASSERT_TRUE(owed.value());
        if (db_->dispatcher().last_heap_release().freed == 1) break;
    }
    EXPECT_EQ(db_->dispatcher().last_heap_release().freed, 1u) << "the slot of row 5";
    EXPECT_EQ(ReleaseAll(*db_).freed, 2u) << "the slots of rows 3 and 4";
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM kept").rows.at(0).at(0), "197");
}

// The Keystone entries of deleted keys go a turn or two of the tick after
// their `DELETE`, no release run: every one no reader is owed but a leaf's
// first, and none while a reader is, nor a rolled-back delete's.
TEST_F(HeapRowidTest, DeletedKeysEntriesGoAheadOfTheRelease) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int i = 1; i <= 60; ++i) {
        Ok("INSERT INTO q VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
    }
    ReleaseAll(*db_);
    db_->dispatcher().heap_space().SetDeadRun(1);
    const auto ticks = [&](std::uint32_t n) {
        std::uint64_t removed = 0;
        for (; n > 0; --n) {
            auto one = db_->dispatcher().PurgeDeadHeapKeys();
            EXPECT_TRUE(one.ok()) << one.status().message();
            if (one.ok()) removed += one.value();
        }
        return removed;
    };
    // Three turns: whatever was noted before the call has been handed out.
    const auto turns = [&] { return ticks(3 * exec::HeapSpace::kDeadKeyTurn); };
    EXPECT_EQ(turns(), 0u);
    // Keys apart and together, the leaf's first among them.
    for (int id : {1, 2, 3, 10, 30, 31, 60}) {
        Ok("DELETE FROM q WHERE id = " + std::to_string(id), "DELETED");
    }
    EXPECT_EQ(ticks(exec::HeapSpace::kDeadKeyTurn), 0u) << "no key before it is a turn old";
    EXPECT_EQ(turns(), 6u) << "all but the leaf's first entry";
    EXPECT_EQ(turns(), 0u);
    // Every key by the index, before any release: the live ones all stand.
    const std::set<int> dead = {1, 2, 3, 10, 30, 31, 60};
    for (int id = 1; id <= 60; ++id) {
        EXPECT_EQ(Rows("SELECT v FROM q WHERE id = " + std::to_string(id)).rows.size(),
                  dead.contains(id) ? 0u : 1u)
            << id;
    }
    EXPECT_EQ(Rows("SELECT id FROM q WHERE id >= 1 AND id < 6").rows.size(), 2u);
    EXPECT_EQ(Rows("SELECT id FROM q ORDER BY id LIMIT 1").rows.at(0).at(0), "4");
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM q").rows.at(0).at(0), "53");
    // The key is free, and its new row is found by it.
    Ok("INSERT INTO q VALUES (30, 7)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM q WHERE id = 30").rows.at(0).at(0), "7");
    // The release that retires the old row's slot leaves the new one alone.
    EXPECT_EQ(ReleaseAll(*db_).freed, 6u);
    EXPECT_EQ(Rows("SELECT v FROM q WHERE id = 30").rows.at(0).at(0), "7");
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM q").rows.at(0).at(0), "54");

    // A key named again before its run goes: its new row's entry stands,
    // whatever became of the old one's, and its deleted neighbour's goes.
    Ok("DELETE FROM q WHERE id = 40", "DELETED");
    Ok("DELETE FROM q WHERE id = 41", "DELETED");
    Ok("INSERT INTO q VALUES (40, 8)", "INSERTED");
    EXPECT_GE(turns(), 1u);
    EXPECT_EQ(Rows("SELECT v FROM q WHERE id = 40").rows.at(0).at(0), "8");
    EXPECT_EQ(Rows("SELECT v FROM q WHERE id = 41").rows.size(), 0u);
    EXPECT_NE(db_->Execute("INSERT INTO q VALUES (40, 9)").rfind("INSERTED", 0), 0u);
    ReleaseAll(*db_);
    EXPECT_EQ(Rows("SELECT v FROM q WHERE id = 40").rows.at(0).at(0), "8");

    // An open delete's entry serves its row, and so once it is rolled back.
    Ok("BEGIN", "BEGIN");
    Ok("DELETE FROM q WHERE id = 20", "DELETED");
    EXPECT_EQ(turns(), 0u);
    Ok("ROLLBACK", "ROLLBACK");
    EXPECT_EQ(turns(), 0u);
    EXPECT_EQ(Rows("SELECT id FROM q WHERE id = 20").rows.size(), 1u);

    // A reader's: the entry stands while its snapshot is older than the
    // delete, which reads the row by it.
    Session reader;
    ASSERT_EQ(db_->dispatcher()
                  .Dispatch("BEGIN ISOLATION LEVEL REPEATABLE READ", &reader)
                  .response.rfind("BEGIN", 0),
              0u);
    const std::string before =
        db_->dispatcher().Dispatch("SELECT v FROM q WHERE id = 25", &reader).response;
    Ok("DELETE FROM q WHERE id = 25", "DELETED");
    EXPECT_EQ(turns(), 0u);
    EXPECT_EQ(db_->dispatcher().Dispatch("SELECT v FROM q WHERE id = 25", &reader).response,
              before);
    EXPECT_NE(before, db_->dispatcher().Dispatch("SELECT v FROM q WHERE id = 25").response);
    ASSERT_EQ(db_->dispatcher().Dispatch("COMMIT", &reader).response.rfind("COMMIT", 0), 0u);

    // A dropped relation's notes name nothing.
    Ok("DELETE FROM q WHERE id = 21", "DELETED");
    Ok("DROP TABLE q", "DROPPED");
    EXPECT_EQ(turns(), 0u);
}

// At the engine's own setting a queue's head goes and scattered deletes stay,
// with a release's job live across it; the head spans index leaves.
TEST_F(HeapRowidTest, OnlyARunOfDeletedKeysGoesAheadOfTheRelease) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int i = 1; i <= 3000; ++i) {
        // A gap in every ten ids: a noted key's neighbour may be no key.
        if (i % 10 != 0) Ok("INSERT INTO q VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
    }
    ReleaseAll(*db_);
    const auto ticks = [&] {
        std::uint64_t removed = 0;
        for (int i = 0; i < 64; ++i) {
            auto one = db_->dispatcher().PurgeDeadHeapKeys();
            EXPECT_TRUE(one.ok()) << one.status().message();
            if (one.ok()) removed += one.value();
        }
        return removed;
    };
    for (int i = 5; i <= 3000; i += 40) {
        Ok("DELETE FROM q WHERE id = " + std::to_string(i), "DELETED");
    }
    EXPECT_EQ(ticks(), 0u) << "scattered: 75 in three thousand ids";
    for (int step = 0; step < 3; ++step) {
        auto owed = db_->dispatcher().StepHeapRelease(1);
        ASSERT_TRUE(owed.ok()) << owed.status().message();
        ASSERT_TRUE(owed.value());
    }
    Ok("DELETE FROM q WHERE id <= 1500", "DELETED");
    const std::uint64_t removed = ticks();
    EXPECT_GT(removed, 1200u);
    EXPECT_LE(removed, 1350u) << "the keys deleted at the head";
    for (int i = 1; i <= 3000; ++i) {
        const bool live = i > 1500 && i % 10 != 0 && i % 40 != 5;
        ASSERT_EQ(Rows("SELECT v FROM q WHERE id = " + std::to_string(i)).rows.size(),
                  live ? 1u : 0u)
            << i;
    }
    EXPECT_EQ(Rows("SELECT id FROM q ORDER BY id LIMIT 1").rows.at(0).at(0), "1501");
    ReleaseAll(*db_);
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM q").rows.at(0).at(0), "1313");
    Ok("INSERT INTO q VALUES (7, 9)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM q WHERE id = 7").rows.at(0).at(0), "9");
}

// A locking window's walk starts past the keys the walks before it found owed
// to nobody, and never past a row: not one inserted into that range, nor one
// an open delete, a rolled-back one or an older snapshot still owes a reader.
TEST_F(HeapRowidTest, AQueuesDeadHeadIsCrossedOnceAndHidesNoRow) {
    Ok("CREATE TABLE q (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int i = 101; i <= 400; ++i) {
        Ok("INSERT INTO q VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
    }
    const auto named = db_->catalog().FindTableOidByName(catalog::kNamespacePublic, "q");
    ASSERT_TRUE(named.ok()) << named.status().message();
    const std::uint64_t oid = named.value();
    const auto head = [&] { return db_->dispatcher().heap_space().EnterWindow(oid, 1).from; };
    // The window's first key, in a transaction of its own or the open one.
    const auto first = [&](const std::string& low = "1", bool open = false) {
        if (!open) Ok("BEGIN", "BEGIN");
        const auto rows = Rows("SELECT id FROM q WHERE id >= " + low +
                               " AND id <= 100000 ORDER BY id LIMIT 1 FOR UPDATE").rows;
        if (!open) Ok("COMMIT", "COMMIT");
        return rows.empty() ? std::string("none") : rows.at(0).at(0);
    };
    const auto remove = [&](const std::string& which) {
        Ok("DELETE FROM q WHERE " + which, "DELETED");
    };
    EXPECT_EQ(first(), "101");
    EXPECT_EQ(head(), 101u) << "the gap below the first row";
    remove("id < 300");
    EXPECT_EQ(first(), "300");
    EXPECT_EQ(head(), 300u);
    EXPECT_EQ(first(), "300");

    // Into the head: at its low end, inside it, at a key it held.
    for (const std::string id : {"299", "150", "2", "1"}) {
        Ok("INSERT INTO q VALUES (" + id + ", 1)", "INSERTED");
        EXPECT_EQ(first(), id);
    }
    EXPECT_EQ(first("2"), "2");
    EXPECT_EQ(first("3"), "150");
    remove("id < 300");
    EXPECT_EQ(first(), "300");
    EXPECT_EQ(head(), 300u);

    // An open delete's row stops the head, and stands if it is rolled back.
    Ok("BEGIN", "BEGIN");
    remove("id = 300");
    EXPECT_EQ(first("1", /*open=*/true), "301") << "to the transaction that deleted it";
    EXPECT_EQ(head(), 300u);
    Ok("ROLLBACK", "ROLLBACK");
    EXPECT_EQ(first(), "300");

    // An older snapshot's rows stop it until the snapshot ends.
    Session reader;
    CommandDispatcher& d = db_->dispatcher();
    ASSERT_EQ(d.Dispatch("BEGIN ISOLATION LEVEL REPEATABLE READ", &reader).response.rfind("BEGIN", 0),
              0u);
    ASSERT_NE(d.Dispatch("SELECT v FROM q WHERE id = 310", &reader).response.find("0"),
              std::string::npos);
    remove("id <= 310");
    EXPECT_EQ(first(), "311");
    EXPECT_EQ(head(), 300u);
    ASSERT_EQ(d.Dispatch("COMMIT", &reader).response.rfind("COMMIT", 0), 0u);
    EXPECT_EQ(first(), "311");
    EXPECT_EQ(head(), 311u);

    // An insert into the head that is rolled back: the head is cut at it, and
    // the next walk crosses what it left.
    Ok("BEGIN", "BEGIN");
    Ok("INSERT INTO q VALUES (150, 1)", "INSERTED");
    EXPECT_EQ(first("1", /*open=*/true), "150");
    Ok("ROLLBACK", "ROLLBACK");
    EXPECT_EQ(first(), "311");
    EXPECT_EQ(first(), "311");

    // The slots freed and used again, and the whole queue consumed.
    ReleaseAll(*db_);
    remove("id > 0");
    EXPECT_EQ(first(), "none");
    ReleaseAll(*db_);
    Ok("INSERT INTO q VALUES (305, 2)", "INSERTED");
    EXPECT_EQ(first(), "305");
}

// A key's dead entry and its live row's can lie on both sides of the cut a
// window's run ends on (16 entries, then 32), wherever the queue's head puts
// them.
TEST_F(HeapRowidTest, AWindowFindsTheRowWhoseKeysEntriesItsRunCuts) {
    for (int dead = 11; dead <= 50; ++dead) {
        const std::string q = "q" + std::to_string(dead), key = std::to_string(dead + 1);
        Ok("CREATE TABLE " + q + " (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
        for (int i = 1; i <= dead + 2; ++i) {
            Ok("INSERT INTO " + q + " VALUES (" + std::to_string(i) + ", 0)", "INSERTED");
        }
        Ok("DELETE FROM " + q + " WHERE id <= " + key, "DELETED");
        Ok("INSERT INTO " + q + " VALUES (" + key + ", 9)", "INSERTED");
        for (int again = 0; again < 2; ++again) {
            Ok("BEGIN", "BEGIN");
            const auto rows = Rows("SELECT v FROM " + q +
                                   " WHERE id >= 1 ORDER BY id LIMIT 1 FOR UPDATE").rows;
            Ok("COMMIT", "COMMIT");
            ASSERT_EQ(rows.size(), 1u) << dead;
            EXPECT_EQ(rows.at(0).at(0), "9") << dead << " dead keys below, window " << again;
        }
    }
}

// A deleted row's tuple keeps its key in its slot after the release took its
// index entry, and the key's next row is placed elsewhere: a core that located
// the first one is not answered by it.
TEST_F(HeapRowidTest, AHintAtADeadTupleDoesNotHideTheKeysNextRow) {
    Ok("CREATE TABLE t (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    for (int steps = 0; steps <= 6; ++steps) {
        const std::string id = std::to_string(steps + 1), at = " WHERE id = " + id;
        Ok("INSERT INTO t VALUES (" + id + ", 1), (" + id + "00, 1)", "INSERTED");
        ASSERT_EQ(Sorted("SELECT v FROM t" + at), std::vector<std::string>{"1"});  // the hint
        Ok("DELETE FROM t" + at, "DELETED");
        for (int i = 0; i < steps; ++i) {
            ASSERT_TRUE(db_->dispatcher().StepHeapRelease(16).ok());
        }
        Ok("INSERT INTO t VALUES (" + id + ", 2)", "INSERTED");
        EXPECT_EQ(Sorted("SELECT v FROM t" + at), std::vector<std::string>{"2"})
            << steps << " release steps after the delete";
        Ok("UPDATE t SET v = 3" + at, "UPDATED");
        EXPECT_EQ(Sorted("SELECT v FROM t" + at), std::vector<std::string>{"3"});
        Refused("INSERT INTO t VALUES (" + id + ", 4)", "already");
    }
    // The core that placed the next row knew no hint, and this one's is the
    // tombstone, whose entry is gone and whose slot still holds it.
    Ok("CREATE TABLE u (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    Ok("INSERT INTO u VALUES (1, 1), (2, 1), (3, 1)", "INSERTED");
    ASSERT_EQ(Sorted("SELECT v FROM u WHERE id = 2"), std::vector<std::string>{"1"});
    const auto oid = db_->catalog().FindTableOidByName(catalog::kNamespacePublic, "u");
    ASSERT_TRUE(oid.ok());
    auto access = db_->catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    const std::shared_ptr<heap::RowidHints> stale = std::move(access.value()->rowid_hints);
    ASSERT_NE(stale, nullptr);
    ASSERT_TRUE(stale->Find(2).has_value());
    db_->dispatcher().heap_space().SetDeadRun(1);
    Ok("DELETE FROM u WHERE id = 2", "DELETED");
    std::uint64_t purged = 0;
    for (int i = 0; i < 16; ++i) {
        auto one = db_->dispatcher().PurgeDeadHeapKeys();
        ASSERT_TRUE(one.ok()) << one.status().message();
        purged += one.value();
    }
    ASSERT_EQ(purged, 1u);
    Ok("INSERT INTO u VALUES (2, 7)", "INSERTED");
    access = db_->catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    access.value()->rowid_hints = stale;
    EXPECT_EQ(Sorted("SELECT v FROM u WHERE id = 2"), std::vector<std::string>{"7"});
}

// Free slots are kept a word for 64 of them, and given back lowest first
// (AUDIT_001 13-7).
TEST(HeapSpaceTest, FreeSlotsCostAWordForSixtyFour) {
    exec::HeapSpace space;
    constexpr int kPages = 10;
    constexpr int kSlots = 200;
    std::size_t allocations = 0;
    {
        test_support::CountAllocations counting;
        for (int again = 0; again < 2; ++again) {
            for (PageId page = 100; page < 100 + kPages; ++page) {
                for (std::uint16_t slot = 0; slot < kSlots; ++slot) {
                    space.AddFree(7, heap::Rowid{page, slot});
                }
            }
        }
        allocations = test_support::g_allocations;
    }
    EXPECT_LT(allocations, 100u) << "one allocation a slot";
    for (PageId page = 100; page < 100 + kPages; ++page) {
        for (std::uint16_t slot = 0; slot < kSlots; ++slot) {
            const auto taken = space.TakeFree(7);
            ASSERT_TRUE(taken.has_value());
            ASSERT_EQ(*taken, (heap::Rowid{page, slot}));
        }
    }
    EXPECT_FALSE(space.TakeFree(7).has_value());
}

// A hint table is as large as the keys met ask for, and finds a key again
// after it grew (AUDIT_001 21-6).
TEST(RowidHintsTest, TheTableGrowsWithTheKeysItHolds) {
    heap::RowidHints hints;
    for (std::uint64_t key = 1; key <= 100; ++key) hints.Set(key, key << 16);
    EXPECT_EQ(hints.bytes(), 4096u);
    for (std::uint64_t key = 1; key <= 200'000; ++key) {
        hints.Set(key, key << 16 | 3);
        const auto found = hints.Find(key);
        ASSERT_TRUE(found.has_value()) << key;
        ASSERT_EQ(*found, key << 16 | 3);
    }
    EXPECT_EQ(hints.bytes(), std::size_t{1} << 20);
}

// The heap space's own rules: an insert noted while a walk is under way
// refuses its range, ranges that meet become one, and an insert cuts one.
TEST(HeapSpaceTest, ADeadHeadYieldsToAnInsertNotedBesideTheWalk) {
    exec::HeapSpace space;
    space.NoteInserted(7, 5);  // no window yet: nothing to tell
    EXPECT_EQ(space.EnterWindow(7, 1).from, 1u);
    auto w = space.EnterWindow(7, 1);
    space.NoteInserted(7, 20);
    space.PassDead(7, 1, 30, w.inserts);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 1u) << "20 is inside";
    space.PassDead(7, 1, 20, w.inserts);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 20u) << "20 is just past it";
    w = space.EnterWindow(7, 50);
    space.PassDead(7, 50, 60, w.inserts);
    EXPECT_EQ(space.EnterWindow(7, 49).from, 49u);
    EXPECT_EQ(space.EnterWindow(7, 59).from, 60u);
    space.PassDead(7, 10, 50, w.inserts);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 60u) << "one range of the three";
    space.NoteInserted(7, 40);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 40u);
    EXPECT_EQ(space.EnterWindow(7, 45).from, 45u);
    space.NoteInserted(7, 1);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 1u);
    // More inserts than are remembered: nothing can be told apart.
    w = space.EnterWindow(7, 1);
    space.NoteInserted(7, 20);
    for (std::uint64_t k = 1000; k < 1200; ++k) space.NoteInserted(7, k);
    space.PassDead(7, 1, 30, w.inserts);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 1u);
    // A relation gone leaves no range to a walk that ends late.
    space.Forget(7);
    space.PassDead(7, 1, 30, w.inserts);
    EXPECT_EQ(space.EnterWindow(7, 1).from, 1u);
}

TEST(HeapRowidCrashTest, AReleasedAndReusedSlotReplays) {
    auto created = sim::SimInstance::Create(WithLocks());
    ASSERT_TRUE(created.ok()) << created.status().message();
    std::unique_ptr<sim::SimInstance> db = std::move(created.value());
    ASSERT_EQ(db->Execute("CREATE TABLE h (a int64, b varchar) HEAP").substr(0, 7), "CREATED");
    ASSERT_EQ(db->Execute("CREATE INDEX ha ON h (a)").substr(0, 7), "CREATED");
    for (int i = 0; i < 600; ++i) {
        ASSERT_EQ(db->Execute("INSERT INTO h VALUES (" + std::to_string(i) + ", '" +
                              std::string(40, static_cast<char>('a' + i % 26)) + "')")
                      .substr(0, 8),
                  "INSERTED");
    }
    ASSERT_EQ(db->Execute("DELETE FROM h WHERE a >= 100 AND a < 300").substr(0, 7), "DELETED");
    const exec::HeapReleaseCounts counts = ReleaseAll(*db);
    ASSERT_GT(counts.freed, 0u);
    for (int i = 0; i < 150; ++i) {
        ASSERT_EQ(db->Execute("INSERT INTO h VALUES (" + std::to_string(5000 + i) + ", 'new')")
                      .substr(0, 8),
                  "INSERTED");
    }
    const std::string all = db->Execute("SELECT a, b FROM h ORDER BY a");
    const std::string probed = db->Execute("SELECT b FROM h WHERE a = 5100");
    ASSERT_EQ(probed, "b\\nnew");
    db->Crash();
    ASSERT_TRUE(db->Reboot().ok());
    EXPECT_EQ(db->Execute("SELECT a, b FROM h ORDER BY a"), all);
    EXPECT_EQ(db->Execute("SELECT b FROM h WHERE a = 5100"), probed);
    EXPECT_TRUE(testing_view::ReadViewText(db->Execute("SELECT a FROM h WHERE a = 150"))
                    .rows.empty());
}

}  // namespace
}  // namespace kds::server
