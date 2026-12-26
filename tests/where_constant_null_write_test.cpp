// PLAN-AB-001-S2: `<literal> IS [NOT] NULL` folded out of an `UPDATE`'s, a
// `DELETE`'s and a `SELECT ... FOR UPDATE`'s WHERE
// (instructions/v3.7.0/workorder-plan-ab-001-constant-null-tests-folded.md).
//
// `[quiet-wrong]`: a FALSE WHERE read as no WHERE writes every row, so each
// cell here reads the relation after the statement, not its reply alone.

#include <string>

#include <gtest/gtest.h>

#include "lock_family_fixture.hpp"
#include "where_constant_null_trees.hpp"

namespace kds::server {
namespace {

class ConstantNullWriteTest : public LockFamilyTest {
protected:
    void SetUp() override {
        LockFamilyTest::SetUp();
        Load("BTREE");
    }

    // t: ids 1..6, v = 10*id (indexed), n nullable: NULL on 2 and 5.
    void Load(const std::string& placement) {
        Ok("DROP TABLE t");
        if (loaded_) Ok("DROP TABLE u");
        loaded_ = true;
        Ok("CREATE TABLE t (id int64, v int64, sym varchar, n int64 NULL) " + placement);
        Ok("CREATE INDEX t_by_v ON t (v)");
        Ok("INSERT INTO t VALUES (1, 10, 'a', 1), (2, 20, 'b', NULL), (3, 30, 'a', 3), "
           "(4, 40, 'b', 1), (5, 50, 'a', NULL), (6, 60, 'c', 6)");
        Ok("CREATE TABLE u (id int64, w int64 NULL) " + placement);
        Ok("INSERT INTO u VALUES (1, 1), (2, 2), (3, 3), (4, NULL)");
    }

    std::string In(Session& session, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &session).response;
    }
    void Ok(const std::string& sql) {
        const std::string reply = Local(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    void RefusedAt(const std::string& sql, const std::string& token) {
        const std::string before = Rows();
        const std::string reply = Local(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find("byte " + std::to_string(sql.find(token))), std::string::npos)
            << sql << " -> " << reply;
        EXPECT_EQ(Rows(), before) << sql;
    }

    // `sql` inside a transaction that is rolled back: its reply, and the
    // relation as it left it.
    std::string Effect(const std::string& sql) {
        Session s;
        EXPECT_EQ(In(s, "BEGIN").rfind("BEGIN", 0), 0u);
        std::string out = In(s, sql);
        out += " | " + In(s, "SELECT * FROM t ORDER BY id");
        EXPECT_EQ(In(s, "ROLLBACK").rfind("ROLL", 0), 0u);
        return out;
    }

    bool loaded_ = false;
};

// H1 for a write and a locking read, over both placements.
TEST_F(ConstantNullWriteTest, ARandomTreeWritesAsItsUnfoldedTwin) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Load(placement);
        const std::string rows = Rows();
        TwinWhereTrees trees(1217);
        int wrote = 0;
        int none = 0;
        for (int i = 0; i < 400; ++i) {
            const TwinWhere p = trees.Tree();
            for (const auto& [head, tail] :
                 {std::pair<std::string, std::string>{"UPDATE t SET v = v + 1, n = 9 WHERE ", ""},
                  {"UPDATE t SET v = 0 WHERE ", " RETURNING id, v"},
                  {"DELETE FROM t WHERE ", ""},
                  {"SELECT id FROM t WHERE ", " FOR UPDATE"}}) {
                const std::string effect = Effect(head + p.folded + tail);
                ASSERT_EQ(effect, Effect(head + p.twin + tail)) << placement << head << p.folded;
                ASSERT_NE(effect.rfind("ERR", 0), 0u) << head << p.folded << " -> " << effect;
                if (head[0] == 'D') (effect.rfind("DELETED 0", 0) == 0 ? none : wrote)++;
            }
        }
        EXPECT_EQ(Rows(), rows);
        EXPECT_GT(wrote, 50);
        EXPECT_GT(none, 50);
    }
}

TEST_F(ConstantNullWriteTest, FalseWritesNoRowAndTrueEveryRow) {
    const std::string rows = Rows();
    EXPECT_EQ(Local("DELETE FROM t WHERE 7 IS NULL"), "DELETED 0");
    EXPECT_EQ(Local("UPDATE t SET v = 0 WHERE NULL IS NOT NULL"), "UPDATED 0");
    EXPECT_EQ(Local("DELETE FROM t WHERE 7 IS NULL AND id = 3"), "DELETED 0");
    EXPECT_EQ(Rows(), rows);
    EXPECT_EQ(Local("UPDATE t SET n = 0 WHERE NULL IS NULL"), "UPDATED 6");
    EXPECT_EQ(Local("DELETE FROM t WHERE NULL IS NULL OR id = 1"), "DELETED 6");
    EXPECT_EQ(Rows(), "id,v,sym,n");
}

// H2 for a write: the arm and what it examined are the reduced text's.
TEST_F(ConstantNullWriteTest, TheArmIsTheStatementWrittenWithoutIt) {
    for (const auto& [folded, reduced] :
         {std::pair<const char*, const char*>{"(5 IS NULL OR id = 5)", "id = 5"},
          {"(20 IS NULL OR v = 20)", "v = 20"},
          {"NULL IS NULL AND id BETWEEN 2 AND 4", "id BETWEEN 2 AND 4"},
          {"(NULL IS NULL OR id IN (SELECT id FROM u)) AND id IN (2, 4)", "id IN (2, 4)"}}) {
        const std::string analyzed = Local("ANALYZE UPDATE t SET n = 1 WHERE " + std::string(folded));
        const std::string line = "\\nfolded null_tests=";
        EXPECT_NE(analyzed.find(line), std::string::npos) << analyzed;
        EXPECT_EQ(LessToLineEnd(analyzed, line),
                  Local("ANALYZE UPDATE t SET n = 1 WHERE " + std::string(reduced)));
    }
    EXPECT_EQ(Local("ANALYZE DELETE FROM t WHERE 7 IS NULL AND id IN (SELECT id FROM u)"),
              "analyze rows=0 class=Delete\\nfolded null_tests=20:false\\n"
              "write Range t range=empty\\nexamined rows=0 pages=0");
}

TEST_F(ConstantNullWriteTest, AnUpdateOfTheTupleKeyIsHeldToTheFoldedWhere) {
    EXPECT_EQ(Local("UPDATE t SET id = 100 WHERE (6 IS NULL OR id = 6)"), "UPDATED 1");
    EXPECT_EQ(Local("UPDATE t SET id = 200 WHERE NULL IS NULL AND id = 100"), "UPDATED 1");
    EXPECT_EQ(Local("UPDATE t SET id = 300 WHERE 7 IS NULL AND id = 200"), "UPDATED 0");
    EXPECT_EQ(Local("SELECT id FROM t WHERE id > 5"), "id\\n200");
    RefusedAt("UPDATE t SET id = 300 WHERE (NULL IS NULL OR id = 200)", "id = 300");
}

TEST_F(ConstantNullWriteTest, AnotherRelationInFromOrUsing) {
    EXPECT_EQ(Local("UPDATE t SET n = 5 FROM u WHERE (NULL IS NULL OR u.w = 1) AND u.id = t.id"),
              "UPDATED 4");
    EXPECT_EQ(Local("UPDATE t SET n = 6 FROM u WHERE (2 IS NULL OR u.w = 2) AND u.id = t.id"),
              "UPDATED 1");
    const std::string rows = Rows();
    EXPECT_EQ(Local("UPDATE t SET n = 7 FROM u WHERE 7 IS NULL AND u.id = t.id"), "UPDATED 0");
    EXPECT_EQ(Local("DELETE FROM t USING u WHERE 7 IS NULL"), "DELETED 0");
    EXPECT_EQ(Rows(), rows);
    RefusedAt("DELETE FROM t USING u WHERE 7 IS NULL AND u.nosuch = 1", "u.nosuch");
    RefusedAt("DELETE FROM t USING nosuch WHERE 7 IS NULL", "nosuch");
    EXPECT_EQ(Local("DELETE FROM t USING u WHERE (3 IS NULL OR u.w = 3) AND u.id = t.id"),
              "DELETED 1");
}

TEST_F(ConstantNullWriteTest, ADroppedConditionIsStillChecked) {
    RefusedAt("DELETE FROM t WHERE NULL IS NULL OR nosuch = 1", "nosuch");
    RefusedAt("DELETE FROM t WHERE 7 IS NULL AND nosuch = 1", "nosuch");
    RefusedAt("UPDATE t SET v = 1 WHERE 7 IS NULL AND v = 'abc'", "'abc'");
    RefusedAt("UPDATE t SET v = 1 WHERE NULL IS NULL OR id IN (SELECT id FROM nosuch)", "nosuch");
    RefusedAt("UPDATE t SET nosuch = 1 WHERE 7 IS NULL", "nosuch");
    // Not evaluated (Q4): four rows where a scalar subquery takes one.
    EXPECT_EQ(Local("UPDATE t SET n = 1 WHERE id = (SELECT id FROM u) OR NULL IS NULL"),
              "UPDATED 6");
}

// R5: no row lock, no window, no foreign key parent asked for.
TEST_F(ConstantNullWriteTest, AFalseWhereLocksNoRow) {
    Ok("CREATE TABLE child (id int64, t_id int64 REFERENCES t) BTREE");
    Ok("INSERT INTO child VALUES (1, 1)");
    Session a;
    ASSERT_EQ(In(a, "BEGIN").rfind("BEGIN", 0), 0u);
    EXPECT_EQ(In(a, "SELECT id FROM t WHERE 7 IS NULL FOR UPDATE"), "id");
    EXPECT_EQ(In(a, "SELECT id FROM t WHERE 7 IS NULL AND id < 5 ORDER BY id LIMIT 2 FOR UPDATE"),
              "id");
    EXPECT_EQ(In(a, "UPDATE t SET v = 0 WHERE 7 IS NULL"), "UPDATED 0");
    EXPECT_EQ(In(a, "DELETE FROM t WHERE 7 IS NULL"), "DELETED 0");
    // A parent that is there, and one that is not.
    EXPECT_EQ(In(a, "UPDATE child SET t_id = 2 WHERE 7 IS NULL"), "UPDATED 0");
    EXPECT_EQ(In(a, "UPDATE child SET t_id = 99 WHERE 7 IS NULL"), "UPDATED 0");
    EXPECT_EQ(Local("UPDATE t SET v = v + 1"), "UPDATED 6");
    EXPECT_EQ(Local("DELETE FROM t WHERE id = 2"), "DELETED 1");
    EXPECT_EQ(In(a, "COMMIT").rfind("COMMIT", 0), 0u);
}

TEST_F(ConstantNullWriteTest, AFoldedLockingReadClaimsTheReducedWheresRows) {
    Session a;
    ASSERT_EQ(In(a, "BEGIN").rfind("BEGIN", 0), 0u);
    EXPECT_EQ(In(a, "SELECT id FROM t WHERE (NULL IS NULL OR v = 1) AND id = 2 FOR UPDATE"),
              "id\\n2");
    EXPECT_EQ(In(a, "SELECT id FROM t WHERE (30 IS NULL OR v = 30) FOR UPDATE"), "id\\n3");
    EXPECT_EQ(Local("UPDATE t SET n = 0 WHERE id = 4"), "UPDATED 1");
    for (const char* held : {"2", "3"}) {
        const std::string sql = std::string("UPDATE t SET n = 0 WHERE id = ") + held;
        EXPECT_EQ(Local(sql).rfind("ERR", 0), 0u) << sql;
    }
    EXPECT_EQ(In(a, "ROLLBACK").rfind("ROLL", 0), 0u);
}

TEST_F(ConstantNullWriteTest, ALockingReadThroughAViewWhoseBodyFolds) {
    Ok("CREATE VIEW some AS SELECT id, v FROM t WHERE (NULL IS NULL OR n = 1) AND id < 4");
    Ok("CREATE VIEW none AS SELECT id, v FROM t WHERE 7 IS NULL AND id < 4");
    EXPECT_EQ(Effect("SELECT id FROM some WHERE (20 IS NULL OR v = 20) FOR UPDATE").rfind(
                  "id\\n2 |", 0),
              0u);
    Session a;
    ASSERT_EQ(In(a, "BEGIN").rfind("BEGIN", 0), 0u);
    // The reader's window and the body's, and a FALSE on either side.
    EXPECT_EQ(In(a, "SELECT id FROM none WHERE id BETWEEN 1 AND 3 FOR UPDATE"), "id");
    EXPECT_EQ(In(a, "SELECT id FROM some WHERE 7 IS NULL AND id > 1 FOR UPDATE"), "id");
    EXPECT_EQ(In(a, "SELECT id FROM none WHERE id IN (SELECT id FROM u) FOR UPDATE"), "id");
    EXPECT_EQ(Local("UPDATE t SET v = v + 1"), "UPDATED 6");
    EXPECT_EQ(In(a, "COMMIT").rfind("COMMIT", 0), 0u);
}

// A SET value's subquery is a SELECT of its own, and folds as one.
TEST_F(ConstantNullWriteTest, ASetValuesSubqueryFolds) {
    EXPECT_EQ(Local("UPDATE t SET n = (SELECT id FROM u WHERE (3 IS NULL OR w = 3)) WHERE id = 1"),
              "UPDATED 1");
    EXPECT_EQ(Local("UPDATE t SET n = (SELECT id FROM u WHERE 7 IS NULL) WHERE id = 4"),
              "UPDATED 1");
    EXPECT_EQ(Local("SELECT id FROM t WHERE n IS NULL OR n = 3 ORDER BY id"),
              "id\\n1\\n2\\n3\\n4\\n5");
}

}  // namespace
}  // namespace kds::server
