### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| o1 | 9,031 tps | 0.08 ms | 1.33 ms | 2.75 ms | 9.28 ms | 12.89 ms | 36.47 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c1 | 8,863 tps | 0.09 ms | 1.43 ms | 3.04 ms | 8.67 ms | 12.10 ms | 33.32 ms | 352 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| o2 | 8,911 tps | 0.07 ms | 1.36 ms | 2.79 ms | 9.10 ms | 12.66 ms | 38.81 ms | 350 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c2 | 9,122 tps | 0.08 ms | 1.37 ms | 2.86 ms | 8.62 ms | 12.17 ms | 70.51 ms | 345 µs | 0 failed | 5 of 5 | 28 samples | rc 0 48s |
| c3 | 9,085 tps | 0.08 ms | 1.26 ms | 2.63 ms | 9.82 ms | 13.84 ms | 39.41 ms | 348 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| o3 | 9,055 tps | 0.09 ms | 1.38 ms | 2.90 ms | 8.57 ms | 12.07 ms | 31.98 ms | 346 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| o1 | 8,247/s | 23 µs (25.1 %) | 1 µs (0.7 %) | 23 µs | 67 µs (74.2 %) | 93 % | 7 % | 0 % | 82 µs | 937 µs | 728 µs |
| c1 | 8,109/s | 22 µs (23.8 %) | 1 µs (0.7 %) | 23 µs | 70 µs (75.5 %) | 92 % | 8 % | 0 % | 85 µs | 957 µs | 730 µs |
| o2 | 8,185/s | 23 µs (25.3 %) | 1 µs (0.7 %) | 23 µs | 67 µs (74.0 %) | 93 % | 7 % | 0 % | 82 µs | 954 µs | 735 µs |
| c2 | 8,343/s | 22 µs (24.8 %) | 1 µs (0.7 %) | 23 µs | 67 µs (74.5 %) | 93 % | 7 % | 0 % | 82 µs | 930 µs | 705 µs |
| c3 | 8,321/s | 21 µs (24.8 %) | 1 µs (0.7 %) | 22 µs | 64 µs (74.4 %) | 94 % | 6 % | 0 % | 80 µs | 914 µs | 765 µs |
| o3 | 8,276/s | 22 µs (24.2 %) | 1 µs (0.7 %) | 23 µs | 68 µs (75.1 %) | 93 % | 7 % | 0 % | 84 µs | 929 µs | 729 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| o1 | 6,119/s | 1 µs | 8,413/s | 6,556 B | 52.6 MiB/s | 22 rolls | 1566 syncs | 469 µs | 2.7 % of the window |
| c1 | 6,005/s | 1 µs | 7,864/s | 6,889 B | 51.7 MiB/s | 22 rolls | 1295 syncs | 1,228 µs | 5.9 % of the window |
| o2 | 6,087/s | 1 µs | 8,314/s | 6,585 B | 52.2 MiB/s | 22 rolls | 1526 syncs | 461 µs | 2.6 % of the window |
| c2 | 6,213/s | 1 µs | 8,222/s | 6,772 B | 53.1 MiB/s | 23 rolls | 1114 syncs | 1,407 µs | 5.8 % of the window |
| c3 | 6,214/s | 1 µs | 8,632/s | 6,322 B | 52.0 MiB/s | 22 rolls | 1319 syncs | 1,198 µs | 5.9 % of the window |
| o3 | 6,145/s | 1 µs | 8,201/s | 6,659 B | 52.1 MiB/s | 22 rolls | 1320 syncs | 470 µs | 2.3 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| o1 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o1 | `w3_sync_wait` | 99.9 % of events, 88 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 2 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o1 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1 | `w3_sync_wait` | 100.0 % of events, 92 % of time | 0.0 % of events, 8 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o2 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o2 | `w3_sync_wait` | 100.0 % of events, 85 % of time | 0.0 % of events, 4 % of time | 0.0 % of events, 4 % of time | 0.0 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| o2 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c2 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c2 | `w3_sync_wait` | 99.9 % of events, 88 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 1 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c2 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c3 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c3 | `w3_sync_wait` | 100.0 % of events, 91 % of time | 0.0 % of events, 9 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c3 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o3 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o3 | `w3_sync_wait` | 100.0 % of events, 91 % of time | 0.0 % of events, 9 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o3 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| o1 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 165218 syncs (100.0 %) | 5328 syncs (3.2 %) | 3.2 % | 97.7 % |
| c1 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 162147 syncs (100.0 %) | 10741 syncs (6.6 %) | 6.6 % | 84.5 % |
| o2 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 164354 syncs (100.0 %) | 5324 syncs (3.2 %) | 3.2 % | 95.2 % |
| c2 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 167754 syncs (100.0 %) | 9817 syncs (5.9 %) | 5.9 % | 73.4 % |
| c3 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 167791 syncs (100.0 %) | 10647 syncs (6.3 %) | 6.3 % | 85.9 % |
| o3 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 165930 syncs (100.0 %) | 5337 syncs (3.2 %) | 3.2 % | 82.4 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| o1 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.6 % | 99.7 % of what it was |
| c1 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 7.0 % | 99.6 % of what it was |
| o2 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.6 % | 99.6 % of what it was |
| c2 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 6.1 % | 99.8 % of what it was |
| c3 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 6.7 % | 99.6 % of what it was |
| o3 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 3.6 % | 99.6 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| o1 | 9,014 B | - | - | - |
| c1 | 9,022 B | - | - | - |
| o2 | 8,994 B | - | - | - |
| c2 | 8,963 B | - | - | - |
| c3 | 8,782 B | - | - | - |
| o3 | 8,888 B | - | - | - |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| o1 | CPU 2 | 18.3 ms/s | 17 µs |
| c1 | CPU 1 | 17.9 ms/s | 17 µs |
| o2 | CPU 3 | 18.3 ms/s | 16 µs |
| c2 | CPU 3 | 18.7 ms/s | 17 µs |
| c3 | CPU 0 | 18.4 ms/s | 16 µs |
| o3 | CPU 1 | 18.1 ms/s | 17 µs |
