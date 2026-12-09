// **TMPL-AB-001-S1, R1 and H6 (`[quiet-wrong]`): a kept definition's key is
// the template generation** (`instructions/v3.6.0/workorder-tmpl-ab-001-a-
// body-kept-compiled.md` §3, `tmpl-ab-001-s0-census.md` §3.3 and §3.4;
// `include/kds/exec/template_table.hpp`, `docs/spec/template.md` §6).
//
// Two things are read here, on two cores of one instance:
//
//   - **what does not move the generation**: a DDL that writes no
//     `sys.templates` row - on a neighbour of a bound relation, on a bound
//     relation itself, in a transaction that commits and in one that rolls
//     back - a tree's root growth and `WAYSTONE ON/OFF`. Each moves the
//     schema word, which was the definition's key before S1; the definition
//     and its parses stay kept and the next call reads no row;
//   - **what does**: each writer of a template's row, once it has returned
//     and whatever it answered, not from the DDL's answer - a `DROP
//     TEMPLATE` refused at its durability wait has written its row, and its
//     definition is not served again.
//
// The rig hands its cores no instance table, so each dispatcher keeps its
// own and one core's template DDL empties nothing of the other's
// (`TemplateTable::Clear`): the generation is all that tells the other core.
// `template_crash_test.cpp`'s `TemplateTwoCoreTest` carries the cells for a
// `REPLAN`, a `DROP` and a `DROP` and re-`CREATE` on another core.

#include "two_core_rig.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/server/session.hpp"
#include "kds/wal/durability.hpp"

namespace kds::server {
namespace {

bool Refused(const std::string& reply) { return reply.rfind("ERR", 0) == 0; }

void Ok(CommandDispatcher& d, const std::string& sql, Session* session = nullptr) {
    const std::string reply = d.Dispatch(sql, session).response;
    ASSERT_FALSE(Refused(reply)) << sql << " -> " << reply;
}

std::int64_t Balance(CommandDispatcher& d, int id) {
    const std::string rows =
        d.Dispatch("SELECT balance FROM accounts WHERE id = " + std::to_string(id)).response;
    const std::size_t at = rows.find("\\n");
    return at == std::string::npos ? -1 : std::stoll(rows.substr(at + 2));
}

void Schema(CommandDispatcher& d) {
    Ok(d, "CREATE TABLE accounts (id int64, balance int64) BTREE");
    Ok(d, "CREATE TABLE neighbour (id int64, v int64) BTREE");
    Ok(d, "INSERT INTO accounts VALUES (1, 100), (2, 50)");
}

constexpr const char* kPay =
    "CREATE TEMPLATE pay (k int64) AS "
    "UPDATE accounts SET balance = balance + 1 WHERE id = $k; END";

// Whether `sys.templates`, as `d`'s core reads it, says `pay` is kept with
// its one statement's parse.
bool PayIsKept(CommandDispatcher& d) {
    const std::string rows =
        d.Dispatch("SELECT name, kept, kept_parses FROM sys.templates").response;
    return rows.find("pay,1,1") != std::string::npos;
}

// H6's second half, for a definition and its parses: nothing that writes no
// template row drops them. Each step is run on core `ddl_core` and the call
// on core 1; the step moved the schema word, the generation stood, and the
// call was served from the table.
TEST(TemplateGenerationRigTest, WhatWritesNoTemplateRowLeavesADefinitionAndItsParsesKept) {
    auto opened = TwoCoreRig::Open();
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    TwoCoreRig& rig = *opened.value();
    CommandDispatcher& d0 = rig.core(0).dispatcher();
    CommandDispatcher& d1 = rig.core(1).dispatcher();
    catalog::Catalog& c1 = rig.core(1).catalog();
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        Ok(d0, kPay);
    }
    std::int64_t balance = 100;
    {
        CurrentCoreGuard as(1);
        Ok(d1, "CALL pay(1)");
        Ok(d1, "CALL pay(1)");
        balance += 2;
        ASSERT_EQ(Balance(d1, 1), balance);
        ASSERT_TRUE(PayIsKept(d1));
    }
    ASSERT_EQ(d1.template_table().fills(), 1u);
    ASSERT_EQ(d1.template_table().hits(), 1u);

    struct Step {
        std::string what;
        std::vector<std::string> sql;  // one session's statements, in order
    };
    // Every name a step makes carries its pass's suffix, so the pass on the
    // other core runs each step whole.
    const auto steps_of = [](const std::string& x) {
        std::vector<Step> steps = {
            {"a relation created",
             {"CREATE TABLE other" + x + " (id int64, v int64) BTREE SPARE 2"}},
            {"an index on a bound relation",
             {"CREATE INDEX accounts_balance" + x + " ON accounts (balance)"}},
            {"that index dropped", {"DROP INDEX accounts_balance" + x}},
            {"a neighbour's column added",
             {"ALTER TABLE other" + x + " ADD COLUMN w int64 NULL"}},
            {"a neighbour's column renamed",
             {"ALTER TABLE other" + x + " RENAME COLUMN v TO u"}},
            {"a neighbour renamed", {"ALTER TABLE other" + x + " RENAME TO another" + x}},
            {"a view created",
             {"CREATE VIEW rich" + x + " AS SELECT id FROM another" + x + " WHERE u >= 1"}},
            {"a view dropped", {"DROP VIEW rich" + x}},
            {"a namespace created", {"CREATE NAMESPACE app" + x}},
            {"a shape opted in", {"WAYSTONE ON SELECT u FROM another" + x + " WHERE id = 1"}},
            {"a shape opted out", {"WAYSTONE OFF SELECT u FROM another" + x + " WHERE id = 1"}},
            {"a DDL in a transaction that commits",
             {"BEGIN", "CREATE TABLE in_txn" + x + " (id int64, v int64) BTREE", "COMMIT"}},
            {"a DDL in a transaction that rolls back",
             {"BEGIN", "CREATE TABLE never" + x + " (id int64, v int64) BTREE", "ROLLBACK"}},
        };
        // A tree's root growth: ordinary DML that moves the schema word.
        Step growth{"a tree's root growth", {}};
        for (int batch = 0; batch < 6; ++batch) {
            std::string rows;
            for (int id = batch * 200 + 1; id <= (batch + 1) * 200; ++id) {
                rows += (rows.empty() ? "(" : ", (") + std::to_string(id) + ", 1)";
            }
            growth.sql.push_back("INSERT INTO another" + x + " (id, u) VALUES " + rows);
        }
        steps.push_back(std::move(growth));
        steps.push_back({"a relation dropped", {"DROP TABLE another" + x}});
        return steps;
    };

    std::uint64_t hits = 1;
    for (std::uint32_t ddl_core : {0u, 1u}) {
        for (const Step& step : steps_of(std::to_string(ddl_core))) {
            const std::string where = step.what + " on core " + std::to_string(ddl_core);
            const std::uint64_t word = c1.schema_word_now();
            const std::uint64_t generation = c1.template_generation_now();
            {
                CurrentCoreGuard as(ddl_core);
                CommandDispatcher& d = rig.core(ddl_core).dispatcher();
                Session session;
                for (const std::string& sql : step.sql) {
                    const std::string reply = d.Dispatch(sql, &session).response;
                    ASSERT_FALSE(Refused(reply)) << where << ": " << sql << " -> " << reply;
                }
            }
            EXPECT_NE(c1.schema_word_now(), word)
                << where << ": the step did not move the schema word, so it reads nothing";
            EXPECT_EQ(c1.template_generation_now(), generation) << where;
            CurrentCoreGuard as(1);
            EXPECT_TRUE(PayIsKept(d1)) << where;
            Ok(d1, "CALL pay(1)");
            ++balance;
            ++hits;
            EXPECT_EQ(Balance(d1, 1), balance) << where;
            EXPECT_EQ(d1.template_table().fills(), 1u) << where << ": the row was read again";
            EXPECT_EQ(d1.template_table().hits(), hits) << where;
        }
    }
}

// Each write of a template's row moves the generation, and nothing of the
// other core's table is served past it: registration of another name, a
// `REPLAN`, a `DROP`. Read on the core that did not run the DDL.
TEST(TemplateGenerationRigTest, EachWriteOfATemplatesRowMovesTheGeneration) {
    auto opened = TwoCoreRig::Open();
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    TwoCoreRig& rig = *opened.value();
    CommandDispatcher& d0 = rig.core(0).dispatcher();
    CommandDispatcher& d1 = rig.core(1).dispatcher();
    catalog::Catalog& c1 = rig.core(1).catalog();
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        Ok(d0, kPay);
    }
    std::uint64_t fills = 0;
    const auto served_after = [&](const std::string& ddl, bool still_there) {
        std::uint64_t generation = 0;
        {
            CurrentCoreGuard as(1);
            if (still_there || fills == 0) {
                Ok(d1, "CALL pay(1)");
                ASSERT_TRUE(PayIsKept(d1)) << ddl;
            }
            fills = d1.template_table().fills();
            generation = c1.template_generation_now();
        }
        {
            CurrentCoreGuard as(0);
            Ok(d0, ddl);
        }
        EXPECT_EQ(c1.template_generation_now(), generation + 1) << ddl;
        CurrentCoreGuard as(1);
        // The definition core 1 held is not what `sys.templates` reads kept.
        EXPECT_FALSE(PayIsKept(d1)) << ddl;
        const DispatchOutcome call = d1.Dispatch("CALL pay(1)");
        if (still_there) {
            EXPECT_FALSE(Refused(call.response)) << ddl << ": " << call.response;
            EXPECT_EQ(d1.template_table().fills(), fills + 1)
                << ddl << ": the call was served a definition read before the row's write";
        } else {
            EXPECT_EQ(call.status.code(), StatusCode::kNotFound) << ddl << ": " << call.response;
        }
    };
    served_after("CREATE TEMPLATE other () AS DELETE FROM neighbour; END", true);
    served_after("ALTER TEMPLATE pay REPLAN", true);
    served_after("DROP TEMPLATE other", true);
    served_after("DROP TEMPLATE pay", false);

    // **Whatever the row's writer answered**: a replace or a drop that fails
    // part-way has written, so the move does not wait on the writer's
    // status. Read on the one refusal a cell can force - a drop that finds
    // no row, which writes nothing and moves the generation all the same.
    const std::uint64_t generation = c1.template_generation_now();
    CurrentCoreGuard as(0);
    EXPECT_EQ(d0.Dispatch("DROP TEMPLATE pay").status.code(), StatusCode::kNotFound);
    EXPECT_EQ(c1.template_generation_now(), generation + 1);
}

// **From the write, not from the answer**: a `DROP TEMPLATE` whose log sync
// fails is refused, and its row is gone all the same - the write is not
// undone (`template.md` §3). The other core's kept definition is of a row
// that no longer stands and must not be served; a generation moved only
// where the DDL is answered would serve it here.
TEST(TemplateGenerationRigTest, ATemplateDdlRefusedAfterItsRowsWriteIsStillNotServedPast) {
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    auto opened = TwoCoreRig::Open(options);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    TwoCoreRig& rig = *opened.value();
    CommandDispatcher& d0 = rig.core(0).dispatcher();
    CommandDispatcher& d1 = rig.core(1).dispatcher();
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        // A body of reads: its call writes no record, so it still runs on a
        // log that has stopped.
        Ok(d0, "CREATE TEMPLATE peek (k int64) AS "
               "SELECT balance FROM accounts WHERE id = $k; END");
    }
    {
        CurrentCoreGuard as(1);
        Ok(d1, "CALL peek(1)");
        Ok(d1, "CALL peek(1)");
        ASSERT_EQ(d1.template_table().hits(), 1u);
    }
    const std::uint64_t generation = rig.core(1).catalog().template_generation_now();
    {
        CurrentCoreGuard as(0);
        rig.log_gate().FailSyncs();
        Session strict;
        strict.set_durability(wal::DurabilityClass::kStrict);
        const DispatchOutcome dropped = d0.Dispatch("DROP TEMPLATE peek", &strict);
        ASSERT_TRUE(Refused(dropped.response))
            << "the cell needs a DDL refused at its durability wait: " << dropped.response;
    }
    EXPECT_EQ(rig.core(1).catalog().template_generation_now(), generation + 1);
    CurrentCoreGuard as(1);
    const DispatchOutcome call = d1.Dispatch("CALL peek(1)");
    EXPECT_EQ(call.status.code(), StatusCode::kNotFound)
        << "a definition of a dropped row was served: " << call.response;
}

// **A call racing a template's replacement, for real**: core 0 drops `pay`
// and registers it again with another body, round after round, while core 1
// calls it. Round `r`'s body adds `r` to the balance, so what a call added
// names the body it ran. A call that began after round `r`'s `CREATE` was
// answered ran round `r`'s body or a later one, never an earlier: an
// earlier one is a definition served past its row's write (FQ-R4).
TEST(TemplateGenerationRigTest, ACallRacingAReplacementRunsNoBodyOlderThanTheLastAnswered) {
    auto opened = TwoCoreRig::Open();
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    TwoCoreRig& rig = *opened.value();
    CommandDispatcher& d0 = rig.core(0).dispatcher();
    CommandDispatcher& d1 = rig.core(1).dispatcher();
    const auto body = [](int round) {
        return "CREATE TEMPLATE pay (k int64) AS UPDATE accounts SET balance = balance + " +
               std::to_string(round) + " WHERE id = $k; END";
    };
    constexpr int kRounds = 150;
    std::atomic<int> answered{1};
    std::atomic<bool> stop{false};
    std::atomic<int> attempts{0};  // calls dispatched, whatever they answered
    std::atomic<int> calls{0};     // calls that ran a body
    std::atomic<int> stale{0};
    std::string first_stale;  // the caller's, read after its join
    {
        CurrentCoreGuard as(0);
        Schema(d0);
        Ok(d0, body(1));
    }
    std::thread caller([&] {
        CurrentCoreGuard as(1);
        Session session;
        session.set_durability(wal::DurabilityClass::kRelaxed);
        while (!stop.load(std::memory_order_acquire)) {
            const int began_after = answered.load(std::memory_order_acquire);
            const std::int64_t before = Balance(d1, 1);
            const DispatchOutcome call = d1.Dispatch("CALL pay(1)", &session);
            attempts.fetch_add(1, std::memory_order_release);
            // A refused call ran no body: `NotFound` between the two DDLs,
            // `TxnConflict` for a write that resolved before a template
            // DDL's move of the schema word (`Catalog::MemoIsCurrent`), or
            // whatever a loaded host refuses. It is rolled back whole.
            if (Refused(call.response)) continue;
            const std::int64_t after = Balance(d1, 1);
            if (before < 0 || after < 0) continue;  // a refused read reads nothing
            const std::int64_t ran = after - before;
            calls.fetch_add(1, std::memory_order_relaxed);
            if (ran < began_after || ran > kRounds) {
                if (stale.fetch_add(1, std::memory_order_relaxed) == 0) {
                    first_stale = "a call that began after round " + std::to_string(began_after) +
                                  " was answered added " + std::to_string(ran) + ": " +
                                  call.response;
                }
            }
        }
    });
    {
        CurrentCoreGuard as(0);
        Session session;
        session.set_durability(wal::DurabilityClass::kRelaxed);
        for (int round = 2; round <= kRounds; ++round) {
            const std::string dropped = d0.Dispatch("DROP TEMPLATE pay", &session).response;
            const std::string created = d0.Dispatch(body(round), &session).response;
            if (Refused(dropped) || Refused(created)) {
                ADD_FAILURE() << "round " << round << ": " << dropped << " / " << created;
                break;
            }
            answered.store(round, std::memory_order_release);
            // The caller gets a turn every round, so a starved thread makes
            // the cell slow and never empty.
            const int seen = attempts.load(std::memory_order_acquire);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (attempts.load(std::memory_order_acquire) == seen &&
                   std::chrono::steady_clock::now() < deadline) {
                std::this_thread::yield();
            }
        }
    }
    stop.store(true, std::memory_order_release);
    caller.join();
    EXPECT_EQ(stale.load(), 0) << first_stale;
    EXPECT_GT(calls.load(), 0) << "no call ran a body beside the replacements";
    // And once the race is over, the last body is the one a call runs.
    CurrentCoreGuard as(1);
    const std::int64_t before = Balance(d1, 1);
    Ok(d1, "CALL pay(1)");
    EXPECT_EQ(Balance(d1, 1) - before, kRounds);
}

}  // namespace
}  // namespace kds::server
