#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>

#include "kds/sched/clock.hpp"
#include "kds/wal/record.hpp"

// **When the current segment is sealed for its age** (`wal_seal_interval_s`,
// HA-AA-001-S2; `docs/spec/backup.md` B11a). The archive takes sealed
// segments only, so without a bound a primary that writes little keeps its
// last commits on its own host until 64 MiB are filled.
//
// **Judged by the last commit and not by the last record.** A commit is what
// a loss is counted in; and a seal moves the log's position to a segment
// boundary, which the checkpoint cadence reads as log written, so its next
// run appends records to the new segment. Sealed for those, an instance
// nobody writes to would seal, checkpoint and seal again without end.
//
// Concurrency: none of its own. One caller, core 0's tick, which passes in
// what it read from atomics; nothing on a commit's path knows of it (R7).
namespace kds::wal {

class SealAge {
public:
    enum class Ask : std::uint8_t {
        kNone,
        kPrepare,  // past half the interval: have the next segment's body built
        kSeal,
    };

    // `appended` is the log's append point as the first tick is armed. What
    // the segment holds below it was written under the mount or before it, at
    // a time nobody knows: taken as half the interval old, so that the next
    // segment's body is asked for at once and is there when the seal needs it.
    SealAge(sched::MonoTimeNs interval, sched::MonoTimeNs tick, std::uint64_t segment_size,
            Lsn appended, sched::MonoTimeNs now) noexcept
        : interval_(interval),
          tick_(tick),
          segment_size_(segment_size),
          mount_last_(appended - 1),
          segment_(SegmentHolding(appended)),
          since_(now - std::min(now, interval / 2)),
          last_look_(now) {}

    // One tick. `last_commit` is the newest commit record's LSN, 0 for none
    // since the mount; read it after `appended`, so a commit is never judged
    // against a segment older than its own.
    Ask Look(sched::MonoTimeNs now, Lsn appended, Lsn last_commit) noexcept {
        const std::uint64_t segment = SegmentHolding(appended);
        const sched::MonoTimeNs last_look = std::exchange(last_look_, now);
        if (segment != segment_) {
            segment_ = segment;
            since_ = last_look;
        }
        if (!HoldsAny(std::max(last_commit, mount_last_))) {
            since_ = now;
            return Ask::kNone;
        }
        // Counted from the last look that saw no commit in the segment, and
        // due one tick early, so the seal begins inside the interval.
        if (now + tick_ >= since_ + interval_) return Ask::kSeal;
        return now - since_ >= interval_ / 2 ? Ask::kPrepare : Ask::kNone;
    }

    // The segment the last `Look` judged.
    std::uint64_t segment() const noexcept { return segment_; }

private:
    // An append point on a boundary is the end of the segment a record just
    // filled, not a position in the next, which does not exist yet.
    std::uint64_t SegmentHolding(Lsn appended) const noexcept {
        return (appended - 1) / segment_size_;
    }

    // Whether `lsn` is a record's place in the segment judged, or after it.
    bool HoldsAny(Lsn lsn) const noexcept {
        return lsn >= segment_ * segment_size_ + kSegmentHeaderSize;
    }

    const sched::MonoTimeNs interval_;
    const sched::MonoTimeNs tick_;
    const std::uint64_t segment_size_;
    const Lsn mount_last_;
    std::uint64_t segment_;
    sched::MonoTimeNs since_;  // no commit in the segment is older
    sched::MonoTimeNs last_look_;
};

}  // namespace kds::wal
