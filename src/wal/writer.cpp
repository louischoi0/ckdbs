#include "kds/wal/writer.hpp"

#include <pthread.h>

#include "kds/base/contention.hpp"
#include "kds/wal/stamp_audit.hpp"

#include <utility>

namespace kds::wal {

WalWriter::WalWriter(LogDevice* device, std::function<Status(Lsn)> sync, Threading threading)
    : device_(device),
      sync_(std::move(sync)),
      manual_(threading == Threading::kManual) {
    if (!manual_) thread_ = std::thread([this] { Run(); });
}

WalWriter::~WalWriter() { Stop(); }

void WalWriter::RequestSync(Lsn lsn) {
    // Monotonic: a request behind one already pending changes nothing, and
    // the compare-exchange loop is what keeps two reactors' worth of future
    // callers from moving it backwards.
    Lsn seen = requested_.load(std::memory_order_relaxed);
    while (lsn > seen &&
           !requested_.compare_exchange_weak(seen, lsn, std::memory_order_release,
                                             std::memory_order_relaxed)) {
    }
    if (durable_.load(std::memory_order_acquire) >= lsn) return;  // already there

    // The lock is taken to *wake*, never to work: the fsync below happens
    // with nothing held.
    {
        std::lock_guard<std::mutex> guard(mutex_);
    }
    work_.notify_one();
}

Status WalWriter::EnsureDurable(Lsn lsn) {
    if (IsDurable(lsn)) return Status::OK();
    RequestSync(lsn);
    // No thread to wait for: the passes it would have made are made here.
    if (manual_) {
        while (!IsDurable(lsn) && Pass(/*wait=*/false) == PassResult::kWorked) {
        }
    }

    std::unique_lock<std::mutex> guard(mutex_);
    if (manual_ && durable_.load(std::memory_order_acquire) < lsn && last_failure_.ok()) {
        return Status::IoError("wal writer (manual): lsn " + std::to_string(lsn) +
                               " was not made durable by its own passes");
    }
    done_.wait(guard, [&] {
        return stopping_ || durable_.load(std::memory_order_acquire) >= lsn ||
               !last_failure_.ok();
    });
    if (durable_.load(std::memory_order_acquire) >= lsn) return Status::OK();
    if (!last_failure_.ok()) return last_failure_;
    return Status::IoError("wal writer: stopped before lsn " + std::to_string(lsn) +
                           " became durable");
}

Status WalWriter::last_failure() const {
    std::lock_guard<std::mutex> guard(mutex_);
    return last_failure_;
}

void WalWriter::RequestReclaim() {
    {
        std::lock_guard<std::mutex> guard(mutex_);
        reclaim_requested_ = true;
    }
    work_.notify_one();
}

void WalWriter::Stop() {
    if (!thread_.joinable()) return;
    {
        std::lock_guard<std::mutex> guard(mutex_);
        stopping_ = true;
    }
    work_.notify_all();
    done_.notify_all();
    thread_.join();
}

void WalWriter::Run() {
    // Named, so a profile and `/proc/<pid>/task/*/comm` tell this thread from
    // the reactors (GC-S1: its run delay is H7's figure; KG-480 for the rest).
    pthread_setname_np(pthread_self(), "kds-wal-writer");
    DeclareOffReactorThread();  // KG-534: this thread appends no record naming a page
    while (Pass(/*wait=*/true) != PassResult::kStopped) {
    }
}

bool WalWriter::StepManual() { return Pass(/*wait=*/false) == PassResult::kWorked; }

// One pass of the writer: what the thread's loop does once, and what a manual
// writer's driver asks for. `wait` is a constant at both call sites.
WalWriter::PassResult WalWriter::Pass(bool wait) {
    Lsn target = 0;
    bool reclaim = false;
    bool failed = false;
    {
        std::unique_lock<std::mutex> guard(mutex_);
        // A failed writer has no sync left to do (`last_failure_` is set
        // once and never cleared), so a request behind the watermark is
        // no longer work - only a stop or a reclaim is.
        const auto has_work = [&] {
            return stopping_ || reclaim_requested_ ||
                   (last_failure_.ok() && requested_.load(std::memory_order_acquire) >
                                              durable_.load(std::memory_order_relaxed));
        };
        if (wait) {
            work_.wait(guard, has_work);
        } else if (!has_work()) {
            return PassResult::kIdle;
        }
        if (stopping_) return PassResult::kStopped;
        // The sync gap (writer.hpp): the thread's alone, ahead of a sync
        // only - never ahead of a failed writer's pass - and ended by a
        // stop, by the last sync's commits being back (`rejoined`), or by a
        // reclaim, one already asked for or one that arrives in it: this
        // pass's sync then starts at once and the removal follows it, so a
        // removal waits a sync and never a gap. The target is read after
        // it, so a request that arrived in the gap is in this sync.
        const auto rejoined = [&] {
            const std::uint64_t joined =
                commits_parked_.load(std::memory_order_relaxed) - parked_at_target_;
            return joined != 0 && joined >= commits_to_rejoin_;
        };
        const std::uint64_t gap_ns = sync_gap_ns_.load(std::memory_order_relaxed);
        if (wait && gap_ns != 0 && synced_once_ && !reclaim_requested_ && last_failure_.ok() &&
            requested_.load(std::memory_order_acquire) >
                durable_.load(std::memory_order_relaxed)) {
            work_.wait_until(guard, last_sync_end_ + std::chrono::nanoseconds(gap_ns),
                             [&] { return stopping_ || reclaim_requested_ || rejoined(); });
            if (stopping_) return PassResult::kStopped;
        }
        target = requested_.load(std::memory_order_acquire);
        reclaim = std::exchange(reclaim_requested_, false);
        failed = !last_failure_.ok();
    }

    // **A removal runs after this pass's sync, never instead of it**
    // (BC-Q5 (a)): a committer already waiting is not put behind it, and
    // a removal is not starved by a stream of commits, which would leave
    // the log growing. A committer that asks during the removal waits it
    // out - the cost BC-Q5 accepted.
    if (failed || target <= durable_.load(std::memory_order_acquire)) {
        if (reclaim) Reclaim();
        return PassResult::kWorked;
    }

    // The commits this sync answers, for the next gap's early end; one that
    // parks from here on waits behind it.
    const std::uint64_t parked_now = commits_parked_.load(std::memory_order_relaxed);

    // **The snapshot rule.** `target` is where the reactor's writes had
    // reached when it asked. The fsync below may cover bytes written
    // since, and publishing those would be claiming durability for a
    // write that might not have been included - so the watermark moves
    // to what was asked for and no further.
    //
    // No lock is held here. That is the whole design: the reactor keeps
    // appending, flushing and serving statements for the milliseconds
    // this takes.
    // Through the stream's gate when the manager gave one, which stops
    // the log on a failure before it returns - so a waiter answered with
    // the failure below finds the log already stopped.
    const Status synced = sync_(target);

    {
        std::lock_guard<std::mutex> guard(mutex_);
        synced_once_ = true;
        commits_to_rejoin_ =
            commits_parked_.load(std::memory_order_relaxed) - parked_at_target_;
        parked_at_target_ = parked_now;
        last_sync_end_ = std::chrono::steady_clock::now();
        if (synced.ok()) {
            // Only ever forwards - two syncs can complete out of order
            // only if a future version runs more than one, and the max
            // is what stays true if that happens.
            Lsn seen = durable_.load(std::memory_order_relaxed);
            while (target > seen &&
                   !durable_.compare_exchange_weak(seen, target,
                                                   std::memory_order_release,
                                                   std::memory_order_relaxed)) {
            }
            syncs_.fetch_add(1, std::memory_order_relaxed);
            Contention::Add(Tally::kSyncsWriter);
        } else {
            // The watermark stays where it was: a failed sync proves
            // nothing about what reached the platter. Recorded so a
            // waiter can be told rather than left waiting for a
            // watermark that is not coming.
            failures_.fetch_add(1, std::memory_order_relaxed);
            last_failure_ = synced;
        }
    }
    done_.notify_all();
    KickDurableWaiters();
    if (reclaim) Reclaim();
    return PassResult::kWorked;
}

void WalWriter::SetWakeRegistry(const sched::WakeRegistry* wake) noexcept {
    // Under the round's latch, so a round that loaded the previous registry
    // has finished every kick through it before this returns (writer.hpp).
    std::lock_guard<std::mutex> guard(kick_mutex_);
    wake_.store(wake, std::memory_order_release);
}

void WalWriter::KickDurableWaiters() noexcept {
    // Held for the whole round: the load below and every `Kick` through what
    // it loaded are one act against `SetWakeRegistry`.
    std::lock_guard<std::mutex> guard(kick_mutex_);
    const sched::WakeRegistry* wake = wake_.load(std::memory_order_acquire);
    if (wake == nullptr) return;
    // The other half of `EnterDurableWait`'s fence (writer.hpp): the
    // watermark moved above, so a waiter not counted here reads it.
    std::atomic_thread_fence(std::memory_order_seq_cst);
    for (std::uint32_t core = 0; core < kWaitSlots; ++core) {
        if (durable_waiters_[core].load(std::memory_order_relaxed) > 0) wake->Kick(core);
    }
}

void WalWriter::Reclaim() {
    if (!device_->ReclaimDetached().ok()) {
        reclaim_failures_.fetch_add(1, std::memory_order_relaxed);
    }
}

}  // namespace kds::wal
