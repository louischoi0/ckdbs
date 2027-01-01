#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <set>
#include <vector>

#include <atomic>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/sched/clock.hpp"
#include "kds/server/command_dispatcher.hpp"

#include <algorithm>
#include <cstring>

#include "kds/storage/index/index_page.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/heap/heap_chain.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stamp_audit.hpp"
#include "catalog_chain_pages.hpp"
#include "row_records.hpp"
#include "view_text.hpp"
#include "segment_key.hpp"

// INSERT as a *logged* statement (command_dispatcher.hpp's WAL section,
// wal.md sections 1, 5.2, 8-1). Three questions, and nothing else here:
//
//   1. Are the right records on the platter, describing the tuple that was
//      actually written? A record set that does not name the same page,
//      slot and bytes the heap holds is worse than no log at all.
//   2. Is the page ordered behind them - page_lsn stamped, recLSN captured,
//      and the store's gate refusing to write ahead of the log?
//   3. Does the durability class decide *when*, as manager.hpp promises,
//      rather than being ignored once a dispatcher is between the caller
//      and the manager?
//
// The log device is a MemoryLogDevice throughout, so "durable" means
// "survives Crash()" and can be asserted rather than argued about.

namespace kds::server {
namespace {

constexpr std::uint64_t kSegmentSize = 1 << 20;  // 1 MiB: no segment rollover here

class InsertWalTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto page_device = storage::MemoryPageDevice::Create(/*extent_pages=*/64,
                                                             /*initial_pages=*/64);
        ASSERT_TRUE(page_device.ok()) << page_device.status().message();
        device_ = std::move(page_device.value());

        auto log_device = wal::MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(log_device.ok()) << log_device.status().message();
        log_device_ = std::move(log_device.value());

        auto wal = wal::WalManager::Open(log_device_.get(), clock_, /*core_id=*/0);
        ASSERT_TRUE(wal.ok()) << wal.status().message();
        wal_ = std::move(wal.value());

        auto store = storage::DevicePageStore::Open(*device_, ::kds::storage::FrameCapacity{4096}, kFirstUserPageId);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
        store_->SetWalGate(wal_.get());

        auto boot = bootstrap::BootstrapDatabase(*store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
    }

    // A dispatcher wired to the WAL, at the class under test.
    CommandDispatcher Dispatcher(wal::DurabilityClass durability) {
        return CommandDispatcher(boot_->superblock, boot_->catalog, *store_, /*log=*/nullptr,
                                 /*clock=*/nullptr, wal_.get(), durability);
    }

    // The same, with a TransactionManager behind it - which UPDATE needs
    // before it logs anything at all: its records are written under
    // `scope.txn`, so a dispatcher with no manager leaves an UPDATE unlogged
    // (the state command_dispatcher.cpp's HEAP_OVERWRITE comment describes).
    // INSERT does not need one, which is why the fixture's default has none.
    CommandDispatcher TransactionalDispatcher(wal::DurabilityClass durability) {
        trx_ids_.emplace(boot_->superblock);
        undo_log_.emplace(*store_, wal_.get());
        txn_manager_.emplace(*trx_ids_, *undo_log_, *store_, wal_.get());
        return CommandDispatcher(boot_->superblock, boot_->catalog, *store_, /*log=*/nullptr,
                                 /*clock=*/nullptr, wal_.get(), durability, exec::Budget(),
                                 /*recorder=*/nullptr, /*replay_enabled=*/false,
                                 /*access_statistics=*/true, /*cabins=*/nullptr,
                                 &*txn_manager_);
    }

    // Every record the *device* holds, in stream order. Deliberately read
    // back through the device rather than asked of the manager: what the
    // manager believes it appended is not evidence of what a crash leaves.
    // **Read as redo reads it** (GA, `row_records.hpp`): a row record or an
    // undo append logged packed is returned as its row kind with the payload
    // the row kind carries, so every cell below asks what it always asked;
    // `packed`, where given, is how many the device held packed.
    std::vector<wal::DecodedRecord> DeviceRecords(std::vector<std::vector<std::byte>>& storage,
                                                  std::size_t* packed = nullptr) {
        std::vector<wal::DecodedRecord> found;
        for (std::uint64_t seg = 0; seg < log_device_->end_segment(); ++seg) {
            storage.emplace_back(kSegmentSize - wal::kSegmentHeaderSize);
            std::vector<std::byte>& body = storage.back();
            EXPECT_TRUE(log_device_->ReadAt(seg, wal::kSegmentHeaderSize, body).ok());
            wal::RecordReader reader(kds::wal::test_keys::SegmentKey(*log_device_, seg), body,
                                     seg * kSegmentSize + wal::kSegmentHeaderSize);
            while (std::optional<wal::DecodedRecord> record = reader.Next()) {
                if (record->type() == wal::RecordType::kPad) break;
                found.push_back(*record);
            }
        }
        const std::size_t n = wal::test_rows::ReadAsRowKinds(found, storage);
        if (packed != nullptr) *packed = n;
        return found;
    }

    std::vector<wal::RecordType> RecordTypes() {
        std::vector<std::vector<std::byte>> storage;
        std::vector<wal::RecordType> types;
        for (const wal::DecodedRecord& record : DeviceRecords(storage)) {
            types.push_back(record.type());
        }
        return types;
    }

    static std::size_t CountOf(const std::vector<wal::RecordType>& types, wal::RecordType want) {
        std::size_t n = 0;
        for (const wal::RecordType type : types) {
            if (type == want) ++n;
        }
        return n;
    }

    // A split is one record of either kind (FY: packed where a page packs).
    static std::size_t Splits(const std::vector<wal::RecordType>& types) {
        return CountOf(types, wal::RecordType::kBtreeSplit) +
               CountOf(types, wal::RecordType::kPackedBtreeSplit);
    }

    std::uint64_t PageLsnOf(PageId page_id) {
        auto page = store_->Get(page_id);
        EXPECT_TRUE(page.ok()) << page.status().message();
        return storage::GetPageLsn(page.value().bytes());
    }

    sched::ManualClock clock_;
    std::unique_ptr<storage::MemoryPageDevice> device_;
    std::unique_ptr<wal::MemoryLogDevice> log_device_;
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::optional<bootstrap::BootstrapResult> boot_;

    // Only TransactionalDispatcher() fills these, and they are declared after
    // everything they reference so teardown is the reverse of construction.
    std::optional<txn::TrxIdSequence> trx_ids_;
    std::optional<txn::UndoLog> undo_log_;
    std::optional<txn::TransactionManager> txn_manager_;
};

// ---- WAL-AI-001: the core's log word (R2) -----------------------------------

// Stored at an end whose terminal record was appended: to the oldest
// unended transaction's begin record, or with none to that terminal record -
// never moved by a begin.
TEST_F(InsertWalTest, TheLogWordHoldsTheOldestUnendedBeginAndPassesItOnlyAtAnEnd) {
    wal::ResetStampAuditForTest();  // a cell before this one may leave notes on the thread
    trx_ids_.emplace(boot_->superblock);
    undo_log_.emplace(*store_, wal_.get());
    txn_manager_.emplace(*trx_ids_, *undo_log_, *store_, wal_.get());
    std::atomic<wal::Lsn> word{0};
    txn_manager_->SetLogFloor(&word);

    const wal::Lsn a_begin = wal_->appended_lsn();  // `a`'s TXN_BEGIN goes here
    auto a = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(a.ok());
    auto b = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(b.ok());
    EXPECT_EQ(word.load(), 0u) << "a begin stores nothing";

    ASSERT_TRUE(txn_manager_->Commit(*b.value(), wal::DurabilityClass::kRelaxed).ok());
    EXPECT_EQ(word.load(), a_begin) << "a's begin record still holds the word";

    auto c = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(c.ok());
    ASSERT_TRUE(txn_manager_->Abort(*c.value()).ok());
    EXPECT_EQ(word.load(), a_begin) << "an abort beside an older live transaction";

    const wal::Lsn a_commit = wal_->appended_lsn();
    ASSERT_TRUE(txn_manager_->Commit(*a.value(), wal::DurabilityClass::kRelaxed).ok());
    EXPECT_EQ(word.load(), a_commit) << "none unended: its own commit record";

    auto d = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(d.ok());
    EXPECT_EQ(word.load(), a_commit);
    const wal::Lsn d_abort = wal_->appended_lsn();
    ASSERT_TRUE(txn_manager_->Abort(*d.value()).ok());
    EXPECT_EQ(word.load(), d_abort) << "its TXN_ABORT appended, the word passes its begin";
}

// The checkpoint tick's store: a record another core appended, held at this
// core's oldest unended begin record, never down.
TEST_F(InsertWalTest, AnIdleCoresLogWordIsRaisedToANewerRecordAndNoFurtherThanItsOldestBegin) {
    wal::ResetStampAuditForTest();
    trx_ids_.emplace(boot_->superblock);
    undo_log_.emplace(*store_, wal_.get());
    txn_manager_.emplace(*trx_ids_, *undo_log_, *store_, wal_.get());
    txn_manager_->RaiseLogFloor(100);  // no word to store: nothing
    std::atomic<wal::Lsn> word{0};
    txn_manager_->SetLogFloor(&word);

    const wal::Lsn first = wal_->appended_lsn();
    txn_manager_->RaiseLogFloor(first);
    EXPECT_EQ(word.load(), first) << "no unended transaction: the record named";
    txn_manager_->RaiseLogFloor(first - 1);
    EXPECT_EQ(word.load(), first) << "never down";

    const wal::Lsn begin = wal_->appended_lsn();
    auto t = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(t.ok());
    const wal::Lsn later = wal_->appended_lsn();
    ASSERT_LT(begin, later);
    txn_manager_->RaiseLogFloor(later);
    EXPECT_EQ(word.load(), begin) << "its begin record must stay in range";

    const wal::Lsn commit = wal_->appended_lsn();
    ASSERT_TRUE(txn_manager_->Commit(*t.value(), wal::DurabilityClass::kRelaxed).ok());
    EXPECT_EQ(word.load(), commit);
    txn_manager_->RaiseLogFloor(later);
    EXPECT_EQ(word.load(), commit) << "never down";

    // A deferred commit's transaction is unended until its second half.
    const wal::Lsn parked_begin = wal_->appended_lsn();
    auto parked = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(parked.ok());
    auto parked_commit = txn_manager_->CommitDeferred(*parked.value());
    ASSERT_TRUE(parked_commit.ok());
    txn_manager_->RaiseLogFloor(parked_commit.value());
    EXPECT_EQ(word.load(), parked_begin) << "parked, it still holds the word";
    txn_manager_->FinishDeferredCommit(*parked.value());
    EXPECT_EQ(word.load(), parked_commit.value());
}

TEST_F(InsertWalTest, AScanStartsAtTheLogWordWhereTheTerminalRecordFilledItsSegment) {
    // The append point after a record that ends exactly at its segment's end
    // is the next segment's first byte, where no scan can start; the word
    // must not be it, or an anchor that lands on it refuses the next mount.
    wal::ResetStampAuditForTest();
    trx_ids_.emplace(boot_->superblock);
    undo_log_.emplace(*store_, wal_.get());
    txn_manager_.emplace(*trx_ids_, *undo_log_, *store_, wal_.get());
    std::atomic<wal::Lsn> word{0};
    txn_manager_->SetLogFloor(&word);

    auto t = txn_manager_->Begin(txn::IsolationLevel::kReadCommitted);
    ASSERT_TRUE(t.ok());
    const std::uint64_t commit_size = wal::EncodedRecordSize(0);
    // Filler records up to exactly one commit record short of the end.
    for (;;) {
        const std::uint64_t left =
            kSegmentSize - wal_->appended_lsn() % kSegmentSize - commit_size;
        if (left == 0) break;
        const std::uint64_t take = left > 8192 ? 4096 : left;
        std::vector<std::byte> payload(take - wal::EncodedRecordSize(0));
        ASSERT_EQ(wal::EncodedRecordSize(payload.size()), take);
        ASSERT_TRUE(wal_->Append(
            wal::RecordSpec{wal::RecordType::kTxnBegin, wal::kNoTxnId, kInvalidPageId, 0}, payload).ok());
        ASSERT_TRUE(wal_->Flush().ok());
    }
    ASSERT_TRUE(txn_manager_->Commit(*t.value(), wal::DurabilityClass::kStrict).ok());
    ASSERT_EQ(wal_->appended_lsn() % kSegmentSize, 0u) << "the segment is not exactly full";

    std::uint64_t records = 0;
    auto scan = wal::ScanLog(*log_device_, /*core_id=*/0, word.load(),
                             [&](const wal::DecodedRecord& record) {
                                 if (records++ == 0) {
                                     EXPECT_EQ(record.type(), wal::RecordType::kTxnCommit);
                                 }
                                 return Status::OK();
                             });
    ASSERT_TRUE(scan.ok()) << scan.status().message();
    EXPECT_EQ(records, 1u);
}

// ---- 1. The records describe the tuple that was written -----------------

TEST_F(InsertWalTest, InsertEmitsBeginHeapInsertAndCommit) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");

    const std::size_t before = RecordTypes().size();
    EXPECT_EQ(d.Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8), "INSERTED");

    std::vector<wal::RecordType> types = RecordTypes();
    ASSERT_EQ(types.size(), before + 3) << "one insert is BEGIN + BTREE_INSERT + COMMIT";
    EXPECT_EQ(types[before + 0], wal::RecordType::kTxnBegin);
    EXPECT_EQ(types[before + 1], wal::RecordType::kBtreeInsert);
    EXPECT_EQ(types[before + 2], wal::RecordType::kTxnCommit);
}

TEST_F(InsertWalTest, TheLoggedTupleIsByteIdenticalToTheOneInThePage) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (4242)").response.substr(0, 8), "INSERTED");

    std::vector<std::vector<std::byte>> storage;
    std::size_t packed = 0;
    std::vector<wal::DecodedRecord> records = DeviceRecords(storage, &packed);
    // GA: the row went to the device packed, and what is compared below is
    // the tuple its record rebuilds.
    EXPECT_GT(packed, 0u) << "no row record of this log was packed";

    const wal::DecodedRecord* insert = nullptr;
    for (const wal::DecodedRecord& record : records) {
        if (record.type() == wal::RecordType::kBtreeInsert) insert = &record;
    }
    ASSERT_NE(insert, nullptr);
    EXPECT_LT(insert->header.total_len,
              wal::EncodedRecordSize(insert->payload.size()))
        << "the insert's record is not shorter than its row kind's";

    auto decoded = wal::DecodeHeapWrite(insert->payload);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();

    // The record's page/slot must resolve to the same bytes in the heap.
    auto page = store_->Get(insert->header.page_id);
    ASSERT_TRUE(page.ok()) << page.status().message();
    heap::PageView view(page.value().bytes());
    auto tuple = view.ReadTuple(decoded.value().fields.slot);
    ASSERT_TRUE(tuple.ok()) << tuple.status().message();

    ASSERT_EQ(decoded.value().tuple.size(), tuple.value().payload.size());
    EXPECT_EQ(std::memcmp(decoded.value().tuple.data(), tuple.value().payload.data(),
                          tuple.value().payload.size()),
              0);
    // An insert supersedes no version, so its undo chain ends at itself.
    EXPECT_EQ(decoded.value().fields.undo_ptr, 0u);
}

TEST_F(InsertWalTest, NoWalManagerMeansNoRecordsAndTheInsertStillWorks) {
    // The unlogged shape, which the socket-free tests still use.
    CommandDispatcher d(boot_->superblock, boot_->catalog, *store_);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");

    const std::size_t before = RecordTypes().size();
    EXPECT_EQ(d.Dispatch("INSERT INTO t VALUES (1)").response.substr(0, 8), "INSERTED");
    EXPECT_EQ(RecordTypes().size(), before);
}

// ---- A leaf division logs every page it touched --------------------------

// A row wide enough that a page fills in a countable number of inserts.
//
// Under the fixed-length rule (invariant 13) a row's width comes from its
// *schema*, never from the values in it: every varchar occupies one tagged
// cell of kds.inline_cell_width bytes whatever it holds. So a wide row is a
// row with many columns. 20 cells of the default 64 bytes plus the Keystone
// word is a 1288-byte row, so roughly six fit a page.
constexpr int kWideColumns = 20;

TEST_F(InsertWalTest, ALeafDivisionLogsOneSplitRecordCarryingBothLeavesAndNoInsert) {
    // **Restored at BD-S3** (`instructions/v3.0.0/workorder-bd-sorted-leaf-
    // named-keys.md`) from `ALeafDivisionLogsBothPagesAsImagesAndNoPageInit`,
    // which BB-S3 withdrew when a key below the mark was refused. A named key
    // that sorts inside a full leaf divides it, which moves versions onto a
    // page no other record describes - so the divide is logged as one
    // BTREE_SPLIT carrying both leaves (and the parent) whole, with the row
    // in it, and no PAGE_INIT, FULL_PAGE_IMAGE or BTREE_INSERT beside it
    // (BD-R12). A PAGE_INIT would replay the new leaf empty and lose every
    // version the division moved.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    std::string sql = "CREATE TABLE t (id int64";
    for (int i = 0; i < kWideColumns; ++i) sql += ", v" + std::to_string(i) + " varchar";
    ASSERT_EQ(d.Dispatch(sql + ") BTREE").response.substr(0, 7), "CREATED");

    auto insert = [&](int id) {
        std::string s = "INSERT INTO t VALUES (" + std::to_string(id);
        for (int i = 0; i < kWideColumns; ++i) s += ", 'x'";
        return d.Dispatch(s + ")").response;
    };

    // Ascending with gaps until the tree grows, so the first leaf is known
    // full and has a right sibling: a key inside it divides at the median.
    int last = 0;
    for (int k = 1; k <= 60; ++k) {
        const std::string reply = insert(k * 10);
        ASSERT_EQ(reply.substr(0, 8), "INSERTED") << reply;
        last = k * 10;
        if (Splits(RecordTypes()) > 0) break;
    }
    ASSERT_GT(last, 0);

    // Deltas, not totals: only this statement's records are the subject.
    ASSERT_TRUE(wal_->Flush().ok());
    const std::vector<wal::RecordType> before = RecordTypes();
    const std::string divided = insert(15);
    ASSERT_EQ(divided.substr(0, 8), "INSERTED") << divided;
    ASSERT_TRUE(wal_->Flush().ok());
    const std::vector<wal::RecordType> after = RecordTypes();

    const auto delta = [&](wal::RecordType type) {
        return CountOf(after, type) - CountOf(before, type);
    };
    EXPECT_EQ(Splits(after) - Splits(before), 1u) << "a divide is one record";
    EXPECT_EQ(delta(wal::RecordType::kPageInit), 0u)
        << "a divided leaf's contents are not describable by a PAGE_INIT plus one insert";
    EXPECT_EQ(delta(wal::RecordType::kFullPageImage), 0u) << "the images ride the split";
    EXPECT_EQ(delta(wal::RecordType::kBtreeInsert), 0u) << "the split carries the row";

    // The record names both leaves: the one the descent landed on and the
    // new one, each a whole image.
    std::vector<std::vector<std::byte>> storage;
    const std::vector<wal::DecodedRecord> records = DeviceRecords(storage);
    const wal::DecodedRecord* split = nullptr;
    for (const wal::DecodedRecord& record : records) {
        if (wal::IsBtreeSplitRecord(record.type())) split = &record;
    }
    ASSERT_NE(split, nullptr);
    // FY: a leaf of small rows packs, so the split is kind 37.
    EXPECT_EQ(split->type(), wal::RecordType::kPackedBtreeSplit);
    std::vector<std::byte> unpacked;
    auto images = wal::DecodeSplitPages(split->type(), split->payload, unpacked);
    ASSERT_TRUE(images.ok()) << images.status().message();
    EXPECT_GE(images.value().size(), 2u) << "both halves of a division have to be logged whole";
}

// ---- A spilled value is logged, and logged first -------------------------

TEST_F(InsertWalTest, ASpilledValueIsLoggedBeforeTheTupleThatPointsAtIt) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");

    // Long enough to spill: the cell holds a pointer, the bytes go to the
    // var-heap (docs/rules/rule-fixed-length-tuple.md section 5).
    const std::string spilled(500, 's');
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('" + spilled + "')").response.substr(0, 8),
              "INSERTED");

    std::vector<wal::RecordType> types = RecordTypes();
    auto index_of = [&](wal::RecordType type) -> std::size_t {
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (types[i] == type) return i;
        }
        return types.size();
    };

    const std::size_t vh = index_of(wal::RecordType::kVarHeapAppend);
    const std::size_t insert = index_of(wal::RecordType::kBtreeInsert);
    ASSERT_LT(vh, types.size()) << "the value spilled but no VARHEAP_APPEND was logged";
    ASSERT_LT(insert, types.size());

    // The ordering *is* the recovery story: a replay must never reach a
    // cell whose pointer resolves to nothing. The reverse - a value with no
    // tuple - is an unreferenced value purge collects, which is why this
    // direction is the one that is asserted.
    EXPECT_LT(vh, insert) << "VARHEAP_APPEND must precede the HEAP_INSERT pointing at it";
}

TEST_F(InsertWalTest, ASpilledValuesUndoRecordPrecedesItsAppend) {
    // **The other ordering, and the one VC-B3 added.** An UNDO_WRITE must
    // precede the VARHEAP_APPEND it can undo, so redo alone can never
    // resurrect an append the undo phase has no record to release - RV3's
    // rule for catalog writes, reached from the same direction.
    //
    // Needs the transactional dispatcher: the undo record is written under
    // `scope.txn`, and a dispatcher with no manager has no transaction to
    // chain it to (which is the pre-existing unowned path, stated in
    // workplan-varchar-char.md, not a case this asserts).
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");

    // **Scoped to the INSERT's own records**, the way this file's first
    // test scopes its count. CREATE TABLE runs under a transaction of its
    // own and writes four UNDO_WRITEs, so a search from the log's start
    // satisfies the ordering below with a record the INSERT never wrote -
    // which it did, and the assertion held with `NoteSpills` deleted.
    const std::size_t before = RecordTypes().size();
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('" + std::string(500, 'u') + "')")
                  .response.substr(0, 8),
              "INSERTED");

    std::vector<wal::RecordType> types = RecordTypes();
    auto index_of = [&](wal::RecordType type) -> std::size_t {
        for (std::size_t i = before; i < types.size(); ++i) {
            if (types[i] == type) return i;
        }
        return types.size();
    };

    const std::size_t undo = index_of(wal::RecordType::kUndoWrite);
    const std::size_t vh = index_of(wal::RecordType::kVarHeapAppend);
    ASSERT_LT(undo, types.size()) << "the spill wrote no undo record";
    ASSERT_LT(vh, types.size()) << "the value spilled but no VARHEAP_APPEND was logged";
    EXPECT_LT(undo, vh) << "UNDO_WRITE must precede the VARHEAP_APPEND it can release";

    // **Two**, and the count is what makes the ordering above a statement
    // about the *spill's* record: the insert writes one of its own (RV10),
    // so with a single UNDO_WRITE here the ordering would be that one's and
    // would still hold with nothing noting the spill.
    const std::vector<wal::RecordType> tail(
        types.begin() + static_cast<std::ptrdiff_t>(before), types.end());
    EXPECT_EQ(CountOf(tail, wal::RecordType::kUndoWrite), 2u)
        << "one undo record for the spill and one for the insert";
}

TEST_F(InsertWalTest, AnUpdatesSpillIsNotedAndItsUndoRecordPrecedesItsAppend) {
    // The UPDATE side of the same ordering, and the path phase B changed
    // more: its spill collector used to be gated on `wal_ != nullptr`
    // alone, so an unlogged dispatcher noted nothing and a rolled-back
    // UPDATE leaked every value it spilled.
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('short')").response.substr(0, 8), "INSERTED");

    const std::size_t before = RecordTypes().size();
    ASSERT_EQ(d.Dispatch("UPDATE t SET s = '" + std::string(500, 'w') + "' WHERE id = 1")
                  .response.substr(0, 7),
              "UPDATED");

    std::vector<wal::RecordType> types = RecordTypes();
    const std::vector<wal::RecordType> tail(
        types.begin() + static_cast<std::ptrdiff_t>(before), types.end());
    auto index_in_tail = [&](wal::RecordType type) -> std::size_t {
        for (std::size_t i = 0; i < tail.size(); ++i) {
            if (tail[i] == type) return i;
        }
        return tail.size();
    };

    // Two undo records: the before-image, carried by the update's one
    // record (UPDATE_ROW, WAL-AE-001) after the spill, and the spill's own
    // UNDO_WRITE. Without the spill's the ordering below would have nothing
    // to be about.
    EXPECT_EQ(CountOf(tail, wal::RecordType::kUndoWrite), 1u)
        << "one undo record for the spill";
    EXPECT_EQ(CountOf(tail, wal::RecordType::kUpdateRow), 1u)
        << "one record for the before-image and the row";
    EXPECT_LT(index_in_tail(wal::RecordType::kVarHeapAppend),
              index_in_tail(wal::RecordType::kUpdateRow));
    ASSERT_LT(index_in_tail(wal::RecordType::kVarHeapAppend), tail.size())
        << "the value spilled but no VARHEAP_APPEND was logged";
    EXPECT_LT(index_in_tail(wal::RecordType::kUndoWrite),
              index_in_tail(wal::RecordType::kVarHeapAppend));
}

TEST_F(InsertWalTest, GrowingTheVarHeapChainLogsTheNewPageAndTheLinkThatReachesIt) {
    // The hole recovery walked into. `varheap::ChainAppend` grows a chain
    // through the store's plain allocation path, and a VARHEAP_APPEND says
    // nothing about a page being new - so a crash that lost the new page's
    // write-back left a durable append naming a page no record creates, and
    // redo refused the mount:
    //
    //   VARHEAP_APPEND at lsn 700128 names page 172, which the store does not
    //   hold and no PAGE_INIT or full page image in the replay range creates
    //
    // Reproduced before the fix at `ckdbs-sim --seed 7 --ops 3000 --mode
    // crash --iterations 3`; asserted here as records rather than as a seed.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");

    // Fill the root page and then some: each value is a fifth of a page, so
    // the chain must grow inside this loop.
    const std::string spilled(1600, 'g');
    for (int i = 0; i < 12; ++i) {
        ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('" + spilled + "')").response.substr(0, 8),
                  "INSERTED");
    }

    std::vector<std::vector<std::byte>> storage;
    std::vector<wal::DecodedRecord> records = DeviceRecords(storage);

    // A PAGE_INIT whose payload says kVarHeap - the record that was missing.
    // `wal::ApplyPageInit` formats that class already, so what was absent was
    // the record and never the applier.
    std::size_t varheap_inits = 0;
    for (const wal::DecodedRecord& record : records) {
        if (record.type() != wal::RecordType::kPageInit) continue;
        auto fields = wal::DecodePageInit(record.payload);
        ASSERT_TRUE(fields.ok()) << fields.status().message();
        if (static_cast<PageType>(fields.value().page_type) == PageType::kVarHeap) {
            ++varheap_inits;
        }
    }
    EXPECT_GT(varheap_inits, 0u) << "the chain grew and no var-heap PAGE_INIT was logged";

    // And the link edit that makes the new page reachable, as a full page
    // image of the *old* tail - no record type describes a next-page link, so
    // this is the same answer the heap path gives. Without it a replay leaves
    // a value page that exists and no chain walk reaches.
    //
    // Found by walking the chain: every page but the last is a tail whose link
    // was edited, so each must carry an image.
    auto oid = boot_->catalog.FindTableOidByName(::kds::catalog::kNamespacePublic, "t");
    ASSERT_TRUE(oid.ok()) << oid.status().message();
    auto access = boot_->catalog.InitTableAccess(oid.value());
    ASSERT_TRUE(access.ok()) << access.status().message();
    PageId page_id = access.value()->varheap_page_id;
    ASSERT_NE(page_id, kInvalidPageId);

    std::vector<PageId> imaged;
    for (const wal::DecodedRecord& record : records) {
        if (record.type() == wal::RecordType::kFullPageImage) imaged.push_back(record.header.page_id);
    }

    std::size_t links = 0;
    while (true) {
        auto page = store_->GetForRead(page_id);
        ASSERT_TRUE(page.ok()) << page.status().message();
        const PageId next = varheap::PageNextPageId(page.value().bytes());
        if (next == kInvalidPageId) break;
        ++links;
        EXPECT_NE(std::find(imaged.begin(), imaged.end(), page_id), imaged.end())
            << "page " << page_id << " links to " << next << " and no image describes that link";
        page_id = next;
    }
    EXPECT_GT(links, 0u) << "the chain never grew; the test proves nothing";
}

TEST_F(InsertWalTest, AnUpdateThatSpillsLogsTheValueItSpilled) {
    // The third hole, and the quietest: the UPDATE path built its VarHeapSink
    // with no collector, so a value an UPDATE spilled was written into a
    // var-heap page and **never logged at all**. Recovery then restored a
    // tuple whose cell pointed at bytes no record described.
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('short')").response.substr(0, 8), "INSERTED");
    // The insert stayed inline, so every var-heap record after this point
    // belongs to the UPDATE - which is what makes the count below an
    // assertion about the UPDATE path rather than about both.
    ASSERT_EQ(CountOf(RecordTypes(), wal::RecordType::kVarHeapAppend), 0u);

    const std::string spilled(900, 'u');
    ASSERT_EQ(d.Dispatch("UPDATE t SET s = '" + spilled + "' WHERE id = 1").response.substr(0, 7),
              "UPDATED");

    std::vector<wal::RecordType> types = RecordTypes();
    const std::size_t vh = CountOf(types, wal::RecordType::kVarHeapAppend);
    EXPECT_EQ(vh, 1u) << "the UPDATE spilled and logged no VARHEAP_APPEND";

    // Same ordering rule the INSERT path obeys: the value precedes the tuple
    // record whose cell points at it.
    auto index_of = [&](wal::RecordType type) -> std::size_t {
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (types[i] == type) return i;
        }
        return types.size();
    };
    const std::size_t append = index_of(wal::RecordType::kVarHeapAppend);
    const std::size_t overwrite = index_of(wal::RecordType::kUpdateRow);
    ASSERT_LT(append, types.size());
    ASSERT_LT(overwrite, types.size());
    EXPECT_LT(append, overwrite) << "VARHEAP_APPEND must precede the UPDATE_ROW";
}

TEST_F(InsertWalTest, AnInlineValueLogsNoVarHeapRecord) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('short')").response.substr(0, 8), "INSERTED");

    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kVarHeapAppend), 0u);
}

TEST_F(InsertWalTest, TheLoggedVarHeapValueIsByteIdenticalToTheStoredOne) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, s varchar)").response.substr(0, 7), "CREATED");

    const std::string spilled(700, 'w');
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('" + spilled + "')").response.substr(0, 8),
              "INSERTED");

    std::vector<std::vector<std::byte>> storage;
    const wal::DecodedRecord* found = nullptr;
    std::vector<wal::DecodedRecord> records = DeviceRecords(storage);
    for (const wal::DecodedRecord& record : records) {
        if (record.type() == wal::RecordType::kVarHeapAppend) found = &record;
    }
    ASSERT_NE(found, nullptr);

    auto decoded = wal::DecodeVarHeapAppend(found->payload);
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    ASSERT_EQ(decoded.value().value.size(), spilled.size());

    // A record set that does not carry the same bytes the page holds is
    // worse than no log at all.
    auto page = store_->Get(found->header.page_id);
    ASSERT_TRUE(page.ok()) << page.status().message();
    auto stored = varheap::PageRead(page.value().bytes(), decoded.value().fields.slot);
    ASSERT_TRUE(stored.ok()) << stored.status().message();
    EXPECT_TRUE(std::equal(stored.value().begin(), stored.value().end(),
                           decoded.value().value.begin()));
}

// ---- 2. The page is ordered behind the records --------------------------

TEST_F(InsertWalTest, TheInsertedPageCarriesTheHeapInsertsLsn) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (9)").response.substr(0, 8), "INSERTED");

    std::vector<std::vector<std::byte>> storage;
    std::vector<wal::DecodedRecord> records = DeviceRecords(storage);
    const wal::DecodedRecord* insert = nullptr;
    for (const wal::DecodedRecord& record : records) {
        if (record.type() == wal::RecordType::kBtreeInsert) insert = &record;
    }
    ASSERT_NE(insert, nullptr);

    EXPECT_EQ(PageLsnOf(insert->header.page_id), insert->header.lsn)
        << "the page must name the record that last described it";
}

TEST_F(InsertWalTest, TheDirtyTableReportsTheFirstRecordToDirtyAPageNotTheLast) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_TRUE(store_->Sync().ok());  // everything clean, so recLSNs start empty

    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (1)").response.substr(0, 8), "INSERTED");
    const std::uint64_t after_first = wal_->appended_lsn();
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (2)").response.substr(0, 8), "INSERTED");

    // The heap page took two inserts. recLSN is the *oldest* record redo
    // must replay to make it whole, so it must sit before the second one.
    bool checked = false;
    for (const auto& [page_id, rec_lsn] : store_->DirtyPagesWithRecLsn()) {
        if (rec_lsn == 0) continue;  // catalog pages: dirtied outside the log
        EXPECT_LT(rec_lsn, after_first)
            << "page " << page_id << " adopted a later record as its recLSN";
        EXPECT_LT(rec_lsn, PageLsnOf(page_id)) << "recLSN must trail page_lsn after two writes";
        checked = true;
    }
    EXPECT_TRUE(checked) << "no logged page was dirty";
}

TEST_F(InsertWalTest, FlushingAPageSyncsTheLogThatDescribesItFirst) {
    // Relaxed: nothing syncs at commit, so the log is behind on purpose
    // and the flush is the only thing that can catch it up.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_TRUE(wal_->SyncAll().ok());

    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (5)").response.substr(0, 8), "INSERTED");
    const std::uint64_t syncs_before = wal_->stats().syncs;
    ASSERT_LT(wal_->durable_lsn(), wal_->appended_lsn()) << "relaxed left the log behind";

    ASSERT_TRUE(store_->Flush().ok());

    EXPECT_GT(wal_->stats().syncs, syncs_before)
        << "the gate must sync the log before the page goes out";
    EXPECT_GE(wal_->durable_lsn(), wal_->appended_lsn());
}

TEST_F(InsertWalTest, AFlushIsRefusedWhenTheLogCannotBeMadeDurable) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (5)").response.substr(0, 8), "INSERTED");

    log_device_->FailNextSync(Status::IoError("device is on fire"));

    Status flushed = store_->Flush();
    EXPECT_FALSE(flushed.ok()) << "a page must not be written when its log cannot be";
    EXPECT_EQ(flushed.code(), StatusCode::kIoError);
}

TEST_F(InsertWalTest, AStoreWithNoGateFlushesExactlyAsItAlwaysDid) {
    store_->SetWalGate(nullptr);
    CommandDispatcher d(boot_->superblock, boot_->catalog, *store_);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (5)").response.substr(0, 8), "INSERTED");

    const std::uint64_t syncs_before = wal_->stats().syncs;
    EXPECT_TRUE(store_->Flush().ok());
    EXPECT_EQ(wal_->stats().syncs, syncs_before);
}

// ---- 3. The durability class decides when -------------------------------

TEST_F(InsertWalTest, StrictInsertIsDurableBeforeTheReplyIsProduced) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (11)").response.substr(0, 8), "INSERTED");

    log_device_->Crash();  // revert to the last Sync()
    std::vector<wal::RecordType> types = RecordTypes();
    EXPECT_EQ(CountOf(types, wal::RecordType::kBtreeInsert), 1u)
        << "a strict insert that survived the reply must survive the crash";
    EXPECT_EQ(CountOf(types, wal::RecordType::kTxnCommit), 1u);
}

TEST_F(InsertWalTest, GroupInsertIsAlsoDurableOnReturnBecauseTheDispatcherWaits) {
    // Same durability point as strict (manager.hpp); only the batching
    // differs, and with one caller there is no batch to form.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kGroup);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (12)").response.substr(0, 8), "INSERTED");

    log_device_->Crash();
    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kTxnCommit), 1u);
    EXPECT_FALSE(wal_->HasPendingGroupCommits());
}

TEST_F(InsertWalTest, RelaxedInsertReturnsWithoutSyncingAndIsLostToACrash) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    const std::uint64_t syncs_before = wal_->stats().syncs;

    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (13)").response.substr(0, 8), "INSERTED");
    EXPECT_EQ(wal_->stats().syncs, syncs_before) << "relaxed must not wait on the device";

    log_device_->Crash();
    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kBtreeInsert), 0u)
        << "that is the loss window relaxed buys its latency with";
}

TEST_F(InsertWalTest, RelaxedBecomesDurableOnTheDrainInterval) {
    wal::WalManagerConfig config;
    config.relaxed_flush_interval_ns = 1'000'000;  // 1 ms
    auto wal = wal::WalManager::Open(log_device_.get(), clock_, /*core_id=*/0, config);
    ASSERT_TRUE(wal.ok()) << wal.status().message();
    wal_ = std::move(wal.value());
    store_->SetWalGate(wal_.get());

    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (14)").response.substr(0, 8), "INSERTED");

    ASSERT_TRUE(wal_->DrainOnce().ok());  // interval not elapsed: still nothing
    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kBtreeInsert), 0u);

    clock_.Advance(2'000'000);
    ASSERT_TRUE(wal_->DrainOnce().ok());
    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kBtreeInsert), 1u);
}

TEST_F(InsertWalTest, ClientSyncMakesARelaxedInsertDurableWithoutWaitingForTheInterval) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (15)").response.substr(0, 8), "INSERTED");

    EXPECT_EQ(d.Dispatch("SYNC").response, "OK synced");

    log_device_->Crash();
    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kBtreeInsert), 1u);
}

// ---- The config spelling ------------------------------------------------

TEST(DurabilityClassNames, ParseAcceptsBothSpellingsAndRejectsTheRest) {
    EXPECT_EQ(wal::ParseDurabilityClass("strict").value(), wal::DurabilityClass::kStrict);
    EXPECT_EQ(wal::ParseDurabilityClass("D1").value(), wal::DurabilityClass::kStrict);
    EXPECT_EQ(wal::ParseDurabilityClass("Group").value(), wal::DurabilityClass::kGroup);
    EXPECT_EQ(wal::ParseDurabilityClass("d2").value(), wal::DurabilityClass::kGroup);
    EXPECT_EQ(wal::ParseDurabilityClass("RELAXED").value(), wal::DurabilityClass::kRelaxed);
    EXPECT_EQ(wal::ParseDurabilityClass("d3").value(), wal::DurabilityClass::kRelaxed);

    auto bad = wal::ParseDurabilityClass("eventually");
    EXPECT_FALSE(bad.ok());
    EXPECT_EQ(bad.status().code(), StatusCode::kInvalidArgument);
}

TEST(DurabilityClassNames, EveryClassRoundTripsThroughItsName) {
    for (const wal::DurabilityClass c : {wal::DurabilityClass::kStrict,
                                         wal::DurabilityClass::kGroup,
                                         wal::DurabilityClass::kRelaxed}) {
        EXPECT_EQ(wal::ParseDurabilityClass(wal::DurabilityClassName(c)).value(), c);
    }
}


// ---- INDEX_INSERT (docs/spec/index.md §12.1, workplan IX08) --------------

TEST_F(InsertWalTest, AnIndexEntryIsLoggedBeforeTheRowItPointsAt) {
    // The direction is forced, not stylistic: if the index record is durable
    // and the row's is not, redo produces a dangling entry that verification
    // drops on sight. The reverse produces a row no probe can find.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, owner int64) BTREE").response.substr(0, 3),
              "CRE");
    ASSERT_NE(d.Dispatch("CREATE INDEX ix ON t (owner)").response.find("CREATED"),
              std::string::npos);
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (42)").response.substr(0, 3), "INS");

    const std::vector<wal::RecordType> types = RecordTypes();
    ASSERT_EQ(CountOf(types, wal::RecordType::kIndexInsert), 1u);
    ASSERT_EQ(CountOf(types, wal::RecordType::kBtreeInsert), 1u);

    const auto index_at = std::find(types.begin(), types.end(), wal::RecordType::kIndexInsert);
    const auto heap_at = std::find(types.begin(), types.end(), wal::RecordType::kBtreeInsert);
    EXPECT_LT(index_at - types.begin(), heap_at - types.begin())
        << "INDEX_INSERT must precede the HEAP_INSERT it points at";
}

TEST_F(InsertWalTest, AnIndexEntrysRecordCarriesTheBytesThatLandedOnThePage) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, owner int64) BTREE").response.substr(0, 3),
              "CRE");
    ASSERT_NE(d.Dispatch("CREATE INDEX ix ON t (owner)").response.find("CREATED"),
              std::string::npos);
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (42)").response.substr(0, 3), "INS");

    std::vector<std::vector<std::byte>> storage;
    for (const wal::DecodedRecord& record : DeviceRecords(storage)) {
        if (record.type() != wal::RecordType::kIndexInsert) continue;

        auto decoded = wal::DecodeIndexInsert(record.payload);
        ASSERT_TRUE(decoded.ok()) << decoded.status().message();

        // The record names the leaf, and the leaf's own header carries the
        // widths - so what is logged can be checked against what is stored
        // with nothing else in hand.
        auto page = store_->Get(record.header.page_id);
        ASSERT_TRUE(page.ok());
        index::IndexLeafView leaf(page.value().bytes());
        auto stored = leaf.Entry(decoded.value().fields.slot);
        ASSERT_TRUE(stored.ok()) << stored.status().message();
        ASSERT_EQ(stored.value().size(), decoded.value().entry.size());
        EXPECT_EQ(std::memcmp(stored.value().data(), decoded.value().entry.data(),
                              stored.value().size()),
                  0);
        return;
    }
    FAIL() << "no INDEX_INSERT record was written";
}

TEST_F(InsertWalTest, ARelationWithNoIndexLogsNoIndexRecords) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, owner int64) BTREE").response.substr(0, 3),
              "CRE");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (42)").response.substr(0, 3), "INS");
    EXPECT_EQ(CountOf(RecordTypes(), wal::RecordType::kIndexInsert), 0u);
}

TEST_F(InsertWalTest, AnIndexSplitTakesOneBtreeSplitAndNoIndexInsert) {
    // The images are taken after the entry is in, so emitting an
    // INDEX_INSERT as well would apply it twice. One rule, and this is what
    // pins it: the count of INDEX_INSERT records is the count of appends
    // that split nothing.
    //
    // Relaxed durability with one flush at the end rather than kStrict: the
    // records only have to reach the device once, and syncing per row turned
    // this into an 18-second test.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, owner varchar) BTREE").response.substr(0, 3),
              "CRE");
    ASSERT_NE(d.Dispatch("CREATE INDEX ix ON t (owner)").response.find("CREATED"),
              std::string::npos);

    // A varchar key spends kIndexStringKeyBytes + 1 on the key and 8 on the
    // tuple key, so a leaf holds 8144 / 41 = 198 entries - enough inserts here to
    // divide one without paying for thousands of rows.
    constexpr int kRows = 400;
    for (int i = 0; i < kRows; ++i) {
        ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES ('v" + std::to_string((i * 7919) % kRows) +
                             "')")
                      .response.substr(0, 3),
                  "INS")
            << i;
    }
    ASSERT_TRUE(wal_->Flush().ok());

    const std::vector<wal::RecordType> types = RecordTypes();
    // Fewer INDEX_INSERTs than rows, because the appends that split took a
    // BTREE_SPLIT instead - the clustered tree's record, one per split.
    const std::size_t index_inserts = CountOf(types, wal::RecordType::kIndexInsert);
    ASSERT_LT(index_inserts, static_cast<std::size_t>(kRows));
    // So every row is one clustered record - a BTREE_INSERT, or the
    // BTREE_SPLIT that carries it (BD-R12) - and every index append that
    // logged no INDEX_INSERT is one BTREE_SPLIT more.
    EXPECT_EQ(CountOf(types, wal::RecordType::kBtreeInsert) + Splits(types),
              static_cast<std::size_t>(kRows) + (kRows - index_inserts));
    // This dispatcher has no transaction manager, so its index writes are
    // collected for LogInsert, and a root they grew is published as it grows
    // (`IndexWriteLogFor`): every value is still found through the index.
    for (int v = 0; v < kRows; ++v) {
        const std::string reply =
            d.Dispatch("SELECT owner FROM t WHERE owner = 'v" + std::to_string(v) + "'").response;
        EXPECT_NE(reply.find("v" + std::to_string(v)), std::string::npos) << v << ": " << reply;
    }
}

// ---- 4. A rollback logs its catalog compensation ------------------------

// A transactional DDL registers its catalog rows on the trail so `ROLLBACK`
// can undo them (DT3a/DT5). The forward writes are logged since RV3, so the
// compensation is too (BR, `TransactionManager::Compensate`): until BR it was
// not, on the premise these two cells pinned - that catalog writes had no
// records - and a crash replayed a rolled-back drop with nothing to put it
// back (`BackupRestoreTest.ARolledBackDropSurvivesAReplayOverPagesFromBeforeIt`).
// What stays true of the premise's worry: a compensation never names a
// catalog page no earlier record named, so redo never applies one to a page
// image that never saw the write it undoes. Wired as `Expeditor` wires it -
// the catalog logs.
//
// A catalog page is told from a user page by the chains, not by its id: a
// chain's growth comes from the general supply (`catalog_chain_pages.hpp`),
// so an id test would pass while covering none of a grown chain's pages.
void ExpectCompensationsFollowForwardWrites(storage::PageStore& store,
                                            const std::vector<wal::DecodedRecord>& records,
                                            wal::Lsn rollback_from, bool overwrite_undone) {
    auto catalog_pages = testing_catalog::EveryCatalogPage(store);
    ASSERT_TRUE(catalog_pages.ok()) << catalog_pages.status().message();
    std::set<PageId> named;
    std::size_t compensations = 0, overwrites_in_rollback = 0;
    for (const wal::DecodedRecord& record : records) {
        const PageId page_id = record.header.page_id;
        if (catalog_pages.value().count(page_id) == 0) continue;
        const wal::RecordType type = record.type();
        if (type == wal::RecordType::kSlotRetire || type == wal::RecordType::kHeapDeleteUnmark) {
            ++compensations;
            EXPECT_TRUE(named.count(page_id) != 0)
                << wal::RecordTypeName(type) << " names catalog page " << page_id
                << " before any forward record does";
        }
        // The retype's undo: an overwrite logged once the rollback began.
        if (type == wal::RecordType::kHeapOverwrite && record.header.lsn >= rollback_from) {
            ++overwrites_in_rollback;
        }
        named.insert(page_id);
    }
    EXPECT_GT(compensations, 0u) << "the rollback logged no catalog compensation";
    if (overwrite_undone) EXPECT_GT(overwrites_in_rollback, 0u) << "the retype's undo is unlogged";
}

TEST_F(InsertWalTest, ARolledBackDdlLogsItsCatalogCompensation) {
    boot_->catalog.SetWal(wal_.get());
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("BEGIN").response.substr(0, 5), "BEGIN");
    ASSERT_EQ(d.Dispatch("CREATE TABLE gone (id int64, v int32)").response.substr(0, 7),
              "CREATED");
    ASSERT_TRUE(wal_->Flush().ok());
    const wal::Lsn rollback_from = wal_->flushed_lsn();
    ASSERT_EQ(d.Dispatch("ROLLBACK").response.substr(0, 8), "ROLLBACK");
    ASSERT_TRUE(wal_->Flush().ok());
    std::vector<std::vector<std::byte>> storage;
    ExpectCompensationsFollowForwardWrites(*store_, DeviceRecords(storage), rollback_from,
                                           /*overwrite_undone=*/false);
}

// The same for a drop, whose compensation is a delete-unmark plus the
// tombstone's overwrite back (DT5): the retype is one overwrite, its undo
// another.
TEST_F(InsertWalTest, ARolledBackDropLogsItsCatalogCompensation) {
    boot_->catalog.SetWal(wal_.get());
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kStrict);
    ASSERT_EQ(d.Dispatch("CREATE TABLE doomed (id int64, v int32)").response.substr(0, 7),
              "CREATED");
    ASSERT_EQ(d.Dispatch("BEGIN").response.substr(0, 5), "BEGIN");
    ASSERT_EQ(d.Dispatch("DROP TABLE doomed").response.rfind("ERR", 0), std::string::npos);
    ASSERT_TRUE(wal_->Flush().ok());
    const wal::Lsn rollback_from = wal_->flushed_lsn();
    ASSERT_EQ(d.Dispatch("ROLLBACK").response.substr(0, 8), "ROLLBACK");
    ASSERT_TRUE(wal_->Flush().ok());
    std::vector<std::vector<std::byte>> storage;
    ExpectCompensationsFollowForwardWrites(*store_, DeviceRecords(storage), rollback_from,
                                           /*overwrite_undone=*/true);
}

// ---- 5. A catalog chain's growth page is logged with its owner ----------

TEST_F(InsertWalTest, ACatalogGrowthPageIsLoggedWithItsRelationsOwner) {
    // The page a catalog chain grows onto carries its relation's oid
    // (page.md §2a), and redo rebuilds a page from its PAGE_INIT alone: a
    // record naming another owner than the page would replay a page the
    // run never wrote, and the `sys.access_stats` discard, which tells its
    // pages by their owner, would read the replayed one as a stranger's.
    boot_->catalog.SetWal(wal_.get());
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kStrict);
    std::string columns = "id int64";
    for (int c = 1; c < 20; ++c) columns += ", c" + std::to_string(c) + " int64";
    auto grown = [&] {
        auto root = store_->GetForRead(catalog::kCatalogPageColumns);
        EXPECT_TRUE(root.ok());
        return root.ok() ? heap::PageView(root.value().bytes()).next_page_id() : kInvalidPageId;
    };
    for (int i = 0; i < 12 && grown() == kInvalidPageId; ++i) {
        ASSERT_EQ(d.Dispatch("CREATE TABLE w" + std::to_string(i) + " (" + columns + ")")
                      .response.substr(0, 7),
                  "CREATED");
    }
    const PageId grown_page = grown();
    ASSERT_NE(grown_page, kInvalidPageId) << "sys.columns never grew; the cell tests nothing";
    ASSERT_TRUE(wal_->Flush().ok());

    std::vector<std::vector<std::byte>> segments;
    std::size_t inits = 0;
    for (const wal::DecodedRecord& record : DeviceRecords(segments)) {
        if (record.type() != wal::RecordType::kPageInit || record.header.page_id != grown_page) {
            continue;
        }
        ++inits;
        auto init = wal::DecodePageInit(record.payload);
        ASSERT_TRUE(init.ok()) << init.status().message();
        EXPECT_EQ(init.value().page_type, static_cast<std::uint8_t>(PageType::kHeap));
        EXPECT_EQ(init.value().owner_oid, catalog::kSysColumnsTable);
    }
    EXPECT_EQ(inits, 1u) << "the growth page's PAGE_INIT is missing or doubled";
    auto page = store_->GetForRead(grown_page);
    ASSERT_TRUE(page.ok()) << page.status().message();
    EXPECT_EQ(storage::GetOwnerOid(page.value().bytes()), catalog::kSysColumnsTable);
}

// ---- The group-commit batch, in SHOW META -------------------------------
//
// AF-T5 §3b found that a placement's write cost turns on how many committing
// sessions a core has, because D2 amortises one fsync over the concurrent
// committers **on that core** and `kds.conf.sample`'s "a batch of one is a
// batch" is the edge that bites. The engine already counted the batch and
// `SHOW META` did not print it, so the number an operator needed to see the
// cliff coming was unreachable. These cells pin the exposure.

TEST_F(InsertWalTest, ShowMetaReportsTheGroupCommitBatch) {
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kGroup);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");

    const auto field = [](const std::string& meta, const std::string& key) {
        const auto value = testing_view::MetaField(meta, key);
        EXPECT_TRUE(value.has_value()) << key << " absent from: " << meta;
        return value.value_or(std::string());
    };

    for (int i = 0; i < 4; ++i) {
        ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8), "INSERTED");
    }

    const std::string meta = d.Dispatch("SHOW META").response;
    EXPECT_EQ(field(meta, "wal_group_commits"), "4");
    EXPECT_EQ(field(meta, "wal_group_batches"), "4");
    // **The cliff, and the whole reason this is printed.** One session
    // commits serially, so every D2 commit is a batch of one and pays its
    // own device sync - `strict` wearing `group`'s name. An operator reading
    // `1.000` knows the batching is buying nothing on this core, which is
    // what AF-T5 measured as 2.35x on a load phase.
    EXPECT_EQ(field(meta, "wal_mean_group_batch"), "1.000");
    // The spread beside it: a batch that never varied has min == max, which
    // is what a single serial committer must produce and what tells a
    // uniform `n/2` apart from a mix averaging the same number.
    EXPECT_EQ(field(meta, "wal_group_batch_max"), "1");
    EXPECT_EQ(field(meta, "wal_group_batch_min"), "1");
}

TEST_F(InsertWalTest, TheBatchIsCountedPerClassAndRelaxedFormsNone) {
    // The counters are D2's alone: `relaxed` registers no group commit, so
    // its batch is 0.000 rather than 1.000 - "no batching happened" and
    // "every batch held one" are different facts and must not print alike.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8), "INSERTED");

    const std::string meta = d.Dispatch("SHOW META").response;
    EXPECT_EQ(testing_view::MetaField(meta, "wal_group_commits"), "0") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "wal_group_batches"), "0") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "wal_mean_group_batch"), "0.000") << meta;
    // No batch completed, so the spread has nothing to report and says so
    // with 0 rather than with a 1 that would read as "a batch of one".
    EXPECT_EQ(testing_view::MetaField(meta, "wal_group_batch_max"), "0") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "wal_group_batch_min"), "0") << meta;
}

// ---- The ring's backpressure, in SHOW META ------------------------------

TEST_F(InsertWalTest, ShowMetaReportsTheRingBackpressure) {
    // AL-S8 needs the ring's stall count from outside the process, and the
    // engine has counted it since the first drain path without printing it
    // - the same gap the group-commit batch above closed. Under one stream
    // it is the number that says whether eight appenders are contending for
    // one ring, which is the cost AR0-2 accepted and the stage prices.
    CommandDispatcher d = Dispatcher(wal::DurabilityClass::kGroup);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, v int32)").response.substr(0, 7), "CREATED");
    ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (7)").response.substr(0, 8), "INSERTED");

    const std::string meta = d.Dispatch("SHOW META").response;
    // Both present, and both zero on a workload this small: one committing
    // session against the default ring never fills it. A nonzero refusal
    // count here would be a sizing bug rather than a slow device, which is
    // exactly the distinction the second counter exists to make.
    EXPECT_EQ(testing_view::MetaField(meta, "wal_ring_full"), "0") << meta;
    EXPECT_EQ(testing_view::MetaField(meta, "wal_ring_full_refusals"), "0") << meta;
}

// **A logged index split pins each page once** (`storage::LogBtreeSplit`):
// it images the leaf and the parents the divide still holds through those
// holds, and copies each page the divide created under a pin of its own,
// dropped before the next. It fetched every page again, which doubled the
// split's pins and passed `kPinCeiling` at an index's first growth to a third
// level, aborting a Debug build within these 80 rows.
TEST_F(InsertWalTest, ALoggedIndexSplitStaysUnderThePinCeiling) {
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, k int64, c varchar(1000)) BTREE")
                  .response.substr(0, 7),
              "CREATED");
    ASSERT_EQ(d.Dispatch("CREATE INDEX by_k ON t (k) COVERING (c)").response.substr(0, 14),
              "CREATED INDEX ");
    for (int i = 1; i <= 80; ++i) {
        const std::string row = std::to_string(i);
        ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (" + row + ", " + row + ", 'x')")
                      .response.substr(0, 8),
                  "INSERTED")
            << "row " << i;
    }
    EXPECT_LE(store_->pin_high_water(), storage::DevicePageStore::kPinCeiling);
    EXPECT_EQ(d.Dispatch("SELECT k FROM t WHERE k = 80").response, "k\\n80");
}

// The same through SQL at the widest covered width a `varchar` cell takes:
// two separators a node, so the divides climb and each grants itself a pin
// for every parent past the first (`storage::PinAllowance`). A debug build
// aborted at row 33 before the grant.
TEST_F(InsertWalTest, AWideCoveredIndexDividesWithinItsPinAllowance) {
    CommandDispatcher d = TransactionalDispatcher(wal::DurabilityClass::kRelaxed);
    ASSERT_EQ(d.Dispatch("CREATE TABLE t (id int64, k int64, c varchar(4000)) BTREE")
                  .response.substr(0, 7),
              "CREATED");
    ASSERT_EQ(d.Dispatch("CREATE INDEX by_k ON t (k) COVERING (c)").response.substr(0, 14),
              "CREATED INDEX ");
    for (int i = 1; i <= 100; ++i) {
        const std::string row = std::to_string(i);
        ASSERT_EQ(d.Dispatch("INSERT INTO t VALUES (" + row + ", " + row + ", 'x')")
                      .response.substr(0, 8),
                  "INSERTED")
            << "row " << i;
    }
    EXPECT_EQ(store_->pin_allowance(), 0u);
    EXPECT_EQ(d.Dispatch("SELECT k FROM t WHERE k = 100").response, "k\\n100");
}

}  // namespace
}  // namespace kds::server
