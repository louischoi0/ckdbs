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

// ---- KG-378: a departure that raises a SUM -------------------------------
//
// `assertion.md` AS11, §5's table: a `DELETE`'s departure is reserved with no
// admission check. The wrong answer pinned: the `DELETE` is accepted and the
// group then sums to 140 under `CHECK SUM(x) <= 100`.
TEST_F(FuAdmittedAnswerTest, Kg378PinsADeleteOfANegativeContributionAdmittedAboveTheBound) {
    Ok("CREATE TABLE t (id int64, grp int64, x int64) BTREE", "CREATED");
    Ok("CREATE ASSERTION cap ON t GROUP BY (grp) CHECK SUM(x) <= 100", "CREATED");
    Ok("INSERT INTO t VALUES (1, 1, -50)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 1, 140)", "INSERTED");  // the group sums to 90
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1");      // KG-378: admitted
    EXPECT_EQ(Rows("SELECT SUM(x) FROM t WHERE grp = 1").rows, (Table{{"140"}}));
    // The bound is still enforced on an arrival.
    EXPECT_NE(Run("INSERT INTO t VALUES (3, 1, 0)").find("ERR ASSERTION_VIOLATION"),
              std::string::npos);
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
