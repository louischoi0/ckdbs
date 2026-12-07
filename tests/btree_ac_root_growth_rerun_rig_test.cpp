// **A root-growth refusal is re-run, not answered, when the statement
// spilled a value before it** (BTREE-AC-001,
// `instructions/v3.6.0/workorder-btree-ac-001-a-root-growth-refusal-answered-with-no-re-run.md`).
//
// A four-connection load of `oc_stock` had one single-row `INSERT` refused
// by `SecureParents`' grown-over check and answered, though BA-S14 re-runs a
// structural refusal from a statement that wrote nothing
// (`docs/inflight/bugs/root-growth-refusal-reaches-a-concurrent-load-insert.md`).
// Every `oc_stock` row spills: its `varchar(24)` cells hold 24 bytes against
// a 21-byte capacity. A spill is a trail entry written by the encode, before
// the placement is secured, so `EndWrite`'s "the trail did not move" test
// failed and the note was cleared (H1).
//
// - The forced cells reach the refusal deterministically through
//   `storage::ForceGrownOverForTest` (Q1 (b)): one root growth refused, the
//   tree untouched, so a re-run grows it. A row whose cell is inline is the
//   control: same statement, same refusal, no trail entry before it.
// - The two-core cell is R4's rig: two sessions on two cores, each in one
//   explicit transaction, appending disjoint ascending key ranges with a
//   spilled cell to one fresh BTREE relation. It meets the refusal only by
//   the race, so it reads the tallies and requires nothing of a round that
//   met none.
//
// `kAnsweredAfterASpill` is the bug, held as the cells' expectation until
// the cure lands (S1 flips it): while it is true, a spilled row's refusal
// must still reach the client, so the cell documents the bug rather than
// failing the suite on it.

#include "two_core_rig.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/contention.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/session.hpp"
#include "kds/storage/insert_placement.hpp"
#include "kds/wal/durability.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

constexpr bool kAnsweredAfterASpill = true;

// 20 bytes: past `varchar(16)`'s 13-byte capacity, inside `varchar(32)`'s.
constexpr const char* kValue = "abcdefghijklmnopqrst";

struct Script {
    Session* session = nullptr;
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], s.session, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

std::vector<std::string> Inserts(bool in_txn, std::int64_t first, int rows) {
    std::vector<std::string> lines;
    if (in_txn) lines.push_back("BEGIN");
    for (int i = 0; i < rows; ++i) {
        lines.push_back("INSERT INTO t VALUES (" + std::to_string(first + i) + ", '" + kValue +
                        "')");
    }
    if (in_txn) lines.push_back("COMMIT");
    return lines;
}

std::size_t Answered(const Script& s) {
    std::size_t n = 0;
    for (const DispatchOutcome& out : s.outs) n += out.response.rfind("ERR", 0) == 0 ? 1 : 0;
    return n;
}

struct StopAtExit {
    TwoCoreRig& rig;
    ~StopAtExit() { rig.Stop(); }
};

// Disarmed on every exit, an ASSERT's early return included: a seam left
// armed would refuse the next test's first root growth.
struct ForcedGrownOver {
    explicit ForcedGrownOver(int n) { storage::ForceGrownOverForTest(n); }
    ~ForcedGrownOver() { storage::ForceGrownOverForTest(0); }
};

std::unique_ptr<TwoCoreRig> OpenWithTable(int width) {
    TwoCoreRig::Options options;
    options.max_idle_block_ms = 20;
    auto opened = TwoCoreRig::Open(options);
    if (!opened.ok()) {
        ADD_FAILURE() << opened.status().message();
        return nullptr;
    }
    std::unique_ptr<TwoCoreRig> rig = std::move(opened.value());
    const std::string created =
        rig->core(0)
            .dispatcher()
            .Dispatch("CREATE TABLE t (id int64 PRIMARY KEY, s varchar(" + std::to_string(width) +
                      ")) BTREE")
            .response;
    if (created.rfind("CREATED", 0) != 0) {
        ADD_FAILURE() << created;
        return nullptr;
    }
    return rig;
}

// One session on core 0 inserts until the root leaf grows, and that one
// growth is refused as grown over.
void RunForced(bool spills, bool in_txn) {
    constexpr int kRows = 400;  // a root leaf of these rows fills well before
    std::unique_ptr<TwoCoreRig> rig = OpenWithTable(spills ? 16 : 32);
    ASSERT_NE(rig, nullptr);
    Session session;
    session.set_durability(wal::DurabilityClass::kRelaxed);
    Script script{&session, Inserts(in_txn, 1, kRows)};
    const auto before = Contention::Read();
    {
        const ForcedGrownOver forced{1};  // declared first: disarmed after the rig stops
        StopAtExit stop_at_exit{*rig};
        rig->core(0).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground, RunScript(rig->core(0).dispatcher(), script)));
        rig->Start();
        ASSERT_TRUE(Within(60000ms, [&] { return script.done.load() == script.lines.size(); }))
            << "the writer stopped at line " << script.done.load();
    }
    const auto after = Contention::Read();
    const std::uint64_t refused =
        after.of(Tally::kRefusalBtreeSecure) - before.of(Tally::kRefusalBtreeSecure);
    const std::uint64_t reruns =
        after.of(Tally::kStructuralReruns) - before.of(Tally::kStructuralReruns);
    ASSERT_EQ(refused, 1u) << "the seam did not refuse the root's growth once";

    std::string first_answered;
    for (const DispatchOutcome& out : script.outs) {
        if (out.response.rfind("ERR", 0) == 0) {
            first_answered = out.response;
            break;
        }
    }
    if (spills && kAnsweredAfterASpill) {
        // The bug as observed: the refusal reaches the client, not re-run.
        EXPECT_NE(first_answered.find("would grow a level over page"), std::string::npos)
            << "a spilled row's grown-over refusal was not answered - has the cure landed? "
               "Flip kAnsweredAfterASpill. First answer: "
            << first_answered;
        EXPECT_EQ(reruns, 0u);
        return;
    }
    EXPECT_EQ(Answered(script), 0u) << "a client was answered: " << first_answered;
    EXPECT_GE(reruns, refused) << "a structural refusal was not re-run";
    const std::string count = rig->core(0).dispatcher().Dispatch("SELECT COUNT(*) FROM t").response;
    EXPECT_NE(count.find(std::to_string(kRows)), std::string::npos)
        << "a re-run lost or doubled a row: " << count;
}

TEST(BtreeAcRootGrowthRerunRigTest, AnInlineRowsRefusalIsReRunInsideBegin) {
    RunForced(/*spills=*/false, /*in_txn=*/true);
}

TEST(BtreeAcRootGrowthRerunRigTest, AnInlineRowsRefusalIsReRunInAutocommit) {
    RunForced(/*spills=*/false, /*in_txn=*/false);
}

TEST(BtreeAcRootGrowthRerunRigTest, ASpilledRowsRefusalIsReRunInsideBegin) {
    RunForced(/*spills=*/true, /*in_txn=*/true);
}

TEST(BtreeAcRootGrowthRerunRigTest, ASpilledRowsRefusalIsReRunInAutocommit) {
    RunForced(/*spills=*/true, /*in_txn=*/false);
}

// R4: the race itself, read rather than forced. With inline rows it is the
// control: the same race with no trail entry before the refusal.
void RunTwoCores(bool spills) {
    constexpr int kRounds = 5;
    constexpr int kRows = 600;
    std::uint64_t secure = 0;
    std::uint64_t parent = 0;
    std::uint64_t descend = 0;
    std::uint64_t reruns = 0;
    std::size_t answered = 0;  // writers answered any refusal: one poisons the rest
    for (int round = 0; round < kRounds; ++round) {
        std::unique_ptr<TwoCoreRig> rig = OpenWithTable(spills ? 16 : 32);
        ASSERT_NE(rig, nullptr);
        Session s0, s1;
        s0.set_durability(wal::DurabilityClass::kRelaxed);
        s1.set_durability(wal::DurabilityClass::kRelaxed);
        Script a{&s0, Inserts(true, 1'000'000, kRows)};
        Script b{&s1, Inserts(true, 2'000'000, kRows)};
        const auto before = Contention::Read();
        {
            StopAtExit stop_at_exit{*rig};
            rig->core(0).scheduler().Submit(sched::MakeCoroTask(
                sched::SchedulingGroup::kForeground, RunScript(rig->core(0).dispatcher(), a)));
            rig->core(1).scheduler().Submit(sched::MakeCoroTask(
                sched::SchedulingGroup::kForeground, RunScript(rig->core(1).dispatcher(), b)));
            rig->Start();
            ASSERT_TRUE(Within(60000ms, [&] {
                return a.done.load() == a.lines.size() && b.done.load() == b.lines.size();
            })) << "core 0 at " << a.done.load() << ", core 1 at " << b.done.load();
        }
        const auto after = Contention::Read();
        const auto tally = [&](Tally t) { return after.of(t) - before.of(t); };
        secure += tally(Tally::kRefusalBtreeSecure);
        parent += tally(Tally::kRefusalBtreeParent);
        descend += tally(Tally::kRefusalBtreeDescend);
        reruns += tally(Tally::kStructuralReruns);
        answered += (Answered(a) > 0 ? 1 : 0) + (Answered(b) > 0 ? 1 : 0);
    }
    const std::uint64_t refused = secure + parent + descend;
    ::testing::Test::RecordProperty("refused_secure", static_cast<int>(secure));
    ::testing::Test::RecordProperty("refused_parent", static_cast<int>(parent));
    ::testing::Test::RecordProperty("refused_descend", static_cast<int>(descend));
    ::testing::Test::RecordProperty("structural_reruns", static_cast<int>(reruns));
    ::testing::Test::RecordProperty("writers_answered_a_refusal", static_cast<int>(answered));
    if (spills && kAnsweredAfterASpill) {
        // The bug as observed: every refusal the race met reached a writer.
        EXPECT_EQ(reruns, 0u);
        EXPECT_EQ(answered, refused);
        return;
    }
    EXPECT_EQ(answered, 0u) << "a client was answered a refusal";
    EXPECT_GE(reruns, refused) << "a structural refusal was not re-run";
}

TEST(BtreeAcRootGrowthRerunRigTest, TwoCoresGrowingOneFreshTreeWithInlineRows) {
    RunTwoCores(/*spills=*/false);
}

TEST(BtreeAcRootGrowthRerunRigTest, TwoCoresGrowingOneFreshTreeWithSpilledRows) {
    RunTwoCores(/*spills=*/true);
}

}  // namespace
}  // namespace kds::server
