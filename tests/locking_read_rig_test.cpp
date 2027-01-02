// `SELECT ... FOR UPDATE` on the two-core rig (work order DC,
// `docs/spec/txn.md` §5): the cells that need a store tracking dirty frames
// and a Cabin store. The waits are `locking_read_test.cpp`'s, and the
// cross-core wake `row_wait_wake_rig_test.cpp`'s.

#include "two_core_rig.hpp"

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "kds/server/session.hpp"

namespace kds::server {
namespace {

bool StartsWith(const std::string& reply, std::string_view prefix) {
    return reply.rfind(prefix, 0) == 0;
}

class LockingReadRigTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto opened = TwoCoreRig::Open();
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        ASSERT_TRUE(StartsWith(D(0).Dispatch("CREATE TABLE t (id int64, v int64) BTREE").response,
                               "CREATED"));
        ASSERT_TRUE(StartsWith(
            D(0).Dispatch("INSERT INTO t VALUES (1, 10), (2, 20), (3, 30)").response, "INSERTED"));
    }

    CommandDispatcher& D(std::uint32_t core) { return rig_->core(core).dispatcher(); }
    std::string Run(std::uint32_t core, Session& s, const std::string& sql) {
        return D(core).Dispatch(sql, &s).response;
    }

    std::unique_ptr<TwoCoreRig> rig_;
};

TEST_F(LockingReadRigTest, NoPageIsDirtiedAndNoRecordIsAppended) {
    // DC-Q9 (a), DC-R5: the claim pass fetches its leaves for read, where
    // the write walk it is built on fetches them for writing.
    ASSERT_FALSE(StartsWith(D(0).Dispatch("SYNC").response, "ERR"));
    Session s;
    ASSERT_TRUE(StartsWith(Run(1, s, "BEGIN"), "BEGIN"));
    const wal::Lsn appended = rig_->wal().appended_lsn();
    const std::vector<PageId> dirty = rig_->store().DirtyPageIds();
    for (const char* sql : {
             "SELECT * FROM t WHERE id = 1 FOR UPDATE",
             "SELECT * FROM t WHERE id IN (2, 3) FOR UPDATE",
             "SELECT * FROM t WHERE v > 10 FOR UPDATE",
             "SELECT * FROM t WHERE id BETWEEN 1 AND 2 FOR UPDATE",
             "SELECT * FROM t WHERE id IN (SELECT id FROM t WHERE v = 30) FOR UPDATE",
             "SELECT v FROM t FOR UPDATE",
         }) {
        const std::string reply = Run(1, s, sql);
        ASSERT_FALSE(StartsWith(reply, "ERR")) << sql << ": " << reply;
        EXPECT_EQ(rig_->wal().appended_lsn(), appended) << sql << " appended to the log";
        EXPECT_EQ(rig_->store().DirtyPageIds(), dirty) << sql << " dirtied a page";
    }
    ASSERT_TRUE(StartsWith(Run(1, s, "ROLLBACK"), "ROLLBACK"));

    // **A write walk that writes no row dirties no leaf either** (DT): it
    // looks at each leaf under a shared hold and takes for writing only one
    // it writes a row in.
    const std::vector<PageId> before = rig_->store().DirtyPageIds();
    ASSERT_EQ(D(1).Dispatch("UPDATE t SET v = 1 WHERE v = 999").response, "UPDATED 0");
    EXPECT_EQ(rig_->store().DirtyPageIds(), before) << "a walk that wrote no row dirtied a leaf";
    // The cell is not vacuous: a row written does dirty its leaf.
    ASSERT_EQ(D(1).Dispatch("UPDATE t SET v = v WHERE v > 10").response, "UPDATED 2");
    EXPECT_NE(rig_->store().DirtyPageIds(), before)
        << "a write that wrote rows dirtied nothing, so the checks above pinned nothing";
}

TEST_F(LockingReadRigTest, ACabinOverThePredicateDoesNotAnswerIt) {
    // DC-R2: a Cabin set finds a plain SELECT's rows; a locking read takes
    // the write's walk, returns the same rows and holds each one.
    const std::string created = D(0).Dispatch("CREATE CABIN ON t (v)").response;
    ASSERT_FALSE(StartsWith(created, "ERR")) << created;
    Session s;
    ASSERT_TRUE(StartsWith(Run(1, s, "BEGIN"), "BEGIN"));
    const std::string plain = Run(1, s, "SELECT * FROM t WHERE v = 20");
    EXPECT_EQ(plain, "id,v\\n2,20");
    const std::string analyzed = Run(1, s, "ANALYZE SELECT * FROM t WHERE v = 20");
    ASSERT_NE(analyzed.find("CabinProbe"), std::string::npos)
        << "the plain statement is not a Cabin probe, so the cell compares nothing: " << analyzed;
    EXPECT_EQ(Run(1, s, "SELECT * FROM t WHERE v = 20 FOR UPDATE"), plain);

    // A dispatch with no reactor to park on names the holder instead of
    // waiting: the row is claimed.
    Session other;
    const std::string held = Run(0, other, "UPDATE t SET v = 21 WHERE id = 2");
    EXPECT_TRUE(StartsWith(held, "ERR TXN_CONFLICT")) << held;
    EXPECT_EQ(Run(0, other, "UPDATE t SET v = 31 WHERE id = 3"), "UPDATED 1");
    ASSERT_TRUE(StartsWith(Run(1, s, "COMMIT"), "COMMIT"));
    EXPECT_EQ(Run(0, other, "UPDATE t SET v = 21 WHERE id = 2"), "UPDATED 1");
}

TEST_F(LockingReadRigTest, AReadCommittedReadRefusedInItsWindowFailsItsTransactionAndKeepsTheUnit) {
    // DC-Q3 (a)'s window, made to open: a commit lands after the statement
    // took its view and before it claims the row. The read is refused - the
    // view's version under a held lock would be the lost update - the
    // refusal fails the transaction, and the unit, borrowed before the
    // verdict, is held until the ROLLBACK. The commit comes from the other
    // core's dispatcher, through the seam after the view.
    Session s;
    ASSERT_TRUE(StartsWith(Run(1, s, "BEGIN"), "BEGIN"));
    bool landed = false;
    D(1).SetAfterViewForTest([&] {
        if (landed) return;
        landed = true;
        EXPECT_EQ(D(0).Dispatch("UPDATE t SET v = 11 WHERE id = 1").response, "UPDATED 1");
    });
    const DispatchOutcome refused = D(1).Dispatch("SELECT v FROM t WHERE id = 1 FOR UPDATE", &s);
    D(1).SetAfterViewForTest(nullptr);
    ASSERT_TRUE(landed);
    EXPECT_EQ(refused.status.code(), StatusCode::kTxnConflict) << refused.response;
    EXPECT_TRUE(StartsWith(refused.response, "ERR TXN_CONFLICT retryable=1 ")) << refused.response;
    EXPECT_TRUE(s.failed());
    EXPECT_TRUE(StartsWith(Run(1, s, "COMMIT"), "ERR"));

    Session other;
    const std::string held = Run(0, other, "UPDATE t SET v = 12 WHERE id = 1");
    EXPECT_TRUE(StartsWith(held, "ERR TXN_CONFLICT")) << "the unit was given back: " << held;
    ASSERT_TRUE(StartsWith(Run(1, s, "ROLLBACK"), "ROLLBACK"));
    EXPECT_EQ(Run(0, other, "UPDATE t SET v = 12 WHERE id = 1"), "UPDATED 1");

    // The same statement, retried in a new transaction, reads what landed.
    ASSERT_TRUE(StartsWith(Run(1, s, "BEGIN"), "BEGIN"));
    EXPECT_EQ(Run(1, s, "SELECT v FROM t WHERE id = 1 FOR UPDATE"), "v\\n12");
    ASSERT_TRUE(StartsWith(Run(1, s, "COMMIT"), "COMMIT"));
}

TEST_F(LockingReadRigTest, AHoldersRollbackBetweenTheTwoPassesLeavesItsRowUnclaimed) {
    // H2: the collection pass meets row 2 as the undecided holder wrote it,
    // v = 10, and the holder takes that back before the claiming pass. The
    // row is v = 20 in every committed state, so it is no answer - to the
    // read, to an UPDATE or to a DELETE. Row 1 matches throughout.
    ASSERT_TRUE(StartsWith(D(0).Dispatch("CREATE TABLE z (id int64, w int64) BTREE").response,
                           "CREATED"));
    ASSERT_TRUE(StartsWith(D(0).Dispatch("INSERT INTO z VALUES (1, 10)").response, "INSERTED"));
    struct Arm {
        const char* sql;
        const char* reply;
    };
    for (const Arm& arm :
         {Arm{"SELECT id, v FROM t WHERE v IN (SELECT w FROM z) FOR UPDATE", "id,v\\n1,10"},
          Arm{"UPDATE t SET v = v WHERE v IN (SELECT w FROM z)", "UPDATED 1"},
          Arm{"DELETE FROM t WHERE v IN (SELECT w FROM z)", "DELETED 1"},
          // Correlated, so judged a row at a time.
          Arm{"SELECT id FROM t WHERE EXISTS (SELECT id FROM z WHERE z.w = t.v) FOR UPDATE",
              "id\\n1"}}) {
        Session holder;
        ASSERT_TRUE(StartsWith(Run(0, holder, "BEGIN"), "BEGIN"));
        ASSERT_EQ(Run(0, holder, "UPDATE t SET v = 10 WHERE id = 2"), "UPDATED 1");
        bool landed = false;
        D(1).SetAfterCollectForTest([&] {
            landed = true;
            EXPECT_TRUE(StartsWith(Run(0, holder, "ROLLBACK"), "ROLLBACK"));
        });
        Session s;
        ASSERT_TRUE(StartsWith(Run(1, s, "BEGIN"), "BEGIN"));
        EXPECT_EQ(Run(1, s, arm.sql), arm.reply) << arm.sql;
        D(1).SetAfterCollectForTest(nullptr);
        ASSERT_TRUE(landed) << arm.sql;
        // Row 2 is claimed by nobody.
        Session other;
        EXPECT_EQ(Run(0, other, "UPDATE t SET v = v WHERE id = 2"), "UPDATED 1") << arm.sql;
        ASSERT_TRUE(StartsWith(Run(1, s, "ROLLBACK"), "ROLLBACK"));
    }
}

TEST_F(LockingReadRigTest, ACollectedRowThatMatchesInBothVersionsStaysATarget) {
    // The other side: row 2's holder leaves the column the WHERE reads as it
    // was, so the version its rollback restores matches too.
    ASSERT_TRUE(StartsWith(D(0).Dispatch("CREATE TABLE z (id int64, w int64) BTREE").response,
                           "CREATED"));
    ASSERT_TRUE(StartsWith(D(0).Dispatch("INSERT INTO z VALUES (1, 20)").response, "INSERTED"));
    Session holder;
    ASSERT_TRUE(StartsWith(Run(0, holder, "BEGIN"), "BEGIN"));
    ASSERT_EQ(Run(0, holder, "UPDATE t SET v = v WHERE id = 2"), "UPDATED 1");
    D(1).SetAfterCollectForTest(
        [&] { EXPECT_TRUE(StartsWith(Run(0, holder, "ROLLBACK"), "ROLLBACK")); });
    EXPECT_EQ(D(1).Dispatch("DELETE FROM t WHERE v IN (SELECT w FROM z)").response, "DELETED 1");
    D(1).SetAfterCollectForTest(nullptr);
    EXPECT_EQ(D(0).Dispatch("SELECT id FROM t").response, "id\\n1\\n3");
}

// What one collection pass answers for a row with two versions: the page's,
// by a writer the view cannot see, and the view's own. `z` holds the one
// value the subquery admits, 20, which row 2 of each relation carries.
class CollectedVersionsRigTest : public LockingReadRigTest,
                                 public ::testing::WithParamInterface<const char*> {
protected:
    void SetUp() override {
        LockingReadRigTest::SetUp();
        if (HasFatalFailure()) return;
        for (const std::string& sql :
             {"CREATE TABLE r (id int64, v int64) " + std::string(GetParam()),
              std::string("INSERT INTO r VALUES (1, 10), (2, 20), (3, 30)"),
              std::string("CREATE TABLE z (id int64, w int64) BTREE"),
              std::string("INSERT INTO z VALUES (1, 20)")}) {
            const std::string reply = D(0).Dispatch(sql).response;
            ASSERT_FALSE(StartsWith(reply, "ERR")) << sql << ": " << reply;
        }
    }
};

TEST_P(CollectedVersionsRigTest, AnUndecidedWritersRollbackLeavesTheViewsVersionsAsTheTargets) {
    // The holder takes row 2 out of the WHERE and puts row 1 into it, then
    // rolls back between the two passes: row 2 is a target by the view's
    // version alone (F4), and row 1, matched by the holder's alone, is none
    // (H2). The last two arms fail the holder's row 2 by a conjunct that
    // reads no subquery, and ask the subquery a row at a time.
    struct Arm {
        const char* sql;
        const char* reply;
    };
    for (const Arm& arm :
         {Arm{"UPDATE r SET v = v WHERE v IN (SELECT w FROM z)", "UPDATED 1"},
          Arm{"DELETE FROM r WHERE v IN (SELECT w FROM z)", "DELETED 1"},
          Arm{"SELECT id FROM r WHERE v IN (SELECT w FROM z) FOR UPDATE", "id\\n2"},
          Arm{"SELECT id FROM r WHERE v < 50 AND v IN (SELECT w FROM z) FOR UPDATE", "id\\n2"},
          Arm{"SELECT id FROM r WHERE EXISTS (SELECT id FROM z WHERE z.w = r.v) FOR UPDATE",
              "id\\n2"}}) {
        Session holder;
        ASSERT_TRUE(StartsWith(Run(0, holder, "BEGIN"), "BEGIN"));
        ASSERT_EQ(Run(0, holder, "UPDATE r SET v = 99 WHERE id = 2"), "UPDATED 1");
        ASSERT_EQ(Run(0, holder, "UPDATE r SET v = 20 WHERE id = 1"), "UPDATED 1");
        bool landed = false;
        D(1).SetAfterCollectForTest([&] {
            landed = true;
            EXPECT_TRUE(StartsWith(Run(0, holder, "ROLLBACK"), "ROLLBACK"));
        });
        Session s;
        ASSERT_TRUE(StartsWith(Run(1, s, "BEGIN"), "BEGIN"));
        EXPECT_EQ(Run(1, s, arm.sql), arm.reply) << arm.sql;
        D(1).SetAfterCollectForTest(nullptr);
        ASSERT_TRUE(landed) << arm.sql;
        ASSERT_TRUE(StartsWith(Run(1, s, "ROLLBACK"), "ROLLBACK"));
    }
}

TEST_P(CollectedVersionsRigTest, AVersionCommittedAfterTheViewDecidesByTheIsolationLevel) {
    // `txn.md` §5: a row whose newer committed version fails the WHERE is
    // passed over under READ COMMITTED, and refused under REPEATABLE READ,
    // whose state says it matches. Here it fails by the subquery.
    const std::string sql = "UPDATE r SET v = v WHERE v IN (SELECT w FROM z)";
    const auto commit = [&] {
        EXPECT_EQ(D(0).Dispatch("UPDATE r SET v = 99 WHERE id = 2").response, "UPDATED 1");
    };
    Session rc;
    ASSERT_TRUE(StartsWith(Run(1, rc, "BEGIN"), "BEGIN"));
    bool landed = false;
    D(1).SetAfterViewForTest([&] {
        if (landed) return;
        landed = true;
        commit();
    });
    EXPECT_EQ(Run(1, rc, sql), "UPDATED 0");
    D(1).SetAfterViewForTest(nullptr);
    ASSERT_TRUE(landed);
    ASSERT_TRUE(StartsWith(Run(1, rc, "ROLLBACK"), "ROLLBACK"));

    ASSERT_EQ(D(0).Dispatch("UPDATE r SET v = 20 WHERE id = 2").response, "UPDATED 1");
    Session rr;
    ASSERT_FALSE(StartsWith(Run(1, rr, "SET ISOLATION LEVEL REPEATABLE READ"), "ERR"));
    ASSERT_TRUE(StartsWith(Run(1, rr, "BEGIN"), "BEGIN"));
    ASSERT_EQ(Run(1, rr, "SELECT id FROM r WHERE v = 20"), "id\\n2");
    commit();
    const std::string refused = Run(1, rr, sql);
    EXPECT_TRUE(StartsWith(refused, "ERR TXN_CONFLICT")) << refused;
    ASSERT_TRUE(StartsWith(Run(1, rr, "ROLLBACK"), "ROLLBACK"));
}

INSTANTIATE_TEST_SUITE_P(Organizations, CollectedVersionsRigTest,
                         ::testing::Values("BTREE", "HEAP"),
                         [](const auto& info) { return std::string(info.param); });

}  // namespace
}  // namespace kds::server
