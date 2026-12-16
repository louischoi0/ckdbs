# WAL-AH-001-S3 - `max_wal_size_mb` and the volume ask at C01 and C02

## Stamp

| | |
|---|---|
| Commit measured | Binary **B**: `fe8b7a228` (`v3.7.3-6-gfe8b7a228`), worktree `goal-1796863935153-r6` - WAL-AH-001 S1 and S2. Binary **A**: `f76f3c381` (`v3.7.3-4-gf76f3c381`), the branch's base, `dev` |
| Build | `build-release`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket`, target `kds_server`; A `sha256:2d83b9c1ffc3a292...`, B `sha256:eba15fa47ac2a860...` |
| Arms | **A**: the base binary, config `KDS-v3.7.0-JA`. **B**: the patch at its defaults, the same config (`max_wal_size_mb = 4096`, `checkpoint_wal_percent = 25`: a threshold of 1 GiB; `checkpoint_skip_log_percent` unset in the config, so A reads 20 % of a segment, 12.8 MiB, and B 1 % of the threshold, 10.24 MiB). **C**: the patch with config `KDS-v3.7.0-JB` = JA and `max_wal_size_mb = 1024`, `checkpoint_wal_percent = 1`: a threshold of 10.24 MiB, half a second of log at these cells, so a run is due as soon as the last one published |
| Method | The host's NVMe as it is after **90 s of idle following the base's restore** (the harness's `--idle 90`), the harness's 2 s probe recorded per cell and not gated on: `DEV-ASIS` with an idle, **adopted under the goal run's auto gate** (no operator answered; WAL-AH-001-Q10). **60 s ramp-up + 180 s measured, one rep a cell** - not the archive's 120 s + 600 s and three reps, and not set beside its cases |
| Harness | goal run G1796951689472's copy of `db-perf-archive`'s harness (the archive at `1edfe08`), config `KDS-v3.7.0-JA` as that run's less `checkpoint_skip_log_percent`: `cores = 8`, `buffer_pool_frames = 131072`, `checkpoint_interval_ms = 15000`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `wal_sync_gap_us = 800`, templates `only-dlw`. Each cell's `kds.conf` is in its raw directory |
| Scenarios | C01: 10 warehouses, 16 terminals. C02: 1 warehouse, 16 terminals |
| Lock | every cell under `mlock measure`, every build and the suite under `mlock build`; **no wait for the lock** (0 s a request, `lockwait.txt`) |
| Date | 2026-12-12, 09:25 to 10:00 (KST) for the first six cells; 10:18 to 10:30 (KST) for the second C01 pair |
| Waits | the engine's `sys.wait_stats` deltas over the measured window, read by the harness's collector at the window's two ends. **ASH sampling of the last cell: not executed** |
| Cut | The stage's 25 minutes were passed (the cells alone ran 47 minutes), on the goal run's own limit, not the operator's lift. **Cut**: C02's second pair, a second cell of arm C, `cores = 1` and `cores = 2`, an idle and a trickle cell on the server (H3 rests on the unit cells), the archive's method |

Raw output and the scripts:
`bench/v3.7.3/archive/wal-ah-001-s3-v3.7.3-6-gfe8b7a228/` (`raw/<cell>/checkpoint-runs.log`
holds each cell's `[checkpoint] run:` lines, `tables.md` every table,
`runs.jsonl` what they were made from). A column head is
`<scenario> <arm> <start>`, the start being the run directory's name in
the host's zone (UTC-5): `192533` is 09:25 (KST).

## What was read

**At the defaults no run is asked for by volume at either cell, and the
patch's cells read below the base's in all three pairs, by less than
one binary's own span on this device: H2 is not established. At a
threshold that asks, the runs' starts move from 15.0 s apart to 13.1 s
and no further: under the clock's spread a threshold cannot bring two
runs closer than a run's length.**

- **H2 at the defaults: no run by volume, as §1.3 of the order
  predicted.** 0 of 33 runs overlapping the B windows were asked for
  by volume; the log since the newest mark at a run's entry is at most
  193 MiB at C01 and 84 MiB at C02 against the 1 GiB threshold. What
  differs from the base at the defaults is the tick (two relaxed loads a
  core every 937.5 ms) and the idle base (10.24 MiB for 12.8).
- **H2's bar is not readable by this method.** NOPM, pair by pair:
  C01 pair 1 (A then B) 49,070 against **38,326** (-21.9 %);
  C01 pair 2 (B then A) 49,687 against **44,784** (-9.9 %; probes 15,355 and 27,321 syncs in 2 s, within-cell ratios 0.822 and 0.705);
  C02 (B then A) 80,731 against **70,896** (-12.2 %). The same binary B
  reads 38,326 to 53,811 at C01 and 70,896 to 99,934 at C02 across its
  cells of one hour (arm C differs from B by two settings, not by code),
  so a cell-to-cell difference of this size is inside one binary's span.
  What does not move with the device does not separate the arms either:
  the window's commits over the rate outside a run read 0.567 (A) and
  0.706 (B) at C01 pair 1 and 0.712 (A) and 0.736 (B) at C02; server CPU
  a transaction 533 and 541 us at C01, 444 and 442 at C02. In C01's second pair the ratio favours the base (0.822 against 0.705), in the first the patch (0.567 against 0.706): it does not settle the sign either. **The sign is the same in three pairs of three (-9.9 to -21.9 %)
  and no mechanism for it was found: no run differs, and arm C, the same
  binary, read above the base in its two cells. No gain is claimed, and
  no-loss is not shown: H2 stays open until the archive's method reads
  it.**
- **At a threshold that asks (arm C), 12 of 13 runs at C01 and 14 of 14
  at C02 were asked for by volume**, each by the core in turn, all eight
  cores rotating. The start-to-start gap is 13.13 s at the median at both
  cells against 15.00 s; a run's wall time is unchanged (12.2 to 12.4 s
  at the median in every arm). The cells read 53,811 NOPM at C01 (A
  49,070; the probe read 25,676 syncs against A's 11,038, so the device
  favoured C) and **99,934 at C02 (A 80,731, +23.8 %, on probes of 11,075
  and 11,995)** with every type's p99 at or below A's. One cell each:
  **not claimed as a gain** - B, the same binary, read 70,896 at C02
  twelve minutes earlier.
- **H1, as the order's §6 states it, holds and bounds little.** The log
  between two consecutive runs' begin records reads 79 to 515 MiB at C01
  and 248 to 429 MiB at C02 under a 10.24 MiB threshold: the bound is the
  threshold, one tick's appends and **a run's length of appends**, and
  the last term is the whole of it. A run asked for by volume is paced
  over the clock's spread (Q6 (b)); an ask that finds it in flight waits.
  The 1.9 s the threshold removes is the gap between a run's end and the
  clock's next tick.
- **A clock's run can follow a volume run at once.** At C01 arm C core
  7's run was entered by the clock 0.01 s after core 6's volume run
  ended, with 0.2 MiB since the newest mark: the idle test reads the
  asking core's own mark (1.4 GiB old there), and the spacing covers only
  half a period after an entry. The order's §6 says the idle test skips
  that tick; at `cores` above 1 it does not (KG-540).
- **Runs over 15 s and lost ticks, every run overlapping a window
  counted**: C01 C one run of 24.1 s that straddles the window's start
  (-6.3 s to 17.9 s; parked on the log 7.7 s, on its pace 2.7 s, the rest
  unaccounted by the run line) and one start gap of 25.3 s; C01 B (pair
  1) one run of 16.2 s straddling the start and one gap of 23.3 s; C01 B (pair 2) **two runs over 15 s (15.3 s at most) and two
  start gaps of 30.0 s inside the window**; C01 A none over 15 s in
  either cell (13.8 s and 13.5 s at most), no lost tick; C02 none in any arm. **Every overrun and lost tick of this run is in a cell of the
  patched binary (4 runs, 4 gaps in three C01 cells) and none in the
  base's two**: with the NOPM sign above, a signal against the patch at
  C01 that this method cannot confirm or clear, and for which no
  mechanism was found (no run is asked for by volume at the defaults).
  The 24.1 s run is
  the patch's at a threshold that asks, one occurrence; the base's own
  class of it is recorded (an 18.4 s run in each arm of goal run 5's
  cells), and this method does not attribute it.
- **The log kept is not bounded by the threshold**: at a run's entry the
  log since the oldest core's mark reads 1.6 to 2.3 GiB in every arm that
  reports it, arm C included.
- **H4**: the check takes no latch `[source-read]`
  (`CheckpointGate::VolumeDue`: relaxed loads). CPU a transaction: C01
  523 (C), 533 (A), 541 (B) us; C02 472 (C), 444 (A), 442 (B). C02 arm
  C's 472 is +6 % beside 9 deadlock aborts (A 0) and 420 us of lock wait
  a transaction (A 381) at 24 % more throughput; one cell.
- **H3 was not read on the server.** It rests on the gate's unit cells
  (`CheckpointGateIdleTest`, `CheckpointTaskTest`) and the simulator's
  crash cell, green at `fe8b7a228`.

## The cells

| cell | arm | start (UTC-5) | probe syncs/2 s | TPS | NOPM | CPU us/tx | wal_flush us/tx | lock us/tx | dev write ms | aborts | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| DBC01 | C | 20261211-192533 | 25676 | 1987 | 53811 | 523 | 7599.8 | 13.7 | 24.07 | 0 | 0 | True |
| DBC01 | A | 20261211-193118 | 11038 | 1813 | 49070 | 533 | 8345.3 | 14.7 | 18.83 | 0 | 0 | True |
| DBC01 | B | 20261211-193708 | 14090 | 1416 | 38326 | 541 | 10931.3 | 11.7 | 27.45 | 0 | 0 | True |
| DBC02 | B | 20261211-194309 | 12063 | 2627 | 70896 | 442 | 5373.9 | 371.2 | 12.89 | 2 | 0 | True |
| DBC02 | A | 20261211-194856 | 11995 | 2993 | 80731 | 444 | 4590.9 | 381.3 | 12.2 | 6 | 0 | True |
| DBC02 | C | 20261211-195442 | 11075 | 3704 | 99934 | 472 | 3461.0 | 420.0 | 8.66 | 15 | 0 | True |
| DBC01 | B | 20261211-201812 | 27321 | 1656 | 44784 | 534 | 9134.5 | 11.8 | 28.12 | 0 | 0 | True |
| DBC01 | A | 20261211-202401 | 15355 | 1836 | 49687 | 539 | 8185.3 | 15.7 | 18.41 | 0 | 0 | True |

| cell | arm | start | type | p50 ms | p90 ms | p99 ms | p99.9 ms |
|---|---|---|---|---|---|---|---|
| DBC01 | C | 192533 | new_order | 2.78 | 19.31 | 91.9 | 554 |
| DBC01 | C | 192533 | payment | 1.03 | 14.69 | 56.0 | 334 |
| DBC01 | C | 192533 | order_status | 1.03 | 14.61 | 56.9 | 288 |
| DBC01 | C | 192533 | delivery | 3.65 | 25.23 | 98.5 | 559 |
| DBC01 | C | 192533 | stock_level | 1.02 | 14.35 | 46.4 | 334 |
| DBC01 | A | 193118 | new_order | 2.92 | 22.55 | 88.7 | 664 |
| DBC01 | A | 193118 | payment | 1.03 | 14.87 | 54.4 | 455 |
| DBC01 | A | 193118 | order_status | 1.03 | 14.69 | 62.0 | 538 |
| DBC01 | A | 193118 | delivery | 3.95 | 29.39 | 97.3 | 673 |
| DBC01 | A | 193118 | stock_level | 1.02 | 14.49 | 49.8 | 531 |
| DBC01 | B | 193708 | new_order | 3.91 | 32.22 | 122.0 | 1321 |
| DBC01 | B | 193708 | payment | 1.05 | 16.61 | 71.4 | 549 |
| DBC01 | B | 193708 | order_status | 1.05 | 16.77 | 73.3 | 1223 |
| DBC01 | B | 193708 | delivery | 6.81 | 35.62 | 142.3 | 1396 |
| DBC01 | B | 193708 | stock_level | 1.04 | 16.27 | 60.6 | 277 |
| DBC02 | B | 194309 | new_order | 1.99 | 15.97 | 41.5 | 246 |
| DBC02 | B | 194309 | payment | 1.95 | 15.87 | 38.9 | 345 |
| DBC02 | B | 194309 | order_status | 1.00 | 14.10 | 27.4 | 215 |
| DBC02 | B | 194309 | delivery | 2.03 | 16.40 | 43.2 | 206 |
| DBC02 | B | 194309 | stock_level | 0.99 | 14.03 | 27.5 | 80 |
| DBC02 | A | 194856 | new_order | 1.99 | 15.44 | 38.4 | 197 |
| DBC02 | A | 194856 | payment | 1.95 | 15.34 | 37.4 | 337 |
| DBC02 | A | 194856 | order_status | 1.00 | 13.00 | 25.6 | 64 |
| DBC02 | A | 194856 | delivery | 2.02 | 15.71 | 39.0 | 132 |
| DBC02 | A | 194856 | stock_level | 0.99 | 5.22 | 24.8 | 52 |
| DBC02 | C | 195442 | new_order | 1.97 | 14.71 | 35.2 | 127 |
| DBC02 | C | 195442 | payment | 1.93 | 14.22 | 34.6 | 108 |
| DBC02 | C | 195442 | order_status | 1.00 | 3.18 | 21.7 | 57 |
| DBC02 | C | 195442 | delivery | 2.00 | 15.14 | 35.4 | 164 |
| DBC02 | C | 195442 | stock_level | 0.99 | 3.09 | 22.5 | 56 |
| DBC01 | B | 201812 | new_order | 3.08 | 19.44 | 112.9 | 710 |
| DBC01 | B | 201812 | payment | 1.05 | 15.21 | 67.9 | 543 |
| DBC01 | B | 201812 | order_status | 1.04 | 15.38 | 68.6 | 508 |
| DBC01 | B | 201812 | delivery | 5.00 | 23.20 | 117.4 | 841 |
| DBC01 | B | 201812 | stock_level | 1.03 | 14.67 | 63.4 | 553 |
| DBC01 | A | 202401 | new_order | 2.90 | 21.30 | 94.7 | 587 |
| DBC01 | A | 202401 | payment | 1.04 | 15.04 | 57.9 | 506 |
| DBC01 | A | 202401 | order_status | 1.03 | 15.10 | 60.1 | 443 |
| DBC01 | A | 202401 | delivery | 4.01 | 25.40 | 104.6 | 783 |
| DBC01 | A | 202401 | stock_level | 1.02 | 14.44 | 52.3 | 228 |

| | DBC01 C 192533 | DBC01 A 193118 | DBC01 B 193708 | DBC02 B 194309 | DBC02 A 194856 | DBC02 C 195442 | DBC01 B 201812 | DBC01 A 202401 |
|---|---|---|---|---|---|---|---|---|
| runs in window | 12 | 11 | 10 | 11 | 11 | 13 | 9 | 11 |
| runs started | 12 | 11 | 10 | 11 | 11 | 13 | 9 | 11 |
| lost ticks, runs started in window | 0 | 0 | 1 | 0 | 0 | 0 | 2 | 0 |
| runs over 13.5 s | 0 | 1 | 0 | 0 | 0 | 0 | 3 | 0 |
| runs over 15 s | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 |
| run wall ms min/p50/p90/max | 12165 / 12354 / 12417 / 13169 | 12180 / 12402 / 13351 / 13795 | 12175 / 12245 / 12600 / 13457 | 12142 / 12167 / 13172 / 13460 | 12145 / 12162 / 12195 / 12444 | 12126 / 12160 / 12917 / 13139 | 12165 / 12281 / 15026 / 15268 | 12160 / 12318 / 13396 / 13495 |
| snapshot pages p50 | 48761 | 43613 | 39068 | 20405 | 22921 | 21960 | 49562 | 48415 |
| publish_pages p50/max | 2 / 12 | 3 / 22 | 0 / 19 | 1 / 4 | 1 / 7 | 2 / 7 | 3 / 25 | 0 / 11 |
| publish_left p50 | 45286 | 34473 | 31658 | 17446 | 18058 | 20212 | 33344 | 31887 |
| pace park % of run | 66.6 | 53.7 | 53.6 | 82.7 | 79.5 | 88.0 | 72.4 | 63.7 |
| log park % of run | 24.0 | 39.6 | 29.6 | 13.3 | 18.3 | 9.5 | 22.3 | 26.2 |
| gate parks p50 | 86 | 100 | 96 | 74 | 70 | 58 | 107 | 90 |
| ms a log park | 29.96 | 41.46 | 42.95 | 26.29 | 21.42 | 18.31 | 42.14 | 37.31 |
| data park ms p50/max | 14 / 297 | 15 / 103 | 13 / 24 | 4 / 15 | 3 / 17 | 2 / 18 | 13 / 2434 | 14 / 95 |
| log sync beside data ms | 9.02 | 9.8 | 12.46 | 6.02 | 4.86 | 3.43 | 12.32 | 8.68 |
| log syncs beside data a run | 923 | 955 | 759 | 972 | 1164 | 1405 | 828 | 1058 |
| commit sync ms in run | 7.95 | 10.28 | 12.69 | 5.95 | 5.14 | 3.54 | 12.04 | 9.39 |
| window inside a run % | 92.3 | 84.0 | 77.7 | 82.1 | 80.5 | 92.0 | 71.7 | 82.9 |
| commits/s in run | 1907 | 1521 | 1238 | 2405 | 2715 | 3577 | 1310 | 1668 |
| commits/s outside | 2869 | 3019 | 1863 | 3525 | 4148 | 4696 | 2237 | 2094 |
| commits/s window | 1876 | 1712 | 1316 | 2594 | 2954 | 3661 | 1577 | 1722 |

| every run overlapping the window | DBC01 C 192533 | DBC01 A 193118 | DBC01 B 193708 | DBC02 B 194309 | DBC02 A 194856 | DBC02 C 195442 | DBC01 B 201812 | DBC01 A 202401 |
|---|---|---|---|---|---|---|---|---|
| runs overlapping the window | 13 | 12 | 11 | 12 | 12 | 14 | 10 | 12 |
| completed | 13 | 12 | 11 | 12 | 12 | 14 | 10 | 12 |
| asked for by volume | 12 | 0 | 0 | 0 | 0 | 14 | 0 | 0 |
| run wall ms max | 24116 | 13795 | 16181 | 13460 | 12444 | 13139 | 15268 | 13495 |
| runs over 13.5 s | 1 | 1 | 1 | 0 | 0 | 0 | 3 | 0 |
| runs over 15 s | 1 | 0 | 1 | 0 | 0 | 0 | 2 | 0 |
| lost ticks (start gap over 22.5 s) | 1 | 0 | 1 | 0 | 0 | 0 | 2 | 0 |
| start to start s min/p50/max | 12.19 / 13.13 / 25.31 | 15.0 / 15.0 / 15.0 | 15.0 / 15.0 / 23.33 | 15.0 / 15.0 / 15.0 | 15.0 / 15.0 / 15.0 | 13.12 / 13.13 / 14.06 | 15.0 / 15.0 / 30.0 | 14.63 / 15.0 / 15.37 |
| end to next start s min/p50/max | 0.0 / 0.78 / 1.2 | 1.21 / 2.6 / 2.82 | 1.54 / 2.73 / 11.11 | 1.54 / 2.83 / 2.84 | 2.56 / 2.83 / 2.86 | 0.57 / 0.97 / 1.88 | 0.92 / 2.75 / 14.97 | 1.51 / 2.64 / 2.98 |
| log since newest mark at entry, MiB p50/max | 29.2 / 49.2 | 0.0 / 0.0 | 57.6 / 193.4 | 49.9 / 83.5 | 0.0 / 0.0 | 31.1 / 43.4 | 107.4 / 281.5 | 0.0 / 0.0 |
| log since oldest mark at entry, MiB p50/max | 1833.6 / 2254.4 | 0.0 / 0.0 | 1675.9 / 2060.7 | 1621.2 / 1852.4 | 0.0 / 0.0 | 2024.8 / 2291.0 | 2316.9 / 2762.4 | 0.0 / 0.0 |
| cores that ran | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 | 0 / 1 / 2 / 3 / 4 / 5 / 6 / 7 |

| wait, us a transaction | DBC01 C 192533 | DBC01 A 193118 | DBC01 B 193708 | DBC02 B 194309 | DBC02 A 194856 | DBC02 C 195442 | DBC01 B 201812 | DBC01 A 202401 |
|---|---|---|---|---|---|---|---|---|
| app.lock_wait | 13.7 | 14.7 | 11.7 | 371.2 | 381.3 | 420.0 | 11.8 | 15.7 |
| commit.wal_flush | 7599.8 | 8345.3 | 10931.3 | 5373.9 | 4590.9 | 3461.0 | 9134.5 | 8185.3 |
| cpu.on_cpu | 413.1 | 416.4 | 389.7 | 332.5 | 333.7 | 329.2 | 398.6 | 426.4 |
| io.page_read | 96.5 | 113.4 | 172.3 | - | - | - | 85.1 | 112.5 |
| io.var_heap_read | 24.5 | 18.4 | 25.0 | - | - | - | 15.5 | 18.6 |
| sched.run_queue | 63.8 | 64.4 | 55.2 | 27.0 | 27.5 | 32.4 | 47.0 | 63.4 |
| sysio.checkpoint | 79.1 | 54.0 | 83.3 | 6.9 | 6.0 | 6.0 | 56.2 | 49.0 |
| sysio.wal_write | 106.3 | 151.6 | 172.1 | 52.4 | 35.6 | 22.5 | 132.9 | 126.3 |
| w3 sync wait, us a commit | 2771.4 | 2993.4 | 3800.1 | 2237.9 | 2083.2 | 1604.0 | 3349.8 | 3036.6 |
| w4 sync, us a commit | 4674.0 | 5084.9 | 6620.2 | 3160.1 | 2519.8 | 1830.4 | 5883.6 | 5100.5 |
| log KB a commit | 11.18 | 11.56 | 12.12 | 6.58 | 6.48 | 6.27 | 11.19 | 11.35 |
| log MB | 4000 | 3773 | 3090 | 3111 | 3488 | 4182 | 3335 | 3752 |
| page image MB | 296 | 221 | 260 | 116 | 109 | 118 | 207 | 270 |
| device MiB/s written | 57.6 | 56.4 | 46.9 | 37.3 | 42.2 | 48.4 | 51.6 | 58.9 |

## Insight

`max_wal_size_mb` as built is a statement and a trigger, not a bound, and
at this engine's default cadence the trigger has almost nothing to pull:
a paced run already fills 12.2 s of the 15 s period, so the only room a
volume ask has is the 2.8 s between a run's end and the next tick. The
two quantities an operator would expect a log size to govern - the log on
disk and the log a crash replays - are set by the fold over eight cores'
marks (1.6 to 2.3 GiB here) and by the run's own length, neither of which
the threshold reaches. Making the setting govern them is Q2 (b) or a run
that advances every core's contribution, and Q6 (a) for the line; both
are outside what S1 and S2 built.

## Delta against this engine's previous numbers

Goal run 5's cells of the same method and config at `e49dd66b2`
(`bench/v3.7.2/results-goal-g1796951689472-steps-share-v3.7.2-6-ge49dd66b2.md`):
C01 54,965 and 51,200 NOPM, C02 83,409 and 113,463. This file's base
cells (the same engine code plus documents) read 49,070 at C01 and 80,731
at C02: inside that run's span at C02, 4 % under its lower cell at C01.
PostgreSQL's `DBC01-PGS-17.12-AA` (76,952 NOPM mean, the archive at
`1edfe08`) is a 600 s method and is not set beside these cells.
