#include "sim/instance.hpp"
#include "view_text.hpp"

#include <cctype>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/storage/keystone.hpp"
#include "kds/txn/lock_table.hpp"

// KEY-AB-001's H4 `[quiet-wrong]`: no reader of an id drops its top bits.
//
// One script of statements runs over three relations whose ids differ by a
// base alone: a small one, one that straddles 2^48, and one that ends at the
// last id, 2^52 - 1. Every reply, with an id written as its distance from the
// base, must be the small base's. The script reaches a row by each access
// kind, and writes, rolls back and recovers rows by each structure that
// stores an id: a leaf, a separator, an index entry, a Cabin entry, a Bound
// Cabin entry, a trail, a lock, an undo record and a WAL record. A reader
// that dropped the bits would find no row at a wide base, or another one.

namespace kds::server {
namespace {

// Ids are `base + 0` to `base + 199`. The small base is above every other
// number a reply carries, so a count is never read as an id.
constexpr std::uint64_t kSpan = 200;
constexpr std::uint64_t kSmall = 5'000'000;
constexpr std::uint64_t kStraddle = (std::uint64_t{1} << 48) - 100;
constexpr std::uint64_t kTop = kMaxKeystoneId - (kSpan - 1);

class WideIds {
public:
    explicit WideIds(std::uint64_t base, const std::string& kind) : base_(base) {
        sim::SimInstanceOptions options;
        options.lock_table = true;
        options.waystone = true;
        options.cabins = true;
        auto created = sim::SimInstance::Create(options);
        EXPECT_TRUE(created.ok()) << created.status().message();
        db_ = std::move(created.value());
        Do("CREATE TABLE p (id int64 PRIMARY KEY, v int64, g int64, sym varchar(16)) " + kind);
        Do("CREATE TABLE c (id int64 PRIMARY KEY, pid int64 NULL REFERENCES p, q int64) " + kind);
        Do("CREATE INDEX p_v ON p (v)");
        Do("CREATE INDEX p_g_v ON p (g, v)");
        Do("CREATE UNIQUE INDEX c_q ON c (q)");
        Do("CREATE CABIN ON p(sym)");
        Do("CREATE ASSERTION cap ON p GROUP BY (g) CHECK COUNT(*) <= 60");
        for (int from = 0; from < 180; from += 30) {
            std::string sql = "INSERT INTO p VALUES ";
            for (int k = from; k < from + 30; ++k) {
                sql += (k == from ? "(#" : ", (#") + std::to_string(k) + ", " +
                       std::to_string(1000 + k) + ", " + std::to_string(k % 4) + ", 's" +
                       std::to_string(k % 5) + "')";
            }
            Do(sql);
        }
    }

    // `sql` with `#k` standing for the id `base + k`, 16 digits wide at every
    // base so that a refusal names the same byte; the reply likewise.
    std::string Do(const std::string& sql) {
        std::string text;
        for (std::size_t i = 0; i < sql.size(); ++i) {
            if (sql[i] != '#') {
                text += sql[i];
                continue;
            }
            std::size_t end = i + 1;
            while (end < sql.size() && std::isdigit(static_cast<unsigned char>(sql[end]))) ++end;
            const std::string id =
                std::to_string(base_ + std::stoull(sql.substr(i + 1, end - i - 1)));
            text += std::string(16 - id.size(), '0') + id;
            i = end - 1;
        }
        return Relative(db_->Execute(text));
    }

    sim::SimInstance& db() { return *db_; }

private:
    std::string Relative(const std::string& reply) const {
        std::string out;
        for (std::size_t i = 0; i < reply.size();) {
            if (!std::isdigit(static_cast<unsigned char>(reply[i]))) {
                out += reply[i++];
                continue;
            }
            std::size_t end = i;
            while (end < reply.size() && std::isdigit(static_cast<unsigned char>(reply[end]))) {
                ++end;
            }
            const std::string digits = reply.substr(i, end - i);
            const std::uint64_t n = digits.size() < 19 ? std::stoull(digits) : 0;
            out += n >= base_ && n - base_ < kSpan ? "#" + std::to_string(n - base_) : digits;
            i = end;
        }
        return out;
    }

    std::uint64_t base_;
    std::unique_ptr<sim::SimInstance> db_;
};

class KeystoneWideIdTest : public ::testing::TestWithParam<std::string> {
protected:
    void SetUp() override {
        for (const std::uint64_t base : {kSmall, kStraddle, kTop}) {
            dbs_.push_back(std::make_unique<WideIds>(base, GetParam()));
        }
        ASSERT_FALSE(HasFailure());
    }

    // The statement's one answer at every base.
    std::string Do(const std::string& sql) {
        const std::string want = dbs_[0]->Do(sql);
        for (std::size_t i = 1; i < dbs_.size(); ++i) {
            EXPECT_EQ(dbs_[i]->Do(sql), want) << sql << " at base " << i;
        }
        return want;
    }
    void Ok(const std::string& sql) {
        const std::string reply = Do(sql);
        EXPECT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    // More than one leaf at every base, so a separator is a wide id too.
    void HasSeveralLeaves() {
        for (auto& db : dbs_) {
            const auto leaves = testing_view::ReadViewText(
                db->Do("SELECT leaves FROM sys.relation_stats WHERE name = 'p'"));
            ASSERT_EQ(leaves.rows.size(), 1u);
            EXPECT_GT(std::stoull(leaves.rows[0][0]), 1u);
        }
    }
    void Is(const std::string& sql, const std::string& want) { EXPECT_EQ(Do(sql), want) << sql; }
    // The plan the read of `sql` ran by, at every base.
    void By(const std::string& sql, const std::string& token) {
        for (auto& db : dbs_) {
            const std::string plan = db->Do("ANALYZE " + sql);
            EXPECT_NE(plan.find(token), std::string::npos) << sql << "\n" << plan;
        }
    }
    bool btree() const { return GetParam() == "BTREE"; }

    // Every read the script makes, in a state it names.
    void ReadsAgree() {
        for (const char* sql : {
                 "SELECT * FROM p ORDER BY id",
                 "SELECT * FROM c ORDER BY id",
                 "SELECT id, v FROM p WHERE id = #101",
                 "SELECT id FROM p WHERE id IN (#5, #99, #100, #101, #179, #199) ORDER BY id",
                 "SELECT id FROM p WHERE id BETWEEN #95 AND #105 ORDER BY id",
                 "SELECT id FROM p WHERE id > #170 ORDER BY id DESC LIMIT 4",
                 "SELECT id FROM p WHERE v = 1101",
                 "SELECT id FROM p WHERE v IN (1003, 1100, 1101, 1177) ORDER BY id",
                 "SELECT id FROM p WHERE g = 3 AND v > 1150 ORDER BY id",
                 "SELECT id FROM p WHERE v = 1100 OR id = #101 OR g = 7 ORDER BY id",
                 "SELECT id FROM p WHERE sym = 's1' ORDER BY id",
                 "SELECT c.id, p.id, p.v FROM c JOIN p ON p.id = c.pid ORDER BY c.id",
                 "SELECT id FROM p WHERE EXISTS (SELECT 1 FROM c WHERE c.pid = p.id) ORDER BY id",
                 "SELECT MIN(id), MAX(id), COUNT(*) FROM p",
             }) {
            const std::string reply = Do(sql);
            EXPECT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        }
    }

    std::vector<std::unique_ptr<WideIds>> dbs_;
};

TEST_P(KeystoneWideIdTest, EveryAccessKindFindsAWideId) {
    Ok("INSERT INTO c VALUES (#1, #99, 1), (#2, #100, 2), (#3, #101, 3), (#150, #179, 4)");
    Is("SELECT id, v FROM p WHERE id = #101", "id,v\\n#101,1101");
    Is("SELECT id FROM p WHERE v IN (1003, 1100, 1101, 1177) ORDER BY id",
       "id\\n#3\\n#100\\n#101\\n#177");
    Is("SELECT id FROM p WHERE v = 1100 OR id = #101 OR g = 7 ORDER BY id", "id\\n#100\\n#101");
    if (btree()) HasSeveralLeaves();
    // Twice, so that a Cabin's set is read after it is observed.
    ReadsAgree();
    ReadsAgree();
    By("SELECT id FROM p WHERE v IN (1003, 1100)", "IndexProbe p key_set=2");
    By("SELECT id FROM p WHERE id IN (#5, #100)", "key_set=2");
    By("SELECT id FROM p WHERE v = 1100 OR id = #101", "IndexUnion");
    By("SELECT c.id, p.v FROM c JOIN p ON p.id = c.pid", "Probe p");
}

TEST_P(KeystoneWideIdTest, ATrailOfAWideIdIsReplayed) {
    const std::string sql = "SELECT id, v FROM p WHERE id = #150";
    Ok("WAYSTONE ON " + sql);
    for (int i = 0; i < 3; ++i) Is(sql, "id,v\\n#150,1150");
    // A heap's Keystone is an index's, whose step records no trail or does:
    // the same at every base.
    if (btree()) By(sql, "replays=1");
}

TEST_P(KeystoneWideIdTest, AWriteItsRollbackAndItsConstraintsHoldAWideId) {
    Ok("INSERT INTO c VALUES (#1, #101, 1)");
    // The foreign key, both ways, and the unique index.
    EXPECT_EQ(Do("INSERT INTO c VALUES (#2, #190, 2)").substr(0, 3), "ERR");
    EXPECT_EQ(Do("DELETE FROM p WHERE id = #101").substr(0, 3), "ERR");
    EXPECT_EQ(Do("INSERT INTO c VALUES (#2, #100, 1)").substr(0, 3), "ERR");
    EXPECT_EQ(Do("INSERT INTO p VALUES (#101, 0, 9, 'x')").substr(0, 3), "ERR");
    // The assertion's group is full past 60; 45 of each g are loaded.
    Ok("DELETE FROM p WHERE id = #100");
    Ok("UPDATE p SET v = 2102 WHERE id = #102");
    Ok("UPDATE p SET g = 2 WHERE id IN (#103, #104)");
    Ok("DELETE FROM p WHERE v = 1105 OR id = #106");
    ReadsAgree();

    Ok("BEGIN");
    Ok("INSERT INTO p VALUES (#199, 1199, 3, 's1')");
    Ok("UPDATE p SET v = 9999, sym = 's2' WHERE id BETWEEN #98 AND #120");
    Ok("DELETE FROM p WHERE id = #150");
    Ok("SELECT id FROM p WHERE id = #160 FOR UPDATE");
    ReadsAgree();
    Ok("ROLLBACK");
    ReadsAgree();
    Is("SELECT id, v FROM p WHERE id = #150", "id,v\\n#150,1150");

    if (btree()) {
        // A deleted key named again, and a key moved across the 48-bit edge.
        Ok("INSERT INTO p VALUES (#100, 7100, 1, 's3')");
        Ok("UPDATE p SET id = #198 WHERE id = #3");
        Ok("UPDATE p SET id = #3 WHERE id = #179");
    }
    Do("SELECT id, v FROM p WHERE id IN (#3, #100, #179, #198) ORDER BY id");
    ReadsAgree();
    // The group's bound is met at the same row, so no entry was lost.
    for (int k = 180; k < 198; ++k) {
        Do("INSERT INTO p VALUES (#" + std::to_string(k) + ", 1, 1, 's1')");
    }
    Is("SELECT COUNT(*) FROM p WHERE g = 1", "count(*)\\n60");
}

TEST_P(KeystoneWideIdTest, ACrashRecoversEveryWideId) {
    Ok("INSERT INTO c VALUES (#1, #101, 1), (#120, #179, 2)");
    for (auto& db : dbs_) ASSERT_TRUE(db->db().RunLiveCheckpoint().ok());
    Ok("DELETE FROM p WHERE id = #100");
    Ok("UPDATE p SET v = 2102 WHERE id = #102");
    // A loser with an insert, an update and a delete, its log durable.
    Ok("BEGIN");
    Ok("INSERT INTO p VALUES (#199, 1199, 3, 's1')");
    Ok("UPDATE p SET v = 9999 WHERE id BETWEEN #98 AND #120");
    Ok("DELETE FROM p WHERE id = #150");
    for (auto& db : dbs_) {
        ASSERT_TRUE(db->db().RunLiveCheckpoint().ok());
        db->db().Crash();
        const Status up = db->db().Reboot();
        ASSERT_TRUE(up.ok()) << up.message();
    }
    ReadsAgree();
    Is("SELECT id, v FROM p WHERE id IN (#100, #101, #102, #150, #199) ORDER BY id",
       "id,v\\n#101,1101\\n#102,2102\\n#150,1150");
    // The Bound Cabin the mount rebuilt still counts each group whole.
    for (int k = 180; k < 199; ++k) {
        Do("INSERT INTO p VALUES (#" + std::to_string(k) + ", 1, 1, 's1')");
    }
    Is("SELECT COUNT(*) FROM p WHERE g = 1", "count(*)\\n60");
    EXPECT_EQ(Do("DELETE FROM p WHERE id = #101").substr(0, 3), "ERR");
}

INSTANTIATE_TEST_SUITE_P(BothKinds, KeystoneWideIdTest, ::testing::Values("BTREE", "HEAP"),
                         [](const auto& info) { return info.param; });

// Two ids that differ only in the top four bits are two rows to lock.
TEST(KeystoneWideIdLockTest, TheTopBitsTellTwoRowsApart) {
    constexpr std::uint64_t kLow = 7;
    constexpr std::uint64_t kHigh = kLow + (std::uint64_t{1} << 48);
    EXPECT_FALSE(txn::LockKey::Tuple(4000, kLow).Overlaps(txn::LockKey::Tuple(4000, kHigh)));
    const auto below = txn::LockKey::Range(4000, 0, std::uint64_t{1} << 48);
    EXPECT_FALSE(below.Overlaps(txn::LockKey::Tuple(4000, kHigh)));
    EXPECT_TRUE(txn::LockKey::Range(4000, 0, kIdSpaceEnd)
                    .Overlaps(txn::LockKey::Tuple(4000, kMaxKeystoneId)));
}

// An index of eight key columns, and a primary key of eight on a heap: a
// column past the fourth tells two rows apart, and a ninth is refused.
TEST(EightKeyColumnsTest, AnIndexAndAHeapsKeyTakeEightColumns) {
    auto created = sim::SimInstance::Create();
    ASSERT_TRUE(created.ok()) << created.status().message();
    sim::SimInstance& db = *created.value();
    const auto ok = [&](const std::string& sql) {
        const std::string reply = db.Execute(sql);
        EXPECT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        return reply;
    };
    const std::string cols = "a int32, b int32, c int32, d int32, e int32, f int32, g int32, "
                             "h varchar(16), i int32";
    ok("CREATE TABLE t (" + cols + ", PRIMARY KEY (a, b, c, d, e, f, g, h)) HEAP");
    ok("INSERT INTO t VALUES (1, 2, 3, 4, 5, 6, 7, 'x', 1)");
    ok("INSERT INTO t VALUES (1, 2, 3, 4, 5, 6, 7, 'y', 2)");
    ok("INSERT INTO t VALUES (1, 2, 3, 4, 5, 6, 8, 'x', 3)");
    EXPECT_EQ(db.Execute("INSERT INTO t VALUES (1, 2, 3, 4, 5, 6, 7, 'y', 4)").substr(0, 3), "ERR");
    const std::string where = " WHERE a = 1 AND b = 2 AND c = 3 AND d = 4 AND e = 5 AND f = 6 "
                              "AND g = 7 AND h = 'y'";
    EXPECT_EQ(db.Execute("SELECT i FROM t" + where), "i\\n2");

    ok("CREATE TABLE u (id int64, " + cols + ") BTREE");
    ok("CREATE UNIQUE INDEX u_all ON u (h, g, f, e, d, c, b, a)");
    ok("INSERT INTO u VALUES (1, 1, 2, 3, 4, 5, 6, 7, 'y', 1), (2, 9, 2, 3, 4, 5, 6, 7, 'y', 2)");
    EXPECT_EQ(db.Execute("INSERT INTO u VALUES (3, 9, 2, 3, 4, 5, 6, 7, 'y', 3)").substr(0, 3),
              "ERR");
    EXPECT_EQ(db.Execute("SELECT id FROM u" + where), "id\\n1");
    EXPECT_NE(db.Execute("ANALYZE SELECT id FROM u" + where).find("IndexProbe u"),
              std::string::npos);
    // The definitions are read back from the catalog's rows.
    db.Crash();
    ASSERT_TRUE(db.Reboot().ok());
    EXPECT_EQ(db.Execute("SELECT i FROM t" + where), "i\\n2");
    EXPECT_EQ(db.Execute("SELECT id FROM u" + where), "id\\n1");
    EXPECT_NE(db.Execute("CREATE INDEX nine ON u (a, b, c, d, e, f, g, h, i)").find("at most 8"),
              std::string::npos);
    EXPECT_NE(db.Execute("CREATE TABLE w (" + cols +
                         ", PRIMARY KEY (a, b, c, d, e, f, g, h, i)) HEAP")
                  .find("at most 8 columns"),
              std::string::npos);
}

}  // namespace
}  // namespace kds::server
