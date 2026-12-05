#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "retire_keys.hpp"

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"

// BTREE-AB-001-S1 (`instructions/v3.6.0/workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md`,
// F1): with `pass_emptied_leaves` on, a `SELECT` walk passes a page every
// slot of which is retired after one pass over its slot directory. Such a
// page holds no row for any reader, so the switch changes work and never an
// answer; each cell runs one history on two instances, the switch on and
// off, and compares the replies byte for byte:
//   - whole walks, ordered walks, aggregates and residual filters over a
//     chain with emptied leaves at its head, middle and tail;
//   - a bounded walk whose range ends before emptied leaves stops at the
//     first leaf past its range (`range_stopped_early=1`, the same `pages=`),
//     the trap S0 named (census §0 item 5): the tail prune is asked of a
//     passed leaf;
//   - a join whose inner relation is walked into a capped build (JB6's
//     resumable prefix) over emptied leaves;
//   - a heap whose pages the slot release emptied, and an empty relation
//     (a page of no slot is not passed: the loop would not count it);
//   - `PageView::AllSlotsRetired` agrees with `TryReadTupleIn` slot by slot.
// Each walking cell also reads `ANALYZE`'s `passed=`, so a pass never taken
// cannot read as agreement.
// A walk that yields and resumes over emptied leaves is
// `walk_slice_rig_test.cpp`'s `EmptiedLeavesArePassedAcrossSlices`.

namespace kds::server {
namespace {

class Instance {
public:
    explicit Instance(bool pass_emptied, std::size_t join_build_max_rows =
                                             exec::kDefaultJoinBuildMaxRows) {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        EXPECT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        // The heap release judges under the lock family's fence (DD-R8).
        auto table = txn::LockTable::Create(/*core_count=*/1, /*max_locks_per_txn=*/65536);
        EXPECT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                     locks_.get());
        exec::Budget budget;
        budget.set_pass_emptied_leaves(pass_emptied);
        budget.set_join_build_max_rows(join_build_max_rows);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            budget, /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/false, /*cabins=*/nullptr, &*mgr_);
        dispatcher_->set_locks(locks_.get());
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }

    // `[first, last]` named, `a = id % 7`, five hundred rows a statement.
    void Load(const std::string& table, std::uint64_t first, std::uint64_t last) {
        for (std::uint64_t at = first; at <= last;) {
            std::string sql = "INSERT INTO " + table + " VALUES ";
            for (int k = 0; k < 500 && at <= last; ++k, ++at) {
                if (k != 0) sql += ", ";
                sql += "(" + std::to_string(at) + ", " + std::to_string(at % 7) + ")";
            }
            Ok(sql);
        }
    }

    // `[lo, hi]` deleted and retired: their slots keyless, their leaves left
    // in the chain (KG-520).
    void DeleteAndRetire(const std::string& table, std::uint64_t lo, std::uint64_t hi) {
        Ok("DELETE FROM " + table + " WHERE id BETWEEN " + std::to_string(lo) + " AND " +
           std::to_string(hi));
        EXPECT_EQ(testing_retire::RetireKeys(boot_->catalog, store_, /*wal=*/nullptr, table, lo, hi),
                  hi - lo + 1);
    }

    // The heap slot release run to its end: a heap's deleted rows' slots
    // freed (dead-flagged), as core 0's tick would.
    void ReleaseHeap() {
        for (int step = 0; step < 10000; ++step) {
            auto owed = dispatcher_->StepHeapRelease(64);
            ASSERT_TRUE(owed.ok()) << owed.status().message();
            if (!owed.value()) return;
        }
        FAIL() << "the heap release never finished";
    }

    // The leaves of `table`'s chain every slot of which is retired, each
    // checked slot by slot against `TryReadTupleIn`.
    std::size_t EmptiedLeaves(const std::string& table) {
        auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, table);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        auto first = btree::BtreeLeftmostLeaf(store_, access.value()->desc_page_id);
        EXPECT_TRUE(first.ok()) << first.status().message();
        std::size_t emptied = 0;
        for (PageId at = first.value(); at != kInvalidPageId;) {
            auto ref = btree::BtreeFetchLeaf(store_, at, storage::PageAccess::kRead);
            EXPECT_TRUE(ref.ok()) << ref.status().message();
            heap::PageView leaf(ref.value().bytes());
            const std::uint16_t n = leaf.slot_count();
            bool all_retired = true;
            for (std::uint16_t i = 0; i < n; ++i) {
                heap::PageView::Tuple t{};
                if (leaf.TryReadTupleIn(i, n, t) != heap::PageView::TupleRead::kRetired) {
                    all_retired = false;
                }
            }
            EXPECT_EQ(leaf.AllSlotsRetired(n), all_retired) << "leaf " << at;
            if (all_retired) ++emptied;
            at = leaf.next_page_id();
        }
        return emptied;
    }

private:
    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    // Above the manager, which releases its live transactions' borrows
    // through the table when it dies.
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
};

// One history on both instances.
struct Pair {
    explicit Pair(std::size_t join_build_max_rows = exec::kDefaultJoinBuildMaxRows)
        : on(true, join_build_max_rows), off(false, join_build_max_rows) {}
    template <typename F>
    void Both(F&& f) {
        f(on);
        f(off);
    }
    void Same(const std::string& sql) {
        const std::string a = on.Run(sql);
        EXPECT_EQ(a.rfind("ERR", 0), std::string::npos) << sql << " -> " << a;
        EXPECT_EQ(a, off.Run(sql)) << sql;
    }
    Instance on;
    Instance off;
};

// The `key=value` of an `ANALYZE` reply's field, or "" where it is absent.
std::string Field(const std::string& reply, const std::string& key) {
    const std::size_t at = reply.find(" " + key + "=");
    if (at == std::string::npos) return "";
    const std::size_t from = at + key.size() + 2;
    const std::size_t end = reply.find_first_of(" \\", from);
    return reply.substr(from, end == std::string::npos ? std::string::npos : end - from);
}

// `sql` under `ANALYZE` on both: the same `pages=` and `rows=`, and `passed=`
// read on, absent off.
void SamePagesPassed(Pair& p, const std::string& sql) {
    const std::string on = p.on.Run("ANALYZE " + sql);
    const std::string off = p.off.Run("ANALYZE " + sql);
    ASSERT_EQ(on.rfind("ERR", 0), std::string::npos) << on;
    EXPECT_EQ(Field(on, "pages"), Field(off, "pages")) << on << "\n" << off;
    EXPECT_EQ(Field(on, "rows"), Field(off, "rows")) << on << "\n" << off;
    EXPECT_NE(Field(on, "passed"), "") << "no page was passed: " << on;
    EXPECT_EQ(Field(off, "passed"), "") << off;
}

// Live rows `1..300`, `9001..9300` and `20001..20300`; everything between
// them, and past the last, retired.
void History(Pair& p) {
    p.Both([](Instance& db) {
        db.Ok("CREATE TABLE t (id int64, a int64) BTREE");
        db.Load("t", 1, 24000);
        db.DeleteAndRetire("t", 301, 9000);
        db.DeleteAndRetire("t", 9301, 20000);
        db.DeleteAndRetire("t", 20301, 24000);
    });
}

TEST(EmptiedLeafWalkTest, EveryWalkAnswersAsWithTheSwitchOff) {
    Pair p;
    History(p);
    ASSERT_GT(p.on.EmptiedLeaves("t"), 20u) << "the history left no emptied leaf to pass";
    for (const char* sql : {
             "SELECT id FROM t",
             "SELECT COUNT(*) FROM t",
             "SELECT id, a FROM t WHERE a = 3",
             "SELECT id FROM t WHERE id >= 250 ORDER BY id LIMIT 60",
             "SELECT id FROM t WHERE id >= 301 ORDER BY id LIMIT 1",
             "SELECT id FROM t WHERE id BETWEEN 5000 AND 9100",
             "SELECT id FROM t WHERE id > 20300",
             "SELECT a, COUNT(*) FROM t GROUP BY a",
         }) {
        p.Same(sql);
    }
    SamePagesPassed(p, "SELECT id FROM t");
    SamePagesPassed(p, "SELECT id FROM t WHERE id BETWEEN 5000 AND 9100");
    EXPECT_NE(p.on.Run("SELECT id FROM t WHERE id >= 301 ORDER BY id LIMIT 1").find("9001"),
              std::string::npos);
}

TEST(EmptiedLeafWalkTest, AWalkOfOnlyEmptiedLeavesAnswersNoRow) {
    Pair p;
    p.Both([](Instance& db) {
        db.Ok("CREATE TABLE t (id int64, a int64) BTREE");
        db.Load("t", 1, 3000);
        db.DeleteAndRetire("t", 1, 3000);
    });
    ASSERT_GT(p.on.EmptiedLeaves("t"), 5u);
    p.Same("SELECT id FROM t");
    p.Same("SELECT COUNT(*) FROM t");
    SamePagesPassed(p, "SELECT id FROM t");
    // Rows placed after the retire are found among the passed leaves.
    p.Both([](Instance& db) { db.Load("t", 3001, 3005); });
    p.Same("SELECT id FROM t");
}

// The trap (census §0 item 5): the tail prune is checked at a page's first
// slot, so a passed leaf must ask it too, or a bounded walk would run on
// over every emptied leaf to the chain's end.
TEST(EmptiedLeafWalkTest, ABoundedWalkStopsAtTheFirstEmptiedLeafPastItsRange) {
    Pair p;
    p.Both([](Instance& db) {
        db.Ok("CREATE TABLE t (id int64, a int64) BTREE");
        db.Load("t", 1, 12000);
        // Live rows in the first leaf only: the second leaf, the first past
        // the range, is an emptied one.
        db.DeleteAndRetire("t", 51, 12000);
    });
    ASSERT_GT(p.on.EmptiedLeaves("t"), 20u);
    const std::string sql = "ANALYZE SELECT id FROM t WHERE id <= 50";
    const std::string on = p.on.Run(sql);
    const std::string off = p.off.Run(sql);
    ASSERT_EQ(on.rfind("ERR", 0), std::string::npos) << on;
    EXPECT_EQ(Field(on, "range_stopped_early"), "1") << on;
    EXPECT_EQ(Field(off, "range_stopped_early"), "1") << off;
    EXPECT_EQ(Field(on, "pages"), Field(off, "pages")) << on << "\n" << off;
    EXPECT_EQ(Field(on, "rows"), Field(off, "rows")) << on << "\n" << off;
    EXPECT_EQ(Field(on, "passed"), "") << "the pruning leaf is counted as a stop, not a pass: " << on;
}

// A heap page whose every row the slot release freed is passed as an
// emptied leaf is: the walk's page primitive reads `kHeapData` as one level.
TEST(EmptiedLeafWalkTest, AHeapsReleasedPagesArePassedWithTheSameAnswer) {
    Pair p;
    p.Both([](Instance& db) {
        db.Ok("CREATE TABLE h (id int64, a int64) HEAP");
        db.Load("h", 1, 6000);
        db.Ok("DELETE FROM h WHERE id BETWEEN 301 AND 5700");
        db.ReleaseHeap();
    });
    p.Same("SELECT id FROM h");
    p.Same("SELECT COUNT(*) FROM h");
    p.Same("SELECT id, a FROM h WHERE a = 2");
    SamePagesPassed(p, "SELECT id FROM h");
}

// A page of no slot - an empty relation's root leaf - is not passed: the
// slot loop neither counts nor prunes it, so neither does the pass.
TEST(EmptiedLeafWalkTest, AnEmptyRelationsPageIsNotPassed) {
    Pair p;
    p.Both([](Instance& db) { db.Ok("CREATE TABLE e (id int64, a int64) BTREE"); });
    const std::string on = p.on.Run("ANALYZE SELECT id FROM e");
    const std::string off = p.off.Run("ANALYZE SELECT id FROM e");
    ASSERT_EQ(on.rfind("ERR", 0), std::string::npos) << on;
    EXPECT_EQ(on, off);
    EXPECT_EQ(Field(on, "passed"), "") << on;
}

// An inner relation walked into a statement build capped below its rows: the
// walk's prefix mark (JB6) is frozen at the cap and later misses resume
// from it, over emptied leaves.
TEST(EmptiedLeafWalkTest, ACappedJoinBuildOverEmptiedLeavesAnswersAsWithTheSwitchOff) {
    for (std::size_t cap : {std::size_t{0}, std::size_t{100}, exec::kDefaultJoinBuildMaxRows}) {
        Pair p(cap);
        History(p);
        p.Both([](Instance& db) {
            db.Ok("CREATE TABLE o (id int64, a int64) BTREE");
            db.Load("o", 1, 40);
        });
        p.Same("SELECT o.id, t.id FROM o JOIN t ON t.a = o.a");
        p.Same("SELECT COUNT(*) FROM o JOIN t ON t.a = o.a WHERE t.id > 9000");
    }
}

}  // namespace
}  // namespace kds::server
