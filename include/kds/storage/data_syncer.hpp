#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

#include "kds/base/status.hpp"
#include "kds/storage/page_device.hpp"

namespace kds::wal {
class CommitSpanLog;
}  // namespace kds::wal

// **The data file's one sync** (BI-S4: BI-Q2 (a), BI-Q3 (a)).
//
// Every sync of the data file goes through here: the
// publish's map write barrier (`DevicePageStore::WriteHeaderlessMaps`) and
// the anchor publish's as a request the caller parks on, and `SYNC`'s, the
// carve's, `PersistMaps`', shutdown's and a blocking map flush's barrier
// (`DevicePageStore::FlushMaps`) as a call that waits. **One at a
// time**, because two overlapping `fsync`s on one descriptor can hand the
// error to one caller and OK to the other (`wal.md` §6 item 5, the log's
// own reason); and **a failure is sticky**, because on Linux a failed
// `fsync` can drop the dirty pages and clear the error, so a later sync
// reporting OK would cover bytes that are gone. Before BI-S4
// `FilePageDevice::Sync` returned the failure and recorded nothing
// (the bug entry BI-S4 closed and deleted, at `397bd0fc`).
//
// **Three classes on the one line** (WAL-AF-001-S2: Q2 (a), Q3 (a), Q7 (a)).
//   - **A durable request** (`Request`, `SyncNow`): a ticket, answered by an
//     `fsync` (`PageDevice::Sync`) that began after it was issued. Every
//     durability point is one.
//   - **A backlog request** (`RequestBacklog`): a checkpoint step's, asking
//     that what the run wrote not pile up in the kernel behind the publish's
//     sync. It has no ticket and no waiter, and its device call is
//     `PageDevice::SyncData` (`fdatasync`) or, by `SetBacklogMode`,
//     `PageDevice::StartWriteback`. **It completes no ticket** (Q2,
//     `[quiet-wrong]` otherwise): a ticket's holders were built against
//     `fsync` - the file's size and block map after a growth among what
//     they wait for - so nothing durable rests on a backlog call.
//   - **A writeback request** (`RequestWriteback`): an eviction drain's, that
//     the pages it wrote start for the device now - and every other dirty
//     page of the file with them, a running checkpoint's included.
//     `StartWriteback` in every mode, with no ticket and no waiter, and
//     nothing at all with no thread (the mount, the shutdown's tail), where
//     no commit waits beside it. Without it they lie in the kernel
//     until a checkpoint step's request, which between two runs is seconds
//     away and then pushes them all at once ahead of the log's writes.
//   - **The durable class is served first and absorbs the others**, and a
//     backlog request absorbs a writeback's: with a ticket pending the
//     thread makes one `fsync`, which pushes every byte the others asked
//     about, and they are dropped. A durable caller therefore waits out at
//     most the one device call in flight.
//   - Every class is one device call at a time under `sync_mu_`, and a
//     failed sync of the first two is sticky: an `fdatasync` that failed has taken
//     the descriptor's error with it, so an `fsync` after it could report OK
//     over lost pages exactly as after a failed `fsync`. A writeback start
//     (`BacklogSync::kWriteback`) is no sync and takes no error: its failure
//     is dropped (Q14).
//
// **A failure stops the instance** (BI-Q3 (a)). A writeback cleans its
// frames before the sync, so after a failure frames this pool calls clean
// may hold bytes the device lost; only a restart, which re-reads the log
// over them, can serve them again. The failure handler is that stop - the
// server's aborts the process after fail-stopping the log, the simulation's
// fail-stops the log and crashes the instance - and with none installed the
// failure is still sticky: every later sync is refused, and the store
// writes nothing back (`DevicePageStore::WriteBack`).
//
// **The thread** is the instance's one, started by the server after the
// mount and stopped before the store goes (`Start`, `Stop`). Without it -
// tests, tools, the mount itself - a request syncs inline and returns a
// ticket already complete, so every caller has one shape; a writeback
// request does nothing.
//
// **A ticket is satisfied by an `fsync` that began after it was issued**: the
// thread reads the latest ticket before it syncs and completes exactly up
// to it, so every byte written before `Request` returned is covered.
//
// Lock protocol: `mu_` guards the queue state, the posted jobs and
// `failure_`, and is never held across the device call or a job; `sync_mu_` serializes the device call and is
// the innermost lock any caller of this class takes. Neither is held across
// a reactor park: a caller parks on `Done`, which reads atomics.
namespace kds::storage {

// What a backlog request's device call is (`checkpoint_backlog`).
enum class BacklogSync : std::uint8_t {
    kDataSync,   // `PageDevice::SyncData`: written, waited for, the device's cache flushed
    kWriteback,  // `PageDevice::StartWriteback`: started, nothing waited for, no flush
};

class DataSyncer {
public:
    explicit DataSyncer(PageDevice& device) noexcept : device_(device) {}
    ~DataSyncer() { Stop(); }
    DataSyncer(const DataSyncer&) = delete;
    DataSyncer& operator=(const DataSyncer&) = delete;

    // Starts the threads - the sync's and the writer's (DZ-S2) - a no-op
    // when they run. Both at startup, which `sched.md` invariant 1 allows.
    void Start();
    // Joins the thread after the sync in flight, if any. Requests left
    // behind are not synced; a caller that needs them syncs with `SyncNow`,
    // which falls back to the inline arm. Idempotent.
    void Stop() noexcept;

    // Issues a ticket for a sync of everything written so far. Does no I/O
    // on the caller's thread when the thread runs; syncs inline otherwise.
    std::uint64_t Request();
    // The sync for `ticket` has completed, or the data file has failed.
    bool Done(std::uint64_t ticket) const noexcept {
        return completed_.load(std::memory_order_acquire) >= ticket || failed();
    }
    // OK once `Done(ticket)` and nothing failed; the failure once one did.
    Status Result(std::uint64_t ticket) const;

    // Request and wait: the synchronous callers' shape.
    Status SyncNow();

    // **A backlog request** (the class comment): asks that what was written
    // so far be pushed toward the device, answers nothing and is waited on
    // by nobody. Does no I/O on the caller's thread when the thread runs;
    // with no thread the call is made inline, so every caller has one
    // shape (Q3). A failure is sticky as a durable sync's is.
    void RequestBacklog();
    // **A writeback request** (the class comment): never I/O on the
    // caller's thread, and nothing with no thread running. Its failure is
    // dropped, as any writeback start's.
    void RequestWriteback();
    // Before `Start`, or at any time: taken under `sync_mu_`.
    void SetBacklogMode(BacklogSync mode) {
        std::lock_guard sync(sync_mu_);
        backlog_mode_ = mode;
    }

    // **A write handed off the caller** (DZ-S2): a checkpoint run's page
    // writes, so their `pwrite`s - DZ-S0 measured one step's at up to 1.26 s
    // in the kernel's writeback throttle at 1 Mi dirty frames - are not on
    // its reactor. **On a writer thread of their own** (DZ-Q2 (b)), started
    // and stopped with the sync's: on the sync's thread a write would queue
    // behind a whole `fsync`, which BI-Q13 says no step waits for
    // (`CheckpointDataSyncTest.TheRunParksWhileItsDataSyncIsHeld`). Jobs run
    // in order, one at a time. A job runs after a failed sync too: it is the
    // one that gives back the claims its pages carry, and the store refuses
    // its writes itself. Without the thread, or once `Stop` has begun, the
    // job runs inline on the caller; `Stop` runs every queued job before it
    // joins.
    void Post(std::function<void()> job);

    // **Pages the store wrote to the device** (WAL-AF-001-S1) - a writeback's,
    // a staged batch's, a map's, a headerless page's zeros - from whichever
    // thread wrote them: an add, read and zeroed by the next sync as
    // what it had to push (`CommitSpanLog::EndDataSync`'s bytes). A
    // statistic: a page written while a sync is in its device call is the
    // next sync's.
    void NoteWritten(std::uint64_t pages) noexcept {
        written_pages_.fetch_add(pages, std::memory_order_relaxed);
    }

    bool failed() const noexcept { return failed_.load(std::memory_order_acquire); }
    // The thread runs: after `Start`, until `Stop` has joined it.
    bool running() const {
        std::lock_guard lock(mu_);
        return running_;
    }

    // **Where each sync's begin and end are stamped** (GE-S1,
    // `wal/commit_span_log.hpp`): the log's span clock, so a log sync can
    // be read beside the data file's. Null (the default) stamps nothing.
    // Taken under `sync_mu_`, so the call waits a sync in flight out: once
    // it returns, no sync touches the log it replaced. Any thread.
    void SetSpanLog(wal::CommitSpanLog* spans) {
        std::lock_guard sync(sync_mu_);
        spans_ = spans;
    }

    // Called once, with the first failure, on whichever thread synced.
    void SetFailureHandler(std::function<void(const Status&)> handler) {
        std::lock_guard lock(mu_);
        on_failure_ = std::move(handler);
    }

private:
    enum class Class : std::uint8_t { kDurable, kBacklog, kWriteback };
    // One device call under `sync_mu_`, refused once failed; the first
    // failure is recorded and handed to the handler.
    Status SyncOnce(Class cls = Class::kDurable);
    void Run();
    void RunWriter();

    PageDevice& device_;
    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::mutex sync_mu_;
    wal::CommitSpanLog* spans_ = nullptr;  // under sync_mu_
    BacklogSync backlog_mode_ = BacklogSync::kDataSync;  // under sync_mu_
    std::thread thread_;
    std::thread writer_;                      // DZ-S2: the posted jobs'
    std::deque<std::function<void()>> jobs_;  // under mu_
    std::condition_variable jobs_cv_;
    bool running_ = false;   // under mu_
    bool stopping_ = false;  // under mu_
    bool backlog_ = false;   // under mu_: a backlog request not yet served or absorbed
    bool writeback_ = false;  // under mu_: a writeback request, likewise
    std::atomic<std::uint64_t> requested_{0};
    std::atomic<std::uint64_t> completed_{0};
    std::atomic<bool> failed_{false};
    std::atomic<std::uint64_t> written_pages_{0};  // since the last sync began
    Status failure_;  // under mu_
    std::function<void(const Status&)> on_failure_;  // under mu_
};

}  // namespace kds::storage
