#include "kds/txn/recovery_undo.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/server/superblock.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/undo_page.hpp"
#include "kds/txn/varheap_release.hpp"
#include "kds/wal/analysis.hpp"

// RC05 - recovery's undo phase (docs/workplan-wal-recovery.md).
//
// Three properties carry it, and the third is the one the plan added after
// `origin/main`'s EXPLICIT key mode landed:
//
//   - a loser's writes are reached through its **own** chain, from the head
//     a checkpoint recorded, not from the records in the replay range;
//   - running undo twice changes nothing, because a crash during undo
//     re-runs it;
//   - a record whose row has moved **fails the mount** rather than
//     compensating a row the transaction never wrote (§4a).
//
// The store is driven directly rather than through a dispatcher: the phase
// is a function of an undo chain and a page, and building a real
// transaction to produce one would test the write path instead.

namespace kds::txn {
namespace {

constexpr PageId kHeapPage = server::kFirstUserPageId;
constexpr PageId kUndoPage = server::kFirstUserPageId + 1;
constexpr std::uint64_t kLoser = 77;

// A tuple payload whose Keystone word carries `tuple_key`, padded out so the page
// has something of a realistic width to move around. The word goes in by
// hand because there is no store-side helper for it - `KeystoneIdOfPayload`
// is the read half and the write half belongs to the row codec, which this
// test deliberately does not drag in.
std::vector<std::byte> Payload(std::uint64_t tuple_key, unsigned char fill) {
    std::vector<std::byte> out(32, static_cast<std::byte>(fill));
    auto word = Keystone::Encode(tuple_key, /*flags=*/0, /*reserved=*/0);
    EXPECT_TRUE(word.ok()) << word.status().message();
    const std::uint64_t w = word.ok() ? word.value() : 0;
    std::memcpy(out.data(), &w, sizeof(w));
    return out;
}

class RecoveryUndoTest : public ::testing::Test {
protected:
    storage::InMemoryPageStore store_{server::kFirstUserPageId};
    UndoLog undo_{store_};  // no WalManager: compensations are unlogged here

    std::span<std::byte, kPageSize> Heap() {
        auto p = store_.Get(kHeapPage);
        EXPECT_TRUE(p.ok()) << p.status().message();
        return p.value().bytes();
    }

    void SetUp() override {
        auto heap = store_.CreateAt(kHeapPage);
        ASSERT_TRUE(heap.ok()) << heap.status().message();
        auto view = heap::PageView::CreateEmpty(heap.value().bytes(), /*min_key=*/1);
        ASSERT_TRUE(view.ok()) << view.status().message();

        auto undo_page = store_.CreateAt(kUndoPage);
        ASSERT_TRUE(undo_page.ok()) << undo_page.status().message();
        ASSERT_TRUE(FormatUndoPage(undo_page.value().bytes(), kLoser, kInvalidPageId).ok());
    }

    // A var-heap page in the same store, so a loser's spill has somewhere
    // to have landed. Returns the slot the value took.
    std::uint16_t Spill(PageId page, std::string_view value) {
        std::vector<std::byte> bytes;
        for (char c : value) bytes.push_back(static_cast<std::byte>(c));
        auto p = store_.Get(page);
        EXPECT_TRUE(p.ok()) << p.status().message();
        auto slot = varheap::PageAppend(p.value().bytes(), bytes);
        EXPECT_TRUE(slot.ok()) << slot.status().message();
        return slot.ok() ? slot.value() : 0;
    }

    // The var-heap counterpart of `Record`: the target names a kVarHeap
    // page and slot rather than a row's, which is the whole difference.
    std::uint64_t VarHeapRecord(PageId page, std::uint16_t slot, std::uint64_t tuple_key,
                                std::uint64_t prev) {
        UndoRecordFields rec{};
        rec.prior_trx_id = 0;  // an append supersedes nothing
        rec.prior_undo_ptr = kNoUndoPtr;
        rec.target_page_id = page;
        rec.target_slot = slot;
        rec.type = static_cast<std::uint8_t>(UndoRecordType::kVarHeapAppend);
        rec.txn_prev_undo_ptr = prev;
        rec.tuple_key = tuple_key;
        auto ptr = undo_.Append(kLoser, rec, {});
        EXPECT_TRUE(ptr.ok()) << ptr.status().message();
        return ptr.ok() ? ptr.value() : kNoUndoPtr;
    }

    // `Record` with the target page named, for the H1 cases whose whole
    // point is that the page is not `kHeapPage` and may not exist at all.
    std::uint64_t RecordOnPage(PageId page, UndoRecordType type, std::uint16_t slot,
                               std::uint64_t tuple_key) {
        UndoRecordFields rec{};
        rec.prior_trx_id = 5;
        rec.prior_undo_ptr = kNoUndoPtr;
        rec.target_page_id = page;
        rec.target_slot = slot;
        rec.type = static_cast<std::uint8_t>(type);
        rec.txn_prev_undo_ptr = kNoUndoPtr;
        rec.tuple_key = tuple_key;
        auto ptr = undo_.Append(kLoser, rec, {});
        EXPECT_TRUE(ptr.ok()) << ptr.status().message();
        return ptr.ok() ? ptr.value() : kNoUndoPtr;
    }

    // Appends one undo record for `kLoser`, linking it to `prev`, and
    // returns its pointer - the shape `TransactionManager::AppendUndo`
    // produces at runtime.
    std::uint64_t Record(UndoRecordType type, std::uint16_t slot, std::uint64_t tuple_key,
                         std::uint64_t prev, std::span<const std::byte> image = {},
                         std::uint64_t prior_trx_id = 5) {
        UndoRecordFields rec{};
        rec.prior_trx_id = prior_trx_id;
        rec.prior_undo_ptr = kNoUndoPtr;
        rec.target_page_id = kHeapPage;
        rec.target_slot = slot;
        rec.type = static_cast<std::uint8_t>(type);
        rec.txn_prev_undo_ptr = prev;
        rec.tuple_key = tuple_key;
        auto ptr = undo_.Append(kLoser, rec, image);
        EXPECT_TRUE(ptr.ok()) << ptr.status().message();
        return ptr.ok() ? ptr.value() : kNoUndoPtr;
    }

    // Points the record at `ptr` at `prev` instead, in place: the shape a
    // damaged chain has.
    void Relink(std::uint64_t ptr, std::uint64_t prev) {
        auto read = undo_.Read(ptr);
        ASSERT_TRUE(read.ok()) << read.status().message();
        auto page = store_.Get(UndoPtrPageId(ptr));
        ASSERT_TRUE(page.ok()) << page.status().message();
        const UndoVersion& was = read.value();
        UndoRecordFields rec{};
        rec.prior_trx_id = was.prior_trx_id;
        rec.prior_undo_ptr = was.prior_undo_ptr;
        rec.target_page_id = was.target_page_id;
        rec.target_slot = was.target_slot;
        rec.type = static_cast<std::uint8_t>(was.type);
        rec.tuple_key = was.tuple_key;
        rec.txn_prev_undo_ptr = prev;
        ASSERT_TRUE(UndoPageWriteAt(page.value().bytes(), UndoPtrOffset(ptr), rec, was.image).ok());
    }

    wal::AnalysisResult Losing(std::uint64_t head) {
        wal::AnalysisResult a;
        a.transactions[kLoser] = wal::TxnState{wal::TxnOutcome::kLoser, head};
        a.losers = 1;
        return a;
    }
};

// ---- The chain, walked from the head -------------------------------------

TEST_F(RecoveryUndoTest, AnInsertsSlotIsRetired) {
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(42, 0xA1), kLoser, kNoUndoPtr).ok());
    const std::uint64_t head = Record(UndoRecordType::kInsert, 0, 42, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(undo.compensations(), 1u);
    EXPECT_EQ(undo.transactions(), 1u);

    heap::PageView after(Heap());
    EXPECT_FALSE(after.PayloadAt(0, after.slot_count()).ok()) << "the slot was not retired";
}

TEST_F(RecoveryUndoTest, AnOverwriteIsRestoredByteForByte) {
    const auto before = Payload(42, 0xB0);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(before, /*trx_id=*/5, kNoUndoPtr).ok());
    // The loser's version, over the top of it.
    ASSERT_TRUE(view.OverwriteTuple(0, Payload(42, 0xEE), kLoser, kNoUndoPtr).ok());

    const std::uint64_t head = Record(UndoRecordType::kOverwrite, 0, 42, kNoUndoPtr, before);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());

    heap::PageView after(Heap());
    auto tuple = after.ReadTuple(0);
    ASSERT_TRUE(tuple.ok()) << tuple.status().message();
    EXPECT_EQ(std::vector<std::byte>(tuple.value().payload.begin(), tuple.value().payload.end()),
              before);
    EXPECT_EQ(tuple.value().trx_id, 5u) << "the pre-loser writer was not restored";
}

TEST_F(RecoveryUndoTest, ADeleteMarkIsCleared) {
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(42, 0xC3), /*trx_id=*/5, kNoUndoPtr).ok());
    ASSERT_TRUE(view.DeleteMark(0, kLoser).ok());

    const std::uint64_t head = Record(UndoRecordType::kDeleteMark, 0, 42, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());

    heap::PageView after(Heap());
    auto tuple = after.ReadTuple(0);
    ASSERT_TRUE(tuple.ok()) << tuple.status().message() << " - the row is still deleted";
    EXPECT_EQ(tuple.value().trx_id, 5u);
}

TEST_F(RecoveryUndoTest, EveryRecordInTheChainIsCompensated) {
    // Three writes by one transaction, linked newest-last, walked
    // newest-first. This is the property the whole of RV10 exists for: the
    // chain reaches all three whatever the replay range contained.
    heap::PageView view(Heap());
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(view.InsertTuple(Payload(100 + i, 0xD0), kLoser, kNoUndoPtr).ok());
    }
    std::uint64_t prev = kNoUndoPtr;
    for (int i = 0; i < 3; ++i) {
        prev = Record(UndoRecordType::kInsert, static_cast<std::uint16_t>(i),
                      100 + static_cast<std::uint64_t>(i), prev);
    }

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(prev)).ok());
    EXPECT_EQ(undo.compensations(), 3u);

    heap::PageView after(Heap());
    for (std::uint16_t i = 0; i < 3; ++i) {
        EXPECT_FALSE(after.PayloadAt(i, after.slot_count()).ok()) << "slot " << i << " survived";
    }
}

// ---- Re-running, which is what a crash during undo causes ----------------

TEST_F(RecoveryUndoTest, RunningTwiceIsAByteForByteNoOp) {
    const auto before = Payload(42, 0xB0);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(before, /*trx_id=*/5, kNoUndoPtr).ok());
    ASSERT_TRUE(view.OverwriteTuple(0, Payload(42, 0xEE), kLoser, kNoUndoPtr).ok());
    ASSERT_TRUE(view.InsertTuple(Payload(43, 0xF0), kLoser, kNoUndoPtr).ok());

    std::uint64_t prev = Record(UndoRecordType::kOverwrite, 0, 42, kNoUndoPtr, before);
    prev = Record(UndoRecordType::kInsert, 1, 43, prev);

    RecoveryUndo first(undo_);
    ASSERT_TRUE(first.RollBack(store_, Losing(prev)).ok());
    auto page = store_.Get(kHeapPage);
    ASSERT_TRUE(page.ok());
    const std::vector<std::byte> after_first(page.value().bytes().begin(), page.value().bytes().end());

    RecoveryUndo second(undo_);
    ASSERT_TRUE(second.RollBack(store_, Losing(prev)).ok()) << "a re-run must not fail";
    auto again = store_.Get(kHeapPage);
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(std::vector<std::byte>(again.value().bytes().begin(), again.value().bytes().end()), after_first);

    // And it recognised the retired slot rather than reading it as a
    // missing row - the difference between resuming and refusing.
    EXPECT_EQ(second.already_done(), 1u);
}

// ---- A row the loser inserted and then wrote again (AUDIT_001 18-1) -------
//
// The chain is newest first, so the newer write is met before the insert that
// explains why its row is gone: an earlier pass, or the live rollback the
// crash cut off before its TXN_ABORT, retired the slot.

TEST_F(RecoveryUndoTest, AWriteOverTheLosersOwnRetiredInsertIsWorkAlreadyDone) {
    for (const UndoRecordType newer : {UndoRecordType::kOverwrite, UndoRecordType::kDeleteMark}) {
        heap::PageView view(Heap());
        auto placed = view.InsertTuple(Payload(42, 0xA1), kLoser, kNoUndoPtr);
        ASSERT_TRUE(placed.ok());
        const std::uint16_t slot = placed.value();
        std::uint64_t head = Record(UndoRecordType::kInsert, slot, 42, kNoUndoPtr);
        // Written twice: both records are explained by the one insert.
        head = Record(UndoRecordType::kOverwrite, slot, 42, head, Payload(42, 0xA1), kLoser);
        head = Record(newer, slot, 42, head,
                      newer == UndoRecordType::kOverwrite ? Payload(42, 0xA2)
                                                          : std::vector<std::byte>{},
                      kLoser);
        RecoveryUndo first(undo_);
        ASSERT_TRUE(first.RollBack(store_, Losing(head)).ok());
        EXPECT_EQ(first.compensations(), 3u);

        RecoveryUndo second(undo_);
        const Status s = second.RollBack(store_, Losing(head));
        ASSERT_TRUE(s.ok()) << s.message();
        EXPECT_EQ(second.already_done(), 3u);
        EXPECT_EQ(second.compensations(), 0u);
        EXPECT_EQ(second.transactions(), 1u);
    }
}

TEST_F(RecoveryUndoTest, AMissingRowNoOlderInsertOfItExplainsFailsTheMount) {
    // Slots 0 and 1 dead, nothing at either.
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(42, 0xA1), kLoser, kNoUndoPtr).ok());
    ASSERT_TRUE(view.InsertTuple(Payload(43, 0xA1), kLoser, kNoUndoPtr).ok());
    ASSERT_TRUE(view.RetireSlot(0).ok());
    ASSERT_TRUE(view.RetireSlot(1).ok());
    const auto refused = [&](std::uint64_t head, const char* what) {
        RecoveryUndo undo(undo_);
        const Status s = undo.RollBack(store_, Losing(head));
        EXPECT_EQ(s.code(), StatusCode::kCorruption) << what << ": " << s.message();
        EXPECT_NE(s.message().find("row id 42"), std::string::npos) << what << ": " << s.message();
        EXPECT_EQ(undo.transactions(), 0u) << what;
    };
    for (const UndoRecordType lost : {UndoRecordType::kOverwrite, UndoRecordType::kDeleteMark}) {
        refused(Record(lost, 0, 42, kNoUndoPtr), "no insert at all");
        refused(Record(lost, 0, 42, Record(UndoRecordType::kInsert, 1, 43, kNoUndoPtr)),
                "an older insert of another key");
        refused(Record(lost, 0, 42, Record(UndoRecordType::kInsert, 1, 42, kNoUndoPtr)),
                "an older insert of the key at another slot");
        refused(Record(UndoRecordType::kInsert, 0, 42, Record(lost, 0, 42, kNoUndoPtr)),
                "the insert is the newer record");
    }
}

// ---- Who undo owes nothing to -------------------------------------------

TEST_F(RecoveryUndoTest, AWinnerAndAnAbortedTransactionAreLeftAlone) {
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(42, 0xA1), 11, kNoUndoPtr).ok());
    const std::uint64_t head = Record(UndoRecordType::kInsert, 0, 42, kNoUndoPtr);

    wal::AnalysisResult a;
    a.transactions[11] = wal::TxnState{wal::TxnOutcome::kWinner, head};
    a.transactions[12] = wal::TxnState{wal::TxnOutcome::kAborted, head};

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, a).ok());
    EXPECT_EQ(undo.compensations(), 0u);
    EXPECT_EQ(undo.transactions(), 0u);

    heap::PageView after(Heap());
    EXPECT_TRUE(after.PayloadAt(0, after.slot_count()).ok()) << "a winner's row was retired";
}

TEST_F(RecoveryUndoTest, ALoserThatWroteNothingIsStillFinished) {
    // Head of kNoUndoPtr: nothing to compensate, but it still counts as
    // rolled back so the TXN_ABORT is written and a second recovery stops
    // calling it a loser.
    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(kNoUndoPtr)).ok());
    EXPECT_EQ(undo.compensations(), 0u);
    EXPECT_EQ(undo.transactions(), 1u);
}

// ---- §4a: a row that moved refuses the mount -----------------------------

TEST_F(RecoveryUndoTest, ARecordWhoseRowMovedIsCorruptionRatherThanAWrongWrite) {
    // The leaf-division case, reproduced by putting a *different* row where
    // the record says the loser's was. Compensating here would overwrite a
    // row this transaction never touched - main's own words for why the
    // live path refuses it without a locator, and recovery has none.
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(999, 0x11), /*trx_id=*/5, kNoUndoPtr).ok());
    const std::uint64_t head = Record(UndoRecordType::kOverwrite, 0, /*tuple_key=*/42, kNoUndoPtr,
                                      Payload(42, 0xB0));

    RecoveryUndo undo(undo_);
    auto s = undo.RollBack(store_, Losing(head));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
    EXPECT_NE(s.message().find("999"), std::string::npos)
        << "the message should name what it found: " << s.message();

    // And it wrote nothing.
    heap::PageView after(Heap());
    auto tuple = after.ReadTuple(0);
    ASSERT_TRUE(tuple.ok());
    EXPECT_EQ(tuple.value().trx_id, 5u);
}

// ---- A loser's spills (VC-B3) --------------------------------------------

TEST_F(RecoveryUndoTest, ALoserThatCrashedBetweenTheAppendAndTheTupleWriteLeavesNoOrphan) {
    // **The case this record type exists for.** VARHEAP_APPEND precedes the
    // HEAP_INSERT whose cell points at it, so a crash between the two
    // leaves a value nothing references.
    // `docs/rules/rule-fixed-length-tuple.md` §5 used to hand that orphan
    // to "purge's reclamation sweep", which never existed. The append is a
    // link in the loser's own chain now, so undo reaches it like any other
    // write - and the chain here holds *only* the spill, which is exactly
    // what a crash before the tuple write leaves behind.
    constexpr PageId kVarHeapPage = server::kFirstUserPageId + 2;
    auto page = store_.CreateAt(kVarHeapPage);
    ASSERT_TRUE(page.ok()) << page.status().message();
    ASSERT_TRUE(varheap::FormatPage(page.value().bytes(), /*owner_oid=*/9).ok());

    const std::uint16_t kept = Spill(kVarHeapPage, "a committed value");
    const std::uint16_t doomed = Spill(kVarHeapPage, "the loser's value");

    const std::uint64_t head = VarHeapRecord(kVarHeapPage, doomed, /*tuple_key=*/1, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(undo.compensations(), 1u);

    auto after = store_.GetForRead(kVarHeapPage);
    ASSERT_TRUE(after.ok());
    EXPECT_EQ(varheap::PageRead(after.value().bytes(), doomed).status().code(),
              StatusCode::kNotFound);
    // And only the loser's: a release that swept the page would take a
    // committed value with it.
    auto survivor = varheap::PageRead(after.value().bytes(), kept);
    ASSERT_TRUE(survivor.ok()) << survivor.status().message();
    EXPECT_EQ(survivor.value().size(), std::string("a committed value").size());
}

TEST_F(RecoveryUndoTest, ASpillWhoseAppendWasNeverRedoneIsWorkAlreadyDone) {
    // **The exposure phase B's own ordering opens.** The
    // `UNDO_WRITE{kVarHeapAppend}` is written *before* the
    // PAGE_INIT/VARHEAP_APPEND that fill the slot, so a log whose readable
    // prefix ends between them leaves the loser's chain naming a slot redo
    // never created. The WAL rule guarantees only the converse - a flushed
    // page image implies its records are durable - so this is a state the
    // engine must survive, not a torn-write hypothesis.
    //
    // Refusing the mount over it would fail a recovery in which the WAL
    // behaved correctly. An append that was never redone has nothing to
    // undo, so it counts as work already finished.
    constexpr PageId kVarHeapPage = server::kFirstUserPageId + 2;
    auto page = store_.CreateAt(kVarHeapPage);
    ASSERT_TRUE(page.ok());
    ASSERT_TRUE(varheap::FormatPage(page.value().bytes(), /*owner_oid=*/9).ok());
    // The page exists but the append never landed: slot 0 is past its
    // (empty) directory.
    const std::uint64_t head = VarHeapRecord(kVarHeapPage, /*slot=*/0, /*tuple_key=*/1, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok())
        << "the mount was refused over an append redo never applied";
    EXPECT_EQ(undo.already_done(), 1u);
    EXPECT_EQ(undo.compensations(), 0u);
}

TEST_F(RecoveryUndoTest, ASpillWhosePageWasNeverRedoneIsWorkAlreadyDone) {
    // The same state one page out: on a chain-growing spill the PAGE_INIT
    // is written with the append, so a prefix ending before both leaves the
    // record naming a page that does not exist either.
    const std::uint64_t head =
        VarHeapRecord(server::kFirstUserPageId + 900, /*slot=*/0, /*tuple_key=*/1, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok())
        << "the mount was refused over a var-heap page redo never created";
    EXPECT_EQ(undo.already_done(), 1u);
}

// ---- H1: the same rule, for kInsert --------------------------------------
//
// `kVarHeapAppend`'s two tests above have `kInsert` twins, and until
// 2026-08-29 the twins failed the mount. The ordering that produces the
// state is the same one: an `UNDO_WRITE` is written **before** the
// `HEAP_INSERT` it can undo, so a log whose readable prefix ends between
// them leaves this chain naming a row redo never wrote.
//
// **Constructed directly rather than reached by a sim run**, and that is
// deliberate: `MemoryLogDevice::Crash()` drops everything since the last
// `Sync`, so `ckdbs-sim` cuts the log only at record boundaries it chose -
// it cannot end a prefix *between* two records of one statement, which is
// precisely this state. 171 green sim runs were not evidence about it
// (`known-gaps.md`, and `sim/faults.hpp`'s note on the absent
// `Crash(prefix)` primitive).
TEST_F(RecoveryUndoTest, AnInsertWhoseSlotWasNeverRedoneIsWorkAlreadyDone) {
    // The page exists - other rows of the same chain were redone - but this
    // insert's slot is past the directory's end, which is what a slot redo
    // never appended looks like. Before H1 the `slot < slot_count()` clause
    // sent exactly this through the identity check, and the mount refused
    // naming a row that had never been written.
    const std::uint64_t head = Record(UndoRecordType::kInsert, /*slot=*/0, /*tuple_key=*/42, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok())
        << "the mount was refused over an insert redo never applied";
    EXPECT_EQ(undo.already_done(), 1u);
    EXPECT_EQ(undo.compensations(), 0u);
}

TEST_F(RecoveryUndoTest, AnInsertWhosePageWasNeverRedoneIsWorkAlreadyDone) {
    // The same state one page out: an insert that grew the chain writes its
    // PAGE_INIT after the UNDO_WRITE too, so a prefix ending before both
    // leaves the record naming a page that does not exist. The var-heap
    // twin is `ASpillWhosePageWasNeverRedoneIsWorkAlreadyDone`.
    const std::uint64_t head = RecordOnPage(server::kFirstUserPageId + 900,
                                            UndoRecordType::kInsert, /*slot=*/0, /*tuple_key=*/42);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok())
        << "the mount was refused over a heap page redo never created";
    EXPECT_EQ(undo.already_done(), 1u);
}

TEST_F(RecoveryUndoTest, AnOverwriteWhosePageIsMissingStillFailsTheMount) {
    // The distinction H1's arm must not swallow, and the reason it tests
    // the record type rather than the store's code alone: "the insert was
    // never applied" is a legitimate recovery state, an **overwrite**
    // naming a page that does not exist is not - an overwrite supersedes a
    // row that existed before this transaction, so redo not having created
    // its page is damage rather than ordering.
    const std::uint64_t head = RecordOnPage(server::kFirstUserPageId + 901,
                                            UndoRecordType::kOverwrite, /*slot=*/0, /*tuple_key=*/42);

    RecoveryUndo undo(undo_);
    EXPECT_FALSE(undo.RollBack(store_, Losing(head)).ok())
        << "a missing page was excused for a record type that cannot explain it";
}

TEST_F(RecoveryUndoTest, ASpillOnAPageStillItsFormerOwnersIsWorkAlreadyDone) {
    // AUDIT_001 32-1: the chain grew onto a freed btree leaf and the log ends
    // between the undo record and the PAGE_INIT, so the device still holds the
    // leaf. Its directory has slot 0, where a var-heap page keeps its count.
    constexpr PageId kFreedLeaf = server::kFirstUserPageId + 2;
    auto page = store_.CreateAt(kFreedLeaf);
    ASSERT_TRUE(page.ok());
    auto leaf = heap::PageView::CreateEmptyAs(page.value().bytes(), /*min_key=*/1,
                                              PageType::kBtreeLeaf);
    ASSERT_TRUE(leaf.ok());
    ASSERT_TRUE(leaf.value().InsertTuple(Payload(42, 0xA1), /*trx_id=*/5, kNoUndoPtr).ok());
    ASSERT_TRUE(leaf.value().RetireSlot(0).ok());
    const std::vector<std::byte> before(page.value().bytes().begin(), page.value().bytes().end());
    page.value().Release();
    const std::uint64_t head = VarHeapRecord(kFreedLeaf, /*slot=*/0, /*tuple_key=*/1, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    const Status s = undo.RollBack(store_, Losing(head));
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(undo.already_done(), 1u);
    EXPECT_EQ(undo.compensations(), 0u);
    auto after = store_.GetForRead(kFreedLeaf);
    ASSERT_TRUE(after.ok());
    EXPECT_TRUE(std::equal(before.begin(), before.end(), after.value().bytes().begin()))
        << "undo wrote another relation's page";
    after.value().Release();

    // Recovery's reading alone: a live rollback placed the value moments ago
    // (`TransactionManager::Compensate` calls this), and reports it.
    EXPECT_EQ(ReleaseVarHeapSlot(store_, nullptr, kLoser, kFreedLeaf, 0).status().code(),
              StatusCode::kCorruption);
}

TEST_F(RecoveryUndoTest, ASpillNamingACatalogPageStillFailsTheMount) {
    // The distinction the arm above must not swallow: a catalog page is never
    // freed, so no spill's page can have been one and the record is damage.
    // It holds `nr_slots` at the same body offset a var-heap page does.
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(42, 0xA1), kLoser, kNoUndoPtr).ok());
    const std::uint64_t head = VarHeapRecord(kHeapPage, /*slot=*/0, /*tuple_key=*/42, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    EXPECT_EQ(undo.RollBack(store_, Losing(head)).code(), StatusCode::kCorruption);
}

TEST_F(RecoveryUndoTest, ARunTwiceOverASpillIsAByteForByteNoOp) {
    // A crash *during* undo replays a prefix of the compensations, so each
    // must be a no-op the second time (recovery_undo.hpp - no CLR). A
    // release writes a zero over a slot offset, so the second run writes
    // the same zero; this asserts the whole page, not just the status.
    constexpr PageId kVarHeapPage = server::kFirstUserPageId + 2;
    auto page = store_.CreateAt(kVarHeapPage);
    ASSERT_TRUE(page.ok());
    ASSERT_TRUE(varheap::FormatPage(page.value().bytes(), /*owner_oid=*/9).ok());
    const std::uint16_t doomed = Spill(kVarHeapPage, "twice");
    const std::uint64_t head = VarHeapRecord(kVarHeapPage, doomed, /*tuple_key=*/1, kNoUndoPtr);

    RecoveryUndo first(undo_);
    ASSERT_TRUE(first.RollBack(store_, Losing(head)).ok());
    std::array<std::byte, kPageSize> once{};
    {
        auto snapshot = store_.GetForRead(kVarHeapPage);
        ASSERT_TRUE(snapshot.ok());
        std::memcpy(once.data(), snapshot.value().bytes().data(), kPageSize);
    }

    RecoveryUndo second(undo_);
    ASSERT_TRUE(second.RollBack(store_, Losing(head)).ok());
    auto after = store_.GetForRead(kVarHeapPage);
    ASSERT_TRUE(after.ok());
    EXPECT_EQ(std::memcmp(after.value().bytes().data(), once.data(), kPageSize), 0)
        << "the second undo run changed the var-heap page";
}

TEST_F(RecoveryUndoTest, AChainThatDoesNotTerminateIsCorruptionRatherThanAHang) {
    // A record linked to itself. Undo must report it, not spin: a damaged
    // chain is the one input a mount cannot be allowed to hang on.
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(42, 0xA1), kLoser, kNoUndoPtr).ok());

    UndoRecordFields rec{};
    rec.target_page_id = kHeapPage;
    rec.target_slot = 0;
    rec.type = static_cast<std::uint8_t>(UndoRecordType::kDeleteMark);
    rec.tuple_key = 42;
    // Appended first, then pointed at itself. Predicting the pointer instead
    // - `EncodeUndoPtr(kUndoPage, kUndoRecordsOffset)` - guesses which page
    // `UndoLog::Append` will allocate, and it does not use the fixture's
    // undo page at all: it calls `CreateNew()`, which lands wherever the
    // store's cursor is. The self-link is the point of the test; where the
    // record physically sits is not.
    auto ptr = undo_.Append(kLoser, rec, {});
    ASSERT_TRUE(ptr.ok()) << ptr.status().message();

    rec.txn_prev_undo_ptr = ptr.value();
    auto landed = store_.Get(UndoPtrPageId(ptr.value()));
    ASSERT_TRUE(landed.ok()) << landed.status().message();
    ASSERT_TRUE(UndoPageWriteAt(landed.value().bytes(), UndoPtrOffset(ptr.value()), rec, {}).ok());

    RecoveryUndo undo(undo_);
    auto s = undo.RollBack(store_, Losing(ptr.value()));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
}


TEST_F(RecoveryUndoTest, ACycleOfTwoRecordsIsCorruption) {
    // A -> B -> A: no record links to itself, so only a check that remembers
    // more than the last step can see it (the audit's G16).
    const std::uint64_t a = Record(UndoRecordType::kInsert, /*slot=*/5, 1, kNoUndoPtr);
    const std::uint64_t b = Record(UndoRecordType::kInsert, /*slot=*/6, 2, a);
    Relink(a, b);

    RecoveryUndo undo(undo_);
    auto s = undo.RollBack(store_, Losing(b));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
    // Found by the cycle check, and soon - within three times the cycle's
    // length - rather than by a budget after 2^20 steps.
    EXPECT_NE(s.message().find("revisits"), std::string::npos) << s.message();
    EXPECT_LE(undo.already_done(), 3u * 2 + 2);
}

TEST_F(RecoveryUndoTest, ALongAcyclicChainIsRolledBackWhole) {
    // A loser's chain is bounded by its cycle check, not a length: the live
    // `Abort` rolls back a trail of any length, and a budget refused a
    // statement over 2^20 rows at every mount after a crash (G16). The
    // records are inserts whose slots redo never placed - each compensates
    // as already done, so the chain is long and cheap, and spans many undo
    // pages - past 2^20, the budget that refused it.
    constexpr std::uint64_t kRecords = (std::uint64_t{1} << 20) + 1;
    std::uint64_t head = kNoUndoPtr;
    for (std::uint64_t i = 0; i < kRecords; ++i) {
        head = Record(UndoRecordType::kInsert, /*slot=*/9, 1000 + i, head);
        ASSERT_NE(head, kNoUndoPtr);
    }
    RecoveryUndo undo(undo_);
    const Status s = undo.RollBack(store_, Losing(head));
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(undo.already_done(), kRecords);
    EXPECT_EQ(undo.transactions(), 1u);
}

// ---- BD-S1: a loser's row a shift or a divide moved (BD-R3 E1, BD-Q8) ------
//
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md` §1.2. Under
// sorted placement a btree row's slot changes after its undo record named
// it: a later insert below it shifts it right, a divide moves it to the
// right sibling. Recovery undo re-finds the row by tuple key on a `kBtreeLeaf` -
// the recorded leaf, then rightward - and compensates only a version the
// loser wrote. Red at BD-S0, where a dead or missing slot counts as done and
// the row survives the crash.

class RecoveryUndoLeafTest : public RecoveryUndoTest {
protected:
    static constexpr PageId kRightLeaf = server::kFirstUserPageId + 2;

    void SetUp() override {
        RecoveryUndoTest::SetUp();
        ASSERT_TRUE(heap::PageView::CreateEmptyAs(Heap(), /*min_key=*/1, PageType::kBtreeLeaf)
                        .ok());
    }

    // Every key a live or delete-marked slot carries, in slot order, on `page`.
    std::vector<std::uint64_t> Keys(PageId page) {
        auto p = store_.Get(page);
        EXPECT_TRUE(p.ok()) << p.status().message();
        heap::PageView view(p.value().bytes());
        std::vector<std::uint64_t> keys;
        const std::uint16_t n = view.slot_count();
        for (std::uint16_t i = 0; i < n; ++i) {
            auto payload = view.PayloadAt(i, n);
            if (!payload.ok()) continue;
            auto id = KeystoneIdOfPayload(payload.value());
            EXPECT_TRUE(id.ok());
            keys.push_back(id.value());
        }
        return keys;
    }
};

TEST_F(RecoveryUndoLeafTest, ALoserWhoseFirstRowItsSecondShiftedRightIsRolledBackWhole) {
    // §1.2's silent case: the loser placed 50 at slot 0, then 40, which
    // sorts below it and took slot 0, shifting 50 to slot 1. Both records
    // name slot 0. Undo retires 40 for the newer record and must then find
    // 50 by its key, not count slot 0's corpse as done.
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(40, 0x40), kLoser, kNoUndoPtr).ok());
    ASSERT_TRUE(view.InsertTuple(Payload(50, 0x50), kLoser, kNoUndoPtr).ok());
    const std::uint64_t first = Record(UndoRecordType::kInsert, /*slot=*/0, /*tuple_key=*/50, kNoUndoPtr);
    const std::uint64_t head = Record(UndoRecordType::kInsert, /*slot=*/0, /*tuple_key=*/40, first);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_TRUE(Keys(kHeapPage).empty()) << "a loser's row survived the crash";
}

TEST_F(RecoveryUndoLeafTest, ALoserRowADivideMovedToTheRightSiblingIsRolledBack) {
    // The loser placed 150 at slot 2 of this leaf; a divide then moved it
    // to a new right sibling, where it is at slot 0. The record still names
    // this leaf and slot 2, which now lies past the directory's end.
    auto right = store_.CreateAt(kRightLeaf);
    ASSERT_TRUE(right.ok()) << right.status().message();
    auto right_view = heap::PageView::CreateEmptyAs(right.value().bytes(), /*min_key=*/100,
                                                    PageType::kBtreeLeaf);
    ASSERT_TRUE(right_view.ok());
    ASSERT_TRUE(right_view.value().InsertTuple(Payload(150, 0x15), kLoser, kNoUndoPtr).ok());
    ASSERT_TRUE(right_view.value().InsertTuple(Payload(160, 0x16), /*trx_id=*/5, kNoUndoPtr).ok());
    right.value().Release();

    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(10, 0x10), /*trx_id=*/5, kNoUndoPtr).ok());
    ASSERT_TRUE(view.InsertTuple(Payload(20, 0x20), /*trx_id=*/5, kNoUndoPtr).ok());
    view.set_next_page_id(kRightLeaf);
    const std::uint64_t head = Record(UndoRecordType::kInsert, /*slot=*/2, /*tuple_key=*/150, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(Keys(kHeapPage), (std::vector<std::uint64_t>{10, 20}));
    EXPECT_EQ(Keys(kRightLeaf), (std::vector<std::uint64_t>{160}))
        << "the loser's moved row survived the crash";
}

TEST_F(RecoveryUndoLeafTest, AReFindOverACyclicLeafChainIsCorruptionNotAHang) {
    // The re-find is a leaf walk like every other, bounded by its cycle
    // check and not a 2^20-leaf budget a row pushed far right by splits
    // could outrun (the audit's G19, found by its review): a sibling link
    // back into the chain is refused as a revisit.
    auto right = store_.CreateAt(kRightLeaf);
    ASSERT_TRUE(right.ok()) << right.status().message();
    auto right_view = heap::PageView::CreateEmptyAs(right.value().bytes(), /*min_key=*/100,
                                                    PageType::kBtreeLeaf);
    ASSERT_TRUE(right_view.ok());
    right_view.value().set_next_page_id(kHeapPage);  // back to the first leaf
    right.value().Release();
    heap::PageView(Heap()).set_next_page_id(kRightLeaf);
    const std::uint64_t head =
        Record(UndoRecordType::kOverwrite, /*slot=*/0, /*tuple_key=*/500, kNoUndoPtr);

    RecoveryUndo undo(undo_);
    const Status s = undo.RollBack(store_, Losing(head));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
    EXPECT_NE(s.message().find("revisits"), std::string::npos) << s.message();
}

TEST_F(RecoveryUndoLeafTest, AnInsertWhoseLeafIsAStaleImageWithABrokenChainIsWorkAlreadyDone) {
    // H1's cause on a reused page (`ckdbs-sim-mc --churn` seed 22, 6 cores):
    // the page was an unlinked leaf, was freed, and was taken again for a
    // division whose BTREE_SPLIT the log's end cut off, after the undo record
    // that names it. The device holds the old leaf, whose right link names an
    // id since freed - or since taken by a page that is no leaf. The row was
    // never placed, so nothing is owed and the mount goes on.
    heap::PageView(Heap()).set_next_page_id(kRightLeaf);  // free: never created
    const std::uint64_t head =
        Record(UndoRecordType::kInsert, /*slot=*/0, /*tuple_key=*/500, kNoUndoPtr);
    {
        RecoveryUndo undo(undo_);
        const Status s = undo.RollBack(store_, Losing(head));
        ASSERT_TRUE(s.ok()) << s.message();
        EXPECT_EQ(undo.transactions(), 1u);
    }
    // A row the loser overwrote is a committed one, which must be there.
    const std::uint64_t over =
        Record(UndoRecordType::kOverwrite, /*slot=*/0, /*tuple_key=*/500, kNoUndoPtr);
    {
        RecoveryUndo undo(undo_);
        EXPECT_FALSE(undo.RollBack(store_, Losing(over)).ok());
    }
    // The undo pages came after the failed look-ups: any free id will do.
    auto other = store_.CreateAt(kHeapPage + 40);
    ASSERT_TRUE(other.ok()) << other.status().message();
    heap::PageView(Heap()).set_next_page_id(kHeapPage + 40);
    ASSERT_TRUE(heap::PageView::CreateEmptyAs(other.value().bytes(), /*min_key=*/1,
                                              PageType::kHeapData)
                    .ok());
    other.value().Release();
    {
        RecoveryUndo undo(undo_);
        const Status s = undo.RollBack(store_, Losing(head));
        EXPECT_TRUE(s.ok()) << s.message();
    }
    {
        RecoveryUndo undo(undo_);
        EXPECT_FALSE(undo.RollBack(store_, Losing(over)).ok());
    }
}

// 18-1 on a leaf: the insert is matched by its key and its leaf's owner, since
// a leaf's slots and a row's leaf both move.
TEST_F(RecoveryUndoLeafTest, AWriteOverTheLosersOwnRetiredInsertIsWorkAlreadyDone) {
    for (const UndoRecordType newer : {UndoRecordType::kOverwrite, UndoRecordType::kDeleteMark}) {
        std::uint64_t head = Record(UndoRecordType::kInsert, /*slot=*/0, 50, kNoUndoPtr);
        head = Record(newer, /*slot=*/3, 50, head,
                      newer == UndoRecordType::kOverwrite ? Payload(50, 0x50)
                                                          : std::vector<std::byte>{},
                      kLoser);
        RecoveryUndo undo(undo_);
        const Status s = undo.RollBack(store_, Losing(head));
        ASSERT_TRUE(s.ok()) << s.message();
        EXPECT_EQ(undo.already_done(), 2u);
        EXPECT_EQ(undo.transactions(), 1u);

        RecoveryUndo alone(undo_);
        EXPECT_EQ(alone.RollBack(store_, Losing(Record(newer, 0, 50, kNoUndoPtr))).code(),
                  StatusCode::kCorruption);
    }
}

TEST_F(RecoveryUndoLeafTest, AnInsertOfTheKeyIntoAnotherRelationExplainsNothing) {
    auto other = store_.CreateAt(kRightLeaf);
    ASSERT_TRUE(other.ok()) << other.status().message();
    ASSERT_TRUE(heap::PageView::CreateEmptyAs(other.value().bytes(), /*min_key=*/1,
                                              PageType::kBtreeLeaf, /*owner_oid=*/9)
                    .ok());
    other.value().Release();
    const std::uint64_t insert =
        RecordOnPage(kRightLeaf, UndoRecordType::kInsert, /*slot=*/0, /*tuple_key=*/50);
    const std::uint64_t head = Record(UndoRecordType::kOverwrite, 0, 50, insert);

    RecoveryUndo undo(undo_);
    EXPECT_EQ(undo.RollBack(store_, Losing(head)).code(), StatusCode::kCorruption);
}

// ---- KEY-AA-001: an insert placed over a tombstone, undone ----------------
//
// `instructions/v3.6.0/key-aa-001-s1-proof.md` §3.4 (IO-6, IO-7, N-2, N-3).
// The slot's whole version state - writer, link, delete flag, bytes - is
// what the insert-over record restores, and the loser's id leaves the slot
// in the last of the two compensation writes only.

class RecoveryUndoInsertOverTest : public RecoveryUndoLeafTest {
protected:
    static constexpr std::uint64_t kDeleter = 5;
    static constexpr std::uint64_t kKey = 50;

    // The insert-over record of `kLoser` for `kKey`: the tombstone
    // `deleter` stamped, its link `link` and its bytes `image`.
    std::uint64_t InsertOver(std::span<const std::byte> image, std::uint64_t deleter,
                             std::uint64_t link, std::uint64_t prev, PageId page = kHeapPage) {
        UndoRecordFields rec{};
        rec.prior_trx_id = deleter;
        rec.prior_undo_ptr = link;
        rec.target_page_id = page;
        rec.target_slot = 0;
        rec.type = static_cast<std::uint8_t>(UndoRecordType::kInsertOver);
        rec.txn_prev_undo_ptr = prev;
        rec.tuple_key = kKey;
        auto ptr = undo_.Append(kLoser, rec, image);
        EXPECT_TRUE(ptr.ok()) << ptr.status().message();
        return ptr.ok() ? ptr.value() : kNoUndoPtr;
    }

    struct Slot {
        std::uint64_t trx_id = 0;
        std::uint64_t undo_ptr = 0;
        bool deleted = false;
        std::vector<std::byte> bytes;
        bool operator==(const Slot&) const = default;
    };
    Slot SlotZero() {
        heap::PageView view(Heap());
        auto tuple = view.ReadTuple(0);
        EXPECT_TRUE(tuple.ok()) << tuple.status().message();
        if (!tuple.ok()) return {};
        return {tuple.value().trx_id, tuple.value().undo_ptr, tuple.value().deleted,
                std::vector<std::byte>(tuple.value().payload.begin(),
                                       tuple.value().payload.end())};
    }
};

TEST_F(RecoveryUndoInsertOverTest, TheTombstoneIsPutBackWholeFlagDeleterLinkAndBytes) {
    // X5 at the unit: the loser's row over a tombstone whose link is the
    // deleter's own delete record. Retiring the slot (an insert's undo) or
    // restoring the bytes live (an overwrite's) both lose a row.
    const std::vector<std::byte> tomb = Payload(kKey, 0xD1);
    const std::uint64_t deleters_record =
        Record(UndoRecordType::kDeleteMark, 0, kKey, kNoUndoPtr, {}, /*prior_trx_id=*/3);
    const std::uint64_t head = InsertOver(tomb, kDeleter, deleters_record, kNoUndoPtr);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(kKey, 0xA7), kLoser, head).ok());

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(SlotZero(), (Slot{kDeleter, deleters_record, true, tomb}));
    EXPECT_EQ(undo.compensations(), 1u);
}

TEST_F(RecoveryUndoInsertOverTest, ACutAfterTheFirstCompensationWriteIsCompensatedAgain) {
    // N-2: after `HEAP_OVERWRITE{loser, link, tombstone bytes}` alone the
    // slot still names the loser, so the next pass runs both writes again.
    // Had that first write stamped the deleter, this slot would read "not
    // the loser's" and the deleted row would stay live.
    const std::vector<std::byte> tomb = Payload(kKey, 0xD1);
    const std::uint64_t head = InsertOver(tomb, kDeleter, kNoUndoPtr, kNoUndoPtr);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(tomb, kLoser, kNoUndoPtr).ok());

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(SlotZero(), (Slot{kDeleter, kNoUndoPtr, true, tomb}));
}

TEST_F(RecoveryUndoInsertOverTest, ASlotThatIsTheTombstoneAgainIsWorkAlreadyDone) {
    // Both compensation writes survived the cut, or the forward path's undo
    // record did and neither page write: the slot names the deleter.
    const std::vector<std::byte> tomb = Payload(kKey, 0xD1);
    const std::uint64_t head = InsertOver(tomb, kDeleter, kNoUndoPtr, kNoUndoPtr);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(tomb, kDeleter, kNoUndoPtr).ok());
    ASSERT_TRUE(view.DeleteMark(0, kDeleter).ok());

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(SlotZero(), (Slot{kDeleter, kNoUndoPtr, true, tomb}));
    EXPECT_EQ(undo.already_done(), 1u);
    EXPECT_EQ(undo.compensations(), 0u);
}

TEST_F(RecoveryUndoInsertOverTest, AKeyInNoLeafIsWorkAlreadyDoneAndTheMountGoesOn) {
    // X12's arm (IO-7, N-3): the rollback put the tombstone back, a retire
    // on another core took the slot, and the crash kept both and lost the
    // abort record. The key is in no leaf; nothing is left to undo.
    const std::uint64_t head = InsertOver(Payload(kKey, 0xD1), kDeleter, kNoUndoPtr, kNoUndoPtr);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(40, 0x40), /*trx_id=*/5, kNoUndoPtr).ok());

    RecoveryUndo undo(undo_);
    const Status s = undo.RollBack(store_, Losing(head));
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(undo.already_done(), 1u);
    EXPECT_EQ(Keys(kHeapPage), (std::vector<std::uint64_t>{40}));
}

TEST_F(RecoveryUndoInsertOverTest, AWriteOverAnInsertOverWhoseKeyIsInNoLeafIsDoneToo) {
    // The same crash with the loser's row updated after it was placed (18-1).
    std::uint64_t head = InsertOver(Payload(kKey, 0xD1), kDeleter, kNoUndoPtr, kNoUndoPtr);
    head = Record(UndoRecordType::kOverwrite, 0, kKey, head, Payload(kKey, 0xA7), kLoser);

    RecoveryUndo undo(undo_);
    const Status s = undo.RollBack(store_, Losing(head));
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(undo.already_done(), 2u);
}

TEST_F(RecoveryUndoInsertOverTest, ADeleteAndAnInsertOverItByOneLoserRestoreTheFirstRow) {
    // §3.4's chain of one transaction: the loser deleted the committed row,
    // then placed a row over its own tombstone. Newest first, the insert's
    // undo leaves the loser's tombstone and the delete's clears it.
    const std::vector<std::byte> first = Payload(kKey, 0xF1);
    const std::uint64_t deleted =
        Record(UndoRecordType::kDeleteMark, 0, kKey, kNoUndoPtr, {}, /*prior_trx_id=*/kDeleter);
    const std::uint64_t head = InsertOver(first, kLoser, deleted, deleted);
    heap::PageView view(Heap());
    ASSERT_TRUE(view.InsertTuple(Payload(kKey, 0xA7), kLoser, head).ok());

    RecoveryUndo undo(undo_);
    ASSERT_TRUE(undo.RollBack(store_, Losing(head)).ok());
    EXPECT_EQ(SlotZero(), (Slot{kDeleter, kNoUndoPtr, false, first}));
    EXPECT_EQ(undo.compensations(), 2u);
}

TEST_F(RecoveryUndoInsertOverTest, ARecordNamingAHeapPageIsCorruption) {
    // Q12 (a): an insert over a tombstone is written on a leaf only. A heap
    // arm that compensated one would compare the key and not the writer.
    constexpr PageId kPlainHeap = server::kFirstUserPageId + 3;
    auto page = store_.CreateAt(kPlainHeap);
    ASSERT_TRUE(page.ok()) << page.status().message();
    auto heap = heap::PageView::CreateEmpty(page.value().bytes(), /*min_key=*/1);
    ASSERT_TRUE(heap.ok());
    ASSERT_TRUE(heap.value().InsertTuple(Payload(kKey, 0xA7), kLoser, kNoUndoPtr).ok());
    page.value().Release();
    const std::uint64_t head =
        InsertOver(Payload(kKey, 0xD1), kDeleter, kNoUndoPtr, kNoUndoPtr, kPlainHeap);

    RecoveryUndo undo(undo_);
    const Status s = undo.RollBack(store_, Losing(head));
    ASSERT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kCorruption) << s.message();
}

}  // namespace
}  // namespace kds::txn
