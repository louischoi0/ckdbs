#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

#include "kds/base/common.hpp"

// **The seam for a disk request** (IO-AA-001-S2,
// `instructions/v3.6.0/workorder-io-aa-001-completion-queue.md` Q1 (a)).
//
// A disk-request interface of its own beside `IoBackend` (`io_backend.hpp`),
// which stays the reactor's socket readiness. A core submits a request and
// holds a ticket; the request completes on that core (R2): the core polls the
// ticket, and a backend that completes it from elsewhere wakes that core and
// nothing else. The engine names this seam, never a kernel interface (R1).
//
// **The one request is a page's warm read** (Q4 (a), Q5 (a) `[quiet-wrong]`):
// the page is read into a buffer the backend owns and the bytes are dropped,
// so what a request leaves is the page where `PageDevice::ReadPageNoWait`
// finds it - the operating system's cache for the file device. No byte a
// statement reads passes through here (DE-Q9, R10), so a ticket needs no
// owner once submitted: a submitter that was cancelled or timed out drops it
// and the read finishes into nothing (R3 holds trivially - no buffer of the
// submitter's is lent). A request carrying a caller's buffer comes with its
// first consumer (IO-AB-001), which states R3 for itself before its code.
//
// **A hint is a warm read nobody waits for** (IO-AE-001 R3, R5, R9, R10;
// `docs/spec/page.md` §12.3): `TrySubmitHint` queues it or refuses it, and
// never reads where it is called. It refuses wherever taking it would cost a
// statement something - no reader but the caller, the instance's budget of
// hints in flight spent, or the backend's room for statements reached - and a
// refused hint is a page some later statement reads for itself.
//
// Backends: `storage::ThreadDiskQueue` (B-thread, `storage/thread_disk_queue.hpp`),
// the server's by default; `storage::RingDiskQueue` (B-ring,
// `storage/ring_disk_queue.hpp`), one kernel completion queue a core, the
// server's under `disk_queue = ring` where the kernel admits it;
// `storage::SimDiskQueue` (B-sim, `storage/sim_disk_queue.hpp`), the
// simulator's and the tests', completing in an order its seed chooses.
//
// Lock protocol: a ticket's `done` is an atomic its core polls with no lock,
// stored only `true`, by whoever completes or abandons the request, release
// before any wake. B-ring may store it more than once: a request read at
// phase 5 after a refused submission is stored again when its completion
// drains, or at `Stop`.

namespace kds::sched {

class DiskQueue {
public:
    // One request as the backend tracks it.
    struct Request {
        PageId page_id = kInvalidPageId;
        std::uint32_t core = 0;  // the submitter's, the one a wake may name
        bool hint = false;       // set before the request is shared, then constant
        std::atomic<bool> done{false};
    };

    // One request as its submitter holds it. Copyable, and safe to drop at
    // any time: the request does not need it.
    class Ticket {
    public:
        Ticket() = default;
        explicit Ticket(std::shared_ptr<Request> request) : request_(std::move(request)) {}
        // The read was made - or was abandoned at a backend's stop (B-thread's;
        // B-ring's, for a request the kernel never took). Either way
        // the submitter's next fetch decides what the page is. A ticket of no
        // request (one completed where it was submitted) is done.
        bool done() const noexcept {
            return request_ == nullptr || request_->done.load(std::memory_order_acquire);
        }

    private:
        std::shared_ptr<Request> request_;
    };

    virtual ~DiskQueue() = default;

    // Asks for `page_id` to be read for a statement of `core`, the bytes
    // dropped. A backend that does not complete it later completes it here,
    // and the ticket is done on return.
    virtual Ticket SubmitWarm(PageId page_id, std::uint32_t core) = 0;

    // **The widest budget of hints in flight** an instance may set
    // (`warm_pages_in_flight`): the widest IO-AE-001-S4 read at 64 keys.
    static constexpr std::uint32_t kMaxHintBudget = 64;

    // Asks for `page_id` as a hint of `core`: true with `*ticket` set, or
    // false with nothing queued. **Never reads the page here**, on any
    // backend and in any state.
    bool TrySubmitHint(PageId page_id, std::uint32_t core, Ticket* ticket) {
        // Taken before the backend is asked, so two cores cannot both take
        // the last place.
        if (hints_in_flight_.fetch_add(1, std::memory_order_relaxed) <
            hint_budget_.load(std::memory_order_relaxed)) {
            if (std::shared_ptr<Request> request = EnqueueHint(page_id, core);
                request != nullptr) {
                hints_submitted_.fetch_add(1, std::memory_order_relaxed);
                *ticket = Ticket(std::move(request));
                return true;
            }
        }
        hints_in_flight_.fetch_sub(1, std::memory_order_relaxed);
        hints_refused_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    // Hints in flight the instance admits at once (IO-AE-001 R9), set before
    // any core runs a statement. Zero, the value until then, refuses every one.
    void set_hint_budget(std::uint32_t pages) noexcept {
        hint_budget_.store(pages, std::memory_order_relaxed);
    }
    std::uint32_t hint_budget() const noexcept {
        return hint_budget_.load(std::memory_order_relaxed);
    }
    std::uint32_t hints_in_flight() const noexcept {
        return hints_in_flight_.load(std::memory_order_relaxed);
    }
    // Hints taken, counted in `submitted()` too, and hints refused.
    std::uint64_t hints_submitted() const noexcept {
        return hints_submitted_.load(std::memory_order_relaxed);
    }
    std::uint64_t hints_refused() const noexcept {
        return hints_refused_.load(std::memory_order_relaxed);
    }

    // Whether a ticket may still be undone when `SubmitWarm` returns. Read
    // with no lock; a stale answer is harmless either way - a caller that
    // takes "no" waits for nothing it was told would come later, and one
    // that takes "yes" parks until the ticket is done or its deadline passes.
    virtual bool completes_later() const noexcept = 0;

    // The backend's name as `sys.meta`'s `disk_queue` section prints it
    // (R4): `thread`, `ring` or `sim`.
    virtual const char* backend() const noexcept = 0;

    // Requests handed on rather than completed in `SubmitWarm`, and reads
    // made of those. Both are the backend's since construction.
    std::uint64_t submitted() const noexcept { return submitted_.load(std::memory_order_relaxed); }
    std::uint64_t completed() const noexcept { return completed_.load(std::memory_order_relaxed); }
    // Requests a backend with a bounded queue made where they were asked,
    // its queue full (B-ring); zero for the others.
    std::uint64_t full() const noexcept { return full_.load(std::memory_order_relaxed); }

protected:
    // The backend's half of `TrySubmitHint`: the queued request, `hint` set,
    // or null where it takes none. A backend that never completes later
    // takes none, which is the default.
    virtual std::shared_ptr<Request> EnqueueHint(PageId, std::uint32_t) { return nullptr; }

    // The one way a request becomes done: a hint's place in the budget is
    // given back once, however often its backend finishes it (B-ring's
    // refused submission).
    void Finish(Request& request) noexcept {
        if (request.hint && !request.done.load(std::memory_order_relaxed)) {
            hints_in_flight_.fetch_sub(1, std::memory_order_relaxed);
        }
        request.done.store(true, std::memory_order_release);
    }

    std::atomic<std::uint64_t> submitted_{0};
    std::atomic<std::uint64_t> completed_{0};
    std::atomic<std::uint64_t> full_{0};

private:
    std::atomic<std::uint32_t> hint_budget_{0};
    std::atomic<std::uint32_t> hints_in_flight_{0};
    std::atomic<std::uint64_t> hints_submitted_{0};
    std::atomic<std::uint64_t> hints_refused_{0};
};

}  // namespace kds::sched
