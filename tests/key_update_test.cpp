#include "kds/server/command_dispatcher.hpp"

#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "retire_keys.hpp"
#include "view_text.hpp"

// **A key `UPDATE`** (KEY-AA-001-S5, K2 lifted; `docs/spec/heap-and-tuple.md`
// §4.1f; the proof's KU-1 to KU-10 and cells X19 to X27, X29,
// `instructions/v3.6.0/key-aa-001-s1-proof.md` §5, §9).
//
// `UPDATE t SET <tuple key> = n ... WHERE <tuple key> = c` on a btree is the
// old key's delete-mark and the new key's insert in one statement. Through
// SQL, on one core, with a lock table: the statement takes `X` on both keys.
// What each cell pins is named beside it; the crash cell (X23's cut log) is
// `key_rebind_crash_test.cpp`'s.

namespace kds::server {
namespace {

// The first field of every row a reply carries, in reply order.
std::vector<std::uint64_t> Ids(const std::string& response) {
    std::vector<std::uint64_t> ids;
    for (std::size_t i = 0; i < response.size();) {
        const std::size_t line_end = std::min(response.find("\\n", i), response.size());
        const std::size_t comma = response.find(',', i);
        if (comma != std::string::npos && comma < line_end) {
            const std::string digits = response.substr(i, comma - i);
            if (!digits.empty() &&
                std::all_of(digits.begin(), digits.end(),
                            [](unsigned char c) { return std::isdigit(c) != 0; })) {
                ids.push_back(std::stoull(digits));
            }
        }
        i = line_end + 2;
    }
    return ids;
}

using IdList = std::vector<std::uint64_t>;

class KeyUpdateTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto table = txn::LockTable::Create(/*core_count=*/1);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                     locks_.get());
        d_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                   /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kGroup,
                   exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                   /*access_statistics=*/true, &cabins_, &*mgr_);
        d_->set_locks(locks_.get());
    }

    std::string Run(const std::string& sql, Session* s = nullptr) {
        return d_->Dispatch(sql, s).response;
    }
    void Ok(const std::string& sql, const char* prefix, Session* s = nullptr) {
        const std::string out = Run(sql, s);
        ASSERT_EQ(out.rfind(prefix, 0), 0u) << sql << " -> " << out;
    }
    // A refusal's code, and the byte its text names where one is given.
    void Refused(const std::string& sql, StatusCode code, int byte = -1, Session* s = nullptr) {
        const DispatchOutcome out = d_->Dispatch(sql, s);
        EXPECT_EQ(out.status.code(), code) << sql << " -> " << out.response;
        if (byte >= 0) {
            EXPECT_NE(out.response.find("byte " + std::to_string(byte)), std::string::npos)
                << sql << " -> " << out.response;
        }
    }
    IdList All(const std::string& table, Session* s = nullptr) {
        return Ids(Run("SELECT * FROM " + table, s));
    }
    // 'L' live, 'D' delete-marked, '-' no keyed slot.
    char SlotOf(const std::string& table, std::uint64_t key) {
        return testing_retire::SlotOf(boot_->catalog, store_, table, key);
    }
    std::uint64_t Stat(const std::string& table, const char* field) {
        return std::stoull(
            testing_view::RelationField(*d_, "relation_stats", table, field).value_or("0"));
    }

    // Above `mgr_`, which releases its transactions' borrows through it.
    std::unique_ptr<txn::LockTable> locks_;
    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    stats::CabinStore cabins_;
    std::optional<CommandDispatcher> d_;
};

// KU-1, KU-2: the row is at its new key and at no old one, the old key is
// free, and the mark is past the new key.
TEST_F(KeyUpdateTest, TheRowMovesToItsNewKeyAndItsOldKeyIsFree) {
    Ok("CREATE TABLE t (id int64, v int64, label varchar) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1, 'five')", "INSERTED");
    Ok("INSERT INTO t VALUES (6, 2, 'six')", "INSERTED");

    Ok("UPDATE t SET id = 90 WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(All("t"), (IdList{6, 90}));
    EXPECT_EQ(Run("SELECT * FROM t WHERE id = 5").find("five"), std::string::npos);
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 90").find("90,1,five"), std::string::npos);
    EXPECT_EQ(SlotOf("t", 5), 'D') << "the old key is a delete-mark until it is retired";
    EXPECT_EQ(SlotOf("t", 90), 'L');

    // The other cells follow the key in one statement, and a key and a
    // column move together, the value read from the row as it was.
    Ok("UPDATE t SET id = 91, v = v + 10, label = 'moved' WHERE id = 90", "UPDATED 1");
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 91").find("91,11,moved"), std::string::npos);
    Ok("UPDATE t SET id = id + 1 WHERE id = 91", "UPDATED 1");
    EXPECT_EQ(All("t"), (IdList{6, 92}));

    // The old key is free (K1), and an issued id is above every key placed.
    Ok("INSERT INTO t VALUES (5, 7, 'again')", "INSERTED");
    const std::string issued = Run("INSERT INTO t (v, label) VALUES (0, 'issued')");
    ASSERT_EQ(issued.rfind("INSERTED", 0), 0u) << issued;
    EXPECT_EQ(All("t"), (IdList{5, 6, 92, 93})) << "the mark did not follow the new key";

    // No row named: nothing is written, and nothing refused.
    Ok("UPDATE t SET id = 300 WHERE id = 200", "UPDATED 0");
    Ok("UPDATE t SET id = 300 WHERE id = 6 AND v = 999", "UPDATED 0");
    EXPECT_EQ(All("t"), (IdList{5, 6, 92, 93}));
}

// An assignment that leaves the key as it is - what a client that writes
// every column sends - is an in-place UPDATE: no delete-mark, no new row.
TEST_F(KeyUpdateTest, AnAssignmentThatKeepsTheKeyIsAnUpdateInPlace) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE INDEX ix ON t (v)", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1)", "INSERTED");
    const std::uint64_t rebinds = Stat("t", "key_rebinds");

    Ok("UPDATE t SET id = 5, v = 7 WHERE id = 5", "UPDATED 1");
    Ok("UPDATE t SET v = v + 1, id = id + 0 WHERE id = 5", "UPDATED 1");
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 5").find("5,8"), std::string::npos);
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE v = 8")), (IdList{5}));
    EXPECT_EQ(SlotOf("t", 5), 'L');
    EXPECT_EQ(All("t"), (IdList{5}));
    EXPECT_EQ(Stat("t", "key_rebinds"), rebinds);
}

// KU-9 (X21): what is refused, by its code and the key assignment's byte,
// and KU-2's refusals of the new key. A refused statement writes nothing.
TEST_F(KeyUpdateTest, WhatIsRefusedIsRefusedByNameWithItsByte) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    for (int id : {5, 9, 10, 25}) {
        Ok("INSERT INTO t VALUES (" + std::to_string(id) + ", 1)", "INSERTED");
    }
    //          0         1         2
    //          0123456789012345678901234
    Refused("UPDATE t SET id = id + 15 WHERE id IN (10, 25)", StatusCode::kNotImplemented, 13);
    Refused("UPDATE t SET id = 99", StatusCode::kNotImplemented, 13);
    Refused("UPDATE t SET v = 2, id = 99 WHERE id > 5", StatusCode::kNotImplemented, 20);
    Refused("UPDATE t SET id = 99 WHERE v = 1", StatusCode::kNotImplemented, 13);
    // The new key, judged as a named INSERT's is.
    Refused("UPDATE t SET id = 9 WHERE id = 5", StatusCode::kAlreadyExists, 13);
    Refused("UPDATE t SET id = 0 WHERE id = 5", StatusCode::kOutOfRange);
    Refused("UPDATE t SET id = 0 - 4 WHERE id = 5", StatusCode::kOutOfRange);
    Refused("UPDATE t SET id = 'x' WHERE id = 5", StatusCode::kInvalidArgument);
    Refused("INSERT INTO t VALUES (5, 3) ON CONFLICT (id) DO UPDATE SET id = 77",
            StatusCode::kNotImplemented);
    EXPECT_EQ(All("t"), (IdList{5, 9, 10, 25}));
    EXPECT_EQ(SlotOf("t", 5), 'L');

    // Q13 (b): a heap's declared tuple key. Q16 (a): a hidden Keystone.
    Ok("CREATE TABLE h (id int64 PRIMARY KEY, v int64) HEAP", "CREATED");
    Ok("INSERT INTO h VALUES (1, 1)", "INSERTED");
    Refused("UPDATE h SET id = 2 WHERE id = 1", StatusCode::kNotImplemented, 13);
    Ok("CREATE TABLE hk (a int64) HEAP", "CREATED");
    Refused("UPDATE hk SET keyidentity = 9", StatusCode::kUnsupported, 14);
}

// KU-3 (X19, X27): an index the SET does not name gets the new row's entry,
// and the row's own unique value does not refuse it.
TEST_F(KeyUpdateTest, EveryIndexFindsTheRowAtItsNewKey) {
    Ok("CREATE TABLE t (id int64, code int64, v int64) BTREE", "CREATED");
    Ok("CREATE UNIQUE INDEX by_code ON t (code)", "CREATED");
    Ok("CREATE INDEX by_v ON t (v)", "CREATED");
    Ok("INSERT INTO t VALUES (5, 500, 1)", "INSERTED");
    Ok("INSERT INTO t VALUES (6, 600, 1)", "INSERTED");

    Ok("UPDATE t SET id = 50 WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE code = 500")), (IdList{50}));
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE v = 1")), (IdList{6, 50}));
    // The value is still held, by the row at its new key.
    Refused("INSERT INTO t VALUES (7, 500, 1)", StatusCode::kAlreadyExists);
    // A key UPDATE that also takes another row's unique value is refused,
    // and nothing of it is written.
    Refused("UPDATE t SET id = 51, code = 600 WHERE id = 50", StatusCode::kAlreadyExists);
    EXPECT_EQ(All("t"), (IdList{6, 50}));
    EXPECT_EQ(SlotOf("t", 50), 'L');
    // One that moves its unique value with its key frees the old value.
    Ok("UPDATE t SET id = 51, code = 501 WHERE id = 50", "UPDATED 1");
    Ok("INSERT INTO t VALUES (7, 500, 1)", "INSERTED");
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE code = 501")), (IdList{51}));
}

// KU-3 (X20): a Cabin on a column the SET does not name observes the new
// key, so a served read and the reverse check through it find the row.
TEST_F(KeyUpdateTest, ACabinOnAnUnassignedColumnServesTheRowAtItsNewKey) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE c (id int64, pid int64 REFERENCES p) BTREE", "CREATED");
    Ok("CREATE CABIN ON c(pid)", "CREATED");
    Ok("INSERT INTO p VALUES (1, 0)", "INSERTED");
    Ok("INSERT INTO c VALUES (5, 1)", "INSERTED");
    // Twice: the first read builds the set, the second is served from it.
    ASSERT_EQ(Ids(Run("SELECT * FROM c WHERE pid = 1")), (IdList{5}));
    ASSERT_EQ(Ids(Run("SELECT * FROM c WHERE pid = 1")), (IdList{5}));

    Ok("UPDATE c SET id = 50 WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(Ids(Run("SELECT * FROM c WHERE pid = 1")), (IdList{50}));
    Refused("DELETE FROM p WHERE id = 1", StatusCode::kFkViolation);
    EXPECT_EQ(All("p"), (IdList{1}));
}

// KU-5 (X22, Q3 (a)): a row a child references does not leave its key, as
// it is not deleted; with no child it does.
TEST_F(KeyUpdateTest, AReferencedRowsKeyUpdateIsRefusedAsItsDeleteIs) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE c (id int64, pid int64 REFERENCES p) BTREE", "CREATED");
    Ok("INSERT INTO p VALUES (1, 0)", "INSERTED");
    Ok("INSERT INTO p VALUES (2, 0)", "INSERTED");
    Ok("INSERT INTO c VALUES (5, 1)", "INSERTED");

    const DispatchOutcome removed = d_->Dispatch("DELETE FROM p WHERE id = 1");
    const DispatchOutcome moved = d_->Dispatch("UPDATE p SET id = 10 WHERE id = 1");
    EXPECT_EQ(removed.status.code(), StatusCode::kFkViolation) << removed.response;
    EXPECT_EQ(moved.status.code(), removed.status.code()) << moved.response;
    EXPECT_EQ(All("p"), (IdList{1, 2}));
    EXPECT_EQ(SlotOf("p", 1), 'L');
    Ok("UPDATE p SET id = 20 WHERE id = 2", "UPDATED 1");
    // The child's own key moves, its reference kept and still enforced.
    Ok("UPDATE c SET id = 6 WHERE id = 5", "UPDATED 1");
    Refused("DELETE FROM p WHERE id = 1", StatusCode::kFkViolation);
    // A key UPDATE that also names a parent is held to it.
    Refused("UPDATE c SET id = 7, pid = 99 WHERE id = 6", StatusCode::kFkViolation);
    Ok("UPDATE c SET id = 7, pid = 20 WHERE id = 6", "UPDATED 1");
    Ok("DELETE FROM p WHERE id = 1", "DELETED 1");
    Refused("DELETE FROM p WHERE id = 20", StatusCode::kFkViolation);
}

// X24: two keys swapped through a third in one transaction, and the same
// statements rolled back.
TEST_F(KeyUpdateTest, TwoKeysSwapThroughAThirdInOneTransaction) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (1, 111)", "INSERTED");
    Ok("INSERT INTO t VALUES (2, 222)", "INSERTED");
    const auto swap = [&](Session& s) {
        Ok("BEGIN", "BEGIN", &s);
        Ok("UPDATE t SET id = 100 WHERE id = 1", "UPDATED 1", &s);
        Ok("UPDATE t SET id = 1 WHERE id = 2", "UPDATED 1", &s);
        Ok("UPDATE t SET id = 2 WHERE id = 100", "UPDATED 1", &s);
        EXPECT_NE(Run("SELECT * FROM t WHERE id = 1", &s).find("1,222"), std::string::npos);
        EXPECT_NE(Run("SELECT * FROM t WHERE id = 2", &s).find("2,111"), std::string::npos);
    };
    {
        Session s;
        swap(s);
        // Another session reads neither move until the commit.
        EXPECT_NE(Run("SELECT * FROM t WHERE id = 1").find("1,111"), std::string::npos);
        Ok("ROLLBACK", "ROLLBACK", &s);
    }
    EXPECT_EQ(All("t"), (IdList{1, 2}));
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 1").find("1,111"), std::string::npos);
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 2").find("2,222"), std::string::npos);
    {
        Session s;
        swap(s);
        Ok("COMMIT", "COMMIT", &s);
    }
    EXPECT_EQ(All("t"), (IdList{1, 2}));
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 1").find("1,222"), std::string::npos);
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 2").find("2,111"), std::string::npos);
}

// A reader older than the key UPDATE keeps the row at its old key and reads
// none at the new one; a reader after it reads the reverse.
TEST_F(KeyUpdateTest, AnOlderReaderKeepsTheRowAtItsOldKey) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE INDEX ix ON t (v)", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1)", "INSERTED");
    Session before;
    Ok("SET ISOLATION LEVEL REPEATABLE READ", "", &before);
    Ok("BEGIN", "BEGIN", &before);
    ASSERT_EQ(All("t", &before), (IdList{5}));

    Ok("UPDATE t SET id = 50 WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(All("t", &before), (IdList{5}));
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE id = 50", &before)), (IdList{}));
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE v = 1", &before)), (IdList{5}));
    EXPECT_EQ(All("t"), (IdList{50}));
    EXPECT_EQ(Ids(Run("SELECT * FROM t WHERE v = 1")), (IdList{50}));
    Ok("COMMIT", "COMMIT", &before);
    EXPECT_EQ(All("t", &before), (IdList{50}));
}

// The new key by an expression: every SET value is evaluated against the
// row as read, the key's among them (`types.md` §3.2b).
TEST_F(KeyUpdateTest, AnExpressionOverTheKeyMovesItsRow) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 100)", "INSERTED");
    Ok("UPDATE t SET id = id + 10, v = v + id WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(All("t"), (IdList{15}));
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 15").find("15,105"), std::string::npos);
    Ok("UPDATE t SET id = id + 10 WHERE id = 5", "UPDATED 0");
}

// A refusal the insert raises after the delete-mark - here the row's encode,
// a value its column cannot hold - is undone whole: the row is at its old
// key with its old values, and nothing is at the new one (S5's review, M1).
// A foreign-key verdict is given before either write.
TEST_F(KeyUpdateTest, ARefusalAfterTheMarkLeavesTheRowAtItsOldKey) {
    Ok("CREATE TABLE p (id int64, v int64) BTREE", "CREATED");
    Ok("CREATE TABLE t (id int64, s int16, pid int64 REFERENCES p) BTREE", "CREATED");
    Ok("INSERT INTO p VALUES (1, 0)", "INSERTED");
    Ok("INSERT INTO t VALUES (5, 100, 1)", "INSERTED");

    const std::string encode = Run("UPDATE t SET id = 6, s = s * 1000 WHERE id = 5");
    EXPECT_EQ(encode.rfind("ERR", 0), 0u) << encode;
    EXPECT_EQ(SlotOf("t", 5), 'L') << encode;
    EXPECT_NE(SlotOf("t", 6), 'L');
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 5").find("5,100,1"), std::string::npos);

    const std::string parent = Run("UPDATE t SET id = 6, pid = 99 WHERE id = 5");
    EXPECT_NE(parent.find("FK_VIOLATION"), std::string::npos) << parent;
    EXPECT_EQ(SlotOf("t", 5), 'L');
    EXPECT_EQ(SlotOf("t", 6), '-') << "a foreign-key refusal wrote the new key";

    // The same inside a transaction, which the encode's refusal poisons.
    Session s;
    Ok("BEGIN", "BEGIN", &s);
    EXPECT_EQ(Run("UPDATE t SET id = 6, s = s * 1000 WHERE id = 5", &s).rfind("ERR", 0), 0u);
    Ok("ROLLBACK", "ROLLBACK", &s);
    EXPECT_EQ(All("t"), (IdList{5}));
    Ok("UPDATE t SET id = 6 WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(All("t"), (IdList{6}));
}

// A key freed by a committed key UPDATE and taken by another, under a
// reader older than both: the reader keeps the first row at the key, a later
// reader the second (the insert over a committed tombstone, §4.1d, reached
// through a key UPDATE).
TEST_F(KeyUpdateTest, AKeyUpdateOntoACommittedTombstoneKeepsAnOlderReadersRow) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 55), (6, 66)", "INSERTED");
    Session before;
    Ok("SET ISOLATION LEVEL REPEATABLE READ", "", &before);
    Ok("BEGIN", "BEGIN", &before);
    ASSERT_EQ(All("t", &before), (IdList{5, 6}));

    Ok("UPDATE t SET id = 7 WHERE id = 5", "UPDATED 1");
    Ok("UPDATE t SET id = 5 WHERE id = 6", "UPDATED 1");
    EXPECT_EQ(All("t"), (IdList{5, 7}));
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 5").find("5,66"), std::string::npos);
    EXPECT_EQ(All("t", &before), (IdList{5, 6}));
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 5", &before).find("5,55"), std::string::npos);
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 6", &before).find("6,66"), std::string::npos);
    Ok("COMMIT", "COMMIT", &before);
}

// KU-9 where a statement is registered: a template whose key UPDATE names
// its one row by a parameter is taken and moves the row at CALL; one that
// names no one row is refused when it is made.
TEST_F(KeyUpdateTest, ATemplatesKeyUpdateNamesItsRowByAParameter) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1)", "INSERTED");
    const std::string walk = Run(
        "CREATE TEMPLATE bad (k int64, n int64) AS UPDATE t SET id = $n WHERE v = $k; END");
    EXPECT_NE(walk.find("NOT_IMPLEMENTED"), std::string::npos) << walk;
    EXPECT_NE(walk.find("tuple key column 'id'"), std::string::npos) << walk;

    const std::string made = Run(
        "CREATE TEMPLATE mv (k int64, n int64) AS UPDATE t SET id = $n WHERE id = $k; END");
    ASSERT_EQ(made.rfind("ERR", 0), std::string::npos) << made;
    const std::string call = Run("CALL mv(5, 50)");
    EXPECT_EQ(call.rfind("ERR", 0), std::string::npos) << call;
    EXPECT_EQ(All("t"), (IdList{50}));
}

// KU-1: the new key held by another transaction's undecided insert is a
// wait, and the statement that meets it has written nothing.
TEST_F(KeyUpdateTest, ANewKeyAnotherWriterHoldsIsAWaitWithNothingWritten) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1)", "INSERTED");
    Session other;
    Ok("BEGIN", "BEGIN", &other);
    Ok("INSERT INTO t VALUES (50, 9)", "INSERTED", &other);

    Refused("UPDATE t SET id = 50 WHERE id = 5", StatusCode::kTxnConflict);
    EXPECT_EQ(SlotOf("t", 5), 'L') << "the old key was delete-marked before the wait";
    EXPECT_EQ(All("t"), (IdList{5}));
    // Inside a transaction the order shows (S5's review): a refused
    // statement there is not unwound until its ROLLBACK, so a delete-mark
    // written before the wait would still stand on the page.
    Session mover;
    Ok("BEGIN", "BEGIN", &mover);
    Refused("UPDATE t SET id = 50 WHERE id = 5", StatusCode::kTxnConflict, -1, &mover);
    EXPECT_EQ(SlotOf("t", 5), 'L') << "the old key was delete-marked before the wait";
    Ok("ROLLBACK", "ROLLBACK", &mover);
    Ok("ROLLBACK", "ROLLBACK", &other);
    Ok("UPDATE t SET id = 50 WHERE id = 5", "UPDATED 1");
    EXPECT_EQ(All("t"), (IdList{50}));

    // And the old key held: a row another transaction is updating.
    Ok("BEGIN", "BEGIN", &other);
    Ok("UPDATE t SET v = 2 WHERE id = 50", "UPDATED 1", &other);
    Refused("UPDATE t SET id = 51 WHERE id = 50", StatusCode::kTxnConflict);
    Ok("COMMIT", "COMMIT", &other);
    Ok("UPDATE t SET id = 51 WHERE id = 50", "UPDATED 1");
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 51").find("51,2"), std::string::npos);
}

// KU-7 (X25, Q4 (a), N-6): a Transition judges the row as continuing and
// the old key as freed.
TEST_F(KeyUpdateTest, ATransitionJudgesTheRowAsContinuingAndTheOldKeyAsFreed) {
    Ok("CREATE TABLE orders (id int64, status varchar, v int64) BTREE", "CREATED");
    Ok("CREATE TRANSITION order_status ON orders(status) "
       "ON INSERT ('NEW') "
       "ON UPDATE ('NEW' => 'CHECKED', 'CHECKED' => 'FINALIZED', 'CHECKED' => 'CANCELLED') "
       "ON DELETE FROM ('NEW', 'CANCELLED')",
       "CREATED");
    Ok("INSERT INTO orders VALUES (1, 'NEW', 0)", "INSERTED");
    Ok("INSERT INTO orders VALUES (2, 'NEW', 0)", "INSERTED");
    Ok("INSERT INTO orders VALUES (3, 'NEW', 0)", "INSERTED");
    Ok("UPDATE orders SET status = 'CHECKED' WHERE id = 2", "UPDATED 1");
    Ok("UPDATE orders SET status = 'CHECKED' WHERE id = 3", "UPDATED 1");
    Ok("UPDATE orders SET status = 'CANCELLED' WHERE id = 3", "UPDATED 1");

    // A non-initial, deletable state: the row moves, with no initial-state
    // check on its new key.
    Ok("UPDATE orders SET id = 30 WHERE id = 3", "UPDATED 1");
    EXPECT_NE(Run("SELECT * FROM orders WHERE id = 30").find("30,CANCELLED"), std::string::npos);
    // A state no DELETE may leave: the key is not freed by a move either.
    Refused("UPDATE orders SET id = 20 WHERE id = 2", StatusCode::kTransitionViolation);
    EXPECT_EQ(SlotOf("orders", 2), 'L');
    // The edge of a state the SET names is checked, with the key or not.
    Refused("UPDATE orders SET id = 10, status = 'FINALIZED' WHERE id = 1",
            StatusCode::kTransitionViolation);
    Ok("UPDATE orders SET id = 10, status = 'CHECKED' WHERE id = 1", "UPDATED 1");
    EXPECT_NE(Run("SELECT * FROM orders WHERE id = 10").find("10,CHECKED"), std::string::npos);
    // A key a key UPDATE freed is a new row's, held to an initial state.
    Refused("INSERT INTO orders VALUES (3, 'CANCELLED', 0)", StatusCode::kTransitionViolation);
    Ok("INSERT INTO orders VALUES (3, 'NEW', 0)", "INSERTED");
    EXPECT_EQ(All("orders"), (IdList{2, 3, 10, 30}));
}

// KU-6 (X26): the departure is reserved before the arrival, so a full group
// admits a key UPDATE that leaves its count and its sum as they are.
TEST_F(KeyUpdateTest, AFullAssertionGroupAdmitsAKeyUpdateThatLeavesItAsItIs) {
    struct Case {
        const char* check;
        const char* rows[2];
        const char* over;
    };
    const Case cases[] = {
        {"COUNT(*) <= 2", {"(1, 7, 1)", "(2, 7, 1)"}, "(3, 7, 1)"},
        {"SUM(qty) <= 10", {"(1, 7, 6)", "(2, 7, 4)"}, "(3, 7, 1)"},
    };
    int n = 0;
    for (const Case& c : cases) {
        SCOPED_TRACE(c.check);
        const std::string t = "trades" + std::to_string(n++);
        Ok("CREATE TABLE " + t + " (id int64, account int64, qty int64) BTREE", "CREATED");
        Ok("CREATE ASSERTION cap_" + t + " ON " + t + " GROUP BY (account) CHECK " + c.check,
           "CREATED");
        for (const char* row : c.rows) Ok("INSERT INTO " + t + " VALUES " + row, "INSERTED");
        Refused("INSERT INTO " + t + " VALUES " + c.over, StatusCode::kAssertionViolation);

        Ok("UPDATE " + t + " SET id = 20 WHERE id = 2", "UPDATED 1");
        EXPECT_EQ(Ids(Run("SELECT * FROM " + t + " WHERE account = 7")), (IdList{1, 20}));
        // Still full: the row was counted once, at its new key.
        Refused("INSERT INTO " + t + " VALUES " + c.over, StatusCode::kAssertionViolation);
        // And once it is deleted there, the group has room for one row.
        Ok("DELETE FROM " + t + " WHERE id = 20", "DELETED 1");
        Ok("INSERT INTO " + t + " VALUES " + c.over, "INSERTED");
        Refused("INSERT INTO " + t + " VALUES (4, 7, 4)", StatusCode::kAssertionViolation);
    }
}

// KU-10 (X29): an embedded key's column is the id spelled out, and updates
// the same way: the row is found by its new key columns and by no old one.
TEST_F(KeyUpdateTest, AnEmbeddedKeysColumnMovesTheRow) {
    Ok("CREATE TABLE e (a int32, b int16, v int64, PRIMARY KEY (a, b))", "CREATED");
    Ok("INSERT INTO e VALUES (1, 2, 12)", "INSERTED");
    Ok("INSERT INTO e VALUES (1, 3, 13)", "INSERTED");

    Ok("UPDATE e SET b = 7 WHERE a = 1 AND b = 2", "UPDATED 1");
    EXPECT_EQ(Run("SELECT a, b, v FROM e WHERE a = 1 AND b = 2").find("12"), std::string::npos);
    EXPECT_NE(Run("SELECT a, b, v FROM e WHERE a = 1 AND b = 7").find("1,7,12"),
              std::string::npos);
    Ok("UPDATE e SET a = 4, b = b + 1, v = 0 WHERE a = 1 AND b = 7", "UPDATED 1");
    EXPECT_NE(Run("SELECT a, b, v FROM e WHERE a = 4 AND b = 8").find("4,8,0"), std::string::npos);
    EXPECT_NE(Run("SELECT a, b, v FROM e WHERE a >= 1").find("1,3,13"), std::string::npos);
    // A key another row holds, a statement that pins the key in part, and an
    // assignment that keeps the key.
    Refused("UPDATE e SET a = 1, b = 3 WHERE a = 4 AND b = 8", StatusCode::kAlreadyExists);
    Refused("UPDATE e SET b = 9 WHERE a = 4", StatusCode::kNotImplemented);
    Ok("UPDATE e SET a = 4, v = 5 WHERE a = 4 AND b = 8", "UPDATED 1");
    EXPECT_NE(Run("SELECT a, b, v FROM e WHERE a = 4 AND b = 8").find("4,8,5"), std::string::npos);
    // The old key is free.
    Ok("INSERT INTO e VALUES (1, 2, 99)", "INSERTED");
    EXPECT_NE(Run("SELECT a, b, v FROM e WHERE a = 1 AND b = 2").find("1,2,99"),
              std::string::npos);
}

// KU-4 (X23's first half, H7): every spilled value is appended again for
// the new row, so the old tombstone's retire releases none the row names.
TEST_F(KeyUpdateTest, ASpilledValueIsAppendedAgainAndOutlivesTheOldKeysRetire) {
    const std::string wide(5000, 'w');
    Ok("CREATE TABLE t (id int64, s varchar(4096), n int64 NULL, d date, c char(8)) BTREE",
       "CREATED");
    Ok("INSERT INTO t VALUES (5, '" + wide + "', NULL, '2026-12-04', 'abc')", "INSERTED");
    const auto oid = boot_->catalog.FindTableOidByName(catalog::kNamespacePublic, "t");
    ASSERT_TRUE(oid.ok()) << oid.status().message();
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok()) << access.status().message();
    const auto spills_of = [&](std::uint64_t key) {
        std::vector<exec::SpillRef> spills;
        auto at = btree::BtreeLookup(store_, access.value()->desc_page_id, key);
        EXPECT_TRUE(at.ok()) << at.status().message();
        if (!at.ok()) return spills;
        auto tuple = heap::PageView(at.value().leaf.bytes()).ReadTuple(at.value().slot);
        EXPECT_TRUE(tuple.ok()) << tuple.status().message();
        if (tuple.ok()) {
            EXPECT_TRUE(exec::RowSpills(*access.value(), tuple.value().payload, spills).ok());
        }
        return spills;
    };
    const std::vector<exec::SpillRef> old_spills = spills_of(5);
    ASSERT_EQ(old_spills.size(), 1u);

    Ok("UPDATE t SET id = 50 WHERE id = 5", "UPDATED 1");
    const std::vector<exec::SpillRef> new_spills = spills_of(50);
    ASSERT_EQ(new_spills.size(), 1u);
    EXPECT_NE(new_spills[0], old_spills[0]) << "the two keys share a spilled value";
    const std::string expect = "50," + wide + ",NULL,2026-12-04,abc";
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 50").find(expect), std::string::npos);

    // The old key's tombstone retired, by the driver's step: its own value
    // goes, and the row's reads.
    auto stepped = d_->StepTombstoneRetire(64);
    ASSERT_TRUE(stepped.ok()) << stepped.status().message();
    EXPECT_EQ(SlotOf("t", 5), '-') << "the driver did not retire the old key's tombstone";
    storage::PageRef pin;
    EXPECT_FALSE(varheap::Fetch(store_,
                                varheap::VarHeapPtr{old_spills[0].first, old_spills[0].second},
                                pin)
                     .ok())
        << "the old key's spill is released";
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 50").find(expect), std::string::npos)
        << "a value the live row names was released";
}

// KU-8: RETURNING reads the row at its new key.
TEST_F(KeyUpdateTest, ReturningReadsTheRowAtItsNewKey) {
    Ok("CREATE TABLE t (id int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1)", "INSERTED");
    const std::string out = Run("UPDATE t SET id = 50, v = v + 1 WHERE id = 5 RETURNING id, v");
    EXPECT_NE(out.find("50,2"), std::string::npos) << out;
    EXPECT_EQ(out.find("5,1"), std::string::npos) << out;
    EXPECT_NE(out.find("UPDATED 1"), std::string::npos) << out;
}

// A dropped column's cell is carried as nothing, as an INSERT writes it.
TEST_F(KeyUpdateTest, ARowWithADroppedColumnMoves) {
    Ok("CREATE TABLE t (id int64, gone int64, v int64) BTREE", "CREATED");
    Ok("INSERT INTO t VALUES (5, 1, 2)", "INSERTED");
    Ok("ALTER TABLE t DROP COLUMN gone", "DROPPED");
    Ok("UPDATE t SET id = 50 WHERE id = 5", "UPDATED 1");
    EXPECT_NE(Run("SELECT * FROM t WHERE id = 50").find("50,2"), std::string::npos);
}

}  // namespace
}  // namespace kds::server
