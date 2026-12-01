# FN-S2: scenario 5's mix at `cores = 4`, KDS at `group` beside PostgreSQL 18.7 on the same four CPUs

Measured on `wf-fn` at `0868f4032` (`v3.5.3-154-g0868f4032`), 2026-12-01
03:19 to 03:37 UTC (18 minutes), for
`instructions/v3.2.0/workorder-fn-scenario-5-above-one-core.md` FN-S2. The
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

@@COMPARE@@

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

@@SUMMARY@@
