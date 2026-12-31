// **The wrong answers the engine admits today, pinned** (work order FU,
// FU-S3, `instructions/v3.6.0/workorder-fu-quiet-wrong-premises-no-cell-holds.md`).
//
// FU-R2: every cell here **pins what is**. Its comment names the
// `known-gaps.md` entry and the answer that entry calls wrong, and it
// asserts that answer. None is disabled or marked expected-to-fail: each is
// the cell FV or FW turns when it builds the cure, and a cell that goes red
// here is a change of contract to be read, not a flake. KG-063's pin is
// `no_write_commit_test.cpp`'s, on that file's crash rig.
//
// Every interleaving is put in place on one thread (FU-R5), two sessions on
// one dispatcher.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "sim/instance.hpp"
#include "view_text.hpp"

namespace kds::server {
namespace {

class FuAdmittedAnswerTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto created = sim::SimInstance::Create(sim::SimInstance::Options{});
        ASSERT_TRUE(created.ok()) << created.status().message();
        db_ = std::move(created.value());
    }

    std::string Run(const std::string& sql, Session* s = nullptr) {
        return s == nullptr ? db_->Execute(sql) : db_->dispatcher().Dispatch(sql, s).response;
    }
    void Ok(const std::string& sql, const char* prefix, Session* s = nullptr) {
        const std::string reply = Run(sql, s);
        ASSERT_EQ(reply.rfind(prefix, 0), 0u) << sql << " -> " << reply;
    }
    testing_view::ViewText Rows(const std::string& sql, Session* s = nullptr) {
        return testing_view::ReadViewText(Run(sql, s));
    }
    using Table = std::vector<std::vector<std::string>>;

    std::unique_ptr<sim::SimInstance> db_;
};

// ---- A positional INSERT written before a column change (was KG-158) ------
//
// `alter.md` AL11, BW-Q9; `NormalizeInsertRows`. A positional row is always
// read against the current column list (the operator's mark on FW-Q5,
// 2026-12-09), so each row below, written for the old columns, is admitted
// as a current row. The cells hold that admission as the contract: a
// refusal here is a regression.

TEST_F(FuAdmittedAnswerTest, Kg158PinsAKeyOmittedOldRowAfterADropAdmittedWithItsFirstValueAsTheKey) {
    Ok("CREATE TABLE t (id int64, a int64, b int64, c int64) BTREE", "CREATED");
    // Before the change, three values are `a`, `b`, `c` with an issued key.
    Ok("INSERT INTO t VALUES (7, 8, 9)", "INSERTED");
    EXPECT_EQ(Rows("SELECT a, b, c FROM t").rows, (Table{{"7", "8", "9"}}));
    Ok("ALTER TABLE t DROP COLUMN c", "DROPPED COLUMN");
    // The same text after the drop: the new full form's length, admitted as
    // `id = 7, a = 8, b = 9` - read against the current column list.
    Ok("INSERT INTO t VALUES (7, 8, 9)", "INSERTED");
    EXPECT_EQ(Rows("SELECT a, b FROM t WHERE id = 7").rows, (Table{{"8", "9"}}));
}

TEST_F(FuAdmittedAnswerTest, Kg158PinsAnOldFullRowAfterADropAndAnAddAdmittedWithTheDroppedValueInTheNewColumn) {
    Ok("CREATE TABLE t (id int64, a int64, b int64, c int64) BTREE SPARE 1", "CREATED");
    Ok("ALTER TABLE t DROP COLUMN c", "DROPPED COLUMN");
    Ok("ALTER TABLE t ADD COLUMN d int64 NULL", "ADDED COLUMN");
    // Written for `(id, a, b, c)`: admitted, `c`'s 3 landing in `d`.
    Ok("INSERT INTO t VALUES (5, 1, 2, 3)", "INSERTED");
    EXPECT_EQ(Rows("SELECT a, b, d FROM t WHERE id = 5").rows, (Table{{"1", "2", "3"}}));
}

TEST_F(FuAdmittedAnswerTest, Kg158PinsTheEqualWidthOldRowOnAHiddenKeystoneHeapAdmittedAfterADropAndAnAdd) {
    // EX-S0 read this one and did not run it: on a hidden-Keystone heap only
    // a row of `live - 1` values passes, which an old row of equal width is.
    Ok("CREATE TABLE h (s varchar, a int64, b int64) HEAP SPARE 1", "CREATED");
    Ok("ALTER TABLE h DROP COLUMN b", "DROPPED COLUMN");
    Ok("ALTER TABLE h ADD COLUMN d int64 NULL", "ADDED COLUMN");
    // Written for `(s, a, b)`: admitted, `b`'s 2 landing in `d`.
    Ok("INSERT INTO h VALUES ('x', 1, 2)", "INSERTED");
    EXPECT_EQ(Rows("SELECT s, a, d FROM h").rows, (Table{{"x", "1", "2"}}));
}

// ---- A departure that raises a SUM (was KG-378) ---------------------------
//
// `assertion.md` §4.2: a departure that moves its group toward the ceiling -
// a negative summed value leaving - is admitted as the arrival of the
// opposite contribution, and refused `ASSERTION_VIOLATION` where the group
// would then break its bound. Until goal run G1796830201026 the first cell
// pinned the wrong answer (the `DELETE` accepted, the group at 140 under
// `CHECK SUM(x) <= 100`); each cell below holds the refusal, or the
// admission the cure must not take away.
class AssertionDepartureTest : public FuAdmittedAnswerTest {
protected:
    void SetUp() override {
        FuAdmittedAnswerTest::SetUp();
        Ok("CREATE TABLE t (id int64, grp int64, x int64) BTREE", "CREATED");
        Ok("CREATE ASSERTION cap ON t GROUP BY (grp) CHECK SUM(x) <= 100", "CREATED");
    }
    void Violates(const std::string& sql, Session* s = nullptr) {
        const std::string reply = Run(sql, s);
        EXPECT_EQ(reply.rfind("ERR ASSERTION_VIOLATION", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find("\"cap\""), std::string::npos) << reply;
    }
    std::string SumOf(int grp) {
        const auto rows = Rows("SELECT SUM(x) FROM t WHERE grp = " + std::to_string(grp)).rows;
        return rows.size() == 1 && rows[0].size() == 1 ? rows[0][0] : "?";
    }
    // The group's aggregate as the registry holds it, read by what it admits:
    // exactly `room` more fits group 1, and one more than that does not.
    void ExpectRoom(int room) {
        Session probe;
        Ok("BEGIN", "BEGIN", &probe);
        Violates("INSERT INTO t VALUES (900, 1, " + std::to_string(room + 1) + ")", &probe);
        Ok("ROLLBACK", "ROLLBACK", &probe);
        Ok("BEGIN", "BEGIN", &probe);
        Ok("INSERT INTO t VALUES (901, 1, " + std::to_string(room) + ")", "INSERTED", &probe);
        Ok("ROLLBACK", "ROLLBACK", &probe);
    }
};

TEST_F(AssertionDepartureTest, Kg378ADeleteOfANegativeContributionAboveTheBoundIsRefused) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");  // the group sums to 90
    Violates("DELETE FROM t WHERE id = 1");               // 140 would break the bound
    EXPECT_EQ(Rows("SELECT id FROM t WHERE grp = 1 ORDER BY id").rows, (Table{{"1"}, {"2"}}));
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);
}

TEST_F(AssertionDepartureTest, ADeleteOfANegativeContributionThatFitsIsAdmitted) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 50)", "INSERTED");  // 0
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1");      // 50: within the bound
    EXPECT_EQ(SumOf(1), "50");
    ExpectRoom(50);
}

TEST_F(AssertionDepartureTest, ADepartureAwayFromTheBoundIsStillAdmitted) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");
    Ok("INSERT INTO t VALUES (3, 1, 0)", "INSERTED");
    Ok("DELETE FROM t WHERE id = 2", "DELETED 1");  // a positive value leaving
    Ok("DELETE FROM t WHERE id = 3", "DELETED 1");  // a zero leaving
    EXPECT_EQ(SumOf(1), "-50");
    ExpectRoom(150);
}

TEST_F(AssertionDepartureTest, ALowerBoundCannotBeDeclaredSoNoMirrorExists) {
    // AS11: `>` and `>=` are refused at CREATE, so no group has a floor a
    // departing positive value could break.
    for (const char* op : {">=", ">"}) {
        const std::string reply = Run(std::string("CREATE ASSERTION floor ON t GROUP BY (grp) "
                                                  "CHECK SUM(x) ") + op + " 0");
        EXPECT_EQ(reply.rfind("ERR ", 0), 0u) << op << " -> " << reply;
    }
    EXPECT_EQ(Rows("SELECT name FROM sys.assertions").rows, (Table{{"cap"}}));
}

TEST_F(AssertionDepartureTest, AGroupMovingUpdateOfANegativeContributionIsRefused) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");
    Ok("INSERT INTO t VALUES (3, 1, -5)", "INSERTED");  // 85
    Violates("UPDATE t SET grp = 2 WHERE id = 1");       // group 1 would hold 135
    EXPECT_EQ(Rows("SELECT grp FROM t WHERE id = 1").rows, (Table{{"1"}}));
    EXPECT_EQ(SumOf(1), "85");
    ExpectRoom(15);
    // A move that leaves its group within the bound goes, and group 2 holds
    // what arrived.
    Ok("UPDATE t SET grp = 2 WHERE id = 3", "UPDATED 1");  // group 1 at 90
    EXPECT_EQ(SumOf(1), "90");
    EXPECT_EQ(SumOf(2), "-5");
    ExpectRoom(10);
}

TEST_F(AssertionDepartureTest, AMixedSignDeleteIsJudgedRowByRowInItsWalkOrder) {
    // The negative value is met first: refused, although the statement's
    // net effect (an empty group) fits. Conservative, and nothing is left
    // half done.
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");
    Violates("DELETE FROM t WHERE grp = 1");
    EXPECT_EQ(Rows("SELECT id FROM t WHERE grp = 1 ORDER BY id").rows, (Table{{"1"}, {"2"}}));
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);
    // The positive value met first (the lower key, placed second so its
    // arrival fits): every prefix of the walk is within the bound, and both
    // rows go.
    Ok("INSERT INTO t VALUES (12, 2, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (11, 2, 140)", "INSERTED");
    Ok("DELETE FROM t WHERE grp = 2", "DELETED 2");
    EXPECT_TRUE(Rows("SELECT id FROM t WHERE grp = 2").rows.empty());
}

TEST_F(AssertionDepartureTest, ARolledBackRefusedDeleteLeavesTheGroupAsItWas) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");
    Ok("INSERT INTO t VALUES (3, 1, 5)", "INSERTED");  // 95
    Session s;
    Ok("BEGIN", "BEGIN", &s);
    Ok("DELETE FROM t WHERE id = 3", "DELETED 1", &s);  // 90, reserved
    Violates("DELETE FROM t WHERE id = 1", &s);          // 140 would break the bound
    Ok("ROLLBACK", "ROLLBACK", &s);
    EXPECT_EQ(Rows("SELECT id FROM t WHERE grp = 1 ORDER BY id").rows,
              (Table{{"1"}, {"2"}, {"3"}}));
    EXPECT_EQ(SumOf(1), "95");
    ExpectRoom(5);
}

TEST_F(AssertionDepartureTest, AnAdmittedDeleteCountsWhileUndecidedAndItsRollbackGivesItBack) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 100)", "INSERTED");  // 50
    Session s;
    Session other;
    Ok("BEGIN", "BEGIN", &s);
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1", &s);  // 100, undecided
    // The raise is counted from its admission: nothing more fits.
    Violates("INSERT INTO t VALUES (3, 1, 1)", &other);
    Ok("ROLLBACK", "ROLLBACK", &s);
    EXPECT_EQ(SumOf(1), "50");
    ExpectRoom(50);
}

TEST_F(AssertionDepartureTest, ADeleteAndReinsertInOneTransactionIsJudgedAtEachStatement) {
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 100)", "INSERTED");  // 50
    Session s;
    Ok("BEGIN", "BEGIN", &s);
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1", &s);             // 100: fits
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED", &s);        // 50 again
    Ok("COMMIT", "COMMIT", &s);
    EXPECT_EQ(SumOf(1), "50");
    ExpectRoom(50);
}

TEST_F(AssertionDepartureTest, ATupleKeyUpdateOfANegativeContributionAtTheBoundIsNotAsked) {
    // The row leaves its key and arrives at the new one in the same group at
    // the same value: the aggregate is invariant, and nothing is checked.
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");  // 90
    Ok("UPDATE t SET id = 9 WHERE id = 1", "UPDATED 1");
    EXPECT_EQ(Rows("SELECT id FROM t WHERE grp = 1 ORDER BY id").rows, (Table{{"2"}, {"9"}}));
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);
    // With the group changed in the same statement, the departure is asked.
    Violates("UPDATE t SET id = 10, grp = 2 WHERE id = 9");
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);
}

// ---- An undecided reservation that lowers a group is not room -------------
//
// `assertion.md` §4.3: a reservation counts in its group's header from its
// record, whichever way it moves the aggregate, and its `ROLLBACK` gives it
// back with no bound asked. So an admission adds back what every other
// undecided transaction nets below zero on the group. Until goal run
// G1798346882535 the first cell pinned the wrong answer (two rows in a group
// under `CHECK COUNT(*) <= 1`); each cell below holds the refusal, or the
// admission the cure must not take away.
TEST_F(AssertionDepartureTest, AnUndecidedDeleteIsNotRoomUnderCount) {
    Ok("CREATE TABLE c (id int64, grp int64) BTREE", "CREATED");
    Ok("CREATE ASSERTION one ON c GROUP BY (grp) CHECK COUNT(*) <= 1", "CREATED");
    Ok("INSERT INTO c VALUES (1, 1)", "INSERTED");
    const auto refused = [&](const std::string& sql, Session* s) {
        const std::string reply = Run(sql, s);
        EXPECT_EQ(reply.rfind("ERR ASSERTION_VIOLATION", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find("\"one\""), std::string::npos) << reply;
    };
    Session deleter;
    Session other;
    Ok("BEGIN", "BEGIN", &deleter);
    Ok("DELETE FROM c WHERE id = 1", "DELETED 1", &deleter);  // undecided
    refused("INSERT INTO c VALUES (2, 1)", &other);           // its seat is not free yet
    // The deleter's own lowering is its own room, and once taken is no
    // one's.
    Ok("INSERT INTO c VALUES (3, 1)", "INSERTED", &deleter);
    refused("INSERT INTO c VALUES (2, 1)", &other);
    Ok("ROLLBACK", "ROLLBACK", &deleter);
    EXPECT_EQ(Rows("SELECT id FROM c WHERE grp = 1 ORDER BY id").rows, (Table{{"1"}}));
    refused("INSERT INTO c VALUES (2, 1)", &other);  // the rollback made the refusal true

    // Committed, the seat is free.
    Ok("BEGIN", "BEGIN", &deleter);
    Ok("DELETE FROM c WHERE id = 1", "DELETED 1", &deleter);
    refused("INSERT INTO c VALUES (2, 1)", &other);
    Ok("COMMIT", "COMMIT", &deleter);
    Ok("INSERT INTO c VALUES (2, 1)", "INSERTED", &other);
    EXPECT_EQ(Rows("SELECT id FROM c WHERE grp = 1 ORDER BY id").rows, (Table{{"2"}}));
}

TEST_F(AssertionDepartureTest, AnUndecidedGroupMovingUpdatesDepartureIsNotRoom) {
    Ok("INSERT INTO t VALUES (1, 1, 60)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 30)", "INSERTED");  // 90
    Session mover;
    Session other;
    Ok("BEGIN", "BEGIN", &mover);
    Ok("UPDATE t SET grp = 2 WHERE id = 1", "UPDATED 1", &mover);  // group 1 reads 30
    Violates("INSERT INTO t VALUES (3, 1, 20)", &other);  // 110 after a rollback
    Ok("INSERT INTO t VALUES (4, 1, 10)", "INSERTED", &other);  // 100 after a rollback: fits
    Ok("ROLLBACK", "ROLLBACK", &mover);
    EXPECT_EQ(SumOf(1), "100");
    ExpectRoom(0);
}

TEST_F(AssertionDepartureTest, AnUndecidedInsertOfANegativeValueIsNotRoom) {
    Ok("INSERT INTO t VALUES (1, 1, 90)", "INSERTED");
    Session lowering;
    Session other;
    Ok("BEGIN", "BEGIN", &lowering);
    Ok("INSERT INTO t VALUES (2, 1, -50)", "INSERTED", &lowering);  // the group reads 40
    Violates("INSERT INTO t VALUES (3, 1, 20)", &other);
    Ok("ROLLBACK", "ROLLBACK", &lowering);
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);
    // Committed, the room is there.
    Ok("INSERT INTO t VALUES (2, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (3, 1, 20)", "INSERTED", &other);
    EXPECT_EQ(SumOf(1), "60");
}

TEST_F(AssertionDepartureTest, AnUndecidedUpdateLoweringASummedValueIsNotRoom) {
    Ok("INSERT INTO t VALUES (1, 1, 90)", "INSERTED");
    Session lowering;
    Session other;
    Ok("BEGIN", "BEGIN", &lowering);
    Ok("UPDATE t SET x = 30 WHERE id = 1", "UPDATED 1", &lowering);  // the group reads 30
    Violates("INSERT INTO t VALUES (3, 1, 20)", &other);
    // Its own lowering is its own room.
    Ok("INSERT INTO t VALUES (4, 1, 60)", "INSERTED", &lowering);
    Ok("ROLLBACK", "ROLLBACK", &lowering);
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);

    Ok("BEGIN", "BEGIN", &lowering);
    Ok("UPDATE t SET x = 30 WHERE id = 1", "UPDATED 1", &lowering);
    Violates("INSERT INTO t VALUES (3, 1, 20)", &other);
    Ok("COMMIT", "COMMIT", &lowering);
    Ok("INSERT INTO t VALUES (3, 1, 20)", "INSERTED", &other);
    EXPECT_EQ(SumOf(1), "50");
}

// AS11's departure admission (was KG-378's residue): T2's `DELETE` of a
// negative value is asked as an arrival, and T1's undecided `DELETE` of a
// positive one is not room for it.
TEST_F(AssertionDepartureTest, ADepartureRaisingItsGroupIsNotAdmittedIntoAnUndecidedDeletesRoom) {
    Ok("INSERT INTO t VALUES (1, 1, 60)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (3, 1, 80)", "INSERTED");  // 90
    Session t1;
    Session t2;
    Ok("BEGIN", "BEGIN", &t1);
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1", &t1);  // the group reads 30
    Violates("DELETE FROM t WHERE id = 2", &t2);         // 140 after T1's rollback
    Ok("ROLLBACK", "ROLLBACK", &t1);
    EXPECT_EQ(SumOf(1), "90");
    ExpectRoom(10);

    Ok("BEGIN", "BEGIN", &t1);
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1", &t1);
    Ok("COMMIT", "COMMIT", &t1);
    Ok("DELETE FROM t WHERE id = 2", "DELETED 1", &t2);  // 80
    EXPECT_EQ(SumOf(1), "80");
    ExpectRoom(20);
}

// What a transaction raised and then lowered nets to nothing: no room is
// withheld from another for it.
TEST_F(AssertionDepartureTest, ALoweringThatNetsAgainstItsOwnEarlierRaiseWithholdsNoRoom) {
    Ok("INSERT INTO t VALUES (1, 1, 50)", "INSERTED");
    Session both;
    Session other;
    Ok("BEGIN", "BEGIN", &both);
    Ok("INSERT INTO t VALUES (2, 1, 40)", "INSERTED", &both);  // 90
    Ok("DELETE FROM t WHERE id = 2", "DELETED 1", &both);      // 50 again, net 0
    Ok("INSERT INTO t VALUES (3, 1, 50)", "INSERTED", &other); // 100 under either decide
    Ok("ROLLBACK", "ROLLBACK", &both);
    EXPECT_EQ(SumOf(1), "100");
    ExpectRoom(0);
}

// ---- KG-459: a relay resuming above the highest key it has seen ----------
//
// `heap-and-tuple.md` §4.1, §4.1a: issued keys follow the issue cursor, not
// commit order. The wrong answer pinned: a relay that read up to the key a
// later transaction committed, and resumes above it, never reads the earlier
// key that committed after it.
TEST_F(FuAdmittedAnswerTest, Kg459PinsARelayResumingAboveItsMarkSkippingAKeyThatCommittedLater) {
    Ok("CREATE TABLE outbox (id int64, v int64) BTREE", "CREATED");
    Session early;
    Session late;
    Ok("BEGIN", "BEGIN", &early);
    Ok("INSERT INTO outbox (v) VALUES (1)", "INSERTED", &early);  // the lower key, held open
    Ok("INSERT INTO outbox (v) VALUES (2)", "INSERTED", &late);   // the higher key, committed

    const auto first = Rows("SELECT id, v FROM outbox WHERE id > 0 ORDER BY id");
    ASSERT_EQ(first.rows.size(), 1u) << "the relay's first read";
    ASSERT_EQ(first.rows[0][1], "2");
    const std::string mark = first.rows[0][0];

    Ok("COMMIT", "COMMIT", &early);
    // Resumed above the mark: nothing - KG-459's skipped row.
    EXPECT_TRUE(Rows("SELECT id, v FROM outbox WHERE id > " + mark + " ORDER BY id").rows.empty());
    // The row is there, below the mark.
    const auto all = Rows("SELECT id, v FROM outbox ORDER BY id");
    ASSERT_EQ(all.rows.size(), 2u);
    EXPECT_EQ(all.rows[0][1], "1");
    EXPECT_LT(std::stoull(all.rows[0][0]), std::stoull(mark));
}

}  // namespace
}  // namespace kds::server
