# Goal run G1796799834719: C02 with the stock driver on both sides - KDS with the branch's four settings against PostgreSQL, and the settings against their defaults (`DEV-ASIS`)

[measured] **Engine-only, stock driver, archive windows (120 s + 600 s):
KDS with `leaf_division_cut = run`, `wal_sync_gap_us = 800`,
`wal_pool_bodies = 16` and `wal_update_delta = on` reads **1.58** (KDS 3,199 / 2,942 against PostgreSQL 1,984 / 1,899, rep scores; means 3,071 and 1,941; the lowest KDS rep over the highest PostgreSQL rep is 1.48, the highest over the lowest 1.68) times
PostgreSQL 17.12 in `PGS-0004`'s configuration (`DBC02-PGS-17.12-AD`), on
`goal-1796789189035-r2` with the binary of `04b8ccef0`
(`v3.6.28-14-g04b8ccef0`). The ratio of the means is 1.58.**
The goal's 2.0 is not reached.

**Preliminary.** 2 KDS and 2 PostgreSQL reps (complete as ordered (PG KDS PG KDS)), so the archive's CV factor is
not applied: it needs three reps a side. The rep score is the TPS times the
archive's failure, deadlock, abort and rt90 factors
(`registry/score.json`). The two reps of a side differ by 8.4 % (KDS) and 4.4 % (PostgreSQL).

[measured] **The four settings against their defaults, same binary, same
stock driver (screening: 120 s + 480 s, one rep each, order `sa sd`):
2,943 TPS against 2,423, +21.5 %**, the device writing 13.2 KB
a commit against 20.1.

This file follows
`results-goal-g1796799834719-c02-v3.6.28-13-ga79aa0f60.md`, whose KDS
cells ran goal run 1's patched driver and are **driver-inclusive**; no
figure of that file is multiplied with a figure of this one.

## Stamp

| | |
|---|---|
| Date and time executed | screening pair 2026-12-09 09:26 to 09:49 UTC (18:26 to 18:49 (KST)); decisive cells from 09:50 UTC (18:50 (KST)); this file written 2026-12-09 10:42 UTC |
| Branch | `goal/1796789189035/r2` (worktree `goal-1796789189035-r2`), head `b0bccedb4` when written |
| Binary | `kds_server_fix`: Release (`build-release`, target `kds_server`), built 09:24 UTC from the tree that became `04b8ccef0` (`git describe --tags` = `v3.6.28-14-g04b8ccef0`; the commit followed the build with no source change), sha256 `143700b3e05a2e15...`. The harness's `version.txt` repeats its config's string (`v3.6.28 (1ac95b5ce ...)`) and is not the binary's |
| Method | **`DEV-ASIS`**: the host's NVMe whatever its state; the harness's 2 s probe recorded and not gated on. Screening pair: 60 s idle before each cell (CLA's choice). Decisive cells: 30 s idle before each, the operator's instruction of 2026-12-09 (archive windows, two reps a side, interleaved, under the measurement lock) |
| Device | `nvme0n1` (Sandisk Optimus 5100 500GB), XFS on LVM |
| Host | Intel Core Ultra 7 270K Plus (hybrid), Linux 7.3.8-300.fc45; server on CPUs 0-7, driver on 8-11, collector on 12 (the archive's placement) |
| Harness | the private copy of `db-perf-archive` at `c52b168` (`harness/run.py`) the first results file describes; the archive's checkout was left as it is and nothing was published |
| Driver | **the archive's stock `oltpc`, unmodified, in every cell of this file**; KDS cells with the archive case's options (`--templates only-dlw`, `KDS-v3.6.28-AB`'s) |
| Scenario | the archive's C02: 1 warehouse, 16 terminals, seed 1. Decisive cells 120 s ramp-up + 600 s measured (the archive's); screening pair 120 s + 480 s (cut to fit one stage's 25-minute budget) |
| Cases | `d-pg-N` = `DBC02-PGS-17.12-AD` (PostgreSQL 17.12, `shared_buffers` 1 GB, P cores 0-7). `d-kds-N` and `sd-1` = `SD`: the archive's `KDS-v3.6.28-AB` settings + `leaf_division_cut = run`, `wal_sync_gap_us = 800`, `wal_pool_bodies = 16`, `wal_update_delta = on`. `sa-1` = `SA`: the same with the four at their defaults (`median`, 0, 4, `off`) |
| Order | decisive: `PG KDS PG KDS`, one harness run a cell, a cell started only if it could end by 10:50 UTC (every cell that was ordered ran). The lock was another session's from 09:49:07 to 09:50:40 UTC |
| Score | per rep: TPS times the archive's failure, deadlock, abort and rt90 factors. **The CV factor is not applied** |
| Percentiles | the driver reports p50, p90, p95, p99, p99.9 and max per transaction type; no p0 and no p25, so none is here |
| Waits | the harness samples no ASH; the wait table is the engine's wait statistics (`sys.wait_stats`), end less start of the window, microseconds a commit (KDS cells only) |
| Host quiet | every cell under the host's measurement lock (`mlock measure`); the guard column of each cell is in the first table |
| Raw | `bench/v3.6.28/archive/goal-g1796799834719-c02-v3.6.28-14-g04b8ccef0/` (cells `d-*`, `sa-1`, `sd-1`, the scripts, the suite's tail) |

## The decisive cells (stock driver, 120 s + 600 s)

| cell | side | TPS | score (rep) | device KB/commit | device write MiB/s | serialization aborts | deadlocks | failed | checks |
|---|---|---|---|---|---|---|---|---|---|
| `d-pg-1` | PostgreSQL 17.12, `PGS-17.12-AD` | 1,984 | 1,984 | 19.6 | 38.1 | 0 | 0 | 0 | true |
| `d-kds-1` | KDS, `SD` | 3,199 | 3,199 | 12.8 | 40.0 | 15 | 0 | 0 | true |
| `d-pg-2` | PostgreSQL 17.12, `PGS-17.12-AD` | 1,899 | 1,899 | 19.3 | 35.8 | 0 | 0 | 0 | true |
| `d-kds-2` | KDS, `SD` | 2,943 | 2,942 | 13.3 | 38.1 | 10 | 0 | 0 | true |

**Ratio (KDS over PostgreSQL, in-session cells only): 1.58** on the
means of the rep scores (3,071 over 1,941). PostgreSQL's in-session
cells are the denominator by the operator's instruction: the first
session's one cell read 2,203 TPS where the archive's three reps of the
same case read 2,484 to 2,664 (`db-perf-archive` at `c52b168`,
`DBC02-PGS-17.12-AD` r3), so the session's device gives less than the
archive's sessions did and nothing is read across the two.

Tail latency beside PostgreSQL's (ms; the reps of a side in the order
they ran):

| transaction | KDS p50 | PG p50 | KDS p99 | PG p99 | KDS p99.9 | PG p99.9 |
|---|---|---|---|---|---|---|
| NewOrder | 2.2 / 2.8 | 1.2 / 1.2 | 40 / 41 | 17 / 18 | 149 / 184 | 32 / 34 |
| Payment | 2.0 / 2.0 | 9.7 / 10.6 | 35 / 36 | 77 / 79 | 117 / 135 | 205 / 195 |
| OrderStatus | 1.0 / 1.0 | 0.2 / 0.2 | 25 / 25 | 34 / 35 | 94 / 126 | 72 / 72 |
| Delivery | 2.9 / 3.0 | 2.8 / 2.8 | 40 / 43 | 25 / 27 | 159 / 190 | 53 / 53 |
| StockLevel | 1.0 / 1.0 | 0.5 / 0.5 | 22 / 24 | 1 / 1 | 75 / 95 | 2 / 2 |

Every figure of every cell (the PostgreSQL cells have no log or wait
rows):

| cell | TPS | score (rep) | NOPM | serialization aborts | deadlocks | failed | checks | device write MiB/s | device KB/commit | device read MiB/s | server CPU µs/commit | probe syncs/s | load at start |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `d-pg-1` | 1,984 | 1,984 | 53,546 | 0 | 0 | 0 | true | 38.1 | 19.6 | 2.3 | 441 | 6255 | 3.6 |
| `d-kds-1` | 3,199 | 3,199 | 86,484 | 15 | 0 | 0 | true | 40.0 | 12.8 | 16.4 | 637 | 6755 | 1.2 |
| `d-pg-2` | 1,899 | 1,899 | 51,245 | 0 | 0 | 0 | true | 35.8 | 19.3 | 1.8 | 440 | 6522 | 2.4 |
| `d-kds-2` | 2,943 | 2,942 | 79,509 | 10 | 0 | 0 | true | 38.1 | 13.3 | 14.0 | 596 | 5602 | 1.3 |

| cell | log MiB/s | log KB/commit | row record B (collector core) | rolls | bodies built | taken from pool | pooled | overflowed (unlinked) | log syncs/s | syncs 8-16 ms | 16-131 ms | >= 131 ms | checkpoint pages/s (collector core) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `d-kds-1` | 21.1 | 6.75 | 121 | 198 | 14 | 184 | 193 | 4 | 382 | 17,012 | 3,933 | 80 | 1960 |
| `d-kds-2` | 19.8 | 6.90 | 123 | 186 | 11 | 174 | 178 | 1 | 355 | 16,430 | 4,426 | 112 | 1933 |

| cell | transaction | commits | p50 | p90 | p95 | p99 | p99.9 | max (ms) |
|---|---|---|---|---|---|---|---|---|
| `d-pg-1` | NewOrder | 535,464 | 1.240 | 8.868 | 14.226 | 17.182 | 31.786 | 709 |
| `d-pg-1` | Payment | 511,656 | 9.655 | 33.074 | 46.714 | 77.083 | 204.947 | 2581 |
| `d-pg-1` | OrderStatus | 47,609 | 0.181 | 0.423 | 0.776 | 34.184 | 71.655 | 121 |
| `d-pg-1` | Delivery | 47,979 | 2.783 | 16.025 | 18.107 | 24.723 | 52.714 | 596 |
| `d-pg-1` | StockLevel | 47,557 | 0.461 | 0.594 | 0.719 | 1.135 | 1.526 | 2 |
| `d-kds-1` | NewOrder | 864,839 | 2.173 | 15.123 | 17.422 | 40.095 | 149.358 | 1360 |
| `d-kds-1` | Payment | 824,397 | 2.003 | 14.893 | 16.916 | 34.559 | 116.703 | 1356 |
| `d-kds-1` | OrderStatus | 76,616 | 0.997 | 4.956 | 14.145 | 24.856 | 94.348 | 1058 |
| `d-kds-1` | Delivery | 77,019 | 2.925 | 15.485 | 18.045 | 39.826 | 158.641 | 690 |
| `d-kds-1` | StockLevel | 76,795 | 1.016 | 3.422 | 13.886 | 22.495 | 74.543 | 533 |
| `d-pg-2` | NewOrder | 512,449 | 1.244 | 11.967 | 14.693 | 17.578 | 34.368 | 536 |
| `d-pg-2` | Payment | 489,695 | 10.612 | 35.445 | 48.852 | 79.197 | 195.099 | 737 |
| `d-pg-2` | OrderStatus | 45,573 | 0.182 | 0.430 | 0.773 | 35.422 | 71.662 | 125 |
| `d-pg-2` | Delivery | 45,920 | 2.830 | 17.061 | 18.931 | 26.929 | 52.972 | 416 |
| `d-pg-2` | StockLevel | 45,486 | 0.462 | 0.596 | 0.739 | 1.177 | 1.570 | 2 |
| `d-kds-2` | NewOrder | 795,089 | 2.788 | 15.392 | 18.486 | 40.916 | 183.959 | 1571 |
| `d-kds-2` | Payment | 758,612 | 2.024 | 15.170 | 17.555 | 35.652 | 135.463 | 1570 |
| `d-kds-2` | OrderStatus | 70,496 | 1.001 | 11.191 | 14.359 | 25.460 | 125.941 | 1497 |
| `d-kds-2` | Delivery | 70,825 | 3.033 | 16.305 | 19.995 | 42.783 | 190.231 | 1570 |
| `d-kds-2` | StockLevel | 70,635 | 1.047 | 3.927 | 14.126 | 24.197 | 94.589 | 1390 |

| cell | `commit.wal_flush` | `app.lock_wait` | `cpu.on_cpu` | `sched.run_queue` | `sysio.wal_write` | `sysio.checkpoint` | `io.page_read` | `sysio.wal_roll` |
|---|---|---|---|---|---|---|---|---|
| `d-kds-1` | 7669 | 1080 | 911 | 111 | 44 | 17 | 3 | 0 |
| `d-kds-2` | 8643 | 1028 | 979 | 97 | 54 | 18 | 3 | 0 |

## The four settings against their defaults (screening, 120 s + 480 s)

| cell | TPS | score (rep) | NOPM | serialization aborts | deadlocks | failed | checks | device write MiB/s | device KB/commit | device read MiB/s | server CPU µs/commit | probe syncs/s | load at start |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `sa-1` | 2,423 | 2,423 | 65,442 | 6 | 0 | 0 | true | 47.5 | 20.1 | 13.1 | 939 | 13560 | 4.3 |
| `sd-1` | 2,943 | 2,942 | 79,497 | 13 | 0 | 0 | true | 38.0 | 13.2 | 16.3 | 595 | 4490 | 1.4 |

| cell | log MiB/s | log KB/commit | row record B (collector core) | rolls | bodies built | taken from pool | pooled | overflowed (unlinked) | log syncs/s | syncs 8-16 ms | 16-131 ms | >= 131 ms | checkpoint pages/s (collector core) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `sa-1` | 20.8 | 8.77 | 166 | 155 | 45 | 111 | 113 | 48 | 1342 | 16,110 | 2,461 | 78 | 1983 |
| `sd-1` | 19.5 | 6.79 | 121 | 146 | 15 | 132 | 143 | 1 | 353 | 12,747 | 3,889 | 73 | 1847 |

| cell | transaction | commits | p50 | p90 | p95 | p99 | p99.9 | max (ms) |
|---|---|---|---|---|---|---|---|---|
| `sa-1` | NewOrder | 523,536 | 3.027 | 16.278 | 18.271 | 37.800 | 180.022 | 1667 |
| `sa-1` | Payment | 499,913 | 3.459 | 16.921 | 18.769 | 36.816 | 221.731 | 1667 |
| `sa-1` | OrderStatus | 46,322 | 0.467 | 3.925 | 13.861 | 28.295 | 103.116 | 761 |
| `sa-1` | Delivery | 46,765 | 4.069 | 16.922 | 19.016 | 37.827 | 223.454 | 1228 |
| `sa-1` | StockLevel | 46,471 | 1.258 | 3.261 | 13.263 | 21.648 | 105.530 | 1666 |
| `sd-1` | NewOrder | 635,979 | 2.784 | 15.398 | 18.838 | 41.888 | 147.474 | 1475 |
| `sd-1` | Payment | 607,252 | 2.026 | 15.125 | 17.657 | 36.690 | 117.168 | 1462 |
| `sd-1` | OrderStatus | 56,311 | 1.001 | 11.174 | 14.413 | 25.435 | 82.360 | 1463 |
| `sd-1` | Delivery | 56,670 | 3.043 | 16.334 | 20.589 | 44.481 | 193.276 | 1074 |
| `sd-1` | StockLevel | 56,374 | 1.047 | 3.874 | 14.154 | 24.595 | 69.701 | 1449 |

| cell | `commit.wal_flush` | `app.lock_wait` | `cpu.on_cpu` | `sched.run_queue` | `sysio.wal_write` | `sysio.checkpoint` | `io.page_read` | `sysio.wal_roll` |
|---|---|---|---|---|---|---|---|---|
| `sa-1` | 9208 | 2122 | 1217 | 214 | 50 | 28 | 8 | 0 |
| `sd-1` | 8665 | 1025 | 966 | 99 | 50 | 16 | 4 | 0 |

- One rep each, order `sa sd`, so the pair is not balanced against the
  device's drift: the probe read 13,560 syncs/s before `sa-1` and 4,490
  before `sd-1`, which is against `sd`. The first results file's
  `za zd zd za` cells are the balanced reading of two of the four
  settings (+16.9 %, patched driver).
- `sd-1`'s log synced 353 times a second against 1,342 (`wal_sync_gap_us`),
  built 15 segment bodies against 45 (`wal_pool_bodies`), logged an update
  in 121 bytes against 166 (`wal_update_delta`), and its lock wait a commit
  fell from 2,122 to 1,025 µs.
- No type's p99.9 rose (NewOrder 180 -> 147 ms, Payment 222 -> 117 ms,
  Delivery 223 -> 193 ms); NewOrder's and Delivery's p99 rose (37.8 ->
  41.9 ms, 37.8 -> 44.5 ms) and OrderStatus's p90 rose from 3.9 to
  11.2 ms. Estimate: a read-only transaction's `COMMIT` parks until the
  durable LSN covers its snapshot (`wal.md` §6), so it waits out the gap
  as a writer's does (basis: the spec's text, not a measurement of this
  cell; confidence: medium).

## The gap and a reclaim (`04b8ccef0`), the suite and the kill -9 check

- `WalWriter::Pass` waited the sync gap out with a reclaim asked for; now
  a reclaim, pending or arriving, ends the gap (test
  `WalWriter.AReclaimEndsTheSyncGap`).
- Suite on that tree (Debug, `ctest -LE bs-nightly -j4`, 307 s, ended
  09:23 UTC): **6,192 of 6,193**; the one failure is
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
  which also fails at the base (BUG-001).
- kill -9 once with the four settings (`wal_sync_gap_us = 800`,
  `wal_update_delta = on` among them), stock driver, C02: the server was
  killed 40 s into the run and mounted again in 5 s; recovery scanned
  5,771,195 records (141,244 committed, 720 aborted, 8 rolled back, redo
  applied 1,424,456, 4 compensations) and the four consistency checks
  read true, with 991,616 order lines.

## Against this engine's previous number

The archive's `DBC02-KDS-v3.6.28-AA` (stock driver, `--templates only`,
three reps, `db-perf-archive` at `c52b168`) scores 2,859 (2,956 / 2,860 /
2,726 TPS) against `DBC02-PGS-17.12-AD`'s 2,613 (2,613 / 2,664 / 2,484):
1.09 inside the archive's own sessions. `sa-1` here (the settings at
their defaults, `only-dlw`) read 2,423 in a 480 s window; the session's
device is not the archive's sessions' and nothing is read across.

## Insight

In every KDS cell the commit's wait for the log is the largest wait (8.7
to 9.2 ms a commit in the screening pair) and the device's write rate
stays between 37 and 48 MiB/s whatever the engine sends it; throughput
moved with the bytes and the flushes a commit costs the device. The four
settings remove bytes and flushes that carry nothing a commit needs
(median cuts' split images, a sync for every few commits, zero-filled
segment bodies, an updated row's unchanged bytes): 20.1 -> 13.2 KB a
commit. What is left at 13.2 KB is the log's 6.8 KB and the checkpoint's
page writes; the checkpoint's share is the largest stream no change of
this goal has touched.

## What was cut

- A third rep a side and the CV factor: not in the time the run had.
- The 30 s checkpoint arm (`SH` = `SD` + `checkpoint_interval_ms = 30000`,
  `wal_pool_bodies = 32`): its cell was past one stage's 25-minute budget;
  bypass claim C2 to run it was denied, and it was not run.
- The screening pair's window was cut from 600 s to 480 s to fit that
  budget.
