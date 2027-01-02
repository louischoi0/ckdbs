#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/log.hpp"
#include "kds/base/status.hpp"
#include "kds/sched/disk_queue.hpp"
#include "kds/storage/page_device.hpp"

// **B-ring: the disk seam's backend of one kernel completion queue a core**
// (IO-AA-001-S3, `instructions/v3.6.0/workorder-io-aa-001-completion-queue.md`
// §2, Q2 (b), Q3 (a), Q7 (a); `docs/spec/sched.md` §2's I/O phases).
//
// Each core owns one `io_uring`, reached by raw system calls - no library
// (Q2 (b)) - and **no file but `ring_disk_queue.cpp` includes the kernel's
// header or makes those calls** (R1). The engine names `sched::DiskQueue`.
//
// **A request's life, all on its core's thread** (R2): `SubmitWarm` puts a
// read of the page into the core's submission queue and returns an undone
// ticket; the scheduler's phase 5 (`SubmitPending`, `Scheduler::
// SetSubmitHook`) hands this iteration's requests to the kernel in one call;
// the ring's descriptor is in the core's readiness set, so a completion ends
// the core's idle block, and phase 1 (`Drain`, the descriptor's io handler)
// marks each completed ticket done. No thread, no kick: the completion is
// found by the core that asked.
//
// **The buffer is the backend's, and outlives its request** (R3): each core
// has `depth` slots of `kPageSize` bytes, and a slot is free again only once
// the kernel's completion for it is drained - whatever became of the ticket.
// A submitter cancelled or timed out drops its ticket; the slot stays busy
// until its completion arrives. `Stop` waits for every slot in flight before
// the buffers and the queues go.
//
// **A full queue** - every slot of the core in flight - makes the read where
// it is asked, with `WarmPage`, and the ticket is done on return (`full()`
// counts them): the asker's core waits for the device as it would with no
// queue at all, and no request is refused for want of a slot.
//
// **A hint never takes a statement's last slots** (IO-AE-001 R10): it is
// refused once the core's free slots are at the reserve, a quarter of the
// depth, so hints alone cannot make a statement's read block. A hint whose
// submission the kernel refuses is done unread, where a statement's is read
// in its place.
//
// **The probe** (Q3 (a)): `Create` sets each core's queue up and asks the
// kernel whether it supports a read; any refusal - the call itself
// (`ENOSYS` under a container's seccomp policy, `EPERM`, `EACCES`), its
// memory, or an unsupported read - is the returned status, and the caller
// builds B-thread instead and says so (R4). No kernel version is assumed.
//
// **Lock protocol**: none. A core's ring and slots are touched
// only by that core's thread (`SubmitWarm`, `SubmitPending`, `Drain`), and
// by `Stop` once no reactor turns (the expeditor calls it after the join).
// The kernel is the other party, reached through the ring's head and tail
// words with acquire/release. The counters are the seam's relaxed atomics.

namespace kds::storage {

class RingDiskQueue final : public sched::DiskQueue {
public:
    // **Requests one core may have in flight.** `[PROPOSED]` (R7): S1's spike
    // read the most reads a second at depth 32, the deepest it measured
    // (`bench/v3.6.5/results-io-aa-001-s1-v3.6.5-44-gecd79c56b.md`).
    static constexpr unsigned kRingDepth = 32;

    // Sets up one queue for each of `cores` cores, `depth` slots each, and
    // probes for the read. A refusal names the step and the error.
    static StatusOr<std::unique_ptr<RingDiskQueue>> Create(PageDevice& device, unsigned cores,
                                                            unsigned depth = kRingDepth);
    ~RingDiskQueue() override;
    RingDiskQueue(const RingDiskQueue&) = delete;
    RingDiskQueue& operator=(const RingDiskQueue&) = delete;

    // On `core`'s thread. Queued for phase 5; made here where the device
    // names no descriptor for the page, where the core's slots are all in
    // flight, and after `Stop`.
    Ticket SubmitWarm(PageId page_id, std::uint32_t core) override;
    bool completes_later() const noexcept override {
        return !stopped_.load(std::memory_order_relaxed);
    }
    const char* backend() const noexcept override { return "ring"; }

    // Phase 5, on `core`'s thread: hands the requests queued since the last
    // call to the kernel. Returns whether any is still queued (a partial
    // submission); a failed submission makes the rest where they are.
    bool SubmitPending(std::uint32_t core) noexcept;
    // Phase 1, on `core`'s thread: marks every completed request done and
    // frees its slot. Returns whether it found any.
    bool Drain(std::uint32_t core) noexcept;
    // The descriptor the core's reactor registers as readable.
    int descriptor(std::uint32_t core) const noexcept;
    // Slots of `core` the kernel holds or is yet to be handed.
    unsigned in_flight(std::uint32_t core) const noexcept;

    // Submissions the kernel refused (`full()`, the seam's, counts the
    // requests made where they were asked, the core's slots all in flight).
    std::uint64_t submit_failures() const noexcept override {
        return submit_failures_.load(std::memory_order_relaxed);
    }

    // Where the first refused submission is said, at `warn`. Set before any
    // core submits; the logger outlives the queue.
    void SetLogger(Logger* log) noexcept { log_ = log; }

    // Waits for every request in flight on every core, then closes the
    // queues; later requests are made where they are asked. Idempotent.
    // **Called once no reactor turns, and before the device's descriptor
    // closes.**
    void Stop() noexcept;

    // Free slots of a core's `depth` a hint leaves for statements.
    static constexpr unsigned HintReserve(unsigned depth) noexcept {
        return depth / 4 == 0 ? 1 : depth / 4;
    }

protected:
    std::shared_ptr<Request> EnqueueHint(PageId page_id, std::uint32_t core) override;

private:
    struct CoreRing;
    // Puts a read of the page into a free slot of `ring`, which has one.
    std::shared_ptr<Request> Queue(CoreRing& ring, int fd, std::uint64_t offset, PageId page_id,
                                   std::uint32_t core, bool hint);
    explicit RingDiskQueue(PageDevice& device) noexcept;  // out of line: `CoreRing` is
                                                          // complete only there

    PageDevice& device_;
    std::vector<std::unique_ptr<CoreRing>> rings_;
    std::atomic<bool> stopped_{false};  // written by `Stop`, after the reactors' join
    std::atomic<std::uint64_t> submit_failures_{0};
    Logger* log_ = nullptr;
};

}  // namespace kds::storage
