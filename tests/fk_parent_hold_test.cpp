#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/exec/fk_check.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "kds/stats/cabin_store.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"

#include "act_on_fetch_store.hpp"

// **A foreign key's parent is held before it is read** (D9(a), AY-Q2 -
// `[quiet-wrong]` if reversed; `raft-marks-2026-09-30.md` §2). The forward
// check takes `IS` on the parent relation and `S` on the parent row, and only
// then descends. Reversed, a check that passes leaves a gap between its read
// and its hold in which a whole `DELETE` of the parent fits.
//
// That gap holds no page fetch, so no seam can put another core's `DELETE`
// in it, and the check-to-write window cell below passes with the order
// reversed - an `S` taken after the read still stands over the write. **What
// the order changes deterministically is whether the parent is read at all
// while its row is held**: with the `S` first, a writer's `X` refuses the ask
// before the descent; reversed, the descent reads the parent's leaf and then
// the ask is refused. The first cell watches that read (`ActOnFetchStore`),
// on one dispatcher with a lock table and a synchronous dispatch, where a
// refused hold is the refusal itself.
//
// **The check-to-write window is pinned here since BB-S3's review**, on one
// thread. Its two-core cell
// (`FkCrossCoreRigTest.AParentDeletedBetweenAChildsCheckAndItsWriteLeavesNoOrphan`)
// put its second row behind the `DELETE`'s walk by naming a key below `c`'s
// mark, which BB-R3 refuses before the row is written: it passed with nothing
// tested, and went.

namespace kds::server {
namespace {

class FkParentHoldTest : public ::testing::Test {
protected:
    // Above the manager, which releases its live transactions' borrows
    // through the table when it dies (`lock_family_test.cpp` says why).
    std::unique_ptr<txn::LockTable> locks_;

    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, /*now_unix_seconds=*/8000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto table = txn::LockTable::Create(/*core_count=*/1, /*max_locks_per_txn=*/1024);
        ASSERT_TRUE(table.ok()) << table.status().message();
        locks_ = std::move(table.value());
        txns_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                      locks_.get());
        // Two sessions' dispatchers over one catalog, manager and table:
        // `other_` runs what another session does inside a fetch seam.
        for (auto* d : {&dispatcher_, &other_}) {
            d->emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                       /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                       exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                       /*access_statistics=*/false, &cabins_, &*txns_);
            (*d)->set_locks(locks_.get());
        }

        ASSERT_EQ(Run("CREATE TABLE p (id int64, v int64) BTREE").rfind("CREATED", 0), 0u);
        ASSERT_EQ(Run("CREATE TABLE c (id int64, pid int64 REFERENCES p) BTREE").rfind("CREATED", 0),
                  0u);
        auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "p");
        ASSERT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        ASSERT_TRUE(access.ok()) << access.status().message();
        parent_leaf_ = access.value()->desc_page_id;  // one row: the root is the leaf
        auto child = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "c");
        ASSERT_TRUE(child.ok()) << child.status().message();
        auto child_access = boot_->catalog.InitTableAccess(child.value());
        ASSERT_TRUE(child_access.ok()) << child_access.status().message();
        child_leaf_ = child_access.value()->desc_page_id;
    }

    std::string Run(const std::string& sql) { return dispatcher_->Dispatch(sql).response; }
    std::string Run(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }
    // Another session's statement, on the second dispatcher.
    std::string Other(const std::string& sql) { return other_->Dispatch(sql).response; }

    // `p`'s row `tuple_key` still held at `X` by `session`'s transaction: in its
    // ledger, and in the table, where a foreign `X` is refused. Read here
    // rather than through another session's write, which the undecided
    // delete refuses whether the `X` is held or not.
    void ExpectRowXHeld(Session& session, std::uint64_t tuple_key) {
        auto p = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "p");
        ASSERT_TRUE(p.ok()) << p.status().message();
        const txn::LockKey row = txn::LockKey::Tuple(p.value(), tuple_key);
        ASSERT_NE(session.transaction(), nullptr);
        EXPECT_TRUE(session.transaction()->borrows().Holds(row))
            << "the violation dropped the row from the transaction's ledger";
        constexpr std::uint64_t kForeign = txn::kMaxTrxId;  // a holder, not a tuple key: no session's txn
        txn::LockHoldings scratch;
        auto foreign = locks_->TryAcquire(kForeign, row, txn::LockMode::kExclusive, scratch);
        ASSERT_TRUE(foreign.ok()) << foreign.status().message();
        EXPECT_FALSE(foreign.value()) << "the violation gave back the row's X in the table";
        locks_->Release(kForeign, scratch);
    }

    storage::InMemoryPageStore backing_{kFirstUserPageId};
    testing_race::ActOnFetchStore store_{backing_};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> txns_;
    stats::CabinStore cabins_;  // the instance's one store, as since AT-S7
    std::optional<CommandDispatcher> dispatcher_;
    std::optional<CommandDispatcher> other_;
    PageId parent_leaf_ = kInvalidPageId;
    PageId child_leaf_ = kInvalidPageId;
};

// **Mutation**: the `S` asked after `CheckParentPresent` in
// `ResolveForeignKeyParents` - the order AY-Q2 marks against. The child's
// statement then reads the parent's leaf before its hold is refused.
TEST_F(FkParentHoldTest, AParentRowHeldByAWriterIsNotReadBeforeTheChildHoldsIt) {
    Session writer;
    ASSERT_EQ(Run(writer, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(writer, "INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);

    bool read_while_held = false;
    store_.OnFetch(parent_leaf_, 1, [&] { read_while_held = true; });
    const std::string refused = Run("INSERT INTO c VALUES (7)");
    EXPECT_EQ(refused.rfind("ERR TXN_CONFLICT", 0), 0u) << refused;
    EXPECT_FALSE(read_while_held) << "the child read its parent before holding it: " << refused;

    // The converse: with the writer decided, the check holds and then reads.
    ASSERT_EQ(Run(writer, "COMMIT").rfind("COMMIT", 0), 0u);
    store_.OnFetch(parent_leaf_, 1, [&] { read_while_held = true; });
    EXPECT_EQ(Run("INSERT INTO c VALUES (7)").rfind("INSERTED", 0), 0u);
    EXPECT_TRUE(read_while_held) << "the check passed without descending the parent";
}

// **The check-to-write window** (E3 (ii); D9(a), `foreign-keys.md` §3a): a
// parent deleted after the child's check found it and before the child's
// row is written. Only the `S` the check holds to the decide closes it - the
// `DELETE` asks the row's `X` before it walks `c`, and is refused.
//
// The child-leaf seam is armed **from inside** the parent-leaf seam, so it
// can fire only once the check has started reading the parent: its first
// fetch of `c`'s leaf after that is the descent that places the row (an
// omitted tuple key, issued under that leaf's hold, BB-R2). One thread, as the cells
// above: the `DELETE` runs on the second dispatcher inside the fetch, and on
// the synchronous path a refused hold is the refusal.
//
// **Mutations**: the `S` given back once the check's descent has read the
// parent (AY-S5's (c)) - the `DELETE` walks an empty `c` and answers
// `DELETED 1`, and the child is written over no parent; the `S` given back
// and asked again under the row's leaf - the same, or the child refused.
TEST_F(FkParentHoldTest, AParentDeletedBetweenAChildsCheckAndItsWriteIsRefused) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (8, 0)").rfind("INSERTED", 0), 0u);

    std::string deleted;
    bool in_window = false;
    store_.OnFetch(parent_leaf_, 1, [&] {
        store_.OnFetch(child_leaf_, 1, [&] {
            in_window = true;
            deleted = Other("DELETE FROM p WHERE id = 8");
        });
    });
    const std::string inserted = Run("INSERT INTO c VALUES (8)");
    ASSERT_TRUE(in_window) << "the seam never ran; the cell tested nothing: " << inserted;
    ASSERT_EQ(inserted.rfind("INSERTED", 0), 0u) << inserted;
    EXPECT_EQ(deleted.rfind("ERR TXN_CONFLICT", 0), 0u)
        << "the DELETE ran inside the child's check-to-write window: " << deleted;
    EXPECT_EQ(Run("SELECT id FROM p WHERE id = 8"), "id\\n8")
        << "the DELETE answered '" << deleted << "' and the child of 8 has no parent";
}

// **The reverse check reads under a view minted after the parent row is
// held** (AY-S5's review). A `DELETE` whose view is older than a child it
// meets can read that child's earlier version as absent: `ResolveThroughUndo`
// answers "no version" where the chain ends at an insert the view cannot
// see. So a child inserted and committed after the `DELETE` began, then
// moved off the parent by a writer still open, was answered "no children" -
// and that writer's rollback put a reference to a deleted parent back.
//
// Driven on one thread: inside the `DELETE`'s first read of the child's
// leaf - row 1's reverse check, row 7's `X` not yet asked - another session
// inserts and commits `c(1, pid = 7)`, and a third moves it to 8 and stays
// open. The `DELETE` then holds 7 and walks.
//
// **Mutation**: the reverse check's view minted once per statement, at the
// `DELETE`'s start - `DeleteInner`'s shape at `826d15b`. The `DELETE`
// answers `DELETED 2` and the rollback leaves a child of 7 with no 7.
TEST_F(FkParentHoldTest, AChildCommittedAfterTheDeleteBeganIsSeenUnderItsMove) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (1, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (8, 1)").rfind("INSERTED", 0), 0u);

    Session mover;
    std::string inserted;
    std::string moved;
    store_.OnFetch(child_leaf_, 1, [&] {
        inserted = other_->Dispatch("INSERT INTO c VALUES (1, 7)").response;
        (void)other_->Dispatch("BEGIN", &mover);
        moved = other_->Dispatch("UPDATE c SET pid = 8 WHERE id = 1", &mover).response;
    });
    const std::string deleted = Run("DELETE FROM p WHERE v = 0");
    ASSERT_TRUE(store_.fired()) << "the seam never ran; the cell tested nothing";
    ASSERT_EQ(inserted.rfind("INSERTED", 0), 0u) << inserted;
    ASSERT_EQ(moved, "UPDATED 1");

    // Whatever the DELETE answered, the child's rollback references 7 again.
    ASSERT_EQ(other_->Dispatch("ROLLBACK", &mover).response.rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(Run("SELECT id FROM p WHERE id = 7"), "id\\n7")
        << "the DELETE answered '" << deleted << "' and left c(1, pid = 7) without its parent";
}

// ---- The Cabin's "no children" answer rests on D9(a) (AY-S6) --------------
//
// A set's count is fixed at `Find`, so an entry appended while the reverse
// check's loop runs is not in it, and a loop that exhausts clears the
// parent. That is sound only because no child can be *made* to reference a
// parent whose `DELETE` holds its row: the child's check asks `S` on that
// row, which the `DELETE`'s `X` refuses.
//
// Driven on one thread: inside the loop's verify of the one dead entry -
// the first fetch of the child's leaf - another session inserts a child of 7.
//
// **Mutation**: the forward check's `S` not asked. The insert passes on the
// parent's committed header, commits, and appends past the loop's count; the
// set clears 7, and the child is left referencing nothing. With the walk in
// place of the clearing return the same mutation leaves no orphan - the walk
// reads the committed child and refuses the `DELETE` - which is why the
// return, and not the walk, is what rests on the `S`.
TEST_F(FkParentHoldTest, AChildWrittenWhileTheSetIsReadCannotBeMadeToReferenceTheParent) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("CREATE CABIN ON c(pid)").rfind("CRE", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO c VALUES (1, 7)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("SELECT id FROM c WHERE pid = 7"), "id\\n1");  // banks 7's set
    ASSERT_EQ(Run("DELETE FROM c WHERE id = 1"), "DELETED 1");   // a dead entry

    std::string inserted;
    store_.OnFetch(child_leaf_, 1,
                   [&] { inserted = other_->Dispatch("INSERT INTO c VALUES (2, 7)").response; });
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    ASSERT_TRUE(store_.fired()) << "the seam never ran; the cell tested nothing";

    const bool child_written = inserted.rfind("INSERTED", 0) == 0;
    const bool parent_gone = deleted.rfind("DELETED 1", 0) == 0;
    EXPECT_FALSE(child_written && parent_gone) << "insert: " << inserted << "; delete: " << deleted;
    EXPECT_TRUE(parent_gone) << deleted;  // the set, drained, cleared it
}

// AY-Q8 through the Cabin: an `UPDATE` moving a child off 7 leaves its tuple key in
// 7's set (maintenance is append-only), and its page holds the new value, so
// the loop skips it as not a child of 7. A set the loop exhausts that way is
// not a "no children": the writer is undecided and its rollback puts the
// reference back. The loop gives the set up and the walk answers, waiting on
// that writer - here, on the synchronous path, refusing retryably.
//
// **Mutation**: a non-matching entry skipped whatever its writer's state -
// `DELETED 1`, and the rollback leaves a child of a deleted 7.
TEST_F(FkParentHoldTest, AChildMovedOffTheParentInABankedSetIsNotAClear) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (8, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("CREATE CABIN ON c(pid)").rfind("CRE", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO c VALUES (1, 7)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("SELECT id FROM c WHERE pid = 7"), "id\\n1");  // banks 7's set

    Session mover;
    ASSERT_EQ(Run(mover, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(mover, "UPDATE c SET pid = 8 WHERE id = 1"), "UPDATED 1");
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    EXPECT_EQ(deleted.rfind("ERR TXN_CONFLICT", 0), 0u) << deleted;

    ASSERT_EQ(Run(mover, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(Run("SELECT id FROM p WHERE id = 7"), "id\\n7")
        << "the DELETE answered '" << deleted << "' and left c(1, pid = 7) without its parent";
}

// ---- A column Cabin is witnessed at any position ---------------------------
//
// Both readers serve whatever `CabinOn` names - the compiled probe and the
// reverse check - so a write that witnessed only positions below 64 left a
// set banked for `pid`, at position 69 of `w`, missing every later child: the
// `SELECT` missed it and the parent's `DELETE`, its set drained, cleared 7
// over a committed child.
//
// **Mutation**: the witness loop skips `col >= 64` - the first cell's
// `SELECT` answers `id\n1`, and both cells' `DELETE` answers `DELETED 1`.
std::string CreateWideChild() {
    std::string wide = "CREATE TABLE w (id int64";
    for (int i = 1; i <= 68; ++i) wide += ", x" + std::to_string(i) + " int64 NULL";
    return wide + ", pid int64 REFERENCES p) BTREE";
}

TEST_F(FkParentHoldTest, AChildCabinAbovePosition63WitnessesEveryInsert) {
    ASSERT_EQ(Run(CreateWideChild()).rfind("CREATED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("CREATE CABIN ON w(x1)").rfind("CRE", 0), 0u);
    ASSERT_EQ(Run("CREATE CABIN ON w(pid)").rfind("CRE", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO w (id, pid) VALUES (1, 7)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("SELECT id FROM w WHERE pid = 7"), "id\\n1");  // banks 7's set

    ASSERT_EQ(Run("INSERT INTO w (id, pid) VALUES (2, 7)").rfind("INSERTED", 0), 0u);
    EXPECT_EQ(Run("SELECT id FROM w WHERE pid = 7"), "id\\n1\\n2");

    ASSERT_EQ(Run("DELETE FROM w WHERE id = 1"), "DELETED 1");  // a dead entry
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    EXPECT_NE(deleted.find("FK_VIOLATION"), std::string::npos)
        << "the DELETE answered '" << deleted << "' over w(2, pid = 7)";
}

// The high Cabin alone: once `x1`'s is dropped, no Cabin sits below 64, and
// an UPDATE moving a child onto 7 must still decode its row whole and be
// witnessed. A relation's Cabins were asked as a mask, so it was neither.
TEST_F(FkParentHoldTest, AChildCabinAbovePosition63AloneWitnessesAnUpdate) {
    ASSERT_EQ(Run(CreateWideChild()).rfind("CREATED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (8, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("CREATE CABIN ON w(x1)").rfind("CRE", 0), 0u);
    ASSERT_EQ(Run("CREATE CABIN ON w(pid)").rfind("CRE", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO w (id, pid) VALUES (1, 7)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO w (id, pid) VALUES (2, 8)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("SELECT id FROM w WHERE pid = 7"), "id\\n1");  // banks 7's set
    ASSERT_EQ(Run("DROP CABIN ON w(x1)").rfind("DROPPED CABIN", 0), 0u);

    ASSERT_EQ(Run("UPDATE w SET pid = 7 WHERE id = 2"), "UPDATED 1");
    ASSERT_EQ(Run("DELETE FROM w WHERE id = 1"), "DELETED 1");  // a dead entry
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    EXPECT_NE(deleted.find("FK_VIOLATION"), std::string::npos)
        << "the DELETE answered '" << deleted << "' over w(2, pid = 7)";
}


// ---- A failed check gives back the parent's `S`, whoever took it ----------
//
// AZ-S5, and AZ-R5 as amended (`raft-marks-2026-10-02.md` §2). D9(a) holds
// the parent row's `S` from before the descent to the decide. A check that
// finds no parent fails the statement `FK_VIOLATION` and poisons the
// transaction; kept, the `S` refused every insert of that parent key until
// the client's `ROLLBACK` (`TXN_CONFLICT` here, where a refused hold is the
// refusal; the 1 s fault net on a served session). The `S` goes; the
// relation's `IS` stays, since the statement's other parent keys stand
// under it, and so does a row `X` the transaction holds.
//
// **Mutations**: no release, killed by the release, held-before and
// intention cells; the `IS` released with the `S`, killed by the intention
// cell; the row's `X` released too, killed by the own-delete cell.

TEST_F(FkParentHoldTest, AFailedCheckGivesBackTheAbsentParentsHold) {
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (99)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;

    const std::string parent = Other("INSERT INTO p VALUES (99, 0)");
    EXPECT_EQ(parent.rfind("INSERTED", 0), 0u)
        << "the failed check still holds the absent parent: " << parent;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

// EZ-S1, KG-049: a statement refused for any reason but a violation gives
// its absent parents' `S` back too - here row 1's duplicate key, before row
// 2 ever reaches its check. No row of the statement stands on an absent
// parent, so the `S` guarded nothing. **Mutation**: the give-back at the
// row loop's exit removed, killed here.
TEST_F(FkParentHoldTest, AStatementRefusedForAnotherReasonGivesBackItsAbsentParentsToo) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO c VALUES (5, 7)").rfind("INSERTED", 0), 0u);
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (5, 7), (6, 98)");
    ASSERT_EQ(failed.find("FK_VIOLATION"), std::string::npos) << failed;
    ASSERT_NE(failed.find("row 1"), std::string::npos) << failed;

    const std::string parent = Other("INSERT INTO p VALUES (98, 0)");
    EXPECT_EQ(parent.rfind("INSERTED", 0), 0u)
        << "the refused statement still holds its absent parent: " << parent;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(FkParentHoldTest, AHoldTakenByAnEarlierStatementGoesWithTheViolationToo) {
    // A zero-row `UPDATE` resolves its SET's parent and holds its `S`
    // (`UPDATED 0`, byte-identical by design) - an `S` on an absent key the
    // transaction had before the failing statement asked. It goes too; a
    // statement re-run after a park, whose first run took the `S`, is the
    // same case.
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(child, "UPDATE c SET pid = 99 WHERE id = 12345").rfind("UPDATED 0", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (99)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;

    const std::string parent = Other("INSERT INTO p VALUES (99, 0)");
    EXPECT_EQ(parent.rfind("INSERTED", 0), 0u)
        << "the violation kept a hold an earlier statement took: " << parent;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(FkParentHoldTest, AParentTheTransactionDeletedKeepsItsRowXPastTheViolation) {
    // The one way a parent the check reads as absent can be held: this
    // transaction deleted it, under its own `X`. The violation gives back
    // the `S` only - there is none here - and the `X` keeps the row from
    // another session until the decide.
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(child, "DELETE FROM p WHERE id = 7").rfind("DELETED 1", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (7)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;

    ExpectRowXHeld(child, 7);
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(FkParentHoldTest, AParentHeldAtBothSAndXLosesOnlyItsSToTheViolation) {
    // The one shape where the release removes something beside an `X`: the
    // transaction took the parent's `S` for a child, removed the child, then
    // deleted the parent (its `X`), and a later child insert fails. The `S`
    // record goes; the `X` stays in the table and in the ledger.
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(child, "INSERT INTO c VALUES (7)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run(child, "DELETE FROM c WHERE pid = 7").rfind("DELETED 1", 0), 0u);
    ASSERT_EQ(Run(child, "DELETE FROM p WHERE id = 7").rfind("DELETED 1", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (7)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;

    ExpectRowXHeld(child, 7);
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(FkParentHoldTest, AFailedStatementGivesBackEveryAbsentParentItResolved) {
    // The hoist resolves every row's parents before any row is written, so a
    // statement naming two absent parents holds `S` on both and fails at the
    // first. Both go (`raft-marks-2026-10-02.md` §5): the second row is never
    // reached, and its parent's `S` protects no row either. A present
    // parent's `S` stays - the intention cell below pins it.
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (98), (99)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;

    const std::string reached = Other("INSERT INTO p VALUES (98, 0)");
    EXPECT_EQ(reached.rfind("INSERTED", 0), 0u) << reached;
    const std::string unreached = Other("INSERT INTO p VALUES (99, 0)");
    EXPECT_EQ(unreached.rfind("INSERTED", 0), 0u)
        << "the failed statement still holds the parent of a row it never reached: "
        << unreached;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(FkParentHoldTest, AValueThatIsNoIdFailsAndStillGivesBackTheAbsentParents) {
    // The first row's value names no row that can exist, so it fails with no
    // hold of its own; the hoist resolved the second row's absent parent,
    // and that `S` goes with the violation as any absent parent's does.
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (-9), (99)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;
    EXPECT_NE(failed.find("row id=-9 "), std::string::npos) << failed;

    const std::string parent = Other("INSERT INTO p VALUES (99, 0)");
    EXPECT_EQ(parent.rfind("INSERTED", 0), 0u)
        << "a violation on a value that is no id kept another absent parent's hold: " << parent;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(FkParentHoldTest, TheRelationsIntentionOutlivesAFailedChecksHold) {
    // One statement, an absent parent and a present one: the violation gives
    // back S(99) and keeps S(10) - and the `IS` on `p` both stood under. A
    // relation `X` on `p` must still be refused while S(10) is held.
    ASSERT_EQ(Run("INSERT INTO p VALUES (10, 0)").rfind("INSERTED", 0), 0u);
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    const std::string failed = Run(child, "INSERT INTO c VALUES (99), (10)");
    ASSERT_NE(failed.find("FK_VIOLATION"), std::string::npos) << failed;

    const std::string index = Other("CREATE INDEX pv ON p (v)");
    EXPECT_EQ(index.rfind("ERR TXN_CONFLICT", 0), 0u)
        << "a relation X was granted over a held parent row: " << index;
    EXPECT_EQ(Other("INSERT INTO p VALUES (99, 0)").rfind("INSERTED", 0), 0u);
    // A version claim passes the share (CP-S2b, CP-Q2 (a)): an `UPDATE` asks
    // `U(10)`, which S(10) admits, so this answers where it was refused
    // `TXN_CONFLICT` until CP-S2b - a wait that became a grant, not a pin
    // of the `S`.
    const std::string update = Other("UPDATE p SET v = 1 WHERE id = 10");
    EXPECT_EQ(update, "UPDATED 1") << "a parent UPDATE was refused by a child's key share: "
                                   << update;
    // And S(10) itself: a present parent's `S` is not an absent one's, and
    // an existence claim - the `DELETE`'s `X(10)` - is what it refuses.
    const std::string deleted = Other("DELETE FROM p WHERE id = 10");
    EXPECT_EQ(deleted.rfind("ERR TXN_CONFLICT", 0), 0u)
        << "the violation gave back a present parent's S: " << deleted;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

// ---- A parent under an open `UPDATE` is present (CP-S2b §8.3 C.1) ---------
//
// The child's `S` is admitted by the updater's `U`, so the descent runs and
// reads the parent's head busy: an overwrite over a live predecessor, not
// delete-marked. With a lock table that has one cause - every writer that
// places, delete-marks or retires holds `X`, which the `S` would have been
// refused by - and the hoist holds the verdict as present. This fixture
// dispatches synchronously (`clock_ = nullptr`, so nothing parks), and the
// conversion happens at the hoist before any park decision, so it holds
// here as on a served session. `AParentRowHeldByAWriterIsNotReadBeforeTheChildHoldsIt`
// above keeps the `INSERT` writer's refusal: a placement holds `X`.
//
// **Mutation**: the witness not read (the `kBusy` kept under a table) - the
// child is refused `TXN_CONFLICT` with the parent's leaf read.
TEST_F(FkParentHoldTest, AParentUnderAnOpenUpdateIsPresentToAChildsCheck) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    Session writer;
    ASSERT_EQ(Run(writer, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(writer, "UPDATE p SET v = 1 WHERE id = 7"), "UPDATED 1");

    // Inside a transaction, so the `S` the check holds outlives the statement
    // and the `DELETE` below meets it rather than the updater's `U` alone.
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    bool read_under_share = false;
    store_.OnFetch(parent_leaf_, 1, [&] { read_under_share = true; });
    const std::string inserted = Run(child, "INSERT INTO c VALUES (7)");
    EXPECT_EQ(inserted.rfind("INSERTED", 0), 0u)
        << "the child was refused by a parent whose version is being written: " << inserted;
    EXPECT_TRUE(read_under_share) << "the check passed without descending the parent";

    // The updater decided, the child's `S(7)` alone stands, and an existence
    // claim is refused by it; the child's commit makes the answer final.
    ASSERT_EQ(Run(writer, "COMMIT").rfind("COMMIT", 0), 0u);
    const std::string held = Other("DELETE FROM p WHERE id = 7");
    EXPECT_EQ(held.rfind("ERR TXN_CONFLICT", 0), 0u)
        << "the child's share did not refuse the parent's DELETE: " << held;
    ASSERT_EQ(Run(child, "COMMIT").rfind("COMMIT", 0), 0u);
    const std::string deleted = Other("DELETE FROM p WHERE id = 7");
    EXPECT_NE(deleted.find("FK_VIOLATION"), std::string::npos) << deleted;
    EXPECT_EQ(Run("SELECT v FROM p WHERE id = 7"), "v\\n1");
}

// A bulk `UPDATE`'s window is a range `U` (CP-S2b §8.3 C.3), admitted over
// the child's tuple `S` in the verify arm's scan (`Compatible(S, U)`); a
// bulk `DELETE`'s window is a range `X`, which the same scan refuses - here,
// synchronously, `TXN_CONFLICT`. Until CP-S2b the `UPDATE` was refused too.
TEST_F(FkParentHoldTest, ABulkUpdateWindowPassesAChildsShareAndABulkDeleteWaitsForIt) {
    ASSERT_EQ(Run("INSERT INTO p VALUES (7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO p VALUES (8, 0)").rfind("INSERTED", 0), 0u);
    Session child;
    ASSERT_EQ(Run(child, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Run(child, "INSERT INTO c VALUES (7)").rfind("INSERTED", 0), 0u);

    const std::string updated = Other("UPDATE p SET v = 1 WHERE id > 0 AND id < 100");
    EXPECT_EQ(updated, "UPDATED 2") << "a parent UPDATE's window was refused by a child's share: "
                                    << updated;
    const std::string deleted = Other("DELETE FROM p WHERE id > 0 AND id < 100");
    EXPECT_EQ(deleted.rfind("ERR TXN_CONFLICT", 0), 0u)
        << "a parent DELETE's window ran over a child's share: " << deleted;
    ASSERT_EQ(Run(child, "ROLLBACK").rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(Run("SELECT v FROM p WHERE id = 7"), "v\\n1");
}

// ---- A moved row's undo head, recycled before the walk (EX-S1, KG-051) -----
//
// The reverse check collects a row an undecided writer moved off the parent
// and reads its earlier version only after the leaf visit, under a check
// view that registers no lease. So the writer can end, the floor pass it,
// and a growth recycle the page that holds the row's head record before the
// walk reads it. **A rollback is the case that answers wrongly**: the row
// references the parent again, and the record now at the head's address is
// another row's, whose image names another parent - "no children", and the
// parent goes from under its child.
//
// Driven on one thread through the walk's own fetch of the undo page, which
// is the first thing between the visit and the walk a seam can stand on:
// inside it the mover rolls back and other rows' updates fill the log until
// one of their records sits at the head's address. The rows are one size, so
// a recycled page is refilled on the grid the head record lay on; the cell
// checks that a stranger's record is there before it reads the answer.
//
// **Mutation**: `ResolveThroughUndo` without its tuple key comparison and
// the reverse check without its recycle epoch comparison - the walk at
// `acbb5b13b`. The `DELETE` answers `DELETED 1` and `k(1)` is left
// referencing no parent. With the comparison alone (`da3df5af8`) the
// `DELETE` is refused `ERR undo chain of the row with tuple key 1 reached a
// record ...`, corruption named on a sound volume.
TEST_F(FkParentHoldTest, AMovedRowsUndoHeadRecycledBeforeTheWalkIsNotReadAsItsEarlierVersion) {
    constexpr int kStrangers = 600;
    for (int id : {7, 8, 9}) {
        ASSERT_EQ(Run("INSERT INTO p VALUES (" + std::to_string(id) + ", 0)").rfind("INSERTED", 0),
                  0u);
    }
    ASSERT_EQ(Run("CREATE TABLE k (id int64, pid int64 REFERENCES p, n int64) BTREE")
                  .rfind("CREATED", 0),
              0u);
    ASSERT_EQ(Run("INSERT INTO k VALUES (1, 7, 0)").rfind("INSERTED", 0), 0u);
    for (int id = 2; id < 2 + kStrangers; ++id) {
        ASSERT_EQ(Run("INSERT INTO k VALUES (" + std::to_string(id) + ", 9, 0)").rfind("INSERTED", 0),
                  0u);
    }
    // One stranger's update: one overwrite record of `k`'s row size.
    int next = 2;
    const auto bump = [&] {
        const int id = next;
        next = next + 1 < 2 + kStrangers ? next + 1 : 2;
        return other_->Dispatch("UPDATE k SET n = n + 1 WHERE id = " + std::to_string(id)).response;
    };
    // Updates until the log grows: the tail then holds that one record, so
    // every record after it lies on the grid of `k`'s record size.
    const auto grow = [&] {
        const auto live = undo_->LivePages();
        const auto recycled = undo_->PagesRecycled();
        for (int i = 0; i < kStrangers; ++i) {
            if (bump() != "UPDATED 1") return false;
            if (undo_->LivePages() != live || undo_->PagesRecycled() != recycled) return true;
        }
        return false;
    };
    ASSERT_TRUE(grow()) << "the log never grew";

    Session mover;
    ASSERT_EQ(other_->Dispatch("BEGIN", &mover).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(other_->Dispatch("UPDATE k SET pid = 8 WHERE id = 1", &mover).response, "UPDATED 1");
    auto k_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "k");
    ASSERT_TRUE(k_oid.ok()) << k_oid.status().message();
    auto k_access = boot_->catalog.InitTableAccess(k_oid.value());
    ASSERT_TRUE(k_access.ok()) << k_access.status().message();
    std::uint64_t head = txn::kNoUndoPtr;
    {
        auto at = btree::BtreeLookup(store_, k_access.value()->desc_page_id, 1);
        ASSERT_TRUE(at.ok()) << at.status().message();
        heap::PageView page(at.value().leaf.bytes());
        auto tuple = page.ReadTuple(at.value().slot);
        ASSERT_TRUE(tuple.ok()) << tuple.status().message();
        head = tuple.value().undo_ptr;
    }
    ASSERT_NE(head, txn::kNoUndoPtr);
    // The head's page filled by writers older than the `DELETE`, so it is
    // settled once the mover ends and is no longer the tail.
    ASSERT_TRUE(grow()) << "the head's page never filled";
    next = 2;  // each stranger written at most once inside the seam

    bool landed = false;
    std::string rolled_back;
    store_.OnFetch(txn::UndoPtrPageId(head), 1, [&] {
        rolled_back = other_->Dispatch("ROLLBACK", &mover).response;
        for (int i = 0; i < kStrangers && !landed; ++i) {
            if (bump() != "UPDATED 1") return;
            auto at_head = undo_->Read(head);
            // A stranger's own record, not bytes read off the grid: its key
            // is one of the rows this cell wrote.
            landed = at_head.ok() && at_head.value().type == txn::UndoRecordType::kOverwrite &&
                     at_head.value().tuple_key >= 2 &&
                     at_head.value().tuple_key < 2 + static_cast<std::uint64_t>(kStrangers);
        }
    });
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    ASSERT_TRUE(store_.fired()) << "the walk never read the head's page; the cell tested nothing";
    ASSERT_EQ(rolled_back.rfind("ROLLBACK", 0), 0u) << rolled_back;
    ASSERT_TRUE(landed) << "no stranger's record reached the head's address; the cell tested nothing";

    EXPECT_EQ(Run("SELECT pid FROM k WHERE id = 1"), "pid\\n7");
    EXPECT_EQ(Run("SELECT id FROM p WHERE id = 7"), "id\\n7")
        << "the DELETE answered '" << deleted << "' and left k(1, pid = 7) without its parent";
    // Re-checked, not refused as corruption (KG-051): the page's reuse moved
    // the undo recycle epoch under the walk, so the walk's `Corruption` is
    // not read and the second collection finds the row the rollback
    // restored, a live child of 7.
    EXPECT_NE(deleted.find("FK_VIOLATION"), std::string::npos)
        << "a head record that is another row's was not re-checked: " << deleted;
}

// **The record at the recycled head's address is another relation's row with
// the same Keystone id** (KG-051's first leftover). An undo record names no
// relation (`txn.md` §3.3), so `ResolveThroughUndo`'s tuple key comparison
// passes it: `s(1)`'s before-image, of `k`'s row size and naming parent 9,
// is read as `k(1)`'s earlier version - "no children" of 7.
//
// The rig is the cell's above. The fillers are `k`'s own rows, written until
// the next record would land on the head's address; that one write is
// `s(1)`'s. `s(1)`'s earlier writer is its insert, decided before the
// `DELETE` began, so the walk stops at that record.
//
// **Mutation**: the reverse check without its recycle epoch comparison
// (`UndoLog::RecycleEpoch`) - the check at `da3df5af8`. The `DELETE` answers
// `DELETED 1` and `k(1)` is left referencing no parent.
TEST_F(FkParentHoldTest,
       AMovedRowsUndoHeadRecycledToAnotherRelationsRowOfItsKeyIsNotReadAsItsVersion) {
    constexpr int kStrangers = 600;
    for (int id : {7, 8, 9}) {
        ASSERT_EQ(Run("INSERT INTO p VALUES (" + std::to_string(id) + ", 0)").rfind("INSERTED", 0),
                  0u);
    }
    ASSERT_EQ(Run("CREATE TABLE k (id int64, pid int64 REFERENCES p, n int64) BTREE")
                  .rfind("CREATED", 0),
              0u);
    // `k`'s shape, so its rows and their undo records are `k`'s size.
    ASSERT_EQ(Run("CREATE TABLE s (id int64, pid int64, n int64) BTREE").rfind("CREATED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO k VALUES (1, 7, 0)").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Run("INSERT INTO s VALUES (1, 9, 0)").rfind("INSERTED", 0), 0u);
    for (int id = 2; id < 2 + kStrangers; ++id) {
        ASSERT_EQ(Run("INSERT INTO k VALUES (" + std::to_string(id) + ", 9, 0)").rfind("INSERTED", 0),
                  0u);
    }
    const auto root_of = [&](const char* name) {
        auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, name);
        EXPECT_TRUE(oid.ok()) << oid.status().message();
        auto access = boot_->catalog.InitTableAccess(oid.value());
        EXPECT_TRUE(access.ok()) << access.status().message();
        return access.value()->desc_page_id;
    };
    const PageId k_root = root_of("k");
    const PageId s_root = root_of("s");
    // A row's head record, read off its leaf.
    const auto head_of = [&](PageId root, std::uint64_t id) {
        auto at = btree::BtreeLookup(store_, root, id);
        EXPECT_TRUE(at.ok()) << at.status().message();
        heap::PageView page(at.value().leaf.bytes());
        auto tuple = page.ReadTuple(at.value().slot);
        EXPECT_TRUE(tuple.ok()) << tuple.status().message();
        return tuple.value().undo_ptr;
    };
    int next = 2;
    int last = 0;  // the filler the last bump wrote
    const auto bump = [&] {
        last = next;
        next = next + 1 < 2 + kStrangers ? next + 1 : 2;
        return other_->Dispatch("UPDATE k SET n = n + 1 WHERE id = " + std::to_string(last)).response;
    };
    const auto grow = [&] {
        const auto live = undo_->LivePages();
        const auto recycled = undo_->PagesRecycled();
        for (int i = 0; i < kStrangers; ++i) {
            if (bump() != "UPDATED 1") return false;
            if (undo_->LivePages() != live || undo_->PagesRecycled() != recycled) return true;
        }
        return false;
    };
    ASSERT_TRUE(grow()) << "the log never grew";
    // The new tail's one record: the grid's origin on the head's page.
    const std::uint64_t first = head_of(k_root, static_cast<std::uint64_t>(last));

    Session mover;
    ASSERT_EQ(other_->Dispatch("BEGIN", &mover).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(other_->Dispatch("UPDATE k SET pid = 8 WHERE id = 1", &mover).response, "UPDATED 1");
    const std::uint64_t head = head_of(k_root, 1);
    ASSERT_NE(head, txn::kNoUndoPtr);
    ASSERT_EQ(txn::UndoPtrPageId(head), txn::UndoPtrPageId(first));
    ASSERT_GT(txn::UndoPtrOffset(head), txn::UndoPtrOffset(first));
    const auto record = txn::UndoPtrOffset(head) - txn::UndoPtrOffset(first);
    ASSERT_TRUE(grow()) << "the head's page never filled";
    next = 2;  // each filler written at most once inside the seam

    bool landed = false;
    std::string rolled_back;
    store_.OnFetch(txn::UndoPtrPageId(head), 1, [&] {
        rolled_back = other_->Dispatch("ROLLBACK", &mover).response;
        for (int i = 0; i < kStrangers; ++i) {
            if (bump() != "UPDATED 1") return;
            const std::uint64_t at = head_of(k_root, static_cast<std::uint64_t>(last));
            if (txn::UndoPtrPageId(at) != txn::UndoPtrPageId(head) ||
                txn::UndoPtrOffset(at) + record != txn::UndoPtrOffset(head)) {
                continue;
            }
            // The next record lands on the head's address: `s(1)`'s.
            if (other_->Dispatch("UPDATE s SET n = n + 1 WHERE id = 1").response != "UPDATED 1") {
                return;
            }
            auto at_head = undo_->Read(head);
            landed = head_of(s_root, 1) == head && at_head.ok() &&
                     at_head.value().type == txn::UndoRecordType::kOverwrite &&
                     at_head.value().tuple_key == 1;
            return;
        }
    });
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    ASSERT_TRUE(store_.fired()) << "the walk never read the head's page; the cell tested nothing";
    ASSERT_EQ(rolled_back.rfind("ROLLBACK", 0), 0u) << rolled_back;
    ASSERT_TRUE(landed) << "s(1)'s record did not reach the head's address; the cell tested nothing";

    EXPECT_EQ(Run("SELECT pid FROM k WHERE id = 1"), "pid\\n7");
    EXPECT_EQ(Run("SELECT id FROM p WHERE id = 7"), "id\\n7")
        << "the DELETE answered '" << deleted << "' and left k(1, pid = 7) without its parent";
    EXPECT_NE(deleted.find("FK_VIOLATION"), std::string::npos)
        << "the re-check did not answer by the child the rollback restored: " << deleted;
}

// **The mover's own second record, read as a version once the floor passes
// it** (found beside KG-051's cure; no page is recycled here). The mover
// moves `k(1)` off 7 and writes the row again; the check collects the row,
// the mover rolls back and a reclamation pass raises the floor past its id
// before the walk steps back. The head record's earlier writer is the mover
// itself, which the check's unregistered view now answers visible (an id
// below the floor), so the mover's first version - `pid = 8`, never
// committed - is read as the row's state: "no children" of 7.
//
// **Mutation**: the reverse check trusting a walk whose row's writer its
// view sees afterwards. The `DELETE` answers `DELETED 1`.
TEST_F(FkParentHoldTest, AMovedRowsWriterPassedByTheFloorBeforeTheWalkIsNotReadAsCommitted) {
    for (int id : {7, 8}) {
        ASSERT_EQ(Run("INSERT INTO p VALUES (" + std::to_string(id) + ", 0)").rfind("INSERTED", 0),
                  0u);
    }
    ASSERT_EQ(Run("CREATE TABLE k (id int64, pid int64 REFERENCES p, n int64) BTREE")
                  .rfind("CREATED", 0),
              0u);
    ASSERT_EQ(Run("INSERT INTO k VALUES (1, 7, 0)").rfind("INSERTED", 0), 0u);

    Session mover;
    ASSERT_EQ(other_->Dispatch("BEGIN", &mover).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(other_->Dispatch("UPDATE k SET pid = 8 WHERE id = 1", &mover).response, "UPDATED 1");
    ASSERT_EQ(other_->Dispatch("UPDATE k SET n = 5 WHERE id = 1", &mover).response, "UPDATED 1");
    auto k_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "k");
    ASSERT_TRUE(k_oid.ok()) << k_oid.status().message();
    auto k_access = boot_->catalog.InitTableAccess(k_oid.value());
    ASSERT_TRUE(k_access.ok()) << k_access.status().message();
    std::uint64_t head = txn::kNoUndoPtr;
    std::uint64_t mover_id = 0;
    {
        auto at = btree::BtreeLookup(store_, k_access.value()->desc_page_id, 1);
        ASSERT_TRUE(at.ok()) << at.status().message();
        heap::PageView page(at.value().leaf.bytes());
        auto tuple = page.ReadTuple(at.value().slot);
        ASSERT_TRUE(tuple.ok()) << tuple.status().message();
        head = tuple.value().undo_ptr;
        mover_id = tuple.value().trx_id;
    }
    ASSERT_NE(head, txn::kNoUndoPtr);
    const auto recycled = undo_->PagesRecycled();

    std::string rolled_back;
    bool passed = false;
    store_.OnFetch(txn::UndoPtrPageId(head), 1, [&] {
        rolled_back = other_->Dispatch("ROLLBACK", &mover).response;
        // Any core's pass: a commit's, an undo growth's, an idle burn's.
        (void)txns_->visibility().Reclaim();
        passed = txns_->visibility().Floor() > mover_id;
    });
    const std::string deleted = Run("DELETE FROM p WHERE id = 7");
    ASSERT_TRUE(store_.fired()) << "the walk never read the head's page; the cell tested nothing";
    ASSERT_EQ(store_.watched_modes().front(), 'S') << "the seam stood on a write, not the walk";
    ASSERT_EQ(rolled_back.rfind("ROLLBACK", 0), 0u) << rolled_back;
    ASSERT_TRUE(passed) << "the floor did not pass the mover; the cell tested nothing";
    ASSERT_EQ(undo_->PagesRecycled(), recycled) << "a page was recycled; this is the other cell";

    EXPECT_EQ(Run("SELECT pid FROM k WHERE id = 1"), "pid\\n7");
    EXPECT_EQ(Run("SELECT id FROM p WHERE id = 7"), "id\\n7")
        << "the DELETE answered '" << deleted << "' and left k(1, pid = 7) without its parent";
    EXPECT_NE(deleted.find("FK_VIOLATION"), std::string::npos)
        << "the re-check did not answer by the child the rollback restored: " << deleted;
}

// **A page reused before the check's first epoch load, whose writer committed
// after the check's view was minted.** The undo purge reuses a page once its
// writers' commits are visible to every registered snapshot, and the check's
// view is none: read under it, `k(1)`'s committed version is one the view
// cannot see, so the walk steps on into the reused page with an equal epoch
// pair. The floor is held where it stands, or it would answer for the writer.
//
// **Mutation**: the walk read under the caller's snapshot instead of one
// taken after the load. The check answers `Corruption`, a stranger's record
// read as `k(1)`'s.
TEST_F(FkParentHoldTest, AMovedRowIsReadUnderASnapshotTakenAfterTheRecycleEpoch) {
    constexpr int kStrangers = 600;
    for (int id : {7, 8, 9}) {
        ASSERT_EQ(Run("INSERT INTO p VALUES (" + std::to_string(id) + ", 0)").rfind("INSERTED", 0),
                  0u);
    }
    ASSERT_EQ(Run("CREATE TABLE k (id int64, pid int64 REFERENCES p, n int64) BTREE")
                  .rfind("CREATED", 0),
              0u);
    ASSERT_EQ(Run("INSERT INTO k VALUES (1, 7, 0)").rfind("INSERTED", 0), 0u);
    for (int id = 2; id < 2 + kStrangers; ++id) {
        ASSERT_EQ(Run("INSERT INTO k VALUES (" + std::to_string(id) + ", 9, 0)").rfind("INSERTED", 0),
                  0u);
    }
    txns_->visibility().SetHorizonReclaimGap(txn::kMaxTrxId);
    auto k_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "k");
    ASSERT_TRUE(k_oid.ok()) << k_oid.status().message();
    auto k_access = boot_->catalog.InitTableAccess(k_oid.value());
    ASSERT_TRUE(k_access.ok()) << k_access.status().message();
    const auto head_of_1 = [&] {
        auto at = btree::BtreeLookup(store_, k_access.value()->desc_page_id, 1);
        EXPECT_TRUE(at.ok()) << at.status().message();
        heap::PageView page(at.value().leaf.bytes());
        auto tuple = page.ReadTuple(at.value().slot);
        EXPECT_TRUE(tuple.ok()) << tuple.status().message();
        return std::pair{tuple.value().trx_id, tuple.value().undo_ptr};
    };

    const txn::ReadView view = txns_->MintCheckView(txn::kNoTrxId);
    ASSERT_EQ(Other("UPDATE k SET n = n + 1 WHERE id = 1"), "UPDATED 1");
    const auto [writer, record] = head_of_1();
    ASSERT_FALSE(view.Visible(writer));
    bool reused = false;
    for (int round = 0; round < 8 && !reused; ++round) {
        for (int id = 2; id < 2 + kStrangers && !reused; ++id) {
            ASSERT_EQ(Other("UPDATE k SET n = n + 1 WHERE id = " + std::to_string(id)), "UPDATED 1");
            auto at_record = undo_->Read(record);
            reused = !at_record.ok() || at_record.value().tuple_key != 1;
        }
    }
    ASSERT_TRUE(reused) << "the committed writer's page was not reused; the cell tested nothing";
    ASSERT_FALSE(view.Visible(writer)) << "the floor passed the writer; the cell tested nothing";

    Session mover;
    ASSERT_EQ(other_->Dispatch("BEGIN", &mover).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(other_->Dispatch("UPDATE k SET pid = 8 WHERE id = 1", &mover).response, "UPDATED 1");
    exec::FkReverseOptions options;
    options.undo = &*undo_;
    auto outcome = exec::CheckNoChildReferences(store_, *k_access.value(), /*child_column_no=*/1,
                                                /*parent_tuple_key=*/7, view, options,
                                                /*budget=*/nullptr);
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();
    EXPECT_EQ(outcome.value().verdict, exec::FkVerdict::kBusy);
    EXPECT_EQ(outcome.value().busy_trx, head_of_1().first);
}

// **The mover commits while the check walks and its page is reused before
// the read**: its commit is past the check's snapshot and the floor is held,
// so nothing but the recycle epoch says that the walk read a stranger's
// record. **Mutation**: the epoch's increment dropped (`UndoLog::TailFor`).
TEST_F(FkParentHoldTest, APageReusedUnderTheWalkByItsWritersCommitIsReadAgain) {
    constexpr int kStrangers = 600;
    for (int id : {7, 8, 9}) {
        ASSERT_EQ(Run("INSERT INTO p VALUES (" + std::to_string(id) + ", 0)").rfind("INSERTED", 0),
                  0u);
    }
    ASSERT_EQ(Run("CREATE TABLE k (id int64, pid int64 REFERENCES p, n int64) BTREE")
                  .rfind("CREATED", 0),
              0u);
    ASSERT_EQ(Run("INSERT INTO k VALUES (1, 7, 0)").rfind("INSERTED", 0), 0u);
    for (int id = 2; id < 2 + kStrangers; ++id) {
        ASSERT_EQ(Run("INSERT INTO k VALUES (" + std::to_string(id) + ", 9, 0)").rfind("INSERTED", 0),
                  0u);
    }
    txns_->visibility().SetHorizonReclaimGap(txn::kMaxTrxId);
    auto k_oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "k");
    ASSERT_TRUE(k_oid.ok()) << k_oid.status().message();
    auto k_access = boot_->catalog.InitTableAccess(k_oid.value());
    ASSERT_TRUE(k_access.ok()) << k_access.status().message();

    Session mover;
    ASSERT_EQ(other_->Dispatch("BEGIN", &mover).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(other_->Dispatch("UPDATE k SET pid = 8 WHERE id = 1", &mover).response, "UPDATED 1");
    std::uint64_t head = txn::kNoUndoPtr;
    std::uint64_t mover_id = 0;
    {
        auto at = btree::BtreeLookup(store_, k_access.value()->desc_page_id, 1);
        ASSERT_TRUE(at.ok()) << at.status().message();
        heap::PageView page(at.value().leaf.bytes());
        auto tuple = page.ReadTuple(at.value().slot);
        ASSERT_TRUE(tuple.ok()) << tuple.status().message();
        head = tuple.value().undo_ptr;
        mover_id = tuple.value().trx_id;
    }

    const txn::ReadView view = txns_->MintCheckView(txn::kNoTrxId);
    bool reused = false;
    store_.OnFetch(txn::UndoPtrPageId(head), 1, [&] {
        if (other_->Dispatch("COMMIT", &mover).response.rfind("COMMIT", 0) != 0) return;
        for (int round = 0; round < 8 && !reused; ++round) {
            for (int id = 2; id < 2 + kStrangers && !reused; ++id) {
                if (Other("UPDATE k SET n = n + 1 WHERE id = " + std::to_string(id)) != "UPDATED 1") {
                    return;
                }
                auto at_record = undo_->Read(head);
                reused = !at_record.ok() || at_record.value().tuple_key != 1;
            }
        }
    });
    exec::FkReverseOptions options;
    options.undo = &*undo_;
    auto outcome = exec::CheckNoChildReferences(store_, *k_access.value(), /*child_column_no=*/1,
                                                /*parent_tuple_key=*/7, view, options,
                                                /*budget=*/nullptr);
    ASSERT_TRUE(store_.fired()) << "the walk never read the head's page; the cell tested nothing";
    ASSERT_TRUE(reused) << "the mover's page was not reused; the cell tested nothing";
    ASSERT_FALSE(view.Visible(mover_id)) << "the floor passed the mover; the cell tested nothing";
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();
    EXPECT_EQ(outcome.value().verdict, exec::FkVerdict::kPass);
}

}  // namespace
}  // namespace kds::server
