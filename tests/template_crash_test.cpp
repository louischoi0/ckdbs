#include "file_rig_crash.hpp"

#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/server/expeditor.hpp"

// A templated transaction across a crash, and across two cores - FQ-S1
// (`instructions/v3.6.0/workorder-fq-templated-transaction.md`,
// `docs/spec/template.md`). A template is its `sys.templates` row, logged
// at `kNoTxnId` and replayed by redo, so a mount comes up with the template
// or without it, never half; and a call is one transaction, so a mount comes
// up with all of a call's writes or with none. Each crash cell cuts the log
// after every record its statement added and mounts each cut as a restart
// does.

namespace kds::server {
namespace {

using crash_rig::CutEverywhere;
using crash_rig::Ok;
using crash_rig::OpenFileRig;
using crash_rig::StartsWith;
using crash_rig::TempDir;

constexpr const char* kTransfer =
    "CREATE TEMPLATE transfer (src int64, dst int64, amt int64) AS "
    "UPDATE accounts SET balance = balance - $amt WHERE id = $src; "
    "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; "
    "INSERT INTO transfers (id, src, dst, amt) VALUES ($src, $src, $dst, $amt); "
    "END";

void Schema(CommandDispatcher& d) {
    Ok(d, "CREATE TABLE accounts (id int64, balance int64) BTREE");
    Ok(d, "CREATE TABLE transfers (id int64, src int64, dst int64, amt int64) BTREE");
    Ok(d, "INSERT INTO accounts VALUES (1, 100), (2, 50)");
}

std::int64_t Balance(CommandDispatcher& d, int id) {
    const std::string rows =
        d.Dispatch("SELECT balance FROM accounts WHERE id = " + std::to_string(id)).response;
    const std::size_t at = rows.find("\\n");
    return at == std::string::npos ? -1 : std::stoll(rows.substr(at + 2));
}

bool Registered(CommandDispatcher& d) {
    return d.Dispatch("SELECT name FROM sys.templates").response.find("transfer") !=
           std::string::npos;
}

TEST(TemplateCrashTest, ACreateCutAnywhereMountsWithTheTemplateWholeOrWithout) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Schema(d0);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, kTransfer);
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    bool last = false;
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool, const std::string& where) {
        CurrentCoreGuard as(0);
        CommandDispatcher& d = db.dispatcher();
        last = Registered(d);
        // The view and the call agree: a row the mount holds is a template
        // a call can run, whole.
        const std::string call = d.Dispatch("CALL transfer(1, 2, 30)").response;
        EXPECT_EQ(StartsWith(call, "CALLED transfer statements=3"), last) << where << ": " << call;
        EXPECT_EQ(Balance(d, 1), last ? 70 : 100) << where;
    });
    EXPECT_TRUE(last) << "the whole log did not carry the template";
}

TEST(TemplateCrashTest, ACallCutAnywhereIsAllOfItOrNoneOfIt) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Schema(d0);
        Ok(d0, kTransfer);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, "CALL transfer(1, 2, 30)");
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    bool whole_at_last = false;
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool committed,
                                                const std::string& where) {
        CurrentCoreGuard as(0);
        CommandDispatcher& d = db.dispatcher();
        const std::int64_t from = Balance(d, 1);
        const std::int64_t to = Balance(d, 2);
        const bool moved =
            d.Dispatch("SELECT amt FROM transfers WHERE id = 1").response.find("\\n30") !=
            std::string::npos;
        const bool whole = from == 70 && to == 80 && moved;
        const bool none = from == 100 && to == 50 && !moved;
        EXPECT_TRUE(whole || none) << where << ": " << from << ", " << to << ", row=" << moved;
        EXPECT_EQ(whole, committed) << where;
        // The template itself was in the data file before the call.
        EXPECT_TRUE(Registered(d)) << where;
        whole_at_last = whole;
    });
    EXPECT_TRUE(whole_at_last) << "the whole log did not carry the call";
}

// GB-S2: a call that carries - a locking read's value, a guard over it, two
// writes' `RETURNING` values written on into two more rows - cut after every
// record it logs. A carried value is the call's memory and no record: a
// mount holds every row the call wrote, each holding the value the call
// carried into it, or none of them.
TEST(TemplateCrashTest, ACarryingCallCutAnywhereIsAllOfItOrNoneOfIt) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Schema(d0);
        Ok(d0, "CREATE TABLE ledger (id int64 PRIMARY KEY, account int64, delta int64, "
               "balance_after int64) HEAP");
        Ok(d0, "CREATE TEMPLATE carry (src int64, dst int64, amt int64) AS "
               "SELECT balance INTO $bal FROM accounts WHERE id = $src FOR UPDATE; "
               "CHECK ($bal >= $amt); "
               "UPDATE accounts SET balance = balance - $amt WHERE id = $src "
               "RETURNING balance INTO $src_after; "
               "UPDATE accounts SET balance = balance + $amt WHERE id = $dst "
               "RETURNING balance INTO $dst_after; "
               "INSERT INTO ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, "
               "$src_after); "
               "INSERT INTO ledger (account, delta, balance_after) VALUES ($dst, $bal, "
               "$dst_after); "
               "END");
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, "CALL carry(1, 2, 30)");
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    bool whole_at_last = false;
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool committed,
                                                const std::string& where) {
        CurrentCoreGuard as(0);
        CommandDispatcher& d = db.dispatcher();
        const std::int64_t from = Balance(d, 1);
        const std::int64_t to = Balance(d, 2);
        const std::string ledger =
            d.Dispatch("SELECT account, delta, balance_after FROM ledger ORDER BY account")
                .response;
        const std::size_t at = ledger.find("\\n");
        const std::string rows = at == std::string::npos ? std::string() : ledger.substr(at + 2);
        // The second ledger row's delta is the balance the read held: 100.
        const bool whole = from == 70 && to == 80 && rows == "1,-30,70\\n2,100,80";
        const bool none = from == 100 && to == 50 && rows.empty();
        EXPECT_TRUE(whole || none) << where << ": " << from << ", " << to << ", " << ledger;
        EXPECT_EQ(whole, committed) << where;
        whole_at_last = whole;
    });
    EXPECT_TRUE(whole_at_last) << "the whole log did not carry the call";
}

TEST(TemplateCrashTest, ADropCutAnywhereMountsWithTheTemplateOrWithout) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Schema(d0);
        Ok(d0, kTransfer);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, "DROP TEMPLATE transfer");
        // Something after the drop for its cuts to land past.
        Ok(d0, "INSERT INTO accounts VALUES (3, 0)");
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    bool last = true;
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool, const std::string& where) {
        CurrentCoreGuard as(0);
        CommandDispatcher& d = db.dispatcher();
        last = Registered(d);
        const std::string call = d.Dispatch("CALL transfer(1, 2, 30)").response;
        EXPECT_EQ(StartsWith(call, "CALLED transfer"), last) << where << ": " << call;
        // Gone, the relations it named are free again.
        if (!last) EXPECT_TRUE(StartsWith(d.Dispatch("DROP TABLE transfers").response, "DROPPED"));
    });
    EXPECT_FALSE(last) << "the whole log did not carry the drop";
}

// GB-S3: `ALTER TEMPLATE ... REPLAN` writes the new row and then removes the
// old one, so a cut between the two leaves both and the newest is the
// template. A mount comes up with the plans before or the plans after, one
// row to a reader either way, and a template a call can run.
TEST(TemplateCrashTest, AReplanCutAnywhereMountsWithThePlansBeforeOrAfter) {
    constexpr const char* kBefore = "transfer,1,1 registration PLAN (ACCESS accounts TUPLE_KEY); "
                                    "2 registration PLAN (ACCESS accounts TUPLE_KEY)";
    constexpr const char* kAfter = "transfer,2,1 registration PLAN (ACCESS accounts TUPLE_KEY); "
                                   "2 admin PLAN (ACCESS accounts SCAN)";
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        Schema(d0);
        Ok(d0, kTransfer);
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d0, "ALTER TEMPLATE transfer REPLAN STATEMENT 2 PLAN (ACCESS accounts SCAN)");
        // Something after the replan for its cuts to land past.
        Ok(d0, "INSERT INTO accounts VALUES (3, 0)");
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    bool last = false;
    CutEverywhere(before.path, after.path, [&](Expeditor& db, bool, const std::string& where) {
        CurrentCoreGuard as(0);
        CommandDispatcher& d = db.dispatcher();
        const std::string listed =
            d.Dispatch("SELECT name, revision, plans FROM sys.templates").response;
        const std::string rows = listed.substr(listed.find("\\n") + 2);
        last = rows == kAfter;
        EXPECT_TRUE(rows == kBefore || rows == kAfter) << where << ": " << listed;
        const std::string call = d.Dispatch("CALL transfer(1, 2, 30)").response;
        EXPECT_EQ(call, "CALLED transfer statements=3 rows=1,1,1") << where;
        EXPECT_EQ(Balance(d, 1), 70) << where;
        EXPECT_EQ(Balance(d, 2), 80) << where;
        // One row answers the name's drop, whichever the cut left.
        EXPECT_EQ(d.Dispatch("DROP TEMPLATE transfer").response, "DROPPED TEMPLATE name=transfer")
            << where;
        EXPECT_FALSE(Registered(d)) << where;
    });
    EXPECT_TRUE(last) << "the whole log did not carry the replan";
}

// GB-S3 across cores: a plan set on one core is the plan the other's next
// call runs under - the template generation moved, so the definition it had
// kept is not served.
TEST(TemplateTwoCoreTest, APlanSetOnOneCoreIsWhatTheOthersNextCallRunsUnder) {
    auto rig = OpenFileRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        Ok(d0, "CREATE TEMPLATE pay (k int64) AS "
               "UPDATE accounts SET balance = balance + 1 WHERE id = $k; END");
    }
    {
        CurrentCoreGuard as(1);
        Ok(d1, "CALL pay(1)");
        Ok(d1, "CALL pay(1)");
        EXPECT_EQ(Balance(d1, 1), 102);
    }
    {
        // A STRICT pin the statement cannot meet: the observable of the
        // clause in force.
        CurrentCoreGuard as(0);
        Ok(d0, "ALTER TEMPLATE pay REPLAN STATEMENT 1 PLAN STRICT (ACCESS accounts INDEX)");
    }
    {
        CurrentCoreGuard as(1);
        const DispatchOutcome unmet = d1.Dispatch("CALL pay(1)");
        EXPECT_EQ(unmet.status.code(), StatusCode::kPlanUnmet) << unmet.response;
        EXPECT_EQ(Balance(d1, 1), 102);
    }
    {
        CurrentCoreGuard as(0);
        Ok(d0, "ALTER TEMPLATE pay REPLAN");
    }
    CurrentCoreGuard as(1);
    Ok(d1, "CALL pay(1)");
    EXPECT_EQ(Balance(d1, 1), 103);
    const std::string listed =
        d1.Dispatch("SELECT name, revision, plans FROM sys.templates").response;
    EXPECT_NE(listed.find("pay,3,1 replan PLAN (ACCESS accounts TUPLE_KEY)"), std::string::npos)
        << listed;
}

// One relation for the instance, read where the statement runs: a template
// registered on one core is called, held and dropped on the other with no
// core told of it.
TEST(TemplateTwoCoreTest, ATemplateRegisteredOnOneCoreIsCalledAndDroppedOnTheOther) {
    auto rig = OpenFileRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        Ok(d0, kTransfer);
    }
    {
        CurrentCoreGuard as(1);
        EXPECT_EQ(d1.Dispatch("CALL transfer(1, 2, 30)").response,
                  "CALLED transfer statements=3 rows=1,1,1");
        const std::string held = d1.Dispatch("DROP TABLE accounts").response;
        EXPECT_NE(held.find("template 'transfer' is bound to it"), std::string::npos) << held;
    }
    {
        CurrentCoreGuard as(0);
        EXPECT_EQ(Balance(d0, 1), 70);
        EXPECT_EQ(Balance(d0, 2), 80);
        EXPECT_EQ(d0.Dispatch("CALL transfer(2, 1, 5)").response,
                  "CALLED transfer statements=3 rows=1,1,1");
    }
    {
        CurrentCoreGuard as(1);
        EXPECT_EQ(d1.Dispatch("DROP TEMPLATE transfer").response,
                  "DROPPED TEMPLATE name=transfer");
    }
    CurrentCoreGuard as(0);
    EXPECT_EQ(d0.Dispatch("CALL transfer(1, 2, 1)").status.code(), StatusCode::kNotFound);
    EXPECT_TRUE(StartsWith(d0.Dispatch(kTransfer).response, "CREATED TEMPLATE"));
}

// FQ-R4 across cores, `[quiet-wrong]`: a definition one core's calls were
// served is not served once another core has dropped the template or
// registered the name again - the template generation the entry was read
// under has moved for the instance.
TEST(TemplateTwoCoreTest, ATemplateReplacedOnOneCoreIsNotServedFromTheTableOnTheOther) {
    auto rig = OpenFileRig();
    ASSERT_NE(rig, nullptr);
    CommandDispatcher& d0 = rig->core(0).dispatcher();
    CommandDispatcher& d1 = rig->core(1).dispatcher();
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        Ok(d0, "CREATE TEMPLATE pay (k int64) AS "
               "UPDATE accounts SET balance = balance + 1 WHERE id = $k; END");
    }
    // This rig hands its cores no instance table, so each dispatcher keeps
    // its own and core 0's DDL clears nothing of core 1's: the generation is
    // all that tells core 1.
    ASSERT_NE(&d0.template_table(), &d1.template_table());
    const std::uint64_t before = rig->core(1).catalog().template_generation_now();
    std::shared_ptr<const exec::KeptTemplate> old_body;
    {
        CurrentCoreGuard as(1);
        Ok(d1, "CALL pay(1)");
        Ok(d1, "CALL pay(1)");
        EXPECT_EQ(Balance(d1, 1), 102);
        EXPECT_GE(d1.template_table().hits(), 1u) << "the second call read the row again";
        old_body = d1.template_table().Find("pay", before);
        ASSERT_NE(old_body, nullptr);
    }
    {
        CurrentCoreGuard as(0);
        Ok(d0, "DROP TEMPLATE pay");
    }
    {
        CurrentCoreGuard as(1);
        EXPECT_EQ(d1.Dispatch("CALL pay(1)").status.code(), StatusCode::kNotFound);
    }
    {
        CurrentCoreGuard as(0);
        Ok(d0, "CREATE TEMPLATE pay (k int64) AS "
               "UPDATE accounts SET balance = balance + 100 WHERE id = $k; END");
    }
    CurrentCoreGuard as(1);
    // **A fill that lost the race**: the old definition installed after the
    // DDL, under the generation it was read under. Only the generation keeps
    // it from being served - a table that compared none would run the
    // dropped body here.
    EXPECT_EQ(rig->core(1).catalog().template_generation_now(), before + 2);
    d1.template_table().Keep(old_body);
    Ok(d1, "CALL pay(1)");
    EXPECT_EQ(Balance(d1, 1), 202);
    Ok(d1, "CALL pay(1)");
    EXPECT_EQ(Balance(d1, 1), 302);
}

}  // namespace
}  // namespace kds::server
