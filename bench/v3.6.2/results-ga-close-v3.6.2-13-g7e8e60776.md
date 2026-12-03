# GA close - row records and undo appends packed in the log: the interleaved A/B of GA's whole change

Measured 2026-12-02 09:03:15-09:29:26 UTC on `wf-ga`: the base `e71412f32`
(`v3.6.2`, `origin/dev` as GA's code opened over it: FY closed, no GA code)
against the close `7e8e60776` (`v3.6.2-13-g7e8e60776`; its engine tree is
GA-S2's `6869aaf9e`, the merge beside it carrying `CLAUDE.md` and
`README.md` only), work order
`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` §5 (GA-S3,
GA-R2, GA-R4, GA-R7). Driver `tools/ga_s3.py` (arm `A` the base build, arm
`B` the close's, no spike and no environment switch on either), tables
`tools/ga_s3_report.py`; the runs and the full report, every unit of every
table, in `archive/ga-close-v3.6.2-13-g7e8e60776/` (`runs.jsonl.gz`,
`report.md`; the second run of one cell, `runs-rerun.jsonl.gz`,
`report-rerun.md`).

**The binaries.** `build-release` of each commit, `kds_server` only: the
base from a `git archive e71412f32` source copy under
`$HOME/bench-runs/ga/src-base` (sha256 `3b0838f402dcbedf...`), the close from
the worktree's `build-release` (`1f845f9029bc0190...`), each a copy under
`$HOME/bench-runs/ga/bin/`. Each server pinned to CPUs 0-7 by an `exec
taskset` wrapper (the host is P/E hybrid, 24 CPUs); the client (`eqbench`,
the copy S0 ran, sha256 `6c7714235929633d...`, and the driver's own four
threads for the counted cells) not pinned. Data and WAL under
`$HOME/bench-runs/ga/s3/` (xfs on `/dev/mapper/fedora-root`, an NVMe block
device); port 27631.

**The lock.** The two builds ran under one `mlock build`, requested and
taken at the same second, 43 s. The run under one `mlock measure`,
requested and taken at the same second (1796202195): no wait. The run took
26 min 11 s; with the builds and an 11 s smoke of one cell, about 27 min of
the close's 80. Host load at the run's start 2.21 (1 min) and at its end
3.03, on 24 CPUs with other sessions active; no compiler or `ctest` was
running at the start of any run (`builders` 0 in all 88), and the highest
1-min load a run started under was 3.31 (scenario 5 at four cores `strict`,
pass 5). **A second run** of that one cell, six passes, 12 runs, under its
own `mlock measure` (taken at once), 09:44:20-09:51:28 UTC, 7 min 8 s:
about 34 min of the close's 80 in all. Another project's benchmark, not
under the lock (`$HOME/bench-runs/dpa/`, its own `kds_server` and a
16-terminal client, a 600 s measure), wrote to the same device through the
whole of that second run; the first run ended before it started.

The host's 1-min load at each run's start, by pass (the first run):

| cell | dur | arm | load a pass |
|---|---|---|---|
| S5_1 | group | A | 2.21, 2.04, 1.23, 1.98, 2.45 |
| S5_1 | group | B | 2.16, 1.42, 1.54, 1.29, 2.62 |
| S5_1 | strict | A | 2.17, 1.80, 1.86, 1.96, 2.66 |
| S5_1 | strict | B | 1.96, 1.89, 2.06, 2.14, 2.25 |
| S5_4 | group | A | 1.89, 2.35, 1.75, 2.27, 2.36 |
| S5_4 | group | B | 2.85, 1.85, 2.25, 1.90, 3.07 |
| S5_4 | strict | A | 3.03, 2.31, 2.58, 2.17, 3.31 |
| S5_4 | strict | B | 2.97, 2.60, 2.18, 2.50, 3.01 |
| W16 | group | A | 2.73, 2.87, 2.44 |
| W16 | group | B | 2.46, 3.04, 2.22 |
| W16 | strict | A | 2.32, 2.36, 2.03 |
| W16 | strict | B | 2.02, 2.75, 1.80 |
| W64 | group | A | 1.87, 2.04, 1.62 |
| W64 | group | B | 1.80, 2.13, 1.53 |
| W64 | strict | A | 1.68, 2.13, 1.48 |
| W64 | strict | B | 1.53, 1.95, 1.38 |
| W256 | group | A | 1.52, 1.74, 1.32 |
| W256 | group | B | 1.51, 1.88, 1.29 |
| W256 | strict | A | 1.47, 1.52, 1.27 |
| W256 | strict | B | 1.37, 1.63, 1.31 |
| SP | group | A | 1.35, 1.31, 1.36 |
| SP | group | B | 1.35, 1.37, 1.33 |
| SP | strict | A | 1.40, 1.29, 1.31 |
| SP | strict | B | 1.37, 1.29, 1.26 |

**The design.** A pass runs every cell at `group` and at `strict` on both
arms back to back; the order of the two arms alternates by pass (`A, B`
then `B, A`). Scenario 5 (eqbench's order-entry mix, `terminals=8`,
`alone=50`, `warmup=5`, `seed=5`, a 20 s mix) at one core (`S5_1`) and at
four (`S5_4`): 5 passes. The width cells `W16`, `W64`, `W256` (one table
`(id, k, n, s varchar(N))` holding a 12-byte value: 20,000 inserts, then
20,000 single-counter updates, by 4 clients at one core) and the spill cell
`SP` (`varchar(16)` holding a 200-byte value: 10,000 inserts, 10,000 counter
updates, 10,000 updates of the spilled value): 3 passes. 88 runs, none
failed: every scenario 5 run ended `rc=0` with its five consistency checks
passing, and no counted statement was refused. Pass 5 of `S5_4 strict`
counted 3 (`A`) and 4 (`B`) client retries of a conflict.

**What was cut, against `bench/README.md` and the order.** Scenario 5 is
S0's 20 s mix, not EO's 60 s. Five passes and three, not more. No
PostgreSQL arm: S0 ran it on these cells
(`bench/v3.5.3/results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`) and the close sets
no new figure beside it. The server's CPU is `/proc/<pid>/stat` over the
measured window, whose 10 ms tick is 3 to 6 % of a counted phase's CPU. The
arm-B row tallies are `SHOW META`'s (`wal_row_*`, `wal_packed_row_*`); arm A
has no such keys, so its row records' bytes are read as the difference of
the two arms' untallied remainder. Every run set `ash_interval_ms = 100`,
so no run is a configuration of its own.

## GA-R2 and GA-R7 in scenario 5

Median over the 5 passes [min, max]. A row is a commit; throughput is the
commits of the 20 s mix over its window; the client's latency is a
transaction's (eqbench); the server's CPU is its process's over the window
a commit; the commit wait is `commit.wal_flush`'s total over its count.

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 5 | 1,753 [1,431, 1,997] rows/s | 2,281 [2,068, 2,344] us | 18,974 [17,976, 21,372] us | 228.5 [227.0, 232.7] us | 7,787 [7,705, 7,916] B | 2,548 [2,140, 3,455] us |
| S5_1 | group | B | 5 | 2,029 [1,693, 2,152] rows/s | 2,149 [2,062, 2,197] us | 18,098 [16,222, 19,720] us | 229.3 [228.3, 234.7] us | 5,598 [5,569, 5,721] B | 2,142 [1,538, 2,954] us |
| S5_1 | strict | A | 5 | 1,608 [1,385, 1,622] rows/s | 2,670 [2,659, 2,850] us | 23,170 [22,835, 26,159] us | 229.9 [229.5, 233.9] us | 7,787 [7,776, 7,924] B | 392 [385, 495] us |
| S5_1 | strict | B | 5 | 1,619 [1,411, 1,672] rows/s | 2,737 [2,632, 2,821] us | 22,827 [22,341, 26,618] us | 233.8 [232.1, 236.1] us | 5,666 [5,649, 5,794] B | 382 [361, 474] us |
| S5_4 | group | A | 5 | 2,416 [2,036, 2,589] rows/s | 1,119 [1,058, 1,154] us | 17,453 [14,246, 19,473] us | 332.5 [330.6, 337.1] us | 8,093 [8,051, 8,128] B | 2,562 [2,324, 3,185] us |
| S5_4 | group | B | 5 | 2,634 [2,354, 3,146] rows/s | 1,068 [1,002, 1,189] us | 17,151 [14,059, 18,150] us | 333.1 [330.5, 339.3] us | 5,934 [5,898, 6,017] B | 2,265 [1,744, 2,626] us |
| S5_4 | strict | A | 5 | 2,049 [1,778, 2,212] rows/s | 1,379 [1,318, 1,415] us | 18,890 [18,675, 20,644] us | 346.6 [343.5, 351.6] us | 8,032 [7,999, 8,075] B | 1,923 [1,634, 2,253] us |
| S5_4 | strict | B | 5 | 2,221 [1,616, 2,366] rows/s | 1,430 [1,340, 1,474] us | 18,389 [16,131, 21,788] us | 347.7 [345.5, 357.4] us | 5,944 [5,913, 6,100] B | 1,617 [1,485, 2,556] us |

`B` / `A` a pass, paired:

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| S5_1 | group | 1.183, 1.016, 1.181, 1.097, 1.041 (median 1.097) | 0.865, 1.007, 0.855, 0.954, 1.010 (median 0.954) | 1.009, 1.008, 0.997, 1.007, 1.011 (median 1.008) | 0.723, 0.719, 0.715, 0.727, 0.726 (median 0.723) | 0.855, 1.001, 0.811, 0.667, 0.961 (median 0.855) |
| S5_1 | strict | 1.019, 0.998, 1.033, 1.021, 1.026 (median 1.021) | 1.043, 0.985, 0.978, 0.985, 1.014 (median 0.985) | 1.009, 1.016, 1.009, 1.019, 1.012 (median 1.012) | 0.731, 0.728, 0.726, 0.726, 0.730 (median 0.728) | 0.958, 0.992, 0.936, 0.946, 0.955 (median 0.955) |
| S5_4 | group | 1.029, 1.303, 1.241, 1.191, 1.157 (median 1.191) | 1.023, 0.987, 0.972, 0.916, 0.932 (median 0.972) | 1.003, 0.994, 0.997, 1.000, 1.006 (median 1.000) | 0.732, 0.726, 0.740, 0.734, 0.743 (median 0.734) | 0.960, 0.681, 0.749, 0.775, 0.825 (median 0.775) |
| S5_4 | strict | 1.015, 1.111, 1.084, 1.186, 0.811 (median 1.084) | 1.024, 0.854, 0.973, 0.805, 1.158 (median 0.973) | 1.006, 1.004, 0.994, 0.998, 1.031 (median 1.004) | 0.737, 0.750, 0.739, 0.732, 0.763 (median 0.739) | 0.989, 0.828, 0.841, 0.790, 1.322 (median 0.841) |

`commit.wal_flush` over the five passes summed, its quantiles (the log2
bucket's upper bound), the segment rolls and the roll-blocked waits (count,
total us) a pass:

| unit | dur | arm | waits | total | mean | p50 | p95 | p99 | rolls a pass | roll-blocked a pass |
|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 168,844 | 443.5 s | 2,627 us | 256 us | 16,384 us | 16,384 us | 4, 5, 4, 5, 4 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_1 | group | B | 183,038 | 412.3 s | 2,253 us | 256 us | 16,384 us | 16,384 us | 3, 4, 4, 4, 3 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | A | 141,099 | 59.8 s | 424 us | 128 us | 512 us | 16,384 us | 4, 4, 4, 4, 4 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | B | 143,993 | 58.4 s | 406 us | 128 us | 512 us | 16,384 us | 3, 3, 3, 3, 3 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_4 | group | A | 223,257 | 597.7 s | 2,677 us | 256 us | 16,384 us | 16,384 us | 6, 6, 5, 7, 5 | 17 (36,249), 18 (11,131), 13 (38,603), 21 (85,538), 14 (51,039) |
| S5_4 | group | B | 265,593 | 562.7 s | 2,119 us | 256 us | 16,384 us | 16,384 us | 5, 6, 5, 6, 5 | 15 (15,225), 16 (41,738), 13 (87,521), 15 (68,114), 14 (89,541) |
| S5_4 | strict | A | 187,767 | 355.4 s | 1,893 us | 256 us | 16,384 us | 16,384 us | 6, 5, 5, 5, 5 | 16 (36,263), 12 (47,766), 11 (5,849), 12 (123,143), 14 (16,647) |
| S5_4 | strict | B | 195,310 | 344.3 s | 1,763 us | 256 us | 16,384 us | 16,384 us | 4, 5, 4, 4, 3 | 9 (7,534), 12 (40,673), 8 (32,250), 9 (30,505), 7 (30,711) |

The client's latency a transaction, the median over the passes of each
quantile:

| unit | dur | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 77 us | 1,162 us | 2,281 us | 15,316 us | 18,974 us | 639,486 us |
| S5_1 | group | B | 77 us | 1,036 us | 2,149 us | 13,864 us | 18,098 us | 390,586 us |
| S5_1 | strict | A | 66 us | 1,343 us | 2,670 us | 16,436 us | 23,170 us | 469,257 us |
| S5_1 | strict | B | 63 us | 1,368 us | 2,737 us | 16,212 us | 22,827 us | 547,726 us |
| S5_4 | group | A | 57 us | 459 us | 1,119 us | 14,071 us | 17,453 us | 1,159,010 us |
| S5_4 | group | B | 55 us | 440 us | 1,068 us | 14,337 us | 17,151 us | 564,837 us |
| S5_4 | strict | A | 52 us | 780 us | 1,379 us | 15,416 us | 18,890 us | 654,967 us |
| S5_4 | strict | B | 53 us | 792 us | 1,430 us | 14,871 us | 18,389 us | 648,259 us |

**The part measured** - arm B's row records and undo appends, the five
passes summed. None was logged as its row kind:

| unit | dur | rows | log | packed records | packed bytes | logged as the row kind | their share of the log | a packed record |
|---|---|---|---|---|---|---|---|---|
| S5_1 | group | 194,653 | 1,095,038,264 B | 7,566,453 | 611,264,488 B | 0 (0 B) | 55.8 % | 80.8 B |
| S5_1 | strict | 156,499 | 892,218,656 B | 6,089,267 | 492,652,008 B | 0 (0 B) | 55.2 % | 80.9 B |
| S5_4 | group | 278,586 | 1,654,933,416 B | 10,857,903 | 886,392,448 B | 0 (0 B) | 53.6 % | 81.6 B |
| S5_4 | strict | 212,137 | 1,267,811,864 B | 8,260,033 | 672,492,672 B | 0 (0 B) | 53.0 % | 81.4 B |

By class, bytes a commit, the passes pooled. Arm A has no row tally: its
row records are read as its untallied remainder less arm B's ("everything
else": the transaction, index, var-heap and checkpoint records):

| unit | dur | arm | the whole log | row records and undo appends | splits | page images | everything else |
|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 7,793 B | 5,245 B (read) | 1,213 B | 885 B | 450 B (taken as B's) |
| S5_1 | group | B | 5,626 B | 3,140 B | 1,214 B | 821 B | 450 B |
| S5_1 | strict | A | 7,831 B | 5,246 B (read) | 1,214 B | 920 B | 450 B (taken as B's) |
| S5_1 | strict | B | 5,701 B | 3,148 B | 1,209 B | 894 B | 450 B |
| S5_4 | group | A | 8,086 B | 5,254 B (read) | 1,215 B | 1,167 B | 451 B (taken as B's) |
| S5_4 | group | B | 5,940 B | 3,182 B | 1,231 B | 1,077 B | 451 B |
| S5_4 | strict | A | 8,038 B | 5,241 B (read) | 1,204 B | 1,141 B | 452 B (taken as B's) |
| S5_4 | strict | B | 5,976 B | 3,170 B | 1,210 B | 1,145 B | 452 B |

## `S5_4 strict` run again (GA-R7)

Pass 5 of the first run gave this cell a throughput ratio of 0.811, outside
its other four (1.015 to 1.186). The cell was run again, six passes, both
arms back to back, the order alternating. **The second run is not on the
first run's host state**: another project's benchmark wrote to the same
device throughout (the stamp), so both arms ran at 356 to 854 commits/s
where the first run's ran at 1,616 to 2,366, and the client's p99 is 125 to
369 ms. Its ratios compare two arms under the same disturbance; its
absolute figures are no reading of the engine.

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| S5_4 | strict | A | 6 | 585 [356, 854] rows/s | 1,967 [1,814, 2,563] us | 186,625 [129,637, 369,365] us | 391.9 [373.2, 575.6] us | 8,698 [8,537, 9,517] B | 6,490 [4,345, 10,901] us |
| S5_4 | strict | B | 6 | 765 [560, 812] rows/s | 1,893 [1,816, 2,074] us | 143,118 [125,051, 262,731] us | 385.1 [378.9, 396.0] us | 6,492 [6,358, 6,761] B | 5,360 [4,803, 6,969] us |

`B` / `A` a pass, paired:

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| S5_4 | strict | 0.946, 1.045, 1.251, 1.369, 1.575, 1.075 (median 1.163) | 1.068, 0.928, 0.768, 0.692, 0.711, 0.886 (median 0.827) | 1.020, 0.658, 0.997, 0.980, 0.913, 0.999 (median 0.988) | 0.750, 0.765, 0.726, 0.731, 0.706, 0.779 (median 0.740) | 1.166, 0.988, 0.859, 0.797, 0.639, 0.895 (median 0.877) |

The host's 1-min load at each run's start, by pass:

| cell | dur | arm | load a pass |
|---|---|---|---|
| S5_4 | strict | A | 3.37, 4.03, 4.09, 4.16, 4.22, 4.41 |
| S5_4 | strict | B | 3.55, 4.08, 4.55, 4.37, 4.11, 4.50 |

Every run ended `rc=0` with its five checks passing; `builders` 0 at every
start. This run's own tables, its waits (ASH, every pass) among them, are
the archive's `report-rerun.md`, and its runs `runs-rerun.jsonl.gz`.

## The width and spill cells

Median over the 3 passes [min, max]; a row is a statement.

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| W16 insert | group | A | 3 | 4,397 [4,368, 4,422] rows/s | 254 [251, 257] us | 15,719 [15,685, 15,728] us | 14.5 [14.5, 14.5] us | 349 [338, 349] B | 801 [801, 804] us |
| W16 insert | group | B | 3 | 4,512 [4,408, 4,890] rows/s | 267 [251, 281] us | 13,887 [13,498, 14,148] us | 14.5 [11.0, 14.5] us | 274 [274, 275] B | 741 [527, 800] us |
| W16 insert | strict | A | 3 | 2,518 [2,144, 3,072] rows/s | 581 [574, 587] us | 16,093 [11,796, 16,485] us | 11.5 [11.0, 12.5] us | 351 [351, 351] B | 385 [314, 454] us |
| W16 insert | strict | B | 3 | 3,147 [2,824, 3,202] rows/s | 561 [503, 579] us | 12,757 [11,765, 16,180] us | 11.5 [11.0, 12.5] us | 275 [275, 276] B | 306 [301, 343] us |
| W16 update | group | A | 3 | 4,520 [4,468, 4,826] rows/s | 250 [248, 252] us | 14,109 [13,840, 15,648] us | 15.5 [15.0, 15.5] us | 312 [312, 313] B | 782 [738, 804] us |
| W16 update | group | B | 3 | 4,435 [4,303, 5,343] rows/s | 253 [247, 283] us | 15,695 [5,678, 15,704] us | 16.0 [13.0, 16.5] us | 248 [245, 249] B | 811 [545, 814] us |
| W16 update | strict | A | 3 | 2,479 [2,436, 3,195] rows/s | 495 [491, 595] us | 13,067 [12,831, 15,904] us | 13.0 [12.5, 14.0] us | 318 [316, 318] B | 391 [301, 398] us |
| W16 update | strict | B | 3 | 3,158 [2,795, 3,205] rows/s | 502 [495, 587] us | 12,799 [12,713, 13,526] us | 12.5 [12.5, 14.0] us | 252 [252, 252] B | 305 [301, 345] us |
| W64 insert | group | A | 3 | 5,915 [4,949, 6,158] rows/s | 245 [243, 278] us | 12,542 [12,471, 12,624] us | 13.5 [13.5, 14.0] us | 423 [423, 424] B | 582 [573, 662] us |
| W64 insert | group | B | 3 | 5,039 [4,612, 5,842] rows/s | 279 [248, 303] us | 12,523 [10,940, 12,773] us | 13.5 [11.5, 15.0] us | 303 [302, 303] B | 588 [515, 705] us |
| W64 insert | strict | A | 3 | 3,132 [3,053, 3,165] rows/s | 526 [495, 532] us | 11,886 [11,812, 13,398] us | 11.5 [11.0, 11.5] us | 425 [424, 425] B | 308 [305, 316] us |
| W64 insert | strict | B | 3 | 3,053 [3,047, 3,164] rows/s | 559 [466, 561] us | 12,019 [11,802, 13,199] us | 12.0 [11.0, 12.0] us | 304 [304, 304] B | 316 [305, 317] us |
| W64 update | group | A | 3 | 6,191 [5,830, 6,340] rows/s | 242 [236, 246] us | 11,253 [11,153, 12,585] us | 14.5 [14.0, 14.5] us | 396 [395, 403] B | 579 [555, 609] us |
| W64 update | group | B | 3 | 6,109 [5,824, 6,119] rows/s | 245 [242, 248] us | 11,280 [11,172, 11,569] us | 14.5 [14.0, 14.5] us | 249 [244, 254] B | 575 [568, 602] us |
| W64 update | strict | A | 3 | 3,118 [3,090, 3,142] rows/s | 508 [502, 574] us | 13,259 [11,836, 13,532] us | 13.0 [12.5, 13.0] us | 414 [414, 414] B | 308 [306, 312] us |
| W64 update | strict | B | 3 | 3,130 [3,107, 3,863] rows/s | 497 [474, 593] us | 13,146 [7,244, 13,393] us | 12.5 [12.0, 12.5] us | 261 [261, 261] B | 308 [247, 310] us |
| W256 insert | group | A | 3 | 6,013 [5,223, 13,471] rows/s | 266 [249, 292] us | 10,773 [482, 11,309] us | 11.0 [8.0, 14.5] us | 736 [733, 736] B | 438 [134, 574] us |
| W256 insert | group | B | 3 | 6,139 [5,318, 9,716] rows/s | 265 [248, 285] us | 10,816 [10,443, 11,305] us | 11.5 [9.5, 13.5] us | 441 [440, 441] B | 484 [259, 563] us |
| W256 insert | strict | A | 3 | 2,983 [1,895, 3,128] rows/s | 512 [486, 539] us | 16,049 [12,818, 16,756] us | 12.5 [12.0, 14.5] us | 729 [702, 739] B | 323 [308, 514] us |
| W256 insert | strict | B | 3 | 3,287 [1,777, 7,015] rows/s | 494 [487, 583] us | 12,511 [1,424, 16,880] us | 12.0 [9.5, 14.0] us | 443 [405, 443] B | 293 [132, 549] us |
| W256 update | group | A | 3 | 5,930 [2,621, 12,929] rows/s | 273 [238, 281] us | 11,468 [562, 13,351] us | 15.0 [9.0, 21.5] us | 791 [762, 793] B | 590 [138, 1,345] us |
| W256 update | group | B | 3 | 5,753 [5,497, 5,910] rows/s | 245 [238, 269] us | 11,593 [11,355, 12,578] us | 15.0 [12.5, 15.0] us | 259 [239, 264] B | 584 [507, 603] us |
| W256 update | strict | A | 3 | 2,938 [1,803, 4,928] rows/s | 487 [454, 570] us | 13,354 [5,281, 16,605] us | 12.0 [10.0, 15.0] us | 808 [806, 810] B | 328 [193, 540] us |
| W256 update | strict | B | 3 | 3,209 [2,764, 7,064] rows/s | 507 [476, 513] us | 13,131 [1,352, 15,768] us | 12.5 [11.0, 13.0] us | 282 [246, 282] B | 299 [131, 350] us |
| SP insert | group | A | 3 | 5,800 [4,231, 12,357] rows/s | 272 [260, 308] us | 4,660 [710, 13,940] us | 10.0 [8.0, 16.0] us | 860 [860, 861] B | 328 [140, 747] us |
| SP insert | group | B | 3 | 7,093 [4,332, 12,088] rows/s | 271 [258, 275] us | 11,000 [639, 13,892] us | 13.0 [9.0, 18.0] us | 746 [745, 747] B | 381 [142, 752] us |
| SP insert | strict | A | 3 | 3,227 [2,345, 7,086] rows/s | 496 [443, 526] us | 11,913 [1,154, 17,079] us | 12.0 [11.0, 13.0] us | 860 [860, 860] B | 297 [130, 413] us |
| SP insert | strict | B | 3 | 2,951 [2,505, 3,131] rows/s | 501 [470, 570] us | 12,615 [1,275, 17,108] us | 12.0 [11.0, 13.0] us | 746 [746, 747] B | 327 [307, 386] us |
| SP update | group | A | 3 | 12,753 [4,214, 14,304] rows/s | 263 [247, 268] us | 644 [449, 15,984] us | 9.0 [8.0, 17.0] us | 281 [281, 281] B | 140 [127, 827] us |
| SP update | group | B | 3 | 5,796 [3,996, 14,140] rows/s | 250 [248, 265] us | 11,252 [454, 16,757] us | 15.0 [8.0, 16.0] us | 200 [200, 200] B | 567 [130, 865] us |
| SP update | strict | A | 3 | 2,811 [2,561, 6,995] rows/s | 464 [437, 652] us | 14,111 [1,391, 17,206] us | 13.0 [12.0, 13.0] us | 296 [281, 304] B | 343 [132, 378] us |
| SP update | strict | B | 3 | 3,159 [2,595, 3,751] rows/s | 488 [434, 573] us | 12,062 [1,078, 14,358] us | 14.0 [10.0, 14.0] us | 214 [214, 221] B | 304 [257, 372] us |
| SP update_spilled | group | A | 3 | 12,821 [4,478, 12,974] rows/s | 270 [247, 271] us | 602 [508, 13,840] us | 10.0 [9.0, 17.0] us | 813 [813, 844] B | 143 [130, 763] us |
| SP update_spilled | group | B | 3 | 5,837 [4,012, 11,713] rows/s | 282 [245, 426] us | 4,872 [765, 11,498] us | 16.0 [10.0, 19.0] us | 716 [716, 747] B | 561 [144, 802] us |
| SP update_spilled | strict | A | 3 | 2,990 [2,369, 7,015] rows/s | 524 [417, 644] us | 11,358 [1,242, 16,587] us | 14.0 [11.0, 16.0] us | 829 [813, 837] B | 321 [131, 408] us |
| SP update_spilled | strict | B | 3 | 2,717 [2,382, 6,921] rows/s | 479 [470, 507] us | 13,926 [1,444, 16,586] us | 13.0 [12.0, 15.0] us | 737 [734, 742] B | 353 [132, 405] us |

`B` / `A` a pass, paired:

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| W16 insert | group | 1.106, 1.026, 1.009 (median 1.026) | 0.859, 0.900, 0.885 (median 0.885) | 0.759, 1.000, 1.000 (median 1.000) | 0.809, 0.789, 0.786 (median 0.789) | 0.657, 0.995, 0.925 (median 0.925) |
| W16 insert | strict | 1.122, 1.025, 1.494 (median 1.122) | 0.981, 0.997, 0.793 (median 0.981) | 1.000, 1.136, 0.880 (median 1.000) | 0.785, 0.786, 0.785 (median 0.785) | 0.890, 0.973, 0.664 (median 0.890) |
| W16 update | group | 0.993, 1.182, 0.892 (median 0.993) | 1.113, 0.410, 1.003 (median 1.003) | 1.032, 0.839, 1.100 (median 1.032) | 0.783, 0.795, 0.795 (median 0.795) | 1.009, 0.697, 1.103 (median 1.009) |
| W16 update | strict | 1.316, 0.988, 1.127 (median 1.127) | 0.799, 0.998, 1.035 (median 0.998) | 0.962, 1.000, 1.000 (median 1.000) | 0.793, 0.798, 0.793 (median 0.793) | 0.755, 1.012, 0.884 (median 0.884) |
| W64 insert | group | 1.180, 0.780, 0.818 (median 0.818) | 0.992, 1.024, 0.872 (median 0.992) | 0.964, 1.111, 0.852 (median 0.964) | 0.714, 0.715, 0.716 (median 0.715) | 0.888, 1.211, 0.899 (median 0.899) |
| W64 insert | strict | 0.998, 0.975, 1.000 (median 0.998) | 0.999, 1.011, 0.985 (median 0.999) | 1.091, 1.043, 0.957 (median 1.043) | 0.716, 0.716, 0.715 (median 0.716) | 1.002, 1.027, 1.000 (median 1.002) |
| W64 update | group | 0.919, 1.050, 0.987 (median 0.987) | 1.037, 0.888, 1.002 (median 1.002) | 1.000, 1.036, 0.966 (median 1.000) | 0.605, 0.640, 0.630 (median 0.630) | 1.085, 0.944, 0.980 (median 0.980) |
| W64 update | strict | 0.996, 0.997, 1.250 (median 0.997) | 0.991, 0.990, 0.612 (median 0.990) | 0.923, 0.962, 1.000 (median 0.962) | 0.630, 0.630, 0.630 (median 0.630) | 1.005, 1.006, 0.791 (median 1.005) |
| W256 insert | group | 1.175, 0.885, 0.721 (median 0.885) | 1.049, 0.956, 21.666 (median 1.049) | 1.227, 0.793, 1.188 (median 1.188) | 0.598, 0.598, 0.601 (median 0.598) | 1.284, 0.845, 1.925 (median 1.284) |
| W256 insert | strict | 1.051, 0.937, 2.351 (median 1.051) | 0.976, 1.007, 0.089 (median 0.976) | 0.960, 0.966, 0.792 (median 0.960) | 0.631, 0.599, 0.555 (median 0.599) | 0.949, 1.067, 0.410 (median 0.949) |
| W256 update | group | 0.927, 2.195, 0.457 (median 0.927) | 1.097, 0.868, 20.205 (median 1.097) | 0.833, 0.698, 1.667 (median 0.833) | 0.326, 0.334, 0.313 (median 0.326) | 0.859, 0.448, 4.225 (median 0.859) |
| W256 update | strict | 1.093, 1.533, 1.433 (median 1.433) | 0.983, 0.950, 0.256 (median 0.950) | 1.042, 0.867, 1.100 (median 1.042) | 0.349, 0.348, 0.305 (median 0.348) | 0.912, 0.647, 0.677 (median 0.677) |
| SP insert | group | 2.084, 1.024, 0.574 (median 1.024) | 0.137, 0.997, 15.493 (median 0.997) | 0.900, 1.125, 1.625 (median 1.125) | 0.867, 0.868, 0.866 (median 0.867) | 0.434, 1.008, 2.722 (median 1.008) |
| SP insert | strict | 0.417, 1.068, 0.970 (median 0.970) | 1.105, 1.002, 1.059 (median 1.059) | 1.000, 0.923, 1.083 (median 1.000) | 0.867, 0.868, 0.867 (median 0.867) | 2.519, 0.934, 1.031 (median 1.031) |
| SP update | group | 0.989, 0.948, 0.455 (median 0.948) | 1.011, 1.048, 17.472 (median 1.048) | 1.000, 0.941, 1.667 (median 1.000) | 0.714, 0.714, 0.714 (median 0.714) | 1.026, 1.047, 4.037 (median 1.047) |
| SP update | strict | 0.536, 1.013, 1.124 (median 1.013) | 0.775, 1.018, 0.701 (median 0.775) | 0.833, 1.077, 1.077 (median 1.077) | 0.761, 0.727, 0.724 (median 0.727) | 1.946, 0.985, 0.888 (median 0.985) |
| SP update_spilled | group | 0.914, 0.896, 0.450 (median 0.896) | 1.271, 0.352, 22.634 (median 1.271) | 1.000, 1.118, 1.778 (median 1.118) | 0.881, 0.886, 0.881 (median 0.881) | 1.007, 1.051, 4.323 (median 1.051) |
| SP update_spilled | strict | 0.987, 1.005, 0.909 (median 0.987) | 1.163, 1.000, 1.226 (median 1.163) | 1.091, 0.938, 0.929 (median 0.938) | 0.902, 0.887, 0.890 (median 0.890) | 1.012, 0.992, 1.100 (median 1.012) |

The commit wait's quantiles, the client's quantiles and arm B's tallies for
these cells are in the archive's `report.md`.

## Waits (last run)

ASH at 10 Hz over each unit's measured window, every pass collected and the
last pass quoted (pass 5 of scenario 5, pass 3 of the others): the samples,
their shares by class, the five largest events, and the samples by core at
four cores. The sampler shows CPU as `cpu.on_cpu`, never samples
`idle.client`, and at one core `strict` shows no `commit.wal_flush` sample,
where the sync runs on the statement's own stack
(`docs/spec/sys-views.md` §6.7); the exact commit wait is the table above,
from `sys.wait_stats`. Not collected: `sys.lock_waits`, the sampler's
`late` count and `sys.meta`'s `ash_*` counts - the driver's snapshot is
S0's, which reads `SHOW META`, `sys.wait_stats`, `sys.wait_histogram` and
`sys.ash` and nothing else.

- S5_1 group A (pass 5 of 5): 1323 samples; by class Commit 70 %, CPU 18 %, Application 10 %, System I/O 2 %; commit.wal_flush (Commit) 928, cpu.on_cpu (CPU) 239, app.lock_wait (Application) 133, sysio.wal_write (System I/O) 21, sysio.checkpoint (System I/O) 2
- S5_1 group B (pass 5 of 5): 1320 samples; by class Commit 70 %, CPU 19 %, Application 9 %, System I/O 1 %; commit.wal_flush (Commit) 929, cpu.on_cpu (CPU) 254, app.lock_wait (Application) 125, sysio.wal_write (System I/O) 11, sysio.checkpoint (System I/O) 1
- S5_1 strict A (pass 5 of 5): 1086 samples; by class CPU 62 %, Application 36 %, System I/O 1 %; cpu.on_cpu (CPU) 678, app.lock_wait (Application) 396, sysio.checkpoint (System I/O) 9, sysio.wal_write (System I/O) 3
- S5_1 strict B (pass 5 of 5): 1119 samples; by class CPU 65 %, Application 34 %, System I/O 1 %; cpu.on_cpu (CPU) 722, app.lock_wait (Application) 386, sysio.checkpoint (System I/O) 9, sysio.wal_write (System I/O) 2
- S5_4 group A (pass 5 of 5): 1435 samples; by class Commit 88 %, CPU 6 %, Application 3 %, System I/O 3 %; commit.wal_flush (Commit) 1259, cpu.on_cpu (CPU) 87, app.lock_wait (Application) 49, sysio.wal_write (System I/O) 35, sysio.checkpoint (System I/O) 5
  - by core: core 0: 427 (commit.wal_flush 349, cpu.on_cpu 39, sysio.wal_write 23); core 1: 347 (commit.wal_flush 310, app.lock_wait 17, cpu.on_cpu 14); core 2: 309 (commit.wal_flush 281, cpu.on_cpu 15, app.lock_wait 10); core 3: 352 (commit.wal_flush 319, cpu.on_cpu 19, app.lock_wait 10)
- S5_4 group B (pass 5 of 5): 1389 samples; by class Commit 86 %, CPU 6 %, Application 6 %, System I/O 2 %; commit.wal_flush (Commit) 1193, cpu.on_cpu (CPU) 88, app.lock_wait (Application) 87, sysio.wal_write (System I/O) 18, sysio.checkpoint (System I/O) 3
  - by core: core 0: 357 (commit.wal_flush 288, cpu.on_cpu 44, app.lock_wait 22); core 1: 332 (commit.wal_flush 279, app.lock_wait 24, cpu.on_cpu 19); core 2: 356 (commit.wal_flush 322, app.lock_wait 19, cpu.on_cpu 11); core 3: 344 (commit.wal_flush 304, app.lock_wait 22, cpu.on_cpu 14)
- S5_4 strict A (pass 5 of 5): 1475 samples; by class Commit 60 %, Application 33 %, CPU 5 %, System I/O 2 %; commit.wal_flush (Commit) 748, app.lock_wait (Application) 494, commit.ceiling_wait (Commit) 131, cpu.on_cpu (CPU) 76, sysio.wal_write (System I/O) 20
  - by core: core 0: 363 (commit.wal_flush 191, app.lock_wait 107, commit.ceiling_wait 37); core 1: 360 (commit.wal_flush 172, app.lock_wait 125, commit.ceiling_wait 42); core 2: 389 (commit.wal_flush 199, app.lock_wait 133, commit.ceiling_wait 24); core 3: 363 (commit.wal_flush 186, app.lock_wait 129, commit.ceiling_wait 28)
- S5_4 strict B (pass 5 of 5): 1463 samples; by class Commit 59 %, Application 33 %, CPU 6 %, System I/O 2 %; commit.wal_flush (Commit) 752, app.lock_wait (Application) 487, commit.ceiling_wait (Commit) 115, cpu.on_cpu (CPU) 85, sysio.wal_write (System I/O) 21
  - by core: core 0: 372 (commit.wal_flush 180, app.lock_wait 114, commit.ceiling_wait 40); core 1: 352 (commit.wal_flush 202, app.lock_wait 114, cpu.on_cpu 18); core 2: 373 (commit.wal_flush 170, app.lock_wait 126, commit.ceiling_wait 43); core 3: 366 (commit.wal_flush 200, app.lock_wait 133, commit.ceiling_wait 17)
- W16 insert group A (pass 3 of 3): 164 samples; by class Commit 95 %, CPU 5 %; commit.wal_flush (Commit) 155, cpu.on_cpu (CPU) 9
- W16 insert group B (pass 3 of 3): 165 samples; by class Commit 88 %, CPU 12 %; commit.wal_flush (Commit) 145, cpu.on_cpu (CPU) 20
- W16 insert strict A (pass 3 of 3): 244 samples; by class CPU 100 %; cpu.on_cpu (CPU) 244
- W16 insert strict B (pass 3 of 3): 165 samples; by class CPU 100 %; cpu.on_cpu (CPU) 165
- W16 update group A (pass 3 of 3): 153 samples; by class Commit 97 %, CPU 3 %, System I/O 1 %; commit.wal_flush (Commit) 148, cpu.on_cpu (CPU) 4, sysio.wal_write (System I/O) 1
- W16 update group B (pass 3 of 3): 178 samples; by class Commit 99 %, CPU 1 %; commit.wal_flush (Commit) 176, cpu.on_cpu (CPU) 2
- W16 update strict A (pass 3 of 3): 219 samples; by class CPU 100 %; cpu.on_cpu (CPU) 219
- W16 update strict B (pass 3 of 3): 197 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 196, sysio.checkpoint (System I/O) 1
- W64 insert group A (pass 3 of 3): 120 samples; by class Commit 94 %, CPU 6 %; commit.wal_flush (Commit) 113, cpu.on_cpu (CPU) 7
- W64 insert group B (pass 3 of 3): 140 samples; by class Commit 71 %, CPU 29 %; commit.wal_flush (Commit) 99, cpu.on_cpu (CPU) 41
- W64 insert strict A (pass 3 of 3): 166 samples; by class CPU 100 %; cpu.on_cpu (CPU) 166
- W64 insert strict B (pass 3 of 3): 167 samples; by class CPU 100 %; cpu.on_cpu (CPU) 167
- W64 update group A (pass 3 of 3): 126 samples; by class Commit 98 %, System I/O 1 %, CPU 1 %; commit.wal_flush (Commit) 124, sysio.wal_write (System I/O) 1, cpu.on_cpu (CPU) 1
- W64 update group B (pass 3 of 3): 115 samples; by class Commit 95 %, CPU 4 %, System I/O 1 %; commit.wal_flush (Commit) 109, cpu.on_cpu (CPU) 5, sysio.wal_write (System I/O) 1
- W64 update strict A (pass 3 of 3): 176 samples; by class CPU 100 %; cpu.on_cpu (CPU) 176
- W64 update strict B (pass 3 of 3): 141 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 140, sysio.checkpoint (System I/O) 1
- W256 insert group A (pass 3 of 3): 56 samples; by class CPU 52 %, Commit 48 %; cpu.on_cpu (CPU) 29, commit.wal_flush (Commit) 27
- W256 insert group B (pass 3 of 3): 73 samples; by class Commit 67 %, CPU 33 %; commit.wal_flush (Commit) 49, cpu.on_cpu (CPU) 24
- W256 insert strict A (pass 3 of 3): 172 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 170, sysio.checkpoint (System I/O) 2
- W256 insert strict B (pass 3 of 3): 66 samples; by class CPU 100 %; cpu.on_cpu (CPU) 66
- W256 update group A (pass 3 of 3): 57 samples; by class CPU 54 %, Commit 46 %; cpu.on_cpu (CPU) 31, commit.wal_flush (Commit) 26
- W256 update group B (pass 3 of 3): 125 samples; by class Commit 97 %, CPU 2 %, System I/O 1 %; commit.wal_flush (Commit) 121, cpu.on_cpu (CPU) 3, sysio.wal_write (System I/O) 1
- W256 update strict A (pass 3 of 3): 107 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 106, sysio.checkpoint (System I/O) 1
- W256 update strict B (pass 3 of 3): 77 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 76, sysio.checkpoint (System I/O) 1
- SP insert group A (pass 3 of 3): 26 samples; by class Commit 62 %, CPU 38 %; commit.wal_flush (Commit) 16, cpu.on_cpu (CPU) 10
- SP insert group B (pass 3 of 3): 48 samples; by class Commit 60 %, CPU 40 %; commit.wal_flush (Commit) 29, cpu.on_cpu (CPU) 19
- SP insert strict A (pass 3 of 3): 83 samples; by class CPU 100 %; cpu.on_cpu (CPU) 83
- SP insert strict B (pass 3 of 3): 80 samples; by class CPU 100 %; cpu.on_cpu (CPU) 80
- SP update group A (pass 3 of 3): 30 samples; by class CPU 60 %, Commit 40 %; cpu.on_cpu (CPU) 18, commit.wal_flush (Commit) 12
- SP update group B (pass 3 of 3): 58 samples; by class Commit 98 %, CPU 2 %; commit.wal_flush (Commit) 57, cpu.on_cpu (CPU) 1
- SP update strict A (pass 3 of 3): 97 samples; by class CPU 100 %; cpu.on_cpu (CPU) 97
- SP update strict B (pass 3 of 3): 87 samples; by class CPU 100 %; cpu.on_cpu (CPU) 87
- SP update_spilled group A (pass 3 of 3): 26 samples; by class Commit 54 %, CPU 46 %; commit.wal_flush (Commit) 14, cpu.on_cpu (CPU) 12
- SP update_spilled group B (pass 3 of 3): 61 samples; by class Commit 92 %, CPU 8 %; commit.wal_flush (Commit) 56, cpu.on_cpu (CPU) 5
- SP update_spilled strict A (pass 3 of 3): 89 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 88, sysio.checkpoint (System I/O) 1
- SP update_spilled strict B (pass 3 of 3): 83 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 82, sysio.checkpoint (System I/O) 1

## Reading

- **The whole log a commit is 24 to 29 % smaller in scenario 5, every
  pass** (ratios 0.715 to 0.763; medians 0.723 and 0.728 at one core, 0.734
  and 0.739 at four, 26 to 28 %): 7,787 to 8,093 B a commit becomes 5,598 to 5,944 B.
  S0's spike read 2,094 B a commit off the log at one core `group`; the two
  builds read 2,167 B. The share is larger than S0's 19 to 20 % because the
  base now holds FY's packed splits, so the same bytes come off a smaller
  log.
- **The part measured**: 38.9 row records and undo appends a commit, 5,245 B
  as logged by the base and 3,140 B packed (80.8 to 81.6 B a record), 40 %
  less. Every one of the 32.8 million packed in the five passes came out
  shorter; none was logged as its row kind.
- **The commit wait is lower at the median in all four scenario 5 cells and
  is not resolved in two of them.** `B` / `A` of `commit.wal_flush`'s mean:
  one core `strict` 0.936 to 0.992 and four cores `group` 0.681 to 0.960,
  every pass below 1; one core `group` 0.667 to 1.001 and four cores
  `strict` 0.790 to 1.322, a pass on each side. The quantiles fall in the
  same log2 bucket in both arms in every cell. The log rolls a segment less
  a pass (3 to 6 where the base rolled 4 to 7), and at four cores `strict`
  the roll-blocked waits are 7 to 12 a pass against 11 to 16. GA-R2: the
  saving shows in the whole log; in the commit wait it shows as a median and
  is inside the spread in two cells of four.
- **GA-R7, throughput and p99: no cell regressed at its median; one pass
  is outside its cell's spread.** Scenario 5's throughput ratio has medians
  1.097, 1.021, 1.191 and 1.084; 18 of the 20 paired passes are at or above
  1, and the two below are 0.998 (one core `strict`) and 0.811 (four cores
  `strict`, pass 5). In that pass arm `A` ran first, under the run's highest
  1-min load (3.31), at 1,992 commits/s, inside its other passes' 1,778 to
  2,212; arm `B` then ran under 3.01 at 1,616 commits/s - below every arm-`A`
  pass and outside the cell's other four ratios (1.015 to 1.186). Its server
  CPU a commit was 1.031 of its pair's and its `commit.wal_flush` mean 1.322
  (2,556 us against 1,934 us): the pass lost its time in the commit's sync,
  not in the pack's CPU, and its cause is not identified. **The cell run
  again did not show it**: six more paired passes gave 0.946, 1.045, 1.251,
  1.369, 1.575 and 1.075 (median 1.163), on a host another benchmark was
  loading, where both arms ran at a quarter to a half of the first run's
  rate. Over the cell's 11 paired passes 9 are at or above 1, the median is
  1.084, and the two below are 0.811 and 0.946. The reading this file
  takes: the cell is not regressed, one pass of 11 lost a fifth of its
  throughput in the commit's sync for a cause not found, and the second run
  is weaker evidence than a quiet host's would be.
  The client's p99 ratio has medians 0.954, 0.985, 0.972 and 0.973.
- **The pack's cost is visible in the server's CPU at one core and not at
  four**: CPU a commit is 0.9 to 1.9 % higher at one core `strict` in every
  pass (median 1.012, 229.9 us to 233.8 us) and 1.008 at the median at one
  core `group` (four passes of five above 1); at four cores the medians are
  1.000 and 1.004. S0 timed the pack at 28 to 208 ns a record; 38.9 records
  a commit is 1 to 8 us of 230.
- **The waits do not move between the arms** (ASH, the last pass): at
  `group` the commit's flush is 70 % of the samples at one core and 86 to
  88 % at four in both arms; at four cores `strict` the flush is 51 %, the
  lock wait 33 % and `commit.ceiling_wait` 8 to 9 %, spread evenly over the
  four cores; at one core `strict` the samples are CPU (62 to 65 %) and the
  lock wait (34 to 36 %), the sync being on the statement's own stack. GA
  takes bytes out of what a commit flushes and leaves where a commit waits
  as it was.
- **A declared width no longer sets an update's log** (the three passes
  pooled; the table above gives medians). An update of one
  counter logs 247, 249 and 254 B a row at `varchar(16)`, `varchar(64)` and
  `varchar(256)` (`group`; the base 312, 398 and 782 B): the padded cell is
  carried in the image and packs to nothing. An insert logs 274, 303 and
  440 B (the base 346, 423 and 735 B); what still grows with the width there
  is the split, 71, 98 and 238 B a row (FY's record, not GA's; a wider row
  fills its leaf sooner).
- **`W256` and `SP` have two modes in both arms** and their throughput
  and p99 ratios are not evidence either way: a phase of the spill cell at
  `group` ran at 4,214 or at 14,304 rows/s in arm `A` and at 3,996 or
  14,140 in arm `B`, the client's p99 at 0.4 to 0.8 ms or at 11 to 17 ms.
  The slow mode's p99 is the 16 ms log2 bucket of `commit.wal_flush` (the
  one-core commit's sync placement, `wal.md` §6, KG-039). Of the 54 counted
  phases an arm ran, 10 (`A`) and 8 (`B`) ran in the fast mode (a p99 under
  2 ms) - at `group` 7 and 3, at `strict` 3 and 5 - too few to say the mode
  follows the arm or does not. `W16` and `W64` ran in the slow mode in every
  run, so the modes do not explain their ratios: of their eight units five
  have passes on each side of 1 (`W64 insert group` 0.780 to 1.180, median
  0.818), `W16 insert` is above 1 in every pass at both durabilities and
  `W64 insert strict` at or below it (0.975 to 1.000); three passes do not
  separate these from the spread, and they are not the mix GA-R7 judges. The log a row moves by up to 15 % across a
  unit's passes (the page images a window holds: `W256 update strict` `B`
  246 to 282 B), against an arm-to-arm difference of 10 to 67 %.
- **What the log still carries a commit in scenario 5 after GA**: the row's
  records 53 to 56 % (3,140 to 3,182 B), splits 20 to 22 %, page images 15
  to 19 %, everything else 8 %. Of the row's records, S0 read the envelopes
  (32 + 20 bytes a row record, 32 + 20 + 28 an undo append) as the largest
  part and the before-image's record as larger than the redo it mirrors:
  the parts GA left - an update's carried cells (V2), the before-image as
  changed cells (V3), the undo append not logged (V4), the spill's pair as
  one record (V5) - are `docs/inflight/known-gaps.md` KG-504.
