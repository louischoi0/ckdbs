// `LOCK ADVISORY`, the statement (work order TXN-AC-001, S2; `docs/spec/txn.md`
// §5a): its syntax and each refusal's byte, who may ask and where, the two
// answers, and what ends a hold. The key at the table is
// `lock_table_test.cpp`'s, the statement over KWP `kwp_session_test.cpp`'s.

#include <cstdint>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "kds/base/status.hpp"
#include "kds/exec/advisory_lock.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/role.hpp"
#include "kds/server/session.hpp"
#include "kds/wire/error_registry.hpp"
#include "lock_family_fixture.hpp"

namespace kds::server {
namespace {

TEST(AdvisoryLockParseTest, ReadsTheKeyTheModeAndTheWait) {
    const auto read = [](std::string_view sql) {
        auto parsed = exec::ParseAdvisoryLock(sql);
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
    EXPECT_EQ(s.wait_ms, 3000);
    EXPECT_EQ(s.wait_at, 56u);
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
        {"LOCK ADVISORY 7, 42 WAIT -1 MS", "-1", StatusCode::kOutOfRange, "at least 1"},
        {"LOCK ADVISORY 7, 42 WAIT 5 MS IF AVAILABLE", "IF", StatusCode::kInvalidArgument, ""},
        {"LOCK ADVISORY 7, 42; COMMIT", "COMMIT", StatusCode::kInvalidArgument, "the end"},
        // Read, and the wait not built: never accepted and not waited.
        {"LOCK ADVISORY 7, 42 WAIT 5 MS", "WAIT", StatusCode::kNotImplemented, "WAIT"},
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

TEST_F(AdvisoryLockTest, TheServedPathAnswersAHeldKeyAtOnce) {
    // No wake is asked for, so nothing parks and nothing is left behind.
    Session a, b;
    Begin(a);
    Begin(b);
    ExpectGranted(a, "LOCK ADVISORY 7, 42");
    EXPECT_EQ(RunAsync("LOCK ADVISORY 7, 42 IF AVAILABLE", b, /*turns=*/4).response,
              "LOCK ADVISORY BUSY");
    EXPECT_EQ(RunAsync("LOCK ADVISORY 7, 42", b, /*turns=*/4).status.code(),
              StatusCode::kTxnConflict);
    EXPECT_TRUE(b.failed());
    EXPECT_EQ(locks_->WaiterCount(txn::LockKey::Advisory(7, 42)), 0u);
    EXPECT_EQ(locks_->WaitEdgeCount(), 0u);
    EXPECT_EQ(In(b, "ROLLBACK").response.rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(In(a, "ROLLBACK").response.rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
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
