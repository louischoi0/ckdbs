# FN-S3a: scenario 5's mix at `cores = 4` and 32 terminals under an added round trip of 0, 200 and 600 µs, KDS at `group` beside PostgreSQL 18.7

Measured on `wf-fn` with the drivers of `a110d5e0c`
(`v3.5.3-174-ga110d5e0c`), 2026-12-01 04:55 to 05:11 UTC (15 minutes), for
`instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md` FN-S3a
(FN-R8, FN-Q8). The engine is `a25bdd434`'s. **A series of its own**: every
cell runs inside a private network namespace, with `ash_interval_ms = 100`
and a reader beside the client, so a cell here is compared with the cells
of this file at the same setting and with no other (FN-R8); FN-S2's rounds
of the same two cells are quoted once, to place the 0 µs cells.

## The run

| | |
|---|---|
| KDS | Release `kds_server` built at `a25bdd434`, a copy under `~/bench-runs/fn/bin` (sha256 `aebaa33cfb339ac6…`); `cores = 4` on CPUs 0 to 3, `durability = group`, `log_level = warn`, `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a fresh data file a cell on `/dev/mapper/fedora-root`, xfs |
| PostgreSQL | 18.7 (Debian 18.7-1.pgdg13+5), at its defaults (`synchronous_commit = on`, `fsync = on`, `wal_sync_method = fdatasync`, `shared_buffers` 128 MiB), a fresh rootless container a cell started inside the cell's namespace with `--network host`, its cgroup pinned to CPUs 0 to 3; timed mode (no `pg_stat_statements`, no 1 ms sampler) |
| Client | `eqbench` (sha256 `6c7714235929633d…`), scenario 5, seed 1, 32 terminals, on CPUs 16 to 23; `alone=50 warmup=10 seconds=30` |
| The round trip | `tools/rtt_arm.sh`: `netem delay` of half the added round trip on the namespace's `lo`, set over rtnetlink. **No root and no `tc`**: each cell runs under `archive/fn/ns.sh` (`podman unshare unshare -n`), so the delay is on a loopback only the cell's server, client and container use, and the host's loopback is never delayed. Measured before each cell by 2,000 one-byte request-replies over the cell's port: 5.0 to 6.9 µs with no qdisc, 215.7 to 217.6 µs at an added 200, 615.8 and 641.8 µs at an added 600 |
| Where the delay applies | **from the first timed phase to the cell's end; the load runs without it** (a departure from FN-R8's "for the cell's duration", made so that a load of 74 to 99 s does not grow with the setting). The alone phases, the mix and the five checks run under it |
| Cells | warehouses 8 and 32; added round trips 0, 200 and 600 µs; one round, the engine order rotated a setting |
| Cut to fit the 20-minute stage budget (FN-R6) | the two 32-warehouse cells at 600 µs are not run (the order's own first cut); one round, so no cell has a spread of its own - FN-S2's two rounds of these cells spread 16 % (8 warehouses) and 36 % (32 warehouses), and those are the floors read here |
| Waits | every cell ran once and is its own last run (`bench/README.md`): KDS's `sys.ash` at 10 Hz with the deltas of `sys.wait_stats`, `sys.wait_histogram` and `sys.lock_waits` over a 28 s window inside the mix; PostgreSQL's client backends from `pg_stat_activity` at 10 Hz by one `psql` session in the container |
| Host | the shared workstation; governor `powersave`; load average 1.9 to 9.3 at the cells' starts and ends, the cells' own a part of it; no build or test process at any cell's start or end (the one line a `host.txt` holds is this session's own shell, whose command text matched the pattern) |
| Not measured | 32 warehouses at 600 µs; a second round; PostgreSQL's WAL flushes a second; loss, jitter and a real NIC (the order's §4) |

Every cell passed its five consistency checks with no failed transaction;
every round trip asked for was armed; every KDS server was alive when
eqbench returned and none logged a stop of its own.

## What it shows

1. **A round trip of 200 µs halves both engines at 8 warehouses, and 600 µs
   takes KDS to 0.28 and PostgreSQL to 0.19 of their 0 µs rates.** KDS reads 4,229, 2,141 and 1,197
   tps; PostgreSQL 5,812, 2,868 and 1,131. The shortest transaction of the
   mix goes from 0.09 ms to 0.96 and 2.57 ms in KDS (0.09, 1.04 and 2.67 ms
   in PostgreSQL): four round trips, each paid in full. Server CPU an
   operation does not move (353 to 358 µs for KDS). So at these settings
   the mix measures the client's round trips, and the engines converge.
2. **The ratio does not hold: 0.73 at 0 µs, 0.75 at 200 µs, 1.06 at 600 µs
   (8 warehouses).** The move from 0.73 to 1.06 is larger than the cell's
   16 % floor; that KDS is ahead at 600 µs is not claimed (1.06 is inside
   it). PostgreSQL's lead at loopback is not there at an added 600 µs;
   where inside a transaction the lead lies is not measured here.
3. **The row lock wait grows with the round trip, in both engines.** KDS's
   `app.lock_wait` is 524 µs an operation at 0 µs, 1,652 µs at 200 and
   4,641 µs at 600, where it is level with `commit.wal_flush` (4,072 µs, 14 %
   apart, inside the floor) and is 39 % of the sampled session time; the waits `sys.lock_waits` still held
   average 1.27, 3.70 and 9.76 ms. PostgreSQL's backends waiting on
   `Lock:transactionid` are 10.7, 6.8 and 6.2 a sample - over the rate, 1.8,
   2.4 and 5.5 ms an operation - while those idle in a
   transaction waiting for the client rise from 1.1 to 16.2 and 19.4: at
   600 µs three backends in five sit in an open transaction waiting for the
   next statement. At 32 warehouses KDS waits for a row lock 1 and 3 times
   in the window and PostgreSQL's `Lock:transactionid` reads 0.0.
4. **At 600 µs the commit's sync is level with the row lock wait where
   rows are hot, and stays first where they are not.** KDS's
   `commit.wal_flush` is 65 %, 68 % and 36 % of the sampled session time at
   8 warehouses and 72 % and 77 % at 32. PostgreSQL's backends on
   `LWLock:WALWrite` fall from 15.9 to 5.4 and 3.8 (8 warehouses) and from
   28.0 to 9.8 (32).
5. **The 32-warehouse KDS cell at 0 µs is low, and the rows that rest on it
   carry no claim.** It reads 3,081 tps where FN-S2's two rounds of the
   same cell read 5,068 and 4,958, with `commit.wal_flush` at 7,387 µs an operation against 3,133 to
   3,281 µs there, and it began at a load average of 9.0. It
   is one round. So "KDS at 0.85 of its 0 µs cell at 200 µs" and the 0.63
   and 0.76 ratios at 32 warehouses are reported and not read: against
   FN-S2's mean the 200 µs cell would be 0.52 of 0 µs. PostgreSQL's 0 µs
   cells read 5,812 and 4,900 where FN-S2's timed rounds read 6,306 and
   6,581; the instruments differ (the namespace, the 10 Hz reader).

**For FS** (FS-R7): the hold anatomy has its settings - at an added 200 µs
KDS's lock wait is 3.2 times loopback's and at 600 µs 8.9 times, on the
same cell and with no change in the server's CPU an operation.

## Tables

### the cells

| warehouses | added round trip | round trip measured before the cell, p50 (KDS cell, PG cell) | KDS | PostgreSQL | KDS / PG | KDS of its 0 us cell | PG of its 0 us cell |
|---|---|---|---|---|---|---|---|
| 8 | 0 µs | 5.0 µs, 6.9 µs | 4,229 tps | 5,812 tps | 0.73 | 1.00 | 1.00 |
| 8 | 200 µs | 217.6 µs, 215.7 µs | 2,141 tps | 2,868 tps | 0.75 | 0.51 | 0.49 |
| 8 | 600 µs | 615.8 µs, 641.8 µs | 1,197 tps | 1,131 tps | 1.06 | 0.28 | 0.19 |
| 32 | 0 µs | 6.9 µs, 6.1 µs | 3,081 tps | 4,900 tps | 0.63 | 1.00 | 1.00 |
| 32 | 200 µs | 216.5 µs, 217.3 µs | 2,618 tps | 3,426 tps | 0.76 | 0.85 | 0.70 |

### latency of the mix, all kinds

| warehouses | added round trip | engine | p0 | p25 | p50 | p95 | p99 | mean | server CPU an operation | client CPU an operation |
|---|---|---|---|---|---|---|---|---|---|---|
| 8 | 0 µs | kds | 0.09 ms | 1.57 ms | 3.51 ms | 17.34 ms | 44.18 ms | 7.57 ms | 353 µs | 98 µs |
| 8 | 0 µs | pg | 0.09 ms | 0.81 ms | 1.52 ms | 19.18 ms | 62.76 ms | 5.50 ms | 351 µs | 145 µs |
| 8 | 200 µs | kds | 0.96 ms | 3.24 ms | 11.67 ms | 27.13 ms | 84.45 ms | 14.94 ms | 356 µs | 110 µs |
| 8 | 200 µs | pg | 1.04 ms | 3.36 ms | 9.29 ms | 24.81 ms | 37.16 ms | 11.15 ms | 323 µs | 142 µs |
| 8 | 600 µs | kds | 2.57 ms | 7.94 ms | 22.88 ms | 57.08 ms | 94.45 ms | 26.69 ms | 358 µs | 209 µs |
| 8 | 600 µs | pg | 2.67 ms | 9.00 ms | 23.30 ms | 63.29 ms | 130.56 ms | 28.23 ms | 368 µs | 238 µs |
| 32 | 0 µs | kds | 0.10 ms | 1.71 ms | 4.34 ms | 23.86 ms | 92.37 ms | 10.38 ms | 363 µs | 113 µs |
| 32 | 0 µs | pg | 0.11 ms | 1.06 ms | 2.80 ms | 19.39 ms | 45.10 ms | 6.53 ms | 363 µs | 156 µs |
| 32 | 200 µs | kds | 0.98 ms | 2.28 ms | 7.80 ms | 25.07 ms | 88.46 ms | 12.22 ms | 361 µs | 109 µs |
| 32 | 200 µs | pg | 1.05 ms | 2.22 ms | 7.34 ms | 22.83 ms | 28.63 ms | 9.34 ms | 338 µs | 143 µs |

### the row lock wait and the commit wait

| warehouses | added round trip | KDS `app.lock_wait` an operation | KDS `commit.wal_flush` an operation | KDS lock waits in the window, of the 16,384 rows `sys.lock_waits` holds (n, mean, max) | PG backends waiting on `Lock:transactionid` (mean a sample, of the 32 terminals' and one more session the harness holds) | PG on `LWLock:WALWrite` | PG `idle in transaction`, `ClientRead` |
|---|---|---|---|---|---|---|---|
| 8 | 0 µs | 524 µs | 4,695 µs | 16,384, 1.27 ms, 19.8 ms | 10.7 | 15.9 | 1.1 |
| 8 | 200 µs | 1,652 µs | 6,673 µs | 16,384, 3.70 ms, 93.7 ms | 6.8 | 5.4 | 16.2 |
| 8 | 600 µs | 4,641 µs | 4,072 µs | 14,949, 9.76 ms, 111.9 ms | 6.2 | 3.8 | 19.4 |
| 32 | 0 µs | 0 µs | 7,387 µs | 1, 1.61 ms, 1.6 ms | 0.0 | 28.0 | 1.4 |
| 32 | 200 µs | 0 µs | 5,443 µs | 3, 4.95 ms, 5.8 ms | 0.0 | 9.8 | 18.5 |

### Waits (last run): every cell ran once and is its own last run

| cell | tps | window | `sys.ash` samples (instants a core; late) | by class | top events | `sys.wait_stats`, all cores, an operation (top 5) | `ash_busy` / `ash_dropped` / `lock_waits_dropped` |
|---|---|---|---|---|---|---|---|
| w8-rtt0-kds | 4,229 tps | 28.0 s | 8,483 (0: 280, 1: 280, 2: 279, 3: 280; 0) | Commit 65 %, CPU 27 %, Application 8 %, System I/O 1 % | WAITING `commit.wal_flush` 65 %, RUNNABLE `cpu.on_cpu` 27 %, WAITING `app.lock_wait` 8 %, WAITING `sysio.wal_write` 0 % | `commit.wal_flush` 4,718 µs, `idle.background` 941 µs, `sched.run_queue` 741 µs, `app.lock_wait` 521 µs, `cpu.on_cpu` 297 µs | 0 / 0 / 0 |
| w8-rtt200-kds | 2,141 tps | 28.0 s | 5,987 (0: 278, 1: 280, 2: 275, 3: 277; 0) | Commit 68 %, Application 17 %, CPU 14 %, System I/O 1 % | WAITING `commit.wal_flush` 68 %, WAITING `app.lock_wait` 17 %, RUNNABLE `cpu.on_cpu` 14 %, WAITING `sysio.wal_write` 0 % | `commit.wal_flush` 6,911 µs, `idle.background` 1,838 µs, `app.lock_wait` 1,635 µs, `cpu.on_cpu` 238 µs, `sched.run_queue` 68 µs | 0 / 0 / 0 |
| w8-rtt600-kds | 1,197 tps | 28.0 s | 3,936 (0: 278, 1: 275, 2: 274, 3: 278; 0) | Application 39 %, Commit 36 %, CPU 25 %, System I/O 1 % | WAITING `app.lock_wait` 39 %, WAITING `commit.wal_flush` 36 %, RUNNABLE `cpu.on_cpu` 25 %, WAITING `sysio.wal_write` 0 % | `app.lock_wait` 4,611 µs, `commit.wal_flush` 4,228 µs, `idle.background` 1,471 µs, `cpu.on_cpu` 216 µs, `sysio.wal_write` 58 µs | 0 / 0 / 0 |
| w32-rtt0-kds | 3,081 tps | 28.0 s | 8,621 (0: 280, 1: 280, 2: 280, 3: 280; 0) | Commit 72 %, CPU 27 %, System I/O 1 % | WAITING `commit.wal_flush` 72 %, RUNNABLE `cpu.on_cpu` 27 %, WAITING `sysio.wal_write` 1 %, WAITING `sysio.checkpoint` 0 % | `commit.wal_flush` 7,310 µs, `idle.background` 1,269 µs, `sched.run_queue` 1,015 µs, `cpu.on_cpu` 351 µs, `sysio.wal_write` 85 µs | 0 / 0 / 0 |
| w32-rtt200-kds | 2,618 tps | 28.0 s | 5,045 (0: 268, 1: 261, 2: 263, 3: 260; 32) | Commit 77 %, CPU 21 %, System I/O 1 %, Application 0 % | WAITING `commit.wal_flush` 77 %, RUNNABLE `cpu.on_cpu` 21 %, WAITING `sysio.wal_write` 1 %, WAITING `sysio.checkpoint` 0 % | `commit.wal_flush` 5,462 µs, `idle.background` 2,988 µs, `cpu.on_cpu` 251 µs, `sched.run_queue` 107 µs, `sysio.wal_write` 71 µs | 0 / 0 / 0 |

| cell | tps | window | `pg_stat_activity` instants at 10 Hz | client backends by state and wait event, mean a sample (top 6) |
|---|---|---|---|---|
| w8-rtt0-pg | 5,812 tps | 28.0 s | 277 | active `LWLock:WALWrite` 15.9, active `Lock:transactionid` 10.7, active `Lock:tuple` 1.6, idle in transaction `Client:ClientRead` 1.1, idle `Client:ClientRead` 1.1, active `IO:WalSync` 0.8 |
| w8-rtt200-pg | 2,868 tps | 28.0 s | 280 | idle in transaction `Client:ClientRead` 16.2, active `Lock:transactionid` 6.8, active `LWLock:WALWrite` 5.4, idle `Client:ClientRead` 1.6, active `Lock:tuple` 0.8, idle in transaction `none:none` 0.7 |
| w8-rtt600-pg | 1,131 tps | 28.0 s | 280 | idle in transaction `Client:ClientRead` 19.4, active `Lock:transactionid` 6.2, active `LWLock:WALWrite` 3.8, idle `Client:ClientRead` 1.8, active `Lock:tuple` 0.8, active `IO:WalSync` 0.4 |
| w32-rtt0-pg | 4,900 tps | 28.0 s | 279 | active `LWLock:WALWrite` 28.0, idle in transaction `Client:ClientRead` 1.4, idle `Client:ClientRead` 1.3, active `IO:WalSync` 0.9, active `Client:ClientRead` 0.5, idle in transaction `none:none` 0.5 |
| w32-rtt200-pg | 3,426 tps | 28.0 s | 280 | idle in transaction `Client:ClientRead` 18.5, active `LWLock:WALWrite` 9.8, idle `Client:ClientRead` 2.2, idle in transaction `none:none` 0.9, active `IO:WalSync` 0.7, active `Client:ClientRead` 0.7 |

### placement, clock and the harness (FN-R7)

| cell | governor | server CPUs' frequency, mean, window start / end | lowest CPU start / end | harness CPUs used | harness share of CPUs 16-23 | round trip armed | checks | failed transactions | the cell, wall |
|---|---|---|---|---|---|---|---|---|---|
| w8-rtt0-kds | powersave | 5.35 / 5.39 GHz | 5.21 / 5.39 GHz | 0.41 CPUs | 5.2 % | - | 5/5 | 0 | 60s |
| w8-rtt0-pg | powersave | 5.37 / 1.76 GHz | 5.34 / 0.80 GHz | 0.85 CPUs | 10.6 % | - | 5/5 | 0 | 57s |
| w8-rtt200-kds | powersave | 4.55 / 4.28 GHz | 2.84 / 1.24 GHz | 0.24 CPUs | 3.0 % | yes | 5/5 | 0 | 59s |
| w8-rtt200-pg | powersave | 5.40 / 5.39 GHz | 5.40 / 5.36 GHz | 0.41 CPUs | 5.1 % | yes | 5/5 | 0 | 54s |
| w8-rtt600-kds | powersave | 5.38 / 5.40 GHz | 5.36 / 5.40 GHz | 0.25 CPUs | 3.1 % | yes | 5/5 | 0 | 62s |
| w8-rtt600-pg | powersave | 5.27 / 5.37 GHz | 4.99 / 5.29 GHz | 0.27 CPUs | 3.3 % | yes | 5/5 | 0 | 58s |
| w32-rtt0-kds | powersave | 5.40 / 5.36 GHz | 5.39 / 5.23 GHz | 0.35 CPUs | 4.4 % | - | 5/5 | 0 | 164s |
| w32-rtt0-pg | powersave | 5.39 / 5.35 GHz | 5.37 / 5.21 GHz | 0.76 CPUs | 9.5 % | - | 5/5 | 0 | 156s |
| w32-rtt200-kds | powersave | 3.11 / 3.60 GHz | 0.80 / 1.19 GHz | 0.28 CPUs | 3.6 % | yes | 5/5 | 0 | 140s |
| w32-rtt200-pg | powersave | 5.39 / 5.40 GHz | 5.36 / 5.40 GHz | 0.48 CPUs | 6.1 % | yes | 5/5 | 0 | 110s |

`sys.ash` never shows ON_CPU (CPU reads as RUNNABLE `cpu.on_cpu`) and never
samples `idle.client`, so a KDS session waiting for its client's next
statement - PostgreSQL's `idle in transaction` - is in no sample, and the
shares above are of the sampled time only; fewer samples at a longer round
trip (8,483, 5,987, 3,936) are that unsampled wait. `sys.lock_waits` holds
16,384 rows, so its mean and maximum are of the last waits of the window
where n reads 16,384. `late` is 32 of 5,045 samples in one cell and 0 in
the others. The frequency columns are instants: with `powersave` a server
CPU read at 0.80 GHz at one window's end and 5.40 GHz at another's.

Raw files: `bench/v3.5.3/archive/fn/s3a/<cell>/` (`out.json`,
`window.json` with the wait reads and FN-R7's readings, `rtt.txt`,
`host.txt`, `samples.jsonl`), `summary.md` from `summ-rtt.py`.
