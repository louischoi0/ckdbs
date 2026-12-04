# IO-AA-001-S4: B-ring shortens a miss's park by a third and costs its core more CPU, not less (H3 refuted, `DEV-ASIS`); a ring at rest reads inside the floor (H4 stands, narrow); B-thread at rest reads above the opening commit in three of four rounds, carried to S5

Measured at `v3.6.5-47-g765451c59` (S3's landing commit, arms T and R)
against `v3.6.5-43-g4377c407e` (the commit IO-AA-001 opened from, arm O),
interleaved. Stage S4 of
`instructions/v3.6.0/workorder-io-aa-001-completion-queue.md` (§3 H3, H4;
R8, R9).

**Findings.**

1. **What B-ring changes is the miss's latency.** A statement parked on a
   miss waits `io.page_read` 76.2 to 92.7 µs per read under B-ring. Under
   B-thread it waits 127.1 to 154.7 µs, and at the opening commit 125.2 to
   152.8 µs (rounds 0 and 1, `DEV-GATED`, cells iii and iii4). That is 34 % to
   44 % shorter than B-thread, round by round. Rounds 2 and 3 (`DEV-ASIS`,
   cell iii) read 93.9 and 95.5 µs against B-thread's 136.6 and 143.6, 31 % to
   34 % shorter. The cold sessions' service p99 follows: 472.8 to 502.6 µs against 571.3 to
   601.8 µs at `cores = 1`, and 664.2 to 692.8 µs against 843.3 to 859.5 µs at
   `cores = 4`. B-thread reads as the opening commit does (H6): its cold p99
   lies inside the opening commit's spread, but its `io.page_read` reads 1.2 %
   to 6.4 % above the opening commit's in all four round-and-cell pairs of
   rounds 0 and 1.
2. **H3 is refuted.** A miss through B-ring does not cost its core less CPU.
   With `schedstat` at nanosecond resolution, core 0's reactor thread spent
   382.7 to 397.8 ms over a 10 s window of cell iii under B-ring. Under
   B-thread it spent 331.6 to 380.6 ms. That is 0.4 to 13.4 µs more per miss,
   round by round - inside B-thread's own 49.0 ms spread between its two
   rounds. Against the opening commit, whose core read 340.9 and 343.2 ms,
   B-ring's core reads 39.5 to 56.9 ms (8.0 to 11.5 µs a miss) more in both
   rounds; that is the reading outside a spread. Both rounds are `DEV-ASIS`
   (rounds 2 and 3); no `DEV-GATED` round has a nanosecond counter. The submission at phase 5 and the drain at phase 1 run on
   the core. Under B-thread the read is made by the page reader's threads,
   and their CPU is not the core's.
   The whole process is a different reading: 383.0 to 398.1 ms under B-ring
   against 398.1 to 454.4 ms under B-thread. The ring saves the threads' CPU,
   but not the core's.
3. **H4 stands, narrow.** A reactor with B-ring in force and nothing
   submitted reads inside the opening commit's floor:
   - at `cores = 1` and `cores = 4` in rounds 0 and 1 (`DEV-GATED`, 10 ms
     ticks);
   - at `cores = 1` in rounds 3, 4 and 5 (nanosecond counter): 432.8 to 437.6
     ms against the opening commit's 412.3 to 471.2.

   Round 2 read R 23 % above the opening commit, and the re-run did not repeat
   it (section 6). **B-thread at S3's commit read 15 % to 27 % above the
   opening commit at rest** in three of the four nanosecond rounds (rounds 2,
   4 and 5), and level with it or under it in the rest. Its cause is
   unverified, and S5's close A/B prices it (section 6).
4. **Nothing was refused or lost.** Every arm completed every statement due:
   0 errors in 36 cells.
   - **R9 holds:** one `io.page_read` per read in every cold cell. The
     driver's read count is the wait's count, so the independent reading is
     the process's device bytes: 7,898 to 8,450 B per counted read in every
     cold cell of rounds 0 to 3, one 8 KiB page each.
   - `disk_queue_full` was 0 in every R cell.
   - At the window's end, no `iou-wrk-*` thread existed in any R server. That
     is S1's deferred question: buffered reads with the page cache kept from
     answering were not served by io-wq workers there, as far as a
     window's-end census of threads can show.

## 1. Stamp

| | |
|---|---|
| Executed (UTC) | 2026-12-04. Builds 01:25:44 to 01:27:05. Rounds 0 and 1 (24 cells): runner 01:27:09 (load, rest, gate), cells 01:29:24 to 01:37:21. Rounds 2 and 3 (12 cells): runner 01:38:10 (rest, gate), cells 01:39:46 to 01:43:27. The cell-i re-run (rounds 4 and 5, section 6): asked 01:43:36, lock held by another session until 01:59:35, cells 01:59:35 to 02:02:11. Stage time: about 39 min wall-clock from the stage start at 01:24; with 10 % of the 15 min 59 s lock wait counted, about 25 min against the 25-minute budget, builds included |
| Method | **`DEV-GATED`** for rounds 0 and 1: one gate after the load and a 90 s rest read 74,315 syncs / 6 s, which is 91 % of 81,480. **`DEV-ASIS`** for rounds 2 and 3: their gate read 56,263, which is 69 %, and the runner did not stop on it. Rounds 2 and 3 are compared only with each other. The gate was read once per runner and not per cell, the same departure as S1 (`bench/README.md`'s per-cell gate); a cell writes only its log and checkpoint, 32 to 36 KiB a window. Rounds 2 and 3 depart from the method the work order marked for S4 (`DEV-GATED`) |
| Arm O | `4377c407e`, `v3.6.5-43-g4377c407e`, Release, sha256 prefix `3d9df297f081a527` |
| Arm T | `765451c59`, `v3.6.5-47-g765451c59`, Release, sha256 prefix `af175325a38d33a8`, default configuration (`disk_queue = thread`) |
| Arm R | arm T's binary with `disk_queue = ring`. B-ring was in force: `disk_queue_submitted` is 4,755 to 4,820 in every R cold cell, equal to that window's `pool_would_wait` and `miss_reruns`, and R's server has 4 threads against T's 8 (each with its WAL writer; T's four more are the page reader's). A window's `io.page_read` count less its would-wait parks is 131 to 190 under R (cell iii; 129 to 144 in iii4), 218 to 225 under O (cell iii) and -1 to 46 under T (cell iii). A read and its park fall into different windows at the edges, but that does not account for O's or R's figure. This file does not explain it |
| Builds | `git archive` of each commit into `~/bench-runs/io-aa-001/s4/src-<arm>`, built under `mlock build` (Release, `-j12`), on disk (XFS, `/`) |
| Host | 24 CPUs, 8 P-cores (0 to 7, 5.4 GHz, no SMT) and 16 E-cores; kernel 7.3.6-300.fc45. The server is on CPU 1 at `cores = 1` and on CPUs 0 to 3 at `cores = 4`; the clients are on CPUs 4 to 7 |
| Data | `de_big`, 900,000 rows `(id int64, c0 int64, pad char(1000))`, 128,960 pages (1,056,440,320 B), loaded once by arm T's binary (37.6 s) and mounted by every arm. Data file on `nvme0n1`, XFS |
| Driver | `tools/de_premise.py`, DE's close driver, extended by this stage: `--conf` (a config line, `disk_queue = ring`), `--ash`, a cell `i4` (cell i at `cores = 4`), and the server's CPU by thread from `/proc/<pid>/task/*/stat` (ticks) and `schedstat` (ns; rounds 2 and up). Runners: `archive/io-aa-001-s4/run.sh`, `run2.sh`, `run3.sh` |
| Shape | DE close: 4 hot sessions at 1,000 point reads/s over keys 1..700, and 4 cold sessions at 650/s over the relation. Pool 32,768 frames. Page cache dropped and limited by a memory scope in iii and iii4, warm in i and i4. **The window is 10 s after a 3 s warm-up, against DE's 20 s and 4 s**, cut for the stage's budget |
| Lock | Every run is under `mlock measure` and every build under `mlock build`. Rounds 0 to 3 did not wait. The re-run waited 15 min 59 s behind another session's measurement, of which 10 % (1.6 min) counts against the budget |
| ASH | The last run of each cell (round 1 in the first grid, round 3 in the second) ran with `ash_interval_ms = 100`; section 5 |
| Raw | `bench/v3.6.5/archive/io-aa-001-s4/`: `r01/` (rounds 0 and 1), `r23/` (2 and 3), `r45/` (the re-run), each a `de-<cell>-<arm>-r<n>.json` and `.s.log` and a `summary-*.json`; the runners, the build script, the gate readings and the status files. The driver is `tools/de_premise.py` at this commit; rounds 0 and 1 ran it before `schedstat` was added, and their JSON has no `on_cpu_ns` |
| Baseline | arm O, measured again in this run and interleaved. DE's own close (`bench/v3.4.14/results-de-close-v3.4.14-6-g1942cb9a.md`) ran on another host and is not compared |

**What was cut** (the stage's budget, 25 minutes):
- **DX's pool-pressure cell** was not run. It prices a full pool waiting on
  its writeback, which no backend changes.
- Cells ii, iv, v and vscan were not run.
- The window is 10 s.
- Two rounds per grid.

## 2. Cells

| cell | cores | cold | page cache | reads |
|---|---|---|---|---|
| i | 1 | none | warm | 0 misses: resident (H4) |
| iii | 1 | 4 sessions, 650/s | kept from answering | about 4,950 a window (H3) |
| i4 | 4 | none | warm | 0 misses (H4) |
| iii4 | 4 | 4 sessions, `analytic` on core 0 | kept from answering | about 4,950 (H3) |

## 3. Rounds 0 and 1 (`DEV-GATED`): latency, park, CPU

Hot = the never-miss sessions, from the schedule. Cold = the missing
sessions' service time. µs unless marked; each pair of numbers is round 0,
then round 1.

| cell | arm | hot p0 | hot p25 | hot p50 | hot p95 | hot p99 | cold p50 | cold p99 | `io.page_read` µs/read | server CPU s (ticks) | `cpu.on_cpu` ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| i | O | 96.3 / 46.5 | 239.4 / 242.5 | 278.0 / 290.2 | 452.0 / 453.2 | 533.6 / 527.6 | - | - | - | 0.41 / 0.43 | 188.5 / 201.2 |
| i | T | 59.8 / 83.4 | 225.5 / 233.4 | 271.3 / 281.3 | 440.6 / 444.7 | 513.8 / 521.9 | - | - | - | 0.37 / 0.39 | 170.7 / 182.6 |
| i | R | 56.5 / 78.4 | 260.8 / 236.7 | 341.2 / 271.3 | 495.7 / 442.0 | 629.9 / 513.8 | - | - | - | 0.44 / 0.37 | 206.8 / 167.7 |
| iii | O | 37.9 / 73.4 | 179.5 / 139.7 | 242.5 / 262.7 | 434.6 / 344.3 | 510.0 / 390.1 | 270.4 / 276.6 | 578.9 / 594.9 | 127.0 / 125.2 | 0.39 / 0.43 | 163.3 / 179.2 |
| iii | T | 52.9 / 88.0 | 139.0 / 199.8 | 269.2 / 260.4 | 339.3 / 466.8 | 393.6 / 541.4 | 278.9 / 260.1 | 601.8 / 571.3 | 135.1 / 127.1 | 0.44 / 0.40 | 180.2 / 159.7 |
| iii | R | 62.0 / 83.0 | 187.6 / 175.0 | 240.3 / 280.4 | 396.7 / 346.7 | 558.4 / 393.4 | **218.4 / 251.1** | **472.8 / 502.6** | **76.2 / 83.7** | 0.36 / 0.39 | 174.2 / 194.8 |
| i4 | O | 52.7 / 90.8 | 290.6 / 268.7 | 328.5 / 344.3 | 503.8 / 475.4 | 564.8 / 559.6 | - | - | - | 0.71 / 0.82 | 235.3 / 269.8 |
| i4 | T | 97.5 / 74.9 | 269.2 / 463.2 | 328.5 / 508.5 | 478.7 / 609.9 | 557.9 / 657.1 | - | - | - | 0.83 / 0.83 | 268.7 / 268.3 |
| i4 | R | 98.5 / 77.2 | 272.8 / 294.9 | 351.0 / 330.9 | 479.7 / 509.0 | 556.2 / 570.1 | - | - | - | 0.83 / 0.76 | 262.6 / 237.9 |
| iii4 | O | 105.4 / 101.8 | 327.3 / 365.7 | 485.9 / 497.8 | 616.3 / 607.7 | 660.4 / 657.8 | 325.2 / 330.2 | 837.6 / 844.0 | 152.8 / 151.1 | 1.20 / 1.20 | 501.3 / 500.9 |
| iii4 | T | 97.5 / 64.4 | 322.1 / 275.4 | 478.5 / 343.6 | 620.8 / 481.1 | 673.5 / 545.0 | 326.2 / 342.4 | 843.3 / 859.5 | 154.6 / 154.7 | 1.22 / 1.12 | 504.3 / 480.8 |
| iii4 | R | 81.3 / 89.6 | 283.2 / 361.9 | 352.1 / 461.8 | 494.0 / 566.7 | 560.3 / 622.5 | **291.3 / 301.1** | **664.2 / 692.8** | **87.2 / 92.7** | 1.07 / 1.11 | 476.3 / 489.4 |

Reads in a cold window: 4,934 to 4,954 in every arm, with `io.page_read`'s
count equal to the reads (R9). Hot sessions: 10,003 or 10,004 due and
completed in every cell. The hot latency's spread between two rounds of one
arm (up to 180 µs at p50 in i4 T) is wider than any difference between arms.
The hot sessions do not separate the backends at this window. The `analytic`
cold sessions are held on core 0 and the hot ones on cores 1 to 3, so a miss
does not reach them. In the cold cells, by contrast, the backends separate
outside every spread.

**The server's CPU at tick resolution cannot price a miss**: 4,950 misses
change a 10 s window by tens of milliseconds, and a tick is 10 ms. The
engine's `cpu.on_cpu` counts statements' on-CPU time and not phase 1's drain
or phase 5's submission. Rounds 2 and 3 add `schedstat`.

## 4. Rounds 2 and 3 (`DEV-ASIS`): the core's own CPU, ns

`core0` is the main thread's `schedstat` over the window: core 0's reactor
at `cores = 1`. `all` covers every thread of the server: under T, the
page reader's four threads; under R, none (4 server threads against 8).
Core 0's reactor runs on the main thread at every core count
(`Expeditor::RunUntilStopped`, `src/server/expeditor.cpp`).

| cell | arm | core0 ms r2 / r3 | all ms r2 / r3 | reads | `io.page_read` µs/read | cold p50 | hot p50 |
|---|---|---|---|---|---|---|---|
| i | O | 449.1 / 433.8 | 449.5 / 434.2 | 0 | - | - | 349.8 / 328.1 |
| i | T | 528.4 / 434.7 | 528.7 / 435.0 | 0 | - | - | 467.3 / 335.7 |
| i | R | 554.2 / 437.4 | 554.5 / 437.7 | 0 | - | - | 487.6 / 338.1 |
| iii | O | 340.9 / 343.2 | 413.4 / 421.7 | 4,928 / 4,955 | 131.9 / 148.2 | 266.6 / 281.1 | 238.7 / 236.0 |
| iii | T | 331.6 / 380.6 | 398.1 / 454.4 | 4,953 / 4,949 | 136.6 / 143.6 | 277.0 / 290.4 | 246.3 / 269.4 |
| iii | R | **397.8 / 382.7** | **398.1 / 383.0** | 4,958 / 4,945 | **93.9 / 95.5** | 256.8 / 261.5 | 280.1 / 242.2 |

**H3, read here.** Core 0's CPU under R less T, per miss, round by round:
- round 2: (397.8 - 331.6) ms / 4,955 = **+13.4 µs**;
- round 3: (382.7 - 380.6) ms / 4,947 = **+0.4 µs**.

The whole server's CPU: round 2 R and T both read 398.1 ms; round 3 R
reads 383.0 ms against T's 454.4 ms, 14.4 µs a miss less. **The core pays
more, or the same, and never less**: B-ring moves the read from the page
reader's threads onto the asking core. That is R2's design, made at phase 5
and drained at phase 1. Two rounds is a small sample, and round 3's +0.4 µs
is inside any floor. **The order's hypothesis, "costs its core less CPU",
is refuted**: no round reads it less.

Cell iii's core reads less CPU than cell i's in every arm (331.6 to 397.8
ms against 433.8 to 554.2). The two cells differ in the page cache's state and
in the memory scope as well as in the misses. This file does not explain
the difference and does not use it: every comparison is between arms within
one cell.

## 5. Waits (last run)

The last run is round 1 in the first grid and round 3 in the second, at
`ash_interval_ms = 100`. Raw: `de-<cell>-<arm>-r1.json` and `-r3.json`, keys
`ash`, `waits_delta`, `lock_waits`. The sampler never shows ON_CPU: CPU
reads as RUNNABLE (`sys-views.md` §6.7), and `idle.client` is never sampled.
`sys.lock_waits` was empty and `ash_busy` was 0 in every last run.

| cell | arm | samples (late) | top `sys.ash` groups (core, state, event) | top `sys.wait_stats` deltas (count, total µs) |
|---|---|---|---|---|
| iii | O | 101 (0) | 0 RUNNABLE cpu.on_cpu 99; 0 WAITING sysio.wal_write 2 | io.page_read 4,954 / 620,180; cpu.on_cpu 179,243; sched.run_queue 16,513 / 10,379 |
| iii | T | 82 (0) | 0 RUNNABLE 81; 0 WAITING sysio.checkpoint 1 | io.page_read 4,939 / 627,626; cpu.on_cpu 159,705; sched.run_queue 16,512 / 10,277 |
| iii | R | 100 (0) | 0 RUNNABLE 100 | io.page_read 4,945 / **414,025**; cpu.on_cpu 194,775; sched.run_queue 16,513 / 8,142 |
| iii4 | O | 110 (0) | 0 WAITING io.page_read 53; 3 RUNNABLE 38; 1 RUNNABLE 14 | io.page_read 4,934 / 745,482; cpu.on_cpu 500,863 |
| iii4 | T | 191 (0) | 1 RUNNABLE 101; 0 WAITING io.page_read 78 | io.page_read 4,952 / 766,076; cpu.on_cpu 480,815 |
| iii4 | R | 108 (0) | 1 RUNNABLE 102; **no io.page_read sample** | io.page_read 4,949 / **458,950**; cpu.on_cpu 489,375 |
| i | O / T / R | 91 / 91 / 77 (0) | core 0 RUNNABLE only, and 0 to 2 sysio.wal_write | cpu.on_cpu 201,238 / 182,556 / 167,682; no io.* |
| i4 | O / T / R | 101 / 28 / 107 (0) | O and R: one hot core RUNNABLE (95, 100), 2 or 3 a core elsewhere; T: 17 / 7 / 2 / 2 on cores 2 / 1 / 0 / 3 | cpu.on_cpu 269,769 / 268,320 / 237,940; no io.* |

At `cores = 4` the sampler shows the cold sessions on core 0 WAITING
`io.page_read` in 53 and 78 of their samples under O and T, and in none
under R. The exact figure is `sys.wait_stats`': 459 ms parked under R
against 745 to 766 ms. The last run of rounds 2 and 3 is in
`de-<cell>-<arm>-r3.json`, and its cell iii does not have that shape: core
0 WAITING `io.page_read` in 44 of R's 102 samples, 15 of O's 71 and none of
T's 99, while `sys.wait_stats` reads R parked least (472 ms against O's 734
and T's 711). At `cores = 1` and 100 ms, the sampler does not rank the arms;
`sys.wait_stats` does.

## 6. H4 and round 2

H4: "a reactor with nothing submitted makes no call for the queue: `cores
= 1`, and a resident workload at any core count, read inside the floor;
refuted if any such cell reads above A."

- **Rounds 0 and 1** (cells i and i4, ticks): R's server CPU is 0.37 to
  0.44 s against O's 0.41 to 0.43 at `cores = 1`, and 0.76 to 0.83 against
  O's 0.71 to 0.82 at `cores = 4`. R's `cpu.on_cpu` is 167.7 to 206.8 ms
  against O's 188.5 to 201.2, and 237.9 to 262.6 against 235.3 to 269.8.
  R's pair lies across O's in every reading; it is not above it.
- **Round 3** (ns): core 0 reads O 433.8, T 434.7, R 437.4 ms: R is 0.8 %
  over O and 0.6 % over T, inside any two-run spread these cells show.
- **Round 2** (ns): O 449.1, T 528.4, R 554.2 ms. Both of S3's arms read
  above O, and the hot sessions' p50 is 467 to 488 µs against O's 350 in
  the same round. T and R are one binary, and T has no ring. R over T is
  4.9 %. Round 2 ran under `DEV-ASIS` (the probe read 69 %), but cell i
  reads nothing from the device (0 B read in each of round 2's cell-i windows), so the
  device's state does not account for it. Round 2 ran its arms in the order
  O, T, R and the three readings rise in that order; round 3 ran R, T, O and
  reads flat. `host_before` named no competing process in either round. The
  cause is unverified. The same arms read inside O's spread in rounds 0, 1
  and 3. By H4's criterion as written ("any such cell reads above A"), round
  2 refutes it for both of S3's arms unless the re-run places it outside the
  floor's reading.

**Re-run of cell i, rounds 4 and 5** (`run3.sh`, 01:59:35 to 02:02:11 UTC,
`schedstat`, `DEV-ASIS`).
- The run waited 15 min 59 s for the measure lock, which another session's
  measurement held from 01:43:36. By the operator's rule, 10 % of that wait
  counts against the budget.
- The device was not read again. `status3`'s gate line repeats round 2's
  01:39:46 reading and is not a new one. Cell i reads nothing from the
  device.
- Order: round 4 O, T, R (round 2's order); round 5 R, T, O.
- 1-minute load before a cell: 0.95 to 1.47, and the other session's work
  had just ended.

| arm | core0 ms r4 / r5 | hot p0 | hot p25 | hot p50 | hot p95 | hot p99 |
|---|---|---|---|---|---|---|
| O | 471.2 / 412.3 | 94.4 / 81.1 | 284.9 / 238.4 | 371.9 / 277.5 | 588.7 / 446.6 | 656.6 / 522.9 |
| T | 542.1 / 524.7 | 40.1 / 95.8 | 394.8 / 342.4 | 482.3 / 437.5 | 600.6 / 553.4 | 659.5 / 607.7 |
| R | 437.6 / 432.8 | 94.4 / 94.9 | 254.6 / 253.9 | 328.3 / 326.2 | 456.6 / 459.0 | 539.1 / 537.6 |

10,003 hot statements due and done in every cell, 0 errors, R's
`disk_queue_submitted` 0.

**H4 stands, narrow.**
- Over rounds 2 to 5, arm O's core reads 412.3 to 471.2 ms, a spread of
  14 %. R reads 432.8 to 437.6 ms in rounds 3, 4 and 5, inside that spread.
  R reads under O in round 4 and 5.0 % over it in round 5.
- Round 2's R reading, 554.2 ms, is above A's spread, and nothing since has
  read the same: round 4 ran round 2's order and R read 7 % under O.
- By the order's criterion, one reading in six above A stands against H4,
  and it is not reproduced. The verdict is "stands" on five of six rounds,
  with that one reading named. It is not a pass of all six.

**A reading this stage does not resolve, carried to S5: B-thread at S3's
commit, at rest, above the opening commit.**
- Arm T is the default backend. Its core read above O in rounds 2, 4 and 5:
  528.4, 542.1 and 524.7 ms against 449.1, 471.2 and 412.3, that is +18 %,
  +15 % and +27 %. Its hot p50 was 437.5 to 482.3 µs against O's 277.5 to
  371.9.
- It read level with O in round 3 (434.7 against 433.8). In rounds 0 and 1
  (`DEV-GATED`, quiet host, ticks) it read under O: 0.37 and 0.39 s against
  0.41 and 0.43 s.
- R runs the same binary and reads inside O's spread. At rest the two arms
  differ in this:
  - R has the ring's descriptor in the readiness set and a phase-5 hook that
    is set.
  - T has the four page-reader threads and no hook.
- **The cause is unverified, and the reading is not a pass.** IO-AA-001-S5's
  close A/B prices T against O at `cores = 1`, resident, on `schedstat`.
  A regression it confirms gates the close.

## 7. What this measurement is not

- A 10 s window, two rounds per grid. DE's close used 20 s and four rounds
  for iii.
- No `cores = 4` nanosecond reading: rounds 2 and 3 ran only at `cores = 1`.
- The io-wq reading is a census at the window's end, not a trace of the
  window.
- The gate was read once per runner, not per cell. Rounds 2 and 3 are
  `DEV-ASIS`.
