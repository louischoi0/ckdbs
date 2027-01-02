// **EN-S2: a READ COMMITTED writer that loses first-updater-wins to a
// committed writer is re-run once, claiming the row before its view**
// (`instructions/v3.5.0/workorder-en-two-core-cells.md` §2.2, `txn.md` §5).
//
// The window is forced, not raced for: the rig is not started, core 0's
// statement runs on its scheduler turned by hand from the test thread, and
// the seam after its write scope's view (`SetAfterWriteScopeForTest`) lands
// a whole autocommit statement of core 1's - claim, write, commit, release -
// before core 0's claim. That is the race `SetExprTwoCoreRigTest` loses
// about one run in five when its two reactors run at different speeds; here
// it is every run.
//
// What each cell pins (EN-R3, `[quiet-wrong]`): the re-run's answer is the
// newest committed version's, applied once; the re-run is the statement's
// one; `REPEATABLE READ` keeps its refusal.

#include "two_core_rig.hpp"

#include <chrono>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "kds/base/contention.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/session.hpp"
#include "kds/txn/instance_visibility.hpp"
#include "kds/wal/durability.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

sched::Coro RunOne(CommandDispatcher& d, std::string sql, Session* session, DispatchOutcome* out,
                   bool* done) {
    co_await d.DispatchAsync(sql, session, out);
    *done = true;
    co_return Status::OK();
}

class ClaimFirstRerunRigTest : public ::testing::Test {
protected:
    // The rig's options; a fixture whose statement parks between two turns
    // shortens the idle block (below).
    virtual TwoCoreRig::Options RigOptions() const { return {}; }

    void SetUp() override {
        auto opened = TwoCoreRig::Open(RigOptions());
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        ASSERT_EQ(d0().Dispatch("CREATE TABLE c (id int64, v int64) BTREE").response.substr(0, 3),
                  "CRE");
        ASSERT_EQ(d0().Dispatch("INSERT INTO c VALUES (1, 0)").response.substr(0, 8), "INSERTED");
        ASSERT_EQ(d0().Dispatch("INSERT INTO c VALUES (2, 0)").response.substr(0, 8), "INSERTED");
        loser_.set_durability(wal::DurabilityClass::kRelaxed);
        winner_.set_durability(wal::DurabilityClass::kRelaxed);
        // Starving already, so its next autocommit loss earns the re-run;
        // the cells below the threshold set their own.
        loser_.set_committed_after_view_losses(CommandDispatcher::kClaimFirstAfterLosses);
    }

    CommandDispatcher& d0() { return rig_->core(0).dispatcher(); }
    CommandDispatcher& d1() { return rig_->core(1).dispatcher(); }

    // Core 1 commits `winner_sql` inside core 0's next write scope, once.
    void LandOnce(std::string winner_sql) {
        d0().SetAfterWriteScopeForTest([this, sql = std::move(winner_sql)]() mutable {
            if (sql.empty()) return;
            winner_reply_ = d1().Dispatch(sql, &winner_).response;
            sql.clear();
        });
    }

    // `sql` on core 0, through `DispatchAsync`, the scheduler turned by hand.
    DispatchOutcome RunOnCore0(const std::string& sql, Session& session) {
        DispatchOutcome out;
        bool done = false;
        sched::Scheduler& s = rig_->core(0).scheduler();
        s.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                     RunOne(d0(), sql, &session, &out, &done)));
        const auto deadline = std::chrono::steady_clock::now() + 5s;
        while (!done && std::chrono::steady_clock::now() < deadline) s.RunOnce();
        EXPECT_TRUE(done) << sql << " did not finish";
        return out;
    }

    // The claim-first re-runs taken, process-wide (`Tally::kClaimFirstReruns`);
    // a cell reads a delta across what it drives.
    static std::uint64_t Reruns() { return Contention::Read().of(Tally::kClaimFirstReruns); }

    std::string Value(std::uint64_t id) {
        return d0().Dispatch("SELECT v FROM c WHERE id = " + std::to_string(id)).response;
    }

    std::unique_ptr<TwoCoreRig> rig_;
    Session loser_;
    Session winner_;
    std::string winner_reply_;
};

TEST_F(ClaimFirstRerunRigTest, AnAutocommitLoserIsRunAgainOnTheNewestVersion) {
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const std::uint64_t before = Reruns();

    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);

    ASSERT_EQ(winner_reply_, "UPDATED 1") << "the seam did not land core 1's commit";
    EXPECT_EQ(out.response, "UPDATED 1") << "the loser was refused, not run again";
    EXPECT_EQ(Reruns(), before + 1);
    // The re-run read the winner's version: 0 + 10 + 1. A re-run that read
    // its first view's version would leave 1, the winner's increment lost.
    EXPECT_EQ(Value(1), "v\\n11");
    EXPECT_EQ(Value(2), "v\\n0") << "the re-run wrote a row it did not name";
    // The re-run's transaction has decided, so it holds nothing: the next
    // writer of the row, on either core, is not refused by its claim.
    d0().SetAfterWriteScopeForTest(nullptr);
    EXPECT_EQ(d1().Dispatch("UPDATE c SET v = v + 1 WHERE id = 1", &winner_).response, "UPDATED 1")
        << "the re-run's claim outlived its transaction";
}

TEST_F(ClaimFirstRerunRigTest, BelowTheThresholdALossIsRefusedAndCounted) {
    // A loser that is not starving barges as before EN: refused, its loss
    // counted, no re-run; the loss that reaches the threshold is re-run.
    loser_.set_committed_after_view_losses(CommandDispatcher::kClaimFirstAfterLosses - 1);
    const std::uint64_t before = Reruns();
    for (int i = 0; i < 2; ++i) {
        LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
        const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
        ASSERT_EQ(winner_reply_, "UPDATED 1");
        if (i == 0) {
            EXPECT_EQ(out.response.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << out.response;
            EXPECT_EQ(Reruns(), before);
            EXPECT_EQ(loser_.committed_after_view_losses(),
                      CommandDispatcher::kClaimFirstAfterLosses);
        } else {
            EXPECT_EQ(out.response, "UPDATED 1");
            EXPECT_EQ(Reruns(), before + 1);
            EXPECT_EQ(loser_.committed_after_view_losses(), 0u) << "a write that ends well ends it";
        }
    }
    EXPECT_EQ(Value(1), "v\\n21");
}

TEST_F(ClaimFirstRerunRigTest, AnExplicitLoserIsRunAgainAtItsFirstLoss) {
    // Inside an explicit transaction the claim is already held, so the
    // re-run is taken at once and counts nothing: no threshold, no poison.
    loser_.set_committed_after_view_losses(0);
    ASSERT_EQ(d0().Dispatch("BEGIN ISOLATION LEVEL READ COMMITTED", &loser_).response.substr(0, 5),
              "BEGIN");
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_NE(loser_.state(), Session::State::kFailedTxn);
    EXPECT_EQ(loser_.committed_after_view_losses(), 0u);
    ASSERT_EQ(d0().Dispatch("COMMIT", &loser_).response.substr(0, 6), "COMMIT");
    EXPECT_EQ(Value(1), "v\\n11");
}

TEST_F(ClaimFirstRerunRigTest, AnExplicitReadCommittedLoserIsRunAgainInItsTransaction) {
    ASSERT_EQ(d0().Dispatch("BEGIN ISOLATION LEVEL READ COMMITTED", &loser_).response.substr(0, 5),
              "BEGIN");
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_NE(loser_.state(), Session::State::kFailedTxn);
    ASSERT_EQ(d0().Dispatch("COMMIT", &loser_).response.substr(0, 6), "COMMIT");
    EXPECT_EQ(Value(1), "v\\n11");
}

TEST_F(ClaimFirstRerunRigTest, RepeatableReadKeepsItsRefusal) {
    ASSERT_EQ(
        d0().Dispatch("BEGIN ISOLATION LEVEL REPEATABLE READ", &loser_).response.substr(0, 5),
        "BEGIN");
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << out.response;
    EXPECT_EQ(Reruns(), before);
    EXPECT_EQ(loser_.committed_after_view_losses(), CommandDispatcher::kClaimFirstAfterLosses)
        << "a repeatable-read loss is not counted";
    d0().Dispatch("ROLLBACK", &loser_);
    EXPECT_EQ(Value(1), "v\\n10");
}

TEST_F(ClaimFirstRerunRigTest, TheRerunHoldsTheRowBeforeItsView) {
    // Core 1 tries the row again inside the re-run's scope, after the
    // re-run's view. The re-run took the row's claim before that view, so
    // core 1 - synchronous, unable to wait - is the one refused, and the
    // re-run writes on the version its view sees. Without the claim first,
    // core 1 would commit again and the spent re-run would be refused.
    std::string second;
    int landed = 0;
    d0().SetAfterWriteScopeForTest([&] {
        ++landed;
        const std::string reply =
            d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
        (landed == 1 ? winner_reply_ : second) = reply;
    });
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    ASSERT_EQ(landed, 2);
    EXPECT_EQ(second.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << second;
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_EQ(Value(1), "v\\n11");
}

TEST_F(ClaimFirstRerunRigTest, TheRerunsViewIsMintedAfterItsClaim) {
    // Core 1 commits again inside the re-run's scope, after `Begin` minted
    // a view and before the claim. The re-run takes the claim and only then
    // mints the view it runs under, so it sees that commit too: 0 + 10 + 10
    // + 1. Running on `Begin`'s view, it would meet core 1's second commit
    // after that view and, its one re-run spent, be refused.
    int begun = 0;
    d0().SetAfterBeginForTest([&] {
        if (++begun == 2) d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_);
    });
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    ASSERT_EQ(begun, 2);
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_EQ(Value(1), "v\\n21");
}

TEST_F(ClaimFirstRerunRigTest, ARerunWhosePreClaimIsRefusedDoesNotSpendTheStatementsOne) {
    // Core 1 opens a transaction on the row inside the re-run's scope,
    // before its claim, so the pre-claim is refused; the transaction commits
    // after the scope opens, so the walk's claim is granted on a version
    // committed after the re-run's view. That re-run did not claim first,
    // so it gave the statement's one back, and a second re-run - claiming
    // first - answers: 0 + 10 + 100 + 1. The pre-claim's refused wake was
    // dropped at once (EN-S4's stall: a grant to the same transaction
    // erases it unflipped).
    Session holder;
    holder.set_durability(wal::DurabilityClass::kRelaxed);
    int begun = 0;
    d0().SetAfterBeginForTest([&] {
        if (++begun != 2) return;
        ASSERT_EQ(d1().Dispatch("BEGIN", &holder).response.substr(0, 5), "BEGIN");
        ASSERT_EQ(d1().Dispatch("UPDATE c SET v = v + 100 WHERE id = 1", &holder).response,
                  "UPDATED 1");
    });
    int landed = 0;
    d0().SetAfterWriteScopeForTest([&] {
        ++landed;
        if (landed == 1) {
            winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
        }
        if (landed == 2) d1().Dispatch("COMMIT", &holder);
    });
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    ASSERT_GE(landed, 2);
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_EQ(Reruns(), before + 2);
    EXPECT_EQ(Value(1), "v\\n111");
}

TEST_F(ClaimFirstRerunRigTest, ASecondCommittedRowAfterTheRerunIsItsAnswer) {
    // Row 1 is committed after the first run's view while it still meets
    // `v < 5`, so the first run is refused on it; before the re-run's claim
    // core 1 moves it out of the predicate, and after the re-run's view
    // commits row 2. The re-run has written nothing when it meets row 2 -
    // and its statement's one re-run spent, that refusal is the answer
    // rather than a second re-run.
    int landed = 0;
    d0().SetAfterWriteScopeForTest([&] {
        ++landed;
        if (landed == 1) {
            winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 1 WHERE id = 1", &winner_).response;
        }
        if (landed == 2) d1().Dispatch("UPDATE c SET v = v + 1 WHERE id = 2", &winner_);
    });
    int begun = 0;
    d0().SetAfterBeginForTest([&] {
        if (++begun == 2) d1().Dispatch("UPDATE c SET v = 10 WHERE id = 1", &winner_);
    });
    const std::uint64_t before = Reruns();
    const DispatchOutcome out =
        RunOnCore0("UPDATE c SET v = v + 1 WHERE id IN (1, 2) AND v < 5", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(landed, 2);
    EXPECT_EQ(out.response.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << out.response;
    EXPECT_NE(out.response.find("row id=2"), std::string::npos) << out.response;
    EXPECT_EQ(Reruns(), before + 1);
    EXPECT_EQ(Value(1), "v\\n10");
    EXPECT_EQ(Value(2), "v\\n1");
}

TEST_F(ClaimFirstRerunRigTest, EachStatementOfACallHasARerunOfItsOwn) {
    // 01-2: statement 1 loses on row 1 and is run again, statement 2 loses on
    // row 2. In a client's transaction each is a statement with its own
    // re-run, and a call's body is run as one is (`template.md` §4).
    ASSERT_EQ(d0().Dispatch("CREATE TEMPLATE both () AS UPDATE c SET v = v + 1 WHERE id = 1; "
                            "UPDATE c SET v = v + 1 WHERE id = 2; END")
                  .response.rfind("ERR", 0),
              std::string::npos);
    int scopes = 0;
    std::string second;
    d0().SetAfterWriteScopeForTest([&] {
        ++scopes;  // statement 1, its re-run, then statement 2
        if (scopes == 1) {
            winner_reply_ =
                d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
        }
        if (scopes == 3) {
            second = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 2", &winner_).response;
        }
    });
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("CALL both()", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    ASSERT_EQ(second, "UPDATED 1");
    EXPECT_NE(out.response.find("CALLED both"), std::string::npos) << out.response;
    EXPECT_EQ(Reruns(), before + 2);
    EXPECT_EQ(Value(1), "v\\n11");
    EXPECT_EQ(Value(2), "v\\n11");
}

TEST_F(ClaimFirstRerunRigTest, ARerunSpentOnAnotherCoreIsNotThisStatements) {
    // 05-6: statement ids are one core's. A session that spent the re-run of
    // core 1's statement N and then moved here may meet its own N.
    const std::uint64_t last = RunOnCore0("UPDATE c SET v = 0 WHERE id = 2", loser_).statement;
    loser_.set_claim_first_spent(last + 1);
    loser_.set_committed_after_view_losses(CommandDispatcher::kClaimFirstAfterLosses);
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.statement, last + 1);
    EXPECT_EQ(out.response, "UPDATED 1") << "another core's statement spent this one's re-run";
    EXPECT_EQ(Reruns(), before + 1);
}

TEST_F(ClaimFirstRerunRigTest, AReadCommittedLockingReadIsRunAgainToo) {
    // `SELECT ... FOR UPDATE` claims through the write's walk, so it meets
    // the same arm; no row has left before every row is claimed (DC-R4), and
    // the re-run returns the version its new view sees.
    ASSERT_EQ(d0().Dispatch("BEGIN ISOLATION LEVEL READ COMMITTED", &loser_).response.substr(0, 5),
              "BEGIN");
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("SELECT v FROM c WHERE id = 1 FOR UPDATE", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response, "v\\n10");
    EXPECT_EQ(Reruns(), before + 1);
    d0().Dispatch("ROLLBACK", &loser_);
}

TEST_F(ClaimFirstRerunRigTest, TheRerunIsTheStatementsOne) {
    // Core 1 commits inside the re-run's scope as well. The re-run claimed
    // row 1 before its view, so row 1 cannot conflict again; row 2, claimed
    // only by the walk, meets core 1's second commit, and the statement's
    // one re-run being spent, that refusal is the answer.
    int landed = 0;
    d0().SetAfterWriteScopeForTest([&] {
        ++landed;
        if (landed == 1) winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
        if (landed == 2) d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 2", &winner_);
    });
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id IN (1, 2)", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(landed, 2);
    EXPECT_EQ(out.response.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << out.response;
    EXPECT_NE(out.response.find("row id=2"), std::string::npos) << out.response;
    EXPECT_EQ(Reruns(), before + 1);
    EXPECT_EQ(Value(1), "v\\n10") << "the refused statement's write of row 1 was undone";
    EXPECT_EQ(Value(2), "v\\n10");
}

// ---- CR-S1: a marker over the lost commit is waited out ------------------
//
// Core 1's commit is acknowledged under a marker set before it on core 1's
// slot - another commit open across it, as a parked `strict` commit holds
// one (`instance_visibility.hpp`, BA-R1c) - so every mint caps below it until
// the marker lifts. Without the wait, the re-run's view is minted below the
// commit it lost to and it is refused on the same row, its one re-run spent.
//
// The marker is lifted from the test thread between two turns of core 0, so
// core 0's idle block is shortened to well inside the 1 s net: nothing kicks
// it while the test thread is the one turning it.
class ClaimFirstMarkerRigTest : public ClaimFirstRerunRigTest {
protected:
    TwoCoreRig::Options RigOptions() const override {
        TwoCoreRig::Options options;
        options.max_idle_block_ms = 10;
        return options;
    }
};

TEST_F(ClaimFirstMarkerRigTest, AMarkerOverTheLostCommitIsWaitedOutNotRefused) {
    std::optional<txn::InstanceVisibility::PendingCommit> marker;
    d0().SetAfterWriteScopeForTest([&] {
        if (!winner_reply_.empty()) return;
        marker.emplace(rig_->visibility(), 1);
        winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
    });
    const std::uint64_t reruns = Reruns();
    const std::uint64_t ceiling_waits = Contention::Read().of(Tally::kCeilingWaits);
    DispatchOutcome out;
    bool done = false;
    sched::Scheduler& s = rig_->core(0).scheduler();
    s.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                 RunOne(d0(), "UPDATE c SET v = v + 1 WHERE id = 1", &loser_,
                                        &out, &done)));
    // Turned for 200 ms - well inside the 1 s net - then the marker lifts.
    const auto parked = std::chrono::steady_clock::now() + 200ms;
    while (!done && std::chrono::steady_clock::now() < parked) s.RunOnce();
    ASSERT_FALSE(done) << "the statement did not wait for the ceiling: " << out.response;
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(Reruns(), reruns) << "re-run before the ceiling covered the lost commit";
    marker.reset();
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!done && std::chrono::steady_clock::now() < deadline) s.RunOnce();
    ASSERT_TRUE(done);
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_EQ(Reruns(), reruns + 1);
    EXPECT_EQ(Contention::Read().of(Tally::kCeilingWaits), ceiling_waits + 1);
    EXPECT_EQ(Value(1), "v\\n11");
}

TEST_F(ClaimFirstMarkerRigTest, AMarkerThatOutlivesTheNetIsTheRefusal) {
    // CR-R3: the wait shares the statement's fault net, and past it the
    // refusal is answered as before - retryable, nothing written.
    std::optional<txn::InstanceVisibility::PendingCommit> marker;
    d0().SetAfterWriteScopeForTest([&] {
        if (!winner_reply_.empty()) return;
        marker.emplace(rig_->visibility(), 1);
        winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
    });
    const std::uint64_t reruns = Reruns();
    const std::uint64_t ceiling_waits = Contention::Read().of(Tally::kCeilingWaits);
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << out.response;
    EXPECT_NE(out.response.find("no new snapshot covers"), std::string::npos) << out.response;
    EXPECT_EQ(Contention::Read().of(Tally::kCeilingWaits), ceiling_waits + 1)
        << "the refusal did not come from the ceiling wait";
    EXPECT_EQ(Reruns(), reruns);
    marker.reset();
    EXPECT_EQ(Value(1), "v\\n10");
}

// ---- CR-S2: inside an explicit transaction, and the census's statements ---

TEST_F(ClaimFirstMarkerRigTest, InsideAnExplicitTransactionTheWaitKeepsItsEarlierWrites) {
    // CR-R4: the transaction is left as if the statement had been sent once
    // after the commit it lost to was visible - its earlier write intact,
    // not failed, and its COMMIT committed.
    ASSERT_EQ(d0().Dispatch("BEGIN ISOLATION LEVEL READ COMMITTED", &loser_).response.substr(0, 5),
              "BEGIN");
    ASSERT_EQ(d0().Dispatch("UPDATE c SET v = 5 WHERE id = 2", &loser_).response, "UPDATED 1");
    std::optional<txn::InstanceVisibility::PendingCommit> marker;
    d0().SetAfterWriteScopeForTest([&] {
        if (!winner_reply_.empty()) return;
        marker.emplace(rig_->visibility(), 1);
        winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
    });
    const std::uint64_t reruns = Reruns();
    const std::uint64_t ceiling_waits = Contention::Read().of(Tally::kCeilingWaits);
    DispatchOutcome out;
    bool done = false;
    sched::Scheduler& s = rig_->core(0).scheduler();
    s.Submit(sched::MakeCoroTask(sched::SchedulingGroup::kForeground,
                                 RunOne(d0(), "UPDATE c SET v = v + 1 WHERE id = 1", &loser_,
                                        &out, &done)));
    const auto parked = std::chrono::steady_clock::now() + 200ms;
    while (!done && std::chrono::steady_clock::now() < parked) s.RunOnce();
    ASSERT_FALSE(done) << "the statement did not wait for the ceiling: " << out.response;
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(Reruns(), reruns) << "re-run before the ceiling covered the lost commit";
    marker.reset();
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!done && std::chrono::steady_clock::now() < deadline) s.RunOnce();
    ASSERT_TRUE(done);
    EXPECT_EQ(out.response, "UPDATED 1");
    EXPECT_EQ(Reruns(), reruns + 1);
    EXPECT_EQ(Contention::Read().of(Tally::kCeilingWaits), ceiling_waits + 1);
    EXPECT_NE(loser_.state(), Session::State::kFailedTxn);
    d0().SetAfterWriteScopeForTest(nullptr);
    ASSERT_EQ(d0().Dispatch("COMMIT", &loser_).response.substr(0, 6), "COMMIT");
    EXPECT_EQ(Value(1), "v\\n11");
    EXPECT_EQ(Value(2), "v\\n5") << "the transaction's earlier write was lost";
}

TEST_F(ClaimFirstMarkerRigTest, InsideAnExplicitTransactionTheNetFailsIt) {
    // CR-R3 inside a transaction: past the net the refusal is answered and
    // the transaction failed, as before CR.
    ASSERT_EQ(d0().Dispatch("BEGIN ISOLATION LEVEL READ COMMITTED", &loser_).response.substr(0, 5),
              "BEGIN");
    std::optional<txn::InstanceVisibility::PendingCommit> marker;
    d0().SetAfterWriteScopeForTest([&] {
        if (!winner_reply_.empty()) return;
        marker.emplace(rig_->visibility(), 1);
        winner_reply_ = d1().Dispatch("UPDATE c SET v = v + 10 WHERE id = 1", &winner_).response;
    });
    const std::uint64_t ceiling_waits = Contention::Read().of(Tally::kCeilingWaits);
    const DispatchOutcome out = RunOnCore0("UPDATE c SET v = v + 1 WHERE id = 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response.substr(0, 29), "ERR TXN_CONFLICT retryable=1 ") << out.response;
    EXPECT_NE(out.response.find("no new snapshot covers"), std::string::npos) << out.response;
    EXPECT_EQ(Contention::Read().of(Tally::kCeilingWaits), ceiling_waits + 1);
    EXPECT_EQ(loser_.state(), Session::State::kFailedTxn);
    marker.reset();
    d0().Dispatch("ROLLBACK", &loser_);
    EXPECT_EQ(Value(1), "v\\n10");
}

TEST_F(ClaimFirstRerunRigTest, ADeleteLoserIsRunAgainOnTheNewestVersion) {
    // CR-Q5: `DELETE` reaches the arm through the same row function.
    // Only the winner's version meets `v >= 1`: a re-run on the first view's
    // version would delete nothing.
    LandOnce("UPDATE c SET v = v + 1 WHERE id = 1");
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0("DELETE FROM c WHERE id = 1 AND v >= 1", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response, "DELETED 1");
    EXPECT_EQ(Reruns(), before + 1);
    EXPECT_EQ(Value(1), "v");
    EXPECT_EQ(Value(2), "v\\n0");
}

TEST_F(ClaimFirstRerunRigTest, ACallsStatementRunAgainReadsItsHolesAsItsFirstRunDid) {
    // `[quiet-wrong]`: a kept UPDATE's SET expressions stay the kept parse's
    // nodes, their holes read from the call's bound values
    // (`UpdateStmt::expr_holes`). The re-run types them again: over the
    // winner's version, with this call's values and no other's.
    ASSERT_EQ(d0().Dispatch("CREATE TEMPLATE scale (k int64, m int64, to_id int64) AS "
                            "UPDATE c SET v = v * $m + $m WHERE id = $k RETURNING v INTO $v; "
                            "INSERT INTO c VALUES ($to_id, $v * $m); END")
                  .response.rfind("ERR", 0),
              std::string::npos);
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const std::uint64_t before = Reruns();
    const std::uint64_t served = d0().template_parses_served();
    const DispatchOutcome out = RunOnCore0("CALL scale(1, 3, 7)", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1") << "the seam did not land core 1's commit";
    EXPECT_EQ(out.response, "CALLED scale statements=2 rows=1,1");
    EXPECT_EQ(Reruns(), before + 1);
    EXPECT_GT(d0().template_parses_served(), served + 1) << "a text parse answered";
    EXPECT_EQ(Value(1), "v\\n33");  // (0 + 10) * 3 + 3; 3 is the lost update
    EXPECT_EQ(Value(7), "v\\n99");  // what the re-run wrote is what it carried
    EXPECT_EQ(Value(2), "v\\n0");
}

TEST_F(ClaimFirstRerunRigTest, AnOnConflictUpdateArmLoserIsRunAgainOnTheNewestVersion) {
    // CR-Q5: `ON CONFLICT DO UPDATE`'s update arm runs as an `UPDATE`
    // (`UpdateParsed`), so a loss there is run again too, on the winner's
    // version: 0 + 10 + 1.
    LandOnce("UPDATE c SET v = v + 10 WHERE id = 1");
    const std::uint64_t before = Reruns();
    const DispatchOutcome out = RunOnCore0(
        "INSERT INTO c VALUES (1, 1) ON CONFLICT (id) DO UPDATE SET v = v + EXCLUDED.v", loser_);
    ASSERT_EQ(winner_reply_, "UPDATED 1");
    EXPECT_EQ(out.response.substr(0, 8), "INSERTED") << out.response;
    EXPECT_EQ(Reruns(), before + 1);
    EXPECT_EQ(Value(1), "v\\n11");
}

}  // namespace
}  // namespace kds::server
