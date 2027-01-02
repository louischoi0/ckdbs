#pragma once

#include <cstdint>
#include <span>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_write_fence.hpp"

// The block-device seam: "move these 8 KiB between a frame and stable
// storage". This is the layer *below* the buffer pool, and the boundary
// rules.md section 4 requires all file/disk I/O to cross through, so the
// whole engine can run under deterministic simulation with fault injection
// (see MemoryPageDevice for the simulated implementation).
//
// Deliberately not modelled here: which page ids exist or are free (that
// is the SpaceManager, page.md section 5), caching, pinning, dirty
// tracking, checksums, and the WAL flush gate (all buffer-pool concerns,
// page.md sections 6-10). A PageDevice is pure addressed I/O over a flat
// page-indexed space.
//
// Synchronous: every call blocks its calling thread. Each operation is
// shaped so an async variant (page.md section 12) could be added beside it
// without moving the boundary: the caller always owns the buffer, the
// buffer always outlives the call, and nothing returns a span into
// device-owned memory.
//
// The run forms exist because docs/spec/page.md section 13 names them as the
// concrete payoff of the single-file layout (S5): page-id order is
// literally file order, so an id-sorted batch of adjacent pages is one
// sequential transfer. The default implementations just loop, so an
// implementation only overrides them when it can actually do better.
//
// Concurrency: **one instance serves every core's store** - `Expeditor`
// hands the same reference to each `CoreRuntime::Open` - and it is on
// `rules.md` section 3's declared shared list. **Any core grows it**, and
// an implementation owes the synchronisation that takes (operator,
// 2026-09-08): a peer allocating through the instance's free map reaches
// `EnsureCapacity`, so `page_capacity()` is an atomic load of a bound that
// only rises - a reader with a stale value under-reads
// the bound and faults nothing it should not - and the grow itself is
// serialised inside the device, so two cores running off the end at once
// produce one grow. How each implementation does that is its own
// header's to state.
//
// **Reads are concurrent** (AM-S2 R8, AM-R11): one device serves every
// core's store, so `ReadPage`/`ReadPageRun` may be called concurrently,
// including with each other, and an implementation owes internal
// synchronisation for whatever state they touch. `MemoryPageDevice` takes a
// latch over its whole mutating surface; `FilePageDevice` holds no per-read
// state - every transfer is a `pread`/`pwrite` at an offset computed from
// the page id (`file_page_device.cpp`'s `ReadAt`, `WriteAt`). Growth is the
// device's own to serialise, per the paragraph above; write and sync remain
// the caller's, and nothing here promises they are safe against a
// concurrent read.

namespace kds::storage {

// Proposed default growth unit, from page.md section 5: 64 pages = 512 KiB
// per extent. Marked [OPEN: size] there, so this is a default that
// implementations take as a parameter - not a constant anything may
// depend on.
inline constexpr std::uint32_t kDefaultExtentPages = 64;

class PageDevice {
public:
    virtual ~PageDevice() = default;

    // How many pages of backing space currently exist. Page ids in
    // [0, page_capacity()) are addressable; ids at or beyond it are not,
    // until EnsureCapacity() grows the device. This is allocated space,
    // not used space - a page inside the capacity that has never been
    // written reads back as zeroes.
    virtual std::uint32_t page_capacity() const noexcept = 0;

    // Reads page `page_id` into `out`. Fails with OutOfRange if page_id is
    // at or beyond page_capacity(), IoError on a device failure.
    virtual Status ReadPage(PageId page_id, std::span<std::byte, kPageSize> out) = 0;

    // ---- A read that does not wait (DE-Q9) --------------------------------
    //
    // Reads `page_id` into `out` **only if the device can hand it over
    // without waiting**. `*would_wait` is set where it could not; `out` is
    // then unspecified and the call has transferred nothing a caller may
    // use. An implementation that answers "would wait" has, where it can,
    // started the read, so a later call finds the page sooner. Failures are
    // `ReadPage`'s.
    //
    // **The default cannot tell and reads**: a device with no way to ask
    // behaves as it always has, and its caller is never refused a page.
    // Callable wherever `ReadPage` is.
    virtual Status ReadPageNoWait(PageId page_id, std::span<std::byte, kPageSize> out,
                                  bool* would_wait) {
        *would_wait = false;
        return ReadPage(page_id, out);
    }

    // Whether `ReadPageNoWait` can still answer "would wait" here. `false` -
    // the default, and a file whose kernel refused the read that does not
    // wait - is "it reads in place", so a caller that must never read on its
    // reactor (a `WARM`'s pass, `docs/spec/page.md` §12.3) asks this before
    // it fetches. An answer of yes may turn to no, never back.
    virtual bool AnswersWouldWait() const noexcept { return false; }

    // Brings `page_id` to where a later `ReadPageNoWait` finds it, waiting
    // for the device as long as that takes, and returns nothing: the caller
    // that wants the page reads it, and reads the failure with it. The
    // bytes go nowhere a caller can see - no second image of a page leaves
    // this seam. Called by the disk queue's backends
    // (`storage/thread_disk_queue.hpp`, `storage/sim_disk_queue.hpp`),
    // concurrently with every other operation here; the default, for a device whose `ReadPageNoWait` never waits,
    // does nothing.
    virtual void WarmPage(PageId /*page_id*/) noexcept {}

    // **Starts the read `WarmPage` waits for, and returns** (IO-AF-001,
    // `docs/spec/page.md` §12.1): a page asked ahead of the step that named it.
    // What it leaves is what `WarmPage` leaves, once the device is done; a page
    // past the capacity, and a device that cannot, leave nothing. Nobody is told
    // when it ends, and no later read depends on it. The default does nothing.
    virtual void StartRead(PageId /*page_id*/) noexcept {}

    // Where `WarmPage(page_id)`'s read would go, for a backend that makes it
    // itself (B-ring, `storage/ring_disk_queue.hpp`): a descriptor and a byte
    // offset a read of `kPageSize` bytes at which is that page's warm read.
    // `false` - the default, and a page past the capacity - is "make it with
    // `WarmPage`". The descriptor is the device's and outlives every request
    // the disk queue holds (the queue stops before the device goes).
    virtual bool WarmTarget(PageId /*page_id*/, int* /*fd*/,
                            std::uint64_t* /*offset*/) const noexcept {
        return false;
    }

    // Writes `in` to page `page_id`. Not durable until Sync(). Same
    // failure modes as ReadPage().
    virtual Status WritePage(PageId page_id, std::span<const std::byte, kPageSize> in) = 0;

    // Reads/writes `nr_pages` consecutive pages starting at
    // `first_page_id`. The buffer must be exactly nr_pages * kPageSize
    // bytes; InvalidArgument otherwise. A partial failure leaves an
    // unspecified prefix transferred - callers treat a failed run as "the
    // whole run is unknown" and retry or fail out, which is what both the
    // prefetch path and the background writer do anyway.
    virtual Status ReadPageRun(PageId first_page_id, std::uint32_t nr_pages,
                               std::span<std::byte> out);
    virtual Status WritePageRun(PageId first_page_id, std::uint32_t nr_pages,
                                std::span<const std::byte> in);

    // Grows backing space so page_capacity() >= nr_pages. Never shrinks
    // (truncation is a recorded non-goal for v1, page.md section 14), so
    // calling it with a value at or below the current capacity succeeds and
    // does nothing. Fails with InvalidArgument above the kMaxPageCount
    // design ceiling, OutOfSpace if the underlying store cannot reserve the
    // blocks.
    //
    // Crash-safe ordering is the caller's (page.md section 14): no record
    // precedes an extension, and a crash between it and first use leaves
    // pages the allocation floor re-absorbs at recovery. Extension is
    // idempotent.
    virtual Status EnsureCapacity(std::uint32_t nr_pages) = 0;

    // Makes every previously written page - and the device's own size
    // metadata after a growth - durable.
    virtual Status Sync() = 0;

    // **The data alone** (WAL-AF-001-S2): every previously written page's
    // bytes durable, and of the device's metadata only what reading them
    // back needs - `fdatasync`'s contract. Whoever grew the device and needs
    // the growth durable calls `Sync`. A device with one kind of sync
    // answers with it.
    virtual Status SyncData() { return Sync(); }

    // **Writeback started, nothing waited for** (WAL-AF-001-S2): asks the
    // device to begin writing what was written to it and is not yet on its
    // way, and returns. Nothing is durable by it: that is `Sync`'s and
    // `SyncData`'s word alone. A device with nothing of its own to start
    // does nothing.
    virtual Status StartWriteback() { return Status::OK(); }

    // ---- The backup copier's fence (BR, `page_write_fence.hpp`) --------
    //
    // An implementation whose writes can interleave with a concurrent read
    // of the same bytes brackets every write with a `WriteScope` on this
    // fence (`FilePageDevice`); one whose operations already exclude each
    // other whole needs nothing (`MemoryPageDevice`'s device mutex). The
    // copier arms it and reads through `ReadPageRunFenced`.
    PageWriteFence& write_fence() noexcept { return write_fence_; }
    Status ReadPageRunFenced(PageId first_page_id, std::uint32_t nr_pages,
                             std::span<std::byte> out) {
        write_fence_.BeginRead(first_page_id, nr_pages);
        Status s = ReadPageRun(first_page_id, nr_pages, out);
        write_fence_.EndRead();
        return s;
    }

protected:
    PageWriteFence write_fence_;
};

// ---- Shared argument validation ----------------------------------------
//
// Every implementation owes callers the same answers for the same bad
// arguments, so the checks live here rather than being reimplemented (and
// drifting) per device.

// Rejects an empty run, and one that runs past `capacity`. The addition is
// done widened: first_page_id + nr_pages can overflow u32 near the top of
// the id space, and a wrapped range would silently address low pages.
// Since no implementation may report a capacity above kMaxPageCount, this
// enforces the design ceiling too.
Status CheckPageRunRange(PageId first_page_id, std::uint32_t nr_pages, std::uint32_t capacity);

// Rejects a buffer that is not exactly nr_pages * kPageSize bytes.
Status CheckPageRunBuffer(std::uint32_t nr_pages, std::size_t buffer_bytes);

}  // namespace kds::storage
