#pragma once

#include <cstdint>
#include <span>

#include "kds/base/status.hpp"
#include "kds/wal/record.hpp"

// The log's block-device seam, and the append-only counterpart to
// storage::PageDevice. WAL segments are streams, not randomly-addressed
// pages, so they deliberately do not go through PageStore (wal.md section
// 2): this is the seam WAL owns instead.
//
// Addressing is (segment_no, offset) rather than a flat stream offset,
// because segments are the unit of creation, sealing, archiving, and
// recycling (wal.md sections 4.1 and 11). Converting an LSN to that pair
// is WalStream's arithmetic, not the device's.
//
// Everything crosses this boundary so the whole log is testable under
// deterministic simulation with fault injection (rules.md section 4) -
// MemoryLogDevice is that implementation, and its Crash() is what makes a
// crash-consistency test a unit test.
//
// Durability: a write is not durable until Sync() returns OK. Reads see
// writes immediately whether or not they are durable, exactly like the
// page device - a crash is what separates the two.
//
// Concurrency: one device, one stream. Under an unshared stream every call
// is one core's (rules.md section 3). Under the **shared** stream of AR0 M0
// (wal/stream.hpp) the stream serializes `CreateSegment`/`WriteAt`/`ReadAt`
// with its latch, and a `Sync` may run on another thread **concurrently
// with them** - the writer thread's, or an inline syncer's. An
// implementation must accept that pairing: `FileLogDevice` does by POSIX
// semantics (`pwrite` beside `fdatasync` on one descriptor), and
// `MemoryLogDevice` takes a mutex for it, being a test double.
//
// **Recycling** (BC, `instructions/v3.0.0/workorder-bc-wal-recycling.md`)
// adds two calls, split so the table change and the I/O land on different
// threads (BC-R4, BC-R5):
//
//   - `DetachBelow` changes the table and does no I/O. Its caller
//     serializes it with `CreateSegment`/`WriteAt`/`ReadAt` exactly as those
//     are serialized with each other - the stream latch, or the one thread
//     of an unshared stream - and it may run beside a `Sync`, which keeps
//     every segment it started with until it returns.
//   - `ReclaimDetached` does the I/O - the removal and the directory sync
//     that makes it durable - and may run on any thread, beside any call.
//
// A detached segment is gone from the device's live run `[first_segment(),
// end_segment())` at once, and gone from the medium only once a
// `ReclaimDetached` has returned OK. A crash between the two may leave any
// of them behind; the next open skips them (`FileLogDevice::Open`).
//
// **A segment enters the run in one of two ways** (DY,
// `instructions/v3.5.0/workorder-dy-segment-roll-off-the-latch.md` §7, P0):
//
//   - `CreateSegment` makes it, its header and its name durable before it
//     returns - the roll that holds its caller for that I/O;
//   - `AdoptPrepared` enters a body built ahead with its header, with no
//     I/O, **under no name a mount adopts**. The name is the next `Sync`'s:
//     a sync that began after the adoption makes every prior write durable
//     and then names each adopted segment in ascending order, each name
//     durable before the next is given, and returns OK only after all of it.
//
// So after any crash the run a mount adopts ends at the last *named*
// segment, every segment below it is as durable as its last sync left it,
// and what was written into an adopted, unnamed segment is gone - at a
// power cut and at a process kill alike, since the mount reads no temporary
// name. A caller therefore claims nothing in an adopted segment durable
// before a sync that began after the adoption returned OK.

namespace kds::wal {

// The segment size, a constant and a property of the volume (wal.md section
// 4.1): a segment of another size is refused at open, so changing it is a
// format event. BQ measured that a larger one makes rolls rarer and longer,
// not cheaper (bench/v3.0.0/results-bq-s2-rung1-v2.7.0-909-g4cf30270.md).
inline constexpr std::uint64_t kDefaultSegmentSize = 64ull * 1024 * 1024;

// **Where a creation's time went** (BQ-S1, `workorder-bq-wal-segment-roll.md`
// §1.1 steps d-g), filled by `CreateSegmentTimed`. A device that does not
// split its creation leaves every field 0 and `body` unreported; the stream
// still times the whole call.
enum class BodyOutcome : std::uint8_t {
    kUnreported,  // the device does not say
    kHit,         // the body was built ahead and ready
    kWaited,      // a build ahead was in progress; the creation waited for it
    kInline,      // nothing was built ahead; the creation built the body itself
};
struct SegmentCreateTiming {
    std::uint64_t body_wait_ns = 0;  // waiting for a build ahead in progress
    std::uint64_t body_ns = 0;       // building the body inline
    std::uint64_t header_ns = 0;     // the header's write and its sync
    std::uint64_t rename_ns = 0;     // the temporary name to the final one
    std::uint64_t dir_sync_ns = 0;   // the directory's fsync, its serialization included
    BodyOutcome body = BodyOutcome::kUnreported;
};

// **Where a sync's time went** (BQ-S1, H3): the tail segment's sync apart
// from the rest of the live run's. Zero from a device that does not split.
struct DeviceSyncTiming {
    std::uint64_t tail_ns = 0;
    std::uint64_t rest_ns = 0;
    std::uint32_t segments = 0;  // the live run the sync looked at
    std::uint32_t synced = 0;    // the segments it synced (ET): those written since their last sync
    std::uint32_t named = 0;     // the adopted segments it named (DY)
    std::uint64_t name_ns = 0;   // their renames and directory syncs
};

// **How many adopted segments may wait for a name** (DY-Q7 (a)): an
// adoption that would make one more is refused, so the caller's roll is the
// creating one, whose sync names them all. It bounds the temporary files and
// what a crash between a switch and its sync can take: two segments of log.
inline constexpr std::uint64_t kMaxUnnamedSegments = 2;

// What `AdoptPrepared` answers. Anything but `kEntered` changed nothing and
// leaves the caller the creating roll; the two refusals are told apart so a
// caller can count the rolls the bound cost it (DY-Q7's price).
enum class Adoption : std::uint8_t {
    kEntered,   // the segment is in the live run, under no name yet
    kNotReady,  // no body built ahead with this header is ready
    kAtBound,   // one is, and `kMaxUnnamedSegments` segments already wait for a name
};

class LogDevice {
public:
    virtual ~LogDevice() = default;

    // **Whose log this is** (wal.md §4.1): the superblock's `volume_id`, as
    // the device was opened with it. The stream stamps it into every segment
    // header and every scan refuses a header that carries another -
    // equality, and no value means "any".
    virtual std::uint64_t volume_id() const noexcept { return kUnnamedVolumeId; }

    // **The key a segment about to be created tags its records under**
    // (`RecordKey`). Called by the stream once a creating roll, before it
    // encodes the header; a failure refuses the creation.
    //
    // **A device that stores a real log overrides this with the kernel's
    // random source** (`FileLogDevice`): its keys must be a function of
    // nothing a client can know. The default is a test double's and a
    // simulation's - a fixed sequence, the same for every device, so a
    // simulated log is a function of the simulation's inputs alone.
    virtual StatusOr<RecordKey> DrawRecordKey();

    // Fixed for the life of the device; every segment is exactly this big.
    virtual std::uint64_t segment_size() const noexcept = 0;

    // The live run: segments first_segment()..end_segment()-1 exist, and
    // recovery walks inside it. Equal on an empty device. The first is 0
    // until a segment is detached or a device is opened past recycled ones.
    virtual std::uint64_t first_segment() const noexcept = 0;
    virtual std::uint64_t end_segment() const noexcept = 0;

    // Creates the next segment (segment_no must equal end_segment()),
    // sized at segment_size() and readable as zeroes but for `header`, which
    // is written at offset 0 **as part of the creation**: on success the
    // segment's name and its header are both durable. A failure, or a crash
    // during the call, leaves no segment of that number in the live run.
    // Fails with InvalidArgument for any other number - segments are created
    // in order, never sparsely - **and while an adopted segment waits for
    // its name**: a named segment above an unnamed one is a run with a gap
    // after a crash, so the caller syncs first, as a creating roll does.
    // `header` is never larger than a segment; the stream's is one block.
    virtual Status CreateSegment(std::uint64_t segment_no,
                                 std::span<const std::byte> header = {}) = 0;

    // `CreateSegment`, reporting where its time went (BQ-S1). The default
    // reports nothing; a device that splits its creation overrides it and
    // makes `CreateSegment` the call with the report discarded.
    virtual Status CreateSegmentTimed(std::uint64_t segment_no, std::span<const std::byte> header,
                                      SegmentCreateTiming& /*out*/) {
        return CreateSegment(segment_no, header);
    }

    // **Asks for segment `segment_no`'s body to be built ahead of its
    // creation** (BA-S12, BA-R9's first half): what a creation spends before
    // its header and its name - the reservation and the zeroing - done off
    // the append path, so the roll that later creates the segment does only
    // the rest. Returns at once and does no I/O: the stream asks under its
    // latch. Nothing built ahead is part of the live run, and a crash leaves
    // nothing a mount adopts. **With a `header`, the body is built with it**
    // (DY, P0.1), written at offset 0 and made durable by the builder: such
    // a body is what `AdoptPrepared` can enter, and a creation of the number
    // with the same header writes none. The default builds nothing: a device
    // whose creation costs nothing has nothing to move.
    virtual void PrepareSegment(std::uint64_t /*segment_no*/,
                                std::span<const std::byte> /*header*/ = {}) {}

    // **Enters the body built ahead for `segment_no` into the live run, with
    // no I/O** (DY, P0.2; the two ways above). `kEntered` only when that
    // body is ready and was built with exactly `header`, `segment_no` is
    // `end_segment()`, and fewer than `kMaxUnnamedSegments` adopted segments
    // wait for a name; `end_segment()` is then one higher and the segment is
    // written and read like any other. Any other answer changes nothing, and
    // the caller creates the segment instead. The caller serializes it as it does
    // `CreateSegment`, and calls it only after the write that sealed the
    // segment it leaves has returned: the name a later `Sync` gives rests on
    // that seal being counted by the sync's own pass. The default adopts
    // nothing.
    virtual Adoption AdoptPrepared(std::uint64_t /*segment_no*/,
                                   std::span<const std::byte> /*header*/) {
        return Adoption::kNotReady;
    }

    // Writes into a segment of the live run. Fails with OutOfRange if the
    // segment is not in it or the write would run past its end, IoError on
    // a device failure. Not durable until Sync().
    virtual Status WriteAt(std::uint64_t segment_no, std::uint64_t offset,
                           std::span<const std::byte> in) = 0;

    // Reads back. Bytes never written read as zeroes. Same failure modes.
    virtual Status ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                          std::span<std::byte> out) = 0;

    // Makes every prior write - and the existence of every segment created
    // so far - durable, **and names every segment adopted before the call**
    // (`AdoptPrepared`): after the writes are durable, in ascending order,
    // each name durable before the next is given. It returns OK only after
    // all of that; a failure of any step is the sync's failure. A segment
    // adopted while the call runs may be left for the next one.
    virtual Status Sync() = 0;

    // `Sync`, reporting where its time went (BQ-S1); the same default.
    virtual Status SyncTimed(DeviceSyncTiming& /*out*/) { return Sync(); }

    // Removes segments first_segment()..segment_no-1 from the live run, with
    // no I/O (the concurrency section). `segment_no` may equal
    // first_segment(), which detaches nothing, and may not reach
    // end_segment(): the last segment holds the stream's append point and is
    // never detached. Nor may it pass the first adopted segment still
    // waiting for its name: a detached segment is removed by its name.
    // InvalidArgument otherwise.
    virtual Status DetachBelow(std::uint64_t segment_no) = 0;

    // Removes every detached segment from the medium and makes the removal
    // durable. A segment that could not be removed stays queued for the next
    // call, and the call reports the first failure. Never touches the live run.
    virtual Status ReclaimDetached() = 0;

    // Segments `ReclaimDetached` has durably removed, over the device's life
    // (`SHOW META`'s `wal_segments_removed`, BC-R6). Any thread.
    virtual std::uint64_t segments_removed() const noexcept = 0;

private:
    std::uint64_t default_keys_drawn_ = 0;  // `DrawRecordKey`'s default only
};

// ---- Shared argument validation -----------------------------------------

// Rejects a range outside a segment of the live run `[first, end)`. Shared
// so both implementations answer identically for identical bad arguments.
Status CheckSegmentRange(std::uint64_t segment_no, std::uint64_t offset, std::size_t length,
                         std::uint64_t first, std::uint64_t end, std::uint64_t segment_size);

// `DetachBelow`'s argument check, shared for the same reason.
Status CheckDetachBound(std::uint64_t segment_no, std::uint64_t first, std::uint64_t end);

}  // namespace kds::wal
