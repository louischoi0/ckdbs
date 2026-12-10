import re, sys
p = 'include/kds/base/latch.hpp'
s = open(p).read()

# 1. the debug census holds any latch type's address
s = s.replace("inline thread_local std::vector<const Latch*> held_latches;",
              "inline thread_local std::vector<const void*> held_latches;")
s = s.replace("""inline bool HoldsLatch(const Latch* latch) noexcept {
    if (latch == nullptr) return false;""", """inline bool HoldsLatch(const void* latch) noexcept {
    if (latch == nullptr) return false;""")
s = s.replace("inline bool HoldsLatch(const Latch*) noexcept { return false; }",
              "inline bool HoldsLatch(const void*) noexcept { return false; }")

# 2. the guard over any latch type
old_head = """// RAII over an optional latch. `nullptr` means "not shared".
class LatchGuard {
public:"""
new_head = """// RAII over an optional latch. `nullptr` means "not shared". A template over
// the latch's type so the one guard serves `Latch` and `StripedLatch` (its
// whole form); `LatchGuard`, below, is the `Latch` one.
template <typename L>
class BasicLatchGuard {
public:"""
assert old_head in s
s = s.replace(old_head, new_head)
s = s.replace("explicit LatchGuard(Latch* latch, std::uint64_t* waited_ns = nullptr) noexcept",
              "explicit BasicLatchGuard(L* latch, std::uint64_t* waited_ns = nullptr) noexcept")
s = s.replace("    LatchGuard(Latch* latch, std::try_to_lock_t) noexcept",
              "    BasicLatchGuard(L* latch, std::try_to_lock_t) noexcept")
s = s.replace("    ~LatchGuard() {", "    ~BasicLatchGuard() {")
s = s.replace("    LatchGuard(const LatchGuard&) = delete;\n    LatchGuard& operator=(const LatchGuard&) = delete;",
              "    BasicLatchGuard(const BasicLatchGuard&) = delete;\n    BasicLatchGuard& operator=(const BasicLatchGuard&) = delete;")
old_tail = """private:
    Latch* latch_;
    bool owns_ = true;
};
"""
new_tail = """private:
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
// acquisition that waits for three stripes records three waits. The spin
// bound is every stripe's. `has_waiters` and `handed` are the stripes' any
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

    static constexpr std::size_t kStripes = kCount;

    // The stripe `key` belongs to. A multiplicative mix, so neighbouring ids
    // (a relation's pages are allocated in runs) fall on different stripes.
    static constexpr std::size_t IndexOf(std::uint32_t key) noexcept {
        std::uint32_t bits = 0;
        for (std::size_t n = kCount; n > 1; n >>= 1) ++bits;
        return static_cast<std::size_t>((key * std::uint32_t{0x9E3779B1}) >> (32 - bits));
    }
    Latch& StripeOf(std::uint32_t key) noexcept { return stripes_[IndexOf(key)].latch; }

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
    };
    Stripe stripes_[kCount];
};

using LatchGuard = BasicLatchGuard<Latch>;
"""
assert s.count(old_tail) == 1
s = s.replace(old_tail, new_tail)
if "#include <cstddef>" not in s:
    s = s.replace("#include <chrono>\n", "#include <chrono>\n#include <cstddef>\n")
open(p, 'w').write(s)
