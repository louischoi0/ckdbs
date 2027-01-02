#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

#include "kds/base/latch.hpp"
#include "kds/base/status.hpp"
#include "kds/wal/commit_span_log.hpp"
#include "kds/wal/log_device.hpp"
#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

// The WAL stream (wal.md sections 3, 4.1, 6): the layer that turns "append
// this record" into bytes at a place, and the only thing that knows how an
// LSN maps onto a segment file.
//
// ---- Concurrency: one core's stream, or the instance's -------------------
//
// AR0 M0 (`instructions/v3.0.0/workorder-al-m0-single-wal.md`, AL-R1/AL-R2)
// makes this the one stream every core appends to. Opened **unshared** -
// the `cores = 1` path and every in-process test - it is core-local like
// the device under it (rules.md section 3): one thread, no latch taken, and
// the gauges' relaxed atomics compile to the plain moves they replaced.
// Opened **shared**, one latch (`base/latch.hpp`) guards the staging
// state. **Acquisition order: this latch is outermost** - the device's own
// lock is taken under it, and so is `sync_mutex_` by a roll (below); nothing
// else is:
//
//   - `Append`, from any thread: latch; size checks; the roll if the
//     segment is full; encode into the staging buffer; bump the cursor;
//     unlatch. The LSN is fixed under the latch, so a record's address is
//     known before its bytes are visible to anyone else - `StampPageLsn`
//     and the `recLSN` discipline (page.md section 8) are unchanged.
//   - `Seal`, and the flush before a roll, from any thread: the device
//     write happens **under the latch**, and so does the segment roll -
//     which is not
//     microseconds but a device sync of the segment it leaves (through
//     `SyncDevice`, so the seal marker is durable before the next segment
//     exists), then the next segment's `CreateSegment`,
//     whose body (the reservation and the zeroing, or a pooled file's take) the device has usually
//     built ahead since BA-S12 - `Append` asks for it once a segment is half
//     full - so the creation is a header write, its sync, a rename and a
//     directory fsync (`wal/file_log_device.cpp`); without the body built,
//     the creation builds it inline as before. That is why the latch is a
//     mutex and not a spin: a waiter sleeps through a roll instead of
//     burning a core through it. **Priced 2026-10-12, and kept** (BQ,
//     `instructions/v3.0.0/workorder-bq-wal-segment-roll.md` §7;
//     `bench/v3.0.0/results-bq-s1-segment-roll-v2.7.0-909-g4cf30270.md`):
//     at `relaxed` under a bulk writer a roll holds this latch p50 about
//     330 ms, p99 about 790 ms, max 1.2 s, 95 % of it `SyncDevice`
//     waiting out the writer thread's sync in flight; at `group`, about
//     6 ms p50 and 20 ms p99. No rung below the latch's release met BQ's bar
//     (two measured, two bounded out), and
//     releasing it for the roll's I/O is not licensed (BQ-Q5 (b)), so the
//     roll stays latched (wal.md section 6 steps 1 and 5).
//   - **`Flush` writes outside the latch since BA-S12**: it swaps the staged
//     ring for a second buffer under the latch and writes the swapped-out
//     bytes unlatched, one such write in flight at a time. A flush under
//     the latch (the seal before a roll) and a detach wait the one in
//     flight out first, so the device's segment table never changes beside
//     a write and records reach a segment in LSN order. A failed unlatched
//     write stops the stream before it releases its claim, so no flush
//     claimed after it can publish a durable point past the hole.
//   - `Sync`, from any thread: the unlatched flush, the device sync
//     **outside** the latch, and the durable watermark published as a
//     maximum, so two syncers can never pull it back.
//   - **The tried entries** (CZ-S3, `workorder-cz-checkpoint-roll-wait.md`
//     §8.2): `TryAppend`, `TryFlush` and `TryDetachBelow` take the latch with
//     a try and answer "busy" through an out-parameter, with nothing done,
//     when it is held - and the flush and the detach also when another
//     thread's flush is in flight, where their blocking forms spin. Busy is
//     not a Status. A stopped stream answers its stop first. Their one caller
//     is the cadence checkpoint task, which parks on a busy answer instead of
//     sleeping its reactor through a roll (wal.md §6, sched.md §4); every
//     other caller keeps the blocking entries (CZ-R5). Unshared there is no
//     latch and they are the blocking entries.
//   - **The roll flag** (`rolling()`): set under the latch for the length
//     of a roll and cleared by a scope guard on every exit, so it says why
//     the latch is busy. Advisory: a parked task reads it, and its park has a
//     ceiling, so nothing's correctness or liveness rests on it.
//   - **The span log** (`spans()`, GC-S1, `wal/commit_span_log.hpp`): every
//     device write of staged bytes is noted there before `flushed_lsn`
//     moves, and every device sync through the gate - this stream's own
//     `Sync`, a roll's and the writer thread's - inside the gate and so
//     before the syncer moves its durable point, so a commit that reads a
//     watermark moved finds the event that moved it. A statistic: nothing
//     reads it to decide anything. A blocked `WaitOutFlushInFlight` is
//     tallied (`Tally::kWalFlushWaitOut*`), clocked only where it waits.
//   - The gauges (`append_lsn`, `flushed_lsn`, `durable_lsn`, `ring_used`,
//     `sealed`) are relaxed atomics: written under the latch, readable
//     from any thread without it as the instantaneous values they are.
//     Each is read alone; no caller combines two to decide anything a
//     result rests on. `GatherLook` and the drain compare the appended and
//     the durable mark, where a torn pair costs one look or one drain.
//
// A device under a shared stream must accept `WriteAt`/`CreateSegment` on
// one thread while `Sync` runs on another (log_device.hpp). **`Sync`'s
// correctness rests on that device syncing every open segment, not only
// the newest**: a roll can land between this stream capturing its flushed
// watermark and the device sync it then performs, so a sync narrowed to
// the tail segment would leave the captured range uncovered. Both
// implementations say so where they implement it.
//
// ---- LSN arithmetic ------------------------------------------------------
//
// An LSN is a byte offset into the stream, counted across segments
// including their headers:
//
//     segment_no = lsn / segment_size
//     offset     = lsn % segment_size
//
// Offset 0 of every segment is its 4 KiB header block, so a valid record
// LSN always has `offset >= kSegmentHeaderSize` and the first record of
// segment N sits at `N * segment_size + kSegmentHeaderSize`. LSN 0 is the
// first segment's header, which is why no record ever has LSN 0 and why
// page_lsn 0 keeps meaning "never logged" (record.hpp).
//
// Plain division rather than shift/mask: the segment size is the device's
// parameter (64 MiB on every volume, a constant of the format, wal.md
// section 4.1), and a power-of-two requirement here would quietly decide
// what any later size may be. One divide per append is nothing next to the memcpy.
//
// ---- The ring ------------------------------------------------------------
//
// The ring of wal.md section 6 is a preallocated linear staging buffer:
// append is a memcpy plus a cursor bump, and Flush() hands the whole staged
// range to the device in one write and resets the cursor. It is not
// circular: a flush in flight writes the *other* buffer (`flush_buf_`,
// BA-S12), so appenders stage into a fresh linear ring while it runs.
//
// **Fail-stop** (operator, 2026-10-07): a device write this stream issues
// that fails - a flush of the staged bytes, or a roll's segment creation or
// header - stops the stream for good, and so does a failed device sync,
// here or on the writer thread (operator, 2026-10-07, the same day): a
// retried fsync can report success over pages a failed one dropped. Every later `Append`, `Flush`, `Seal`
// and `Sync`, on every core, is refused with the stopped status, and only a
// restart, whose recovery replays the durable prefix, brings writes back.
// The reason is the write path's order: a page is mutated under its hold and
// its record appended after, so an append that fails leaves a mutation no
// record describes, and a rollback's compensation logged after it would
// describe a change redo never saw (`workorder-bc-wal-recycling.md` §6,
// BC-S4). Stopping refuses that compensation with every other record; the
// next mount's undo retires the placement from its durable undo record, the
// case recovery already serves. A full ring is not a device write and does
// not stop the stream.
//
// Backpressure is a Status, not a suspension: a full ring fails the append
// with OutOfSpace and the caller (`WalManager::Append`) drains and retries,
// bounded; wal.md section 6-4's suspension is not built.
//
// ---- What this layer does not do ----------------------------------------
//
// Durability classes, group commit, and the commit-ack wait (wal.md
// sections 1 and 6-3) are transaction-layer policy on top of Sync() and
// durable_lsn(); checkpointing and recovery are their own subsystems. This
// file only guarantees that a record handed to Append() is placed at the
// LSN it returns, and that durable_lsn() never claims more than the device
// has actually synced.

namespace kds::wal {

// Default ring capacity - a parameter with a default, never a constant
// anything may depend on. Must be at least kMinRingCapacity so a record of
// any legal size can be staged.
inline constexpr std::size_t kDefaultRingCapacity = 1024 * 1024;

// The largest BTREE_SPLIT record: 32 + 8 + 34 x 8,200 = 278,840 bytes, a
// multiple of the record alignment.
inline constexpr std::size_t kLargestSplitRecord =
    kRecordHeaderSize + BtreeSplitSize(kMaxBtreeSplitPages);

// Smallest ring and smallest segment a stream will open with. A record has
// to fit both whole - oversized payloads are a design error, not a spanning
// case (wal.md section 4.1) - and a split's record is appended after its
// pages changed, where a refusal would leave them changed with no record
// behind them. Both floors therefore hold the largest split, so `Append`'s
// size refusals never meet one: 512 KiB is the power of two above 278,840
// bytes, and a segment's header block (4 KiB) still leaves room for it.
inline constexpr std::size_t kMinRingCapacity = 512 * 1024;
inline constexpr std::uint64_t kMinSegmentSize = 512 * 1024;
static_assert(kMinRingCapacity >= kLargestSplitRecord);
static_assert(kMinSegmentSize - kSegmentHeaderSize >= kLargestSplitRecord);
static_assert(kDefaultRingCapacity >= kMinRingCapacity);
static_assert(kDefaultSegmentSize >= kMinSegmentSize);

// **One roll, timed** (BQ-S1, `instructions/v3.0.0/workorder-bq-wal-segment-roll.md`
// §1.1): what a roll's hold of the stream latch was spent on, step by step.
// Filled under the latch by the roller; times are steady-clock nanoseconds,
// `start_ns`/`end_ns` since that clock's epoch so they line up with a
// driver's `CLOCK_MONOTONIC` stamps.
struct RollRecord {
    std::uint64_t segment_no = 0;  // the segment the roll created
    std::uint32_t core = 0;        // the rolling thread's core
    std::uint64_t start_ns = 0;
    std::uint64_t end_ns = 0;
    std::uint64_t seal_ns = 0;       // a. the seal and its flush
    std::uint64_t flush_ns = 0;      // b. the roll's own flush
    std::uint64_t sync_gate_ns = 0;  // c. waiting out a sync in flight
    std::uint64_t sync_ns = 0;       // c. its own device sync
    DeviceSyncTiming sync;           // c. that sync, split
    // c. the syncs that finished while it waited at the gate, summed, and
    // how many: a sync already in flight when the wait began counts whole
    // (H3).
    DeviceSyncTiming waited_sync;
    std::uint32_t waited_syncs = 0;
    std::uint64_t create_ns = 0;     // d-g. the whole creation
    SegmentCreateTiming create;      // d-g. split, where the device reports it
    std::uint64_t hold_ns() const noexcept { return end_ns - start_ns; }
};

// The instance's running roll totals, one counter per field, which `SHOW
// META` prints under these names on every core (BQ-Q3 (a)). A name ending
// `_us` is kept in nanoseconds and printed in microseconds.
enum class RollStat : std::uint8_t {
    kRolls,
    kHoldNs,
    kHoldMaxNs,
    kSealNs,
    kFlushNs,
    kSyncGateNs,
    kSyncNs,
    kSyncTailNs,
    kSyncRestNs,
    kSyncSegments,
    kSyncSegmentsMax,
    kCreateNs,
    kBodyWaitNs,
    kBodyNs,
    kHeaderNs,
    kRenameNs,
    kDirSyncNs,
    kBodyHit,
    kBodyWaited,
    kBodyInline,
    kCount,
};
inline constexpr std::size_t kRollStatCount = static_cast<std::size_t>(RollStat::kCount);
inline constexpr std::array<const char*, kRollStatCount> kRollStatNames = {
    "wal_rolls",          "wal_roll_hold_us",      "wal_roll_hold_max_us",
    "wal_roll_seal_us",   "wal_roll_flush_us",     "wal_roll_sync_gate_us",
    "wal_roll_sync_us",   "wal_roll_sync_tail_us", "wal_roll_sync_rest_us",
    "wal_roll_sync_segments", "wal_roll_sync_segments_max",
    "wal_roll_create_us", "wal_roll_body_wait_us", "wal_roll_body_us",
    "wal_roll_header_us", "wal_roll_rename_us",    "wal_roll_dirsync_us",
    "wal_roll_body_hit",  "wal_roll_body_waited",  "wal_roll_body_inline",
};
static_assert(kRollStatNames.back() != nullptr, "a RollStat without a name");

class WalStream {
public:
    // Neither copyable nor movable, and stated rather than inherited: the
    // latch pointer points into this object, so a move would leave it
    // aimed at the moved-from one.
    WalStream(const WalStream&) = delete;
    WalStream& operator=(const WalStream&) = delete;
    WalStream(WalStream&&) = delete;
    WalStream& operator=(WalStream&&) = delete;

    // Opens the stream on `device`, which must outlive it.
    //
    // An empty device is a fresh stream: segment 0 is created and its
    // header written. Otherwise the last segment is scanned for the durable
    // end and appending resumes there - the same forward walk recovery
    // does, stopping at the first record that does not decode (wal.md
    // section 4.2). An unsealed tail's bytes past that record's header are
    // zeroed, and the device is synced before durable_lsn() claims what the
    // scan found: a killed process's writes may be in the OS cache only. A
    // refused sync, write or read refuses the open. A segment header that
    // does not match this stream (magic, format version, core_id,
    // segment_no, start_lsn) is Corruption rather than something to append
    // past.
    //
    // `shared` arms the latch (the concurrency section above). Off, the
    // stream is one thread's and the latch is never touched.
    static StatusOr<std::unique_ptr<WalStream>> Open(
        LogDevice* device, std::uint32_t core_id = 0,
        std::size_t ring_capacity = kDefaultRingCapacity, bool shared = false);

    std::uint32_t core_id() const noexcept { return core_id_; }
    std::uint64_t segment_size() const noexcept { return segment_size_; }
    bool shared() const noexcept { return latch_ != nullptr; }

    // Bytes of a segment a record can actually occupy: everything after the
    // header block. No record may exceed this, since records never span
    // segments.
    std::uint64_t usable_segment_bytes() const noexcept {
        return segment_size_ - kSegmentHeaderSize;
    }

    // LSN the next appended record will be stamped with - unless the
    // current segment is sealed, in which case the next append rolls and
    // the LSN jumps to the next segment's first record. `sealed()` says
    // which.
    Lsn append_lsn() const noexcept { return append_lsn_.load(std::memory_order_relaxed); }

    // Everything below this has been handed to the device; everything below
    // durable_lsn() has been synced by it. The gap between them is exactly
    // what a crash would lose.
    Lsn flushed_lsn() const noexcept { return flushed_lsn_.load(std::memory_order_acquire); }
    Lsn durable_lsn() const noexcept { return durable_lsn_.load(std::memory_order_acquire); }

    bool sealed() const noexcept { return sealed_.load(std::memory_order_relaxed); }

    // Fail-stop (above): true once a device write this stream issued failed.
    bool stopped() const noexcept { return stopped_.load(std::memory_order_acquire); }

    // **The one device sync** (fsync's fail-stop). Every syncer of this log
    // - its own `Sync`, the writer thread for the peers and the loss-window
    // tick, and a roll (under the latch, `StartSegment`) - syncs through here, one at a time under
    // `sync_mutex_`, refusing once stopped and stopping on a failure before
    // the mutex is released. One at a time is what makes the stop hold: two
    // overlapping fsyncs on one descriptor can hand the error to one caller
    // and OK to the other, and a sync that started after a failure can
    // report OK over pages the failure dropped. The cost is a sync waiting
    // out one already in flight - for a roll, with every appender behind
    // it. Any thread; takes no stream latch itself.
    //
    // A roll passes its record, which takes the gate's wait, its own sync's
    // time and split, and - when it waited - the split of the sync it waited
    // out (BQ-S1).
    //
    // `publishing` is the point the caller will publish as durable if this
    // returns OK: a sync that succeeded is noted in the span log with it,
    // from this call to the device's answer, before the gate is released
    // (GC-S1, `wal/commit_span_log.hpp`). The gate reads it for nothing
    // else.
    Status SyncDevice(Lsn publishing, RollRecord* roll = nullptr);

    // **What the device syncs covered** (BQ-S1; `synced` since ET): every
    // sync's count, its tail and rest time, the live segments it looked at
    // and the ones it synced, totalled over the stream's life. Any thread,
    // no lock (`sync_totals_`).
    struct SyncTotals {
        std::uint64_t syncs = 0;
        std::uint64_t tail_ns = 0;
        std::uint64_t rest_ns = 0;
        std::uint64_t segments = 0;
        std::uint64_t synced = 0;
    };
    SyncTotals ReadSyncTotals() const noexcept;

    // Stops the stream (above) and returns the refusal naming `cause`. The
    // stream's own failed writes call it, and so does the manager's ring-full
    // refusal once its bounded drains are spent (`WalManager::Append`): that
    // record was refused all the same, after a mutation it may describe.
    // Any thread; the flag is the only state, and it is atomic.
    Status FailStop(const Status& cause);
    std::size_t ring_used() const noexcept { return ring_used_.load(std::memory_order_relaxed); }
    std::size_t ring_capacity() const noexcept { return ring_capacity_; }
    std::size_t ring_free() const noexcept { return ring_capacity_ - ring_used(); }

    // When this log's writes and syncs happened (the concurrency section).
    CommitSpanLog& spans() noexcept { return spans_; }
    const CommitSpanLog& spans() const noexcept { return spans_; }

    // The device under this stream, for the one caller that has to reach it
    // past the stream: the WAL writer thread syncs the device while this
    // stream keeps staging and writing (wal/writer.hpp). It is deliberately
    // not an owning handle - the device outlives both.
    LogDevice* device() const noexcept { return device_; }

    // Stages one record and returns the LSN it was placed at.
    //
    // Rolls to a new segment first if the record does not fit the current
    // one: the tail is sealed with a PAD marker, the ring is drained, and
    // the next segment is created and headered. That roll is the one path
    // on which Append does I/O.
    //
    // Fails with InvalidArgument for a record larger than the ring or than
    // a whole segment's usable space, and with OutOfSpace when the ring is
    // full - the caller drains and retries.
    //
    // When the call rolled and `rolled` is given, the roll's record is
    // copied there (BQ-S1); a call that did not roll leaves it untouched.
    StatusOr<Lsn> Append(const RecordSpec& spec, std::span<const std::byte> payload = {},
                         RollRecord* rolled = nullptr);

    // `Append` with the latch tried (the concurrency section): held, `*busy`
    // is set and `kNoLsn` returned with nothing staged. Taken, it is
    // `Append` - a record that does not fit rolls on this thread (CZ-Q19).
    StatusOr<Lsn> TryAppend(const RecordSpec& spec, std::span<const std::byte> payload,
                            bool* busy, RollRecord* rolled = nullptr);

    // A roll holds the latch now (the concurrency section). Any thread.
    bool rolling() const noexcept { return rolling_.load(std::memory_order_acquire); }

    // **Whether an update's record may be appended in its delta form**
    // (`RecordType::kDeltaUpdateRow`; the setting `wal_update_delta`). The
    // stream's, because the stream is the instance's and every core's
    // manager appends through it; set once at the mount, before any append,
    // and read by `WalManager::AppendRow`. Off, no manager writes the kind;
    // every reader reads it either way.
    void SetUpdateDelta(bool on) noexcept { update_delta_.store(on, std::memory_order_relaxed); }
    bool update_delta() const noexcept { return update_delta_.load(std::memory_order_relaxed); }
    // Test seam: the flag set with no roll behind it, to prove a park does
    // not rest on it (CZ-S3 test 7).
    void SetRollingForTest(bool on) noexcept { rolling_.store(on, std::memory_order_release); }

    // The roll totals (`RollStat`). Any thread: written by one roller at a
    // time, under the latch, and read as a statistic without a fence.
    std::uint64_t roll_stat(RollStat stat) const noexcept {
        return roll_stats_[static_cast<std::size_t>(stat)].load(std::memory_order_relaxed);
    }

    // Append, then Seal, in **one hold of the latch** (BR-S2): nothing
    // another core appends can land between the record and the seal, so the
    // record's end is where the segment - and a scan of it - ends. A
    // backup's BACKUP_END, so its stop is exactly where its log ends.
    StatusOr<Lsn> AppendAndSeal(const RecordSpec& spec, std::span<const std::byte> payload,
                                RollRecord* rolled = nullptr);

    // Writes the staged bytes to the device. Not durable until Sync().
    Status Flush();
    // `Flush` with the latch tried, and busy too when another thread's flush
    // is in flight: `*busy` set and nothing written. Otherwise `Flush`.
    Status TryFlush(bool* busy);

    // Flush() plus a device sync; advances durable_lsn() to what that flush
    // had handed over, only if the device reports success, so a failed
    // sync never moves the durable point.
    Status Sync();

    // Seals the current segment with a PAD marker and drains the ring, so
    // nothing more is ever written to it. The next Append rolls. Sealing an
    // already-sealed stream is a no-op. The tests' door to `SealLocked`: the
    // server seals through a roll or `SealAndRoll`.
    Status Seal();

    // **Seals segment `segment_no` and creates the next in one hold**
    // (HA-AA-001-S2): the roll an append that did not fit would make, asked
    // for by the segment's age (`wal/seal_age.hpp`). The next segment is
    // created here and not left to the next append, because the archive takes
    // a segment once the durable point is past it, and on an instance gone
    // quiet no append comes. Nothing is done where the log has already left
    // `segment_no`. `rolled` as `Append`'s.
    Status SealAndRoll(std::uint64_t segment_no, RollRecord* rolled = nullptr);
    // Asks for the body of the segment after `segment_no` ahead of that, as
    // an append past half a segment does; nothing where the log has left it.
    void PrepareNext(std::uint64_t segment_no);

    // Detaches every segment wholly below `lsn` from the device's live run
    // (BC-R4): under the latch, which is what serializes the table change
    // with the stream's own `WriteAt`/`ReadAt`/`CreateSegment`, and with no
    // I/O. Never reaches the segment holding the append point, whatever
    // `lsn` says. The caller passes a durable redo start (BC-R1); the files
    // go at the device's next `ReclaimDetached`.
    Status DetachBelow(Lsn lsn);
    // `DetachBelow` with the latch tried, and busy too when a flush is in
    // flight: `*busy` set and nothing detached. A detach is cumulative, so
    // the next one covers what this skipped.
    Status TryDetachBelow(Lsn lsn, bool* busy);

private:
    WalStream(LogDevice* device, std::uint32_t core_id, std::size_t ring_capacity, bool shared);

    std::uint64_t SegmentOf(Lsn lsn) const noexcept { return lsn / segment_size_; }
    std::uint64_t OffsetOf(Lsn lsn) const noexcept { return lsn % segment_size_; }

    // Bytes left in the current segment after append_lsn_.
    //
    // An offset of exactly 0 is **one past the end of a segment an append
    // just filled**, never a position inside one - every segment opens
    // with its header block. Answering a full segment there skipped the
    // roll and wedged every later Flush (found by the bulk-insert bench).
    std::uint64_t SegmentRemaining() const noexcept {
        const std::uint64_t offset = OffsetOf(append_lsn());
        return offset == 0 ? 0 : segment_size_ - offset;
    }

    // **Every private method below runs with the latch already held**; the
    // public entries take it. The latch is not recursive, so a private
    // method must never call a public one - which is why the roll on
    // Append's path reaches the flush and the seal through the two
    // `*Locked` names rather than through `Flush()` and `Seal()`.
    // (`ScanTail` and the first `StartSegment` run from `Open`, where
    // nothing else holds the stream yet.)
    Status StartSegment(std::uint64_t segment_no, RollRecord* roll = nullptr);
    Status Roll(RollRecord* roll);
    Status FlushLocked();
    // Adds a finished roll to the totals and remembers its window (BQ-S1).
    void RecordRoll(const RollRecord& roll) noexcept;
    // Charges the part of a `waited_ns` stream-latch wait, just ended, that
    // the last roll's hold covered to this core's `kWalRollBlocked*` tallies.
    void ChargeRollOverlap(std::uint64_t waited_ns) const noexcept;
    // **Every public entry's hold of the stream latch** (BQ-S1): the latch,
    // and the roll-covered part of its wait charged once it is held.
    class StreamLatchHold {
    public:
        explicit StreamLatchHold(const WalStream& stream) noexcept
            : guard_(stream.latch_, &waited_) {
            stream.ChargeRollOverlap(waited_);
        }

    private:
        std::uint64_t waited_ = 0;  // before `guard_`, which writes it
        LatchGuard guard_;
    };
    // Yield-spins until no unlatched flush is in flight; that write needs no
    // latch to finish, so a caller may hold it. A call that found one in
    // flight is tallied with the time it spun (`Tally::kWalFlushWaitOuts`).
    void WaitOutFlushInFlight() const noexcept;
    Status SealLocked();
    // The seal and the roll after it, timed: an append's that does not fit,
    // and `SealAndRoll`'s.
    Status SealAndRollLocked(RollRecord* rolled);
    // Has the device build the segment after `segment_no`, once a segment.
    void PrepareNextLocked(std::uint64_t segment_no);
    // Whether `segment_no` is the last segment. An append point on a
    // boundary is still the end of the segment below it (`SegmentRemaining`).
    bool AppendingTo(std::uint64_t segment_no) const noexcept {
        return SegmentOf(append_lsn() - 1) == segment_no;
    }
    // `DetachBelow`'s body, under the latch, no flush in flight.
    Status DetachLocked(Lsn lsn);
    // One attempt at `Flush`: `*again` is set, with nothing written, when
    // the latch was tried and held (`tried`) or another flush is in flight.
    Status FlushAttempt(bool tried, bool* again);
    // Append's body, under the latch the caller holds.
    StatusOr<Lsn> AppendLocked(const RecordSpec& spec, std::span<const std::byte> payload,
                               RollRecord* rolled);
    // Walks segment `segment_no` forward and leaves append_lsn_ at its
    // durable end, or seals it if a PAD marker is found, scrubbing an
    // unsealed tail (`ScrubTail`). Open() only.
    Status ScanTail(std::uint64_t segment_no);
    // Zeroes an unsealed segment's bytes from one record header past the
    // scan's end to the segment's end - on a pooled body, an earlier
    // segment's bytes, so the whole tail and not a block or two: `past_end` is the scan's own buffer
    // from `offset` in segment `segment_no` (`TailVisitor`), and only the
    // blocks from the first non-zero one to the last are written. Open()
    // only, before its sync.
    Status ScrubTail(std::uint64_t segment_no, std::uint64_t offset,
                     std::span<const std::byte> past_end);
    // Moves the durable watermark forward to `lsn`, never back: a plain
    // store unshared, a compare-exchange maximum shared.
    void PublishDurable(Lsn lsn) noexcept;
    // What every call after the stop is refused with.
    static Status StoppedStatus();

    LogDevice* device_;
    std::uint32_t core_id_;
    std::uint64_t segment_size_ = 0;

    // **The flush writes outside the latch** (BA-S12, BA-R9's first half).
    // `Flush` swaps the staged ring for `flush_buf_` under the latch and
    // writes the swapped-out bytes with the latch released, so appenders
    // keep encoding into the fresh ring across the `pwrite`. One such flush
    // is in flight at a time (`flush_in_flight_`, claimed under the latch);
    // a flush under the latch - the seal before a roll - waits it out first,
    // which needs no latch to finish, so records reach the segment in LSN
    // order. Both buffers are `ring_capacity_` bytes and are only ever
    // swapped, never resized.
    std::size_t ring_capacity_ = 0;
    std::vector<std::byte> ring_;
    std::vector<std::byte> flush_buf_;
    std::atomic<bool> flush_in_flight_{false};
    // Stored by every append; the watermarks and flags after them are what
    // parked commits poll with no latch, so they are a line of their own.
    alignas(64) std::atomic<std::size_t> ring_used_{0};
    std::atomic<Lsn> append_lsn_{0};

    alignas(64) std::atomic<Lsn> flushed_lsn_{0};
    std::atomic<Lsn> durable_lsn_{0};
    std::atomic<bool> sealed_{false};
    std::atomic<bool> stopped_{false};
    std::atomic<bool> rolling_{false};  // `rolling()`
    std::atomic<bool> update_delta_{false};  // `SetUpdateDelta`
    // Serializes `SyncDevice`, held across the device sync only. Taken
    // under the stream latch by a roll (`StartSegment`), and with no latch
    // by `Sync` and the writer thread; nothing holding it takes the latch,
    // so the order is latch -> sync_mutex_ -> the device's `segments_mutex_`
    // (`FileLogDevice::Sync` copies its segment records).
    alignas(64) Latch sync_mutex_{LatchKind::kWalSyncGate};

    // `latch_` points at `latch_storage_` when shared and is null when not
    // (spin_latch.hpp: a null guard costs one branch and no atomic).
    alignas(64) Latch latch_storage_{LatchKind::kWalStream};
    Latch* latch_ = nullptr;

    // Preallocated so writing a segment header never allocates.
    std::vector<std::byte> header_block_;
    // **The key of the segment the append point is in** (`RecordKey`): drawn
    // from the device by the roll that creates the segment, or read from the
    // last segment's header by `Open`'s scan. Written and read under the
    // stream's latch, like the append point.
    RecordKey record_key_;

    // The segment whose body `Append` last asked the device to build ahead
    // (BA-S12). Under the latch.
    std::uint64_t prepare_asked_ = 0;

    // **BQ-S1's roll instruments.** The totals are written by the roller
    // alone (under the latch, or by the stream's one thread unshared), as a
    // load and a store; `last_roll_*` is the last roll's window, read under
    // the latch by a waiter that has just acquired it.
    std::array<std::atomic<std::uint64_t>, kRollStatCount> roll_stats_{};
    std::uint64_t last_roll_start_ns_ = 0;
    std::uint64_t last_roll_end_ns_ = 0;
    // **Every device sync's running totals**: written by the gate's holder
    // alone, as a load and a store, and read by anyone with no lock - a
    // roll before and after its gate wait, so it can tell what finished
    // while it waited, and `SHOW META` (ET-Q3). A read outside the gate may
    // see a sync in flight half added (`rules.md` §3a: a row of counters
    // may differ by an event in flight); a roll's read after it holds the
    // gate sees none in flight.
    struct SyncCounters {
        std::atomic<std::uint64_t> syncs{0};
        std::atomic<std::uint64_t> tail_ns{0};
        std::atomic<std::uint64_t> rest_ns{0};
        std::atomic<std::uint64_t> segments{0};
        std::atomic<std::uint64_t> synced{0};
    };
    SyncCounters sync_totals_;

    CommitSpanLog spans_;
};

}  // namespace kds::wal
