def rep(path, old, new):
    s = open(path).read()
    assert s.count(old) == 1, (path, s.count(old), old[:70])
    open(path, 'w').write(s.replace(old, new))

rep('docs/spec/page.md',
 "held across every structural mutation and every read of a `Frame`'s metadata — the insert, all three erasers, and the pin accounting. Fetch-and-pin is one operation under that hold (`FetchPinned`), and a miss",
 "held across every structural mutation and every read of a `Frame`'s metadata — the insert, all three erasers, and the pin accounting. **The latch is 16 stripes by page id** (`FrameTableLatch`, `base/latch.hpp`'s `StripedLatch`): a structural change, a sweep, a writeback's claim and clean and a dirty-table chunk take every stripe, in index order, and are exclusive as one latch is; five acts on one resident page - the hit's lookup and pin, the unpin, an exclusive grant's dirty mark, the stamp and `MarkFrameDirty` - take that page's stripe alone, read the table and write only their own frame and atomics, and so run beside the same acts on pages of other stripes. A stripe holder takes no other stripe and never the whole latch. Fetch-and-pin is one operation under one hold (`FetchPinned`), and a miss")
rep('docs/spec/page.md',
 "**Not lock-free**: the probe and the pin are one hold of the structure latch, and the page latch word is taken after it. Both are armed only at `cores > 1`, so a single-core instance pays no locks and no atomics. **Armed, a read hit is two structure-latch holds and a write hit three** (DO-S2):",
 "**Not lock-free**: the probe and the pin are one hold of the page's stripe of the structure latch (§6), and the page latch word is taken after it. Both are armed only at `cores > 1`, so a single-core instance pays no locks and no atomics. **Armed, a read hit is two holds of its page's stripe and a write hit three, with a fourth at its stamp** (DO-S2; one stripe of 16 since goal run G1796882317000, where each was the instance's one latch):")
rep('docs/rules/rules.md',
 "Every other kind is refused a bound (`Latch::SpinAdmitted`); a kind is added with its own reading.",
 "Every other kind is refused a bound (`Latch::SpinAdmitted`); a kind is added with its own reading. **The frame table's latch is 16 stripes of this primitive** (`StripedLatch`, `page.md` §6): its whole form takes every stripe ascending and stands where the one latch stood in every order above (the page latch outside it, the free map's latch inner to it); a stripe is taken alone, for one page's hit, unpin, dirty mark or stamp, with no other stripe and no whole form asked for while it is held, and the free map's latch inner to it as to the whole. Its `contention_frame_table_waits` and `_parks` count stripes waited for.")
rep('docs/spec/eviction.md',
 "1. Page table lookup, under the structure latch where the store is shared\n   (`page.md` §6).",
 "1. Page table lookup, under the page's stripe of the structure latch where\n   the store is shared (`page.md` §6).")
rep('docs/spec/client-manual.md',
 "`contention_<kind>_parks` counts those waits that parked on the latch's",
 "For `frame_table`, a latch of 16 stripes, `_waits` and `_parks` count the\nstripes waited for: a hit waits for one, an acquisition of the whole latch\nfor each stripe it found held. `_wait_us` is the time waited either way.\n`contention_<kind>_parks` counts those waits that parked on the latch's")
rep('docs/inflight/known-gaps.md',
 "- **KG-133. The per-fetch holds are still the instance's one latch**: two a read\n  hit, three a write hit, each a cache line moving between cores above one\n  core.",
 "- **KG-133. The per-fetch holds are a stripe's, one of 16, and still a latch**\n  (goal run G1796882317000 put the hit, the unpin, the grant's dirty mark and\n  the stamp under their page's stripe; before it each was the instance's one\n  latch): two a read hit, three a write hit and a fourth at its stamp, each\n  a cache line moving between the cores that share a hot page - a relation's\n  root - and the pin gauge (`live_pins_`) and the hit counter are atomics\n  every core writes. A hit that takes no latch is not built. The pricing\n  below is of the one latch.")
rep('docs/inflight/known-gaps.md',
 "  still look the frame up by page id**, two holds an unpin (outside E4d).",
 "  still look the frame up by page id**, two holds an unpin (outside E4d),\n  each of the page's stripe since goal run G1796882317000.")
print('docs ok')
