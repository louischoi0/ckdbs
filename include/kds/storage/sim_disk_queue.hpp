#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/sched/disk_queue.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/storage/page_device.hpp"

// **B-sim: the disk seam's deterministic backend** (IO-AA-001-S2, R5;
// `docs/rules/rules.md` §4 - the simulator replaces devices, and a request's
// order of completion is the simulator's to choose).
//
// Requests wait in a queue until the driver completes them; `CompleteOne`
// takes the next by a pure function of the seed, of how many it has
// completed and of what is pending, so a run whose submissions and
// completions interleave the same way reproduces from its seed. Two shapes:
//
// - **inline** (`deferred = false`): `SubmitWarm` makes the read before it
//   returns, queueing nothing, and its ticket is done - the shape of the
//   page reader with no thread, which the single-core simulator's
//   `Dispatch` needs (it has no reactor to park on:
//   `CommandDispatcher::MissRefusalAdmitted`);
// - **deferred**: a ticket stays undone until the driver calls
//   `CompleteOne` or `Drain`, and a completion wakes the submitter's core
//   through `wake` where one is given (R2). A hint is taken in this shape
//   only; inline refuses it (IO-AE-001 R5).
//
// Lock protocol: `mu_` guards the queue and the draw state and is never held
// across the device call or the wake. A driver on another thread than the
// submitter's (a test's) is allowed; the simulator itself is one thread.

namespace kds::storage {

class SimDiskQueue final : public sched::DiskQueue {
public:
    SimDiskQueue(PageDevice& device, std::uint64_t seed, bool deferred,
                 const sched::WakeRegistry* wake = nullptr) noexcept
        : device_(device), draw_(seed), deferred_(deferred), wake_(wake) {}
    SimDiskQueue(const SimDiskQueue&) = delete;
    SimDiskQueue& operator=(const SimDiskQueue&) = delete;

    Ticket SubmitWarm(PageId page_id, std::uint32_t core) override {
        if (!deferred_) {
            // Inline: the read is made here, never queued, so a driver on
            // another thread cannot take it and leave this ticket done
            // before its read is.
            device_.WarmPage(page_id);
            return Ticket();
        }
        return Ticket(Defer(page_id, core, /*hint=*/false));
    }

    bool completes_later() const noexcept override { return deferred_; }
    const char* backend() const noexcept override { return "sim"; }

    // Completes the pending request the seed picks: its read is made, its
    // ticket is done, its core woken. False with nothing pending.
    bool CompleteOne() {
        std::shared_ptr<Request> request;
        {
            std::lock_guard lock(mu_);
            if (pending_.empty()) return false;
            const std::size_t at = static_cast<std::size_t>(Next() % pending_.size());
            request = std::move(pending_[at]);
            pending_.erase(pending_.begin() + static_cast<std::ptrdiff_t>(at));
        }
        device_.WarmPage(request->page_id);
        completed_.fetch_add(1, std::memory_order_relaxed);
        Finish(*request);
        if (wake_ != nullptr) wake_->Kick(request->core);
        return true;
    }

    void Drain() {
        while (CompleteOne()) {
        }
    }

    std::size_t pending() const {
        std::lock_guard lock(mu_);
        return pending_.size();
    }

protected:
    std::shared_ptr<Request> EnqueueHint(PageId page_id, std::uint32_t core) override {
        return deferred_ ? Defer(page_id, core, /*hint=*/true) : nullptr;
    }

private:
    std::shared_ptr<Request> Defer(PageId page_id, std::uint32_t core, bool hint) {
        auto request = std::make_shared<Request>();
        request->page_id = page_id;
        request->core = core;
        request->hint = hint;
        {
            std::lock_guard lock(mu_);
            pending_.push_back(request);
        }
        submitted_.fetch_add(1, std::memory_order_relaxed);
        return request;
    }

    // splitmix64: one draw per completion, the seed's alone.
    std::uint64_t Next() noexcept {
        std::uint64_t z = (draw_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    PageDevice& device_;
    mutable std::mutex mu_;
    std::vector<std::shared_ptr<Request>> pending_;  // under mu_, in submission order
    std::uint64_t draw_;                             // under mu_
    const bool deferred_;
    const sched::WakeRegistry* const wake_;
};

}  // namespace kds::storage
