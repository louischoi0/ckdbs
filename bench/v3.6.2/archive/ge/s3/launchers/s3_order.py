#!/usr/bin/env python3
"""GE-S3: the order's status line, GE-Q6's mark, section 5a's block, section 6's sentence and the
stage-log entry; index.md's row. Each file is read before it is opened for writing."""
import sys
RUN = "1796211050634"
p = "instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md"
s = open(p).read()

def sub(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old[:70])
    s = s.replace(old, new)

sub("in workflow mode under auto gate (runner runs\n1796205396278, 1796205518960 and 1796207403726): GE-Q0",
    "in workflow mode under auto gate (runner runs\n1796205396278, 1796205518960, 1796207403726 and %s): GE-Q0" % RUN)

sub("| GE-Q6 | Is the candidate that clears the bar built in GE? | yes, as GE-S5, after GE-S4's proof and its cells, on the operator's word given at S3's report; nothing `[quiet-wrong]` in it without the operator's own mark | (b) GE ends at S4 and the build is an order of its own | - |",
    "| GE-Q6 | Is the candidate that clears the bar built in GE? | yes, as GE-S5, after GE-S4's proof and its cells, on the operator's word given at S3's report; nothing `[quiet-wrong]` in it without the operator's own mark | (b) GE ends at S4 and the build is an order of its own | **no candidate is shown to clear the bar** (GE-S3; §5a: its guard is unrun for `strict` and `relaxed`): G is not built in GE and GE-S4 is not run for it; the build is an order of its own, as (b). CLA's proposal, adopted under auto gate (runner run %s), at GE-S3 |" % RUN)

sub("""  GE-S3's arm answers the second; the first goes to `known-gaps.md` at
  GE-S6.
""", """  GE-S3's arm answers the second; the first goes to `known-gaps.md` at
  GE-S6.

Recorded at GE-S3 (2026-12-02), each CLA's proposal, adopted under auto
gate (runner run %s); the figures are
`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`'s.
**This block entered the tree with GE-S3's commit, after the cells were
read**; what it says was written before a pass was noted with the runner
at the time given and is in the runner's store, not in the tree.

- **H7, written before the first pass ran** (noted at 20:34 (KST)): with
  no segment body built inside a cell's window, `w3_sync_wait` +
  `w4_sync` a commit falls by a third at `c4-t32` and `c8-t32`. Refuted
  if the mean of the arm's runs is above two thirds of the mean of
  GE-S1's binary's in either cell, or the fall is inside that cell's A/A
  spread over every run of GE-S1's binary there, GE-S2's and GE-S3's. One
  core: a move beyond its spread either way is reported (GE-R8).
- **The arm's means, changed once.** The first form (`82713f502`) zeroed
  a pool of 40 bodies (2.5 GiB) at each start, before the load; the
  device slowed cell after cell whatever the binary, and **that pass is
  void as an A/B**. The second form (`7b5b8b8f9`) takes each body by a
  hard link from a pool made once, outside every cell, and writes no
  body. Both are on `ge-s3-arm-no-body-in-window`, cut from `3ddad5856`
  and never merged (GE-R5). **The arm is no form of G**, and that it is
  near the ceiling of one is `[assumed]`: beside the body's write it
  frees no extents at recycling, changes a file's inode before the
  header's sync, may write into pages out of the cache, and writes a note
  a body; none of these was measured.
- **The rule for the spread, restated after the first pass was read and
  before the second ran** (noted at 20:47 (KST)): the first pass's cell
  of GE-S1's binary that ran before any pool was built counts in the A/A
  spread; its two cells on the device that pass slowed (a device write of
  40.8 and 51.9 ms in the mean against 5.8 ms in that pass's first cell)
  are left out for that cause, and the spread with them in is printed
  beside (416 %% and 259 %%; no cell meets the clause against it). The bar
  and the refuter are unchanged.
- **A cell re-run for the arm's own fault, and the pool's files given
  64 KiB of zeros at their head before each arm cell**: a pooled body
  taken a second time still held the earlier cell's log, and a fresh
  instance refused to start on it. The re-run is in the pass's order as
  it ran (`c4-t32`: A B A B).
- **A second one-core pair, run after the review** (B then A, 24 minutes
  after the first pair's A then B): the review found the one-core row
  resting on one run an arm, and the pair was run before the row was
  re-read.
- **Cut to the stage's 25 minutes** (23.3 used; 26.1 with 166 s the
  device was left idle outside a launcher): an adjacent first A at
  `c8-t32` (its A ran 3 minutes before its B's), and what GE-S2 cut
  (`strict`, `relaxed`, 8 terminals).
- **H7 stands, on the means**: the two spans fall 80.7 %% at `c4-t32`
  (7,606 to 1,472 µs) and 56.8 %% at `c8-t32` (8,368 to 3,617 µs),
  against spreads of 74.6 %% and 42.7 %%; no run of the arm overlaps a
  run of GE-S1's binary of any pass. Run against run it is thinner: the
  arm's highest run is 60 %% and 39 %% under GE-S1's binary's lowest,
  under both spreads.
- **GE-Q2 (a)'s bar is not shown cleared.** Its first clause is met at 4
  and 8 cores, on the means. Its guard, "no one-core, `strict` or
  `relaxed` cell moved beyond it", **is not established: `strict` and
  `relaxed` were not run.** The bar is read as written and is not moved;
  the rate is no bar under it.
- **GE-R8, beside the bar**: at one core the two spans fall 73.1 %% and
  **the rate falls 26.0 %%** (2,960 to 2,190 tps, two runs an arm, each
  arm once after the other; both of the arm's runs are under every run
  of GE-S1's binary of any pass, 2,628 to 2,969 tps), with the commit's
  p99 at 61.3 ms against 32.7. With the long syncs gone the one-core
  instance syncs the log 5.8 and 7.3 times as often, 3,196 and 7,632 of
  the syncs inline on its reactor against 51 and 96. The cause is not
  determined. A form of G that behaved as the arm does would carry that
  as a regression; that is a projection, the arm being no candidate.
- **The stop after GE-S3 is resolved: G is not built in GE.** GE-S4 and
  GE-S5 are not run and GE-S6 follows (§6). The reasons, each its own:
  the bar is not shown cleared, and §6 runs GE-S4 and GE-S5 only on a
  cleared bar; the one-core rate fell by a cause not determined, of
  which one candidate, FA-S4's inline policy, is outside GE (GE-Q5, §7);
  the form that would take the arm's fall - a recycled segment - is
  `[quiet-wrong]` at recovery, and the arm showed the shape of the hazard
  its proof must exclude (a stale record at the position its LSN names),
  as a refusal at a start; and about 21 minutes are left of the
  milestone's 80, which do not hold a proof's cells, the suite and the
  close's A/B over a change of the log's device.
  **Passed over**: (1) GE-S4 on paper now for the recycled form, with
  GE-S5 decided at its end - the proof is owed to the order that builds
  the form; (2) running `strict` and `relaxed` first and deciding after -
  the cells are the operator's option, and the milestone's remaining
  minutes go to its close.
- **GE-Q6**: no candidate is shown to clear the bar, so (a) has nothing
  to build; the build is an order of its own, as (b).
- **CLA recommends an order for G**, for the operator to open or not:
  the next segment's body not written beside the commit's syncs, by a
  recycled segment; its proof at recovery, a restore and a point-in-time
  recovery; the one-core row with FA-S4's policy in scope; `strict` and
  `relaxed`; and the rate, the CPU an operation and the lock wait beside
  the spans, since at 4 cores the rate rose 7.5 %% for 81 %% less commit
  wait. GE-S6 records the body's build in `known-gaps.md` and names this.
- **A finding for the bench, recorded at GE-S6 in `known-gaps.md`**: the
  host's one device slows for the cells that follow a burst of writes
  (2.5 GiB before a cell) and recovers most of the way in about 80 s of
  idle, and a cell of GE-S1's binary can leave it slow for the next
  cell. GE-S2's cells ran back to back with no probe between them.
""" % RUN)

sub("""After GE-S2 (§5a): GE-S4 and GE-S5 are run for G, and only if GE-S3's arm
clears GE-Q2's bar; otherwise GE-S6 follows GE-S3.
""", """After GE-S2 (§5a): GE-S4 and GE-S5 are run for G, and only if GE-S3's arm
clears GE-Q2's bar; otherwise GE-S6 follows GE-S3.

After GE-S3 (§5a): the arm is not shown to clear the bar - its first
clause is met at 4 and 8 cores, its guard is unrun for `strict` and
`relaxed`, and the one-core rate is down 26 %. **GE-S4 and GE-S5 are not
run; GE-S6 follows.**
""")

s = s.rstrip("\n") + "\n" + open(sys.argv[1]).read()
open(p, "w").write(s)

p = "instructions/v3.2.0/index.md"
t = open(p).read()
old = "**E and F are not spiked** (bounded under the bar), D is not determined, and GE-S3 is re-formed to measure the body's build. **Written 2026-12-02**"
assert t.count(old) == 1
t = t.replace(old, "**E and F are not spiked** (bounded under the bar), D is not determined, and GE-S3 is re-formed to measure the body's build. **GE-S3 landed**: the body's build measured by an arm that writes none (`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`) - the commit's two spans fall 81 % at 4 cores and 57 % at 8, beyond the A/A spread on the means, and the one-core rate falls 26 %; GE-Q2's bar is not shown cleared (its guard is unrun for `strict` and `relaxed`), **G is not built in GE**, GE-S4 and GE-S5 are not run, and CLA recommends an order of its own for the recycled-segment form, `[quiet-wrong]` at recovery. **Written 2026-12-02**")
open(p, "w").write(t)
print("ok")
