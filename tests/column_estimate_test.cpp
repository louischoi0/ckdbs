// **What the join planner makes of a column's statistic** (PLAN-AE-002-S3;
// `docs/spec/plan-stats.md` §11; `exec/column_estimate.hpp`). What this file
// pins: an estimate against a count, for every type with a range and each
// comparison, over uniform, skewed and mostly NULL columns; that what the
// statistic does not say is priced by the constant, to the bit; that a
// captured order is priced for no literal; how a version reaches a compile;
// and the source each estimate names. That no reply moves is the contract
// suites' (`testing_plan::PublishColumns`).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/join_order.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "learn_plan_stats.hpp"

namespace kds::server {
namespace {

using testing_plan::ColumnModel;

class ColumnEstimateTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_);
        dispatcher_->set_join_order(exec::JoinOrder::kPlanned);
    }
    void TearDown() override { dispatcher_->set_plan_stats(nullptr); }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }
    double Count(const std::string& table, const std::string& where) {
        const std::string out = Run("SELECT COUNT(*) FROM " + table + " WHERE " + where);
        const std::size_t at = out.find("\\n");
        EXPECT_NE(at, std::string::npos) << where << " -> " << out;
        return at == std::string::npos ? -1 : std::stod(out.substr(at + 2));
    }
    void Publish(ColumnModel model = ColumnModel::kGathered) {
        testing_plan::PublishColumns(*dispatcher_, stats_, boot_->catalog, store_, model);
    }
    catalog::Oid OidOf(const std::string& name) {
        auto oid = boot_->catalog.ResolveRelation("", name, catalog::kNamespacePublic, 0, nullptr);
        EXPECT_TRUE(oid.ok()) << name;
        return oid.ok() ? oid.value() : 0;
    }

    // The rows the written chain is estimated to answer, `rows` in each
    // relation; `with` false prices it with no statistic.
    double Estimate(const std::string& sql, double rows, bool with = true, bool average = false,
                    std::vector<std::uint8_t>* sources = nullptr) {
        auto parsed = parser::Parse(sql);
        EXPECT_TRUE(parsed.ok()) << sql << ": " << parsed.status().message();
        auto chain = exec::Compile(boot_->catalog, std::get<parser::SelectStmt>(parsed.value()),
                                   nullptr, nullptr, nullptr, nullptr);
        EXPECT_TRUE(chain.ok()) << sql << ": " << chain.status().message();
        if (!chain.ok()) return -1;
        std::vector<const catalog::TableAccess*> access;
        for (const exec::Step& step : chain.value().steps) {
            access.push_back(boot_->catalog.InitTableAccess(step.rel_oid).value());
        }
        const std::vector<double> written(access.size(), rows);
        const auto snapshot = stats_.Current();
        exec::CostInputs in;
        in.base_step_id = chain.value().steps[0].step_id;
        in.written_access = access;
        in.written_rows = written;
        in.columns = with ? snapshot.get() : nullptr;
        in.average_binding = average;
        in.step_sources = sources;
        return exec::EstimateChain(chain.value(), in).rows;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<CommandDispatcher> dispatcher_;
    stats::PlanStats stats_{1};
};

// ---- An estimate against a count --------------------------------------------------

TEST_F(ColumnEstimateTest, EachComparisonOfEveryTypeIsNearItsCount) {
    // 900 rows a table, in one of three shapes: every value once in a while,
    // three rows in four on one value, and three in four NULL.
    struct Type {
        const char* sql;
        std::string (*text)(int);
    };
    const auto two = [](int v) { return (v < 10 ? "0" : "") + std::to_string(v); };
    static const auto kTwo = two;
    const Type types[] = {
        {"int16", [](int v) { return std::to_string(v); }},
        {"int64", [](int v) { return std::to_string(v * 1000); }},
        {"uint64", [](int v) { return std::to_string(v * 7); }},
        {"decimal(10,2)", [](int v) { return std::to_string(v) + ".25"; }},
        {"decimal(30,4)", [](int v) { return std::to_string(v) + ".5000"; }},
        {"float64", [](int v) { return std::to_string(v) + ".5"; }},
        {"date",
         [](int v) {
             return "'2026-" + kTwo(1 + v / 28) + "-" + kTwo(1 + v % 28) + "'";
         }},
        {"timestamp",
         [](int v) {
             return "'2026-01-" + kTwo(1 + v / 24) + " " + kTwo(v % 24) + ":00:00'";
         }},
    };
    constexpr int kRows = 900;
    constexpr int kValues = 300;
    int n = 0;
    for (const Type& type : types) {
        for (const int shape : {0, 1, 2}) {
            const std::string table = "t" + std::to_string(n++);
            Ok("CREATE TABLE " + table + " (id int64, c " + type.sql + " NULL) BTREE");
            for (int i = 0; i < kRows; ++i) {
                const bool usual = shape != 0 && i % 4 != 0;
                Ok("INSERT INTO " + table + " VALUES (" +
                   (usual ? shape == 1 ? type.text(40) : "NULL" : type.text(i * 7 % kValues)) +
                   ")");
            }
            Publish();
            for (const std::string& where : {
                     "c = " + type.text(40), "c = " + type.text(8), "c != " + type.text(40),
                     "c < " + type.text(75), "c >= " + type.text(75), "c <= " + type.text(200),
                     "c BETWEEN " + type.text(100) + " AND " + type.text(150),
                     "c > " + type.text(30) + " AND c < " + type.text(50),
                     std::string("c IS NULL"), std::string("c IS NOT NULL"),
                     "c IN (" + type.text(40) + ", " + type.text(80) + ")",
                     "c NOT IN (" + type.text(40) + ", " + type.text(80) + ")",
                     "(c < " + type.text(30) + " OR c > " + type.text(270) + ")",
                     "NOT (c < " + type.text(75) + ")",
                     "c != " + type.text(8) + " AND c != " + type.text(12) + " AND c IS NOT NULL",
                     "c NOT IN (" + type.text(8) + ") AND c < " + type.text(150),
                     "(c IS NULL OR c < " + type.text(30) + ")",
                 }) {
                std::vector<std::uint8_t> sources;
                const std::string sql = "SELECT id FROM " + table + " WHERE " + where;
                const double estimate = Estimate(sql, kRows, true, false, &sources);
                const double count = std::max(Count(table, where), 1.0);
                // Within a tenth of the count, or 15 rows of the 900.
                EXPECT_NEAR(estimate, count, std::max(count * 0.1, 15.0))
                    << type.sql << " shape " << shape << ": " << where;
                ASSERT_EQ(sources.size(), 1u);
                EXPECT_TRUE(sources[0] & exec::kPricedByStat) << type.sql << ": " << where;
            }
        }
    }
}

TEST_F(ColumnEstimateTest, AStringIsPricedByEqualityAndItsRangeByTheConstant) {
    Ok("CREATE TABLE s (id int64, k varchar, c char(4)) BTREE");
    for (int i = 0; i < 400; ++i) {
        const std::string v = i % 4 != 0 ? "'hot'" : "'v" + std::to_string(i % 100) + "'";
        Ok("INSERT INTO s VALUES (" + v + ", " + (i % 2 != 0 ? "'odd'" : "'even'") + ")");
    }
    Publish();
    EXPECT_NEAR(Estimate("SELECT id FROM s WHERE k = 'hot'", 400), 300, 1);
    EXPECT_NEAR(Estimate("SELECT id FROM s WHERE k = 'v4'", 400), 4, 1);
    EXPECT_NEAR(Estimate("SELECT id FROM s WHERE c = 'odd'", 400), 200, 1);
    for (const char* sql : {"SELECT id FROM s WHERE k > 'hot'", "SELECT id FROM s WHERE k LIKE 'h%'",
                            "SELECT id FROM s WHERE k = 'never'"}) {
        EXPECT_EQ(Estimate(sql, 400), Estimate(sql, 400, /*with=*/false)) << sql;
    }
}

TEST_F(ColumnEstimateTest, ASpilledValueLeavesWhatIsNotListedToTheConstant) {
    Ok("CREATE TABLE s (id int64, k varchar(16)) BTREE");
    const std::string wide(200, 'x');
    for (int i = 0; i < 200; ++i) {
        Ok("INSERT INTO s VALUES ('" + (i % 2 != 0 ? std::string("hot") : wide) + "')");
    }
    Publish();
    EXPECT_NEAR(Estimate("SELECT id FROM s WHERE k = 'hot'", 200), 100, 1);
    const std::string sql = "SELECT id FROM s WHERE k = '" + wide + "'";
    EXPECT_EQ(Estimate(sql, 200), Estimate(sql, 200, /*with=*/false));
    // Nor is its distinct count one: a join by it would be every pair.
    Ok("CREATE TABLE r (id int64, k varchar(16)) BTREE");
    for (int i = 0; i < 200; ++i) Ok("INSERT INTO r VALUES ('" + wide + std::to_string(i) + "')");
    Publish();
    const std::string join = "SELECT s.id FROM s JOIN r ON r.k = s.k";
    EXPECT_EQ(Estimate(join, 200), Estimate(join, 200, /*with=*/false));
}

// ---- What the statistic does not say (CY-R4, CY-Q17, R8) ------------------------------

TEST_F(ColumnEstimateTest, ALiteralOutsideWhatWasSeenTakesTheConstant) {
    Ok("CREATE TABLE o (id int64, few int64, many int64, other int64) BTREE");
    for (int i = 0; i < 600; ++i) {
        Ok("INSERT INTO o VALUES (" + std::to_string(i % 5) + ", " + std::to_string(i) + ", 1)");
    }
    Publish();
    for (const char* where : {
             "few = 77", "many = 9000", "many = -1", "many > 9000", "many < 9000",
             "many BETWEEN 7000 AND 9000", "few = NULL",
             "few IN (1, 77)",  // one value nobody saw, and so the whole list
         }) {
        const std::string sql = std::string("SELECT id FROM o WHERE ") + where;
        std::vector<std::uint8_t> sources;
        EXPECT_EQ(Estimate(sql, 600, true, false, &sources), Estimate(sql, 600, /*with=*/false))
            << where;
        EXPECT_FALSE(sources[0] & exec::kPricedByStat) << where;
    }
    // One end inside and one out: each by what can price it.
    EXPECT_NEAR(Estimate("SELECT id FROM o WHERE many >= 300 AND many < 9000", 600),
                300 * exec::kRangeEndSelectivity, 3);
}

// PLAN-AD-001-S1: an `OR` no statistic prices whole is the sum of its
// branches, each by its statistic, its key or its constant.
TEST_F(ColumnEstimateTest, AnOrAcrossColumnsIsTheSumOfItsBranches) {
    Ok("CREATE TABLE o (id int64, few int64, many int64) BTREE");
    for (int i = 0; i < 600; ++i) {
        Ok("INSERT INTO o VALUES (" + std::to_string(i % 5) + ", " + std::to_string(i) + ")");
    }
    Publish();
    std::vector<std::uint8_t> sources;
    EXPECT_NEAR(Estimate("SELECT id FROM o WHERE few = 1 OR id = 3", 600, true, false, &sources),
                121, 1);
    EXPECT_TRUE(sources[0] & exec::kPricedByStat);
    EXPECT_NEAR(Estimate("SELECT id FROM o WHERE id BETWEEN 10 AND 39 OR id = 3", 600), 31, 0.5);
    // No statistic at all: 1/100 of the rows, and the key's one.
    EXPECT_NEAR(Estimate("SELECT id FROM o WHERE few = 1 OR id = 3", 600, /*with=*/false), 7, 0.5);
}

// PLAN-AC-001-S3: what an `OR`'s branches share is priced once, in the flat
// list, and the tree for the rest.
TEST_F(ColumnEstimateTest, AnOrsCommonConjunctIsCountedOnce) {
    Ok("CREATE TABLE m (id int64, a int64, b int64) BTREE");
    Ok("CREATE TABLE q (id int64, c int64) BTREE");
    for (int i = 0; i < 400; ++i) {
        Ok("INSERT INTO m VALUES (" + std::to_string(i % 10) + ", " + std::to_string(i / 10 % 10) +
           ")");
        Ok("INSERT INTO q VALUES (" + std::to_string(i % 10) + ")");
    }
    Publish();
    for (const char* where : {"(a = 3 AND b = 1) OR (a = 3 AND b = 2)",
                              "(a >= 5 AND b = 1) OR (b = 2 AND a >= 5)", "a = 3 OR a = 3",
                              "(a = 3 AND b = 1) OR (b = 2 AND a = 3 AND b < 5) OR a = 3",
                              // Held flat already, by the text or by the first of two.
                              "a = 3 AND ((a = 3 AND b = 1) OR (a = 3 AND b = 2))",
                              "((a = 3 AND b = 1) OR (a = 3 AND b = 2)) AND "
                              "((a = 3 AND b < 5) OR (a = 3 AND b >= 5))"}) {
        const double count = Count("m", where);
        EXPECT_NEAR(Estimate(std::string("SELECT id FROM m WHERE ") + where, 400), count,
                    count * 0.3)
            << where;
    }
    // A tree of both relations, its common conjunct at the first's step.
    EXPECT_NEAR(Estimate("SELECT m.id FROM m JOIN q ON m.id = q.id WHERE "
                         "(m.a = 3 AND q.c = 3) OR (m.a = 3 AND q.c = 4)", 400),
                400 * 0.1 * 0.2, 1);
}

TEST_F(ColumnEstimateTest, NoShareIsUnderARow) {
    Ok("CREATE TABLE z (id int64, a int64 NULL, b int64) BTREE");
    for (int i = 0; i < 500; ++i) Ok("INSERT INTO z VALUES (3, " + std::to_string(i) + ")");
    Publish();
    EXPECT_EQ(Estimate("SELECT id FROM z WHERE a IS NULL", 500), 1.0);
    EXPECT_EQ(Estimate("SELECT id FROM z WHERE a != 3", 500), 1.0);
    EXPECT_EQ(Estimate("SELECT id FROM z WHERE a IS NULL AND b = 7 AND b < 9", 500), 1.0);
    // And no model makes a price that is not a number.
    for (const ColumnModel model : testing_plan::kColumnModels) {
        Publish(model);
        for (const char* where : {"a = 3", "a != 3", "a > 2", "b BETWEEN 3 AND 90", "a IS NOT NULL",
                                  "NOT (a = 3 AND b = 7)", "b IN (1, 2)"}) {
            for (const bool average : {false, true}) {
                const double rows = Estimate(std::string("SELECT id FROM z WHERE ") + where, 500,
                                             true, average);
                EXPECT_TRUE(rows >= 1.0 && rows <= 500.0) << where << ": " << rows;
            }
        }
    }
}

TEST_F(ColumnEstimateTest, NoShareIsOverTheRelation) {
    // More NULLs than a relation of the prior's size has rows: the column's
    // NULLs, given back for the second conjunct, give back no more than it holds.
    Ok("CREATE TABLE y (id int64, a int64 NULL) BTREE");
    for (int i = 0; i < 400; ++i) {
        Ok("INSERT INTO y VALUES (" + (i % 100 != 0 ? "NULL" : std::to_string(i)) + ")");
    }
    // Bounds whose distance no double holds.
    Ok("CREATE TABLE f (id int64, x float64) BTREE");
    Publish();
    EXPECT_LE(Estimate("SELECT id FROM y WHERE a IS NOT NULL AND a != 100", 2), 2.0);
    Ok("IMPORT STATISTICS ON f (x) FROM 'KDS-STATISTICS 1 COLUMN type=float64 rows=100 "
       "distinct=50 rows_read=100 bounds=-1.7e308,1.7e308'");
    const std::string far = "15" + std::string(307, '0') + ".0";
    for (const bool average : {false, true}) {
        const double rows = Estimate("SELECT id FROM f WHERE x > -" + far + " AND x < " + far, 100,
                                     true, average);
        EXPECT_TRUE(rows >= 1.0 && rows <= 100.0) << rows;
    }
}

// ---- Joins ---------------------------------------------------------------------------

TEST_F(ColumnEstimateTest, AJoinIsPricedByDistinctValuesAndNullsFromEitherSide) {
    Ok("CREATE TABLE p (id int64, code int64) BTREE");
    Ok("CREATE TABLE c (id int64, pid int64 NULL, tag int64) BTREE");
    for (int i = 0; i < 400; ++i) Ok("INSERT INTO p VALUES (" + std::to_string(i % 20) + ")");
    for (int i = 0; i < 400; ++i) {
        Ok("INSERT INTO c VALUES (" + (i % 2 == 0 ? "NULL" : std::to_string(1 + i)) + ", " +
           std::to_string(i % 20) + ")");
    }
    Publish();
    // Half the references are NULL.
    EXPECT_NEAR(Estimate("SELECT p.id FROM c JOIN p ON c.pid = p.id", 400), 200, 2);
    EXPECT_NEAR(Estimate("SELECT p.id FROM p JOIN c ON c.pid = p.id", 400), 200, 2);
    // Twenty values a side: 400 * 400 / 20, where the constant says 400.
    EXPECT_NEAR(Estimate("SELECT p.id FROM p JOIN c ON c.tag = p.code", 400), 8000, 10);
    EXPECT_NEAR(Estimate("SELECT p.id FROM c JOIN p ON c.tag = p.code", 400), 8000, 10);
    EXPECT_NEAR(Estimate("SELECT p.id FROM p JOIN c ON c.tag = p.code", 400, /*with=*/false), 400,
                1);
}

TEST_F(ColumnEstimateTest, AReferencesNullsAreLeftOutOnceInTheWholeChain) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE");
    Ok("CREATE TABLE q (id int64, v int64) BTREE");
    Ok("CREATE TABLE c (id int64, pid int64 NULL) BTREE");
    for (int i = 0; i < 400; ++i) {
        Ok("INSERT INTO p VALUES (" + std::to_string(i % 100) + ")");
        Ok("INSERT INTO q VALUES (1)");
        Ok("INSERT INTO c VALUES (" + (i % 4 != 0 ? "NULL" : std::to_string(1 + i)) + ")");
    }
    Publish();
    for (const char* sql : {
             "SELECT p.id FROM c JOIN p ON c.pid = p.id",
             "SELECT p.id FROM c JOIN p ON c.pid = p.id WHERE c.pid IS NOT NULL",
             "SELECT p.id FROM p JOIN c ON c.pid = p.id WHERE c.pid IS NOT NULL",
             "SELECT p.id FROM c JOIN p ON c.pid = p.id JOIN q ON c.pid = q.id",
         }) {
        EXPECT_NEAR(Estimate(sql, 400), 100, 2) << sql;
    }
    // A group that reads two relations' columns, each the second of its own, is
    // no conjunct of one column: `c.pid`'s NULLs are not `p.v`'s to give back.
    EXPECT_NEAR(Estimate("SELECT p.id FROM c JOIN p ON p.id = c.id "
                         "WHERE (c.pid != 5 OR p.v = 2) AND (p.v < 50 OR p.v > 90)", 400),
                400 * 0.26 * 0.59, 6);
}

TEST_F(ColumnEstimateTest, ARangeThatCrossesAJoinNarrowsItOnce) {
    // `code`, `tag` and `pid` hold 1 to 400 once each, half of `pid` NULL.
    for (const char* storage : {"BTREE", "HEAP"}) {
        const std::string p = std::string("p") + storage[0];
        const std::string c = std::string("c") + storage[0];
        Ok("CREATE TABLE " + p + " (id int64 PRIMARY KEY, code int64) " + storage);
        Ok("CREATE TABLE " + c + " (id int64 PRIMARY KEY, pid int64 NULL, tag int64) " + storage);
        for (int i = 1; i <= 400; ++i) {
            const std::string n = std::to_string(i);
            Ok("INSERT INTO " + p + " VALUES (" + n + ", " + n + ")");
            Ok("INSERT INTO " + c + " VALUES (" + n + ", " + (i % 2 == 0 ? "NULL" : n) + ", " + n +
               ")");
        }
        Publish();
        const std::string forward = "SELECT p.id FROM " + p + " AS p JOIN " + c + " AS c ON ";
        const std::string backward = "SELECT p.id FROM " + c + " AS c JOIN " + p + " AS p ON ";
        for (const std::string& from : {forward, backward}) {
            // Written on either side or on both, a window or one end.
            for (const char* where : {"c.tag = p.code WHERE p.code < 41",
                                      "c.tag = p.code WHERE c.tag < 41",
                                      "c.tag = p.code WHERE p.code < 41 AND c.tag < 41",
                                      "c.tag = p.code WHERE c.tag > 100 AND p.code <= 140"}) {
                EXPECT_NEAR(Estimate(from + where, 400), 40, 4) << from << where;
            }
            // The reference's NULLs are out once, too: 64 of 128 keys are named.
            // The key's own window is priced by its width's band, 128 exactly.
            EXPECT_NEAR(Estimate(from + "c.pid = p.id WHERE c.pid BETWEEN 1 AND 128", 400), 64, 6)
                << from << storage;
        }
    }
}

// ---- One order for every binding (CY-Q18) -----------------------------------------------

TEST_F(ColumnEstimateTest, UnderFixedTheFirstBindingDoesNotChooseTheOrder) {
    Ok("CREATE TABLE a (id int64, st int64) BTREE");
    Ok("CREATE TABLE b (id int64, aid int64, st int64) BTREE");
    for (int i = 0; i < 600; ++i) {
        const std::string st = std::to_string(i % 50 == 0 ? 1 + i / 50 : 0);
        Ok("INSERT INTO a VALUES (" + st + ")");
        Ok("INSERT INTO b VALUES (" + std::to_string(1 + i) + ", " +
           std::to_string(i % 13) + ")");
    }
    Publish();
    const auto average = [&](const char* st) {
        return Estimate(std::string("SELECT id FROM a WHERE st = ") + st, 600, true, true);
    };
    EXPECT_EQ(average("0"), average("3"));
    EXPECT_NEAR(average("3"), 600.0 / 13, 1);
    EXPECT_NEAR(Estimate("SELECT id FROM a WHERE st = 0", 600), 588, 1);
    EXPECT_NEAR(Estimate("SELECT id FROM a WHERE st = 3", 600), 1, 0.1);

    const auto order_of = [&](const std::string& st) {
        const std::string plan =
            Run("ANALYZE SELECT b.id FROM b JOIN a ON b.aid = a.id WHERE a.st = " + st +
                " AND b.st = 5");
        const std::size_t at = plan.find("est=");
        return at == std::string::npos ? plan : plan.substr(at + 4, 1);
    };
    // Planned, the literal chooses: a hot one leaves `b` driving.
    EXPECT_EQ(order_of("0"), "0");
    EXPECT_EQ(order_of("3"), "1");
    // Captured, the first binding is hot in one instance and rare in the
    // other, and the order is one.
    std::vector<std::string> drivers;
    for (const char* first : {"0", "3"}) {
        dispatcher_->captured_plans().ForgetRelation(OidOf("a"));
        dispatcher_->set_join_order(exec::JoinOrder::kFixed);
        drivers.push_back(order_of(first));
    }
    EXPECT_EQ(drivers[0], drivers[1]);
}

TEST_F(ColumnEstimateTest, AnAverageWindowReadsItsWidthAndNotItsPlace) {
    Ok("CREATE TABLE w (id int64, v int64) BTREE");
    for (int i = 0; i < 1000; ++i) Ok("INSERT INTO w VALUES (" + std::to_string(i) + ")");
    Publish();
    const auto at = [&](int low, int high) {
        return Estimate("SELECT id FROM w WHERE v BETWEEN " + std::to_string(low) + " AND " +
                            std::to_string(high),
                        1000, true, true);
    };
    EXPECT_DOUBLE_EQ(at(100, 200), at(700, 800));
    EXPECT_NEAR(at(100, 200), 100, 10);
    EXPECT_LT(at(100, 110), at(100, 200));
    const std::string open = "SELECT id FROM w WHERE v > 900";
    EXPECT_EQ(Estimate(open, 1000, true, true), Estimate(open, 1000, /*with=*/false));
}

// ---- How a version reaches a compile -----------------------------------------------------

TEST_F(ColumnEstimateTest, TheStewardCarriesAMovedVersionAndAnOperatorsActIsSeenAtOnce) {
    Ok("CREATE TABLE q (id int64, v int64) BTREE");
    for (int i = 0; i < 50; ++i) Ok("INSERT INTO q VALUES (" + std::to_string(i % 4) + ")");
    Publish();
    const catalog::Oid q = OidOf("q");
    const auto column = [&] {
        return boot_->catalog.InitTableAccess(q).value()->schema.columns[1];
    };
    const auto held = [&] { return stats_.Current()->Column(q, column()); };
    ASSERT_NE(held(), nullptr);

    // An operator's act: the next compile reads it.
    std::uint64_t generation = stats_.generation();
    Ok("DELETE STATISTICS ON q (v)");
    EXPECT_GT(stats_.generation(), generation);
    EXPECT_EQ(held(), nullptr);
    Ok("IMPORT STATISTICS ON q (v) FROM 'KDS-STATISTICS 1 COLUMN type=int64 rows=9 distinct=3 "
       "rows_read=9'");
    ASSERT_NE(held(), nullptr);
    EXPECT_EQ(held()->rows, 9.0);
    // One that moves no published version publishes nothing.
    generation = stats_.generation();
    Ok("LOCK STATISTICS ON q (v)");
    Ok("UNLOCK STATISTICS ON q (v)");
    EXPECT_EQ(stats_.generation(), generation);

    // What nobody told the planner of: the steward's step sees that it moved,
    // and one after it publishes nothing.
    ASSERT_TRUE(dispatcher_->column_statistics()
                    .Store(q, testing_plan::GatherNow(boot_->catalog, store_, q)[1], false, true,
                           false)
                    .ok());
    EXPECT_EQ(held()->rows, 9.0);
    ASSERT_TRUE(stats_.StewardStep(boot_->catalog, store_, 1'000'000'000).ok());
    EXPECT_EQ(held()->rows, 50.0);
    generation = stats_.generation();
    ASSERT_TRUE(stats_.StewardStep(boot_->catalog, store_, 1'000'000'001).ok());
    EXPECT_EQ(stats_.generation(), generation);

    // R11 `[quiet-wrong]`: another definition of the column reads none, the
    // snapshot unchanged.
    catalog::SysColumnRow other = column();
    ++other.generation;
    EXPECT_EQ(stats_.Current()->Column(q, other), nullptr);
    other = column();
    other.type_val = catalog::kTypeValUint64;
    EXPECT_EQ(stats_.Current()->Column(q, other), nullptr);

    // A drop's versions go at the steward's next step.
    const catalog::SysColumnRow row = column();
    Ok("DROP TABLE q");
    ASSERT_TRUE(stats_.StewardStep(boot_->catalog, store_, 1'000'000'002).ok());
    EXPECT_EQ(stats_.Current()->Column(q, row), nullptr);
}

TEST_F(ColumnEstimateTest, AnAnalyzeNamesWhatPricedEachStep) {
    Ok("CREATE TABLE u (id int64, k int64) BTREE");
    Ok("CREATE TABLE l (id int64, uid int64, v int64) BTREE");
    for (int i = 0; i < 60; ++i) {
        Ok("INSERT INTO u VALUES (" + std::to_string(i % 6) + ")");
        Ok("INSERT INTO l VALUES (" + std::to_string(1 + i) + ", " + std::to_string(i % 3) + ")");
    }
    const std::string sql = "SELECT l.v FROM l JOIN u ON l.uid = u.id WHERE l.v = 1";
    EXPECT_NE(Run("ANALYZE " + sql).find(" src=0:const,1:bound"), std::string::npos)
        << Run("ANALYZE " + sql);
    Publish();
    EXPECT_NE(Run("ANALYZE " + sql).find(" src=0:prior+stat,1:bound"), std::string::npos)
        << Run("ANALYZE " + sql);
}

// A block whose compared columns have no statistic is priced as if the
// instance had none, its margins too (CY-R4, CY-Q19).
TEST_F(ColumnEstimateTest, AStatisticOfAColumnNobodyComparesInformsNothing) {
    Ok("CREATE TABLE u (id int64, k int64, spare int64) BTREE");
    Ok("CREATE TABLE l (id int64, k int64, v int64) BTREE");
    for (int i = 0; i < 20; ++i) {
        Ok("INSERT INTO u VALUES (" + std::to_string(i) + ", 1)");
        Ok("INSERT INTO l VALUES (" + std::to_string(i) + ", 1)");
    }
    dispatcher_->set_plan_stats(&stats_);
    stats_.set_columns(&dispatcher_->column_statistics());
    const std::string sql = "SELECT l.v FROM l JOIN u ON l.k = u.k WHERE l.v > 5";
    const auto cost = [&] {
        const std::string plan = Run("ANALYZE " + sql);
        const std::size_t at = plan.find("switch=");
        return at == std::string::npos ? plan : plan.substr(at, plan.find(" capture", at) - at);
    };
    const std::string blind = cost();
    auto of_u = testing_plan::GatherNow(boot_->catalog, store_, OidOf("u"));
    ASSERT_TRUE(dispatcher_->column_statistics().Store(OidOf("u"), of_u[2], false, true, false).ok());
    ASSERT_TRUE(stats_.RepublishManaged());
    EXPECT_EQ(cost(), blind);
}

// ---- The advice (PLAN-AE-002-S4; plan-stats.md §12) --------------------------------------

class PlanAdviceTest : public ColumnEstimateTest {
protected:
    // A status column of a relation of 100,000 rows, as its statistic says:
    // `st` 1 on 95 %, 2 on 4 %, 3 on 1 %, `kind` `hot` on 90 % and `rare`.
    void SetUp() override {
        ColumnEstimateTest::SetUp();
        dispatcher_->set_plan_stats(&stats_);
        stats_.set_columns(&dispatcher_->column_statistics());
        Ok("CREATE TABLE t (id int64, st int64, kind varchar(16), v int64) BTREE");
        for (int i = 0; i < 40; ++i) {
            Ok("INSERT INTO t VALUES (" + std::to_string(i == 0 ? 3 : i < 3 ? 2 : 1) + ", '" +
               (i % 10 == 0 ? "rare" : "hot") + "', " + std::to_string(i) + ")");
        }
        Ok("CREATE INDEX t_st ON t (st)");
        Ok("CREATE INDEX t_kind ON t (kind)");
    }
    void Statistic(const std::string& column, const std::string& type, const std::string& common,
                   int distinct) {
        Ok("IMPORT STATISTICS ON t (" + column + ") FROM 'KDS-STATISTICS 1 COLUMN type=" + type +
           " rows=100000 distinct=" + std::to_string(distinct) +
           " leaves=900 leaves_read=200 rows_read=10000 common=" + common + "'");
    }
    void Skewed() { Statistic("st", "int64", "1=9500,2=400,3=100", 3); }
    std::string Advise(const std::string& sql) { return Run("ADVISE PLAN FOR " + sql); }
    static std::string PlanOf(const std::string& reply) {
        const std::size_t at = reply.find(" plan=CREATE PLAN ");
        return at == std::string::npos ? "" : reply.substr(at + 6);
    }
    static std::string VariantsOf(const std::string& reply) {
        const std::string plan = PlanOf(reply);
        const std::size_t at = plan.find(" VARIANT ");
        return at == std::string::npos ? "" : plan.substr(at + 1);
    }
};

#define EXPECT_HAS(text, part) EXPECT_NE((text).find(part), std::string::npos) << (text)
#define EXPECT_HAS_NOT(text, part) EXPECT_EQ((text).find(part), std::string::npos) << (text)

TEST_F(PlanAdviceTest, AHotValueIsAdvisedTheWalkAndEveryOtherKeepsTheIndex) {
    Skewed();
    const std::string sql = "SELECT id, v FROM t WHERE st = ";
    const std::string hot = Advise(sql + "1");
    EXPECT_HAS(hot, " in_force=written searched=0 cost_ratio=0.");
    EXPECT_HAS(hot, " arms=(INDEX t_st rows=95000 price=30224 src=stat, SCAN rows=100000 "
                    "price=7486 src=stat)");
    EXPECT_HAS(hot, " statistics=(t.st origin=imported version=1 age_s=");
    EXPECT_HAS(hot, " leaves=200/900)");
    EXPECT_EQ(VariantsOf(hot),
              "VARIANT value1 WHEN ARG(1) = 1 ORDER (t) ACCESS t SCAN VARIANT advised ELSE ORDER (t)");
    // The rare value's advice is the same plan, and nothing to gain itself.
    const std::string rare = Advise(sql + "3");
    EXPECT_HAS(rare, " cost_ratio=1.000 ");
    EXPECT_EQ(VariantsOf(rare), VariantsOf(hot));

    // One row for the shape, no literal of the example beside the rule's.
    const std::string view = Run("SELECT arms, statistics, proposal FROM sys.plan_advice");
    EXPECT_HAS(view, "INDEX t_st rows=1000 ");
    EXPECT_HAS(view, "t.st origin=imported");
    EXPECT_HAS(view, "st = ? VARIANT value1 WHEN ARG(1) = 1 ");

    // Nothing applied; issued as given, each value takes its arm, same rows.
    EXPECT_HAS(Run("ANALYZE " + sql + "1"), "IndexProbe");
    const std::string before = Run(sql + "1 ORDER BY id");
    Ok(PlanOf(hot));
    EXPECT_HAS(Run("ANALYZE " + sql + "1"), "/value1");
    EXPECT_HAS_NOT(Run("ANALYZE " + sql + "1"), "IndexProbe");
    EXPECT_HAS(Run("ANALYZE " + sql + "2"), "IndexProbe");
    EXPECT_EQ(Run(sql + "1 ORDER BY id"), before);
    // And it is then the plan in force, at the advice's own price.
    const std::string adopted = Advise(sql + "1");
    EXPECT_HAS(adopted, " in_force=admin:advised_");
    EXPECT_HAS(adopted, "/value1 searched=0 cost_ratio=1.000 ");
}

TEST_F(PlanAdviceTest, TheClauseAStatementCarriesIsThePlanPriced) {
    Skewed();
    const std::string forced = Advise("SELECT id FROM t WHERE st = 3 PLAN (ACCESS t SCAN)");
    EXPECT_HAS(forced, " in_force=clause searched=0 cost_ratio=0.2");
    EXPECT_HAS_NOT(PlanOf(forced), "PLAN (");
}

TEST_F(PlanAdviceTest, AStringIsNamedAsAStatementWritesItAndItsArgumentIsCounted) {
    Statistic("kind", "varchar(16)", "hot=9000,ra%27re=990", 3);
    const std::string advice =
        Advise("SELECT id FROM t WHERE v > 5 AND (kind = 'hot') AND id != 7");
    EXPECT_HAS(VariantsOf(advice), "VARIANT value1 WHEN ARG(2) = 'hot' ORDER (t) ACCESS t SCAN ");
    // A quote no literal can hold is a value no rule can name.
    EXPECT_HAS_NOT(VariantsOf(advice), "value2");
    Ok(PlanOf(advice));
    EXPECT_HAS(Run("ANALYZE SELECT id FROM t WHERE v > 9 AND (kind = 'hot') AND id != 8"),
               "/value1");
}

// The advice numbers the literal as the plan made from it is read.
TEST_F(PlanAdviceTest, ADistanceInTheSelectListIsNoArgumentOfTheAdvice) {
    Skewed();
    Ok("ALTER TABLE t RENAME TO old_t");
    Ok("CREATE TABLE t (id int64, st int64, vec vector(2)) BTREE");
    for (int i = 0; i < 40; ++i) {
        Ok("INSERT INTO t VALUES (" + std::to_string(i == 0 ? 3 : i < 3 ? 2 : 1) + ", '[1, 2]')");
    }
    Ok("CREATE INDEX t_st2 ON t (st)");
    Skewed();
    const std::string sql = "SELECT id, l2_distance(vec, '[1, 2]') FROM t WHERE st = 1";
    const std::string advice = Advise(sql);
    EXPECT_HAS(VariantsOf(advice), "VARIANT value1 WHEN ARG(1) = 1 ORDER (t) ACCESS t SCAN ");
    Ok(PlanOf(advice));
    EXPECT_HAS(Run("ANALYZE " + sql), "/value1");
    EXPECT_HAS(Run("ANALYZE SELECT id FROM t WHERE st = 1"), "/value1");
}

// Q8: three values at most; past them the index stands for the rest, unless
// they are the whole column, whose one arm is then the walk.
TEST_F(PlanAdviceTest, ThreeValuesAreNamedAndAColumnOfHotValuesAloneIsWalked) {
    Statistic("st", "int64", "1=2500,2=2400,3=2300,4=2200,5=600", 5);
    const std::string some = Advise("SELECT id FROM t WHERE st = 4");
    EXPECT_EQ(VariantsOf(some),
              "VARIANT value1 WHEN ARG(1) = 4 ORDER (t) ACCESS t SCAN "
              "VARIANT value2 WHEN ARG(1) = 1 ORDER (t) ACCESS t SCAN "
              "VARIANT value3 WHEN ARG(1) = 2 ORDER (t) ACCESS t SCAN "
              "VARIANT advised ELSE ORDER (t)");
    EXPECT_HAS(some, " why=the walk is cheaper for 4 values, of which the plan names 3 ");
    Ok("DELETE STATISTICS ON t (st)");
    Statistic("st", "int64", "1=2500,2=2500,3=2500,4=2500", 4);
    EXPECT_EQ(VariantsOf(Advise("SELECT id FROM t WHERE st = 4")),
              "VARIANT advised ELSE ORDER (t) ACCESS t SCAN");
}

// R12: what only a constant prices is shown so and advised nothing; nor is
// what no count of values can tell.
TEST_F(PlanAdviceTest, WhatNoStatisticPricesIsAdvisedNothing) {
    const auto none = [&](const std::string& sql, const std::string& why) {
        const std::string reply = Advise(sql);
        EXPECT_EQ(reply.rfind("ADVISED PLAN ", 0), 0u) << reply;
        EXPECT_HAS(reply, " why=" + why);
        EXPECT_EQ(PlanOf(reply), "") << reply;
        EXPECT_HAS(reply, " cost_ratio=1.000 ");
    };
    const std::string blind = "SELECT id FROM t WHERE st = 1";
    EXPECT_HAS(Advise(blind), " arms=(INDEX t_st rows=1000 price=332 src=const, SCAN rows=100000 ");
    none(blind, "no statistic prices the index's rows");
    Skewed();
    none("SELECT id FROM t WHERE st = 77", "no statistic prices the index's rows");
    none(blind + " LIMIT 10", "a LIMIT an arm stops at");
    none(blind + " ORDER BY id LIMIT 10", "a LIMIT an arm stops at");
    none("SELECT id FROM t WHERE id = 5", "the engine reads the relation by Lookup");
    none("SELECT id FROM t WHERE v = 5", "no index serves the statement");
    none("SELECT id FROM t WHERE st = 1 AND id IN (SELECT id FROM t WHERE v = 1)",
         "a plan for this statement is not implemented");
    // A sort holds every row whatever the LIMIT, so both arms read to the end.
    EXPECT_HAS(VariantsOf(Advise(blind + " ORDER BY v LIMIT 10")), "ACCESS t SCAN");
    // A list or a range has no one value for a rule to name.
    const std::string range = Advise("SELECT id FROM t WHERE st IN (1, 2)");
    EXPECT_HAS(range, " arms=(INDEX t_st rows=99000 ");
    EXPECT_HAS(range, " why=the walk is cheaper for these values and no rule");
    EXPECT_EQ(PlanOf(range), "") << range;
    // Two equalities on two columns: the index's own is the one priced.
    EXPECT_HAS(Advise("SELECT id FROM t WHERE st = 1 AND v = 3"), "INDEX t_st rows=95000 ");
}

TEST_F(PlanAdviceTest, AColumnWithNoHotValueIsAdvisedNothing) {
    Statistic("st", "int64", "1=100,2=100,3=100", 100);
    const std::string reply = Advise("SELECT id FROM t WHERE st = 1");
    EXPECT_HAS(reply, " why=the index stands for every value listed");
    EXPECT_EQ(PlanOf(reply), "") << reply;
}

// A join whose one order cannot serve every value: the value written and the
// commonest have their own order, the rest the average binding's.
TEST_F(PlanAdviceTest, AJoinsOrderIsAdvisedByValueOnlyWhereAValueMovesIt) {
    Ok("CREATE TABLE c (id int64, rg int64, w int64) BTREE");
    Ok("CREATE TABLE o (id int64, cu int64, zp int64) BTREE");
    Ok("CREATE INDEX c_rg ON c (rg)");
    Ok("CREATE INDEX o_cu_zp ON o (cu, zp)");
    Ok("CREATE INDEX o_zp ON o (zp)");
    for (int i = 1; i <= 20; ++i) {
        Ok("INSERT INTO c VALUES (" + std::to_string(i % 5) + ", 1)");
        Ok("INSERT INTO o VALUES (" + std::to_string(i) + ", " + std::to_string(i % 4) + ")");
    }
    const auto import = [&](const std::string& on, const std::string& figures) {
        Ok("IMPORT STATISTICS ON " + on + " FROM 'KDS-STATISTICS 1 COLUMN type=int64 " + figures +
           "'");
    };
    import("c (rg)", "rows=10000 distinct=100 rows_read=1000 common=1=10,2=10,3=10");
    import("o (cu)", "rows=100000 distinct=10000 rows_read=1000");
    import("o (zp)", "rows=100000 distinct=30 rows_read=100000 common=1=60000,2=30000,3=12,4=10 "
                     "bounds=5,30");
    const std::string sql = "SELECT o.id, c.w FROM o JOIN c ON o.cu = c.id WHERE o.zp = ";
    const std::string rare = Advise(sql + "3 AND c.rg = 1");
    EXPECT_HAS(rare, " searched=1 ");
    EXPECT_HAS(rare, " order=(o, c) ");
    EXPECT_EQ(VariantsOf(rare),
              "VARIANT value1 WHEN ARG(1) = 3 ORDER (o, c) VARIANT advised ELSE ORDER (c, o)");
    const std::string hot = Advise(sql + "1 AND c.rg = 1");
    EXPECT_HAS(hot, " order=(c, o) ");
    // Its own order is the `ELSE`'s; a listed value that wants another has it.
    EXPECT_EQ(VariantsOf(hot), VariantsOf(rare));
    EXPECT_HAS(hot, " statistics=(o.zp origin=imported");
    // A list decides this one, and no rule names a list: `c.rg` alone would
    // send the values 1 and 2 there too.
    const std::string list =
        Advise("SELECT o.id, c.w FROM o JOIN c ON o.cu = c.id WHERE o.zp IN (3, 4) AND c.rg = 1");
    EXPECT_HAS(list, " order=(o, c) ");
    EXPECT_HAS(list, " why=this statement's own order is not in the plan");
    EXPECT_EQ(VariantsOf(list), "VARIANT advised ELSE ORDER (c, o)");
    // Issued, the rows stay.
    const std::string before = Run(sql + "3 AND c.rg = 1 ORDER BY o.id");
    Ok(PlanOf(rare));
    EXPECT_HAS(Run("ANALYZE " + sql + "3 AND c.rg = 1"), "/value1");
    EXPECT_EQ(Run(sql + "3 AND c.rg = 1 ORDER BY o.id"), before);
}

TEST_F(PlanAdviceTest, ACommentBeforeTheClauseLeavesThePlanIssuable) {
    Skewed();
    const std::string advice =
        Advise("SELECT id FROM t WHERE st = 1 -- why\n PLAN (ACCESS t INDEX t_st)");
    EXPECT_HAS(advice, " in_force=clause ");
    EXPECT_HAS_NOT(PlanOf(advice), "--");
    Ok(PlanOf(advice));
}

// A rule compares 64 signed bits: a `uint64` past them is priced and not named.
TEST_F(PlanAdviceTest, AUint64PastTheSignedRangeIsNamedByNoRule) {
    Ok("CREATE TABLE u (id int64, c uint64) BTREE");
    Ok("CREATE INDEX u_c ON u (c)");
    const auto import = [&](const std::string& common) {
        Ok("IMPORT STATISTICS ON u (c) FROM 'KDS-STATISTICS 1 COLUMN type=uint64 rows=100000 "
           "distinct=2 leaves=900 leaves_read=200 rows_read=10000 common=" + common + "'");
    };
    import("18446744073709551611=9000,1=1000");
    for (const std::string value : {"18446744073709551611", "1"}) {
        const std::string advice = Advise("SELECT id FROM u WHERE c = " + value);
        EXPECT_HAS(advice, " why=the walk is cheaper for these values and no rule");
        EXPECT_EQ(PlanOf(advice), "") << advice;
    }
    import("9223372036854775807=9000,1=1000");
    EXPECT_HAS(VariantsOf(Advise("SELECT id FROM u WHERE c = 1")),
               "VARIANT value2 WHEN ARG(1) = 9223372036854775807 ");
}

}  // namespace
}  // namespace kds::server
