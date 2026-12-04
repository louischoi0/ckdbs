#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/sched/clock.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/tagged_cell.hpp"
#include "kds/txn/undo_page.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/redo.hpp"
#include "segment_key.hpp"

// GA-R3 (`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`):
// a packed row record rebuilds its row kind's payload byte for byte, for
// every row shape the engine writes. The shapes here are not built by hand:
// each cell runs the statement and reads the records the engine itself
// logged for it - an insert's, an overwrite's, a rollback's compensation, an
// undo append's, a catalog row's - which `WalManager::AppendRow` packs. Each
// is read as redo reads it (`AsRowRecord`) and checked three ways:
//
//   - the packed payload is the one encoding of what it rebuilds: packing
//     the rebuilt payload again gives the logged bytes;
//   - the rebuilt payload is its row kind's, whole: the row kind's decoder
//     takes it and its length is the fixed fields and the tuple or tail
//     exactly;
//   - **it names what the live page holds**, which no codec wrote: the tuple
//     and its header are the slot's, read off the page after the statement,
//     and an undo append's fields and image are the undo page's record at
//     the offset it names.
//
// `tests/wal_payload_test.cpp` carries the codec's own cells (lengths,
// densities, one cell a refusal).

namespace kds::server {
namespace {

constexpr std::uint64_t kSegmentSize = 4 << 20;  // 4 MiB a segment

// What one statement logged, by row kind, each record checked.
struct RowRecords {
    std::size_t heap_insert = 0;
    std::size_t heap_overwrite = 0;
    std::size_t btree_insert = 0;
    std::size_t undo_write = 0;
    std::size_t update_row = 0;      // an update's one record, counted besides its halves
    std::size_t undo_images = 0;     // undo appends that carry a before-image
    std::size_t varheap_append = 0;  // not a row kind: says whether a value spilled
    std::size_t not_packed = 0;      // row records logged as their row kind
    // The tuples of the statement's inserts and overwrites, in log order.
    // The statement's own row is the last: an insert that names a key above
    // the issue mark overwrites the relation's `sys.tables` row first.
    std::vector<std::vector<std::byte>> tuples;

    std::size_t rows() const { return heap_insert + heap_overwrite + btree_insert; }
};

class WalPackedRowTest : public ::testing::Test {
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

        auto store = storage::DevicePageStore::Open(*device_, ::kds::storage::FrameCapacity{4096},
                                                    kFirstUserPageId);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
        store_->SetWalGate(wal_.get());

        auto boot = bootstrap::BootstrapDatabase(*store_, 1000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        boot_->catalog.SetWal(wal_.get());

        trx_ids_.emplace(boot_->superblock);
        undo_log_.emplace(*store_, wal_.get());
        txn_manager_.emplace(*trx_ids_, *undo_log_, *store_, wal_.get());
    }

    CommandDispatcher Dispatcher() {
        return CommandDispatcher(boot_->superblock, boot_->catalog, *store_, /*log=*/nullptr,
                                 /*clock=*/nullptr, wal_.get(), wal::DurabilityClass::kStrict,
                                 exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                                 /*access_statistics=*/true, /*cabins=*/nullptr, &*txn_manager_);
    }

    // Every record the device holds, in stream order.
    std::vector<wal::DecodedRecord> DeviceRecords(std::vector<std::vector<std::byte>>& storage) {
        EXPECT_TRUE(wal_->Flush().ok());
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
        return found;
    }

    // One row write the statement logged, as its record names it: where it
    // went and what it wrote. The last of a slot is what the page holds.
    struct RowWrite {
        PageId page_id;
        std::uint16_t slot;
        std::uint64_t trx_id;
        std::uint64_t undo_ptr;
        std::vector<std::byte> tuple;
    };

    // Reads one logged row record or undo append as redo does and checks it
    // against the codec and - an undo append - against its undo page. A row
    // write is handed back for the caller to check against its page.
    void Check(const wal::DecodedRecord& record, RowRecords& seen, std::vector<RowWrite>& writes) {
        const bool packed = wal::IsPackedRowRecord(record.type());
        std::vector<std::byte> rebuilt(5, std::byte{0xEE});
        auto row = wal::AsRowRecord(record, rebuilt);
        ASSERT_TRUE(row.ok()) << wal::RecordTypeName(record.type()) << ": "
                              << row.status().message();
        const wal::RecordType row_kind = row.value().type();
        ASSERT_EQ(wal::PackedRowKindOf(row_kind), packed ? record.type()
                                                         : wal::PackedRowKindOf(record.type()));

        // The row kind's payload, whole: its own decoder gives its length.
        // An UPDATE_ROW (WAL-AE-001) is checked as the UNDO_WRITE and the
        // HEAP_OVERWRITE redo splits it into.
        const auto check_undo = [&](const wal::DecodedRecord& rec) {
            auto undo = wal::DecodeUndoWrite(rec.payload);
            ASSERT_TRUE(undo.ok()) << undo.status().message();
            ++seen.undo_write;
            auto tail = txn::DecodeUndoRecordTail(undo.value().tail);
            ASSERT_TRUE(tail.ok()) << tail.status().message();
            if (!tail.value().image.empty()) ++seen.undo_images;
            // What the undo page holds at the offset the record names.
            auto page = store_->GetForRead(rec.header.page_id);
            ASSERT_TRUE(page.ok()) << page.status().message();
            auto live = txn::UndoPageRead(
                std::span<const std::byte, kPageSize>(page.value().bytes()),
                undo.value().fields.offset);
            ASSERT_TRUE(live.ok()) << live.status().message();
            const txn::UndoRecordFields& want = live.value().fields;
            const txn::UndoRecordFields& got = tail.value().fields;
            EXPECT_EQ(undo.value().fields.prior_trx_id, want.prior_trx_id);
            EXPECT_EQ(undo.value().fields.prior_undo_ptr, want.prior_undo_ptr);
            EXPECT_EQ(got.target_page_id, want.target_page_id);
            EXPECT_EQ(got.target_slot, want.target_slot);
            EXPECT_EQ(got.type, want.type);
            EXPECT_EQ(got.txn_prev_undo_ptr, want.txn_prev_undo_ptr);
            EXPECT_EQ(got.tuple_key, want.tuple_key);
            EXPECT_TRUE(std::equal(tail.value().image.begin(), tail.value().image.end(),
                                   live.value().image.begin(), live.value().image.end()))
                << "an undo append's image is not the undo page's";
        };
        const auto check_heap = [&](const wal::DecodedRecord& rec) {
            auto heap = wal::DecodeHeapWrite(rec.payload);
            ASSERT_TRUE(heap.ok()) << heap.status().message();
            seen.tuples.emplace_back(heap.value().tuple.begin(), heap.value().tuple.end());
            writes.push_back(RowWrite{rec.header.page_id, heap.value().fields.slot,
                                      heap.value().fields.trx_id, heap.value().fields.undo_ptr,
                                      seen.tuples.back()});
            if (rec.type() == wal::RecordType::kHeapInsert) ++seen.heap_insert;
            if (rec.type() == wal::RecordType::kHeapOverwrite) ++seen.heap_overwrite;
            if (rec.type() == wal::RecordType::kBtreeInsert) ++seen.btree_insert;
        };
        std::size_t raw_len = 0;
        if (row_kind == wal::RecordType::kUpdateRow) {
            auto one = wal::DecodeUpdateRow(row.value().payload);
            ASSERT_TRUE(one.ok()) << one.status().message();
            raw_len = wal::UpdateRowSize(one.value().fields.tuple_len);
            ++seen.update_row;
            std::vector<std::byte> undo_buf;
            std::vector<std::byte> row_buf;
            auto pair = wal::SplitUpdateRow(row.value(), undo_buf, row_buf);
            ASSERT_TRUE(pair.ok()) << pair.status().message();
            check_undo(pair.value().undo);
            if (::testing::Test::HasFatalFailure()) return;
            check_heap(pair.value().row);
            if (::testing::Test::HasFatalFailure()) return;
        } else if (row_kind == wal::RecordType::kUndoWrite) {
            auto undo = wal::DecodeUndoWrite(row.value().payload);
            ASSERT_TRUE(undo.ok()) << undo.status().message();
            raw_len = wal::kUndoWriteFixedSize + undo.value().fields.tail_len;
            check_undo(row.value());
            if (::testing::Test::HasFatalFailure()) return;
        } else {
            auto heap = wal::DecodeHeapWrite(row.value().payload);
            ASSERT_TRUE(heap.ok()) << heap.status().message();
            raw_len = wal::kHeapWriteFixedSize + heap.value().fields.tuple_len;
            check_heap(row.value());
            if (::testing::Test::HasFatalFailure()) return;
        }

        // A verbatim payload arrives padded to the alignment; a rebuilt one
        // is its bytes exactly.
        ASSERT_LE(raw_len, row.value().payload.size());
        const std::span<const std::byte> raw = row.value().payload.first(raw_len);
        std::vector<std::byte> again(wal::AlignToRecord(raw_len));
        const std::size_t n = wal::EncodePackedRowPayload(raw, again);
        if (!packed) {
            // Logged as its row kind because the encoder declines it.
            EXPECT_EQ(n, 0u) << wal::RecordTypeName(row_kind) << " of " << raw_len
                             << " bytes packs and was logged unpacked";
            ++seen.not_packed;
            return;
        }
        ASSERT_EQ(rebuilt.size(), raw_len) << "a rebuilt payload longer or shorter than its kind's";
        ASSERT_NE(n, 0u);
        ASSERT_EQ(wal::AlignToRecord(n), record.payload.size());
        EXPECT_EQ(std::memcmp(again.data(), record.payload.data(), n), 0)
            << wal::RecordTypeName(record.type()) << " is not the encoding of what it rebuilds";
        EXPECT_LT(wal::EncodedRecordSize(n), wal::EncodedRecordSize(raw_len));
    }

    // Runs one statement and checks every row record it logged: the records
    // at or past the log's end as it stood before the statement.
    RowRecords Run(CommandDispatcher& d, const std::string& sql) {
        EXPECT_TRUE(wal_->Flush().ok());
        const wal::Lsn before = wal_->flushed_lsn();
        const std::string response = d.Dispatch(sql).response;
        EXPECT_EQ(response.rfind("ERR", 0), std::string::npos) << sql << ": " << response;
        RowRecords seen;
        std::vector<RowWrite> writes;
        std::vector<std::vector<std::byte>> storage;
        const std::vector<wal::DecodedRecord> records = DeviceRecords(storage);
        for (const wal::DecodedRecord& record : records) {
            if (record.header.lsn < before) continue;
            const wal::RecordType type = record.type();
            if (type == wal::RecordType::kVarHeapAppend) ++seen.varheap_append;
            if (!wal::IsPackedRowRecord(type) &&
                wal::PackedRowKindOf(type) == wal::RecordType::kInvalid) {
                continue;
            }
            Check(record, seen, writes);
            if (::testing::Test::HasFatalFailure()) return seen;
        }
        // The page, which no record wrote: the last write of each slot is
        // the tuple and the header the slot holds now.
        for (std::size_t i = 0; i < writes.size(); ++i) {
            const RowWrite& w = writes[i];
            const bool superseded =
                std::any_of(writes.begin() + static_cast<std::ptrdiff_t>(i) + 1, writes.end(),
                            [&](const RowWrite& later) {
                                return later.page_id == w.page_id && later.slot == w.slot;
                            });
            if (superseded) continue;
            auto page = store_->GetForRead(w.page_id);
            EXPECT_TRUE(page.ok()) << page.status().message();
            if (!page.ok()) continue;
            const heap::PageView view(page.value().bytes());
            auto live = view.ReadTuple(w.slot);
            EXPECT_TRUE(live.ok()) << sql << ": page " << w.page_id << " slot " << w.slot << ": "
                                   << live.status().message();
            if (!live.ok()) continue;
            EXPECT_TRUE(std::equal(w.tuple.begin(), w.tuple.end(), live.value().payload.begin(),
                                   live.value().payload.end()))
                << sql << ": the record's tuple is not page " << w.page_id << " slot " << w.slot;
            EXPECT_EQ(w.trx_id, live.value().trx_id) << sql;
            EXPECT_EQ(w.undo_ptr, live.value().undo_ptr) << sql;
        }
        return seen;
    }

    sched::ManualClock clock_;
    std::unique_ptr<storage::MemoryPageDevice> device_;
    std::unique_ptr<wal::MemoryLogDevice> log_device_;
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> trx_ids_;
    std::optional<txn::UndoLog> undo_log_;
    std::optional<txn::TransactionManager> txn_manager_;
};

constexpr std::uint32_t kCellWidth = 32;
const std::string kBtree =
    "CREATE TABLE b (id int64, k int32, n int64 NULL, s varchar(32) NULL) BTREE SPARE 2";

// True where `tuple` holds the four bytes of `value`, little-endian, anywhere.
bool Holds(const std::vector<std::byte>& tuple, std::uint32_t value) {
    std::array<std::byte, 4> needle{};
    for (std::size_t i = 0; i < needle.size(); ++i) {
        needle[i] = static_cast<std::byte>((value >> (8 * i)) & 0xFF);
    }
    return std::search(tuple.begin(), tuple.end(), needle.begin(), needle.end()) != tuple.end();
}

TEST_F(WalPackedRowTest, ACatalogRowRoundTrips) {
    CommandDispatcher d = Dispatcher();
    const RowRecords created = Run(d, kBtree);
    ASSERT_FALSE(HasFatalFailure());
    EXPECT_GT(created.rows(), 0u) << "CREATE TABLE logged no catalog row";
    EXPECT_GT(created.undo_write, 0u) << "CREATE TABLE logged no undo append";
    EXPECT_EQ(created.not_packed, 0u) << "a catalog row was declined, so not round-tripped";
}

TEST_F(WalPackedRowTest, ABtreeRowOfEveryValueShapeRoundTrips) {
    CommandDispatcher d = Dispatcher();
    Run(d, kBtree);
    ASSERT_FALSE(HasFatalFailure());

    const auto insert = [&](const std::string& values, bool spills, const char* what) {
        const RowRecords seen = Run(d, "INSERT INTO b (id, k, n, s) VALUES " + values);
        if (HasFatalFailure()) return;
        EXPECT_EQ(seen.btree_insert, 1u) << what;
        EXPECT_EQ(seen.heap_insert, 0u) << what;
        EXPECT_GT(seen.undo_write, 0u) << what << ": the insert's undo append";
        EXPECT_EQ(seen.varheap_append > 0, spills) << what;
        EXPECT_EQ(seen.not_packed, 0u) << what << ": a row of this shape packs";
    };
    const std::uint32_t limit = storage::InlineCapacity(kCellWidth);
    insert("(1, 7, NULL, 'abc')", false, "a null cell");
    ASSERT_FALSE(HasFatalFailure());
    insert("(2, 7, 5, NULL)", false, "a null value cell");
    ASSERT_FALSE(HasFatalFailure());
    insert("(3, 7, 5, '')", false, "an empty value");
    ASSERT_FALSE(HasFatalFailure());
    insert("(4, 7, 5, '" + std::string(limit, 'q') + "')", false,
           "an inline value at the cell's limit");
    ASSERT_FALSE(HasFatalFailure());
    insert("(5, 7, 5, '" + std::string(limit + 1, 'q') + "')", true,
           "a value one byte past the cell's limit, spilled");
    ASSERT_FALSE(HasFatalFailure());
    insert("(6, 7, 5, '" + std::string(500, 'w') + "')", true, "a spilled value");
    ASSERT_FALSE(HasFatalFailure());

    // An update of each: the overwrite and the before-image's undo append.
    for (int id = 1; id <= 6; ++id) {
        const RowRecords seen =
            Run(d, "UPDATE b SET k = k + 1 WHERE id = " + std::to_string(id));
        ASSERT_FALSE(HasFatalFailure());
        EXPECT_EQ(seen.heap_overwrite, 1u) << "row " << id;
        EXPECT_EQ(seen.update_row, 1u) << "row " << id << ": an update's one record";
        EXPECT_GT(seen.undo_images, 0u) << "row " << id << ": the before-image's undo append";
        EXPECT_EQ(seen.not_packed, 0u) << "row " << id;
    }
    // A value that moves between the shapes.
    for (const std::string& value :
         {std::string(), std::string(limit, 'r'), std::string(300, 'r'), std::string("z")}) {
        const RowRecords seen = Run(d, "UPDATE b SET s = '" + value + "' WHERE id = 3");
        ASSERT_FALSE(HasFatalFailure());
        EXPECT_EQ(seen.heap_overwrite, 1u) << value.size() << "-byte value";
        EXPECT_EQ(seen.update_row, 1u) << value.size() << "-byte value";
        EXPECT_EQ(seen.not_packed, 0u) << value.size() << "-byte value";
    }
}

TEST_F(WalPackedRowTest, ARollbacksCompensationAndADeletesUndoAppendRoundTrip) {
    CommandDispatcher d = Dispatcher();
    Run(d, kBtree);
    Run(d, "INSERT INTO b (id, k, n, s) VALUES (1, 7, 5, 'abc')");
    ASSERT_FALSE(HasFatalFailure());

    Run(d, "BEGIN");
    const RowRecords forward = Run(d, "UPDATE b SET k = 9, s = 'changed' WHERE id = 1");
    ASSERT_FALSE(HasFatalFailure());
    EXPECT_EQ(forward.heap_overwrite, 1u);
    const RowRecords undone = Run(d, "ROLLBACK");
    ASSERT_FALSE(HasFatalFailure());
    EXPECT_EQ(undone.heap_overwrite, 1u) << "the rollback's compensation is an overwrite";
    EXPECT_EQ(undone.not_packed, 0u);

    // A delete writes no row record: its undo append carries no image.
    const RowRecords deleted = Run(d, "DELETE FROM b WHERE id = 1");
    ASSERT_FALSE(HasFatalFailure());
    EXPECT_EQ(deleted.rows(), 0u);
    EXPECT_GT(deleted.undo_write, 0u);
    EXPECT_EQ(deleted.undo_images, 0u);
    EXPECT_EQ(deleted.not_packed, 0u) << "an undo append with no image packs";
}

class WalPackedRowShapeTest : public WalPackedRowTest,
                              public ::testing::WithParamInterface<const char*> {};

TEST_P(WalPackedRowShapeTest, ARowOfSpareSlotsAndADroppedColumnsBytesRoundTrip) {
    CommandDispatcher d = Dispatcher();
    Run(d, std::string("CREATE TABLE b (id int64, k int32, n int64 NULL, s varchar(32) NULL) ") +
               GetParam() + " SPARE 2");
    ASSERT_FALSE(HasFatalFailure());

    // SPARE 2: every row carries two 16-byte slots no column fills yet.
    const RowRecords spare = Run(d, "INSERT INTO b (id, k, n, s) VALUES (1, 7, 5, 'abc')");
    ASSERT_FALSE(HasFatalFailure());
    ASSERT_FALSE(spare.tuples.empty());
    const std::size_t row_size = spare.tuples.back().size();

    // A column placed in a slot, and a value in it no other cell holds.
    constexpr std::uint32_t kMark = 0x4D2C3B1A;
    Run(d, "ALTER TABLE b ADD COLUMN x int32 NULL");
    ASSERT_FALSE(HasFatalFailure());
    const RowRecords placed = Run(
        d, "INSERT INTO b (id, k, n, s, x) VALUES (2, 7, 5, 'abc', " + std::to_string(kMark) + ")");
    ASSERT_FALSE(HasFatalFailure());
    ASSERT_FALSE(placed.tuples.empty());
    EXPECT_EQ(placed.tuples.back().size(), row_size) << "a row is never resized";
    EXPECT_TRUE(Holds(placed.tuples.back(), kMark));
    EXPECT_FALSE(Holds(spare.tuples.back(), kMark));

    // An older row, written again under the new column set.
    const RowRecords older = Run(d, "UPDATE b SET k = k + 1 WHERE id = 1");
    ASSERT_FALSE(HasFatalFailure());
    EXPECT_EQ(older.heap_overwrite, 1u);

    // The column dropped: its bytes stay in the row, and an update carries
    // them into the overwrite it logs.
    Run(d, "ALTER TABLE b DROP COLUMN x");
    ASSERT_FALSE(HasFatalFailure());
    const RowRecords dropped = Run(d, "UPDATE b SET k = k + 1 WHERE id = 2");
    ASSERT_FALSE(HasFatalFailure());
    ASSERT_EQ(dropped.heap_overwrite, 1u);
    ASSERT_EQ(dropped.tuples.size(), 1u);
    EXPECT_EQ(dropped.tuples.back().size(), row_size);
    EXPECT_TRUE(Holds(dropped.tuples.back(), kMark)) << "the dropped column's bytes ride the record";
    EXPECT_EQ(dropped.not_packed, 0u);
}

INSTANTIATE_TEST_SUITE_P(BtreeAndHeap, WalPackedRowShapeTest, ::testing::Values("BTREE", "HEAP"));

TEST_F(WalPackedRowTest, AHeapRowRoundTrips) {
    CommandDispatcher d = Dispatcher();
    const RowRecords created =
        Run(d, "CREATE TABLE h (id int64, k int32, n int64 NULL, s varchar(32) NULL) HEAP");
    ASSERT_FALSE(HasFatalFailure());
    EXPECT_GT(created.rows(), 0u);

    const std::uint32_t limit = storage::InlineCapacity(kCellWidth);
    std::size_t id = 0;
    for (const std::string& values :
         {std::string("7, NULL, 'abc'"), std::string("7, 5, ''"),
          "7, 5, '" + std::string(limit, 'q') + "'", "7, 5, '" + std::string(500, 'w') + "'"}) {
        ++id;
        const RowRecords seen = Run(
            d, "INSERT INTO h (id, k, n, s) VALUES (" + std::to_string(id) + ", " + values + ")");
        ASSERT_FALSE(HasFatalFailure());
        EXPECT_EQ(seen.heap_insert, 1u) << values.substr(0, 16);
        EXPECT_EQ(seen.btree_insert, 0u) << values.substr(0, 16);
        EXPECT_EQ(seen.not_packed, 0u) << values.substr(0, 16);

        const RowRecords updated =
            Run(d, "UPDATE h SET k = k + 1 WHERE id = " + std::to_string(id));
        ASSERT_FALSE(HasFatalFailure());
        EXPECT_EQ(updated.heap_overwrite, 1u) << values.substr(0, 16);
        EXPECT_EQ(updated.not_packed, 0u) << values.substr(0, 16);
    }
}

}  // namespace
}  // namespace kds::server
