#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

#include "kds/base/injected_failure.hpp"
#include "kds/wal/log_device.hpp"

// The simulated LogDevice: the same contract as FileLogDevice, backed by
// heap buffers, with the fault injection a crash-consistency test needs
// (rules.md section 4, wal.md section 16). The split between durable and
// pending bytes is the whole point - Crash() drops exactly what a power
// loss would, which is every write since the last Sync().
//
// The trace makes ordering assertions possible: wal.md section 8 says no
// data page may be written before its log is durable, and proving that
// needs a record of what the device was asked to do and when.

namespace kds::wal {

class MemoryLogDevice final : public LogDevice {
public:
    // `kAdopt` and `kName` (DY): a prepared segment entered into the run,
    // and one a sync named.
    enum class OpKind { kCreate, kWrite, kRead, kSync, kDetach, kReclaim, kAdopt, kName };

    struct TraceEntry {
        OpKind kind;
        std::uint64_t segment_no;
        std::uint64_t offset;
        std::size_t length;
    };

    struct Stats {
        std::uint64_t writes = 0;
        std::uint64_t reads = 0;
        std::uint64_t syncs = 0;
        std::uint64_t segments_created = 0;
        std::uint64_t segments_adopted = 0;  // by AdoptPrepared (DY)
        std::uint64_t segments_named = 0;    // adopted ones a Sync() named
        std::uint64_t segments_removed = 0;  // durably, by ReclaimDetached
        std::uint64_t bytes_written = 0;
        // One-shot injections that actually fired - MemoryPageDevice's
        // counter, for its reason: a driver that arms a fault cannot
        // otherwise tell whether it was consumed (SIM05).
        std::uint64_t injections_fired = 0;
    };

    // `segment_size` must be non-zero; the factory exists because that
    // check makes construction fallible (rules.md section 1).
    static StatusOr<std::unique_ptr<MemoryLogDevice>> Create(
        std::uint64_t segment_size = kDefaultSegmentSize);

    std::uint64_t segment_size() const noexcept override { return segment_size_; }
    std::uint64_t first_segment() const noexcept override {
        std::lock_guard<std::mutex> guard(mutex_);
        return first_;
    }
    std::uint64_t end_segment() const noexcept override {
        std::lock_guard<std::mutex> guard(mutex_);
        return base_.size();
    }



    // A segment created with a header is durable at once, name and header,
    // as `FileLogDevice`'s is; one created without stays the test double it
    // always was, durable at the next Sync(). An armed `FailNextWrite`
    // fails a creation that writes a header, and creates nothing.
    Status CreateSegment(std::uint64_t segment_no,
                         std::span<const std::byte> header = {}) override;

    // ---- A segment entered under no name (DY) ----------------------------
    //
    // `FileLogDevice`'s adoption, modelled: a body asked for with a header
    // is ready at once (there is nothing to zero), `AdoptPrepared` enters it
    // with that header durable **in a file no mount reads**, and the next
    // Sync() that returns OK names it. Until then every crash drops it
    // whole, header and writes: `Crash()` because nothing of it was synced
    // under a name, and `Crash(keep_bytes)` whatever `keep_bytes` is,
    // because a power cut that kept its bytes kept them in a temporary file.
    // **So `Crash(kKeepEverything)` is a process kill**: every write the
    // device was handed survives but those in an unnamed segment.
    void PrepareSegment(std::uint64_t segment_no,
                        std::span<const std::byte> header = {}) override;
    Adoption AdoptPrepared(std::uint64_t segment_no,
                           std::span<const std::byte> header) override;
    // Off, `PrepareSegment` builds nothing, so every roll is a creating one:
    // the device a cell wants when it pins the latched roll. On by default.
    void SetPrepareAhead(bool on);
    // The first adopted segment still unnamed, or `end_segment()`.
    std::uint64_t named_end() const noexcept;
    static constexpr std::uint64_t kKeepEverything = ~std::uint64_t{0};

    // ---- A retired segment's bytes under a later segment (WAL-AB-001) ----
    //
    // `FileLogDevice`'s pool, modelled (`log_device.hpp`, P1 to P8). While
    // a run pools, `ReclaimDetached` keeps the durable bytes of a retired
    // segment **this run created or adopted** (P2), up to
    // `kMaxPooledBodies` of them (P3), and a creation or an adoption that
    // carries a whole header block takes the newest as the new segment's
    // durable base and writes the header over its first block (P5, P6): the
    // segment then reads an earlier segment's bytes wherever its own stream
    // has not written, and a crash that drops an unsynced write brings them
    // back, as a sector not kept holds what was durable there before.
    //
    // **`BeginRun` is the open** (P1): it empties the pool and makes every
    // segment then present one this run did not build, whatever `pool`
    // says. A harness calls it where it opens the log on this device; both
    // crashes do the same, since no run survives one. A device nobody
    // called it on never pools.
    //
    // Not modelled, and planted by hand where a cell needs it: a hole over
    // such bytes (the simulated cut is a suffix), a file the run did not
    // build, a second link and a shared extent, which are the file system's
    // and `FileLogDevice`'s cells.
    void BeginRun(BodyPool pool);
    BodyPoolCounts body_pool() const noexcept override;

    Status WriteAt(std::uint64_t segment_no, std::uint64_t offset,
                   std::span<const std::byte> in) override;
    Status ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                  std::span<std::byte> out) override;
    Status Sync() override;
    // The contract's, and one more refusal: a bound above the durable end
    // (the last Sync()'s, or the last header-bearing creation's).
    // `FileLogDevice` makes a segment's name durable at creation; this
    // device does so for a headerless one only at the next Sync(), so a segment detached
    // before that could be reclaimed and then lost to a crash, leaving a
    // first segment past the end. Recycling detaches only below a durable
    // anchor, which a Sync() already covered, so nothing it does is refused.
    Status DetachBelow(std::uint64_t segment_no) override;
    Status ReclaimDetached() override;
    std::uint64_t segments_removed() const noexcept override {
        std::lock_guard<std::mutex> guard(mutex_);
        return stats_.segments_removed;
    }

    // ---- Fault injection -------------------------------------------------

    // The next matching operation reports `status` and has no effect. Each
    // is one-shot; setting one twice replaces the pending injection. With
    // `skip`, that many matching operations pass first (BS-S3's N-th sweep).
    void FailNextWrite(Status status, std::uint64_t skip = 0);
    void FailNextSync(Status status, std::uint64_t skip = 0);

    // **The power cut inside a naming sync** (DY-R5): the next Sync() that
    // finds an adopted segment unnamed makes every write durable - its
    // `fdatasync`s returned - names the first `names` of the unnamed
    // segments, and loses power: it reports IoError and every later
    // operation fails until a `Crash`. 0 is the cut after the `fdatasync`s
    // and before the first rename; 1 with two unnamed is the cut between
    // two names. One-shot; a Sync() with nothing to name leaves it armed.
    void CutNextNamingSync(std::uint64_t names);

    // The next write transfers only its first `prefix_bytes` bytes and then
    // stops, as an interrupted physical write would, and still reports OK -
    // a torn write is not an error the device knows about, which is why
    // records carry CRCs. 0 means the write is lost entirely.
    void TearNextWrite(std::size_t prefix_bytes);

    // Disarms every pending injection; MemoryPageDevice::ClearInjections'
    // contract verbatim.
    void ClearInjections() noexcept;

    // **No power from now** (BS-S4): every operation fails with no effect,
    // until a `Crash` restores it - `MemoryPageDevice::LosePowerAtWrite`'s
    // partner, for the one cut both devices share.
    void LosePower() noexcept;

    // Discards every write and every segment creation since the last
    // Sync(), modelling power loss - and brings back every segment detached
    // since the last ReclaimDetached(), whose removal never became durable.
    // A file device can bring back any subset of those; this one brings back
    // all of them, which is the subset that leaves the most for a recovery
    // to skip.
    void Crash();

    // **The prefix crash** (H2): keeps the first `keep_bytes` of the
    // unsynced region and drops the rest, in (segment, offset) ascending
    // order - which is append order, so this is a suffix truncation of the
    // log rather than a scatter.
    //
    // `Crash()` models the writes the device never started; this models the
    // one it *interrupted*. The difference is the only way to produce a log
    // whose readable prefix ends **between** two records of one statement,
    // which is the class `sim/faults.hpp` records torn injection as waiting
    // on and the class H1's `kInsert` case lives in - an `UNDO_WRITE`
    // durable while the `HEAP_INSERT` it can undo is not.
    //
    // A partial record at the cut is not an error the device reports: a
    // torn write is what CRCs are for, and recovery's job is to stop there.
    // `keep_bytes` at or above `UnsyncedBytes()` keeps every write below
    // the first unnamed segment - a crash that lost nothing where none is
    // unnamed, and a process kill where one is (DY, above); 0 is `Crash()`.
    void Crash(std::uint64_t keep_bytes);

    // How many unsynced bytes a `Crash(keep_bytes)` would be cutting into,
    // so a caller can choose a cut *inside* the run rather than guess past
    // its end and model nothing. An unnamed segment's bytes are not among
    // them: every crash drops that segment whole, so a cut placed in them
    // is the same cut each time.
    std::uint64_t UnsyncedBytes() const noexcept;

    // ---- Instrumentation -------------------------------------------------

    const Stats& stats() const noexcept { return stats_; }
    const std::vector<TraceEntry>& trace() const noexcept { return trace_; }
    void ClearTrace() noexcept { trace_.clear(); }

private:
    explicit MemoryLogDevice(std::uint64_t segment_size) noexcept : segment_size_(segment_size) {}

    // Segments are sparse maps rather than flat buffers so a 64 MiB
    // default costs nothing until something is actually written.
    using Segment = std::unordered_map<std::uint64_t, std::byte>;

    // Durable base plus un-synced overlay — MemoryPageDevice's shape, for
    // MemoryPageDevice's reason: Sync() merges the overlay into the base,
    // so its cost is proportional to the bytes written *since the last
    // sync*, never to the log's whole history (a deep copy per sync made
    // long drivers quadratic). Crash() drops the overlay and the segments
    // created since the last sync.
    std::uint64_t segment_size_;
    // The one lock a test double takes (log_device.hpp): a shared stream
    // writes under its latch while the writer thread syncs, and the maps
    // below are not safe for that pairing on their own. Uncontended on
    // every single-threaded path, so the simulator's cost is unchanged.
    mutable std::mutex mutex_;
    // Indexed by segment number from 0, the detached ones included: a
    // detached segment's maps are emptied by ReclaimDetached, never erased,
    // so numbering stays the index.
    std::vector<Segment> base_;     // content as of the last Sync()
    std::vector<Segment> pending_;  // writes since; parallel to base_
    // The live run, and what Crash() reverts it to: the end as of the last
    // Sync(), the first as of the last ReclaimDetached(), whose directory
    // sync is what makes a removal stick.
    std::uint64_t first_ = 0;
    std::uint64_t durable_first_ = 0;
    std::uint64_t durable_end_ = 0;

    // **Adopted and unnamed** (DY): segments `[adopted_from_, base_.size())`,
    // or none when it is `kNoneAdopted`. Always a suffix of the run and
    // always at or above `durable_end_`: a creation is refused while one
    // exists, and a Sync() names them all.
    static constexpr std::uint64_t kNoneAdopted = ~std::uint64_t{0};
    std::uint64_t adopted_from_ = kNoneAdopted;
    bool prepare_ahead_ = true;
    std::uint64_t prepared_no_ = kNoneAdopted;  // the body built ahead, or none
    std::vector<std::byte> prepared_header_;
    // Drops every adopted, unnamed segment and the body built ahead: what
    // both crashes do first. Under mutex_.
    void DropUnnamed();

    // The pool (`BeginRun`): retired segments' durable bytes in the order
    // they were pooled; a take pops the back. No page cache is modelled, so
    // the preparer's read (`BodyPoolCounts::read`) is never counted here.
    // Segments below `poolable_from_` were not built by this run (P2).
    bool pool_on_ = false;
    std::deque<Segment> pool_;
    std::uint64_t poolable_from_ = 0;
    BodyPoolCounts pool_counts_;
    // The new segment's durable base: the pool's newest where this run
    // pools and `header` is a whole block, otherwise empty. Under mutex_.
    Segment TakeBody(std::span<const std::byte> header);
    // P1 and P2 at a run's start, the pool's switch left as it is. Under
    // mutex_, after the run's segments are settled.
    void ResetPool();

    InjectedFailure fail_next_write_;
    InjectedFailure fail_next_sync_;
    std::optional<std::size_t> tear_next_write_;
    std::optional<std::uint64_t> cut_naming_sync_;
    bool power_lost_ = false;

    Stats stats_;
    std::vector<TraceEntry> trace_;
};

}  // namespace kds::wal
