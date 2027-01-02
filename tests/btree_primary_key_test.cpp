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

// DR-S3d, DR-S3e and KEY-AB-001-R4 (`docs/spec/heap-and-tuple.md` §3.1c): a
// btree carries a declared primary key in one of two forms, fixed at
// `CREATE TABLE` from the declaration alone, and refuses any other.
//
//   F0  a single `int64` first column: the relation as it always was, the
//       keyword a spelling of it (DR-R9).
//   F1  a key whose columns' codes total 52 bits or less: the key is the
//       Keystone id (`exec/embedded_key.hpp`), with no index.
//
// In either form the Keystone is left as it is (DR-R1): a 52-bit id, placed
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

// KEY-AB-001-R4: a key that is neither the Keystone nor embedded is refused
// at the key's byte, before anything is made, and told what to write.
TEST_F(BtreePrimaryKeyTest, AKeyABtreeCannotStoreByIsRefusedWithWhatToWrite) {
    const std::string before = Run("SELECT name FROM sys.objects");
    const auto refused = [&](const std::string& sql, const std::string& why, bool bits) {
        for (const char* storage : {"", " BTREE"}) {  // no word means BTREE (Q3)
            const DispatchOutcome outcome = db_->dispatcher().Dispatch(sql + storage);
            const std::string& reply = outcome.response;
            EXPECT_EQ(outcome.status.code(), StatusCode::kInvalidArgument) << sql << " " << reply;
            EXPECT_NE(reply.find(why), std::string::npos) << sql << " -> " << reply;
            EXPECT_EQ(reply.find("BITS <n>") != std::string::npos, bits) << sql << " -> " << reply;
            EXPECT_NE(reply.find("HEAP (byte " + std::to_string(sql.find("PRIMARY")) + ")"),
                      std::string::npos)
                << sql << " -> " << reply;
        }
        // The same declaration is a heap's.
        Ok(sql + " HEAP", "CREATED");
        Ok("DROP TABLE t", "DROPPED");
    };
    // Too wide, and an integer column could take fewer bits.
    refused("CREATE TABLE t (a int32, b int32, PRIMARY KEY (a, b))",
            "a number of 52 bits, and this key takes 64: give an integer column fewer in the "
            "key's list (a BITS <n> holds 0 to 2^n - 1)",
            true);
    refused("CREATE TABLE t (d date, k int64, PRIMARY KEY (d, k))",
            "this key takes 96: give an integer column fewer in the key's list (k BITS", true);
    // The column named is the widest, the one a bound helps.
    refused("CREATE TABLE t (a int8, k int64, PRIMARY KEY (a, k))",
            "this key takes 72: give an integer column fewer in the key's list (k BITS", true);
    refused("CREATE TABLE t (u uint64 PRIMARY KEY, v int64)", "this key takes 64", true);
    // Too wide whatever its integer columns are bounded to.
    refused("CREATE TABLE t (a date, b date, PRIMARY KEY (a, b))", "this key takes 64", false);
    refused("CREATE TABLE t (a date, b int8, c bool, d bool, e bool, PRIMARY KEY (a, b, c, d, e))",
            "this key takes 64", false);
    // A type no number of the id's holds, first of the key's by its order.
    for (const std::string type : {"char(4)", "varchar(16)", "uuid", "decimal(9,2)", "timestamp",
                                   "float64", "bytea"}) {
        refused("CREATE TABLE t (n int64, c " + type + ", PRIMARY KEY (n, c))",
                "column 'c' is " + type.substr(0, type.find('(')) +
                    ", which no such number holds",
                false);
    }
    // The last position the catalog row's byte names, and the one past it.
    std::string far = "CREATE TABLE t (";
    for (int i = 0; i < 254; ++i) far += "f" + std::to_string(i) + " int8, ";
    refused(far + "f254 int8, k int32, PRIMARY KEY (k))",
            "among its table's first 255 columns, and column 'k' is declared after them", false);
    Ok(far + "k int32, PRIMARY KEY (k))", "CREATED");
    std::string row = "INSERT INTO t VALUES (";
    for (int i = 0; i < 254; ++i) row += "0, ";
    Ok(row + "7)", "INSERTED");
    EXPECT_EQ(Rows("SELECT k FROM t WHERE k = 7").rows, (Table{{"7"}}));
    Ok("DROP TABLE t", "DROPPED");
    EXPECT_EQ(Run("SELECT name FROM sys.objects"), before);
    EXPECT_TRUE(Indexes("$").empty());
}

// The key form and the hidden column are catalog facts, logged with the
// relation: what a client saw before a crash it sees after, a btree's
// embedded key and a heap's indexed one alike.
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
    ok("CREATE TABLE w (k varchar(40), n int64, v int64, PRIMARY KEY (k, n)) HEAP", "CREATED");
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
