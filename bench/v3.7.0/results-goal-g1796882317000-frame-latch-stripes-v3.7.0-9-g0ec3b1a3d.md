# Goal run G1796882317000 - the frame table's latch in 16 stripes, C02 and C01

## Stamp

| | |
|---|---|
| Commit measured | `0ec3b1a3d` (`v3.7.0-9-g0ec3b1a3d`), worktree `goal-1796863935153-r3`: binary **B** was built from the working tree whose `src/` and `include/` are that commit's (built before the commit; the commit added a test file and documents, no engine source). Binary **A** is `6e386528c` (`v3.7.0-8-g6e386528c`), the branch's base |
| Build | `build-release`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket`, target `kds_server`, GNU 16.2.1; A `sha256:7ac84d18...`, B `sha256:f59ee43a...` |
| Method | Run 1's device gate on the host's NVMe (`DEV-GATED` as G1796863950772 defined it: a lone syncer's mean under 175 us with at most one sync of 8.2 ms or more, asked every 20 s for at most 240 s, then the cell starts anyway), **60 s ramp-up + 180 s measured**, one rep a cell, order A/B/B/A. Not one of the operator's named methods as written (no 90 s idle, a different probe); adopted under the auto gate. Figures here are compared only with figures of this method |
| Harness | run 2's copy of `db-perf-archive`'s harness (`~/bench-runs/g1796875733972/dpa`, archive commit `fc0ed8a`), config `KDS-v3.7.0-JA` (run 1's `GA` = the archive's `KDS-v3.7.0-AA` settings, `cores = 8`, `buffer_pool_frames = 131072`, `durability = group`, `latch_spin_us = 20`), the binary given per cell with `--binary`; driver `oltpc`, `templates = only-dlw` (the config's), 16 terminals; server on CPUs 0-7, driver 8-11, collector 12 |
| Scenarios | C02: 1 warehouse, 16 terminals. C01: 10 warehouses, 16 terminals |
| Lock | every cell under `mlock measure`; waits are in "Lock waits" below |
| Date | 2026-12-10, 15:16 to 16:26 (KST) |

## What was read

**The frame table's latch stops being what a transaction's CPU is spent on,
and C02 gains throughput and median latency; C01, bound by its commit's
sync, is read below.**

- **C02** (cells 1 to 4, gate before the cell): 3,904 and 3,660 TPS with
  the stripes against 2,880 and 3,568 without (means 3,782 against 3,224,
  + 17 %); the baseline's two cells are 24 % apart on one binary, so the
  throughput gain is stated as a mean of two pairs and not finer. The
  mechanism's own figures do not overlap: the frame table latch's wait
  12.5 and 11.3 s against 91.7 and 128.2 s of the 180 s window (8 cores),
  server CPU 422 and 437 us a transaction against 953 and 668, NewOrder
  p50 1.96 and 1.97 ms against 2.88 and 2.75, Delivery p50 1.99 and 2.00
  against 3.02 and 3.00, row-lock wait 390 and 397 us a transaction
  against 780 and 640. p99 falls or holds in every transaction type;
  p99.9 is inside the baseline's span.
- **C01, 90 s of idle after the restore** (the last four cells): 1,976 and
  1,687 TPS with the stripes against 1,909 and 1,690 without (means 1,832
  against 1,800, + 1.8 %, inside the device's span). Only the first
  baseline cell started on a device its probe read rested (26,912 syncs
  in 2 s); the other three read 13,893 to 15,428, so 90 s of idle did not
  rest the device between back-to-back cells and the like-for-like pair
  is the slow-probe three: 1,976 and 1,687 against 1,690. Server CPU 523
  and 535 us a transaction against 1,003 and 974; the latch's wait 13.0
  and 10.6 s against 148.9 and 129.9 s; NewOrder p50 2.29 and 2.94 ms
  against 4.72 and 4.94, Delivery p50 3.24 and 4.35 against 8.11 and
  8.57. p99 and p99.9 follow the device: NewOrder p99 124.3 and 137.4 ms
  against 97.0 (the rested cell) and 126.2, p99.9 578 and 636 ms against
  572 and 660. The transaction's wait for the log's flush is 7.6 and
  9.0 ms against 6.9 and 8.0: C01's bound is the commit, before and
  after.
- **C01, gate before the restore** (cells 5 and 6): **not read.** The
  restore of the 10-warehouse base left the device slow (probe 14,804 and
  13,281 syncs), and each cell's throughput followed the device's
  recovery inside its window (the per-30 s table: 760 TPS rising to 2,068
  in the patched cell, 1,107 to 2,094 in the baseline). Kept for the
  record; the stage's last two cells were stopped in their gate.
- **Insight.** The latch was costing CPU and median latency at both
  scenarios and throughput only where the commit's wait leaves room for
  it: at C02 a transaction's row locks were held across latch waits
  (lock wait halves), at C01 sixteen terminals over ten warehouses wait
  for the log's flush about 7 ms a transaction and the freed CPU has
  nothing to run. The engine's own previous number for the shape is the
  A cell of each pair; PostgreSQL's published cases are another method
  and are not set beside these.

## Cells

| cell | binary | run | TPS | NOPM | server CPU s | CPU us/tx | frame-table wait s | waits M | parks | page-latch waits M | probe syncs/2 s | probe us/write | aborts | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| DBC02 | A | `20261210-011649-smoke` | 2,879 | 77,693 | 494 | 953 | 91.7 | 87.9 | 6,000 | 0.29 | 26,671 | 278 | 4 | 0 | true |
| DBC02 | B | `20261210-012318-smoke` | 3,904 | 105,320 | 297 | 422 | 12.5 | 33.1 | 558 | 0.35 | 15,504 | 21,045 | 4 | 0 | true |
| DBC02 | B | `20261210-013047-smoke` | 3,660 | 98,757 | 288 | 437 | 11.3 | 30.2 | 563 | 0.32 | 27,077 | 66 | 9 | 0 | true |
| DBC02 | A | `20261210-013749-smoke` | 3,568 | 96,316 | 429 | 668 | 128.2 | 118.1 | 8,862 | 0.40 | 27,032 | 75 | 2 | 0 | true |
| DBC01 | A | `20261210-014739-smoke` | 1,633 | 44,187 | 309 | 1050 | 126.8 | 76.1 | 36,598 | 0.24 | 14,804 | 10,845 | 0 | 0 | true |
| DBC01 | B | `20261210-015413-smoke` | 1,216 | 32,872 | 128 | 583 | 6.8 | 13.7 | 8,015 | 0.11 | 13,281 | 17,308 | 0 | 0 | true |
| DBC01 idle 90 | A | `20261210-020241-smoke` | 1,909 | 51,708 | 345 | 1003 | 148.9 | 90.8 | 27,523 | 0.29 | 26,912 | 76 | 1 | 0 | true |
| DBC01 idle 90 | B | `20261210-020827-smoke` | 1,976 | 53,547 | 186 | 523 | 13.0 | 25.8 | 17,303 | 0.20 | 15,428 | 16,955 | 0 | 0 | true |
| DBC01 idle 90 | B | `20261210-021421-smoke` | 1,687 | 45,679 | 163 | 535 | 10.6 | 21.1 | 14,251 | 0.16 | 13,893 | 15,585 | 0 | 0 | true |
| DBC01 idle 90 | A | `20261210-022008-smoke` | 1,690 | 45,681 | 296 | 974 | 129.9 | 78.5 | 24,404 | 0.25 | 15,229 | 21,620 | 0 | 0 | true |

| cell | binary | transaction | commits | mean | p50 | p90 | p95 | p99 | p99.9 | max |
|---|---|---|---|---|---|---|---|---|---|---|
| DBC02 | A | delivery | 21,134 | 7.12 | 3.02 | 16.48 | 18.71 | 42.54 | 185.2 | 1487 |
| DBC02 | A | new_order | 233,078 | 6.39 | 2.88 | 16.03 | 18.35 | 43.13 | 191.5 | 1489 |
| DBC02 | A | order_status | 20,724 | 2.89 | 1.00 | 3.93 | 14.38 | 24.21 | 108.1 | 841 |
| DBC02 | A | payment | 222,549 | 5.71 | 2.08 | 15.76 | 17.98 | 36.26 | 163.7 | 1488 |
| DBC02 | A | stock_level | 20,817 | 2.86 | 1.07 | 3.25 | 14.16 | 22.29 | 80.2 | 1473 |
| DBC02 | B | delivery | 28,402 | 5.08 | 1.99 | 14.96 | 15.99 | 35.22 | 254.8 | 1435 |
| DBC02 | B | new_order | 315,961 | 4.64 | 1.96 | 14.16 | 15.57 | 34.58 | 237.8 | 1437 |
| DBC02 | B | order_status | 28,033 | 2.64 | 0.99 | 2.86 | 14.07 | 20.94 | 108.8 | 1422 |
| DBC02 | B | payment | 302,318 | 4.21 | 1.92 | 13.78 | 15.55 | 24.45 | 211.7 | 1437 |
| DBC02 | B | stock_level | 27,980 | 2.42 | 0.99 | 2.31 | 13.98 | 20.84 | 114.5 | 1394 |
| DBC02 | B | delivery | 26,615 | 5.58 | 2.00 | 15.06 | 16.23 | 36.49 | 203.0 | 1764 |
| DBC02 | B | new_order | 296,271 | 4.95 | 1.97 | 14.47 | 15.98 | 35.06 | 202.7 | 1764 |
| DBC02 | B | order_status | 26,277 | 2.69 | 0.99 | 3.28 | 14.12 | 20.91 | 120.6 | 659 |
| DBC02 | B | payment | 283,459 | 4.50 | 1.93 | 14.15 | 15.82 | 25.84 | 172.3 | 1764 |
| DBC02 | B | stock_level | 26,208 | 2.51 | 0.99 | 3.06 | 14.04 | 21.43 | 106.4 | 659 |
| DBC02 | A | delivery | 25,908 | 6.08 | 3.00 | 14.82 | 16.70 | 37.22 | 352.3 | 1475 |
| DBC02 | A | new_order | 288,948 | 5.15 | 2.75 | 8.85 | 15.92 | 37.49 | 245.2 | 1474 |
| DBC02 | A | order_status | 25,584 | 2.38 | 0.99 | 2.95 | 6.25 | 21.32 | 161.5 | 627 |
| DBC02 | A | payment | 276,162 | 4.60 | 2.04 | 7.74 | 15.85 | 27.60 | 216.4 | 1470 |
| DBC02 | A | stock_level | 25,610 | 2.37 | 1.07 | 2.85 | 4.17 | 21.10 | 108.6 | 595 |
| DBC01 | A | delivery | 11,850 | 17.84 | 8.90 | 22.01 | 34.43 | 150.25 | 685.0 | 16961 |
| DBC01 | A | new_order | 132,561 | 13.82 | 4.89 | 19.54 | 31.33 | 129.24 | 640.6 | 17011 |
| DBC01 | A | order_status | 11,506 | 7.38 | 1.09 | 15.41 | 19.00 | 80.27 | 608.2 | 1596 |
| DBC01 | A | payment | 126,162 | 6.75 | 1.17 | 15.27 | 18.58 | 73.84 | 544.4 | 1597 |
| DBC01 | A | stock_level | 11,858 | 6.38 | 2.08 | 14.73 | 18.24 | 65.97 | 400.9 | 1572 |
| DBC01 | B | delivery | 8,776 | 20.18 | 12.61 | 35.63 | 65.06 | 195.81 | 1357.1 | 1764 |
| DBC01 | B | new_order | 98,617 | 17.98 | 4.83 | 32.73 | 59.28 | 169.93 | 1384.6 | 22756 |
| DBC01 | B | order_status | 8,616 | 9.77 | 1.05 | 16.71 | 33.19 | 101.39 | 897.7 | 1678 |
| DBC01 | B | payment | 94,138 | 10.04 | 1.05 | 16.99 | 33.12 | 102.32 | 700.2 | 1764 |
| DBC01 | B | stock_level | 8,820 | 8.73 | 1.03 | 16.05 | 31.52 | 90.24 | 528.8 | 1721 |
| DBC01 idle 90 | A | delivery | 13,831 | 15.36 | 8.11 | 20.64 | 29.82 | 107.46 | 631.7 | 1420 |
| DBC01 idle 90 | A | new_order | 155,125 | 11.94 | 4.72 | 18.82 | 27.39 | 96.95 | 572.3 | 9913 |
| DBC01 idle 90 | A | order_status | 13,464 | 5.58 | 1.05 | 14.81 | 17.23 | 55.54 | 285.9 | 1419 |
| DBC01 idle 90 | A | payment | 147,346 | 5.90 | 1.11 | 14.78 | 17.21 | 52.66 | 433.6 | 9924 |
| DBC01 idle 90 | A | stock_level | 13,888 | 6.00 | 2.04 | 14.16 | 16.80 | 48.02 | 255.2 | 9926 |
| DBC01 idle 90 | B | delivery | 14,335 | 11.94 | 3.24 | 17.84 | 28.84 | 116.72 | 548.1 | 1370 |
| DBC01 idle 90 | B | new_order | 160,640 | 11.07 | 2.29 | 17.23 | 28.13 | 124.32 | 577.5 | 1471 |
| DBC01 idle 90 | B | order_status | 13,960 | 5.82 | 1.02 | 14.37 | 16.95 | 74.08 | 290.2 | 1451 |
| DBC01 idle 90 | B | payment | 152,404 | 6.00 | 1.02 | 14.39 | 17.11 | 69.26 | 434.1 | 1452 |
| DBC01 idle 90 | B | stock_level | 14,374 | 5.42 | 1.02 | 14.30 | 16.86 | 62.41 | 383.5 | 1361 |
| DBC01 idle 90 | B | delivery | 12,235 | 14.43 | 4.35 | 18.91 | 39.49 | 144.96 | 635.5 | 1498 |
| DBC01 idle 90 | B | new_order | 137,038 | 12.71 | 2.94 | 18.20 | 36.37 | 137.42 | 635.8 | 1498 |
| DBC01 idle 90 | B | order_status | 11,906 | 7.44 | 1.03 | 14.73 | 20.82 | 80.44 | 547.5 | 1434 |
| DBC01 idle 90 | B | payment | 130,258 | 7.15 | 1.03 | 14.79 | 19.35 | 76.61 | 530.3 | 1498 |
| DBC01 idle 90 | B | stock_level | 12,218 | 6.40 | 1.02 | 14.55 | 18.57 | 76.27 | 333.9 | 1434 |
| DBC01 idle 90 | A | delivery | 12,210 | 17.56 | 8.57 | 21.17 | 34.53 | 144.23 | 715.6 | 9892 |
| DBC01 idle 90 | A | new_order | 137,044 | 13.42 | 4.94 | 19.23 | 31.11 | 126.17 | 659.7 | 9906 |
| DBC01 idle 90 | A | order_status | 11,924 | 6.55 | 1.06 | 15.23 | 18.45 | 71.06 | 498.0 | 1501 |
| DBC01 idle 90 | A | payment | 130,674 | 6.73 | 1.14 | 15.17 | 18.21 | 66.72 | 470.2 | 9852 |
| DBC01 idle 90 | A | stock_level | 12,271 | 6.70 | 2.08 | 14.54 | 17.68 | 66.75 | 534.1 | 1501 |

| cell | binary | app.lock_wait | commit.wal_flush | cpu.on_cpu | io.page_read | io.var_heap_read | sched.run_queue | sysio.checkpoint | sysio.wal_write |
|---|---|---|---|---|---|---|---|---|---|
| DBC02 | A | 780 | 3,937 | 515 | 1 | 0 | 98 | 9 | 30 |
| DBC02 | B | 390 | 3,296 | 327 | 1 | 0 | 27 | 10 | 29 |
| DBC02 | B | 397 | 3,564 | 327 | 2 | 0 | 30 | 6 | 26 |
| DBC02 | A | 640 | 3,090 | 536 | 1 | 0 | 70 | 9 | 30 |
| DBC01 | A | 34 | 8,282 | 856 | 171 | 23 | 175 | 84 | 170 |
| DBC01 | B | 19 | 12,704 | 441 | 251 | 44 | 81 | 112 | 306 |
| DBC01 idle 90 | A | 35 | 6,929 | 871 | 104 | 20 | 177 | 57 | 123 |
| DBC01 idle 90 | B | 14 | 7,591 | 418 | 97 | 15 | 58 | 48 | 168 |
| DBC01 idle 90 | B | 15 | 9,035 | 428 | 109 | 19 | 65 | 64 | 200 |
| DBC01 idle 90 | A | 34 | 8,039 | 866 | 113 | 21 | 173 | 66 | 168 |

| cell | binary | run | TPS by 30 s of the window |
|---|---|---|---|
| DBC02 | A | `20261210-011649-smoke` | 3,106, 2,103, 3,103, 3,440, 2,902, 2,624 |
| DBC02 | B | `20261210-012318-smoke` | 3,075, 3,471, 3,710, 4,789, 4,054, 4,324 |
| DBC02 | B | `20261210-013047-smoke` | 4,813, 3,724, 2,357, 3,323, 3,405, 4,338 |
| DBC02 | A | `20261210-013749-smoke` | 4,123, 3,134, 3,335, 3,628, 3,284, 3,904 |
| DBC01 | A | `20261210-014739-smoke` | 1,845, 1,180, 1,107, 1,629, 1,943, 2,094 |
| DBC01 | B | `20261210-015413-smoke` | 760, 725, 908, 1,147, 1,692, 2,068 |
| DBC01 idle 90 | A | `20261210-020241-smoke` | 2,207, 1,572, 2,157, 2,125, 1,377, 2,017 |
| DBC01 idle 90 | B | `20261210-020827-smoke` | 2,046, 1,504, 1,548, 1,371, 2,620, 2,768 |
| DBC01 idle 90 | B | `20261210-021421-smoke` | 1,533, 1,879, 1,128, 1,758, 2,194, 1,630 |
| DBC01 idle 90 | A | `20261210-022008-smoke` | 1,681, 917, 1,490, 2,403, 2,442, 1,204 |


## Waits (ASH-class wait statistics, us a transaction, the measured window)

The third table above is the engine's wait statistics for each cell's
window, every core summed, events of 5 us a transaction and over.

## Lock waits

```
06:02:59 build baseline-A requested=1796882542 started=1796882542 waited_s=0 ran_s=37 rc=0
06:05:47 build B-release requested=1796882712 started=1796882712 waited_s=0 ran_s=35 rc=0
06:07:58 build debug requested=1796882755 started=1796882755 waited_s=0 ran_s=123 rc=0
06:08:24 build focus requested=1796882886 started=1796882886 waited_s=0 ran_s=18 rc=0
06:16:43 build rebuild-suite requested=1796882947 started=1796882947 waited_s=0 ran_s=456 rc=0
06:42:07 measure c02 requested=1796882954 started=1796883403 waited_s=449 ran_s=1524 rc=0
06:47:33 build suite2 requested=1796884709 started=1796884928 waited_s=219 ran_s=325 rc=0
07:02:36 measure c01 requested=1796885253 started=1796885253 waited_s=0 ran_s=903 rc=241
07:25:56 measure c01-idle requested=1796886161 started=1796886161 waited_s=0 ran_s=1395 rc=0
```

Every line is one command under the lock: the time it ended (UTC), its mode and label, the seconds it waited for the lock and the seconds it ran. The first C02 stage waited 449 s behind this run's own build and suite; no stage waited for another session.

## Previous numbers of the same shape

- C02, this method, the archive's `v3.7.0` binary (run 1, G1796863950772):
  3,311 TPS (`GA`) and 3,414 TPS (`GF`, another setting).
- C01, this method: 1,890, 1,966 and 2,023 TPS (run 1, the archive's
  `v3.7.0` binary) and 1,934 and 2,208 TPS (run 2, `2539fb4e9` + an unused
  patch).
- The archive's published cases are another method (120 s + 600 s) and are
  not set beside these: `DBC02-KDS-v3.7.0-AA` r1 NOPM 78,021 / 79,933 /
  76,758, `DBC02-PGS-17.12-AD` r3 NOPM 70,552 / 71,907 / 67,058,
  `DBC01-KDS-v3.7.0-AA` r1 NOPM 46,168 / 43,071 (archive commit `fc0ed8a`).

## What was not measured

- The archive's own method (120 s + 600 s, three reps): not run; these are
  smoke-length cells.
- C03 and C04, and `cores = 2`.
- `templates mixed`: the config's `only-dlw` was kept, as in runs 1 and 2.
- p0 and p25: the driver's `driver.json` carries mean, p50, p90, p95, p99,
  p99.9 and max only.
- A stripe count other than 16.
