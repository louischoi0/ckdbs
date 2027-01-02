#include "kds/txn/trx_id.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <span>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/latch.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/server/superblock.hpp"

// docs/spec/txn.md section 10-2: ids are monotonic, never 1, never reissued
// across a simulated restart, a crash burns the block remainder, and past
// kMaxTxnId is OutOfRange.

namespace kds::txn {
namespace {

TEST(TrxIdSequenceTest, AFreshDatabaseStartsAtTheFirstUserId) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    EXPECT_EQ(sb.next_trx_id(), catalog::kFirstUserTrxId);
    EXPECT_EQ(catalog::kFirstUserTrxId, 2u);

    TrxIdSequence seq(sb);
    auto first = seq.Next();
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(first.value(), 2u);
}

// The one id that must never be issued: every read view trusts it
// unconditionally and permanently (section 4.2).
TEST(TrxIdSequenceTest, TheBootstrapIdIsNeverIssued) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    TrxIdSequence seq(sb);
    for (int i = 0; i < 1000; ++i) {
        auto id = seq.Next();
        ASSERT_TRUE(id.ok());
        EXPECT_NE(id.value(), catalog::kBootstrapXid);
        EXPECT_GT(id.value(), catalog::kBootstrapXid);
    }
}

TEST(TrxIdSequenceTest, IdsAreMonotonicAndUnique) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    TrxIdSequence seq(sb);

    std::set<std::uint64_t> seen;
    std::uint64_t previous = 0;
    for (int i = 0; i < 10000; ++i) {
        auto id = seq.Next();
        ASSERT_TRUE(id.ok());
        EXPECT_GT(id.value(), previous);
        EXPECT_TRUE(seen.insert(id.value()).second);
        previous = id.value();
    }
}

// A restart builds the sequence over the superblock the mount raised past
// what the log names, and everything below that ceiling is burned: ids are
// unique and monotonic, never gapless (section 4.2). The raise itself, over a
// crashed instance, is `trx_id_ceiling_crash_rig_test.cpp`.
TEST(TrxIdSequenceTest, ARestartIssuesAboveTheMountedCeiling) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    std::uint64_t last = 0;
    {
        TrxIdSequence seq(sb);
        for (int i = 0; i < 3; ++i) {
            auto id = seq.Next();
            ASSERT_TRUE(id.ok());
            last = id.value();
        }
        EXPECT_EQ(seq.ceiling(), catalog::kFirstUserTrxId + kTrxIdBlockSize);
    }
    std::array<std::byte, kPageSize> page{};
    sb.Encode(std::span<std::byte, kPageSize>(page));
    auto mounted = server::SuperBlock::Decode(std::span<const std::byte, kPageSize>(page));
    ASSERT_TRUE(mounted.ok()) << mounted.status().message();

    TrxIdSequence after(mounted.value());
    auto first = after.Next();
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(first.value(), catalog::kFirstUserTrxId + kTrxIdBlockSize);
    EXPECT_GT(first.value(), last);
}

// Exhaustion is OutOfRange and never wrapped: a wrapped id would make an
// old row's writer look like a live one.
TEST(TrxIdSequenceTest, ExhaustionIsOutOfRangeRatherThanAWrap) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    ASSERT_TRUE(sb.SetNextTrxId(kMaxTrxId).ok());

    TrxIdSequence seq(sb);
    auto last = seq.Next();
    ASSERT_TRUE(last.ok());
    EXPECT_EQ(last.value(), kMaxTrxId);

    auto past = seq.Next();
    EXPECT_FALSE(past.ok());
    EXPECT_EQ(past.status().code(), StatusCode::kOutOfRange);
}

TEST(TrxIdSequenceTest, TheLastBlockIsClampedRatherThanOverflowed) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    ASSERT_TRUE(sb.SetNextTrxId(kMaxTrxId - 2).ok());

    TrxIdSequence seq(sb);
    ASSERT_TRUE(seq.Next().ok());
    EXPECT_EQ(seq.ceiling(), kMaxTrxId + 1) << "a block past the top is clamped to it";
}

// ---- The superblock's half ------------------------------------------------

TEST(SuperBlockTrxIdTest, TheCeilingRoundTripsThroughAPage) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    ASSERT_TRUE(sb.SetNextTrxId(123456).ok());

    std::array<std::byte, kPageSize> page{};
    sb.Encode(std::span<std::byte, kPageSize>(page));
    auto decoded = server::SuperBlock::Decode(std::span<const std::byte, kPageSize>(page));
    ASSERT_TRUE(decoded.ok()) << decoded.status().message();
    EXPECT_EQ(decoded.value().next_trx_id(), 123456u);
}

// AT-S10b: every core's sequence carves from one superblock, under the
// superblock latch, so two cores carving at once must get disjoint blocks -
// invariant 12's writer identity across cores. Real threads released
// together from a barrier, one-id blocks so every `Next()` is a carve, and
// enough rounds that a read of the ceiling outside the latch loses the race
// (the mutation this cell exists to kill).
TEST(TrxIdSequenceTest, SequencesCarvingFromOneCeilingOnManyThreadsIssueNoIdTwice) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    Latch latch;
    constexpr int kThreads = 8;
    constexpr int kCarves = 5000;

    std::atomic<int> ready{0};
    std::vector<std::vector<std::uint64_t>> issued(kThreads);
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            TrxIdSequence seq(sb);
            seq.SetLatch(&latch);
            ready.fetch_add(1);
            while (ready.load() < kThreads) {
            }
            for (int i = 0; i < kCarves; ++i) {
                auto block = seq.Carve(1);
                ASSERT_TRUE(block.ok()) << block.status().message();
                issued[t].push_back(block.value().first);
            }
        });
    }
    for (auto& thread : threads) thread.join();

    std::set<std::uint64_t> all;
    for (const auto& ids : issued) all.insert(ids.begin(), ids.end());
    EXPECT_EQ(all.size(), static_cast<std::size_t>(kThreads) * kCarves)
        << "two sequences carved the same block";
    EXPECT_EQ(sb.next_trx_id(), catalog::kFirstUserTrxId + kThreads * kCarves)
        << "the ceiling does not account for every carve";
}

// A ceiling that moved backwards would reissue ids already stamped on
// tuples - two versions written by "the same" transaction, which no later
// check could detect.
TEST(SuperBlockTrxIdTest, TheCeilingRefusesToMoveBackwards) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    ASSERT_TRUE(sb.SetNextTrxId(500).ok());
    EXPECT_EQ(sb.SetNextTrxId(499).code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(sb.next_trx_id(), 500u);
    EXPECT_TRUE(sb.SetNextTrxId(500).ok()) << "unchanged is not backwards";
}

// A version-8 image holds zeroes where this field now lives, and a zero
// here would hand a real transaction id 0 and then reissue kBootstrapXid.
// The version bump is what makes that unreachable; this pins the second
// line of defence.
TEST(SuperBlockTrxIdTest, AZeroCeilingIsRefusedAtTheDoor) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    std::array<std::byte, kPageSize> page{};
    sb.Encode(std::span<std::byte, kPageSize>(page));

    const std::uint64_t zero = 0;
    std::memcpy(page.data() + server::kSuperBlockBodyOffset + server::kNextTrxIdOffset, &zero,
                sizeof(zero));

    auto decoded = server::SuperBlock::Decode(std::span<const std::byte, kPageSize>(page));
    EXPECT_FALSE(decoded.ok());
    EXPECT_EQ(decoded.status().code(), StatusCode::kCorruption);
}

// FD-S1 (KG-138): the window's history `SHOW META` prints - every window
// installed is counted, and a burn counts the ids it dropped.
TEST(TrxIdSequenceTest, WindowsAndBurnsAreCountedWithTheIdsABurnDropped) {
    server::SuperBlock sb = server::SuperBlock::CreateFresh(1000);
    TrxIdSequence seq(sb);
    EXPECT_EQ(seq.windows_installed(), 0u);
    ASSERT_TRUE(seq.Next().ok());
    EXPECT_EQ(seq.windows_installed(), 1u);
    const std::uint64_t left = seq.remaining();
    ASSERT_GT(left, 0u);
    ASSERT_TRUE(seq.BurnWindow().ok());
    EXPECT_EQ(seq.windows_installed(), 2u);
    EXPECT_EQ(seq.window_burns(), 1u);
    EXPECT_EQ(seq.window_burned_ids(), left);
}

}  // namespace
}  // namespace kds::txn
