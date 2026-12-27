#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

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

// The types TYPE-AA-001 adds (docs/spec/types.md §2c), one test a spec item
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
    std::array<std::byte, 16> cell{};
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

}  // namespace
}  // namespace kds::server
