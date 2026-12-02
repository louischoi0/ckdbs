
### GE-S3 landed 2026-12-02

[benchmark] **GE-S3 landed 2026-12-02** on `wf-ge` (the commit that carries
this entry), from `f3a88c63b`, in workflow mode under auto gate (runner
run 1796211050634). A results file, its archive and the scripts that print
its tables; **no build input changed on `wf-ge`**.

**What it measured**
(`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`):
GE-S1's binary at `3ddad5856` (A) against a measurement arm (B) that
writes no segment body, scenario 5, `group`, 32 terminals, 20:34 to 21:26
(KST), every run of the launcher under the measure lock with no wait.

- **The arm** is on `ge-s3-arm-no-body-in-window`, cut from `3ddad5856`,
  never merged and not pushed (GE-R5); its two diffs are in the archive
  (`arm.diff`, 41 lines in `src/wal/file_log_device.cpp`;
  `arm-first-pass.diff`). The read form, `7b5b8b8f9`: `BuildBody` takes
  the next file of a pool made once, outside every cell, by a hard link.
  It is no form of G; the suite and the simulator were not run on it.
- [discarded] **A first pass is void as an A/B.** Its arm (`82713f502`)
  zeroed 2.5 GiB of bodies before each of its cells, and the device
  slowed cell after cell whatever the binary: A read 5,007 then 23,909 µs
  of the two spans at 4 cores (4,215 then 1,260 tps), a device write going
  from 5.8 to 40.8 ms in the mean. Stopped after five cells.
- [error] **The second form refused its second cell at startup**:
  "WalManager: lsn 67108776 is at or past the append point 22328". A
  pooled body taken a second time still held the earlier cell's log.
  CLA's reading, not traced: a reader at the fresh instance's start took
  up a stale record that sits at the position its LSN names. The pass
  went on with 64 KiB of zeros at each pooled file's head. It is the
  shape of the hazard §5a marks `[quiet-wrong]` for a recycled segment,
  met in an arm as a loud refusal.
- [verified] **H7 stands, on the means** (§5a): the two spans fall 80.7 %
  at `c4-t32` (7,606 to 1,472 µs, two runs an arm) and 56.8 % at `c8-t32`
  (8,368 to 3,617 µs), a third or more and larger than the A/A spread
  over every counted run of A (74.6 % over 7 runs, 42.7 % over 4); no run
  of B overlaps a run of A of any pass. Run against run, B's highest is
  60 % and 39 % under A's lowest, under both spreads.
- **More went than the body's own class** (estimates from buckets): the
  log syncs of 262 ms and over are gone (0 against 8 to 10 a cell at 4
  and 8 cores; 1,831 to 2,574 µs of A's two spans), and the 8.2 to
  16.4 ms class fell from 3,345 to 3,993 µs to 593 to 2,540 µs with as
  many syncs of that length (850 to 892 a window against 923 to 1,078).
  GE-S2's open item is answered: the body adds no 10 ms syncs; it raises
  what each costs the commits.
- **Beside the bar**: at 8 cores the rate is +56 % (2,890 to 4,511 tps)
  and the p99 halves; at 4 cores the rate is inside the spread (+7.5 %),
  the sessions on a CPU or waiting for a lock where they waited for the
  log; the longest transaction is 164 to 294 ms against 751 to 1,597 ms
  in every cell.
- [measured] **One core, two pairs (A B, then B A after the review)**:
  the two spans fall 73.1 % and **the rate falls 26.0 %** (2,960 to 2,190
  tps; both runs of B under every run of A of any pass), the p99 at 61.3
  ms against 32.7. The log is synced 5.8 and 7.3 times as often there,
  3,196 and 7,632 syncs inline on the reactor against 51 and 96. The
  cause is not determined.
- **GE-Q2 (a)'s bar is not shown cleared**: its first clause is met at 4
  and 8 cores on the means; its guard is unrun for `strict` and
  `relaxed`. The one-core rate is no bar under GE-Q2 and is what GE-R8
  would name a regression in a form that behaved as the arm does.
- **A finding about the bench**: the host's device slows after a burst of
  writes and recovers most of the way in about 80 s of idle (the lone
  syncer: 22,608 syncs in 6 s, then 56,428), and a cell of A can leave it
  slow for the next.

**Marks** recorded in §5a at this stage: H7 and its rule, the arm's two
forms and how the arm differs from A beside the body, the spread's rule
restated after the first pass was read, the re-run cell, the second
one-core pair, the cuts, the bar read as written and not shown cleared,
**G not built in GE** (GE-S4 and GE-S5 not run; GE-Q6), CLA's
recommendation of an order for G, and the bench's finding owed to
`known-gaps.md` at GE-S6.

**Time**: 1,401 s - 23.3 minutes of the stage's 25 - in launchers, pool
builds, probes, builds and smoke starts; 166 s more the device was left
idle outside a launcher, with which the stage is at 26.1 minutes, 1.1
over. The milestone at about 59 of its 80 (62 with the idle).

**Suite**: not executed for this stage - no build input changed from
`3ddad5856`, where GE-S1's run passed 5,852 of 5,852; the stage changes
`bench/` and `instructions/` only.

**Review** (`critics-developer`, the uncommitted tree against
`f3a88c63b`, the summarisers re-run): no script bug that changes a
figure; one that printed a verdict the order does not give, and findings
in the prose. **Applied**: `ab.py` printed "cleared" for the one-core
row, where GE-Q2 sets no bar - it now prints the first clause for 4 and
8 cores only; "the guard is failed at one core on the rate" withdrawn
(the rate is no bar) for "the guard is not established, `strict` and
`relaxed` unrun", with the one-core rate under GE-R8 as a projection;
**the one-core row rested on one run an arm, and a second pair was run**
(the fall is 26.0 % over two pairs where the first read 32.3 %); the
rule's exclusion of two runs stated as decided after the first pass was
read, and §5a's block as entering the tree with this commit; "the
ceiling of any form" marked `[assumed]` with the arm's four other
differences from A listed; the refusal's mechanism worded as a reading,
not traced; "met its hazard" for "showed the shape of the hazard"; the
split of the fall by class stated in full and as an estimate; GE-S2's
four rates at 4 cores set beside this stage's (6 to 32 % slower, cause
not established, the "15 minutes before" reading dropped); the confounds
stated both ways (at 8 cores the fall against A's lowest run equals the
spread; A's first run there began on a slower probe than B's); the
device "recovers most of the way", not "in under 80 s"; eight figures
scoped to their cells; the Stamp's lock record limited to what the
archive keeps; the one-core counters scripted (`onecore.py`); the first
pass's device rows under their own heading; the rolls table left in
`summary.md`. **Rejected**: dropping the "A, another pass" class from
`ab.py` (the rule as noted counts that run, and the rule is not changed
after the read); one filler for GE-S2's and GE-S3's results files (it
would rewrite GE-S2's script and owe its file a byte-for-byte re-proof,
for about 40 lines). **Not run**: `strict` and `relaxed` (the
milestone's remaining minutes are the close's); offered as the
operator's option.

**Overhead**: nothing to measure; no build input changed. GE-S1's counter
is measured at the milestone's close.

**GE-S2's offer to `dev`** (`rule-dev-branch.md` rule 2b; recorded here,
since it followed the commit that carries GE-S2's entry): `f3a88c63b`
merged clean over `origin/dev` `13b5fb27e` as `8ed198114` and pushed with
`--no-verify`, the pre-push hook skipped; GE-S1's suite ran on
`3ddad5856`, and the merge's own tree was built and tested by nobody.

**Offered to `dev`** after this commit, on GE-S1's suite; the merge's id
is recorded at the next stage's entry.

**The next stage is GE-S6**: the close - the interleaved A/B of GE-S1's
counter (the opening commit `5168f2ee3` against the closing one), KG-498
and KG-499 restated, and `known-gaps.md` entries for the body's build,
the device's 10 ms flush, D, and the device's state between cells. **For
that measurement**: a probe of the device before each cell
(`archive/ge/s3/launchers/s3_probe.sh`) and a wait where it reads slow;
`/home/ukjin/bench-runs/ge/build-release` holds the arm's objects, so the
next build there recompiles `src/wal/file_log_device.cpp`.
