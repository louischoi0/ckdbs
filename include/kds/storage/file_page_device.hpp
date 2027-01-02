#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

#include "kds/base/file_descriptor.hpp"
#include "kds/storage/page_device.hpp"

// The single-file, disk-backed PageDevice (docs/spec/page.md section 4,
// decision S5 CONFIRMED):
//
//   file_offset = page_id * kPageSize
//
// One data file per KDS instance. No segment table, no mapping structure,
// no indirection - the mapping is arithmetic, which is exactly what makes
// an id-sorted flush batch a sequential write (page.md section 13) and
// what bounds the design at 2^31 pages / 16 TiB (kMaxPageCount).
//
// Growth is extent-granular and sparse-friendly (page.md sections 5 and
// 14): EnsureCapacity() rounds up to a whole extent and reserves real
// blocks via posix_fallocate, so a later write to an allocated page cannot
// fail for lack of space. The extent size is
// still an open decision (page.md section 17), so it is a constructor
// parameter with a documented proposed default rather than a baked-in
// constant. Growth *batching* (growing several extents at once under
// pressure) is deliberately not here: that is allocation policy and
// belongs to the SpaceManager above this seam.
//
// mmap is not an option for this file - page.md section 15 rejects it for
// data and WAL on write-ordering, core-stalling, SIGBUS-error, and
// testability grounds.
//
// O_DIRECT is not used: the file is opened O_RDWR | O_CREAT | O_CLOEXEC,
// and O_DIRECT would impose alignment requirements on caller buffers.
// Nothing in this class's shape blocks it later.
//
// Concurrency: **reads and writes take no lock; growth takes one of its
// own** (AM-R11; the growth half on the operator's decision of 2026-09-08,
// `rules.md` §3's device row). Concurrent ReadPage/ReadPageRun
// of *distinct* pages from distinct threads is permitted by
// `page_device.hpp`'s contract, and this class holds no per-read state to
// synchronise: every transfer is a pread/pwrite at an offset computed from
// the page id (`file_page_device.cpp`), never lseek plus read, so there is
// no shared file offset; the caller owns the buffer; and the loop's
// `offset`, `buffer` and `remaining` are locals. The one mutable member a
// read touches is `page_capacity_`, and **any core may grow it**: a peer
// allocating through the instance's free map reaches `EnsureCapacity`, so the field
// is a `std::atomic<uint32_t>` - a reader loads a bound that only rises -
// and the grow itself is serialised by `grow_mu_`, so two cores running
// off the end of the file at once produce one `posix_fallocate` and one
// published capacity, the second grower re-checking under the lock and
// finding the first's. Write and sync stay the caller's to serialise.
//
// `grow_mu_` is a leaf - nothing is taken under it - and is never held
// across a park, since the grow is a synchronous syscall. **A page latch
// is outer to it**: what reaches the grow is a split or a chain growth,
// which holds its page exclusive across `PageStore::CreateNew()`
// (`heap_chain.cpp`'s predecessor page, `btree.cpp`'s `descent.leaf`). Neither
// of the store's own latches is held there - the frame table's structure
// latch drops across the device read (`page.md` §6) and the free map's
// `map_latch_` never spans device work (`page.md` §5) - so the order is
// the page latch, then this, and nothing under it.

namespace kds::storage {

class FilePageDevice final : public PageDevice {
public:
    // Opens `path`, creating it if absent (mode 0600 - a data file is
    // never group- or world-readable). An existing file's size determines
    // the initial page_capacity(). A tail shorter than a page is left out of
    // it where every byte reads zero: a growth the file system did in steps
    // and did not finish leaves one (ext4 allocates in 4 KiB blocks and moves
    // the size as it goes), and no page was ever written past the old
    // capacity. A tail holding a non-zero byte is a page cut short, and
    // `Corruption`.
    //
    // `extent_pages` is the growth granularity and must be non-zero.
    static StatusOr<std::unique_ptr<FilePageDevice>> Open(
        const std::string& path, std::uint32_t extent_pages = kDefaultExtentPages);

    std::uint32_t page_capacity() const noexcept override {
        return page_capacity_.load(std::memory_order_acquire);
    }
    std::uint32_t extent_pages() const noexcept { return extent_pages_; }
    const std::string& path() const noexcept { return path_; }

    Status ReadPage(PageId page_id, std::span<std::byte, kPageSize> out) override;
    // `preadv2` with `RWF_NOWAIT`: a page the operating system's cache holds
    // is copied out; one it does not hold answers "would wait", and the
    // kernel has by then queued its read. A kernel or file system that
    // refuses the flag is remembered and read with `pread` from then on.
    Status ReadPageNoWait(PageId page_id, std::span<std::byte, kPageSize> out,
                          bool* would_wait) override;
    // A `pread` into a buffer of this call's own, dropped: what it leaves is
    // the page in the operating system's cache. No lock, like every read
    // here; a write racing it tears bytes nobody keeps.
    void WarmPage(PageId page_id) noexcept override;
    // `posix_fadvise(WILLNEED)`: the kernel reads the page into its own cache
    // behind the call. No lock, and the answer is not kept.
    void StartRead(PageId page_id) noexcept override;
    bool AnswersWouldWait() const noexcept override {
        return !nowait_refused_.load(std::memory_order_relaxed);
    }
    // The file's descriptor and `page_id * kPageSize`, below the capacity.
    bool WarmTarget(PageId page_id, int* fd, std::uint64_t* offset) const noexcept override;
    Status WritePage(PageId page_id, std::span<const std::byte, kPageSize> in) override;

    // Overridden to move the whole run in one pread/pwrite: consecutive
    // page ids are consecutive file bytes, so a run needs no scatter/gather
    // at all. This is the concrete payoff of decision S5 (page.md section
    // 13) and the reason the run forms exist on the seam.
    Status ReadPageRun(PageId first_page_id, std::uint32_t nr_pages,
                       std::span<std::byte> out) override;
    Status WritePageRun(PageId first_page_id, std::uint32_t nr_pages,
                        std::span<const std::byte> in) override;

    Status EnsureCapacity(std::uint32_t nr_pages) override;

    // fsync, not fdatasync: after EnsureCapacity() the file's size and
    // block map have changed, and those are metadata (page.md section 14).
    Status Sync() override;
    // `fdatasync`: the pages' bytes, and no metadata a read of them does not
    // need (the timestamps a write moves). A growth is `Sync`'s.
    Status SyncData() override;
    // `sync_file_range(SYNC_FILE_RANGE_WRITE)` over the whole file: the
    // kernel starts writing the file's dirty pages that are not already
    // under writeback and the call returns - no wait for them, no device
    // cache flush, no file-system log force.
    Status StartWriteback() override;

private:
    FilePageDevice(FileDescriptor fd, std::string path, std::uint32_t extent_pages,
                   std::uint32_t page_capacity) noexcept;

    // Range-check against page_capacity(), then loop over the short
    // transfers pread/pwrite are permitted to return.
    Status ReadAt(PageId first_page_id, std::uint32_t nr_pages, std::byte* buffer);
    Status WriteAt(PageId first_page_id, std::uint32_t nr_pages, const std::byte* buffer);

    FileDescriptor fd_;
    std::string path_;
    std::uint32_t extent_pages_;
    // The bound every core reads and any core raises; the rise is published
    // with release after the file has the blocks, and read with acquire.
    std::atomic<std::uint32_t> page_capacity_;
    // Serialises `EnsureCapacity`'s grow (the header's concurrency
    // paragraph): a leaf, never held across a park.
    std::mutex grow_mu_;
    // Set once the kernel or the file system has refused `RWF_NOWAIT`:
    // every later `ReadPageNoWait` is a `ReadPage`. Relaxed - a reader that
    // misses the store asks once more and is refused the same way.
    std::atomic<bool> nowait_refused_{false};
};

}  // namespace kds::storage
