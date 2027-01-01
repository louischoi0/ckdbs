#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

// **What the instance's `WARM` statements did** (IO-AE-001 R11;
// `docs/spec/page.md` §12.3): `sys.meta`'s `warm_*` fields. A warm answers
// before it reads and is never an error, so what became of it is read here
// and nowhere else. What its pages were worth is the pool's to say
// (`PageStore::PoolCounters::hinted`).
//
// Lock protocol: relaxed atomics, one object for the instance, written by
// every core.

namespace kds::server {

// Why a warm let a key go unread.
enum class WarmDrop : std::uint8_t {
    kKeyCap,    // past the keys one statement may name
    kBusy,      // the core's warms already at their bound
    kOff,       // the instance's warms are off (`warm_pages_in_flight = 0`)
    kNoReader,  // no reactor, or no disk queue that completes later
    kDevice,    // a device that cannot refuse a read, only make it
    kRelation,  // the relation held by a DDL, or not in this core's memo
    kPool,      // no frame for the page
    kMoved,     // the tree divided faster than the descent
    kRoom,      // no room in the disk queue within the passes allowed
    kDeadline,  // the reads took longer than a warm waits
    kFailed,    // the descent failed; the statement that needs the key says how
    kCount,
};

struct WarmCounters {
    using Count = std::atomic<std::uint64_t>;
    static constexpr std::array<const char*, static_cast<std::size_t>(WarmDrop::kCount)>
        kDropNames{"key_cap",  "busy", "off",   "no_reader", "device",  "relation",
                   "pool",     "moved", "room", "deadline",  "failed"};

    Count statements{0};    // accepted
    Count keys{0};          // named by them, the capped ones included
    Count keys_no_read{0};  // whose pages asked the disk queue for nothing
    Count keys_read{0};     // brought in through it
    // Parks on `io.page_read`: a warm's part of that event's count.
    Count parks{0};
    std::array<Count, static_cast<std::size_t>(WarmDrop::kCount)> dropped{};

    static void Add(Count& count, std::uint64_t n = 1) noexcept {
        count.fetch_add(n, std::memory_order_relaxed);
    }
    void Drop(WarmDrop why, std::uint64_t n) noexcept {
        Add(dropped[static_cast<std::size_t>(why)], n);
    }
};

}  // namespace kds::server
