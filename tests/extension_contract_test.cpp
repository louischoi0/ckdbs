#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/functions.hpp"
#include "kds/ext/registry.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/stats/trail_recorder.hpp"
#include "kds/storage/in_memory_page_store.hpp"

// **The extension contract** (`docs/spec/extension.md` §7, FP-R3, FP-R4,
// FP-R8). One suite instantiated over every function of every module the
// build links (`ext::LinkedExtensions()`), so a module joins it by being
// linked: it arrives with these cells or it is not built by default. A module
// the registry kept out is one cell that fails naming its problem.
//
// Per function, the cells pin what the contract claims and the engine cannot
// check by itself:
//   - FP-R4: no call throws, the result's type is the declared one, and a
//     `kImmutable` function returns the same result for the same arguments -
//     over extreme inputs too, so the `asan`/`ubsan`/`tsan` builds
//     (`scripts/bs/`) catch a module's undefined behaviour;
//   - `cover`, where declared: every `x` in `[lo, hi]` has `f(x)` in `[first,
//     last]`;
//   - NULL: a NULL argument makes the call NULL;
//   - purity honoured (FP-R3): a `kVolatileRow` function makes its statement
//     D2 and keys no Cabin; a `kImmutable` one is D0 and may key a Cabin; a
//     `kStable` or `kVolatileStatement` one keys none.
// A module's own cells (its values, its refusals) live in `contrib/<id>/tests/`.

namespace kds::ext {
namespace {

using catalog::kTypeValDate;
using catalog::kTypeValInt64;
using catalog::kTypeValTimestamp;
using catalog::kTypeValVarchar;

struct Cell {
    const LinkedExtension* module = nullptr;
    const exec::FunctionEntry* fn = nullptr;  // null: the module was kept out
};

std::vector<Cell> AllCells() {
    std::vector<Cell> cells;
    for (const LinkedExtension& module : LinkedExtensions()) {
        if (!module.valid()) {
            cells.push_back({&module, nullptr});
            continue;
        }
        for (const exec::FunctionEntry& fn : module.functions) cells.push_back({&module, &fn});
    }
    return cells;
}

std::string CellName(const ::testing::TestParamInfo<Cell>& info) {
    std::string name = info.param.module->name;
    if (info.param.fn != nullptr) name += "_" + std::string(info.param.fn->name);
    for (char& c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    }
    return name + "_" + std::to_string(info.index);
}

// ---- Sample arguments --------------------------------------------------------

bool IsString(std::uint32_t type_val) { return type_val == kTypeValVarchar || type_val == catalog::kTypeValChar; }

// The declared argument type's samples, extremes included. Empty: the contract
// suite has none for the type (extend it when a module takes one).
std::vector<Value> SamplesOf(std::uint32_t type_val) {
    std::vector<Value> out;
    auto ints = [&](std::initializer_list<std::int64_t> values) {
        for (const std::int64_t v : values) {
            Value value;
            value.type = parser::ValueType::kInt;
            value.int_val = v;
            out.push_back(value);
        }
    };
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    if (type_val == kTypeValInt64) {
        ints({0, 1, -1, 999, 1000, -1000, kMin, kMax});
    } else if (type_val == kTypeValTimestamp) {
        // Microseconds: before the epoch, the epoch, a day boundary, far out.
        ints({-1, 0, 86'399'999'999, 86'400'000'000, -86'400'000'001, 1'790'000'000'000'000, kMin,
              kMax});
    } else if (type_val == kTypeValDate) {
        ints({-1, 0, 1, 20'000, -719'162, std::numeric_limits<std::int32_t>::min(),
              std::numeric_limits<std::int32_t>::max()});
    } else if (IsString(type_val)) {
        for (const std::string& s : {std::string(), std::string("a"), std::string(300, 'x'),
                                     std::string("\xC3\xA9\xFF\x01", 4)}) {
            Value value;
            value.type = parser::ValueType::kStr;
            value.str_val = s;
            out.push_back(value);
        }
    }
    return out;
}

const char* ColumnType(std::uint32_t type_val) {
    if (type_val == kTypeValInt64) return "int64";
    if (type_val == kTypeValTimestamp) return "timestamp";
    if (type_val == kTypeValDate) return "date";
    return "varchar";
}

const char* ColumnLiteral(std::uint32_t type_val) {
    if (type_val == kTypeValInt64) return "5";
    if (type_val == kTypeValTimestamp) return "'2026-10-01 00:00:00'";
    if (type_val == kTypeValDate) return "'2026-10-01'";
    return "'x'";
}

bool SameValue(const Value& a, const Value& b) {
    return a.type == b.type && a.int_val == b.int_val && a.str_val == b.str_val;
}

// ---- The suite ---------------------------------------------------------------

class ExtensionContractTest : public ::testing::TestWithParam<Cell> {
protected:
    // False (with a failure recorded) for a module the registry kept out.
    bool Linked() {
        if (GetParam().fn != nullptr) return true;
        ADD_FAILURE() << "extension '" << GetParam().module->name
                      << "' is kept out of the registry: " << GetParam().module->problem;
        return false;
    }
    const exec::FunctionEntry& Fn() { return *GetParam().fn; }
    std::string Qualified() { return std::string(Fn().name); }

    // The call over the column `a`, `arity` times.
    std::string Call() {
        std::string call = Qualified() + "(";
        for (unsigned i = 0; i < Fn().arity; ++i) call += (i ? ", a" : "a");
        return call + ")";
    }

    void OpenInstance() {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        recorder_.emplace(boot_->catalog, store_);
        cabins_.emplace();
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                            exec::Budget(), &*recorder_, /*replay=*/true,
                            /*access_statistics=*/true, &*cabins_);
        Ok("CREATE TABLE t (id int64, a " + std::string(ColumnType(Fn().arg_type_val)) +
           " NULL) BTREE");
        Ok("INSERT INTO t VALUES (" + std::string(ColumnLiteral(Fn().arg_type_val)) + ")");
        Ok("INSERT INTO t VALUES (NULL)");
        Ok("CREATE EXTENSION " + GetParam().module->name);
    }
    server::DispatchOutcome Do(const std::string& sql) { return dispatcher_->Dispatch(sql); }
    std::string Run(const std::string& sql) { return Do(sql).response; }
    void Ok(const std::string& sql) {
        const std::string reply = Run(sql);
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }

    storage::InMemoryPageStore store_{server::kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<stats::TrailRecorder> recorder_;
    std::optional<stats::CabinStore> cabins_;
    std::optional<server::CommandDispatcher> dispatcher_;
};

TEST_P(ExtensionContractTest, TheModuleMeetsTheInterfaceContract) {
    if (!Linked()) return;
    EXPECT_TRUE(GetParam().module->valid());
    EXPECT_NE(Fn().evaluate, nullptr);
    EXPECT_LE(Fn().arity, exec::kMaxFunctionArgs);
}

TEST_P(ExtensionContractTest, NoCallThrowsAndTheResultIsOfTheDeclaredType) {
    if (!Linked()) return;
    const std::vector<Value> samples = SamplesOf(Fn().arg_type_val);
    ASSERT_FALSE(samples.empty()) << "no samples for argument type " << Fn().arg_type_val
                                  << ": extend SamplesOf";
    const exec::StatementContext context{};
    const bool string_result = IsString(Fn().result_type_val);
    for (const Value& sample : samples) {
        const std::vector<Value> args(Fn().arity, sample);
        std::vector<const Value*> pointers;
        for (const Value& v : args) pointers.push_back(&v);
        try {
            const Value first = Fn().evaluate(pointers, context);
            EXPECT_EQ(first.type, string_result ? parser::ValueType::kStr : parser::ValueType::kInt)
                << "result type of sample " << sample.int_val << "/" << sample.str_val.size();
            if (Fn().purity == exec::Purity::kImmutable) {
                EXPECT_TRUE(SameValue(first, Fn().evaluate(pointers, context)))
                    << "kImmutable, yet two calls differ on sample " << sample.int_val << "/"
                    << sample.str_val.size();
            }
        } catch (...) {
            FAIL() << "a call threw on sample " << sample.int_val << "/" << sample.str_val.size()
                   << " (FP-R4: no exception leaves a function)";
        }
    }
}

TEST_P(ExtensionContractTest, CoverBoundsEveryResultInItsInterval) {
    if (!Linked()) return;
    if (Fn().cover == nullptr) GTEST_SKIP() << "declares no cover";
    ASSERT_EQ(Fn().arity, 1u) << "a cover is for a one-argument function";
    ASSERT_FALSE(IsString(Fn().arg_type_val) || IsString(Fn().result_type_val));
    const std::vector<Value> samples = SamplesOf(Fn().arg_type_val);
    const exec::StatementContext context{};
    for (const Value& lo : samples) {
        for (const Value& hi : samples) {
            if (lo.int_val > hi.int_val) continue;
            std::int64_t first = 0;
            std::int64_t last = 0;
            Fn().cover(lo.int_val, hi.int_val, first, last);
            for (const Value& x : samples) {
                if (x.int_val < lo.int_val || x.int_val > hi.int_val) continue;
                const Value* arg = &x;
                const Value result = Fn().evaluate({&arg, 1}, context);
                EXPECT_GE(result.int_val, first) << "f(" << x.int_val << ") below the cover of ["
                                                 << lo.int_val << ", " << hi.int_val << "]";
                EXPECT_LE(result.int_val, last) << "f(" << x.int_val << ") above the cover of ["
                                                << lo.int_val << ", " << hi.int_val << "]";
            }
        }
    }
}

TEST_P(ExtensionContractTest, ANullArgumentMakesTheCallNull) {
    if (!Linked()) return;
    OpenInstance();
    for (const char* test : {" IS NULL", " IS NOT NULL"}) {
        const std::string called = Run("SELECT id FROM t WHERE " + Call() + test);
        // Both sides must be answers: two identical refusals would pass.
        ASSERT_NE(called.rfind("ERR", 0), 0u) << called;
        EXPECT_EQ(called, Run(std::string("SELECT id FROM t WHERE a") + test));
    }
}

TEST_P(ExtensionContractTest, PurityIsHonouredByTheStatementAndTheCabin) {
    if (!Linked()) return;
    OpenInstance();
    const std::string statement = "SELECT id FROM t WHERE id = 1 AND " + Call() + " IS NULL";
    const std::string cabin = "CREATE CABIN ON t (" + Call() + ")";
    switch (Fn().purity) {
        case exec::Purity::kVolatileRow: {
            // D2: never opted in, recorded or sighted.
            EXPECT_EQ(Do("WAYSTONE ON " + statement).status.code(), StatusCode::kUnsupported);
            const std::uint64_t sightings = recorder_->stats().sightings;
            const std::string answer = Run(statement);
            ASSERT_NE(answer.rfind("ERR", 0), 0u) << answer;
            Run(statement);
            EXPECT_EQ(recorder_->stats().sightings, sightings);
            EXPECT_EQ(recorder_->stats().trails_written, 0u);
            EXPECT_EQ(Run(statement), answer);
            EXPECT_NE(Do(cabin).status.code(), StatusCode::kOk) << "a kVolatileRow key was admitted";
            break;
        }
        case exec::Purity::kImmutable:
            // D0: it may be opted in, and (one argument) keys a Cabin.
            EXPECT_TRUE(Do("WAYSTONE ON " + statement).status.ok());
            if (Fn().arity == 1) {
                EXPECT_TRUE(Do(cabin).status.ok()) << Run(cabin);
            }
            break;
        default:  // kStable, kVolatileStatement
            EXPECT_NE(Do(cabin).status.code(), StatusCode::kOk) << "a non-immutable key was admitted";
            break;
    }
}

// An empty parameter list reports zero cells silently; say so.
TEST(ExtensionContractSuiteTest, ALinkedModuleIsCovered) {
    if (LinkedExtensions().empty()) GTEST_SKIP() << "no extension module is linked: no cell ran";
}

INSTANTIATE_TEST_SUITE_P(EveryLinkedFunction, ExtensionContractTest,
                         ::testing::ValuesIn(AllCells()), CellName);

}  // namespace
}  // namespace kds::ext
