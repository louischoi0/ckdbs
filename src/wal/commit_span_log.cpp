#include "kds/wal/commit_span_log.hpp"

#include <algorithm>

namespace kds::wal {

namespace {
const sched::SystemClock g_steady_clock;
}  // namespace

sched::MonoTimeNs CommitSpanLog::Now() const noexcept {
    return clock_ != nullptr ? clock_->Now() : g_steady_clock.Now();
}

void CommitSpanLog::Ring::Put(Lsn lsn, sched::MonoTimeNs begin_ns,
                              sched::MonoTimeNs end_ns) noexcept {
    // A try, never a wait. The log's writes are one at a time (the flush
    // claim, or the stream latch that waits a claim out) and its syncs are
    // noted inside the sync gate, so no two notes meet on a ring today; one
    // that did would lose the statistic an event and nothing else.
    if (busy_.test_and_set(std::memory_order_acquire)) {
        dropped_.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const std::uint64_t n = head_.load(std::memory_order_relaxed);
    Slot& slot = slots_[n % kEntries];
    // A sequence lock over atomic fields. The release fence after the odd
    // store orders it before the field stores for a reader whose acquire
    // fence follows its field loads: a reader that took any field of this
    // event reads `seq` odd or later at its second load, and the closing
    // release store orders every field before a reader that reads `seq`
    // whole at its first.
    slot.seq.store(2 * n + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    slot.lsn.store(lsn, std::memory_order_relaxed);
    slot.begin_ns.store(begin_ns, std::memory_order_relaxed);
    slot.end_ns.store(end_ns, std::memory_order_relaxed);
    slot.seq.store(2 * n + 2, std::memory_order_release);
    head_.store(n + 1, std::memory_order_release);
    totals_.Record(end_ns > begin_ns ? end_ns - begin_ns : 0);
    busy_.clear(std::memory_order_release);
}

CommitSpanLog::Find CommitSpanLog::Ring::FirstAbove(Lsn lsn, std::uint64_t from,
                                                    Event* out) const noexcept {
    const std::uint64_t head = head_.load(std::memory_order_acquire);
    // An event numbered `from` or later may already be written over.
    if (head > from + kEntries) return Find::kLost;
    for (std::uint64_t n = from; n < head; ++n) {
        const Slot& slot = slots_[n % kEntries];
        const std::uint64_t whole = 2 * n + 2;
        if (slot.seq.load(std::memory_order_acquire) != whole) return Find::kLost;
        Event e;
        e.number = n;
        e.lsn = slot.lsn.load(std::memory_order_relaxed);
        e.begin_ns = slot.begin_ns.load(std::memory_order_relaxed);
        e.end_ns = slot.end_ns.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (slot.seq.load(std::memory_order_relaxed) != whole) return Find::kLost;
        if (e.lsn > lsn) {
            *out = e;
            return Find::kFound;
        }
    }
    return Find::kNotYet;
}

}  // namespace kds::wal
