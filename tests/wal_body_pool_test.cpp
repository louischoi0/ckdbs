#include <fcntl.h>
#include <linux/falloc.h>
#include <linux/fiemap.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/wal/file_log_device.hpp"
#include "kds/wal/log_scanner.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/record.hpp"
#include "kds/wal/stream.hpp"

// WAL-AB-001-S3: a retired segment's file as a later segment's body
// (`include/kds/wal/log_device.hpp`, P1 to P8; `docs/spec/wal.md` §4.1,
// §4.2, §11). The cells are `instructions/v3.6.0/gf-s2-proof.md` §6's, C1 to
// C16, each named for its lemma and the guard it fails without; which run
// took each guard out, and what it read, is the work order's stage log
// (`workorder-wal-ab-001-recycled-segment-body.md` §9). Two groups:
//
//   - the file device: the protocol over real names. The suite's temporary
//     directory is usually tmpfs, which does not answer for a file's
//     extents, so these cells answer through the device's seam; the cells
//     of the real answer run in a directory under the build tree and skip,
//     by name, where its file system does not answer either;
//   - the reader: a stream over `MemoryLogDevice`'s pool, so that a segment
//     reads an earlier segment's bytes wherever its own stream has not
//     written - whole records at the same offsets, since every record here
//     is one size.
//
// C3's first form, the planted sector under the engine's own codec, is
// `wal_record_tag_test.cpp`'s F2; C1's guard taken alone is its F3.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegment = kMinSegmentSize;
// A record this long fills a segment's body exactly 64 times, so a full
// segment ends on its last record's last byte and every segment's records
// lie at the same offsets.
constexpr std::size_t kFullRecord = 8128;
static_assert((kSegment - kSegmentHeaderSize) % kFullRecord == 0);
constexpr std::size_t kRecordsASegment = (kSegment - kSegmentHeaderSize) / kFullRecord;

std::vector<std::byte> Header(std::uint64_t segment_no) {
    SegmentHeaderFields fields{};
    fields.magic = kSegmentMagic;
    fields.format_version = kSegmentFormatVersion;
    fields.core_id = 0;
    fields.segment_no = segment_no;
    fields.start_lsn = segment_no * kSegment;
    fields.volume_id = kds::kUnnamedVolumeId;
    std::vector<std::byte> block(kSegmentHeaderSize);
    EXPECT_TRUE(EncodeSegmentHeader(block, fields).ok());
    return block;
}

std::vector<std::byte> Bytes(std::size_t n, std::uint8_t value) {
    return std::vector<std::byte>(n, static_cast<std::byte>(value));
}

bool Eventually(const std::function<bool()>& done) {
    for (int i = 0; i < 4000; ++i) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

// The seam's answer for a file's extents: whole and unshared.
int ExtentsWhole(void*, std::uint64_t) { return 0; }

// Whether the file system under `dir` answers `FIEMAP` at all.
bool AnswersForExtents(const std::string& dir) {
    const std::string probe = dir + "/extent-probe";
    const int fd = ::open(probe.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    const std::vector<char> block(65536, 'x');
    const bool written = ::pwrite(fd, block.data(), block.size(), 0) ==
                             static_cast<::ssize_t>(block.size()) &&
                         ::fsync(fd) == 0;
    struct ::fiemap map {};
    map.fm_length = block.size();
    const bool answers = written && ::ioctl(fd, FS_IOC_FIEMAP, &map) == 0;
    ::close(fd);
    ::unlink(probe.c_str());
    return answers;
}

// ---- The file device --------------------------------------------------------

class BodyPoolFileTest : public ::testing::Test {
protected:
    void SetUp() override { dir_ = FreshDir(std::filesystem::temp_directory_path()); }
    void TearDown() override {
        std::filesystem::remove_all(dir_);
        if (!disk_dir_.empty()) std::filesystem::remove_all(disk_dir_);
    }

    static std::string FreshDir(const std::filesystem::path& under) {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        const std::string dir = (under / ("kds_body_pool_" + std::string(info->name()) + "_" +
                                          std::to_string(::getpid())))
                                    .string();
        std::filesystem::remove_all(dir);
        return dir;
    }

    // A device opened to pool, its extents answered by the seam.
    std::unique_ptr<FileLogDevice> Open(BodyPool pool = BodyPool::kOn,
                                        std::uint64_t first_needed = 0) {
        auto opened =
            FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSegment, first_needed, pool);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        if (!opened.ok()) return nullptr;
        opened.value()->SetExtentSeamForTest(&ExtentsWhole, nullptr);
        return std::move(opened.value());
    }
    // Segments `[from, to)`, each with its header and `fill(n)` behind it.
    void Build(FileLogDevice& device, std::uint64_t from, std::uint64_t to) {
        for (std::uint64_t n = from; n < to; ++n) {
            ASSERT_TRUE(device.CreateSegment(n, Header(n)).ok()) << n;
            ASSERT_TRUE(device.WriteAt(n, kSegmentHeaderSize, Bytes(4096, Fill(n))).ok());
        }
        ASSERT_TRUE(device.Sync().ok());
    }
    static std::uint8_t Fill(std::uint64_t segment_no) {
        return static_cast<std::uint8_t>(0xA0 + segment_no);
    }
    void Retire(FileLogDevice& device, std::uint64_t below) {
        ASSERT_TRUE(device.DetachBelow(below).ok());
        ASSERT_TRUE(device.ReclaimDetached().ok());
    }
    // Builds `segment_no` ahead with its header and enters it (DY).
    void Adopt(FileLogDevice& device, std::uint64_t segment_no) {
        device.PrepareSegment(segment_no, Header(segment_no));
        ASSERT_TRUE(Eventually([&] { return device.PreparedSegmentForTest() == segment_no; }));
        ASSERT_EQ(device.AdoptPrepared(segment_no, Header(segment_no)), Adoption::kEntered)
            << segment_no;
    }

    std::string Path(const std::string& name) const { return dir_ + "/" + name; }
    std::string SegmentName(std::uint64_t n) const { return FileLogDevice::SegmentFileName(0, n); }
    std::string PoolName(std::uint64_t k) const { return FileLogDevice::PoolFileName(0, k); }
    bool Exists(const std::string& name) const { return std::filesystem::exists(Path(name)); }
    ::ino_t Inode(const std::string& name) const {
        struct ::stat st {};
        EXPECT_EQ(::stat(Path(name).c_str(), &st), 0) << name;
        return st.st_ino;
    }
    std::vector<std::byte> FileBytes(const std::string& name, std::uint64_t offset,
                                     std::size_t n) const {
        std::vector<std::byte> bytes(n);
        const int fd = ::open(Path(name).c_str(), O_RDONLY | O_CLOEXEC);
        EXPECT_GE(fd, 0) << name;
        if (fd < 0) return bytes;
        EXPECT_EQ(::pread(fd, bytes.data(), n, static_cast<::off_t>(offset)),
                  static_cast<::ssize_t>(n));
        ::close(fd);
        return bytes;
    }
    std::vector<std::byte> Read(FileLogDevice& device, std::uint64_t n, std::uint64_t offset,
                                std::size_t length) {
        std::vector<std::byte> bytes(length);
        EXPECT_TRUE(device.ReadAt(n, offset, bytes).ok());
        return bytes;
    }
    std::vector<std::string> PoolFiles() const {
        std::vector<std::string> names;
        for (const auto& entry : std::filesystem::directory_iterator(dir_)) {
            const std::string name = entry.path().filename().string();
            if (name.ends_with(".body")) names.push_back(name);
        }
        return names;
    }
    // The number of this process's open descriptors on a pooled body (P7).
    std::size_t DescriptorsOnPooledBodies() const {
        std::size_t open = 0;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator("/proc/self/fd", ec)) {
            const std::filesystem::path target = std::filesystem::read_symlink(entry.path(), ec);
            if (!ec && target.string().starts_with(dir_) && target.string().ends_with(".body")) {
                ++open;
            }
        }
        return open;
    }

    std::string dir_;
    std::string disk_dir_;  // the real-answer cells' directory, when one was made
};

// The protocol end to end: P4's rename, P7's no descriptor, P5's take, P6's
// header over the first block.
TEST_F(BodyPoolFileTest, ARetiredSegmentsFileIsTheNextSegmentsBody) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    const ::ino_t first = Inode(SegmentName(0));

    Retire(*device, 1);
    EXPECT_FALSE(Exists(SegmentName(0)));
    ASSERT_TRUE(Exists(PoolName(0)));
    EXPECT_EQ(Inode(PoolName(0)), first);
    EXPECT_EQ(DescriptorsOnPooledBodies(), 0u);
    BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.pooled, 1u);
    EXPECT_EQ(counts.held, 1u);
    EXPECT_EQ(counts.built, 3u);
    EXPECT_EQ(counts.taken, 0u);
    EXPECT_EQ(device->segments_removed(), 1u) << "a pooled segment's own name is durably gone";

    ASSERT_TRUE(device->CreateSegment(3, Header(3)).ok());
    EXPECT_TRUE(PoolFiles().empty());
    EXPECT_FALSE(Exists(SegmentName(3) + ".tmp"));
    EXPECT_EQ(Inode(SegmentName(3)), first);
    counts = device->body_pool();
    EXPECT_EQ(counts.taken, 1u);
    EXPECT_EQ(counts.held, 0u);
    EXPECT_EQ(counts.built, 3u);
    // The first block is the new header's, whole; behind it, segment 0's.
    EXPECT_EQ(Read(*device, 3, 0, kSegmentHeaderSize), Header(3));
    EXPECT_EQ(Read(*device, 3, kSegmentHeaderSize, 4096), Bytes(4096, Fill(0)));
}

// P3's bound is the device's (`SetMaxPooledBodies`, the setting
// `wal_pool_bodies`): a raised bound pools a batch the default would have
// unlinked part of, a bound of 0 pools nothing, and a bound above the limit
// is the limit. Fails if the reclaim reads the constant.
TEST_F(BodyPoolFileTest, TheBoundIsTheDevicesAndARaisedOnePoolsTheWholeBatch) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->max_pooled_bodies(), kMaxPooledBodies);
    device->SetMaxPooledBodies(kMaxPooledBodiesLimit + 1);
    EXPECT_EQ(device->max_pooled_bodies(), kMaxPooledBodiesLimit);
    const std::size_t bound = kMaxPooledBodies + 2;
    device->SetMaxPooledBodies(bound);
    const std::uint64_t built = bound + 2;
    Build(*device, 0, built);

    Retire(*device, built - 1);
    BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.pooled, bound);
    EXPECT_EQ(counts.held, bound);
    EXPECT_EQ(counts.overflow, 1u);
    EXPECT_EQ(PoolFiles().size(), bound);

    // Lowered to nothing: the pool keeps what it holds and takes no more.
    device->SetMaxPooledBodies(0);
    Build(*device, built, built + 2);
    Retire(*device, built + 1);
    counts = device->body_pool();
    EXPECT_EQ(counts.pooled, bound);
    EXPECT_EQ(counts.taken, 2u);
    EXPECT_EQ(counts.held, bound - 2);
    EXPECT_EQ(counts.overflow, 3u);
    EXPECT_EQ(PoolFiles().size(), bound - 2);
}

// P3's bound and P5's order (WAL-AB-002-S1 §5, P5'): a batch over the bound
// pools its lowest numbers, and the take hands out the file pooled last, then
// the one pooled before it. Fails if the take is the front.
TEST_F(BodyPoolFileTest, ThePoolIsBoundedAndHandsOutItsNewestFirst) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    const std::uint64_t built = kMaxPooledBodies + 3;
    Build(*device, 0, built);
    const ::ino_t newest = Inode(SegmentName(kMaxPooledBodies - 1));
    const ::ino_t before_it = Inode(SegmentName(kMaxPooledBodies - 2));

    Retire(*device, built - 1);
    BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.pooled, kMaxPooledBodies);
    EXPECT_EQ(counts.held, kMaxPooledBodies);
    EXPECT_EQ(counts.overflow, 2u);
    EXPECT_EQ(PoolFiles().size(), kMaxPooledBodies);
    EXPECT_EQ(device->segments_removed(), built - 1);

    ASSERT_TRUE(device->CreateSegment(built, Header(built)).ok());
    ASSERT_TRUE(device->CreateSegment(built + 1, Header(built + 1)).ok());
    EXPECT_EQ(Inode(SegmentName(built)), newest);
    EXPECT_EQ(Inode(SegmentName(built + 1)), before_it);
}

// WAL-AB-001-H7: where the device was not opened to pool, no pool file is
// ever made and every body is built.
TEST_F(BodyPoolFileTest, ADeviceNotOpenedToPoolMakesNoPoolFile) {
    auto device = Open(BodyPool::kOff);
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 4);
    Retire(*device, 3);
    EXPECT_TRUE(PoolFiles().empty());
    ASSERT_TRUE(device->CreateSegment(4, Header(4)).ok());
    EXPECT_EQ(Read(*device, 4, kSegmentHeaderSize, 4096), Bytes(4096, 0));
    const BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.pooled, 0u);
    EXPECT_EQ(counts.taken, 0u);
    EXPECT_EQ(counts.refused, 0u);
    EXPECT_EQ(counts.built, 5u);
    EXPECT_EQ(device->segments_removed(), 3u);
}

// P6: a pooled body's first block is an earlier header until a whole header
// block is written over it.
TEST_F(BodyPoolFileTest, APoolingDeviceCreatesASegmentOnlyWithItsWholeHeaderBlock) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->CreateSegment(0).code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(device->CreateSegment(0, Bytes(64, 1)).code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(device->end_segment(), 0u);
    EXPECT_TRUE(device->CreateSegment(0, Header(0)).ok());
}

// C4, lemma (b); the guard is P1. Pool files another run left - a pooling
// run's, a file placed by hand - are gone after any read-write open, whether
// or not it pools, and a fresh instance's first segment is built.
TEST_F(BodyPoolFileTest, EveryReadWriteOpenRemovesThePoolFilesAnotherRunLeft) {
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        Build(*device, 0, 4);
        Retire(*device, 2);
        ASSERT_EQ(PoolFiles().size(), 2u);
    }
    // One under a serial no run of this build gave, and another core's.
    std::filesystem::copy_file(Path(PoolName(0)), Path(PoolName(900)));
    std::filesystem::copy_file(Path(PoolName(0)), Path(FileLogDevice::PoolFileName(1, 0)));

    {
        auto read_only =
            FileLogDevice::OpenReadOnly(kds::kUnnamedVolumeId, dir_, 0, kSegment, /*first=*/2);
        ASSERT_TRUE(read_only.ok()) << read_only.status().message();
        EXPECT_EQ(PoolFiles().size(), 4u) << "a read-only open leaves the directory as it is";
    }
    {
        auto device = Open(BodyPool::kOff, /*first_needed=*/2);
        ASSERT_NE(device, nullptr);
        EXPECT_EQ(PoolFiles(), std::vector<std::string>{FileLogDevice::PoolFileName(1, 0)});
        EXPECT_EQ(device->body_pool().held, 0u);
    }

    // A fresh instance on a directory that holds a pool file whose bytes
    // are a segment 0's log.
    std::filesystem::remove_all(dir_);
    std::filesystem::create_directories(dir_);
    {
        std::ofstream planted(Path(PoolName(0)), std::ios::binary);
        const std::vector<std::byte> header = Header(0);
        planted.write(reinterpret_cast<const char*>(header.data()),
                      static_cast<std::streamsize>(header.size()));
        const std::vector<std::byte> body = Bytes(kSegment - kSegmentHeaderSize, 0x5A);
        planted.write(reinterpret_cast<const char*>(body.data()),
                      static_cast<std::streamsize>(body.size()));
    }
    auto fresh = Open();
    ASSERT_NE(fresh, nullptr);
    EXPECT_TRUE(PoolFiles().empty());
    ASSERT_TRUE(fresh->CreateSegment(0, Header(0)).ok());
    EXPECT_EQ(Read(*fresh, 0, kSegmentHeaderSize, 4096), Bytes(4096, 0));
    EXPECT_EQ(fresh->body_pool().taken, 0u);
}

// C2, lemmas (a1) and (b); the guard is P2. A segment another run built is
// in this run's table and is never a later segment's body; one this run
// built is.
TEST_F(BodyPoolFileTest, ASegmentTheOpenFoundIsNeverABody) {
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        Build(*device, 0, 4);
    }
    auto device = Open();
    ASSERT_NE(device, nullptr);
    ASSERT_EQ(device->end_segment(), 4u);
    Build(*device, 4, 5);
    Retire(*device, 4);
    EXPECT_TRUE(PoolFiles().empty());
    EXPECT_EQ(device->body_pool().pooled, 0u);
    EXPECT_EQ(device->segments_removed(), 4u);

    Build(*device, 5, 6);
    EXPECT_EQ(Read(*device, 5, kSegmentHeaderSize + 4096, 4096), Bytes(4096, 0))
        << "segment 5's body was built: nothing was in the pool";
    Retire(*device, 5);
    EXPECT_EQ(device->body_pool().pooled, 1u) << "segment 4 was this run's";
}

// C5, lemma (b); the guard is P2. Files below the anchor are queued
// unopened, so nothing a mount checks stands between a short or a sparse one
// and the pool but the fact that this run did not build it.
TEST_F(BodyPoolFileTest, AShortAndASparseFileFoundAtTheOpenAreNeverBodies) {
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        Build(*device, 0, 4);
    }
    std::filesystem::resize_file(Path(SegmentName(0)), 100);
    std::filesystem::remove(Path(SegmentName(1)));
    {
        std::ofstream sparse(Path(SegmentName(1)), std::ios::binary);
    }
    std::filesystem::resize_file(Path(SegmentName(1)), kSegment);

    auto device = Open(BodyPool::kOn, /*first_needed=*/2);
    ASSERT_NE(device, nullptr);
    ASSERT_TRUE(device->ReclaimDetached().ok());
    EXPECT_FALSE(Exists(SegmentName(0)));
    EXPECT_FALSE(Exists(SegmentName(1)));
    EXPECT_TRUE(PoolFiles().empty());

    // Then a roll: the body is built.
    ASSERT_TRUE(device->CreateSegment(4, Header(4)).ok());
    EXPECT_EQ(device->body_pool().taken, 0u);
    EXPECT_EQ(Read(*device, 4, kSegmentHeaderSize, 4096), Bytes(4096, 0));
}

// C6, lemma (c); the guard is the removal of the leftover before the take.
// A temporary file of the number being built - a body an earlier run left -
// is never what the creation enters, and never what keeps a take out.
TEST_F(BodyPoolFileTest, ALeftoverTemporaryFileIsRemovedBeforeTheTake) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    const ::ino_t first = Inode(SegmentName(0));
    Retire(*device, 1);
    {
        // "Records at their own positions": whatever it holds, it is not
        // read.
        std::ofstream leftover(Path(SegmentName(3) + ".tmp"), std::ios::binary);
        const std::vector<std::byte> bytes = Bytes(kSegment, 0xEE);
        leftover.write(reinterpret_cast<const char*>(bytes.data()),
                       static_cast<std::streamsize>(bytes.size()));
    }
    ASSERT_TRUE(device->CreateSegment(3, Header(3)).ok());
    EXPECT_EQ(Inode(SegmentName(3)), first);
    EXPECT_EQ(device->body_pool().taken, 1u);
    EXPECT_EQ(Read(*device, 3, kSegmentHeaderSize, 4096), Bytes(4096, Fill(0)));
}

// C7, lemma (d); the guard is P4's directory sync before a file counts as
// pooled. The sync that follows the rename fails - what a crash before it
// returns leaves undecided - and the file is in no pool: a creation right
// after builds its body, and the file under the pool's name still carries
// the header of the segment it was. So whichever of the two names a crash
// keeps, a file named for a segment holds that segment's header, which is
// what the archiver, restarting from the lowest file on disk, reads.
struct FailDirSync {
    bool armed = false;
};
int FailWhenArmed(void* context, std::uint64_t) {
    return static_cast<FailDirSync*>(context)->armed ? EIO : 0;
}
TEST_F(BodyPoolFileTest, AFileIsPooledOnlyAfterTheDirectorySyncThatCoversItsRename) {
    FailDirSync seam;
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        device->SetDirSyncSeamForTest(&FailWhenArmed, &seam);
        Build(*device, 0, 3);
        ASSERT_TRUE(device->DetachBelow(1).ok());
        seam.armed = true;
        EXPECT_FALSE(device->ReclaimDetached().ok());

        BodyPoolCounts counts = device->body_pool();
        EXPECT_EQ(counts.held, 0u);
        EXPECT_EQ(counts.pooled, 0u);
        EXPECT_EQ(device->segments_removed(), 0u);
        // The creation fails at its own directory sync, which is sticky -
        // after it built a body of its own.
        EXPECT_FALSE(device->CreateSegment(3, Header(3)).ok());
        counts = device->body_pool();
        EXPECT_EQ(counts.taken, 0u);
        ASSERT_TRUE(Exists(PoolName(0)));
        auto kept = DecodeSegmentHeader(FileBytes(PoolName(0), 0, kSegmentHeaderSize));
        ASSERT_TRUE(kept.ok()) << kept.status().message();
        EXPECT_EQ(kept.value().segment_no, 0u);
    }
    // The next run: no pool file, and every file named for a segment is
    // that segment.
    auto device = Open(BodyPool::kOn, /*first_needed=*/1);
    ASSERT_NE(device, nullptr);
    EXPECT_TRUE(PoolFiles().empty());
    for (const auto& entry : std::filesystem::directory_iterator(dir_)) {
        const std::string name = entry.path().filename().string();
        if (!name.ends_with(".log")) continue;
        auto header = DecodeSegmentHeader(FileBytes(name, 0, kSegmentHeaderSize));
        ASSERT_TRUE(header.ok()) << name << ": " << header.status().message();
        EXPECT_EQ(name, SegmentName(header.value().segment_no));
    }
}

// C8, lemma (d). A sync's pass holds the descriptor of a segment that is
// detached, pooled, taken as a new segment's body and written while the
// pass runs. The pass syncs nothing through it, and moves no count of the
// new segment: the write into the new one is still the next sync's.
struct RecycleInsideSync {
    FileLogDevice* device = nullptr;
    bool done = false;
    bool ok = false;
};
int RecycleAtTheFirstDirtySegment(void* context, std::uint64_t /*segment_no*/) {
    auto& step = *static_cast<RecycleInsideSync*>(context);
    if (step.done) return 0;
    step.done = true;
    FileLogDevice& device = *step.device;
    step.ok = device.DetachBelow(1).ok() && device.ReclaimDetached().ok() &&
              device.CreateSegment(3, Header(3)).ok() &&
              device.WriteAt(3, kSegmentHeaderSize, Bytes(4096, 0x33)).ok();
    return 0;
}
TEST_F(BodyPoolFileTest, ASyncHoldingARetiredSegmentMovesNoCountOfTheSegmentThatTakesItsFile) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    const ::ino_t first = Inode(SegmentName(0));
    ASSERT_TRUE(device->WriteAt(2, kSegmentHeaderSize + 4096, Bytes(4096, 0x22)).ok());

    RecycleInsideSync step{device.get()};
    device->SetSyncSeamForTest(&RecycleAtTheFirstDirtySegment, &step);
    DeviceSyncTiming during;
    ASSERT_TRUE(device->SyncTimed(during).ok());
    ASSERT_TRUE(step.ok);
    EXPECT_EQ(Inode(SegmentName(3)), first);
    EXPECT_EQ(during.segments, 3u) << "the pass copied segments 0 to 2 before the recycle";
    EXPECT_EQ(during.synced, 1u) << "segment 2 alone: the retired one was clean";

    device->SetSyncSeamForTest(nullptr, nullptr);
    DeviceSyncTiming after;
    ASSERT_TRUE(device->SyncTimed(after).ok());
    EXPECT_EQ(after.synced, 1u) << "segment 3's write was no sync's until this one";
}

// C14, lemmas (g) and (h); the guard is the link count's test. An
// `archive_command` that hard-links leaves a second name on the file: the
// segment is unlinked, and the archive keeps an inode nobody writes.
TEST_F(BodyPoolFileTest, ASegmentWithASecondLinkIsUnlinkedNotPooled) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    std::filesystem::create_hard_link(Path(SegmentName(0)), Path("archived-0"));
    Retire(*device, 2);
    EXPECT_FALSE(Exists(SegmentName(0)));
    EXPECT_EQ(FileBytes("archived-0", kSegmentHeaderSize, 4096), Bytes(4096, Fill(0)));
    const BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.refused, 1u);
    EXPECT_EQ(counts.pooled, 1u) << "segment 1 has one name";
    EXPECT_EQ(PoolFiles().size(), 1u);

    ASSERT_TRUE(device->CreateSegment(3, Header(3)).ok());
    ASSERT_TRUE(device->WriteAt(3, kSegmentHeaderSize, Bytes(4096, 0x44)).ok());
    EXPECT_EQ(FileBytes("archived-0", kSegmentHeaderSize, 4096), Bytes(4096, Fill(0)))
        << "the archived link is not the new segment's file";
}

// P8: a segment the archiver has not reached is neither removed nor pooled.
TEST_F(BodyPoolFileTest, ASegmentAtOrAboveTheArchiversHoldIsNotPooled) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    device->HoldDetachedFrom(1);
    Retire(*device, 2);
    EXPECT_TRUE(Exists(SegmentName(1)));
    EXPECT_EQ(device->body_pool().pooled, 1u);
    device->HoldDetachedFrom(FileLogDevice::kNoHold);
    ASSERT_TRUE(device->ReclaimDetached().ok());
    EXPECT_FALSE(Exists(SegmentName(1)));
    EXPECT_EQ(device->body_pool().pooled, 2u);
}

// C16, lemma (i): DY's lemma C with every body a taken one. An adopted
// segment whose body came from the pool keeps its temporary name until a
// sync names it; no creation names a segment above it; the names are given
// in ascending order, each durable before the next.
struct NamingOrder {
    std::uint64_t dir_syncs = 0;
    std::vector<std::uint64_t> dir_syncs_at_name;
};
int CountDirSync(void* context, std::uint64_t) {
    ++static_cast<NamingOrder*>(context)->dir_syncs;
    return 0;
}
int NoteName(void* context, std::uint64_t) {
    auto& order = *static_cast<NamingOrder*>(context);
    order.dir_syncs_at_name.push_back(order.dir_syncs);
    return 0;
}
TEST_F(BodyPoolFileTest, AnAdoptedSegmentWithATakenBodyIsNamedAsABuiltOneIs) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 4);
    const ::ino_t second = Inode(SegmentName(1));
    const ::ino_t third = Inode(SegmentName(2));
    Retire(*device, 3);
    ASSERT_EQ(device->body_pool().held, 3u);

    Adopt(*device, 4);
    Adopt(*device, 5);
    EXPECT_EQ(device->body_pool().taken, 2u);
    EXPECT_EQ(device->body_pool().read, 2u) << "each body built ahead was a taken one";
    EXPECT_TRUE(Exists(SegmentName(4) + ".tmp"));
    EXPECT_FALSE(Exists(SegmentName(4)));
    EXPECT_EQ(device->named_end(), 4u);
    // Lemma C: never a name above an unnamed segment.
    EXPECT_EQ(device->CreateSegment(6, Header(6)).code(), StatusCode::kInvalidArgument);
    ASSERT_TRUE(device->WriteAt(4, kSegmentHeaderSize, Bytes(4096, 0x61)).ok());

    NamingOrder order;
    device->SetDirSyncSeamForTest(&CountDirSync, &order);
    device->SetNameSeamForTest(&NoteName, &order);
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_EQ(order.dir_syncs_at_name, (std::vector<std::uint64_t>{0, 1}))
        << "segment 4's directory sync returned before segment 5's rename";
    EXPECT_EQ(device->named_end(), 6u);
    EXPECT_EQ(Inode(SegmentName(4)), third);
    EXPECT_EQ(Inode(SegmentName(5)), second);
    EXPECT_EQ(Read(*device, 4, 0, kSegmentHeaderSize), Header(4));
    EXPECT_EQ(Read(*device, 5, 0, kSegmentHeaderSize), Header(5));
    EXPECT_EQ(Read(*device, 5, kSegmentHeaderSize, 4096), Bytes(4096, Fill(1)));
}

// C16, lemma (i): DY's lemma D. A detach never passes an unnamed segment,
// a taken body's among them, so a pooled segment is always renamed from its
// own name.
TEST_F(BodyPoolFileTest, ADetachNeverPassesAnUnnamedSegmentWithATakenBody) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    Retire(*device, 2);
    Adopt(*device, 3);
    Adopt(*device, 4);
    EXPECT_EQ(device->DetachBelow(4).code(), StatusCode::kInvalidArgument);
    ASSERT_TRUE(device->Sync().ok());
    Retire(*device, 4);
    EXPECT_FALSE(Exists(SegmentName(3)));
    EXPECT_FALSE(Exists(SegmentName(3) + ".tmp"));
    // Segments 2 and 3 were retired; 3's body was segment 0's file, pooled
    // a second time.
    EXPECT_EQ(device->body_pool().pooled, 4u);
    EXPECT_EQ(device->body_pool().held, 2u);
}

// ---- WAL-AB-002-S2: the newest file, and the preparer's read -----------------
//
// `instructions/v3.6.0/wal-ab-002-s1-proof.md` §5's guards, each named for
// what it fails without.

// The memory device agrees: one retire sequence, its batch over the bound,
// run on both devices takes the same segment's bytes - the one pooled last,
// not the one retired last. Fails if `MemoryLogDevice::TakeBody` takes the
// front.
TEST_F(BodyPoolFileTest, TheMemoryDeviceTakesTheSameSegmentsBytesAsTheFileDevice) {
    const std::uint64_t built = kMaxPooledBodies + 3;
    const std::uint64_t retired = built - 1;  // two over the bound
    const std::uint64_t pooled_last = kMaxPooledBodies - 1;

    auto file = Open();
    ASSERT_NE(file, nullptr);
    Build(*file, 0, built);
    Retire(*file, retired);
    ASSERT_TRUE(file->CreateSegment(built, Header(built)).ok());

    auto created = MemoryLogDevice::Create(kSegment);
    ASSERT_TRUE(created.ok());
    MemoryLogDevice& memory = *created.value();
    memory.BeginRun(BodyPool::kOn);
    for (std::uint64_t n = 0; n < built; ++n) {
        ASSERT_TRUE(memory.CreateSegment(n, Header(n)).ok()) << n;
        ASSERT_TRUE(memory.WriteAt(n, kSegmentHeaderSize, Bytes(4096, Fill(n))).ok());
    }
    ASSERT_TRUE(memory.Sync().ok());
    ASSERT_TRUE(memory.DetachBelow(retired).ok());
    ASSERT_TRUE(memory.ReclaimDetached().ok());
    ASSERT_TRUE(memory.CreateSegment(built, Header(built)).ok());

    EXPECT_EQ(file->body_pool().overflow, 2u);
    EXPECT_EQ(memory.body_pool().overflow, 2u);
    std::vector<std::byte> in_memory(4096);
    ASSERT_TRUE(memory.ReadAt(built, kSegmentHeaderSize, in_memory).ok());
    EXPECT_EQ(Read(*file, built, kSegmentHeaderSize, 4096), Bytes(4096, Fill(pooled_last)));
    EXPECT_EQ(in_memory, Bytes(4096, Fill(pooled_last)));
}

// The read happens: a body built ahead from a pool of one is read whole, and
// a body built ahead with nothing pooled is not. Fails if the read is skipped.
TEST_F(BodyPoolFileTest, ABodyTakenAheadIsReadWholeAndABuiltOneIsNot) {
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    Adopt(*device, 3);
    EXPECT_EQ(device->body_pool().read, 0u) << "segment 3's body was built: nothing was pooled";
    ASSERT_TRUE(device->Sync().ok());

    Retire(*device, 1);
    ASSERT_EQ(device->body_pool().held, 1u);
    Adopt(*device, 4);
    const BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.taken, 1u);
    EXPECT_EQ(counts.read, 1u);
    // An inline take - a roll that met no body ahead - is not read (Q9).
    ASSERT_TRUE(device->Sync().ok());
    Retire(*device, 2);
    ASSERT_TRUE(device->CreateSegment(5, Header(5)).ok());
    EXPECT_EQ(device->body_pool().taken, 2u);
    EXPECT_EQ(device->body_pool().read, 1u);
}

// The read precedes the offer: while the preparer reads a taken body, it is
// not offered - an adoption of its number answers `kNotReady` - and the build
// ahead still holds `prepare_mutex_`, so a creating roll would wait. A cost
// guard, not a correctness one: a read beside the log's appends changes no
// byte. Asked with a header, as `PrepareSegment`'s
// cells are; the stream's own ask is headerless (`stream.cpp`).
struct ReadGate {
    std::mutex mutex;
    std::condition_variable cv;
    bool entered = false;
    bool released = false;
    int answer = 0;
};
int HoldTheRead(void* context, std::uint64_t) {
    auto& gate = *static_cast<ReadGate*>(context);
    std::unique_lock<std::mutex> guard(gate.mutex);
    gate.entered = true;
    gate.cv.notify_all();
    gate.cv.wait(guard, [&] { return gate.released; });
    return gate.answer;
}
TEST_F(BodyPoolFileTest, ATakenBodyIsNotOfferedWhileThePreparerReadsIt) {
    // Before the device: the preparer may still be in the seam when an
    // assertion returns, and the device's destructor joins it.
    ReadGate gate;
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    Retire(*device, 1);
    device->SetReadSeamForTest(&HoldTheRead, &gate);
    device->PrepareSegment(3, Header(3));
    {
        std::unique_lock<std::mutex> guard(gate.mutex);
        ASSERT_TRUE(gate.cv.wait_for(guard, std::chrono::seconds(20), [&] { return gate.entered; }));
    }
    EXPECT_EQ(device->AdoptPrepared(3, Header(3)), Adoption::kNotReady);
    {
        std::thread roll([&] { EXPECT_TRUE(device->CreateSegment(3, Header(3)).ok()); });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        EXPECT_EQ(device->end_segment(), 3u) << "a creating roll waits out the read";
        {
            std::lock_guard<std::mutex> guard(gate.mutex);
            gate.released = true;
        }
        gate.cv.notify_all();
        roll.join();
    }
    EXPECT_EQ(device->end_segment(), 4u);
    EXPECT_EQ(device->body_pool().read, 1u) << "the roll entered the body read ahead";
    EXPECT_EQ(Read(*device, 3, kSegmentHeaderSize, 4096), Bytes(4096, Fill(0)));
}

// The read's count moves only for a body that was offered, and the body read
// ahead is the one a later adoption enters.
TEST_F(BodyPoolFileTest, ABodyReadAheadIsTheOneTheAdoptionEnters) {
    ReadGate gate;
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    Retire(*device, 1);
    device->SetReadSeamForTest(&HoldTheRead, &gate);
    device->PrepareSegment(3, Header(3));
    {
        std::unique_lock<std::mutex> guard(gate.mutex);
        ASSERT_TRUE(gate.cv.wait_for(guard, std::chrono::seconds(20), [&] { return gate.entered; }));
    }
    EXPECT_EQ(device->body_pool().read, 0u);
    {
        std::lock_guard<std::mutex> guard(gate.mutex);
        gate.released = true;
    }
    gate.cv.notify_all();
    ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 3u; }));
    EXPECT_EQ(device->AdoptPrepared(3, Header(3)), Adoption::kEntered);
    EXPECT_EQ(device->body_pool().read, 1u);
}

// A failed read drops the body (Q10): nothing is prepared, the temporary
// name is gone, and the creation builds its own. Fails if a body whose read
// failed is offered.
TEST_F(BodyPoolFileTest, ATakenBodyWhoseReadFailsIsDroppedAndTheRollBuilds) {
    ReadGate gate;  // before the device, whose destructor joins the preparer
    auto device = Open();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    Retire(*device, 1);
    gate.released = true;
    gate.answer = EIO;
    device->SetReadSeamForTest(&HoldTheRead, &gate);
    device->PrepareSegment(3, Header(3));
    {
        std::unique_lock<std::mutex> guard(gate.mutex);
        ASSERT_TRUE(gate.cv.wait_for(guard, std::chrono::seconds(20), [&] { return gate.entered; }));
    }
    // Under `prepare_mutex_`: answers once the build ahead has returned.
    EXPECT_NE(device->PreparedSegmentForTest(), 3u);
    EXPECT_FALSE(Exists(SegmentName(3) + ".tmp"));
    EXPECT_EQ(device->AdoptPrepared(3, Header(3)), Adoption::kNotReady);
    BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.taken, 1u);
    EXPECT_EQ(counts.read, 0u);
    EXPECT_EQ(counts.held, 0u) << "the dropped file is in no pool";

    ASSERT_TRUE(device->CreateSegment(3, Header(3)).ok());
    EXPECT_EQ(device->body_pool().built, 4u);
    EXPECT_EQ(Read(*device, 3, kSegmentHeaderSize, 4096), Bytes(4096, 0));
}

// Lemma (c) after the read: what a crash after the take and the read leaves -
// `<n>.log.tmp` holding an earlier segment's bytes under the new header - is
// adopted by no open, and the next build of `n` removes it before it takes or
// builds. Pins the state; no change S2 made can fail it, since an open adopts
// `<n>.log` names only.
TEST_F(BodyPoolFileTest, ATakenAndReadBodyLeftByACrashIsNeverAdopted) {
    {
        auto device = Open();
        ASSERT_NE(device, nullptr);
        Build(*device, 0, 3);
        Retire(*device, 1);
        device->PrepareSegment(3, Header(3));
        ASSERT_TRUE(Eventually([&] { return device->PreparedSegmentForTest() == 3u; }));
        ASSERT_EQ(device->body_pool().read, 1u);
        ASSERT_TRUE(Exists(SegmentName(3) + ".tmp"));
        ASSERT_EQ(FileBytes(SegmentName(3) + ".tmp", kSegmentHeaderSize, 4096),
                  Bytes(4096, Fill(0)));
    }
    auto device = Open(BodyPool::kOn, /*first_needed=*/1);
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->end_segment(), 3u) << "the open adopts nothing of segment 3";
    ASSERT_TRUE(device->CreateSegment(3, Header(3)).ok());
    EXPECT_FALSE(Exists(SegmentName(3) + ".tmp"));
    EXPECT_EQ(device->body_pool().taken, 0u);
    EXPECT_EQ(Read(*device, 3, kSegmentHeaderSize, 4096), Bytes(4096, 0));
}

// ---- The file system's own answer -------------------------------------------
//
// Under the build tree, with no seam. Each cell skips, by name, where the
// file system there does not answer `FIEMAP`; a skipped cell did not run.

class BodyPoolExtentTest : public BodyPoolFileTest {
protected:
    void SetUp() override {
        disk_dir_ = FreshDir(std::filesystem::path(KDS_BINARY_DIR));
        dir_ = disk_dir_;
        std::filesystem::create_directories(dir_);
    }
    std::unique_ptr<FileLogDevice> OpenUnseamed() {
        auto opened =
            FileLogDevice::Open(kds::kUnnamedVolumeId, dir_, 0, kSegment, 0, BodyPool::kOn);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        return opened.ok() ? std::move(opened.value()) : nullptr;
    }
};

// P3's test passes a file this run built and synced, so the refusals below
// are not a test that refuses everything.
TEST_F(BodyPoolExtentTest, ABuiltAndSyncedSegmentPassesTheExtentsTest) {
    if (!AnswersForExtents(dir_)) GTEST_SKIP() << dir_ << " does not answer FIEMAP";
    auto device = OpenUnseamed();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    Retire(*device, 2);
    const BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.pooled, 2u);
    EXPECT_EQ(counts.refused, 0u);
    // And a taken body passes again: it is retired and pooled a second time.
    Build(*device, 3, 5);
    Retire(*device, 4);
    EXPECT_EQ(device->body_pool().taken, 2u);
    EXPECT_EQ(device->body_pool().pooled, 4u);
}

// C15, lemmas (g) and (h); the guard is the extents' test. A copy by
// reference - the manual's own `cp` on a file system that has it - leaves
// one link and shares every block: the segment is unlinked, not pooled.
TEST_F(BodyPoolExtentTest, ASegmentCopiedByReferenceIsUnlinkedNotPooled) {
    if (!AnswersForExtents(dir_)) GTEST_SKIP() << dir_ << " does not answer FIEMAP";
    auto device = OpenUnseamed();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    const std::string copy = "cp --reflink=always '" + Path(SegmentName(0)) + "' '" +
                             Path("archived-0") + "' 2>/dev/null";
    if (std::system(copy.c_str()) != 0) GTEST_SKIP() << dir_ << " does not copy by reference";
    struct ::stat st {};
    ASSERT_EQ(::stat(Path(SegmentName(0)).c_str(), &st), 0);
    ASSERT_EQ(st.st_nlink, 1u) << "the link count does not see a copy by reference";

    Retire(*device, 2);
    EXPECT_FALSE(Exists(SegmentName(0)));
    const BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.refused, 1u);
    EXPECT_EQ(counts.pooled, 1u) << "segment 1 shares nothing";
}

// The extents' other refusals (P3; lemma (h): an append into a pooled body
// allocates nothing). A hole in the middle, a hole at the end, and a range
// allocated and never written each keep the file out of the pool - under
// the link count's test and the size's, which all three pass.
class BodyPoolExtentRefusalTest : public BodyPoolExtentTest {
protected:
    // Applies `mode` to `[offset, offset + length)` of segment `n`'s file;
    // false where the file system does not have the operation.
    bool Fallocate(std::uint64_t n, int mode, std::uint64_t offset, std::uint64_t length) {
        const int fd = ::open(Path(SegmentName(n)).c_str(), O_RDWR | O_CLOEXEC);
        EXPECT_GE(fd, 0);
        if (fd < 0) return false;
        const bool done = ::fallocate(fd, mode, static_cast<::off_t>(offset),
                                      static_cast<::off_t>(length)) == 0 &&
                          ::fsync(fd) == 0;
        ::close(fd);
        return done;
    }
    void ExpectNonePooled(FileLogDevice& device, std::uint64_t retired) {
        Retire(device, retired);
        const BodyPoolCounts counts = device.body_pool();
        EXPECT_EQ(counts.pooled, 0u);
        EXPECT_EQ(counts.refused, retired);
        EXPECT_TRUE(PoolFiles().empty());
        EXPECT_EQ(device.segments_removed(), retired);
    }
};

TEST_F(BodyPoolExtentRefusalTest, ASegmentWithAHoleIsUnlinkedNotPooled) {
    if (!AnswersForExtents(dir_)) GTEST_SKIP() << dir_ << " does not answer FIEMAP";
    auto device = OpenUnseamed();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 3);
    constexpr int kPunch = FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE;
    // Segment 0: in the middle. Segment 1: its last blocks, so the map's
    // last extent ends short of the file's size.
    if (!Fallocate(0, kPunch, kSegment / 2, 65536) ||
        !Fallocate(1, kPunch, kSegment - 65536, 65536)) {
        GTEST_SKIP() << dir_ << " does not punch holes";
    }
    ExpectNonePooled(*device, 2);
}

TEST_F(BodyPoolExtentRefusalTest, ASegmentWithAnUnwrittenRangeIsUnlinkedNotPooled) {
    if (!AnswersForExtents(dir_)) GTEST_SKIP() << dir_ << " does not answer FIEMAP";
    auto device = OpenUnseamed();
    ASSERT_NE(device, nullptr);
    Build(*device, 0, 2);
    if (!Fallocate(0, FALLOC_FL_ZERO_RANGE | FALLOC_FL_KEEP_SIZE, kSegment / 2, 65536)) {
        GTEST_SKIP() << dir_ << " does not zero a range in place";
    }
    ExpectNonePooled(*device, 1);
}

// "A file system that does not answer for its extents pools nothing": run
// where the suite's temporary directory is one, with no seam.
TEST_F(BodyPoolFileTest, AFileSystemThatDoesNotAnswerForItsExtentsPoolsNothing) {
    std::filesystem::create_directories(dir_);
    if (AnswersForExtents(dir_)) GTEST_SKIP() << dir_ << " answers FIEMAP";
    auto device = Open();
    ASSERT_NE(device, nullptr);
    device->SetExtentSeamForTest(nullptr, nullptr);
    Build(*device, 0, 3);
    Retire(*device, 2);
    EXPECT_TRUE(PoolFiles().empty());
    const BodyPoolCounts counts = device->body_pool();
    EXPECT_EQ(counts.pooled, 0u);
    EXPECT_EQ(counts.refused, 2u);
    EXPECT_EQ(device->segments_removed(), 2u);
}

// ---- The reader --------------------------------------------------------------

class BodyPoolReaderTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto created = MemoryLogDevice::Create(kSegment);
        ASSERT_TRUE(created.ok());
        device_ = std::move(created.value());
    }

    // A run: the device's open (P1), then the stream's.
    void OpenRun() {
        stream_.reset();
        device_->BeginRun(BodyPool::kOn);
        auto opened = WalStream::Open(device_.get(), 0, kMinRingCapacity);
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        stream_ = std::move(opened.value());
    }
    // One record of `total` encoded bytes, its payload `fill` throughout.
    Lsn Append(std::size_t total, std::uint8_t fill) {
        auto lsn = stream_->Append(kSpec, Bytes(total - kRecordHeaderSize, fill));
        EXPECT_TRUE(lsn.ok()) << lsn.status().message();
        return lsn.ok() ? lsn.value() : kNoLsn;
    }
    // Full records until the stream stands on `lsn`, a segment's first
    // position: every segment below it is full to its last byte.
    void FillTo(Lsn lsn, std::uint8_t fill) {
        for (std::size_t guard = 0; stream_->append_lsn() != lsn; ++guard) {
            ASSERT_LT(guard, 8 * kRecordsASegment) << "the fill never met " << lsn;
            ASSERT_LT(stream_->append_lsn(), lsn);
            Append(kFullRecord, fill);
        }
    }
    // Syncs, and retires every segment below `below`: with the pool on,
    // those this run built are kept for later segments.
    void Retire(std::uint64_t below) {
        ASSERT_TRUE(stream_->Sync().ok());
        ASSERT_TRUE(stream_->DetachBelow(below * kSegment).ok());
        ASSERT_TRUE(device_->ReclaimDetached().ok());
    }
    // **Segments 0, 1 and 2 full, segment 0 retired into the pool, and the
    // stream at segment 3's first position**: the next record rolls into a
    // segment 3 whose body is segment 0's bytes. `first` is appended before
    // anything else, as segment 0's first record.
    void StandBeforeSegmentThree(const std::vector<std::byte>& first = {}) {
        OpenRun();
        if (!first.empty()) {
            ASSERT_TRUE(stream_->Append(kSpec, first).ok());
        }
        FillTo(3 * kSegment, 0xC1);
        Retire(1);
        ASSERT_EQ(device_->body_pool().held, 1u);
    }
    std::vector<std::byte> Read(std::uint64_t segment_no, std::uint64_t offset, std::size_t n) {
        std::vector<std::byte> bytes(n);
        EXPECT_TRUE(device_->ReadAt(segment_no, offset, bytes).ok());
        return bytes;
    }
    RecordKey KeyOf(std::uint64_t segment_no) {
        auto header = DecodeSegmentHeader(Read(segment_no, 0, kSegmentHeaderSize));
        EXPECT_TRUE(header.ok()) << header.status().message();
        return header.ok() ? header.value().record_key : RecordKey{};
    }
    ScanOutcome Scan(Lsn from) {
        auto scanned = ScanLogToEnd(*device_, 0, from);
        EXPECT_TRUE(scanned.ok()) << scanned.status().message();
        return scanned.ok() ? scanned.value() : ScanOutcome{};
    }
    static Lsn FirstRecordOf(std::uint64_t segment_no) {
        return segment_no * kSegment + kSegmentHeaderSize;
    }

    static constexpr RecordSpec kSpec{RecordType::kHeapInsert, /*txn_id=*/7, /*page_id=*/11, 0};
    std::unique_ptr<MemoryLogDevice> device_;
    std::unique_ptr<WalStream> stream_;
};

// C1, lemma (a1). Crash-looped: every round builds segments behind a
// retiring log, so the round's last segment lies over an earlier one's
// records - whole, at the same offsets - and is cut there. No scan after any
// cut reads a record out of order: each carries the number it was appended
// with, and the numbers run without a gap from the first live record to the
// last one a sync covered, or past it. (The guard taken alone - a record
// under the segment's own key whose `lsn` is another segment's - is
// `wal_record_tag_test.cpp`'s F3: an earlier segment's records also fail
// the tag, under another key.)
TEST_F(BodyPoolReaderTest, NoScanReadsAnEarlierSegmentsRecordUnderALaterOneAcrossCrashes) {
    OpenRun();
    std::uint64_t next = 1;    // the next record's number
    std::uint64_t synced = 0;  // the last one a sync covered
    const auto append_numbered = [&] {
        std::vector<std::byte> payload = Bytes(kFullRecord - kRecordHeaderSize, 0x80);
        std::memcpy(payload.data(), &next, sizeof(next));
        ASSERT_TRUE(stream_->Append(kSpec, payload).ok());
        ++next;
    };
    const auto sync = [&] {
        ASSERT_TRUE(stream_->Sync().ok());
        synced = next - 1;
    };

    for (int round = 0; round < 5; ++round) {
        // Three more segments, the log retired behind each roll: the third
        // takes the first's body.
        const std::uint64_t until = device_->end_segment() + 3;
        while (device_->end_segment() < until) {
            const std::uint64_t before = device_->end_segment();
            append_numbered();
            if (next % 11 == 0) sync();
            if (device_->end_segment() != before) {
                sync();
                ASSERT_TRUE(stream_->DetachBelow(stream_->durable_lsn()).ok());
                ASSERT_TRUE(device_->ReclaimDetached().ok());
            }
        }
        for (int i = 0; i < 5 + round; ++i) append_numbered();
        if (round % 2 == 0) sync();
        for (int i = 0; i < 3; ++i) append_numbered();
        ASSERT_TRUE(stream_->Flush().ok());

        stream_.reset();
        switch (round % 3) {
            case 0: device_->Crash(); break;
            case 1: device_->Crash(device_->UnsyncedBytes() / 2); break;
            default: device_->Crash(MemoryLogDevice::kKeepEverything); break;
        }
        OpenRun();

        std::uint64_t seen = 0;
        std::uint64_t last = 0;
        auto scanned = ScanLog(*device_, 0, FirstRecordOf(device_->first_segment()),
                               [&](const DecodedRecord& record) {
                                   std::uint64_t number = 0;
                                   std::memcpy(&number, record.payload.data(), sizeof(number));
                                   if (seen != 0 && number != last + 1) {
                                       return Status::Corruption(
                                           "record " + std::to_string(number) + " follows " +
                                           std::to_string(last));
                                   }
                                   last = number;
                                   ++seen;
                                   return Status::OK();
                               });
        ASSERT_TRUE(scanned.ok()) << "round " << round << ": " << scanned.status().message();
        EXPECT_GE(last, synced) << "round " << round;
        EXPECT_LT(last, next) << "round " << round;
        EXPECT_EQ(stream_->append_lsn(), scanned.value().end_lsn);
        // What the cut took is appended again under the same numbers.
        next = last + 1;
        synced = last;
    }
    EXPECT_GE(device_->body_pool().taken, 5u);
}

// C3, lemma (a2), on the pool's own path; the guard is the tag. A client's
// value in a record of segment 0 holds a well-formed record for the position
// `o` of segment 3 - its length, its CRC, `lsn = 3 x S + o` - tagged under a
// key of the planter's. Segment 0's file becomes segment 3's body, segment
// 3's stream ends at `o`, and the mount stands on the planted bytes. It
// does not read them: the key they would need was drawn after they were
// written.
TEST_F(BodyPoolReaderTest, ARecordPlantedInAnOldPayloadIsNotReadAtTheStreamsEnd) {
    constexpr std::size_t kFirstInThree = 1024;  // segment 3's one record, ending at `o`
    constexpr std::uint64_t kOffset = kSegmentHeaderSize + kFirstInThree;
    const Lsn planted_lsn = 3 * kSegment + kOffset;

    std::vector<std::byte> planted(EncodedRecordSize(64));
    const RecordSpec forged{RecordType::kHeapInsert, /*txn_id=*/99, /*page_id=*/42, 0};
    ASSERT_TRUE(EncodeRecord(RecordKey{0x1111, 0x2222}, planted, forged, planted_lsn,
                             Bytes(64, 0x66))
                    .ok());
    // Segment 0's first record carries it, at the payload offset that puts
    // its first byte at `o` of the file.
    std::vector<std::byte> value = Bytes(2000, 0x55);
    std::memcpy(value.data() + (kOffset - kSegmentHeaderSize - kRecordHeaderSize), planted.data(),
                planted.size());

    StandBeforeSegmentThree(value);
    Append(kFirstInThree, 0x31);
    ASSERT_EQ(stream_->append_lsn(), planted_lsn);
    ASSERT_TRUE(stream_->Sync().ok());
    ASSERT_EQ(device_->body_pool().taken, 1u);
    ASSERT_EQ(Read(3, kOffset, planted.size()), planted) << "the planted bytes lie at the end";

    // A clean stop seals nothing; the next run's open stands on them.
    OpenRun();
    EXPECT_EQ(stream_->append_lsn(), planted_lsn);
    const ScanOutcome scanned = Scan(FirstRecordOf(3));
    EXPECT_EQ(scanned.records, 1u);
    EXPECT_EQ(scanned.end_lsn, planted_lsn);
}

// C9, lemma (e); the guard is the scanner's PAD rule. A seal by a PAD with
// an earlier segment's records behind it: nothing past the marker is read,
// and the walk goes on into the next segment.
TEST_F(BodyPoolReaderTest, NothingBehindASealIsReadWhateverLiesThere) {
    StandBeforeSegmentThree();
    for (int i = 0; i < 3; ++i) Append(kFullRecord, 0x39);
    const Lsn pad = stream_->append_lsn();
    ASSERT_TRUE(stream_->Seal().ok());
    Append(kFullRecord, 0x40);  // rolls into segment 4
    ASSERT_TRUE(stream_->Sync().ok());
    ASSERT_EQ(device_->end_segment(), 5u);
    EXPECT_NE(Read(3, pad % kSegment + kFullRecord, kRecordHeaderSize), Bytes(kRecordHeaderSize, 0))
        << "segment 0's fifth record lies behind the marker";

    const ScanOutcome scanned = Scan(FirstRecordOf(3));
    EXPECT_EQ(scanned.records, 4u);
    EXPECT_EQ(scanned.last_segment, 4u);
    EXPECT_FALSE(scanned.stopped_early);
}

// C10, lemma (e); the guard is E1. A segment sealed with no PAD - 8 bytes
// were left - over a body whose last bytes an earlier segment wrote, and
// read last by a scan, as a restore reads a backup's stop segment
// (`restore.cpp`, "an archived segment is damaged"). The seal wrote the
// tail as zeroes, so the scan ends cleanly, and they are durable once the
// stop's sync has returned. **Not pinned here**: that the write is made
// before the seal's flush (`SealLocked`), which only a sync racing the seal
// could tell from a write made after it.
TEST_F(BodyPoolReaderTest, ASealWithNoMarkerLeavesItsShortTailZero) {
    StandBeforeSegmentThree();
    for (std::size_t i = 0; i + 1 < kRecordsASegment; ++i) Append(kFullRecord, 0x3A);
    ASSERT_EQ(Read(3, kSegment - 8, 8), Bytes(8, 0xC1)) << "segment 0's last record ends there";
    // The backup's stop: one record 8 bytes short of the segment's end,
    // and the seal.
    auto stop = stream_->AppendAndSeal(kSpec, Bytes(kFullRecord - 8 - kRecordHeaderSize, 0x3B));
    ASSERT_TRUE(stop.ok()) << stop.status().message();
    ASSERT_TRUE(stream_->sealed());
    ASSERT_TRUE(stream_->Sync().ok());

    const auto read_last = [&] {
        EXPECT_EQ(Read(3, kSegment - 8, 8), Bytes(8, 0));
        const ScanOutcome scanned = Scan(FirstRecordOf(3));
        EXPECT_EQ(scanned.records, kRecordsASegment);
        EXPECT_EQ(scanned.end_lsn, 4 * kSegment - 8);
        EXPECT_FALSE(scanned.stopped_early) << "a whole log read as a damaged one";
    };
    read_last();
    stream_.reset();
    device_->Crash();
    read_last();
}

// C11, lemma (e); the guard is the open's scrub. A hole over an earlier
// segment's bytes, planted by hand (the simulated cut is a suffix): the
// stream's own third record, whole and under the segment's key, above a
// second one a power cut lost - whose place holds segment 0's bytes, not
// zeroes. A run that ends exactly at the third's start does not find it.
TEST_F(BodyPoolReaderTest, AnIntactRecordAboveAHoleOverOldBytesIsNeverReadBack) {
    StandBeforeSegmentThree();
    const Lsn first = Append(kFullRecord, 0x51);
    ASSERT_TRUE(stream_->Sync().ok());
    const Lsn second = first + kFullRecord;
    const Lsn third = second + kFullRecord;
    std::vector<std::byte> lost_runs(kFullRecord);
    ASSERT_TRUE(EncodeRecord(KeyOf(3), lost_runs, kSpec, third,
                             Bytes(kFullRecord - kRecordHeaderSize, 0x53))
                    .ok());
    stream_.reset();
    ASSERT_TRUE(device_->WriteAt(3, third % kSegment, lost_runs).ok());
    ASSERT_TRUE(device_->Sync().ok());
    ASSERT_NE(Read(3, second % kSegment, kRecordHeaderSize), Bytes(kRecordHeaderSize, 0))
        << "the hole holds segment 0's second record";

    OpenRun();
    EXPECT_EQ(stream_->append_lsn(), second);
    EXPECT_EQ(Read(3, third % kSegment, kFullRecord), Bytes(kFullRecord, 0));
    // A record the size of the lost one, so the run ends on the third's
    // old start.
    Append(kFullRecord, 0x54);
    ASSERT_EQ(stream_->append_lsn(), third);
    ASSERT_TRUE(stream_->Sync().ok());

    OpenRun();
    EXPECT_EQ(stream_->append_lsn(), third);
    EXPECT_EQ(Scan(FirstRecordOf(3)).records, 2u);
}

// C12, lemma (e); no guard - it pins what `recovery_torn_tail` reports. A
// clean stop seals nothing, so on a recycled body the stream's end stands on
// an earlier segment's bytes: the mount reads a tail that did not end on
// zeroes, opens, and refuses nothing. On a built body the same stop reads a
// clean end.
TEST_F(BodyPoolReaderTest, ACleanStopOverOldBytesMountsAndReportsItsTail) {
    OpenRun();
    Append(kFullRecord, 0x60);
    ASSERT_TRUE(stream_->Sync().ok());
    EXPECT_FALSE(Scan(FirstRecordOf(0)).stopped_early) << "a built body ends on zeroes";
    stream_.reset();

    // The same device and the same records, on to segment 3.
    auto opened = WalStream::Open(device_.get(), 0, kMinRingCapacity);
    ASSERT_TRUE(opened.ok());
    stream_ = std::move(opened.value());
    FillTo(3 * kSegment, 0xC1);
    Retire(1);
    for (int i = 0; i < 3; ++i) Append(kFullRecord, 0x61);
    const Lsn end = stream_->append_lsn();
    ASSERT_TRUE(stream_->Sync().ok());
    stream_.reset();

    const ScanOutcome before = Scan(FirstRecordOf(3));
    EXPECT_EQ(before.records, 3u);
    EXPECT_EQ(before.end_lsn, end);
    EXPECT_TRUE(before.stopped_early);

    OpenRun();
    EXPECT_EQ(stream_->append_lsn(), end);
    // The open left a marker at the end and zeroes above it; the scans
    // after it report the same tail.
    const ScanOutcome after = Scan(FirstRecordOf(3));
    EXPECT_EQ(after.records, 3u);
    EXPECT_TRUE(after.stopped_early);
    const std::uint64_t above = end % kSegment + kRecordHeaderSize;
    EXPECT_EQ(Read(3, above, kSegment - above), Bytes(kSegment - above, 0));
    Append(kFullRecord, 0x62);
    ASSERT_TRUE(stream_->Sync().ok());
    EXPECT_EQ(Scan(FirstRecordOf(3)).records, 4u);
    EXPECT_FALSE(Scan(FirstRecordOf(3)).stopped_early);
}

// C13, lemma (f); no guard - it pins that no reader refuses an earlier
// segment's bytes in a copy. A backup's log range and an archived segment are
// whole files, copied with whatever lies behind the stream's end: segment 3
// full, segment 4 ending inside segment 0's records (the pool's newest, 1,
// went to segment 3). Laid onto a fresh
// device, as a restore lays them, they open at the stream's end and hold the
// stream's records and no other.
TEST_F(BodyPoolReaderTest, ACopyOfRecycledSegmentsIsReadAsTheStreamItHolds) {
    OpenRun();
    FillTo(3 * kSegment, 0xC1);
    Retire(2);
    ASSERT_EQ(device_->body_pool().held, 2u);
    FillTo(4 * kSegment, 0xD3);
    for (int i = 0; i < 5; ++i) Append(kFullRecord, 0xD4);
    const Lsn end = stream_->append_lsn();
    ASSERT_TRUE(stream_->Sync().ok());
    ASSERT_EQ(device_->body_pool().taken, 2u);
    stream_.reset();
    ASSERT_NE(Read(4, end % kSegment, kRecordHeaderSize), Bytes(kRecordHeaderSize, 0))
        << "segment 0's sixth record lies at the end";

    auto created = MemoryLogDevice::Create(kSegment);
    ASSERT_TRUE(created.ok());
    std::unique_ptr<MemoryLogDevice> copy = std::move(created.value());
    for (std::uint64_t n = 0; n < 5; ++n) {
        ASSERT_TRUE(copy->CreateSegment(n).ok());
        if (n >= 3) {
            ASSERT_TRUE(copy->WriteAt(n, 0, Read(n, 0, kSegment)).ok());
        }
    }
    ASSERT_TRUE(copy->Sync().ok());
    ASSERT_TRUE(copy->DetachBelow(3).ok());
    ASSERT_TRUE(copy->ReclaimDetached().ok());

    auto scanned = ScanLogToEnd(*copy, 0, FirstRecordOf(3));
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();
    EXPECT_EQ(scanned.value().records, kRecordsASegment + 5);
    EXPECT_EQ(scanned.value().end_lsn, end);
    auto opened = WalStream::Open(copy.get(), 0, kMinRingCapacity);
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    EXPECT_EQ(opened.value()->append_lsn(), end);
}

// The model's P1 and P2: a crash, and a run's start, empty the pool and make
// every segment then present one the run did not build.
TEST_F(BodyPoolReaderTest, TheModelsPoolCrossesNoRunAndTakesNoSegmentItDidNotBuild) {
    StandBeforeSegmentThree();
    stream_.reset();
    device_->Crash();
    EXPECT_EQ(device_->body_pool().held, 0u);

    OpenRun();
    Append(kFullRecord, 0x70);  // rolls into segment 3, built
    EXPECT_EQ(device_->body_pool().taken, 0u);
    EXPECT_EQ(Read(3, kSegmentHeaderSize + kFullRecord, kRecordHeaderSize),
              Bytes(kRecordHeaderSize, 0));
    FillTo(4 * kSegment, 0x71);
    Retire(3);  // segments 1 and 2: found by this run, not built by it
    EXPECT_EQ(device_->body_pool().pooled, 1u) << "segment 0's, before the crash, and no more";
    EXPECT_EQ(device_->body_pool().held, 0u);

    // A run that does not pool keeps nothing.
    stream_.reset();
    device_->BeginRun(BodyPool::kOff);
    auto opened = WalStream::Open(device_.get(), 0, kMinRingCapacity);
    ASSERT_TRUE(opened.ok());
    stream_ = std::move(opened.value());
    FillTo(6 * kSegment, 0x72);
    Retire(5);
    EXPECT_EQ(device_->body_pool().pooled, 1u);
    EXPECT_EQ(device_->body_pool().held, 0u);
}

}  // namespace
}  // namespace kds::wal
