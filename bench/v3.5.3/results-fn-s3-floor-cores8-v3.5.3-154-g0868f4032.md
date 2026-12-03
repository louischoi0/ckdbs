# FN-S3: scenario 5's mix at `cores = 8`, KDS at `group` beside PostgreSQL 18.7 on the same eight CPUs

Measured on `wf-fn` at `0868f4032` (`v3.5.3-154-g0868f4032`), 2026-12-01
03:37 to 03:56 UTC (19 minutes), for
`instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md` FN-S3. The
engine is `a25bdd434`'s and the harness and driver `0868f4032`'s; the
branch's head moved to `2646468ef` while the stage ran, by FN-S2's
documents and no build input. **FN's own series** (FN-R3): set beside
`results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md` and nothing else.

## The run

As FN-S2's, cell for cell, with `cores = 8`: KDS on CPUs 0 to 7 and
PostgreSQL's cgroup pinned to CPUs 0 to 7, eqbench on CPUs 16 to 23.

| | |
|---|---|
| KDS | Release `kds_server` built at `a25bdd434` (sha256 `aebaa33cfb339ac6…`), `cores = 8`, `durability = group`, `log_level = warn`, `buffer_pool_frames = 262144`; a fresh data file a cell on xfs |
| PostgreSQL | 18.7, `docker.io/library/postgres:18`, host network, at its defaults (`synchronous_commit = on`); a fresh container a cell |
| Client | `eqbench` built at `0868f4032` (sha256 `6c7714235929633d…`), scenario 5, seed 1; eqbench's KWP driver for KDS and the `postgres` crate for PostgreSQL, prepared statements over loopback TCP |
| Cells and rounds | warehouses 8 and 32, terminals 8 and 32, `alone=50 warmup=10 seconds=30`; round 1 all four cells, KDS then PostgreSQL; round 2 the two 32-terminal cells, PostgreSQL then KDS, PostgreSQL in profile mode (`pg_stat_statements`, `track_io_timing`, the 1 ms wait sampler) |
| Cut to fit the 20-minute stage budget (FN-R6) | as FN-S2: a 30 s mix, and no second round for the 8-terminal cells, whose floor is FN-S0's 18 % |
| Host | the shared workstation, each cell's load average in `archive/fn/s3/*/host.txt`; no build or test process ran |
| Not measured | PostgreSQL's WAL flushes a second; per-thread CPU (the snapshot needs a 33 s mix) |

Every cell passed its five consistency checks with no failed transaction;
every KDS server was alive when eqbench returned and none logged a stop of
its own.

## The floor

| warehouses | terminals | KDS tps r1 | KDS tps r2 | KDS spread | PG tps r1 (timed) | PG tps r2 (profile) | PG spread | KDS / PG, r1 | KDS / PG, means | larger spread |
|---|---|---|---|---|---|---|---|---|---|---|
| 8 | 8 | 3572 | - | - | 7227 | - | - | 0.49 | 0.49 | - |
| 8 | 32 | 4032 | 2698 | 40 % | 8722 | 7506 | 15 % | 0.46 | 0.41 | 40 % |
| 32 | 8 | 2696 | - | - | 7421 | - | - | 0.36 | 0.36 | - |
| 32 | 32 | 3783 | 3605 | 5 % | 8748 | 5815 | 40 % | 0.43 | 0.51 | 40 % |

| warehouses | terminals | KDS p50 / p95 / p99 ms, r1 | PG p50 / p95 / p99 ms, r1 | KDS server CPU µs/op, r1 | PG server CPU µs/op, r1 | KDS waits µs/op, r1 | KDS tx/sync, r1 | PG waits µs/op, r2 (sampled) |
|---|---|---|---|---|---|---|---|---|
| 8 | 8 | 0.92 / 11.29 / 14.47 | 0.62 / 2.25 / 11.88 | 454 | 248 | commit.wal_flush 1456, cpu.on_cpu 370, sched.run_queue 2 | 1.52 | - |
| 8 | 32 | 3.73 / 17.60 / 42.98 | 1.59 / 13.28 / 21.31 | 639 | 389 | commit.wal_flush 4941, cpu.on_cpu 637, app.lock_wait 557 | 2.20 | WALWrite 1997, transactionid 1116, tuple 184, ClientRead 148 |
| 32 | 8 | 0.98 / 11.87 / 22.11 | 0.62 / 2.34 / 11.89 | 473 | 249 | commit.wal_flush 2161, cpu.on_cpu 345, sched.run_queue 2 | 1.59 | - |
| 32 | 32 | 3.83 / 20.88 / 66.43 | 1.70 / 13.62 / 21.71 | 733 | 421 | commit.wal_flush 5076, cpu.on_cpu 781, sched.run_queue 725 | 1.85 | WALWrite 4459, WalSync 167, ClientRead 135, CPU 107 |

## What the numbers say

1. **At eight cores KDS runs at 0.36 to 0.51 of PostgreSQL's rate.** Round
   1 reads 0.49, 0.46, 0.36 and 0.43. The two cells with two rounds read
   0.41 and 0.51 of means with a larger spread of 40 % each (KDS's own at 8
   warehouses, 4,032 and 2,698; PostgreSQL's at 32, 8,748 and 5,815, its
   profiled round the lower): each ratio is further from 1 than its spread,
   so the claim stands for both. The one-round cells are outside FN-S0's
   18 %.
2. **Four more CPUs buy PostgreSQL 10 to 38 % and buy KDS nothing.**
   Beside FN-S2, round 1 to round 1: PostgreSQL goes 6,554 to 7,227, 6,306
   to 8,722, 6,707 to 7,421 and 6,581 to 8,748. KDS goes 3,868 to 3,572,
   3,972 to 4,032, 4,649 to 2,696 and 5,068 to 3,783. At 32 warehouses and
   32 terminals KDS's two rounds fall from 5,068 and 4,958 to 3,783 and
   3,605, 26 % of means, with spreads of 2 % and 5 %: **the eight-core
   server is slower than the four-core one there**, and at 32 warehouses
   and 8 terminals its one round falls 42 % (4,649 to 2,696), outside the
   18 % floor. The 8-terminal moves at 8 warehouses (PostgreSQL +10 %, KDS
   -8 %) and PostgreSQL's +11 % at 32 warehouses and 8 terminals are
   inside that floor and carry no claim.
3. **The bound is the same wait as at four cores, and longer.**
   `commit.wal_flush` is the largest wait in every cell: 1.5 and 2.2 ms an
   operation at 8 terminals, 4.9 to 9.0 ms at 32. The device syncs come
   less often than at four cores (1,007 to 2,344 a second against 2,225 to
   3,523) and cover about as many commits (1.5 to 2.7 transactions a sync
   against 1.3 to 2.2); a
   commit at 32 terminals waits 5.0 to 9.7 ms for its flush.
4. **A KDS operation costs more CPU at eight cores**: 454 to 733 µs against
   345 to 500 at four, 1.3 to 2.8 of the 8 CPUs.
   PostgreSQL spends 248 to 421 µs.
5. **The lock wait is where FN-S2 found it**: 557 and 516 µs an operation
   at 8 warehouses and 32 terminals, 0 at 32 warehouses. `sched.run_queue`
   is 0.4 to 0.7 ms an operation at 32 terminals and 2 µs at 8.
6. **PostgreSQL's largest wait at 32 terminals is `WALWrite`** (2.0 ms an
   operation at 8 warehouses, 4.5 ms at 32, profiled round), with
   `transactionid` 1.1 ms at 8 warehouses. The names are the engine's; what
   it holds across its flush is not claimed here.

## Every cell

Latencies in milliseconds. `p0` is the fastest operation.

| cell | engine | tps | load s | p0 | p25 | p50 | p95 | p99 | max | server CPU µs/op | failed | checks | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| r1-w32-t32-kds | kds | 3783 | 111.9 | 0.09 | 1.61 | 3.83 | 20.88 | 66.43 | 470.68 | 733 | 0 | 5/5 | rc 0 145s |
| r1-w32-t32-pg | pg | 8748 | 77.6 | 0.11 | 0.70 | 1.70 | 13.62 | 21.71 | 412.38 | 421 | 0 | 5/5 | rc 0 116s |
| r1-w32-t8-kds | kds | 2696 | 107.5 | 0.07 | 0.41 | 0.98 | 11.87 | 22.11 | 1075.17 | 473 | 0 | 5/5 | rc 0 139s |
| r1-w32-t8-pg | pg | 7421 | 76.8 | 0.08 | 0.35 | 0.62 | 2.34 | 11.89 | 679.72 | 249 | 0 | 5/5 | rc 0 113s |
| r1-w8-t32-kds | kds | 4032 | 27.7 | 0.08 | 1.67 | 3.73 | 17.60 | 42.98 | 1065.26 | 639 | 0 | 5/5 | rc 0 60s |
| r1-w8-t32-pg | pg | 8722 | 20.2 | 0.10 | 0.90 | 1.59 | 13.28 | 21.31 | 1413.69 | 389 | 0 | 5/5 | rc 0 56s |
| r1-w8-t8-kds | kds | 3572 | 23.8 | 0.07 | 0.41 | 0.92 | 11.29 | 14.47 | 617.88 | 454 | 0 | 5/5 | rc 0 56s |
| r1-w8-t8-pg | pg | 7227 | 19.7 | 0.08 | 0.35 | 0.62 | 2.25 | 11.88 | 379.51 | 248 | 0 | 5/5 | rc 0 57s |
| r2-w32-t32-kds | kds | 3605 | 107.4 | 0.10 | 1.57 | 3.84 | 19.98 | 64.91 | 556.89 | 717 | 0 | 5/5 | rc 0 140s |
| r2-w32-t32-pg | pg | 5815 | 73.1 | 0.10 | 0.69 | 1.79 | 17.21 | 40.75 | 1269.70 | 419 | 0 | 5/5 | rc 0 111s |
| r2-w8-t32-kds | kds | 2698 | 25.4 | 0.09 | 1.70 | 4.55 | 22.99 | 85.01 | 1293.76 | 672 | 0 | 5/5 | rc 0 58s |
| r2-w8-t32-pg | pg | 7506 | 17.6 | 0.10 | 0.90 | 1.58 | 13.50 | 23.72 | 1395.07 | 400 | 0 | 5/5 | rc 0 52s |

| cell | kind | ops | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| r1-w32-t32-kds | delivery | 4574 | 2.35 | 8.28 | 12.57 | 26.91 | 102.75 | 437.53 |
| r1-w32-t32-kds | new-order | 50579 | 0.67 | 4.36 | 7.07 | 22.48 | 82.84 | 466.43 |
| r1-w32-t32-kds | new-order-rollback | 523 | 0.62 | 3.19 | 4.33 | 9.95 | 14.74 | 17.00 |
| r1-w32-t32-kds | order-status | 4609 | 0.09 | 0.43 | 0.72 | 11.68 | 33.32 | 438.04 |
| r1-w32-t32-kds | payment | 48563 | 0.31 | 1.06 | 1.65 | 14.85 | 53.93 | 470.68 |
| r1-w32-t32-kds | stock-level | 4663 | 0.18 | 1.76 | 2.10 | 11.16 | 31.36 | 404.12 |
| r1-w32-t32-pg | delivery | 10593 | 1.86 | 6.64 | 7.30 | 19.77 | 29.26 | 411.50 |
| r1-w32-t32-pg | new-order | 116855 | 0.66 | 2.03 | 2.78 | 14.37 | 23.21 | 412.30 |
| r1-w32-t32-pg | new-order-rollback | 1136 | 0.56 | 1.41 | 1.93 | 3.51 | 6.51 | 11.92 |
| r1-w32-t32-pg | order-status | 10660 | 0.11 | 0.20 | 0.28 | 0.80 | 3.32 | 21.44 |
| r1-w32-t32-pg | payment | 112686 | 0.30 | 0.58 | 0.71 | 11.31 | 17.46 | 412.38 |
| r1-w32-t32-pg | stock-level | 10609 | 0.24 | 1.27 | 1.70 | 3.67 | 5.64 | 67.35 |
| r1-w32-t8-kds | delivery | 3253 | 1.49 | 2.14 | 2.49 | 14.36 | 33.50 | 1074.72 |
| r1-w32-t8-kds | new-order | 36026 | 0.61 | 1.12 | 1.47 | 12.46 | 29.90 | 1075.17 |
| r1-w32-t8-kds | new-order-rollback | 351 | 0.43 | 0.78 | 1.04 | 2.30 | 4.96 | 8.53 |
| r1-w32-t8-kds | order-status | 3168 | 0.07 | 0.13 | 0.21 | 1.62 | 11.67 | 74.95 |
| r1-w32-t8-kds | payment | 34864 | 0.24 | 0.37 | 0.42 | 10.71 | 17.21 | 1074.48 |
| r1-w32-t8-kds | stock-level | 3229 | 0.16 | 0.39 | 0.52 | 1.39 | 11.21 | 96.75 |
| r1-w32-t8-pg | delivery | 8955 | 1.50 | 1.69 | 1.76 | 5.81 | 15.46 | 340.09 |
| r1-w32-t8-pg | new-order | 99538 | 0.52 | 0.77 | 0.97 | 3.10 | 12.67 | 679.72 |
| r1-w32-t8-pg | new-order-rollback | 1053 | 0.35 | 0.51 | 0.69 | 1.01 | 1.82 | 7.99 |
| r1-w32-t8-pg | order-status | 8848 | 0.08 | 0.11 | 0.12 | 0.20 | 1.02 | 2.45 |
| r1-w32-t8-pg | payment | 95406 | 0.23 | 0.29 | 0.35 | 1.17 | 8.05 | 679.58 |
| r1-w32-t8-pg | stock-level | 8821 | 0.22 | 0.34 | 0.38 | 0.62 | 1.24 | 3.76 |
| r1-w8-t32-kds | delivery | 4917 | 2.32 | 6.57 | 11.34 | 20.50 | 73.86 | 1065.19 |
| r1-w8-t32-kds | new-order | 53875 | 0.76 | 3.50 | 5.56 | 18.43 | 66.44 | 1065.22 |
| r1-w8-t32-kds | new-order-rollback | 556 | 0.64 | 2.44 | 3.39 | 8.03 | 10.50 | 15.45 |
| r1-w8-t32-kds | order-status | 4911 | 0.08 | 0.31 | 0.49 | 10.59 | 21.94 | 1063.04 |
| r1-w8-t32-kds | payment | 51776 | 0.27 | 1.04 | 2.04 | 14.97 | 33.50 | 1065.26 |
| r1-w8-t32-kds | stock-level | 4946 | 0.22 | 1.41 | 1.70 | 6.31 | 13.57 | 357.69 |
| r1-w8-t32-pg | delivery | 10561 | 1.98 | 4.09 | 6.09 | 18.76 | 41.83 | 540.66 |
| r1-w8-t32-pg | new-order | 116495 | 0.70 | 1.47 | 2.08 | 13.67 | 22.15 | 1345.24 |
| r1-w8-t32-pg | new-order-rollback | 1131 | 0.51 | 1.01 | 1.42 | 3.99 | 13.86 | 20.96 |
| r1-w8-t32-pg | order-status | 10620 | 0.10 | 0.16 | 0.18 | 0.61 | 1.75 | 11.19 |
| r1-w8-t32-pg | payment | 112299 | 0.30 | 0.64 | 1.06 | 12.46 | 20.63 | 1413.69 |
| r1-w8-t32-pg | stock-level | 10580 | 0.27 | 0.44 | 0.53 | 2.27 | 3.93 | 18.89 |
| r1-w8-t8-kds | delivery | 4323 | 1.49 | 2.14 | 2.57 | 13.29 | 19.29 | 616.65 |
| r1-w8-t8-kds | new-order | 47737 | 0.57 | 1.10 | 1.42 | 11.91 | 17.01 | 617.88 |
| r1-w8-t8-kds | new-order-rollback | 484 | 0.43 | 0.77 | 1.06 | 2.08 | 3.22 | 4.91 |
| r1-w8-t8-kds | order-status | 4223 | 0.07 | 0.12 | 0.18 | 1.13 | 10.97 | 89.01 |
| r1-w8-t8-kds | payment | 46138 | 0.24 | 0.36 | 0.41 | 3.15 | 12.94 | 448.41 |
| r1-w8-t8-kds | stock-level | 4274 | 0.16 | 0.36 | 0.49 | 1.46 | 10.99 | 419.86 |
| r1-w8-t8-pg | delivery | 8737 | 1.45 | 1.67 | 1.73 | 11.59 | 13.71 | 377.76 |
| r1-w8-t8-pg | new-order | 96999 | 0.52 | 0.77 | 0.96 | 3.37 | 12.20 | 379.51 |
| r1-w8-t8-pg | new-order-rollback | 1022 | 0.37 | 0.51 | 0.69 | 1.02 | 2.21 | 4.91 |
| r1-w8-t8-pg | order-status | 8623 | 0.08 | 0.11 | 0.11 | 0.21 | 1.03 | 2.74 |
| r1-w8-t8-pg | payment | 92907 | 0.24 | 0.30 | 0.35 | 1.11 | 11.16 | 379.20 |
| r1-w8-t8-pg | stock-level | 8604 | 0.21 | 0.33 | 0.37 | 0.62 | 1.35 | 4.49 |
| r2-w32-t32-kds | delivery | 4350 | 2.63 | 8.55 | 13.15 | 23.42 | 108.95 | 556.88 |
| r2-w32-t32-kds | new-order | 48181 | 0.86 | 4.34 | 7.43 | 21.94 | 91.37 | 556.89 |
| r2-w32-t32-kds | new-order-rollback | 500 | 0.81 | 2.90 | 4.07 | 9.44 | 13.08 | 25.78 |
| r2-w32-t32-kds | order-status | 4367 | 0.10 | 0.43 | 0.69 | 11.47 | 25.23 | 550.88 |
| r2-w32-t32-kds | payment | 46339 | 0.31 | 1.04 | 1.60 | 14.36 | 44.66 | 555.09 |
| r2-w32-t32-kds | stock-level | 4424 | 0.26 | 1.70 | 2.01 | 11.05 | 22.53 | 416.13 |
| r2-w32-t32-pg | delivery | 7111 | 1.97 | 6.20 | 8.09 | 24.46 | 44.87 | 1268.31 |
| r2-w32-t32-pg | new-order | 77613 | 0.75 | 1.96 | 2.91 | 18.69 | 44.75 | 1269.70 |
| r2-w32-t32-pg | new-order-rollback | 769 | 0.39 | 1.18 | 1.61 | 3.26 | 5.09 | 8.90 |
| r2-w32-t32-pg | order-status | 7071 | 0.10 | 0.18 | 0.25 | 0.95 | 2.84 | 8.75 |
| r2-w32-t32-pg | payment | 74819 | 0.31 | 0.56 | 0.72 | 15.55 | 39.01 | 1269.53 |
| r2-w32-t32-pg | stock-level | 7079 | 0.27 | 0.68 | 1.31 | 3.28 | 4.70 | 10.95 |
| r2-w8-t32-kds | delivery | 3255 | 2.57 | 7.77 | 13.02 | 28.42 | 186.08 | 1293.19 |
| r2-w8-t32-kds | new-order | 35941 | 0.88 | 3.90 | 10.78 | 25.23 | 95.54 | 1293.76 |
| r2-w8-t32-kds | new-order-rollback | 379 | 0.54 | 2.44 | 3.51 | 9.06 | 14.61 | 16.34 |
| r2-w8-t32-kds | order-status | 3304 | 0.09 | 0.32 | 0.53 | 13.78 | 34.91 | 1048.28 |
| r2-w8-t32-kds | payment | 34780 | 0.28 | 1.06 | 2.20 | 22.68 | 73.84 | 1293.50 |
| r2-w8-t32-kds | stock-level | 3326 | 0.21 | 1.34 | 1.64 | 12.87 | 34.87 | 685.37 |
| r2-w8-t32-pg | delivery | 9076 | 1.98 | 3.89 | 6.23 | 19.67 | 102.45 | 989.80 |
| r2-w8-t32-pg | new-order | 100314 | 0.66 | 1.46 | 2.04 | 13.71 | 25.56 | 1285.49 |
| r2-w8-t32-pg | new-order-rollback | 998 | 0.50 | 1.04 | 1.42 | 4.06 | 13.10 | 17.98 |
| r2-w8-t32-pg | order-status | 9134 | 0.10 | 0.16 | 0.18 | 0.58 | 2.04 | 10.70 |
| r2-w8-t32-pg | payment | 96552 | 0.30 | 0.63 | 1.05 | 12.60 | 21.83 | 1395.07 |
| r2-w8-t32-pg | stock-level | 9127 | 0.25 | 0.44 | 0.52 | 2.07 | 3.48 | 11.83 |

| cell | breakdown, µs/op (the engine's own accounting) | waits, µs/op (largest first) | WAL: syncs/s, tx/sync, flush wait mean µs |
|---|---|---|---|
| r1-w32-t32-kds | commit 5076, execution 1468, parse_optimise 38, formatting_client 2 | commit.wal_flush 5076, cpu.on_cpu 781, sched.run_queue 725 | 2041, 1.85, 4978 |
| r1-w32-t32-pg | formatting_client 2 | - | - |
| r1-w32-t8-kds | commit 2161, execution 310, parse_optimise 37, formatting_client 2 | commit.wal_flush 2161, cpu.on_cpu 345, sched.run_queue 2 | 1693, 1.59, 2444 |
| r1-w32-t8-pg | formatting_client 1 | - | - |
| r1-w8-t32-kds | commit 4941, execution 1051, lock 557, parse_optimise 37, formatting_client 2 | commit.wal_flush 4941, cpu.on_cpu 637, app.lock_wait 557, sched.run_queue 451, lock tuple U granted 370 | 1837, 2.20, 5295 |
| r1-w8-t32-pg | formatting_client 2 | - | - |
| r1-w8-t8-kds | commit 1456, execution 336, parse_optimise 36, formatting_client 2 | commit.wal_flush 1456, cpu.on_cpu 370, sched.run_queue 2, app.lock_wait 0, lock tuple U granted 0 | 2344, 1.52, 1599 |
| r1-w8-t8-pg | formatting_client 1 | - | - |
| r2-w32-t32-kds | commit 5686, execution 1377, parse_optimise 38, formatting_client 2 | commit.wal_flush 5686, cpu.on_cpu 739, sched.run_queue 676, lock tuple U granted 0, app.lock_wait 0 | 1598, 2.26, 6216 |
| r2-w32-t32-pg | commit 4627, execution 149, network 135, optimise 14, parse_optimise 14, lock 9, disk_read 5, formatting_client 2 | WALWrite 4459, WalSync 167, ClientRead 135, CPU 107, WALInsert 4 | - |
| r2-w8-t32-kds | commit 8998, execution 965, lock 516, parse_optimise 38, formatting_client 2 | commit.wal_flush 8998, cpu.on_cpu 602, app.lock_wait 516, lock tuple U granted 485, sched.run_queue 401 | 1007, 2.68, 9723 |
| r2-w8-t32-pg | commit 2119, lock 1303, network 148, execution 45, optimise 14, parse_optimise 14, formatting_client 1, disk_read 1 | WALWrite 1997, transactionid 1116, tuple 184, ClientRead 148, CPU 108 | - |
