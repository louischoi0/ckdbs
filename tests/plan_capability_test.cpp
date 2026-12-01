#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/admin_plans.hpp"
#include "kds/exec/plan_catalog.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/role.hpp"
#include "kds/stats/plan_stats.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"

// **The `plan` capability** (FR, instructions/v3.2.0/workorder-fr-agent-role.md;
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
        writer_plan_.set_grant(PlanGrant(Role::kReadWrite));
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
    std::vector<exec::PlanRow> PlanRows() {
        auto rows = exec::ListPlans(boot_->catalog, store_);
        EXPECT_TRUE(rows.ok()) << rows.status().message();
        return rows.ok() ? rows.value() : std::vector<exec::PlanRow>{};
    }

    static constexpr const char* kJoin =
        "SELECT results.pnl, models.name FROM results JOIN models ON results.model_id = "
        "models.id WHERE results.pnl > 5";
    static constexpr const char* kModelsFirst = " VARIANT models_first ELSE ORDER (models, results)";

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
        "PURGE FROM models WHERE id = 1",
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

}  // namespace
}  // namespace kds::server
