// **GB-S2, GB-R1 (`[quiet-wrong]`): a carried value is of a row the call
// holds** (`instructions/v3.6.0/workorder-gb-template-read-modify-write.md`
// §3.2, `docs/spec/template.md` §4a). One cell per source of a carried name
// - a locking read, an `UPDATE`'s `RETURNING`, an `INSERT`'s - each on two
// cores: the call runs on core 0 and stops, mid-body, on a row another
// transaction holds; a writer on core 1 of the row the call carried from
// does not finish before the call decides; and what the call wrote from the
// carried value is what it committed over.
//
// The rig is not started: each core's scheduler is turned by hand from the
// test thread, so the order - the call's carry, the writer's wait, the
// holder's end - is forced and not raced for. The idle block is short
// because nothing kicks a reactor the test thread turns.

#include "two_core_rig.hpp"

#include <chrono>
#include <string>

#include <gtest/gtest.h>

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

class TemplateCarriageRigTest : public ::testing::Test {
protected:
    struct Running {
        DispatchOutcome out;
        bool done = false;
    };

    void SetUp() override {
        TwoCoreRig::Options options;
        options.max_idle_block_ms = 10;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        Ok("CREATE TABLE accounts (id int64 PRIMARY KEY, balance int64) BTREE");
        Ok("CREATE TABLE log (id int64 PRIMARY KEY, v int64) BTREE");
        Ok("INSERT INTO accounts VALUES (1, 100), (2, 50)");
        for (Session* s : {&caller_, &writer_, &holder_}) {
            s->set_durability(wal::DurabilityClass::kRelaxed);
        }
        // Starving already (EN): the writer's loss to the call's commit is
        // re-run on the call's version and not handed back to a client.
        writer_.set_committed_after_view_losses(CommandDispatcher::kClaimFirstAfterLosses);
    }

    CommandDispatcher& d0() { return rig_->core(0).dispatcher(); }
    CommandDispatcher& d1() { return rig_->core(1).dispatcher(); }

    void Ok(const std::string& sql) {
        const std::string reply = d0().Dispatch(sql).response;
        ASSERT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }

    std::string Rows(const std::string& sql) {
        const std::string reply = d0().Dispatch(sql).response;
        const std::size_t at = reply.find("\\n");
        return at == std::string::npos ? std::string() : reply.substr(at + 2);
    }

    void Submit(int core, const std::string& sql, Session& session, Running& run) {
        rig_->core(core).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground,
            RunOne(rig_->core(core).dispatcher(), sql, &session, &run.out, &run.done)));
    }

    void Turn(int turns) {
        for (int i = 0; i < turns; ++i) {
            rig_->core(0).scheduler().RunOnce();
            rig_->core(1).scheduler().RunOnce();
        }
    }

    // The cell's one shape. `body` is a template `t (src, dst, amt)` whose
    // statement `stops_at` (0-based) writes account `dst`, which the holder
    // holds, after the body has carried from the row `writer_sql` writes.
    // Returns once the call and the writer have both ended; `writer` never
    // ended before the call did.
    void Drive(const std::string& body, std::size_t stops_at, const std::string& writer_sql,
               Running& call, Running& writer) {
        Ok("CREATE TEMPLATE t (src int64, dst int64, amt int64) AS " + body + " END");
        ASSERT_EQ(d1().Dispatch("BEGIN", &holder_).response.rfind("ERR", 0), std::string::npos);
        ASSERT_EQ(d1().Dispatch("UPDATE accounts SET balance = balance + 0 WHERE id = 2", &holder_)
                      .response,
                  "UPDATED 1");

        Submit(0, "CALL t(1, 2, 30)", caller_, call);
        Turn(8);
        ASSERT_FALSE(call.done) << "the call passed a row another transaction holds: "
                                << call.out.response;
        ASSERT_NE(caller_.template_call(), nullptr);
        ASSERT_EQ(caller_.template_call()->next, stops_at);
        for (const Session::TemplateCallRun::Carried& carried : caller_.template_call()->carried) {
            EXPECT_TRUE(carried.bound) << "the call stopped before it carried";
        }

        // The writer of the row the call carried from, on the other core.
        Submit(1, writer_sql, writer_, writer);
        Turn(8);
        EXPECT_FALSE(writer.done) << "GB-R1: a writer passed a row a carrying statement holds: "
                                  << writer.out.response;

        // The holder gives its row back unchanged, so the call's write of it
        // meets no version newer than its view.
        ASSERT_EQ(d1().Dispatch("ROLLBACK", &holder_).response.rfind("ERR", 0), std::string::npos);
        const auto deadline = std::chrono::steady_clock::now() + 10s;
        while (!(call.done && writer.done) && std::chrono::steady_clock::now() < deadline) {
            Turn(1);
            EXPECT_FALSE(writer.done && !call.done)
                << "GB-R1: the writer ended before the call decided: " << writer.out.response;
        }
        ASSERT_TRUE(call.done) << "the call did not end";
        ASSERT_TRUE(writer.done) << "the writer did not end";
        EXPECT_EQ(call.out.response.rfind("CALLED t statements=3", 0), 0u) << call.out.response;
        EXPECT_EQ(caller_.template_call(), nullptr);
    }

    std::unique_ptr<TwoCoreRig> rig_;
    Session caller_;
    Session writer_;
    Session holder_;
};

TEST_F(TemplateCarriageRigTest, AWriterWaitsForACallThatCarriedFromALockingRead) {
    // The call writes an absolute value computed from what it read: a writer
    // that passed the read's hold would be overwritten - a lost update under
    // two successes.
    Running call;
    Running writer;
    Drive("SELECT balance INTO $bal FROM accounts WHERE id = $src FOR UPDATE; "
          "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; "
          "UPDATE accounts SET balance = $bal - $amt WHERE id = $src;",
          /*stops_at=*/1, "UPDATE accounts SET balance = balance + 1000 WHERE id = 1", call,
          writer);
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "80");
    if (writer.out.response == "UPDATED 1") {
        // After the call: 100 - 30, then + 1000. 70 here is the lost update.
        EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "1070");
    } else {
        EXPECT_EQ(writer.out.status.code(), StatusCode::kTxnConflict) << writer.out.response;
        EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "70");
    }
}

TEST_F(TemplateCarriageRigTest, AWriterWaitsForACallThatCarriedFromAnUpdatesReturning) {
    // The log row holds the balance the update returned; at the call's
    // commit that is the account's balance, since no writer came between.
    Running call;
    Running writer;
    Drive("UPDATE accounts SET balance = balance - $amt WHERE id = $src "
          "RETURNING balance INTO $left; "
          "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; "
          "INSERT INTO log (id, v) VALUES ($src, $left);",
          /*stops_at=*/1, "UPDATE accounts SET balance = balance + 1000 WHERE id = 1", call,
          writer);
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 1"), "70");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "80");
    if (writer.out.response == "UPDATED 1") {
        EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "1070");
    } else {
        EXPECT_EQ(writer.out.status.code(), StatusCode::kTxnConflict) << writer.out.response;
        EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "70");
    }
}

TEST_F(TemplateCarriageRigTest, AWriterWaitsForACallThatCarriedFromAnInsertsReturning) {
    // The row the call inserted is the call's until it decides: a named
    // insert of its key waits, and is then refused by the committed row.
    Running call;
    Running writer;
    Drive("INSERT INTO log (id, v) VALUES ($src, $amt) RETURNING v INTO $v; "
          "UPDATE accounts SET balance = balance + $amt WHERE id = $dst; "
          "UPDATE accounts SET balance = balance - $v WHERE id = $src;",
          /*stops_at=*/1, "INSERT INTO log (id, v) VALUES (1, 5)", call, writer);
    EXPECT_EQ(writer.out.status.code(), StatusCode::kAlreadyExists) << writer.out.response;
    EXPECT_EQ(Rows("SELECT v FROM log WHERE id = 1"), "30");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 1"), "70");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "80");
}

// **TMPL-AA-001-S1, H2**: two calls of one district, one a core. The first
// claims the window's first order and deletes it, then stops on a row the
// holder holds; the second, on the other core, meets the undecided delete
// and waits rather than being refused. At the first's commit the second's
// re-run takes the next order: each order is delivered once, by one call,
// and neither call is refused for the race.
TEST_F(TemplateCarriageRigTest, TwoCallsOfOneWindowDeliverEachOfItsRowsOnce) {
    Ok("CREATE TABLE orders (id int64 PRIMARY KEY, v int64) BTREE");
    Ok("INSERT INTO orders VALUES (10, 1), (11, 2)");
    Ok("CREATE TEMPLATE deliver (lo int64, hi int64) AS "
       "SELECT id INTO $k FROM orders WHERE id >= $lo AND id <= $hi ORDER BY id LIMIT 1 "
       "FOR UPDATE; "
       "DELETE FROM orders WHERE id = $k; "
       "UPDATE accounts SET balance = balance + 1 WHERE id = 2; "
       "INSERT INTO log (id, v) VALUES ($k, 1); "
       "END");
    ASSERT_EQ(d1().Dispatch("BEGIN", &holder_).response.rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(d1().Dispatch("UPDATE accounts SET balance = balance + 0 WHERE id = 2", &holder_)
                  .response,
              "UPDATED 1");

    Running first;
    Submit(0, "CALL deliver(10, 19)", caller_, first);
    Turn(8);
    ASSERT_FALSE(first.done) << first.out.response;
    ASSERT_NE(caller_.template_call(), nullptr);
    ASSERT_EQ(caller_.template_call()->next, 2u) << "the first call stops at the held row";

    Running second;
    Submit(1, "CALL deliver(10, 19)", writer_, second);
    Turn(8);
    EXPECT_FALSE(second.done) << "H2: the second call passed the first's undecided delete: "
                              << second.out.response;

    ASSERT_EQ(d1().Dispatch("ROLLBACK", &holder_).response.rfind("ERR", 0), std::string::npos);
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while (!(first.done && second.done) && std::chrono::steady_clock::now() < deadline) Turn(1);
    ASSERT_TRUE(first.done && second.done);
    EXPECT_EQ(first.out.response, "CALLED deliver statements=4 rows=1,1,1,1");
    EXPECT_EQ(second.out.response, "CALLED deliver statements=4 rows=1,1,1,1");
    EXPECT_EQ(Rows("SELECT id FROM log"), "10\\n11");
    EXPECT_EQ(Rows("SELECT id FROM orders"), "");
    EXPECT_EQ(Rows("SELECT balance FROM accounts WHERE id = 2"), "52");
}

class WholeDeliveryRigTest : public TemplateCarriageRigTest,
                             public ::testing::WithParamInterface<const char*> {};
INSTANTIATE_TEST_SUITE_P(BtreeAndHeap, WholeDeliveryRigTest, ::testing::Values("BTREE", "HEAP"),
                         [](const auto& info) { return std::string(info.param); });

// TMPL-AA-001-S5: the whole Delivery as one template over the archive's
// schema (keys as its driver builds them: `d_key = w*100 + d`, `o_key =
// d_key*10^7 + o`, `ol_key = o_key*100 + n`), ten districts of five
// statements each. Two calls on two cores deliver each district's oldest
// new order once between them; a third finds every district empty and
// skips what it would have written.
TEST_P(WholeDeliveryRigTest, TheWholeDeliveryDeliversEachOrderOnceOnTwoCores) {
    const std::string kind = GetParam();
    Ok("CREATE TABLE oc_new_order (no_key int64 PRIMARY KEY, no_d_key int64, no_o_id int64) " +
       kind);
    Ok("CREATE TABLE oc_orders (o_key int64 PRIMARY KEY, o_c_key int64, o_carrier_id int64) " +
       kind);
    Ok("CREATE TABLE oc_order_line (ol_key int64 PRIMARY KEY, ol_amount int64, "
       "ol_delivery_d int64) " + kind);
    Ok("CREATE TABLE oc_customer (c_key int64 PRIMARY KEY, c_balance int64, "
       "c_delivery_cnt int64) " + kind);
    constexpr std::int64_t kW = 1;
    std::int64_t amounts = 0;
    for (std::int64_t d = 1; d <= 10; ++d) {
        const std::int64_t dk = kW * 100 + d;
        for (std::int64_t o = 1; o <= 2; ++o) {
            const std::int64_t ok = dk * 10'000'000 + o;
            const std::int64_t c = dk * 10 + o;
            Ok("INSERT INTO oc_new_order VALUES (" + std::to_string(ok) + ", " +
               std::to_string(dk) + ", " + std::to_string(o) + ")");
            Ok("INSERT INTO oc_orders VALUES (" + std::to_string(ok) + ", " + std::to_string(c) +
               ", 0)");
            Ok("INSERT INTO oc_customer VALUES (" + std::to_string(c) + ", 0, 0)");
            for (std::int64_t n = 1; n <= 3; ++n) {
                Ok("INSERT INTO oc_order_line VALUES (" + std::to_string(ok * 100 + n) + ", " +
                   std::to_string(d * n) + ", 0)");
                amounts += d * n;
            }
        }
    }
    std::string body = "CREATE TEMPLATE delivery (w int64, car int64) AS ";
    std::string rows_one;
    std::string rows_none;
    for (int d = 1; d <= 10; ++d) {
        const std::string n = std::to_string(d);
        const std::string lo = "$w * 1000000000 + " + n + "0000000";
        body += "SELECT no_key INTO $ok" + n + " OPTIONAL FROM oc_new_order WHERE no_key >= " +
                lo + " AND no_key <= " + lo + " + 9999999 ORDER BY no_key LIMIT 1 FOR UPDATE; " +
                "DELETE FROM oc_new_order WHERE no_key = $ok" + n + "; " +
                "UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok" + n +
                " RETURNING o_c_key INTO $c" + n + "; " +
                "UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $ok" + n +
                " * 100 AND ol_key <= $ok" + n + " * 100 + 99 RETURNING SUM(ol_amount) INTO $amt" +
                n + "; " +
                "UPDATE oc_customer SET c_balance = c_balance + $amt" + n +
                ", c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $c" + n + "; ";
        rows_one += std::string(d == 1 ? "" : ",") + "1,1,1,3,1";
        rows_none += std::string(d == 1 ? "" : ",") + "0,0,0,0,0";
    }
    Ok(body + "END");

    Running first;
    Running second;
    Submit(0, "CALL delivery(1, 7)", caller_, first);
    Submit(1, "CALL delivery(1, 8)", writer_, second);
    const auto deadline = std::chrono::steady_clock::now() + 20s;
    while (!(first.done && second.done) && std::chrono::steady_clock::now() < deadline) Turn(1);
    ASSERT_TRUE(first.done && second.done);
    const std::string delivered = "CALLED delivery statements=50 rows=" + rows_one;
    EXPECT_EQ(first.out.response, delivered);
    EXPECT_EQ(second.out.response, delivered);

    EXPECT_EQ(Rows("SELECT COUNT(*) FROM oc_new_order"), "0");
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM oc_orders WHERE o_carrier_id = 0"), "0");
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM oc_order_line WHERE ol_delivery_d = 3000000"), "60");
    // Each customer one delivery: no order delivered twice, none missed.
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM oc_customer WHERE c_delivery_cnt = 1"), "20");
    EXPECT_EQ(Rows("SELECT SUM(c_balance) FROM oc_customer"), std::to_string(amounts));
    // Each district's first order went to one carrier, its second to the other.
    EXPECT_EQ(Rows("SELECT COUNT(*) FROM oc_orders WHERE o_carrier_id = 7"), "10");

    Running third;
    Submit(0, "CALL delivery(1, 9)", caller_, third);
    const auto again = std::chrono::steady_clock::now() + 10s;
    while (!third.done && std::chrono::steady_clock::now() < again) Turn(1);
    ASSERT_TRUE(third.done);
    EXPECT_EQ(third.out.response, "CALLED delivery statements=50 rows=" + rows_none +
                                      " skipped=40");
}

}  // namespace
}  // namespace kds::server
