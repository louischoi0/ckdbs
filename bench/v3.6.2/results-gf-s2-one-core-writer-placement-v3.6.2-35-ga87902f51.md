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

| cell | arm | cores, durability | rate | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | `app.lock_wait` an operation | `sched.run_queue` an operation | `commit.wal_flush` an operation | failed | checks | server alive at return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | A | 1 cores, `group` | 3,003 tps | 2,479 µs | 762 µs | 3,241 µs | 0.12 ms | 3.21 ms | 8.50 ms | 22.77 ms | 35.90 ms | 509.75 ms | 217 µs | 1,427 µs | 2,629 µs | 3,515 µs | 0 failed | 5 of 5 | yes |
| c1w-arm1 | arm | 1 cores, `group` | 2,201 tps | 163 µs | 354 µs | 517 µs | 0.15 ms | 4.26 ms | 12.33 ms | 33.83 ms | 59.37 ms | 170.23 ms | 233 µs | 2,761 µs | 3,180 µs | 892 µs | 0 failed | 5 of 5 | yes |
| c1-a1 | A | 1 cores, `group` | 3,054 tps | 3,416 µs | 4,125 µs | 7,541 µs | 0.65 ms | 6.60 ms | 7.67 ms | 17.24 ms | 27.14 ms | 436.35 ms | 211 µs | 349 µs | 1,126 µs | 7,360 µs | 0 failed | 5 of 5 | yes |
| c1-arm1 | arm | 1 cores, `group` | 2,307 tps | 1,021 µs | 1,355 µs | 2,376 µs | 0.38 ms | 5.31 ms | 10.79 ms | 32.37 ms | 54.19 ms | 224.60 ms | 233 µs | 2,083 µs | 2,706 µs | 2,667 µs | 0 failed | 5 of 5 | yes |
| c1w-arm2 | arm | 1 cores, `group` | 2,941 tps | 1,747 µs | 637 µs | 2,384 µs | 0.18 ms | 3.48 ms | 9.36 ms | 26.35 ms | 41.43 ms | 148.63 ms | 223 µs | 1,722 µs | 2,751 µs | 2,266 µs | 0 failed | 5 of 5 | yes |
| c1w-a2 | A | 1 cores, `group` | 2,716 tps | 4,107 µs | 1,669 µs | 5,776 µs | 0.25 ms | 3.34 ms | 8.86 ms | 23.77 ms | 43.76 ms | 1084.85 ms | 218 µs | 1,347 µs | 2,559 µs | 4,871 µs | 0 failed | 5 of 5 | yes |
| c1-arm2 | arm | 1 cores, `group` | 2,739 tps | 1,600 µs | 2,690 µs | 4,290 µs | 0.32 ms | 6.45 ms | 8.04 ms | 28.75 ms | 47.47 ms | 175.07 ms | 224 µs | 1,200 µs | 1,902 µs | 4,583 µs | 0 failed | 5 of 5 | yes |
| c1-a2 | A | 1 cores, `group` | 2,739 tps | 4,023 µs | 4,537 µs | 8,560 µs | 0.23 ms | 6.64 ms | 7.74 ms | 20.87 ms | 40.73 ms | 637.48 ms | 212 µs | 341 µs | 1,132 µs | 8,597 µs | 0 failed | 5 of 5 | yes |
| c1w-a3 | A | 1 cores, `group` | 2,867 tps | 3,307 µs | 1,089 µs | 4,395 µs | 0.21 ms | 3.29 ms | 8.90 ms | 22.67 ms | 39.22 ms | 462.71 ms | 217 µs | 1,367 µs | 2,542 µs | 4,268 µs | 0 failed | 5 of 5 | yes |
| c1w-arm3 | arm | 1 cores, `group` | 2,355 tps | 179 µs | 337 µs | 517 µs | 0.48 ms | 3.98 ms | 11.52 ms | 31.79 ms | 53.30 ms | 185.95 ms | 231 µs | 2,573 µs | 3,129 µs | 864 µs | 0 failed | 5 of 5 | yes |
| c1-a3 | A | 1 cores, `group` | 3,058 tps | 3,076 µs | 4,187 µs | 7,263 µs | 0.44 ms | 6.58 ms | 7.67 ms | 17.74 ms | 28.77 ms | 454.16 ms | 211 µs | 371 µs | 1,132 µs | 7,293 µs | 0 failed | 5 of 5 | yes |
| c1-arm3 | arm | 1 cores, `group` | 2,610 tps | 1,483 µs | 2,411 µs | 3,894 µs | 0.15 ms | 6.25 ms | 8.82 ms | 29.58 ms | 46.65 ms | 209.77 ms | 225 µs | 1,536 µs | 2,146 µs | 3,892 µs | 0 failed | 5 of 5 | yes |

## The log's syncs, the rolls and the bodies

| cell | arm | parked commits | log syncs | a log sync, mean | inline on the reactor (`contention_syncs_inline`) | the writer's (`contention_syncs_writer`) | of 8.2 to 16.4 ms | of 16.4 to 262 ms | of 262 ms and over | rolls | segments removed (`wal_segments_removed`), each reclaim's count | bodies noted in the window: pooled, built | a built body's build, each | a device write, mean | a cache flush, mean | flushes waited out a commit (`contention_wal_flush_wait_out_us`) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | A | 2,861/s | 40,110 syncs | 382 µs | 628 syncs | 39,472 syncs | 506 syncs | 36 syncs | 6 syncs | 9 rolls | 8 removed: steps of 2, 1, 2, 1, 2 | not noted (A) | - | 3,728 µs | 290 µs | 0 µs |
| c1w-arm1 | arm | 2,039/s | 38,583 syncs | 349 µs | 3,867 syncs | 34,712 syncs | 570 syncs | 13 syncs | 0 syncs | 6 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 6 pooled, 0 built | - | 1,169 µs | 324 µs | 0 µs |
| c1-a1 | A | 2,962/s | 5,803 syncs | 4,651 µs | 88 syncs | 5,706 syncs | 312 syncs | 37 syncs | 9 syncs | 8 rolls | 10 removed: steps of 2, 2, 2, 1, 2, 1 | not noted (A) | - | 21,808 µs | 749 µs | 0 µs |
| c1-arm1 | arm | 2,296/s | 39,865 syncs | 674 µs | 146 syncs | 39,710 syncs | 657 syncs | 13 syncs | 0 syncs | 7 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 6 pooled, 0 built | - | 1,468 µs | 319 µs | 0 µs |
| c1w-arm2 | arm | 2,743/s | 37,788 syncs | 388 µs | 4,351 syncs | 33,432 syncs | 613 syncs | 23 syncs | 0 syncs | 7 rolls | 8 removed: steps of 2, 2, 1, 2, 1 | 8 pooled, 0 built | - | 2,289 µs | 342 µs | 0 µs |
| c1w-a2 | A | 2,406/s | 27,833 syncs | 663 µs | 160 syncs | 27,668 syncs | 643 syncs | 47 syncs | 10 syncs | 7 rolls | 10 removed: steps of 2, 2, 1, 2, 1, 2 | not noted (A) | - | 7,461 µs | 455 µs | 0 µs |
| c1-arm2 | arm | 2,720/s | 26,229 syncs | 1,025 µs | 106 syncs | 26,112 syncs | 570 syncs | 22 syncs | 0 syncs | 8 rolls | 7 removed: steps of 2, 1, 1, 2, 1 | 7 pooled, 0 built | - | 2,513 µs | 354 µs | 0 µs |
| c1-a2 | A | 2,723/s | 5,291 syncs | 5,074 µs | 52 syncs | 5,232 syncs | 302 syncs | 70 syncs | 6 syncs | 7 rolls | 7 removed: steps of 1, 2, 1, 2, 1 | not noted (A) | - | 20,653 µs | 1,068 µs | 0 µs |
| c1w-a3 | A | 2,664/s | 32,467 syncs | 540 µs | 329 syncs | 32,130 syncs | 616 syncs | 43 syncs | 7 syncs | 8 rolls | 7 removed: steps of 2, 1, 1, 2, 1 | not noted (A) | - | 8,075 µs | 398 µs | 0 µs |
| c1w-arm3 | arm | 2,188/s | 41,219 syncs | 330 µs | 107 syncs | 41,103 syncs | 538 syncs | 13 syncs | 0 syncs | 7 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 6 pooled, 0 built | - | 1,031 µs | 299 µs | 0 µs |
| c1-a3 | A | 3,010/s | 6,131 syncs | 4,306 µs | 362 syncs | 5,761 syncs | 356 syncs | 27 syncs | 7 syncs | 8 rolls | 8 removed: steps of 1, 2, 2, 1, 2 | not noted (A) | - | 14,167 µs | 720 µs | 0 µs |
| c1-arm3 | arm | 2,650/s | 27,432 syncs | 842 µs | 7,567 syncs | 19,854 syncs | 392 syncs | 15 syncs | 0 syncs | 8 rolls | 7 removed: steps of 2, 1, 1, 1, 2 | 7 pooled, 0 built | - | 2,315 µs | 312 µs | 0 µs |

## The A/A spread a group

| group | A runs | rate | the two spans | p99 | server CPU an operation |
|---|---|---|---|---|---|
| c1w | 3 runs | 10.6 % | 78.2 % | 21.9 % | 0.8 % |
| c1 | 3 runs | 11.6 % | 17.9 % | 50.1 % | 0.6 % |

## Each arm against the group's A runs

| group | arm | rate | change | the two spans | change | p50 | p99 | change | max | server CPU an operation | change | `app.lock_wait` | `sched.run_queue` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w | A, mean of 3 | 2,862 tps | - | 4,471 µs | - | 8.75 ms | 39.63 ms | - | 510 ms and 1085 ms and 463 ms | 217 µs | - | 1,381 µs | 2,576 µs |
| c1w | arm | 2,201 tps | -23.1 % | 517 µs | -88.4 % | 12.33 ms | 59.37 ms | +49.8 % | 170 ms | 233 µs | +7.1 % | 2,761 µs | 3,180 µs |
| c1w | arm | 2,941 tps | +2.8 % | 2,384 µs | -46.7 % | 9.36 ms | 41.43 ms | +4.5 % | 149 ms | 223 µs | +2.5 % | 1,722 µs | 2,751 µs |
| c1w | arm | 2,355 tps | -17.7 % | 517 µs | -88.4 % | 11.52 ms | 53.30 ms | +34.5 % | 186 ms | 231 µs | +6.3 % | 2,573 µs | 3,129 µs |
| c1 | A, mean of 3 | 2,950 tps | - | 7,788 µs | - | 7.69 ms | 32.21 ms | - | 436 ms and 637 ms and 454 ms | 211 µs | - | 354 µs | 1,130 µs |
| c1 | arm | 2,307 tps | -21.8 % | 2,376 µs | -69.5 % | 10.79 ms | 54.19 ms | +68.2 % | 225 ms | 233 µs | +10.6 % | 2,083 µs | 2,706 µs |
| c1 | arm | 2,739 tps | -7.2 % | 4,290 µs | -44.9 % | 8.04 ms | 47.47 ms | +47.4 % | 175 ms | 224 µs | +6.2 % | 1,200 µs | 1,902 µs |
| c1 | arm | 2,610 tps | -11.5 % | 3,894 µs | -50.0 % | 8.82 ms | 46.65 ms | +44.8 % | 210 ms | 225 µs | +6.7 % | 1,536 µs | 2,146 µs |

## The reading as the script printed it from plan.md's rules

- **Voids** (read apart, not runs of their arm): none.
- **The probes**: 14 before 12 cells, the lowest 10,284 and the highest 56,730 syncs in 6 s. Under 33,000 and waited for (75 s, then probed again): c1-a2 (29,588 syncs in 6 s); c1-arm3 (10,284 syncs in 6 s). Cells run on a device that still read slow: none.
- **`c1` (every thread on CPU 0)**: A 3,054, 2,739, 3,058 tps (3 runs; lowest 2,739; A/A spread 11.6 %), so the line is 2,420 tps. The arm 2,307, 2,739, 2,610 tps (3 runs; 1 of 3 runs under the line). The arm's mean against A's mean: -13.5 %; the arm's highest against A's lowest: +0.0 %.
- **`c1w` (the writer on CPU 1)**: A 3,003, 2,716, 2,867 tps (3 runs; lowest 2,716; A/A spread 10.6 %), so the line is 2,429 tps. The arm 2,201, 2,941, 2,355 tps (3 runs; 2 of 3 runs under the line). The arm's mean against A's mean: -12.7 %; the arm's highest against A's lowest: +8.3 %.
- **The control**: the arm's one-core fall is mixed in `c1`.
- **H1b by plan.md's rules: not determined - the control's fall is mixed.** The order's clause read without the control (the arm under A's lowest `c1w` run by more than that group's spread) holds for some arm runs and not for others.

## Waits

`sys.ash` at 10 Hz over the timed window and eqbench's exact
`sys.wait_stats` deltas over the mix; `c1w-a3`, `c1w-arm3`, `c1-a3` and
`c1-arm3` are the last runs.

| cell | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush` | `sched.run_queue` | `app.lock_wait` |
|---|---|---|---|---|---|---|---|---|
| c1w-a1 | 28 s | 8,860 samples (33 late) | CPU 56 %, Commit 29 %, Application 15 %, System I/O 0 % | cpu.on_cpu 56 %, commit.wal_flush 29 %, app.lock_wait 15 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 29 % | 3,515 µs | 2,629 µs | 1,427 µs |
| c1w-arm1 | 28 s | 8,914 samples (63 late) | CPU 73 %, Application 19 %, Commit 7 %, System I/O 0 % | cpu.on_cpu 73 %, app.lock_wait 19 %, commit.wal_flush 7 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 7 % | 892 µs | 3,180 µs | 2,761 µs |
| c1-a1 | 28 s | 8,859 samples (33 late) | Commit 71 %, CPU 24 %, Application 4 %, System I/O 1 % | commit.wal_flush 71 %, cpu.on_cpu 24 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 71 % | 7,360 µs | 1,126 µs | 349 µs |
| c1-arm1 | 28 s | 8,930 samples (96 late) | CPU 64 %, Commit 20 %, Application 15 %, System I/O 0 % | cpu.on_cpu 64 %, commit.wal_flush 20 %, app.lock_wait 15 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 20 % | 2,667 µs | 2,706 µs | 2,083 µs |
| c1w-arm2 | 28 s | 8,853 samples (0 late) | CPU 61 %, Commit 22 %, Application 16 %, System I/O 0 % | cpu.on_cpu 61 %, commit.wal_flush 22 %, app.lock_wait 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 22 % | 2,266 µs | 2,751 µs | 1,722 µs |
| c1w-a2 | 28 s | 8,870 samples (0 late) | CPU 44 %, Commit 44 %, Application 12 %, System I/O 1 % | cpu.on_cpu 44 %, commit.wal_flush 44 %, app.lock_wait 12 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 44 % | 4,871 µs | 2,559 µs | 1,347 µs |
| c1-arm2 | 28 s | 8,880 samples (65 late) | CPU 50 %, Commit 40 %, Application 10 %, System I/O 1 % | cpu.on_cpu 50 %, commit.wal_flush 40 %, app.lock_wait 10 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 40 % | 4,583 µs | 1,902 µs | 1,200 µs |
| c1-a2 | 28 s | 8,893 samples (0 late) | Commit 74 %, CPU 21 %, Application 3 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 21 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 74 % | 8,597 µs | 1,132 µs | 341 µs |
| c1w-a3 | 28 s | 8,895 samples (0 late) | CPU 48 %, Commit 38 %, Application 13 %, System I/O 1 % | cpu.on_cpu 48 %, commit.wal_flush 38 %, app.lock_wait 13 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 38 % | 4,268 µs | 2,542 µs | 1,367 µs |
| c1w-arm3 | 28 s | 8,903 samples (65 late) | CPU 73 %, Application 20 %, Commit 7 %, System I/O 0 % | cpu.on_cpu 73 %, app.lock_wait 20 %, commit.wal_flush 7 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 7 % | 864 µs | 3,129 µs | 2,573 µs |
| c1-a3 | 28 s | 8,866 samples (0 late) | Commit 69 %, CPU 26 %, Application 3 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 26 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 69 % | 7,293 µs | 1,132 µs | 371 µs |
| c1-arm3 | 28 s | 8,883 samples (33 late) | CPU 54 %, Commit 33 %, Application 13 %, System I/O 0 % | cpu.on_cpu 54 %, commit.wal_flush 33 %, app.lock_wait 13 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 33 % | 3,892 µs | 2,146 µs | 1,536 µs |

## The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | 2,861/s | 2,479 µs (72.5 %) | 762 µs (22.3 %) | 3,241 µs | 179 µs (5.2 %) | 55 % | 45 % | 1 % | 3,515 µs | 2,629 µs | 1,427 µs |
| c1w-arm1 | 2,039/s | 163 µs (17.4 %) | 354 µs (37.8 %) | 517 µs | 420 µs (44.8 %) | 69 % | 29 % | 2 % | 892 µs | 3,180 µs | 2,761 µs |
| c1-a1 | 2,962/s | 3,416 µs (44.7 %) | 4,125 µs (54.0 %) | 7,541 µs | 99 µs (1.3 %) | 6 % | 94 % | 0 % | 7,360 µs | 1,126 µs | 349 µs |
| c1-arm1 | 2,296/s | 1,021 µs (38.3 %) | 1,355 µs (50.8 %) | 2,376 µs | 291 µs (10.9 %) | 5 % | 48 % | 48 % | 2,667 µs | 2,706 µs | 2,083 µs |
| c1w-arm2 | 2,743/s | 1,747 µs (67.5 %) | 637 µs (24.6 %) | 2,384 µs | 205 µs (7.9 %) | 56 % | 44 % | 1 % | 2,266 µs | 2,751 µs | 1,722 µs |
| c1w-a2 | 2,406/s | 4,107 µs (69.0 %) | 1,669 µs (28.1 %) | 5,776 µs | 173 µs (2.9 %) | 46 % | 53 % | 1 % | 4,871 µs | 2,559 µs | 1,347 µs |
| c1-arm2 | 2,720/s | 1,600 µs (35.7 %) | 2,690 µs (60.0 %) | 4,290 µs | 193 µs (4.3 %) | 5 % | 71 % | 24 % | 4,583 µs | 1,902 µs | 1,200 µs |
| c1-a2 | 2,723/s | 4,023 µs (46.5 %) | 4,537 µs (52.4 %) | 8,560 µs | 97 µs (1.1 %) | 6 % | 94 % | 0 % | 8,597 µs | 1,132 µs | 341 µs |
| c1w-a3 | 2,664/s | 3,307 µs (72.4 %) | 1,089 µs (23.8 %) | 4,395 µs | 171 µs (3.7 %) | 46 % | 53 % | 1 % | 4,268 µs | 2,542 µs | 1,367 µs |
| c1w-arm3 | 2,188/s | 179 µs (19.3 %) | 337 µs (36.3 %) | 517 µs | 414 µs (44.5 %) | 66 % | 33 % | 2 % | 864 µs | 3,129 µs | 2,573 µs |
| c1-a3 | 3,010/s | 3,076 µs (41.8 %) | 4,187 µs (56.9 %) | 7,263 µs | 97 µs (1.3 %) | 6 % | 93 % | 0 % | 7,293 µs | 1,132 µs | 371 µs |
| c1-arm3 | 2,650/s | 1,483 µs (36.3 %) | 2,411 µs (59.0 %) | 3,894 µs | 192 µs (4.7 %) | 19 % | 62 % | 18 % | 3,892 µs | 2,146 µs | 1,536 µs |

## The server's threads over each window

| cell | window | thread | on a CPU | of the window | waiting for a CPU | timeslices |
|---|---|---|---|---|---|---|
| c1w-a1 | 27 s | kds_server (8 threads) | 17.93 s | 66.4 % | 1.59 s | 23,536 slices |
| c1w-a1 | 27 s | kds-wal-writer (1 threads) | 0.18 s | 0.7 % | 0.03 s | 114,995 slices |
| c1w-arm1 | 27 s | kds_server (8 threads) | 13.71 s | 50.8 % | 0.33 s | 46,355 slices |
| c1w-arm1 | 27 s | kds-wal-writer (1 threads) | 0.18 s | 0.7 % | 0.03 s | 101,620 slices |
| c1-a1 | 27 s | kds_server (8 threads) | 16.91 s | 62.6 % | 2.28 s | 29,684 slices |
| c1-a1 | 27 s | kds-wal-writer (1 threads) | 0.10 s | 0.4 % | 17.13 s | 11,532 slices |
| c1-arm1 | 27 s | kds_server (8 threads) | 14.42 s | 53.4 % | 0.64 s | 50,623 slices |
| c1-arm1 | 27 s | kds-wal-writer (1 threads) | 0.24 s | 0.9 % | 12.50 s | 79,495 slices |
| c1w-arm2 | 27 s | kds_server (8 threads) | 17.68 s | 65.5 % | 1.36 s | 34,531 slices |
| c1w-arm2 | 27 s | kds-wal-writer (1 threads) | 0.18 s | 0.7 % | 0.03 s | 96,728 slices |
| c1w-a2 | 27 s | kds_server (8 threads) | 15.23 s | 56.4 % | 1.82 s | 30,713 slices |
| c1w-a2 | 27 s | kds-wal-writer (1 threads) | 0.14 s | 0.5 % | 0.02 s | 79,145 slices |
| c1-arm2 | 27 s | kds_server (8 threads) | 16.38 s | 60.7 % | 0.98 s | 40,525 slices |
| c1-arm2 | 27 s | kds-wal-writer (1 threads) | 0.19 s | 0.7 % | 15.72 s | 52,297 slices |
| c1-a2 | 27 s | kds_server (8 threads) | 15.54 s | 57.6 % | 2.12 s | 29,430 slices |
| c1-a2 | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 15.72 s | 10,551 slices |
| c1w-a3 | 27 s | kds_server (8 threads) | 16.71 s | 61.9 % | 1.86 s | 27,569 slices |
| c1w-a3 | 27 s | kds-wal-writer (1 threads) | 0.15 s | 0.5 % | 0.02 s | 91,495 slices |
| c1w-arm3 | 27 s | kds_server (8 threads) | 14.62 s | 54.1 % | 0.38 s | 41,665 slices |
| c1w-arm3 | 27 s | kds-wal-writer (1 threads) | 0.21 s | 0.8 % | 0.02 s | 120,389 slices |
| c1-a3 | 27 s | kds_server (8 threads) | 17.15 s | 63.5 % | 2.17 s | 29,403 slices |
| c1-a3 | 27 s | kds-wal-writer (1 threads) | 0.10 s | 0.4 % | 17.42 s | 11,606 slices |
| c1-arm3 | 27 s | kds_server (8 threads) | 16.18 s | 59.9 % | 1.16 s | 55,576 slices |
| c1-arm3 | 27 s | kds-wal-writer (1 threads) | 0.15 s | 0.6 % | 12.96 s | 39,799 slices |

## The reactor's thread

| cell | window | the reactor's thread on a CPU | waiting for a CPU | blocked | blocked, of the window | its timeslices | the next `kds_server` thread on a CPU |
|---|---|---|---|---|---|---|---|
| c1w-a1 | 27 s | 17.82 s | 0.12 s | 9.07 s | 33.6 % | 20,652 slices | 0.05 s |
| c1w-arm1 | 27 s | 13.67 s | 0.01 s | 13.32 s | 49.3 % | 43,496 slices | 0.03 s |
| c1-a1 | 27 s | 16.77 s | 0.26 s | 9.97 s | 36.9 % | 25,637 slices | 0.06 s |
| c1-arm1 | 27 s | 14.37 s | 0.09 s | 12.54 s | 46.4 % | 47,697 slices | 0.03 s |
| c1w-arm2 | 27 s | 17.62 s | 0.06 s | 9.32 s | 34.5 % | 31,251 slices | 0.04 s |
| c1w-a2 | 27 s | 15.11 s | 0.13 s | 11.76 s | 43.5 % | 27,462 slices | 0.05 s |
| c1-arm2 | 27 s | 16.33 s | 0.13 s | 10.54 s | 39.0 % | 37,358 slices | 0.04 s |
| c1-a2 | 27 s | 15.43 s | 0.24 s | 11.34 s | 42.0 % | 26,051 slices | 0.05 s |
| c1w-a3 | 27 s | 16.59 s | 0.14 s | 10.28 s | 38.1 % | 23,960 slices | 0.06 s |
| c1w-arm3 | 27 s | 14.56 s | 0.02 s | 12.42 s | 46.0 % | 38,663 slices | 0.04 s |
| c1-a3 | 27 s | 17.03 s | 0.24 s | 9.73 s | 36.0 % | 25,880 slices | 0.05 s |
| c1-arm3 | 27 s | 16.13 s | 0.12 s | 10.75 s | 39.8 % | 51,661 slices | 0.04 s |

## The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c1w-a1 | CPU 1 | 6.5 ms/s | 1 µs |
| c1w-arm1 | CPU 1 | 6.8 ms/s | 1 µs |
| c1-a1 | CPU 0 | 3.7 ms/s | 2,952 µs |
| c1-arm1 | CPU 0 | 8.8 ms/s | 314 µs |
| c1w-arm2 | CPU 1 | 6.8 ms/s | 1 µs |
| c1w-a2 | CPU 1 | 5.1 ms/s | 1 µs |
| c1-arm2 | CPU 0 | 7.2 ms/s | 599 µs |
| c1-a2 | CPU 0 | 3.4 ms/s | 2,972 µs |
| c1w-a3 | CPU 1 | 5.4 ms/s | 1 µs |
| c1w-arm3 | CPU 1 | 7.9 ms/s | 1 µs |
| c1-a3 | CPU 0 | 3.6 ms/s | 2,842 µs |
| c1-arm3 | CPU 0 | 5.6 ms/s | 472 µs |

## The device

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c1w-a1, its window | 27 s | 3,507 writes/s | 59.17 MiB/s | 3,728 µs | 1,499 flushes/s | 290 µs | 43.4 % of the time | 56.2 % of the time |
| c1w-arm1, its window | 27 s | 3,254 writes/s | 30.91 MiB/s | 1,169 µs | 1,452 flushes/s | 324 µs | 47.1 % of the time | 59.4 % of the time |
| c1-a1, its window | 27 s | 1,088 writes/s | 58.38 MiB/s | 21,808 µs | 236 flushes/s | 749 µs | 17.7 % of the time | 50.8 % of the time |
| c1-arm1, its window | 27 s | 3,399 writes/s | 26.89 MiB/s | 1,468 µs | 1,505 flushes/s | 319 µs | 48.0 % of the time | 54.6 % of the time |
| c1w-arm2, its window | 27 s | 3,296 writes/s | 39.18 MiB/s | 2,289 µs | 1,419 flushes/s | 342 µs | 48.5 % of the time | 55.3 % of the time |
| c1w-a2, its window | 27 s | 2,721 writes/s | 55.25 MiB/s | 7,461 µs | 1,075 flushes/s | 455 µs | 49.0 % of the time | 67.7 % of the time |
| c1-arm2, its window | 27 s | 2,417 writes/s | 31.27 MiB/s | 2,513 µs | 1,002 flushes/s | 354 µs | 35.5 % of the time | 49.0 % of the time |
| c1-a2, its window | 27 s | 982 writes/s | 54.70 MiB/s | 20,653 µs | 212 flushes/s | 1,068 µs | 22.6 % of the time | 56.6 % of the time |
| c1w-a3, its window | 27 s | 3,027 writes/s | 59.60 MiB/s | 8,075 µs | 1,215 flushes/s | 398 µs | 48.3 % of the time | 64.9 % of the time |
| c1w-arm3, its window | 27 s | 3,465 writes/s | 32.68 MiB/s | 1,031 µs | 1,549 flushes/s | 299 µs | 46.4 % of the time | 58.6 % of the time |
| c1-a3, its window | 27 s | 1,003 writes/s | 56.27 MiB/s | 14,167 µs | 245 flushes/s | 720 µs | 17.7 % of the time | 50.1 % of the time |
| c1-arm3, its window | 27 s | 2,475 writes/s | 32.23 MiB/s | 2,315 µs | 1,031 flushes/s | 312 µs | 32.2 % of the time | 47.3 % of the time |

```
00:54:22 (KST) lone syncer: 45310 syncs in 6.0 s, 8.2 ms and over 236; device: 45351 flushes, 126 us a flush, 431 us a write
00:55:27 (KST) lone syncer: 45697 syncs in 6.0 s, 8.2 ms and over 235; device: 45746 flushes, 127 us a flush, 5193 us a write
00:56:28 (KST) lone syncer: 42444 syncs in 6.0 s, 8.2 ms and over 204; device: 42488 flushes, 135 us a flush, 4712 us a write
00:57:30 (KST) lone syncer: 44920 syncs in 6.0 s, 8.2 ms and over 234; device: 44973 flushes, 128 us a flush, 7669 us a write
00:58:31 (KST) lone syncer: 44068 syncs in 6.0 s, 8.2 ms and over 183; device: 44108 flushes, 129 us a flush, 3499 us a write
00:59:31 (KST) lone syncer: 43456 syncs in 6.0 s, 8.2 ms and over 120; device: 43522 flushes, 132 us a flush, 6360 us a write
01:00:34 (KST) lone syncer: 44852 syncs in 6.0 s, 8.2 ms and over 233; device: 44887 flushes, 128 us a flush, 2947 us a write
01:01:34 (KST) lone syncer: 29588 syncs in 6.0 s, 8.2 ms and over 203; device: 29626 flushes, 196 us a flush, 10668 us a write
01:02:56 (KST) lone syncer: 56730 syncs in 6.0 s, 8.2 ms and over 137; device: 56766 flushes, 100 us a flush, 219 us a write
01:04:05 (KST) lone syncer: 43523 syncs in 6.0 s, 8.2 ms and over 88; device: 43574 flushes, 134 us a flush, 11849 us a write
01:05:14 (KST) lone syncer: 43119 syncs in 6.0 s, 8.2 ms and over 184; device: 43141 flushes, 132 us a flush, 7551 us a write
01:06:14 (KST) lone syncer: 45338 syncs in 6.0 s, 8.2 ms and over 233; device: 45368 flushes, 126 us a flush, 6562 us a write
01:07:20 (KST) lone syncer: 10284 syncs in 6.0 s, 8.2 ms and over 372; device: 10319 flushes, 577 us a flush, 74512 us a write
01:08:42 (KST) lone syncer: 40134 syncs in 6.0 s, 8.2 ms and over 124; device: 40163 flushes, 143 us a flush, 6617 us a write
01:09:43 (KST) lone syncer: 45118 syncs in 6.0 s, 8.2 ms and over 147; device: 45147 flushes, 126 us a flush, 8190 us a write
```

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
