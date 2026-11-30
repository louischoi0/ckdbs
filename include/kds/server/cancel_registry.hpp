#pragma once

// The instance's cancel registry (docs/spec/protocol.md §10, BA-S15).
//
// **Lock protocol.** One `Latch` over one map, taken by every core: a KWP
// session registers when its connection is accepted and unregisters when it
// closes, on its own core; a cancel connection looks a session up on
// whichever core accepted it, which is usually another. Nothing else is
// taken under the latch and it is held for one map operation, never across
// a statement. The flag a hit sets is an atomic the target session's core
// reads at its slice boundary, at a parked walk's poll and at its next
// frame. **A hit kicks every core** (FB-S2, KG-267) where the instance's
// wake registry is attached: a walk parked on its socket reads the flag
// only at its core's next poll, which an idle block would otherwise hold
// back for up to `max_idle_block_ms`. Every core, not the session's: a
// session moves cores at a transaction's head and the entry does not
// follow it, and a cancel is rare enough that a kick to each core is
// nothing. The kick is after the flag's store (`WakeRegistry::Kick`'s
// write-then-kick).
//
// **A miss and a wrong key look the same**, and neither answers: §10's
// "a wrong key is silently ignored", which is what keeps the registry from
// being an oracle for which session ids are live.

#include <atomic>
#include <cstdint>
#include <memory>
#include <unordered_map>

#include "kds/base/latch.hpp"
#include "kds/sched/waker_table.hpp"

namespace kds::server {

class CancelRegistry {
public:
    using Flag = std::shared_ptr<std::atomic<bool>>;

    void Register(std::uint64_t session_id, std::uint64_t cancel_key, Flag flag) {
        LatchGuard guard(&latch_);
        sessions_[session_id] = Entry{cancel_key, std::move(flag)};
    }

    // Before any session registers and never again; the registry outlives
    // the call (`Expeditor::Start`).
    void AttachWakers(const sched::WakeRegistry* wakers, std::uint32_t cores) noexcept {
        wakers_ = wakers;
        cores_ = cores;
    }

    void Unregister(std::uint64_t session_id) {
        LatchGuard guard(&latch_);
        sessions_.erase(session_id);
    }

    // Sets the session's flag when the key is its key. True on a hit, for a
    // cell; the wire answers neither outcome.
    bool Cancel(std::uint64_t session_id, std::uint64_t cancel_key) {
        Flag flag;
        {
            LatchGuard guard(&latch_);
            const auto it = sessions_.find(session_id);
            if (it == sessions_.end() || it->second.key != cancel_key) return false;
            flag = it->second.flag;
        }
        flag->store(true, std::memory_order_release);
        if (wakers_ != nullptr) {
            for (std::uint32_t core = 0; core < cores_; ++core) wakers_->Kick(core);
        }
        return true;
    }

private:
    struct Entry {
        std::uint64_t key = 0;
        Flag flag;
    };
    Latch latch_;
    std::unordered_map<std::uint64_t, Entry> sessions_;
    const sched::WakeRegistry* wakers_ = nullptr;
    std::uint32_t cores_ = 0;
};

}  // namespace kds::server
