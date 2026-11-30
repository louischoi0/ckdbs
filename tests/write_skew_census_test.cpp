// EK-S0's census (instructions/v3.2.0/workorder-ek-write-skew-outside-named-units.md
// §2, §7): the write skews the named units of `docs/spec/txn.md` §5 do not
// close, each as two transactions on the two-core rig - one session a core -
// at `REPEATABLE READ` and at `READ COMMITTED`.
//
// Every cell pins what the engine does today. A cell named "...BothCommit"
// is an invariant the schema cannot declare, broken by two transactions that
// each checked it: it is the cell a later build of the order's K1 or K2
// turns into "one refused or waiting". A cell beside it is the recipe that
// closes the shape today, or the limit of that recipe.
//
// The interleave is fixed, not raced: the test thread dispatches each
// statement on its core's dispatcher in turn, so both transactions' reads
// precede both writes; under `REPEATABLE READ` each reads at its `BEGIN`'s
// view, under `READ COMMITTED` at its statement's. A dispatch with no
// reactor to park on names
// the holder where a served statement would wait (`locking_read_rig_test.cpp`),
// so "refused `TXN_CONFLICT`" below reads "waits for the holder's decide".

#include "two_core_rig.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "kds/server/session.hpp"

namespace kds::server {
namespace {

bool StartsWith(const std::string& reply, std::string_view prefix) {
    return reply.rfind(prefix, 0) == 0;
}

// The rows of a reply: one `\n` (the two characters) before each. A refusal
// holds none, so it is a failure here, never a count of 0.
std::size_t RowCount(const std::string& reply) {
    EXPECT_FALSE(StartsWith(reply, "ERR")) << reply;
    std::size_t rows = 0;
    for (std::size_t at = reply.find("\\n"); at != std::string::npos;
         at = reply.find("\\n", at + 2)) {
        ++rows;
    }
    return rows;
}

// The parameter: the level both transactions run at.
class WriteSkewCensusTest : public ::testing::TestWithParam<bool> {
protected:
    void SetUp() override {
        auto opened = TwoCoreRig::Open();
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
    }

    CommandDispatcher& D(std::uint32_t core) { return rig_->core(core).dispatcher(); }
    // Autocommit, on core 0: the schema, its rows and the final reads.
    std::string Run(const std::string& sql) { return D(0).Dispatch(sql).response; }
    void Setup(std::initializer_list<const char*> statements) {
        for (const char* sql : statements) {
            const std::string reply = Run(sql);
            ASSERT_FALSE(StartsWith(reply, "ERR")) << sql << ": " << reply;
        }
    }
    // Transaction 1 is core 0's session, transaction 2 core 1's.
    std::string T1(const std::string& sql) { return D(0).Dispatch(sql, &s1_).response; }
    std::string T2(const std::string& sql) { return D(1).Dispatch(sql, &s2_).response; }
    void BeginBoth() {
        const char* begin = GetParam() ? "BEGIN ISOLATION LEVEL REPEATABLE READ"
                                       : "BEGIN ISOLATION LEVEL READ COMMITTED";
        ASSERT_TRUE(StartsWith(T1(begin), "BEGIN"));
        ASSERT_TRUE(StartsWith(T2(begin), "BEGIN"));
    }
    void BothCommit() {
        EXPECT_TRUE(StartsWith(T1("COMMIT"), "COMMIT"));
        EXPECT_TRUE(StartsWith(T2("COMMIT"), "COMMIT"));
    }

    std::unique_ptr<TwoCoreRig> rig_;
    Session s1_;
    Session s2_;
};

// ---- Shape 1: a lower bound ------------------------------------------------
//
// `oncall`: a ward's doctors, `off` 0 while on call. The invariant no
// declaration states: at least one row of a ward has `off = 0`.

constexpr const char* kOncall = "CREATE TABLE oncall (id int64, ward int64, off int64) BTREE";
constexpr const char* kOnCallInWard7 = "SELECT id FROM oncall WHERE ward = 7 AND off = 0";

TEST_P(WriteSkewCensusTest, Shape1TwoDeparturesBelowALowerBoundBothCommit) {
    Setup({kOncall, "INSERT INTO oncall VALUES (1, 7, 0), (2, 7, 0)"});
    BeginBoth();
    // Each sees two on call, so each may leave.
    EXPECT_EQ(RowCount(T1(kOnCallInWard7)), 2u);
    EXPECT_EQ(RowCount(T2(kOnCallInWard7)), 2u);
    EXPECT_EQ(T1("UPDATE oncall SET off = 1 WHERE id = 1"), "UPDATED 1");
    EXPECT_EQ(T2("UPDATE oncall SET off = 1 WHERE id = 2"), "UPDATED 1");
    BothCommit();
    EXPECT_EQ(RowCount(Run(kOnCallInWard7)), 0u) << "the ward kept a doctor on call";
}

TEST_P(WriteSkewCensusTest, Shape1AnUpperBoundOnTheComplementRefusesTheSecondDeparture) {
    // The recipe (the order's §2, shape 1): with a ward's population fixed
    // at 2, "at least one on call" is "at most one off", an upper bound an
    // assertion declares. A departure is an arrival in the complement, and
    // the first one's reservation is counted against the second
    // (`assertion.md` §4.3).
    Setup({kOncall, "INSERT INTO oncall VALUES (1, 7, 0), (2, 7, 0)",
           "CREATE ASSERTION ward_off_cap ON oncall GROUP BY (ward) CHECK SUM(off) <= 1"});
    BeginBoth();
    EXPECT_EQ(RowCount(T1(kOnCallInWard7)), 2u);
    EXPECT_EQ(RowCount(T2(kOnCallInWard7)), 2u);
    EXPECT_EQ(T1("UPDATE oncall SET off = 1 WHERE id = 1"), "UPDATED 1");
    const std::string second = T2("UPDATE oncall SET off = 1 WHERE id = 2");
    EXPECT_TRUE(StartsWith(second, "ERR ASSERTION_VIOLATION")) << second;
    EXPECT_TRUE(StartsWith(T1("COMMIT"), "COMMIT"));
    ASSERT_TRUE(StartsWith(T2("ROLLBACK"), "ROLLBACK"));
    EXPECT_EQ(RowCount(Run(kOnCallInWard7)), 1u);
}

TEST_P(WriteSkewCensusTest, Shape1TheComplementsOneBoundRefusesADepartureALargerWardCouldAfford) {
    // The recipe's limit: one literal bound for every group. Ward 8 has
    // three doctors, and its second departure would leave one on call - the
    // invariant holds - but the bound written for a ward of two refuses it.
    Setup({kOncall, "INSERT INTO oncall VALUES (1, 7, 0), (2, 7, 0), (3, 8, 0), (4, 8, 0), (5, 8, 0)",
           "CREATE ASSERTION ward_off_cap ON oncall GROUP BY (ward) CHECK SUM(off) <= 1"});
    BeginBoth();
    EXPECT_EQ(T1("UPDATE oncall SET off = 1 WHERE id = 3"), "UPDATED 1");
    EXPECT_TRUE(StartsWith(T1("COMMIT"), "COMMIT"));
    const std::string second = T2("UPDATE oncall SET off = 1 WHERE id = 4");
    EXPECT_TRUE(StartsWith(second, "ERR ASSERTION_VIOLATION")) << second;
    ASSERT_TRUE(StartsWith(T2("ROLLBACK"), "ROLLBACK"));
    EXPECT_EQ(RowCount(Run("SELECT id FROM oncall WHERE ward = 8 AND off = 0")), 2u);
}

// ---- Shape 2: a condition over two relations --------------------------------
//
// One customer's two accounts, a relation each. The invariant: the two
// balances sum to no less than zero. An assertion is one relation's.

constexpr const char* kChecking = "CREATE TABLE checking (id int64, bal int64) BTREE";
constexpr const char* kSavings = "CREATE TABLE savings (id int64, bal int64) BTREE";

TEST_P(WriteSkewCensusTest, Shape2TwoWithdrawalsOverTwoRelationsBothCommit) {
    Setup({kChecking, kSavings, "INSERT INTO checking VALUES (1, 100)",
           "INSERT INTO savings VALUES (1, 100)"});
    BeginBoth();
    // Each reads both balances - 200 in all - and withdraws 150 from one.
    EXPECT_EQ(T1("SELECT bal FROM checking WHERE id = 1"), "bal\\n100");
    EXPECT_EQ(T1("SELECT bal FROM savings WHERE id = 1"), "bal\\n100");
    EXPECT_EQ(T2("SELECT bal FROM checking WHERE id = 1"), "bal\\n100");
    EXPECT_EQ(T2("SELECT bal FROM savings WHERE id = 1"), "bal\\n100");
    EXPECT_EQ(T1("UPDATE checking SET bal = bal - 150 WHERE id = 1"), "UPDATED 1");
    EXPECT_EQ(T2("UPDATE savings SET bal = bal - 150 WHERE id = 1"), "UPDATED 1");
    BothCommit();
    EXPECT_EQ(Run("SELECT bal FROM checking WHERE id = 1"), "bal\\n-50");
    EXPECT_EQ(Run("SELECT bal FROM savings WHERE id = 1"), "bal\\n-50");
}

TEST_P(WriteSkewCensusTest, Shape2ALockingReadOfARowBothReadSerializesThem) {
    // The recipe: both writers claim one row they both read - here the
    // checking row - whichever account each then debits.
    Setup({kChecking, kSavings, "INSERT INTO checking VALUES (1, 100)",
           "INSERT INTO savings VALUES (1, 100)"});
    BeginBoth();
    EXPECT_EQ(T1("SELECT bal FROM checking WHERE id = 1 FOR UPDATE"), "bal\\n100");
    const std::string second = T2("SELECT bal FROM checking WHERE id = 1 FOR UPDATE");
    EXPECT_TRUE(StartsWith(second, "ERR TXN_CONFLICT")) << second;
    ASSERT_TRUE(StartsWith(T2("ROLLBACK"), "ROLLBACK"));
    EXPECT_EQ(T1("UPDATE checking SET bal = bal - 150 WHERE id = 1"), "UPDATED 1");
    EXPECT_TRUE(StartsWith(T1("COMMIT"), "COMMIT"));
}

// ---- Shape 3: a check on absence over a predicate that is no key window ------
//
// `booking`: a room held over `[s, e)`. The invariant: no two rows of one
// room overlap. No unique index names an overlap.

constexpr const char* kBooking =
    "CREATE TABLE booking (id int64, room int64, s int64, e int64) BTREE";
constexpr const char* kOverlap1 = "SELECT id FROM booking WHERE room = 7 AND s < 12 AND e > 10";
constexpr const char* kOverlap2 = "SELECT id FROM booking WHERE room = 7 AND s < 13 AND e > 11";

TEST_P(WriteSkewCensusTest, Shape3TwoInsertsAfterACheckOnAbsenceBothCommit) {
    Setup({kBooking});
    BeginBoth();
    EXPECT_EQ(RowCount(T1(kOverlap1)), 0u);
    EXPECT_EQ(RowCount(T2(kOverlap2)), 0u);
    EXPECT_TRUE(StartsWith(T1("INSERT INTO booking VALUES (101, 7, 10, 12)"), "INSERTED"));
    EXPECT_TRUE(StartsWith(T2("INSERT INTO booking VALUES (102, 7, 11, 13)"), "INSERTED"));
    BothCommit();
    EXPECT_EQ(RowCount(Run("SELECT id FROM booking WHERE room = 7 AND s < 13 AND e > 10")), 2u)
        << "the room is not booked twice over [11, 12)";
}

TEST_P(WriteSkewCensusTest, Shape3ALockingReadOverThePredicateClaimsNoAbsentRow) {
    // EK-R3's statement of today's clause: over a predicate that bounds no
    // tuple key, `FOR UPDATE` claims the rows it returns - here none - so
    // the check on absence is as open with the clause as without it. What
    // narrows the shape, a window on the tuple key declared whole, is
    // `locking_read_test.cpp`'s `AnInsertIntoADeclaredWindowWaitsForTheHolder`.
    Setup({kBooking, "INSERT INTO booking VALUES (1, 9, 0, 1)"});
    BeginBoth();
    EXPECT_EQ(RowCount(T1(std::string(kOverlap1) + " FOR UPDATE")), 0u);
    EXPECT_EQ(RowCount(T2(std::string(kOverlap2) + " FOR UPDATE")), 0u);
    EXPECT_TRUE(StartsWith(T1("INSERT INTO booking VALUES (101, 7, 10, 12)"), "INSERTED"));
    EXPECT_TRUE(StartsWith(T2("INSERT INTO booking VALUES (102, 7, 11, 13)"), "INSERTED"));
    BothCommit();
    EXPECT_EQ(RowCount(Run("SELECT id FROM booking WHERE room = 7 AND s < 13 AND e > 10")), 2u);
}

// ---- Shape 4: read-then-write on rows the writer does not update ------------
//
// Two accounts of one relation, and the same invariant as shape 2: each
// transaction reads the row it does not write.

constexpr const char* kAcct = "CREATE TABLE acct (id int64, bal int64) BTREE";

TEST_P(WriteSkewCensusTest, Shape4EachReadsTheOthersRowAndBothCommit) {
    Setup({kAcct, "INSERT INTO acct VALUES (1, 100), (2, 100)"});
    BeginBoth();
    EXPECT_EQ(T1("SELECT bal FROM acct WHERE id = 2"), "bal\\n100");
    EXPECT_EQ(T2("SELECT bal FROM acct WHERE id = 1"), "bal\\n100");
    EXPECT_EQ(T1("UPDATE acct SET bal = bal - 150 WHERE id = 1"), "UPDATED 1");
    EXPECT_EQ(T2("UPDATE acct SET bal = bal - 150 WHERE id = 2"), "UPDATED 1");
    BothCommit();
    EXPECT_EQ(Run("SELECT bal FROM acct WHERE id = 1"), "bal\\n-50");
    EXPECT_EQ(Run("SELECT bal FROM acct WHERE id = 2"), "bal\\n-50");
}

TEST_P(WriteSkewCensusTest, Shape4ALockingReadOfTheRowReadRefusesItsWriter) {
    // The recipe: the read asks `FOR UPDATE`, and the other transaction's
    // write of that row meets the claim.
    Setup({kAcct, "INSERT INTO acct VALUES (1, 100), (2, 100)"});
    BeginBoth();
    EXPECT_EQ(T1("SELECT bal FROM acct WHERE id = 2 FOR UPDATE"), "bal\\n100");
    EXPECT_EQ(T2("SELECT bal FROM acct WHERE id = 1 FOR UPDATE"), "bal\\n100");
    const std::string write = T1("UPDATE acct SET bal = bal - 150 WHERE id = 1");
    EXPECT_TRUE(StartsWith(write, "ERR TXN_CONFLICT")) << write;
    ASSERT_TRUE(StartsWith(T1("ROLLBACK"), "ROLLBACK"));
    EXPECT_EQ(T2("UPDATE acct SET bal = bal - 150 WHERE id = 2"), "UPDATED 1");
    EXPECT_TRUE(StartsWith(T2("COMMIT"), "COMMIT"));
    EXPECT_EQ(Run("SELECT bal FROM acct WHERE id = 1"), "bal\\n100");
}

TEST_P(WriteSkewCensusTest, Shape4TwoLockingReadersOfOneRowExcludeEachOther) {
    // What the recipe costs, and what a share strength (the order's K2)
    // would remove: neither transaction writes row 1, each needs only its
    // writer kept out, and the one clause there is serializes them.
    Setup({kAcct, "INSERT INTO acct VALUES (1, 100), (2, 100)"});
    BeginBoth();
    EXPECT_EQ(T1("SELECT bal FROM acct WHERE id = 1 FOR UPDATE"), "bal\\n100");
    const std::string second = T2("SELECT bal FROM acct WHERE id = 1 FOR UPDATE");
    EXPECT_TRUE(StartsWith(second, "ERR TXN_CONFLICT")) << second;
    ASSERT_TRUE(StartsWith(T2("ROLLBACK"), "ROLLBACK"));
    ASSERT_TRUE(StartsWith(T1("ROLLBACK"), "ROLLBACK"));
}

INSTANTIATE_TEST_SUITE_P(Levels, WriteSkewCensusTest, ::testing::Bool(),
                         [](const ::testing::TestParamInfo<bool>& info) {
                             return info.param ? "RepeatableRead" : "ReadCommitted";
                         });

}  // namespace
}  // namespace kds::server
