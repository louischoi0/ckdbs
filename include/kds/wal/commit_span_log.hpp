#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

#include "kds/sched/clock.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/wal/record.hpp"

// **When the log's writes and syncs happened, kept for the commits that
// waited on them** (GC-S1,
// `instructions/v3.6.0/workorder-gc-commit-wait-outside-the-sync.md` GC-Q2;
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
//     the note's exclusion, read by any thread with no latch. **And the
//     bytes each carried** (`write_bytes`, `sync_bytes`; GE-S1), summed by
//     the same bucket of the event's length: how far the event's LSN stands
//     above the highest one its ring was given before it - what a write
//     wrote, what a sync newly covered. A ring's first event carries none
//     (nothing was noted before it), and the first write and the first sync
//     after a roll carry the sealed segment's unused tail and the new
//     segment's header with their records, an LSN being a segment's number
//     times its size plus an offset.
//   - **The data file's syncs, on the same clock** (GE-S1,
//     `instructions/v3.6.0/workorder-ge-commit-wait-two-syncs.md` H2): the
//     data syncer stamps each of its syncs' begin and end here
//     (`BeginDataSync`, `EndDataSync`; one at a time under its own gate,
//     `storage/data_syncer.hpp`), totalled as the log's are
//     (`data_sync_totals`). A log sync asks, as its device call begins,
//     whether a data-file sync is in flight or ended within
//     `kBesideDataSyncNs` before that instant (`DataSyncNear`), and a sync
//     so begun is totalled a second time (`sync_beside_data_totals`). The
//     question is two relaxed loads; it waits for nothing and decides
//     nothing (`docs/rules/rules.md` §3a). A data-file sync that begins
//     between the question and the device call's first instruction is not
//     seen: the statistic's miss. **The answer is kept with the sync's
//     event** (WAL-AF-001-S1, `Event::beside_data`), so a commit that reads
//     the sync that covered it reads whether that sync began beside a data
//     sync (`WalManager::EndCommitWait`), **and each data sync carries the
//     bytes written to the data file since the one before it**
//     (`data_sync_bytes`, by the bucket of the sync's length): what it had
//     to push.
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
    // no count of sessions gives it**: at the 12,000 to 21,000 device writes
    // a second scenario 5's first pass measured, 256 events were written
    // over in 12 to 21 ms (5 to 19 % of the parked commits lost their write,
    // `bench/v3.5.3/results-gc-s2-*`), and at the second pass's 9,800 to
    // 24,400 a second 16,384 are in 0.7 to 1.7 s. A
    // commit that waits longer than that - behind a device sync of a second,
    // which the same cells show - is `unattributed`, never booked from
    // another's event. 512 KiB a ring, on the heap, one stream an instance.
    static constexpr std::uint64_t kEntries = 16'384;

    // **How long after a data-file sync's end a log sync still counts as
    // begun beside it** (GE-S1, H2's "within one long-sync length after one
    // ends"): 16.384 ms, the upper edge of the bucket GC-S2's long syncs
    // fill (8.2 to 16.4 ms, `bench/v3.5.3/results-gc-s2-*`).
    static constexpr sched::MonoTimeNs kBesideDataSyncNs = 16'384'000;

    // Bytes by the bucket of the event's length (`sched::WaitBucketOf`).
    using BytesByBucket = std::array<sched::RelaxedU64, sched::kWaitHistogramBuckets>;

    struct Event {
        std::uint64_t number = 0;  // its place in its ring's order, from 0
        Lsn lsn = 0;  // a write's end (`flushed_lsn` after it), a sync's published point
        sched::MonoTimeNs begin_ns = 0;
        sched::MonoTimeNs end_ns = 0;
        // A sync's: `DataSyncNear`'s answer as its device call began. A
        // write's is always false.
        bool beside_data = false;
    };

    enum class Find : std::uint8_t { kFound, kNotYet, kLost };

    sched::MonoTimeNs Now() const noexcept;
    void SetClockForTest(const sched::Clock* clock) noexcept { clock_ = clock; }

    // One device write of the log's bytes below `to`.
    void NoteWrite(Lsn to, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns) noexcept {
        writes_.Put(to, begin_ns, end_ns, false);
    }
    // One device sync that is about to publish `published` as durable.
    // `beside_data_sync` is `DataSyncNear`'s answer as its device call began.
    void NoteSync(Lsn published, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns,
                  bool beside_data_sync = false) noexcept {
        // Single-writer as `syncs_`' own totals are: the stream notes a
        // sync inside its sync gate.
        if (syncs_.Put(published, begin_ns, end_ns, beside_data_sync) && beside_data_sync) {
            sync_beside_data_totals_.Record(end_ns > begin_ns ? end_ns - begin_ns : 0);
        }
    }

    // One sync of the data file, from the thread that makes it; the data
    // syncer makes them one at a time. `EndDataSync` takes what
    // `BeginDataSync` returned, and the bytes written to the data file since
    // the sync before this one began (WAL-AF-001-S1).
    sched::MonoTimeNs BeginDataSync() noexcept;
    void EndDataSync(sched::MonoTimeNs begin_ns, std::uint64_t bytes = 0) noexcept;
    // Whether a data-file sync is in flight, or ended within
    // `kBesideDataSyncNs` before `now`. Any thread, no latch.
    bool DataSyncNear(sched::MonoTimeNs now) const noexcept;

    // How many events each ring was given a number for: the number the next
    // one takes. A commit reads both as it parks.
    std::uint64_t writes() const noexcept { return writes_.head(); }
    std::uint64_t syncs() const noexcept { return syncs_.head(); }
    // How long the noted device writes and device syncs took, each one once.
    const sched::EventTotals& write_totals() const noexcept { return writes_.totals(); }
    const sched::EventTotals& sync_totals() const noexcept { return syncs_.totals(); }
    const BytesByBucket& write_bytes() const noexcept { return writes_.bytes(); }
    const BytesByBucket& sync_bytes() const noexcept { return syncs_.bytes(); }
    // The data file's syncs, and the log's syncs begun beside one.
    const sched::EventTotals& data_sync_totals() const noexcept { return data_sync_totals_; }
    const BytesByBucket& data_sync_bytes() const noexcept { return data_sync_bytes_; }
    const sched::EventTotals& sync_beside_data_totals() const noexcept {
        return sync_beside_data_totals_;
    }
    // Notes dropped because another was in progress on the same ring.
    std::uint64_t dropped() const noexcept { return writes_.dropped() + syncs_.dropped(); }

    Find FirstWriteAbove(Lsn lsn, std::uint64_t from, Event* out) const noexcept {
        return writes_.FirstAbove(lsn, from, out);
    }
    Find FirstSyncAbove(Lsn lsn, std::uint64_t from, Event* out) const noexcept {
        return syncs_.FirstAbove(lsn, from, out);
    }
    // The sync numbered `number`, where the ring still holds it whole.
    bool SyncNumbered(std::uint64_t number, Event* out) const noexcept {
        return number < syncs_.head() && syncs_.Read(number, out);
    }

private:
    class Ring {
    public:
        // False where the note was dropped.
        bool Put(Lsn lsn, sched::MonoTimeNs begin_ns, sched::MonoTimeNs end_ns,
                 bool beside_data) noexcept;
        Find FirstAbove(Lsn lsn, std::uint64_t from, Event* out) const noexcept;
        // Event `n` as it was noted; false where its slot holds another
        // event, or one being written.
        bool Read(std::uint64_t n, Event* out) const noexcept;
        std::uint64_t head() const noexcept { return head_.load(std::memory_order_acquire); }
        std::uint64_t dropped() const noexcept {
            return dropped_.load(std::memory_order_relaxed);
        }
        const sched::EventTotals& totals() const noexcept { return totals_; }
        const BytesByBucket& bytes() const noexcept { return bytes_; }

    private:
        // `seq` is `2n + 1` while event `n` is being written into the slot
        // and `2n + 2` once it is whole; 0 is a slot never written. **The
        // event's `beside_data` is `end_ns`' top bit** (`kBesideDataBit`): a
        // steady clock's nanoseconds reach it in 292 years, and a fifth
        // word would make the slot 40 bytes and the ring 640 KiB.
        static constexpr std::uint64_t kBesideDataBit = std::uint64_t{1} << 63;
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
        // The highest LSN noted; under `busy_`. Placed beside `head_`, which
        // every note stores, and not at the ring's end: the last word of
        // `writes_` is 8 bytes below `syncs_.slots_` and 16 below
        // `syncs_.head_`, which every commit reads as it parks, and whether
        // those share a cache line is by where the log is placed. The
        // ring's last 64 bytes are `bytes_`' buckets 24 up (16.8 s and
        // over), which no shorter event writes.
        Lsn high_lsn_ = 0;
        sched::EventTotals totals_;  // written under `busy_`
        BytesByBucket bytes_{};      // written under `busy_`
    };

    Ring writes_;
    Ring syncs_;
    sched::EventTotals sync_beside_data_totals_;  // the sync gate's holder's
    // Odd while a data-file sync is in flight; the data syncer's one writer.
    std::atomic<std::uint64_t> data_sync_seq_{0};
    std::atomic<sched::MonoTimeNs> data_sync_ended_ns_{0};
    sched::EventTotals data_sync_totals_;  // the data syncer's one writer
    BytesByBucket data_sync_bytes_{};      // the data syncer's one writer
    const sched::Clock* clock_ = nullptr;  // null: the process's steady clock
};

}  // namespace kds::wal
