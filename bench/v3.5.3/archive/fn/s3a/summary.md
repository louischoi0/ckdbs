## the cells

| warehouses | added round trip | round trip measured before the cell, p50 (KDS cell, PG cell) | KDS | PostgreSQL | KDS / PG | KDS of its 0 us cell | PG of its 0 us cell |
|---|---|---|---|---|---|---|---|
| 8 | 0 µs | 5.0 µs, 6.9 µs | 4,229 tps | 5,812 tps | 0.73 | 1.00 | 1.00 |
| 8 | 200 µs | 217.6 µs, 215.7 µs | 2,141 tps | 2,868 tps | 0.75 | 0.51 | 0.49 |
| 8 | 600 µs | 615.8 µs, 641.8 µs | 1,197 tps | 1,131 tps | 1.06 | 0.28 | 0.19 |
| 32 | 0 µs | 6.9 µs, 6.1 µs | 3,081 tps | 4,900 tps | 0.63 | 1.00 | 1.00 |
| 32 | 200 µs | 216.5 µs, 217.3 µs | 2,618 tps | 3,426 tps | 0.76 | 0.85 | 0.70 |

## latency of the mix, all kinds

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

## the row lock wait and the commit wait

| warehouses | added round trip | KDS `app.lock_wait` an operation | KDS `commit.wal_flush` an operation | KDS lock waits in the window, of the 16,384 rows `sys.lock_waits` holds (n, mean, max) | PG backends waiting on `Lock:transactionid` (mean a sample, of the 32 terminals' and one more session the harness holds) | PG on `LWLock:WALWrite` | PG `idle in transaction`, `ClientRead` |
|---|---|---|---|---|---|---|---|
| 8 | 0 µs | 524 µs | 4,695 µs | 16,384, 1.27 ms, 19.8 ms | 10.7 | 15.9 | 1.1 |
| 8 | 200 µs | 1,652 µs | 6,673 µs | 16,384, 3.70 ms, 93.7 ms | 6.8 | 5.4 | 16.2 |
| 8 | 600 µs | 4,641 µs | 4,072 µs | 14,949, 9.76 ms, 111.9 ms | 6.2 | 3.8 | 19.4 |
| 32 | 0 µs | 0 µs | 7,387 µs | 1, 1.61 ms, 1.6 ms | 0.0 | 28.0 | 1.4 |
| 32 | 200 µs | 0 µs | 5,443 µs | 3, 4.95 ms, 5.8 ms | 0.0 | 9.8 | 18.5 |

## Waits (last run): every cell ran once and is its own last run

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

## placement, clock and the harness (FN-R7)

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
