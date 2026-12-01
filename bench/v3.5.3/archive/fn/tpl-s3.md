# FN-S3: scenario 5's mix at `cores = 8`, KDS at `group` beside PostgreSQL 18.7 on the same eight CPUs

Measured on `wf-fn` at `0868f4032` (`v3.5.3-154-g0868f4032`), 2026-12-01
03:37 to 03:56 UTC (19 minutes), for
`instructions/v3.2.0/workorder-fn-scenario-5-above-one-core.md` FN-S3. The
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

@@COMPARE@@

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

@@SUMMARY@@
