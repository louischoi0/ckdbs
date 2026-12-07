#include "kds/wal/commit_span_log.hpp"

#include <algorithm>

namespace kds::wal {

namespace {
const sched::SystemClock g_steady_clock;
}  // namespace

sched::MonoTimeNs CommitSpanLog::Now() const noexcept {
    return clock_ != nullptr ? clock_->Now() : g_steady_clock.Now();
}

sched::MonoTimeNs CommitSpanLog::BeginDataSync() noexcept {
    const sched::MonoTimeNs begin = Now();
    // One writer, the data syncer under its gate: a load and a store.
    data_sync_seq_.store(data_sync_seq_.load(std::memory_order_relaxed) + 1,
                         std::memory_order_release);  // odd: in flight
    return begin;
}

void CommitSpanLog::EndDataSync(sched::MonoTimeNs begin_ns, std::uint64_t bytes) noexcept {
    const sched::MonoTimeNs end = Now();
    const std::uint64_t length = end > begin_ns ? end - begin_ns : 0;
    data_sync_totals_.Record(length);
    data_sync_bytes_[sched::WaitBucketOf(length)].add(bytes);
    // The end before the even count: a reader that finds none in flight
    // reads this sync's end, not the one before it.
    data_sync_ended_ns_.store(end, std::memory_order_relaxed);
    data_sync_seq_.store(data_sync_seq_.load(std::memory_order_relaxed) + 1,
                         std::memory_order_release);
}

bool CommitSpanLog::DataSyncNear(sched::MonoTimeNs now) const noexcept {
    const std::uint64_t seq = data_sync_seq_.load(std::memory_order_acquire);
    if ((seq & 1) != 0) return true;
    return seq != 0 &&
           now <= data_sync_ended_ns_.load(std::memory_order_relaxed) + kBesideDataSyncNs;
}

bool CommitSpanLog::Ring::Put(Lsn lsn, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns,
                              bool beside_data) noexcept {
    // A try, never a wait. The log's writes are one at a time (the flush
    // claim, or the stream latch that waits a claim out) and its syncs are
    // noted inside the sync gate, so no two notes meet on a ring today; one
    // that did would lose the statistic an event and nothing else.
    if (busy_.test_and_set(std::memory_order_acquire)) {
        dropped_.fetch_add(1, std::memory_order_relaxed);
        return false;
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
    slot.end_ns.store((end_ns & ~kBesideDataBit) | (beside_data ? kBesideDataBit : 0),
                      std::memory_order_relaxed);
    slot.seq.store(2 * n + 2, std::memory_order_release);
    head_.store(n + 1, std::memory_order_release);
    const std::uint64_t length = end_ns > begin_ns ? end_ns - begin_ns : 0;
    totals_.Record(length);
    if (lsn > high_lsn_) {
        // A ring's first event has no event before it to stand above: a
        // stream opened at a tail starts far above 0, and those bytes are
        // no write's and no sync's of this run.
        if (n != 0) bytes_[sched::WaitBucketOf(length)].add(lsn - high_lsn_);
        high_lsn_ = lsn;
    }
    busy_.clear(std::memory_order_release);
    return true;
}

CommitSpanLog::Find CommitSpanLog::Ring::FirstAbove(Lsn lsn, std::uint64_t from,
                                                    Event* out) const noexcept {
    const std::uint64_t head = head_.load(std::memory_order_acquire);
    // An event numbered `from` or later may already be written over.
    if (head > from + kEntries) return Find::kLost;
    for (std::uint64_t n = from; n < head; ++n) {
        Event e;
        if (!Read(n, &e)) return Find::kLost;
        if (e.lsn > lsn) {
            *out = e;
            return Find::kFound;
        }
    }
    return Find::kNotYet;
}

bool CommitSpanLog::Ring::Read(std::uint64_t n, Event* out) const noexcept {
    const Slot& slot = slots_[n % kEntries];
    const std::uint64_t whole = 2 * n + 2;
    if (slot.seq.load(std::memory_order_acquire) != whole) return false;
    Event e;
    e.number = n;
    e.lsn = slot.lsn.load(std::memory_order_relaxed);
    e.begin_ns = slot.begin_ns.load(std::memory_order_relaxed);
    const std::uint64_t end = slot.end_ns.load(std::memory_order_relaxed);
    e.end_ns = end & ~kBesideDataBit;
    e.beside_data = (end & kBesideDataBit) != 0;
    std::atomic_thread_fence(std::memory_order_acquire);
    if (slot.seq.load(std::memory_order_relaxed) != whole) return false;
    *out = e;
    return true;
}

}  // namespace kds::wal
