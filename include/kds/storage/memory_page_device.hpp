#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <functional>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "kds/base/injected_failure.hpp"
#include "kds/storage/page_device.hpp"

// The simulated PageDevice: the same contract as FilePageDevice, backed by
// process memory, with the failure modes a real disk has and a real disk
// will not produce on demand.
//
// This exists because rules.md section 4 makes deterministic simulation a
// first-class constraint: the whole engine must be runnable single-threaded
// under a simulated scheduler with I/O errors and torn writes injected, and
// docs/spec/page.md's testing requirements (sections 18-5 through 18-8) are
// written against exactly that. Every guarantee in wal.md is proven here
// before it is trusted on a real file.
//
// Three things are modelled that a plain in-memory buffer would not:
//
//  1. **Durability.** A write is visible to a later read immediately, but
//     is not *durable* until Sync(). Crash() throws away everything not yet
//     synced, which is what a power loss does. Capacity growth is durable
//     on the same schedule, so a crash between EnsureCapacity() and Sync()
//     correctly loses the extension - the case page.md section 14's
//     allocation floor exists to survive.
//
//  2. **Torn writes.** TearNextWrite(n) transfers only the first n bytes of
//     the next write and drops the rest, leaving the tail as whatever was
//     there before. This is what a checksum (page.md section 10) is for,
//     and what a WAL full-page image heals.
//
//  3. **I/O errors.** FailNext*(status) makes the next operation report a
//     given failure, so error paths are reachable in tests instead of
//     merely written.
//
// Storage is sparse: a page inside the capacity that was never written
// costs nothing and reads back as zeroes, matching a sparse file.
//
// The operation trace records one entry per call - including run
// transfers as a single entry, which is what makes it usable to assert
// that the background writer really did coalesce an id-sorted batch into
// one transfer (page.md section 18-7).
//
// Concurrency: **not core-local, and not unsynchronized** (AM-S2 R8). One
// device serves every core's store, so `page_device.hpp`'s contract - reads
// may run concurrently, including with each other - applies here, and the
// whole mutating surface is under `mu_` below. Three things are the stated
// exception, and each needs the device quiescent: the two accessors that
// hand out a reference (`trace()`, `stats()`), because a lock cannot cover
// a reference the caller still holds; and `Crash()`, which **lowers**
// `page_capacity_` to the durable one and is therefore the one place the
// monotonically rising bound `page_device.hpp` argues from does not hold.

namespace kds::storage {

class MemoryPageDevice final : public PageDevice {
public:
    enum class OpKind : std::uint8_t {
        kRead,
        kWrite,
        kSync,
        kGrow,
    };

    // One recorded device operation. For kSync, first_page_id/nr_pages are
    // 0; for kGrow, nr_pages is the new capacity.
    struct TraceEntry {
        OpKind kind;
        PageId first_page_id;
        std::uint32_t nr_pages;
    };

    struct Stats {
        std::uint64_t reads = 0;          // ReadPage/ReadPageRun calls
        std::uint64_t writes = 0;         // WritePage/WritePageRun calls
        std::uint64_t syncs = 0;
        std::uint64_t grows = 0;          // EnsureCapacity calls that actually grew
        std::uint64_t pages_read = 0;
        std::uint64_t pages_written = 0;
        // One-shot injections that actually fired. A driver that arms a
        // fault cannot otherwise tell whether it was consumed, and
        // "this error had an injected cause" is exactly what the
        // simulation harness's fault runs assert (`sim/faults.hpp`).
        std::uint64_t injections_fired = 0;
    };

    // `extent_pages` must be non-zero, same as FilePageDevice; the factory
    // exists because that check makes construction fallible (rules.md
    // section 1). `initial_pages` is a convenience for tests that do not
    // care about growth: it is rounded up and made durable immediately, as
    // if the device had been opened on an already-sized file.
    static StatusOr<std::unique_ptr<MemoryPageDevice>> Create(
        std::uint32_t extent_pages = kDefaultExtentPages, std::uint32_t initial_pages = 0);

    // Atomic loads, the one read this class answers outside `mu_`
    // (`rules.md` section 3's device row): any core grows the device, and a
    // store asks the bound on every allocation.
    std::uint32_t page_capacity() const noexcept override {
        return page_capacity_.load(std::memory_order_acquire);
    }
    std::uint32_t extent_pages() const noexcept { return extent_pages_; }

    // Capacity as of the last Sync() - what Crash() would revert to.
    std::uint32_t durable_page_capacity() const noexcept {
        return durable_page_capacity_.load(std::memory_order_acquire);
    }

    Status ReadPage(PageId page_id, std::span<std::byte, kPageSize> out) override;
    Status WritePage(PageId page_id, std::span<const std::byte, kPageSize> in) override;

    // Overridden so a run is one device operation, not nr_pages of them -
    // matching FilePageDevice's single pread/pwrite. That makes the trace
    // meaningful and makes an injected tear or failure apply to the run as
    // a whole, the way a partial physical transfer would.
    Status ReadPageRun(PageId first_page_id, std::uint32_t nr_pages,
                       std::span<std::byte> out) override;
    Status WritePageRun(PageId first_page_id, std::uint32_t nr_pages,
                        std::span<const std::byte> in) override;

    Status EnsureCapacity(std::uint32_t nr_pages) override;
    Status Sync() override;

    // ---- The no-wait read's twin (DE-Q9, DE-Q12) --------------------------
    //
    // A real device answers "would wait" by what the operating system's
    // cache holds, which no test can set. Here it is a mode, so a refusal is
    // reachable on one thread and in the same order on every run:
    //  - `kNever` (the default): `ReadPageNoWait` reads, as the base does.
    //  - `kUntilWarmed`: a page would wait until `WarmPage` names it, and one
    //    no-wait read **spends** that - so every pool miss made under a
    //    refusing fetch is refused once and admitted once.
    //  - `kAlways`: every no-wait read would wait and `WarmPage` changes
    //    nothing - the page a statement can only get by reading it
    //    synchronously.
    // A "would wait" answer transfers nothing: it is no entry in the trace,
    // no read in the statistics, and takes no injected failure.
    enum class NoWait : std::uint8_t { kNever, kUntilWarmed, kAlways };
    void SetNoWait(NoWait mode);
    Status ReadPageNoWait(PageId page_id, std::span<std::byte, kPageSize> out,
                          bool* would_wait) override;
    void WarmPage(PageId page_id) noexcept override;
    // Under `kUntilWarmed` every second page asked arrives, as `WarmPage`'s
    // does; the other is not there when the step reaches it.
    void StartRead(PageId page_id) noexcept override;
    // The pages asked, in order, since construction.
    std::vector<PageId> started_reads() const;
    bool AnswersWouldWait() const noexcept override {
        std::lock_guard<std::mutex> guard(mu_);
        return no_wait_ != NoWait::kNever;
    }
    // `ReadPageNoWait` calls answered "would wait", since construction.
    std::uint64_t would_wait_answers() const;
    // Reads made with no `ReadPageNoWait` to say they would not wait: what a
    // reactor stands still for. Meaningful until `ResetStats`.
    std::uint64_t waited_reads() const;

    // ---- Fault injection -------------------------------------------------

    // The next matching operation reports `status` and has no effect. Each
    // is one-shot; setting one twice replaces the pending injection. With
    // `skip`, that many matching operations pass first (BS-S3's N-th sweep).
    void FailNextRead(Status status, std::uint64_t skip = 0);
    void FailNextWrite(Status status, std::uint64_t skip = 0);
    void FailNextSync(Status status, std::uint64_t skip = 0);
    void FailNextGrow(Status status, std::uint64_t skip = 0);

    // The next write transfers only its first `prefix_bytes` bytes and then
    // stops, as an interrupted physical write would. The call still
    // reports OK - a torn write is not an error the device knows about,
    // which is the entire reason checksums exist. `prefix_bytes` is clamped
    // to the transfer size; 0 means the write is lost entirely.
    void TearNextWrite(std::size_t prefix_bytes);

    // Disarms every pending injection. For a driver that injects during
    // one phase and needs the next phase clean: a one-shot fault that was
    // never consumed would otherwise fire into the phase that must not
    // have faults in it (the simulator's quiescence probe).
    void ClearInjections() noexcept;

    // Discards every write and every capacity growth since the last
    // Sync(), modelling power loss. Injections and the trace are left
    // alone; call ClearTrace() too if the trace should start fresh.
    void Crash();

    // **Power lost at a page write** (BS-S4, BS-A9): the (skip+1)th page
    // write from now is the one in flight when the power goes - it does not
    // land as asked - and from it on every operation fails with no effect,
    // as a device with no power does. `on_loss` runs once, at that instant,
    // so a caller can take the log's power with it. A store writes back and
    // syncs in one call, so this is the only instant unsynced page writes
    // exist to be cut among. `Crash()` and `CrashPersisting()` restore power.
    void LosePowerAtWrite(std::uint64_t skip, std::function<void()> on_loss);
    bool power_lost() const noexcept;

    // **What the platter kept** (BS-S4): of the page writes since the last
    // Sync(), the in-flight one of a power loss among them, an arbitrary
    // subset persists - each kept or lost by a hash of `seed` and its id -
    // and, with `tear`, one in-flight page lands torn at a sector boundary:
    // the new image's first 512 x k bytes over the old one. One pending
    // image is kept per page, so a page written twice since the sync
    // persists as its latest image or not at all. Capacity reverts as
    // `Crash()`'s does, and a page past it is lost.
    struct PowerCut {
        std::size_t unsynced = 0;      // pending page writes the cut met
        std::size_t kept = 0;          // of them, persisted
        std::size_t in_flight = 0;     // of them, the power loss's in-flight run
        std::optional<PageId> torn;    // the in-flight one persisted torn, if any
        std::size_t kept_torn = 0;     // of `kept`, torn by `tear_kept`
        // The image the torn write carried: what the page's class is read
        // off, since the frame may be freed or re-created after the cut.
        std::optional<std::array<std::byte, kPageSize>> torn_written;
    };
    // `tear_kept` widens the tear beyond the in-flight page: about half of
    // the kept pages whose new image it answers true for land torn too, as a
    // drive may leave any write it had not synced.
    using TearKept = std::function<bool(std::span<const std::byte, kPageSize>)>;
    PowerCut CrashPersisting(std::uint64_t seed, bool tear, const TearKept& tear_kept = {});

    // ---- Instrumentation -------------------------------------------------

    // **Unguarded, and they are the exception `mu_` names**: a lock here
    // would end at the return and the caller holds the reference past it,
    // so both need the device quiescent - after a join, or between rounds
    // of a rig that barriers its threads (`am_s2_pin_protocol_test.cpp`).
    const Stats& stats() const noexcept { return stats_; }
    const std::vector<TraceEntry>& trace() const noexcept { return trace_; }
    // These two are **mutators**, not accessors, so they take the latch like
    // every other one: `ClearInjections()` is the same shape. The reference
    // argument above does not apply - nothing escapes.
    void ClearTrace() noexcept {
        std::lock_guard<std::mutex> guard(mu_);
        trace_.clear();
    }
    void ResetStats() noexcept {
        std::lock_guard<std::mutex> guard(mu_);
        stats_ = Stats{};
    }

private:
    using Page = std::array<std::byte, kPageSize>;

    MemoryPageDevice(std::uint32_t extent_pages, std::uint32_t page_capacity) noexcept;

    // Current contents of `page_id`: the pending write if there is one,
    // else the durable image, else zeroes. Never null.
    const Page& CurrentPage(PageId page_id) const;

    // Rounds `nr_pages` up to a whole extent, clamped at kMaxPageCount.
    std::uint32_t RoundUpToExtent(std::uint32_t nr_pages) const noexcept;

    std::uint32_t extent_pages_;
    // Written under `mu_` only (grow, sync, crash); read without it by the
    // two accessors above, so atomic. The grow itself needs no lock of its
    // own here - `mu_` already serialises it with everything else.
    std::atomic<std::uint32_t> page_capacity_;
    std::atomic<std::uint32_t> durable_page_capacity_;

    // Sparse, and split so Crash() can drop exactly the un-synced half.
    // Reads see pending_ overlaid on durable_.
    // **Guards every mutating operation below** (AM-S2 R8). One device
    // serves every core's store, so two threads reach `ReadPageRun`
    // concurrently, where the trace `push_back` reallocates a vector and
    // `stats_` fields increment.
    //
    // Coarse on purpose: this is the test and simulator device, the
    // simulator is single-threaded so the mutex is uncontended there, and a
    // finer split would buy nothing measurable against a memcpy. The two
    // accessors that hand out references - `trace()`, `stats()` - are
    // deliberately **not** guarded, because a caller holding the reference
    // is outside any lock this could take; what they require is a quiescent
    // device, which is a join for most callers and a round barrier with
    // every faulter parked for `am_s2_pin_protocol_test.cpp`. Everything
    // else, `ClearTrace()`/`ResetStats()` included, takes the latch.
    mutable std::mutex mu_;

    std::unordered_map<PageId, Page> durable_;
    std::unordered_map<PageId, Page> pending_;

    NoWait no_wait_ = NoWait::kNever;
    std::vector<PageId> started_;            // `StartRead`'s pages
    std::uint64_t no_wait_reads_ = 0;  // `ReadPageNoWait` calls that read
    std::unordered_set<PageId> warmed_;  // `kUntilWarmed`'s pages a `WarmPage` named
    std::uint64_t would_wait_answers_ = 0;
    InjectedFailure fail_next_read_;
    InjectedFailure fail_next_write_;
    InjectedFailure fail_next_sync_;
    InjectedFailure fail_next_grow_;
    std::optional<std::size_t> tear_next_write_;

    // A power loss armed (`LosePowerAtWrite`), and once it struck, the run
    // that was in flight, page by page.
    std::optional<std::uint64_t> power_loss_skip_;
    std::function<void()> on_power_loss_;
    bool power_lost_ = false;
    std::vector<std::pair<PageId, Page>> in_flight_;
    Stats stats_;
    std::vector<TraceEntry> trace_;
};

}  // namespace kds::storage
