#include <algorithm>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "sim/instance.hpp"
#include "view_text.hpp"

// KEY-AB-001-S2: a btree's primary key whose columns `BITS n` bounds.
//
// R3 `[quiet-wrong]`: no path places a row outside a bound. R6
// `[quiet-wrong]`: a read's constant outside one names no row, is no refusal
// and opens no walk, and rests on R3. H3 `[quiet-wrong]`: id order is key
// order and one key is one id, read as the same rows in a heap answering
// every statement alike.

namespace kds::server {
namespace {

using Table = std::vector<std::vector<std::string>>;

class BoundedKeyTest : public ::testing::Test {
protected:
    void SetUp() override {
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
    void Ok(const std::string& sql, const std::string& tag) {
        const std::string reply = Run(sql);
        ASSERT_EQ(reply.rfind(tag, 0), 0u) << sql << " -> " << reply;
    }
    void Refused(const std::string& sql, const std::string& why) {
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        EXPECT_NE(reply.find(why), std::string::npos) << sql << " -> " << reply;
    }
    // Refused at the byte `token` was written at, the last one.
    void RefusedAt(const std::string& sql, const std::string& why, const std::string& token) {
        Refused(sql, why);
        Refused(sql, "(byte " + std::to_string(sql.rfind(token)) + ")");
    }
    // The statement reads nothing by its values, and its reply is `reply`.
    void Empty(const std::string& sql, const std::string& reply) {
        EXPECT_EQ(Run(sql), reply) << sql;
        const std::string plan = Run("ANALYZE " + sql);
        EXPECT_NE(plan.find(" empty="), std::string::npos) << sql << "\n" << plan;
    }

    // The archive's order line: 48 of the id's 52 bits.
    void OrderLine() {
        Ok("CREATE TABLE ol (w int32, d int32, o int64, n int32, q int64, "
           "PRIMARY KEY (w BITS 12, d BITS 4, o BITS 26, n BITS 6)) BTREE",
           "CREATED");
        Ok("INSERT INTO ol VALUES (1, 2, 7, 1, 71), (1, 2, 5, 2, 52), (1, 2, 5, 1, 51), "
           "(1, 1, 9, 1, 91), (4095, 15, 67108863, 63, 99), (0, 0, 0, 0, 0)",
           "INSERTED");
    }

    std::unique_ptr<sim::SimInstance> db_;
};

TEST_F(BoundedKeyTest, TheDeclarationIsKeptAndShown) {
    OrderLine();
    EXPECT_TRUE(Rows("SELECT name FROM sys.indexes").rows.empty());
    const auto described = Rows("DESCRIBE ol");
    EXPECT_EQ(described.Column("key_bits"),
              (std::vector<std::string>{"12", "4", "26", "6", "NULL"}));
    EXPECT_EQ(described.Column("primary_key"), (std::vector<std::string>{"1", "2", "3", "4", "0"}));
    // An unbounded column of an embedded key takes its type's width.
    Ok("CREATE TABLE m (a int16, b int64, bits int8, PRIMARY KEY (b BITS 20, a, bits bits 3))",
       "CREATED");
    EXPECT_EQ(Rows("SELECT key_bits FROM sys.columns WHERE rel_name = 'm' ORDER BY pos").rows,
              (Table{{"16"}, {"20"}, {"3"}}));
    // The Keystone's own column and an indexed key's take none.
    Ok("CREATE TABLE k (id int64 PRIMARY KEY, bits int64)", "CREATED");
    Ok("CREATE TABLE h (a int32, bits int8, PRIMARY KEY (bits, a)) HEAP", "CREATED");
    for (const char* name : {"k", "h"}) {
        EXPECT_EQ(Rows(std::string("DESCRIBE ") + name).Column("key_bits"),
                  (std::vector<std::string>{"NULL", "NULL"}));
    }
}

TEST_F(BoundedKeyTest, ABoundTheKeyCannotHaveIsRefusedAtItsByte) {
    RefusedAt("CREATE TABLE t (a int32, PRIMARY KEY (a BITS 5)) HEAP", "UNSUPPORTED", "BITS");
    RefusedAt("CREATE TABLE t (id int64, PRIMARY KEY (id BITS 20))", "UNSUPPORTED", "BITS");
    RefusedAt("CREATE TABLE t (v int8, id int64, PRIMARY KEY (id BITS 20))", "UNSUPPORTED", "BITS");
    for (const std::string type : {"varchar(16)", "date", "bool", "uuid", "decimal(9,2)"}) {
        RefusedAt("CREATE TABLE t (a int8, b " + type + ", PRIMARY KEY (a, b BITS 5))",
                  "BITS bounds an integer column", "BITS");
    }
    for (const auto& [type, most] : std::vector<std::pair<std::string, int>>{
             {"int8", 7}, {"int16", 15}, {"int32", 31}, {"int64", 52}, {"uint64", 52}}) {
        const std::string head = "CREATE TABLE t" + type + " (v int8, a " + type +
                                 ", PRIMARY KEY (a BITS ";
        // One `int64` column is the Keystone wherever it is declared.
        if (type != "int64") Ok(head + std::to_string(most) + "))", "CREATED");
        const std::string two = "CREATE TABLE u" + type + " (a " + type +
                                ", b int8, PRIMARY KEY (a BITS ";
        for (const int n : {0, most + 1, 4096}) {
            RefusedAt(two + std::to_string(n) + ", b BITS 1))",
                      "takes 1 to " + std::to_string(most), "BITS " + std::to_string(n));
        }
    }
    // Together past the id, or beside a column that cannot be fitted: never
    // a relation whose bound nothing enforces.
    for (const auto& [key, why] : std::vector<std::pair<std::string, std::string>>{
             {"a BITS 31, b BITS 22", "takes 53: give an integer column fewer in the key's list (a BITS"},
             {"a BITS 31, c", "takes 63: give an integer column fewer in the key's list (c BITS"},
             {"a BITS 5, b", "takes 69: give an integer column fewer in the key's list (b BITS"},
             {"a BITS 5, s", "column 's' is varchar"}}) {
        RefusedAt("CREATE TABLE t (a int32, b int64, c int32, s varchar(16), PRIMARY KEY (" + key +
                      "))",
                  why, "PRIMARY");
        // A heap refuses `BITS`, so its advice is the key without it.
        Refused("CREATE TABLE t (a int32, b int64, c int32, s varchar(16), PRIMARY KEY (" + key +
                    "))",
                "declare the table HEAP, without BITS (byte");
    }
    for (const char* key : {"a BITS", "a BITS -3", "a BITS x", "a BITS 3 4", "a BIT 3"}) {
        Refused("CREATE TABLE t (a int32, b int8, PRIMARY KEY (" + std::string(key) + "))", "byte");
    }
    // The list's word: a column's own `PRIMARY KEY` takes none.
    Refused("CREATE TABLE t (a int32 PRIMARY KEY BITS 4)", "byte");
    EXPECT_NE(Run("SELECT * FROM t").find("ERR"), std::string::npos);
}

// ---- R3 ---------------------------------------------------------------------

TEST_F(BoundedKeyTest, NoPathPlacesARowOutsideABound) {
    OrderLine();
    const std::string before = Run("SELECT * FROM ol");
    const auto refused = [&](const std::string& sql, const std::string& column,
                             const std::string& token) {
        const DispatchOutcome outcome = db_->dispatcher().Dispatch(sql);
        const std::string& reply = outcome.response;
        EXPECT_EQ(outcome.status.code(), StatusCode::kOutOfRange) << sql << " -> " << reply;
        EXPECT_NE(reply.find("primary key column '" + column + "' is BITS "), std::string::npos)
            << sql << " -> " << reply;
        EXPECT_NE(reply.find("(byte " + std::to_string(sql.rfind(token)) + ")"),
                  std::string::npos)
            << sql << " -> " << reply;
    };
    refused("INSERT INTO ol VALUES (4096, 1, 1, 1, 0)", "w", "4096");
    refused("INSERT INTO ol VALUES (1, 16, 1, 1, 0)", "d", "16");
    refused("INSERT INTO ol VALUES (1, 1, 67108864, 1, 0)", "o", "67108864");
    refused("INSERT INTO ol VALUES (1, 1, 1, -1, 0)", "n", "-1");
    refused("INSERT INTO ol VALUES (5000000000, 1, 1, 1, 0)", "w", "5000000000");
    // A later row refuses the statement's earlier ones with it.
    refused("INSERT INTO ol VALUES (9, 9, 9, 9, 0), (9, 9, 9, 64, 0)", "n", "64");
    refused("INSERT INTO ol (q, n, o, d, w) VALUES (0, 1, 1, 77, 1)", "d", "77");
    refused("INSERT INTO ol (keyidentity, w, d, o, n, q) VALUES (1, 1, 17, 1, 1, 0)", "d", "17");
    refused("INSERT INTO ol VALUES (1, 2, 5, 65, 0) ON CONFLICT DO NOTHING", "n", "65");
    refused("INSERT INTO ol VALUES (1, 2, 5, 65, 0) ON CONFLICT (w, d, o, n) DO UPDATE SET q = 1",
            "n", "65");
    // The key's `UPDATE`, by a literal and by a value it computes.
    const std::string row = " WHERE w = 1 AND d = 2 AND o = 5 AND n = 1";
    refused("UPDATE ol SET n = 64" + row, "n", "64");
    refused("UPDATE ol SET o = 99999999, d = 3" + row, "o", "99999999");
    refused("UPDATE ol SET d = d + 14" + row, "d", "d + 14");
    refused("UPDATE ol SET d = d - 3" + row, "d", "d - 3");
    // A template's call.
    Ok("CREATE TEMPLATE put (w int32, o int64) AS "
       "INSERT INTO ol VALUES ($w, 3, $o, 3, 0); END", "CREATED");
    Refused("CALL put(1, 67108864)", "primary key column 'o' is BITS 26");
    Refused("CALL put(-1, 1)", "primary key column 'w' is BITS 12");
    Ok("CREATE TEMPLATE move (o int64, to_o int64) AS "
       "UPDATE ol SET o = $to_o WHERE w = 1 AND d = 2 AND o = $o AND n = 1; END", "CREATED");
    Refused("CALL move(5, 67108864)", "primary key column 'o' is BITS 26");
    EXPECT_EQ(Run("SELECT * FROM ol"), before);
    // Inside its bound each is a row.
    Ok("CALL put(1, 67108863)", "CALLED put");
    Ok("CALL move(5, 67108863)", "CALLED move");
    Ok("UPDATE ol SET n = 63 WHERE w = 0 AND d = 0 AND o = 0 AND n = 0", "UPDATED 1");
    EXPECT_EQ(Rows("SELECT q FROM ol WHERE w = 1 AND d = 2 AND o = 67108863 AND n = 1").rows,
              (Table{{"51"}}));
    EXPECT_TRUE(Rows("SELECT q FROM ol" + row).rows.empty());
}

TEST_F(BoundedKeyTest, TheOneKeyPastTheIdIsRefusedAndReadAsNoRow) {
    Ok("CREATE TABLE f (a int64, b int32, v int64, PRIMARY KEY (a BITS 40, b BITS 12))",
       "CREATED");
    Ok("INSERT INTO f VALUES (1099511627775, 4094, 1), (0, 0, 2)", "INSERTED");
    EXPECT_EQ(Rows("SELECT MAX(keyidentity), MIN(keyidentity) FROM f").rows,
              (Table{{"4503599627370495", "1"}}));
    Refused("INSERT INTO f VALUES (1099511627775, 4095, 1)", "the one key this relation cannot");
    const std::string top = " WHERE a = 1099511627775 AND b = 4095";
    EXPECT_EQ(Run("SELECT v FROM f" + top), "v");
    EXPECT_NE(Run("ANALYZE SELECT v FROM f" + top).find("Lookup f"), std::string::npos)
        << Run("ANALYZE SELECT v FROM f" + top);
    EXPECT_EQ(Run("UPDATE f SET v = 9" + top), "UPDATED 0");
    EXPECT_EQ(Run("UPDATE f SET b = 1" + top), "UPDATED 0");
    EXPECT_EQ(Run("DELETE FROM f" + top), "DELETED 0");
    EXPECT_EQ(Rows("SELECT b FROM f WHERE a = 1099511627775 AND b BETWEEN 4095 AND 4095").rows,
              Table{});
    EXPECT_EQ(Rows("SELECT b FROM f WHERE a = 1099511627775").rows, (Table{{"4094"}}));
}

// ---- R6 ---------------------------------------------------------------------

TEST_F(BoundedKeyTest, AConstantOutsideABoundNamesNoRowAndIsNoRefusal) {
    OrderLine();
    for (const char* where : {
             "w = 4096", "w = -1", "w = 1 AND d = 16", "w = 1 AND d = 2 AND o = 67108864",
             "w = 1 AND d = 2 AND o = 5 AND n = 64", "n = 64", "o = -1", "w >= 4096", "w > 4095",
             "d < 0", "d <= -1", "w = 1 AND d BETWEEN 16 AND 20", "w = 1 AND d BETWEEN -9 AND -1",
             "w = 5000000000 AND d = 1",
         }) {
        Empty(std::string("SELECT q FROM ol WHERE ") + where, "q");
        Empty(std::string("UPDATE ol SET q = 0 WHERE ") + where, "UPDATED 0");
        Empty(std::string("DELETE FROM ol WHERE ") + where, "DELETED 0");
        EXPECT_EQ(Rows(std::string("SELECT COUNT(*) FROM ol WHERE NOT (") + where + ")").rows,
                  (Table{{"6"}}))
            << where;
    }
    Empty("UPDATE ol SET n = 5 WHERE w = 1 AND d = 2 AND o = 5 AND n = 64", "UPDATED 0");
    // Those a value inside the bound still passes.
    for (const char* where : {"w >= 4095", "w > 4094", "d <= 0", "d < 1"}) {
        EXPECT_EQ(Rows(std::string("SELECT COUNT(*) FROM ol WHERE ") + where).rows,
                  (Table{{"1"}}))
            << where;
    }
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM ol WHERE n != 64 AND d NOT IN (16, 99) AND w < 9999 AND "
                   "o > -1")
                  .rows,
              (Table{{"6"}}));
    // A range is cut to the bound, and stays the key's range.
    const std::string cut = "SELECT o, n FROM ol WHERE w = 1 AND d BETWEEN -5 AND 999";
    EXPECT_NE(Run("ANALYZE " + cut).find("Range ol"), std::string::npos) << Run("ANALYZE " + cut);
    EXPECT_EQ(Rows(cut).rows, (Table{{"9", "1"}, {"5", "1"}, {"5", "2"}, {"7", "1"}}));
    // An `OR` whose one branch is outside is the other branch's.
    const std::string either =
        "SELECT q FROM ol WHERE (w = 4096 AND d = 1) OR (w = 1 AND d = 1) ORDER BY q";
    EXPECT_NE(Run("ANALYZE " + either).find("IndexUnion"), std::string::npos)
        << Run("ANALYZE " + either);
    EXPECT_EQ(Rows(either).rows, (Table{{"91"}}));
    // Under a plan that names the key's arm, the values refuse nothing.
    EXPECT_EQ(Run("SELECT q FROM ol WHERE w = 1 AND d = 2 AND o = 5 AND n = 64 "
                  "PLAN STRICT (ACCESS ol TUPLE_KEY)"),
              "q");
    EXPECT_EQ(Run("UPDATE ol SET q = 1 WHERE w = 1 AND d = 2 AND o = 5 AND n = 64 "
                  "PLAN STRICT (ACCESS ol TUPLE_KEY)"),
              "UPDATED 0");
}

// `[quiet-wrong]` A `uint64` past int64 is carried by its digits, its integer
// wrapped negative: read as that, `u <= <the largest>` would find no row.
TEST_F(BoundedKeyTest, AUint64PastInt64IsAboveEveryBound) {
    Ok("CREATE TABLE u (u uint64, b int8, PRIMARY KEY (u BITS 20, b))", "CREATED");
    Ok("INSERT INTO u VALUES (0, 1), (1048575, 2)", "INSERTED");
    const std::string top = "18446744073709551615";
    const Table all = {{"1"}, {"2"}};
    for (const std::string& where : {"u <= " + top, "u < " + top, "u != " + top,
                                     "u BETWEEN 0 AND " + top}) {
        EXPECT_EQ(Rows("SELECT b FROM u WHERE " + where).rows, all) << where;
    }
    const std::string ranged = Run("ANALYZE SELECT b FROM u WHERE u BETWEEN 0 AND " + top);
    EXPECT_NE(ranged.find("Range u"), std::string::npos) << ranged;
    Empty("SELECT b FROM u WHERE u = " + top, "b");
    Empty("SELECT b FROM u WHERE u >= " + top, "b");
    Empty("SELECT b FROM u WHERE u > " + top + " AND b = 1", "b");
    Refused("INSERT INTO u VALUES (" + top + ", 1)", "cannot hold " + top);
}

// Two sides bounded differently: the values one side alone holds match none.
TEST_F(BoundedKeyTest, AJoinKeyOutsideTheOtherSidesBoundMatchesNothing) {
    Ok("CREATE TABLE a (x int64, y int32, v int64, PRIMARY KEY (x BITS 10, y BITS 10))", "CREATED");
    Ok("CREATE TABLE b (x int64, y int32, v int64, PRIMARY KEY (x BITS 4, y BITS 3))", "CREATED");
    Ok("INSERT INTO a VALUES (3, 5, 1), (15, 7, 2), (16, 7, 3), (3, 8, 4), (1000, 1000, 5)",
       "INSERTED");
    Ok("INSERT INTO b VALUES (3, 5, 10), (15, 7, 20), (0, 0, 30)", "INSERTED");
    // One `ON` equality: the native compile's form, whose step is the probe.
    for (const char* from : {"a JOIN b ON b.x = a.x WHERE b.y = a.y",
                             "b JOIN a ON b.x = a.x WHERE b.y = a.y"}) {
        const std::string sql = std::string("SELECT a.v, b.v FROM ") + from;
        EXPECT_EQ(Rows(sql + " ORDER BY a.v").rows, (Table{{"1", "10"}, {"2", "20"}})) << sql;
        EXPECT_NE(Run("ANALYZE " + sql).find("Probe "), std::string::npos) << Run("ANALYZE " + sql);
        // The literal crosses the join to the side that cannot hold it.
        EXPECT_EQ(Rows(sql + " AND a.x = 1000").rows, Table{}) << sql;
        EXPECT_EQ(Rows(sql + " AND a.x >= 15").rows, (Table{{"2", "20"}})) << sql;
    }
    EXPECT_EQ(Rows("SELECT v FROM a WHERE NOT EXISTS (SELECT 1 FROM b WHERE b.x = a.x AND b.y = "
                   "a.y) ORDER BY v")
                  .rows,
              (Table{{"3"}, {"4"}, {"5"}}));
}

// `[quiet-wrong]` A template keeps its compiled `WHERE` and puts each call's
// values in it: whether they name a row is asked of them, never kept.
TEST_F(BoundedKeyTest, AKeptUpdateIsJudgedByEachCallsValue) {
    Ok("CREATE TABLE t (a int64, b int64, v int64, PRIMARY KEY (a BITS 8, b BITS 8))", "CREATED");
    Ok("INSERT INTO t VALUES (1, 1, 0), (2, 2, 0)", "INSERTED");
    Ok("CREATE TEMPLATE inc (a int64, b int64) AS "
       "UPDATE t SET v = v + 1 WHERE a = $a AND b = $b; END", "CREATED");
    Ok("CREATE TEMPLATE more (a int64) AS UPDATE t SET v = v + 10 WHERE a >= $a; END", "CREATED");
    const auto v = [&] { return Rows("SELECT v FROM t").rows; };
    for (int i = 0; i < 2; ++i) {
        Ok("CALL inc(256, 1)", "CALLED inc");
        Ok("CALL inc(1, 1)", "CALLED inc");
        Ok("CALL inc(1, -1)", "CALLED inc");
        Ok("CALL inc(2, 2)", "CALLED inc");
        Ok("CALL inc(2, 1)", "CALLED inc");
        EXPECT_EQ(v(), (Table{{std::to_string(i + 1)}, {std::to_string(i + 1)}}));
    }
    for (int i = 0; i < 2; ++i) {
        Ok("CALL more(256)", "CALLED more");
        Ok("CALL more(2)", "CALLED more");
    }
    EXPECT_EQ(v(), (Table{{"2"}, {"22"}}));
}

// "The `WHERE` pins the key whole" is the statement's shape and no value's: a
// template is registered under values that stand in for its calls'.
TEST_F(BoundedKeyTest, WhetherAWherePinsTheKeyIsItsShapes) {
    Ok("CREATE TABLE t (a int32, b int32, v int64, PRIMARY KEY (a BITS 8, b BITS 8))", "CREATED");
    Ok("INSERT INTO t VALUES (1, 1, 5), (1, 2, 6)", "INSERTED");
    Ok("CREATE TEMPLATE rekey (b int32, c int32) AS "
       "UPDATE t SET b = $c WHERE a = 1 AND b = $b; END", "CREATED");
    Ok("CREATE TEMPLATE far (c int32) AS UPDATE t SET b = $c WHERE a = 256 AND b = 1; END",
       "CREATED");
    Ok("CALL far(3)", "CALLED far");
    Ok("CALL rekey(256, 9)", "CALLED rekey");
    Ok("CALL rekey(1, 9)", "CALLED rekey");
    EXPECT_EQ(Rows("SELECT b, v FROM t").rows, (Table{{"2", "6"}, {"9", "5"}}));
    // One value's range is a range: two parameters may be two values.
    Refused("CREATE TEMPLATE range (l int32, h int32) AS "
            "UPDATE t SET b = 7 WHERE a = 1 AND b BETWEEN $l AND $h; END",
            "names exactly one row");
    Refused("UPDATE t SET b = 7 WHERE a = 256", "names exactly one row");
}

TEST_F(BoundedKeyTest, TheBoundOutlivesACrash) {
    OrderLine();
    ASSERT_EQ(Run("SYNC"), "OK synced");
    const std::string rows = Run("SELECT keyidentity, w, d, o, n, q FROM ol");
    const std::string described = Run("DESCRIBE ol");
    db_->Crash();
    ASSERT_TRUE(db_->Reboot().ok());
    EXPECT_EQ(Run("SELECT keyidentity, w, d, o, n, q FROM ol"), rows);
    EXPECT_EQ(Run("DESCRIBE ol"), described);
    Refused("INSERT INTO ol VALUES (1, 16, 1, 1, 0)", "primary key column 'd' is BITS 4");
    Empty("SELECT q FROM ol WHERE d = 16", "q");
    Ok("ALTER TABLE ol RENAME COLUMN d TO e", "RENAMED");
    Refused("INSERT INTO ol VALUES (1, 16, 1, 1, 0)", "primary key column 'e' is BITS 4");
}

// ---- H3: the differential against a heap --------------------------------------

struct Column {
    std::string name;
    std::string type;
    int bits = 0;  // 0: no `BITS`
    std::int64_t least = 0;
    std::int64_t most = 0;
};

// Random keys of one to eight columns, values at and about each bound's
// edges, in a bounded btree and in a heap with no key. Each statement is
// answered alike, constants outside the bounds among them.
TEST_F(BoundedKeyTest, EveryStatementAnswersWhatAHeapAnswers) {
    std::mt19937_64 rng(20261231);
    const auto pick = [&](std::int64_t lo, std::int64_t hi) {
        return std::uniform_int_distribution<std::int64_t>(lo, hi)(rng);
    };
    for (int shape = 0; shape < 48; ++shape) {
        const int columns = 1 + shape % 8;
        std::vector<Column> key;
        int left = 52;
        for (int i = 0; i < columns; ++i) {
            Column c;
            c.name = "k" + std::to_string(i);
            const int after = columns - 1 - i;  // one bit at least for each
            // `date` and `bool` take no `BITS` and count their whole width.
            if (const int whole = static_cast<int>(pick(0, 9));
                (whole == 0 && left - after >= 32) || (whole == 1 && left - after >= 8)) {
                c.type = whole == 0 ? "date" : "bool";
                c.most = whole == 0 ? 20000 : 1;
                left -= whole == 0 ? 32 : 8;
                key.push_back(c);
                continue;
            }
            const int kind = static_cast<int>(pick(0, 4));
            // A single `int64` is the Keystone; `uint64` takes its place.
            c.type = std::vector<std::string>{"int8", "int16", "int32",
                                              columns == 1 ? "uint64" : "int64", "uint64"}[kind];
            const int widest = std::vector<int>{7, 15, 31, 52, 52}[kind];
            if (kind < 3 && left - after >= widest + 1 && pick(0, 3) == 0) {
                left -= widest + 1;
                c.most = (std::int64_t{1} << widest) - 1;
                c.least = -c.most - 1;
            } else {
                // The last column often fills the id.
                const int room = std::min(widest, left - after);
                c.bits = static_cast<int>(after == 0 && pick(0, 1) ? room : pick(1, room));
                left -= c.bits;
                c.most = (std::int64_t{1} << c.bits) - 1;
            }
            key.push_back(c);
        }
        std::string cols, names, declared;
        for (const Column& c : key) {
            cols += c.name + " " + c.type + ", ";
            names += (names.empty() ? "" : ", ") + c.name;
            declared += (declared.empty() ? "" : ", ") + c.name +
                        (c.bits != 0 ? " BITS " + std::to_string(c.bits) : "");
        }
        const std::string s = std::to_string(shape);
        SCOPED_TRACE("PRIMARY KEY (" + declared + ") over " + cols);
        Ok("CREATE TABLE b" + s + " (" + cols + "v int64, PRIMARY KEY (" + declared + ")) BTREE",
           "CREATED");
        Ok("CREATE TABLE h" + s + " (" + cols + "v int64) HEAP", "CREATED");
        // A value the column holds, near its edges or few in number, so that
        // prefixes repeat.
        const auto inside = [&](const Column& c) -> std::int64_t {
            const std::int64_t span = std::min<std::int64_t>(c.most - c.least, 2);
            switch (pick(0, 2)) {
                case 0: return c.least + pick(0, span);
                case 1: return c.most - pick(0, span);
                default: return std::clamp<std::int64_t>(pick(-2, 2), c.least, c.most);
            }
        };
        std::vector<std::vector<std::int64_t>> placed;
        std::string values;
        for (int i = 0; i < 60; ++i) {
            std::vector<std::int64_t> row;
            for (const Column& c : key) row.push_back(inside(c));
            if (std::find(placed.begin(), placed.end(), row) != placed.end()) continue;
            // The one key past the id, where the bits are full.
            if (left == 0 && std::equal(row.begin(), row.end(), key.begin(),
                                        [](std::int64_t v, const Column& c) { return v == c.most; })) {
                continue;
            }
            placed.push_back(row);
            values += values.empty() ? "(" : ", (";
            for (const std::int64_t v : row) values += std::to_string(v) + ", ";
            values += std::to_string(i) + ")";
        }
        Ok("INSERT INTO b" + s + " VALUES " + values, "INSERTED");
        Ok("INSERT INTO h" + s + " VALUES " + values, "INSERTED");
        // A constant for the column, outside its bound one time in three. A
        // `uint64` takes no negative, whatever its bound.
        const auto constant = [&](const Column& c) -> std::int64_t {
            if (pick(0, 2) != 0) return inside(c);
            if (c.type == "bool") return inside(c);
            const bool below = pick(0, 1) == 0 && c.type != "uint64";
            return below ? c.least - pick(1, 3) : c.most + pick(1, 3);
        };
        const auto compare = [&](const Column& c, bool equal) {
            const std::string a = std::to_string(constant(c));
            const std::string b = std::to_string(constant(c));
            switch (equal ? 0 : pick(1, 9)) {
                case 0: return c.name + " = " + a;
                case 1: return c.name + " BETWEEN " + a + " AND " + b;
                case 2: return c.name + " >= " + a;
                case 3: return c.name + " > " + a;
                case 4: return c.name + " <= " + a;
                case 5: return c.name + " < " + a;
                case 6: return c.name + " != " + a;
                case 7: return c.name + " IN (" + a + ", " + b + ")";
                case 8: return c.name + " NOT IN (" + a + ", " + b + ")";
                default: return c.name + " > " + a + " AND " + c.name + " < " + b;
            }
        };
        // Leading columns equal, then one compared, then perhaps any other.
        const auto where = [&] {
            const auto prefix = static_cast<std::size_t>(pick(0, columns));
            // From a placed row, so that a whole prefix finds one.
            const auto& row = placed[static_cast<std::size_t>(
                pick(0, static_cast<std::int64_t>(placed.size()) - 1))];
            std::string out;
            const auto add = [&](const std::string& conjunct) {
                out += (out.empty() ? "" : " AND ") + conjunct;
            };
            for (std::size_t i = 0; i < prefix; ++i) {
                add(pick(0, 9) == 0 ? compare(key[i], true)
                                    : key[i].name + " = " + std::to_string(row[i]));
            }
            if (prefix < key.size()) add(compare(key[prefix], false));
            if (pick(0, 3) == 0) {
                add(compare(key[static_cast<std::size_t>(pick(0, columns - 1))], false));
            }
            return out;
        };
        const auto alike = [&](const std::string& head, const std::string& tail) {
            const std::string want = Run(head + "h" + s + tail);
            ASSERT_NE(want.rfind("ERR", 0), 0u) << head << "h" << s << tail << " -> " << want;
            ASSERT_EQ(Run(head + "b" + s + tail), want) << head << "b" << s << tail;
        };
        // The btree emits its key's order unasked, and ids are distinct.
        ASSERT_EQ(Run("SELECT * FROM b" + s), Run("SELECT * FROM h" + s + " ORDER BY " + names));
        for (int i = 0; i < 40; ++i) {
            std::string filter = where();
            if (i % 5 == 0) filter = "(" + filter + ") OR (" + where() + ")";
            alike("SELECT * FROM ", " WHERE " + filter + " ORDER BY " + names);
            if (i % 8 == 1) alike("UPDATE ", " SET v = v + 1000 WHERE " + filter);
            if (i % 16 == 3) alike("DELETE FROM ", " WHERE " + filter);
            if (HasFatalFailure()) return;
        }
        // Each side joined to the other by the whole key.
        std::string on;
        for (const Column& c : key) {
            on += (on.empty() ? " ON x." : on.find("WHERE") == std::string::npos ? " WHERE x."
                                                                                 : " AND x.") +
                  c.name + " = y." + c.name;
        }
        const std::string join = "FROM h" + s + " AS x JOIN b" + s + " AS y" + on;
        EXPECT_EQ(Run("SELECT COUNT(*) " + join), Run("SELECT COUNT(*) FROM h" + s));
        EXPECT_NE(Run("ANALYZE SELECT x.v " + join).find("Probe b" + s), std::string::npos)
            << Run("ANALYZE SELECT x.v " + join);
        alike("SELECT * FROM ", " ORDER BY " + names);
        Ok("DROP TABLE b" + s, "DROPPED");
        Ok("DROP TABLE h" + s, "DROPPED");
    }
}

}  // namespace
}  // namespace kds::server
