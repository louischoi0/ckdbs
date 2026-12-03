# FY close - a split's pages packed: the interleaved A/B of FY's whole change

Measured 2026-12-02 05:03:35-05:24:57 UTC on `wf-fy`: the base `ff84c287d`
(`v3.5.3-286-gff84c287d`, the commit FY opened from) against the close
`933b34aa0` (`v3.5.3-289-g933b34aa0`, FY-S2), work order
`instructions/v3.6.0/workorder-fy-packed-split.md` §5 (FY-S3, FY-R7, FY-R9,
FY-R10). Driver `tools/fy_s0.py --bin-off` (the `off` arm is the base build,
the `pack` arm the close's, no environment switch on either, so every
`strict` run is as clean as a `group` one, unlike S0's), tables
`tools/fy_s3_report.py`; runs and the full report in
`archive/fy-close-v3.5.3-289-g933b34aa0/`.

**The binaries.** `build-release` of each commit, `kds_server` only: the
base from a `git archive ff84c287d` source copy under
`$HOME/bench-runs/fy/src-base` (sha256 `107f9f4a97f9dd50...`), the close
from the worktree's `build-release` (`7f0f430749ef5e37...`). Each server
pinned to CPUs 0-7 by a `taskset` wrapper (the host is P/E hybrid); the
client (`eqbench`, the same copy as S0's) not pinned. Data and WAL under
`$HOME/bench-runs/fy/s3/` (xfs, a block device); port 27611.

**The lock.** One `mlock measure` held all three passes; requested and taken
at the same second (1796187815), so the run did not wait. The 43 s build ran
under `mlock build` before it. The run itself took 21 min 22 s, and S3
spent about 23 min in all, within the stage's 25 min budget (the run's instruction: 25 min a stage, 80 min a milestone, builds included). Host load after the
run: 5.21 (1 min), 3.49 (5 min) on 24 CPUs, with other sessions active, so
the cells are not on a quiet host.

**What was cut, against `bench/README.md` and the order.** Three passes, each
interleaving the two arms in every cell (`off` then `pack`), not more: the
milestone's 80 min budget had about 25 min left. No PostgreSQL arm (FY sets
no figure beside it, §6). The index build (IB) is one 100,000-row
`CREATE INDEX` of about 0.1 s: its time measures the build's own noise more
than the pack, and the load cells carry FY-R7's throughput. Scenario 5 is
S0's 20 s mix (`terminals=8`, `alone=50`, `warmup=5`, `seed=5`). The waits
are ASH at 10 Hz over each cell's measured window; every pass collected
them, and the tables below quote the last pass.

## FY-R9's three figures, then FY-R7's

Median over the 3 passes [min, max]. Throughput is rows (scenario 5:
commits) in the cell's fixed time; for IB it is the build's seconds (lower
is better). The commit wait is `commit.wal_flush`'s total over its count (a wait, not
a commit; the index build's is one wait); its quantiles and the
roll-blocked tallies are the second table.

| cell | dur | arm | throughput | client p99 ms | log a row | commit.wal_flush mean us | split a record |
|---|---|---|---|---|---|---|---|
| IB | group | off | 0.109 [0.065, 0.110] | - | 121 [121, 121] | 39,798 [629, 45,719] | 24,671 [24,671, 24,671] |
| IB | group | pack | 0.081 [0.065, 0.183] | - | 81 [81, 81] | 17,561 [589, 119,425] | 9,453 [9,453, 9,453] |
| AI | group | off | 62,921 [49,197, 71,523] | 13.96 [13.86, 14.17] | 533 [532, 534] | 868 [769, 1,034] | 24,661 [24,659, 24,667] |
| AI | group | pack | 65,929 [35,775, 71,301] | 14.01 [13.95, 16.46] | 409 [405, 409] | 836 [739, 1,576] | 4,417 [3,906, 4,552] |
| AI | strict | off | 28,034 [13,588, 38,282] | 16.58 [16.08, 50.03] | 530 [526, 538] | 523 [381, 1,122] | 24,675 [24,665, 24,714] |
| AI | strict | pack | 36,824 [5,220, 37,396] | 16.04 [14.56, 290.85] | 359 [355, 359] | 396 [390, 2,858] | 4,188 [3,462, 4,199] |
| RI | group | off | 71,850 [24,515, 76,723] | 13.96 [13.83, 16.97] | 467 [463, 468] | 744 [710, 2,331] | 24,653 [24,652, 24,678] |
| RI | group | pack | 63,453 [37,873, 91,107] | 14.22 [11.37, 14.33] | 320 [299, 321] | 819 [590, 1,489] | 7,157 [6,215, 7,712] |
| RI | strict | off | 40,310 [37,025, 46,054] | 13.21 [12.74, 16.48] | 464 [454, 470] | 352 [315, 393] | 24,663 [24,662, 24,666] |
| RI | strict | pack | 42,070 [37,771, 46,096] | 13.07 [12.99, 16.08] | 311 [311, 313] | 342 [314, 385] | 6,332 [6,229, 6,493] |
| WR | group | off | 67,171 [42,742, 87,225] | 13.87 [11.33, 15.90] | 1,382 [1,380, 1,382] | 762 [548, 1,207] | 24,663 [24,660, 24,670] |
| WR | group | pack | 83,442 [25,806, 110,293] | 11.42 [11.16, 21.82] | 913 [901, 914] | 541 [416, 2,224] | 10,193 [9,790, 10,218] |
| WR | strict | off | 44,913 [24,066, 57,535] | 12.80 [12.22, 13.91] | 1,621 [1,620, 1,656] | 322 [249, 610] | 24,665 [24,661, 24,678] |
| WR | strict | pack | 45,515 [43,781, 75,253] | 12.65 [11.16, 13.01] | 977 [965, 980] | 317 [188, 330] | 10,110 [10,019, 10,158] |
| S5_1 | group | off | 28,239 [9,027, 36,954] | - | 10,821 [10,620, 11,811] | 3,976 [2,415, 14,088] | 23,110 [23,086, 23,123] |
| S5_1 | group | pack | 29,596 [23,984, 38,109] | - | 7,941 [7,749, 8,092] | 3,501 [2,311, 4,823] | 6,891 [6,881, 6,989] |
| S5_1 | strict | off | 30,151 [11,820, 31,026] | - | 10,732 [10,675, 11,387] | 432 [413, 1,516] | 23,115 [23,094, 23,175] |
| S5_1 | strict | pack | 29,002 [13,192, 32,565] | - | 7,891 [7,808, 8,324] | 458 [378, 1,339] | 6,888 [6,720, 6,905] |
| S5_4 | group | off | 45,774 [27,008, 55,370] | - | 10,975 [10,872, 11,219] | 2,768 [2,131, 5,247] | 23,270 [23,260, 23,282] |
| S5_4 | group | pack | 48,481 [31,401, 51,091] | - | 8,115 [8,097, 8,331] | 2,554 [2,400, 4,246] | 7,028 [6,912, 7,050] |
| S5_4 | strict | off | 13,956 [9,535, 39,785] | - | 11,386 [10,864, 11,408] | 5,736 [1,993, 8,420] | 23,268 [23,248, 23,323] |
| S5_4 | strict | pack | 18,500 [13,205, 37,336] | - | 8,494 [8,096, 8,538] | 4,878 [2,147, 6,057] | 6,954 [6,802, 6,974] |

FY-R9's commit wait beyond its mean: `commit.wal_flush`'s p50, p95 and p99
over the three passes' summed histogram (us, the log2 bucket's upper
bound), and the roll-blocked waits a pass (count, total us; a roll's
blocked appender, `one_contention_wal_roll_blocked_*`):

| cell | dur | arm | p50 | p95 | p99 | roll-blocked a pass |
|---|---|---|---|---|---|---|
| IB | group | off | 65536 | 65536 | 65536 | 0 (0), 0 (0), 0 (0) |
| IB | group | pack | 32768 | 131072 | 131072 | 0 (0), 0 (0), 0 (0) |
| AI | group | off | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| AI | group | pack | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| AI | strict | off | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| AI | strict | pack | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | group | off | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | group | pack | 256 | 4096 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | strict | off | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| RI | strict | pack | 128 | 512 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | group | off | 256 | 2048 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | group | pack | 256 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | strict | off | 128 | 512 | 16384 | 0 (0), 0 (0), 0 (0) |
| WR | strict | pack | 128 | 512 | 4096 | 0 (0), 0 (0), 0 (0) |
| S5_1 | group | off | 256 | 16384 | 65536 | 0 (0), 0 (0), 0 (0) |
| S5_1 | group | pack | 256 | 16384 | 32768 | 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | off | 256 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | pack | 128 | 1024 | 16384 | 0 (0), 0 (0), 0 (0) |
| S5_4 | group | off | 256 | 16384 | 32768 | 23 (90,159), 19 (52,104), 11 (301,214) |
| S5_4 | group | pack | 256 | 16384 | 32768 | 18 (50,432), 17 (49,775), 11 (1,671,189) |
| S5_4 | strict | off | 256 | 16384 | 65536 | 17 (14,148), 4 (22,915), 2 (31,759) |
| S5_4 | strict | pack | 256 | 16384 | 32768 | 10 (106,287), 7 (44,654), 4 (2,432) |

The quantiles match between the arms to one log2 bucket in every cell.
Roll-blocked waits occur only at four cores; their counts are equal or
fewer in `pack` in every pass. Their time is not, and is dominated by
single long waits: `group`'s third pass, 1.67 s over 11 waits in `pack`
against 0.30 s over 11 in `off`.

`pack` / `off` a pass - each pass ran the two arms of a cell back to back,
so the range of a cell's three ratios is its run-to-run spread:

| cell | dur | throughput | client p99 | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|
| IB | group | 1.006, 1.662, 0.740 (median 1.006) | - | 0.669, 0.669, 0.669 (median 0.669) | 0.936, 2.612, 0.441 (median 0.936) |
| AI | group | 0.922, 1.133, 0.727 (median 0.922) | 1.011, 0.999, 1.162 (median 1.011) | 0.767, 0.766, 0.761 (median 0.766) | 1.087, 0.852, 1.525 (median 1.087) |
| AI | strict | 1.314, 0.977, 0.384 (median 0.977) | 0.878, 0.997, 5.813 (median 0.997) | 0.677, 0.668, 0.676 (median 0.676) | 0.757, 1.022, 2.547 (median 1.022) |
| RI | group | 0.883, 1.187, 1.545 (median 1.187) | 1.026, 0.822, 0.838 (median 0.838) | 0.686, 0.691, 0.640 (median 0.686) | 1.101, 0.830, 0.639 (median 0.830) |
| RI | strict | 1.044, 1.001, 1.020 (median 1.020) | 0.983, 1.026, 0.975 (median 0.983) | 0.665, 0.684, 0.669 (median 0.669) | 0.972, 0.999, 0.980 (median 0.980) |
| WR | group | 1.242, 1.264, 0.604 (median 1.242) | 0.824, 0.984, 1.373 (median 0.984) | 0.662, 0.661, 0.652 (median 0.661) | 0.710, 0.759, 1.843 (median 0.759) |
| WR | strict | 1.013, 1.308, 1.819 (median 1.308) | 0.988, 0.913, 0.935 (median 0.935) | 0.603, 0.592, 0.596 (median 0.596) | 0.986, 0.753, 0.541 (median 0.753) |
| S5_1 | group | 1.048, 2.657, 1.031 (median 1.048) | - | 0.734, 0.685, 0.730 (median 0.730) | 0.881, 0.342, 0.957 (median 0.881) |
| S5_1 | strict | 1.050, 2.454, 0.438 (median 1.050) | - | 0.731, 0.693, 0.776 (median 0.731) | 0.917, 0.302, 3.102 (median 0.917) |
| S5_4 | group | 0.923, 1.059, 1.163 (median 1.059) | - | 0.746, 0.738, 0.743 (median 0.743) | 1.126, 0.923, 0.809 (median 0.923) |
| S5_4 | strict | 0.938, 1.326, 1.385 (median 1.326) | - | 0.745, 0.745, 0.750 (median 0.745) | 1.078, 0.850, 0.719 (median 0.850) |

## Waits (ASH, the last pass)

From the archive's `report.md`; samples at 10 Hz over each cell's window.

- The load cells at `group` wait in `commit.wal_flush` both arms (AI 505
  `off` / 534 `pack` of 587 / 561 samples; RI 578 / 570; WR 491 / 567); at
  `strict` ASH records them on CPU, both arms. The `strict` sync at one core
  is a `commit.wal_flush` wait (`src/wal/manager.cpp:509`, EG-S1), and the
  wait statistics count it (the table's mean), but it runs inside one
  reactor turn and the sampler samples at turn boundaries
  (`include/kds/sched/ash_sampler.hpp:15`), which is read here as why ASH
  shows none of it (not traced further).
- Scenario 5 at one core: `commit.wal_flush` 851 / 759, CPU 310 / 348,
  `app.lock_wait` 143 / 174 (`group`); at four cores `group`,
  `commit.wal_flush` 1,358 / 1,302 of 1,480 / 1,431; at four cores
  `strict`, `commit.wal_flush` 745 / 762, `app.lock_wait` 581 / 565,
  `commit.ceiling_wait` 239 / 167.
- The two arms differ in which classes appear only by single
  `sysio.checkpoint` samples (AI `strict`: one in `off`; RI `strict`: one
  in `pack`). `sysio.wal_write` is 0 to 40 samples a cell in either arm
  (S5_1 `strict`: 0 `off`, 6 `pack`).

## Reading

- **The whole log a row (FY-R9's first figure) is 22 % to 41 % smaller in
  every cell, every pass** (ratios 0.592 to 0.776), a cell's three ratios
  within 0.06 of one another but scenario 5 at one core `strict`'s (0.693
  to 0.776). The medians: the ascending insert 0.676 at `strict` and 0.766
  at `group`, the random
  insert 0.669 to 0.686, the wide rows 0.596 to 0.661, the index build
  0.669, scenario 5 0.730 to 0.745. This matches S0's spike (-23 % to -42 %)
  with two release builds in place of one switched binary.
- **The split's own bytes a record** fall from about 24,660 (23,100 to
  23,270 in scenario 5) to medians of 4,188-10,193 (a pass's, 3,462 to
  10,218) - about 59 % to 83 % less.
- **The commit wait (FY-R9's second figure) is not resolved by this A/B**:
  the median ratios are 0.753 to 1.087; in eight cells a cell's three ratios
  fall on both sides of 1, in the other three all are below it (RI `strict`
  0.972-0.999, WR `strict` 0.541-0.986, S5_1 `group` 0.342-0.957), and in
  no cell are all three above it. FY-R10:
  a saving that shows in the whole log and not in the commit wait is
  reported as that. The cells' commit wait at `group` is the WAL writer's
  sync cadence and the device, and the bytes FY takes out are not what it
  waits on here.
- **FY-R7, throughput and p99: no regression outside the run-to-run
  spread.** The lowest median throughput ratio is AI `group`'s 0.922, whose
  passes run 0.727 to 1.133; every other load and scenario 5 median is 0.977
  or above, and the index build's time ratio (above 1 is slower) has median
  1.006 over passes 0.740 to 1.662. The
  client p99's medians are 0.838 to 1.011; AI `strict`'s 5.813 in the third
  pass comes from a run whose throughput fell to 0.384 in the same pass, a
  host event (the `off` arm's p99 in that cell reached 50 ms too).
  **The spread is wide**: throughput ratios run from 0.38 to 2.66 on a host
  at load 5, and a cell's three span 0.04 in RI `strict` (1.001 to 1.044)
  and 0.24 to 2.02 in every other cell, so outside RI `strict` a throughput
  regression of a quarter or more could sit inside the spread and not be
  seen. S0 measured the pack's time per page directly
  (`results-fy-s0-v3.5.3-286-gff84c287d.md`), which is the bound this A/B
  cannot give.
