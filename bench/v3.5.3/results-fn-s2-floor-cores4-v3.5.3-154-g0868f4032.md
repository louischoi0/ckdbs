# FN-S2: scenario 5's mix at `cores = 4`, KDS at `group` beside PostgreSQL 18.7 on the same four CPUs

Measured on `wf-fn` at `0868f4032` (`v3.5.3-154-g0868f4032`), 2026-12-01
03:19 to 03:37 UTC (18 minutes), for
`instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md` FN-S2. The
engine is `a25bdd434`'s: `0868f4032` adds the harness change and the driver
and no engine source. **Its own series** (FN-R3): eqbench's hash moved at
FN-S1, so no delta is taken against EO's `cores = 1` cells or against the
two core-scaling files, and this file's figures are set beside FN-S3's
only.

## The run

| | |
|---|---|
| KDS | Release `kds_server` built at `a25bdd434`, a copy under `~/bench-runs/fn/bin` (sha256 `aebaa33cfb339ac6…`); `cores = 4` on CPUs 0 to 3, `durability = group`, `log_level = warn`, `buffer_pool_frames = 262144`, every other key at its default; a fresh data file a cell on xfs |
| PostgreSQL | 18.7 (Debian 18.7-1.pgdg13+5), `docker.io/library/postgres:18`, host network, at its defaults (`synchronous_commit = on`, `fsync = on`, `wal_sync_method = fdatasync`, `shared_buffers` 128 MiB); a fresh container a cell, every process of its cgroup pinned to CPUs 0 to 3; its data on the same xfs device, in the container's layer |
| Client | `eqbench` built at `0868f4032` (sha256 `6c7714235929633d…`), scenario 5, seed 1, on CPUs 16 to 23; the KDS client is eqbench's own KWP driver and the PostgreSQL client the `postgres` crate, both prepared statements over loopback TCP (`bench/README.md`, "A ratio against another engine names both clients") |
| Cells | warehouses 8 and 32, terminals 8 and 32; `alone=50 warmup=10 seconds=30` |
| Rounds | round 1: all four cells, KDS then PostgreSQL. Round 2, the order rotated: the two 32-terminal cells, PostgreSQL then KDS, **PostgreSQL in profile mode** (`pg_stat_statements`, `track_io_timing` and eqbench's 1 ms wait sampler, which is where its wait sample comes from). So PostgreSQL's two rounds differ by the instruments as well as by the run |
| Cut to fit the 20-minute stage budget (FN-R6) | the mix is 30 s, not the baseline's 40; the two 8-terminal cells have no second round, so they have no spread of their own - FN-S0's 12 runs of one cell spread 18 % of their median without the first run, and that is the floor read for them; the order's own cut (the 8-warehouse cells' second round) did not fit, because a 32-warehouse cell is 2 minutes, 74 to 99 s of it the load |
| Host | the shared workstation; load average 2.3 to 5.6 through the stage, most of it the cells' own; no build or test process ran; a PostgreSQL 17, a SQL Server and an Oracle container and three other KDS servers were up and idle |
| Not measured | PostgreSQL's WAL flushes a second (no `pg_stat_wal` delta was taken), so no transactions-a-sync figure stands beside KDS's; per-thread CPU (the snapshot needs a 33 s mix); `relaxed` (S4's) |

Every cell passed its five consistency checks with no failed transaction,
every KDS server was alive when eqbench returned, and none logged a stop
of its own (FN-S0's check).

## The floor

Throughput is the mix's, all kinds, operations a second. A spread is (max -
min) / mean of an engine's two rounds.

| warehouses | terminals | KDS tps r1 | KDS tps r2 | KDS spread | PG tps r1 (timed) | PG tps r2 (profile) | PG spread | KDS / PG, r1 | KDS / PG, means | larger spread |
|---|---|---|---|---|---|---|---|---|---|---|
| 8 | 8 | 3868 | - | - | 6554 | - | - | 0.59 | 0.59 | - |
| 8 | 32 | 3972 | 4656 | 16 % | 6306 | 6603 | 5 % | 0.63 | 0.67 | 16 % |
| 32 | 8 | 4649 | - | - | 6707 | - | - | 0.69 | 0.69 | - |
| 32 | 32 | 5068 | 4958 | 2 % | 6581 | 4559 | 36 % | 0.77 | 0.90 | 36 % |

| warehouses | terminals | KDS p50 / p95 / p99 ms, r1 | PG p50 / p95 / p99 ms, r1 | KDS server CPU µs/op, r1 | PG server CPU µs/op, r1 | KDS waits µs/op, r1 | KDS tx/sync, r1 | PG waits µs/op, r2 (sampled) |
|---|---|---|---|---|---|---|---|---|
| 8 | 8 | 0.92 / 11.01 / 14.20 | 0.75 / 2.40 / 11.79 | 438 | 316 | commit.wal_flush 1156, cpu.on_cpu 236, sched.run_queue 24 | 1.46 | - |
| 8 | 32 | 3.81 / 18.45 / 55.43 | 2.81 / 15.13 / 29.61 | 500 | 360 | commit.wal_flush 3643, sched.run_queue 887, app.lock_wait 869 | 1.76 | WALWrite 2150, transactionid 1035, WalSync 122, tuple 113 |
| 32 | 8 | 0.86 / 3.68 / 13.73 | 0.75 / 2.50 / 11.98 | 345 | 315 | commit.wal_flush 934, cpu.on_cpu 254, sched.run_queue 16 | 1.32 | - |
| 32 | 32 | 3.46 / 16.09 / 36.59 | 3.11 / 14.32 / 22.09 | 377 | 398 | commit.wal_flush 3133, sched.run_queue 1093, cpu.on_cpu 326 | 2.17 | WALWrite 6061, WalSync 209, ClientRead 103, CPU 75 |

## What the numbers say

1. **PostgreSQL is ahead in every cell at four cores.** Round 1's ratios
   are 0.59, 0.63, 0.69 and 0.77. Of the two cells with two rounds, 8
   warehouses at 32 terminals reads 0.67 of means with a larger spread of
   16 %: outside it, so KDS is about a third behind there (PostgreSQL runs
   about 1.5 times its rate). 32
   warehouses at 32 terminals reads 0.90 of means inside PostgreSQL's own
   36 % spread (its profiled round fell from 6,581 to 4,559): **no claim**
   by FN-Q5, though the two uninstrumented runs read 0.77. The two
   8-terminal cells have one run each; 0.59 and 0.69 are outside the 18 %
   floor borrowed from FN-S0.
2. **The hot-row reading holds for the wait, and its worth in rate is
   inside the spread.** From 8 to 32 warehouses KDS's lock wait goes from
   869 and 544 µs an operation to 0, and its rate from 3,972 and 4,656 to
   5,068 and 4,958: +28 % in round 1 and +6 % in round 2, +16 % of means,
   which is KDS's own 16 % spread at 8 warehouses. PostgreSQL waits on rows
   as well at 8 warehouses (`transactionid` 1,035 µs an operation, sampled)
   and runs 6,306 and 6,603 there. With the hot rows gone KDS is still
   behind in round 1 (0.77); the means (0.90) carry no claim (item 1).
3. **What binds KDS in all four cells is the wait for the commit's sync.**
   `commit.wal_flush` is the largest wait everywhere: 0.93 and 1.16 ms an
   operation at 8 terminals, 3.1 to 3.9 ms at 32. A device sync covers 1.3
   to 2.2 transactions (2,225 to 3,523 syncs a second). At 32 terminals a
   commit waits 3.8 to 4.0 ms for its flush while a sync completes every
   0.43 to 0.45 ms: **about nine sync periods a commit, with about 14 to 18
   commits waiting at any moment (syncs a second x transactions a sync x
   the mean wait, 92 % of the mix writing) and two released a sync.** A sync that
   covered the commits waiting when it began would release them in one or
   two periods. That is the reading FN-S5 takes forward; what makes a
   waiting commit miss the next sync is not shown here.
4. **KDS is not short of CPU at four cores**: 345 to 500 µs of server CPU
   an operation at 3,868 to 5,068 a second is 1.6 to 2.0 of the 4 CPUs.
   `sched.run_queue` is 0.77 to 1.1 ms an operation at 32 terminals all the
   same, so the reactors are queueing work while half the CPUs idle.
   PostgreSQL spends 315 to 398 µs an operation.
5. **PostgreSQL's own largest wait at 32 terminals is its `WALWrite`
   wait** (2.2 ms an operation at 8 warehouses, 6.1 ms at 32, in the
   profiled round). The engine's wait name is what is reported; what it
   holds across its flush is not claimed here (the order's §4).

## Every cell

Latencies in milliseconds. `p0` is the fastest operation.

| cell | engine | tps | load s | p0 | p25 | p50 | p95 | p99 | max | server CPU µs/op | failed | checks | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| r1-w32-t32-kds | kds | 5068 | 98.6 | 0.13 | 1.50 | 3.46 | 16.09 | 36.59 | 430.38 | 377 | 0 | 5/5 | rc 0 130s |
| r1-w32-t32-pg | pg | 6581 | 73.6 | 0.11 | 1.40 | 3.11 | 14.32 | 22.09 | 847.75 | 398 | 0 | 5/5 | rc 0 114s |
| r1-w32-t8-kds | kds | 4649 | 95.9 | 0.08 | 0.41 | 0.86 | 3.68 | 13.73 | 366.49 | 345 | 0 | 5/5 | rc 0 129s |
| r1-w32-t8-pg | pg | 6707 | 74.0 | 0.10 | 0.40 | 0.75 | 2.50 | 11.98 | 367.49 | 315 | 0 | 5/5 | rc 0 112s |
| r1-w8-t32-kds | kds | 3972 | 23.6 | 0.10 | 1.67 | 3.81 | 18.45 | 55.43 | 432.62 | 500 | 0 | 5/5 | rc 0 55s |
| r1-w8-t32-pg | pg | 6306 | 18.2 | 0.09 | 1.08 | 2.81 | 15.13 | 29.61 | 698.92 | 360 | 0 | 5/5 | rc 0 54s |
| r1-w8-t8-kds | kds | 3868 | 23.3 | 0.08 | 0.42 | 0.92 | 11.01 | 14.20 | 798.75 | 438 | 0 | 5/5 | rc 0 55s |
| r1-w8-t8-pg | pg | 6554 | 20.0 | 0.09 | 0.40 | 0.75 | 2.40 | 11.79 | 632.22 | 316 | 0 | 5/5 | rc 0 55s |
| r2-w32-t32-kds | kds | 4958 | 93.6 | 0.13 | 1.50 | 3.43 | 16.79 | 38.98 | 423.10 | 381 | 0 | 5/5 | rc 0 125s |
| r2-w32-t32-pg | pg | 4559 | 80.9 | 0.10 | 1.16 | 3.24 | 21.93 | 43.31 | 2283.34 | 390 | 0 | 5/5 | rc 0 121s |
| r2-w8-t32-kds | kds | 4656 | 24.2 | 0.11 | 1.64 | 3.63 | 17.02 | 30.66 | 431.63 | 360 | 0 | 5/5 | rc 0 55s |
| r2-w8-t32-pg | pg | 6603 | 20.2 | 0.11 | 1.10 | 2.81 | 14.91 | 25.42 | 579.50 | 363 | 0 | 5/5 | rc 0 58s |

| cell | kind | ops | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| r1-w32-t32-kds | delivery | 6165 | 2.27 | 7.44 | 9.51 | 20.26 | 54.90 | 429.90 |
| r1-w32-t32-kds | new-order | 67783 | 0.92 | 4.37 | 5.95 | 17.64 | 45.11 | 430.38 |
| r1-w32-t32-kds | new-order-rollback | 686 | 1.01 | 3.15 | 4.36 | 8.01 | 10.06 | 19.03 |
| r1-w32-t32-kds | order-status | 6107 | 0.13 | 0.62 | 0.85 | 4.85 | 19.07 | 384.58 |
| r1-w32-t32-kds | payment | 65145 | 0.35 | 1.25 | 1.62 | 12.01 | 33.52 | 430.02 |
| r1-w32-t32-kds | stock-level | 6182 | 0.25 | 0.82 | 1.03 | 4.16 | 13.51 | 370.97 |
| r1-w32-t32-pg | delivery | 8021 | 2.16 | 11.98 | 13.29 | 23.36 | 33.11 | 430.03 |
| r1-w32-t32-pg | new-order | 88143 | 0.72 | 3.76 | 5.03 | 15.05 | 21.18 | 655.57 |
| r1-w32-t32-pg | new-order-rollback | 874 | 0.52 | 2.65 | 3.66 | 6.51 | 8.27 | 38.82 |
| r1-w32-t32-pg | order-status | 8050 | 0.11 | 0.53 | 0.68 | 1.43 | 4.54 | 119.28 |
| r1-w32-t32-pg | payment | 84811 | 0.29 | 0.95 | 1.42 | 7.39 | 14.20 | 847.75 |
| r1-w32-t32-pg | stock-level | 7991 | 0.34 | 2.90 | 3.75 | 8.21 | 12.04 | 788.59 |
| r1-w32-t8-kds | delivery | 5669 | 1.51 | 2.20 | 2.43 | 12.80 | 16.98 | 365.20 |
| r1-w32-t8-kds | new-order | 62121 | 0.56 | 1.13 | 1.44 | 10.88 | 14.29 | 365.49 |
| r1-w32-t8-kds | new-order-rollback | 637 | 0.39 | 0.80 | 1.08 | 2.04 | 3.86 | 15.46 |
| r1-w32-t8-kds | order-status | 5524 | 0.08 | 0.14 | 0.23 | 0.59 | 10.28 | 88.43 |
| r1-w32-t8-kds | payment | 60020 | 0.25 | 0.38 | 0.43 | 1.43 | 12.44 | 366.49 |
| r1-w32-t8-kds | stock-level | 5567 | 0.15 | 0.29 | 0.34 | 0.75 | 3.21 | 51.78 |
| r1-w32-t8-pg | delivery | 8101 | 1.70 | 2.20 | 2.32 | 11.31 | 13.74 | 367.34 |
| r1-w32-t8-pg | new-order | 89958 | 0.59 | 0.98 | 1.23 | 3.41 | 12.37 | 367.48 |
| r1-w32-t8-pg | new-order-rollback | 939 | 0.39 | 0.67 | 0.90 | 1.46 | 1.95 | 3.00 |
| r1-w32-t8-pg | order-status | 8005 | 0.10 | 0.13 | 0.14 | 0.22 | 0.75 | 2.91 |
| r1-w32-t8-pg | payment | 86191 | 0.25 | 0.36 | 0.41 | 0.92 | 11.10 | 367.49 |
| r1-w32-t8-pg | stock-level | 8025 | 0.24 | 0.37 | 0.41 | 0.64 | 0.97 | 4.30 |
| r1-w8-t32-kds | delivery | 4842 | 2.12 | 6.65 | 11.29 | 25.04 | 146.06 | 432.62 |
| r1-w8-t32-kds | new-order | 53066 | 0.70 | 3.81 | 5.81 | 19.73 | 77.80 | 432.34 |
| r1-w8-t32-kds | new-order-rollback | 548 | 0.62 | 2.78 | 4.08 | 16.26 | 25.26 | 59.60 |
| r1-w8-t32-kds | order-status | 4818 | 0.10 | 0.49 | 0.70 | 10.95 | 13.67 | 382.81 |
| r1-w8-t32-kds | payment | 51004 | 0.29 | 1.29 | 2.00 | 15.21 | 33.83 | 431.33 |
| r1-w8-t32-kds | stock-level | 4891 | 0.20 | 0.62 | 0.80 | 7.77 | 13.39 | 87.42 |
| r1-w8-t32-pg | delivery | 7703 | 2.11 | 10.71 | 12.31 | 24.81 | 107.81 | 569.84 |
| r1-w8-t32-pg | new-order | 84233 | 0.66 | 2.98 | 4.38 | 15.51 | 28.85 | 562.66 |
| r1-w8-t32-pg | new-order-rollback | 843 | 0.52 | 2.07 | 3.19 | 6.37 | 13.42 | 90.87 |
| r1-w8-t32-pg | order-status | 7711 | 0.09 | 0.21 | 0.49 | 1.27 | 4.62 | 121.15 |
| r1-w8-t32-pg | payment | 81088 | 0.29 | 0.84 | 1.17 | 12.47 | 29.61 | 698.92 |
| r1-w8-t32-pg | stock-level | 7654 | 0.26 | 1.63 | 2.65 | 5.67 | 8.94 | 61.13 |
| r1-w8-t8-kds | delivery | 4710 | 1.55 | 2.20 | 2.50 | 13.10 | 17.17 | 430.51 |
| r1-w8-t8-kds | new-order | 51678 | 0.58 | 1.17 | 1.50 | 11.88 | 14.94 | 676.76 |
| r1-w8-t8-kds | new-order-rollback | 525 | 0.44 | 0.81 | 1.13 | 2.32 | 11.45 | 13.04 |
| r1-w8-t8-kds | order-status | 4591 | 0.08 | 0.14 | 0.23 | 0.73 | 10.50 | 44.92 |
| r1-w8-t8-kds | payment | 49921 | 0.24 | 0.38 | 0.44 | 2.09 | 11.90 | 798.75 |
| r1-w8-t8-kds | stock-level | 4639 | 0.16 | 0.27 | 0.32 | 0.78 | 10.34 | 415.79 |
| r1-w8-t8-pg | delivery | 7918 | 1.64 | 2.19 | 2.30 | 6.03 | 15.49 | 632.09 |
| r1-w8-t8-pg | new-order | 87863 | 0.61 | 0.98 | 1.23 | 2.96 | 12.48 | 594.62 |
| r1-w8-t8-pg | new-order-rollback | 914 | 0.38 | 0.68 | 0.92 | 1.41 | 1.83 | 8.00 |
| r1-w8-t8-pg | order-status | 7835 | 0.09 | 0.13 | 0.14 | 0.26 | 0.78 | 14.28 |
| r1-w8-t8-pg | payment | 84268 | 0.26 | 0.37 | 0.41 | 0.94 | 5.56 | 632.22 |
| r1-w8-t8-pg | stock-level | 7838 | 0.22 | 0.35 | 0.39 | 0.60 | 0.95 | 5.05 |
| r2-w32-t32-kds | delivery | 6007 | 2.51 | 6.94 | 9.37 | 21.64 | 79.41 | 418.43 |
| r2-w32-t32-kds | new-order | 66233 | 0.90 | 4.25 | 5.83 | 18.66 | 55.02 | 423.10 |
| r2-w32-t32-kds | new-order-rollback | 674 | 0.52 | 3.12 | 4.32 | 8.37 | 11.02 | 19.99 |
| r2-w32-t32-kds | order-status | 5998 | 0.13 | 0.62 | 0.84 | 5.32 | 21.94 | 411.16 |
| r2-w32-t32-kds | payment | 63789 | 0.30 | 1.23 | 1.63 | 11.92 | 33.09 | 418.98 |
| r2-w32-t32-kds | stock-level | 6055 | 0.25 | 0.81 | 1.04 | 4.03 | 21.33 | 418.95 |
| r2-w32-t32-pg | delivery | 5560 | 2.19 | 10.19 | 12.72 | 31.15 | 72.56 | 1884.56 |
| r2-w32-t32-pg | new-order | 61060 | 0.70 | 3.23 | 4.70 | 22.67 | 49.03 | 1884.62 |
| r2-w32-t32-pg | new-order-rollback | 615 | 0.55 | 1.44 | 2.39 | 5.70 | 8.81 | 24.55 |
| r2-w32-t32-pg | order-status | 5489 | 0.10 | 0.28 | 0.53 | 2.62 | 5.98 | 40.60 |
| r2-w32-t32-pg | payment | 58533 | 0.32 | 0.89 | 1.22 | 18.57 | 40.77 | 2283.34 |
| r2-w32-t32-pg | stock-level | 5596 | 0.28 | 1.11 | 2.46 | 6.13 | 9.40 | 58.13 |
| r2-w8-t32-kds | delivery | 5672 | 1.92 | 6.05 | 8.65 | 20.43 | 95.67 | 428.24 |
| r2-w8-t32-kds | new-order | 62212 | 0.75 | 3.62 | 5.15 | 18.23 | 43.97 | 431.63 |
| r2-w8-t32-kds | new-order-rollback | 629 | 0.63 | 2.61 | 3.51 | 7.51 | 11.50 | 15.01 |
| r2-w8-t32-kds | order-status | 5608 | 0.11 | 0.46 | 0.67 | 6.76 | 15.98 | 408.76 |
| r2-w8-t32-kds | payment | 59886 | 0.26 | 1.24 | 1.98 | 14.09 | 22.77 | 427.78 |
| r2-w8-t32-kds | stock-level | 5681 | 0.20 | 0.63 | 0.81 | 4.43 | 13.55 | 409.60 |
| r2-w8-t32-pg | delivery | 8032 | 2.05 | 11.04 | 12.74 | 25.40 | 110.75 | 579.50 |
| r2-w8-t32-pg | new-order | 88224 | 0.69 | 3.04 | 4.46 | 15.49 | 27.26 | 574.33 |
| r2-w8-t32-pg | new-order-rollback | 877 | 0.49 | 2.18 | 3.24 | 6.16 | 15.78 | 107.53 |
| r2-w8-t32-pg | order-status | 8066 | 0.11 | 0.19 | 0.49 | 1.12 | 2.89 | 34.61 |
| r2-w8-t32-pg | payment | 84928 | 0.30 | 0.86 | 1.18 | 12.02 | 20.52 | 572.21 |
| r2-w8-t32-pg | stock-level | 7991 | 0.22 | 1.64 | 2.54 | 5.48 | 7.27 | 20.42 |

| cell | breakdown, µs/op (the engine's own accounting) | waits, µs/op (largest first) | WAL: syncs/s, tx/sync, flush wait mean µs |
|---|---|---|---|
| r1-w32-t32-kds | commit 3133, execution 1383, parse_optimise 35, formatting_client 2 | commit.wal_flush 3133, sched.run_queue 1093, cpu.on_cpu 326, app.lock_wait 0, lock tuple U granted 0 | 2333, 2.17, 3863 |
| r1-w32-t32-pg | formatting_client 1 | - | - |
| r1-w32-t8-kds | commit 934, execution 238, parse_optimise 33, formatting_client 1 | commit.wal_flush 934, cpu.on_cpu 254, sched.run_queue 16, commit.ceiling_wait 0 | 3523, 1.32, 974 |
| r1-w32-t8-pg | formatting_client 1 | - | - |
| r1-w8-t32-kds | commit 3643, execution 1145, lock 869, parse_optimise 35, formatting_client 2 | commit.wal_flush 3643, sched.run_queue 887, app.lock_wait 869, cpu.on_cpu 294, lock tuple U granted 278 | 2251, 1.76, 3775 |
| r1-w8-t32-pg | formatting_client 2 | - | - |
| r1-w8-t8-kds | commit 1156, execution 227, parse_optimise 33, formatting_client 2 | commit.wal_flush 1156, cpu.on_cpu 236, sched.run_queue 24, app.lock_wait 0, lock tuple U granted 0 | 2644, 1.46, 1517 |
| r1-w8-t8-pg | formatting_client 1 | - | - |
| r2-w32-t32-kds | commit 3281, execution 1367, parse_optimise 35, formatting_client 2 | commit.wal_flush 3281, sched.run_queue 1079, cpu.on_cpu 324, lock tuple U granted 0, app.lock_wait 0 | 2225, 2.23, 4040 |
| r2-w32-t32-pg | commit 6272, execution 130, network 103, lock 66, disk_read 22, optimise 14, parse_optimise 14, formatting_client 2 | WALWrite 6061, WalSync 209, ClientRead 103, CPU 75, WALInsert 43 | - |
| r2-w8-t32-kds | commit 3894, execution 1034, lock 544, parse_optimise 35, formatting_client 2 | commit.wal_flush 3894, sched.run_queue 770, app.lock_wait 544, cpu.on_cpu 298, lock tuple U granted 149 | 2237, 2.08, 3844 |
| r2-w8-t32-pg | commit 2288, lock 1152, network 111, execution 76, optimise 14, parse_optimise 14, disk_read 2, formatting_client 1 | WALWrite 2150, transactionid 1035, WalSync 122, tuple 113, ClientRead 111 | - |
