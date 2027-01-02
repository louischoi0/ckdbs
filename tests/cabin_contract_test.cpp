#include <algorithm>
#include <gtest/gtest.h>

#include "unordered_reply.hpp"
#include "kds/stats/plan_stats.hpp"
#include "column_cycle.hpp"
#include "learn_plan_stats.hpp"

#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/exec/step_vm.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/page_header.hpp"
#include "catalog_chain_pages.hpp"
#include "view_text.hpp"

// **The cabin contract** (docs/spec/cabin.md, workplan CB10). The Waystone
// suite's shape, pointed at a structure with the opposite trust class - and
// the difference is what this file has to prove.
//
// A trail is advisory: invariant 8 says deleting one may cost performance
// and must never change a result. A Cabin is **authoritative for observed
// values**, so "deleting it changes nothing" is still required but is no
// longer the whole story. Two more things have to hold, and neither is
// checkable by looking at one execution:
//
//   - **Serving must not lose a row.** An observed value's entry set is a
//     superset of the qualifying tuple keys; if the write hook ever misses an
//     append, a query returns *fewer* rows and looks perfectly plausible.
//   - **Serving must not gain one.** The set is a superset, so surplus
//     entries are expected - a row updated away from the value, a duplicate
//     from a v→v′→v round trip - and the read has to subtract them.
//
// So the same query set runs over the same data in several configurations
// and every reply is compared **byte for byte** against a database with no
// Cabin at all:
//
//   1. cabins off                    the baseline - no Cabin can be involved
//   2. cabins on, none declared      the switch alone changes nothing
//   3. a Cabin on the filtered column    the real one
//   4. writes after observation      the witness (§5)
//   5. corrupted location hints      entries naming valid pages and slots
//                                    holding *different* tuples
//   6. dangling tuple keys planted in a set entries naming rows that do not exist
//
// Cases 5 and 6 are the ones that prove C2 load-bearing rather than
// decorative: authority lives in the tuple key, the location is advice, and a
// wrong hint must cost a descent and not a row.

namespace kds::server {
namespace {

// One database, one dispatcher, one configuration. Limits and budget are
// parameters because the cap tests need caps a real workload would hit
// and a budget tight enough to catch a walk that should not have run.
class Instance {
public:
    explicit Instance(bool cabins, stats::CabinLimits limits = {},
                      exec::Budget budget = exec::Budget()) {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        EXPECT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        if (cabins) cabins_.emplace(limits);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            budget, /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, cabins_ ? &*cabins_ : nullptr);
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }

    catalog::Catalog& catalog() { return boot_->catalog; }
    stats::CabinStore& cabins() { return *cabins_; }
    storage::InMemoryPageStore& store() { return store_; }

    // The join planner's statistics, learned from `sqls` (CC-S3), as the
    // index suite's `Learn` does.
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
    std::optional<stats::CabinStore> cabins_;
    std::optional<CommandDispatcher> dispatcher_;
    stats::PlanStats plan_stats_{1};
};

// Two relations, a btree with a declared tuple key and a heap whose tuple key
// is hidden (BZ-R1). Both resolve a bad hint by the tuple key's descent and
// heal; the heap's statements address its rows through an ordinary column.
//
// `sym` repeats across rows on purpose - a Cabin on a column where every
// value is unique would exercise nothing about entry sets.
void Load(Instance& db, testing_cycle::Added added = testing_cycle::Added::kNone) {
    const std::string spare = testing_cycle::Spare(added);
    ASSERT_EQ(db.Run("CREATE TABLE b (id int64, sym varchar, qty int64)" + spare + " BTREE")
                  .substr(0, 7),
              "CREATED");
    // A heap (BZ-R1): its `id` is an ordinary column holding what `b`'s
    // tuple key holds, so the same statements run over both.
    ASSERT_EQ(db.Run("CREATE TABLE h (id int64, sym varchar, qty int64)" + spare + " HEAP")
                  .substr(0, 7),
              "CREATED");
    const char* kSyms[] = {"aaa", "bbb", "aaa", "ccc", "bbb", "aaa", "ddd", "bbb"};
    for (int i = 0; i < 8; ++i) {
        const std::string row =
            std::string("('") + kSyms[i] + "', " + std::to_string((i + 1) * 10) + ")";
        ASSERT_EQ(db.Run("INSERT INTO b VALUES " + row).substr(0, 8), "INSERTED");
        ASSERT_EQ(db.Run("INSERT INTO h VALUES (" + std::to_string(i + 1) + ", " + row.substr(1))
                      .substr(0, 8),
                  "INSERTED");
    }
    // CD-S4: the rows' last column through a vacant slot or a cleaned one.
    const auto run = [&db](const std::string& sql) { return db.Run(sql); };
    testing_cycle::AddColumn(run, "b", added);
    testing_cycle::AddColumn(run, "h", added);
}

// The Cabin on `sym`, wherever the relation holds it: position 1 on `b`, 2
// on the heap `h`, behind its hidden tuple key.
std::uint64_t SymCabinId(const catalog::TableAccess& access) {
    auto sym = access.schema.FindColumn("sym", /*byte_offset=*/0);
    if (!sym.ok() || sym.value() == nullptr) return 0;
    return access.CabinOn(static_cast<std::uint16_t>(sym.value()->pos)).id;
}

void DeclareCabins(Instance& db) {
    ASSERT_EQ(db.Run("CREATE CABIN ON b(sym)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("CREATE CABIN ON h(sym)").substr(0, 7), "CREATED");
}

// The query set. Mixed on purpose: values with several matching rows, a
// value matching exactly one, a value matching **nothing** (the case where
// an observed Cabin answers authoritatively without reading the relation),
// a cabined equality with an extra conjunct (which must not narrow what the
// Cabin records), a bare scan, and a tuple key lookup that no Cabin touches.
const std::vector<std::string>& Queries() {
    static const std::vector<std::string> kQueries = {
        "SELECT * FROM b WHERE sym = 'aaa'",
        "SELECT * FROM b WHERE sym = 'bbb'",
        "SELECT * FROM b WHERE sym = 'ddd'",
        "SELECT * FROM b WHERE sym = 'zzz'",
        "SELECT * FROM b WHERE sym = 'aaa' AND qty > 30",
        "SELECT id, qty FROM b WHERE sym = 'bbb'",
        "SELECT * FROM h WHERE sym = 'aaa'",
        "SELECT * FROM h WHERE sym = 'zzz'",
        "SELECT * FROM h WHERE sym = 'ccc' AND qty = 40",
        "SELECT * FROM b WHERE id = 3",
        "SELECT * FROM b",

        // ---- The correlated probe (cabin.md §4a) ------------------
        //
        // Self-joins whose inner side is keyed by the outer row's `sym` -
        // no literal, so the inner step is a per-outer-row CabinProbe on
        // the cabined configurations and a walk on the reference. The
        // rounds exercise the whole ladder per distinct key: miss, record,
        // serve. The self-join is the shape this form exists for, and it
        // also exercises the hint-failure heal when a round's writes move
        // rows.
        "SELECT x.id, y.id FROM b AS x JOIN b AS y ON y.sym = x.sym "
        "WHERE x.id = 2",
        "SELECT x.id, y.qty FROM b AS x JOIN b AS y ON y.sym = x.sym "
        "WHERE x.id BETWEEN 1 AND 3",
        "SELECT x.id, y.id FROM h AS x JOIN h AS y ON y.sym = x.sym "
        "WHERE x.id BETWEEN 1 AND 3",
        // The correlated EXISTS, both clustering types.
        "SELECT id FROM b AS o WHERE EXISTS "
        "(SELECT i.id FROM b AS i WHERE i.sym = o.sym AND i.qty > 30)",
        "SELECT id FROM h AS o WHERE EXISTS "
        "(SELECT i.id FROM h AS i WHERE i.sym = o.sym AND i.qty > 30)",

        // ---- Value lists (CU-S2) --------------------------------------------
        //
        // A list is served from the union of its values' sets once every
        // one is observed - `zzz` among them, whose empty set is an answer -
        // and walks while one is not, as `ccc` on `b` never is. Last in the
        // set, so the statements above observe as they did.
        "SELECT * FROM b WHERE sym IN ('aaa', 'bbb')",
        "SELECT * FROM b WHERE sym IN ('zzz', 'ddd', 'aaa')",
        "SELECT * FROM b WHERE sym IN ('aaa', 'ccc')",
        "SELECT id, qty FROM b WHERE sym IN ('bbb', 'aaa') AND qty > 30",
        "SELECT * FROM h WHERE sym IN ('aaa', 'zzz')",
    };
    return kQueries;
}

// Runs the set `rounds` times. Repeated because the interesting window is
// never the first execution: with `n = 2` the first miss only counts, the
// second records, and the third is the first that can be served.
std::vector<std::string> RunAll(Instance& db, int rounds) {
    std::vector<std::string> out;
    for (int r = 0; r < rounds; ++r) {
        for (const std::string& sql : Queries()) out.push_back(db.Run(sql));
    }
    return out;
}

// The reference: a database with cabins switched off entirely, so no entry
// set can possibly be involved in any answer it gives.
std::vector<std::string> Reference(int rounds = 4) {
    Instance db(/*cabins=*/false);
    Load(db);
    return RunAll(db, rounds);
}

void ExpectSame(const std::vector<std::string>& got, const std::vector<std::string>& want,
                const char* what) {
    ASSERT_EQ(got.size(), want.size()) << what;
    for (std::size_t i = 0; i < want.size(); ++i) {
        const std::string& sql = Queries()[i % Queries().size()];
        EXPECT_EQ(testing_reply::Unordered(got[i], sql), testing_reply::Unordered(want[i], sql))
            << what << " diverged at reply " << i << " (" << sql << ")";
    }
}

// What a leaf division or compaction does to a page's epoch
// (docs/spec/heap-and-tuple.md §3.1a R4), done by hand across every user
// page. Sweeps the user id range; absent ids just miss, and a catalog
// chain's growth page, which shares the range, is passed by: the bump
// stands for a user relation's leaf rewrite.
std::size_t BumpEveryUserPage(Instance& db) {
    auto catalog_pages = testing_catalog::EveryCatalogPage(db.store());
    EXPECT_TRUE(catalog_pages.ok()) << catalog_pages.status().message();
    if (!catalog_pages.ok()) return 0;
    std::size_t bumped = 0;
    const PageId end = static_cast<PageId>(kFirstUserPageId + db.store().page_count());
    for (PageId id = kFirstUserPageId; id < end; ++id) {
        if (catalog_pages.value().count(id) != 0) continue;
        auto page = db.store().Get(id);
        if (!page.ok()) continue;
        const auto bytes = page.value().bytes();
        storage::SetPageEpoch(bytes, storage::GetPageEpoch(bytes) + 1);
        ++bumped;
    }
    return bumped;
}

// ---- The configurations --------------------------------------------------

TEST(CabinContractTest, TheSwitchAloneChangesNoReply) {
    // Cabins enabled but none declared. Nothing should differ, and if it
    // does, the fault is in the compiler or the write hook rather than in
    // anything a Cabin did.
    Instance db(/*cabins=*/true);
    Load(db);
    ExpectSame(RunAll(db, 4), Reference(), "cabins on, none declared");
}

// BM-S3: recording and serving with the scan kernel off answer what they
// answer with it on (the default), byte for byte, every round.
TEST(CabinContractTest, TheScanKernelSwitchChangesNoReply) {
    exec::Budget off;
    off.set_scan_kernel(false);
    Instance on_db(/*cabins=*/true);
    Instance off_db(/*cabins=*/true, stats::CabinLimits{}, off);
    Load(on_db);
    Load(off_db);
    DeclareCabins(on_db);
    DeclareCabins(off_db);
    ExpectSame(RunAll(on_db, 4), RunAll(off_db, 4), "scan kernel on against off");
}

TEST(CabinContractTest, ServingFromACabinChangesNoReply) {
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    ExpectSame(RunAll(db, 4), Reference(), "cabins serving");
}

// CD-S4: Cabins declared over relations whose last column took a cleaned
// dropped slot serve what a column through a vacant slot answers uncabined.
TEST(CabinContractTest, ServingOverAReusedColumnSlotChangesNoReply) {
    Instance db(/*cabins=*/true);
    Load(db, testing_cycle::Added::kReused);
    DeclareCabins(db);
    Instance reference(/*cabins=*/false);
    Load(reference, testing_cycle::Added::kVacant);
    ExpectSame(RunAll(db, 4), RunAll(reference, 4), "cabins serving over a reused slot");
}

// CC-S3: the Cabins serve under the join planner's learned statistics too,
// so the planner that ships is the one the contract holds of.
TEST(CabinContractTest, ServingFromACabinUnderLearnedStatisticsChangesNoReply) {
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    db.Learn(Queries());
    ExpectSame(RunAll(db, 4), Reference(), "cabins serving, statistics learned");
}

// CX-S0: and under `join_order = fixed`, the server's default, with every
// searched shape's order captured.
TEST(CabinContractTest, ServingFromACabinUnderCapturedPlansChangesNoReply) {
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    db.Capture(Queries());
    ExpectSame(RunAll(db, 4), Reference(), "cabins serving, plans captured");
}

// PLAN-AE-002-S3, H4 `[quiet-wrong]`: and whatever the columns' statistics say,
// true, partial, false or gone stale.
TEST(CabinContractTest, ServingFromACabinUnderAnyColumnStatisticChangesNoReply) {
    for (const testing_plan::ColumnModel model : testing_plan::kColumnModels) {
        for (const bool captured : {false, true}) {
            const std::string what = "model " + std::to_string(static_cast<int>(model)) +
                                     (captured ? " captured" : " planned");
            Instance db(/*cabins=*/true);
            Instance plain(/*cabins=*/false);
            Load(db);
            Load(plain);
            DeclareCabins(db);
            db.Model(model, captured, Queries());
            ExpectSame(RunAll(db, 4), RunAll(plain, 4), what.c_str());
            for (const char* sql : {"UPDATE b SET sym = 'zzz' WHERE qty > 50",
                                    "UPDATE h SET sym = 'ccc' WHERE qty < 40",
                                    "INSERT INTO b VALUES ('new', 900)",
                                    "DELETE FROM h WHERE qty = 60"}) {
                EXPECT_EQ(db.Run(sql), plain.Run(sql)) << sql;
            }
            ExpectSame(RunAll(db, 4), RunAll(plain, 4), (what + ", stale").c_str());
        }
    }
}

TEST(CabinContractTest, DroppingACabinMidRunChangesNoReply) {
    // §1's corollary, tested as directly as it can be: un-observing is
    // always legal. The Cabins are built, then dropped under the running
    // database, and the answers do not move.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    std::vector<std::string> replies = RunAll(db, 2);

    ASSERT_EQ(db.Run("DROP CABIN ON b(sym)").substr(0, 7), "DROPPED");
    ASSERT_EQ(db.Run("DROP CABIN ON h(sym)").substr(0, 7), "DROPPED");

    const std::vector<std::string> after = RunAll(db, 2);
    replies.insert(replies.end(), after.begin(), after.end());
    ExpectSame(replies, Reference(), "cabins dropped mid-run");
}

TEST(CabinContractTest, WritesAfterObservationChangeNoReply) {
    // **The witness** (§5). Rows are inserted and updated *after* the values
    // are observed, which is the whole reason a Cabin can be authoritative:
    // if the hook misses an append the query returns fewer rows, and if it
    // wrongly removed one it would return more.
    //
    // The two databases are driven identically, so any divergence is the
    // Cabin's doing and nothing else's.
    Instance db(/*cabins=*/true);
    Instance ref(/*cabins=*/false);
    Load(db);
    Load(ref);
    DeclareCabins(db);

    std::vector<std::string> got = RunAll(db, 3);
    std::vector<std::string> want = RunAll(ref, 3);

    const std::vector<std::string> kWrites = {
        "INSERT INTO b VALUES ('aaa', 999)",   // a new row for an observed value
        "INSERT INTO h VALUES (9, 'aaa', 999)",
        "INSERT INTO b VALUES ('zzz', 111)",   // a value observed as *empty*
        "INSERT INTO h VALUES (10, 'zzz', 111)",
        "UPDATE b SET sym = 'ccc' WHERE id = 1",  // observed value -> another
        "UPDATE h SET sym = 'ccc' WHERE id = 1",
        "UPDATE b SET sym = 'aaa' WHERE id = 1",  // and back: the v->v'->v duplicate
        "UPDATE h SET sym = 'aaa' WHERE id = 1",
        "UPDATE b SET qty = 7 WHERE id = 2",   // key column untouched
        "UPDATE h SET qty = 7 WHERE id = 2",
    };
    for (const std::string& write : kWrites) {
        const std::string a = db.Run(write);
        const std::string b = ref.Run(write);
        ASSERT_EQ(a, b) << write;
        ASSERT_NE(a.substr(0, 3), "ERR") << write << " -> " << a;

        // Re-read after **every** write, not just at the end: a hook that
        // misses one append and is saved by a later one would pass a
        // check made only at the end.
        const std::vector<std::string> after_db = RunAll(db, 1);
        const std::vector<std::string> after_ref = RunAll(ref, 1);
        got.insert(got.end(), after_db.begin(), after_db.end());
        want.insert(want.end(), after_ref.begin(), after_ref.end());
    }
    ExpectSame(got, want, "writes after observation");
}

TEST(CabinContractTest, CorruptedLocationHintsChangeNoReply) {
    // **C6, proven load-bearing.** Every hint in every entry set is pointed
    // at a page and slot holding a *different* tuple. On a btree relation the
    // reader must notice, resolve the tuple key, and heal - the heap's hidden
    // key included. Either way the rows must not move.
    //
    // Without the id check in `VerifyTupleAt`, this test returns real rows
    // from the wrong places and every other test in this file still passes.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    std::vector<std::string> replies = RunAll(db, 3);

    // Reach into the store's entry sets directly. There is no statement that
    // corrupts a Cabin - which is the point - so the test does what a bug
    // would do.
    auto b_oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b");
    ASSERT_TRUE(b_oid.ok());
    auto h_oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "h");
    ASSERT_TRUE(h_oid.ok());

    std::size_t poisoned = 0;
    for (const catalog::Oid oid : {b_oid.value(), h_oid.value()}) {
        auto access = db.catalog().InitTableAccess(oid);
        ASSERT_TRUE(access.ok());
        const std::uint64_t cabin_id = SymCabinId(*access.value());
        ASSERT_NE(cabin_id, 0u);
        for (const char* sym : {"aaa", "bbb", "ccc", "ddd", "zzz"}) {
            parser::AstValue value;
            value.type = parser::ValueType::kStr;
            value.str_val = sym;
            auto key = stats::MakeCabinKey(cabin_id, value);
            ASSERT_TRUE(key.has_value());
            const stats::CabinSet entries = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
            if (!entries.valid()) continue;
            for (std::size_t i = 0; i < entries.size(); ++i) {
                const stats::CabinEntry entry = entries.At(i);
                // A slot that exists and holds someone else's row - the
                // dangerous corruption, not an obviously broken one.
                // Written through `Heal`, which is how the engine writes a
                // hint since AT-S7 - there is no other way in, which is the
                // point of the handle.
                entries.Heal(i, entry.page_id,
                             static_cast<std::uint16_t>((entry.slot + 3) % 8),
                             entry.page_epoch);
                ++poisoned;
            }
        }
    }
    ASSERT_GT(poisoned, 0u) << "nothing was observed; the test proves nothing";

    const std::vector<std::string> after = RunAll(db, 2);
    replies.insert(replies.end(), after.begin(), after.end());
    ExpectSame(replies, Reference(5), "corrupted location hints");
}

TEST(CabinContractTest, ABumpedPageEpochMissesHealsAndChangesNoReply) {
    // **The epoch check made real for the Cabin's hints**
    // (docs/spec/heap-and-tuple.md §3.1a R4, workplan PX04). Every hint was
    // recorded at epoch 0; the page side moves here, as a leaf division or
    // compaction moves it. A btree relation must notice per entry, resolve the tuple key,
    // and stamp the healed hint with the *bumped* epoch - a heal that wrote
    // 0 back would miss and re-heal forever, on the heap's hidden key as on
    // a declared one. Either way no reply moves.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    std::vector<std::string> replies = RunAll(db, 3);

    ASSERT_GT(BumpEveryUserPage(db), 0u);

    const std::vector<std::string> after = RunAll(db, 2);
    replies.insert(replies.end(), after.begin(), after.end());
    ExpectSame(replies, Reference(5), "bumped page epoch");

    // The heal is stamped, not inferred: every surviving hint now carries
    // the bumped epoch, on both relations, each healed in place.
    auto b_oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b");
    ASSERT_TRUE(b_oid.ok());
    auto h_oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "h");
    ASSERT_TRUE(h_oid.ok());
    std::size_t checked = 0;
    for (const catalog::Oid oid : {b_oid.value(), h_oid.value()}) {
        auto access = db.catalog().InitTableAccess(oid);
        ASSERT_TRUE(access.ok());
        const std::uint64_t cabin_id = SymCabinId(*access.value());
        ASSERT_NE(cabin_id, 0u);
        for (const char* sym : {"aaa", "bbb", "ccc", "ddd"}) {
            parser::AstValue value;
            value.type = parser::ValueType::kStr;
            value.str_val = sym;
            auto key = stats::MakeCabinKey(cabin_id, value);
            ASSERT_TRUE(key.has_value());
            const stats::CabinSet entries = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
            if (!entries.valid()) continue;
            for (std::size_t i = 0; i < entries.size(); ++i) {
                const stats::CabinEntry entry = entries.At(i);
                if (!entry.hint_valid()) continue;
                EXPECT_EQ(entry.page_epoch, 1u)
                    << "a hint kept a stale epoch after the resolve (" << sym << ")";
                ++checked;
            }
        }
    }
    ASSERT_GT(checked, 0u) << "no hint was checked; the test proves nothing";
}

TEST(CabinContractTest, DanglingTupleKeysChangeNoReply) {
    // **C2's third consequence.** A tuple key absent from the clustered tree can
    // never resurface under a new tuple (K1), so a dangling entry is dead
    // forever and must be skipped - never an error, and never a row.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);
    std::vector<std::string> replies = RunAll(db, 3);

    auto b_oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b");
    ASSERT_TRUE(b_oid.ok());
    auto access = db.catalog().InitTableAccess(b_oid.value());
    ASSERT_TRUE(access.ok());
    const std::uint64_t cabin_id = SymCabinId(*access.value());

    std::size_t planted = 0;
    for (const char* sym : {"aaa", "bbb", "zzz"}) {
        parser::AstValue value;
        value.type = parser::ValueType::kStr;
        value.str_val = sym;
        auto key = stats::MakeCabinKey(cabin_id, value);
        ASSERT_TRUE(key.has_value());
        const stats::CabinSet entries = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
        if (!entries.valid()) continue;

        stats::CabinEntry dangling;
        dangling.tuple_key = 999999;  // issued to nothing, and by K1 never will be
        dangling.page_id = kInvalidPageId;
        dangling.flags = 0;  // no usable hint: the tuple key is all there is
        // Appended through the store's own write hook, which is what a
        // write to the relation would do - the handle names entries and
        // does not grow a set (AT-S7).
        db.cabins().NoteWrite(*key, dangling);
        ++planted;
    }
    ASSERT_GT(planted, 0u) << "nothing was observed; the test proves nothing";

    const std::vector<std::string> after = RunAll(db, 2);
    replies.insert(replies.end(), after.begin(), after.end());
    ExpectSame(replies, Reference(5), "dangling tuple keys");
}

// ---- The claim no advisory structure can make ----------------------------

TEST(CabinContractTest, AnObservedEmptyValueAnswersWithoutReadingTheRelation) {
    // §1's first corollary: an observed value's empty entry set is an
    // authoritative "no rows". This is the one behaviour that separates a
    // Cabin from every advisory structure in the engine, and the evidence is
    // **work not done** - so it is checked through ANALYZE's counters, which
    // is the only place work-not-done leaves a trace.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);

    // These Cabins were **declared** (`CREATE CABIN`), so they record at
    // n=1: the first execution misses - there was nothing to serve from -
    // and records, and the second is already served.
    const std::string sql = "ANALYZE SELECT * FROM b WHERE sym = 'zzz'";
    const std::string first = db.Run(sql);
    EXPECT_NE(first.find("cabin_misses=1"), std::string::npos) << first;
    EXPECT_NE(first.find("cabin_recorded=1"), std::string::npos) << first;

    const std::string second = db.Run(sql);
    EXPECT_NE(second.find("cabin_hits=1"), std::string::npos) << second;
    // The relation was not read: no tuple was decoded, and no row came back.
    // This is the claim no advisory structure can make, and the only trace
    // it leaves is the work not done.
    EXPECT_NE(second.find("examined=0"), std::string::npos) << second;
    EXPECT_NE(second.find("rows=0"), std::string::npos) << second;
}

TEST(CabinContractTest, ServingStopsReadingTheWholeRelation) {
    // The other half: a value that *does* match must stop scanning once it
    // is observed. Without this the feature could be "correct" and useless,
    // and every byte-for-byte test above would still pass.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);

    const std::string sql = "ANALYZE SELECT * FROM b WHERE sym = 'aaa'";
    db.Run(sql);
    db.Run(sql);
    const std::string served = db.Run(sql);
    // Three rows carry 'aaa' out of eight: a served execution decodes three.
    EXPECT_NE(served.find("cabin_hits=1"), std::string::npos) << served;
    EXPECT_NE(served.find("examined=3"), std::string::npos) << served;
    EXPECT_NE(served.find("cabin_entries=3"), std::string::npos) << served;
    // One hold of each entry's page: located and accepted under it.
    EXPECT_NE(served.find(" pages=3"), std::string::npos) << served;
}

TEST(CabinContractTest, AnUpdateThatDoesNotTouchTheKeyColumnAppendsNothing) {
    // §5's third row, and the reason it is a rule rather than an
    // optimization. Appending on every UPDATE stays *correct* - the set
    // remains a superset and the read dedupes - but it is unbounded: a
    // workload that repeatedly updates a row's other columns would grow one
    // value's entry set by an entry per write until the per-value cap
    // un-observed it, and the Cabin would stop serving the relation it was
    // declared for. Correct and useless is still a defect.
    //
    // This is exactly the shape `tools/scenario0_stockmarket.py` drives: two
    // account UPDATEs per trade, neither touching the `user_id` the Cabin
    // is on.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);

    // Observe 'aaa' (declared, so one execution is enough).
    ASSERT_EQ(db.Run("SELECT * FROM b WHERE sym = 'aaa'").substr(0, 2), "id");

    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b");
    ASSERT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    const std::uint64_t cabin_id = SymCabinId(*access.value());

    parser::AstValue aaa;
    aaa.type = parser::ValueType::kStr;
    aaa.str_val = "aaa";
    auto key = stats::MakeCabinKey(cabin_id, aaa);
    ASSERT_TRUE(key.has_value());
    ASSERT_TRUE(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).valid());
    const std::size_t before = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).size();

    // Twenty writes to a row carrying the observed value, none of them
    // touching the key column.
    for (int i = 0; i < 20; ++i) {
        ASSERT_EQ(db.Run("UPDATE b SET qty = " + std::to_string(100 + i) + " WHERE id = 1"),
                  "UPDATED 1");
    }
    EXPECT_EQ(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).size(), before) << "an unchanged key column appended";

    // And the row is still served, with its new value.
    const std::string served = db.Run("SELECT * FROM b WHERE sym = 'aaa'");
    EXPECT_NE(served.find("119"), std::string::npos) << served;

    // A write that *does* move the key column still appends - the rule is
    // "unchanged does nothing", not "UPDATE does nothing".
    ASSERT_EQ(db.Run("UPDATE b SET sym = 'aaa' WHERE id = 4"), "UPDATED 1");
    EXPECT_EQ(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).size(), before + 1);
}

TEST(CabinContractTest, AQuotaStoppedWalkCommitsNoObservation) {
    // "Only a completed walk may be committed" had no SQL that could reach
    // it until V09 gave the sink a way to stop a walk mid-relation: a
    // filled LIMIT ends the scan on the row that filled it. A truncated
    // entry set committed as observed would be authoritative and *wrong* -
    // the next unlimited execution would serve one row where three exist,
    // the fewer-rows-plausible-answer failure §5 calls invisible without a
    // baseline.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);

    // The limited scan stops after the first of 'aaa''s three rows...
    ASSERT_EQ(db.Run("SELECT id FROM h WHERE sym = 'aaa' LIMIT 1"), "id\\n1");

    // ...and observed nothing: no entry set exists for the value, even
    // though the cabin is declared (n = 1) and the walk it stopped was
    // recording.
    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "h");
    ASSERT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    parser::AstValue aaa;
    aaa.type = parser::ValueType::kStr;
    aaa.str_val = "aaa";
    auto key = stats::MakeCabinKey(SymCabinId(*access.value()), aaa);
    ASSERT_TRUE(key.has_value());
    EXPECT_FALSE(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).valid()) << "a stopped walk was committed";

    // The completed walk answers with every row and is the one that
    // observes; a served execution afterwards - sliced or not - answers
    // the same bytes the walk did.
    const std::string all = db.Run("SELECT id FROM h WHERE sym = 'aaa'");
    EXPECT_EQ(all, "id\\n1\\n3\\n6");
    EXPECT_TRUE(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(db.Run("SELECT id FROM h WHERE sym = 'aaa'"), all);
    EXPECT_EQ(db.Run("SELECT id FROM h WHERE sym = 'aaa' LIMIT 2"), "id\\n1\\n3");
    EXPECT_EQ(db.Run("SELECT id FROM h WHERE sym = 'aaa' LIMIT 1 OFFSET 2"), "id\\n6");

    // The btree twin, same sequence: the stopped walk commits nothing,
    // the completed one observes, and a *served* probe under a quota
    // resolves through the tuple key and slices identically.
    ASSERT_EQ(db.Run("SELECT id FROM b WHERE sym = 'aaa' LIMIT 1"), "id\\n1");
    EXPECT_EQ(db.Run("SELECT id FROM b WHERE sym = 'aaa'"), "id\\n1\\n3\\n6");
    EXPECT_EQ(db.Run("SELECT id FROM b WHERE sym = 'aaa' LIMIT 2"), "id\\n1\\n3");
}

TEST(CabinContractTest, RecordingIgnoresTheStatementsOtherConjuncts) {
    // **The subtlest way this feature could be wrong**, and it leaves no
    // trace anywhere else. The set recorded for a value must be the rows
    // whose *key column* equals it - not the rows the recording statement
    // wanted. A statement is `WHERE sym = 'aaa' AND qty > 30`; if its
    // narrowed result became the entry set, the next statement asking only
    // `WHERE sym = 'aaa'` would be served a set missing rows and told it was
    // authoritative. Every row it returned would be real, so nothing would
    // look wrong.
    //
    // The narrowed query goes first here precisely so it is the one that
    // records.
    Instance db(/*cabins=*/true);
    Instance ref(/*cabins=*/false);
    Load(db);
    Load(ref);
    DeclareCabins(db);

    const std::string narrow = "SELECT * FROM b WHERE sym = 'aaa' AND qty > 30";
    const std::string broad = "SELECT * FROM b WHERE sym = 'aaa'";
    ASSERT_EQ(db.Run(narrow), ref.Run(narrow));  // this execution records
    EXPECT_EQ(db.Run(broad), ref.Run(broad)) << "the narrowed query's set was served as complete";
    EXPECT_EQ(db.Run(broad), ref.Run(broad));

    // And the same on the heap relation.
    const std::string heap_narrow = "SELECT * FROM h WHERE sym = 'bbb' AND qty = 20";
    const std::string heap_broad = "SELECT * FROM h WHERE sym = 'bbb'";
    ASSERT_EQ(db.Run(heap_narrow), ref.Run(heap_narrow));
    EXPECT_EQ(db.Run(heap_broad), ref.Run(heap_broad));

    // Stated as a count too, so a future change that starts filtering the
    // recording fails loudly rather than only under comparison: three rows
    // carry 'aaa', and the set holds all three though the recorder emitted
    // one.
    const std::string served = db.Run("ANALYZE " + broad);
    EXPECT_NE(served.find("cabin_entries=3"), std::string::npos) << served;
}

TEST(CabinContractTest, ACabinIsNotTrailReplayable) {
    // Invariant 9's line is *lookup versus search*, not *authoritative
    // versus advisory*. A cabin probe is authoritative and still must not be
    // replayable from a trail - this is the check that the two trust models
    // did not quietly merge.
    EXPECT_FALSE(exec::IsTrailReplayableKind(exec::AccessKind::kCabinProbe));
    EXPECT_FALSE(exec::IsTrailReplayableKind(exec::AccessKind::kFilterScan));
    EXPECT_FALSE(exec::IsTrailReplayableKind(exec::AccessKind::kRange));
    EXPECT_FALSE(exec::IsTrailReplayableKind(exec::AccessKind::kScan));
    // A secondary index is authoritative too, and lands on the same side of
    // the line for the same reason (docs/spec/index.md §8): an index probe
    // answers with a *set*, and a trail has no witness for a row inserted
    // since it was recorded.
    EXPECT_FALSE(exec::IsTrailReplayableKind(exec::AccessKind::kIndexProbe));
    EXPECT_FALSE(exec::IsTrailReplayableKind(exec::AccessKind::kIndexRange));
    EXPECT_TRUE(exec::IsTrailReplayableKind(exec::AccessKind::kLookup));
    EXPECT_TRUE(exec::IsTrailReplayableKind(exec::AccessKind::kProbe));
}

// ---- DDL ------------------------------------------------------------------

TEST(CabinContractTest, DdlRefusesWhatCanNeverWork) {
    Instance db(/*cabins=*/true);
    Load(db);

    EXPECT_EQ(db.Run("CREATE CABIN ON b(id)").substr(0, 3), "ERR");   // the tuple key
    EXPECT_EQ(db.Run("CREATE CABIN ON b(nope)").substr(0, 3), "ERR");  // no column
    EXPECT_EQ(db.Run("CREATE CABIN ON nope(sym)").substr(0, 3), "ERR");  // no relation
    EXPECT_EQ(db.Run("CREATE CABIN ON b(sym, qty)").substr(0, 3), "ERR");  // C3
    EXPECT_EQ(db.Run("CREATE CABIN b(sym)").substr(0, 3), "ERR");  // missing ON
    EXPECT_EQ(db.Run("DROP CABIN ON b(sym)").substr(0, 3), "ERR");  // none exists

    ASSERT_EQ(db.Run("CREATE CABIN ON b(sym)").substr(0, 7), "CREATED");
    EXPECT_EQ(db.Run("CREATE CABIN ON b(sym)").substr(0, 3), "ERR");  // duplicate
    EXPECT_EQ(db.Run("DROP CABIN ON b(sym)").substr(0, 7), "DROPPED");
}

TEST(CabinContractTest, ColumnPolicyDecidesWhoMayCreateACabin) {
    // C7 (docs/spec/cabin.md §8.1). Three policies, three behaviours, and
    // the one that matters most is `NO CABIN`: it must be refused at the
    // catalog, not merely absent from the grammar, because that is the door
    // every future auto-creator will also come through.
    Instance db(/*cabins=*/true);
    ASSERT_EQ(db.Run("CREATE TABLE p (id int64, a varchar CABIN, b varchar NO CABIN, "
                     "c varchar CABIN AUTO, d varchar)")
                  .substr(0, 7),
              "CREATED");

    // `CABIN` created one already; the other three did not.
    const std::string listed = db.Run("SHOW CABINS");
    EXPECT_EQ(testing_view::ReadViewText(listed).Column("column"), std::vector<std::string>{"a"})
        << listed;

    EXPECT_EQ(db.Run("CREATE CABIN ON p(b)").substr(0, 3), "ERR");  // disabled
    EXPECT_EQ(db.Run("CREATE CABIN ON p(c)").substr(0, 7), "CREATED");  // auto permits asking
    EXPECT_EQ(db.Run("CREATE CABIN ON p(d)").substr(0, 7), "CREATED");  // unset reads as auto

    // A policy on the tuple key is refused, not ignored.
    EXPECT_EQ(db.Run("CREATE TABLE q (id int64 CABIN, x varchar)").substr(0, 3), "ERR");
    EXPECT_EQ(db.Run("CREATE TABLE r (id int64 NO CABIN, x varchar)").substr(0, 3), "ERR");

    // And DESCRIBE reports the effective policy per column.
    const std::string described = db.Run("DESCRIBE p");
    const auto shown = testing_view::ReadViewText(described);
    EXPECT_EQ(shown.Find("name", "a", "cabin"), "yes") << described;
    EXPECT_EQ(shown.Find("name", "b", "cabin"), "no") << described;
    EXPECT_EQ(shown.Find("name", "c", "cabin"), "auto") << described;
}

TEST(CabinContractTest, ADeclaredCabinObservesOnFirstSelection) {
    // C7's n=1 half. A `CABIN` column's values are observed on their first
    // selection, where an engine-created Cabin would wait for the second -
    // the split `CREATE PATTERN` settled first, on the same argument, and
    // which this is the surviving side of since that was withdrawn.
    Instance db(/*cabins=*/true);
    ASSERT_EQ(db.Run("CREATE TABLE d (id int64, sym varchar CABIN, qty int64)").substr(0, 7),
              "CREATED");
    ASSERT_EQ(db.Run("INSERT INTO d VALUES ('aaa', 1)").substr(0, 8), "INSERTED");
    ASSERT_EQ(db.Run("INSERT INTO d VALUES ('aaa', 2)").substr(0, 8), "INSERTED");

    const std::string sql = "ANALYZE SELECT * FROM d WHERE sym = 'aaa'";
    const std::string first = db.Run(sql);
    // First execution: still a miss - there was nothing to serve from - but
    // it records rather than merely counting.
    EXPECT_NE(first.find("cabin_recorded=1"), std::string::npos) << first;

    const std::string second = db.Run(sql);
    EXPECT_NE(second.find("cabin_hits=1"), std::string::npos) << second;
}

TEST(CabinContractTest, TwoCabinStepsInOneChainNeitherShareBuffersNorCancelEachOther) {
    // **The nested case**, which the shared query set cannot reach because
    // every statement in it opens one relation. A join whose both sides are
    // cabined puts two cabin steps in one chain, and the inner one runs
    // inside the outer one's recording walk and inside its serve loop. Two
    // pieces of runner state were live on two frames at once:
    //
    //   - `recording_`, cleared to null on the inner walk's way out, which
    //     cancelled the outer recording from its second row - committing a
    //     set as observed while missing qualifying tuple keys, exactly the C1
    //     break the completed-walk check exists to prevent;
    //   - the phase-2 location buffer, cleared and refilled by the inner
    //     serve while the outer serve was walking it.
    //
    // Either one alone loses rows, and a Cabin that loses rows is being
    // treated as authoritative while disagreeing with storage.
    Instance on(/*cabins=*/true);
    Instance off(/*cabins=*/false);
    const char* kDecl = " (id int64, sym varchar, qty int64) BTREE";
    for (Instance* db : {&on, &off}) {
        ASSERT_EQ(db->Run(std::string("CREATE TABLE p") + kDecl).substr(0, 7), "CREATED");
        ASSERT_EQ(db->Run(std::string("CREATE TABLE q") + kDecl).substr(0, 7), "CREATED");
        // Deliberately different set sizes and different tuple keys: two relations
        // whose sets happen to agree would hide a buffer served from the
        // wrong step.
        for (int i = 1; i <= 4; ++i) {
            const std::string qty = std::to_string(i);
            ASSERT_EQ(db->Run("INSERT INTO p VALUES ('x', " + qty + ")").substr(0, 8), "INSERTED");
        }
        for (int i = 1; i <= 6; ++i) {
            const std::string qty = std::to_string(i);
            ASSERT_EQ(db->Run("INSERT INTO q VALUES ('z', " + qty + ")").substr(0, 8), "INSERTED");
        }
        ASSERT_EQ(db->Run("INSERT INTO q VALUES ('y', 3)").substr(0, 8), "INSERTED");
        ASSERT_EQ(db->Run("CREATE CABIN ON p(sym)").substr(0, 7), "CREATED");
        ASSERT_EQ(db->Run("CREATE CABIN ON q(sym)").substr(0, 7), "CREATED");
    }

    const std::string sql =
        "SELECT a.id, c.id FROM p AS a JOIN q AS c ON a.qty = c.qty "
        "WHERE a.sym = 'x' AND c.sym = 'y'";
    // Warmed past the n=2 threshold so the *serve* path runs, not only the
    // recording walk - the two defects live one on each side of it.
    for (int i = 0; i < 4; ++i) {
        on.Run(sql);
        off.Run(sql);
    }
    EXPECT_EQ(on.Run(sql), off.Run(sql));
}

TEST(CabinContractTest, AWriteHookAppendServesInTupleKeyOrder) {
    // **The ordering rule, minimised to one relation and one write.** A
    // walk emits a step's rows in tuple key order (I12), and a committed set
    // starts that way - but the write hook appends at the set's *end*, so
    // an UPDATE moving an earlier tuple key into an observed value leaves the set
    // out of order. Serving it in entry order then reorders a reply, which
    // is an accelerator changing a query result (§1).
    //
    // Reachable by plain single-relation SQL, which is why it lived
    // undetected: the query set above never exposed a whole multi-row set
    // for a value a write had moved into. Both relations, because the CB12
    // join queries that found this caught the heap half only.
    Instance db(/*cabins=*/true);
    Instance ref(/*cabins=*/false);
    Load(db);
    Load(ref);
    DeclareCabins(db);

    // 'ccc' is one row, tuple key 4. Declared, so this execution observes it.
    const std::string sql = "SELECT id FROM b WHERE sym = 'ccc'";
    ASSERT_EQ(db.Run(sql), ref.Run(sql));

    // tuple key 1 moves in, and lands after tuple key 4 in the entry set.
    const std::string write = "UPDATE b SET sym = 'ccc' WHERE id = 1";
    ASSERT_EQ(db.Run(write), ref.Run(write));
    EXPECT_EQ(db.Run(sql), ref.Run(sql)) << "btree: a served set emitted out of tuple key order";

    // The heap twin: the same append and the same ordering rule.
    const std::string heap_sql = "SELECT id FROM h WHERE sym = 'ccc'";
    ASSERT_EQ(db.Run(heap_sql), ref.Run(heap_sql));
    const std::string heap_write = "UPDATE h SET sym = 'ccc' WHERE id = 1";
    ASSERT_EQ(db.Run(heap_write), ref.Run(heap_write));
    EXPECT_EQ(db.Run(heap_sql), ref.Run(heap_sql))
        << "heap: a served set emitted out of tuple key order";
}

TEST(CabinContractTest, ANamedKeyBelowTheMarkIsWitnessedAndADuplicateIsNot) {
    // **Restored at BD-S3** (`instructions/v3.0.0/workorder-bd-sorted-leaf-
    // named-keys.md`) from the shape BB-S3 withdrew: caller-supplied ids
    // named out of order. Before BB they left a page's slots in insertion
    // order and a serve had to emit them as the walk did; since BD a leaf
    // places each where it sorts, so the walk's order and tuple key order are one
    // order and the served reply must equal the cabin-free one.
    //
    // And the witness (§5) runs once a row is placed: a key below the mark is
    // placed now, so it enters the entry set; a duplicate is refused before
    // placement and must not. The set's size is the witness - a surplus entry
    // is subtracted by the serve, so the reply alone cannot see one.
    Instance db(/*cabins=*/true);
    Instance base(/*cabins=*/false);
    for (Instance* d : {&db, &base}) {
        ASSERT_EQ(d->Run("CREATE TABLE e (id int64, sym varchar, qty int64) BTREE").substr(0, 7),
                  "CREATED");
        for (int id : {50, 40, 30, 20, 10}) {
            const std::string n = std::to_string(id);
            ASSERT_EQ(d->Run("INSERT INTO e VALUES (" + n + ", 'aaa', " + n + ")").substr(0, 8),
                      "INSERTED")
                << id;
        }
    }
    ASSERT_EQ(db.Run("CREATE CABIN ON e(sym)").substr(0, 7), "CREATED");

    const std::string sql = "SELECT * FROM e WHERE sym = 'aaa'";
    const std::string want = base.Run(sql);
    EXPECT_EQ(db.Run(sql), want) << "the recording walk";
    EXPECT_EQ(db.Run(sql), want) << "the served execution";

    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "e");
    ASSERT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    parser::AstValue aaa;
    aaa.type = parser::ValueType::kStr;
    aaa.str_val = "aaa";
    auto key = stats::MakeCabinKey(SymCabinId(*access.value()), aaa);
    ASSERT_TRUE(key.has_value());
    ASSERT_TRUE(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).valid());
    const std::size_t before = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).size();

    // Present: `AlreadyExists`, refused before placement, so not witnessed.
    const std::string present = "INSERT INTO e VALUES (30, 'aaa', 99)";
    const std::string refused_present = base.Run(present);
    EXPECT_EQ(refused_present.rfind("ERR", 0), 0u) << refused_present;
    EXPECT_NE(refused_present.find("duplicate tuple key"), std::string::npos)
        << refused_present;
    EXPECT_EQ(db.Run(present), refused_present);
    EXPECT_EQ(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).size(), before) << "a refused key reached the entry set";

    // Absent and below the mark: placed where it sorts, and witnessed.
    const std::string absent = "INSERT INTO e VALUES (25, 'aaa', 25)";
    EXPECT_EQ(base.Run(absent).rfind("INSERTED", 0), 0u);
    EXPECT_EQ(db.Run(absent).rfind("INSERTED", 0), 0u);
    EXPECT_EQ(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).size(), before + 1) << "a placed key was not witnessed";
    EXPECT_EQ(db.Run(sql), base.Run(sql)) << "the served reply after a key below the mark";
    const std::string ordered = sql + " ORDER BY id";
    EXPECT_EQ(db.Run(ordered), base.Run(ordered));

    // The mark did not move for a key below it: the next omitted tuple key is 51.
    const std::string next = "INSERT INTO e VALUES ('aaa', 60)";
    const std::string issued = base.Run(next);
    EXPECT_NE(issued.find(" id=51 "), std::string::npos) << issued;
    EXPECT_EQ(db.Run(next), issued);
}

TEST(CabinContractTest, ACorrelatedExistsConvergesToObservedSets) {
    // cabin.md §4a's non-convergence, closed: an EXISTS whose every
    // outer key has a qualifying match stops each recording walk before it
    // can commit, so the probed values re-observed forever and every
    // execution paid the full miss path. In sub-chain mode the walk now
    // completes *through* the stop - the answer is already decided, the
    // remaining rows feed the recording alone - and the set commits.
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);

    // Every sym has a row with qty > 30 ('aaa' has 60, 'bbb' 80, 'ccc' 40,
    // 'ddd' 70), so pre-fix no key ever recorded.
    const std::string q =
        "SELECT id FROM h AS o WHERE EXISTS "
        "(SELECT i.id FROM h AS i WHERE i.sym = o.sym AND i.qty > 30)";
    const std::string first = db.Run(q);
    ASSERT_EQ(first.rfind("ERR", 0), std::string::npos) << first;
    // The correlated form earns observation per key (§4a), so the ladder
    // is per key and not per execution: 'aaa' and 'bbb' repeat *within*
    // one execution (outer rows 1/3/6 and 2/5/8) and record on their
    // second outer row; 'ccc' and 'ddd' are touched once per execution
    // and need this second one. Both record through the stops.
    EXPECT_EQ(db.Run(q), first);

    // The witness: after the second execution the probed values are
    // observed sets, not eternal misses - the completed-through-stop walk
    // is what lets each commit.
    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "h", nullptr);
    ASSERT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    const std::uint64_t cabin_id = SymCabinId(*access.value());
    ASSERT_NE(cabin_id, 0u);
    for (const char* sym : {"aaa", "bbb", "ccc", "ddd"}) {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = sym;
        auto key = stats::MakeCabinKey(cabin_id, v);
        ASSERT_TRUE(key.has_value());
        EXPECT_TRUE(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).valid()) << sym;
    }

    // And the served executions answer exactly what the first did.
    for (int r = 0; r < 3; ++r) EXPECT_EQ(db.Run(q), first);

    // The completed set is whole, not the prefix the stop saw: a probe of
    // a recorded value returns every matching row byte-identically to a
    // cabin-free walk.
    //
    // **'bbb' is the value that discriminates**, which is why every sym is
    // probed rather than one. Its rows are 2, 5 and 8 and the EXISTS stop
    // landed on 5 (qty 50, the first over 30), so a set committed at the
    // stop would be missing row 8 - the C1 break. 'aaa' cannot show that:
    // its stop lands on 6, the last of its rows, so its prefix and its
    // whole set are the same list and a partial commit would pass.
    Instance ref(/*cabins=*/false);
    Load(ref);
    for (const char* sym : {"aaa", "bbb", "ccc", "ddd"}) {
        const std::string probe = std::string("SELECT * FROM h WHERE sym = '") + sym + "'";
        EXPECT_EQ(db.Run(probe), ref.Run(probe)) << sym;
    }
}

TEST(CabinContractTest, ACapRefusedValueKeepsTheShortCircuitedCost) {
    // The review's reproduction of the completion license's cap hole,
    // pinned: with caps a value cannot fit under, CB13's walk-through-stops
    // must not run - each doomed attempt was a full relation walk, re-armed
    // on every probe, and under a tight row budget the cabined database
    // answered ResourceExhausted where the cabin-free one answered rows.
    // An accelerator changing a result is what §1 forbids outright.
    //
    // Caps: 'aaa' and 'bbb' have three rows each, past the entry cap of 2;
    // the value cap of 2 lets at most two values observe at all. The
    // per-statement budget of 60 rows bounds one execution comfortably
    // when every stop ends its walk (~25 examined), and not when doomed
    // completions walk the whole relation per outer row (8 x 8 and up).
    stats::CabinLimits limits;
    limits.max_values = 2;
    limits.max_entries_per_value = 2;
    Instance db(/*cabins=*/true, limits, exec::Budget(60));
    Instance ref(/*cabins=*/false, {}, exec::Budget(60));
    Load(db);
    Load(ref);
    DeclareCabins(db);

    const std::string q =
        "SELECT id FROM h AS o WHERE EXISTS "
        "(SELECT i.id FROM h AS i WHERE i.sym = o.sym AND i.qty > 30)";
    for (int r = 0; r < 4; ++r) {
        const std::string got = db.Run(q);
        const std::string want = ref.Run(q);
        ASSERT_EQ(got.rfind("ERR", 0), std::string::npos)
            << "round " << r << ": the cabined side burned budget on doomed walks: " << got;
        EXPECT_EQ(got, want) << "round " << r;
    }

    // The teeth (re-armed 2026-08-19 - review R1): the budget assertion
    // above went hollow the moment completion rows stopped charging it,
    // which is itself correct - so the bound moves to the work counter,
    // which completion rows still honestly increment. With the gates in
    // place a probe of a cap-refused value ends at the sub-chain's own
    // stop; with either gate removed the doomed completions walk the
    // relation per outer row and `examined=` says so. Measured with the
    // gates: ~30 inner rows; with them removed: 65+.
    const std::string plan = db.Run("ANALYZE " + q);
    const std::size_t at = plan.find("examined=");
    ASSERT_NE(at, std::string::npos) << plan;
    const long examined = std::strtol(plan.c_str() + at + 9, nullptr, 10);
    EXPECT_LT(examined, 45) << "doomed completion walks ran: " << plan;
}

TEST(CabinContractTest, CorrelatedScansCountWalksNotKinds) {
    // The counter's execution-level definition (step_vm.hpp): a sub-chain
    // driving step that actually walked. Three facts pinned, each a gap of
    // the old compile-time kind test:
    Instance db(/*cabins=*/true);
    Load(db);
    DeclareCabins(db);

    // 1. A cabined EXISTS's early executions walk per outer row - the
    //    first sights, the second records (§4a's per-key n = 2) - and the
    //    counter says so both times.
    const std::string q =
        "ANALYZE SELECT id FROM h AS o WHERE EXISTS "
        "(SELECT i.id FROM h AS i WHERE i.sym = o.sym)";
    EXPECT_NE(db.Run(q).find("corr_scans="), std::string::npos);
    EXPECT_NE(db.Run(q).find("corr_scans="), std::string::npos);

    // 2. Once converged, every probe serves and nothing walks - the
    //    counter goes quiet exactly when the quadratic work does. (A zero
    //    counter is not printed.)
    const std::string third = db.Run(q);
    EXPECT_EQ(third.find("corr_scans="), std::string::npos) << third;

    // 3. A kFilterScan driver - a literal beside the correlation, no cabin
    //    involved - walks every evaluation and now counts, where the old
    //    kind test never counted it at all.
    Instance plain(/*cabins=*/true);
    Load(plain);
    const std::string fs =
        "ANALYZE SELECT id FROM b AS o WHERE EXISTS "
        "(SELECT i.id FROM b AS i WHERE i.qty = 45 AND i.sym = o.sym)";
    EXPECT_NE(plain.Run(fs).find("corr_scans="), std::string::npos);
    EXPECT_NE(plain.Run(fs).find("corr_scans="), std::string::npos);  // never converges
}

TEST(CabinContractTest, ANeverRepeatingKeyObservesNothing) {
    // §7b.8's uncovered distribution, closed on the Cabin side: a join
    // whose outer keys never repeat used to record a set - and its
    // forever write-hook tax - for every first touch, because a declared
    // Cabin's n = 1 spoke for values the operator never named. The
    // correlated form now earns observation per key: one execution of a
    // join touching a key once leaves it unobserved, and the reply is
    // byte-identical to the cabin-free walk.
    Instance db(/*cabins=*/true);
    Instance ref(/*cabins=*/false);
    Load(db);
    Load(ref);
    DeclareCabins(db);

    // 'ccc' has one row (id 4), so x.id = 4 probes it exactly once.
    const std::string q =
        "SELECT x.id, y.id FROM h AS x JOIN h AS y ON y.sym = x.sym "
        "WHERE x.id BETWEEN 4 AND 4";
    EXPECT_EQ(db.Run(q), ref.Run(q));

    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "h", nullptr);
    ASSERT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    const std::uint64_t cabin_id = SymCabinId(*access.value());
    parser::AstValue v;
    v.type = parser::ValueType::kStr;
    v.str_val = "ccc";
    auto key = stats::MakeCabinKey(cabin_id, v);
    ASSERT_TRUE(key.has_value());
    EXPECT_FALSE(db.cabins().Find(*key, stats::CabinStore::kAnySnapshot).valid()) << "a once-touched key must not record";

    // And the literal form is untouched: the operator named this value,
    // and the declaration's n = 1 still records it on the first miss.
    //
    // **'ddd', not 'ccc'** - the join above already sighted 'ccc' once, so
    // a literal probe of it arrives at count 2 and would record even at
    // n = 2. 'ddd' (one row, id 7) is untouched by the `x.id = 4` join, so
    // this is a genuine first touch and the assertion is the A/B this test
    // exists to make: same instance, same cabin, same single-row key
    // shape, differing only in probe form.
    parser::AstValue lit;
    lit.type = parser::ValueType::kStr;
    lit.str_val = "ddd";
    auto lit_key = stats::MakeCabinKey(cabin_id, lit);
    ASSERT_TRUE(lit_key.has_value());
    ASSERT_FALSE(db.cabins().Find(*lit_key, stats::CabinStore::kAnySnapshot).valid());
    EXPECT_EQ(db.Run("SELECT * FROM h WHERE sym = 'ddd'"),
              ref.Run("SELECT * FROM h WHERE sym = 'ddd'"));
    EXPECT_TRUE(db.cabins().Find(*lit_key, stats::CabinStore::kAnySnapshot).valid())
        << "the declared literal probe records first-touch";
}


// ---- Expression Cabins (AQ-S2) --------------------------------------------
//
// The same contract for a key function: `DATE(ts)`'s set for a day must
// neither lose nor gain a row, on a btree and a heap relation, against a
// database with no Cabin at all - serving, and through writes made after
// observation, re-read after every write.

void LoadDated(Instance& db) {
    for (const char* sql : {"CREATE TABLE eb (id int64, ts timestamp NULL, qty int64) BTREE",
                            "CREATE TABLE eh (id int64, ts timestamp NULL, qty int64) HEAP"}) {
        ASSERT_EQ(db.Run(sql).substr(0, 7), "CREATED");
    }
    const char* kStamps[] = {"'2026-10-01 00:00:00'", "'2026-10-01 23:59:59.999999'",
                             "'2026-10-02 00:00:00'", "NULL",
                             "'1969-12-31 23:00:00'", "'2026-10-01 12:00:00'"};
    for (int i = 0; i < 6; ++i) {
        const std::string row = std::string("(") + kStamps[i] + ", " + std::to_string(i) + ")";
        ASSERT_EQ(db.Run("INSERT INTO eb VALUES " + row).substr(0, 8), "INSERTED");
        ASSERT_EQ(db.Run("INSERT INTO eh VALUES (" + std::to_string(i + 1) + ", " + row.substr(1))
                      .substr(0, 8),
                  "INSERTED");
    }
}

const std::vector<std::string>& DatedQueries() {
    static const std::vector<std::string> kQueries = {
        "SELECT * FROM eb WHERE DATE(ts) = '2026-10-01'",
        "SELECT * FROM eb WHERE DATE(ts) = '2026-10-02'",
        "SELECT * FROM eb WHERE DATE(ts) = '1969-12-31'",
        "SELECT * FROM eb WHERE DATE(ts) = '2000-01-01'",
        "SELECT id FROM eb WHERE DATE(ts) = '2026-10-01' AND qty > 0",
        "SELECT * FROM eh WHERE DATE(ts) = '2026-10-01'",
        "SELECT * FROM eh WHERE DATE(ts) = '2000-01-01'",
        "SELECT * FROM eb",
    };
    return kQueries;
}

std::vector<std::string> RunDated(Instance& db, int rounds) {
    std::vector<std::string> out;
    for (int r = 0; r < rounds; ++r) {
        for (const std::string& sql : DatedQueries()) out.push_back(db.Run(sql));
    }
    return out;
}

TEST(CabinContractTest, ExpressionCabinsChangeNoReplyServingOrWitnessing) {
    Instance db(/*cabins=*/true);
    Instance ref(/*cabins=*/false);
    LoadDated(db);
    LoadDated(ref);
    ASSERT_EQ(db.Run("CREATE CABIN ON eb (DATE(ts))").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("CREATE CABIN ON eh (DATE(ts))").substr(0, 7), "CREATED");

    std::vector<std::string> got = RunDated(db, 3);
    std::vector<std::string> want = RunDated(ref, 3);
    EXPECT_GT(db.cabins().stats().hits, 0u) << "nothing was served, so nothing was tested";

    const std::vector<std::string> kWrites = {
        "INSERT INTO eb VALUES ('2026-10-01 06:00:00', 7)",  // into an observed day
        "INSERT INTO eh VALUES (7, '2026-10-01 06:00:00', 7)",
        "INSERT INTO eb VALUES ('2000-01-01 06:00:00', 8)",  // a day observed as empty
        "INSERT INTO eh VALUES (8, '2000-01-01 06:00:00', 8)",
        "UPDATE eb SET ts = '2026-10-02 05:00:00' WHERE id = 1",  // one day to another
        "UPDATE eh SET ts = '2026-10-02 05:00:00' WHERE id = 1",
        "UPDATE eb SET ts = '2026-10-01 05:00:00' WHERE id = 1",  // and back
        "UPDATE eh SET ts = '2026-10-01 05:00:00' WHERE id = 1",
        "UPDATE eb SET ts = '2026-10-01 07:00:00' WHERE id = 4",  // from NULL
        "UPDATE eh SET ts = '2026-10-01 07:00:00' WHERE id = 4",
        "UPDATE eb SET qty = 70 WHERE id = 2",  // no input moved
        "UPDATE eh SET qty = 70 WHERE id = 2",
        "UPDATE eb SET ts = NULL WHERE id = 6",  // to NULL: no key
        "UPDATE eh SET ts = NULL WHERE id = 6",
        "DELETE FROM eb WHERE id = 3",
        "DELETE FROM eh WHERE id = 3",
    };
    for (const std::string& write : kWrites) {
        const std::string a = db.Run(write);
        ASSERT_EQ(a, ref.Run(write)) << write;
        ASSERT_NE(a.substr(0, 3), "ERR") << write << " -> " << a;
        const std::vector<std::string> after_db = RunDated(db, 1);
        const std::vector<std::string> after_ref = RunDated(ref, 1);
        got.insert(got.end(), after_db.begin(), after_db.end());
        want.insert(want.end(), after_ref.begin(), after_ref.end());
    }
    ASSERT_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        EXPECT_EQ(got[i], want[i]) << "diverged at reply " << i << " ("
                                   << DatedQueries()[i % DatedQueries().size()] << ")";
    }
}

// A cover on a heap whose hints all fail answers as no Cabin would: each
// entry resolves by the hidden key's descent, and nothing is banked against
// the cover's empty probe value - which, served as authoritative, would be
// an empty set for every later `DATE(ts) = d`.
TEST(CabinContractTest, AHeapCoversFailedHintsChangeNoReply) {
    Instance db(/*cabins=*/true);
    Instance ref(/*cabins=*/false);
    LoadDated(db);
    LoadDated(ref);
    ASSERT_EQ(db.Run("CREATE CABIN ON eh (DATE(ts))").substr(0, 7), "CREATED");
    const std::string day = "SELECT * FROM eh WHERE DATE(ts) = '2026-10-01'";
    const std::string cover =
        "SELECT * FROM eh WHERE ts BETWEEN '2026-10-01 00:00:00' AND '2026-10-01 23:59:59'";
    ASSERT_EQ(db.Run(day), ref.Run(day));  // observes the day

    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "eh");
    ASSERT_TRUE(oid.ok());
    auto access = db.catalog().InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok());
    ASSERT_EQ(access.value()->expr_cabins.size(), 1u);
    parser::AstValue value;
    value.type = parser::ValueType::kInt;
    value.int_val = 20727;  // 2026-10-01
    auto key = stats::MakeCabinKey(access.value()->expr_cabins[0].id, value);
    ASSERT_TRUE(key.has_value());
    const stats::CabinSet entries = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(entries.valid());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const stats::CabinEntry entry = entries.At(i);
        entries.Heal(i, entry.page_id, static_cast<std::uint16_t>((entry.slot + 3) % 6),
                     entry.page_epoch);
    }

    EXPECT_EQ(db.Run(cover), ref.Run(cover));
    for (int round = 0; round < 3; ++round) {
        EXPECT_EQ(db.Run(day), ref.Run(day)) << "round " << round;
        EXPECT_EQ(db.Run(cover), ref.Run(cover)) << "round " << round;
    }
}

}  // namespace
}  // namespace kds::server
