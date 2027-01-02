#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "kds/base/file_descriptor.hpp"
#include "kds/wal/log_device.hpp"

// The on-disk LogDevice: one file per segment, in a directory of their
// own, named
//
//   <dir>/wal-<core_id>-<segment_no>.log
//
// One file per segment rather than one growing file, because sealing,
// archiving, and recycling are all whole-segment operations (wal.md
// sections 4.1, 11, 13) - "archive a segment" is then a file copy and
// "recycle" is a rename or unlink, with no hole-punching.
//
// Segment files are created at full size - posix_fallocate for the space
// promise, then zero-filled and fsynced - so a later append cannot fail for
// lack of space after the record it belongs to was already accepted, and so
// the commit path never writes into an unwritten extent, whose conversion
// is a journal transaction inside the commit's fsync (measured ~950us
// against ~2,100us per flush). Creation therefore costs one sequential
// segment-sized write, and every commit-path Sync() is data-only fdatasync.
// **Or it costs a rename**: a device opened to pool (`BodyPool`) keeps up to
// its bound of retired segments' files (`kMaxPooledBodies` by default,
// `SetMaxPooledBodies`) and hands one to the next
// body's build, full size, every extent written and none shared - the same
// two promises, with an earlier segment's bytes where the zeroes were
// (`log_device.hpp`, P1 to P8).
//
// pwrite/pread rather than seek+write: no shared file offset means no
// hidden state between calls, matching FilePageDevice.
//
// O_DIRECT is not enabled, as for FilePageDevice: it is bound up with the
// open I/O backend decision (wal.md section 2) and would impose alignment
// requirements on the ring buffer that nothing satisfies.
//
// Concurrency: one device per stream, and the stream is either one core's
// or the instance's (`wal/stream.hpp`, `wal/log_device.hpp`'s contract).
// `CreateSegment` and `DetachBelow` change `segments_` under
// `segments_mutex_`, while `Sync` copies the segment records under the same lock
// and does its `fdatasync`s outside it. The unlocked reads in
// `WriteAt`/`ReadAt` are safe because the contract serializes every one of
// them against both table changes - the stream's latch, or its one thread.
// **A flush's `WriteAt` runs outside the latch since BA-S12**, and stays
// serialized all the same: the stream claims it under the latch, and a roll
// or a detach waits a claimed write out before it changes the table
// (`WalStream::WaitOutFlushInFlight`). The preparer thread reads the table
// under `segments_mutex_`. **An adoption (`AdoptPrepared`, DY) is a table
// change like a creation**, serialized the same way and made under
// `prepare_mutex_` and `segments_mutex_`; **the naming of an adopted segment
// is a sync's** (`SyncTimed`), one sync's at a time under `name_mutex_`, and
// it changes `named_end_` under `segments_mutex_` and nothing a `WriteAt`
// reads.
// Concurrent `pwrite` and `fdatasync` on one descriptor need no lock at all
// (the note beside the mutex below).
// **The pool's list, its serial and its counts are under `segments_mutex_`**;
// a reclaim's renames and a take's rename are made outside it, a reclaim's
// under `reclaim_mutex_` and a take's under `prepare_mutex_`. A file is on
// the list only between the directory sync that pooled it and the take that
// pops it, so no two threads ever name one pool file.
//
// **A descriptor outlives every `Sync` that copied it** (BC-R4). The table
// holds each one by `shared_ptr`, and so does a `Sync`'s copy, so a segment
// detached while a sync is in flight is closed when that sync lets go of
// it - never under it, where its number could already name another file.
// The cost moves with it: the filesystem frees an unlinked segment's blocks
// at the last `close`, which can then be a syncing thread's.

namespace kds::wal {

class FileLogDevice final : public LogDevice {
public:
    // Opens `dir` (creating it if absent) and adopts the segments for
    // `core_id` from `first_needed` up, which is how recovery finds the
    // stream. `first_needed` is the segment holding the mount anchor's redo
    // start (BC-R3), 0 when nothing has been recycled past:
    //
    //   - a segment below it is **neither opened nor deleted**. It is a
    //     leftover of a removal a crash interrupted, gaps among them are
    //     expected, and it is queued for the next `ReclaimDetached` - after
    //     the mount has succeeded, so a refused mount leaves its log whole;
    //   - every segment from it to the highest present must exist, and a gap
    //     is Corruption, since segments are created in order;
    //   - none at or above it, when it is above 0, is Corruption: the anchor
    //     names a log that is not there.
    //
    // A segment file whose size is not exactly `segment_size` is Corruption
    // rather than silently accepted.
    //
    // **`volume_id` is whose log this is** (`LogDevice::volume_id`): the
    // superblock's at a mount, the manifest's where a backup is read. First
    // and without a default, so that no caller opens a real log under no
    // identity by leaving it out.
    //
    // **Every pool file found is unlinked, and the directory synced, before
    // a successful open returns** (P1), whatever `pool` says; an open
    // refused before those removals leaves the directory as it found it.
    static StatusOr<std::unique_ptr<FileLogDevice>> Open(
        std::uint64_t volume_id, const std::string& dir, std::uint32_t core_id = 0,
        std::uint64_t segment_size = kDefaultSegmentSize, std::uint64_t first_needed = 0,
        BodyPool pool = BodyPool::kOff);

    // The same run, **for reading only** (BR's backup check): no directory is
    // created, every segment is opened `O_RDONLY`, and a creation or a write
    // is refused - so a backup on read-only media can be scanned. A pool
    // file found is left where it is.
    static StatusOr<std::unique_ptr<FileLogDevice>> OpenReadOnly(
        std::uint64_t volume_id, const std::string& dir, std::uint32_t core_id,
        std::uint64_t segment_size, std::uint64_t first_needed);

    std::uint64_t volume_id() const noexcept override { return volume_id_; }

    // **From the kernel** (`getrandom`), never the default's sequence: the
    // key of a real log is a function of nothing a client can know (wal.md
    // §4.2). A failed or short read is `IoError` and no key.
    StatusOr<RecordKey> DrawRecordKey() override;

    std::uint64_t segment_size() const noexcept override { return segment_size_; }
    std::uint64_t first_segment() const noexcept override {
        return first_.load(std::memory_order_acquire);
    }
    // Unlocked, under the contract's serialization: only the stream's own
    // calls read the run's end, and they never run beside a table change.
    std::uint64_t end_segment() const noexcept override {
        return first_segment() + segments_.size();
    }

    std::uint32_t core_id() const noexcept { return core_id_; }

    // **The archive's hold on the reclaim** (BR-S4): a detached segment at or
    // above `segment_no` is kept queued, not unlinked, until the archiver has
    // it. `kNoHold` (the default) holds nothing.
    static constexpr std::uint64_t kNoHold = ~std::uint64_t{0};
    void HoldDetachedFrom(std::uint64_t segment_no) noexcept {
        hold_from_.store(segment_no, std::memory_order_release);
    }
    // The lowest segment still on the device: the live run's first, or a
    // detached one below it not yet removed (a previous run's leftovers).
    std::uint64_t lowest_segment() const;
    const std::string& dir() const noexcept { return dir_; }
    std::string SegmentPath(std::uint64_t segment_no) const;
    // `wal-<core_id>-<segment_no>.log`: the one spelling, which a backup's
    // log copy and a restore's layout use too (BR).
    static std::string SegmentFileName(std::uint32_t core_id, std::uint64_t segment_no);
    // `pool-<core_id>-<serial>.body`: a pooled body's name (P4). Neither a
    // segment's name nor a temporary one.
    static std::string PoolFileName(std::uint32_t core_id, std::uint64_t serial);

    Status CreateSegment(std::uint64_t segment_no,
                         std::span<const std::byte> header = {}) override;
    // The creation itself, with its steps timed (BQ-S1); `CreateSegment`
    // is this with the report discarded.
    Status CreateSegmentTimed(std::uint64_t segment_no, std::span<const std::byte> header,
                              SegmentCreateTiming& out) override;
    // Hands the number to this device's preparer thread, which builds the
    // body under the temporary name `Open` never adopts - the reservation,
    // the zeroing and their fsync - and, given a `header`, writes it over
    // the first block and syncs it too (DY, P0.1). `CreateSegment` of the
    // same number then writes the header unless the body carries that very
    // one, and renames; `AdoptPrepared` enters a body that carries it.
    void PrepareSegment(std::uint64_t segment_no,
                        std::span<const std::byte> header = {}) override;
    // **The switch's half of a roll** (DY, P0.2; `log_device.hpp`): the
    // prepared descriptor goes into the table under `prepare_mutex_` - so no
    // build ahead tests the run's end beside it, and none removes the
    // temporary name the adopted file still carries - and `segments_mutex_`.
    // No I/O. A build still in progress holds `prepare_mutex_`, which is
    // tried: a body that is not ready is not waited for here.
    Adoption AdoptPrepared(std::uint64_t segment_no,
                           std::span<const std::byte> header) override;
    // The first segment of the run still under its temporary name, or
    // `end_segment()` when every one is named. Any thread.
    std::uint64_t named_end() const {
        std::lock_guard<std::mutex> guard(segments_mutex_);
        return named_end_;
    }
    ~FileLogDevice() override;
    // The number of the segment built ahead, or none: what BA-S12's cells
    // wait on before a creation that should adopt it.
    std::uint64_t PreparedSegmentForTest() {
        std::lock_guard<std::mutex> guard(prepare_mutex_);
        return prepared_no_;
    }
    // Holds what a build ahead in progress holds, so a creation meanwhile
    // waits as it would behind one: BQ-S1's cell for a body that was asked
    // for and not ready.
    std::unique_lock<std::mutex> HoldPrepareForTest() {
        return std::unique_lock<std::mutex>(prepare_mutex_);
    }
    // **ET-R2's seam**: called by a sync for each segment it found dirty,
    // after it loaded `written` and before its `fdatasync`, with the
    // segment's number. A non-zero return is taken as that `fdatasync`'s
    // errno. Null - the default and every engine path - costs one test of a
    // pointer a dirty segment.
    using SyncSeam = int (*)(void* context, std::uint64_t segment_no);
    void SetSyncSeamForTest(SyncSeam seam, void* context) noexcept {
        sync_seam_ = seam;
        sync_seam_context_ = context;
    }
    // **DY-R5's seam**: called by a sync for each adopted segment it is
    // about to name, after its `fdatasync`s returned and before the rename,
    // with the segment's number. A non-zero return is taken as the rename's
    // errno, so the sync fails with every earlier name given and this one
    // and every later one not. Null on every engine path.
    void SetNameSeamForTest(SyncSeam seam, void* context) noexcept {
        name_seam_ = seam;
        name_seam_context_ = context;
    }
    // **The directory sync's seam** (DY-R5): called by every `SyncDirectory`
    // before its `fsync`, with 0. A non-zero return is taken as the
    // `fsync`'s errno, sticky as a real one is. What it lets a cell pin is
    // lemma C's order: one directory sync after each rename and before the
    // next, and a name counted given only after its directory sync returned.
    void SetDirSyncSeamForTest(SyncSeam seam, void* context) noexcept {
        dir_sync_seam_ = seam;
        dir_sync_seam_context_ = context;
    }
    // **The extents' seam** (P3): called by a reclaim for each poolable
    // segment that passed the size and the link count, with its number, **in
    // place of** the file system's answer for its extents. Zero is "no hole,
    // nothing shared, unwritten or unallocated"; a non-zero return is taken
    // as the question's errno, and the segment is unlinked. It exists
    // because the suite's temporary directories are tmpfs, which does not
    // answer: with it the protocol's cells run there, and the cells of the
    // real test run on a file system that does. Null on every engine path.
    void SetExtentSeamForTest(SyncSeam seam, void* context) noexcept {
        extent_seam_ = seam;
        extent_seam_context_ = context;
    }
    // **The preparer's read's seam** (WAL-AB-002-S2): called by
    // `BuildAhead` before it reads a taken body, with the number being
    // built, under `prepare_mutex_`. A non-zero return is taken as the
    // read's errno, and the body is dropped (Q10). A seam that blocks holds
    // the build where the read would, which is how a cell sees what a roll
    // meets while a cold body is read. Null on every engine path.
    void SetReadSeamForTest(SyncSeam seam, void* context) noexcept {
        read_seam_ = seam;
        read_seam_context_ = context;
    }
    Status WriteAt(std::uint64_t segment_no, std::uint64_t offset,
                   std::span<const std::byte> in) override;
    Status ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                  std::span<std::byte> out) override;

    // fdatasync of every segment in the live run written since its last
    // sync (ET; `Segment` below) - data only, because a segment's size and
    // extents were made durable at creation. Directory
    // metadata (the segment files' existence) is synced when a segment is
    // created or reclaimed, not here, so a crash right after CreateSegment
    // cannot leave a nameless file.
    Status Sync() override;
    // The sync itself, the tail's `fdatasync` timed apart from the rest's
    // (BQ-S1, H3) and the segments it synced counted beside the ones it
    // looked at (ET); `Sync` is this with the report discarded.
    Status SyncTimed(DeviceSyncTiming& out) override;

    Status DetachBelow(std::uint64_t segment_no) override;

    // Unlinks every detached segment and every leftover `Open` skipped -
    // a name already gone counts as removed - **or, on a device that pools,
    // renames a poolable one into the pool** (P3, P4), then fsyncs the
    // directory once. A failed unlink or a failed directory sync requeues
    // what it covered, so the next call repeats it; a segment renamed under
    // a directory sync that failed is requeued too, as one never to pool.
    // One call at a time (`reclaim_mutex_`).
    Status ReclaimDetached() override;

    // Segments whose own names are durably gone: unlinked, or pooled.
    std::uint64_t segments_removed() const noexcept override;
    BodyPoolCounts body_pool() const noexcept override;

    // **P3's bound** (`log_device.hpp`; the setting `wal_pool_bodies`): how
    // many retired bodies the pool holds at most, clamped to
    // `kMaxPooledBodiesLimit`. It is read by the next reclaim: a pool
    // already above a lowered bound is not emptied, it only takes no more
    // until takes bring it below. 0 pools nothing.
    void SetMaxPooledBodies(std::size_t bodies) noexcept;
    std::size_t max_pooled_bodies() const noexcept;

private:
    FileLogDevice(std::uint64_t volume_id, std::string dir, std::uint32_t core_id,
                  std::uint64_t segment_size, FileDescriptor dir_fd) noexcept;

    // **One at a time, and a failure is sticky** (fsync's fail-stop): a roll
    // and a reclaim both sync the directory, from two threads, and two
    // overlapping fsyncs can hand one the error and the other OK - a roll
    // told OK over a name that never reached the disk. After one failure
    // every later directory sync fails, so the next roll fails and stops
    // the log (`wal/stream.hpp`).
    //
    // Over `dir_fd_`, which `Open` opened once and keeps: a roll at the
    // descriptor limit then fails at the segment's own open, before any
    // file exists, never stranding a headerless segment (BC-S2, `19e1dc1f`).
    Status SyncDirectory();

    std::uint64_t volume_id_;
    std::string dir_;
    std::uint32_t core_id_;
    std::uint64_t segment_size_;
    FileDescriptor dir_fd_;

    // **The one segment built ahead** (`PrepareSegment`), its number and
    // its descriptor on the temporary name. `prepare_mutex_` serializes a
    // preparation against the creation that adopts it; it is held across
    // the preparation's I/O, so a roll that reaches the same number while
    // the writer is still building it waits that out - no longer than the
    // creation would have taken itself. Taken before `segments_mutex_`,
    // never under it.
    std::mutex prepare_mutex_;
    std::uint64_t prepared_no_ = std::numeric_limits<std::uint64_t>::max();  // under prepare_mutex_
    FileDescriptor prepared_fd_;                                             // under prepare_mutex_
    // The header the prepared body carries, durable in it; empty when the
    // body was asked for without one - a later ask for the same number with
    // a header then adds it (`BuildAhead`). Under prepare_mutex_.
    std::vector<std::byte> prepared_header_;
    // The building itself, on a thread of its own rather than the WAL
    // writer's: a 64 MiB zeroing on the writer would hold every sync a
    // committer is parked on behind it. Started at the first request, so a
    // device nobody rolls owns no thread. A failed build is dropped - the
    // creation then builds the segment itself, as it did before BA-S12.
    void BuildAhead(std::uint64_t segment_no, std::span<const std::byte> header);
    // A segment body under the temporary name `temp`: the leftover removed,
    // then **the pool's newest file under that name** (P5) or, where the
    // pool is empty or the take fails, the reservation, the zeroing and
    // their fsync. `*taken`, where given, says which: true for a pooled
    // file, whose pages the build did not write (`BuildAhead` reads them).
    // The header is the creation's (`CreateSegment`). Under `prepare_mutex_`.
    StatusOr<FileDescriptor> BuildBody(const std::string& temp, bool* taken = nullptr);
    // WAL-AB-002's read (Q9): every byte of a taken body, 1 MiB `pread`s
    // into one buffer that is discarded, so the log's writes into it meet
    // cached pages. Writes nothing. Under `prepare_mutex_`. It does not look
    // at `stopping_`: a shutdown that meets a cold read waits for it in the
    // preparer's join, as it waits for a build's zeroing.
    Status ReadWhole(int fd, std::uint64_t segment_no);
    // **The descriptors a roll does not have to ask for** (AUDIT_001 07-1).
    // A new segment needs one, a log that cannot create its next segment
    // stops for good (wal.md §5.2), and the sockets of peers nobody has
    // authenticated can take every one the process may hold. So the device
    // keeps a few open on its own directory: a body's open that meets the
    // limit closes one and opens again. Filled at `Open`, and by a reclaim,
    // whose detached segments have just given theirs back. Sixteen is 1 GiB
    // of log at the default segment size between two reclaims; a shortage
    // that outlasts them stops the log as it did.
    static constexpr std::size_t kReservedDescriptors = 16;
    StatusOr<FileDescriptor> OpenBody(const std::string& path, bool create_exclusive);
    void RefillReserve();  // best effort: what cannot be opened is not held
    std::mutex reserve_mutex_;  // innermost
    std::vector<FileDescriptor> reserve_;  // under reserve_mutex_
    // P5's take: the descriptor of the pool's newest file, renamed to
    // `temp` and opened by that name (P7), or none - an empty pool, or a
    // step that failed, after which the file is in no pool and under no
    // name a build meets.
    FileDescriptor TakePooled(const std::string& temp);
    // P3's tests of one segment's file, opened by its name and closed.
    bool WholeAndUnshared(std::uint64_t segment_no, const std::string& path);
    void RunPreparer();
    std::mutex request_mutex_;
    std::condition_variable request_cv_;
    std::uint64_t requested_no_ = std::numeric_limits<std::uint64_t>::max();  // under request_mutex_
    std::vector<std::byte> requested_header_;                                 // under request_mutex_
    bool stopping_ = false;                                                   // under request_mutex_
    std::thread preparer_;
    // `SyncDirectory`'s serialization and its sticky failure. Innermost.
    std::mutex dir_sync_mutex_;
    bool dir_sync_failed_ = false;  // under dir_sync_mutex_; never cleared

    // ---- The one lock in the log device (rules.md §3's justification) ---
    //
    // **What it protects:** `segments_` and `first_` - the live run - and
    // `detached_` and `removed_`, the reclaim queue and its count, and the
    // pool's list, serial and counts.
    // **`named_end_` too** (DY): the segments `[named_end_, end)` were
    // adopted and still carry their temporary names; it moves up only, by a
    // creation (to the new end) and by a sync's naming (one at a time).
    // **Acquisition order:** innermost; nothing is taken
    // while it is held, and it is *never* held across an `fsync` or a
    // `pwrite`.
    //
    // It exists because the WAL writer thread (wal/writer.hpp) syncs while
    // the reactor may be rolling to a new segment, and a vector that grows
    // under an iterator is the one race here that corrupts rather than
    // merely delays. `Sync()` copies the descriptors under it, releases,
    // and does the I/O outside - so the reactor can roll a segment while a
    // sync is in flight, and the sync covers the segments that existed when
    // it started, which is exactly what the writer's snapshot rule wants.
    //
    // Concurrent `pwrite` and `fsync` on one descriptor need no lock: the
    // kernel serializes them, and whether the fsync includes a write racing
    // with it is precisely the question `WalWriter` answers by publishing
    // the watermark it was *asked* for rather than the current one.
    mutable std::mutex segments_mutex_;
    // **A segment's record** (ET, `workorder-et-sync-only-what-was-written.md`
    // §2.1): its descriptor, and what a sync needs to skip it. `written`
    // counts this segment's `WriteAt`s that returned OK, bumped `release`
    // after the `pwrite` loop; `synced` is the `written` a sync loaded
    // before an `fdatasync` of this segment that then succeeded, stored
    // `release`. **A segment is clean when the two are equal**: every write
    // among its first `synced` returned before a completed `fdatasync` of
    // it, so a sync that loads `written == synced` has nothing to make
    // durable there (ET-S0's invariant (I)). Any number of syncs may run:
    // each stored value satisfies (I) by itself, and a smaller one stored
    // late only reads dirty, since `written` only grows. An adopted segment
    // starts at `kNeverSynced`, so the open's sync covers the whole run.
    // **`built_here`** is P2's fact: this object created or adopted the
    // segment, so every byte of its file is this run's. False for a segment
    // the open found.
    struct Segment {
        static constexpr std::uint64_t kNeverSynced = std::numeric_limits<std::uint64_t>::max();
        Segment(FileDescriptor descriptor, std::uint64_t synced_from, bool built) noexcept
            : fd(std::move(descriptor)), built_here(built), synced(synced_from) {}
        FileDescriptor fd;
        const bool built_here;
        std::atomic<std::uint64_t> written{0};
        std::atomic<std::uint64_t> synced;
    };
    // Segment `first_ + i` is `segments_[i]`. A deque, because a detach
    // takes from the front and a roll adds at the back.
    std::deque<std::shared_ptr<Segment>> segments_;
    // Atomic so `first_segment()` may be read from any thread (`SHOW META`);
    // written only under the mutex.
    std::atomic<std::uint64_t> first_{0};
    std::uint64_t named_end_ = 0;  // under segments_mutex_
    // **One naming at a time** (DY, P0.3): held across a sync's renames and
    // their directory syncs, so two syncs never give one name twice and a
    // name is marked given only by the sync whose directory sync covered
    // it. Taken before `segments_mutex_` and `dir_sync_mutex_`, never under
    // either or under `prepare_mutex_`.
    std::mutex name_mutex_;
    // Names every adopted segment below `upto` (a sync's copy's end), in
    // ascending order, the directory synced after each rename and before
    // the next. The caller's `fdatasync`s have returned.
    Status NameAdopted(std::uint64_t upto, DeviceSyncTiming& out);
    // `<temp>` to its own name, never over a file already there.
    Status MoveToOwnName(std::uint64_t segment_no);
    // Segments to remove: detached, or skipped below `first_needed`. Each
    // says whether this object built it (P2); a leftover never was.
    struct Detached {
        std::uint64_t segment_no;
        bool built_here;
    };
    std::vector<Detached> detached_;
    // **One reclaim at a time**: the pool's bound and its serial are read
    // and spent across a batch's I/O. Taken before `segments_mutex_` and
    // `dir_sync_mutex_`, and never under another lock of this object; a
    // caller's own may be held (`WalManager::RecycleBelow` with no writer
    // thread reclaims under `BackupControl`'s latch), and none is taken
    // under this one.
    std::mutex reclaim_mutex_;
    // P1 to P8. `pool_` holds the pooled files' names in the order they
    // were pooled; a name enters at the back after the directory sync that
    // made its rename durable (P4) and leaves from the back when a build
    // pops it (P5, newest first). All three under `segments_mutex_`.
    bool pool_on_ = false;  // `Open`'s `BodyPool`; never changes
    std::size_t max_pooled_ = kMaxPooledBodies;  // P3's bound; under segments_mutex_
    std::deque<std::string> pool_;
    std::uint64_t pool_serial_ = 0;
    BodyPoolCounts pool_counts_;  // `held` is `pool_.size()`, filled when read
    std::atomic<std::uint64_t> hold_from_{kNoHold};
    bool read_only_ = false;  // OpenReadOnly's: nothing created or written
    SyncSeam sync_seam_ = nullptr;  // set before the syncs it observes
    void* sync_seam_context_ = nullptr;
    SyncSeam name_seam_ = nullptr;  // likewise
    void* name_seam_context_ = nullptr;
    SyncSeam dir_sync_seam_ = nullptr;  // likewise
    void* dir_sync_seam_context_ = nullptr;
    SyncSeam extent_seam_ = nullptr;  // set before the reclaims it answers
    void* extent_seam_context_ = nullptr;
    SyncSeam read_seam_ = nullptr;  // set before the builds it observes
    void* read_seam_context_ = nullptr;
    static StatusOr<std::unique_ptr<FileLogDevice>> OpenImpl(std::uint64_t volume_id,
                                                             const std::string& dir,
                                                             std::uint32_t core_id,
                                                             std::uint64_t segment_size,
                                                             std::uint64_t first_needed,
                                                             bool read_only, BodyPool pool);
    std::uint64_t removed_ = 0;
};

}  // namespace kds::wal
