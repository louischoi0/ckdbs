### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| o1 | 8,994 tps | 0.09 ms | 1.43 ms | 3.04 ms | 8.26 ms | 11.64 ms | 33.88 ms | 351 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c1 | 9,006 tps | 0.09 ms | 1.41 ms | 3.00 ms | 8.31 ms | 11.83 ms | 41.80 ms | 348 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| o2 | 9,028 tps | 0.09 ms | 1.41 ms | 3.01 ms | 8.30 ms | 11.74 ms | 36.70 ms | 348 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c2 | 8,726 tps | 0.07 ms | 1.32 ms | 2.72 ms | 9.93 ms | 13.73 ms | 31.71 ms | 353 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c3 | 9,117 tps | 0.09 ms | 1.40 ms | 2.96 ms | 8.29 ms | 11.66 ms | 34.52 ms | 346 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| o3 | 8,921 tps | 0.08 ms | 1.33 ms | 2.77 ms | 9.42 ms | 13.11 ms | 37.45 ms | 350 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| o1 | 8,213/s | 23 µs (24.7 %) | 1 µs (0.7 %) | 24 µs | 69 µs (74.6 %) | 92 % | 8 % | 0 % | 85 µs | 947 µs | 703 µs |
| c1 | 8,264/s | 22 µs (24.5 %) | 1 µs (0.7 %) | 23 µs | 69 µs (74.9 %) | 93 % | 7 % | 0 % | 84 µs | 944 µs | 716 µs |
| o2 | 8,271/s | 23 µs (25.0 %) | 1 µs (0.7 %) | 24 µs | 69 µs (74.3 %) | 92 % | 8 % | 0 % | 85 µs | 940 µs | 713 µs |
| c2 | 7,977/s | 20 µs (23.5 %) | 1 µs (0.7 %) | 21 µs | 66 µs (75.8 %) | 94 % | 6 % | 0 % | 79 µs | 964 µs | 788 µs |
| c3 | 8,334/s | 23 µs (25.1 %) | 1 µs (0.7 %) | 24 µs | 68 µs (74.2 %) | 92 % | 8 % | 0 % | 84 µs | 931 µs | 702 µs |
| o3 | 8,193/s | 22 µs (24.8 %) | 1 µs (0.7 %) | 23 µs | 67 µs (74.5 %) | 93 % | 7 % | 0 % | 82 µs | 952 µs | 735 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| o1 | 6,104/s | 1 µs | 7,818/s | 7,023 B | 52.4 MiB/s | 22 rolls | 1306 syncs | 1,223 µs | 5.9 % of the window |
| c1 | 6,157/s | 1 µs | 7,965/s | 6,924 B | 52.6 MiB/s | 22 rolls | 895 syncs | 3,650 µs | 12.1 % of the window |
| o2 | 6,154/s | 1 µs | 8,002/s | 6,901 B | 52.7 MiB/s | 22 rolls | 1571 syncs | 459 µs | 2.7 % of the window |
| c2 | 6,004/s | 1 µs | 8,190/s | 6,497 B | 50.7 MiB/s | 22 rolls | 1499 syncs | 454 µs | 2.5 % of the window |
| c3 | 6,173/s | 1 µs | 8,081/s | 6,874 B | 53.0 MiB/s | 23 rolls | 1580 syncs | 452 µs | 2.6 % of the window |
| o3 | 6,106/s | 1 µs | 8,183/s | 6,672 B | 52.1 MiB/s | 22 rolls | 1468 syncs | 491 µs | 2.7 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| o1 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o1 | `w3_sync_wait` | 99.9 % of events, 85 % of time | 0.0 % of events, 9 % of time | 0.0 % of events, 6 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o1 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1 | `w3_sync_wait` | 100.0 % of events, 85 % of time | 0.0 % of events, 7 % of time | 0.0 % of events, 7 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o2 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o2 | `w3_sync_wait` | 99.9 % of events, 86 % of time | 0.0 % of events, 5 % of time | 0.0 % of events, 9 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o2 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c2 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c2 | `w3_sync_wait` | 99.9 % of events, 86 % of time | 0.0 % of events, 8 % of time | 0.0 % of events, 5 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c2 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c3 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c3 | `w3_sync_wait` | 99.9 % of events, 88 % of time | 0.0 % of events, 9 % of time | 0.0 % of events, 3 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c3 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o3 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o3 | `w3_sync_wait` | 99.9 % of events, 86 % of time | 0.1 % of events, 9 % of time | 0.0 % of events, 5 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o3 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| o1 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 164833 syncs (100.0 %) | 10478 syncs (6.4 %) | 6.4 % | 85.2 % |
| c1 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 166268 syncs (100.0 %) | 20724 syncs (12.5 %) | 12.5 % | 66.4 % |
| o2 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 166182 syncs (100.0 %) | 5438 syncs (3.3 %) | 3.3 % | 98.0 % |
| c2 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 162114 syncs (100.0 %) | 5171 syncs (3.2 %) | 3.2 % | 93.5 % |
| c3 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 166695 syncs (100.0 %) | 5163 syncs (3.1 %) | 3.1 % | 98.5 % |
| o3 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 164886 syncs (100.0 %) | 5265 syncs (3.2 %) | 3.2 % | 91.7 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| o1 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 6.9 % | 99.4 % of what it was |
| c1 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 12.4 % | 100.0 % of what it was |
| o2 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.7 % | 99.6 % of what it was |
| c2 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.5 % | 99.7 % of what it was |
| c3 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.5 % | 99.6 % of what it was |
| o3 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.6 % | 99.6 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| o1 | 8,994 B | - | - | - |
| c1 | 8,957 B | - | - | - |
| o2 | 8,973 B | - | - | - |
| c2 | 8,864 B | - | - | - |
| c3 | 8,997 B | - | - | - |
| o3 | 8,942 B | - | - | - |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| o1 | CPU 0 | 18.0 ms/s | 17 µs |
| c1 | CPU 2 | 18.6 ms/s | 16 µs |
| o2 | CPU 1 | 18.3 ms/s | 17 µs |
| c2 | CPU 0 | 17.8 ms/s | 15 µs |
| c3 | CPU 0 | 18.8 ms/s | 17 µs |
| o3 | CPU 1 | 18.0 ms/s | 16 µs |
