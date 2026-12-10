import re,sys
def sub(path, old, new, count=1):
    s=open(path).read()
    if s.count(old)<1: sys.exit(f"MISSING in {path}: {old[:70]!r}")
    if count==1 and s.count(old)!=1: sys.exit(f"AMBIGUOUS in {path}: {old[:70]!r} x{s.count(old)}")
    s=s.replace(old,new)
    open(path,'w').write(s)

H='include/kds/wal/file_log_device.hpp'
sub(H,'#include <cstdint>\n#include <deque>','#include <cstddef>\n#include <cstdint>\n#include <cstdlib>\n#include <deque>')
sub(H,'''    void SetMaxPooledBodies(std::size_t bodies) noexcept;
    std::size_t max_pooled_bodies() const noexcept;
''','''    void SetMaxPooledBodies(std::size_t bodies) noexcept;
    std::size_t max_pooled_bodies() const noexcept;

    // **The direct log write** (the setting `wal_log_write = direct`; goal
    // run G1796875733972, `wal.md` section 6a). Off, a `WriteAt` is a
    // `pwrite` into the page cache and a sync is an `fdatasync`, whose cache
    // flush also waits for every data-file write the drive holds. On, a
    // `WriteAt` copies its bytes into the segment's staged run in memory and
    // writes nothing; the sync writes the run's whole 4 KiB blocks through a
    // second descriptor opened `O_DIRECT | O_DSYNC` - into a body whose
    // extents are all written that is one FUA write and no cache flush - and
    // returns once it is durable. **One path writes the file**: no buffered
    // write and direct write ever meet on a block, so nothing rests on how
    // the kernel orders the two. What does not change: a byte is durable only
    // when a sync that covers it returned OK, a failed write fails the sync
    // (and every later one of that segment), and `ReadAt` sees every byte a
    // `WriteAt` returned OK for (it writes the staged run out first). A
    // filesystem that refuses `O_DIRECT` gets the staged bytes by `pwrite`
    // and `fdatasync` at the sync. Set once, before the first `WriteAt`.
    void SetDirectWrite(bool on) noexcept { direct_write_.store(on, std::memory_order_release); }
    bool direct_write() const noexcept { return direct_write_.load(std::memory_order_acquire); }
    // Syncs' device writes sent direct, and those sent by `pwrite` +
    // `fdatasync` because the filesystem refused the direct descriptor or
    // its write. Both 0 with the setting off.
    struct DirectWriteCounts {
        std::uint64_t direct = 0;
        std::uint64_t direct_bytes = 0;
        std::uint64_t fallback = 0;
    };
    DirectWriteCounts direct_write_counts() const noexcept {
        return {direct_writes_.load(std::memory_order_relaxed),
                direct_bytes_.load(std::memory_order_relaxed),
                direct_fallbacks_.load(std::memory_order_relaxed)};
    }
''')
sub(H,'''        FileDescriptor fd;
        const bool built_here;
        std::atomic<std::uint64_t> written{0};
        std::atomic<std::uint64_t> synced;
    };
''','''        FileDescriptor fd;
        const bool built_here;
        std::atomic<std::uint64_t> written{0};
        std::atomic<std::uint64_t> synced;

        // **The staged run** (direct write only; `SetDirectWrite`). The
        // bytes of `[stage_base, stage_base + stage_len)`, `stage_base` a
        // multiple of `kDirectBlock`; the first `stage_clean` of them are on
        // the device already (a run keeps its last, partial block so the
        // next write of that block carries it whole). Locks: `drain_mutex`
        // is held across a device write of this segment's and a read of its
        // file, and is taken before `stage_mutex`, which guards the run's
        // fields and is held for a copy only - a `WriteAt` that extends the
        // run never waits for the device.
        struct AlignedBytes {
            struct Free {
                void operator()(std::byte* p) const noexcept { std::free(p); }
            };
            std::unique_ptr<std::byte, Free> data;
            std::size_t capacity = 0;
            // At least `bytes` of capacity, a multiple of `kDirectBlock`,
            // the first `keep` bytes carried over. False: no memory.
            bool Reserve(std::size_t bytes, std::size_t keep) noexcept;
        };
        std::mutex drain_mutex;
        std::mutex stage_mutex;
        AlignedBytes stage;             // under stage_mutex
        std::uint64_t stage_base = 0;   // under stage_mutex
        std::size_t stage_len = 0;      // under stage_mutex
        std::size_t stage_clean = 0;    // under stage_mutex
        bool stage_open = false;        // under stage_mutex
        AlignedBytes out;               // under drain_mutex: the run a drain took
        FileDescriptor direct_fd;       // under drain_mutex
        bool direct_tried = false;      // under drain_mutex
        bool drain_failed = false;      // under drain_mutex; sticky
    };
    // 4 KiB: the page size, and a multiple of every logical block size a
    // direct write may be asked to align to.
    static constexpr std::size_t kDirectBlock = 4096;
    // Direct mode's `WriteAt`: extends the staged run, or (a write that does
    // not touch it: the first of a segment, the open's marker and scrub)
    // drains it and starts one whose edge blocks are read from the file.
    Status StageWrite(Segment& segment, std::uint64_t segment_no, std::uint64_t offset,
                      std::span<const std::byte> in);
    // Under `segment.drain_mutex`: copies `in` into the run if it touches
    // it. False: it does not.
    static bool TryStage(Segment& segment, std::uint64_t offset, std::span<const std::byte> in,
                         bool* no_memory);
    // Under `segment.drain_mutex`: writes the run's unwritten blocks
    // durably. OK with nothing staged.
    Status DrainLocked(Segment& segment, std::uint64_t segment_no);
''')
sub(H,'''    bool read_only_ = false;  // OpenReadOnly's: nothing created or written
''','''    bool read_only_ = false;  // OpenReadOnly's: nothing created or written
    std::atomic<bool> direct_write_{false};
    std::atomic<std::uint64_t> direct_writes_{0};
    std::atomic<std::uint64_t> direct_bytes_{0};
    std::atomic<std::uint64_t> direct_fallbacks_{0};
''')
sub(H,'#include <mutex>\n#include <string>','#include <mutex>\n#include <span>\n#include <string>')

C='src/wal/file_log_device.cpp'
# helpers in the anonymous namespace: after ErrnoStatus definition
s=open(C).read()
i=s.index('Status ErrnoStatus(const std::string& what, int err) {')
j=s.index('\n}\n',i)+3
helpers='''
// Whole or an errno: `pwrite`/`pread` until every byte moved. A read that
// meets the file's end is EIO: a segment is full size for life.
int PwriteAll(int fd, const std::byte* buffer, std::size_t bytes, std::uint64_t at) {
    while (bytes > 0) {
        const ::ssize_t n = ::pwrite(fd, buffer, bytes, static_cast<::off_t>(at));
        if (n < 0) {
            if (errno == EINTR) continue;
            return errno;
        }
        buffer += n;
        at += static_cast<std::uint64_t>(n);
        bytes -= static_cast<std::size_t>(n);
    }
    return 0;
}
int PreadAll(int fd, std::byte* buffer, std::size_t bytes, std::uint64_t at) {
    while (bytes > 0) {
        const ::ssize_t n = ::pread(fd, buffer, bytes, static_cast<::off_t>(at));
        if (n < 0) {
            if (errno == EINTR) continue;
            return errno;
        }
        if (n == 0) return EIO;
        buffer += n;
        at += static_cast<std::uint64_t>(n);
        bytes -= static_cast<std::size_t>(n);
    }
    return 0;
}
constexpr std::size_t AlignDownTo(std::size_t v, std::size_t block) { return v - v % block; }
constexpr std::size_t AlignUpTo(std::size_t v, std::size_t block) {
    return AlignDownTo(v + block - 1, block);
}
'''
s=s[:j]+helpers+s[j:]
open(C,'w').write(s)

sub(C,'''    Segment& segment = *segments_[segment_no - first_segment()];
    const int fd = segment.fd.get();
    const std::byte* buffer = in.data();
    std::size_t remaining = in.size();
    std::uint64_t at = offset;
    while (remaining > 0) {
        const ::ssize_t n =
            ::pwrite(fd, buffer, remaining, static_cast<::off_t>(at));''','''    Segment& segment = *segments_[segment_no - first_segment()];
    if (direct_write()) {
        // Staged, not written: the sync that covers this bump writes it
        // (`SetDirectWrite`). The bump is after the copy, as it is after the
        // `pwrite` below, so a sync that sees it finds the bytes staged.
        if (Status s = StageWrite(segment, segment_no, offset, in); !s.ok()) return s;
        segment.written.fetch_add(1, std::memory_order_release);
        return Status::OK();
    }
    const int fd = segment.fd.get();
    const std::byte* buffer = in.data();
    std::size_t remaining = in.size();
    std::uint64_t at = offset;
    while (remaining > 0) {
        const ::ssize_t n =
            ::pwrite(fd, buffer, remaining, static_cast<::off_t>(at));''')

sub(C,'''    const int fd = segments_[segment_no - first_segment()]->fd.get();
    std::byte* buffer = out.data();''','''    Segment& read_segment = *segments_[segment_no - first_segment()];
    // Direct mode: the staged run is written out first, so the file holds
    // every byte a `WriteAt` returned OK for, and the read is under the
    // segment's drain lock, so it meets no direct write of the same block.
    std::unique_lock<std::mutex> drain(read_segment.drain_mutex, std::defer_lock);
    if (direct_write()) {
        drain.lock();
        if (Status s = DrainLocked(read_segment, segment_no); !s.ok()) return s;
    }
    const int fd = read_segment.fd.get();
    std::byte* buffer = out.data();''')

sub(C,'''        int err = sync_seam_ != nullptr ? sync_seam_(sync_seam_context_, first + i) : 0;
        while (err == 0 && ::fdatasync(segment.fd.get()) != 0) {
            if (errno != EINTR) err = errno;
        }
        if (err != 0) {''','''        int err = sync_seam_ != nullptr ? sync_seam_(sync_seam_context_, first + i) : 0;
        if (err == 0 && direct_write()) {
            // Every `WriteAt` this `written` counts staged its bytes before
            // its bump, so the drain below takes them all; it returns with
            // them durable (`SetDirectWrite`), and no `fdatasync` follows:
            // nothing of this segment's is in the page cache unsynced.
            std::lock_guard<std::mutex> drain(segment.drain_mutex);
            if (Status s = DrainLocked(segment, first + i); !s.ok()) return s;
        }
        while (err == 0 && !direct_write() && ::fdatasync(segment.fd.get()) != 0) {
            if (errno != EINTR) err = errno;
        }
        if (err != 0) {''')

sub(C,'''Status FileLogDevice::ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                             std::span<std::byte> out) {''','''bool FileLogDevice::Segment::AlignedBytes::Reserve(std::size_t bytes, std::size_t keep) noexcept {
    if (bytes <= capacity) return true;
    // Doubling from 64 KiB: a run is a sync's worth of log, and its buffer
    // is kept for the segment's life.
    std::size_t grown = std::max<std::size_t>(capacity * 2, 16 * kDirectBlock);
    while (grown < bytes) grown *= 2;
    std::unique_ptr<std::byte, Free> fresh(
        static_cast<std::byte*>(std::aligned_alloc(kDirectBlock, grown)));
    if (fresh == nullptr) return false;
    if (keep != 0) std::memcpy(fresh.get(), data.get(), keep);
    data = std::move(fresh);
    capacity = grown;
    return true;
}

bool FileLogDevice::TryStage(Segment& segment, std::uint64_t offset,
                             std::span<const std::byte> in, bool* no_memory) {
    std::lock_guard<std::mutex> stage(segment.stage_mutex);
    if (!segment.stage_open || offset < segment.stage_base ||
        offset > segment.stage_base + segment.stage_len) {
        return false;
    }
    const std::size_t at = static_cast<std::size_t>(offset - segment.stage_base);
    const std::size_t end = std::max(segment.stage_len, at + in.size());
    if (!segment.stage.Reserve(AlignUpTo(end, kDirectBlock), segment.stage_len)) {
        *no_memory = true;
        return false;
    }
    if (!in.empty()) std::memcpy(segment.stage.data.get() + at, in.data(), in.size());
    segment.stage_len = end;
    // A write into bytes already on the device makes them unwritten again.
    segment.stage_clean = std::min(segment.stage_clean, at);
    return true;
}

Status FileLogDevice::StageWrite(Segment& segment, std::uint64_t segment_no, std::uint64_t offset,
                                 std::span<const std::byte> in) {
    const auto no_memory_status = [&] {
        return Status::ResourceExhausted("FileLogDevice: no memory to stage " +
                                         std::to_string(in.size()) + " bytes of segment " +
                                         std::to_string(segment_no));
    };
    bool no_memory = false;
    // The append path: one copy under the stage lock, no device.
    if (TryStage(segment, offset, in, &no_memory)) return Status::OK();
    if (no_memory) return no_memory_status();

    // A write that does not touch the run. The stream serializes `WriteAt`,
    // so nothing is staged between the drain and the new run below. The new
    // run's blocks are read from the file first: what `in` does not cover of
    // its first and last block stays as the file has it, as a `pwrite`
    // would leave it.
    std::lock_guard<std::mutex> drain(segment.drain_mutex);
    if (Status s = DrainLocked(segment, segment_no); !s.ok()) return s;
    std::lock_guard<std::mutex> stage(segment.stage_mutex);
    const std::uint64_t base = offset - offset % kDirectBlock;
    const std::size_t head = static_cast<std::size_t>(offset - base);
    const std::size_t span = AlignUpTo(head + in.size(), kDirectBlock);
    if (span == 0) return Status::OK();
    if (!segment.stage.Reserve(span, 0)) return no_memory_status();
    std::byte* data = segment.stage.data.get();
    if (head != 0) {
        if (const int err = PreadAll(segment.fd.get(), data, kDirectBlock, base); err != 0) {
            return ErrnoStatus("FileLogDevice: pread segment " + std::to_string(segment_no) +
                                   " at offset " + std::to_string(base),
                               err);
        }
    }
    if ((head + in.size()) % kDirectBlock != 0 && (head == 0 || span > kDirectBlock)) {
        const std::uint64_t last = base + span - kDirectBlock;
        if (const int err = PreadAll(segment.fd.get(), data + (span - kDirectBlock), kDirectBlock,
                                     last);
            err != 0) {
            return ErrnoStatus("FileLogDevice: pread segment " + std::to_string(segment_no) +
                                   " at offset " + std::to_string(last),
                               err);
        }
    }
    std::memcpy(data + head, in.data(), in.size());
    segment.stage_base = base;
    segment.stage_len = span;
    segment.stage_clean = 0;
    segment.stage_open = true;
    return Status::OK();
}

Status FileLogDevice::DrainLocked(Segment& segment, std::uint64_t segment_no) {
    if (segment.drain_failed) {
        return Status::IoError("FileLogDevice: an earlier write of segment " +
                               std::to_string(segment_no) + " failed; no later one is trusted");
    }
    std::uint64_t base = 0;
    std::size_t len = 0;
    std::size_t clean = 0;
    {
        std::lock_guard<std::mutex> stage(segment.stage_mutex);
        if (!segment.stage_open || segment.stage_clean == segment.stage_len) return Status::OK();
        base = segment.stage_base;
        len = segment.stage_len;
        clean = segment.stage_clean;
        // The run goes to `out`; the next one begins at this one's last,
        // partial block, carried over, and counts it clean: this drain
        // either makes it durable or fails the segment for good.
        const std::size_t keep_at = AlignDownTo(len, kDirectBlock);
        const std::size_t keep = len - keep_at;
        if (!segment.out.Reserve(kDirectBlock, 0)) {
            segment.drain_failed = true;
            return Status::ResourceExhausted("FileLogDevice: no memory to write segment " +
                                             std::to_string(segment_no));
        }
        std::swap(segment.stage, segment.out);
        if (keep != 0) {
            std::memcpy(segment.stage.data.get(), segment.out.data.get() + keep_at, keep);
        }
        segment.stage_base = base + keep_at;
        segment.stage_len = keep;
        segment.stage_clean = keep;
    }
    std::byte* data = segment.out.data.get();
    const std::size_t padded = AlignUpTo(len, kDirectBlock);
    // Past the run's end in its last block: zeroes, the end of the log.
    std::memset(data + len, 0, padded - len);
    const std::size_t first = AlignDownTo(clean, kDirectBlock);

    if (!segment.direct_tried) {
        segment.direct_tried = true;
        // The same file by its open descriptor: a segment is renamed under
        // us (a pooled body, an adopted segment's own name), a descriptor
        // is not.
        const std::string self = "/proc/self/fd/" + std::to_string(segment.fd.get());
        segment.direct_fd = FileDescriptor(
            ::open(self.c_str(), O_WRONLY | O_DIRECT | O_DSYNC | O_CLOEXEC));
    }
    int err = 0;
    bool direct = segment.direct_fd.valid();
    if (direct) {
        err = PwriteAll(segment.direct_fd.get(), data + first, padded - first, base + first);
        if (err == EINVAL) {
            // Opened, and the write refused: a filesystem with no direct I/O.
            segment.direct_fd = FileDescriptor();
            direct = false;
            err = 0;
        }
    }
    if (direct) {
        direct_writes_.fetch_add(1, std::memory_order_relaxed);
        direct_bytes_.fetch_add(padded - first, std::memory_order_relaxed);
    } else {
        err = PwriteAll(segment.fd.get(), data + clean, len - clean, base + clean);
        while (err == 0 && ::fdatasync(segment.fd.get()) != 0) {
            if (errno != EINTR) err = errno;
        }
        direct_fallbacks_.fetch_add(1, std::memory_order_relaxed);
    }
    if (err != 0) {
        segment.drain_failed = true;
        return ErrnoStatus("FileLogDevice: write segment " + std::to_string(segment_no) +
                               " at offset " + std::to_string(base + first),
                           err);
    }
    return Status::OK();
}

Status FileLogDevice::ReadAt(std::uint64_t segment_no, std::uint64_t offset,
                             std::span<std::byte> out) {''')

# destructor: best-effort drain
sub(C,'''    request_cv_.notify_one();
    if (preparer_.joinable()) preparer_.join();
}
''','''    request_cv_.notify_one();
    if (preparer_.joinable()) preparer_.join();
    // Direct mode: bytes staged and never synced are written out, as a
    // `pwrite` would have left them in the page cache for a clean close.
    // Nothing is promised of them (no sync covered them); a failure is
    // dropped.
    if (direct_write()) {
        for (std::size_t i = 0; i < segments_.size(); ++i) {
            std::lock_guard<std::mutex> drain(segments_[i]->drain_mutex);
            (void)DrainLocked(*segments_[i], first_segment() + i);
        }
    }
}
''')
sub(C,'''    Status s = taken ? ReadWhole(fd.value().get(), segment_no) : Status::OK();''','''    // Direct mode writes past the page cache, so there is nothing to warm.
    Status s = taken && !direct_write() ? ReadWhole(fd.value().get(), segment_no) : Status::OK();''')

EH='include/kds/server/expeditor.hpp'
sub(EH,'''        std::uint32_t wal_sync_gap_us = 800;
''','''        std::uint32_t wal_sync_gap_us = 800;
        // **`wal_log_write`** (`wal/file_log_device.hpp`,
        // `SetDirectWrite`; `wal.md` section 6a): `buffered` (the default)
        // writes the log through the page cache and syncs it by
        // `fdatasync`; `direct` stages it in memory and has each sync write
        // it `O_DIRECT | O_DSYNC`. No record, answer or durability differs.
        bool wal_log_write_direct = false;
''')
EC='src/server/expeditor.cpp'
sub(EC,'''"wal_sync_gap_us",       "wal_pool_bodies",       "wal_update_delta",''','''"wal_sync_gap_us",       "wal_pool_bodies",       "wal_update_delta",
            "wal_log_write",''')
sub(EC,'''    if (Status s = flag("wal_update_delta", wal_update_delta); !s.ok()) return s;''','''    if (file.Has("wal_log_write")) {
        auto v = file.GetString("wal_log_write");
        if (!v.ok()) return v.status();
        if (v.value() != "buffered" && v.value() != "direct") {
            return Status::InvalidArgument(file.origin() + ": wal_log_write must be 'buffered' or "
                                                           "'direct', not '" +
                                           v.value() + "'");
        }
        wal_log_write_direct = v.value() == "direct";
    }
    if (Status s = flag("wal_update_delta", wal_update_delta); !s.ok()) return s;''')
sub(EC,'''    log_device.value()->SetMaxPooledBodies(expeditor->config_.wal_pool_bodies);''','''    log_device.value()->SetMaxPooledBodies(expeditor->config_.wal_pool_bodies);
    log_device.value()->SetDirectWrite(expeditor->config_.wal_log_write_direct);''')
print("ok")
