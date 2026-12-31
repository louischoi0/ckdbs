// `LOCK ADVISORY` across two cores (work order TXN-AC-001, S3 and S3a;
// `docs/spec/txn.md` §5a): the statement after a grant sees what the key's
// previous holders committed, whatever another core's commit is doing to the
// snapshot ceiling (H2), and a wait on another core's holder ends by its
// release, its bound, a cancel or a cycle (H5, H6).

#include "two_core_rig.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/session.hpp"
#include "kds/wal/durability.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;

bool StartsWith(const std::string& reply, std::string_view prefix) {
    return reply.rfind(prefix, 0) == 0;
}

// A session's statements on one reactor, in order, each held until `go` counts
// past it. With `last_sync` the last runs through `Dispatch`, the path the
// lifetime sweep and a closing connection roll back through.
struct Script {
    std::vector<std::string> lines;
    bool last_sync = false;
    Session session{};
    std::vector<DispatchOutcome> outs{};
    std::function<bool()> may_go{};
    std::atomic<std::size_t> go{0};
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        s.may_go = [&s, i] { return s.go.load(std::memory_order_acquire) > i; };
        {
            sched::WaitScope rig_idle(stats::WaitEvent::kIdleClient);
            co_await sched::WaitUntil{&s.may_go};
        }
        if (s.last_sync && i + 1 == s.lines.size()) {
            s.outs[i] = d.Dispatch(s.lines[i], &s.session);
        } else {
            co_await d.DispatchAsync(s.lines[i], &s.session, &s.outs[i]);
        }
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

std::string Reply(const Script& s, std::size_t i) {
    return s.done.load(std::memory_order_acquire) > i ? s.outs[i].response : "(not done)";
}

const txn::LockKey kKey = txn::LockKey::Advisory(7, 42);

class AdvisoryLockRigTest : public ::testing::Test {
protected:
    void SetUp() override {
        TwoCoreRig::Options options;
        options.gated_log_sync = true;
        auto opened = TwoCoreRig::Open(options);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
        ASSERT_TRUE(
            StartsWith(D(0).Dispatch("CREATE TABLE t (id int64, v int64)").response, "CREATED"));
        // Both cores carve their transaction-id windows while syncs land: a
        // carve waits on the log, which the cells hold.
        ASSERT_TRUE(StartsWith(D(0).Dispatch("INSERT INTO t VALUES (1, 0)").response, "INSERTED"));
        ASSERT_TRUE(StartsWith(D(1).Dispatch("INSERT INTO t VALUES (2, 0)").response, "INSERTED"));
    }
    // The reactors stop before the scripts they run are destroyed.
    void TearDown() override {
        if (rig_ == nullptr) return;
        rig_->log_gate().Release();
        rig_->Stop();
    }
    CommandDispatcher& D(std::uint32_t core) { return rig_->core(core).dispatcher(); }

    Script& On(std::uint32_t core, std::vector<std::string> lines) {
        Script& s = *scripts_.emplace_back(std::make_unique<Script>());
        s.lines = std::move(lines);
        rig_->core(core).scheduler().Submit(
            sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(D(core), s)));
        return s;
    }
    // Lets `s` run through its first `upto` statements and waits for them.
    bool Run(Script& s, std::uint32_t core, std::size_t upto) {
        s.go.store(upto, std::memory_order_release);
        return KickUntil(*rig_, core, [&] { return s.done.load() >= upto; });
    }
    // Lets the next statement of `s` go and waits until it is a waiter on the key.
    bool Park(Script& s, std::uint32_t core, const txn::LockKey& key = kKey) {
        const std::size_t before = rig_->locks().WaiterCount(key);
        s.go.fetch_add(1, std::memory_order_acq_rel);
        return KickUntil(*rig_, core, [&] { return rig_->locks().WaiterCount(key) > before; });
    }
    // Core 0's `strict` commit is inside its sync, its marker set.
    void HoldAMarker(Script& strict) {
        strict.session.set_durability(wal::DurabilityClass::kStrict);
        rig_->log_gate().Hold();
        rig_->Start();
        strict.go.store(1, std::memory_order_release);
        ASSERT_TRUE(KickUntil(*rig_, 0, [&] {
            return rig_->log_gate().parked() >= 1 &&
                   rig_->visibility().slot(0).pending_commit_bound.load() != txn::kUnboundedBound;
        })) << "the strict commit never reached its sync";
    }

    // **H2's interval** (`txn-ac-001-s0-census.md` §4.2): the key's holder on
    // core 1 commits above core 0's marker and releases; the next holder, on
    // `core`, is granted the key and reads.
    void SeesThePreviousHoldersCommit(std::uint32_t core, bool parked, const std::string& mode) {
        Script& strict = On(0, {"INSERT INTO t VALUES (101, 1)"});
        Script& holder =
            On(1, {"BEGIN", "LOCK ADVISORY 7, 42", "UPDATE t SET v = 5 WHERE id = 2", "COMMIT"});
        holder.session.set_durability(wal::DurabilityClass::kRelaxed);
        Script& next = On(core, {"BEGIN", "LOCK ADVISORY 7, 42" + mode,
                                 "SELECT v FROM t WHERE id = 2", "COMMIT"});
        ASSERT_NO_FATAL_FAILURE(HoldAMarker(strict));
        ASSERT_TRUE(Run(holder, 1, 3));
        ASSERT_TRUE(Run(next, core, 1));
        if (parked) {
            ASSERT_TRUE(Park(next, core));
        }
        ASSERT_TRUE(Run(holder, 1, 4));
        ASSERT_LT(rig_->visibility().SnapshotCeiling(), holder.session.acknowledged_commit_lsn())
            << "the cell's premise is gone";
        // Granted under the marker: the reply waits for no sync. Not kicked
        // where it was parked, so what wakes it is the release.
        next.go.store(2, std::memory_order_release);
        ASSERT_TRUE(parked ? Within(3000ms, [&] { return next.done.load() >= 2; })
                           : Run(next, core, 2));
        ASSERT_EQ(Reply(next, 1), "LOCK ADVISORY");

        const txn::CoreVisibilitySlot& slot = rig_->visibility().slot(core);
        next.go.store(4, std::memory_order_release);
        ASSERT_TRUE(KickUntil(*rig_, core, [&] {
            return next.done.load() >= 3 || slot.ceiling_waiters.load() >= 1;
        }));
        EXPECT_EQ(next.done.load(), 2u)
            << "the read did not wait for the marker; it answered " << Reply(next, 2);
        rig_->log_gate().Release();
        ASSERT_TRUE(Within(2000ms, [&] { return next.done.load() >= 4; }));
        EXPECT_EQ(Reply(next, 2), "v\\n5") << "the lock's holder read the state before the work";
        EXPECT_EQ(slot.ceiling_waiters.load(), 0u);
        ASSERT_TRUE(KickUntil(*rig_, 0, [&] { return strict.done.load() >= 1; }));
        rig_->Stop();
        EXPECT_EQ(rig_->locks().EntryCount(), 0u);
        EXPECT_EQ(rig_->locks().WaitEdgeCount(), 0u);
    }

    // The same interval under REPEATABLE READ: the view is the grant's, so it
    // is the grant that waits for the marker, and the read then waits for
    // nothing.
    void AGrantWaitsAndSeesThePreviousHoldersCommit(std::uint32_t core, bool parked,
                                                    const std::string& mode,
                                                    bool synchronous = false) {
        Script& strict = On(0, {"INSERT INTO t VALUES (101, 1)"});
        Script& holder =
            On(1, {"BEGIN", "LOCK ADVISORY 7, 42", "UPDATE t SET v = 5 WHERE id = 2", "COMMIT"});
        holder.session.set_durability(wal::DurabilityClass::kRelaxed);
        Script& next = On(core, {kRepeatable, "LOCK ADVISORY 7, 42" + mode});
        next.last_sync = synchronous;
        ASSERT_NO_FATAL_FAILURE(HoldAMarker(strict));
        ASSERT_TRUE(Run(holder, 1, 3));
        ASSERT_TRUE(Run(next, core, 1));
        if (parked) {
            ASSERT_TRUE(Park(next, core));
        }
        ASSERT_TRUE(Run(holder, 1, 4));
        ASSERT_LT(rig_->visibility().SnapshotCeiling(), holder.session.acknowledged_commit_lsn())
            << "the cell's premise is gone";
        const txn::CoreVisibilitySlot& slot = rig_->visibility().slot(core);
        next.go.store(2, std::memory_order_release);
        ASSERT_TRUE(KickUntil(*rig_, core, [&] {
            return next.done.load() >= 2 || slot.ceiling_waiters.load() >= 1;
        }));
        EXPECT_EQ(next.done.load(), 1u) << "the grant did not wait for the marker";
        rig_->log_gate().Release();
        ASSERT_TRUE(Within(2000ms, [&] { return next.done.load() >= 2; }));
        EXPECT_EQ(Reply(next, 1), "LOCK ADVISORY");
        EXPECT_EQ(next.outs[1].rows_affected, 1u);
        ASSERT_TRUE(KickUntil(*rig_, 0, [&] { return strict.done.load() >= 1; }));
        rig_->Stop();
        EXPECT_EQ(slot.ceiling_waiters.load(), 0u);
        EXPECT_EQ(D(core).Dispatch("SELECT v FROM t WHERE id = 2", &next.session).response,
                  "v\\n5")
            << "the lock's holder read the state before the work";
        EXPECT_EQ(D(core).Dispatch("COMMIT", &next.session).response.rfind("COMMIT", 0), 0u);
        EXPECT_EQ(rig_->locks().EntryCount(), 0u);
        EXPECT_EQ(rig_->locks().WaitEdgeCount(), 0u);
    }

    static constexpr const char* kRepeatable = "BEGIN ISOLATION LEVEL REPEATABLE READ";
    std::unique_ptr<TwoCoreRig> rig_;
    std::vector<std::unique_ptr<Script>> scripts_;
};

// **The mutation**: leave out `HandleAdvisoryLock`'s bound, and each of the
// four reads 0.
TEST_F(AdvisoryLockRigTest, AWaiterOnTheHoldersCoreSeesItsCommit) {
    SeesThePreviousHoldersCommit(1, /*parked=*/true, " WAIT 60000 MS");
}
TEST_F(AdvisoryLockRigTest, AWaiterOnTheMarkersCoreSeesTheHoldersCommit) {
    SeesThePreviousHoldersCommit(0, /*parked=*/true, " WAIT 60000 MS");
}
TEST_F(AdvisoryLockRigTest, AnAskThatWaitedForNothingSeesTheHoldersCommit) {
    SeesThePreviousHoldersCommit(0, /*parked=*/false, " IF AVAILABLE");
}
TEST_F(AdvisoryLockRigTest, ASharedGrantSeesTheHoldersCommit) {
    SeesThePreviousHoldersCommit(1, /*parked=*/false, " SHARED");
}

// **The mutations**: mint without the wait, or leave the mint out, and each
// reads 0.
TEST_F(AdvisoryLockRigTest, UnderRepeatableReadAWaiterOnTheHoldersCoreSeesItsCommit) {
    AGrantWaitsAndSeesThePreviousHoldersCommit(1, /*parked=*/true, " WAIT 60000 MS");
}
TEST_F(AdvisoryLockRigTest, UnderRepeatableReadAWaiterOnTheMarkersCoreSeesTheHoldersCommit) {
    AGrantWaitsAndSeesThePreviousHoldersCommit(0, /*parked=*/true, " WAIT 60000 MS");
}
TEST_F(AdvisoryLockRigTest, UnderRepeatableReadAnAskThatWaitedForNoKeySeesTheHoldersCommit) {
    AGrantWaitsAndSeesThePreviousHoldersCommit(0, /*parked=*/false, " IF AVAILABLE");
}
TEST_F(AdvisoryLockRigTest, UnderRepeatableReadASharedGrantSeesTheHoldersCommit) {
    AGrantWaitsAndSeesThePreviousHoldersCommit(1, /*parked=*/false, " SHARED");
}
TEST_F(AdvisoryLockRigTest, UnderRepeatableReadASynchronousGrantLiftsItsOwnCoresMarker) {
    // `Dispatch` on the marker's core: the strict statement cannot run until it
    // returns, so its own loop publishes that commit.
    AGrantWaitsAndSeesThePreviousHoldersCommit(0, /*parked=*/false, "", /*synchronous=*/true);
}

TEST_F(AdvisoryLockRigTest, ACancelEndsTheWaitForAGrantsView) {
    Script& strict = On(0, {"INSERT INTO t VALUES (101, 1)"});
    Script& holder =
        On(1, {"BEGIN", "LOCK ADVISORY 7, 42", "UPDATE t SET v = 5 WHERE id = 2", "COMMIT"});
    holder.session.set_durability(wal::DurabilityClass::kRelaxed);
    Script& next = On(1, {kRepeatable, "LOCK ADVISORY 7, 42", "ROLLBACK"});
    ASSERT_NO_FATAL_FAILURE(HoldAMarker(strict));
    ASSERT_TRUE(Run(holder, 1, 4));
    ASSERT_TRUE(Run(next, 1, 1));
    const txn::CoreVisibilitySlot& slot = rig_->visibility().slot(1);
    next.go.store(2, std::memory_order_release);
    ASSERT_TRUE(KickUntil(*rig_, 1, [&] { return slot.ceiling_waiters.load() >= 1; }));
    next.session.RequestCancel();
    ASSERT_TRUE(KickUntil(*rig_, 1, [&] { return next.done.load() >= 2; }));
    EXPECT_EQ(next.outs[1].status.code(), StatusCode::kCancelled) << Reply(next, 1);
    EXPECT_EQ(next.outs[1].rows_affected, 0u);
    // Failed and still holding: the grant stood, its view did not.
    EXPECT_EQ(rig_->locks().AdvisoryHolds().size(), 1u);
    ASSERT_TRUE(Run(next, 1, 3));
    EXPECT_TRUE(StartsWith(Reply(next, 2), "ROLLBACK")) << Reply(next, 2);
    EXPECT_TRUE(rig_->locks().AdvisoryHolds().empty());
    EXPECT_EQ(slot.ceiling_waiters.load(), 0u);
}

TEST_F(AdvisoryLockRigTest, NeitherTheNextLockNorARollbackWaitsForTheMarker) {
    // The rollback is `Dispatch`'s, whose wait would hold the whole core; the
    // bound stands after it for the read it is still owed to.
    Script& strict = On(0, {"INSERT INTO t VALUES (101, 1)"});
    Script& holder =
        On(1, {"BEGIN", "LOCK ADVISORY 7, 42", "UPDATE t SET v = 5 WHERE id = 2", "COMMIT"});
    holder.session.set_durability(wal::DurabilityClass::kRelaxed);
    Script& next = On(1, {"BEGIN", "LOCK ADVISORY 7, 42", "LOCK ADVISORY 7, 43", "ROLLBACK"});
    next.last_sync = true;
    ASSERT_NO_FATAL_FAILURE(HoldAMarker(strict));
    ASSERT_TRUE(Run(holder, 1, 4));
    ASSERT_TRUE(Run(next, 1, 4)) << "stopped after " << next.done.load() << " statements";
    EXPECT_EQ(Reply(next, 2), "LOCK ADVISORY");
    EXPECT_TRUE(StartsWith(Reply(next, 3), "ROLLBACK")) << Reply(next, 3);
    EXPECT_GE(next.session.acknowledged_commit_lsn(), holder.session.acknowledged_commit_lsn());
    EXPECT_TRUE(rig_->locks().AdvisoryHolds().empty());
}

TEST_F(AdvisoryLockRigTest, AWaitOnAnotherCoresHolderEndsAtItsBoundOrACancel) {
    Script& holder = On(0, {"BEGIN", "LOCK ADVISORY 7, 42", "COMMIT"});
    Script& late = On(1, {"BEGIN", "LOCK ADVISORY 7, 42 WAIT 30 MS", "ROLLBACK"});
    Script& cancelled = On(1, {"BEGIN", "LOCK ADVISORY 7, 42 WAIT 60000 MS", "ROLLBACK"});
    rig_->Start();
    ASSERT_TRUE(Run(holder, 0, 2));
    ASSERT_TRUE(Run(late, 1, 1));
    ASSERT_TRUE(Run(cancelled, 1, 1));
    ASSERT_TRUE(Park(cancelled, 1));
    const auto asked = std::chrono::steady_clock::now();
    ASSERT_TRUE(Run(late, 1, 2));
    EXPECT_GE(std::chrono::steady_clock::now() - asked, 30ms);
    EXPECT_NE(Reply(late, 1).find("was not granted within 30 ms"), std::string::npos)
        << Reply(late, 1);
    EXPECT_EQ(cancelled.done.load(), 1u) << Reply(cancelled, 1);
    cancelled.session.RequestCancel();  // as a cancel connection's core sets it
    ASSERT_TRUE(KickUntil(*rig_, 1, [&] { return cancelled.done.load() >= 2; }));
    EXPECT_EQ(cancelled.outs[1].status.code(), StatusCode::kCancelled) << Reply(cancelled, 1);
    ASSERT_TRUE(Run(late, 1, 3));
    ASSERT_TRUE(Run(cancelled, 1, 3));
    ASSERT_TRUE(Run(holder, 0, 3));
    EXPECT_EQ(rig_->locks().EntryCount(), 0u);
    EXPECT_EQ(rig_->locks().WaitEdgeCount(), 0u);
}

TEST_F(AdvisoryLockRigTest, ACycleThroughARowAndAKeyOnTwoCoresHasOneVictimAtOnce) {
    // H6: the bound is a minute, so only the cycle can end either wait.
    Script& row = On(0, {"BEGIN", "UPDATE t SET v = 1 WHERE id = 1",
                         "LOCK ADVISORY 7, 42 WAIT 60000 MS", "COMMIT"});
    Script& key =
        On(1, {"BEGIN", "LOCK ADVISORY 7, 42", "UPDATE t SET v = 2 WHERE id = 1", "ROLLBACK"});
    rig_->Start();
    ASSERT_TRUE(Run(row, 0, 2));
    ASSERT_TRUE(Run(key, 1, 2));
    ASSERT_TRUE(Park(row, 0));
    ASSERT_TRUE(Run(key, 1, 3));
    EXPECT_NE(Reply(key, 2).find("deadlock"), std::string::npos) << Reply(key, 2);
    EXPECT_EQ(row.done.load(), 2u) << Reply(row, 2);
    ASSERT_TRUE(Run(key, 1, 4));
    // The victim's rollback, on another core, is what wakes the survivor.
    ASSERT_TRUE(Within(3000ms, [&] { return row.done.load() >= 3; }));
    EXPECT_EQ(Reply(row, 2), "LOCK ADVISORY");
    ASSERT_TRUE(Run(row, 0, 4));
    EXPECT_EQ(rig_->locks().EntryCount(), 0u);
}

// Reads a counter and writes back what it read plus one, under the key: the
// work an application takes the lock for, and wrong on any run where a holder
// read before the last one's commit.
struct Bumper {
    Session session{};
    std::string begin = "BEGIN";
    int rounds = 0;
    std::string failed{};
    std::atomic<bool> done{false};
};

sched::Coro Bump(CommandDispatcher& d, Bumper& b) {
    for (int i = 0; i < b.rounds && b.failed.empty(); ++i) {
        DispatchOutcome out;
        std::string sql = b.begin;
        co_await d.DispatchAsync(sql, &b.session, &out);
        sql = "LOCK ADVISORY 7, 42 WAIT 60000 MS";
        co_await d.DispatchAsync(sql, &b.session, &out);
        if (out.response != "LOCK ADVISORY") b.failed = out.response;
        sql = "SELECT v FROM t WHERE id = 1";
        co_await d.DispatchAsync(sql, &b.session, &out);
        if (!StartsWith(out.response, "v\\n")) {
            b.failed = out.response;
            break;
        }
        sql = "UPDATE t SET v = " + std::to_string(std::stoi(out.response.substr(3)) + 1) +
              " WHERE id = 1";
        co_await d.DispatchAsync(sql, &b.session, &out);
        if (out.response != "UPDATED 1") b.failed = out.response;
        sql = "COMMIT";
        co_await d.DispatchAsync(sql, &b.session, &out);
        if (!StartsWith(out.response, "COMMIT")) b.failed = out.response;
    }
    b.done.store(true, std::memory_order_release);
    co_return Status::OK();
}

TEST_F(AdvisoryLockRigTest, ACounterReadAndWrittenUnderTheKeyLosesNoStep) {
    constexpr int kRounds = 100;
    Bumper bumpers[4];
    for (std::uint32_t i = 0; i < 4; ++i) {
        bumpers[i].rounds = kRounds;
        // Both levels meet on the one key.
        if (i % 3 == 0) bumpers[i].begin = kRepeatable;
        bumpers[i].session.set_durability(i < 2 ? wal::DurabilityClass::kStrict
                                                : wal::DurabilityClass::kRelaxed);
        rig_->core(i % 2).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground, Bump(D(i % 2), bumpers[i])));
    }
    rig_->Start();
    const bool ended = Within(60'000ms, [&] {
        for (const Bumper& b : bumpers) {
            if (!b.done.load(std::memory_order_acquire)) return false;
        }
        return true;
    });
    rig_->Stop();
    ASSERT_TRUE(ended);
    for (const Bumper& b : bumpers) EXPECT_EQ(b.failed, "");
    EXPECT_EQ(D(0).Dispatch("SELECT v FROM t WHERE id = 1").response,
              "v\\n" + std::to_string(4 * kRounds));
    EXPECT_EQ(rig_->locks().EntryCount(), 0u);
}

}  // namespace
}  // namespace kds::server
