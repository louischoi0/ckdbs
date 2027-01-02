#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <span>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/memory_page_device.hpp"
#include "frame_budget_override.hpp"

// Buffer-pool frame reclamation (docs/inflight/in-progress/workplan-eviction.md EV01-EV02).
//
// The decision this file backs is EV1: reclamation is **pin refcount + clock
// second chance**, not epoch-based. What that buys is a guarantee that can be
// stated as a test rather than as a discipline - a frame somebody holds is
// never reclaimed - and this file is that statement.
//
// Two things worth knowing before editing it.
//
// **The sweep must be reclaiming something for the refusals to mean
// anything.** A test that asserts "the pinned frame survived" against a sweep
// that reclaimed nothing at all is a tautology, and would pass just as well
// if `EvictColdFrames` were `return 0;`. Every refusal test below therefore
// checks a *victim* fell in the same pass, so the sweep is provably doing its
// job while declining to touch the protected frame.
//
// **Nothing calls the sweep in production** (EV7 - eviction stays off until
// EV03 has migrated every caller off raw spans, because a raw span into a
// reclaimed frame is a use-after-free and `page.md` §3 says so). These tests
// call it directly. That is the point: the guarantee AST04 needs has to be
// true *now*, so the Bound Cabin can be built against it, without eviction
// being on anywhere.

namespace kds::storage {
namespace {

// Enough pages that a sweep has somewhere to go, few enough to enumerate.
class EvictionTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
        ASSERT_TRUE(device.ok()) << device.status().message();
        device_ = std::move(device.value());

        auto store = DevicePageStore::Open(*device_, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
    }

    // A fresh page, written, flushed and dropped from the pool - so a later
    // Get() faults it back in and the sweep has a *clean* frame to work with.
    // A frame that was only ever created is dirty, and a dirty frame is
    // deliberately not a victim (EV02).
    PageId MakeCleanResidentPage(std::byte fill) {
        auto created = store_->CreateNew();
        EXPECT_TRUE(created.ok()) << created.status().message();
        const PageId id = created.value().first;
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        created.value().second.bytes()[kPageBodyOffset] = fill;
        EXPECT_TRUE(store_->Sync().ok());
        // Sync writes back but leaves the frame resident and clean.
        return id;
    }

    // The fixture's store, synced and replaced by one of `frames` capacity
    // over the same device (BE-R3: the capacity is fixed at `Open`).
    void ReopenWith(std::size_t frames) {
        ASSERT_TRUE(store_->Sync().ok());
        store_.reset();
        auto store = DevicePageStore::Open(*device_, FrameCapacity{frames}, /*first_new_page_id=*/16);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
    }

    std::unique_ptr<MemoryPageDevice> device_;
    std::unique_ptr<DevicePageStore> store_;
};

// ---- EV01: the handle ---------------------------------------------------

TEST_F(EvictionTest, APageRefPinsForItsLifetimeAndUnpinsExactlyOnce) {
    const PageId id = MakeCleanResidentPage(std::byte{1});
    EXPECT_EQ(store_->pinned_frames(), 0u);

    {
        auto ref = store_->PinnedGet(id);
        ASSERT_TRUE(ref.ok()) << ref.status().message();
        EXPECT_TRUE(ref.value().valid());
        EXPECT_EQ(ref.value().page_id(), id);
        EXPECT_EQ(store_->pinned_frames(), 1u);

        // A second handle to the same page is a second pin, not a shared
        // one: the count is what makes "somebody is still holding it" true
        // after the first is dropped.
        {
            auto second = store_->PinnedGetForRead(id);
            ASSERT_TRUE(second.ok());
            EXPECT_EQ(store_->pinned_frames(), 1u);  // one frame...
            EXPECT_EQ(store_->EvictColdFrames(8), 0u);
        }
        // ...and still pinned after the inner one dies.
        EXPECT_EQ(store_->pinned_frames(), 1u);
    }

    EXPECT_EQ(store_->pinned_frames(), 0u);
}

TEST_F(EvictionTest, MovingAHandleTransfersThePinRatherThanDuplicatingIt) {
    const PageId id = MakeCleanResidentPage(std::byte{2});

    auto ref = store_->PinnedGet(id);
    ASSERT_TRUE(ref.ok());
    DevicePageStore::PageRef moved = std::move(ref.value());

    EXPECT_TRUE(moved.valid());
    EXPECT_FALSE(ref.value().valid()) << "the source is emptied, so it drops nothing";
    EXPECT_EQ(store_->pinned_frames(), 1u);

    moved.Release();
    EXPECT_EQ(store_->pinned_frames(), 0u);

    // Release is idempotent - the destructor calls it again on the way out.
    moved.Release();
    EXPECT_EQ(store_->pinned_frames(), 0u);
}

TEST_F(EvictionTest, AHandleSeesAndCanDirtyItsOwnBytes) {
    const PageId id = MakeCleanResidentPage(std::byte{3});

    auto ref = store_->PinnedGetForRead(id);
    ASSERT_TRUE(ref.ok());
    EXPECT_EQ(ref.value().bytes()[kPageBodyOffset], std::byte{3});
    EXPECT_EQ(ref.value().bytes().size(), kPageSize);

    // Taken for read, then written: MarkDirty is what keeps the write from
    // being dropped by a pool that trusts the accessor the caller chose.
    ref.value().bytes()[kPageBodyOffset] = std::byte{9};
    ref.value().MarkDirty();
    ref.value().Release();

    ASSERT_TRUE(store_->Sync().ok());
    auto reread = store_->GetForRead(id);
    ASSERT_TRUE(reread.ok());
    EXPECT_EQ(reread.value().bytes()[kPageBodyOffset], std::byte{9});
}

// ---- EV02: the sweep ----------------------------------------------------

TEST_F(EvictionTest, TheSweepReclaimsAColdCleanFrameAndTheBytesComeBack) {
    const PageId id = MakeCleanResidentPage(std::byte{42});
    const std::size_t before = store_->resident_pages();

    // First pass clears the reference bit the creating fetch set; the second
    // collects it. That two-lap shape *is* the second chance.
    EXPECT_EQ(store_->EvictColdFrames(8), 1u);
    EXPECT_LT(store_->resident_pages(), before);

    // Reclaimed, not lost: the next fetch faults it back off the device and
    // the bytes are the ones that were written.
    auto back = store_->GetForRead(id);
    ASSERT_TRUE(back.ok()) << back.status().message();
    EXPECT_EQ(back.value().bytes()[kPageBodyOffset], std::byte{42});
}

// EV1's actual claim, and the reason it is a *counter* and not a reference
// bit: a page touched five times outlives one touched once. A bit cannot
// express that - both would be "referenced" and both would fall on the pass
// after next - so this is the test that would still pass against a bit only
// if the counter were not doing its job.
TEST_F(EvictionTest, AFrequentlyTouchedFrameOutlivesARarelyTouchedOne) {
    const PageId hot = MakeCleanResidentPage(std::byte{1});
    const PageId cold = MakeCleanResidentPage(std::byte{2});
    ASSERT_NE(hot, cold);

    // `hot` well past the cap, `cold` just created (usage 1 from its own
    // fetch). Saturation is what bounds how long a once-popular page can
    // hold a frame after falling out of use.
    for (int i = 0; i < 20; ++i) ASSERT_TRUE(store_->GetForRead(hot).ok());

    // One rotation at a time, one frame of budget: `cold`'s counter runs out
    // first, so it is the one reclaimed.
    std::size_t rotations_until_cold_fell = 0;
    while (store_->EvictColdFrames(1) == 0) {
        ++rotations_until_cold_fell;
        ASSERT_LT(rotations_until_cold_fell, 32u) << "the sweep made no progress";
    }
    EXPECT_TRUE(store_->IsAllocated(hot)) << "the hot page outlived the cold one";

    // And `hot` falls too, once its counter is walked down - saturating, so
    // 20 touches cost no more rotations than the cap allows.
    std::size_t more = 0;
    for (int pass = 0; pass < 8 && more == 0; ++pass) more = store_->EvictColdFrames(1);
    EXPECT_EQ(more, 1u) << "a saturating counter is bounded by the cap, not by touch count";
}

TEST_F(EvictionTest, ADirtyFrameIsSkippedRatherThanDropped) {
    // Created and not synced, so the frame is dirty and its write is only in
    // memory. Dropping it would lose that write, which is why EV02 refuses
    // dirty victims outright and leaves them to EV04's WAL-gated flush.
    auto created = store_->CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId dirty = created.value().first;
    created.value().second.bytes()[kPageBodyOffset] = std::byte{7};
    // Setup done: the pin drops, so the sweep sees a cold dirty frame
    // rather than a pinned one - the lifetime discipline every caller now
    // follows (MG01). Without this the sweep's pin refusal fires first and
    // the dirty branch under test is never reached.
    created.value().second.Release();

    EXPECT_EQ(store_->EvictColdFrames(8), 0u);
    EXPECT_EQ(store_->EvictColdFrames(8), 0u) << "still refused on the second lap";

    // Queued rather than silently skipped: §3.2's fourth branch hands it to
    // §4's writeback, which is EVT03's. Draining the queue is what a
    // background writer will do; here it is the evidence the sweep saw the
    // frame and made the specified decision about it.
    std::vector<PageId> queued = store_->TakeDirtyEvictionQueue();
    EXPECT_NE(std::find(queued.begin(), queued.end(), dirty), queued.end())
        << "the sweep queued the dirty frame for writeback";
    EXPECT_TRUE(store_->TakeDirtyEvictionQueue().empty()) << "taking it clears it";

    // And the write is still there to be flushed.
    ASSERT_TRUE(store_->Sync().ok());
    auto back = store_->GetForRead(dirty);
    ASSERT_TRUE(back.ok());
    EXPECT_EQ(back.value().bytes()[kPageBodyOffset], std::byte{7});
}

// ---- The guarantee AST04 rests on ---------------------------------------

TEST_F(EvictionTest, APinnedFrameIsNeverReclaimedWhileAVictimFallsBesideIt) {
    const PageId pinned = MakeCleanResidentPage(std::byte{1});
    const PageId victim = MakeCleanResidentPage(std::byte{2});
    ASSERT_NE(pinned, victim);

    // ForRead, so the frame stays *clean* and the only thing standing
    // between it and the sweep is the pin. Taking it with PinnedGet would
    // dirty it, and a dirty frame is refused for a different reason - which
    // would make this test pass without testing anything.
    auto ref = store_->PinnedGetForRead(pinned);
    ASSERT_TRUE(ref.ok());

    // Generous budget and repeated passes: the refusal is not a budget
    // artefact, and it does not decay.
    std::size_t reclaimed = 0;
    for (int pass = 0; pass < 5; ++pass) reclaimed += store_->EvictColdFrames(64);

    // The victim fell - so the sweep was working, and the assertion below is
    // not a tautology about a sweep that does nothing.
    EXPECT_GE(reclaimed, 1u);
    EXPECT_EQ(store_->pinned_frames(), 1u);

    // The handle's bytes are still the frame's, which is the property the
    // whole design exists for: a reclaimed frame would have freed them.
    EXPECT_EQ(ref.value().bytes()[kPageBodyOffset], std::byte{1});

    // And once released it becomes an ordinary candidate.
    ref.value().Release();
    EXPECT_EQ(store_->pinned_frames(), 0u);
    std::size_t after = 0;
    for (int pass = 0; pass < 2; ++pass) after += store_->EvictColdFrames(64);
    EXPECT_GE(after, 1u) << "unpinning makes it evictable, so the pin was the reason";
}

TEST_F(EvictionTest, APinnedClassFrameIsNeverReclaimedAndNeedsNoPin) {
    // EV3: residency is a property of the page's *class*. This is what
    // `docs/spec/assertion.md` §5's Bound Cabin will declare, and what
    // AST04's "exempt from eviction" acceptance criterion means.
    const PageId resident = MakeCleanResidentPage(std::byte{1});
    const PageId victim = MakeCleanResidentPage(std::byte{2});
    ASSERT_LT(resident, victim) << "CreateNew hands out ascending ids";

    store_->SetResidentLimit(victim);
    EXPECT_TRUE(store_->IsPinnedClass(resident));
    EXPECT_FALSE(store_->IsPinnedClass(victim));

    std::size_t reclaimed = 0;
    for (int pass = 0; pass < 5; ++pass) reclaimed += store_->EvictColdFrames(64);

    EXPECT_GE(reclaimed, 1u) << "the victim fell, so the sweep ran";
    EXPECT_EQ(store_->pinned_frames(), 0u) << "residency is not a pin";

    // Still resident, and still the bytes it had.
    auto still = store_->GetForRead(resident);
    ASSERT_TRUE(still.ok());
    EXPECT_EQ(still.value().bytes()[kPageBodyOffset], std::byte{1});
}

TEST_F(EvictionTest, ThePinnedClassRangeOnlyEverGrows) {
    // A structure that declared itself un-evictable and then found itself
    // evictable is exactly the failure the declaration exists to prevent, so
    // lowering the limit is silently refused rather than honoured.
    store_->SetResidentLimit(100);
    EXPECT_TRUE(store_->IsPinnedClass(50));

    store_->SetResidentLimit(10);
    EXPECT_TRUE(store_->IsPinnedClass(50)) << "the limit did not fall";

    store_->SetResidentLimit(200);
    EXPECT_TRUE(store_->IsPinnedClass(150));
}

TEST_F(EvictionTest, AnEmptyOrZeroBudgetSweepIsAWellDefinedNoOp) {
    EXPECT_EQ(store_->EvictColdFrames(0), 0u);
    const PageId id = MakeCleanResidentPage(std::byte{1});
    EXPECT_EQ(store_->EvictColdFrames(0), 0u);
    EXPECT_TRUE(store_->IsAllocated(id));
}

// ---- EVT03: the writeback primitive, the drain, the watermark loop ------

// The flush-before-evict oracle, checked by construction: the gate flips a
// flag when asked, and the device refuses to count a write that arrived
// before it - so "no page write ever precedes its WAL durability point" is
// a counter that must stay zero, not an inspection.
class GateProbe final : public wal::WalDurability {
public:
    // **Atomic since AM-S3**: one store now serves every core, so a
    // writeback and a stamper reach this from two threads and the
    // single-threaded cells below are unaffected by the change.
    wal::Lsn durable_lsn() const noexcept override {
        return durable_.load(std::memory_order_acquire);
    }
    Status EnsureDurable(wal::Lsn lsn) override {
        if (asks_.fetch_add(1, std::memory_order_acq_rel) == 0 && on_first_ask) on_first_ask();
        wal::Lsn seen = durable_.load(std::memory_order_acquire);
        while (lsn >= seen && !durable_.compare_exchange_weak(seen, lsn + 1,
                                                             std::memory_order_acq_rel)) {
        }
        return Status::OK();
    }
    bool asked() const noexcept { return asks() > 0; }
    int asks() const noexcept { return asks_.load(std::memory_order_acquire); }

    // Runs inside the first `EnsureDurable` (BA-S1's run-gate cell). The
    // store calls the gate holding no latch - `AwaitWalGate` drops the
    // structure latch before it asks - so the hook may stamp a page.
    std::function<void()> on_first_ask;

private:
    std::atomic<wal::Lsn> durable_{1};  // a real record LSN is never 0
    std::atomic<int> asks_{0};
};

class ProbedDevice final : public PageDevice {
public:
    ProbedDevice(PageDevice& inner, const GateProbe* gate) : inner_(inner), gate_(gate) {}

    std::uint32_t page_capacity() const noexcept override { return inner_.page_capacity(); }
    Status ReadPage(PageId id, std::span<std::byte, kPageSize> out) override {
        return inner_.ReadPage(id, out);
    }
    Status WritePage(PageId id, std::span<const std::byte, kPageSize> in) override {
        Note();
        CheckDurable(id, in);
        ++page_writes_;
        return inner_.WritePage(id, in);
    }
    Status WritePageRun(PageId first, std::uint32_t nr, std::span<const std::byte> in) override {
        Note();
        for (std::uint32_t k = 0; k < nr; ++k) {
            CheckDurable(first + k, std::span<const std::byte, kPageSize>(
                                        in.data() + k * kPageSize, kPageSize));
        }
        ++run_writes_;
        return inner_.WritePageRun(first, nr, in);
    }
    Status EnsureCapacity(std::uint32_t nr_pages) override {
        return inner_.EnsureCapacity(nr_pages);
    }
    Status Sync() override { return inner_.Sync(); }

    std::size_t page_writes() const noexcept { return page_writes_; }
    std::size_t run_writes() const noexcept { return run_writes_; }
    std::size_t writes_before_gate() const noexcept { return writes_before_gate_; }
    // **The sharp question** (AM-S3): not "was the gate ever asked" but "was
    // *this page* durable when it went out". `writes_before_gate()` stops
    // being able to fail after the first gate call, which is enough for a
    // single-threaded cell and says almost nothing once several threads are
    // dirtying at once. This reads the page_lsn out of the bytes on their
    // way to the device and compares it against the watermark, which is the
    // invariant itself: `IsDurable(l)` is `durable_lsn() > l`.
    std::size_t writes_past_durable() const noexcept {
        return writes_past_durable_.load(std::memory_order_acquire);
    }

private:
    void CheckDurable(PageId id, std::span<const std::byte, kPageSize> page) {
        if (gate_ == nullptr) return;
        // **A map page has no `page_lsn` field**, so the bytes at that
        // offset are bitmap and read back as an arbitrary number. Skipped by
        // id, which is how every other caller decides it (`IsMapPageId` is
        // arithmetic, not a flag) - and the omission was not theoretical: it
        // made this cell pass alone and fail under `ctest -j4`, where the
        // map is flushed often enough to be caught mid-run. A flaky cell is
        // worse than none, and the flake was the probe's, not the engine's.
        if (IsMapPageId(id)) return;
        const std::uint64_t lsn = GetPageLsn(page);
        if (lsn == wal::kNoLsn) return;  // never logged: nothing to be ahead of
        if (lsn >= gate_->durable_lsn()) {
            writes_past_durable_.fetch_add(1, std::memory_order_relaxed);
        }
    }
    void Note() {
        if (gate_ != nullptr && !gate_->asked()) ++writes_before_gate_;
    }
    PageDevice& inner_;
    const GateProbe* gate_;
    std::size_t page_writes_ = 0;
    std::size_t run_writes_ = 0;
    std::size_t writes_before_gate_ = 0;
    std::atomic<std::size_t> writes_past_durable_{0};
};

TEST_F(EvictionTest, TheDrainWritesQueuedDirtCleanAndTheNextSweepReclaims) {
    // Three dirty frames at usage zero: the sweep queues, never reclaims.
    std::vector<PageId> ids;
    for (int i = 0; i < 3; ++i) {
        auto created = store_->CreateNew();
        ASSERT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        created.value().second.bytes()[kPageBodyOffset] = std::byte{static_cast<unsigned char>(10 + i)};
        ids.push_back(created.value().first);
    }
    EXPECT_EQ(store_->EvictColdFrames(8), 0u);

    // The drain is §4's steps in order, ending clean - and *only* clean:
    // the frames stay cached "until frames are actually needed".
    auto drained = store_->DrainDirtyEvictionQueue();
    ASSERT_TRUE(drained.ok()) << drained.status().message();
    EXPECT_GE(drained.value(), 3u);
    EXPECT_TRUE(store_->DirtyPageIds().empty());
    const std::size_t resident_after_drain = store_->resident_pages();

    // The sweep's next visit reclaims what the drain cleaned (§4), and the
    // bytes come back from the device intact.
    EXPECT_GE(store_->EvictColdFrames(8), 3u);
    EXPECT_LT(store_->resident_pages(), resident_after_drain);
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto back = store_->GetForRead(ids[i]);
        ASSERT_TRUE(back.ok()) << back.status().message();
        EXPECT_EQ(back.value().bytes()[kPageBodyOffset],
                  std::byte{static_cast<unsigned char>(10 + i)});
    }

    // An empty queue drains to zero, not to an error.
    auto empty = store_->DrainDirtyEvictionQueue();
    ASSERT_TRUE(empty.ok());
    EXPECT_EQ(empty.value(), 0u);
}

// A writeback tick's slice writes its bound and leaves the rest queued, and
// says so until the queue is written (AUDIT_001 20-3).
TEST_F(EvictionTest, AWritebackSliceWritesItsBoundAndLeavesTheRestQueued) {
    for (int i = 0; i < 10; ++i) {
        auto created = store_->CreateNew();
        ASSERT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
    }
    EXPECT_EQ(store_->EvictColdFrames(16), 0u);
    const std::size_t dirty = store_->DirtyPageIds().size();
    ASSERT_GE(dirty, 10u);

    auto more = store_->WritebackSlice(4);
    ASSERT_TRUE(more.ok()) << more.status().message();
    EXPECT_TRUE(more.value());
    EXPECT_EQ(store_->DirtyPageIds().size(), dirty - 4);
    std::size_t slices = 1;
    while (more.value()) {
        more = store_->WritebackSlice(4);
        ASSERT_TRUE(more.ok()) << more.status().message();
        ASSERT_LE(++slices, dirty / 4 + 1);
    }
    EXPECT_TRUE(store_->DirtyPageIds().empty()) << "every queued page was still written";
}

// A drain's run that another core cuts short at its third page writes the
// two-page prefix it copied, and only those bytes (the audit's G23): the
// buffer was the uncut run's, which every device refuses for its length,
// so the pass cleaned nothing.
TEST(EvictionWritebackTest, ADrainRunCutShortByAnotherCoresHoldWritesItsPrefix) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    ProbedDevice probed(*device.value(), /*gate=*/nullptr);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096},
                                        /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    DevicePageStore& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/3);
    SetCurrentCore(0);

    std::vector<PageId> ids;
    for (int i = 0; i < 3; ++i) {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        created.value().second.bytes()[kPageBodyOffset] =
            std::byte{static_cast<unsigned char>(20 + i)};
        ids.push_back(created.value().first);
    }
    ASSERT_EQ(ids[1], ids[0] + 1);
    ASSERT_EQ(ids[2], ids[0] + 2);
    EXPECT_EQ(store.EvictColdFrames(8), 0u);  // dirty at zero: queued

    ASSERT_TRUE(store.LatchFrameForTest(ids[2], PinMode::kExclusive, /*core=*/2).ok());
    auto drained = store.DrainDirtyEvictionQueue();
    ASSERT_TRUE(drained.ok()) << drained.status().message();
    EXPECT_EQ(drained.value(), 2u);
    EXPECT_EQ(probed.run_writes(), 1u);
    EXPECT_EQ(store.DirtyPageIds(), std::vector<PageId>{ids[2]});
    for (int i = 0; i < 2; ++i) {
        std::array<std::byte, kPageSize> on_device{};
        ASSERT_TRUE(device.value()->ReadPage(ids[i], on_device).ok());
        EXPECT_EQ(on_device[kPageBodyOffset], std::byte{static_cast<unsigned char>(20 + i)});
    }

    ASSERT_TRUE(store.UnlatchFrameForTest(ids[2], /*core=*/2).ok());
    (void)store.EvictColdFrames(8);  // reclaims the two cleaned, queues the third
    auto rest = store.DrainDirtyEvictionQueue();
    ASSERT_TRUE(rest.ok()) << rest.status().message();
    EXPECT_EQ(rest.value(), 1u);
    EXPECT_TRUE(store.DirtyPageIds().empty());
}

TEST(EvictionWritebackTest, NoPageWritePrecedesItsWalDurabilityPoint) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    GateProbe gate;
    ProbedDevice probed(*device.value(), &gate);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetWalGate(&gate);

    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    ASSERT_TRUE(store.StampPageLsn(created.value().first, /*lsn=*/77).ok());
    created.value().second.Release();  // setup done - the sweep must see it cold

    EXPECT_EQ(store.EvictColdFrames(8), 0u);  // dirty at zero: queued
    auto drained = store.DrainDirtyEvictionQueue();
    ASSERT_TRUE(drained.ok());
    EXPECT_GE(drained.value(), 1u);

    EXPECT_TRUE(gate.asked()) << "writeback never consulted the gate";
    EXPECT_EQ(probed.writes_before_gate(), 0u)
        << "a page write reached the device before its WAL durability point";
}

// **A drain that leaves a pinned frame owes its records no sync** (DX-S1,
// `HighestDirtyPageLsn`). Two queued dirty pages, the second pinned after
// it was queued with a page_lsn far above the first's: `kSkipPinned` writes
// the first only, and the batch's gate asks the log for the first's LSN,
// never the pinned one's. Killed by dropping the pinned test in the gate:
// the probe is then asked for 500.
TEST(EvictionWritebackTest, ADrainLeavingAPinnedFrameAsksTheLogOnlyForWhatItWrites) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    GateProbe gate;
    ProbedDevice probed(*device.value(), &gate);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096},
                                        /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetWalGate(&gate);

    PageId pages[2]{};
    const wal::Lsn lsns[2] = {50, 500};
    for (int i = 0; i < 2; ++i) {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok());
        pages[i] = created.value().first;
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        ASSERT_TRUE(store.StampPageLsn(pages[i], lsns[i]).ok());
        created.value().second.Release();
    }
    EXPECT_EQ(store.EvictColdFrames(8), 0u);  // both dirty at zero: queued
    auto held = store.GetForRead(pages[1]);   // pinned after it was queued
    ASSERT_TRUE(held.ok());

    auto drained = store.DrainDirtyEvictionQueue(DevicePageStore::HeldFrames::kSkipPinned);
    ASSERT_TRUE(drained.ok()) << drained.status().message();
    EXPECT_EQ(drained.value(), 1u);
    EXPECT_EQ(gate.durable_lsn(), lsns[0] + 1) << "the gate was asked for a frame left unwritten";
    const std::vector<PageId> dirty = store.DirtyPageIds();
    EXPECT_EQ(dirty, std::vector<PageId>{pages[1]});
    EXPECT_EQ(probed.writes_before_gate(), 0u);
}

// **Writeback stamps the checksum into its copy, never the frame** (DX-S2).
// The frame is held shared during the copy, so a stamp there was a write
// beside every other share's read. The device holds a page that verifies,
// and the frame's field is what it was. Killed by stamping the frame again.
std::uint32_t ChecksumField(std::span<const std::byte, kPageSize> page) {
    std::uint32_t field = 0;
    std::memcpy(&field, page.data() + kPageChecksumOffset, sizeof field);
    return field;
}

TEST(EvictionWritebackTest, AWritebackStampsItsCopyAndLeavesTheFramesChecksumAlone) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    auto opened = DevicePageStore::Open(*device.value(), ::kds::storage::FrameCapacity{4096},
                                        /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    const std::uint32_t before = ChecksumField(created.value().second.bytes());
    created.value().second.Release();

    ASSERT_TRUE(store.Flush().ok());
    std::array<std::byte, kPageSize> on_device{};
    ASSERT_TRUE(device.value()->ReadPage(page, on_device).ok());
    EXPECT_TRUE(VerifyPageChecksum(on_device).ok()) << "the device holds an unstamped page";
    EXPECT_NE(ChecksumField(on_device), before);
    auto resident = store.GetForRead(page);
    ASSERT_TRUE(resident.ok());
    EXPECT_EQ(ChecksumField(resident.value().bytes()), before) << "the writeback stamped the frame";
}

// The same, as `tsan` reads it (the nightly's `tsan` step runs this suite):
// a reader of the checksum field under a shared hold beside a writer that
// dirties the page and flushes it, on two cores. A stamp into the frame is a
// data race there; the copy's stamp is not.
TEST(EvictionWritebackTest, AReaderOfTheChecksumFieldBesideAWritebackIsNoRace) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    auto opened = DevicePageStore::Open(*device.value(), ::kds::storage::FrameCapacity{4096},
                                        /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/8);
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.Release();

    constexpr int kRounds = 500;
    std::atomic<bool> writing{true};
    std::thread writer([&] {
        SetCurrentCore(0);
        for (int i = 0; i < kRounds; ++i) {
            {
                auto held = store.Get(page);  // exclusive
                if (!held.ok()) break;
                held.value().bytes()[4000] = static_cast<std::byte>(i);
            }
            (void)store.Flush();
        }
        writing.store(false, std::memory_order_release);
    });
    std::thread reader([&] {
        SetCurrentCore(1);
        std::uint32_t sink = 0;
        while (writing.load(std::memory_order_acquire)) {
            auto shared = store.GetForRead(page);
            if (shared.ok()) sink ^= ChecksumField(shared.value().bytes());
        }
        (void)sink;
    });
    writer.join();
    reader.join();
    std::array<std::byte, kPageSize> on_device{};
    ASSERT_TRUE(device.value()->ReadPage(page, on_device).ok());
    EXPECT_TRUE(VerifyPageChecksum(on_device).ok());
}

// **A fail-stopped log writes nothing back** (`wal/durability.hpp`, BC-S4).
// The page below is the shape the page_lsn gate passes: a mutation whose
// record was refused leaves the page dirty at an old, durable page_lsn.
TEST(EvictionWritebackTest, AFailStoppedLogWritesNoPageBack) {
    class StoppedGate final : public wal::WalDurability {
    public:
        wal::Lsn durable_lsn() const noexcept override { return 1000; }
        Status EnsureDurable(wal::Lsn) override { return Status::OK(); }
        bool stopped() const noexcept override { return true; }
    };
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    ProbedDevice probed(*device.value(), /*gate=*/nullptr);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    StoppedGate gate;
    store.SetWalGate(&gate);

    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    ASSERT_TRUE(store.StampPageLsn(page, /*lsn=*/77).ok());  // durable: 77 < 1000
    created.value().second.Release();

    EXPECT_EQ(store.Flush().code(), StatusCode::kIoError);
    const PageId named[] = {page};
    EXPECT_EQ(store.FlushPages(named).code(), StatusCode::kIoError);
    EXPECT_EQ(probed.page_writes() + probed.run_writes(), 0u);
}

// **Flush-before-evict with two cores dirtying one page** (AM-S3). The rule
// is EV02's and it is the one the shared pool puts most at risk: a page's
// bytes may not reach the device before the log record describing them is
// durable. With a frame table per core that was a statement about one
// thread; with one table, a stamper on one core and a writeback on another
// touch the same frame, and the gate call and the write are separated by
// exactly the window AM-S2 spent its stages closing.
//
// The check is the invariant rather than a proxy: the probe reads each
// page's own `page_lsn` out of the bytes on their way to the device and
// compares it against the watermark, so "was the gate asked" cannot stand in
// for "was this page durable".
TEST(EvictionWritebackTest, FlushBeforeEvictHoldsWithTwoCoresDirtyingOnePage) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    GateProbe gate;
    ProbedDevice probed(*device.value(), &gate);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetWalGate(&gate);
    store.SetLatchArmed(true, /*concurrent_pinners=*/8);

    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.Release();

    constexpr int kStampers = 2;
    constexpr int kRounds = 2000;
    std::atomic<int> ready{0};
    std::atomic<int> flushes{0};
    std::vector<std::thread> threads;

    for (int t = 0; t < kStampers; ++t) {
        threads.emplace_back([&, t] {
            SetCurrentCore(static_cast<std::uint32_t>(t));
            ready.fetch_add(1, std::memory_order_acq_rel);
            while (ready.load(std::memory_order_acquire) < kStampers + 1) {
                std::this_thread::yield();
            }
            // Two cores, one page, rising LSNs from disjoint ranges - the
            // shape a shared pool makes possible and a per-core pool did not.
            for (int i = 1; i <= kRounds; ++i) {
                const std::uint64_t lsn =
                    static_cast<std::uint64_t>(t) * kRounds * 2 + static_cast<std::uint64_t>(i);
                (void)store.StampPageLsn(page, lsn);
            }
        });
    }
    threads.emplace_back([&] {
        SetCurrentCore(kStampers);
        ready.fetch_add(1, std::memory_order_acq_rel);
        while (ready.load(std::memory_order_acquire) < kStampers + 1) {
            std::this_thread::yield();
        }
        for (int pass = 0; pass < 200; ++pass) {
            if (store.Flush().ok()) flushes.fetch_add(1, std::memory_order_relaxed);
        }
    });
    for (std::thread& th : threads) th.join();
    // **After the join, so the gate assertion cannot race the stampers.**
    // The flusher's 200 passes can all complete before a stamper dirties
    // anything - which under `ctest -j4`'s contention they sometimes did -
    // and `gate.asked()` would then be false for a reason that says nothing
    // about the engine. A flake in a cell is worse than no cell, and this
    // one was the rig's.
    ASSERT_TRUE(store.Flush().ok());

    EXPECT_GT(flushes.load(), 0) << "the writeback never completed a pass";
    EXPECT_TRUE(gate.asked()) << "writeback never consulted the gate";
    EXPECT_EQ(probed.writes_past_durable(), 0u)
        << "a page reached the device while its own page_lsn was past the durable point";
}

// ---- BA-S1: each core asks its own gate -----------------------------------

// **A writeback asks the gate of the core it runs as, and only that one**
// (BA-S1). With one gate for the instance, a peer's writeback asked core
// 0's owning manager, whose not-durable arm is an inline sync of core 0's
// own state - run on the peer's thread
// (`instructions/v3.0.0/workorder-ba-parallelism.md` §1.7, defect C). The
// default stays what every core without a gate of its own asks, so a core
// whose slot is taken back asks it again.
TEST(EvictionWritebackTest, EachCoresWritebackAsksOnlyItsOwnGate) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    GateProbe core0_gate;
    GateProbe core1_gate;
    // Which gate was asked is this cell's question; whether a page went out
    // ahead of its record is the next cell's, which can name one gate.
    ProbedDevice probed(*device.value(), nullptr);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetWalGate(&core0_gate);
    ASSERT_TRUE(store.SetCoreWalGate(1, &core1_gate).ok());

    const auto dirty_page = [&store](wal::Lsn lsn) {
        auto created = store.CreateNew();
        EXPECT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        EXPECT_TRUE(store.StampPageLsn(created.value().first, lsn).ok());
        return created.value().first;
    };

    {
        const CurrentCoreGuard as_core_1(1);
        const PageId page = dirty_page(77);
        const PageId ids[] = {page};
        ASSERT_TRUE(store.FlushPages(ids).ok());
        EXPECT_EQ(core1_gate.asks(), 1) << "core 1's writeback did not ask core 1's gate";
        EXPECT_EQ(core0_gate.asks(), 0) << "core 1's writeback asked core 0's gate";
        EXPECT_TRUE(core1_gate.IsDurable(77));
    }
    {
        const CurrentCoreGuard as_core_0(0);
        const PageId page = dirty_page(88);
        const PageId ids[] = {page};
        ASSERT_TRUE(store.FlushPages(ids).ok());
        EXPECT_EQ(core0_gate.asks(), 1) << "core 0's writeback did not ask the default";
        EXPECT_EQ(core1_gate.asks(), 1) << "core 0's writeback asked core 1's gate";
    }
    // **One owner per slot.** A second gate for a live core id is refused,
    // and a clear by anyone but the owner leaves the owner's gate in place -
    // the shape of a second runtime for one core id failing and tearing
    // down beside a live one.
    GateProbe intruder;
    EXPECT_EQ(store.SetCoreWalGate(1, &intruder).code(), StatusCode::kAlreadyExists);
    store.ClearCoreWalGate(1, &intruder);
    {
        const CurrentCoreGuard as_core_1(1);
        const PageId page = dirty_page(91);
        const PageId ids[] = {page};
        ASSERT_TRUE(store.FlushPages(ids).ok());
        EXPECT_EQ(core1_gate.asks(), 2) << "a refused or foreign clear moved core 1's gate";
        EXPECT_EQ(intruder.asks(), 0);
    }
    // Taken back by its owner, core 1 asks the default again.
    store.ClearCoreWalGate(1, &core1_gate);
    {
        const CurrentCoreGuard as_core_1(1);
        const PageId page = dirty_page(99);
        const PageId ids[] = {page};
        ASSERT_TRUE(store.FlushPages(ids).ok());
        EXPECT_EQ(core0_gate.asks(), 2) << "a core with no gate of its own did not ask the default";
        EXPECT_EQ(core1_gate.asks(), 2);
    }
    // The page latch's last core id has a slot; past it there is none, and
    // a null gate is a clear, not a set.
    EXPECT_TRUE(store.SetCoreWalGate(kPageLatchMaxCoreId, &core1_gate).ok());
    store.ClearCoreWalGate(kPageLatchMaxCoreId, &core1_gate);
    EXPECT_EQ(store.SetCoreWalGate(kPageLatchMaxCoreId + 1, &core1_gate).code(),
              StatusCode::kInvalidArgument);
    EXPECT_EQ(store.SetCoreWalGate(2, nullptr).code(), StatusCode::kInvalidArgument);
}

// **The run's gate is the batch's gate** (BA-S1). `WriteBack` asks twice: once
// for the batch maximum, and once more per run whose page_lsn moved past
// the watermark after that first ask. Both must be the calling core's -
// a run gate left on the default would put core 1's late record in front
// of core 0's manager again. The first ask re-stamps the page, so the run
// gate has something to ask about.
TEST(EvictionWritebackTest, TheRunGateAsksTheCallingCoresGate) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    GateProbe core0_gate;
    GateProbe core1_gate;
    ProbedDevice probed(*device.value(), &core1_gate);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetWalGate(&core0_gate);
    ASSERT_TRUE(store.SetCoreWalGate(1, &core1_gate).ok());

    const CurrentCoreGuard as_core_1(1);
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.Release();
    ASSERT_TRUE(store.StampPageLsn(page, /*lsn=*/100).ok());
    core1_gate.on_first_ask = [&store, page] { (void)store.StampPageLsn(page, /*lsn=*/200); };

    const PageId ids[] = {page};
    ASSERT_TRUE(store.FlushPages(ids).ok());
    EXPECT_EQ(core1_gate.asks(), 2) << "the run's re-stamped page_lsn was not asked of core 1's gate";
    EXPECT_EQ(core0_gate.asks(), 0) << "a writeback as core 1 asked core 0's gate";
    EXPECT_EQ(probed.writes_past_durable(), 0u)
        << "a page reached the device while its own page_lsn was past core 1's durable point";
}

TEST(EvictionWritebackTest, ContiguousRunsCoalesceIntoOneDeviceCall) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    ProbedDevice probed(*device.value(), nullptr);
    auto opened = DevicePageStore::Open(probed, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();

    // Four consecutive ids (CreateNew hands them out in order), one run.
    std::vector<PageId> ids;
    for (int i = 0; i < 4; ++i) {
        auto created = store.CreateNew();
        ASSERT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        created.value().second.bytes()[kPageBodyOffset] = std::byte{static_cast<unsigned char>(i)};
        ids.push_back(created.value().first);
    }
    ASSERT_EQ(ids[3], ids[0] + 3) << "the run premise does not hold";

    auto written = store.WriteBack(ids);
    ASSERT_TRUE(written.ok());
    EXPECT_EQ(written.value(), 4u);
    EXPECT_EQ(probed.run_writes(), 1u) << "four contiguous pages should be one device run";
    EXPECT_EQ(probed.page_writes(), 0u);

    // Best-effort, not lossy: every page reads back through the device.
    ASSERT_TRUE(store.EvictColdFrames(8) >= 4u);
    for (int i = 0; i < 4; ++i) {
        auto back = store.GetForRead(ids[i]);
        ASSERT_TRUE(back.ok());
        EXPECT_EQ(back.value().bytes()[kPageBodyOffset], std::byte{static_cast<unsigned char>(i)});
    }
}

TEST_F(EvictionTest, MaintainFreeReserveRestoresTheWatermarkThroughDirt) {
    // A dirty burst that fills a 32-frame pool: frames the sweep alone could
    // never free. The free count is then 0, below `low` (32 / 16 = 2), so
    // the loop must sweep (queueing the dirt), drain (cleaning it) and sweep
    // again (reclaiming) until it reaches `high` (32 / 8 = 4) - §4's
    // rotation, in bounded batches.
    constexpr int kPages = 32;
    ReopenWith(kPages);
    std::vector<PageId> ids;
    for (int i = 0; i < kPages; ++i) {
        auto created = store_->CreateNew();
        ASSERT_TRUE(created.ok());
        FormatPage(created.value().second.bytes(), PageType::kHeap);
        created.value().second.bytes()[kPageBodyOffset] = std::byte{static_cast<unsigned char>(20 + i)};
        ids.push_back(created.value().first);
    }
    const std::size_t resident = store_->resident_pages();
    ASSERT_EQ(resident, static_cast<std::size_t>(kPages));
    const std::size_t reclaimed = store_->MaintainFreeReserve();
    EXPECT_GE(reclaimed, 4u);
    EXPECT_LE(store_->resident_pages(), resident - 4);
    EXPECT_EQ(store_->pool_counters().reclaimed_background, reclaimed);
    // In bounded batches, one per latch hold, never the deficit in one.
    EXPECT_GE(store_->pool_counters().batches_background, 2u);
    // The tick's walk is counted as its own, and the inline count is not
    // charged for it: the hand's laps are the two counts' sum over the slots
    // (BG-S1). Every reclaimed frame cost the hand at least the step that
    // reached it.
    EXPECT_GE(store_->pool_counters().batch_steps_background, reclaimed);
    EXPECT_LE(store_->pool_counters().batch_steps_background,
              store_->pool_counters().batches_background * DevicePageStore::kBatchStepsPerFrame *
                  store_->ReclaimBatch());
    EXPECT_EQ(store_->pool_counters().batch_steps, 0u);

    // No write was lost to the reserve: every page reads back intact.
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto back = store_->GetForRead(ids[i]);
        ASSERT_TRUE(back.ok());
        EXPECT_EQ(back.value().bytes()[kPageBodyOffset],
                  std::byte{static_cast<unsigned char>(20 + i)});
    }

    // A pool with nothing to give - every frame pinned - ends on "a whole
    // rotation freed nothing" rather than spinning. Thirty-two pins is four
    // operations' worth of `kPinCeiling`, so the ceiling is told so.
    store_->SetLatchArmed(store_->latch_armed(), /*concurrent_pinners=*/kPages / 8);
    std::vector<PageRef> held;
    for (const PageId id : ids) {
        auto ref = store_->GetForRead(id);
        ASSERT_TRUE(ref.ok());
        held.push_back(std::move(ref.value()));
    }
    EXPECT_EQ(store_->MaintainFreeReserve(), 0u);
}

// ---- EVT06: the scan ring -------------------------------------------------

TEST_F(EvictionTest, ARingBoundsAScansResidencyAndSparesTheWorkingSet) {
    // The pre-scan working set: three pages the foreground is using, their
    // usage counters raised by ordinary reads.
    std::vector<PageId> working;
    for (int i = 0; i < 3; ++i) {
        working.push_back(MakeCleanResidentPage(std::byte{static_cast<unsigned char>(i)}));
        for (int touch = 0; touch < 3; ++touch) {
            ASSERT_TRUE(store_->GetForRead(working.back()).ok());
        }
    }

    // Twelve scan pages, written out and reclaimed so the scan must fault
    // every one of them back in.
    std::vector<PageId> scanned;
    for (int i = 0; i < 12; ++i) {
        scanned.push_back(MakeCleanResidentPage(std::byte{static_cast<unsigned char>(50 + i)}));
    }
    while (store_->EvictColdFrames(16) > 0) {
    }
    for (const PageId id : working) {
        // Re-raise: the reclaim laps above walked the counters down.
        for (int touch = 0; touch < 3; ++touch) ASSERT_TRUE(store_->GetForRead(id).ok());
    }
    const std::size_t resident_before = store_->resident_pages();

    // The scan, through a four-slot ring: every page's bytes are right,
    // and residency grows by at most the ring's size - the whole point.
    auto ring = store_->OpenScanRing(/*frames=*/4);
    for (std::size_t i = 0; i < scanned.size(); ++i) {
        auto bytes = ring->Fetch(scanned[i]);
        ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        EXPECT_EQ(bytes.value()[kPageBodyOffset],
                  std::byte{static_cast<unsigned char>(50 + i)});
    }
    EXPECT_LE(store_->resident_pages(), resident_before + 4)
        << "the scan flooded the pool instead of reusing its ring";

    // The working set is untouched: still resident, and still *hot* - a
    // sweep that reclaims the ring leftovers spares it, which is only true
    // if the scan never walked its usage down or dropped its frames.
    ASSERT_GT(store_->EvictColdFrames(16), 0u);
    for (const PageId id : working) {
        auto back = store_->GetForRead(id);
        ASSERT_TRUE(back.ok());
    }
    EXPECT_GE(store_->resident_pages(), working.size());
}

TEST_F(EvictionTest, RingFetchesNeverBumpUsage) {
    const PageId id = MakeCleanResidentPage(std::byte{9});
    ASSERT_GT(store_->EvictColdFrames(8), 0u);  // start absent

    // One fault and four in-place hits: this is the *hit* arm's no-bump,
    // where the rotation cell below is the fault arm's.
    device_->ClearTrace();
    auto ring = store_->OpenScanRing(/*frames=*/2);
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(ring->Fetch(id).ok());
    }
    // **In place when resident** (§5), read off the device rather than
    // inferred: five fetches of one page are one device read, so four of
    // them used the frame the first one made rather than rotating a slot
    // and faulting again.
    int reads = 0;
    for (const MemoryPageDevice::TraceEntry& entry : device_->trace()) {
        if (entry.kind == MemoryPageDevice::OpKind::kRead && entry.first_page_id == id) ++reads;
    }
    EXPECT_EQ(reads, 1) << "the ring re-read a page it already held";

    // **The reader is the ring's own destructor, not a sweep** (AM-R8, and
    // this cell was rewritten twice on the way here). It first ended the
    // scan and counted what `EvictColdFrames` reclaimed - but that sweep
    // makes `size x (kClockUsageCap + 1)` steps in one call, so it
    // reclaimed the frame whether or not a fetch had bumped it. It then
    // asserted the sweep reclaimed *nothing*, which was the slot-pin model
    // stated as a property rather than the property itself. What reads the
    // counter directly is `ReleaseScanSlot`: at usage 0 the slot is
    // dropped, and at anything above it the frame is abandoned to ordinary
    // pool life and is still here.
    ring.reset();
    EXPECT_FALSE(store_->latch_word_for_test(id).ok())
        << "a scan's touches registered as heat: the slot was abandoned rather than dropped";
}

TEST_F(EvictionTest, RotationSparesAPinnedPageAndDropsAColdOne) {
    std::vector<PageId> ids;
    for (int i = 0; i < 4; ++i) {
        ids.push_back(MakeCleanResidentPage(std::byte{static_cast<unsigned char>(30 + i)}));
    }
    while (store_->EvictColdFrames(16) > 0) {
    }
    ASSERT_EQ(store_->resident_pages(), 0u);

    auto ring = store_->OpenScanRing(/*frames=*/2);
    ASSERT_TRUE(ring->Fetch(ids[0]).ok());
    ASSERT_TRUE(ring->Fetch(ids[1]).ok());

    // The foreground pins the first ring page mid-scan.
    auto pinned = store_->PinnedGet(ids[0]);
    ASSERT_TRUE(pinned.ok());

    // Rotation reaches both slots: ids[0]'s is skipped (pinned - abandoned
    // to the table), ids[1]'s is dropped.
    ASSERT_TRUE(ring->Fetch(ids[2]).ok());
    ASSERT_TRUE(ring->Fetch(ids[3]).ok());

    EXPECT_EQ(pinned.value().bytes()[kPageBodyOffset], std::byte{30})
        << "the pinned page's bytes moved under the pin";
    // ids[0] survived with the pin; ids[1] was rotated out; the ring holds
    // ids[2] and ids[3]: three resident of the four.
    EXPECT_EQ(store_->resident_pages(), 3u);
    // **Two pinned, not three** (AM-R8): the foreground's handle on ids[0]
    // and the ring's own hold on ids[3], the page its last `Fetch`
    // returned. The ring shows in the gauge - which is what keeps a scan's
    // span from being freed under its reader once a second core can evict -
    // and it shows once, because the pin travels with the fetch: ids[2]'s
    // went when ids[3] was fetched.
    EXPECT_EQ(store_->pinned_frames(), 2u);
    EXPECT_EQ(store_->live_pins(), 2u);
    // And the ring's share comes back when the ring does, which is the
    // other half of that statement: nothing leaks.
    ring.reset();
    EXPECT_EQ(store_->pinned_frames(), 1u) << "the scan ended and its pin went with it";
}

TEST_F(EvictionTest, AnInPlaceHitCostsTheRingNoSlot) {
    // **A slot rotates only on a fault** (AM-R8), which is what makes the
    // residency bound exact rather than "the ring's size, give or take what
    // it spent on pages it did not fault".
    //
    // **This needed a rig, and finding that out is the point.** The obvious
    // mutation - rotate on every fetch - *passes* every other ring cell,
    // because the page being fetched is pinned by the time the rotation
    // runs, so `ReleaseScanSlot` refuses it and the slot is simply
    // re-recorded. The difference only shows when the hit is a page the
    // ring does **not** hold: a foreground frame. Then always-rotating
    // spends a slot on it and drops one of the ring's own pages a rotation
    // early, which is a frame of residency this cell can count.
    std::vector<PageId> ids;
    for (int i = 0; i < 3; ++i) {
        ids.push_back(MakeCleanResidentPage(std::byte{static_cast<unsigned char>(60 + i)}));
    }
    while (store_->EvictColdFrames(16) > 0) {
    }
    ASSERT_EQ(store_->resident_pages(), 0u);

    auto ring = store_->OpenScanRing(/*frames=*/2);
    ASSERT_TRUE(ring->Fetch(ids[0]).ok());
    ASSERT_TRUE(ring->Fetch(ids[1]).ok());
    // The foreground makes a third page resident and warm - not the ring's,
    // and not something `ReleaseScanSlot` would drop even if the ring
    // claimed it.
    ASSERT_TRUE(store_->GetForRead(ids[2]).ok());
    ASSERT_EQ(store_->resident_pages(), 3u);

    // A hit on that page: no fault, so no rotation, so ids[0] keeps its
    // slot and its frame.
    ASSERT_TRUE(ring->Fetch(ids[2]).ok());
    EXPECT_EQ(store_->resident_pages(), 3u)
        << "an in-place hit spent a ring slot and dropped a page the ring still held";
    EXPECT_TRUE(store_->latch_word_for_test(ids[0]).ok())
        << "the ring rotated on a hit and dropped its oldest slot a fetch early";
}

TEST_F(EvictionTest, TheRingNeverDropsADirtyFrameOrAResidentClassPage) {
    // Staged first, because MakeCleanResidentPage syncs the whole store
    // and would clean the page this test needs dirty.
    const PageId other = MakeCleanResidentPage(std::byte{78});
    while (store_->EvictColdFrames(8) > 0) {
    }

    // A page the foreground dirtied is not the ring's to discard, however
    // cold: the write must reach the device first (§5's dirty rule).
    auto created = store_->CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId dirty = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.bytes()[kPageBodyOffset] = std::byte{77};

    auto ring = store_->OpenScanRing(/*frames=*/1);
    ASSERT_TRUE(ring->Fetch(dirty).ok());  // in place: already resident
    ASSERT_TRUE(ring->Fetch(other).ok());  // faults into the one slot
    ASSERT_TRUE(ring->Fetch(dirty).ok());  // in place again; slot keeps `other`

    ring.reset();  // scan over: drops `other`, must not drop `dirty`
    const std::vector<PageId> dirty_ids = store_->DirtyPageIds();
    EXPECT_NE(std::find(dirty_ids.begin(), dirty_ids.end(), dirty), dirty_ids.end())
        << "the dirty page lost its frame to the ring";
    ASSERT_TRUE(store_->Sync().ok());
    auto back = store_->GetForRead(dirty);
    ASSERT_TRUE(back.ok());
    EXPECT_EQ(back.value().bytes()[kPageBodyOffset], std::byte{77});
}

// ---- AM-S2 R3: armed and unarmed must agree about a fault --------------
//
// **The claim is an equivalence, so the cell runs the same traffic twice.**
// The armed miss path used to publish the frame and then *round the loop*,
// taking the hit path on the second pass - and the hit path's raw fetch
// bumps the CLOCK usage counter, so one armed fault applied the bump twice
// and left a freshly faulted frame at usage 2 where the unarmed path leaves
// it at 1. Nothing could see it: usage has no accessor, and a sweep with one
// frame walks any counter to zero inside a single call.
//
// What makes it visible is a **second** frame and a budget of one. The sweep
// decrements in id order and reclaims the first frame it finds at zero, so
// with the faulted page warmer than its neighbour the neighbour falls first.
// The victim's identity is therefore a reading of the counter, and the
// device's read count is how the victim is identified without a residency
// accessor this class does not have.
PageId SweepVictimAfterAFault(bool armed) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/8, /*initial_pages=*/0);
    EXPECT_TRUE(device.ok());
    if (!device.ok()) return kInvalidPageId;
    // **The first page is created, synced and left behind by a store that
    // is then closed**, so the store the cell measures holds no frame for it
    // and its first read is a genuine fault. `EvictClean` dropped the frame
    // in place until BF-R5 deleted it; a store opened over the same device
    // is the same state with no eviction path a test alone would use.
    PageId first = kInvalidPageId;
    {
        auto opened = DevicePageStore::Open(*device.value(), ::kds::storage::FrameCapacity{4096},
                                            /*first_new_page_id=*/16);
        EXPECT_TRUE(opened.ok());
        if (!opened.ok()) return kInvalidPageId;
        auto made = opened.value()->CreateNew();
        EXPECT_TRUE(made.ok()) << made.status().message();
        if (!made.ok()) return kInvalidPageId;
        first = made.value().first;
        FormatPage(made.value().second.bytes(), PageType::kHeap);
        made.value().second.Release();
        EXPECT_TRUE(opened.value()->Sync().ok());
    }
    auto store = DevicePageStore::Open(*device.value(), ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    EXPECT_TRUE(store.ok());
    if (!store.ok()) return kInvalidPageId;
    // The one difference between the two runs - **asserted, not assumed**.
    // `SetLatchArmed` is `armed || latch_forced_`, so under the census
    // override the unarmed arm comes back armed and the cell compares a
    // configuration against itself. Measured rather than reasoned: with R3
    // reverted this cell fails by default and **passes** under
    // `KDS_TEST_PAGE_LATCH=1`. The TEST body skips there; this is the
    // backstop for any other route to a forced store.
    store.value()->SetLatchArmed(armed, /*concurrent_pinners=*/4);
    EXPECT_EQ(store.value()->latch_armed(), armed)
        << "the two arms of this equivalence must actually differ";
    if (store.value()->latch_armed() != armed) return kInvalidPageId;

    PageId ids[2] = {first, kInvalidPageId};
    {
        auto made = store.value()->CreateNew();
        EXPECT_TRUE(made.ok()) << made.status().message();
        if (!made.ok()) return kInvalidPageId;
        ids[1] = made.value().first;
        FormatPage(made.value().second.bytes(), PageType::kHeap);
    }
    // Clean, or the sweep would only queue it (EV02).
    EXPECT_TRUE(store.value()->Sync().ok());
    EXPECT_LT(ids[0], ids[1]) << "the sweep walks in id order; the cell reads that order";

    // Fault the first page in. `GetForRead` and not `Get`: a write fault
    // marks the frame dirty, and a dirty frame is queued rather than
    // reclaimed, which would make every run agree for the wrong reason.
    {
        auto faulted = store.value()->GetForRead(ids[0]);
        EXPECT_TRUE(faulted.ok()) << faulted.status().message();
        if (!faulted.ok()) return kInvalidPageId;
    }

    // One victim, so which one it is says what the counters were.
    EXPECT_EQ(store.value()->EvictColdFrames(1), 1u)
        << "the sweep reclaimed nothing, so the victim below is not a reading";

    // Whoever needs a device read is the one that went.
    device.value()->ResetStats();
    auto probe = store.value()->GetForRead(ids[0]);
    EXPECT_TRUE(probe.ok()) << probe.status().message();
    return device.value()->stats().reads != 0 ? ids[0] : ids[1];
}

// **The in-insert sweep, which the gate did not reach at all** (AM-S2). The
// review that moved MG06's sweep inside `InsertFrame`'s latch hold
// instrumented it and counted **0 executions** in both `ctest` runs, plain
// and `KDS_TEST_PAGE_LATCH=1`: the sweep is on the *miss* path after the
// insert, and no cell in the tree faults more distinct pages than a budget.
// So "the sweep runs under the hold and does not self-deadlock" was a claim
// with no coverage in either configuration the gate runs.
//
// This is that rig, and it is small: a budget, and more distinct pages
// faulted than the budget holds. **A deadlock here hangs rather than fails**,
// which is the honest failure for "the sweep took a latch its caller already
// held" - a timeout would only convert a hang into a flake.
TEST(EvictionInsertSweepTest, AFaultPastTheBudgetSweepsUnderTheInsertsOwnHold) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok()) << device.status().message();
    auto store = DevicePageStore::Open(*device.value(), ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(store.ok()) << store.status().message();
    // Armed, because an unarmed store's `LatchGuard` is a null test and the
    // question this cell asks - does the sweep deadlock against the hold the
    // insert already has - does not exist there.
    // Twelve pages, written and flushed by a roomy store, then a fresh one
    // with a capacity of four - so each `GetForRead` below is a genuine miss
    // and reaches the block under test.
    std::vector<PageId> ids;
    for (int i = 0; i < 12; ++i) {
        auto made = store.value()->CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        FormatPage(made.value().second.bytes(), PageType::kHeap);
        ids.push_back(made.value().first);
    }
    ASSERT_TRUE(store.value()->Sync().ok());
    store.value().reset();
    constexpr std::size_t kBudget = 4;
    store = DevicePageStore::Open(*device.value(), FrameCapacity{kBudget}, /*first_new_page_id=*/16);
    ASSERT_TRUE(store.ok()) << store.status().message();
    store.value()->SetLatchArmed(true, /*concurrent_pinners=*/4);
    ASSERT_TRUE(store.value()->latch_armed());

    // `GetForRead` and not `Get`: a write fault leaves every frame dirty,
    // and a dirty frame is queued rather than reclaimed, so the sweep would
    // run and take nothing - which would pass this cell for the wrong
    // reason. The handle is dropped each round so nothing stays pinned.
    for (const PageId id : ids) {
        auto ref = store.value()->GetForRead(id);
        ASSERT_TRUE(ref.ok()) << ref.status().message();
        ASSERT_EQ(ref.value().page_id(), id);
    }

    // The sweep ran and took something: twelve distinct pages were faulted
    // against a budget of four, so a pool that never reclaimed would hold
    // all twelve. The bound is loose because the free map's own pages are
    // resident by class (EV3) and are never victims - what is asserted is
    // that reclamation happened, not how much.
    EXPECT_LT(store.value()->resident_pages(), ids.size())
        << "nothing was reclaimed, so the block under test did not run";
}

TEST(EvictionArmedEquivalenceTest, AFaultLeavesAFrameEquallyWarmArmedAndUnarmed) {
    // The census override arms every store at `Open()` and `SetLatchArmed`
    // cannot undo it, so the unarmed half of this equivalence does not exist
    // there - the same reason `PageLatchStoreTest.AnUnarmedStoreNeverTouches
    // TheWord` and `ExpeditorTest.AtOneCoreThePageLatchIsNeverArmed` skip.
    // Skipped rather than faked, and it matters here more than for those
    // two: without this guard the cell is **green with the R3 bug present**
    // under exactly the armed run this stage is verified with.
    if (std::getenv("KDS_TEST_PAGE_LATCH") != nullptr) {
        GTEST_SKIP() << "the census override arms every store; this cell needs an unarmed one";
    }
    const PageId unarmed = SweepVictimAfterAFault(/*armed=*/false);
    const PageId armed = SweepVictimAfterAFault(/*armed=*/true);
    ASSERT_NE(unarmed, kInvalidPageId);
    ASSERT_NE(armed, kInvalidPageId);
    EXPECT_EQ(armed, unarmed)
        << "the armed fault left its frame warmer than the unarmed one, so the two "
           "configurations disagree about how many sweep rotations a page survives "
           "its own fault";
}


// ---- AT-S8 step 1b: writeback against a writer on another core ----------
//
// The frame is marked dirty when a writer fetches it, before the writer
// mutates it, and until step 1b a writeback copied the bytes under the
// structure latch alone and then cleared the mark and the recLSN whatever
// had happened meanwhile. Two interleavings, each forced rather than hoped
// for, and each the one a mutation of the fix fails.

// A device that holds one page's write until released - the window between
// a writeback's copy and its clean, made as wide as a cell needs.
class HeldWriteDevice final : public PageDevice {
public:
    explicit HeldWriteDevice(PageDevice& inner) : inner_(inner) {}

    void HoldWritesOf(PageId id) { held_.store(id, std::memory_order_release); }
    void Release() { released_.store(true, std::memory_order_release); }
    bool writing() const { return writing_.load(std::memory_order_acquire); }

    std::uint32_t page_capacity() const noexcept override { return inner_.page_capacity(); }
    Status ReadPage(PageId id, std::span<std::byte, kPageSize> out) override {
        return inner_.ReadPage(id, out);
    }
    Status WritePage(PageId id, std::span<const std::byte, kPageSize> in) override {
        if (id == held_.load(std::memory_order_acquire)) {
            writing_.store(true, std::memory_order_release);
            while (!released_.load(std::memory_order_acquire)) std::this_thread::yield();
        }
        return inner_.WritePage(id, in);
    }
    Status WritePageRun(PageId first, std::uint32_t nr, std::span<const std::byte> in) override {
        for (std::uint32_t k = 0; k < nr; ++k) {
            if (Status s = WritePage(first + k, std::span<const std::byte, kPageSize>(
                                                    in.data() + k * kPageSize, kPageSize));
                !s.ok()) {
                return s;
            }
        }
        return Status::OK();
    }
    Status EnsureCapacity(std::uint32_t nr_pages) override {
        return inner_.EnsureCapacity(nr_pages);
    }
    Status Sync() override { return inner_.Sync(); }

private:
    PageDevice& inner_;
    std::atomic<PageId> held_{kInvalidPageId};
    std::atomic<bool> released_{false};
    std::atomic<bool> writing_{false};
};

constexpr auto kWriterWindow = std::chrono::milliseconds(50);

TEST(WritebackUnderAWriterTest, AFlushWaitsOutAnotherCoresWriteAndCarriesAllOfIt) {
    // Core 1 holds the page for write and has changed its first body byte
    // and not yet its last; core 0 flushes. The flush must not copy until
    // the write is whole. **Mutation**: the copy without the page latch
    // writes the half-changed image and cleans the frame, so the device
    // holds the first byte alone.
    auto device = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    auto opened = DevicePageStore::Open(*device.value(), ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    DevicePageStore& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/2);
    SetCurrentCore(0);
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.Release();
    ASSERT_TRUE(store.Flush().ok());

    constexpr std::size_t kLast = kPageSize - 1;
    std::atomic<bool> holding{false};
    std::atomic<bool> finish{false};
    std::thread writer([&] {
        SetCurrentCore(1);
        auto ref = store.Get(page);
        ASSERT_TRUE(ref.ok());
        ref.value().bytes()[kPageBodyOffset] = std::byte{0xAA};
        holding.store(true, std::memory_order_release);
        while (!finish.load(std::memory_order_acquire)) std::this_thread::yield();
        ref.value().bytes()[kLast] = std::byte{0xAA};
    });
    while (!holding.load(std::memory_order_acquire)) std::this_thread::yield();

    std::atomic<bool> flushed{false};
    std::thread flusher([&] {
        SetCurrentCore(0);
        EXPECT_TRUE(store.Flush().ok());
        flushed.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(kWriterWindow);
    EXPECT_FALSE(flushed.load(std::memory_order_acquire))
        << "the flush finished while another core held the page for write";
    finish.store(true, std::memory_order_release);
    writer.join();
    flusher.join();

    std::array<std::byte, kPageSize> on_device{};
    ASSERT_TRUE(device.value()->ReadPage(page, on_device).ok());
    EXPECT_EQ(on_device[kPageBodyOffset], std::byte{0xAA});
    EXPECT_EQ(on_device[kLast], std::byte{0xAA})
        << "the device holds half of the write, and the frame was cleaned";
}

TEST(WritebackUnderAWriterTest, AWriteFetchedAfterTheCopyKeepsTheFrameDirty) {
    // Core 0's flush has copied the page and is inside the device write;
    // core 1 fetches the page for write, changes it and lets it go. The
    // clean that follows must leave the frame dirty - its last write is not
    // what went out. **Mutation**: the clean without the generation check
    // drops the mark, and the change reaches no device until something
    // dirties the page again.
    auto device = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    HeldWriteDevice held(*device.value());
    auto opened = DevicePageStore::Open(held, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    DevicePageStore& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/2);
    SetCurrentCore(0);
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.Release();

    held.HoldWritesOf(page);
    std::thread flusher([&] {
        SetCurrentCore(0);
        EXPECT_TRUE(store.Flush().ok());
    });
    while (!held.writing()) std::this_thread::yield();

    std::thread writer([&] {
        SetCurrentCore(1);
        auto ref = store.Get(page);
        ASSERT_TRUE(ref.ok());
        ref.value().bytes()[kPageBodyOffset] = std::byte{0xBB};
    });
    writer.join();
    held.Release();
    flusher.join();

    const std::vector<PageId> dirty = store.DirtyPageIds();
    EXPECT_NE(std::find(dirty.begin(), dirty.end(), page), dirty.end())
        << "the flush cleaned a frame written after its copy";
    ASSERT_TRUE(store.Flush().ok());
    std::array<std::byte, kPageSize> on_device{};
    ASSERT_TRUE(device.value()->ReadPage(page, on_device).ok());
    EXPECT_EQ(on_device[kPageBodyOffset], std::byte{0xBB}) << "the later write never went out";
}

TEST(WritebackUnderAWriterTest, AWriteFetchedBeforeTheCopyAndLatchedAfterItKeepsTheFrameDirty) {
    // The fetch marks the frame before the page latch is taken. Core 1
    // fetches for write and is kept from its exclusive hold by core 2's
    // share; core 0's flush copies in that gap - the old bytes, under the
    // generation core 1's fetch already moved - and is held in the device
    // write while core 1 takes the page, writes it, and lets it go without
    // any further mark (an unlogged write, page 0's shape). **Mutation**:
    // without the mark at the exclusive release the clean drops the frame's
    // mark and the write reaches no device.
    auto device = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    HeldWriteDevice held(*device.value());
    auto opened = DevicePageStore::Open(held, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(opened.ok());
    DevicePageStore& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/3);
    SetCurrentCore(0);
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.Release();
    ASSERT_TRUE(store.Flush().ok());
    ASSERT_TRUE(store.DirtyPageIds().empty());

    ASSERT_TRUE(store.LatchFrameForTest(page, PinMode::kShared, /*core=*/2).ok());
    std::thread writer([&] {
        SetCurrentCore(1);
        auto ref = store.Get(page);  // marks, then waits on core 2's share
        ASSERT_TRUE(ref.ok());
        ref.value().bytes()[kPageBodyOffset] = std::byte{0xCC};
    });
    while (store.DirtyPageIds().empty()) std::this_thread::yield();

    held.HoldWritesOf(page);
    std::thread flusher([&] {
        SetCurrentCore(0);
        EXPECT_TRUE(store.Flush().ok());
    });
    while (!held.writing()) std::this_thread::yield();
    ASSERT_TRUE(store.UnlatchFrameForTest(page, /*core=*/2).ok());
    writer.join();
    held.Release();
    flusher.join();

    const std::vector<PageId> dirty = store.DirtyPageIds();
    EXPECT_NE(std::find(dirty.begin(), dirty.end(), page), dirty.end())
        << "the flush cleaned a frame whose write was latched after its copy";
    ASSERT_TRUE(store.Flush().ok());
    std::array<std::byte, kPageSize> on_device{};
    ASSERT_TRUE(device.value()->ReadPage(page, on_device).ok());
    EXPECT_EQ(on_device[kPageBodyOffset], std::byte{0xCC}) << "the write never went out";
}
// ---- AT-S10e: two writebacks of one page land in copy order --------------
//
// A device that holds the first write of one page until released: the
// writeback that made it has copied its image and not yet put it on disk,
// which is the whole window.
class HoldingDevice final : public PageDevice {
public:
    HoldingDevice(PageDevice& inner, PageId held) : inner_(inner), held_page_(held) {}

    std::uint32_t page_capacity() const noexcept override { return inner_.page_capacity(); }
    Status ReadPage(PageId id, std::span<std::byte, kPageSize> out) override {
        return inner_.ReadPage(id, out);
    }
    Status WritePage(PageId id, std::span<const std::byte, kPageSize> in) override {
        if (id == held_page_) {
            writes_.fetch_add(1, std::memory_order_acq_rel);
            if (!used_.exchange(true)) {
                holding_.store(true, std::memory_order_release);
                while (!released_.load(std::memory_order_acquire)) std::this_thread::yield();
            }
        }
        return inner_.WritePage(id, in);
    }
    Status WritePageRun(PageId first, std::uint32_t nr, std::span<const std::byte> in) override {
        for (std::uint32_t k = 0; k < nr; ++k) {
            if (Status s = WritePage(first + k, std::span<const std::byte, kPageSize>(
                                                    in.data() + k * kPageSize, kPageSize));
                !s.ok()) {
                return s;
            }
        }
        return Status::OK();
    }
    Status EnsureCapacity(std::uint32_t nr_pages) override {
        return inner_.EnsureCapacity(nr_pages);
    }
    Status Sync() override { return inner_.Sync(); }

    bool holding() const noexcept { return holding_.load(std::memory_order_acquire); }
    // Writes of the held page begun, the held one included.
    int writes() const noexcept { return writes_.load(std::memory_order_acquire); }
    void Release() noexcept { released_.store(true, std::memory_order_release); }

private:
    PageDevice& inner_;
    PageId held_page_;
    std::atomic<bool> used_{false};
    std::atomic<int> writes_{0};
    std::atomic<bool> holding_{false};
    std::atomic<bool> released_{false};
};

// Two flushes of one page, on two cores, with a write between their copies.
// The first copies the older image and is held before its device write;
// the page is written again; the second flushes. **The older image must not
// land last**: before AT-S10e the second copied the newer image, wrote it
// and cleaned the frame, the first then wrote the older one over it, and a
// frame that read clean sat above a disk one write behind - a committed
// update lost with no crash to replay it. The claim makes the second wait
// for the first's clean and then carry the newer image itself.
//
// **The mutation**: skip `AwaitWritebackClaim` and treat a claimed frame as
// not ours, and the device holds the older byte.
TEST(EvictionWritebackTest, TheOlderOfTwoWritebacksOfOnePageNeverLandsLast) {
    auto device = MemoryPageDevice::Create(/*extent_pages=*/64, /*initial_pages=*/0);
    ASSERT_TRUE(device.ok());
    constexpr PageId kFirst = 16;
    HoldingDevice holding(*device.value(), kFirst);
    auto opened = DevicePageStore::Open(holding, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/kFirst);
    ASSERT_TRUE(opened.ok());
    auto& store = *opened.value();
    store.SetLatchArmed(true, /*concurrent_pinners=*/8);

    constexpr std::size_t kMark = kPageSize - 1;  // a body byte no header owns
    auto created = store.CreateNew();
    ASSERT_TRUE(created.ok());
    const PageId page = created.value().first;
    ASSERT_EQ(page, kFirst);
    FormatPage(created.value().second.bytes(), PageType::kHeap);
    created.value().second.bytes()[kMark] = std::byte{1};
    created.value().second.Release();

    // The first flush: copies the image holding 1 and stops at the device.
    std::thread older([&] {
        SetCurrentCore(1);
        EXPECT_TRUE(store.Flush().ok());
    });
    while (!holding.holding()) std::this_thread::yield();

    // The page written again, to 2, while that image is in flight.
    SetCurrentCore(0);
    {
        auto again = store.Get(page);
        ASSERT_TRUE(again.ok());
        again.value().bytes()[kMark] = std::byte{2};
    }

    // The second flush. Fixed, it waits for the first's claim and writes
    // nothing yet; broken, it begins its own write of the page. The first is
    // released on that second write - so a broken engine is caught however
    // slow the host - or at the deadline, which a fixed one always reaches.
    std::thread newer([&] {
        SetCurrentCore(2);
        EXPECT_TRUE(store.Flush().ok());
    });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    while (holding.writes() < 2 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::yield();
    }
    holding.Release();
    older.join();
    newer.join();

    std::array<std::byte, kPageSize> on_disk{};
    ASSERT_TRUE(device.value()->ReadPage(page, on_disk).ok());
    EXPECT_EQ(on_disk[kMark], std::byte{2})
        << "the older image landed last: the disk is one write behind a frame that reads clean";
}

// ---- BE-R1: the slot array -------------------------------------------------
//
// One chunk of slots is the budget in every cell below, so "the array did not
// grow" is a count of chunks and the mutations BE-S2 names are each killed by
// one cell: a hand reset per sweep by the rotation, an eraser that forgets the
// free list by the scan's slot count, a chunk that moves its bytes by the
// span's address.
class SlotArrayTest : public ::testing::Test {
protected:
    static constexpr std::size_t kBudget = DevicePageStore::kFrameChunk;
    // Each cell's capacity is what it is about, so the debug floor's lowering
    // would change the question rather than add pressure to it.
    const WithoutFrameBudgetOverride exact_capacities_;

    // `pages` formatted pages on the device, then a fresh store over it with
    // nothing resident but the maps' own reads.
    // `pages` written by a roomy store, then a fresh store of `capacity`
    // frames over them (BE-R3: the capacity is fixed at `Open`).
    void Build(std::size_t pages, std::size_t capacity) {
        auto device = MemoryPageDevice::Create(/*extent_pages=*/256, /*initial_pages=*/0);
        ASSERT_TRUE(device.ok()) << device.status().message();
        device_ = std::move(device.value());
        {
            auto store = DevicePageStore::Open(*device_, ::kds::storage::FrameCapacity{pages + kBudget}, /*first_new_page_id=*/16);
            ASSERT_TRUE(store.ok()) << store.status().message();
            for (std::size_t i = 0; i < pages; ++i) {
                auto made = store.value()->CreateNew();
                ASSERT_TRUE(made.ok()) << made.status().message();
                FormatPage(made.value().second.bytes(), PageType::kHeap);
                made.value().second.bytes()[kPageBodyOffset] = static_cast<std::byte>(i);
                ids_.push_back(made.value().first);
            }
            ASSERT_TRUE(store.value()->Sync().ok());
        }
        auto store = DevicePageStore::Open(*device_, FrameCapacity{capacity}, /*first_new_page_id=*/16);
        ASSERT_TRUE(store.ok()) << store.status().message();
        store_ = std::move(store.value());
    }

    void Read(std::size_t first, std::size_t last) {
        for (std::size_t i = first; i < last; ++i) {
            auto ref = store_->GetForRead(ids_[i]);
            ASSERT_TRUE(ref.ok()) << ref.status().message();
            ASSERT_EQ(ref.value().bytes()[kPageBodyOffset], static_cast<std::byte>(i));
        }
    }

    bool Resident(PageId id) const { return store_->latch_word_for_test(id).ok(); }

    void ExpectEverySlotAccountedFor() {
        const DevicePageStore::FrameSlots slots = store_->frame_slots();
        EXPECT_EQ(slots.slots, slots.free + store_->resident_pages())
            << "a slot is neither free nor resident";
    }

    std::unique_ptr<MemoryPageDevice> device_;
    std::unique_ptr<DevicePageStore> store_;
    std::vector<PageId> ids_;
};

TEST_F(SlotArrayTest, AFullRotationReclaimsWithoutAllocatingAndTheHandKeepsItsPlace) {
    Build(2 * kBudget, kBudget);
    Read(0, kBudget);
    Read(kBudget, 2 * kBudget);

    EXPECT_EQ(store_->frame_slots().slots, kBudget) << "a reclaim allocated a chunk instead";
    // The second half is resident whole: the hand went round the first
    // half once and took it page by page. A hand that restarted every sweep
    // would take each new page back on its next visit to the low slots, and
    // the second half would not survive its own scan.
    std::size_t second_half_resident = 0;
    for (std::size_t i = kBudget; i < 2 * kBudget; ++i) second_half_resident += Resident(ids_[i]);
    EXPECT_EQ(second_half_resident, kBudget);
    ExpectEverySlotAccountedFor();
}

TEST_F(SlotArrayTest, AScanFourTimesTheBudgetStaysInTheBudgetsSlots) {
    // The memory a scan holds is the slots that exist - 8 KiB each, plus a
    // 48-byte frame - so the slot count is the RSS bound, asserted exactly
    // rather than sampled from the process.
    Build(4 * kBudget, kBudget);
    Read(0, 4 * kBudget);
    EXPECT_EQ(store_->frame_slots().slots, kBudget);
    EXPECT_LE(store_->resident_pages(), kBudget);
    ExpectEverySlotAccountedFor();
}

TEST_F(SlotArrayTest, ASpanSurvivesTheArraysGrowth) {
    Build(kBudget + 8, 2 * kBudget);  // room to grow past the first chunk
    auto held = store_->GetForRead(ids_[0]);
    ASSERT_TRUE(held.ok()) << held.status().message();
    const std::byte* before = held.value().bytes().data();
    // Past the first chunk: the array grows while the handle lives.
    Read(1, kBudget + 8);
    ASSERT_GT(store_->frame_slots().slots, kBudget);

    // The handle's own pointer is what it stored, so the test is a fresh
    // lookup landing on the same address, and the bytes there unchanged.
    EXPECT_EQ(held.value().bytes()[kPageBodyOffset], std::byte{0});
    auto again = store_->GetForRead(ids_[0]);
    ASSERT_TRUE(again.ok()) << again.status().message();
    EXPECT_EQ(again.value().bytes().data(), before) << "a chunk moved its bytes";
}

TEST_F(SlotArrayTest, ARingsReleasedSlotsReturnToTheFreeList) {
    Build(12, kBudget);
    {
        auto ring = store_->OpenScanRing(/*frames=*/4);
        for (const PageId id : ids_) {
            auto bytes = ring->Fetch(id);
            ASSERT_TRUE(bytes.ok()) << bytes.status().message();
        }
        // Rotation dropped all but the ring's last four.
        for (std::size_t i = 0; i + 4 < ids_.size(); ++i) EXPECT_FALSE(Resident(ids_[i]));
    }
    // The ring's destructor gave the last four back too.
    for (const PageId id : ids_) EXPECT_FALSE(Resident(id));
    ExpectEverySlotAccountedFor();
}

// ---- BE-R2: bounded batches ----------------------------------------------

TEST_F(SlotArrayTest, AFullDirtyPoolRefusesTheNextFillAfterBoundedWalks) {
    // BE-R4. Every frame dirty and the pool at its capacity: no batch can
    // reclaim, nothing on the fault path writes back, so the next creation
    // is refused `ResourceExhausted` - after `kRefuseRetries` walks, each of
    // them bounded, and with the pool never past its capacity.
    Build(0, kBudget);
    for (std::size_t i = 0; i < kBudget; ++i) {
        auto made = store_->CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        FormatPage(made.value().second.bytes(), PageType::kHeap);
    }
    auto refused = store_->CreateNew();
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(refused.status().code(), StatusCode::kResourceExhausted);
    EXPECT_NE(refused.status().message().find("buffer_pool_frames"), std::string::npos)
        << refused.status().message();
    EXPECT_EQ(store_->frame_slots().slots, kBudget) << "the pool grew past its capacity";
    EXPECT_EQ(store_->resident_pages(), kBudget);

    const auto counters = store_->pool_counters();
    EXPECT_EQ(counters.refused, 1u);
    EXPECT_EQ(counters.reclaimed_inline, 0u);
    const std::size_t bound = DevicePageStore::kBatchStepsPerFrame * store_->ReclaimBatch();
    EXPECT_LE(counters.batch_steps, counters.batches_inline * bound)
        << "a batch walked past its step bound";
    // Each of the retries' walks ends after about two laps: a lap that
    // lowered no counter ends it, and the creations entered warm, so the
    // first walk spends one lap lowering them.
    EXPECT_LE(counters.batch_steps,
              DevicePageStore::kRefuseRetries * (2 * kBudget + bound));
    ExpectEverySlotAccountedFor();
}

TEST_F(SlotArrayTest, AScanOnOneCoreLosesNoWriteFromAnother) {
    // BE-S3's two-core cell: core 1 scans a relation four times the budget,
    // so the bounded batches reclaim continuously, while core 0 writes each
    // of a few hundred other pages once. Written once, a page's frame cools
    // to usage zero under the scan's hand while still dirty - exactly the
    // frame a batch must queue and never reclaim. A batch that reclaimed it,
    // or a drain that cleaned it under a write, loses that write; every
    // page must read back with its value from a fresh store after a sync.
    constexpr std::size_t kWritten = 256;
    Build(4 * kBudget + kWritten, kBudget);
    store_->SetLatchArmed(true, /*concurrent_pinners=*/2);
    auto value_of = [](std::size_t i) { return static_cast<std::byte>((i * 7 + 0x5A) & 0xFF); };

    std::thread scanner([&] {
        const CurrentCoreGuard as_core_1(1);
        for (int pass = 0; pass < 2; ++pass) {
            for (std::size_t i = kWritten; i < ids_.size(); ++i) {
                auto ref = store_->GetForRead(ids_[i]);
                ASSERT_TRUE(ref.ok()) << ref.status().message();
            }
            // The tick's half, on the scanning thread: background batches
            // and the drain, holding no page latch.
            (void)store_->MaintainFreeReserve();
        }
    });
    {
        const CurrentCoreGuard as_core_0(0);
        for (std::size_t i = 0; i < kWritten; ++i) {
            auto ref = store_->Get(ids_[i]);
            ASSERT_TRUE(ref.ok()) << ref.status().message();
            ref.value().bytes()[kPageBodyOffset + 1] = value_of(i);
            if (i % 32 == 0) {
                ref.value().Release();
                ASSERT_TRUE(store_->DrainDirtyEvictionQueue().ok());
            }
        }
    }
    scanner.join();
    EXPECT_GT(store_->pool_counters().reclaimed_inline, 0u) << "the scan never reclaimed";
    EXPECT_GT(store_->pool_counters().dirty_queued, 0u) << "no written frame cooled to a victim";

    ASSERT_TRUE(store_->Sync().ok());
    auto reopened = DevicePageStore::Open(*device_, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(reopened.ok()) << reopened.status().message();
    std::size_t lost = 0;
    for (std::size_t i = 0; i < kWritten; ++i) {
        auto ref = reopened.value()->GetForRead(ids_[i]);
        ASSERT_TRUE(ref.ok());
        lost += ref.value().bytes()[kPageBodyOffset + 1] != value_of(i);
    }
    EXPECT_EQ(lost, 0u) << "written pages lost their write";
}

TEST_F(SlotArrayTest, AFailedFillAndAFreeEachGiveTheirSlotBack) {
    // A page allocated in the map and never written: the miss reserves a
    // slot, reads all zeros, answers `NotFound` - and the reservation's
    // guard gives the slot back.
    Build(4, kBudget);
    {
        auto made = store_->CreateNew();
        ASSERT_TRUE(made.ok()) << made.status().message();
        ids_.push_back(made.value().first);
    }
    ASSERT_TRUE(store_->PersistMaps().ok());  // the bit, not the page
    auto reopened = DevicePageStore::Open(*device_, ::kds::storage::FrameCapacity{4096}, /*first_new_page_id=*/16);
    ASSERT_TRUE(reopened.ok()) << reopened.status().message();
    store_ = std::move(reopened.value());
    auto never_written = store_->GetForRead(ids_.back());
    EXPECT_FALSE(never_written.ok());
    ExpectEverySlotAccountedFor();

    // `FreePage`'s discard goes through the erasers' one tail too (it
    // replaced `EvictClean`, BF-R5).
    Read(0, 4);
    for (std::size_t i = 0; i < 4; ++i) {
        auto freed = store_->FreePage(ids_[i]);
        ASSERT_TRUE(freed.ok()) << freed.status().message();
        EXPECT_EQ(freed.value(), PageStore::FreeOutcome::kFreed);
    }
    EXPECT_EQ(store_->resident_pages(), 0u);
    ExpectEverySlotAccountedFor();
}

TEST_F(SlotArrayTest, ACreationCountsAgainstTheBudget) {
    // Creations used to reach the table with no sweep (`sweep = false`), so a
    // bulk create grew the pool past any budget. They reserve like a miss
    // now. Dirty frames are never reclaimed, so what lets a load four times
    // the capacity through is a flush between rounds - the shape of a load
    // with the checkpointer behind it.
    Build(0, kBudget);
    for (std::size_t round = 0; round < 4; ++round) {
        for (std::size_t i = 0; i < kBudget; ++i) {
            auto made = store_->CreateNew();
            ASSERT_TRUE(made.ok()) << made.status().message();
            FormatPage(made.value().second.bytes(), PageType::kHeap);
        }
        ASSERT_TRUE(store_->Flush().ok());
    }
    EXPECT_EQ(store_->frame_slots().slots, kBudget)
        << "creations grew the array past its capacity";
    ExpectEverySlotAccountedFor();
}

}  // namespace
}  // namespace kds::storage
