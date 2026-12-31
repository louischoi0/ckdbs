// The commit of a transaction that wrote nothing (work order EQ, S1;
// `docs/spec/txn.md` §1, `docs/spec/wal.md` §6): a `READ WRITE`
// transaction that only read ends with no commit record and no sync of its
// own - its begin record closed by an unsynced `TXN_ABORT` (EQ-Q1 (b)) -
// and, like a `READ ONLY` one, is told `COMMIT` only once the log is
// durable up to the highest commit its views covered, at a rung that
// promises durability (EQ-Q2 (a), EQ-R2).
//
// The unsynced commit a reader can see is a `relaxed` writer's: published at
// its append, durable at the next drain, and the rig runs no drain.

#include "file_rig_crash.hpp"
#include "two_core_rig.hpp"
#include <string>

#include <gtest/gtest.h>

#include "kds/server/session.hpp"
#include "kds/wal/record.hpp"

namespace kds::server {
namespace {

using crash_rig::Mount;
using crash_rig::OpenFileRig;
using crash_rig::ReadSegment;
using crash_rig::StartsWith;
using crash_rig::TempDir;

class NoWriteCommitTest : public ::testing::Test {
protected:
    void SetUp() override {
        rig_ = OpenFileRig();
        ASSERT_NE(rig_, nullptr);
        ASSERT_TRUE(StartsWith(Run(0, "CREATE TABLE t (id int64, v int64) BTREE"), "CREATED"));
        ASSERT_TRUE(StartsWith(Run(0, "INSERT INTO t VALUES (1, 1)"), "INSERTED"));
    }

    CommandDispatcher& D(std::uint32_t core) { return rig_->core(core).dispatcher(); }
    std::string Run(std::uint32_t core, const std::string& sql, Session* s = nullptr) {
        return D(core).Dispatch(sql, s).response;
    }

    // A `relaxed` autocommit insert on core 0: visible at once, durable at
    // no sync of its own. Returns the log's append point after it.
    wal::Lsn UnsyncedInsert(std::uint64_t id) {
        Session w;
        EXPECT_EQ(Run(0, "SET DURABILITY RELAXED", &w), "SET durability=relaxed");
        EXPECT_TRUE(StartsWith(Run(0, "INSERT INTO t VALUES (" + std::to_string(id) + ", 7)", &w),
                               "INSERTED"));
        const wal::Lsn tip = rig_->wal().appended_lsn();
        EXPECT_LT(rig_->wal().durable_lsn(), tip) << "the cell needs an unsynced commit";
        return tip;
    }

    // Commit records registered, whatever the rung.
    std::uint64_t Commits() {
        const wal::WalStats& s = rig_->core(1).wal().stats();
        return s.group_commits + s.strict_commits + s.relaxed_commits;
    }

    std::unique_ptr<TwoCoreRig> rig_;
};

TEST_F(NoWriteCommitTest, AReadWriteTransactionThatOnlyReadAppendsNoCommitAndSyncsNothing) {
    Session s;
    const wal::WalStats before = rig_->core(1).wal().stats();
    ASSERT_TRUE(StartsWith(Run(1, "BEGIN", &s), "BEGIN trx_id="));
    const std::uint64_t id = s.transaction()->id();
    EXPECT_EQ(Run(1, "SELECT v FROM t WHERE id = 1", &s), "v\\n1");
    EXPECT_EQ(Run(1, "COMMIT", &s), "COMMIT trx_id=" + std::to_string(id));
    EXPECT_FALSE(s.in_explicit_txn());

    const wal::WalStats& after = rig_->core(1).wal().stats();
    EXPECT_EQ(after.group_commits, before.group_commits);
    EXPECT_EQ(after.strict_commits, before.strict_commits);
    EXPECT_EQ(after.syncs, before.syncs) << "a transaction that wrote nothing synced";
    EXPECT_EQ(rig_->visibility().InFlightCount(1), 0u);
    EXPECT_EQ(rig_->core(1).transactions().ActiveCount(), 0u);

    // Its begin is closed by an abort record, and no commit record names it.
    TempDir image;
    ASSERT_TRUE(rig_->Snapshot(image.path).ok());
    const auto seg = ReadSegment(image.path / "wal");
    ASSERT_TRUE(seg.has_value());
    int begins = 0, commits = 0, aborts = 0;
    for (std::size_t i = 0; i < seg->types.size(); ++i) {
        if (seg->txn_ids[i] != id) continue;
        begins += seg->types[i] == wal::RecordType::kTxnBegin;
        commits += seg->types[i] == wal::RecordType::kTxnCommit;
        aborts += seg->types[i] == wal::RecordType::kTxnAbort;
    }
    EXPECT_EQ(begins, 1);
    EXPECT_EQ(commits, 0);
    EXPECT_EQ(aborts, 1);
}

TEST_F(NoWriteCommitTest, ATransactionThatWroteOrClaimedKeepsItsCommit) {
    // EQ-R4: a write's commit is the one it always was.
    Session w;
    ASSERT_TRUE(StartsWith(Run(1, "BEGIN", &w), "BEGIN trx_id="));
    ASSERT_TRUE(StartsWith(Run(1, "UPDATE t SET v = 2 WHERE id = 1", &w), "UPDATED"));
    std::uint64_t commits = Commits();
    ASSERT_TRUE(StartsWith(Run(1, "COMMIT", &w), "COMMIT trx_id="));
    EXPECT_EQ(Commits(), commits + 1);
    EXPECT_EQ(Run(0, "SELECT v FROM t WHERE id = 1"), "v\\n2") << "the write did not stand";

    // A locking read holds `U` to the decide, so it is not "wrote nothing"
    // (EQ-R1's second line) and commits as it did.
    Session f;
    ASSERT_TRUE(StartsWith(Run(1, "BEGIN", &f), "BEGIN trx_id="));
    ASSERT_FALSE(StartsWith(Run(1, "SELECT * FROM t WHERE id = 1 FOR UPDATE", &f), "ERR"));
    commits = Commits();
    ASSERT_TRUE(StartsWith(Run(1, "COMMIT", &f), "COMMIT trx_id="));
    EXPECT_EQ(Commits(), commits + 1);
}

TEST_F(NoWriteCommitTest, ATransactionThatHeldAnAdvisoryKeyExclusiveCommitsAsOneThatWroteNothing) {
    // TXN-AC-001 R9, H4's second half, asked of the table: the statement is
    // that order's S2.
    Session s;
    ASSERT_TRUE(StartsWith(Run(1, "BEGIN", &s), "BEGIN trx_id="));
    txn::Transaction* t = s.transaction();
    ASSERT_TRUE(rig_->locks()
                    .TryAcquire(t->id(), txn::LockKey::Advisory(1001, 42),
                                txn::LockMode::kExclusive, t->borrows())
                    .value());
    const std::uint64_t commits = Commits();
    const std::uint64_t syncs = rig_->core(1).wal().stats().syncs;
    ASSERT_TRUE(StartsWith(Run(1, "COMMIT", &s), "COMMIT trx_id="));
    EXPECT_EQ(Commits(), commits);
    EXPECT_EQ(rig_->core(1).wal().stats().syncs, syncs);
    EXPECT_EQ(rig_->locks().EntryCount(), 0u) << "the key outlived its transaction";
}

// EQ-R2 for each kind of no-write end: what the reader saw is durable when it
// hears `COMMIT`, at `group` and `strict`; at `relaxed` nothing is waited for.
TEST_F(NoWriteCommitTest, WhatANoWriteTransactionReadIsDurableWhenItHearsCommit) {
    struct Cell {
        const char* rung;
        const char* begin;
        bool waits;
    };
    const Cell cells[] = {
        {"GROUP", "BEGIN", true},
        {"STRICT", "BEGIN", true},
        {"RELAXED", "BEGIN", false},
        {"GROUP", "BEGIN READ ONLY", true},
        {"STRICT", "BEGIN READ ONLY", true},
        {"RELAXED", "BEGIN READ ONLY", false},
    };
    std::uint64_t key = 100;
    for (const Cell& c : cells) {
        SCOPED_TRACE(std::string(c.begin) + " at " + c.rung);
        Session r;
        ASSERT_TRUE(StartsWith(Run(1, std::string("SET DURABILITY ") + c.rung, &r), "SET"));
        ASSERT_TRUE(StartsWith(Run(1, c.begin, &r), "BEGIN"));
        const wal::Lsn tip = UnsyncedInsert(++key);
        EXPECT_EQ(Run(1, "SELECT v FROM t WHERE id = " + std::to_string(key), &r), "v\\n7");
        ASSERT_TRUE(StartsWith(Run(1, "COMMIT", &r), "COMMIT trx_id="));
        if (c.waits) {
            EXPECT_GE(rig_->wal().durable_lsn(), tip) << "COMMIT answered over an unsynced read";
        } else {
            EXPECT_LT(rig_->wal().durable_lsn(), tip) << "a relaxed no-write end synced";
            ASSERT_TRUE(rig_->wal().Flush().ok());  // the next cell needs it unsynced afresh
        }
    }
}

TEST_F(NoWriteCommitTest, ACrashAfterANoWriteCommitLosesNothingTheClientRead) {
    // The cell the order asks for (EQ-S1): the crash is taken after the
    // reader's `COMMIT`, of the log as far as the writer put it - no flush -
    // and what the reader saw is there after production's mount.
    Session r;
    ASSERT_TRUE(StartsWith(Run(1, "BEGIN", &r), "BEGIN"));
    UnsyncedInsert(42);
    EXPECT_EQ(Run(1, "SELECT v FROM t WHERE id = 42", &r), "v\\n7");
    ASSERT_TRUE(StartsWith(Run(1, "COMMIT", &r), "COMMIT trx_id="));

    TempDir snap;
    ASSERT_TRUE(rig_->Snapshot(snap.path, /*flush_log=*/false).ok());
    rig_.reset();
    auto mounted = Mount(snap.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    CommandDispatcher& d = mounted.value()->dispatcher();
    EXPECT_EQ(d.Dispatch("SELECT v FROM t WHERE id = 42").response, "v\\n7");
}

TEST_F(NoWriteCommitTest, Kg063PinsAnAutocommitReadAtGroupAnsweringACommitTheNextCrashLoses) {
    // **Pins what is** (FU-S3, FU-R2): KG-063, `txn.md` §1. An autocommit
    // read mints its view over the published ceiling and waits for no sync,
    // so at `group` it answers a commit published at its append and not yet
    // durable - and a crash then takes the row back. The wrong answer pinned
    // is the read's `7` beside the mount's empty answer; FV's wait turns it.
    Session r;
    ASSERT_TRUE(StartsWith(Run(1, "SET DURABILITY GROUP", &r), "SET"));
    const wal::Lsn tip = UnsyncedInsert(43);
    EXPECT_EQ(Run(1, "SELECT v FROM t WHERE id = 43", &r), "v\\n7");
    EXPECT_LT(rig_->wal().durable_lsn(), tip) << "the read waited for the commit's sync";

    TempDir snap;
    ASSERT_TRUE(rig_->Snapshot(snap.path, /*flush_log=*/false).ok());
    rig_.reset();
    auto mounted = Mount(snap.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    EXPECT_EQ(mounted.value()->dispatcher().Dispatch("SELECT v FROM t WHERE id = 43").response,
              "v")
        << "the commit the read answered survived the crash";
}

TEST_F(NoWriteCommitTest, ATransactionThatWroteOnlyTheCatalogCommitsAndSurvivesACrash) {
    // EQ-R1 where it rests on the DDL lines alone - no user row, only catalog
    // rows: the transaction is not "wrote nothing", its `COMMIT` is a commit
    // record, and the table stands after a crash.
    Session s;
    ASSERT_TRUE(StartsWith(Run(1, "BEGIN", &s), "BEGIN trx_id="));
    ASSERT_TRUE(StartsWith(Run(1, "CREATE TABLE c (id int64, v int64) BTREE", &s), "CREATED"));
    EXPECT_FALSE(s.transaction()->wrote_nothing());
    const std::uint64_t commits = Commits();
    ASSERT_TRUE(StartsWith(Run(1, "COMMIT", &s), "COMMIT trx_id="));
    EXPECT_EQ(Commits(), commits + 1);

    TempDir snap;
    ASSERT_TRUE(rig_->Snapshot(snap.path, /*flush_log=*/false).ok());
    rig_.reset();
    auto mounted = Mount(snap.path);
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();
    EXPECT_EQ(mounted.value()->dispatcher().Dispatch("SELECT id FROM c").response, "id");
}

}  // namespace
}  // namespace kds::server
