# WAL-AH-001 H2 re-read under the archive's method - C01 and C02, 120 s + 600 s, three reps an arm

## Stamp

| | |
|---|---|
| Commit measured | Binary **B**: `fe8b7a228` (`v3.7.3-6-gfe8b7a228`) - WAL-AH-001 S1 and S2. Binary **A**: `f76f3c381` (`v3.7.3-4-gf76f3c381`), the base. Binary **T**: `fe8b7a228` with `CheckpointVolumeCheckNs()` returning 0 (the volume tick never submitted; `tickoff.diff`, built in worktree `goal-1796863935153-r7`, never committed). The branch holding this file: `goal/1796863935153/r7` at `v3.7.3-9-g2cf269a3c`, whose engine is `fe8b7a228` |
| Build | `build-release`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket`, target `kds_server`; A `sha256:2d83b9c1ffc3a292...` and B `sha256:eba15fa47ac2a860...` are goal run G1797033636885's binaries, reused; T `sha256:a09ab6b2572f111c...` |
| Arms | **A**: the base, config `KDS-v3.7.0-JA`. **B**: the patch at its defaults, the same config (`max_wal_size_mb = 4096`, `checkpoint_wal_percent = 25`: 1 GiB; `checkpoint_skip_log_percent` unset, each binary reading its own default). **T**: B with the tick off, C01 only |
| Method | **`DEV-ASIS`, the archive's method**: 120 s ramp-up + 600 s measured, three reps an arm (one rep an invocation, driver seeds 0 to 2 by group), no idle between cells and no probe gate, the harness's 2 s device probe recorded per rep. Arms crossed on one day: C01 `A B T / B T A / T A B`, C02 `A B / B A / A B`. The method's details below the operator's "the archive's method" are CLA's proposal, adopted under the goal run's auto gate |
| Harness | goal run G1797033636885's copy of `db-perf-archive`'s harness (the archive at `1edfe08`): `cores = 8`, `buffer_pool_frames = 131072`, `checkpoint_interval_ms = 15000`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `wal_sync_gap_us = 800`, templates `only-dlw` |
| Scenarios | C01: 10 warehouses, 16 terminals. C02: 1 warehouse, 16 terminals |
| Lock | every cell under `mlock measure`, the T build under `mlock build`; **0 s waited for the lock at every request** (`lockwait.txt`) |
| Date | 2026-12-12, 10:48 to 13:55 (KST) |
| Waits | the engine's `sys.wait_stats` deltas over the measured window, per transaction, from the harness's collector. **ASH sampling of the last cell: not executed** |
| Cut | Nothing of the plan was cut. Not in the plan and not run: `DEV-GATED` or `DEV-FIXED` cells, a rebuilt A or B, a second build of T |
| Suite | **not executed** in this run: no build input changed. Goal run G1797033636885 read 6,225 passed, 2 skipped, 0 failed at `fe8b7a228` |

Raw output and the scripts:
`bench/v3.7.3/archive/wal-ah-001-h2-v3.7.3-9-g2cf269a3c/`
(`checkpoint-runs/<case>-<arm>-<stamp>.txt` holds each cell's
`[checkpoint] run:` lines, `tables.md` every table, `runs.jsonl` what
they were made from, `stage.log` the harness's lines with each probe).
A stamp is the run directory's name in the host's zone (UTC-5):
`20261211-204834` is 2026-12-12 10:48 (KST).

## What was read

**H2 is not refuted at C01 or at C02 by the order's own condition, and
the runs over 15 s are neither the patch's nor the tick's.** The reading
shows no loss; it shows no gain either, because C01's spread is the
device's.

- **C01**: NOPM median 36,148 (A) against 39,780 (B), +10.0 %, with A's
  rep spread 12,298. No type's p99 median rises by more than A's rep
  spread for that type (the largest rise is delivery, +12.5 ms against a
  spread of 29.5 ms).
- **C02**: NOPM median 63,057 (A) against 65,492 (B), +3.9 %, with A's
  rep spread 4,942. Every type's p99 median is at or below A's.
- **Runs by volume: 0 of 600** over the fifteen cells. At the defaults
  the patch asks for nothing the clock did not.
- **Runs over 15 s, counting runs that straddle the window's edges**:
  C01 A 3 of 117 (19.3, 15.3, 16.2 s; one in every rep), B 1 of 120
  (20.4 s), T 2 of 118 (18.3 s the longest); C02 0 of 123 (A) and 0 of
  122 (B). A lost tick follows each one, and only those. The base holds
  more of them than the patch, and the build without the tick still
  holds two: **the tick is not their cause**.

## The cells

`p50` is new-order / payment; `p99` is new-order / payment /
order-status / delivery / stock-level, in ms. `Probe` is the harness's
syncs in 2 s before the cell.

| # | Case | Arm | Stamp | NOPM | Probe | p50 | p99 | Runs | By volume | Over 15 s | Longest run ms | Lost ticks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | C01 | A | 20261211-204834 | 47,011 | 25,637 | 4.2/1.1 | 87/53/63/93/52 | 39 | 0 | 1 | 19,292 | 1 |
| 2 | C01 | B | 20261211-210054 | 39,780 | 13,460 | 8.2/1.1 | 111/67/74/116/65 | 39 | 0 | 1 | 20,373 | 1 |
| 3 | C01 | T | 20261211-211317 | 35,074 | 2,915 | 12.6/1.7 | 116/70/72/127/61 | 40 | 0 | 0 | 14,915 | 0 |
| 4 | C01 | B | 20261211-212544 | 39,840 | 2,906 | 9.4/1.1 | 103/64/66/115/61 | 41 | 0 | 0 | 14,825 | 0 |
| 5 | C01 | T | 20261211-213815 | 34,389 | 3,802 | 12.7/1.8 | 107/64/67/111/64 | 40 | 0 | 0 | 14,169 | 0 |
| 6 | C01 | A | 20261211-215039 | 36,148 | 4,240 | 12.5/1.3 | 117/67/72/122/67 | 39 | 0 | 1 | 15,324 | 1 |
| 7 | C01 | T | 20261211-220305 | 34,572 | 10,766 | 12.7/1.7 | 107/64/72/113/63 | 38 | 0 | 2 | 18,263 | 2 |
| 8 | C01 | A | 20261211-221533 | 34,713 | 4,150 | 12.7/1.9 | 100/61/63/104/55 | 39 | 0 | 1 | 16,245 | 1 |
| 9 | C01 | B | 20261211-222757 | 34,049 | 3,023 | 12.7/1.9 | 104/63/67/116/59 | 40 | 0 | 0 | 13,831 | 0 |
| 10 | C02 | A | 20261211-224021 | 67,405 | 4,413 | 2.0/2.0 | 46/41/35/48/33 | 41 | 0 | 0 | 14,338 | 0 |
| 11 | C02 | B | 20261211-225250 | 64,396 | 4,514 | 2.0/2.0 | 44/40/32/46/32 | 41 | 0 | 0 | 14,213 | 0 |
| 12 | C02 | B | 20261211-230520 | 65,492 | 3,373 | 2.0/2.0 | 43/40/32/45/29 | 40 | 0 | 0 | 13,501 | 0 |
| 13 | C02 | A | 20261211-231748 | 62,463 | 5,047 | 2.1/2.0 | 45/41/33/46/33 | 41 | 0 | 0 | 13,855 | 0 |
| 14 | C02 | A | 20261211-233021 | 63,057 | 3,366 | 2.1/2.0 | 44/41/33/45/32 | 41 | 0 | 0 | 12,993 | 0 |
| 15 | C02 | B | 20261211-234248 | 67,971 | 4,567 | 2.0/2.0 | 42/39/29/43/28 | 41 | 0 | 0 | 13,241 | 0 |

p0 and p25 are not in the harness's collected output for these cells
(p50, p95, p99 and p99.9 are, in `runs.jsonl`): **not reported**.

## Per arm

| Case | Arm | NOPM by rep | Median | Rep spread | Against A's median |
|---|---|---|---|---|---|
| C01 | A | 47,011 / 36,148 / 34,713 | 36,148 | 12,298 | - |
| C01 | B | 39,780 / 39,840 / 34,049 | 39,780 | 5,791 | +3,632 (+10.0 %) |
| C01 | T | 35,074 / 34,389 / 34,572 | 34,572 | 685 | -1,576 (-4.4 %) |
| C02 | A | 67,405 / 62,463 / 63,057 | 63,057 | 4,942 | - |
| C02 | B | 64,396 / 65,492 / 67,971 | 65,492 | 3,575 | +2,435 (+3.9 %) |

p99 medians in ms, with B's change against A and A's rep spread in
brackets:

| Case | Type | A | B | Change [A's spread] | T |
|---|---|---|---|---|---|
| C01 | new-order | 100.3 | 104.5 | +4.2 [30.0] | 107.5 |
| C01 | payment | 61.4 | 64.0 | +2.6 [14.2] | 64.3 |
| C01 | order-status | 63.4 | 67.3 | +3.9 [9.8] | 71.9 |
| C01 | delivery | 103.6 | 116.1 | +12.5 [29.5] | 112.7 |
| C01 | stock-level | 55.0 | 61.0 | +6.1 [14.9] | 62.5 |
| C02 | new-order | 44.7 | 42.8 | -1.9 [2.1] | - |
| C02 | payment | 40.7 | 39.7 | -1.0 [0.2] | - |
| C02 | order-status | 33.3 | 31.8 | -1.5 [2.5] | - |
| C02 | delivery | 46.2 | 45.0 | -1.2 [2.5] | - |
| C02 | stock-level | 32.7 | 29.0 | -3.7 [1.6] | - |

p50 medians (new-order / payment, ms): C01 A 12.5 / 1.3, B 9.4 / 1.1,
T 12.7 / 1.7; C02 A 2.1 / 2.0, B 2.0 / 2.0. p99.9 per type and rep:
`tables.md`.

At C01 every p99 median of B is above A's, each inside A's spread. A's
spread is wide because its first rep ran on the one fresh device of the
day; set beside A's other two reps alone, B's delivery p99 (116.5,
114.5, 116.1) lies between them (122.0, 103.6).

## Waits

Microseconds a transaction over the measured window, the median of an
arm's three reps (every rep: `runs.jsonl`, `waits_us_per_tx`).

| Case | Arm | `commit.wal_flush` | `cpu.on_cpu` | `app.lock_wait` | `sysio.wal_write` | `io.page_read` | `sched.run_queue` | `sysio.checkpoint` | Server CPU us/tx |
|---|---|---|---|---|---|---|---|---|---|
| C01 | A | 11,707 | 406 | 12.6 | 122 | 92 | 56 | 48 | 556 |
| C01 | B | 10,549 | 404 | 12.7 | 133 | 95 | 54 | 51 | 547 |
| C01 | T | 12,179 | 401 | 12.4 | 143 | 108 | 56 | 54 | 554 |
| C02 | A | 6,156 | 343 | 365 | 34 | - | 28 | 8.4 | 468 |
| C02 | B | 5,898 | 344 | 373 | 32 | - | 28 | 8.3 | 471 |

The commit's wait for the log's flush is 94 to 96 % of a C01
transaction's time and it tracks NOPM cell by cell (8,785 us at 47,011;
12,425 us at 34,049). Server CPU a transaction does not separate the
arms (529 to 562 us at C01, 458 to 475 us at C02).

## Insight

- **C01 on this drive reads the drive.** The probe fell 25,637 to
  13,460 to 2,915 syncs in 2 s over the first three back-to-back cells
  and stayed between 2,900 and 10,800 for the remaining twelve. The one
  cell above 40,000 NOPM is the one that started on a rested device.
  From the third cell on, C01 reads 34,049 to 39,840 whatever the arm.
  The probe before a cell does not order the cells after that (cell 4
  read 39,840 at a probe of 2,906; cell 7 read 34,572 at 10,766).
- **The archive's method, with no idle, measures a position effect at
  C01.** The first cell of a day is not comparable with the others;
  crossing the arms does not remove it with three reps, it only puts it
  in one arm (here A, which the reading therefore favours, and B still
  did not fall below it).
- **C02 is steadier** (62,463 to 67,971 over six cells, probes 3,366 to
  5,047 throughout): it ran wholly on the slowed device, so its A/B is
  the cleaner one, and it shows B at or above A in NOPM and below A in
  every p99.
- **A run over 15 s is the base's behaviour** at C01 with
  `checkpoint_spread_percent = 90`: 3 of A's 117 runs. It is absent at
  C02 in both arms.
- **T reads below B at C01 (34,572 against 39,780) and that is not
  explained.** T is the same source less the tick, built in another
  tree; its three cells sat at positions 3, 5 and 7, all on the slowed
  device, where A and B also read 34,049 to 36,148 in three of five
  cells. T was built to count overruns and is not a NOPM control;
  nothing is claimed from its NOPM.

## Delta against this engine's previous numbers

- Goal run G1797033636885's cells
  (`results-wal-ah-001-s3-v3.7.3-6-gfe8b7a228.md`) are 60 s + 180 s with
  a 90 s idle: another method, **not set beside these**.
- The archive's own KDS cases at `1edfe08` were taken on other days and
  device states under the same nominal method; the goal's reference,
  PostgreSQL + 40 % on `DBC01-PGS-17.12-AA` (mean 76,952), is NOPM
  107,733. The medians here are 36,148 (A) and 39,780 (B): the goal's
  C01 figure is not reached, and this run changes nothing in the engine.

## Not verified

- Whether B's +10.0 % at C01 is anything but position: not separable
  with three reps on this device.
- Why T reads below B.
- Durability or behaviour under a threshold that asks: outside this
  run; S3's file holds one cell each.
- The same A/B on a held device (`DEV-FIXED`) or a gated one
  (`DEV-GATED`): not executed.
