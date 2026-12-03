// EC-S0 (`instructions/v3.6.0/workorder-ec-multi-core-crash-harness.md`): the
// spike. Two `CoreRuntime`s of one rig, **never started**, turned from this
// thread in a fixed order - `BeginTurns`, `Turn` per core, `EndTurns` - with
// each reactor's idle block set to 0 so a turn never waits.
//
// The scenario is `ddl_fence_rig_test.cpp`'s first cell, on one thread: an
// `INSERT` on core 1 parks on the relation `X` a `CREATE INDEX` holds on
// core 0 and runs once the build's transaction commits. If one thread can
// turn both cores through a park, a cross-core lock wake and a resume, the
// per-thread words the census lists (`CurrentCore`, the wait context, the
// suspend audit) are re-pointable at a boundary and EC-S1 can be built.

#include "two_core_rig.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

#include <gtest/gtest.h>

#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/txn/lock_table.hpp"

namespace kds::server {
namespace {

struct Statement {
    Session own;
    DispatchOutcome out;
    std::string sql;
    bool done = false;
};

sched::Coro RunStatement(CommandDispatcher& d, Statement& x) {
    co_await d.DispatchAsync(x.sql, &x.own, &x.out);
    x.done = true;
    co_return Status::OK();
}

TEST(EcTurnSpikeTest, OneThreadTurnsTwoCoresThroughAParkAndACrossCoreWake) {
    TwoCoreRig::Options options;
    options.max_idle_block_ms = 0;
    auto opened = TwoCoreRig::Open(options);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
    // `EndTurns` on every path out, an `ASSERT`'s included: the audit and
    // the strict scopes it lifts are this thread's, not a core's.
    struct Turning {
        TwoCoreRig& rig;
        explicit Turning(TwoCoreRig& r) : rig(r) {
            for (std::uint32_t id = 0; id < 2; ++id) {
                const CurrentCoreGuard as(id);
                rig.core(id).BeginTurns();
            }
        }
        ~Turning() {
            for (std::uint32_t id = 0; id < 2; ++id) {
                const CurrentCoreGuard as(id);
                rig.core(id).EndTurns();
            }
        }
    } turning(*rig);
    // Turn pairs until `until` holds, `rounds` of them at most.
    auto turn = [&](int rounds, const std::function<bool()>& until) {
        for (int i = 0; i < rounds && !until(); ++i) {
            rig->core(0).Turn();
            rig->core(1).Turn();
        }
        return until();
    };
    // The same, bounded by a wall deadline: for a wait whose answer is the
    // rig's WAL writer thread's sync, which no count of turns bounds. (The
    // rig's, not the seam's: EC-S1's harness starts no writer.)
    auto turn_within = [&](std::chrono::seconds limit, const std::function<bool()>& until) {
        const auto deadline = std::chrono::steady_clock::now() + limit;
        while (!until() && std::chrono::steady_clock::now() < deadline) {
            rig->core(0).Turn();
            rig->core(1).Turn();
        }
        return until();
    };

    CommandDispatcher& d0 = rig->core(0).dispatcher();
    ASSERT_EQ(d0.Dispatch("CREATE TABLE spk (id int64, v int64) BTREE").response.rfind("CREATED", 0), 0u);
    const auto oid = rig->core(0).catalog().FindTableOidByName(::kds::catalog::kNamespacePublic, "spk");
    ASSERT_TRUE(oid.ok());
    {
        const CurrentCoreGuard as(1);
        ASSERT_EQ(rig->core(1).dispatcher().Dispatch("INSERT INTO spk VALUES (10)").response.rfind("INSERTED", 0), 0u);
    }
    Session ddl;
    ASSERT_EQ(d0.Dispatch("BEGIN", &ddl).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(d0.Dispatch("CREATE INDEX spk_ix ON spk (v)", &ddl).response.rfind("CREATED INDEX", 0), 0u);

    Statement insert;
    insert.sql = "INSERT INTO spk VALUES (99)";
    rig->core(1).scheduler().Submit(sched::MakeCoroTask(
        sched::SchedulingGroup::kForeground, RunStatement(rig->core(1).dispatcher(), insert)));

    const txn::LockKey rel = txn::LockKey::Relation(oid.value());
    ASSERT_TRUE(turn(1000, [&] { return rig->locks().WaiterCount(rel) == 1; }))
        << "the insert never parked: " << insert.out.response;
    EXPECT_FALSE(insert.done);
    // 200 turn pairs more, and it is still parked: the build's transaction is open.
    turn(200, [&] { return insert.done; });
    EXPECT_FALSE(insert.done);

    // `Turn()` gives the thread back as it found it - core 0, the startup
    // thread's - which is load-bearing here: a flip run as the waiter's own
    // core skips the kick (`LockTable::FlipSlot`).
    ASSERT_EQ(CurrentCore(), 0u);
    ASSERT_EQ(d0.Dispatch("COMMIT", &ddl).response.rfind("COMMIT", 0), 0u);
    ASSERT_TRUE(turn_within(std::chrono::seconds(20), [&] { return insert.done; }))
        << "the insert never ran after the commit: " << insert.out.response;
    EXPECT_EQ(insert.out.response.rfind("INSERTED", 0), 0u) << insert.out.response;
}

}  // namespace
}  // namespace kds::server
