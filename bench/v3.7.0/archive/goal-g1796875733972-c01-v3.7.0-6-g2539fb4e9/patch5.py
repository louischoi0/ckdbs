import sys
def sub(path, old, new):
    s=open(path).read()
    if s.count(old)!=1: sys.exit(f"BAD in {path}: {old[:60]!r} x{s.count(old)}")
    open(path,'w').write(s.replace(old,new))
H='include/kds/wal/file_log_device.hpp'
sub(H,'''    // returns once it is durable. **One path writes the file**: no buffered
    // write and direct write ever meet on a block, so nothing rests on how
    // the kernel orders the two. What does not change:''','''    // returns once it is durable. **One path writes the file**: a segment is
    // written direct, or (once its direct descriptor or write was refused,
    // and from then on) by the sync's `pwrite`, each write under the
    // segment's drain lock, so nothing rests on how the kernel orders a
    // buffered write and a direct one of the same block. What does not change:''')
sub(H,'''    // and `fdatasync` at the sync. Set once, before the first `WriteAt`.
    void SetDirectWrite(bool on) noexcept { direct_write_.store(on, std::memory_order_release); }''','''    // and `fdatasync` at the sync. Set once, before the first `WriteAt`.
    // **A segment size that is not whole 4 KiB blocks keeps the buffered
    // write** (a direct write is whole blocks, and the last would pass the
    // segment's end); `direct_write()` says which is in force.
    void SetDirectWrite(bool on) noexcept {
        direct_write_.store(on && segment_size_ % kDirectBlock == 0, std::memory_order_release);
    }''')
sub(H,'''    // 4 KiB: the page size, and a multiple of every logical block size a
    // direct write may be asked to align to.
    static constexpr std::size_t kDirectBlock = 4096;
''','''    // A drain's buffer above this is freed after its write: a run is a
    // sync's worth of log, and the one that is not (the open's scrub) must
    // not stay allocated for the segment's life.
    static constexpr std::size_t kStageKeepBytes = 1024 * 1024;
''')
sub(H,'''    DirectWriteCounts direct_write_counts() const noexcept override {''','''    // 4 KiB: the page size, and a multiple of every logical block size a
    // direct write may be asked to align to.
    static constexpr std::size_t kDirectBlock = 4096;
    DirectWriteCounts direct_write_counts() const noexcept override {''')
C='src/wal/file_log_device.cpp'
sub(C,'''    if (direct) {
        direct_writes_.fetch_add(1, std::memory_order_relaxed);
        direct_bytes_.fetch_add(padded - first, std::memory_order_relaxed);
    } else {''','''    if (direct) {
        if (err == 0) {
            direct_writes_.fetch_add(1, std::memory_order_relaxed);
            direct_bytes_.fetch_add(padded - first, std::memory_order_relaxed);
        }
    } else {''')
sub(C,'''    if (err != 0) {
        segment.drain_failed = true;
        return ErrnoStatus("FileLogDevice: write segment " + std::to_string(segment_no) +
                               " at offset " + std::to_string(base + first),
                           err);
    }
    return Status::OK();''','''    if (segment.out.capacity > kStageKeepBytes) segment.out = Segment::AlignedBytes{};
    if (err != 0) {
        segment.drain_failed = true;
        return ErrnoStatus("FileLogDevice: write segment " + std::to_string(segment_no) +
                               " at offset " + std::to_string(base + first),
                           err);
    }
    return Status::OK();''')
sub(C,'''        int err = sync_seam_ != nullptr ? sync_seam_(sync_seam_context_, first + i) : 0;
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
        }''','''        int err = sync_seam_ != nullptr ? sync_seam_(sync_seam_context_, first + i) : 0;
        if (err == 0 && direct) {
            // Every `WriteAt` this `written` counts staged its bytes before
            // its bump, so the drain below takes them all; it returns with
            // them durable (`SetDirectWrite`), and no `fdatasync` follows:
            // nothing of this segment's is in the page cache unsynced.
            std::lock_guard<std::mutex> drain(segment.drain_mutex);
            if (Status s = DrainLocked(segment, first + i); !s.ok()) return s;
        }
        while (err == 0 && !direct && ::fdatasync(segment.fd.get()) != 0) {
            if (errno != EINTR) err = errno;
        }''')
sub(C,'''    out.segments = static_cast<std::uint32_t>(held.size());
    for (std::size_t i = 0; i < held.size(); ++i) {''','''    out.segments = static_cast<std::uint32_t>(held.size());
    const bool direct = direct_write();
    for (std::size_t i = 0; i < held.size(); ++i) {''')
sub(C,'''    // Direct mode writes past the page cache, so there is nothing to warm.''','''    // Direct mode writes past the page cache, so there is nothing to warm;
    // a body that does not read is then found by the first write into it,
    // which fail-stops the log, instead of being dropped here.''')
print('ok')
