#include <gtest/gtest.h>
#include <pthread.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/trail_recorder.hpp"
#include "kds/storage/in_memory_page_store.hpp"

// The query layer (BU-S4..S7, instructions/v3.3.0/workorder-bu-basic-query-surface.md
// BU-Q8..Q12): every SELECT form a step chain cannot carry, answered over
// native walks. The dataset is anti-kdbs F004's, and each expected answer is
// the one PostgreSQL gives (BU-R1).

namespace kds::server {
namespace {

class QueryLayerTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        // **The recording arm is vacuous since CF-S1b**, named here rather
        // than left silent: the recorder is built as a server's default is,
        // but nothing records until a shape is opted in (`WAYSTONE ON`),
        // and no cell in this file opts one in. No assertion here reads a
        // trail or `replays=`, so none depends on one.
        recorder_.emplace(boot_->catalog, store_);
        cabins_.emplace();
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), &*recorder_, /*replay=*/true,
                            /*access_statistics=*/true, &*cabins_);

        Ok("CREATE TABLE cust (id int64, name varchar(32), region varchar(16), tier int64 NULL)");
        Ok("INSERT INTO cust VALUES (1, 'alice', 'EU', 1)");
        Ok("INSERT INTO cust VALUES (2, 'bob', 'US', 2)");
        Ok("INSERT INTO cust VALUES (3, 'carol', 'EU', NULL)");
        Ok("INSERT INTO cust VALUES (4, 'dave', 'APAC', 3)");
        Ok("INSERT INTO cust VALUES (5, 'erin', 'US', NULL)");
        Ok("INSERT INTO cust VALUES (6, 'frank', 'EU', 2)");
        Ok("CREATE TABLE ord (id int64, cust_id int64, status varchar(16), amount int64, "
           "placed date, note varchar(32) NULL)");
        Ok("INSERT INTO ord VALUES (10, 1, 'open', 100, '2026-01-01', NULL)");
        Ok("INSERT INTO ord VALUES (11, 1, 'paid', 250, '2026-01-02', 'rush')");
        Ok("INSERT INTO ord VALUES (12, 2, 'paid', 75, '2026-01-02', NULL)");
        Ok("INSERT INTO ord VALUES (13, 2, 'cancel', 300, '2026-01-03', 'dup')");
        Ok("INSERT INTO ord VALUES (14, 4, 'open', 50, '2026-01-04', NULL)");
        Ok("INSERT INTO ord VALUES (15, 4, 'paid', 500, '2026-01-05', 'vip')");
        Ok("INSERT INTO ord VALUES (16, 6, 'open', 120, '2026-01-05', NULL)");
        Ok("INSERT INTO ord VALUES (17, 99, 'open', 10, '2026-01-06', 'orphan')");
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    void Ok(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    // The reply's header and rows; `sorted` puts the rows in byte order, for
    // a statement whose order SQL does not fix.
    static std::vector<std::string> Lines(const std::string& reply, bool sorted) {
        std::vector<std::string> out;
        std::size_t at = 0;
        for (;;) {
            const std::size_t next = reply.find("\\n", at);
            out.push_back(reply.substr(at, next == std::string::npos ? std::string::npos : next - at));
            if (next == std::string::npos) break;
            at = next + 2;
        }
        if (sorted && out.size() > 1) std::sort(out.begin() + 1, out.end());
        return out;
    }
    void ExpectRows(const std::string& sql, std::vector<std::string> want, bool ordered = false) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        if (!ordered && want.size() > 1) std::sort(want.begin() + 1, want.end());
        EXPECT_EQ(Lines(reply, !ordered), want) << sql;
    }
    void ExpectRefused(const std::string& sql, const std::string& needle) {
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find(needle), std::string::npos) << sql << " -> " << reply;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::TrailRecorder> recorder_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<CommandDispatcher> dispatcher_;
};

// ---- BU-S4: the select list ------------------------------------------------

TEST_F(QueryLayerTest, AColumnAliasNamesTheColumn) {
    ExpectRows("SELECT name AS who FROM cust",
               {"who", "alice", "bob", "carol", "dave", "erin", "frank"});
}

TEST_F(QueryLayerTest, ArithmeticLiteralAndConcatenationInTheSelectList) {
    ExpectRows("SELECT id, amount * 2 FROM ord",
               {"id,amount * 2", "10,200", "11,500", "12,150", "13,600", "14,100", "15,1000",
                "16,240", "17,20"});
    ExpectRows("SELECT id, 7 FROM cust",
               {"id,7", "1,7", "2,7", "3,7", "4,7", "5,7", "6,7"});
    ExpectRows("SELECT name || '@' || region FROM cust",
               {"name || '@' || region", "alice@EU", "bob@US", "carol@EU", "dave@APAC", "erin@US", "frank@EU"});
}

TEST_F(QueryLayerTest, CaseCoalesceCastAndAFunctionInTheSelectList) {
    ExpectRows("SELECT id, CASE WHEN amount >= 250 THEN 'big' ELSE 'small' END FROM ord",
               {"id,CASE WHEN amount >= 250 THEN 'big' ELSE 'small' END", "10,small", "11,big", "12,small", "13,big", "14,small", "15,big",
                "16,small", "17,small"});
    ExpectRows("SELECT id, COALESCE(tier, 0) FROM cust",
               {"id,COALESCE(tier, 0)", "1,1", "2,2", "3,0", "4,3", "5,0", "6,2"});
    ExpectRows("SELECT CAST(amount AS varchar) FROM ord",
               {"CAST(amount AS varchar)", "100", "250", "75", "300", "50", "500", "120", "10"});
    ExpectRows("SELECT UPPER(name) FROM cust",
               {"UPPER(name)", "ALICE", "BOB", "CAROL", "DAVE", "ERIN", "FRANK"});
}

TEST_F(QueryLayerTest, DistinctKeepsOneRowPerValue) {
    ExpectRows("SELECT DISTINCT region FROM cust", {"region", "APAC", "EU", "US"});
    ExpectRows("SELECT DISTINCT cust_id, status FROM ord",
               {"cust_id,status", "1,open", "1,paid", "2,cancel", "2,paid", "4,open", "4,paid",
                "6,open", "99,open"});
    // NULLs are one value to DISTINCT.
    ExpectRows("SELECT DISTINCT tier FROM cust", {"tier", "1", "2", "3", "NULL"});
}

TEST_F(QueryLayerTest, AQualifiedStarIsThatRelationsColumns) {
    ExpectRows("SELECT c.* FROM cust AS c",
               {"id,name,region,tier", "1,alice,EU,1", "2,bob,US,2", "3,carol,EU,NULL",
                "4,dave,APAC,3", "5,erin,US,NULL", "6,frank,EU,2"});
}

TEST_F(QueryLayerTest, OrderByAnExpressionAnAliasOrAPosition) {
    ExpectRows("SELECT id FROM ord ORDER BY amount * -1, id",
               {"id", "15", "13", "11", "16", "10", "12", "14", "17"}, /*ordered=*/true);
    ExpectRows("SELECT id, amount AS a FROM ord ORDER BY a, id",
               {"id,a", "17,10", "14,50", "12,75", "10,100", "16,120", "11,250", "13,300",
                "15,500"},
               /*ordered=*/true);
    ExpectRows("SELECT id, amount FROM ord ORDER BY 2 DESC, 1 LIMIT 3",
               {"id,amount", "15,500", "13,300", "11,250"}, /*ordered=*/true);
    // NULLs sort largest (null.md D3).
    ExpectRows("SELECT id, tier FROM cust ORDER BY tier DESC, id",
               {"id,tier", "3,NULL", "5,NULL", "4,3", "2,2", "6,2", "1,1"}, /*ordered=*/true);
}

TEST_F(QueryLayerTest, SelectWithoutFromIsOneRow) {
    ExpectRows("SELECT 1 + 1", {"1 + 1", "2"});
    ExpectRows("SELECT 'a' || 'b' AS ab, 3 * 4", {"ab,3 * 4", "ab,12"});
}

TEST_F(QueryLayerTest, ExpressionOperandsInWhere) {
    ExpectRows("SELECT id FROM ord WHERE amount * 2 > 400", {"id", "11", "13", "15"});
    ExpectRows("SELECT id FROM cust WHERE UPPER(name) = 'BOB'", {"id", "2"});
    // A walked term and a layer term together: the pk window is walked, the
    // expression evaluated over what the walk returned.
    ExpectRows("SELECT id, amount + 1 FROM ord WHERE id >= 12 AND amount % 100 = 0",
               {"id,amount + 1", "13,301", "15,501"});
}

TEST_F(QueryLayerTest, AnExpressionOverAJoin) {
    ExpectRows("SELECT o.id, c.name || '!' AS who FROM ord AS o JOIN cust AS c ON o.cust_id = c.id "
               "WHERE o.amount >= 250",
               {"o.id,who", "11,alice!", "13,bob!", "15,dave!"});
}

TEST_F(QueryLayerTest, ThreeValuedLogicInTheSelectList) {
    // A comparison is a bool value, unknown where an operand is NULL.
    ExpectRows("SELECT id, tier > 1 FROM cust",
               {"id,tier > 1", "1,0", "2,1", "3,NULL", "4,1", "5,NULL", "6,1"});
}

TEST_F(QueryLayerTest, InOverAnEmptySubqueryIsFalseEvenForANullOperand) {
    // `NULL IN (no rows)` is false, so `NULL NOT IN (no rows)` keeps the row
    // (BU-R4); carol and erin have a NULL tier.
    ExpectRows("SELECT id + 0 FROM cust WHERE tier NOT IN (SELECT tier FROM cust WHERE id > 100)",
               {"id + 0", "1", "2", "3", "4", "5", "6"});
    ExpectRows("SELECT id + 0 FROM cust WHERE tier IN (SELECT tier FROM cust WHERE id > 100)",
               {"id + 0"});
    // Over a non-empty set a NULL operand stays unknown.
    ExpectRows("SELECT id + 0 FROM cust WHERE tier NOT IN (SELECT tier FROM cust WHERE id = 1)",
               {"id + 0", "2", "4", "6"});
}

TEST_F(QueryLayerTest, OrderByANameTwoItemsReadAsOneColumnIsNotAmbiguous) {
    ExpectRows("SELECT *, name FROM cust ORDER BY name LIMIT 2",
               {"id,name,region,tier,name", "1,alice,EU,1,alice", "2,bob,US,2,bob"},
               /*ordered=*/true);
    ExpectRefused("SELECT name, region AS name FROM cust ORDER BY name", "is ambiguous");
}

TEST_F(QueryLayerTest, ARelationWalkIsBoundedBySortMaxRowsAsItRuns) {
    dispatcher_->set_sort_max_rows(5);
    ExpectRefused("SELECT id + 0 FROM ord", "sort_max_rows (5)");
    ExpectRows("SELECT id + 0 FROM ord WHERE id < 13", {"id + 0", "10", "11", "12"});
}

TEST_F(QueryLayerTest, AggregateMaxGroupsOfZeroRefusesAsTheNativeFoldDoes) {
    exec::AggregateLimits limits;
    limits.max_groups = 0;
    dispatcher_->set_aggregate_limits(limits);
    ExpectRefused("SELECT region, count(*) + 0 FROM cust GROUP BY region", "aggregate_max_groups");
}

// ---- Refusals: typed at compile, positioned ---------------------------------

TEST_F(QueryLayerTest, AMistypedExpressionIsRefusedWhetherOrNotARowMatches) {
    ExpectRefused("SELECT name + 1 FROM cust WHERE id = 999",
                  "integer literal cannot be used as varchar (byte 14)");
    ExpectRefused("SELECT id FROM cust WHERE name * 2 > 1",
                  "integer literal cannot be used as varchar (byte 33)");
    // A CAST to varchar(N) stays refused: N is a cell width, not a length
    // (BU-Q13), so no truncation PostgreSQL would apply can be meant.
    ExpectRefused("SELECT CAST(amount AS varchar(16)) FROM ord", "write varchar (byte 22)");
}

TEST_F(QueryLayerTest, AnUnknownOrAmbiguousColumnIsRefusedWithItsByte) {
    ExpectRefused("SELECT nope + 1 FROM cust", "unknown column 'nope' (byte 7)");
    ExpectRefused("SELECT id + 1 FROM cust AS a JOIN cust AS b ON a.id = b.id", "ambiguous");
}

TEST_F(QueryLayerTest, OrderByRefusals) {
    ExpectRefused("SELECT id FROM ord ORDER BY 2", "ORDER BY position 2 is not in the select list");
    ExpectRefused("SELECT DISTINCT status FROM ord ORDER BY amount",
                  "for SELECT DISTINCT, an ORDER BY expression must appear in the select list");
}

TEST_F(QueryLayerTest, WhatTheQueryGrammarRefusesKeepsTheNativeRefusal) {
    // `<>` stays refused by decision (BU-Q5), so neither grammar reads it.
    const std::string reply = Run("SELECT id + 1 FROM cust WHERE id <> 1");
    EXPECT_EQ(reply.rfind("ERR", 0), 0u) << reply;
    ExpectRefused("WITH x AS (SELECT id FROM cust) SELECT id FROM x", "ERR");
}

TEST_F(QueryLayerTest, ANativeStatementAnswersAsBefore) {
    ExpectRows("SELECT id FROM ord WHERE status = 'open' AND amount > 60", {"id", "10", "16"});
    ExpectRows("SELECT o.id, c.name FROM ord AS o JOIN cust AS c ON o.cust_id = c.id WHERE o.id = 12",
               {"o.id,c.name", "12,bob"});
}

// A qualifier and a `rel.*` match their binding ignoring case, as the
// native path does, and as a column name does since 2026-10-15.
TEST_F(QueryLayerTest, AQualifierMatchesItsBindingIgnoringCase) {
    ExpectRows("SELECT C.id + 0 FROM cust AS c WHERE id < 3", {"C.id + 0", "1", "2"});
    ExpectRows("SELECT C.* FROM cust AS c WHERE id = 1", {"id,name,region,tier", "1,alice,EU,1"});
    ExpectRefused("SELECT 1 FROM cust AS x JOIN ord AS X ON x.id = X.cust_id", "bound twice");
}

// ---- BU-S5: grouped statements ---------------------------------------------

TEST_F(QueryLayerTest, HavingKeepsAGroupOnlyWhenItsConditionIsTrue) {
    ExpectRows("SELECT cust_id, SUM(amount) FROM ord GROUP BY cust_id HAVING SUM(amount) > 200",
               {"cust_id,sum(amount)", "1,350", "2,375", "4,550"});
    ExpectRows("SELECT status, COUNT(*) FROM ord GROUP BY status "
               "HAVING COUNT(*) > 3 OR MAX(amount) > 400",
               {"status,count(*)", "open,4", "paid,3"});
    // A NULL condition drops the group (BU-R4): below id 17, MAX(note) is
    // NULL for 'open'.
    ExpectRows("SELECT status FROM ord WHERE id < 17 GROUP BY status HAVING MAX(note) != 'zzz'",
               {"status", "cancel", "paid"});
    // HAVING without GROUP BY makes one global group.
    ExpectRows("SELECT COUNT(*) FROM ord HAVING COUNT(*) > 100", {"count(*)"});
}

TEST_F(QueryLayerTest, OrderByAndLimitOverGroups) {
    ExpectRows("SELECT status, COUNT(*) FROM ord GROUP BY status ORDER BY status",
               {"status,count(*)", "cancel,1", "open,4", "paid,3"}, /*ordered=*/true);
    ExpectRows("SELECT cust_id, SUM(amount) FROM ord GROUP BY cust_id "
               "ORDER BY SUM(amount) DESC, cust_id",
               {"cust_id,sum(amount)", "4,550", "2,375", "1,350", "6,120", "99,10"},
               /*ordered=*/true);
    ExpectRows("SELECT cust_id, COUNT(*) AS n FROM ord GROUP BY cust_id ORDER BY n DESC, 1 "
               "LIMIT 2 OFFSET 1",
               {"cust_id,n", "2,2", "4,2"}, /*ordered=*/true);
}

TEST_F(QueryLayerTest, AnAggregateTakesAnAliasAndAnExpression) {
    ExpectRows("SELECT COUNT(*) AS n FROM ord", {"n", "8"});
    ExpectRows("SELECT SUM(amount * 2) FROM ord", {"SUM(amount * 2)", "2810"});
    ExpectRows("SELECT COUNT(*) + 1, MAX(amount) - MIN(amount) AS spread FROM ord",
               {"COUNT(*) + 1,spread", "9,490"});
    // GROUP BY an expression (BU-Q14), a select item reading it as written.
    ExpectRows("SELECT amount / 100, COUNT(*) FROM ord GROUP BY amount / 100",
               {"amount / 100,count(*)", "0,3", "1,2", "2,1", "3,1", "5,1"});
    ExpectRefused("SELECT amount + 1 FROM ord GROUP BY amount / 100", "must appear in GROUP BY");
    ExpectRefused("SELECT SUM(COUNT(*)) FROM ord", "aggregate");
}

TEST_F(QueryLayerTest, AnAggregateInASubquery) {
    ExpectRows("SELECT id FROM cust WHERE id IN "
               "(SELECT cust_id FROM ord GROUP BY cust_id HAVING COUNT(*) > 1)",
               {"id", "1", "2", "4"});
    ExpectRows("SELECT id FROM ord WHERE CAST(amount AS decimal(18,2)) > "
               "(SELECT AVG(CAST(amount AS decimal(18,2))) FROM ord) ORDER BY id",
               {"id", "11", "13", "15"}, /*ordered=*/true);
}

// The native fold checks every addition (aggregate.md AG3): a SUM crossing
// INT64_MAX fails though a later row brings it back.
TEST_F(QueryLayerTest, ASumCrossingInt64MaxFailsAsTheNativeFoldDoes) {
    Ok("CREATE TABLE big (id int64, v int64)");
    Ok("INSERT INTO big VALUES (1, 9223372036854775807)");
    Ok("INSERT INTO big VALUES (2, 1)");
    Ok("INSERT INTO big VALUES (3, -5)");
    ExpectRefused("SELECT SUM(v + 0) FROM big", "SUM overflow");
    ExpectRefused("SELECT SUM(v) FROM big HAVING COUNT(*) > 0", "SUM overflow");
}

// Review of BU-S5: the layer's fold answers as the native fold does where
// both read the statement - a HAVING that keeps every group makes the
// native statement the layer's.
TEST_F(QueryLayerTest, TheGlobalGroupIsNotCountedAgainstAggregateMaxGroups) {
    exec::AggregateLimits limits;
    limits.max_groups = 0;
    dispatcher_->set_aggregate_limits(limits);
    ExpectRows("SELECT COUNT(*) FROM cust", {"count(*)", "6"});  // native
    ExpectRows("SELECT COUNT(*) FROM cust HAVING COUNT(*) > 0", {"count(*)", "6"});
    ExpectRows("SELECT COUNT(*) + 0 FROM cust", {"COUNT(*) + 0", "6"});
}

TEST_F(QueryLayerTest, ADecimalSumIsBoundedByItsAccumulatorNotItsPrecision) {
    Ok("CREATE TABLE dsum (id int64, v decimal(18,0))");
    Ok("INSERT INTO dsum VALUES (1, '900000000000000000')");
    Ok("INSERT INTO dsum VALUES (2, '900000000000000001')");
    ExpectRows("SELECT SUM(v) FROM dsum", {"sum(v)", "1800000000000000001"});  // native
    ExpectRows("SELECT SUM(v) FROM dsum HAVING COUNT(*) > 0", {"sum(v)", "1800000000000000001"});
}

TEST_F(QueryLayerTest, AnAggregateOverASubqueryInHaving) {
    ExpectRows("SELECT COUNT(*) FROM ord "
               "HAVING SUM((SELECT COUNT(*) FROM cust WHERE cust.id = ord.cust_id)) > 1",
               {"count(*)", "8"});
}

// AG11's other cap: DISTINCT sets' entries, summed over the statement.
TEST_F(QueryLayerTest, AggregateMaxDistinctBoundsTheLayersDistinctSets) {
    exec::AggregateLimits limits;
    limits.max_distinct = 3;
    dispatcher_->set_aggregate_limits(limits);
    ExpectRefused("SELECT COUNT(DISTINCT amount) + 0 FROM ord", "aggregate_max_distinct (3)");
    ExpectRows("SELECT COUNT(DISTINCT region) + 0 FROM cust", {"COUNT(DISTINCT region) + 0", "3"});
}

TEST_F(QueryLayerTest, AGroupByKeyNamedTwiceIsRefusedAsNatively) {
    ExpectRefused("SELECT region FROM cust GROUP BY region, region HAVING COUNT(*) > 0",
                  "appears twice in GROUP BY");
}

// ---- BU-S6: joins ----------------------------------------------------------

TEST_F(QueryLayerTest, OuterJoinsExtendTheMissingSideWithNulls) {
    ExpectRows("SELECT c.id, o.id FROM cust AS c LEFT JOIN ord AS o ON o.cust_id = c.id",
               {"c.id,o.id", "1,10", "1,11", "2,12", "2,13", "3,NULL", "4,14", "4,15", "5,NULL",
                "6,16"});
    ExpectRows("SELECT c.id, o.id FROM cust AS c RIGHT JOIN ord AS o ON o.cust_id = c.id",
               {"c.id,o.id", "1,10", "1,11", "2,12", "2,13", "4,14", "4,15", "6,16", "NULL,17"});
    ExpectRows("SELECT c.id, o.id FROM cust AS c FULL JOIN ord AS o ON o.cust_id = c.id",
               {"c.id,o.id", "1,10", "1,11", "2,12", "2,13", "3,NULL", "4,14", "4,15", "5,NULL",
                "6,16", "NULL,17"});
    // A condition in ON filters the match, not the preserved side.
    ExpectRows("SELECT c.id, o.id FROM cust AS c LEFT JOIN ord AS o "
               "ON o.cust_id = c.id AND o.status = 'paid'",
               {"c.id,o.id", "1,11", "2,12", "3,NULL", "4,15", "5,NULL", "6,NULL"});
    ExpectRows("SELECT c.id FROM cust AS c LEFT JOIN ord AS o ON o.cust_id = c.id "
               "WHERE o.id IS NULL",
               {"c.id", "3", "5"});
}

// BU-Q7 [quiet-wrong]: a WHERE term on a nullable side is evaluated after the
// join, never carried by that side's walk, which would null-extend the rows
// it dropped instead of removing them.
TEST_F(QueryLayerTest, AWhereTermOnTheNullableSideIsNotPushedIntoItsWalk) {
    ExpectRows("SELECT c.id, o.id FROM cust AS c RIGHT JOIN ord AS o ON o.cust_id = c.id "
               "WHERE c.region = 'EU'",
               {"c.id,o.id", "1,10", "1,11", "6,16"});
    ExpectRows("SELECT c.id, o.id FROM cust AS c LEFT JOIN ord AS o ON o.cust_id = c.id "
               "WHERE o.amount > 200",
               {"c.id,o.id", "1,11", "2,13", "4,15"});
    // On the preserved side the term may be carried: the answer is the same.
    ExpectRows("SELECT c.id, o.id FROM cust AS c LEFT JOIN ord AS o ON o.cust_id = c.id "
               "WHERE c.region = 'EU'",
               {"c.id,o.id", "1,10", "1,11", "3,NULL", "6,16"});
}

TEST_F(QueryLayerTest, CrossCommaUsingAndConditionJoins) {
    ExpectRows("SELECT COUNT(*) FROM cust CROSS JOIN ord", {"count(*)", "48"});
    ExpectRows("SELECT o.id, c.name FROM ord AS o, cust AS c WHERE o.cust_id = c.id",
               {"o.id,c.name", "10,alice", "11,alice", "12,bob", "13,bob", "14,dave", "15,dave",
                "16,frank"});
    ExpectRows("SELECT o.id FROM ord AS o JOIN cust AS c ON o.cust_id = c.id AND c.region = 'EU'",
               {"o.id", "10", "11", "16"});
    ExpectRows("SELECT a.id, b.id FROM ord AS a JOIN ord AS b "
               "ON a.amount < b.amount AND a.cust_id = b.cust_id",
               {"a.id,b.id", "10,11", "12,13", "14,15"});
    ExpectRows("SELECT o.id FROM ord AS o JOIN ord AS p USING (cust_id) WHERE o.id < p.id",
               {"o.id", "10", "12", "14"});
    ExpectRows("SELECT c.id, COUNT(o.id) FROM cust AS c LEFT JOIN ord AS o "
               "ON o.cust_id = c.id GROUP BY c.id",
               {"c.id,count(o.id)", "1,2", "2,2", "3,0", "4,2", "5,0", "6,1"});
    ExpectRefused("SELECT * FROM ord AS o JOIN ord AS p USING (cust_id)", "USING");
    ExpectRefused("SELECT 1 FROM cust AS c FULL JOIN ord AS o USING (id)", "FULL JOIN");
}

TEST_F(QueryLayerTest, AJoinsOutputIsBoundedBySortMaxRows) {
    dispatcher_->set_sort_max_rows(20);
    ExpectRefused("SELECT COUNT(*) FROM cust CROSS JOIN ord", "sort_max_rows (20)");
}

// AUDIT_001 11-1: an equality of two relations in the WHERE is the join's, so
// a comma join holds its matches and not the cross product (48 rows here).
TEST_F(QueryLayerTest, AWhereEqualityOfTwoRelationsIsTheJoins) {
    dispatcher_->set_sort_max_rows(10);
    ExpectRows("SELECT o.id + 0, c.name FROM ord AS o, cust AS c WHERE o.cust_id = c.id",
               {"o.id + 0,c.name", "10,alice", "11,alice", "12,bob", "13,bob", "14,dave",
                "15,dave", "16,frank"});
    // Inside a group, and through a relation between the two: 13 rows joined
    // where the products would be 48 and 384.
    dispatcher_->set_sort_max_rows(13);
    ExpectRows("SELECT o.id + 0, p.id FROM ord AS o, cust AS c, ord AS p "
               "WHERE (c.id = o.cust_id AND c.region = 'EU') AND p.cust_id = o.cust_id "
               "AND p.id != o.id",
               {"o.id + 0,p.id", "10,11", "11,10"});
    // A NULL equals nothing, as the term itself says.
    ExpectRows("SELECT a.id + 0 FROM cust AS a, cust AS b WHERE a.tier = b.tier AND a.id < b.id",
               {"a.id + 0", "2"});
}

// `[quiet-wrong]` if the equality were taken by a join beside an outer one: a
// pair dropped early would be null-extended, or extend another.
TEST_F(QueryLayerTest, AWhereEqualityOnANullableSideStaysAboveTheJoins) {
    ExpectRows("SELECT c.id + 0, o.id FROM cust AS c LEFT JOIN ord AS o ON o.cust_id = c.id "
               "AND o.status = 'open' WHERE o.cust_id = c.tier",
               {"c.id + 0,o.id", "1,10"});
    ExpectRows("SELECT c.id + 0, o.id FROM cust AS c CROSS JOIN cust AS d RIGHT JOIN ord AS o "
               "ON o.cust_id = c.id AND d.id = 1 WHERE c.id = d.id",
               {"c.id + 0,o.id", "1,10", "1,11"});
    // Both sides outside the outer join's nullable one: the join's again.
    ExpectRows("SELECT a.id + 0, o.id FROM cust AS a LEFT JOIN ord AS o "
               "ON o.cust_id = a.id AND o.status = 'cancel' CROSS JOIN cust AS b "
               "WHERE a.id = b.tier",
               {"a.id + 0,o.id", "1,NULL", "2,13", "2,13", "3,NULL"});
}

// AUDIT_001 11-2: a walk reads the columns the statement reads, and stops
// where one relation's rows are the answer's.
TEST_F(QueryLayerTest, AWalkStopsAtTheLimitItsRowsAnswer) {
    dispatcher_->set_sort_max_rows(3);
    ExpectRows("SELECT id + 0 FROM ord LIMIT 2", {"id + 0", "10", "11"}, /*ordered=*/true);
    ExpectRows("SELECT id + 0 FROM ord LIMIT 1 OFFSET 2", {"id + 0", "12"}, /*ordered=*/true);
    ExpectRows("SELECT 1 + 0 WHERE EXISTS (SELECT id + 0 FROM ord)", {"1 + 0", "1"});
    ExpectRows("SELECT 1 + 0 WHERE EXISTS (SELECT id + 0 FROM ord LIMIT 0)", {"1 + 0"});
    ExpectRows("SELECT 1 + 0 WHERE EXISTS (SELECT id + 0 FROM ord OFFSET 2)", {"1 + 0", "1"});
    // A row that could be dropped, folded or moved above the walk needs every
    // one below it.
    ExpectRefused("SELECT id + 0 FROM ord ORDER BY amount LIMIT 2", "sort_max_rows (3)");
    ExpectRefused("SELECT DISTINCT amount + 0 FROM ord LIMIT 2", "sort_max_rows (3)");
    ExpectRefused("SELECT SUM(amount * 2) FROM ord LIMIT 1", "sort_max_rows (3)");
    ExpectRefused("SELECT id + 0 FROM ord WHERE amount + 0 > 1 LIMIT 2", "sort_max_rows (3)");
}

// One walk answers every source of its relation and terms, so what one of
// them reads, or where one could stop, is not the other's limit.
TEST_F(QueryLayerTest, OneWalkServesSourcesThatReadDifferently) {
    ExpectRows("SELECT a.status, b.amount + 0 FROM ord AS a, ord AS b "
               "WHERE a.id = b.id AND a.cust_id + 0 = 99",
               {"a.status,b.amount + 0", "open,10"});
    ExpectRows("SELECT id + 0 FROM ord WHERE cust_id IN (SELECT id + 0 FROM cust LIMIT 1) "
               "UNION ALL SELECT COUNT(*) FROM (SELECT tier FROM cust) AS d",
               {"id + 0", "10", "11", "6"});
    ExpectRows("SELECT c.name, (SELECT COUNT(*) FROM ord AS o WHERE o.cust_id = c.tier) "
               "FROM cust AS c WHERE c.id + 0 = 1",
               {"c.name,(SELECT COUNT(*) FROM ord AS o WHERE o.cust_id = c.tier)", "alice,2"});
    ExpectRows("SELECT COUNT(*) + 0 FROM ord", {"COUNT(*) + 0", "8"});
}

// A comma binds looser than JOIN: `x, o RIGHT JOIN c` is `x CROSS (o RIGHT
// JOIN c)`, which pairs every unmatched `c` with every `x` (PostgreSQL: 54).
// Read left-deep it would null-extend `x` instead (44), so a RIGHT or FULL
// join after a comma is refused rather than answered wrong.
TEST_F(QueryLayerTest, ARightOrFullJoinAfterACommaIsRefused) {
    ExpectRefused("SELECT COUNT(*) FROM cust AS x, ord AS o RIGHT JOIN cust AS c "
                  "ON o.cust_id = c.id",
                  "after a comma");
    ExpectRefused("SELECT COUNT(*) FROM cust AS x, ord AS o FULL JOIN cust AS c "
                  "ON o.cust_id = c.id",
                  "after a comma");
    // CROSS JOIN is a JOIN, left-associative: (x CROSS JOIN o) RIGHT JOIN c.
    ExpectRows("SELECT COUNT(*) FROM cust AS x CROSS JOIN ord AS o RIGHT JOIN cust AS c "
               "ON o.cust_id = c.id",
               {"count(*)", "44"});
    // A LEFT or inner join after a comma commutes with the cross product.
    ExpectRows("SELECT COUNT(*) FROM cust AS x, cust AS c LEFT JOIN ord AS o "
               "ON o.cust_id = c.id",
               {"count(*)", "54"});
}

// A USING column a bare name reads is the merged one; the other side's copy
// is reachable only qualified, so a third relation's column of that name
// makes the bare name ambiguous, and a second USING over it is not.
TEST_F(QueryLayerTest, AUsingColumnHidesItsPartnerFromABareName) {
    ExpectRows("SELECT COUNT(*) FROM ord AS a JOIN ord AS b USING (cust_id) "
               "JOIN ord AS c USING (cust_id)",
               {"count(*)", "26"});
    ExpectRefused("SELECT cust_id FROM ord AS a JOIN ord AS b USING (cust_id) "
                  "CROSS JOIN ord AS c",
                  "ambiguous");
    // Under RIGHT the merged name reads the right side, filters included.
    ExpectRows("SELECT id, c.id FROM cust AS c RIGHT JOIN ord AS o USING (id) WHERE id > 15",
               {"id,c.id", "16,NULL", "17,NULL"});
}

// ON in three-valued logic per pair: NULL keys never match, an OR is never a
// hash key, a subquery and an enclosing query's column are read per pair.
TEST_F(QueryLayerTest, OnIsThreeValuedPerPair) {
    ExpectRows("SELECT COUNT(*) FROM cust AS a JOIN cust AS b ON a.tier = b.tier", {"count(*)", "6"});
    ExpectRows("SELECT COUNT(*) FROM cust AS a JOIN cust AS b "
               "ON a.tier = b.tier OR a.tier IS NULL AND b.tier IS NULL",
               {"count(*)", "10"});
    ExpectRows("SELECT c.id, o.id FROM cust AS c LEFT JOIN ord AS o "
               "ON o.cust_id = c.id AND o.amount = (SELECT MAX(amount) FROM ord)",
               {"c.id,o.id", "1,NULL", "2,NULL", "3,NULL", "4,15", "5,NULL", "6,NULL"});
    ExpectRows("SELECT x.id FROM cust AS x WHERE EXISTS (SELECT 1 FROM cust AS c LEFT JOIN "
               "ord AS o ON o.cust_id = c.id AND o.amount > x.id * 100 "
               "WHERE c.id = x.id AND o.id IS NOT NULL)",
               {"x.id", "1", "2", "4"});
    ExpectRows("SELECT COUNT(*) FROM cust AS c LEFT JOIN ord AS o ON o.cust_id = c.id "
               "JOIN cust AS d ON d.id = o.cust_id",
               {"count(*)", "7"});
    ExpectRows("SELECT c.id, o.id FROM cust AS c LEFT JOIN ord AS o ON c.id = 2",
               {"c.id,o.id", "1,NULL", "2,10", "2,11", "2,12", "2,13", "2,14", "2,15", "2,16",
                "2,17", "3,NULL", "4,NULL", "5,NULL", "6,NULL"});
}

TEST_F(QueryLayerTest, AUsingColumnNamedTwiceIsRefused) {
    ExpectRefused("SELECT o.id FROM ord AS o JOIN ord AS p USING (cust_id, CUST_ID)",
                  "named twice");
}

// ---- BU-S7: set operations, derived tables, subqueries as values -----------

TEST_F(QueryLayerTest, SetOperations) {
    ExpectRows("SELECT cust_id FROM ord UNION SELECT id FROM cust",
               {"cust_id", "1", "2", "3", "4", "5", "6", "99"});
    ExpectRows("SELECT cust_id FROM ord WHERE amount > 200 UNION ALL "
               "SELECT id FROM cust WHERE region = 'EU'",
               {"cust_id", "1", "2", "4", "1", "3", "6"});
    ExpectRows("SELECT cust_id FROM ord INTERSECT SELECT id FROM cust",
               {"cust_id", "1", "2", "4", "6"});
    ExpectRows("SELECT id FROM cust EXCEPT SELECT cust_id FROM ord", {"id", "3", "5"});
    // ALL counts multiplicities: ord holds 1, 2 and 4 twice each, paid once each.
    ExpectRows("SELECT cust_id FROM ord INTERSECT ALL "
               "SELECT cust_id FROM ord WHERE status = 'paid'",
               {"cust_id", "1", "2", "4"});
    ExpectRows("SELECT cust_id FROM ord EXCEPT ALL "
               "SELECT cust_id FROM ord WHERE status = 'paid'",
               {"cust_id", "1", "2", "4", "6", "99"});
    // INTERSECT binds tighter than EXCEPT: {1..6} EXCEPT {1, 2, 4}.
    ExpectRows("SELECT id FROM cust EXCEPT SELECT cust_id FROM ord "
               "INTERSECT SELECT cust_id FROM ord WHERE status = 'paid'",
               {"id", "3", "5", "6"});
    // NULLs are one value to a set operation.
    ExpectRows("SELECT tier FROM cust UNION SELECT tier FROM cust",
               {"tier", "1", "2", "3", "NULL"});
    ExpectRows("SELECT cust_id FROM ord UNION SELECT id FROM cust ORDER BY 1 DESC LIMIT 3",
               {"cust_id", "99", "6", "5"}, /*ordered=*/true);
    ExpectRefused("SELECT id FROM cust UNION SELECT name FROM cust", "no implicit conversion");
    ExpectRefused("SELECT id, name FROM cust UNION SELECT id FROM cust", "same number of columns");
}

TEST_F(QueryLayerTest, DerivedTables) {
    ExpectRows("SELECT x.id FROM (SELECT id, amount FROM ord WHERE amount > 100) AS x",
               {"x.id", "11", "13", "15", "16"});
    ExpectRows("SELECT x.cust_id, x.total FROM "
               "(SELECT cust_id, SUM(amount) AS total FROM ord GROUP BY cust_id) AS x "
               "WHERE x.total > 200",
               {"x.cust_id,x.total", "1,350", "2,375", "4,550"});
    ExpectRows("SELECT c.name, x.n FROM cust AS c JOIN "
               "(SELECT cust_id, COUNT(*) AS n FROM ord GROUP BY cust_id) AS x "
               "ON x.cust_id = c.id",
               {"c.name,x.n", "alice,2", "bob,2", "dave,2", "frank,1"});
    ExpectRows("SELECT x.id FROM (SELECT id FROM cust UNION SELECT cust_id FROM ord) AS x "
               "WHERE x.id > 5",
               {"x.id", "6", "99"});
}

TEST_F(QueryLayerTest, ASubqueryAsAValueOutsideACondition) {
    ExpectRows("SELECT id, (SELECT MAX(amount) FROM ord) AS m FROM cust WHERE id < 3",
               {"id,m", "1,500", "2,500"});
    ExpectRows("SELECT c.id, (SELECT COUNT(*) FROM ord AS o WHERE o.cust_id = c.id) AS n "
               "FROM cust AS c",
               {"c.id,n", "1,2", "2,2", "3,0", "4,2", "5,0", "6,1"});
    ExpectRows("SELECT id FROM cust ORDER BY "
               "(SELECT COUNT(*) FROM ord AS o WHERE o.cust_id = cust.id) DESC, id",
               {"id", "1", "2", "4", "6", "3", "5"}, /*ordered=*/true);
    ExpectRefused("SELECT id, (SELECT id FROM ord) AS x FROM cust",
                  "a subquery used as a value returned");
    ExpectRefused("SELECT id, (SELECT id, amount FROM ord) AS x FROM cust", "one column");
}

// A column is read by its SQL name - `o.id` is `id`, `SUM(x)` is `sum` -
// and headed as written.
TEST_F(QueryLayerTest, ADerivedTablesColumnsAreReadByTheirNames) {
    ExpectRows("SELECT x.id, x.sum FROM (SELECT o.id, SUM(o.amount) FROM ord AS o "
               "WHERE o.id < 12 GROUP BY o.id) AS x",
               {"x.id,x.sum", "10,100", "11,250"});
    ExpectRows("SELECT o.id FROM ord AS o WHERE o.id > 15 UNION SELECT id FROM cust "
               "WHERE id > 5 ORDER BY id",
               {"o.id", "6", "16", "17"}, /*ordered=*/true);
}

TEST_F(QueryLayerTest, ADerivedTableReadsNothingOutsideIt) {
    ExpectRefused("SELECT c.id FROM cust AS c WHERE EXISTS "
                  "(SELECT 1 FROM (SELECT id FROM ord AS o WHERE o.cust_id = c.id) AS x)",
                  "NOT_IMPLEMENTED");
}

// Audit H8: a stored column reaches the layer with its raw `sys.columns`
// width in `len` and a computed value with 0, and only a decimal's `len` is
// part of its type - so a column paired with a literal, a COUNT(*) or
// CURRENT_DATE of its own type is one type, and a join on such a pair is
// hashed. A different type is still refused.
TEST_F(QueryLayerTest, ASetOperationPairsAStoredColumnWithAComputedValueOfItsType) {
    ExpectRows("SELECT id FROM cust WHERE id < 3 UNION SELECT 5", {"id", "1", "2", "5"});
    ExpectRows("SELECT id FROM cust WHERE id < 3 UNION ALL SELECT COUNT(*) FROM ord",
               {"id", "1", "2", "8"});
    ExpectRows("SELECT COUNT(*) AS n FROM cust UNION SELECT id FROM cust WHERE id > 4",
               {"n", "5", "6"});
    ExpectRows("SELECT COUNT(*) AS n FROM "
               "(SELECT placed FROM ord UNION ALL SELECT CURRENT_DATE) AS x",
               {"n", "9"});
    ExpectRefused("SELECT id FROM cust UNION SELECT placed FROM ord", "no implicit conversion");
    ExpectRefused("SELECT placed FROM ord UNION SELECT 5", "no implicit conversion");
    // An int64 column against a derived table's COUNT(*): ord's counts per
    // customer are 2, 2, 2, 1 and 1.
    ExpectRows("SELECT c.id, x.n FROM cust AS c JOIN "
               "(SELECT cust_id, COUNT(*) AS n FROM ord GROUP BY cust_id) AS x ON x.n = c.id",
               {"c.id,x.n", "1,1", "1,1", "2,2", "2,2", "2,2"});
}

// A chain of set operations is compiled, run and freed with no stack frame
// per operand.
TEST_F(QueryLayerTest, ALongSetOperationChainIsAnswered) {
    std::string all = "SELECT 1 AS a";
    std::string distinct = "SELECT 0 AS a";
    std::string mixed = "SELECT 0 AS a";
    for (int i = 1; i <= 20000; ++i) {
        all += " UNION ALL SELECT 1";
        distinct += " UNION SELECT " + std::to_string(i % 10000);
        mixed += i % 2 == 1 ? " UNION SELECT 7" : " EXCEPT SELECT 7";
    }
    ExpectRows("SELECT COUNT(*) AS n FROM (" + all + ") AS u", {"n", "20001"});
    ExpectRows("SELECT COUNT(*) AS n, MAX(u.a) AS m FROM (" + distinct + ") AS u",
               {"n,m", "10000,9999"});
    ExpectRows(mixed, {"a", "0"});
    // Under a correlated operand, whose outermost node is run per outer row.
    ExpectRows("SELECT id AS i FROM cust WHERE 3 IN (" + all +
                   " UNION ALL SELECT 2 EXCEPT SELECT 2 UNION ALL SELECT cust.id)",
               {"i", "3"});
    // A view's body: asked for a `*` besides, then refused for its length or
    // kept, and answered either way.
    Run("CREATE VIEW long_chain AS " + all);
    ExpectRows("SELECT 5 AS a", {"a", "5"});
}

// Each form over each other, a parenthesized operand's own tail among them:
// what one step leaves of the keys it has seen is the next one's to trust.
TEST_F(QueryLayerTest, AChainOfDifferentSetOperationsIsLeftAssociative) {
    ExpectRows("SELECT 1 AS a UNION SELECT 2 UNION ALL SELECT 2 UNION SELECT 3",
               {"a", "1", "2", "3"});
    ExpectRows("SELECT 1 AS a UNION SELECT 2 UNION ALL SELECT 2", {"a", "1", "2", "2"});
    ExpectRows("SELECT 1 AS a UNION SELECT 2 EXCEPT SELECT 1 UNION SELECT 1 UNION SELECT 2",
               {"a", "1", "2"});
    ExpectRows("SELECT 1 AS a INTERSECT SELECT 1 INTERSECT ALL SELECT 1 UNION SELECT 1",
               {"a", "1"});
    ExpectRows("SELECT x.a FROM ((SELECT 1 AS a UNION SELECT 2 ORDER BY 1 LIMIT 1) "
               "UNION SELECT 2) AS x",
               {"x.a", "1", "2"});
}

// `USING` names any number of columns, and its conjunction is typed and
// evaluated recursively.
TEST_F(QueryLayerTest, AUsingListOfThousandsOfColumnsIsAnswered) {
    std::string items;
    std::string names;
    for (int i = 0; i < 4000; ++i) {
        const std::string c = "c" + std::to_string(i);
        items += (i == 0 ? "" : ", ") + std::to_string(i) + " AS " + c;
        names += (i == 0 ? "" : ", ") + c;
    }
    ExpectRows("SELECT x.c9 AS z FROM (SELECT " + items + ") AS x JOIN (SELECT " + items +
                   ") AS y USING (" + names + ")",
               {"z", "9"});
    std::string other = items;
    other.replace(other.find("3999 AS"), 4, "7777");
    ExpectRows("SELECT x.c9 AS z FROM (SELECT " + items + ") AS x JOIN (SELECT " + other +
                   ") AS y USING (" + names + ")",
               {"z"});
}

// `IN ((SELECT ...))` is the table subquery, whatever its parentheses; a list
// that holds more than it stays a list.
TEST_F(QueryLayerTest, InOverAParenthesizedSubqueryIsTheTableSubquery) {
    const std::string none = "SELECT cust_id FROM ord WHERE amount > 9000";
    const std::string some = "SELECT cust_id FROM ord WHERE amount > 200";
    for (const auto& [open, close] : {std::pair<std::string, std::string>{"(", ")"},
                                      {"((", "))"},
                                      {"(((", ")))"}}) {
        ExpectRows("SELECT id FROM cust WHERE id NOT IN " + open + none + close,
                   {"id", "1", "2", "3", "4", "5", "6"});
        ExpectRows("SELECT id FROM cust WHERE id IN " + open + none + close, {"id"});
        ExpectRows("SELECT id FROM cust WHERE id IN " + open + some + close,
                   {"id", "1", "2", "4"});
        ExpectRows("SELECT id FROM cust WHERE id NOT IN " + open + some + close,
                   {"id", "3", "5", "6"});
    }
    ExpectRows("SELECT id FROM cust WHERE id IN ((SELECT MAX(tier) FROM cust), 5)",
               {"id", "3", "5"});
    ExpectRows("SELECT id FROM cust WHERE id IN ((SELECT MAX(tier) FROM cust) + 1)", {"id", "4"});
    ExpectRefused("SELECT id FROM cust WHERE id IN ((SELECT cust_id FROM ord), 5)",
                  "a subquery used as a value returned");
}

TEST_F(QueryLayerTest, AnOrderByPositionPastInt64IsRefusedNotWrapped) {
    // 2^64 + 1, which wraps to position 1.
    ExpectRefused("SELECT id, name FROM cust ORDER BY 18446744073709551617",
                  "outside int64 (byte 35)");
    ExpectRefused("SELECT id FROM cust UNION SELECT 9 ORDER BY 18446744073709551617",
                  "outside int64 (byte 44)");
}

// A join descends one native call chain per relation, and a FROM list has no
// cap: past what the thread's stack holds the statement is refused, never the
// process lost. On a 1 MiB stack, so a length every build refuses compiles in time.
TEST_F(QueryLayerTest, AJoinDeeperThanTheStackIsRefused) {
    dispatcher_->set_join_order(exec::JoinOrder::kWritten);  // no search over its orders
    std::string sql = "SELECT r0.id FROM cust AS r0";
    for (int i = 1; i < 800; ++i) {
        const std::string at = std::to_string(i);
        sql += " JOIN cust AS r" + at + " ON r" + std::to_string(i - 1) + ".id = r" + at + ".id";
    }
    std::string reply;
    std::function<void()> run = [&] { reply = Run(sql); };
    pthread_attr_t attr;
    ASSERT_EQ(pthread_attr_init(&attr), 0);
    ASSERT_EQ(pthread_attr_setstacksize(&attr, std::size_t{1} << 20), 0);
    pthread_t thread;
    ASSERT_EQ(pthread_create(
                  &thread, &attr,
                  [](void* arg) -> void* {
                      (*static_cast<std::function<void()>*>(arg))();
                      return nullptr;
                  },
                  &run),
              0);
    ASSERT_EQ(pthread_join(thread, nullptr), 0);
    pthread_attr_destroy(&attr);
    EXPECT_EQ(reply.rfind("ERR", 0), 0u) << reply.substr(0, 200);
    EXPECT_NE(reply.find("UNSUPPORTED"), std::string::npos) << reply.substr(0, 200);
    ExpectRows("SELECT a.id FROM cust AS a JOIN cust AS b ON a.id = b.id WHERE a.id = 2",
               {"a.id", "2"});
}

}  // namespace
}  // namespace kds::server
