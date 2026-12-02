# GE close measurement, second A/B: the closing server (`high_lsn_` moved) against the opening commit - H9 not refuted at 4 cores, at a resolution of 16 %; with the cells' flush wait-out in a post-hoc model, -7.0 µs an operation (-18.6 to +4.7)

[benchmark] Measured 2026-12-02, 23:12 to 23:35 (KST), on `wf-ge` for
`instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md` GE-S6, on the
operator's word of 2026-12-02 (the order's §5a, option (a)). **A** is
`5168f2ee3` (`v3.6.2-16-g5168f2ee3`), the commit GE opened from; **B'** is
`a20f3c1cc` (`v3.6.2-22-ga20f3c1cc`), GE's closing server: GE-S1's counter
with `CommitSpanLog::Ring::high_lsn_` moved from the ring's last word to
beside `head_`, and two comments corrected. The first A/B of this stage,
A against GE-S1's binary `3ddad5856`, is
`results-ge-close-counter-overhead-v3.6.2-18-g3ddad5856.md`; this file
does not replace it.

**What the file says, in order of weight**:

1. **H9, the rule written before any cell ran, is not refuted: no
   regression is measured at 4 cores.** None of its three clauses is met.
   **This is a rule that did not fire, not a clearance of the cost the
   first A/B read.**
2. **H9's reading has no power here.** Its paired interval over the eight
   pairs is -16.5 to +16.2 % of A's mean; the first A/B read +3.2 % in its
   clean pairs. The clause that leaves out cells with a flush wait-out
   over 5 µs a commit keeps 2 pairs of 8.
3. **The cells' server CPU is their flush wait-out**: 12 of the 16 cells
   at 4 cores waited flushes out for 47 to 376 µs a commit (0.7 to 1.7 µs
   in 9 of the first A/B's 10 cells at 4 cores), and server CPU an
   operation is
   353.6 µs + 0.88 x that wait-out in both binaries (99.0 % of the
   variance).
4. **With the wait-out in the model, written after the cells were read,
   B' is -7.0 µs an operation against A, 95 % interval -18.6 to +4.7 µs**
   (-5.3 to +1.3 %). The +11.3 µs the first A/B's clean pairs read for
   `3ddad5856` lies outside it, and outside the interval with the cell
   of the largest wait-out left out (to +7.2) or over the 12 spun cells
   alone (to +8.9); with both cuts it is inside (-21.8 to +14.3). This
   reading is post hoc and rules nothing.
5. **Whether the layout change is what removed the cost is not
   measured**: no cell of `3ddad5856` ran here.
6. **One core: one pair, -0.2 %; the second pair was cut by the cap.**
7. **Both of the launcher's 75 s waits fell before a B' cell** (`b5`,
   `b7`), each after an A cell on a slow device: pairs 5 and 7 set B' on
   a rested device against A on a slow one, and pair 7 is one of the two
   pairs H9's clause (ii) keeps.

## Stamp

- **Binaries**: `kds_server`, `Release` with frame pointers, GC's recipe
  (`bench/v3.5.3/archive/gc/build.sh`), both from one build tree. A is the
  binary the first A/B ran (sha256 `c20df183...`). B' was built for this
  run from `a20f3c1cc` over A's objects (49 objects, 36 s; sha256
  `5b9b607a...`). One eqbench for both (`cda601dd...`; `tools/eqbench`
  does not differ between the two commits).
  `archive/ge/close2/binaries-sha256.txt`, `binaries-describe.txt`, each
  cell's `binaries.txt`.
- **Host, placement, device**: as the first A/B's file: Intel Core Ultra 7
  270K Plus, Linux 7.3.6; the server on CPUs `0..cores-1`, the harness and
  every reader on CPUs 16-23; one physical device, `nvme0n1` (Sandisk
  Optimus 5100 500GB) under LVM `fedora-root`, xfs, the data file and the
  log in one fresh directory a cell under `~/bench-runs/ge/close2/`. The
  host's load average was 1.1 to 6.7 at the cells' starts (0.4 to 3.0 in
  the first A/B; 6.7 and 5.6 before `c4-t32-a6` and `c4-t32-a7`, what
  else ran then not read) and 6.9 of its 8.0 GiB of swap were in use at
  23:22 (KST), read once from `top` and not archived.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `group`, 32 terminals,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`. Both arms run
  GC's cell (`bench/v3.5.3/archive/gc/cell.sh`), as in the first A/B and
  for its reason; every cell's server logged the same 10 lines beside
  conflicts (`serverlog.other`, all 18 cells).
- **One launcher, one hold of the measure lock, waited for 0 s**
  (`archive/ge/close2/launchers/close2_run.sh`, `progress`): eight pairs
  at 4 cores and two at 1 core were written, each pair's order the
  reverse of the one before (A B', B' A, ...), the pairs in the order 4
  cores 1 to 4, 1 core 1, 4 cores 5 to 8, 1 core 2. **18 of the 20 cells
  ran**; the second 1-core pair was cut at the cap. The cap (1,345 s)
  bounds when a pair may begin, not when the run ends: the run ended at
  1,400 s. The launcher's `CUT` line says "its second cell could not
  begin"; neither cell of that pair began.
- **A device probe before every cell and a 60 s watchdog over the whole
  run** (the operator's word names both): GE-S3's lone syncer for 6 s
  before each cell, and where it read under 33,000 syncs the device left
  idle 75 s and probed again. **Two probes read slow - 9,357 before
  `c4-t32-b5` and 9,476 before `c4-t32-b7`, each straight after an A cell
  that ran at 2,221 and 2,252 tps** - and read 45,366 and 35,212 after
  the wait. The other probes read 33,780 to 45,408. **Both waits fell
  before a B' cell**, so `b5` and `b7` ran on a device left idle 75 s and
  the A cells before them (`a5`, `a7`) did not. The watchdog wrote a
  line each minute and no `ORPHAN` (`watchdog`).
- **An error in the launcher, found while it ran, that changes no
  figure**: `probe()` assigns `n`, which is `pair()`'s local, so the
  second cell of every pair was written to a directory tagged with the
  first cell's probe count (`c4-t32-b45408` for `c4-t32-b1`). The binary
  and the core count are passed apart from `n`. The archive gives each
  cell the tag of its place in the run's order and checks it against the
  binary its `binaries.txt` names and the cores its `kds.conf` names
  (`launchers/close2_archive.sh`, `tag-map.txt`); `progress` is archived
  as it was written.
- **The suite ran inside the same half hour**: the Debug build twice
  (110 s, then 80 s for two comments corrected after the review while the
  first build ran), the full suite (5,852 of 5,852, 277 s, ending 23:11:23
  (KST)) and B''s build (36 s), in two holds of the build lock, each
  waited for 0 s (`gate-times.log`). **The A/B's first cell began 58 s
  after the suite's end.**
- **Time**: 1,903 s - the builds 226 s, the suite 277 s, the A/B 1,400 s
  (two waits of 75 s inside it). With the first A/B's 955 s the stage
  stands at 2,858 s, 47.6 of the 55 minutes the operator's word gives it
  (25 and 30 more); the milestone at about 107 of 110 (110 with the 166 s
  GE-S3 left the device idle outside a launcher).
- **Cut**: the second 1-core pair (the cap); as in the first A/B, no
  8-core row, no `strict` or `relaxed` cell, 30 s windows. **No arm of
  `3ddad5856` and no profile**: the operator's word asks A against the
  closing server.
- **Run by the session's launchers**, not by a `ck-tester` agent.

## The rule, and when it was written

**H9**, noted with the runner before the launcher was started (`msync`,
23:07 (KST); the note says the first A/B read 0.7 to 1.7 µs "in 13
cells", which is 9 of its 10 cells at 4 cores): `a20f3c1cc` costs a
statement nothing the A/B resolves at 4 cores. With d = B' less A in server CPU an operation by pair, it is
refuted - a measured regression - if

- (i) the paired 95 % interval of d (Student's t) over all pairs run lies
  wholly above 0, or
- (ii) the same interval over the pairs with no cell whose flush wait-out
  exceeds 5 µs a commit lies wholly above 0, or
- (iii) B' is above A in so many pairs that a one-sided sign test is
  under 5 % (7 of 8).

One core, as H8 read it: B' above A in both pairs by more than the larger
run-to-run difference of one binary. Rate is printed and rules nothing.

H9's three clauses, applied to the first A/B's four plain pairs, read
"refuted" by clause (ii) (+1.5 to +21.1 µs over its three clean pairs):
the rule is no laxer than H8 was on the data that stopped the stage.

**The model of "The flush wait-out beside the CPU" was written after the
cells were read.** It is the reading the operator's word asks for ("each
cell's flush wait-outs read beside its CPU") in the one form the cells
allow, and it is no clause of H9.

## Result

{{table: The pairs and H9}}

**H9 is not refuted, and the eight pairs could not have refuted it for a
cost of 3 %: the rule did not fire and had no power there.** d runs from -164 to +151 µs. The pairs are not pairs of
like cells: in pair 4 A waited flushes out for 47 µs a commit and B' for
212; in pair 5 A for 376 and B' for 179.

## The flush wait-out beside the CPU

{{table: The flush wait-out beside the CPU}}

- **The wait-out is the cells' CPU.** `WalStream::WaitOutFlushInFlight`
  is a `yield` loop (`src/wal/stream.cpp`): a thread that finds another's
  device write in flight spins until it ends, and the tally counts the
  time. The first A/B could only estimate that the time is CPU; here the
  cells' CPU tracks it (the model, post hoc): 0.88 µs of server CPU an
  operation for each µs waited out a commit, the same line through both
  binaries' cells (no slope of its own for B': -0.006, -0.121 to
  +0.109), residuals of 10.8 µs.
- **Where the wait-outs come from**: a device write of the log took 4 to
  24 µs on the mean in the 12 cells and 1 µs in the 4 clean ones (1 µs,
  3 in one cell, in the first A/B's ten at 4 cores). What slowed the writes is not determined. Candidates,
  none measured: the suite's writes, which ended 58 s before the first
  cell; the host's memory (6.9 of 8.0 GiB of swap in use). The lone
  syncer's probe did not see it: it read 33,780 to 45,408 before those 12
  cells.
- **B' against A at one wait-out is -7.0 µs, 95 % interval -18.6 to
  +4.7 µs.** The first A/B's three clean pairs read `3ddad5856` at
  +11.3 µs (+3.2 %) over A. **The term rests on the 12 spun cells**: it
  is -10.1 to -4.8 µs with any one cell left out, and with the cell of
  the largest wait-out and the four clean cells both left out its
  interval is -21.8 to +14.3 µs, which holds +11.3. The regime the
  first A/B read its cost in - log writes of 1 µs - is 4 cells here.
- **The four clean cells are the last two pairs**, after the launcher's
  two 75 s waits: A 365.2 and 344.8 µs, B' 342.2 and 351.3 µs. `c4-t32-a7`
  ran at 2,252 tps with a p99 of 136 ms, and the probe after it read
  9,476: the device was slow under it. The first A/B's clean cells read
  A 346 to 348 µs and `3ddad5856` 355 to 364 µs.

## The cells

p0 to max are the mix's latency over every operation.

{{table: The cells, in the order they ran}}

## The delta against this engine's own earlier numbers for the shape

The same shape 1.5 hours earlier, the first A/B of this stage
(`results-ge-close-counter-overhead-v3.6.2-18-g3ddad5856.md`): at 4 cores
3,413 to 4,558 tps and server CPU an operation 346 to 374 µs for A, 354 to
364 µs for `3ddad5856`; at one core 2,621 to 3,069 tps and 211 to 212 µs.
Here: at 4 cores 2,221 to 3,788 tps and 342 to 691 µs; at one core 2,635
and 2,715 tps and 213 µs in both binaries. The rate is lower and the CPU
higher than 1.5 hours earlier in the 12 cells that spun on wait-outs. In
the 4 that did not: 3,323 to 3,788 tps but for `c4-t32-a7`, inside the
earlier range; 342 to 365 µs, two cells (342 and 345) under the earlier
lowest of 346.

## Waits

Every cell collected its waits through ASH (`ash_interval_ms = 100`,
`window.json`). At 4 cores `commit.wal_flush` is 53 to 80 % of the sampled
states, `cpu.on_cpu` 14 to 37 %, `app.lock_wait` 4 to 10 %; at one core 74
and 75 %, 22 and 20 %, 3 %. **`cpu.on_cpu` follows the wait-out, not the
binary**: 14 to 25 % in the four clean cells, 23 to 37 % in the twelve.
The columns: the window in s; ASH samples with the late ones in
parentheses; shares of the sampled states; the exact figures in µs an
operation.

{{table: Waits}}

## The device under each cell, and between cells

{{table: The device's own counters}}

The lone syncer, 6 s before each cell (and after each wait, and at the
end):

{{table: The device's state by the lone syncer}}

## What this run does not say

- **Whether the layout was the cost.** No cell of `3ddad5856` ran; the
  comparison with the first A/B is across 1.5 hours and two device
  states.
- **That B' costs nothing, or that the first A/B's cost is cleared.** By
  the model (post hoc) a cost under 4.7 µs (1.3 %) is not excluded, and with
  both of its cuts (11 cells) nothing under 14.3 µs;
  by H9's own interval nothing under 16 % is.
- **One core beyond one pair.**
- **Why the log's device writes were 4 to 24 times slower in 12 cells.**
- Anything at 8 cores, in `strict` or `relaxed`, or over windows longer
  than 30 s.

## Insight

- **The commit path spins.** A thread that meets another's log write in
  flight yields in a loop until it ends, and the cells' server CPU rises
  0.88 µs for each µs of it (the model, post hoc). On a device whose writes return in 1 µs it is under 2 µs a
  commit; where they take 4 to 24 µs it is 47 to 376 µs a commit - up to
  as much CPU again as the statement's own work (691 µs against 354).
  `known-gaps.md` KG-511.
- **A statistic's cost of 3 % cannot be read on this host by pairing
  cells alone.** A binary's runs differed by 0.2 and 0.4 % in the first
  A/B's grid and span 73 and 100 % here, with no change to the harness.
  The wait-out
  tally is the covariate that restores the reading; a results file for a
  per-statement cost on this host should print it for every cell.
- **The probe that counts a lone syncer's syncs does not see slow log
  writes.** It passed before all 12 cells that spun. KG-509.
- **A suite run just before a measurement is a candidate for the state**,
  not shown: the first A/B followed a 35 s build and had one such cell in
  its 10 at 4 cores; this one followed the suite by 58 s and had 12 in
  16, the clean four being the last four.
