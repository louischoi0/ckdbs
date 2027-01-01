#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "kds/base/contention.hpp"
#include "kds/base/cpu_pause.hpp"
#include "kds/base/statistics_scope.hpp"

// The latch AR0's revised G1 admits beside the ring indices
// (`instructions/v3.0.0/ar0-architecture-revision.md` §3), and the shape
// that keeps G2 - `cores = 1` zero overhead - a property of the code
// rather than of a build flag: a structure that *can* be shared carries a
// `Latch*` that is **null** where it is not, and the guard is then two
// predictable branches and no atomic at all (G2's
// accepted cost class).
//
// **Unarmed at `cores = 1`**, each by a constructor argument or the core
// count and each with its call-site census in
// `instructions/v3.0.0/workorder-bp-per-core-residue.md` §7: the lock
// table's partitions (AO-R9), the instance read view's window latch
// (BP-H2), the Cabin store's latches (BP-H3), the assertion registry's, and
// the statement epochs' fences (BP-H1, fences rather than a latch).
//
// **A `std::mutex`, not a spin latch, because of what the sections do**:
// a WAL segment roll still syncs the segment it leaves under the stream
// latch (`wal/file_log_device.cpp`; BA-S12 moved the rest of the I/O
// out). Against a holder blocked in `fsync`, `sched_yield` returns at
// once on an otherwise idle CPU, so pinned reactor threads would spin at
// 100%; a futex sleeps, and uncontended it is the same single atomic
// operation a spin would be (AR0-M2: the spin primitive was deleted at
// `7839a29`).
//
// **A bounded spin before the park, for three kinds only** (TXN-AA-001-S1,
// its C1 and Q1 (a)): `frame_table`, `window` and `lock_partition`, whose
// sections touch no device and are mostly far shorter than the futex's sleep
// and wake, which is then the wait (`txn-aa-001-s0-census.md` §4). The
// exception is the frame table's dirty-table walk, a hold of up to about
// 0.3 ms a chunk (`page.md` §8): a fetch behind it spins the whole bound,
// then parks. Their owner
// sets the bound from `latch_spin_us` (`SetSpinNs`); a contended
// acquisition then retries the try with a pause hint until the bound, and
// falls to `std::mutex::lock` after it. `0`, the default, is the path as it
// was. Every other kind - the WAL's, the free map's flush - is refused a
// bound, for the reason above. The uncontended path is unchanged: the spin
// lives where a failed try already read the clock.
//
// Not a reader/writer lock and not recursive: no ownership check, so a
// second acquisition on one thread hangs. A subsystem that takes this
// documents its acquisition order at the top of its own file
// (`docs/rules/rules.md` §3).
//
// **`HoldsLatch` is the debug half of that sentence** (AM-S3): a hang
// names nothing, so debug builds track which latches this thread holds,
// and a structure that guards its public readers asserts it is not
// already inside one.
//
// Debug only, and the tracking is a thread-local vector of pointers: at
// the depths this engine reaches (two, and only inside the store) a linear
// scan beats anything with an allocation in it.

#ifndef NDEBUG
#include <algorithm>
#include <vector>
#endif

namespace kds {

// **A `std::mutex` that knows which row of `rules.md` §3 it is** (BA-S2).
// `lock` tries first; only a failed try reads the clock and records the wait
// under the latch's kind (`contention.hpp`), so an uncontended acquisition is
// the same single atomic operation it was. BasicLockable and Lockable, so
// `std::unique_lock<Latch>` and `std::condition_variable_any` work over it.
class Latch {
public:
    constexpr Latch() noexcept = default;
    constexpr explicit Latch(LatchKind kind) noexcept : kind_(kind) {}
    Latch(const Latch&) = delete;
    Latch& operator=(const Latch&) = delete;

    void lock() { (void)LockReportingWait(); }
    // `lock`, returning the nanoseconds it waited: 0 when uncontended, and
    // charged to the kind exactly as `lock` charges it (BQ-S1).
    std::uint64_t LockReportingWait() {
        // The form that may wait: never inside a statistics record, which
        // takes a latch by the try form only (`statistics_scope.hpp`). Asked
        // before the try, so the abort does not depend on the latch being
        // held at that instant.
        AssertNoStatisticsRecord("a blocking latch acquisition");
        if (mutex_.try_lock()) {
            NoteHeld();
            return 0;
        }
        const auto start = std::chrono::steady_clock::now();
        // A spinner counts among the waiters and, once in, among the handed,
        // so the dirty-table walk that hands the latch over (`has_waiters`,
        // `handed`) sees it as it sees a parked one.
        waiters_.fetch_add(1, std::memory_order_relaxed);
        const std::uint32_t spin_ns = spin_ns_.load(std::memory_order_relaxed);
        if (spin_ns == 0 || !SpinUntil(start + std::chrono::nanoseconds(spin_ns))) {
            Contention::LatchPark(kind_);
            mutex_.lock();
        }
        waiters_.fetch_sub(1, std::memory_order_relaxed);
        handed_.fetch_add(1, std::memory_order_relaxed);
        const auto acquired = std::chrono::steady_clock::now();
        NoteHeld(acquired);
        const std::uint64_t ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(acquired - start).count());
        Contention::LatchWait(kind_, ns);
        return ns;
    }
    // **Whether a blocking acquisition is waiting now, and how many have
    // taken the latch after waiting** - both counted on the contended path
    // only, so an uncontended `lock` is still one atomic operation. Read by
    // a holder that releases and re-takes the latch in a loop (the
    // dirty-table walk, DO's E2): `std::mutex` is not fair, and a releaser
    // that re-takes at once beats the waiter it just woke, so it waits for
    // `handed()` to move - one waiter in - before it takes the latch again.
    bool has_waiters() const noexcept { return waiters_.load(std::memory_order_relaxed) != 0; }
    std::uint32_t handed() const noexcept { return handed_.load(std::memory_order_relaxed); }

    // **The kinds a spin bound is admitted for** (TXN-AA-001-Q1 (a)); a kind
    // is added with its own reading.
    static constexpr bool SpinAdmitted(LatchKind kind) noexcept {
        return kind == LatchKind::kFrameTable || kind == LatchKind::kWindow ||
               kind == LatchKind::kLockPartition;
    }
    // Sets the spin bound, in nanoseconds; set by the owner before the latch
    // is shared, read relaxed on the contended path. A kind not admitted
    // keeps `0`.
    void SetSpinNs(std::uint32_t ns) noexcept {
        spin_ns_.store(SpinAdmitted(kind_) ? ns : 0, std::memory_order_relaxed);
    }
    std::uint32_t spin_ns() const noexcept { return spin_ns_.load(std::memory_order_relaxed); }

    bool try_lock() noexcept {
        if (!mutex_.try_lock()) return false;
        NoteHeld();
        return true;
    }
    void unlock() noexcept {
#ifdef KDS_LATCH_HOLD_CENSUS
        // Read under the hold, recorded after it: the record's own cost is
        // no other core's wait, and no member is read once the owner may
        // destroy the latch.
        const LatchKind kind = kind_;
        const std::uint64_t held = NsSince(held_since_);
        mutex_.unlock();
        Contention::LatchHold(kind, held);
#else
        mutex_.unlock();
#endif
    }

private:
    // Pause hints between two tries: one try a few hundred cycles, so a
    // spinner does not take the line from the holder on every turn, and the
    // section of tens of nanoseconds is still met within a turn of its end.
    static constexpr int kPausesPerTry = 4;

    // Retries the try until `until`: whether the latch was taken.
    bool SpinUntil(std::chrono::steady_clock::time_point until) noexcept {
        for (;;) {
            for (int i = 0; i < kPausesPerTry; ++i) CpuPause();
            if (mutex_.try_lock()) return true;
            if (std::chrono::steady_clock::now() >= until) return false;
        }
    }
    // **The census build times every hold** (DO-Q1 (a), the bench half):
    // the start is written by the holder alone, under the mutex, and read
    // back by the same holder at its release. Compiled out otherwise.
    void NoteHeld(std::chrono::steady_clock::time_point at = {}) noexcept {
#ifdef KDS_LATCH_HOLD_CENSUS
        held_since_ = at == std::chrono::steady_clock::time_point{}
                          ? std::chrono::steady_clock::now()
                          : at;
#else
        (void)at;
#endif
    }

    std::mutex mutex_;
    std::atomic<std::uint32_t> waiters_{0};
    std::atomic<std::uint32_t> handed_{0};
    std::atomic<std::uint32_t> spin_ns_{0};
    LatchKind kind_ = LatchKind::kOther;
#ifdef KDS_LATCH_HOLD_CENSUS
    std::chrono::steady_clock::time_point held_since_{};
#endif
};

#ifndef NDEBUG
namespace detail {
// The latches this thread holds right now, innermost last. `inline` so the
// header needs no translation unit of its own; one instance per thread
// across every TU that includes this.
inline thread_local std::vector<const void*> held_latches;
}  // namespace detail

// Whether this thread already holds `latch`. Null is never held, so a
// caller may pass an unarmed structure's null latch without testing it.
inline bool HoldsLatch(const void* latch) noexcept {
    if (latch == nullptr) return false;
    return std::find(detail::held_latches.begin(), detail::held_latches.end(), latch) !=
           detail::held_latches.end();
}
#else
inline bool HoldsLatch(const void*) noexcept { return false; }
#endif

// RAII over an optional latch. `nullptr` means "not shared". A template over
// the latch's type so the one guard serves `Latch` and `StripedLatch` (its
// whole form); `LatchGuard`, below, is the `Latch` one.
template <typename L>
class BasicLatchGuard {
public:
    // `waited_ns`, when given, receives what the acquisition waited: 0 for a
    // null latch or an uncontended one (BQ-S1).
    explicit BasicLatchGuard(L* latch, std::uint64_t* waited_ns = nullptr) noexcept
        : latch_(latch) {
        // Asked of the form, not of the latch: an unarmed (null) latch at
        // `cores = 1` is the same call site that waits above one core.
        AssertNoStatisticsRecord("a blocking latch acquisition");
        std::uint64_t waited = 0;
        if (latch_ != nullptr) {
            waited = latch_->LockReportingWait();
#ifndef NDEBUG
            detail::held_latches.push_back(latch_);
#endif
        }
        if (waited_ns != nullptr) *waited_ns = waited;
    }
    // **A try, never a wait** (CZ-S3): holds `latch` only if it was free;
    // `owns()` says which. A null latch is owned, as the blocking form's is.
    // Charges no wait - nothing was waited for.
    BasicLatchGuard(L* latch, std::try_to_lock_t) noexcept
        : latch_(latch != nullptr && !latch->try_lock() ? nullptr : latch), owns_(latch_ == latch) {
#ifndef NDEBUG
        if (latch_ != nullptr) detail::held_latches.push_back(latch_);
#endif
    }
    bool owns() const noexcept { return owns_; }
    ~BasicLatchGuard() {
        if (latch_ != nullptr) {
#ifndef NDEBUG
            // Popped before the unlock, so a thread that is about to release
            // is never recorded as still holding. Erasing the *last* match
            // rather than the first keeps nesting honest if one latch were
            // ever taken twice by different guards on one thread - which is
            // a hang, and this is not the place that would report it.
            auto it = std::find(detail::held_latches.rbegin(), detail::held_latches.rend(), latch_);
            if (it != detail::held_latches.rend()) {
                detail::held_latches.erase(std::next(it).base());
            }
#endif
            latch_->unlock();
        }
    }
    BasicLatchGuard(const BasicLatchGuard&) = delete;
    BasicLatchGuard& operator=(const BasicLatchGuard&) = delete;

private:
    L* latch_;
    bool owns_ = true;
};

// **A latch in stripes** (goal run G1796882317000): `kCount` `Latch`es of one
// kind, each on a cache line of its own, that stand for one latch over a
// structure whose entries are keyed by a 32-bit id.
//
//   - **The whole form** - `lock`, `unlock`, `try_lock`, a
//     `BasicLatchGuard<StripedLatch>`, a `std::unique_lock` - takes every
//     stripe, in index order, and is exclusive against every other holder:
//     exactly what the one `Latch` it replaces gave.
//   - **The stripe form** - `StripeOf(key)`, a plain `Latch` taken through
//     `LatchGuard` - is exclusive against the whole form and against every
//     holder of the same stripe, and runs beside the holders of the other
//     stripes. Its holder may therefore **read** what only the whole form
//     writes, and may **write** only what belongs to its key (two keys of one
//     stripe exclude each other, so "its key's" is enough) or what is atomic.
//
// **Order**: a stripe is never held while another stripe or the whole form is
// asked for; the whole form takes the stripes ascending. So two whole
// acquisitions cannot cross, and a stripe holder waits for nothing of this
// latch. Relative to other latches the stripe and the whole form sit at the
// same place in `rules.md` §3 as the latch they replace.
//
// **A wait is charged per stripe waited for**, under the kind: a whole
// acquisition that waits for three stripes records three waits (and up to
// three parks, and may spin three bounds), so `contention_<kind>_waits` and
// `_parks` count stripes waited for, where the one latch counted
// acquisitions; `_wait_us` is the time waited either way. The census build
// times each stripe's hold. The spin bound is every stripe's. `has_waiters` and `handed` are the stripes' any
// and sum, which is what a holder handing the whole latch over reads
// (`Latch::has_waiters`).
template <LatchKind kKind, std::size_t kCount>
class StripedLatch {
    static_assert(kCount >= 2 && (kCount & (kCount - 1)) == 0 && kCount <= 256,
                  "the stripe index is the top bits of a 32-bit mix");

public:
    constexpr StripedLatch() noexcept = default;
    StripedLatch(const StripedLatch&) = delete;
    StripedLatch& operator=(const StripedLatch&) = delete;

    // The stripe `key` belongs to. A multiplicative mix, so neighbouring ids
    // (a relation's pages are allocated in runs) fall on different stripes.
    static constexpr std::size_t IndexOf(std::uint32_t key) noexcept {
        std::uint32_t bits = 0;
        for (std::size_t n = kCount; n > 1; n >>= 1) ++bits;
        return static_cast<std::size_t>((key * std::uint32_t{0x9E3779B1}) >> (32 - bits));
    }
    Latch& StripeOf(std::uint32_t key) noexcept { return stripes_[IndexOf(key)].latch; }
    // **A word of the stripe's own, on its latch's line**, plain: read and
    // written only by a holder of that stripe or of the whole form. For a
    // count the holders of one stripe share and no other stripe asks for, so
    // moving it takes no line but the one the hold already has.
    std::uint32_t& StripeWord(std::uint32_t key) noexcept { return stripes_[IndexOf(key)].word; }

    void lock() { (void)LockReportingWait(); }
    std::uint64_t LockReportingWait() {
        std::uint64_t ns = 0;
        for (Stripe& stripe : stripes_) ns += stripe.latch.LockReportingWait();
        return ns;
    }
    bool try_lock() noexcept {
        for (std::size_t i = 0; i < kCount; ++i) {
            if (!stripes_[i].latch.try_lock()) {
                while (i > 0) stripes_[--i].latch.unlock();
                return false;
            }
        }
        return true;
    }
    void unlock() noexcept {
        for (std::size_t i = kCount; i > 0; --i) stripes_[i - 1].latch.unlock();
    }

    bool has_waiters() const noexcept {
        for (const Stripe& stripe : stripes_) {
            if (stripe.latch.has_waiters()) return true;
        }
        return false;
    }
    std::uint32_t handed() const noexcept {
        std::uint32_t sum = 0;
        for (const Stripe& stripe : stripes_) sum += stripe.latch.handed();
        return sum;
    }
    void SetSpinNs(std::uint32_t ns) noexcept {
        for (Stripe& stripe : stripes_) stripe.latch.SetSpinNs(ns);
    }
    std::uint32_t spin_ns() const noexcept { return stripes_[0].latch.spin_ns(); }

private:
    // 64 bytes: one line a stripe, so a holder of one does not take the line
    // of another's mutex.
    struct alignas(64) Stripe {
        Latch latch{kKind};
        std::uint32_t word = 0;
    };
#ifndef KDS_LATCH_HOLD_CENSUS
    static_assert(sizeof(Stripe) == 64, "a stripe's latch and word are one line");
#endif
    Stripe stripes_[kCount];
};

using LatchGuard = BasicLatchGuard<Latch>;

}  // namespace kds
