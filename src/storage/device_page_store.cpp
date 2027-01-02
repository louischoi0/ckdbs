#include "kds/storage/device_page_store.hpp"

#include "kds/storage/miss_refusal.hpp"

#include <unordered_set>

#include "kds/sched/checkpoint_census.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/base/contention.hpp"
#include "kds/base/current_core.hpp"
#include "kds/base/fail_stop.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#ifndef NDEBUG
#include <execinfo.h>
#endif

#include "kds/storage/free_map.hpp"
#include "kds/storage/page_header.hpp"

// A free slot is poisoned under ASan (BE-R1), so a span kept past its frame's
// reclaim is a hard stop. No-ops in any other build.
#if defined(__SANITIZE_ADDRESS__)
#include <sanitizer/asan_interface.h>
#define KDS_ASAN_POISON(addr, size) ASAN_POISON_MEMORY_REGION((addr), (size))
#define KDS_ASAN_UNPOISON(addr, size) ASAN_UNPOISON_MEMORY_REGION((addr), (size))
#else
#define KDS_ASAN_POISON(addr, size) ((void)(addr), (void)(size))
#define KDS_ASAN_UNPOISON(addr, size) ((void)(addr), (void)(size))
#endif

namespace kds::storage {

namespace {

// "Never written" as the device shows it: every byte zero. The miss path
// and CreateAt ask the same question and must answer it the same way.
bool PageIsAllZero(std::span<const std::byte, kPageSize> page) noexcept {
    return std::all_of(page.begin(), page.end(), [](std::byte b) { return b == std::byte{0}; });
}

// Erase-and-broadcast on **every** exit from `FetchPinned`'s load window,
// including one an exception takes. The window is the only place the
// structure latch is dropped mid-operation, and an id left behind in
// `loading_` is not a leak that costs memory: every later fetch of that
// page finds it in flight and parks on the condition variable for the life
// of the process, because the thread that would have woken them is gone.
// `std::make_unique<Page>()` inside the device read is enough to make that
// reachable, and the build enables exceptions.
class LoadingGuard {
public:
    LoadingGuard(std::unique_lock<FrameTableLatch>& hold, std::unordered_set<PageId>& loading,
                 std::condition_variable_any& done, PageId page_id) noexcept
        : hold_(hold), loading_(loading), done_(done), page_id_(page_id) {}
    LoadingGuard(const LoadingGuard&) = delete;
    LoadingGuard& operator=(const LoadingGuard&) = delete;
    ~LoadingGuard() {
        // Re-taken here rather than by the caller, so the erase and the
        // broadcast are reached by the normal path and by unwinding alike.
        if (!hold_.owns_lock()) hold_.lock();
        loading_.erase(page_id_);
        // Both arms: a waiter never woken because this load *failed* would
        // sleep until some unrelated fault happened to wake it.
        done_.notify_all();
    }

private:
    std::unique_lock<FrameTableLatch>& hold_;
    std::unordered_set<PageId>& loading_;
    std::condition_variable_any& done_;
    PageId page_id_;
};

// **DO-Q1 (a): a hold of the structure latch proportional to the pool**,
// timed into `Contention::FrameTableWalk`. `WalkTimer` times a span inside a
// hold its caller already took (an insert that rehashes); `WalkHold` takes
// the hold itself and times all of it, its destructor's record running
// before its guard member releases. Unarmed (a null latch) times nothing.
class WalkTimer {
public:
    explicit WalkTimer(bool armed) noexcept : armed_(armed) {
        if (armed_) start_ = std::chrono::steady_clock::now();
    }
    ~WalkTimer() {
        if (armed_) Contention::FrameTableWalk(NsSince(start_));
    }
    WalkTimer(const WalkTimer&) = delete;
    WalkTimer& operator=(const WalkTimer&) = delete;

private:
    bool armed_;
    std::chrono::steady_clock::time_point start_{};
};

class WalkHold {
public:
    explicit WalkHold(FrameTableLatch* latch) noexcept
        : guard_(latch), timer_(latch != nullptr) {}

private:
    FramesGuard guard_;  // declared first: destroyed after the timer records
    WalkTimer timer_;
};

#ifndef NDEBUG
// Whether inserting one more element rehashes `map`: libstdc++'s
// `_M_need_rehash`, `size + 1 > floor(buckets * max_load_factor)` in
// `double`, exact for a map that is never shrunk (a reserve sets the
// threshold a growth does). Debug only: E3's premise, asserted.
template <typename Map>
bool WouldRehash(const Map& map) noexcept {
    return static_cast<double>(map.size() + 1) >
           static_cast<double>(map.bucket_count()) * static_cast<double>(map.max_load_factor());
}
#endif

// **Not written under `kSkipPinned`** (DX-Q2 (a)): a frame pinned when the
// writeback asks may be this thread's, mid-write. One test for the claim and
// for the batch's log gate, so the gate leaves out exactly what no run
// claims. Asked under the structure latch.
bool LeftPinned(DevicePageStore::HeldFrames held, std::uint32_t pins) noexcept {
    return held == DevicePageStore::HeldFrames::kSkipPinned && pins != 0;
}

}  // namespace

DevicePageStore::DevicePageStore(PageDevice& device, PageId first_new_page_id) noexcept
    : device_(device), next_new_page_id_(first_new_page_id), system_floor_(first_new_page_id) {}

const DevicePageStore::Page& DevicePageStore::AbsentRegionPage() noexcept {
    static const Page kZero{};
    return kZero;
}

void DevicePageStore::AssertNotUnderMapHold(const char* reader) const noexcept {
#ifndef NDEBUG
    if (HoldsLatch(map_latch())) {
        std::fprintf(stderr,
                     "DevicePageStore: %s was called from inside the free map's own hold. The "
                     "latch is not recursive (base/latch.hpp), so this would hang; call the "
                     "Locked form instead (AM-S3).\n",
                     reader);
        std::abort();
    }
#else
    (void)reader;
#endif
}

void DevicePageStore::AssertOrderBeforeFrames(const char* site) const noexcept {
#ifndef NDEBUG
    if (HoldsLatch(map_latch())) {
        std::fprintf(stderr,
                     "DevicePageStore: %s took the frame table while holding the free map. The "
                     "declared order is frames then map, never the reverse (AM-S3, "
                     "device_page_store.hpp); this is the inversion that would deadlock against "
                     "an allocator on another core.\n",
                     site);
        std::abort();
    }
#else
    (void)site;
#endif
}

Status DevicePageStore::LoadRegionIfPresent(std::uint32_t region) {
    const PageId free_id = FreeMapPageIdFor(FreeMapRegionBase(region));
    if (device_.page_capacity() <= free_id) return Status::OK();

    MapRegion pages;
    bool saw_headerless = false;
    auto view = std::span<std::byte, kPageSize>(pages.free_map);
    if (Status s = device_.ReadPage(free_id, view); !s.ok()) return s;
    // An all-zero page reads back as page_type kInvalid, which is what a
    // sparse never-written page looks like: this region was never created,
    // and looking must not create it.
    if (RawPageType(view) == static_cast<std::uint8_t>(PageType::kInvalid)) return Status::OK();
    if (Status s = ValidateFreeMapPage(view); !s.ok()) return s;

    // The headerless bitmap is loaded **only if the device holds one**
    // (FM6): nothing at that id reads as kInvalid, which means "no
    // headerless pages in this region" and needs no bitmap to say.
    const PageId headerless_id = HeaderlessMapPageIdFor(FreeMapRegionBase(region));
    if (device_.page_capacity() > headerless_id) {
        auto loaded = std::make_unique<Page>();
        auto hview = std::span<std::byte, kPageSize>(*loaded);
        if (Status s = device_.ReadPage(headerless_id, hview); !s.ok()) return s;
        if (RawPageType(hview) != static_cast<std::uint8_t>(PageType::kInvalid)) {
            if (Status s = ValidateFreeMapPage(hview, PageType::kHeaderlessMap); !s.ok()) {
                return s;
            }
            pages.headerless_map = std::move(loaded);
            // Set below, under the hold that publishes the region (AM-S3):
            // `any_headerless_` must never read true while the region is
            // absent from the map in the direction a reader relies on.
            saw_headerless = true;
        }
    }

    // **A headerless bit for an id the free map calls free is cleared**, and
    // the region owes a write of both. A flush writes the headerless map and
    // syncs before it writes the free map (the map write order, above
    // `FlushMaps`), so a cut between the two leaves exactly this state.
    // `IsHeaderless` already reads such an id as headered, but the bit would
    // outlive it: the cursor reissues the id as a headered page, which would
    // then be written unstamped, read unverified, and refused by a later
    // `FreePage` as headerless. Cleared, the next flush's headerless write
    // carries the clear ahead of any free bit the reissue sets.
    if (pages.headerless_map != nullptr) {
        const auto free_bits = std::span<const std::byte, kPageSize>(pages.free_map);
        const auto headerless_bits = std::span<std::byte, kPageSize>(*pages.headerless_map);
        for (std::uint32_t bit = 0; bit < kFreeMapBitsPerPage; ++bit) {
            if (FreeMapIsAllocated(headerless_bits, bit) && !FreeMapIsAllocated(free_bits, bit)) {
                FreeMapRelease(headerless_bits, bit);
                pages.dirty = true;
                pages.headerless_dirty = true;
            }
        }
    }

    // **Published under the map hold, and the loser keeps the winner's**
    // (AM-S3); every device read above ran outside it. `try_emplace`: two
    // cores can read the same region at once, and the second must not
    // replace a bitmap the first has already handed out.
    AssertNotUnderMapHold("LoadRegionIfPresent");
    LatchGuard map(map_latch());
    auto [it, inserted] = map_regions_.try_emplace(region, std::move(pages));
    if (inserted) {
        allocated_pages_ +=
            FreeMapCountAllocated(std::span<const std::byte, kPageSize>(it->second.free_map));
        if (saw_headerless) any_headerless_.store(true, std::memory_order_release);
    }
    return Status::OK();
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::EnsureHeaderlessMap(PageId page_id) {
    auto region = EnsureRegionResident(FreeMapRegionOf(page_id));
    if (!region.ok()) return region.status();
    // **The grow runs before the hold, unconditionally** (AM-S3): device
    // work never runs under a latch, and `EnsureCapacity` is idempotent and
    // a comparison when the file is already large enough.
    const PageId headerless_id = HeaderlessMapPageIdFor(page_id);
    if (Status s = device_.EnsureCapacity(headerless_id + 1); !s.ok()) return s;

    // `region.value()` stays valid across the drop: `map_regions_` is a
    // `std::map`, which never invalidates a pointer to an existing element
    // on insert.
    //
    // **Under the map hold** (AM-S3): the headerless bitmap is a
    // `unique_ptr` installed lazily (FM6), and an unlatched install would be
    // a pointer store racing every `IsHeaderless` read of it.
    AssertNotUnderMapHold("EnsureHeaderlessMap");
    LatchGuard map(map_latch());
    if (region.value()->headerless_map == nullptr) {
        InstallEmptyHeaderlessMapLocked(*region.value(), headerless_id);
    }
    return std::span<std::byte, kPageSize>(*region.value()->headerless_map);
}

void DevicePageStore::InstallEmptyHeaderlessMapLocked(MapRegion& region, PageId headerless_id) {
    // The id is claimed *here*, as the page is placed, so the free map never
    // says a page exists whose bytes have not been written. It cannot have
    // been taken in the meantime: every allocation path skips a bitmap id by
    // arithmetic.
    FreeMapAllocate(std::span<std::byte, kPageSize>(region.free_map),
                    FreeMapBitIndexOf(headerless_id));
    ++allocated_pages_;
    auto made = std::make_unique<Page>();
    FormatFreeMapPage(std::span<std::byte, kPageSize>(*made), PageType::kHeaderlessMap);
    region.headerless_map = std::move(made);
    region.dirty = true;
    region.headerless_dirty = true;
    any_headerless_.store(true, std::memory_order_release);
}

StatusOr<DevicePageStore::MapRegion*> DevicePageStore::EnsureRegionResident(
    std::uint32_t region) {
    // **The lookup is under the map hold, the device work is not** (AM-S3),
    // `FetchPinned`'s retry idiom: an unlatched `std::map` insertion races
    // every other core's `find`, which is undefined behaviour
    // (`tests/free_map_race_test.cpp` pins it). One frame table serves every
    // core, so there is one copy of each map page (AW-S1b).
    {
        AssertNotUnderMapHold("EnsureRegionResident");
        LatchGuard map(map_latch());
        if (auto it = map_regions_.find(region); it != map_regions_.end()) return &it->second;
    }

    // Outside the hold: this reads the device, and may grow the file.
    // `LoadRegionIfPresent` takes the hold itself for its own insertion.
    if (Status s = LoadRegionIfPresent(region); !s.ok()) return s;
    {
        LatchGuard map(map_latch());
        if (auto it = map_regions_.find(region); it != map_regions_.end()) return &it->second;
    }

    // FM5: the region does not exist, so this is where the map grows.
    const PageId free_id = FreeMapPageIdFor(FreeMapRegionBase(region));
    const PageId headerless_id = HeaderlessMapPageIdFor(FreeMapRegionBase(region));
    if (headerless_id >= kMaxPageCount) {
        return Status::OutOfSpace("DevicePageStore: free-map region " + std::to_string(region) +
                                  " lies beyond the " + std::to_string(kMaxPageCount) +
                                  "-page design ceiling");
    }
    if (Status s = device_.EnsureCapacity(headerless_id + 1); !s.ok()) return s;

    // **A headerless map the device already holds is replaced, not ignored**
    // (the audit's G18). The region is absent because its free-map page reads
    // as zeroes, but its headerless map can be durable all the same: a flush
    // writes and syncs the headerless map before the free map, and a cut
    // between the two loses the free map of a region whose first flush that
    // was. Left on the device, the stale bits outlive the re-created region:
    // once its new free map lands, the next mount loads them, and an id the
    // cursor reissued as a headered page reads as headerless - written
    // unstamped, read unverified, past both WAL gates. So any non-zero image
    // there (valid or torn) gets an empty map in its place - installed as
    // `EnsureHeaderlessMap` installs one, below - owed by the region's first
    // flush, which writes and syncs it before any free bit of the region
    // lands (the map write order above `FlushMaps`). The read is device work,
    // so outside the hold; a region is created once per 64 Ki pages.
    bool stale_headerless = false;
    {
        auto read = std::make_unique<Page>();
        auto rview = std::span<std::byte, kPageSize>(*read);
        if (Status s = device_.ReadPage(headerless_id, rview); !s.ok()) return s;
        stale_headerless =
            std::any_of(rview.begin(), rview.end(), [](std::byte b) { return b != std::byte{0}; });
    }

    MapRegion pages;
    auto view = std::span<std::byte, kPageSize>(pages.free_map);
    FormatFreeMapPage(view);
    // The region's own free map, marked in itself - self-referential and
    // terminating, which is the property FM1's placement arithmetic exists
    // to give (free_map.hpp's placement note).
    //
    // **The headerless id is not marked**, because under FM6 no page is
    // there yet, and an allocated id whose bytes were never written is the
    // signature of a torn creation (the simulation harness's integrity
    // sweep refuses it). Both allocation paths skip a bitmap id by
    // arithmetic (IsMapPageId), so no reservation is needed.
    // Except over a stale map (above), which installs one at publication.
    FreeMapAllocate(view, FreeMapBitIndexOf(free_id));
    pages.dirty = true;

    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("pagestore", "free-map region " + std::to_string(region) +
                                     " created, covering ids " +
                                     std::to_string(FreeMapRegionBase(region)) + ".." +
                                     std::to_string(FreeMapRegionBase(region) + kFreeMapBitsPerPage - 1));
    }
    // **Published under the hold, and the loser of a race keeps the
    // winner's region** (AM-S3): two cores can both find it absent and both
    // grow the file, and the second must not replace a map the first may
    // already have set bits in. `allocated_pages_` is bumped here, not where
    // the bit was set, so a loser does not double-count the map page.
    LatchGuard map(map_latch());
    auto [it, inserted] = map_regions_.try_emplace(region, std::move(pages));
    if (inserted) {
        ++allocated_pages_;
        if (stale_headerless) InstallEmptyHeaderlessMapLocked(it->second, headerless_id);
    }
    return &it->second;
}

StatusOr<std::unique_ptr<DevicePageStore>> DevicePageStore::Open(PageDevice& device,
                                                                 FrameCapacity capacity,
                                                                 PageId first_new_page_id) {
    if (capacity.frames == 0) {
        return Status::InvalidArgument(
            "DevicePageStore: a pool of 0 frames; buffer_pool_frames is the pool's maximum and "
            "there is no unbounded pool");
    }
    auto store = std::unique_ptr<DevicePageStore>(new DevicePageStore(device, first_new_page_id));
    store->capacity_ = capacity.frames;
    store->configured_capacity_ = capacity.frames;
    // Every chunk the configured capacity can need, now (`chunks_` says why).
    store->chunks_ =
        std::make_unique<FrameChunk[]>((capacity.frames + kFrameChunk - 1) / kFrameChunk);
    // **The frame table sized once, too** (DO's E3, DO-Q4 (a)): the table
    // never holds more than the configured capacity, so no insert rehashes
    // it under the structure latch - a hold of every node that grew with
    // the pool, 12 ms at 1 Mi frames on DO-S0's host. A bucket a frame.
    store->frames_.reserve(store->configured_capacity_);

    // Region 0 always exists - it holds the superblock, both of its own
    // bitmaps and the catalog's fixed roots - so it is loaded, or created, rather
    // than merely looked for. A device too small to hold page 1, or one
    // whose page 1 reads as never-written, is a fresh database: neither
    // carries any allocation.
    if (auto region = store->EnsureRegionResident(0); !region.ok()) return region.status();

    // Every further region the file is large enough to hold. Loading them
    // all is what lets IsAllocated and IsHeaderless stay `const noexcept`
    // over a map that is no longer one page: a region absent from the
    // cache is then a region that does not exist, and reads as empty
    // rather than as unknown. A torn map page refuses the mount here, as a
    // torn catalog page does (RV3), rather than surfacing mid-statement.
    // A database that fits in one region never enters the loop body.
    for (std::uint32_t region = 1;; ++region) {
        const PageId free_id = FreeMapPageIdFor(FreeMapRegionBase(region));
        if (free_id >= kMaxPageCount || device.page_capacity() <= free_id) break;
        if (Status s = store->LoadRegionIfPresent(region); !s.ok()) return s;
    }

#ifndef NDEBUG
    // MG05: `KDS_TEST_FRAME_BUDGET=<n>` puts every debug-build store under
    // eviction pressure; env rather than config so it reaches every
    // fixture's store. It only lowers the capacity, and never below the
    // working minimum (BE-R3), which would refuse correct traffic.
    if (const char* budget = std::getenv("KDS_TEST_FRAME_BUDGET"); budget != nullptr) {
        const long parsed = std::strtol(budget, nullptr, 10);
        if (parsed > 0) {
            const std::size_t lowered =
                std::max<std::size_t>(static_cast<std::size_t>(parsed), kWorkingMinimumFrames);
            store->capacity_ = std::min(store->capacity_, lowered);
        }
    }
    // AM-S1: `KDS_TEST_PAGE_LATCH=1` arms the page latch on every
    // debug-build store, so one `ctest` run checks the nesting rules
    // (re-entrancy, never an upgrade) against every access pattern in the
    // suite.
    if (const char* armed = std::getenv("KDS_TEST_PAGE_LATCH"); armed != nullptr) {
        if (std::strtol(armed, nullptr, 10) > 0) {
            store->latch_forced_ = true;  // the assembly's SetLatchArmed cannot undo it
            store->SetLatchArmed(true);
        }
    }
#endif
    return store;
}

bool DevicePageStore::IsHeaderless(PageId page_id) const noexcept {
    // FM6 / D2(a). This predicate sits on the fault path, the write-back
    // path and the WAL gate, and for a database with no Waystone directory
    // - which has no headerless page anywhere, `waystone_dir.cpp` being the
    // engine's only creator of them - the answer is no, with no lookup.
    if (!any_headerless_.load(std::memory_order_acquire)) return false;
    // A map page's class is arithmetic, never a lookup: answering by reading
    // a map would recurse if a map page were the question (page.md §5).
    // Both bitmap classes are headered, so the answer is no.
    if (IsMapPageId(page_id)) return false;
    AssertNotUnderMapHold("IsHeaderless");
    LatchGuard map(map_latch());
    return IsHeaderlessLocked(page_id);
}

bool DevicePageStore::IsHeaderlessLocked(PageId page_id) const noexcept {
    if (IsMapPageId(page_id)) return false;
    // `IsAllocatedLocked`, not `IsAllocated`: this already holds the map
    // latch, which is not recursive (AM-S3).
    return FreeMapIsAllocated(headerless_map_bytes_for(page_id), FreeMapBitIndexOf(page_id)) &&
           IsAllocatedLocked(page_id);
}

void DevicePageStore::StampIfHeadered(PageId page_id,
                                      std::span<std::byte, kPageSize> page) const {
    // The one place the decision is made. A write path that stamped
    // directly would have to remember to ask, and the failure mode of
    // forgetting is silent data corruption in a page nobody checksums.
    if (IsHeaderless(page_id)) return;
    StampPageChecksum(page);
}

StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>>
DevicePageStore::CreateNewHeaderlessUnpinned() {
    // The raw sibling, not the pinned base accessor: this *is* the raw
    // seam, and pinning here would leak a pin no handle ever drops. **From
    // the cursor only** (BF-R6), and zeroed and marked before its frame
    // exists: `CreateNewFrom`'s headerless arm.
    auto created = CreateNewFrom(/*headerless=*/true);
    if (created.ok() && log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
        log_->Trace("pagestore",
                    "alloc headerless page=" + std::to_string(created.value().first));
    }
    return created;
}

Status DevicePageStore::MarkHeaderlessBeforeInsert(PageId headerless_page) {
    // **Never over a dead image** (BF-S1's Census A, R1). The cursor finds
    // the bits a previous run's reclaim cleared - it starts at 128 at every
    // clean mount - and a headerless read skips both the all-zero test and
    // the checksum, so after a crash that left this page unwritten the dead
    // page's bytes would read as directory children. Zeros are written and
    // synced before the headerless bit is set, so the bit never reaches the
    // device ahead of them: BF-R5's zero-write fallback, paid once per
    // directory page created on such an id. A never-written id holds zeros
    // already and costs the one read.
    //
    // **And before the frame exists.** A writeback stamps a checksum into
    // the copy of any frame it does not yet see as headerless - at byte 4,
    // which is child 1 - so a frame inserted ahead of the mark could reach
    // the device stamped while this read, write and sync run, and read back
    // after a crash as a directory whose child 1 is a checksum.
    if (!DeviceHoldsNoPage(headerless_page, /*torn_is_none=*/false)) {
        const Page zeros{};
        if (Status s = device_.WritePage(headerless_page,
                                         std::span<const std::byte, kPageSize>(zeros));
            !s.ok()) {
            return s;
        }
        data_sync_.NoteWritten(1);
        if (Status s = data_sync_.SyncNow(); !s.ok()) return s;
    }
    // Both map lookups run **before** the hold, because either may reach the
    // device; the region is resident by construction (the claim had to load
    // or create it), so neither does in practice.
    auto map = EnsureHeaderlessMap(headerless_page);
    if (!map.ok()) return map.status();
    auto region = EnsureRegionResident(FreeMapRegionOf(headerless_page));
    if (!region.ok()) return region.status();
    // **The mark is a read-modify-write of one byte in a page every core
    // shares** (AM-S2), so it takes the latch even though the *id* is this
    // caller's alone: a neighbouring id's bit in the same byte belongs to
    // somebody else.
    //
    // **The claim leaves `headerless_claims_` in the same hold**, so the
    // first map copy to carry this id's free bit carries its headerless bit
    // too, and writes that ahead of it (the map write order).
    LatchGuard alloc(map_latch());
    FreeMapAllocate(map.value(), FreeMapBitIndexOf(headerless_page));
    region.value()->dirty = true;
    region.value()->headerless_dirty = true;
    std::erase(headerless_claims_, headerless_page);
    return Status::OK();
}

// ---- The map write order -------------------------------------------------
//
// **A headerless bit is durable before the free bit that makes its id exist
// is written.** The free map is what makes an id allocated; the headerless
// map says an allocated id carries no header, so its reads skip the
// checksum. A device keeps any subset of the writes issued since its last
// sync - a file does, and so does `MemoryPageDevice::CrashPersisting` - so
// issuing the headerless map first orders nothing on its own: a power cut
// could keep the free map and lose the headerless map, and the next read of
// the Waystone directory page would verify a checksum it never had and
// refuse it `Corruption`; the headerless-map page's own free bit, set when
// the bitmap is installed, would likewise land ahead of its bytes. So a map
// flush runs in three steps:
//
//   1. **Copy** every dirty region under the map latch, clearing its flags,
//      each free-map image leaving out the headerless claims not yet marked
//      (`headerless_claims_`), and **write the headerless map** of each
//      region whose headerless map changed (`headerless_dirty`).
//   2. **Sync the data file**, if step 1 wrote one: once per flush, not per
//      region - regions are independent of one another (a page's
//      reachability rests on its own region's maps), so one sync orders
//      every region's pair, and the data pages a `Flush` wrote before it.
//   3. **Write the free maps** of the same copy.
//
// The free maps are step 1's images, never a fresh copy: a headerless page
// placed between the steps would otherwise put its free bit and its
// headerless bit in one unsynced window again. A cut between steps 2 and 3
// leaves a headerless bit for an id the device calls free: `IsHeaderless`
// reads it as headered, since it requires allocation, and the next mount
// clears it (`LoadRegionIfPresent`), so the id is reissued headered. With no
// headerless map changed - every volume without a Waystone directory, and
// every flush after a directory's pages are placed - step 2 is skipped and a
// flush is the writes it always was.
//
// The blocking form, `FlushMaps` (`Flush`, `Sync`, `PersistMaps`), runs the
// three steps under one hold of the map write barrier and waits on the sync
// there, so a run task's half that takes the barrier meanwhile waits for
// that sync on its reactor (`known-gaps.md`). The checkpoint's run task may
// not wait on the data file (BI), so it runs step 1 (`WriteHeaderlessMaps`),
// parks on the ticket that answers, and runs step 3 (`WriteFreeMaps`, which
// refuses `OutOfRange` while the ticket is pending). The copy waits in the
// stage (`staged_maps_`) between the two, and whichever flush takes the
// barrier next writes it - the run task's second half, or a blocking flush
// that adopts it, syncing first, so BF-R5's "a returning flush covers every
// state copied before it began" holds across the park. A flush that fails
// gives the whole stage back to the regions (`RemarkStagedLocked`) and the
// run task's second half answers that failure, so a run never publishes an
// anchor over free maps a failed adopter left unwritten.

void DevicePageStore::MaskHeaderlessClaimsLocked(
    std::uint32_t region, std::span<std::byte, kPageSize> free_map) const noexcept {
    for (const PageId id : headerless_claims_) {
        if (FreeMapRegionOf(id) == region) FreeMapRelease(free_map, FreeMapBitIndexOf(id));
    }
}

StatusOr<bool> DevicePageStore::StageMapsLocked() {
    // **Copy under the hold, write outside it** (AM-S3): device work never
    // runs under a latch, and the map is shared with every core's
    // allocator, so the bytes are stamped and copied while the map is held
    // and the writes run after it is dropped.
    //
    // **The flags are cleared at copy time, not after the write.** A
    // concurrent allocation that dirties the region between the two must
    // re-dirty it rather than have its bit lost, which is what clearing
    // afterwards would do. A failure gives the stage back
    // (`RemarkStagedLocked`). A region already staged takes this copy's free
    // map in place of the older one, which this copy supersedes.
    struct HeaderlessImage {
        std::uint32_t region;
        Page bytes;
    };
    std::vector<HeaderlessImage> headerless;
    bool copied = false;
    {
        LatchGuard map(map_latch());
        for (auto& [region, pages] : map_regions_) {
            if (!pages.dirty) continue;
            Page& staged = staged_maps_[region];
            staged = pages.free_map;
            const auto fview = std::span<std::byte, kPageSize>(staged);
            MaskHeaderlessClaimsLocked(region, fview);
            StampPageChecksum(fview);
            if (pages.headerless_dirty && pages.headerless_map != nullptr) {
                headerless.push_back({region, *pages.headerless_map});
                StampPageChecksum(std::span<std::byte, kPageSize>(headerless.back().bytes));
            }
            pages.dirty = false;
            pages.headerless_dirty = false;
            copied = true;
        }
    }
    if (copied && after_map_copy_for_test_) after_map_copy_for_test_();

    for (HeaderlessImage& entry : headerless) {
        const PageId headerless_id = HeaderlessMapPageIdFor(FreeMapRegionBase(entry.region));
        if (Status s = device_.WritePage(headerless_id,
                                         std::span<const std::byte, kPageSize>(entry.bytes));
            !s.ok()) {
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("pagestore", "headerless-map write failed for region " +
                                             std::to_string(entry.region) + ": " + s.message());
            }
            RemarkStagedLocked(s);
            return s;
        }
        data_sync_.NoteWritten(1);
    }
    return !headerless.empty();
}

StatusOr<std::size_t> DevicePageStore::WriteStagedFreeMapsLocked() {
    // Ascending by region, which `std::map` gives for free - a determinism
    // choice, not a correctness one. **A failure re-marks this region and
    // every one after it**: each was copied and cleared, and one left clean
    // but unwritten would let a restart read its pages free and re-issue
    // them. A written region leaves the stage as it is written, so the
    // remark reaches exactly the rest.
    std::size_t written = 0;
    for (auto it = staged_maps_.begin(); it != staged_maps_.end();) {
        const PageId free_id = FreeMapPageIdFor(FreeMapRegionBase(it->first));
        if (Status s = device_.WritePage(
                free_id, std::span<const std::byte, kPageSize>(it->second));
            !s.ok()) {
            // The map is what makes a page reachable after a restart, so
            // losing this write loses pages whose bytes did land.
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("pagestore", "free-map write failed for region " +
                                             std::to_string(it->first) + ": " + s.message());
            }
            RemarkStagedLocked(s);
            return s;
        }
        data_sync_.NoteWritten(1);
        it = staged_maps_.erase(it);
        ++written;
    }
    staged_ticket_ = 0;
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("pagestore", "maps written for " + std::to_string(written) +
                                     " dirty region(s); " + std::to_string(allocated_pages()) +
                                     " page(s) allocated across the instance");
    }
    return written;
}

void DevicePageStore::RemarkStagedLocked(const Status& why) noexcept {
    for (const auto& entry : staged_maps_) RemarkRegionDirty(entry.first);
    staged_maps_.clear();
    staged_ticket_ = 0;
    stage_lost_ = why;
}

StatusOr<std::size_t> DevicePageStore::FlushMaps() {
    // **Every core's store publishes the maps.** The map write barrier
    // (BF-R5) is held from the copy to the last write: a caller that finds
    // every region clean because another core copied them first waits here
    // until that core's write has landed, so its own sync covers it. Outer
    // to the map latch, and held across device I/O, which is why it is not
    // the map latch.
    AssertNotUnderMapHold("FlushMaps");
    LatchGuard barrier(map_flush_latch());
    auto wrote_headerless = StageMapsLocked();
    if (!wrote_headerless.ok()) return wrote_headerless.status();
    if (staged_maps_.empty()) return std::size_t{0};
    // Step 2. A stage the run task left owes its own ticket, and a sync
    // that begins now covers it as well as anything step 1 wrote here; a
    // failed one is sticky, so this answers it too.
    if (wrote_headerless.value() || staged_ticket_ != 0) {
        if (Status s = data_sync_.SyncNow(); !s.ok()) {
            RemarkStagedLocked(s);
            return s;
        }
    }
    return WriteStagedFreeMapsLocked();
}

StatusOr<std::uint64_t> DevicePageStore::WriteHeaderlessMaps(bool* busy) {
    AssertNotUnderMapHold("WriteHeaderlessMaps");
    std::optional<LatchGuard> barrier;
    if (busy != nullptr) {
        barrier.emplace(map_flush_latch(), std::try_to_lock);
        *busy = !barrier->owns();
        if (*busy) return std::uint64_t{0};
    } else {
        barrier.emplace(map_flush_latch());
    }
    stage_lost_ = Status::OK();
    auto wrote_headerless = StageMapsLocked();
    if (!wrote_headerless.ok()) return wrote_headerless.status();
    // Requested after the writes, so the ticket covers them; with the
    // data-sync thread running this only notifies it. An older stage's
    // ticket stands when nothing new was written.
    if (wrote_headerless.value()) staged_ticket_ = data_sync_.Request();
    return staged_ticket_;
}

StatusOr<std::size_t> DevicePageStore::WriteFreeMaps(bool* busy) {
    AssertNotUnderMapHold("WriteFreeMaps");
    std::optional<LatchGuard> barrier;
    if (busy != nullptr) {
        barrier.emplace(map_flush_latch(), std::try_to_lock);
        *busy = !barrier->owns();
        if (*busy) return std::size_t{0};
    } else {
        barrier.emplace(map_flush_latch());
    }
    // A flush that adopted the first half's stage and failed gave it back to
    // the regions: the free maps this run copied are not on the device.
    if (!stage_lost_.ok()) return std::exchange(stage_lost_, Status::OK());
    if (staged_maps_.empty()) return std::size_t{0};
    // `Result`, never `Done` (true on a failure too): `OutOfRange` while the
    // sync is pending, and the failure once one failed. Either way nothing
    // is written and the stage stays for the next flush.
    if (staged_ticket_ != 0) {
        if (Status s = data_sync_.Result(staged_ticket_); !s.ok()) return s;
    }
    return WriteStagedFreeMapsLocked();
}

// Puts a region's flags back after a failed write, so the next flush
// retries it (AM-S3). Under the hold, because it touches the map, and a
// plain store rather than a test-then-set: an allocation may have
// re-dirtied it already and both readings are "owes a write". The
// headerless map is owed again whether or not the failed copy carried it:
// it costs the retry one sync, and needs no record of what each copy held.
void DevicePageStore::RemarkRegionDirty(std::uint32_t region) noexcept {
    AssertNotUnderMapHold("RemarkRegionDirty");
    LatchGuard map(map_latch());
    if (MapRegion* pages = MutableRegion(region); pages != nullptr) {
        pages->dirty = true;
        if (pages->headerless_map != nullptr) pages->headerless_dirty = true;
    }
}

Status DevicePageStore::PersistMaps() {
    // Syncs whether or not this call was the one that wrote: a caller
    // asking for the maps to be durable is owed durability, and under
    // sharing the core that wrote them may be another one - whose write
    // `FlushMaps`' barrier has waited out by the time this syncs (BF-R5).
    if (auto flushed = FlushMaps(); !flushed.ok()) return flushed.status();
    return data_sync_.SyncNow();
}

bool DevicePageStore::IsAllocated(PageId page_id) const noexcept {
    // The ceiling test needs no map and therefore no hold.
    if (page_id >= kMaxPageCount) return false;
    AssertNotUnderMapHold("IsAllocated");
    LatchGuard map(map_latch());
    return IsAllocatedLocked(page_id);
}

bool DevicePageStore::IsAllocatedLocked(PageId page_id) const noexcept {
    // FM3: the ceiling is the design ceiling now, not one bitmap page's
    // coverage. A region that does not exist reads as empty below it,
    // which is the same answer by a different route.
    if (page_id >= kMaxPageCount) return false;
    return FreeMapIsAllocated(free_map_bytes_for(page_id), FreeMapBitIndexOf(page_id));
}

std::uint32_t DevicePageStore::allocated_pages() const noexcept {
    // D8(a): maintained, not swept. Seeded at mount from the regions it
    // loads and moved by every site that sets a free-map bit, so the
    // number keeps the meaning it has always had - the instance total, not
    // a resident-only sample - at O(1) rather than O(regions), on three
    // paths that print it (mount, shutdown, SHOW META).
    return allocated_pages_;
}

Status DevicePageStore::EnsureAddressable(PageId page_id) {
    // The device's growth lock is a leaf under the page latch and under
    // nothing of this store's (`file_page_device.hpp`, `rules.md` §3's
    // device row); this is the assert that keeps the map half of that
    // sentence true, the way the map's own readers keep theirs.
    AssertNotUnderMapHold("EnsureAddressable");
    if (page_id < device_.page_capacity()) return Status::OK();
    return device_.EnsureCapacity(page_id + 1);
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::InsertFrame(
    PageId page_id, ReservedFrame&& reserved, bool dirty, Inserting why, bool warm,
    bool hinted) {
    // **AM-S2 R1: the table's one structural mutation takes the structure
    // latch itself**, so a publish never races another core's `find`;
    // every caller reaches it with the latch not held.
    //
    // **The declared order is checked here** (AM-S3): holding the free map
    // here is the inversion that deadlocks against an allocator on another
    // core.
    //
    // **And a resident frame is never replaced** (AM-S2 R2): whoever got
    // here first has the authoritative frame, so the bytes filled second
    // are dropped - their slot goes back to the free list - and the resident
    // view is returned. Correct for the miss path, which wanted *the* page
    // and now has it.
    //
    // **A create may not lose it** (BF-R5). Its id is one no other caller
    // holds - `CreateAt` refuses an id in use, a cursor id was clear, and a
    // free-list id is popped only when neither resident nor in `loading_`
    // (BF-R6) - so a frame here is a fault that began after the claim, on an
    // id a reclaim handed out again: a stale location read through a gate
    // defect, carrying the dead page's image. Serving that as the new page
    // would hand the creator another relation's bytes; the create is refused
    // `Corruption` instead, which is defence and not the authority.
    AssertOrderBeforeFrames("InsertFrame");
    FramesGuard structure(structure_latch());
    return InsertFrameLocked(page_id, std::move(reserved), dirty, why, warm, hinted);
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::InsertFrameLocked(
    PageId page_id, ReservedFrame&& reserved, bool dirty, Inserting why, bool warm,
    bool hinted) {
    if (auto resident = frames_.find(page_id); resident != frames_.end()) {
        if (why == Inserting::kCreate) {
            ReturnSlotLocked(std::exchange(reserved.slot_, kNoSlot));
            return Status::Corruption("DevicePageStore: page " + std::to_string(page_id) +
                                      " was resident when it was created; a fault on a freed id "
                                      "raced its reuse");
        }
        // Lost the race. A dirty flag the loser carried is still owed: a
        // miss path that faulted for a write must not leave the winner clean.
        if (dirty) resident->second.MarkDirty(++dirty_gens_);
        // The resident frame is a hit, and a hint leaves a hit alone.
        if (!hinted) {
            if (warm && resident->second.usage < kClockUsageCap) ++resident->second.usage;
            ClaimHintLocked(resident->second);
        }
        ReturnSlotLocked(std::exchange(reserved.slot_, kNoSlot));
        return std::span<std::byte, kPageSize>(*resident->second.bytes);
    }
    // **The invariant a lost write rests on** (AM-S2-P F-1): a frame
    // inserted **clean** for a page another call is faulting would swallow
    // that call's dirty mark. No call site can do it - creates insert dirty,
    // and a miss publishes its id to `loading_` first so a second fault
    // waits - and the lost-race arm above carries the loser's dirty flag.
    // Mapped first: an `emplace` that throws leaves the slot untouched and
    // the guard still holding it, which gives it back.
    const std::uint32_t index = reserved.slot_;
    // **No insert rehashes the table under this hold** (DO's E3, DO-R6):
    // `Open` reserved it to the configured capacity, which bounds the slots
    // and so the frames.
    assert(!WouldRehash(frames_) && "the frame table was reserved at Open (DO's E3)");
    Frame* const slot = &frames_.try_emplace(page_id).first->second;
    reserved.slot_ = kNoSlot;
    SlotOwner(index) = page_id;
    slot->bytes = &SlotPage(index);
    slot->slot = index;
    slot->page_id = page_id;
    slot->dirty = dirty;
    // A fresh generation, never 0: a frame re-faulted for a page a stale
    // writeback copied must not match the generation that copy recorded.
    slot->dirty_gen = ++dirty_gens_;
    // An ordinary miss starts warm (usage 1), not cold: one usage point is
    // one sweep rotation of grace, the same a hit's bump buys. A ring fetch
    // and a `kScan` fault start cold (`FetchHeat`): a scan's first touch is
    // not heat, and the ring's own slot release depends on usage staying
    // zero.
    slot->usage = warm ? std::uint8_t{1} : std::uint8_t{0};
    slot->hinted = hinted;
    if (hinted) hinted_.Add();
    // **A faulted frame owes an image** (DB-R1): the device holds these
    // bytes, so a write that tears them later is healed from the image the
    // next write fetch logs. A created one owes none until its first copy.
    slot->owes_image = why == Inserting::kFault;
    // A created page is on no device until a copy of it lands
    // (`Frame::never_landed`); a faulted one was read from there.
    slot->never_landed = why == Inserting::kCreate;
    return std::span<std::byte, kPageSize>(*slot->bytes);
}

// ---- Slots (BE-R1) ---------------------------------------------------------

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::PublishFreshPage(PageId page_id,
                                                                  ReservedFrame&& slot) {
    std::fill(slot.bytes().begin(), slot.bytes().end(), std::byte{0});
    if (log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
        log_->Trace("pagestore", "alloc page=" + std::to_string(page_id) + " (allocated=" +
                                     std::to_string(allocated_pages()) + ")");
    }
    // A brand-new page exists only in this frame until it is written back,
    // so it is dirty by definition.
    return InsertFrame(page_id, std::move(slot), /*dirty=*/true, Inserting::kCreate);
}

namespace {
// **Which mode this thread's fills are in** (BE-Q11), for one store at a
// time. Per thread rather than per task, which is sound because a window
// and a drain-mode pass are each opened and closed inside one synchronous
// call: no other task runs on this thread in between.
struct FillMode {
    const void* store = nullptr;  // the store the window is open on
    int window_depth = 0;
    std::size_t window_left = 0;  // the outermost window's unspent share
    const void* drain_store = nullptr;
    int drain_depth = 0;
};
thread_local FillMode t_fill;
// Pins this thread holds, across every store: the suspend audit trips when
// it is not zero (`PinsHeldOnThisThread`), and so does an abort's entry
// (`RequireNoPinsHeld`). `CountPin` and `UncountPin` move it, and a
// pin is taken and dropped on the thread that holds the handle.
thread_local std::size_t t_pins_here = 0;
// This thread's statement was refused a frame (`NotePoolRefusal`).
thread_local bool t_pool_refused = false;
}  // namespace

void NotePoolRefusal() noexcept { t_pool_refused = true; }
bool PoolRefusalNoted() noexcept { return t_pool_refused; }
void ClearPoolRefusal() noexcept { t_pool_refused = false; }

bool NoRefuseWindowOpenOnThisThread() noexcept { return t_fill.window_depth > 0; }
std::size_t PinsHeldOnThisThread() noexcept { return t_pins_here; }

void RequireNoPinsHeld(const char* site) noexcept {
    if (t_pins_here == 0) return;
    // A fixed buffer, so the stop allocates nothing (`base::FailStop`).
    char what[256];
    std::snprintf(what, sizeof what, "%s entered holding %zu page pin(s) (DX-R2)", site,
                  t_pins_here);
    base::FailStop(what);
}

StatusOr<std::uint32_t> DevicePageStore::ReserveFrame() {
    AssertOrderBeforeFrames("ReserveFrame");
    const bool in_window = t_fill.store == this && t_fill.window_depth > 0;
    // MG06's on-demand trigger (EV5), in BE-R2's bounded form: a fill at the
    // limit reclaims a batch before it takes a slot, so the next
    // `ReclaimBatch() - 1` fills find slots free and pay nothing. No frame of
    // this fill exists yet, so the sweep needs no guard pin on it.
    //
    // **One batch per hold, the latch released between them**, so another
    // core's hit never waits behind more than one batch's walk. A batch that
    // frees nothing is not a full pool: the first fill past a pool whose
    // frames are all warm walks a lap decrementing before any frame reaches
    // zero. So a walk ends only as `ReclaimWalk` says: a lap that freed and
    // lowered nothing, or `kClockUsageCap + 1` laps in all.
    for (std::size_t attempt = 0;;) {
        ReclaimWalk walk;
        for (;;) {
            FramesGuard structure(structure_latch());
            const bool spend_share = in_window && t_fill.window_left > 0;
            const std::size_t used = SlotsInUseLocked();
            // Read once: a window's end lowers it beside this hold.
            const std::size_t promised = window_promised_.load(std::memory_order_relaxed);
            const std::size_t limit =
                spend_share ? capacity_ : (capacity_ > promised ? capacity_ - promised : 0);
            if (used < limit) {
                if (spend_share) {
                    --t_fill.window_left;
                    window_promised_.fetch_sub(1, std::memory_order_relaxed);
                }
                return TakeSlotLocked();
            }
            const SweepResult batch = InlineBatchLocked();
            if (batch.reclaimed != 0) continue;  // the limit test takes it
            if (walk.Done(batch, batch.progressed, SlotCountLocked())) break;
        }
        // **Drain mode** (BE-Q11): the dirty queue the walk just filled is
        // written back, and the next walk reclaims it. A drain that cleaned
        // something does not count as a retry.
        //
        // **It needs no page of the caller's** (DX-Q2 (a), `HeldFrames`'s
        // `kSkipPinned`), so it runs with pins held - as a rollback's row
        // locator does, holding the leaf while it fetches the right sibling
        // (DX-S0). It may then wait on the log holding them (the header's
        // durability-wait bullet).
        if (t_fill.drain_store == this && t_fill.drain_depth > 0) {
            auto drained = DrainDirtyEvictionQueue(HeldFrames::kSkipPinned);
            if (drained.ok() && drained.value() > 0) continue;
        }
        // BE-R4: retry the walk - a drain on another core may have cleaned
        // frames meanwhile - and nothing on this path writes back or waits.
        if (++attempt < kRefuseRetries) continue;
        if (in_window) FailStop();
        refused_.Add();
        NotePoolRefusal();
        std::size_t pinned = 0;
        std::size_t dirty = 0;
        std::size_t resident = 0;
        {
            const WalkHold structure(structure_latch());
            resident = frames_.size();
            for (const auto& [id, frame] : frames_) {
                pinned += frame.pins != 0;
                dirty += frame.dirty;
            }
        }
        return Status::ResourceExhausted(
            "buffer pool full: buffer_pool_frames " + std::to_string(capacity_) + ", " +
            std::to_string(resident) + " resident (" + std::to_string(pinned) + " pinned, " +
            std::to_string(dirty) + " dirty), nothing reclaimable; raise buffer_pool_frames or "
            "split the statement");
    }
}

std::uint32_t DevicePageStore::TakeSlotLocked() {
    if (free_slots_.empty()) {
        // The caller's limit test proved a slot is due, so the array is below
        // the capacity: grow it by a chunk (BE-R1). **Cut at the configured
        // capacity, not `capacity_`**: `SlotPage` indexes by `kFrameChunk`, so
        // only the last chunk may be short, and `capacity_` can rise after a
        // chunk was cut at it - `ApplyMountFloor` raises a debug-lowered one
        // to the floor - which would leave a short chunk mid-array. The
        // configured value never moves and bounds `capacity_` from above; the
        // limit test, not the array's size, is what holds the ceiling.
        const std::size_t n = std::min(kFrameChunk, configured_capacity_ - slot_count_);
        // Every allocation first, then the indices: a `bad_alloc` anywhere
        // here leaves no free-list entry naming a chunk that died.
        free_slots_.reserve(free_slots_.size() + n);
        // Every chunk but the last is whole, so the next one's index is the
        // slot count's.
        FrameChunk& chunk = chunks_[slot_count_ / kFrameChunk];
        chunk = FrameChunk{std::make_unique_for_overwrite<std::byte[]>(n * kSlotStride),
                           std::make_unique<PageId[]>(n)};
        // Pushed high to low, so the chunk fills from its first slot.
        for (std::size_t i = n; i-- > 0;) {
            chunk.owners[i] = kInvalidPageId;
            KDS_ASAN_POISON(chunk.pages.get() + i * kSlotStride, kSlotStride);
            free_slots_.push_back(static_cast<std::uint32_t>(slot_count_ + i));
        }
        slot_count_ += n;
    }
    const std::uint32_t slot = free_slots_.back();
    free_slots_.pop_back();
    KDS_ASAN_UNPOISON(SlotPage(slot).data(), kPageSize);
    return slot;
}

DevicePageStore::SweepResult DevicePageStore::InlineBatchLocked() {
    const std::size_t want = ReclaimBatch();
    const SweepResult batch = SweepLocked(want, kBatchStepsPerFrame * want);
    batches_inline_.Add();
    batch_steps_.Add(batch.steps);
    reclaimed_inline_.Add(batch.reclaimed);
    if (batch.reclaimed < want) batches_partial_.Add();
    return batch;
}

void DevicePageStore::FailStop() const {
    const std::string why =
        "buffer pool: a mutation inside its no-refuse window outgrew its share of "
        "buffer_pool_frames " + std::to_string(capacity_) +
        "; stopping rather than return an error into a half-done write (BE-Q11). The log "
        "holds every committed change; restart to recover";
    if (log_ != nullptr) log_->Error("pagestore", why);
    std::fprintf(stderr, "%s\n", why.c_str());
    std::abort();
}

bool DevicePageStore::PromiseWindowLocked(std::size_t frames) noexcept {
    // The slots in use do not move under the caller's hold; the promises may,
    // by a window another stripe's holder opens and by one that ends.
    const std::size_t used = SlotsInUseLocked();
    std::size_t promised = window_promised_.load(std::memory_order_relaxed);
    do {
        if (used + promised + frames > capacity_) return false;
    } while (!window_promised_.compare_exchange_weak(promised, promised + frames,
                                                     std::memory_order_relaxed));
    return true;
}

Status DevicePageStore::BeginNoRefuseWindow(std::size_t frames) {
    if (t_fill.store == this && t_fill.window_depth > 0) {
        ++t_fill.window_depth;  // nested: the outermost holds the share
        return Status::OK();
    }
    // One store's window per thread: a second store's would overwrite this
    // one's state and strand its promise. One store serves an instance, so
    // only a defect reaches it.
    assert(t_fill.window_depth == 0 && "a no-refuse window is open on another store");
    const auto open = [&] {
        t_fill = FillMode{this, 1, frames, t_fill.drain_store, t_fill.drain_depth};
        return Status::OK();
    };
    // Promised under the same limit an ordinary fill meets, so the share is
    // capacity no window and no fill already holds - reclaimed for if need
    // be, and refused, with nothing written, if the pool cannot give it.
    //
    // **A pool with the room answers under one stripe** (the header's "In
    // stripes by page id"): any one holds every fill off, and this core's
    // own keeps two cores' windows from meeting on it (up to the stripes'
    // count; past it two cores share one, which costs a wait). Reclaiming needs the
    // whole latch, and only a pool without the room comes to it.
    {
        LatchGuard stripe(page_stripe(CurrentCore()));
        if (PromiseWindowLocked(frames)) return open();
    }
    for (std::size_t attempt = 0;;) {
        ReclaimWalk walk;
        for (;;) {
            FramesGuard structure(structure_latch());
            if (PromiseWindowLocked(frames)) return open();
            const SweepResult batch = InlineBatchLocked();
            if (batch.reclaimed != 0) continue;
            if (walk.Done(batch, batch.progressed, SlotCountLocked())) break;
        }
        if (++attempt < kRefuseRetries) continue;
        refused_.Add();
        NotePoolRefusal();
        return Status::ResourceExhausted(
            "buffer pool full: buffer_pool_frames " + std::to_string(capacity_) +
            " cannot hold another mutation's " + std::to_string(frames) +
            " frames; raise buffer_pool_frames or split the statement");
    }
}

void DevicePageStore::EndNoRefuseWindow() noexcept {
    if (t_fill.store != this || t_fill.window_depth == 0) return;
    if (--t_fill.window_depth > 0) return;
    // No latch: what goes back is a promise no frame was taken for, and a
    // reader that misses the drop refuses or reclaims for room it had.
    window_promised_.fetch_sub(t_fill.window_left, std::memory_order_relaxed);
    t_fill.window_left = 0;
    t_fill.store = nullptr;
}

void DevicePageStore::BeginDrainOnPressure() noexcept {
    if (t_fill.drain_store != nullptr && t_fill.drain_store != this) return;
    t_fill.drain_store = this;
    ++t_fill.drain_depth;
}

void DevicePageStore::EndDrainOnPressure() noexcept {
    if (t_fill.drain_store != this || t_fill.drain_depth == 0) return;
    if (--t_fill.drain_depth == 0) t_fill.drain_store = nullptr;
}

Status DevicePageStore::ApplyMountFloor() {
    const std::size_t resident_class = resident_class_frames();
    const std::size_t floor = resident_class + kWorkingMinimumFrames;
    if (configured_capacity_ < floor) {
        return Status::InvalidArgument(
            "buffer_pool_frames " + std::to_string(configured_capacity_) +
            " is below this volume's floor of " + std::to_string(floor) + ": " +
            std::to_string(resident_class) +
            " resident-class pages, which never leave the pool, plus a working minimum of " +
            std::to_string(kWorkingMinimumFrames) + " frames");
    }
    capacity_ = std::max(capacity_, floor);
    return Status::OK();
}

std::size_t DevicePageStore::resident_class_frames() const {
    const WalkHold structure(structure_latch());
    // Every id below the resident limit, faulted yet or not - the system
    // pages fault lazily, and each stays once it does - and the pinned
    // pages above it that are resident now (Bound Cabin pages).
    std::size_t n = first_evictable_page_id_;
    for (const auto& [id, frame] : frames_) {
        n += id >= first_evictable_page_id_ && IsPinnedClassFrame(frame);
    }
    return n;
}

void DevicePageStore::ReturnSlotLocked(std::uint32_t slot) noexcept {
#ifndef NDEBUG
    // MG05's poisoner: a caller that kept a raw span into this slot reads
    // 0xEF, deterministically, instead of the next page to land here. Under
    // ASan the slot is also poisoned until it is reserved again (BE-R1).
    std::memset(SlotPage(slot).data(), 0xEF, kPageSize);
#endif
    KDS_ASAN_POISON(SlotPage(slot).data(), kPageSize);
    SlotOwner(slot) = kInvalidPageId;
    free_slots_.push_back(slot);
}

void DevicePageStore::ReleaseFrameLocked(Frame& frame) noexcept {
    // **No eraser removes a pinned frame** (DO-R6): every caller refuses a
    // pin first, and a handle holds this frame's address for its release
    // (`UnpinFrameAt`, DO's E4d).
    assert(frame.pins == 0 && "a pinned frame erased");
    const std::uint32_t slot = frame.slot;
    if (frame.hinted) hinted_untouched_.Add();
    frames_.erase(frame.page_id);  // `frame` dies here
    ReturnSlotLocked(slot);
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::Resolve(PageId page_id,
                                                                  bool mark_dirty,
                                                                  FetchHeat heat) {
    // Every core faults every page: the miss path always reads and always
    // verifies, and what serialises a shared page is `crosscore.md` CC11's
    // (per-core fault grants retired at AW-S1b, AT-S5).
    if (!IsAllocated(page_id)) return NotAllocated(page_id);
    if (auto it = frames_.find(page_id); it != frames_.end()) {
        return HitLocked(it->second, mark_dirty, heat);
    }
    if (heat == FetchHeat::kResidentOnly) return Status::NotResident("");
    return FaultIn(page_id, mark_dirty, heat, ReservedFrame(*this, kNoSlot),
                   /*hold=*/nullptr);
}

std::span<std::byte, kPageSize> DevicePageStore::HitLocked(Frame& frame, bool mark_dirty,
                                                           FetchHeat heat) noexcept {
    // Never clears the flag: a frame already dirty from an earlier
    // mutation stays dirty however many readers touch it afterwards.
    hits_.Add();
    if (mark_dirty) frame.MarkDirty(++dirty_gens_);
    // §3.1-2: a saturating bump on every hit, including a read -
    // "recently used" is about access, not about mutation. A *ring*
    // fetch is an exception (§5): a scan's touch is not heat; and so is a
    // hint's, which is no statement's use of the page.
    if (heat < FetchHeat::kRing && frame.usage < kClockUsageCap) ++frame.usage;
    if (heat != FetchHeat::kHint) ClaimHintLocked(frame);
    return std::span<std::byte, kPageSize>(*frame.bytes);
}

void DevicePageStore::ClaimHintLocked(Frame& frame) noexcept {
    if (!frame.hinted) return;
    frame.hinted = false;
    hinted_used_.Add();
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::FaultIn(
    PageId page_id, bool mark_dirty, FetchHeat heat, ReservedFrame&& slot,
    std::unique_lock<FrameTableLatch>* hold) {
    // The free map says this page exists and the device cannot address it:
    // the strongest form of "allocated but never written" (the all-zero
    // case below says when the map runs ahead of the bytes). NotFound for
    // the same reason as that case - a PAGE_INIT in the log re-creates it,
    // where Corruption would leave redo waiting for a full page image.
    if (page_id >= device_.page_capacity()) {
        return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                " is allocated but was never written (beyond device capacity " +
                                std::to_string(device_.page_capacity()) + ")");
    }

    // The slot first, the read into it (BE-R1): the fill in flight counts
    // against the budget from here, and a failed read gives it back.
    if (slot.slot_ == kNoSlot) {
        auto reserved = ReserveFrame();
        if (!reserved.ok()) return reserved.status();
        slot.slot_ = reserved.value();
    }
    const std::span<std::byte, kPageSize> bytes = slot.bytes();
    // **A fetch that may be refused asks first without waiting** (DE-Q9,
    // `miss_refusal.hpp`): the walk's own leaf fetch by its access kind, a
    // re-runnable statement's body by the thread's arm. Read here, on the
    // miss path; a hit never asks.
    const bool may_refuse = heat == FetchHeat::kScanNoWait || MissRefusalArmed();
    {
        // CJ WE03: the read is a blocking `pread` on the reactor, so it is a
        // scope that never suspends - the time is the event's, not ON_CPU's.
        // The scan ring's fills are `io.scan_ring_read`; a var-heap page is
        // known only from the bytes read, so the scope is renamed after.
        sched::WaitScope wait(heat == FetchHeat::kRing ? stats::WaitEvent::kIoScanRingRead
                                                       : stats::WaitEvent::kIoPageRead,
                              page_id);
        if (may_refuse) {
            bool would_wait = false;
            if (Status s = device_.ReadPageNoWait(page_id, bytes, &would_wait); !s.ok()) return s;
            if (would_wait) {
                // **Refused: nothing was read, so nothing is booked** (DE-R9)
                // - the wait is the park its caller is about to take. The
                // reserved slot goes back as `slot` leaves. An armed refusal
                // is noted for the dispatcher, which obeys the note whatever
                // the statement goes on to answer; the walk reads its own
                // off this status and must leave the thread no word.
                wait.Abandon();
                would_wait_.Add();
                if (heat != FetchHeat::kScanNoWait) NoteMissRefusal(page_id);
                return Status::NotResident("DevicePageStore: page " + std::to_string(page_id) +
                                           " is not in the pool and its read would wait");
            }
        } else {
            // For a row with others behind it, under a window, the read is first
            // asked without waiting: the loop learns whether its pages are cold.
            bool waits = true;
            if (ReadsWatched()) {
                if (Status s = device_.ReadPageNoWait(page_id, bytes, &waits); !s.ok()) return s;
                if (waits) NoteWaitedRead();
            }
            if (waits) {
                if (Status s = device_.ReadPage(page_id, bytes); !s.ok()) return s;
            }
        }
        misses_.Add();
        // The fetch a park was taken for: the park is the event, this copy
        // is not a second one (DE-R9).
        if (page_id == ParkedReadPage()) wait.Abandon();
        if (!IsHeaderless(page_id)) {
            const PageHeaderFields header =
                ReadPageHeader(std::span<const std::byte, kPageSize>(bytes));
            if (header.page_type == static_cast<std::uint8_t>(PageType::kVarHeap)) {
                wait.Reclassify(stats::WaitEvent::kIoVarHeapRead,
                                static_cast<std::uint32_t>(header.owner_oid));
            }
        }
    }

    // Verified on the miss path only, never on a hit (page.md section 10).
    // Every *headered* page this store writes was stamped in Flush(), so a
    // mismatch here is real damage. A headerless page carries no checksum
    // by construction and is skipped - which is why the headerless map has
    // to be durable: this is the moment an in-memory-only set would have
    // already been lost.
    if (!IsHeaderless(page_id)) {
        // A page the map calls allocated whose bytes were never written:
        // all zero, page_type kInvalid - the shape Open() already reads as
        // "fresh" for the free map. Reached when an allocation outruns its
        // first flush: the map records an id as it is claimed and the
        // page's bytes reach the device only at a write-back, so a crash
        // between a PAGE_INIT and that flush leaves exactly this (PW1c-7).
        // NotFound, not Corruption: nothing was damaged, and
        // redo's PAGE_INIT arm *creates* a page the store does not hold,
        // where its checksum arm can only poison one it holds wrong and
        // wait for a full page image that never comes (wal/redo.cpp). A
        // torn page with a zero header and a nonzero body is not all zero
        // and still fails the checksum below.
        //
        // Tested separately from the checksum: the answer for a never-written
        // page must not depend on CRC32C's value over 8192 zero bytes.
        if (PageIsAllZero(bytes)) {
            return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                    " is allocated but was never written (all zero)");
        }
        if (Status s = VerifyPageChecksum(std::span<const std::byte, kPageSize>(bytes));
            !s.ok()) {
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("pagestore",
                            "corruption: page " + std::to_string(page_id) +
                                " failed checksum verification on read: " + s.message());
            }
            return s;
        }
    }
    if (log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
        log_->Trace("pagestore", "read page=" + std::to_string(page_id) + " from device");
    }
    const bool warm = heat == FetchHeat::kWarm || heat == FetchHeat::kHint;
    const bool hinted = heat == FetchHeat::kHint;
    if (hold == nullptr) {
        return InsertFrame(page_id, std::move(slot), mark_dirty, Inserting::kFault, warm, hinted);
    }
    hold->lock();
    try {
        return InsertFrameLocked(page_id, std::move(slot), mark_dirty, Inserting::kFault, warm,
                                 hinted);
    } catch (...) {
        hold->unlock();  // `slot` takes the latch to go back
        throw;
    }
}

void DevicePageStore::ReleaseScanSlot(PageId page_id) noexcept {
    if (page_id == kInvalidPageId) return;
    // **Under the structure latch**, as `EvictColdFrames` (AM-S2) and
    // `FreePage` (BF-R5): the check and the erase have to be one hold, or a
    // pin taken between them is missed and the frame freed under whoever
    // took it. Both callers - the ring's rotation and its destructor -
    // reach this with the latch not held.
    FramesGuard structure(structure_latch());
    auto it = frames_.find(page_id);
    if (it == frames_.end()) return;  // reclaimed by a sweep meanwhile: fine
    // **This function does not touch the pin** (AM-R8b, AM-S2-P S-P1): the
    // ring unpins through `UnpinFrame` before it calls this, since a
    // page-latch release does not belong under the structure latch. Any
    // pin, anyone's, is absolute.
    Frame& frame = it->second;
    // The foreground got there: a dirty write must reach the device, a pin
    // is absolute, a usage bump means a foreground accessor touched it
    // (ring fetches never bump), and a pinned-class page is never dropped
    // by anyone. Each abandons the frame to ordinary pool life.
    if (frame.dirty || frame.pins > 0 || frame.usage > 0 || IsPinnedClassFrame(frame)) return;
    // A latched frame is a pinned frame through M1; the refusal is the
    // shared pool's shape, as in EvictColdFrames and FreePage.
    if (latch_armed_ && PageLatch::IsHeld(frame.latch)) return;
    ReleaseFrameLocked(frame);
}

// The real ring (§5): fixed slots, cyclic reuse, drop-on-rotation unless
// the foreground claimed the frame. Nested so it can reach the frame
// table; handed out as the base-class ScanFetcher so callers stay
// concrete-store-blind.
class DevicePageStore::ScanRing final : public ScanFetcher {
public:
    ScanRing(DevicePageStore& store, std::size_t frames)
        : store_(store), slots_(frames == 0 ? 1 : frames, kInvalidPageId) {}

    ~ScanRing() override {
        // **Unpin, then release** (AM-R8b), for the reason `Fetch` gives: a
        // frame still carrying this ring's own pin is one `ReleaseScanSlot`
        // refuses.
        DropHeld();
        // The scan is over: every slot the foreground did not claim goes
        // back to the device's keeping.
        for (const PageId id : slots_) store_.ReleaseScanSlot(id);
    }

    // **The ring holds one shared, page-latched pin on the page its last
    // `Fetch` returned; every other slot is an ordinary evictable frame**
    // (AM-R8 final, `instructions/v3.0.0/workorder-am-s2-p-scan-ring-port.md`).
    //
    // The pin is what keeps the returned span alive until the next `Fetch`
    // (`heap_chain.hpp`'s promise) on any core. One pin, not one per slot:
    // per-slot pins would hold up to `kScanRingFrames` frames against
    // `kPinCeiling`, and a shared page latch on every slot for the scan's
    // life would make a foreground writer's `X` wait or abort
    // (`eviction_test.cpp`'s `RotationSparesAPinnedPageAndDropsAColdOne`).
    //
    // Every other §5 property holds: no usage bump, drop on rotation,
    // abandon to the pool when the foreground claimed the frame.
    StatusOr<std::span<std::byte, kPageSize>> Fetch(PageId page_id) override {
        // **The previous fetch's pin and page latch go first** (AM-R8b).
        // Its span died at this call by contract (`page_store.hpp`); the
        // ring never holds two page latches at once, and a slot the
        // rotation below releases is already unpinned when
        // `ReleaseScanSlot` tests `pins > 0` - otherwise no slot would ever
        // leave the pool.
        DropHeld();

        // **One pin path, armed or not** (AM-R8a): the same `loading_`
        // protocol every other fetch takes, with the usage bump refused,
        // the pin taken under the hold that made the frame resident. The
        // shared page latch comes with it, so the scan waits for a
        // foreground writer holding this page exclusive rather than reading
        // through it (AM-R8c).
        bool faulted = false;
        auto bytes = store_.FetchAndPin(page_id, PinMode::kShared, /*for_read=*/true,
                                        FetchHeat::kRing, &faulted);
        if (!bytes.ok()) return bytes.status();
        held_ = page_id;
        if (faulted) {
            // Rotate, and **only** on a fault: a page found resident - the
            // foreground's frame or one this ring already faulted - is used
            // in place and costs no slot (§5's interaction rule). The answer
            // comes from the fetch, not a stale probe before it.
            //
            // Released after the fault, so residency peaks at `frames + 1`
            // for this call. `ReleaseScanSlot` refuses a pinned frame, so
            // re-faulting the page this slot already names keeps it.
            store_.ReleaseScanSlot(slots_[hand_]);
            slots_[hand_] = page_id;
            hand_ = (hand_ + 1) % slots_.size();
        }
        return bytes.value();
    }

    void Release() noexcept override { DropHeld(); }

private:
    // Drops the hold the last `Fetch` took - this ring's pin and, with it,
    // its shared page latch. The only place `held_` is cleared, so one
    // fetch can never be unpinned twice.
    void DropHeld() noexcept {
        if (held_ == kInvalidPageId) return;
        store_.UnpinFrame(held_);
        held_ = kInvalidPageId;
    }

    DevicePageStore& store_;
    std::vector<PageId> slots_;
    std::size_t hand_ = 0;
    // The page the last `Fetch` returned, pinned and latched shared until
    // the next one. Not always a slot occupant: a page found resident is
    // held too, and takes no slot.
    PageId held_ = kInvalidPageId;
};

std::unique_ptr<ScanFetcher> DevicePageStore::OpenScanRing(std::size_t frames) {
    return std::make_unique<ScanRing>(*this, frames);
}

bool DevicePageStore::DeviceHoldsNoPage(PageId page_id, bool torn_is_none) const {
    // Not addressable is the strongest form of never written. A failed read
    // answers "in use": refusing a CreateAt is the safe error.
    if (page_id >= device_.page_capacity()) return true;
    auto bytes = std::make_unique<Page>();
    if (!device_.ReadPage(page_id, std::span<std::byte, kPageSize>(*bytes)).ok()) return false;
    const std::span<const std::byte, kPageSize> page(*bytes);
    if (PageIsAllZero(page)) return true;
    // The test `FaultIn` makes, so an id is torn here exactly when a fetch
    // of it answers Corruption.
    return torn_is_none && !IsHeaderless(page_id) && !VerifyPageChecksum(page).ok();
}

StatusOr<PageId> DevicePageStore::ClaimNextFreeIdLocked(std::uint32_t* missing_region) {
    // FM3/FM5: the search crosses regions. It does **not** create one - that
    // is a device write, and this runs under the free map's latch; a missing
    // region goes back to the caller to load outside the hold.
    for (PageId candidate = next_new_page_id_; candidate < kMaxPageCount;) {
        const std::uint32_t region = FreeMapRegionOf(candidate);
        MapRegion* pages = MutableRegion(region);
        if (pages == nullptr) {
            *missing_region = region;
            return kInvalidPageId;
        }
        auto map = std::span<std::byte, kPageSize>(pages->free_map);
        auto found = FreeMapFindFirstFree(std::span<const std::byte, kPageSize>(map),
                                          FreeMapBitIndexOf(candidate));
        if (found.has_value()) {
            const PageId id = FreeMapRegionBase(region) + *found;
            // The last region's map covers ids past the ceiling.
            if (id >= kMaxPageCount) break;
            // A bitmap id is not a free page even when its bit is clear:
            // under FM6 the headerless map's id carries no bit until the
            // page is placed. Arithmetic rather than a reserved bit.
            if (IsMapPageId(id)) {
                candidate = id + 1;
                continue;
            }
            // **A listed id is the free list's, never the cursor's** (BF-R6):
            // only the pop tests it against a fault in flight, and a
            // headerless create must never take one.
            if (free_list_.count(id) != 0 || withheld_frees_.count(id) != 0) {
                candidate = id + 1;
                continue;
            }
            // **The mark, in the hold that found it.** Everything below this
            // line is why the function exists.
            FreeMapAllocate(map, FreeMapBitIndexOf(id));
            pages->dirty = true;
            ++allocated_pages_;
            next_new_page_id_ = id + 1;
            return id;
        }
        candidate = FreeMapRegionBase(region + 1);
    }
    return Status::OutOfSpace("DevicePageStore: no free page id at or above " +
                              std::to_string(next_new_page_id_));
}

StatusOr<DevicePageStore::ClaimOutcome> DevicePageStore::ClaimNamedIdLocked(PageId page_id,
                                                                           bool device_read,
                                                                           bool device_spare) {
    // An allocated id is in use unless the device proves it was never
    // written - the page redo re-creates after a PAGE_INIT outran its first
    // flush (`FaultIn` answers NotFound for the same page, and says
    // why the map can be ahead of the bytes) - or, for redo's heal alone,
    // that it holds a page failing its checksum (`DeviceHoldsNoPage`).
    // Decided by a resident frame or the device's bytes, never by the map
    // alone: the map bit is exactly what is true of both a live page and a
    // never-written one.
    //
    // The two maps live in this object, not in a frame, and may not have
    // reached the device yet - in use by definition. Any region's bitmaps,
    // not just region 0's.
    if (IsMapPageId(page_id)) return Status::AlreadyExists("page id already in use");
    const MapRegion* pages = FindRegion(FreeMapRegionOf(page_id));
    if (pages == nullptr) {
        // The caller loaded it before taking the hold and regions are never
        // removed, so this is unreachable; it is a refusal rather than an
        // assert because the alternative is a null dereference.
        return Status::Corruption("DevicePageStore: free-map region for page " +
                                std::to_string(page_id) + " went missing under the latch");
    }
    const std::uint32_t bit = FreeMapBitIndexOf(page_id);
    const bool allocated =
        FreeMapIsAllocated(std::span<const std::byte, kPageSize>(pages->free_map), bit);
    if (allocated) {
        if (frames_.count(page_id) != 0) return Status::AlreadyExists("page id already in use");
        // **Claimed by somebody, just not resident yet** (AM-S3): without
        // this the torn-creation reading below would hand a page another
        // core claimed but has not inserted (still zeros) to a second
        // caller. A `ClaimNew` claim is the same case held across a split.
        if (claiming_.count(page_id) != 0 || claimed_.count(page_id) != 0) {
            return Status::AlreadyExists("page id already in use");
        }
        // The bit is set and the caller did not read the device, because it
        // saw the bit clear before it took the hold. It has to look now.
        if (!device_read) return ClaimOutcome::kNeedsDeviceRead;
        if (!device_spare) return Status::AlreadyExists("page id already in use");
    } else {
        ++allocated_pages_;
        // A freed id named directly - redo re-creating it - leaves the free
        // list with this claim, so no pop hands it out a second time
        // (BF-R6).
        if (free_list_.erase(page_id) != 0) NoteFreeListSize();
        withheld_frees_.erase(page_id);
    }
    MapRegion* mutable_pages = MutableRegion(FreeMapRegionOf(page_id));
    FreeMapAllocate(std::span<std::byte, kPageSize>(mutable_pages->free_map), bit);
    mutable_pages->dirty = true;
    return ClaimOutcome::kClaimed;
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::CreateAtUnpinned(PageId page_id) {
    return CreateNamedIdUnpinned(page_id, /*over_torn=*/false);
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::CreateOverTornUnpinned(
    PageId page_id) {
    return CreateNamedIdUnpinned(page_id, /*over_torn=*/true);
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::CreateNamedIdUnpinned(PageId page_id,
                                                                                 bool over_torn) {
    // **Any core may place a page at a chosen id** (AT-S5b, `catalog.md`
    // CT5): what admits exactly one caller per id is the claim itself,
    // `ClaimNamedIdLocked` under the structure and map latches, and every
    // loser gets `AlreadyExists` - redo's heal and bootstrap's roots are
    // the callers, and a catalog chain's growth takes `CreateNew` since the
    // reserved overflow range went. Pinned by `free_map_race_test.cpp`'s
    // `OnlyOneCallerEverPlacesAPageAtAChosenId` (user range) and
    // `device_page_store_test.cpp`'s
    // `APeerPlacesAPageAtAChosenIdInTheSystemRange` (system range).
    if (page_id >= kMaxPageCount) {
        return Status::OutOfRange("DevicePageStore: page id " + std::to_string(page_id) +
                                  " is beyond the " + std::to_string(kMaxPageCount) +
                                  "-page design ceiling");
    }
    // **The device work first, the claim under the hold** (AM-S2). Growing
    // the file and reading it to prove a page was never written are exactly
    // what the structure latch may not span, so they run here and the
    // decision they feed is re-taken inside `ClaimNamedIdLocked` - the
    // retry idiom `FetchPinned` uses for a page in flight.
    //
    // **The slot before the claim** (BE-R1, BE-R4): a full pool refuses here,
    // with no id claimed, rather than after the map bit is set.
    auto reserved = ReserveFrame();
    if (!reserved.ok()) return reserved.status();
    ReservedFrame slot(*this, reserved.value());
    if (Status s = EnsureAddressable(page_id); !s.ok()) return s;
    if (auto region = EnsureRegionResident(FreeMapRegionOf(page_id)); !region.ok()) {
        return region.status();
    }
    // Read only if the bit looks set, which is the one case the answer is
    // needed for; a clear bit is a free page and the device says nothing
    // about it. Racy on purpose - a bit that changes under us comes back as
    // `kNeedsDeviceRead` and this loop reads it then.
    bool device_read = false;
    bool device_spare = false;
    for (;;) {
        if (IsAllocated(page_id) && !device_read) {
            device_spare = DeviceHoldsNoPage(page_id, over_torn);
            device_read = true;
        }
        // **Both latches, frames outer and map inner** - the declared order
        // (`device_page_store.hpp`, AM-S3). `ClaimNamedIdLocked` reads the
        // map's bit and the frame table's `frames_.count(page_id)`; under
        // the map latch alone that `count` would race `InsertFrame`'s
        // `emplace`, and a missed node hands a live page to a second
        // caller. Neither hold spans device work: the device reads above
        // are re-validated under them.
        FramesGuard structure(structure_latch());
        LatchGuard alloc(map_latch());
        auto claimed = ClaimNamedIdLocked(page_id, device_read, device_spare);
        if (!claimed.ok()) return claimed.status();
        if (claimed.value() == ClaimOutcome::kClaimed) {
            // Recorded under the same hold that set the bit, so no second
            // claimer can see the bit without seeing this (AM-S3).
            claiming_.insert(page_id);
            break;
        }
        // The bit was set after all and nobody had asked the device yet.
        // The hold ends here, and the next turn asks.
        device_read = false;
    }

    // Drops the claim however this function leaves, so a failed
    // `EnsureAddressable` above or a throwing allocation below cannot
    // strand an id in `claiming_` and refuse it forever (AM-S3).
    class ClaimGuard {
    public:
        ClaimGuard(DevicePageStore& store, PageId page_id) noexcept
            : store_(store), page_id_(page_id) {}
        ~ClaimGuard() {
            LatchGuard alloc(store_.map_latch());
            store_.claiming_.erase(page_id_);
        }
        ClaimGuard(const ClaimGuard&) = delete;
        ClaimGuard& operator=(const ClaimGuard&) = delete;

    private:
        DevicePageStore& store_;
        PageId page_id_;
    };
    ClaimGuard claim(*this, page_id);

    // The claim is dropped after this returns, by which time the frame is in
    // the table and `frames_.count` is what refuses the next caller.
    return PublishFreshPage(page_id, std::move(slot));
}

StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> DevicePageStore::CreateNewUnpinned() {
    return CreateNewFrom(/*headerless=*/false);
}

PageId DevicePageStore::PopFreeListLocked() {
    // The lowest id first, so reuse fills the file from the front. An id
    // that is resident or has a fault in flight stays listed for a later
    // pop: a clear bit has no resident frame (`FreePage` erases it in the
    // hold that clears the bit), so a resident one is defence, but a fault
    // that read the bit while it was still set and is reading the device now
    // is real - handing its id out would race the dead image into the new
    // page's frame (BF-R6).
    for (auto listed = free_list_.begin(); listed != free_list_.end();) {
        const PageId id = *listed;
        if (loading_.count(id) != 0 || frames_.count(id) != 0) {
            ++listed;
            continue;
        }
        listed = free_list_.erase(listed);
        MapRegion* pages = MutableRegion(FreeMapRegionOf(id));
        // Regions are never removed, and `FreePage` found this one; a set
        // bit is an id a `CreateAt` took - it leaves the list then, so this
        // is a backstop rather than a live case.
        if (pages == nullptr) continue;
        const auto map = std::span<std::byte, kPageSize>(pages->free_map);
        if (FreeMapIsAllocated(map, FreeMapBitIndexOf(id))) continue;
        FreeMapAllocate(map, FreeMapBitIndexOf(id));
        pages->dirty = true;
        ++allocated_pages_;
        ++pages_reused_;
        NoteFreeListSize();
        return id;
    }
    NoteFreeListSize();
    return kInvalidPageId;
}

StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> DevicePageStore::CreateNewFrom(
    bool headerless) {
    // The slot before the claim, as `CreateAtUnpinned`'s (BE-R1): a
    // reservation may sweep and write back, which no claim is held across.
    // A claim refused below gives the slot back with the guard.
    auto reserved = ReserveFrame();
    if (!reserved.ok()) return reserved.status();
    ReservedFrame slot(*this, reserved.value());
    auto fresh = ClaimFreshId(headerless);
    if (!fresh.ok()) return fresh.status();
    const PageId page_id = fresh.value().page_id;
    if (headerless) {
        if (Status s = MarkHeaderlessBeforeInsert(page_id); !s.ok()) {
            ReleaseClaim(page_id, fresh.value().popped);
            return s;
        }
    }
    auto inserted = PublishFreshPage(page_id, std::move(slot));
    if (!inserted.ok()) return inserted.status();
    return std::make_pair(page_id, inserted.value());
}

StatusOr<DevicePageStore::FreshId> DevicePageStore::ClaimFreshId(bool headerless) {
    PageId page_id = kInvalidPageId;
    // **The free list first** (BF-R6), under the frame table then the map -
    // the declared order - because the pop asks both: the bit is the map's,
    // and "resident or in flight" is the frame table's. The relaxed count
    // keeps the common case, an empty list, to one load. Never for a
    // headerless create.
    if (!headerless && free_listed_.load(std::memory_order_relaxed) != 0) {
        AssertOrderBeforeFrames("CreateNew");
        FramesGuard structure(structure_latch());
        LatchGuard alloc(map_latch());
        page_id = PopFreeListLocked();
    }
    const bool popped = page_id != kInvalidPageId;
    // FM3/FM5: the search crosses regions, and creates the next one when it
    // runs off the end of the last. **Every core's allocation**: every core
    // reaches the map under the structure latch, and the hint keeps the
    // search to one region's map in the steady state.
    // **Scan and mark are one hold, and the device work is outside it**
    // (AM-S2), or two threads take the same clear bit
    // (`tests/alloc_race_test.cpp`). The loop turns only when the scan
    // reaches a region this store has not loaded.
    while (page_id == kInvalidPageId) {
        std::uint32_t missing_region = 0;
        {
            LatchGuard alloc(map_latch());
            auto claimed = ClaimNextFreeIdLocked(&missing_region);
            if (!claimed.ok()) return claimed.status();
            page_id = claimed.value();
            // A headerless claim is hidden from every map copy until its
            // headerless bit is set (`headerless_claims_`), in this hold so
            // no copy sees the free bit alone.
            if (headerless && page_id != kInvalidPageId) headerless_claims_.push_back(page_id);
        }
        if (page_id != kInvalidPageId) break;
        // Outside the hold: this reads the device, or grows the file.
        if (auto region = EnsureRegionResident(missing_region); !region.ok()) {
            return region.status();
        }
    }

    // The id is this caller's alone now - its bit is set, and it was clear
    // under the hold that set it - so the rest needs no hold. A clear bit
    // has no resident frame (`FreePage` erases it in the hold that clears
    // the bit), so the in-use test `CreateAtUnpinned` makes is not repeated
    // here; a fault that races the insert below on a reused id is what
    // `InsertFrame`'s create refusal answers.
    // **A create that fails after its claim gives the claim back.** Left
    // set, the bit is an allocated id no page will ever be written at - a
    // read answers "allocated but never written" for the life of the
    // volume (BF-S4's sim, an injected growth refusal).
    if (Status s = EnsureAddressable(page_id); !s.ok()) {
        ReleaseClaim(page_id, popped);
        return s;
    }
    return FreshId{page_id, popped};
}

StatusOr<PageId> DevicePageStore::ClaimNewId() {
    // `CreateNewFrom`'s order: the slot, then the id.
    auto reserved = ReserveFrame();
    if (!reserved.ok()) return reserved.status();
    ReservedFrame slot(*this, reserved.value());
    auto fresh = ClaimFreshId(/*headerless=*/false);
    if (!fresh.ok()) return fresh.status();
    LatchGuard alloc(map_latch());
    claimed_.emplace(fresh.value().page_id,
                     HeldClaim{std::exchange(slot.slot_, kNoSlot), fresh.value().popped});
    return fresh.value().page_id;
}

std::optional<DevicePageStore::HeldClaim> DevicePageStore::TakeClaim(PageId page_id) noexcept {
    LatchGuard alloc(map_latch());
    auto held = claimed_.find(page_id);
    if (held == claimed_.end()) return std::nullopt;
    const HeldClaim claim = held->second;
    claimed_.erase(held);
    return claim;
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::CreateClaimedUnpinned(PageId page_id) {
    const std::optional<HeldClaim> claim = TakeClaim(page_id);
    if (!claim.has_value()) return PageStore::CreateClaimedUnpinned(page_id);
    // The slot is this caller's and the id is claimed and addressable, so
    // neither the pool nor the device can refuse what is left.
    return PublishFreshPage(page_id, ReservedFrame(*this, claim->slot));
}

void DevicePageStore::ReleaseClaimedId(PageId page_id) noexcept {
    const std::optional<HeldClaim> claim = TakeClaim(page_id);
    if (!claim.has_value()) return;
    { const ReservedFrame slot(*this, claim->slot); }  // the slot goes back first
    ReleaseClaim(page_id, claim->popped);
}

void DevicePageStore::ReleaseClaim(PageId page_id, bool popped) noexcept {
    AssertNotUnderMapHold("ReleaseClaim");
    LatchGuard map(map_latch());
    MapRegion* pages = MutableRegion(FreeMapRegionOf(page_id));
    if (pages == nullptr) return;  // the claim found it; regions are never removed
    FreeMapRelease(std::span<std::byte, kPageSize>(pages->free_map), FreeMapBitIndexOf(page_id));
    pages->dirty = true;
    --allocated_pages_;
    // A headerless claim given back before its mark: a later headered claim
    // of the id must not be masked.
    std::erase(headerless_claims_, page_id);
    // **Onto the free list, never back under the cursor.** While the id was
    // claimed, a map copy on another core may have put its free bit on the
    // device, and a write that landed is not undone by clearing the bit
    // here. The cursor serves headerless creates and the list never does
    // (BF-R6), so a given-back id is only ever reissued headered, for which
    // a durable free bit ahead of its bytes reads `NotFound`; a cursor
    // stepped back over it could hand it to a Waystone directory page whose
    // headerless bit is not durable - the map write order's failure, with
    // no flush to order it (`FlushMaps`).
    if (popped) --pages_reused_;
    free_list_.insert(page_id);
    NoteFreeListSize();
}

void DevicePageStore::ListWithheldFrees() {
    AssertNotUnderMapHold("ListWithheldFrees");
    LatchGuard map(map_latch());
    free_list_.merge(withheld_frees_);
    NoteFreeListSize();
}

StatusOr<PageStore::FreeOutcome> DevicePageStore::FreePageInto(PageId page_id,
                                                               std::set<PageId>& list) {
    if (page_id < system_floor_ || page_id >= kMaxPageCount || IsMapPageId(page_id)) {
        return Status::Corruption("DevicePageStore: page " + std::to_string(page_id) +
                                  " is a system or map page and is never freed");
    }
    // **One hold, the frame table then the map** (BF-R5): the frame's erase
    // and the bit's clear are one step, so no accessor ever finds a clear
    // bit with a resident frame - which is what lets the armed hit serve a
    // frame it found without asking the bit (DO's E4b).
    AssertOrderBeforeFrames("FreePage");
    FramesGuard structure(structure_latch());
    LatchGuard map(map_latch());
    if (!IsAllocatedLocked(page_id)) {
        return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                " is already free");
    }
    // A headerless page is unlogged and carries no checksum, so a reused id
    // would read its dead image after a crash; no relation owns one.
    if (IsHeaderlessLocked(page_id)) {
        return Status::Corruption("DevicePageStore: page " + std::to_string(page_id) +
                                  " is headerless and is never freed");
    }
    // In flight: a fault reading the device, a `CreateAt` between its claim
    // and its insert, or a `ClaimNew` claim not yet published or given
    // back. Each finishes, and the caller asks again.
    if (loading_.count(page_id) != 0 || claiming_.count(page_id) != 0 ||
        claimed_.count(page_id) != 0) {
        return FreeOutcome::kDeferred;
    }
    if (auto it = frames_.find(page_id); it != frames_.end()) {
        Frame& frame = it->second;
        // A pin or a latch is a holder; a writeback's claim holds a raw
        // `Frame*` from its copy to its clean. The bytes are dead either
        // way, but the frame is not this call's to take from under them.
        if (frame.pins != 0 || frame.writing ||
            (latch_armed_ && PageLatch::IsHeld(frame.latch))) {
            return FreeOutcome::kDeferred;
        }
        if (RawPageType(std::span<const std::byte, kPageSize>(*frame.bytes)) ==
            static_cast<std::uint8_t>(PageType::kCabinBound)) {
            return Status::Corruption("DevicePageStore: page " + std::to_string(page_id) +
                                      " is a Bound Cabin page and is never freed");
        }
        // Dirty or not (BF-Q7 (a)): after the replay gate no record names the
        // page, so its recLSN guards nothing, and a writeback of the dead
        // bytes could land over a reuse. The slot goes back poisoned
        // (`ReturnSlotLocked`), so a span someone kept reads 0xEF.
        ReleaseFrameLocked(frame);
    }
    MapRegion* pages = MutableRegion(FreeMapRegionOf(page_id));  // allocated, so present
    FreeMapRelease(std::span<std::byte, kPageSize>(pages->free_map), FreeMapBitIndexOf(page_id));
    pages->dirty = true;
    --allocated_pages_;
    ++pages_freed_;
    list.insert(page_id);
    NoteFreeListSize();
    if (log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
        log_->Trace("pagestore", "freed page=" + std::to_string(page_id));
    }
    return FreeOutcome::kFreed;
}

std::uint64_t DevicePageStore::pages_freed() const noexcept {
    AssertNotUnderMapHold("pages_freed");
    LatchGuard map(map_latch());
    return pages_freed_;
}

std::uint64_t DevicePageStore::pages_reused() const noexcept {
    AssertNotUnderMapHold("pages_reused");
    LatchGuard map(map_latch());
    return pages_reused_;
}

Status DevicePageStore::RaiseAllocationFloor(PageId first_allocatable_page_id) {
    // Equal is the legal terminal case - "no id left" - and CreateNew()
    // already reports that as OutOfSpace. Above it there is no bit to find
    // and no page to address, so the log named an id this build cannot have
    // written.
    if (first_allocatable_page_id > kMaxPageCount) {
        return Status::OutOfRange("DevicePageStore: allocation floor " +
                                  std::to_string(first_allocatable_page_id) +
                                  " is beyond the " + std::to_string(kMaxPageCount) +
                                  "-page design ceiling");
    }
    if (first_allocatable_page_id > next_new_page_id_) {
        next_new_page_id_ = first_allocatable_page_id;
        if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
            log_->Debug("pagestore", "allocation floor raised to " +
                                         std::to_string(next_new_page_id_));
        }
    }
    return Status::OK();
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::GetUnpinned(PageId page_id) {
    return Resolve(page_id, /*mark_dirty=*/true, FetchHeat::kWarm);
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::GetForReadUnpinned(PageId page_id) {
    return Resolve(page_id, /*mark_dirty=*/false, FetchHeat::kWarm);
}

Status DevicePageStore::NotAllocated(PageId page_id) const {
    // Names the id: "page id not found" alone says nothing about *which*
    // (redo.cpp names it on its own path for the same reason).
    return Status::NotFound("page id " + std::to_string(page_id) + " not found");
}

Status DevicePageStore::StampPageLsn(PageId page_id, std::uint64_t lsn) {
    return Stamp(page_id, lsn, StampKind::kRecord);
}

Status DevicePageStore::StampWholePage(PageId page_id, std::uint64_t lsn) {
    return Stamp(page_id, lsn, StampKind::kWholePage);
}

Status DevicePageStore::StampReformat(PageId page_id, std::uint64_t lsn) {
    return Stamp(page_id, lsn, StampKind::kReformat);
}

Status DevicePageStore::Stamp(PageId page_id, std::uint64_t lsn, StampKind kind) {
    const bool whole_page = kind != StampKind::kRecord;
    if (lsn == wal::kNoLsn) {
        return Status::InvalidArgument(
            "DevicePageStore: page_lsn 0 means 'never logged' and cannot be stamped");
    }
    wal::NoteStamp(page_id, lsn);  // DZ-S1's premise check (`wal/stamp_audit.hpp`)
    // **Under the structure latch** (AM-S2 step 3e): the `find` walks a
    // table another core may be growing, and a miss on a rehash would lose
    // the stamp of a resident page (`tests/frame_table_race_test.cpp`). The
    // byte writes are memory, made safe by the caller's page hold - or, for
    // a whole-page stamp taken after a later stamp of the page, never made
    // (`page_lsn` is already higher). No caller reaches this with the
    // structure latch held. **The page's stripe** (the header's "In stripes
    // by page id"): a lookup, and this frame's fields.
    LatchGuard stripe(page_stripe(page_id));
    auto it = frames_.find(page_id);
    if (it == frames_.end()) {
        // A whole-page record's page gone from the table was written back
        // before its eviction (census §4 C3): the device holds it, and its
        // record rebuilds it at redo over a lower `page_lsn`.
        if (whole_page) return Status::OK();
        return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                " is not resident, so its page_lsn cannot be stamped");
    }

    Frame& frame = it->second;
    const std::span<std::byte, kPageSize> bytes(*frame.bytes);
    // A whole-page record never lowers `page_lsn` below a change the page
    // holds (census §4 C2); a row record's stamp is the page's newest.
    if (!whole_page || GetPageLsn(std::span<const std::byte, kPageSize>(bytes)) < lsn) {
        SetPageLsn(bytes, lsn);
    }
    frame.MarkDirty(++dirty_gens_);
    // A whole-page record clears the creation's mark (`Frame::never_landed`
    // says why); a row record's does not.
    if (whole_page) frame.never_landed = false;
    if (kind == StampKind::kReformat) frame.owes_image = false;  // paid by that record
    // recLSN is the *oldest* LSN redo must replay to make the page whole,
    // so it is the minimum, not the first: a record logged after its page
    // is released can be stamped after a higher one (wal.md section 11-2).
    // The same minimum is kept since the last writeback copy, for a clean
    // that copy cannot make (`WriteBack`).
    const auto lower = [lsn](wal::Lsn& to) {
        if (to == wal::kNoLsn || lsn < to) to = lsn;
    };
    lower(frame.rec_lsn);
    lower(frame.stamped_since_copy);
    return Status::OK();
}

Status DevicePageStore::SetCoreWalGate(std::uint32_t core, wal::WalDurability* gate) {
    if (core > kPageLatchMaxCoreId) {
        return Status::InvalidArgument("DevicePageStore: core " + std::to_string(core) +
                                       " is past the page latch's core-id bound " +
                                       std::to_string(kPageLatchMaxCoreId) +
                                       ", so there is no WAL gate slot for it");
    }
    if (gate == nullptr) {
        return Status::InvalidArgument("DevicePageStore: a core's WAL gate is taken back with "
                                       "ClearCoreWalGate, not set to null");
    }
    wal::WalDurability* expected = nullptr;
    if (!core_wal_gates_[core].compare_exchange_strong(expected, gate, std::memory_order_acq_rel) &&
        expected != gate) {
        return Status::AlreadyExists("DevicePageStore: core " + std::to_string(core) +
                                     " already has a WAL gate of its own; a second runtime for "
                                     "a live core id would take its writebacks");
    }
    return Status::OK();
}

void DevicePageStore::ClearCoreWalGate(std::uint32_t core,
                                       const wal::WalDurability* gate) noexcept {
    if (core > kPageLatchMaxCoreId) return;
    wal::WalDurability* expected = const_cast<wal::WalDurability*>(gate);
    core_wal_gates_[core].compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
}

wal::WalDurability* DevicePageStore::GateForCaller() const noexcept {
    const std::uint32_t core = CurrentCore();
    if (core <= kPageLatchMaxCoreId) {
        if (wal::WalDurability* own = core_wal_gates_[core].load(std::memory_order_acquire)) {
            return own;
        }
    }
    return wal_gate_;
}

wal::Lsn DevicePageStore::HighestDirtyPageLsn(std::span<const PageId> page_ids,
                                               HeldFrames held) {
    // **The scan under the hold, the wait outside it** (AM-S2 step 3f):
    // `EnsureDurable` may wait on an `fdatasync`, and no latch is held
    // across a durability wait (`device_page_store.hpp`'s acquisition-order
    // block, "Held across a durability wait" bullet).
    //
    // One EnsureDurable for the batch maximum, not one per page: the call
    // is a no-op once the watermark is past, so the highest page_lsn in
    // the batch subsumes every other.
    wal::Lsn highest = wal::kNoLsn;
    {
    FramesGuard structure(structure_latch());
    for (const PageId page_id : page_ids) {
        auto it = frames_.find(page_id);
        if (it == frames_.end() || !it->second.dirty) continue;
        if (LeftPinned(held, it->second.pins)) continue;  // not written: owes no sync
        // Skipped as `StampIfHeadered` skips it: a headerless page has no
        // page_lsn field, so the bytes there are entry data and would gate
        // on a meaningless watermark that `EnsureDurable` can only refuse.
        // Sound only while headerless pages are unlogged; a logged one
        // would need its LSN to reach the gate out of band.
        if (IsHeaderless(page_id)) continue;
        const std::uint64_t page_lsn =
            GetPageLsn(std::span<const std::byte, kPageSize>(*it->second.bytes));
        if (page_lsn > highest) highest = page_lsn;
    }
    }
    return highest;
}

Status DevicePageStore::AwaitWalGate(std::span<const PageId> page_ids, wal::WalDurability* gate,
                                     wal::Lsn* defer, HeldFrames held) {
    if (gate == nullptr) return Status::OK();
    const wal::Lsn highest = HighestDirtyPageLsn(page_ids, held);
    // Nothing logged in this batch, or the log already past it: no wait.
    // Asked here rather than left to `EnsureDurable`'s own no-op, so the
    // phase below counts only the waits a reactor really paid (BI-S3).
    if (highest == wal::kNoLsn || gate->IsDurable(highest)) return Status::OK();
    if (defer != nullptr) {
        *defer = highest;  // the caller parks and asks again (BI-Q4 (a))
        return Status::OK();
    }

    const PhaseTimer timed(CheckpointPhase::kLogGateBatch);  // BI-S1
    if (Status s = gate->EnsureDurable(highest); !s.ok()) {
        // Refusing the flush is the whole point: writing the page anyway
        // would put data on disk ahead of the log that describes it.
        if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
            log_->Error("pagestore", "WAL gate refused a flush up to page_lsn " +
                                         std::to_string(highest) + ": " + s.message());
        }
        return s;
    }
    return Status::OK();
}

Status DevicePageStore::WriteBackRefusal(const wal::WalDurability* gate) const {
    // **Nothing at all once the log fail-stopped** (`wal/durability.hpp`).
    // The page_lsn gate cannot catch it: a page whose record was refused
    // keeps its old, durable page_lsn - a split's leaf, a new page at
    // kNoLsn, a var-heap body - and writing it would put a change on the
    // device that no record lets recovery redo or undo.
    if (gate != nullptr && gate->stopped()) {
        return Status::IoError("pagestore: no page is written back after the log fail-stopped; "
                               "restart the instance to recover");
    }
    // **Nor after a failed data-file sync** (BI-Q3 (a)): the device may have
    // dropped pages this pool already calls clean, and only a restart, which
    // replays the log over them, can stand behind what is written next.
    if (data_sync_.failed()) {
        return Status::IoError("pagestore: no page is written back after a failed data-file "
                               "sync; restart the instance to recover");
    }
    return Status::OK();
}

void DevicePageStore::AwaitWritebackClaim(PageId page_id) {
    const PhaseTimer timed(CheckpointPhase::kClaimWait);  // BI-S1
    // A writeback's claim spans a device write and, at worst, a WAL sync -
    // milliseconds, not the nanoseconds a page latch is held for - so the
    // spin is brief and the rest of the wait sleeps rather than yields
    // (`base/latch.hpp` says what a yield loop costs against an fsync).
    for (std::uint32_t turn = 0;; ++turn) {
        {
            FramesGuard structure(structure_latch());
            auto it = frames_.find(page_id);
            if (it == frames_.end() || !it->second.writing) return;
        }
        // **Unarmed, a staged claim is this thread's to clean** (DZ-S2): the
        // run that staged it is parked on this same thread, so waiting for it
        // would wait forever. The data-sync thread writes on its own; once it
        // has, the clean is done here.
        if (structure_latch() == nullptr) CleanWrittenStagedUnarmed();
        if (turn < 64) {
            std::this_thread::yield();
        } else {
            std::this_thread::sleep_for(std::chrono::microseconds(50));
        }
    }
}

StatusOr<std::size_t> DevicePageStore::WriteBack(std::span<const PageId> page_ids,
                                                  HeldFrames held, wal::Lsn* defer,
                                                  StagedWrite* stage) {
    // Ascending and unique: id order is file order (page.md section 13),
    // and the queue this drains may name a page twice across sweeps.
    std::vector<PageId> ordered(page_ids.begin(), page_ids.end());
    std::sort(ordered.begin(), ordered.end());
    ordered.erase(std::unique(ordered.begin(), ordered.end()), ordered.end());

    // (1) durable: one gate call for the batch maximum, before any byte
    // moves - the whole of flush-before-evict. **One gate for the whole
    // writeback** (BA-S1): the calling core's, chosen once, so the batch's
    // call and every run's below ask the same manager.
    wal::WalDurability* const gate = GateForCaller();
    if (Status s = WriteBackRefusal(gate); !s.ok()) return s;
    if (Status s = AwaitWalGate(ordered, gate, defer, held); !s.ok()) return s;
    if (defer != nullptr && *defer != wal::kNoLsn) return std::size_t{0};

    // **Three phases per run, and the device call is the one between the
    // holds** (AM-S2 step 3f). The run detection, the checksum stamp and the
    // clean all walk `frames_`, which another core may be growing; the write
    // is device I/O, which this latch may never span.
    //
    // **Every run is copied under the first hold** (AM-S3): the bytes and
    // the `page_lsn` have to be frozen together, or the gate is asked about
    // a record other than the one describing what goes out. **The claim is
    // what keeps the *frame* alive across the three phases** (AT-S10e's
    // `Frame::writing`): `FreePage` defers a claimed frame, `ReleaseScanSlot`
    // abandons a dirty one and the sweep only queues it, so the third
    // phase's `find` is certain to hit. A frame `FreePage` discarded before
    // the claim is simply not found here, and is not this writeback's.
    //
    // **And each page is copied under its own page latch, shared** (AT-S8,
    // step 1b). The structure latch orders the table, not the bytes: a
    // writer holds a frame's page latch exclusive while it mutates, and the
    // frame is marked dirty at the *fetch*, before the mutation. A copy taken
    // under the structure latch alone could therefore be half of another
    // core's write - persisted with a valid checksum - and the clean below
    // then dropped the dirty mark and the recLSN of a frame whose last write
    // had not gone out: a committed change the next checkpoint's dirty table
    // no longer names and the redo start may pass, and one a clean eviction
    // discards outright. The share waits out a foreign
    // exclusive holder, which is running rather than parked - no task parks
    // holding a pin (the header's page-latch section) - and one page latch is
    // held at a time, so writeback adds no page-against-page pair. The clean
    // is then conditional on what the copy saw (`CopiedPage`).
    //
    // **And each frame is claimed from its copy to its clean** (AT-S10e,
    // `Frame::writing`). The generation made the clean honest and left the
    // *order* of two writebacks' device writes to chance: one that copied
    // an older image could land it after a newer one had gone out and
    // cleaned the frame. A claimed frame is another writeback's until its
    // clean; `kWait` waits for that and looks again, `kSkip` leaves it. The
    // wait holds no claim of this call's own - a run is claimed, written
    // and released before the next is looked at - so two writebacks cannot
    // wait on each other. **A staged call is the exception** (DZ-S2): it
    // holds its earlier runs' claims while it waits on a later page. No
    // cycle follows, because one checkpoint stages at a time in the
    // instance (DZ-R3) and no other writeback waits holding a claim.
    std::size_t written = 0;
    std::vector<std::byte> scratch;
    std::vector<CopiedPage> copied;
    // Reserved once, so the push under the structure latch - after a claim
    // is set - cannot allocate.
    copied.reserve(kWritebackRunPages);
    // Gives back the claims on `copied` when a run leaves its iteration by
    // any path - an error return, a thrown allocation - that is not the
    // clean, which gives them back itself and empties `copied`. A claimed
    // frame is dirty, so it is still in the table.
    struct ClaimRelease {
        DevicePageStore& store;
        std::vector<CopiedPage>& copied;
        ~ClaimRelease() {
            if (copied.empty()) return;
            FramesGuard structure(store.structure_latch());
            for (CopiedPage& page : copied) page.frame->writing = false;
            copied.clear();
        }
    };
    for (std::size_t i = 0; i < ordered.size();) {
        std::size_t run = 0;
        std::size_t run_pins = 0;  // the allowance the run's pins ride (below)
        std::uint64_t run_lsn = wal::kNoLsn;
        copied.clear();
        const ClaimRelease claims{*this, copied};
        bool claimed_elsewhere = false;
        {
            FramesGuard structure(structure_latch());
            auto it = frames_.find(ordered[i]);
            if (it == frames_.end() || !it->second.dirty || LeftPinned(held, it->second.pins)) {
                ++i;  // evicted, written by someone else, or pinned under kSkipPinned: not ours
                continue;
            }
            if (it->second.writing) {
                if (held != HeldFrames::kWait) {
                    ++i;  // its writer carries it, or leaves it dirty
                    continue;
                }
                claimed_elsewhere = true;
            } else {
                // Extend the run while the next ids are consecutive,
                // resident, dirty and unclaimed - the shape one
                // WritePageRun can take.
                run = 1;
                while (run < kWritebackRunPages && i + run < ordered.size() &&
                       ordered[i + run] == ordered[i] + run) {
                    auto next = frames_.find(ordered[i + run]);
                    if (next == frames_.end() || !next->second.dirty || next->second.writing ||
                        LeftPinned(held, next->second.pins)) {
                        break;
                    }
                    ++run;
                }

                // Claimed and pinned here, under the hold that found them.
                // The claim and the dirty mark keep the frame resident - only
                // the claim's holder cleans it - and the pin is the half of
                // the page latch `UnpinFrame` gives back after the copy.
                //
                // **The run's pins ride an allowance of their own**, given
                // back when the copy below has returned the last of them. A
                // run holds up to `kWritebackRunPages` pins, which is the
                // whole of `kPinCeiling`, and a writeback is reached from
                // inside operations that hold pins of their own - a fault's
                // inline drain, a harness's sync inside a statement - so
                // counted against the per-operation ceiling a full run under
                // any such caller would abort a Debug build for a bound it
                // did not exceed. Found when bootstrap's fixed catalog roots
                // reached eight consecutive pages (11..18, CX-S1a).
                pin_allowance_ += run;
                run_pins = run;
                for (std::size_t k = 0; k < run; ++k) {
                    Frame& frame = frames_.find(ordered[i + k])->second;
                    CountPin(frame);
                    frame.writing = true;
                    copied.push_back(CopiedPage{&frame});
                }
            }
        }
        if (claimed_elsewhere) {
            // Outside the hold. The other writeback's copy may be older than
            // what this caller must see written, so this waits for its clean
            // and then asks again: still dirty means a later write it did not
            // carry, and this writeback takes it.
            AwaitWritebackClaim(ordered[i]);
            continue;
        }

        scratch.resize(run * kPageSize);
        for (std::size_t k = 0; k < run; ++k) {
            const PageId page_id = ordered[i + k];
            CopiedPage& page = copied[k];
            // Outside the structure latch, PinFrame's order. In the background
            // drain a held frame ends the run here: the prefix goes out, the
            // rest keep their dirty marks, and their pins are returned.
            if (held == HeldFrames::kWait) {
                AcquirePageLatch(page_id, *page.frame, PinMode::kShared);
            } else if (!TryAcquirePageLatchShared(page_id, *page.frame)) {
                FramesGuard structure(structure_latch());
                for (std::size_t rest = k; rest < run; ++rest) {
                    UncountPin(*copied[rest].frame);
                    copied[rest].frame->writing = false;
                }
                copied.resize(k);
                run = k;
                // A prefix of two or more pages goes out as one run, whose
                // buffer must be the prefix's own length or every device
                // refuses it (the audit's G23).
                scratch.resize(run * kPageSize);
                break;
            }
            {
                FramesGuard structure(structure_latch());
                // Our share excludes every other core's exclusive hold, so the
                // bytes are whole, and the generation covers every write
                // after it. **A flush by a task holding this page exclusive
                // is excluded** (the header's `kWait` rule): the share would
                // re-enter its own latch, but since AT-S10e another writeback
                // can hold the claim and wait on that latch while this one
                // waits on the claim.
                page.dirty_gen = page.frame->dirty_gen;
                page.frame->stamped_since_copy = wal::kNoLsn;
                // **The copy is what the device will hold, so the page owes
                // an image again** (DB-R1): the next write fetch logs it
                // before changing it. Set at the copy, not the clean, so a
                // write fetched before this copy and latched after it - the
                // generation's case above - pays it too.
                page.frame->owes_image = true;

                // **Copied under the hold, always, and that is what makes the
                // gate below mean anything** (AM-S3): a stamper on another
                // core can raise a page's `page_lsn` after the batch gate, so
                // the copy freezes the bytes *and* the LSN together and the
                // number gated on below is the number in what is written
                // (`EvictionWritebackTest.FlushBeforeEvictHoldsWithTwoCoresDirtyingOnePage`).
                std::memcpy(scratch.data() + k * kPageSize, page.frame->bytes->data(), kPageSize);
            }
            // (2) checksum, the last thing that touches a page before it goes
            // out (page.md section 8) - **into the copy, never the frame**
            // (DX-S2): the frame is held shared, so a stamp there raced every
            // other share's read of the field. Skipped for a headerless page,
            // which has no field to put one in.
            StampIfHeadered(page_id,
                            std::span<std::byte, kPageSize>(scratch.data() + k * kPageSize,
                                                            kPageSize));
            UnpinFrame(page_id);  // the share and the pin, one page at a time
            if (after_writeback_copy_for_test_) after_writeback_copy_for_test_(page_id);

            // **Skipped for a headerless page**, for the reason
            // `AwaitWalGate` and the stamping loop skip it: there is no
            // page_lsn field there, so the bytes at that offset are
            // payload and read back as an arbitrary number. Found by the
            // simulation corpus, which failed on nine seeds with
            // `lsn 18446744073709551615 is at or past the append point`
            // - a var-heap body's bytes, gated on as though they were a
            // record.
            if (IsHeaderless(page_id)) continue;
            const std::uint64_t lsn = GetPageLsn(std::span<const std::byte, kPageSize>(
                scratch.data() + k * kPageSize, kPageSize));
            if (lsn > run_lsn) run_lsn = lsn;
            page.carries_lsn = lsn != wal::kNoLsn;
        }
        // Every pin the claim took is back - by `UnpinFrame`, or uncounted
        // with the held suffix - and nothing above leaves the loop early.
        if (run_pins != 0) RevokePins(run_pins);

        if (run == 0) {  // the run's first frame was held: nothing to write
            ++i;
            continue;
        }

        // **The gate, on exactly what is about to go out.** `AwaitWalGate`
        // above is the batch's one call and stays, because it is a no-op
        // once the watermark is past and covers the ordinary case in one
        // round trip; this is the arm that catches a page whose record
        // arrived after it.
        if (gate != nullptr && run_lsn != wal::kNoLsn && !gate->IsDurable(run_lsn)) {
            if (defer != nullptr) {
                // Unwritten: `claims` gives the run's frames back still
                // dirty, and the caller re-runs once the log is past it.
                *defer = run_lsn;
                return written;
            }
            const PhaseTimer timed(CheckpointPhase::kLogGateRun);  // BI-S1
            if (Status s = gate->EnsureDurable(run_lsn); !s.ok()) {
                if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                    log_->Error("pagestore", "WAL gate refused a writeback up to page_lsn " +
                                                 std::to_string(run_lsn) + ": " + s.message());
                }
                return s;
            }
        }

        // **Staged** (DZ-S2): the run's copy and its claims go to `stage`,
        // whose writer writes and whose clean cleans; `claims` gives back
        // nothing now. The scratch and the claim list are replaced, each
        // reserved again outside any hold.
        if (stage != nullptr) {
            // The slot first: a throwing push then leaves the claims on
            // `copied`, where `claims` gives them back.
            StagedWrite::Run& staged_run = stage->runs_.emplace_back();
            staged_run.first = ordered[i];
            staged_run.bytes = std::move(scratch);
            staged_run.copied = std::move(copied);
            scratch = {};
            copied = {};
            copied.reserve(kWritebackRunPages);
            written += run;
            i += run;
            continue;
        }

        // (3) write: one device call for a run, per page otherwise, and
        // best-effort by spec §4 - a device without a real scatter write
        // still sees the pages land in file order.
        Status wrote;
        {
            const PhaseTimer timed(CheckpointPhase::kPageWrite);  // BI-S1
            wrote = run > 1 ? device_.WritePageRun(ordered[i], static_cast<std::uint32_t>(run),
                                                   std::span<const std::byte>(scratch))
                            : device_.WritePage(ordered[i], std::span<const std::byte, kPageSize>(
                                                                scratch.data(), kPageSize));
        }
        if (wrote.ok()) data_sync_.NoteWritten(run);
        if (!wrote.ok()) {
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("pagestore", "write failed for page " +
                                             std::to_string(ordered[i]) + " (run of " +
                                             std::to_string(run) + "): " + wrote.message());
            }
            return wrote;
        }

        // (4) clean, only now: a failure above leaves the frame dirty and
        // its recLSN intact, so the next writeback retries it. **And only
        // what the copy covered** (step 1b): a generation that moved since
        // the copy is a write fetched after it, whose bytes did not go out;
        // that frame stays dirty, and a later writeback carries it. **Its
        // recLSN moves up to the lowest LSN stamped since the copy**, where
        // a stamp came: the image holds every change stamped before it, and
        // one still unstamped lowers `rec_lsn` to its LSN when it stamps.
        // That rests on every record's change being in the frame when the
        // record is appended, or made under a page hold taken before the
        // append and kept to the stamp (`AssertionEnforcer::AbortTxn`, the undo
        // recycle): an unstamped record then describes bytes already in the
        // frame or behind a hold no copy enters, and any later copy - a
        // checkpoint's flush among them - carries them. With no stamp since,
        // the recLSN it had stays.
        // The claim goes back here too, clean or not, under the same hold: a
        // waiter that sees it gone sees the clean with it.
        {
            FramesGuard structure(structure_latch());
            CleanCopiedLocked(copied);
            copied.clear();  // given back here, so `claims` has nothing to do
        }
        written += run;
        i += run;
    }
    return written;
}

void DevicePageStore::CleanCopiedLocked(std::span<CopiedPage> copied) {
    for (CopiedPage& page : copied) {
        Frame& frame = *page.frame;  // resident: claimed, so dirty
        frame.writing = false;
        // The copy reached the device with a creation's bytes in it -
        // **only if it carries a `page_lsn`** (WAL-AF-002 census §4 C4):
        // every creator formats before it logs and stamps after, and a copy
        // is taken under a share that excludes the creator's hold, so a
        // stamped copy holds the format. A copy of the zeroed frame taken
        // before its creator's grant (`CreatePinned`) lands no format, and
        // the mark stays for the publish to write the page.
        if (page.carries_lsn) frame.never_landed = false;
        if (frame.dirty_gen != page.dirty_gen) {
            if (frame.stamped_since_copy != wal::kNoLsn) frame.rec_lsn = frame.stamped_since_copy;
            continue;
        }
        frame.dirty = false;
        frame.rec_lsn = wal::kNoLsn;  // nothing to replay into it
        if (log_ != nullptr && log_->enabled(LogLevel::kTrace)) {
            log_->Trace("pagestore", "wrote page=" + std::to_string(frame.page_id));
        }
    }
}

StatusOr<std::shared_ptr<DevicePageStore::StagedWrite>> DevicePageStore::StageWriteBack(
    std::span<const PageId> page_ids, wal::Lsn* defer) {
    auto staged = std::make_shared<StagedWrite>();
    staged->armed_ = structure_latch() != nullptr;
    staged->gate_ = GateForCaller();  // the one `WriteBack` asks below
    try {
        auto copied = WriteBack(page_ids, HeldFrames::kWait, defer, staged.get());
        if (!copied.ok()) {
            // Runs staged before the refusal are claimed: given back dirty,
            // with no write on this thread; the next writeback carries them.
            CleanStaged(*staged);
            return copied.status();
        }
        if (staged->runs_.empty()) {
            staged->state_.store(StagedWrite::kCleaned, std::memory_order_release);
            return staged;
        }
        if (!staged->armed_) staged_unarmed_.push_back(staged);
        // The job owns a reference, so the stage outlives whichever of it and
        // the run's task lets go first.
        data_sync_.Post([this, staged] {
            WriteStagedRuns(*staged);
            if (staged->armed_) {
                CleanStaged(*staged);
            } else {
                staged->state_.store(StagedWrite::kWritten, std::memory_order_release);
            }
        });
    } catch (...) {
        // A thrown allocation before the job was queued - in the staging, the
        // list push or the post: no thread will clean, so the staged claims
        // go back here, their frames dirty, as `ClaimRelease` gives back an
        // unstaged run's.
        if (staged->state_.load(std::memory_order_acquire) == StagedWrite::kStaged) {
            CleanStaged(*staged);
        }
        throw;
    }
    return staged;
}

void DevicePageStore::WriteStagedRuns(StagedWrite& staged) {
    for (StagedWrite::Run& r : staged.runs_) {
        const std::size_t pages = r.copied.size();
        // The log fail-stopped or a data-file sync failed since the copy:
        // nothing more goes out, as `WriteBack` refuses.
        Status wrote = WriteBackRefusal(staged.gate_);
        if (wrote.ok()) {
            wrote = pages > 1 ? device_.WritePageRun(r.first, static_cast<std::uint32_t>(pages),
                                                     std::span<const std::byte>(r.bytes))
                              : device_.WritePage(r.first, std::span<const std::byte, kPageSize>(
                                                               r.bytes.data(), kPageSize));
        }
        if (wrote.ok()) data_sync_.NoteWritten(pages);
        if (!wrote.ok()) {
            if (log_ != nullptr && log_->enabled(LogLevel::kError)) {
                log_->Error("pagestore", "staged write failed for page " + std::to_string(r.first) +
                                             " (run of " + std::to_string(pages) +
                                             "): " + wrote.message());
            }
            staged.status_ = std::move(wrote);
            return;
        }
        ++staged.written_runs_;
    }
}

void DevicePageStore::CleanStaged(StagedWrite& staged) {
    std::size_t cleaned = 0;
    {
        FramesGuard structure(structure_latch());
        for (std::size_t r = 0; r < staged.runs_.size(); ++r) {
            std::vector<CopiedPage>& copied = staged.runs_[r].copied;
            if (r < staged.written_runs_) {
                CleanCopiedLocked(copied);
                cleaned += copied.size();
            } else {
                for (CopiedPage& page : copied) page.frame->writing = false;  // dirty still
            }
            copied.clear();
        }
    }
    staged.cleaned_pages_ = cleaned;
    staged.state_.store(StagedWrite::kCleaned, std::memory_order_release);
}

void DevicePageStore::CleanWrittenStagedUnarmed() {
    std::erase_if(staged_unarmed_, [this](const std::shared_ptr<StagedWrite>& staged) {
        const int state = staged->state_.load(std::memory_order_acquire);
        if (state == StagedWrite::kWritten) CleanStaged(*staged);
        return state != StagedWrite::kStaged;
    });
}

StatusOr<std::size_t> DevicePageStore::FinishStaged(StagedWrite& staged) {
    if (!staged.armed_) {
        // The store's one thread: clean it if no waiter has, and forget it.
        if (staged.state_.load(std::memory_order_acquire) == StagedWrite::kWritten) {
            CleanStaged(staged);
        }
        std::erase_if(staged_unarmed_,
                      [&](const std::shared_ptr<StagedWrite>& s) { return s.get() == &staged; });
    }
    if (!staged.status_.ok()) return staged.status_;
    return staged.cleaned_pages_;
}

StatusOr<std::size_t> DevicePageStore::DrainForPressure() {
    // Between two runs of a refused statement, so this thread holds no pin
    // and no latch - checked in every build - and `kSkip` is the tick's own
    // drain (DX-S2).
    RequireNoPinsHeld("DevicePageStore::DrainForPressure");  // DX-R3, as DX-R2
    return DrainDirtyEvictionQueue(HeldFrames::kSkip);
}

StatusOr<std::size_t> DevicePageStore::DrainDirtyEvictionQueue(HeldFrames held,
                                                               std::size_t* budget) {
    assert(held != HeldFrames::kWait && "a drain owes no barrier and never waits");
    const std::vector<PageId> queued =
        budget != nullptr ? TakeDirtyEvictionQueue(*budget) : TakeDirtyEvictionQueue();
    if (budget != nullptr) *budget -= queued.size();
    if (queued.empty()) return std::size_t{0};
    auto written = WriteBack(queued, held);
    if (!written.ok() || written.value() == 0) return written;
    dirty_drained_.Add(written.value());
    // Its pages start for the device now, not at the next checkpoint step's
    // request (`data_syncer.hpp`, the writeback request).
    data_sync_.RequestWriteback();
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("pagestore", "writeback drained " + std::to_string(written.value()) +
                                     " queued dirty page(s)");
    }
    return written;
}

std::size_t DevicePageStore::MaintainFreeReserve(std::size_t* budget) {
    if (capacity_ == 0) return 0;
    const std::size_t low = std::max<std::size_t>(capacity_ / 16, 1);
    const std::size_t high = std::max<std::size_t>(capacity_ / 8, low);
    // Slots in use include every fill in flight: what the next reservation sees.
    auto free_count = [this] {
        const std::size_t used =
            SlotsInUseLocked() + window_promised_.load(std::memory_order_relaxed);
        return used < capacity_ ? capacity_ - used : 0;
    };
    {
        FramesGuard structure(structure_latch());
        if (free_count() >= low) return 0;
    }
    std::size_t reclaimed_total = 0;
    ReclaimWalk walk;
    // One deficit's worth per call at most: peers faulting meanwhile can take
    // freed slots as fast as batches free them, and the next tick goes on.
    while (reclaimed_total < high && (budget == nullptr || *budget != 0)) {
        SweepResult batch;
        std::size_t slots = 0;
        {
            FramesGuard structure(structure_latch());
            const std::size_t free = free_count();
            if (free >= high) break;
            const std::size_t want = std::min(ReclaimBatch(), high - free);
            batch = SweepLocked(want, kBatchStepsPerFrame * want);
            slots = SlotCountLocked();
        }
        batches_background_.Add();
        batch_steps_background_.Add(batch.steps);
        reclaimed_background_.Add(batch.reclaimed);
        reclaimed_total += batch.reclaimed;
        auto drained =
            DrainDirtyEvictionQueue(HeldFrames::kSkip, budget);  // a failure stays dirty, queued again later
        const std::size_t cleaned = drained.ok() ? drained.value() : 0;
        if (walk.Done(batch, batch.reclaimed != 0 || cleaned != 0 || batch.progressed, slots)) {
            break;
        }
    }
    return reclaimed_total;
}

StatusOr<bool> DevicePageStore::WritebackSlice(std::size_t max_pages) {
    std::size_t left = max_pages;
    const std::uint64_t before = dirty_drained_.Load();
    (void)MaintainFreeReserve(&left);
    if (auto drained = DrainDirtyEvictionQueue(HeldFrames::kSkip, &left); !drained.ok()) {
        return drained.status();
    }
    return left == 0 && dirty_drained_.Load() != before;
}

Status DevicePageStore::Flush() {
    // **Collect under the hold, write outside it** (AM-S2 step 3f): the
    // writeback is device I/O, which this latch may never span. A page that
    // turns dirty after its chunk's hold (DO's E2) is the next flush's.
    // `DirtyPageIds` is that collection (H6 is H2's walk); `WriteBack` sorts
    // its own copy.
    auto written = WriteBack(DirtyPageIds());
    if (!written.ok()) return written.status();

    if (auto flushed = FlushMaps(); !flushed.ok()) return flushed.status();
    if (written.value() > 0 && log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("pagestore",
                    "flushed " + std::to_string(written.value()) + " dirty page(s)");
    }
    return Status::OK();
}

Status DevicePageStore::Sync() {
    // Inside a checkpoint run this is the anchor publish's (BI-S1): its whole
    // writeback is one phase, so the gate and write timers in it record
    // nothing of their own.
    {
        const PhaseTimer timed(CheckpointPhase::kPublishWriteback);
        if (Status s = Flush(); !s.ok()) return s;
    }
    Status s;
    {
        const PhaseTimer timed(CheckpointPhase::kPublishSync);
        s = data_sync_.SyncNow();
    }
    if (log_ != nullptr) {
        if (!s.ok() && log_->enabled(LogLevel::kError)) {
            log_->Error("pagestore", "device sync failed: " + s.message());
        } else if (s.ok() && log_->enabled(LogLevel::kDebug)) {
            log_->Debug("pagestore", "device synced, " + std::to_string(resident_pages()) +
                                         " page(s) resident");
        }
    }
    return s;
}

// How long the dirty-table walk waits between chunks for a waiter to take
// the structure latch (DO's E2): several wake-ups' time on this host. A
// bound, not the usual cost - the wait ends when one waiter is in.
constexpr std::chrono::microseconds kChunkHandover{20};

template <typename Emit>
bool DevicePageStore::EmitDirtyChunk(std::size_t base, bool* last, bool for_publish,
                                     Emit&& emit) const {
    const WalkHold structure(structure_latch());
    if (base >= slot_count_) return false;
    const std::size_t end = std::min(base + kFrameChunk, slot_count_);
    *last = end == slot_count_;  // a slot added after this is §5a's case 4
    const FrameChunk& chunk = chunks_[base / kFrameChunk];
    for (std::size_t slot = base; slot < end; ++slot) {
        const PageId owner = chunk.owners[slot - base];
        if (owner == kInvalidPageId) continue;  // free, or reserved and unpublished
        // A slot's owner and its frame's slot are written in one
        // hold (`InsertFrame`) and cleared in one (`ReleaseFrameLocked`).
        const auto found = frames_.find(owner);
        assert(found != frames_.end() && found->second.slot == slot &&
               "a slot names a page whose frame is not in it");
        if (found->second.dirty) emit(owner, WalkedRecLsn(found->second, for_publish));
    }
    return true;
}

void DevicePageStore::AfterDirtyChunk(std::size_t chunk, bool last) const {
    if (after_dirty_table_chunk_for_test_) after_dirty_table_chunk_for_test_(chunk);
    if (last) return;
    // **The latch handed to one waiter** before the next chunk: a fetch
    // woken by the release above would otherwise lose the re-take to
    // this loop and wait out the whole walk (measured: 13 ms at 1 Mi
    // frames, with no hold over 224 us). One waiter, not all - a steady
    // stream of fetches is never empty - and bounded; a spin holds
    // nothing and is no suspension (§5a).
    FrameTableLatch* const latch = structure_latch();
    if (latch != nullptr && latch->has_waiters()) {
        const std::uint32_t seen = latch->handed();
        const auto until = std::chrono::steady_clock::now() + kChunkHandover;
        while (latch->handed() == seen && std::chrono::steady_clock::now() < until) {
            std::this_thread::yield();
        }
    }
}

template <typename Emit>
void DevicePageStore::ForEachDirtyFrame(Emit&& emit) const {
    if (structure_latch() == nullptr) {
        // **Unarmed: one walk of the table**, as before E2 (DO-R2): one
        // thread reaches this store, so nothing runs beside it to wait.
        for (const auto& [page_id, frame] : frames_) {
            if (frame.dirty) emit(page_id, frame.rec_lsn);
        }
        return;
    }
    // **Armed: the slot array a chunk a hold** (DO's E2, the order's §5a,
    // marked by the operator): each chunk's frames are read under a hold of
    // their own and the latch is released between chunks, nothing held
    // across the gap. The table is therefore not one instant's but each
    // frame's as of its chunk's hold - the ARIES fuzzy table - which §5a
    // proves is a correct input to `RedoStartFrom`, on two premises: no
    // core yields between an append and its stamp, and the walk has no
    // suspension point (this is no coroutine, so none can enter it). A page
    // that moved from a walked slot to one not yet walked can be met twice,
    // which the callers merge; one that moved the other way was clean when
    // it left, and anything stamped on it since is §5a's case 4. The
    // checkpoint run's walks are this one taken in slices with a yield
    // between (`WalkDirtySlice`), for which DZ-S0 re-read §5a.
    for (std::size_t base = 0;; base += kFrameChunk) {
        bool last = false;
        if (!EmitDirtyChunk(base, &last, /*for_publish=*/false, emit)) return;
        AfterDirtyChunk(base / kFrameChunk, last);
        if (last) return;
    }
}

bool DevicePageStore::WalkDirtySlice(std::size_t* next_slot, std::size_t chunks,
                                     std::vector<wal::CheckpointDirtyPage>* out,
                                     bool for_publish) const {
    const auto emit = [out](PageId page_id, wal::Lsn rec_lsn) {
        out->push_back(wal::CheckpointDirtyPage{page_id, rec_lsn});
    };
    for (std::size_t n = 0; n < chunks; ++n) {
        const std::size_t base = *next_slot;
        bool last = false;
        if (!EmitDirtyChunk(base, &last, for_publish, emit)) return true;
        *next_slot = base + kFrameChunk;
        // No handover after a slice's last chunk: the task yields next,
        // holding nothing.
        AfterDirtyChunk(base / kFrameChunk, last || n + 1 == chunks);
        if (last) return true;
    }
    return false;
}

void DevicePageStore::MergeDirtyTable(std::vector<std::pair<PageId, wal::Lsn>>& table) {
    std::sort(table.begin(), table.end());
    // One entry a page, its **lowest non-zero** recLSN: a recLSN of 0 is
    // "nothing to replay" (`RedoStartFrom` skips it), so a zero met beside
    // a real one must not hide it. Sorted by (page, recLSN), a page's run
    // begins with its zeros and then its lowest real recLSN.
    std::size_t out = 0;
    for (const auto& [page_id, rec_lsn] : table) {
        if (out != 0 && table[out - 1].first == page_id) {
            if (table[out - 1].second == wal::kNoLsn) table[out - 1].second = rec_lsn;
        } else {
            table[out++] = {page_id, rec_lsn};
        }
    }
    table.resize(out);
}

std::vector<PageId> DevicePageStore::DirtyPageIds() const {
    // **Only the collection under the latch** (DO's E1): the reserve before
    // it and the sort after it touch no frame. The configured capacity
    // never moves after `Open` and bounds the table, so it sizes the
    // vector with no latch. Collected a chunk a hold (`ForEachDirtyFrame`,
    // E2); a page met twice is listed once.
    std::vector<PageId> dirty;
    dirty.reserve(configured_capacity_);
    ForEachDirtyFrame([&](PageId page_id, wal::Lsn) { dirty.push_back(page_id); });
    std::sort(dirty.begin(), dirty.end());
    dirty.erase(std::unique(dirty.begin(), dirty.end()), dirty.end());
    return dirty;
}

std::vector<std::pair<PageId, wal::Lsn>> DevicePageStore::DirtyPagesWithRecLsn() const {
    // As `DirtyPageIds`, a page met twice merged to its lowest real recLSN
    // (`MergeDirtyTable`), which can only lower the redo start (DO-R1).
    std::vector<std::pair<PageId, wal::Lsn>> dirty;
    dirty.reserve(configured_capacity_);
    ForEachDirtyFrame(
        [&](PageId page_id, wal::Lsn rec_lsn) { dirty.emplace_back(page_id, rec_lsn); });
    MergeDirtyTable(dirty);
    return dirty;
}

std::vector<DevicePageStore::MapImage> DevicePageStore::MapImages() const {
    std::vector<MapImage> out;
    AssertNotUnderMapHold("MapImages");
    LatchGuard map(map_latch());
    for (const auto& [region, pages] : map_regions_) {
        const PageId base = FreeMapRegionBase(region);
        out.push_back({FreeMapPageIdFor(base), pages.free_map});
        // As a flush's copy: a headerless claim not yet marked is not
        // allocated to anything reading these maps.
        MaskHeaderlessClaimsLocked(region, std::span<std::byte, kPageSize>(out.back().bytes));
        StampPageChecksum(std::span<std::byte, kPageSize>(out.back().bytes));
        if (pages.headerless_map != nullptr) {
            out.push_back({HeaderlessMapPageIdFor(base), *pages.headerless_map});
            StampPageChecksum(std::span<std::byte, kPageSize>(out.back().bytes));
        }
    }
    return out;
}

Status DevicePageStore::FlushPages(std::span<const PageId> page_ids) {
    // The checkpointer's route through the one writeback primitive - §4's
    // "consumer of the machinery, not a parallel implementation".
    auto written = WriteBack(page_ids);
    if (!written.ok()) return written.status();

    // **No maps, since BI-S2** (BI-Q12). A step is one slice of a snapshot,
    // and the maps it would write carry the bit of every page allocated so
    // far - snapshot pages a later step has not reached among them. A crash
    // after such a step left a page the map calls allocated whose bytes
    // never landed; a logged page's redo re-creates it, but an unlogged one
    // (a Waystone page) stayed allocated and unreadable for good.
    // The maps go out with the publish's whole-store `Flush`, after every
    // dirty page, which is the order a map needs; a step's page reaching the
    // device ahead of its bit is the state an eviction writeback leaves
    // every time, and recovery's floor and redo already answer it.
    //
    // **Why a zero count may skip the sync.** Under sharing this call can
    // write nothing because another core's writeback already copied the
    // pages and is between its copy and its own sync. That is covered: a
    // checkpoint's durability point is the anchor publish, which syncs the
    // data file after every step and before it writes the anchor's page -
    // `SuperBlockCheckpointAnchor::Publish`'s store sync for a synchronous
    // run, and the run task's parked sync of its collection for a cadence
    // one (BI-Q5 (a)) - the same cover the contract above already relies on
    // for pages "something else may have flushed since the snapshot".
    if (written.value() == 0) return Status::OK();
    Status s;
    {
        const PhaseTimer timed(CheckpointPhase::kDataSync);  // BI-S1
        s = data_sync_.SyncNow();
    }
    if (log_ != nullptr) {
        if (!s.ok() && log_->enabled(LogLevel::kError)) {
            log_->Error("pagestore", "checkpoint sync failed: " + s.message());
        } else if (s.ok() && log_->enabled(LogLevel::kDebug)) {
            log_->Debug("pagestore", "checkpoint wrote " + std::to_string(written.value()) +
                                         " named page(s) and synced");
        }
    }
    return s;
}

// ---- Frame reclamation (eviction.md; EV01-EV02 at 1769487) -----------------

// The virtual seam, which is `FetchAndPin` with the ring's fault answer
// thrown away: nothing reachable through `PageStore` has a use for it, and
// widening the base's signature to carry a parameter one nested class reads
// would put it in every store that never faults anything.
StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::FetchPinned(PageId page_id, PinMode mode,
                                                                      bool for_read,
                                                                      FetchHeat heat,
                                                                      void** frame) {
    // Armed, the debt is taken in the exclusive grant's own hold (DO's E4a,
    // `AcquirePageLatch`); unarmed there is no hold, and `LogOwedImage`
    // looks it up.
    // A write fetch is an exclusive one (`Get`); an armed fetch's debt is
    // taken only by an exclusive grant.
    assert((for_read || mode == PinMode::kExclusive) && "a write fetch that is not exclusive");
    bool owed = false;
    Frame* pinned = nullptr;
    auto bytes = FetchAndPin(page_id, mode, for_read, heat, /*faulted=*/nullptr,
                             for_read ? nullptr : &owed, &pinned);
    if (!bytes.ok()) return bytes;
    if (for_read) {
        *frame = pinned;
        return bytes;
    }
    // **The write fetch pays the image its frame owes** (DB-R1, the
    // header's "The write fetch's image"), holding the page exclusive and
    // pinned, before its caller has changed a byte. A refusal gives both
    // back and is the fetch's.
    const Status s = latch_armed_
                         ? (owed ? LogTakenImage(page_id, bytes.value()) : Status::OK())
                         : LogOwedImage(page_id, bytes.value());
    if (!s.ok()) {
        UnpinFrame(page_id);
        return s;
    }
    *frame = pinned;
    return bytes;
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::FetchPinnedForReformat(PageId page_id,
                                                                                 void** frame) {
    // No `owed` passed, so the grant leaves the debt on the frame for
    // `StampReformat` to clear.
    Frame* pinned = nullptr;
    auto bytes = FetchAndPin(page_id, PinMode::kExclusive, /*for_read=*/false, FetchHeat::kWarm,
                             /*faulted=*/nullptr, /*owed=*/nullptr, &pinned);
    if (bytes.ok()) *frame = pinned;
    return bytes;
}

Status DevicePageStore::LogOwedImage(PageId page_id, std::span<const std::byte, kPageSize> bytes) {
    if (!fetch_images_.load(std::memory_order_acquire)) return Status::OK();
    {
        // The pin keeps the frame resident. The latch orders the bit
        // against a copy on another core, which this exclusive hold already
        // excludes, so the bit read here reflects every copy before it.
        FramesGuard structure(structure_latch());
        auto it = frames_.find(page_id);
        if (it == frames_.end() || !it->second.owes_image) return Status::OK();
        it->second.owes_image = false;
    }
    return LogTakenImage(page_id, bytes);
}

Status DevicePageStore::LogTakenImage(PageId page_id,
                                      std::span<const std::byte, kPageSize> bytes) {
    // A class no record describes owes nothing: its debt is dropped, and
    // the next copy sets it again for nothing.
    if (!ImagedClass(page_id, bytes)) return Status::OK();
    wal::WalDurability* const gate = GateForCaller();
    if (gate == nullptr) return Status::OK();  // a store that logs nothing
    auto logged = gate->LogPageImage(page_id, bytes);
    if (!logged.ok()) {
        // Still owed: the fetch fails, and a later one - after a restart,
        // since a refused append fail-stops the log - pays it.
        FramesGuard structure(structure_latch());
        if (auto it = frames_.find(page_id); it != frames_.end()) it->second.owes_image = true;
        return logged.status().WithContext("logging page " + std::to_string(page_id) +
                                           "'s image at its write fetch");
    }
    const wal::Lsn lsn = logged.value().lsn;
    if (lsn == wal::kNoLsn) return Status::OK();  // a gate that logs no image
    fetch_images_logged_.Add();
    fetch_image_bytes_logged_.Add(logged.value().record_bytes);
    // The stamp is the image's recLSN too (the stamp keeps the minimum): a
    // checkpoint that collects this page either carries a redo start at or
    // below the image or writes the page before its anchor lands, or redo
    // would start past an image it needs. A whole-page stamp: the image
    // rebuilds the page at redo.
    return StampWholePage(page_id, lsn);
}

bool DevicePageStore::ImagedClass(PageId page_id,
                                  std::span<const std::byte, kPageSize> bytes) const {
    // Page 0 is the superblock: no record describes it, and an image of it
    // laid at redo would put an old anchor over the one the mount read.
    if (page_id == 0 || IsHeaderless(page_id)) return false;
    const PageHeaderFields header = ReadPageHeader(bytes);
    if (!IsLoggedPageType(header.page_type)) return false;
    return !IsUnlogged(header.owner_oid) && !IsUnlogged(kUnloggedPageTag | page_id);
}

Status DevicePageStore::AddUnlogged(std::uint64_t word) {
    // Owner 0 is every bootstrap root's, logged chains among them.
    if (word == 0) return Status::InvalidArgument("owner oid 0 cannot be registered unlogged");
    if (IsUnlogged(word)) return Status::OK();
    for (auto& slot : unlogged_) {
        std::uint64_t empty = 0;
        if (slot.compare_exchange_strong(empty, word, std::memory_order_acq_rel)) {
            return Status::OK();
        }
    }
    return Status::ResourceExhausted("DevicePageStore: the unlogged-class table holds " +
                                     std::to_string(kUnloggedSlots) +
                                     " entries and every one is in use");
}

void DevicePageStore::RemoveUnlogged(std::uint64_t word) noexcept {
    for (auto& slot : unlogged_) {
        std::uint64_t present = word;
        if (slot.compare_exchange_strong(present, 0, std::memory_order_acq_rel)) return;
    }
}

bool DevicePageStore::IsUnlogged(std::uint64_t word) const noexcept {
    if (word == 0) return false;
    for (const auto& slot : unlogged_) {
        if (slot.load(std::memory_order_acquire) == word) return true;
    }
    return false;
}

StatusOr<std::span<std::byte, kPageSize>> DevicePageStore::FetchAndPin(PageId page_id, PinMode mode,
                                                                      bool for_read,
                                                                      FetchHeat heat,
                                                                      bool* faulted,
                                                                      bool* owed,
                                                                      Frame** pinned) {
    if (faulted != nullptr) *faulted = false;
    // **AM-S2: the fetch and the pin are one operation** (`page_store.hpp`
    // records the obligation). Between a separate fetch and pin a frame can
    // be evicted and its slot reused - by another page, or by the same page
    // re-faulted into another slot, so the pin lands on a different frame
    // than the bytes - and slot reuse (BE-R1) makes that ordinary.
    FrameTableLatch* latch = structure_latch();
    if (latch == nullptr) {
        // **Unarmed:** one thread reaches this store, so nothing can evict
        // between the two calls (G2's zero overhead). The find is the ring's
        // fault answer, exact here because there is one thread, and computed
        // only when the ring asks (a non-null `faulted`).
        const bool was_resident =
            faulted != nullptr && frames_.find(page_id) != frames_.end();
        auto bytes = Resolve(page_id, /*mark_dirty=*/!for_read, heat);
        if (!bytes.ok()) return bytes.status();
        PinFrame(page_id, mode);
        if (faulted != nullptr) *faulted = !was_resident;
        return bytes.value();
    }

    // **Armed: the pair runs under one hold of the structure latch**, which
    // closes the window. The pin is done inline rather than by `PinFrame`,
    // which takes the (non-recursive) latch itself.
    //
    // **Step 2b: the latch is never held across the device read.** A miss
    // records the page id in `loading_`, drops the latch, does the raw fetch
    // outside it, then re-takes it to publish and pin, so one core's miss
    // never blocks another core's hit. The sweep runs at a fill's
    // reservation (BE-S2), under holds of its own, never with this latch
    // held.
    //
    // The hit path does no I/O and asks no free-map bit: no clear bit has a
    // resident frame (BF-R5: `FreePage` erases the frame in the hold that
    // clears the bit), so a frame found is a page allocated (DO's E4b). The
    // miss path asks `IsAllocated` before it faults.
    AssertOrderBeforeFrames("FetchPinned");
    // The hit's acts, on a frame found resident and not in flight under
    // `held` - the page's stripe, or the whole latch in the loop below.
    //
    // On a hit nothing touches the device: the dirty mark and the usage
    // bump, on the frame just found. **No `IsAllocated`, so no nested
    // free-map hold** (DO's E4b): a resident frame's bit is set - `FreePage`
    // erases the frame in the hold that clears the bit (BF-R5), and no other
    // path clears a bit under a resident frame (DO-S0's census) - for a
    // caller that fetches no id it does not hold: a stale fetch of a claimed
    // id given back unpublished could fault the dead page in, which
    // `ReleaseClaim` then clears under, and a release build would serve it
    // where it used to answer `NotFound` (InsertFrame's create refusal is
    // the defence that class has). Asserted (DO-R6).
    //
    // **One lookup a hit** (DO's E4c): the latch is held continuously from
    // the `find`, so the frame found is the one the pin lands on.
    const auto serve_hit = [&](Frame& frame, auto& held) {
        assert(IsAllocated(page_id) && "a resident frame whose free-map bit is clear");
        HitLocked(frame, /*mark_dirty=*/!for_read, heat);
        return PinFrameAndRelease(page_id, frame, mode, held, owed, pinned);
    };
    {
        // **The hit, under the page's stripe alone** (the header's "In
        // stripes by page id"): the test and the acts of the loop's hit arm
        // below, beside the hits of other stripes' pages.
        // Anything else - absent, or in flight - gives the stripe back and
        // starts over under the whole latch, where a miss belongs; the page
        // may have become resident by then, which the loop's own hit arm
        // serves.
        std::unique_lock<Latch> part(*page_stripe(page_id));
        const auto found = frames_.find(page_id);
        if (found != frames_.end() && loading_.count(page_id) == 0) {
            return serve_hit(found->second, part);
        }
    }
    if (heat == FetchHeat::kResidentOnly) return Status::NotResident("");
    std::unique_lock<FrameTableLatch> hold(*latch);
    for (;;) {
        // The `loading_` half of the test below keeps the two halves of a
        // fault from disagreeing: between `InsertFrame` and the erase below
        // the page is resident *and* in flight, and a hit taken in that
        // window would return bytes whose loader has not yet finished its
        // own accounting.
        const auto found = frames_.find(page_id);
        const bool resident = found != frames_.end();
        const bool in_flight = loading_.count(page_id) != 0;
        if (resident && !in_flight) return serve_hit(found->second, hold);
        if (in_flight) {
            // **A fetch that may be refused does not wait here either**
            // (DE-Q9): the other core's read may be a blocking one, and
            // waiting it out on this thread is the wait the refusal is for.
            // Nothing is held and nothing of this fetch is in `loading_`.
            if (heat == FetchHeat::kScanNoWait || MissRefusalArmed()) {
                would_wait_.Add();
                if (heat != FetchHeat::kScanNoWait) NoteMissRefusal(page_id);
                return Status::NotResident("DevicePageStore: page " + std::to_string(page_id) +
                                           " is being read by another core");
            }
            // Another core is faulting this page. Wait rather than issue a
            // second read, and **re-check from the top** on waking, which is
            // what lets a failed load simply erase and broadcast.
            loading_done_.wait(hold);
            continue;
        }

        loading_.insert(page_id);
        // **A slot already free is taken under this hold**, by the limit
        // `ReserveFrame` tests; a pool at its limit, a slot array still
        // growing and a no-refuse window's share are `ReserveFrame`'s.
        // Nothing here throws: the id is published and unguarded until the
        // scope below.
        std::uint32_t ready = kNoSlot;
        if (!free_slots_.empty() && !(t_fill.store == this && t_fill.window_depth > 0) &&
            SlotsInUseLocked() + window_promised_.load(std::memory_order_relaxed) < capacity_) {
            ready = TakeSlotLocked();
        }
        {
            // Re-takes the latch, erases the id and broadcasts on every way
            // out of this scope - the `return` below, falling off the end,
            // and an exception. Scoped rather than function-lifetime so the
            // pin below happens with the id already published and the latch
            // already back; `LoadingGuard` leaves it held for exactly that.
            LoadingGuard published(hold, loading_, loading_done_, page_id);
            hold.unlock();
            // After `published`, so a slot not used goes back before the
            // latch is taken again.
            ReservedFrame slot(*this, ready);
            if (after_fault_published_for_test_) after_fault_published_for_test_(page_id);
            // A reservation that must sweep (under holds of its own), the
            // device read and the checksum verify, all outside this hold;
            // the publish takes it again, and the erase and the pin below
            // are under that same hold.
            // **`FaultIn`, not `Resolve`**: absent under the latch above, and
            // `loading_` excludes every other loader, so no `find` - which
            // would run unlatched over a table another core may be
            // rehashing. A frame inserted meanwhile meets `InsertFrame`'s
            // lost-race arm.
            if (!IsAllocated(page_id)) return NotAllocated(page_id);
            auto loaded =
                FaultIn(page_id, /*mark_dirty=*/!for_read, heat, std::move(slot), &hold);
            if (!loaded.ok()) return loaded.status();
        }

        // **Pinned here rather than by rounding the loop** (AM-S2 R3): a
        // second pass through the hit path would apply the usage bump twice
        // and leave an armed fault at usage 2 where the unarmed path leaves
        // 1. The frame can still be gone - it is unpinned between
        // `InsertFrame` and the guard re-taking the latch - and that case
        // rounds the loop. **It does not re-apply the dirty mark** (AM-S2-P
        // F-1): a frame evicted and re-faulted clean between the load and
        // this pin would drop a `Get`'s write, and what makes that
        // unreachable is the loading set: every fault publishes its id there
        // first.
        //
        // **This branch *is* the fault**, the ring's answer (AM-R8). One
        // inexactness, in the safe direction: if another core loaded the
        // page meanwhile, this still says faulted, and the ring takes a slot
        // for a frame that core inserted - warm, so `ReleaseScanSlot`
        // abandons rather than drops it (or cold from a `kScan` fault, and
        // dropping it is harmless).
        if (faulted != nullptr) *faulted = true;
        const auto loaded = frames_.find(page_id);
        if (loaded == frames_.end()) continue;  // `hold` is held again: re-test
        return PinFrameAndRelease(page_id, loaded->second, mode, hold, owed, pinned);
    }
}

template <typename Lock>
std::span<std::byte, kPageSize> DevicePageStore::PinFrameAndRelease(
    PageId page_id, Frame& frame, PinMode mode, Lock& hold, bool* owed,
    Frame** pinned) noexcept {
    if (pinned != nullptr) *pinned = &frame;
    // The same accounting `PinFrame` does, **including its two debug
    // checks** (the MG04 ceiling and AM-S1's never-upgrade census).
    CountPin(frame);
    // Taken before the unlock, from the frame the pin now protects.
    // A table node outlives rehashing and a pinned frame is never erased
    // (eviction.md §3), so this reference stays good unlatched; the span
    // points into a slot, which never moves (BE-R1).
    const std::span<std::byte, kPageSize> view(*frame.bytes);
    hold.unlock();
    // Pin first, then wait for the page latch, with the structure latch
    // released - `PinFrame`'s order, for `PinFrame`'s reason.
    AcquirePageLatch(page_id, frame, mode, owed);
    return view;
}

StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> DevicePageStore::CreatePinned(
    CreateKind which, PageId page_id, void** handle_frame) {
    // **The create half of AM-S2's pair.** A freshly created frame is dirty,
    // so a sweep only queues it, and `FreePage` never reaches an id a create
    // just claimed; losing it between the create and the pin takes a
    // concurrent writeback first - narrow, and still closed here.
    FrameTableLatch* latch = structure_latch();
    if (latch == nullptr) {
        // Unarmed: one thread, nothing can evict between the two calls.
        return PageStore::CreatePinned(which, page_id, handle_frame);
    }

    // The raw create runs **outside** the latch. It grows the file, reads the
    // device to prove a page was never written, and takes the free map -
    // exactly the work step 2b moved off this latch on the fetch side.
    StatusOr<std::pair<PageId, std::span<std::byte, kPageSize>>> made =
        Status::InvalidArgument("unreachable");
    if (which == CreateKind::kAt || which == CreateKind::kClaimed ||
        which == CreateKind::kOverTorn) {
        auto bytes = CreateNamedUnpinned(which, page_id);
        if (!bytes.ok()) return bytes.status();
        made = std::pair<PageId, std::span<std::byte, kPageSize>>(page_id, bytes.value());
    } else {
        made = which == CreateKind::kNew ? CreateNewUnpinned() : CreateNewHeaderlessUnpinned();
        if (!made.ok()) return made.status();
    }
    const PageId id = made.value().first;

    Frame* frame = nullptr;
    {
        FramesGuard structure(latch);
        auto found = frames_.find(id);
        // **Does the resident frame for this id own the bytes we are about
        // to hand out?** The address compare decides only that, which is
        // all the pair needs: it excludes pinning this id's frame in one
        // slot while the span points into another (an evict-and-re-fault
        // into the same slot passes, and is equally safe).
        if (found != frames_.end() &&
            static_cast<const void*>(found->second.bytes->data()) ==
                static_cast<const void*>(made.value().second.data())) {
            frame = &found->second;
            // `CountPin`, so the gauge, the high-water mark and MG04's
            // ceiling have one definition.
            CountPin(*frame);
        }
    }

    if (frame != nullptr) {
        // Pin first, page latch after, with the structure latch released -
        // `PinFrame`'s order - and through `AcquirePageLatch`, which carries
        // AM-S1's never-upgrade census.
        //
        // A writeback can copy the just-created frame between the raw create
        // and this latch and set its debt. The creator writes it first and a
        // nested write fetch of its own held page would log the image
        // mid-mutation, behind changes it holds; the bytes the copy took are
        // the creation's, which its PAGE_INIT heals, so the debt is dropped -
        // in the grant's own hold (DO's E4a), its taken answer unread.
        bool dropped = false;
        AcquirePageLatch(id, *frame, PinMode::kExclusive, &dropped, /*drop_always=*/true);
        *handle_frame = frame;
        return made;
    }

    // Evicted under us - which means it was written back first, a created
    // frame being dirty. The bytes are on the device, so faulting it back is
    // both correct and the only thing left; the id is already allocated, so
    // this cannot re-enter the create path.
    auto refetched = FetchPinned(id, PinMode::kExclusive, /*for_read=*/false,
                                 FetchHeat::kWarm, handle_frame);
    if (!refetched.ok()) return refetched.status();
    return std::pair<PageId, std::span<std::byte, kPageSize>>(id, refetched.value());
}

void DevicePageStore::PinFrame(PageId page_id, PinMode mode) noexcept {
    // Called by the base pinned accessors right after the raw fetch made
    // the frame resident (the unarmed path; armed, `FetchPinned` pins
    // inline). A miss is left as a no-op pin rather than an abort: the
    // failure it produces (a frame evictable while a handle lives) is the
    // one the poisoner (MG05) detects deterministically.
    //
    // **AM-S2: the pin is taken first, under the structure latch, and the
    // page latch is waited for afterwards**, so neither latch is held across
    // the other. A frame with `pins > 0` is never an eviction victim
    // (eviction.md §3), and every eraser (`ReleaseScanSlot`, `FreePage`,
    // `EvictColdFrames`) reads `pins` under this latch, so the pin keeps
    // the frame alive while this core waits for the page latch.
    Frame* frame = nullptr;
    {
        FramesGuard structure(structure_latch());
        auto found = frames_.find(page_id);
        if (found == frames_.end()) return;
        frame = &found->second;
        // A table node outlives rehashing and the pin keeps it from being
        // erased, so this pointer stays good after the guard drops - the
        // property that lets the page-latch wait happen outside the latch.
        CountPin(*frame);
    }
    AcquirePageLatch(page_id, *frame, mode);
}

void DevicePageStore::AllowPins(std::size_t pins) noexcept {
    FramesGuard structure(structure_latch());
    pin_allowance_ += pins;
}

void DevicePageStore::RevokePins(std::size_t pins) noexcept {
    FramesGuard structure(structure_latch());
    assert(pin_allowance_ >= pins && "a pin allowance revoked twice");
    pin_allowance_ -= pins;
}

// The pin accounting, with the structure latch already held by the caller.
// Shared by `PinFrame` and by `FetchPinned`'s armed hit path, which is the
// same act reached two ways: one call each keeps the gauge, the high-water
// mark and the ceiling from having two definitions that can drift.
void DevicePageStore::CountPin(Frame& frame) noexcept {
    ++frame.pins;
    ++t_pins_here;
#ifndef NDEBUG
    // **Debug only**: one word every fetch and release on every core would
    // write, read by the ceiling below and by nothing in a release build.
    // Atomics: the caller may hold one stripe only, beside other stripes'
    // pins. The mark is a maximum kept by compare-and-swap, written only
    // when it moves.
    const std::size_t live = live_pins_.fetch_add(1, std::memory_order_relaxed) + 1;
    for (std::size_t high = pin_high_water_.load(std::memory_order_relaxed);
         live > high &&
         !pin_high_water_.compare_exchange_weak(high, live, std::memory_order_relaxed);) {
    }
    // MG04's ceiling, asserted rather than logged: a workload that holds
    // more pins than the audit derived is either a new Shape-B site
    // missing its bound or a leak, and both should fail the test that
    // reaches them.
    if (live > pin_ceiling_ + pin_allowance_) {
        std::fprintf(stderr,
                     "DevicePageStore: %zu live pins exceeds the ceiling %zu "
                     "(kPinCeiling %zu x the concurrent pinners SetLatchArmed was told "
                     "about, plus %zu allowed; docs/spec/page.md §3)\n",
                     live, pin_ceiling_ + pin_allowance_, kPinCeiling, pin_allowance_);
        // Raw frames, for `addr2line -e <binary>`, as the upgrade check
        // below prints them: the ceiling's value is naming the site.
        void* frames_out[48];
        const int depth = backtrace(frames_out, 48);
        backtrace_symbols_fd(frames_out, depth, 2);
        std::abort();
    }
#endif
}

#ifndef NDEBUG
namespace {
// **The pages this thread holds shared**, and nothing else reads it: it is
// the never-upgrade detector's whole state (AM-S2 step 3b). A function
// rather than a bare variable so the thread-local is initialised on first
// use in every translation unit that could reach it, and a multiset because
// two handles on one page are two shared holds.
std::unordered_multiset<PageId>& SharedHoldsHere() {
    static thread_local std::unordered_multiset<PageId> held;
    return held;
}
}  // namespace
#endif

// The page-latch half of taking a pin, with **no** latch held: the pin is
// already counted, and a frame with pins > 0 is never an eviction victim
// (eviction.md §3), so it is this frame that is waited for.
void DevicePageStore::AcquirePageLatch(PageId page_id, Frame& frame, PinMode mode, bool* owed,
                                       bool drop_always) noexcept {
    if (mode == PinMode::kUnlatched) return;  // a pin and no latch (`UnlatchedPin`)
#ifdef NDEBUG
    // Read only by the never-upgrade detector below, which is debug-only.
    // Named rather than dropped from the signature: a release-only unused
    // parameter is the shape a reader mistakes for a forgotten argument.
    (void)page_id;
#endif
    if (latch_armed_) {
        // The page latch (AM-S1, the header's "The page latch" section).
        // Taken where the pin is taken, in the accessor's mode, and never
        // upgraded: a task that holds this frame shared and now asks for it
        // exclusive would wait for its own share forever. That is a protocol
        // defect in the caller, aborted in debug naming the page; a release
        // build hangs in the spin below, as a recursive std::mutex
        // acquisition does (base/latch.hpp).
#ifndef NDEBUG
        // **The test is the thread's own record** (AM-S2 step 3b): with one
        // table for every core, `pins > 1` cannot tell "this thread holds
        // two" from "two cores hold one each". A thread-local multiset of
        // the pages this thread holds shared is exact on the premise
        // `CurrentCore()` rests on - one reactor per thread, no handle
        // crossing threads. Debug only; the release build's failure is the
        // hang.
        if (mode == PinMode::kExclusive && SharedHoldsHere().count(page_id) != 0) {
            std::fprintf(stderr,
                         "DevicePageStore: page %u is held shared by this thread (%zu hold(s)) "
                         "and was asked for exclusive - a page latch is never upgraded "
                         "(docs/spec/page.md section 6)\n",
                         page_id, SharedHoldsHere().count(page_id));
            // The census's whole value is naming the site: raw frames, for
            // `addr2line -e <binary>` - the executable is not linked
            // -rdynamic, so symbol names are not available here.
            void* frames_out[48];
            const int depth = backtrace(frames_out, 48);
            backtrace_symbols_fd(frames_out, depth, 2);
            std::abort();
        }
#endif
        // **`CurrentCore()`** (AM-S2 step 3, `base/current_core.hpp`): the
        // word records the core that *asked*, since one store serves every
        // core. Production acquires on a reactor thread (declared in
        // `Scheduler::RunOnce`) or in the mount pass; a fixture driving
        // several cores from one thread is sound because acquire and release
        // read the same value, and `PageLatch::Release`'s owner check
        // enforces it.
        if (const std::uint64_t turns =
                PageLatch::Acquire(frame.latch, LatchModeFor(mode), CurrentCore());
            turns > 0) {
            Contention::Add(Tally::kPageLatchWaits);
            Contention::Add(Tally::kPageLatchSpinTurns, turns);
        }
#ifndef NDEBUG
        // Recorded **after** the acquire, so the set never claims a hold
        // this thread is still waiting for.
        if (mode == PinMode::kShared) SharedHoldsHere().insert(page_id);
#endif
        // **An exclusive hold marks the frame again once it has the latch**
        // (AT-S8 step 1b). The fetch marks it before the page latch
        // is taken, so another core's writeback can copy in the gap - the
        // old bytes, under the generation the fetch already moved - and clean
        // the frame this holder is about to write. A logged write re-marks
        // through its stamp; an unlogged one (page 0's anchor and
        // transaction-id ceiling) would leave its bytes in a clean frame no
        // flush writes. After the acquire, no foreign copy can fall between
        // this mark and the write. Every exclusive hold is a write fetch
        // (`Get`, the creates), so this adds no dirtiness of its own; its
        // cost is one structure-latch hold per exclusive fetch, armed only.
        //
        // **The same hold takes the frame's image debt** for a caller that
        // passes `owed` (DO's E4a, H39): the exclusive hold excludes every
        // copy from here, so the bit read now reflects every copy before
        // it, as `LogOwedImage`'s hold does unarmed. Taken only while images are
        // on, or the bit is left for a later write fetch, as before; a
        // create drops it whatever the switch says (`drop_always`).
        //
        // **Under the page's stripe** (the header's "In stripes by page
        // id"): this frame's mark and debt, ordered against a writeback's
        // copy and clean of it, which hold every stripe.
        if (mode == PinMode::kExclusive) {
            LatchGuard stripe(page_stripe(page_id));
            frame.MarkDirty(++dirty_gens_);
            if (owed != nullptr && frame.owes_image &&
                (drop_always || fetch_images_.load(std::memory_order_acquire))) {
                frame.owes_image = false;
                *owed = true;
            }
        }
    }
}

void DevicePageStore::UnpinFrame(PageId page_id) noexcept {
    // **The mirror of `PinFrame`'s order: the page latch is released first,
    // then the pin drops under the structure latch.** Dropping the pin first
    // would let a sweep evict the frame out from under the latch release
    // that follows it, which is the one interleaving this pair has to
    // exclude - and it is excluded by ordering rather than by holding both.
    Frame* frame = nullptr;
    {
        LatchGuard stripe(page_stripe(page_id));  // a lookup and one frame's read
        auto found = frames_.find(page_id);
        if (found == frames_.end()) return;
        // Saturating rather than wrapping. An unpin with no pin is a defect
        // in the handle, not in the caller, and the two failure modes are
        // not symmetric: a floor leaves a frame resident forever (a leak,
        // visible in pinned_frames()), where an underflow makes it evictable
        // while somebody still holds it.
        if (found->second.pins == 0) return;
        frame = &found->second;
    }
    if (latch_armed_) {
        UnpinFrameAt(page_id, frame);
        return;
    }
    // Unarmed: no page latch, and the null latch below costs a null test.
    LatchGuard stripe(page_stripe(page_id));
    UncountPin(*frame);
}

void DevicePageStore::UnpinFrameAt(PageId page_id, void* handle_frame) noexcept {
    // **The one release order** - `UnpinFrame`'s armed tail, and a handle's
    // release on the frame its fetch pinned, handed back armed only (DO's
    // E4d). The pin this handle holds keeps the frame in the table at this
    // address (no eraser takes a pinned frame, `ReleaseFrameLocked`; a node
    // outlives a rehash), so it needs no lookup and no first hold.
    Frame& frame = *static_cast<Frame*>(handle_frame);
    assert(latch_armed_ && "a frame handed to a handle by an unarmed store");
#ifndef NDEBUG
    // Erase one instance if this thread had a share on this page, and
    // before the release rather than after: the word is the authority and
    // this set only mirrors it. An exclusive hold was never recorded, so the
    // find misses and nothing is erased - and a thread holding one page both
    // shared and exclusively is the state the detector aborts on.
    if (auto held = SharedHoldsHere().find(page_id); held != SharedHoldsHere().end()) {
        SharedHoldsHere().erase(held);
    }
#endif
    // The latch leaves with the pin: one handle, one hold of each, by the
    // identity that took it (release under `X` checks the owner field).
    PageLatch::Release(frame.latch, CurrentCore());
    // **The two decrements stay coupled**: the gauge must move with the pin
    // or `kPinCeiling` stops meaning anything. Under the page's stripe: this
    // frame's count, and the gauge is atomic.
    LatchGuard stripe(page_stripe(page_id));
#ifndef NDEBUG
    const auto found = frames_.find(page_id);
    assert(found != frames_.end() && &found->second == &frame && frame.pins != 0 &&
           "a handle's frame is not the pinned frame of its page");
#endif
    UncountPin(frame);
}

bool DevicePageStore::DropSharedLatch(PageId page_id, void* handle_frame) noexcept {
#ifdef NDEBUG
    (void)page_id;
#endif
    if (handle_frame == nullptr) return false;  // unarmed (`UnpinFrameAt`)
#ifndef NDEBUG
    // The never-upgrade detector's record goes with the share, as an unpin's.
    if (auto held = SharedHoldsHere().find(page_id); held != SharedHoldsHere().end()) {
        SharedHoldsHere().erase(held);
    }
#endif
    PageLatch::Release(static_cast<Frame*>(handle_frame)->latch, CurrentCore());
    return true;
}

void DevicePageStore::RetakeSharedLatch(PageId page_id, void* handle_frame) noexcept {
    AcquirePageLatch(page_id, *static_cast<Frame*>(handle_frame), PinMode::kShared);
}

void DevicePageStore::UnpinUnlatchedFrame(PageId page_id) noexcept {
    // `UnpinFrame` without the page latch, which a `kUnlatched` pin never took.
    LatchGuard stripe(page_stripe(page_id));
    if (auto found = frames_.find(page_id); found != frames_.end()) UncountPin(found->second);
}

void DevicePageStore::UncountPin(Frame& frame) noexcept {
    if (frame.pins != 0) {
        --frame.pins;
        // A pin uncounted on a thread that never counted it would let the
        // suspend audit and `RequireNoPinsHeld` pass a thread that holds one.
        assert(t_pins_here != 0 && "a pin released on a thread that did not take it");
        if (t_pins_here != 0) --t_pins_here;
#ifndef NDEBUG
        // Never below zero: every counted pin raised it first, and
        // `frame.pins != 0` above is that pin.
        live_pins_.fetch_sub(1, std::memory_order_relaxed);
#endif
    }
}

bool DevicePageStore::TryAcquirePageLatchShared(PageId page_id, Frame& frame) noexcept {
#ifdef NDEBUG
    (void)page_id;
#endif
    if (!latch_armed_) return true;
    if (PageLatch::TryAcquire(frame.latch, PageLatchMode::kShared, CurrentCore()) ==
        PageLatchOutcome::kBusy) {
        return false;
    }
#ifndef NDEBUG
    SharedHoldsHere().insert(page_id);
#endif
    return true;
}

void DevicePageStore::MarkFrameDirty(PageId page_id) noexcept {
    // The same table walk and the same hold as `StampPageLsn` (AM-S2 step
    // 3e): a dirty mark lost to a rehash is a page that never reaches the
    // device. The page's stripe: a lookup and this frame's mark.
    LatchGuard stripe(page_stripe(page_id));
    auto it = frames_.find(page_id);
    if (it != frames_.end()) it->second.MarkDirty(++dirty_gens_);
}

Status DevicePageStore::LatchFrameForTest(PageId page_id, PinMode mode, std::uint32_t core) {
    auto it = frames_.find(page_id);
    if (it == frames_.end()) {
        return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                " is not resident");
    }
    if (PageLatch::TryAcquire(it->second.latch, LatchModeFor(mode), core) !=
        PageLatchOutcome::kAcquired) {
        return Status::InvalidArgument("DevicePageStore: page " + std::to_string(page_id) +
                                       " is latched in a conflicting mode");
    }
    return Status::OK();
}

Status DevicePageStore::UnlatchFrameForTest(PageId page_id, std::uint32_t core) {
    auto it = frames_.find(page_id);
    if (it == frames_.end()) {
        return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                " is not resident");
    }
    PageLatch::Release(it->second.latch, core);
    return Status::OK();
}

StatusOr<std::uint32_t> DevicePageStore::latch_word_for_test(PageId page_id) const {
    auto it = frames_.find(page_id);
    if (it == frames_.end()) {
        return Status::NotFound("DevicePageStore: page " + std::to_string(page_id) +
                                " is not resident");
    }
    return PageLatch::Load(it->second.latch);
}

bool DevicePageStore::IsPinnedClass(PageId page_id) const noexcept {
    // Half one: the reserved low ids. Needed because the fixed catalog roots
    // are formatted kHeap like any user relation, so the kind cannot tell
    // them apart (workplan-eviction.md EVT01 at 1769487). A page a catalog
    // chain grows onto is above the floor and evictable (EV3).
    if (page_id < first_evictable_page_id_) return true;

    // Half two: the page kind, which is what EV3 actually specifies and what
    // works for a class that has one of its own. A Bound Cabin's pages carry
    // the aggregate an admission check reads, so reclaiming one would take a
    // *constraint* out of memory - the definition of a class that is never a
    // candidate.
    //
    // Only asked of a resident frame: a page that is not in the pool cannot
    // be a sweep candidate anyway, and reading a header off the device to
    // answer would turn a skip test into an I/O.
    // FM8: a bitmap page is never a reclaim candidate either, and its id
    // says so without a frame. Under D4(a) the maps are store-owned and
    // never enter the pool, so this is a guard, not a live case.
    if (IsMapPageId(page_id)) return true;

    auto it = frames_.find(page_id);
    return it != frames_.end() && IsPinnedClassFrame(it->second);
}

bool DevicePageStore::IsPinnedClassFrame(const Frame& frame) const noexcept {
    if (frame.page_id < first_evictable_page_id_ || IsMapPageId(frame.page_id)) return true;
    const PageHeaderFields header =
        ReadPageHeader(std::span<const std::byte, kPageSize>(*frame.bytes));
    const bool typed_pinned =
        header.page_type == static_cast<std::uint8_t>(PageType::kCabinBound) ||
        header.page_type == static_cast<std::uint8_t>(PageType::kFreeMap) ||
        header.page_type == static_cast<std::uint8_t>(PageType::kHeaderlessMap);
    // **A headerless page has no type to read** (page.md §2, the audit's
    // G34): a Waystone directory's interior page keeps its first child's id
    // where a header keeps `page_type`, and a child id whose low byte is
    // one of the three above would make an evictable page (EV3) a pinned
    // one - skipped by the sweep for as long as it is resident. Asked only
    // on a match, so every other frame pays nothing, and free where no
    // directory exists. The frame table's latch is held here and the map's
    // is the inner one (page.md §5's order).
    return typed_pinned && !IsHeaderless(frame.page_id);
}

std::vector<PageId> DevicePageStore::TakeDirtyEvictionQueue(std::size_t max_pages) {
    // Under the latch because the *writer* is now: `SweepLocked`
    // pushes an id here while holding it. Held across the take only - the
    // caller's writeback is device I/O and happens on the returned copy,
    // which is exactly why this hands one back rather than a reference.
    FramesGuard structure(structure_latch());
    const auto cut =
        dirty_eviction_queue_.begin() +
        static_cast<std::ptrdiff_t>(std::min(max_pages, dirty_eviction_queue_.size()));
    std::vector<PageId> out(dirty_eviction_queue_.begin(), cut);
    dirty_eviction_queue_.erase(dirty_eviction_queue_.begin(), cut);
    // Off the queue, so the sweep's next visit may queue one still dirty.
    for (const PageId id : out) {
        if (auto it = frames_.find(id); it != frames_.end()) it->second.queued = false;
    }
    return out;
}

void DevicePageStore::SetResidentLimit(PageId first_evictable_page_id) noexcept {
    // Additive only - see the declaration. A limit that could fall would let
    // a structure be declared un-evictable and then be evicted.
    if (first_evictable_page_id > first_evictable_page_id_) {
        first_evictable_page_id_ = first_evictable_page_id;
    }
}

std::size_t DevicePageStore::pinned_frames() const {
    // Under the hold (BE-S2): a walk of a table another core may be
    // publishing into.
    const WalkHold structure(structure_latch());
    std::size_t pinned = 0;
    for (const auto& [id, frame] : frames_) {
        if (frame.pins != 0) ++pinned;
    }
    return pinned;
}

std::size_t DevicePageStore::live_pins() const noexcept {
    const WalkHold structure(structure_latch());
    std::size_t live = 0;
    for (const auto& [id, frame] : frames_) live += frame.pins;
    return live;
}

std::size_t DevicePageStore::EvictColdFrames(std::size_t budget) {
    // **The third eraser's public door** (the other two are
    // `ReleaseScanSlot` and `FreePage`): it takes the latch the `Locked`
    // body assumes, which is not re-entrant (`base/latch.hpp`).
    //
    // Full laps: enough for the highest usage counter to be walked down to
    // zero and then collected. Nothing bumps a counter while the sweep
    // holds the latch, so one more lap than the cap is exactly sufficient.
    FramesGuard structure(structure_latch());
    return SweepLocked(budget, SlotCountLocked() * (kClockUsageCap + 1)).reclaimed;
}

DevicePageStore::SweepResult DevicePageStore::SweepLocked(std::size_t want,
                                                          std::size_t max_steps) {
    // **The hand walks slots** (BE-R1). A step is one slot - a hash probe for
    // an occupied one, since the frame is in the table's node - and the
    // hand keeps its place between sweeps, so the pass goes round the whole
    // array rather than re-punishing the low slots. Free and reserved slots
    // carry no page and are stepped over, and count as steps: a step bound
    // is a bound on the walk, whatever it finds.
    SweepResult out;
    const std::size_t slots = SlotCountLocked();
    if (want == 0 || slots == 0) return out;
    std::size_t& reclaimed = out.reclaimed;
    for (; out.steps < max_steps && reclaimed < want; ++out.steps) {
        const PageId owner = SlotOwner(clock_hand_);
        clock_hand_ = (clock_hand_ + 1) % slots;
        if (owner == kInvalidPageId) continue;
        // The frame is in the page table's node; the slot names its page.
        const auto found = frames_.find(owner);
        assert(found != frames_.end() && "a slot names a page the table does not hold");
        Frame& frame = found->second;

        // The three refusals, in the order they are cheapest to test. Each
        // is a guarantee something else depends on, not an optimization:
        //   pinned    - a live PageRef points into these bytes (eviction.md §3);
        //   resident  - the class is never a candidate at any pressure (EV3),
        //               which is what AST04's Bound Cabin rests on;
        //   dirty     - the flush it needs is WAL-gated (eviction.md §4), so
        //               dropping it here would lose a write.
        if (frame.pins != 0) continue;
        if (IsPinnedClassFrame(frame)) continue;
        // A hold taken by another core: the shared pool's refusal.
        if (latch_armed_ && PageLatch::IsHeld(frame.latch)) continue;

        // §3.2's branches, in the specified order: a positive usage counter
        // is decremented and the frame survives this rotation.
        if (frame.usage != 0) {
            --frame.usage;
            out.progressed = true;
            continue;
        }

        // Usage zero and dirty: queued for writeback, **not** reclaimed
        // (§3.2's fourth branch, §4's queue). Reclaiming it would lose the
        // write. The bit is the queue's membership test.
        if (frame.dirty) {
            if (!frame.queued) {
                frame.queued = true;
                dirty_eviction_queue_.push_back(frame.page_id);
                dirty_queued_.Add();
            }
            continue;
        }

        ReleaseFrameLocked(frame);
        ++reclaimed;
    }

    if (reclaimed != 0 && log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("pagestore", "clock reclaimed " + std::to_string(reclaimed) +
                                     " frame(s) on core " + std::to_string(CurrentCore()) + ", " +
                                     std::to_string(frames_.size()) + " resident");
    }
    return out;
}

DevicePageStore::PoolCounters DevicePageStore::pool_counters() const {
    PoolCounters out;
    {
        FramesGuard structure(structure_latch());
        out.resident = frames_.size();
        out.slots = SlotCountLocked();
    }
    out.budget = capacity_;
    out.hits = hits_.Load();
    out.misses = misses_.Load();
    out.reclaimed_inline = reclaimed_inline_.Load();
    out.reclaimed_background = reclaimed_background_.Load();
    out.batches_inline = batches_inline_.Load();
    out.batches_background = batches_background_.Load();
    out.batches_partial = batches_partial_.Load();
    out.batch_steps = batch_steps_.Load();
    out.batch_steps_background = batch_steps_background_.Load();
    out.dirty_queued = dirty_queued_.Load();
    out.dirty_drained = dirty_drained_.Load();
    out.refused = refused_.Load();
    out.fetch_images = fetch_images_logged_.Load();
    out.fetch_image_bytes = fetch_image_bytes_logged_.Load();
    out.would_wait = would_wait_.Load();
    out.ahead_asked = ahead_asked_.Load();
    out.hinted = hinted_.Load();
    out.hinted_used = hinted_used_.Load();
    out.hinted_untouched = hinted_untouched_.Load();
    return out;
}

bool DevicePageStore::IsResident(PageId page_id) const noexcept {
    LatchGuard stripe(page_stripe(page_id));  // a lookup, and nothing written
    return frames_.find(page_id) != frames_.end() || loading_.count(page_id) != 0;
}

void DevicePageStore::AskAhead(PageId page_id) noexcept {
    device_.StartRead(page_id);
    ahead_asked_.Add();
}

}  // namespace kds::storage
