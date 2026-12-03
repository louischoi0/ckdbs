# GC-S2: a parked commit's wait by span - scenario 5, `group`, 1 to 16 cores

Measured 2026-12-02 on `wf-gc`, in two passes, for
`instructions/v3.6.0/workorder-gc-commit-wait-outside-the-sync.md` GC-S2:
the first 12:14 to 12:27 (KST) at `2d51e0c86` (`v3.5.3-282-g2d51e0c86`,
GC-S1's commit), the second 12:40 to 12:44 (KST) at `2ea8e01b1`
(`v3.5.3-283-g2ea8e01b1`), which is the first pass's instrument corrected
by what that pass found. **The tables of the result are the second
pass's**; the first pass is kept for what only it holds (its last
sections).

## Stamp

- **Binaries**: `kds_server` built `Release` **with frame pointers** by
  `archive/gc/build.sh` (`-fno-omit-frame-pointer
  -mno-omit-leaf-frame-pointer`), eqbench `release`. First pass
  `kds_server` `69aad958...`, second `b7ed5390...`, eqbench `cda601dd...`
  in both (`archive/gc/s2/binaries-sha256.txt`, `s2b/binaries-sha256.txt`;
  each cell's own in its `binaries.txt`). **No figure here is set beside
  one from a build without frame pointers.**
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6, governor `performance`. **The server is confined to CPUs
  `0..cores-1`, every thread of it** - at one core the WAL writer's thread
  shares CPU 0 with the reactor - and the harness and every reader to CPUs
  16-23 (FN-R7's placement; `archive/gc/cell.sh`).
- **Device**: `/dev/mapper/fedora-root`, xfs; the data file and the log
  share it, one fresh directory a cell under `~/bench-runs/wf-gc/`
  (`df -T` in each cell's `device.txt`). Nothing ran under `/tmp`. Other
  sessions built and tested on the same device and CPUs throughout.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `buffer_pool_frames =
  262144`, `ash_interval_ms = 100`; a sample a second of
  `sys.commit_wait_spans`, `sys.commit_wait_span_histogram`, `sys.meta` and
  every thread's `schedstat` (`archive/gc/gcsample.py`). A table is the
  mix's timed window, deltas between its first and last sample (28
  samples a cell). **One run a cell.**
- **The locks**: the binaries were built under the build lock (72 s and
  36 s, lock wait 0 s) and every cell ran under the measure lock (waits
  0, 2, 0, 0 and 0 s over five holds). **The measure lock did not keep
  the host quiet in the first pass**: another session's `cmake --build
  -j24` (`wf-dy`) started inside its first hold, and the cells `c4-t32`
  and `c8-t32` of that pass ran beside it (load average 21.6; their
  `host.txt` lists the compiler processes). Both were run again in that
  pass (`-r2`) and again in the second. No cell of the second pass lists
  a build or test process at its start or end (load average 2.2 to 3.7).
- **Time**: 108 s of Release builds, 403 s of Debug build and suite for
  the instrument's correction, and 931 s of cells: 24.0 minutes of the
  stage's 25, the milestone at about 60 of its 80 at this stage's end.
- **What was cut from GC-Q3's grid** (GC-Q3a): 32 warehouses (8 here), the
  second round of every cell, the 2-core row, and **every pure-commit
  cell** - one-row autocommit inserts from 1 to 64 clients, and the
  `strict` and `relaxed` cells at 32 clients - for which the tree has no
  driver that fits (`gc-s0-census.md` §2.C.6). Run: 4 and 8 cores at 32
  terminals, 1 core at 32, 4 cores at 8; in the first pass also one
  profiled 4-core cell and one 16-core `relaxed` profiled cell for H6.
  **A figure here is one run of one cell, and not the grid's.**
- **Waits**: every cell is run once and is its own last run; `Waits (last
  run)` below.

## Result

**A parked `group` commit waits through two device syncs and almost
nothing else.** Second pass, four cells, every parked commit booked (none
unattributed):

- **88 to 94 % of the commits waited through exactly two device syncs** -
  one that ended without covering their record, then the one that covered
  it - 6 to 11 % through one, 0 to 2 % through three, none through four or
  more.
- **`w3_sync_wait` is 42.8 to 60.0 % of the wait and `w4_sync` 39.3 to
  56.1 %**: 2.7 to 11.1 ms a commit together.
- **`w1_drain` + `w2_flush` + `w5_resume` is 22 to 112 µs a commit, 0.7 to
  1.1 % of the wait**: the park to a written record takes 2 to 23 µs, the
  durable point to the resumed task 20 to 89 µs.
- **Above one core the WAL writer's thread waits for a CPU 9 to 31 µs a
  sync** (1 % of `w3_sync_wait` or less). **At one core, confined with the
  reactor to one CPU, it waits 2,877 µs a sync it makes** - 66 % of that
  cell's `w3_sync_wait` and half of its 5,739 µs "sync", which is timed
  from the writer's call to its return.

**GC-R1 therefore leaves none of the three candidates**: B and A act on
`w2_flush` (1 to 2 µs a commit, 0.0 to 0.1 % of the wait) and C on
`w1_drain` (0 to 22 µs, 0.0 to 0.2 %). `w5_resume` is not the largest span
(0.6 to 0.9 %), so GC-Q8's stop is not reached.

## Latency and rate

| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 2268 | 0.12 | 1.83 | 4.52 | 35.01 | 136.66 | 1525.74 | 343 | 0 | 5/5 | 2.6 % | 28 | rc 0 65s |
| c8-t32 | 2990 | 0.09 | 1.69 | 3.87 | 20.10 | 63.19 | 672.90 | 575 | 0 | 5/5 | 3.4 % | 28 | rc 0 65s |
| c1-t32 | 2390 | 0.53 | 6.63 | 7.78 | 21.61 | 53.18 | 668.09 | 210 | 0 | 5/5 | 2.5 % | 28 | rc 0 64s |
| c4-t8 | 2452 | 0.08 | 0.42 | 1.07 | 14.34 | 17.84 | 628.67 | 331 | 0 | 5/5 | 2.5 % | 28 | rc 0 65s |

## The wait by span

µs a parked commit over the window; a share, in brackets, is of every
parked commit's time.

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 2337 | 11120 | 6 (0.1 %) | 2 (0.0 %) | 5917 (53.2 %) | 5126 (46.1 %) | 70 (0.6 %) | 0 %, 0, 0.0 % | 29 % | 0 %, 0 % | 2.12 |
| c8-t32 | 2779 | 8548 | 3 (0.0 %) | 1 (0.0 %) | 5131 (60.0 %) | 3358 (39.3 %) | 55 (0.6 %) | 0 %, 0, 0.0 % | 19 % | 0 %, 0 % | 1.64 |
| c1-t32 | 2446 | 10196 | 22 (0.2 %) | 1 (0.0 %) | 4369 (42.8 %) | 5716 (56.1 %) | 89 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.23 |
| c4-t8 | 2309 | 2682 | 0 (0.0 %) | 2 (0.1 %) | 1608 (59.9 %) | 1053 (39.3 %) | 20 (0.7 %) | 0 %, 0, 0.0 % | 6 % | 0 %, 0 % | 1.20 |

`written before drain` is the commits whose record another flush began to
write before their own core's drain reached it: 6 to 29 % above one core,
with `w2_flush` at 1 to 2 µs either way.

## How many device syncs a commit waited through

Of the booked commits not durable at their park: the device syncs that
ended from the park to the durable point, the covering one included.

| cell | commits counted | waited through 1 sync | 2 | 3 | 4 | 5 or more |
|---|---|---|---|---|---|---|
| c4-t32 | 63084 | 6 % | 92 % | 2 % | 0 % | 0 % |
| c8-t32 | 75013 | 7 % | 92 % | 1 % | 0 % | 0 % |
| c1-t32 | 66057 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c4-t8 | 62349 | 11 % | 88 % | 0 % | 0 % | 0 % |

A 2 is a commit for which one sync ended inside its wait without covering
its record. The count does not say whether that sync was in flight at the
park or began just after it; the writer takes its target at each pass's
start (`src/wal/writer.cpp`), so either way the record was written after
that pass took its target. A 1 holds two cases the count does not part: a
commit whose covering sync began after its write, and one whose covering
sync was noted before the park and only its publish was waited for.

## The device, the flush and the roll

| cell | device syncs/s | a sync us (mean; longest in the window, at least) | device writes/s | a write us (mean; longest in the window, at least) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum in the window, longest since the server's start) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 752 | 1324; 1048576 | 15643 | 1; 16384 | 1115 | 4 | 1.9 | 2.1 | 12 | 117837, 42183 | 11505, 638, 454 |
| c8-t32 | 1056 | 905; 524288 | 24409 | 1; 32 | 3413 | 1 | 1.1 | 3.3 | 14 | 99096, 142201 | 8156, 354, 452 |
| c1-t32 | 174 | 5739; 524288 | 9808 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 12 | 30476, 16228 | 10383, 1099, 338 |
| c4-t8 | 1539 | 626; 524288 | 17977 | 1; 1024 | 1151 | 2 | 1.1 | 0.7 | 12 | 37227, 17119 | 2525, 13, 0 |

- A sync's time is from its caller's call to its return: the sync gate's
  wait and, for the writer's thread, its wait for a CPU on the way back are
  inside it.
- **The wait-outs** (a flush that met another thread's write in flight and
  spun): 1,115 to 3,413 a second above one core, 1 to 4 µs each, **1.1 to
  1.9 µs a commit**; the drain's wait on the stream latch 0.7 to 3.3 µs a
  commit. None at one core.
- **The rolls**: 12 to 14 a window; commits a roll overlapped carry under
  0.5 % of the summed wait.

## Fast seconds and slow seconds

A second with 1,000 device syncs or more against one with fewer.
"Syncers' time over wall time" is the syncs' summed time, each from its
caller's call, over the wall time: it counts a sync's wait at the gate, so
it can pass 100 % and is not the device's own busy time.

| cell | seconds of | seconds | commits/s | device syncs/s | a sync us | syncers' time over wall time | commits a releasing sync | wait us a commit | w1 | w2 | w3 | w4 | w5 | w3 over w4 | w3 + w4 over a sync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 1,000 syncs and over | 11 | 3957 | 1507 | 642 | 97 % | 1.85 | 5271 | 7 | 2 | 3182 | 2023 | 57 | 1.57 | 8.1 |
| c4-t32 | under 1,000 syncs | 16 | 1223 | 232 | 4366 | 102 % | 3.15 | 24137 | 5 | 1 | 12003 | 12030 | 98 | 1.00 | 5.5 |
| c8-t32 | 1,000 syncs and over | 15 | 3662 | 1497 | 675 | 101 % | 1.56 | 6330 | 3 | 1 | 4321 | 1957 | 48 | 2.21 | 9.3 |
| c8-t32 | under 1,000 syncs | 12 | 1674 | 506 | 1757 | 89 % | 1.93 | 14615 | 3 | 1 | 7346 | 7190 | 75 | 1.02 | 8.3 |
| c1-t32 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32 | under 1,000 syncs | 27 | 2446 | 174 | 5739 | 100 % | 14.23 | 10196 | 22 | 1 | 4369 | 5716 | 89 | 0.76 | 1.8 |
| c4-t8 | 1,000 syncs and over | 21 | 2659 | 1764 | 530 | 94 % | 1.20 | 2159 | 0 | 2 | 1366 | 772 | 19 | 1.77 | 4.0 |
| c4-t8 | under 1,000 syncs | 6 | 1087 | 754 | 1408 | 106 % | 1.18 | 7163 | 0 | 2 | 3672 | 3462 | 26 | 1.06 | 5.1 |

In the fast seconds a sync is 0.53 to 0.68 ms and a commit waits 4.0 to
9.3 of that mean, with `w1_drain`, `w2_flush` and `w5_resume` at 21 to
66 µs together. A commit waits through two syncs and yet 4 to 9 mean
lengths because the syncs are not alike: see the next table.

## Each span's time by how long it was

Commits (n) and time by bucket group; a bucket's time is estimated at 1.44
times its lower bound and scaled to the span's exact total.

| cell | span | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32 | w3_sync_wait | 51 % of n, 1 % of time | 17 % of n, 7 % of time | 29 % of n, 55 % of time | 4 % of n, 25 % of time | 0 % of n, 12 % of time |
| c4-t32 | w4_sync | 79 % of n, 3 % of time | 11 % of n, 5 % of time | 6 % of n, 14 % of time | 3 % of n, 28 % of time | 0 % of n, 50 % of time |
| c4-t32 | w5_resume | 99 % of n, 82 % of time | 1 % of n, 16 % of time | 0 % of n, 2 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32 | device_sync | 90 % of n, 13 % of time | 5 % of n, 7 % of time | 4 % of n, 32 % of time | 1 % of n, 24 % of time | 0 % of n, 24 % of time |
| c8-t32 | w3_sync_wait | 53 % of n, 1 % of time | 14 % of n, 5 % of time | 31 % of n, 73 % of time | 1 % of n, 11 % of time | 0 % of n, 10 % of time |
| c8-t32 | w4_sync | 86 % of n, 4 % of time | 10 % of n, 5 % of time | 4 % of n, 11 % of time | 1 % of n, 16 % of time | 0 % of n, 63 % of time |
| c8-t32 | w5_resume | 99 % of n, 75 % of time | 1 % of n, 22 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32 | device_sync | 93 % of n, 16 % of time | 4 % of n, 8 % of time | 3 % of n, 36 % of time | 0 % of n, 13 % of time | 0 % of n, 26 % of time |
| c1-t32 | w3_sync_wait | 23 % of n, 1 % of time | 66 % of n, 30 % of time | 10 % of n, 25 % of time | 1 % of n, 15 % of time | 0 % of n, 29 % of time |
| c1-t32 | w4_sync | 1 % of n, 0 % of time | 90 % of n, 47 % of time | 8 % of n, 16 % of time | 2 % of n, 10 % of time | 0 % of n, 27 % of time |
| c1-t32 | w5_resume | 99 % of n, 66 % of time | 1 % of n, 19 % of time | 0 % of n, 14 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32 | device_sync | 1 % of n, 0 % of time | 89 % of n, 49 % of time | 8 % of n, 17 % of time | 2 % of n, 11 % of time | 0 % of n, 23 % of time |
| c4-t8 | w3_sync_wait | 80 % of n, 4 % of time | 12 % of n, 11 % of time | 8 % of n, 59 % of time | 1 % of n, 16 % of time | 0 % of n, 9 % of time |
| c4-t8 | w4_sync | 92 % of n, 13 % of time | 6 % of n, 9 % of time | 2 % of n, 17 % of time | 0 % of n, 21 % of time | 0 % of n, 39 % of time |
| c4-t8 | w5_resume | 100 % of n, 90 % of time | 0 % of n, 7 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | device_sync | 93 % of n, 23 % of time | 5 % of n, 12 % of time | 2 % of n, 31 % of time | 0 % of n, 17 % of time | 0 % of n, 17 % of time |

**2 to 8 % of the device's syncs last 8.2 to 16.4 ms and carry 17 to 36 %
of the syncs' time; under half a percent last 262 ms and over and carry 17
to 26 %.** The commits pile up behind those: 8 to 31 % of the commits have
a `w3_sync_wait` of 8.2 to 16.4 ms, which is 25 to 73 % of that span's
time. The longest device sync inside a window is at least 0.52 to 1.05 s
(the top bucket that gained a count).

## By core

| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |
|---|---|---|---|---|---|---|---|---|
| c4-t32 | 0 | 14665 | 10211 | 6 | 1 | 5307 | 4837 | 60 |
| c4-t32 | 1 | 18106 | 12605 | 8 | 2 | 6715 | 5786 | 94 |
| c4-t32 | 2 | 15765 | 11125 | 7 | 2 | 6324 | 4726 | 67 |
| c4-t32 | 3 | 14561 | 10184 | 6 | 1 | 5099 | 5027 | 51 |
| c8-t32 | 0 | 9481 | 8980 | 3 | 1 | 5315 | 3597 | 64 |
| c8-t32 | 1 | 9566 | 8367 | 3 | 1 | 5080 | 3234 | 48 |
| c8-t32 | 2 | 9240 | 8679 | 3 | 1 | 5322 | 3300 | 53 |
| c8-t32 | 3 | 9671 | 8387 | 3 | 1 | 5141 | 3195 | 46 |
| c8-t32 | 4 | 9837 | 8311 | 3 | 1 | 4723 | 3527 | 56 |
| c8-t32 | 5 | 8899 | 8440 | 3 | 1 | 5271 | 3110 | 56 |
| c8-t32 | 6 | 9114 | 8774 | 3 | 1 | 5154 | 3559 | 57 |
| c8-t32 | 7 | 9221 | 8466 | 3 | 1 | 5068 | 3332 | 62 |
| c1-t32 | 0 | 66057 | 10196 | 22 | 1 | 4369 | 5716 | 89 |
| c4-t8 | 0 | 14702 | 2688 | 0 | 2 | 1589 | 1075 | 22 |
| c4-t8 | 1 | 15760 | 2576 | 0 | 2 | 1530 | 1026 | 17 |
| c4-t8 | 2 | 15651 | 2645 | 0 | 2 | 1552 | 1070 | 21 |
| c4-t8 | 3 | 16248 | 2817 | 0 | 2 | 1753 | 1043 | 19 |

Core 0, which also makes the checkpoint's inline syncs, is not slower for
its own commits than its peers.

## Threads, and the writer's wait for a CPU (H7)

On-CPU time and run-queue wait from `/proc/<pid>/task/<tid>/schedstat`;
the writer's syncs from `contention_syncs_writer`.

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32 | kds_server x11: 82.9 %, 38.8, 19802; kds-wal-writer x1: 0.8 %, 23.0, 1577 | 20280, 8 | 31 | 1 % |
| c8-t32 | kds_server x15: 168.6 %, 33.8, 143016; kds-wal-writer x1: 1.1 %, 9.5, 2232 | 28505, 0 | 9 | 0 % |
| c1-t32 | kds_server x8: 51.1 %, 72.2, 1156; kds-wal-writer x1: 0.3 %, 496.4, 348 | 4659, 27 | 2877 | 66 % |
| c4-t8 | kds_server x11: 79.7 %, 39.6, 36984; kds-wal-writer x1: 1.3 %, 15.7, 3254 | 41554, 2 | 10 | 1 % |
| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32 | 28 | 8734 (0) | Commit 80 %, CPU 15 %, Application 5 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 15 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 26 %, 2: 20 %, 3: 17 % | 11505, 638, 454 |
| c8-t32 | 28 | 8426 (0) | Commit 80 %, CPU 14 %, Application 5 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 14 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 10 %, 1: 10 %, 2: 10 %, 3: 10 %, 4: 11 %, 5: 10 %, 6: 10 %, 7: 10 % | 8156, 354, 452 |
| c1-t32 | 28 | 8929 (30) | Commit 79 %, CPU 17 %, Application 3 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 17 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 79 % | 10383, 1099, 338 |
| c4-t8 | 28 | 2012 (0) | Commit 85 %, CPU 13 %, System I/O 2 % | commit.wal_flush 85 %, cpu.on_cpu 13 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 20 %, 1: 21 %, 2: 21 %, 3: 23 % | 2525, 13, 0 |

At one core the server's eight threads are on one CPU, the writer made
4,659 of the cell's 4,686 syncs (FA's policy hands them to it once a sync
passes 5 ms), and each time it is woken or returns from the device it
waits for the reactor's CPU: 496 ms a second.

## The hypotheses

A share is of `commit.wal_flush`'s summed time in the cell (the order's
§3); second pass unless said.

| | verdict | the figure |
|---|---|---|
| H1, `w2_flush` a large share above one core | **refuted** | at 4 and 8 cores and 32 terminals the wait-outs plus the drain's latch wait are 4.0 and 4.4 µs a commit, under 0.1 % (the bar: a tenth) |
| H2, `w1_drain` grows with the sessions a core | **refuted** | 0 µs at 8 terminals and 6 µs at 32 on 4 cores: it grows, and is 0.1 % (the bar: a tenth) |
| H3, a commit misses the sync in flight and waits for the next | **stands** | `w3_sync_wait` is 0.76 to 1.53 of `w4_sync` (refuted under 0.5); 88 to 94 % of the commits wait through two syncs |
| H4, `w5_resume` a large share on a busy reactor | **refuted** | 55 to 89 µs a commit at 32 terminals, 0.6 to 0.9 % (the bar: a tenth) |
| H5, the roll is in the tail and not in the mean | **stands** | commits a roll overlapped carry under 0.5 % of the summed wait (refuted above a tenth) |
| H6, `stream.cpp`'s wait-out is KG-482's `sched_yield` | **refuted** (first pass) | at 16 cores 99.7 % of the yield's samples are the page latch's wait under `FetchAndPin`; the flush's are 0.03 % of them |
| H7, part of `w3_sync_wait` is the writer waiting for a CPU | **refuted above one core, stands at one** | 9 to 31 µs a sync, 1 % of `w3_sync_wait` or less, at 4 and 8 cores (the bar: a tenth); 2,877 µs a sync, 66 %, at one core on one CPU |

## Which candidates GC-R1 leaves

| candidate | the span it takes off | that span, second pass | spiked? |
|---|---|---|---|
| B, a flush handed over | `w2_flush`'s wait on another's write | 1.1 to 1.9 µs a commit of wait-out; `w2_flush` 1 to 2 µs, 0.0 to 0.1 % | **no** (GC-R1: under a tenth) |
| C, a flush at the park | `w1_drain` | 0 to 22 µs, 0.0 to 0.2 % | **no** |
| A, flushes side by side | `w2_flush` whole | 1 to 2 µs, 0.0 to 0.1 % | **no** |
| (none of the three) `w5_resume` | - | 20 to 89 µs, 0.6 to 0.9 % | not the largest span: GC-Q8's stop is not reached |
| (none of the three) `w3_sync_wait` | - | 1,608 to 5,917 µs, 42.8 to 60.0 % | a device sync that did not cover the record; at one core two thirds of it the writer's wait for a CPU. No candidate of GC acts on it |

## Waits (last run)

Each cell is its own last run. `sys.ash` at 10 Hz over the timed window
(the sampler never shows ON_CPU - CPU reads as RUNNABLE `cpu.on_cpu` - and
never samples `idle.client`), and eqbench's exact `sys.wait_stats` deltas
over the mix beside it, µs an operation. The raw reads are each cell's
`window.json` and `out.json`.

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32 | 28 | 8734 (0) | Commit 80 %, CPU 15 %, Application 5 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 15 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 26 %, 2: 20 %, 3: 17 % | 11505, 638, 454 |
| c8-t32 | 28 | 8426 (0) | Commit 80 %, CPU 14 %, Application 5 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 14 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 10 %, 1: 10 %, 2: 10 %, 3: 10 %, 4: 11 %, 5: 10 %, 6: 10 %, 7: 10 % | 8156, 354, 452 |
| c1-t32 | 28 | 8929 (30) | Commit 79 %, CPU 17 %, Application 3 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 17 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 79 % | 10383, 1099, 338 |
| c4-t8 | 28 | 2012 (0) | Commit 85 %, CPU 13 %, System I/O 2 % | commit.wal_flush 85 %, cpu.on_cpu 13 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 20 %, 1: 21 %, 2: 21 %, 3: 23 % | 2525, 13, 0 |

`commit.wal_flush` is 79 to 85 % of the sampled states, spread evenly over
the cores; `app.lock_wait` 0 to 5 %, `sysio.wal_write` 1 to 2 %.

## The first pass: what only it holds

At `2d51e0c86`, with rings of 256 events.

| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 2994 | 0.10 | 1.80 | 3.97 | 20.59 | 53.83 | 735.51 | 347 | 0 | 5/5 | 3.3 % | 28 | rc 0 73s |
| c8-t32-r2 | 2233 | 0.09 | 2.11 | 5.39 | 31.84 | 120.98 | 1505.53 | 587 | 0 | 5/5 | 2.5 % | 28 | rc 0 72s |
| c1-t32 | 2425 | 0.37 | 6.65 | 7.84 | 21.14 | 47.83 | 706.77 | 210 | 0 | 5/5 | 2.6 % | 28 | rc 0 82s |
| c4-t8 | 1751 | 0.08 | 0.43 | 1.12 | 15.15 | 28.19 | 1413.90 | 342 | 0 | 5/5 | 1.9 % | 28 | rc 0 73s |
| c4-t32-perf | 1981 | 0.11 | 2.22 | 5.52 | 42.65 | 156.72 | 1467.09 | 378 | 0 | 5/5 | 2.2 % | 28 | rc 0 68s |
| c4-t32 | 217 | 1.98 | 25.01 | 56.99 | 323.03 | 2348.86 | 3462.05 | 1015 | 0 | 5/5 | 1.0 % | 28 | rc 0 94s |
| c8-t32 | 1602 | 0.11 | 2.50 | 7.22 | 37.77 | 178.90 | 4455.65 | 561 | 0 | 5/5 | 1.9 % | 28 | rc 0 94s |
| c16-t8-relaxed-perf2 | 4270 | 0.07 | 0.21 | 0.63 | 2.07 | 3.15 | 4225.11 | 670 | 0 | 5/5 | 4.4 % | 28 | rc 0 56s |

`c4-t32-perf` and `c16-t8-relaxed-perf2` ran under `perf record -F 999
--call-graph fp` for 20 of their 30 s; `c4-t32` and `c8-t32` beside
another session's build.

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 2960 | 7228 | 7 (0.1 %) | 2 (0.0 %) | 4887 (58.1 %) | 2257 (26.8 %) | 76 (0.9 %) | 5 %, 25051, 14.1 % | 29 % | 0 %, 0 % | 2.01 |
| c8-t32-r2 | 2133 | 11188 | 3 (0.0 %) | 1 (0.0 %) | 5375 (35.4 %) | 5758 (38.0 %) | 52 (0.3 %) | 17 %, 19667, 26.3 % | 15 % | 0 %, 0 % | 1.60 |
| c1-t32 | 2429 | 10144 | 22 (0.2 %) | 1 (0.0 %) | 4644 (45.8 %) | 5397 (53.2 %) | 81 (0.8 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.20 |
| c4-t8 | 1691 | 3891 | 0 (0.0 %) | 2 (0.0 %) | 2286 (58.8 %) | 1580 (40.6 %) | 23 (0.6 %) | 0 %, 0, 0.0 % | 5 % | 0 %, 0 % | 1.19 |
| c4-t32-perf | 1742 | 13957 | 7 (0.0 %) | 1 (0.0 %) | 6565 (38.5 %) | 7292 (42.7 %) | 92 (0.5 %) | 8 %, 34033, 18.2 % | 27 % | 0 %, 1 % | 2.14 |
| c4-t32 | 210 | 76269 | 96 (0.1 %) | 437 (0.6 %) | 50348 (65.0 %) | 24799 (32.0 %) | 589 (0.8 %) | 0 %, 2203561, 1.5 % | 8 % | 0 %, 0 % | 1.22 |
| c8-t32 | 1681 | 14938 | 2 (0.0 %) | 1 (0.0 %) | 6999 (33.0 %) | 7883 (37.2 %) | 53 (0.2 %) | 19 %, 26430, 29.6 % | 14 % | 0 %, 0 % | 1.67 |

- **The instrument lost the long waits.** 5 to 19 % of the commits at 32
  terminals above one core booked no span, and they carry 14 to 30 % of
  the time (a mean 20 to 34 ms each): the log makes 12,000 to 21,000
  device writes a second, so 256 write events are written over in 12 to
  21 ms, and a commit that waited longer lost the event of its own write.
  The second pass's rings hold 16,384 events (0.7 to 1.7 s at the second
  pass's 9,808 to 24,409 device writes a second; corrected at the close
  from "0.7 to 1.1 s") and booked every commit.
- **Beside a build** (`c4-t32`: load average 21.6): the wait is 76 ms a
  commit, the server's threads wait for a CPU 1.7 s a second between them,
  `w2_flush` is 437 µs, `w5_resume` 589 µs and the writer's run-queue wait
  615 µs a sync - and the three engine spans are still 1.5 % of the time,
  `w3_sync_wait` 65 % and `w4_sync` 32 %. The sizes change by ten under
  load; the shares do not.

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32-r2 | kds_server x11: 106.7 %, 45.9, 30122; kds-wal-writer x1: 1.0 %, 25.3, 2102 | 26870, 0 | 25 | 1 % |
| c8-t32-r2 | kds_server x15: 130.3 %, 28.9, 118225; kds-wal-writer x1: 0.8 %, 5.8, 1427 | 18174, 0 | 9 | 0 % |
| c1-t32 | kds_server x8: 50.9 %, 71.7, 1200; kds-wal-writer x1: 0.3 %, 489.4, 345 | 4622, 30 | 2859 | 62 % |
| c4-t8 | kds_server x11: 60.1 %, 32.3, 29566; kds-wal-writer x1: 1.0 %, 10.5, 2488 | 31666, 2 | 9 | 0 % |
| c4-t32-perf | kds_server x11: 67.3 %, 35.4, 20162; kds-wal-writer x1: 0.7 %, 12.9, 1157 | 14736, 0 | 24 | 0 % |
| c4-t32 | kds_server x11: 22.0 %, 1717.6, 17323; kds-wal-writer x1: 0.8 %, 133.6, 551 | 5874, 0 | 615 | 1 % |
| c8-t32 | kds_server x15: 97.6 %, 29.2, 85368; kds-wal-writer x1: 0.6 %, 3.6, 962 | 12213, 0 | 8 | 0 % |
| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-r2 | 28 | 8682 (25) | Commit 79 %, CPU 16 %, Application 5 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 16 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 19 %, 1: 21 %, 2: 18 %, 3: 21 % | 7876, 663, 468 |
| c8-t32-r2 | 28 | 8703 (0) | Commit 87 %, CPU 9 %, Application 3 %, System I/O 2 % | commit.wal_flush 87 %, cpu.on_cpu 9 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 11 %, 1: 11 %, 2: 9 %, 3: 11 %, 4: 12 %, 5: 11 %, 6: 11 %, 7: 11 % | 11888, 322, 419 |
| c1-t32 | 28 | 8910 (0) | Commit 74 %, CPU 21 %, Application 4 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 21 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 74 % | 10187, 1096, 336 |
| c4-t8 | 28 | 2106 (0) | Commit 89 %, CPU 9 %, System I/O 2 % | commit.wal_flush 89 %, cpu.on_cpu 9 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 23 %, 1: 20 %, 2: 23 %, 3: 23 % | 3779, 18, 0 |
| c4-t32-perf | 28 | 8844 (27) | Commit 85 %, CPU 11 %, Application 3 %, System I/O 1 % | commit.wal_flush 85 %, cpu.on_cpu 11 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 24 %, 1: 19 %, 2: 24 %, 3: 17 % | 13352, 667, 503 |
| c4-t32 | 28 | 8191 (109) | Commit 57 %, CPU 30 %, Application 13 %, System I/O 1 % | commit.wal_flush 57 %, cpu.on_cpu 30 %, app.lock_wait 13 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 24 %, 1: 10 %, 2: 12 %, 3: 10 % | 79837, 7115, 15776 |
| c8-t32 | 28 | 8816 (10) | Commit 90 %, CPU 7 %, Application 2 %, System I/O 2 % | commit.wal_flush 90 %, cpu.on_cpu 7 %, app.lock_wait 2 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 12 %, 1: 11 %, 2: 12 %, 3: 11 %, 4: 11 %, 5: 13 %, 6: 10 %, 7: 10 % | 17733, 288, 380 |
| c16-t8-relaxed-perf2 | 28 | 512 (20) | CPU 55 %, System I/O 45 % | cpu.on_cpu 55 %, sysio.wal_write 31 %, sysio.checkpoint 10 %, sysio.wal_roll 4 % |  | 0, 3, 0 |

### The yield (H6)

`c4-t32-perf`, 4 cores, `group`: no symbol named for a yield reaches 0.3 %
of the server's cycles (`archive/gc/s2/c4-t32-perf/perf.self.txt`), and
the stream's own counter gives 819 wait-outs a second of 2 µs.

`c16-t8-relaxed-perf2`, 16 cores, 8 terminals, `relaxed` - KG-482's cell
shape - by `archive/gc/perfyield.py` over `perf script`'s call chains:

```
samples 70386; with a sched_yield frame 11151 (15.84 %)
  thread kds_server: 11151 (15.84 %)
| thread | nearest engine frame above the yield | its caller | samples | share of all samples |
|---|---|---|---|---|
| kds_server | `kds::storage::DevicePageStore::PinFrameAndRelease` | `kds::storage::DevicePageStore::FetchAndPin` | 11112 | 15.79 % |
| kds_server | `kds::storage::DevicePageStore::WriteBack` | `kds::storage::DevicePageStore::StageWriteBack` | 33 | 0.05 % |
| kds_server | `kds::wal::WalStream::Flush` | `kds::wal::WalManager::RequestSyncNowMaybeTried` | 3 | 0.00 % |
| kds_server | `kds::storage::DirtyTableCollector::Advance` | `kds::wal::Checkpointer::CollectSliced` | 2 | 0.00 % |
| kds_server | `no engine frame` | `` | 1 | 0.00 % |
```

**15.8 % of the server's samples are under a `sched_yield`, and 99.7 % of
those are called from `DevicePageStore::PinFrameAndRelease` under
`FetchAndPin`**: the page latch's wait, which spins and then yields
(`include/kds/storage/page_latch.hpp:163`, the only yield that frame
reaches, through `AcquirePageLatch`). The log's flush holds 3 of 11,151.

### Waits (last run), first pass

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-r2 | 28 | 8682 (25) | Commit 79 %, CPU 16 %, Application 5 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 16 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 19 %, 1: 21 %, 2: 18 %, 3: 21 % | 7876, 663, 468 |
| c8-t32-r2 | 28 | 8703 (0) | Commit 87 %, CPU 9 %, Application 3 %, System I/O 2 % | commit.wal_flush 87 %, cpu.on_cpu 9 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 11 %, 1: 11 %, 2: 9 %, 3: 11 %, 4: 12 %, 5: 11 %, 6: 11 %, 7: 11 % | 11888, 322, 419 |
| c1-t32 | 28 | 8910 (0) | Commit 74 %, CPU 21 %, Application 4 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 21 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 74 % | 10187, 1096, 336 |
| c4-t8 | 28 | 2106 (0) | Commit 89 %, CPU 9 %, System I/O 2 % | commit.wal_flush 89 %, cpu.on_cpu 9 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 23 %, 1: 20 %, 2: 23 %, 3: 23 % | 3779, 18, 0 |
| c4-t32-perf | 28 | 8844 (27) | Commit 85 %, CPU 11 %, Application 3 %, System I/O 1 % | commit.wal_flush 85 %, cpu.on_cpu 11 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 24 %, 1: 19 %, 2: 24 %, 3: 17 % | 13352, 667, 503 |
| c4-t32 | 28 | 8191 (109) | Commit 57 %, CPU 30 %, Application 13 %, System I/O 1 % | commit.wal_flush 57 %, cpu.on_cpu 30 %, app.lock_wait 13 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 24 %, 1: 10 %, 2: 12 %, 3: 10 % | 79837, 7115, 15776 |
| c8-t32 | 28 | 8816 (10) | Commit 90 %, CPU 7 %, Application 2 %, System I/O 2 % | commit.wal_flush 90 %, cpu.on_cpu 7 %, app.lock_wait 2 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 12 %, 1: 11 %, 2: 12 %, 3: 11 %, 4: 11 %, 5: 13 %, 6: 10 %, 7: 10 % | 17733, 288, 380 |
| c16-t8-relaxed-perf2 | 28 | 512 (20) | CPU 55 %, System I/O 45 % | cpu.on_cpu 55 %, sysio.wal_write 31 %, sysio.checkpoint 10 %, sysio.wal_roll 4 % |  | 0, 3, 0 |

## Against FN's cells of the same shapes

No delta is drawn. FN-S2 and FN-S3 ran these shapes at `0868f4032` with
binaries built without frame pointers and on another day's device: 4
cores, 8 warehouses, 32 terminals 3,972 and 4,656 tps (here 2,268 and
2,994); 8 terminals 3,868 (here 2,452 and 1,751); 8 cores, 32 terminals
4,032 and 2,698 (here 2,990 and 2,233). Two runs of one shape here differ
by 32 to 40 %; the spans' shares, and not the rates, are this file's
reading.

## What it means for the engine

- **The commit path's own machinery is not where the wait is.** No change
  to who flushes, when, or how many flush at once can take off more than
  about 1 % of a parked commit's wait at 1, 4 or 8 cores.
- **A commit waits on the log's device twice**, because a sync is nearly
  always running when its record is written and that sync cannot cover
  it. What would shorten the wait is a shorter or a rarer long sync - what
  a sync has to write, what else the device is doing when it is asked -
  and at one core a writer that does not wait for the reactor's CPU. None
  of it is one of GC's three, and the order's §7 puts the first outside
  GC.
- **KG-482's yield is the page latch**, not the log: at 16 cores a sixth of
  the server's cycles are under a yield in the page store's pin path, on
  the rows scenario 5's terminals share.
