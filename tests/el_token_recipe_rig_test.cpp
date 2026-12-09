// EL-S0 (`instructions/v3.5.0/workorder-el-commit-outcome-and-at-most-once.md`
// §2.1, §5): **a retry that cannot run twice, as a row the client writes**.
// Each cell runs the recipe's three statements against the tree as it stands
// and pins what the tree answers. One cell is the engine's own contract: E2
// (KG-458), an answer off a held token waiting for the holder's sync.
//
// The recipe. `tok(token <unique>, state, result)` is the client's relation;
// `acct` is the work's, one row whose `bal` each run of the work adds 10 to,
// so a double application reads 20 and a lost one 0.
//
//   the work    BEGIN; INSERT INTO tok <token, 1, 10>; UPDATE acct ...; COMMIT
//   the resend  the same, same token: its first statement meets the unique
//               check - a committed original refuses it (or drops the row,
//               spelled ON CONFLICT DO NOTHING), an undecided one parks it
//               until the decide, a rolled-back one lets it run
//   the burn    autocommit INSERT INTO tok <token, 2, 0>: refused = the
//               original committed, placed = it never will (its own token
//               insert is then the duplicate)
//
// EL-R1 (a token names at most one committed run) is `bal` and the token's
// row count, read after every cell. EL-R2 (an answer is final and durable)
// is the crash cells': the log cut at every record of the original's
// transaction, and the cell that cuts it before a `group` commit's sync
// while the resend is still unanswered (E2).
//
// Both token forms of EL-Q4 (a) run every cell: a `char(16)` primary key
// (a unique index beside a hidden Keystone, the row at its hashed home) and
// a named `int64` tuple key. Both spellings of the resend's token insert
// run where they differ.
//
// A client's disconnect is not a cell of its own: a listener ends a dropped
// session's open transaction with the `ROLLBACK` it issues itself
// (`CommandDispatcher::DispatchInternal`, `command_dispatcher.hpp:749-754`),
// which is the rolled-back original of the cells below.

#include "file_rig_crash.hpp"
#include "two_core_rig.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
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
#include "kds/wal/record.hpp"

namespace kds::server {
namespace {

using namespace std::chrono_literals;
using crash_rig::StartsWith;

// ---- The two token forms (EL-Q4 (a)) ---------------------------------------

struct TokenForm {
    const char* name;  // the test's parameter name
    const char* ddl;
    const char* token;  // the literal, as a statement spells it
};

constexpr TokenForm kCharKey{
    "Char16Key",
    "CREATE TABLE tok (token char(16) PRIMARY KEY, state int64, result int64)", "'req-0000000042'"};
constexpr TokenForm kInt64Key{
    "Int64Key", "CREATE TABLE tok (token int64 PRIMARY KEY, state int64, result int64)",
    "4242"};

std::string TokenInsert(const TokenForm& f, int state, int result, bool do_nothing) {
    std::string sql = "INSERT INTO tok VALUES (" + std::string(f.token) + ", " +
                      std::to_string(state) + ", " + std::to_string(result) + ")";
    if (do_nothing) sql += " ON CONFLICT (token) DO NOTHING";
    return sql;
}
std::string TokenRead(const TokenForm& f) {
    return "SELECT state, result FROM tok WHERE token = " + std::string(f.token);
}
constexpr const char* kWork = "UPDATE acct SET bal = bal + 10 WHERE id = 1";

// What the resend's token insert answered: the first attempt committed, or
// the token is the resend's own.
bool RefusedAsSeen(const std::string& reply, bool do_nothing) {
    if (do_nothing) return reply.find("rows=0") != std::string::npos;
    return StartsWith(reply, "ERR") && (reply.find("already present") != std::string::npos ||
                                       reply.find("already held") != std::string::npos);
}
bool Placed(const std::string& reply) {
    // One row placed: `INSERTED oid=.. id=..`, or `rows=1` under ON CONFLICT.
    return StartsWith(reply, "INSERTED") && reply.find("rows=0") == std::string::npos;
}

// A reply's row count: `header\\nrow\\nrow`, each row after an escaped newline.
std::size_t Rows(const std::string& reply) {
    std::size_t n = 0;
    for (std::size_t at = reply.find("\\n"); at != std::string::npos; at = reply.find("\\n", at + 2)) ++n;
    return n;
}

// ---- One session's statements, each released by the cell -------------------

struct Script {
    Session session;
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::atomic<std::size_t> allowed{0};
    std::atomic<std::size_t> started{0};
    std::atomic<std::size_t> finished{0};
    std::function<bool()> gate;
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        s.gate = [&s, i] { return s.allowed.load(std::memory_order_acquire) > i; };
        {
            sched::WaitScope idle(stats::WaitEvent::kIdleClient);
            co_await sched::WaitUntil{&s.gate};
        }
        s.started.store(i + 1, std::memory_order_release);
        co_await d.DispatchAsync(s.lines[i], &s.session, &s.outs[i]);
        s.finished.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

std::string Reply(const Script& s, std::size_t i) {
    if (s.finished.load(std::memory_order_acquire) <= i) return "(not answered)";
    return s.outs[i].response;
}

class Recipe {
public:
    explicit Recipe(TwoCoreRig::Options options = {},
                    wal::DurabilityClass rung = wal::DurabilityClass::kGroup)
        : rung_(rung) {
        auto opened = TwoCoreRig::Open(options);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        if (opened.ok()) rig = std::move(opened.value());
    }
    ~Recipe() {
        if (rig == nullptr) return;
        if (gated_) rig->log_gate().Release();
        rig->Stop();
    }

    // Before `Start`: the relations, and one autocommit write per core so
    // each core has carved its transaction-id window
    // (`lock_release_before_sync_rig_test.cpp`'s note on the carve).
    bool Seed(const TokenForm& f) {
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        CommandDispatcher& d1 = rig->core(1).dispatcher();
        for (const std::string& sql :
             {std::string(f.ddl), std::string("CREATE TABLE acct (id int64, bal int64)"),
              std::string("INSERT INTO acct VALUES (1, 0)")}) {
            const std::string out = d0.Dispatch(sql).response;
            if (StartsWith(out, "ERR")) {
                ADD_FAILURE() << sql << " -> " << out;
                return false;
            }
        }
        if (StartsWith(d1.Dispatch("INSERT INTO acct VALUES (2, 0)").response, "ERR")) return false;
        return rig->store().Flush().ok();
    }

    // `a` on core 0, `b` on core 1.
    void Start(std::vector<std::string> on_core0, std::vector<std::string> on_core1) {
        for (auto* s : {&a, &b}) s->session.set_durability(rung_);
        a.lines = std::move(on_core0);
        a.outs.resize(a.lines.size());
        b.lines = std::move(on_core1);
        b.outs.resize(b.lines.size());
        rig->core(0).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground, RunScript(rig->core(0).dispatcher(), a)));
        rig->core(1).scheduler().Submit(sched::MakeCoroTask(
            sched::SchedulingGroup::kForeground, RunScript(rig->core(1).dispatcher(), b)));
        rig->Start();
    }

    void HoldSyncs() {
        gated_ = true;
        rig->log_gate().Hold();
    }

    std::uint32_t CoreOf(const Script& s) const { return &s == &a ? 0 : 1; }

    // Statement `i` of `s` released; answered within `limit`?
    bool Step(Script& s, std::size_t i, std::chrono::milliseconds limit = 3000ms) {
        s.allowed.store(i + 1, std::memory_order_release);
        return Ended(s, i, limit);
    }
    bool Ended(Script& s, std::size_t i, std::chrono::milliseconds limit = 4000ms) {
        return KickUntil(*rig, CoreOf(s),
                         [&] { return s.finished.load(std::memory_order_acquire) > i; }, limit);
    }
    // Released, started, and still unanswered 150 ms of kicks later.
    bool Parks(Script& s, std::size_t i) {
        s.allowed.store(i + 1, std::memory_order_release);
        if (!KickUntil(*rig, CoreOf(s),
                       [&] { return s.started.load(std::memory_order_acquire) > i; })) {
            return false;
        }
        KickUntil(*rig, CoreOf(s), [] { return false; }, 150ms);
        return s.finished.load(std::memory_order_acquire) <= i;
    }

    // After `Stop`, on this thread: EL-R1's two readings.
    void ExpectOneRun(const TokenForm& f, int bal) {
        rig->Stop();
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        EXPECT_EQ(d0.Dispatch("SELECT bal FROM acct WHERE id = 1").response,
                  "bal\\n" + std::to_string(bal));
        const std::string token = d0.Dispatch(TokenRead(f)).response;
        EXPECT_EQ(Rows(token), 1u)
            << "the token is not one row: " << token;
    }

    // The scripts before the rig: reverse destruction tears the reactors'
    // coroutine frames down before the scripts they borrow
    // (`index_unique_rig_test.cpp`'s `UniqueRig`).
    Script a;
    Script b;
    std::unique_ptr<TwoCoreRig> rig;

private:
    wal::DurabilityClass rung_;
    bool gated_ = false;
};

// ---- Cells ------------------------------------------------------------------

class TokenRecipeRigTest : public ::testing::TestWithParam<TokenForm> {};

// The reply to the original's COMMIT is lost; the resend arrives after.
TEST_P(TokenRecipeRigTest, AResendAfterACommittedOriginalIsRefusedAndTheWorkRanOnce) {
    for (const bool do_nothing : {false, true}) {
        SCOPED_TRACE(do_nothing ? "ON CONFLICT DO NOTHING" : "plain INSERT");
        const TokenForm f = GetParam();
        Recipe r;
        ASSERT_TRUE(r.Seed(f));
        r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "COMMIT"},
                {"BEGIN", TokenInsert(f, 1, 10, do_nothing), "ROLLBACK", TokenRead(f)});
        for (std::size_t i = 0; i < 4; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
        EXPECT_TRUE(StartsWith(Reply(r.a, 3), "COMMIT")) << Reply(r.a, 3);
        ASSERT_TRUE(r.Step(r.b, 0));
        ASSERT_TRUE(r.Step(r.b, 1));
        EXPECT_TRUE(RefusedAsSeen(Reply(r.b, 1), do_nothing)) << Reply(r.b, 1);
        ASSERT_TRUE(r.Step(r.b, 2));
        ASSERT_TRUE(r.Step(r.b, 3));
        EXPECT_EQ(Reply(r.b, 3), "state,result\\n1,10") << "the stored result";
        r.ExpectOneRun(f, 10);
    }
}

// The resend arrives while the original is undecided: it parks on the
// original's decide, and the decide answers it.
TEST_P(TokenRecipeRigTest, AResendMeetingAnUndecidedOriginalWaitsAndIsRefusedAtItsCommit) {
    for (const bool do_nothing : {false, true}) {
        SCOPED_TRACE(do_nothing ? "ON CONFLICT DO NOTHING" : "plain INSERT");
        const TokenForm f = GetParam();
        Recipe r;
        ASSERT_TRUE(r.Seed(f));
        r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "COMMIT"},
                {"BEGIN", TokenInsert(f, 1, 10, do_nothing), "ROLLBACK"});
        for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
        ASSERT_TRUE(r.Step(r.b, 0));
        ASSERT_TRUE(r.Parks(r.b, 1)) << "the resend did not wait: " << Reply(r.b, 1);
        ASSERT_TRUE(r.Step(r.a, 3));
        ASSERT_TRUE(r.Ended(r.b, 1)) << "the resend was not answered at the commit";
        EXPECT_TRUE(RefusedAsSeen(Reply(r.b, 1), do_nothing)) << Reply(r.b, 1);
        ASSERT_TRUE(r.Step(r.b, 2));
        r.ExpectOneRun(f, 10);
    }
}

TEST_P(TokenRecipeRigTest, AResendMeetingAnUndecidedOriginalWaitsAndRunsAtItsRollback) {
    for (const bool do_nothing : {false, true}) {
        SCOPED_TRACE(do_nothing ? "ON CONFLICT DO NOTHING" : "plain INSERT");
        const TokenForm f = GetParam();
        Recipe r;
        ASSERT_TRUE(r.Seed(f));
        // The original's ROLLBACK stands for a dropped connection's too.
        r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "ROLLBACK"},
                {"BEGIN", TokenInsert(f, 1, 10, do_nothing), kWork, "COMMIT"});
        for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
        ASSERT_TRUE(r.Step(r.b, 0));
        ASSERT_TRUE(r.Parks(r.b, 1)) << "the resend did not wait: " << Reply(r.b, 1);
        ASSERT_TRUE(r.Step(r.a, 3));
        ASSERT_TRUE(r.Ended(r.b, 1)) << "the resend was not answered at the rollback";
        EXPECT_TRUE(Placed(Reply(r.b, 1))) << Reply(r.b, 1);
        ASSERT_TRUE(r.Step(r.b, 2));
        ASSERT_TRUE(r.Step(r.b, 3));
        EXPECT_TRUE(StartsWith(Reply(r.b, 3), "COMMIT")) << Reply(r.b, 3);
        r.ExpectOneRun(f, 10);
    }
}

// The burn, CN-5's lookup that fences: during the original's life it waits
// for the decide and answers it; before it, it wins and the original loses.
TEST_P(TokenRecipeRigTest, ABurnMeetingAnUndecidedOriginalAnswersCommittedAtItsCommit) {
    const TokenForm f = GetParam();
    Recipe r;
    ASSERT_TRUE(r.Seed(f));
    r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "COMMIT"},
            {TokenInsert(f, 2, 0, false)});
    for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
    ASSERT_TRUE(r.Parks(r.b, 0)) << "the burn did not wait: " << Reply(r.b, 0);
    ASSERT_TRUE(r.Step(r.a, 3));
    ASSERT_TRUE(r.Ended(r.b, 0));
    EXPECT_TRUE(RefusedAsSeen(Reply(r.b, 0), false)) << "COMMITTED is the refusal: " << Reply(r.b, 0);
    r.ExpectOneRun(f, 10);
}

TEST_P(TokenRecipeRigTest, ABurnMeetingAnUndecidedOriginalCommitsAtItsRollbackAndFencesALateOne) {
    const TokenForm f = GetParam();
    Recipe r;
    ASSERT_TRUE(r.Seed(f));
    // a: the original, rolled back; then the same request arriving late.
    r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "ROLLBACK", "BEGIN",
             TokenInsert(f, 1, 10, false), "ROLLBACK"},
            {TokenInsert(f, 2, 0, false)});
    for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
    ASSERT_TRUE(r.Parks(r.b, 0)) << "the burn did not wait: " << Reply(r.b, 0);
    ASSERT_TRUE(r.Step(r.a, 3));
    ASSERT_TRUE(r.Ended(r.b, 0));
    EXPECT_TRUE(Placed(Reply(r.b, 0))) << "NOT_COMMITTED is the placed burn: " << Reply(r.b, 0);
    ASSERT_TRUE(r.Step(r.a, 4));
    ASSERT_TRUE(r.Step(r.a, 5));
    EXPECT_TRUE(RefusedAsSeen(Reply(r.a, 5), false)) << "the late original ran: " << Reply(r.a, 5);
    ASSERT_TRUE(r.Step(r.a, 6));
    r.ExpectOneRun(f, 0);
}

TEST_P(TokenRecipeRigTest, ABurnBeforeTheOriginalArrivesFencesIt) {
    const TokenForm f = GetParam();
    Recipe r;
    ASSERT_TRUE(r.Seed(f));
    r.Start({"BEGIN", TokenInsert(f, 1, 10, false), "ROLLBACK"}, {TokenInsert(f, 2, 0, false)});
    ASSERT_TRUE(r.Step(r.b, 0));
    EXPECT_TRUE(Placed(Reply(r.b, 0))) << Reply(r.b, 0);
    ASSERT_TRUE(r.Step(r.a, 0));
    ASSERT_TRUE(r.Step(r.a, 1));
    EXPECT_TRUE(RefusedAsSeen(Reply(r.a, 1), false)) << Reply(r.a, 1);
    ASSERT_TRUE(r.Step(r.a, 2));
    r.ExpectOneRun(f, 0);
}

// **A crash at every record of the original's transaction** (EL-R1, EL-R2):
// the log cut after each record it appended, mounted by production's mount,
// and the resend run against what the mount kept. Whatever the cut, the
// work stands once: kept by the mount and refused to the resend, or lost by
// it and run by the resend.
TEST_P(TokenRecipeRigTest, ACrashAtEveryRecordOfTheOriginalLeavesTheResendOneRunToMake) {
    const TokenForm f = GetParam();
    crash_rig::TempDir before;
    crash_rig::TempDir after;
    {
        std::unique_ptr<TwoCoreRig> rig = crash_rig::OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CommandDispatcher& d0 = rig->core(0).dispatcher();
        crash_rig::Ok(d0, f.ddl);
        crash_rig::Ok(d0, "CREATE TABLE acct (id int64, bal int64)");
        crash_rig::Ok(d0, "INSERT INTO acct VALUES (1, 0)");
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Session original;
        for (const std::string& sql :
             {std::string("BEGIN"), TokenInsert(f, 1, 10, false), std::string(kWork),
              std::string("COMMIT")}) {
            crash_rig::Ok(d0, sql, &original);
        }
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
        rig->Stop();
    }
    crash_rig::CutEverywhere(before.path, after.path,
                             [&](Expeditor& db, bool committed, const std::string& where) {
        SCOPED_TRACE(where);
        CommandDispatcher& d = db.dispatcher();
        EXPECT_EQ(d.Dispatch("SELECT bal FROM acct WHERE id = 1").response,
                  committed ? "bal\\n10" : "bal\\n0");
        Session resend;
        EXPECT_TRUE(StartsWith(d.Dispatch("BEGIN", &resend).response, "BEGIN"));
        const std::string token = d.Dispatch(TokenInsert(f, 1, 10, false), &resend).response;
        if (committed) {
            EXPECT_TRUE(RefusedAsSeen(token, false)) << token;
            d.Dispatch("ROLLBACK", &resend);
        } else {
            EXPECT_TRUE(Placed(token)) << token;
            EXPECT_FALSE(StartsWith(d.Dispatch(kWork, &resend).response, "ERR"));
            EXPECT_TRUE(StartsWith(d.Dispatch("COMMIT", &resend).response, "COMMIT"));
        }
        EXPECT_EQ(d.Dispatch("SELECT bal FROM acct WHERE id = 1").response, "bal\\n10")
            << "the work did not stand exactly once after the resend";
    });
}

// **§2.2 item 1, closed by E2** (KG-458, `[quiet-wrong]` before it): at
// `group` the original's commit is published before it is durable, so the
// resend and the burn find the token held while its sync is still out - and
// a power cut before the sync takes the original back. The answer that says
// "the first attempt committed" is therefore held until the log is durable
// up to the commit ceiling (`CommandDispatcher::AwaitObservedCommitDurable`).
// The cell pins both halves for each spelling: under the held sync nothing
// is answered, and a mount of the log cut at the original's commit record
// keeps no token - so no client was told of a commit the cut withdrew - and
// once the sync lands the answer is the refusal.
struct HeldTokenAnswer {
    const char* name;
    bool burn;        // an autocommit insert, else the resend inside BEGIN
    bool do_nothing;  // the resend spelled ON CONFLICT (token) DO NOTHING
};

TEST_P(TokenRecipeRigTest, AtGroupAnAnswerOffAHeldTokenWaitsForTheOriginalsSync) {
    const TokenForm f = GetParam();
    for (const HeldTokenAnswer& shape :
         {HeldTokenAnswer{"the resend, plain INSERT", false, false},
          HeldTokenAnswer{"the resend, ON CONFLICT DO NOTHING", false, true},
          HeldTokenAnswer{"the burn", true, false}}) {
        SCOPED_TRACE(shape.name);
        TwoCoreRig::Options options;
        options.gated_log_sync = true;
        options.file_backed = true;
        Recipe r(options, wal::DurabilityClass::kGroup);
        ASSERT_TRUE(r.Seed(f));
        crash_rig::TempDir before;
        ASSERT_TRUE(r.rig->Snapshot(before.path).ok());
        std::vector<std::string> second;
        if (shape.burn) {
            second = {TokenInsert(f, 2, 0, false)};
        } else {
            second = {"BEGIN", TokenInsert(f, 1, 10, shape.do_nothing), "ROLLBACK"};
        }
        // The statement that finds the token held.
        const std::size_t at = shape.burn ? 0 : 1;
        r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "COMMIT"}, second);
        for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
        r.HoldSyncs();
        ASSERT_TRUE(r.Parks(r.a, 3)) << "the original's group COMMIT did not wait for its sync";

        // While the original's sync is held, the token's answer is too.
        if (!shape.burn) ASSERT_TRUE(r.Step(r.b, 0));
        ASSERT_TRUE(r.Parks(r.b, at))
            << "answered off a commit that is not durable yet: " << Reply(r.b, at);

        // The power cut before the sync: the log cut at the original's
        // commit record, mounted. The original is gone, and nothing told a
        // client it had committed.
        crash_rig::TempDir after;
        ASSERT_TRUE(r.rig->Snapshot(after.path).ok());
        {
            const auto seg = crash_rig::ReadSegment(after.path / "wal");
            ASSERT_TRUE(seg.has_value());
            std::uint64_t commit_at = 0;
            for (std::size_t k = 0; k < seg->types.size(); ++k) {
                if (seg->types[k] == wal::RecordType::kTxnCommit) commit_at = seg->starts[k];
            }
            ASSERT_NE(commit_at, 0u) << "the original's commit record was not flushed";
            crash_rig::TempDir cut;
            crash_rig::CopyCut(before.path, after.path, cut.path, commit_at);
            auto mounted = crash_rig::Mount(cut.path);
            ASSERT_TRUE(mounted.ok()) << mounted.status().message();
            CommandDispatcher& d = mounted.value()->dispatcher();
            EXPECT_EQ(d.Dispatch("SELECT bal FROM acct WHERE id = 1").response, "bal\\n0")
                << "the cut kept the original";
            EXPECT_EQ(d.Dispatch(TokenRead(f)).response, "state,result")
                << "the token survived a cut before its sync";
        }
        EXPECT_EQ(Reply(r.b, at), "(not answered)")
            << "the token's answer left before the original's sync";

        // The sync lands: the original is durable, and the answer says so.
        r.rig->log_gate().Release();
        ASSERT_TRUE(r.Ended(r.a, 3));
        EXPECT_TRUE(StartsWith(Reply(r.a, 3), "COMMIT")) << Reply(r.a, 3);
        ASSERT_TRUE(r.Ended(r.b, at));
        EXPECT_TRUE(RefusedAsSeen(Reply(r.b, at), shape.do_nothing)) << Reply(r.b, at);
        if (!shape.burn) ASSERT_TRUE(r.Step(r.b, 2));
        r.ExpectOneRun(f, 10);
    }
}

// E2's other end: the original's sync fails, so its commit is not known to
// stand, and the resend is never told that it does - its answer is the
// log's refusal, not the duplicate.
TEST(CommitOutcomeRigTest, AResendParkedOnAnOriginalWhoseSyncFailsIsNotToldItCommitted) {
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    Recipe r(options, wal::DurabilityClass::kGroup);
    const TokenForm f = kInt64Key;
    ASSERT_TRUE(r.Seed(f));
    r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "COMMIT"},
            {"BEGIN", TokenInsert(f, 1, 10, false)});
    for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
    r.HoldSyncs();
    ASSERT_TRUE(r.Parks(r.a, 3)) << Reply(r.a, 3);
    ASSERT_TRUE(r.Step(r.b, 0));
    ASSERT_TRUE(r.Parks(r.b, 1)) << "the resend did not wait: " << Reply(r.b, 1);
    r.rig->log_gate().FailSyncs();
    r.rig->log_gate().Release();
    ASSERT_TRUE(r.Ended(r.a, 3));
    ASSERT_TRUE(r.Ended(r.b, 1));
    EXPECT_TRUE(StartsWith(Reply(r.b, 1), "ERR")) << Reply(r.b, 1);
    EXPECT_FALSE(RefusedAsSeen(Reply(r.b, 1), false))
        << "told the original committed off a sync that failed: " << Reply(r.b, 1);
}

// At `strict` above one core a commit publishes only once durable, so the
// resend is not answered off the original until its sync lands.
TEST_P(TokenRecipeRigTest, AtStrictAResendIsNotAnsweredBeforeTheOriginalsSync) {
    const TokenForm f = GetParam();
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    Recipe r(options, wal::DurabilityClass::kStrict);
    ASSERT_TRUE(r.Seed(f));
    r.Start({"BEGIN", TokenInsert(f, 1, 10, false), kWork, "COMMIT"},
            {"BEGIN", TokenInsert(f, 1, 10, false), "ROLLBACK"});
    for (std::size_t i = 0; i < 3; ++i) ASSERT_TRUE(r.Step(r.a, i)) << Reply(r.a, i);
    r.HoldSyncs();
    ASSERT_TRUE(r.Parks(r.a, 3)) << "the original's strict COMMIT did not wait for its sync";
    ASSERT_TRUE(r.Step(r.b, 0));
    ASSERT_TRUE(r.Parks(r.b, 1)) << "the resend was answered before the original was durable: "
                                 << Reply(r.b, 1);
    r.rig->log_gate().Release();
    ASSERT_TRUE(r.Ended(r.a, 3));
    ASSERT_TRUE(r.Ended(r.b, 1));
    EXPECT_TRUE(RefusedAsSeen(Reply(r.b, 1), false)) << Reply(r.b, 1);
    ASSERT_TRUE(r.Step(r.b, 2));
    r.ExpectOneRun(f, 10);
}

INSTANTIATE_TEST_SUITE_P(BothTokenForms, TokenRecipeRigTest, ::testing::Values(kCharKey, kInt64Key),
                         [](const ::testing::TestParamInfo<TokenForm>& info) {
                             return std::string(info.param.name);
                         });

// ---- EL-S1: the truthful code (E1, EL-Q3 (a)) -------------------------------
//
// A commit whose record is appended and whose durability the log then
// refuses is answered `UNKNOWN_OUTCOME retryable=0` on every path a failed
// sync answers - a `group` commit parked on its sync, a `strict` commit
// deferred to the writer's sync, and a `strict` commit synced on its own
// stack - and a `COMMIT` that wrote nothing keeps the device's error, its
// outcome being known (EL-R4).

bool UnknownOutcome(const std::string& reply) {
    return StartsWith(reply, "ERR UNKNOWN_OUTCOME retryable=0 ");
}

TEST(CommitOutcomeRigTest, AParkedGroupCommitWhoseSyncFailsIsUnknownAndAReadOnlyCommitIsNot) {
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    Recipe r(options, wal::DurabilityClass::kGroup);
    ASSERT_TRUE(r.Seed(kInt64Key));
    r.Start({"BEGIN", kWork, "COMMIT"},
            {"BEGIN READ ONLY", "SELECT bal FROM acct WHERE id = 1", "COMMIT"});
    ASSERT_TRUE(r.Step(r.a, 0));
    ASSERT_TRUE(r.Step(r.a, 1));
    r.HoldSyncs();
    ASSERT_TRUE(r.Parks(r.a, 2)) << Reply(r.a, 2);
    ASSERT_TRUE(r.Step(r.b, 0));
    ASSERT_TRUE(r.Step(r.b, 1));
    EXPECT_EQ(Reply(r.b, 1), "bal\\n10") << "the read covers the published commit";
    ASSERT_TRUE(r.Parks(r.b, 2)) << "the READ ONLY COMMIT did not wait: " << Reply(r.b, 2);
    r.rig->log_gate().FailSyncs();
    r.rig->log_gate().Release();
    ASSERT_TRUE(r.Ended(r.a, 2));
    ASSERT_TRUE(r.Ended(r.b, 2));
    EXPECT_TRUE(UnknownOutcome(Reply(r.a, 2))) << Reply(r.a, 2);
    EXPECT_TRUE(StartsWith(Reply(r.b, 2), "ERR") && !UnknownOutcome(Reply(r.b, 2)))
        << "a COMMIT that wrote nothing has a known outcome: " << Reply(r.b, 2);
}

TEST(CommitOutcomeRigTest, ADeferredStrictCommitWhoseSyncFailsIsUnknown) {
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    Recipe r(options, wal::DurabilityClass::kStrict);
    ASSERT_TRUE(r.Seed(kInt64Key));
    r.Start({kWork}, {"BEGIN", kWork, "COMMIT"});
    r.HoldSyncs();
    ASSERT_TRUE(r.Parks(r.a, 0)) << Reply(r.a, 0);
    r.rig->log_gate().FailSyncs();
    r.rig->log_gate().Release();
    ASSERT_TRUE(r.Ended(r.a, 0));
    EXPECT_TRUE(UnknownOutcome(Reply(r.a, 0))) << "autocommit: " << Reply(r.a, 0);
    // The log is stopped now: an explicit transaction's write is refused
    // before any commit, so its outcome is known and nothing says otherwise.
    ASSERT_TRUE(r.Step(r.b, 0));
    ASSERT_TRUE(r.Step(r.b, 1));
    EXPECT_TRUE(StartsWith(Reply(r.b, 1), "ERR") && !UnknownOutcome(Reply(r.b, 1)))
        << Reply(r.b, 1);
}

TEST(CommitOutcomeRigTest, AStrictCommitSyncedOnItsOwnStackWhoseSyncFailsIsUnknown) {
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    Recipe r(options, wal::DurabilityClass::kStrict);
    ASSERT_TRUE(r.Seed(kInt64Key));
    // A synchronous caller cannot park, so its `strict` commit syncs inline
    // (`WalManager::Commit`).
    Session strict;
    strict.set_durability(wal::DurabilityClass::kStrict);
    r.rig->log_gate().FailSyncs();
    const std::string reply = r.rig->core(0).dispatcher().Dispatch(kWork, &strict).response;
    EXPECT_TRUE(UnknownOutcome(reply)) << reply;
    EXPECT_TRUE(r.rig->wal().stopped());
}

TEST(CommitOutcomeRigTest, AStrictDdlCommitWhoseSyncFailsIsUnknown) {
    // A DDL's `strict` commit syncs on its statement's stack on any core
    // (`DefersCommit`), from a parking dispatcher too.
    TwoCoreRig::Options options;
    options.gated_log_sync = true;
    Recipe r(options, wal::DurabilityClass::kStrict);
    ASSERT_TRUE(r.Seed(kInt64Key));
    r.Start({"CREATE TABLE u (id int64)"}, {});
    r.rig->log_gate().FailSyncs();
    ASSERT_TRUE(r.Step(r.a, 0));
    EXPECT_TRUE(UnknownOutcome(Reply(r.a, 0))) << Reply(r.a, 0);
}

}  // namespace
}  // namespace kds::server
