#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/extension_catalog.hpp"
#include "kds/exec/functions.hpp"
#include "kds/ext/extension.hpp"
#include "kds/ext/registry.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"

// FP-S2 (`instructions/v3.2.0/workorder-fp-extension-interface.md`,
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
    // A Cabin's key naming one is FP-S4's.
    EXPECT_EQ(CodeOf("CREATE CABIN ON t (bucket.thousand(v))"), StatusCode::kNotImplemented);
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
