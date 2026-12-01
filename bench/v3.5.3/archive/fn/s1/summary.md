| cell | engine | tps | load s | p0 | p25 | p50 | p95 | p99 | max | server CPU µs/op | failed | checks | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| check-w32-pg | pg | 4326 | 89.2 | 0.09 | 0.40 | 0.81 | 11.72 | 16.19 | 77.75 | 308 | 0 | 5/5 | rc 0 108s |
| check-w32-relaxed | kds | 5328 | 81.2 | 0.07 | 0.20 | 0.52 | 2.04 | 2.88 | 1777.17 | 318 | 0 | 5/5 | rc 0 95s |
| check-w32 | kds | 1140 | 112.4 | 0.08 | 0.46 | 1.20 | 14.01 | 63.92 | 1468.82 | 396 | 0 | 5/5 | rc 0 126s |
| check-w8 | kds | 5851 | 22.9 | 0.08 | 0.39 | 0.81 | 3.02 | 11.60 | 367.05 | 322 | 0 | 5/5 | rc 0 35s |

| cell | kind | ops | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| check-w32-pg | delivery | 1747 | 1.76 | 2.20 | 2.36 | 14.99 | 18.49 | 77.75 |
| check-w32-pg | new-order | 19238 | 0.61 | 1.00 | 1.28 | 12.20 | 17.16 | 77.44 |
| check-w32-pg | new-order-rollback | 180 | 0.40 | 0.65 | 0.90 | 1.39 | 1.94 | 4.89 |
| check-w32-pg | order-status | 1716 | 0.09 | 0.13 | 0.14 | 0.60 | 1.02 | 1.43 |
| check-w32-pg | payment | 18648 | 0.26 | 0.35 | 0.41 | 1.95 | 13.69 | 35.15 |
| check-w32-pg | stock-level | 1762 | 0.24 | 0.36 | 0.42 | 0.79 | 1.12 | 1.83 |
| check-w32-relaxed | delivery | 2154 | 1.35 | 1.99 | 2.16 | 3.27 | 4.61 | 1772.33 |
| check-w32-relaxed | new-order | 23737 | 0.44 | 0.92 | 1.22 | 2.04 | 3.21 | 1777.17 |
| check-w32-relaxed | new-order-rollback | 229 | 0.49 | 0.84 | 1.17 | 2.32 | 3.42 | 5.06 |
| check-w32-relaxed | order-status | 2101 | 0.07 | 0.11 | 0.11 | 0.22 | 0.38 | 1.01 |
| check-w32-relaxed | payment | 22921 | 0.13 | 0.18 | 0.20 | 0.39 | 0.60 | 1469.19 |
| check-w32-relaxed | stock-level | 2143 | 0.16 | 0.32 | 0.36 | 0.58 | 0.73 | 2.97 |
| check-w32 | delivery | 481 | 1.61 | 2.26 | 11.55 | 15.38 | 42.36 | 137.54 |
| check-w32 | new-order | 5462 | 0.63 | 1.30 | 1.89 | 14.94 | 74.80 | 1468.82 |
| check-w32 | new-order-rollback | 49 | 0.50 | 0.93 | 1.29 | 2.76 | 3.48 | 3.48 |
| check-w32 | order-status | 532 | 0.08 | 0.17 | 0.27 | 11.00 | 31.40 | 79.51 |
| check-w32 | payment | 5430 | 0.26 | 0.40 | 0.49 | 12.42 | 63.67 | 1366.62 |
| check-w32 | stock-level | 508 | 0.19 | 0.29 | 0.35 | 2.87 | 15.74 | 102.29 |
| check-w8 | delivery | 2350 | 1.42 | 2.03 | 2.21 | 7.55 | 13.17 | 363.81 |
| check-w8 | new-order | 26119 | 0.57 | 1.07 | 1.36 | 3.93 | 12.06 | 367.05 |
| check-w8 | new-order-rollback | 253 | 0.43 | 0.74 | 1.05 | 1.76 | 2.32 | 5.28 |
| check-w8 | order-status | 2312 | 0.08 | 0.13 | 0.23 | 0.57 | 4.08 | 72.24 |
| check-w8 | payment | 25138 | 0.25 | 0.37 | 0.41 | 1.26 | 9.94 | 364.17 |
| check-w8 | stock-level | 2345 | 0.16 | 0.27 | 0.32 | 0.65 | 2.47 | 52.86 |

| cell | breakdown, µs/op (the engine's own accounting) | waits, µs/op (largest first) | WAL: syncs/s, tx/sync, flush wait mean µs |
|---|---|---|---|
| check-w32-pg | formatting_client 1 | - | - |
| check-w32-relaxed | execution 657, parse_optimise 31, formatting_client 1 | cpu.on_cpu 612, sched.run_queue 76, app.lock_wait 0, lock tuple U granted 0, commit.ceiling_wait 0 | 51, 104.39, 0 |
| check-w32 | commit 6031, execution 214, parse_optimise 36, formatting_client 3 | commit.wal_flush 6031, cpu.on_cpu 224, sched.run_queue 26 | 396, 2.88, 12088 |
| check-w8 | commit 636, execution 216, parse_optimise 33, formatting_client 1 | commit.wal_flush 636, cpu.on_cpu 223, sched.run_queue 26 | 5559, 1.05, 386 |
