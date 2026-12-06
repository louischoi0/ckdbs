// **SCHED-AA-001-S4: a `CALL` body gives its core one turn at a statement
// boundary where a commit of that core is parked on a durability point the
// durable mark covers** (`call_yields_to_durable_commit`,
// `docs/spec/template.md` §4;
// `instructions/v3.6.0/workorder-sched-aa-001-what-a-woken-task-waits-for.md`
// Q4). Off, the default, a body is the one poll it was.
//
// The rig is not started: core 0's reactor is turned by hand from the test
// thread (`CoreRuntime::BeginTurns`, `Turn`; the drain hook that asks the
// writer for a parked commit's sync is `BeginTurns`'), and the log's sync is
// gated, so the one order the setting acts on is forced and not raced for -
// the call stands ahead of a parked commit in its core's queue, the commit's
// record is durable, and the call reaches a statement boundary before the
// commit's task is polled. The call gets there by a row another transaction
// holds: its wait's end dispatches it again, in the poll that precedes the
// commit's.

#include "two_core_rig.hpp"

#include <chrono>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "kds/base/contention.hpp"
#include "kds/base/current_core.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/session.hpp"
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

class CallCommitYieldRigTest : public ::testing::Test {
protected:
    struct Running {
        DispatchOutcome out;
        bool done = false;
    };

    void Open(bool yields) {
        TwoCoreRig::Options options;
        options.max_idle_block_ms = 0;  // a turn does not block
        options.gated_log_sync = true;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        {
            const CurrentCoreGuard as(0);
            rig_->core(0).BeginTurns();
        }
        d0().SetCallYieldsToDurableCommit(yields);
        Ok("CREATE TABLE accounts (id int64 PRIMARY KEY, balance int64) BTREE");
        Ok("CREATE TABLE log (id int64 PRIMARY KEY, v int64) BTREE");
        Ok("INSERT INTO accounts VALUES (1, 100), (2, 50)");
        // Statement 0 writes account 1 and carries from it, statement 1
        // writes the account a holder may hold, statement 2 reads the
        // carried value, and the body ends in a `SELECT` whose row is the
        // call's reply: what a call keeps across a turn is all here.
        Ok("CREATE TEMPLATE t (dst int64, amt int64) AS "
           "UPDATE accounts SET balance = balance - $amt WHERE id = 1 "
           "RETURNING balance INTO $left; "
           "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; "
           "INSERT INTO log (id, v) VALUES ($dst, $left); "
           "SELECT balance FROM accounts WHERE id = $dst; END");
        caller_.set_durability(wal::DurabilityClass::kRelaxed);
        holder_.set_durability(wal::DurabilityClass::kRelaxed);
        committer_.set_durability(wal::DurabilityClass::kGroup);
        yields_before_ = Yields();
    }

    CommandDispatcher& d0() { return rig_->core(0).dispatcher(); }
    CommandDispatcher& d1() { return rig_->core(1).dispatcher(); }

    static std::uint64_t Yields() { return Contention::Read().of(Tally::kCallCommitYields); }
    std::uint64_t YieldsTaken() const { return Yields() - yields_before_; }

    void Ok(const std::string& sql) {
        const std::string reply = d0().Dispatch(sql).response;
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }

    std::string Rows(const std::string& sql) {
        const std::string reply = d0().Dispatch(sql).response;
        const std::size_t at = reply.find("\\n");
        return at == std::string::npos ? std::string() : reply.substr(at + 2);
    }

    void Submit(const std::string& sql, Session& session, Running& run) {
        rig_->core(0).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground,
            RunOne(d0(), sql, &session, &run.out, &run.done)));
    }

    void Turn(int turns = 1) {
        for (int i = 0; i < turns; ++i) rig_->core(0).Turn();
    }

    // The whole call's reply: its last statement's one row, then its tag.
    static void ExpectWholeReply(const std::string& reply) {
        const std::string tail = "\\n80\\nCALLED t statements=4 rows=1,1,1,1";
        ASSERT_GE(reply.size(), tail.size()) << reply;
        EXPECT_EQ(reply.substr(reply.size() - tail.size()), tail) << reply;
    }

    void Hold(int account = 2) {
        ASSERT_EQ(d1().Dispatch("BEGIN", &holder_).response.rfind("ERR", 0), std::string::npos);
        ASSERT_EQ(d1().Dispatch("UPDATE accounts SET balance = balance + 0 WHERE id = " +
                                    std::to_string(account),
                                &holder_)
                      .response,
                  "UPDATED 1");
    }
    void LetGo() {
        ASSERT_EQ(d1().Dispatch("ROLLBACK", &holder_).response.rfind("ERR", 0), std::string::npos);
    }

    // The call, stopped at `statement` (0 or 1) on the row a holder holds.
    void StopTheCallAt(std::size_t statement, Running& call) {
        Hold(statement == 0 ? 1 : 2);
        Submit("CALL t(2, 30)", caller_, call);
        Turn(8);
        ASSERT_FALSE(call.done) << call.out.response;
        ASSERT_NE(caller_.template_call(), nullptr);
        ASSERT_EQ(caller_.template_call()->next, statement);
    }
    void StopTheCallAtStatementOne(Running& call) { StopTheCallAt(1, call); }

    // A `group` commit of core 0 parked behind the call in the core's queue,
    // its record durable or not, and its task not polled since.
    void ParkACommit(std::int64_t id, Running& commit, bool durable) {
        rig_->log_gate().Hold();
        Submit("INSERT INTO log (id, v) VALUES (" + std::to_string(id) + ", 1)", committer_,
               commit);
        Turn(4);
        ASSERT_FALSE(commit.done) << "the commit did not park: " << commit.out.response;
        const wal::Lsn lsn = commit.out.pending_lsn;
        ASSERT_NE(lsn, wal::kNoLsn);
        if (!durable) return;
        rig_->log_gate().Release();
        const auto deadline = std::chrono::steady_clock::now() + 10s;
        while (!rig_->wal().IsDurable(lsn) && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(1ms);
        }
        ASSERT_TRUE(rig_->wal().IsDurable(lsn)) << "the writer did not sync the commit";
    }

    void TurnUntil(const bool& done) {
        const auto deadline = std::chrono::steady_clock::now() + 10s;
        while (!done && std::chrono::steady_clock::now() < deadline) Turn();
        ASSERT_TRUE(done);
    }

    void TearDown() override {
        if (rig_ == nullptr) return;
        rig_->log_gate().Release();
        // The audit and the strict scopes `BeginTurns` installed are this
        // thread's.
        const CurrentCoreGuard as(0);
        rig_->core(0).EndTurns();
    }

    std::unique_ptr<TwoCoreRig> rig_;
    Session caller_;
    Session holder_;
    Session committer_;
    std::uint64_t yields_before_ = 0;
};

TEST_F(CallCommitYieldRigTest, ABodyGivesItsCoreToAParkedCommitThatIsDurable) {
    Open(/*yields=*/true);
    Running call;
    Running commit;
    StopTheCallAtStatementOne(call);
    ParkACommit(100, commit, /*durable=*/true);
    EXPECT_EQ(YieldsTaken(), 0u);

    // The holder's end dispatches the call again, ahead of the commit's
    // task: at statement 1's boundary it finds the commit and gives the
    // core, and the commit is answered in the round the call did not end in.
    LetGo();
    Turn();
    EXPECT_TRUE(commit.done) << "the parked commit was not resumed in the turn the call gave";
    EXPECT_EQ(commit.out.response.rfind("INSERTED", 0), 0u) << commit.out.response;
    EXPECT_FALSE(call.done) << call.out.response;
    ASSERT_NE(caller_.template_call(), nullptr);
    EXPECT_EQ(caller_.template_call()->next, 1u) << "the yield ran no statement";
    EXPECT_EQ(YieldsTaken(), 1u);

    // The call goes on from the statement it stood before, and is whole:
    // the value it carried before the turn is the one it wrote after it, and
    // its last statement's row is its reply.
    TurnUntil(call.done);
    ExpectWholeReply(call.out.response);
    EXPECT_EQ(call.out.rows_returned, 1u);
    EXPECT_EQ(caller_.template_call(), nullptr);
    EXPECT_FALSE(caller_.in_explicit_txn());
    EXPECT_EQ(YieldsTaken(), 1u);
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "70");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "80");
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 2"), "70");
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 100"), "1");
}

TEST_F(CallCommitYieldRigTest, ABodyYieldsBeforeItsFirstStatementToo) {
    Open(/*yields=*/true);
    Running call;
    Running commit;
    StopTheCallAt(0, call);
    ParkACommit(100, commit, /*durable=*/true);

    LetGo();
    Turn();
    EXPECT_TRUE(commit.done);
    EXPECT_FALSE(call.done) << call.out.response;
    ASSERT_NE(caller_.template_call(), nullptr);
    EXPECT_EQ(caller_.template_call()->next, 0u);
    EXPECT_EQ(YieldsTaken(), 1u);

    TurnUntil(call.done);
    ExpectWholeReply(call.out.response);
    EXPECT_EQ(YieldsTaken(), 1u);
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 2"), "70");
}

TEST_F(CallCommitYieldRigTest, OffABodyIsOnePollWhateverIsParked) {
    Open(/*yields=*/false);
    Running call;
    Running commit;
    StopTheCallAtStatementOne(call);
    ParkACommit(100, commit, /*durable=*/true);

    // The same order, the setting off: the call runs to its end in the poll
    // its wait ended in, and the commit is answered behind it.
    LetGo();
    Turn();
    EXPECT_TRUE(call.done);
    ExpectWholeReply(call.out.response);
    EXPECT_TRUE(commit.done);
    EXPECT_EQ(YieldsTaken(), 0u);
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "80");
}

TEST_F(CallCommitYieldRigTest, ABodyDoesNotYieldForACommitTheMarkDoesNotCover) {
    Open(/*yields=*/true);
    Running call;
    Running commit;
    StopTheCallAtStatementOne(call);
    ParkACommit(100, commit, /*durable=*/false);

    // Parked, and its sync still held: a turn would resume nothing.
    LetGo();
    Turn();
    EXPECT_TRUE(call.done);
    ExpectWholeReply(call.out.response);
    EXPECT_FALSE(commit.done);
    EXPECT_EQ(YieldsTaken(), 0u);

    rig_->log_gate().Release();
    TurnUntil(commit.done);
    EXPECT_EQ(commit.out.response.rfind("INSERTED", 0), 0u) << commit.out.response;
}

TEST_F(CallCommitYieldRigTest, ABodyYieldsOnceABoundary) {
    Open(/*yields=*/true);
    Running call;
    Running first;
    StopTheCallAtStatementOne(call);
    ParkACommit(100, first, /*durable=*/true);
    LetGo();
    Turn();
    ASSERT_TRUE(first.done);
    ASSERT_FALSE(call.done);
    ASSERT_EQ(YieldsTaken(), 1u);

    // The call stands before statement 1 again, on a second holder's row,
    // and a second commit parks and is durable behind it. The wait's end
    // brings the call to the boundary it already gave the core at: it runs
    // statement 1 there, and gives the core at the next boundary instead. A
    // body that yielded wherever a durable commit stood would still stand
    // before statement 1, and under a writer that syncs every round would
    // never pass it.
    Hold();
    Turn(4);
    ASSERT_FALSE(call.done) << call.out.response;
    ASSERT_EQ(caller_.template_call()->next, 1u);
    ASSERT_EQ(YieldsTaken(), 1u);
    Running second;
    ParkACommit(101, second, /*durable=*/true);
    LetGo();
    Turn();
    EXPECT_TRUE(second.done);
    EXPECT_FALSE(call.done) << call.out.response;
    ASSERT_NE(caller_.template_call(), nullptr);
    EXPECT_EQ(caller_.template_call()->next, 2u)
        << "the call gave its core twice at one boundary, or not at the next";
    EXPECT_EQ(YieldsTaken(), 2u);

    TurnUntil(call.done);
    ExpectWholeReply(call.out.response);
    EXPECT_EQ(YieldsTaken(), 2u);
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 2"), "70");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "70");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "80");
}

TEST_F(CallCommitYieldRigTest, ACancelAtTheYieldRollsTheCallBack) {
    Open(/*yields=*/true);
    Running call;
    Running commit;
    StopTheCallAtStatementOne(call);
    ParkACommit(100, commit, /*durable=*/true);
    LetGo();
    Turn();
    ASSERT_FALSE(call.done);
    ASSERT_EQ(YieldsTaken(), 1u);

    // Taken where a paused write's is (`protocol.md` §10): the call is
    // refused `Cancelled`, named as a refused body statement is, and nothing
    // it wrote before the yield stands.
    caller_.RequestCancel();
    TurnUntil(call.done);
    EXPECT_EQ(call.out.status.code(), StatusCode::kCancelled) << call.out.response;
    EXPECT_NE(call.out.response.find("template 't' statement 2"), std::string::npos)
        << call.out.response;
    EXPECT_NE(call.out.response.find("the call is rolled back"), std::string::npos)
        << call.out.response;
    EXPECT_FALSE(caller_.TakeCancel()) << "one cancel, one statement";
    EXPECT_EQ(caller_.template_call(), nullptr);
    EXPECT_FALSE(caller_.in_explicit_txn());
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "100");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "50");
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 2"), "");
    // The session is not left in a failed transaction.
    ExpectWholeReply(d0().Dispatch("CALL t(2, 30)", &caller_).response);
}

TEST_F(CallCommitYieldRigTest, ADispatchThatMayNotParkDoesNotYield) {
    Open(/*yields=*/true);
    Running commit;
    ParkACommit(100, commit, /*durable=*/true);

    // The synchronous entry has no turn to give: the body runs whole with a
    // durable commit parked on its core.
    ExpectWholeReply(d0().Dispatch("CALL t(2, 30)", &caller_).response);
    EXPECT_FALSE(commit.done);
    EXPECT_EQ(YieldsTaken(), 0u);
    TurnUntil(commit.done);
}

}  // namespace
}  // namespace kds::server
