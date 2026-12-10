H = 'include/kds/storage/device_page_store.hpp'
C = 'src/storage/device_page_store.cpp'
T = 'tests/contention_counters_test.cpp'

def rep(s, old, new, count=1):
    assert s.count(old) == count, (s.count(old), old[:80])
    return s.replace(old, new)

h = open(H).read()
c = open(C).read()
t = open(T).read()

# ---- header ----
h = rep(h, """struct FrameCapacity {
    std::size_t frames = 0;
};
""", """struct FrameCapacity {
    std::size_t frames = 0;
};

// **The frame table's structure latch, in stripes by page id** (goal run
// G1796882317000; `base/latch.hpp`'s `StripedLatch`, and "AM-S2's structure
// latch" at its member below for which site takes which form). 16 stripes:
// a whole acquisition - a miss, a sweep, a create, a writeback's claim and
// clean, a dirty-table chunk - is 16 uncontended mutex operations, and two
// hits on unrelated pages meet on a stripe one time in 16.
using FrameTableLatch = StripedLatch<LatchKind::kFrameTable, 16>;
// The whole form's guard: `FramesGuard structure(structure_latch())`.
using FramesGuard = BasicLatchGuard<FrameTableLatch>;
""")
h = h.replace("LatchGuard structure(", "FramesGuard structure(")
h = rep(h, "Latch* StructureLatchForTest() const noexcept { return structure_latch(); }",
           "FrameTableLatch* StructureLatchForTest() const noexcept { return structure_latch(); }")
h = rep(h, "std::size_t live_pins() const noexcept override { return live_pins_; }\n    std::size_t pin_high_water() const noexcept { return pin_high_water_; }",
           "std::size_t live_pins() const noexcept override {\n        return live_pins_.load(std::memory_order_relaxed);\n    }\n    std::size_t pin_high_water() const noexcept {\n        return pin_high_water_.load(std::memory_order_relaxed);\n    }")
h = rep(h, """    std::span<std::byte, kPageSize> PinFrameAndRelease(PageId page_id, Frame& frame,
                                                       PinMode mode,
                                                       std::unique_lock<Latch>& hold,
                                                       bool* owed, Frame** pinned) noexcept;""",
"""    // `Lock` is a `std::unique_lock` over the whole latch (the fault's) or
    // over the page's stripe (the hit's).
    template <typename Lock>
    std::span<std::byte, kPageSize> PinFrameAndRelease(PageId page_id, Frame& frame,
                                                       PinMode mode, Lock& hold, bool* owed,
                                                       Frame** pinned) noexcept;""")
h = rep(h, """    mutable Latch frames_latch_{LatchKind::kFrameTable};
    Latch* structure_latch() const noexcept { return latch_armed_ ? &frames_latch_ : nullptr; }
""", """    //
    // **In stripes by page id** (goal run G1796882317000; `FrameTableLatch`).
    // Everything above is the **whole form** - every stripe - and holds as
    // written. **Five acts on one resident page take that page's stripe
    // alone** (`page_stripe`), and so run beside the same acts on pages of
    // other stripes:
    //   - the armed hit (`FetchAndPin`): the lookup, the `loading_` test, the
    //     hit's dirty mark and usage bump, the pin;
    //   - the unpin (`UnpinFrame`, `UnpinFrameAt`, `UnpinUnlatchedFrame`);
    //   - an exclusive grant's dirty mark and image debt (`AcquirePageLatch`);
    //   - the stamp (`Stamp`);
    //   - `MarkFrameDirty`.
    // What makes that sound, and what a new stripe site must keep:
    //   1. **It reads `frames_` and `loading_` and never changes either.**
    //      Every insert, erase and rehash, and every change of `loading_`, is
    //      under the whole form, which a stripe holder excludes.
    //   2. **It writes one frame's fields, the frame of its own page.** Two
    //      holders of one frame hold one stripe; every whole-form reader of a
    //      frame (the sweep's `pins`, a writeback's `dirty_gen` at its clean,
    //      the dirty walk's `rec_lsn`) excludes them all. AT-S8 step 1b's
    //      post-grant mark is therefore still ordered against the clean.
    //   3. **Past its frame it touches atomics only**: `live_pins_`,
    //      `pin_high_water_`, `dirty_gens_` and the counters.
    //   4. **It takes no other stripe and not the whole form while it holds
    //      its stripe** (the free map's latch, inner to both, it may).
    mutable FrameTableLatch frames_latch_;
    FrameTableLatch* structure_latch() const noexcept {
        return latch_armed_ ? &frames_latch_ : nullptr;
    }
    // `page_id`'s stripe; null where the store is not shared.
    Latch* page_stripe(PageId page_id) const noexcept {
        return latch_armed_ ? &frames_latch_.StripeOf(page_id) : nullptr;
    }
""")
h = rep(h, "    std::size_t live_pins_ = 0;\n",
           "    // Atomic, as `pin_high_water_` and `dirty_gens_` are: a stripe holder\n    // moves them beside the holders of other stripes.\n    std::atomic<std::size_t> live_pins_{0};\n")
h = rep(h, "    std::uint32_t dirty_gens_ = 0;\n", "    std::atomic<std::uint32_t> dirty_gens_{0};\n")
h = rep(h, "    std::size_t pin_high_water_ = 0;\n", "    std::atomic<std::size_t> pin_high_water_{0};\n")

# ---- source ----
c = c.replace("LatchGuard structure(", "FramesGuard structure(")
c = rep(c, "    LoadingGuard(std::unique_lock<Latch>& hold, std::unordered_set<PageId>& loading,",
           "    LoadingGuard(std::unique_lock<FrameTableLatch>& hold, std::unordered_set<PageId>& loading,")
c = rep(c, "    std::unique_lock<Latch>& hold_;", "    std::unique_lock<FrameTableLatch>& hold_;")
c = rep(c, """    explicit WalkHold(Latch* latch) noexcept : guard_(latch), timer_(latch != nullptr) {}

private:
    LatchGuard guard_;""", """    explicit WalkHold(FrameTableLatch* latch) noexcept
        : guard_(latch), timer_(latch != nullptr) {}

private:
    FramesGuard guard_;""")
c = rep(c, """    Latch* const latch = structure_latch();
    if (latch != nullptr && latch->has_waiters()) {""", """    FrameTableLatch* const latch = structure_latch();
    if (latch != nullptr && latch->has_waiters()) {""")

# Stamp
c = rep(c, """    // structure latch held.
    FramesGuard structure(structure_latch());
    auto it = frames_.find(page_id);
    if (it == frames_.end()) {
        // A whole-page record's page gone""", """    // structure latch held. **The page's stripe** (the header's "In stripes
    // by page id"): a lookup, and this frame's fields.
    LatchGuard stripe(page_stripe(page_id));
    auto it = frames_.find(page_id);
    if (it == frames_.end()) {
        // A whole-page record's page gone""")

# FetchAndPin
c = rep(c, """    Latch* latch = structure_latch();
    if (latch == nullptr) {
        // **Unarmed:** one thread reaches this store""", """    FrameTableLatch* latch = structure_latch();
    if (latch == nullptr) {
        // **Unarmed:** one thread reaches this store""")
c = rep(c, """    AssertOrderBeforeFrames("FetchPinned");
    std::unique_lock<Latch> hold(*latch);
    for (;;) {""", """    AssertOrderBeforeFrames("FetchPinned");
    {
        // **The hit, under the page's stripe alone** (the header's "In
        // stripes by page id"): the test and the acts of the loop's hit arm
        // below, word for word, beside the hits of other stripes' pages.
        // Anything else - absent, or in flight - gives the stripe back and
        // starts over under the whole latch, where a miss belongs; the page
        // may have become resident by then, which the loop's own hit arm
        // serves.
        std::unique_lock<Latch> part(*page_stripe(page_id));
        const auto found = frames_.find(page_id);
        if (found != frames_.end() && loading_.count(page_id) == 0) {
            assert(IsAllocated(page_id) && "a resident frame whose free-map bit is clear");
            HitLocked(found->second, /*mark_dirty=*/!for_read, heat);
            return PinFrameAndRelease(page_id, found->second, mode, part, owed, pinned);
        }
    }
    std::unique_lock<FrameTableLatch> hold(*latch);
    for (;;) {""")
c = rep(c, """std::span<std::byte, kPageSize> DevicePageStore::PinFrameAndRelease(
    PageId page_id, Frame& frame, PinMode mode, std::unique_lock<Latch>& hold, bool* owed,
    Frame** pinned) noexcept {""", """template <typename Lock>
std::span<std::byte, kPageSize> DevicePageStore::PinFrameAndRelease(
    PageId page_id, Frame& frame, PinMode mode, Lock& hold, bool* owed,
    Frame** pinned) noexcept {""")

# CreatePinned
c = rep(c, """    Latch* latch = structure_latch();
    if (latch == nullptr) {
        // Unarmed: one thread, nothing can evict between the two calls.""", """    FrameTableLatch* latch = structure_latch();
    if (latch == nullptr) {
        // Unarmed: one thread, nothing can evict between the two calls.""")

# CountPin / UncountPin
c = rep(c, """    ++live_pins_;
    if (live_pins_ > pin_high_water_) pin_high_water_ = live_pins_;
#ifndef NDEBUG""", """    // Atomics: the caller may hold one stripe only, beside other stripes'
    // pins. The mark is a maximum kept by compare-and-swap, written only
    // when it moves.
    const std::size_t live = live_pins_.fetch_add(1, std::memory_order_relaxed) + 1;
    for (std::size_t high = pin_high_water_.load(std::memory_order_relaxed);
         live > high &&
         !pin_high_water_.compare_exchange_weak(high, live, std::memory_order_relaxed);) {
    }
#ifndef NDEBUG""")
c = rep(c, """    if (live_pins_ > pin_ceiling_ + pin_allowance_) {
        std::fprintf(stderr,""", """    if (live > pin_ceiling_ + pin_allowance_) {
        std::fprintf(stderr,""")
c = rep(c, """                     live_pins_, pin_ceiling_ + pin_allowance_, kPinCeiling, pin_allowance_);""",
           """                     live, pin_ceiling_ + pin_allowance_, kPinCeiling, pin_allowance_);""")
c = rep(c, """        if (live_pins_ != 0) --live_pins_;""",
           """        // Never below zero: every counted pin raised it first, and
        // `frame.pins != 0` above is that pin.
        live_pins_.fetch_sub(1, std::memory_order_relaxed);""")

# AcquirePageLatch
c = rep(c, """        if (mode == PinMode::kExclusive) {
            FramesGuard structure(structure_latch());
            frame.MarkDirty(++dirty_gens_);""", """        //
        // **Under the page's stripe** (the header's "In stripes by page
        // id"): this frame's mark and debt, ordered against a writeback's
        // copy and clean of it, which hold every stripe.
        if (mode == PinMode::kExclusive) {
            LatchGuard stripe(page_stripe(page_id));
            frame.MarkDirty(++dirty_gens_);""")

# UnpinFrame first hold
c = rep(c, """    Frame* frame = nullptr;
    {
        FramesGuard structure(structure_latch());
        auto found = frames_.find(page_id);
        if (found == frames_.end()) return;
        // Saturating rather than wrapping.""", """    Frame* frame = nullptr;
    {
        LatchGuard stripe(page_stripe(page_id));  // a lookup and one frame's read
        auto found = frames_.find(page_id);
        if (found == frames_.end()) return;
        // Saturating rather than wrapping.""")
c = rep(c, """    // Unarmed: no page latch, and the null latch below costs a null test.
    FramesGuard structure(structure_latch());
    UncountPin(*frame);""", """    // Unarmed: no page latch, and the null latch below costs a null test.
    LatchGuard stripe(page_stripe(page_id));
    UncountPin(*frame);""")
# UnpinFrameAt
c = rep(c, """    // or `kPinCeiling` stops meaning anything.
    FramesGuard structure(structure_latch());
#ifndef NDEBUG
    const auto found = frames_.find(page_id);""", """    // or `kPinCeiling` stops meaning anything. Under the page's stripe: this
    // frame's count, and the gauge is atomic.
    LatchGuard stripe(page_stripe(page_id));
#ifndef NDEBUG
    const auto found = frames_.find(page_id);""")
c = rep(c, """#else
    (void)page_id;
#endif
    UncountPin(frame);""", """#endif
    UncountPin(frame);""")
# UnpinUnlatchedFrame
c = rep(c, """    FramesGuard structure(structure_latch());
    if (auto found = frames_.find(page_id); found != frames_.end()) UncountPin(found->second);""",
"""    LatchGuard stripe(page_stripe(page_id));
    if (auto found = frames_.find(page_id); found != frames_.end()) UncountPin(found->second);""")
# MarkFrameDirty
c = rep(c, """    // device.
    FramesGuard structure(structure_latch());
    auto it = frames_.find(page_id);
    if (it != frames_.end()) it->second.MarkDirty(++dirty_gens_);""", """    // device. The page's stripe: a lookup and this frame's mark.
    LatchGuard stripe(page_stripe(page_id));
    auto it = frames_.find(page_id);
    if (it != frames_.end()) it->second.MarkDirty(++dirty_gens_);""")

# ---- test helper: any lockable ----
t = rep(t, """void HoldWhile(Latch& latch, const std::function<void()>& contender,
               std::chrono::milliseconds hold = 200ms) {""", """template <typename AnyLatch>
void HoldWhile(AnyLatch& latch, const std::function<void()>& contender,
               std::chrono::milliseconds hold = 200ms) {""")

open(H, 'w').write(h); open(C, 'w').write(c); open(T, 'w').write(t)
print("ok")
