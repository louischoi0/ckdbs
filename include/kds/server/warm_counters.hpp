#pragma once

#include <algorithm>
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
    kRate,      // past the instance's keys a second
    kBusy,      // the core's warms already at their bound
    kOff,       // the instance's warms are off (`warm_keys_per_second = 0`)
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

// **The keys a second the instance's warms are held to**
// (`warm_keys_per_second`), one for every core and session. What a warm costs
// the others is its rate - each key is a descent, a page copied in and a page
// gone from the pool - and a bound on reads in flight bounds none: 64 keys
// asked every 2 ms under one alone took 22 % of C01's throughput, and at 2,000
// keys a second C02's New-Order p50 was still 1.5 % worse, whence the ceiling
// (IO-AE-001-S6, bench/v3.7.11/).
//
// Lock protocol: one word, moved by compare-and-swap: the time the keys taken
// so far are paid up to. A full statement may be taken at once.
class WarmRate {
public:
    static constexpr std::uint32_t kMaxKeysPerSecond = 1'000;
    static constexpr std::size_t kBurst = 128;

    // Before any core runs a statement. Zero, the value until then, is off.
    void Set(std::uint32_t keys_per_second) noexcept { keys_per_second_ = keys_per_second; }
    std::uint32_t keys_per_second() const noexcept { return keys_per_second_; }

    // How many of `want` keys may be asked for now.
    std::size_t Take(std::size_t want, std::uint64_t now_ns) noexcept {
        if (keys_per_second_ == 0) return 0;
        const std::uint64_t each = 1'000'000'000 / keys_per_second_;
        std::uint64_t paid = paid_to_ns_.load(std::memory_order_relaxed);
        for (;;) {
            const std::uint64_t from = std::max(paid, now_ns);
            const std::uint64_t owed = (from - now_ns + each - 1) / each;
            const std::size_t taken = std::min<std::size_t>(want, owed < kBurst ? kBurst - owed : 0);
            if (taken == 0 || paid_to_ns_.compare_exchange_weak(paid, from + taken * each,
                                                                std::memory_order_relaxed)) {
                return taken;
            }
        }
    }

private:
    std::uint32_t keys_per_second_ = 0;
    std::atomic<std::uint64_t> paid_to_ns_{0};
};

struct WarmCounters {
    using Count = std::atomic<std::uint64_t>;
    static constexpr std::array<const char*, static_cast<std::size_t>(WarmDrop::kCount)>
        kDropNames{"key_cap", "rate", "busy",  "off",  "no_reader", "device",
                   "relation", "pool", "moved", "room", "deadline",  "failed"};

    WarmRate rate;  // what they are held to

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
