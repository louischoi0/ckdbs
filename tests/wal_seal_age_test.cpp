// HA-AA-001-S2 - `wal_seal_interval_s`: when a segment is due for its age
// (`wal/seal_age.hpp`), and the seal that opens the next segment in the same
// hold (`WalStream::SealAndRoll`). The tick over both is expeditor_test's.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "kds/wal/log_scanner.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/seal_age.hpp"
#include "kds/wal/stream.hpp"

namespace kds::wal {
namespace {

using Ask = SealAge::Ask;

constexpr std::uint64_t kSize = 1024 * 1024;
constexpr sched::MonoTimeNs kTick = 100;
constexpr sched::MonoTimeNs kInterval = 10'000;
constexpr Lsn At(std::uint64_t segment, std::uint64_t past_header) {
    return segment * kSize + kSegmentHeaderSize + past_header;
}

// A mount that left nothing in segment 3, so its cells start from no commit.
SealAge Fresh() { return SealAge(kInterval, kTick, kSize, At(3, 0), 1'000); }

TEST(WalSealAgeTest, WhatTheMountLeftIsHalfItsIntervalOldAtTheFirstLook) {
    SealAge age(kInterval, kTick, kSize, At(3, 64), 20'000);
    EXPECT_EQ(age.Look(20'100, At(3, 64), 0), Ask::kPrepare);
    EXPECT_EQ(age.Look(24'800, At(3, 64), 0), Ask::kPrepare);
    EXPECT_EQ(age.Look(24'900, At(3, 64), 0), Ask::kSeal);
    EXPECT_EQ(age.segment(), 3u);
    // Left unsealed - the archive is behind - it stays due.
    EXPECT_EQ(age.Look(25'200, At(3, 64), 0), Ask::kSeal);
    // Sealed, the segment after it holds no commit.
    EXPECT_EQ(age.Look(25'300, At(4, 0), 0), Ask::kNone);
}

TEST(WalSealAgeTest, AFreshVolumesFirstSegmentHoldsNoCommit) {
    SealAge age(kInterval, kTick, kSize, At(0, 0), 1'000);
    EXPECT_EQ(age.Look(900'000, At(0, 0), 0), Ask::kNone);
}

TEST(WalSealAgeTest, ACommitIsDueInsideTheIntervalCountedFromTheLastLookWithout) {
    SealAge age = Fresh();
    EXPECT_EQ(age.Look(2'000, At(3, 0), 0), Ask::kNone);
    // Seen at 2,100, it may be as old as 2,000: due so that the seal begins
    // before 12,000.
    EXPECT_EQ(age.Look(2'100, At(3, 200), At(3, 64)), Ask::kNone);
    EXPECT_EQ(age.Look(6'900, At(3, 200), At(3, 64)), Ask::kNone);
    EXPECT_EQ(age.Look(7'000, At(3, 200), At(3, 64)), Ask::kPrepare);
    // The newest commit does not move the first one's age.
    EXPECT_EQ(age.Look(11'800, At(3, 900), At(3, 800)), Ask::kPrepare);
    EXPECT_EQ(age.Look(11'900, At(3, 900), At(3, 800)), Ask::kSeal);
}

TEST(WalSealAgeTest, RecordsWithNoCommitAreNeverDue) {
    SealAge age = Fresh();
    // A checkpoint's records in segment 3, the last commit in segment 2.
    for (sched::MonoTimeNs now = 2'000; now < 20 * kInterval; now += kTick) {
        ASSERT_EQ(age.Look(now, At(3, 4'096), At(2, 64)), Ask::kNone) << now;
    }
}

TEST(WalSealAgeTest, ALogThatRollsOnItsOwnIsNeverDue) {
    SealAge age = Fresh();
    std::uint64_t segment = 3;
    for (sched::MonoTimeNs now = 2'000; now < 20 * kInterval; now += kTick) {
        if (now % (kInterval / 4) == 0) ++segment;
        ASSERT_EQ(age.Look(now, At(segment, 200), At(segment, 64)), Ask::kNone) << now;
    }
}

TEST(WalSealAgeTest, ASegmentFilledToItsLastByteIsStillTheOneThatAges) {
    SealAge age = Fresh();
    EXPECT_EQ(age.Look(2'000, At(3, 0), 0), Ask::kNone);
    EXPECT_EQ(age.Look(2'100, 4 * kSize, At(3, 64)), Ask::kNone);
    EXPECT_EQ(age.Look(12'000, 4 * kSize, At(3, 64)), Ask::kSeal);
    EXPECT_EQ(age.segment(), 3u);
}

class WalSealAndRollTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto device = MemoryLogDevice::Create(kSize);
        ASSERT_TRUE(device.ok());
        device_ = std::move(device.value());
        auto stream = WalStream::Open(device_.get());
        ASSERT_TRUE(stream.ok());
        stream_ = std::move(stream.value());
    }

    Lsn Append(std::size_t payload) {
        const std::vector<std::byte> bytes(payload, std::byte{0x5A});
        auto lsn = stream_->Append({RecordType::kHeapInsert, 7, 42, 0}, bytes);
        EXPECT_TRUE(lsn.ok()) << lsn.status().message();
        return lsn.ok() ? lsn.value() : kNoLsn;
    }

    std::unique_ptr<MemoryLogDevice> device_;
    std::unique_ptr<WalStream> stream_;
};

TEST_F(WalSealAndRollTest, TheNextSegmentExistsAndTheSealedOneIsDurable) {
    const Lsn first = Append(100);
    RollRecord roll;
    ASSERT_TRUE(stream_->SealAndRoll(0, &roll).ok());
    EXPECT_EQ(roll.segment_no, 1u);
    EXPECT_EQ(device_->end_segment(), 2u);
    EXPECT_EQ(stream_->append_lsn(), kSize + kSegmentHeaderSize);
    EXPECT_GT(stream_->durable_lsn(), first);
    EXPECT_FALSE(stream_->rolling());
    // A sync with nothing staged carries the durable point past the segment,
    // which is what the archive reads.
    ASSERT_TRUE(stream_->Sync().ok());
    EXPECT_EQ(stream_->durable_lsn() / kSize, 1u);

    // Another ask for segment 0 finds the log past it.
    RollRecord none;
    ASSERT_TRUE(stream_->SealAndRoll(0, &none).ok());
    EXPECT_EQ(none.end_ns, 0u);
    EXPECT_EQ(device_->end_segment(), 2u);

    // A power cut here leaves a log that a reopen reads through both.
    stream_.reset();
    device_->Crash();
    auto again = WalStream::Open(device_.get());
    ASSERT_TRUE(again.ok()) << again.status().message();
    EXPECT_EQ(again.value()->append_lsn(), kSize + kSegmentHeaderSize);
    auto scanned = ScanLogToEnd(*device_, 0, kSegmentHeaderSize);
    ASSERT_TRUE(scanned.ok()) << scanned.status().message();
    EXPECT_EQ(scanned.value().end_lsn, kSize + kSegmentHeaderSize);
    EXPECT_FALSE(scanned.value().stopped_early);
}

TEST_F(WalSealAndRollTest, ASegmentFilledToItsLastByteAndASealedOneBothRoll) {
    // To the byte: what is left of segment 0 is one record.
    while (kSize - stream_->append_lsn() > 100'000) (void)Append(50'000 - kRecordHeaderSize);
    (void)Append(kSize - stream_->append_lsn() - kRecordHeaderSize);
    ASSERT_EQ(stream_->append_lsn(), kSize);
    ASSERT_TRUE(stream_->SealAndRoll(0).ok());
    EXPECT_EQ(device_->end_segment(), 2u);

    // Sealed by a backup's stop, with no append after it.
    (void)Append(100);
    ASSERT_TRUE(stream_->Seal().ok());
    ASSERT_TRUE(stream_->SealAndRoll(1).ok());
    EXPECT_EQ(device_->end_segment(), 3u);
    EXPECT_FALSE(stream_->sealed());
}

TEST_F(WalSealAndRollTest, ARollThatFailsStopsTheLog) {
    (void)Append(100);
    device_->FailNextSync(Status::IoError("injected"));
    EXPECT_FALSE(stream_->SealAndRoll(0).ok());
    EXPECT_TRUE(stream_->stopped());
    EXPECT_FALSE(stream_->SealAndRoll(0).ok());
}

}  // namespace
}  // namespace kds::wal
