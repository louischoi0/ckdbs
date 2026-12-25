#include "kds/txn/undo_log.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/redo.hpp"
#include "row_records.hpp"
#include "segment_key.hpp"

// docs/spec/txn.md section 10-1 (the log half) and 10-4: appends chain pages
// when one fills, a walk is bounded rather than hanging, the UNDO_WRITE
// mapping round-trips, and an undo page image rebuilt from the records read
// **off the device** is identical to the live page.

namespace kds::txn {
namespace {

constexpr std::uint64_t kSegmentSize = 1 << 20;
constexpr PageId kFirstUserPageId = 128;

std::vector<std::byte> BytesOf(std::string_view s) {
    std::vector<std::byte> out(s.size());
    std::memcpy(out.data(), s.data(), s.size());
    return out;
}

std::string StringOf(std::span<const std::byte> b) {
    std::string out(b.size(), '\0');
    std::memcpy(out.data(), b.data(), b.size());
    return out;
}

UndoRecordFields Overwrite(std::uint64_t prior_trx_id, std::uint64_t prior_undo_ptr,
                           PageId target_page_id, std::uint16_t target_slot) {
    UndoRecordFields r{};
    r.prior_trx_id = prior_trx_id;
    r.prior_undo_ptr = prior_undo_ptr;
    r.target_page_id = target_page_id;
    r.target_slot = target_slot;
    r.type = static_cast<std::uint8_t>(UndoRecordType::kOverwrite);
    return r;
}

class UndoLogTest : public ::testing::Test {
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

        log_ = std::make_unique<UndoLog>(*store_, wal_.get());
    }

    // Every record the *device* holds, in stream order - read back through
    // the device rather than asked of the manager, for the reason
    // insert_wal_test.cpp gives: what the manager believes it appended is
    // not evidence of what a crash leaves.
    std::vector<wal::DecodedRecord> DeviceRecords(std::vector<std::vector<std::byte>>& storage) {
        // Nothing here commits, so nothing has forced the ring out. The
        // undo log is not a transaction and does not own the commit - the
        // caller that stamped the tuple does - so the sync is the test's
        // job here, exactly as a real caller's TXN_COMMIT would be.
        EXPECT_TRUE(wal_->SyncAll().ok());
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
        // As redo reads it (GA, `row_records.hpp`): an undo append logged
        // packed is returned as the UNDO_WRITE it stands beside.
        wal::test_rows::ReadAsRowKinds(found, storage);
        return found;
    }

    sched::ManualClock clock_;
    std::unique_ptr<storage::MemoryPageDevice> device_;
    std::unique_ptr<wal::MemoryLogDevice> log_device_;
    std::unique_ptr<wal::WalManager> wal_;
    std::unique_ptr<storage::DevicePageStore> store_;
    std::unique_ptr<UndoLog> log_;
};

TEST_F(UndoLogTest, AnAppendedImageReadsBackThroughItsUndoPtr) {
    auto ptr = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("before"));
    ASSERT_TRUE(ptr.ok()) << ptr.status().message();
    ASSERT_TRUE(UndoPtrIsPlausible(ptr.value()).ok());

    auto version = log_->Read(ptr.value());
    ASSERT_TRUE(version.ok()) << version.status().message();
    EXPECT_EQ(version.value().type, UndoRecordType::kOverwrite);
    EXPECT_EQ(version.value().prior_trx_id, 41u);
    EXPECT_EQ(version.value().prior_undo_ptr, kNoUndoPtr);
    EXPECT_EQ(StringOf(version.value().image), "before");
}

// The page is allocated with CreateNew + FormatUndoPage, never
// CreateNewHeaderless - so it carries a validatable kUndo header and a
// page_lsn the WAL gate can read (txn.md section 3.1).
TEST_F(UndoLogTest, UndoPagesAreHeaderedAndStamped) {
    auto ptr = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("before"));
    ASSERT_TRUE(ptr.ok());

    auto page = store_->Get(UndoPtrPageId(ptr.value()));
    ASSERT_TRUE(page.ok());
    EXPECT_TRUE(storage::ValidatePageHeader(std::span<const std::byte, kPageSize>(page.value().bytes()),
                                            PageType::kUndo)
                    .ok());
    EXPECT_NE(storage::GetPageLsn(page.value().bytes()), storage::kNoPageLsn);

    const UndoPageHeaderFields h =
        ReadUndoPageHeader(std::span<const std::byte, kPageSize>(page.value().bytes()));
    // The creating transaction, recorded as a diagnostic - it owns nothing.
    EXPECT_EQ(h.first_trx_id, 50u);
    EXPECT_EQ(h.prev_page_id, kInvalidPageId);
}

TEST_F(UndoLogTest, AppendsShareAPageUntilItFills) {
    // Sized so exactly four records fill a page and the fifth must spill.
    // Derived, because the answer moved when RV10 grew the record header
    // from 28 to 44 bytes - a literal image size silently became "three to
    // a page" and the test failed on the wrong thing.
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    std::vector<PageId> pages;
    for (int i = 0; i < 5; ++i) {
        auto ptr = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), image);
        ASSERT_TRUE(ptr.ok()) << ptr.status().message();
        pages.push_back(UndoPtrPageId(ptr.value()));
    }
    EXPECT_EQ(pages[0], pages[1]);
    EXPECT_EQ(pages[0], pages[2]);
    EXPECT_EQ(pages[0], pages[3]);
    EXPECT_NE(pages[0], pages[4]) << "the fifth record must land on a fresh page";

    EXPECT_EQ(log_->LivePages(), 2u);

    // The page chain runs newest -> oldest through prev_page_id, and it is
    // a *reclamation* chain: nothing reads a version through it.
    auto tail = store_->Get(pages[4]);
    ASSERT_TRUE(tail.ok());
    EXPECT_EQ(ReadUndoPageHeader(std::span<const std::byte, kPageSize>(tail.value().bytes())).prev_page_id,
              pages[0]);
}

// Transactions **share** a page, which is the whole point: an autocommitted
// statement is a transaction, so a page per transaction is 8 KB per UPDATE
// (undo_log.hpp). Three transactions, three small records, one page.
TEST_F(UndoLogTest, TransactionsShareTheCurrentPage) {
    auto a = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("a"));
    auto b = log_->Append(51, Overwrite(41, kNoUndoPtr, 300, 3), BytesOf("b"));
    auto c = log_->Append(52, Overwrite(41, kNoUndoPtr, 300, 4), BytesOf("c"));
    ASSERT_TRUE(a.ok());
    ASSERT_TRUE(b.ok());
    ASSERT_TRUE(c.ok());
    EXPECT_EQ(UndoPtrPageId(a.value()), UndoPtrPageId(b.value()));
    EXPECT_EQ(UndoPtrPageId(a.value()), UndoPtrPageId(c.value()));
    EXPECT_EQ(log_->LivePages(), 1u);

    // Sharing a page changes nothing about reading one: each record is
    // reached by its own undo_ptr, and no reader consults the page's header.
    EXPECT_EQ(StringOf(log_->Read(a.value()).value().image), "a");
    EXPECT_EQ(StringOf(log_->Read(b.value()).value().image), "b");
    EXPECT_EQ(StringOf(log_->Read(c.value()).value().image), "c");
}

// The saving, stated as the test that would have caught the old behaviour:
// autocommit-shaped transactions of one small record each must not cost a
// page each.
TEST_F(UndoLogTest, ManyShortTransactionsDoNotCostAPageEach) {
    // As many as one page holds, derived rather than assumed: a
    // "image"-sized record is kUndoRecordHeaderSize + 5 bytes, and that
    // header grew at RV10, so the count that fits fell with it. The claim is
    // "many transactions, one page", not any particular number of them.
    const std::uint64_t kFits = kUndoPageCapacity / (kUndoRecordHeaderSize + 5);
    for (std::uint64_t trx_id = 100; trx_id < 100 + kFits; ++trx_id) {
        ASSERT_TRUE(log_->Append(trx_id, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("image"))
                        .ok());
    }
    EXPECT_EQ(log_->LivePages(), 1u)
        << kFits << " short records must share one " << kUndoPageCapacity << "-byte page";
}

// A version chain crosses transactions freely - which is the difference
// between it and the page chain above.
TEST_F(UndoLogTest, AVersionChainWalksNewestToOldestAcrossTransactions) {
    auto v1 = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("v1"));
    ASSERT_TRUE(v1.ok());
    auto v2 = log_->Append(51, Overwrite(50, v1.value(), 300, 2), BytesOf("v2"));
    ASSERT_TRUE(v2.ok());
    auto v3 = log_->Append(52, Overwrite(51, v2.value(), 300, 2), BytesOf("v3"));
    ASSERT_TRUE(v3.ok());

    std::vector<std::string> seen;
    ASSERT_TRUE(log_->Walk(v3.value(),
                           [&](const UndoVersion& v) -> StatusOr<storage::VisitControl> {
                               seen.push_back(StringOf(v.image));
                               return storage::VisitControl::kContinue;
                           })
                    .ok());
    EXPECT_EQ(seen, (std::vector<std::string>{"v3", "v2", "v1"}));
}

TEST_F(UndoLogTest, AWalkStopsWhenTheVisitorSaysSo) {
    auto v1 = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("v1"));
    ASSERT_TRUE(v1.ok());
    auto v2 = log_->Append(50, Overwrite(50, v1.value(), 300, 2), BytesOf("v2"));
    ASSERT_TRUE(v2.ok());

    int visits = 0;
    ASSERT_TRUE(log_->Walk(v2.value(),
                           [&](const UndoVersion&) -> StatusOr<storage::VisitControl> {
                               ++visits;
                               return storage::VisitControl::kStop;
                           })
                    .ok());
    EXPECT_EQ(visits, 1);
}

// A self-referential link is Corruption, not a hang - the same guard the
// heap chain has (txn.md section 3.7).
TEST_F(UndoLogTest, ASelfReferentialLinkIsCorruptionNotAHang) {
    auto ptr = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("v1"));
    ASSERT_TRUE(ptr.ok());

    // Point the record's prior_undo_ptr at itself, in place.
    auto page = store_->Get(UndoPtrPageId(ptr.value()));
    ASSERT_TRUE(page.ok());
    const std::uint64_t self = ptr.value();
    std::memcpy(page.value().bytes().data() + UndoPtrOffset(ptr.value()) + kUndoRecPriorUndoPtrOffset,
                &self, sizeof(self));

    Status walked = log_->Walk(ptr.value(), [](const UndoVersion&) -> StatusOr<storage::VisitControl> {
        return storage::VisitControl::kContinue;
    });
    EXPECT_EQ(walked.code(), StatusCode::kCorruption) << walked.message();
}

// A legal chain longer than the 2^16 steps the walk once counted is walked
// to its end (the audit's G21): one transaction re-updating one row that
// many times leaves one record per update, all of them reachable.
TEST_F(UndoLogTest, AChainLongerThanTheOldBoundIsWalkedToItsEnd) {
    constexpr std::uint32_t kVersions = (1u << 16) + 2;
    std::uint64_t head = kNoUndoPtr;
    for (std::uint32_t i = 0; i < kVersions; ++i) {
        auto ptr = log_->Append(50, Overwrite(i == 0 ? 41 : 50, head, 300, 2), BytesOf("v"));
        ASSERT_TRUE(ptr.ok()) << ptr.status().message();
        head = ptr.value();
    }
    std::uint32_t visits = 0;
    Status walked = log_->Walk(head, [&](const UndoVersion&) -> StatusOr<storage::VisitControl> {
        ++visits;
        return storage::VisitControl::kContinue;
    });
    ASSERT_TRUE(walked.ok()) << walked.message();
    EXPECT_EQ(visits, kVersions);
}

// A cycle of two records is still Corruption, and found within a few laps.
TEST_F(UndoLogTest, ACycleOfTwoRecordsIsCorruptionNotAHang) {
    auto v1 = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("v1"));
    ASSERT_TRUE(v1.ok());
    auto v2 = log_->Append(50, Overwrite(50, v1.value(), 300, 2), BytesOf("v2"));
    ASSERT_TRUE(v2.ok());
    // v1's prior_undo_ptr now names v2, in place.
    auto page = store_->Get(UndoPtrPageId(v1.value()));
    ASSERT_TRUE(page.ok());
    const std::uint64_t back = v2.value();
    std::memcpy(page.value().bytes().data() + UndoPtrOffset(v1.value()) + kUndoRecPriorUndoPtrOffset,
                &back, sizeof(back));

    int visits = 0;
    Status walked = log_->Walk(v2.value(), [&](const UndoVersion&) -> StatusOr<storage::VisitControl> {
        ++visits;
        return storage::VisitControl::kContinue;
    });
    EXPECT_EQ(walked.code(), StatusCode::kCorruption) << walked.message();
    EXPECT_NE(walked.message().find("revisits"), std::string::npos) << walked.message();
    EXPECT_LE(visits, 8);
}

TEST_F(UndoLogTest, AVisitorsFailureEndsTheWalkAndIsTheWalksStatus) {
    // A visitor that fails says so by its Status; the walk neither swallows it
    // nor goes on to the older versions.
    auto v1 = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("v1"));
    ASSERT_TRUE(v1.ok());
    auto v2 = log_->Append(50, Overwrite(50, v1.value(), 300, 2), BytesOf("v2"));
    ASSERT_TRUE(v2.ok());

    int visits = 0;
    Status walked = log_->Walk(v2.value(), [&](const UndoVersion&) -> StatusOr<storage::VisitControl> {
        ++visits;
        return Status::OutOfSpace("the visitor failed");
    });
    EXPECT_EQ(walked.code(), StatusCode::kOutOfSpace) << walked.message();
    EXPECT_EQ(visits, 1);
}

TEST_F(UndoLogTest, ReadRefusesAnImplausiblePointer) {
    EXPECT_EQ(log_->Read(kNoUndoPtr).status().code(), StatusCode::kCorruption);
    EXPECT_EQ(log_->Read(EncodeUndoPtr(0, 1024)).status().code(), StatusCode::kCorruption);
}

TEST_F(UndoLogTest, AnOversizeImageIsRefusedWithoutLeakingAPage) {
    const std::vector<std::byte> huge(kMaxUndoImageLen + 1, std::byte{0x01});
    auto refused = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), huge);
    EXPECT_EQ(refused.status().code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(log_->LivePages(), 0u);
}

// ---- The WAL mapping (txn.md section 3.5) --------------------------------

TEST_F(UndoLogTest, AnAppendLogsPageInitThenUndoWrite) {
    std::vector<std::vector<std::byte>> storage;
    const std::size_t before = DeviceRecords(storage).size();
    storage.clear();

    auto ptr = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("before"));
    ASSERT_TRUE(ptr.ok());

    std::vector<wal::DecodedRecord> records = DeviceRecords(storage);
    ASSERT_EQ(records.size(), before + 2)
        << "a first append is PAGE_INIT for the page plus UNDO_WRITE for the record";
    EXPECT_EQ(records[before + 0].type(), wal::RecordType::kPageInit);
    EXPECT_EQ(records[before + 1].type(), wal::RecordType::kUndoWrite);

    auto init = wal::DecodePageInit(records[before].payload);
    ASSERT_TRUE(init.ok());
    EXPECT_EQ(init.value().page_type, static_cast<std::uint8_t>(PageType::kUndo));
    EXPECT_EQ(init.value().min_key, 0u);

    // The envelope names the **undo** page, not the heap page the record
    // describes - and the payload's prior writer is a different
    // transaction from the envelope's, which is the one exception
    // payload.hpp already documents.
    EXPECT_EQ(records[before + 1].header.page_id, UndoPtrPageId(ptr.value()));
    EXPECT_EQ(records[before + 1].header.txn_id, 50u);

    auto write = wal::DecodeUndoWrite(records[before + 1].payload);
    ASSERT_TRUE(write.ok());
    EXPECT_EQ(write.value().fields.prior_trx_id, 41u);
    EXPECT_EQ(write.value().fields.prior_undo_ptr, kNoUndoPtr);
    EXPECT_EQ(write.value().fields.offset, UndoPtrOffset(ptr.value()));
    // The payload carries the record's tail now, not the bare image: the
    // target fields ride with it so redo can rebuild a chain that names
    // its tuples (docs/spec/txn.md section 3.5).
    auto tail = DecodeUndoRecordTail(write.value().tail);
    ASSERT_TRUE(tail.ok()) << tail.status().message();
    EXPECT_EQ(StringOf(tail.value().image), "before");
}

TEST_F(UndoLogTest, NoFullPageImageIsEverEmittedForAnUndoPage) {
    const std::vector<std::byte> image(2000, std::byte{0x5A});
    for (int i = 0; i < 6; ++i) {  // enough to force a second page
        ASSERT_TRUE(log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), image).ok());
    }
    std::vector<std::vector<std::byte>> storage;
    for (const wal::DecodedRecord& record : DeviceRecords(storage)) {
        EXPECT_NE(record.type(), wal::RecordType::kFullPageImage)
            << "an undo page is reconstructible from PAGE_INIT + UNDO_WRITEs, so it is "
               "FPI-exempt on the merits";
    }
}

// txn.md section 10-4: the records read **off the device** are decoded, an
// undo page image is rebuilt from those records alone, and it is asserted
// identical to the live page. This is what makes "lower and nr_records are
// derivable by replaying a page's UNDO_WRITEs in LSN order" a fact rather
// than a claim - no undo-page-header record type is needed because of it.
TEST_F(UndoLogTest, APageRebuiltFromItsRecordsAloneMatchesTheLivePage) {
    const std::vector<std::byte> image(500, std::byte{0x33});
    std::uint64_t last = kNoUndoPtr;
    for (int i = 0; i < 5; ++i) {
        auto ptr = log_->Append(50, Overwrite(41, last, 300, 2), image);
        ASSERT_TRUE(ptr.ok()) << ptr.status().message();
        last = ptr.value();
    }
    const PageId page_id = UndoPtrPageId(last);

    // Replay: PAGE_INIT formats, each UNDO_WRITE writes at its named
    // offset. Nothing else is consulted.
    std::array<std::byte, kPageSize> rebuilt{};
    std::vector<std::vector<std::byte>> storage;
    bool initialized = false;
    for (const wal::DecodedRecord& record : DeviceRecords(storage)) {
        if (record.header.page_id != page_id) continue;
        if (record.type() == wal::RecordType::kPageInit) {
            auto init = wal::DecodePageInit(record.payload);
            ASSERT_TRUE(init.ok());
            ASSERT_EQ(init.value().page_type, static_cast<std::uint8_t>(PageType::kUndo));
            ASSERT_TRUE(FormatUndoPage(std::span<std::byte, kPageSize>(rebuilt),
                                       record.header.txn_id, kInvalidPageId)
                            .ok());
            initialized = true;
            continue;
        }
        if (record.type() != wal::RecordType::kUndoWrite) continue;
        ASSERT_TRUE(initialized) << "an UNDO_WRITE arrived before its page's PAGE_INIT";
        auto write = wal::DecodeUndoWrite(record.payload);
        ASSERT_TRUE(write.ok());

        // Everything comes off the log now: the two chain links from the
        // payload's fields, the target and the type from the record's
        // tail. This block used to *fabricate* target_page_id, target_slot
        // and type, because the log did not carry them - and that
        // fabrication was the gap RC03 found, sitting in plain sight in a
        // passing test. Reading them back is what makes this a rebuild
        // rather than a reconstruction with the answer supplied.
        auto tail = DecodeUndoRecordTail(write.value().tail);
        ASSERT_TRUE(tail.ok()) << tail.status().message();

        UndoRecordFields fields = tail.value().fields;
        fields.prior_trx_id = write.value().fields.prior_trx_id;
        fields.prior_undo_ptr = write.value().fields.prior_undo_ptr;
        EXPECT_EQ(fields.target_page_id, 300u);
        EXPECT_EQ(fields.target_slot, 2u);
        EXPECT_EQ(fields.type, static_cast<std::uint8_t>(UndoRecordType::kOverwrite));

        ASSERT_TRUE(UndoPageWriteAt(std::span<std::byte, kPageSize>(rebuilt),
                                    write.value().fields.offset, fields, tail.value().image)
                        .ok());
    }
    ASSERT_TRUE(initialized);

    auto live = store_->Get(page_id);
    ASSERT_TRUE(live.ok());

    // The bodies must match byte for byte: lower and nr_records included,
    // which is the whole claim. The common page header is excluded because
    // page_lsn and the checksum are properties of the log, not of the
    // records - a rebuilt page has never been written to.
    EXPECT_EQ(std::memcmp(rebuilt.data() + storage::kPageBodyOffset,
                          live.value().bytes().data() + storage::kPageBodyOffset,
                          kPageSize - storage::kPageBodyOffset),
              0);

    const UndoPageHeaderFields rh =
        ReadUndoPageHeader(std::span<const std::byte, kPageSize>(rebuilt));
    const UndoPageHeaderFields lh =
        ReadUndoPageHeader(std::span<const std::byte, kPageSize>(live.value().bytes()));
    EXPECT_EQ(rh.lower, lh.lower);
    EXPECT_EQ(rh.nr_records, lh.nr_records);
}

// An UndoLog built without a WalManager mutates pages and logs nothing -
// the unlogged path every pre-existing socket-free test runs on.
TEST_F(UndoLogTest, AnUnloggedLogStillAppendsAndReads) {
    UndoLog unlogged(*store_, /*wal=*/nullptr);
    auto ptr = unlogged.Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("before"));
    ASSERT_TRUE(ptr.ok()) << ptr.status().message();

    auto version = unlogged.Read(ptr.value());
    ASSERT_TRUE(version.ok());
    EXPECT_EQ(StringOf(version.value().image), "before");
}

// ---- The purge (docs/inflight/in-progress/workplan-undo-purge.md, D1-D3) -----------------------

// A page the horizon has not passed is reused once the settled source says
// every reader is past its writers, and the source is asked about each writer
// of the page and of no other.
TEST_F(UndoLogTest, GrowthReusesAPageWhoseWritersAreSettledBelowNoHorizon) {
    std::vector<std::uint64_t> asked;
    UndoWriters answer = UndoWriters::kOpen;
    log_->SetHorizonSource([] { return std::uint64_t{0}; });
    log_->SetSettledSource([&](std::span<const std::uint64_t> writers) {
        if (writers.front() != 50) return UndoWriters::kOpen;
        asked.assign(writers.begin(), writers.end());
        return answer;
    });
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    const auto append = [&](std::uint64_t writer) {
        auto ptr = log_->Append(writer, Overwrite(41, kNoUndoPtr, 300, 2), image);
        EXPECT_TRUE(ptr.ok()) << ptr.status().message();
        return ptr.ok() ? UndoPtrPageId(ptr.value()) : kInvalidPageId;
    };

    // The first page: 50, 52, 50, 51, so a repeated writer is kept once.
    const PageId page_a = append(50);
    append(52);
    append(50);
    append(51);
    for (int i = 0; i < 4; ++i) append(61);
    EXPECT_TRUE(asked.empty()) << "the tail is never asked about";
    // The third page's growth asks, is told no, and allocates.
    for (int i = 0; i < 4; ++i) append(62);
    EXPECT_EQ(asked, (std::vector<std::uint64_t>{50, 52, 51}));
    EXPECT_EQ(log_->PagesRecycled(), 0u);
    EXPECT_EQ(log_->LivePages(), 3u);

    answer = UndoWriters::kSettled;
    EXPECT_EQ(append(63), page_a);
    EXPECT_EQ(log_->PagesRecycled(), 1u);
}

// A page a rolled-back writer wrote waits for the horizon and holds no page
// behind it.
TEST_F(UndoLogTest, ARolledBackWritersPageWaitsForTheHorizonAndBlocksNoOther) {
    std::uint64_t horizon = 0;
    log_->SetHorizonSource([&horizon] { return horizon; });
    log_->SetSettledSource([](std::span<const std::uint64_t> writers) {
        if (writers.front() == 50) return UndoWriters::kRolledBack;
        return writers.front() == 51 ? UndoWriters::kSettled : UndoWriters::kOpen;
    });
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    const auto fill = [&](std::uint64_t writer) {
        PageId page = kInvalidPageId;
        for (int i = 0; i < 4; ++i) {
            auto ptr = log_->Append(writer, Overwrite(41, kNoUndoPtr, 300, 2), image);
            EXPECT_TRUE(ptr.ok()) << ptr.status().message();
            if (ptr.ok()) page = UndoPtrPageId(ptr.value());
        }
        return page;
    };

    // The source is asked about 50's page first, at 52's growth or before.
    const PageId rolled_back = fill(50);
    const PageId settled = fill(51);
    EXPECT_NE(fill(52), rolled_back) << "a rolled-back writer's page was reused above the horizon";
    EXPECT_EQ(fill(53), settled);
    EXPECT_EQ(log_->LivePages(), 3u) << "a page waiting for the horizon is still counted";
    std::vector<PageId> owned;
    log_->AppendOwnedPages(owned);
    EXPECT_NE(std::find(owned.begin(), owned.end(), rolled_back), owned.end());

    horizon = 51;
    EXPECT_EQ(fill(54), rolled_back);
}

// Growth is the trigger and the recycle list feeds the allocation: once
// the horizon passes a page's newest writer, the next growth reuses that
// page instead of taking a fresh one, and the chain length plateaus.
TEST_F(UndoLogTest, GrowthRecyclesASettledPageInsteadOfAllocatingANewOne) {
    std::uint64_t horizon = 0;
    log_->SetHorizonSource([&horizon] { return horizon; });

    // Exactly four records per page, so growth points are deterministic.
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});

    // Page A fills with writer 50; the fifth append grows into page B
    // while nothing is settled (horizon 0), so B is a fresh page.
    PageId page_a = kInvalidPageId;
    for (int i = 0; i < 4; ++i) {
        auto ptr = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), image);
        ASSERT_TRUE(ptr.ok()) << ptr.status().message();
        page_a = UndoPtrPageId(ptr.value());
    }
    auto first_on_b = log_->Append(61, Overwrite(41, kNoUndoPtr, 300, 2), image);
    ASSERT_TRUE(first_on_b.ok());
    const PageId page_b = UndoPtrPageId(first_on_b.value());
    ASSERT_NE(page_a, page_b);
    EXPECT_EQ(log_->LivePages(), 2u);
    EXPECT_EQ(log_->PagesRecycled(), 0u);

    // The horizon passes page A's newest writer (50 < 60) but not page
    // B's (61). Fill B; the next growth must reuse A, not allocate.
    horizon = 60;
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(log_->Append(61, Overwrite(41, kNoUndoPtr, 300, 2), image).ok());
    }
    auto reused = log_->Append(61, Overwrite(41, kNoUndoPtr, 300, 2), image);
    ASSERT_TRUE(reused.ok());
    EXPECT_EQ(UndoPtrPageId(reused.value()), page_a)
        << "growth allocated a fresh page while a settled one sat on the recycle list";
    EXPECT_EQ(log_->PagesRecycled(), 1u);
    EXPECT_EQ(log_->LivePages(), 2u) << "the chain must plateau, not grow";

    // And the reused page serves reads of its new records.
    EXPECT_EQ(log_->Read(reused.value()).value().image.size(), image.size());
}

// **A recycled page that owes an image logs its PAGE_INIT and no image**, and
// a tear of its next write heals from that PAGE_INIT alone: redo started at
// the record, with nothing of the page below it in range, rebuilds its records
// byte for byte. (`first_trx_id` and `prev_page_id` are diagnostics no
// PAGE_INIT carries, for any undo page.)
TEST_F(UndoLogTest, ARecycledPagesPageInitStandsForTheImageItOwes) {
    std::uint64_t horizon = 0;
    log_->SetHorizonSource([&horizon] { return horizon; });
    store_->EnableFetchImages(true);
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    PageId page_a = kInvalidPageId;
    for (int i = 0; i < 8; ++i) {  // A with writer 50, then B with writer 61
        auto ptr = log_->Append(i < 4 ? 50 : 61, Overwrite(41, kNoUndoPtr, 300, 2), image);
        ASSERT_TRUE(ptr.ok()) << ptr.status().message();
        if (i == 0) page_a = UndoPtrPageId(ptr.value());
    }
    ASSERT_TRUE(store_->Sync().ok());  // the copy: A owes an image
    horizon = 60;
    const wal::Lsn before = wal_->appended_lsn();
    const std::vector<std::byte> fresh(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x33});
    auto reused = log_->Append(62, Overwrite(41, kNoUndoPtr, 300, 2), fresh);
    ASSERT_TRUE(reused.ok()) << reused.status().message();
    ASSERT_EQ(UndoPtrPageId(reused.value()), page_a);
    EXPECT_EQ(log_->PagesRecycled(), 1u);

    std::vector<std::vector<std::byte>> storage;
    wal::Lsn init_lsn = 0;
    for (const wal::DecodedRecord& record : DeviceRecords(storage)) {
        if (record.header.lsn < before || record.header.page_id != page_a) continue;
        if (init_lsn == 0) {
            ASSERT_EQ(record.type(), wal::RecordType::kPageInit)
                << "the recycled page's first record is " << wal::RecordTypeName(record.type());
            init_lsn = record.header.lsn;
        }
    }
    ASSERT_NE(init_lsn, 0u);
    // The PAGE_INIT is in the range of every anchor taken while the page is
    // dirty: the page's recLSN is that record.
    bool listed = false;
    for (const auto& [page_id, rec_lsn] : store_->DirtyPagesWithRecLsn()) {
        if (page_id != page_a) continue;
        listed = true;
        EXPECT_EQ(rec_lsn, init_lsn);
    }
    EXPECT_TRUE(listed);

    // The write after the recycle, torn on the device.
    ASSERT_TRUE(store_->Sync().ok());
    std::array<std::byte, kPageSize> live{};
    ASSERT_TRUE(device_->ReadPage(page_a, std::span<std::byte, kPageSize>(live)).ok());
    std::array<std::byte, kPageSize> torn = live;
    std::memset(torn.data() + kPageSize / 2, 0x77, kPageSize / 2);
    ASSERT_TRUE(device_->WritePage(page_a, std::span<const std::byte, kPageSize>(torn)).ok());
    log_.reset();
    store_.reset();

    auto store = storage::DevicePageStore::Open(*device_, storage::FrameCapacity{4096},
                                                kFirstUserPageId);
    ASSERT_TRUE(store.ok()) << store.status().message();
    ASSERT_EQ(store.value()->Get(page_a).status().code(), StatusCode::kCorruption)
        << "the page is not torn";
    wal::AnalysisResult analysis;
    analysis.redo_start_lsn = init_lsn;
    analysis.end_lsn = wal_->appended_lsn();
    auto redone = wal::Redo(*log_device_, 0, *store.value(), analysis);
    ASSERT_TRUE(redone.ok()) << redone.status().message();
    EXPECT_EQ(redone.value().pages_healed, 1u);
    ASSERT_TRUE(store.value()->Sync().ok());
    std::array<std::byte, kPageSize> healed{};
    ASSERT_TRUE(device_->ReadPage(page_a, std::span<std::byte, kPageSize>(healed)).ok());
    EXPECT_EQ(std::memcmp(healed.data() + kUndoRecordsOffset, live.data() + kUndoRecordsOffset,
                          kPageSize - kUndoRecordsOffset),
              0);
    const auto header = [](const std::array<std::byte, kPageSize>& page) {
        return ReadUndoPageHeader(std::span<const std::byte, kPageSize>(page));
    };
    EXPECT_EQ(header(healed).lower, header(live).lower);
    EXPECT_EQ(header(healed).nr_records, header(live).nr_records);
}

// The tail is never taken, however settled: its free space is what the
// next append writes into. A one-page log therefore always grows.
TEST_F(UndoLogTest, TheTailIsNeverRecycledEvenWhenSettled) {
    log_->SetHorizonSource([] { return std::uint64_t{1000}; });
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(log_->Append(10, Overwrite(9, kNoUndoPtr, 300, 2), image).ok());
    }
    // Everything is below the horizon, but the only page is the tail - so
    // this growth allocates rather than reuses.
    ASSERT_TRUE(log_->Append(10, Overwrite(9, kNoUndoPtr, 300, 2), image).ok());
    EXPECT_EQ(log_->LivePages(), 2u);
    EXPECT_EQ(log_->PagesRecycled(), 0u);
}

// A page whose newest writer has not cleared the horizon holds its place;
// the horizon moving is what frees it, at the next growth.
TEST_F(UndoLogTest, AnUnsettledPageHoldsUntilTheHorizonPassesIt) {
    std::uint64_t horizon = 10;  // below every writer here
    log_->SetHorizonSource([&horizon] { return horizon; });
    const std::vector<std::byte> image(kUndoPageCapacity / 4 - kUndoRecordHeaderSize,
                                       std::byte{0x5A});
    for (int i = 0; i < 9; ++i) {  // three pages: 4 + 4 + 1
        ASSERT_TRUE(log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), image).ok());
    }
    EXPECT_EQ(log_->LivePages(), 3u);
    EXPECT_EQ(log_->PagesRecycled(), 0u) << "an unsettled page was recycled";

    horizon = 100;
    for (int i = 0; i < 4; ++i) {  // fill the tail; the next growth reclaims
        ASSERT_TRUE(log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), image).ok());
    }
    // Exact, not bounded (review S4): the growth reclaims both settled
    // pages onto the recycle list and reuses exactly one of them, so a
    // purge that took too much and one that took too little both fail.
    EXPECT_EQ(log_->PagesRecycled(), 1u);
    EXPECT_EQ(log_->LivePages(), 2u);
}

// A finished transaction releases nothing *itself*, and there is no longer
// an API that could pretend otherwise: its records stay readable through
// any tuple's undo_ptr, and the page it wrote to goes on serving the next
// transaction (txn.md section 6). What frees that page later is the
// horizon passing it, above - never the transaction ending.
TEST_F(UndoLogTest, AFinishedTransactionsRecordsStayReadableAndItsPageStaysInUse) {
    auto old = log_->Append(50, Overwrite(41, kNoUndoPtr, 300, 2), BytesOf("before"));
    ASSERT_TRUE(old.ok());

    auto next = log_->Append(51, Overwrite(50, old.value(), 300, 2), BytesOf("after"));
    ASSERT_TRUE(next.ok());
    EXPECT_EQ(UndoPtrPageId(next.value()), UndoPtrPageId(old.value()));

    auto version = log_->Read(old.value());
    ASSERT_TRUE(version.ok());
    EXPECT_EQ(StringOf(version.value().image), "before");
}

}  // namespace
}  // namespace kds::txn
