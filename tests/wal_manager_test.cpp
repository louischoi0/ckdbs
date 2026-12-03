#include "kds/wal/manager.hpp"

#include <cstddef>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "kds/base/current_core.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/stats/wait_event.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"
#include "segment_key.hpp"

// The manager's job is *when*, not *where* (the stream owns where). So
// these tests are about the durability classes: what is on the platter
// when a commit returns, what one sync resolves, and what a crash takes.
// wal.md section 16-6 (classes), 16-7 (group commit), 16-8 (backpressure).

namespace kds::wal {
namespace {

constexpr std::uint64_t kSegmentSize = kMinSegmentSize;  // the stream's floor (`stream.hpp`)
constexpr std::size_t kPayloadSize = 1000;
constexpr sched::MonoTimeNs kFlushInterval = 10'000'000;  // 10 ms

std::vector<std::byte> Pattern(std::size_t n, std::uint8_t seed) {
    std::vector<std::byte> bytes(n);
    for (std::size_t i = 0; i < n; ++i) {
        bytes[i] = static_cast<std::byte>((i + seed * 7u) & 0xFF);
    }
    return bytes;
}

RecordSpec HeapInsert(std::uint64_t txn_id, PageId page_id) {
    return RecordSpec{RecordType::kHeapInsert, txn_id, page_id, 0};
}

class WalManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto created = MemoryLogDevice::Create(kSegmentSize);
        ASSERT_TRUE(created.ok()) << created.status().message();
        device_ = std::move(created.value());
    }

    std::unique_ptr<WalManager> OpenManager(WalManagerConfig config = DefaultConfig()) {
        auto opened = WalManager::Open(device_.get(), clock_, 0, config);
        EXPECT_TRUE(opened.ok()) << opened.status().message();
        return opened.ok() ? std::move(opened.value()) : nullptr;
    }

    static WalManagerConfig DefaultConfig() {
        WalManagerConfig config;
        config.ring_capacity = kMinRingCapacity;
        config.relaxed_flush_interval_ns = kFlushInterval;
        return config;
    }

    // Every record the device actually holds, in order - the only witness
    // to what a crash would have left behind.
    std::vector<RecordHeaderFields> DurableRecords() {
        std::vector<RecordHeaderFields> found;
        for (std::uint64_t seg = 0; seg < device_->end_segment(); ++seg) {
            std::vector<std::byte> body(kSegmentSize - kSegmentHeaderSize);
            EXPECT_TRUE(device_->ReadAt(seg, kSegmentHeaderSize, body).ok());
            RecordReader reader(kds::wal::test_keys::SegmentKey(*device_, seg), body,
                                seg * kSegmentSize + kSegmentHeaderSize);
            while (std::optional<DecodedRecord> record = reader.Next()) {
                if (record->type() == RecordType::kPad) {
                    break;
                }
                found.push_back(record->header);
            }
        }
        return found;
    }

    bool DurableHasCommitFor(std::uint64_t txn_id) {
        for (const auto& header : DurableRecords()) {
            if (header.type == static_cast<std::uint8_t>(RecordType::kTxnCommit) &&
                header.txn_id == txn_id) {
                return true;
            }
        }
        return false;
    }

    sched::ManualClock clock_;
    std::unique_ptr<MemoryLogDevice> device_;
};

// ---- D1 strict -----------------------------------------------------------

TEST_F(WalManagerTest, StrictCommitIsDurableBeforeItReturns) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    ASSERT_TRUE(wal->Append(HeapInsert(1, 7), Pattern(kPayloadSize, 1)).ok());

    auto commit = wal->Commit(1, DurabilityClass::kStrict);
    ASSERT_TRUE(commit.ok()) << commit.status().message();
    // The whole point of D1: the ack is safe the instant Commit() returns.
    EXPECT_TRUE(wal->IsDurable(commit.value()));
    EXPECT_TRUE(DurableHasCommitFor(1));
    EXPECT_EQ(wal->stats().strict_commits, 1u);
    EXPECT_EQ(wal->stats().syncs, 1u);
}

// EG-S1: a `strict` commit syncs on the caller's stack, with no park for
// the dispatcher to open `commit.wal_flush` around - so the manager books
// that sync itself. A staged `group` commit and a `relaxed` one wait on
// nothing here and book nothing.
std::uint64_t CommitWalFlushCount() {
    return sched::WaitTotals()
        .totals[static_cast<std::size_t>(stats::WaitEvent::kCommitWalFlush)]
        .count.get();
}

TEST_F(WalManagerTest, StrictCommitBooksItsSyncAsCommitWalFlush) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    const std::uint64_t before = CommitWalFlushCount();

    ASSERT_TRUE(wal->Commit(1, DurabilityClass::kStrict).ok());
    EXPECT_EQ(CommitWalFlushCount(), before + 1);

    ASSERT_TRUE(wal->Commit(2, DurabilityClass::kGroup).ok());
    ASSERT_TRUE(wal->Commit(3, DurabilityClass::kRelaxed).ok());
    EXPECT_EQ(CommitWalFlushCount(), before + 1);

    // The failed sync is a wait all the same: the time was spent in it.
    device_->FailNextSync(Status::IoError("injected"));
    ASSERT_FALSE(wal->Commit(4, DurabilityClass::kStrict).ok());
    EXPECT_EQ(CommitWalFlushCount(), before + 2);
}

// The same commit from inside a polled task, which is how a server's
// statement reaches it: the wait is booked to the task's session, the task is
// running again once the commit has returned, and the scope did not meet
// another one open (a `WaitScope` inside a `WaitScope` asserts, and only a
// polled task evaluates that).
TEST_F(WalManagerTest, StrictCommitInsideAPolledTaskBooksToItsSession) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    auto session = sched::MakeSessionWaitStats();
    const std::size_t flush = static_cast<std::size_t>(stats::WaitEvent::kCommitWalFlush);
    const std::uint64_t core_before = CommitWalFlushCount();

    bool durable_at_return = false;
    auto body = [&]() -> sched::Coro {
        auto commit = wal->Commit(1, DurabilityClass::kStrict);
        if (!commit.ok()) co_return commit.status();
        durable_at_return = wal->IsDurable(commit.value());
        co_return Status::OK();
    };
    sched::CoroTask task(sched::SchedulingGroup::kForeground, body());
    task.wait_state_mut().session = session.get();
    EXPECT_EQ(task.Poll(), sched::PollResult::kDone);

    EXPECT_TRUE(durable_at_return);
    EXPECT_EQ(session->events[flush].count.get(), 1u);
    EXPECT_EQ(CommitWalFlushCount(), core_before + 1);
    EXPECT_FALSE(task.wait_state().scoped) << "the scope closed with the sync";
}

TEST_F(WalManagerTest, StrictCommitReportsAFailedSyncAndStaysUndurable) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);

    device_->FailNextSync(Status::IoError("injected"));
    auto commit = wal->Commit(1, DurabilityClass::kStrict);
    ASSERT_FALSE(commit.ok());
    // Its record was appended, so the outcome is unknown (EL-S1), and the
    // device's message travels with the code.
    EXPECT_EQ(commit.status().code(), StatusCode::kUnknownOutcome);
    EXPECT_NE(commit.status().message().find("injected"), std::string::npos);
    // A commit that could not be made durable must not be acknowledged,
    // and nothing here may claim it was.
    EXPECT_EQ(wal->stats().strict_commits, 0u);
    EXPECT_EQ(wal->stats().sync_failures, 1u);
}

// ---- D2 group ------------------------------------------------------------

TEST_F(WalManagerTest, GroupCommitStagesUntilTheDrain) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);

    auto commit = wal->Commit(1, DurabilityClass::kGroup);
    ASSERT_TRUE(commit.ok()) << commit.status().message();
    EXPECT_FALSE(wal->IsDurable(commit.value()));
    EXPECT_TRUE(wal->HasPendingGroupCommits());
    EXPECT_EQ(wal->stats().syncs, 0u);

    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_TRUE(wal->IsDurable(commit.value()));
    EXPECT_FALSE(wal->HasPendingGroupCommits());
}

TEST_F(WalManagerTest, ManyCommittersResolveOnOneSync) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);

    // wal.md section 16-7: N concurrent committers, one flush, and every
    // one of them resumes with durable_lsn >= its commit LSN.
    constexpr int kCommitters = 16;
    std::vector<Lsn> commit_lsns;
    for (int i = 0; i < kCommitters; ++i) {
        ASSERT_TRUE(wal->Append(HeapInsert(i + 1, 1), Pattern(64, 2)).ok());
        auto commit = wal->Commit(i + 1, DurabilityClass::kGroup);
        ASSERT_TRUE(commit.ok()) << commit.status().message();
        commit_lsns.push_back(commit.value());
    }
    EXPECT_EQ(wal->stats().syncs, 0u);

    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_EQ(wal->stats().syncs, 1u);
    EXPECT_EQ(wal->stats().group_batches, 1u);
    EXPECT_EQ(wal->stats().mean_group_batch_size(), kCommitters);

    for (Lsn lsn : commit_lsns) {
        EXPECT_TRUE(wal->IsDurable(lsn));
    }
}

TEST_F(WalManagerTest, TheBatchMeanCountsStagedStrictCommitsAsMembers) {
    // A staged `strict` commit (BA-S7) is counted strict, but it rides the
    // batch's sync like a `group` one, so the mean counts it with them.
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    constexpr std::uint64_t kStrict = 3;
    constexpr std::uint64_t kGroup = 2;
    for (std::uint64_t txn = 1; txn <= kStrict; ++txn) {
        ASSERT_TRUE(wal->StageStrictCommit(txn).ok());
    }
    for (std::uint64_t txn = kStrict + 1; txn <= kStrict + kGroup; ++txn) {
        ASSERT_TRUE(wal->Commit(txn, DurabilityClass::kGroup).ok());
    }
    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_EQ(wal->stats().group_batches, 1u);
    EXPECT_EQ(wal->stats().group_commits, kGroup);
    EXPECT_EQ(wal->stats().strict_commits, kStrict);
    EXPECT_EQ(wal->stats().group_batch_max, kStrict + kGroup);
    EXPECT_EQ(wal->stats().mean_group_batch_size(), static_cast<double>(kStrict + kGroup));
}

// The writer thread's failed sync stops the stream every core appends to,
// through the hook `StartWriter` installs: not only the reactor's inline sync.
TEST_F(WalManagerTest, AFailedSyncOnTheWriterThreadStopsTheLog) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    wal->StartWriter();
    ASSERT_TRUE(wal->Append(HeapInsert(1, 1), Pattern(64, 3)).ok());
    ASSERT_TRUE(wal->Flush().ok());

    device_->FailNextSync(Status::IoError("injected"));
    EXPECT_EQ(wal->writer()->EnsureDurable(wal->flushed_lsn()).code(), StatusCode::kIoError);
    EXPECT_TRUE(wal->stopped());
    EXPECT_EQ(wal->Append(HeapInsert(2, 2), Pattern(64, 4)).status().code(),
              StatusCode::kIoError);
}

// **The other direction, and the reason for the gate**: core 0's own sync
// fails while the writer thread still has a request to serve. Before the
// gate the writer then synced on its own, the device reported OK - the
// injection was spent, as Linux clears a failed fsync's error - and a commit
// was acknowledged over bytes the failure may have dropped (the review of
// fsync's fail-stop, 2026-10-07).
TEST_F(WalManagerTest, AWriterSyncAfterTheReactorsFailedSyncPublishesNothing) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    wal->StartWriter();
    ASSERT_TRUE(wal->Append(HeapInsert(1, 1), Pattern(64, 5)).ok());
    ASSERT_TRUE(wal->Flush().ok());
    const Lsn before = wal->durable_lsn();

    device_->FailNextSync(Status::IoError("injected"));
    EXPECT_EQ(wal->SyncAll().code(), StatusCode::kIoError);
    ASSERT_TRUE(wal->stopped());

    EXPECT_EQ(wal->writer()->EnsureDurable(wal->flushed_lsn()).code(), StatusCode::kIoError);
    EXPECT_EQ(wal->durable_lsn(), before);
}

TEST_F(WalManagerTest, AFailedBatchSyncStopsTheLogWithEveryCommitterUndurable) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    auto first = wal->Commit(1, DurabilityClass::kGroup);
    auto second = wal->Commit(2, DurabilityClass::kGroup);
    ASSERT_TRUE(first.ok() && second.ok());

    device_->FailNextSync(Status::IoError("injected"));
    EXPECT_EQ(wal->DrainOnce().code(), StatusCode::kIoError);
    // Neither is acknowledged, and fsync's fail-stop means neither ever is
    // by this process: the log stops, a later drain does nothing, and the
    // waiters are answered by the stop (`wal/stream.hpp`). The restart's
    // recovery decides what the two commits were.
    EXPECT_TRUE(wal->stopped());
    EXPECT_FALSE(wal->IsDurable(second.value()));
    EXPECT_EQ(wal->stats().group_batches, 0u);
    EXPECT_TRUE(wal->DrainOnce().ok());
    EXPECT_FALSE(wal->IsDurable(second.value()));
    EXPECT_EQ(wal->EnsureDurable(second.value()).code(), StatusCode::kIoError);
}

TEST_F(WalManagerTest, GroupCommitsDoNotWaitForTheRelaxedInterval) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    auto commit = wal->Commit(1, DurabilityClass::kGroup);
    ASSERT_TRUE(commit.ok());

    // Clock never advances: a D2 commit is a zero-loss class, so the drain
    // that serves it cannot be gated on the D3 timer.
    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_TRUE(wal->IsDurable(commit.value()));
    EXPECT_EQ(wal->stats().interval_syncs, 0u);
}

// ---- D3 relaxed ----------------------------------------------------------

TEST_F(WalManagerTest, RelaxedCommitReturnsBeforeAnySync) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);

    auto commit = wal->Commit(1, DurabilityClass::kRelaxed);
    ASSERT_TRUE(commit.ok()) << commit.status().message();
    EXPECT_FALSE(wal->IsDurable(commit.value()));
    // Nothing waits on it, so nothing is pending in the group-commit sense.
    EXPECT_FALSE(wal->HasPendingGroupCommits());
    EXPECT_EQ(wal->stats().relaxed_commits, 1u);
    EXPECT_EQ(wal->stats().syncs, 0u);
}

TEST_F(WalManagerTest, RelaxedLossWindowIsBoundedByTheInterval) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    auto commit = wal->Commit(1, DurabilityClass::kRelaxed);
    ASSERT_TRUE(commit.ok());

    // Just short of the window: still exposed.
    clock_.Advance(kFlushInterval - 1);
    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_FALSE(wal->IsDurable(commit.value()));

    // At the window: synced. This is the bound wal.md section 16-6 wants
    // asserted, not just documented.
    clock_.Advance(1);
    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_TRUE(wal->IsDurable(commit.value()));
    EXPECT_EQ(wal->stats().interval_syncs, 1u);
}

TEST_F(WalManagerTest, ARelaxedCommitIsWhatACrashTakes) {
    auto strict_lsn = Lsn{0};
    {
        auto wal = OpenManager();
        ASSERT_NE(wal, nullptr);
        auto strict = wal->Commit(1, DurabilityClass::kStrict);
        ASSERT_TRUE(strict.ok());
        strict_lsn = strict.value();
        ASSERT_TRUE(wal->Commit(2, DurabilityClass::kRelaxed).ok());
    }
    device_->Crash();

    // The acknowledged-under-D1 commit survived; the relaxed one inside
    // its loss window did not. That asymmetry is the entire product
    // difference between the classes.
    EXPECT_TRUE(DurableHasCommitFor(1));
    EXPECT_FALSE(DurableHasCommitFor(2));

    auto reopened = OpenManager();
    ASSERT_NE(reopened, nullptr);
    EXPECT_TRUE(reopened->IsDurable(strict_lsn));
}

// ---- Idle drains ---------------------------------------------------------

TEST_F(WalManagerTest, DrainingAnIdleManagerCostsNothing) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    const std::uint64_t writes_before = device_->stats().writes;

    // The drain runs on every reactor iteration, so a tick with nothing
    // pending has to be free.
    for (int i = 0; i < 100; ++i) {
        clock_.Advance(kFlushInterval);
        ASSERT_TRUE(wal->DrainOnce().ok());
    }
    EXPECT_EQ(wal->stats().syncs, 0u);
    EXPECT_EQ(device_->stats().writes, writes_before);
}

// ---- The WalDurability seam ---------------------------------------------

// **The owner's arm runs as the owner's core** (BA-S1). `Sync()`'s owning arm
// writes the manager's own statistics and batch, which `manager.hpp` gives
// to its core alone, and in debug builds it aborts when run as another core:
// the tripwire for a store that hands a peer's writeback to core 0's manager
// again. A release build compiles the check out, and `EXPECT_DEBUG_DEATH`
// runs the statement there as an ordinary call.
TEST_F(WalManagerTest, AnOwningSyncRunAsAnotherCoreAbortsInDebugBuilds) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    auto lsn = wal->Append(HeapInsert(1, 42), Pattern(kPayloadSize, 3));
    ASSERT_TRUE(lsn.ok());
    // `EnsureDurable` is the store gate's call, and its not-durable arm is
    // `Sync()`.
    const CurrentCoreGuard as_core_1(1);
    EXPECT_DEBUG_DEATH((void)wal->EnsureDurable(lsn.value()), "core 1 ran core 0's owning sync");
}

TEST_F(WalManagerTest, EnsureDurableSyncsUpToARecordAndIsThenFree) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    auto page_lsn = wal->Append(HeapInsert(1, 42), Pattern(kPayloadSize, 3));
    ASSERT_TRUE(page_lsn.ok());
    ASSERT_TRUE(wal->Append(HeapInsert(1, 43), Pattern(kPayloadSize, 4)).ok());

    // This is what BufferPool::Flush will call before writing page 42.
    EXPECT_FALSE(wal->IsDurable(page_lsn.value()));
    ASSERT_TRUE(wal->EnsureDurable(page_lsn.value()).ok());
    EXPECT_TRUE(wal->IsDurable(page_lsn.value()));
    EXPECT_EQ(wal->stats().syncs, 1u);

    // Already past it: no second sync. The common case on the flush path
    // is that the log ran ahead long ago.
    ASSERT_TRUE(wal->EnsureDurable(page_lsn.value()).ok());
    EXPECT_EQ(wal->stats().syncs, 1u);
}

TEST_F(WalManagerTest, ANeverLoggedPageIsAlwaysFlushable) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    // page_lsn 0 means "never logged" (record.hpp), and WAL-before-data
    // has nothing to say about a page with no log records.
    EXPECT_TRUE(wal->IsDurable(0));
    ASSERT_TRUE(wal->EnsureDurable(0).ok());
    EXPECT_EQ(wal->stats().syncs, 0u);
}

TEST_F(WalManagerTest, EnsureDurableRejectsAnLsnTheLogNeverIssued) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    ASSERT_TRUE(wal->Append(HeapInsert(1, 1), Pattern(64, 5)).ok());

    // A page stamped with a page_lsn past the append point is corrupt, not
    // slow - syncing forever would never make it durable.
    const Status status = wal->EnsureDurable(wal->appended_lsn() + 8);
    EXPECT_EQ(status.code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(wal->EnsureDurable(wal->appended_lsn()).code(), StatusCode::kInvalidArgument);
}

// ---- Backpressure --------------------------------------------------------

TEST_F(WalManagerTest, AFullRingDrainsInlineInsteadOfFailingTheAppender) {
    auto big_device = MemoryLogDevice::Create(1024 * 1024);
    ASSERT_TRUE(big_device.ok());
    auto opened = WalManager::Open(big_device.value().get(), clock_, 0, DefaultConfig());
    ASSERT_TRUE(opened.ok()) << opened.status().message();
    auto wal = std::move(opened.value());

    // Well past the ring's capacity: the appender must never see
    // OutOfSpace, because with synchronous I/O the inline flush is the
    // drain it would otherwise suspend for (wal.md section 6-4).
    const std::vector<std::byte> payload = Pattern(kPayloadSize, 6);
    const std::size_t records = (kMinRingCapacity / EncodedRecordSize(payload.size())) * 3;
    for (std::size_t i = 0; i < records; ++i) {
        auto lsn = wal->Append(HeapInsert(1, 1), payload);
        ASSERT_TRUE(lsn.ok()) << lsn.status().message();
    }
    EXPECT_GE(wal->stats().ring_full_drains, 1u);  // the stall metric
    EXPECT_EQ(wal->stats().records_appended, records);
    // And the *other* counter stays at zero, which is the whole reason
    // there are two: every one of those stalls was paid and got through,
    // so nothing was refused. A run that conflated them would read this
    // workload as a sizing bug.
    EXPECT_EQ(wal->stats().ring_full_refusals, 0u);
}

TEST_F(WalManagerTest, ARecordLargerThanTheRingIsNotARingFullRefusal) {
    // The refusal counter means "the ring could not be drained into space
    // in `kRingDrainAttempts` tries". A record that can never fit is a
    // caller error (`InvalidArgument`), reaches no drain, and must not
    // land in a counter an operator reads as backpressure.
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);

    auto lsn = wal->Append(HeapInsert(1, 1), Pattern(kMinRingCapacity * 2, 3));
    ASSERT_FALSE(lsn.ok());
    EXPECT_EQ(lsn.status().code(), StatusCode::kInvalidArgument) << lsn.status().message();
    EXPECT_EQ(wal->stats().ring_full_refusals, 0u);
    EXPECT_EQ(wal->stats().ring_full_drains, 0u);
}

// **What no cell here covers, stated rather than implied.** A nonzero
// `ring_full_refusals` needs an append to lose the drained space to
// *another core* four times running - `kRingDrainAttempts` exists because
// AL-R1 made the ring shared, and a drain is no longer a proof of
// progress. That interleaving cannot be forced from one thread, and a
// multi-threaded cell that sometimes trips is worse than none. The
// counter is therefore proved to stay at zero where it must and is
// unproved where it fires; `docs/inflight/known-gaps.md` records it.

// ---- Abort ---------------------------------------------------------------

TEST_F(WalManagerTest, AbortIsLoggedWithoutASync) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    ASSERT_TRUE(wal->Append(HeapInsert(9, 1), Pattern(64, 7)).ok());

    auto abort = wal->Abort(9);
    ASSERT_TRUE(abort.ok()) << abort.status().message();
    // A lost abort record costs nothing: a transaction with no commit
    // record is a loser either way (wal.md section 12-1).
    EXPECT_EQ(wal->stats().syncs, 0u);
    EXPECT_FALSE(wal->HasPendingGroupCommits());
}

// ---- Mixed traffic -------------------------------------------------------

TEST_F(WalManagerTest, OneSyncServesEveryClassStagedBehindIt) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);

    auto relaxed = wal->Commit(1, DurabilityClass::kRelaxed);
    auto group = wal->Commit(2, DurabilityClass::kGroup);
    ASSERT_TRUE(relaxed.ok() && group.ok());
    // The D2 commit's sync carries the D3 record staged before it - a
    // sync is a watermark, not a per-record operation.
    ASSERT_TRUE(wal->DrainOnce().ok());
    EXPECT_TRUE(wal->IsDurable(relaxed.value()));
    EXPECT_TRUE(wal->IsDurable(group.value()));
    EXPECT_EQ(wal->stats().syncs, 1u);

    // And a strict commit after them syncs only its own tail.
    auto strict = wal->Commit(3, DurabilityClass::kStrict);
    ASSERT_TRUE(strict.ok());
    EXPECT_EQ(wal->stats().syncs, 2u);
    EXPECT_TRUE(DurableHasCommitFor(1));
    EXPECT_TRUE(DurableHasCommitFor(2));
    EXPECT_TRUE(DurableHasCommitFor(3));
}

// ---- The write fetch's image (DH) ------------------------------------------

// The one image record the device holds: its type and its payload.
struct LoggedImage {
    RecordType type = RecordType::kInvalid;
    std::uint32_t total_len = 0;
    std::vector<std::byte> payload;
};
std::optional<LoggedImage> OnlyImage(MemoryLogDevice& device) {
    std::vector<std::byte> body(kSegmentSize - kSegmentHeaderSize);
    EXPECT_TRUE(device.ReadAt(0, kSegmentHeaderSize, body).ok());
    RecordReader reader(kds::wal::test_keys::SegmentKey(device, 0), body, kSegmentHeaderSize);
    std::optional<LoggedImage> found;
    while (std::optional<DecodedRecord> record = reader.Next()) {
        if (record->type() != RecordType::kFullPageImage &&
            record->type() != RecordType::kPackedPageImage) {
            continue;
        }
        EXPECT_FALSE(found.has_value()) << "more than one image";
        found = LoggedImage{record->type(), record->header.total_len,
                            std::vector<std::byte>(record->payload.begin(), record->payload.end())};
    }
    return found;
}

TEST_F(WalManagerTest, APageThatShrinksIsLoggedPackedAndComesBackItself) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    std::array<std::byte, kPageSize> page{};
    for (std::size_t at = 40; at < kPageSize; at += 56) page[at] = static_cast<std::byte>(at | 1);

    auto logged = wal->LogPageImage(/*page_id=*/77, page);
    ASSERT_TRUE(logged.ok()) << logged.status().message();
    ASSERT_NE(logged.value().lsn, kNoLsn);
    ASSERT_TRUE(wal->Flush().ok());

    const auto image = OnlyImage(*device_);
    ASSERT_TRUE(image.has_value());
    EXPECT_EQ(image->type, RecordType::kPackedPageImage);
    EXPECT_EQ(logged.value().record_bytes, image->total_len) << "the bytes counted are the record's";
    EXPECT_LT(image->total_len, kPageSize / 4);
    std::array<std::byte, kPageSize> back{};
    ASSERT_TRUE(DecodePackedPageImage(image->payload, back).ok());
    EXPECT_TRUE(back == page);
}

TEST_F(WalManagerTest, APageThatDoesNotShrinkIsLoggedVerbatim) {
    auto wal = OpenManager();
    ASSERT_NE(wal, nullptr);
    std::array<std::byte, kPageSize> page;
    for (std::size_t i = 0; i < kPageSize; ++i) page[i] = static_cast<std::byte>(1 + i % 251);

    auto logged = wal->LogPageImage(/*page_id=*/78, page);
    ASSERT_TRUE(logged.ok()) << logged.status().message();
    ASSERT_TRUE(wal->Flush().ok());

    const auto image = OnlyImage(*device_);
    ASSERT_TRUE(image.has_value());
    EXPECT_EQ(image->type, RecordType::kFullPageImage);
    EXPECT_EQ(logged.value().record_bytes, kRecordHeaderSize + kPageSize);
    EXPECT_EQ(image->total_len, kRecordHeaderSize + kPageSize);
    ASSERT_EQ(image->payload.size(), kPageSize);
    EXPECT_EQ(std::memcmp(image->payload.data(), page.data(), kPageSize), 0);
}

}  // namespace
}  // namespace kds::wal
