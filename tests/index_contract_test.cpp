#include <gtest/gtest.h>
#include "index_by_name.hpp"

#include "unordered_reply.hpp"
#include "kds/stats/plan_stats.hpp"
#include "column_cycle.hpp"
#include "learn_plan_stats.hpp"

#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/exec/index_key.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/txn/manager.hpp"
#include "view_text.hpp"

// **The index contract** (docs/spec/index.md §1, workplan IX12), modelled on
// `waystone_contract_test.cpp` and holding an index to a *higher* bar than
// that file holds a trail to.
//
// A trail is advisory: invariant 8 lets it be stale, lossy and collision-prone
// precisely because none of it can reach an answer. An index is
// **authoritative** - it is consulted for what exists, not merely for where to
// look - so it cannot be deleted wholesale without changing a reply. What it
// can be held to is the other half of the same standard: **an accelerator may
// cost performance and must never change a query result.**
//
// So the same query set runs over the same data in four configurations and
// every reply is compared byte for byte:
//
//   1. indexed, filled by the write hook   the ordinary one
//   2. indexed, filled by the backfill     declared after the rows existed
//   3. `indexes = off`                     the index exists and is ignored
//   4. no index at all                     the baseline
//
// Configuration 2 is what says the backfill and the write hook agree about
// what an entry is; 3 and 4 together say the index changed neither the plan
// nor the answer.
//
// Four cases get their own tests because a shared query set cannot express
// them: an old snapshot reading through a superseded entry, a delete whose
// entry survives, two string keys sharing a truncated prefix, and a
// deliberately corrupted index page - the last being the one that proves the
// page's own checked widths are load-bearing rather than decorative.

namespace kds::server {
namespace {

// One database at one configuration. An optional transaction manager,
// because the snapshot case needs real undo and the rest does not care.
class Instance {
public:
    explicit Instance(bool indexes, bool scan_kernel = true) {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        EXPECT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));

        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);

        exec::Budget budget;
        budget.set_scan_kernel(scan_kernel);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            budget, /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/true, /*cabins=*/nullptr, &*mgr_,
                            txn::IsolationLevel::kReadCommitted, /*core_id=*/0, indexes);
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    std::string Run(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql);
        EXPECT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }

    catalog::Catalog& catalog() { return boot_->catalog; }
    storage::InMemoryPageStore& store() { return store_; }

    // The join planner's statistics, learned from `sqls` (CC-S3): each run
    // once, then two steward steps - the first seeds the priors the runs
    // wanted and folds their counts, the second publishes what is left.
    void Learn(const std::vector<std::string>& sqls) {
        testing_plan::LearnPlanStats(*dispatcher_, plan_stats_, boot_->catalog, store_, sqls);
    }
    // `join_order = fixed` with every searched shape of `sqls` captured (CX-S0).
    void Capture(const std::vector<std::string>& sqls) {
        testing_plan::CapturePlans(*dispatcher_, plan_stats_, boot_->catalog, store_, sqls);
    }
    // Every column's statistic as `model` says (PLAN-AE-002-S3), planned at
    // each compile or captured; `sqls` must read one.
    void Model(testing_plan::ColumnModel model, bool captured,
               const std::vector<std::string>& sqls) {
        dispatcher_->set_join_order(exec::JoinOrder::kPlanned);
        testing_plan::PublishColumns(*dispatcher_, plan_stats_, boot_->catalog, store_, model);
        EXPECT_GT(testing_plan::PricedByAStatistic(*dispatcher_, sqls), 0u);
        if (captured) dispatcher_->set_join_order(exec::JoinOrder::kFixed);
    }

private:
    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
    stats::PlanStats plan_stats_{1};
};

// The schema every configuration runs over. `sym` is a string so the
// truncated key path is exercised by the shared set too, and `qty` gives the
// composite index a second column.
void Schema(Instance& db, testing_cycle::Added added = testing_cycle::Added::kNone) {
    ASSERT_EQ(db.Run(std::string("CREATE TABLE b (id int64, owner int64, qty int64, sym varchar, "
                                 "code int64)") +
                     testing_cycle::Spare(added) + " BTREE")
                  .substr(0, 7),
              "CREATED");
}

void Rows(Instance& db) {
    for (int i = 0; i < 40; ++i) {
        const std::string owner = std::to_string(i % 5);
        const std::string qty = std::to_string(i % 4);
        const std::string sym = "'s" + std::to_string(i % 3) + "'";
        const std::string code = std::to_string(i * 7);
        ASSERT_EQ(db.Run("INSERT INTO b VALUES (" + owner + ", " + qty + ", " + sym + ", " +
                         code + ")")
                      .substr(0, 8),
                  "INSERTED");
    }
    // Writes that exercise the append-only rules: a key that moves, a key
    // that comes back, a covered column that moves, and a delete whose entry
    // survives.
    ASSERT_EQ(db.Run("UPDATE b SET owner = 9 WHERE id = 3").substr(0, 7), "UPDATED");
    ASSERT_EQ(db.Run("UPDATE b SET owner = 0 WHERE id = 4").substr(0, 7), "UPDATED");
    ASSERT_EQ(db.Run("UPDATE b SET qty = 7 WHERE id = 5").substr(0, 7), "UPDATED");
    ASSERT_EQ(db.Run("DELETE FROM b WHERE id = 6").substr(0, 7), "DELETED");
    // `code` is unique (BX): a key moved off, a free key taken by the moved
    // row's neighbour, and the deleted row's key, which it no longer holds.
    ASSERT_EQ(db.Run("UPDATE b SET code = 1000 WHERE id = 3").substr(0, 7), "UPDATED");
    ASSERT_EQ(db.Run("UPDATE b SET code = 14 WHERE id = 8").substr(0, 7), "UPDATED");
    ASSERT_EQ(db.Run("INSERT INTO b VALUES (1, 1, 's1', 35)").substr(0, 8), "INSERTED");
}

void Indexes(Instance& db) {
    ASSERT_EQ(db.Run("CREATE INDEX by_owner ON b (owner) COVERING (qty)").substr(0, 7),
              "CREATED");
    ASSERT_EQ(db.Run("CREATE INDEX by_owner_qty ON b (owner, qty)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("CREATE INDEX by_sym ON b (sym)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("CREATE UNIQUE INDEX by_code ON b (code)").substr(0, 7), "CREATED");
}

// 1 and 3: declared first, so the write hook fills them.
void LoadMaintained(Instance& db) {
    Schema(db);
    Indexes(db);
    Rows(db);
}

// 2: declared last, so the backfill fills them - including from the undo
// chain, which is what makes it comparable at all.
void LoadBackfilled(Instance& db) {
    Schema(db);
    Rows(db);
    Indexes(db);
}

// 4: the baseline.
void LoadPlain(Instance& db) {
    Schema(db);
    Rows(db);
}

const std::vector<std::string>& Queries() {
    static const std::vector<std::string> kQueries = {
        // Probes: a hit, a moved key, a key that came back, a miss.
        "SELECT id, owner, qty FROM b WHERE owner = 1",
        "SELECT id FROM b WHERE owner = 9",
        "SELECT id FROM b WHERE owner = 0",
        "SELECT id FROM b WHERE owner = 42",
        // The composite index, entered by one column and by two.
        "SELECT id FROM b WHERE owner = 2",
        "SELECT id FROM b WHERE owner = 2 AND qty = 2",
        // The covering filter: a predicate the entry can decide.
        "SELECT id FROM b WHERE owner = 1 AND qty = 3",
        // Ranges.
        "SELECT id FROM b WHERE owner BETWEEN 1 AND 3",
        "SELECT id FROM b WHERE owner BETWEEN 8 AND 10",
        // The string key, which is stored truncated.
        "SELECT id FROM b WHERE sym = 's1'",
        "SELECT id FROM b WHERE sym = 'nope'",
        // The deleted row must be absent whichever way it is reached.
        "SELECT id FROM b WHERE owner = 1 AND qty = 1",
        // A tuple key predicate, which no index may take over.
        "SELECT id FROM b WHERE id = 3",
        // Folds, because a fold collapses rows to a number and so catches a
        // duplicate or a dropped row that a projection would print plainly.
        "SELECT COUNT(*) FROM b WHERE owner = 1",
        "SELECT COUNT(*), MIN(qty), MAX(qty) FROM b WHERE owner = 2",
        "SELECT owner, COUNT(*) FROM b GROUP BY owner",
        // The unique key (BX-R10: the read path does not move): a hit, the
        // key a row moved to, the key it left and another row took, the
        // deleted row's key re-inserted, a range.
        "SELECT id, code FROM b WHERE code = 21",
        "SELECT id, code FROM b WHERE code = 1000",
        "SELECT id, code FROM b WHERE code = 14",
        "SELECT id, code FROM b WHERE code = 35",
        "SELECT id, code FROM b WHERE code BETWEEN 0 AND 60",
        // And the whole relation, which every configuration must agree on.
        "SELECT id, owner, qty, sym, code FROM b",

        // ---- Value lists (CU-S2, IX9) ---------------------------------------
        //
        // A list is one equality column of a prefix, served by one walk per
        // value into one seen set. The moved key (owner 9 and the 3 it
        // left), the key that came back, a miss, the covering index under a
        // filter its entries decide, the composite index with the list
        // first and second and before a range, the truncated string key and
        // the unique key - each must be the rows the plain relation gives.
        "SELECT id, owner, qty FROM b WHERE owner IN (1, 3, 9, 42)",
        "SELECT id FROM b WHERE owner IN (0, 4)",
        "SELECT id FROM b WHERE owner IN (0, 1, 9) AND qty >= 2",
        "SELECT id FROM b WHERE owner = 2 AND qty IN (0, 2, 7)",
        "SELECT id FROM b WHERE owner IN (1, 2, 9) AND qty = 3",
        "SELECT id FROM b WHERE owner IN (1, 9) AND qty BETWEEN 1 AND 3",
        "SELECT id FROM b WHERE sym IN ('s1', 'nope', 's2')",
        "SELECT id, code FROM b WHERE code IN (21, 1000, 14, 35, 42)",
        "SELECT COUNT(*) FROM b WHERE owner IN (0, 1, 9)",
        "SELECT owner, COUNT(*) FROM b WHERE owner IN (1, 2, 3) GROUP BY owner",
        "SELECT id FROM b WHERE owner IN (1, 2, 3) ORDER BY id LIMIT 3",
        "SELECT id FROM b WHERE owner IN (1, 2, 3) LIMIT 1",

        // ---- Paginated statements (docs/spec/parser-v2.md I11, V09) ---------
        //
        // A limited index step must slice, never reorder: the walk
        // collects in index-key order and emission is tuple key order (§8a), so
        // the quota keeps the first rows *by tuple key* - the same rows every
        // other configuration keeps. The multi-match probe under LIMIT 1
        // is the case where stopping the collect phase early would drop a
        // tuple-key-earlier row; these lines pin that it never does, in all four
        // configurations at once.
        "SELECT id FROM b WHERE owner = 1 LIMIT 1",
        "SELECT id FROM b WHERE owner = 1 LIMIT 2 OFFSET 1",
        "SELECT id FROM b WHERE owner = 2 AND qty = 2 LIMIT 1",
        "SELECT id FROM b WHERE owner BETWEEN 1 AND 3 LIMIT 3",
        "SELECT id FROM b WHERE owner = 42 LIMIT 1",
        "SELECT id, owner, qty, sym FROM b LIMIT 5 OFFSET 2",

        // ---- The correlated probe (spec §8a, IX17) ---------------------
        //
        // A self-join whose inner side is keyed by the outer row - no
        // literal for propagation to reach, so with the index declared the
        // inner step is the per-outer-row IndexProbe, and under
        // `indexes = off` and in `plain` it is the walk. All four must
        // agree byte for byte, the same equivalence §1 demands of every
        // other kind.
        "SELECT a.id, c.id FROM b AS a JOIN b AS c ON c.owner = a.id "
        "WHERE a.id BETWEEN 1 AND 4",
        // ORDER BY since CC-S1: without it LIMIT takes some three rows, and
        // which three is the planner's (parser-v2.md I11).
        "SELECT a.id FROM b AS a JOIN b AS c ON c.owner = a.id "
        "WHERE a.id BETWEEN 1 AND 4 ORDER BY a.id LIMIT 3",
        "SELECT id FROM b AS o WHERE EXISTS "
        "(SELECT i.id FROM b AS i WHERE i.owner = o.id)",

        // ---- Ordered index walks (CV O1) ------------------------------------
        //
        // An `ORDER BY` an index holds after its prefix, under a LIMIT, is
        // walked in entry order with the sort dropped; under `indexes = off`
        // the step declines to a walk that sorts into the same order, and
        // `plain` sorts. The moved key (id 4 to owner 0), the round trip,
        // the covered column's move (id 5, two entries under one key) and
        // the deleted row are each where an entry left by an earlier version
        // must not reach the reply out of place or twice (CV-R2).
        "SELECT id, owner, qty FROM b WHERE owner = 1 ORDER BY qty LIMIT 4",
        "SELECT id, qty FROM b WHERE owner = 2 ORDER BY qty LIMIT 3 OFFSET 2",
        "SELECT id, qty FROM b WHERE owner = 0 ORDER BY qty, id LIMIT 20",
        "SELECT id, qty FROM b WHERE owner = 0 AND qty BETWEEN 1 AND 7 ORDER BY qty LIMIT 20",
        "SELECT id, owner, qty FROM b WHERE owner BETWEEN 1 AND 3 ORDER BY owner, qty LIMIT 9",
        "SELECT id, owner, qty FROM b ORDER BY owner, qty LIMIT 12 OFFSET 3",
        "SELECT id, owner FROM b ORDER BY owner LIMIT 15",
        "SELECT id, code FROM b ORDER BY code LIMIT 6",
        "SELECT id, code FROM b WHERE code BETWEEN 10 AND 200 ORDER BY code LIMIT 5",
        "SELECT id, qty FROM b WHERE owner = 1 AND sym = 's1' ORDER BY qty LIMIT 3",
        "SELECT a.id, c.id FROM b AS a JOIN b AS c ON c.id = a.qty WHERE a.owner = 1 "
        "ORDER BY a.qty LIMIT 5",
        // A string key keeps its sort (CV-Q7 (a)).
        "SELECT id, sym FROM b ORDER BY sym LIMIT 5",
        // The reverse walk (CV O3), each order total - the tuple key
        // written last - because `plain` sorts its ties ascending and an
        // elided `DESC` returns them descending (CV-Q4 (a)).
        "SELECT id, qty FROM b WHERE owner = 1 ORDER BY qty DESC, id DESC LIMIT 4",
        "SELECT id, qty FROM b WHERE owner = 0 ORDER BY qty DESC, id DESC LIMIT 20",
        "SELECT id, owner, qty FROM b WHERE owner BETWEEN 1 AND 3 "
        "ORDER BY owner DESC, qty DESC, id DESC LIMIT 9 OFFSET 2",
        "SELECT id, owner FROM b ORDER BY owner DESC, id DESC LIMIT 15",
        "SELECT id, code FROM b ORDER BY code DESC LIMIT 6",
        "SELECT id, code FROM b WHERE code BETWEEN 10 AND 200 ORDER BY code DESC LIMIT 5",
        // The tuple key alone over an index the equalities pin whole
        // (PLAN-AA-001): walked in entry order, which under a pinned key is
        // tuple key order (IX4b), forward or from the high end down. The
        // moved key (id 4), the covered column's move (id 5), the deleted
        // row and the truncated string key (by_sym, H3) each meet the key
        // check, the seen set and the residual before the LIMIT counts.
        "SELECT id, qty FROM b WHERE owner = 1 ORDER BY id DESC LIMIT 2",
        "SELECT id, qty FROM b WHERE owner = 0 ORDER BY id DESC LIMIT 20 OFFSET 1",
        "SELECT id, qty FROM b WHERE owner = 0 ORDER BY id LIMIT 3",
        "SELECT id, qty FROM b WHERE owner = 9 ORDER BY id DESC LIMIT 1",
        "SELECT id FROM b WHERE owner = 42 ORDER BY id DESC LIMIT 1",
        "SELECT id, code FROM b WHERE owner = 2 AND qty = 2 ORDER BY id DESC LIMIT 2",
        "SELECT id, sym FROM b WHERE sym = 's1' ORDER BY id DESC LIMIT 3",
        "SELECT id, sym FROM b WHERE sym = 's1' AND qty > 1 ORDER BY id LIMIT 2",

        // ---- A step that stops (PLAN-AG-001, §8's IX8d) -----------------------
        //
        // A `LIMIT` over an index pinned whole, and a sub-chain that ends at a
        // row over any probe or range: entries are resolved as they are read.
        // The moved key, the key that came back, the covered column's move and
        // the deleted row are each an entry more than the row it names.
        "SELECT id, qty FROM b WHERE owner = 0 LIMIT 3",
        "SELECT id, qty FROM b WHERE owner = 0 AND qty = 7 LIMIT 3",
        "SELECT id, qty FROM b WHERE owner = 3 AND qty < 0 LIMIT 3",
        "SELECT id, sym FROM b WHERE sym = 's1' LIMIT 4 OFFSET 2",
        "SELECT o.id FROM b AS o WHERE EXISTS (SELECT * FROM b AS i WHERE i.owner = o.id AND i.qty = 3)",
        "SELECT o.id FROM b AS o WHERE NOT EXISTS (SELECT * FROM b AS i WHERE i.owner = o.id)",
        "SELECT o.id FROM b AS o WHERE NOT EXISTS "
        "(SELECT * FROM b AS i WHERE i.owner = o.qty AND i.qty = o.owner)",
        "SELECT o.id FROM b AS o WHERE o.qty IN (SELECT i.qty FROM b AS i WHERE i.owner = o.owner "
        "AND i.id > o.id)",
        "SELECT o.id FROM b AS o WHERE o.qty NOT IN (SELECT i.qty FROM b AS i "
        "WHERE i.owner = o.owner AND i.id > o.id)",
        "SELECT o.id FROM b AS o WHERE EXISTS (SELECT * FROM b AS i "
        "WHERE i.owner BETWEEN 1 AND 3 AND i.qty = o.qty AND i.id > o.id)",
        "SELECT o.id FROM b AS o WHERE EXISTS (SELECT * FROM b AS i WHERE i.sym = o.sym "
        "AND i.id > o.id)",
        "SELECT o.id FROM b AS o WHERE EXISTS (SELECT i.id FROM b AS i JOIN b AS j ON j.owner = i.qty "
        "WHERE i.owner = o.id AND j.id > 30)",
        "SELECT id FROM b WHERE EXISTS (SELECT * FROM b AS i WHERE i.owner = 9)",
        "SELECT id FROM b WHERE NOT EXISTS (SELECT * FROM b AS i WHERE i.owner = 42)",

        // ---- An open or a strict end (EB-S1) ---------------------------------
        //
        // A strict two-sided window is an index range at the last rank, each
        // strict end read inclusively with the residual dropping its equal
        // entries - on an integer key, the unique key and the truncated
        // string key; an open end seeds an ordered walk under a LIMIT, after
        // no prefix and after an equality prefix; and an open tuple key
        // bound is a range of the walk's own leaves. Under `indexes = off`
        // and in `plain` each is the walk or the sort.
        "SELECT id FROM b WHERE owner > 0 AND owner < 3",
        "SELECT id FROM b WHERE owner > 1 AND owner <= 9",
        "SELECT id, code FROM b WHERE code > 14 AND code < 1000",
        "SELECT id FROM b WHERE sym > 's0' AND sym < 's2'",
        "SELECT id FROM b WHERE sym >= 's1' AND sym < 's2'",
        "SELECT id FROM b WHERE owner > 4 AND owner < 4",
        "SELECT id FROM b WHERE owner > 4 AND owner < 5",  // walked: the order is read as dense
        "SELECT id, owner FROM b WHERE owner >= 2 ORDER BY owner, id LIMIT 9",
        "SELECT id, owner FROM b WHERE owner > 1 ORDER BY owner, id LIMIT 30",
        "SELECT id, owner, qty FROM b WHERE owner > 1 ORDER BY owner, qty, id LIMIT 7 OFFSET 2",
        "SELECT id, code FROM b WHERE code > 20 ORDER BY code LIMIT 5",
        "SELECT id, code FROM b WHERE code < 100 ORDER BY code DESC LIMIT 5",
        "SELECT id, qty FROM b WHERE owner = 0 AND qty > 0 ORDER BY qty, id LIMIT 20",
        "SELECT id, qty FROM b WHERE owner = 1 AND qty < 3 ORDER BY qty DESC, id DESC LIMIT 20",
        "SELECT id FROM b WHERE owner >= NULL ORDER BY owner LIMIT 3",
        "SELECT id FROM b WHERE id >= 30",
        "SELECT id FROM b WHERE id > 30 ORDER BY id LIMIT 3",
        "SELECT id FROM b WHERE id < 10 ORDER BY id DESC LIMIT 4",
        "SELECT id FROM b WHERE id >= 10 AND owner > 0 AND owner < 2",

        // ---- A join by a whole key (EB-S2) -----------------------------------
        //
        // The composite index entered per outer row by both its columns, by
        // the outer row alone and by a literal with the outer row; the moved
        // key, the covered column's move and the deleted row are each where
        // a whole-key descent must not find more or fewer rows than the walk.
        "SELECT a.id, c.id FROM b AS a JOIN b AS c ON c.owner = a.owner WHERE c.qty = a.qty "
        "AND a.id BETWEEN 1 AND 12 ORDER BY a.id, c.id",
        "SELECT a.id, c.id FROM b AS a JOIN b AS c ON c.qty = a.qty WHERE c.owner = 2 "
        "AND a.id BETWEEN 1 AND 12 ORDER BY a.id, c.id",
        "SELECT a.id, c.id FROM b AS a JOIN b AS c ON c.qty = a.owner WHERE c.owner = a.qty "
        "ORDER BY a.id, c.id",
    };
    return kQueries;
}

// ---- §1: the four configurations agree, byte for byte -------------------

// 5: maintained, then every index rebuilt (BY-R6): the new trees hold an
// entry for each row's current version and every older one a reader can
// still reach (IX10a), and answer as the old ones did.
void LoadRebuilt(Instance& db) {
    LoadMaintained(db);
    for (const char* name : {"by_owner", "by_owner_qty", "by_sym", "by_code"}) {
        ASSERT_EQ(db.Run(std::string("REINDEX INDEX ") + name).substr(0, 9), "REINDEXED") << name;
    }
}

// 6 (CD-S4): maintained, then a column cycled through the relation's one
// slot - added, written, dropped, cleaned, the slot taken again. Every query
// names its columns, so the baseline is `plain`.
void LoadReused(Instance& db) {
    Schema(db, testing_cycle::Added::kReused);
    Indexes(db);
    Rows(db);
    testing_cycle::AddColumn([&db](const std::string& sql) { return db.Run(sql); }, "b",
                             testing_cycle::Added::kReused);
}

TEST(IndexContractTest, EveryConfigurationReturnsTheSameBytes) {
    Instance maintained(/*indexes=*/true);
    Instance backfilled(/*indexes=*/true);
    Instance ignored(/*indexes=*/false);
    Instance plain(/*indexes=*/true);
    Instance rebuilt(/*indexes=*/true);
    Instance reused(/*indexes=*/true);

    LoadMaintained(maintained);
    LoadBackfilled(backfilled);
    LoadMaintained(ignored);
    LoadPlain(plain);
    LoadRebuilt(rebuilt);
    LoadReused(reused);

    // Rows compared unordered where the statement has no ORDER BY: `plain`
    // has no index, so the join planner may run its joins in another order
    // (CC-S1).
    using testing_reply::Unordered;
    for (const std::string& sql : Queries()) {
        const std::string expected = Unordered(plain.Run(sql), sql);
        EXPECT_EQ(Unordered(maintained.Run(sql), sql), expected) << "write-hook-filled index: " << sql;
        EXPECT_EQ(Unordered(backfilled.Run(sql), sql), expected) << "backfilled index: " << sql;
        EXPECT_EQ(Unordered(ignored.Run(sql), sql), expected) << "indexes = off: " << sql;
        EXPECT_EQ(Unordered(rebuilt.Run(sql), sql), expected) << "rebuilt index: " << sql;
        EXPECT_EQ(Unordered(reused.Run(sql), sql), expected) << "reused column slot: " << sql;
    }
}

// ---- The write family (DU-R1) ----------------------------------------------
//
// A write reads the index too since DU-S2: an `UPDATE` or a `DELETE` whose
// WHERE enters an index collects its rows through it. So the contract is
// held for writes as it is for reads - **the same writes over the same data
// in every configuration leave the same relation** - with each statement's
// reply compared first, since a count is an answer too. `indexes = off` and
// `plain` walk; the others collect through an index the write hook filled,
// the backfill filled, or a rebuild made.
const std::vector<std::string>& Writes() {
    static const std::vector<std::string> kWrites = {
        // An equality: a hit, the key a row moved to, the key that came
        // back, the key a row left, a miss.
        "UPDATE b SET qty = qty + 10 WHERE owner = 1",
        "UPDATE b SET qty = qty + 10 WHERE owner = 9",
        "UPDATE b SET qty = qty + 10 WHERE owner = 0",
        "UPDATE b SET qty = qty + 10 WHERE owner = 3",
        "UPDATE b SET qty = qty + 10 WHERE owner = 42",
        // The composite index by one column and by two, beside a filter.
        "UPDATE b SET code = code + 100000 WHERE owner = 2 AND qty = 2",
        "UPDATE b SET code = code + 200000 WHERE owner = 2 AND sym = 's1'",
        // Lists: on the leading column, on the second, beside a bound.
        "UPDATE b SET qty = qty + 100 WHERE owner IN (1, 3, 9, 42)",
        "UPDATE b SET qty = qty + 100 WHERE owner = 4 AND qty IN (0, 1, 2, 3)",
        "UPDATE b SET qty = qty + 100 WHERE owner IN (0, 4) AND id > 20",
        // The truncated string key and the unique key.
        "UPDATE b SET qty = qty + 1000 WHERE sym = 's1'",
        "UPDATE b SET qty = qty + 1000 WHERE sym = 'nope'",
        "UPDATE b SET qty = qty + 1000 WHERE code = 21",
        "UPDATE b SET qty = qty + 1000 WHERE code IN (1000, 14, 35, 42)",
        // A statement that moves the key it was found by, and one that
        // moves a unique key.
        "UPDATE b SET owner = owner + 1 WHERE owner = 4",
        "UPDATE b SET owner = 0 WHERE owner IN (0, 5)",
        "UPDATE b SET sym = 's9' WHERE sym = 's2'",
        "UPDATE b SET code = code + 1 WHERE owner = 1 AND qty > 100",
        // Ranges (DU-S3): on the leading column, after an equality prefix,
        // on the unique key, and one that moves the column it ranges over.
        "UPDATE b SET qty = qty + 5 WHERE owner BETWEEN 1 AND 3",
        "UPDATE b SET qty = qty + 5 WHERE owner = 2 AND qty BETWEEN 100 AND 200",
        "UPDATE b SET qty = qty + 5 WHERE code BETWEEN 0 AND 60",
        "UPDATE b SET owner = owner + 10 WHERE owner BETWEEN 5 AND 6",
        "DELETE FROM b WHERE owner BETWEEN 15 AND 16 AND qty > 1000",
        // Deletes, and writes over what they left.
        "DELETE FROM b WHERE owner = 9",
        "DELETE FROM b WHERE owner IN (2, 3) AND qty > 105",
        "DELETE FROM b WHERE sym = 's9' AND owner = 0",
        "UPDATE b SET qty = 1 WHERE owner = 9",
        "UPDATE b SET qty = 2 WHERE owner IN (2, 3)",
        "DELETE FROM b WHERE code = 21",
        "DELETE FROM b WHERE owner = 0",
    };
    return kWrites;
}

TEST(IndexContractTest, EveryConfigurationIsLeftTheSameByEveryWrite) {
    Instance maintained(/*indexes=*/true);
    Instance backfilled(/*indexes=*/true);
    Instance ignored(/*indexes=*/false);
    Instance plain(/*indexes=*/true);
    Instance rebuilt(/*indexes=*/true);

    LoadMaintained(maintained);
    LoadBackfilled(backfilled);
    LoadMaintained(ignored);
    LoadPlain(plain);
    LoadRebuilt(rebuilt);

    const std::string all = "SELECT id, owner, qty, sym, code FROM b";
    for (const std::string& sql : Writes()) {
        const std::string expected = plain.Run(sql);
        ASSERT_NE(expected.rfind("ERR", 0), 0u) << sql << " -> " << expected;
        EXPECT_EQ(maintained.Run(sql), expected) << "write-hook-filled index: " << sql;
        EXPECT_EQ(backfilled.Run(sql), expected) << "backfilled index: " << sql;
        EXPECT_EQ(ignored.Run(sql), expected) << "indexes = off: " << sql;
        EXPECT_EQ(rebuilt.Run(sql), expected) << "rebuilt index: " << sql;
        const std::string left = plain.Run(all);
        EXPECT_EQ(maintained.Run(all), left) << "write-hook-filled index, after: " << sql;
        EXPECT_EQ(backfilled.Run(all), left) << "backfilled index, after: " << sql;
        EXPECT_EQ(ignored.Run(all), left) << "indexes = off, after: " << sql;
        EXPECT_EQ(rebuilt.Run(all), left) << "rebuilt index, after: " << sql;
    }
}

// CC-S3: the same five configurations once each has learned the join
// planner's statistics from the query set - so the comparison runs the
// planner that ships, not only its cold, data-free path.
TEST(IndexContractTest, EveryConfigurationReturnsTheSameRowsUnderLearnedStatistics) {
    Instance maintained(/*indexes=*/true);
    Instance backfilled(/*indexes=*/true);
    Instance ignored(/*indexes=*/false);
    Instance plain(/*indexes=*/true);
    Instance rebuilt(/*indexes=*/true);
    LoadMaintained(maintained);
    LoadBackfilled(backfilled);
    LoadMaintained(ignored);
    LoadPlain(plain);
    LoadRebuilt(rebuilt);
    for (Instance* db : {&maintained, &backfilled, &ignored, &plain, &rebuilt}) db->Learn(Queries());

    using testing_reply::Unordered;
    for (const std::string& sql : Queries()) {
        const std::string expected = Unordered(plain.Run(sql), sql);
        EXPECT_EQ(Unordered(maintained.Run(sql), sql), expected) << "write-hook-filled index: " << sql;
        EXPECT_EQ(Unordered(backfilled.Run(sql), sql), expected) << "backfilled index: " << sql;
        EXPECT_EQ(Unordered(ignored.Run(sql), sql), expected) << "indexes = off: " << sql;
        EXPECT_EQ(Unordered(rebuilt.Run(sql), sql), expected) << "rebuilt index: " << sql;
    }
}

// CX-S0: the same five configurations under `join_order = fixed`, the
// server's default, each with its searched shapes' orders captured. An
// order is captured per instance, so two configurations may hold different
// ones for a shape - `indexes = off` prices no index arm - and the rows
// still agree.
TEST(IndexContractTest, EveryConfigurationReturnsTheSameRowsUnderCapturedPlans) {
    Instance maintained(/*indexes=*/true);
    Instance backfilled(/*indexes=*/true);
    Instance ignored(/*indexes=*/false);
    Instance plain(/*indexes=*/true);
    Instance rebuilt(/*indexes=*/true);
    LoadMaintained(maintained);
    LoadBackfilled(backfilled);
    LoadMaintained(ignored);
    LoadPlain(plain);
    LoadRebuilt(rebuilt);
    for (Instance* db : {&maintained, &backfilled, &ignored, &plain, &rebuilt}) {
        db->Capture(Queries());
    }

    using testing_reply::Unordered;
    for (const std::string& sql : Queries()) {
        const std::string expected = Unordered(plain.Run(sql), sql);
        EXPECT_EQ(Unordered(maintained.Run(sql), sql), expected) << "write-hook-filled index: " << sql;
        EXPECT_EQ(Unordered(backfilled.Run(sql), sql), expected) << "backfilled index: " << sql;
        EXPECT_EQ(Unordered(ignored.Run(sql), sql), expected) << "indexes = off: " << sql;
        EXPECT_EQ(Unordered(rebuilt.Run(sql), sql), expected) << "rebuilt index: " << sql;
    }
}

// PLAN-AE-002-S3, H4 `[quiet-wrong]`: no reply moves with what the columns'
// statistics say - gathered, half of them, or false in either direction - nor
// once every write of the write set has made them stale.
TEST(IndexContractTest, EveryColumnStatisticReturnsTheSameRowsAndAStaleOneToo) {
    using testing_reply::Unordered;
    for (const testing_plan::ColumnModel model : testing_plan::kColumnModels) {
        for (const bool captured : {false, true}) {
            SCOPED_TRACE("model " + std::to_string(static_cast<int>(model)) + " captured " +
                         std::to_string(captured));
            Instance maintained(/*indexes=*/true);
            Instance ignored(/*indexes=*/false);
            Instance plain(/*indexes=*/true);
            LoadMaintained(maintained);
            LoadMaintained(ignored);
            LoadPlain(plain);
            maintained.Model(model, captured, Queries());
            ignored.Model(model, captured, Queries());
            const auto compare = [&](const char* when) {
                for (const std::string& sql : Queries()) {
                    const std::string expected = Unordered(plain.Run(sql), sql);
                    EXPECT_EQ(Unordered(maintained.Run(sql), sql), expected) << when << ": " << sql;
                    EXPECT_EQ(Unordered(ignored.Run(sql), sql), expected) << when << ": " << sql;
                }
            };
            compare("as gathered");
            for (const std::string& sql : Writes()) {
                const std::string expected = plain.Run(sql);
                EXPECT_EQ(maintained.Run(sql), expected) << sql;
                EXPECT_EQ(ignored.Run(sql), expected) << sql;
            }
            compare("stale");
        }
    }
}

// BM-S3: every query, indexed and walked, with the scan kernel off and on.
TEST(IndexContractTest, TheScanKernelSwitchChangesNoReply) {
    Instance indexed_on(/*indexes=*/true);
    Instance indexed_off(/*indexes=*/true, /*scan_kernel=*/false);
    Instance plain_on(/*indexes=*/true);
    Instance plain_off(/*indexes=*/true, /*scan_kernel=*/false);
    LoadMaintained(indexed_on);
    LoadMaintained(indexed_off);
    LoadPlain(plain_on);
    LoadPlain(plain_off);
    for (const std::string& sql : Queries()) {
        EXPECT_EQ(indexed_on.Run(sql), indexed_off.Run(sql)) << "indexed: " << sql;
        EXPECT_EQ(plain_on.Run(sql), plain_off.Run(sql)) << "walked: " << sql;
    }
}

TEST(IndexContractTest, TheIndexedRunActuallyUsedTheIndex) {
    // The control every equivalence suite needs: without it, all four
    // configurations could be agreeing because none of them used an index.
    Instance db(/*indexes=*/true);
    LoadMaintained(db);

    const std::string plan = db.Run("ANALYZE SELECT id FROM b WHERE owner = 1");
    EXPECT_NE(plan.find("IndexProbe"), std::string::npos) << plan;
    EXPECT_NE(plan.find("index_scanned="), std::string::npos) << plan;
    EXPECT_EQ(plan.find("examined=39"), std::string::npos)
        << "the indexed run read the whole relation: " << plan;
}

// The value of `key=<n>` in an ANALYZE reply.
std::uint64_t MeterOf(const std::string& reply, const std::string& key) {
    const auto at = reply.find(key + "=");
    EXPECT_NE(at, std::string::npos) << key << " not in: " << reply;
    if (at == std::string::npos) return 0;
    return std::strtoull(reply.c_str() + at + key.size() + 1, nullptr, 10);
}

TEST(IndexContractTest, AFilledQuotaStopsResolvingIndexEntries) {
    // V09's quota against the two-phase step, and the asymmetry is the
    // point. The *collect* phase may never stop early - index-key order is
    // not tuple key order, so a shortened collect could drop a tuple-key-earlier row -
    // but each *resolve* is a base descent, and a sink that stopped ends
    // that loop on the row that filled the quota. `index_resolved=` is the
    // witness the saving is real; the paginated query-set lines above are
    // the witness the reply is still the right slice.
    Instance db(/*indexes=*/true);
    LoadMaintained(db);

    // Over a range: an index pinned whole stops its collection too
    // (`AStepThatStopsReadsWhatItNeeds`).
    const std::string full = db.Run("ANALYZE SELECT id FROM b WHERE owner BETWEEN 1 AND 3");
    const std::string limited =
        db.Run("ANALYZE SELECT id FROM b WHERE owner BETWEEN 1 AND 3 LIMIT 1");

    ASSERT_GE(MeterOf(full, "index_resolved"), 2u)
        << "the fixture must multi-match to prove anything";
    EXPECT_EQ(MeterOf(limited, "index_resolved"), 1u) << limited;
    EXPECT_EQ(MeterOf(limited, "index_scanned"), MeterOf(full, "index_scanned"))
        << "the collect phase must not shorten - it is what keeps the slice a tuple-key order slice";
}

// ---- MVCC: an old snapshot reads through a superseded entry --------------

TEST(IndexContractTest, AnOrderedWalkIsTakenWhereItsIndexHoldsTheOrder) {
    Instance db(/*indexes=*/true);
    LoadMaintained(db);
    for (const std::string sql : {
             "SELECT id FROM b WHERE owner = 1 ORDER BY qty LIMIT 4",
             "SELECT id FROM b ORDER BY owner, qty LIMIT 12",
             "SELECT id FROM b ORDER BY owner LIMIT 12",
             "SELECT id FROM b ORDER BY code LIMIT 6",
             "SELECT id FROM b WHERE owner = 1 ORDER BY qty, id LIMIT 4",
             "SELECT id FROM b WHERE owner = 1 ORDER BY qty DESC LIMIT 4",
             "SELECT id FROM b ORDER BY code DESC LIMIT 6",
         }) {
        const std::string plan = db.Run("ANALYZE " + sql);
        EXPECT_NE(plan.find("order=index_"), std::string::npos) << sql << ": " << plan;
        EXPECT_EQ(plan.find("sorted="), std::string::npos) << sql << ": " << plan;
    }
    // CV-Q3 (a): `by_owner` is the lower oid and IX9's choice for the
    // equality alone, and holds no `qty` order; the first statement above
    // is ordered only because the order moved the step to `by_owner_qty`.
    for (const std::string sql : {
             // No LIMIT (CV-Q2 (a)); a string key (CV-Q7 (a)); a key no
             // index leads with; a prefix no index continues with the key;
             // mixed directions.
             "SELECT id FROM b WHERE owner = 1 ORDER BY qty",
             "SELECT id FROM b ORDER BY sym LIMIT 5",
             "SELECT id FROM b ORDER BY qty LIMIT 5",
             "SELECT id FROM b WHERE sym = 's1' ORDER BY owner LIMIT 5",
             "SELECT id FROM b ORDER BY owner, qty, id DESC LIMIT 5",
         }) {
        const std::string plan = db.Run("ANALYZE " + sql);
        EXPECT_EQ(plan.find("order=index"), std::string::npos) << sql << ": " << plan;
    }
}

// **CV-R2: the key check and the seen set**, against an older view and a
// fresh one. A row moved forward and back in the order column, a round trip
// back to its first key, a covered column moved under one key, and a delete:
// each reply is the sorted reply of the same statement without its LIMIT,
// which keeps the sort (CV-Q2 (a)), under the same view.
TEST(IndexContractTest, AnOrderedWalkEmitsEachRowWhereItsViewFilesIt) {
    Instance db(/*indexes=*/true);
    LoadMaintained(db);
    const std::vector<std::pair<std::string, std::string>> shapes = {
        {"SELECT id, qty FROM b WHERE owner = 1 ORDER BY qty", " LIMIT 50"},
        {"SELECT id, owner, qty FROM b ORDER BY owner, qty", " LIMIT 100"},
        {"SELECT id, owner FROM b ORDER BY owner", " LIMIT 100"},
        {"SELECT id, qty FROM b WHERE owner = 1 ORDER BY qty DESC, id DESC", " LIMIT 50"},
        {"SELECT id, owner FROM b ORDER BY owner DESC, id DESC", " LIMIT 100"},
    };
    const auto same = [&](Session* s, const char* when) {
        for (const auto& [base, limit] : shapes) {
            const std::string sorted = s != nullptr ? db.Run(*s, base) : db.Run(base);
            const std::string walked = s != nullptr ? db.Run(*s, base + limit) : db.Run(base + limit);
            EXPECT_EQ(walked, sorted) << when << ": " << base;
            EXPECT_NE(db.Run("ANALYZE " + base + limit).find("order=index_"),
                      std::string::npos)
                << base;
        }
    };
    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    same(&reader, "before the moves");
    db.Ok("UPDATE b SET qty = 3 WHERE id = 2");   // forward: 1 -> 3
    db.Ok("UPDATE b SET qty = 0 WHERE id = 12");  // backward: 3 -> 0
    db.Ok("UPDATE b SET qty = 2 WHERE id = 17");  // a round trip: 0 -> 2 -> 0
    db.Ok("UPDATE b SET qty = 0 WHERE id = 17");
    db.Ok("UPDATE b SET owner = 3 WHERE id = 22");  // the prefix moved
    db.Ok("UPDATE b SET qty = 5 WHERE id = 27");    // `by_owner`'s covered column
    db.Ok("DELETE FROM b WHERE id = 32");
    same(&reader, "an older view");
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
    same(nullptr, "a fresh view");
}

// A view older than the index: a statement with no conjunct, a scan before
// CV, now walks the index the backfill built, and must reach every version
// the view sees through it (IX10a).
TEST(IndexContractTest, AnOrderedWalkUnderAViewOlderThanItsIndex) {
    Instance db(/*indexes=*/true);
    LoadPlain(db);
    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    const std::string sorted = db.Run(reader, "SELECT id, owner, qty FROM b ORDER BY owner, qty");
    db.Ok("UPDATE b SET qty = 6 WHERE id = 10");
    db.Ok("DELETE FROM b WHERE id = 11");
    ASSERT_EQ(db.Run("CREATE INDEX late ON b (owner, qty)").substr(0, 7), "CREATED");
    const std::string sql = "SELECT id, owner, qty FROM b ORDER BY owner, qty LIMIT 100";
    EXPECT_NE(db.Run(reader, "ANALYZE " + sql).find("order=index_asc"), std::string::npos);
    EXPECT_EQ(db.Run(reader, sql), sorted);
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
}

// The decline keeps the walk's tie order (CV-Q4 (a)): a descending order
// with ties, which `plain` sorts ascending within each tie and so cannot
// stand beside it, against `indexes = off`, whose step declines to the
// walk that sorts into the index's order reversed.
TEST(IndexContractTest, TheDeclineReturnsAReverseWalksTiesAsTheWalkDoes) {
    Instance maintained(/*indexes=*/true);
    Instance ignored(/*indexes=*/false);
    LoadMaintained(maintained);
    LoadMaintained(ignored);
    for (const std::string sql : {
             "SELECT id, qty FROM b WHERE owner = 1 ORDER BY qty DESC LIMIT 6",
             "SELECT id, owner FROM b ORDER BY owner DESC LIMIT 25",
             "SELECT id, owner, qty FROM b ORDER BY owner DESC, qty DESC LIMIT 30 OFFSET 4",
             "SELECT id, owner FROM b ORDER BY owner LIMIT 25",
         }) {
        EXPECT_NE(maintained.Run("ANALYZE " + sql).find("order=index_"), std::string::npos) << sql;
        EXPECT_EQ(maintained.Run(sql), ignored.Run(sql)) << sql;
    }
}

TEST(IndexContractTest, AnOldSnapshotFindsItsVersionThroughTheStaleEntry) {
    // The case removal would break, and the reason §2 calls it *incorrect*
    // rather than merely unnecessary. A repeatable-read reader holds a view
    // from before the update; the entry naming the old key is exactly what
    // it must reach its version through.
    Instance db(/*indexes=*/true);
    LoadMaintained(db);

    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    const std::string before = db.Run(reader, "SELECT id FROM b WHERE owner = 1");

    // A second session moves a row out of owner = 1.
    db.Ok("UPDATE b SET owner = 77 WHERE id = 2");

    EXPECT_EQ(db.Run(reader, "SELECT id FROM b WHERE owner = 1"), before)
        << "the old snapshot lost a row when the key moved under it";
    // ...and does not see the row under its new key either.
    EXPECT_EQ(db.Run(reader, "SELECT id FROM b WHERE owner = 77"),
              db.Run(reader, "SELECT id FROM b WHERE owner = 12345"));
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");

    // A fresh reader sees the move.
    EXPECT_NE(db.Run("SELECT id FROM b WHERE owner = 77").find('2'), std::string::npos);
}

TEST(IndexContractTest, ADeletedRowsEntrySurvivesAndStillReturnsNothing) {
    // DELETE does not touch the index (removal is forbidden), so the only
    // thing keeping the row out of the answer is the visibility predicate -
    // which an index step reaches through AcceptTupleAt like every other
    // kind.
    Instance db(/*indexes=*/true);
    Instance plain(/*indexes=*/true);
    Schema(db);
    Indexes(db);
    Schema(plain);
    for (Instance* i : {&db, &plain}) {
        ASSERT_EQ(i->Run("INSERT INTO b VALUES (5, 1, 'a', 1)").substr(0, 8), "INSERTED");
        ASSERT_EQ(i->Run("INSERT INTO b VALUES (5, 2, 'b', 2)").substr(0, 8), "INSERTED");
        ASSERT_EQ(i->Run("DELETE FROM b WHERE id = 1").substr(0, 7), "DELETED");
    }

    EXPECT_EQ(db.Run("SELECT id FROM b WHERE owner = 5"),
              plain.Run("SELECT id FROM b WHERE owner = 5"));
    // The entry is still there - that is the point.
    const std::string shown = db.Run("SELECT name, entries FROM sys.indexes");
    EXPECT_EQ(testing_view::ReadViewText(shown).Find("name", "by_owner", "entries"), "2")
        << shown;
}

// ---- Truncation: two keys sharing a prefix -------------------------------

TEST(IndexContractTest, TwoStringKeysSharingATruncatedPrefixStayDistinct) {
    // A string key is stored truncated (spec §6), so these two encode
    // identically. That is a *false positive* the read-time key re-check
    // subtracts - and this is the test that says the re-check is real rather
    // than assumed.
    Instance db(/*indexes=*/true);
    Instance plain(/*indexes=*/true);
    const std::string base(exec::kIndexStringKeyBytes, 'x');

    for (Instance* i : {&db, &plain}) {
        ASSERT_EQ(i->Run("CREATE TABLE t (id int64, sym varchar) BTREE").substr(0, 7), "CREATED");
    }
    ASSERT_EQ(db.Run("CREATE INDEX ix ON t (sym)").substr(0, 7), "CREATED");
    for (Instance* i : {&db, &plain}) {
        ASSERT_EQ(i->Run("INSERT INTO t VALUES ('" + base + "aaa')").substr(0, 8), "INSERTED");
        ASSERT_EQ(i->Run("INSERT INTO t VALUES ('" + base + "zzz')").substr(0, 8), "INSERTED");
        ASSERT_EQ(i->Run("INSERT INTO t VALUES ('" + base + "aaa')").substr(0, 8), "INSERTED");
    }

    for (const std::string& sql :
         {"SELECT id FROM t WHERE sym = '" + base + "aaa'",
          "SELECT id FROM t WHERE sym = '" + base + "zzz'",
          "SELECT id FROM t WHERE sym = '" + base + "qqq'"}) {
        EXPECT_EQ(db.Run(sql), plain.Run(sql)) << sql;
    }

    // And the index really was consulted - all three entries share one key,
    // so the probe scans three and returns one.
    const std::string plan = db.Run("ANALYZE SELECT id FROM t WHERE sym = '" + base + "zzz'");
    EXPECT_NE(plan.find("index_scanned=3"), std::string::npos) << plan;
    EXPECT_NE(plan.find("matched=1"), std::string::npos) << plan;
}

TEST(IndexContractTest, ASpilledCoveredValueKeepsItsRowRatherThanDecidingIt) {
    // The conservative direction of the covering filter, and the one a
    // mutation test found unexercised. A covered value longer than the
    // inline cell lives in the var-heap, so the entry carries a *pointer*
    // and not the bytes - and resolving one would be a page fetch under the
    // index leaf's span, which I15's R1 forbids. So the entry cannot decide
    // and the row must be kept for the base read to filter.
    //
    // Wrong in this direction costs a wasted descent. Wrong in the other
    // costs a row, silently, and only for values long enough to spill.
    Instance db(/*indexes=*/true);
    Instance plain(/*indexes=*/true);
    const std::string long_a(200, 'a');
    const std::string long_b(200, 'b');

    for (Instance* i : {&db, &plain}) {
        ASSERT_EQ(i->Run("CREATE TABLE t (id int64, k int64, note varchar) BTREE").substr(0, 7),
                  "CREATED");
    }
    ASSERT_EQ(db.Run("CREATE INDEX ix ON t (k) COVERING (note)").substr(0, 7), "CREATED");
    for (Instance* i : {&db, &plain}) {
        ASSERT_EQ(i->Run("INSERT INTO t VALUES (1, '" + long_a + "')").substr(0, 8), "INSERTED");
        ASSERT_EQ(i->Run("INSERT INTO t VALUES (1, '" + long_b + "')").substr(0, 8), "INSERTED");
        ASSERT_EQ(i->Run("INSERT INTO t VALUES (1, 'short')").substr(0, 8), "INSERTED");
    }

    const std::vector<std::string> kChecks = {
        "SELECT id FROM t WHERE k = 1 AND note = '" + long_a + "'",
        "SELECT id FROM t WHERE k = 1 AND note = 'short'",
        "SELECT id FROM t WHERE k = 1 AND note = 'absent'",
        "SELECT id, note FROM t WHERE k = 1"};
    for (const std::string& sql : kChecks) {
        EXPECT_EQ(db.Run(sql), plain.Run(sql)) << sql;
    }

    // The index was used, and the spilled rows were *not* filtered out of
    // it - one short value could be decided, the two long ones could not.
    const std::string plan =
        db.Run("ANALYZE SELECT id FROM t WHERE k = 1 AND note = '" + long_a + "'");
    EXPECT_NE(plan.find("index_scanned=3"), std::string::npos) << plan;
    EXPECT_EQ(plan.find("index_filtered=2"), std::string::npos)
        << "a spilled covered value was decided from the entry: " << plan;
}

// ---- A row with several entries under a covering filter (AT-S22) -------
//
// Maintenance is append-only, so one row can own several entries, and a
// stale one can be the first the walk meets. The covering filter judges an
// entry by its own covered bytes; the tuple key dedup stops a row resolving twice.
// If the dedup claims the tuple key before the filter has passed the entry, a
// stale entry that fails the filter takes the row down with it, and the
// current entry - which would pass - is skipped as a duplicate: a quiet
// wrong answer, the one kind index.md §1 forbids outright.

TEST(IndexContractTest, ARowWhoseKeyAndCoveredColumnMovedTogetherSurvivesItsStaleEntry) {
    // The entry's reproduction: (2, tuple key 1, c = 10) is walked before
    // (5, tuple key 1, c = 20), and only the second passes `c = 20`.
    Instance db(/*indexes=*/true);
    Instance plain(/*indexes=*/true);
    for (Instance* i : {&db, &plain}) {
        i->Ok("CREATE TABLE t (id int64, a int64, c int64) BTREE");
    }
    db.Ok("CREATE INDEX ix ON t (a) COVERING (c)");
    for (Instance* i : {&db, &plain}) {
        i->Ok("INSERT INTO t VALUES (2, 10)");
        i->Ok("UPDATE t SET a = 5, c = 20 WHERE id = 1");
    }

    const std::string sql = "SELECT id FROM t WHERE a >= 1 AND a <= 10 AND c = 20";
    EXPECT_EQ(plain.Run(sql), "id\\n1");
    EXPECT_EQ(db.Run(sql), plain.Run(sql)) << "the stale entry dropped the row";
    const std::string plan = db.Run("ANALYZE " + sql);
    EXPECT_NE(plan.find("IndexRange"), std::string::npos) << plan;
    EXPECT_NE(plan.find("index_scanned=2"), std::string::npos) << plan;
    // `index_filtered` counts entries: the stale one here, though the row was
    // resolved by its other...
    EXPECT_EQ(MeterOf(plan, "index_filtered"), 1u) << plan;
    EXPECT_EQ(MeterOf(plan, "index_resolved"), 1u) << plan;
    // ...and both where both fail.
    const std::string none = "SELECT id FROM t WHERE a >= 1 AND a <= 10 AND c = 99";
    EXPECT_EQ(db.Run(none), plain.Run(none));
    EXPECT_EQ(MeterOf(db.Run("ANALYZE " + none), "index_filtered"), 2u);
}

TEST(IndexContractTest, AnOldSnapshotKeepsItsRowWhenOnlyTheCoveredColumnMoved) {
    // The entry's second case: an update of `c` alone appends an entry with
    // the same (key, tuple key), placed in its run by its covered bytes - the
    // cell's own, little-endian, so `c = 10` sorts before `c = 20`. An older
    // snapshot, whose version carries the old `c = 20`, therefore meets the
    // new entry first, and the new `c` fails its predicate.
    Instance db(/*indexes=*/true);
    Instance plain(/*indexes=*/true);
    for (Instance* i : {&db, &plain}) {
        i->Ok("CREATE TABLE t (id int64, a int64, c int64) BTREE");
    }
    db.Ok("CREATE INDEX ix ON t (a) COVERING (c)");
    const std::string sql = "SELECT id FROM t WHERE a = 2 AND c = 20";
    for (Instance* i : {&db, &plain}) {
        i->Ok("INSERT INTO t VALUES (2, 20)");
        Session reader;
        ASSERT_EQ(i->Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
        ASSERT_EQ(i->Run(reader, sql), "id\\n1");
        i->Ok("UPDATE t SET c = 10 WHERE id = 1");
        EXPECT_EQ(i->Run(reader, sql), "id\\n1")
            << (i == &db ? "the indexed" : "the plain") << " reader lost its version's row";
        ASSERT_EQ(i->Run(reader, "COMMIT").substr(0, 6), "COMMIT");
        EXPECT_EQ(i->Run(sql), "id") << "a fresh reader sees the new c";
    }
    // The indexed instance probed, or the cell tested nothing.
    EXPECT_NE(db.Run("ANALYZE " + sql).find("IndexProbe"), std::string::npos)
        << db.Run("ANALYZE " + sql);
}

// ---- A long chain an open snapshot holds is walked whole -------------------
//
// `CREATE INDEX`'s backfill appends one entry per version a reader can reach -
// the current one, then each older one down the undo chain - and an append
// that fails inside that walk refuses the CREATE INDEX. Published without
// that version's entry, an old snapshot whose version it was would reach its
// row through no entry, the quiet wrong answer index.md §1 forbids. A row
// whose covered column moved 1,500 times under an open snapshot is a chain of
// one run of (key, tuple key) entries, which divides cleanly since IX4b.

TEST(IndexContractTest, ALongChainAnOpenSnapshotHoldsIsIndexedWhole) {
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, c int64) BTREE");
    db.Ok("INSERT INTO t VALUES (2, 0)");
    const std::string sql = "SELECT id FROM t WHERE a = 2 AND c = 0";
    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    // The snapshot sees c = 0 and holds it; one row then moves c 1,500 times.
    ASSERT_EQ(db.Run(reader, sql), "id\\n1");
    for (int c = 1; c <= 1500; ++c) {
        db.Ok("UPDATE t SET c = " + std::to_string(c) + " WHERE id = 1");
    }

    const std::string created = db.Run("CREATE INDEX ix ON t (a) COVERING (c)");
    ASSERT_EQ(created.rfind("CREATED", 0), 0u) << created;
    EXPECT_NE(db.Run("ANALYZE " + sql).find("IndexProbe"), std::string::npos);
    EXPECT_EQ(db.Run(reader, sql), "id\\n1")
        << "the backfill published an index missing the old snapshot's version";
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE a = 2 AND c = 1500"), "id\\n1");
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
}

// ---- The backfill walks as deep as a reader can, and no deeper -------------
//
// A version superseded by a writer every reader sees is reachable by none:
// readers stop above it, and the undo purge may recycle its record. The
// backfill stops where the oldest live snapshot would - deep enough for that
// snapshot's version, and no further, so a chain nobody can reach neither
// refuses the index nor is followed into recycled undo.

TEST(IndexContractTest, ABackfillReachesTheVersionAnOpenSnapshotSees) {
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, c int64) BTREE");
    db.Ok("INSERT INTO t VALUES (2, 0)");
    const std::string old_sql = "SELECT id FROM t WHERE a = 2 AND c = 0";
    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    ASSERT_EQ(db.Run(reader, old_sql), "id\\n1");
    for (int c = 1; c <= 20; ++c) {
        db.Ok("UPDATE t SET c = " + std::to_string(c) + " WHERE id = 1");
    }

    ASSERT_EQ(db.Run("CREATE INDEX ix ON t (a) COVERING (c)").substr(0, 7), "CREATED");
    EXPECT_NE(db.Run("ANALYZE " + old_sql).find("IndexProbe"), std::string::npos);
    EXPECT_EQ(db.Run(reader, old_sql), "id\\n1")
        << "the backfill stopped above the version the open snapshot sees";
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE a = 2 AND c = 20"), "id\\n1");
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
}

TEST(IndexContractTest, ABackfillReachesADeletedRowsVersionAnOpenSnapshotSees) {
    // A delete-mark changes no tuple bytes: the walk steps over its empty
    // image and on to the version the snapshot holds.
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, c int64) BTREE");
    db.Ok("INSERT INTO t VALUES (2, 0)");
    const std::string old_sql = "SELECT id FROM t WHERE a = 2 AND c = 0";
    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    ASSERT_EQ(db.Run(reader, old_sql), "id\\n1");
    db.Ok("UPDATE t SET c = 1 WHERE id = 1");
    db.Ok("DELETE FROM t WHERE id = 1");

    ASSERT_EQ(db.Run("CREATE INDEX ix ON t (a) COVERING (c)").substr(0, 7), "CREATED");
    EXPECT_NE(db.Run("ANALYZE " + old_sql).find("IndexProbe"), std::string::npos);
    EXPECT_EQ(db.Run(reader, old_sql), "id\\n1");
    EXPECT_EQ(db.Run(old_sql), "id");
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
}

TEST(IndexContractTest, ABackfillPastEveryReaderIndexesOnlyWhatAReaderCanReach) {
    // The chain above with no snapshot left to reach it: the index is built
    // from the current version alone.
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, c int64) BTREE");
    db.Ok("INSERT INTO t VALUES (2, 0)");
    for (int c = 1; c <= 1500; ++c) {
        db.Ok("UPDATE t SET c = " + std::to_string(c) + " WHERE id = 1");
    }

    const std::string created = db.Run("CREATE INDEX ix ON t (a) COVERING (c)");
    ASSERT_EQ(created.substr(0, 7), "CREATED") << created;
    const std::string sql = "SELECT id FROM t WHERE a = 2 AND c = 1500";
    EXPECT_NE(db.Run("ANALYZE " + sql).find("IndexProbe"), std::string::npos);
    EXPECT_EQ(db.Run(sql), "id\\n1");
    EXPECT_EQ(db.Run("SELECT id FROM t WHERE a = 2 AND c = 0"), "id");
}

// ---- Damage: a corrupted index page must fail, not mis-answer ------------

TEST(IndexContractTest, ACorruptedIndexPageFailsRatherThanReturningWrongRows) {
    // The counterpart of the waystone suite's corrupted-trail case, and it
    // has to come out the other way. A trail is advisory, so damage is a
    // miss and the statement falls through; an index is authoritative, so
    // damage has no fall-through that could be correct - it must be an
    // error. Returning *plausible* rows is the one outcome neither structure
    // may produce.
    Instance db(/*indexes=*/true);
    LoadMaintained(db);
    ASSERT_NE(db.Run("SELECT id FROM b WHERE owner = 1").rfind("ERR", 0), 0u);

    auto row = IndexByName(db.catalog(), "by_owner");
    ASSERT_TRUE(row.ok()) << row.status().message();

    // Claim more entries than the page can hold. A build that trusted the
    // count would read past the array and answer from whatever was there.
    auto page = db.store().Get(row.value().root_page_id);
    ASSERT_TRUE(page.ok());
    const std::uint16_t absurd = 60000;
    std::memcpy(page.value().bytes().data() + index::kIndexHeaderOffset +
                    index::kIndexLeafNrEntriesOffset,
                &absurd, sizeof(absurd));

    const std::string out = db.Run("SELECT id FROM b WHERE owner = 1");
    EXPECT_EQ(out.rfind("ERR", 0), 0u) << "a corrupted index answered a query: " << out;
}

TEST(IndexContractTest, AnIndexWhoseWidthsDisagreeWithItsCatalogRowIsCorruption) {
    // The checked half of index_page.hpp's redundancy, reached through a
    // statement rather than through the storage layer - which is where it
    // has to hold, because that is where a wrong answer would come out.
    Instance db(/*indexes=*/true);
    LoadMaintained(db);

    auto row = IndexByName(db.catalog(), "by_sym");
    ASSERT_TRUE(row.ok());
    auto page = db.store().Get(row.value().root_page_id);
    ASSERT_TRUE(page.ok());
    const std::uint16_t wrong = 3;
    std::memcpy(page.value().bytes().data() + index::kIndexHeaderOffset +
                    index::kIndexLeafKeyWidthOffset,
                &wrong, sizeof(wrong));

    const std::string out = db.Run("SELECT id FROM b WHERE sym = 's1'");
    EXPECT_EQ(out.rfind("ERR", 0), 0u) << out;
}

TEST(IndexContractTest, TwoIndexStepsInOneChainDoNotShareOnePhaseTwoBuffer) {
    // **The nested case the shared query set cannot express**, because every
    // statement in it opens one relation. A join whose *both* sides are
    // served by an index puts two index steps in one chain, and the inner
    // one runs inside the outer one's phase-2 loop - so the runner-held
    // scratch that carries phase 1's tuple keys to phase 2 is live on two frames at
    // once. Sharing it made the outer step resolve the inner step's tuple keys and
    // drop eleven of thirteen rows: the index changed the reply, which is
    // the one thing §1 does not allow it to do.
    Instance on(/*indexes=*/true);
    Instance off(/*indexes=*/false);
    LoadMaintained(on);
    LoadMaintained(off);

    const std::string sql =
        "SELECT a.id, c.id FROM b AS a JOIN b AS c ON a.qty = c.qty "
        "WHERE a.owner = 1 AND c.owner = 2";
    EXPECT_EQ(on.Run(sql), off.Run(sql));
}

// ---- PLAN-AG-001: a step that stops reads what it needs --------------------

// `m`: 3,000 rows, 1,000 to a `g`, so a run spans several leaves and several
// passes; `n`: eight rows naming the last `v` of each `g`; `o`: ids 0..11.
void LoadStream(Instance& db, const std::string& form, bool indexes) {
    db.Ok("CREATE TABLE m (id int64 PRIMARY KEY, g int64, k int64, v int64, c int64) " + form);
    db.Ok("CREATE TABLE n (id int64 PRIMARY KEY, a int64) " + form);
    db.Ok("CREATE TABLE o (id int64 PRIMARY KEY, x int64) " + form);
    if (indexes) {
        db.Ok("CREATE INDEX m_g ON m (g) COVERING (c)");
        db.Ok("CREATE INDEX m_gk ON m (g, k)");
        db.Ok("CREATE UNIQUE INDEX m_v ON m (v)");
        db.Ok("CREATE INDEX n_a ON n (a)");
    }
    for (int from = 1; from <= 3000; from += 500) {
        std::string sql = "INSERT INTO m (id, g, k, v, c) VALUES ";
        for (int i = from; i < from + 500; ++i) {
            sql += (i == from ? "(" : ", (") + std::to_string(i) + ", " + std::to_string(i % 3) +
                   ", " + std::to_string(i % 50) + ", " + std::to_string(i) + ", 0)";
        }
        db.Ok(sql);
    }
    for (int i = 1; i <= 8; ++i) {
        db.Ok("INSERT INTO n (id, a) VALUES (" + std::to_string(i) + ", " +
              std::to_string(2992 + i) + ")");
    }
    for (int i = 1; i <= 12; ++i) {
        db.Ok("INSERT INTO o (id, x) VALUES (" + std::to_string(i) + ", " +
              std::to_string(i - 1) + ")");
    }
    // A covered column moved, a key that left and came back, a key that left,
    // a key deleted and one placed again.
    db.Ok("UPDATE m SET c = 1 WHERE id = 1");
    db.Ok("UPDATE m SET c = 2 WHERE id = 1");
    db.Ok("UPDATE m SET g = 7 WHERE id = 4");
    db.Ok("UPDATE m SET g = 1 WHERE id = 4");
    db.Ok("UPDATE m SET g = 2 WHERE id = 7");
    db.Ok("UPDATE m SET c = 2994 WHERE id = 2999");  // the one `c` that `n` names
    db.Ok("DELETE FROM m WHERE id = 10");
    db.Ok("DELETE FROM m WHERE id = 13");
    db.Ok("INSERT INTO m (id, g, k, v, c) VALUES (13, 1, 5, 5000, 0)");
}

const std::vector<std::string>& StreamQueries() {
    static const std::vector<std::string> kQueries = {
        "SELECT id, c FROM m WHERE g = 1 LIMIT 1",
        "SELECT id, c FROM m WHERE g = 1 LIMIT 5",
        "SELECT id FROM m WHERE g = 1 LIMIT 40 OFFSET 700",
        "SELECT id FROM m WHERE g = 1 LIMIT 5000",
        "SELECT id FROM m WHERE g = 1 AND v > 2900 LIMIT 5",
        "SELECT id FROM m WHERE g = 1 AND c = 2 LIMIT 5",
        "SELECT id FROM m WHERE g = 1 AND c = 1 LIMIT 5",
        "SELECT id FROM m WHERE g = 7 LIMIT 5",
        "SELECT id FROM m WHERE g = 1 AND k = 5 LIMIT 7",
        "SELECT m.id, n.id FROM m JOIN n ON n.a = m.v WHERE m.g = 1 LIMIT 2",
        // Sub-chains: found in the first pass, in a later one, never.
        "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.g = o.x)",
        "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.g = o.x AND m.v > 2990)",
        "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.g = o.x AND m.v < 0)",
        "SELECT id FROM o WHERE NOT EXISTS (SELECT * FROM m WHERE m.g = o.x)",
        "SELECT id FROM o WHERE NOT EXISTS (SELECT * FROM m WHERE m.g = o.x AND m.v > 2990)",
        "SELECT id FROM o WHERE 2999 IN (SELECT v FROM m WHERE m.g = o.x)",
        "SELECT id FROM o WHERE x IN (SELECT g FROM m WHERE m.g = o.x AND m.v > 2990)",
        "SELECT id FROM o WHERE x NOT IN (SELECT g FROM m WHERE m.g = o.x AND m.v > 2990)",
        "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.g BETWEEN 1 AND 2 AND m.k = o.x "
        "AND m.v > 2900)",
        // Two index steps in one sub-chain, the first over several passes: the
        // second one's bounds must not become the first one's (its own row's).
        "SELECT id FROM o WHERE EXISTS (SELECT m.id FROM m JOIN n ON n.a = m.v WHERE m.g = o.x)",
        // Here the second one's bound (`c`, 0) is below the first one's (`g`).
        "SELECT id FROM o WHERE EXISTS (SELECT m.id FROM m JOIN n ON n.a = m.c WHERE m.g = o.x)",
        "SELECT id FROM o WHERE NOT EXISTS "
        "(SELECT m.id FROM m JOIN n ON n.a = m.v WHERE m.g = o.x AND n.a > 2999)",
    };
    return kQueries;
}

TEST(IndexContractTest, AStepThatStopsAnswersAsTheWalk) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance on(/*indexes=*/true);
        Instance off(/*indexes=*/false);
        Instance plain(/*indexes=*/true);
        LoadStream(on, form, /*indexes=*/true);
        LoadStream(off, form, /*indexes=*/true);
        LoadStream(plain, form, /*indexes=*/false);
        for (const std::string& sql : StreamQueries()) {
            const bool paged = sql.find(" LIMIT ") != std::string::npos;
            const std::string got = on.Run(sql);
            if (form == "BTREE" || !paged) {
                EXPECT_EQ(got, off.Run(sql)) << form << ", indexes = off: " << sql;
                EXPECT_EQ(got, plain.Run(sql)) << form << ", no index: " << sql;
            }
            if (paged) {
                // A heap's walk is in page order, so a `LIMIT` there is held to
                // the collection's own reply, which a pinned `PROBE` keeps.
                const std::string pin = " PLAN STRICT (ACCESS m INDEX " +
                                        std::string(sql.find("k = 5") != std::string::npos
                                                        ? "m_gk"
                                                        : "m_g") +
                                        " (PROBE))";
                EXPECT_EQ(got, on.Run(sql + pin)) << form << ", the collection: " << sql;
            }
        }
        // The same after the indexes are gone.
        for (const char* name : {"m_g", "m_gk", "m_v", "n_a"}) {
            on.Ok(std::string("DROP INDEX ") + name);
        }
        for (const std::string& sql : StreamQueries()) {
            EXPECT_EQ(on.Run(sql), plain.Run(sql)) << form << ", dropped: " << sql;
        }
    }
}

TEST(IndexContractTest, AStepThatStopsReadsWhatItNeeds) {
    Instance db(/*indexes=*/true);
    LoadStream(db, "BTREE", /*indexes=*/true);
    const auto scanned = [&](const std::string& sql) {
        const std::string plan = db.Run("ANALYZE " + sql);
        return MeterOf(plan.substr(plan.find("order=index_asc")), "index_scanned");
    };
    // What the first pass holds: the rows asked for, or eight.
    EXPECT_EQ(scanned("SELECT id FROM m WHERE g = 0 LIMIT 5"), 8u);
    EXPECT_EQ(scanned("SELECT id FROM m WHERE g = 0 LIMIT 40"), 40u);
    // Three outer rows find a run and nine do not.
    EXPECT_LE(scanned("SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.g = o.x)"), 30u);
    // A join inside the sub-chain is the native chain's, and streams.
    EXPECT_GT(scanned("SELECT id FROM o WHERE EXISTS "
                      "(SELECT m.id FROM m JOIN n ON n.a = m.v WHERE m.g = o.x)"),
              72u);  // past the first pass: 8, then 64
    // Read whole, each entry once, where no row passes.
    EXPECT_EQ(scanned("SELECT id FROM m WHERE g = 0 AND v < 0 LIMIT 5"), 1000u);
    // The steps left to the collection: a partial prefix, a range, a value
    // list, a unique index, an aggregate, no LIMIT, a scalar subquery.
    for (const std::string sql : {
             "SELECT id FROM m WHERE g BETWEEN 1 AND 2 LIMIT 5",
             "SELECT id FROM m WHERE g IN (1, 2) LIMIT 5",
             "SELECT id FROM m WHERE v = 9 LIMIT 5",
             "SELECT id FROM m WHERE g = 1",
             "SELECT COUNT(*) FROM m WHERE g = 1",
             "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.v = o.x)",
             "SELECT id FROM o WHERE x = (SELECT k FROM m WHERE m.g = o.x AND m.v = 9)",
         }) {
        EXPECT_EQ(db.Run("ANALYZE " + sql).find("order=index"), std::string::npos) << sql;
    }
}

TEST(IndexContractTest, APinnedFormIsHonouredWhereAStepStops) {
    Instance db(/*indexes=*/true);
    LoadStream(db, "BTREE", /*indexes=*/true);
    const std::string sql = "SELECT id FROM m WHERE g = 1 LIMIT 5";
    EXPECT_NE(db.Run("ANALYZE " + sql).find("INDEX m_g (ORDERED)"), std::string::npos);
    const std::string probe = sql + " PLAN STRICT (ACCESS m INDEX m_g (PROBE))";
    const std::string ordered = sql + " PLAN STRICT (ACCESS m INDEX m_g (ORDERED))";
    EXPECT_EQ(db.Run("ANALYZE " + probe).find("order=index"), std::string::npos);
    EXPECT_NE(db.Run("ANALYZE " + ordered).find("order=index_asc"), std::string::npos);
    EXPECT_EQ(db.Run(probe), db.Run(sql));
    EXPECT_EQ(db.Run(ordered), db.Run(sql));
}

// `UPDATE ... FROM` reads a second row, which is its refusal (BU-Q16): one row
// two entries name must not read as two, and two rows must.
TEST(IndexContractTest, AnUpdateFromCountsRowsAndNotEntries) {
    Instance db(/*indexes=*/true);
    LoadStream(db, "BTREE", /*indexes=*/true);
    db.Ok("UPDATE m SET g = 100 WHERE id = 1");
    db.Ok("UPDATE m SET c = 5 WHERE id = 1");
    db.Ok("UPDATE m SET c = 6 WHERE id = 1");
    db.Ok("UPDATE o SET x = 100 WHERE id = 2");
    EXPECT_EQ(db.Run("UPDATE o SET x = 200 FROM m WHERE m.g = o.x AND o.id = 2").substr(0, 7),
              "UPDATED");
    EXPECT_EQ(db.Run("SELECT x FROM o WHERE id = 2"),
              db.Run("SELECT x FROM o WHERE x = 200"));
    EXPECT_EQ(db.Run("UPDATE o SET x = 300 FROM m WHERE m.g = o.x AND o.id = 3").substr(0, 3),
              "ERR");
}

// A view older than the moves finds its rows through the entries they left.
TEST(IndexContractTest, AStepThatStopsUnderAnOlderView) {
    Instance db(/*indexes=*/true);
    LoadStream(db, "BTREE", /*indexes=*/true);
    const std::vector<std::string> sqls = {
        "SELECT id, c FROM m WHERE g = 1 LIMIT 5",
        "SELECT id FROM m WHERE g = 1 AND v > 2900 LIMIT 50",
        "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.g = o.x)",
        "SELECT id FROM o WHERE NOT EXISTS (SELECT * FROM m WHERE m.g = o.x AND m.v > 2990)"};
    Session reader;
    ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
    std::vector<std::string> before;
    for (const std::string& sql : sqls) before.push_back(db.Run(reader, sql));
    db.Ok("UPDATE m SET g = 8 WHERE id < 20 AND g = 1");
    db.Ok("UPDATE m SET c = 9 WHERE id > 2900 AND g = 1");
    db.Ok("DELETE FROM m WHERE v > 2985");
    for (std::size_t i = 0; i < sqls.size(); ++i) {
        EXPECT_EQ(db.Run(reader, sqls[i]), before[i]) << sqls[i];
        EXPECT_NE(db.Run(sqls[i]), before[i]) << sqls[i] << ": the writes changed nothing";
    }
    ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
}

// ---- PLAN-AG-001: an entry judged by its whole key (index.md §7) -----------

// `m`: 600 rows, 200 to an `a`, under one three-column index and one whose
// second column is a string longer than the key's cut; `o`: ids 1..12.
void LoadEntryTests(Instance& db, const std::string& form, bool indexes) {
    db.Ok("CREATE TABLE m (id int64 PRIMARY KEY, a int64, k int64, g int64, s varchar, c int64) " +
          form);
    db.Ok("CREATE TABLE o (id int64 PRIMARY KEY, x int64) " + form);
    if (indexes) {
        db.Ok("CREATE INDEX m_akg ON m (a, k, g) COVERING (c)");
        db.Ok("CREATE INDEX m_gs ON m (g, s)");
    }
    const std::string cut(32, 'p');
    std::string sql = "INSERT INTO m (id, a, k, g, s, c) VALUES ";
    for (int i = 1; i <= 600; ++i) {
        sql += (i == 1 ? "(" : ", (") + std::to_string(i) + ", " + std::to_string(i % 3) + ", " +
               std::to_string(i % 20) + ", " + std::to_string(i % 7) + ", '" +
               (i % 4 == 0 ? "p" : cut + std::to_string(i % 4)) + "', " + std::to_string(i % 5) +
               ")";
    }
    db.Ok(sql);
    for (int i = 1; i <= 12; ++i) {
        db.Ok("INSERT INTO o (id, x) VALUES (" + std::to_string(i) + ", " +
              std::to_string(i - 1) + ")");
    }
    // A tested column moved, one that left and came back, one moved with the
    // prefix, one beside a covered column; a key deleted, one placed again.
    db.Ok("UPDATE m SET g = 100 WHERE id IN (1, 4, 7)");
    db.Ok("UPDATE m SET g = 101 WHERE id = 10");
    db.Ok("UPDATE m SET g = 3 WHERE id = 10");
    db.Ok("UPDATE m SET a = 2, k = 90, g = 100 WHERE id = 13");
    db.Ok("UPDATE m SET g = 100, c = 9 WHERE id = 16");
    db.Ok("UPDATE m SET s = '" + cut + "9' WHERE id = 7");
    db.Ok("DELETE FROM m WHERE id IN (19, 22)");
    db.Ok("INSERT INTO m (id, a, k, g, s, c) VALUES (22, 1, 5, 100, 'q', 0)");
}

const std::vector<std::string>& EntryTestQueries() {
    static const std::vector<std::string> kQueries = [] {
        const std::string cut(32, 'p');
        std::vector<std::string> out;
        // The conjuncts past the prefix, by every comparison, and beside a
        // range, a list, a covered column and one no entry holds.
        for (const std::string where : std::vector<std::string>{
                 "a = 1 AND g = 100", "a = 1 AND g != 3", "a = 1 AND g < 2", "a = 1 AND g <= 2",
                 "a = 1 AND g > 5", "a = 1 AND g >= 5", "a = 1 AND g = 101", "a = 1 AND g = 3",
                 "a = 1 AND k > 3 AND g < 100", "a = 1 AND k BETWEEN 3 AND 9 AND g = 4",
                 "a = 1 AND k > 3 AND k < 9", "a = 1 AND k >= 3 AND k <= 9 AND k != 5",
                 "a = 1 AND k = 5 AND g != 100", "a BETWEEN 1 AND 2 AND g = 100 AND k > 4",
                 "a IN (1, 2) AND g = 100", "a IN (0, 2) AND a > 0 AND k = 90",
                 "a = 1 AND g = 100 AND c = 9", "a = 1 AND g = 100 AND s = 'q'",
                 "a = 1 AND g > 99999999999", "a = 2 AND k >= 90",
                 // Equal bytes past the cut, and in the padding, decide nothing.
                 "g = 3 AND s = '" + cut + "1'", "g = 3 AND s != '" + cut + "1'",
                 "g = 3 AND s > '" + cut + "1'", "g = 3 AND s >= '" + cut + "2'",
                 "g = 3 AND s < '" + cut + "2'", "g = 3 AND s <= '" + cut + "'",
                 "g = 3 AND s != 'p'", "g = 100 AND s > '" + cut + "1'",
                 "g BETWEEN 3 AND 4 AND s < 'pp'",
                 // A branch is judged by its own conjuncts.
                 "a = 1 AND g = 100 OR g = 3 AND s = 'p'",
                 "a = 1 AND g != 100 AND k > 10 OR id IN (1, 4, 13)"}) {
            out.push_back("SELECT id, g, c FROM m WHERE " + where + " ORDER BY id");
            out.push_back("SELECT COUNT(*) FROM m WHERE " + where);
        }
        for (const char* sql : {
                 // The ordered run, forward and back, and a step that stops.
                 "SELECT id, g FROM m WHERE a = 1 AND g != 3 ORDER BY k, g LIMIT 30",
                 "SELECT id, g FROM m WHERE a = 1 AND g != 3 ORDER BY k DESC, g DESC LIMIT 30",
                 "SELECT id FROM o WHERE EXISTS (SELECT * FROM m WHERE m.a = o.x AND m.g = 100)",
                 "SELECT id FROM o WHERE NOT EXISTS (SELECT * FROM m WHERE m.a = o.x AND m.g = 100 "
                 "AND m.k > 80)",
                 "SELECT id FROM o WHERE x IN (SELECT a FROM m WHERE m.a = o.x AND m.g = 101)",
                 // The collection keyed by an outer row.
                 "SELECT o.id, m.id FROM o JOIN m ON m.a = o.x WHERE m.g = 100 ORDER BY m.id",
                 "SELECT id FROM o WHERE x = (SELECT MIN(a) FROM m WHERE m.a = o.x AND m.g = 100)",
             }) {
            out.push_back(sql);
        }
        return out;
    }();
    return kQueries;
}

TEST(IndexContractTest, AnEntryJudgedByItsWholeKeyChangesNoReply) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance on(/*indexes=*/true);
        Instance off(/*indexes=*/false);
        Instance plain(/*indexes=*/true);
        LoadEntryTests(on, form, /*indexes=*/true);
        LoadEntryTests(off, form, /*indexes=*/true);
        LoadEntryTests(plain, form, /*indexes=*/false);
        int filtered = 0;
        for (const std::string& sql : EntryTestQueries()) {
            const std::string got = on.Run(sql);
            EXPECT_NE(got.rfind("ERR", 0), 0u) << sql << " -> " << got;
            EXPECT_EQ(got, off.Run(sql)) << form << ", indexes = off: " << sql;
            // With no index an order's ties leave as a sort has them.
            if (sql.find(" DESC, ") == std::string::npos) {
                EXPECT_EQ(got, plain.Run(sql)) << form << ", no index: " << sql;
            }
            filtered += on.Run("ANALYZE " + sql).find("index_filtered=") != std::string::npos;
        }
        EXPECT_GT(filtered, 40) << form;
    }
}

TEST(IndexContractTest, AnEntryJudgedByItsWholeKeyUnderAnOlderView) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance db(/*indexes=*/true);
        LoadEntryTests(db, form, /*indexes=*/true);
        Session reader;
        ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
        std::vector<std::string> before;
        for (const std::string& sql : EntryTestQueries()) before.push_back(db.Run(reader, sql));
        db.Ok("UPDATE m SET g = g + 1 WHERE id < 300");
        db.Ok("UPDATE m SET g = 100, s = 'zz' WHERE id > 550");
        db.Ok("UPDATE m SET c = c + 1 WHERE id BETWEEN 300 AND 400");
        db.Ok("DELETE FROM m WHERE id BETWEEN 280 AND 310");
        int moved = 0;
        for (std::size_t i = 0; i < before.size(); ++i) {
            const std::string& sql = EntryTestQueries()[i];
            EXPECT_EQ(db.Run(reader, sql), before[i]) << form << ": " << sql;
            moved += db.Run(sql) != before[i];
        }
        EXPECT_GT(moved, 40) << form;
        ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
    }
}

TEST(IndexContractTest, AnEntryIsAskedWhatItsBoundsDoNotHold) {
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, b int64, c int64, s varchar) BTREE");
    db.Ok("CREATE INDEX t_abc ON t (a, b, c)");
    db.Ok("CREATE INDEX t_cs ON t (c, s)");
    for (int i = 0; i < 40; ++i) {
        db.Ok("INSERT INTO t VALUES (1, " + std::to_string(i % 10) + ", " + std::to_string(i % 4) +
              ", '" + std::string(32, 'p') + std::to_string(i % 2) + "')");
    }
    const auto expect = [&](const std::string& where, std::uint64_t scanned, std::uint64_t filtered,
                            std::uint64_t resolved) {
        const std::string plan = db.Run("ANALYZE SELECT id FROM t WHERE " + where);
        EXPECT_EQ(MeterOf(plan, "index_scanned"), scanned) << plan;
        if (filtered == 0) {
            EXPECT_EQ(plan.find("index_filtered="), std::string::npos) << plan;
        } else {
            EXPECT_EQ(MeterOf(plan, "index_filtered"), filtered) << plan;
        }
        if (resolved == 0) {
            EXPECT_EQ(plan.find("index_resolved="), std::string::npos) << plan;
        } else {
            EXPECT_EQ(MeterOf(plan, "index_resolved"), resolved) << plan;
        }
    };
    expect("a = 1", 40, 0, 40);
    expect("a = 1 AND c = 2", 40, 30, 10);
    expect("a = 1 AND b BETWEEN 2 AND 4", 12, 0, 12);          // the bounds hold it
    expect("a = 1 AND b > 2 AND b < 4", 40, 36, 4);  // no range after a prefix (IX9)
    expect("a > 1 AND a < 3", 40, 40, 0);  // a strict end's equal entries
    expect("a = 1 AND b BETWEEN 2 AND 4 AND c != 0", 12, 4, 8);
    expect("a = 1 AND b = 2 AND c > 1", 4, 2, 2);
    expect("a IN (1, 2) AND c > 2", 40, 30, 10);
    expect("c = 1 AND s = '" + std::string(32, 'p') + "1'", 10, 0, 10);  // cut: undecided
    expect("c = 1 AND s != '" + std::string(32, 'p') + "1'", 10, 0, 10);
    expect("c = 1 AND s > 'q'", 10, 10, 0);
}

// ---- PLAN-AG-001: `CAP n`, an index step's bound on its descents -----------

// A reply's rows sorted, for a heap's walk, which leaves in page order.
std::string SortedReply(const std::string& reply) {
    std::vector<std::string> lines;
    for (std::size_t at = 0; at != std::string::npos;) {
        const std::size_t next = reply.find("\\n", at);
        lines.push_back(reply.substr(at, next == std::string::npos ? next : next - at));
        at = next == std::string::npos ? next : next + 2;
    }
    if (!lines.empty()) std::sort(lines.begin() + 1, lines.end());
    std::string out;
    for (const std::string& line : lines) out += line + "\n";
    return out;
}

// Whether `m` is what the statement itself reads: a clause beside a subquery is
// refused by name (`parser-v2.md` I12), so no cap is asked of one.
bool ReadsM(const std::string& sql) {
    return sql.find(" FROM m WHERE") != std::string::npos && sql.find("(SELECT") == std::string::npos;
}

// What a clause may add to a statement over `m`: every bound against every
// size of result, on an index the engine chooses.
const char* const kCaps[] = {" PLAN (ACCESS m INDEX CAP 1)", " PLAN (ACCESS m INDEX CAP 4)",
                             " PLAN (ACCESS m INDEX CAP 30)", " PLAN (ACCESS m INDEX CAP 5000)"};

TEST(IndexContractTest, ACapChangesNoReply) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance on(/*indexes=*/true);
        Instance off(/*indexes=*/false);
        LoadEntryTests(on, form, /*indexes=*/true);
        LoadEntryTests(off, form, /*indexes=*/true);
        int fell = 0;
        int held = 0;
        int limited = 0;
        for (const std::string& ordered : EntryTestQueries()) {
            if (!ReadsM(ordered) || ordered.find(" LIMIT ") != std::string::npos) continue;
            // With its sort, without it, and under a LIMIT or an OFFSET with
            // and without.
            const std::string bare = ordered.substr(0, ordered.find(" ORDER BY"));
            std::vector<std::string> sqls{ordered, bare};
            if (bare != ordered) {
                sqls.push_back(bare + " LIMIT 7");
                sqls.push_back(bare + " ORDER BY c LIMIT 7");
                sqls.push_back(bare + " OFFSET 3");
                sqls.push_back(bare + " ORDER BY c OFFSET 3");
            }
            for (const std::string& sql : sqls) {
                const std::string want = on.Run(sql);
                const bool limit = sql.find(" LIMIT ") != std::string::npos ||
                                   sql.find(" OFFSET ") != std::string::npos;
                for (const char* cap : kCaps) {
                    std::string got = on.Run(sql + cap);
                    const std::string plan = on.Run("ANALYZE " + sql + cap);
                    const bool declined = plan.find("cap_declined=1") != std::string::npos;
                    // A heap without a LIMIT or an OFFSET answers the same rows
                    // in the walk's order; with one the clause is unmet.
                    if (form == "HEAP" && !limit) {
                        EXPECT_EQ(SortedReply(got), SortedReply(want)) << sql << cap;
                    } else {
                        EXPECT_EQ(got, want) << form << ": " << sql << cap;
                    }
                    if (form == "HEAP" && limit) {
                        EXPECT_NE(plan.find("clause_declined=1"), std::string::npos) << plan;
                        EXPECT_EQ(plan.find(" cap="), std::string::npos) << plan;
                    }
                    EXPECT_EQ(SortedReply(off.Run(sql + cap)), SortedReply(off.Run(sql)))
                        << form << ", indexes = off: " << sql << cap;
                    fell += declined;
                    limited += declined && limit;
                    held += !declined && plan.find(" cap=") != std::string::npos;
                }
            }
        }
        EXPECT_GT(fell, 40) << form;
        EXPECT_GT(held, 40) << form;
        EXPECT_EQ(limited > 0, form == "BTREE") << limited;
    }
}

TEST(IndexContractTest, ACapUnderAnOlderView) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance db(/*indexes=*/true);
        LoadEntryTests(db, form, /*indexes=*/true);
        std::vector<std::string> sqls;
        for (const std::string& sql : EntryTestQueries()) {
            if (!ReadsM(sql)) continue;
            for (const char* cap : kCaps) sqls.push_back(sql + cap);
        }
        Session reader;
        ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
        std::vector<std::string> before;
        for (const std::string& sql : sqls) before.push_back(db.Run(reader, sql));
        db.Ok("UPDATE m SET g = g + 1 WHERE id < 300");
        db.Ok("UPDATE m SET g = 100, s = 'zz' WHERE id > 550");
        db.Ok("DELETE FROM m WHERE id BETWEEN 280 AND 310");
        for (std::size_t i = 0; i < sqls.size(); ++i) {
            EXPECT_EQ(db.Run(reader, sqls[i]), before[i]) << form << ": " << sqls[i];
        }
        ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
    }
}

TEST(IndexContractTest, ACapCountsDescentsAcrossTheWholeStep) {
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, b int64, c int64) BTREE");
    db.Ok("CREATE INDEX t_abc ON t (a, b, c)");
    for (int i = 0; i < 40; ++i) {
        db.Ok("INSERT INTO t VALUES (" + std::to_string(i % 2) + ", " + std::to_string(i % 10) +
              ", " + std::to_string(i % 4) + ")");
    }
    // Two entries for each of ten rows, one descent each.
    db.Ok("UPDATE t SET b = 77 WHERE a = 1 AND c = 1");
    db.Ok("UPDATE t SET b = 1 WHERE a = 1 AND c = 1");
    // `rows` descents: a bound of that many holds, one fewer falls.
    const auto edge = [&](const std::string& where, std::uint64_t rows) {
        const std::string sql = "ANALYZE SELECT id FROM t WHERE " + where + " PLAN (ACCESS t INDEX CAP ";
        const std::string held = db.Run(sql + std::to_string(rows) + ")");
        EXPECT_NE(held.find(" cap=" + std::to_string(rows)), std::string::npos) << held;
        EXPECT_EQ(held.find("cap_declined"), std::string::npos) << held;
        EXPECT_EQ(MeterOf(held, "index_resolved"), rows) << held;
        const std::string fell = db.Run(sql + std::to_string(rows - 1) + ")");
        EXPECT_NE(fell.find("cap_declined=1"), std::string::npos) << fell;
        EXPECT_EQ(fell.find("index_resolved="), std::string::npos) << fell;
        EXPECT_GE(MeterOf(fell, "examined"), 40u) << fell;
    };
    edge("a = 0", 20);
    edge("a = 1", 20);             // a row under two entries is one descent
    edge("a = 0 AND c = 2", 10);   // an entry a test drops is none
    edge("a IN (0, 1)", 40);       // one allowance, not one a value
    edge("a IN (0, 1) AND c < 2", 20);
    edge("a = 0 AND b BETWEEN 2 AND 4", 8);
}

// ---- PLAN-AG-001: `INDEX (SKIP)`, an index entered without its first column -

// `w`: 2,400 rows; `st` one of 5 values, negatives among them, `grp` of 40, `v`
// of 1,200, and `s` a string whose values share the bytes the key keeps.
void LoadSkip(Instance& db, const std::string& form, bool indexes) {
    db.Ok("CREATE TABLE w (id int64 PRIMARY KEY, st int64, grp int64, ts int64, v int64, "
          "s varchar, c int64) " + form);
    if (indexes) {
        db.Ok("CREATE INDEX w_st ON w (st, ts) COVERING (c)");
        db.Ok("CREATE INDEX w_grp ON w (grp, st, ts)");
        db.Ok("CREATE INDEX w_v ON w (v, ts)");
        db.Ok("CREATE INDEX w_s ON w (s, ts)");
    }
    const std::string cut(32, 'p');
    for (int from = 1; from <= 2400; from += 600) {
        std::string sql = "INSERT INTO w (id, st, grp, ts, v, s, c) VALUES ";
        for (int i = from; i < from + 600; ++i) {
            sql += (i == from ? "(" : ", (") + std::to_string(i) + ", " +
                   std::to_string(i % 5 - 2) + ", " + std::to_string(i % 40) + ", " +
                   std::to_string((i * 7) % 480) + ", " + std::to_string(i % 1200) + ", '" +
                   (i % 3 == 0 ? "p" : cut + std::to_string(i % 3)) + "', " +
                   std::to_string(i % 4) + ")";
        }
        db.Ok(sql);
    }
    // The leading column moved, so a row stands under two of its values; one
    // that left and came back; the ranged one moved; a covered one moved; a value
    // no other row holds; a key deleted, and one placed again.
    db.Ok("UPDATE w SET st = 2, grp = 41, v = 5000, s = 'zz' WHERE id IN (15, 30, 45, 1200)");
    db.Ok("UPDATE w SET st = 1 WHERE id = 60");
    db.Ok("UPDATE w SET st = -2 WHERE id = 60");
    db.Ok("UPDATE w SET ts = 105 WHERE id IN (61, 62)");
    db.Ok("UPDATE w SET c = 9 WHERE id < 100");
    db.Ok("UPDATE w SET st = 77 WHERE id = 15");
    db.Ok("DELETE FROM w WHERE id IN (30, 100)");
    db.Ok("INSERT INTO w (id, st, grp, ts, v, s, c) VALUES (100, 1, 3, 106, 1, 'q', 0)");
}

// `{index, WHERE}`, the first column of the index left open in each.
const std::vector<std::pair<std::string, std::string>>& SkipCases() {
    static const std::vector<std::pair<std::string, std::string>> kCases = [] {
        std::vector<std::pair<std::string, std::string>> out;
        for (const char* index : {"w_st", "w_v", "w_s"}) {
            for (const char* where :
                 {"ts = 105", "ts BETWEEN 100 AND 110", "ts > 100 AND ts < 110", "ts >= 470",
                  "ts < 9", "ts BETWEEN 0 AND 479", "ts = 9999", "ts BETWEEN 20 AND 10",
                  "ts BETWEEN 100 AND 200 AND c = 9", "ts BETWEEN 100 AND 200 AND id < 500"}) {
                out.emplace_back(index, where);
            }
        }
        // A conjunct on the open column that no bound holds is an entry's test.
        out.emplace_back("w_st", "ts BETWEEN 100 AND 110 AND st != 1");
        out.emplace_back("w_st", "ts BETWEEN 100 AND 110 AND st > 0");
        out.emplace_back("w_s", "ts BETWEEN 100 AND 110 AND s != '" + std::string(32, 'p') + "1'");
        out.emplace_back("w_s", "ts BETWEEN 100 AND 110 AND s > 'pp'");
        out.emplace_back("w_grp", "st = 1");
        out.emplace_back("w_grp", "st = 2 AND ts BETWEEN 100 AND 200");
        out.emplace_back("w_grp", "st BETWEEN -1 AND 1 AND ts > 400");
        out.emplace_back("w_grp", "st = 1 AND ts != 105");
        return out;
    }();
    return kCases;
}

std::string SkipOn(const std::string& index, const std::string& cap = "") {
    return " PLAN STRICT (ACCESS w INDEX " + index + " (SKIP)" + cap + ")";
}

TEST(IndexContractTest, AnIndexEnteredWithoutItsFirstColumnChangesNoReply) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance on(/*indexes=*/true);
        Instance off(/*indexes=*/false);
        Instance plain(/*indexes=*/true);
        LoadSkip(on, form, /*indexes=*/true);
        LoadSkip(off, form, /*indexes=*/true);
        LoadSkip(plain, form, /*indexes=*/false);
        int fell = 0;
        int held = 0;
        const auto run = [&](const std::string& index, const std::string& sql) {
            const std::string want = plain.Run(sql);
            ASSERT_NE(want.rfind("ERR", 0), 0u) << want;
            for (const char* cap : {"", " CAP 1", " CAP 60", " CAP 1000000"}) {
                const std::string pinned = sql + SkipOn(index, cap);
                const std::string got = on.Run(pinned);
                if (form == "BTREE") {
                    EXPECT_EQ(got, want) << pinned;
                    EXPECT_EQ(off.Run(pinned), want) << "indexes = off: " << pinned;
                } else {
                    // The index's rows leave a heap in tuple key order.
                    EXPECT_EQ(SortedReply(got), SortedReply(want)) << pinned;
                    EXPECT_EQ(SortedReply(off.Run(pinned)), SortedReply(want)) << pinned;
                }
                const std::string plan = on.Run("ANALYZE " + pinned);
                EXPECT_NE(plan.find("(SKIP)"), std::string::npos) << plan;
                const bool declined = plan.find("cap_declined=1") != std::string::npos;
                fell += declined;
                held += !declined;
            }
        };
        for (const auto& [index, where] : SkipCases()) {
            run(index, "SELECT id, st, ts, c FROM w WHERE " + where);
            run(index, "SELECT id FROM w WHERE " + where + " ORDER BY id");
            run(index, "SELECT COUNT(*), SUM(id) FROM w WHERE " + where);
            if (form == "BTREE") {
                run(index, "SELECT id FROM w WHERE " + where + " LIMIT 3 OFFSET 1");
                run(index, "SELECT id FROM w WHERE " + where + " OFFSET 2");
                run(index, "SELECT id, ts FROM w WHERE " + where + " ORDER BY ts LIMIT 5");
                run(index, "SELECT id, ts FROM w WHERE " + where + " ORDER BY id DESC LIMIT 5");
            } else {
                for (const char* tail : {" LIMIT 3", " OFFSET 2", " ORDER BY ts OFFSET 2"}) {
                    for (const char* cap : {"", " CAP 1"}) {
                        const std::string sql = "SELECT id FROM w WHERE " + where + tail + SkipOn(index, cap);
                        EXPECT_NE(on.Run(sql).find("under a LIMIT or an OFFSET"), std::string::npos) << sql;
                    }
                }
            }
        }
        EXPECT_GT(fell, 100) << form;
        EXPECT_GT(held, 100) << form;
    }
}

TEST(IndexContractTest, AnIndexEnteredWithoutItsFirstColumnUnderAnOlderView) {
    for (const std::string form : {"BTREE", "HEAP"}) {
        Instance db(/*indexes=*/true);
        LoadSkip(db, form, /*indexes=*/true);
        std::vector<std::string> sqls;
        for (const auto& [index, where] : SkipCases()) {
            sqls.push_back("SELECT id, st, ts, c FROM w WHERE " + where + SkipOn(index));
            sqls.push_back("SELECT COUNT(*) FROM w WHERE " + where + SkipOn(index, " CAP 100000"));
        }
        Session reader;
        ASSERT_EQ(db.Run(reader, "BEGIN ISOLATION LEVEL REPEATABLE READ").substr(0, 5), "BEGIN");
        std::vector<std::string> before;
        for (const std::string& sql : sqls) before.push_back(db.Run(reader, sql));
        db.Ok("UPDATE w SET st = st + 1, grp = grp + 1, v = v + 1, s = 'a' WHERE id < 900");
        db.Ok("UPDATE w SET ts = 105 WHERE id BETWEEN 1500 AND 1600");
        db.Ok("DELETE FROM w WHERE id BETWEEN 800 AND 1000");
        int moved = 0;
        for (std::size_t i = 0; i < sqls.size(); ++i) {
            EXPECT_EQ(db.Run(reader, sqls[i]), before[i]) << form << ": " << sqls[i];
            moved += db.Run(sqls[i]) != before[i];
        }
        EXPECT_GT(moved, 40) << form;
        ASSERT_EQ(db.Run(reader, "COMMIT").substr(0, 6), "COMMIT");
    }
}

TEST(IndexContractTest, WhatAnIndexEnteredWithoutItsFirstColumnReads) {
    Instance db(/*indexes=*/true);
    db.Ok("CREATE TABLE t (id int64, a int64, b int64, c int64) BTREE");
    db.Ok("CREATE INDEX t_abc ON t (a, b, c)");
    for (int i = 0; i < 400; ++i) {
        db.Ok("INSERT INTO t VALUES (" + std::to_string(i % 4) + ", " + std::to_string(i % 100) +
              ", " + std::to_string(i % 3) + ")");
    }
    const auto expect = [&](const std::string& where, std::uint64_t values, std::uint64_t scanned,
                            std::uint64_t resolved) {
        const std::string sql = "ANALYZE SELECT id FROM t WHERE " + where;
        const std::string plan = db.Run(sql + " PLAN (ACCESS t INDEX (SKIP))");
        EXPECT_NE(plan.find(" skip=col1"), std::string::npos) << plan;
        EXPECT_EQ(MeterOf(plan, "skip_values"), values) << plan;
        EXPECT_EQ(MeterOf(plan, "index_scanned"), scanned) << plan;
        EXPECT_EQ(MeterOf(plan, "index_resolved"), resolved) << plan;
        // A value found and a row looked up are each one of the bound's.
        const std::string cap = " PLAN (ACCESS t INDEX (SKIP) CAP ";
        const std::string at = db.Run(sql + cap + std::to_string(values + resolved) + ")");
        EXPECT_EQ(at.find("cap_declined"), std::string::npos) << at;
        const std::string past = db.Run(sql + cap + std::to_string(values + resolved - 1) + ")");
        EXPECT_NE(past.find("cap_declined=1"), std::string::npos) << past;
        EXPECT_EQ(past.find("index_resolved="), std::string::npos) << past;
        EXPECT_GE(MeterOf(past, "examined"), 400u) << past;
    };
    expect("b = 6", 4, 4, 4);  // held by the value 2 alone, sought under all four
    expect("b BETWEEN 10 AND 19", 4, 40, 40);
    expect("b > 10 AND b <= 19", 4, 40, 36);  // the strict end's own entries
    expect("b = 6 AND c = 0", 4, 2, 2);       // the third column bounds the run too
    expect("b BETWEEN 10 AND 19 AND a != 2", 4, 40, 28);
    // An equality on the skipped column that every branch of an `OR` holds is
    // no bound of the step's, so an entry is judged by it.
    expect("((a = 1 AND c = 2) OR (a = 1 AND c = 0)) AND b BETWEEN 10 AND 19", 4, 40, 8);
    // A row moved from one value to another has an entry under both: one row.
    db.Ok("UPDATE t SET a = 3 WHERE id <= 40 AND a = 2");
    const std::string moved = db.Run("ANALYZE SELECT id FROM t WHERE b <= 39 PLAN (ACCESS t INDEX (SKIP))");
    EXPECT_EQ(MeterOf(moved, "index_scanned"), 170u) << moved;
    EXPECT_EQ(MeterOf(moved, "index_resolved"), 160u) << moved;
    EXPECT_EQ(db.Run("SELECT COUNT(*) FROM t WHERE b < 40 PLAN (ACCESS t INDEX (SKIP))"),
              db.Run("SELECT COUNT(*) FROM t WHERE b < 40"));

    // With no `CAP`, 1,024 values and then the walk; a `CAP` replaces that.
    db.Ok("CREATE TABLE u (id int64, a int64, b int64) BTREE");
    db.Ok("CREATE INDEX u_ab ON u (a, b)");
    std::string rows = "INSERT INTO u VALUES ";
    for (int i = 0; i < 1024; ++i) rows += (i == 0 ? "(" : ", (") + std::to_string(i) + ", 1)";
    db.Ok(rows);
    const std::string all = "SELECT COUNT(*) FROM u WHERE b = 1 PLAN (ACCESS u INDEX (SKIP)";
    EXPECT_EQ(db.Run("ANALYZE " + all + ")").find("cap_declined"), std::string::npos);
    const std::string want = db.Run(all + ")");
    db.Ok("INSERT INTO u VALUES (5000, 2)");
    EXPECT_NE(db.Run("ANALYZE " + all + ")").find("cap_declined=1"), std::string::npos);
    EXPECT_EQ(db.Run("ANALYZE " + all + " CAP 4000)").find("cap_declined"), std::string::npos);
    EXPECT_EQ(db.Run(all + ")"), want);
    EXPECT_EQ(db.Run(all + " CAP 4000)"), want);

    // An empty index, and one a transaction's own row is in.
    db.Ok("CREATE TABLE e (id int64, a int64, b int64) BTREE");
    db.Ok("CREATE INDEX e_ab ON e (a, b)");
    const std::string none = "SELECT a FROM e WHERE b = 1 PLAN STRICT (ACCESS e INDEX (SKIP))";
    EXPECT_EQ(db.Run(none), db.Run("SELECT a FROM e WHERE b = 1"));
    Session s;
    db.Run(s, "BEGIN");
    db.Run(s, "INSERT INTO e VALUES (7, 1)");
    EXPECT_EQ(db.Run(s, none), db.Run(s, "SELECT a FROM e WHERE b = 1"));
    EXPECT_NE(db.Run(s, none), db.Run(none));
    db.Run(s, "ROLLBACK");
}

}  // namespace
}  // namespace kds::server
