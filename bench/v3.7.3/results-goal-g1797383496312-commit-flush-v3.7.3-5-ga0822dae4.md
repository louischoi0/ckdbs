# Goal run G1797383496312 - where a C01 commit waits for the log, and the sync gap ended by its commits - C01, C02, C04

## Stamp

| | |
|---|---|
| Commit measured | Binary **G**: `a0822dae4` (`v3.7.3-5-ga0822dae4`), worktree `goal-1796863935153-r8` - the gap's early end. Binary **A**: `f76f3c381` (`v3.7.3-4-gf76f3c381`), the commit before it, `dev` when the run opened. Binary **F**: A with `direct-applied.patch` (`wal_log_write = direct`, parked by goal run G1796875733972), never committed |
| Build | `build-release`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket`, target `kds_server`; A `sha256:2d83b9c1ffc3a292...` (goal run G1797033636885's binary, reused), F `sha256:766f67dd8725faa7...`, G `sha256:91d5a3f084fcd1b6...` |
| Method | **`DEV-ASIS` with an idle**: the host's NVMe, 15 to 45 s of idle after the base's restore (per group below), the harness's 2 s probe recorded and not gated on; one rep a cell, arms crossed. The idle and the cell lengths are CLA's choice under the auto gate. **C01 was read at 120 s + 600 s as the run's instruction asks; C02 at 120 s + 300 s and C04 at 30 s + 60 s, cut for the time budget.** The day's first cell (the traced census cell, 80,363 NOPM) is discarded as a rate |
| Harness | goal run G1797033636885's copy of `db-perf-archive`'s harness; `cores = 8`, `buffer_pool_frames = 131072`, `checkpoint_interval_ms = 15000`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `wal_sync_gap_us = 800`, templates `only-dlw` (`configs.txt`) |
| Scenarios | C01: 10 warehouses, 16 terminals. C02: 1 warehouse, 16 terminals. C04: 10 warehouses, 1 terminal |
| Lock | every cell under `mlock measure`, every build, the suite and the kill check under `mlock build`; waits 0 to 115 s but for the kill check's 774 s behind this run's own cell (`lockwait.txt`). Cell P4's harness logged "host did not go quiet in 60 s; measuring anyway" |
| Date | 2026-12-16, 10:13 to 14:26 (KST). A cell's start below is the host's zone (UTC-5): `20261215-223442` is 12:34 (KST) |
| Waits | `sys.wait_stats` and `sys.commit_wait_spans` deltas over the window, us a transaction. **ASH sampling of the last cell: not executed** |
| Suite | at `a0822dae4`'s tree, the hook's range (`-LE bs-nightly`): 0 failed of 6,221, 2 skipped, 2 disabled |

Raw output and scripts:
`bench/v3.7.3/archive/goal-g1797383496312-commit-flush-v3.7.3-5-ga0822dae4/`.

## What was read

**A C01 commit waits for long syncs of the device, not for the engine's
hand-offs, and no lever read here shortens them. Ending the gap once its
commits are back takes nothing off C01 or C02 and about doubles C04.**

- **C04, one terminal** (A G G A): 20,462 / **44,440 / 47,292** / 26,596
  NOPM. Both G cells are above both base cells, by 67 % from the nearer
  one and **+95 % on the means** (45,866 against 23,529). Payment p50 is
  0.2 ms against 1.0, the flush wait 295 and 248 us a transaction against
  1,008 and 679. The first base cell began on a probe of 10,885; the
  second, on 26,496, is the fair neighbour.
- **C01** (A G G A): 101,970 / 101,037 / 108,140 / 97,226. Means 104,589
  against 99,598, +5.0 %, inside the base's own range over the day's four
  long cells (97,226 to 121,999). **No gain is claimed and no loss is
  shown**: every p99 is at or below the higher base cell's and the means of
  p99.9 differ by less than the base's spread.
- **C02** (A G G A): 140,179 / 134,294 / 139,672 / 125,074. Means 136,983
  against 132,627, +3.3 %, inside the base's spread of 15,105. New-order
  p99 25.6 and 25.3 ms inside the base's 23.0 to 27.9. Order-status p99.9
  is 44.8 ms in one G cell against 33.3 and 39.1, its mean +3.5 ms against
  a base spread of 5.8. **No regression is shown and no gain claimed.** The
  closing base cell was run twice: its first attempt was discarded by the
  harness for another session's server writing 261 MiB, so that pair is the
  weaker one.
- **Against PostgreSQL**: one cell of `DBC01-PGS-17.12-AD` (the archive's
  config, one rep, 120 s + 300 s where the engine's cells ran 600) right
  after the last C02 cell: **133,875 NOPM**, new-order p50 1.8 and p99
  44.8 ms. The engine's C01 cells of this method read 97,226 to 121,999
  on A and 101,037 and 108,140 on G: **G's mean is 22 % below it. The
  goal, 187,425 at this reading, is not reached.** The goal figure in use
  until now, 107,733, came from archive cells of 62,573 to 92,162 NOPM for
  PostgreSQL at C01; it is not comparable with cells of this day, on which
  the drive served both engines faster. One cell of another length decides
  no ratio to the percent.

## The census: what a C01 commit waits for

One C01 cell of 120 s + 600 s with the log writer's and the data syncs'
calls traced (`iotrace.c`, an `LD_PRELOAD` shim; `long-A`), the seconds 300
to 420 (`census/`). What the log writer is doing, as a share of the wall
clock:

| Doing | Share | A second | Beside a data-file `fdatasync` |
|---|---|---|---|
| The sync gap and idle | 33.0 % | - | - |
| A sync under 0.5 ms | 6.0 % | 349.2 | 6 % (under 2 ms) |
| 0.5 to 2 ms | 1.9 % | 19.1 | |
| 2 to 8 ms | 3.3 % | 10.3 | 30 % |
| 8 to 16.5 ms | 12.8 % | 9.9 | 33 % |
| 16.5 to 50 ms | 13.7 % | 4.7 | 96 % |
| 50 ms and over | 29.3 % | 2.5 | 98 % |

- A transaction waits about 2,900 us: 1,252 us behind a sync or a gap
  before its own (`w3`) and 1,644 us in its own sync (`w4`). The drain and
  the wake are not where it goes (`w5_resume` 38 us).
- 3.8 % of the syncs begin beside a data-file sync and hold 65.7 % of the
  sync time, 28.9 ms on the mean against 0.60.
- A segment body's build covers 2.5 % of the wall; it matters in the
  warm-up (83 % of the time at 50 ms and over) and little in the window.

## The levers tried

1. **The overlap with the data file's sync removed** (`v6`, `v4`, `v3`):
   `checkpoint_backlog = writeback`, `wal_log_write = direct`, and both.
   Both together take `w4` beside a data sync from 960 us a transaction to
   19 and 7; `w4` whole reads 1,738 and 1,930 us against the base's 1,639
   between them, and NOPM 118,068 and 109,734 against 121,754. **Refuted**:
   the long syncs are beside the data sync and are not ended by removing
   it. That the drive's handling of the bytes written sets them is an
   inference; the block layer was not traced.
2. **XFS reflink off, or a 64 MiB copy-on-write extent** for the copied
   base volume: 149,277 and 133,241 against 135,855, one cell each, a rig
   property and not the engine's. Not taken.
3. **`wal_sync_gap_us = 400`**: 117,589 and 125,267 NOPM between base
   cells of 116,638 and 101,970, payment p50 0.6 ms against 1.0. Both are
   above both of the base cells beside them and the first is inside the four long
   base cells' range of 97,226 to 121,999. **Not settled, no gain
   claimed**; C02 was not read at 400. The default of 800 is the
   operator's word of 2026-12-10 and stands.
4. **The gap ended by its commits** (`a0822dae4`), below.

## The gap ended by its commits

The gap waited for the clock alone. It now also ends when as many commits
have parked since the last sync took its target as stood unanswered when
that sync ended; 800 us stays the bound.

| Cell | Start | s | Probe | NOPM | Flush wait | `w3` | `w4` | `w4` beside data | p50 | p99 | p99.9 | Aborts | Failed | Checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| M1-C4-A | 20261215-225039 | 30+60 | 10,885 | 20,462 | 1008.0 | 488.0 | 675.7 | 150.2 | 1.0 / 1.0 / 0.1 / 2.2 / 0.2 | 13.3 / 13.4 / 1.0 / 15.5 / 1.0 | 24.2 / 24.3 / 1.9 / 44.9 / 2.8 | 0 | 0 | ok |
| M2-C4-G | 20261215-225239 | 30+60 | 25,859 | 44,440 | 294.8 | 37.7 | 240.7 | 54.2 | 0.7 / 0.2 / 0.1 / 1.3 / 0.2 | 4.1 / 3.4 / 0.5 / 14.6 / 0.4 | 17.1 / 15.9 / 1.1 / 18.6 / 1.0 | 0 | 0 | ok |
| M3-C4-G | 20261215-225435 | 30+60 | 26,168 | 47,292 | 248.3 | 33.1 | 193.6 | 40.3 | 0.7 / 0.2 / 0.1 / 1.3 / 0.2 | 3.4 / 1.7 / 0.5 / 12.1 / 0.4 | 13.6 / 12.1 / 1.0 / 18.2 / 0.8 | 0 | 0 | ok |
| M4-C4-A | 20261215-225632 | 30+60 | 26,496 | 26,596 | 678.9 | 467.0 | 267.0 | 46.7 | 1.0 / 1.0 / 0.1 / 2.1 / 0.2 | 4.1 / 3.0 / 1.0 / 12.6 / 1.0 | 13.8 / 13.4 / 1.1 / 15.2 / 1.2 | 0 | 0 | ok |
| L4-C1-JA | 20261215-223442 | 120+600 | 27,691 | 101,970 | 3655.7 | 1489.7 | 2140.2 | 1497.1 | 2.0 / 1.0 / 1.0 / 2.1 / 1.0 | 65.4 / 34.8 / 35.7 / 67.6 / 34.6 | 191.4 / 122.7 / 135.6 / 214.1 / 113.6 | 0 | 0 | ok |
| N1-C1-G | 20261215-230024 | 120+600 | 26,592 | 101,037 | 3645.3 | 1496.8 | 2135.4 | 1507.1 | 2.0 / 1.0 / 1.0 / 2.5 / 1.0 | 63.7 / 34.9 / 36.9 / 67.5 / 34.4 | 192.7 / 119.3 / 128.1 / 181.7 / 110.5 | 0 | 0 | ok |
| N2-C1-G | 20261215-231316 | 120+600 | 15,695 | 108,140 | 3341.3 | 1396.8 | 1937.8 | 1341.7 | 2.0 / 1.0 / 1.0 / 2.4 / 1.0 | 55.9 / 32.1 / 33.5 / 59.5 / 31.6 | 209.2 / 124.2 / 135.3 / 223.5 / 119.1 | 7 | 1 | ok |
| N3-C1-A | 20261215-232612 | 120+600 | 23,432 | 97,226 | 3841.7 | 1554.2 | 2273.4 | 1581.5 | 2.0 / 1.0 / 1.0 / 2.6 / 1.0 | 66.3 / 35.2 / 38.0 / 69.8 / 34.5 | 198.4 / 126.8 / 122.3 / 205.7 / 116.3 | 0 | 0 | ok |
| P1-C2-A | 20261215-233926 | 120+300 | 26,779 | 140,179 | 2179.1 | 1105.9 | 1068.2 | 668.1 | 2.0 / 1.9 / 1.0 / 2.0 / 1.0 | 23.0 / 21.9 / 17.3 / 24.4 / 17.1 | 45.4 / 43.8 / 33.3 / 54.0 / 34.7 | 12 | 0 | ok |
| P2-C2-G | 20261215-234720 | 120+300 | 27,074 | 134,294 | 2289.5 | 1163.6 | 1122.1 | 701.4 | 1.8 / 1.8 / 1.0 / 1.9 / 1.0 | 25.6 / 24.9 / 17.4 / 26.7 / 17.2 | 59.0 / 53.3 / 44.8 / 67.2 / 37.2 | 10 | 0 | ok |
| P3-C2-G | 20261215-235514 | 120+300 | 25,369 | 139,672 | 2147.8 | 1122.0 | 1020.4 | 655.0 | 1.8 / 1.8 / 1.0 / 1.9 / 1.0 | 25.3 / 24.6 / 17.0 / 25.9 / 16.7 | 45.6 / 45.2 / 34.5 / 48.1 / 29.8 | 16 | 0 | ok |
| P4-C2-A | 20261216-000310 | 120+300 | 27,199 | 125,074 | 2564.0 | 1241.4 | 1315.0 | 817.8 | 2.0 / 1.9 / 1.0 / 2.0 / 1.0 | 27.9 / 25.8 / 21.0 / 33.2 / 20.9 | 64.4 / 54.8 / 39.1 / 72.5 / 35.6 | 8 | 0 | ok |

**Why 16 terminals see little of it**: the count to reach is every commit
that stood unanswered when the last sync ended, which at 16 sessions is
most of them, and a session between its commits takes about as long as the
gap. `w3` at C01 reads 1,497 and 1,397 us against 1,490 and 1,554. At one
terminal the gap waited for nobody: `w3` falls from 488 and 467 us to 38
and 33.

## The kill check

`kill.py`: binary G at four cores, 1 to 16 sessions committing one
`INSERT` at a time, `kill -9` after 2 to 4 s, a mount on the same files and
a read of every key acknowledged. Five rounds: **110,335 acknowledged, 0
missing**. A process kill, not a power cut: the page cache survives it. The
crash cells of the suite cover the log's cuts.

## The longest transactions

The longest transaction of a cell is 0.4 to 10.9 s in every arm. In `M2`
(one terminal) it is a delivery of 10.93 s while no commit waited more than
0.36 s; the harness's collector read `sys.relation_stats` in the same cell
in 10.93 s, and one core's page reads stand at 108,349 there and at 107,626
to 112,880 in the other three such cells. The view counts every btree's
leaves in one walk that does not yield (`src/server/sys_views.cpp:940`,
KG-541). **So the archive's method puts a stall of its own making into each
window.** Five C01 cells (`long-A`, `v3-1`, `v3-2`, `v6-3`, `N2`) hold 1 to
7 aborts and `v3-1` (base binary) and `N2` one failed transaction each, the
refusal read being a row held for 1,000 ms; that the collector's walk is
their cause is inferred from their timing class, not traced.

## Every cell

Units: NOPM; flush wait and spans in us a transaction; percentiles in ms as
new-order / payment / order-status / delivery / stock-level. `JA` is the
base config and `G` binary G; `JB` writeback, `JC` gap 400, `JF` direct,
`JH` direct and writeback.

| Cell | Start | s | Probe | NOPM | Flush wait | `w3` | `w4` | `w4` beside data | p50 | p99 | p99.9 | Aborts | Failed | Checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| v1-never | 20261215-204439 | 60+150 | 27,054 | 149,277 | 2243.4 | 1035.8 | 1192.3 | 751.1 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 29.0 / 17.2 / 17.5 / 37.5 / 16.0 | 206.9 / 124.6 / 112.8 / 201.7 / 81.8 | 0 | 0 | ok |
| v1-auto | 20261215-204913 | 60+150 | 27,099 | 135,855 | 2523.1 | 1118.2 | 1393.9 | 845.7 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 32.0 / 17.5 / 18.0 / 35.7 / 17.0 | 200.5 / 124.7 / 133.9 / 330.6 / 106.9 | 0 | 0 | ok |
| v2-cow64m | 20261215-205641 | 60+150 | 25,552 | 133,241 | 2585.9 | 1092.8 | 1401.1 | 905.9 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 34.0 / 21.3 / 22.1 / 36.7 / 20.4 | 219.5 / 119.4 / 110.9 / 187.8 / 106.0 | 0 | 0 | ok |
| long-A | 20261215-210112 | 120+600 | 13,916 | 121,999 | 2901.1 | 1251.5 | 1643.9 | 1186.5 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 55.2 / 32.0 / 32.4 / 59.4 / 31.0 | 261.7 / 158.7 / 165.2 / 270.1 / 138.1 | 1 | 0 | ok |
| v3-1-JB | 20261215-211343 | 60+150 | 26,441 | 130,787 | 2646.9 | 1132.0 | 1450.7 | 5.6 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 33.8 / 21.7 / 21.8 / 40.6 / 21.6 | 298.8 / 107.6 / 80.2 / 352.4 / 92.0 | 6 | 1 | ok |
| v3-2-JA | 20261215-211749 | 60+150 | 15,197 | 127,489 | 2728.4 | 1189.8 | 1495.6 | 978.6 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 34.0 / 18.3 / 20.5 / 44.6 / 17.4 | 259.5 / 129.5 / 146.0 / 359.1 / 110.4 | 5 | 0 | ok |
| v4-1-JF | 20261215-212244 | 60+150 | 27,098 | 130,279 | 2655.7 | 1145.3 | 1460.0 | 894.6 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 38.5 / 22.5 / 22.6 / 41.7 / 21.9 | 178.0 / 88.8 / 88.8 / 169.2 / 75.6 | 0 | 0 | ok |
| v4-2-JA | 20261215-212646 | 60+150 | 27,269 | 125,163 | 2790.7 | 1192.1 | 1524.1 | 1029.8 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 37.9 / 21.8 / 20.5 / 41.6 / 18.5 | 313.1 / 115.9 / 106.0 / 376.6 / 125.8 | 0 | 0 | ok |
| v4-3-JC | 20261215-213058 | 60+150 | 26,937 | 140,988 | 2341.2 | 1133.0 | 1179.2 | 731.1 | 1.8 / 0.6 / 0.6 / 2.0 / 0.6 | 33.2 / 19.0 / 17.4 / 36.6 / 16.4 | 291.8 / 131.3 / 92.1 / 261.7 / 103.4 | 0 | 0 | ok |
| v4-4-JF | 20261215-213505 | 60+150 | 24,989 | 121,863 | 2926.6 | 1219.6 | 1620.3 | 1015.7 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 43.2 / 26.0 / 24.0 / 46.0 / 22.9 | 253.0 / 116.2 / 93.9 / 311.7 / 85.0 | 0 | 0 | ok |
| L1-C1-JA | 20261215-214303 | 120+600 | 27,231 | 116,638 | 3082.7 | 1300.7 | 1777.4 | 1209.5 | 2.0 / 1.0 / 1.0 / 2.1 / 1.0 | 51.3 / 31.2 / 32.2 / 53.3 / 27.1 | 202.0 / 129.0 / 145.6 / 235.2 / 116.4 | 0 | 0 | ok |
| L2-C1-JC | 20261215-215602 | 120+600 | 26,003 | 117,589 | 2977.9 | 1442.0 | 1550.7 | 1078.2 | 1.8 / 0.6 / 0.6 / 2.3 / 0.6 | 44.2 / 30.9 / 29.1 / 47.3 / 24.1 | 233.2 / 168.4 / 162.5 / 234.6 / 149.8 | 0 | 0 | ok |
| L3-C1-JC | 20261215-220856 | 120+600 | 27,139 | 125,267 | 2730.3 | 1318.8 | 1407.1 | 940.4 | 1.8 / 0.6 / 0.6 / 2.3 / 0.6 | 39.8 / 26.5 / 25.6 / 43.4 / 23.8 | 201.1 / 145.3 / 127.0 / 201.5 / 126.9 | 0 | 0 | ok |
| v6-1-JH | 20261215-222153 | 60+150 | 26,911 | 118,068 | 3075.0 | 1285.3 | 1737.6 | 19.2 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 43.6 / 24.2 / 24.5 / 45.9 / 23.3 | 271.1 / 109.7 / 125.3 / 392.3 / 134.9 | 0 | 0 | ok |
| v6-2-JA | 20261215-222556 | 60+150 | 27,364 | 121,754 | 2929.3 | 1242.7 | 1638.5 | 959.7 | 2.0 / 1.0 / 1.0 / 2.0 / 1.0 | 36.7 / 21.7 / 22.1 / 40.2 / 20.7 | 356.2 / 152.2 / 107.5 / 370.5 / 227.6 | 0 | 0 | ok |
| v6-3-JH | 20261215-223004 | 60+150 | 26,892 | 109,734 | 3321.4 | 1337.8 | 1929.5 | 7.1 | 2.0 / 1.0 / 1.0 / 2.1 / 1.0 | 44.4 / 25.1 / 27.6 / 44.7 / 22.6 | 323.4 / 174.8 / 330.2 / 352.1 / 198.9 | 5 | 0 | ok |
| L4-C1-JA | 20261215-223442 | 120+600 | 27,691 | 101,970 | 3655.7 | 1489.7 | 2140.2 | 1497.1 | 2.0 / 1.0 / 1.0 / 2.1 / 1.0 | 65.4 / 34.8 / 35.7 / 67.6 / 34.6 | 191.4 / 122.7 / 135.6 / 214.1 / 113.6 | 0 | 0 | ok |
| M1-C4-A | 20261215-225039 | 30+60 | 10,885 | 20,462 | 1008.0 | 488.0 | 675.7 | 150.2 | 1.0 / 1.0 / 0.1 / 2.2 / 0.2 | 13.3 / 13.4 / 1.0 / 15.5 / 1.0 | 24.2 / 24.3 / 1.9 / 44.9 / 2.8 | 0 | 0 | ok |
| M2-C4-G | 20261215-225239 | 30+60 | 25,859 | 44,440 | 294.8 | 37.7 | 240.7 | 54.2 | 0.7 / 0.2 / 0.1 / 1.3 / 0.2 | 4.1 / 3.4 / 0.5 / 14.6 / 0.4 | 17.1 / 15.9 / 1.1 / 18.6 / 1.0 | 0 | 0 | ok |
| M3-C4-G | 20261215-225435 | 30+60 | 26,168 | 47,292 | 248.3 | 33.1 | 193.6 | 40.3 | 0.7 / 0.2 / 0.1 / 1.3 / 0.2 | 3.4 / 1.7 / 0.5 / 12.1 / 0.4 | 13.6 / 12.1 / 1.0 / 18.2 / 0.8 | 0 | 0 | ok |
| M4-C4-A | 20261215-225632 | 30+60 | 26,496 | 26,596 | 678.9 | 467.0 | 267.0 | 46.7 | 1.0 / 1.0 / 0.1 / 2.1 / 0.2 | 4.1 / 3.0 / 1.0 / 12.6 / 1.0 | 13.8 / 13.4 / 1.1 / 15.2 / 1.2 | 0 | 0 | ok |
| N1-C1-G | 20261215-230024 | 120+600 | 26,592 | 101,037 | 3645.3 | 1496.8 | 2135.4 | 1507.1 | 2.0 / 1.0 / 1.0 / 2.5 / 1.0 | 63.7 / 34.9 / 36.9 / 67.5 / 34.4 | 192.7 / 119.3 / 128.1 / 181.7 / 110.5 | 0 | 0 | ok |
| N2-C1-G | 20261215-231316 | 120+600 | 15,695 | 108,140 | 3341.3 | 1396.8 | 1937.8 | 1341.7 | 2.0 / 1.0 / 1.0 / 2.4 / 1.0 | 55.9 / 32.1 / 33.5 / 59.5 / 31.6 | 209.2 / 124.2 / 135.3 / 223.5 / 119.1 | 7 | 1 | ok |
| N3-C1-A | 20261215-232612 | 120+600 | 23,432 | 97,226 | 3841.7 | 1554.2 | 2273.4 | 1581.5 | 2.0 / 1.0 / 1.0 / 2.6 / 1.0 | 66.3 / 35.2 / 38.0 / 69.8 / 34.5 | 198.4 / 126.8 / 122.3 / 205.7 / 116.3 | 0 | 0 | ok |
| P1-C2-A | 20261215-233926 | 120+300 | 26,779 | 140,179 | 2179.1 | 1105.9 | 1068.2 | 668.1 | 2.0 / 1.9 / 1.0 / 2.0 / 1.0 | 23.0 / 21.9 / 17.3 / 24.4 / 17.1 | 45.4 / 43.8 / 33.3 / 54.0 / 34.7 | 12 | 0 | ok |
| P2-C2-G | 20261215-234720 | 120+300 | 27,074 | 134,294 | 2289.5 | 1163.6 | 1122.1 | 701.4 | 1.8 / 1.8 / 1.0 / 1.9 / 1.0 | 25.6 / 24.9 / 17.4 / 26.7 / 17.2 | 59.0 / 53.3 / 44.8 / 67.2 / 37.2 | 10 | 0 | ok |
| P3-C2-G | 20261215-235514 | 120+300 | 25,369 | 139,672 | 2147.8 | 1122.0 | 1020.4 | 655.0 | 1.8 / 1.8 / 1.0 / 1.9 / 1.0 | 25.3 / 24.6 / 17.0 / 25.9 / 16.7 | 45.6 / 45.2 / 34.5 / 48.1 / 29.8 | 16 | 0 | ok |
| P4-C2-A | 20261216-000310 | 120+300 | 27,199 | 125,074 | 2564.0 | 1241.4 | 1315.0 | 817.8 | 2.0 / 1.9 / 1.0 / 2.0 / 1.0 | 27.9 / 25.8 / 21.0 / 33.2 / 20.9 | 64.4 / 54.8 / 39.1 / 72.5 / 35.6 | 8 | 0 | ok |
| L5-C1-PG | 20261216-001609 | 120+300 | 15,109 | 133,875 | - | - | - | - | 1.8 / 0.6 / 0.2 / 7.2 / 0.6 | 44.8 / 39.5 / 0.9 / 68.6 / 1.2 | 96.0 / 106.4 / 44.9 / 125.3 / 1.6 | 0 | 0 | ok |
