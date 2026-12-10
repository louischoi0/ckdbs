H = 'include/kds/storage/device_page_store.hpp'
C = 'src/storage/device_page_store.cpp'
L = 'include/kds/base/latch.hpp'
def rep(s, old, new):
    assert s.count(old) == 1, (s.count(old), old[:80])
    return s.replace(old, new)
h = open(H).read(); c = open(C).read(); l = open(L).read()

h = rep(h, """    // Open `PinAllowance`s' grants, added to the ceiling; under the
    // structure latch, as `live_pins_` is.""", """    // Open `PinAllowance`s' grants, added to the ceiling; under the
    // structure latch.""")
h = rep(h, """        // How many live `PageRef`s hold this frame. **Plain, not atomic**:
        // every read and write of it is under the structure latch (AM-S2
        // step 1), which is what the exclusion rests on. A frame with
        // pins > 0 is never a victim at any pressure, and all three erasers
        // read this field under that latch.""", """        // How many live `PageRef`s hold this frame. **Plain, not atomic**:
        // every read and write of it is under the structure latch (AM-S2
        // step 1) - whole, or its page's stripe for the pin and the unpin -
        // which is what the exclusion rests on. A frame with pins > 0 is
        // never a victim at any pressure, and all three erasers read this
        // field under the whole latch. "Under the structure latch" on the
        // fields below reads the same way: whole, or the page's stripe at
        // the five sites the latch's member names.""")
h = rep(h, """    // The source of every `Frame::dirty_gen` (AT-S8 step 1b), under the
    // structure latch.""", """    // The source of every `Frame::dirty_gen` (AT-S8 step 1b): each mark
    // takes the next value, whichever stripe its holder has.""")

c = rep(c, """        std::unique_lock<Latch> part(*page_stripe(page_id));
        const auto found = frames_.find(page_id);
        if (found != frames_.end() && loading_.count(page_id) == 0) {
            assert(IsAllocated(page_id) && "a resident frame whose free-map bit is clear");
            HitLocked(found->second, /*mark_dirty=*/!for_read, heat);
            return PinFrameAndRelease(page_id, found->second, mode, part, owed, pinned);
        }
    }""", """        std::unique_lock<Latch> part(*page_stripe(page_id));
        const auto found = frames_.find(page_id);
        if (found != frames_.end() && loading_.count(page_id) == 0) {
            return serve_hit(found->second, part);
        }
    }""")
c = rep(c, """    AssertOrderBeforeFrames("FetchPinned");
    {
        // **The hit, under the page's stripe alone**""", """    AssertOrderBeforeFrames("FetchPinned");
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
        // **The hit, under the page's stripe alone**""")
c = rep(c, """        // stripes by page id"): the test and the acts of the loop's hit arm
        // below, word for word, beside the hits of other stripes' pages.""", """        // stripes by page id"): the test and the acts of the loop's hit arm
        // below, beside the hits of other stripes' pages.""")
c = rep(c, """        if (resident && !in_flight) {
            // On a hit nothing touches the device: the dirty mark and the
            // usage bump, on the frame just found. **No `IsAllocated`, so
            // no nested free-map hold** (DO's E4b): a resident frame's bit
            // is set - `FreePage` erases the frame in the hold that clears
            // the bit (BF-R5), and no other path clears a bit under a
            // resident frame (DO-S0's census) - for a caller that fetches no
            // id it does not hold: a stale fetch of a claimed id given back
            // unpublished could fault the dead page in, which `ReleaseClaim`
            // then clears under, and a release build would serve it where it
            // used to answer `NotFound` (InsertFrame's create refusal is the
            // defence that class has). Asserted (DO-R6).
            assert(IsAllocated(page_id) && "a resident frame whose free-map bit is clear");
            HitLocked(found->second, /*mark_dirty=*/!for_read, heat);
            // **One lookup a hit** (DO's E4c): the latch is held
            // continuously from the `find`, so the frame found is the one
            // the pin lands on.
            return PinFrameAndRelease(page_id, found->second, mode, hold, owed, pinned);
        }""", """        if (resident && !in_flight) return serve_hit(found->second, hold);""")

l = rep(l, """    static constexpr std::size_t kStripes = kCount;

""", "")
l = rep(l, """// **A wait is charged per stripe waited for**, under the kind: a whole
// acquisition that waits for three stripes records three waits. The spin
// bound is every stripe's.""", """// **A wait is charged per stripe waited for**, under the kind: a whole
// acquisition that waits for three stripes records three waits (and up to
// three parks, and may spin three bounds), so `contention_<kind>_waits` and
// `_parks` count stripes waited for, where the one latch counted
// acquisitions; `_wait_us` is the time waited either way. The census build
// times each stripe's hold. The spin bound is every stripe's.""")
open(H, 'w').write(h); open(C, 'w').write(c); open(L, 'w').write(l)
print('ok')
