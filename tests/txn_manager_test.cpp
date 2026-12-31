#include "kds/txn/manager.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "kds/stats/txn_stats.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/recovery_undo.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/sched/clock.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/recovery.hpp"
#include "kds/wal/stamp_audit.hpp"
#include "act_on_fetch_store.hpp"

// docs/spec/txn.md sections 1, 5 and 6: the two levels' read views,
// first-updater-wins, and rollback's compensations.
//
// Deterministic and socket-free (rules.md section 4): an InMemoryPageStore
// and no WalManager, which is the unlogged path. The *logged* half - that
// the compensation records reach the device - is txn_rollback_test.cpp's.

namespace kds::txn {
namespace {

constexpr PageId kFirstUserPageId = 128;

// A well-formed tuple payload: the Keystone word carrying `tuple_key`, then the
// test's text. Rollback identifies a row by the id in that word before it
// compensates (txn/manager.hpp's RowLocator), so a payload without one is
// not a row this manager could ever be asked to unwind - these used to be
// bare text, and the check had nothing to read.
std::vector<std::byte> BytesOf(std::string_view s, std::uint64_t tuple_key = 1) {
    std::vector<std::byte> out(kKeystoneWordSize + s.size());
    const std::uint64_t word = Keystone::Encode(tuple_key, 0, 0).value();
    std::memcpy(out.data(), &word, kKeystoneWordSize);
    std::memcpy(out.data() + kKeystoneWordSize, s.data(), s.size());
    return out;
}

// The text half, without the Keystone word the payload opens with.
std::string StringOf(std::span<const std::byte> b) {
    if (b.size() < kKeystoneWordSize) return std::string();
    std::string out(b.size() - kKeystoneWordSize, '\0');
    std::memcpy(out.data(), b.data() + kKeystoneWordSize, out.size());
    return out;
}

class TxnManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        superblock_ = server::SuperBlock::CreateFresh(/*now_unix_seconds=*/1000);
        ids_ = std::make_unique<TrxIdSequence>(superblock_);
        undo_ = std::make_unique<UndoLog>(store_, /*wal=*/nullptr);
        mgr_ = std::make_unique<TransactionManager>(*ids_, *undo_, store_, /*wal=*/nullptr);
    }

    Transaction* Begin(IsolationLevel level = IsolationLevel::kReadCommitted) {
        auto txn = mgr_->Begin(level);
        EXPECT_TRUE(txn.ok()) << txn.status().message();
        return txn.ok() ? txn.value() : nullptr;
    }

    // A page with one tuple on it, so the compensation tests have something
    // real to put back.
    struct Row {
        PageId page_id = kInvalidPageId;
        std::uint16_t slot = 0;
    };

    Row PlaceRow(std::string_view payload, std::uint64_t writer, std::uint64_t tuple_key = 1) {
        auto created = store_.CreateNew();
        EXPECT_TRUE(created.ok());
        auto page = heap::PageView::CreateEmpty(created.value().second.bytes(), /*min_key=*/0);
        EXPECT_TRUE(page.ok());
        auto slot = page.value().InsertTuple(BytesOf(payload, tuple_key), writer, kNoUndoPtr);
        EXPECT_TRUE(slot.ok());
        return Row{created.value().first, slot.value()};
    }

    std::string PayloadAt(const Row& row) {
        auto bytes = store_.Get(row.page_id);
        EXPECT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        auto tuple = page.ReadTuple(row.slot);
        EXPECT_TRUE(tuple.ok());
        return tuple.ok() ? StringOf(tuple.value().payload) : std::string();
    }

    heap::PageView::Tuple TupleAt(const Row& row) {
        auto bytes = store_.Get(row.page_id);
        EXPECT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        auto tuple = page.ReadTuple(row.slot);
        EXPECT_TRUE(tuple.ok());
        return tuple.value();
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    server::SuperBlock superblock_;
    std::unique_ptr<TrxIdSequence> ids_;
    std::unique_ptr<UndoLog> undo_;
    std::unique_ptr<TransactionManager> mgr_;
};

// ---- Isolation levels (section 1) ----------------------------------------

TEST_F(TxnManagerTest, ReadCommittedResnapshotsPerStatement) {
    Transaction* reader = Begin(IsolationLevel::kReadCommitted);
    ASSERT_NE(reader, nullptr);
    const std::uint64_t at_begin = reader->view().snapshot_lsn;

    Transaction* writer = Begin();
    ASSERT_NE(writer, nullptr);
    const std::uint64_t writer_id = writer->id();
    EXPECT_FALSE(reader->view().Visible(writer_id))
        << "the writer had not started when the reader's view was taken";

    ASSERT_TRUE(mgr_->Commit(*writer, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*writer);
    EXPECT_FALSE(reader->view().Visible(writer_id))
        << "the statement's view is pinned until the next statement boundary";

    ASSERT_TRUE(mgr_->StartStatement(*reader).ok());
    EXPECT_GT(reader->view().snapshot_lsn, at_begin);
    EXPECT_TRUE(reader->view().Visible(writer_id))
        << "a committed writer is visible to the next statement";
}

TEST_F(TxnManagerTest, RepeatableReadHoldsOneViewForTheWholeTransaction) {
    Transaction* reader = Begin(IsolationLevel::kRepeatableRead);
    ASSERT_NE(reader, nullptr);
    const ReadView at_begin = reader->view();

    Transaction* writer = Begin();
    ASSERT_NE(writer, nullptr);
    const std::uint64_t writer_id = writer->id();
    ASSERT_TRUE(mgr_->Commit(*writer, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*writer);

    ASSERT_TRUE(mgr_->StartStatement(*reader).ok());
    EXPECT_EQ(reader->view().snapshot_lsn, at_begin.snapshot_lsn);
    EXPECT_FALSE(reader->view().Visible(writer_id))
        << "a transaction committed after BEGIN must stay invisible under REPEATABLE READ";
}

TEST_F(TxnManagerTest, ATransactionAlwaysSeesItsOwnWrites) {
    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    EXPECT_TRUE(txn->view().Visible(txn->id()));
    // ...and a view minted beside it does not, which is the same arm from
    // the other side.
    EXPECT_FALSE(mgr_->MintReadView(kNoTrxId).Visible(txn->id()));
}

TEST_F(TxnManagerTest, ALiveTransactionIsInvisibleToEveryOtherView) {
    Transaction* live = Begin();
    ASSERT_NE(live, nullptr);
    Transaction* other = Begin();
    ASSERT_NE(other, nullptr);
    EXPECT_FALSE(other->view().Visible(live->id()));
}

TEST_F(TxnManagerTest, TheBootstrapTransactionIsVisibleToEveryTransaction) {
    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    EXPECT_TRUE(txn->view().Visible(kAlwaysVisibleTrxId));
}

// The 64-entry bound on live transactions went with the in-flight array
// it was the width of (AN-S2, AN-3 C): a view is a snapshot LSN that
// tracks no set, so the sixty-fifth `BEGIN` is admitted and every view
// still answers every other live transaction invisible.
TEST_F(TxnManagerTest, MoreThanSixtyFourLiveTransactionsAreAdmitted) {
    std::vector<Transaction*> held;
    for (std::size_t i = 0; i < 65; ++i) {
        auto txn = mgr_->Begin(IsolationLevel::kReadCommitted);
        ASSERT_TRUE(txn.ok()) << "at " << i << ": " << txn.status().message();
        held.push_back(txn.value());
    }
    EXPECT_EQ(mgr_->ActiveCount(), 65u);
    const ReadView last = held.back()->view();
    for (std::size_t i = 0; i + 1 < held.size(); ++i) {
        EXPECT_FALSE(last.Visible(held[i]->id())) << "live transaction " << i;
    }
    for (Transaction* txn : held) {
        ASSERT_TRUE(mgr_->Commit(*txn, wal::DurabilityClass::kRelaxed).ok());
    }
    const ReadView after = mgr_->MintReadView(kNoTrxId);
    for (Transaction* txn : held) EXPECT_TRUE(after.Visible(txn->id()));
}

// ---- First-updater-wins (section 5) --------------------------------------

TEST_F(TxnManagerTest, TheFourArmsOfTheConflictTable) {
    Transaction* mine = Begin();
    ASSERT_NE(mine, nullptr);
    Transaction* other = Begin();
    ASSERT_NE(other, nullptr);

    // 1. A pre-existing or catalog-stamped row: proceed.
    EXPECT_TRUE(mgr_->CheckWriteConflict(*mine, kAlwaysVisibleTrxId, 42).ok());
    // 2. My own earlier write: proceed.
    EXPECT_TRUE(mgr_->CheckWriteConflict(*mine, mine->id(), 42).ok());
    // 4. Still in flight: conflict.
    Status conflict = mgr_->CheckWriteConflict(*mine, other->id(), 42);
    EXPECT_EQ(conflict.code(), StatusCode::kTxnConflict);
    // The message is part of the wire contract (section 5), not a
    // diagnostic - the client's retry loop reads the shape.
    EXPECT_NE(conflict.message().find("row id=42"), std::string::npos) << conflict.message();
    EXPECT_NE(conflict.message().find("was written by transaction " +
                                       std::to_string(other->id())),
              std::string::npos)
        << conflict.message();
    EXPECT_TRUE(IsRetryable(conflict.code()));

    // 3. Committed before my read view: proceed. Commit `other`, then take
    // a fresh view over it.
    ASSERT_TRUE(mgr_->Commit(*other, wal::DurabilityClass::kRelaxed).ok());
    const std::uint64_t other_id = other->id();
    mgr_->Release(*other);
    ASSERT_TRUE(mgr_->StartStatement(*mine).ok());
    EXPECT_TRUE(mgr_->CheckWriteConflict(*mine, other_id, 42).ok());
}

// Under REPEATABLE READ the loser stays a loser: the view does not move, so
// a transaction that committed after BEGIN is never visible and never
// becomes writable.
TEST_F(TxnManagerTest, RepeatableReadKeepsConflictingWithACommittedWriter) {
    Transaction* mine = Begin(IsolationLevel::kRepeatableRead);
    Transaction* other = Begin();
    ASSERT_NE(mine, nullptr);
    ASSERT_NE(other, nullptr);

    const std::uint64_t other_id = other->id();
    ASSERT_TRUE(mgr_->Commit(*other, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*other);

    ASSERT_TRUE(mgr_->StartStatement(*mine).ok());
    EXPECT_EQ(mgr_->CheckWriteConflict(*mine, other_id, 7).code(), StatusCode::kTxnConflict);
}

// ---- Rollback (section 6) ------------------------------------------------

TEST_F(TxnManagerTest, RollbackRestoresTheBytesAnOverwriteReplaced) {
    const Row row = PlaceRow("original", kAlwaysVisibleTrxId);

    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    const heap::PageView::Tuple before = TupleAt(row);
    mgr_->NoteOverwrite(*txn, /*rel_oid=*/9, row.page_id, row.slot, /*tuple_key=*/1, before.trx_id,
                        before.undo_ptr, BytesOf("original"));

    auto bytes = store_.Get(row.page_id);
    ASSERT_TRUE(bytes.ok());
    heap::PageView page(bytes.value().bytes());
    ASSERT_TRUE(page.OverwriteTuple(row.slot, BytesOf("modified"), txn->id(), kNoUndoPtr).ok());
    EXPECT_EQ(PayloadAt(row), "modified");

    ASSERT_TRUE(mgr_->Abort(*txn).ok());
    EXPECT_EQ(PayloadAt(row), "original");
    EXPECT_EQ(TupleAt(row).trx_id, kAlwaysVisibleTrxId)
        << "the writer must be restored too, not just the bytes";
}

TEST_F(TxnManagerTest, RollbackClearsTheMarkADeleteSet) {
    const Row row = PlaceRow("still here", kAlwaysVisibleTrxId);

    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    const heap::PageView::Tuple before = TupleAt(row);
    mgr_->NoteDeleteMark(*txn, /*rel_oid=*/9, row.page_id, row.slot, /*tuple_key=*/1, before.trx_id,
                        before.undo_ptr);

    auto bytes = store_.Get(row.page_id);
    ASSERT_TRUE(bytes.ok());
    heap::PageView page(bytes.value().bytes());
    ASSERT_TRUE(page.DeleteMark(row.slot, txn->id()).ok());
    EXPECT_TRUE(TupleAt(row).deleted);

    ASSERT_TRUE(mgr_->Abort(*txn).ok());
    EXPECT_FALSE(TupleAt(row).deleted);
    EXPECT_EQ(TupleAt(row).trx_id, kAlwaysVisibleTrxId);
    EXPECT_EQ(PayloadAt(row), "still here");
}

TEST_F(TxnManagerTest, RollbackRetiresTheSlotAnInsertTook) {
    const Row row = PlaceRow("inserted", kAlwaysVisibleTrxId);

    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    mgr_->NoteInsert(*txn, /*rel_oid=*/9, row.page_id, row.slot, /*tuple_key=*/1);
    ASSERT_TRUE(mgr_->Abort(*txn).ok());

    auto bytes = store_.Get(row.page_id);
    ASSERT_TRUE(bytes.ok());
    heap::PageView page(bytes.value().bytes());
    // Physically retired, which is a different thing from delete-marked:
    // the slot reports NotFound rather than a deleted tuple.
    EXPECT_EQ(page.ReadTuple(row.slot).status().code(), StatusCode::kNotFound);
    auto info = page.DebugSlotInfo(row.slot);
    ASSERT_TRUE(info.ok());
    EXPECT_TRUE(info.value().dead);
}

TEST_F(TxnManagerTest, AMultiRowTransactionUnwindsInReverse) {
    const Row a = PlaceRow("a0", kAlwaysVisibleTrxId);
    const Row b = PlaceRow("b0", kAlwaysVisibleTrxId);

    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);

    // Two overwrites of the *same* row plus one of another, so "in reverse"
    // is observable: the first entry for `a` holds "a0", the second holds
    // "a1". Replaying forwards would leave "a1".
    for (const auto& [row, before_bytes, after_bytes] :
         std::vector<std::tuple<Row, std::string, std::string>>{
             {a, "a0", "a1"}, {b, "b0", "b1"}, {a, "a1", "a2"}}) {
        const heap::PageView::Tuple before = TupleAt(row);
        mgr_->NoteOverwrite(*txn, 9, row.page_id, row.slot, 1, before.trx_id, before.undo_ptr,
                            BytesOf(before_bytes));
        auto bytes = store_.Get(row.page_id);
        ASSERT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        ASSERT_TRUE(
            page.OverwriteTuple(row.slot, BytesOf(after_bytes), txn->id(), kNoUndoPtr).ok());
    }
    EXPECT_EQ(PayloadAt(a), "a2");
    EXPECT_EQ(PayloadAt(b), "b1");

    ASSERT_TRUE(mgr_->Abort(*txn).ok());
    EXPECT_EQ(PayloadAt(a), "a0") << "unwinding forwards would have left a1";
    EXPECT_EQ(PayloadAt(b), "b0");
}

TEST_F(TxnManagerTest, CommitDropsTheTrailAndAbortingAfterwardsIsANoOp) {
    const Row row = PlaceRow("committed", kAlwaysVisibleTrxId);

    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    mgr_->NoteOverwrite(*txn, 9, row.page_id, row.slot, 1, kAlwaysVisibleTrxId, kNoUndoPtr,
                        BytesOf("original"));
    ASSERT_TRUE(mgr_->Commit(*txn, wal::DurabilityClass::kRelaxed).ok());
    EXPECT_TRUE(txn->trail().empty());
    EXPECT_FALSE(txn->active());

    // A committed write needs no compensation, so aborting after the fact
    // must not put anything back.
    ASSERT_TRUE(mgr_->Abort(*txn).ok());
    EXPECT_EQ(PayloadAt(row), "committed");
}

// A transaction ended but not yet released is invisible to every read view,
// which is what lets the caller keep the handle long enough to reply.
TEST_F(TxnManagerTest, AnEndedButUnreleasedTransactionIsNotInFlight) {
    Transaction* ended = Begin();
    ASSERT_NE(ended, nullptr);
    ASSERT_TRUE(mgr_->Commit(*ended, wal::DurabilityClass::kRelaxed).ok());

    Transaction* fresh = Begin();
    ASSERT_NE(fresh, nullptr);
    EXPECT_TRUE(fresh->view().Visible(ended->id()));
    // The `in_flight_at_mint` half of this cell went with the field
    // (AT-S7): the Cabin's banking rule reads the instance's unresolved
    // count where it decides, and this manager is built with no
    // `InstanceVisibility` to count into. `AViewMintedBesideAnotherCores
    // LiveTransactionStaysBlindToIt` is where the replacement is pinned.
    // What this cell is about - an ended transaction is visible before it
    // is released - is the line above.

    mgr_->Release(*ended);
}

// BP-H4: a view's `in_flight_at_mint` is the instance's unresolved count
// alone. Another transaction live on this core makes it true because its
// `Begin` published the core's oldest unresolved id before returning; once
// that transaction has ended, a fresh `Begin`'s view (minted before its own
// id is published) sees none.
TEST_F(TxnManagerTest, AViewMintedBesideALiveTransactionKnowsSomethingIsInFlight) {
    Transaction* a = Begin();
    ASSERT_NE(a, nullptr);
    Transaction* b = Begin();
    ASSERT_NE(b, nullptr);
    EXPECT_TRUE(b->view().in_flight_at_mint) << "a live transaction on this core went unseen";

    ASSERT_TRUE(mgr_->Commit(*a, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*a);
    ASSERT_TRUE(mgr_->Commit(*b, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*b);

    Transaction* c = Begin();
    ASSERT_NE(c, nullptr);
    EXPECT_FALSE(c->view().in_flight_at_mint) << "nothing was in flight when c began";
    ASSERT_TRUE(mgr_->Commit(*c, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*c);
}

// ---- Reader registration (docs/workplan-reader-registration.md) -----------
//
// The horizon is an LSN since AN-S2 (AN-R3): the oldest `snapshot_lsn` any
// live view holds, instance-wide. What an active transaction's *own* undo
// needs is not the horizon but the floor, which its `oldest_unresolved`
// bound holds below its id; the last cell of this group is that.

TEST_F(TxnManagerTest, TheHorizonIsUnboundedWithNoReaders) {
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
}

TEST_F(TxnManagerTest, AnActiveTransactionBoundsTheHorizonAtItsSnapshot) {
    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    EXPECT_EQ(mgr_->ReadHorizon(), txn->view().snapshot_lsn);

    ASSERT_TRUE(mgr_->Commit(*txn, wal::DurabilityClass::kRelaxed).ok());
    // Ended-but-unreleased already binds nothing: no rollback is coming
    // and no further statement reads through it.
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
    mgr_->Release(*txn);
}

TEST_F(TxnManagerTest, ALeasedReaderBoundsTheHorizonUntilItsLeaseDies) {
    const ReadView view = mgr_->MintReadView(kNoTrxId);
    const std::uint64_t bound = view.snapshot_lsn;

    auto lease = mgr_->RegisterReader(view);
    ASSERT_TRUE(lease.ok());
    EXPECT_TRUE(lease.value().held());
    EXPECT_EQ(mgr_->ReadHorizon(), bound);

    lease.value().Release();
    EXPECT_FALSE(lease.value().held());
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
    // Idempotent: a second release withdraws nothing twice.
    lease.value().Release();
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
}

TEST_F(TxnManagerTest, TheBoundIsPublishedWithTheStampOfTheOldestViewThatHoldsIt) {
    // DF-S2: every held view carries the instant its minter stamped it with,
    // and the core publishes the oldest stamp among the views at its bound -
    // what `read_horizon_age_us` is read from.
    const auto held = [&] { return mgr_->visibility().HorizonHeldBy(); };
    EXPECT_EQ(held().lsn, kUnboundedBound);

    // A transaction's view, stamped at `Begin`.
    auto begun = mgr_->Begin(IsolationLevel::kReadCommitted, /*now_ns=*/1'000);
    ASSERT_TRUE(begun.ok());
    Transaction* txn = begun.value();
    EXPECT_EQ(held().lsn, txn->view().snapshot_lsn);
    EXPECT_EQ(held().minted_ns, 1'000u);

    // A leased reader at the same LSN, minted later: the older stamp stands.
    const ReadView view = mgr_->MintReadView(kNoTrxId);
    ASSERT_EQ(view.snapshot_lsn, txn->view().snapshot_lsn);
    auto lease = mgr_->RegisterReader(view, /*now_ns=*/4'000);
    ASSERT_TRUE(lease.ok());
    EXPECT_EQ(held().minted_ns, 1'000u);

    // READ COMMITTED re-mints at a statement boundary and takes the new stamp;
    // the lease is then the older view.
    ASSERT_TRUE(mgr_->StartStatement(*txn, /*now_ns=*/7'000).ok());
    EXPECT_EQ(held().minted_ns, 4'000u);
    // A lease re-pointed at a newer view takes its stamp (CS-R3's refresh).
    mgr_->RefreshReader(lease.value(), mgr_->MintReadView(kNoTrxId), /*now_ns=*/9'000);
    EXPECT_EQ(held().minted_ns, 7'000u);

    // The transaction ends: the lease alone holds the bound.
    ASSERT_TRUE(mgr_->Commit(*txn, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*txn);
    EXPECT_EQ(held().minted_ns, 9'000u);
    lease.value().Release();
    EXPECT_EQ(held().lsn, kUnboundedBound);

    // REPEATABLE READ keeps `Begin`'s view, and so its stamp, at a boundary.
    auto rr = mgr_->Begin(IsolationLevel::kRepeatableRead, /*now_ns=*/20'000);
    ASSERT_TRUE(rr.ok());
    ASSERT_TRUE(mgr_->StartStatement(*rr.value(), /*now_ns=*/30'000).ok());
    EXPECT_EQ(held().minted_ns, 20'000u);
    ASSERT_TRUE(mgr_->Abort(*rr.value()).ok());
    mgr_->Release(*rr.value());

    // A caller with no clock stamps nothing, and the age is then not known.
    auto unstamped = mgr_->RegisterReader(mgr_->MintReadView(kNoTrxId));
    ASSERT_TRUE(unstamped.ok());
    EXPECT_NE(held().lsn, kUnboundedBound);
    EXPECT_EQ(held().minted_ns, kNoMintStamp);
}

TEST_F(TxnManagerTest, ACommitIsCountedWhereItIsPublishedAndARollbackIsNot) {
    // DF-Q13 (a): `commits` is counted at the one site that commits. The
    // manager's `Abort` knows no cause, so it counts nothing - its callers do.
    const auto commits = [] {
        return stats::TxnStats::CountsOf(0)[static_cast<std::size_t>(stats::TxnEnd::kCommit)];
    };
    const auto all = [] {
        std::uint64_t sum = 0;
        for (std::uint64_t n : stats::TxnStats::CountsOf(0)) sum += n;
        return sum;
    };
    const std::uint64_t commits_before = commits();
    const std::uint64_t all_before = all();

    Transaction* committed = Begin();
    ASSERT_NE(committed, nullptr);
    ASSERT_TRUE(mgr_->Commit(*committed, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*committed);
    EXPECT_EQ(commits(), commits_before + 1);

    Transaction* aborted = Begin();
    ASSERT_NE(aborted, nullptr);
    ASSERT_TRUE(mgr_->Abort(*aborted).ok());
    mgr_->Release(*aborted);
    EXPECT_EQ(commits(), commits_before + 1);
    EXPECT_EQ(all(), all_before + 1) << "the manager counted an end it cannot name";
}

TEST_F(TxnManagerTest, AnInFlightWriterKeepsBindingThroughAViewThatSawIt) {
    Transaction* writer = Begin();
    ASSERT_NE(writer, nullptr);
    const std::uint64_t writer_id = writer->id();

    // An autocommit view minted while the writer runs has a snapshot below
    // the writer's eventual commit, so the view's bound holds the horizon
    // under that commit.
    const ReadView view = mgr_->MintReadView(kNoTrxId);
    auto lease = mgr_->RegisterReader(view);
    ASSERT_TRUE(lease.ok());

    ASSERT_TRUE(mgr_->Commit(*writer, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*writer);

    // The writer is gone from live_, but the leased view still cannot see
    // it - the lease is what keeps the horizon honest about that, and what
    // keeps the floor from passing the writer's entry.
    EXPECT_FALSE(view.Visible(writer_id));
    EXPECT_EQ(mgr_->ReadHorizon(), view.snapshot_lsn);
    EXPECT_FALSE(mgr_->ResolvedForEveryReader(writer_id));
    lease.value().Release();
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
    EXPECT_TRUE(mgr_->ResolvedForEveryReader(writer_id));
}

TEST_F(TxnManagerTest, AMovedLeaseKeepsTheRegistrationAndTheHuskDropsNothing) {
    const ReadView view = mgr_->MintReadView(kNoTrxId);
    const std::uint64_t bound = view.snapshot_lsn;

    ReaderLease moved;
    {
        auto lease = mgr_->RegisterReader(view);
        ASSERT_TRUE(lease.ok());
        moved = std::move(lease.value());
        // The moved-from husk dies here; the registration must survive it.
    }
    EXPECT_TRUE(moved.held());
    EXPECT_EQ(mgr_->ReadHorizon(), bound);

    moved.Release();
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
}

TEST_F(TxnManagerTest, MoveAssigningOverAHeldLeaseReleasesTheOverwrittenSlot) {
    const ReadView view = mgr_->MintReadView(kNoTrxId);

    auto first = mgr_->RegisterReader(view);
    auto second = mgr_->RegisterReader(view);
    ASSERT_TRUE(first.ok());
    ASSERT_TRUE(second.ok());

    // The overwritten registration must be withdrawn, not leaked - a leak
    // here is invisible until slot exhaustion, which is why this is pinned.
    first.value() = std::move(second.value());
    EXPECT_TRUE(first.value().held());
    EXPECT_FALSE(second.value().held());

    first.value().Release();
    EXPECT_EQ(mgr_->ReadHorizon(), UINT64_MAX);
}

TEST_F(TxnManagerTest, SlotExhaustionIsOutOfSpaceAndAReleaseReopensIt) {
    const ReadView view = mgr_->MintReadView(kNoTrxId);

    std::vector<ReaderLease> held;
    held.reserve(kMaxRegisteredReaders);
    for (std::size_t i = 0; i < kMaxRegisteredReaders; ++i) {
        auto lease = mgr_->RegisterReader(view);
        ASSERT_TRUE(lease.ok()) << "slot " << i;
        held.push_back(std::move(lease.value()));
    }

    auto refused = mgr_->RegisterReader(view);
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(refused.status().code(), StatusCode::kOutOfSpace);

    held.pop_back();
    auto reopened = mgr_->RegisterReader(view);
    EXPECT_TRUE(reopened.ok());
}

// ---- The undo purge, end to end (docs/inflight/in-progress/workplan-undo-purge.md D1) -----------
//
// The manager installs its ReadHorizon() on the log at construction, so
// the two mechanisms compose without a call site: while a writer runs,
// its own id bounds the horizon and its pages hold; once it resolves,
// the next writer's growth recycles them.
TEST_F(TxnManagerTest, UndoPagesRecycleOnceTheirWritersClearTheHorizon) {
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    UndoRecordFields fields{};
    fields.type = static_cast<std::uint8_t>(UndoRecordType::kOverwrite);
    fields.prior_trx_id = kAlwaysVisibleTrxId;
    fields.prior_undo_ptr = kNoUndoPtr;
    fields.target_page_id = 300;
    fields.target_slot = 2;

    Transaction* a = Begin();
    ASSERT_NE(a, nullptr);
    // Two pages and one growth while `a` runs: its own id bounds the
    // horizon, so nothing may recycle - a rollback could still need it.
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(mgr_->AppendUndo(*a, fields, /*tuple_key=*/1, image).ok());
    }
    EXPECT_EQ(undo_->PagesRecycled(), 0u)
        << "a running transaction's undo was recycled under it";
    ASSERT_TRUE(mgr_->Commit(*a, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*a);

    // The next writer's growths find `a`'s pages settled and reuse them:
    // the chain plateaus instead of growing without bound.
    Transaction* b = Begin();
    ASSERT_NE(b, nullptr);
    for (int i = 0; i < 8; ++i) {
        ASSERT_TRUE(mgr_->AppendUndo(*b, fields, /*tuple_key=*/1, image).ok());
    }
    EXPECT_GE(undo_->PagesRecycled(), 1u);
    EXPECT_LE(undo_->LivePages(), 3u) << "undo grew where it should have recycled";
    ASSERT_TRUE(mgr_->Commit(*b, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*b);
}

// **The retention duty that changed hands at AN-S2** (AN-R3). Over the
// trx-id predicate an active transaction's own id was folded into the
// horizon, which is what kept its own undo from being retired under it. An
// LSN horizon over snapshots says nothing about that; what holds the floor
// below a live transaction now is its core's `oldest_unresolved` bound
// (AN-R8). This is that bound doing the duty: a purge pass taken while `a`
// runs - another writer's growth - leaves `a`'s records readable, and
// `a`'s rollback then finds them.
//
// **Mutation**: publish `kUnboundedBound` for the oldest unresolved id and
// the floor passes `a`; its pages recycle under it and the read below
// returns another writer's bytes.
TEST_F(TxnManagerTest, ALiveTransactionsUndoSurvivesAPurgePassTakenWhileItRuns) {
    const std::vector<std::byte> mine(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                      std::byte{0xA1});
    const std::vector<std::byte> theirs(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                        std::byte{0xB2});
    UndoRecordFields fields{};
    fields.type = static_cast<std::uint8_t>(UndoRecordType::kOverwrite);
    fields.prior_trx_id = kAlwaysVisibleTrxId;
    fields.prior_undo_ptr = kNoUndoPtr;
    fields.target_page_id = 300;
    fields.target_slot = 2;

    Transaction* a = Begin();
    ASSERT_NE(a, nullptr);
    auto first = mgr_->AppendUndo(*a, fields, /*tuple_key=*/1, mine);
    ASSERT_TRUE(first.ok()) << first.status().message();
    for (int i = 0; i < 4; ++i) ASSERT_TRUE(mgr_->AppendUndo(*a, fields, 1, mine).ok());

    // Another writer grows the log twice over while `a` is live, and every
    // growth runs the purge.
    Transaction* b = Begin();
    ASSERT_NE(b, nullptr);
    for (int i = 0; i < 12; ++i) ASSERT_TRUE(mgr_->AppendUndo(*b, fields, 1, theirs).ok());
    ASSERT_TRUE(mgr_->Commit(*b, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*b);
    Transaction* c = Begin();
    ASSERT_NE(c, nullptr);
    for (int i = 0; i < 8; ++i) ASSERT_TRUE(mgr_->AppendUndo(*c, fields, 1, theirs).ok());

    EXPECT_EQ(undo_->PagesRecycled(), 0u) << "a live transaction's undo was recycled under it";
    auto record = undo_->Read(first.value());
    ASSERT_TRUE(record.ok()) << record.status().message();
    EXPECT_EQ(record.value().image.size(), mine.size());
    EXPECT_TRUE(std::equal(record.value().image.begin(), record.value().image.end(),
                           mine.begin()))
        << "the record at a's first undo pointer holds another writer's bytes";

    ASSERT_TRUE(mgr_->Abort(*a).ok());
    ASSERT_TRUE(mgr_->Commit(*c, wal::DurabilityClass::kRelaxed).ok());
    mgr_->Release(*c);
}

// An unlogged instance has no commit record to take an order from, so the
// window assigns one: each commit takes the next position, and a view
// minted after it sits exactly one above a view minted before.
TEST_F(TxnManagerTest, AnUnloggedCommitTakesTheNextPositionInCommitOrder) {
    const ReadView before = mgr_->MintReadView(kNoTrxId);
    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    ASSERT_TRUE(mgr_->Commit(*txn, wal::DurabilityClass::kRelaxed).ok());
    const ReadView after = mgr_->MintReadView(kNoTrxId);
    EXPECT_EQ(after.snapshot_lsn, before.snapshot_lsn + 1);
    EXPECT_FALSE(before.Visible(txn->id()));
    EXPECT_TRUE(after.Visible(txn->id()));
    mgr_->Release(*txn);
}

// ---- A rollback that could not finish (txn.md section 6) ------------------
//
// A compensation that fails leaves a row carrying the aborting writer's id.
// The transaction is then not ended: it stays active and in flight, so every
// view keeps reading the row as an undecided writer's, and it never commits.
//
// **Mutation**: the early return in `Abort` removed - the id is retired, the
// floor passes it and the last view reads the row as committed.
TEST_F(TxnManagerTest, ARollbackWhoseCompensationFailedLeavesItsWriterUndecided) {
    Transaction* txn = Begin();
    ASSERT_NE(txn, nullptr);
    const std::uint64_t id = txn->id();
    const Row row = PlaceRow("reached", id);
    mgr_->NoteInsert(*txn, /*rel_oid=*/9, row.page_id, row.slot, /*tuple_key=*/1);
    // A row on a page the store cannot read: its compensation fails.
    mgr_->NoteInsert(*txn, /*rel_oid=*/9, /*page_id=*/row.page_id + 1000, /*slot=*/0,
                     /*tuple_key=*/2);

    const Status aborted = mgr_->Abort(*txn);
    ASSERT_FALSE(aborted.ok());
    EXPECT_NE(aborted.message().find("stay undecided and invisible"), std::string::npos)
        << aborted.message();
    EXPECT_TRUE(mgr_->IsInFlight(id)) << "a writer with a row left is decided for no reader";

    // The walk went on past the failure: the row it could reach is retired.
    {
        auto bytes = store_.Get(row.page_id);
        ASSERT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        EXPECT_EQ(page.ReadTuple(row.slot).status().code(), StatusCode::kNotFound);
    }

    // Later commits move every bound; none moves past the undecided writer.
    mgr_->Release(*txn);
    for (int i = 0; i < 4; ++i) {
        Transaction* later = Begin();
        ASSERT_NE(later, nullptr);
        ASSERT_TRUE(mgr_->Commit(*later, wal::DurabilityClass::kRelaxed).ok());
        mgr_->Release(*later);
    }
    EXPECT_TRUE(mgr_->IsInFlight(id));
    EXPECT_FALSE(mgr_->MintReadView(kNoTrxId).Visible(id))
        << "the uncompensated row reads as committed";
    EXPECT_EQ(mgr_->ActiveCount(), 1u);

    // It neither commits nor answers a second rollback as finished.
    EXPECT_FALSE(mgr_->Commit(*txn, wal::DurabilityClass::kRelaxed).ok());
    EXPECT_FALSE(mgr_->Abort(*txn).ok());
}

// The same with a log, and through to the mount: no `TXN_ABORT` is appended
// and the log is stopped, so nothing later is durable and the next mount's
// analysis takes the id for a loser; its undo pass, walking the chain over the
// pages as the failed rollback left them, retires the row.
//
// **Mutation**: the `FailStop` in `Abort` removed - the log runs on and takes
// the `TXN_ABORT` that tells every mount to leave the row.
TEST(TxnManagerUncompensatedTest, AFailedCompensationStopsTheLogAndTheMountsUndoTakesTheRow) {
    // The cell's store stamps no page, so its appends stay noted on this
    // thread (`wal/stamp_audit.hpp`); dropped however the cell leaves.
    struct DropStampNotes {
        ~DropStampNotes() { wal::ResetStampAuditForTest(); }
    } drop_stamp_notes;
    auto log_device = wal::MemoryLogDevice::Create(4 * 1024 * 1024);
    ASSERT_TRUE(log_device.ok()) << log_device.status().message();
    sched::ManualClock clock;
    auto wal = wal::WalManager::Open(log_device.value().get(), clock, /*core_id=*/0,
                                     wal::WalManagerConfig{});
    ASSERT_TRUE(wal.ok()) << wal.status().message();

    storage::InMemoryPageStore backing(kFirstUserPageId);
    testing_race::ActOnFetchStore store(backing);
    server::SuperBlock superblock = server::SuperBlock::CreateFresh(/*now_unix_seconds=*/1000);
    TrxIdSequence ids(superblock);
    UndoLog undo(store, wal.value().get());
    TransactionManager mgr(ids, undo, store, wal.value().get());

    auto begun = mgr.Begin(IsolationLevel::kReadCommitted);
    ASSERT_TRUE(begun.ok()) << begun.status().message();
    Transaction* txn = begun.value();
    const std::uint64_t id = txn->id();

    PageId page_id = kInvalidPageId;
    std::uint16_t slot = 0;
    {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok()) << created.status().message();
        page_id = created.value().first;
        auto page = heap::PageView::CreateEmpty(created.value().second.bytes(), /*min_key=*/0);
        ASSERT_TRUE(page.ok()) << page.status().message();
        auto placed = page.value().InsertTuple(BytesOf("loser", 1), id, kNoUndoPtr);
        ASSERT_TRUE(placed.ok()) << placed.status().message();
        slot = placed.value();
    }
    UndoRecordFields rec{};
    rec.prior_trx_id = 0;
    rec.prior_undo_ptr = kNoUndoPtr;
    rec.target_page_id = page_id;
    rec.target_slot = slot;
    rec.type = static_cast<std::uint8_t>(UndoRecordType::kInsert);
    auto head = mgr.AppendUndo(*txn, rec, /*tuple_key=*/1, {});
    ASSERT_TRUE(head.ok()) << head.status().message();
    mgr.NoteInsert(*txn, /*rel_oid=*/9, page_id, slot, /*tuple_key=*/1);

    store.FailFetch(page_id, /*nth=*/1);
    const Status aborted = mgr.Abort(*txn);
    EXPECT_EQ(aborted.code(), StatusCode::kIoError) << aborted.message();
    EXPECT_NE(aborted.message().find("the log is stopped"), std::string::npos)
        << aborted.message();
    EXPECT_TRUE(wal.value()->stopped()) << "the log ran on past an uncompensated row";
    EXPECT_FALSE(wal.value()->Append({wal::RecordType::kTxnAbort, id, kInvalidPageId}).ok())
        << "no TXN_ABORT reaches the log after it";

    // Until the mount: the row is there under an id no view reads.
    EXPECT_TRUE(mgr.IsInFlight(id));
    EXPECT_FALSE(mgr.MintReadView(kNoTrxId).Visible(id));
    {
        auto bytes = backing.Get(page_id);
        ASSERT_TRUE(bytes.ok());
        heap::PageView page(bytes.value().bytes());
        auto tuple = page.ReadTuple(slot);
        ASSERT_TRUE(tuple.ok()) << "the cell needs the row left in place";
        EXPECT_EQ(tuple.value().trx_id, id);
    }

    // The mount's undo phase, for the loser analysis finds with no end record.
    wal::AnalysisResult analysis;
    analysis.transactions[id] = wal::TxnState{wal::TxnOutcome::kLoser, head.value()};
    analysis.losers = 1;
    UndoLog mounted(backing);
    RecoveryUndo recovery(mounted);
    ASSERT_TRUE(recovery.RollBack(backing, analysis).ok());
    EXPECT_EQ(recovery.compensations(), 1u);
    auto bytes = backing.Get(page_id);
    ASSERT_TRUE(bytes.ok());
    heap::PageView page(bytes.value().bytes());
    EXPECT_EQ(page.ReadTuple(slot).status().code(), StatusCode::kNotFound)
        << "the mount left the rolled-back row";
}

// ---- Isolation-level parsing ----------------------------------------------

TEST(IsolationLevelTest, ParsesTheSpellingsAConfigFileInvites) {
    for (std::string_view text : {"read committed", "READ COMMITTED", "read-committed",
                                  "read_committed", "rc"}) {
        auto parsed = ParseIsolationLevel(text);
        ASSERT_TRUE(parsed.ok()) << text << ": " << parsed.status().message();
        EXPECT_EQ(parsed.value(), IsolationLevel::kReadCommitted) << text;
    }
    for (std::string_view text : {"repeatable read", "REPEATABLE READ", "repeatable-read", "rr"}) {
        auto parsed = ParseIsolationLevel(text);
        ASSERT_TRUE(parsed.ok()) << text << ": " << parsed.status().message();
        EXPECT_EQ(parsed.value(), IsolationLevel::kRepeatableRead) << text;
    }
}

TEST(IsolationLevelTest, TheNameRoundTripsThroughTheParser) {
    for (IsolationLevel level : {IsolationLevel::kReadCommitted, IsolationLevel::kRepeatableRead}) {
        auto parsed = ParseIsolationLevel(IsolationLevelName(level));
        ASSERT_TRUE(parsed.ok());
        EXPECT_EQ(parsed.value(), level);
    }
}

// SERIALIZABLE is out of scope and **not** [OPEN] (section 1), so the
// refusal says why rather than "unknown level".
TEST(IsolationLevelTest, SerializableIsRefusedWithItsReason) {
    auto parsed = ParseIsolationLevel("serializable");
    EXPECT_EQ(parsed.status().code(), StatusCode::kUnsupported);
    EXPECT_NE(parsed.status().message().find("predicate locking"), std::string::npos)
        << parsed.status().message();
}

// READ UNCOMMITTED is declined by the operator's word on D1 (2026-09-28):
// refused by name, as a level the engine will not offer, and never mistaken
// for a typo.
TEST(IsolationLevelTest, ReadUncommittedIsRefusedByName) {
    for (const char* text : {"read uncommitted", "READ UNCOMMITTED", "ru"}) {
        auto parsed = ParseIsolationLevel(text);
        EXPECT_EQ(parsed.status().code(), StatusCode::kUnsupported) << text;
        EXPECT_NE(parsed.status().message().find("exactly two isolation levels"),
                  std::string::npos)
            << parsed.status().message();
    }
}

TEST(IsolationLevelTest, AnUnknownLevelNamesWhatWasGiven) {
    auto parsed = ParseIsolationLevel("snapshot");
    EXPECT_EQ(parsed.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(parsed.status().message().find("snapshot"), std::string::npos);
}

}  // namespace
}  // namespace kds::txn
