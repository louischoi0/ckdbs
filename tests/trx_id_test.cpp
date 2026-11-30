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

// A superblock that survives a "restart" the way a real one does: encoded
// to a page, decoded back. Anything the sequence did not persist is gone,
// which is the whole point of the restart cases below.
class Persisted {
public:
    Persisted() : superblock_(server::SuperBlock::CreateFresh(/*now_unix_seconds=*/1000)) {}

    server::SuperBlock& superblock() noexcept { return superblock_; }

    // What TrxIdSequence's `persist` callback does: write the page.
    Status Write() {
        superblock_.Encode(std::span<std::byte, kPageSize>(page_));
        ++writes_;
        return Status::OK();
    }

    // Reboot: read the last *written* image back. A raise that never
    // reached the page is lost, exactly as a crash loses it.
    void Reboot() {
        auto decoded = server::SuperBlock::Decode(std::span<const std::byte, kPageSize>(page_));
        EXPECT_TRUE(decoded.ok()) << decoded.status().message();
        if (decoded.ok()) superblock_ = decoded.value();
    }

    // **A write is not a sync** (FA-S4's staged raise): `Sync` is what puts
    // the written image on the platter, and `Crash` reads back the last
    // image that got there - a written one that did not is gone.
    void Sync() { synced_ = page_; }
    void Crash() {
        auto decoded = server::SuperBlock::Decode(std::span<const std::byte, kPageSize>(synced_));
        EXPECT_TRUE(decoded.ok()) << decoded.status().message();
        if (decoded.ok()) superblock_ = decoded.value();
    }

    int writes() const noexcept { return writes_; }

private:
    server::SuperBlock superblock_;
    std::array<std::byte, kPageSize> page_{};
    std::array<std::byte, kPageSize> synced_{};
    int writes_ = 0;
};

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

// One durable write per block, not per id - which is the whole reason the
// block exists (bench/results-keystone-alloc.md measured 2629x for the
// alternative).
TEST(TrxIdSequenceTest, OneDurableWritePerBlockNotPerId) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });

    for (std::uint64_t i = 0; i < kTrxIdBlockSize; ++i) {
        ASSERT_TRUE(seq.Next().ok());
    }
    EXPECT_EQ(p.writes(), 1) << "a whole block came out of one persisted ceiling";

    ASSERT_TRUE(seq.Next().ok());
    EXPECT_EQ(p.writes(), 2) << "the next block raised the ceiling again";
}

// **The early carve** (BA-S13, BA-R10): the next block is carved once
// three-quarters of the window is issued, and installed without a carve when
// the window runs dry.
TEST(TrxIdSequenceTest, TheNextBlockIsCarvedAheadAtThreeQuartersAndInstalledWithoutACarve) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    ASSERT_TRUE(seq.Next().ok());  // the first window
    const int writes_after_first = p.writes();
    // Under three-quarters issued: nothing carved ahead.
    while (seq.remaining() > kTrxIdBlockSize / 4 + 1) ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_FALSE(seq.has_block_ahead());
    EXPECT_EQ(p.writes(), writes_after_first);
    // At three-quarters: one block ahead, carved and persisted once.
    ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    ASSERT_TRUE(seq.has_block_ahead());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_EQ(p.writes(), writes_after_first + 1) << "a second block was carved ahead";
    // The window runs dry: the block ahead is installed, nothing carved.
    std::uint64_t last = 0;
    while (seq.remaining() > 0) last = seq.Next().value();
    auto next = seq.Next();
    ASSERT_TRUE(next.ok());
    EXPECT_GT(next.value(), last);
    EXPECT_FALSE(seq.has_block_ahead());
    EXPECT_EQ(p.writes(), writes_after_first + 1) << "draining the window carved on Begin's path";
}

// DZ-S3: the early carve with its persist in halves. The raise and the page
// write at the carve, the sync asked and not waited for; the block becomes
// ahead only once the sync is done, and nothing issues from it before. A
// window drained with the block still pending persists it whole on the
// drain's path; a failed sync drops it.
TEST(TrxIdSequenceTest, AStagedEarlyCarveIsAheadOnlyOnceItsSyncIsDone) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    std::uint64_t staged = 0;
    bool done = false;
    Status result;
    seq.SetStagedPersist({[&]() -> StatusOr<std::uint64_t> { return ++staged; },
                          [&](std::uint64_t) { return done; },
                          [&](std::uint64_t) { return result; }});
    ASSERT_TRUE(seq.Next().ok());
    const int writes_after_first = p.writes();
    while (seq.remaining() > kTrxIdBlockSize / 4) ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_EQ(staged, 1u);
    EXPECT_TRUE(seq.has_block_pending());
    EXPECT_FALSE(seq.has_block_ahead()) << "a block ahead before its sync was done";
    EXPECT_EQ(p.writes(), writes_after_first) << "the early carve persisted whole";
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_EQ(staged, 1u) << "a second block staged while one is pending";
    done = true;
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_TRUE(seq.has_block_ahead());
    EXPECT_FALSE(seq.has_block_pending());
    std::uint64_t last = 0;
    while (seq.remaining() > 0) last = seq.Next().value();
    auto next = seq.Next();
    ASSERT_TRUE(next.ok());
    EXPECT_GT(next.value(), last);
    EXPECT_EQ(p.writes(), writes_after_first) << "the drain carved on Begin's path";
}

TEST(TrxIdSequenceTest, AWindowDrainedWithAStagedBlockPendingPersistsItWhole) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist({[]() -> StatusOr<std::uint64_t> { return std::uint64_t{1}; },
                          [](std::uint64_t) { return false; },
                          [](std::uint64_t) { return Status::OK(); }});
    ASSERT_TRUE(seq.Next().ok());
    while (seq.remaining() > kTrxIdBlockSize / 4) ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    ASSERT_TRUE(seq.has_block_pending());
    const std::uint64_t pending_ceiling = p.superblock().next_trx_id();
    const int writes_before = p.writes();
    std::uint64_t last = 0;
    while (seq.remaining() > 0) last = seq.Next().value();
    auto next = seq.Next();
    ASSERT_TRUE(next.ok());
    EXPECT_GT(next.value(), last);
    EXPECT_LT(next.value(), pending_ceiling) << "the pending block was not the one installed";
    EXPECT_EQ(p.writes(), writes_before + 1) << "the pending block issued without a persist";
    EXPECT_FALSE(seq.has_block_pending());
}

TEST(TrxIdSequenceTest, AFailedStagedSyncDropsThePendingBlock) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist({[]() -> StatusOr<std::uint64_t> { return std::uint64_t{1}; },
                          [](std::uint64_t) { return true; },
                          [](std::uint64_t) { return Status::IoError("injected: sync failed"); }});
    ASSERT_TRUE(seq.Next().ok());
    while (seq.remaining() > kTrxIdBlockSize / 4) ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_FALSE(seq.CarveAheadIfLow().ok()) << "a failed sync was not reported";
    EXPECT_FALSE(seq.has_block_pending());
    EXPECT_FALSE(seq.has_block_ahead()) << "a block whose sync failed is ahead";
}

TEST(TrxIdSequenceTest, AWindowDrainedOverAFailedStagedSyncIssuesNothingFromThePendingBlock) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist({[]() -> StatusOr<std::uint64_t> { return std::uint64_t{1}; },
                          [](std::uint64_t) { return true; },
                          [](std::uint64_t) { return Status::IoError("injected: sync failed"); }});
    ASSERT_TRUE(seq.Next().ok());
    while (seq.remaining() > kTrxIdBlockSize / 4) ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    ASSERT_TRUE(seq.has_block_pending());
    const std::uint64_t pending_ceiling = p.superblock().next_trx_id();
    while (seq.remaining() > 0) ASSERT_TRUE(seq.Next().ok());
    EXPECT_FALSE(seq.Next().ok()) << "an id issued from a block whose sync failed";
    EXPECT_FALSE(seq.has_block_pending());
    auto next = seq.Next();  // a fresh carve, above the dropped block
    ASSERT_TRUE(next.ok());
    EXPECT_GE(next.value(), pending_ceiling);
}

TEST(TrxIdSequenceTest, ABurnDropsAStagedPendingBlockAndCarvesAboveIt) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist({[]() -> StatusOr<std::uint64_t> { return std::uint64_t{1}; },
                          [](std::uint64_t) { return false; },
                          [](std::uint64_t) { return Status::OK(); }});
    std::uint64_t last = seq.Next().value();
    while (seq.remaining() > kTrxIdBlockSize / 4) last = seq.Next().value();
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    ASSERT_TRUE(seq.has_block_pending());
    const std::uint64_t pending_ceiling = p.superblock().next_trx_id();
    ASSERT_TRUE(seq.BurnWindow().ok());
    EXPECT_FALSE(seq.has_block_pending());
    EXPECT_FALSE(seq.has_block_ahead());
    auto next = seq.Next();
    ASSERT_TRUE(next.ok());
    EXPECT_GE(next.value(), pending_ceiling);
    EXPECT_GT(next.value(), last);
}

TEST(TrxIdSequenceTest, ABurnDropsTheBlockAheadAndCarvesAboveIt) {
    Persisted p;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    std::uint64_t last = seq.Next().value();
    while (seq.remaining() > kTrxIdBlockSize / 4) last = seq.Next().value();
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    ASSERT_TRUE(seq.has_block_ahead());
    const std::uint64_t ahead_ceiling = p.superblock().next_trx_id();
    ASSERT_TRUE(seq.BurnWindow().ok());
    EXPECT_FALSE(seq.has_block_ahead());
    // The burn's block sits above the dropped one, and this core's ids keep
    // rising: the dropped block is never issued after it.
    auto next = seq.Next();
    ASSERT_TRUE(next.ok());
    EXPECT_GE(next.value(), ahead_ceiling);
    EXPECT_GT(next.value(), last);
}

TEST(TrxIdSequenceTest, IdsAreNotReissuedAcrossARestart) {
    Persisted p;
    std::uint64_t last = 0;
    {
        TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
        for (int i = 0; i < 10; ++i) {
            auto id = seq.Next();
            ASSERT_TRUE(id.ok());
            last = id.value();
        }
    }

    p.Reboot();
    TrxIdSequence after(p.superblock(), [&] { return p.Write(); });
    auto first = after.Next();
    ASSERT_TRUE(first.ok());
    EXPECT_GT(first.value(), last) << "an id issued before the restart was issued again";
}

// The accepted cost of bump-ahead, asserted rather than described: the
// unspent remainder of the block is gone. Ids are unique and monotonic,
// never gapless (section 4.2).
TEST(TrxIdSequenceTest, ACrashBurnsTheBlockRemainder) {
    Persisted p;
    std::uint64_t last = 0;
    {
        TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
        for (int i = 0; i < 3; ++i) {
            auto id = seq.Next();
            ASSERT_TRUE(id.ok());
            last = id.value();
        }
        EXPECT_EQ(seq.ceiling(), catalog::kFirstUserTrxId + kTrxIdBlockSize);
    }

    p.Reboot();
    TrxIdSequence after(p.superblock(), [&] { return p.Write(); });
    auto first = after.Next();
    ASSERT_TRUE(first.ok());
    EXPECT_EQ(first.value(), catalog::kFirstUserTrxId + kTrxIdBlockSize)
        << "the whole block was burned, not just the ids spent";
    EXPECT_GT(first.value() - last, 1u) << "a gap is expected here, and is not a defect";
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

// ---- FA-S4: the instance's durable lead -------------------------------------
//
// `trx_id.hpp`'s block comment. A served instance's windows are cut from a
// run of ids whose ceiling is already durable, which one maintainer keeps
// ahead; the window itself is the floor block, whatever the rate, because a
// larger one would hold the instance's commit-order floor.

constexpr std::uint64_t kTick = 50'000'000;  // the maintainer's period, ns

// A staged persist a cell drives by hand: `done` says when its sync landed.
struct FakeSync {
    std::uint64_t staged = 0;
    bool done = false;
    Status result;
    StagedCeilingPersist Hooks(Persisted& p) {
        return {[this, &p]() -> StatusOr<std::uint64_t> {
                    if (Status s = p.Write(); !s.ok()) return s;
                    return ++staged;
                },
                [this](std::uint64_t) { return done; },
                [this](std::uint64_t) { return result; }};
    }
};

// A window is a cut: no write, and no sync, while the lead has room.
TEST(TrxIdLeadTest, AWindowIsCutFromTheLeadWithNoWrite) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetLead(&lead);
    // No data-sync thread here: the maintainer persists whole, on its tick.
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    ASSERT_EQ(p.writes(), 1);
    ASSERT_EQ(lead.room(), kTrxIdLeadFloor);

    const std::uint64_t first = catalog::kFirstUserTrxId;
    for (std::uint64_t i = 0; i < 3 * kTrxIdBlockSize; ++i) {
        auto id = seq.Next();
        ASSERT_TRUE(id.ok()) << id.status().message();
        ASSERT_EQ(id.value(), first + i) << "three windows of one core are not one run of ids";
    }
    EXPECT_EQ(p.writes(), 1) << "a window cut from durable room wrote the superblock";
    EXPECT_EQ(lead.taken, 3 * kTrxIdBlockSize);
    EXPECT_EQ(lead.room(), kTrxIdLeadFloor - 3 * kTrxIdBlockSize);
    EXPECT_EQ(lead.raises_inline, 0u);
}

// The window is the floor block whatever the lead: two cores cutting in turn
// stay within a window of each other, which is what keeps the floor near.
TEST(TrxIdLeadTest, TwoCoresCuttingInTurnStayAWindowApart) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence a(p.superblock(), [&] { return p.Write(); });
    TrxIdSequence b(p.superblock(), [&] { return p.Write(); });
    a.SetLead(&lead);
    b.SetLead(&lead);
    ASSERT_TRUE(a.MaintainLead(kTick).ok());
    for (int round = 0; round < 6; ++round) {
        for (std::uint64_t i = 0; i < kTrxIdBlockSize; ++i) {
            ASSERT_TRUE(a.Next().ok());
            ASSERT_TRUE(b.Next().ok());
        }
        const std::uint64_t lo = std::min(a.peek(), b.peek());
        const std::uint64_t hi = std::max(a.peek(), b.peek());
        EXPECT_LE(hi - lo, 2 * kTrxIdBlockSize) << "round " << round;
        EXPECT_LE(a.remaining(), kTrxIdBlockSize) << "a window grew";
        EXPECT_LE(b.remaining(), kTrxIdBlockSize) << "a window grew";
        ASSERT_TRUE(a.MaintainLead(kTick).ok());
    }
}

// Durable before issued, with no room: the core persists the ceiling on its
// own path, as a carve always did, and issues nothing if that fails.
TEST(TrxIdLeadTest, ACoreThatFindsNoRoomPersistsForItselfBeforeItIssues) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    bool fail = false;
    TrxIdSequence seq(p.superblock(), [&]() -> Status {
        if (fail) return Status::IoError("the device refused the write");
        return p.Write();
    });
    seq.SetLead(&lead);

    fail = true;
    auto refused = seq.Next();
    ASSERT_FALSE(refused.ok()) << "an id was issued from a ceiling that never reached the device";
    EXPECT_EQ(lead.room(), 0u) << "a failed persist left durable room";

    fail = false;
    auto id = seq.Next();
    ASSERT_TRUE(id.ok()) << id.status().message();
    EXPECT_EQ(p.writes(), 1);
    EXPECT_EQ(lead.raises_inline, 2u);
    // And the image on the device covers it: a restart issues above it.
    p.Reboot();
    EXPECT_GT(p.superblock().next_trx_id(), id.value());
}

// The maintainer's raise: the page write on its tick, durable room only once
// the sync is done, and one raise in flight at a time.
TEST(TrxIdLeadTest, ARaiseAheadIsRoomOnlyOnceItsSyncIsDone) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    FakeSync sync;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist(sync.Hooks(p));
    seq.SetLead(&lead);

    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_EQ(sync.staged, 1u);
    ASSERT_TRUE(lead.pending.has_value());
    EXPECT_EQ(lead.room(), 0u) << "room before the sync was done";
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_EQ(sync.staged, 1u) << "a second raise staged while one is in flight";
    EXPECT_TRUE(lead.pending.has_value()) << "a raise was settled before its sync was done";
    EXPECT_EQ(lead.room(), 0u) << "a second tick made room of a raise whose sync was not done";

    sync.done = true;
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_FALSE(lead.pending.has_value());
    EXPECT_EQ(lead.room(), kTrxIdLeadFloor);
    EXPECT_EQ(lead.raises_ahead, 1u);
    // With room above one window and no rate, the next tick raises nothing.
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_EQ(sync.staged, 1u);
}

// A failed sync frees no id, and the next tick asks again.
TEST(TrxIdLeadTest, AFailedRaiseLeavesNoRoomAndIsAskedAgain) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    FakeSync sync;
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist(sync.Hooks(p));
    seq.SetLead(&lead);
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    sync.done = true;
    sync.result = Status::IoError("fsync failed");
    EXPECT_FALSE(seq.MaintainLead(kTick).ok()) << "a failed sync was not reported";
    EXPECT_EQ(lead.room(), 0u) << "a ceiling whose sync failed became room";
    EXPECT_FALSE(lead.pending.has_value());
    sync.result = Status::OK();
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_EQ(sync.staged, 2u) << "the raise was not asked again";
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_EQ(lead.room(), kTrxIdLeadFloor);
}

// The lead is sized to the rate the maintainer's ticks see: four seconds of
// it, raised again once a second of it is left.
TEST(TrxIdLeadTest, TheLeadCoversFourSecondsOfTheRateAndIsRaisedWithASecondLeft) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    FakeSync sync;
    sync.done = true;  // a device that is never the problem
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist(sync.Hooks(p));
    seq.SetLead(&lead);
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    ASSERT_EQ(lead.room(), kTrxIdLeadFloor);

    // Three windows a tick: 12,288 ids in 50 ms is 245,760 ids a second.
    const std::uint64_t per_tick = 3 * kTrxIdBlockSize;
    const std::uint64_t rate = per_tick * 20;
    std::uint64_t largest_room = 0;
    for (int tick = 0; tick < 200; ++tick) {
        for (std::uint64_t i = 0; i < per_tick; ++i) ASSERT_TRUE(seq.Next().ok());
        ASSERT_TRUE(seq.MaintainLead(kTick).ok());
        largest_room = std::max(largest_room, lead.room());
        if (tick > 40) {
            // Settled: never less than what is left of a second's lead after
            // a tick of it, never more than four seconds of it and a window.
            EXPECT_GE(lead.room() + (lead.pending ? lead.pending->target - lead.durable : 0),
                      rate * kTrxIdLeadLowWaterSeconds - 2 * per_tick)
                << "tick " << tick;
        }
    }
    EXPECT_EQ(lead.raises_inline, 0u) << "a core persisted for itself though the device kept up";
    EXPECT_LE(largest_room, rate * kTrxIdLeadSupplySeconds + per_tick);
    EXPECT_GE(largest_room, rate * kTrxIdLeadSupplySeconds / 2)
        << "the lead was never raised toward four seconds of the rate";
    EXPECT_EQ(lead.stretch, 1u);
}

// **A lead that loses doubles, once a raise.** A core that finds no room
// while a raise is in flight persists for itself, and every later raise is
// twice as far and twice as early; a second window lost to the same raise
// moves nothing more.
TEST(TrxIdLeadTest, ARaiseThatLosesToAWindowDoublesTheLeadOnce) {
    // A tick so long that every rate rounds to nothing: each raise is the
    // floor lead, so a round drains tens of thousands of ids and not
    // millions. What moves is the stretch alone.
    constexpr std::uint64_t kTick = 1000 * txn::kTick;
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    FakeSync sync;  // never done
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetStagedPersist(sync.Hooks(p));
    seq.SetLead(&lead);
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    ASSERT_TRUE(lead.pending.has_value());
    ASSERT_EQ(lead.stretch, 1u);

    ASSERT_TRUE(seq.Next().ok());  // no room: persists for itself
    EXPECT_EQ(lead.raises_inline, 1u);
    EXPECT_EQ(lead.stretch, 2u);
    // Through the room that raise made, and out the other side: the same
    // raise is still in flight, and loses again.
    while (lead.raises_inline == 1) ASSERT_TRUE(seq.Next().ok());
    EXPECT_EQ(lead.raises_inline, 2u);
    EXPECT_EQ(lead.stretch, 2u) << "one raise doubled the lead twice";

    // The next raise is a new one, and may double again, to the cap.
    for (int round = 0; round < 6; ++round) {
        sync.done = true;
        ASSERT_TRUE(seq.MaintainLead(kTick).ok());  // settles the lost raise
        sync.done = false;
        while (!lead.pending.has_value()) {
            for (std::uint64_t i = 0; i < kTrxIdBlockSize; ++i) ASSERT_TRUE(seq.Next().ok());
            ASSERT_TRUE(seq.MaintainLead(kTick).ok());
        }
        const std::uint64_t before = lead.raises_inline;
        while (lead.raises_inline == before) ASSERT_TRUE(seq.Next().ok());
    }
    EXPECT_EQ(lead.stretch, kMaxTrxIdLeadStretch);
}

// With a lead nothing is carved ahead, and a burn's fresh window costs no
// write: it is one more cut.
TEST(TrxIdLeadTest, WithALeadNothingIsCarvedAheadAndABurnCostsNoWrite) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetLead(&lead);
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    ASSERT_TRUE(seq.Next().ok());
    const int writes = p.writes();
    while (seq.remaining() > kTrxIdBlockSize / 4) ASSERT_TRUE(seq.Next().ok());
    ASSERT_TRUE(seq.CarveAheadIfLow().ok());
    EXPECT_FALSE(seq.has_block_ahead());
    EXPECT_FALSE(seq.has_block_pending());
    const std::uint64_t before = seq.peek();
    ASSERT_TRUE(seq.BurnWindow().ok());
    EXPECT_GT(seq.peek(), before) << "a burn did not move the cursor above the window it left";
    EXPECT_EQ(seq.remaining(), kTrxIdBlockSize);
    EXPECT_EQ(p.writes(), writes) << "a burn wrote the superblock though the lead had room";
}

// A restart opens the lead empty at the mounted ceiling: what was durable
// and unissued is burned, and no id comes back.
TEST(TrxIdLeadTest, IdsAreNotReissuedAcrossARestartFromALead) {
    Persisted p;
    std::uint64_t last = 0;
    {
        TrxIdLead lead;
        lead.Open(p.superblock().next_trx_id());
        TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
        seq.SetLead(&lead);
        ASSERT_TRUE(seq.MaintainLead(kTick).ok());
        for (std::uint64_t i = 0; i < 2 * kTrxIdBlockSize + 10; ++i) {
            auto id = seq.Next();
            ASSERT_TRUE(id.ok());
            last = id.value();
        }
    }
    p.Reboot();
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence after(p.superblock(), [&] { return p.Write(); });
    after.SetLead(&lead);
    auto first = after.Next();
    ASSERT_TRUE(first.ok());
    EXPECT_GT(first.value(), last) << "an id issued before the restart was issued again";
}

// The last window is whatever is left of the space, and past it is
// OutOfRange - never a wrap.
TEST(TrxIdLeadTest, TheLastWindowIsClampedAndExhaustionIsOutOfRange) {
    Persisted p;
    ASSERT_TRUE(p.superblock().SetNextTrxId(kMaxTrxId - 9).ok());
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetLead(&lead);
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    std::uint64_t last = 0;
    for (int i = 0; i < 10; ++i) {
        auto id = seq.Next();
        ASSERT_TRUE(id.ok()) << i << ": " << id.status().message();
        last = id.value();
    }
    EXPECT_EQ(last, kMaxTrxId);
    auto past = seq.Next();
    ASSERT_FALSE(past.ok());
    EXPECT_EQ(past.status().code(), StatusCode::kOutOfRange);
}

// **A sequence handed the lead after a raise starts at the carve point**,
// not at the ceiling it was built at. Its owner publishes `peek()` as the
// core's issue cursor before its first id, and the instance's floor is told
// that core begins nothing below it: a first window cut under a published
// cursor is a transaction the floor has already passed.
TEST(TrxIdLeadTest, ASequenceHandedTheLeadAfterARaiseStartsAtTheCarvePoint) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence a(p.superblock(), [&] { return p.Write(); });
    a.SetLead(&lead);
    ASSERT_TRUE(a.Next().ok());  // an inline raise: the ceiling is far above the carve point
    ASSERT_GT(p.superblock().next_trx_id(), lead.carve);

    TrxIdSequence b(p.superblock(), [&] { return p.Write(); });  // built at the ceiling
    ASSERT_EQ(b.peek(), p.superblock().next_trx_id());
    b.SetLead(&lead);
    EXPECT_EQ(b.peek(), lead.carve) << "the cursor stayed at the ceiling it was built at";
    const std::uint64_t published = b.peek();
    auto first = b.Next();
    ASSERT_TRUE(first.ok());
    EXPECT_GE(first.value(), published) << "a first id below the cursor its core published";
}

// **A block carved beside the lead is never cut again.** A sequence never
// handed the lead carves straight from the superblock's ceiling, above the
// lead's room; the lead's next raise finds a ceiling it did not leave, gives
// up the room it has and starts above the block.
TEST(TrxIdLeadTest, ABlockCarvedBesideTheLeadIsNeverCutByIt) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence led(p.superblock(), [&] { return p.Write(); });
    led.SetLead(&lead);
    TrxIdSequence stray(p.superblock(), [&] { return p.Write(); });  // no lead

    std::set<std::uint64_t> all;
    std::uint64_t issued = 0;
    const auto take = [&](TrxIdSequence& seq, std::uint64_t n) {
        for (std::uint64_t i = 0; i < n; ++i) {
            auto id = seq.Next();
            ASSERT_TRUE(id.ok()) << id.status().message();
            all.insert(id.value());
            ++issued;
        }
    };
    for (int round = 0; round < 4; ++round) {
        take(led, 3 * kTrxIdBlockSize);
        take(stray, kTrxIdBlockSize + 5);  // two direct carves, above the lead's room
        // Through the lead's room and past a raise - by the maintainer on
        // even rounds, by the core itself on odd ones.
        if (round % 2 == 0) ASSERT_TRUE(led.MaintainLead(kTick).ok());
        take(led, 2 * kTrxIdLeadFloor);
    }
    EXPECT_EQ(all.size(), issued) << "an id was issued twice";
    EXPECT_LE(lead.durable, lead.high);
    EXPECT_LE(lead.high, p.superblock().next_trx_id());
}

// Only a raise that lost to a window stretches the lead. A core that found
// no room with nothing in flight - the first id of an instance - moves
// nothing.
TEST(TrxIdLeadTest, AnInlineRaiseWithNothingInFlightLeavesTheStretchAlone) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence seq(p.superblock(), [&] { return p.Write(); });
    seq.SetLead(&lead);
    for (std::uint64_t i = 0; i < 2 * kTrxIdLeadFloor + 1; ++i) ASSERT_TRUE(seq.Next().ok());
    EXPECT_EQ(lead.raises_inline, 3u);
    EXPECT_EQ(lead.stretch, 1u);
}

// A maintainer with no data-sync thread persists whole on its tick, and a
// persist that fails makes no room.
TEST(TrxIdLeadTest, AMaintainerWhosePersistFailsMakesNoRoom) {
    Persisted p;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    bool fail = true;
    TrxIdSequence seq(p.superblock(), [&]() -> Status {
        if (fail) return Status::IoError("the device refused the write");
        return p.Write();
    });
    seq.SetLead(&lead);
    EXPECT_FALSE(seq.MaintainLead(kTick).ok()) << "a failed persist was not reported";
    EXPECT_EQ(lead.room(), 0u) << "a ceiling that never reached the device became room";
    EXPECT_FALSE(lead.pending.has_value());
    fail = false;
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    EXPECT_EQ(lead.room(), kTrxIdLeadFloor);
}

// **A crash with a raise written and not synced reissues nothing.** The
// maintainer's raise is on the page and its sync has not landed; a core
// that runs out of room meanwhile must make the ceiling durable itself
// before it issues, or the restart would mount a ceiling below ids already
// handed out.
TEST(TrxIdLeadTest, ACrashWithARaiseWrittenAndNotSyncedReissuesNothing) {
    Persisted p;
    ASSERT_TRUE(p.Write().ok());
    p.Sync();  // the image a mount left
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    TrxIdSequence seq(p.superblock(), [&]() -> Status {
        if (Status s = p.Write(); !s.ok()) return s;
        p.Sync();
        return Status::OK();
    });
    // The staged half writes and does not sync; its ticket is never done.
    seq.SetStagedPersist({[&]() -> StatusOr<std::uint64_t> {
                              if (Status s = p.Write(); !s.ok()) return s;
                              return 1;
                          },
                          [](std::uint64_t) { return false; },
                          [](std::uint64_t) { return Status::OK(); }});
    seq.SetLead(&lead);
    ASSERT_TRUE(seq.MaintainLead(kTick).ok());
    ASSERT_TRUE(lead.pending.has_value());
    ASSERT_EQ(lead.room(), 0u) << "a written, unsynced ceiling is room";

    std::uint64_t last = 0;
    for (std::uint64_t i = 0; i < kTrxIdBlockSize + 100; ++i) {
        auto id = seq.Next();
        ASSERT_TRUE(id.ok()) << id.status().message();
        last = id.value();
    }
    p.Crash();
    EXPECT_GT(p.superblock().next_trx_id(), last)
        << "an id was issued above the ceiling the device holds";
}

// Every core cuts from the one lead under the superblock latch while the
// maintainer raises it: no id twice, and every window a whole floor block.
TEST(TrxIdLeadTest, SequencesCuttingFromOneLeadOnManyThreadsIssueNoIdTwice) {
    Persisted p;
    Latch latch;
    TrxIdLead lead;
    lead.Open(p.superblock().next_trx_id());
    constexpr int kThreads = 8;
    constexpr std::uint64_t kIds = 6 * kTrxIdBlockSize + 7;

    // The persist is every core's, so it is latched as the server's encode is.
    std::mutex page;
    const auto persist = [&]() -> Status {
        std::lock_guard lock(page);
        LatchGuard hold(&latch);
        return p.Write();
    };
    // **Every sequence is built before a thread runs**: the constructor
    // reads the ceiling unlatched, as the server's does on its startup
    // thread before any worker exists.
    std::deque<TrxIdSequence> seqs;
    for (int t = 0; t <= kThreads; ++t) {
        seqs.emplace_back(p.superblock(), persist);
        seqs.back().SetLatch(&latch);
        seqs.back().SetLead(&lead);
    }
    std::atomic<bool> stop{false};
    std::atomic<int> failures{0};
    std::thread maintainer([&] {
        while (!stop.load()) {
            if (!seqs[kThreads].MaintainLead(kTick).ok()) failures.fetch_add(1);
            std::this_thread::yield();
        }
    });
    std::atomic<int> ready{0};
    std::vector<std::vector<std::uint64_t>> issued(kThreads);
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            TrxIdSequence& seq = seqs[static_cast<std::size_t>(t)];
            ready.fetch_add(1);
            while (ready.load() < kThreads) {
            }
            // A core's first id is at or above the cursor it published.
            std::uint64_t previous = seq.peek() - 1;
            for (std::uint64_t i = 0; i < kIds; ++i) {
                auto id = seq.Next();
                if (!id.ok() || id.value() <= previous) {
                    failures.fetch_add(1);
                    return;
                }
                previous = id.value();
                issued[t].push_back(id.value());
            }
        });
    }
    for (auto& thread : threads) thread.join();
    stop.store(true);
    maintainer.join();
    ASSERT_EQ(failures.load(), 0) << "an id was refused, or a core's ids went backwards";

    std::set<std::uint64_t> all;
    for (const auto& ids : issued) all.insert(ids.begin(), ids.end());
    EXPECT_EQ(all.size(), static_cast<std::size_t>(kThreads) * kIds) << "an id was issued twice";
    LatchGuard hold(&latch);
    EXPECT_LE(lead.carve, lead.durable);
    EXPECT_LE(lead.durable, p.superblock().next_trx_id());
    EXPECT_GT(p.superblock().next_trx_id(), *all.rbegin())
        << "an id was issued at or above the ceiling";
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
