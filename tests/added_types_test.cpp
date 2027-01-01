#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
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
#include "kds/exec/functions.hpp"
#include "kds/exec/index_key.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/exec/type_literals.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/tagged_cell.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"

// The types TYPE-AA-001 adds (docs/spec/types.md §2c to §2f), one test a spec item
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
    storage::InMemoryPageStore& store() { return store_; }
    CommandDispatcher& dispatcher() { return *dispatcher_; }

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
            const int keyed = Sign(std::memcmp(index_keys[i].data(), index_keys[j].data(),
                                               index_keys[i].size()));
            // A prefix key may tie where the values do not, and never
            // contradicts them.
            if (keyed != 0 || !catalog::IsPrefixKeyedType(type_val)) EXPECT_EQ(keyed, order);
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
    // A btree's key is a number of its id's bits (KEY-AB-001-R4).
    const std::string btree = db.Run("CREATE TABLE p (u uuid PRIMARY KEY, v int64) BTREE");
    EXPECT_NE(btree.find("is uuid, which no such number holds"), std::string::npos) << btree;
    db.Ok("CREATE TABLE p (u uuid PRIMARY KEY, v int64) HEAP");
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
    // A btree's key is a number of its id's bits (KEY-AB-001-R4).
    const std::string btree = db.Run("CREATE TABLE p (f float64 PRIMARY KEY, v int64) BTREE");
    EXPECT_NE(btree.find("is float64, which no such number holds"), std::string::npos) << btree;
    db.Ok("CREATE TABLE p (f float64 PRIMARY KEY, v int64) HEAP");
    db.Ok("INSERT INTO p VALUES (0.5, 2), (-1, 1), (0, 3)");
    for (const char* again : {"'5e-1'", "-0.0"}) {
        const std::string out = db.Run(std::string("INSERT INTO p VALUES (") + again + ", 9)");
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << again << " -> " << out;
    }
    EXPECT_EQ(db.Run("SELECT v FROM p WHERE f = '-0'"), "v\\n3");
    db.Ok("INSERT INTO p VALUES ('5e-1', 9) ON CONFLICT (f) DO UPDATE SET v = p.v + excluded.v");
    EXPECT_EQ(db.Run("SELECT f, v FROM p ORDER BY f"), "f,v\\n-1,1\\n0,3\\n0.5,11");
    db.Ok("DROP TABLE p");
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


// ---- Item 11: interval, and a timestamp that moves ----------------------

parser::AstValue IntervalOf(const std::string& text) {
    parser::AstValue v;
    v.type = parser::ValueType::kStr;
    v.str_val = text;
    const Status s = exec::CoerceLiteralToColumn(ColumnOf(catalog::kTypeValInterval), v);
    EXPECT_TRUE(s.ok()) << text << ": " << s.message();
    return v;
}

TEST(AddedTypesInterval, EveryKeyAgreesThatTwoAreOneValueAndNoneOrdersThem) {
    // Distinct values: the fields' edges, both signs, and one number in each
    // field alone.
    const std::vector<std::string> distinct = {
        "0 seconds",       "1 second",          "-1 second",           "1 month",
        "-1 month",        "30 days",           "1 month 1 second",    "1 month -1 second",
        "-1 month 1 second", "2147483647 months", "-2147483648 months",
        "9223372036854.775807 seconds", "-9223372036854.775808 seconds"};
    std::vector<parser::AstValue> values;
    for (const std::string& text : distinct) values.push_back(IntervalOf(text));
    const std::uint32_t t = catalog::kTypeValInterval;
    for (std::size_t i = 0; i < values.size(); ++i) {
        for (std::size_t j = 0; j < values.size(); ++j) {
            SCOPED_TRACE(distinct[i] + " with " + distinct[j]);
            const bool same = i == j;
            EXPECT_EQ(exec::CompareValues(t, values[i], values[j], parser::CompareOp::kEq), same);
            EXPECT_EQ(exec::CompareValues(t, values[i], values[j], parser::CompareOp::kNeq), !same);
            for (const auto op : {parser::CompareOp::kLt, parser::CompareOp::kLte,
                                  parser::CompareOp::kGt, parser::CompareOp::kGte}) {
                EXPECT_FALSE(exec::CompareValues(t, values[i], values[j], op));
            }
            auto a = exec::OrderKeyOf(t, values[i]);
            auto b = exec::OrderKeyOf(t, values[j]);
            ASSERT_TRUE(a.ok() && b.ok());
            EXPECT_EQ(a.value().Compare(b.value()) == 0, same) << "the layer's groups";
            EXPECT_EQ(exec::EncodeGroupKey({values[i]}) == exec::EncodeGroupKey({values[j]}), same);
            const auto x = stats::MakeValueKey(values[i]);
            const auto y = stats::MakeValueKey(values[j]);
            ASSERT_TRUE(x.has_value() && y.has_value());
            EXPECT_EQ(*x == *y, same);
        }
        const auto kinds = exec::GroupKeyKinds(exec::EncodeGroupKey({values[i]}));
        ASSERT_TRUE(kinds.has_value());
        EXPECT_EQ(*kinds, std::vector<parser::ValueType>{parser::ValueType::kInterval});
        EXPECT_FALSE(exec::IndexKeyColumnWidth(ColumnOf(t)).ok());
    }
}

TEST(AddedTypesInterval, ALiteralReadsBackAsItIsShown) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v interval)");
    const std::vector<std::pair<std::string, std::string>> written = {
        {"1 day", "1 day"},
        {"24 hours", "1 day"},
        {"1 YEAR 2 Months", "1 year 2 months"},
        {"14 months", "1 year 2 months"},
        {"3 seconds 1 year", "1 year 3 seconds"},
        {"1 day   2 hours", "1 day 2 hours"},
        {"-1 day", "-1 day"},
        {"+90 minutes", "1 hour 30 minutes"},
        {"1 day -1 second", "23 hours 59 minutes 59 seconds"},
        {"1 month -1 day", "1 month -1 day"},
        {"0.5 seconds", "0.5 seconds"},
        {"-0.000001 second", "-0.000001 seconds"},
        {"1.50 seconds", "1.5 seconds"},
        {"0 days", "0 seconds"},
        {"-0 months", "0 seconds"},
        {"2147483647 months", "178956970 years 7 months"},
        {"-2147483648 months", "-178956970 years -8 months"},
        {"9223372036854.775807 seconds",
         "106751991 days 4 hours 54.775807 seconds"},
        {"-9223372036854.775808 seconds",
         "-106751991 days -4 hours -54.775808 seconds"},
    };
    int id = 0;
    for (const auto& [literal, shown] : written) {
        const std::string row = std::to_string(++id);
        db.Ok("INSERT INTO t VALUES (" + row + ", " + Q(literal) + ")");
        EXPECT_EQ(db.Run("SELECT v FROM t WHERE id = " + row), "v\\n" + shown) << literal;
        EXPECT_EQ(db.Run("SELECT v FROM t WHERE id = " + row + " AND v = " + Q(shown)),
                  "v\\n" + shown);
        db.Ok("UPDATE t SET v = '7 days' WHERE id = " + row);
        db.Ok("UPDATE t SET v = " + Q(shown) + " WHERE id = " + row);
        EXPECT_EQ(db.Run("SELECT v FROM t WHERE id = " + row), "v\\n" + shown) << literal;
    }
    std::mt19937_64 random(20261227);
    for (int i = 0; i < 20000; ++i) {
        const std::int64_t months = static_cast<std::int32_t>(random());
        const std::int64_t micros = static_cast<std::int64_t>(random()) >> (random() % 64);
        const std::string text = exec::FormatInterval(months, micros);
        std::int64_t m = 0, u = 0;
        ASSERT_TRUE(exec::ParseIntervalLiteral(text, m, u).ok()) << text;
        EXPECT_EQ(m, months) << text;
        EXPECT_EQ(u, micros) << text;
    }
}

TEST(AddedTypesInterval, TheGateRefusesEveryOtherSpellingAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v interval)");
    db.Ok("INSERT INTO t VALUES (1, '1 day')");
    for (const std::string bad :
         {"", " ", "1", "day", "1day", "1 dayss", "1 week", "1 days 2 days", "1 day 1 days",
          " 1 day", "1 day ", "1.5 days", "0.0 hours", "1. seconds", ".5 seconds",
          "1.1234567 seconds", "- 1 day", "--1 day", "1 day, 2 hours", "01:00:00", "P1D",
          "2147483648 months", "178956971 years", "9223372036854.775808 seconds",
          "99999999999999999999 days", "1\tday"}) {
        db.Refused("INSERT INTO t VALUES (2, " + Q(bad) + ")", Q(bad), Q(bad));
        db.Refused("SELECT id FROM t WHERE v = " + Q(bad), Q(bad), Q(bad));
        const std::string set = db.Run("UPDATE t SET v = " + Q(bad) + " WHERE id = 1");
        EXPECT_EQ(set.rfind("ERR", 0), 0u) << bad << " -> " << set;
    }
    db.Refused("INSERT INTO t VALUES (2, 5)", "written as a string", "5");
    db.Refused("SELECT id FROM t WHERE v = 5", "written as a string", "5");
    EXPECT_EQ(db.Run("SELECT id, v FROM t"), "id,v\\n1,1 day");
}

// `[quiet-wrong]` Q8: a comparison answers a bool and can refuse nothing, so
// each place that orders values refuses the type at its compile.
TEST(AddedTypesInterval, AnOrderIsRefusedByNameEverywhereOneIsUsed) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, v interval, w interval, b bool, k int64) BTREE");
    db.Ok("INSERT INTO t VALUES (1, '1 month', '30 days', 0, 1)");
    const std::string words = "an interval has none";
    for (const std::string op : {"<", "<=", ">", ">="}) {
        db.Refused("SELECT id FROM t WHERE v " + op + " '1 day'", words, "v " + op);
        db.Refused("SELECT id FROM t WHERE '1 day' " + op + " v", words, "v");
        db.Refused("SELECT id FROM t WHERE v " + op + " w", words, "v " + op);
        db.Refused("SELECT id FROM t WHERE v " + op + " CAST('1 day' AS interval)", words,
                   "v " + op);
        db.Refused("SELECT id FROM t WHERE k = 1 OR v " + op + " '1 day'", words, "v " + op);
        db.Refused("SELECT id FROM t WHERE v " + op + " (SELECT w FROM t WHERE id = 1)", words,
                   "v " + op);
        // The query layer's.
        db.Refused("SELECT id FROM t WHERE v + v " + op + " w", words, op + " w");
        db.Refused("DELETE FROM t WHERE v " + op + " '1 day'", words, "v " + op);
        db.Refused("UPDATE t SET k = 2 WHERE v " + op + " '1 day'", words, "v " + op);
        db.Refused("UPDATE t SET b = v " + op + " w", words, op + " w");
        db.Refused("CREATE CABIN ON t (v " + op + " '1 day')", words, "v " + op);
    }
    db.Refused("SELECT id FROM t WHERE v BETWEEN '1 day' AND '2 days'", words, "v BETWEEN");
    db.Refused("SELECT id FROM t ORDER BY v", words, "v");
    db.Refused("SELECT id FROM t ORDER BY id, v DESC LIMIT 1", words, "v DESC");
    db.Refused("SELECT v + v AS s FROM t ORDER BY s", words, "s");
    db.Refused("SELECT id FROM t ORDER BY v + v", words, "v + v");
    db.Refused("SELECT v FROM t UNION SELECT w FROM t ORDER BY v", words, "v");
    db.Refused("SELECT v FROM t UNION SELECT w FROM t ORDER BY 1", words, "1");
    for (const std::string call : {"MIN(v)", "MAX(v)"}) {
        db.Refused("SELECT " + call + " FROM t", words, call);
        db.Refused("SELECT k, " + call + " FROM t GROUP BY k", words, call);
    }
    db.Refused("SELECT MIN(v + v) FROM t", words, "MIN");
    for (const std::string call : {"SUM(v)", "AVG(v)", "SUM(v + v)"}) {
        EXPECT_EQ(db.Run("SELECT " + call + " FROM t").rfind("ERR", 0), 0u) << call;
    }
    db.Refused("UPDATE t SET v = GREATEST(v, w)", words, "GREATEST");
    db.Refused("UPDATE t SET v = LEAST(NULL, v)", words, "LEAST");
    db.Refused("UPDATE t SET v = LEAST('1 day', '2 days')", words, "LEAST");
    for (const std::string sql :
         {"CREATE INDEX by_v ON t (v)", "CREATE UNIQUE INDEX by_v ON t (k, v)",
          "CREATE TABLE p (v interval PRIMARY KEY, k int64) BTREE",
          "CREATE TABLE p (v interval PRIMARY KEY, k int64) HEAP",
          "CREATE TABLE p (a int32, v interval, PRIMARY KEY (a, v)) BTREE"}) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
    EXPECT_EQ(db.Run("SELECT id, v, w, b, k FROM t"), "id,v,w,b,k\\n1,1 month,30 days,0,1");
    // Covered, it is no key.
    db.Ok("CREATE INDEX by_k ON t (k) COVERING (v)");
    EXPECT_EQ(db.Run("SELECT v FROM t WHERE k = 1"), "v\\n1 month");
}

TEST(AddedTypesInterval, ATimestampMovesByTheCalendar) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, ts timestamp, d date, v interval)");
    db.Ok("INSERT INTO t VALUES (1, '2000-01-01 00:00:00', '2000-01-01', '0 seconds')");
    const auto moved = [&](const std::string& from, const std::string& how) {
        db.Ok("UPDATE t SET ts = " + Q(from));
        const std::string out = db.Run("UPDATE t SET ts = ts " + how);
        return out.rfind("ERR", 0) == 0 ? out : db.Run("SELECT ts FROM t").substr(4);
    };
    const auto by = [](const std::string& text) { return "CAST(" + Q(text) + " AS interval)"; };
    const std::vector<std::array<std::string, 3>> cases = {
        {"2026-01-31 10:00:00", "+ " + by("1 month"), "2026-02-28 10:00:00"},
        {"2028-01-31 10:00:00", "+ " + by("1 month"), "2028-02-29 10:00:00"},
        {"2100-01-31 00:00:00", "+ " + by("1 month"), "2100-02-28 00:00:00"},
        {"2028-02-29 00:00:00", "+ " + by("1 year"), "2029-02-28 00:00:00"},
        {"2028-02-29 00:00:00", "- " + by("4 years"), "2024-02-29 00:00:00"},
        {"2026-03-31 23:59:59.999999", "- " + by("1 month"), "2026-02-28 23:59:59.999999"},
        {"2026-01-15 00:00:00", "- " + by("1 month"), "2025-12-15 00:00:00"},
        {"2026-12-15 00:00:00", "+ " + by("1 month"), "2027-01-15 00:00:00"},
        {"2026-05-31 00:00:00", "+ " + by("-3 months"), "2026-02-28 00:00:00"},
        {"2026-05-31 00:00:00", "- " + by("-1 month"), "2026-06-30 00:00:00"},
        // The months first, then the time.
        {"2026-01-31 00:00:00", "+ " + by("1 month 1 day"), "2026-03-01 00:00:00"},
        {"2026-03-01 00:00:00", "- " + by("1 month 1 day"), "2026-01-31 00:00:00"},
        // Before the epoch, where a day is the floor.
        {"1960-03-31 00:00:00.5", "- " + by("1 month"), "1960-02-29 00:00:00.500000"},
        {"1970-01-01 00:00:00", "- " + by("0.000001 seconds"), "1969-12-31 23:59:59.999999"},
        {"2026-01-01 00:00:00", "+ " + by("36 hours"), "2026-01-02 12:00:00"},
        // One result is judged, not the step to it.
        {"2999-12-31 00:00:00", "+ " + by("1 month -40 days"), "2999-12-22 00:00:00"},
        {"2999-12-31 23:59:59.999999", "+ " + by("0 seconds"), "2999-12-31 23:59:59.999999"},
        {"1900-01-31 00:00:00", "- " + by("30 days"), "1900-01-01 00:00:00"},
    };
    for (const auto& [from, how, want] : cases) EXPECT_EQ(moved(from, how), want) << from << how;
    for (const auto& [from, how] : std::vector<std::pair<std::string, std::string>>{
             {"2999-12-31 23:59:59.999999", "+ " + by("0.000001 seconds")},
             {"1900-01-01 00:00:00", "- " + by("0.000001 seconds")},
             {"2026-01-01 00:00:00", "+ " + by("2147483647 months")},
             {"2026-01-01 00:00:00", "- " + by("-2147483648 months")},
             {"2026-01-01 00:00:00", "+ " + by("-2147483648 months")},
             {"2026-01-01 00:00:00", "- " + by("-9223372036854.775808 seconds")},
             {"2026-01-01 00:00:00", "+ " + by("9223372036854.775807 seconds")}}) {
        const std::string out = moved(from, how);
        EXPECT_NE(out.find("the timestamp is outside the supported range (byte 21)"),
                  std::string::npos)
            << from << how << " -> " << out;
    }

    // Every form, each to its type.
    db.Ok("UPDATE t SET ts = '2026-03-01 06:00:00', d = '2026-01-31', v = '1 month'");
    const auto as = [&](const std::string& column, const std::string& expr) {
        db.Ok("BEGIN");
        const std::string out = db.Run("UPDATE t SET " + column + " = " + expr);
        const std::string got =
            out.rfind("ERR", 0) == 0 ? out
                                     : db.Run("SELECT " + column + " FROM t").substr(column.size() + 2);
        db.Run("ROLLBACK");
        return got;
    };
    EXPECT_EQ(as("ts", "d + v"), "2026-02-28 00:00:00");
    EXPECT_EQ(as("ts", "d - v"), "2025-12-31 00:00:00");
    EXPECT_EQ(as("v", "ts - CAST('2026-01-31 00:00:00' AS timestamp)"), "29 days 6 hours");
    EXPECT_EQ(as("v", "CAST('2026-01-31 00:00:00' AS timestamp) - ts"), "-29 days -6 hours");
    EXPECT_EQ(as("v", "v + '1 day'"), "1 month 1 day") << "a literal beside one is one";
    EXPECT_EQ(as("v", "v - v"), "0 seconds");
    EXPECT_EQ(as("v", "-v - '1 day'"), "-1 month -1 day");
    EXPECT_EQ(as("v", "+v"), "1 month");
    EXPECT_EQ(as("v", "'1 day' + '2 days'").rfind("ERR", 0), 0u) << "two strings have no sum";
    EXPECT_EQ(as("ts", "ts + (v + '1 day')"), "2026-04-02 06:00:00");
    EXPECT_EQ(as("ts", "ts + v + v"), "2026-05-01 06:00:00");
    EXPECT_EQ(as("d", "CAST(d + v AS date)"), "2026-02-28");
    EXPECT_EQ(as("d", "d + 1"), "2026-02-01") << "days are still days";
    EXPECT_EQ(as("v", "CASE WHEN v = '1 month' THEN '2 days' ELSE v END"), "2 days");
    EXPECT_EQ(as("v", "COALESCE(NULLIF(v, '1 month'), '3 days')"), "3 days");
    db.Ok("UPDATE t SET v = '2147483647 months'");
    EXPECT_NE(as("v", "v + '1 month'").find("operator + is outside interval (byte"),
              std::string::npos)
        << as("v", "v + '1 month'");
    db.Ok("UPDATE t SET v = '-2147483648 months'");
    EXPECT_NE(as("v", "-v").find("operator - is outside interval (byte"), std::string::npos);

    db.Ok("CREATE TABLE n (id int64, ts timestamp NULL, v interval NULL)");
    db.Ok("INSERT INTO n VALUES (1, '2026-01-01 00:00:00', NULL), (2, NULL, '1 day')");
    db.Ok("UPDATE n SET ts = ts + v");
    EXPECT_EQ(db.Run("SELECT ts FROM n"), "ts\\nNULL\\nNULL");
    db.Ok("UPDATE n SET ts = CAST('2026-01-01 00:00:00' AS timestamp) + NULL");
    EXPECT_EQ(db.Run("SELECT ts FROM n"), "ts\\nNULL\\nNULL");
}

TEST(AddedTypesInterval, NothingConvertsUnaskedAndCastGoesThroughText) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v interval, ts timestamp, d date, s varchar(32), n int64, "
          "f float64)");
    db.Ok("INSERT INTO t VALUES (1, '1 month', '2026-01-01 00:00:00', '2026-01-01', '2 days', 3, "
          "1.5)");
    const auto refused = [&](const std::string& set, const std::string& words) {
        const std::string out = db.Run("UPDATE t SET " + set);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << set << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << set << " -> " << out;
        EXPECT_NE(out.find("(byte "), std::string::npos) << set << " -> " << out;
    };
    refused("ts = ts + 1", "operator + cannot apply to timestamp and integer literal");
    refused("ts = ts + n", "operator + cannot apply to timestamp and int64");
    refused("ts = ts * v", "operator * cannot apply to timestamp and interval");
    refused("ts = v + ts", "operator + cannot apply to interval and timestamp");
    refused("ts = ts + ts", "operator + cannot apply to timestamp and timestamp");
    refused("ts = ts + '1 day'", "write CAST('<text>' AS interval)");
    refused("v = ts - '2026-01-01 00:00:00'", "write CAST('<text>' AS interval)");
    refused("ts = ts + s", "operator + cannot apply to timestamp and varchar");
    refused("v = ts - d", "operator - cannot apply to timestamp and date");
    refused("v = d - ts", "operator - cannot apply to date and timestamp");
    refused("v = v * 2", "cannot");
    refused("v = v * n", "operator * cannot apply to interval and int64");
    refused("v = v / v", "operator / cannot apply to interval and interval");
    refused("d = d + v", "but column 'd' is date");
    refused("v = s", "but column 'v' is interval");
    refused("s = v", "but column 's' is varchar");
    refused("v = ABS(v)", "abs needs an integer or a decimal but is given interval");
    refused("n = CAST(v AS int64)", "CAST from interval to int64 is not supported");
    refused("v = CAST(n AS interval)", "CAST from int64 to interval is not supported");
    refused("v = CAST('1 fortnight' AS interval)", "'1 fortnight' is not a valid interval");
    refused("v = CAST(s AS interval(6))", "takes no arguments");
    for (const char* other : {"ts", "d", "s", "n", "f"}) {
        const std::string out = db.Run(std::string("SELECT id FROM t WHERE v = ") + other);
        EXPECT_NE(out.find("converts no type implicitly"), std::string::npos) << out;
    }
    db.Ok("UPDATE t SET v = CAST(s AS interval), s = CAST(v AS varchar)");
    EXPECT_EQ(db.Run("SELECT v, s FROM t"), "v,s\\n2 days,1 month");
    db.Ok("UPDATE t SET v = s::interval");
    EXPECT_EQ(db.Run("SELECT v FROM t"), "v\\n1 month");
}

TEST(AddedTypesInterval, AJoinAnswersAlikeWalkedAndThroughACabin) {
    Instance db;
    db.Ok("CREATE TABLE a (id int64, v interval)");
    db.Ok("CREATE TABLE b (id int64, v interval)");
    db.Ok("INSERT INTO a VALUES (1, '1 day'), (2, '1 month'), (3, '24 hours')");
    db.Ok("INSERT INTO b VALUES (10, '86400 seconds'), (11, '30 days'), (13, '1 month')");
    const std::string join = "SELECT a.id, b.id FROM a JOIN b ON a.v = b.v ORDER BY a.id, b.id";
    const std::string rows = "a.id,b.id\\n1,10\\n2,13\\n3,10";
    EXPECT_EQ(db.Run(join), rows);
    EXPECT_NE(db.Run("ANALYZE " + join).find("build on="), std::string::npos);
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v IN (SELECT v FROM b WHERE id > 10) ORDER BY id"),
              "id\\n2");
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v IN ('1 month', '2 days')"), "id\\n2");
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v != '1 day'"), "id\\n2");
    // The layer's hashed join.
    EXPECT_EQ(db.Run("SELECT a.id, b.id FROM a LEFT JOIN b ON a.v = b.v ORDER BY a.id, b.id"),
              rows);
    db.Ok("CREATE CABIN ON b(v)");
    EXPECT_EQ(db.Run(join), rows) << "recording";
    EXPECT_EQ(db.Run(join), rows) << "served";
    const std::string served = db.Run("ANALYZE " + join);
    EXPECT_NE(served.find("cabin_hits=3"), std::string::npos) << served;
    db.Ok("INSERT INTO b VALUES (14, '1440 minutes')");
    db.Ok("UPDATE b SET v = v - '29 days' WHERE id = 11");
    const std::string moved = "a.id,b.id\\n1,10\\n1,11\\n1,14\\n2,13\\n3,10\\n3,11\\n3,14";
    EXPECT_EQ(db.Run(join), moved) << "witnessed, by the value and not its spelling";
    db.Ok("DROP CABIN ON b(v)");
    EXPECT_EQ(db.Run(join), moved) << "walked again";
}

TEST(AddedTypesInterval, EveryKindOfGroupIsTheValues) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v interval NULL)");
    db.Ok("INSERT INTO t VALUES (1, '1 day'), (2, '1 month'), (3, '24 hours'), (4, '30 days'), "
          "(5, NULL)");
    EXPECT_EQ(db.Run("SELECT v, COUNT(*) FROM t GROUP BY v"),
              "v,count(*)\\n1 day,2\\n1 month,1\\n30 days,1\\nNULL,1");
    EXPECT_EQ(db.Run("SELECT v + v AS s, COUNT(*) AS n FROM t GROUP BY v + v HAVING COUNT(*) = 2"),
              "s,n\\n2 days,2");
    EXPECT_EQ(db.Run("SELECT DISTINCT v FROM t"), "v\\n1 day\\n1 month\\n30 days\\nNULL");
    EXPECT_EQ(db.Run("SELECT COUNT(DISTINCT v) FROM t"), "count(distinct v)\\n3");
    EXPECT_EQ(db.Run("SELECT v FROM t WHERE id < 3 INTERSECT SELECT v FROM t WHERE id > 2"),
              "v\\n1 day");
    db.Ok("CREATE TABLE g (id int64, v interval)");
    db.Ok("INSERT INTO g VALUES (1, '1 day')");
    db.Ok("CREATE ASSERTION two ON g GROUP BY (v) CHECK COUNT(*) <= 2");
    db.Ok("INSERT INTO g VALUES (2, '24 hours'), (3, '1 month'), (4, '30 days')");
    const std::string full = db.Run("INSERT INTO g VALUES (9, '86400 seconds')");
    EXPECT_NE(full.find("ASSERTION_VIOLATION"), std::string::npos) << full;
    const std::string moved = db.Run("UPDATE g SET v = v - '29 days' WHERE id = 4");
    EXPECT_NE(moved.find("ASSERTION_VIOLATION"), std::string::npos) << moved;
    db.Ok("DELETE FROM g WHERE id = 2");
    db.Ok("UPDATE g SET v = v - '29 days' WHERE id = 4");
}

TEST(AddedTypesInterval, ItSurvivesARemountAndIsNoTupleKeyForeignKeyOrTransition) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, k int64) SPARE 1");
    db.Ok("INSERT INTO t VALUES (1, 5)");
    db.Ok("ALTER TABLE t ADD COLUMN v INTERVAL NULL");
    EXPECT_EQ(db.Run("SELECT v FROM t"), "v\\nNULL");
    db.Ok("UPDATE t SET v = '1 month -1.5 seconds' WHERE id = 1");
    db.Ok("CREATE CABIN ON t (v = '1 month -1.5 seconds')");
    db.Remount();
    const std::string read = "SELECT id FROM t WHERE v = '-1.5 seconds 1 month'";
    EXPECT_EQ(db.Run(read), "id\\n1");
    EXPECT_EQ(db.Run(read), "id\\n1");
    EXPECT_NE(db.Run("ANALYZE " + read).find("cabin_hits=1"), std::string::npos);
    EXPECT_NE(db.Run("SHOW CABINS").find("'1 month -1.5 seconds'"), std::string::npos)
        << db.Run("SHOW CABINS");
    EXPECT_NE(db.Run("DESCRIBE t").find("interval"), std::string::npos);
    EXPECT_EQ(db.Run("SELECT name, len FROM sys.types WHERE type_val = 15"),
              "name,len\\ninterval,16");
    db.Ok("CREATE TABLE p (id int64 PRIMARY KEY, v interval) BTREE");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {"CREATE TABLE k (v interval, n int64) BTREE", "must be an integer type"},
        {"CREATE TABLE c (id int64, r interval REFERENCES p)", "cannot hold a Keystone id"},
        {"CREATE TRANSITION s ON p(v) ON INSERT (1) ON UPDATE (1 => 2)",
         "cannot be a state column"},
        {"CREATE ASSERTION s ON p GROUP BY (v) CHECK SUM(v) <= 1", "SUM column must be int64"},
        {"CREATE TABLE k (id int64, v interval(6))", "takes no arguments"},
    };
    for (const auto& [sql, words] : refused) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
}

// ---- Q9: time arithmetic in a WHERE is the literal it folds to ----------

constexpr std::int64_t kMicrosADay = 86'400LL * 1'000'000;
constexpr std::int64_t kNoon = 20'454 * kMicrosADay + kMicrosADay / 2;  // 2026-01-01 12:00

TEST(AddedTypesInterval, TimeArithmeticInAWhereIsABoundAndNotAFilter) {
    const exec::ScopedStatementClockForTest clock(kNoon);
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, ts timestamp, d date, v interval, n int64) BTREE");
    for (int i = 0; i < 40; ++i) {
        const std::string ts = exec::FormatTimestamp(kNoon - i * kMicrosADay / 4);
        db.Ok("INSERT INTO t VALUES (" + std::to_string(i + 1) + ", " + Q(ts) + ", " +
              Q(ts.substr(0, 10)) + ", '1 day', 1)");
    }
    db.Ok("CREATE INDEX by_ts ON t (ts)");
    db.Ok("CREATE INDEX by_d ON t (d)");
    // Each folded form beside the literal it is, which the plan reads alike.
    const std::string day = "CAST('1 day' AS interval)";
    const std::vector<std::array<std::string, 3>> forms = {
        {"ts >= NOW() - " + day, "ts >= '2025-12-31 12:00:00'", "by_ts"},
        {"ts > now() - '1 day'::interval", "ts > '2025-12-31 12:00:00'", "by_ts"},
        {"ts = NOW() - CAST('6 hours' AS interval)", "ts = '2026-01-01 06:00:00'", "by_ts"},
        {"ts <= NOW() - " + day + " - " + day, "ts <= '2025-12-30 12:00:00'", "by_ts"},
        {"ts >= NOW() - (" + day + " + " + day + ")", "ts >= '2025-12-30 12:00:00'", "by_ts"},
        {"ts >= NOW() + -" + day, "ts >= '2025-12-31 12:00:00'", "by_ts"},
        {"ts < CAST('2025-12-25 00:00:00' AS timestamp) + " + day, "ts < '2025-12-26 00:00:00'",
         "by_ts"},
        {"ts >= CAST('2025-12-31' AS date) - " + day, "ts >= '2025-12-30 00:00:00'", "by_ts"},
        {"d = CAST(NOW() AS date)", "d = '2026-01-01'", "by_d"},
        {"d >= CAST(NOW() AS date) - 2", "d >= '2025-12-30'", "by_d"},
        {"d = NOW()::date", "d = '2026-01-01'", "by_d"},
    };
    for (const auto& [folded, literal, index] : forms) {
        const std::string want = db.Run("SELECT id FROM t WHERE " + literal + " ORDER BY id");
        ASSERT_NE(want, "id") << literal;
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE " + folded + " ORDER BY id"), want) << folded;
        // The plan is the literal's to the letter: the step, its bound and its
        // filter, whatever the cost model picks for it.
        const auto steps = [&](const std::string& where) {
            const std::string plan = db.Run("ANALYZE SELECT id FROM t WHERE " + where);
            return plan.substr(std::min(plan.find("\\nstep 0"), plan.size()));
        };
        EXPECT_EQ(steps(folded), steps(literal)) << folded;
        EXPECT_NE(steps(folded), "") << folded;
        if (folded.find(" = ") != std::string::npos) {
            EXPECT_NE(steps(folded).find(index), std::string::npos) << steps(folded);
        }
        // The layer reads the same rows, and a view's body does.
        EXPECT_EQ(db.Run("SELECT id + 0 AS id FROM t WHERE " + folded + " ORDER BY 1"), want)
            << folded;
        db.Ok("CREATE VIEW seen AS SELECT id, ts FROM t WHERE " + folded);
        EXPECT_EQ(db.Run("SELECT id FROM seen ORDER BY id"), want) << folded;
        db.Ok("DROP VIEW seen");
        // Under a boolean conjunct, and beside a call.
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE NOT (NOT (" + folded + ")) ORDER BY id"), want);
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE id IN (SELECT id FROM t WHERE " + folded +
                         ") ORDER BY id"),
                  want);
        // An UPDATE and a DELETE, which no layer stands behind.
        db.Ok("UPDATE t SET n = 2 WHERE " + folded);
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE n = 2 ORDER BY id"), want) << folded;
        db.Ok("UPDATE t SET n = 1");
        db.Ok("BEGIN");
        db.Ok("DELETE FROM t WHERE " + folded);
        EXPECT_EQ(db.Run("SELECT COUNT(*) FROM t WHERE " + literal), "count(*)\\n0") << folded;
        db.Ok("ROLLBACK");
    }
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE DATE(ts) = CAST(NOW() - " + day +
                     " AS date) ORDER BY id"),
              db.Run("SELECT id FROM t WHERE DATE(ts) = '2025-12-31' ORDER BY id"));
    EXPECT_EQ(db.Run("SELECT COUNT(*) FROM t WHERE v = CAST('24 hours' AS interval)"),
              "count(*)\\n40");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE ts >= NOW() - CAST(NULL AS interval)"), "id");
    // A long chain is read in one pass: 200 terms, 200 minutes.
    std::string chain = "NOW()";
    for (int i = 0; i < 200; ++i) chain += " - CAST('1 minute' AS interval)";
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE ts >= " + chain + " ORDER BY id"),
              db.Run("SELECT id FROM t WHERE ts >= '2026-01-01 08:40:00' ORDER BY id"));
    // A fold out of range is refused with no row met; the layer meets one or none.
    EXPECT_NE(db.Run("DELETE FROM t WHERE id = 99 AND ts >= NOW() + CAST('9000 years' AS interval)")
                  .find("outside the supported range"),
              std::string::npos);
    // `NOW()` alone and a BETWEEN answer as they did.
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE ts >= NOW()"), "id\\n1");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE ts BETWEEN NOW() - " + day + " AND NOW() ORDER BY id"),
              "id\\n1\\n2\\n3\\n4\\n5");
}

TEST(AddedTypesInterval, TimeArithmeticThatCannotBeFoldedIsRefusedOrTheLayers) {
    const exec::ScopedStatementClockForTest clock(kNoon);
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, ts timestamp, d date, v interval, n int64) BTREE");
    db.Ok("INSERT INTO t VALUES (1, '2026-01-01 00:00:00', '2026-01-01', '1 day', 5)");
    // One that reads a column is the layer's, and an UPDATE's no form.
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE ts >= NOW() - v"), "id\\n1");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE ts = CAST(d AS timestamp)"), "id\\n1");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE n = CAST('5' AS int64)"), "id\\n1");
    for (const std::string where : {"ts >= NOW() - v", "ts = CAST(d AS timestamp)",
                                    "n = CAST('5' AS int64)", "ts >= NOW() * 2"}) {
        const std::string out = db.Run("DELETE FROM t WHERE " + where);
        EXPECT_NE(out.find("NOT_IMPLEMENTED"), std::string::npos) << where << " -> " << out;
    }
    const std::string past = "ts >= NOW() + CAST('9000 years' AS interval)";
    const std::string text = "ts >= NOW() - '1 day'";
    const std::string kind = "d >= NOW() - CAST('1 day' AS interval)";
    for (const std::string verb : {"SELECT id FROM t WHERE ", "DELETE FROM t WHERE "}) {
        db.Refused(verb + past, "outside the supported range", "+");
        db.Refused(verb + text, "write CAST('<text>' AS interval)", "- '");
        db.Refused(verb + kind, "with an expression of type timestamp", "NOW()");
    }
    db.Refused("CREATE CABIN ON t (ts >= NOW() - CAST('1 day' AS interval))", "is not one",
               "NOW()");
    db.Refused("SELECT * FROM sys.tables WHERE oid >= NOW() - CAST('1 day' AS interval)",
               "over a catalog view", "NOW()");
    EXPECT_EQ(db.Run("SELECT COUNT(*) FROM t"), "count(*)\\n1");
}

// ---- Item 12: bytea -----------------------------------------------------

std::string Repeat(const std::string& pair, std::size_t times) {
    std::string out;
    for (std::size_t i = 0; i < times; ++i) out += pair;
    return out;
}

// The empty value, a prefix before what it begins, a NUL and a high byte,
// and values that differ past an index key's 32 bytes and past a cell.
const std::string kLong = Repeat("61", 40);
const std::vector<std::string> kBytesAscending = {
    "",         "00",         "0000",       "0001",         "27",
    "61",       "6100",       "6161",       kLong,          kLong + "00",
    kLong + "7f", kLong + "80", "7fff",     "80",           "ff",
    "ffff",
};

TEST(AddedTypesBytea, ItHasOneOrder) { ExpectOneOrder(catalog::kTypeValBytea, kBytesAscending); }

TEST(AddedTypesBytea, EveryByteRoundTripsInTheCellAndInASpill) {
    std::string every;
    for (int b = 0; b < 256; ++b) {
        char pair[3];
        std::snprintf(pair, sizeof pair, "%02x", b);
        every += pair;
    }
    auto parsed = exec::ParseBytesLiteral(every);
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().size(), 256u);
    for (int b = 0; b < 256; ++b) {
        EXPECT_EQ(static_cast<unsigned char>(parsed.value()[static_cast<std::size_t>(b)]), b);
    }
    EXPECT_EQ(exec::FormatBytes(parsed.value()), every);

    Instance db;
    // `w` holds 61 bytes in its cell; `b` is of the instance's width.
    db.Ok("CREATE TABLE t (id int64, b bytea, w bytea(64))");
    const std::string one_page = Repeat("fe", 8144);
    const std::vector<std::string> values = {
        "", "00", every, Repeat("00", 61), Repeat("ab", 62), one_page};
    for (std::size_t i = 0; i < values.size(); ++i) {
        const std::string id = std::to_string(i + 1);
        db.Ok("INSERT INTO t VALUES (" + id + ", " + Q(values[i]) + ", " + Q(values[i]) + ")");
        EXPECT_EQ(db.Run("SELECT b, w, LENGTH(b) FROM t WHERE id = " + id),
                  "b,w,LENGTH(b)\\n" + values[i] + "," + values[i] + "," +
                      std::to_string(values[i].size() / 2));
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE w = " + Q(values[i])), "id\\n" + id);
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE b = w AND id = " + id), "id\\n" + id);
    }
    // Across the cell's edge and back, and a carried spill under another
    // column's UPDATE.
    db.Ok("UPDATE t SET w = " + Q(every) + " WHERE id = 2");
    db.Ok("UPDATE t SET b = '27' WHERE id = 2");
    EXPECT_EQ(db.Run("SELECT b, w FROM t WHERE id = 2"), "b,w\\n27," + every);
    db.Ok("UPDATE t SET w = 'AB' WHERE id = 2");
    EXPECT_EQ(db.Run("SELECT b, w FROM t WHERE id = 2"), "b,w\\n27,ab");
    // Past one page: `long_value_test.cpp`.
}

TEST(AddedTypesBytea, TheGateRefusesEveryOtherSpellingAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, b bytea)");
    db.Ok("INSERT INTO t VALUES (1, '00ff')");
    const std::vector<std::pair<std::string, std::string>> bad = {
        {"0", "this one has 1 character(s)"},  {"00f", "this one has 3 character(s)"},
        {"0g", "character 2 of this one"},     {"g0", "character 1 of this one"},
        {"\\x00", "character 1 of this one"}, {"0x00", "character 2 of this one"},
        {"00 ff ", "character 3 of this one"}, {"00-ff-", "character 3 of this one"},
        {"zzzz", "character 1 of this one"},
    };
    for (const auto& [text, words] : bad) {
        db.Refused("INSERT INTO t VALUES (2, " + Q(text) + ")", words, Q(text));
        db.Refused("SELECT id FROM t WHERE b = " + Q(text), words, Q(text));
        db.Refused("DELETE FROM t WHERE b = " + Q(text), words, Q(text));
        const std::string set = db.Run("UPDATE t SET b = " + Q(text) + " WHERE id = 1");
        EXPECT_NE(set.find(words), std::string::npos) << set;
    }
    db.Refused("INSERT INTO t VALUES (2, 7)", "a bytea is written as a string", "7");
    db.Refused("SELECT id FROM t WHERE b = 7", "a bytea is written as a string", "7");
    EXPECT_EQ(db.Run("SELECT id, b FROM t"), "id,b\\n1,00ff");
}

TEST(AddedTypesBytea, ItsWidthIsTheCellsAndNeverACap) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, b bytea(16), c BYTEA)");
    const std::string shown = db.Run("DESCRIBE t");
    EXPECT_NE(shown.find("bytea(16)"), std::string::npos) << shown;
    db.Ok("INSERT INTO t VALUES (1, " + Q(kLong) + ", '')");
    EXPECT_EQ(db.Run("SELECT b, c FROM t"), "b,c\\n" + kLong + ",");
    // The one validator a varchar's width has.
    for (const char* width : {"0", "8", "5000"}) {
        const std::string as_bytea =
            db.Run(std::string("CREATE TABLE k (id int64, b bytea(") + width + "))");
        const std::string as_varchar =
            db.Run(std::string("CREATE TABLE k (id int64, b varchar(") + width + "))");
        EXPECT_EQ(as_bytea.rfind("ERR", 0), 0u) << as_bytea;
        EXPECT_EQ(as_bytea.substr(0, as_bytea.find("(byte")),
                  as_varchar.substr(0, as_varchar.find("(byte")));
    }
}

// Census §2.1: an ordered walk over a truncated key would answer out of
// order, and a bound that shares its prefix would lose rows.
TEST(AddedTypesBytea, ARangeAnOrderAndAnExtremeAgreeWithAndWithoutAnIndex) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, b bytea) BTREE");
    for (std::size_t i = kBytesAscending.size(); i-- > 0;) {
        db.Ok("INSERT INTO t VALUES (" + std::to_string(100 - i) + ", " + Q(kBytesAscending[i]) +
              ")");
    }
    std::vector<std::string> queries = {
        "SELECT b FROM t ORDER BY b",
        "SELECT b FROM t ORDER BY b LIMIT 11",
        "SELECT b FROM t ORDER BY b DESC LIMIT 9",
        "SELECT MIN(b), MAX(b), COUNT(b), COUNT(DISTINCT b) FROM t",
        "SELECT GREATEST(b, '61'), LEAST(b, '61') FROM t ORDER BY id",
    };
    const std::size_t fixed = queries.size();
    std::vector<std::string> want(fixed);
    want[0] = "b";
    for (const std::string& v : kBytesAscending) want[0] += "\\n" + v;
    want[3] = "min(b),max(b),count(b),count(distinct b)\\n,ffff,16,16";
    // Every bound at every operator, against the sample's own order.
    for (std::size_t bound = 0; bound < kBytesAscending.size(); ++bound) {
        for (const auto& [op, holds] :
             std::vector<std::pair<std::string, std::function<bool(std::size_t)>>>{
                 {"=", [&](std::size_t i) { return i == bound; }},
                 {"<", [&](std::size_t i) { return i < bound; }},
                 {"<=", [&](std::size_t i) { return i <= bound; }},
                 {">", [&](std::size_t i) { return i > bound; }},
                 {">=", [&](std::size_t i) { return i >= bound; }}}) {
            queries.push_back("SELECT id FROM t WHERE b " + op + " " + Q(kBytesAscending[bound]) +
                              " ORDER BY id");
            std::string rows = "id";
            for (std::size_t i = kBytesAscending.size(); i-- > 0;) {
                if (holds(i)) rows += "\\n" + std::to_string(100 - i);
            }
            want.push_back(rows);
        }
    }
    std::vector<std::string> walked;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        walked.push_back(db.Run(queries[i]));
        if (!want[i].empty()) EXPECT_EQ(walked[i], want[i]) << queries[i];
    }
    db.Ok("CREATE INDEX by_b ON t (b)");
    for (std::size_t i = 0; i < queries.size(); ++i) {
        EXPECT_EQ(db.Run(queries[i]), walked[i]) << queries[i];
    }
    const std::string plan = db.Run("ANALYZE SELECT id FROM t WHERE b = " + Q(kLong));
    EXPECT_NE(plan.find("by_b"), std::string::npos) << plan;
}

TEST(AddedTypesBytea, ARangeOverAnIndexReadsWhatAScanReads) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, b bytea) BTREE");
    db.Ok("CREATE INDEX by_b ON t (b)");
    for (int i = 0; i < 2000; i += 100) {
        std::string sql = "INSERT INTO t VALUES ";
        for (int k = i; k < i + 100; ++k) {
            char text[13];
            std::snprintf(text, sizeof text, "%02x00%08x", (k * 97) % 256, k);
            sql += (k == i ? "(" : ", (") + std::to_string(k + 1) + ", " + Q(text) + ")";
        }
        db.Ok(sql);
    }
    const std::string where = " FROM t WHERE b >= '7f' AND b < '81' ORDER BY id";
    const std::string by_index = db.Run("SELECT id" + where);
    const std::string plan = db.Run("ANALYZE SELECT id" + where);
    EXPECT_NE(plan.find("by_b"), std::string::npos) << plan;
    db.Ok("DROP INDEX by_b");
    EXPECT_EQ(db.Run("SELECT id" + where), by_index);
    std::string rows = "id";
    for (int k = 0; k < 2000; ++k) {
        const int first = (k * 97) % 256;
        if (first == 0x7f || first == 0x80) rows += "\\n" + std::to_string(k + 1);
    }
    EXPECT_EQ(by_index, rows);
}

TEST(AddedTypesBytea, AUniqueKeyIsTheWholeValueAndNotItsPrefix) {
    Instance db;
    // A btree's key is a number of its id's bits (KEY-AB-001-R4).
    const std::string btree = db.Run("CREATE TABLE p (b bytea PRIMARY KEY, v int64) BTREE");
    EXPECT_NE(btree.find("is bytea, which no such number holds"), std::string::npos) << btree;
    db.Ok("CREATE TABLE p (b bytea PRIMARY KEY, v int64) HEAP");
    db.Ok("INSERT INTO p VALUES (" + Q(kLong + "7f") + ", 2), (" + Q(kLong) + ", 1), (" +
          Q(kLong + "80") + ", 3), ('61', 4), ('6100', 5)");
    for (const std::string& held : {kLong + "7F", std::string("6100")}) {
        const std::string again = db.Run("INSERT INTO p VALUES (" + Q(held) + ", 9)");
        EXPECT_EQ(again.rfind("ERR", 0), 0u) << again;
    }
    EXPECT_EQ(db.Run("SELECT v FROM p WHERE b = " + Q(kLong + "7F")), "v\\n2");
    EXPECT_EQ(db.Run("SELECT v FROM p WHERE b = '61'"), "v\\n4");
    db.Ok("INSERT INTO p VALUES (" + Q(kLong) +
          ", 9) ON CONFLICT (b) DO UPDATE SET v = p.v + excluded.v");
    db.Ok("DELETE FROM p WHERE b = " + Q(kLong + "80"));
    db.Ok("INSERT INTO p VALUES (" + Q(kLong + "80") + ", 30)");
    EXPECT_EQ(db.Run("SELECT v FROM p ORDER BY b"), "v\\n4\\n5\\n10\\n2\\n30");
}

TEST(AddedTypesBytea, NothingConvertsUnaskedAndCastIsHexadecimal) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, b bytea, s varchar(64), n int64)");
    db.Ok("INSERT INTO t VALUES (1, '4142', '4142', 5)");
    for (const char* sql : {"SELECT id FROM t WHERE b = s", "SELECT id FROM t WHERE b = n"}) {
        EXPECT_NE(db.Run(sql).find("converts no type implicitly"), std::string::npos)
            << db.Run(sql);
    }
    const std::vector<std::pair<std::string, std::string>> refused = {
        {"SELECT id FROM t WHERE b LIKE '4%'", "LIKE takes a char or varchar column"},
        {"UPDATE t SET b = b + 1 WHERE id = 1", "integer literal cannot be used as bytea"},
        {"UPDATE t SET b = -b WHERE id = 1", "operator - cannot apply to bytea"},
        {"UPDATE t SET b = s WHERE id = 1",
         "the expression is varchar but column 'b' is bytea"},
        {"UPDATE t SET s = b WHERE id = 1",
         "the expression is bytea but column 's' is varchar"},
        {"UPDATE t SET b = b || '00' WHERE id = 1", "operator || cannot apply to bytea"},
        {"UPDATE t SET s = UPPER(b) WHERE id = 1", "upper needs text but is given bytea"},
        {"UPDATE t SET s = SUBSTRING(b, 1) WHERE id = 1",
         "substring needs text but is given bytea"},
        {"UPDATE t SET n = CAST(b AS int64) WHERE id = 1",
         "CAST from bytea to int64 is not supported"},
        {"UPDATE t SET b = CAST(n AS bytea) WHERE id = 1",
         "CAST from int64 to bytea is not supported"},
        {"UPDATE t SET b = CAST(s AS bytea(64)) WHERE id = 1",
         "bytea(N) names a column's cell width, which a CAST has none of; write bytea"},
        {"SELECT SUM(b) FROM t", "SUM requires a signed integer or decimal column"},
        {"SELECT AVG(b) FROM t", "AVG requires a decimal column"},
        {"INSERT INTO t SELECT 2, s, s, n FROM t",
         "column 2 is varchar but column 'b' is bytea"},
        {"SELECT b FROM t UNION SELECT s FROM t", "there is no implicit conversion"},
    };
    for (const auto& [sql, words] : refused) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
    // The digits, and not the text's own bytes: 'AB' is one byte.
    db.Ok("UPDATE t SET b = CAST('AB' AS bytea), s = CAST(b AS varchar), "
          "n = CAST(LENGTH(b) AS int64) WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT b, s, n FROM t"), "b,s,n\\nab,4142,2");
    db.Ok("UPDATE t SET b = COALESCE(NULLIF(b, 'ab'), '00') WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT b FROM t"), "b\\n00");
    db.Ok("UPDATE t SET s = 'xyz' WHERE id = 1");
    const std::string bad = db.Run("UPDATE t SET b = CAST(s AS bytea) WHERE id = 1");
    EXPECT_NE(bad.find("pairs of hexadecimal digits"), std::string::npos) << bad;
    // A literal is a string until something types it, and a bound value is its
    // literal (types.md §2f): its digits are what `LENGTH` counts.
    db.Ok("UPDATE t SET n = CAST(LENGTH('0011') AS int64) WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT n FROM t"), "n\\n4");
    db.Ok("UPDATE t SET n = CAST(LENGTH(CAST('0011' AS bytea)) AS int64) WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT n FROM t"), "n\\n2");
}

TEST(AddedTypesBytea, AJoinAnswersAlikeWalkedIndexedAndThroughACabin) {
    Instance db;
    db.Ok("CREATE TABLE a (id int64, b bytea(16))");
    db.Ok("CREATE TABLE c (id int64, b bytea(16))");
    db.Ok("CREATE TABLE w (id int64, b bytea(32))");  // another width, one answer
    const std::string x = kLong + "00";
    db.Ok("INSERT INTO a VALUES (1, " + Q(x) + "), (2, '6100'), (3, " + Q(x) + "), (4, '61')");
    db.Ok("INSERT INTO c VALUES (10, " + Q(x) + "), (11, " + Q(kLong) + "), (13, '6100')");
    const std::string join = "SELECT a.id, c.id FROM a JOIN c ON a.b = c.b ORDER BY a.id, c.id";
    const std::string rows = "a.id,c.id\\n1,10\\n2,13\\n3,10";
    EXPECT_EQ(db.Run(join), rows);
    db.Ok("INSERT INTO w VALUES (10, " + Q(x) + "), (11, " + Q(kLong) + "), (13, '6100')");
    EXPECT_EQ(db.Run("SELECT a.id, w.id FROM a JOIN w ON a.b = w.b ORDER BY a.id, w.id"),
              "a.id,w.id\\n1,10\\n2,13\\n3,10");
    EXPECT_NE(db.Run("ANALYZE " + join).find("build on="), std::string::npos)
        << db.Run("ANALYZE " + join);
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE b IN (SELECT b FROM c) ORDER BY id"),
              "id\\n1\\n2\\n3");
    db.Ok("CREATE CABIN ON c(b)");
    EXPECT_EQ(db.Run(join), rows) << "recording";
    EXPECT_EQ(db.Run(join), rows) << "served";
    const std::string served = db.Run("ANALYZE " + join);
    EXPECT_NE(served.find("cabin_hits=4"), std::string::npos) << served;
    db.Ok("INSERT INTO c VALUES (14, " + Q(x) + ")");
    db.Ok("UPDATE c SET b = " + Q(kLong) + " WHERE id = 10");
    const std::string moved = "a.id,c.id\\n1,14\\n2,13\\n3,14";
    EXPECT_EQ(db.Run(join), moved) << "witnessed";
    db.Ok("DROP CABIN ON c(b)");
    db.Ok("CREATE INDEX by_b ON c (b)");
    EXPECT_EQ(db.Run(join), moved) << "indexed";
    const std::string indexed = db.Run("ANALYZE " + join);
    EXPECT_NE(indexed.find("by_b"), std::string::npos) << indexed;
}

TEST(AddedTypesBytea, EveryKindOfGroupIsTheValues) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, b bytea(16) NULL)");
    const std::string x = kLong + "7f";
    db.Ok("INSERT INTO t VALUES (1, " + Q(x) + "), (2, '61'), (3, '6100'), (4, " +
          Q(kLong + "7F") + "), (5, NULL), (6, NULL), (7, '')");
    EXPECT_EQ(db.Run("SELECT b, COUNT(*) FROM t GROUP BY b"),
              "b,count(*)\\n" + x + ",2\\n61,1\\n6100,1\\nNULL,2\\n,1");
    EXPECT_EQ(db.Run("SELECT DISTINCT b FROM t ORDER BY b"),
              "b\\n\\n61\\n6100\\n" + x + "\\nNULL");
    EXPECT_EQ(db.Run("SELECT b FROM t WHERE id < 3 INTERSECT SELECT b FROM t WHERE id = 4"),
              "b\\n" + x);

    db.Ok("CREATE TABLE g (id int64, b bytea(16))");
    db.Ok("INSERT INTO g VALUES (1, " + Q(x) + ")");
    db.Ok("CREATE ASSERTION two ON g GROUP BY (b) CHECK COUNT(*) <= 2");
    db.Ok("INSERT INTO g VALUES (2, " + Q(kLong + "7F") + ")");
    const std::string third = db.Run("INSERT INTO g VALUES (3, " + Q(x) + ")");
    EXPECT_NE(third.find("ASSERTION_VIOLATION"), std::string::npos) << third;
    db.Ok("INSERT INTO g VALUES (4, " + Q(kLong) + "), (5, " + Q(kLong) + ")");
    const std::string moved = db.Run("UPDATE g SET b = " + Q(kLong) + " WHERE id = 1");
    EXPECT_NE(moved.find("ASSERTION_VIOLATION"), std::string::npos) << moved;
}

TEST(AddedTypesBytea, APredicateCabinReadsItsLiteralBack) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, b bytea, v int64)");
    // Bytes that would end or split the canonical text: a quote, " AND ", a NUL.
    const std::string key = "27" "20414e4420" "00";
    db.Ok("INSERT INTO t VALUES (1, " + Q(key) + ", 1)");
    db.Ok("INSERT INTO t VALUES (2, '27', 1)");
    db.Ok("INSERT INTO t VALUES (3, " + Q(key) + ", 2)");
    db.Ok("CREATE CABIN ON t (b = " + Q("27" "20414E4420" "00") + ")");
    const std::string read = "SELECT id FROM t WHERE b = " + Q(key);
    EXPECT_EQ(db.Run(read), "id\\n1\\n3");
    EXPECT_EQ(db.Run(read), "id\\n1\\n3");
    const std::string served = db.Run("ANALYZE " + read);
    EXPECT_NE(served.find("cabin_hits=1"), std::string::npos) << served;
    db.Remount();
    db.Ok("INSERT INTO t VALUES (4, " + Q(key) + ", 2)");
    EXPECT_EQ(db.Run(read), "id\\n1\\n3\\n4");
    const std::string shown = db.Run("SHOW CABINS");
    EXPECT_NE(shown.find(Q(key)), std::string::npos) << shown;
}

TEST(AddedTypesBytea, ItSurvivesARemountAndIsNoTupleKeyForeignKeyOrTransition) {
    Instance db(/*with_txn=*/false);
    // A slot is 16 bytes, so a `bytea(16)` is added to a living relation and
    // spills from it.
    db.Ok("CREATE TABLE t (id int64, v int64) SPARE 1");
    db.Ok("INSERT INTO t VALUES (1, 5)");
    db.Ok("ALTER TABLE t ADD COLUMN b bytea(16) NULL");
    EXPECT_EQ(db.Run("SELECT b FROM t"), "b\\nNULL");
    db.Ok("UPDATE t SET b = " + Q(kLong) + " WHERE id = 1");
    db.Remount();
    EXPECT_EQ(db.Run("SELECT b FROM t"), "b\\n" + kLong);
    EXPECT_EQ(db.Run("SELECT type_val, len FROM sys.types WHERE name = 'bytea'"),
              "type_val,len\\n16,0");
    const std::vector<std::pair<std::string, std::string>> refused = {
        {"CREATE TABLE k (b bytea, v int64) BTREE", "must be an integer type"},
        {"CREATE TABLE c (id int64, r bytea REFERENCES t)", "cannot hold a Keystone id"},
        {"CREATE TRANSITION s ON t(b) ON INSERT ('00') ON UPDATE ('00' => '01')",
         "cannot be a state column"},
        {"CREATE ASSERTION s ON t GROUP BY (b) CHECK SUM(b) <= 1", "SUM column must be int64"},
        {"CREATE TABLE k (id int64, b bytes)", "bytes"},
    };
    for (const auto& [sql, words] : refused) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find(words), std::string::npos) << sql << " -> " << out;
    }
}

// ---- TYPE-AC-001: vector(N) ---------------------------------------------
//
// Equal or not, and in no order. The census
// (`instructions/v3.7.0/type-ac-001-s0-census.md` §2) lists the sites; each
// cell below asks the ones it names over a column in the row (`i`) and one out
// of it (`o`), since the place must change no answer.

catalog::SysColumnRow VectorColumn(std::uint32_t n, bool out_of_row = false) {
    catalog::SysColumnRow col = ColumnOf(catalog::kTypeValVector);
    col.len = catalog::PackVectorLen(n, out_of_row);
    return col;
}

// `[k,k,...]`, n of them: for one digit, 2n + 1 characters for 4n bytes.
std::string Same(std::size_t n, const std::string& k) {
    std::string out = "[";
    for (std::size_t i = 0; i < n; ++i) out += (i == 0 ? "" : ",") + k;
    return out + "]";
}

TEST(AddedTypesVector, TheGateTakesNFiniteFloat32AndOneZero) {
    auto parsed = exec::ParseVectorLiteral("[1, -2.5,+3e-1 , 0]", 4);
    ASSERT_TRUE(parsed.ok()) << parsed.status().message();
    // float32 little-endian, whatever the host is.
    EXPECT_EQ(parsed.value(), std::string("\x00\x00\x80\x3f\x00\x00\x20\xc0\x9a\x99\x99\x3e"
                                          "\x00\x00\x00\x00", 16));
    EXPECT_EQ(exec::FormatVector(parsed.value()), "[1,-2.5,0.3,0]");
    // A negative zero is zero, as text and as bytes.
    EXPECT_EQ(exec::ParseVectorLiteral("[-0, -0.0]", 2).value(), std::string(8, '\0'));
    EXPECT_EQ(exec::AdmitVector(std::string("\x00\x00\x00\x80", 4), 1).value(), std::string(4, '\0'));
    // An infinity, a NaN, and a length that is not its column's.
    EXPECT_EQ(exec::AdmitVector(std::string("\x00\x00\x80\x7f", 4), 1).status().code(),
              StatusCode::kOutOfRange);
    EXPECT_EQ(exec::AdmitVector(std::string("\x01\x00\xc0\xff", 4), 1).status().code(),
              StatusCode::kOutOfRange);
    EXPECT_FALSE(exec::AdmitVector(std::string(8, '\0'), 1).ok());
    // Rounded once: this decimal lies above the midpoint of 1 and the float
    // after it by less than a double holds, so by way of a double it reads 1.
    EXPECT_EQ(exec::ParseVectorLiteral("[1.00000005960464477540]", 1).value(),
              exec::ParseVectorLiteral("[1.0000001]", 1).value());
}

TEST(AddedTypesVector, EveryElementRendersAsATextThatReadsBackToIt) {
    std::mt19937 rng(17);
    std::string bytes;
    while (bytes.size() < 4096 * 4) {
        const std::uint32_t bits = static_cast<std::uint32_t>(rng());
        if ((bits & 0x7F800000u) == 0x7F800000u || bits == 0x80000000u) continue;
        for (int b = 0; b < 4; ++b) bytes.push_back(static_cast<char>((bits >> (8 * b)) & 0xFF));
    }
    auto read = exec::ParseVectorLiteral(exec::FormatVector(bytes), 4096);
    ASSERT_TRUE(read.ok()) << read.status().message();
    EXPECT_EQ(read.value(), bytes);
}

TEST(AddedTypesVector, TheGateRefusesEveryOtherSpellingAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, i vector(3) IN ROW, o vector(3) OUT OF ROW)");
    db.Ok("INSERT INTO t VALUES (1, '[1,2,3]', '[1,2,3]')");
    const std::vector<std::pair<std::string, std::string>> bad = {
        {"", "expected '[' at character 1"},
        {"1,2,3", "expected '[' at character 1"},
        {" [1,2,3]", "expected '[' at character 1"},
        {"[]", "expected a number at character 2"},
        {"[1,2,]", "expected a number at character 6"},
        {"[1,,3]", "expected a number at character 4"},
        {"[1,2,nan]", "expected a number at character 6"},
        {"[1,2,inf]", "expected a number at character 6"},
        {"[1,2,0x1]", "expected ',' or ']' at character 7"},
        {"[1 2 3]", "expected ',' or ']' at character 4"},
        {"[1,2,3", "expected ',' or ']' at character 7"},
        {"[1,2,3] ", "expected nothing after ']' at character 8"},
        {"[1,2]", "takes 3 number(s), not 2"},
        {"[1,2,3,4]", "takes 3 number(s), not 4"},
        {"[1,2,3.5e38]", "element 3 of the vector is outside the range"},
        {"[1e-46,2,3]", "element 1 of the vector is outside the range"},
    };
    for (const auto& [text, words] : bad) {
        db.Refused("INSERT INTO t VALUES (2, " + Q(text) + ", '[1,2,3]')", words, Q(text));
        db.Refused("SELECT id FROM t WHERE i = " + Q(text), words, Q(text));
        db.Refused("DELETE FROM t WHERE o = " + Q(text), words, Q(text));
        const std::string set = db.Run("UPDATE t SET o = " + Q(text) + " WHERE id = 1");
        EXPECT_NE(set.find(words), std::string::npos) << set;
    }
    db.Refused("INSERT INTO t VALUES (2, 7, '[1,2,3]')", "a vector is written as a string", "7");
    db.Refused("SELECT id FROM t WHERE i = 7", "a vector is written as a string", "7");
    EXPECT_EQ(db.Run("SELECT id, i, o FROM t"), "id,i,o\\n1,[1,2,3],[1,2,3]");
}

// R5, census §3: the cell's width and the place are `len`'s to say, and no
// reader takes `len` for a width.
TEST(AddedTypesVector, TheCellIsThePlacesAndThePlaceIsTheColumnRows) {
    const auto width = [](std::uint32_t n, bool out) {
        return catalog::RowLayout::ColumnWidth(VectorColumn(n, out), 64).value();
    };
    for (const std::uint32_t n : {1u, 2u, 3u}) EXPECT_EQ(width(n, false), 16u) << n;
    EXPECT_EQ(width(4, false), 19u);
    EXPECT_EQ(width(128, false), 515u);
    EXPECT_EQ(width(1023, false), 4095u);
    for (const std::uint32_t n : {1u, 128u, 1024u, 4096u}) EXPECT_EQ(width(n, true), 16u) << n;
    // A `len` this build writes for no column: no N, one past the cap, an
    // element it has not, a spare bit.
    for (const std::uint32_t len : {0u, 4097u, 4u | 1u << 24, 4u | 1u << 13, 4u | 1u << 31}) {
        catalog::SysColumnRow col = ColumnOf(catalog::kTypeValVector);
        col.len = len;
        EXPECT_EQ(catalog::RowLayout::ColumnWidth(col, 64).status().code(),
                  StatusCode::kUnsupported) << len;
    }
    // The place never leaves the catalog row.
    EXPECT_EQ(catalog::TypeModOf(catalog::kTypeValVector, catalog::PackVectorLen(768, true)),
              catalog::TypeModOf(catalog::kTypeValVector, catalog::PackVectorLen(768, false)));

    Instance db;
    db.Ok("CREATE TABLE t (id int64, a vector(128) IN ROW, b vector(129), c VECTOR(128) OUT OF ROW NULL, "
          "d vector(129) in row, e vector(4))");
    const std::string shown = db.Run("DESCRIBE t");
    for (const char* text : {"vector(128) IN ROW", "vector(129) OUT OF ROW", "vector(128) OUT OF ROW",
                             "vector(129) IN ROW", "vector(4) OUT OF ROW"}) {
        EXPECT_NE(shown.find(text), std::string::npos) << text << " in " << shown;
    }
    db.Ok("CREATE TABLE widest (id int64, v vector(4096), w vector(1023) IN ROW)");
}

TEST(AddedTypesVector, ADeclarationIsRefusedAtItsByte) {
    Instance db;
    const auto refused = [&](const std::string& type, const std::string& words,
                             const std::string& at) {
        db.Refused("CREATE TABLE t (id int64, v " + type + ")", words, at);
    };
    refused("vector", "needs its dimensions", "vector");
    refused("vector(0)", "1 to 4096 dimensions", "0)");
    refused("vector(4097)", "1 to 4096 dimensions", "4097");
    refused("vector(2, 3)", "')' after a vector's dimension count", ", 3");
    refused("vector(1024) IN ROW", "at most 1023 dimensions", "IN ROW");
    refused("vector(4) IN", "IN ROW` or `OUT OF ROW", ")");
    refused("vector(4) OUT ROW", "IN ROW` or `OUT OF ROW", "ROW");
    refused("varchar(16) OUT OF ROW", "", "OUT");
    refused("vector(4) CABIN", "a cabin takes no vector", "CABIN");
    refused("vector(4) CABIN AUTO", "a cabin takes no vector", "CABIN");
    db.Ok("CREATE TABLE t (id int64, v vector(4) IN ROW NO CABIN)");
    // Two that fit a row each and not together.
    const std::string wide =
        db.Run("CREATE TABLE w (id int64, a vector(1023) IN ROW, b vector(1023) IN ROW)");
    EXPECT_NE(wide.find("row size exceeds"), std::string::npos) << wide;
}

// Every length at which a place or a page count changes, in both places where
// both exist, the value shorter as text than as bytes included (`SpillPages`).
TEST(AddedTypesVector, AValueRoundTripsInEitherPlaceAtEveryLength) {
    for (const std::uint32_t n : {1u, 3u, 4u, 128u, 1023u, 1024u, 2036u, 2037u, 4068u, 4069u, 4096u}) {
        SCOPED_TRACE(n);
        const auto pages = [&](const catalog::SysColumnRow& col) {
            parser::AstValue v;
            v.type = parser::ValueType::kStr;
            v.str_val = Same(n, "1");
            catalog::RowLayout layout;
            layout.inline_cell_width = 64;
            return exec::SpillPages(col, layout, v).value();
        };
        EXPECT_EQ(pages(VectorColumn(n, true)),
                  n <= 3 ? 0u : n <= 2036 ? 1u : n <= 4068 ? 2u : 3u);
        const bool both = n <= 1023;
        if (both) EXPECT_EQ(pages(VectorColumn(n)), 0u);

        Instance db;
        const std::string type = "vector(" + std::to_string(n) + ")";
        db.Ok("CREATE TABLE t (id int64, k int64, v " + type + " OUT OF ROW" +
              (both ? ", i " + type + " IN ROW" : "") + ")");
        const std::string a = Same(n, "1"), b = Same(n, "-0.25");
        const auto row = [&](const std::string& v) { return Q(v) + (both ? "," + Q(v) : ""); };
        const std::string cols = both ? "v,i" : "v";
        const auto shown = [&](const std::string& v) { return cols + "\\n" + v + (both ? "," + v : ""); };
        db.Ok("INSERT INTO t VALUES (1, 1, " + row(a) + "), (2, 1, " + row(b) + ")");
        EXPECT_EQ(db.Run("SELECT " + cols + " FROM t WHERE id = 1"), shown(a));
        db.Ok("UPDATE t SET k = 2 WHERE id = 1");  // carried
        EXPECT_EQ(db.Run("SELECT " + cols + " FROM t WHERE id = 1"), shown(a));
        db.Ok("UPDATE t SET v = " + Q(b) + " WHERE id = 1");
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE v = " + Q(b) + " ORDER BY id"), "id\\n1\\n2");
        EXPECT_EQ(db.Run("SELECT id FROM t WHERE v != " + Q(a) + " ORDER BY id"), "id\\n1\\n2");
        if (both) {
            EXPECT_EQ(db.Run("SELECT id FROM t WHERE v = i"), "id\\n2");
            db.Ok("UPDATE t SET i = v");
            EXPECT_EQ(db.Run("SELECT id FROM t WHERE v = i ORDER BY id"), "id\\n1\\n2");
        }
    }
}

// R4: a stored value whose length is not its column's 4N.
TEST(AddedTypesVector, ACellOfAnotherLengthIsCorruption) {
    parser::AstValue v;
    v.type = parser::ValueType::kStr;
    v.str_val = "[1,2,3]";
    std::array<std::byte, 16> cell{};
    ASSERT_TRUE(exec::EncodeOneValue(VectorColumn(3), v, cell, exec::VarHeapSink{}).ok());
    parser::AstValue out;
    std::vector<exec::PendingSpill> spills;
    ASSERT_TRUE(exec::DecodeOneValueInto(VectorColumn(3), cell, 1, out, &spills).ok());
    EXPECT_EQ(out.type, parser::ValueType::kVector);
    EXPECT_EQ(exec::DecodeOneValueInto(VectorColumn(4), cell, 1, out, &spills).code(),
              StatusCode::kCorruption);
    // Spilled: said by the cell, with no page read and nothing left pending.
    std::array<std::byte, 16> spilled{};
    ASSERT_TRUE(storage::EncodeSpilledCell(spilled, 16, 0).ok());
    EXPECT_TRUE(exec::DecodeOneValueInto(VectorColumn(4, true), spilled, 1, out, &spills).ok());
    spills.clear();
    EXPECT_EQ(exec::DecodeOneValueInto(VectorColumn(5, true), spilled, 1, out, &spills).code(),
              StatusCode::kCorruption);
    EXPECT_TRUE(spills.empty());
}

// Census §2.1 and §2.3: everything that orders or keys refuses the column, in
// the native compile and in the layer, at its byte.
TEST(AddedTypesVector, WhatOrdersOrKeysRefusesItAtItsByte) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, i vector(3) IN ROW, o vector(3) OUT OF ROW)");
    db.Ok("CREATE TABLE p (id int64 PRIMARY KEY, k int64) BTREE");
    db.Ok("INSERT INTO t VALUES (1, '[1,2,3]', '[1,2,3]')");
    for (const std::string v : {"i", "o"}) {
        SCOPED_TRACE(v);
        const std::string none = "a vector has none";
        for (const char* op : {"<", "<=", ">", ">="}) {
            db.Refused("SELECT id FROM t WHERE " + v + " " + op + " '[1,2,3]'", none, v + " " + op);
            db.Refused("DELETE FROM t WHERE " + v + " " + op + " '[1,2,3]'", none, v + " " + op);
            // The layer's.
            db.Refused("SELECT CASE WHEN " + v + " " + op + " '[1,2,3]' THEN 1 ELSE 0 END FROM t",
                       none, std::string(op) + " '");
        }
        db.Refused("SELECT id FROM t WHERE " + v + " BETWEEN '[1,2,3]' AND '[1,2,4]'", none,
                   v + " BETWEEN");
        db.Refused("SELECT id FROM t WHERE " + v + " > (SELECT " + v + " FROM t)", none, v + " >");
        db.Refused("SELECT id FROM t ORDER BY " + v, none, v);
        db.Refused("SELECT id, " + v + " FROM t ORDER BY " + v + " LIMIT 1", none, v);
        db.Refused("SELECT COALESCE(" + v + ", " + v + ") AS x FROM t ORDER BY x", none, "x");
        db.Refused("SELECT " + v + " FROM t UNION ALL SELECT " + v + " FROM t ORDER BY 1", none, "1");
        for (const char* f : {"MIN", "MAX"}) {
            const std::string call = std::string(f) + "(" + v + ")";
            db.Refused("SELECT " + call + " FROM t", none, call);
            db.Refused("SELECT " + call + " + 1 FROM t", none, call);
        }
        for (const char* f : {"SUM", "AVG"}) {
            const std::string call = std::string(f) + "(" + v + ")";
            db.Refused("SELECT " + call + " FROM t", "requires a", call);
        }
        for (const char* f : {"GREATEST", "LEAST"}) {
            const std::string out = db.Run("UPDATE t SET i = " + std::string(f) + "(" + v + ", i)");
            EXPECT_NE(out.find(none), std::string::npos) << out;
        }
        const std::string no_key = "takes no vector";
        db.Refused("SELECT " + v + ", COUNT(*) FROM t GROUP BY " + v, no_key, v);
        db.Refused("SELECT COUNT(*) + 1 FROM t GROUP BY " + v, no_key, v);
        db.Refused("SELECT COUNT(DISTINCT " + v + ") FROM t", no_key, "COUNT");
        db.Refused("SELECT COUNT(DISTINCT " + v + ") + 1 FROM t", no_key, "COUNT");
        db.Refused("SELECT DISTINCT " + v + " FROM t", no_key, v + " FROM");
        db.Refused("SELECT DISTINCT * FROM t", no_key, "*");
        for (const char* set : {"UNION", "INTERSECT", "EXCEPT", "INTERSECT ALL", "EXCEPT ALL"}) {
            const std::string out = db.Run("SELECT " + v + " FROM t " + set + " SELECT " + v + " FROM t");
            EXPECT_EQ(out.rfind("ERR", 0), 0u) << set << " -> " << out;
        }
        db.Refused("SELECT " + v + " FROM t UNION SELECT " + v + " FROM t", no_key, "SELECT");
        db.Refused("CREATE INDEX x ON t(" + v + ")", no_key, v + ")");
        db.Refused("CREATE UNIQUE INDEX x ON t(id, " + v + ")", no_key, v + ")");
        db.Refused("CREATE INDEX x ON t(id) COVERING (" + v + ")", no_key, v + ")");
        db.Refused("CREATE CABIN ON t(" + v + ")", no_key, v + ")");
        db.Refused("CREATE CABIN ON t(" + v + " = '[1,2,3]')", no_key, v + " =");
        db.Refused("CREATE ASSERTION s ON t GROUP BY (" + v + ") CHECK COUNT(*) <= 2", no_key,
                   v + ")");
        const std::string transition =
            db.Run("CREATE TRANSITION s ON t(" + v + ") ON INSERT (1) ON UPDATE (1 => 2)");
        EXPECT_NE(transition.find("cannot be a state column"), std::string::npos) << transition;
    }
    // The doors under the statements'.
    auto access = db.catalog().InitTableAccess(
        db.catalog().ResolveRelation("", "t", catalog::kNamespacePublic, 0).value());
    ASSERT_TRUE(access.ok());
    EXPECT_EQ(db.catalog().CreateCabin(access.value()->oid, 1, catalog::kCabinOriginAuto)
                  .status().code(),
              StatusCode::kUnsupported);
    for (const char* kind : {"HEAP", "BTREE"}) {
        const std::string out =
            db.Run(std::string("CREATE TABLE k (v vector(3) IN ROW PRIMARY KEY, n int64) ") + kind);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << out;
        EXPECT_NE(out.find("byte"), std::string::npos) << out;
    }
    for (const char* sql : {"CREATE TABLE k (v vector(3) IN ROW, n int64) BTREE",
                            "CREATE TABLE k (id int64, r vector(3) IN ROW REFERENCES p)"}) {
        EXPECT_EQ(db.Run(sql).rfind("ERR", 0), 0u) << sql;
    }
    EXPECT_EQ(db.Run("SELECT id, i, o FROM t"), "id,i,o\\n1,[1,2,3],[1,2,3]");
}

// What asks equality or nothing is answered, one N in two places one type.
TEST(AddedTypesVector, WhatAsksEqualityIsAnsweredAcrossBothPlaces) {
    Instance db;
    db.Ok("CREATE TABLE a (id int64, v vector(4) IN ROW)");
    db.Ok("CREATE TABLE b (id int64, v vector(4) OUT OF ROW NULL)");
    db.Ok("INSERT INTO a VALUES (1, '[1,0,0,0]'), (2, '[0,1,0,0]'), (3, '[1,0,0,-0]')");
    db.Ok("INSERT INTO b VALUES (10, '[1.0,0,0,0]'), (11, '[9,9,9,9]'), (12, NULL), (13, '[0,1,0,0]')");
    const std::string join = "SELECT a.id, b.id FROM a JOIN b ON a.v = b.v ORDER BY a.id, b.id";
    const std::string rows = "a.id,b.id\\n1,10\\n2,13\\n3,10";
    EXPECT_EQ(db.Run(join), rows);
    EXPECT_NE(db.Run("ANALYZE " + join).find("build on="), std::string::npos)
        << db.Run("ANALYZE " + join);
    // The layer's hashed join.
    EXPECT_EQ(db.Run("SELECT a.id, b.id FROM a LEFT JOIN b ON a.v = b.v ORDER BY a.id, b.id"), rows);
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v IN (SELECT v FROM b WHERE id > 10) ORDER BY id"), "id\\n2");
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE (v IN (SELECT v FROM b WHERE id < 12)) = (1 = 1) "
                     "ORDER BY id"), "id\\n1\\n3");
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v IN ('[0,1,0,0]', '[5,5,5,5]')"), "id\\n2");
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v = '[1,0,0,0]' AND v = '[0,1,0,0]'"), "id");
    EXPECT_EQ(db.Run("SELECT id FROM a WHERE v != '[1,0,0,0]' OR id = 1 ORDER BY id"), "id\\n1\\n2");
    EXPECT_EQ(db.Run("SELECT id FROM b WHERE v IS NULL"), "id\\n12");
    EXPECT_EQ(db.Run("SELECT COUNT(v), COUNT(*) FROM b"), "count(v),count(*)\\n3,4");
    EXPECT_EQ(db.Run("SELECT NULLIF(v, '[1,0,0,0]') AS n FROM a ORDER BY id"),
              "n\\nNULL\\n[0,1,0,0]\\nNULL");
    EXPECT_EQ(db.Run("SELECT CASE WHEN v = '[0,1,0,0]' THEN 'x' ELSE 'y' END AS c FROM a ORDER BY id"),
              "c\\ny\\nx\\ny");
    EXPECT_EQ(db.Run("SELECT v FROM a WHERE id = 2 UNION ALL SELECT v FROM b WHERE id = 11"),
              "v\\n[0,1,0,0]\\n[9,9,9,9]");
    db.Ok("UPDATE b SET v = COALESCE(v, '[7,7,7,7]') WHERE id = 12");
    db.Ok("INSERT INTO a SELECT id, v FROM b WHERE id = 12");
    EXPECT_EQ(db.Run("SELECT v FROM a WHERE id = 12"), "v\\n[7,7,7,7]");
    // RETURNING types a column by its raw `len`, in which the place is.
    db.Ok("CREATE TABLE c (id int64, i vector(4) IN ROW, o vector(4) OUT OF ROW NULL)");
    EXPECT_EQ(db.Run("INSERT INTO c VALUES (1, '[1.0,0,0,-0]', '[1,0,0,0]') "
                     "RETURNING i = o AS e, COALESCE(o, i) AS v")
                  .rfind("e,v\\n1,[1,0,0,0]\\n", 0),
              0u);
}

// R4: two Ns meet in no comparison, no assignment and no list.
TEST(AddedTypesVector, TwoDimensionCountsNeverMeetInSilence) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v vector(3) IN ROW, w vector(4) IN ROW, x vector(4) OUT OF ROW)");
    db.Ok("INSERT INTO t VALUES (1, '[1,2,3]', '[1,2,3,4]', '[1,2,3,4]')");
    db.Ok("CREATE TABLE u (id int64, w vector(4) IN ROW, x vector(4) OUT OF ROW)");
    for (const std::string w : {"w", "x"}) {
        for (const std::string& sql : std::vector<std::string>{
                 "SELECT id FROM t WHERE v = " + w,
                 "SELECT id FROM t WHERE v != " + w,
                 "DELETE FROM t WHERE v = " + w,
                 "SELECT t.id FROM t JOIN u ON t.v = u." + w,
                 "SELECT t.id FROM t LEFT JOIN u ON t.v = u." + w,
                 "SELECT id FROM t WHERE v IN (SELECT " + w + " FROM t)",
                 "SELECT id FROM t WHERE v = (SELECT " + w + " FROM t)",
                 "SELECT CASE WHEN v = " + w + " THEN 1 ELSE 0 END FROM t",
                 "SELECT COALESCE(v, " + w + ") FROM t",
                 "SELECT v FROM t UNION ALL SELECT " + w + " FROM t",
                 "UPDATE t SET v = " + w,
                 "UPDATE t SET v = (SELECT " + w + " FROM t WHERE id = 1)",
                 "INSERT INTO t SELECT 2, " + w + ", w, x FROM t"}) {
            const std::string out = db.Run(sql);
            EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
            EXPECT_NE(out.find("vector(3)"), std::string::npos) << sql << " -> " << out;
            EXPECT_NE(out.find("vector(4)"), std::string::npos) << sql << " -> " << out;
        }
    }
    EXPECT_EQ(db.Run("SELECT id FROM t"), "id\\n1");
}

// The three distances, in every place a call may stand (TYPE-AC-001, §2.3).
TEST(AddedTypesVector, ADistanceIsAnsweredWhereverACallMayStand) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, g int64, v vector(2) IN ROW, w vector(2) OUT OF ROW NULL, "
          "d float64 NULL)");
    db.Ok("INSERT INTO t VALUES (1, 7, '[3,4]', '[0,0]', NULL), (2, 7, '[0,1]', '[0,1]', NULL), "
          "(3, 7, '[1,0]', NULL, NULL), (4, 8, '[0,0]', '[6,8]', NULL)");
    // A select list and an ORDER BY, with a constant on either side.
    EXPECT_EQ(db.Run("SELECT id, l2_distance(v, '[0,0]') AS d FROM t WHERE g = 7 "
                     "ORDER BY l2_distance(v, '[0,0]') DESC, id LIMIT 2"),
              "id,d\\n1,5\\n2,1");
    EXPECT_EQ(db.Run("SELECT inner_product('[1,10]', v) AS d FROM t ORDER BY d DESC LIMIT 2"),
              "d\\n43\\n10");
    EXPECT_EQ(db.Run("SELECT id, cosine_distance(v, '[0,2]') AS d FROM t WHERE id < 4 AND id > 1 "
                     "ORDER BY d"),
              "id,d\\n2,0\\n3,1");
    EXPECT_EQ(db.Run("SELECT MIN(l2_distance(v, CAST('[0,0]' AS vector(2)))) AS d FROM t "
                     "WHERE g = 7"),
              "d\\n1");
    // A WHERE: two columns, one kept out of the row. A NULL vector is at no
    // distance.
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE l2_distance(v, w) < 6"), "id\\n1\\n2");
    EXPECT_NE(db.Run("ANALYZE SELECT id FROM t WHERE l2_distance(v, w) < 6").find("filter fn"),
              std::string::npos);
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE l2_distance(v, w) IS NULL"), "id\\n3");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE id = 1 OR l2_distance(v, w) >= 10 ORDER BY id"),
              "id\\n1\\n4");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE g = 7 AND l2_distance(v, '[0,0]') <= 1 ORDER BY id"),
              "id\\n2\\n3");
    EXPECT_EQ(db.Run("SELECT a.id, b.id FROM t AS a JOIN t AS b ON a.id = b.id "
                     "WHERE l2_distance(a.v, b.w) = 0"),
              "a.id,b.id\\n2,2");
    // A SET value, from a constant and from another column.
    db.Ok("UPDATE t SET d = l2_distance(v, '[0,0]')");
    EXPECT_EQ(db.Run("SELECT d FROM t ORDER BY id"), "d\\n5\\n1\\n1\\n0");
    db.Ok("UPDATE t SET d = inner_product(v, w) WHERE id = 3 OR id = 4");
    EXPECT_EQ(db.Run("SELECT d FROM t WHERE id > 2 ORDER BY id"), "d\\nNULL\\n0");
    // A write's WHERE, of two columns and of a column and a constant.
    EXPECT_EQ(db.Run("DELETE FROM t WHERE l2_distance(v, w) = 10").rfind("DELETED 1", 0), 0u);
    EXPECT_EQ(db.Run("UPDATE t SET g = 1 WHERE l2_distance(v, '[0,0]') > 4").rfind("UPDATED 1", 0),
              0u);
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE g = 1"), "id\\n1");
    EXPECT_EQ(db.Run("DELETE FROM t WHERE id = 9 OR l2_distance('[0,1]', v) = 0")
                  .rfind("DELETED 1", 0), 0u);
    EXPECT_EQ(db.Run("SELECT id FROM t ORDER BY id"), "id\\n1\\n3");
    db.Refused("DELETE FROM t WHERE l2_distance(v, '[0]') < 1", "a vector(2) takes 2 number(s), not 1", "'[0]'");
    db.Refused("UPDATE t SET g = 1 WHERE l2_distance(v, 3) < 1", "column reference", "3)");
    db.Refused("UPDATE t SET g = 1 WHERE l2_distance(v, NULL) < 1", "column reference", "NULL");
    EXPECT_EQ(db.Run("SELECT name, arity, purity, result_type FROM sys.functions "
                     "WHERE name = 'l2_distance'"),
              "name,arity,purity,result_type\\nl2_distance,2,immutable,float64");
}

// ---- PLAN-AF-001-S1: a distance to a constant on the step chain -----------
//
// The layer is the oracle (R4): `1 = 1` in a WHERE is no native conjunct, so
// the same statement with it is the layer's.
struct DistanceSelect : ::testing::Test {
    Instance db;

    void SetUp() override {
        db.Ok("CREATE TABLE d (id int64, g int64, far int64, n varchar(16), "
              "v vector(2) OUT OF ROW NULL, w vector(2) IN ROW)");
        // No distance ties, and none is in the order of `id` or of `far`.
        db.Ok("INSERT INTO d VALUES (1, 7, 1, 'a', '[9,0]', '[1,1]'), (2, 7, 2, 'b', '[2,0]', '[1,1]'), "
              "(3, 8, 3, 'c', '[0,0]', '[1,1]'), (4, 7, 4, 'd', '[5,0]', '[2,2]'), "
              "(5, 7, 5, 'e', NULL, '[3,3]'), (6, 7, 6, 'f', '[1,0]', '[9,9]')");
        db.Ok("CREATE INDEX d_far ON d (far)");
        db.Ok("CREATE INDEX d_g ON d (g)");
        db.Ok("CREATE TABLE j (id int64, did int64, far int64)");
        db.Ok("INSERT INTO j VALUES (1, 6, 1), (2, 4, 2), (3, 1, 3), (4, 4, 4)");
    }
    bool Native(const std::string& sql) { return db.Run("ANALYZE " + sql).rfind("ERR", 0) != 0; }
    // `sql`, which has a WHERE, answered by the chain as the layer answers it.
    void Same(const std::string& sql) {
        const std::size_t at = sql.find("WHERE ") + 6;
        const std::string layer = sql.substr(0, at) + "1 = 1 AND " + sql.substr(at);
        EXPECT_TRUE(Native(sql)) << sql << " -> " << db.Run("ANALYZE " + sql);
        EXPECT_FALSE(Native(layer)) << layer;
        const std::string out = db.Run(sql);
        EXPECT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_EQ(out, db.Run(layer)) << sql;
    }
};

TEST_F(DistanceSelect, TheChainAnswersTheLayersRowsAndHeadings) {
    // The order's own statement, over an index pinned whole: the nearest rows
    // and not the first (`[quiet-wrong]`, the stream under a LIMIT).
    const std::string nearest =
        "SELECT id, cosine_distance(w, '[1,0]') AS a, l2_distance(v, '[0,0]') AS d FROM d "
        "WHERE g = 7 ORDER BY d LIMIT 2";
    Same(nearest);
    EXPECT_EQ(db.Run("SELECT id, l2_distance(v, '[0,0]') AS d FROM d WHERE g = 7 ORDER BY d LIMIT 2"),
              "id,d\\n6,1\\n2,2");
    for (const char* sql : {
             // In the ORDER BY alone, so nothing but the key reads the vector.
             "SELECT id FROM d WHERE g = 7 ORDER BY l2_distance(v, '[0,0]')",
             "SELECT id FROM d WHERE g = 7 ORDER BY l2_distance(v, '[0,0]') DESC LIMIT 3 OFFSET 1",
             "SELECT * FROM d WHERE g > 0 ORDER BY l2_distance(v, '[0,0]') LIMIT 3",
             // In the list alone, and alone in it: no `SELECT *`.
             "SELECT l2_distance(v, '[0,0]') FROM d WHERE g = 7 LIMIT 3",
             "SELECT l2_distance( v ,'[0, 0]' ), id AS x, d.n FROM d WHERE id > 0",
             // Beside other keys, a key twice, the constant first.
             "SELECT id, inner_product('[1,0]', v) AS p FROM d WHERE id > 0 ORDER BY g DESC, p DESC",
             "SELECT id AS x FROM d WHERE id > 0 ORDER BY l2_distance(v, '[3,0]'), x",
             "SELECT l2_distance(v, '[0,0]') AS a, l2_distance(v, '[9,0]') AS b, "
             "l2_distance(w, '[0,0]') AS c FROM d WHERE id != 9 ORDER BY b",
             // Compared, and the same call in the list and the order.
             "SELECT id, l2_distance(v, '[0,0]') AS d FROM d WHERE l2_distance(v, '[0,0]') < 6 "
             "ORDER BY d DESC",
             "SELECT id, l2_distance(v, '[0,0]') AS d FROM d WHERE id = 3 OR "
             "l2_distance(v, '[0,0]') > 4 ORDER BY id",
             "SELECT id, l2_distance(v, '[0,0]') AS d FROM d WHERE l2_distance(v, '[0,0]') IS NULL",
         }) {
        Same(sql);
    }
}

// `[quiet-wrong]` An output's name is asked before a column's: read as the
// column, the index on `far` holds the order and the sort is dropped.
TEST_F(DistanceSelect, AnOrderByNameIsAnOutputsBeforeAColumns) {
    const std::string far = "SELECT id, l2_distance(v, '[0,0]') AS far FROM d WHERE id > 0 ";
    Same(far + "ORDER BY far LIMIT 3");
    EXPECT_EQ(db.Run("SELECT id, l2_distance(v, '[0,0]') AS far FROM d ORDER BY far LIMIT 3"),
              "id,far\\n3,0\\n6,1\\n2,2");
    Same(far + "ORDER BY d.far DESC LIMIT 2");  // qualified, it is the column
    Same("SELECT far AS id, l2_distance(w, '[0,0]') AS x FROM d WHERE id > 0 ORDER BY id DESC");
    db.Refused("SELECT id AS x, l2_distance(v, '[0,0]') AS x FROM d ORDER BY x", "ambiguous", "x");
    // With no distance nothing moved: the column, by its index.
    EXPECT_NE(db.Run("ANALYZE SELECT id FROM d ORDER BY far LIMIT 2").find("index"),
              std::string::npos);
}

TEST_F(DistanceSelect, AJoinIsOrderedByADistanceAndByAnOutputsName) {
    const std::string join =
        "SELECT j.id, d.id AS k, l2_distance(d.v, '[0,0]') AS x FROM j JOIN d ON j.did = d.id ";
    Same(join + "WHERE d.g = 7 ORDER BY x, id");
    Same(join + "WHERE d.g = 7 ORDER BY x DESC, k, id DESC LIMIT 3");
    Same(join + "WHERE l2_distance(d.v, '[0,0]') > 1 AND j.id > 1 ORDER BY x, id");
    Same("SELECT j.id, l2_distance(d.v, '[0,0]') AS x FROM d JOIN j ON j.did = d.id "
         "WHERE j.far > 0 ORDER BY id LIMIT 2");
}

// One value a distinct call, and one its conjunct is fills it (§2.2).
TEST_F(DistanceSelect, ACallNamedTwiceIsOneValue) {
    const auto compiled = [&](const std::string& sql) {
        parser::Parser parser(sql);
        auto stmt = parser.Parse();
        EXPECT_TRUE(stmt.ok()) << stmt.status().message();
        auto chain = exec::Compile(db.catalog(), std::get<parser::SelectStmt>(stmt.value()));
        EXPECT_TRUE(chain.ok()) << chain.status().message();
        return std::move(chain.value());
    };
    const auto one = compiled("SELECT l2_distance(v, '[1,0]') AS a, l2_distance(v, '[1.0, 0]') FROM d "
                              "WHERE L2_DISTANCE(v, '[1,0]') < 5 ORDER BY a");
    ASSERT_EQ(one.computed.size(), 1u);
    EXPECT_TRUE(one.computed[0].by_conjunct);
    EXPECT_EQ(one.projection[0], one.projection[1]);
    EXPECT_EQ(one.sort_keys[0].ref, one.projection[0]);
    const auto many = compiled(
        "SELECT l2_distance(v, '[1,0]') AS a, l2_distance(v, '[2,0]'), l2_distance(w, '[1,0]'), "
        "inner_product(v, '[1,0]'), l2_distance('[1,0]', v) FROM d "
        "WHERE id = 1 OR l2_distance(v, '[1,0]') < 5 ORDER BY id");
    EXPECT_EQ(many.computed.size(), 5u);
    for (const auto& value : many.computed) EXPECT_FALSE(value.by_conjunct);
    EXPECT_TRUE(many.sort_keys.empty());  // the tuple key's order is still the walk's
}

// What the native grammar does not take stays the layer's (R8), and what the
// other readers of a list or a key cannot take is refused by name.
TEST_F(DistanceSelect, EveryOtherPlaceIsTheLayersOrRefusedByName) {
    for (const char* sql : {
             "SELECT id AS x FROM d ORDER BY x",  // an alias beside no distance
             "SELECT (l2_distance(v, '[0,0]')) AS d FROM d",
             "SELECT l2_distance(v, w) AS d FROM d",
             "SELECT l2_distance(v, NULL) AS d FROM d",
             "SELECT l2_distance(v, CAST('[1,1]' AS vector(2))) AS d FROM d",
             "SELECT MIN(far), l2_distance(w, '[0,0]') AS x FROM d GROUP BY l2_distance(w, '[0,0]')",
             "SELECT id, l2_distance(v, '[0,0]') AS d FROM d ORDER BY 2",
             "SELECT id, DATE(NOW()) = DATE(NOW()) AS t, l2_distance(v, '[0,0]') AS d FROM d",
             "SELECT id FROM d WHERE (SELECT l2_distance(e.v, '[0,0]') FROM d AS e WHERE e.id = 2) = 2",
         }) {
        EXPECT_FALSE(Native(sql)) << sql;
        EXPECT_NE(db.Run(sql).rfind("ERR", 0), 0u) << sql << " -> " << db.Run(sql);
    }
    // Integer arithmetic against a float64 call, alone and under an OR: the
    // layer's own to type, not its walk's to refuse.
    for (const char* where : {"l2_distance(v, '[0,0]') < 2 + 1", "id = 9 OR l2_distance(v, '[0,0]') < 2 + 1"}) {
        EXPECT_EQ(db.Run(std::string("SELECT id, l2_distance(v, '[0,0]') AS d FROM d WHERE ") + where + " ORDER BY id"),
                  "id,d\\n2,2\\n3,0\\n6,1") << where;
    }
    const std::string for_update = "SELECT id, l2_distance(v, '[0,0]') AS d FROM d WHERE id = 1 FOR UPDATE";
    db.Ok("BEGIN");
    db.Refused(for_update, "a distance or an alias in a locking read", "l2_distance");
    db.Ok("ROLLBACK");
    // `[quiet-wrong]` Its ORDER BY is the column's, so an alias of that name
    // would claim and answer another row.
    for (const char* call : {"l2_distance(v, '[0,0]')", "l2_distance(v, v)"}) {
        db.Ok("BEGIN");
        db.Refused("SELECT far AS id, g FROM d WHERE g = 7 AND " + std::string(call) +
                       " < 9 ORDER BY id LIMIT 1 FOR UPDATE",
                   "a distance or an alias in a locking read", "far AS");
        db.Ok("ROLLBACK");
    }
    db.Ok("BEGIN");
    db.Refused("SELECT id FROM d WHERE g = 7 ORDER BY l2_distance(v, '[0,0]') LIMIT 1 FOR UPDATE",
               "anything but the tuple key", "FOR UPDATE");
    db.Ok("ROLLBACK");
    db.Refused("SELECT name FROM sys.tables ORDER BY l2_distance(name, '[0]')",
               "a distance in a statement over a sys view", "sys.tables");
    for (const char* key : {"l2_distance(v, '[0,0]')", "l2_distance(v, '[0,0]') < 1 AND id > 0"}) {
        const std::string out = db.Run("CREATE CABIN ON d(" + std::string(key) + ")");
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << out;
    }
    // The layer's words stand for what the chain refuses of one.
    db.Refused("SELECT id, l2_distance(v, '[0]') AS d FROM d ORDER BY d", "does not fit vector(2)",
               "'[0]'");
    db.Refused("SELECT id, l2_distance(v, '[0,0]') AS d FROM d ORDER BY v", "ORDER BY", "v");
}

// A view over a body with a distance is a derived table, its columns whole.
TEST_F(DistanceSelect, AViewsBodyKeepsItsDistance) {
    db.Ok("CREATE VIEW near AS SELECT id, l2_distance(v, '[0,0]') AS x, g FROM d WHERE g = 7");
    db.Ok("CREATE VIEW some AS SELECT id, v FROM d WHERE l2_distance(v, '[0,0]') < 3");
    db.Ok("CREATE VIEW plain AS SELECT id AS k, v AS vec FROM d WHERE g = 7");
    db.Ok("CREATE VIEW bare AS SELECT id, v FROM d WHERE g = 7");
    EXPECT_EQ(db.Run("SELECT * FROM near WHERE x < 3 ORDER BY x"), "id,x,g\\n6,1,7\\n2,2,7");
    EXPECT_EQ(db.Run("SELECT id FROM some ORDER BY id"), "id\\n2\\n3\\n6");
    for (const char* sql : {"SELECT k, l2_distance(vec, '[0,0]') AS x FROM plain ORDER BY x LIMIT 2",
                            "SELECT id AS k, l2_distance(v, '[0,0]') AS x FROM bare ORDER BY x LIMIT 2"}) {
        EXPECT_EQ(db.Run(sql), "k,x\\n6,1\\n2,2") << sql;
    }
    EXPECT_TRUE(Native("SELECT id, l2_distance(v, '[0,0]') AS x FROM bare ORDER BY x LIMIT 2"));
}

// ---- PLAN-AF-001-S2: one answer whatever found the rows -------------------

// 120 rows at 13 distances, ten of them at none, put in out of key order, each
// with a text kept out of its row: `r` a btree, `h` a heap whose walk is no
// key's order, `p` with no index at all. The expected rows are worked out here
// and not asked of the engine.
struct NearestRows : ::testing::Test {
    Instance db;
    struct Row {
        int id, g, k;
        std::optional<int> x;
    };
    std::vector<Row> rows;

    static std::string Body(int id) { return "body-" + std::to_string(id) + std::string(40, 'x'); }
    void SetUp() override {
        for (const char* table : {"r", "h", "p"}) {
            db.Ok("CREATE TABLE " + std::string(table) + " (id int64 PRIMARY KEY, g int64, k int64, "
                  "v vector(4) OUT OF ROW NULL, body varchar(16))" + (table[0] == 'h' ? " HEAP" : " BTREE"));
        }
        for (int i = 0; i < 120; ++i) {
            const int id = 1 + i * 77 % 120;  // 77 and 120 share no divisor
            Row row{id, id % 4, id % 7, id * 5 % 13};
            if (id % 12 == 0) row.x.reset();
            rows.push_back(row);
            for (const char* table : {"r", "h", "p"}) {
                db.Ok("INSERT INTO " + std::string(table) + " VALUES (" + std::to_string(id) + ", " +
                      std::to_string(row.g) + ", " + std::to_string(row.k) + ", " +
                      (row.x ? "'[" + std::to_string(*row.x) + ",0,0,0]'" : "NULL") + ", '" + Body(id) + "')");
            }
        }
        for (const char* table : {"r", "h"}) {
            db.Ok("CREATE INDEX " + std::string(table) + "_g ON " + table + " (g)");
            db.Ok("CREATE INDEX " + std::string(table) + "_kg ON " + table + " (k, g)");
        }
    }
    // The rows `keep` keeps, by distance to [4, 0, 0, 0] - a NULL the largest - and
    // then by id, cut as the statement cuts them.
    std::string Expected(const std::function<bool(const Row&)>& keep, bool descending,
                         std::size_t limit, std::size_t offset) {
        std::vector<std::pair<int, int>> kept;  // distance, id
        for (const Row& row : rows) {
            if (keep(row)) kept.emplace_back(row.x ? std::abs(*row.x - 4) : 1000, row.id);
        }
        std::ranges::sort(kept, [&](const auto& a, const auto& b) {
            if (a.first != b.first) return descending ? a.first > b.first : a.first < b.first;
            return a.second < b.second;
        });
        std::string out = "id,d,body";
        for (std::size_t i = offset; i < kept.size() && i < offset + limit; ++i) {
            const auto [d, id] = kept[i];
            out += "\\n" + std::to_string(id) + "," + (d == 1000 ? "NULL" : std::to_string(d)) + "," +
                   Body(id);
        }
        return out;
    }
};

// `[quiet-wrong]` R1 and R2: every arm, both directions, a tie at every cut.
TEST_F(NearestRows, EveryArmAnswersTheNearestRowsAndTiesByTupleKey) {
    db.Ok("CREATE CABIN ON p(g)");
    struct Arm {
        std::string table, where, plan, shows;
        std::function<bool(const Row&)> keep;
    };
    const auto g3 = [](const Row& r) { return r.g == 3; };
    const auto some = [](const Row& r) { return r.id == 9 || r.id == 90 || r.id == 24 || r.id == 23 || r.id == 36; };
    const auto either = [](const Row& r) { return r.g == 3 || r.k == 5; };
    const std::vector<Arm> arms = {
        {"r", "g = 3", "", "IndexProbe", g3},
        {"r", "g = 3", "ACCESS r SCAN", "step 0 Scan", g3},
        {"r", "g = 3", "ACCESS r INDEX CAP 2", "cap_declined=1", g3},
        {"r", "g = 3", "ACCESS r INDEX r_kg (SKIP)", "skip_values=", g3},
        {"r", "g IN (3)", "", "", g3},
        {"r", "g = 3 OR k = 5", "", "IndexUnion", either},
        {"r", "id IN (90, 9, 24, 36, 23, 500)", "", "", some},
        {"r", "id >= 31 AND id < 77", "", "Range", [](const Row& r) { return r.id >= 31 && r.id < 77; }},
        {"r", "id > 0", "", "", [](const Row&) { return true; }},
        {"h", "g = 3", "", "IndexProbe", g3},
        {"h", "g = 3", "ACCESS h SCAN", "step 0 Scan", g3},
        {"h", "g = 3 OR k = 5", "", "", either},
        {"h", "id IN (90, 9, 24, 36, 23, 500)", "", "", some},
        {"h", "g >= 0", "ACCESS h SCAN", "step 0 Scan", [](const Row&) { return true; }},
        {"p", "g = 3 AND k >= 0", "ACCESS p SCAN", "step 0 FilterScan", g3},
        {"p", "g = 3", "", "Cabin", g3},  // the miss that records, and the hits after it
        {"p", "g = 3 OR k = 5", "", "step 0 Scan", either},
    };
    for (const Arm& arm : arms) {
        for (const bool descending : {false, true}) {
            for (const auto& [limit, offset] : std::vector<std::pair<std::size_t, std::size_t>>{
                     {0, 0}, {1, 0}, {3, 0}, {4, 0}, {5, 2}, {7, 1}, {10, 20}, {500, 0}}) {
                const std::string sql =
                    "SELECT id, l2_distance(v, '[4,0,0,0]') AS d, body FROM " + arm.table + " WHERE " + arm.where +
                    " ORDER BY d" + (descending ? " DESC" : "") + " LIMIT " + std::to_string(limit) +
                    " OFFSET " + std::to_string(offset) + (arm.plan.empty() ? "" : " PLAN (" + arm.plan + ")");
                EXPECT_EQ(db.Run(sql), Expected(arm.keep, descending, limit, offset)) << sql;
            }
        }
        const std::string sql = "SELECT id, l2_distance(v, '[4,0,0,0]') AS d, body FROM " + arm.table + " WHERE " +
                                arm.where + " ORDER BY d";
        EXPECT_EQ(db.Run(sql), Expected(arm.keep, false, 1000, 0)) << sql;  // no LIMIT
        const std::string plan =
            db.Run("ANALYZE " + sql + " LIMIT 3" + (arm.plan.empty() ? "" : " PLAN (" + arm.plan + ")"));
        EXPECT_NE(plan.find(arm.shows), std::string::npos) << sql << " " << arm.plan << " -> " << plan;
    }
}

// R4: the layer, its ties ended by a written key, answers the chain's rows with
// none written; and a tuple key the statement wrote keeps its own direction.
TEST_F(NearestRows, TheLayerAnswersTheSameRowsOnceItsTiesAreWritten) {
    for (const std::string table : {"r", "h"}) {
        for (const std::string list : {"id, body", "*", "cosine_distance(v, '[1,1,0,0]'), id, body, k"}) {
            for (const std::string key : {"l2_distance(v, '[4,0,0,0]')", "l2_distance(v, '[4,0,0,0]') DESC",
                                          "g DESC, inner_product(v, '[1,0,0,0]')", "l2_distance(v, '[4,0,0,0]'), k DESC"}) {
                const std::string from = "SELECT " + list + " FROM " + table + " WHERE ";
                const std::string where = "id > 7 AND v IS NOT NULL AND inner_product(v, '[1,0,0,0]') > 0 ORDER BY ";
                const std::string cut = " LIMIT 17 OFFSET 3";
                const std::string out = db.Run(from + where + key + cut);
                EXPECT_NE(out.rfind("ERR", 0), 0u) << out;
                EXPECT_EQ(out, db.Run(from + "1 = 1 AND " + where + key + ", id" + cut)) << table << list << key;
                EXPECT_EQ(db.Run(from + where + key + ", id DESC" + cut),
                          db.Run(from + "1 = 1 AND " + where + key + ", id DESC" + cut));
            }
        }
    }
    // A heap with no key of its own ties by the one the engine gave it.
    db.Ok("CREATE TABLE o (n int64, v vector(4)) HEAP");
    db.Ok("INSERT INTO o VALUES (3, '[1,0,0,0]'), (1, '[0,1,0,0]'), (2, '[0,0,0,0]'), (4, '[-1,0,0,0]')");
    EXPECT_EQ(db.Run("SELECT n FROM o ORDER BY l2_distance(v, '[0,0,0,0]') LIMIT 3"), "n\\n2\\n3\\n1");
}

// Two joined rows share a distance and the driving row: each relation's tuple
// key ends the tie, in written order, whichever one drives.
TEST_F(NearestRows, AJoinsTiesEndInEachRelationsTupleKeyAsWritten) {
    db.Ok("CREATE TABLE j (id int64 PRIMARY KEY, rid int64, note varchar(16)) BTREE");
    std::vector<std::pair<int, int>> links;  // rid, j.id
    for (int i = 0; i < 60; ++i) {
        const int id = 1 + i * 37 % 60;
        links.emplace_back(1 + id * 11 % 20, id);
        db.Ok("INSERT INTO j VALUES (" + std::to_string(id) + ", " + std::to_string(links.back().first) + ", '" +
              Body(id) + "')");
    }
    db.Ok("CREATE INDEX j_rid ON j (rid)");
    for (const bool r_first : {true, false}) {
        std::vector<std::array<int, 3>> want;  // distance, then the two keys as written
        for (const auto& [rid, id] : links) {
            const int d = rid % 12 == 0 ? 1000 : std::abs(rid * 5 % 13 - 4);
            want.push_back(r_first ? std::array{d, rid, id} : std::array{d, id, rid});
        }
        std::ranges::sort(want);
        std::string expected = "a,b,d,j.note,r.body";
        for (std::size_t i = 2; i < 33; ++i) {
            const int rid = want[i][r_first ? 1 : 2], id = want[i][r_first ? 2 : 1];
            expected += "\\n" + std::to_string(rid) + "," + std::to_string(id) + "," + std::to_string(want[i][0]) +
                        "," + Body(id) + "," + Body(rid);
        }
        for (const char* plan : {"", " PLAN (ORDER (r, j))", " PLAN (ORDER (j, r))",
                                 " PLAN (ORDER (r, j) ACCESS j SCAN)"}) {
            const std::string sql =
                std::string("SELECT r.id AS a, j.id AS b, l2_distance(r.v, '[4,0,0,0]') AS d, j.note, r.body FROM ") +
                (r_first ? "r JOIN j ON j.rid = r.id" : "j JOIN r ON j.rid = r.id") +
                " WHERE r.id > 0 ORDER BY d LIMIT 31 OFFSET 2" + plan;
            EXPECT_EQ(db.Run(sql), expected) << sql;
        }
    }
}

// R2: a `LIMIT` past `sort_max_rows` refuses and never cuts.
TEST_F(NearestRows, ALimitPastTheCapIsRefusedAndNeverCut) {
    db.dispatcher().set_sort_max_rows(10);
    const std::string nearest = "SELECT id, l2_distance(v, '[4,0,0,0]') AS d, body FROM r WHERE id > 0 ORDER BY d";
    EXPECT_EQ(db.Run(nearest + " LIMIT 7 OFFSET 3"), Expected([](const Row&) { return true; }, false, 7, 3));
    for (const char* cut : {"", " LIMIT 11", " LIMIT 1 OFFSET 10"}) {
        const std::string out = db.Run(nearest + cut);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << cut << out;
        EXPECT_NE(out.find("sort_max_rows"), std::string::npos) << cut << out;
    }
    // Ten rows arrive, so a `LIMIT` past the cap is met by none too many.
    EXPECT_EQ(db.Run("SELECT id, l2_distance(v, '[4,0,0,0]') AS d, body FROM r WHERE id > 110 ORDER BY d LIMIT 99"),
              Expected([](const Row& r) { return r.id > 110; }, false, 99, 0));
}

// R6, and §2.3's row asked before the rest of it is read: a text out of its row
// is fetched for the rows the heap took and for no other. What is counted is
// the same either way.
TEST_F(NearestRows, AnalyzeCountsTheSearchAndABeatenRowReadsNoOtherColumn) {
    // By id, rows 1, 2, 3 and 6 lie at 1, 6, 2 and 0, and nothing is under 0.
    const std::string plan = db.Run("ANALYZE SELECT id, body, l2_distance(v, '[4,0,0,0]') AS d FROM p WHERE k >= 0 "
                                    "ORDER BY d LIMIT 1");
    for (const char* part : {" examined=120 ", " sorted=1 ", " distances=110", " matched=120 ",
                             " vector_pages=110", " spills=112"}) {
        EXPECT_NE((plan + " ").find(part), std::string::npos) << part << " -> " << plan;
    }
    EXPECT_NE(plan.find("sort l2_distance("), std::string::npos) << plan;
    // No LIMIT beats nothing, so every text is read.
    EXPECT_NE(db.Run("ANALYZE SELECT id, body, l2_distance(v, '[4,0,0,0]') AS d FROM p WHERE k >= 0 ORDER BY d")
                  .find(" spills=230"), std::string::npos);
    // Compared, listed and ordered by, it is one distance a row; a filter drops
    // before one is computed.
    const std::string one = db.Run("ANALYZE SELECT id, l2_distance(v, '[4,0,0,0]') AS d FROM p WHERE k = 2 AND "
                                   "l2_distance(v, '[4,0,0,0]') < 3 ORDER BY d LIMIT 2");
    const auto kept = std::ranges::count_if(rows, [](const Row& r) { return r.k == 2 && r.x.has_value(); });
    EXPECT_NE(one.find(" distances=" + std::to_string(kept) + " "), std::string::npos) << one;
    // A statement with none says nothing of them.
    EXPECT_EQ(db.Run("ANALYZE SELECT id, body FROM p ORDER BY k LIMIT 2").find("distances="), std::string::npos);
    // `[quiet-wrong]` A distance only the list reads is refused on a beaten row
    // too: what a statement refuses is not the order its rows came in.
    db.Ok("INSERT INTO r VALUES (121, 9, 9, '[0,0,0,0]', 'z'), (122, 9, 9, '[4,0,0,0]', 'y')");
    for (const char* order : {"", " DESC"}) {
        const std::string out = db.Run("SELECT id, body, cosine_distance(v, '[1,0,0,0]') AS c FROM r WHERE g = 9 "
                                       "ORDER BY l2_distance(v, '[4,0,0,0]')" + std::string(order) + " LIMIT 1");
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << out;
    }
}

// TYPE-AC-001-S4: an UPDATE under an index, a Cabin or an assertion reads no
// vector its SET list does not. The values' page is unreadable while it runs,
// and the one statement that names the vector is refused. The indexes follow
// every row all the same, and no row's vector is another's.
TEST(AddedTypesVector, AnUpdateUnderAHookReadsNoVectorItDoesNotName) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, k int64, s varchar(16), i vector(4) IN ROW, o vector(4) OUT OF ROW, "
          "d float64 NULL) BTREE");
    db.Ok("CREATE UNIQUE INDEX tk ON t (k) COVERING (s)");
    db.Ok("CREATE INDEX ts ON t (s)");
    db.Ok("INSERT INTO t VALUES (1, 10, 'a', '[3,4,0,0]', '[0,0,0,0]', NULL), "
          "(2, 20, 'b', '[6,8,0,0]', '[0,8,0,0]', NULL), (3, 30, 'c', '[1,0,0,0]', '[2,0,0,0]', NULL)");
    auto access = db.catalog().InitTableAccess(
        db.catalog().ResolveRelation("", "t", catalog::kNamespacePublic, 0).value());
    ASSERT_TRUE(access.ok());
    // Four elements: three would fit the cell out of the row.
    const PageId values = access.value()->varheap_page_id;
    // Calls `with` while the values' page is unreadable.
    const auto unreadable = [&](const auto& with) {
        std::vector<std::byte> kept;
        {
            auto page = db.store().Get(values);
            ASSERT_TRUE(page.ok());
            kept.assign(page.value().bytes().begin(), page.value().bytes().end());
            std::ranges::fill(page.value().bytes(), std::byte{0xFF});
        }
        with();
        auto page = db.store().Get(values);
        ASSERT_TRUE(page.ok());
        std::ranges::copy(kept, page.value().bytes().begin());
    };
    unreadable([&] {
        EXPECT_EQ(db.Run("UPDATE t SET k = k + 1").rfind("UPDATED 3", 0), 0u);
        EXPECT_EQ(db.Run("UPDATE t SET s = 'z' WHERE k = 21").rfind("UPDATED 1", 0), 0u);
        EXPECT_EQ(db.Run("UPDATE t SET d = l2_distance(i, '[0,0,0,0]')").rfind("UPDATED 3", 0), 0u);
        EXPECT_EQ(db.Run("UPDATE t SET d = l2_distance(i, o)").rfind("ERR", 0), 0u);
        EXPECT_EQ(db.Run("UPDATE t SET k = 11 WHERE id = 2").rfind("ERR", 0), 0u);
    });
    EXPECT_EQ(db.Run("SELECT id, i, o, d FROM t ORDER BY id"),
              "id,i,o,d\\n1,[3,4,0,0],[0,0,0,0],5\\n2,[6,8,0,0],[0,8,0,0],10\\n3,[1,0,0,0],[2,0,0,0],1");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE k = 21"), "id\\n2");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE k = 20"), "id");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE s = 'z'"), "id\\n2");
    // Assigned and read in one statement: each row reads its own.
    db.Ok("UPDATE t SET o = i, d = l2_distance(i, o)");
    EXPECT_EQ(db.Run("SELECT o, d FROM t ORDER BY id"), "o,d\\n[3,4,0,0],5\\n[6,8,0,0],6\\n[1,0,0,0],1");
    // A Cabin's witness and an assertion's check: the same.
    db.Ok("CREATE CABIN ON t(s)");
    db.Ok("CREATE ASSERTION few ON t GROUP BY (s) CHECK COUNT(*) <= 2");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE s = 'z'"), "id\\n2");
    unreadable([&] { db.Ok("UPDATE t SET s = 'z' WHERE id = 1"); });
    EXPECT_EQ(db.Run("UPDATE t SET s = 'z' WHERE id = 3").rfind("ERR", 0), 0u);
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE s = 'z' ORDER BY id"), "id\\n1\\n2");
}

// TYPE-AC-001-S4's mask on an UPDATE's other roads: an arm, RETURNING, a WHERE
// over the vectors, a foreign key, a Transition, a key that moves or stays. Each
// answers the row's own vectors, which the hooks' decode left out.
TEST(AddedTypesVector, EveryRoadOfAnUpdateUnderAHookKeepsTheRowsVectors) {
    Instance db;
    db.Ok("CREATE TABLE p (id int64 PRIMARY KEY, x int64) BTREE");
    db.Ok("INSERT INTO p VALUES (1, 0), (2, 0)");
    db.Ok("CREATE TABLE t (id int64 PRIMARY KEY, k int64, s varchar(16), r int64 REFERENCES p, "
          "o vector(4), n vector(4) NULL, d float64 NULL) BTREE");
    db.Ok("CREATE UNIQUE INDEX tk ON t (k)");
    db.Ok("CREATE CABIN ON t(s)");
    db.Ok("CREATE ASSERTION few ON t GROUP BY (s) CHECK COUNT(*) <= 3");
    db.Ok("CREATE TRANSITION flow ON t(s) ON INSERT ('a') ON UPDATE ('a' => 'b')");
    db.Ok("INSERT INTO t VALUES (1, 10, 'a', 1, '[3,4,0,0]', '[0,0,0,0]', NULL), "
          "(2, 20, 'a', 1, '[6,8,0,0]', NULL, NULL)");
    const auto row = [&](int id) {
        return db.Run("SELECT k, s, r, o, n, d FROM t WHERE id = " + std::to_string(id));
    };
    const std::string head = "k,s,r,o,n,d\\n";
    EXPECT_EQ(db.Run("UPDATE t SET s = 'b', r = 2 WHERE l2_distance(o, n) = 5 RETURNING id, o, n"),
              "id,o,n\\n1,[3,4,0,0],[0,0,0,0]\\nUPDATED 1");
    EXPECT_EQ(row(1), head + "10,b,2,[3,4,0,0],[0,0,0,0],NULL");
    db.Ok("INSERT INTO t VALUES (1, 99, 'a', 1, '[1,1,1,1]', '[2,2,2,2]', NULL) "
          "ON CONFLICT (id) DO UPDATE SET k = 11");
    EXPECT_EQ(row(1), head + "11,b,2,[3,4,0,0],[0,0,0,0],NULL");
    db.Ok("INSERT INTO t VALUES (1, 99, 'a', 1, '[1,1,1,1]', '[2,2,2,2]', NULL) "
          "ON CONFLICT (id) DO UPDATE SET n = excluded.o, d = l2_distance(o, excluded.n)");
    EXPECT_EQ(row(1), head + "11,b,2,[3,4,0,0],[1,1,1,1],3.605551275463989");  // the root of 13
    db.Ok("UPDATE t SET id = 2, k = 21 WHERE id = 2");  // the key stays
    EXPECT_EQ(row(2), head + "21,a,1,[6,8,0,0],NULL,NULL");
    db.Ok("UPDATE t SET id = 7, s = 'b' WHERE id = 2");  // and moves
    EXPECT_EQ(row(7), head + "21,b,1,[6,8,0,0],NULL,NULL");
    EXPECT_EQ(row(2), "k,s,r,o,n,d");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE s = 'b' ORDER BY id"), "id\\n1\\n7");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE k = 21"), "id\\n7");
}

// A refusal on a row carries the call's byte, whichever road answers it.
TEST(AddedTypesVector, ADistanceARowHasNoAnswerForRefusesTheStatement) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v vector(2) IN ROW, w vector(2) OUT OF ROW, d float64 NULL)");
    db.Ok("INSERT INTO t VALUES (1, '[1,1]', '[1,1]', NULL), (2, '[0,-0]', '[1,1]', NULL), "
          "(3, '[3e38,0]', '[-3e38,0]', NULL)");
    const std::string zeros = "a vector of zeros has no direction";
    db.Refused("SELECT id FROM t WHERE cosine_distance(v, w) < 1", zeros, "cosine_distance");
    db.Refused("SELECT id FROM t WHERE id = 9 OR cosine_distance(v, w) < 1", zeros,
               "cosine_distance");
    db.Refused("SELECT id FROM t WHERE id < 3 ORDER BY cosine_distance(v, '[1,0]')", zeros,
               "cosine_distance");
    db.Refused("DELETE FROM t WHERE cosine_distance(v, w) < 1", zeros, "cosine_distance");
    db.Refused("UPDATE t SET d = cosine_distance(v, w)", zeros, "cosine_distance");
    EXPECT_EQ(db.Run("SELECT COUNT(*) FROM t WHERE d IS NULL"), "count(*)\\n3");
    const std::string range = "outside float32's range";
    db.Refused("SELECT id FROM t WHERE l2_distance(v, w) < 1", range, "l2_distance");
    db.Refused("SELECT inner_product(v, w) FROM t WHERE id = 3", range, "inner_product");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE id = 1 AND cosine_distance(v, w) = 0"), "id\\n1");
}

// `[quiet-wrong]` R4 in a call, and what a distance's arguments may be.
TEST(AddedTypesVector, ADistanceTakesTwoVectorsOfOneDimensionCount) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, v vector(3) IN ROW, w vector(4) IN ROW, x vector(3) OUT OF ROW, "
          "s varchar(16), d float64 NULL)");
    db.Ok("INSERT INTO t VALUES (1, '[1,2,3]', '[1,2,3,4]', '[1,2,3]', 'a', NULL)");
    for (const std::string sql : {"SELECT id FROM t WHERE l2_distance(v, w) < 1",
                                  "DELETE FROM t WHERE l2_distance(v, w) < 1",
                                  "SELECT l2_distance(v, w) FROM t",
                                  "UPDATE t SET d = l2_distance(v, w)"}) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find("vector(3)"), std::string::npos) << sql << " -> " << out;
        EXPECT_NE(out.find("vector(4)"), std::string::npos) << sql << " -> " << out;
        EXPECT_NE(out.find("byte " + std::to_string(sql.find("w)"))), std::string::npos)
            << sql << " -> " << out;
    }
    db.Refused("SELECT l2_distance(v, '[1,2]') FROM t", "does not fit vector(3)", "'[1,2]'");
    db.Refused("SELECT l2_distance(v, s) FROM t", "varchar", "s)");
    db.Refused("SELECT id FROM t WHERE l2_distance(v, s) < 1", "not of the argument's type", "s)");
    db.Refused("SELECT l2_distance(id, s) FROM t", "needs a vector", "id,");
    db.Refused("SELECT l2_distance('[1]', '[2]') FROM t", "takes its number of dimensions",
               "l2_distance");
    db.Refused("SELECT l2_distance(v) FROM t", "2 argument(s)", "l2_distance");
    EXPECT_EQ(db.Run("SELECT l2_distance(v, x) AS a, l2_distance(NULL, v) AS b, "
                     "l2_distance('[1]', CAST('[3]' AS vector(1))) AS c FROM t"),
              "a,b,c\\n0,NULL,2");
    // No Cabin is keyed on one (§4a).
    for (const std::string sql : {"CREATE CABIN ON t(l2_distance(v, x))",
                                  "CREATE CABIN ON t(l2_distance(v, x) < 1 AND id > 0)"}) {
        const std::string out = db.Run(sql);
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
        EXPECT_NE(out.find("cannot key a cabin"), std::string::npos) << sql << " -> " << out;
    }
}

TEST(AddedTypesVector, AnAddedColumnIsOutOfTheRowAndSaysSo) {
    Instance db(/*with_txn=*/false);
    db.Ok("CREATE TABLE t (id int64, s varchar(16)) SPARE 2");
    db.Ok("INSERT INTO t VALUES (1, 'a')");
    const std::string add = "ALTER TABLE t ADD COLUMN v ";
    db.Refused(add + "vector(3) IN ROW NULL", "declare it vector(3) OUT OF ROW", "IN ROW");
    // Saying no place is out of the row, here as anywhere.
    db.Ok(add + "vector(64) NULL");
    EXPECT_EQ(db.Run("SELECT v FROM t"), "v\\nNULL");
    db.Ok("UPDATE t SET v = " + Q(Same(64, "0.5")) + " WHERE id = 1");
    db.Remount();
    EXPECT_EQ(db.Run("SELECT v FROM t WHERE v = " + Q(Same(64, "0.5"))), "v\\n" + Same(64, "0.5"));
    EXPECT_NE(db.Run("DESCRIBE t").find("vector(64) OUT OF ROW"), std::string::npos);
    EXPECT_EQ(db.Run("SELECT name, len FROM sys.types WHERE type_val = 17"), "name,len\\nvector,0");
    // No N becomes another, and no place the other.
    const std::string change = "ALTER TABLE t ALTER COLUMN v TYPE ";
    for (const auto& [type, words] : std::vector<std::pair<std::string, std::string>>{
             {"vector(65) OUT OF ROW", "nothing is cut and nothing padded"},
             {"vector(64) IN ROW", "fixed at its declaration"}}) {
        const std::string out = db.Run(change + type);
        EXPECT_NE(out.find(words), std::string::npos) << out;
    }
    const std::string in_slot = db.Run("ALTER TABLE t ALTER COLUMN s TYPE vector(3) IN ROW");
    EXPECT_NE(in_slot.find("keeps a vector OUT OF ROW"), std::string::npos) << in_slot;
}

// A text and a vector(N) CAST to each other, native and in the layer; no N
// becomes another.
TEST(AddedTypesVector, ACastNamesItsDimensions) {
    Instance db;
    db.Ok("CREATE TABLE t (id int64, s varchar, v vector(3) IN ROW, o vector(3) OUT OF ROW)");
    db.Ok("INSERT INTO t VALUES (1, '[1, 2.50,-0]', '[9,9,9]', '[9,9,9]'), (2, '[1,2]', '[9,9,9]', '[9,9,9]')");
    db.Ok("UPDATE t SET v = CAST(s AS vector(3)), o = CAST(s AS vector(3)) WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT v, o FROM t WHERE id = 1"), "v,o\\n[1,2.5,0],[1,2.5,0]");
    db.Ok("UPDATE t SET s = CAST(o AS varchar) WHERE id = 1");
    EXPECT_EQ(db.Run("SELECT s FROM t WHERE id = 1"), "s\\n[1,2.5,0]");
    EXPECT_EQ(db.Run("SELECT CAST(s AS vector(3)) AS c FROM t WHERE id = 1"), "c\\n[1,2.5,0]");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE v = CAST('[1,2.5,0]' AS vector(3))"), "id\\n1");
    EXPECT_EQ(db.Run("SELECT CAST(v AS vector(3)) = o AS e FROM t WHERE id = 1"), "e\\n1");
    for (const char* sql : {"UPDATE t SET v = CAST(s AS vector(3)) WHERE id = 2",
                            "SELECT CAST(s AS vector(3)) AS c FROM t WHERE id = 2"}) {
        const std::string out = db.Run(sql);
        EXPECT_NE(out.find("takes 3 number(s), not 2"), std::string::npos) << out;
    }
    for (const std::string& head : {std::string("SELECT CAST("), std::string("UPDATE t SET v = CAST(")}) {
        const std::string tail = head[0] == 'S' ? ") AS c FROM t" : ")";
        for (const char* to : {"vector", "vector(0)", "vector(4097)", "vector(2, 3)", "vector(4294967299)"}) {
            const std::string out = db.Run(head + "s AS " + to + tail);
            EXPECT_EQ(out.rfind("ERR", 0), 0u) << to << " -> " << out;
            EXPECT_NE(out.find("byte"), std::string::npos) << out;
        }
        for (const char* v : {"v", "o"}) {
            const std::string out = db.Run(head + v + " AS vector(4)" + tail);
            EXPECT_EQ(out.rfind("ERR", 0), 0u) << out;
        }
    }
    for (const char* other : {"int64", "float64", "bytea"}) {
        const std::string out = db.Run(std::string("SELECT CAST(v AS ") + other + ") AS c FROM t");
        EXPECT_EQ(out.rfind("ERR", 0), 0u) << other << out;
    }
    EXPECT_EQ(db.Run("UPDATE t SET o = CAST(s AS vector(4)) WHERE id = 1").rfind("ERR", 0), 0u);
    EXPECT_EQ(db.Run("SELECT v, o FROM t WHERE id = 2"), "v,o\\n[9,9,9],[9,9,9]");
}

}  // namespace
}  // namespace kds::server
