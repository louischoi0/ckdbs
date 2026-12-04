#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"
#include "kds/wire/error_registry.hpp"
#include "lock_family_fixture.hpp"
#include "view_text.hpp"

// **A deleted key named again** (KEY-AA-001-S2,
// `instructions/v3.6.0/workorder-key-aa-001-key-rebound-and-updated.md`;
// the cells are `key-aa-001-s1-proof.md` §9's X1 to X14 and X25's second
// half, each named by its id).
//
// On a btree a named `INSERT` that meets a tombstone whose deleter has
// decided is placed as the slot's next version (Q1 (b), rules IO-1 to IO-8):
// the undo record that links it restores the slot's whole version state -
// writer, link, delete flag, bytes - so a reader between the delete and the
// insert reads no row and a reader older than the delete reads the deleted
// row. On a heap whose Keystone is declared the `INSERT` retires the
// tombstone itself once every reader is past the delete, and is refused
// until then (Q12 (a)).
//
// The crash cells (X5, X12) are `key_rebind_crash_test.cpp`'s and
// `recovery_undo_test.cpp`'s.

namespace kds::server {
namespace {

bool Starts(const std::string& s, std::string_view prefix) { return s.rfind(prefix, 0) == 0; }

// Whether a `SELECT` reply carries the row `row` ("5,1"), whole: the reply
// is a header and one line a row, joined by an escaped newline.
bool HasRow(const std::string& reply, const std::string& row) {
    const std::string line = "\\n" + row;
    for (std::size_t at = reply.find(line); at != std::string::npos;
         at = reply.find(line, at + 1)) {
        const std::size_t end = at + line.size();
        if (end == reply.size() || reply.compare(end, 2, "\\n") == 0) return true;
    }
    return false;
}
// Whether the reply carries any row keyed `id`.
bool HasKey(const std::string& reply, std::uint64_t id) {
    return reply.find("\\n" + std::to_string(id) + ",") != std::string::npos;
}

// The slot's whole version state: what an insert over a tombstone must put
// back when it rolls back.
struct SlotState {
    std::uint64_t trx_id = 0;
    std::uint64_t undo_ptr = 0;
    bool deleted = false;
    std::vector<std::byte> bytes;
    bool operator==(const SlotState&) const = default;
};

// ---- One core, sessions, no lock table ------------------------------------
//
// A transaction manager behind the dispatcher and a Cabin store beside it.
// No lock table: every borrow is granted, so a cell here never waits - the
// waits are `KeyRebindWaitTest`'s.
class KeyRebindTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok());
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        cabins_.emplace(stats::CabinLimits{});
        d_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                   /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                   exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                   /*access_statistics=*/true, &*cabins_, &*mgr_);
        Ok("CREATE TABLE k (id int64, v int64) BTREE");
        Ok("INSERT INTO k VALUES (5, 1)");
        Ok("INSERT INTO k VALUES (9, 1)");
    }

    std::string Run(const std::string& sql, Session* s = nullptr) {
        return d_->Dispatch(sql, s).response;
    }
    void Ok(const std::string& sql, Session* s = nullptr) {
        const std::string reply = Run(sql, s);
        ASSERT_FALSE(Starts(reply, "ERR")) << sql << " -> " << reply;
    }
    // A REPEATABLE READ transaction whose snapshot is minted here.
    void BeginRepeatableRead(Session& s) {
        Ok("SET ISOLATION LEVEL REPEATABLE READ", &s);
        Ok("BEGIN", &s);
        Ok("SELECT * FROM k", &s);
    }

    SlotState SlotOf(const std::string& table, std::uint64_t key) {
        SlotState out;
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, table);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        if (!oid.ok()) return out;
        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        if (!access.ok()) return out;
        auto at = btree::BtreeLookup(store_, access.value()->desc_page_id, key);
        EXPECT_TRUE(at.ok()) << key << ": " << at.status().message();
        if (!at.ok()) return out;
        auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
        EXPECT_TRUE(tuple.ok()) << tuple.status().message();
        if (!tuple.ok()) return out;
        out.trx_id = tuple.value().trx_id;
        out.undo_ptr = tuple.value().undo_ptr;
        out.deleted = tuple.value().deleted;
        out.bytes.assign(tuple.value().payload.begin(), tuple.value().payload.end());
        return out;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<CommandDispatcher> d_;
};

TEST_F(KeyRebindTest, ADeletedKeyNamedAgainIsPlacedAndReadAsTheNewRow) {
    Ok("DELETE FROM k WHERE id = 5");
    const std::string again = Run("INSERT INTO k VALUES (5, 2)");
    ASSERT_TRUE(Starts(again, "INSERTED")) << again;
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,2"));
    const std::string all = Run("SELECT * FROM k");
    EXPECT_TRUE(HasRow(all, "5,2")) << all;
    EXPECT_FALSE(HasRow(all, "5,1")) << all;
    // And again: a tombstone over a rebound row is a tombstone like any.
    Ok("DELETE FROM k WHERE id = 5");
    EXPECT_FALSE(HasKey(Run("SELECT * FROM k"), 5));
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 3)"), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,3"));
    // A live key is still a duplicate.
    const DispatchOutcome live = d_->Dispatch("INSERT INTO k VALUES (5, 4)");
    EXPECT_EQ(live.status.code(), StatusCode::kAlreadyExists) << live.response;
}

// IO-1 where no lock table orders the two: under the leaf's hold the
// deleter is in flight, so the tombstone is not placed over.
TEST_F(KeyRebindTest, IO1ATombstoneWhoseDeleterIsInFlightIsNotPlacedOver) {
    const SlotState live = SlotOf("k", 5);
    Session deleter;
    Ok("BEGIN", &deleter);
    Ok("DELETE FROM k WHERE id = 5", &deleter);
    const SlotState tomb = SlotOf("k", 5);

    const DispatchOutcome early = d_->Dispatch("INSERT INTO k VALUES (5, 2)");
    EXPECT_EQ(early.status.code(), StatusCode::kAlreadyExists) << early.response;
    EXPECT_NE(early.response.find("held by a deleted row whose key is not free yet"),
              std::string::npos)
        << early.response;
    EXPECT_EQ(SlotOf("k", 5), tomb) << "the refused insert wrote the slot";
    Ok("ROLLBACK", &deleter);
    EXPECT_EQ(SlotOf("k", 5).bytes, live.bytes);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,1"))
        << "the delete's rollback did not restore the row an insert was refused over";
}

// X1, REPEATABLE READ: minted between the delete's commit and the insert.
TEST_F(KeyRebindTest, X1AReaderBetweenTheDeleteAndTheInsertReadsNoRowUnderRepeatableRead) {
    Ok("DELETE FROM k WHERE id = 5");
    Session reader;
    BeginRepeatableRead(reader);
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 2)"), "INSERTED"));

    const std::string point = Run("SELECT * FROM k WHERE id = 5", &reader);
    EXPECT_FALSE(HasKey(point, 5))
        << "a reader that saw the delete and not the insert read a row at the key: " << point;
    const std::string walk = Run("SELECT * FROM k", &reader);
    EXPECT_FALSE(HasKey(walk, 5)) << walk;
    EXPECT_TRUE(HasRow(walk, "9,1")) << walk;
    Ok("COMMIT", &reader);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,2"));
}

// X1, READ COMMITTED: the insert undecided, so every statement's view sees
// the delete and not the insert.
TEST_F(KeyRebindTest, X1AReaderBesideAnUndecidedInsertOverATombstoneReadsNoRow) {
    Ok("DELETE FROM k WHERE id = 5");
    Session writer;
    Ok("BEGIN", &writer);
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 2)", &writer), "INSERTED"));

    const std::string point = Run("SELECT * FROM k WHERE id = 5");
    EXPECT_FALSE(HasKey(point, 5)) << "the deleted row, or the undecided one, was read: " << point;
    EXPECT_FALSE(HasKey(Run("SELECT * FROM k"), 5));
    // The writer reads its own row.
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &writer), "5,2"));
    Ok("COMMIT", &writer);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,2"));
}

// X2: minted before the delete, read after the insert committed.
TEST_F(KeyRebindTest, X2AReaderOlderThanTheDeleteReadsTheOldRowAfterTheInsertCommits) {
    Session reader;
    BeginRepeatableRead(reader);
    Ok("DELETE FROM k WHERE id = 5");
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 2)"), "INSERTED"));

    const std::string point = Run("SELECT * FROM k WHERE id = 5", &reader);
    EXPECT_TRUE(HasRow(point, "5,1"))
        << "a reader older than the delete lost the row it is entitled to: " << point;
    EXPECT_FALSE(HasRow(point, "5,2")) << point;
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k", &reader), "5,1"));
    // A second rebind while it reads: still the row before the first delete.
    Ok("DELETE FROM k WHERE id = 5");
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 3)"), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &reader), "5,1"));
    Ok("COMMIT", &reader);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,3"));
}

// X3: X1 and X2 through an index probe, a Cabin's column and the global fold.
TEST_F(KeyRebindTest, X3TheTwoReadersAgreeThroughAnIndexACabinAndTheGlobalFold) {
    Ok("CREATE TABLE x (id int64, a int64, b int64) BTREE");
    Ok("CREATE INDEX xa ON x (a)");
    Ok("CREATE CABIN ON x(b)");
    Ok("INSERT INTO x VALUES (5, 10, 100)");
    Ok("INSERT INTO x VALUES (9, 11, 101)");
    Ok("SELECT * FROM x WHERE b = 100");  // the set, observed before the rebind

    Session before;  // older than the delete
    Ok("SET ISOLATION LEVEL REPEATABLE READ", &before);
    Ok("BEGIN", &before);
    Ok("SELECT * FROM x", &before);
    Ok("DELETE FROM x WHERE id = 5");
    Session between;  // sees the delete, not the insert
    Ok("SET ISOLATION LEVEL REPEATABLE READ", &between);
    Ok("BEGIN", &between);
    Ok("SELECT * FROM x", &between);
    ASSERT_TRUE(Starts(Run("INSERT INTO x VALUES (5, 20, 200)"), "INSERTED"));

    // The index probe.
    EXPECT_TRUE(HasRow(Run("SELECT * FROM x WHERE a = 10", &before), "5,10,100"));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE a = 20", &before), 5));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE a = 10", &between), 5));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE a = 20", &between), 5));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM x WHERE a = 20"), "5,20,200"));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE a = 10"), 5));
    // The Cabin's column.
    EXPECT_TRUE(HasRow(Run("SELECT * FROM x WHERE b = 100", &before), "5,10,100"));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE b = 200", &before), 5));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE b = 100", &between), 5));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE b = 200", &between), 5));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM x WHERE b = 200"), "5,20,200"));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM x WHERE b = 100"), 5));
    // The global fold: two rows, one row, two rows.
    EXPECT_NE(Run("SELECT COUNT(*), SUM(a) FROM x", &before).find("2,21"), std::string::npos)
        << Run("SELECT COUNT(*), SUM(a) FROM x", &before);
    EXPECT_NE(Run("SELECT COUNT(*), SUM(a) FROM x", &between).find("1,11"), std::string::npos)
        << Run("SELECT COUNT(*), SUM(a) FROM x", &between);
    EXPECT_NE(Run("SELECT COUNT(*), SUM(a) FROM x").find("2,31"), std::string::npos)
        << Run("SELECT COUNT(*), SUM(a) FROM x");
}

// X4: the insert rolls back and the slot is the tombstone again.
TEST_F(KeyRebindTest, X4ARolledBackInsertLeavesTheTombstoneWholeAndTheOldReaderItsRow) {
    Session reader;
    BeginRepeatableRead(reader);
    Ok("DELETE FROM k WHERE id = 5");
    const SlotState tomb = SlotOf("k", 5);
    ASSERT_TRUE(tomb.deleted);

    Session writer;
    Ok("BEGIN", &writer);
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 2)", &writer), "INSERTED"));
    const SlotState placed = SlotOf("k", 5);
    EXPECT_FALSE(placed.deleted);
    EXPECT_NE(placed.undo_ptr, 0u)
        << "the row over a tombstone carries no link, so a reader that cannot see its writer "
           "reads no version at all";
    Ok("UPDATE k SET v = 7 WHERE id = 5", &writer);
    Ok("ROLLBACK", &writer);

    EXPECT_EQ(SlotOf("k", 5), tomb)
        << "the rollback did not restore the tombstone's writer, link, flag and bytes";
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &reader), "5,1"));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM k WHERE id = 5"), 5));
    // Free again: the tombstone is one a later insert is placed over.
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 3)"), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &reader), "5,1"));
    Ok("COMMIT", &reader);
}

// A placement the statement takes back (BD-R3 E5): index maintenance fails
// after the slot is written and before anything is logged, and the tombstone
// goes back as it was read.
TEST_F(KeyRebindTest, APlacementTakenBackLeavesTheTombstoneWhole) {
    Session reader;
    BeginRepeatableRead(reader);
    Ok("DELETE FROM k WHERE id = 5");
    const SlotState tomb = SlotOf("k", 5);

    d_->SetAfterPlacementForTest([] { return Status::IoError("index maintenance failed"); });
    const DispatchOutcome failed = d_->Dispatch("INSERT INTO k VALUES (5, 2)");
    d_->SetAfterPlacementForTest(nullptr);
    EXPECT_EQ(failed.status.code(), StatusCode::kIoError) << failed.response;
    EXPECT_EQ(SlotOf("k", 5), tomb) << "the taken-back placement left the slot written";
    EXPECT_FALSE(HasKey(Run("SELECT * FROM k"), 5));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &reader), "5,1"));
    // The key is still free, and the next row's chain still reaches the old one.
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 3)"), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,3"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &reader), "5,1"));
    Ok("COMMIT", &reader);
}

// X8: one transaction deletes a key and names it again.
TEST_F(KeyRebindTest, X8ATransactionDeletesAKeyAndNamesItAgainAndItsRollbackRestoresTheRow) {
    const SlotState first = SlotOf("k", 5);
    Session s;
    Ok("BEGIN", &s);
    Ok("DELETE FROM k WHERE id = 5", &s);
    const std::string again = Run("INSERT INTO k VALUES (5, 2)", &s);
    ASSERT_TRUE(Starts(again, "INSERTED")) << "a key its own transaction deleted: " << again;
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &s), "5,2"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,1"))
        << "another session read past an undecided delete and insert";
    // Once more inside the same transaction, with an update between.
    Ok("UPDATE k SET v = 6 WHERE id = 5", &s);
    Ok("DELETE FROM k WHERE id = 5", &s);
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 8)", &s), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5", &s), "5,8"));
    Ok("ROLLBACK", &s);
    EXPECT_EQ(SlotOf("k", 5), first) << "the rollback did not restore the first row";
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,1"));

    // And committed.
    Session c;
    Ok("BEGIN", &c);
    Ok("DELETE FROM k WHERE id = 5", &c);
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 2)", &c), "INSERTED"));
    Ok("COMMIT", &c);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,2"));
}

// X13: the tombstone's spilled value survives a rebind and its rollback.
TEST_F(KeyRebindTest, X13ATombstonesSpilledValueReadsAfterTheInsertOverItRollsBack) {
    const std::string long_a(100, 'a');
    const std::string long_b(100, 'b');
    Ok("CREATE TABLE s (id int64, t varchar(16)) BTREE");
    // The counters are the process's, by oid: read as a difference.
    const auto counted = [&](const char* column) {
        return std::stoull(
            testing_view::RelationField(*d_, "relation_stats", "s", column).value_or("0"));
    };
    const std::uint64_t rebinds_before = counted("key_rebinds");
    const std::uint64_t spills_before = counted("rebind_spills");
    Ok("INSERT INTO s VALUES (5, '" + long_a + "')");
    Session reader;
    Ok("SET ISOLATION LEVEL REPEATABLE READ", &reader);
    Ok("BEGIN", &reader);
    Ok("SELECT * FROM s", &reader);
    Ok("DELETE FROM s WHERE id = 5");

    Session writer;
    Ok("BEGIN", &writer);
    ASSERT_TRUE(Starts(Run("INSERT INTO s VALUES (5, '" + long_b + "')", &writer), "INSERTED"));
    // The old reader walks through the insert-over record to the row before
    // the delete, whose value nothing released (IO-8).
    EXPECT_TRUE(HasRow(Run("SELECT * FROM s WHERE id = 5", &reader), "5," + long_a));
    Ok("ROLLBACK", &writer);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM s WHERE id = 5", &reader), "5," + long_a))
        << "the restored tombstone's value does not read";
    // Committed this time: the new row's value and the old reader's both read.
    ASSERT_TRUE(Starts(Run("INSERT INTO s VALUES (5, '" + long_b + "')"), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM s WHERE id = 5"), "5," + long_b));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM s WHERE id = 5", &reader), "5," + long_a));
    Ok("COMMIT", &reader);

    // The value left behind is counted (KG-117): two rebinds of a tombstone
    // with one spilled value each.
    EXPECT_EQ(counted("key_rebinds") - rebinds_before, 2u);
    EXPECT_EQ(counted("rebind_spills") - spills_before, 2u);
}

// X25, second half: a freed key on a governed relation starts at an initial
// state, as every insert does (Q4 (a)).
TEST_F(KeyRebindTest, X25AKeyFreedOnAGovernedRelationMustStartAtAnInitialState) {
    Ok("CREATE TABLE orders (id int64, status varchar(16)) BTREE");
    Ok("CREATE TRANSITION order_status ON orders(status) ON INSERT ('NEW') "
       "ON UPDATE ('NEW' => 'PAID') ON DELETE FROM ('PAID')");
    Ok("INSERT INTO orders VALUES (5, 'NEW')");
    Ok("UPDATE orders SET status = 'PAID' WHERE id = 5");
    Ok("DELETE FROM orders WHERE id = 5");

    const DispatchOutcome restart = d_->Dispatch("INSERT INTO orders VALUES (5, 'PAID')");
    EXPECT_EQ(restart.status.code(), StatusCode::kTransitionViolation) << restart.response;
    EXPECT_FALSE(HasKey(Run("SELECT * FROM orders"), 5));
    const std::string placed = Run("INSERT INTO orders VALUES (5, 'NEW')");
    ASSERT_TRUE(Starts(placed, "INSERTED")) << placed;
    EXPECT_TRUE(HasRow(Run("SELECT * FROM orders WHERE id = 5"), "5,NEW"));
}

TEST_F(KeyRebindTest, OnConflictTreatsATombstoneAsNoConflictOnBothArms) {
    Ok("DELETE FROM k WHERE id = 5");
    const std::string nothing = Run("INSERT INTO k VALUES (5, 2) ON CONFLICT DO NOTHING");
    ASSERT_FALSE(Starts(nothing, "ERR")) << nothing;
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,2"))
        << "DO NOTHING skipped a key whose row was deleted: " << nothing;

    Ok("DELETE FROM k WHERE id = 5");
    const std::string update =
        Run("INSERT INTO k VALUES (5, 3) ON CONFLICT (id) DO UPDATE SET v = 99");
    ASSERT_FALSE(Starts(update, "ERR")) << update;
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,3"))
        << "the row placed over the tombstone is the insert arm's, never a revived one";
    // And a live key takes the update arm, as it always did.
    Ok("INSERT INTO k VALUES (5, 4) ON CONFLICT (id) DO UPDATE SET v = 99");
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,99"));
}

TEST_F(KeyRebindTest, ARebindIsAnInsertToReturningToAnIndexAndToAMultiRowStatement) {
    Ok("UPDATE k SET v = 2 WHERE id = 9");
    Ok("CREATE UNIQUE INDEX kv ON k (v)");
    Ok("DELETE FROM k WHERE id = 5");  // its entry (1, 5) stays in `kv`
    Session s;
    Ok("BEGIN", &s);
    // The same value again: the tombstone's entry is the row's own.
    const std::string returned = Run("INSERT INTO k VALUES (5, 1) RETURNING id, v", &s);
    ASSERT_FALSE(Starts(returned, "ERR")) << returned;
    EXPECT_TRUE(HasRow(returned, "5,1")) << "RETURNING lost the row placed over a tombstone: "
                                        << returned;
    Ok("COMMIT", &s);
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE v = 1"), "5,1"));
    // The unique value is the live row's: another key cannot take it.
    const DispatchOutcome taken = d_->Dispatch("INSERT INTO k VALUES (6, 1)");
    EXPECT_FALSE(taken.status.ok()) << taken.response;
    // A multi-row statement, one row over a tombstone and one beside it; a
    // refusal of its last row takes the first two back.
    Ok("DELETE FROM k WHERE id = 5");
    const DispatchOutcome refused =
        d_->Dispatch("INSERT INTO k VALUES (5, 7), (6, 8), (9, 9)");
    EXPECT_EQ(refused.status.code(), StatusCode::kAlreadyExists) << refused.response;
    EXPECT_FALSE(HasKey(Run("SELECT * FROM k"), 5));
    EXPECT_FALSE(HasKey(Run("SELECT * FROM k"), 6));
    ASSERT_TRUE(Starts(Run("INSERT INTO k VALUES (5, 7), (6, 8)"), "INSERTED"));
    EXPECT_TRUE(HasRow(Run("SELECT * FROM k WHERE id = 5"), "5,7"));
}

// ---- With a lock table: the waits ------------------------------------------

class KeyRebindWaitTest : public LockFamilyTest {
protected:
    void SetUp() override {
        LockFamilyTest::SetUp();
        // Held to the insert-over path: with no reader behind the delete an
        // `INSERT` would retire the tombstone first (S3,
        // `tombstone_retire_test.cpp`), and these cells pin what a key under
        // an undecided insert over a tombstone answers.
        dispatcher_->SetRetireOnInsert(false);
        ASSERT_TRUE(Starts(Local("CREATE TABLE k (id int64, v int64) BTREE"), "CREATED"));
        ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (5, 1)"), "INSERTED"));
        ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (9, 1)"), "INSERTED"));
    }
    std::string On(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    void Begin(Session& s, bool repeatable_read = false) {
        if (repeatable_read) {
            ASSERT_FALSE(Starts(On(s, "SET ISOLATION LEVEL REPEATABLE READ"), "ERR"));
        }
        ASSERT_TRUE(Starts(On(s, "BEGIN"), "BEGIN"));
    }
};

// X6: a third session names the key while the insert over the tombstone is
// undecided.
TEST_F(KeyRebindWaitTest, X6AKeyUnderAnUndecidedInsertOverATombstoneIsWaitedFor) {
    for (const bool commits : {false, true}) {
        SCOPED_TRACE(commits ? "the inserter commits" : "the inserter rolls back");
        ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
        Session inserter;
        Begin(inserter);
        ASSERT_TRUE(Starts(On(inserter, "INSERT INTO k VALUES (5, 2)"), "INSERTED"));

        Session third;
        Started named = Start("INSERT INTO k VALUES (5, 3)", third);
        Pump();
        ASSERT_FALSE(*named.done)
            << "answered before the inserter decided, though its rollback frees the key: "
            << named.out->response;
        ASSERT_FALSE(Starts(On(inserter, commits ? "COMMIT" : "ROLLBACK"), "ERR"));
        Pump();
        ASSERT_TRUE(*named.done) << "never resumed after the decide";
        if (commits) {
            EXPECT_EQ(named.out->status.code(), StatusCode::kAlreadyExists)
                << named.out->response;
            EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 5"), "5,2"));
        } else {
            EXPECT_TRUE(Starts(named.out->response, "INSERTED")) << named.out->response;
            EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 5"), "5,3"));
        }
        EXPECT_EQ(locks_->EntryCount(), 0u);
    }
}

// X7: a session names the key while a DELETE of it is undecided (N-1).
TEST_F(KeyRebindWaitTest, X7AKeyUnderAnUndecidedDeleteIsWaitedForAtBothIsolationLevels) {
    for (const bool repeatable_read : {false, true}) {
        for (const bool commits : {true, false}) {
            SCOPED_TRACE(std::string(repeatable_read ? "REPEATABLE READ" : "READ COMMITTED") +
                         (commits ? ", the delete commits" : ", the delete rolls back"));
            ASSERT_FALSE(Starts(Local("INSERT INTO k VALUES (7, 1)"), "ERR"));
            // The naming session's snapshot is older than the delete's commit.
            Session namer;
            Begin(namer, repeatable_read);
            ASSERT_FALSE(Starts(On(namer, "SELECT * FROM k"), "ERR"));
            Session deleter;
            Begin(deleter);
            ASSERT_EQ(On(deleter, "DELETE FROM k WHERE id = 7"), "DELETED 1");

            Started named = Start("INSERT INTO k VALUES (7, 2)", namer);
            Pump();
            ASSERT_FALSE(*named.done)
                << "a key whose delete is undecided was answered at once: "
                << named.out->response;
            ASSERT_FALSE(Starts(On(deleter, commits ? "COMMIT" : "ROLLBACK"), "ERR"));
            Pump();
            ASSERT_TRUE(*named.done) << "never resumed after the delete's decide";
            if (commits) {
                EXPECT_TRUE(Starts(named.out->response, "INSERTED"))
                    << "the key a committed delete freed was refused: " << named.out->response;
                ASSERT_TRUE(Starts(On(namer, "COMMIT"), "COMMIT"));
                EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 7"), "7,2"));
            } else {
                EXPECT_EQ(named.out->status.code(), StatusCode::kAlreadyExists)
                    << named.out->response;
                ASSERT_FALSE(Starts(On(namer, "ROLLBACK"), "ERR"));
                EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 7"), "7,1"));
            }
            ASSERT_EQ(Local("DELETE FROM k WHERE id = 7"), "DELETED 1");
            // The next round's first insert is placed over this tombstone.
            EXPECT_EQ(locks_->EntryCount(), 0u);
        }
    }
}

// X9: a child names the key while the parent's insert over a tombstone is
// undecided.
TEST_F(KeyRebindWaitTest, X9AChildNamingAKeyUnderAnUndecidedInsertOverATombstoneWaits) {
    ASSERT_TRUE(Starts(Local("CREATE TABLE c (id int64, pid int64 REFERENCES k) BTREE"),
                       "CREATED"));
    for (const bool commits : {true, false}) {
        SCOPED_TRACE(commits ? "the parent commits" : "the parent rolls back");
        ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
        Session parent;
        Begin(parent);
        ASSERT_TRUE(Starts(On(parent, "INSERT INTO k VALUES (5, 2)"), "INSERTED"));

        Session child;
        Started referenced =
            Start("INSERT INTO c VALUES (" + std::to_string(commits ? 50 : 51) + ", 5)", child);
        Pump();
        ASSERT_FALSE(*referenced.done)
            << "a child was judged against a parent whose insert has not decided: "
            << referenced.out->response;
        ASSERT_FALSE(Starts(On(parent, commits ? "COMMIT" : "ROLLBACK"), "ERR"));
        Pump();
        ASSERT_TRUE(*referenced.done) << "never resumed after the parent's decide";
        if (commits) {
            EXPECT_TRUE(Starts(referenced.out->response, "INSERTED")) << referenced.out->response;
            ASSERT_EQ(Local("DELETE FROM c WHERE id = 50"), "DELETED 1");
        } else {
            EXPECT_EQ(referenced.out->status.code(), StatusCode::kFkViolation)
                << referenced.out->response;
            ASSERT_TRUE(Starts(Local("INSERT INTO k VALUES (5, 1)"), "INSERTED"));
        }
    }
}

// X10: a write walk beside an undecided insert over a tombstone (IO-5).
TEST_F(KeyRebindWaitTest, X10AWriteWalkPassesOverAnUndecidedInsertOverATombstoneItsViewSees) {
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    // The walker's view sees the delete.
    Session walker;
    Begin(walker, /*repeatable_read=*/true);
    ASSERT_FALSE(Starts(On(walker, "SELECT * FROM k"), "ERR"));
    Session inserter;
    Begin(inserter);
    ASSERT_TRUE(Starts(On(inserter, "INSERT INTO k VALUES (5, 1)"), "INSERTED"));

    // `v = 1` matches the undecided row's bytes and row 9. A plain undecided
    // insert is passed over; so is this one.
    Started walk = Start("UPDATE k SET v = 4 WHERE v = 1", walker);
    Pump();
    ASSERT_TRUE(*walk.done)
        << "the walk waited on an undecided insert because a tombstone lay under it";
    EXPECT_EQ(walk.out->response, "UPDATED 1") << walk.out->response;
    ASSERT_TRUE(Starts(On(inserter, "COMMIT"), "COMMIT"));
    ASSERT_TRUE(Starts(On(walker, "COMMIT"), "COMMIT"));
    EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 5"), "5,1"));
    EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 9"), "9,4"));
}

TEST_F(KeyRebindWaitTest, X10AWriteWalkWhoseViewMissesTheDeleteIsRefusedAsAtTheBareTombstone) {
    // The bare tombstone first: a REPEATABLE READ walk older than the
    // delete, whose WHERE matches the deleted row, is refused
    // first-updater-wins.
    const auto walk_over = [&](bool rebound) {
        Session walker;
        Begin(walker, /*repeatable_read=*/true);
        EXPECT_FALSE(Starts(On(walker, "SELECT * FROM k"), "ERR"));
        EXPECT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
        Session inserter;
        if (rebound) {
            Begin(inserter);
            EXPECT_TRUE(Starts(On(inserter, "INSERT INTO k VALUES (5, 8)"), "INSERTED"));
        }
        // `v = 1` matches the deleted row (5, 1) and not the new one (5, 8).
        Started walk = Start("UPDATE k SET v = 4 WHERE v = 1 AND id = 5", walker);
        Pump();
        if (rebound) {
            // The key's unit is the inserter's: waited for, then judged.
            EXPECT_TRUE(Starts(On(inserter, "COMMIT"), "COMMIT"));
            Pump();
        }
        EXPECT_TRUE(*walk.done);
        const StatusCode code = walk.out->status.code();
        EXPECT_FALSE(Starts(On(walker, "ROLLBACK"), "ERR"));
        // Back to the fixture's row for the next arm.
        if (rebound) EXPECT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
        EXPECT_TRUE(Starts(Local("INSERT INTO k VALUES (5, 1)"), "INSERTED"));
        return code;
    };
    const StatusCode bare = walk_over(/*rebound=*/false);
    EXPECT_EQ(bare, StatusCode::kTxnConflict);
    EXPECT_EQ(walk_over(/*rebound=*/true), bare)
        << "an insert over the tombstone changed what the walk answers for the deleted row";
}

// IO-5 where the two judgments differ: the walk's view misses the delete,
// and its WHERE matches the undecided row's bytes and not the deleted row's.
// Judged as the tombstone under the insert, the row is the deleted one, does
// not match and is passed over; judged by its head it would be claimed,
// waited for and refused.
TEST_F(KeyRebindWaitTest, X10AWriteWalkJudgesTheDeletedRowUnderAnInsertItCannotSee) {
    Session walker;
    Begin(walker, /*repeatable_read=*/true);
    ASSERT_FALSE(Starts(On(walker, "SELECT * FROM k"), "ERR"));
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    Session inserter;
    Begin(inserter);
    ASSERT_TRUE(Starts(On(inserter, "INSERT INTO k VALUES (5, 8)"), "INSERTED"));

    Started walk = Start("UPDATE k SET v = 4 WHERE v = 8", walker);
    Pump();
    ASSERT_TRUE(*walk.done)
        << "the walk matched an undecided insert's bytes and waited on it, where its view holds "
           "the deleted row";
    EXPECT_EQ(walk.out->response, "UPDATED 0") << walk.out->response;
    ASSERT_TRUE(Starts(On(inserter, "COMMIT"), "COMMIT"));
    ASSERT_FALSE(Starts(On(walker, "ROLLBACK"), "ERR"));
    EXPECT_TRUE(HasRow(Local("SELECT * FROM k WHERE id = 5"), "5,8"));
}

// IO-4's other half: a key its own transaction placed over a tombstone is
// live to it, and a duplicate at once - never a wait on itself.
TEST_F(KeyRebindWaitTest, AKeyItsOwnTransactionPlacedOverATombstoneIsADuplicateAtOnce) {
    ASSERT_EQ(Local("DELETE FROM k WHERE id = 5"), "DELETED 1");
    Session s;
    Begin(s);
    ASSERT_TRUE(Starts(On(s, "INSERT INTO k VALUES (5, 2)"), "INSERTED"));
    Started again = Start("INSERT INTO k VALUES (5, 3)", s);
    Pump();
    ASSERT_TRUE(*again.done) << "a transaction waited on its own insert";
    EXPECT_EQ(again.out->status.code(), StatusCode::kAlreadyExists) << again.out->response;
    ASSERT_FALSE(Starts(On(s, "ROLLBACK"), "ERR"));
    EXPECT_FALSE(HasKey(Local("SELECT * FROM k"), 5));
    EXPECT_EQ(locks_->EntryCount(), 0u);
}

// X11: a parent DELETE beside an undecided child placed over a child
// tombstone that named the parent.
TEST_F(KeyRebindWaitTest, X11AParentDeleteDoesNotWaitOnAChildPlacedOverATombstoneThatNamedIt) {
    ASSERT_TRUE(Starts(Local("CREATE TABLE c (id int64, pid int64 REFERENCES k) BTREE"),
                       "CREATED"));
    ASSERT_TRUE(Starts(Local("INSERT INTO c VALUES (50, 5)"), "INSERTED"));
    ASSERT_EQ(Local("DELETE FROM c WHERE id = 50"), "DELETED 1");
    Session child;
    Begin(child);
    // Over the tombstone that named parent 5; the new row names parent 9.
    ASSERT_TRUE(Starts(On(child, "INSERT INTO c VALUES (50, 9)"), "INSERTED"));

    Session parent;
    Started gone = Start("DELETE FROM k WHERE id = 5", parent);
    Pump();
    ASSERT_TRUE(*gone.done)
        << "the reverse check read the tombstone under the undecided child as an earlier live "
           "version naming the parent, and waited";
    EXPECT_EQ(gone.out->response, "DELETED 1") << gone.out->response;
    ASSERT_TRUE(Starts(On(child, "COMMIT"), "COMMIT"));
}

// X14: Q12 (a), a heap whose Keystone is declared.
TEST_F(KeyRebindWaitTest, X14ADeletedKeyOnADeclaredKeystoneHeapIsFreeOnceEveryReaderIsPastIt) {
    ASSERT_TRUE(Starts(Local("CREATE TABLE h (id int64 PRIMARY KEY, v int64) HEAP"), "CREATED"));
    ASSERT_TRUE(Starts(Local("INSERT INTO h VALUES (5, 1)"), "INSERTED"));
    ASSERT_TRUE(Starts(Local("INSERT INTO h VALUES (9, 1)"), "INSERTED"));

    // An older reader holds the horizon: refused retryably, nothing placed.
    Session reader;
    Begin(reader, /*repeatable_read=*/true);
    ASSERT_FALSE(Starts(On(reader, "SELECT * FROM h"), "ERR"));
    ASSERT_EQ(Local("DELETE FROM h WHERE id = 5"), "DELETED 1");
    const DispatchOutcome held = dispatcher_->Dispatch("INSERT INTO h VALUES (5, 2)");
    EXPECT_EQ(held.status.code(), StatusCode::kTxnConflict) << held.response;
    EXPECT_TRUE(HasRow(On(reader, "SELECT * FROM h WHERE id = 5"), "5,1"))
        << "the reader lost the deleted row it is entitled to";
    // Inside a transaction too, and at once.
    Session inside;
    Begin(inside);
    const DispatchOutcome inside_held = dispatcher_->Dispatch("INSERT INTO h VALUES (5, 2)", &inside);
    EXPECT_EQ(inside_held.status.code(), StatusCode::kTxnConflict) << inside_held.response;
    ASSERT_FALSE(Starts(On(inside, "ROLLBACK"), "ERR"));
    ASSERT_TRUE(Starts(On(reader, "COMMIT"), "COMMIT"));

    // No reader: the tombstone is retired, the row placed, and a lookup of
    // the key finds the live row and no other.
    const std::string placed = Local("INSERT INTO h VALUES (5, 2)");
    ASSERT_TRUE(Starts(placed, "INSERTED")) << placed;
    const std::string point = Local("SELECT * FROM h WHERE id = 5");
    EXPECT_TRUE(HasRow(point, "5,2")) << point;
    EXPECT_FALSE(HasRow(point, "5,1")) << point;
    const std::string all = Local("SELECT * FROM h");
    EXPECT_TRUE(HasRow(all, "5,2") && HasRow(all, "9,1") && !HasRow(all, "5,1")) << all;
    EXPECT_EQ(Local("UPDATE h SET v = 3 WHERE id = 5"), "UPDATED 1");
    EXPECT_TRUE(HasRow(Local("SELECT * FROM h WHERE id = 5"), "5,3"));

    // A key the transaction deleted itself: refused at once, not retryably.
    Session own;
    Begin(own);
    ASSERT_EQ(On(own, "DELETE FROM h WHERE id = 5"), "DELETED 1");
    const DispatchOutcome own_again = dispatcher_->Dispatch("INSERT INTO h VALUES (5, 4)", &own);
    EXPECT_EQ(own_again.status.code(), StatusCode::kAlreadyExists) << own_again.response;
    ASSERT_FALSE(Starts(On(own, "ROLLBACK"), "ERR"));
    EXPECT_TRUE(HasRow(Local("SELECT * FROM h WHERE id = 5"), "5,3"));

    // A key deleted after a REPEATABLE READ transaction's snapshot: its own
    // view holds the horizon, so it is refused at once, not retryably.
    Session rr;
    Begin(rr, /*repeatable_read=*/true);
    ASSERT_FALSE(Starts(On(rr, "SELECT * FROM h"), "ERR"));
    ASSERT_EQ(Local("DELETE FROM h WHERE id = 5"), "DELETED 1");
    const DispatchOutcome rr_again = dispatcher_->Dispatch("INSERT INTO h VALUES (5, 5)", &rr);
    EXPECT_EQ(rr_again.status.code(), StatusCode::kAlreadyExists) << rr_again.response;
    ASSERT_FALSE(Starts(On(rr, "ROLLBACK"), "ERR"));
    ASSERT_TRUE(Starts(Local("INSERT INTO h VALUES (5, 6)"), "INSERTED"));
    EXPECT_TRUE(HasRow(Local("SELECT * FROM h WHERE id = 5"), "5,6"));
}

TEST_F(KeyRebindWaitTest, X14AnAutocommitInsertOnAHeapWaitsTheHorizonOutAndIsPlaced) {
    ASSERT_TRUE(Starts(Local("CREATE TABLE h (id int64 PRIMARY KEY, v int64) HEAP"), "CREATED"));
    ASSERT_TRUE(Starts(Local("INSERT INTO h VALUES (5, 1)"), "INSERTED"));
    Session reader;
    Begin(reader, /*repeatable_read=*/true);
    ASSERT_FALSE(Starts(On(reader, "SELECT * FROM h"), "ERR"));
    ASSERT_EQ(Local("DELETE FROM h WHERE id = 5"), "DELETED 1");

    Session namer;
    Started named = Start("INSERT INTO h VALUES (5, 2)", namer);
    Pump();
    ASSERT_FALSE(*named.done) << "answered under an open older snapshot: "
                              << named.out->response;
    ASSERT_TRUE(Starts(On(reader, "COMMIT"), "COMMIT"));
    Pump();
    ASSERT_TRUE(*named.done) << "never resumed once the horizon passed the delete";
    EXPECT_TRUE(Starts(named.out->response, "INSERTED")) << named.out->response;
    EXPECT_TRUE(HasRow(Local("SELECT * FROM h WHERE id = 5"), "5,2"));
}

}  // namespace
}  // namespace kds::server
