# TYPE-AB-001-S4 - what an unaltered relation pays, and how long a conversion holds its writers

[benchmark] **R8: nothing that leaves the opening commit's range**: over 12 cells
and eight code layouts an arm, every closing median is inside the opening arm's
range in throughput, p50, p99 and server CPU.

[measured] **H4: a conversion runs at 1.5 to 3.1 million rows a second with its
log on tmpfs, and at 0.10 to 0.51 million on the host's NVMe as it stood**; a
write of the relation waits for all of it.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-type-ab-001-a-columns-type-changed.md`, S4: R8 and H4 |
| Arm A (opening) | `v3.7.8-36-g73f616b24`, server sha256 `08c2ccc3f93c4bf6...` |
| Arm B (closing) | `v3.7.8-45-g777f23c4f`, sha256 `a00ab041c29491d8...`; built before its commit from the same `src` and `include` (`diff -rq`, empty) |
| Layouts | Eight links an arm (`../v3.7.5/archive/plan-ab-001-s4/layouts.sh`), each binary's sha256 in the JSON |
| Build | `Release`, from copies under `~/bench-runs/type-ab-001/s4/` |
| Method | R8 **`DEV-TMPFS`**; H4 **`DEV-TMPFS`**, and once more **`DEV-ASIS`** with the log on the NVMe. CLA's choice under the auto gate, not the operator's (order §4a) |
| Host | Intel Core Ultra 7 270K Plus, kernel 7.3.10; the server on CPU 2, clients on CPUs 6 and up; the data file on xfs over `/dev/mapper/fedora-root` |
| Shape, R8 | `cores = 1`, `buffer_pool_frames = 16384`, `durability = relaxed`, 8 clients in a closed loop over KWP, 1.2 s a cell, two passes, the second in reverse |
| Shape, H4 | `cores = 1`, `buffer_pool_frames = 131072`, `durability = group`; one relation of an `int64` key, two `int64`, a `char(100)`, a `decimal(10,2)`, a `varchar` and two slots; one writer and one reader of single rows beside the statement; three runs a cell, a fresh server each |
| Window | 2026-12-27 20:01:30 to 20:18:22 UTC (2026-12-28 05:01 to 05:18 (KST)), under `mlock measure`; load average 2.58 to 9.70 before an R8 run, 0 competing builds, 0 statements refused |
| Raw | `archive/type-ab-001-s4/`: `report.txt` is every figure here, by `report.py` from the three JSONs; `stall.txt` is section 4's |
| Perf archive | `db-perf-archive` at `1edfe08`: a text search of its documents for a conversion, a purge or an assertion finds none. Its raw files were not read |

**The budget was exceeded**: the stage has 25 minutes and took about 45. The run
above is 17; a suite run in series by an error of CLA's, stopped and voided by an
edit, 10; a probe that deleted its own server's log and hung, 10; the rest is
builds, the suite and smoke runs. The lock printed no wait warning.

## 1. R8: throughput

The median over 16 runs (range). `p` is a permutation test over the eight
layouts, uncorrected for the number of tests.

| cell | tps A | tps B | B / A | against A's range | p |
|---|---|---|---|---|---|
| point int | 153,258 tps (151,246 to 155,397) tps | 153,141 tps (151,972 to 154,832) tps | -0.1 % | inside | 0.80 |
| index + residual | 76,460 tps (67,085 to 78,236) tps | 76,861 tps (76,261 to 78,195) tps | +0.5 % | inside | 0.07 |
| join | 95,420 tps (82,599 to 95,978) tps | 95,751 tps (94,915 to 96,568) tps | +0.3 % | inside | 0.12 |
| group by | 23,347 tps (22,928 to 23,505) tps | 23,382 tps (22,054 to 23,662) tps | +0.1 % | inside | 0.42 |
| update int | 143,058 tps (141,692 to 144,944) tps | 143,987 tps (143,003 to 144,892) tps | +0.6 % | inside | 0.06 |
| update varchar | 142,733 tps (141,087 to 144,761) tps | 143,710 tps (142,717 to 144,921) tps | +0.7 % | inside | 0.03 |
| insert int | 156,000 tps (150,424 to 157,433) tps | 155,521 tps (153,787 to 157,396) tps | -0.3 % | inside | 0.86 |
| insert varchar | 152,548 tps (150,917 to 153,902) tps | 152,275 tps (150,410 to 153,595) tps | -0.2 % | inside | 0.30 |
| join decimal | 102,944 tps (101,584 to 103,441) tps | 103,135 tps (102,012 to 103,641) tps | +0.2 % | inside | 0.45 |
| insert nullable | 152,273 tps (148,946 to 153,957) tps | 152,077 tps (144,960 to 152,974) tps | -0.1 % | inside | 0.39 |
| insert asserted | 142,995 tps (141,038 to 144,317) tps | 142,556 tps (138,398 to 144,768) tps | -0.3 % | inside | 0.52 |
| update asserted | 130,780 tps (129,455 to 132,808) tps | 131,461 tps (130,642 to 132,527) tps | +0.5 % | inside | 0.13 |

- `join decimal` reaches the descriptor test this order changed, `insert
  nullable` the encoder's NULL branch, and the two asserted cells the key coerced
  by the statement's schema. None moves by more than 0.5 %.
- `update varchar` leans up by 0.7 % (p 0.03) and its p99 down by 1.4 %; nothing
  in this order explains it, and with 48 tests one or two such are expected.
- The opening arm's range is wide for `index + residual` and `join`: its
  lowest run read 12 and 13 % under its median. The closing median is above the
  opening one in both, so the bar does not rest on that width.

## 2. R8: latency and server CPU

| cell | p50 A | p50 B | B / A | p99 A | p99 B | B / A | server CPU A | B |
|---|---|---|---|---|---|---|---|---|
| point int | 63.50 µs | 63.75 µs | +0.4 % | 74.05 µs | 73.55 µs | -0.7 % | 5.23 µs | 5.22 µs |
| index + residual | 79.85 µs | 79.15 µs | -0.9 % | 179.50 µs | 176.95 µs | -1.4 % | 11.72 µs | 11.65 µs |
| join | 63.65 µs | 63.40 µs | -0.4 % | 136.90 µs | 134.95 µs | -1.4 % | 9.16 µs | 9.11 µs |
| group by | 299.45 µs | 299.45 µs | -0.0 % | 687.35 µs | 689.70 µs | +0.3 % | 41.40 µs | 41.37 µs |
| update int | 42.70 µs | 42.90 µs | +0.5 % | 87.10 µs | 86.10 µs | -1.1 % | 5.68 µs | 5.65 µs |
| update varchar | 52.50 µs | 53.80 µs | +2.5 % | 85.10 µs | 83.90 µs | -1.4 % | 5.71 µs | 5.67 µs |
| insert int | 58.70 µs | 58.80 µs | +0.2 % | 112.60 µs | 112.95 µs | +0.3 % | 5.12 µs | 5.14 µs |
| insert varchar | 59.60 µs | 59.80 µs | +0.3 % | 109.00 µs | 109.40 µs | +0.4 % | 5.28 µs | 5.29 µs |
| join decimal | 58.90 µs | 58.90 µs | +0.0 % | 125.45 µs | 125.15 µs | -0.2 % | 8.38 µs | 8.38 µs |
| insert nullable | 60.00 µs | 60.25 µs | +0.4 % | 111.10 µs | 111.45 µs | +0.3 % | 5.28 µs | 5.29 µs |
| insert asserted | 63.25 µs | 63.50 µs | +0.4 % | 121.55 µs | 121.60 µs | +0.0 % | 5.70 µs | 5.72 µs |
| update asserted | 45.10 µs | 44.90 µs | -0.4 % | 102.30 µs | 101.50 µs | -0.8 % | 6.33 µs | 6.30 µs |

The percentiles, the median over the runs:

| cell | arm | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|
| point int | A | 18.8 µs | 32.8 µs | 63.5 µs | 71.2 µs | 74.0 µs |
| point int | B | 18.4 µs | 32.8 µs | 63.8 µs | 70.6 µs | 73.5 µs |
| index + residual | A | 33.7 µs | 77.8 µs | 79.8 µs | 163.5 µs | 179.5 µs |
| index + residual | B | 34.0 µs | 77.3 µs | 79.2 µs | 159.8 µs | 176.9 µs |
| join | A | 30.2 µs | 62.2 µs | 63.7 µs | 128.1 µs | 136.9 µs |
| join | B | 29.5 µs | 62.0 µs | 63.4 µs | 127.5 µs | 134.9 µs |
| group by | A | 76.4 µs | 296.5 µs | 299.5 µs | 604.1 µs | 687.4 µs |
| group by | B | 76.7 µs | 296.5 µs | 299.4 µs | 602.0 µs | 689.7 µs |
| update int | A | 20.4 µs | 39.8 µs | 42.7 µs | 83.8 µs | 87.1 µs |
| update int | B | 20.2 µs | 39.0 µs | 42.9 µs | 82.9 µs | 86.1 µs |
| update varchar | A | 20.1 µs | 35.8 µs | 52.5 µs | 80.2 µs | 85.1 µs |
| update varchar | B | 20.0 µs | 35.7 µs | 53.8 µs | 77.8 µs | 83.9 µs |
| insert int | A | 17.4 µs | 30.4 µs | 58.7 µs | 74.4 µs | 112.6 µs |
| insert int | B | 17.4 µs | 30.6 µs | 58.8 µs | 74.4 µs | 113.0 µs |
| insert varchar | A | 17.8 µs | 31.3 µs | 59.6 µs | 94.1 µs | 109.0 µs |
| insert varchar | B | 17.6 µs | 31.3 µs | 59.8 µs | 94.3 µs | 109.4 µs |
| join decimal | A | 27.5 µs | 57.6 µs | 58.9 µs | 118.5 µs | 125.5 µs |
| join decimal | B | 26.4 µs | 57.6 µs | 58.9 µs | 118.3 µs | 125.2 µs |
| insert nullable | A | 17.9 µs | 31.4 µs | 60.0 µs | 76.9 µs | 111.1 µs |
| insert nullable | B | 17.8 µs | 31.4 µs | 60.2 µs | 77.0 µs | 111.4 µs |
| insert asserted | A | 19.4 µs | 34.0 µs | 63.2 µs | 81.9 µs | 121.5 µs |
| insert asserted | B | 19.4 µs | 34.0 µs | 63.5 µs | 82.0 µs | 121.6 µs |
| update asserted | A | 21.0 µs | 44.1 µs | 45.1 µs | 92.3 µs | 102.3 µs |
| update asserted | B | 21.2 µs | 43.8 µs | 44.9 µs | 91.8 µs | 101.5 µs |

## 3. H4: how long a conversion holds its writers

The log on tmpfs:

| conversion | rows | the statement, each run | rate, median (range) | the purge after it | longest write beside it | longest read beside it |
|---|---|---|---|---|---|---|
| char(100) to varchar(16), spilled | 400,000 rows | 0.244 s, 0.2379 s, 0.2625 s | 1,639,314 rows/s (1,523,941 to 1,681,277) | 0.1373 s, 0.1358 s, 0.1352 s | 243.97 ms, 237.85 ms, 262.44 ms | 4.49 ms, 2.58 ms, 20.98 ms |
| decimal(10,2) to decimal(38,4) | 400,000 rows | 0.1299 s, 0.1371 s, 0.1304 s | 3,066,892 rows/s (2,917,558 to 3,078,871) | 0.1262 s, 0.1294 s, 0.1371 s | 129.8 ms, 137.06 ms, 130.38 ms | 2.36 ms, 2.28 ms, 2.27 ms |
| int64 to int32 | 400,000 rows | 0.1287 s, 0.13 s, 0.1307 s | 3,077,901 rows/s (3,060,351 to 3,107,410) | 0.1256 s, 0.1297 s, 0.1257 s | 128.79 ms, 129.76 ms, 130.54 ms | 2.31 ms, 2.32 ms, 2.35 ms |
| int64 to varchar(16), inline | 400,000 rows | 0.1579 s, 0.1575 s, 0.1554 s | 2,540,406 rows/s (2,533,520 to 2,574,388) | 0.1279 s, 0.1274 s, 0.1276 s | 157.71 ms, 157.52 ms, 155.35 ms | 2.32 ms, 2.34 ms, 2.38 ms |
| varchar to int64 | 400,000 rows | 0.1448 s, 0.1463 s, 0.145 s | 2,757,760 rows/s (2,734,147 to 2,762,865) | 0.1373 s, 0.1262 s, 0.1283 s | 144.73 ms, 146.37 ms, 145.01 ms | 4.27 ms, 2.28 ms, 2.3 ms |
| char(100) to varchar(16), spilled | 1,600,000 rows | 0.9747 s, 0.9848 s, 0.9848 s | 1,624,774 rows/s (1,624,657 to 1,641,609) | 0.5097 s, 0.5501 s, 0.5088 s | 974.51 ms, 984.75 ms, 984.64 ms | 4.5 ms, 2.82 ms, 2.68 ms |
| decimal(10,2) to decimal(38,4) | 1,600,000 rows | 0.5269 s, 0.5376 s, 0.5382 s | 2,975,966 rows/s (2,972,624 to 3,036,367) | 0.5908 s, 0.5521 s, 0.5534 s | 526.9 ms, 537.44 ms, 538.2 ms | 4.31 ms, 2.55 ms, 3.29 ms |
| int64 to int32 | 1,600,000 rows | 0.5272 s, 0.5243 s, 0.5278 s | 3,034,769 rows/s (3,031,502 to 3,051,493) | 0.5514 s, 0.5497 s, 0.5516 s | 527.19 ms, 524.29 ms, 527.71 ms | 2.38 ms, 4.26 ms, 2.32 ms |
| int64 to varchar(16), inline | 1,600,000 rows | 0.6174 s, 0.6167 s, 0.623 s | 2,591,403 rows/s (2,568,422 to 2,594,585) | 0.5953 s, 0.5974 s, 0.5597 s | 617.53 ms, 616.61 ms, 622.93 ms | 2.35 ms, 4.32 ms, 4.31 ms |
| varchar to int64 | 1,600,000 rows | 0.5979 s, 0.5909 s, 0.6016 s | 2,676,198 rows/s (2,659,421 to 2,707,793) | 0.5518 s, 0.5523 s, 0.5532 s | 597.78 ms, 590.84 ms, 601.52 ms | 4.27 ms, 2.48 ms, 4.52 ms |

The log on the NVMe as it stood, cells back to back:

| conversion | rows | the statement, each run | rate, median (range) | the purge after it | longest write beside it | longest read beside it |
|---|---|---|---|---|---|---|
| char(100) to varchar(16), spilled | 400,000 rows | 3.9035 s, 3.4825 s, 3.5215 s | 113,588 rows/s (102,473 to 114,862) | 2.1894 s, 2.4122 s, 2.1351 s | 3892.12 ms, 3477.02 ms, 3520.17 ms | 2688.03 ms, 2790.74 ms, 2795.04 ms |
| decimal(10,2) to decimal(38,4) | 400,000 rows | 2.0973 s, 2.5713 s, 2.3911 s | 167,287 rows/s (155,564 to 190,718) | 0.9095 s, 0.9946 s, 1.163 s | 2086.3 ms, 2560.14 ms, 2389.78 ms | 257.26 ms, 316.51 ms, 205.36 ms |
| int64 to int32 | 400,000 rows | 0.7846 s, 2.6762 s, 2.4377 s | 164,088 rows/s (149,466 to 509,820) | 0.3678 s, 0.9904 s, 0.8899 s | 782.66 ms, 2674.37 ms, 2430.02 ms | 61.46 ms, 201.23 ms, 202.65 ms |
| int64 to varchar(16), inline | 400,000 rows | 2.5897 s, 2.7388 s, 2.5451 s | 154,457 rows/s (146,049 to 157,164) | 1.3908 s, 1.0304 s, 0.9653 s | 2582.67 ms, 2713.4 ms, 2543.28 ms | 203.29 ms, 379.02 ms, 206.27 ms |
| varchar to int64 | 400,000 rows | 2.3383 s, 1.4464 s, 2.3821 s | 171,063 rows/s (167,919 to 276,539) | 1.0557 s, 2.2538 s, 0.9608 s | 2328.59 ms, 1457.14 ms, 2380.38 ms | 243.78 ms, 200.54 ms, 296.01 ms |

- **The writer's longest wait is the statement's length** in every run, and no
  write was refused: it is a plain hold, as Q3 (a) has it. On tmpfs a million
  rows are 0.32 to 0.66 s of it; on the NVMe as it stood, 2.0 to 9.8 s. S0
  estimated 3.5 s, up to 11.
- The time follows the rows: four times the rows took 3.9 to 4.1 times as long, by the medians.
- On tmpfs a conversion costs 0.96 to 1.24 times the purge that follows it, and
  1.8 to 1.9 times where every value spills (medians).
- `DEV-ASIS` figures are read alone: `int64 to int32` took 0.78 s in its first
  run and 2.68 s in its second, with the drive written to between.

## 4. The reader beside it

On tmpfs a read waited 21 ms at most. On the NVMe one read a run waited 61 to 379
ms, begun 48 to 78 ms after the statement was sent, and where every value spills
another waited 2.7 to 2.8 s, begun 0.4 to 1.0 s after it. A probe (`stall_probe.py`, one run each, the drive rested by then) read:

| statement over 400,000 rows | took | the reader's longest |
|---|---|---|
| the spilling conversion | 0.23 s | 5 ms |
| `UPDATE` of an `int64` | 0.34 s | 12 ms |
| `UPDATE` to a value that spills | 2.13 s | 809 ms |

So the stall follows the log's device, and is not the conversion's alone
(`known-gaps.md` KG-545). What holds the core is not read: `sys.ash` at its
smallest interval, 100 ms, took no sample inside a stall.

## Waits (last run)

One more run of the first layout of each arm of R8 sampled `sys.ash` at 100 ms
over the whole server, its load included; its figures enter no median above.

| arm | on CPU | `sysio.wal_write` | `sysio.checkpoint` |
|---|---|---|---|
| A | 809 samples | 0 samples | 1 sample |
| B | 811 samples | 1 sample | 0 samples |

H4's cells sampled no waits.

## What this says about the engine

- A type changed through a slot is bounded by the log, not by `CAST`: with the
  device taken away five kinds of conversion lie within a factor of 1.9, and on
  the drive as it stood the same 400,000 rows took 14 to 19 times as long, by the
  medians.
- Holding the writers is affordable to about a million rows on this drive (2 to
  10 s) and is the figure TYPE-AB-002, writers admitted, would be weighed
  against.

## Not read

- More than one core, where the reader would not share the statement's.
- A heap relation, a relation larger than the pool, a gated drive.
- A decimal's precision raised, which reads no row.
- The TPC-C shaped scenarios.
