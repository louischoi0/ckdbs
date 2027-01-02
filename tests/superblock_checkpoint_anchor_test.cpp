#include "kds/server/superblock_checkpoint_anchor.hpp"

#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <optional>
#include <thread>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <memory>
#include <span>
#include <vector>

#include <gtest/gtest.h>

#include "kds/sched/clock.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/scheduler.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/page_store_checkpoint_target.hpp"
#include "kds/wal/checkpointer.hpp"
#include "kds/wal/file_log_device.hpp"
#include "kds/wal/memory_log_device.hpp"

// The point of a durable anchor is one thing: the redo start a checkpoint
// computed is still there after the process is gone (wal.md sections 11-3
// and 14-3). Every test below is a variation on "encode it, throw the
// SuperBlock away, decode the page again".

namespace kds::server {
namespace {

constexpr std::uint64_t kSegmentSize = 1024 * 1024;

class NoTxns final : public wal::ActiveTransactions {
public:
    std::vector<wal::CheckpointActiveTxn> Snapshot() const override { return {}; }
};

// Fails Sync() on demand, so the "the anchor did not land" path is a real
// path and not a comment.
class UnsyncablePageStore final : public storage::PageStore {
public:
    StatusOr<std::span<std::byte, kPageSize>> CreateAtUnpinned(PageId page_id) override {
        return inner_.CreateAtUnpinned(page_id);
    }
    StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> CreateNewUnpinned() override {
        return inner_.CreateNewUnpinned();
    }
    StatusOr<std::span<std::byte, kPageSize>> GetUnpinned(PageId page_id) override {
        return inner_.GetUnpinned(page_id);
    }
    Status Sync() override {
        // What page 0's image anchors at each sync: what an `fsync` carries.
        if (auto page = inner_.GetUnpinned(kSuperBlockPageId); page.ok()) {
            auto decoded = SuperBlock::Decode(std::span<const std::byte, kPageSize>(page.value()));
            if (decoded.ok()) anchors_at_sync_.push_back(decoded.value().wal_anchor(0).redo_start_lsn);
        }
        return fail_ ? Status::IoError("scripted sync failure") : Status::OK();
    }

    void FailSync(bool fail) noexcept { fail_ = fail; }
    const std::vector<std::uint64_t>& anchors_at_sync() const noexcept { return anchors_at_sync_; }

private:
    storage::InMemoryPageStore inner_;
    bool fail_ = false;
    std::vector<std::uint64_t> anchors_at_sync_;
};

class SuperBlockAnchorTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto device = wal::MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(device.ok()) << device.status().message();
        device_ = std::move(device.value());

        auto wal = wal::WalManager::Open(device_.get(), clock_, /*core_id=*/0);
        ASSERT_TRUE(wal.ok()) << wal.status().message();
        wal_ = std::move(wal.value());

        auto page = store_.CreateAtUnpinned(kSuperBlockPageId);
        ASSERT_TRUE(page.ok());
        superblock_ = SuperBlock::CreateFresh(1000);
        superblock_.Encode(page.value());
    }

    // What a restart sees: the bytes on the store, decoded from scratch.
    StatusOr<SuperBlock> Reload() {
        auto page = store_.GetUnpinned(kSuperBlockPageId);
        if (!page.ok()) return page.status();
        return SuperBlock::Decode(std::span<const std::byte, kPageSize>(page.value()));
    }

    sched::ManualClock clock_;
    std::unique_ptr<wal::MemoryLogDevice> device_;
    std::unique_ptr<wal::WalManager> wal_;
    storage::InMemoryPageStore store_;
    SuperBlock superblock_;
    NoTxns txns_;
};

TEST_F(SuperBlockAnchorTest, APublishedAnchorIsInThePageBytes) {
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    const wal::CheckpointAnchorRecord record{/*core_id=*/0, /*checkpoint_lsn=*/4096,
                                             /*redo_start_lsn=*/8192, /*durable_lsn=*/12288,
                                             /*segment_no=*/0};
    ASSERT_TRUE(anchor.Publish(record).ok());
    EXPECT_EQ(anchor.publishes(), 1u);

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 8192u);
    EXPECT_EQ(reloaded.value().wal_anchor(0).checkpoint_lsn, 4096u);
    EXPECT_EQ(reloaded.value().wal_anchor(0).durable_lsn, 12288u);
}

TEST_F(SuperBlockAnchorTest, ACheckpointsRedoStartSurvivesARestart) {
    auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/8);
    ASSERT_TRUE(device.ok());
    auto pool = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{64});
    ASSERT_TRUE(pool.ok()) << pool.status().message();
    ASSERT_TRUE(pool.value()->Sync().ok());
    pool.value()->SetWalGate(wal_.get());
    storage::PageStoreCheckpointTarget target(*pool.value());
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    // A logged page mutation, in the engine's order: append, then mutate
    // under the record's LSN.
    {
        auto frame = pool.value()->CreateAt(10);
        ASSERT_TRUE(frame.ok());
        storage::FormatPage(frame.value().bytes(), PageType::kHeap);
        auto lsn = wal_->Append({wal::RecordType::kHeapInsert, 5, 10, 0});
        ASSERT_TRUE(lsn.ok());
        ASSERT_TRUE(pool.value()->StampPageLsn(10, lsn.value()).ok());
    }

    wal::Checkpointer checkpointer(*wal_, target, txns_, anchor);
    ASSERT_TRUE(checkpointer.RunToCompletion().ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    // Exactly what the checkpointer computed, read back through the page.
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, checkpointer.redo_start_lsn());
    EXPECT_EQ(reloaded.value().wal_anchor(0).checkpoint_lsn,
              checkpointer.last_checkpoint_lsn());
    EXPECT_EQ(reloaded.value().wal_anchor(0).durable_lsn, wal_->durable_lsn());
    EXPECT_EQ(reloaded.value().wal_anchor(0).segment_no,
              checkpointer.redo_start_lsn() / kSegmentSize);
    EXPECT_EQ(reloaded.value().wal_anchor_count(), 1u);
}

TEST_F(SuperBlockAnchorTest, ASecondCheckpointAdvancesTheAnchorOnDisk) {
    auto device = storage::MemoryPageDevice::Create(/*extent_pages=*/8);
    ASSERT_TRUE(device.ok());
    auto pool = storage::DevicePageStore::Open(*device.value(), storage::FrameCapacity{64});
    ASSERT_TRUE(pool.ok()) << pool.status().message();
    ASSERT_TRUE(pool.value()->Sync().ok());
    pool.value()->SetWalGate(wal_.get());
    storage::PageStoreCheckpointTarget target(*pool.value());
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    wal::Checkpointer checkpointer(*wal_, target, txns_, anchor);

    ASSERT_TRUE(checkpointer.RunToCompletion().ok());
    auto first = Reload();
    ASSERT_TRUE(first.ok());
    const std::uint64_t first_redo_start = first.value().wal_anchor(0).redo_start_lsn;

    ASSERT_TRUE(wal_->Append({wal::RecordType::kHeapInsert, 6, 1, 0}).ok());
    ASSERT_TRUE(checkpointer.RunToCompletion().ok());

    auto second = Reload();
    ASSERT_TRUE(second.ok());
    // The whole product of checkpointing: recovery has less to replay than
    // it did before.
    EXPECT_GT(second.value().wal_anchor(0).redo_start_lsn, first_redo_start);
    EXPECT_EQ(anchor.publishes(), 2u);
}

// ---- The fold, which is now the only arm (AR0 M0 AL-R4; AM-S4(d)) ------

// **This fixture used to patch the topology byte and re-decode**, because
// the base fixture's volume was per-core and single-stream was the arm
// under test. AM-S4(d) inverted that: `CreateFresh` writes `kSingleStream`
// and `Decode` refuses anything else, so what is left to set is the core
// count. `StreamsFromDifferentCoresDoNotOverwriteEachOther` stood above
// this line asserting the per-core arm and went with it - one stream has
// one slot, which `TheAnchorNamesTheLowestRedoStartOverEveryCore` below is
// the live statement of.
class SuperBlockFoldTest : public SuperBlockAnchorTest {
protected:
    // `cores` matters: the fold holds the anchor where the mount found it
    // until every core has published, so a fixture at the 1-core default
    // would never exercise the warm-up.
    void MakeSingleStream(std::uint32_t cores = 4) {
        superblock_ = SuperBlock::CreateFresh(1000, storage::kDefaultInlineCellWidth, cores);

        auto page = store_.GetUnpinned(kSuperBlockPageId);
        ASSERT_TRUE(page.ok());
        superblock_.Encode(page.value());
    }
};

// The stage's headline: two cores checkpoint at different points and the
// one anchor names the lower. Starting at the higher would skip records
// the other core still needs replayed.
TEST_F(SuperBlockFoldTest, TheAnchorNamesTheLowestRedoStartOverEveryCore) {
    MakeSingleStream();
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 850, 1050, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/2, 970, 870, 1070, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/3, 400, 200, 600, 0}).ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 200u);
    // And no peer slot was touched: one stream, one anchor.
    EXPECT_EQ(reloaded.value().wal_anchor(3).redo_start_lsn, 0u);
    EXPECT_EQ(reloaded.value().wal_anchor_count(), 1u);
}

// The four numbers must stay one core's consistent set. A field-wise
// minimum would describe a checkpoint that never happened.
TEST_F(SuperBlockFoldTest, TheFoldCarriesTheWholeSetFromTheCoreThatSuppliedTheMinimum) {
    MakeSingleStream();
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 7}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/2, 950, 850, 1050, 9}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/3, 970, 870, 1070, 9}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 400, 200, 600, 2}).ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    const WalAnchorFields got = reloaded.value().wal_anchor(0);
    EXPECT_EQ(got.redo_start_lsn, 200u);
    EXPECT_EQ(got.checkpoint_lsn, 400u);   // core 1's, not core 0's 900
    EXPECT_EQ(got.durable_lsn, 600u);      // core 1's, not core 0's 1000
    EXPECT_EQ(got.segment_no, 2u);         // core 1's, not core 0's 7
}

// A core checkpointing again must be able to lift the floor - otherwise the
// anchor is pinned at the oldest number any core ever published and the
// bounded-RTO guarantee the checkpoint exists for never improves.
TEST_F(SuperBlockFoldTest, ACoresLaterCheckpointReplacesItsOwnContributionToTheFold) {
    MakeSingleStream();
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/2, 950, 850, 1050, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/3, 970, 870, 1070, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 400, 200, 600, 0}).ok());
    ASSERT_EQ(Reload().value().wal_anchor(0).redo_start_lsn, 200u);

    // Core 1 moves past core 0, so core 0 is now the laggard.
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 2000, 1900, 2100, 0}).ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 800u);
    EXPECT_EQ(anchor.folded_cores(), 4u);
}

// **The case the warm-up exists for.** Core 0 checkpoints first at a high
// redo start while cores 1..3 have not checkpointed in this run at all.
// Folding over the map alone would move the one anchor to core 0's number
// and the next crash would replay from there - past records the other
// cores' still-dirty pages need. The anchor must stay where the mount left
// it until every core has spoken.
TEST_F(SuperBlockFoldTest, TheAnchorDoesNotAdvanceWhileACoreHasNeverPublished) {
    MakeSingleStream(/*cores=*/4);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 850, 1050, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/2, 970, 870, 1070, 0}).ok());

    // Three of four. A fresh database's mount anchor is all zeroes, which
    // reads as "replay from the start of the stream" - safe, and not 800.
    auto held = Reload();
    ASSERT_TRUE(held.ok());
    EXPECT_EQ(held.value().wal_anchor(0).redo_start_lsn, 0u);

    // The fourth core speaks and the anchor may move.
    ASSERT_TRUE(anchor.Publish({/*core_id=*/3, 990, 890, 1090, 0}).ok());
    auto moved = Reload();
    ASSERT_TRUE(moved.ok());
    EXPECT_EQ(moved.value().wal_anchor(0).redo_start_lsn, 800u);
}

// The floor the warm-up holds to is the mount's own anchor, not zero - a
// database that has run before must not be pushed back to replaying its
// whole log every time it restarts.
TEST_F(SuperBlockFoldTest, TheWarmUpHoldsAtTheMountAnchorRatherThanTheStartOfTheLog) {
    MakeSingleStream(/*cores=*/4);
    ASSERT_TRUE(superblock_.SetWalAnchor(0, WalAnchorFields{5000, 4000, 6000, 1}).ok());
    {
        auto page = store_.GetUnpinned(kSuperBlockPageId);
        ASSERT_TRUE(page.ok());
        superblock_.Encode(page.value());
    }

    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 9000, 8000, 9500, 2}).ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 4000u)
        << "the warm-up must hold the mount's anchor, not reset to zero";
}

// A sync failure leaves the map ahead of the page - a state the fold
// created and the per-core path never had. The map is the source of truth
// and is monotone per core, so the next successful publish rewrites the
// whole fold including the contribution whose sync failed.
TEST_F(SuperBlockFoldTest, AFailedSyncKeepsTheCoresContributionForTheNextPublish) {
    UnsyncablePageStore store;
    auto page = store.CreateAtUnpinned(kSuperBlockPageId);
    ASSERT_TRUE(page.ok());
    // No topology patch: `CreateFresh` writes `kSingleStream` (AM-S4(d)),
    // so setting the core count is the whole of what this needs.
    superblock_ = SuperBlock::CreateFresh(1000, storage::kDefaultInlineCellWidth, /*cores=*/4);
    superblock_.Encode(page.value());

    SuperBlockCheckpointAnchor anchor(superblock_, store);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 850, 1050, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/2, 970, 870, 1070, 0}).ok());

    // Core 3's publish reaches the map but not the platter.
    store.FailSync(true);
    EXPECT_FALSE(anchor.Publish({/*core_id=*/3, 500, 400, 600, 0}).ok());
    EXPECT_EQ(anchor.folded_cores(), 4u);

    // It republishes higher; the fold must still know 400 was superseded
    // and land on core 0's 800 as the new minimum.
    store.FailSync(false);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/3, 2000, 1900, 2100, 0}).ok());

    auto on_disk = store.GetUnpinned(kSuperBlockPageId);
    ASSERT_TRUE(on_disk.ok());
    auto reloaded = SuperBlock::Decode(std::span<const std::byte, kPageSize>(on_disk.value()));
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 800u);
}

// A synchronous publish (mount, shutdown, a restore's discharge) syncs the
// pages its anchor stands for before page 0 holds the anchor: in one `fsync`
// with them, page 0 could land while a page it names was dropped.
TEST_F(SuperBlockFoldTest, ASynchronousPublishSyncsItsPagesBeforePageZeroHoldsTheAnchor) {
    UnsyncablePageStore store;
    auto page = store.CreateAtUnpinned(kSuperBlockPageId);
    ASSERT_TRUE(page.ok());
    superblock_ = SuperBlock::CreateFresh(1000, storage::kDefaultInlineCellWidth, /*cores=*/1);
    superblock_.Encode(page.value());
    SuperBlockCheckpointAnchor anchor(superblock_, store);

    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    EXPECT_EQ(store.anchors_at_sync(), (std::vector<std::uint64_t>{0, 800}));

    // A failed first sync encodes nothing: page 0 keeps the landed anchor.
    store.FailSync(true);
    EXPECT_FALSE(anchor.Publish({/*core_id=*/0, 2000, 1900, 2100, 0}).ok());
    EXPECT_EQ(store.anchors_at_sync().back(), 800u);
    auto on_disk = store.GetUnpinned(kSuperBlockPageId);
    ASSERT_TRUE(on_disk.ok());
    auto reloaded = SuperBlock::Decode(std::span<const std::byte, kPageSize>(on_disk.value()));
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 800u);
}

// The warm-up gate asks *which* cores have published, not how many
// anchors arrived. An id the volume has no core for would otherwise set a
// bit `core_count` does not account for, release the warm-up early, and
// put a phantom core's number into the minimum.
TEST_F(SuperBlockFoldTest, AnAnchorNamingACoreTheVolumeDoesNotHaveIsRefused) {
    MakeSingleStream(/*cores=*/4);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    Status refused = anchor.Publish({/*core_id=*/9, 400, 200, 600, 0});
    EXPECT_FALSE(refused.ok());
    EXPECT_EQ(refused.code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(anchor.folded_cores(), 0u);
    EXPECT_EQ(anchor.publishes(), 0u);
}

// The floor must ignore slots nobody ever published into. Under one
// stream slots 1..63 hold zeros forever, and a minimum that counted them
// would be 0 on every mount - pinning the warm-up at replay-the-whole-log
// and writing that zero over the real anchor. This is the cell that caught
// it when the floor was first widened to every slot.
TEST_F(SuperBlockFoldTest, TheFloorIgnoresSlotsNobodyEverPublishedInto) {
    MakeSingleStream(/*cores=*/4);
    ASSERT_TRUE(superblock_.SetWalAnchor(0, WalAnchorFields{5000, 4000, 6000, 1}).ok());
    {
        auto page = store_.GetUnpinned(kSuperBlockPageId);
        ASSERT_TRUE(page.ok());
        superblock_.Encode(page.value());
    }
    // Slots 1..63 are all zero here, as they are on every single-stream
    // volume, and the floor must still be core 0's 4000.
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 9000, 8000, 9500, 2}).ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 4000u);
}

// One core is the degenerate fold, and it must be an identity - this is the
// shape a single-core instance and, later, M1's gathered checkpoint take.
TEST_F(SuperBlockFoldTest, OneCoreFoldsToItself) {
    MakeSingleStream(/*cores=*/1);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 4}).ok());

    auto reloaded = Reload();
    ASSERT_TRUE(reloaded.ok());
    EXPECT_EQ(reloaded.value().wal_anchor(0).redo_start_lsn, 800u);
    EXPECT_EQ(reloaded.value().wal_anchor(0).segment_no, 4u);
}

// The refusal AL-S2 added is unreachable through this path, because the
// fold redirects every core to slot 0 before it is consulted. Without the
// fold, a peer's publish would hard-fail the moment the topology flipped.
TEST_F(SuperBlockFoldTest, APeersPublishSucceedsRatherThanHittingTheSlotRefusal) {
    MakeSingleStream(/*cores=*/8);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);

    Status s = anchor.Publish({/*core_id=*/5, 400, 200, 600, 0});
    EXPECT_TRUE(s.ok()) << s.message();
    EXPECT_EQ(anchor.publishes(), 1u);
}

TEST_F(SuperBlockAnchorTest, AFailedSyncIsReportedAndLeavesTheOldAnchorOnDisk) {
    UnsyncablePageStore store;
    auto page = store.CreateAt(kSuperBlockPageId);
    ASSERT_TRUE(page.ok());
    SuperBlock sb = SuperBlock::CreateFresh(1000);
    sb.Encode(page.value().bytes());

    SuperBlockCheckpointAnchor anchor(sb, store);
    ASSERT_TRUE(anchor.Publish({0, 100, 200, 300, 0}).ok());

    store.FailSync(true);
    Status s = anchor.Publish({0, 400, 500, 600, 0});
    EXPECT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kIoError);
    EXPECT_EQ(anchor.publishes(), 1u);  // the failed one does not count

    // Recovery replaying from the *older* redo start costs time, never
    // correctness - which is why a failed publish is safe to report and
    // retry rather than something the caller must repair.
    auto reloaded = store.Get(kSuperBlockPageId);
    ASSERT_TRUE(reloaded.ok());
    auto decoded = SuperBlock::Decode(std::span<const std::byte, kPageSize>(reloaded.value().bytes()));
    ASSERT_TRUE(decoded.ok());
    EXPECT_LE(decoded.value().wal_anchor(0).redo_start_lsn, 500u);
}

TEST_F(SuperBlockAnchorTest, PublishingForACoreBeyondTheTableIsRefused) {
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    Status s = anchor.Publish({kMaxCores, 100, 200, 300, 0});
    EXPECT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(anchor.publishes(), 0u);
}

// ---- Page 0's two writers (AT-S8) --------------------------------------
//
// A peer's checkpoint publishes here from its own core since
// `RemoteCheckpointAnchor` and `kAnchorWrite` retired, while core 0's
// transaction-id carve raises `next_trx_id` in the same `SuperBlock` and
// encodes it whole. The superblock latch is what keeps one's encode off the
// other's field write. Each cell holds the latch on this thread and proves
// the writer on the other one does not finish until it is released - which
// is the claim, and what removing either guard fails.

namespace {
constexpr auto kLatchWait = std::chrono::milliseconds(50);
}  // namespace

TEST_F(SuperBlockAnchorTest, AnAnchorPublishWaitsForTheSuperblockLatch) {
    Latch latch;
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    anchor.SetLatch(&latch);

    std::optional<LatchGuard> held(std::in_place, &latch);
    std::thread peer([&] { EXPECT_TRUE(anchor.Publish({0, 100, 200, 300, 0}).ok()); });
    std::this_thread::sleep_for(kLatchWait);
    EXPECT_EQ(anchor.publishes(), 0u) << "the publish ran under another holder's latch";
    EXPECT_EQ(superblock_.wal_anchor(0).redo_start_lsn, 0u);
    held.reset();
    peer.join();
    EXPECT_EQ(anchor.publishes(), 1u);
    EXPECT_EQ(superblock_.wal_anchor(0).redo_start_lsn, 200u);
}

TEST_F(SuperBlockAnchorTest, ATrxIdCarveWaitsForTheSuperblockLatch) {
    Latch latch;
    txn::TrxIdSequence ids(superblock_);
    ids.SetLatch(&latch);
    const std::uint64_t before = superblock_.next_trx_id();

    std::optional<LatchGuard> held(std::in_place, &latch);
    std::atomic<bool> carved{false};
    std::thread core0([&] {
        EXPECT_TRUE(ids.Carve(txn::kTrxIdBlockSize).ok());
        carved.store(true);
    });
    std::this_thread::sleep_for(kLatchWait);
    EXPECT_FALSE(carved.load()) << "the carve raised the ceiling under another holder's latch";
    held.reset();
    core0.join();
    EXPECT_EQ(superblock_.next_trx_id(), before + txn::kTrxIdBlockSize);
}

// ---- Recycling's bound (BC-S3, `workorder-bc-wal-recycling.md` BC-R1) ----

// The fold can step back (§1.5); the encoded anchor does not. Once segments
// below a redo start may be gone, a lower one written to page 0 would send
// the next mount to a segment that is not there.
TEST_F(SuperBlockFoldTest, AFoldBelowAnEncodedAnchorIsEncodedAtTheEncodedOne) {
    MakeSingleStream(/*cores=*/2);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 900, 1050, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 1100, 1000, 1150, 0}).ok());
    ASSERT_EQ(Reload().value().wal_anchor(0).redo_start_lsn, 900u);
    ASSERT_EQ(anchor.durable_redo_start(), 900u);

    // Core 1's next checkpoint names an older recLSN than its last one did.
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 1200, 850, 1250, 0}).ok());
    EXPECT_EQ(Reload().value().wal_anchor(0).redo_start_lsn, 900u);
    EXPECT_EQ(anchor.durable_redo_start(), 900u);
}

// ---- WAL-AI-001: the cores' bound ------------------------------------------

// No core states a term before it has published: the bound is none, and
// the run's landing is the fold (R1's warm-up).
TEST_F(SuperBlockFoldTest, TheCoresBoundIsNoneWhileACoreHasNeverPublished) {
    MakeSingleStream(/*cores=*/3);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 850, 1050, 0}).ok());
    anchor.TxnFloorSlot(0)->store(5000);
    anchor.TxnFloorSlot(1)->store(5000);
    EXPECT_EQ(anchor.CoresBound(/*publishing_core=*/0), wal::kNoLsn);
}

// Each other core's term is the higher of its begin record and its word;
// the publishing core's own term is left out (the run itself holds its
// landing at or below its begin record).
TEST_F(SuperBlockFoldTest, TheCoresBoundIsTheLowestOfEachOtherCoresHigherTerm) {
    MakeSingleStream(/*cores=*/3);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 850, 1050, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/2, 970, 870, 1070, 0}).ok());

    // No word stored yet: each core is held at its begin record, the fold's
    // own protection of its active table.
    EXPECT_EQ(anchor.CoresBound(2), 900u);
    // Core 0's word past its begin record lifts its term; core 1 binds.
    anchor.TxnFloorSlot(0)->store(4000);
    EXPECT_EQ(anchor.CoresBound(2), 950u);
    anchor.TxnFloorSlot(1)->store(3000);
    EXPECT_EQ(anchor.CoresBound(2), 3000u);
    // A word below the begin record is not a bound below it.
    anchor.TxnFloorSlot(1)->store(10);
    EXPECT_EQ(anchor.CoresBound(2), 950u);
    // The publishing core's own word and begin record are not its term.
    anchor.TxnFloorSlot(2)->store(1);
    EXPECT_EQ(anchor.CoresBound(2), 950u);
    EXPECT_EQ(anchor.CoresBound(1), 970u);  // core 0 at 4000, core 2 at 970
}

// With one core no other core states a term: the bound lowers nothing, so
// the landing is the run's own begin record.
TEST_F(SuperBlockFoldTest, OneCoresBoundLowersNothing) {
    MakeSingleStream(/*cores=*/1);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    EXPECT_GT(anchor.CoresBound(0), 900u);
}

// A run bounded by the cores' terms lands as it is, above the fold, and the
// never-down rule (BC-R1) still holds for a bounded record below what was
// encoded.
TEST_F(SuperBlockFoldTest, ABoundedRunLandsAsItIsAndNeverBelowTheEncodedFloor) {
    MakeSingleStream(/*cores=*/2);
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 900, 800, 1000, 0}).ok());
    ASSERT_TRUE(anchor.Publish({/*core_id=*/1, 950, 850, 1050, 0}).ok());
    ASSERT_EQ(Reload().value().wal_anchor(0).redo_start_lsn, 800u);

    wal::CheckpointAnchorRecord bounded{/*core_id=*/1, 3000, 2900, 3100, 2};
    bounded.cores_bounded = true;
    auto page = anchor.Encode(bounded);
    ASSERT_TRUE(page.ok());
    anchor.Commit();
    const WalAnchorFields got = Reload().value().wal_anchor(0);
    EXPECT_EQ(got.redo_start_lsn, 2900u);  // the fold would have said 800
    EXPECT_EQ(got.checkpoint_lsn, 3000u);
    EXPECT_EQ(got.durable_lsn, 3100u);
    EXPECT_EQ(got.segment_no, 2u);
    EXPECT_EQ(anchor.durable_redo_start(), 2900u);

    wal::CheckpointAnchorRecord lower{/*core_id=*/0, 3200, 2000, 3300, 1};
    lower.cores_bounded = true;
    ASSERT_TRUE(anchor.Encode(lower).ok());
    anchor.Commit();
    EXPECT_EQ(Reload().value().wal_anchor(0).redo_start_lsn, 2900u);

    // A synchronous publish is the fold, floored the same way.
    ASSERT_TRUE(anchor.Publish({/*core_id=*/0, 3400, 1500, 3500, 0}).ok());
    EXPECT_EQ(Reload().value().wal_anchor(0).redo_start_lsn, 2900u);
}

// `D` moves on a sync that returned OK, and the recycler sees exactly those
// moves - never the in-memory fold a failed sync leaves ahead of the page.
TEST_F(SuperBlockAnchorTest, TheRecyclerIsHandedOnlyARedoStartThePlatterHolds) {
    UnsyncablePageStore store;
    auto page = store.CreateAt(kSuperBlockPageId);
    ASSERT_TRUE(page.ok());
    SuperBlock sb = SuperBlock::CreateFresh(1000);
    sb.Encode(page.value().bytes());

    SuperBlockCheckpointAnchor anchor(sb, store);
    std::vector<wal::Lsn> handed;
    anchor.SetRecycler([&](wal::Lsn d, bool) {
        handed.push_back(d);
        return true;
    });

    ASSERT_TRUE(anchor.Publish({0, 100, 200, 300, 0}).ok());
    store.FailSync(true);
    EXPECT_FALSE(anchor.Publish({0, 400, 500, 600, 0}).ok());
    EXPECT_EQ(anchor.durable_redo_start(), 200u);
    store.FailSync(false);
    ASSERT_TRUE(anchor.Publish({0, 400, 500, 600, 0}).ok());
    ASSERT_TRUE(anchor.Publish({0, 400, 500, 600, 0}).ok());  // no advance, no call

    EXPECT_EQ(handed, (std::vector<wal::Lsn>{200, 500}));
}

// CZ-S3 (C1c, CZ-Q22 (a)): the run task's commit tries the recycle; a busy
// answer is a skip, the sixteenth skip in a row sends the next commit to the
// blocking detach, and a commit that advances nothing owes none.
TEST_F(SuperBlockAnchorTest, ARecycleSkippedSixteenTimesInARowIsTakenBlocking) {
    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    bool busy = true;
    std::vector<bool> asked_tried;
    anchor.SetRecycler([&](wal::Lsn, bool tried) {
        asked_tried.push_back(tried);
        return !(tried && busy);
    });
    wal::Lsn redo = 1'000;
    const auto commit = [&] {
        redo += 100;
        EXPECT_TRUE(anchor.Encode({0, redo, redo, redo, 0}).ok());
        return anchor.Commit();
    };
    for (std::uint32_t i = 0; i < SuperBlockCheckpointAnchor::kRecycleSkipBound; ++i) {
        EXPECT_EQ(commit(), wal::RecycleOutcome::kSkipped) << i;
    }
    EXPECT_EQ(commit(), wal::RecycleOutcome::kBlocked);
    EXPECT_FALSE(asked_tried.back()) << "past the bound the detach was still tried";
    EXPECT_EQ(commit(), wal::RecycleOutcome::kSkipped) << "the row did not restart";
    busy = false;
    EXPECT_EQ(commit(), wal::RecycleOutcome::kDone);
    EXPECT_TRUE(asked_tried.back());
    // No advance: nothing owed.
    EXPECT_TRUE(anchor.Encode({0, redo, redo, redo, 0}).ok());
    EXPECT_EQ(anchor.Commit(), wal::RecycleOutcome::kNone);
    // The synchronous publish never tries.
    ASSERT_TRUE(anchor.Publish({0, redo + 100, redo + 100, redo + 100, 0}).ok());
    EXPECT_FALSE(asked_tried.back());
}

// The whole path: a published anchor's redo start reaches the log, and
// exactly the segments wholly below it leave the device. Inline here - this
// manager has no writer thread - as in the simulator.
TEST_F(SuperBlockAnchorTest, APublishRemovesExactlyTheSegmentsWhollyBelowItsRedoStart) {
    auto device = wal::MemoryLogDevice::Create(wal::kMinSegmentSize);
    ASSERT_TRUE(device.ok());
    auto wal = wal::WalManager::Open(device.value().get(), clock_, /*core_id=*/0);
    ASSERT_TRUE(wal.ok());
    const std::vector<std::byte> payload(2048, std::byte{0x5A});
    while (device.value()->end_segment() < 5) {
        ASSERT_TRUE(wal.value()->Append({wal::RecordType::kHeapInsert, 1, 1}, payload).ok());
    }
    ASSERT_TRUE(wal.value()->SyncAll().ok());

    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    anchor.SetRecycler([&](wal::Lsn d, bool tried) { return wal.value()->RecycleBelow(d, tried); });

    // Inside segment 2: segments 0 and 1 are wholly below it, 2 is not.
    const wal::Lsn inside_two = 2 * wal::kMinSegmentSize + wal::kSegmentHeaderSize;
    ASSERT_TRUE(anchor.Publish({0, inside_two, inside_two, inside_two, 2}).ok());
    EXPECT_EQ(device.value()->first_segment(), 2u);
    EXPECT_EQ(device.value()->segments_removed(), 2u);

    // Exactly at segment 3's start: segment 2 is wholly below it now.
    const wal::Lsn at_three = 3 * wal::kMinSegmentSize;
    ASSERT_TRUE(anchor.Publish({0, at_three, at_three, at_three, 3}).ok());
    EXPECT_EQ(device.value()->first_segment(), 3u);

    // Past the last segment's start: everything but the last.
    const wal::Lsn past = 9 * wal::kMinSegmentSize;
    ASSERT_TRUE(anchor.Publish({0, past, past, past, 9}).ok());
    EXPECT_EQ(device.value()->first_segment(), device.value()->end_segment() - 1);
    EXPECT_EQ(wal.value()->recycle_failures(), 0u);
}


// BC-R3's other half: `Open` skips the segments below the mount anchor and
// deletes none, and the first publish after the mount - the completion
// checkpoint's - is what removes them, once the mount has gone through.
TEST_F(SuperBlockAnchorTest, LeftoversBelowTheMountAnchorGoWithTheFirstPublishNotWithOpen) {
    const std::string dir = (std::filesystem::temp_directory_path() /
                             ("kds_bc_s3_leftovers_" + std::to_string(::getpid())))
                                .string();
    std::filesystem::remove_all(dir);
    constexpr std::uint64_t kSegment = wal::kMinSegmentSize;
    {
        auto device = wal::FileLogDevice::Open(kds::kUnnamedVolumeId, dir, 0, kSegment);
        ASSERT_TRUE(device.ok());
        auto wal = wal::WalManager::Open(device.value().get(), clock_, /*core_id=*/0);
        ASSERT_TRUE(wal.ok());
        const std::vector<std::byte> payload(2048, std::byte{0x44});
        while (device.value()->end_segment() < 4) {
            ASSERT_TRUE(wal.value()->Append({wal::RecordType::kHeapInsert, 1, 1}, payload).ok());
        }
        ASSERT_TRUE(wal.value()->SyncAll().ok());
    }
    const auto present = [&](std::uint64_t s) {
        return std::filesystem::exists(dir + "/wal-0-" + std::to_string(s) + ".log");
    };

    // The mount: the anchor names segment 2.
    auto device = wal::FileLogDevice::Open(kds::kUnnamedVolumeId, dir, 0, kSegment, /*first_needed=*/2);
    ASSERT_TRUE(device.ok()) << device.status().message();
    EXPECT_TRUE(present(0) && present(1)) << "Open deletes nothing";
    auto wal = wal::WalManager::Open(device.value().get(), clock_, /*core_id=*/0);
    ASSERT_TRUE(wal.ok()) << wal.status().message();

    SuperBlockCheckpointAnchor anchor(superblock_, store_);
    anchor.SetRecycler([&](wal::Lsn d, bool tried) { return wal.value()->RecycleBelow(d, tried); });
    const wal::Lsn in_two = 2 * kSegment + wal::kSegmentHeaderSize;
    ASSERT_TRUE(anchor.Publish({0, in_two, in_two, in_two, 2}).ok());
    EXPECT_FALSE(present(0) || present(1));
    EXPECT_TRUE(present(2) && present(3));
    std::filesystem::remove_all(dir);
}

}  // namespace
}  // namespace kds::server
