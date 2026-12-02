# GE-S2: the commit's two syncs - what makes a log sync long, the floor with no device under the log, and which candidates are left

Measured 2026-12-02, 19:31 to 19:58 (KST), on `wf-ge` at `3ddad5856`
(`v3.6.2-18-g3ddad5856`, GE-S1's commit) for
`instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md` GE-S2. The
server is GE-S1's binary throughout; no engine source changed in this
stage.

## Stamp

- **Binaries**: `kds_server` built `Release` with frame pointers by GC's
  recipe (`bench/v3.5.3/archive/gc/build.sh`) at `3ddad5856`, sha256
  `1ad3a74a...`; eqbench `release`, `cda601dd...`, GC's copy (its source is
  unchanged since `2ea8e01b1`) (`archive/ge/s2/binaries-sha256.txt`; each
  cell's own in its `binaries.txt`). `syncbench`
  (`archive/ge/s2/syncbench.cpp`) built `g++ -O2 -std=c++20`.
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6. The server is confined to CPUs `0..cores-1`, every thread of it;
  the harness and every reader to CPUs 16-23 (`archive/ge/cell.sh`, GC's
  cell). In `c1-t32-wcpu` the writer's thread alone is moved to CPU 1.
- **Device**: one physical device, `nvme0n1` (Sandisk Optimus 5100 500GB,
  write-back cache, FUA accepted) under LVM `fedora-root`, xfs
  (`ge-s0-census.md` §2). **There is no second device, so "the log on a
  device of its own" (D) is measured two ways that are not D**:
  - **floor**: the log under `/dev/shm` (tmpfs) and the data file on the
    disk - no device under the log at all, **no durability**, the ceiling
    of any change to the log's syncs (GE-Q1 (a)'s fallback). The log held
    128 to 384 MiB there and was removed at each cell's end (`waldir.txt`).
  - **log alone**: the data file under `/dev/shm` and the log on the disk -
    the device carries the log and nothing of the data file. **The data
    file has no durability in this arm and its rate is not a rate of the
    engine**; it exists to read the log's syncs with the data file away
    (`datadir.txt`: 303 to 483 MiB). Both placements are rule exceptions
    for these arms only - `bench/README.md` rule 2 puts a run's data file
    and log on a block device - each recorded in the order's §5a, the
    floor's at GE-S0 and this arm's at GE-S2.
  Every other cell keeps the data file and the log in one fresh directory
  on the disk (`device.txt`).
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `group`,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a sample a second
  of `sys.commit_wait_spans`, `sys.commit_wait_span_histogram`, `sys.meta`
  and every thread's `schedstat` (`archive/ge/gesample.py`). A table is the
  mix's timed window, deltas between its first and last sample.
- **The device's own counters**: `/proc/diskstats` for `nvme0n1`, a sample
  a second (`archive/ge/devsample.py`), beside the cells and phases that
  say so. A first pass of that sampler read the wrong columns; its files
  are not kept and no figure here is from them (its cell and its syncbench
  lines are kept under `archive/ge/s2/x/`).
- **The locks**: six passes, each under the measure lock, waits 0, 3, 0, 5,
  0 and 0 s (`archive/ge/s2/lock-waits.txt`); `syncbench` was compiled
  under the build lock, three times as it grew (the first pass ran the
  source as `3ddad5856` carries it, the later ones the phases added to
  it since; the file here is the last). No cell's `host.txt` lists a compiler or test
  process (load average 0.3 to 5.2); two passes list this session's own
  shell, whose command line carried the pattern's text. With nothing
  running, the rest of the host wrote 0.06 MiB/s to the device and issued
  4 cache flushes a second (the `idle` row below).
- **Time**: 1,194 s of measurement (the 11 cells and the first
  microbenchmarks 711 s; the passes after them 136, 101, 160, 25 and 61 s)
  and three compiles of `syncbench` of about 1 s: **19.9 minutes of the
  stage's 25**, the milestone at about 36 of its 80.
- **What was cut from GE-Q3's grid** (the order's §5a, the budget): the
  cell with nothing but the commit in it (no driver, as GC-S2), `strict`
  and `relaxed`, the second round, `c1` and `c8` at 8 terminals, and A/A
  for `c4-t8`, the floor, the log-alone and the placement arms (one run
  each). **A figure here is from a cut grid and not the grid's.**
- **Waits**: every cell ran `ash_interval_ms = 100`; `Waits (last run)`
  below. `bench/README.md` has only a repeated cell's last run read under
  the sampler; here every run is, since the two runs of an A/A pair must
  be run alike to be a pair (GE-R4), and the floor's rates are therefore
  rates under the sampler too.
- **Where a table comes from**: every table but the one that quotes GC-S2
  and the two of verdicts is printed from the archive by
  `archive/ge/s2/summ.sh` (into its `summary.md`) and set into this
  file's prose (`results.tmpl.md`) by `results.py`, both beside it. A
  time a span is the server's exact sum; a time by length is an estimate
  from log2 buckets, each event at 1.5 times its bucket's lower edge, and
  is called one where it is used.
- **A cell's `host.txt` is the two stamps and load averages only**: the
  line that should say "no build or test process" when the list is empty
  was never printed (the cell script took the status of the wrong end of
  a pipe; corrected after the runs). An empty list is the reading.

## Result

**With no device under the log the two spans are gone** - 0 to 20 µs a
commit against 4,632 to 9,075 µs - **and the rate is 1.39 to 1.90 times the
best shared run's** (8,776 against 4,608 tps at 4 cores, 6,261 against
3,748 at 8, 3,947 against 2,838 at 1). That is the ceiling.

**On the device, 83 to 90 % of the two spans is spent in events of
8.2 ms and over** (an estimate from buckets; at 4 and 8 cores and 32
terminals, as every range of this section), behind log syncs that are 1.9
to 2.9 % of the syncs, and `commit.wal_flush` is 63 to 78 % of the
sampled session states where it is 3 to 4 % on the floor. **The events
fall in three classes of length, and each class goes mostly with one
cause**; the classes are of the commit's own wait and are not exclusive
(a commit that waits out the end of a long sync is counted in a shorter
class, and the syncs after a stall carry more).

1. **8.2 to 16.4 ms, 38 to 48 % of the two spans: the device's own cache
   flush, in a mode of 10 to 14 ms.** A lone thread doing `fdatasync` on a
   prewritten file, on a host that otherwise wrote 0.06 MiB/s, has the
   same class: 0 to 55 % of its syncs' time over eight phases, the
   device's own flush time at 93 to 94 % of the wall time. In the cells
   the class comes 25 to 33 times a second and 17 to 24 % of its syncs
   began beside a data-file sync. **Taking the data file off the device
   leaves it** (48 and 53 % of the two spans there): H1's refuter met, on
   an arm that is not a second device. What puts the device in that mode
   is not established, and **whether the engine's own writes add to it -
   a segment body's 64 MiB above all - is not determined**.
2. **262 ms and over, 20 to 30 % of the two spans (14 to 38 % by the
   buckets' edges): the next segment's body.** Once a segment (2.3 to
   3.0 s here) the log's preparer thread zeroes 64 MiB through the page
   cache and `fsync`s it on the log's device
   (`src/wal/file_log_device.cpp`, `BuildBody`), and a commit's sync then
   lasts 262 ms or more: 9 or 10 such syncs a cell against 9 to 12 rolls,
   none on the floor, and over every cell on the disk 92 of 106 of them
   at 0.5 to 0.8 of a segment, where the body is asked for. **They are 33
   to 55 % of `w4_sync`** (67 and 70 % with the data file off the
   device), and the longest transaction (eqbench's `max`) is 0.4 to 1.2 s
   on the device against 37 to 53 ms on the floor. A microbenchmark
   reproduces it outside the engine: beside a body built in one piece, 10
   of 10 syncs of 131 ms and over overlap a build. The bodies are as many
   bytes as the log itself (30.8 against 29.7 MiB/s in
   `c4-t32-logalone`).
3. **16.4 to 262 ms, 16 to 21 % of the two spans: the data file's
   syncs.** 67 to 90 % of the log syncs of that class began beside a
   data-file sync (H2 stands), and a log sync begun beside one lasts 4.3
   to 6.5 ms in the mean against 0.43 to 0.63 ms away from one. With the
   data file off the device the class is 6 and 9 % of the two spans, and
   `w3_sync_wait` + `w4_sync` is 35 % under the better shared run at 8
   cores, outside that pair's 18 % spread; 15 % under the best shared run
   at 4 cores and 10 % at 1, **both inside their cells' spreads** (38 %
   over the four runs, 11 %); one run each.

**Neither a second sync in flight (E) nor a durable write (F) is left by
GE-R1**: what either can take is the part of the two spans spent in events
under 8.2 ms, 11 to 17 % of them by the estimate and at most 15 to 25 % by
the buckets' upper edges, under GE-Q2's third in every cell; at the
device two flushes in flight take twice as long each (186 against 90 µs)
and no more complete a second (10,183 against 10,423), and an `RWF_DSYNC`
write takes what a write and an `fdatasync` take (115 against 115 µs).
**What is left is a candidate the order did not name: the body's build**
(cause 2). **Its take is bounded neither way**: its own class is 20 to
30 % of the two spans by the estimate and 28 to 38 % at the buckets'
upper edges, and what it adds to the shorter classes - the commits that
wait out a long sync's end, the larger syncs after a stall, and whatever
part of the 10 ms class its writes bring on - is not measured.

## Latency and rate

`-a` and `-b` are the A/A pair of one binary; `c4-t32-c` and `c4-t32-d` are
two runs more of the same cell, run beside the device sampler's passes;
`-floor`, `-logalone` and `-wcpu` are the arms of the Stamp.

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 4,438 tps | 0.11 ms | 1.69 ms | 3.59 ms | 16.34 ms | 35.42 ms | 557.29 ms | 340 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c4-t32-b | 4,608 tps | 0.11 ms | 1.64 ms | 3.63 ms | 15.83 ms | 35.47 ms | 406.74 ms | 339 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-c | 3,506 tps | 0.12 ms | 1.84 ms | 4.00 ms | 19.70 ms | 66.47 ms | 1209.65 ms | 359 µs | 0 failed | 5 of 5 | 28 samples | rc 0 59s |
| c4-t32-d | 4,159 tps | 0.11 ms | 1.75 ms | 3.96 ms | 17.46 ms | 45.48 ms | 509.93 ms | 365 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-floor | 8,776 tps | 0.07 ms | 1.35 ms | 2.81 ms | 9.15 ms | 12.77 ms | 37.29 ms | 357 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c4-t32-logalone | 4,785 tps | 0.10 ms | 1.59 ms | 3.50 ms | 15.69 ms | 20.70 ms | 650.04 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 51s |
| c8-t32-a | 3,748 tps | 0.08 ms | 1.67 ms | 3.98 ms | 18.61 ms | 41.92 ms | 1052.38 ms | 614 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c8-t32-b | 3,263 tps | 0.09 ms | 1.71 ms | 4.07 ms | 20.83 ms | 63.41 ms | 1036.53 ms | 587 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c8-t32-floor | 6,261 tps | 0.07 ms | 1.83 ms | 3.79 ms | 14.04 ms | 20.57 ms | 53.06 ms | 797 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c8-t32-logalone | 4,577 tps | 0.09 ms | 1.66 ms | 3.61 ms | 17.05 ms | 21.50 ms | 549.66 ms | 647 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-t32-a | 2,838 tps | 0.49 ms | 6.66 ms | 7.71 ms | 19.43 ms | 31.98 ms | 654.82 ms | 210 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1-t32-b | 2,628 tps | 0.43 ms | 6.65 ms | 7.79 ms | 21.03 ms | 40.93 ms | 636.29 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 61s |
| c1-t32-wcpu | 2,593 tps | 0.22 ms | 3.30 ms | 9.02 ms | 25.48 ms | 39.72 ms | 723.88 ms | 217 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1-t32-floor | 3,947 tps | 0.16 ms | 2.79 ms | 7.36 ms | 17.63 ms | 25.17 ms | 48.87 ms | 214 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c1-t32-logalone | 3,028 tps | 0.48 ms | 6.54 ms | 7.56 ms | 19.40 ms | 25.05 ms | 574.92 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 54s |
| c4-t8-a | 2,620 tps | 0.07 ms | 0.42 ms | 1.11 ms | 14.42 ms | 17.92 ms | 698.05 ms | 334 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |

**The A/A spread** (GE-R4), the larger over the smaller: at 4 cores the
pair differs by 3.8 % in rate and 1.5 % in `w3_sync_wait` + `w4_sync`, and
the four runs of that cell by 31 % and 38 %; at 8 cores 15 % and 18 %; at 1
core 8 % and 11 %. A difference inside those is not a result.

## The wait by span

µs a parked commit over the window; a share, in brackets, is of the five
spans together. The three events on the right are eqbench's exact
`sys.wait_stats` deltas over the mix.

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 4,168/s | 3,080 µs (64.6 %) | 1,623 µs (34.0 %) | 4,702 µs | 66 µs (1.4 %) | 7 % | 90 % | 3 % | 4,491 µs | 696 µs | 480 µs |
| c4-t32-b | 4,215/s | 3,079 µs (65.6 %) | 1,553 µs (33.1 %) | 4,632 µs | 63 µs (1.3 %) | 7 % | 90 % | 3 % | 4,207 µs | 706 µs | 488 µs |
| c4-t32-c | 3,401/s | 3,903 µs (60.5 %) | 2,477 µs (38.4 %) | 6,380 µs | 67 µs (1.0 %) | 7 % | 91 % | 3 % | 6,339 µs | 712 µs | 489 µs |
| c4-t32-d | 3,911/s | 3,577 µs (71.5 %) | 1,358 µs (27.1 %) | 4,935 µs | 70 µs (1.4 %) | 8 % | 88 % | 4 % | 4,680 µs | 780 µs | 547 µs |
| c4-t32-floor | 8,028/s | 19 µs (22.4 %) | 1 µs (0.7 %) | 20 µs | 66 µs (76.9 %) | 94 % | 6 % | 0 % | 80 µs | 968 µs | 757 µs |
| c4-t32-logalone | 4,566/s | 2,654 µs (66.0 %) | 1,304 µs (32.4 %) | 3,959 µs | 63 µs (1.6 %) | 8 % | 89 % | 4 % | 3,793 µs | 749 µs | 537 µs |
| c8-t32-a | 3,431/s | 3,987 µs (62.6 %) | 2,328 µs (36.6 %) | 6,315 µs | 51 µs (0.8 %) | 9 % | 90 % | 1 % | 5,733 µs | 390 µs | 514 µs |
| c8-t32-b | 3,077/s | 4,750 µs (62.9 %) | 2,732 µs (36.2 %) | 7,482 µs | 66 µs (0.9 %) | 7 % | 92 % | 1 % | 7,149 µs | 375 µs | 477 µs |
| c8-t32-floor | 5,688/s | 7 µs (10.9 %) | 1 µs (1.2 %) | 7 µs | 53 µs (88.0 %) | 98 % | 2 % | 0 % | 55 µs | 782 µs | 1,106 µs |
| c8-t32-logalone | 4,302/s | 2,812 µs (67.6 %) | 1,297 µs (31.2 %) | 4,110 µs | 49 µs (1.2 %) | 10 % | 88 % | 2 % | 3,925 µs | 453 µs | 585 µs |
| c1-t32-a | 2,822/s | 3,510 µs (42.4 %) | 4,679 µs (56.5 %) | 8,189 µs | 94 µs (1.1 %) | 6 % | 94 % | 0 % | 8,246 µs | 1,106 µs | 335 µs |
| c1-t32-b | 2,587/s | 4,376 µs (47.7 %) | 4,700 µs (51.2 %) | 9,075 µs | 99 µs (1.1 %) | 6 % | 94 % | 0 % | 9,104 µs | 1,127 µs | 348 µs |
| c1-t32-wcpu | 2,437/s | 4,147 µs (71.6 %) | 1,474 µs (25.5 %) | 5,622 µs | 168 µs (2.9 %) | 46 % | 54 % | 1 % | 5,543 µs | 2,505 µs | 1,352 µs |
| c1-t32-floor | 3,611/s | 0 µs (0.1 %) | 0 µs (0.2 %) | 0 µs | 136 µs (99.7 %) | 100 % | 0 % | 0 % | 125 µs | 3,039 µs | 1,554 µs |
| c1-t32-logalone | 2,973/s | 3,228 µs (43.1 %) | 4,169 µs (55.6 %) | 7,397 µs | 100 µs (1.3 %) | 6 % | 93 % | 0 % | 7,361 µs | 1,170 µs | 368 µs |
| c4-t8-a | 2,468/s | 1,573 µs (64.2 %) | 856 µs (34.9 %) | 2,429 µs | 21 µs (0.9 %) | 11 % | 88 % | 0 % | 2,305 µs | 16 µs | 0 µs |

- **88 to 94 % of the commits wait through two syncs** on the device, as
  GC-S2 found (54 % with the one-core writer on its own CPU); 94 to 100 %
  through one on the floor.
- **On the floor what is left of a commit's wait is the engine's own**:
  53 to 136 µs a commit of `w1_drain`, `w2_flush` and `w5_resume`; the
  operation then waits on the run queue (782 to 3,039 µs) and on locks
  (757 to 1,554 µs) instead.
- **`c1-t32-wcpu`** (H6): the writer's wait for a CPU falls from 2,889 to
  2,947 µs a sync to 1 µs and `w4_sync` from 4,679 to 4,700 µs to
  1,474 µs, but `w3_sync_wait` is 4,147 µs against 3,510 and 4,376 µs,
  and the rate does not rise (2,593 against 2,628 and 2,838 tps): the
  operation waits 2,505 µs on the run queue against 1,106 to 1,127 µs and
  1,352 µs on locks against 335 to 348 µs. A releasing sync then releases 2.4
  commits where it released 14 (GC's table in `summary.md`), and the reactor is woken five times as
  often (1,067 against 187 to 202 log syncs a second).

## The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 1,747/s | 551 µs | 23,362/s | 1,247 B | 27.8 MiB/s | 12 rolls | 271 syncs | 15,177 µs | 15.2 % of the window |
| c4-t32-b | 1,805/s | 535 µs | 23,020/s | 1,307 B | 28.7 MiB/s | 12 rolls | 286 syncs | 19,111 µs | 20.2 % of the window |
| c4-t32-c | 1,291/s | 750 µs | 20,308/s | 1,203 B | 23.3 MiB/s | 10 rolls | 251 syncs | 22,864 µs | 21.3 % of the window |
| c4-t32-d | 1,828/s | 524 µs | 20,742/s | 1,365 B | 27.0 MiB/s | 11 rolls | 303 syncs | 17,005 µs | 19.1 % of the window |
| c4-t32-floor | 6,020/s | 1 µs | 8,053/s | 6,583 B | 50.6 MiB/s | 21 rolls | 36 syncs | 124,478 µs | 16.6 % of the window |
| c4-t32-logalone | 2,178/s | 444 µs | 23,634/s | 1,317 B | 29.7 MiB/s | 13 rolls | 1036 syncs | 0 µs | 0.0 % of the window |
| c8-t32-a | 1,463/s | 658 µs | 29,222/s | 884 B | 24.6 MiB/s | 10 rolls | 367 syncs | 18,530 µs | 25.2 % of the window |
| c8-t32-b | 1,184/s | 820 µs | 27,225/s | 854 B | 22.2 MiB/s | 9 rolls | 341 syncs | 18,788 µs | 23.7 % of the window |
| c8-t32-floor | 4,841/s | 1 µs | 5,650/s | 7,099 B | 38.3 MiB/s | 16 rolls | 43 syncs | 125,875 µs | 20.0 % of the window |
| c8-t32-logalone | 2,289/s | 412 µs | 31,850/s | 967 B | 29.4 MiB/s | 12 rolls | 1246 syncs | 0 µs | 0.0 % of the window |
| c1-t32-a | 202/s | 4,921 µs | 11,203/s | 1,730 B | 18.5 MiB/s | 7 rolls | 313 syncs | 13,218 µs | 15.3 % of the window |
| c1-t32-b | 187/s | 5,303 µs | 10,208/s | 1,825 B | 17.8 MiB/s | 8 rolls | 331 syncs | 17,982 µs | 22.0 % of the window |
| c1-t32-wcpu | 1,067/s | 644 µs | 3,636/s | 4,892 B | 17.0 MiB/s | 7 rolls | 205 syncs | 20,140 µs | 15.3 % of the window |
| c1-t32-floor | 2,576/s | 0 µs | 2,576/s | 9,713 B | 23.9 MiB/s | 10 rolls | 73 syncs | 51,150 µs | 13.8 % of the window |
| c1-t32-logalone | 235/s | 4,211 µs | 11,399/s | 1,808 B | 19.7 MiB/s | 8 rolls | 694 syncs | 0 µs | 0.0 % of the window |
| c4-t8-a | 1,704/s | 566 µs | 19,223/s | 933 B | 17.1 MiB/s | 7 rolls | 127 syncs | 27,042 µs | 12.7 % of the window |

`a data-file sync` on the floor is 51 to 126 ms against 13 to 27 ms on the
shared device, fewer and longer; it is the data file's own and outside GE
(the order's §7), not explained here. In the log-alone arm the data file
is on tmpfs, its syncs take no time, and the "beside" classification of
the tables below says nothing there.

## Each span's time by how long it was

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a | log sync | 94.3 % of events, 28 % of time | 3.7 % of events, 11 % of time | 1.9 % of events, 38 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 12 % of time |
| c4-t32-a | `w3_sync_wait` | 64.3 % of events, 2 % of time | 16.5 % of events, 13 % of time | 18.2 % of events, 64 % of time | 0.9 % of events, 12 % of time | 0.1 % of events, 8 % of time |
| c4-t32-a | `w4_sync` | 88.9 % of events, 10 % of time | 7.8 % of events, 10 % of time | 2.5 % of events, 18 % of time | 0.7 % of events, 22 % of time | 0.2 % of events, 41 % of time |
| c4-t32-b | log sync | 95.0 % of events, 29 % of time | 3.2 % of events, 9 % of time | 1.7 % of events, 35 % of time | 0.1 % of events, 13 % of time | 0.0 % of events, 14 % of time |
| c4-t32-b | `w3_sync_wait` | 65.5 % of events, 2 % of time | 15.9 % of events, 12 % of time | 17.5 % of events, 60 % of time | 1.0 % of events, 13 % of time | 0.1 % of events, 13 % of time |
| c4-t32-b | `w4_sync` | 90.8 % of events, 10 % of time | 6.2 % of events, 7 % of time | 2.0 % of events, 15 % of time | 0.9 % of events, 31 % of time | 0.2 % of events, 37 % of time |
| c4-t32-c | log sync | 91.5 % of events, 20 % of time | 6.2 % of events, 13 % of time | 1.9 % of events, 28 % of time | 0.3 % of events, 17 % of time | 0.0 % of events, 22 % of time |
| c4-t32-c | `w3_sync_wait` | 57.2 % of events, 1 % of time | 21.5 % of events, 10 % of time | 19.3 % of events, 55 % of time | 1.9 % of events, 20 % of time | 0.1 % of events, 14 % of time |
| c4-t32-c | `w4_sync` | 86.6 % of events, 6 % of time | 9.7 % of events, 6 % of time | 2.4 % of events, 10 % of time | 1.1 % of events, 22 % of time | 0.2 % of events, 55 % of time |
| c4-t32-d | log sync | 95.7 % of events, 29 % of time | 2.3 % of events, 7 % of time | 1.7 % of events, 37 % of time | 0.2 % of events, 14 % of time | 0.0 % of events, 12 % of time |
| c4-t32-d | `w3_sync_wait` | 64.5 % of events, 1 % of time | 14.5 % of events, 11 % of time | 19.6 % of events, 60 % of time | 1.2 % of events, 13 % of time | 0.1 % of events, 15 % of time |
| c4-t32-d | `w4_sync` | 92.8 % of events, 13 % of time | 4.2 % of events, 5 % of time | 1.9 % of events, 16 % of time | 1.0 % of events, 33 % of time | 0.1 % of events, 33 % of time |
| c4-t32-floor | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4-t32-floor | `w3_sync_wait` | 100.0 % of events, 90 % of time | 0.0 % of events, 10 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4-t32-floor | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4-t32-logalone | log sync | 96.2 % of events, 35 % of time | 2.4 % of events, 8 % of time | 1.4 % of events, 33 % of time | 0.1 % of events, 7 % of time | 0.0 % of events, 17 % of time |
| c4-t32-logalone | `w3_sync_wait` | 69.7 % of events, 2 % of time | 13.0 % of events, 11 % of time | 16.8 % of events, 67 % of time | 0.4 % of events, 11 % of time | 0.1 % of events, 8 % of time |
| c4-t32-logalone | `w4_sync` | 95.6 % of events, 12 % of time | 3.1 % of events, 4 % of time | 1.0 % of events, 9 % of time | 0.1 % of events, 6 % of time | 0.2 % of events, 70 % of time |
| c8-t32-a | log sync | 93.8 % of events, 21 % of time | 3.7 % of events, 11 % of time | 2.2 % of events, 39 % of time | 0.2 % of events, 14 % of time | 0.0 % of events, 16 % of time |
| c8-t32-a | `w3_sync_wait` | 55.7 % of events, 1 % of time | 19.6 % of events, 12 % of time | 23.1 % of events, 62 % of time | 1.5 % of events, 15 % of time | 0.1 % of events, 10 % of time |
| c8-t32-a | `w4_sync` | 86.4 % of events, 7 % of time | 9.3 % of events, 9 % of time | 3.1 % of events, 16 % of time | 1.0 % of events, 27 % of time | 0.2 % of events, 42 % of time |
| c8-t32-b | log sync | 91.9 % of events, 17 % of time | 5.2 % of events, 11 % of time | 2.5 % of events, 35 % of time | 0.4 % of events, 18 % of time | 0.0 % of events, 18 % of time |
| c8-t32-b | `w3_sync_wait` | 51.9 % of events, 1 % of time | 18.9 % of events, 8 % of time | 26.8 % of events, 64 % of time | 2.4 % of events, 19 % of time | 0.1 % of events, 8 % of time |
| c8-t32-b | `w4_sync` | 85.0 % of events, 6 % of time | 10.1 % of events, 8 % of time | 3.3 % of events, 14 % of time | 1.4 % of events, 21 % of time | 0.2 % of events, 51 % of time |
| c8-t32-floor | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c8-t32-floor | `w3_sync_wait` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c8-t32-floor | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c8-t32-logalone | log sync | 95.9 % of events, 32 % of time | 2.6 % of events, 9 % of time | 1.4 % of events, 37 % of time | 0.1 % of events, 6 % of time | 0.0 % of events, 15 % of time |
| c8-t32-logalone | `w3_sync_wait` | 65.1 % of events, 2 % of time | 15.4 % of events, 13 % of time | 19.3 % of events, 73 % of time | 0.2 % of events, 5 % of time | 0.1 % of events, 8 % of time |
| c8-t32-logalone | `w4_sync` | 94.5 % of events, 12 % of time | 4.1 % of events, 5 % of time | 1.0 % of events, 9 % of time | 0.1 % of events, 8 % of time | 0.2 % of events, 67 % of time |
| c1-t32-a | log sync | 1.8 % of events, 0 % of time | 91.7 % of events, 62 % of time | 5.6 % of events, 14 % of time | 0.8 % of events, 9 % of time | 0.1 % of events, 15 % of time |
| c1-t32-a | `w3_sync_wait` | 23.3 % of events, 1 % of time | 69.4 % of events, 40 % of time | 6.5 % of events, 21 % of time | 0.7 % of events, 12 % of time | 0.2 % of events, 25 % of time |
| c1-t32-a | `w4_sync` | 0.7 % of events, 0 % of time | 92.7 % of events, 64 % of time | 5.7 % of events, 15 % of time | 0.7 % of events, 8 % of time | 0.1 % of events, 13 % of time |
| c1-t32-b | log sync | 2.5 % of events, 0 % of time | 88.3 % of events, 53 % of time | 7.8 % of events, 18 % of time | 1.3 % of events, 12 % of time | 0.1 % of events, 16 % of time |
| c1-t32-b | `w3_sync_wait` | 22.8 % of events, 1 % of time | 66.0 % of events, 32 % of time | 10.1 % of events, 27 % of time | 0.8 % of events, 13 % of time | 0.2 % of events, 27 % of time |
| c1-t32-b | `w4_sync` | 1.0 % of events, 0 % of time | 90.0 % of events, 61 % of time | 7.7 % of events, 21 % of time | 1.2 % of events, 11 % of time | 0.0 % of events, 7 % of time |
| c1-t32-wcpu | log sync | 93.1 % of events, 18 % of time | 4.6 % of events, 12 % of time | 2.0 % of events, 37 % of time | 0.2 % of events, 11 % of time | 0.0 % of events, 22 % of time |
| c1-t32-wcpu | `w3_sync_wait` | 65.0 % of events, 0 % of time | 14.2 % of events, 11 % of time | 19.6 % of events, 52 % of time | 0.9 % of events, 9 % of time | 0.2 % of events, 27 % of time |
| c1-t32-wcpu | `w4_sync` | 89.8 % of events, 9 % of time | 7.1 % of events, 8 % of time | 2.5 % of events, 19 % of time | 0.5 % of events, 13 % of time | 0.1 % of events, 51 % of time |
| c1-t32-floor | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1-t32-floor | `w3_sync_wait` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1-t32-floor | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1-t32-logalone | log sync | 5.9 % of events, 0 % of time | 89.3 % of events, 65 % of time | 4.1 % of events, 12 % of time | 0.6 % of events, 5 % of time | 0.1 % of events, 17 % of time |
| c1-t32-logalone | `w3_sync_wait` | 24.3 % of events, 1 % of time | 69.2 % of events, 42 % of time | 6.2 % of events, 21 % of time | 0.2 % of events, 4 % of time | 0.2 % of events, 31 % of time |
| c1-t32-logalone | `w4_sync` | 1.5 % of events, 0 % of time | 93.4 % of events, 70 % of time | 4.3 % of events, 13 % of time | 0.7 % of events, 5 % of time | 0.1 % of events, 12 % of time |
| c4-t8-a | log sync | 94.1 % of events, 25 % of time | 4.0 % of events, 11 % of time | 1.6 % of events, 34 % of time | 0.2 % of events, 15 % of time | 0.0 % of events, 15 % of time |
| c4-t8-a | `w3_sync_wait` | 81.3 % of events, 4 % of time | 10.5 % of events, 10 % of time | 7.6 % of events, 60 % of time | 0.6 % of events, 15 % of time | 0.0 % of events, 11 % of time |
| c4-t8-a | `w4_sync` | 93.2 % of events, 17 % of time | 4.7 % of events, 9 % of time | 1.6 % of events, 22 % of time | 0.4 % of events, 18 % of time | 0.1 % of events, 34 % of time |

At 4 and 8 cores on the shared device, six cells: syncs of 8.2 ms and over
are 60.5 to 71.7 % of the log syncs' time, 84 to 91 % of `w3_sync_wait`'s and
81 to 87 % of `w4_sync`'s. `w3_sync_wait` is carried by the 8.2 to
16.4 ms class (55 to 64 %), `w4_sync` by the 262 ms class (33 to 55 %).

The two spans together, by class (`archive/ge/s2/classes.py`): each span's
exact time split in the proportions of its bucket estimate, then the split
bounded by the buckets' edges.

| cell | `w3_sync_wait` + `w4_sync` | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a | 4,702 µs | 786 µs (16.7 %) | 2,260 µs (48.1 %) | 732 µs (15.6 %) | 924 µs (19.6 %) |
| c4-t32-b | 4,632 µs | 693 µs (15.0 %) | 2,083 µs (45.0 %) | 875 µs (18.9 %) | 981 µs (21.2 %) |
| c4-t32-c | 6,380 µs | 748 µs (11.7 %) | 2,412 µs (37.8 %) | 1,313 µs (20.6 %) | 1,907 µs (29.9 %) |
| c4-t32-d | 4,935 µs | 698 µs (14.2 %) | 2,361 µs (47.8 %) | 898 µs (18.2 %) | 978 µs (19.8 %) |
| c4-t32-floor | 20 µs | 20 µs (99.7 %) | 0 µs (0.3 %) | 0 µs (0.0 %) | 0 µs (0.0 %) |
| c4-t32-logalone | 3,959 µs | 562 µs (14.2 %) | 1,891 µs (47.8 %) | 371 µs (9.4 %) | 1,134 µs (28.6 %) |
| c8-t32-a | 6,315 µs | 873 µs (13.8 %) | 2,861 µs (45.3 %) | 1,216 µs (19.3 %) | 1,364 µs (21.6 %) |
| c8-t32-b | 7,482 µs | 784 µs (10.5 %) | 3,451 µs (46.1 %) | 1,461 µs (19.5 %) | 1,786 µs (23.9 %) |
| c8-t32-floor | 7 µs | 7 µs (100.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) |
| c8-t32-logalone | 4,110 µs | 613 µs (14.9 %) | 2,163 µs (52.6 %) | 254 µs (6.2 %) | 1,080 µs (26.3 %) |
| c1-t32-a | 8,189 µs | 4,436 µs (54.2 %) | 1,447 µs (17.7 %) | 791 µs (9.7 %) | 1,515 µs (18.5 %) |
| c1-t32-b | 9,075 µs | 4,317 µs (47.6 %) | 2,171 µs (23.9 %) | 1,086 µs (12.0 %) | 1,500 µs (16.5 %) |
| c1-t32-wcpu | 5,622 µs | 747 µs (13.3 %) | 2,441 µs (43.4 %) | 569 µs (10.1 %) | 1,865 µs (33.2 %) |
| c1-t32-floor | 0 µs | 0 µs (100.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) |
| c1-t32-logalone | 7,397 µs | 4,334 µs (58.6 %) | 1,235 µs (16.7 %) | 337 µs (4.5 %) | 1,492 µs (20.2 %) |
| c4-t8-a | 2,429 µs | 433 µs (17.8 %) | 1,133 µs (46.7 %) | 400 µs (16.5 %) | 462 µs (19.0 %) |

| cell | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|
| c4-t32-a | 12.3 to 24.7 % | 36.0 to 56.5 % | 11.5 to 22.9 % | 14.3 to 28.2 % |
| c4-t32-b | 11.3 to 22.7 % | 34.5 to 53.3 % | 14.2 to 28.4 % | 15.9 to 31.6 % |
| c4-t32-c | 8.8 to 17.6 % | 27.9 to 47.3 % | 15.5 to 30.9 % | 22.9 to 37.6 % |
| c4-t32-d | 10.4 to 20.8 % | 35.6 to 57.0 % | 13.3 to 26.5 % | 14.5 to 29.0 % |
| c4-t32-floor | - | - | - | - |
| c4-t32-logalone | 10.8 to 21.6 % | 36.8 to 54.2 % | 7.2 to 14.4 % | 21.5 to 34.3 % |
| c8-t32-a | 10.0 to 20.0 % | 33.9 to 53.1 % | 13.8 to 27.5 % | 15.1 to 30.1 % |
| c8-t32-b | 7.4 to 14.8 % | 32.9 to 54.6 % | 13.8 to 27.7 % | 16.7 to 31.5 % |
| c8-t32-floor | - | - | - | - |
| c8-t32-logalone | 11.3 to 22.6 % | 40.5 to 58.2 % | 4.7 to 9.3 % | 19.3 to 32.0 % |
| c1-t32-a | 36.8 to 68.2 % | 12.2 to 24.4 % | 6.7 to 13.4 % | 12.9 to 25.8 % |
| c1-t32-b | 31.4 to 60.8 % | 16.1 to 32.2 % | 8.0 to 16.1 % | 11.3 to 22.7 % |
| c1-t32-wcpu | 9.9 to 19.7 % | 32.2 to 54.9 % | 7.5 to 15.0 % | 24.6 to 46.1 % |
| c1-t32-floor | - | - | - | - |
| c1-t32-logalone | 39.3 to 71.1 % | 11.6 to 23.1 % | 3.1 to 6.2 % | 14.2 to 28.4 % |
| c4-t8-a | 12.1 to 24.2 % | 31.1 to 58.5 % | 11.1 to 22.2 % | 13.0 to 25.9 % |

- **Under 8.2 ms**, which is all a second sync in flight or a durable
  write can shorten: 10.5 to 16.7 % of the two spans at 4 and 8 cores and
  32 terminals, and at most 14.8 to 24.7 % with every event at its
  bucket's upper edge. At one core it is 48 and 54 %: there a sync is 4.9
  to 5.3 ms because the writer waits 2.9 ms of it for the reactor's CPU
  (H6's arm, below).
- **8.2 to 16.4 ms**: 37.8 to 48.1 % (27.9 to 57.0 % by the edges).
- **16.4 to 262 ms**: 15.6 to 20.6 % (11.5 to 30.9 %).
- **262 ms and over**: 19.6 to 29.9 % (14.3 to 37.6 %); the upper edge is
  under a third in five of the six cells (28.2 to 31.6 %) and over it in
  `c4-t32-c` (37.6 %), the slowest of the four runs of its cell.
- **A class is the commit's wait, not its cause.** A commit written late
  in a long sync waits its end and is counted in a shorter class, and
  the sync that follows a stall has what piled up behind it to cover.
  What a cause costs is therefore not its class's share, and only an arm
  without the cause measures it.

Which syncs of each class began beside a data-file sync, and what a second
of the window held:

| cell | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a | 654 of 44470 syncs (1.5 %) | 156 of 1763 syncs (8.8 %) | 148 of 874 syncs (16.9 %) | 44 of 57 syncs (77.2 %) | 1 of 9 syncs (11.1 %) |
| c4-t32-b | 635 of 46289 syncs (1.4 %) | 125 of 1540 syncs (8.1 %) | 180 of 826 syncs (21.8 %) | 59 of 69 syncs (85.5 %) | 2 of 10 syncs (20.0 %) |
| c4-t32-c | 580 of 31902 syncs (1.8 %) | 94 of 2172 syncs (4.3 %) | 160 of 664 syncs (24.1 %) | 76 of 113 syncs (67.3 %) | 1 of 10 syncs (10.0 %) |
| c4-t32-d | 818 of 47236 syncs (1.7 %) | 55 of 1158 syncs (4.7 %) | 170 of 857 syncs (19.8 %) | 72 of 93 syncs (77.4 %) | 1 of 9 syncs (11.1 %) |
| c4-t32-floor | 27398 of 162551 syncs (16.9 %) | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs |
| c4-t32-logalone | 2149 of 56571 syncs (3.8 %) | 66 of 1395 syncs (4.7 %) | 48 of 799 syncs (6.0 %) | 0 of 34 syncs (0.0 %) | 0 of 12 syncs (0.0 %) |
| c8-t32-a | 896 of 37076 syncs (2.4 %) | 237 of 1465 syncs (16.2 %) | 188 of 880 syncs (21.4 %) | 69 of 77 syncs (89.6 %) | 2 of 10 syncs (20.0 %) |
| c8-t32-b | 741 of 29387 syncs (2.5 %) | 215 of 1649 syncs (13.0 %) | 174 of 798 syncs (21.8 %) | 94 of 135 syncs (69.6 %) | 1 of 9 syncs (11.1 %) |
| c8-t32-floor | 25386 of 130718 syncs (19.4 %) | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs |
| c8-t32-logalone | 3469 of 59302 syncs (5.8 %) | 195 of 1603 syncs (12.2 %) | 58 of 858 syncs (6.8 %) | 0 of 38 syncs (0.0 %) | 2 of 11 syncs (18.2 %) |
| c1-t32-a | 6 of 101 syncs (5.9 %) | 614 of 5010 syncs (12.3 %) | 132 of 305 syncs (43.3 %) | 19 of 41 syncs (46.3 %) | 0 of 6 syncs (0.0 %) |
| c1-t32-b | 11 of 128 syncs (8.6 %) | 607 of 4467 syncs (13.6 %) | 179 of 393 syncs (45.5 %) | 37 of 64 syncs (57.8 %) | 0 of 6 syncs (0.0 %) |
| c1-t32-wcpu | 927 of 26827 syncs (3.5 %) | 190 of 1339 syncs (14.2 %) | 126 of 572 syncs (22.0 %) | 24 of 60 syncs (40.0 %) | 1 of 7 syncs (14.3 %) |
| c1-t32-floor | 8985 of 69553 syncs (12.9 %) | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs |
| c1-t32-logalone | 6 of 375 syncs (1.6 %) | 820 of 5669 syncs (14.5 %) | 38 of 260 syncs (14.6 %) | 12 of 39 syncs (30.8 %) | 1 of 6 syncs (16.7 %) |
| c4-t8-a | 350 of 43291 syncs (0.8 %) | 51 of 1861 syncs (2.7 %) | 76 of 740 syncs (10.3 %) | 57 of 115 syncs (49.6 %) | 0 of 8 syncs (0.0 %) |

| cell | body seconds | log syncs of 8.2 to 16.4 ms in them | the other seconds | in them | seconds of 10 data-file syncs and over | data-file syncs in one | log syncs in one | log syncs in another second | the rolls' hold, summed | a roll's sync, mean | the next body at the roll: ready, waited for, built inline |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 18 seconds | 552 syncs, 30.7 a second, 1.81 % of the log syncs there | 9 seconds | 322 syncs, 35.8 a second, 1.93 % of the log syncs there | 9 seconds | 17 to 58 syncs | 246 to 2,277 syncs | 453 to 2,803 syncs | 45,061 µs | 459 µs | 12, 0, 0 rolls |
| c4-t32-b | 20 seconds | 597 syncs, 29.9 a second, 1.78 % of the log syncs there | 7 seconds | 229 syncs, 32.7 a second, 1.52 % of the log syncs there | 10 seconds | 14 to 49 syncs | 173 to 2,395 syncs | 1,369 to 2,817 syncs | 54,704 µs | 32 µs | 12, 0, 0 rolls |
| c4-t32-c | 19 seconds | 463 syncs, 24.4 a second, 2.15 % of the log syncs there | 8 seconds | 201 syncs, 25.1 a second, 1.51 % of the log syncs there | 11 seconds | 10 to 44 syncs | 34 to 2,498 syncs | 17 to 2,530 syncs | 31,505 µs | 14 µs | 10, 0, 0 rolls |
| c4-t32-d | 17 seconds | 514 syncs, 30.2 a second, 1.77 % of the log syncs there | 10 seconds | 343 syncs, 34.3 a second, 1.69 % of the log syncs there | 8 seconds | 13 to 60 syncs | 250 to 2,204 syncs | 1,503 to 2,929 syncs | 101,579 µs | 278 µs | 11, 0, 0 rolls |
| c4-t32-floor | 0 seconds | - | 27 seconds | 0 syncs, 0.0 a second, 0.00 % of the log syncs there | 1 seconds | 11 to 11 syncs | 6,073 to 6,073 syncs | 5,584 to 6,405 syncs | 525 µs | 0 µs | 21, 0, 0 rolls |
| c4-t32-logalone | 20 seconds | 569 syncs, 28.4 a second, 1.32 % of the log syncs there | 7 seconds | 230 syncs, 32.9 a second, 1.46 % of the log syncs there | 7 seconds | 45 to 247 syncs | 773 to 3,046 syncs | 787 to 3,007 syncs | 28,452 µs | 50 µs | 13, 0, 0 rolls |
| c8-t32-a | 18 seconds | 532 syncs, 29.6 a second, 2.00 % of the log syncs there | 9 seconds | 348 syncs, 38.7 a second, 2.71 % of the log syncs there | 7 seconds | 19 to 85 syncs | 66 to 760 syncs | 4 to 2,948 syncs | 61,852 µs | 49 µs | 10, 0, 0 rolls |
| c8-t32-b | 18 seconds | 383 syncs, 21.3 a second, 1.77 % of the log syncs there | 9 seconds | 415 syncs, 46.1 a second, 4.03 % of the log syncs there | 10 seconds | 10 to 59 syncs | 41 to 1,993 syncs | 489 to 3,076 syncs | 102,205 µs | 31 µs | 9, 0, 0 rolls |
| c8-t32-floor | 0 seconds | - | 27 seconds | 0 syncs, 0.0 a second, 0.00 % of the log syncs there | 1 seconds | 12 to 12 syncs | 4,838 to 4,838 syncs | 3,893 to 6,000 syncs | 361 µs | 0 µs | 16, 0, 0 rolls |
| c8-t32-logalone | 20 seconds | 610 syncs, 30.5 a second, 1.38 % of the log syncs there | 7 seconds | 248 syncs, 35.4 a second, 1.42 % of the log syncs there | 12 seconds | 33 to 188 syncs | 1,339 to 2,956 syncs | 1,077 to 2,953 syncs | 33,380 µs | 49 µs | 12, 0, 0 rolls |
| c1-t32-a | 12 seconds | 142 syncs, 11.8 a second, 7.72 % of the log syncs there | 15 seconds | 163 syncs, 10.9 a second, 4.50 % of the log syncs there | 8 seconds | 13 to 51 syncs | 124 to 274 syncs | 73 to 278 syncs | 36,419 µs | 25 µs | 7, 0, 0 rolls |
| c1-t32-b | 12 seconds | 155 syncs, 12.9 a second, 8.24 % of the log syncs there | 15 seconds | 238 syncs, 15.9 a second, 7.49 % of the log syncs there | 10 seconds | 10 to 57 syncs | 88 to 233 syncs | 99 to 289 syncs | 17,634 µs | 0 µs | 8, 0, 0 rolls |
| c1-t32-wcpu | 14 seconds | 250 syncs, 17.9 a second, 1.96 % of the log syncs there | 13 seconds | 322 syncs, 24.8 a second, 2.01 % of the log syncs there | 10 seconds | 10 to 35 syncs | 145 to 1,838 syncs | 611 to 1,658 syncs | 55,573 µs | 24 µs | 7, 0, 0 rolls |
| c1-t32-floor | 0 seconds | - | 27 seconds | 0 syncs, 0.0 a second, 0.00 % of the log syncs there | 3 seconds | 15 to 16 syncs | 2,498 to 2,578 syncs | 2,412 to 2,688 syncs | 187 µs | 0 µs | 10, 0, 0 rolls |
| c1-t32-logalone | 12 seconds | 134 syncs, 11.2 a second, 6.06 % of the log syncs there | 15 seconds | 126 syncs, 8.4 a second, 3.05 % of the log syncs there | 6 seconds | 101 to 128 syncs | 196 to 282 syncs | 107 to 384 syncs | 63,246 µs | 0 µs | 8, 0, 0 rolls |
| c4-t8-a | 14 seconds | 344 syncs, 24.6 a second, 1.55 % of the log syncs there | 13 seconds | 396 syncs, 30.5 a second, 1.66 % of the log syncs there | 5 seconds | 14 to 27 syncs | 936 to 1,393 syncs | 699 to 2,881 syncs | 24,046 µs | 68 µs | 7, 0, 0 rolls |

## Cause 1: the device's flush, about 10 ms at a time

`syncbench` (`archive/ge/s2/syncbench.cpp`): a 256 MiB file created the way
a segment is - prewritten and synced - then one thread overwriting 4 KiB
every 200 µs through the page cache and one thread (`one`) or two (`two` on
one descriptor, `twofd` on two) calling `fdatasync` in a loop. The pass
beside the device's counters:

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 10,796 syncs/s | 53 µs | 93 µs | 243 µs | - | - | 146 µs | 1,246 µs | 10,616 µs |
| 4096 B, 200 µs | two | 10,176 syncs/s | 88 µs | 197 µs | 399 µs | 97 % | 43 µs | 186 µs | 2,880 µs | 12,508 µs |
| 4096 B, 200 µs | twofd | 8,328 syncs/s | 94 µs | 240 µs | 2,143 µs | 97 % | 43 µs | 789 µs | 91,635 µs | 767,346 µs |
| 4096 B, 200 µs | one | 10,338 syncs/s | 53 µs | 97 µs | 245 µs | - | - | 149 µs | 1,406 µs | 10,667 µs |

| write, gap | phase | syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 86,368 syncs | 86158 syncs, 6.4 s (80 % of the syncs' time) | 73 syncs, 0.1 s (2 % of the syncs' time) | 137 syncs, 1.5 s (18 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | two | 81,409 syncs | 80730 syncs, 8.8 s (55 % of the syncs' time) | 49 syncs, 0.0 s (0 % of the syncs' time) | 628 syncs, 7.1 s (45 % of the syncs' time) | 2 syncs, 0.1 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | twofd | 66,624 syncs | 64339 syncs, 7.0 s (44 % of the syncs' time) | 2088 syncs, 3.0 s (19 % of the syncs' time) | 117 syncs, 1.7 s (11 % of the syncs' time) | 75 syncs, 1.9 s (12 % of the syncs' time) | 5 syncs, 2.3 s (15 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one | 82,703 syncs | 82472 syncs, 6.1 s (77 % of the syncs' time) | 76 syncs, 0.2 s (2 % of the syncs' time) | 155 syncs, 1.7 s (21 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |

The device's own counters over the same phases, an idle host, and the
cells that ran beside the sampler:

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| idle | 11 s | 9 writes/s | 0.06 MiB/s | 1,748 µs | 4 flushes/s | 143 µs | 0.1 % of the time | 1.6 % of the time |
| syncbench `one`, pass `h4` | 7 s | 13,578 writes/s | 16.03 MiB/s | 83 µs | 10,423 flushes/s | 90 µs | 93.7 % of the time | 98.8 % of the time |
| syncbench `two`, pass `h4` | 7 s | 12,433 writes/s | 15.63 MiB/s | 158 µs | 10,183 flushes/s | 186 µs | 189.5 % of the time | 100.0 % of the time |
| syncbench `twofd`, pass `h4` | 7 s | 10,196 writes/s | 15.63 MiB/s | 293 µs | 8,223 flushes/s | 202 µs | 166.4 % of the time | 99.9 % of the time |
| syncbench `one` (again), pass `h4` | 7 s | 12,952 writes/s | 15.65 MiB/s | 76 µs | 9,973 flushes/s | 94 µs | 93.8 % of the time | 98.8 % of the time |
| c4-t32-d, its window | 27 s | 5,014 writes/s | 87.38 MiB/s | 5,817 µs | 1,841 flushes/s | 358 µs | 66.0 % of the time | 90.1 % of the time |
| c4-t32-logalone, its window | 27 s | 4,409 writes/s | 69.32 MiB/s | 2,882 µs | 2,158 flushes/s | 319 µs | 68.8 % of the time | 88.4 % of the time |
| c8-t32-logalone, its window | 27 s | 4,683 writes/s | 69.14 MiB/s | 2,667 µs | 2,302 flushes/s | 306 µs | 70.5 % of the time | 90.8 % of the time |
| c1-t32-logalone, its window | 27 s | 528 writes/s | 39.64 MiB/s | 17,296 µs | 239 flushes/s | 773 µs | 18.5 % of the time | 47.8 % of the time |
| syncbench `one`, pass `body` | 11 s | 16,945 writes/s | 16.20 MiB/s | 58 µs | 13,094 flushes/s | 71 µs | 92.6 % of the time | 98.7 % of the time |
| syncbench `one+body`, pass `body` | 11 s | 8,242 writes/s | 40.70 MiB/s | 1,233 µs | 6,261 flushes/s | 131 µs | 81.8 % of the time | 99.0 % of the time |
| syncbench `one`, pass `paced` | 11 s | 12,091 writes/s | 16.26 MiB/s | 426 µs | 9,314 flushes/s | 100 µs | 93.1 % of the time | 99.0 % of the time |
| syncbench `one+body`, pass `paced` | 11 s | 7,775 writes/s | 40.06 MiB/s | 1,439 µs | 5,883 flushes/s | 137 µs | 80.6 % of the time | 99.1 % of the time |
| syncbench `one+body-datasync`, pass `paced` | 11 s | 9,464 writes/s | 39.84 MiB/s | 540 µs | 7,169 flushes/s | 135 µs | 97.0 % of the time | 99.2 % of the time |
| syncbench `one+body-range`, pass `paced` | 11 s | 8,747 writes/s | 45.01 MiB/s | 176 µs | 6,571 flushes/s | 137 µs | 90.0 % of the time | 99.1 % of the time |
| syncbench `one` (again), pass `paced` | 11 s | 12,019 writes/s | 15.63 MiB/s | 82 µs | 9,250 flushes/s | 102 µs | 94.3 % of the time | 98.8 % of the time |

- **A lone syncer is one cache flush a sync** (10,423 flushes against
  10,796 syncs a second) and **the flush is the sync**: the device's flush
  time is 93.7 % of the wall time where the syncs sum to 100 %. Its
  median sync is 53 µs.
- **The 8.2 to 16.4 ms class is there with nothing of KDS on the device**:
  137 and 155 syncs of 86,368 and 82,703, 18 and 21 % of the syncs' time,
  in the two lone phases of this pass; 640, 321 and 220 syncs (44, 55 and
  37 %) in the three of the pass before it; 0, 42 and 305 syncs (0, 4 and
  28 %) in the three of the body passes below. **It comes and goes
  between phases of one binary on a quiet host**, 0 to 40 a second, a
  sync of the class 10.6 to 13.7 ms in the mean; the cells have 25 to 33
  a second, 17 to 24 % of them begun beside a data-file sync.
- **Whether a body's build brings the class on, the cells cannot say.**
  In the second a sync of 262 ms and over ended in and the one before it
  (17 to 20 of a window's 27 seconds) the class is 21 to 31 syncs a
  second against 25 to 46 in the others - but a stalled second holds
  fewer syncs of every length. As a share of the log syncs that ended
  there it is 1.77 to 2.15 % against 1.51 to 4.03 %, higher beside a body
  in three runs of six. In `syncbench` the class rose when bodies were
  added in both passes (0 to 376 syncs, 42 to 329) and stayed up in the
  lone phase after them (305). **Not determined.** What puts the device in that mode is not
  established: the session cannot trace the block layer (no privilege),
  and the counters do not say whether the time is the device's firmware
  or the filesystem's journal reaching the device ahead of the flush.
- **In a cell one cache flush a sync as well**: 1,841 flushes a second
  against 1,828 log syncs and 11 data-file syncs in `c4-t32-d`; a flush
  is 358 µs in the mean at the device where a log sync is 524 µs from its
  caller.
- **The rest of the host is not the cause**: idle, it wrote 0.06 MiB/s
  and flushed 4 times a second.

The log-alone arm (H1's refuter read on a stand-in: a tmpfs data file in
place of a second device, so H1 as written stays not determined): syncs of 8.2 ms and over carry 57.4 % of the syncs' time
at 4 cores against 60.5 to 67.3 % shared, 58.6 % against 68.5 and 71.7 %
at 8, and 34.4 % against 38.1 and 46.5 % at 1 - 0.74 to 0.95 of the shared
share, where H1 is refuted above 0.5.

## Cause 2: the next segment's body

Rolls and the longest syncs, second by second (`archive/ge/s2/rollsync.py`;
a sync is noted at its end, samples are a second apart, and a segment
lasts 2 to 4 samples, so a place is coarse):

| cell | rolls | syncs of 262 ms and over | each second, three counts: rolls / syncs of 262 ms and over / syncs of 16.4 to 262 ms | each long sync's place, as a fraction of its segment's seconds (0 the roll, 0.5 the body's ask, 1 the next roll) |
|---|---|---|---|---|
| c4-t32-a | 12 rolls | 9 syncs | 1/0/0 0/1/0 1/0/1 0/0/8 0/1/0 1/0/0 0/1/0 1/0/1 0/0/7 1/0/4 0/0/2 0/1/1 1/0/2 0/1/9 1/0/0 0/1/0 1/0/0 0/0/1 0/1/8 1/0/1 0/1/0 1/0/0 0/1/2 1/0/8 0/0/2 1/0/0 0/0/0 | 0.50, 0.67, 0.50, 0.67, 0.50, 0.50, 0.67, 0.50, 0.50 |
| c4-t32-b | 12 rolls | 10 syncs | 1/0/9 0/0/0 0/1/0 1/0/0 0/1/1 1/0/8 0/1/1 1/0/0 0/0/0 0/0/5 1/0/12 0/1/0 1/0/0 0/0/1 1/0/0 0/1/9 1/0/2 0/1/0 1/0/0 0/0/1 0/1/5 1/0/2 0/1/3 1/0/0 0/1/2 1/0/8 0/1/0 | 0.67, 0.50, 0.50, 0.50, 0.50, 0.50, 0.67, 0.50, 0.50, 0.50 |
| c4-t32-c | 10 rolls | 10 syncs | 0/1/0 1/0/1 0/0/10 0/1/0 1/0/2 1/1/0 0/0/1 0/1/10 0/0/13 0/0/10 1/1/1 0/0/0 0/1/1 1/0/6 0/1/0 1/0/0 0/0/0 0/1/9 1/0/6 0/0/1 0/1/0 1/0/1 0/0/8 0/1/1 1/0/29 0/0/2 1/0/1 | before the first roll, 0.67, 0.00, 0.40, 0.00, 0.67, 0.50, 0.67, 0.67, 0.67 |
| c4-t32-d | 11 rolls | 9 syncs | 0/1/11 1/0/1 0/0/0 0/1/1 1/0/14 0/0/13 1/0/1 0/1/1 1/0/0 0/0/0 0/0/12 1/0/1 0/1/0 1/0/1 0/0/0 0/1/9 1/0/2 0/0/1 1/0/0 0/1/1 1/0/11 0/1/0 1/0/0 0/0/0 0/1/4 1/0/9 0/1/0 | before the first roll, 0.67, 0.50, 0.50, 0.67, 0.50, 0.50, 0.67, 0.33 |
| c4-t32-floor | 21 rolls | 0 syncs | 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 | - |
| c4-t32-logalone | 13 rolls | 12 syncs | 0/1/0 1/0/0 0/1/0 1/0/0 0/0/0 0/1/16 1/0/7 0/0/6 1/0/1 0/1/1 1/0/0 0/1/1 1/0/0 0/0/0 1/1/0 0/1/0 1/0/0 0/0/0 0/1/0 1/0/2 1/1/0 0/1/0 1/0/0 0/0/0 1/1/0 0/1/0 1/0/0 | before the first roll, 0.50, 0.67, 0.50, 0.50, 0.00, 0.50, 0.67, 0.00, 0.50, 0.00, 0.50 |
| c8-t32-a | 10 rolls | 10 syncs | 0/0/9 1/1/1 0/0/0 0/1/1 1/0/0 0/0/11 1/0/0 0/1/0 1/0/0 0/0/0 0/1/3 1/0/3 0/1/0 1/0/0 0/0/1 1/0/10 0/0/1 0/2/0 1/0/0 0/0/0 0/0/16 0/0/3 0/1/10 1/0/2 0/1/3 1/0/2 0/1/1 | 0.00, 0.67, 0.50, 0.67, 0.50, 0.67, 0.67, 0.80, 0.50, 0.50 |
| c8-t32-b | 9 rolls | 9 syncs | 0/0/8 0/1/9 1/0/2 0/0/0 0/1/0 0/0/1 1/0/20 0/0/8 0/1/1 1/0/0 0/1/1 1/0/13 0/0/3 0/1/1 1/0/0 0/0/4 0/1/9 1/0/8 0/0/0 0/1/1 0/0/29 1/1/9 1/0/0 0/1/0 0/0/0 1/0/1 0/0/7 | before the first roll, 0.50, 0.67, 0.50, 0.67, 0.67, 0.50, 0.00, 0.33 |
| c8-t32-floor | 16 rolls | 0 syncs | 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 | - |
| c8-t32-logalone | 12 rolls | 11 syncs | 0/1/0 1/0/0 0/1/1 0/0/24 1/0/6 1/0/2 0/1/1 1/0/0 0/1/1 0/0/0 1/0/0 0/1/0 1/0/0 0/1/0 1/0/0 0/0/0 1/1/0 0/1/0 1/0/0 0/1/0 1/0/0 0/0/3 1/0/0 0/0/0 0/1/0 1/0/0 0/1/0 | before the first roll, 0.33, 0.50, 0.33, 0.50, 0.50, 0.00, 0.50, 0.50, 0.67, 0.33 |
| c1-t32-a | 7 rolls | 6 syncs | 0/0/0 0/0/1 1/0/0 0/0/2 0/1/3 1/0/1 0/0/0 0/0/0 0/1/0 1/0/1 0/0/5 0/0/2 0/1/1 1/0/1 0/0/3 0/1/0 0/0/0 1/0/0 0/0/7 0/1/8 1/0/2 0/0/0 0/0/1 1/0/1 0/0/2 0/1/0 0/0/0 | 0.67, 0.75, 0.75, 0.50, 0.67, 0.67 |
| c1-t32-b | 8 rolls | 6 syncs | 1/0/4 0/0/0 0/1/1 1/0/3 0/0/5 0/0/9 0/1/1 1/0/3 0/0/0 0/1/0 0/0/3 1/0/3 0/0/8 0/1/1 0/0/0 1/0/1 0/0/5 1/0/0 0/0/0 0/0/0 0/1/3 1/0/1 0/0/2 0/1/0 0/0/1 1/0/5 0/0/5 | 0.67, 0.75, 0.50, 0.50, 0.75, 0.50 |
| c1-t32-wcpu | 7 rolls | 7 syncs | 0/0/0 0/1/0 0/0/2 1/0/6 0/0/14 0/1/12 0/0/3 1/0/1 0/0/3 0/1/0 1/0/0 0/0/0 0/0/1 0/1/2 1/0/4 0/0/0 0/0/0 0/1/1 1/0/5 0/0/0 0/0/0 0/1/5 1/0/0 0/0/1 0/1/0 1/0/0 0/0/0 | before the first roll, 0.50, 0.67, 0.75, 0.75, 0.75, 0.67 |
| c1-t32-floor | 10 rolls | 0 syncs | 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 0/0/0 | - |
| c1-t32-logalone | 8 rolls | 6 syncs | 0/0/0 0/0/1 1/0/0 0/0/1 0/0/0 1/0/0 0/0/0 0/1/0 1/0/0 0/0/0 0/1/0 1/0/0 0/0/0 0/1/0 0/0/3 1/0/3 0/0/6 0/1/0 1/0/0 0/0/0 0/1/0 0/0/0 1/0/0 0/0/0 0/1/1 1/0/8 0/0/16 | 0.67, 0.67, 0.50, 0.67, 0.50, 0.67 |
| c4-t8-a | 7 rolls | 8 syncs | 0/0/19 0/0/7 0/1/6 1/0/2 0/0/0 0/1/0 0/0/2 1/0/11 0/0/1 0/1/0 0/0/0 1/0/1 0/0/10 0/2/0 1/0/0 0/0/1 0/1/4 0/0/9 1/0/0 0/0/1 0/1/1 0/0/3 1/0/9 0/0/0 0/1/0 0/0/15 1/0/13 | before the first roll, 0.50, 0.50, 0.67, 0.67, 0.50, 0.50, 0.50 |

- **A sync of 262 ms and over for nearly every roll, and none on the
  floor**: 6 to 12 a cell against 7 to 13 rolls on the disk; 0 against 10
  to 21 rolls on tmpfs.
- **They sit where the body is built, not at the roll**: of the 106
  placed after a roll, 92 are at 0.50 to 0.80 of their segment, 8 in the
  roll's own second and 6 at 0.33 to 0.40. The stream asks for the next
  body "past half a segment" (`src/wal/stream.cpp`, in `Append`); the
  rolls' own hold sums to 18 to 102 ms over a window
  (`wal_roll_hold_us`), a roll's sync is 0 to 459 µs in the mean, and
  every roll found its body ready (the table above).
- **What the body is** (`src/wal/file_log_device.cpp`, `BuildBody` and
  `Prewrite`, on the device's preparer thread): `posix_fallocate` of
  64 MiB, 64 writes of 1 MiB of zeros through the page cache, one `fsync`.
  It is off every commit's thread and on the commit's device.

`syncbench`'s lone syncer alone, then beside a thread that builds such a
body every two seconds (`one+body`), then with the body's writeback spread
out - `fdatasync` after each 1 MiB (`one+body-datasync`) or
`sync_file_range` after each (`one+body-range`):

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 13,128 syncs/s | 53 µs | 76 µs | 221 µs | - | - | 140 µs | 529 µs | 4,703 µs |
| 4096 B, 200 µs | one+body | 6,403 syncs/s | 53 µs | 164 µs | 340 µs | - | - | 784 µs | 29,662 µs | 358,573 µs |
| 4096 B, 200 µs | one | 9,641 syncs/s | 53 µs | 104 µs | 227 µs | - | - | 151 µs | 258,355 µs | 2,143,292 µs |
| 4096 B, 200 µs | one+body | 5,992 syncs/s | 53 µs | 169 µs | 433 µs | - | - | 1,652 µs | 43,557 µs | 567,019 µs |
| 4096 B, 200 µs | one+body-datasync | 7,174 syncs/s | 53 µs | 139 µs | 945 µs | - | - | 256 µs | 29,388 µs | 536,537 µs |
| 4096 B, 200 µs | one+body-range | 6,772 syncs/s | 53 µs | 148 µs | 970 µs | - | - | 422 µs | 33,645 µs | 464,615 µs |
| 4096 B, 200 µs | one | 9,477 syncs/s | 53 µs | 105 µs | 256 µs | - | - | 153 µs | 1,863 µs | 11,246 µs |

| write, gap | phase | syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 157,540 syncs | 157373 syncs, 11.5 s (96 % of the syncs' time) | 166 syncs, 0.4 s (3 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 1 syncs, 0.1 s (1 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one+body | 76,834 syncs | 76400 syncs, 5.7 s (46 % of the syncs' time) | 41 syncs, 0.1 s (1 % of the syncs' time) | 376 syncs, 4.2 s (34 % of the syncs' time) | 12 syncs, 0.3 s (2 % of the syncs' time) | 5 syncs, 2.3 s (18 % of the syncs' time) | 5 bodies | 4,597 µs | 488,044 µs | 5 syncs | 5 syncs |
| 4096 B, 200 µs | one | 115,690 syncs | 115555 syncs, 8.5 s (71 % of the syncs' time) | 87 syncs, 0.2 s (2 % of the syncs' time) | 42 syncs, 0.4 s (4 % of the syncs' time) | 3 syncs, 0.2 s (2 % of the syncs' time) | 3 syncs, 2.6 s (22 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one+body | 71,906 syncs | 71297 syncs, 5.4 s (44 % of the syncs' time) | 241 syncs, 0.5 s (4 % of the syncs' time) | 329 syncs, 3.6 s (30 % of the syncs' time) | 35 syncs, 1.0 s (8 % of the syncs' time) | 4 syncs, 1.7 s (14 % of the syncs' time) | 5 bodies | 4,691 µs | 406,037 µs | 5 syncs | 5 syncs |
| 4096 B, 200 µs | one+body-datasync | 86,084 syncs | 85087 syncs, 6.5 s (54 % of the syncs' time) | 688 syncs, 1.0 s (8 % of the syncs' time) | 302 syncs, 3.4 s (28 % of the syncs' time) | 6 syncs, 0.7 s (6 % of the syncs' time) | 1 syncs, 0.4 s (3 % of the syncs' time) | 4 bodies | 600,526 µs | 188 µs | 3 syncs | 3 syncs |
| 4096 B, 200 µs | one+body-range | 81,264 syncs | 80043 syncs, 6.1 s (50 % of the syncs' time) | 957 syncs, 1.7 s (14 % of the syncs' time) | 253 syncs, 2.9 s (24 % of the syncs' time) | 9 syncs, 0.9 s (7 % of the syncs' time) | 2 syncs, 0.6 s (5 % of the syncs' time) | 5 bodies | 282,588 µs | 5,602 µs | 5 syncs | 0 syncs |
| 4096 B, 200 µs | one | 113,723 syncs | 113349 syncs, 8.5 s (70 % of the syncs' time) | 69 syncs, 0.2 s (1 % of the syncs' time) | 305 syncs, 3.4 s (28 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |

- **Reproduced outside the engine**: in the two `one+body` phases every
  sync of 131 ms and over overlaps a body's build, 10 of 10, one a body;
  a body's `fsync` takes 406 to 488 ms. The lone phase before the first
  has none of that length. Over all four phases with bodies it is 13 of
  18: 3 of 3 with `fdatasync` after each 1 MiB, and **0 of 5 with
  `sync_file_range` after each**, whose five long syncs began and ended
  outside every build's calls (that call starts the writeback and does
  not wait for it, so the device is still writing a body after its build
  returned - `[assumed]` as the reason).
- **A lone phase stalled with no body beside it**: the second pass's
  first lone phase has four syncs of 131 ms and over - 145, 362, 994 and
  1,270 ms, 2.8 s in all - with nothing of this session writing the
  device but the syncer's own 4 KiB writes. **Not explained**; it follows
  the first body pass by 70 s. A sync of that length is therefore not a
  body's alone on this device, and the cells' evidence for the body is
  the count against the rolls, the place in the segment, and the floor.
- **The 8.2 to 16.4 ms class rises with the bodies in the first pass and
  not clearly in the second**: 0 syncs alone and 376 beside five bodies
  in the first; 42 alone, 329 beside five bodies, and 305 alone again
  after the body phases in the second. The cells cannot say (cause 1).
  Whether a body's 64 MiB brings that mode on is **not determined**.
- **Spreading the build out is not shown to help**: the syncs of 262 ms
  and over sum to 1.7 s in `one+body` against 0.4 and 0.6 s in the two
  paced phases, one pass, 4 or 5 bodies a phase, beside a lone phase that
  itself had 2.6 s of them in three syncs. Not determined.

In `c4-t32-logalone` the device was written 69.3 MiB/s where the log's
records are 29.7 MiB/s; 13 bodies of 64 MiB in 27 s are 30.8 MiB/s.

## Cause 3: the data file's syncs

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c4-t32-a | 940 syncs (2.0 %) | 60.5 % | 193 syncs (20.5 %) | 44470 syncs (94.3 %) | 654 syncs (1.5 %) | 2.1 % | 31.7 % |
| c4-t32-b | 905 syncs (1.9 %) | 61.3 % | 241 syncs (26.6 %) | 46289 syncs (95.0 %) | 635 syncs (1.4 %) | 2.1 % | 37.6 % |
| c4-t32-c | 787 syncs (2.3 %) | 67.3 % | 237 syncs (30.1 %) | 31902 syncs (91.5 %) | 580 syncs (1.8 %) | 2.6 % | 36.5 % |
| c4-t32-d | 959 syncs (1.9 %) | 63.1 % | 243 syncs (25.3 %) | 47236 syncs (95.7 %) | 818 syncs (1.7 %) | 2.3 % | 37.5 % |
| c4-t32-floor | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 162551 syncs (100.0 %) | 27398 syncs (16.9 %) | 16.9 % | 18.8 % |
| c4-t32-logalone | 845 syncs (1.4 %) | 57.4 % | 48 syncs (5.7 %) | 56571 syncs (96.2 %) | 2149 syncs (3.8 %) | 3.8 % | 62.9 % |
| c8-t32-a | 967 syncs (2.4 %) | 68.5 % | 259 syncs (26.8 %) | 37076 syncs (93.8 %) | 896 syncs (2.4 %) | 3.5 % | 47.5 % |
| c8-t32-b | 942 syncs (2.9 %) | 71.7 % | 269 syncs (28.6 %) | 29387 syncs (91.9 %) | 741 syncs (2.5 %) | 3.8 % | 44.4 % |
| c8-t32-floor | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 130718 syncs (100.0 %) | 25386 syncs (19.4 %) | 19.4 % | 22.7 % |
| c8-t32-logalone | 907 syncs (1.5 %) | 58.6 % | 60 syncs (6.6 %) | 59302 syncs (95.9 %) | 3469 syncs (5.8 %) | 6.0 % | 75.6 % |
| c1-t32-a | 352 syncs (6.4 %) | 38.1 % | 151 syncs (42.9 %) | 101 syncs (1.8 %) | 6 syncs (5.9 %) | 14.1 % | 34.3 % |
| c1-t32-b | 463 syncs (9.2 %) | 46.5 % | 216 syncs (46.7 %) | 128 syncs (2.5 %) | 11 syncs (8.6 %) | 16.5 % | 42.1 % |
| c1-t32-wcpu | 639 syncs (2.2 %) | 70.5 % | 151 syncs (23.6 %) | 26827 syncs (93.1 %) | 927 syncs (3.5 %) | 4.4 % | 27.7 % |
| c1-t32-floor | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 69553 syncs (100.0 %) | 8985 syncs (12.9 %) | 12.9 % | 18.3 % |
| c1-t32-logalone | 305 syncs (4.8 %) | 34.4 % | 51 syncs (16.7 %) | 375 syncs (5.9 %) | 6 syncs (1.6 %) | 13.8 % | 42.1 % |
| c4-t8-a | 863 syncs (1.9 %) | 64.1 % | 133 syncs (15.4 %) | 43291 syncs (94.1 %) | 350 syncs (0.8 %) | 1.2 % | 20.4 % |

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c4-t32-a | 874 syncs, 148 of them beside | 57 syncs, 44 of them beside | 9 syncs, 1 of them beside | 4,338 µs | 469 µs | 16.7 % | 85.1 % of what it was |
| c4-t32-b | 826 syncs, 180 of them beside | 69 syncs, 59 of them beside | 10 syncs, 2 of them beside | 5,640 µs | 428 µs | 21.7 % | 80.0 % of what it was |
| c4-t32-c | 664 syncs, 160 of them beside | 113 syncs, 76 of them beside | 10 syncs, 1 of them beside | 6,487 µs | 596 µs | 22.6 % | 79.5 % of what it was |
| c4-t32-d | 857 syncs, 170 of them beside | 93 syncs, 72 of them beside | 9 syncs, 1 of them beside | 4,495 µs | 431 µs | 19.5 % | 82.4 % of what it was |
| c4-t32-floor | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 17.2 % | 99.5 % of what it was |
| c4-t32-logalone | 799 syncs, 48 of them beside | 34 syncs, 0 of them beside | 12 syncs, 0 of them beside | 449 µs | 444 µs | 3.9 % | 100.0 % of what it was |
| c8-t32-a | 880 syncs, 188 of them beside | 77 syncs, 69 of them beside | 10 syncs, 2 of them beside | 5,254 µs | 490 µs | 28.1 % | 74.5 % of what it was |
| c8-t32-b | 798 syncs, 174 of them beside | 135 syncs, 94 of them beside | 9 syncs, 1 of them beside | 5,561 µs | 631 µs | 26.0 % | 77.0 % of what it was |
| c8-t32-floor | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 19.9 % | 99.4 % of what it was |
| c8-t32-logalone | 858 syncs, 58 of them beside | 38 syncs, 0 of them beside | 11 syncs, 2 of them beside | 601 µs | 399 µs | 8.8 % | 97.1 % of what it was |
| c1-t32-a | 305 syncs, 132 of them beside | 41 syncs, 19 of them beside | 6 syncs, 0 of them beside | 6,458 µs | 4,668 µs | 18.5 % | 94.9 % of what it was |
| c1-t32-b | 393 syncs, 179 of them beside | 64 syncs, 37 of them beside | 6 syncs, 0 of them beside | 7,405 µs | 4,888 µs | 23.0 % | 92.2 % of what it was |
| c1-t32-wcpu | 572 syncs, 126 of them beside | 60 syncs, 24 of them beside | 7 syncs, 1 of them beside | 3,110 µs | 531 µs | 21.3 % | 82.4 % of what it was |
| c1-t32-floor | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 µs | 0 µs | 14.1 % | 98.7 % of what it was |
| c1-t32-logalone | 260 syncs, 38 of them beside | 39 syncs, 12 of them beside | 6 syncs, 1 of them beside | 3,773 µs | 4,281 µs | 12.4 % | 101.7 % of what it was |
| c4-t8-a | 740 syncs, 76 of them beside | 115 syncs, 57 of them beside | 8 syncs, 0 of them beside | 6,665 µs | 494 µs | 13.7 % | 87.3 % of what it was |

- **H2's refuter**: at 4 and 8 cores and 32 terminals 20.5 to 30.1 % of
  the log syncs of 8.2 ms and over began beside a data-file sync against
  1.4 to 2.5 % of those under 512 µs (15.4 against 0.8 % at 8 terminals;
  42.9 and 46.7 against 5.9 and 8.6 % at one core). H2 stands.
- **Which class is theirs**: of the syncs of 16.4 to 262 ms, 67 to 90 %
  began beside a data-file sync; of those of 8.2 to 16.4 ms, 17 to 24 %;
  of those of 262 ms and over, 1 or 2 of each cell's 9 or 10 (the table
  under "Each span's time by how long it was"). With the data file on
  tmpfs the 16.4 to 262 ms class is 34 and 38 syncs a window against 57
  to 135.
- **Its size**: 70 to 80 % of the long syncs begin with no data-file sync
  near. Those begun beside one are 4.3 to 6.5 ms in the mean against 0.43
  to 0.63 ms, and carry 16.7 to 28.1 % of the log syncs' time; were they
  as long as the others the syncs' time would be 74.5 to 85.1 % of what
  it was.
- **When**: the data file makes 10 syncs or more in 7 to 11 of a
  window's 27 seconds (the checkpoint's cadence is 5 s and a run of its
  syncs straddles samples), 10 to 85 of them in such a second; the
  second with the fewest log syncs is one of them in four of the six
  runs (41 to 250 log syncs against 453 to 1,503 in the fewest other
  second). A second is too coarse to say more.

What a sync covered, by its length - a long sync is not long for what it
carries (24,203 to 37,202 B in the 8.2 to 16.4 ms class against 14,713 to
17,641 B under 512 µs at 4 and 8 cores and 32 terminals, for a length 16
times as long at the least):

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c4-t32-a | 15,402 B | 38,387 B | 26,459 B | 168,542 B |
| c4-t32-b | 15,509 B | 36,890 B | 27,992 B | 190,308 B |
| c4-t32-c | 17,497 B | 28,364 B | 36,518 B | 125,390 B |
| c4-t32-d | 14,713 B | 28,722 B | 24,203 B | 149,438 B |
| c4-t32-floor | 8,806 B | - | - | - |
| c4-t32-logalone | 14,194 B | 18,541 B | 11,662 B | 54,509 B |
| c8-t32-a | 15,577 B | 51,793 B | 35,614 B | 151,749 B |
| c8-t32-b | 17,641 B | 39,603 B | 37,202 B | 99,470 B |
| c8-t32-floor | 8,286 B | - | - | - |
| c8-t32-logalone | 13,132 B | 25,288 B | 10,127 B | 67,310 B |
| c1-t32-a | 41,422 B | 95,469 B | 114,109 B | 127,857 B |
| c1-t32-b | 48,836 B | 99,285 B | 117,246 B | 100,823 B |
| c1-t32-wcpu | 15,571 B | 29,951 B | 30,694 B | 71,598 B |
| c1-t32-floor | 9,713 B | - | - | - |
| c1-t32-logalone | 24,655 B | 90,876 B | 104,259 B | 106,474 B |
| c4-t8-a | 10,275 B | 12,665 B | 13,494 B | 45,286 B |

## The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c4-t32-a | CPU 3 | 16.9 ms/s | 28 µs |
| c4-t32-b | CPU 1 | 17.4 ms/s | 29 µs |
| c4-t32-c | CPU 1 | 12.8 ms/s | 24 µs |
| c4-t32-d | CPU 3 | 17.2 ms/s | 24 µs |
| c4-t32-floor | CPU 2 | 17.5 ms/s | 14 µs |
| c4-t32-logalone | CPU 3 | 20.3 ms/s | 27 µs |
| c8-t32-a | CPU 7 | 14.6 ms/s | 8 µs |
| c8-t32-b | CPU 4 | 12.5 ms/s | 9 µs |
| c8-t32-floor | CPU 0 | 14.5 ms/s | 3 µs |
| c8-t32-logalone | CPU 6 | 21.7 ms/s | 8 µs |
| c1-t32-a | CPU 0 | 3.3 ms/s | 2,947 µs |
| c1-t32-b | CPU 0 | 3.1 ms/s | 2,889 µs |
| c1-t32-wcpu | CPU 1 | 5.0 ms/s | 1 µs |
| c1-t32-floor | CPU 0 | 0.8 ms/s | 2 µs |
| c1-t32-logalone | CPU 0 | 3.7 ms/s | 2,815 µs |
| c4-t8-a | CPU 0 | 13.9 ms/s | 10 µs |

## The microbenchmarks for H4 and H5

The first pass, three write shapes (4 KiB and 16 KiB every 200 µs, 4 KiB
with no gap), each `one`, `two`, `twofd`, `one` again, then H5's rounds:

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 8,770 syncs/s | 53 µs | 114 µs | 253 µs | - | - | 156 µs | 2,607 µs | 13,283 µs |
| 4096 B, 200 µs | two | 9,188 syncs/s | 88 µs | 218 µs | 447 µs | 96 % | 43 µs | 536 µs | 3,959 µs | 15,625 µs |
| 4096 B, 200 µs | twofd | 8,037 syncs/s | 89 µs | 249 µs | 10,486 µs | 95 % | 43 µs | 1,817 µs | 3,883 µs | 13,543 µs |
| 4096 B, 200 µs | one | 3,127 syncs/s | 53 µs | 320 µs | 10,857 µs | - | - | 4,223 µs | 4,753 µs | 12,554 µs |
| 16384 B, 200 µs | one | 4,037 syncs/s | 53 µs | 248 µs | 2,265 µs | - | - | 2,027 µs | 10,668 µs | 168,935 µs |
| 16384 B, 200 µs | two | 14 syncs/s | 39,280 µs | 139,601 µs | 1,014,619 µs | 93 % | 23,394 µs | 810,676 µs | 770,289 µs | 1,747,971 µs |
| 16384 B, 200 µs | twofd | 6,891 syncs/s | 93 µs | 291 µs | 10,648 µs | 97 % | 43 µs | 2,590 µs | 3,891 µs | 13,046 µs |
| 16384 B, 200 µs | one | 4,505 syncs/s | 53 µs | 222 µs | 2,749 µs | - | - | 1,620 µs | 4,961 µs | 50,894 µs |
| 4096 B, 0 µs | one | 1 syncs/s | 1,882,505 µs | 1,456,626 µs | 2,144,614 µs | - | - | 3,423,600 µs | 3,393,614 µs | 4,784,907 µs |
| 4096 B, 0 µs | two | 1 syncs/s | 2,281,235 µs | 2,634,186 µs | 2,604,179 µs | 67 % | 2,057,636 µs | 2,560,397 µs | 2,838,325 µs | 4,655,706 µs |
| 4096 B, 0 µs | twofd | 2 syncs/s | 1,006,410 µs | 1,384,659 µs | 2,601,404 µs | 62 % | 186,981 µs | 2,657,444 µs | 2,761,154 µs | 4,659,282 µs |
| 4096 B, 0 µs | one | 1 syncs/s | 851,576 µs | 1,255,434 µs | 2,255,106 µs | - | - | 3,118,512 µs | 3,223,229 µs | 4,505,768 µs |

| bytes | rounds | write + fdatasync p50 | mean | p99 | RWF_DSYNC write p50 | mean | p99 |
|---|---|---|---|---|---|---|---|
| 4,096 B | 1,500 rounds | 115 µs | 470 µs | 13,162 µs | 115 µs | 438 µs | 13,015 µs |
| 16,384 B | 1,500 rounds | 112 µs | 382 µs | 13,215 µs | 112 µs | 390 µs | 13,279 µs |
| 65,536 B | 1,500 rounds | 142 µs | 676 µs | 13,447 µs | 142 µs | 675 µs | 13,475 µs |
| 4,096 B | 1,500 rounds | 115 µs | 340 µs | 2,576 µs | 116 µs | 277 µs | 1,275 µs |
| 16,384 B | 1,500 rounds | 111 µs | 339 µs | 10,688 µs | 111 µs | 331 µs | 10,650 µs |
| 65,536 B | 1,500 rounds | 129 µs | 576 µs | 11,058 µs | 129 µs | 574 µs | 10,962 µs |
| 4,096 B | 1,500 rounds | 109 µs | 1,278 µs | 13,295 µs | 109 µs | 381 µs | 13,269 µs |
| 16,384 B | 1,500 rounds | 111 µs | 392 µs | 13,347 µs | 111 µs | 381 µs | 13,322 µs |
| 65,536 B | 1,500 rounds | 144 µs | 757 µs | 16,325 µs | 150 µs | 762 µs | 16,375 µs |

The pass before the device sampler's (`x/`), the lone syncer for 20 s and
then the four phases, with each phase's syncs by length:

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 5,870 syncs/s | 53 µs | 170 µs | 1,052 µs | - | - | 1,027 µs | 4,266 µs | 23,105 µs |
| 4096 B, 200 µs | one | 5,901 syncs/s | 53 µs | 170 µs | 398 µs | - | - | 1,847 µs | 4,163 µs | 14,927 µs |
| 4096 B, 200 µs | two | 7,914 syncs/s | 93 µs | 253 µs | 3,092 µs | 96 % | 43 µs | 917 µs | 3,616 µs | 16,712 µs |
| 4096 B, 200 µs | twofd | 7,914 syncs/s | 92 µs | 253 µs | 3,148 µs | 96 % | 43 µs | 1,361 µs | 3,910 µs | 14,893 µs |
| 4096 B, 200 µs | one | 5,763 syncs/s | 53 µs | 174 µs | 1,899 µs | - | - | 1,018 µs | 3,692 µs | 15,802 µs |

| write, gap | phase | syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 117,393 syncs | 115522 syncs, 8.8 s (44 % of the syncs' time) | 1194 syncs, 1.7 s (8 % of the syncs' time) | 640 syncs, 8.7 s (44 % of the syncs' time) | 37 syncs, 0.8 s (4 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one | 47,209 syncs | 46868 syncs, 3.6 s (44 % of the syncs' time) | 18 syncs, 0.0 s (0 % of the syncs' time) | 321 syncs, 4.4 s (55 % of the syncs' time) | 2 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | two | 63,313 syncs | 61037 syncs, 6.7 s (42 % of the syncs' time) | 1838 syncs, 2.9 s (18 % of the syncs' time) | 370 syncs, 5.1 s (32 % of the syncs' time) | 68 syncs, 1.3 s (8 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | twofd | 63,316 syncs | 62049 syncs, 6.9 s (43 % of the syncs' time) | 679 syncs, 1.0 s (6 % of the syncs' time) | 580 syncs, 8.0 s (50 % of the syncs' time) | 8 syncs, 0.1 s (1 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one | 46,101 syncs | 45195 syncs, 3.5 s (44 % of the syncs' time) | 655 syncs, 1.0 s (12 % of the syncs' time) | 220 syncs, 3.0 s (37 % of the syncs' time) | 31 syncs, 0.5 s (7 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |

- **H4 as written**: a sync begun inside another ends 43 µs after the
  other's end in the median, in every pass at 4 KiB and 200 µs, where a
  lone sync is 53 µs. That is under "the first's end plus a lone sync's
  length" by 10 µs, so **H4 is not refuted**.
- **What H4 was asked for does not follow.** In the pass beside the
  device's counters two flushes are in flight (the flush time is 189.5 %
  of the wall time), each takes 186 µs against 90 and 94 µs, and the
  device completes 10,183 a second against 10,423 and 9,973: **the device
  serves them one after another**, as the census read in the block
  layer's source (`ge-s0-census.md` §3.4). From the caller each sync
  takes 88 to 94 µs in the median against 53 µs. Two syncers complete
  9,188, 7,914 and 10,176 syncs a second in the three passes where one
  completes 3,127 and 8,770, 5,763 to 5,901, and 10,338 and 10,796: no
  more in the pass with the counters, 5 % more than the better lone phase
  in the first, and 34 to 37 % more in the second, whose lone phases had
  the 10 ms class at 37 to 55 % of their time against 32 % in its `two`
  phase and 50 % in its `twofd`. The time from a write to the end of the
  first sync begun after it is not shorter with two syncers on one
  descriptor (mean 2,880 to 3,959 µs against 1,246 to 4,753 µs; p50 186
  to 917 µs against 146 to 4,223 µs), the phases differing more among
  themselves than the arms; on two descriptors its mean is 3,883 to
  91,635 µs.
  **E's bound above does not rest on this**: it is the time in events
  under 8.2 ms, whatever two syncers do with them.
- **The shapes that drown the device say nothing**: 4 KiB with no gap is
  one sync in 0.5 to 1.2 s in every phase, and the 16 KiB `two` phase ran 14
  syncs a second beside syncs of a second.
- **H5 is refuted**: the `RWF_DSYNC` write's median is the plain write
  plus `fdatasync`'s in 7 of 9 pairs (109 to 142 µs both), 1 µs above it
  in one and 6 µs above it in one, as the census read in the source
  (§3.5).

## H3's arithmetic on these cells

`E[S²] / (2 E[S])` from the log sync's buckets, as `ge-s0-census.md` §4.1
did on GC-S2's archive (`archive/ge/s0/ge-s0-h3.py`); the floor cells are
left out (a sync of 1 µs).

| cell | log syncs | `E[S]` | the formula, lower edge | spread evenly | upper edge | `w3_sync_wait` measured | the lower edge over the measurement |
|---|---|---|---|---|---|---|---|
| c4-t32-a | 47,173 syncs | 551 µs | 15,473 µs | 36,103 µs | 61,890 µs | 3,080 µs | 5.0 times |
| c4-t32-b | 48,732 syncs | 535 µs | 17,396 µs | 40,590 µs | 69,583 µs | 3,079 µs | 5.6 times |
| c4-t32-c | 34,861 syncs | 750 µs | 48,912 µs | 114,129 µs | 195,649 µs | 3,903 µs | 12.5 times |
| c4-t32-d | 49,358 syncs | 524 µs | 15,441 µs | 36,030 µs | 61,766 µs | 3,577 µs | 4.3 times |
| c4-t32-logalone | 58,811 syncs | 444 µs | 22,395 µs | 52,256 µs | 89,582 µs | 2,654 µs | 8.4 times |
| c8-t32-a | 39,508 syncs | 658 µs | 21,688 µs | 50,605 µs | 86,751 µs | 3,987 µs | 5.4 times |
| c8-t32-b | 31,978 syncs | 820 µs | 31,122 µs | 72,618 µs | 124,488 µs | 4,750 µs | 6.6 times |
| c8-t32-logalone | 61,816 syncs | 412 µs | 17,440 µs | 40,694 µs | 69,761 µs | 2,812 µs | 6.2 times |
| c1-t32-a | 5,463 syncs | 4,921 µs | 25,747 µs | 60,075 µs | 102,986 µs | 3,510 µs | 7.3 times |
| c1-t32-b | 5,058 syncs | 5,303 µs | 30,452 µs | 71,055 µs | 121,808 µs | 4,376 µs | 7.0 times |
| c1-t32-wcpu | 28,806 syncs | 644 µs | 38,078 µs | 88,848 µs | 152,311 µs | 4,147 µs | 9.2 times |
| c1-t32-logalone | 6,349 syncs | 4,211 µs | 28,595 µs | 66,723 µs | 114,382 µs | 3,228 µs | 8.9 times |
| c4-t8-a | 46,015 syncs | 566 µs | 21,432 µs | 50,007 µs | 85,727 µs | 1,573 µs | 13.6 times |

The formula's lower edge, a true bound, is 4.3 to 13.6 times the measured
`w3_sync_wait`, against a refuter of a third.

## The hypotheses

| | verdict | the figure |
|---|---|---|
| H1, sharing the device makes the long syncs | **not determined as written** (no second device); **the stand-in arm reads as the refuter would** | with the data file on tmpfs and the log alone on the disk, syncs of 8.2 ms and over carry 0.74 to 0.95 of the share of the syncs' time they carry shared (the refuter: above half) |
| H2, the long syncs follow the data file's syncs | **stands**, for one class of them | 20.5 to 30.1 % of the long syncs at 4 and 8 cores began beside a data-file sync against 1.4 to 2.5 % of the short ones; of the 16.4 to 262 ms class 67 to 90 %, of the 8.2 to 16.4 ms class 17 to 24 % |
| H3, W3 is the length-weighted rest of the sync in flight | **refuted** again | the formula at its lower edge is 4.3 to 13.6 times the measured `w3_sync_wait` (refuted beyond a third) |
| H4, a second `fdatasync` is served while the first is in flight | **not refuted as written; the device serves the two one after another** | it ends 43 µs after the other's end against a lone sync's 53 µs; at the device two flushes in flight take 186 µs each against 90 µs and 10,183 complete a second against 10,423 (one pass with the counters) |
| H5, an `RWF_DSYNC` write is faster than a write and an `fdatasync` | **refuted** | medians, the `RWF_DSYNC` write first: 109 to 116 against 109 to 115 µs at 4 KiB, 111 to 112 against 111 to 112 µs at 16 KiB, 129 to 150 against 129 to 144 µs at 64 KiB |
| H6, at one core the writer's CPU is most of W3 | **refuted** | `w3_sync_wait` 4,147 µs with the writer on its own CPU against 3,510 and 4,376 µs (refuted under a fall of half); `w4_sync` falls 69 % and the rate does not rise |

## Which candidates GE-R1 leaves

The bar is GE-Q2 (a), `[provisional]`: `w3_sync_wait` + `w4_sync` a commit
down by a third at 4 and 8 cores and 32 terminals, beyond the A/A spread.

| candidate | what it can take, bounded here | spiked? |
|---|---|---|
| D, the log on a device of its own | **not determined**: no second device. The log-alone arm, which is not D: the two spans 35 % under the better shared run at 8 cores (4,110 against 6,315 µs; that pair's spread is 18 %); 15 % under the best shared run at 4 cores (3,959 against 4,632 µs; 23 % under the four runs' mean) and 10 % at 1 (7,397 against 8,189 µs), **both inside their cells' A/A spreads** (38 % and 11 %) and no result; one run a cell. On the floor they are gone | no code to spike. Not shown to clear the bar at 4 cores on this arm |
| E, a second sync in flight | **at most 15 to 25 %** of the two spans (11 to 17 % by the estimate): the part of them in events under 8.2 ms. An event of 8.2 ms and over is behind the device's flush mode, a body's build or a data-file sync, and a second `fdatasync` on the device waits for each as the first does - in `syncbench` two syncers have the 10 ms class at 11 to 50 % of their time as one has it at 0 to 55 % - `[assumed]` for the body and the data-file sync, measured for the flush mode | **no** (GE-R1: under the bar in every cell) |
| F, a write durable when it returns | no device time (H5); in the form of GE-Q7 (a), one write at a time on the writer's thread, a record still waits out the write in flight and then its own; several at once meet E's bound | **no** (GE-R1; GE-R2 puts F after E) |
| G (not in the order), the next segment's body not built beside the commit's syncs | **bounded neither way.** Its own class, 262 ms and over: 20 to 30 % of the two spans by the estimate, 14 to 38 % by the buckets' edges. Not in that class and not measured: the commits that wait out a long sync's end, the larger syncs after a stall, and whether the bodies' writes bring on the 10 ms class (38 to 48 %). Beside the mean: the longest transaction, 0.4 to 1.2 s against 37 to 53 ms on the floor | **not bounded under the bar.** CLA proposes GE-S3 measures it with a binary that builds no body inside a window (the order's §5a) |
| (not in the order) the one-core writer's CPU, KG-499 | the two spans 31 to 38 % down with the writer on a second CPU, the rate unchanged, the run-queue and lock waits doubled and more | a placement arm, measured; FA-S4's policy is not re-opened (GE-Q5 (a)) |

## Waits (last run)

Each cell ran `ash_interval_ms = 100` and kept its waits; for a cell run
more than once the last run is `-b` (`c4-t32-d` at 4 cores). `sys.ash` at
10 Hz over the timed window (the sampler never shows ON_CPU - CPU reads as
RUNNABLE `cpu.on_cpu` - and never samples `idle.client`), and eqbench's
exact `sys.wait_stats` deltas over the mix beside it. The raw reads are
each cell's `window.json` and `out.json`.

| cell | rate | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush`, `sched.run_queue`, `app.lock_wait` |
|---|---|---|---|---|---|---|---|
| c4-t32-a | 4,438 tps | 28 s | 8,504 samples (0 late) | Commit 67 %, CPU 25 %, Application 7 %, System I/O 1 % | commit.wal_flush 67 %, cpu.on_cpu 25 %, app.lock_wait 7 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 18 %, 2: 17 %, 3: 17 % | 4,491 µs, 696 µs, 480 µs |
| c4-t32-b | 4,608 tps | 28 s | 8,467 samples (0 late) | Commit 65 %, CPU 27 %, Application 8 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 17 %, 2: 15 %, 3: 16 % | 4,207 µs, 706 µs, 488 µs |
| c4-t32-c | 3,506 tps | 28 s | 8,602 samples (0 late) | Commit 72 %, CPU 21 %, Application 6 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 21 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 18 %, 2: 18 %, 3: 17 % | 6,339 µs, 712 µs, 489 µs |
| c4-t32-d | 4,159 tps | 28 s | 8,463 samples (39 late) | Commit 63 %, CPU 29 %, Application 8 %, System I/O 1 % | commit.wal_flush 63 %, cpu.on_cpu 29 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 17 %, 3: 15 % | 4,680 µs, 780 µs, 547 µs |
| c4-t32-floor | 8,776 tps | 28 s | 7,936 samples (0 late) | CPU 71 %, Application 25 %, Commit 4 %, System I/O 1 % | cpu.on_cpu 71 %, app.lock_wait 25 %, commit.wal_flush 4 %, sysio.checkpoint 1 % | 0: 1 %, 1: 1 %, 2: 1 %, 3: 1 % | 80 µs, 968 µs, 757 µs |
| c4-t32-logalone | 4,785 tps | 28 s | 8,444 samples (0 late) | Commit 63 %, CPU 29 %, Application 8 %, System I/O 0 % | commit.wal_flush 63 %, cpu.on_cpu 29 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 16 %, 3: 15 % | 3,793 µs, 749 µs, 537 µs |
| c8-t32-a | 3,748 tps | 28 s | 8,260 samples (55 late) | Commit 75 %, CPU 18 %, Application 6 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 18 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 9 %, 1: 10 %, 2: 9 %, 3: 10 %, 4: 9 %, 5: 10 %, 6: 9 %, 7: 10 % | 5,733 µs, 390 µs, 514 µs |
| c8-t32-b | 3,263 tps | 28 s | 8,341 samples (0 late) | Commit 78 %, CPU 15 %, Application 6 %, System I/O 1 % | commit.wal_flush 78 %, cpu.on_cpu 15 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 8 %, 1: 10 %, 2: 10 %, 3: 11 %, 4: 11 %, 5: 9 %, 6: 10 %, 7: 9 % | 7,149 µs, 375 µs, 477 µs |
| c8-t32-floor | 6,261 tps | 28 s | 6,949 samples (0 late) | CPU 67 %, Application 29 %, Commit 3 %, System I/O 1 % | cpu.on_cpu 67 %, app.lock_wait 29 %, commit.wal_flush 3 %, sysio.checkpoint 1 % | 0: 0 %, 1: 0 %, 2: 0 %, 3: 0 %, 4: 0 %, 5: 0 %, 6: 0 %, 7: 1 % | 55 µs, 782 µs, 1,106 µs |
| c8-t32-logalone | 4,577 tps | 28 s | 8,031 samples (0 late) | Commit 68 %, CPU 23 %, Application 8 %, System I/O 0 % | commit.wal_flush 68 %, cpu.on_cpu 23 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 8 %, 1: 9 %, 2: 8 %, 3: 9 %, 4: 9 %, 5: 8 %, 6: 8 %, 7: 9 % | 3,925 µs, 453 µs, 585 µs |
| c1-t32-a | 2,838 tps | 28 s | 8,870 samples (0 late) | Commit 73 %, CPU 22 %, Application 4 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 22 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 73 % | 8,246 µs, 1,106 µs, 335 µs |
| c1-t32-b | 2,628 tps | 28 s | 8,945 samples (0 late) | Commit 77 %, CPU 18 %, Application 3 %, System I/O 2 % | commit.wal_flush 77 %, cpu.on_cpu 18 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 77 % | 9,104 µs, 1,127 µs, 348 µs |
| c1-t32-wcpu | 2,593 tps | 28 s | 8,854 samples (0 late) | CPU 49 %, Commit 36 %, Application 14 %, System I/O 1 % | cpu.on_cpu 49 %, commit.wal_flush 36 %, app.lock_wait 14 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 36 % | 5,543 µs, 2,505 µs, 1,352 µs |
| c1-t32-floor | 3,947 tps | 28 s | 8,817 samples (0 late) | CPU 76 %, Application 21 %, Commit 3 %, System I/O 0 % | cpu.on_cpu 76 %, app.lock_wait 21 %, commit.wal_flush 3 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | 0: 3 % | 125 µs, 3,039 µs, 1,554 µs |
| c1-t32-logalone | 3,028 tps | 28 s | 8,847 samples (0 late) | Commit 70 %, CPU 25 %, Application 4 %, System I/O 1 % | commit.wal_flush 70 %, cpu.on_cpu 25 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 70 % | 7,361 µs, 1,170 µs, 368 µs |
| c4-t8-a | 2,620 tps | 28 s | 1,980 samples (0 late) | Commit 84 %, CPU 14 %, System I/O 2 % | commit.wal_flush 84 %, cpu.on_cpu 14 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 21 %, 1: 20 %, 2: 21 %, 3: 21 % | 2,305 µs, 16 µs, 0 µs |

`commit.wal_flush` is 63 to 78 % of the sampled states on the shared
device at 32 terminals, at 2,628 to 4,608 tps, and 3 to 4 % on the floor,
at 3,947 to 8,776 tps, where `cpu.on_cpu` is 67 to 76 % and
`app.lock_wait` 21 to 29 %: the floor's rate is bounded by CPU and locks,
the device's by the commit's wait. With the writer on its own CPU at one
core `commit.wal_flush` is 36 % and the rate is no higher (2,593 tps).

## Against GC-S2's cells of the same shapes

GC-S2's second pass (`2ea8e01b1`, `v3.5.3-283-g2ea8e01b1`,
`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`),
62 commits and the milestone GA before `3ddad5856`; the same harness, build
recipe and cell, one run a cell there.

| cell | rate, GC-S2 | rate, here | `w3_sync_wait` + `w4_sync`, GC-S2 | here | a log sync, mean, GC-S2 | here |
|---|---|---|---|---|---|---|
| c4-t32 | 2,268 tps | 3,506 to 4,608 tps (four runs) | 11,043 µs | 4,632 to 6,380 µs | 1,324 µs | 524 to 750 µs |
| c8-t32 | 2,990 tps | 3,263 and 3,748 tps | 8,489 µs | 6,315 and 7,482 µs | 905 µs | 658 and 820 µs |
| c1-t32 | 2,390 tps | 2,628 and 2,838 tps | 10,085 µs | 8,189 and 9,075 µs | 5,739 µs | 4,921 and 5,303 µs |
| c4-t8 | 2,452 tps | 2,620 tps | 2,661 µs | 2,429 µs | 626 µs | 566 µs |

**No delta is attributed.** GC-S2's file reads two runs of one shape 32
to 40 % apart and gives its rates no weight; GA's packed row records,
which shorten the log, lie between the two commits; and this file's own
four runs of `c4-t32` differ by 31 % in rate. The spans' shares
agree: `w3_sync_wait` and `w4_sync` are 98.6 to 99.2 % of the wait here
and 98.9 to 99.3 % there.

## What it means for the engine

- **The commit's wait on this host is the device's**, and the engine's own
  part of it is 53 to 136 µs. With no device under the log the same
  binary does 1.4 to 1.9 times the transactions; no change to who syncs,
  how many sync at once or how a record is written can reach that, since
  each leaves the device its flushes.
- **The engine writes the device twice what its records are**: a 64 MiB
  body of zeros a segment, as many bytes as the log, built and synced in
  one piece on the log's device while commits wait on it. That one piece
  is a sync of a quarter to a full second once a segment (every 2.3 to
  3.0 s at 4 and 8 cores), a third to a half of `w4_sync`, an estimated
  fifth to three tenths of the two spans in its own class, and the
  longest transaction. It is
  the one cause found that is the engine's own to change; how (a body not
  built per segment, or built in pieces) is not measured, and a recycled
  segment raises what recovery reads at the log's tail, which is
  `[quiet-wrong]` and nobody's proof yet.
- **The largest class is the device's 10 ms flush**: 38 to 48 % of the
  two spans, there with nothing of KDS on the device and left by taking
  the data file away. Whether the engine's writes add to it is not
  determined; a binary that builds no body is the measurement.
- **A device whose cache flush costs nothing is a deployment's choice**;
  the floor, which takes the log off the device altogether, bounds what
  it could give. A second device of this kind for the log is not
  measured; the stand-in arm took 35 % of the two spans at 8 cores and
  nothing outside the spread at 4 and at 1.
- **At one core the writer's wait for the reactor's CPU is real and is
  not a loss**: with it gone the commit waits less and the operation
  waits as long, on the run queue and on locks.

## What is not established

- Why the device's flush takes about 10 ms at a time.
- What stalled a lone syncer for 2.8 s with no body beside it (one phase
  of eight), and the five long syncs outside every build in the
  `sync_file_range` phase.
- G's take, bounded neither way: its own class is an estimate from
  buckets whose edges span 14 to 38 %, what it adds to the shorter
  classes is unmeasured, and no binary without the body's build was run.
- Whether the bodies' writes bring on the 10 ms class.
- D itself: no second device on this host.
- Whether a paced body build shortens the long syncs (one pass, 4 or 5
  bodies a phase).
- Everything the grid cut: a cell with nothing but the commit in it,
  `strict`, `relaxed`, a second round, 32 warehouses.
- The floor and log-alone arms are one run a cell.
