#include "kds/wal/file_log_device.hpp"

#include <dirent.h>
#include <dlfcn.h>
#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "descriptor_shortage.hpp"
#include "kds/wal/record.hpp"

// The on-disk half of the LogDevice contract. Every case that is not about
// files themselves is deliberately the same case memory_log_device_test.cpp
// asserts, because a simulator is only useful if it answers identically.

// `readdir` as this process's libraries call it, `std::filesystem` among
// them: passed through, until a cell arms it to fail on this thread after a
// count of entries. The one way to meet a listing that fails part-way.
namespace {
thread_local int g_readdir_left = -1;  // -1: not armed
}  // namespace
extern "C" struct dirent* readdir(DIR* dir) {
    using Readdir = struct dirent* (*)(DIR*);
    static const auto real = reinterpret_cast<Readdir>(::dlsym(RTLD_NEXT, "readdir"));
    if (g_readdir_left == 0) {
        errno = EIO;
        return nullptr;
    }
    if (g_readdir_left > 0) --g_readdir_left;
    return real(dir);
}

namespace kds::wal {
namespace {

// Small enough to keep the tests fast, big enough to hold the 4 KiB segment
// header plus records after it.
constexpr std::uint64_t kSmallSegment = 16384;

std::vector<std::byte> Pattern(std::size_t n, std::uint8_t seed) {
    std::vector<std::byte> bytes(n);
    for (std::size_t i = 0; i < n; ++i) {
        bytes[i] = static_cast<std::byte>((i + seed * 7u) & 0xFF);
    }
    return bytes;
}

class FileLogDeviceTest : public ::testing::Test {
protected:
    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        dir_ = (std::filesystem::temp_directory_path() /
                ("kds_file_log_device_" + std::string(info->name()) + "_" +
                 std::to_string(::getpid())))
                   .string();
        std::filesystem::remove_all(dir_);
    }

    void TearDown() override { std::filesystem::remove_all(dir_); }

    std::unique_ptr<FileLogDevice> OpenDevice(std::uint32_t core_id = 0,
                                              std::uint64_t segment_size = kSmallSegment) {
        auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, core_id, segment_size);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        return opened.ok() ? std::move(opened.value()) : nullptr;
    }

    std::string dir_;
};

TEST_F(FileLogDeviceTest, OpenCreatesTheDirectoryAndAdoptsNothing) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    EXPECT_TRUE(std::filesystem::is_directory(dir_));
    EXPECT_EQ(device->end_segment(), 0u);
    EXPECT_EQ(device->segment_size(), kSmallSegment);
    EXPECT_EQ(device->core_id(), 0u);
}

// AUDIT_001 17-1: a failed `increment` leaves the iterator at its end, so an
// error tested only inside the loop was never seen, and a directory read
// part-way opened as a shorter log.
TEST_F(FileLogDeviceTest, AListingThatFailsPartWayRefusesTheOpen) {
    {
        auto device = OpenDevice();
        ASSERT_NE(device, nullptr);
        for (std::uint64_t n = 0; n < 4; ++n) ASSERT_TRUE(device->CreateSegment(n).ok());
    }
    // ".", ".." and four segments: failed after each count of entries short
    // of the whole.
    for (int entries = 0; entries <= 6; ++entries) {
        g_readdir_left = entries;
        auto opened = FileLogDevice::OpenReadOnly(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment,
                                                  /*first_needed=*/0);
        g_readdir_left = -1;
        ASSERT_FALSE(opened.ok()) << "after " << entries << " entries it opened with "
                                  << opened.value()->end_segment() << " segments";
        EXPECT_EQ(opened.status().code(), StatusCode::kIoError) << opened.status().message();
        EXPECT_NE(opened.status().message().find("cannot scan directory"), std::string::npos)
            << opened.status().message();
    }
    auto whole = OpenDevice();
    ASSERT_NE(whole, nullptr);
    EXPECT_EQ(whole->end_segment(), 4u);
}

// AUDIT_001 17-3: the preparer's thread starts inside an append, so a process
// at its thread limit must lose the preparation and not the append.
TEST_F(FileLogDeviceTest, ARefusedPreparerThreadIsNoPreparation) {
    if (::geteuid() == 0) GTEST_SKIP() << "the limit does not bind root";
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());
    ::rlimit kept{};
    ASSERT_EQ(::getrlimit(RLIMIT_NPROC, &kept), 0);
    ::rlimit none = kept;
    none.rlim_cur = 0;
    ASSERT_EQ(::setrlimit(RLIMIT_NPROC, &none), 0);
    EXPECT_NO_THROW(device->PrepareSegment(1));
    ASSERT_EQ(::setrlimit(RLIMIT_NPROC, &kept), 0);
    EXPECT_TRUE(device->CreateSegment(1).ok()) << "the roll builds the body itself";
    device->PrepareSegment(2);  // and a later ask starts the thread
    EXPECT_TRUE(device->CreateSegment(2).ok());
}

TEST_F(FileLogDeviceTest, OpenRejectsZeroSegmentSize) {
    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, 0);
    ASSERT_FALSE(opened.ok());
    EXPECT_EQ(opened.status().code(), StatusCode::kInvalidArgument);
}

TEST_F(FileLogDeviceTest, SegmentFileIsNamedAndFullySizedAtCreation) {
    auto device = OpenDevice(3);
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    const std::string path = device->SegmentPath(0);
    EXPECT_EQ(std::filesystem::path(path).filename().string(), "wal-3-0.log");
    ASSERT_TRUE(std::filesystem::exists(path));
    // Full size up front, so an append cannot fail for space after its
    // record was already accepted.
    EXPECT_EQ(std::filesystem::file_size(path), kSmallSegment);
}

TEST_F(FileLogDeviceTest, SegmentsAreCreatedInOrder) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);

    EXPECT_EQ(device->CreateSegment(1).code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(device->end_segment(), 0u);
    // A rejected creation leaves no file behind.
    EXPECT_FALSE(std::filesystem::exists(device->SegmentPath(1)));

    ASSERT_TRUE(device->CreateSegment(0).ok());
    ASSERT_TRUE(device->CreateSegment(1).ok());
    EXPECT_EQ(device->end_segment(), 2u);
    EXPECT_EQ(device->CreateSegment(1).code(), StatusCode::kInvalidArgument);
}

TEST_F(FileLogDeviceTest, WriteThenReadRoundTrips) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    const std::vector<std::byte> written = Pattern(512, 3);
    ASSERT_TRUE(device->WriteAt(0, 64, written).ok());
    ASSERT_TRUE(device->Sync().ok());

    std::vector<std::byte> read(written.size());
    ASSERT_TRUE(device->ReadAt(0, 64, read).ok());
    EXPECT_EQ(read, written);
}

TEST_F(FileLogDeviceTest, NeverWrittenBytesReadAsZeroes) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    std::vector<std::byte> read(128, std::byte{0xAB});
    ASSERT_TRUE(device->ReadAt(0, 1024, read).ok());
    EXPECT_EQ(read, std::vector<std::byte>(128, std::byte{0}));
}

TEST_F(FileLogDeviceTest, RangesOutsideASegmentAreOutOfRange) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    std::vector<std::byte> buffer(16);
    EXPECT_EQ(device->WriteAt(1, 0, buffer).code(), StatusCode::kOutOfRange);
    EXPECT_EQ(device->ReadAt(1, 0, buffer).code(), StatusCode::kOutOfRange);
    EXPECT_EQ(device->WriteAt(0, kSmallSegment - 8, buffer).code(), StatusCode::kOutOfRange);
    EXPECT_EQ(device->ReadAt(0, kSmallSegment - 8, buffer).code(), StatusCode::kOutOfRange);
    EXPECT_EQ(device->WriteAt(0, UINT64_MAX - 4, buffer).code(), StatusCode::kOutOfRange);

    EXPECT_TRUE(device->WriteAt(0, kSmallSegment - buffer.size(), buffer).ok());
}

TEST_F(FileLogDeviceTest, ReopenAdoptsExistingSegmentsInOrder) {
    const std::vector<std::byte> written = Pattern(64, 5);
    {
        auto device = OpenDevice();
        ASSERT_NE(device, nullptr);
        ASSERT_TRUE(device->CreateSegment(0).ok());
        ASSERT_TRUE(device->CreateSegment(1).ok());
        ASSERT_TRUE(device->WriteAt(1, 128, written).ok());
        ASSERT_TRUE(device->Sync().ok());
    }

    // This is how recovery finds the stream after a restart.
    auto reopened = OpenDevice();
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(reopened->end_segment(), 2u);

    std::vector<std::byte> read(written.size());
    ASSERT_TRUE(reopened->ReadAt(1, 128, read).ok());
    EXPECT_EQ(read, written);

    // Adoption continues the numbering rather than restarting it.
    ASSERT_TRUE(reopened->CreateSegment(2).ok());
}

TEST_F(FileLogDeviceTest, ReopenIgnoresOtherCoresStreams) {
    {
        auto core0 = OpenDevice(0);
        ASSERT_NE(core0, nullptr);
        ASSERT_TRUE(core0->CreateSegment(0).ok());

        auto core1 = OpenDevice(1);
        ASSERT_NE(core1, nullptr);
        ASSERT_TRUE(core1->CreateSegment(0).ok());
        ASSERT_TRUE(core1->CreateSegment(1).ok());
    }

    // Per-core streams share a directory but never each other's segments
    // (wal.md section 3).
    auto core0 = OpenDevice(0);
    ASSERT_NE(core0, nullptr);
    EXPECT_EQ(core0->end_segment(), 1u);

    auto core1 = OpenDevice(1);
    ASSERT_NE(core1, nullptr);
    EXPECT_EQ(core1->end_segment(), 2u);
}

TEST_F(FileLogDeviceTest, ReopenIgnoresForeignFiles) {
    {
        auto device = OpenDevice();
        ASSERT_NE(device, nullptr);
        ASSERT_TRUE(device->CreateSegment(0).ok());
    }
    // Archives, temp files, and misspelled numbers are not this stream's
    // segments and must not be adopted as one.
    for (const char* name : {"wal-0-0.log.archived", "notes.txt", "wal-0-.log", "wal-0-01.log",
                             "wal-0-x.log"}) {
        std::ofstream(dir_ + "/" + name) << "x";
    }

    auto reopened = OpenDevice();
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(reopened->end_segment(), 1u);
}

TEST_F(FileLogDeviceTest, GapInTheNumberingIsCorruption) {
    {
        auto device = OpenDevice();
        ASSERT_NE(device, nullptr);
        ASSERT_TRUE(device->CreateSegment(0).ok());
        ASSERT_TRUE(device->CreateSegment(1).ok());
        ASSERT_TRUE(device->CreateSegment(2).ok());
    }
    std::filesystem::remove(dir_ + "/wal-0-1.log");

    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment);
    ASSERT_FALSE(opened.ok());
    EXPECT_EQ(opened.status().code(), StatusCode::kCorruption);
}

TEST_F(FileLogDeviceTest, WrongSizedSegmentIsCorruption) {
    {
        auto device = OpenDevice();
        ASSERT_NE(device, nullptr);
        ASSERT_TRUE(device->CreateSegment(0).ok());
    }
    std::filesystem::resize_file(dir_ + "/wal-0-0.log", kSmallSegment / 2);

    // Truncated, or written under a different segment_size - either way the
    // LSN-to-offset arithmetic no longer holds.
    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment);
    ASSERT_FALSE(opened.ok());
    EXPECT_EQ(opened.status().code(), StatusCode::kCorruption);

    auto mismatched = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment * 2);
    ASSERT_FALSE(mismatched.ok());
    EXPECT_EQ(mismatched.status().code(), StatusCode::kCorruption);
}

TEST_F(FileLogDeviceTest, CreatingOverAnUnadoptedFileIsRefused) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    // Appeared behind the device's back; overwriting it would silently
    // discard whatever it holds.
    std::ofstream(device->SegmentPath(1)) << "x";
    EXPECT_EQ(device->CreateSegment(1).code(), StatusCode::kAlreadyExists);
    EXPECT_EQ(device->end_segment(), 1u);
}

TEST_F(FileLogDeviceTest, StreamWrittenThroughTheDeviceReadsBackAsRecords) {
    // The composition that matters: a segment header plus records go down
    // through the device, and record.hpp's reader walks them back up.
    auto device = OpenDevice(2);
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    std::vector<std::byte> header(kSegmentHeaderSize);
    SegmentHeaderFields fields{};
    fields.magic = kSegmentMagic;
    fields.format_version = kSegmentFormatVersion;
    fields.core_id = 2;
    fields.segment_no = 0;
    fields.start_lsn = 0;
    ASSERT_TRUE(EncodeSegmentHeader(header, fields).ok());
    ASSERT_TRUE(device->WriteAt(0, 0, header).ok());

    const std::vector<std::byte> payload = Pattern(40, 6);
    std::vector<std::byte> records(256);
    Lsn lsn = kSegmentHeaderSize;
    std::size_t used = 0;
    for (std::uint64_t txn = 1; txn <= 3; ++txn) {
        const RecordSpec spec{RecordType::kHeapInsert, txn, static_cast<PageId>(txn), 0};
        auto encoded = EncodeRecord(kds::wal::RecordKey{}, std::span(records).subspan(used), spec, lsn, payload);
        ASSERT_TRUE(encoded.ok()) << encoded.status().message();
        used += encoded.value();
        lsn += encoded.value();
    }
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, std::span(records).first(used)).ok());
    ASSERT_TRUE(device->Sync().ok());

    // Read back through a fresh device, as recovery would.
    auto reopened = OpenDevice(2);
    ASSERT_NE(reopened, nullptr);

    std::vector<std::byte> header_read(kSegmentHeaderSize);
    ASSERT_TRUE(reopened->ReadAt(0, 0, header_read).ok());
    auto decoded_header = DecodeSegmentHeader(header_read);
    ASSERT_TRUE(decoded_header.ok()) << decoded_header.status().message();
    EXPECT_EQ(decoded_header.value().core_id, 2u);
    EXPECT_EQ(decoded_header.value().start_lsn, 0u);

    std::vector<std::byte> body(used);
    ASSERT_TRUE(reopened->ReadAt(0, kSegmentHeaderSize, body).ok());
    RecordReader reader(kds::wal::RecordKey{}, body, kSegmentHeaderSize);
    for (std::uint64_t txn = 1; txn <= 3; ++txn) {
        auto record = reader.Next();
        ASSERT_TRUE(record.has_value()) << "record " << txn;
        EXPECT_EQ(record->header.txn_id, txn);
        EXPECT_EQ(record->header.page_id, static_cast<PageId>(txn));
        EXPECT_EQ(record->type(), RecordType::kHeapInsert);
        EXPECT_TRUE(std::equal(payload.begin(), payload.end(), record->payload.begin()));
    }
    EXPECT_FALSE(reader.Next().has_value());
    EXPECT_FALSE(reader.stopped_early());
}

TEST_F(FileLogDeviceTest, UnwrittenTailOfASegmentEndsTheStreamCleanly) {
    // Segments are created at full size, so the bytes past the last record
    // read as zeroes - which must look like the end of the stream, not a
    // record with total_len 0 that the reader tries to skip over.
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    const std::vector<std::byte> payload = Pattern(8, 1);
    std::vector<std::byte> encoded(64);
    auto size = EncodeRecord(kds::wal::RecordKey{}, encoded, {RecordType::kTxnCommit, 9, kInvalidPageId, 0},
                             kSegmentHeaderSize, payload);
    ASSERT_TRUE(size.ok()) << size.status().message();
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, std::span(encoded).first(size.value())).ok());

    std::vector<std::byte> body(kSmallSegment - kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(0, kSegmentHeaderSize, body).ok());

    RecordReader reader(kds::wal::RecordKey{}, body, kSegmentHeaderSize);
    ASSERT_TRUE(reader.Next().has_value());
    EXPECT_FALSE(reader.Next().has_value());
    EXPECT_EQ(reader.end_lsn(), kSegmentHeaderSize + size.value());
}

// ---- Recycling (BC-S2, `workorder-bc-wal-recycling.md` BC-R3, BC-R4) ------

// The segment files present in the directory, by number.
std::vector<std::uint64_t> SegmentsOnDisk(const std::string& dir) {
    std::vector<std::uint64_t> out;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("wal-0-", 0) != 0) continue;
        out.push_back(std::stoull(name.substr(6)));
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Creates segments 0..n-1 through a device, then lets it go.
void MakeSegments(const std::string& dir, std::uint64_t n) {
    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir, 0, kSmallSegment);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    for (std::uint64_t s = 0; s < n; ++s) ASSERT_TRUE(opened.value()->CreateSegment(s).ok());
}

TEST_F(FileLogDeviceTest, DetachLeavesTheFilesUntilReclaimAndReclaimRemovesThem) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    for (std::uint64_t s = 0; s < 4; ++s) ASSERT_TRUE(device->CreateSegment(s).ok());

    ASSERT_TRUE(device->DetachBelow(2).ok());
    EXPECT_EQ(device->first_segment(), 2u);
    EXPECT_EQ(device->end_segment(), 4u);
    std::vector<std::byte> buf(16);
    EXPECT_EQ(device->ReadAt(1, kSegmentHeaderSize, buf).code(), StatusCode::kOutOfRange);
    EXPECT_EQ(device->WriteAt(0, kSegmentHeaderSize, buf).code(), StatusCode::kOutOfRange);
    EXPECT_TRUE(device->ReadAt(2, kSegmentHeaderSize, buf).ok());
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{0, 1, 2, 3}))
        << "a detach does no I/O";

    ASSERT_TRUE(device->ReclaimDetached().ok());
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{2, 3}));
    EXPECT_EQ(device->segments_removed(), 2u);
    ASSERT_TRUE(device->ReclaimDetached().ok()) << "an empty queue is a no-op";
    EXPECT_EQ(device->segments_removed(), 2u);

    // The run goes on from where it was: the next segment is 4, not 2.
    EXPECT_EQ(device->CreateSegment(2).code(), StatusCode::kInvalidArgument);
    EXPECT_TRUE(device->CreateSegment(4).ok());
}

TEST_F(FileLogDeviceTest, DetachNeverReachesTheLastSegment) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->DetachBelow(0).code(), StatusCode::kInvalidArgument) << "empty device";
    for (std::uint64_t s = 0; s < 3; ++s) ASSERT_TRUE(device->CreateSegment(s).ok());
    EXPECT_EQ(device->DetachBelow(3).code(), StatusCode::kInvalidArgument);
    EXPECT_TRUE(device->DetachBelow(0).ok()) << "at the first: detaches nothing";
    EXPECT_TRUE(device->DetachBelow(2).ok()) << "everything but the last";
    EXPECT_EQ(device->DetachBelow(1).code(), StatusCode::kInvalidArgument) << "below the first";
    EXPECT_EQ(device->first_segment(), 2u);
}

TEST_F(FileLogDeviceTest, OpenSkipsLeftoversBelowTheAnchorAndDeletesNone) {
    // Segments 0..5, then 1 and 3 removed as a crash mid-reclaim would leave
    // them: a subset of the detached names back, with gaps.
    MakeSegments(dir_, 6);
    std::filesystem::remove(dir_ + "/wal-0-1.log");
    std::filesystem::remove(dir_ + "/wal-0-3.log");

    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment, /*first_needed=*/4);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    FileLogDevice& device = *opened.value();
    EXPECT_EQ(device.first_segment(), 4u);
    EXPECT_EQ(device.end_segment(), 6u);
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{0, 2, 4, 5}))
        << "a mount may still be refused after Open; it deletes nothing";

    // The leftovers go with the next reclaim, not before.
    ASSERT_TRUE(device.ReclaimDetached().ok());
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{4, 5}));
}

TEST_F(FileLogDeviceTest, AGapAboveTheAnchorIsCorruption) {
    MakeSegments(dir_, 6);
    std::filesystem::remove(dir_ + "/wal-0-4.log");
    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment, /*first_needed=*/3);
    ASSERT_FALSE(opened.ok());
    EXPECT_EQ(opened.status().code(), StatusCode::kCorruption);
    EXPECT_NE(opened.status().message().find("segment 4 is missing"), std::string::npos)
        << opened.status().message();
}

TEST_F(FileLogDeviceTest, TheAnchorsSegmentMissingIsCorruption) {
    MakeSegments(dir_, 6);
    std::filesystem::remove(dir_ + "/wal-0-3.log");
    auto opened = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment, /*first_needed=*/3);
    ASSERT_FALSE(opened.ok());
    EXPECT_EQ(opened.status().code(), StatusCode::kCorruption);
}

TEST_F(FileLogDeviceTest, NoSegmentAtOrAboveTheAnchorIsCorruptionAndDeletesNothing) {
    MakeSegments(dir_, 2);
    auto below = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment, /*first_needed=*/3);
    ASSERT_FALSE(below.ok());
    EXPECT_EQ(below.status().code(), StatusCode::kCorruption);
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{0, 1}));

    std::filesystem::remove_all(dir_);
    auto empty = FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSmallSegment, /*first_needed=*/3);
    ASSERT_FALSE(empty.ok());
    EXPECT_EQ(empty.status().code(), StatusCode::kCorruption);
}

// BC-R4: a sync that copied a segment's descriptor keeps it open while a
// detach and a reclaim take the segment away on another thread. Before
// BC-S2 `Sync` copied raw numbers, and a descriptor closed under it failed
// the sync or synced whatever file reused the number.
//
// The interleaving is made likely rather than lucky. Each round detaches two
// segments at once, both holding dirty data, so a sync that copied both
// is inside the older one's `fdatasync` when the younger one is detached.
// The pipe opened right after takes the lowest free descriptor number - the
// younger segment's, if the detach closed it - which is what a process's
// next socket would do; `fdatasync` on a pipe fails, so a sync that kept
// only the number reports it.
TEST_F(FileLogDeviceTest, ASyncBesideDetachAndReclaimNeverFails) {
    constexpr std::uint64_t kSegment = 1 << 20;
    auto device = OpenDevice(0, kSegment);
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    std::atomic<bool> stop{false};
    std::atomic<int> syncs{0};
    std::atomic<int> failures{0};
    std::thread syncer([&] {
        while (!stop.load()) {
            if (!device->Sync().ok()) failures.fetch_add(1);
            syncs.fetch_add(1);
        }
    });
    // An ASSERT below returns early; a still-joinable thread would then
    // std::terminate the whole binary instead of reporting the failure.
    struct StopAndJoin {
        std::atomic<bool>& stop;
        std::thread& thread;
        ~StopAndJoin() {
            stop.store(true);
            if (thread.joinable()) thread.join();
        }
    } stop_and_join{stop, syncer};

    // This thread is the stream: it alone creates, writes and detaches,
    // which is the serialization the contract asks of the caller.
    const std::vector<std::byte> dirty = Pattern(kSegment / 2, 3);
    for (int round = 0; round < 40; ++round) {
        const std::uint64_t older = device->end_segment() - 1;
        ASSERT_TRUE(device->CreateSegment(older + 1).ok());
        ASSERT_TRUE(device->CreateSegment(older + 2).ok());
        ASSERT_TRUE(device->WriteAt(older, kSegmentHeaderSize, dirty).ok());
        // The younger one dirty too: a sync visits only a segment written
        // since its last sync (ET), and the case is its `fdatasync` landing
        // on a reused descriptor number.
        ASSERT_TRUE(device->WriteAt(older + 1, kSegmentHeaderSize, Pattern(64, 5)).ok());
        std::this_thread::sleep_for(std::chrono::microseconds(300));
        ASSERT_TRUE(device->DetachBelow(older + 2).ok());
        int squatter[2];
        ASSERT_EQ(::pipe(squatter), 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        ASSERT_TRUE(device->ReclaimDetached().ok());
        ::close(squatter[0]);
        ::close(squatter[1]);
    }
    stop.store(true);
    syncer.join();

    EXPECT_EQ(failures.load(), 0) << "of " << syncs.load() << " syncs";
    EXPECT_GT(syncs.load(), 0);
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{80}));
    EXPECT_EQ(device->segments_removed(), 80u);
}

// The directory descriptor is opened once, at `Open`: a roll that meets the
// descriptor limit fails at the segment's own open and leaves no file
// behind, where the per-roll directory open stranded a full-size headerless
// one (the bug entry, deleted with the fix, is at `19e1dc1f`).
TEST_F(FileLogDeviceTest, ARollAtTheDescriptorLimitStrandsNoFile) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);

    struct ::rlimit saved {};
    ASSERT_EQ(::getrlimit(RLIMIT_NOFILE, &saved), 0);
    const int probe = ::dup(0);
    ASSERT_GE(probe, 0);
    ::close(probe);
    struct ::rlimit low = saved;
    low.rlim_cur = static_cast<rlim_t>(probe + 8);
    ASSERT_EQ(::setrlimit(RLIMIT_NOFILE, &low), 0);

    Status failed = Status::OK();
    for (std::uint64_t s = 0; s < 64 && failed.ok(); ++s) failed = device->CreateSegment(s);
    ASSERT_EQ(::setrlimit(RLIMIT_NOFILE, &saved), 0);

    ASSERT_FALSE(failed.ok()) << "the limit was never met";
    EXPECT_EQ(SegmentsOnDisk(dir_).size(), device->end_segment())
        << "the failed roll left a file the device does not hold: " << failed.message();
    EXPECT_TRUE(device->CreateSegment(device->end_segment()).ok())
        << "the next roll, with descriptors free again, is not blocked by a stranded name";
}

// AUDIT_001 07-1: a roll in a process out of descriptors - a flood of
// connections nobody authenticated is enough - spends one the device kept,
// and a retired segment's gives it back, so a log that recycles rolls for as
// long as the shortage lasts.
TEST_F(FileLogDeviceTest, ARollSurvivesAProcessOutOfDescriptors) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    testing_descriptors::Shortage shortage;
    for (std::uint64_t s = 0; s < 64; ++s) {
        const Status rolled = device->CreateSegment(s);
        ASSERT_TRUE(rolled.ok()) << "segment " << s << ": " << rolled.message();
        if (s % 4 != 3) continue;
        ASSERT_TRUE(device->DetachBelow(s).ok());
        ASSERT_TRUE(device->ReclaimDetached().ok());
    }
    shortage.End();
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{63}));
}


// The header goes in with the creation, under the prewrite's fsync: the
// file holds it the moment `CreateSegment` returns, with no write and no
// sync after it.
TEST_F(FileLogDeviceTest, ASegmentIsCreatedWithItsHeaderInPlace) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    const std::vector<std::byte> header = Pattern(kSegmentHeaderSize, 21);
    ASSERT_TRUE(device->CreateSegment(0, header).ok());

    std::ifstream in(device->SegmentPath(0), std::ios::binary);
    std::vector<char> raw(kSegmentHeaderSize);
    in.read(raw.data(), static_cast<std::streamsize>(raw.size()));
    ASSERT_TRUE(in.good());
    EXPECT_EQ(std::memcmp(raw.data(), header.data(), header.size()), 0);
}


// A creation a crash interrupted leaves its temporary file, never a segment:
// `Open` does not adopt `wal-0-<n>.log.tmp`, and the next creation of the
// same number replaces it and renames the finished segment into place.
TEST_F(FileLogDeviceTest, AnInterruptedCreationLeavesNoSegmentAndIsReplaced) {
    std::filesystem::create_directories(dir_);
    {
        // What a power cut inside a creation leaves: full size, zeroes.
        std::ofstream out(dir_ + "/wal-0-0.log.tmp", std::ios::binary);
        const std::vector<char> zeros(kSmallSegment, 0);
        out.write(zeros.data(), static_cast<std::streamsize>(zeros.size()));
    }
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->end_segment(), 0u) << "the temporary file was adopted as a segment";

    const std::vector<std::byte> header = Pattern(kSegmentHeaderSize, 22);
    ASSERT_TRUE(device->CreateSegment(0, header).ok());
    EXPECT_FALSE(std::filesystem::exists(dir_ + "/wal-0-0.log.tmp"));
    EXPECT_EQ(SegmentsOnDisk(dir_), (std::vector<std::uint64_t>{0}));
    std::vector<std::byte> back(kSegmentHeaderSize);
    ASSERT_TRUE(device->ReadAt(0, 0, back).ok());
    EXPECT_EQ(back, header);
}

// ---- ET: a sync covers the segments written since their last sync ------
//
// ET-R2's cells (`instructions/v3.5.0/workorder-et-sync-only-what-was-written.md`
// §3, ET-S0's proof): each forces one interleaving of P3 to P7 through the
// device's sync seam, which runs after a sync loaded a dirty segment's
// `written` and before its `fdatasync`, and reads what the sync visited by
// `DeviceSyncTiming::synced`.

DeviceSyncTiming SyncReport(FileLogDevice& device) {
    DeviceSyncTiming timing;
    EXPECT_TRUE(device.SyncTimed(timing).ok());
    return timing;
}

// The base case: a written segment is synced once, then skipped until it is
// written again; a created one starts clean; the live run is counted apart.
TEST_F(FileLogDeviceTest, ASyncSyncsOnlyTheSegmentsWrittenSinceTheirLastSync) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    for (std::uint64_t s = 0; s < 3; ++s) ASSERT_TRUE(device->CreateSegment(s).ok());
    DeviceSyncTiming t = SyncReport(*device);
    EXPECT_EQ(t.segments, 3u);
    EXPECT_EQ(t.synced, 0u) << "a created segment's body and header were synced at creation";

    ASSERT_TRUE(device->WriteAt(2, kSegmentHeaderSize, Pattern(100, 1)).ok());
    t = SyncReport(*device);
    EXPECT_EQ(t.segments, 3u);
    EXPECT_EQ(t.synced, 1u);
    EXPECT_GT(t.tail_ns, 0u);
    EXPECT_EQ(t.rest_ns, 0u) << "the clean segments cost nothing";
    EXPECT_EQ(SyncReport(*device).synced, 0u) << "nothing written since";

    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Pattern(100, 2)).ok());
    ASSERT_TRUE(device->WriteAt(2, kSegmentHeaderSize + 100, Pattern(100, 3)).ok());
    t = SyncReport(*device);
    EXPECT_EQ(t.synced, 2u) << "a write into an earlier segment dirties it (P8)";
    EXPECT_GT(t.rest_ns, 0u);
}

// P3, the device's half: the state a roll between a watermark's capture and
// the device sync leaves - the previous segment holding a write no sync
// covered, the new one only its creation's synced header. The sync visits
// the previous and skips the new. The stream's half is
// `wal_roll_instruments_test.cpp`'s roll and strict-commit cells.
TEST_F(FileLogDeviceTest, ARollBeforeTheSyncLeavesThePreviousSegmentDirty) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Pattern(200, 4)).ok());
    // The capture would be here; the roll lands before the sync.
    ASSERT_TRUE(device->CreateSegment(1).ok());

    std::vector<std::uint64_t> visited;
    device->SetSyncSeamForTest(
        [](void* ctx, std::uint64_t segment) {
            static_cast<std::vector<std::uint64_t>*>(ctx)->push_back(segment);
            return 0;
        },
        &visited);
    const DeviceSyncTiming t = SyncReport(*device);
    EXPECT_EQ(t.segments, 2u);
    EXPECT_EQ(t.synced, 1u);
    EXPECT_EQ(visited, (std::vector<std::uint64_t>{0}));
}

// P4: a write racing a sync. The write lands after the sync loaded the
// segment's `written` and before its `fdatasync` - the sync is not that
// write's to claim - and the next sync finds the segment dirty and covers it.
TEST_F(FileLogDeviceTest, AWriteRacingASyncIsCoveredByTheNextSync) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Pattern(64, 6)).ok());

    struct Racer {
        FileLogDevice* device;
        bool done = false;
    } racer{device.get()};
    device->SetSyncSeamForTest(
        [](void* ctx, std::uint64_t segment) {
            auto* r = static_cast<Racer*>(ctx);
            if (!r->done) {
                r->done = true;
                // Another thread's write, finished before the sync goes on.
                std::thread writer([&] {
                    EXPECT_TRUE(r->device->WriteAt(segment, kSegmentHeaderSize + 64,
                                                   Pattern(64, 7))
                                    .ok());
                });
                writer.join();
            }
            return 0;
        },
        &racer);
    EXPECT_EQ(SyncReport(*device).synced, 1u);
    ASSERT_TRUE(racer.done);
    EXPECT_EQ(SyncReport(*device).synced, 1u)
        << "the racing write's bump was not among the loaded ones: still dirty";
    EXPECT_EQ(SyncReport(*device).synced, 0u);
}

// P5: a detach while a sync is inside its loop. The sync keeps the detached
// segment's record and finishes on it; the table no longer names it, so a
// later sync neither visits nor counts it.
TEST_F(FileLogDeviceTest, ADetachDuringASyncLetsTheSyncFinishOnItsCopy) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());
    ASSERT_TRUE(device->CreateSegment(1).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Pattern(64, 8)).ok());
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Pattern(64, 9)).ok());

    struct Detacher {
        FileLogDevice* device;
        bool done = false;
    } detacher{device.get()};
    device->SetSyncSeamForTest(
        [](void* ctx, std::uint64_t) {
            auto* d = static_cast<Detacher*>(ctx);
            if (!d->done) {
                d->done = true;
                EXPECT_TRUE(d->device->DetachBelow(1).ok());
                EXPECT_TRUE(d->device->ReclaimDetached().ok());
            }
            return 0;
        },
        &detacher);
    const DeviceSyncTiming t = SyncReport(*device);
    EXPECT_EQ(t.segments, 2u);
    EXPECT_EQ(t.synced, 2u);
    device->SetSyncSeamForTest(nullptr, nullptr);
    const DeviceSyncTiming after = SyncReport(*device);
    EXPECT_EQ(after.segments, 1u);
    EXPECT_EQ(after.synced, 0u);
}

// P6: a failed `fdatasync` moves nothing. The sync reports the failure; the
// segment before it was synced and marked, the one it failed on was not.
TEST_F(FileLogDeviceTest, AFailedSyncLeavesItsSegmentsDirty) {
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->CreateSegment(0).ok());
    ASSERT_TRUE(device->CreateSegment(1).ok());
    ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, Pattern(64, 10)).ok());
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Pattern(64, 11)).ok());

    device->SetSyncSeamForTest([](void*, std::uint64_t segment) { return segment == 1 ? EIO : 0; },
                               nullptr);
    DeviceSyncTiming failed;
    const Status s = device->SyncTimed(failed);
    EXPECT_FALSE(s.ok());
    EXPECT_EQ(failed.synced, 1u);
    device->SetSyncSeamForTest(nullptr, nullptr);
    std::vector<std::uint64_t> visited;
    device->SetSyncSeamForTest(
        [](void* ctx, std::uint64_t segment) {
            static_cast<std::vector<std::uint64_t>*>(ctx)->push_back(segment);
            return 0;
        },
        &visited);
    EXPECT_EQ(SyncReport(*device).synced, 1u);
    EXPECT_EQ(visited, (std::vector<std::uint64_t>{1})) << "only the failed segment is still dirty";
}

// P7: a reopen adopts every segment dirty - a previous run's bytes in the
// page cache are durable only after a sync of their own segment - so the
// first sync covers the whole run, written or not in this run.
TEST_F(FileLogDeviceTest, AReopenedDeviceSyncsEveryAdoptedSegmentOnce) {
    {
        auto device = OpenDevice();
        ASSERT_NE(device, nullptr);
        for (std::uint64_t s = 0; s < 3; ++s) ASSERT_TRUE(device->CreateSegment(s).ok());
        // Written and never synced in this run: what a killed process leaves.
        ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Pattern(64, 12)).ok());
    }
    auto device = OpenDevice();
    ASSERT_NE(device, nullptr);
    ASSERT_EQ(device->end_segment(), 3u);
    const DeviceSyncTiming t = SyncReport(*device);
    EXPECT_EQ(t.segments, 3u);
    EXPECT_EQ(t.synced, 3u);
    EXPECT_EQ(SyncReport(*device).synced, 0u);
}

}  // namespace
}  // namespace kds::wal
