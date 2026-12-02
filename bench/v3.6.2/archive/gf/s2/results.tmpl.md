# GF-S2: with the WAL writer's thread on a CPU of its own the arm's one-core rate is still 12.7 % under A's on the means (13.5 % with every thread on one CPU); H1b is not determined by its rules, and taking 43 % off the commit's wait by that placement bought the base binary no rate

[benchmark] Measured 2026-12-03, 00:54 to 01:09 (KST), on `wf-gf` at
`a87902f51` (`v3.6.2-35-ga87902f51`) for
`instructions/v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md`
GF-S2, its §5a's H1b. **A** is GF-S1's base binary, built at `8a5b2fb88`
(`git diff 8a5b2fb88 a87902f51` outside `docs/`, `bench/` and
`instructions/` is empty, so it is this commit's code). **The arm** is
GF-S1's spike binary (`gf-s1-spikes` at `36c60e45c`, never merged, GF-R9)
with `KDS_GE_BODY_POOL_DIR` set: GE-S3's arm, which takes each segment's
body by a hard link from a pool made outside the cell and writes no body.
**The arm is no form of a fix** (GF-S1's results file, Stamp). Nothing was
built in this stage and no engine source changed on `wf-gf`.

One pass of 12 cells, all of them one core, `group`, 32 terminals: A and
the arm three runs each in two placements of the WAL writer's thread -
`c1w`, the thread moved to CPU 1 (`cell.sh`'s mode `wcpu`), and `c1`, every
thread of the server on CPU 0 as built. **The device was probed before
every cell** (GF-R8), which GF-S1's pass did not do.

## Stamp

- **Binaries**: not rebuilt. A: `kds_server` sha256 `51f2df5a...`
  (`v3.6.2-33-g8a5b2fb88`); the arm: `90e5140d...`
  (`v3.6.2-34-g36c60e45c`); eqbench `cda601dd...` in every cell
  (`archive/gf/s2/binaries-sha256.txt`, `binaries-describe.txt`; each
  cell's own in its `binaries.txt`). `Release` with frame pointers, GC's
  recipe, as GF-S1 built them.
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6; the load average and the check for a build or test process at
  each cell's start and end are in its `host.txt`. The server on CPU 0; in `c1w` its `kds-wal-writer` thread on
  CPU 1, a P core with no sibling thread (`lscpu`: CPUs 0 to 7 are eight
  cores), placed by `taskset` once the server listens (each cell's
  `wcpu.txt`); the harness and every reader on CPUs 16 to 23
  (`archive/ge/cell.sh`, unmodified).
- **Device**: one physical device, `nvme0n1` under LVM `fedora-root`, xfs;
  the data file and the log in one fresh directory a cell on it, the
  arm's pool (40 bodies of 64 MiB, GF-S1's) on the same file system.
  Before each arm cell the first 64 KiB of every pooled body is zeroed and
  synced, outside the window, as in GF-S1: 40 writes of 64 KiB **after
  the cell's probe**, so an arm cell's probe reads the device before
  those writes and an A cell's reads it as the cell finds it.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), 32 terminals,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a sample a second
  of the span views, `sys.meta` and every thread's schedstat
  (`archive/ge/gesample.py`) and of the block device's row of
  `/proc/diskstats` (`archive/ge/devsample.py`). A table is the mix's
  timed window, deltas between its first and last sample.
- **The pass** (`archive/gf/s2/launchers/s2_run.sh`, `progress`,
  `watchdog`; the rules it is read by were written before any cell ran,
  `archive/gf/s2/plan.md`): three rounds of `c1w` A and arm, `c1` A and
  arm, the order inside a pair turned over in the second round. Before
  every cell the lone syncer's probe (`archive/gf/s1/launchers/s1_probe.sh`,
  GE-S2's `syncbench`, 6 s; under 33,000 syncs: 75 s and again, twice at
  most); a time gate before each cell; a 60 s watchdog (no orphan line).
- **Cut**: nothing of the plan. 12 of 12 cells ran, in 927 s of the 1,260
  allowed.
- **The probes**: 14 before the 12 cells and one at the end. Two read
  under 33,000 syncs in 6 s and were waited for once each: before `c1-a2`
  (29,588, then 56,730) and before `c1-arm3` (10,284, then 40,134). No cell
  ran on a device that read slow.
- **Lock**: the pass under `mlock measure`; **waited 0 s**
  (`lock-waits.txt`).
- **Time**: 927 s of the stage's 1,500 (15.5 of 25 minutes), the pass
  alone (`times.log`); no build. **The suite was not executed in this
  stage**: no build input differs from `a20f3c1cc`, where GE's closing run
  read 5,852 of 5,852.
- **Waits**: every cell ran `ash_interval_ms = 100` and keeps its waits;
  the third run of each arm of each group is its last run. `Waits` below
  has all twelve. **What the sampler does not show**: `sys.ash` never
  shows ON_CPU - its `cpu.on_cpu` rows are RUNNABLE samples, tasks queued
  for a poll, taken between polls (KG-255; `docs/spec/wait-events.md`,
  `cpu.on_cpu` and `sched.run_queue`) - and a statement's wait before its
  frame is read is booked nowhere (KG-502).
- **Every cell**: 0 failed transactions, 5 of 5 checks, the server alive
  at return; every `c1w` cell's `wcpu.txt` shows the writer's thread moved
  from CPU 0 to CPU 1; no arm cell built a body in its window.

## What was found

"The two spans" are `w3_sync_wait` + `w4_sync` a commit. A group's A/A
spread is (max - min) / min over its three A runs; its line is the lowest
A run less the spread.

1. **H1b is not determined by the rules written before the pass.** H1b
   (the order's §5a): at one core the arm's cost is the hand-off, every
   sync a wake-up of the writer's thread on the reactor's one CPU. In the
   control, `c1`, one arm run of three is under A's line, so by the plan
   there is no fall in this pass for the placement to take away; in `c1w`
   two of three are. The runs, the lines and the verdict as the script
   printed them: "The reading as the script printed it" below.
2. **Beside the rules: the placement did what it was meant to, and the
   arm's deficit on the means did not move.** With the writer on CPU 1 its
   wait for a CPU went from 12.5 to 17.4 s of a 27 s window to 0.02 to
   0.03 s in both arms (314 to 2,972 µs a log sync to 1 µs). The arm's
   mean rate against A's mean is **-12.7 % in `c1w` and -13.5 % in `c1`**.
   So the writer's share of the reactor's CPU is not what the mean
   deficit follows. This is evidence against H1b and not its refutation:
   the rule is a test of runs, and the runs are on both sides of the
   line.
3. **The arm's one-core rate fell into two bands in this pass, in both
   placements**: 2,201, 2,307 and 2,355 tps (`c1w-arm1`, `c1-arm1`,
   `c1w-arm3`) and 2,610, 2,739 and 2,941 tps (`c1-arm3`, `c1-arm2`,
   `c1w-arm2`); A's six runs lie in 2,716 to 3,058 tps. The three low
   cells against the three high ones:
   - the two spans 517 to 2,376 µs against 2,384 to 4,290 µs - **the low
     cells are the ones whose commits waited least**;
   - `app.lock_wait` 2,083 to 2,761 µs an operation against 1,200 to
     1,722 µs, `sched.run_queue` 2,706 to 3,180 µs against 1,902 to
     2,751 µs, the p50 10.8 to 12.3 ms against 8.0 to 9.4 ms;
   - ASH: 64 to 73 % of the samples RUNNABLE (its `cpu.on_cpu` rows,
     which are tasks queued for a poll and not tasks on a CPU, KG-255)
     against 50 to 61 %, while **the server's threads were on a CPU for
     50.8 to 54.1 % of the window against 59.9 to 65.5 %**: sessions
     sampled ready more often, and the process on a CPU less;
   - **the reactor's thread blocked for 12.42 to 13.32 s of the 27 s
     (46.0 to 49.3 %) against 9.32 to 10.75 s (34.5 to 39.8 %)**, and in
     A's six cells 9.07 to 11.76 s (33.6 to 43.5 %) ("The reactor's
     thread" below: the window less its time on a CPU and its wait for
     one);
   - a device write 1,031 to 1,468 µs on the mean against 2,289 to
     2,513 µs.
   What puts a cell in one band is not read. It is not the placement (two
   low cells are `c1w`, one `c1`), not the inline syncs (3,867, 146 and
   107 in the low cells; 7,567, 106 and 4,351 in the high ones), not a
   slow device (the last probe before each of those six read 40,134 to
   45,697), and not the cell run before it (an A cell before all three
   low cells and before two of the three high ones).
4. **In A, the placement took 43 % off the two spans and nothing came of
   it in the rate.** `c1` A: 7,263 to 8,560 µs (mean 7,788 µs) at 2,950
   tps on the mean; `c1w` A: 3,241 to 5,776 µs (mean 4,471 µs) at 2,862
   tps. Every `c1w` A run's spans are under every `c1` A run's; the rates
   overlap. With the writer on its own CPU the log was synced 27,833 to
   40,110 times a window at 382 to 663 µs a sync, against 5,291 to 6,131
   times at 4.3 to 5.1 ms, and the time a commit no longer waited
   reappeared as `app.lock_wait` (354 to 1,381 µs an operation on the
   means) and `sched.run_queue` (1,130 to 2,576 µs).
5. **The arm took the 262 ms class off in every cell** (0 syncs against 6
   to 10 a window in A) **and the longest transaction with it** (149 to
   225 ms against 436 to 1,085 ms), as in GE-S3 and GF-S1.
6. **`contention_wal_flush_wait_out_us` reads 0 µs a commit in all twelve
   cells**: KG-511's wait-out is not a one-core cost.

**[hypothesis] H1c, formed from item 3; its one written test read, and
not refuted by it**: in the arm's low band the reactor's thread is
blocked off its CPU while sessions are ready - 10.6 ms an operation
RUNNABLE by ASH in `c1w-arm1` against 2.5 ms in `c1-a1`, at 233 µs and
211 µs of server CPU an operation. **Refuted if** the reactor's blocked
time in a low-band arm cell is no larger than in an A cell. Read from
each cell's archived schedstat samples (`s2_reactor.py`): 12.42, 12.54
and 13.32 s in the three low-band cells against 9.07 to 11.76 s in A's
six, so the clause does not hold and H1c stands, **on three cells and by
0.66 s of 27 at the nearest pair** (`c1w-arm3` against `c1w-a2`).
**What this does not read**: where the thread sleeps - in its poll with
no session ready (a queue of lock waiters behind one commit would read
so, and ASH, sampled only between polls, would not see it), or in a
call that blocks while sessions are ready. That needs the scheduler's
tracepoints or off-CPU stacks, and on this host `perf_event_paranoid` is
1 and `/sys/kernel/tracing` is root's; `strace` on the reactor would
move what it measures. Not run.

## The cells

{{table: A cell a row, in the order run}}

## The log's syncs, the rolls and the bodies

{{table: The log's syncs, the rolls and the bodies}}

## The A/A spread a group

{{table: The A/A spread a group}}

## Each arm against the group's A runs

{{table: Each arm against the group's A runs}}

## The reading as the script printed it from plan.md's rules

{{table: The reading of H1b, by plan.md's rules}}

## Waits

`sys.ash` at 10 Hz over the timed window and eqbench's exact
`sys.wait_stats` deltas over the mix; `c1w-a3`, `c1w-arm3`, `c1-a3` and
`c1-arm3` are the last runs.

{{table: Waits (s1_waits.py}}

## The wait by span

{{table: The wait by span}}

## The server's threads over each window

{{table: The server's threads over each window}}

## The reactor's thread

{{table: The reactor's thread over each window}}

## The writer's thread

{{table: The writer's thread}}

## The device

{{table: The device's own counters over each cell's window}}

{{table: The device's state by the lone syncer}}

## Against the earlier runs of the same shape

One core, `group`, 32 terminals, every thread on CPU 0 (this pass's
`c1`). GE-S3's A is `3ddad5856` and its arm `7b5b8b8f9`
(`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`);
GF-S1's are this pass's binaries
(`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`).
Other passes on other states of the device; a row is context and no
delta across passes is a result.

| pass | A, each run | the arm, each run | the arm's mean against A's mean | the probe |
|---|---|---|---|---|
| GE-S3 | 2,960 tps on the mean of two pairs (2,628 to 2,969 tps over all its passes) | 2,009 tps, 2,371 tps | -26.0 % | before each group |
| GF-S1 | 2,299 tps, 2,690 tps | 1,913 tps | -23.3 % | before each group |
| GF-S2, `c1` | 3,054 tps, 2,739 tps, 3,058 tps | 2,307 tps, 2,739 tps, 2,610 tps | -13.5 % | before every cell |
| GE-S2, the writer on CPU 1 (`c1-t32-wcpu`, the base binary `3ddad5856`, one run; `bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`) | 2,593 tps; the two spans 5,622 µs, `app.lock_wait` 1,352 µs, `sched.run_queue` 2,505 µs | not run | - | none recorded in its file |
| GF-S2, `c1w` (the writer on CPU 1) | 3,003 tps, 2,716 tps, 2,867 tps; the two spans 3,241 µs, 5,776 µs, 4,395 µs | 2,201 tps, 2,941 tps, 2,355 tps | -12.7 % | before every cell |
| GE-S2, the floor (`c1-t32-floor`, the base binary `3ddad5856` with no device under the log, one run; the same file) | **3,947 tps; the two spans 0 µs**, `app.lock_wait` 1,554 µs, `sched.run_queue` 3,039 µs; that pass's A as built: 2,838 tps and 2,628 tps | not run | - | none recorded in its file |

No earlier cell ran the arm with the writer on a CPU of its own. GE-S2's
one base cell of that placement reads as this pass's three do: spans under
the as-built cells', lock and run-queue waits over them, the rate not
higher. **GE-S2's floor is the bound this pass must be read under**: with
the log on tmpfs - no device under it, no durability, and none of the
log's I/O on the data file's device - the two spans read 0 µs and the
same shape ran 39 % over that pass's higher A run. So the log's I/O, the
commit's wait in it, does bound the one-core rate.

The arm's mean is under A's in all three passes, and one arm run of the
six made as built reaches A's lowest run of its own pass (2,739 tps,
this pass).

## What is not established

- **The cause of the arm's one-core deficit.** H1 (the inline sync) was
  not determined at GF-S1 and H1b (the hand-off) is not determined here;
  H1c passed the one test written for it, on three cells, and where the
  reactor's thread sleeps is not read.
- **Where between this pass and GE-S2's floor the rate is bound**: no
  cell here had spans between 517 µs and 0 µs with the rate over A's.
- **Whether the deficit is beyond a spread**: on runs it is mixed in this
  pass in both placements; on means it is 12.7 to 26.0 % in three passes.
- **What puts an arm cell in the low band** (item 3).
- **Anything of 4 or 8 cores, `strict` or `relaxed`**: not run here; the
  order's §5a still owes them to any later measurement of GF.
- **That the spike binary with no switch set equals A** (GF-S1's
  `[assumed]`).

## What this says about the engine

At one core and 32 terminals, shortening the commit's wait in part bought
no rate in this pass. Giving the writer's thread a CPU of its own took
43 % off the two spans in the base binary and the rate stayed where it
was, the time reappearing as lock wait and run-queue wait; taking the
body's build away (the arm, in either placement) took 45 to 88 % off A's
mean spans and left the commits waiting least of all in exactly the
cells that ran slowest. The log's I/O still bounds the rate - GE-S2's
floor, with no device under the log and the spans at 0 µs, ran the shape
at 3,947 tps against 2,838 tps - so between the shortest wait this pass
reached (517 µs, 88 % off) and no wait at all there is a point it did
not reach, and a form that removes part of the wait is not thereby a
gain at one core. In the arm's slow cells the reactor's thread is
blocked for 46 to 49 % of the window and ASH reads 64 to 73 % of its
samples RUNNABLE; no wait event and no CPU time shows where the thread
sleeps.
