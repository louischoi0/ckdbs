// PLAN-AD-001-S1: an `OR` whose every branch has a structure of its own reads
// them instead of its relation (docs/spec/index.md §8b;
// instructions/v3.7.0/workorder-plan-ad-001-an-or-served-by-several-indexes.md).
//
// Pinned: the **answer** `[quiet-wrong]` (H1) - against a model outside the
// engine, against the same statement under `indexes = off` and against its
// walk, under stale entries, keys placed again, older snapshots and writers
// between two branches' collections; which `OR`s take the arm and that no
// value decides it; the cap; and what `ANALYZE` and `sys.indexes` say.

#include <functional>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "where_model.hpp"

namespace kds::server {
namespace {

// A store that runs a cell's own code before one page is next read.
class HookedStore final : public storage::PageStore {
public:
    StatusOr<std::span<std::byte, kPageSize>> CreateAtUnpinned(PageId id) override {
        return inner_.CreateAtUnpinned(id);
    }
    StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> CreateNewUnpinned() override {
        return inner_.CreateNewUnpinned();
    }
    StatusOr<std::span<std::byte, kPageSize>> GetUnpinned(PageId id) override {
        return inner_.GetUnpinned(id);
    }
    StatusOr<std::span<std::byte, kPageSize>> GetForReadUnpinned(PageId id) override {
        if (id == page_ && hook_) std::exchange(hook_, nullptr)();
        return inner_.GetForReadUnpinned(id);
    }
    Status RaiseAllocationFloor(PageId id) override { return inner_.RaiseAllocationFloor(id); }

    void BeforeNextRead(PageId page, std::function<void()> hook) {
        page_ = page;
        hook_ = std::move(hook);
    }
    bool pending() const noexcept { return static_cast<bool>(hook_); }

private:
    storage::InMemoryPageStore inner_{kFirstUserPageId};
    PageId page_ = kInvalidPageId;
    std::function<void()> hook_;
};

bool Has(const std::string& text, const std::string& what) {
    return text.find(what) != std::string::npos;
}

// Two dispatchers over one volume: `indexes` on, and off.
class IndexUnionTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, /*now_unix_seconds=*/1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto table = txn::LockTable::Create(/*core_count=*/1);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        txns_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                      locks_.get());
        Open(on_, true);
        Open(off_, false);
    }
    void Open(std::optional<CommandDispatcher>& dispatcher, bool indexes) {
        dispatcher.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                           /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                           exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                           /*access_statistics=*/true, /*cabins=*/nullptr, &*txns_,
                           txn::IsolationLevel::kReadCommitted, /*core_id=*/0, indexes);
        dispatcher->set_locks(locks_.get());
    }

    std::string Run(const std::string& sql) { return on_->Dispatch(sql).response; }
    std::string In(Session& s, const std::string& sql) { return on_->Dispatch(sql, &s).response; }
    std::string Off(const std::string& sql) { return off_->Dispatch(sql).response; }
    std::string Plan(const std::string& sql) { return Run("ANALYZE " + sql); }
    void Ok(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    bool Unions(const std::string& sql) { return Has(Plan(sql), "step 0 IndexUnion"); }

    // `sql` over `t` answers as its walk does, and says it is a union.
    void SameAsItsWalk(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        ASSERT_EQ(reply, Run(sql + " PLAN STRICT (ACCESS t SCAN)")) << sql;
        ASSERT_EQ(reply, Off(sql)) << sql;
    }

    // t: ids 1..12; v = 10 * id, indexed; w = id % 3 and x = id, on (w, x)
    // with x covered nowhere; k = id, unindexed; s = 's<id % 4>', indexed;
    // c = id % 5, its index covering k.
    void Small(const std::string& placement = "BTREE") {
        Ok("CREATE TABLE t (id int64 PRIMARY KEY, v int64, w int64, x int64, k int64, s "
           "varchar(16), c int64, n int64 NULL) " + placement);
        Ok("CREATE INDEX t_v ON t (v)");
        Ok("CREATE INDEX t_wx ON t (w, x)");
        Ok("CREATE INDEX t_s ON t (s)");
        Ok("CREATE INDEX t_c ON t (c) COVERING (k)");
        for (int id = 1; id <= 12; ++id) Ok(Row(id));
    }
    static std::string Row(int id) {
        const std::string i = std::to_string(id);
        return "INSERT INTO t VALUES (" + i + ", " + i + "0, " + std::to_string(id % 3) + ", " + i +
               ", " + i + ", 's" + std::to_string(id % 4) + "', " + std::to_string(id % 5) +
               ", NULL)";
    }

    HookedStore store_;
    std::unique_ptr<txn::LockTable> locks_;  // outlives `txns_`, which releases into it
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> txns_;
    std::optional<CommandDispatcher> on_;
    std::optional<CommandDispatcher> off_;
};

// ---- Which `OR`s take the arm ----------------------------------------------

TEST_F(IndexUnionTest, EveryBranchByItsOwnStructure) {
    Small();
    const std::string plan = Plan("SELECT id FROM t WHERE v = 50 OR id = 7");
    EXPECT_TRUE(Has(plan, "step 0 IndexUnion t")) << plan;
    EXPECT_TRUE(Has(plan, "branch 0 index_probe index=")) << plan;
    EXPECT_TRUE(Has(plan, "branch 1 tuple_keys=1")) << plan;
    EXPECT_TRUE(Has(plan, "filter bool (0:0.1 = 50 OR 0:0.0 = 7)")) << plan;
    EXPECT_TRUE(Has(plan, "index_scanned=1 index_resolved=2")) << plan;
    EXPECT_TRUE(Has(plan, "branch 0 reads=2 index_scanned=1 resolved=1")) << plan;
    EXPECT_TRUE(Has(plan, "branch 1 reads=1 index_scanned=0 resolved=1")) << plan;
    EXPECT_FALSE(Has(plan, "union_declined")) << plan;
    EXPECT_EQ(Run("SELECT id FROM t WHERE v = 50 OR id = 7"), "id\\n5\\n7");

    for (const char* where : {
             "v = 50 OR v = 60 OR id = 7",
             "v IN (50, 60) OR id IN (7, 9)",
             "v BETWEEN 20 AND 40 OR id BETWEEN 9 AND 11",
             "v > 20 AND v < 50 OR id > 9 AND id < 12",
             "w = 1 AND x BETWEEN 2 AND 9 OR s = 's2'",
             "w = 1 OR w = 2 AND x = 8",
             "(v = 10 OR id = 3) OR (s = 's1' OR w = 0)",  // an OR under the root is the root's
             "v = 50 AND (k = 5 OR n IS NULL) OR id = 7",  // a nested one is the residual's
             "v = 50 AND s LIKE 's%' OR id = 7 AND k != 8",
             "id = 7 OR id BETWEEN 9 AND 11",  // the tuple key alone
             "c = 1 OR v = 30",                // one index of the two covers
             "k = 5 AND (v = 50 OR id = 7)",   // a conjunct beside it
             "x = 7 AND (w = 1 OR id = 5)",    // and one a branch's index goes on with
             "NOT (v != 50 AND id != 7)",
         }) {
        const std::string sql = std::string("SELECT * FROM t WHERE ") + where;
        EXPECT_TRUE(Unions(sql)) << Plan(sql);
        SameAsItsWalk(sql);
    }
    EXPECT_TRUE(Has(Plan("SELECT id FROM t WHERE x = 7 AND (w = 1 OR id = 5)"),
                    "branch 0 reads=2 index_scanned=1"));
    // A heap's range on the tuple key is its Keystone index's.
    Ok("DROP TABLE t");
    Small("HEAP");
    const std::string heap = "SELECT id FROM t WHERE v = 50 OR id BETWEEN 9 AND 11";
    EXPECT_TRUE(Has(Plan(heap), "branch 1 index_range index=")) << Plan(heap);
    SameAsItsWalk(heap + " ORDER BY id");
}

TEST_F(IndexUnionTest, OneBranchWithoutAStructureWalks) {
    Small();
    for (const char* where : {
             "v = 50 OR k = 7",
             "v = 50 OR x = 7",                // not its index's first column
             "v = 50 OR id > 7",               // open at an end
             "v = 50 OR v > 100",
             "v = 50 OR n IS NULL",
             "v = 50 OR s LIKE 's1%'",
             "v = 50 OR v = x",
             "v = 50 OR id != 7",
             "id = 1 OR id = 2 OR id = 3 OR id = 4 OR v = 1 OR v = 2 OR v = 3 OR v = 4 OR v = 5",
         }) {
        const std::string sql = std::string("SELECT id FROM t WHERE ") + where;
        EXPECT_TRUE(Has(Plan(sql), "step 0 ") && !Unions(sql)) << Plan(sql);
        SameAsItsWalk(sql);
    }
    const std::string block = "SELECT id FROM t WHERE v = 50 OR EXISTS (SELECT id FROM t WHERE id = 3)";
    EXPECT_FALSE(Unions(block)) << Plan(block);
    EXPECT_EQ(Run(block), Off(block));
    // One conjunct of two is enough, and a branch more is one too many.
    EXPECT_TRUE(Unions("SELECT id FROM t WHERE (v = 50 OR k = 7) AND (v = 50 OR id = 7)"));
    EXPECT_TRUE(Unions("SELECT id FROM t WHERE id = 1 OR id = 2 OR id = 3 OR id = 4 OR v = 1 OR "
                       "v = 2 OR v = 3 OR v = 4"));
}

// R6: it replaces a whole walk and nothing else.
TEST_F(IndexUnionTest, AnyOtherArmStandsBeforeIt) {
    Small();
    const auto arm = [&](const std::string& where, const std::string& kind) {
        const std::string plan = Plan("SELECT id FROM t WHERE " + where);
        EXPECT_TRUE(Has(plan, "step 0 " + kind + " t")) << where << plan;
    };
    arm("id = 5 AND (v = 50 OR id = 7)", "Lookup");
    arm("s = 's1' AND (v = 50 OR id = 7)", "IndexProbe");
    arm("id > 3 AND (v = 50 OR id = 7)", "Range");
    arm("(v = 50 AND k = 5) OR (v = 50 AND k = 6)", "IndexProbe");  // drawn from the branches
    arm("id IN (5, 7)", "Lookup");
}

TEST_F(IndexUnionTest, TheDrivingStepOfTheOutermostBlockAlone) {
    Small();
    Ok("CREATE TABLE u (id int64, tid int64) BTREE");
    for (int i = 1; i <= 6; ++i) {
        Ok("INSERT INTO u VALUES (" + std::to_string(i) + ", " + std::to_string(2 * i) + ")");
    }
    const std::string join =
        "SELECT t.id, u.id FROM t JOIN u ON u.id = t.w WHERE t.v = 50 OR t.id = 7 OR t.id = 8";
    EXPECT_TRUE(Has(Plan(join), "step 0 IndexUnion t")) << Plan(join);
    EXPECT_EQ(Run(join), Off(join));
    // An inner step, and a block opened once an outer row.
    const std::string inner = "SELECT u.id, t.id FROM u JOIN t ON t.k = u.tid WHERE u.id > 2 AND "
                              "(t.v = 60 OR t.id = 8) PLAN (ORDER (u, t))";
    EXPECT_FALSE(Has(Plan(inner), "IndexUnion")) << Plan(inner);
    EXPECT_EQ(Run(inner), Off(inner));
    const std::string block = "SELECT id FROM u WHERE EXISTS (SELECT id FROM t WHERE t.k = u.tid "
                              "AND (t.v = 60 OR t.id = 8))";
    EXPECT_FALSE(Has(Plan(block), "IndexUnion")) << Plan(block);
    EXPECT_EQ(Run(block), "id\\n3\\n4");
}

// The arm is the shape's, and a branch's emptiness the bind's (R5).
TEST_F(IndexUnionTest, NoValueDecidesTheArm) {
    Small();
    for (const char* where : {
             "v = NULL OR id = 7",
             "v = 70 OR id = -3",
             "v = 70 OR id = 0",
             "v = 70 OR id = 9223372036854775807",
             "v = 70 OR id IN (NULL, -1)",
             "v IN (NULL, NULL) OR id = 7",
             "v = 70 OR id BETWEEN 9 AND 3",
             "v = 70 OR id BETWEEN -9 AND 2",
             "v = 70 OR id > 9223372036854775806 AND id <= 9223372036854775807",
             "v = 70 OR id > 2 AND id < 3",
             "v BETWEEN 90 AND 20 OR id = 7",
             "v = 50 AND v = 60 OR id = 7",
             "id = 5 AND id = 6 OR v = 70",
             "v > 1 AND v < 1 OR id = 7",
         }) {
        const std::string sql = std::string("SELECT id FROM t WHERE ") + where;
        EXPECT_TRUE(Unions(sql)) << Plan(sql);
        SameAsItsWalk(sql);
    }
    const std::string none = Plan("SELECT id FROM t WHERE v = NULL OR id = -1");
    EXPECT_TRUE(Has(none, "branch 0 empty")) << none;
    EXPECT_TRUE(Has(none, "branch 1 empty")) << none;
    EXPECT_TRUE(Has(none, "examined=0")) << none;
    // Nor does a contradiction on a column no structure enters give a branch one.
    EXPECT_FALSE(Unions("SELECT id FROM t WHERE k = 1 AND k = 2 OR id = 7"));
    EXPECT_FALSE(Unions("SELECT id FROM t WHERE k = 1 AND k = 1 OR id = 7"));
}

// An embedded primary key's prefix is a window of leaves, its whole one key.
TEST_F(IndexUnionTest, AnEmbeddedKeysWindowIsABranch) {
    Ok("CREATE TABLE t (a int32, b int16, v int64, PRIMARY KEY (a, b)) BTREE");
    Ok("CREATE INDEX t_v ON t (v)");
    for (int i = 0; i < 40; ++i) {
        Ok("INSERT INTO t VALUES (" + std::to_string(i / 8) + ", " + std::to_string(i % 8) + ", " +
           std::to_string(i) + ")");
    }
    for (const char* where : {"a = 2 OR v = 3", "a = 2 AND b = 5 OR v = 3",
                              "a BETWEEN 1 AND 2 OR v = 39", "a = 1 AND b BETWEEN 2 AND 4 OR v = 0"}) {
        const std::string sql = std::string("SELECT * FROM t WHERE ") + where;
        EXPECT_TRUE(Unions(sql)) << Plan(sql);
        SameAsItsWalk(sql);
        for (const char* tail : {" ORDER BY a, b LIMIT 3", " ORDER BY a DESC, b DESC LIMIT 3"}) {
            EXPECT_FALSE(Has(Plan(sql + tail), "\\nsort ")) << Plan(sql + tail);
            SameAsItsWalk(sql + tail);
        }
    }
    EXPECT_TRUE(Has(Plan("SELECT * FROM t WHERE a = 2 OR v = 3"), "branch 0 tuple_key_range="));
}

// ---- The order ---------------------------------------------------------------

TEST_F(IndexUnionTest, ATupleKeyOrderNeedsNoSortEitherWay) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Small(placement);
        const bool btree = std::string(placement) == "BTREE";
        for (const char* tail : {" ORDER BY id", " ORDER BY id LIMIT 3", " ORDER BY id DESC LIMIT 3",
                                 " ORDER BY id DESC LIMIT 2 OFFSET 2", " ORDER BY id DESC"}) {
            const std::string sql =
                std::string("SELECT id, v FROM t WHERE v BETWEEN 20 AND 60 OR s = 's3'") + tail;
            EXPECT_TRUE(Unions(sql)) << Plan(sql);
            const bool sorted = !btree || std::string(tail) == " ORDER BY id DESC";
            EXPECT_EQ(Has(Plan(sql), "\\nsort "), sorted) << Plan(sql);
            SameAsItsWalk(sql);
        }
        Ok("DROP TABLE t");
    }
}

// A LIMIT with no sort left stops the descents, not the collection (Q5).
TEST_F(IndexUnionTest, ALimitStopsTheDescents) {
    Small();
    const std::string plan = Plan("SELECT id FROM t WHERE v BETWEEN 10 AND 90 OR s = 's1' LIMIT 2");
    EXPECT_TRUE(Has(plan, "index_scanned=12 index_resolved=2")) << plan;
}

// ---- H1: the answer ----------------------------------------------------------

// R2: a row two branches name, by entries live and stale, is answered once.
TEST_F(IndexUnionTest, ARowTwoBranchesNameIsAnsweredOnce) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Small(placement);
        EXPECT_EQ(Run("SELECT id FROM t WHERE v = 50 OR s = 's1' AND id < 6 OR id = 5 ORDER BY id"),
                  "id\\n1\\n5");
        Ok("UPDATE t SET v = 70 WHERE id = 5");       // leaves 50 -> 5
        Ok("UPDATE t SET v = 71 WHERE id = 7");       // leaves 70 -> 7
        Ok("UPDATE t SET v = 70 WHERE id = 7");       // and comes back to it
        Ok("DELETE FROM t WHERE id = 3");
        Ok("INSERT INTO t VALUES (3, 50, 0, 3, 3, 's1', 3, NULL)");  // another row at key 3
        Ok("DELETE FROM t WHERE id = 9");
        for (const char* where : {"v = 50 OR v = 70", "v = 50 OR id = 5 OR id = 3", "v = 30 OR s = 's3'",
                                  "v = 90 OR id = 9", "v = 70 OR s = 's1'",
                                  "v = 30 OR id BETWEEN 2 AND 9"}) {
            SameAsItsWalk(std::string("SELECT id, v, s FROM t WHERE ") + where + " ORDER BY id");
        }
        // The stale entry 50 -> 5 is subtracted by the residual, not by the plan.
        EXPECT_EQ(Run("SELECT id FROM t WHERE v = 50 OR id = 12 ORDER BY id"), "id\\n3\\n12");
        Ok("DROP TABLE t");
    }
}

// A covering index's entry judges its row by the conjuncts beside the `OR`
// alone, and a row it filters may still pass by another branch.
TEST_F(IndexUnionTest, ACoveringFilterReadsNoBranch) {
    Small();
    const std::string sql = "SELECT id FROM t WHERE k > 5 AND (c = 1 OR v IN (10, 60, 110))";
    const std::string plan = Plan(sql);
    EXPECT_TRUE(Unions(sql)) << plan;
    // Row 1 fails by `c`'s entry and is resolved by `v`'s.
    EXPECT_TRUE(Has(plan, "index_filtered=1")) << plan;
    EXPECT_TRUE(Has(plan, "index_resolved=3")) << plan;
    const std::string filtered = Plan("SELECT id FROM t WHERE k > 5 AND (c = 1 OR v = 70)");
    EXPECT_TRUE(Has(filtered, "index_filtered=1")) << filtered;
    EXPECT_EQ(Run(sql), "id\\n6\\n11");
    SameAsItsWalk(sql);
    // The first entry is stale and fails; the row's own passes.
    Ok("UPDATE t SET k = 50 WHERE id = 1");
    EXPECT_EQ(Run(sql), "id\\n1\\n6\\n11");
    SameAsItsWalk(sql);
}

// Random `OR`s over indexed and other columns while the rows move: the union,
// its walk and `indexes = off`, in autocommit and under an older snapshot.
TEST_F(IndexUnionTest, ItAnswersAsItsWalkWhileTheRowsMove) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        std::mt19937 rng(20261230);
        const auto pick = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
        const auto num = [&](int n) { return std::to_string(pick(n)); };
        Small(placement);
        const auto leaf = [&]() -> std::string {
            const std::string a = num(16);
            const std::string b = num(16);
            switch (pick(12)) {
                case 0: return "id = " + a;
                case 1: return "id IN (" + a + ", " + b + ", 3)";
                case 2: return "id BETWEEN " + a + " AND " + b;
                case 3: return "v = " + a + "0";
                case 4: return "v IN (" + a + "0, " + b + "0)";
                case 5: return "v > " + a + "0 AND v < " + b + "0";
                case 6: return "w = " + num(3) + " AND x BETWEEN " + a + " AND " + b;
                case 7: return "w = " + num(3) + " AND x = " + a;
                case 8: return "s = 's" + num(5) + "'";
                case 9: return "c = " + num(5) + " AND k > " + a;
                case 10: return "c IN (" + num(5) + ", " + num(5) + ")";
                default: return pick(4) == 0 ? "k = " + a : "v = " + a + "0 AND k = " + b;
            }
        };
        const auto where = [&] {
            std::string out = "(" + leaf() + ")";
            for (int more = 1 + pick(3); more > 0; --more) out += " OR (" + leaf() + ")";
            return pick(4) == 0 ? "k > " + num(8) + " AND (" + out + ")" : out;
        };
        const std::vector<std::string> tails = {" ORDER BY id", " ORDER BY id DESC LIMIT 3",
                                                " ORDER BY id LIMIT 2", " ORDER BY v, id"};
        int unions = 0;
        int moved = 0;  // replies the older snapshot and the newer disagree on
        for (int round = 0; round < 60; ++round) {
            Session older;
            const std::string began = In(older, "BEGIN ISOLATION LEVEL REPEATABLE READ");
            ASSERT_NE(began.rfind("ERR", 0), 0u) << began;
            In(older, "SELECT id FROM t WHERE id = 1");  // the snapshot
            for (int i = 0; i < 6; ++i) {
                const std::string id = std::to_string(1 + pick(15));
                switch (pick(7)) {
                    case 6: Run("UPDATE t SET id = " + num(16) + " WHERE id = " + id); break;  // a btree's
                    case 0: Run("DELETE FROM t WHERE id = " + id); break;
                    case 1: Run(Row(std::stoi(id))); break;  // refused where the row stands
                    case 2: Ok("UPDATE t SET v = " + num(16) + "0 WHERE id = " + id); break;
                    case 3: Ok("UPDATE t SET w = " + num(3) + ", x = " + num(16) + " WHERE id = " + id); break;
                    case 4: Ok("UPDATE t SET c = " + num(5) + ", k = " + num(16) + " WHERE id = " + id); break;
                    default: Ok("UPDATE t SET s = 's" + num(5) + "' WHERE id = " + id);
                }
            }
            for (int i = 0; i < 12; ++i) {
                std::string sql = "SELECT * FROM t WHERE " + where();
                // A heap's walk is in no key's order.
                if (std::string(placement) == "HEAP" || pick(2) == 0) {
                    sql += tails[static_cast<std::size_t>(pick(static_cast<int>(tails.size())))];
                }
                unions += Unions(sql);
                SameAsItsWalk(sql);
                if (HasFatalFailure()) return;
                const std::string then = In(older, sql);
                ASSERT_NE(then.rfind("ERR", 0), 0u) << then;
                ASSERT_EQ(then, In(older, sql + " PLAN STRICT (ACCESS t SCAN)"))
                    << placement << sql;
                moved += then != Run(sql);
            }
            In(older, "COMMIT");
        }
        EXPECT_GT(unions, 400) << placement;
        EXPECT_GT(moved, 100) << placement;
        Ok("DROP TABLE t");
    }
}

// The same against truth computed outside the engine, over every type an index
// takes (`where_model.hpp`).
class IndexUnionModelTest : public WhereModelTest {};

TEST_F(IndexUnionModelTest, ItAnswersAsTheModel) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(5150);
        Load(model, placement);
        int indexed = 0;
        for (std::size_t c = 2; c < kTypes.size() * 2; c += 2) {
            indexed += Local("CREATE INDEX d_" + Model::Column(c) + " ON d (" + Model::Column(c) + ")")
                           .rfind("ERR", 0) != 0;
        }
        ASSERT_GT(indexed, 9);
        int unions = 0;
        for (int i = 0; i < 4000; ++i) {
            const Model::Tree x = model.OnOneColumn("").tree;
            const Model::Tree y = model.OnOneColumn("").tree;
            const Model::Tree tree = Model::Join(true, {x, y});
            const std::string sql = "SELECT id FROM d WHERE " + tree.text + " ORDER BY id";
            if (!Has(Local("ANALYZE " + sql), "IndexUnion")) continue;
            ++unions;
            ASSERT_EQ(Local(sql), Model::Ids(tree)) << placement << sql;
        }
        EXPECT_GT(unions, 150) << placement;
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

// PLAN-AG-001-S2, against the same truth: a composite index's second column,
// of each type, tested on the entry by the collection, the ordered run, the
// step that stops and a write's collection.
TEST_F(IndexUnionModelTest, AnEntrysTestAnswersAsTheModel) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Model model(6170);
        Load(model, placement);
        for (std::size_t c = 0; c < kTypes.size() * 2; c += 2) {
            if (!kTypes[c / 2].ordered) continue;
            const std::string column = Model::Column(c);
            Ok("CREATE INDEX d_two ON d (mark, " + column + ")");
            int filtered = 0;
            for (int tries = 0, asked = 0; asked < 60 && tries < 20000; ++tries) {
                const Model::Tree tree = model.OnOneColumn("").tree;
                if (tree.text.rfind(column + " ", 0) != 0) continue;
                ++asked;
                const std::string where = "mark = 0 AND " + tree.text;
                const std::string sql = "SELECT id FROM d WHERE " + where;
                const std::string want = Model::Ids(tree);
                filtered += Has(Local("ANALYZE " + sql), "index_filtered=");
                ASSERT_EQ(Local(sql + " ORDER BY id"), want) << placement << sql;
                ASSERT_EQ(Sorted(Local(sql + " ORDER BY " + column + " LIMIT 100")), Sorted(want))
                    << placement << sql;
                ASSERT_EQ(Local("SELECT id FROM e WHERE id = 1 AND EXISTS (" + sql + ")"),
                          Model::Count(tree) > 0 ? "id\\n1" : "id")
                    << placement << sql;
                ASSERT_EQ(Local("UPDATE d SET mark = 0 WHERE " + where),
                          "UPDATED " + std::to_string(Model::Count(tree)))
                    << placement << sql;
            }
            EXPECT_GT(filtered, 10) << placement << " " << kTypes[c / 2].name;
            Ok("DROP INDEX d_two");
        }
        Ok("DROP TABLE d");
        Ok("DROP TABLE e");
    }
}

// A writer between two branches' collections: the row leaves the branch not
// yet read for the one already read, and the view says which version answers.
TEST_F(IndexUnionTest, AWriterBetweenTwoCollectionsLosesNoRow) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        Small(placement);
        const std::string root = Run("SELECT root_page FROM sys.indexes WHERE name = 't_s'");
        const PageId second = static_cast<PageId>(std::stoul(root.substr(root.find("\\n") + 2)));
        // Row 5 is v = 50, s = 's1'. Row 6 is v = 60, s = 's2'.
        for (const auto& [write, where] : {
                 std::pair<const char*, const char*>{
                     "UPDATE t SET v = 990, s = 's9' WHERE id = 6", "v = 990 OR s = 's2'"},
                 {"DELETE FROM t WHERE id = 10", "v = 40 OR s = 's2'"},
                 {"UPDATE t SET s = 's2', v = 1 WHERE id = 4", "v = 40 OR s = 's2'"},
             }) {
            const std::string sql =
                std::string("SELECT id, v, s FROM t WHERE ") + where + " ORDER BY id";
            const std::string before = Run(sql);
            Session writer;
            std::string wrote;
            store_.BeforeNextRead(second, [&] { wrote = In(writer, write); });
            EXPECT_EQ(Run(sql), before) << placement << write;
            EXPECT_FALSE(store_.pending()) << "the second branch was never read";
            EXPECT_NE(wrote.rfind("ERR", 0), 0u) << wrote;
            EXPECT_NE(Run(sql), before) << write;
            SameAsItsWalk(sql);
        }
        Ok("DROP TABLE t");
    }
}

// ---- H5: a write by the union leaves what its walk leaves ---------------------

// Random writes and locking reads while the rows move, each run by the union
// and by its walk in a transaction taken back, then once more and kept: the
// reply, the rows, the row units held, and what the indexes answer after.
TEST_F(IndexUnionTest, AWriteLeavesWhatItsWalkLeaves) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        std::mt19937 rng(20261231);
        const auto pick = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
        const auto num = [&](int n) { return std::to_string(pick(n)); };
        Small(placement);
        const std::string inserted = Run("INSERT INTO t VALUES (15, 0, 0, 0, 0, 's0', 0, NULL)");
        const auto oid = static_cast<catalog::Oid>(
            std::stoull(inserted.substr(inserted.find("oid=") + 4)));
        const auto branch = [&]() -> std::string {
            switch (pick(8)) {
                case 0: return "id = " + num(16);
                case 1: return "id IN (" + num(16) + ", " + num(16) + ")";
                case 2: return "id BETWEEN " + num(16) + " AND " + num(16);
                case 3: return "v IN (" + num(16) + "0, " + num(16) + "0)";
                case 4: return "v BETWEEN " + num(16) + "0 AND " + num(16) + "0";
                case 5: return "w = " + num(3) + " AND x < " + num(16);
                case 6: return "s = 's" + num(5) + "' AND k > " + num(12);
                default: return "c = " + num(5);
            }
        };
        // What a run of `sql` answers, leaves and holds.
        const auto outcome = [&](const std::string& sql, bool keep) {
            Session s;
            In(s, "BEGIN");
            std::string out = In(s, sql);
            EXPECT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
            const txn::LockHoldings& held = s.transaction()->borrows();
            out += "\nheld " + std::to_string(held.size());
            for (std::uint64_t id = 0; id <= 20; ++id) {
                const txn::LockKey unit = txn::LockKey::Tuple(oid, id);
                if (!held.Holds(unit)) continue;
                out += " " + std::to_string(id) +
                       (held.HoldsAt(unit, txn::LockMode::kExclusive) ? "X" : "U");
            }
            out += "\n" + In(s, "SELECT * FROM t ORDER BY id PLAN STRICT (ACCESS t SCAN)");
            In(s, keep ? "COMMIT" : "ROLLBACK");
            return out;
        };
        int unions = 0;
        int wrote = 0;
        for (int round = 0; round < 400; ++round) {
            std::string where = "(" + branch() + ") OR (" + branch() + ")";
            if (pick(3) == 0) where += " OR (" + branch() + ")";
            if (pick(4) == 0) where = "k != " + num(16) + " AND (" + where + ")";
            const std::string sets[] = {
                "v = v + 10", "s = 's" + num(5) + "'", "w = " + num(3) + ", x = x + 1",
                "c = " + num(5) + ", k = k + 1"};
            const int form = pick(8);
            const std::string head = form == 0   ? "DELETE FROM t WHERE "
                                     : form == 1 ? "SELECT id, v FROM t WHERE "
                                                 : "UPDATE t SET " + sets[pick(4)] + " WHERE ";
            const std::string sql = head + where;
            if (form == 1) {  // a locking read takes no plan (I11a)
                const std::string want = Run("SELECT id, v FROM t WHERE " + where +
                                             " ORDER BY id PLAN STRICT (ACCESS t SCAN)");
                Session s;
                In(s, "BEGIN");
                ASSERT_EQ(In(s, sql + " FOR UPDATE"), want) << placement << sql;
                In(s, "ROLLBACK");
                continue;
            }
            const std::string plan = outcome("ANALYZE " + sql, /*keep=*/false);
            unions += Has(plan, "write IndexUnion t");
            const std::string walked = outcome(sql + " PLAN STRICT (ACCESS t SCAN)", false);
            ASSERT_EQ(outcome(sql, true), walked) << placement << sql;
            wrote += !Has(walked, "ED 0");
            // The indexes the kept run maintained.
            for (const std::string& read :
                 {"v IN (" + num(16) + "0, " + num(16) + "0)", "s = 's" + num(5) + "'",
                  "w = " + num(3), "c = " + num(5)}) {
                SameAsItsWalk("SELECT * FROM t WHERE " + read + " ORDER BY id");
            }
            if (HasFatalFailure()) return;
            for (int i = 0; i < 2; ++i) Run(Row(1 + pick(15)));  // refused where a row stands
        }
        EXPECT_GT(unions, 250) << placement;
        EXPECT_GT(wrote, 200) << placement;
        Ok("DROP TABLE t");
    }
}

// A writer that commits between two branches' collections moves its row from the
// branch not yet read to the one already read: the statement's view still sees
// the version the second branch names, so the row is met there and refused
// first-updater-wins, as the walk refuses it, and never passed over.
TEST_F(IndexUnionTest, AWriterBetweenTwoCollectionsOfAWriteIsMet) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        for (const std::string head : {"UPDATE t SET k = 77", "DELETE FROM t"}) {
            Small(placement);
            const std::string root = Run("SELECT root_page FROM sys.indexes WHERE name = 't_s'");
            const PageId second = static_cast<PageId>(std::stoul(root.substr(root.find("\\n") + 2)));
            const std::string before = Run("SELECT * FROM t WHERE id != 6 ORDER BY id");
            Session writer;
            std::string wrote;
            store_.BeforeNextRead(second, [&] {
                wrote = off_->Dispatch("UPDATE t SET v = 990, s = 's9' WHERE id = 6", &writer).response;
            });
            const std::string reply = Run(head + " WHERE v = 990 OR s = 's2'");
            EXPECT_FALSE(store_.pending()) << "the second branch was never read";
            EXPECT_EQ(wrote, "UPDATED 1");
            EXPECT_EQ(reply.rfind("ERR TXN_CONFLICT", 0), 0u) << placement << head << " -> " << reply;
            EXPECT_EQ(Run("SELECT * FROM t WHERE id != 6 ORDER BY id"), before) << reply;
            Ok("DROP TABLE t");
        }
    }
}

// A key range's delete-marked slots are a write's too: the row deleted since is
// one the statement's view sees, and is refused as the walk refuses it.
TEST_F(IndexUnionTest, AWriteMeetsARowDeletedSinceInsideItsKeyRange) {
    for (const char* placement : {"BTREE", "HEAP"}) {
        for (const std::string plan : {"", " PLAN STRICT (ACCESS t SCAN)"}) {
            Small(placement);
            Session s;
            In(s, "BEGIN ISOLATION LEVEL REPEATABLE READ");
            In(s, "SELECT id FROM t WHERE id = 1");
            EXPECT_EQ(Run("DELETE FROM t WHERE id = 10"), "DELETED 1");
            const std::string reply =
                In(s, "UPDATE t SET k = 77 WHERE v = 50 OR id BETWEEN 9 AND 11" + plan);
            EXPECT_EQ(reply.rfind("ERR TXN_CONFLICT", 0), 0u) << placement << plan << reply;
            In(s, "ROLLBACK");
            Ok("DROP TABLE t");
        }
    }
}

// R7 on a write: a use a branch's index, and the row two name is the first's.
TEST_F(IndexUnionTest, AWritesBranchesCountTheirUses) {
    Small();
    const auto uses = [&](const std::string& name) {
        return Run("SELECT probes, ranges, entries_scanned, rows_resolved FROM sys.indexes WHERE "
                   "name = '" + name + "'");
    };
    EXPECT_EQ(Run("UPDATE t SET k = 0 WHERE v BETWEEN 50 AND 60 OR s = 's1' OR id = 7"), "UPDATED 5");
    EXPECT_TRUE(Has(uses("t_v"), "\\n0,1,2,2")) << uses("t_v");
    EXPECT_TRUE(Has(uses("t_s"), "\\n1,0,3,2")) << uses("t_s");
}

// ---- The cap (R5) and the other declines -------------------------------------

class IndexUnionCapTest : public IndexUnionTest {
protected:
    static constexpr int kRows = 6000;
    void Load() {
        Ok("CREATE TABLE t (id int64 PRIMARY KEY, v int64, w int64) BTREE");
        for (int from = 1; from <= kRows; from += 500) {
            std::string sql = "INSERT INTO t VALUES ";
            for (int id = from; id < from + 500; ++id) {
                const std::string i = std::to_string(id);
                sql += (id == from ? "(" : ", (") + i + ", " + i + ", " + std::to_string(id % 7) + ")";
            }
            Ok(sql);
        }
        Ok("CREATE INDEX t_v ON t (v)");
        Ok("CREATE INDEX t_w ON t (w)");
    }
    static std::string Upto(int n) { return "v BETWEEN 1 AND " + std::to_string(n); }
};

TEST_F(IndexUnionCapTest, PastTheCapTheStepWalks) {
    Load();
    // A read each: the pair of bounds, the entries, the tuple key.
    const int most = static_cast<int>(exec::kMaxUnionReads) - 2;
    const std::string held = "SELECT id FROM t WHERE " + Upto(most) + " OR id = 5000";
    std::string plan = Plan(held);
    EXPECT_FALSE(Has(plan, "union_declined")) << plan;
    EXPECT_TRUE(Has(plan, "examined=" + std::to_string(most + 1))) << plan;
    SameAsItsWalk(held);

    const std::string past = "SELECT id FROM t WHERE " + Upto(most + 1) + " OR id = 5000";
    plan = Plan(past);
    EXPECT_TRUE(Has(plan, "step 0 IndexUnion t")) << plan;
    EXPECT_TRUE(Has(plan, "union_declined=1")) << plan;
    EXPECT_TRUE(Has(plan, "examined=6000")) << plan;
    SameAsItsWalk(past);

    // By leaves, by the second branch, by two indexes, and by a list, whose
    // every value asked for is a read beside its entry.
    std::string list = "1";
    for (int i = 2; i <= 2100; ++i) list += ", " + std::to_string(i);
    for (const std::string& where :
         {std::string("id BETWEEN 1 AND 5000 OR v = 3"),
          std::string("v = 3 OR id BETWEEN 1 AND 5000"),
          Upto(3000) + " OR w BETWEEN 0 AND 3",
          "v IN (" + list + ") OR id = 5000"}) {
        const std::string sql = "SELECT id FROM t WHERE " + where;
        EXPECT_TRUE(Has(Plan(sql), "union_declined=1")) << Plan(sql);
        SameAsItsWalk(sql);
    }
}

// R4 `[quiet-wrong]`: the sort dropped over the union stands over its decline.
TEST_F(IndexUnionCapTest, ADeclineKeepsTheOrder) {
    Load();
    for (const char* tail : {"", " ORDER BY id", " ORDER BY id LIMIT 5", " ORDER BY id DESC LIMIT 5"}) {
        const std::string sql =
            "SELECT id FROM t WHERE (" + Upto(5500) + " OR w = 3)" + std::string(tail);
        const std::string plan = Plan(sql);
        EXPECT_TRUE(Has(plan, "union_declined=1")) << plan;
        EXPECT_FALSE(Has(plan, "\\nsort ")) << plan;
        SameAsItsWalk(sql);
    }
    // The reverse walk, which stops at its fifth match.
    const std::string plan =
        Plan("SELECT id FROM t WHERE " + Upto(5500) + " OR w = 3 ORDER BY id DESC LIMIT 5");
    EXPECT_TRUE(Has(plan, " order=tuple_key_desc")) << plan;
    EXPECT_FALSE(Has(plan, "examined=6000")) << plan;
}

TEST_F(IndexUnionTest, IndexesOffDeclinesItWhole) {
    Small();
    for (const char* where : {"v = 50 OR id = 7", "id = 7 OR id BETWEEN 9 AND 11"}) {
        const std::string sql = std::string("SELECT id FROM t WHERE ") + where;
        const std::string plan = Off("ANALYZE " + sql);
        EXPECT_TRUE(Has(plan, "step 0 IndexUnion t")) << plan;  // the plan is the catalog's
        EXPECT_TRUE(Has(plan, "union_declined=1")) << plan;
        EXPECT_TRUE(Has(plan, "index_resolved") == false) << plan;
    }
}

TEST_F(IndexUnionTest, ADroppedIndexTakesTheArmWithIt) {
    Small();
    const std::string sql = "SELECT id FROM t WHERE v = 50 OR id = 7";
    EXPECT_TRUE(Unions(sql));
    Ok("DROP INDEX t_v");
    EXPECT_FALSE(Unions(sql));
    EXPECT_EQ(Run(sql), "id\\n5\\n7");
}

// ---- What the plans and the views say ------------------------------------------

TEST_F(IndexUnionTest, ThePinsItMeetsAndDeclines) {
    Small();
    const std::string sql = "SELECT id FROM t WHERE v = 50 OR id = 7 ";
    const std::string plan = Plan(sql);
    EXPECT_TRUE(Has(plan, "plan_clause=PLAN (ACCESS t INDEX)")) << plan;
    const auto arm = [&](const std::string& access) {
        const std::string out = Run("ANALYZE " + sql + "PLAN STRICT (ACCESS t " + access + ")");
        return Has(out, "step 0 IndexUnion t") ? "union" : Has(out, "step 0 ") ? "other" : "unmet";
    };
    EXPECT_STREQ(arm("INDEX"), "union");
    EXPECT_STREQ(arm("NOT CABIN"), "union");
    EXPECT_STREQ(arm("INDEX t_v"), "unmet");
    EXPECT_STREQ(arm("INDEX (PROBE)"), "unmet");
    EXPECT_STREQ(arm("TUPLE_KEY"), "unmet");
    EXPECT_STREQ(arm("SCAN"), "other");
    EXPECT_STREQ(arm("NOT INDEX"), "other");
    EXPECT_STREQ(arm("NOT TUPLE_KEY"), "other");  // `id = 7` needs the class
    EXPECT_TRUE(Has(Run("ANALYZE SELECT id FROM t WHERE v = 50 OR s = 's1' PLAN STRICT (ACCESS t "
                        "NOT TUPLE_KEY)"),
                    "step 0 IndexUnion t"));
}

// A template's plan is chosen over placeholders and holds for every call.
TEST_F(IndexUnionTest, ATemplateIsRegisteredOnTheUnion) {
    Small();
    Ok("CREATE TEMPLATE q (a int64, b int64, c int64) AS SELECT id, v FROM t WHERE v > $a AND v "
       "< $b OR id = $c; END");
    EXPECT_TRUE(Has(Run("SELECT * FROM sys.templates"), "ACCESS t INDEX"))
        << Run("SELECT * FROM sys.templates");
    EXPECT_TRUE(Has(Run("CALL q(10, 40, 7)"), "2,20")) << Run("CALL q(10, 40, 7)");
}

// R7: a use a branch's index, a declined collection's among them.
TEST_F(IndexUnionTest, EachBranchsIndexCountsItsUse) {
    Small();
    const auto uses = [&](const std::string& name) {
        return Run("SELECT probes, ranges, entries_scanned, rows_resolved FROM sys.indexes WHERE "
                   "name = '" + name + "'");
    };
    Run("SELECT id FROM t WHERE v = 50 OR s = 's1' OR id = 7");
    EXPECT_TRUE(Has(uses("t_v"), "\\n1,0,1,1")) << uses("t_v");
    // 's1' names rows 1, 5 and 9, and the first branch had resolved 5.
    EXPECT_TRUE(Has(uses("t_s"), "\\n1,0,3,2")) << uses("t_s");
    // A union that never opened used nothing: the counters' scratch is reused.
    Run("SELECT id FROM t WHERE v = 50 OR id = 7");
    EXPECT_TRUE(Has(uses("t_v"), "\\n2,0,2,2")) << uses("t_v");
    const std::string unopened = "SELECT id FROM t WHERE EXISTS (SELECT id FROM t WHERE id = 99) "
                                 "AND (s = 's1' OR id = 7)";
    EXPECT_TRUE(Unions(unopened)) << Plan(unopened);
    const std::string before = uses("t_s");
    EXPECT_EQ(Run(unopened), "id");
    EXPECT_EQ(uses("t_s"), before);
}

}  // namespace
}  // namespace kds::server
