import sys
p='tests/file_log_device_test.cpp'
s=open(p).read()
tail='''}  // namespace
}  // namespace kds::wal
'''
assert s.endswith(tail)
new=r'''// --- The direct log write (`SetDirectWrite`, `wal_log_write = direct`) ---
//
// The same contract through the other path: every byte a `WriteAt` returned
// OK for is read back, by this device before and after a sync and by a
// reopened one after it. Where the filesystem under the temporary directory
// refuses `O_DIRECT`, the device's `pwrite` + `fdatasync` form carries the
// same cells, and the counts say which ran.

constexpr std::uint64_t kDirectSegment = 256 * 1024;

std::vector<std::byte> ReadAll(FileLogDevice& device, std::uint64_t segment_no,
                               std::uint64_t bytes) {
    std::vector<std::byte> out(bytes);
    EXPECT_TRUE(device.ReadAt(segment_no, 0, out).ok());
    return out;
}

TEST_F(FileLogDeviceTest, DirectWriteThenReadRoundTripsBeforeAndAfterTheSync) {
    auto device = OpenDevice(0, kDirectSegment);
    ASSERT_NE(device, nullptr);
    device->SetDirectWrite(true);
    ASSERT_TRUE(device->CreateSegment(0).ok());

    // Unaligned at both ends, over several blocks.
    const std::vector<std::byte> written = Pattern(3 * 4096 + 520, 3);
    ASSERT_TRUE(device->WriteAt(0, 4096 + 64, written).ok());
    std::vector<std::byte> read(written.size());
    ASSERT_TRUE(device->ReadAt(0, 4096 + 64, read).ok());
    EXPECT_EQ(read, written) << "staged bytes are read before any sync";
    ASSERT_TRUE(device->Sync().ok());
    ASSERT_TRUE(device->ReadAt(0, 4096 + 64, read).ok());
    EXPECT_EQ(read, written);

    const DirectWriteCounts counts = device->direct_write_counts();
    EXPECT_GE(counts.direct + counts.fallback, 1u);

    auto reopened = OpenDevice(0, kDirectSegment);
    ASSERT_NE(reopened, nullptr);
    ASSERT_TRUE(reopened->ReadAt(0, 4096 + 64, read).ok());
    EXPECT_EQ(read, written);
    // What the write did not cover of its edge blocks is as the file had it.
    std::vector<std::byte> head(64);
    ASSERT_TRUE(reopened->ReadAt(0, 4096, head).ok());
    EXPECT_EQ(head, std::vector<std::byte>(64));
}

TEST_F(FileLogDeviceTest, DirectAppendsBetweenSyncsLoseNoByte) {
    // The log's own shape: appends at a frontier, 8-byte aligned, a sync
    // after some of them, every sync rewriting the frontier's block whole.
    std::vector<std::byte> model(kDirectSegment);
    {
        auto device = OpenDevice(0, kDirectSegment);
        ASSERT_NE(device, nullptr);
        device->SetDirectWrite(true);
        ASSERT_TRUE(device->CreateSegment(0).ok());
        std::uint64_t at = kSegmentHeaderSize;
        std::uint32_t state = 12345;
        const auto next = [&] {
            state = state * 1664525u + 1013904223u;
            return state >> 8;
        };
        for (int i = 0; at < kDirectSegment - 9000; ++i) {
            const std::size_t n = 8 * (1 + next() % 1100);  // 8 bytes to 8.8 KiB
            const std::vector<std::byte> bytes = Pattern(n, static_cast<std::uint8_t>(i));
            ASSERT_TRUE(device->WriteAt(0, at, bytes).ok());
            std::copy(bytes.begin(), bytes.end(), model.begin() + static_cast<std::ptrdiff_t>(at));
            at += n;
            if (next() % 3 == 0) ASSERT_TRUE(device->Sync().ok());
            if (next() % 17 == 0) {
                EXPECT_EQ(ReadAll(*device, 0, kDirectSegment), model) << "at " << at;
            }
        }
        ASSERT_TRUE(device->Sync().ok());
        EXPECT_EQ(ReadAll(*device, 0, kDirectSegment), model);
    }
    auto reopened = OpenDevice(0, kDirectSegment);
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(ReadAll(*reopened, 0, kDirectSegment), model);
}

TEST_F(FileLogDeviceTest, DirectWriteAwayFromTheRunKeepsItsNeighbours) {
    // A write that does not touch the staged run - the open's marker, a
    // header - starts a run whose edge blocks are the file's.
    std::vector<std::byte> model(kDirectSegment);
    auto device = OpenDevice(0, kDirectSegment);
    ASSERT_NE(device, nullptr);
    device->SetDirectWrite(true);
    ASSERT_TRUE(device->CreateSegment(0).ok());
    const auto write = [&](std::uint64_t at, std::size_t n, std::uint8_t seed) {
        const std::vector<std::byte> bytes = Pattern(n, seed);
        ASSERT_TRUE(device->WriteAt(0, at, bytes).ok());
        std::copy(bytes.begin(), bytes.end(), model.begin() + static_cast<std::ptrdiff_t>(at));
    };
    write(20000, 9000, 1);  // blocks 4 to 7, both edges partial
    ASSERT_TRUE(device->Sync().ok());
    write(20480 + 8, 16, 2);  // inside what is on the device
    write(100, 24, 3);        // below it, unsynced run behind
    write(4096, 4096, 4);     // one whole block, no edge to read
    write(8192, 0, 5);        // nothing
    write(28000, 2000, 6);    // overlaps the first write's tail and passes it
    EXPECT_EQ(ReadAll(*device, 0, kDirectSegment), model);
    ASSERT_TRUE(device->Sync().ok());
    EXPECT_EQ(ReadAll(*device, 0, kDirectSegment), model);
    device.reset();
    auto reopened = OpenDevice(0, kDirectSegment);
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(ReadAll(*reopened, 0, kDirectSegment), model);
}

TEST_F(FileLogDeviceTest, DirectBytesNoSyncCoveredAreWrittenAtACleanClose) {
    const std::vector<std::byte> written = Pattern(700, 9);
    {
        auto device = OpenDevice(0, kDirectSegment);
        ASSERT_NE(device, nullptr);
        device->SetDirectWrite(true);
        ASSERT_TRUE(device->CreateSegment(0).ok());
        ASSERT_TRUE(device->WriteAt(0, kSegmentHeaderSize, written).ok());
    }
    auto reopened = OpenDevice(0, kDirectSegment);
    ASSERT_NE(reopened, nullptr);
    std::vector<std::byte> read(written.size());
    ASSERT_TRUE(reopened->ReadAt(0, kSegmentHeaderSize, read).ok());
    EXPECT_EQ(read, written);
}

TEST_F(FileLogDeviceTest, DirectSyncSyncsOnlyTheSegmentsWrittenSinceTheirLastSync) {
    auto device = OpenDevice(0, kDirectSegment);
    ASSERT_NE(device, nullptr);
    device->SetDirectWrite(true);
    for (std::uint64_t s = 0; s < 3; ++s) ASSERT_TRUE(device->CreateSegment(s).ok());
    ASSERT_TRUE(device->Sync().ok());
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize, Pattern(64, 1)).ok());
    EXPECT_EQ(SyncReport(*device).synced, 1u);
    EXPECT_EQ(SyncReport(*device).synced, 0u);
    // A roll before the sync: both segments are written out by it.
    ASSERT_TRUE(device->WriteAt(1, kSegmentHeaderSize + 64, Pattern(64, 2)).ok());
    ASSERT_TRUE(device->WriteAt(2, kSegmentHeaderSize, Pattern(64, 3)).ok());
    EXPECT_EQ(SyncReport(*device).synced, 2u);
}

TEST_F(FileLogDeviceTest, DirectWritesRacingSyncsAreAllOnTheDeviceAfterTheLastSync) {
    // One appender (the stream serializes `WriteAt`) beside a syncer, as a
    // reactor's flush runs beside the writer thread.
    std::vector<std::byte> model(kDirectSegment);
    {
        auto device = OpenDevice(0, kDirectSegment);
        ASSERT_NE(device, nullptr);
        device->SetDirectWrite(true);
        ASSERT_TRUE(device->CreateSegment(0).ok());
        std::atomic<bool> done{false};
        std::atomic<bool> sync_failed{false};
        std::thread syncer([&] {
            while (!done.load(std::memory_order_acquire)) {
                if (!device->Sync().ok()) sync_failed.store(true);
            }
        });
        std::uint64_t at = kSegmentHeaderSize;
        for (int i = 0; at + 600 < kDirectSegment; ++i) {
            const std::size_t n = 8 * (1 + static_cast<std::size_t>(i % 70));
            const std::vector<std::byte> bytes = Pattern(n, static_cast<std::uint8_t>(i));
            ASSERT_TRUE(device->WriteAt(0, at, bytes).ok());
            std::copy(bytes.begin(), bytes.end(), model.begin() + static_cast<std::ptrdiff_t>(at));
            at += n;
        }
        done.store(true, std::memory_order_release);
        syncer.join();
        EXPECT_FALSE(sync_failed.load());
        ASSERT_TRUE(device->Sync().ok());
    }
    auto reopened = OpenDevice(0, kDirectSegment);
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(ReadAll(*reopened, 0, kDirectSegment), model);
}

'''
s=s[:-len(tail)]+new+tail
open(p,'w').write(s)

p='tests/config_file_test.cpp'
s=open(p).read()
anchor='    // `wal_sync_gap_us` (`wal/writer.hpp`, "The sync gap"): 800'
i=s.index(anchor)
# find start of enclosing TEST
t=s.rfind('\nTEST',0,i)
add='''
TEST(ConfigFileTest, WalLogWriteIsBufferedOrDirect) {
    // `wal_log_write` (`wal/file_log_device.hpp`, `SetDirectWrite`):
    // `buffered` unless `direct` is asked for; any other spelling is refused
    // by name.
    Expeditor::Config config;
    EXPECT_FALSE(config.wal_log_write_direct);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_log_write = direct\\n")).ok());
    EXPECT_TRUE(config.wal_log_write_direct);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_log_write = buffered\\n")).ok());
    EXPECT_FALSE(config.wal_log_write_direct);
    const Status bad = config.ApplyFile(WithPool("wal_log_write = fua\\n"));
    EXPECT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("wal_log_write"), std::string::npos) << bad.message();
}
'''
s=s[:t]+'\n'+add.rstrip('\n')+'\n'+s[t:]
open(p,'w').write(s)
print('ok')
