#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/admin_plans.hpp"
#include "kds/exec/captured_plans.hpp"
#include "kds/exec/plan_catalog.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/role.hpp"
#include "kds/stats/plan_stats.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"

// **The `plan` capability** (FR, instructions/v3.6.0/workorder-fr-agent-role.md;
// docs/spec/protocol.md §10): a grant beside the rank that admits the plan
// statements and nothing else. These cells are the order's §6 list - one
// row per statement class, both sides of the capability - at the dispatcher,
// the one place a statement's class is judged.

namespace kds::server {
namespace {

Grant PlanGrant(Role role) { return Grant{role, static_cast<std::uint8_t>(Capability::kPlan)}; }

TEST(GrantTest, TheRoleColumnIsARankAndOptionallyThePlanCapability) {
    for (const char* rank : {"readonly", "readwrite", "admin"}) {
        auto grant = ParseGrant(rank);
        ASSERT_TRUE(grant.ok()) << rank;
        EXPECT_FALSE(grant.value().Holds(Capability::kPlan)) << rank;
        EXPECT_EQ(GrantName(grant.value()), rank);
    }
    for (const char* text : {"readonly+plan", "readwrite+plan"}) {
        auto grant = ParseGrant(text);
        ASSERT_TRUE(grant.ok()) << text;
        EXPECT_TRUE(grant.value().Holds(Capability::kPlan)) << text;
        EXPECT_EQ(GrantName(grant.value()), text) << "the column does not read back as written";
    }
    EXPECT_EQ(ParseGrant("readonly+plan").value().role, Role::kReadOnly);
    EXPECT_EQ(ParseGrant("readwrite+plan").value().role, Role::kReadWrite);

    // Exact spellings only, and nothing that would enforce nothing.
    for (const char* text : {"admin+plan", "readonly+", "readonly+Plan", "readonly+plan+plan",
                             "readonly+tuner", "+plan", "plan", "readonly +plan", "Readonly+plan",
                             "readonly+plan "}) {
        EXPECT_EQ(ParseGrant(text).status().code(), StatusCode::kInvalidArgument) << text;
    }
    EXPECT_NE(ParseGrant("admin+plan").status().message().find("admin+plan"), std::string::npos);
}

TEST(GrantTest, AdmitsIsTheRanksComparisonOrTheCapabilitysBit) {
    const Requirement plan{Role::kAdmin, Capability::kPlan};
    const Requirement admin_only{Role::kAdmin};
    const Requirement write{Role::kReadWrite};
    EXPECT_TRUE(Admits(PlanGrant(Role::kReadOnly), plan));
    EXPECT_FALSE(Admits(Grant{Role::kReadOnly, 0}, plan));
    EXPECT_FALSE(Admits(Grant{Role::kReadWrite, 0}, plan));
    EXPECT_TRUE(Admits(Grant{Role::kAdmin, 0}, plan));
    // A capability admits nothing no requirement names it for.
    EXPECT_FALSE(Admits(PlanGrant(Role::kReadOnly), admin_only));
    EXPECT_FALSE(Admits(PlanGrant(Role::kReadWrite), admin_only));
    EXPECT_FALSE(Admits(PlanGrant(Role::kReadOnly), write));
    EXPECT_TRUE(Admits(PlanGrant(Role::kReadWrite), write));
}

class PlanCapabilityTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/true, /*cabins=*/nullptr, &*mgr_);
        dispatcher_->set_plan_stats(&stats_);
        dispatcher_->set_join_order(exec::JoinOrder::kFixed);
        Ok("CREATE TABLE models (id int64, name int64) BTREE");
        Ok("CREATE TABLE results (id int64, model_id int64, pnl int64) BTREE");
        for (int m = 1; m <= 8; ++m) Ok("INSERT INTO models VALUES (" + std::to_string(m) + ")");
        for (int r = 0; r < 64; ++r) {
            Ok("INSERT INTO results VALUES (" + std::to_string(r + 1) + ", " +
               std::to_string(1 + r % 8) + ", " + std::to_string(r) + ")");
        }
        reader_.set_grant(Grant{Role::kReadOnly, 0});
        writer_.set_grant(Grant{Role::kReadWrite, 0});
        reader_plan_.set_grant(PlanGrant(Role::kReadOnly));
        reader_plan_.set_user("agent");
        writer_plan_.set_grant(PlanGrant(Role::kReadWrite));
        writer_plan_.set_user("tuner");
    }
    void TearDown() override { dispatcher_->set_plan_stats(nullptr); }

    std::string Run(const std::string& sql, Session& session) {
        return dispatcher_->Dispatch(sql, &session).response;
    }
    void Ok(const std::string& sql) {
        const std::string out = Run(sql, admin_);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }
    static bool Denied(const std::string& reply) { return reply.rfind("ERR permission: ", 0) == 0; }
    void OkAs(const std::string& sql, Session& session) {
        const std::string out = Run(sql, session);
        ASSERT_NE(out.rfind("ERR", 0), 0u) << sql << " -> " << out;
    }
    StatusCode CodeAs(const std::string& sql, Session& session) {
        const DispatchOutcome out = dispatcher_->Dispatch(sql, &session);
        EXPECT_EQ(out.response.rfind("ERR", 0), 0u) << sql << " -> " << out.response;
        return out.status.code();
    }
    // The plan `ANALYZE` says the join runs under, or "" for none.
    std::string Serving() {
        const std::string out = Run(std::string("ANALYZE ") + kJoin, reader_);
        const std::size_t at = out.find(" plan=");
        if (at == std::string::npos) return "";
        return out.substr(at + 6, out.find('/', at) - at - 6);
    }
    std::string Create(const std::string& name, const char* variant) {
        return "CREATE PLAN " + name + " FOR " + kJoin + variant;
    }
    // A join of another shape per comparison: a shape is its text less its
    // literals.
    static std::string Shape(const char* op) {
        return std::string("SELECT results.pnl, models.name FROM results JOIN models ON "
                           "results.model_id = models.id WHERE results.pnl ") +
               op + " 5";
    }
    std::string CreateFor(const std::string& name, const char* op) {
        return "CREATE PLAN " + name + " FOR " + Shape(op) + kModelsFirst;
    }
    catalog::Oid OidOf(const std::string& name) {
        auto oid = boot_->catalog.ResolveRelation("", name, catalog::kNamespacePublic, 0, nullptr);
        EXPECT_TRUE(oid.ok()) << name;
        return oid.ok() ? oid.value() : 0;
    }
    std::vector<exec::PlanRow> PlanRows() {
        auto rows = exec::ListPlans(boot_->catalog, store_);
        EXPECT_TRUE(rows.ok()) << rows.status().message();
        return rows.ok() ? rows.value() : std::vector<exec::PlanRow>{};
    }

    static constexpr const char* kJoin =
        "SELECT results.pnl, models.name FROM results JOIN models ON results.model_id = "
        "models.id WHERE results.pnl > 5";
    static constexpr const char* kModelsFirst = " VARIANT models_first ELSE ORDER (models, results)";
    static constexpr const char* kAsWritten = " VARIANT as_written ELSE ORDER (results, models)";

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    stats::PlanStats stats_{1};
    std::optional<CommandDispatcher> dispatcher_;
    Session admin_;  // default kAdmin: the auth-off session
    Session reader_;
    Session writer_;
    Session reader_plan_;
    Session writer_plan_;
};

// The capability's own statements: admitted with it at either rank, refused
// without it below admin. "Admitted" is "not refused for permission" - a
// statement may still be refused for what it says.
TEST_F(PlanCapabilityTest, ThePlanStatementsAreAdmittedWithTheCapabilityAndRefusedWithoutIt) {
    const std::string create = std::string("CREATE PLAN p FOR ") + kJoin + kModelsFirst;
    const std::vector<std::string> statements = {
        std::string("ADVISE PLAN FOR ") + kJoin,
        create,
        "ALTER PLAN p DISABLE",
        "ALTER PLAN p ENABLE",
        "ALTER PLAN p REPLACE VARIANT models_first ELSE ORDER (results, models)",
        "DROP PLAN p",
    };
    for (Session* without : {&reader_, &writer_}) {
        for (const std::string& sql : statements) {
            const std::string reply = Run(sql, *without);
            EXPECT_TRUE(Denied(reply)) << sql << " -> " << reply;
        }
    }
    EXPECT_TRUE(PlanRows().empty()) << "a refused CREATE PLAN wrote a row";

    for (Session* with : {&reader_plan_, &writer_plan_, &admin_}) {
        for (const std::string& sql : statements) {
            const std::string reply = Run(sql, *with);
            EXPECT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
        }
        EXPECT_TRUE(PlanRows().empty()) << "the DROP PLAN left the row";
    }

    // Lower case and a second word that is not PLAN are read as the routing
    // reads them.
    EXPECT_FALSE(Denied(Run("advise plan for " + std::string(kJoin), reader_plan_)));
    EXPECT_TRUE(Denied(Run("DROP PLANS OF someone", reader_plan_)));
    EXPECT_TRUE(Denied(Run("CREATE PLANS p", reader_plan_)));
    EXPECT_TRUE(Denied(Run("ADVISE TABLE t", reader_plan_)));
}

// Every other class asks its rank alone: the capability moves none of them.
// One statement a class of `RequiredRole`'s table and of the handlers that
// judge below it (the order's §9.1).
TEST_F(PlanCapabilityTest, TheCapabilityAdmitsNoOtherStatementClass) {
    const std::vector<std::string> admin_only = {
        "CREATE TABLE u (id int64)",
        "DROP TABLE models",
        "ALTER TABLE models RENAME TO m2",
        "ALTER TABLE models ADD COLUMN extra int64 NULL",
        "PURGE INDEX nothing",
        "CREATE INDEX i ON results (pnl)",
        "DROP INDEX i",
        "REINDEX INDEX i",
        "CREATE VIEW v AS SELECT id FROM models",
        "DROP VIEW v",
        "CREATE NAMESPACE n",
        "DROP NAMESPACE n",
        "CREATE ASSERTION a ON results SUM(pnl) >= 0",
        "DROP ASSERTION a",
        "CREATE TRANSITION tr ON results(pnl) ON INSERT (0)",
        "DROP TRANSITION tr",
        "CREATE TEMPLATE tp (a int64) AS SELECT id FROM models WHERE id = $a; END",
        "DROP TEMPLATE tp",
        "ALTER TEMPLATE tp REPLAN",
        "CREATE EXTENSION bucket",
        "DROP EXTENSION bucket",
        "CREATE CABIN ON results (model_id)",
        "DROP CABIN ON results (model_id)",
        std::string("WAYSTONE ON ") + kJoin,
        std::string("WAYSTONE OFF ") + kJoin,
        "GATHER STATISTICS FOR models",
        "PUBLISH STATISTICS FOR models",
        "RESTORE STATISTICS FOR models",
        "DELETE STATISTICS FOR models",
        "LOCK STATISTICS FOR models",
        "SET JOIN_ORDER planned",
        "SET CABIN_OPTIMIZER ON",
        "SET MAX_CONNECTIONS 4",
        "SET ASH ON",
        "UNLOCK STATISTICS FOR models",
        "DISCARD PENDING STATISTICS FOR models",
        "EXPORT STATISTICS FOR models",
        "IMPORT STATISTICS FOR models",
        "ALTER PLANS p ENABLE",
        "ADVISE PLANS FOR SELECT 1",
        "BACKUP STOP",
        "SET PRIORITY transactional",
        "BACKUP START",
        "SYNC",
        "STOP",
        "FROBNICATE",
    };
    for (Session* s : {&reader_, &writer_, &reader_plan_, &writer_plan_}) {
        for (const std::string& sql : admin_only) {
            const std::string reply = Run(sql, *s);
            EXPECT_TRUE(Denied(reply)) << GrantName(s->grant()) << ": " << sql << " -> " << reply;
        }
    }

    const std::vector<std::string> writes = {
        "INSERT INTO models VALUES (900)",
        "UPDATE models SET name = 1 WHERE id = 1",
        "DELETE FROM models WHERE id = 8",
        "ANALYZE UPDATE models SET name = 1 WHERE id = 1",
        "ANALYZE DELETE FROM models WHERE id = 8",
        "BEGIN READ WRITE",
    };
    for (Session* s : {&reader_, &reader_plan_}) {
        for (const std::string& sql : writes) {
            const std::string reply = Run(sql, *s);
            EXPECT_TRUE(Denied(reply)) << GrantName(s->grant()) << ": " << sql << " -> " << reply;
        }
    }
    EXPECT_FALSE(Denied(Run("INSERT INTO models VALUES (900)", writer_plan_)));

    // The readonly floor is the floor with the capability too.
    for (Session* s : {&reader_, &reader_plan_}) {
        EXPECT_EQ(Run("PING", *s), "PONG");
        EXPECT_FALSE(Denied(Run("SELECT * FROM models", *s)));
        EXPECT_FALSE(Denied(Run(std::string("ANALYZE ") + kJoin, *s)));
        EXPECT_FALSE(Denied(Run("SELECT name FROM sys.plans", *s)));
        EXPECT_FALSE(Denied(Run("SHOW PLANS", *s)));
        EXPECT_FALSE(Denied(Run("DESCRIBE plans", *s)));
    }
}

// A holder's plan bounds its index step as an administrator's does
// (PLAN-AG-001): the bound is a cost, and the capability writes those.
TEST_F(PlanCapabilityTest, AHoldersPlanMayCarryACap) {
    Ok("CREATE INDEX results_model_cap ON results (model_id)");
    const std::string q = "SELECT pnl FROM results WHERE model_id = 3";
    const std::string made = Run("CREATE PLAN hc FOR " + q + " VARIANT v ELSE ORDER (results) "
                                 "ACCESS results INDEX results_model_cap CAP 1", reader_plan_);
    EXPECT_EQ(made.rfind("CREATED PLAN", 0), 0u) << made;
    const std::string plan = Run("ANALYZE " + q, reader_);
    EXPECT_NE(plan.find("plan=hc/v"), std::string::npos) << plan;
    EXPECT_NE(plan.find("cap_declined=1"), std::string::npos) << plan;
    // And enters an index without its first column.
    Ok("CREATE INDEX results_both ON results (model_id, pnl)");
    const std::string by_pnl = "SELECT id FROM results WHERE pnl = 3";
    const std::string skips = Run("CREATE PLAN hs FOR " + by_pnl + " VARIANT v ELSE ORDER (results) "
                                  "ACCESS results INDEX results_both (SKIP)", reader_plan_);
    EXPECT_EQ(skips.rfind("CREATED PLAN", 0), 0u) << skips;
    const std::string run = Run("ANALYZE " + by_pnl, reader_);
    EXPECT_NE(run.find("plan=hs/v"), std::string::npos) << run;
    EXPECT_NE(run.find("skip_values="), std::string::npos) << run;
}

// A locking read is judged after its parse, inside a transaction a
// `readonly` session cannot open read-write: the capability changes neither.
TEST_F(PlanCapabilityTest, ALockingReadStillNeedsReadwrite) {
    EXPECT_FALSE(Denied(Run("BEGIN", reader_plan_)));
    EXPECT_TRUE(Denied(Run("SELECT * FROM models WHERE id = 1 FOR UPDATE", reader_plan_)));
    EXPECT_FALSE(Denied(Run("ROLLBACK", reader_plan_)));
}

// A template whose body writes is still `readwrite`'s to call (FQ-Q6): the
// call's rank is its body's, and the capability is no rank.
TEST_F(PlanCapabilityTest, ACallOfAWritingTemplateStillNeedsReadwrite) {
    Ok("CREATE TEMPLATE bump (k int64) AS UPDATE models SET name = 7 WHERE id = $k; END");
    EXPECT_TRUE(Denied(Run("CALL bump(1)", reader_plan_)));
    EXPECT_FALSE(Denied(Run("CALL bump(1)", writer_plan_)));
}

// A plan for a write is a plan: making one runs no write, so a `readonly`
// holder may make it and no row moves.
TEST_F(PlanCapabilityTest, APlanForAWriteIsMadeWithoutRunningTheWrite) {
    const std::string before = Run("SELECT * FROM models", admin_);
    const std::string made = Run(
        "CREATE PLAN w FOR UPDATE models SET name = 9 WHERE id = 1 VARIANT v ELSE ORDER (models) "
        "ACCESS models TUPLE_KEY",
        reader_plan_);
    EXPECT_NE(made.rfind("ERR", 0), 0u) << made;
    EXPECT_EQ(Run("SELECT * FROM models", admin_), before) << "CREATE PLAN ran the write";
}

// Inside a transaction - a `readonly` session's is READ ONLY - the plan DDL
// is refused as it is for every role, for what it is, and writes nothing.
TEST_F(PlanCapabilityTest, PlanDdlInsideATransactionIsRefusedAndWritesNothing) {
    ASSERT_FALSE(Denied(Run("BEGIN", reader_plan_)));
    const DispatchOutcome out = dispatcher_->Dispatch(
        std::string("CREATE PLAN p FOR ") + kJoin + kModelsFirst, &reader_plan_);
    EXPECT_EQ(out.response.rfind("ERR", 0), 0u) << out.response;
    EXPECT_FALSE(Denied(out.response)) << out.response;
    Run("ROLLBACK", reader_plan_);
    EXPECT_TRUE(PlanRows().empty());
}

// The refusal names the statement by both words and both ways in, and what
// the connection holds as the users file writes it.
TEST_F(PlanCapabilityTest, ARefusalNamesTheCapabilityAndWhatTheConnectionHolds) {
    EXPECT_EQ(Run("DROP PLAN p", reader_),
              "ERR permission: DROP PLAN needs admin or the plan capability; this connection is "
              "readonly");
    EXPECT_EQ(Run("advise plan for select 1", writer_),
              "ERR permission: advise plan needs admin or the plan capability; this connection is "
              "readwrite");
    // The handlers that judge below the table name the connection the same way.
    EXPECT_NE(Run("SET PRIORITY transactional", reader_plan_)
                  .find("this connection is readonly+plan"),
              std::string::npos);
    EXPECT_NE(Run("BEGIN READ WRITE", reader_plan_).find("this connection is readonly+plan"),
              std::string::npos);
    EXPECT_EQ(Run("DROP TABLE models", reader_plan_),
              "ERR permission: DROP needs admin; this connection is readonly+plan");
}

// The lever works end to end from a session that can write no row: its plan
// is served to every caller, changes no row, and its inverse removes it.
TEST_F(PlanCapabilityTest, AReadonlyHolderAdoptsAPlanForEveryCallerAndTakesItBack) {
    const std::string before = Run(kJoin, admin_);
    ASSERT_NE(before.rfind("ERR", 0), 0u) << before;
    const std::string made =
        Run(std::string("CREATE PLAN adopted FOR ") + kJoin + kModelsFirst, reader_plan_);
    ASSERT_NE(made.rfind("ERR", 0), 0u) << made;
    ASSERT_EQ(PlanRows().size(), 1u);
    EXPECT_NE(Run(std::string("ANALYZE ") + kJoin, reader_).find("adopted"), std::string::npos)
        << "another caller's compile did not take the holder's plan";
    EXPECT_EQ(Run(kJoin, reader_).size(), before.size()) << "the plan changed the rows";
    const std::string dropped = Run("DROP PLAN adopted", reader_plan_);
    ASSERT_NE(dropped.rfind("ERR", 0), 0u) << dropped;
    EXPECT_TRUE(PlanRows().empty());
}

// ---- FR-S2: ownership and the third origin --------------------------------

// A plan carries who made it and whose it is, in its row and in `sys.plans`.
TEST_F(PlanCapabilityTest, APlanCarriesItsOriginAndItsCreator) {
    OkAs(Create("mine", kModelsFirst), reader_plan_);
    auto rows = PlanRows();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_TRUE(rows[0].holder);
    EXPECT_EQ(rows[0].creator, "agent");
    EXPECT_NE(Run("SELECT name, origin, creator FROM sys.plans", admin_).find("mine,holder,agent"),
              std::string::npos);
    // An ALTER writes the row again: the owner goes with it.
    OkAs("ALTER PLAN mine DISABLE", reader_plan_);
    rows = PlanRows();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_TRUE(rows[0].holder);
    EXPECT_EQ(rows[0].creator, "agent");
    OkAs("DROP PLAN mine", reader_plan_);

    // An administrator's: `admin`, its creator the session's name or NULL.
    Session named_admin;
    named_admin.set_user("root");
    OkAs(Create("theirs", kModelsFirst), named_admin);
    rows = PlanRows();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_FALSE(rows[0].holder);
    EXPECT_EQ(rows[0].creator, "root");
    EXPECT_NE(Run("SELECT name, origin, creator FROM sys.plans", admin_).find("theirs,admin,root"),
              std::string::npos);
    OkAs("DROP PLAN theirs", admin_);
    OkAs(Create("anon", kModelsFirst), admin_);
    EXPECT_TRUE(PlanRows()[0].creator.empty());
    EXPECT_NE(Run("SELECT name, origin, creator FROM sys.plans", admin_).find("anon,admin,NULL"),
              std::string::npos);
}

// The row's text keeps the owner across a decode, and a row written before
// the field reads as an administrator's with no creator.
TEST_F(PlanCapabilityTest, TheRowsTextKeepsTheCreatorAndAnOlderRowReadsWithoutOne) {
    OkAs(Create("mine", kModelsFirst), reader_plan_);
    exec::PlanRow row = PlanRows()[0];
    const std::string text = exec::EncodeAdminPlanText(row, 7);
    EXPECT_NE(text.find(" by=agent\n"), std::string::npos) << text;
    exec::PlanRow back;
    ASSERT_TRUE(exec::DecodeAdminPlanText(text, back).ok());
    EXPECT_EQ(back.creator, "agent");

    row.creator.clear();
    const std::string older = exec::EncodeAdminPlanText(row, 7);
    EXPECT_EQ(older.find(" by="), std::string::npos) << older;
    exec::PlanRow old_row;
    ASSERT_TRUE(exec::DecodeAdminPlanText(older, old_row).ok());
    EXPECT_TRUE(old_row.creator.empty());
    // A field after `by` is not this format.
    std::string bad = text;
    bad.insert(bad.find('\n'), " extra=1");
    EXPECT_EQ(exec::DecodeAdminPlanText(bad, back).code(), StatusCode::kCorruption);
}

// FR-R3, one cell a plan DDL verb: a holder changes only the plan it made -
// not another holder's, not an administrator's, not a captured one - and an
// administrator changes any.
TEST_F(PlanCapabilityTest, AHolderAltersAndDropsOnlyThePlanItMade) {
    OkAs(Create("agents", kModelsFirst), reader_plan_);
    const std::vector<std::string> verbs = {
        "ALTER PLAN agents DISABLE",
        "ALTER PLAN agents ENABLE",
        "ALTER PLAN agents REPLACE VARIANT models_first ELSE ORDER (results, models)",
        "DROP PLAN agents",
    };
    const exec::PlanRow before = PlanRows()[0];
    for (const std::string& sql : verbs) {
        const std::string reply = Run(sql, writer_plan_);
        EXPECT_TRUE(Denied(reply)) << sql << " -> " << reply;
        EXPECT_NE(reply.find("needs admin or the plan's creator"), std::string::npos) << reply;
    }
    ASSERT_EQ(PlanRows().size(), 1u);
    EXPECT_EQ(PlanRows()[0].id, before.id) << "a refused verb wrote the row again";
    EXPECT_TRUE(PlanRows()[0].enabled);
    EXPECT_EQ(Serving(), "agents");

    // The same name under another session is not the same user.
    Session impostor;
    impostor.set_grant(PlanGrant(Role::kReadOnly));
    impostor.set_user("Agent");
    EXPECT_TRUE(Denied(Run("DROP PLAN agents", impostor)));

    // The owner, each verb; then an administrator, each verb.
    for (const std::string& sql : verbs) OkAs(sql, reader_plan_);
    EXPECT_TRUE(PlanRows().empty());
    OkAs(Create("agents", kModelsFirst), reader_plan_);
    for (const std::string& sql : verbs) OkAs(sql, admin_);
    EXPECT_TRUE(PlanRows().empty());

    // An administrator's plan is no holder's to change.
    OkAs(Create("admins", kModelsFirst), admin_);
    for (const char* sql : {"ALTER PLAN admins DISABLE", "ALTER PLAN admins ENABLE",
                            "ALTER PLAN admins REPLACE VARIANT models_first ELSE ORDER (results, "
                            "models)",
                            "DROP PLAN admins"}) {
        for (Session* s : {&reader_plan_, &writer_plan_}) {
            const std::string reply = Run(sql, *s);
            EXPECT_TRUE(Denied(reply)) << sql << " -> " << reply;
        }
    }
    EXPECT_EQ(Serving(), "admins");
    // A name that is no plan's is NotFound to a holder as to anyone.
    EXPECT_EQ(CodeAs("DROP PLAN nothing", reader_plan_), StatusCode::kNotFound);
    EXPECT_EQ(CodeAs("ALTER PLAN nothing DISABLE", reader_plan_), StatusCode::kNotFound);
}

// A captured plan is the engine's: re-arming its capture is an
// administrator's act.
TEST_F(PlanCapabilityTest, AHolderDropsNoCapturedPlan) {
    stats_.PublishForTest(
        {{OidOf("models"), stats::BandOf(8)}, {OidOf("results"), stats::BandOf(2872)}}, {});
    ASSERT_NE(Run(kJoin, admin_).rfind("ERR", 0), 0u);
    ASSERT_TRUE(exec::PersistCapturedPlans(boot_->catalog, store_, nullptr,
                                           dispatcher_->captured_plans(), 1)
                    .ok());
    const auto rows = PlanRows();
    ASSERT_EQ(rows.size(), 1u);
    ASSERT_TRUE(rows[0].captured);
    const std::string reply = Run("DROP PLAN " + rows[0].name, reader_plan_);
    EXPECT_TRUE(Denied(reply)) << reply;
    EXPECT_EQ(PlanRows().size(), 1u);
    OkAs("DROP PLAN " + rows[0].name, admin_);
    EXPECT_TRUE(PlanRows().empty());
}

// FR-Q2 (a), FR-R4: one plan of each origin a shape; the administrator's
// stands over the holder's, enabled or not, and the holder's serves again
// once the administrator's is gone.
TEST_F(PlanCapabilityTest, AnAdministratorsPlanStandsOverAHoldersForTheShape) {
    const std::string rows_before = Run(kJoin, admin_);
    OkAs(Create("agents", kModelsFirst), reader_plan_);
    EXPECT_EQ(Serving(), "agents");
    // A second holder's plan for the shape, the owner's own included.
    EXPECT_EQ(CodeAs(Create("tuners", kAsWritten), writer_plan_), StatusCode::kAlreadyExists);
    EXPECT_EQ(CodeAs(Create("again", kAsWritten), reader_plan_), StatusCode::kAlreadyExists);

    // The administrator's is made over it and is what runs.
    OkAs(Create("admins", kAsWritten), admin_);
    ASSERT_EQ(PlanRows().size(), 2u);
    EXPECT_EQ(Serving(), "admins");
    EXPECT_EQ(dispatcher_->admin_plans().plans(), 2u);
    EXPECT_EQ(dispatcher_->admin_plans().holder_plans(), 1u);
    // Disabled, it still stands over the holder's: the shape runs no plan.
    OkAs("ALTER PLAN admins DISABLE", admin_);
    EXPECT_EQ(Serving(), "");
    // The holder's own plan is still its to change, and changing it serves
    // nothing while the administrator's stands.
    OkAs("ALTER PLAN agents DISABLE", reader_plan_);
    OkAs("ALTER PLAN agents ENABLE", reader_plan_);
    EXPECT_EQ(Serving(), "");
    OkAs("DROP PLAN admins", admin_);
    EXPECT_EQ(Serving(), "agents");
    EXPECT_EQ(Run(kJoin, admin_).size(), rows_before.size());

    // With an administrator's plan on the shape, a holder's CREATE is
    // refused naming it.
    OkAs("DROP PLAN agents", reader_plan_);
    OkAs(Create("admins", kAsWritten), admin_);
    const DispatchOutcome refused =
        dispatcher_->Dispatch(Create("agents", kModelsFirst), &reader_plan_);
    EXPECT_EQ(refused.status.code(), StatusCode::kAlreadyExists) << refused.response;
    EXPECT_NE(refused.response.find("an administrator's plan 'admins'"), std::string::npos)
        << refused.response;
    EXPECT_EQ(PlanRows().size(), 1u);
}

// FR-R5's first half: a holder's plan holds no administrator's DDL. An
// enabled administrator's plan RESTRICTs its relation's drop and a pinned
// index's; a holder's RESTRICTs neither, and its pin over a dropped index
// is declined, never forced.
TEST_F(PlanCapabilityTest, AHoldersPlanRestrictsNoDrop) {
    Ok("CREATE INDEX results_model ON results (model_id)");
    const std::string rows_before = Run(kJoin, admin_);
    OkAs(Create("agents", kModelsFirst) + " ACCESS results INDEX results_model", reader_plan_);
    EXPECT_EQ(Serving(), "agents");
    OkAs("DROP INDEX results_model", admin_);
    const std::string plan = Run(std::string("ANALYZE ") + kJoin, reader_);
    EXPECT_NE(plan.find("plan=agents/models_first plan_declined=1"), std::string::npos) << plan;
    EXPECT_EQ(Run(kJoin, admin_).size(), rows_before.size());
    const std::string dropped = Run("DROP TABLE results", admin_);
    EXPECT_EQ(dropped.rfind("DROPPED", 0), 0u) << dropped;
    // The holder's row stays, invalid, the holder's or an administrator's to drop.
    EXPECT_NE(Run("SELECT name, origin, state FROM sys.plans", admin_).find("agents,holder,invalid"),
              std::string::npos);
    OkAs("DROP PLAN agents", reader_plan_);
}

// A mount installs each row under its origin: the holder's beneath the
// administrator's, as the DDL left them.
TEST_F(PlanCapabilityTest, AMountInstallsEachPlanUnderItsOrigin) {
    OkAs(Create("agents", kModelsFirst), reader_plan_);
    OkAs(Create("admins", kAsWritten), admin_);
    exec::CapturedPlans captured;
    exec::AdminPlans loaded;
    auto unreadable = exec::LoadPlans(boot_->catalog, store_, nullptr, captured, loaded);
    ASSERT_TRUE(unreadable.ok()) << unreadable.status().message();
    EXPECT_EQ(unreadable.value(), 0u);
    const exec::CapturedKey key = PlanRows()[0].key;
    EXPECT_EQ(loaded.Holder(key, exec::PlanOrigin::kHolder), std::optional<std::string>("agents"));
    EXPECT_EQ(loaded.Holder(key, exec::PlanOrigin::kAdmin), std::optional<std::string>("admins"));
    ASSERT_NE(loaded.Find(key), nullptr);
    EXPECT_EQ(loaded.Find(key)->name, "admins");
    EXPECT_EQ(loaded.plans(), 2u);
    EXPECT_EQ(loaded.holder_plans(), 1u);
    EXPECT_TRUE(loaded.Erase(key, exec::PlanOrigin::kAdmin));
    ASSERT_NE(loaded.Find(key), nullptr);
    EXPECT_EQ(loaded.Find(key)->name, "agents");
    EXPECT_EQ(loaded.Find(key)->origin, exec::PlanOrigin::kHolder);
}

// Ownership is all that bounds a holder's plan, so one with no user to own
// it is not made. (No gate produces such a session; this is the dispatcher's
// own line.)
TEST_F(PlanCapabilityTest, AHolderWithNoUserMakesNoPlan) {
    Session nameless;
    nameless.set_grant(PlanGrant(Role::kReadOnly));
    EXPECT_EQ(CodeAs(Create("orphan", kModelsFirst), nameless), StatusCode::kUnsupported);
    EXPECT_TRUE(PlanRows().empty());
    // And a plan with no creator - an administrator's - is no nameless
    // holder's either.
    OkAs(Create("anon", kModelsFirst), admin_);
    EXPECT_TRUE(Denied(Run("DROP PLAN anon", nameless)));
}

// The review's finding: the drop's second walk reads the rows, where a
// holder's row sat beside the administrator's. An enabled holder's plan on
// the relation neither holds the drop nor is the plan the refusal names.
TEST_F(PlanCapabilityTest, ADropIsHeldByTheAdministratorsPlanAloneAndNamesIt) {
    const std::string other =
        "SELECT results.pnl FROM results JOIN models ON results.model_id = models.id WHERE "
        "results.pnl < 5";
    // The holder's first, so its row is the older and is met first.
    OkAs("CREATE PLAN agents FOR " + other + kModelsFirst, reader_plan_);
    OkAs(Create("admins", kModelsFirst), admin_);
    const std::string refused = Run("DROP TABLE results", admin_);
    EXPECT_EQ(refused.rfind("ERR plan 'admins' names this relation", 0), 0u) << refused;
    OkAs("ALTER PLAN admins DISABLE", admin_);
    ASSERT_TRUE(PlanRows()[0].enabled) << "the holder's plan is not the enabled one";
    const std::string dropped = Run("DROP TABLE results", admin_);
    EXPECT_EQ(dropped.rfind("DROPPED", 0), 0u) << dropped;
}

// What binds a holder is the administrator's own plan for the shape and the
// grant, not an ALTER of the holder's row: that row stays the holder's, and
// its owner may enable it again (`parser-v2.md` I12, FR-Q9 (c)).
TEST_F(PlanCapabilityTest, AnAdministratorsAlterLeavesAHoldersPlanItsOwners) {
    OkAs(Create("agents", kModelsFirst), reader_plan_);
    OkAs("ALTER PLAN agents DISABLE", admin_);
    ASSERT_EQ(PlanRows().size(), 1u);
    EXPECT_TRUE(PlanRows()[0].holder);
    EXPECT_EQ(PlanRows()[0].creator, "agent");
    EXPECT_EQ(Serving(), "");
    OkAs("ALTER PLAN agents ENABLE", reader_plan_);
    EXPECT_EQ(Serving(), "agents");
    // The administrator's plan for the shape is the word that stands.
    OkAs(Create("admins", kAsWritten) , admin_);
    OkAs("ALTER PLAN admins DISABLE", admin_);
    EXPECT_EQ(Serving(), "");
}

// Every path that makes a plan makes a holder's from a holder: `AS
// SEARCHED` is the second.
TEST_F(PlanCapabilityTest, ASearchedPlanFromAHolderIsAHolders) {
    stats_.PublishForTest(
        {{OidOf("models"), stats::BandOf(8)}, {OidOf("results"), stats::BandOf(2872)}}, {});
    OkAs(std::string("CREATE PLAN searched FOR ") + kJoin + " AS SEARCHED", reader_plan_);
    ASSERT_EQ(PlanRows().size(), 1u);
    EXPECT_TRUE(PlanRows()[0].holder);
    EXPECT_EQ(PlanRows()[0].creator, "agent");
    // The reports say whose: the advice's plan in force, and the count.
    const std::string advice = Run(std::string("ADVISE PLAN FOR ") + kJoin, reader_plan_);
    EXPECT_NE(advice.find("in_force=holder:searched/"), std::string::npos) << advice;
    EXPECT_NE(Run("SHOW META", admin_).find("holder_plans"), std::string::npos);
    EXPECT_EQ(dispatcher_->admin_plans().holder_plans(), 1u);
    EXPECT_TRUE(Denied(Run("DROP PLAN searched", writer_plan_)));
    OkAs("DROP PLAN searched", reader_plan_);
    EXPECT_EQ(dispatcher_->admin_plans().holder_plans(), 0u);
}

// ---- FR-S3: bounds and the lapse ------------------------------------------

// The window itself: a user's charges in the minute that began at its
// first, a new window a minute later, and one user's no other's.
TEST(HolderDdlWindowTest, AUserIsChargedItsRateAMinuteAndNoOtherUsers) {
    exec::AdminPlans table;
    table.set_holder_bounds(8, 3);
    const std::int64_t t0 = 1'000'000'000;
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0));
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0 + 1));
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0 + 59'999'999));
    EXPECT_FALSE(table.ChargeHolderDdl("agent", t0 + 59'999'999));
    EXPECT_TRUE(table.ChargeHolderDdl("tuner", t0 + 59'999'999));
    // A minute after the window's first charge a new one opens.
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0 + 60'000'000));
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0 + 60'000'001));
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0 + 60'000'002));
    EXPECT_FALSE(table.ChargeHolderDdl("agent", t0 + 119'000'000));
    // A clock that went back opens one too; it never locks a user out.
    EXPECT_TRUE(table.ChargeHolderDdl("agent", t0 - 5));
    // 0 admits nothing.
    table.set_holder_bounds(8, 0);
    EXPECT_FALSE(table.ChargeHolderDdl("fresh", t0));
}

// FR-R5: a holder's plan DDL past its rate is refused `ResourceExhausted`
// naming the setting - a refused attempt on another's plan is charged too,
// advice is not - and neither another holder nor an administrator is bound
// by it.
TEST_F(PlanCapabilityTest, AHoldersPlanDdlIsBoundedAMinute) {
    dispatcher_->admin_plans().set_holder_bounds(8, 4);
    ASSERT_TRUE(PlanRows().empty());
    OkAs(Create("admins_other", kModelsFirst), admin_);
    OkAs(CreateFor("agents", "<"), reader_plan_);                      // 1
    OkAs("ALTER PLAN agents DISABLE", reader_plan_);                   // 2
    EXPECT_TRUE(Denied(Run("DROP PLAN admins_other", reader_plan_)));  // 3: refused, charged
    for (int i = 0; i < 6; ++i) {
        EXPECT_NE(Run(std::string("ADVISE PLAN FOR ") + kJoin, reader_plan_).rfind("ERR", 0), 0u);
    }
    // A statement refused for what it says is issued all the same.
    EXPECT_EQ(CodeAs("DROP PLAN", reader_plan_), StatusCode::kInvalidArgument);  // 4
    const DispatchOutcome over = dispatcher_->Dispatch("DROP PLAN agents", &reader_plan_);
    EXPECT_EQ(over.status.code(), StatusCode::kResourceExhausted) << over.response;
    EXPECT_NE(over.response.find("plan_holder_ddl_per_minute is 4"), std::string::npos)
        << over.response;
    EXPECT_NE(over.response.find("'agent'"), std::string::npos) << over.response;
    EXPECT_EQ(CodeAs(CreateFor("more", "="), reader_plan_), StatusCode::kResourceExhausted);
    EXPECT_EQ(CodeAs("ALTER PLAN agents DISABLE", reader_plan_), StatusCode::kResourceExhausted);
    ASSERT_EQ(PlanRows().size(), 2u) << "a refused statement wrote";

    // Another holder has its own minute; an administrator has no bound.
    OkAs(CreateFor("tuners", ">="), writer_plan_);
    for (int i = 0; i < 6; ++i) {
        OkAs(i % 2 == 0 ? "ALTER PLAN admins_other DISABLE" : "ALTER PLAN admins_other ENABLE",
             admin_);
    }
    OkAs("DROP PLAN agents", admin_);
}

// FR-R5: the plans one holder owns are bounded - disabled ones counted,
// another user's and an administrator's not - and dropping one makes room.
TEST_F(PlanCapabilityTest, TheNumberOfPlansAHolderOwnsIsBounded) {
    dispatcher_->admin_plans().set_holder_bounds(2, 60);
    OkAs(CreateFor("a1", "<"), reader_plan_);
    OkAs(CreateFor("a2", "="), reader_plan_);
    OkAs("ALTER PLAN a2 DISABLE", reader_plan_);
    const DispatchOutcome over = dispatcher_->Dispatch(CreateFor("a3", ">="), &reader_plan_);
    EXPECT_EQ(over.status.code(), StatusCode::kResourceExhausted) << over.response;
    EXPECT_NE(over.response.find("plan_holder_max_plans is 2"), std::string::npos)
        << over.response;
    EXPECT_NE(over.response.find("owns 2 plans"), std::string::npos) << over.response;
    EXPECT_EQ(PlanRows().size(), 2u);
    OkAs(CreateFor("t1", ">="), writer_plan_);
    OkAs(CreateFor("r1", "<="), admin_);
    OkAs(CreateFor("r2", "!="), admin_);
    OkAs("DROP PLAN a2", reader_plan_);
    OkAs(CreateFor("a3", "="), reader_plan_);
    EXPECT_EQ(CodeAs(CreateFor("a4", "<="), reader_plan_), StatusCode::kAlreadyExists)
        << "an administrator's plan on the shape is asked before the count";

    // 0 admits no holder's plan.
    dispatcher_->admin_plans().set_holder_bounds(0, 60);
    Session fresh;
    fresh.set_grant(PlanGrant(Role::kReadOnly));
    fresh.set_user("fresh");
    EXPECT_EQ(CodeAs(CreateFor("f1", ">"), fresh), StatusCode::kResourceExhausted);
}

// FR-R5's lapse: an administrator ends every plan a holder owns in one
// statement - that holder's alone - and the shapes run as they did before
// the holder touched them.
TEST_F(PlanCapabilityTest, DropPlansOfLapsesEveryPlanOfOneHolder) {
    OkAs(Create("a1", kModelsFirst), reader_plan_);
    OkAs(CreateFor("a2", "<"), reader_plan_);
    OkAs("ALTER PLAN a2 DISABLE", reader_plan_);
    OkAs(CreateFor("t1", "="), writer_plan_);
    Session root;
    root.set_user("agent");  // an administrator who shares the name: its plan is no holder's
    OkAs(CreateFor("r1", ">="), root);
    EXPECT_EQ(Serving(), "a1");

    // Not a holder's statement, and not a transaction's.
    EXPECT_TRUE(Denied(Run("DROP PLANS OF tuner", reader_plan_)));
    EXPECT_TRUE(Denied(Run("DROP PLANS OF agent", reader_plan_)));
    ASSERT_NE(Run("BEGIN", admin_).rfind("ERR", 0), 0u);
    EXPECT_EQ(CodeAs("DROP PLANS OF agent", admin_), StatusCode::kNotImplemented);
    Run("ROLLBACK", admin_);
    // Its grammar, each refusal at its byte.
    for (const char* sql : {"DROP PLANS", "DROP PLANS agent", "DROP PLANS OF", "DROP PLANS OF a b",
                            "DROP PLANS OF 'agent'", "DROP PLANS OF \"agent\""}) {
        const DispatchOutcome out = dispatcher_->Dispatch(sql, &admin_);
        EXPECT_EQ(out.status.code(), StatusCode::kInvalidArgument) << sql << out.response;
        EXPECT_NE(out.response.find("(byte "), std::string::npos) << out.response;
    }
    ASSERT_EQ(PlanRows().size(), 4u);

    EXPECT_EQ(Run("DROP PLANS OF agent;", admin_), "DROPPED PLANS user=agent plans=2");
    const auto left = PlanRows();
    ASSERT_EQ(left.size(), 2u);
    for (const exec::PlanRow& row : left) EXPECT_TRUE(row.name == "t1" || row.name == "r1");
    EXPECT_EQ(Serving(), "");
    EXPECT_EQ(dispatcher_->admin_plans().holder_plans(), 1u);
    // Nothing owned is nothing dropped, and the holder may make plans again.
    EXPECT_EQ(Run("DROP PLANS OF agent", admin_), "DROPPED PLANS user=agent plans=0");
    EXPECT_EQ(Run("DROP PLANS OF nobody", admin_), "DROPPED PLANS user=nobody plans=0");
    OkAs(Create("a1", kModelsFirst), reader_plan_);
}

// ---- FR-S4: the record ----------------------------------------------------

// FR-R6: each lever statement a holder ran is a row - who, which lever, how
// it ended, and the statement up to its `FOR`, so no literal of the example
// is kept. An administrator's plan DDL and a holder's other statements are
// no rows.
TEST_F(PlanCapabilityTest, WhatAHolderDidIsReadableBySql) {
    // Five plan DDL statements a minute: advice is charged to no one.
    dispatcher_->admin_plans().set_holder_bounds(8, 5);
    OkAs(CreateFor("admins", "<"), admin_);                                 // no row
    OkAs(Create("mine", kModelsFirst), reader_plan_);                       // 1 ok
    EXPECT_NE(Run(std::string("ADVISE PLAN FOR ") + kJoin, reader_plan_).rfind("ERR", 0), 0u);  // 2
    OkAs("ALTER PLAN mine DISABLE", reader_plan_);                          // 3 ok
    EXPECT_TRUE(Denied(Run("DROP PLAN admins", reader_plan_)));             // 4 permission
    EXPECT_EQ(CodeAs("ALTER PLAN nothing ENABLE", reader_plan_), StatusCode::kNotFound);  // 5
    OkAs("DROP PLAN mine;", reader_plan_);                                  // 6 ok
    EXPECT_EQ(CodeAs("DROP PLAN mine", reader_plan_), StatusCode::kResourceExhausted);    // 7
    EXPECT_TRUE(Denied(Run("DROP TABLE models", reader_plan_)));            // no lever, no row
    EXPECT_NE(Run("SELECT * FROM models", reader_plan_).rfind("ERR", 0), 0u);
    OkAs(CreateFor("tuners", "="), writer_plan_);                           // 8, another user

    const std::vector<exec::LeverRecord> log = dispatcher_->admin_plans().LeverLog();
    ASSERT_EQ(log.size(), 8u);
    const std::vector<std::array<std::string, 4>> want = {
        {"agent", "CREATE PLAN", "ok", "CREATE PLAN mine"},
        {"agent", "ADVISE PLAN", "ok", "ADVISE PLAN"},
        {"agent", "ALTER PLAN", "ok", "ALTER PLAN mine DISABLE"},
        {"agent", "DROP PLAN", "permission", "DROP PLAN admins"},
        {"agent", "ALTER PLAN", "refused", "ALTER PLAN nothing ENABLE"},
        {"agent", "DROP PLAN", "ok", "DROP PLAN mine;"},
        {"agent", "DROP PLAN", "resource_exhausted", "DROP PLAN mine"},
        {"tuner", "CREATE PLAN", "ok", "CREATE PLAN tuners"},
    };
    for (std::size_t i = 0; i < want.size(); ++i) {
        EXPECT_EQ(log[i].seq, i + 1);
        EXPECT_EQ(log[i].user, want[i][0]) << i;
        EXPECT_EQ(log[i].lever, want[i][1]) << i;
        EXPECT_EQ(log[i].outcome, want[i][2]) << i;
        EXPECT_EQ(log[i].statement, want[i][3]) << i;
        EXPECT_GT(log[i].at_us, 0) << i;
    }
    // The view is the log, readable at the floor.
    const std::string view =
        Run("SELECT seq, user, lever, outcome, statement FROM sys.lever_log", reader_);
    EXPECT_NE(view.find("1,agent,CREATE PLAN,ok,CREATE PLAN mine"), std::string::npos) << view;
    EXPECT_NE(view.find("4,agent,DROP PLAN,permission,DROP PLAN admins"), std::string::npos)
        << view;
    EXPECT_NE(view.find("7,agent,DROP PLAN,resource_exhausted,DROP PLAN mine"), std::string::npos)
        << view;
    EXPECT_NE(view.find("8,tuner,CREATE PLAN,ok,CREATE PLAN tuners"), std::string::npos) << view;
    EXPECT_EQ(view.find("results.pnl"), std::string::npos) << "the example's text was kept";
}

// The recorded text is the statement's words up to its `FOR`: a statement
// by example that never reaches one keeps its verb and name and no value,
// a client's line breaks are one space, and a long text is cut on a
// character.
TEST_F(PlanCapabilityTest, TheRecordedStatementKeepsNoLiteralAndIsOneLine) {
    Run("CREATE PLAN leaky SELECT name FROM models WHERE name = 4242", reader_plan_);
    Run("ADVISE PLAN SELECT name FROM models WHERE name = 4242", reader_plan_);
    OkAs(Create("mine", kModelsFirst), reader_plan_);
    OkAs("ALTER PLAN mine\n  REPLACE VARIANT models_first\tELSE ORDER (results, models)",
         reader_plan_);
    ASSERT_NE(Run("BEGIN", reader_plan_).rfind("ERR", 0), 0u);
    Run("DROP PLAN mine", reader_plan_);
    Run("ROLLBACK", reader_plan_);
    Run("DROP PLAN " + std::string(300, 'x') + "\xC3\xA9\xC3\xA9", reader_plan_);
    const auto log = dispatcher_->admin_plans().LeverLog();
    // The statement inside the transaction was refused by the read-only
    // gate above the lever, so it is no row (a line of the server's log).
    ASSERT_EQ(log.size(), 5u);
    EXPECT_EQ(log[0].statement, "CREATE PLAN leaky");
    EXPECT_EQ(log[0].outcome, "refused");
    EXPECT_EQ(log[1].statement, "ADVISE PLAN");
    EXPECT_EQ(log[3].statement,
              "ALTER PLAN mine REPLACE VARIANT models_first ELSE ORDER (results, models)");
    EXPECT_EQ(log[3].outcome, "ok");
    EXPECT_LE(log[4].statement.size(), exec::kLeverTextBytes);
    for (const exec::LeverRecord& record : log) {
        EXPECT_EQ(record.statement.find("4242"), std::string::npos) << record.statement;
        EXPECT_EQ(record.statement.find('\n'), std::string::npos) << record.statement;
    }
    // Cut on a character: 246 bytes of name after "DROP PLAN ", never half of one.
    std::string wide = "DROP PLAN " + std::string(245, 'x') + "\xC3\xA9";
    Run(wide, reader_plan_);
    EXPECT_EQ(dispatcher_->admin_plans().LeverLog().back().statement, wide.substr(0, 255));
    EXPECT_NE(Run("SELECT at FROM sys.lever_log", reader_).rfind("ERR", 0), 0u);
}

// The log is bounded: past its capacity the oldest record goes, and `seq`
// says how many did.
TEST(LeverLogTest, TheLogKeepsItsLastRecordsAndCountsEveryOne) {
    exec::AdminPlans table;
    const std::size_t n = exec::AdminPlans::kLeverLogCapacity + 10;
    for (std::size_t i = 0; i < n; ++i) {
        exec::LeverRecord record;
        record.user = "agent";
        record.lever = "DROP PLAN";
        table.RecordLever(std::move(record));
    }
    const auto log = table.LeverLog();
    ASSERT_EQ(log.size(), exec::AdminPlans::kLeverLogCapacity);
    EXPECT_EQ(log.front().seq, 11u);
    EXPECT_EQ(log.back().seq, n);
}

}  // namespace
}  // namespace kds::server
