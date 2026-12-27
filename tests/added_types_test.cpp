#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "kds/base/float64.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/bound_cabin.hpp"
#include "kds/exec/index_key.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"

// The types TYPE-AA-001 adds (docs/spec/types.md §2c, §2d), one test a spec item
// (§6, items 9 on). The value-level property - **a type has one order**, and
// every key the engine makes of a value agrees with it (R2) - is one
// function here that each type hands its ordered sample to; the rest is
// asked end to end, because the sites S0's census lists
// (`instructions/v3.7.0/type-aa-001-s0-census.md` §2.1) answer wrong with no
// error, which only a statement's rows can show.

namespace kds::server {
namespace {

class Instance {
public:
    // `with_txn` false is the configuration a `Remount` reads its rows back
    // in: with no log, a transaction's fate does not outlive its manager.
    explicit Instance(bool with_txn = true) : with_txn_(with_txn) { Mount(1000); }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }
    // Refused, naming `words` and the byte `at` starts at in `sql`.
    void Refused(const std::string& sql, const std::string& words, const std::string& at) {
        const std::string out = Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
        ASSERT_NE(sql.rfind(at), std::string::npos) << sql;
        EXPECT_NE(out.find("byte " + std::to_string(sql.rfind(at))), std::string::npos)
            << sql << " -> " << out;
    }
    void Remount() {
        dispatcher_.reset();
        cabins_.reset();
        mgr_.reset();
        locks_.reset();
        undo_.reset();
        ids_.reset();
        boot_.reset();
        Mount(2000);
    }
    catalog::Catalog& catalog() { return boot_->catalog; }

private:
    void Mount(std::uint64_t now) {
        auto boot = bootstrap::BootstrapDatabase(store_, now);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto table = txn::LockTable::Create(/*core_count=*/1, /*max_locks_per_txn=*/4096);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                     locks_.get());
        cabins_.emplace();
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, &*cabins_, with_txn_ ? &*mgr_ : nullptr);
        if (with_txn_) dispatcher_->set_locks(locks_.get());
    }

    bool with_txn_;
    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<CommandDispatcher> dispatcher_;
};

catalog::SysColumnRow ColumnOf(std::uint32_t type_val) {
    catalog::SysColumnRow col{};
    col.pos = 1;
    catalog::SetName(col.name, "c");
    col.type_val = type_val;
    return col;
}

int Sign(int v) { return v < 0 ? -1 : (v > 0 ? 1 : 0); }

// **R2: a type has one order.** `ascending` is a type's sample in its order,
// each value distinct and in the text a statement writes it as. Over every
// pair, `CompareValues` under each operator, the `memcmp` of the index keys,
// the sort key, and the equality of an assertion's group key and of a value
// set's key all say one thing.
void ExpectOneOrder(std::uint32_t type_val, const std::vector<std::string>& ascending) {
    const catalog::SysColumnRow col = ColumnOf(type_val);
    std::vector<parser::AstValue> values;
    std::vector<std::vector<std::byte>> index_keys;
    for (const std::string& text : ascending) {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = text;
        const Status coerced = exec::CoerceLiteralToColumn(col, v);
        ASSERT_TRUE(coerced.ok()) << text << ": " << coerced.message();
        auto width = exec::IndexKeyColumnWidth(col);
        ASSERT_TRUE(width.ok());
        std::vector<std::byte> key(width.value());
        ASSERT_TRUE(exec::EncodeIndexKeyColumn(col, v, key).ok()) << text;
        values.push_back(std::move(v));
        index_keys.push_back(std::move(key));
    }
    for (std::size_t i = 0; i < values.size(); ++i) {
        for (std::size_t j = 0; j < values.size(); ++j) {
            SCOPED_TRACE(ascending[i] + " with " + ascending[j]);
            const int order = i < j ? -1 : (i > j ? 1 : 0);
            const auto holds = [&](parser::CompareOp op) {
                return exec::CompareValues(type_val, values[i], values[j], op);
            };
            EXPECT_EQ(holds(parser::CompareOp::kEq), order == 0);
            EXPECT_EQ(holds(parser::CompareOp::kNeq), order != 0);
            EXPECT_EQ(holds(parser::CompareOp::kLt), order < 0);
            EXPECT_EQ(holds(parser::CompareOp::kLte), order <= 0);
            EXPECT_EQ(holds(parser::CompareOp::kGt), order > 0);
            EXPECT_EQ(holds(parser::CompareOp::kGte), order >= 0);
            EXPECT_EQ(Sign(std::memcmp(index_keys[i].data(), index_keys[j].data(),
                                       index_keys[i].size())),
                      order);
            auto a = exec::OrderKeyOf(type_val, values[i]);
            auto b = exec::OrderKeyOf(type_val, values[j]);
            ASSERT_TRUE(a.ok() && b.ok());
            EXPECT_EQ(Sign(a.value().Compare(b.value())), order);
            EXPECT_EQ(exec::EncodeGroupKey({values[i]}) == exec::EncodeGroupKey({values[j]}),
                      order == 0);
            const auto x = stats::MakeValueKey(values[i]);
            const auto y = stats::MakeValueKey(values[j]);
            ASSERT_TRUE(x.has_value() && y.has_value()) << "a value with no key is a row lost";
            EXPECT_EQ(*x == *y, order == 0);
        }
        // What a log holds of a group is read back as the kind it was.
        const auto kinds = exec::GroupKeyKinds(exec::EncodeGroupKey({values[i]}));
        ASSERT_TRUE(kinds.has_value());
        EXPECT_EQ(*kinds, std::vector<parser::ValueType>{values[i].type});
    }
}

// Every half's own edges: the sign bit of each, and a difference in one half
// alone.
const std::vector<std::string> kUuidsAscending = {
    "00000000-0000-0000-0000-000000000000", "00000000-0000-0000-0000-000000000001",
    "00000000-0000-0000-7fff-ffffffffffff", "00000000-0000-0000-8000-000000000000",
    "00000000-0000-0000-ffff-ffffffffffff", "00000000-0000-0001-0000-000000000000",
    "123e4567-e89b-12d3-a456-426614174000", "7fffffff-ffff-ffff-ffff-ffffffffffff",
    "80000000-0000-0000-0000-000000000000", "ffffffff-ffff-ffff-0000-000000000000",
    "ffffffff-ffff-ffff-ffff-ffffffffffff",
};

const std::string kA = "123e4567-e89b-12d3-a456-426614174000";
const std::string kB = "80000000-0000-4000-8000-00000000000b";
const std::string kC = "f0000000-0000-4000-8000-00000000000c";
const std::string kAUpper = "123E4567-E89B-12D3-A456-426614174000";

std::string Q(const std::string& text) { return "'" + text + "'"; }

// ---- Item 9: uuid -------------------------------------------------------

TEST(AddedTypesUuid, ItHasOneOrder) { ExpectOneOrder(catalog::kTypeValUuid, kUuidsAscending); }

TEST(AddedTypesUuid, ALiteralRoundTripsInLowerCaseAndItsBytesAreItsTexts) {
    for (const std::string& text : kUuidsAscending) {
        std::int64_t high = 0;
        std::int64_t low = 0;
        ASSERT_TRUE(exec::ParseUuidLiteral(text, high, low).ok()) << text;
        EXPECT_EQ(exec::FormatUuid(high, low), text);
    }
    // The stored cell, byte for byte.
    auto value = parser::AstValue{};
    value.type = parser::ValueType::kStr;
    value.str_val = "00112233-4455-6677-8899-AABBCCDDEEFF";
    const auto col = ColumnOf(catalog::kTypeValUuid);
    ASSERT_TRUE(exec::CoerceLiteralToColumn(col, value).ok());
    ASSERT_TRUE(exec::CoerceLiteralToColumn(col, value).ok()) << "a write hook coerces twice";
    std::array<std::byte, 17> key{};
    ASSERT_TRUE(exec::EncodeIndexKeyColumn(col, value, key).ok());
    for (int i = 0; i < 16; ++i) {
        EXPECT_EQ(std::to_integer<int>(key[static_cast<std::size_t>(i + 1)]), 0x11 * i);
    }

    Instance db;
    db.Ok("CREATE TABLE t (id int64, u uuid)");
    db.Ok("INSERT INTO t VALUES (1, " + Q(kAUpper) + ")");
    EXPECT_EQ(db.Run("SELECT u FROM t"), "u\\n" + kA);
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE u = " + Q(kA)), "id\\n1");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE u = " + Q(kAUpper)), "id\\n1");
}

TEST(AddedTypesUuid, TheGateRefusesEveryOtherSpellingAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, u uuid)");
    db.Ok("INSERT INTO t VALUES (1, " + Q(kA) + ")");
    for (const std::string& bad :
         {std::string(), std::string("123e4567e89b12d3a456426614174000"),
          "{" + kA + "}", "urn:uuid:" + kA, kA + "0", kA.substr(0, 35),
          std::string("123e4567-e89b-12d3-a456-42661417400g"),
          std::string("123e4567-e89b-12d3-a4564-26614174000"),
          std::string("123e4567 e89b-12d3-a456-426614174000"),
          std::string("-23e4567-e89b-12d3-a456-426614174000"), " " + kA.substr(1)}) {
        db.Refused("INSERT INTO t VALUES (2, " + Q(bad) + ")", "uuid", Q(bad));
        db.Refused("SELECT id FROM t WHERE u = " + Q(bad), "uuid", Q(bad));
        // A SET literal's refusal names its column and no byte, for every type.
        EXPECT_EQ(db.Run("UPDATE t SET u = " + Q(bad) + " WHERE id = 1")
                      .rfind("ERR column 'u': '" + bad + "' is not a valid uuid", 0),
                  0u);
        db.Refused("DELETE FROM t WHERE u = " + Q(bad), "uuid", Q(bad));
    }
    db.Refused("INSERT INTO t VALUES (2, 7)", "uuid", "7");
    db.Refused("SELECT id FROM t WHERE u = 7", "uuid", "7");
    EXPECT_EQ(db.Run("SELECT id, u FROM t"), "id,u\\n1," + kA);
}

TEST(AddedTypesUuid, ARangeAnOrderAndAnExtremeAgreeWithAndWithoutAnIndex) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, u uuid) BTREE");
    // Inserted against the order.
    for (std::size_t i = kUuidsAscending.size(); i-- > 0;) {
        db.Ok("INSERT INTO t VALUES (" + std::to_string(i + 1) + ", " + Q(kUuidsAscending[i]) +
              ")");
    }
    const std::vector<std::string> queries = {
        "SELECT id FROM t ORDER BY u",
        "SELECT id FROM t ORDER BY u DESC LIMIT 3",
        "SELECT id FROM t WHERE u > '7fffffff-ffff-ffff-ffff-ffffffffffff' ORDER BY id",
        "SELECT id FROM t WHERE u BETWEEN '00000000-0000-0000-8000-000000000000' AND " + Q(kA) +
            " ORDER BY id",
        "SELECT id FROM t WHERE u IN (" + Q(kA) + ", '00000000-0000-0000-0000-000000000001') "
            "ORDER BY id",
        "SELECT MIN(u), MAX(u), COUNT(u), COUNT(DISTINCT u) FROM t",
        "SELECT GREATEST(u, " + Q(kA) + ") FROM t WHERE id = 1",
    };
    const std::vector<std::string> want = {
        "id\\n1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n11",
        "id\\n11\\n10\\n9",
        "id\\n9\\n10\\n11",
        "id\\n4\\n5\\n6\\n7",
        "id\\n2\\n7",
        "min(u),max(u),count(u),count(distinct u)\\n" + kUuidsAscending.front() + "," +
            kUuidsAscending.back() + ",11,11",
    };
    std::vector<std::string> walked;
    for (const std::string& q : queries) walked.push_back(db.Run(q));
    for (std::size_t i = 0; i < want.size(); ++i) EXPECT_EQ(walked[i], want[i]) << queries[i];
    EXPECT_NE(walked.back().find(kA), std::string::npos) << walked.back();
    db.Ok("CREATE INDEX by_u ON t (u)");
    for (const std::string& q : {queries[1], "SELECT id FROM t WHERE u = " + Q(kA)}) {
        const std::string plan = db.Run("ANALYZE " + q);
        EXPECT_NE(plan.find("by_u"), std::string::npos) << q << " -> " << plan;
    }
    for (std::size_t i = 0; i < queries.size(); ++i) {
        EXPECT_EQ(db.Run(queries[i]), walked[i]) << queries[i];
    }
}

TEST(AddedTypesUuid, NothingConvertsUnaskedAndCastGoesThroughText) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, u uuid, s varchar(64), n int64)");
    db.Ok("INSERT INTO t VALUES (1, " + Q(kA) + ", " + Q(kAUpper) + ", 5)");
    for (const char* sql : {"SELECT id FROM t WHERE u = s", "SELECT id FROM t WHERE u = n"}) {
        EXPECT_NE(db.Run(sql).find("converts no type implicitly"), std::string::npos)
            << db.Run(sql);
    }
    // Each for its own reason, not for a statement that parses as nothing.
    const std::vector<std::pair<std::string, std::string>> refused = {
        {"SELECT id FROM t WHERE u LIKE '1%'",
         "LIKE takes a char or varchar column"},
        {"UPDATE t SET u = u + 1 WHERE id = 1",
         "integer literal cannot be used as uuid"},
        {"UPDATE t SET u = -u WHERE id = 1",
         "operator - cannot apply to uuid"},
        {"UPDATE t SET u = s WHERE id = 1",
         "the expression is varchar but column 'u' is uuid"},
        {"UPDATE t SET s = u WHERE id = 1",
         "the expression is uuid but column 's' is varchar"},
        {"UPDATE t SET s = UPPER(u) WHERE id = 1",
         "upper needs text but is given uuid"},
        {"UPDATE t SET s = u || 'x' WHERE id = 1",
         "string literal does not fit uuid"},
        {"UPDATE t SET n = CAST(u AS int64) WHERE id = 1",
         "CAST from uuid to int64 is not supported"},
        {"UPDATE t SET u = CAST(n AS uuid) WHERE id = 1",
         "CAST from int64 to uuid is not supported"},
        {"SELECT SUM(u) FROM t",
         "SUM requires a signed integer or decimal column"},
        {"SELECT AVG(u) FROM t",
         "AVG requires a decimal column"},
        {"INSERT INTO t SELECT 2, s, s, n FROM t",
         "column 2 is varchar but column 'u' is uuid"},
        {"CREATE TABLE k (id int64, u uuid(16))",
         "type 'uuid' takes no arguments"},
    };
    for (const auto& [sql, words] : refused) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
    db.Ok("UPDATE t SET u = CAST(s AS uuid), s = CAST(u AS varchar) WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT u, s FROM t"), "u,s\\n" + kA + "," + kA);
    db.Ok("UPDATE t SET s = 'not one' WHERE id = 1");
    const std::string bad = db.Run("UPDATE t SET u = CAST(s AS uuid) WHERE id = 1");
    EXPECT_NE(bad.find("not a valid uuid"), std::string::npos) << bad;
}

TEST(AddedTypesUuid, ARangeOverAnIndexReadsWhatAScanReads) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, u uuid) BTREE");
    db.Ok("CREATE INDEX by_u ON t (u)");
    for (int i = 0; i < 2000; i += 100) {
        std::string sql = "INSERT INTO t VALUES ";
        for (int k = i; k < i + 100; ++k) {
            // The first byte spreads over both signs of the high half.
            char text[37];
            std::snprintf(text, sizeof text, "%02x000000-0000-4000-8000-%012x", (k * 97) % 256, k);
            sql += (k == i ? "(" : ", (") + std::to_string(k + 1) + ", " + Q(text) + ")";
        }
        db.Ok(sql);
    }
    const std::string where =
        " FROM t WHERE u BETWEEN '7f000000-0000-0000-0000-000000000000' AND "
        "'80ffffff-ffff-ffff-ffff-ffffffffffff' ORDER BY id";
    const std::string by_index = db.Run("SELECT id" + where);
    const std::string plan = db.Run("ANALYZE SELECT id" + where);
    EXPECT_NE(plan.find("by_u"), std::string::npos) << plan;
    db.Ok("DROP INDEX by_u");
    EXPECT_EQ(db.Run("SELECT id" + where), by_index);
    std::string want = "id";
    for (int k = 0; k < 2000; ++k) {
        const int first = (k * 97) % 256;
        if (first == 0x7f || first == 0x80) want += "\\n" + std::to_string(k + 1);
    }
    EXPECT_EQ(by_index, want);
}

// Census §2.1: `MakeValueKey` with no arm gives every row no key, and a
// walked join returns no rows.
TEST(AddedTypesUuid, AJoinAnswersAlikeWalkedIndexedAndThroughACabin) {
    Instance db;
    db.Ok("CREATE TABLE a (id int64, u uuid)");
    db.Ok("CREATE TABLE b (id int64, u uuid)");
    db.Ok("INSERT INTO a VALUES (1, " + Q(kA) + "), (2, " + Q(kB) + "), (3, " + Q(kA) + ")");
    db.Ok("INSERT INTO b VALUES (10, " + Q(kAUpper) + "), (11, " + Q(kC) + "), (13, " +
          Q(kB) + ")");
    const std::string join =
        "SELECT a.id, b.id FROM a JOIN b ON a.u = b.u ORDER BY a.id, b.id";
    const std::string rows = "a.id,b.id\\n1,10\\n2,13\\n3,10";
    EXPECT_EQ(db.Run(join), rows);
    EXPECT_NE(db.Run("ANALYZE " + join).find("build on="), std::string::npos)
        << "the walked form is what this cell is for: " << db.Run("ANALYZE " + join);
    for (const std::string& q :
         {std::string("SELECT id FROM a WHERE u IN (SELECT u FROM b) ORDER BY id"),
          std::string("SELECT id FROM a WHERE EXISTS (SELECT b.id FROM b WHERE b.u = a.u) "
                      "ORDER BY id")}) {
        EXPECT_EQ(db.Run(q), "id\\n1\\n2\\n3") << q;
    }
    db.Ok("CREATE CABIN ON b(u)");
    EXPECT_EQ(db.Run(join), rows) << "recording";
    EXPECT_EQ(db.Run(join), rows) << "served";
    const std::string served = db.Run("ANALYZE " + join);
    EXPECT_NE(served.find("cabin_hits=3"), std::string::npos) << served;
    db.Ok("INSERT INTO b VALUES (14, " + Q(kA) + ")");
    EXPECT_EQ(db.Run(join), "a.id,b.id\\n1,10\\n1,14\\n2,13\\n3,10\\n3,14") << "witnessed";
    db.Ok("UPDATE b SET u = " + Q(kAUpper) + " WHERE id = 11");
    db.Ok("UPDATE b SET u = " + Q(kC) + " WHERE id = 10");
    const std::string moved = "a.id,b.id\\n1,11\\n1,14\\n2,13\\n3,11\\n3,14";
    EXPECT_EQ(db.Run(join), moved) << "witnessed an update";
    db.Ok("DROP CABIN ON b(u)");
    EXPECT_EQ(db.Run(join), moved) << "walked again";
    db.Ok("CREATE INDEX by_u ON b (u)");
    EXPECT_EQ(db.Run(join), moved) << "indexed";
    const std::string indexed = db.Run("ANALYZE " + join);
    EXPECT_NE(indexed.find("by_u"), std::string::npos) << indexed;
}

// Census §2.1: `EncodeGroupKey` with no arm makes the column one group, and
// a key made of the text splits one value in two.
TEST(AddedTypesUuid, AnAssertionGroupsByTheValueOnEveryPath) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, u uuid)");
    db.Ok("INSERT INTO t VALUES (1, " + Q(kA) + ")");
    db.Ok("CREATE ASSERTION two ON t GROUP BY (u) CHECK COUNT(*) <= 2");
    db.Ok("INSERT INTO t VALUES (2, " + Q(kAUpper) + ")");
    const std::string third = db.Run("INSERT INTO t VALUES (3, " + Q(kA) + ")");
    EXPECT_NE(third.find("ASSERTION_VIOLATION"), std::string::npos) << third;
    db.Ok("INSERT INTO t VALUES (4, " + Q(kB) + "), (5, " + Q(kB) + ")");
    const std::string moved = db.Run("UPDATE t SET u = " + Q(kB) + " WHERE id = 1");
    EXPECT_NE(moved.find("ASSERTION_VIOLATION"), std::string::npos) << moved;
    db.Ok("DELETE FROM t WHERE id = 5");
    db.Ok("UPDATE t SET u = " + Q(kB) + " WHERE id = 1");
    db.Ok("INSERT INTO t VALUES (6, " + Q(kA) + ")");
    EXPECT_EQ(db.Run("SELECT u, COUNT(*) FROM t GROUP BY u ORDER BY u"),
              "u,count(*)\\n" + kA + ",2\\n" + kB + ",2");
}

TEST(AddedTypesUuid, GroupingDistinctAndTheSetOperationsKeyOnTheValue) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, u uuid NULL)");
    db.Ok("INSERT INTO t VALUES (1, " + Q(kB) + "), (2, " + Q(kA) + "), (3, " + Q(kAUpper) +
          "), (4, NULL), (5, NULL)");
    EXPECT_EQ(db.Run("SELECT u, COUNT(*) FROM t GROUP BY u"),
              "u,count(*)\\n" + kB + ",1\\n" + kA + ",2\\nNULL,2");
    EXPECT_EQ(db.Run("SELECT MIN(u) FROM t GROUP BY id HAVING MIN(u) = " + Q(kB)),
              "min(u)\\n" + kB);
    EXPECT_EQ(db.Run("SELECT DISTINCT u FROM t ORDER BY u"), "u\\n" + kA + "\\n" + kB + "\\nNULL");
    EXPECT_EQ(db.Run("SELECT u FROM t WHERE id < 3 INTERSECT SELECT u FROM t WHERE id = 3"),
              "u\\n" + kA);
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE u IS NULL"), "id\\n4\\n5");
}

TEST(AddedTypesUuid, ItIsAPrimaryKeyOverAHiddenKeystone) {
    Instance db;
    for (const char* form : {"BTREE", "HEAP"}) {
        SCOPED_TRACE(form);
        db.Ok(std::string("CREATE TABLE p (u uuid PRIMARY KEY, v int64) ") + form);
        db.Ok("INSERT INTO p VALUES (" + Q(kB) + ", 2), (" + Q(kA) + ", 1), (" + Q(kC) + ", 3)");
        const std::string again = db.Run("INSERT INTO p VALUES (" + Q(kAUpper) + ", 9)");
        EXPECT_EQ(again.rfind("ERR", 0), 0u) << again;
        EXPECT_EQ(db.Run("SELECT v FROM p WHERE u = " + Q(kAUpper)), "v\\n1");
        db.Ok("INSERT INTO p VALUES (" + Q(kA) +
              ", 9) ON CONFLICT (u) DO UPDATE SET v = p.v + excluded.v");
        db.Ok("DELETE FROM p WHERE u = " + Q(kB));
        db.Ok("INSERT INTO p VALUES (" + Q(kB) + ", 20)");
        EXPECT_EQ(db.Run("SELECT u, v FROM p ORDER BY u"),
                  "u,v\\n" + kA + ",10\\n" + kB + ",20\\n" + kC + ",3");
        db.Ok("DROP TABLE p");
    }
}

TEST(AddedTypesUuid, APredicateCabinReadsItsLiteralBack) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, u uuid, v int64)");
    db.Ok("INSERT INTO t VALUES (1, " + Q(kA) + ", 1)");
    db.Ok("INSERT INTO t VALUES (2, " + Q(kB) + ", 1)");
    db.Ok("INSERT INTO t VALUES (3, " + Q(kA) + ", 2)");
    db.Ok("CREATE CABIN ON t (u = " + Q(kAUpper) + ")");
    const std::string read = "SELECT id FROM t WHERE u = " + Q(kA);
    EXPECT_EQ(db.Run(read), "id\\n1\\n3");
    EXPECT_EQ(db.Run(read), "id\\n1\\n3");
    const std::string served = db.Run("ANALYZE " + read);
    EXPECT_NE(served.find("cabin_hits=1"), std::string::npos) << served;
    const std::string shown = db.Run("SHOW CABINS");
    EXPECT_NE(shown.find(Q(kA)), std::string::npos) << shown;
    db.Remount();
    db.Ok("INSERT INTO t VALUES (4, " + Q(kA) + ", 2)");
    EXPECT_EQ(db.Run(read), "id\\n1\\n3\\n4");
    EXPECT_EQ(db.Run("SHOW CABINS").find("ERR"), std::string::npos) << db.Run("SHOW CABINS");
}

// A volume that exists has no `sys.types` row for the type, and a new one is
// given none: the name is the code's (census §3.2).
TEST(AddedTypesUuid, ItsNameNeedsNoRowOnTheVolumeAndSurvivesARemount) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, v int64) SPARE 1");
    db.Ok("INSERT INTO t VALUES (1, 5)");
    db.Ok("ALTER TABLE t ADD COLUMN u UUID NULL");
    db.Ok("UPDATE t SET u = " + Q(kA) + " WHERE id = 1");
    db.Remount();
    EXPECT_EQ(db.Run("SELECT u FROM t"), "u\\n" + kA);
    EXPECT_NE(db.Run("DESCRIBE t").find("uuid"), std::string::npos) << db.Run("DESCRIBE t");
    EXPECT_EQ(db.Run("SELECT type_val, len FROM sys.types WHERE name = 'uuid'"),
              "type_val,len\\n14,16");
    EXPECT_EQ(db.Run("SELECT name FROM sys.types WHERE type_val = 13"), "name\\ndecimal128");
    auto by_val = db.catalog().ResolveTypeByVal(catalog::kTypeValUuid);
    ASSERT_TRUE(by_val.ok());
    EXPECT_EQ(catalog::NameView(by_val.value().name), "uuid");
}

TEST(AddedTypesUuid, ItIsNoTupleKeyForeignKeyOrTransition) {
    Instance db;
    db.Ok("CREATE TABLE p (id int64 PRIMARY KEY, u uuid) BTREE");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {"CREATE TABLE k (u uuid, v int64) BTREE", "must be an integer type"},
        {"CREATE TABLE c (id int64, r uuid REFERENCES p)", "cannot hold a Keystone id"},
        {"CREATE TRANSITION s ON p(u) ON INSERT (" + Q(kA) + ") ON UPDATE (" + Q(kA) + " => " + Q(kB) +
             ")",
         "cannot be a state column"},
        {"CREATE ASSERTION s ON p GROUP BY (u) CHECK SUM(u) <= 1", "SUM column must be int64"},
    };
    for (const auto& [sql, words] : refused) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
}

// ---- Item 10: float64 ---------------------------------------------------

// The type's ends, both sides of zero and of the sign, the smallest normal
// and subnormal, neighbours one bit apart, and where integers stop being
// exact.
const std::vector<std::string> kFloatsAscending = {
    "-1.7976931348623157e+308", "-1e+16", "-2.5", "-1.0000000000000002", "-1", "-0.1",
    "-2.2250738585072014e-308", "-5e-324", "0", "5e-324", "2.225073858507201e-308",
    "2.2250738585072014e-308", "0.0001", "0.1", "0.30000000000000004", "1", "1.0000000000000002",
    "2.5", "9007199254740992", "9007199254740994", "1e+16", "1.7976931348623157e+308",
};

double DoubleOf(const std::string& text) {
    auto bits = exec::ParseFloat64Literal(text);
    EXPECT_TRUE(bits.ok()) << text << ": " << bits.status().message();
    return bits.ok() ? Float64Of(bits.value()) : 0.0;
}

TEST(AddedTypesFloat64, ItHasOneOrder) {
    ExpectOneOrder(catalog::kTypeValFloat, kFloatsAscending);
    for (std::size_t i = 1; i < kFloatsAscending.size(); ++i) {
        EXPECT_LT(DoubleOf(kFloatsAscending[i - 1]), DoubleOf(kFloatsAscending[i]))
            << "the sample is the doubles' own order";
    }
}

TEST(AddedTypesFloat64, EveryValueRendersAsATextThatReadsBackToIt) {
    for (const std::string& text : kFloatsAscending) {
        const std::int64_t bits = Float64Bits(DoubleOf(text));
        EXPECT_EQ(exec::FormatFloat64(bits), text);
    }
    std::mt19937_64 random(20261227);
    for (int i = 0; i < 20000; ++i) {
        const double v = std::bit_cast<double>(random());
        const auto bits = exec::AdmitFloat64(v);
        ASSERT_EQ(bits.ok(), std::isfinite(v));
        if (!bits.ok()) continue;
        for (const std::string& text :
             {exec::FormatFloat64(bits.value()), exec::FormatFloat64Bare(bits.value())}) {
            auto back = exec::ParseFloat64Literal(text);
            ASSERT_TRUE(back.ok()) << text;
            EXPECT_EQ(back.value(), bits.value()) << text;
        }
        const std::string bare = exec::FormatFloat64Bare(bits.value());
        EXPECT_EQ(bare.find('e'), std::string::npos) << bare;
        EXPECT_NE(bare.find('.'), std::string::npos) << bare;
    }
}

TEST(AddedTypesFloat64, ALiteralIsReadToTheNearestDoubleInEverySpelling) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, f float64)");
    const std::vector<std::pair<std::string, std::string>> written = {
        {"12.5", "12.5"},      {"'12.5'", "12.5"},    {"7", "7"},          {"-7", "-7"},
        {"'+.5'", "0.5"},      {"'5.'", "5"},         {"'1e-3'", "0.001"}, {"'1E+3'", "1000"},
        {"'-0'", "0"},         {"-0.0", "0"},         {"'-0e5'", "0"},     {"'0e999999'", "0"},
        {"0.1", "0.1"},        {"'1e16'", "1e+16"},   {"'0.00001'", "1e-05"},
        // Past an int64, and halfway between two doubles: to the even one.
        {"18446744073709551617", "1.8446744073709552e+19"},
        {"9007199254740993", "9007199254740992"},
        {"'9007199254740993.0000000000000000000000000000000000001'", "9007199254740994"},
        {"1000000000000000000000000000000000000000000.5", "1e+42"},
        {"'179769313486231580000000000000000000000e270'", "1.7976931348623157e+308"},
    };
    int id = 0;
    for (const auto& [literal, shown] : written) {
        const std::string row = std::to_string(++id);
        db.Ok("INSERT INTO t VALUES (" + row + ", " + literal + ")");
        EXPECT_EQ(db.Run("SELECT f FROM t WHERE id = " + row), "f\\n" + shown) << literal;
        // What compares is what stores, in a WHERE and in a SET.
        EXPECT_EQ(db.Run("SELECT f FROM t WHERE id = " + row + " AND f = " + literal),
                  "f\\n" + shown)
            << literal;
        db.Ok("UPDATE t SET f = 3 WHERE id = " + row);
        db.Ok("UPDATE t SET f = " + literal + " WHERE id = " + row);
        EXPECT_EQ(db.Run("SELECT f FROM t WHERE id = " + row), "f\\n" + shown) << literal;
    }
}

TEST(AddedTypesFloat64, TheGateRefusesWhatIsNoFiniteNumberAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, f float64)");
    db.Ok("INSERT INTO t VALUES (1, 0)");
    for (const std::string bad :
         {"", " ", "nan", "NaN", "inf", "-inf", "Infinity", "0x1p3", "1e", "1e+", "e5", ".", "-",
          "+-1", "-+1", "1.2.3", " 1", "1 ", "1,5", "1e5.0", "1f", "1e999", "-1e999", "1e-999"}) {
        db.Refused("INSERT INTO t VALUES (2, " + Q(bad) + ")", "float64", Q(bad));
        db.Refused("SELECT id FROM t WHERE f = " + Q(bad), "float64", Q(bad));
        const std::string set = db.Run("UPDATE t SET f = " + Q(bad) + " WHERE id = 1");
        EXPECT_EQ(set.rfind("ERR", 0), 0u) << bad << " -> " << set;
    }
    // An exponent is no part of a bare number (Q5).
    for (const char* sql : {"INSERT INTO t VALUES (2, 1e5)", "SELECT id FROM t WHERE f = 1.5e5",
                            "UPDATE t SET f = 1e5 WHERE id = 1"}) {
        EXPECT_EQ(db.Run(sql).rfind("ERR", 0), 0u) << sql;
    }
    EXPECT_EQ(db.Run("SELECT id, f FROM t"), "id,f\\n1,0");
    // The gate itself, asked with bits no literal can spell.
    for (const double v : {std::numeric_limits<double>::infinity(),
                           -std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::quiet_NaN()}) {
        parser::AstValue value;
        value.type = parser::ValueType::kFloat;
        value.int_val = Float64Bits(v);
        EXPECT_FALSE(exec::CoerceLiteralToColumn(ColumnOf(catalog::kTypeValFloat), value).ok());
    }
}

TEST(AddedTypesFloat64, ArithmeticIsTheDoublesAndNeverLeavesTheFinite) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, f float64, g float64 NULL, b bool)");
    db.Ok("INSERT INTO t VALUES (1, 0.1, 0.2, 0)");
    const auto set = [&](const std::string& to) {
        const std::string out = db.Run("UPDATE t SET f = " + to + " WHERE id = 1");
        const std::string got = out.rfind("ERR", 0) == 0 ? out : db.Run("SELECT f FROM t");
        db.Ok("UPDATE t SET f = 0.1, g = 0.2 WHERE id = 1");
        return got;
    };
    EXPECT_EQ(set("f + g"), "f\\n0.30000000000000004");
    EXPECT_EQ(set("f - g"), "f\\n-0.1");
    EXPECT_EQ(set("f * 3"), "f\\n0.30000000000000004") << "a literal takes the column's type";
    EXPECT_EQ(set("1 / f"), "f\\n10");
    EXPECT_EQ(set("1 / 4"), "f\\n0.25") << "typed by the column, not as integers";
    EXPECT_EQ(set("-f"), "f\\n-0.1");
    EXPECT_EQ(set("-(f - f)"), "f\\n0") << "no negative zero";
    EXPECT_EQ(set("f * '1e-3'"), "f\\n0.0001");
    EXPECT_EQ(set("GREATEST(f, g, 0.15)"), "f\\n0.2");
    EXPECT_EQ(set("CASE WHEN f < g THEN g ELSE f END"), "f\\n0.2");
    EXPECT_EQ(set("COALESCE(NULLIF(f, 0.1), 9)"), "f\\n9");
    EXPECT_NE(set("f * '1.7e308' * 1000").find("operator * is outside float64 (byte"),
              std::string::npos)
        << set("f * '1.7e308' * 1000");
    EXPECT_NE(set("f / 0").find("division by zero"), std::string::npos);
    EXPECT_NE(set("f / (g - g)").find("division by zero"), std::string::npos);
    EXPECT_NE(set("f % g").find("operator % cannot apply to float64 and float64"),
              std::string::npos);
    EXPECT_NE(set("ABS(f)").find("abs needs an integer or a decimal but is given float64"),
              std::string::npos);
    EXPECT_NE(set("ROUND(f, 2)").find("round needs an integer or a decimal"), std::string::npos);
    db.Ok("UPDATE t SET b = f <= g WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT b FROM t"), "b\\n1");
}

TEST(AddedTypesFloat64, NothingConvertsUnaskedAndCastRoundsOnce) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, f float64, n int64, u uint64, d decimal(10,2), "
          "w decimal(38,20), s varchar(64), c char(4), x uuid)");
    db.Ok("INSERT INTO t VALUES (1, 1.005, 5, 18446744073709551615, 0.1, 0.1, '2.5e-1', 'x', " +
          Q(kA) + ")");
    for (const char* other : {"n", "u", "d", "w", "s", "x"}) {
        const std::string where = db.Run(std::string("SELECT id FROM t WHERE f = ") + other);
        EXPECT_NE(where.find("converts no type implicitly"), std::string::npos) << where;
        const std::string sum = db.Run(std::string("UPDATE t SET f = f + ") + other);
        EXPECT_NE(sum.find("cannot apply to float64 and"), std::string::npos) << sum;
        const std::string into = db.Run(std::string("UPDATE t SET f = ") + other);
        EXPECT_NE(into.find("but column 'f' is float64"), std::string::npos) << into;
        const std::string from = db.Run(std::string("UPDATE t SET ") + other + " = f");
        EXPECT_NE(from.find("the expression is float64 but"), std::string::npos) << from;
        const std::string select = db.Run(std::string("INSERT INTO t (id, f) SELECT 2, ") + other +
                                          " FROM t");
        EXPECT_EQ(select.rfind("ERR", 0), 0u) << select;
    }
    const auto cast = [&](const std::string& to, const std::string& column) {
        const std::string out = db.Run("UPDATE t SET " + column + " = " + to + " WHERE id = 1");
        return out.rfind("ERR", 0) == 0 ? out : db.Run("SELECT " + column + " FROM t");
    };
    // From a float64: the value stored, rounded once, half away from zero.
    // 1.005 is stored as 1.00499999999999989...
    EXPECT_EQ(cast("CAST(f AS decimal(10,2))", "d"), "d\\n1.00");
    EXPECT_EQ(cast("CAST(f AS decimal(38,20))", "w"), "w\\n1.00499999999999989342");
    EXPECT_EQ(cast("CAST(f AS varchar)", "s"), "s\\n1.005");
    db.Ok("UPDATE t SET f = -2.5 WHERE id = 1");
    EXPECT_EQ(cast("CAST(f AS int64)", "n"), "n\\n-3");
    EXPECT_EQ(cast("f::decimal(10,2)", "d"), "d\\n-2.50");
    db.Ok("UPDATE t SET f = 0.125 WHERE id = 1");
    EXPECT_EQ(cast("CAST(f AS decimal(10,2))", "d"), "d\\n0.13") << "an exact half";
    db.Ok("UPDATE t SET f = 9223372036854774784 WHERE id = 1");
    EXPECT_EQ(cast("CAST(f AS int64)", "n"), "n\\n9223372036854774784") << "every digit";
    db.Ok("UPDATE t SET f = 9223372036854775807 WHERE id = 1");
    EXPECT_NE(cast("CAST(f AS int64)", "n").find("outside int64"), std::string::npos)
        << "it reads as 2^63";
    EXPECT_EQ(cast("CAST(f AS uint64)", "u"), "u\\n9223372036854775808");
    for (const char* big : {"'1.7976931348623157e308'", "'-1e39'"}) {
        db.Ok(std::string("UPDATE t SET f = ") + big + " WHERE id = 1");
        EXPECT_EQ(cast("CAST(f AS int64)", "n").rfind("ERR", 0), 0u) << big;
        EXPECT_EQ(cast("CAST(f AS decimal(38,20))", "w").rfind("ERR", 0), 0u) << big;
        EXPECT_NE(cast("CAST(f AS char(4))", "c").find("too long"), std::string::npos) << big;
    }
    db.Ok("UPDATE t SET f = '-5e-324' WHERE id = 1");
    EXPECT_EQ(cast("CAST(f AS decimal(38,20))", "w"), "w\\n0.00000000000000000000");
    // To one: what the source's digits read as.
    db.Ok("UPDATE t SET n = 9007199254740993, u = 18446744073709551615, d = 0.1, "
          "s = '2.5e-1' WHERE id = 1");
    EXPECT_EQ(cast("CAST(n AS float64)", "f"), "f\\n9007199254740992");
    EXPECT_EQ(cast("CAST(u AS float64)", "f"), "f\\n1.8446744073709552e+19");
    EXPECT_EQ(cast("CAST(d AS float64)", "f"), "f\\n0.1");
    EXPECT_EQ(cast("CAST(s AS float64)", "f"), "f\\n0.25");
    EXPECT_EQ(cast("CAST(0.1 AS float64) + CAST(1 AS float64)", "f"), "f\\n1.1");
    EXPECT_EQ(cast("CAST(CAST(f AS varchar) AS float64)", "f"), "f\\n1.1");
    db.Ok("UPDATE t SET s = 'nan' WHERE id = 1");
    EXPECT_NE(cast("CAST(s AS float64)", "f").find("'nan' is not a valid float64"),
              std::string::npos);
    for (const char* bad : {"CAST(CAST('2026-01-01' AS date) AS float64)", "CAST(x AS float64)",
                            "CAST(n = 1 AS float64)"}) {
        EXPECT_NE(cast(bad, "f").find("is not supported"), std::string::npos) << bad;
    }
    EXPECT_NE(cast("CAST(f AS date)", "s").find("is not supported"), std::string::npos);
}

TEST(AddedTypesFloat64, ASumThatWouldFollowThePlanIsRefusedAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, f float64, k int64)");
    db.Ok("INSERT INTO t VALUES (1, 1.5, 1), (2, '-1e300', 1), (3, 0.5, 2)");
    for (const std::string call : {"SUM(f)", "AVG(f)", "SUM(DISTINCT f)"}) {
        db.Refused("SELECT " + call + " FROM t", "over a float64 is not built", call);
        db.Refused("SELECT k, " + call + " FROM t GROUP BY k", "over a float64 is not built", call);
    }
    // Through the query layer, over an expression of one.
    for (const std::string call : {"SUM(f * 2)", "AVG(f * 2)", "SUM(CASE WHEN k = 1 THEN f END)"}) {
        db.Refused("SELECT " + call + " FROM t", "over a float64 is not built", call);
    }
    EXPECT_EQ(db.Run("SELECT SUM(CAST(f AS decimal(10,2))) FROM t WHERE k = 2"),
              "SUM(CAST(f AS decimal(10,2)))\\n0.50");
    EXPECT_EQ(db.Run("SELECT MIN(f), MAX(f), COUNT(f), COUNT(DISTINCT f) FROM t"),
              "min(f),max(f),count(f),count(distinct f)\\n-1e+300,1.5,3,3");
    EXPECT_EQ(db.Run("SELECT k, MAX(f) FROM t GROUP BY k ORDER BY k"),
              "k,max(f)\\n1,1.5\\n2,0.5");
}

TEST(AddedTypesFloat64, ARangeAnOrderAndAnExtremeAgreeWithAndWithoutAnIndex) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, f float64) BTREE");
    for (std::size_t i = kFloatsAscending.size(); i-- > 0;) {
        db.Ok("INSERT INTO t VALUES (" + std::to_string(i + 1) + ", " + Q(kFloatsAscending[i]) +
              ")");
    }
    const auto ids = [](std::size_t first, std::size_t last) {
        std::string out = "id";
        for (std::size_t i = first; i <= last; ++i) out += "\\n" + std::to_string(i);
        return out;
    };
    const std::vector<std::pair<std::string, std::string>> asked = {
        {"SELECT id FROM t ORDER BY f", ids(1, 22)},
        {"SELECT id FROM t ORDER BY f DESC LIMIT 3", "id\\n22\\n21\\n20"},
        {"SELECT id FROM t WHERE f > -0.1 AND f < 0.1 ORDER BY id", ids(7, 13)},
        {"SELECT id FROM t WHERE f BETWEEN '-5e-324' AND '5e-324' ORDER BY id", ids(8, 10)},
        {"SELECT id FROM t WHERE f <= -1 ORDER BY id", ids(1, 5)},
        {"SELECT id FROM t WHERE f = '-0'", "id\\n9"},
        {"SELECT id FROM t WHERE f IN (1, '1e16', 0.3) ORDER BY id", "id\\n16\\n21"},
        {"SELECT MIN(f), MAX(f) FROM t",
         "min(f),max(f)\\n" + kFloatsAscending.front() + "," + kFloatsAscending.back()},
    };
    for (const auto& [sql, want] : asked) EXPECT_EQ(db.Run(sql), want) << sql;
    db.Ok("CREATE INDEX by_f ON t (f)");
    for (const std::size_t k : {std::size_t{1}, std::size_t{5}}) {
        const std::string plan = db.Run("ANALYZE " + asked[k].first);
        EXPECT_NE(plan.find("by_f"), std::string::npos) << asked[k].first << " -> " << plan;
    }
    for (const auto& [sql, want] : asked) EXPECT_EQ(db.Run(sql), want) << sql << ", indexed";
}

TEST(AddedTypesFloat64, ARangeOverAnIndexReadsWhatAScanReads) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, f float64) BTREE");
    db.Ok("CREATE INDEX by_f ON t (f)");
    // Eighths from -125 to 125, scattered over the ids: exact, both signs.
    const auto eighths = [](int k) { return (k * 997) % 2001 - 1000; };
    for (int i = 0; i < 2000; i += 100) {
        std::string sql = "INSERT INTO t VALUES ";
        for (int k = i; k < i + 100; ++k) {
            sql += (k == i ? "(" : ", (") + std::to_string(k + 1) + ", " +
                   exec::FormatFloat64Bare(Float64Bits(eighths(k) / 8.0)) + ")";
        }
        db.Ok(sql);
    }
    const std::string sql = "SELECT id FROM t WHERE f BETWEEN -1.5 AND 2.25 ORDER BY id";
    std::string want = "id";
    for (int k = 0; k < 2000; ++k) {
        if (eighths(k) >= -12 && eighths(k) <= 18) want += "\\n" + std::to_string(k + 1);
    }
    EXPECT_EQ(db.Run(sql), want);
    const std::string plan = db.Run("ANALYZE " + sql);
    EXPECT_NE(plan.find("by_f"), std::string::npos) << plan;
    db.Ok("DROP INDEX by_f");
    EXPECT_EQ(db.Run(sql), want);
}

TEST(AddedTypesFloat64, AJoinAnswersAlikeWalkedIndexedAndThroughACabin) {
    Instance db;
    db.Ok("CREATE TABLE a (id int64, f float64)");
    db.Ok("CREATE TABLE b (id int64, f float64)");
    db.Ok("INSERT INTO a VALUES (1, 0.1), (2, '-0'), (3, '1e-1')");
    db.Ok("INSERT INTO b VALUES (10, '0.10'), (11, 7), (13, 0)");
    const std::string join = "SELECT a.id, b.id FROM a JOIN b ON a.f = b.f ORDER BY a.id, b.id";
    const std::string rows = "a.id,b.id\\n1,10\\n2,13\\n3,10";
    EXPECT_EQ(db.Run(join), rows);
    EXPECT_NE(db.Run("ANALYZE " + join).find("build on="), std::string::npos);
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE f IN (SELECT f FROM b) ORDER BY id"),
              "id\\n1\\n2\\n3");
    db.Ok("CREATE CABIN ON b(f)");
    EXPECT_EQ(db.Run(join), rows) << "recording";
    EXPECT_EQ(db.Run(join), rows) << "served";
    const std::string served = db.Run("ANALYZE " + join);
    EXPECT_NE(served.find("cabin_hits=3"), std::string::npos) << served;
    db.Ok("INSERT INTO b VALUES (14, -0.0)");
    db.Ok("UPDATE b SET f = f / 70 WHERE id = 11");
    const std::string moved = "a.id,b.id\\n1,10\\n1,11\\n2,13\\n2,14\\n3,10\\n3,11";
    EXPECT_EQ(db.Run(join), moved) << "witnessed, by the value and not its spelling";
    db.Ok("DROP CABIN ON b(f)");
    EXPECT_EQ(db.Run(join), moved) << "walked again";
    db.Ok("CREATE INDEX by_f ON b (f)");
    EXPECT_EQ(db.Run(join), moved) << "indexed";
    const std::string indexed = db.Run("ANALYZE " + join);
    EXPECT_NE(indexed.find("by_f"), std::string::npos) << indexed;
}

TEST(AddedTypesFloat64, EveryKindOfGroupIsTheValues) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, f float64 NULL)");
    db.Ok("INSERT INTO t VALUES (1, 0.5), (2, '-0'), (3, '5e-1'), (4, 0), (5, NULL)");
    EXPECT_EQ(db.Run("SELECT f, COUNT(*) FROM t GROUP BY f"),
              "f,count(*)\\n0.5,2\\n0,2\\nNULL,1");
    EXPECT_EQ(db.Run("SELECT DISTINCT f FROM t ORDER BY f"), "f\\n0\\n0.5\\nNULL");
    EXPECT_EQ(db.Run("SELECT f FROM t WHERE id < 3 INTERSECT SELECT f FROM t WHERE id = 3"),
              "f\\n0.5");
    db.Ok("CREATE TABLE g (id int64, f float64)");
    db.Ok("INSERT INTO g VALUES (1, 0.5)");
    db.Ok("CREATE ASSERTION two ON g GROUP BY (f) CHECK COUNT(*) <= 2");
    db.Ok("INSERT INTO g VALUES (2, '5e-1'), (3, 0), (4, '-0')");
    for (const char* full : {"0.5", "'50e-2'", "0", "-0.0"}) {
        const std::string out = db.Run(std::string("INSERT INTO g VALUES (9, ") + full + ")");
        EXPECT_NE(out.find("ASSERTION_VIOLATION"), std::string::npos) << full << " -> " << out;
    }
    const std::string moved = db.Run("UPDATE g SET f = f - f WHERE id = 1");
    EXPECT_NE(moved.find("ASSERTION_VIOLATION"), std::string::npos) << moved;
    db.Ok("DELETE FROM g WHERE id = 4");
    db.Ok("UPDATE g SET f = f - f WHERE id = 1");
}

TEST(AddedTypesFloat64, ItIsAPrimaryKeyOverAHiddenKeystoneAndNoTupleKey) {
    Instance db;
    for (const char* form : {"BTREE", "HEAP"}) {
        SCOPED_TRACE(form);
        db.Ok(std::string("CREATE TABLE p (f float64 PRIMARY KEY, v int64) ") + form);
        db.Ok("INSERT INTO p VALUES (0.5, 2), (-1, 1), (0, 3)");
        for (const char* again : {"'5e-1'", "-0.0"}) {
            const std::string out = db.Run(std::string("INSERT INTO p VALUES (") + again + ", 9)");
            EXPECT_EQ(out.rfind("ERR", 0), 0u) << again << " -> " << out;
        }
        EXPECT_EQ(db.Run("SELECT v FROM p WHERE f = '-0'"), "v\\n3");
        db.Ok("INSERT INTO p VALUES ('5e-1', 9) ON CONFLICT (f) DO UPDATE SET v = p.v + excluded.v");
        EXPECT_EQ(db.Run("SELECT f, v FROM p ORDER BY f"), "f,v\\n-1,1\\n0,3\\n0.5,11");
        db.Ok("DROP TABLE p");
    }
    db.Ok("CREATE TABLE p (id int64 PRIMARY KEY, f float64) BTREE");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {"CREATE TABLE k (f float64, v int64) BTREE", "must be an integer type"},
        {"CREATE TABLE c (id int64, r float64 REFERENCES p)", "cannot hold a Keystone id"},
        {"CREATE TRANSITION s ON p(f) ON INSERT (1) ON UPDATE (1 => 2)",
         "cannot be a state column"},
        {"CREATE ASSERTION s ON p GROUP BY (f) CHECK SUM(f) <= 1", "SUM column must be int64"},
        {"CREATE TABLE k (id int64, f float64(8))", "takes no arguments"},
    };
    for (const auto& [sql, words] : refused) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
}

TEST(AddedTypesFloat64, APredicateCabinReadsItsLiteralBack) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, f float64)");
    db.Ok("INSERT INTO t VALUES (1, '1e20')");
    db.Ok("INSERT INTO t VALUES (2, 1)");
    db.Ok("INSERT INTO t VALUES (3, '100000000000000000000')");
    db.Ok("CREATE CABIN ON t (f = '1e20')");
    const std::string read = "SELECT id FROM t WHERE f = 100000000000000000000.0";
    EXPECT_EQ(db.Run(read), "id\\n1\\n3");
    EXPECT_EQ(db.Run(read), "id\\n1\\n3");
    const std::string served = db.Run("ANALYZE " + read);
    EXPECT_NE(served.find("cabin_hits=1"), std::string::npos) << served;
    const std::string shown = db.Run("SHOW CABINS");
    EXPECT_NE(shown.find("'1e+20'"), std::string::npos) << shown;
    db.Remount();
    db.Ok("INSERT INTO t VALUES (4, '1e20')");
    EXPECT_EQ(db.Run(read), "id\\n1\\n3\\n4");
    EXPECT_EQ(db.Run("SHOW CABINS").find("ERR"), std::string::npos) << db.Run("SHOW CABINS");
    // A negative one: its stored bits read as a negative integer.
    db.Ok("INSERT INTO t VALUES (5, '-2.5e-3')");
    db.Ok("CREATE CABIN ON t (f = '-0.0025')");
    const std::string below = "SELECT id FROM t WHERE f = -0.0025";
    EXPECT_EQ(db.Run(below), "id\\n5");
    EXPECT_EQ(db.Run(below), "id\\n5");
    EXPECT_NE(db.Run("ANALYZE " + below).find("cabin_hits=1"), std::string::npos);
}

// `1/2` is 0 to the native fold and 0.5 beside a float64: no path may answer
// the first (types.md §2d).
TEST(AddedTypesFloat64, NoComparisonReadsArithmeticAsIntegers) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, f float64, b bool) BTREE");
    db.Ok("INSERT INTO t VALUES (1, 0.3, 0), (2, 0.7, 0)");
    db.Ok("CREATE TABLE l (id int64 PRIMARY KEY, k int64) BTREE");
    db.Ok("INSERT INTO l VALUES (1, 1), (2, 2)");
    for (const std::string where : {"f > 1/2", "f > (1/2)", "f BETWEEN 1/2 AND 1",
                                    "(f > 1/2 OR f > 3/2)", "NOT (f <= 1/2)"}) {
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE " + where), "id\\n2") << where;
    }
    // Pushed to a source's walk or kept above the join, one reading.
    EXPECT_EQ(db.Run("SELECT l.id FROM l JOIN t ON l.k = t.id WHERE t.f > 1/2"), "l.id\\n2");
    EXPECT_EQ(db.Run("SELECT l.id FROM l LEFT JOIN t ON l.k = t.id WHERE t.f > 1/2"), "l.id\\n2");
    EXPECT_EQ(db.Run("SELECT COUNT(*) FROM t WHERE f > 1/2"), "count(*)\\n1");
    for (const std::string write : {"DELETE FROM t WHERE f > 1/2", "UPDATE t SET b = 1 WHERE f > 1/2",
                                    "DELETE FROM t WHERE f BETWEEN 0 AND 3/2",
                                    "CREATE CABIN ON t (f = 1/2)"}) {
        db.Refused(write, "not with integer arithmetic", "/");
    }
    db.Ok("UPDATE t SET b = f > 1/2");
    EXPECT_EQ(db.Run("SELECT id, b FROM t ORDER BY id"), "id,b\\n1,0\\n2,1");
    db.Ok("UPDATE t SET f = CAST(1/4 AS float64) WHERE id = 1");
    db.Ok("UPDATE t SET f = CAST(-1.5 AS float64) WHERE id = 2");
    EXPECT_EQ(db.Run("SELECT f FROM t ORDER BY id"), "f\\n0\\n-1.5");
    // An integer column's arithmetic is as it was.
    EXPECT_EQ(db.Run("SELECT id FROM l WHERE k > 3/2"), "id\\n2");
}

// Every volume's own `sys.types` names type value 6 `float`, 4 bytes (census
// §3.2): the code's row stands in its place, and `float` is no spelling.
TEST(AddedTypesFloat64, ItsNameIsTheCodesOverTheVolumesOwnRow) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, v int64) SPARE 1");
    db.Ok("INSERT INTO t VALUES (1, 5)");
    db.Ok("ALTER TABLE t ADD COLUMN f FLOAT64 NULL");
    db.Ok("UPDATE t SET f = -1.5 WHERE id = 1");
    db.Remount();
    EXPECT_EQ(db.Run("SELECT f FROM t"), "f\\n-1.5");
    EXPECT_NE(db.Run("DESCRIBE t").find("float64"), std::string::npos) << db.Run("DESCRIBE t");
    EXPECT_EQ(db.Run("SELECT name, len FROM sys.types WHERE type_val = 6"), "name,len\\nfloat64,8");
    EXPECT_EQ(db.Run("SELECT name FROM sys.types WHERE name = 'float'"), "name");
    for (const std::string sql :
         {"CREATE TABLE k (id int64, f float)", "CREATE TABLE k (id int64, f FLOAT)",
          "ALTER TABLE t ADD COLUMN g float NULL", "UPDATE t SET f = CAST(v AS float)"}) {
        const std::string out = db.Run(sql);
        EXPECT_NE(out.find("'float' is not a type of this engine"), std::string::npos)
            << sql << " -> " << out;
    }
    for (const char* other : {"double", "real", "float8", "float32"}) {
        const std::string out = db.Run(std::string("CREATE TABLE k (id int64, f ") + other + ")");
        EXPECT_NE(out.find("unknown type"), std::string::npos) << out;
    }
}

}  // namespace
}  // namespace kds::server
