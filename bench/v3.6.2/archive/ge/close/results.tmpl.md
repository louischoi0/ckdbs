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

{{table: The pairs, H8 and H8a}}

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

{{table: The cells, in the order they ran}}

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

{{table: Waits}}

`commit.wal_flush` is 62 to 73 % of the sampled states at 4 cores and 72
to 78 % at one, in both binaries alike; `cpu.on_cpu` 20 to 29 % and 18 to
23 %; `app.lock_wait` 6 to 9 % and 3 to 4 %; `sysio.wal_write` 1 % or
under. No class moves between the arms of a pair by more than 3 points,
and the pairs do not agree on a direction.

## The profiled pair

{{table: The profiled pair}}

## The device under each cell, and between cells

{{table: The device's own counters}}

The lone syncer's probe before each cell, and one at the grid's end
(21:45:50 (KST)). It falls through the grid's pass (70,392 to 35,377) and through the
profiled pair (54,283 and 45,734), and not steadily through the last pass
(42,815, 43,436, 61,230 and 35,000):

{{table: The device's state by the lone syncer}}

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
