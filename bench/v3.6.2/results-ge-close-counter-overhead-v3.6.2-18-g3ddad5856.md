# GE close measurement: GE-S1's counter against the opening commit - at 4 cores server CPU an operation is 2.3 to 4.5 % higher in three plain pairs of four, the rule written before the run reads a cost, and the pairs added after it do not clear it; one core shows none

[benchmark] Measured 2026-12-02, 21:37 to 21:56 (KST), on `wf-ge` for
`instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md` GE-S6. **A** is
`5168f2ee3` (`v3.6.2-16-g5168f2ee3`), the commit GE opened from; **B** is
`3ddad5856` (`v3.6.2-18-g3ddad5856`), GE-S1's commit and the last of GE
that changes a build input - what GE committed after it is `bench/`,
`docs/` and `instructions/`. GE's whole change to the server is GE-S1's
counter: the data file's syncs stamped on the span log's clock, a log sync
classified beside them, and the bytes an event carried by the bucket of
its length.

**The stage stopped on this file**: the close's gate is "no measured
regression", the rule written before the run measured one at 4 cores, and
nothing run after it clears it. GE is not closed on it.

## Stamp

- **Binaries**: `kds_server`, `Release` with frame pointers, GC's recipe
  (`bench/v3.5.3/archive/gc/build.sh`), both from one build tree. B is the
  binary GE-S2 and GE-S3 measured (sha256 `1ad3a74a...`); A was built for
  this close by switching the milestone's worktree to `5168f2ee3` in place
  and rebuilding what differs (50 objects, 35 s; sha256 `c20df183...`). One
  eqbench for both (`cda601dd...`; `tools/eqbench` does not differ between
  the two commits). `archive/ge/close/binaries-sha256.txt`,
  `binaries-describe.txt`, each cell's `binaries.txt`.
- **Host, placement, device**: as GE-S3's file
  (`results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`): Intel Core
  Ultra 7 270K Plus, Linux 7.3.6; the server on CPUs `0..cores-1`, the
  harness and every reader on CPUs 16-23; one physical device, `nvme0n1`
  (Sandisk Optimus 5100 500GB) under LVM `fedora-root`, xfs, the data file
  and the log in one fresh directory a cell under `~/bench-runs/ge/close/`.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `group`, 32 terminals,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`. **Both arms run
  GC's cell** (`bench/v3.5.3/archive/gc/cell.sh`), not GE's: GE's sampler
  asks `sys.commit_wait_span_histogram` for the `bytes` column, which A
  refuses, and GC's close found its arms sampled unlike for the same kind
  of reason. GC's sampler asks only what both binaries answer: **every
  cell's server logged the same 10 lines beside conflicts** - the
  harness's nine `DROP TABLE` refusals at its setup and the stop - and
  none for a sampler's statement (`serverlog.other`, all 14 cells).
- **Three runs of the launcher, each one hold of the measure lock, each
  waited for 0 s** (`archive/ge/close/progress`):
  1. **the grid**, written before any cell ran (`launchers/close_run.sh`):
     A B at 4 cores, A B at 1 core, B A at 4 cores, B A at 1 core; 522 s;
  2. **a pair under `perf`**, added after the grid was read
     (`close_perf.sh`): A then B at 4 cores, each sampled by `perf record
     -F 999 --call-graph fp` for 20 s of its mix; 140 s;
  3. **two plain pairs more**, added after the profiled pair was read
     (`close_more.sh`): B A, then A B, at 4 cores; 258 s.
- **The device was probed before each cell** (GE-S3's lone syncer, 6 s;
  KG-509): 35,000 to 70,392 syncs. The grid's launcher waits where a probe
  reads under 33,000 and none did; **the two added launchers probe and do
  not wait**, and their lowest probe read 35,000. **Only the grid ran
  under the 60 s watchdog**: the two added launchers start none, so their
  six cells (21:48 to 21:56 (KST)) were not watched; each ended with its
  own `rc 0`. A launcher's `returned ... rc=` line prints the status of
  the `date` in it, always 0, and is no record of the launcher.
- **Time**: 955 s - 15.9 minutes of the stage's 25 - the build's 35 s
  counted; the milestone at about 75 of its 80 (78 with the 166 s GE-S3
  left the device idle outside a launcher).
- **Cut** (the milestone's remaining minutes): no 8-core row; no `strict`
  or `relaxed` cell; two runs an arm at one core; no A/A pair run as such
  (each binary's runs of a cell are its spread); 30 s windows.
- **Run by the session's launchers**, not by a `ck-tester` agent; the
  tables are printed from the archive by `archive/ge/close/summ.sh`.

## The rules, and when each was written

- **H8, before the grid ran** (noted with the runner at 21:36 (KST)):
  GE-S1's counter costs a statement nothing the run can resolve. Refuted
  in a cell if B's server CPU an operation is above A's in both of the
  grid's pairs by more than the two runs of one binary differ there, or
  B's rate is below A's in both by more than that.
- **H8a, after the grid and the profiled pair were read and before the two
  added plain pairs ran** (noted at 21:51 (KST)): if B's server CPU an
  operation is above A's in both added pairs by more than 1 %, the cost is
  B's in four plain pairs of four; if B is at or under A in either, the
  grid's difference is not shown to be the binary's.
- **H8 is the rule written for the gate. H8a is a second look, written
  after six of the ten 4-core cells had run, four plain and two under
  `perf`**, and
  it can add to H8's reading and cannot replace it.

## Result

| pair | rate B over A | p50 | p99 | server CPU an operation | `commit.wal_flush` an operation |
|---|---|---|---|---|---|
| 4 cores, the grid, A run first | -7.1 % (4,556 -> 4,234 tps) | 3.66 -> 3.78 ms | 33.34 -> 40.10 ms | 346 -> 356 µs (+2.9 %) | 4,169 -> 4,666 µs (+11.9 %) |
| 4 cores, the grid, B run first | +6.9 % (3,625 -> 3,875 tps) | 3.73 -> 4.05 ms | 64.71 -> 53.74 ms | 347 -> 355 µs (+2.3 %) | 6,097 -> 5,404 µs (-11.4 %) |
| 4 cores, added, under `perf`, A run first | -0.0 % (4,558 -> 4,557 tps) | 3.89 -> 3.76 ms | 33.15 -> 32.95 ms | 365 -> 354 µs (-3.0 %) | 4,059 -> 4,164 µs (+2.6 %) |
| 4 cores, added, B run first | +4.4 % (3,962 -> 4,138 tps) | 3.88 -> 3.98 ms | 50.44 -> 44.24 ms | 374 -> 362 µs (-3.1 %) | 5,085 -> 4,794 µs (-5.7 %) |
| 4 cores, added, A run first | +2.9 % (3,413 -> 3,510 tps) | 3.82 -> 3.99 ms | 54.06 -> 47.15 ms | 348 -> 364 µs (+4.5 %) | 6,562 -> 6,237 µs (-5.0 %) |
| 1 core, the grid, A run first | -2.8 % (3,069 -> 2,982 tps) | 7.67 -> 7.68 ms | 31.39 -> 31.26 ms | 211 -> 211 µs (+0.2 %) | 7,351 -> 7,648 µs (+4.1 %) |
| 1 core, the grid, B run first | -1.0 % (2,647 -> 2,621 tps) | 7.81 -> 7.76 ms | 38.41 -> 49.18 ms | 212 -> 211 µs (-0.6 %) | 9,016 -> 9,164 µs (+1.6 %) |

- **4 cores, H8 on the grid's two pairs**: server CPU an operation: A's two runs differ 0.4 %, B's 0.2 %; B is worse than A by +2.9 % and +2.3 % in the two pairs (a negative figure is B better); rate: A's two runs differ 25.7 %, B's 9.3 %; B is worse than A by +7.1 % and -6.9 % in the two pairs (a negative figure is B better); H8 is **refuted** against the larger run-to-run difference and refuted against the smaller.
- **4 cores, H8a on the two added plain pairs**: B's server CPU an operation is -3.1 % and +4.5 % against A's; its regression clause (above A by more than 1 % in both) is **not met**.
- **4 cores, the eight plain runs, server CPU an operation**: A 346, 347, 374, 348 µs (its runs span 8.0 %), B 356, 355, 362, 364 µs (2.5 %); B over A +1.6 % on the means and +3.2 % on the medians.
- **4 cores, the eight plain runs, rate**: A 4,556, 3,625, 3,962, 3,413 tps (its runs span 33.5 %), B 4,234, 3,875, 4,138, 3,510 tps (20.6 %); B over A +1.3 % on the means and +5.6 % on the medians.
- **4 cores, the four plain pairs, B less A in server CPU an operation**: +10, +8, -12, +16 µs; mean +5.5 µs; the paired 95 % interval (Student's t, 3 degrees of freedom) is -13.5 to +24.5 µs, -3.8 to +6.9 % of A's mean.
- **4 cores, the same with the pair of `a4` left out** (the one cell with a flush wait-out of 28.7 µs a commit; gcsumm.py's table): B less A +10, +8, +16 µs, +3.2 % on the means; every plain run of B (355 to 364 µs) is above every such run of A (346 to 348 µs).
- **1 core, H8 on the grid's two pairs**: server CPU an operation: A's two runs differ 0.7 %, B's 0.1 %; B is worse than A by +0.2 % and -0.6 % in the two pairs (a negative figure is B better); rate: A's two runs differ 15.9 %, B's 13.8 %; B is worse than A by +2.8 % and +1.0 % in the two pairs (a negative figure is B better); H8 is **not refuted** against the larger run-to-run difference and not refuted against the smaller.

- **H8 is refuted at 4 cores: the run measured a cost.** B's server CPU
  an operation is 2.9 and 2.3 % above A's in the grid's two pairs (346 to
  356 µs, 347 to 355 µs), where the two runs of each binary differ by
  0.4 and 0.2 %.
- **The pairs added afterwards do not confirm it and do not clear it.**
  The profiled pair reads B 3.0 % under A at one rate (4,558 and 4,557
  tps). Of the two added plain pairs one reads B 4.5 % over A and one
  3.1 % under, so H8a's first clause is not met. Over the four plain
  pairs B is higher in three; the mean is +1.6 %, the median +3.2 %, and
  the paired 95 % interval is -3.8 to +6.9 % of A's mean: **a cost of up
  to about 7 % is not excluded, and zero is not excluded either.**
- **The one plain pair that reverses has a cell that is unlike the
  others.** `c4-t32-a4` (A, 374 µs) is the only cell whose flushes were
  waited out for 77 µs each, 28.7 µs a commit, against 0.7 to 1.7 µs in
  every other 4-core cell, with a device write of 262 ms and over in its
  window (gcsumm.py's table in `summary.md`). A flush is waited out by a
  `yield` loop (`src/wal/stream.cpp`, `WaitOutFlushInFlight`), which is
  server CPU. Estimate: most of that cell's 26 µs above A's other plain
  runs is that loop (basis: 28.7 µs a commit at 0.97 commits an
  operation; confidence: medium, a `yield` may give the CPU away). With
  that pair left out B is above A in every plain pair (+10, +8, +16 µs;
  +3.2 % on the means) and every plain run of B (355 to 364 µs) is above
  every such run of A (346 to 348 µs). Leaving it out is a reading made
  after the data, and is stated as one.
- **A covariate runs the other way and is not separated**: the device's
  state at a cell's start, by the probe before it. In two of the four
  plain pairs the two probes are within 2 % of each other (`b2` 43,800
  and `a2` 43,376 syncs; `b4` 42,815 and `a4` 43,436): those read +2.3 %
  and -3.1 %, the second being the cell above. In the other two A began
  on a device 54 and 75 % faster by the probe (`a1` 70,392 against `b1`
  45,593; `a5` 61,230 against `b5` 35,000), and those read +2.9 and
  +4.5 %. The device does not carry the whole difference (the +2.3 %
  pair); how much it carries is not determined.
- **One core shows no cost**: server CPU an operation 211 to 211 µs and
  212 to 211 µs (+0.2 %, -0.6 %), inside the 0.7 % A's own two runs
  differ by; p50 7.67 to 7.68 ms and 7.81 to 7.76 ms; the rate 2.8 and
  1.0 % lower in B, inside the 13.8 to 15.9 % a binary's two runs differ
  by there. H8 is not refuted at one core. Two runs an arm: a cost under
  about 1 % is not excluded.
- **The rate follows the cell's place in its pass more than the
  binary.** At 4 cores B's rate against A's is -7.1, +6.9, 0.0, +4.4 and
  +2.9 %; the cell run second of a pair is the slower in three of the
  four plain pairs, whichever binary it is. On the means of the plain
  runs B is +1.3 %. `commit.wal_flush` an operation moves with the rate
  (-11.4 to +11.9 % by pair).
- **The profile does not name a place** (the table below): no symbol of
  the span statistics or of the commit's park that reads them reaches
  0.3 % of either cell's samples, and in that pair B's server used 4.3 %
  fewer cycles than A's in the sampled 20 s at the same rate. A cost
  spent as cache misses on a shared line would be spread over the symbols
  that touch it and need not reach the listing's limit.
- **Counted from the source** (GE-S1's diff, read again at the close and
  by the review):
  - a log sync gains one clock read, an acquire load and, when no
    data-file sync is in flight, a relaxed load (`DataSyncNear`); a sync
    begun beside a data-file sync gains one more total's record;
  - a noted device write or sync gains a compare, a store to the ring's
    `high_lsn_` on every note that moves it, and a bucket's computation
    and add when it is not the ring's first;
  - a data-file sync gains two clock reads, one total's record, two
    loads and three stores;
  - a statement gains no instruction.
- **A candidate mechanism, read in the layout and not measured**: each
  ring grew by 264 bytes (`bytes_`, `high_lsn_`), so the write ring's
  `high_lsn_` - stored at every device write, about 20,000 a second at 4
  cores here - now sits 16 bytes below the sync ring's `head_`
  (`include/kds/wal/commit_span_log.hpp`, `Ring`), which every commit on
  every core reads as it parks (`src/wal/manager.cpp`,
  `BeginCommitWait`) and whose slots it reads at its resume. Before
  GE-S1 the words below that `head_` were the write ring's highest
  histogram buckets, written by almost no event, and the sync ring's own
  `slots_` pointer, written once. At one core the
  writer's thread and the reactor share a CPU and no line crosses cores,
  which fits a cost one core does not show. Estimate: a few line
  transfers a commit, 0.1 to 0.5 µs an operation (basis: about five
  device writes and one park an operation; confidence: low) - an order
  of magnitude under what the pairs read (5.5 µs on the four plain
  pairs' mean, 11 µs with `a4`'s pair left out), so it is a candidate and
  not an explanation. The offsets are read from the member order by the
  review, not printed by a compiler; a different link order is not
  excluded as a cause either. **No arm with the layout changed was run.**

## The cells

A cell's unit is in each figure. `a` cells are `5168f2ee3`, `b` cells
`3ddad5856`; `3p` cells ran under `perf record`.

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | commit.wal_flush an operation | sched.run_queue an operation | app.lock_wait an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 4,556 tps | 0.10 ms | 1.64 ms | 3.66 ms | 16.30 ms | 33.34 ms | 446.69 ms | 346 µs | 0 failed | 4,169 µs | 735 µs | 521 µs |
| c4-t32-b1 | 4,234 tps | 0.10 ms | 1.71 ms | 3.78 ms | 16.66 ms | 40.10 ms | 681.61 ms | 356 µs | 0 failed | 4,666 µs | 747 µs | 524 µs |
| c1-t32-a1 | 3,069 tps | 0.45 ms | 6.61 ms | 7.67 ms | 17.52 ms | 31.39 ms | 405.85 ms | 211 µs | 0 failed | 7,351 µs | 1,125 µs | 349 µs |
| c1-t32-b1 | 2,982 tps | 0.48 ms | 6.64 ms | 7.68 ms | 18.00 ms | 31.26 ms | 528.21 ms | 211 µs | 0 failed | 7,648 µs | 1,129 µs | 347 µs |
| c4-t32-b2 | 3,875 tps | 0.11 ms | 1.77 ms | 4.05 ms | 16.81 ms | 53.74 ms | 980.94 ms | 355 µs | 0 failed | 5,404 µs | 731 µs | 522 µs |
| c4-t32-a2 | 3,625 tps | 0.12 ms | 1.78 ms | 3.73 ms | 19.80 ms | 64.71 ms | 1,033.61 ms | 347 µs | 0 failed | 6,097 µs | 703 µs | 479 µs |
| c1-t32-b2 | 2,621 tps | 0.42 ms | 6.64 ms | 7.76 ms | 21.32 ms | 49.18 ms | 563.75 ms | 211 µs | 0 failed | 9,164 µs | 1,117 µs | 337 µs |
| c1-t32-a2 | 2,647 tps | 0.54 ms | 6.64 ms | 7.81 ms | 21.35 ms | 38.41 ms | 566.63 ms | 212 µs | 0 failed | 9,016 µs | 1,128 µs | 339 µs |
| c4-t32-a3p | 4,558 tps | 0.10 ms | 1.72 ms | 3.89 ms | 16.32 ms | 33.15 ms | 429.40 ms | 365 µs | 0 failed | 4,059 µs | 766 µs | 541 µs |
| c4-t32-b3p | 4,557 tps | 0.10 ms | 1.71 ms | 3.76 ms | 15.96 ms | 32.95 ms | 448.10 ms | 354 µs | 0 failed | 4,164 µs | 739 µs | 513 µs |
| c4-t32-b4 | 4,138 tps | 0.11 ms | 1.74 ms | 3.98 ms | 17.15 ms | 44.24 ms | 550.07 ms | 362 µs | 0 failed | 4,794 µs | 757 µs | 534 µs |
| c4-t32-a4 | 3,962 tps | 0.11 ms | 1.71 ms | 3.88 ms | 17.29 ms | 50.44 ms | 1,139.36 ms | 374 µs | 0 failed | 5,085 µs | 744 µs | 544 µs |
| c4-t32-a5 | 3,413 tps | 0.11 ms | 1.70 ms | 3.82 ms | 20.59 ms | 54.06 ms | 623.63 ms | 348 µs | 0 failed | 6,562 µs | 719 µs | 507 µs |
| c4-t32-b5 | 3,510 tps | 0.10 ms | 1.76 ms | 3.99 ms | 20.52 ms | 47.15 ms | 690.20 ms | 364 µs | 0 failed | 6,237 µs | 737 µs | 516 µs |

## The delta against this engine's own earlier numbers for the shape

No earlier file has both binaries; the same shape (scenario 5, `group`, 8
warehouses, 32 terminals) read:

| where | binary | 4 cores | 1 core |
|---|---|---|---|
| GC's close (`bench/v3.5.3/results-gc-close-commit-spans-overhead-v3.5.3-283-g2ea8e01b1.md`) | `2ea8e01b1` | 2,317 to 3,467 tps; 342 to 579 µs of server CPU an operation | 2,307 tps; 212 µs |
| GE-S3 (`results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`), its A | `3ddad5856` (this file's B) | 3,127 to 4,215 tps over three counted runs | 2,952 and 2,969 tps |
| this file, B | `3ddad5856` | 3,510 to 4,234 tps (4,557 tps under `perf`); 355 to 364 µs | 2,621 and 2,982 tps; 211 µs |
| this file, A | `5168f2ee3` | 3,413 to 4,556 tps (4,558 tps under `perf`); 346 to 374 µs | 2,647 and 3,069 tps; 211 and 212 µs |

One binary's rate at 4 cores spans 33.5 % in this file alone, and the
same binary read 3,127 tps an hour earlier and 4,234 tps here: a rate of
this shape on this host is the device's hour as much as the engine's
(KG-509). Server CPU an operation is the steadier figure - 211 to 214 µs
at one core in the six runs of four binaries in GC's close and this one -
and it is the one this file is read by.

## Waits

Every cell ran `ash_interval_ms = 100` and kept its waits (`window.json`);
a cell is one run, and the last run of each repeated cell is in the table
with the others. `sys.ash` at 10 Hz over the timed window, and eqbench's
exact `sys.wait_stats` deltas beside it; the window is in seconds, the
samples are counts and the exact figures are µs an operation, as the
table's heading says (`gcwaits.py` is GC's, and its cells carry no unit).

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 28 | 8431 (0) | Commit 64 %, CPU 28 %, Application 8 %, System I/O 1 % | commit.wal_flush 64 %, cpu.on_cpu 28 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 15 %, 2: 16 %, 3: 18 % | 4169, 735, 521 |
| c4-t32-b1 | 28 | 8471 (0) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 16 %, 2: 17 %, 3: 17 % | 4666, 747, 524 |
| c1-t32-a1 | 28 | 8870 (0) | Commit 72 %, CPU 23 %, Application 4 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 23 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 72 % | 7351, 1125, 349 |
| c1-t32-b1 | 28 | 8872 (0) | Commit 72 %, CPU 23 %, Application 3 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 23 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 72 % | 7648, 1129, 347 |
| c4-t32-b2 | 28 | 8596 (0) | Commit 70 %, CPU 23 %, Application 7 %, System I/O 1 % | commit.wal_flush 70 %, cpu.on_cpu 23 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 19 %, 2: 19 %, 3: 16 % | 5404, 731, 522 |
| c4-t32-a2 | 28 | 8637 (0) | Commit 73 %, CPU 20 %, Application 6 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 20 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 19 %, 2: 20 %, 3: 16 % | 6097, 703, 479 |
| c1-t32-b2 | 28 | 8898 (0) | Commit 75 %, CPU 21 %, Application 3 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 21 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 75 % | 9164, 1117, 337 |
| c1-t32-a2 | 28 | 8909 (32) | Commit 78 %, CPU 18 %, Application 3 %, System I/O 1 % | commit.wal_flush 78 %, cpu.on_cpu 18 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 78 % | 9016, 1128, 339 |
| c4-t32-a3p | 28 | 8378 (10) | Commit 62 %, CPU 29 %, Application 9 %, System I/O 1 % | commit.wal_flush 62 %, cpu.on_cpu 29 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 15 %, 3: 15 % | 4059, 766, 541 |
| c4-t32-b3p | 28 | 8494 (0) | Commit 63 %, CPU 28 %, Application 8 %, System I/O 1 % | commit.wal_flush 63 %, cpu.on_cpu 28 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 15 %, 2: 16 %, 3: 17 % | 4164, 739, 513 |
| c4-t32-b4 | 28 | 8492 (0) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 17 %, 3: 17 % | 4794, 757, 534 |
| c4-t32-a4 | 28 | 8429 (32) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 16 %, 2: 16 %, 3: 16 % | 5085, 744, 544 |
| c4-t32-a5 | 28 | 8595 (31) | Commit 72 %, CPU 21 %, Application 7 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 21 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 16 %, 2: 16 %, 3: 22 % | 6562, 719, 507 |
| c4-t32-b5 | 28 | 8567 (0) | Commit 73 %, CPU 20 %, Application 6 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 20 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 18 %, 2: 19 %, 3: 17 % | 6237, 737, 516 |

`commit.wal_flush` is 62 to 73 % of the sampled states at 4 cores and 72
to 78 % at one, in both binaries alike; `cpu.on_cpu` 20 to 29 % and 18 to
23 %; `app.lock_wait` 6 to 9 % and 3 to 4 %; `sysio.wal_write` 1 % or
under. No class moves between the arms of a pair by more than 3 points,
and the pairs do not agree on a direction.

## The profiled pair

- A (c4-t32-a3p): 40,716 samples, 198.1 billion cycles in the 20 s; listed symbols sum to 49.1 %.
- B (c4-t32-b3p): 39,041 samples, 189.7 billion cycles in the 20 s (-4.3 % against A); listed symbols sum to 49.6 %.
- Symbols of the span statistics or of the commit's park listed in either cell (0.3 % or over): 0.

| thread | symbol | A | B | B less A |
|---|---|---|---|---|
| kds_server | `pthread_mutex_lock@@GLIBC_2.2.5` | 1.55 % | 0.31 % | -1.24 points |
| kds_server | `pthread_mutex_trylock@@GLIBC_2.34` | 4.65 % | 5.12 % | +0.47 points |
| kds_server | `__GI___pthread_mutex_unlock_usercnt` | 3.61 % | 3.15 % | -0.46 points |
| kds_server | `__GI___lll_lock_wait` | 0.75 % | 0.93 % | +0.18 points |
| kds_server | `kds::Latch::LockReportingWait() [clone .isra.0]` | 1.01 % | 1.18 % | +0.17 points |
| kds_server | `kds::wal::EncodePackedRowPayload(std::span<std::byte const, 1844674407` | 0.64 % | 0.77 % | +0.13 points |
| kds_server | `malloc` | 1.34 % | 1.47 % | +0.13 points |
| kds_server | `__libc_malloc2` | 0.58 % | 0.70 % | +0.12 points |
| kds_server | `std::__cxx11::basic_string<char, std::char_traits<char>, std::allocato` | 0.57 % | 0.69 % | +0.12 points |
| kds_server | `kds::storage::DevicePageStore::UnpinFrameAt(unsigned int, void*)` | 1.14 % | 1.03 % | -0.11 points |
| kds_server | `__memmove_avx_unaligned_erms` | 1.20 % | 1.30 % | +0.10 points |
| kds_server | `nft_do_chain` | 1.28 % | 1.37 % | +0.09 points |

- Listed in A only (under 0.3 % in the other): `bpf_task_storage_get` 0.31 %.
- Listed in B only (under 0.3 % in the other): `__skb_datagram_iter` 0.30 %; `check_heap_object` 0.32 %; `entry_SYSCALL_64` 0.34 %; `kds::server::CommandDispatcher::UpdateParsed(kds::` 0.31 %; `kds::storage::DevicePageStore::FetchAndPin(unsigne` 0.32 %.

## The device under each cell, and between cells

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 5,325 writes/s | 90.89 MiB/s | 5,891 µs | 2,014 flushes/s | 327 µs | 65.8 % of the time | 89.6 % of the time |
| c4-t32-b1, its window | 27 s | 4,885 writes/s | 85.70 MiB/s | 5,729 µs | 1,820 flushes/s | 356 µs | 64.8 % of the time | 90.0 % of the time |
| c1-t32-a1, its window | 27 s | 1,038 writes/s | 59.77 MiB/s | 14,848 µs | 235 flushes/s | 739 µs | 17.3 % of the time | 50.9 % of the time |
| c1-t32-b1, its window | 27 s | 1,023 writes/s | 56.91 MiB/s | 15,643 µs | 232 flushes/s | 804 µs | 18.6 % of the time | 52.2 % of the time |
| c4-t32-b2, its window | 27 s | 4,433 writes/s | 81.02 MiB/s | 9,594 µs | 1,505 flushes/s | 411 µs | 61.9 % of the time | 91.8 % of the time |
| c4-t32-a2, its window | 27 s | 3,792 writes/s | 74.30 MiB/s | 14,115 µs | 1,284 flushes/s | 473 µs | 60.8 % of the time | 92.8 % of the time |
| c1-t32-b2, its window | 27 s | 896 writes/s | 49.22 MiB/s | 23,148 µs | 204 flushes/s | 1,192 µs | 24.3 % of the time | 57.9 % of the time |
| c1-t32-a2, its window | 27 s | 904 writes/s | 50.63 MiB/s | 23,258 µs | 205 flushes/s | 1,114 µs | 22.8 % of the time | 57.2 % of the time |
| c4-t32-a3p, its window | 27 s | 5,396 writes/s | 88.63 MiB/s | 6,380 µs | 2,059 flushes/s | 325 µs | 66.8 % of the time | 88.9 % of the time |
| c4-t32-b3p, its window | 27 s | 5,329 writes/s | 92.96 MiB/s | 6,416 µs | 1,932 flushes/s | 337 µs | 65.2 % of the time | 89.5 % of the time |
| c4-t32-b4, its window | 27 s | 4,889 writes/s | 81.87 MiB/s | 5,569 µs | 1,830 flushes/s | 358 µs | 65.6 % of the time | 90.0 % of the time |
| c4-t32-a4, its window | 27 s | 4,936 writes/s | 83.61 MiB/s | 6,931 µs | 1,783 flushes/s | 372 µs | 66.4 % of the time | 90.0 % of the time |
| c4-t32-a5, its window | 27 s | 3,978 writes/s | 72.48 MiB/s | 8,325 µs | 1,404 flushes/s | 480 µs | 67.4 % of the time | 91.8 % of the time |
| c4-t32-b5, its window | 27 s | 4,092 writes/s | 74.56 MiB/s | 8,328 µs | 1,411 flushes/s | 475 µs | 67.0 % of the time | 92.2 % of the time |

The lone syncer's probe before each cell, and one at the grid's end
(21:45:50 (KST)). It falls through the grid's pass (70,392 to 35,377) and through the
profiled pair (54,283 and 45,734), and not steadily through the last pass
(42,815, 43,436, 61,230 and 35,000):

```
21:37:14 (KST) lone syncer: 70392 syncs in 6.0 s, 8.2 ms and over 56; device: 70422 flushes, 78 us a flush, 250 us a write
21:38:18 (KST) lone syncer: 45593 syncs in 6.0 s, 8.2 ms and over 235; device: 45623 flushes, 125 us a flush, 4705 us a write
21:39:22 (KST) lone syncer: 45444 syncs in 6.0 s, 8.2 ms and over 233; device: 45478 flushes, 127 us a flush, 6262 us a write
21:40:24 (KST) lone syncer: 45585 syncs in 6.0 s, 8.2 ms and over 235; device: 45624 flushes, 125 us a flush, 2585 us a write
21:41:27 (KST) lone syncer: 43800 syncs in 6.0 s, 8.2 ms and over 187; device: 43831 flushes, 130 us a flush, 4740 us a write
21:42:31 (KST) lone syncer: 43376 syncs in 6.0 s, 8.2 ms and over 210; device: 43411 flushes, 132 us a flush, 6800 us a write
21:43:38 (KST) lone syncer: 36725 syncs in 6.0 s, 8.2 ms and over 191; device: 36766 flushes, 158 us a flush, 12322 us a write
21:44:45 (KST) lone syncer: 37671 syncs in 6.0 s, 8.2 ms and over 118; device: 37701 flushes, 152 us a flush, 11332 us a write
21:45:50 (KST) lone syncer: 35377 syncs in 6.0 s, 8.2 ms and over 244; device: 35408 flushes, 164 us a flush, 5950 us a write
21:48:36 (KST) lone syncer: 54283 syncs in 6.0 s, 8.2 ms and over 148; device: 54323 flushes, 105 us a flush, 256 us a write
21:49:47 (KST) lone syncer: 45734 syncs in 6.0 s, 8.2 ms and over 111; device: 45764 flushes, 124 us a flush, 4217 us a write
21:51:50 (KST) lone syncer: 42815 syncs in 6.0 s, 8.2 ms and over 116; device: 42846 flushes, 134 us a flush, 2591 us a write
21:52:52 (KST) lone syncer: 43436 syncs in 6.0 s, 8.2 ms and over 171; device: 43465 flushes, 133 us a flush, 6835 us a write
21:53:54 (KST) lone syncer: 61230 syncs in 6.0 s, 8.2 ms and over 58; device: 61253 flushes, 92 us a flush, 1113 us a write
21:55:01 (KST) lone syncer: 35000 syncs in 6.0 s, 8.2 ms and over 241; device: 35033 flushes, 166 us a flush, 7151 us a write
```

## What this run does not say

- Whether the counter costs a 4-core statement about 3 % of its server
  CPU, more, or nothing. Estimate: eight or more plain runs an arm read a
  3 % difference at two standard errors (basis: the standard deviation of
  A's four plain runs is 3.8 % and of B's 1.2 %; confidence: low, four
  runs an arm, one of them the cell above).
- Whether the layout is the cause: an arm that moves `high_lsn_` off the
  line of the sync ring's `head_` (beside `busy_`, or the ring aligned to
  a line) against B would say. It is a build input, so it owes the suite.
- Anything at 8 cores, at `strict` or `relaxed`, or over a window longer
  than 30 s.
- The cost of reading the views: no cell read `sys.commit_wait_spans`
  more than once a second, from the sampler, in both arms.

## Insight

A two-pair A/B on this host can agree with itself to 0.4 % and still not
have its floor: the next two runs of one binary moved 8 %, one of them
for a cause the span counters themselves show (a flush waited out by a
`yield` loop behind a 262 ms device write, 29 µs a commit in the loop). Server
CPU an operation at one core is steady to 1 µs across this file's runs
and reads a cost down to about 1 %; at 4 cores the same figure carries
the contention of the moment and needs many pairs, or a look at each
cell's own counters, before a 3 % difference is the binary's. And a
statistic that grows a shared structure can cost through where its words
land, not through what its code does: the diff adds no instruction to a
statement and may still have moved a hot word onto a line every commit
reads.
