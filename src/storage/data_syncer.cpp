#include "kds/storage/data_syncer.hpp"
#include "kds/base/contention.hpp"
#include "kds/wal/commit_span_log.hpp"
#include "kds/wal/stamp_audit.hpp"

namespace kds::storage {

void DataSyncer::Start() {
    std::lock_guard lock(mu_);
    if (running_) return;
    stopping_ = false;
    running_ = true;
    thread_ = std::thread([this] { Run(); });
    writer_ = std::thread([this] { RunWriter(); });
}

void DataSyncer::Stop() noexcept {
    {
        std::lock_guard lock(mu_);
        if (!running_) return;
        stopping_ = true;
    }
    cv_.notify_all();
    jobs_cv_.notify_all();
    thread_.join();
    writer_.join();  // after the queued jobs, which `RunWriter` drains
    {
        std::lock_guard lock(mu_);
        running_ = false;
    }
    // A `SyncNow` waiter woken by the notify above saw `running_` still set
    // and waits again; this is what lets it take the inline arm.
    cv_.notify_all();
}

std::uint64_t DataSyncer::Request() {
    const std::uint64_t ticket = requested_.fetch_add(1, std::memory_order_acq_rel) + 1;
    bool threaded;
    {
        std::lock_guard lock(mu_);
        threaded = running_;
    }
    if (threaded) {
        cv_.notify_all();
        return ticket;
    }
    // No thread: the sync is the caller's, and covers this ticket.
    if (SyncOnce().ok()) {
        std::uint64_t seen = completed_.load(std::memory_order_relaxed);
        while (seen < ticket &&
               !completed_.compare_exchange_weak(seen, ticket, std::memory_order_acq_rel)) {
        }
    }
    return ticket;
}

void DataSyncer::RequestBacklog() {
    {
        std::lock_guard lock(mu_);
        if (running_) {
            backlog_ = true;
            cv_.notify_all();
            return;
        }
    }
    // No thread: the call is the caller's. Its status is the sticky failure's
    // to carry; a backlog request answers nobody.
    (void)SyncOnce(Class::kBacklog);
}

void DataSyncer::RequestWriteback() {
    {
        std::lock_guard lock(mu_);
        if (!running_) return;  // a hint: the next sync pushes the pages
        writeback_ = true;
    }
    cv_.notify_all();
}

Status DataSyncer::Result(std::uint64_t ticket) const {
    if (failed()) {
        std::lock_guard lock(mu_);
        return failure_;
    }
    if (completed_.load(std::memory_order_acquire) >= ticket) return Status::OK();
    return Status::OutOfRange("data file sync " + std::to_string(ticket) + " is still pending");
}

Status DataSyncer::SyncNow() {
    const std::uint64_t ticket = Request();
    std::unique_lock lock(mu_);
    cv_.wait(lock, [&] { return Done(ticket) || !running_; });
    lock.unlock();
    // The thread stopped under this wait: sync here instead.
    if (!Done(ticket)) return SyncOnce();
    return Result(ticket);
}

Status DataSyncer::SyncOnce(Class cls) {
    std::lock_guard sync(sync_mu_);
    if (failed()) {
        std::lock_guard lock(mu_);
        return failure_;
    }
    Status s;
    if (cls == Class::kWriteback ||
        (cls == Class::kBacklog && backlog_mode_ == BacklogSync::kWriteback)) {
        // Not a sync: nothing is waited for and nothing flushed, so it is
        // neither stamped beside the log's syncs nor counted as one. **And
        // its failure stops nothing** (Q14): a start that did not start has
        // made nothing durable and taken no error from the descriptor, so
        // the `fsync` every durable point waits for still reports a lost
        // page, and the pages stay that sync's to push.
        (void)device_.StartWriteback();
        return Status::OK();
    } else {
        // Stamped on the log's span clock, failed or not: the device was
        // busy with it either way (GE-S1, `wal/commit_span_log.hpp`).
        const sched::MonoTimeNs begin = spans_ != nullptr ? spans_->BeginDataSync() : 0;
        const std::uint64_t pushed =
            written_pages_.exchange(0, std::memory_order_relaxed) * kPageSize;
        s = cls == Class::kDurable ? device_.Sync() : device_.SyncData();
        if (spans_ != nullptr) spans_->EndDataSync(begin, pushed);
        Contention::Add(Tally::kDataSyncs);
    }
    if (s.ok()) return s;
    Status failure = Status::IoError(
        "pagestore: the data file's sync failed (" + s.message() +
        "); its pages may be lost to the device, so nothing is written back or synced until "
        "a restart replays the log over them");
    std::function<void(const Status&)> handler;
    {
        std::lock_guard lock(mu_);
        failure_ = failure;
        failed_.store(true, std::memory_order_release);
        handler = on_failure_;
    }
    cv_.notify_all();
    if (handler) handler(failure);
    return failure;
}

void DataSyncer::Post(std::function<void()> job) {
    {
        std::lock_guard lock(mu_);
        if (running_ && !stopping_) {
            jobs_.push_back(std::move(job));
            jobs_cv_.notify_one();
            return;
        }
    }
    // No thread, or one stopping whose drain may be past its last look at
    // the queue: the job is the caller's.
    job();
}

void DataSyncer::RunWriter() {
    wal::DeclareOffReactorThread();  // KG-534: a posted job appends no record naming a page
    std::unique_lock lock(mu_);
    while (true) {
        jobs_cv_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
        if (jobs_.empty()) return;  // stopping, and every queued job has run
        std::function<void()> job = std::move(jobs_.front());
        jobs_.pop_front();
        lock.unlock();
        job();
        lock.lock();
    }
}

void DataSyncer::Run() {
    wal::DeclareOffReactorThread();  // KG-534: this thread appends no record naming a page
    std::unique_lock lock(mu_);
    while (true) {
        cv_.wait(lock, [this] {
            return stopping_ || backlog_ || writeback_ ||
                   requested_.load(std::memory_order_acquire) >
                       completed_.load(std::memory_order_acquire);
        });
        if (stopping_) return;
        // The latest ticket, read before the sync: every byte written before
        // it was issued is on the descriptor now, so this sync covers it.
        const std::uint64_t target = requested_.load(std::memory_order_acquire);
        // **A ticket first** (WAL-AF-001-S2, Q7): with one pending the call
        // is an `fsync`, which pushes everything a backlog request asked
        // about, so that request is served by it either way. With none, the
        // backlog's call - **which moves no ticket** (Q2): one issued while
        // it runs is still above `completed_` when it returns, and the next
        // turn of this loop answers it with an `fsync` of its own.
        const bool durable = target > completed_.load(std::memory_order_acquire);
        // Any of the three pushes what a writeback request asked about, and
        // the first two what a backlog request did.
        const Class cls = durable    ? Class::kDurable
                          : backlog_ ? Class::kBacklog
                                     : Class::kWriteback;
        backlog_ = false;
        writeback_ = false;
        lock.unlock();
        const Status s = SyncOnce(cls);
        lock.lock();
        if (durable && s.ok()) completed_.store(target, std::memory_order_release);
        cv_.notify_all();
        if (failed()) {
            // Sticky: nothing more to do but answer waiters, who read it.
            cv_.wait(lock, [this] { return stopping_; });
            return;
        }
    }
}

}  // namespace kds::storage
