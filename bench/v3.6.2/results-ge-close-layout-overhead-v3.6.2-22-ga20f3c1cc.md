# GE close measurement, second A/B: the closing server (`high_lsn_` moved) against the opening commit - H9 not refuted at 4 cores, at a resolution of 16 %; with the cells' flush wait-out in a post-hoc model, -7.0 µs an operation (-18.6 to +4.7)

[benchmark] Measured 2026-12-02, 23:12 to 23:35 (KST), on `wf-ge` for
`instructions/v3.6.0/workorder-ge-commit-wait-two-syncs.md` GE-S6, on the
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

| pair | ran first | server CPU an operation, A -> B' | B' less A | flush wait-out a commit, A; B' | rate | p50 | p99 | `commit.wal_flush` an operation |
|---|---|---|---|---|---|---|---|---|
| 4 cores, pair 1 | A | 449.8 -> 411.0 µs | -38.8 µs (-8.6 %) | 109.3; 79.5 µs | 3,037 -> 3,362 tps (+10.7 %) | 4.54 -> 4.01 ms | 64.72 -> 68.84 ms | 6,751 -> 6,232 µs (-7.7 %) |
| 4 cores, pair 2 | B-prime | 538.8 -> 517.2 µs | -21.6 µs (-4.0 %) | 225.3; 191.2 µs | 2,915 -> 3,322 tps (+14.0 %) | 4.53 -> 4.12 ms | 91.94 -> 65.72 ms | 6,754 -> 5,483 µs (-18.8 %) |
| 4 cores, pair 3 | A | 450.7 -> 457.0 µs | +6.4 µs (+1.4 %) | 93.9; 132.0 µs | 2,798 -> 3,511 tps (+25.5 %) | 4.42 -> 3.98 ms | 77.64 -> 57.74 ms | 7,738 -> 5,312 µs (-31.4 %) |
| 4 cores, pair 4 | B-prime | 386.3 -> 537.1 µs | +150.8 µs (+39.0 %) | 47.1; 212.2 µs | 3,512 -> 3,127 tps (-10.9 %) | 3.92 -> 4.17 ms | 47.72 -> 54.92 ms | 5,997 -> 5,868 µs (-2.2 %) |
| 4 cores, pair 5 | A | 691.0 -> 526.8 µs | -164.2 µs (-23.8 %) | 375.5; 179.0 µs | 2,221 -> 3,679 tps (+65.7 %) | 5.63 -> 4.12 ms | 120.29 -> 54.93 ms | 9,146 -> 4,211 µs (-54.0 %) |
| 4 cores, pair 6 | B-prime | 513.4 -> 591.6 µs | +78.2 µs (+15.2 %) | 178.8; 292.5 µs | 3,221 -> 2,846 tps (-11.6 %) | 4.13 -> 4.52 ms | 61.75 -> 111.74 ms | 5,816 -> 6,433 µs (+10.6 %) |
| 4 cores, pair 7 | A | 365.2 -> 342.2 µs | -23.0 µs (-6.3 %) | 0.8; 1.0 µs | 2,252 -> 3,788 tps (+68.2 %) | 5.72 -> 3.63 ms | 135.75 -> 52.92 ms | 11,533 -> 5,735 µs (-50.3 %) |
| 4 cores, pair 8 | B-prime | 344.8 -> 351.3 µs | +6.5 µs (+1.9 %) | 0.9; 0.7 µs | 3,588 -> 3,323 tps (-7.4 %) | 3.89 -> 4.12 ms | 48.99 -> 42.54 ms | 6,163 -> 6,834 µs (+10.9 %) |
| 1 core, pair 1 | A | 213.3 -> 212.8 µs | -0.5 µs (-0.2 %) | 0.0; 0.0 µs | 2,635 -> 2,715 tps (+3.0 %) | 7.81 -> 7.76 ms | 40.18 -> 39.88 ms | 9,035 -> 8,668 µs (-4.1 %) |
| 1 core, pair 2 | | not run, or a cell of it has no result | | | | | | |

- **4 cores, the 8 pairs, server CPU an operation**: A 450, 539, 451, 386, 691, 513, 365, 345 µs (mean 467.5, median 450.2, its runs span 100.4 %); B' 411, 517, 457, 537, 527, 592, 342, 351 µs (mean 466.8, median 487.1, 72.9 %); B' over A -0.2 % on the means and +8.2 % on the medians.
- **4 cores, rate (rules nothing)**: A mean 2,943 tps, B' 3,370 (+14.5 %); A's runs span 61.6 %, B''s 33.1 %.
- **4 cores, H9 (i)**, all 8 pairs: B' less A -38.8, -21.6, +6.4, +150.8, -164.2, +78.2, -23.0, +6.5 µs; mean -0.7 µs (-0.2 % of A's mean); the paired 95 % interval (Student's t, 7 degrees of freedom) is -77.1 to +75.7 µs, -16.5 to +16.2 % of A's mean: it **holds 0**.
- **4 cores, H9 (ii)**, the 2 pairs with no flush wait-out over 5 µs a commit (left out: pair 1, 2, 3, 4, 5, 6): B' less A -23.0, +6.5 µs; mean -8.2 µs (-1.8 % of A's mean); the paired 95 % interval (Student's t, 1 degrees of freedom) is -195.5 to +179.0 µs, -41.8 to +38.3 % of A's mean: it **holds 0**.
- **4 cores, H9 (iii)**: B' is above A in 4 of 8 pairs; a one-sided sign test gives 63.7 %, **not under 5 %**.
- **4 cores, H9**: **not refuted - no regression is measured** (0 of its 3 clauses met).
- **1 core**: 1 of 2 pairs ran; the rule needs both and has no reading. Pair 1: A 213.3, B' 212.8 µs (-0.2 %).

**H9 is not refuted, and the eight pairs could not have refuted it for a
cost of 3 %: the rule did not fire and had no power there.** d runs from -164 to +151 µs. The pairs are not pairs of
like cells: in pair 4 A waited flushes out for 47 µs a commit and B' for
212; in pair 5 A for 376 and B' for 179.

## The flush wait-out beside the CPU

| cell | binary | flush wait-out a commit | server CPU an operation | the model's residual | rate | a device write, mean |
|---|---|---|---|---|---|---|
| c4-t32-a1 | A | 109.3 µs | 449.8 µs | -0.3 µs | 3,037 tps | 10 µs |
| c4-t32-b1 | B-prime | 79.5 µs | 411.0 µs | -5.9 µs | 3,362 tps | 6 µs |
| c4-t32-b2 | B-prime | 191.2 µs | 517.2 µs | +1.7 µs | 3,322 tps | 14 µs |
| c4-t32-a2 | A | 225.3 µs | 538.8 µs | -13.8 µs | 2,915 tps | 15 µs |
| c4-t32-a3 | A | 93.9 µs | 450.7 µs | +14.1 µs | 2,798 tps | 7 µs |
| c4-t32-b3 | B-prime | 132.0 µs | 457.0 µs | -6.2 µs | 3,511 tps | 11 µs |
| c4-t32-b4 | B-prime | 212.2 µs | 537.1 µs | +3.0 µs | 3,127 tps | 17 µs |
| c4-t32-a4 | A | 47.1 µs | 386.3 µs | -9.0 µs | 3,512 tps | 4 µs |
| c4-t32-a5 | A | 375.5 µs | 691.0 µs | +5.8 µs | 2,221 tps | 24 µs |
| c4-t32-b5 | B-prime | 179.0 µs | 526.8 µs | +22.0 µs | 3,679 tps | 16 µs |
| c4-t32-b6 | B-prime | 292.5 µs | 591.6 µs | -13.3 µs | 2,846 tps | 22 µs |
| c4-t32-a6 | A | 178.8 µs | 513.4 µs | +1.9 µs | 3,221 tps | 14 µs |
| c4-t32-a7 | A | 0.8 µs | 365.2 µs | +10.8 µs | 2,252 tps | 1 µs |
| c4-t32-b7 | B-prime | 1.0 µs | 342.2 µs | -5.3 µs | 3,788 tps | 1 µs |
| c4-t32-b8 | B-prime | 0.7 µs | 351.3 µs | +4.0 µs | 3,323 tps | 1 µs |
| c4-t32-a8 | A | 0.9 µs | 344.8 µs | -9.6 µs | 3,588 tps | 1 µs |

- **The model over the 16 cells at 4 cores** (written after they were read; it rules nothing): server CPU an operation = 353.6 µs + 0.88 x the flush wait-out a commit, -7.0 µs for B'. Standard errors 5.0 µs, 0.02 and 5.4 µs; the residuals' standard deviation is 10.8 µs on 13 degrees of freedom; the model holds 99.0 % of the cells' variance.
- **B' less A at one wait-out**: -7.0 µs, 95 % interval -18.6 to +4.7 µs (-5.3 to +1.3 % of the model's CPU at no wait-out).
- **What a wait-out costs**: 0.88 µs of server CPU an operation for each µs a commit's flushes were waited out (95 % interval 0.83 to 0.94).
- **The 4 cells with a wait-out of 5 µs a commit or under**: c4-t32-a7 365.2 µs at 2,252 tps; c4-t32-b7 342.2 µs at 3,788 tps; c4-t32-b8 351.3 µs at 3,323 tps; c4-t32-a8 344.8 µs at 3,588 tps.
- **The same term on fewer cells**: without c4-t32-a5, the cell with the largest wait-out -5.6 µs (-18.3 to +7.2; the first A/B's +11.3 µs is outside); over the 12 cells with a wait-out above 5 µs a commit only -6.5 µs (-22.0 to +8.9; the first A/B's +11.3 µs is outside); with both cuts -3.7 µs (-21.8 to +14.3; the first A/B's +11.3 µs is inside).
- **Leaving out one cell at a time**, the term runs from -10.1 to -4.8 µs.
- **A slope of its own for B'** (the model with an arm x wait-out term): -0.006 µs a µs, 95 % interval -0.121 to +0.109; no difference of slope is visible.
- **The wait-out by binary** (it is measured after the binary is chosen, so a binary could move it): mean 128.9 µs a commit in A's 8 cells, 136.0 in B''s 8.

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

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | commit.wal_flush an operation | sched.run_queue an operation | app.lock_wait an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,037 tps | 0.09 ms | 1.76 ms | 4.54 ms | 21.47 ms | 64.72 ms | 1,098.64 ms | 450 µs | 0 failed | 6,751 µs | 819 µs | 724 µs |
| c4-t32-b1 | 3,362 tps | 0.10 ms | 1.74 ms | 4.01 ms | 20.58 ms | 68.84 ms | 701.20 ms | 411 µs | 0 failed | 6,232 µs | 733 µs | 586 µs |
| c4-t32-b2 | 3,322 tps | 0.10 ms | 1.77 ms | 4.12 ms | 21.49 ms | 65.72 ms | 716.65 ms | 517 µs | 0 failed | 5,483 µs | 834 µs | 781 µs |
| c4-t32-a2 | 2,915 tps | 0.11 ms | 1.86 ms | 4.53 ms | 21.84 ms | 91.94 ms | 1,562.04 ms | 539 µs | 0 failed | 6,754 µs | 805 µs | 764 µs |
| c4-t32-a3 | 2,798 tps | 0.10 ms | 1.84 ms | 4.42 ms | 27.33 ms | 77.64 ms | 1,363.06 ms | 451 µs | 0 failed | 7,738 µs | 825 µs | 667 µs |
| c4-t32-b3 | 3,511 tps | 0.07 ms | 1.76 ms | 3.98 ms | 20.98 ms | 57.74 ms | 659.62 ms | 457 µs | 0 failed | 5,312 µs | 778 µs | 708 µs |
| c4-t32-b4 | 3,127 tps | 0.09 ms | 1.75 ms | 4.17 ms | 22.40 ms | 54.92 ms | 688.51 ms | 537 µs | 0 failed | 5,868 µs | 821 µs | 822 µs |
| c4-t32-a4 | 3,512 tps | 0.11 ms | 1.79 ms | 3.92 ms | 20.84 ms | 47.72 ms | 654.29 ms | 386 µs | 0 failed | 5,997 µs | 729 µs | 564 µs |
| c1-t32-a1 | 2,635 tps | 0.41 ms | 6.66 ms | 7.81 ms | 21.10 ms | 40.18 ms | 709.40 ms | 213 µs | 0 failed | 9,035 µs | 1,141 µs | 351 µs |
| c1-t32-b1 | 2,715 tps | 0.32 ms | 6.68 ms | 7.76 ms | 20.94 ms | 39.88 ms | 740.28 ms | 213 µs | 0 failed | 8,668 µs | 1,144 µs | 347 µs |
| c4-t32-a5 | 2,221 tps | 0.12 ms | 2.07 ms | 5.63 ms | 37.26 ms | 120.29 ms | 1,649.98 ms | 691 µs | 0 failed | 9,146 µs | 852 µs | 913 µs |
| c4-t32-b5 | 3,679 tps | 0.10 ms | 1.79 ms | 4.12 ms | 20.18 ms | 54.93 ms | 1,104.24 ms | 527 µs | 0 failed | 4,211 µs | 833 µs | 863 µs |
| c4-t32-b6 | 2,846 tps | 0.11 ms | 1.82 ms | 4.52 ms | 21.87 ms | 111.74 ms | 1,075.86 ms | 592 µs | 0 failed | 6,433 µs | 870 µs | 935 µs |
| c4-t32-a6 | 3,221 tps | 0.12 ms | 1.80 ms | 4.13 ms | 21.80 ms | 61.75 ms | 591.94 ms | 513 µs | 0 failed | 5,816 µs | 789 µs | 745 µs |
| c4-t32-a7 | 2,252 tps | 0.12 ms | 2.16 ms | 5.72 ms | 32.53 ms | 135.75 ms | 1,458.17 ms | 365 µs | 0 failed | 11,533 µs | 670 µs | 458 µs |
| c4-t32-b7 | 3,788 tps | 0.11 ms | 1.75 ms | 3.63 ms | 19.73 ms | 52.92 ms | 590.34 ms | 342 µs | 0 failed | 5,735 µs | 692 µs | 483 µs |
| c4-t32-b8 | 3,323 tps | 0.10 ms | 1.73 ms | 4.12 ms | 20.22 ms | 42.54 ms | 680.76 ms | 351 µs | 0 failed | 6,834 µs | 707 µs | 500 µs |
| c4-t32-a8 | 3,588 tps | 0.11 ms | 1.76 ms | 3.89 ms | 19.89 ms | 48.99 ms | 649.10 ms | 345 µs | 0 failed | 6,163 µs | 699 µs | 497 µs |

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

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 28 | 8639 (89) | Commit 66 %, CPU 26 %, Application 7 %, System I/O 1 % | commit.wal_flush 66 %, cpu.on_cpu 26 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 16 %, 2: 18 %, 3: 16 % | 6751, 819, 724 |
| c4-t32-b1 | 28 | 8596 (55) | Commit 66 %, CPU 26 %, Application 7 %, System I/O 1 % | commit.wal_flush 66 %, cpu.on_cpu 26 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 16 %, 2: 17 %, 3: 17 % | 6232, 733, 586 |
| c4-t32-b2 | 28 | 8413 (253) | Commit 59 %, CPU 31 %, Application 9 %, System I/O 1 % | commit.wal_flush 59 %, cpu.on_cpu 31 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 13 %, 1: 16 %, 2: 14 %, 3: 16 % | 5483, 834, 781 |
| c4-t32-a2 | 28 | 8581 (369) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 17 %, 3: 17 % | 6754, 805, 764 |
| c4-t32-a3 | 28 | 8455 (157) | Commit 69 %, CPU 24 %, Application 7 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 24 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 21 %, 1: 15 %, 2: 16 %, 3: 17 % | 7738, 825, 667 |
| c4-t32-b3 | 28 | 8617 (81) | Commit 59 %, CPU 31 %, Application 9 %, System I/O 1 % | commit.wal_flush 59 %, cpu.on_cpu 31 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 14 %, 3: 15 % | 5312, 778, 708 |
| c4-t32-b4 | 28 | 8510 (218) | Commit 58 %, CPU 32 %, Application 9 %, System I/O 1 % | commit.wal_flush 58 %, cpu.on_cpu 32 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 14 %, 2: 16 %, 3: 14 % | 5868, 821, 822 |
| c4-t32-a4 | 28 | 8611 (56) | Commit 69 %, CPU 23 %, Application 6 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 23 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 18 %, 2: 18 %, 3: 16 % | 5997, 729, 564 |
| c1-t32-a1 | 28 | 8883 (32) | Commit 74 %, CPU 22 %, Application 3 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 22 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 74 % | 9035, 1141, 351 |
| c1-t32-b1 | 28 | 8889 (0) | Commit 75 %, CPU 20 %, Application 3 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 20 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 75 % | 8668, 1144, 347 |
| c4-t32-a5 | 28 | 8386 (289) | Commit 64 %, CPU 28 %, Application 8 %, System I/O 1 % | commit.wal_flush 64 %, cpu.on_cpu 28 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 14 %, 3: 18 % | 9146, 852, 913 |
| c4-t32-b5 | 28 | 8578 (115) | Commit 53 %, CPU 37 %, Application 10 %, System I/O 0 % | commit.wal_flush 53 %, cpu.on_cpu 37 %, app.lock_wait 10 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 12 %, 1: 13 %, 2: 13 %, 3: 15 % | 4211, 833, 863 |
| c4-t32-b6 | 28 | 8739 (138) | Commit 61 %, CPU 29 %, Application 9 %, System I/O 1 % | commit.wal_flush 61 %, cpu.on_cpu 29 %, app.lock_wait 9 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 18 %, 2: 14 %, 3: 13 % | 6433, 870, 935 |
| c4-t32-a6 | 28 | 8403 (177) | Commit 60 %, CPU 31 %, Application 8 %, System I/O 1 % | commit.wal_flush 60 %, cpu.on_cpu 31 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 14 %, 2: 17 %, 3: 14 % | 5816, 789, 745 |
| c4-t32-a7 | 28 | 8792 (6) | Commit 80 %, CPU 14 %, Application 4 %, System I/O 2 % | commit.wal_flush 80 %, cpu.on_cpu 14 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 20 %, 1: 19 %, 2: 20 %, 3: 21 % | 11533, 670, 458 |
| c4-t32-b7 | 28 | 8529 (0) | Commit 67 %, CPU 25 %, Application 7 %, System I/O 1 % | commit.wal_flush 67 %, cpu.on_cpu 25 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 17 %, 2: 17 %, 3: 17 % | 5735, 692, 483 |
| c4-t32-b8 | 28 | 8618 (17) | Commit 75 %, CPU 18 %, Application 6 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 18 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 19 %, 2: 18 %, 3: 21 % | 6834, 707, 500 |
| c4-t32-a8 | 28 | 8559 (0) | Commit 68 %, CPU 24 %, Application 7 %, System I/O 1 % | commit.wal_flush 68 %, cpu.on_cpu 24 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 15 %, 1: 15 %, 2: 18 %, 3: 20 % | 6163, 699, 497 |

## The device under each cell, and between cells

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 4,069 writes/s | 67.96 MiB/s | 11,097 µs | 1,388 flushes/s | 478 µs | 66.3 % of the time | 93.5 % of the time |
| c4-t32-b1, its window | 27 s | 3,825 writes/s | 69.97 MiB/s | 8,145 µs | 1,324 flushes/s | 509 µs | 67.4 % of the time | 92.6 % of the time |
| c4-t32-b2, its window | 27 s | 4,053 writes/s | 69.18 MiB/s | 8,358 µs | 1,499 flushes/s | 461 µs | 69.0 % of the time | 92.0 % of the time |
| c4-t32-a2, its window | 27 s | 3,333 writes/s | 63.36 MiB/s | 12,003 µs | 1,051 flushes/s | 662 µs | 69.5 % of the time | 94.2 % of the time |
| c4-t32-a3, its window | 27 s | 3,561 writes/s | 63.59 MiB/s | 11,834 µs | 1,210 flushes/s | 571 µs | 69.0 % of the time | 93.5 % of the time |
| c4-t32-b3, its window | 27 s | 4,382 writes/s | 72.83 MiB/s | 7,414 µs | 1,559 flushes/s | 444 µs | 69.2 % of the time | 92.7 % of the time |
| c4-t32-b4, its window | 27 s | 4,137 writes/s | 68.06 MiB/s | 9,902 µs | 1,420 flushes/s | 489 µs | 69.5 % of the time | 93.4 % of the time |
| c4-t32-a4, its window | 27 s | 4,065 writes/s | 75.55 MiB/s | 10,044 µs | 1,368 flushes/s | 482 µs | 65.9 % of the time | 92.3 % of the time |
| c1-t32-a1, its window | 27 s | 910 writes/s | 50.35 MiB/s | 30,183 µs | 204 flushes/s | 1,135 µs | 23.1 % of the time | 57.8 % of the time |
| c1-t32-b1, its window | 27 s | 912 writes/s | 51.83 MiB/s | 25,071 µs | 206 flushes/s | 1,108 µs | 22.8 % of the time | 56.5 % of the time |
| c4-t32-a5, its window | 27 s | 2,871 writes/s | 50.31 MiB/s | 14,029 µs | 942 flushes/s | 682 µs | 64.2 % of the time | 95.7 % of the time |
| c4-t32-b5, its window | 27 s | 4,904 writes/s | 78.47 MiB/s | 6,047 µs | 1,813 flushes/s | 379 µs | 68.7 % of the time | 92.1 % of the time |
| c4-t32-b6, its window | 27 s | 3,817 writes/s | 75.58 MiB/s | 9,772 µs | 1,211 flushes/s | 536 µs | 64.8 % of the time | 94.5 % of the time |
| c4-t32-a6, its window | 27 s | 3,910 writes/s | 67.92 MiB/s | 10,199 µs | 1,391 flushes/s | 501 µs | 69.6 % of the time | 93.1 % of the time |
| c4-t32-a7, its window | 27 s | 2,676 writes/s | 55.17 MiB/s | 32,406 µs | 781 flushes/s | 786 µs | 61.4 % of the time | 95.5 % of the time |
| c4-t32-b7, its window | 27 s | 4,039 writes/s | 76.76 MiB/s | 9,617 µs | 1,415 flushes/s | 472 µs | 66.7 % of the time | 91.8 % of the time |
| c4-t32-b8, its window | 27 s | 3,959 writes/s | 72.50 MiB/s | 9,998 µs | 1,343 flushes/s | 509 µs | 68.3 % of the time | 92.3 % of the time |
| c4-t32-a8, its window | 27 s | 4,061 writes/s | 75.21 MiB/s | 9,572 µs | 1,358 flushes/s | 500 µs | 67.9 % of the time | 92.0 % of the time |

The lone syncer, 6 s before each cell (and after each wait, and at the
end):

```
23:12:21 (KST) lone syncer: 45408 syncs in 6.0 s, 8.2 ms and over 233; device: 45449 flushes, 128 us a flush, 4340 us a write
23:13:25 (KST) lone syncer: 38260 syncs in 6.0 s, 8.2 ms and over 127; device: 38288 flushes, 150 us a flush, 10753 us a write
23:14:33 (KST) lone syncer: 35601 syncs in 6.0 s, 8.2 ms and over 244; device: 35640 flushes, 163 us a flush, 11654 us a write
23:15:41 (KST) lone syncer: 37210 syncs in 6.0 s, 8.2 ms and over 106; device: 37243 flushes, 153 us a flush, 11154 us a write
23:16:49 (KST) lone syncer: 36939 syncs in 6.0 s, 8.2 ms and over 156; device: 36973 flushes, 157 us a flush, 12205 us a write
23:17:56 (KST) lone syncer: 35415 syncs in 6.0 s, 8.2 ms and over 241; device: 35444 flushes, 164 us a flush, 8435 us a write
23:19:04 (KST) lone syncer: 38337 syncs in 6.0 s, 8.2 ms and over 106; device: 38370 flushes, 150 us a flush, 10712 us a write
23:20:12 (KST) lone syncer: 34960 syncs in 6.0 s, 8.2 ms and over 241; device: 34989 flushes, 166 us a flush, 7099 us a write
23:21:20 (KST) lone syncer: 34466 syncs in 6.0 s, 8.2 ms and over 145; device: 34495 flushes, 167 us a flush, 12492 us a write
23:22:26 (KST) lone syncer: 34312 syncs in 6.0 s, 8.2 ms and over 147; device: 34374 flushes, 172 us a flush, 12571 us a write
23:23:36 (KST) lone syncer: 33806 syncs in 6.0 s, 8.2 ms and over 111; device: 33852 flushes, 173 us a flush, 11921 us a write
23:24:51 (KST) lone syncer: 9357 syncs in 6.0 s, 8.2 ms and over 372; device: 9394 flushes, 647 us a flush, 107226 us a write
23:26:13 (KST) lone syncer: 45366 syncs in 6.0 s, 8.2 ms and over 235; device: 45414 flushes, 127 us a flush, 6503 us a write
23:27:18 (KST) lone syncer: 44196 syncs in 6.0 s, 8.2 ms and over 190; device: 44227 flushes, 129 us a flush, 10513 us a write
23:28:23 (KST) lone syncer: 33780 syncs in 6.0 s, 8.2 ms and over 207; device: 33846 flushes, 174 us a flush, 11880 us a write
23:29:29 (KST) lone syncer: 36340 syncs in 6.0 s, 8.2 ms and over 105; device: 36389 flushes, 163 us a flush, 14639 us a write
23:30:47 (KST) lone syncer: 9476 syncs in 6.0 s, 8.2 ms and over 377; device: 9554 flushes, 877 us a flush, 143233 us a write
23:32:10 (KST) lone syncer: 35212 syncs in 6.0 s, 8.2 ms and over 243; device: 35264 flushes, 168 us a flush, 12217 us a write
23:33:19 (KST) lone syncer: 34280 syncs in 6.0 s, 8.2 ms and over 106; device: 34323 flushes, 167 us a flush, 12259 us a write
23:34:26 (KST) lone syncer: 35028 syncs in 6.0 s, 8.2 ms and over 241; device: 35070 flushes, 167 us a flush, 3295 us a write
23:35:34 (KST) lone syncer: 36005 syncs in 6.0 s, 8.2 ms and over 144; device: 36044 flushes, 160 us a flush, 12079 us a write
```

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
