#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/wal/file_log_device.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stream.hpp"

// DY's device half (`instructions/v3.2.0/workorder-dy-segment-roll-off-the-latch.md`
// §7, P0 and P3; DY-R5): a segment built ahead with its header is entered
// into the run under no name a mount adopts, and the first sync after that
// names it - after its `fdatasync`s, in ascending order, each name durable
// before the next. Three groups:
//
//   - the model: `MemoryLogDevice` answers as the contract says, and each of
//     its crashes drops an unnamed segment whole;
//   - the file device: the same answers over real names, with a process
//     kill modelled as it is - the device dropped unsynced and the directory
//     opened again, the page cache whole;
//   - the mount: a stream opened over each state P3's table lists resumes
//     where the table says, and never reads a record out of an unnamed
//     segment.
//
// No roll calls the adoption yet (DY-S1): the cells drive the switch by
// hand, in the order P0.2 fixes - the seal's write, then the adoption.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegment = kMinSegmentSize;

std::vector<std::byte> Header(std::uint64_t segment_no, std::uint64_t segment_size = kSegment) {
    SegmentHeaderFields fields{};
    fields.magic = kSegmentMagic;
    fields.format_version = kSegmentFormatVersion;
    fields.core_id = 0;
    fields.segment_no = segment_no;
    fields.start_lsn = segment_no * segment_size;
    std::vector<std::byte> block(kSegmentHeaderSize);
    EXPECT_TRUE(EncodeSegmentHeader(block, fields).ok());
    return block;
}

// One record placed where a stream would place the first of `segment_no`.
std::vector<std::byte> FirstRecordOf(std::uint64_t segment_no, std::uint8_t seed) {
    const std::vector<std::byte> payload(200, static_cast<std::byte>(seed));
    std::vector<std::byte> out(EncodedRecordSize(payload.size()));
    const RecordSpec spec{RecordType::kHeapInsert, /*txn_id=*/7, /*page_id=*/11, 0};
    EXPECT_TRUE(
        EncodeRecord(out, spec, segment_no * kSegment + kSegmentHeaderSize, payload).ok());
    return out;
}

std::vector<std::byte> Bytes(std::size_t n, std::uint8_t value) {
    return std::vector<std::byte>(n, static_cast<std::byte>(value));
}

std::unique_ptr<MemoryLogDevice> Memory() {
    auto created = MemoryLogDevice::Create(kSegment);
    EXPECT_TRUE(created.ok());
    return std::move(created.value());
}

bool Has(const MemoryLogDevice& device, MemoryLogDevice::OpKind kind, std::uint64_t segment_no) {
    for (const auto& entry : device.trace()) {
        if (entry.kind == kind && entry.segment_no == segment_no) return true;
    }
    return false;
}

// ---- The model -------------------------------------------------------------

TEST(SegmentAdoptModelTest, APreparedSegmentIsEnteredWithNoCreationAndNamedByTheNextSync) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);

    EXPECT_EQ(device->end_segment(), 2u);
    EXPECT_EQ(device->named_end(), 1u);
    EXPECT_EQ(device->stats().segments_created, 1u);
    EXPECT_EQ(device->stats().segments_adopted, 1u);
    // Written and read like any other, its header there before any sync.
    std::vector<std::byte> header(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(1, 0, header).ok());
    EXPECT_EQ(header, Header(1));
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(64, 0x5A)).ok());

    ASSERT_TRUE(device->Sync().ok());
    EXPECT_EQ(device->named_end(), 2u);
    EXPECT_EQ(device->stats().segments_named, 1u);
    EXPECT_TRUE(Has(*device, MemoryLogDevice::OpKind::kAdopt, 1));
    EXPECT_TRUE(Has(*device, MemoryLogDevice::OpKind::kName, 1));
    // Named, it survives the power cut with what the sync covered.
    device->Crash();
    EXPECT_EQ(device->end_segment(), 2u);
    std::vector<std::byte> back(64);
    ASSERT_TRUE(device->ReadAt(1, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(64, 0x5A));
}

TEST(SegmentAdoptModelTest, AnAdoptionWithoutItsBodyOrWithAnotherHeaderChangesNothing) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    EXPECT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kNotReady)
        << "nothing was built ahead";

    device->PrepareSegment(1, Header(1));
    EXPECT_EQ(device->AdoptPrepared(1, Header(2)), Adoption::kNotReady)
        << "the body carries another header";
    EXPECT_EQ(device->end_segment(), 1u);

    device->SetPrepareAhead(false);
    EXPECT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kNotReady)
        << "prepare-ahead off drops the body";
    device->PrepareSegment(1, Header(1));
    EXPECT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kNotReady);
    // The creating roll's path is untouched.
    ASSERT_TRUE(device->CreateSegment(1, Header(1)).ok());
    EXPECT_EQ(device->named_end(), 2u);
}

// DY-Q7 (a): a third adoption is refused, so the caller's roll is the
// creating one, whose sync names.
TEST(SegmentAdoptModelTest, NoMoreThanTheBoundOfSegmentsWaitForAName) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    for (std::uint64_t s = 1; s <= kMaxUnnamedSegments; ++s) {
        device->PrepareSegment(s, Header(s));
        ASSERT_EQ(device->AdoptPrepared(s, Header(s)), Adoption::kEntered) << s;
    }
    const std::uint64_t next = kMaxUnnamedSegments + 1;
    device->PrepareSegment(next, Header(next));
    EXPECT_EQ(device->AdoptPrepared(next, Header(next)), Adoption::kAtBound);
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_EQ(device->named_end(), next);
    device->PrepareSegment(next, Header(next));
    EXPECT_EQ(device->AdoptPrepared(next, Header(next)), Adoption::kEntered);
}

TEST(SegmentAdoptModelTest, ACreationAndADetachAreRefusedWhileASegmentIsUnnamed) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    ASSERT_TRUE(device->CreateSegment(1, Header(1)).ok());
    device->PrepareSegment(2, Header(2));
    ASSERT_EQ(device->AdoptPrepared(2, Header(2)), Adoption::kEntered);
    device->PrepareSegment(3, Header(3));
    ASSERT_EQ(device->AdoptPrepared(3, Header(3)), Adoption::kEntered);

    EXPECT_EQ(device->CreateSegment(4, Header(4)).code(), StatusCode::kInvalidArgument);
    // Below the first unnamed segment a detach is the contract's; at it, it
    // is the named run's end; past it, refused.
    EXPECT_EQ(device->DetachBelow(3).code(), StatusCode::kInvalidArgument);
    EXPECT_TRUE(device->DetachBelow(2).ok());
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_TRUE(device->CreateSegment(4, Header(4)).ok());
    EXPECT_TRUE(device->DetachBelow(3).ok());
}

TEST(SegmentAdoptModelTest, APowerCutBeforeTheNamingSyncEndsTheRunAtTheLastNamedSegment) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Bytes(32, 0x11)).ok());
    ASSERT_TRUE(device->Sync().ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize + 32, Bytes(32, 0x22)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(32, 0x33)).ok());

    device->Crash();
    EXPECT_EQ(device->end_segment(), 1u);
    EXPECT_EQ(device->named_end(), 1u);
    std::vector<std::byte> back(64);
    ASSERT_TRUE(device->ReadAt(0, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(std::vector<std::byte>(back.begin(), back.begin() + 32), Bytes(32, 0x11));
    EXPECT_EQ(std::vector<std::byte>(back.begin() + 32, back.end()), Bytes(32, 0x00));
    // The number is free again: nothing of the lost segment is in the way.
    device->PrepareSegment(1, Header(1));
    EXPECT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);
    std::vector<std::byte> fresh(32);
    ASSERT_TRUE(device->ReadAt(1, kSegmentHeaderSize, fresh).ok());
    EXPECT_EQ(fresh, Bytes(32, 0x00));
}

// DY-Q6 (a): what a process kill loses. Every write handed to the device is
// in the page cache and survives - but for an unnamed segment's, which are
// in a file no mount reads.
TEST(SegmentAdoptModelTest, AKillKeepsEveryWriteButAnUnnamedSegments) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Bytes(32, 0x22)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(32, 0x33)).ok());
    EXPECT_EQ(device->UnsyncedBytes(), 32u) << "the unnamed segment's are no cut point";

    device->Crash(MemoryLogDevice::kKeepEverything);
    EXPECT_EQ(device->end_segment(), 1u);
    std::vector<std::byte> back(32);
    ASSERT_TRUE(device->ReadAt(0, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(32, 0x22));
}

TEST(SegmentAdoptModelTest, ACutAfterTheWritesAndBeforeTheFirstNameKeepsTheWritesAndNoName) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Bytes(32, 0x22)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(32, 0x33)).ok());

    device->CutNextNamingSync(0);
    EXPECT_EQ(device->Sync().code(), StatusCode::kIoError);
    EXPECT_EQ(device->stats().injections_fired, 1u);
    EXPECT_FALSE(device->WriteAt(0, kSegmentHeaderSize + 32, Bytes(8, 0x44)).ok())
        << "the power is lost";

    device->Crash();
    EXPECT_EQ(device->end_segment(), 1u);
    std::vector<std::byte> back(32);
    ASSERT_TRUE(device->ReadAt(0, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(32, 0x22)) << "its fdatasync had returned";
}

TEST(SegmentAdoptModelTest, ACutBetweenTwoNamesKeepsTheLowerNameAlone) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(32, 0x33)).ok());
    device->PrepareSegment(2, Header(2));
    ASSERT_EQ(device->AdoptPrepared(2, Header(2)), Adoption::kEntered);
    ASSERT_TRUE(device->WriteAt(2, kSegmentHeaderSize, Bytes(32, 0x44)).ok());

    device->CutNextNamingSync(1);
    EXPECT_FALSE(device->Sync().ok());
    device->Crash();
    EXPECT_EQ(device->end_segment(), 2u);
    EXPECT_EQ(device->named_end(), 2u);
    std::vector<std::byte> back(32);
    ASSERT_TRUE(device->ReadAt(1, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(32, 0x33));
}

TEST(SegmentAdoptModelTest, AFailedSyncNamesNothingAndTheNextOneNames) {
    auto device = Memory();
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kEntered);
    device->FailNextSync(Status::IoError("injected"));
    EXPECT_FALSE(device->Sync().ok());
    EXPECT_EQ(device->named_end(), 1u);
    // An armed cut waits for a sync that has something to name, which this
    // one is.
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_EQ(device->named_end(), 2u);
    device->CutNextNamingSync(0);
    EXPECT_TRUE(device->Sync().ok()) << "nothing to name: the cut stays armed";
    EXPECT_EQ(device->stats().injections_fired, 1u) << "the failed sync's alone";
}

// ---- The file device -------------------------------------------------------

bool Eventually(const std::function<bool()>& done) {
    for (int i = 0; i < 4000; ++i) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

class SegmentAdoptFileTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        dir_ = (std::filesystem::temp_directory_path() /
                ("kds_segment_adopt_" + std::string(info->name()) + "_" +
                 std::to_string(::getpid())))
                   .string();
        std::filesystem::remove_all(dir_);
    }
    void TearDown() override { std::filesystem::remove_all(dir_); }

    std::unique_ptr<FileLogDevice> Open() {
        auto opened = FileLogDevice::Open(dir_, 0, kSegment);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        return opened.ok() ? std::move(opened.value()) : nullptr;
    }
    // Builds `segment_no` ahead with its header and enters it.
    void Adopt(FileLogDevice& device, std::uint64_t segment_no) {
        device.PrepareSegment(segment_no, Header(segment_no));
        ASSERT_TRUE(
            Eventually([&] { return device.PreparedSegmentForTest() == segment_no; }));
        ASSERT_EQ(device.AdoptPrepared(segment_no, Header(segment_no)), Adoption::kEntered)
            << segment_no;
    }
    bool Named(std::uint64_t segment_no) const {
        return std::filesystem::exists(dir_ + "/" + FileLogDevice::SegmentFileName(0, segment_no));
    }
    bool Temporary(std::uint64_t segment_no) const {
        return std::filesystem::exists(dir_ + "/" +
                                       FileLogDevice::SegmentFileName(0, segment_no) + ".tmp");
    }

    std::string dir_;
};

TEST_F(SegmentAdoptFileTest, AnAdoptedSegmentKeepsItsTemporaryNameUntilASyncNamesIt) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);

    EXPECT_EQ(device->end_segment(), 2u);
    EXPECT_EQ(device->named_end(), 1u);
    EXPECT_FALSE(Named(1));
    EXPECT_TRUE(Temporary(1));
    std::vector<std::byte> header(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(1, 0, header).ok());
    EXPECT_EQ(header, Header(1)) << "the preparer wrote it";
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(64, 0x5A)).ok());

    DeviceSyncTiming timing;
    ASSERT_TRUE(device->SyncTimed(timing).ok());
    EXPECT_EQ(timing.named, 1u);
    EXPECT_EQ(device->named_end(), 2u);
    EXPECT_TRUE(Named(1));
    EXPECT_FALSE(Temporary(1));
    // The descriptor is the same file: the write made before the name reads
    // back after it, here and through a new open.
    device.reset();
    auto again = Open();
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(again->end_segment(), 2u);
    std::vector<std::byte> back(64);
    ASSERT_TRUE(again->ReadAt(1, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(64, 0x5A));
}

// FX-S3's condition on lemma C: the names are not behind ET's skip of a
// clean segment.
TEST_F(SegmentAdoptFileTest, ASyncThatFindsEverySegmentCleanStillNames) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);
    DeviceSyncTiming timing;
    ASSERT_TRUE(device->SyncTimed(timing).ok());
    EXPECT_EQ(timing.segments, 2u);
    EXPECT_EQ(timing.synced, 0u) << "nothing was written since either was synced";
    EXPECT_EQ(timing.named, 1u);
    EXPECT_TRUE(Named(1));

    DeviceSyncTiming none;
    ASSERT_TRUE(device->SyncTimed(none).ok());
    EXPECT_EQ(none.named, 0u);
    EXPECT_EQ(none.name_ns, 0u) << "a sync with nothing to name renames and syncs no directory";
}

// DY-Q6 (a) on real names: the process dies between the switch and the
// first sync after it. The mount's run ends at the last named segment, with
// every write it was handed, and the temporary file is a leftover the next
// creation of that number removes - its records never read.
TEST_F(SegmentAdoptFileTest, AKillBeforeTheNamingSyncLeavesTheRunAtTheLastNamedSegment) {
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
        ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Bytes(64, 0x22)).ok());
        Adopt(*device, 1);
        ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, FirstRecordOf(1, 0x33)).ok());
    }
    EXPECT_FALSE(Named(1));
    EXPECT_TRUE(Temporary(1));

    auto device = Open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->end_segment(), 1u);
    EXPECT_EQ(device->named_end(), 1u);
    std::vector<std::byte> back(64);
    ASSERT_TRUE(device->ReadAt(0, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(64, 0x22));

    ASSERT_TRUE(device->CreateSegment(1, Header(1)).ok());
    std::vector<std::byte> fresh(256);
    ASSERT_TRUE(device->ReadAt(1, kSegmentHeaderSize, fresh).ok());
    EXPECT_EQ(fresh, Bytes(256, 0x00)) << "the lost run's record is not in the new segment";
}

// A sync seam and a name seam: EIO at the segment `context` names.
int FailAt(void* context, std::uint64_t segment_no) {
    return segment_no == *static_cast<std::uint64_t*>(context) ? EIO : 0;
}

// P3's rows two and three: the sync dies after its `fdatasync`s and before
// a name, and between two names.
TEST_F(SegmentAdoptFileTest, ASyncNamesInAscendingOrderAndAFailedNameStopsThere) {
    std::uint64_t fail_at = 2;
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
        Adopt(*device, 1);
        ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(64, 0x33)).ok());
        Adopt(*device, 2);
        ASSERT_TRUE(device->WriteAt(2, kSegmentHeaderSize, Bytes(64, 0x44)).ok());
        device->SetNameSeamForTest(&FailAt, &fail_at);

        DeviceSyncTiming timing;
        EXPECT_FALSE(device->SyncTimed(timing).ok());
        EXPECT_EQ(timing.synced, 2u) << "both were written and synced before any name";
        EXPECT_EQ(timing.named, 1u);
        EXPECT_EQ(device->named_end(), 2u);
        EXPECT_TRUE(Named(1));
        EXPECT_FALSE(Named(2));
    }
    auto device = Open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->end_segment(), 2u) << "no gap: the higher name was never given";
    std::vector<std::byte> back(64);
    ASSERT_TRUE(device->ReadAt(1, kSegmentHeaderSize, back).ok());
    EXPECT_EQ(back, Bytes(64, 0x33));
}

TEST_F(SegmentAdoptFileTest, ASyncThatFailsBeforeItsFirstNameGivesNone) {
    std::uint64_t fail_at = 1;
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);
    Adopt(*device, 2);
    device->SetNameSeamForTest(&FailAt, &fail_at);
    EXPECT_FALSE(device->Sync().ok());
    EXPECT_EQ(device->named_end(), 1u);
    EXPECT_FALSE(Named(1));
    EXPECT_FALSE(Named(2));
    // The seam gone, the next sync names both: a failed name is not sticky
    // in the device (the stream stops the log on it, `SyncDevice`).
    device->SetNameSeamForTest(nullptr, nullptr);
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_TRUE(Named(1));
    EXPECT_TRUE(Named(2));
}

// Lemma C's order on the device: no name before the pass returned.
TEST_F(SegmentAdoptFileTest, AFailedFdatasyncGivesNoName) {
    std::uint64_t fail_at = 0;
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Bytes(64, 0x22)).ok());  // the "seal"
    Adopt(*device, 1);
    device->SetSyncSeamForTest(&FailAt, &fail_at);
    EXPECT_FALSE(device->Sync().ok());
    EXPECT_FALSE(Named(1)) << "the segment before it is not durable";
    EXPECT_EQ(device->named_end(), 1u);
}

TEST_F(SegmentAdoptFileTest, NoMoreThanTheBoundOfSegmentsWaitForAName) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    for (std::uint64_t s = 1; s <= kMaxUnnamedSegments; ++s) Adopt(*device, s);
    const std::uint64_t next = kMaxUnnamedSegments + 1;
    device->PrepareSegment(next, Header(next));
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == next; }));
    EXPECT_EQ(device->AdoptPrepared(next, Header(next)), Adoption::kAtBound);
    EXPECT_EQ(device->end_segment(), next);
    // The creating roll's order: the sync names, then the creation takes
    // the body built ahead - header and all, with no second header write.
    EXPECT_EQ(device->CreateSegment(next, Header(next)).code(), StatusCode::kInvalidArgument);
    ASSERT_TRUE(device->Sync().ok());
    SegmentCreateTiming timing;
    ASSERT_TRUE(device->CreateSegmentTimed(next, Header(next), timing).ok());
    EXPECT_EQ(timing.body, BodyOutcome::kHit);
    EXPECT_EQ(timing.header_ns, 0u);
    EXPECT_TRUE(Named(next));
    std::vector<std::byte> header(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(next, 0, header).ok());
    EXPECT_EQ(header, Header(next));
}

TEST_F(SegmentAdoptFileTest, AnAdoptionNeedsTheBodyReadyAndItsOwnHeader) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    EXPECT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kNotReady) << "nothing built";

    // A body asked for without a header is the creation's, never adopted.
    device->PrepareSegment(1);
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 1; }));
    EXPECT_EQ(device->AdoptPrepared(1, Header(1)), Adoption::kNotReady);
    ASSERT_TRUE(device->CreateSegment(1, Header(1)).ok());

    // The body carries a header marked in its last byte.
    std::vector<std::byte> marked = Header(2);
    marked[kSegmentHeaderSize - 1] = std::byte{0x7F};
    device->PrepareSegment(2, marked);
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 2; }));
    EXPECT_EQ(device->AdoptPrepared(2, Header(2)), Adoption::kNotReady) << "another header";
    // A creation with another header than the body's drops the body, so no
    // byte of the other header stays.
    SegmentCreateTiming timing;
    ASSERT_TRUE(device->CreateSegmentTimed(2, Header(2), timing).ok());
    EXPECT_EQ(timing.body, BodyOutcome::kInline);
    std::vector<std::byte> block(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(2, 0, block).ok());
    EXPECT_EQ(block, Header(2));
}

// A build in progress holds what an adoption takes, and is waited out: the
// creating roll the caller would fall back to waits for the same build, and
// syncs besides.
TEST_F(SegmentAdoptFileTest, AnAdoptionWaitsOutABuildInProgress) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    device->PrepareSegment(1, Header(1));
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 1; }));

    std::unique_lock<std::mutex> building = device->HoldPrepareForTest();
    std::atomic<bool> answered{false};
    Adoption answer = Adoption::kNotReady;
    std::thread roll([&] {
        answer = device->AdoptPrepared(1, Header(1));
        answered.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(answered.load(std::memory_order_acquire)) << "it did not wait for the build";
    building.unlock();
    roll.join();
    EXPECT_EQ(answer, Adoption::kEntered);
    EXPECT_EQ(device->end_segment(), 2u);
}

// A body the preparer built without a header is not lost to the switch: a
// later ask for the same number with one adds it, and the adoption enters.
TEST_F(SegmentAdoptFileTest, ABodyBuiltWithoutAHeaderTakesTheOneALaterAskBrings) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    device->PrepareSegment(1);
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 1; }));
    device->PrepareSegment(1, Header(1));
    ASSERT_TRUE(Eventually(
        [&] { return device->AdoptPrepared(1, Header(1)) == Adoption::kEntered; }));
    std::vector<std::byte> header(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(1, 0, header).ok());
    EXPECT_EQ(header, Header(1));
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_TRUE(Named(1));
}

// Lemma C on a switch that lands inside a sync: the sync's pass loaded
// segment 1's count before the switch to segment 2 sealed it, so it has not
// made that seal durable and may not name segment 2. It names what its copy
// listed, and segment 2 is the next sync's.
struct AdoptInsideSync {
    FileLogDevice* device = nullptr;
    std::vector<std::byte> seal;
    std::vector<std::byte> header;
    Adoption answer = Adoption::kNotReady;
    bool done = false;
};
int AdoptAtTheFirstDirtySegment(void* context, std::uint64_t /*segment_no*/) {
    auto& state = *static_cast<AdoptInsideSync*>(context);
    if (state.done) return 0;
    state.done = true;
    // The roll's order: the seal of the segment it leaves, then the switch.
    EXPECT_TRUE(state.device->WriteAt(1, kSegmentHeaderSize + 64, state.seal).ok());
    state.answer = state.device->AdoptPrepared(2, state.header);
    return 0;
}
TEST_F(SegmentAdoptFileTest, ASegmentAdoptedWhileASyncRunsIsNamedByTheNextOne) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Bytes(64, 0x33)).ok());
    device->PrepareSegment(2, Header(2));
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 2; }));

    AdoptInsideSync state{device.get(), Bytes(64, 0x34), Header(2)};
    device->SetSyncSeamForTest(&AdoptAtTheFirstDirtySegment, &state);
    DeviceSyncTiming timing;
    ASSERT_TRUE(device->SyncTimed(timing).ok());
    ASSERT_EQ(state.answer, Adoption::kEntered);
    EXPECT_EQ(timing.segments, 2u) << "the copy was taken before the switch";
    EXPECT_EQ(timing.named, 1u);
    EXPECT_EQ(device->named_end(), 2u);
    EXPECT_TRUE(Named(1));
    EXPECT_FALSE(Named(2)) << "segment 1's seal is not known durable to this sync";
    EXPECT_TRUE(Temporary(2));

    device->SetSyncSeamForTest(nullptr, nullptr);
    DeviceSyncTiming next;
    ASSERT_TRUE(device->SyncTimed(next).ok());
    EXPECT_EQ(next.synced, 1u) << "the seal, written after the first pass loaded the count";
    EXPECT_EQ(next.named, 1u);
    EXPECT_TRUE(Named(2));
}

// Lemma C's other half: each name is durable before the next is given, and
// is counted given only once its directory sync returned.
struct NamingOrder {
    FileLogDevice* device = nullptr;
    std::uint64_t dir_syncs = 0;
    std::uint64_t fail_dir_sync_at = 0;  // the ordinal that fails; 0: none
    std::vector<std::uint64_t> dir_syncs_at_name;
    std::vector<std::uint64_t> named_end_at_name;
};
int CountDirSync(void* context, std::uint64_t) {
    auto& order = *static_cast<NamingOrder*>(context);
    return ++order.dir_syncs == order.fail_dir_sync_at ? EIO : 0;
}
int NoteName(void* context, std::uint64_t /*segment_no*/) {
    auto& order = *static_cast<NamingOrder*>(context);
    order.dir_syncs_at_name.push_back(order.dir_syncs);
    order.named_end_at_name.push_back(order.device->named_end());
    return 0;
}
TEST_F(SegmentAdoptFileTest, EachNameIsDurableBeforeTheNextIsGiven) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);
    Adopt(*device, 2);
    NamingOrder order{device.get()};
    device->SetDirSyncSeamForTest(&CountDirSync, &order);
    device->SetNameSeamForTest(&NoteName, &order);
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_EQ(order.dir_syncs_at_name, (std::vector<std::uint64_t>{0, 1}))
        << "segment 1's directory sync returned before segment 2's rename";
    EXPECT_EQ(order.named_end_at_name, (std::vector<std::uint64_t>{1, 2}));
    EXPECT_EQ(order.dir_syncs, 2u);
}

TEST_F(SegmentAdoptFileTest, ANameWhoseDirectorySyncFailedIsNotCountedGiven) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);
    Adopt(*device, 2);
    NamingOrder order{device.get()};
    order.fail_dir_sync_at = 1;
    device->SetDirSyncSeamForTest(&CountDirSync, &order);
    DeviceSyncTiming timing;
    EXPECT_FALSE(device->SyncTimed(timing).ok());
    EXPECT_EQ(timing.named, 0u);
    EXPECT_EQ(device->named_end(), 1u) << "the rename happened; its durability is unknown";
    EXPECT_FALSE(Named(2)) << "no name above one that is not known durable";
    // Sticky, as a directory sync's failure is: no later sync claims a name.
    device->SetDirSyncSeamForTest(nullptr, nullptr);
    EXPECT_FALSE(device->Sync().ok());
    EXPECT_EQ(device->named_end(), 1u);
}

TEST_F(SegmentAdoptFileTest, ADetachNeverPassesAnUnnamedSegment) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0, Header(0)).ok());
    Adopt(*device, 1);
    Adopt(*device, 2);
    EXPECT_EQ(device->DetachBelow(2).code(), StatusCode::kInvalidArgument);
    EXPECT_TRUE(device->DetachBelow(1).ok());
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_TRUE(device->DetachBelow(2).ok());
    ASSERT_TRUE(device->ReclaimDetached().ok());
    EXPECT_FALSE(Named(0));
    EXPECT_FALSE(Named(1));
    EXPECT_TRUE(Named(2));
}

// ---- The mount, at each of P3's cut points ---------------------------------
//
// Segment 0 holds records, the last of them unsynced, and is sealed; the
// switch enters segment 1 and one record is flushed into it. Then the cut.

class SegmentAdoptMountTest : public ::testing::Test {
protected:
    void SetUp() override {
        device_ = Memory();
        auto opened = WalStream::Open(device_.get());
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        const RecordSpec spec{RecordType::kHeapInsert, 7, 11, 0};
        const std::vector<std::byte> payload(300, std::byte{0x61});
        auto first = opened.value()->Append(spec, payload);
        ASSERT_TRUE(first.ok());
        ASSERT_TRUE(opened.value()->Sync().ok());
        synced_end_ = opened.value()->durable_lsn();
        auto second = opened.value()->Append(spec, payload);
        ASSERT_TRUE(second.ok());
        // The seal's write returns, and only then the switch (P0.2).
        ASSERT_TRUE(opened.value()->Seal().ok());
        Enter(1);
    }

    void Enter(std::uint64_t segment_no) {
        device_->PrepareSegment(segment_no, Header(segment_no));
        ASSERT_EQ(device_->AdoptPrepared(segment_no, Header(segment_no)), Adoption::kEntered);
        ASSERT_TRUE(
            device_->WriteAt(segment_no, kSegmentHeaderSize, FirstRecordOf(segment_no, 0x33)).ok());
    }

    // What a mount finds: the stream's resume point and the records a scan
    // from the start reads.
    struct Mounted {
        std::unique_ptr<WalStream> stream;
        std::uint64_t records = 0;
    };
    Mounted Mount() {
        Mounted m;
        auto opened = WalStream::Open(device_.get());
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        if (!opened.ok()) return m;
        m.stream = std::move(opened.value());
        auto scanned = ScanLogToEnd(*device_, 0, 0);
        EXPECT_TRUE(scanned.ok()) << scanned.status().message();
        if (scanned.ok()) m.records = scanned.value().records;
        return m;
    }

    std::unique_ptr<MemoryLogDevice> device_;
    Lsn synced_end_ = 0;
};

// Row 1, a power cut: nothing since the last sync is there, as after
// today's cut before a roll's sync.
TEST_F(SegmentAdoptMountTest, AfterTheSwitchAPowerCutLeavesTheLastSyncsLog) {
    device_->Crash();
    Mounted m = Mount();
    ASSERT_NE(m.stream, nullptr);
    EXPECT_EQ(device_->end_segment(), 1u);
    EXPECT_EQ(m.records, 1u);
    EXPECT_EQ(m.stream->append_lsn(), synced_end_);
    EXPECT_FALSE(m.stream->sealed());
}

// Row 1, a process kill: the sealed segment whole, the entered one gone.
// The next append rolls into a new segment 1, and the lost record is not
// read back as the stream.
TEST_F(SegmentAdoptMountTest, AfterTheSwitchAKillLeavesTheSealedSegmentAndNoRecordOfTheNext) {
    device_->Crash(MemoryLogDevice::kKeepEverything);
    Mounted m = Mount();
    ASSERT_NE(m.stream, nullptr);
    EXPECT_EQ(device_->end_segment(), 1u);
    EXPECT_EQ(m.records, 2u);
    // A sealed segment's end is its boundary (`log_scanner.hpp`): the next
    // append rolls.
    EXPECT_TRUE(m.stream->sealed());
    EXPECT_EQ(m.stream->append_lsn(), kSegment);
    EXPECT_EQ(m.stream->durable_lsn(), kSegment) << "the open synced what it scanned";

    const RecordSpec spec{RecordType::kHeapInsert, 9, 12, 0};
    auto appended = m.stream->Append(spec, std::vector<std::byte>(40, std::byte{0x77}));
    ASSERT_TRUE(appended.ok()) << appended.status().message();
    EXPECT_EQ(appended.value(), kSegment + kSegmentHeaderSize);
    ASSERT_TRUE(m.stream->Sync().ok());
    auto scanned = ScanLogToEnd(*device_, 0, 0);
    ASSERT_TRUE(scanned.ok());
    EXPECT_EQ(scanned.value().records, 3u) << "the two of segment 0 and the new one";
}

// Row 2: the sync's `fdatasync`s returned and no name was given.
TEST_F(SegmentAdoptMountTest, ACutAfterTheFdatasyncsIsTheKillsState) {
    device_->CutNextNamingSync(0);
    EXPECT_FALSE(device_->Sync().ok());
    device_->Crash();
    Mounted m = Mount();
    ASSERT_NE(m.stream, nullptr);
    EXPECT_EQ(device_->end_segment(), 1u);
    EXPECT_EQ(m.records, 2u);
    EXPECT_TRUE(m.stream->sealed());
    EXPECT_EQ(m.stream->append_lsn(), kSegment);
}

// Row 3: two segments unnamed at once, the cut between their names. The
// lower is named and sealed behind a durably sealed predecessor; the higher
// is gone, and no scan stops at a gap.
TEST_F(SegmentAdoptMountTest, ACutBetweenTwoNamesIsTheFirstRowOneSegmentOn) {
    // Segment 1 is sealed before segment 2 is entered, as a roll seals it.
    const Lsn pad_lsn = kSegment + kSegmentHeaderSize + FirstRecordOf(1, 0x33).size();
    std::vector<std::byte> pad(EncodedRecordSize(0));
    ASSERT_TRUE(
        EncodeRecord(pad, RecordSpec{RecordType::kPad, kNoTxnId, kInvalidPageId, 0}, pad_lsn, {})
            .ok());
    ASSERT_TRUE(device_->WriteAt(1, pad_lsn - kSegment, pad).ok());
    Enter(2);
    device_->CutNextNamingSync(1);
    EXPECT_FALSE(device_->Sync().ok());
    device_->Crash();
    Mounted m = Mount();
    ASSERT_NE(m.stream, nullptr);
    EXPECT_EQ(device_->end_segment(), 2u);
    EXPECT_EQ(m.records, 3u);
    EXPECT_TRUE(m.stream->sealed());
    EXPECT_EQ(m.stream->append_lsn(), 2 * kSegment);
}

// Row 4: the name is durable; the entered segment is a tail like any other.
TEST_F(SegmentAdoptMountTest, AfterTheNamingSyncTheEnteredSegmentIsTheTail) {
    ASSERT_TRUE(device_->Sync().ok());
    // More is flushed into it and lost with the cut.
    ASSERT_TRUE(device_
                    ->WriteAt(1, kSegmentHeaderSize + FirstRecordOf(1, 0x33).size(),
                              Bytes(64, 0x55))
                    .ok());
    device_->Crash();
    Mounted m = Mount();
    ASSERT_NE(m.stream, nullptr);
    EXPECT_EQ(device_->end_segment(), 2u);
    EXPECT_EQ(m.records, 3u);
    EXPECT_EQ(m.stream->append_lsn(),
              kSegment + kSegmentHeaderSize + FirstRecordOf(1, 0x33).size());
}

}  // namespace
}  // namespace kds::wal
