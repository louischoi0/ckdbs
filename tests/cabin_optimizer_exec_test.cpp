#include "kds/exec/cabin_optimizer_exec.hpp"

#include "kds/exec/tuple_verify.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_optimizer.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/optimizer_signals.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "view_text.hpp"

// PHY04 - the cabin optimizer's executor. The acceptance: each action end
// to end on small relations, a mid-build interruption discarding cleanly,
// and the kill switch harmless in both directions. The build's busy-row
// deferral - the completeness argument inherited from AST06 - gets its own
// case, because it is the one rule whose violation would be invisible in a
// reply and fatal to the superset invariant.

namespace kds::server {
namespace {

constexpr sched::MonoTimeNs kHalfLife = 600'000'000'000ULL;

class Instance {
public:
    // The signals run under a manual clock parked at t=1: parked, decay is
    // a no-op and every earlier test reads exactly as it did under a null
    // clock; advanced, scores decay - which is what the lifecycle E2E
    // needs a workload shift to look like.
    Instance() : signals_(&clock_, kHalfLife) {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        EXPECT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        cabins_.emplace();
        cabins_->set_signals(&signals_);
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        txn_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, &*cabins_, &*txn_);
        dispatcher_->set_optimizer_signals(&signals_);
        // The controller is on in this fixture: a switched-off one collects
        // nothing (`docs/rules/rules.md` §3a), and these tests feed it.
        dispatcher_->set_cabin_optimizer_enabled(true);
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    CommandDispatcher& dispatcher() { return *dispatcher_; }
    catalog::Catalog& catalog() { return boot_->catalog; }
    storage::InMemoryPageStore& store() { return store_; }
    stats::CabinStore& cabins() { return *cabins_; }
    stats::OptimizerSignals& signals() { return signals_; }
    sched::ManualClock& clock() { return clock_; }
    txn::TransactionManager& txn() { return *txn_; }

private:
    storage::InMemoryPageStore store_{kFirstUserPageId};
    sched::ManualClock clock_{1};
    stats::OptimizerSignals signals_;
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> txn_;
    std::optional<CommandDispatcher> dispatcher_;
};

const std::function<bool()> kAlwaysOn = [] { return true; };

void LoadBtree(Instance& db) {
    ASSERT_EQ(db.Run("CREATE TABLE b (id int64, sym varchar, qty int64) BTREE").substr(0, 7),
              "CREATED");
    const char* kSyms[] = {"aaa", "bbb", "aaa", "ccc"};
    for (int i = 0; i < 4; ++i) {
        ASSERT_EQ(db.Run(std::string("INSERT INTO b VALUES ('") + kSyms[i] + "', " +
                         std::to_string((i + 1) * 10) + ")")
                      .substr(0, 8),
                  "INSERTED");
    }
}

// Creates an optimizer-owned Cabin directly - the CREATE action's catalog
// half, isolated - and returns its id.
std::uint64_t MakeAutoCabin(Instance& db, const char* table) {
    auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, table);
    EXPECT_TRUE(oid.ok());
    auto created = db.catalog().CreateCabin(oid.value(), /*col_pos=*/1,
                                            catalog::kCabinOriginAuto);
    EXPECT_TRUE(created.ok()) << created.status().message();
    return created.value();
}

// The same, and a plan that names the Cabin for the `sym = <value>` shape
// the cells below probe with: a controller-made Cabin is read through by no
// statement until one does (CX-Q6 (a)), so without it no probe would sight
// a value for a build to seed from.
std::uint64_t MakeServedAutoCabin(Instance& db, const char* table) {
    const std::uint64_t cabin_id = MakeAutoCabin(db, table);
    const std::string name(table);
    const std::string made =
        db.Run("CREATE PLAN serve_" + name + " FOR SELECT * FROM " + name +
               " WHERE sym = 'any' VARIANT v ELSE ORDER (" + name + ") ACCESS " + name +
               " CABIN (sym)");
    EXPECT_EQ(made.substr(0, 12), "CREATED PLAN") << made;
    return cabin_id;
}

stats::ActionItem ExtendAction(Instance& db, const char* table, std::uint64_t cabin_id) {
    stats::ActionItem action;
    action.action = stats::CabinAction::kExtend;
    action.reason = stats::ActionReason::kCoverageExpansion;
    action.cabin_id = cabin_id;
    action.rel_oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, table).value();
    action.col_pos = 1;
    return action;
}

TEST(CabinOptimizerExecTest, TheFullLoopCreatesACabinFromHotTraffic) {
    Instance db;
    ASSERT_EQ(db.Run("CREATE TABLE h (id int64, sym varchar)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("INSERT INTO h VALUES ('aaa')").substr(0, 8), "INSERTED");

    // A tight config so a one-page relation can clear the bar: the probe
    // cost is zeroed and two confirmations suffice. Nothing depends on the
    // numbers - the loop is what is under test.
    stats::CabinOptimizerConfig config;
    config.p_cabin_pages = 0;
    config.confirm_snapshots = 2;
    stats::CabinOptimizer controller(config);
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);

    // Hot filter-scan traffic: sym has no Cabin, so the shape compiles to
    // kFilterScan and arrives as a candidate. Two ticks of sustained
    // evidence and the CREATE lands - snapshot, Decide, Apply, catalog.
    const std::string probe = "SELECT * FROM h WHERE sym = 'aaa'";
    for (int tick = 0; tick < 3; ++tick) {
        for (int i = 0; i < 5; ++i) db.Run(probe);
        ASSERT_TRUE(executor.Tick(db.signals(), kAlwaysOn).ok());
    }

    auto rows = db.catalog().ListCabins();
    ASSERT_TRUE(rows.ok());
    bool found = false;
    for (const catalog::SysCabinRow& row : rows.value()) {
        if (row.column_no == 1 && row.origin == catalog::kCabinOriginAuto) found = true;
    }
    EXPECT_TRUE(found) << "hot traffic never became an optimizer-owned Cabin";
    EXPECT_GE(controller.pages_committed(), 1u);
}

TEST(CabinOptimizerExecTest, ExtendBuildsEverySeededSetInOneCompleteWalk) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeServedAutoCabin(db, "b");

    // Sight two values once each - below the auto n=2 record threshold, so
    // both are seeded-but-unobserved. 'zzz' matches nothing, which is the
    // case worth having: an observed empty set is the authoritative
    // zero-rows answer.
    db.Run("SELECT * FROM b WHERE sym = 'aaa'");
    db.Run("SELECT * FROM b WHERE sym = 'zzz'");
    ASSERT_EQ(db.cabins().SightedUnobservedOf(cabin_id).size(), 2u);

    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());

    auto aaa = stats::MakeCabinKey(cabin_id, [] {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = "aaa";
        return v;
    }());
    auto zzz = stats::MakeCabinKey(cabin_id, [] {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = "zzz";
        return v;
    }());
    ASSERT_TRUE(aaa.has_value() && zzz.has_value());

    const stats::CabinSet aaa_set = db.cabins().Find(*aaa, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(aaa_set.valid()) << "the seeded value was not observed";
    EXPECT_EQ(aaa_set.size(), 2u) << "'aaa' has exactly two rows";
    const stats::CabinSet zzz_set = db.cabins().Find(*zzz, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(zzz_set.valid()) << "the empty value was not observed";
    EXPECT_TRUE(zzz_set.empty()) << "an observed no-rows value is an *empty* set";

    // And the served path agrees: the next probe is a Cabin hit.
    const std::string analyzed = db.Run("ANALYZE SELECT * FROM b WHERE sym = 'aaa'");
    EXPECT_NE(analyzed.find("cabin_hits=1"), std::string::npos) << analyzed;
}

TEST(CabinOptimizerExecTest, TheKillSwitchMidBuildDiscardsCleanly) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeServedAutoCabin(db, "b");
    db.Run("SELECT * FROM b WHERE sym = 'aaa'");  // seed one value

    // On for the action boundary, off by the first page boundary: the
    // build aborts mid-walk and commits nothing.
    int calls = 0;
    const std::function<bool()> off_mid_build = [&] { return ++calls <= 1; };
    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, off_mid_build).ok());
    EXPECT_EQ(db.cabins().ObservedValuesOf(cabin_id).size(), 0u)
        << "an interrupted build committed a partial walk";

    // The evidence survived the discard: switched back on, the same
    // action completes.
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());
    EXPECT_EQ(db.cabins().ObservedValuesOf(cabin_id).size(), 1u);
}

TEST(CabinOptimizerExecTest, ABusyRowDefersTheBuildUntilItSettles) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeServedAutoCabin(db, "b");
    db.Run("SELECT * FROM b WHERE sym = 'aaa'");  // seed

    // An in-flight row: counted, its abort leaves a phantom; skipped, its
    // commit was already missed by the write hook. The build must defer.
    ASSERT_EQ(db.Run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(db.Run("INSERT INTO b VALUES ('aaa', 99)").substr(0, 8), "INSERTED");

    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller,
                                          &db.txn());
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());
    EXPECT_TRUE(db.cabins().ObservedValuesOf(cabin_id).empty())
        << "the build observed a set while a writer was in flight";

    ASSERT_EQ(db.Run("COMMIT").substr(0, 6), "COMMIT");
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());
    auto key = stats::MakeCabinKey(cabin_id, [] {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = "aaa";
        return v;
    }());
    const stats::CabinSet set = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(set.valid());
    EXPECT_EQ(set.size(), 3u) << "the settled build must see the committed third row";
}

TEST(CabinOptimizerExecTest, HealRepairsBrokenHintsAndErasesDanglingTupleKeys) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeServedAutoCabin(db, "b");
    db.Run("SELECT * FROM b WHERE sym = 'aaa'");
    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());

    auto key = stats::MakeCabinKey(cabin_id, [] {
        parser::AstValue v;
        v.type = parser::ValueType::kStr;
        v.str_val = "aaa";
        return v;
    }());
    {
        const stats::CabinSet set = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
        ASSERT_TRUE(set.valid());
        ASSERT_EQ(set.size(), 2u);

        // Break every hint, and plant a dangling tuple key with a plausible one.
        // Both go through the store since AT-S7 - `Heal` writes a hint and
        // `NoteWrite` grows a set, and the handle does neither itself.
        for (std::size_t i = 0; i < set.size(); ++i) {
            const stats::CabinEntry entry = set.At(i);
            set.Heal(i, entry.page_id, static_cast<std::uint16_t>(entry.slot + 3),
                     entry.page_epoch);
        }
        stats::CabinEntry dangling = set.At(0);
        dangling.tuple_key = 999'999;
        db.cabins().NoteWrite(*key, dangling);
    }

    stats::ActionItem heal = ExtendAction(db, "b", cabin_id);
    heal.action = stats::CabinAction::kHeal;
    heal.reason = stats::ActionReason::kQualityHeal;
    ASSERT_TRUE(executor.Apply({heal}, kAlwaysOn).ok());

    const stats::CabinSet healed = db.cabins().Find(*key, stats::CabinStore::kAnySnapshot);
    ASSERT_TRUE(healed.valid());
    EXPECT_EQ(healed.size(), 2u) << "the dangling tuple key was not erased";
    for (std::size_t i = 0; i < healed.size(); ++i) {
        const stats::CabinEntry entry = healed.At(i);
        exec::VerifiedTuple verified =
            exec::VerifyTupleAt(db.store(), entry.page_id, entry.slot, entry.tuple_key,
                                entry.page_epoch, heal.rel_oid);
        EXPECT_TRUE(verified.ok()) << "a healed hint still fails verification";
    }
}

TEST(CabinOptimizerExecTest, DropRemovesTheRowTheSetsAndTheControllerEntry) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeAutoCabin(db, "b");
    db.Run("SELECT * FROM b WHERE sym = 'aaa'");
    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());
    controller.NoteCreated(db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b").value(), 1, cabin_id, 3);
    ASSERT_EQ(controller.pages_committed(), 3u);

    stats::ActionItem drop = ExtendAction(db, "b", cabin_id);
    drop.action = stats::CabinAction::kDrop;
    drop.reason = stats::ActionReason::kSustainedDecay;
    ASSERT_TRUE(executor.Apply({drop}, kAlwaysOn).ok());

    auto rows = db.catalog().ListCabins();
    ASSERT_TRUE(rows.ok());
    for (const catalog::SysCabinRow& row : rows.value()) {
        EXPECT_NE(row.cabin_id, cabin_id) << "the catalog row survived the drop";
    }
    EXPECT_TRUE(db.cabins().ObservedValuesOf(cabin_id).empty());
    EXPECT_EQ(controller.pages_committed(), 0u);
}

// ---- A Cabin row an open transaction's rollback still needs ---------------
//
// A Cabin's row is retired outside any transaction, and a rollback that then
// misses it halts the instance (AUDIT_001 15-1, 15-2).

bool CabinExists(Instance& db, std::uint64_t cabin_id) {
    auto rows = db.catalog().ListCabins();
    EXPECT_TRUE(rows.ok()) << rows.status().message();
    if (!rows.ok()) return false;
    return std::ranges::any_of(rows.value(), [&](const catalog::SysCabinRow& row) {
        return row.cabin_id == cabin_id;
    });
}

TEST(CabinOptimizerExecTest, DropCabinIsRefusedOnARowItsOwnTransactionWrote) {
    Instance db;
    LoadBtree(db);
    Session s;
    const auto run = [&](const char* sql) { return db.dispatcher().Dispatch(sql, &s).response; };
    ASSERT_EQ(run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(run("CREATE TABLE t (id int64, v varchar CABIN)").substr(0, 7), "CREATED");
    const std::string refused = run("DROP CABIN ON t(v)");
    EXPECT_EQ(refused.substr(0, 3), "ERR") << refused;
    EXPECT_NE(refused.find("(byte 16)"), std::string::npos) << refused;
    const std::string ended = run("ROLLBACK");
    EXPECT_EQ(ended.substr(0, 8), "ROLLBACK") << ended;
    EXPECT_EQ(db.Run("INSERT INTO b VALUES ('ddd', 50)").substr(0, 8), "INSERTED");

    // Decided, the row is nobody's.
    ASSERT_EQ(run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(run("CREATE TABLE t (id int64, v varchar CABIN)").substr(0, 7), "CREATED");
    ASSERT_EQ(run("COMMIT").substr(0, 6), "COMMIT");
    EXPECT_EQ(run("DROP CABIN ON t(v)").substr(0, 7), "DROPPED");
}

TEST(CabinOptimizerExecTest, TheControllerLeavesACabinAnOpenDropTableMarked) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeAutoCabin(db, "b");
    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    const auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b").value();
    controller.NoteCreated(oid, 1, cabin_id, 3);

    Session dropper;
    const auto run = [&](const char* sql) {
        return db.dispatcher().Dispatch(sql, &dropper).response;
    };
    ASSERT_EQ(run("BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(run("DROP TABLE b").substr(0, 7), "DROPPED");

    // A statement no longer finds the table by its name; the controller holds
    // the Cabin's id.
    EXPECT_EQ(db.catalog().DropCabin(cabin_id).code(), StatusCode::kTxnConflict);
    EXPECT_TRUE(CabinExists(db, cabin_id));

    // The tick goes on past it, and the entry is kept for a later one.
    stats::ActionItem drop{};
    drop.action = stats::CabinAction::kDrop;
    drop.reason = stats::ActionReason::kSustainedDecay;
    drop.cabin_id = cabin_id;
    drop.rel_oid = oid;
    drop.col_pos = 1;
    const Status applied = executor.Apply({drop, drop}, kAlwaysOn);
    EXPECT_TRUE(applied.ok()) << applied.message();
    EXPECT_EQ(executor.counters().drops, 0u);
    EXPECT_EQ(controller.pages_committed(), 3u);
    EXPECT_TRUE(CabinExists(db, cabin_id));

    // A budget swap whose DROP is held off builds nothing in its place.
    stats::ActionItem swap = drop;
    swap.reason = stats::ActionReason::kBudgetSwap;
    stats::ActionItem create;
    create.action = stats::CabinAction::kCreate;
    create.reason = stats::ActionReason::kSustainedBenefit;
    create.rel_oid = oid;
    create.col_pos = 2;
    ASSERT_TRUE(executor.Apply({swap, create}, kAlwaysOn).ok());
    EXPECT_EQ(executor.counters().builds_deferred, 1u);
    EXPECT_EQ(executor.counters().creates, 0u);

    const std::string ended = run("ROLLBACK");
    EXPECT_EQ(ended.substr(0, 8), "ROLLBACK") << ended;
    EXPECT_TRUE(CabinExists(db, cabin_id));
    EXPECT_EQ(db.Run("INSERT INTO b VALUES ('ddd', 50)").substr(0, 8), "INSERTED");

    ASSERT_TRUE(executor.Apply({drop}, kAlwaysOn).ok());
    EXPECT_EQ(executor.counters().drops, 1u);
    EXPECT_FALSE(CabinExists(db, cabin_id));
}

// ---- PHY06: the view, the counters, the completion edges -----------------

TEST(CabinOptimizerExecTest, AnExtendReportsItsNewPageTotalToTheBudget) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeAutoCabin(db, "b");
    db.Run("SELECT * FROM b WHERE sym = 'aaa'");  // seed one value

    stats::CabinOptimizer controller;
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    // A deliberately wrong CREATE-time count, so the edge is visible: the
    // report is the proxy's *total* (1 page for these sets), not a delta on
    // top of whatever the estimate said.
    controller.NoteCreated(db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b").value(), 1, cabin_id, 7);
    ASSERT_EQ(controller.pages_committed(), 7u);

    ASSERT_TRUE(executor.Apply({ExtendAction(db, "b", cabin_id)}, kAlwaysOn).ok());
    EXPECT_EQ(controller.pages_committed(), 1u)
        << "the completed extend did not report the new total";
    EXPECT_EQ(executor.counters().extends, 1u);
}

TEST(CabinOptimizerExecTest, TheViewReportsTheLifecycleAndTheCountersCount) {
    Instance db;
    ASSERT_EQ(db.Run("CREATE TABLE h (id int64, sym varchar)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("INSERT INTO h VALUES ('aaa')").substr(0, 8), "INSERTED");

    // No view wired yet: the surface is refused as absent, never an empty
    // table wearing a fresh face.
    const std::string absent = db.Run("SHOW CABIN_OPTIMIZER");
    EXPECT_EQ(absent.rfind("ERR", 0), 0u) << absent;
    EXPECT_NE(absent.find("runs no cabin optimizer"), std::string::npos) << absent;

    stats::CabinOptimizerConfig config;
    config.p_cabin_pages = 0;
    config.confirm_snapshots = 2;
    stats::CabinOptimizer controller(config);
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    db.dispatcher().set_cabin_optimizer_view(&controller, &executor);
    ASSERT_EQ(db.Run("SET CABIN_OPTIMIZER on").substr(0, 2), "OK");

    // Two ticks: the streak confirms on the second and the CREATE lands,
    // and the view is read *at* that tick - a third tick would already
    // have decided the next action (an EXTEND, from the misses the
    // pre-observation probes left) and the newest log record would
    // truthfully name it instead.
    const std::string probe = "SELECT * FROM h WHERE sym = 'aaa'";
    for (int tick = 0; tick < 2; ++tick) {
        for (int i = 0; i < 5; ++i) db.Run(probe);
        ASSERT_TRUE(executor.Tick(db.signals(), kAlwaysOn).ok());
    }

    // The applied-action counters: two enabled ticks, one CREATE landed.
    EXPECT_EQ(executor.counters().ticks, 2u);
    EXPECT_EQ(executor.counters().creates, 1u);
    EXPECT_EQ(executor.counters().drops, 0u);

    // The controller's numbers are `sys.meta` fields; the view is one
    // managed entry in ACTIVE, named by relation and column, carrying its
    // last logged action.
    const std::string meta = db.Run("SHOW META");
    EXPECT_EQ(testing_view::MetaField(meta, "cabin_optimizer"), "on") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "cabin_optimizer_managed"), "1") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "cabin_optimizer_page_budget"), "1024") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "cabin_optimizer_creates"), "1") << meta;
    const std::string view = db.Run("SHOW CABIN_OPTIMIZER");
    const auto shown = testing_view::ReadViewText(view);
    ASSERT_EQ(shown.rows.size(), 1u) << view;
    EXPECT_EQ(shown.Find("rel_name", "h", "column"), "sym") << view;
    EXPECT_EQ(shown.Find("rel_name", "h", "state"), "ACTIVE") << view;
    EXPECT_EQ(shown.Find("rel_name", "h", "last_action"), "CREATE") << view;
    EXPECT_EQ(shown.Find("rel_name", "h", "reason"), "sustained-benefit") << view;

    // CX-Q6 (a): the Cabin the controller made moved no statement's arm -
    // the probe compiles as it did before there was one - and is read
    // through by a plan that names it.
    const std::string unpinned = db.Run("ANALYZE " + probe);
    EXPECT_EQ(unpinned.find(" cabin="), std::string::npos) << unpinned;
    ASSERT_EQ(db.Run("CREATE PLAN p FOR " + probe +
                     " VARIANT v ELSE ORDER (h) ACCESS h CABIN (sym)")
                  .substr(0, 12),
              "CREATED PLAN");

    // ANALYZE marks the optimizer-managed probe (PO9): the operator can
    // see the serving structure is one the engine may drop on its own.
    const std::string analyzed = db.Run("ANALYZE " + probe);
    EXPECT_NE(analyzed.find("cabin_optimizer=true"), std::string::npos) << analyzed;
    EXPECT_NE(analyzed.find("arm=plan"), std::string::npos) << analyzed;
}

// PHY08's E2E: the whole lifecycle in one scripted run, observed through
// the view at every stage - hot traffic earns a CREATE, the Cabin serves,
// the workload shifts and the entry DECAYs, the cooldown elapses and the
// DROP retires everything, and the reply never moves at any point. The
// advisory family's standing assertion, run across an entire lifetime.
TEST(CabinOptimizerExecTest, TheFullLifecycleObservedThroughTheView) {
    Instance db;
    ASSERT_EQ(db.Run("CREATE TABLE h (id int64, sym varchar)").substr(0, 7), "CREATED");
    const char* kSyms[] = {"aaa", "aaa", "bbb", "ccc"};
    for (const char* sym : kSyms) {
        ASSERT_EQ(db.Run(std::string("INSERT INTO h VALUES ('") + sym + "')").substr(0, 8),
                  "INSERTED");
    }
    const std::string probe = "SELECT * FROM h WHERE sym = 'aaa'";
    const std::string baseline = db.Run(probe);

    stats::CabinOptimizerConfig config;
    config.p_cabin_pages = 0;
    config.confirm_snapshots = 2;
    // T_amort and the cooldown at the neutral unit so the lifecycle runs
    // in test time: the scripted 50-half-life silences map to DECAYING
    // and DROP here, where the shipped 64/128 exist to stretch exactly
    // these gaps out to overnight scale (their sizing is
    // cabin_optimizer_test's own case).
    config.amort_windows = stats::kFixOne;
    config.cooldown_half_lives = 2;
    stats::CabinOptimizer controller(config);
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    db.dispatcher().set_cabin_optimizer_view(&controller, &executor);
    ASSERT_EQ(db.Run("SET CABIN_OPTIMIZER on").substr(0, 2), "OK");

    // Phase 1 - hot: sustained traffic confirms twice and the CREATE lands.
    for (int tick = 0; tick < 2; ++tick) {
        for (int i = 0; i < 5; ++i) db.Run(probe);
        ASSERT_TRUE(executor.Tick(db.signals(), kAlwaysOn).ok());
    }
    ASSERT_EQ(executor.counters().creates, 1u);
    const auto state = [&db](const std::string& column) {
        return testing_view::ReadViewText(db.Run("SHOW CABIN_OPTIMIZER"))
            .Find("rel_name", "h", column);
    };
    EXPECT_EQ(state("state"), "ACTIVE");
    EXPECT_EQ(state("last_action"), "CREATE");
    EXPECT_EQ(state("reason"), "sustained-benefit");

    // Phase 2 - the Cabin serves, through a plan that names it (CX-Q6 (a)):
    // two probes observe the value (auto is n=2), the next is a served hit
    // on a marked-managed probe, and the reply is byte-identical to the
    // pre-optimizer baseline.
    ASSERT_EQ(db.Run("CREATE PLAN p FOR " + probe +
                     " VARIANT v ELSE ORDER (h) ACCESS h CABIN (sym)")
                  .substr(0, 12),
              "CREATED PLAN");
    db.Run(probe);
    db.Run(probe);
    const std::string analyzed = db.Run("ANALYZE " + probe);
    EXPECT_NE(analyzed.find("cabin_hits=1"), std::string::npos) << analyzed;
    EXPECT_NE(analyzed.find("cabin_optimizer=true"), std::string::npos) << analyzed;
    EXPECT_EQ(db.Run(probe), baseline);
    // The plan goes before the workload does: a named Cabin is the plan's
    // to keep (`APlanNamingACabinRestrictsItsDrop`).
    ASSERT_EQ(db.Run("DROP PLAN p").rfind("ERR", 0), std::string::npos);

    // Phase 3 - the workload shifts: 50 half-lives of silence zero every
    // score, and the next tick moves the entry to DECAYING.
    db.clock().Advance(50 * kHalfLife);
    ASSERT_TRUE(executor.Tick(db.signals(), kAlwaysOn).ok());
    EXPECT_EQ(state("state"), "DECAYING");

    // Phase 4 - the cooldown elapses and the DROP retires the catalog row,
    // the entry sets and the controller entry.
    db.clock().Advance(50 * kHalfLife);
    ASSERT_TRUE(executor.Tick(db.signals(), kAlwaysOn).ok());
    EXPECT_EQ(executor.counters().drops, 1u);
    EXPECT_TRUE(testing_view::ReadViewText(db.Run("SHOW CABIN_OPTIMIZER")).rows.empty());

    // No residue: the catalog is clean, the probe compiles back to the
    // walk it started as, and the reply still never moved.
    EXPECT_EQ(testing_view::ReadViewText(db.Run("SHOW CABINS")).rows.size(), 0u);
    EXPECT_EQ(db.Run("ANALYZE " + probe).find(" cabin="), std::string::npos);
    EXPECT_EQ(db.Run(probe), baseline);
}

// ---- CX-S3b, CX-Q6 (a): a controller-made Cabin and the plan that names it ----

// The step line ANALYZE prints for the relation at written position `id`.
std::string StepLine(const std::string& plan, int id) {
    const std::size_t at = plan.find("step " + std::to_string(id) + " ");
    if (at == std::string::npos) return {};
    return plan.substr(at, plan.find("\\n", at) - at);
}

bool Refused(const std::string& reply) { return reply.rfind("ERR", 0) == 0; }

TEST(CabinOptimizerExecTest, AControllerMadeCabinIsReadOnlyThroughAPlanThatNamesIt) {
    Instance db;
    LoadBtree(db);
    const std::string probe = "SELECT * FROM b WHERE sym = 'aaa'";
    const std::string list = "SELECT * FROM b WHERE sym IN ('aaa', 'ccc')";
    const std::string baseline = db.Run(probe);
    const std::string list_baseline = db.Run(list);
    const std::string before = db.Run("ANALYZE " + probe);
    ASSERT_EQ(StepLine(before, 0).rfind("step 0 FilterScan ", 0), 0u) << before;

    // The Cabin exists and no step moves: not the equality's, not the value
    // list's, and a `CABIN` pin that names nothing does not reach it.
    MakeAutoCabin(db, "b");
    EXPECT_EQ(StepLine(db.Run("ANALYZE " + probe), 0), StepLine(before, 0));
    EXPECT_EQ(db.Run("ANALYZE " + list).find(" cabin="), std::string::npos);
    const std::string unnamed = db.Run("CREATE PLAN p FOR " + probe +
                                       " VARIANT v ELSE ORDER (b) ACCESS b CABIN");
    EXPECT_TRUE(Refused(unnamed)) << unnamed;
    EXPECT_NE(unnamed.find("cannot take the pinned arm CABIN"), std::string::npos) << unnamed;
    // Nor a name that is not the Cabin's column.
    const std::string elsewhere = db.Run("CREATE PLAN p FOR " + probe +
                                         " VARIANT v ELSE ORDER (b) ACCESS b CABIN (qty)");
    EXPECT_TRUE(Refused(elsewhere)) << elsewhere;
    EXPECT_NE(elsewhere.find("CABIN (qty)"), std::string::npos) << elsewhere;

    // Named, it serves: the equality and the list, each by its own plan,
    // and the rows are the walk's.
    ASSERT_FALSE(Refused(db.Run("CREATE PLAN p FOR " + probe +
                                " VARIANT v ELSE ORDER (b) ACCESS b CABIN (sym)")));
    ASSERT_FALSE(Refused(db.Run("CREATE PLAN q FOR " + list +
                                " VARIANT v ELSE ORDER (b) ACCESS b CABIN (SYM)")));
    for (const std::string& statement : {probe, list}) {
        const std::string plan = db.Run("ANALYZE " + statement);
        EXPECT_EQ(StepLine(plan, 0).rfind("step 0 CabinProbe ", 0), 0u) << plan;
        EXPECT_NE(StepLine(plan, 0).find("cabin_optimizer=true"), std::string::npos) << plan;
        EXPECT_NE(StepLine(plan, 0).find("arm=plan"), std::string::npos) << plan;
    }
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(db.Run(probe), baseline);
        EXPECT_EQ(db.Run(list), list_baseline);
    }
    // Another binding of the shape is the plan's too; another shape is not.
    EXPECT_EQ(StepLine(db.Run("ANALYZE SELECT * FROM b WHERE sym = 'bbb'"), 0)
                  .rfind("step 0 CabinProbe ", 0),
              0u);
    // (A fetch id is the statement less its select list, so `SELECT qty`
    // over the same WHERE is the same shape.)
    EXPECT_NE(db.Run("ANALYZE SELECT qty FROM b WHERE sym = 'aaa'").find(" cabin="),
              std::string::npos);
    EXPECT_EQ(db.Run("ANALYZE SELECT * FROM b WHERE sym = 'aaa' AND qty = 10").find(" cabin="),
              std::string::npos);
    const std::string shown = db.Run("SHOW PLANS");
    EXPECT_NE(shown.find("ACCESS b CABIN (sym)"), std::string::npos) << shown;

    // What `REPLACE VARIANT` can ask of a named Cabin with no statement.
    EXPECT_TRUE(Refused(
        db.Run("ALTER PLAN p REPLACE VARIANT v ELSE ORDER (b) ACCESS b CABIN (qty)")));
    EXPECT_TRUE(Refused(
        db.Run("ALTER PLAN p REPLACE VARIANT v ELSE ORDER (b) ACCESS b CABIN (nowhere)")));
}

TEST(CabinOptimizerExecTest, AJoinsInnerSideReadsAControllerMadeCabinOnlyUnderItsName) {
    Instance db;
    LoadBtree(db);
    ASSERT_EQ(db.Run("CREATE TABLE o (id int64, sym varchar) BTREE").substr(0, 7), "CREATED");
    for (const char* sym : {"aaa", "ccc", "zzz"}) {
        ASSERT_EQ(db.Run(std::string("INSERT INTO o VALUES ('") + sym + "')").substr(0, 8),
                  "INSERTED");
    }
    MakeAutoCabin(db, "b");
    const std::string join = "SELECT o.id, b.qty FROM o JOIN b ON o.sym = b.sym";
    const std::string baseline = db.Run(join);
    EXPECT_EQ(db.Run("ANALYZE " + join).find(" cabin="), std::string::npos);

    ASSERT_FALSE(Refused(db.Run("CREATE PLAN p FOR " + join +
                                " VARIANT v ELSE ORDER (o, b) ACCESS b CABIN (sym)")));
    const std::string plan = db.Run("ANALYZE " + join);
    EXPECT_EQ(StepLine(plan, 1).rfind("step 1 CabinProbe ", 0), 0u) << plan;
    EXPECT_NE(StepLine(plan, 1).find("cabin_optimizer=true"), std::string::npos) << plan;
    for (int i = 0; i < 3; ++i) EXPECT_EQ(db.Run(join), baseline);
}

TEST(CabinOptimizerExecTest, APlanNamingACabinRestrictsItsDrop) {
    Instance db;
    LoadBtree(db);
    const std::uint64_t cabin_id = MakeAutoCabin(db, "b");
    stats::CabinOptimizer controller{stats::CabinOptimizerConfig{}};
    exec::CabinOptimizerExecutor executor(db.catalog(), db.store(), db.cabins(), controller);
    executor.set_plans(&db.dispatcher().admin_plans());
    const std::string probe = "SELECT * FROM b WHERE sym = 'aaa'";
    ASSERT_FALSE(Refused(db.Run("CREATE PLAN p FOR " + probe +
                                " VARIANT v ELSE ORDER (b) ACCESS b CABIN (sym)")));
    const auto cabins = [&db] {
        return testing_view::ReadViewText(db.Run("SHOW CABINS")).rows.size();
    };

    // CX-Q4 (a): neither an operator nor the controller drops it.
    const std::string refused = db.Run("DROP CABIN ON b(sym)");
    EXPECT_EQ(refused.rfind("ERR plan 'p' names this cabin", 0), 0u) << refused;
    stats::ActionItem drop;
    drop.action = stats::CabinAction::kDrop;
    drop.reason = stats::ActionReason::kSustainedDecay;
    drop.cabin_id = cabin_id;
    drop.rel_oid =
        db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "b").value();
    drop.col_pos = 1;
    ASSERT_TRUE(executor.Apply({drop}, kAlwaysOn).ok());
    EXPECT_EQ(executor.counters().drops, 0u);
    EXPECT_EQ(executor.counters().drops_restricted, 1u);
    EXPECT_EQ(cabins(), 1u);
    EXPECT_EQ(StepLine(db.Run("ANALYZE " + probe), 0).rfind("step 0 CabinProbe ", 0), 0u);

    // A budget swap that chose it as its victim builds nothing (PO6): the
    // CREATE the DROP was to pay for waits.
    stats::ActionItem swap = drop;
    swap.reason = stats::ActionReason::kBudgetSwap;
    stats::ActionItem create;
    create.action = stats::CabinAction::kCreate;
    create.reason = stats::ActionReason::kSustainedBenefit;
    create.rel_oid = drop.rel_oid;
    create.col_pos = 2;
    ASSERT_TRUE(executor.Apply({swap, create}, kAlwaysOn).ok());
    EXPECT_EQ(executor.counters().drops_restricted, 2u);
    EXPECT_EQ(executor.counters().creates, 0u);
    EXPECT_EQ(executor.counters().builds_deferred, 1u);
    EXPECT_EQ(cabins(), 1u);

    // Disabled, the plan declares nothing: the controller's DROP lands, and
    // the plan enabled again over the missing Cabin is declined statement by
    // statement, never forced.
    ASSERT_FALSE(Refused(db.Run("ALTER PLAN p DISABLE")));
    ASSERT_TRUE(executor.Apply({drop}, kAlwaysOn).ok());
    EXPECT_EQ(executor.counters().drops, 1u);
    EXPECT_EQ(cabins(), 0u);
    ASSERT_FALSE(Refused(db.Run("ALTER PLAN p ENABLE")));
    const std::string declined = db.Run("ANALYZE " + probe);
    EXPECT_NE(declined.find("planned order=written plan=p/v plan_declined=1\\n"),
              std::string::npos)
        << declined;
    EXPECT_EQ(StepLine(declined, 0).rfind("step 0 FilterScan ", 0), 0u) << declined;
}

// S3a left a met `CABIN` pin unreached by a cell: a declared Cabin meets it,
// named or not, and is the plan's to keep as well.
TEST(CabinOptimizerExecTest, ADeclaredCabinMeetsACabinPinNamedOrNot) {
    Instance db;
    LoadBtree(db);
    ASSERT_EQ(db.Run("CREATE CABIN ON b(sym)").substr(0, 7), "CREATED");
    const std::string probe = "SELECT * FROM b WHERE sym = 'aaa'";
    const std::string baseline = db.Run(probe);
    ASSERT_FALSE(Refused(db.Run("CREATE PLAN p FOR " + probe +
                                " VARIANT v ELSE ORDER (b) ACCESS b CABIN")));
    std::string plan = db.Run("ANALYZE " + probe);
    EXPECT_EQ(StepLine(plan, 0).rfind("step 0 CabinProbe ", 0), 0u) << plan;
    EXPECT_NE(StepLine(plan, 0).find("arm=plan"), std::string::npos) << plan;
    EXPECT_EQ(plan.find("cabin_optimizer=true"), std::string::npos) << plan;
    // Unnamed, the pin names a class and no Cabin: the drop is not its.
    ASSERT_FALSE(Refused(
        db.Run("ALTER PLAN p REPLACE VARIANT v ELSE ORDER (b) ACCESS b CABIN (sym)")));
    plan = db.Run("ANALYZE " + probe);
    EXPECT_EQ(StepLine(plan, 0).rfind("step 0 CabinProbe ", 0), 0u) << plan;
    EXPECT_EQ(db.Run(probe), baseline);
    EXPECT_EQ(db.Run("DROP CABIN ON b(sym)").rfind("ERR plan 'p' names this cabin", 0), 0u);
    ASSERT_FALSE(Refused(db.Run("ALTER PLAN p REPLACE VARIANT v ELSE ORDER (b) ACCESS b CABIN")));
    EXPECT_FALSE(Refused(db.Run("DROP CABIN ON b(sym)")));
    EXPECT_NE(db.Run("ANALYZE " + probe).find("plan_declined=1"), std::string::npos);
    EXPECT_EQ(db.Run(probe), baseline);
}

TEST(CabinOptimizerExecTest, ADeclaredCabinIsNeverMarkedAsManaged) {
    Instance db;
    LoadBtree(db);
    ASSERT_EQ(db.Run("CREATE CABIN ON b(sym)").substr(0, 7), "CREATED");
    const std::string analyzed = db.Run("ANALYZE SELECT * FROM b WHERE sym = 'aaa'");
    ASSERT_NE(analyzed.find(" cabin="), std::string::npos) << analyzed;
    EXPECT_EQ(analyzed.find("cabin_optimizer=true"), std::string::npos)
        << "a user-declared Cabin wore the optimizer's tag: " << analyzed;
}

// AQ-R7: a filter scan's candidate is the lowest non-tuple-key column of an
// **equality in its residual**, never a function's argument. `ts` is the
// lower column and is filtered too - as `DATE(ts)`'s argument - so the
// filtered-column mask the pick read before AQ named it, and the controller
// would price a column Cabin on `ts` that no statement of this shape probes.
TEST(CabinOptimizerExecTest, AFunctionsArgumentIsNeverTheCandidate) {
    Instance db;
    ASSERT_EQ(db.Run("CREATE TABLE f (id int64, ts timestamp, v int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(db.Run("INSERT INTO f VALUES ('2026-10-01 00:00:00', 3)").substr(0, 8), "INSERTED");
    const std::string sql = "SELECT * FROM f WHERE DATE(ts) = '2026-10-01' AND v = 3";
    ASSERT_NE(db.Run("ANALYZE " + sql).find("FilterScan"), std::string::npos);
    db.Run(sql);

    const auto oid = db.catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "f");
    ASSERT_TRUE(oid.ok());
    bool seen = false;
    for (const stats::SnapshotFingerprint& fp : db.signals().Snapshot().fingerprints) {
        if (fp.candidate.rel_oid != oid.value()) continue;
        seen = true;
        EXPECT_EQ(fp.candidate.col_pos, 2u) << "the candidate is v, not DATE's argument ts";
    }
    EXPECT_TRUE(seen) << "the shape arrived with no candidate";

    // A function conjunct alone names no column at all.
    const std::string only = "SELECT * FROM f WHERE DATE(ts) = '2026-10-02'";
    db.Run(only);
    for (const stats::SnapshotFingerprint& fp : db.signals().Snapshot().fingerprints) {
        if (fp.candidate.rel_oid == oid.value()) EXPECT_NE(fp.candidate.col_pos, 1u);
    }
}

}  // namespace
}  // namespace kds::server
