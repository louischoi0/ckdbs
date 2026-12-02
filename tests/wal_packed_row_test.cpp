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
#include "kds/storage/tagged_cell.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

// GA-R3 (`instructions/v3.2.0/workorder-ga-fixed-length-row-in-the-log.md`):
// a packed row record rebuilds its row kind's payload byte for byte, for
// every row shape the engine writes. The shapes here are not built by hand:
// each cell runs the statement and takes the payloads the engine itself
// logged for it - an insert's, an overwrite's, a rollback's compensation, an
// undo append's, a catalog row's - packs each, sends it through the record
// envelope under its packed kind and compares what the decoder rebuilds with
// the logged payload, every byte. `tests/wal_payload_test.cpp` carries the
// codec's own cells (lengths, densities, one cell a refusal).
//
// No path writes a packed kind yet (GA-S1), so the log read here holds row
// kinds only, which the last cell states.

namespace kds::server {
namespace {

constexpr std::uint64_t kSegmentSize = 4 << 20;  // 4 MiB a segment

// What one statement logged, by row kind, each payload round-tripped.
struct RowRecords {
    std::size_t heap_insert = 0;
    std::size_t heap_overwrite = 0;
    std::size_t btree_insert = 0;
    std::size_t undo_write = 0;
    std::size_t varheap_append = 0;  // not a row kind: says whether a value spilled
    std::size_t not_packed = 0;      // row records the encoder declined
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
            wal::RecordReader reader(body, seg * kSegmentSize + wal::kSegmentHeaderSize);
            while (std::optional<wal::DecodedRecord> record = reader.Next()) {
                if (record->type() == wal::RecordType::kPad) break;
                found.push_back(*record);
            }
        }
        return found;
    }

    // Packs one logged row record's payload, sends it through the envelope
    // under its packed kind and requires the decoder to rebuild it whole.
    static void RoundTrip(const wal::DecodedRecord& record, RowRecords& seen) {
        const wal::RecordType row_kind = record.type();
        const wal::RecordType packed_kind = wal::PackedRowKindOf(row_kind);
        ASSERT_NE(packed_kind, wal::RecordType::kInvalid);

        // The payload the writer encoded: the envelope's padding is not it.
        std::size_t raw_len = 0;
        if (row_kind == wal::RecordType::kUndoWrite) {
            auto undo = wal::DecodeUndoWrite(record.payload);
            ASSERT_TRUE(undo.ok()) << undo.status().message();
            raw_len = wal::kUndoWriteFixedSize + undo.value().fields.tail_len;
            ++seen.undo_write;
        } else {
            auto row = wal::DecodeHeapWrite(record.payload);
            ASSERT_TRUE(row.ok()) << row.status().message();
            raw_len = wal::kHeapWriteFixedSize + row.value().fields.tuple_len;
            seen.tuples.emplace_back(row.value().tuple.begin(), row.value().tuple.end());
            if (row_kind == wal::RecordType::kHeapInsert) ++seen.heap_insert;
            if (row_kind == wal::RecordType::kHeapOverwrite) ++seen.heap_overwrite;
            if (row_kind == wal::RecordType::kBtreeInsert) ++seen.btree_insert;
        }
        ASSERT_LE(raw_len, record.payload.size());
        const std::span<const std::byte> raw = record.payload.first(raw_len);

        std::vector<std::byte> packed(wal::AlignToRecord(raw_len));
        const std::size_t n = wal::EncodePackedRowPayload(raw, packed);
        if (n == 0) {
            ++seen.not_packed;
            return;
        }
        std::vector<std::byte> envelope(wal::EncodedRecordSize(n));
        const wal::RecordSpec spec{packed_kind, record.header.txn_id, record.header.page_id};
        auto written = wal::EncodeRecord(envelope, spec, wal::kSegmentHeaderSize,
                                         std::span<const std::byte>(packed).first(n));
        ASSERT_TRUE(written.ok()) << written.status().message();
        ASSERT_LT(envelope.size(), wal::EncodedRecordSize(raw_len))
            << "a packed record is shorter, or it is not written";
        auto reread = wal::DecodeRecord(envelope);
        ASSERT_TRUE(reread.ok()) << reread.status().message();
        ASSERT_EQ(reread.value().type(), packed_kind);
        ASSERT_EQ(wal::RowKindOfPacked(reread.value().type()), row_kind);

        std::vector<std::byte> rebuilt(5, std::byte{0xEE});
        const Status s = wal::DecodePackedRowPayload(reread.value().payload, rebuilt);
        ASSERT_TRUE(s.ok()) << s.message();
        ASSERT_EQ(rebuilt.size(), raw_len);
        ASSERT_EQ(std::memcmp(rebuilt.data(), raw.data(), raw_len), 0)
            << wal::RecordTypeName(row_kind) << " of " << raw_len << " bytes";
    }

    // Runs one statement and round-trips every row record it logged: the
    // records at or past the log's end as it stood before the statement.
    RowRecords Run(CommandDispatcher& d, const std::string& sql) {
        EXPECT_TRUE(wal_->Flush().ok());
        const wal::Lsn before = wal_->flushed_lsn();
        const std::string response = d.Dispatch(sql).response;
        EXPECT_EQ(response.rfind("ERR", 0), std::string::npos) << sql << ": " << response;
        RowRecords seen;
        std::vector<std::vector<std::byte>> storage;
        const std::vector<wal::DecodedRecord> records = DeviceRecords(storage);
        for (const wal::DecodedRecord& record : records) {
            if (record.header.lsn < before) continue;
            const wal::RecordType type = record.type();
            EXPECT_FALSE(wal::IsPackedRowRecord(type)) << "GA-S1 adds no writer";
            if (type == wal::RecordType::kVarHeapAppend) ++seen.varheap_append;
            if (wal::PackedRowKindOf(type) == wal::RecordType::kInvalid) continue;
            RoundTrip(record, seen);
            if (::testing::Test::HasFatalFailure()) break;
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
        EXPECT_GT(seen.undo_write, 0u) << "row " << id;
        EXPECT_EQ(seen.not_packed, 0u) << "row " << id;
    }
    // A value that moves between the shapes.
    for (const std::string& value :
         {std::string(), std::string(limit, 'r'), std::string(300, 'r'), std::string("z")}) {
        const RowRecords seen = Run(d, "UPDATE b SET s = '" + value + "' WHERE id = 3");
        ASSERT_FALSE(HasFatalFailure());
        EXPECT_EQ(seen.heap_overwrite, 1u) << value.size() << "-byte value";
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
    EXPECT_EQ(deleted.not_packed, 0u) << "an undo append with no image packs";
}

TEST_F(WalPackedRowTest, ARowOfSpareSlotsAndADroppedColumnsBytesRoundTrip) {
    CommandDispatcher d = Dispatcher();
    Run(d, kBtree);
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
