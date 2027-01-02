#include "kds/wal/log_scanner.hpp"

#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <utility>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/wal/file_log_device.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/stream.hpp"

// RC01 - reading a stream back across segments
// (docs/workplan-wal-recovery.md).
//
// The three properties this task exists to establish, and they are the
// three a recovery phase would otherwise have to assume:
//
//   1. what was appended is what comes back, in order, with nothing lost
//      at a segment boundary and nothing delivered twice;
//   2. a torn tail stops the scan cleanly and says so, at *every* byte
//      offset of the last record rather than at one convenient one;
//   3. a segment header that does not belong to this stream fails the
//      scan, because that is not a crash - it is a different log.
//
// The scans below are driven against streams built by WalStream itself
// rather than by hand-written bytes. That is deliberate: a reader tested
// against a fixture the reader's own author encoded proves the author's
// idea of the format, not the format.

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegmentSize = kMinSegmentSize;  // the stream's floor (`stream.hpp`)

std::vector<std::byte> Payload(std::size_t n, unsigned char fill) {
    return std::vector<std::byte>(n, static_cast<std::byte>(fill));
}

// Collects every record a scan yields, so a test can compare against what
// it appended.
struct Collected {
    std::vector<RecordType> types;
    std::vector<Lsn> lsns;
    std::vector<std::uint64_t> txn_ids;
    std::vector<std::vector<std::byte>> payloads;

    RecordVisitor Visitor() {
        return [this](const DecodedRecord& r) {
            types.push_back(r.type());
            lsns.push_back(r.header.lsn);
            txn_ids.push_back(r.header.txn_id);
            // Copied on purpose: the payload views the scanner's segment
            // buffer and does not outlive the call (log_scanner.hpp).
            payloads.emplace_back(r.payload.begin(), r.payload.end());
            return Status::OK();
        };
    }
};

class LogScannerTest : public ::testing::Test {
protected:
    std::unique_ptr<MemoryLogDevice> device_ =
        std::move(MemoryLogDevice::Create(kSegmentSize).value());
};

// ---- The tail visitor ----------------------------------------------------

TEST_F(LogScannerTest, TheTailVisitorIsHandedThePastEndOfAnUnsealedSegmentOnce) {
    // `WalStream::Open`'s scrub reads the tail out of the scan's own buffer:
    // once, at the end's offset, to the segment's end - and never for a
    // sealed segment, where nothing past the PAD is the stream's.
    Lsn end = 0;
    {
        auto stream = WalStream::Open(device_.get(), /*core_id=*/0);
        ASSERT_TRUE(stream.ok()) << stream.status().message();
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 100}, Payload(64, 1)).ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
        end = stream.value()->append_lsn();
    }
    int calls = 0;
    const TailVisitor tail = [&](std::uint64_t segment, std::uint64_t offset,
                                 std::span<const std::byte> past_end) {
        ++calls;
        EXPECT_EQ(segment, 0u);
        EXPECT_EQ(offset, end % kSegmentSize);
        EXPECT_EQ(past_end.size(), kSegmentSize - offset);
        return Status::OK();
    };
    auto unsealed = ScanLogToEnd(*device_, /*core_id=*/0, /*from_lsn=*/0, tail);
    ASSERT_TRUE(unsealed.ok()) << unsealed.status().message();
    EXPECT_EQ(unsealed.value().end_lsn, end);
    EXPECT_EQ(calls, 1);

    {
        auto stream = WalStream::Open(device_.get(), /*core_id=*/0);
        ASSERT_TRUE(stream.ok()) << stream.status().message();
        ASSERT_TRUE(stream.value()->Seal().ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    calls = 0;
    auto sealed = ScanLogToEnd(*device_, /*core_id=*/0, /*from_lsn=*/0, tail);
    ASSERT_TRUE(sealed.ok()) << sealed.status().message();
    EXPECT_TRUE(sealed.value().sealed);
    EXPECT_EQ(calls, 0) << "nothing past a PAD is handed to the tail visitor";
}

// ---- 1. Round trip, including across a roll ------------------------------

TEST_F(LogScannerTest, ReadsBackExactlyWhatWasAppended) {
    std::vector<Lsn> appended;
    {
        auto stream = WalStream::Open(device_.get(), /*core_id=*/0);
        ASSERT_TRUE(stream.ok()) << stream.status().message();
        for (int i = 0; i < 8; ++i) {
            auto lsn = stream.value()->Append(
                {RecordType::kHeapInsert, static_cast<std::uint64_t>(i + 1), 100u + i},
                Payload(64, static_cast<unsigned char>(i)));
            ASSERT_TRUE(lsn.ok()) << lsn.status().message();
            appended.push_back(lsn.value());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    Collected got;
    auto outcome = ScanLog((*device_), /*core_id=*/0, /*from_lsn=*/0, got.Visitor());
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();

    EXPECT_EQ(outcome.value().records, appended.size());
    ASSERT_EQ(got.lsns.size(), appended.size());
    EXPECT_EQ(got.lsns, appended);
    for (std::size_t i = 0; i < got.types.size(); ++i) {
        EXPECT_EQ(got.types[i], RecordType::kHeapInsert);
        EXPECT_EQ(got.txn_ids[i], i + 1);
        EXPECT_EQ(got.payloads[i], Payload(64, static_cast<unsigned char>(i)));
    }
    EXPECT_FALSE(outcome.value().stopped_early);
}

TEST_F(LogScannerTest, CrossesASegmentBoundaryLosingAndDuplicatingNothing) {
    // Payloads sized so the segment rolls several times: the boundary is
    // the case a one-buffer reader cannot see at all.
    constexpr std::size_t kBig = 3000;
    std::vector<Lsn> appended;
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok()) << stream.status().message();
        for (int i = 0; device_->end_segment() < 3; ++i) {
            auto lsn = stream.value()->Append({RecordType::kHeapInsert, 7, 1},
                                              Payload(kBig, static_cast<unsigned char>(i)));
            ASSERT_TRUE(lsn.ok()) << lsn.status().message();
            appended.push_back(lsn.value());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    ASSERT_GT(device_->end_segment(), 1u) << "the fixture did not roll; the test proves nothing";

    Collected got;
    auto outcome = ScanLog((*device_), 0, 0, got.Visitor());
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();

    EXPECT_EQ(got.lsns, appended);
    EXPECT_EQ(outcome.value().records, appended.size());
    for (std::size_t i = 0; i < got.payloads.size(); ++i) {
        EXPECT_EQ(got.payloads[i], Payload(kBig, static_cast<unsigned char>(i)))
            << "record " << i << " came back with another record's bytes";
    }
}

TEST_F(LogScannerTest, ASegmentSealedWithNoRoomForAPadStillContinuesIntoTheNext) {
    // **The boundary case the test above cannot reach, and the one that cost
    // acknowledged rows.**
    //
    // `WalStream::Seal` writes its PAD only when the tail can hold a record
    // header; a shorter tail is left as the zeroes the segment was created
    // with, which is a seal with no marker. The scanner used to read that as a
    // torn tail and return - silently dropping **every record in every later
    // segment**. Recovery reported it as rows missing after a restart, and
    // SIM04's crash loop found it at 3500 ops once a run rolled a segment.
    //
    // 3000-byte payloads (the test above) always leave room for a marker, so
    // the tail is landed on deliberately here: fill the segment until fewer
    // than `kRecordHeaderSize` bytes remain, then keep appending.
    std::vector<Lsn> appended;
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok()) << stream.status().message();

        // Land the tail on **exactly** 24 bytes - below `kRecordHeaderSize`,
        // so no marker can be written, and a multiple of `kRecordAlignment`,
        // so it is reachable at all. Landing merely "near" the end would leave
        // room for a PAD and the test would pass through the marker path,
        // proving nothing about the case it is named for.
        constexpr std::uint64_t kTail = 24;
        static_assert(kTail < kRecordHeaderSize && kTail % kRecordAlignment == 0);
        auto remaining = [&] {
            return kSegmentSize - (stream.value()->append_lsn() % kSegmentSize);
        };
        auto append = [&](std::size_t payload) {
            auto lsn = stream.value()->Append({RecordType::kHeapInsert, 7, 1},
                                              Payload(payload, 0xA1));
            ASSERT_TRUE(lsn.ok()) << lsn.status().message();
            appended.push_back(lsn.value());
        };
        while (remaining() - kTail > kRecordHeaderSize + 2048) {
            append(2048);
        }
        // One last record sized to leave the tail exactly. Every quantity here
        // is a multiple of the alignment, so this is arithmetic and not a
        // search.
        const std::uint64_t last = remaining() - kTail;
        ASSERT_GE(last, kRecordHeaderSize);
        ASSERT_EQ((last - kRecordHeaderSize) % kRecordAlignment, 0u);
        append(static_cast<std::size_t>(last - kRecordHeaderSize));
        ASSERT_EQ(remaining(), kTail) << "the tail was not landed on; a PAD may still fit";

        // Now roll, with a tail too short for a marker, and write past it.
        for (int i = 0; i < 4; ++i) {
            auto lsn = stream.value()->Append({RecordType::kHeapInsert, 9, 2},
                                              Payload(64, static_cast<unsigned char>(i)));
            ASSERT_TRUE(lsn.ok()) << lsn.status().message();
            appended.push_back(lsn.value());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    ASSERT_GT(device_->end_segment(), 1u) << "the fixture did not roll; the test proves nothing";

    Collected got;
    auto outcome = ScanLog((*device_), 0, 0, got.Visitor());
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();

    // Every record, including the four past the unmarked seal. Before the fix
    // the scan returned at the boundary and `got.lsns` held only the first
    // segment's - a clean success reporting a truncated stream, which is the
    // worst shape a recovery input can have.
    EXPECT_EQ(got.lsns, appended);
    EXPECT_EQ(outcome.value().records, appended.size());
    EXPECT_FALSE(outcome.value().stopped_early)
        << "an unmarked seal is not a torn tail; reporting one hides a complete stream";
}

TEST_F(LogScannerTest, APadMarkerIsFramingAndNeverReachesTheVisitor) {
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        ASSERT_TRUE(stream.value()->Seal().ok());  // writes the PAD
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 2, 2}).ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    Collected got;
    auto outcome = ScanLog((*device_), 0, 0, got.Visitor());
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();

    ASSERT_EQ(got.types.size(), 2u);
    EXPECT_EQ(got.types[0], RecordType::kHeapInsert);
    EXPECT_EQ(got.types[1], RecordType::kHeapInsert);
    EXPECT_EQ(got.txn_ids[1], 2u) << "the record after the seal was not reached";
}

// ---- 2. The torn tail, at every byte offset ------------------------------

TEST_F(LogScannerTest, ATornTailStopsCleanlyAtEveryByteOffsetOfTheLastRecord) {
    // Build a stream, then truncate its last record one byte at a time.
    // A single truncation point would pass against a reader that happens
    // to fail on the byte it chose.
    std::vector<std::byte> good_segment;
    Lsn last_lsn = 0;
    std::uint64_t last_len = 0;
    {
        auto device_owned = MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(device_owned.ok()) << device_owned.status().message();
        MemoryLogDevice& device = *device_owned.value();
        auto stream = WalStream::Open(&device, 0);
        ASSERT_TRUE(stream.ok());
        for (int i = 0; i < 4; ++i) {
            auto lsn = stream.value()->Append({RecordType::kHeapInsert, 1, 1}, Payload(32, 0xAB));
            ASSERT_TRUE(lsn.ok());
            last_lsn = lsn.value();
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
        last_len = stream.value()->durable_lsn() - last_lsn;

        good_segment.resize(static_cast<std::size_t>(kSegmentSize));
        ASSERT_TRUE(device.ReadAt(0, 0, good_segment).ok());
    }
    ASSERT_GT(last_len, 0u);

    for (std::uint64_t cut = 1; cut <= last_len; ++cut) {
        auto device_owned = MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(device_owned.ok()) << device_owned.status().message();
        MemoryLogDevice& device = *device_owned.value();
        ASSERT_TRUE(device.CreateSegment(0).ok());
        // Everything up to the last record, plus `last_len - cut` of it.
        std::vector<std::byte> truncated = good_segment;
        const std::size_t keep = static_cast<std::size_t>(last_lsn + (last_len - cut));
        for (std::size_t i = keep; i < truncated.size(); ++i) {
            truncated[i] = std::byte{0};
        }
        ASSERT_TRUE(device.WriteAt(0, 0, truncated).ok());

        Collected got;
        auto outcome = ScanLog(device, 0, 0, got.Visitor());
        ASSERT_TRUE(outcome.ok()) << "cut " << cut << ": " << outcome.status().message();
        // The three records before it always survive; the torn one never
        // reaches the visitor.
        EXPECT_EQ(outcome.value().records, 3u) << "cut " << cut;
        EXPECT_EQ(outcome.value().end_lsn, last_lsn) << "cut " << cut;
    }
}

TEST_F(LogScannerTest, AZeroedTailIsACleanEndNotATornOne) {
    // Bytes never written read as zeroes, which is what a fresh segment's
    // slack is. That must read as "the stream ends here", not as damage.
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    auto outcome = ScanLogToEnd((*device_), 0, 0);
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();
    EXPECT_EQ(outcome.value().records, 1u);
    EXPECT_FALSE(outcome.value().stopped_early);
}

// ---- Damage below the last segment (AUDIT_001 18-2) ----------------------

// Every segment but the last was sealed and synced before the next existed
// (wal.md §4.1), so one that ends in neither a seal nor a tail too short for
// one is damaged media: refused, naming it, where it used to end the scan
// with every later segment unread - whatever the damage reads as.
TEST_F(LogScannerTest, AnEarlierSegmentThatEndsUnsealedIsCorruptionNotATornTail) {
    for (const bool zeroed : {false, true}) {
        SCOPED_TRACE(zeroed ? "a zeroed run" : "a flipped byte");
        auto owned = MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(owned.ok());
        MemoryLogDevice& device = *owned.value();
        std::vector<Lsn> lsns;
        {
            auto stream = WalStream::Open(&device, 0);
            ASSERT_TRUE(stream.ok());
            while (device.end_segment() < 3) {
                auto lsn = stream.value()->Append({RecordType::kHeapInsert, 1, 1},
                                                  Payload(4096, 0x41));
                ASSERT_TRUE(lsn.ok()) << lsn.status().message();
                lsns.push_back(lsn.value());
            }
            ASSERT_TRUE(stream.value()->Sync().ok());
        }
        const Lsn hit = lsns[5];  // in segment 0, with segments 1 and 2 after it
        ASSERT_LT(hit, kSegmentSize);
        if (zeroed) {
            ASSERT_TRUE(device.WriteAt(0, hit, Payload(4096, 0)).ok());
        } else {
            ASSERT_TRUE(device.WriteAt(0, hit + 100, Payload(1, 0x7f)).ok());
        }
        auto outcome = ScanLogToEnd(device, 0, 0);
        ASSERT_FALSE(outcome.ok()) << "ended at lsn " << outcome.value().end_lsn;
        EXPECT_EQ(outcome.status().code(), StatusCode::kCorruption);
        EXPECT_NE(outcome.status().message().find("segment 0"), std::string::npos)
            << outcome.status().message();
        EXPECT_NE(outcome.status().message().find(std::to_string(hit)), std::string::npos)
            << outcome.status().message();
        // A scan that starts past the damage reads the rest.
        EXPECT_TRUE(ScanLogToEnd(device, 0, kSegmentSize + kSegmentHeaderSize).ok());
    }
}

// What a crash, the pool and the recycler leave behind, none of it damage:
// each ends the scan where the stream ends. The unmarked seal, the recycled
// front and the adopted, unnamed segment have cells of their own
// (`ASegmentSealedWithNoRoomForAPad...`, `AStreamReopensOverARun...`,
// `wal_segment_adopt_test.cpp`).
TEST_F(LogScannerTest, TheShapesACrashCanLeaveAreNotRefused) {
    const auto fill_to = [](WalStream& stream, LogDevice& device, std::uint64_t segments) {
        Lsn last = 0;
        while (device.end_segment() < segments) {
            auto lsn = stream.Append({RecordType::kHeapInsert, 1, 1}, Payload(4096, 0x41));
            EXPECT_TRUE(lsn.ok()) << lsn.status().message();
            if (!lsn.ok()) break;
            last = lsn.value();
        }
        EXPECT_TRUE(stream.Sync().ok());
        return last;
    };
    {
        SCOPED_TRACE("a roll cut after the next segment's creation: it holds a header alone");
        auto owned = MemoryLogDevice::Create(kSegmentSize);
        auto stream = WalStream::Open(owned.value().get(), 0);
        ASSERT_TRUE(stream.ok());
        fill_to(*stream.value(), *owned.value(), 2);
        ASSERT_TRUE(stream.value()->SealAndRoll(1).ok());
        ASSERT_EQ(owned.value()->end_segment(), 3u);
        auto outcome = ScanLogToEnd(*owned.value(), 0, 0);
        ASSERT_TRUE(outcome.ok()) << outcome.status().message();
        EXPECT_EQ(outcome.value().end_lsn, 2 * kSegmentSize + kSegmentHeaderSize);
    }
    {
        SCOPED_TRACE("a roll cut between the seal and the creation");
        auto owned = MemoryLogDevice::Create(kSegmentSize);
        auto stream = WalStream::Open(owned.value().get(), 0);
        ASSERT_TRUE(stream.ok());
        fill_to(*stream.value(), *owned.value(), 2);
        ASSERT_TRUE(stream.value()->Seal().ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
        auto outcome = ScanLogToEnd(*owned.value(), 0, 0);
        ASSERT_TRUE(outcome.ok()) << outcome.status().message();
        EXPECT_TRUE(outcome.value().sealed);
        EXPECT_EQ(outcome.value().end_lsn, 2 * kSegmentSize);
    }
    {
        SCOPED_TRACE("a torn record in the last segment, sealed ones before it");
        auto owned = MemoryLogDevice::Create(kSegmentSize);
        auto stream = WalStream::Open(owned.value().get(), 0);
        ASSERT_TRUE(stream.ok());
        const Lsn last = fill_to(*stream.value(), *owned.value(), 3);
        ASSERT_TRUE(owned.value()->WriteAt(2, last % kSegmentSize + 100, Payload(1, 0x7f)).ok());
        auto outcome = ScanLogToEnd(*owned.value(), 0, 0);
        ASSERT_TRUE(outcome.ok()) << outcome.status().message();
        EXPECT_TRUE(outcome.value().stopped_early);
        EXPECT_EQ(outcome.value().end_lsn, last);
    }
    {
        SCOPED_TRACE("recycled bodies: an earlier segment's bytes past each end");
        auto owned = MemoryLogDevice::Create(kSegmentSize);
        MemoryLogDevice& device = *owned.value();
        device.BeginRun(BodyPool::kOn);
        auto stream = WalStream::Open(&device, 0);
        ASSERT_TRUE(stream.ok());
        fill_to(*stream.value(), device, 4);
        ASSERT_TRUE(stream.value()->DetachBelow(3 * kSegmentSize).ok());
        ASSERT_TRUE(device.ReclaimDetached().ok());
        // Each sealed short of its end, so what lies past the PAD and past
        // the stream's end is the body's former segment's.
        for (std::uint64_t segment = 3; segment < 6; ++segment) {
            ASSERT_TRUE(stream.value()->SealAndRoll(segment).ok());
            ASSERT_TRUE(
                stream.value()->Append({RecordType::kHeapInsert, 1, 1}, Payload(64, 1)).ok());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
        ASSERT_GE(device.body_pool().taken, 2u) << "no body was recycled; the shape is not built";
        auto outcome = ScanLogToEnd(device, 0, 3 * kSegmentSize + kSegmentHeaderSize);
        ASSERT_TRUE(outcome.ok()) << outcome.status().message();
        EXPECT_EQ(outcome.value().last_segment, 6u);
        EXPECT_EQ(outcome.value().end_lsn, stream.value()->append_lsn());
    }
    {
        SCOPED_TRACE("a body built ahead, and a creation cut before its rename");
        const std::filesystem::path dir =
            std::filesystem::temp_directory_path() /
            ("kds_scan_shapes_" + std::to_string(::getpid()));
        std::filesystem::remove_all(dir);
        {
            auto device = FileLogDevice::Open(kUnnamedVolumeId, dir.string(), 0, kSegmentSize);
            ASSERT_TRUE(device.ok()) << device.status().message();
            auto stream = WalStream::Open(device.value().get(), 0);
            ASSERT_TRUE(stream.ok());
            fill_to(*stream.value(), *device.value(), 2);
        }
        std::filesystem::copy_file(dir / FileLogDevice::SegmentFileName(0, 1),
                                   dir / (FileLogDevice::SegmentFileName(0, 2) + ".tmp"),
                                   std::filesystem::copy_options::overwrite_existing);
        auto device = FileLogDevice::Open(kUnnamedVolumeId, dir.string(), 0, kSegmentSize);
        ASSERT_TRUE(device.ok()) << device.status().message();
        EXPECT_EQ(device.value()->end_segment(), 2u);
        auto outcome = ScanLogToEnd(*device.value(), 0, 0);
        ASSERT_TRUE(outcome.ok()) << outcome.status().message();
        EXPECT_EQ(outcome.value().last_segment, 1u);
        EXPECT_FALSE(outcome.value().sealed);
        device.value().reset();
        std::filesystem::remove_all(dir);
    }
}

// ---- 3. A foreign segment fails the scan, and is not a torn tail --------

TEST_F(LogScannerTest, ASegmentBelongingToAnotherCoreIsCorruptionNotAnEnd) {
    {
        auto stream = WalStream::Open(device_.get(), /*core_id=*/3);
        ASSERT_TRUE(stream.ok());
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    // Scanned as core 0's stream: same bytes, wrong owner.
    auto outcome = ScanLogToEnd((*device_), /*core_id=*/0, 0);
    ASSERT_FALSE(outcome.ok());
    EXPECT_EQ(outcome.status().code(), StatusCode::kCorruption) << outcome.status().message();
    EXPECT_NE(outcome.status().message().find("belongs to core 3"), std::string::npos)
        << outcome.status().message();
}

// ---- Start position ------------------------------------------------------

TEST_F(LogScannerTest, AScanStartsAtTheGivenLsnAndNotBefore) {
    std::vector<Lsn> appended;
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        for (int i = 0; i < 6; ++i) {
            auto lsn = stream.value()->Append(
                {RecordType::kHeapInsert, static_cast<std::uint64_t>(i + 1), 1}, Payload(48, 0));
            ASSERT_TRUE(lsn.ok());
            appended.push_back(lsn.value());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    Collected got;
    auto outcome = ScanLog((*device_), 0, appended[3], got.Visitor());
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();
    EXPECT_EQ(outcome.value().records, 3u);
    ASSERT_EQ(got.lsns.size(), 3u);
    EXPECT_EQ(got.lsns[0], appended[3]);
    EXPECT_EQ(got.txn_ids[0], 4u);
}

TEST_F(LogScannerTest, AnLsnInsideTheHeaderBlockIsRefusedRatherThanRounded) {
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    auto outcome = ScanLogToEnd((*device_), 0, /*from_lsn=*/64);
    ASSERT_FALSE(outcome.ok());
    EXPECT_EQ(outcome.status().code(), StatusCode::kInvalidArgument);
}

TEST_F(LogScannerTest, AnLsnPastEveryCreatedSegmentIsRefused) {
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    auto outcome = ScanLogToEnd((*device_), 0, /*from_lsn=*/kSegmentSize * 9 + kSegmentHeaderSize);
    ASSERT_FALSE(outcome.ok());
    EXPECT_EQ(outcome.status().code(), StatusCode::kInvalidArgument);
}

TEST_F(LogScannerTest, AnEmptyDeviceScansToTheFirstLegalRecordPosition) {
    auto outcome = ScanLogToEnd((*device_), 0, 0);
    ASSERT_TRUE(outcome.ok()) << outcome.status().message();
    EXPECT_EQ(outcome.value().records, 0u);
    EXPECT_EQ(outcome.value().end_lsn, kSegmentHeaderSize);
}

// ---- The visitor's veto --------------------------------------------------

TEST_F(LogScannerTest, AVisitorsErrorStopsTheScanAndIsReturned) {
    // wal.md section 5.2: an unknown record type during replay is a hard
    // recovery error, never skipped. The scanner does not decide that - it
    // gives the phase above it a way to say so.
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        for (int i = 0; i < 4; ++i) {
            ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    int seen = 0;
    auto outcome = ScanLog((*device_), 0, 0, [&seen](const DecodedRecord&) {
        if (++seen == 2) return Status::Corruption("visitor said stop");
        return Status::OK();
    });
    ASSERT_FALSE(outcome.ok());
    EXPECT_EQ(outcome.status().code(), StatusCode::kCorruption);
    EXPECT_EQ(seen, 2) << "the scan kept going after the visitor refused";
}

// ---- The reuse control ---------------------------------------------------

TEST_F(LogScannerTest, TheScannerAndTheAppendPathAgreeAboutTheDurableEnd) {
    // ValidateSegmentHeader is shared with WalStream::ScanTail, and this is
    // the property that sharing exists to keep: a stream reopened for
    // append resumes exactly where a scan says the records end. Without it
    // recovery could replay a record the writer is about to overwrite.
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        for (int i = 0; i < 5; ++i) {
            ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}, Payload(80, 1))
                            .ok());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    auto scanned = ScanLogToEnd((*device_), 0, 0);
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();

    auto reopened = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(reopened.ok()) << reopened.status().message();
    EXPECT_EQ(scanned.value().end_lsn, reopened.value()->append_lsn());
}

TEST_F(LogScannerTest, TheyAlsoAgreeAfterASealedTailSegment) {
    // The sealed case has its own arithmetic on both sides (the stream
    // jumps to the next segment boundary), so it gets its own assertion.
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}).ok());
        ASSERT_TRUE(stream.value()->Seal().ok());
        ASSERT_TRUE(stream.value()->Sync().ok());
    }

    auto scanned = ScanLogToEnd((*device_), 0, 0);
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();
    EXPECT_TRUE(scanned.value().sealed);

    auto reopened = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(reopened.ok()) << reopened.status().message();
    EXPECT_EQ(scanned.value().end_lsn, reopened.value()->append_lsn());
}


// ---- Recycling (BC-S2, BC-R2's backstop) --------------------------------

TEST_F(LogScannerTest, AStartInARecycledSegmentIsCorruptionAndTheLiveRunStillScans) {
    std::vector<Lsn> lsns;
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        // Enough 1 KiB records to roll into a third segment.
        while (device_->end_segment() < 3) {
            auto lsn = stream.value()->Append({RecordType::kHeapInsert, 1, 1}, Payload(1024, 0x41));
            ASSERT_TRUE(lsn.ok()) << lsn.status().message();
            lsns.push_back(lsn.value());
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    ASSERT_GE(device_->end_segment(), 3u);
    ASSERT_TRUE(device_->DetachBelow(1).ok());

    for (const Lsn from : {Lsn{0}, lsns.front()}) {
        auto refused = ScanLogToEnd((*device_), 0, from);
        ASSERT_FALSE(refused.ok()) << "from " << from;
        EXPECT_EQ(refused.status().code(), StatusCode::kCorruption) << refused.status().message();
    }

    const Lsn live = kSegmentSize + kSegmentHeaderSize;
    Collected seen;
    auto scanned = ScanLog((*device_), 0, live, seen.Visitor());
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();
    ASSERT_FALSE(seen.lsns.empty());
    EXPECT_EQ(seen.lsns.front(), live);
    EXPECT_EQ(seen.lsns.back(), lsns.back());
}

TEST_F(LogScannerTest, AStreamReopensOverARunThatDoesNotStartAtZero) {
    Lsn last = 0;
    {
        auto stream = WalStream::Open(device_.get(), 0);
        ASSERT_TRUE(stream.ok());
        while (device_->end_segment() < 3) {
            auto lsn = stream.value()->Append({RecordType::kHeapInsert, 1, 1}, Payload(1024, 0x42));
            ASSERT_TRUE(lsn.ok());
            last = lsn.value();
        }
        ASSERT_TRUE(stream.value()->Sync().ok());
    }
    const std::uint64_t end = device_->end_segment();
    ASSERT_TRUE(device_->DetachBelow(end - 1).ok());
    ASSERT_TRUE(device_->ReclaimDetached().ok());

    auto stream = WalStream::Open(device_.get(), 0);
    ASSERT_TRUE(stream.ok()) << stream.status().message();
    EXPECT_GT(stream.value()->append_lsn(), last) << "resumes at the tail of the last segment";
    // Rolling from here numbers the next segment after the run, not after
    // how many the device holds.
    // A segment's worth of 1 KiB records, so the stream must roll; counted,
    // not looped on `end_segment()`, which is what is under test.
    for (std::uint64_t i = 0; i < kSegmentSize / 1024; ++i) {
        ASSERT_TRUE(stream.value()->Append({RecordType::kHeapInsert, 1, 1}, Payload(1024, 0x43)).ok());
    }
    ASSERT_TRUE(stream.value()->Sync().ok());
    EXPECT_GT(device_->end_segment(), end);
    auto scanned = ScanLogToEnd((*device_), 0, (end - 1) * kSegmentSize + kSegmentHeaderSize);
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();
    EXPECT_FALSE(scanned.value().stopped_early);
}

}  // namespace
}  // namespace kds::wal
