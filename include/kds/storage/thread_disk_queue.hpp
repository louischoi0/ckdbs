#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/sched/disk_queue.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/storage/page_device.hpp"

// **B-thread: the disk seam's backend of threads** (IO-AA-001-S2; before it
// the page reader of DE-S1,
// `instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md` DE-Q5,
// DE-Q9, DE-Q14; `docs/spec/page.md` §12). Runs wherever the server does:
// it needs no kernel interface beyond `pread` (R4).
//
// A statement whose fetch was refused because its page would have to be
// waited for (`miss_refusal.hpp`) hands the page here and parks. A thread
// calls `PageDevice::WarmPage`, which waits for the device and keeps
// nothing, then marks the request done and wakes the asker's core. The
// statement makes its fetch again and finds the page where a read that does
// not wait can take it.
//
// **A thread reads and does nothing else** (DE-Q9, `[quiet-wrong]`). It
// touches no frame, no frame table and no byte a statement will read: the
// one image of a page outside the device is the pool's, put there by the
// fetch every statement makes, on a reactor. So a request needs no owner
// once it is queued - an asker that was cancelled or timed out drops its
// ticket and the read finishes into nothing - and nobody waits for a
// publish a reactor owes.
//
// **The threads** are the instance's, a fixed number started by the server
// after the mount and stopped before the device goes (`Start`, `Stop`):
// threads created at startup, which `sched.md` §9's invariant 1 allows.
// Without them - a test, a tool, the mount itself - a request is served
// where it is made and its ticket is done on return, so every caller has
// one shape (DE-Q12).
//
// **The wake is written whatever the destination's word says**
// (`WakeRegistry::Wake`, DE-Q14): chosen while a kick could be lost for one
// idle block, twenty times a read; EN-S1 closed that window, and the write
// stays. It names the submitter's core and no other (R2).
//
// **A hint waits behind every statement's read** (IO-AE-001 R10): it has a
// queue of its own, taken from only with the statements' empty, and one
// thread is never on a hint, so a statement's read finds a thread whatever
// the hints in flight. With no thread, or one, a hint is refused.
//
// Lock protocol: `mu_` guards the two queues, the count of threads on a hint
// and the two run flags, and is never held across the device call or the
// wake; `threaded_` mirrors "the threads run" in an atomic written under
// `mu_` and read with no lock. A request's `done` is an atomic the asker's
// reactor polls with no lock. Nothing is taken under `mu_`, and no reactor
// parks holding it: `SubmitWarm` and `EnqueueHint` take it for a push.

namespace kds::storage {

class ThreadDiskQueue final : public sched::DiskQueue {
public:
    // **How many reads may wait for the device at once.** Fixed, not a
    // setting (DE-Q5 (a), DE-Q13 (a)); `[provisional]` until a cell prices
    // another number (IO-AA-001-R7).
    static constexpr unsigned kPageReadThreads = 4;

    explicit ThreadDiskQueue(PageDevice& device) noexcept : device_(device) {}
    ~ThreadDiskQueue() override { Stop(); }
    ThreadDiskQueue(const ThreadDiskQueue&) = delete;
    ThreadDiskQueue& operator=(const ThreadDiskQueue&) = delete;

    // Starts `threads` threads; a no-op while they run. `wake` is where a
    // finished read's asker is woken, and outlives the threads; null wakes
    // nobody, and an asker then waits out its reactor's idle block.
    void Start(unsigned threads, const sched::WakeRegistry* wake);
    // Joins the threads after the reads in flight. A request left queued is
    // marked done unread: its asker makes its fetch again and reads the
    // page itself. Idempotent. **Called before the device's descriptor
    // closes and before any reactor registered in `wake` goes.**
    void Stop() noexcept;

    // The threads run: after `Start`, until `Stop` begins. A `SELECT` asks
    // it as its walk is handed on; `SubmitWarm` decides under `mu_`, and a
    // request made of a queue with no thread is served where it is made.
    bool completes_later() const noexcept override {
        return threaded_.load(std::memory_order_relaxed);
    }

    // With no thread the read is made here and the ticket is done on return.
    Ticket SubmitWarm(PageId page_id, std::uint32_t core) override;
    const char* backend() const noexcept override { return "thread"; }

protected:
    std::shared_ptr<Request> EnqueueHint(PageId page_id, std::uint32_t core) override;

private:
    void Run();
    // Under mu_: a queued hint a thread may take now.
    bool HintMayStart() const noexcept {
        return !hints_.empty() && hints_running_ < hint_threads_;
    }

    PageDevice& device_;
    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::deque<std::shared_ptr<Request>> queue_;  // under mu_
    std::deque<std::shared_ptr<Request>> hints_;  // under mu_
    unsigned hints_running_ = 0;                  // under mu_: threads on a hint
    unsigned hint_threads_ = 0;                   // under mu_: the most of them
    std::vector<std::thread> threads_;            // under mu_
    bool stopping_ = false;                       // under mu_
    std::atomic<bool> threaded_{false};           // written under mu_
    const sched::WakeRegistry* wake_ = nullptr;   // set before the threads start
};

}  // namespace kds::storage
