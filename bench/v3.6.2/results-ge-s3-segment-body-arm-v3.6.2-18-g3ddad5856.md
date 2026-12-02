# GE-S3: the next segment's body kept out of a cell's window - the commit's two spans fall 57 to 81 % at 4 and 8 cores, the one-core rate falls 26 %, and the bar is not shown cleared

[benchmark] Measured 2026-12-02, 20:34 to 21:26 (KST), on `wf-ge` for
`instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md` GE-S3. **A** is
GE-S1's binary at `3ddad5856` (`v3.6.2-18-g3ddad5856`); **B** is a
measurement arm on the branch `ge-s3-arm-no-body-in-window`, cut from
`3ddad5856` and never merged (GE-R5): `7b5b8b8f9`
(`v3.6.2-20-g7b5b8b8f9`) in the pass that is read, `82713f502` in a first
pass that is void. No engine source changed on `wf-ge` in this stage.

## Stamp

- **Binaries**: `kds_server` built `Release` with frame pointers by GC's
  recipe (`bench/v3.5.3/archive/gc/build.sh`), in one build tree, the arm's
  by rebuilding the one file that differs. A: sha256 `1ad3a74a...`; B, first
  pass: `d9ea7b6b...`; B, second pass: `0e5294b1...`; eqbench `release`,
  `cda601dd...`, in every cell (`archive/ge/s3/binaries-sha256.txt`,
  `binaries-describe.txt`; each cell's own in its `binaries.txt`).
- **What the arm is** (`archive/ge/s3/arm.diff`, 41 lines in
  `src/wal/file_log_device.cpp`; no thread, no lock, one counter): with
  `KDS_GE_BODY_POOL_DIR` naming a directory of 64 MiB files written through
  and synced once, outside every cell (`launchers/s3_pool.sh`: 40 files,
  2,561 MiB, 20.4 s; 24 files, 1,537 MiB, 3.8 s for the pair run after the
  review), `BuildBody` takes the next file **by a hard link** where the
  base reserves 64 MiB, writes it as zeros and `fsync`s it. The arm
  therefore writes no body; the rolls, the headers, the names and every
  sync of the log are the base's code.
  **It is no form of G**: a pooled body is not zeroed after its first use,
  it is not crash-safe, and nothing it wrote is mounted again. The suite
  and the simulator were not run on it (the order's §5a at GE-S2). Each
  body the arm took is noted with its wall-clock time in `<cell>.bodies`;
  **no arm cell built a body** (0 built, 15 to 23 pooled a cell, 6 to 13 of
  them inside the window).
- **How the arm differs from A beside the body's write**, read in the
  source and none of it measured: (1) a segment the log's recycling
  unlinks keeps its extents, the pool's link holding the file, so B frees
  no 64 MiB extents where A frees 7 to 9 a window - for B; (2) the link
  changes the file's inode after its last sync, so the header's
  `fdatasync` carries that too - against B; (3) a pooled body's pages may
  be out of the page cache where A's were just written, so a log write
  into one may first read it - against B; (4) the arm appends a line to
  its note a body; (5) from the continued pass on, 40 writes of 64 KiB
  (24 in the last pair), each synced, go to the pool's files before each
  arm cell, outside its window. **That the arm is near the ceiling of a
  form of G is therefore `[assumed]`, not measured.**
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6. The server on CPUs `0..cores-1`, the harness and every reader on
  CPUs 16-23 (`archive/ge/cell.sh`).
- **Device**: one physical device, `nvme0n1` (Sandisk Optimus 5100 500GB)
  under LVM `fedora-root`, xfs; the data file and the log in one fresh
  directory a cell on it (`device.txt`), the arm's pool on the same
  filesystem.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `group`, 32 terminals,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a sample a second
  of the span views and `sys.meta` (`archive/ge/gesample.py`) and of the
  block device's row of `/proc/diskstats` (`archive/ge/devsample.py`). A
  table is the mix's timed window, deltas between its first and last
  sample.
- **Four runs of the launcher, and what each is** (`pass1/progress`, `progress`; their
  clock is UTC, nine hours behind the times of this file):
  1. **First pass, 20:34 to 20:41, void as an A/B.** Its arm (`82713f502`)
     zeroed a 2.5 GiB pool of bodies at each start, before the load. The
     device slowed cell after cell whatever the binary (below, "The first
     pass"); stopped by the session after five cells. Its `c4-t32-a1` ran
     before any pool was built and counts as a run of A in the spread; its
     `c4-t32-a2` and `c8-t32-a1` are left out for that cause and printed.
     A sixth cell had begun its pool as the pass was stopped; its server
     was stopped by its pid and the cell is void (`pass1/c8-t32-b1/FAIL`).
  2. **Second pass, 20:46 to 20:52**: A B at `c4-t32`, then **the arm
     refused its second cell at startup** (below, "The arm's refusal"),
     then A at `c4-t32` and A at `c8-t32`; halted by the session there.
  3. **Second pass, continued, 20:52 to 21:00**: the pool's files given
     64 KiB of zeros at their head before each arm cell (40 writes of
     64 KiB), the refused cell run again, then B B A at `c8-t32` and A B
     at `c1-t32`.
  4. **The one-core pair after the review, 21:24 to 21:26**: B A at
     `c1-t32`, on a pool of 24 files built 90 s before its probe. The
     review found the one-core row resting on one run an arm; the pair
     was run before the row was re-read, with the opposite order.
  **The order the read cells ran in**: `c4-t32` A B A B; `c8-t32` A, a gap
  of 3 minutes, B B A; `c1-t32` A B, a gap of 24 minutes, B A.
- **The device's state between groups**: GE-S2's `syncbench`, phase "one"
  (a lone thread calling `fdatasync` after 4 KiB writes), 6 s, before each
  group (`launchers/s3_probe.sh`; `probe.txt`). A group whose probe read
  under 33,000 syncs waited 75 s and probed again; it did so twice, each
  time after a cell of A.
- **The locks**: every run of the launcher was under the measure lock,
  taken around it, and **none waited**: each began in the second it asked
  (`lock-waits.txt`). The pool's two builds, the three probes outside the
  launchers and the builds went through the lock as well (`mlock measure`,
  `mlock build`); the archive keeps no record of those. No cell's
  `host.txt` lists a compiler or test process (load average 0.4 to 4.6).
- **Time**: 1,401 s - the first pass 423 s, the second 348 s and 441 s
  (150 s of the two is the two waits of 75 s), the one-core pair 122 s,
  the pool 20 s and 4 s, three probes outside the launchers 24 s, two
  builds and two smoke starts 19 s - **23.3 minutes of the stage's 25**,
  the milestone at about 59 of its 80. **Not in that figure**: 166 s the
  device was left idle outside a launcher (81 s before the second pass,
  85 s before the one-core pair); with it the stage is at 26.1 minutes,
  1.1 over.
- **What was cut** (the budget): the adjacent first A at `c8-t32` (its A
  ran 3 minutes before its B's),
  `strict` and `relaxed`, 8 terminals, and every cell GE-S2 cut. **A figure
  here is from a cut grid and not the grid's.**
- **Waits**: every cell ran under the ASH sampler; "Waits (last run)"
  below.
- **Where a table comes from**: `archive/ge/s3/summ.sh` prints every table
  but three into `summary.md` and `results.py` sets them into this file's
  prose (`results.tmpl.md`); the verdicts, the forms of G and the table
  against GE-S2 are typed. A time a span is the server's exact sum; a time by
  length is an estimate from log2 buckets, each event at 1.5 times its
  bucket's lower edge, and is called one where it is used.

## Result

**With no body built beside the commit's syncs, `w3_sync_wait` + `w4_sync`
a commit falls 80.7 % at 4 cores (7,606 to 1,472 µs, two runs an arm) and
56.8 % at 8 cores (8,368 to 3,617 µs)**, each a third or more and larger
than the A/A spread of its cell over every counted run of A (74.6 % over 7
runs, 42.7 % over 4). No run of B overlaps a run of A of any pass. **H7
holds, on the means**: run against run it is thinner - B's highest run is
60 % under A's lowest at 4 cores (1,846 against 4,632 µs) and 39 % under
at 8 (3,847 against 6,315 µs), a third or more and under the spreads.

**What went is more than the body's own class** (a class's figure is an
estimate from buckets). The log syncs of 262 ms and over are gone - 0 in
every arm cell against 8 to 10 in every cell of A at 4 and 8 cores - and
that class was 1,831 to 2,574 µs of the two spans; the fall is 6,135 µs at
4 cores and 4,751 µs at 8, 3.1 and 2.1 times it. The rest came mostly out
of the 8.2 to 16.4 ms class (2,740 and 1,529 µs) and out of the 16.4 to
262 ms class (1,217 and 959 µs), **while the device made as many syncs of
10 ms**: 850 to 892 a window in A, 923 to 1,078 in B. GE-S2 left open
whether a body's 64 MiB brings the device's 10 ms mode on: **it does not
add syncs of that length; it makes each one cost the commits more.**

**Beside the bar, and no bar**: at 8 cores the rate rises 56 % (2,890 to
4,511 tps; B's lowest run is 18 % above A's highest of any pass) and the
commit's p99 halves (72.3 to 34.9 ms); at 4 cores the rate is inside the
spread (+7.5 %) - the sessions are on a CPU or waiting for a lock where
they waited for the log (CPU 63 to 65 % of the sampled states against 18
to 19 %, `app.lock_wait` 1,480 to 1,507 µs an operation against 482 to
488, the server's CPU an operation 810 to 863 µs against 343 to 347). **The
longest transaction falls in every cell**: 164 to 294 ms in B against 751
to 1,597 ms in A.

**At one core the two spans fall 73 % and the rate falls 26 %** (7,681 to
2,065 µs; 2,960 to 2,190 tps), two runs an arm, each arm once after the
other: both runs of B (2,009 and 2,371 tps) are under every run of A of
any pass (2,628 to 2,969 tps), and the commit's p99 is 61.3 ms against
32.7. With the long syncs gone the log is synced 5.8 and 7.3 times as
often (33,099 and 42,175 syncs against 5,736 and 5,758), 3,196 and 7,632
of them inline on the one reactor against 51 and 96, and a session waits
2,679 to 2,792 µs for the CPU and 2,161 to 2,472 µs for a lock an
operation where it waited 1,126 to 1,139 and 347 to 348. Which of those
costs the rate is not established.

**GE-Q2 (a)'s bar is not shown cleared.** Its first clause is met at 4 and
8 cores, on the means, by an arm that writes no body. Its guard - "no
one-core, `strict` or `relaxed` cell moved beyond it" - **is unrun for
`strict` and `relaxed`** (cut at GE-S2 and again here), and the order's §6
runs GE-S4 and GE-S5 only if the arm clears the bar. Separately, under
GE-R8: the one-core rate fell 26 %, which a form of G behaving as the arm
does would carry as a regression - a projection, the arm being no
candidate. **CLA's proposal: G is not built in GE**; GE-S4 and GE-S5 are
not run, GE-S6 closes GE, and the body's build goes to an order of its
own. The cut cells are the operator's option before that order.

## The judged figure

A is GE-S1's binary, B the arm. "A, another pass" is the first pass's cell
that ran before any pool was built; "left out for cause" are the first
pass's two cells of A on the device that pass slowed (a device write of
40.8 and 51.9 ms in the mean against 5.8 ms in that pass's first cell).

| cell | run | arm | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | rate | p50 | p99 | max | rolls in the window | log syncs of 262 ms and over | of 16.4 to 262 ms | of 8.2 to 16.4 ms | the arm's bodies in the window: pooled, built | over the whole cell: pooled, built | a device write, mean | a cache flush, mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | c4-t32-a1 | A | 4,214 µs | 2,913 µs | 7,127 µs | 3,288 tps | 4.09 ms | 61.51 ms | 1407.04 ms | 9 rolls | 10 syncs | 97 syncs | 851 syncs | - | - | 8,994 µs | 516 µs |
| c4-t32 | c4-t32-b1 | B | 1,142 µs | 704 µs | 1,846 µs | 3,343 tps | 5.02 ms | 59.41 ms | 294.33 ms | 9 rolls | 0 syncs | 100 syncs | 940 syncs | 10 pooled, 0 built | 19 pooled, 0 built | 3,082 µs | 413 µs |
| c4-t32 | c4-t32-a2 | A | 4,680 µs | 3,406 µs | 8,085 µs | 3,127 tps | 4.44 ms | 74.82 ms | 1596.79 ms | 9 rolls | 9 syncs | 98 syncs | 850 syncs | - | - | 12,986 µs | 612 µs |
| c4-t32 | c4-t32-b2 | B | 688 µs | 410 µs | 1,097 µs | 3,554 tps | 5.26 ms | 49.41 ms | 183.24 ms | 10 rolls | 0 syncs | 24 syncs | 1078 syncs | 10 pooled, 0 built | 20 pooled, 0 built | 1,290 µs | 329 µs |
| c4-t32 | pass1/c4-t32-a1 | A, another pass | 3,355 µs | 1,652 µs | 5,007 µs | 4,215 tps | 3.88 ms | 35.53 ms | 454.93 ms | 11 rolls | 11 syncs | 81 syncs | 914 syncs | - | - | 5,750 µs | 371 µs |
| c4-t32 | pass1/c4-t32-a2 | A, another pass, left out for cause | 11,909 µs | 11,999 µs | 23,909 µs | 1,260 tps | 12.02 ms | 220.35 ms | 1431.57 ms | 4 rolls | 6 syncs | 218 syncs | 680 syncs | - | - | 40,765 µs | 3,558 µs |
| c8-t32 | c8-t32-a1 | A | 4,776 µs | 2,948 µs | 7,724 µs | 3,072 tps | 4.05 ms | 59.71 ms | 1555.14 ms | 9 rolls | 8 syncs | 90 syncs | 884 syncs | - | - | 10,212 µs | 569 µs |
| c8-t32 | c8-t32-b1 | B | 2,711 µs | 675 µs | 3,386 µs | 4,430 tps | 4.41 ms | 35.71 ms | 190.44 ms | 12 rolls | 0 syncs | 78 syncs | 950 syncs | 13 pooled, 0 built | 22 pooled, 0 built | 3,144 µs | 343 µs |
| c8-t32 | c8-t32-b2 | B | 3,113 µs | 735 µs | 3,847 µs | 4,591 tps | 4.02 ms | 34.05 ms | 164.29 ms | 12 rolls | 0 syncs | 89 syncs | 923 syncs | 13 pooled, 0 built | 23 pooled, 0 built | 3,451 µs | 365 µs |
| c8-t32 | c8-t32-a2 | A | 5,337 µs | 3,676 µs | 9,013 µs | 2,708 tps | 4.54 ms | 84.79 ms | 1554.39 ms | 8 rolls | 9 syncs | 114 syncs | 892 syncs | - | - | 12,885 µs | 747 µs |
| c8-t32 | pass1/c8-t32-a1 | A, another pass, left out for cause | 10,061 µs | 12,579 µs | 22,640 µs | 1,368 tps | 12.94 ms | 205.07 ms | 1618.94 ms | 4 rolls | 8 syncs | 190 syncs | 737 syncs | - | - | 51,909 µs | 2,961 µs |
| c1-t32 | c1-t32-a1 | A | 3,340 µs | 4,328 µs | 7,668 µs | 2,969 tps | 7.67 ms | 31.93 ms | 750.76 ms | 9 rolls | 7 syncs | 34 syncs | 378 syncs | - | - | 21,801 µs | 817 µs |
| c1-t32 | c1-t32-b1 | B | 1,067 µs | 1,390 µs | 2,457 µs | 2,009 tps | 11.94 ms | 68.96 ms | 233.40 ms | 5 rolls | 0 syncs | 44 syncs | 810 syncs | 6 pooled, 0 built | 15 pooled, 0 built | 2,237 µs | 423 µs |
| c1-t32 | c1-t32-b2 | B | 731 µs | 941 µs | 1,672 µs | 2,371 tps | 10.38 ms | 53.61 ms | 179.30 ms | 7 rolls | 0 syncs | 36 syncs | 511 syncs | 7 pooled, 0 built | 16 pooled, 0 built | 1,446 µs | 287 µs |
| c1-t32 | c1-t32-a2 | A | 3,373 µs | 4,321 µs | 7,694 µs | 2,952 tps | 7.67 ms | 33.43 ms | 753.23 ms | 8 rolls | 8 syncs | 47 syncs | 360 syncs | - | - | 26,516 µs | 801 µs |

The rule: the fall is `1 - mean(B) / mean(A)`; the A/A spread is `(max -
min) / min` over GE-S2's runs of the cell and this stage's counted runs
of A; the bar's first clause, set at 4 and 8 cores, is a fall of a third
or more that is larger than that spread. **When it was written**: the
hypothesis and the rule before the first pass ran (noted with the runner
at 20:34 (KST)); **the two runs "left out for cause" were left out after
the first pass was read** and before the second ran (noted at 20:47
(KST)), for a cause that pass measured. Both notes are in the runner's
store, not in the tree; the order's §5a carries them from this stage's
commit.

| cell | A, mean of the two spans | B, mean | the fall | A/A in this pass | B/B in this pass | A/A over GE-S2's runs | A/A over the runs of GE-S1's binary the rule counts | with the runs left out for cause | a third or more | larger than the spread | GE-Q2 (a)'s first clause |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 7,606 µs (2 runs) | 1,472 µs (2 runs) | 80.7 % | 13.4 % | 68.3 % | 37.7 % (4 runs) | 74.6 % (7 runs) | 416.2 % (8 runs) | yes | yes | met |
| c8-t32 | 8,368 µs (2 runs) | 3,617 µs (2 runs) | 56.8 % | 16.7 % | 13.6 % | 18.5 % (2 runs) | 42.7 % (4 runs) | 258.5 % (5 runs) | yes | yes | met |
| c1-t32 | 7,681 µs (2 runs) | 2,065 µs (2 runs) | 73.1 % | 0.3 % | 47.0 % | 10.8 % (2 runs) | 18.4 % (4 runs) | none left out | yes | yes | no bar at this core count (GE-R8's row) |

- **The clause is met on the means, and not run against run.** The spread
  is wide because A was slower in this stage than in GE-S2 (7,127 to
  9,013 µs of the two spans at 4 and 8 cores here, 4,632 to 7,482 µs
  there, one binary). Against A's *lowest* run of any pass the mean of B
  is 68.2 % lower at 4 cores and 42.7 % at 8 - a third or more, and at 8
  cores equal to the spread and not larger; B's *highest* run against A's
  lowest is 60.1 % and 39.1 % lower, under both spreads.
- **Where the order of the cells may favour B, and where A**: at 8 cores
  A's first run began on a device the probe read at 37,022 syncs and B's
  two after one of 46,864, which may enlarge that fall; at 4 cores B's
  first run followed a cell of A with no probe between, which may work
  against B.
- **With the two cells left out for cause counted** the spread is 416 %
  and 259 % and no cell meets the clause; that reading is the first
  pass's, whose cause is measured below.
- **B's two runs differ by 68 % at 4 cores** (1,846 and 1,097 µs) **and
  by 47 % at one** (2,457 and 1,672 µs): in each the higher run followed a
  cell of A and the lower a probe on an idle device; the 16.4 to 262 ms
  class is 441 against 43 µs and 156 against 61 µs (estimates).

| cell | rate, A | rate, B | change | p50, A | p50, B | p99, A | p99, B | change | max, A (each run) | max, B (each run) | `w4_sync`, A | `w4_sync`, B | change | `w3_sync_wait`, A | `w3_sync_wait`, B | change |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 3,207 tps | 3,448 tps | 7.5 % | 4.26 ms | 5.14 ms | 68.17 ms | 54.41 ms | -20.2 % | 1407 ms, 1597 ms | 294 ms, 183 ms | 3,159 µs | 557 µs | -82.4 % | 4,447 µs | 915 µs | -79.4 % |
| c8-t32 | 2,890 tps | 4,511 tps | 56.1 % | 4.30 ms | 4.21 ms | 72.25 ms | 34.88 ms | -51.7 % | 1555 ms, 1554 ms | 190 ms, 164 ms | 3,312 µs | 705 µs | -78.7 % | 5,056 µs | 2,912 µs | -42.4 % |
| c1-t32 | 2,960 tps | 2,190 tps | -26.0 % | 7.67 ms | 11.16 ms | 32.68 ms | 61.29 ms | 87.5 % | 751 ms, 753 ms | 233 ms, 179 ms | 4,325 µs | 1,166 µs | -73.0 % | 3,356 µs | 899 µs | -73.2 % |

## What the arm took: the classes

The two spans by the length class of the event they were spent in
(`archive/ge/s2/classes.py`; a class is of the commit's own wait, and the
split is an estimate):

| cell | `w3_sync_wait` + `w4_sync` | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a1 | 7,127 µs | 630 µs (8.8 %) | 3,345 µs (46.9 %) | 1,071 µs (15.0 %) | 2,081 µs (29.2 %) |
| c4-t32-b1 | 1,846 µs | 597 µs (32.3 %) | 808 µs (43.8 %) | 441 µs (23.9 %) | 0 µs (0.0 %) |
| c4-t32-a2 | 8,085 µs | 871 µs (10.8 %) | 3,536 µs (43.7 %) | 1,847 µs (22.8 %) | 1,831 µs (22.7 %) |
| c4-t32-b2 | 1,097 µs | 461 µs (42.0 %) | 593 µs (54.0 %) | 43 µs (3.9 %) | 0 µs (0.0 %) |
| c8-t32-a1 | 7,724 µs | 654 µs (8.5 %) | 3,745 µs (48.5 %) | 1,424 µs (18.4 %) | 1,900 µs (24.6 %) |
| c8-t32-b1 | 3,386 µs | 737 µs (21.8 %) | 2,141 µs (63.2 %) | 508 µs (15.0 %) | 0 µs (0.0 %) |
| c8-t32-b2 | 3,847 µs | 636 µs (16.5 %) | 2,540 µs (66.0 %) | 671 µs (17.4 %) | 0 µs (0.0 %) |
| c8-t32-a2 | 9,013 µs | 773 µs (8.6 %) | 3,993 µs (44.3 %) | 1,672 µs (18.5 %) | 2,574 µs (28.6 %) |
| c1-t32-a1 | 7,668 µs | 4,434 µs (57.8 %) | 1,385 µs (18.1 %) | 670 µs (8.7 %) | 1,179 µs (15.4 %) |
| c1-t32-b1 | 2,457 µs | 1,562 µs (63.6 %) | 739 µs (30.1 %) | 156 µs (6.3 %) | 0 µs (0.0 %) |
| c1-t32-b2 | 1,672 µs | 1,255 µs (75.1 %) | 355 µs (21.3 %) | 61 µs (3.7 %) | 0 µs (0.0 %) |
| c1-t32-a2 | 7,694 µs | 4,366 µs (56.7 %) | 1,304 µs (17.0 %) | 599 µs (7.8 %) | 1,425 µs (18.5 %) |

| cell | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|
| c4-t32-a1 | 6.5 to 13.0 % | 34.0 to 53.9 % | 11.0 to 22.1 % | 22.0 to 34.0 % |
| c4-t32-b1 | 22.5 to 45.1 % | 30.6 to 58.5 % | 16.6 to 33.3 % | 0.0 to 0.0 % |
| c4-t32-a2 | 7.5 to 15.0 % | 31.7 to 50.7 % | 15.9 to 31.7 % | 15.0 to 29.9 % |
| c4-t32-b2 | 30.9 to 57.3 % | 39.8 to 66.2 % | 2.9 to 5.8 % | 0.0 to 0.0 % |
| c8-t32-a1 | 6.1 to 12.2 % | 35.1 to 55.1 % | 13.2 to 26.5 % | 17.5 to 30.3 % |
| c8-t32-b1 | 16.4 to 32.7 % | 48.2 to 71.7 % | 11.2 to 22.5 % | 0.0 to 0.0 % |
| c8-t32-b2 | 11.9 to 23.7 % | 48.1 to 73.9 % | 12.5 to 25.0 % | 0.0 to 0.0 % |
| c8-t32-a2 | 6.2 to 12.4 % | 32.4 to 52.8 % | 13.4 to 26.9 % | 20.3 to 36.2 % |
| c1-t32-a1 | 39.6 to 70.4 % | 12.5 to 24.9 % | 6.1 to 12.2 % | 11.0 to 22.0 % |
| c1-t32-b1 | 44.0 to 74.7 % | 21.0 to 41.9 % | 4.4 to 8.8 % | 0.0 to 0.0 % |
| c1-t32-b2 | 51.5 to 82.8 % | 14.7 to 29.4 % | 2.5 to 5.1 % | 0.0 to 0.0 % |
| c1-t32-a2 | 39.6 to 68.8 % | 12.0 to 23.9 % | 5.4 to 10.9 % | 13.8 to 26.6 % |

- **262 ms and over**: 22.7 to 29.2 % of A's two spans at 4 and 8 cores
  by the estimate (15.0 to 36.2 % by the buckets' edges), nothing of B's.
- **8.2 to 16.4 ms**: down 76 to 83 % at 4 cores, 32 to 46 % at 8 and 43
  to 74 % at 1, **with no fewer syncs of that length**. Of `w3_sync_wait`'s events
  26.6 to 30.4 % are of that length in A and 3.7 to 4.7 % (4 cores) and
  17.9 to 20.6 % (8 cores) in B (the table of spans by length, below).
  CLA's reading, `[assumed]`: in A a stalled group of commits is released
  together and meets the next sync at its start, so a 10 ms sync is waited
  out whole by many; no figure here tests that.
- **16.4 to 262 ms** (the data file's syncs, GE-S2's cause 3): 1,071 to
  1,847 µs in A at 4 and 8 cores, 43 to 671 µs in B; a data-file sync
  lasts 20.1 to 26.9 ms in the mean in A there and 7.7 to 14.6 ms in B.

Second by second (`classes.py`; the rolls and the long syncs a second are
in `summary.md`, from `rollsync.py`):

| cell | body seconds | log syncs of 8.2 to 16.4 ms in them | the other seconds | in them | seconds of 10 data-file syncs and over | data-file syncs in one | log syncs in one | log syncs in another second | the rolls' hold, summed | a roll's sync, mean | the next body at the roll: ready, waited for, built inline |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 20 seconds | 560 syncs, 28.0 a second, 2.13 % of the log syncs there | 7 seconds | 291 syncs, 41.6 a second, 3.31 % of the log syncs there | 9 seconds | 10 to 59 syncs | 60 to 2,179 syncs | 181 to 2,595 syncs | 51,488 µs | 16 µs | 9, 0, 0 rolls |
| c4-t32-b1 | 0 seconds | - | 27 seconds | 940 syncs, 34.8 a second, 1.70 % of the log syncs there | 12 seconds | 12 to 82 syncs | 372 to 3,796 syncs | 1,596 to 4,100 syncs | 10,261 µs | 41 µs | 9, 0, 0 rolls |
| c4-t32-a2 | 17 seconds | 452 syncs, 26.6 a second, 2.67 % of the log syncs there | 10 seconds | 398 syncs, 39.8 a second, 3.35 % of the log syncs there | 11 seconds | 10 to 42 syncs | 43 to 2,065 syncs | 0 to 3,295 syncs | 83,765 µs | 21 µs | 9, 0, 0 rolls |
| c4-t32-b2 | 0 seconds | - | 27 seconds | 1078 syncs, 39.9 a second, 1.55 % of the log syncs there | 10 seconds | 21 to 75 syncs | 1,329 to 2,665 syncs | 2,600 to 3,087 syncs | 8,152 µs | 13 µs | 10, 0, 0 rolls |
| c8-t32-a1 | 15 seconds | 401 syncs, 26.7 a second, 2.74 % of the log syncs there | 12 seconds | 483 syncs, 40.2 a second, 2.72 % of the log syncs there | 7 seconds | 10 to 64 syncs | 59 to 1,721 syncs | 4 to 2,750 syncs | 25,416 µs | 44 µs | 9, 0, 0 rolls |
| c8-t32-b1 | 0 seconds | - | 27 seconds | 950 syncs, 35.2 a second, 1.58 % of the log syncs there | 11 seconds | 14 to 59 syncs | 421 to 2,348 syncs | 2,188 to 3,009 syncs | 167,776 µs | 13 µs | 12, 0, 0 rolls |
| c8-t32-b2 | 0 seconds | - | 27 seconds | 923 syncs, 34.2 a second, 1.59 % of the log syncs there | 10 seconds | 13 to 53 syncs | 348 to 2,307 syncs | 2,126 to 2,927 syncs | 53,330 µs | 946 µs | 12, 0, 0 rolls |
| c8-t32-a2 | 18 seconds | 500 syncs, 27.8 a second, 3.36 % of the log syncs there | 9 seconds | 392 syncs, 43.6 a second, 3.78 % of the log syncs there | 7 seconds | 16 to 69 syncs | 43 to 1,440 syncs | 17 to 2,835 syncs | 50,120 µs | 204 µs | 8, 0, 0 rolls |
| c1-t32-a1 | 14 seconds | 154 syncs, 11.0 a second, 5.68 % of the log syncs there | 13 seconds | 224 syncs, 17.2 a second, 7.38 % of the log syncs there | 12 seconds | 10 to 54 syncs | 119 to 256 syncs | 148 to 283 syncs | 15,809 µs | 18 µs | 9, 0, 0 rolls |
| c1-t32-b1 | 0 seconds | - | 27 seconds | 810 syncs, 30.0 a second, 2.45 % of the log syncs there | 8 seconds | 24 to 45 syncs | 236 to 1,634 syncs | 373 to 2,147 syncs | 14,155 µs | 77 µs | 5, 0, 0 rolls |
| c1-t32-b2 | 0 seconds | - | 27 seconds | 511 syncs, 18.9 a second, 1.21 % of the log syncs there | 9 seconds | 15 to 104 syncs | 728 to 1,664 syncs | 397 to 2,149 syncs | 11,247 µs | 173 µs | 7, 0, 0 rolls |
| c1-t32-a2 | 16 seconds | 176 syncs, 11.0 a second, 5.62 % of the log syncs there | 11 seconds | 184 syncs, 16.7 a second, 6.98 % of the log syncs there | 9 seconds | 16 to 56 syncs | 120 to 251 syncs | 110 to 291 syncs | 42,020 µs | 24 µs | 8, 0, 0 rolls |

Every roll of every cell found its body ready, in A as in B: the body's
cost in A is not a roll that waits for it but the commits' syncs beside
its build.

## The spans, the latency and the device

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,176/s | 4,214 µs (58.5 %) | 2,913 µs (40.5 %) | 7,127 µs | 71 µs (1.0 %) | 7 % | 90 % | 3 % | 7,036 µs | 683 µs | 482 µs |
| c4-t32-b1 | 2,921/s | 1,142 µs (51.2 %) | 704 µs (31.6 %) | 1,846 µs | 383 µs (17.2 %) | 7 % | 66 % | 27 % | 1,904 µs | 1,125 µs | 1,480 µs |
| c4-t32-a2 | 2,904/s | 4,680 µs (57.3 %) | 3,406 µs (41.7 %) | 8,085 µs | 86 µs (1.1 %) | 7 % | 90 % | 2 % | 7,534 µs | 673 µs | 488 µs |
| c4-t32-b2 | 3,336/s | 688 µs (47.1 %) | 410 µs (28.0 %) | 1,097 µs | 363 µs (24.9 %) | 7 % | 61 % | 32 % | 1,498 µs | 1,116 µs | 1,507 µs |
| c8-t32-a1 | 2,988/s | 4,776 µs (61.4 %) | 2,948 µs (37.9 %) | 7,724 µs | 52 µs (0.7 %) | 7 % | 91 % | 1 % | 7,775 µs | 371 µs | 480 µs |
| c8-t32-b1 | 4,029/s | 2,711 µs (76.1 %) | 675 µs (19.0 %) | 3,386 µs | 175 µs (4.9 %) | 14 % | 80 % | 6 % | 3,111 µs | 554 µs | 800 µs |
| c8-t32-b2 | 4,320/s | 3,113 µs (79.6 %) | 735 µs (18.8 %) | 3,847 µs | 63 µs (1.6 %) | 12 % | 87 % | 1 % | 3,503 µs | 493 µs | 653 µs |
| c8-t32-a2 | 2,715/s | 5,337 µs (58.9 %) | 3,676 µs (40.5 %) | 9,013 µs | 53 µs (0.6 %) | 7 % | 92 % | 1 % | 9,248 µs | 355 µs | 458 µs |
| c1-t32-a1 | 2,945/s | 3,340 µs (43.0 %) | 4,328 µs (55.7 %) | 7,668 µs | 101 µs (1.3 %) | 6 % | 94 % | 0 % | 7,708 µs | 1,126 µs | 347 µs |
| c1-t32-b1 | 1,930/s | 1,067 µs (38.1 %) | 1,390 µs (49.6 %) | 2,457 µs | 346 µs (12.3 %) | 13 % | 45 % | 43 % | 2,904 µs | 2,679 µs | 2,472 µs |
| c1-t32-b2 | 2,299/s | 731 µs (37.9 %) | 941 µs (48.7 %) | 1,672 µs | 259 µs (13.4 %) | 21 % | 38 % | 41 % | 2,098 µs | 2,792 µs | 2,161 µs |
| c1-t32-a2 | 2,932/s | 3,373 µs (43.3 %) | 4,321 µs (55.5 %) | 7,694 µs | 94 µs (1.2 %) | 6 % | 94 % | 0 % | 7,739 µs | 1,139 µs | 348 µs |

- In B the commits go through more syncs each (three or more: 27 to 32 %
  at 4 cores and 41 to 43 % at 1, against 0 to 3 %), and `w1_drain` +
  `w2_flush` + `w5_resume`, 0.6 to 1.3 % of the wait in A, is 363 to
  383 µs at 4 cores and 259 to 346 µs at 1 (12 to 25 %): with the two syncs short, the spans
  GC measured as nothing are no longer nothing.

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,288 tps | 0.11 ms | 1.70 ms | 4.09 ms | 20.14 ms | 61.51 ms | 1407.04 ms | 343 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c4-t32-b1 | 3,343 tps | 0.12 ms | 2.02 ms | 5.02 ms | 23.76 ms | 59.41 ms | 294.33 ms | 863 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-a2 | 3,127 tps | 0.10 ms | 1.79 ms | 4.44 ms | 20.31 ms | 74.82 ms | 1596.79 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-b2 | 3,554 tps | 0.11 ms | 2.06 ms | 5.26 ms | 21.96 ms | 49.41 ms | 183.24 ms | 810 µs | 0 failed | 5 of 5 | 28 samples | rc 0 51s |
| c8-t32-a1 | 3,072 tps | 0.08 ms | 1.65 ms | 4.05 ms | 20.08 ms | 59.71 ms | 1555.14 ms | 585 µs | 0 failed | 5 of 5 | 28 samples | rc 0 64s |
| c8-t32-b1 | 4,430 tps | 0.07 ms | 1.91 ms | 4.41 ms | 19.09 ms | 35.71 ms | 190.44 ms | 830 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c8-t32-b2 | 4,591 tps | 0.07 ms | 1.80 ms | 4.02 ms | 19.24 ms | 34.05 ms | 164.29 ms | 681 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c8-t32-a2 | 2,708 tps | 0.10 ms | 1.79 ms | 4.54 ms | 25.20 ms | 84.79 ms | 1554.39 ms | 581 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c1-t32-a1 | 2,969 tps | 0.48 ms | 6.54 ms | 7.67 ms | 17.85 ms | 31.93 ms | 750.76 ms | 210 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-t32-b1 | 2,009 tps | 0.16 ms | 5.74 ms | 11.94 ms | 40.24 ms | 68.96 ms | 233.40 ms | 230 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c1-t32-b2 | 2,371 tps | 0.46 ms | 4.90 ms | 10.38 ms | 31.53 ms | 53.61 ms | 179.30 ms | 230 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c1-t32-a2 | 2,952 tps | 0.47 ms | 6.62 ms | 7.67 ms | 17.92 ms | 33.43 ms | 753.23 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 1,300/s | 747 µs | 18,345/s | 1,284 B | 22.5 MiB/s | 9 rolls | 314 syncs | 20,120 µs | 23.4 % of the window |
| c4-t32-b1 | 2,044/s | 471 µs | 8,455/s | 2,595 B | 20.9 MiB/s | 9 rolls | 457 syncs | 11,328 µs | 19.2 % of the window |
| c4-t32-a2 | 1,068/s | 909 µs | 18,366/s | 1,209 B | 21.2 MiB/s | 9 rolls | 268 syncs | 26,881 µs | 26.7 % of the window |
| c4-t32-b2 | 2,578/s | 369 µs | 8,196/s | 2,908 B | 22.7 MiB/s | 10 rolls | 438 syncs | 7,659 µs | 12.4 % of the window |
| c8-t32-a1 | 1,199/s | 799 µs | 25,628/s | 877 B | 21.4 MiB/s | 9 rolls | 295 syncs | 22,631 µs | 24.7 % of the window |
| c8-t32-b1 | 2,225/s | 405 µs | 25,964/s | 1,135 B | 28.1 MiB/s | 12 rolls | 390 syncs | 11,998 µs | 17.3 % of the window |
| c8-t32-b2 | 2,151/s | 428 µs | 33,403/s | 934 B | 29.8 MiB/s | 12 rolls | 315 syncs | 14,596 µs | 17.0 % of the window |
| c8-t32-a2 | 936/s | 1,045 µs | 25,243/s | 811 B | 19.5 MiB/s | 8 rolls | 287 syncs | 25,251 µs | 26.8 % of the window |
| c1-t32-a1 | 213/s | 4,677 µs | 11,577/s | 1,771 B | 19.6 MiB/s | 9 rolls | 351 syncs | 15,926 µs | 20.7 % of the window |
| c1-t32-b1 | 1,226/s | 766 µs | 3,494/s | 3,908 B | 13.0 MiB/s | 5 rolls | 275 syncs | 8,847 µs | 9.0 % of the window |
| c1-t32-b2 | 1,562/s | 556 µs | 3,553/s | 4,446 B | 15.1 MiB/s | 7 rolls | 324 syncs | 6,645 µs | 8.0 % of the window |
| c1-t32-a2 | 214/s | 4,659 µs | 11,526/s | 1,774 B | 19.5 MiB/s | 8 rolls | 346 syncs | 17,547 µs | 22.5 % of the window |

The block device's own counters over each cell's window
(`archive/ge/devsumm.py`):

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 3,820 writes/s | 73.63 MiB/s | 8,994 µs | 1,273 flushes/s | 516 µs | 65.7 % of the time | 92.4 % of the time |
| c4-t32-b1, its window | 27 s | 5,424 writes/s | 46.83 MiB/s | 3,082 µs | 2,082 flushes/s | 413 µs | 86.0 % of the time | 94.5 % of the time |
| c4-t32-a2, its window | 27 s | 3,452 writes/s | 68.40 MiB/s | 12,986 µs | 1,078 flushes/s | 612 µs | 66.0 % of the time | 93.7 % of the time |
| c4-t32-b2, its window | 27 s | 6,246 writes/s | 45.91 MiB/s | 1,290 µs | 2,594 flushes/s | 329 µs | 85.5 % of the time | 94.1 % of the time |
| c8-t32-a1, its window | 27 s | 3,646 writes/s | 66.18 MiB/s | 10,212 µs | 1,261 flushes/s | 569 µs | 71.8 % of the time | 95.0 % of the time |
| c8-t32-b1, its window | 27 s | 5,785 writes/s | 61.66 MiB/s | 3,144 µs | 2,258 flushes/s | 343 µs | 77.6 % of the time | 88.2 % of the time |
| c8-t32-b2, its window | 27 s | 5,594 writes/s | 62.62 MiB/s | 3,451 µs | 2,165 flushes/s | 365 µs | 78.9 % of the time | 88.4 % of the time |
| c8-t32-a2, its window | 27 s | 2,924 writes/s | 59.08 MiB/s | 12,885 µs | 938 flushes/s | 747 µs | 70.1 % of the time | 96.2 % of the time |
| c1-t32-a1, its window | 27 s | 1,020 writes/s | 57.07 MiB/s | 21,801 µs | 229 flushes/s | 817 µs | 18.7 % of the time | 52.5 % of the time |
| c1-t32-b1, its window | 27 s | 2,867 writes/s | 24.98 MiB/s | 2,237 µs | 1,232 flushes/s | 423 µs | 52.2 % of the time | 60.1 % of the time |
| c1-t32-b2, its window | 27 s | 3,525 writes/s | 28.74 MiB/s | 1,446 µs | 1,567 flushes/s | 287 µs | 44.9 % of the time | 52.4 % of the time |
| c1-t32-a2, its window | 27 s | 974 writes/s | 55.77 MiB/s | 26,516 µs | 231 flushes/s | 801 µs | 18.5 % of the time | 51.7 % of the time |

- **At 4 and 8 cores the device writes 59 to 74 MiB/s in A where the
  log's records are 19 to 23 MiB/s**, and a device write takes 9.0 to
  13.0 ms in the mean; in B 46 to 63 MiB/s and 1.3 to 3.5 ms, with 1.6 to
  2.4 times the cache flushes a second. 9 bodies of 64 MiB in 27 s are
  21 MiB/s.

`w3_sync_wait`'s events and time by length (the log sync's and
`w4_sync`'s rows are in `summary.md`; a time is an estimate):

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a1 | `w3_sync_wait` | 60.5 % of events, 1 % of time | 11.0 % of events, 7 % of time | 26.6 % of events, 72 % of time | 1.8 % of events, 16 % of time | 0.0 % of events, 5 % of time |
| c4-t32-b1 | `w3_sync_wait` | 80.5 % of events, 5 % of time | 14.1 % of events, 27 % of time | 4.7 % of events, 48 % of time | 0.7 % of events, 20 % of time | 0.0 % of events, 0 % of time |
| c4-t32-a2 | `w3_sync_wait` | 53.1 % of events, 1 % of time | 17.0 % of events, 9 % of time | 27.6 % of events, 66 % of time | 2.3 % of events, 20 % of time | 0.1 % of events, 4 % of time |
| c4-t32-b2 | `w3_sync_wait` | 87.6 % of events, 9 % of time | 8.6 % of events, 28 % of time | 3.7 % of events, 60 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c8-t32-a1 | `w3_sync_wait` | 53.5 % of events, 1 % of time | 14.3 % of events, 7 % of time | 30.2 % of events, 72 % of time | 1.9 % of events, 17 % of time | 0.0 % of events, 4 % of time |
| c8-t32-b1 | `w3_sync_wait` | 67.0 % of events, 2 % of time | 14.1 % of events, 17 % of time | 17.9 % of events, 71 % of time | 0.9 % of events, 11 % of time | 0.0 % of events, 0 % of time |
| c8-t32-b2 | `w3_sync_wait` | 63.2 % of events, 1 % of time | 15.0 % of events, 11 % of time | 20.6 % of events, 74 % of time | 1.2 % of events, 14 % of time | 0.0 % of events, 0 % of time |
| c8-t32-a2 | `w3_sync_wait` | 48.0 % of events, 1 % of time | 19.0 % of events, 8 % of time | 30.4 % of events, 63 % of time | 2.5 % of events, 19 % of time | 0.1 % of events, 9 % of time |
| c1-t32-a1 | `w3_sync_wait` | 23.0 % of events, 1 % of time | 70.9 % of events, 45 % of time | 5.2 % of events, 17 % of time | 0.6 % of events, 10 % of time | 0.2 % of events, 26 % of time |
| c1-t32-b1 | `w3_sync_wait` | 73.8 % of events, 13 % of time | 22.6 % of events, 45 % of time | 3.3 % of events, 36 % of time | 0.2 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| c1-t32-b2 | `w3_sync_wait` | 80.4 % of events, 19 % of time | 17.8 % of events, 50 % of time | 1.7 % of events, 26 % of time | 0.1 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c1-t32-a2 | `w3_sync_wait` | 23.1 % of events, 1 % of time | 71.0 % of events, 43 % of time | 5.1 % of events, 16 % of time | 0.5 % of events, 6 % of time | 0.3 % of events, 34 % of time |

## One core (GE-R8)

Two runs an arm: A B, then 24 minutes later B A, so each arm once follows
the other. The second pair was run after the review, which found the row
resting on one run an arm.

The two spans fall 73.1 % (7,681 to 2,065 µs), beyond the cell's 18.4 %
spread over four runs of A. **The rate falls 26.0 %** (2,960 to 2,190
tps): A's two runs are 0.6 % apart and B's 18 % (2,009 and 2,371 tps),
and both runs of B are under every run of A of any pass (GE-S2's are
2,838 and 2,628 tps; 13.0 % over the four). The p50 goes from 7.67 to
11.16 ms and the p99 from 32.68 to 61.29 ms; the longest transaction
falls from 751 and 753 ms to 233 and 179 ms.

| over the window | c1-t32-a1 | c1-t32-b1 | c1-t32-b2 | c1-t32-a2 |
|---|---|---|---|---|
| rate | 2,969 tps | 2,009 tps | 2,371 tps | 2,952 tps |
| `w3_sync_wait` + `w4_sync` a commit | 7,668 µs | 2,457 µs | 1,672 µs | 7,694 µs |
| log syncs (`wal_syncs`) | 5,736 syncs | 33,099 syncs | 42,175 syncs | 5,758 syncs |
| of them inline on the reactor (`contention_syncs_inline`) | 51 syncs | 3,196 syncs | 7,632 syncs | 96 syncs |
| of them the writer thread's (`contention_syncs_writer`) | 5,685 syncs | 29,903 syncs | 34,543 syncs | 5,662 syncs |
| group batches (`wal_group_batches`) | 89 batches | 5,621 batches | 10,281 batches | 135 batches |
| commits through three or more syncs | 0 % | 43 % | 41 % | 0 % |
| the writer's wait for the CPU a log sync | 2,946 µs | 293 µs | 227 µs | 2,941 µs |
| `sched.run_queue` an operation | 1,126 µs | 2,679 µs | 2,792 µs | 1,139 µs |
| `app.lock_wait` an operation | 347 µs | 2,472 µs | 2,161 µs | 348 µs |
| the server's CPU an operation | 210 µs | 230 µs | 230 µs | 211 µs |
| p50 | 7.67 ms | 11.94 ms | 10.38 ms | 7.67 ms |
| p99 | 31.93 ms | 68.96 ms | 53.61 ms | 33.43 ms |
| max | 751 ms | 233 ms | 179 ms | 753 ms |

- **What is measured**: with the long syncs gone the one-core instance
  syncs the log 5.8 and 7.3 times as often, 63 and 80 times as many of
  the syncs inline on its one reactor, and its sessions wait 2.4 to 2.5 times
  as long for the CPU and 6.2 to 7.1 times as long for a lock. The server's
  CPU an operation is 230 µs against 210 to 211.
- **B's faster run is the one with more syncs**: 2,371 tps with 42,175
  syncs, 7,632 of them inline, against 2,009 tps with 33,099 and 3,196.
  Over these two runs the rate does not go down as the inline syncs go
  up; the faster run is also the one that began on an idle device.
- **What is not established**: which of these costs the rate. FA-S4's
  policy (`docs/spec/wal.md` §3) keeps the syncs inline while an inline
  sync takes 5 ms or less; in A the body's long syncs keep handing them to
  the writer. Whether B's rate is that policy's, the lock waits' or
  something else's is not determined, and FA-S4 is outside GE (GE-Q5).
- **GE-R8's reading**: the one-core row moved beyond its floor - the two
  spans down, and the rate, which is no bar, down as well. The arm is no
  candidate; a form of G that behaved as the arm does at one core would
  carry that as a regression, which is a projection.

## The first pass: the arm's own writes slowed the device

| cell | run | arm | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | rate | p50 | p99 | max | rolls in the window | log syncs of 262 ms and over | of 16.4 to 262 ms | of 8.2 to 16.4 ms | the arm's bodies in the window: pooled, built | over the whole cell: pooled, built | the pool's build before the load | a device write, mean | a cache flush, mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | pass1/c4-t32-a1 | A | 3,355 µs | 1,652 µs | 5,007 µs | 4,215 tps | 3.88 ms | 35.53 ms | 454.93 ms | 11 rolls | 11 syncs | 81 syncs | 914 syncs | - | - | - | 5,750 µs | 371 µs |
| c4-t32 | pass1/c4-t32-b1 | B | 2,149 µs | 1,250 µs | 3,400 µs | 2,477 tps | 7.38 ms | 104.29 ms | 467.85 ms | 8 rolls | 2 syncs | 128 syncs | 1049 syncs | 8 pooled, 0 built | 17 pooled, 0 built | 19.8 s | 5,223 µs | 568 µs |
| c4-t32 | pass1/c4-t32-b2 | B | 4,670 µs | 2,618 µs | 7,288 µs | 1,589 tps | 14.42 ms | 166.65 ms | 458.48 ms | 5 rolls | 2 syncs | 142 syncs | 1197 syncs | 5 pooled, 0 built | 14 pooled, 0 built | 47.8 s | 12,945 µs | 1,410 µs |
| c4-t32 | pass1/c4-t32-a2 | A | 11,909 µs | 11,999 µs | 23,909 µs | 1,260 tps | 12.02 ms | 220.35 ms | 1431.57 ms | 4 rolls | 6 syncs | 218 syncs | 680 syncs | - | - | - | 40,765 µs | 3,558 µs |
| c8-t32 | pass1/c8-t32-a1 | A | 10,061 µs | 12,579 µs | 22,640 µs | 1,368 tps | 12.94 ms | 205.07 ms | 1618.94 ms | 4 rolls | 8 syncs | 190 syncs | 737 syncs | - | - | - | 51,909 µs | 2,961 µs |

| cell | A, mean of the two spans | B, mean | the fall | A/A in this pass | B/B in this pass | A/A over GE-S2's runs | A/A over the runs of GE-S1's binary the rule counts | with the runs left out for cause | a third or more | larger than the spread | GE-Q2 (a)'s first clause |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 14,458 µs (2 runs) | 5,344 µs (2 runs) | 63.0 % | 377.5 % | 114.4 % | 37.7 % (4 runs) | 416.2 % (6 runs) | none left out | yes | no | not met |

- **The pool's build slowed with the device**: 2.5 GiB in 19.8 s before
  the first arm cell and in 47.8 s before the second.
- **A's cells after it ran on that device**: 23,909 µs of the two spans at
  4 cores (1,260 tps) and 22,640 µs at 8 (1,368 tps), a device write at
  40.8 and 51.9 ms in the mean and a cache flush at 3.0 to 3.6 ms, against
  5,007 µs, 4,215 tps, 5.8 ms and 0.37 ms in that pass's first cell.
- **The pass is void as an A/B** - by the rule its clause is not met, the
  spread being 416 % over the six runs it counts (377 % between the pass's
  own two) - **and it is a finding about the bench**: a
  burst of 2.5 GiB written through the page cache before a cell changes
  what the next four cells measure, whatever binary they run.

The first pass's device counters, a cell's window a row:

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 4,816 writes/s | 82.40 MiB/s | 5,750 µs | 1,803 flushes/s | 371 µs | 66.8 % of the time | 89.9 % of the time |
| c4-t32-b1, its window | 27 s | 4,022 writes/s | 37.13 MiB/s | 5,223 µs | 1,488 flushes/s | 568 µs | 84.5 % of the time | 96.0 % of the time |
| c4-t32-b2, its window | 27 s | 2,130 writes/s | 26.63 MiB/s | 12,945 µs | 614 flushes/s | 1,410 µs | 86.5 % of the time | 97.9 % of the time |
| c4-t32-a2, its window | 27 s | 1,376 writes/s | 34.22 MiB/s | 40,765 µs | 191 flushes/s | 3,558 µs | 68.1 % of the time | 98.7 % of the time |
| c8-t32-a1, its window | 27 s | 1,339 writes/s | 33.96 MiB/s | 51,909 µs | 235 flushes/s | 2,961 µs | 69.5 % of the time | 98.7 % of the time |

The device's state by the lone syncer, 6 s a line (the first four lines
follow the first pass and the pool's first build):

```
20:42:48 (KST) lone syncer: 27386 syncs in 6.0 s, 8.2 ms and over 162; device: 27416 flushes, 188 us a flush, 16145 us a write
20:44:37 (KST) pool: 40 files, 2561 MiB, 20.418481949 s
20:44:44 (KST) lone syncer: 22608 syncs in 6.0 s, 8.2 ms and over 274; device: 22638 flushes, 261 us a flush, 10540 us a write
20:46:05 (KST) lone syncer: 56428 syncs in 6.0 s, 8.2 ms and over 136; device: 56462 flushes, 101 us a flush, 321 us a write
20:46:44 (KST) lone syncer: 58979 syncs in 6.0 s, 8.2 ms and over 100; device: 59026 flushes, 96 us a flush, 497 us a write
20:49:47 (KST) lone syncer: 37022 syncs in 6.0 s, 8.2 ms and over 164; device: 37059 flushes, 157 us a flush, 7859 us a write
20:51:03 (KST) lone syncer: 13449 syncs in 6.0 s, 8.2 ms and over 356; device: 13496 flushes, 454 us a flush, 72823 us a write
20:52:26 (KST) lone syncer: 46523 syncs in 6.0 s, 8.2 ms and over 229; device: 46554 flushes, 123 us a flush, 7749 us a write
20:52:53 (KST) lone syncer: 39523 syncs in 6.0 s, 8.2 ms and over 138; device: 39561 flushes, 145 us a flush, 5594 us a write
20:53:52 (KST) lone syncer: 46864 syncs in 6.0 s, 8.2 ms and over 201; device: 46890 flushes, 122 us a flush, 4819 us a write
20:56:49 (KST) lone syncer: 10119 syncs in 6.0 s, 8.2 ms and over 333; device: 10156 flushes, 602 us a flush, 66765 us a write
20:58:12 (KST) lone syncer: 42625 syncs in 6.0 s, 8.2 ms and over 179; device: 42657 flushes, 133 us a flush, 5189 us a write
21:00:06 (KST) lone syncer: 44363 syncs in 6.0 s, 8.2 ms and over 236; device: 44569 flushes, 134 us a flush, 6248 us a write
21:22:35 (KST) pool: 24 files, 1537 MiB, 3.754808980 s
21:24:11 (KST) lone syncer: 56496 syncs in 6.0 s, 8.2 ms and over 165; device: 56519 flushes, 101 us a flush, 116 us a write
21:26:07 (KST) lone syncer: 41663 syncs in 6.0 s, 8.2 ms and over 109; device: 41691 flushes, 137 us a flush, 6720 us a write
```

- **The device recovers most of the way in about 80 s of idle**: 22,608
  syncs in 6 s right after the pool's build and 56,428 syncs 81 s later;
  after a cell of A, 13,449 then 46,523 and 10,119 then 42,625, each 83 s
  apart.
- **A cell of A can leave it slow**: 13,449 and 10,119 syncs after
  `c8-t32-a1` and `c8-t32-a2` (a device write at 72.8 and 66.8 ms), 37,022
  after `c4-t32-a2`, 41,663 after `c1-t32-a2`; 46,864 and 44,363 after the
  two arm cells a probe followed. Each probe under 33,000 was waited out
  before the next group; **inside a group no probe ran**, and a cell that
  follows a cell of A may have begun on a slow device.
- **GE-S2's cells ran back to back with no probe.** Its A/A spreads (38 %
  at 4 cores over four runs) may carry this.

## The arm's refusal: a recycled body is read as the log

The second pass's second arm cell did not start
(`archive/ge/s3/c4-t32-b2-refused.stdout.log`):

```
startup failed: WalManager: lsn 67108776 is at or past the append point 22328; no such record was logged
```

**What is measured**: the pool's first file had been segment 0 of the
cell before and still held that cell's records; taken again as segment 0
of a fresh instance, the instance refused to start, naming an LSN 88
bytes under 64 MiB with its own append point at 22,328. **CLA's reading,
not traced**: the stale records sit at the positions their LSNs name, so a
record's check (`lsn == position` and a CRC, `docs/spec/wal.md` §4.2)
passes them, and a reader at startup took one up while the append point
stayed where the fresh log ended; which reader - a page's write-back or
the checkpoint's end asking for that LSN to be durable - is not
determined. A loud refusal here, on a fresh data file.

**What it shows for G**: the shape of the hazard the order's §5a marks
`[quiet-wrong]` for a recycled segment - a stale record at the position
its LSN names. The arm made that shape by giving one instance's segment 0
to another instance as its segment 0; a recycled segment inside one
instance's run comes from a lower segment number and would not (the forms
table, `[design]`). It is not a failure of that form; it is what its
proof must exclude. The pass was continued with 64 KiB of zeros at each
pooled file's head; that no stale record past them was read is inferred
from every later cell starting and passing eqbench's five checks.

## The hypothesis, the bar, and what follows

| item | verdict | by |
|---|---|---|
| H7: with no body built inside a cell's window the two spans fall by a third at `c4-t32` and `c8-t32`, beyond the A/A spread | **stands, on the means** | 80.7 % against a spread of 74.6 %; 56.8 % against 42.7 % |
| GE-Q2 (a), first clause: a third at 4 and 8 cores, beyond the floor | met by the arm, `[assumed]` near the ceiling of a form (the Stamp lists how the arm differs) | the same |
| GE-Q2 (a), guard: no one-core, `strict` or `relaxed` cell moved beyond it | **not established**: `strict` and `relaxed` were not run. At one core the judged figure moved down 73.1 %, beyond its 18.4 % spread | "One core" above |
| GE-R8: one core pays nothing | **not kept by the arm**: the rate fell 26.0 % over two pairs (beyond the 13.0 % between A's four runs) and the p99 went from 32.7 to 61.3 ms; the rate and the p99 are no bar under GE-Q2 | "One core" above |
| Does the body's 64 MiB bring the device's 10 ms mode on (GE-S2's open item) | it adds no syncs of that length (850 to 892 against 923 to 1,078 a window); it raises what each costs the commits | the classes above |

**CLA's proposal, adopted under auto gate** (the order's §5a, from this
stage's commit): **no form of G is built in GE.**

- The bar is not shown cleared: its guard is unrun for two durability
  classes, and the order runs GE-S4 and GE-S5 only on a cleared bar.
- At one core the arm's rate fell 26 % over two pairs, by a cause not
  determined; one candidate, FA-S4's inline policy, is outside GE (GE-Q5,
  the order's §7).
- The form that would take the arm's fall, a recycled segment, is
  `[quiet-wrong]` at recovery, and this stage showed the shape of the
  hazard its proof must exclude.
- What is left of the milestone's budget (about 21 minutes) does not hold
  a proof's cells, the suite and the close's A/B over a change of the
  log's device.

GE-S4 and GE-S5 are not run; GE-S6 closes GE with the body's build
recorded in `docs/inflight/known-gaps.md` and a recommendation for an
order of its own. **Passed over**: (1) GE-S4 on paper now for the
recycled form - the proof is owed to the order that builds it; (2)
running `strict` and `relaxed` first and deciding after - the cells are
the operator's option, and the milestone's remaining minutes go to its
close.

**The forms of G, as far as this stage reads them** (`[design]`, CLA's,
unbuilt; GE-R2's count is an estimate from the source at `3ddad5856`):

| form | what it is | what it would take off | what it must keep | estimated change |
|---|---|---|---|---|
| a recycled segment | a segment the log's recycling would unlink (`ReclaimDetached`) is kept and taken as the next body; only a header is written | the arm's whole fall: no body is written at all. The cells removed 7 to 9 segments a window against 9 to 10 rolls, so recycling supplies about what the rolls ask for once the first checkpoints have passed | `[quiet-wrong]`: no stale record at the position its LSN names - within one instance's run a recycled file comes from a lower segment number, so none can (`[design]`, unproved); a mount, a restore and a point-in-time recovery must not find a kept file of a number they then write; GE-R9 (no format change) | about 60 to 100 lines in `src/wal/file_log_device.cpp`, no thread, no lock beyond `prepare_mutex_`, one table of kept files |
| a paced build | the body written and synced a piece at a time | not shown to take anything: GE-S2's `syncbench` had long syncs beside 3 of 3 bodies built with `fdatasync` after each 1 MiB, and the phase with `sync_file_range` proved nothing either way | nothing quiet-wrong; the device still takes 64 MiB a segment | about 10 lines |
| a body built when the device is idle | the preparer waits for a quiet device | nothing in a loaded cell, which has no quiet time; and a clock or a threshold would decide when the log's device is written (GE-R3) | - | not counted |

## Waits (last run)

Every cell is read under the sampler, so the two runs of a pair are run
alike (GE-R4); `archive/ge/s3/<cell>/window.json`.

| cell | rate | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush`, `sched.run_queue`, `app.lock_wait` |
|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,288 tps | 28 s | 8,633 samples (0 late) | Commit 74 %, CPU 19 %, Application 6 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 19 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 19 %, 1: 18 %, 2: 18 %, 3: 20 % | 7,036 µs, 683 µs, 482 µs |
| c4-t32-b1 | 3,343 tps | 28 s | 8,687 samples (385 late) | CPU 63 %, Commit 20 %, Application 16 %, System I/O 1 % | cpu.on_cpu 63 %, commit.wal_flush 20 %, app.lock_wait 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 5 %, 1: 5 %, 2: 5 %, 3: 5 % | 1,904 µs, 1,125 µs, 1,480 µs |
| c4-t32-a2 | 3,127 tps | 28 s | 8,643 samples (33 late) | Commit 76 %, CPU 18 %, Application 5 %, System I/O 1 % | commit.wal_flush 76 %, cpu.on_cpu 18 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 21 %, 2: 17 %, 3: 22 % | 7,534 µs, 673 µs, 488 µs |
| c4-t32-b2 | 3,554 tps | 28 s | 8,627 samples (187 late) | CPU 65 %, Application 18 %, Commit 16 %, System I/O 0 % | cpu.on_cpu 65 %, app.lock_wait 18 %, commit.wal_flush 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 4 %, 1: 4 %, 2: 5 %, 3: 4 % | 1,498 µs, 1,116 µs, 1,507 µs |
| c8-t32-a1 | 3,072 tps | 28 s | 8,380 samples (32 late) | Commit 77 %, CPU 16 %, Application 6 %, System I/O 1 % | commit.wal_flush 77 %, cpu.on_cpu 16 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 11 %, 1: 9 %, 2: 9 %, 3: 8 %, 4: 10 %, 5: 10 %, 6: 9 %, 7: 10 % | 7,775 µs, 371 µs, 480 µs |
| c8-t32-b1 | 4,430 tps | 28 s | 7,978 samples (56 late) | Commit 53 %, CPU 34 %, Application 12 %, System I/O 1 % | commit.wal_flush 53 %, cpu.on_cpu 34 %, app.lock_wait 12 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 6 %, 1: 7 %, 2: 7 %, 3: 7 %, 4: 7 %, 5: 6 %, 6: 7 %, 7: 6 % | 3,111 µs, 554 µs, 800 µs |
| c8-t32-b2 | 4,591 tps | 28 s | 7,842 samples (0 late) | Commit 60 %, CPU 29 %, Application 11 %, System I/O 1 % | commit.wal_flush 60 %, cpu.on_cpu 29 %, app.lock_wait 11 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 7 %, 1: 8 %, 2: 8 %, 3: 7 %, 4: 7 %, 5: 7 %, 6: 7 %, 7: 7 % | 3,503 µs, 493 µs, 653 µs |
| c8-t32-a2 | 2,708 tps | 28 s | 8,513 samples (0 late) | Commit 81 %, CPU 13 %, Application 5 %, System I/O 1 % | commit.wal_flush 81 %, cpu.on_cpu 13 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 10 %, 1: 9 %, 2: 12 %, 3: 9 %, 4: 12 %, 5: 10 %, 6: 10 %, 7: 10 % | 9,248 µs, 355 µs, 458 µs |
| c1-t32-a1 | 2,969 tps | 28 s | 8,889 samples (0 late) | Commit 72 %, CPU 23 %, Application 3 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 23 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 72 % | 7,708 µs, 1,126 µs, 347 µs |
| c1-t32-b1 | 2,009 tps | 28 s | 8,945 samples (162 late) | CPU 65 %, Commit 19 %, Application 16 %, System I/O 0 % | cpu.on_cpu 65 %, commit.wal_flush 19 %, app.lock_wait 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 19 % | 2,904 µs, 2,679 µs, 2,472 µs |
| c1-t32-b2 | 2,371 tps | 28 s | 8,915 samples (64 late) | CPU 69 %, Application 17 %, Commit 14 %, System I/O 0 % | cpu.on_cpu 69 %, app.lock_wait 17 %, commit.wal_flush 14 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 14 % | 2,098 µs, 2,792 µs, 2,161 µs |
| c1-t32-a2 | 2,952 tps | 28 s | 8,895 samples (32 late) | Commit 73 %, CPU 23 %, Application 3 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 23 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 73 % | 7,739 µs, 1,139 µs, 348 µs |

- **4 cores**: `commit.wal_flush` is 74 to 76 % of the sampled states in A
  and 16 to 20 % in B, where a session is on a CPU 63 to 65 % of the time
  and waiting for a lock 16 to 18 %. The wait moved off the log.
- **8 cores**: 77 to 81 % in A, 53 to 60 % in B; the log is still the
  first wait there, at 3,111 to 3,503 µs an operation against 7,775 to
  9,248 µs.
- **1 core**: 72 to 73 % in A, 14 to 19 % in B, where a session is on a
  CPU 65 to 69 % of the time and waiting for a lock 16 to 17 %.

## Against GE-S2's cells of the same shapes

GE-S2's runs of the same binary and shape, at `3ddad5856`
(`bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`),
and this stage's:

| cell | GE-S2, A: the two spans | this stage, A | this stage, B | GE-S2, A: rate | this stage, A | this stage, B | GE-S2's floor (the log on tmpfs): rate |
|---|---|---|---|---|---|---|---|
| c4-t32 | 4,632 to 6,380 µs (4 runs) | 7,127 and 8,085 µs | 1,097 and 1,846 µs | 3,506 to 4,608 tps (4 runs) | 3,127 and 3,288 tps | 3,343 and 3,554 tps | 8,776 tps |
| c8-t32 | 6,315 and 7,482 µs | 7,724 and 9,013 µs | 3,386 and 3,847 µs | 3,263 and 3,748 tps | 2,708 and 3,072 tps | 4,430 and 4,591 tps | 6,261 tps |
| c1-t32 | 8,189 and 9,075 µs | 7,668 and 7,694 µs | 1,672 and 2,457 µs | 2,628 and 2,838 tps | 2,952 and 2,969 tps | 2,009 and 2,371 tps | 3,947 tps |

- **A is slower here than in GE-S2 at 4 and 8 cores** - 6 to 32 % in the
  rate at 4 cores against GE-S2's four runs - one binary, a later hour.
  **Why is not established**: the first pass's writes ended 5 minutes
  before this pass's first cell and the pool's build 2 minutes before it,
  and the probe at that cell's start read the device's best of the stage
  (58,979 syncs). A figure of this stage is not set beside GE-S2's as a
  change of the engine.
- **B is 38 to 40 % of the floor's rate at 4 cores, 71 to 73 % at 8 and 51
  to 60 % at 1** (A is 75 % there):
  taking the body out leaves the device's 10 ms flush (593 to 2,540 µs a
  commit) and, at 4 cores, the CPU and the locks.

## What it means for the engine

- **The next segment's body is the largest single thing the engine itself
  puts beside a commit's sync.** One 64 MiB build a segment costs a commit
  4.8 to 6.1 ms of the two spans in the mean at 4 and 8 cores, 53 to 68 %
  of it outside the class of the body's own long syncs (an estimate from
  buckets), and it goes with the longest transactions (1.4 to 1.6 s in A
  against 0.16 to 0.29 s in B there).
- **It is worth an order, and not a line in GE's close.** The form that
  would take it is a recycled segment, whose safety is a statement about
  recovery; this stage met, in an arm, the shape that statement must
  exclude.
- **Shortening the commit's wait moves the wait, it does not remove it**:
  at 4 cores the rate is +7.5 % for 81 % less commit wait, with the CPU an
  operation at 2.3 to 2.5 times; at one core the rate falls. A change to the
  log's syncs is to be judged on the rate and the one-core row beside the
  spans, as GE-R4 and GE-R8 already ask.
- **The device's 10 ms flush stays** (as many syncs of that length with
  no body): 44 to 66 % of what is left of the two spans in B at 4 and 8
  cores, by the estimate. It has no candidate (the order's §5a at GE-S2).

## What is not established

- **Why the one-core rate falls** (two runs an arm): the inline syncs and
  the lock waits are not separated, and B's two runs are 18 % apart.
- **Why the server's CPU an operation is 2.3 to 2.5 times at 4 cores in B** (810
  to 863 µs against 343 to 347) and 1.2 to 1.4 times at 8. Not profiled.
- **Why a 10 ms sync costs the commits less with no body beside it** at
  as many such syncs; the reading given is `[assumed]`.
- **How much of the fall a buildable form keeps**: the arm writes no
  body, and differs from A in four more ways the Stamp lists, none of
  them measured; a recycled segment writes a header, and a kept file's
  supply at a start, after a checkpoint's pause or under an archive's hold
  is not measured.
- **`strict`, `relaxed` and 8 terminals**: not run; the bar's guard is
  unread for the two classes.
- **What slows the device after a burst**, and for how long under load:
  read from outside only (the lone syncer and `/proc/diskstats`); the
  session cannot trace the block layer.
