#include <gtest/gtest.h>

#include <atomic>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <unistd.h>

#include "kds/base/current_core.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/extension_catalog.hpp"
#include "kds/exec/functions.hpp"
#include "kds/ext/extension.hpp"
#include "kds/ext/registry.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"
#include "reclaim_census.hpp"

// FP-S2 (`instructions/v3.6.0/workorder-fp-extension-interface.md`,
// `docs/spec/extension.md`): the extension interface, the registry of linked
// modules, `CREATE EXTENSION` / `DROP EXTENSION`, qualified calls in a WHERE
// comparison, and `sys.extensions` / `sys.functions`.

namespace kds::ext {
namespace {

Value Identity(std::span<const Value* const> args, const exec::StatementContext&) {
    return *args[0];
}

const Function kGood{"f", exec::Purity::kImmutable, 1, catalog::kTypeValInt64,
                     catalog::kTypeValInt64, &Identity, nullptr};

Extension ModuleOf(std::span<const Function> fns, std::string_view name = "good") {
    Extension e;
    e.name = name;
    e.version = "1";
    e.supplier = "test";
    e.functions = fns;
    return e;
}

// ---- The registry --------------------------------------------------------

TEST(ExtensionRegistryTest, TheReferenceModuleIsLinkedWithItsEntry) {
    const LinkedExtension* bucket = FindLinkedExtension("BUCKET");
    ASSERT_NE(bucket, nullptr);
    EXPECT_TRUE(bucket->valid()) << bucket->problem;
    EXPECT_EQ(bucket->version, "1.0");
    EXPECT_EQ(bucket->supplier, "KDS project (reference module)");
    EXPECT_EQ(bucket->interface_version, kInterfaceVersion);
    const exec::FunctionEntry* fn = FindLinkedFunction(*bucket, "Thousand");
    ASSERT_NE(fn, nullptr);
    EXPECT_EQ(fn->name, "bucket.thousand");
    EXPECT_EQ(fn->arity, 1u);
    EXPECT_EQ(fn->purity, exec::Purity::kImmutable);
    EXPECT_EQ(fn->value_form, exec::SetFunction::kNone);
    EXPECT_NE(fn->cover, nullptr);
    EXPECT_EQ(FindLinkedFunction(*bucket, "nope"), nullptr);
    EXPECT_EQ(FindLinkedExtension("nope"), nullptr);
    // Never reachable by an unqualified name (FP-R5).
    EXPECT_EQ(exec::FindFunction("thousand"), nullptr);
}

TEST(ExtensionRegistryTest, BucketThousandFloorsAndCovers) {
    const exec::FunctionEntry* fn = FindLinkedFunction(*FindLinkedExtension("bucket"), "thousand");
    ASSERT_NE(fn, nullptr);
    const auto eval = [&](std::int64_t x) {
        Value v;
        v.type = parser::ValueType::kInt;
        v.int_val = x;
        const Value* args[] = {&v};
        const std::span<const Value* const> span(args);
        return fn->evaluate(span, exec::StatementContext{}).int_val;
    };
    EXPECT_EQ(eval(0), 0);
    EXPECT_EQ(eval(999), 0);
    EXPECT_EQ(eval(1000), 1);
    EXPECT_EQ(eval(-1), -1);
    EXPECT_EQ(eval(-1000), -1);
    EXPECT_EQ(eval(-1001), -2);
    std::int64_t first = 0;
    std::int64_t last = 0;
    fn->cover(-1500, 2500, first, last);
    EXPECT_EQ(first, -2);
    EXPECT_EQ(last, 2);
}

TEST(ExtensionRegistryTest, AModuleBreakingTheContractIsKeptOutAndSaysWhy) {
    const Function one[] = {kGood};
    EXPECT_TRUE(LinkExtension(ModuleOf(one)).valid());

    Extension wrong_version = ModuleOf(one);
    wrong_version.interface_version = kInterfaceVersion + 1;
    LinkedExtension linked = LinkExtension(wrong_version);
    EXPECT_FALSE(linked.valid());
    EXPECT_NE(linked.problem.find("interface version"), std::string::npos) << linked.problem;
    EXPECT_TRUE(linked.functions.empty());

    EXPECT_FALSE(LinkExtension(ModuleOf(one, "")).valid());
    EXPECT_FALSE(LinkExtension(ModuleOf(one, "a.b")).valid());

    Function dotted = kGood;
    dotted.name = "x.y";
    const Function dotted_list[] = {dotted};
    EXPECT_FALSE(LinkExtension(ModuleOf(dotted_list)).valid());

    Function no_eval = kGood;
    no_eval.evaluate = nullptr;
    const Function no_eval_list[] = {no_eval};
    EXPECT_NE(LinkExtension(ModuleOf(no_eval_list)).problem.find("evaluate"), std::string::npos);

    Function wide = kGood;
    wide.arity = exec::kMaxFunctionArgs + 1;
    const Function wide_list[] = {wide};
    EXPECT_FALSE(LinkExtension(ModuleOf(wide_list)).valid());

    Function no_type = kGood;
    no_type.result_type_val = 0;
    const Function no_type_list[] = {no_type};
    EXPECT_NE(LinkExtension(ModuleOf(no_type_list)).problem.find("unknown result type 0"),
              std::string::npos);
    no_type = kGood;
    no_type.arg_type_val = 99;
    const Function bad_argument_list[] = {no_type};
    EXPECT_NE(LinkExtension(ModuleOf(bad_argument_list)).problem.find("unknown argument type 99"),
              std::string::npos);

    Function two_covered = kGood;
    two_covered.arity = 2;
    two_covered.cover = [](std::int64_t low, std::int64_t high, std::int64_t& first,
                           std::int64_t& last) {
        first = low;
        last = high;
    };
    const Function covered_list[] = {two_covered};
    EXPECT_NE(LinkExtension(ModuleOf(covered_list)).problem.find("cover"), std::string::npos);

    Function same = kGood;
    same.name = "F";
    const Function twice[] = {kGood, same};
    EXPECT_NE(LinkExtension(ModuleOf(twice)).problem.find("twice"), std::string::npos);
}

TEST(ExtensionRegistryTest, ADeclaredNothingFunctionIsVolatileRow) {
    // FP-R3: the struct's own default is the conservative end.
    EXPECT_EQ(Function{}.purity, exec::Purity::kVolatileRow);
}

}  // namespace
}  // namespace kds::ext

namespace kds::server {
namespace {

class ExtensionDispatchTest : public ::testing::Test {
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
        Ok("CREATE TABLE t (id int64, v int64) BTREE");
        // ids 1..7; bucket.thousand(v) = 0, 1, 1, 2, -1, -1, -2.
        for (const int v : {500, 1500, 1999, 2000, -1, -1000, -1001}) {
            Ok("INSERT INTO t VALUES (" + std::to_string(v) + ")");
        }
    }

    DispatchOutcome Do(const std::string& sql, Session* session = nullptr) {
        return dispatcher_->Dispatch(sql, session);
    }
    std::string Run(const std::string& sql) { return Do(sql).response; }
    void Ok(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    StatusCode CodeOf(const std::string& sql) { return Do(sql).status.code(); }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
};

TEST_F(ExtensionDispatchTest, LinkedIsNotActiveUntilCreated) {
    const DispatchOutcome refused = Do("SELECT id FROM t WHERE bucket.thousand(v) = 1");
    EXPECT_EQ(refused.status.code(), StatusCode::kUnsupported) << refused.response;
    EXPECT_NE(refused.response.find("CREATE EXTENSION bucket"), std::string::npos)
        << refused.response;
    EXPECT_NE(refused.response.find("byte 23"), std::string::npos) << refused.response;
    // An UPDATE's WHERE is refused the same way, before a row is written.
    EXPECT_EQ(CodeOf("UPDATE t SET v = 0 WHERE bucket.thousand(v) = 1"), StatusCode::kUnsupported);
    EXPECT_EQ(CodeOf("DELETE FROM t WHERE bucket.thousand(v) = 1"), StatusCode::kUnsupported);
    EXPECT_EQ(Run("SELECT id FROM t WHERE id = 2"), Run("SELECT id FROM t WHERE id = 2"));
}

TEST_F(ExtensionDispatchTest, UnknownNamesAreInvalidAtTheirByte) {
    const DispatchOutcome ext = Do("SELECT id FROM t WHERE nowhere.thousand(v) = 1");
    EXPECT_EQ(ext.status.code(), StatusCode::kInvalidArgument) << ext.response;
    EXPECT_NE(ext.response.find("unknown extension 'nowhere'"), std::string::npos) << ext.response;
    EXPECT_NE(ext.response.find("byte 23"), std::string::npos) << ext.response;
    const DispatchOutcome fn = Do("SELECT id FROM t WHERE bucket.hundred(v) = 1");
    EXPECT_EQ(fn.status.code(), StatusCode::kInvalidArgument) << fn.response;
    EXPECT_NE(fn.response.find("unknown function 'bucket.hundred'"), std::string::npos)
        << fn.response;
    EXPECT_EQ(CodeOf("CREATE EXTENSION nowhere"), StatusCode::kInvalidArgument);
    EXPECT_EQ(CodeOf("DROP EXTENSION bucket"), StatusCode::kInvalidArgument);
}

TEST_F(ExtensionDispatchTest, CreatedExtensionAnswersReadsAndWrites) {
    Ok("CREATE EXTENSION bucket");
    EXPECT_EQ(Run("SELECT id FROM t WHERE bucket.thousand(v) = 1"),
              Run("SELECT id FROM t WHERE id BETWEEN 2 AND 3"));
    EXPECT_EQ(Run("SELECT id FROM t WHERE Bucket.Thousand(v) < 0"),
              Run("SELECT id FROM t WHERE id BETWEEN 5 AND 7"));
    // A column on the other side of the comparison.
    // A call on the right of the comparison.
    EXPECT_EQ(Run("SELECT id FROM t WHERE v >= bucket.thousand(v)"),
              Run("SELECT id FROM t WHERE id BETWEEN 1 AND 5"));
    Ok("UPDATE t SET v = 0 WHERE bucket.thousand(v) = 1");
    EXPECT_EQ(Run("SELECT id FROM t WHERE v = 0"), Run("SELECT id FROM t WHERE id BETWEEN 2 AND 3"));
    Ok("DELETE FROM t WHERE bucket.thousand(v) = -1");
    EXPECT_EQ(Run("SELECT id FROM t WHERE bucket.thousand(v) = -1"),
              Run("SELECT id FROM t WHERE id = 999"));
    // The query layer reads a WHERE as a value expression, where a call is
    // refused (FP-S2): a statement only the layer answers is refused whole.
    EXPECT_EQ(Run("SELECT DISTINCT v FROM t WHERE bucket.thousand(v) = 0").rfind("ERR", 0), 0u);
}

TEST_F(ExtensionDispatchTest, CreateAndDropAreAdminAutocommitDeclarations) {
    Ok("CREATE EXTENSION bucket");
    EXPECT_EQ(CodeOf("CREATE EXTENSION bucket"), StatusCode::kAlreadyExists);
    Session txn;
    ASSERT_EQ(Do("BEGIN", &txn).response.rfind("ERR", 0), std::string::npos);
    EXPECT_EQ(Do("DROP EXTENSION bucket", &txn).status.code(), StatusCode::kNotImplemented);
    EXPECT_EQ(Do("CREATE EXTENSION bucket", &txn).status.code(), StatusCode::kNotImplemented);
    ASSERT_EQ(Do("ROLLBACK", &txn).response.rfind("ERR", 0), std::string::npos);
    Ok("DROP EXTENSION bucket");
    EXPECT_EQ(CodeOf("SELECT id FROM t WHERE bucket.thousand(v) = 1"), StatusCode::kUnsupported);
    Ok("CREATE EXTENSION bucket");  // again, after the drop
    EXPECT_EQ(CodeOf("CREATE EXTENSION bucket extra"), StatusCode::kInvalidArgument);
}

TEST_F(ExtensionDispatchTest, AnExtensionFunctionIsAWhereComparisonOnly) {
    Ok("CREATE EXTENSION bucket");
    const DispatchOutcome set = Do("UPDATE t SET v = bucket.thousand(v) WHERE id = 1");
    EXPECT_EQ(set.status.code(), StatusCode::kNotImplemented) << set.response;
    EXPECT_NE(set.response.find("WHERE comparison only"), std::string::npos) << set.response;
    EXPECT_NE(set.response.find("byte 17"), std::string::npos) << set.response;
    // A select-list value expression is no position for one either.
    EXPECT_EQ(Run("SELECT v + bucket.thousand(v) FROM t").rfind("ERR", 0), 0u);
    // A Cabin's key naming one is FP-S4's, with the module created.
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
}

TEST_F(ExtensionDispatchTest, TheViewsListModulesAndFunctions) {
    EXPECT_EQ(Run("SELECT name, version, interface_version, supplier, state FROM sys.extensions"),
              Run("SELECT name, version, interface_version, supplier, state FROM sys.extensions "
                  "WHERE state = 'linked'"));
    EXPECT_NE(Run("SELECT name, state FROM sys.extensions").find("linked"), std::string::npos);
    Ok("CREATE EXTENSION bucket");
    const std::string created =
        Run("SELECT name, version, interface_version, supplier, state, problem FROM "
            "sys.extensions");
    EXPECT_NE(created.find("bucket"), std::string::npos) << created;
    EXPECT_NE(created.find("created"), std::string::npos) << created;
    EXPECT_NE(created.find("KDS project (reference module)"), std::string::npos) << created;

    const std::string mine =
        Run("SELECT extension, name, purity, arity, arg_type, result_type FROM sys.functions "
            "WHERE extension = 'bucket'");
    EXPECT_NE(mine.find("thousand"), std::string::npos) << mine;
    EXPECT_NE(mine.find("immutable"), std::string::npos) << mine;
    EXPECT_NE(mine.find("int64"), std::string::npos) << mine;
    const std::string builtin =
        Run("SELECT name, purity FROM sys.functions WHERE extension IS NULL AND name = 'now'");
    EXPECT_NE(builtin.find("stable"), std::string::npos) << builtin;
}

TEST_F(ExtensionDispatchTest, DropIsRestrictedByAStoredTextNamingTheExtension) {
    Ok("CREATE EXTENSION bucket");
    Ok("CREATE VIEW big AS SELECT id FROM t WHERE bucket.thousand(v) = 1");
    const DispatchOutcome refused = Do("DROP EXTENSION bucket");
    EXPECT_EQ(refused.status.code(), StatusCode::kInvalidArgument) << refused.response;
    EXPECT_NE(refused.response.find("view 'big'"), std::string::npos) << refused.response;
    EXPECT_NE(refused.response.find("RESTRICT"), std::string::npos) << refused.response;
    EXPECT_EQ(Run("SELECT id FROM big"), Run("SELECT id FROM t WHERE id BETWEEN 2 AND 3"));
    Ok("DROP VIEW big");
    Ok("DROP EXTENSION bucket");
}

// A template's statements compile at every call, so a drop under one would
// leave a `CALL` that is refused half way through its body.
TEST_F(ExtensionDispatchTest, DropIsRestrictedByATemplatesBody) {
    Ok("CREATE EXTENSION bucket");
    Ok("CREATE TEMPLATE zero (b int64) AS DELETE FROM t WHERE bucket.thousand(v) = $b; END");
    const DispatchOutcome refused = Do("DROP EXTENSION bucket");
    EXPECT_EQ(refused.status.code(), StatusCode::kInvalidArgument) << refused.response;
    EXPECT_NE(refused.response.find("template 'zero'"), std::string::npos) << refused.response;
    Ok("CALL zero(1)");
    Ok("DROP TEMPLATE zero");
    Ok("DROP EXTENSION bucket");
}

// ---- FP-S3: unavailable extensions, in one instance ------------------------

TEST_F(ExtensionDispatchTest, AMissingModuleIsUnavailableAndRefusedByName) {
    Ok("CREATE EXTENSION bucket");
    Ok("CREATE VIEW big AS SELECT id FROM t WHERE bucket.thousand(v) = 1");
    {
        auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket");
        const DispatchOutcome refused = Do("SELECT id FROM t WHERE bucket.thousand(v) = 1");
        EXPECT_EQ(refused.status.code(), StatusCode::kUnsupported) << refused.response;
        EXPECT_NE(refused.response.find("extension 'bucket' is unavailable"), std::string::npos)
            << refused.response;
        EXPECT_NE(refused.response.find("byte 23"), std::string::npos) << refused.response;
        // Whatever the function is called, and in a write.
        EXPECT_EQ(CodeOf("DELETE FROM t WHERE bucket.hundred(v) = 1"), StatusCode::kUnsupported);
        // A view naming it is refused when read, by the same resolution.
        EXPECT_EQ(CodeOf("SELECT id FROM big"), StatusCode::kUnsupported);
        // A statement with no qualified call is untouched (FP-R1).
        EXPECT_EQ(Run("SELECT id FROM t WHERE id = 2"), Run("SELECT id FROM t WHERE id = 2"));
        EXPECT_EQ(Do("SELECT id FROM t WHERE id = 2").response.rfind("ERR", 0), std::string::npos);
        const std::string state = Run("SELECT name, state, problem FROM sys.extensions");
        EXPECT_NE(state.find("unavailable"), std::string::npos) << state;
        EXPECT_NE(state.find("no linked module"), std::string::npos) << state;
        // A row stands: create says so, drop is still RESTRICTed by the view.
        EXPECT_EQ(CodeOf("CREATE EXTENSION bucket"), StatusCode::kAlreadyExists);
        EXPECT_EQ(CodeOf("DROP EXTENSION bucket"), StatusCode::kInvalidArgument);
        Ok("DROP VIEW big");
        Ok("DROP EXTENSION bucket");
        EXPECT_EQ(CodeOf("CREATE EXTENSION bucket"), StatusCode::kInvalidArgument);
    }
    // The module is back: its row is gone with the drop, so it is linked only.
    EXPECT_NE(Run("SELECT name, state FROM sys.extensions").find("linked"), std::string::npos);
}

TEST_F(ExtensionDispatchTest, AnotherInterfaceVersionIsUnavailableUntilTheModuleMatchesAgain) {
    Ok("CREATE EXTENSION bucket");
    {
        auto other = ext::ScopedLinkedOverrideForTest::Declare("bucket", ext::kInterfaceVersion + 1);
        const DispatchOutcome refused = Do("SELECT id FROM t WHERE bucket.thousand(v) = 1");
        EXPECT_EQ(refused.status.code(), StatusCode::kUnsupported) << refused.response;
        EXPECT_NE(refused.response.find("unavailable"), std::string::npos) << refused.response;
        EXPECT_NE(refused.response.find("interface version"), std::string::npos)
            << refused.response;
        const std::string state = Run("SELECT state, problem FROM sys.extensions");
        EXPECT_NE(state.find("unavailable"), std::string::npos) << state;
        EXPECT_NE(state.find("recorded interface version 1"), std::string::npos) << state;
    }
    EXPECT_EQ(Run("SELECT id FROM t WHERE bucket.thousand(v) = 1"),
              Run("SELECT id FROM t WHERE id BETWEEN 2 AND 3"));
    EXPECT_NE(Run("SELECT state, problem FROM sys.extensions").find("created,NULL"),
              std::string::npos);
}

TEST_F(ExtensionDispatchTest, APlanNamingAnUnavailableExtensionReadsInvalid) {
    Ok("CREATE EXTENSION bucket");
    const std::string select = "SELECT id FROM t WHERE bucket.thousand(v) = 1";
    const DispatchOutcome made = Do("CREATE PLAN p FOR " + select + " VARIANT x ELSE ORDER (t)");
    ASSERT_EQ(made.response.rfind("ERR", 0), std::string::npos) << made.response;
    EXPECT_NE(Run("SELECT state FROM sys.plans WHERE name = 'p'").find("enabled"),
              std::string::npos);
    {
        auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket");
        EXPECT_NE(Run("SELECT state FROM sys.plans WHERE name = 'p'").find("invalid"),
                  std::string::npos);
        // It is still a plan naming the extension: the drop is RESTRICTed.
        EXPECT_EQ(CodeOf("DROP EXTENSION bucket"), StatusCode::kInvalidArgument);
        Ok("DROP PLAN p");
        Ok("DROP EXTENSION bucket");
    }
}

// FR-R5 (instructions/v3.6.0/workorder-fr-agent-role.md): a plan made under
// the `plan` capability RESTRICTs nothing, an extension's drop included; an
// administrator's plan naming the extension still does.
TEST_F(ExtensionDispatchTest, AHoldersPlanDoesNotRestrictDropExtension) {
    Ok("CREATE EXTENSION bucket");
    Session holder;
    holder.set_grant(Grant{Role::kReadOnly, static_cast<std::uint8_t>(Capability::kPlan)});
    holder.set_user("agent");
    const std::string plan =
        " FOR SELECT id FROM t WHERE bucket.thousand(v) = 1 VARIANT x ELSE ORDER (t)";
    ASSERT_EQ(Do("CREATE PLAN h" + plan, &holder).response.rfind("ERR", 0), std::string::npos);
    Ok("DROP EXTENSION bucket");
    // The row stays its owner's; no statement naming a dropped extension
    // compiles, so it serves nothing until the extension is created again.
    EXPECT_NE(Run("SELECT name, origin FROM sys.plans").find("h,holder"), std::string::npos);
    EXPECT_EQ(Run("SELECT id FROM t WHERE bucket.thousand(v) = 1").rfind("ERR", 0), 0u);
    Ok("DROP PLAN h");
    Ok("CREATE EXTENSION bucket");
    Ok("CREATE PLAN a" + plan);
    const std::string restricted = Run("DROP EXTENSION bucket");
    EXPECT_EQ(restricted.rfind("ERR", 0), 0u) << restricted;
    EXPECT_NE(restricted.find("plan 'a'"), std::string::npos) << restricted;
}

TEST_F(ExtensionDispatchTest, AnInvalidPlanRestrictsNothingItWouldNotOtherwise) {
    Ok("CREATE EXTENSION bucket");
    Ok("CREATE PLAN p FOR SELECT id FROM t WHERE bucket.thousand(v) = 1 VARIANT x ELSE ORDER (t)");
    // Available, the enabled plan restricts its relation's drop (CX-Q24).
    const std::string restricted = Run("DROP TABLE t");
    EXPECT_EQ(restricted.rfind("ERR", 0), 0u) << restricted;
    EXPECT_NE(restricted.find("plan 'p'"), std::string::npos) << restricted;
    {
        auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket");
        // Invalid, it can serve no statement and holds nothing (DI-S4's rule).
        Ok("DROP TABLE t");
    }
}

// ---- FP-S3: a mount over rows whose module changed -------------------------

namespace fs = std::filesystem;

// ---- FP-S4: a contributed function as a Cabin's key ------------------------

class ExtensionCabinTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        cabins_.emplace();
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        Reopen();
        Ok("CREATE TABLE t (id int64, v int64) BTREE");
        // bucket.thousand(v) = 0, 1, 1, 2, -1, -1, -2 for ids 1..7.
        for (const int v : {500, 1500, 1999, 2000, -1, -1000, -1001}) {
            Ok("INSERT INTO t VALUES (" + std::to_string(v) + ")");
        }
        Ok("CREATE EXTENSION bucket");
    }

    // A dispatcher over the same catalog drops the memo and re-reads every
    // Cabin's key (the declaration loader), as a restart does.
    void Reopen() {
        dispatcher_.reset();
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/true, &*cabins_, &*mgr_);
    }
    DispatchOutcome Do(const std::string& sql) { return dispatcher_->Dispatch(sql); }
    std::string Run(const std::string& sql) { return Do(sql).response; }
    void Ok(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    StatusCode CodeOfQuery(const std::string& sql) { return Do(sql).status.code(); }
    bool Served(const std::string& sql) {
        return Run("ANALYZE " + sql).find("cabin_hits=1") != std::string::npos;
    }

    static constexpr const char* kEq = "SELECT id, v FROM t WHERE bucket.thousand(v) = 1";
    static constexpr const char* kRange = "SELECT id, v FROM t WHERE v >= 1500 AND v <= 2500";

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
};

TEST_F(ExtensionCabinTest, AnExtensionKeyIsServedAndAnswersAsTheWalkDoes) {
    const std::string walked_eq = Run(kEq);
    const std::string walked_range = Run(kRange);
    ASSERT_EQ(walked_eq.rfind("ERR", 0), std::string::npos) << walked_eq;
    const std::string created = Run("CREATE CABIN ON t (bucket.thousand(v))");
    ASSERT_EQ(created.rfind("CREATED CABIN on=t (bucket.thousand(v)) cabin_id=", 0), 0u) << created;
    // A declared Cabin records on its first probe; the next is served.
    EXPECT_EQ(Run(kEq), walked_eq);
    EXPECT_TRUE(Served(kEq)) << Run(std::string("ANALYZE ") + kEq);
    EXPECT_EQ(Run(kEq), walked_eq);
    // The module's cover serves a two-sided range once its buckets are observed.
    ASSERT_EQ(Run("SELECT id, v FROM t WHERE bucket.thousand(v) = 2").rfind("ERR", 0),
              std::string::npos);
    EXPECT_EQ(Run(kRange), walked_range);
    EXPECT_TRUE(Served(kRange)) << Run(std::string("ANALYZE ") + kRange);
    EXPECT_EQ(Run(kRange), walked_range);
    // Dropped, the same queries answer byte for byte as before.
    Ok("DROP CABIN ON t (bucket.thousand(v))");
    EXPECT_FALSE(Served(kEq));
    EXPECT_EQ(Run(kEq), walked_eq);
    EXPECT_EQ(Run(kRange), walked_range);
}

TEST_F(ExtensionCabinTest, WritesKeepAnExtensionKeyedCabinCorrect) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    ASSERT_EQ(Run(kEq), Run(kEq));
    ASSERT_TRUE(Served(kEq));
    Ok("INSERT INTO t VALUES (1200)");
    EXPECT_TRUE(Served(kEq));
    EXPECT_EQ(Run(kEq), Run("SELECT id, v FROM t WHERE v >= 1000 AND v < 2000"));
    Ok("UPDATE t SET v = 1300 WHERE id = 1");
    EXPECT_EQ(Run(kEq), Run("SELECT id, v FROM t WHERE v >= 1000 AND v < 2000"));
    Ok("UPDATE t SET v = 5 WHERE id = 2");
    EXPECT_EQ(Run(kEq), Run("SELECT id, v FROM t WHERE v >= 1000 AND v < 2000"));
    Ok("DELETE FROM t WHERE id = 3");
    EXPECT_EQ(Run(kEq), Run("SELECT id, v FROM t WHERE v >= 1000 AND v < 2000"));
    EXPECT_TRUE(Served(kEq));
}

TEST_F(ExtensionCabinTest, TheViewNamesTheKeyOriginAndTheSupplier) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    Ok("CREATE CABIN ON t (v)");
    const std::string view = Run("SELECT key, key_origin, supplier FROM sys.cabins");
    EXPECT_NE(view.find("bucket.thousand(v),extension,KDS project (reference module)"),
              std::string::npos)
        << view;
    EXPECT_NE(view.find("engine,"), std::string::npos) << view;
}

TEST_F(ExtensionCabinTest, ARefusalNamesTheByteAndTheModuleMustBeCreated) {
    const DispatchOutcome unknown = Do("CREATE CABIN ON t (bucket.hundred(v))");
    EXPECT_EQ(unknown.status.code(), StatusCode::kInvalidArgument) << unknown.response;
    const DispatchOutcome arity = Do("CREATE CABIN ON t (bucket.thousand(v, id))");
    EXPECT_EQ(arity.status.code(), StatusCode::kInvalidArgument) << arity.response;
    EXPECT_NE(arity.response.find("byte"), std::string::npos) << arity.response;
    Ok("DROP EXTENSION bucket");
    const DispatchOutcome not_created = Do("CREATE CABIN ON t (bucket.thousand(v))");
    EXPECT_EQ(not_created.status.code(), StatusCode::kUnsupported) << not_created.response;
    EXPECT_NE(not_created.response.find("CREATE EXTENSION bucket"), std::string::npos)
        << not_created.response;
    EXPECT_NE(not_created.response.find("byte"), std::string::npos) << not_created.response;
}

TEST_F(ExtensionCabinTest, DropExtensionIsRestrictedWhileTheCabinStands) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    const DispatchOutcome refused = Do("DROP EXTENSION bucket");
    EXPECT_EQ(refused.status.code(), StatusCode::kInvalidArgument) << refused.response;
    EXPECT_NE(refused.response.find("cabin"), std::string::npos) << refused.response;
    Ok("DROP CABIN ON t (bucket.thousand(v))");
    Ok("DROP EXTENSION bucket");
}

TEST_F(ExtensionCabinTest, AnUnavailableModuleLeavesTheCabinUnservedAndTheWritesRefused) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    const std::string walked = Run(kEq);
    ASSERT_EQ(Run(kEq), walked);
    ASSERT_TRUE(Served(kEq));
    const std::string all = Run("SELECT id, v FROM t WHERE id > 0");
    {
        auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket");
        Reopen();  // a restart's memo: every Cabin's key is read again
        // A read that does not name the function answers, and the Cabin is not served.
        EXPECT_EQ(Run("SELECT id, v FROM t WHERE id > 0"), all);
        EXPECT_EQ(CodeOfQuery(kEq), StatusCode::kUnsupported);
        for (const char* write : {"INSERT INTO t VALUES (3000)", "UPDATE t SET v = 7 WHERE id = 1",
                                  "DELETE FROM t WHERE id = 1",
                                  "INSERT INTO t VALUES (9, 3000) ON CONFLICT (id) DO NOTHING"}) {
            const DispatchOutcome refused = Do(write);
            EXPECT_EQ(refused.status.code(), StatusCode::kUnsupported) << write << refused.response;
            EXPECT_NE(refused.response.find("keyed by unavailable extension 'bucket'"),
                      std::string::npos)
                << refused.response;
            EXPECT_NE(refused.response.find("relation 't'"), std::string::npos)
                << refused.response;
            EXPECT_NE(refused.response.find("DROP CABIN"), std::string::npos) << refused.response;
        }
        EXPECT_EQ(Run("SELECT id, v FROM t WHERE id > 0"), all);
        // The view still lists it, with the extension and its supplier.
        const std::string view = Run("SELECT key_origin, supplier FROM sys.cabins");
        EXPECT_NE(view.find("extension,KDS project (reference module)"), std::string::npos)
            << view;
    }
    // The module back, and no write having happened: served again, correct.
    Reopen();
    EXPECT_EQ(Run("SELECT id, v FROM t WHERE id > 0"), all);
    EXPECT_EQ(Run(kEq), walked);
    Ok("INSERT INTO t VALUES (1100)");
    EXPECT_EQ(Run(kEq), Run("SELECT id, v FROM t WHERE v >= 1000 AND v < 2000"));
    EXPECT_TRUE(Served(kEq));
}

TEST_F(ExtensionCabinTest, ACabinKeyedByAnUnavailableModuleCanBeDropped) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    {
        auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket");
        Reopen();
        ASSERT_EQ(CodeOfQuery("INSERT INTO t VALUES (3000)"), StatusCode::kUnsupported);
        const std::string dropped = Run("DROP CABIN ON t (Bucket.Thousand(v))");
        EXPECT_EQ(dropped.rfind("DROPPED CABIN on=t cabin_id=", 0), 0u) << dropped;
        // Nothing stands any more: the write is admitted, and the extension droppable.
        Ok("INSERT INTO t VALUES (3000)");
        Ok("DROP EXTENSION bucket");
    }
}

// 14-2 (a): a predicate Cabin is found by its stored text too, its literal in
// whatever form the absent function's result type gave it.
TEST_F(ExtensionCabinTest, APredicateCabinOfAnUnavailableModuleCanBeDropped) {
    Ok("CREATE CABIN ON t (v > 0 AND bucket.thousand(v) = 1)");
    Ok("CREATE CABIN ON t (bucket.thousand(v) = 2)");
    auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket");
    Reopen();
    ASSERT_EQ(CodeOfQuery("INSERT INTO t VALUES (3000)"), StatusCode::kUnsupported);
    // Another literal, operator or conjunct is another key, and drops nothing.
    for (const char* other :
         {"bucket.thousand(v) = 1", "bucket.thousand(v) != 2", "bucket.thousand(v) = 3",
          "bucket.thousand(id) = 2", "bucket.thousand(v) = 2 AND v > 0",
          "bucket.thousand(v) = 2 AND bucket.thousand(v) = 1", "bucket.thousand(v)"}) {
        EXPECT_EQ(CodeOfQuery(std::string("DROP CABIN ON t (") + other + ")"),
                  StatusCode::kUnsupported)
            << other;
    }
    for (const char* key :
         {"Bucket.Thousand(v) = 1 AND v > 0 AND v > 0", "bucket.thousand(v) = 2"}) {
        const std::string dropped = Run(std::string("DROP CABIN ON t (") + key + ")");
        EXPECT_EQ(dropped.rfind("DROPPED CABIN on=t cabin_id=", 0), 0u) << dropped;
    }
    Ok("INSERT INTO t VALUES (3000)");
}

// 14-2 (b): the module stands and is created, its function is gone. The
// compile's refusal is `InvalidArgument`, and the Cabin is droppable still.
TEST_F(ExtensionCabinTest, ACabinWhoseFunctionIsGoneCanBeDropped) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    Ok("CREATE CABIN ON t (bucket.thousand(v) = 1)");
    auto hidden = ext::ScopedLinkedOverrideForTest::Hide("bucket.thousand");
    Reopen();
    ASSERT_EQ(CodeOfQuery(kEq), StatusCode::kInvalidArgument);
    ASSERT_EQ(CodeOfQuery("INSERT INTO t VALUES (3000)"), StatusCode::kUnsupported);
    EXPECT_EQ(CodeOfQuery("DROP CABIN ON t (bucket.thousand(id, v))"),
              StatusCode::kInvalidArgument);
    Ok("DROP CABIN ON t (bucket.thousand(v))");
    ASSERT_EQ(CodeOfQuery("INSERT INTO t VALUES (3000)"), StatusCode::kUnsupported);
    Ok("DROP CABIN ON t (bucket.thousand(v) = 1)");
    Ok("INSERT INTO t VALUES (3000)");
}

TEST_F(ExtensionCabinTest, ACabinKeyedByAnotherInterfaceVersionBlocksWritesToo) {
    Ok("CREATE CABIN ON t (bucket.thousand(v))");
    auto other = ext::ScopedLinkedOverrideForTest::Declare("bucket", ext::kInterfaceVersion + 1);
    Reopen();
    EXPECT_EQ(CodeOfQuery("INSERT INTO t VALUES (3000)"), StatusCode::kUnsupported);
    EXPECT_EQ(CodeOfQuery("DELETE FROM t WHERE id = 1"), StatusCode::kUnsupported);
}

struct TempDir {
    fs::path path;
    TempDir() {
        static std::atomic<int> counter{0};
        path = fs::temp_directory_path() / ("kds_ext_" + std::to_string(::getpid()) + "_" +
                                            std::to_string(counter++));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

std::string Do(Expeditor& db, const std::string& sql) {
    return db.dispatcher().Dispatch(sql).response;
}

StatusCode CodeOf(Expeditor& db, const std::string& sql) {
    return db.dispatcher().Dispatch(sql).status.code();
}

TEST(ExtensionMountTest, ARowSurvivesACleanStopAndACrashAndAnUnavailableModuleIsRefusedByName) {
    constexpr const char* kSelect = "SELECT id FROM t WHERE bucket.thousand(v) = 1";
    constexpr const char* kSame = "SELECT id FROM t WHERE id BETWEEN 2 AND 3";
    TempDir live;
    TempDir crashed;
    {
        auto opened = reclaim_census::Mount(live.path);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        Expeditor& db = *opened.value();
        CurrentCoreGuard as(0);
        ASSERT_EQ(Do(db, "CREATE TABLE t (id int64, v int64) BTREE").rfind("ERR", 0),
                  std::string::npos);
        for (const int v : {500, 1500, 1999, 2000}) {
            ASSERT_EQ(Do(db, "INSERT INTO t VALUES (" + std::to_string(v) + ")").rfind("ERR", 0),
                      std::string::npos);
        }
        ASSERT_EQ(Do(db, "CREATE EXTENSION bucket").rfind("ERR", 0), std::string::npos);
        ASSERT_EQ(Do(db, std::string("CREATE PLAN p FOR ") + kSelect + " VARIANT x ELSE ORDER (t)")
                      .rfind("ERR", 0),
                  std::string::npos);
        ASSERT_TRUE(db.wal().Flush().ok());
        // (b) a crash after the acknowledged CREATE EXTENSION.
        reclaim_census::CrashImage(live.path, crashed.path);
        reclaim_census::CleanShutdownCheckpoint(db);
    }
    // (a) a clean stop and (b) a crash: the row is there and the call answers.
    for (const fs::path& dir : {live.path, crashed.path}) {
        auto mounted = reclaim_census::Mount(dir);
        ASSERT_TRUE(mounted.ok()) << dir << ": " << mounted.status().message();
        Expeditor& db = *mounted.value();
        CurrentCoreGuard as(0);
        EXPECT_NE(Do(db, "SELECT name, state FROM sys.extensions").find("bucket,created"),
                  std::string::npos)
            << dir;
        EXPECT_EQ(Do(db, kSelect), Do(db, kSame)) << dir;
        reclaim_census::CleanShutdownCheckpoint(db);
    }
    // (c) the module absent at the mount; (d) another interface version.
    for (const bool absent : {true, false}) {
        auto scope = absent ? ext::ScopedLinkedOverrideForTest::Hide("bucket")
                            : ext::ScopedLinkedOverrideForTest::Declare("bucket", ext::kInterfaceVersion + 1);
        auto mounted = reclaim_census::Mount(live.path);
        ASSERT_TRUE(mounted.ok()) << mounted.status().message();
        Expeditor& db = *mounted.value();
        CurrentCoreGuard as(0);
        const std::string state = Do(db, "SELECT name, state, problem FROM sys.extensions");
        EXPECT_NE(state.find("bucket"), std::string::npos) << state;
        EXPECT_NE(state.find("unavailable"), std::string::npos) << state;
        const DispatchOutcome refused = db.dispatcher().Dispatch(kSelect);
        EXPECT_EQ(refused.status.code(), StatusCode::kUnsupported) << refused.response;
        EXPECT_NE(refused.response.find("unavailable"), std::string::npos) << refused.response;
        EXPECT_NE(Do(db, "SELECT state FROM sys.plans WHERE name = 'p'").find("invalid"),
                  std::string::npos);
        // Nothing but the row's own state changed: the table reads as before.
        EXPECT_EQ(Do(db, "SELECT id FROM t WHERE id = 2").rfind("ERR", 0), std::string::npos);
        EXPECT_EQ(CodeOf(db, "DROP EXTENSION bucket"), StatusCode::kInvalidArgument);  // the plan
        reclaim_census::CleanShutdownCheckpoint(db);
    }
    // (e) the module is back: created again and answering.
    {
        auto mounted = reclaim_census::Mount(live.path);
        ASSERT_TRUE(mounted.ok()) << mounted.status().message();
        Expeditor& db = *mounted.value();
        CurrentCoreGuard as(0);
        EXPECT_NE(Do(db, "SELECT name, state FROM sys.extensions").find("bucket,created"),
                  std::string::npos);
        EXPECT_NE(Do(db, "SELECT state FROM sys.plans WHERE name = 'p'").find("enabled"),
                  std::string::npos);
        EXPECT_EQ(Do(db, kSelect), Do(db, kSame));
        reclaim_census::CleanShutdownCheckpoint(db);
    }
    // An unavailable extension is dropped once nothing names it.
    {
        auto scope = ext::ScopedLinkedOverrideForTest::Hide("bucket");
        auto mounted = reclaim_census::Mount(live.path);
        ASSERT_TRUE(mounted.ok()) << mounted.status().message();
        Expeditor& db = *mounted.value();
        CurrentCoreGuard as(0);
        ASSERT_EQ(Do(db, "DROP PLAN p").rfind("ERR", 0), std::string::npos);
        EXPECT_EQ(Do(db, "DROP EXTENSION bucket").rfind("ERR", 0), std::string::npos);
        EXPECT_EQ(Do(db, "SELECT name FROM sys.extensions").find("bucket"), std::string::npos);
        reclaim_census::CleanShutdownCheckpoint(db);
    }
}

TEST(ExtensionTextTest, ANameIsFoundOnlyAsACallOfTheExtension) {
    using exec::TextNamesExtension;
    EXPECT_TRUE(TextNamesExtension("SELECT 1 FROM t WHERE bucket.thousand(v) = 1", "bucket"));
    EXPECT_TRUE(TextNamesExtension("where BUCKET . Thousand (v)", "bucket"));
    EXPECT_FALSE(TextNamesExtension("SELECT bucket.thousand FROM t", "bucket"));
    EXPECT_FALSE(TextNamesExtension("SELECT 1 FROM t WHERE b.thousand(v) = 1", "bucket"));
    EXPECT_FALSE(TextNamesExtension("SELECT 'bucket.thousand(' FROM t", "bucket"));
}

}  // namespace
}  // namespace kds::server
