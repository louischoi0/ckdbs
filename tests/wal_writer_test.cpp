#include "kds/wal/writer.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "kds/wal/memory_log_device.hpp"

// The WAL writer thread (wal/writer.hpp). What it owes, and what the rest of
// the engine leans on:
//
//   - a request returns without doing I/O (the reactor must not block)
//   - the watermark only ever moves forwards, and never past what was asked
//   - a waiter is woken, and a failed sync tells it rather than hanging it
//   - stopping is clean, from any state
//   - clearing the wake registry waits out a kick in flight - the step
//     teardown runs before it destroys a reactor
//
// The device is a MemoryLogDevice, so "sync" costs nothing - which is the
// point: these are the *protocol*'s tests, not the device's. The latency
// claim this class exists for is measured elsewhere
// (bench/results-latency-matrix.md).

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegment = 1 << 20;

// A writer with no stream above it syncs the device itself.
std::function<Status(Lsn)> DeviceSync(LogDevice* device) {
    return [device](Lsn) { return device->Sync(); };
}

std::unique_ptr<LogDevice> MakeDevice() {
    auto device = MemoryLogDevice::Create(kSegment);
    EXPECT_TRUE(device.ok());
    return std::move(device.value());
}

TEST(WalWriter, StartsAtZeroAndSyncsOnRequest) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));
    EXPECT_EQ(writer.durable_lsn(), 0u);

    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    EXPECT_GE(writer.durable_lsn(), 64u);
    EXPECT_TRUE(writer.IsDurable(64));
}

// The watermark may never name a byte the sync might not have covered: a
// request for 64 makes 64 durable, and says nothing about 128.
TEST(WalWriter, NeverPublishesPastWhatWasAskedFor) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));

    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    EXPECT_EQ(writer.durable_lsn(), 64u);
    EXPECT_FALSE(writer.IsDurable(128));
}

// A request behind the watermark is absorbed, not a rewind: the whole engine
// reads this number as "everything below here is safe".
TEST(WalWriter, TheWatermarkOnlyMovesForwards) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));

    ASSERT_TRUE(writer.EnsureDurable(4096).ok());
    const Lsn high = writer.durable_lsn();
    writer.RequestSync(8);
    ASSERT_TRUE(writer.EnsureDurable(8).ok());
    EXPECT_EQ(writer.durable_lsn(), high);
}

// An already-durable LSN costs nothing: EnsureDurable is the blocking call,
// so the case that must not block is the one that is already satisfied.
TEST(WalWriter, EnsureDurableReturnsImmediatelyWhenAlreadyPast) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));
    ASSERT_TRUE(writer.EnsureDurable(1024).ok());

    const std::uint64_t before = writer.syncs();
    ASSERT_TRUE(writer.EnsureDurable(512).ok());
    EXPECT_EQ(writer.syncs(), before) << "a satisfied wait must not ask for a sync";
}

// Several waiters, one sync: the batching the whole design is for. Every
// waiter below the watermark wakes from the same device call.
TEST(WalWriter, OneSyncSatisfiesEveryWaiterBelowIt) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));

    std::atomic<int> woken{0};
    std::vector<std::thread> waiters;
    for (int i = 1; i <= 8; ++i) {
        waiters.emplace_back([&writer, &woken, i] {
            if (writer.EnsureDurable(static_cast<Lsn>(i) * 8).ok()) ++woken;
        });
    }
    for (std::thread& t : waiters) t.join();
    EXPECT_EQ(woken.load(), 8);
    EXPECT_GE(writer.durable_lsn(), 64u);
}

// Stopping with nothing outstanding, and stopping twice, are both fine - the
// destructor calls Stop() and a server may have called it already.
TEST(WalWriter, StopIsIdempotent) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));
    writer.Stop();
    writer.Stop();
    EXPECT_EQ(writer.failures(), 0u);
}

// **The writer trusts the target it is given**, and that is a contract
// rather than an oversight: it syncs a device and has no way to know which
// bytes were written, so it publishes what was asked for. The guard is one
// layer up - `WalManager::EnsureDurable` refuses an LSN at or past the
// append point, because a page claiming an LSN the log never issued is a
// corrupt page rather than a slow one.
TEST(WalWriter, PublishesTheTargetItWasGiven) {
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));

    // Nothing was ever written here. The writer says so anyway.
    ASSERT_TRUE(writer.EnsureDurable(1 << 20).ok());
    EXPECT_EQ(writer.durable_lsn(), std::uint64_t{1} << 20);
}

// A device whose sync fails, which is the case a waiter must be *told*
// about rather than left hanging for a watermark that is not coming.
class FailingSyncDevice final : public LogDevice {
public:
    std::uint64_t segment_size() const noexcept override { return kSegment; }
    std::uint64_t first_segment() const noexcept override { return 0; }
    std::uint64_t end_segment() const noexcept override { return 1; }
    Status CreateSegment(std::uint64_t, std::span<const std::byte>) override {
        return Status::OK();
    }
    Status WriteAt(std::uint64_t, std::uint64_t, std::span<const std::byte>) override {
        return Status::OK();
    }
    Status ReadAt(std::uint64_t, std::uint64_t, std::span<std::byte>) override {
        return Status::OK();
    }
    Status Sync() override { return Status::IoError("device is on fire"); }
    Status DetachBelow(std::uint64_t) override { return Status::OK(); }
    Status ReclaimDetached() override { return Status::OK(); }
    std::uint64_t segments_removed() const noexcept override { return 0; }
};

// fsync's fail-stop on the writer thread: the failed sync is the writer's
// last. A later request is answered with the failure, and the device, though
// it would succeed now (the injection is one-shot), is not synced again - a
// retry could report success over pages the failure dropped. Through a sync
// function, as the manager gives one (the stream's gate), counted here.
TEST(WalWriter, AFailedSyncIsTheWritersLast) {
    auto created = MemoryLogDevice::Create(kSegment);
    ASSERT_TRUE(created.ok());
    MemoryLogDevice& device = *created.value();
    std::atomic<int> calls{0};
    WalWriter writer(&device, [&](Lsn) {
        calls.fetch_add(1);
        return device.Sync();
    });

    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    device.FailNextSync(Status::IoError("injected"));
    EXPECT_EQ(writer.EnsureDurable(128).code(), StatusCode::kIoError);
    const std::uint64_t syncs_at_failure = device.stats().syncs;

    EXPECT_EQ(writer.EnsureDurable(256).code(), StatusCode::kIoError);
    // A reclaim wakes the thread with that request still pending: the wake
    // must not become a sync either.
    // The answer to a wait is immediate - the failure is stored - so the
    // cell gives the reclaim pass time to run before it looks.
    writer.RequestSync(512);
    writer.RequestReclaim();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_EQ(writer.EnsureDurable(512).code(), StatusCode::kIoError);
    EXPECT_EQ(writer.durable_lsn(), 64u);
    EXPECT_EQ(device.stats().syncs, syncs_at_failure) << "the writer synced again";
    EXPECT_EQ(writer.syncs(), 1u);
    writer.Stop();
    EXPECT_EQ(calls.load(), 2) << "one sync that worked, one that failed, then none";
}

TEST(WalWriter, AFailedSyncIsReportedAndLeavesTheWatermark) {
    FailingSyncDevice device;
    WalWriter writer(&device, DeviceSync(&device));

    Status seen = writer.EnsureDurable(64);
    EXPECT_FALSE(seen.ok());
    EXPECT_EQ(seen.code(), StatusCode::kIoError);

    // The whole point: a sync that failed proves nothing about what reached
    // the platter, so the watermark must not move.
    EXPECT_EQ(writer.durable_lsn(), 0u);
    EXPECT_GE(writer.failures(), 1u);
    EXPECT_EQ(writer.syncs(), 0u);
    EXPECT_FALSE(writer.last_failure().ok());
}

// ---- The kick and teardown ------------------------------------------------
//
// The writer kicks parked committers' cores from its own thread and outlives
// every reactor, so teardown clears its registry before it destroys one
// (`WalManager::StopKicking`). This cell holds the writer *inside* a kick,
// with a registry whose `Kick` parks until the cell releases it.

using namespace std::chrono_literals;

class HeldKickRegistry final : public sched::WakeRegistry {
public:
    void Register(std::uint32_t, std::atomic<std::uint8_t>*, const sched::Waker*) override {}
    void Kick(std::uint32_t) const noexcept override {
        std::unique_lock<std::mutex> lock(mu_);
        ++entered_;
        cv_.notify_all();
        cv_.wait(lock, [&] { return released_; });
        ++kicks_;
    }
    std::uint64_t kicks() const noexcept override {
        std::lock_guard<std::mutex> lock(mu_);
        return kicks_;
    }
    // True once `n` kicks have entered, false at the timeout.
    bool WaitEntered(std::uint64_t n, std::chrono::milliseconds timeout) const {
        std::unique_lock<std::mutex> lock(mu_);
        return cv_.wait_for(lock, timeout, [&] { return entered_ >= n; });
    }
    void Release() {
        std::lock_guard<std::mutex> lock(mu_);
        released_ = true;
        cv_.notify_all();
    }

private:
    mutable std::mutex mu_;
    mutable std::condition_variable cv_;
    mutable std::uint64_t entered_ = 0;
    mutable std::uint64_t kicks_ = 0;
    bool released_ = false;
};

// Declared after the writer, so it runs first: a writer parked in a kick
// is let go before `~WalWriter` joins it, whatever assertion failed.
struct ReleaseAtExit {
    HeldKickRegistry& wakers;
    ~ReleaseAtExit() { wakers.Release(); }
};

// **The teardown guarantee.** With the writer parked inside a kick, the
// clear does not return; it returns once the kick has finished. Red if
// `SetWakeRegistry` stores without taking the round's latch.
TEST(WalWriter, ClearingTheRegistryWaitsOutAKickInFlight) {
    HeldKickRegistry wakers;
    auto device = MakeDevice();
    WalWriter writer(device.get(), DeviceSync(device.get()));
    ReleaseAtExit release_at_exit{wakers};
    writer.SetWakeRegistry(&wakers);
    writer.EnterDurableWait(1);
    writer.RequestSync(64);
    ASSERT_TRUE(wakers.WaitEntered(1, 5000ms)) << "the writer never kicked the waiting core";

    std::atomic<bool> cleared{false};
    std::thread teardown([&] {
        writer.SetWakeRegistry(nullptr);
        cleared.store(true, std::memory_order_release);
    });
    // The clear cannot return while the kick holds the round: this reads
    // false however long the wait, and the sleep only gives a wrong build
    // the time to show itself.
    std::this_thread::sleep_for(200ms);
    EXPECT_FALSE(cleared.load(std::memory_order_acquire))
        << "the clear returned while a kick through the registry was still running";
    wakers.Release();
    teardown.join();
    EXPECT_TRUE(cleared.load(std::memory_order_acquire));
    EXPECT_FALSE(writer.kicks_durable_waiters());
    EXPECT_EQ(wakers.kicks(), 1u);
    writer.LeaveDurableWait(1);
}

// ---- The sync gap (`wal_sync_gap_us`, writer.hpp) --------------------------

// A sync function that counts its calls and notes each call's target.
struct CountingSync {
    std::mutex mutex;
    std::vector<Lsn> targets;
    std::function<Status(Lsn)> Fn() {
        return [this](Lsn target) {
            std::lock_guard<std::mutex> guard(mutex);
            targets.push_back(target);
            return Status::OK();
        };
    }
    std::vector<Lsn> Targets() {
        std::lock_guard<std::mutex> guard(mutex);
        return targets;
    }
};

TEST(WalWriter, RequestsArrivingInsideTheSyncGapAreCoveredByOneSync) {
    auto device = MakeDevice();
    CountingSync counting;
    WalWriter writer(device.get(), counting.Fn());
    writer.SetSyncGapNs(300'000'000);  // 300 ms: far above a loaded host's jitter

    // The first sync has no sync before it: no gap.
    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    const auto first_done = std::chrono::steady_clock::now();

    // Two requests inside the gap: one sync, started no sooner than the gap
    // after the first ended, publishing the later request's point.
    writer.RequestSync(128);
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const bool synced_early = writer.IsDurable(128);
    writer.RequestSync(192);
    if (std::chrono::steady_clock::now() - first_done > std::chrono::milliseconds(250)) {
        GTEST_SKIP() << "the host held this thread past the gap; the cell proves nothing";
    }
    EXPECT_FALSE(synced_early) << "the sync did not wait the gap out";
    ASSERT_TRUE(writer.EnsureDurable(192).ok());
    EXPECT_GE(std::chrono::steady_clock::now() - first_done, std::chrono::milliseconds(250));
    EXPECT_EQ(counting.Targets(), (std::vector<Lsn>{64, 192}));
    EXPECT_EQ(writer.durable_lsn(), 192u) << "the snapshot rule: what was asked for, no further";
}

TEST(WalWriter, ARequestArrivingAfterTheSyncGapIsSyncedAtOnce) {
    auto device = MakeDevice();
    CountingSync counting;
    WalWriter writer(device.get(), counting.Fn());
    writer.SetSyncGapNs(200'000'000);
    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());

    std::this_thread::sleep_for(std::chrono::milliseconds(260));
    const auto asked = std::chrono::steady_clock::now();
    writer.RequestSync(128);
    ASSERT_TRUE(writer.EnsureDurable(128).ok());
    EXPECT_LT(std::chrono::steady_clock::now() - asked, std::chrono::milliseconds(150))
        << "a lone request waited a gap that had already passed";
}

TEST(WalWriter, AManualWriterTakesNoSyncGap) {
    auto device = MakeDevice();
    CountingSync counting;
    WalWriter writer(device.get(), counting.Fn(), WalWriter::Threading::kManual);
    writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
    const auto start = std::chrono::steady_clock::now();
    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    writer.RequestSync(128);
    ASSERT_TRUE(writer.EnsureDurable(128).ok());
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    EXPECT_EQ(counting.Targets(), (std::vector<Lsn>{64, 128}));
}

TEST(WalWriter, AStopEndsTheSyncGap) {
    auto device = MakeDevice();
    CountingSync counting;
    const auto start = std::chrono::steady_clock::now();
    {
        WalWriter writer(device.get(), counting.Fn());
        writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
        writer.RequestSync(64);
        ASSERT_TRUE(writer.EnsureDurable(64).ok());
        writer.RequestSync(128);  // parked in the gap when the writer is destroyed
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    EXPECT_EQ(counting.Targets(), (std::vector<Lsn>{64}))
        << "a stopped writer made a sync nobody could be answered by";
}

// The gap ends once the commits the last sync answered, and any that waited
// behind it, are back (`SetSyncGapNs`). Each cell's gap is 30 s, so a wait
// that ran to the clock fails its 10 s bound.
TEST(WalWriter, ALoneCommitterWaitsNoSyncGap) {
    auto device = MakeDevice();
    CountingSync counting;
    WalWriter writer(device.get(), counting.Fn());
    writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
    const auto start = std::chrono::steady_clock::now();
    std::vector<Lsn> asked;
    for (Lsn lsn = 64; lsn <= 640; lsn += 64) {
        writer.NoteCommitParked();
        writer.RequestSync(lsn);
        ASSERT_TRUE(writer.EnsureDurable(lsn).ok());
        asked.push_back(lsn);
        ASSERT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    }
    EXPECT_EQ(counting.Targets(), asked);
}

TEST(WalWriter, TheSyncGapHoldsUntilEveryCommitTheLastSyncEndedOverIsBack) {
    auto device = MakeDevice();
    CountingSync counting;
    WalWriter writer(device.get(), counting.Fn());
    writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
    const auto start = std::chrono::steady_clock::now();

    // Three commits under the first sync.
    writer.NoteCommitParked();
    writer.NoteCommitParked();
    writer.NoteCommitParked();
    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());

    // Two back: the gap holds.
    writer.NoteCommitParked();
    writer.RequestSync(128);
    writer.NoteCommitParked();
    writer.RequestSync(192);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(writer.IsDurable(128));

    // The third: one sync over all of them, at once.
    writer.NoteCommitParked();
    writer.RequestSync(256);
    ASSERT_TRUE(writer.EnsureDurable(256).ok());
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    EXPECT_EQ(counting.Targets(), (std::vector<Lsn>{64, 256}));
}

// A commit that arrives while a sync runs waits behind it, and the next gap
// waits for it and for the commits that sync answered.
TEST(WalWriter, ACommitBehindTheRunningSyncIsCountedIntoTheNextGap) {
    auto device = MakeDevice();
    std::mutex mutex;
    std::condition_variable cv;
    std::vector<Lsn> targets;
    bool release_first = false;
    WalWriter writer(device.get(), [&](Lsn target) {
        std::unique_lock<std::mutex> guard(mutex);
        targets.push_back(target);
        cv.notify_all();
        if (target == 64) cv.wait(guard, [&] { return release_first; });
        return Status::OK();
    });
    writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
    const auto start = std::chrono::steady_clock::now();
    writer.NoteCommitParked();
    writer.RequestSync(64);
    {
        std::unique_lock<std::mutex> guard(mutex);
        cv.wait(guard, [&] { return !targets.empty(); });
    }
    writer.NoteCommitParked();
    writer.RequestSync(128);
    {
        std::lock_guard<std::mutex> guard(mutex);
        release_first = true;
    }
    cv.notify_all();
    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(writer.IsDurable(128)) << "two commits stood unanswered; one is back";
    writer.NoteCommitParked();
    writer.RequestSync(192);
    ASSERT_TRUE(writer.EnsureDurable(192).ok());
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    writer.Stop();
    EXPECT_EQ(targets, (std::vector<Lsn>{64, 192}));
}

// A request no commit is parked on - a relaxed flush, a checkpoint's - does
// not end the gap, whatever the last sync answered.
TEST(WalWriter, ARequestNoCommitIsParkedOnDoesNotEndTheSyncGap) {
    auto device = MakeDevice();
    CountingSync counting;
    WalWriter writer(device.get(), counting.Fn());
    writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());
    writer.EnterDurableWait(0);  // a checkpoint's park: no commit
    writer.RequestSync(128);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(writer.IsDurable(128));
    writer.LeaveDurableWait(0);
    writer.NoteCommitParked();
    writer.RequestSync(192);
    ASSERT_TRUE(writer.EnsureDurable(192).ok());
    writer.Stop();
    EXPECT_EQ(counting.Targets(), (std::vector<Lsn>{64, 192}));
}

// A device that counts its reclaims; everything else succeeds and does nothing.
class ReclaimCountingDevice final : public LogDevice {
public:
    std::uint64_t segment_size() const noexcept override { return kSegment; }
    std::uint64_t first_segment() const noexcept override { return 0; }
    std::uint64_t end_segment() const noexcept override { return 1; }
    Status CreateSegment(std::uint64_t, std::span<const std::byte>) override {
        return Status::OK();
    }
    Status WriteAt(std::uint64_t, std::uint64_t, std::span<const std::byte>) override {
        return Status::OK();
    }
    Status ReadAt(std::uint64_t, std::uint64_t, std::span<std::byte>) override {
        return Status::OK();
    }
    Status Sync() override { return Status::OK(); }
    Status DetachBelow(std::uint64_t) override { return Status::OK(); }
    Status ReclaimDetached() override {
        reclaims.fetch_add(1, std::memory_order_relaxed);
        return Status::OK();
    }
    std::uint64_t segments_removed() const noexcept override { return 0; }
    std::atomic<int> reclaims{0};
};

// A reclaim ends the gap: the sync starts at once and the removal follows
// it. The second phase is the reclaim already pending when the pass that
// would wait begins, for certain; the first is the reclaim arriving while
// the thread waits the gap out, unless the host held the thread past the
// 20 ms, when it is the pending order again. Under a gap of 30 s either
// order waiting the gap out fails the cell's 10 s bound.
TEST(WalWriter, AReclaimEndsTheSyncGap) {
    ReclaimCountingDevice device;
    std::mutex mutex;
    std::condition_variable cv;
    std::vector<Lsn> targets;
    bool in_second_sync = false;
    bool release_second_sync = false;
    WalWriter writer(&device, [&](Lsn target) {
        std::unique_lock<std::mutex> guard(mutex);
        targets.push_back(target);
        if (target == 128) {
            in_second_sync = true;
            cv.notify_all();
            cv.wait(guard, [&] { return release_second_sync; });
        }
        return Status::OK();
    });
    writer.SetSyncGapNs(std::uint64_t{30} * 1'000'000'000);  // 30 s
    const auto start = std::chrono::steady_clock::now();
    writer.RequestSync(64);
    ASSERT_TRUE(writer.EnsureDurable(64).ok());

    // Arriving in the gap: the request parks the thread in it, the reclaim
    // ends it.
    writer.RequestSync(128);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    writer.RequestReclaim();
    {
        std::unique_lock<std::mutex> guard(mutex);
        ASSERT_TRUE(cv.wait_for(guard, std::chrono::seconds(10), [&] { return in_second_sync; }))
            << "the sync waited the gap out with a reclaim asked for";
    }

    // Pending when the pass begins: both are asked for while the thread is
    // inside the second sync, whose pass took the first reclaim before it.
    writer.RequestSync(192);
    writer.RequestReclaim();
    {
        std::lock_guard<std::mutex> guard(mutex);
        release_second_sync = true;
    }
    cv.notify_all();
    ASSERT_TRUE(writer.EnsureDurable(192).ok());
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));

    // The removal runs after its pass's sync is published, so it may still
    // be ahead of this thread.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (device.reclaims.load() < 2 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_EQ(device.reclaims.load(), 2);
    writer.Stop();
    std::lock_guard<std::mutex> guard(mutex);
    EXPECT_EQ(targets, (std::vector<Lsn>{64, 128, 192}));
}

}  // namespace
}  // namespace kds::wal
