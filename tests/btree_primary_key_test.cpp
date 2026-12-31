#include <algorithm>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/catalog/rows.hpp"
#include "kds/server/session.hpp"
#include "sim/instance.hpp"
#include "view_text.hpp"

// DR-S3d and DR-S3e (`instructions/v3.5.0/workorder-dr-primary-key-over-
// keystone.md` §2a): a btree carries a declared primary key in one of three
// forms, fixed at `CREATE TABLE` from the declaration alone.
//
//   F0  a single `int64` first column: the relation as it always was, the
//       keyword a spelling of it (DR-R9).
//   F1  a key whose columns' codes total 52 bits or less: the key is the
//       Keystone id (`exec/embedded_key.hpp`), with no index.
//   P1  any other key: a unique index beside a hidden, issued Keystone, as
//       on a heap.
//
// In every form the Keystone is left as it is (DR-R1): a 52-bit id, placed
// where it sorts, bound to one row at a time.

namespace kds::server {
namespace {

using Table = std::vector<std::vector<std::string>>;

class BtreePrimaryKeyTest : public ::testing::Test {
protected:
    void SetUp() override {
        // With the lock table: `PURGE INDEX` needs its units.
        sim::SimInstanceOptions options;
        options.lock_table = true;
        auto created = sim::SimInstance::Create(options);
        ASSERT_TRUE(created.ok()) << created.status().message();
        db_ = std::move(created.value());
    }

    std::string Run(const std::string& sql) { return db_->Execute(sql); }

    testing_view::ViewText Rows(const std::string& sql) {
        return testing_view::ReadViewText(Run(sql));
    }

    std::string Plan(const std::string& select) { return Run("ANALYZE " + select); }

    void Ok(const std::string& sql, const std::string& tag) {
        const std::string reply = Run(sql);
        ASSERT_EQ(reply.rfind(tag, 0), 0u) << sql << " -> " << reply;
    }

    // The statement is refused, and its refusal says `why`.
    void Refused(const std::string& sql, const std::string& why) {
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find(why), std::string::npos) << sql << " -> " << reply;
    }

    // The names of the indexes `sys.indexes` lists that begin with `like`.
    std::vector<std::string> Indexes(const std::string& like) {
        std::vector<std::string> out;
        for (const auto& row : Rows("SELECT name FROM sys.indexes").rows) {
            if (row[0].rfind(like, 0) == 0) out.push_back(row[0]);
        }
        return out;
    }

    std::unique_ptr<sim::SimInstance> db_;
};

// ---- F0: the recommended key is today's relation (DR-R9) --------------------

TEST_F(BtreePrimaryKeyTest, TheKeywordOnAnInt64FirstColumnIsTheRelationItAlwaysWas) {
    Ok("CREATE TABLE k (id int64 PRIMARY KEY, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE plain (id int64, v int64) BTREE", "CREATED");
    // No hidden column, no index: the two relations describe alike.
    for (const char* name : {"k", "plain"}) {
        const auto described = Rows(std::string("DESCRIBE ") + name);
        EXPECT_EQ(described.Column("name"), (std::vector<std::string>{"id", "v"})) << name;
        EXPECT_EQ(described.Column("tuple_key"), (std::vector<std::string>{"1", "0"})) << name;
        EXPECT_EQ(described.Column("primary_key"), (std::vector<std::string>{"1", "0"})) << name;
    }
    EXPECT_TRUE(Indexes("$").empty());

    // And they answer alike, statement for statement, plan for plan.
    for (const char* name : {"k", "plain"}) {
        const std::string t(name);
        Ok("INSERT INTO " + t + " VALUES (5, 50), (3, 30)", "INSERTED");
        Ok("INSERT INTO " + t + " (v) VALUES (60)", "INSERTED");  // an issued key
        EXPECT_EQ(Rows("SELECT id, v FROM " + t).rows,
                  (Table{{"3", "30"}, {"5", "50"}, {"6", "60"}}));
        const std::string plan = Plan("SELECT v FROM " + t + " WHERE id = 5");
        EXPECT_NE(plan.find("Lookup " + t + " key=5"), std::string::npos) << plan;
        // The key updates (KEY-AA-001-S5), and a key a live row holds is
        // a duplicate to an UPDATE as it is to an INSERT.
        Refused("UPDATE " + t + " SET id = 3 WHERE id = 5", "duplicate tuple key");
        Refused("UPDATE " + t + " SET id = 9", "tuple key column 'id'");
        Refused("INSERT INTO " + t + " VALUES (5, 0)", "duplicate tuple key");
    }
    EXPECT_EQ(Plan("SELECT v FROM k WHERE id >= 3 AND id <= 5")
                  .substr(Plan("SELECT v FROM k WHERE id >= 3 AND id <= 5").find("step 0")),
              [&] {
                  std::string other = Plan("SELECT v FROM plain WHERE id >= 3 AND id <= 5");
                  other = other.substr(other.find("step 0"));
                  std::string::size_type at = 0;
                  while ((at = other.find("plain", at)) != std::string::npos) {
                      other.replace(at, 5, "k");
                  }
                  return other;
              }());
}

TEST_F(BtreePrimaryKeyTest, AnInt64KeyNotDeclaredFirstIsRefusedAsOnAHeap) {
    Refused("CREATE TABLE k (v int64, id int64 PRIMARY KEY) BTREE", "declared first");
    Refused("CREATE TABLE k (v int64, id int64, PRIMARY KEY (id))", "declared first");
}

// ---- P1: a key that does not embed is a unique index over a hidden Keystone -

class WideKeyTest : public BtreePrimaryKeyTest {
protected:
    void SetUp() override {
        BtreePrimaryKeyTest::SetUp();
        Ok("CREATE TABLE w (k varchar(40), n int64, v int64, PRIMARY KEY (k, n))", "CREATED");
    }

    // The home a read by the whole key `(k, n)` names in its plan.
    std::string HomeOf(const std::string& k, int n) {
        const std::string plan =
            Plan("SELECT v FROM w WHERE k = '" + k + "' AND n = " + std::to_string(n));
        const std::string::size_type at = plan.find(" home=");
        if (at == std::string::npos) return "";
        const std::string::size_type from = at + 6;
        return plan.substr(from, plan.find_first_not_of("0123456789", from) - from);
    }
};

TEST_F(WideKeyTest, TheRelationIsABtreeWithAHiddenKeystoneAndTheKeysIndex) {
    EXPECT_EQ(Rows("SELECT name, clustered_type FROM sys.tables").Find("name", "w",
                                                                         "clustered_type"),
              "BTREE");
    EXPECT_EQ(Indexes("$pkey_").size(), 1u);
    EXPECT_TRUE(Indexes("$keystone_").empty());  // a btree's Keystone is its tree
    const auto described = Rows("DESCRIBE w");
    EXPECT_EQ(described.Column("name"), (std::vector<std::string>{"k", "n", "v"}));
    EXPECT_EQ(described.Column("tuple_key"), (std::vector<std::string>{"0", "0", "0"}));
    EXPECT_EQ(described.Column("primary_key"), (std::vector<std::string>{"1", "2", "0"}));

    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    // Rows sit at their keys' homes, so a walk's order is no key's.
    EXPECT_EQ(Rows("SELECT * FROM w ORDER BY k, n").rows,
              (Table{{"ann", "1", "10"}, {"ann", "2", "20"}, {"bob", "1", "30"}}));
    Refused("INSERT INTO w VALUES ('ann', 2, 99)", "is already held");
    // A positional row is the declared columns: the key is issued.
    Refused("INSERT INTO w VALUES (7, 'cy', 1, 40)", "value(s)");
}

TEST_F(WideKeyTest, TheKeyIsReadWrittenAndMovedAsOnAHeap) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    const std::string select = "SELECT v FROM w WHERE k = 'ann' AND n = 2";
    EXPECT_EQ(Rows(select).rows, (Table{{"20"}}));
    EXPECT_NE(Plan(select).find("IndexProbe w"), std::string::npos) << Plan(select);

    const Table id = Rows("SELECT keyidentity FROM w WHERE k = 'ann' AND n = 2").rows;
    Ok("UPDATE w SET v = 21 WHERE k = 'ann' AND n = 2", "UPDATED 1");
    Ok("UPDATE w SET n = 5 WHERE k = 'ann' AND n = 2", "UPDATED 1");
    EXPECT_EQ(Rows("SELECT keyidentity FROM w WHERE k = 'ann' AND n = 5").rows, id);
    EXPECT_TRUE(Rows(select).rows.empty());
    Refused("UPDATE w SET n = 1 WHERE k = 'ann' AND n = 5", "is already held");
    // The value moved off is free at once, and a deleted one too.
    Ok("INSERT INTO w VALUES ('ann', 2, 22)", "INSERTED");
    Ok("DELETE FROM w WHERE k = 'bob' AND n = 1", "DELETED 1");
    Ok("INSERT INTO w VALUES ('bob', 1, 31)", "INSERTED");
    EXPECT_EQ(Rows("SELECT k, n, v FROM w ORDER BY k, n").rows,
              (Table{{"ann", "1", "10"}, {"ann", "2", "22"}, {"ann", "5", "21"},
                     {"bob", "1", "31"}}));
}

// ---- The hashed home (DR-S3f, `exec/hashed_key.hpp`) ------------------------

// A row is placed at the id its key hashes to, and a read that pins the whole
// key descends there before it asks the index.
TEST_F(WideKeyTest, ARowSitsAtItsKeysHomeAndAReadByTheWholeKeyDescendsThere) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    const std::string select = "SELECT v FROM w WHERE k = 'ann' AND n = 2";
    const std::string plan = Plan(select);
    EXPECT_NE(plan.find("IndexProbe w"), std::string::npos) << plan;
    EXPECT_NE(plan.find(" home="), std::string::npos) << plan;
    EXPECT_EQ(plan.find("index_scanned="), std::string::npos) << plan;  // the home answered
    EXPECT_EQ(Rows(select).rows, (Table{{"20"}}));

    const std::string home = HomeOf("ann", 2);
    ASSERT_FALSE(home.empty());
    EXPECT_LT(std::stoull(home), catalog::kHashedKeyIssuedBase);
    EXPECT_EQ(Rows("SELECT keyidentity FROM w WHERE k = 'ann' AND n = 2").rows,
              (Table{{home}}));
    // The issue mark starts above every home, and no row has drawn from it.
    EXPECT_EQ(Rows("SELECT name, next_id FROM sys.tables").Find("name", "w", "next_id"),
              std::to_string(catalog::kHashedKeyIssuedBase));

    // A key that moved keeps its row's id: the row is off its new key's home,
    // the index finds it, and its old home answers nothing for the old key.
    Ok("UPDATE w SET n = 5 WHERE k = 'ann' AND n = 2", "UPDATED 1");
    const std::string moved = "SELECT keyidentity, v FROM w WHERE k = 'ann' AND n = 5";
    EXPECT_EQ(Rows(moved).rows, (Table{{home, "20"}}));
    EXPECT_NE(Plan(moved).find("index_scanned="), std::string::npos) << Plan(moved);
    EXPECT_TRUE(Rows(select).rows.empty());
    // A partial key, a range and a list are the index's alone.
    EXPECT_EQ(Plan("SELECT v FROM w WHERE k = 'ann'").find(" home="), std::string::npos);
    EXPECT_EQ(Plan("SELECT v FROM w WHERE k = 'ann' AND n >= 1 AND n <= 5").find(" home="),
              std::string::npos);
    EXPECT_EQ(Rows("SELECT n FROM w WHERE k = 'ann' ORDER BY n").rows, (Table{{"1"}, {"5"}}));
}

// A home that is bound - by a deleted row of the same key until it is retired, by
// a row another statement put there - costs the row its place and nothing
// else: it is issued an id above every home, and the index finds it.
TEST_F(WideKeyTest, ABoundHomeGivesTheRowAnIssuedIdAndTheIndexStillFindsIt) {
    Ok("INSERT INTO w VALUES ('bob', 1, 30)", "INSERTED");
    const std::string home = HomeOf("bob", 1);
    Ok("DELETE FROM w WHERE k = 'bob' AND n = 1", "DELETED 1");
    Ok("INSERT INTO w VALUES ('bob', 1, 31)", "INSERTED");
    const Table again = Rows("SELECT keyidentity, v FROM w WHERE k = 'bob' AND n = 1").rows;
    ASSERT_EQ(again.size(), 1u);
    EXPECT_GE(std::stoull(again[0][0]), catalog::kHashedKeyIssuedBase);
    EXPECT_EQ(again[0][1], "31");
    // The deleted row is retired by the driver; the live one stays where it
    // was issued.
    ASSERT_TRUE(db_->ReclaimStep().ok());
    EXPECT_EQ(db_->unasked_retired_rows(), 1u);
    EXPECT_EQ(Rows("SELECT keyidentity, v FROM w WHERE k = 'bob' AND n = 1").rows, again);

    // Another key's row at this key's home: a row that names its own id.
    const std::string taken = HomeOf("zed", 9);
    ASSERT_FALSE(taken.empty());
    Ok("INSERT INTO w (keyidentity, k, n, v) VALUES (" + taken + ", 'sq', 1, 7)", "INSERTED");
    Ok("INSERT INTO w VALUES ('zed', 9, 90)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'zed' AND n = 9").rows, (Table{{"90"}}));
    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'sq' AND n = 1").rows, (Table{{"7"}}));
    EXPECT_EQ(Rows("SELECT keyidentity FROM w WHERE k = 'sq' AND n = 1").rows, (Table{{taken}}));
    Refused("INSERT INTO w VALUES ('zed', 9, 91)", "is already held");
}

// DR-R11: the home answers nothing the index would not. Every key is read
// two ways after every few writes - by its whole key, which tries the home,
// and by a range that pins the same one key, which is the index's alone -
// against a model, through inserts, deletes, moves and keys inserted again.
TEST_F(WideKeyTest, AReadThroughTheHomeAnswersWhatTheIndexAloneAnswers) {
    std::mt19937 rng(20261123);
    std::map<std::pair<std::string, int>, int> model;
    const std::vector<std::string> names = {"a", "b", "c", "d", "e"};
    const auto pick = [&]() {
        return std::make_pair(names[rng() % names.size()], static_cast<int>(rng() % 12));
    };
    const auto where = [](const std::pair<std::string, int>& key) {
        return "k = '" + key.first + "' AND n = " + std::to_string(key.second);
    };
    int serial = 0;
    for (int op = 0; op < 600; ++op) {
        const auto key = pick();
        const auto held = model.find(key);
        switch (rng() % 4) {
            case 0:
            case 1:
                if (held == model.end()) {
                    Ok("INSERT INTO w VALUES ('" + key.first + "', " +
                           std::to_string(key.second) + ", " + std::to_string(++serial) + ")",
                       "INSERTED");
                    model[key] = serial;
                } else {
                    Refused("INSERT INTO w VALUES ('" + key.first + "', " +
                                std::to_string(key.second) + ", 0)",
                            "is already held");
                }
                break;
            case 2:
                Ok("DELETE FROM w WHERE " + where(key),
                   held == model.end() ? "DELETED 0" : "DELETED 1");
                model.erase(key);
                break;
            default: {
                const auto to = pick();
                if (held == model.end() || model.count(to) != 0) break;
                Ok("UPDATE w SET k = '" + to.first + "', n = " + std::to_string(to.second) +
                       " WHERE " + where(key),
                   "UPDATED 1");
                model[to] = held->second;
                model.erase(key);
                break;
            }
        }
        if (op % 20 != 19) continue;
        for (const std::string& name : names) {
            for (int n = 0; n < 12; ++n) {
                const auto it = model.find({name, n});
                const Table want =
                    it == model.end() ? Table{} : Table{{std::to_string(it->second)}};
                const std::string at = "k = '" + name + "' AND n ";
                ASSERT_EQ(Rows("SELECT v FROM w WHERE " + at + "= " + std::to_string(n)).rows,
                          want)
                    << name << ' ' << n << " at op " << op;
                ASSERT_EQ(Rows("SELECT v FROM w WHERE " + at + ">= " + std::to_string(n) +
                               " AND n <= " + std::to_string(n))
                              .rows,
                          want)
                    << name << ' ' << n << " at op " << op;
            }
        }
    }
    // Some rows are at homes and some were issued ids: both ranges are in use.
    const Table ids = Rows("SELECT keyidentity FROM w").rows;
    const auto issued = std::count_if(ids.begin(), ids.end(), [](const auto& row) {
        return std::stoull(row[0]) >= catalog::kHashedKeyIssuedBase;
    });
    EXPECT_GT(issued, 0);
    EXPECT_LT(static_cast<std::size_t>(issued), ids.size());
}

// The home's premise is that no view shows two rows of one key, which holds
// for a view that is a commit point. A read-write transaction's is not: under
// REPEATABLE READ it can show the row a later commit deleted beside the
// transaction's own row of the same key. So inside one the read is the
// index's, and it answers whatever a read that never had a home answers.
TEST_F(WideKeyTest, AReadInsideAReadWriteTransactionIsTheIndexsAlone) {
    Ok("INSERT INTO w VALUES ('ann', 2, 20)", "INSERTED");
    Session reader;
    const auto in_txn = [&](const std::string& sql) {
        return db_->dispatcher().Dispatch(sql, &reader).response;
    };
    const std::string by_key = "SELECT v FROM w WHERE k = 'ann' AND n = 2";
    const std::string by_range = "SELECT v FROM w WHERE k = 'ann' AND n >= 2 AND n <= 2";
    ASSERT_EQ(in_txn("BEGIN ISOLATION LEVEL REPEATABLE READ").rfind("BEGIN", 0), 0u);
    EXPECT_EQ(testing_view::ReadViewText(in_txn(by_key)).rows, (Table{{"20"}}));

    // Committed after the reader's view was taken.
    Ok("DELETE FROM w WHERE k = 'ann' AND n = 2", "DELETED 1");
    EXPECT_TRUE(Rows(by_key).rows.empty());
    // Whatever the engine answers this insert, the two reads agree after it.
    const std::string inserted = in_txn("INSERT INTO w VALUES ('ann', 2, 99)");
    EXPECT_EQ(testing_view::ReadViewText(in_txn(by_key)).rows,
              testing_view::ReadViewText(in_txn(by_range)).rows)
        << inserted;
    // The plan names the home; the transaction's read went past it.
    const std::string plan = in_txn("ANALYZE " + by_key);
    EXPECT_NE(plan.find(" home="), std::string::npos) << plan;
    if (!testing_view::ReadViewText(in_txn(by_key)).rows.empty()) {
        EXPECT_NE(plan.find("index_scanned="), std::string::npos) << plan;
    }
    in_txn("ROLLBACK");

    // A READ ONLY transaction's view is a commit point: the home answers.
    Ok("INSERT INTO w VALUES ('cy', 1, 5)", "INSERTED");
    ASSERT_EQ(in_txn("BEGIN READ ONLY").rfind("BEGIN", 0), 0u);
    const std::string read_only = in_txn("ANALYZE SELECT v FROM w WHERE k = 'cy' AND n = 1");
    EXPECT_NE(read_only.find(" home="), std::string::npos) << read_only;
    EXPECT_EQ(read_only.find("index_scanned="), std::string::npos) << read_only;
    in_txn("COMMIT");
}

// The home's row is judged by the step's sub-chains as the probe's would be:
// `rows_matched` moves before them, and a row they refuse is refused once.
TEST_F(WideKeyTest, ASubqueryJudgesTheHomesRowAsItWouldTheProbes) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    Ok("CREATE TABLE seen (id int64, n int64)", "CREATED");
    Ok("INSERT INTO seen VALUES (1, 2)", "INSERTED");
    const std::string exists = " AND EXISTS (SELECT 1 FROM seen WHERE seen.n = w.n)";
    for (const char* n : {"1", "2"}) {
        const std::string by_key =
            "SELECT v FROM w WHERE k = 'ann' AND n = " + std::string(n) + exists;
        const std::string by_range = "SELECT v FROM w WHERE k = 'ann' AND n >= " +
                                     std::string(n) + " AND n <= " + n + exists;
        EXPECT_EQ(Rows(by_key).rows, Rows(by_range).rows) << n;
    }
    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'ann' AND n = 2" + exists).rows, (Table{{"20"}}));
    EXPECT_TRUE(Rows("SELECT v FROM w WHERE k = 'ann' AND n = 1" + exists).rows.empty());
}

// A hashed relation as a join's inner step, each outer row pinning the whole
// key by literals and its own column: the answers are the range form's.
TEST_F(WideKeyTest, AJoinOverTheRelationAnswersWhatItsRangeFormAnswers) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    Ok("CREATE TABLE o (id int64, n int64)", "CREATED");
    Ok("INSERT INTO o VALUES (1, 1), (2, 2), (3, 2), (4, 7)", "INSERTED");
    EXPECT_EQ(Rows("SELECT o.id, w.v FROM o JOIN w ON w.n = o.n WHERE w.k = 'ann' "
                   "ORDER BY o.id")
                  .rows,
              (Table{{"1", "10"}, {"2", "20"}, {"3", "20"}}));
    // The whole key by literals beside a join: the home is tried per outer row.
    EXPECT_EQ(Rows("SELECT o.id, w.v FROM o JOIN w ON w.v >= o.n WHERE w.k = 'ann' AND w.n = 2 "
                   "ORDER BY o.id")
                  .rows,
              Rows("SELECT o.id, w.v FROM o JOIN w ON w.v >= o.n WHERE w.k = 'ann' AND "
                   "w.n >= 2 AND w.n <= 2 ORDER BY o.id")
                  .rows);
}

// A READ ONLY transaction's view is a commit point and is held: after a
// later commit deletes a key's row and another inserts the key again, and
// after one moves a key, the home's row reaches the old view through undo
// or not at all, and both reads agree with what the view saw.
TEST_F(WideKeyTest, AHeldReadOnlyViewReadsThroughTheHomeWhatItReadsThroughTheIndex) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    Session reader;
    const auto held = [&](const std::string& sql) {
        return testing_view::ReadViewText(db_->dispatcher().Dispatch(sql, &reader).response).rows;
    };
    const auto both = [&](const std::string& k, int n) {
        const std::string at = "SELECT v FROM w WHERE k = '" + k + "' AND n ";
        const Table by_key = held(at + "= " + std::to_string(n));
        EXPECT_EQ(by_key, held(at + ">= " + std::to_string(n) + " AND n <= " +
                               std::to_string(n)))
            << k << ' ' << n;
        return by_key;
    };
    ASSERT_EQ(db_->dispatcher()
                  .Dispatch("BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY", &reader)
                  .response.rfind("BEGIN", 0),
              0u);
    EXPECT_EQ(both("ann", 2), (Table{{"20"}}));

    Ok("DELETE FROM w WHERE k = 'ann' AND n = 2", "DELETED 1");
    Ok("INSERT INTO w VALUES ('ann', 2, 21)", "INSERTED");       // off its home
    Ok("UPDATE w SET n = 9 WHERE k = 'bob' AND n = 1", "UPDATED 1");  // moved
    Ok("UPDATE w SET v = 11 WHERE k = 'ann' AND n = 1", "UPDATED 1");

    EXPECT_EQ(both("ann", 2), (Table{{"20"}}));  // the deleted row, as the view saw it
    EXPECT_EQ(both("bob", 1), (Table{{"30"}}));  // before the move
    EXPECT_TRUE(both("bob", 9).empty());
    EXPECT_EQ(both("ann", 1), (Table{{"10"}}));
    db_->dispatcher().Dispatch("COMMIT", &reader);

    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'ann' AND n = 2").rows, (Table{{"21"}}));
    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'bob' AND n = 9").rows, (Table{{"30"}}));
    EXPECT_TRUE(Rows("SELECT v FROM w WHERE k = 'bob' AND n = 1").rows.empty());
}

// DR-Q19, DR-Q21: such a btree keeps its delete-marked rows and its key's
// dead entries as any btree does: the rows until the engine retires them,
// the entries until `PURGE INDEX`.
TEST_F(WideKeyTest, ItsDeletedRowsAreRetiredByTheEngineAndItsKeysDeadEntriesPurgedByStatement) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10), ('ann', 2, 20), ('bob', 1, 30)", "INSERTED");
    Ok("DELETE FROM w WHERE k = 'ann' AND n = 1", "DELETED 1");
    Ok("UPDATE w SET n = 9 WHERE k = 'bob' AND n = 1", "UPDATED 1");  // one dead entry more
    ASSERT_TRUE(db_->ReclaimStep().ok());
    EXPECT_EQ(db_->unasked_retired_rows(), 1u);
    const std::vector<std::string> key = Indexes("$pkey_");
    ASSERT_EQ(key.size(), 1u);
    const std::string index = Run("PURGE INDEX " + key.front());
    EXPECT_EQ(index.rfind("PURGED INDEX", 0), 0u) << index;
    EXPECT_EQ(Rows("SELECT k, n, v FROM w ORDER BY k, n").rows,
              (Table{{"ann", "2", "20"}, {"bob", "9", "30"}}));
    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'bob' AND n = 9").rows, (Table{{"30"}}));
    // A `$name` is a name nowhere else.
    Refused("DROP INDEX " + key.front(), "");
    Refused("SELECT $pkey FROM w", "");
}

TEST_F(WideKeyTest, ItIsAForeignKeysParentByItsKeyidentity) {
    Ok("INSERT INTO w VALUES ('ann', 1, 10)", "INSERTED");
    Ok("CREATE TABLE child (id int64, w_id int64 REFERENCES w)", "CREATED");
    const Table id = Rows("SELECT keyidentity FROM w WHERE k = 'ann' AND n = 1").rows;
    ASSERT_EQ(id.size(), 1u);
    Ok("INSERT INTO child VALUES (1, " + id[0][0] + ")", "INSERTED");
    Refused("INSERT INTO child VALUES (2, 999)", "FK_VIOLATION");
    Refused("DELETE FROM w WHERE k = 'ann' AND n = 1", "FK_VIOLATION");
}

// ---- F1: a key that embeds is the Keystone id -------------------------------

class EmbeddedKeyRelationTest : public BtreePrimaryKeyTest {
protected:
    void SetUp() override {
        BtreePrimaryKeyTest::SetUp();
        Ok("CREATE TABLE e (a int32, b int16, v int64, PRIMARY KEY (a, b))", "CREATED");
    }

    void Fill() {
        // Out of key order, negatives among them.
        Ok("INSERT INTO e VALUES (2, 1, 21), (1, 2, 12), (-3, 7, -37), (1, -5, 15), (1, 1, 11), "
           "(0, 0, 0), (2, -1, 29)",
           "INSERTED");
    }
};

TEST_F(EmbeddedKeyRelationTest, TheKeyIsTheKeystoneIdAndThereIsNoIndex) {
    EXPECT_TRUE(Indexes("$").empty());
    const auto described = Rows("DESCRIBE e");
    EXPECT_EQ(described.Column("name"), (std::vector<std::string>{"a", "b", "v"}));
    EXPECT_EQ(described.Column("primary_key"), (std::vector<std::string>{"1", "2", "0"}));
    EXPECT_EQ(described.Column("tuple_key"), (std::vector<std::string>{"0", "0", "0"}));
    Fill();
    // The id is the key's code plus one (`embedded_key_test.cpp`'s vector).
    EXPECT_EQ(Rows("SELECT keyidentity FROM e WHERE a = 1 AND b = 2").rows,
              (Table{{std::to_string(0x800000018003ull)}}));
    // Leaf order is key order: a walk reads the rows by `(a, b)`.
    EXPECT_EQ(Rows("SELECT a, b FROM e").rows,
              (Table{{"-3", "7"}, {"0", "0"}, {"1", "-5"}, {"1", "1"}, {"1", "2"}, {"2", "-1"},
                     {"2", "1"}}));
}

TEST_F(EmbeddedKeyRelationTest, AWholeKeyIsALookupAndAPrefixOrARangeOfItATupleKeyRange) {
    Fill();
    const std::string point = "SELECT v FROM e WHERE a = 1 AND b = 2";
    EXPECT_EQ(Rows(point).rows, (Table{{"12"}}));
    EXPECT_NE(Plan(point).find("Lookup e key=" + std::to_string(0x800000018003ull)),
              std::string::npos)
        << Plan(point);
    // A prefix, a prefix and a range, a range on the first column.
    for (const char* ranged : {"SELECT b FROM e WHERE a = 1",
                               "SELECT b FROM e WHERE a = 1 AND b >= -5 AND b <= 1",
                               "SELECT b FROM e WHERE a >= 0 AND a <= 1"}) {
        EXPECT_NE(Plan(ranged).find("step 0 Range e"), std::string::npos)
            << ranged << "\n" << Plan(ranged);
    }
    EXPECT_EQ(Rows("SELECT b FROM e WHERE a = 1").rows, (Table{{"-5"}, {"1"}, {"2"}}));
    EXPECT_EQ(Rows("SELECT b FROM e WHERE a = 1 AND b >= -5 AND b <= 1").rows,
              (Table{{"-5"}, {"1"}}));
    EXPECT_EQ(Rows("SELECT a, b FROM e WHERE a >= 0 AND a <= 1").rows,
              (Table{{"0", "0"}, {"1", "-5"}, {"1", "1"}, {"1", "2"}}));
    // A key no row holds, a value the column cannot hold, a bound no arm
    // reads: each answered, by the walk where no id can be told.
    EXPECT_TRUE(Rows("SELECT v FROM e WHERE a = 9 AND b = 9").rows.empty());
    EXPECT_TRUE(Rows("SELECT v FROM e WHERE a = 5000000000 AND b = 1").rows.empty());
    EXPECT_EQ(Rows("SELECT v FROM e WHERE b = 1").rows, (Table{{"11"}, {"21"}}));
    EXPECT_EQ(Rows("SELECT v FROM e WHERE a > 1").rows, (Table{{"29"}, {"21"}}));
}

// `[quiet-wrong]` if the window's arithmetic were off by a column or a sign:
// every read is answered alike by the embedded relation and by a heap with
// no key holding the same rows.
TEST_F(EmbeddedKeyRelationTest, EveryReadAnswersWhatARelationWithNoKeyAnswers) {
    Ok("CREATE TABLE plain (a int32, b int16, v int64) HEAP", "CREATED");
    std::string values;
    for (int a = -4; a <= 4; ++a) {
        for (int b = -3; b <= 3; ++b) {
            if ((a * 7 + b) % 3 == 0) continue;  // gaps
            values += (values.empty() ? "(" : ", (") + std::to_string(a) + ", " +
                      std::to_string(b * 1000) + ", " + std::to_string(a * 100 + b) + ")";
        }
    }
    Ok("INSERT INTO e VALUES " + values, "INSERTED");
    Ok("INSERT INTO plain VALUES " + values, "INSERTED");
    const char* wheres[] = {
        "a = 2 AND b = 1000",       "a = -4 AND b = -3000",     "a = 2 AND b = 7",
        "a = 0",                    "a = -1",                   "a = 4",
        "a = 1 AND b >= -1000 AND b <= 2000",                   "a = -2 AND b >= 0 AND b <= 0",
        "a >= -1 AND a <= 1",       "a >= -4 AND a <= -3",      "a >= 3 AND a <= 99",
        "a >= 2 AND a <= 1",        "a = 1 AND b >= 5 AND b <= -5",
        "a >= -2147483648 AND a <= 2147483647",                 "a = 1 AND b >= -32768 AND b <= 32767",
        "a = 1 AND b = 1000 AND v = 101",                       "a = 1 AND b = 1000 AND v = 0",
        "a = 1 AND a = 2",          "a >= 0 AND a <= 2 AND b = 1000",
        "a = 3 OR a = -3",          "b >= 0 AND b <= 1000",
    };
    for (const char* where : wheres) {
        const std::string tail = std::string(" WHERE ") + where + " ORDER BY a, b";
        EXPECT_EQ(Rows("SELECT a, b, v FROM e" + tail).rows,
                  Rows("SELECT a, b, v FROM plain" + tail).rows)
            << where;
    }
}

TEST_F(EmbeddedKeyRelationTest, AKeyIsUniqueAndADeletedOneIsFree) {
    Fill();
    Refused("INSERT INTO e VALUES (1, 2, 99)", "primary key (a, b): (1, 2) is already held");
    Ok("DELETE FROM e WHERE a = 1 AND b = 2", "DELETED 1");
    // The Keystone id is the key, and a deleted id is free (KEY-AA-001-S2):
    // the row is placed over its tombstone, as on any btree.
    Ok("INSERT INTO e VALUES (1, 2, 99)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM e WHERE a = 1 AND b = 2").rows, (Table{{"99"}}));
    Refused("INSERT INTO e VALUES (1, 2, 98)", "primary key (a, b): (1, 2) is already held");
    // A value past its column, and the largest key: 48 bits leave the id room
    // for it, above the last id 48 bits hold.
    Refused("INSERT INTO e VALUES (5000000000, 1, 0)", "primary key");
    Ok("INSERT INTO e VALUES (2147483647, 32767, 0)", "INSERTED");
    EXPECT_EQ(Rows("SELECT keyidentity, b FROM e WHERE a = 2147483647 AND b = 32767").rows,
              (Table{{std::to_string(std::uint64_t{1} << 48), "32767"}}));
    Ok("INSERT INTO e VALUES (2147483647, 32766, 0)", "INSERTED");
    EXPECT_EQ(Rows("SELECT keyidentity FROM e WHERE a = 2147483647 AND b = 32766").rows,
              (Table{{std::to_string((std::uint64_t{1} << 48) - 1)}}));
}

TEST_F(EmbeddedKeyRelationTest, ItsDeletedRowsAreRetiredByTheEngine) {
    Fill();
    Ok("DELETE FROM e WHERE a = 1", "DELETED 3");
    Ok("DELETE FROM e WHERE a = 2 AND b = 1", "DELETED 1");
    ASSERT_TRUE(db_->ReclaimStep().ok());
    EXPECT_EQ(db_->unasked_retired_rows(), 4u);
    Ok("DELETE FROM e WHERE a = 0 AND b = 0", "DELETED 1");
    EXPECT_EQ(Rows("SELECT a, b FROM e").rows, (Table{{"-3", "7"}, {"2", "-1"}}));
}

TEST_F(EmbeddedKeyRelationTest, AWriteByTheWholeKeyDescendsAndAKeyColumnMovesItsRow) {
    Fill();
    Ok("UPDATE e SET v = v + 100 WHERE a = 1 AND b = 2", "UPDATED 1");
    Ok("UPDATE e SET v = 0 WHERE a = 1 AND b = 2 AND v = 5", "UPDATED 0");
    Ok("DELETE FROM e WHERE b = 1 AND a = 2", "DELETED 1");
    Ok("UPDATE e SET v = 1 WHERE a = 9 AND b = 9", "UPDATED 0");
    Ok("UPDATE e SET v = -v WHERE a = 1", "UPDATED 3");  // a prefix: the walk
    Ok("BEGIN", "BEGIN");
    EXPECT_EQ(Rows("SELECT a, b, v FROM e WHERE a = 1 AND b = 2 FOR UPDATE").rows,
              (Table{{"1", "2", "-112"}}));
    Ok("COMMIT", "COMMIT");
    EXPECT_EQ(Rows("SELECT a, b, v FROM e WHERE a >= 1 AND a <= 2").rows,
              (Table{{"1", "-5", "-15"}, {"1", "1", "-11"}, {"1", "2", "-112"},
                     {"2", "-1", "29"}}));
    // The key is the row's id here (DR-Q14), and a key column's assignment
    // moves the row (KEY-AA-001-S5, KU-10; `key_update_test.cpp`): by the
    // key whole, never by a part of it.
    Refused("UPDATE e SET b = 3 WHERE a = 1", "ERR NOT_IMPLEMENTED");
    Refused("UPDATE e SET a = 2, b = -1 WHERE a = 1 AND b = 2", "is already held");
    Ok("UPDATE e SET b = 3 WHERE a = 1 AND b = 2", "UPDATED 1");
    EXPECT_EQ(Rows("SELECT a, b, v FROM e WHERE a = 1").rows,
              (Table{{"1", "-5", "-15"}, {"1", "1", "-11"}, {"1", "3", "-112"}}));
}

TEST_F(EmbeddedKeyRelationTest, WhatARowWritesAsItsKeyidentityMustBeItsKeysId) {
    Ok("INSERT INTO e (keyidentity, a, b, v) VALUES (" + std::to_string(0x800000018003ull) +
           ", 1, 2, 12)",
       "INSERTED");
    Refused("INSERT INTO e (keyidentity, a, b, v) VALUES (77, 3, 4, 34)", "is not this row's");
    EXPECT_EQ(Rows("SELECT a, b FROM e").rows, (Table{{"1", "2"}}));
    Refused("INSERT INTO e (a, v) VALUES (1, 0)", "");  // a key column left out
}

// **The embedded key arbitrates an upsert** (EB-S4): no target, or the key's
// columns in any order, is the tuple key arbiter, at the id the row's key
// encodes to; another unique index arbitrates by its own key.
TEST_F(EmbeddedKeyRelationTest, OnConflictArbitratesByTheEmbeddedKey) {
    Fill();
    Ok("INSERT INTO e VALUES (1, 2, 99), (5, 5, 55) ON CONFLICT DO NOTHING", "INSERTED");
    Ok("INSERT INTO e VALUES (1, 1, 99), (6, 6, 66), (6, 6, 67), (-3, 7, 0) "
       "ON CONFLICT (b, a) DO NOTHING",
       "INSERTED");
    EXPECT_EQ(Rows("SELECT a, b, v FROM e WHERE v >= 11 AND v <= 99 ORDER BY a, b").rows,
              (Table{{"1", "-5", "15"}, {"1", "1", "11"}, {"1", "2", "12"}, {"2", "-1", "29"},
                     {"2", "1", "21"}, {"5", "5", "55"}, {"6", "6", "66"}}));
    Ok("INSERT INTO e VALUES (1, 2, 7), (7, 7, 77) ON CONFLICT (a, b) DO UPDATE SET v = v + "
       "EXCLUDED.v",
       "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM e WHERE a = 1 AND b = 2").rows, (Table{{"19"}}));
    EXPECT_EQ(Rows("SELECT v FROM e WHERE a = 7 AND b = 7").rows, (Table{{"77"}}));
    Refused("INSERT INTO e VALUES (8, 8, 1), (8, 8, 2) ON CONFLICT (a, b) DO UPDATE SET v = 0",
            "would update one row twice");
    // A conflict arm assigns no key column (KEY-AA-001 KU-9), and one
    // column of the key is no arbiter.
    Refused("INSERT INTO e VALUES (1, 2, 0) ON CONFLICT (a, b) DO UPDATE SET a = 3", "");
    Refused("INSERT INTO e VALUES (1, 2, 0) ON CONFLICT (a) DO NOTHING", "NOT_IMPLEMENTED");
    // A NULL key column is the insert's own refusal, and so is a
    // `keyidentity` that is not the key's id - with or without the clause,
    // a held key's or a free one's, never skipped or updated in its place.
    Refused("INSERT INTO e VALUES (NULL, 1, 0) ON CONFLICT DO NOTHING", "NULL");
    for (const char* tail : {"", " ON CONFLICT DO NOTHING",
                             " ON CONFLICT (a, b) DO UPDATE SET v = EXCLUDED.v"}) {
        Refused(std::string("INSERT INTO e (keyidentity, a, b, v) VALUES (5, 1, 2, 0)") + tail,
                "is not this row's");
        Refused(std::string("INSERT INTO e (keyidentity, a, b, v) VALUES (5, 40, 40, 0)") + tail,
                "is not this row's");
    }
    EXPECT_EQ(Rows("SELECT v FROM e WHERE a = 1 AND b = 2").rows, (Table{{"19"}}));
    // The refusal's byte is the key's, where the key is not the row's first
    // value.
    Refused("INSERT INTO e (v, b, a) VALUES (1, 8, 8), (2, 8, 8) ON CONFLICT (a, b) DO UPDATE "
            "SET v = 0",
            "(byte 49)");
    // Another unique index arbitrates by its key.
    Ok("CREATE UNIQUE INDEX e_v ON e (v)", "CREATED");
    Ok("INSERT INTO e VALUES (9, 9, 55) ON CONFLICT (v) DO NOTHING", "INSERTED");
    EXPECT_TRUE(Rows("SELECT v FROM e WHERE a = 9 AND b = 9").rows.empty());
}

// The indexed form: a composite primary key's `$pkey` index arbitrates by
// its columns in any order (EB-S4).
TEST_F(BtreePrimaryKeyTest, OnConflictArbitratesByAnIndexedPrimaryKey) {
    Ok("CREATE TABLE w (k varchar(40), n int64, v int64, PRIMARY KEY (k, n))", "CREATED");
    Ok("INSERT INTO w VALUES ('a', 1, 10), ('a', 2, 20)", "INSERTED");
    Ok("INSERT INTO w VALUES ('a', 1, 5), ('b', 1, 7) ON CONFLICT (n, k) DO UPDATE SET v = v + "
       "EXCLUDED.v",
       "INSERTED");
    EXPECT_EQ(Rows("SELECT k, n, v FROM w WHERE k = 'a' AND n = 1").rows,
              (Table{{"a", "1", "15"}}));
    EXPECT_EQ(Rows("SELECT k, n, v FROM w WHERE k = 'b' AND n = 1").rows,
              (Table{{"b", "1", "7"}}));
    Ok("INSERT INTO w VALUES ('a', 2, 0) ON CONFLICT (k, n) DO NOTHING", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM w WHERE k = 'a' AND n = 2").rows, (Table{{"20"}}));
}

TEST_F(EmbeddedKeyRelationTest, WhatIsNotBuiltOnAnEmbeddedKeyIsRefusedByName) {
    Fill();
    Refused("ALTER TABLE e DROP COLUMN a", "part of the primary key");
    Ok("ALTER TABLE e DROP COLUMN v", "DROPPED");
    EXPECT_EQ(Rows("SELECT b FROM e WHERE a = 1 AND b = 2").rows, (Table{{"2"}}));
}

TEST_F(EmbeddedKeyRelationTest, ADateKeyAndAJoinByTheKey) {
    Ok("CREATE TABLE d (day date, shard int8, v int64, PRIMARY KEY (day, shard))", "CREATED");
    EXPECT_TRUE(Indexes("$").empty());
    Ok("INSERT INTO d VALUES ('2026-01-03', 1, 31), ('2026-01-02', 3, 23), ('2026-01-02', -1, 21)",
       "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM d WHERE day = '2026-01-02' AND shard = 3").rows,
              (Table{{"23"}}));
    EXPECT_EQ(Rows("SELECT keyidentity FROM d WHERE day = '2026-01-02' AND shard = 3").rows,
              (Table{{std::to_string(((0x80004FE7ull << 8) | 0x83ull) + 1)}}));
    EXPECT_EQ(Rows("SELECT v FROM d WHERE day = '2026-01-02'").rows, (Table{{"21"}, {"23"}}));
    EXPECT_EQ(Rows("SELECT shard FROM d").rows, (Table{{"-1"}, {"3"}, {"1"}}));

    // A join whose key is the embedded key answers, whatever arm serves it.
    Fill();
    Ok("CREATE TABLE want (id int64, a int32, b int16)", "CREATED");
    Ok("INSERT INTO want VALUES (1, 1, 2), (2, 2, -1), (3, 8, 8)", "INSERTED");
    EXPECT_EQ(Rows("SELECT w.id, e.v FROM want AS w JOIN e AS e ON e.a = w.a AND e.b = w.b "
                   "ORDER BY w.id")
                  .rows,
              (Table{{"1", "12"}, {"2", "29"}}));
}

// A primary key has at most eight columns, in every form and on either kind:
// what a unique index keys and what an embedded key's catalog row names.
// Refused at the key's byte, before anything is created.
TEST_F(BtreePrimaryKeyTest, ANinthKeyColumnIsRefusedAtTheKeysByte) {
    const std::string cols = "(a int8, b int8, c int8, d int8, e int8, f int8, g int8, h int8, "
                             "i int8, v int64, ";
    for (const char* storage : {"", " HEAP"}) {
        const std::string sql = "CREATE TABLE nine " + cols +
                                "PRIMARY KEY (a, b, c, d, e, f, g, h, i))" + storage;
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << reply;
        EXPECT_NE(reply.find("at most 8 columns and this names 9 (byte " +
                             std::to_string(sql.find("PRIMARY")) + ")"),
                  std::string::npos)
            << reply;
    }
    // Four one-byte columns embed, and six do, which are 48 of the id's 52 bits.
    Ok("CREATE TABLE four (a int8, b int8, c int8, d int8, v int64, PRIMARY KEY (a, b, c, d))",
       "CREATED");
    Ok("CREATE TABLE six (a int8, b int8, c int8, d int8, e int8, f int8, "
       "PRIMARY KEY (a, b, c, d, e, f))",
       "CREATED");
    EXPECT_TRUE(Indexes("$").empty());
    Ok("INSERT INTO four VALUES (1, -2, 3, -4, 9)", "INSERTED");
    EXPECT_EQ(Rows("SELECT v FROM four WHERE a = 1 AND b = -2 AND c = 3 AND d = -4").rows,
              (Table{{"9"}}));
}

// A key that does not embed - too wide, or of a type that never does - takes
// the index, and a heap never embeds: its rows are in no key order.
TEST_F(BtreePrimaryKeyTest, OnlyAKeyThatEmbedsOnABtreeHasNoIndex) {
    Ok("CREATE TABLE fits (a int32, b int16, PRIMARY KEY (a, b))", "CREATED");
    Ok("CREATE TABLE wide (a int32, b int32, PRIMARY KEY (a, b))", "CREATED");
    Ok("CREATE TABLE text (c char(4), v int64, PRIMARY KEY (c))", "CREATED");
    Ok("CREATE TABLE onheap (a int32, b int16, PRIMARY KEY (a, b)) HEAP", "CREATED");
    EXPECT_EQ(Indexes("$pkey_").size(), 3u);

    // A key column past position 255 is one the catalog row's byte cannot
    // name, so a key that would embed by its types is indexed instead.
    std::string far = "CREATE TABLE far (";
    for (int i = 0; i < 255; ++i) far += "f" + std::to_string(i) + " int8, ";
    Ok(far + "k int32, PRIMARY KEY (k))", "CREATED");
    EXPECT_EQ(Indexes("$pkey_").size(), 4u);
    std::string row = "INSERT INTO far VALUES (";
    for (int i = 0; i < 255; ++i) row += "0, ";
    Ok(row + "7)", "INSERTED");
    EXPECT_EQ(Rows("SELECT k FROM far WHERE k = 7").rows, (Table{{"7"}}));
}

// The key form and the hidden column are catalog facts, logged with the
// relation: what a client saw before a crash it sees after, on each form.
TEST(BtreePrimaryKeyCrashTest, EachFormSurvivesACrashWithItsKeyAndItsRows) {
    sim::SimInstanceOptions options;
    options.lock_table = true;
    auto created = sim::SimInstance::Create(options);
    ASSERT_TRUE(created.ok()) << created.status().message();
    std::unique_ptr<sim::SimInstance> db = std::move(created.value());
    const auto ok = [&](const std::string& sql, const char* tag) {
        const std::string reply = db->Execute(sql);
        ASSERT_EQ(reply.rfind(tag, 0), 0u) << sql << " -> " << reply;
    };
    ok("CREATE TABLE e (a int32, b int16, v int64, PRIMARY KEY (a, b))", "CREATED");
    ok("CREATE TABLE w (k varchar(40), n int64, v int64, PRIMARY KEY (k, n))", "CREATED");
    for (int i = 0; i < 400; ++i) {
        const std::string n = std::to_string(i);
        ok("INSERT INTO e VALUES (" + std::to_string(i % 7 - 3) + ", " + n + ", " + n + ")",
           "INSERTED");
        ok("INSERT INTO w VALUES ('k" + std::to_string(i % 11) + "', " + n + ", " + n + ")",
           "INSERTED");
    }
    ok("UPDATE w SET n = 1000 WHERE k = 'k3' AND n = 3", "UPDATED 1");
    ok("DELETE FROM e WHERE a = 0 AND b = 3", "DELETED 1");
    ASSERT_EQ(db->Execute("SYNC"), "OK synced");
    const char* reads[] = {
        "SELECT a, b, v FROM e", "SELECT v FROM e WHERE a = -3 AND b = 7",
        "SELECT b FROM e WHERE a = 2 AND b >= 100 AND b <= 200",
        "SELECT k, n, v FROM w ORDER BY k, n", "SELECT v FROM w WHERE k = 'k3' AND n = 1000",
        "DESCRIBE e", "DESCRIBE w",
    };
    std::vector<std::string> before;
    for (const char* read : reads) before.push_back(db->Execute(read));

    db->Crash();
    ASSERT_TRUE(db->Reboot().ok());

    for (std::size_t i = 0; i < std::size(reads); ++i) {
        EXPECT_EQ(db->Execute(reads[i]), before[i]) << reads[i];
    }
    // Each form still enforces its key and places a new row by it.
    EXPECT_NE(db->Execute("INSERT INTO e VALUES (-3, 7, 0)").find("is already held"),
              std::string::npos);
    EXPECT_NE(db->Execute("INSERT INTO w VALUES ('k3', 1000, 0)").find("is already held"),
              std::string::npos);
    ok("INSERT INTO e VALUES (9, 9, 99)", "INSERTED");
    ok("INSERT INTO w VALUES ('zz', 1, 1)", "INSERTED");
    EXPECT_EQ(db->Execute("SELECT v FROM e WHERE a = 9 AND b = 9"), "v\\n99");
    EXPECT_EQ(db->Execute("SELECT v FROM w WHERE k = 'zz' AND n = 1"), "v\\n1");
}

}  // namespace
}  // namespace kds::server
