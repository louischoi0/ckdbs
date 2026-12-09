// **KG-521: a Cabin set banked above a reader's snapshot is not served to it**
// (`cabin.md` §6a, `known-gaps.md` KG-521).
//
// A reader that holds a view and no transaction id - a `READ ONLY`
// transaction, an autocommit `SELECT` - is invisible to the bank's gate
// (`AnyUnresolved` counts ids). A set another session banks after a commit
// the reader cannot see holds no entry for a row that commit deleted or moved
// off the value, and the reader's snapshot is still entitled to that row. The
// set carries the snapshot it was banked at and is served only to a reader
// whose snapshot is at or above it; an older reader walks.
//
// Three sessions on one dispatcher, on one thread.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "sim/instance.hpp"
#include "view_text.hpp"

namespace kds::server {
namespace {

class CabinOlderSnapshotTest : public ::testing::Test {
protected:
    void SetUp() override {
        sim::SimInstance::Options options;
        options.cabins = true;
        auto created = sim::SimInstance::Create(options);
        ASSERT_TRUE(created.ok()) << created.status().message();
        db_ = std::move(created.value());
        Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
        Ok("CREATE CABIN ON t(v)", "CREATED");
        Ok("INSERT INTO t VALUES (1, 5)", "INSERTED");
        Ok("INSERT INTO t VALUES (2, 5)", "INSERTED");
        Ok("INSERT INTO t VALUES (3, 6)", "INSERTED");
    }

    std::string Run(const std::string& sql, Session* s) {
        return db_->dispatcher().Dispatch(sql, s).response;
    }
    void Ok(const std::string& sql, const char* prefix, Session* s = nullptr) {
        const std::string reply = s == nullptr ? db_->Execute(sql) : Run(sql, s);
        ASSERT_EQ(reply.rfind(prefix, 0), 0u) << sql << " -> " << reply;
    }
    std::vector<std::vector<std::string>> Rows(const std::string& sql, Session* s) {
        return testing_view::ReadViewText(Run(sql, s)).rows;
    }
    using Table = std::vector<std::vector<std::string>>;

    std::unique_ptr<sim::SimInstance> db_;
};

// A deletes nothing and holds no id; B's delete commits above A's snapshot;
// C's probe banks the set without row 1. A's probe is answered from its own
// snapshot: rows 1 and 2.
TEST_F(CabinOlderSnapshotTest, AReadOnlyTransactionIsNotServedASetBankedAboveItsSnapshot) {
    Session a, b, c;
    Ok("BEGIN READ ONLY ISOLATION LEVEL REPEATABLE READ", "BEGIN", &a);
    ASSERT_EQ(Rows("SELECT id FROM t WHERE id = 3", &a), (Table{{"3"}}));  // A's view is minted
    Ok("DELETE FROM t WHERE id = 1", "DELETED 1", &b);
    const std::string banked = Run("ANALYZE SELECT id FROM t WHERE v = 5", &c);
    ASSERT_NE(banked.find("cabin_recorded=1"), std::string::npos) << banked;
    // A newer reader is served the set, so the cure keeps the hit.
    const std::string served = Run("ANALYZE SELECT id FROM t WHERE v = 5", &c);
    EXPECT_NE(served.find("cabin_hits=1"), std::string::npos) << served;
    EXPECT_EQ(Rows("SELECT id FROM t WHERE v = 5 ORDER BY id", &a), (Table{{"1"}, {"2"}}));
    Ok("COMMIT", "COMMIT", &a);
    EXPECT_EQ(Rows("SELECT id FROM t WHERE v = 5 ORDER BY id", &a), (Table{{"2"}}));
}

// The same through an `UPDATE` that moves row 1 off the value.
TEST_F(CabinOlderSnapshotTest, AnUpdateOffTheValueAboveAReadersSnapshotDoesNotHideTheRowFromIt) {
    Session a, b, c;
    Ok("BEGIN READ ONLY ISOLATION LEVEL REPEATABLE READ", "BEGIN", &a);
    ASSERT_EQ(Rows("SELECT id FROM t WHERE id = 3", &a), (Table{{"3"}}));
    Ok("UPDATE t SET v = 7 WHERE id = 1", "UPDATED 1", &b);
    const std::string banked = Run("ANALYZE SELECT id FROM t WHERE v = 5", &c);
    ASSERT_NE(banked.find("cabin_recorded=1"), std::string::npos) << banked;
    EXPECT_EQ(Rows("SELECT id FROM t WHERE v = 5 ORDER BY id", &a), (Table{{"1"}, {"2"}}));
    EXPECT_EQ(Rows("SELECT id FROM t WHERE v = 7 ORDER BY id", &a), (Table{}));
    Ok("COMMIT", "COMMIT", &a);
}

}  // namespace
}  // namespace kds::server
