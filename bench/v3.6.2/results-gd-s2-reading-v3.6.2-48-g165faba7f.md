# GD-S2: the reading - GD-S1's cuts move a statement's server CPU by nothing this host can resolve (B - A inside both same-binary controls in 20 cells of 20); the allocator is at least 1.7 % of a point `SELECT`'s server CPU and its 4 frames 0.1 %; GD-Q3's bar is met as marked and C2 goes to GD-S3

[measured] Measured 2026-12-03, on `wf-gd` for
`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md` GD-S2. **A** is
an export of the opening commit `b838f688d` (`v3.6.2-23-gb838f688d`),
**B** is GD-S1's head `165faba7f` (`v3.6.2-48-g165faba7f`). The previous
number for the allocator's share is GD-S0's
(`results-gd-s0-census-v3.6.2-23-gb838f688d.md` §6, same host, same tool);
M1 has no previous number on this host, and its figures on the host the
order quotes (6.6 to 7.0 us a point statement,
`bench/v3.5.3/results-fx-close-v3.5.3-250-g16e1e5f31.md` §1) are another
host's and are not set beside these.

## Stamp

- **Host, toolchain, host patch**: as GD-S0's stamp - Android under PRoot,
  aarch64, 4 CPUs of one speed (1,959,000 kHz each), Bionic, libc++, clang
  21.1.8, `Release` with `-gline-tables-only`, no `perf`. The host hunks
  every build on this host carries (`archive/gd/s2/host-hunks.patch`: the
  port patch's four files and `wal_archive.cpp`'s) are in both arms and in
  no commit.
- **Binaries**, copies under `~/bench-runs/gd/s2/`, run from there:
  A `kds_server.A.b838f688d` sha256 `005a49047f850a03...`, built for this
  stage from `git archive b838f688d` with the host hunks, the options of
  the worktree's `build-release`; Acopy a byte copy of it at another path
  (same sha256); B `kds_server.B.165faba7f` sha256 `69cd1d686656dd14...`,
  the worktree's `build-release/kds_server`, byte-equal to GD-S1's copy.
- **What lies between A and B**: the merge of `origin/dev` at `d13862686`
  (`70b53a39c`), which brings one engine change -
  `include/kds/wal/commit_span_log.hpp`, GE-S6's move of `high_lsn_`
  beside `head_`, on the commit path the four write shapes take - and
  GD-S1's four commits. (`CMakeLists.txt` differs too, by GD-S0's own
  census target, which no `kds_server` links.) **B - A is not GD's cuts
  alone**; the order names A as the opening commit's export and that is
  what was built.
- **Driver**: `tools/gd_s2_m1.py run`, written this stage. The shapes, the
  preload, the statements and the CPU reading (`/proc/<pid>/task/*/schedstat`,
  every thread) are `tools/dk_close.py`'s, imported. Four arms a round - A,
  A2 (A's file again), Acopy, B; 10 rounds; `point` 1,000 statements a block, the four write shapes
  200; 1,000 and 10,000 rows; `cores` 1 and 4, one connection;
  `durability = relaxed`, `buffer_pool_frames = 65536`. At one core the
  reactor is on CPU 3 and the driver on CPUs 0 to 2; at four the reactors
  take CPUs 3, 2, 1, 0 and share three of them with the driver.
- **Where the run departs from `dk_close.py`'s M1** (§C for the host's
  reasons): (1) **one server is alive at a time** - an arm's turn in a
  round is a fresh server, an untimed warm-up of 300 point statements,
  every cell, then the server stopped - where `dk_close.py` keeps its
  three servers up together; so (2) **an arm's block for a cell is a
  whole turn, tens of seconds, from the next arm's**, not interleaved a
  cell at a time; (3) Acopy is an arm of the same run, not a second run;
  (4) a `cores = 4` leg, which `dk_close.py`'s M1 has not; (5) the
  reactors' CPUs are the same for every arm and are not rotated.
- **The arm order was not balanced in this run.** It was rotated a round
  and reversed on odd rounds, as `dk_close.py` does with three arms; with
  four that keeps each arm on places of one parity. Over the 10 rounds A
  ran first 6 times and third 4, Acopy first 4 and third 6, A2 and B only second or fourth, 5 times each. Each turn is a server alone on the
  host, so what a place costs is expected small, and it was not measured.
  The driver as committed rotates without reversing; **these figures are
  of the order above**.
- **The host's lock**: the M1 run and the share's two commands ran under
  `mlock measure`; each **waited 0 s** for the lock. The driver's smoke
  runs and A's build ran under `mlock build`. `/proc/loadavg` reads
  `0.12 0.07 0.02` at every read on this host, before and after; it is
  not a reading of the load.
- **Waits (last run)**: collected, §D - after the tenth round every cell
  once more on a server of B's binary with `ash_interval_ms = 100`.
- **Time**: the M1 run 920 s, the share's CPU reading and replay 321 s:
  **20.7 minutes of cells**, inside the stage's 25. Apart from that, and
  **over 25 with it**: four smoke runs of the driver and its diagnosis
  (209 s, 837 s, about 25 s, 175 s; none of their figures is used), and
  A's `Release` build from nothing, 689 s; none of the smoke runs is
  archived. GD's stages have now read 81.6 minutes of cells between them
  (42.3, 18.6, 20.7); the 80 minutes of `CLAUDE.md`'s rule are the
  close's own.
- **Cut from the design, to fit**: GD-Q2's four further shapes (a named
  point `SELECT`, the three-relation point join, the 201-row range, an
  `UPDATE` under `group`) are not in M1 - the order's GD-S2 names M1, and
  M1 is `dk_close.py`'s five; 10 rounds, not `dk_close.py`'s 12; the
  share's CPU reading 5,000 statements a round, not GD-S0's 20,000. **The
  census at GD-S1's head was not taken again**: it was taken at
  `165faba7f`, the commit measured here
  (`results-gd-s1-cuts-v3.6.2-48-g165faba7f.md`), and is cited.

## What it says

- **M1 resolves nothing of the cuts on this host.** B - A, round by
  round, has its median inside the range of A2 - A and Acopy - A in all 20
  cells, at one core and at four (§A). The medians of B - A run from
  -8.9 % to +29.7 % of A at one core and from -9.3 % to +3.3 % at four;
  **the same-binary controls run as wide**: A2 - A's medians from -39.6 us
  to +195.6 us on statements of 341 to 895 us at one core. The rig's floor
  here is tens of percent in its ranges, where the host the order quotes
  had 0.02 to 0.32 us on 6.6 to 7.0 us. **How large a move the test could
  have caught**: B - A's median had to pass the controls' largest single
  round, +12 % of A (the 1,000-row `point`) to +91 % (the 1,000-row
  `named`) at one core, +37 % to +411 % at four; downward, -10 % to -74 %
  and -47 % to -335 %. H5's own test, read on this run for the cuts
  alone, is "refuted" in every cell - and would be for any change of a
  size a frame can make.
- **GD-R8 is neither broken nor shown**: no cell at `cores = 1` reads
  above A beyond the floor, and no cell could have shown a difference of
  the size the cuts can make. Two frames less is 0.42 us of allocator time
  by the replay (1,276 ns for 6 frames at GD-S0, 856 ns for 4 now),
  **0.05 % of a 895 us statement**.
- **The allocator's share at GD-S1's head, a floor** (§B): the 63
  allocations of a point `SELECT` replay in 12.0 us against 709.9 us of
  server CPU a statement, **1.7 %**; its 4 frames in 0.86 us, **0.1 %**.
  GD-S0 read 3.6 % and 0.4 % with the same tool: **the replay fell
  by the two frames removed (12.5 us to 12.0 us), the denominator doubled
  (348 us to 710 us; 2.7 and 2.8 times for the two write shapes)** - and
  not between the commits, since A and B read alike in M1 today (895 us
  and 893 us on the same cell). **Why the host's figure moved was not
  found**: PRoot's tracing of a statement's system calls and another
  process on the host are candidates, and the rig counts neither. Its
  spread moved with it, from 1 % of the median at GD-S0 to 10 % now.
- **GD-Q3's bar, computed: met as marked.** The mark reads "built if,
  after S1, frames are still at least 3 allocations a point `SELECT` and
  S0's samples put `malloc`+`free` at or above 3 % of the point shape's
  server CPU". First clause: **4 frames** after GD-S1 - it holds. Second
  clause: GD-S0's reading is a floor of **3.6 %**, and a floor above 3 %
  is a share above 3 % - it holds. **C2 is built at GD-S3** (the order's
  §5a). Beside it, and changing nothing in it: the same floor read at
  GD-S1's head is 1.7 % of `schedstat`'s server CPU and 4.1 % of the
  engine's own `cpu.on_cpu` (§B); a floor under 3 % does not show a share
  under 3 %, and no sample was taken (no `perf`).
- **What C2 can be shown to do on this host is small and M1 will not show
  it.** C2 recycles the frames alone: 0.86 us of the 12.0 us the replay
  gives the allocator, 0.1 % of the statement here. GD-S4's M1 on this
  host will read inside the floor whatever C2 does; what can be read here
  is a frame's price in ns, allocate to destroy, with and without the
  cache (GD-Q6), and the census's count of global allocations (H4). On a
  host without PRoot a point statement is 2.4 to 7.0 us by the order's
  quotations and the frames' share there was measured nowhere.
- **`DispatchAsync`'s frame**: 1,552 B at `165faba7f`, the binary
  measured here - cited from GD-S1's frame table
  (`archive/gd/s1/frames.json`), not read again; C2's largest class holds it.
  The four frames a point `SELECT` keeps: `DispatchAsync` 1,552 B,
  `ExecuteChain` 1,304 B, `RunStep` 416 B, `Run` 376 B - 3,648 B.
- **The 59 allocations of a point `SELECT` that are not frames** are 93 %
  of its allocations and of its allocator time, and are named in §E for a
  later order: 30 of them encode or decode the wire (`kwp_session.cpp`,
  `frame_codec.cpp`, `row_codec.cpp`), 13 are the parse and the compile
  (`step_compiler.cpp` 7, `parser.cpp` and `schema.cpp` 1 each, and four
  vector growths: `Condition`, `StepPredicate` twice, `ScanKernelTerm`).
  **C3's objects** (GD-Q4): `SelectRun`, 2,448 B from one `make_shared` in
  `command_dispatcher.cpp`, is larger than any frame and local to one
  file, so a cut is proposed in §E and not built; the `CoroTask`, 160 B,
  is smaller than the smallest frame and is left; the `DoneFn` and
  `visit`'s `std::function` do not allocate on this library (GD-S0).
- **Idle is not idle** (§C): one server at `cores = 1` uses 113 to 131 ms
  of CPU a second with no statement, at `cores = 4` 679 to 886 ms, here.
  Whether that is the reactors' poll loop or PRoot's price for it was not
  separated. It is in every per-statement figure of this file, since
  `schedstat` counts it: at `cores = 4` three reactors serve nothing, and
  at one core, if the draw goes on under load, it is about 300 us of the
  934 us the last run's first point cell reads (2.453 s of wall for 1,000
  statements) - an estimate - beside the 293 us the engine books as
  `cpu.on_cpu` there. **The share's denominator is in part CPU that
  follows wall time, not work.**

## A. M1: server CPU a statement, A, A2, Acopy, B

us of server CPU a statement, every thread; a cell is 10 rounds, each
round one block an arm. "x - A" is taken round by round (the same round's
A), then its median and range. The last column asks whether B - A's median
lies outside the range both controls' differences span.

### `cores = 1`

Idle, each server after its warm-up and before its cells, us of CPU a second of wall (median [min, max] over the rounds): A 121,803 [116,536, 129,178], A2 123,385 [112,874, 129,817], Acopy 127,723 [120,724, 131,405], B 127,294 [119,391, 129,192]; the last run's server 125,393.

| rows | shape | statements a block x rounds | A, us a statement (median [min, max]) | A2 | Acopy | B | A2 - A (median [min, max]) | Acopy - A | B - A | B - A, of A | outside both controls' ranges |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1,000 | `point` | 1,000 x 10 | 895.28 [743.83, 956.77] | 870.61 [716.41, 945.35] | 900.39 [436.53, 966.89] | 893.35 [769.56, 956.40] | -39.64 [-179.99, +110.36] | -19.72 [-307.30, +102.16] | -18.95 [-177.74, +212.57] | -2.12 % | no |
| 1,000 | `insert1` | 200 x 10 | 845.63 [318.60, 983.14] | 880.05 [459.84, 1039.67] | 908.35 [284.70, 1057.57] | 903.53 [607.44, 1052.94] | +42.44 [-473.67, +705.29] | +73.02 [-546.89, +444.05] | +56.87 [-354.83, +587.01] | +6.72 % | no |
| 1,000 | `named` | 200 x 10 | 662.37 [313.74, 852.81] | 821.65 [277.69, 936.41] | 859.74 [364.40, 969.63] | 796.71 [539.00, 947.54] | +117.66 [-392.73, +605.05] | +88.16 [-488.40, +554.12] | +196.79 [-244.72, +472.26] | +29.71 % | no |
| 1,000 | `ixinsert` | 200 x 10 | 683.87 [287.78, 922.10] | 813.98 [394.70, 987.85] | 650.50 [348.53, 940.49] | 688.63 [442.00, 886.76] | +195.64 [-428.37, +578.13] | +49.30 [-369.44, +415.38] | +54.79 [-347.03, +419.57] | +8.01 % | no |
| 1,000 | `update1` | 200 x 10 | 719.02 [284.79, 960.47] | 880.31 [451.86, 961.03] | 666.66 [475.64, 865.76] | 691.53 [318.69, 995.33] | +168.58 [-415.79, +655.64] | +87.90 [-295.91, +550.80] | +0.53 [-187.89, +313.02] | +0.07 % | no |
| 10,000 | `point` | 1,000 x 10 | 744.20 [249.04, 834.74] | 749.40 [505.02, 822.38] | 738.41 [585.43, 818.44] | 691.04 [556.49, 803.32] | +16.56 [-329.72, +457.52] | -17.99 [-77.58, +336.39] | -66.50 [-224.72, +488.90] | -8.94 % | no |
| 10,000 | `insert1` | 200 x 10 | 346.13 [271.31, 474.07] | 326.95 [306.11, 425.72] | 357.25 [313.10, 457.68] | 358.96 [314.03, 443.66] | -7.97 [-78.04, +58.97] | +32.46 [-98.07, +74.37] | +27.86 [-158.59, +162.81] | +8.05 % | no |
| 10,000 | `named` | 200 x 10 | 347.08 [320.37, 481.56] | 359.11 [327.45, 374.33] | 358.22 [339.41, 478.28] | 367.38 [324.62, 408.56] | +14.24 [-154.10, +36.54] | +17.86 [-142.15, +123.06] | +7.36 [-99.82, +72.39] | +2.12 % | no |
| 10,000 | `ixinsert` | 200 x 10 | 392.37 [292.74, 447.50] | 412.40 [373.40, 587.74] | 393.35 [330.52, 502.78] | 370.58 [346.87, 417.42] | +15.90 [-59.55, +213.16] | -10.29 [-44.06, +70.56] | -30.51 [-73.87, +74.78] | -7.78 % | no |
| 10,000 | `update1` | 200 x 10 | 341.06 [313.42, 362.53] | 342.14 [310.63, 372.70] | 347.41 [330.17, 367.26] | 343.41 [310.87, 401.14] | -11.62 [-33.58, +55.66] | +11.18 [-20.68, +35.38] | +18.05 [-49.04, +49.62] | +5.29 % | no |

Client latency, us a statement, every round pooled (p0 / p25 / p50 / p95 / p99):

| rows | shape | A | A2 | Acopy | B |
|---|---|---|---|---|---|
| 1,000 | `point` | 586 / 1976 / 2174 / 3369 / 4959 | 550 / 1922 / 2168 / 3279 / 4972 | 551 / 1809 / 2163 / 3255 / 4666 | 584 / 2018 / 2199 / 3246 / 4670 |
| 1,000 | `insert1` | 525 / 1259 / 1587 / 2479 / 3617 | 488 / 1110 / 1612 / 2500 / 4434 | 479 / 1372 / 1663 / 2462 / 3748 | 503 / 1463 / 1680 / 2469 / 3510 |
| 1,000 | `named` | 472 / 983 / 1282 / 2280 / 4633 | 479 / 1141 / 1505 / 2265 / 3292 | 487 / 990 / 1523 / 2364 / 3927 | 515 / 1123 / 1506 / 2496 / 4412 |
| 1,000 | `ixinsert` | 479 / 876 / 1276 / 2108 / 3330 | 693 / 1232 / 1509 / 2174 / 3015 | 512 / 1013 / 1250 / 2043 / 2910 | 499 / 1060 / 1322 / 2122 / 3112 |
| 1,000 | `update1` | 504 / 941 / 1293 / 2024 / 2882 | 775 / 1235 / 1569 / 2251 / 3601 | 759 / 1081 / 1261 / 1940 / 2448 | 534 / 807 / 1242 / 2153 / 3253 |
| 10,000 | `point` | 544 / 1189 / 2002 / 2936 / 4063 | 554 / 1210 / 1932 / 3054 / 4482 | 574 / 1330 / 1960 / 2865 / 4094 | 572 / 1106 / 1864 / 2957 / 4236 |
| 10,000 | `insert1` | 479 / 629 / 696 / 955 / 1721 | 518 / 649 / 701 / 912 / 1134 | 522 / 680 / 740 / 1020 / 1394 | 490 / 677 / 737 / 959 / 1275 |
| 10,000 | `named` | 491 / 618 / 673 / 907 / 1600 | 523 / 636 / 687 / 922 / 1210 | 495 / 635 / 696 / 922 / 1202 | 515 / 652 / 715 / 973 / 1247 |
| 10,000 | `ixinsert` | 503 / 723 / 803 / 1070 / 1966 | 498 / 714 / 783 / 1095 / 2734 | 535 / 701 / 781 / 1059 / 1700 | 509 / 698 / 762 / 1048 / 1571 |
| 10,000 | `update1` | 528 / 653 / 697 / 926 / 1767 | 517 / 660 / 710 / 903 / 1307 | 530 / 679 / 720 / 904 / 1352 | 524 / 660 / 710 / 1021 / 1419 |

Waits (last run): B's binary on a server of its own, `ash_interval_ms = 100`, every cell once more.

| rows | shape | window | statements | server CPU, us a statement | `sys.ash` ring after the cell, cumulative since the server's start | by core / state / event / class |
|---|---|---|---|---|---|---|
| 1,000 | `point` | 2.453 s | 1,000 | 933.65 | 13 | 0 / RUNNABLE / cpu.on_cpu / CPU: 13 |
| 1,000 | `insert1` | 0.183 s | 200 | 373.16 | 14 | 0 / RUNNABLE / cpu.on_cpu / CPU: 14 |
| 1,000 | `named` | 0.235 s | 200 | 489.46 | 15 | 0 / RUNNABLE / cpu.on_cpu / CPU: 15 |
| 1,000 | `ixinsert` | 0.262 s | 200 | 618.05 | 16 | 0 / RUNNABLE / cpu.on_cpu / CPU: 16 |
| 1,000 | `update1` | 0.296 s | 200 | 600.32 | 17 | 0 / RUNNABLE / cpu.on_cpu / CPU: 17 |
| 10,000 | `point` | 2.078 s | 1,000 | 781.47 | 26 | 0 / RUNNABLE / cpu.on_cpu / CPU: 26 |
| 10,000 | `insert1` | 0.166 s | 200 | 341.34 | 28 | 0 / RUNNABLE / cpu.on_cpu / CPU: 28 |
| 10,000 | `named` | 0.167 s | 200 | 367.71 | 30 | 0 / RUNNABLE / cpu.on_cpu / CPU: 30 |
| 10,000 | `ixinsert` | 0.19 s | 200 | 413.89 | 30 | 0 / RUNNABLE / cpu.on_cpu / CPU: 30 |
| 10,000 | `update1` | 0.167 s | 200 | 353.03 | 31 | 0 / RUNNABLE / cpu.on_cpu / CPU: 31 |

### `cores = 4`

Idle, each server after its warm-up and before its cells, us of CPU a second of wall (median [min, max] over the rounds): A 832,664 [777,281, 865,329], A2 843,566 [679,121, 864,789], Acopy 853,952 [799,145, 885,908], B 819,569 [748,447, 879,894]; the last run's server 863,741.

| rows | shape | statements a block x rounds | A, us a statement (median [min, max]) | A2 | Acopy | B | A2 - A (median [min, max]) | Acopy - A | B - A | B - A, of A | outside both controls' ranges |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1,000 | `point` | 1,000 x 10 | 754.93 [598.59, 2928.54] | 742.79 [648.07, 2580.79] | 1467.34 [684.81, 2527.43] | 769.26 [619.76, 2826.18] | -78.11 [-2229.73, +127.91] | +31.54 [-2199.70, +1653.05] | -46.95 [-2197.60, +1461.92] | -6.22 % | no |
| 1,000 | `insert1` | 200 x 10 | 670.29 [533.57, 2605.05] | 601.15 [522.08, 2232.91] | 1127.40 [543.57, 2739.14] | 631.55 [542.83, 2310.60] | -66.48 [-2019.33, +155.82] | +89.51 [-1994.18, +1975.79] | +6.12 [-2030.19, +1700.41] | +0.91 % | no |
| 1,000 | `named` | 200 x 10 | 778.62 [493.09, 2572.80] | 630.92 [498.14, 2220.93] | 1134.85 [478.96, 3085.32] | 684.32 [531.34, 2583.76] | -263.21 [-1784.02, +320.44] | +57.69 [-1909.22, +1497.99] | -72.34 [-1737.07, +1542.93] | -9.29 % | no |
| 1,000 | `ixinsert` | 200 x 10 | 751.23 [515.47, 1732.15] | 577.68 [493.62, 1768.09] | 1322.51 [532.59, 2296.93] | 610.00 [488.70, 2463.59] | -51.87 [-1136.39, +162.32] | +40.83 [-785.32, +1498.38] | +5.55 [-954.83, +1412.03] | +0.74 % | no |
| 1,000 | `update1` | 200 x 10 | 669.36 [533.50, 2781.89] | 569.62 [500.61, 2137.04] | 1278.16 [526.27, 3311.36] | 702.90 [513.01, 2644.80] | -25.04 [-2222.91, +270.32] | +72.53 [-2244.09, +2753.32] | -20.35 [-1369.42, +2086.76] | -3.04 % | no |
| 10,000 | `point` | 1,000 x 10 | 578.63 [515.61, 2291.18] | 578.85 [507.00, 1898.68] | 998.95 [514.02, 2464.45] | 588.81 [528.09, 2350.66] | -12.42 [-1712.95, +31.10] | +17.95 [-1730.34, +1899.16] | +14.89 [-1696.13, +1769.63] | +2.57 % | no |
| 10,000 | `insert1` | 200 x 10 | 531.07 [486.36, 1022.18] | 499.32 [467.39, 1212.61] | 633.94 [463.45, 985.65] | 518.17 [458.98, 948.48] | -32.09 [-521.04, +268.88] | +28.35 [-529.25, +346.24] | -40.29 [-127.94, +290.12] | -7.59 % | no |
| 10,000 | `named` | 200 x 10 | 589.15 [519.65, 1062.72] | 542.84 [514.64, 1013.91] | 641.23 [496.78, 1033.86] | 540.56 [516.46, 794.75] | -26.47 [-268.82, +80.02] | +24.07 [-276.99, +215.40] | -18.25 [-270.58, +159.58] | -3.10 % | no |
| 10,000 | `ixinsert` | 200 x 10 | 570.37 [494.37, 1137.58] | 559.57 [513.04, 1017.89] | 654.78 [518.00, 1272.02] | 604.77 [505.76, 1314.90] | -33.09 [-359.70, +73.48] | +41.32 [-368.11, +695.10] | +18.60 [-299.46, +392.46] | +3.26 % | no |
| 10,000 | `update1` | 200 x 10 | 588.34 [494.83, 882.67] | 524.94 [493.64, 730.43] | 625.99 [480.14, 930.55] | 534.43 [487.93, 1169.07] | -73.23 [-344.78, +46.10] | -74.90 [-345.18, +429.53] | -42.07 [-391.54, +668.05] | -7.15 % | no |

Client latency, us a statement, every round pooled (p0 / p25 / p50 / p95 / p99):

| rows | shape | A | A2 | Acopy | B |
|---|---|---|---|---|---|
| 1,000 | `point` | 549 / 798 / 1087 / 3586 / 5084 | 553 / 767 / 916 / 2898 / 3965 | 537 / 863 / 1354 / 3517 / 5185 | 546 / 808 / 1009 / 3398 / 5078 |
| 1,000 | `insert1` | 474 / 693 / 929 / 3068 / 4084 | 471 / 653 / 748 / 2154 / 3254 | 478 / 705 / 1229 / 3191 / 4728 | 486 / 684 / 824 / 2894 / 4886 |
| 1,000 | `named` | 460 / 644 / 796 / 3204 / 5621 | 462 / 613 / 697 / 2333 / 5064 | 461 / 684 / 1022 / 3479 / 6285 | 488 / 632 / 744 / 2770 / 4787 |
| 1,000 | `ixinsert` | 491 / 652 / 820 / 2039 / 2765 | 484 / 596 / 657 / 1735 / 2457 | 483 / 672 / 1183 / 2754 / 4660 | 480 / 636 / 748 / 2900 / 6296 |
| 1,000 | `update1` | 486 / 662 / 817 / 2878 / 4131 | 490 / 616 / 690 / 2140 / 3471 | 493 / 686 / 1338 / 3566 / 5746 | 482 / 652 / 777 / 3026 / 5043 |
| 10,000 | `point` | 538 / 742 / 911 / 3266 / 4755 | 540 / 709 / 806 / 2067 / 3474 | 543 / 766 / 1014 / 3446 / 5514 | 531 / 740 / 866 / 3235 / 4513 |
| 10,000 | `insert1` | 463 / 615 / 695 / 1368 / 2213 | 468 / 589 / 649 / 1325 / 1840 | 461 / 630 / 784 / 1294 / 1792 | 472 / 611 / 694 / 1211 / 1444 |
| 10,000 | `named` | 461 / 639 / 757 / 1305 / 1823 | 462 / 589 / 678 / 1228 / 1592 | 464 / 651 / 782 / 1297 / 1748 | 466 / 601 / 714 / 1149 / 1542 |
| 10,000 | `ixinsert` | 494 / 639 / 782 / 1405 / 2246 | 468 / 622 / 704 / 1282 / 1787 | 473 / 670 / 833 / 1640 / 2908 | 484 / 656 / 778 / 1498 / 1940 |
| 10,000 | `update1` | 492 / 634 / 758 / 1290 / 2081 | 489 / 603 / 657 / 975 / 1351 | 477 / 640 / 761 / 1223 / 1548 | 477 / 613 / 690 / 1306 / 1713 |

Waits (last run): B's binary on a server of its own, `ash_interval_ms = 100`, every cell once more.

| rows | shape | window | statements | server CPU, us a statement | `sys.ash` ring after the cell, cumulative since the server's start | by core / state / event / class |
|---|---|---|---|---|---|---|
| 1,000 | `point` | 3.07 s | 1,000 | 2835.09 | 18 | 0 / RUNNABLE / cpu.on_cpu / CPU: 15; 2 / RUNNABLE / cpu.on_cpu / CPU: 1; 3 / RUNNABLE / cpu.on_cpu / CPU: 1; 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `insert1` | 0.634 s | 200 | 2663.81 | 18 | 0 / RUNNABLE / cpu.on_cpu / CPU: 15; 2 / RUNNABLE / cpu.on_cpu / CPU: 1; 3 / RUNNABLE / cpu.on_cpu / CPU: 1; 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `named` | 0.493 s | 200 | 1926.57 | 18 | 0 / RUNNABLE / cpu.on_cpu / CPU: 15; 2 / RUNNABLE / cpu.on_cpu / CPU: 1; 3 / RUNNABLE / cpu.on_cpu / CPU: 1; 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `ixinsert` | 0.558 s | 200 | 2375.24 | 19 | 0 / RUNNABLE / cpu.on_cpu / CPU: 16; 2 / RUNNABLE / cpu.on_cpu / CPU: 1; 3 / RUNNABLE / cpu.on_cpu / CPU: 1; 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `update1` | 0.482 s | 200 | 1859.94 | 19 | 0 / RUNNABLE / cpu.on_cpu / CPU: 16; 2 / RUNNABLE / cpu.on_cpu / CPU: 1; 3 / RUNNABLE / cpu.on_cpu / CPU: 1; 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `point` | 2.066 s | 1,000 | 1710.31 | 27 | 0 / RUNNABLE / cpu.on_cpu / CPU: 22; 3 / RUNNABLE / cpu.on_cpu / CPU: 2; 1 / RUNNABLE / cpu.on_cpu / CPU: 2; 2 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `insert1` | 0.311 s | 200 | 1124.94 | 28 | 0 / RUNNABLE / cpu.on_cpu / CPU: 23; 3 / RUNNABLE / cpu.on_cpu / CPU: 2; 1 / RUNNABLE / cpu.on_cpu / CPU: 2; 2 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `named` | 0.247 s | 200 | 859.23 | 29 | 0 / RUNNABLE / cpu.on_cpu / CPU: 24; 3 / RUNNABLE / cpu.on_cpu / CPU: 2; 1 / RUNNABLE / cpu.on_cpu / CPU: 2; 2 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `ixinsert` | 0.344 s | 200 | 1221.69 | 30 | 0 / RUNNABLE / cpu.on_cpu / CPU: 25; 3 / RUNNABLE / cpu.on_cpu / CPU: 2; 1 / RUNNABLE / cpu.on_cpu / CPU: 2; 2 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `update1` | 0.318 s | 200 | 1129.90 | 32 | 0 / RUNNABLE / cpu.on_cpu / CPU: 27; 3 / RUNNABLE / cpu.on_cpu / CPU: 2; 1 / RUNNABLE / cpu.on_cpu / CPU: 2; 2 / RUNNABLE / cpu.on_cpu / CPU: 1 |

## B. The allocator's share at GD-S1's head: a floor, on this host

`tools/gd_census.py cpu` on B, `cores = 1`, 1,000 rows, 5 rounds of 5,000
statements (GD-S0: 20,000), then `share`, which replays one statement's
allocation sizes - GD-S1's census at `165faba7f`,
`archive/gd/s1/sites.json` - against the host allocator alone (GD-S0's
`allocreplay`, the same binary: allocate all, free in reverse, 200,000
rounds, median of 5). `archive/gd/s2/cpu.json`, `archive/gd/s2/share.md`.

| shape | rows | allocations replayed | of them frames | replay, a statement | frames alone | server CPU a statement (median, [min, max]) | allocator floor, share | frames' floor, share | GD-S0, at `b838f688d`: allocations / replay / server CPU / shares |
|---|---|---|---|---|---|---|---|---|---|
| `point` | 1,000 rows | 63 allocations | 4 frames | 12,022 ns | 856 ns | 709.87 us [658.68, 799.05] | 1.7 % | 0.1 % | 65 / 12,514 ns / 348.12 us / 3.6 %, 0.4 % |
| `named_point` | 1,000 rows | 61 allocations | 4 frames | 11,282 ns | 870 ns | 581.22 us [480.80, 702.33] | 1.9 % | 0.1 % | 63 / 11,879 ns / 321.88 us / 3.7 %, 0.4 % |
| `insert1` | 1,000 rows | 50 allocations | 1 frame | 9,147 ns | 222 ns | 1,128.87 us [1,099.35, 1,250.27] | 0.8 % | 0.0 % | 51 / 9,537 ns / 416.80 us / 2.3 %, 0.1 % |
| `update1` | 1,000 rows | 53 allocations | 1 frame | 9,671 ns | 217 ns | 1,209.61 us [1,172.51, 1,254.27] | 0.8 % | 0.0 % | 53 / 9,780 ns / 426.78 us / 2.3 %, 0.1 % |

- **The numerator is steady and the denominator is not.** The replay is
  user-space work: the allocations GD-S1 did not touch replay within 2 %
  across the two days (`point` 11,238 ns to 11,166 ns, -0.6 %;
  `named_point` -1.5 %, `insert1` -2.0 %, `update1` +1.1 %) and the totals
  fell by 1.1 to 5.0 %, about the frames removed;
  the server's CPU
  a statement read 348 us on 2026-12-02 and 710 us on 2026-12-03 for the
  point shape, 417 us and 1,129 us for `insert1`. M1's A arm - GD-S0's
  commit - reads 895 us today on the same shape, so the move is not
  between the commits. Its cause was not found.
- **Another denominator, for what it shows**: the engine's own
  `cpu.on_cpu` for the last run's point cell (§D) is 293 us a statement,
  a third of the 934 us `schedstat` gives every thread of that server over
  the same block. Against it the allocator's floor is 4.1 %. The bar names
  server CPU, which in this rig is `schedstat`'s; the figure is given so
  that the reader sees how far the share follows the denominator chosen.
- **Not read**: a sample. No `perf` on this host, as at GD-S0.

## C. The rig on this host: what the smoke runs found

None of these figures is a result, and the smoke runs they come from are
not archived; they are why the driver is as it is.

- **Five servers up together, as `dk_close.py` keeps three**: at
  `cores = 4` a statement read 1,682 us on A, 2,949 us on A2, 4,775 us on
  Acopy and 6,340 us on B in one round - rising with the order the servers
  were started in, A and A2 being one file. An idle server is on CPU.
- **`SIGSTOP` does not hold a process here.** A version of the driver that
  stopped every server but the one in turn read the same staircase. Three
  servers of one binary, two of them sent `SIGSTOP`
  (`archive/gd/s2/diag.py`): every one of them went on accumulating CPU,
  261 to 694 ms a second each at `cores = 4`, and `/proc/<pid>/status` gave
  `S (sleeping)`, `R (running)` or `t (tracing stop)` for the stopped ones
  from one read to the next. PRoot is the tracer.
- **So one server is alive at a time**, started for its turn. A fresh
  server's first block reads high (the first smoke of this form: 917 us on
  the first cell against 546 us on a later one of the same shape), hence
  the untimed warm-up; the first cell of a turn (`point`, 1,000 rows)
  still reads above the sixth (`point`, 10,000 rows) in the run itself,
  for every arm alike.
- **Idle, measured in the run**: after the warm-up and before the cells,
  2 s - the line above each table in §A.
- **At `cores = 4` a cell is bimodal**: a round reads either about 600 to
  800 us or about 2,000 to 2,900 us on the point cell, for an arm at a
  time or for all four (round 5: 2,929, 2,581, 2,527, 2,826). Which it is
  does not follow the arm. The driver shares three of the four CPUs with
  the reactors; the cause was not looked for.

## D. Waits (last run)

The run: after the tenth round, one more turn on a server of its own, B's
binary, `ash_interval_ms = 100` (10 Hz), every cell once, the windows and
statement counts in §A's third table of each core count. Its CPU is in no
arm's figure and is shown beside them there.

- **`sys.ash`**: every sample of every cell is `RUNNABLE / cpu.on_cpu /
  CPU`; no wait event was sampled in any cell, at either core count. The
  counts in §A's tables are the ring as read after each cell, **cumulative
  since the server started** (13 after the first cell, 31 after the tenth
  at one core), not a window's: a window's samples are a row's count less
  the row before it, and that difference holds the next cell's preload
  too. At four cores the three reactors that serve nothing are sampled
  RUNNABLE once or twice each.
- **`sys.wait_stats`, the window's delta, the all-core rows**
  (`archive/gd/s2/m1.json`, `waits_last_run`):

| cores | rows | shape | window | `cpu.on_cpu` | `sched.run_queue` | `sysio.wal_write` | `sysio.checkpoint` |
|---|---|---|---|---|---|---|---|
| 1 | 1,000 | `point` | 2.453 s | 292,626 us | 1,005 waits, 33,845 us | 2 waits, 4,567 us | 4 waits, 4,481 us |
| 1 | 1,000 | `update1` | 0.296 s | 36,030 us | 202 waits, 6,789 us | - | - |
| 1 | 10,000 | `point` | 2.078 s | 247,443 us | 1,002 waits, 28,567 us | - | - |
| 1 | 10,000 | `update1` | 0.167 s | 23,159 us | 202 waits, 2,930 us | - | - |
| 4 | 1,000 | `point` | 3.070 s | 306,361 us | 1,008 waits, 69,329 us | 2 waits, 6,007 us | 4 waits, 10,403 us |
| 4 | 1,000 | `update1` | 0.482 s | 46,998 us | 202 waits, 10,161 us | - | - |
| 4 | 10,000 | `point` | 2.066 s | 241,027 us | 1,011 waits, 22,406 us | 2 waits, 2,537 us | 7 waits, 18,771 us |
| 4 | 10,000 | `update1` | 0.318 s | 34,111 us | 202 waits, 4,740 us | - | - |

  A statement waits once in its core's run queue (14 to 69 us a wait in
  the rows shown, 14 to 71 us over the 20 cells; two of the waits beyond one a
  statement are the driver's own view reads, the rest, up to 9 in a point
  cell, the system tasks') and for nothing else; the log's and the checkpoint's rows are the system
  tasks' own, booked in the window, not the statement's. The other six
  cells of each core count are in the archive and read the same way.
- **What the sampler cannot show** (`docs/spec/sys-views.md` §6.7): ON_CPU
  is never sampled and reads RUNNABLE; `idle.client` is never sampled. At
  10 Hz a 0.17 s write block holds one or two samples.
- **The last run beside the cell**: at one core its CPU a statement lies
  inside the four arms' range in every cell; at four it reads 859 to
  2,835 us - in or near the upper mode of §C's two in the five 1,000-row
  cells, between the modes in the five 10,000-row cells - and is not
  averaged into anything. A window in this run runs on through the two
  view reads after its block.

## E. What a point `SELECT` allocates beside its frames, at `165faba7f`

`cores = 1`, 1,000 rows, 1,000 statements, a statement; from GD-S1's
census (`archive/gd/s1/sites.json`), grouped by the file of the allocating
line. 59.05 allocations a statement beside 4.02 frames.

| where | allocations a statement | bytes a statement | what |
|---|---|---|---|
| `kwp_session.cpp` | 12.99 | 657 B | `OnParse`, `OnBind` (312 B), `OnExecute`, `Complete`, `SendReady`, the result sink's row and batch buffers |
| `frame_codec.cpp` | 10.00 | 236 B | `FrameDecoder::PopFrame`, `EncodeFrame`: a buffer a frame, each way |
| `row_codec.cpp` | 7.00 | 127 B | `EncodeRowDescription` |
| `step_compiler.cpp` | 7.00 | 954 B | `CompileBound` (704 B), `CompileBlock`, `ProjectColumns` |
| `std::vector` growth, five element types | 6.00 | 832 B | `StepPredicate` (twice, 120 B), `parser::Condition` (456 B), `ScanKernelTerm`, `LockTable::Tenant`, the sink's `Batch` |
| `command_dispatcher.cpp` | 5.00 | 2,610 B | **`SelectRun`, 2,448 B** (`HandleSelect`, `:13373`), `DescribeFields`, `DescribeStar` |
| `step_vm.cpp` | 5.00 | 312 B | `ChainRunner::Run` (`:302`, twice; `:303`, 240 B), `AcceptTupleAt` |
| `tcp_server.cpp` | 1.00 | 160 B | **the `CoroTask`** (`SubmitStatement`, `:840`) |
| `lock_table.cpp`, `parser.cpp`, `chain_frame.hpp`, `read_borrow.hpp`, `schema.cpp` | 5.00 | 66 B | one each |

- **A named point `SELECT` makes 2 fewer in all** (57.08): it skips the
  parse and the compile (`step_compiler.cpp` 7, `parser.cpp` 1,
  `schema.cpp` 1, three vector growths) and two frame buffers, and copies
  its kept parse and chain instead (`kept_parse.cpp` 5, `step_chain.hpp`
  4, `ast.hpp` 1, one more each in `kwp_session.cpp` and `row_codec.cpp`).
- **C3, proposed and not built** (GD-Q4): `SelectRun` is one allocation of
  2,448 B a `SELECT`, larger than `DispatchAsync`'s frame, made by one
  `make_shared` in `command_dispatcher.cpp`. A `SELECT` that completes
  inline (`RunInline`) hands its run to nobody; holding the run in the
  dispatching frame for that case, and making it shared only where the
  walk is handed on, would take the allocation from every point `SELECT`.
  It is H46's "larger step" in part, it is taken by no order, and it needs
  its own reading of who keeps a `SelectRun` alive. Not GD's.
- **For a later order, in the census's own order of size**: the wire's 30
  allocations a statement are buffers of 1 to 312 B made and freed inside
  one statement, on one thread.

## Against this engine's own previous number

- **The allocator's floor**: GD-S0, `b838f688d`, 3.6 % of a point
  `SELECT`'s server CPU (12,514 ns of 348.12 us), frames 0.4 %; now, at
  `165faba7f`, 1.7 % (12,022 ns of 709.87 us), frames 0.1 %. The fall in
  the share is the host's denominator; the engine's part is the replay,
  12,514 ns to 12,022 ns, of which the frames 1,276 ns to 856 ns.
- **M1**: no previous number on this host. PostgreSQL was not run: GD
  measures a change against itself.

## Archive

`bench/v3.6.2/archive/gd/s2/`: `m1.json` (every round's CPU by arm, the
latency summaries, the last run's `sys.ash` and `sys.wait_stats` reads),
`tables.md` (`gd_s2_m1.py report`, §A as generated; the run itself was made
with the driver before the review's fixes, which change the arm order, a
label and where the window's clock stops, and no figure read here), `run.log` (the run's
heartbeat), `cpu.json` and `share.md` (§B), `diag.py` (§C's `SIGSTOP`
check) and `host-hunks.patch` (what both arms' builds carry beyond their
commits). The census cited is `bench/v3.6.2/archive/gd/s1/`.
