#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "kds/sched/clock.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/wal/record.hpp"

// **When the log's writes and syncs happened, kept for the commits that
// waited on them** (GC-S1,
// `instructions/v3.2.0/workorder-gc-commit-wait-outside-the-sync.md` GC-Q2;
// the spans are `stats/commit_span.hpp`'s).
//
// A parked commit's wait ends on events other threads make: the device write
// that carried its record, and the device sync whose published durable point
// covers it. The thread that makes each stamps it here - the LSN it reached,
// when it began, when it ended - and the commit, resumed on its own core,
// reads the two events that covered its record and cuts its wait at them
// (`WalManager::EndCommitWait`). Nothing here decides anything: a commit
// waits on `IsDurable` exactly as before, and a lost or dropped event costs
// that commit its spans (counted `unattributed`), never its answer.
//
// **Why the event a commit finds is one that covered it.** Both watermarks
// only move forward, and an event is noted before the watermark it moves. A
// commit that parks reading `flushed_lsn` at or below its record therefore
// finds every write event above its record published after that read - none
// is stale - and the same holds of the durable point and the sync events.
// What the commit cannot rule out is an event noted before its park and
// published after it, whose number is below the count the park read: it
// reads from a few numbers below that count (`WalManager::EndCommitWait`'s
// margin), and an event below the margin is a miss - the commit is cut at a
// later covering event or counted `unattributed` - never a wrong event.
//
// ---- The protocol ---------------------------------------------------------
//
// Two rings of `kEntries` events, one of writes and one of syncs, each event
// numbered from 0 in the order it was noted.
//
//   - **A note** (`NoteWrite`, `NoteSync`), from the thread that made the
//     event, **before the watermark it moves is published** (`flushed_lsn`,
//     the durable point), so a commit that read the watermark moved finds
//     the event. The stream already makes each ring's notes one at a time:
//     a write is noted under the flush claim or under the latch that waited
//     a claim out, a sync inside the sync gate. The ring does not rest on
//     that: its notes exclude each other by a try on its flag, and a note
//     that found another in progress would be dropped and counted, never
//     waited for (`docs/rules/rules.md` §3a). Each slot is a sequence lock
//     whose value names the event's number, so a reader tells a slot not yet
//     written, one being written and one written over apart.
//   - **A read** (`FirstWriteAbove`, `FirstSyncAbove`), from any thread, with
//     no latch: the first event numbered `from` or later whose LSN is above
//     the asked one. `kNotYet` where no such event is noted, `kLost` where an
//     event it had to read was written over under it. A dropped note has no
//     number and no read sees it missing: `dropped()` counts them, and a
//     commit whose event was dropped is cut at the next one that covers it.
//   - **The device's own totals** (`write_totals`, `sync_totals`): every
//     noted event's length, summed and bucketed as `sys.wait_histogram`
//     buckets a wait, whether or not a commit waited on it. Written inside
//     the note's exclusion, read by any thread with no latch.
//
// ---- Time -----------------------------------------------------------------
//
// One clock for every stamp and for the commit's own two (`Now`): the
// process's steady clock, as the roll's instruments and the latch waits read
// it (`wal/stream.hpp`, `base/latch.hpp`) - the writer thread and a device
// write have no core's `Clock` seam to read. A test installs its own
// (`SetClockForTest`) while no other thread notes or reads, and the clock
// must then be safe on every thread the test notes from.

namespace kds::wal {

class CommitSpanLog {
public:
    // **How many events a ring holds** (GC-S2): a commit's write is noted
    // within microseconds of its park and read at its resume, and while it
    // waits every core keeps writing - a device write a drain that found
    // records. **The bound is in time, the write rate times the wait, and
    // no count of sessions gives it**: at the 12,000 to 24,000 device writes
    // a second scenario 5 measured, 256 events were written over in 12 to
    // 21 ms (5 to 19 % of the parked commits lost their write,
    // `bench/v3.5.3/results-gc-s2-*`) and 16,384 are in 0.7 to 1.4 s. A
    // commit that waits longer than that - behind a device sync of a second,
    // which the same cells show - is `unattributed`, never booked from
    // another's event. 512 KiB a ring, on the heap, one stream an instance.
    static constexpr std::uint64_t kEntries = 16'384;

    struct Event {
        std::uint64_t number = 0;  // its place in its ring's order, from 0
        Lsn lsn = 0;  // a write's end (`flushed_lsn` after it), a sync's published point
        sched::MonoTimeNs begin_ns = 0;
        sched::MonoTimeNs end_ns = 0;
    };

    enum class Find : std::uint8_t { kFound, kNotYet, kLost };

    sched::MonoTimeNs Now() const noexcept;
    void SetClockForTest(const sched::Clock* clock) noexcept { clock_ = clock; }

    // One device write of the log's bytes below `to`.
    void NoteWrite(Lsn to, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns) noexcept {
        writes_.Put(to, begin_ns, end_ns);
    }
    // One device sync that is about to publish `published` as durable.
    void NoteSync(Lsn published, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns) noexcept {
        syncs_.Put(published, begin_ns, end_ns);
    }

    // How many events each ring was given a number for: the number the next
    // one takes. A commit reads both as it parks.
    std::uint64_t writes() const noexcept { return writes_.head(); }
    std::uint64_t syncs() const noexcept { return syncs_.head(); }
    // How long the noted device writes and device syncs took, each one once.
    const sched::EventTotals& write_totals() const noexcept { return writes_.totals(); }
    const sched::EventTotals& sync_totals() const noexcept { return syncs_.totals(); }
    // Notes dropped because another was in progress on the same ring.
    std::uint64_t dropped() const noexcept { return writes_.dropped() + syncs_.dropped(); }

    Find FirstWriteAbove(Lsn lsn, std::uint64_t from, Event* out) const noexcept {
        return writes_.FirstAbove(lsn, from, out);
    }
    Find FirstSyncAbove(Lsn lsn, std::uint64_t from, Event* out) const noexcept {
        return syncs_.FirstAbove(lsn, from, out);
    }

private:
    class Ring {
    public:
        void Put(Lsn lsn, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns) noexcept;
        Find FirstAbove(Lsn lsn, std::uint64_t from, Event* out) const noexcept;
        std::uint64_t head() const noexcept { return head_.load(std::memory_order_acquire); }
        std::uint64_t dropped() const noexcept {
            return dropped_.load(std::memory_order_relaxed);
        }
        const sched::EventTotals& totals() const noexcept { return totals_; }

    private:
        // `seq` is `2n + 1` while event `n` is being written into the slot
        // and `2n + 2` once it is whole; 0 is a slot never written.
        struct Slot {
            std::atomic<std::uint64_t> seq{0};
            std::atomic<std::uint64_t> lsn{0};
            std::atomic<std::uint64_t> begin_ns{0};
            std::atomic<std::uint64_t> end_ns{0};
        };
        // Value-initialized: every `seq` 0. Never moved or resized.
        const std::unique_ptr<Slot[]> slots_ = std::make_unique<Slot[]>(kEntries);
        std::atomic<std::uint64_t> head_{0};     // events numbered so far
        std::atomic_flag busy_ = ATOMIC_FLAG_INIT;  // a note in progress
        std::atomic<std::uint64_t> dropped_{0};
        sched::EventTotals totals_;  // written under `busy_`
    };

    Ring writes_;
    Ring syncs_;
    const sched::Clock* clock_ = nullptr;  // null: the process's steady clock
};

}  // namespace kds::wal
