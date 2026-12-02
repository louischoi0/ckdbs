| cell | engine | cores | terminals | warehouses | durability | placement | tps | p50 ms | p95 ms | p99 ms | server CPU µs/op | checks | failed | harness share | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t8 | kds | 4 | 8 | 8 | group | apart | 2,209 | 1.11 | 14.67 | 27.82 | 380 | 5/5 | 0 | 2.4 % | rc 0 61s |
| c4-t8-shared | kds | 4 | 8 | 8 | group | shared | 776 | 1.41 | 32.32 | 105.52 | 362 | 5/5 | 0 | 1.0 % | rc 0 76s |
| c4-t32 | kds | 4 | 32 | 8 | group | apart | 2,185 | 6.27 | 33.81 | 115.72 | 544 | 5/5 | 0 | 2.5 % | rc 0 69s |
| c4-t32-shared | kds | 4 | 32 | 8 | group | shared | 1,451 | 11.96 | 53.47 | 201.90 | 360 | 5/5 | 0 | 2.1 % | rc 0 72s |
| pg-c4-t8 | pg | 4 | 8 | 8 | group | apart | 3,364 | 0.89 | 14.04 | 16.38 | 319 | 5/5 | 0 | 6.0 % | rc 0 60s |
| pg-c4-t32 | pg | 4 | 32 | 8 | group | apart | 4,115 | 1.91 | 22.77 | 76.64 | 337 | 5/5 | 0 | 8.0 % | rc 0 60s |

Waits an operation (µs) and as a share of the mean latency; a statement's queue wait by cause:

| cell | statements/op | `sched.run_queue` µs/op (share) | `commit.wal_flush` µs/op (share) | `app.lock_wait` µs/op (share) | submitted µs a statement | yielded: n/s, µs each | resumed: n/s, µs each | longest `foreground` poll since the start, ms |
|---|---|---|---|---|---|---|---|---|
| c4-t8 | 28.8 | 18 (0 %) | 2,767 (76 %) | 0 (0 %) | 0.6 | 29, 6.4 | 2,133, 2.3 | 32.6 |
| c4-t8-shared | 23.2 | 31 (0 %) | 9,502 (92 %) | 0 (0 %) | 1.3 | 18, 2.9 | 634, 8.0 | 138.8 |
| c4-t32 | 30.2 | 826 (6 %) | 10,421 (71 %) | 833 (6 %) | 27.2 | 30, 289.3 | 3,160, 11.3 | 31.4 |
| c4-t32-shared | 28.8 | 218 (1 %) | 18,939 (86 %) | 383 (2 %) | 7.5 | 25, 14.6 | 1,791, 16.1 | 506.5 |

By core: a statement's submitted wait (µs), statements/s, busy in statement polls, sessions (min / mean / max over the samples), the placer's moves out:

| cell | core | submitted µs | statements/s | `poll.foreground` busy | sessions | moves out | `commit.wal_flush` ms/s | resumed µs each |
|---|---|---|---|---|---|---|---|---|
| c4-t8 | 0 | 0.3 | 15,069 | 19.3 % | 1 / 1.9 / 2 | 12 | 1474 | 2.2 |
| c4-t8 | 1 | 0.4 | 15,703 | 19.9 % | 2 / 3.0 / 4 | 17 | 1501 | 2.2 |
| c4-t8 | 2 | 1.2 | 16,910 | 20.7 % | 4 / 4.2 / 7 | 20 | 1669 | 2.7 |
| c4-t8 | 3 | 0.6 | 15,924 | 19.9 % | 1 / 1.9 / 3 | 15 | 1469 | 1.9 |
| c4-t8-shared | 0 | 3.0 | 4,764 | 5.3 % | 3 / 3.9 / 4 | 3 | 2679 | 22.1 |
| c4-t8-shared | 1 | 0.1 | 5,010 | 5.6 % | 2 / 2.0 / 2 | 0 | 1851 | 3.2 |
| c4-t8-shared | 2 | 0.1 | 3,273 | 4.2 % | 2 / 2.1 / 3 | 2 | 992 | 0.9 |
| c4-t8-shared | 3 | 1.6 | 4,947 | 5.6 % | 3 / 3.0 / 3 | 1 | 1855 | 3.5 |
| c4-t32 | 0 | 24.7 | 15,796 | 20.6 % | 6 / 8.5 / 10 | 32 | 5387 | 9.5 |
| c4-t32 | 1 | 26.6 | 16,180 | 20.8 % | 8 / 8.6 / 11 | 28 | 5468 | 8.9 |
| c4-t32 | 2 | 30.4 | 17,168 | 21.6 % | 7 / 8.6 / 11 | 30 | 6005 | 11.3 |
| c4-t32 | 3 | 26.8 | 16,876 | 21.0 % | 6 / 9.3 / 11 | 27 | 5907 | 15.1 |
| c4-t32-shared | 0 | 12.1 | 11,274 | 12.3 % | 8 / 10.9 / 14 | 24 | 8628 | 27.4 |
| c4-t32-shared | 1 | 11.7 | 10,058 | 14.3 % | 6 / 9.0 / 11 | 18 | 6537 | 11.5 |
| c4-t32-shared | 2 | 2.1 | 9,808 | 13.0 % | 7 / 7.6 / 10 | 23 | 5713 | 10.9 |
| c4-t32-shared | 3 | 3.8 | 10,713 | 12.0 % | 6 / 7.5 / 9 | 20 | 6604 | 12.9 |

Threads (schedstat over the window): by name, threads, on-CPU ms/s, OS run-queue wait ms/s; the busiest four threads' run delay:

| cell | threads | busiest four: on-CPU, run delay ms/s |
|---|---|---|
| c4-t8 | kds_server x11: 825, 56.9; kds-wal-writer x1: 15, 18.0 | 214/14.4, 202/14.8, 201/9.5, 201/17.9 |
| c4-t8-shared | kds_server x11: 233, 91.2; kds-wal-writer x1: 4, 16.3 | 64/19.1, 63/30.9, 61/20.3, 42/20.0 |
| c4-t32 | kds_server x11: 1266, 37.0; kds-wal-writer x1: 9, 20.9 | 320/7.7, 314/13.9, 314/5.8, 313/8.7 |
| c4-t32-shared | kds_server x11: 526, 142.0; kds-wal-writer x1: 3, 49.7 | 137/26.0, 131/32.1, 127/51.9, 127/27.8 |
| pg-c4-t8 | postgres x19: 1064, 310.4; psql x1: 1, 0.0 | 135/30.3, 135/32.3, 133/37.9, 132/37.9 |
| pg-c4-t32 | postgres x43: 1423, 5482.1; psql x1: 1, 0.4 | 63/100.0, 62/93.8, 62/91.1, 61/103.9 |
