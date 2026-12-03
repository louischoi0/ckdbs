# GD close: a `Coro` frame costs 46 ns recycled and 201 ns from this host's allocator, a plain call 5 ns; M1 over GD's whole change is inside both same-binary controls in 20 cells of 20, so H5's refutation clause is met, on a rig that cannot resolve the change; at four cores a late window of 8,000 statements still makes 0 or 1 global frame allocation

[measured] Measured 2026-12-03, on `wf-gd` for
`instructions/v3.6.0/workorder-gd-coroutine-frame-cost.md` GD-S4, the
milestone's close. **A** is an export of the opening commit `b838f688d`
(`v3.6.2-23-gb838f688d`), **B** is `85d92ba8e` (`v3.6.4-19-g85d92ba8e`),
GD-S3's code commit: no source of `libkds` changed between it and the
closing commit but a comment in `coro.hpp`. Previous numbers, same host and
same drivers: M1 is GD-S2's
(`bench/v3.6.2/results-gd-s2-reading-v3.6.2-48-g165faba7f.md`, A against
GD-S1's head); H4's counters are GD-S3's
(`results-gd-s3-cache-v3.6.4-19-g85d92ba8e.md` §A, the same binary); the
frame's price has no previous number.

## Stamp

- **Host, toolchain, host patch**: as GD-S0's stamp - Android under PRoot,
  aarch64, four CPUs, Bionic (its allocator is the "without the cache"
  column's), libc++, clang 21.1.8, `Release` with `-gline-tables-only`, no
  `perf`. The host hunks every build here carries, in no commit, are
  `archive/gd/s3/host-hunks.patch`, unchanged.
- **Data device**: `~/bench-runs/gd/s4/` on `/dev/block/dm-63`, f2fs.
- **Binaries**, copies under `~/bench-runs/gd/s4/` and `s2/`, run from
  there: A `kds_server.A.b838f688d` sha256 `005a49047f850a03...`, GD-S2's
  build of `git archive b838f688d`; Acopy a byte copy at another path
  (same sha256); B `kds_server.B.85d92ba8e` sha256 `b5865809eab3f691...`,
  the worktree's `build-release/kds_server` (`KDS_CORO_FRAME_CACHE` on),
  the binary GD-S3 measured. The price bench: `price.on` sha256
  `1071c84c8b517838...` (linked against `build-release/libkds.a`, the
  cache on) and `price.off` `0b5571e949f552cc...` (against
  `~/bench-runs/gd/s3/off-build/libkds.a`, `-DKDS_CORO_FRAME_CACHE=OFF`,
  the same flags otherwise), one source, `bench/coro_frame_price_bench.cpp`.
  §B's binaries were built from the `wf-gd` tree at `b80481ef1` with
  the then uncommitted bench target and source, plus the host hunks.
  **The bench as committed differs from the one measured** in its
  argument parsing, three comments and nothing inside a timed loop (the
  review's findings, applied after the run); it was compiled and run
  again as a smoke, not measured again.
- **What lies between A and B**: GD-S1's cuts, GD-S3's cache, and two
  merges of `origin/dev` (`70b53a39c`, which brings GE-S6's move of
  `high_lsn_` in `commit_span_log.hpp`, and `c119cfc48`, documents only).
- **Drivers**: §A `tools/gd_s2_m1.py run`, 8 rounds (a multiple of four,
  so every arm takes every place twice), `cores` 1 and 4, 1,000 and 10,000
  rows, one server alive at a time, `--server-cpus 3,2,1,0`. §B
  `kds_coro_frame_price_bench --cpu 3`, 2,000,000 iterations by 9 repeats
  a cell, three runs of each build, alternated. §C `tools/gd_s3_h4.py
  --cores 4 --k 1000 --windows 6` over six shapes, two sessions a core.
- **Host load**: `/proc/loadavg` read `0.12 0.07 0.02` before M1, at each
  of its rounds and after (a PRoot guest's reading, which did not move
  with the run and says little); `cc1plus` 0 at each (the driver reads no
  `cmake --build` or `ctest`). **Not recorded for §B and §C**: neither
  driver reads the host's load. Every cell ran under `mlock measure`,
  which holds every other session's build, test and measurement off.
- **Archive**: `archive/gd/s4/`, beside GD-S0 to GD-S3's `archive/gd/`,
  not `archive/<scenario>-<describe>/`.
- **Waits (last run)**: collected for §A (below). Not for §B, which runs
  no server, nor for §C, whose cells are counted and not timed.
- **The host's lock**: waited 0 s before §A, 1 s before §B and 1 s before
  §C. The bench's build (`mlock build`) waited 580 s behind §A, this
  session's own measurement.
- **Time**: §A 743 s, §B 143 s, §C 1,234 s: **35.3 minutes of cells
  against the close's 80**. Apart: the bench's build in two trees, 94 s.
- **Cut from the design**: the census (`tools/gd_census.py`) was not run
  again - the server measured is GD-S3's binary, byte for byte, and its
  census is that file's §B; GD-Q2's four further shapes are not in M1 (as
  at GD-S2); `named`, `insert1` and `ixinsert` are not in §C (a relation's
  keys run out over six windows); no `perf` samples; no suite in a tree
  with the cache on.

## What it says

- **H5's refutation clause is met on this host** ("refuted if M1's B-A
  is inside Acopy-A's range in either"): B - A's median is inside
  Acopy - A's range, and A2 - A's, in **20 cells of 20**, at both core
  counts (§A). **It is not read as a verdict on C1 or C2**, as GD-S2's
  mark said before the run: at one core B - A's medians run -7.7 % to
  +29.5 % of A and the controls' own medians (A2 - A, Acopy - A: one
  binary, or its byte copy) -15.1 % to +41.0 %; at four cores -3.0 % to
  +13.5 % against -16.9 % to +19.3 %. The cache's effect on a point
  `SELECT` is about 0.74 us by §B (likely a floor on this allocator;
  GD-S2's replay gave 0.86 us) on a statement that reads 574 to 852 us
  of server CPU here, 0.1 %, two orders of magnitude under what the rig
  can see. So H5 is refuted as written and unmeasured in fact: GD-R8 (no
  cell at one core above A beyond the floor) is neither broken nor shown.
  The reading that would answer it is M1 on a host without PRoot
  (`known-gaps.md` KG-516).
- **A frame's price (GD-Q6)**, one thread, the allocator's best case (§B):

  | | with the cache | without (Bionic's allocator) |
  |---|---|---|
  | a plain call of the same body | 4.7 ns | 4.7 ns |
  | a frame: call, first resume to its end, destroy | **46.0 ns** | **201 ns** |
  | a frame that awaits one child (two frames, three resumes) | 128 ns | 450 ns |
  | a frame's block alone, 376 to 1,552 B | 22.3 ns | 185 to 213 ns |
  | a point `SELECT`'s four blocks, nested | 88 to 90 ns | 830 ns |

  So a recycled frame is about ten plain calls, of which the block is
  half (22 ns) and the promise, the resume and the destruction the rest
  (24 ns); the cache takes 155 ns from a frame on this host. **For
  scale, and not as a delta** (other hosts'): the tree's measured per-row
  costs are a walk's 44 to 45 ns a row
  (`bench/v3.5.0/results-dq-s0-premise-v3.5.0-96-g68e5a69fd.md`) and a
  grouped fold's 64.4 ns a row (KG-008); a recycled frame is of the
  order of one such row, an unrecycled one of four and a half. DE's
  order quotes no per-tuple figure of its own (its C3 is rejected on the
  rule, `sched.md` §3), so these two stand in for "the per-tuple costs
  DE quoted". `sched.md` §3's rule is unchanged (GD-Q6 (a)); `coro.hpp`'s
  header now carries the figure.
- **The uncached column is this host's allocator**: 185 ns for an
  allocation and its free is far above what a thread-caching allocator on
  a server host gives, so the 155 ns saved is this host's and an upper
  figure for another's; the cached column depends on no allocator but is
  this CPU's, under PRoot.
- **H4 at four cores: the misses die away and are not shown to stop**
  (§C's table). Six consecutive windows of 8,000 statements on the same
  eight sessions: two shapes made **0 global frame allocations in all six
  windows**, a third 0 in its last three, and three others still 0 or 1
  a window. **In the last three windows, at least 5 global allocations
  in 144,000 statements against about 528,000 frames recycled** (over
  the cores read; two of those 18 windows have a core unread). No core
  made more than 21 in its life (9 to 21), so no class came near its cap
  of 64; foreign frees 0 on every core at every reading. By the code a
  late miss is a class's peak of live frames rising on a core - eight
  sessions move between four cores, and a core's peak rises until the
  most sessions it will ever hold at once have met there, with the
  checkpoint's frames live, which is bounded - or a frame over 2,048 B,
  which is always a heap allocation; which one was not read (the counter
  carries no class; the largest frame GD-S1's table lists is 1,616 B).
  H4 as written ("zero global allocations in steady state on every
  core") is **shown at one core (GD-S3) and shown for three shapes of
  six at four cores over their last three windows**. For the other
  three: H4's clause names "a steady-state global allocation for a
  frame"; the order does not define steady state, and whether windows 3
  to 5 at four cores are steady state is not CLA's to decide by reading -
  if they are, the 1s in `point`'s w3 and w5, `update1`'s w4 and w5 and
  `update1_group`'s w4 meet it (KG-514).
- **Idle memory**: 14,720 B at most on a core here (15,856 B at GD-S3),
  1.3 % of the bound.
- **Waits (last run)**, through ASH at 10 Hz on B (§A's driver, each cell
  once more on a server of its own): every sample RUNNABLE `cpu.on_cpu`
  (the sampler never shows ON_CPU; CPU reads as RUNNABLE) but one
  `sysio.checkpoint` sample at one core (the checkpointer's, in the ring
  from the 10,000-row `named` cell on); no wait event of a statement
  sampled in any of the 20 cells. `sys.wait_stats` over each cell
  (`m1.json`, `waits_last_run`): one `sched.run_queue` wait a statement,
  9 to 40 us each on the cell's mean, and nothing else of the
  statement's; beside it the checkpointer's `sysio.checkpoint` and
  `sysio.wal_write` in two cells. The ring's late and dropped counts
  were not read. As at GD-S2.
- **Percentiles** (client latency, p0 / p25 / p50 / p95 / p99, every round
  pooled) are in `archive/gd/s4/m1.md` for every arm and cell; a point
  `SELECT` at 1,000 rows and one core reads A 554 / 1,290 / 2,046 / 3,183
  / 5,244 us and B 561 / 1,828 / 2,130 / 3,112 / 4,901 us. They are this
  host's round trip under PRoot. B's percentiles fall outside the
  controls' spread by up to a few hundred us in several one-core cells
  (p99 of `insert1` and `named` at 10,000 rows among them: 3,223 and
  3,823 us against 1,512 to 2,107 and 1,178 to 2,855), and by an order
  of magnitude more in two: `update1` at 1,000 rows (p95 / p99 5,264 /
  11,168 us) and `point` at 10,000 rows (15,010 / 43,268 us). Per-round
  latencies are not archived, so where in the run the tail fell is not
  known; the CPU reading of the same two cells (B - A +12.4 % and
  -7.7 %) is inside the controls. **Not explained.**

## A. M1 over the whole change

`archive/gd/s4/m1.md` is the full report (the tables, the latencies, the
waits); `m1.json` its data. **Every figure in the two tables is server CPU
a statement in us** but the `of A` column; A and B are medians of 8 rounds,
the differences paired round by round, median [min, max].

`cores = 1`:

| rows | shape | A | B | A2 - A | Acopy - A | B - A | of A | outside both controls |
|---|---|---|---|---|---|---|---|---|
| 1,000 | `point` | 774.94 | 852.28 | +32.56 [-544.02, +418.49] | +46.67 [-344.52, +439.96] | +58.91 [-134.83, +390.07] | +7.60 % | no |
| 1,000 | `insert1` | 658.44 | 877.33 | -99.31 [-708.61, +384.39] | +82.66 [-502.16, +676.60] | +77.65 [-178.75, +613.62] | +11.79 % | no |
| 1,000 | `named` | 615.46 | 765.81 | -33.34 [-426.87, +334.84] | +122.78 [-316.49, +530.97] | +50.08 [-392.76, +665.31] | +8.14 % | no |
| 1,000 | `ixinsert` | 523.62 | 698.07 | -16.59 [-463.34, +473.05] | +214.49 [-96.69, +347.25] | +154.33 [-222.59, +584.72] | +29.47 % | no |
| 1,000 | `update1` | 599.47 | 616.28 | +24.64 [-199.52, +405.09] | +134.07 [-495.66, +460.61] | +74.23 [-375.94, +281.66] | +12.38 % | no |
| 10,000 | `point` | 686.28 | 596.40 | +20.89 [-169.47, +385.62] | +13.18 [-151.88, +172.37] | -52.60 [-328.60, +68.41] | -7.66 % | no |
| 10,000 | `insert1` | 319.55 | 331.34 | +19.47 [-42.90, +65.46] | +15.36 [-23.95, +212.52] | +20.68 [-21.21, +75.65] | +6.47 % | no |
| 10,000 | `named` | 371.57 | 359.70 | -5.84 [-45.70, +191.06] | -8.36 [-79.15, +56.82] | -25.39 [-91.48, +140.19] | -6.83 % | no |
| 10,000 | `ixinsert` | 395.19 | 369.54 | -14.37 [-148.34, +49.09] | +31.64 [-74.36, +62.71] | -28.62 [-178.53, +86.19] | -7.24 % | no |
| 10,000 | `update1` | 338.99 | 343.27 | +15.96 [-24.85, +32.60] | +7.16 [-50.83, +38.60] | +3.49 [-19.20, +108.19] | +1.03 % | no |

`cores = 4`:

| rows | shape | A | B | A2 - A | Acopy - A | B - A | of A | outside both controls |
|---|---|---|---|---|---|---|---|---|
| 1,000 | `point` | 752.34 | 752.59 | -32.25 [-2055.50, +1294.17] | -10.67 [-2011.46, +1966.74] | -22.25 [-1001.32, +2083.53] | -2.96 % | no |
| 1,000 | `insert1` | 584.60 | 664.64 | -61.00 [-2269.42, +1061.45] | -56.99 [-2175.73, +1232.25] | -9.82 [-2319.04, +1767.57] | -1.68 % | no |
| 1,000 | `named` | 709.07 | 803.72 | +33.25 [-2365.05, +249.69] | +22.52 [-2689.12, +1685.39] | +52.31 [-2059.20, +1356.25] | +7.38 % | no |
| 1,000 | `ixinsert` | 564.92 | 601.61 | -16.42 [-1154.22, +118.77] | +109.23 [-1239.26, +1586.42] | +23.08 [-933.26, +1810.05] | +4.09 % | no |
| 1,000 | `update1` | 598.83 | 654.08 | -43.49 [-1067.34, +91.10] | -74.87 [-625.80, +1668.98] | +80.97 [-1080.56, +2111.29] | +13.52 % | no |
| 10,000 | `point` | 587.56 | 573.79 | +13.30 [-1655.13, +1905.09] | +62.89 [-1027.85, +1655.36] | +5.66 [-1684.46, +1240.07] | +0.96 % | no |
| 10,000 | `insert1` | 512.63 | 547.06 | -6.03 [-651.58, +532.97] | -8.27 [-305.04, +276.73] | +11.94 [-593.26, +335.27] | +2.33 % | no |
| 10,000 | `named` | 580.85 | 558.29 | -6.75 [-312.37, +166.36] | +43.21 [-280.31, +188.47] | +10.72 [-278.81, +138.48] | +1.85 % | no |
| 10,000 | `ixinsert` | 690.63 | 572.57 | -116.59 [-349.47, +332.45] | +16.59 [-341.53, +372.01] | -8.39 [-369.64, +516.24] | -1.21 % | no |
| 10,000 | `update1` | 562.21 | 562.16 | -35.32 [-235.03, +253.22] | +37.70 [-145.04, +354.93] | +22.93 [-190.09, +360.82] | +4.08 % | no |

Idle, a server after its warm-up, us of CPU a second: 116 to 122 thousand
at one core and 763 to 823 thousand at four (medians by arm), as at GD-S2.
An arm's first cell after a server's start reads low in some rounds (A's
`point` at 1,000 rows 430 us in round 0 where the arms after it read 820
to 864): the rig's, in every arm by rotation.

## B. A frame's price

`archive/gd/s4/price.log`, three runs of each build alternated. **Every
figure is ns an iteration**, the median of 9 repeats in each run (the three
runs' medians):

| cell | cache on | cache off |
|---|---|---|
| `call` | 4.67, 4.67, 4.66 | 4.66, 4.65, 4.65 |
| `frame` | 46.08, 46.03, 46.02 | 201.31, 201.47, 200.42 |
| `await` | 128.07, 128.15, 127.00 | 449.57, 450.30, 448.34 |
| `block 376` | 22.31, 22.28, 22.22 | 185.31, 188.25, 188.46 |
| `block 416` | 22.28, 22.28, 22.23 | 185.21, 187.52, 188.20 |
| `block 1304` | 22.29, 22.28, 22.24 | 211.91, 211.71, 211.67 |
| `block 1552` | 22.29, 22.32, 22.23 | 211.07, 211.29, 213.04 |
| `point4` | 88.23, 89.81, 89.58 | 830.51, 829.66, 831.13 |

A repeat's minimum and maximum are within 4 % of its median in every cell
but seven single maxima: `call` 6.27, 6.89 and 5.55 ns; `block 376` on
23.82 ns; `await` on 133.07 ns; `block 1304` off 225.27 ns; `block 1552`
off 224.24 ns.
The cache-on runs each recycled 197,999,994 blocks and made 6 global
allocations (one a size class the cells use), 0 foreign frees, 4,448 B idle at
the end; `failed 0` in all six.

What the loop is not: a statement's frames are made among its other 59
allocations, so the uncached figure is the allocator's best case; the
difference between the columns is likely a floor of what the cache saves
on this allocator - argued, not measured.

## C. H4 at four cores, six windows a shape

`archive/gd/s4/h4.json` (`windows`: a core's counters, the first reading
after a window less the last before it). **`w0` to `w5` are global frame
allocations** summed over the cores read, by window; the recycled column
is frames, the idle column bytes; `(n)` marks a window with n cores unread
(a session moved between its two readings), a lower bound:

| shape | w0 | w1 | w2 | w3 | w4 | w5 | frames recycled a window | foreign frees | idle bytes, most on a core |
|---|---|---|---|---|---|---|---|---|---|
| `point` | 27 | 2 | 0 | 1 | 0 | 1 | 32,087 to 32,115 | 0 | 13,120 |
| `update1` | 0 (1) | 0 (1) | 0 | 0 | 1 | 1 (1) | 6,903 to 8,274 | 0 | 13,120 |
| `named_point` | 0 | 0 | 0 | 0 | 0 | 0 | 32,072 to 32,106 | 0 | 13,120 |
| `join_point` | 0 | 0 | 0 | 0 | 0 | 0 | 32,072 to 32,123 | 0 | 13,120 |
| `range201` | 8 | 3 | 1 | 0 | 0 | 0 | 64,172 to 64,209 | 0 | 14,720 |
| `update1_group` | 31 | 0 (1) | 2 (1) | 0 | 1 | 0 (1) | 6,688 to 8,160 | 0 | 12,448 |

The low end of `update1`'s and `update1_group`'s recycled range is a
window with a core unread. The five `relaxed` shapes ran on one server in the order listed, so
`named_point` and `join_point` came to cores whose classes `point` and
`update1` had already filled; `point`'s and `update1_group`'s first
windows are a fresh server's. A core's life total at the run's end: 16 to
21 global frame allocations against 186,421 to 339,406 recycled on the
`relaxed` server, 9 to 10 against 12,641 to 14,883 on the `group` one.
`tools/gd_s3_h4.py` gained `--windows` and `--shapes` for this run; with
neither its output is GD-S3's.

## Insight

The frame was never the statement's cost, and the cache does not make it
free: recycled, a frame is still ten calls, because half of what a frame
costs is not its memory. GD removed two frames a point `SELECT` by proof
(GD-S1) and took the allocator out of the four that remain (GD-S3); what
that buys a statement is under a microsecond in several hundred on this
host and was never going to be read by a CPU rig whose same-binary
controls differ by tens of percent. What GD leaves for a later order is
the figure the rule lacked: a frame made and run to its end is 46 ns
recycled and 201 ns uncached on this host, of the order of the 44 to 45 ns
a walked row cost on another (DQ-S0) - a scale, not a delta. `sched.md`
§3's rule is unchanged (GD-Q6 (a)). For DE's C3 it prices the frame a
descent would make, hit or miss; what a suspension at a miss costs (the
park, the re-queue, the re-validation) was not measured.
