// `LOCK ADVISORY`, the statement (work order TXN-AC-001, S2 and S3;
// `docs/spec/txn.md` §5a): its syntax and each refusal's byte, who may ask and
// where, the answers, the wait and what ends it, and what ends a hold. The key
// at the table is `lock_table_test.cpp`'s, the statement over KWP
// `kwp_session_test.cpp`'s, two cores `advisory_lock_rig_test.cpp`'s.

#include <cstdint>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "kds/base/status.hpp"
#include "kds/exec/advisory_lock.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/role.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/lock_wait_log.hpp"
#include "kds/wire/error_registry.hpp"
#include "lock_family_fixture.hpp"

namespace kds::server {
namespace {

TEST(AdvisoryLockParseTest, ReadsTheKeyTheModeAndTheWait) {
    const auto read = [](std::string_view sql) {
        auto parsed = exec::ParseAdvisoryLock(sql, /*max_wait_ms=*/3000);
        EXPECT_TRUE(parsed.ok()) << sql << ": " << parsed.status().message();
        return parsed.ok() ? parsed.value() : exec::AdvisoryLockStmt{};
    };
    exec::AdvisoryLockStmt s = read("LOCK ADVISORY 1001,42");
    EXPECT_EQ(s.cls, 1001);
    EXPECT_EQ(s.id, 42);
    EXPECT_FALSE(s.shared);
    EXPECT_FALSE(s.if_available);
    EXPECT_FALSE(s.wait_ms.has_value());

    s = read("lock advisory\n-2147483648 , -9223372036854775808 shared if available ;");
    EXPECT_EQ(s.cls, INT32_MIN);
    EXPECT_EQ(s.id, INT64_MIN);
    EXPECT_TRUE(s.shared);
    EXPECT_TRUE(s.if_available);

    s = read("LOCK ADVISORY 2147483647, 9223372036854775807 EXCLUSIVE WAIT 3000 MS;");
    EXPECT_EQ(s.cls, INT32_MAX);
    EXPECT_EQ(s.id, INT64_MAX);
    EXPECT_FALSE(s.shared);
    EXPECT_EQ(s.wait_ms, 3000u);
    EXPECT_TRUE(read("LOCK ADVISORY 1, 2 SHARED").shared);
}

class AdvisoryLockTest : public LockFamilyTest {
protected:
    DispatchOutcome In(Session& session, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &session);
    }
    void Begin(Session& session, const std::string& how = "BEGIN") {
        ASSERT_EQ(In(session, how).response.rfind("BEGIN", 0), 0u);
    }
    void ExpectGranted(Session& session, const std::string& sql) {
        const DispatchOutcome out = In(session, sql);
        EXPECT_EQ(out.response, "LOCK ADVISORY") << sql;
        EXPECT_EQ(out.rows_affected, 1u) << sql;
    }
    void ExpectBusy(Session& session, const std::string& sql) {
        const DispatchOutcome out = In(session, sql);
        EXPECT_EQ(out.response, "LOCK ADVISORY BUSY") << sql;
        EXPECT_TRUE(out.status.ok()) << sql;
        EXPECT_EQ(out.rows_affected, 0u) << sql;
        EXPECT_FALSE(session.failed()) << "busy is an answer: " << sql;
    }
    // Refused with `code` at `byte`, the transaction as it was.
    void ExpectRefused(Session& session, const std::string& sql, StatusCode code,
                       std::size_t byte, std::string_view why) {
        const DispatchOutcome out = In(session, sql);
        EXPECT_EQ(out.status.code(), code) << sql << ": " << out.response;
        EXPECT_NE(out.response.find("(byte " + std::to_string(byte) + ")"), std::string::npos)
            << sql << ": " << out.response;
        EXPECT_NE(out.response.find(why), std::string::npos) << sql << ": " << out.response;
        EXPECT_FALSE(session.failed()) << sql;
    }
};

TEST_F(AdvisoryLockTest, AMalformedStatementIsRefusedAtItsByteAndFailsNothing) {
    Session s;
    Begin(s);
    struct Case {
        std::string sql;
        std::string_view at;  // the refused token's text; empty: the end
        StatusCode code;
        std::string_view why;
    };
    const Case cases[] = {
        {"LOCK ADVISORY", "", StatusCode::kInvalidArgument, "the class"},
        {"LOCK ADVISORY;", ";", StatusCode::kInvalidArgument, "the class"},
        {"LOCK ADVISORY 7", "", StatusCode::kInvalidArgument, "`,`"},
        {"LOCK ADVISORY 7 42", "42", StatusCode::kInvalidArgument, "`,`"},
        {"LOCK ADVISORY 7,", "", StatusCode::kInvalidArgument, "the id"},
        {"LOCK ADVISORY ?, 42", "?", StatusCode::kInvalidArgument, "the class"},
        {"LOCK ADVISORY 7, '42'", "'42'", StatusCode::kInvalidArgument, "the id"},
        {"LOCK ADVISORY 7, 4.2", "4.2", StatusCode::kInvalidArgument, "the id"},
        {"LOCK ADVISORY 7, NULL", "NULL", StatusCode::kInvalidArgument, "the id"},
        {"LOCK ADVISORY 2147483648, 1", "2147", StatusCode::kOutOfRange, "2147483647]"},
        {"LOCK ADVISORY -2147483649, 1", "-2147", StatusCode::kOutOfRange, "the class"},
        {"LOCK ADVISORY 7, 9223372036854775808", "9223", StatusCode::kOutOfRange, "the id"},
        {"LOCK ADVISORY 7, -9223372036854775809", "-9223", StatusCode::kOutOfRange, "the id"},
        {"LOCK ADVISORY 7, 42 NOWAIT", "NOWAIT", StatusCode::kInvalidArgument, "IF AVAILABLE"},
        {"LOCK ADVISORY 7, 42 SHARED EXCLUSIVE", "EXCLUSIVE", StatusCode::kInvalidArgument, ""},
        {"LOCK ADVISORY 7, 42 IF AVAILABLE SHARED", "SHARED", StatusCode::kInvalidArgument, ""},
        {"LOCK ADVISORY 7, 42 IF FREE", "FREE", StatusCode::kInvalidArgument, "AVAILABLE"},
        {"LOCK ADVISORY 7, 42 WAIT", "", StatusCode::kInvalidArgument, "milliseconds"},
        {"LOCK ADVISORY 7, 42 WAIT 30", "", StatusCode::kInvalidArgument, "MS"},
        {"LOCK ADVISORY 7, 42 WAIT 30 S", "S", StatusCode::kInvalidArgument, "MS"},
        {"LOCK ADVISORY 7, 42 WAIT 0 MS", "0", StatusCode::kOutOfRange, "IF AVAILABLE"},
        {"LOCK ADVISORY 7, 42 WAIT -1 MS", "-1", StatusCode::kOutOfRange, "[1, 60000]"},
        // Past the lifetime ceiling, and past what a number here can hold.
        {"LOCK ADVISORY 7, 42 WAIT 60001 MS", "60001", StatusCode::kOutOfRange,
         "txn_lifetime_ceiling_ms"},
        {"LOCK ADVISORY 7, 42 WAIT 99999999999999999999 MS", "99999999999999999999",
         StatusCode::kOutOfRange, "[1, 60000]"},
        {"LOCK ADVISORY 7, 42 WAIT 5 MS IF AVAILABLE", "IF", StatusCode::kInvalidArgument, ""},
        {"LOCK ADVISORY 7, 42; COMMIT", "COMMIT", StatusCode::kInvalidArgument, "the end"},
        {"UNLOCK ADVISORY 7, 42", "UNLOCK", StatusCode::kNotImplemented, "COMMIT or ROLLBACK"},
    };
    for (const Case& c : cases) {
        ExpectRefused(s, c.sql, c.code, c.at.empty() ? c.sql.size() : c.sql.rfind(c.at), c.why);
    }
    EXPECT_EQ(locks_->EntryCount(), 0u) << "a refused statement took a key";
    // The words are matched whole.
    EXPECT_EQ(In(s, "LOCK ADVISORYX 7, 42").response, "ERR unknown command");
    EXPECT_EQ(In(s, "COMMIT").response.rfind("COMMIT", 0), 0u);
}

TEST_F(AdvisoryLockTest, ItIsRefusedWhereNoTransactionCouldHoldItAndFailsNothing) {
    // R5: outside a transaction, in a READ ONLY one, and - until S3a -
    // under REPEATABLE READ, IF AVAILABLE included.
    Session s;
    ExpectRefused(s, "LOCK ADVISORY 7, 42", StatusCode::kNotImplemented, 0,
                  "outside a transaction");
    ExpectRefused(s, "LOCK ADVISORY 7, 42 IF AVAILABLE", StatusCode::kNotImplemented, 0,
                  "outside a transaction");
    EXPECT_FALSE(s.in_explicit_txn());

    Begin(s, "BEGIN READ ONLY");
    ExpectRefused(s, "LOCK ADVISORY 7, 42", StatusCode::kReadOnlyTransaction, 0, "READ ONLY");
    EXPECT_EQ(In(s, "COMMIT").response.rfind("COMMIT", 0), 0u);

    Begin(s, "BEGIN ISOLATION LEVEL REPEATABLE READ");
    ExpectRefused(s, "LOCK ADVISORY 7, 42 IF AVAILABLE", StatusCode::kNotImplemented, 0,
                  "REPEATABLE READ");
    EXPECT_EQ(In(s, "COMMIT").response.rfind("COMMIT", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
}

TEST_F(AdvisoryLockTest, ReadwriteMayAskAndReadonlyMayNot) {
    Session reader;
    reader.set_role(Role::kReadOnly);
    Session writer;
    writer.set_role(Role::kReadWrite);
    Begin(writer);
    ExpectGranted(writer, "LOCK ADVISORY 7, 42");
    for (const std::string verb : {"LOCK", "UNLOCK"}) {
        EXPECT_EQ(In(reader, verb + " ADVISORY 7, 42").response,
                  "ERR permission: " + verb +
                      " ADVISORY needs readwrite; this connection is readonly");
        // The statistics statement's rank is its own.
        EXPECT_EQ(In(writer, verb + " STATISTICS ON t").response.rfind(
                      "ERR permission: " + verb + " needs admin", 0),
                  0u);
    }
    EXPECT_EQ(In(writer, "ROLLBACK").response.rfind("ROLLBACK", 0), 0u);
}

TEST_F(AdvisoryLockTest, AHeldKeyIsBusyToOneAskAndRefusesTheOther) {
    Session a, b;
    Begin(a);
    Begin(b);
    ExpectGranted(a, "LOCK ADVISORY 7, 42");
    // Already covered: granted, and no second hold.
    ExpectGranted(a, "LOCK ADVISORY 7, 42 SHARED");
    ExpectGranted(a, "\n lock\tadvisory\n7,42 if available ;");
    EXPECT_EQ(a.transaction()->borrows().size(), 1u);

    ExpectBusy(b, "LOCK ADVISORY 7, 42 IF AVAILABLE");
    ExpectBusy(b, "LOCK ADVISORY 7, 42 SHARED IF AVAILABLE");
    EXPECT_EQ(b.transaction()->borrows().size(), 0u);
    ExpectGranted(b, "LOCK ADVISORY 7, 43");
    ExpectGranted(b, "LOCK ADVISORY 8, 42");

    const DispatchOutcome refused = In(b, "LOCK ADVISORY 7, 42");
    EXPECT_EQ(refused.status.code(), StatusCode::kTxnConflict) << refused.response;
    EXPECT_NE(refused.response.find("advisory lock 7, 42 is held by"), std::string::npos)
        << refused.response;
    EXPECT_TRUE(b.failed());
    // R4: a failed transaction keeps its locks until its ROLLBACK.
    ExpectBusy(a, "LOCK ADVISORY 7, 43 IF AVAILABLE");
    EXPECT_EQ(In(b, "ROLLBACK").response.rfind("ROLLBACK", 0), 0u);
    ExpectGranted(a, "LOCK ADVISORY 7, 43 IF AVAILABLE");

    EXPECT_EQ(In(a, "COMMIT").response.rfind("COMMIT", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
    Begin(b);
    ExpectGranted(b, "LOCK ADVISORY 7, 42");
    EXPECT_EQ(In(b, "ROLLBACK").response.rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
}

TEST_F(AdvisoryLockTest, SharedHoldersMeetAndAnUpgradeIsBusyWhileAnotherHolds) {
    Session a, b;
    Begin(a);
    Begin(b);
    ExpectGranted(a, "LOCK ADVISORY 7, 42 SHARED");
    ExpectGranted(b, "LOCK ADVISORY 7, 42 SHARED");
    ExpectBusy(a, "LOCK ADVISORY 7, 42 EXCLUSIVE IF AVAILABLE");
    EXPECT_EQ(In(b, "COMMIT").response.rfind("COMMIT", 0), 0u);
    // R3: a second entry beside the `S`, both given back at the decide.
    ExpectGranted(a, "LOCK ADVISORY 7, 42 EXCLUSIVE IF AVAILABLE");
    Begin(b);
    ExpectBusy(b, "LOCK ADVISORY 7, 42 SHARED IF AVAILABLE");
    EXPECT_EQ(In(a, "COMMIT").response.rfind("COMMIT", 0), 0u);
    ExpectGranted(b, "LOCK ADVISORY 7, 42 SHARED IF AVAILABLE");
    EXPECT_EQ(In(b, "COMMIT").response.rfind("COMMIT", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
}

// ---- The wait (S3) ---------------------------------------------------------

class AdvisoryWaitTest : public AdvisoryLockTest {
protected:
    static constexpr std::uint64_t kMs = 1'000'000;
    const txn::LockKey kKey = txn::LockKey::Advisory(7, 42);

    void SetUp() override {
        AdvisoryLockTest::SetUp();
        stats::LockWaitLog::ResetForTest();
        Begin(a);
        Begin(b);
        ExpectGranted(a, "LOCK ADVISORY 7, 42");
    }
    void TearDown() override {
        for (Session* s : {&a, &b, &c}) {
            if (s->in_explicit_txn()) End(*s, "ROLLBACK");
        }
        EXPECT_EQ(locks_->EntryCount(), 0u);
        EXPECT_EQ(locks_->WaitEdgeCount(), 0u);
        stats::LockWaitLog::ResetForTest();
        AdvisoryLockTest::TearDown();
    }
    void End(Session& session, const std::string& how) {
        EXPECT_EQ(In(session, how).response.rfind(how, 0), 0u);
    }
    Started Parked(const std::string& sql, Session& session) {
        Started s = Start(sql, session);
        Pump();
        EXPECT_FALSE(*s.done) << sql << " did not wait: " << s.out->response;
        return s;
    }
    // Ended, the transaction failed, and nothing of the wait left behind.
    void ExpectRefusedAfterItsWait(const Started& s, Session& session, StatusCode code,
                                   std::string_view why) {
        ASSERT_TRUE(*s.done) << *s.sql;
        EXPECT_EQ(s.out->status.code(), code) << s.out->response;
        EXPECT_NE(s.out->response.find(why), std::string::npos) << s.out->response;
        EXPECT_EQ(s.out->rows_affected, 0u);
        EXPECT_TRUE(session.failed()) << *s.sql;
        EXPECT_EQ(locks_->WaiterCount(kKey), 0u);
        EXPECT_EQ(locks_->WaitEdgeCount(), 0u);
    }
    std::string Outcomes() { return Local("SELECT outcome, waited_us FROM sys.lock_waits"); }

    Session a, b, c;
};

TEST_F(AdvisoryWaitTest, ABareAskIsGrantedAtTheHoldersDecide) {
    for (const std::string how : {"COMMIT", "ROLLBACK"}) {
        Started w = Parked("LOCK ADVISORY 7, 42", b);
        clock_.Advance(5 * kMs);
        End(a, how);
        Pump();
        ASSERT_TRUE(*w.done);
        EXPECT_EQ(w.out->response, "LOCK ADVISORY");
        EXPECT_EQ(w.out->rows_affected, 1u);
        EXPECT_FALSE(b.failed());
        EXPECT_EQ(locks_->WaitEdgeCount(), 0u);
        ExpectGranted(b, "LOCK ADVISORY 7, 42 IF AVAILABLE");
        // Back to `a` for the next round.
        End(b, "COMMIT");
        Begin(a);
        Begin(b);
        ExpectGranted(a, "LOCK ADVISORY 7, 42");
    }
    EXPECT_EQ(Outcomes(), "outcome,waited_us\\ngranted,5000\\ngranted,5000");
}

TEST_F(AdvisoryWaitTest, IfAvailableNeverParks) {
    EXPECT_EQ(RunAsync("LOCK ADVISORY 7, 42 IF AVAILABLE", b, /*turns=*/2).response,
              "LOCK ADVISORY BUSY");
    EXPECT_FALSE(b.failed());
    EXPECT_EQ(locks_->WaiterCount(kKey), 0u);
    EXPECT_EQ(Outcomes(), "outcome,waited_us");
}

TEST_F(AdvisoryWaitTest, TheBoundIsTheStatementsOwnAndReachingItIsATimeout) {
    // The setting's for a bare ask, whatever the fault net says; `WAIT`'s own.
    StatementLimits limits;
    limits.advisory_lock_wait_ns = 20 * kMs;
    dispatcher_->set_statement_limits(limits);
    dispatcher_->set_lock_wait_fault_net_ns(1);
    for (const auto& [sql, ms] : {std::pair<std::string, std::uint64_t>{"LOCK ADVISORY 7, 42", 20},
                                  {"LOCK ADVISORY 7, 42 SHARED WAIT 3000 MS", 3000}}) {
        Started w = Parked(sql, b);
        clock_.Advance(ms * kMs - 1);
        Pump();
        ASSERT_FALSE(*w.done) << sql << " ended before its bound: " << w.out->response;
        clock_.Advance(1);
        Pump();
        ExpectRefusedAfterItsWait(w, b, StatusCode::kTxnConflict,
                                  "advisory lock 7, 42 was not granted within " +
                                      std::to_string(ms) + " ms");
        End(b, "ROLLBACK");
        Begin(b);
    }
    EXPECT_EQ(Outcomes(), "outcome,waited_us\\ntimeout,20000\\ntimeout,3000000");
}

TEST_F(AdvisoryWaitTest, OneDeadlineCoversEveryAskOfTheStatement) {
    Started w = Parked("LOCK ADVISORY 7, 42 WAIT 100 MS", b);
    clock_.Advance(60 * kMs);
    // `c` takes the key between `b`'s wake and its ask: a wake is no grant.
    End(a, "COMMIT");
    Begin(c);
    ExpectGranted(c, "LOCK ADVISORY 7, 42");
    Pump();
    ASSERT_FALSE(*w.done) << w.out->response;
    clock_.Advance(40 * kMs);
    Pump();
    ExpectRefusedAfterItsWait(w, b, StatusCode::kTxnConflict, "within 100 ms");
}

TEST_F(AdvisoryWaitTest, ACancelEndsTheWaitAndFailsTheTransaction) {
    Started w = Parked("LOCK ADVISORY 7, 42 WAIT 60000 MS", b);
    clock_.Advance(kMs);
    b.RequestCancel();
    Pump();
    ExpectRefusedAfterItsWait(w, b, StatusCode::kCancelled, "cancelled");
    EXPECT_FALSE(b.TakeCancel()) << "one cancel, one statement";
    EXPECT_EQ(Outcomes(), "outcome,waited_us\\ncancelled,1000");
}

TEST_F(AdvisoryWaitTest, ACancelWinsOverAWakeThatCameWithIt) {
    Started w = Parked("LOCK ADVISORY 7, 42", b);
    End(a, "COMMIT");
    b.RequestCancel();
    Pump();
    ExpectRefusedAfterItsWait(w, b, StatusCode::kCancelled, "cancelled");
    EXPECT_EQ(b.transaction()->borrows().size(), 0u);
}

TEST_F(AdvisoryWaitTest, ACycleThroughARowAndAKeyHasOneVictimAtOnce) {
    // H6, whichever of the two waits closes it.
    ASSERT_EQ(Local("INSERT INTO t VALUES (1, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(In(b, "UPDATE t SET v = 1 WHERE id = 1").response, "UPDATED 1");
    Started key = Parked("LOCK ADVISORY 7, 42", b);
    Started row = Start("UPDATE t SET v = 2 WHERE id = 1", a);
    Pump();
    ASSERT_TRUE(*row.done) << "the row's waiter closed a cycle and parked";
    EXPECT_NE(row.out->response.find("deadlock"), std::string::npos) << row.out->response;
    EXPECT_FALSE(*key.done);
    End(a, "ROLLBACK");
    Pump();
    ASSERT_TRUE(*key.done);
    EXPECT_EQ(key.out->response, "LOCK ADVISORY");

    // Now `b` holds both. `a` holds another key and waits for the row.
    Begin(a);
    ExpectGranted(a, "LOCK ADVISORY 7, 43");
    row = Parked("UPDATE t SET v = 2 WHERE id = 1", a);
    key = Start("LOCK ADVISORY 7, 43", b);
    Pump();
    ASSERT_TRUE(*key.done) << "the key's waiter closed a cycle and parked";
    EXPECT_EQ(key.out->status.code(), StatusCode::kTxnConflict);
    EXPECT_NE(key.out->response.find("deadlock: this transaction waited for advisory lock 7, 43"),
              std::string::npos)
        << key.out->response;
    EXPECT_TRUE(b.failed());
    End(b, "ROLLBACK");
    Pump();
    EXPECT_EQ(row.out->response, "UPDATED 1");
}

TEST_F(AdvisoryWaitTest, TwoUpgradesOfOneKeyAreACycle) {
    End(a, "COMMIT");
    Begin(a);
    ExpectGranted(a, "LOCK ADVISORY 7, 42 SHARED");
    ExpectGranted(b, "LOCK ADVISORY 7, 42 SHARED");
    Started first = Parked("LOCK ADVISORY 7, 42", a);
    Started second = Start("LOCK ADVISORY 7, 42", b);
    Pump();
    ASSERT_TRUE(*second.done);
    EXPECT_NE(second.out->response.find("deadlock"), std::string::npos) << second.out->response;
    End(b, "ROLLBACK");
    Pump();
    ASSERT_TRUE(*first.done);
    EXPECT_EQ(first.out->response, "LOCK ADVISORY");
}

TEST_F(AdvisoryWaitTest, UnderWakeFirstAWaiterThatEndsPassesItsTurnOn) {
    locks_->SetWakePolicy(txn::LockWakePolicy::kFirst);
    Begin(c);
    Started first = Parked("LOCK ADVISORY 7, 42", b);
    Started second = Parked("LOCK ADVISORY 7, 42", c);
    // `b` is woken and cancelled in one turn: its wake must reach `c`.
    b.RequestCancel();
    End(a, "COMMIT");
    Pump();
    ASSERT_TRUE(*first.done);
    EXPECT_EQ(first.out->status.code(), StatusCode::kCancelled);
    ASSERT_TRUE(*second.done) << "the woken waiter's turn was lost";
    EXPECT_EQ(second.out->response, "LOCK ADVISORY");
}

TEST_F(AdvisoryWaitTest, TheViewShowsWhoHoldsAKeyAndHowManyWait) {
    // Q11: the class and the id with their signs, one row a holder and mode.
    ExpectGranted(a, "LOCK ADVISORY -1, -9223372036854775808 SHARED");
    ExpectGranted(b, "LOCK ADVISORY -1, -9223372036854775808 SHARED");
    Started w = Parked("LOCK ADVISORY 7, 42", b);
    const std::string id_a = std::to_string(a.transaction()->id());
    const std::string id_b = std::to_string(b.transaction()->id());
    EXPECT_EQ(Local("SELECT class, id, mode, holder_trx, waiters FROM sys.advisory_locks "
                    "ORDER BY class, holder_trx"),
              "class,id,mode,holder_trx,waiters"
              "\\n-1,-9223372036854775808,S," + id_a + ",0"
              "\\n-1,-9223372036854775808,S," + id_b + ",0"
              "\\n7,42,X," + id_a + ",1");
    // An engine lock is not one of them.
    ASSERT_EQ(In(a, "INSERT INTO t VALUES (9, 9)").response.rfind("INSERTED", 0), 0u);
    End(a, "COMMIT");
    Pump();
    EXPECT_TRUE(*w.done);
    End(b, "COMMIT");
    EXPECT_EQ(Local("SELECT id FROM sys.advisory_locks"), "id");
}

class AdvisoryLockCapTest : public AdvisoryLockTest {
protected:
    std::size_t LockCap() const override { return 1; }
};

TEST_F(AdvisoryLockCapTest, TheCapRefusesTheAskWithItsDetailAndFailsTheTransaction) {
    Session s;
    Begin(s);
    ExpectGranted(s, "LOCK ADVISORY 7, 1");
    const DispatchOutcome out = In(s, "LOCK ADVISORY 7, 2 IF AVAILABLE");
    EXPECT_EQ(out.status.code(), StatusCode::kResourceExhausted) << out.response;
    EXPECT_EQ(out.resource_detail, static_cast<std::uint16_t>(wire::ResourceDetail::kLockCap));
    EXPECT_EQ(dispatcher_->borrow_cap_stops(), 1u);
    EXPECT_TRUE(s.failed());
    EXPECT_EQ(In(s, "ROLLBACK").response.rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
}

}  // namespace
}  // namespace kds::server
