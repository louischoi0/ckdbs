### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4 | 8,964 tps | 0.08 ms | 1.41 ms | 2.94 ms | 8.59 ms | 11.88 ms | 67.93 ms | 350 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| o4 | 9,110 tps | 0.07 ms | 1.30 ms | 2.68 ms | 9.17 ms | 12.89 ms | 38.71 ms | 345 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| o5 | 8,998 tps | 0.09 ms | 1.42 ms | 3.07 ms | 8.18 ms | 11.65 ms | 34.07 ms | 350 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c5 | 9,009 tps | 0.08 ms | 1.37 ms | 2.86 ms | 8.63 ms | 12.01 ms | 44.16 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4 | 8,196/s | 23 µs (24.6 %) | 1 µs (0.7 %) | 23 µs | 69 µs (74.7 %) | 93 % | 7 % | 0 % | 84 µs | 950 µs | 710 µs |
| o4 | 8,333/s | 22 µs (25.4 %) | 1 µs (0.7 %) | 23 µs | 65 µs (73.9 %) | 94 % | 6 % | 0 % | 80 µs | 915 µs | 755 µs |
| o5 | 8,246/s | 23 µs (24.8 %) | 1 µs (0.7 %) | 24 µs | 70 µs (74.5 %) | 92 % | 8 % | 0 % | 86 µs | 949 µs | 704 µs |
| c5 | 8,231/s | 23 µs (24.7 %) | 1 µs (0.7 %) | 23 µs | 68 µs (74.6 %) | 93 % | 7 % | 0 % | 83 µs | 942 µs | 720 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c4 | 6,076/s | 1 µs | 8,027/s | 6,821 B | 52.2 MiB/s | 22 rolls | 1231 syncs | 1,310 µs | 6.0 % of the window |
| o4 | 6,217/s | 1 µs | 8,597/s | 6,470 B | 53.0 MiB/s | 23 rolls | 1258 syncs | 1,259 µs | 5.9 % of the window |
| o5 | 6,104/s | 1 µs | 7,905/s | 6,952 B | 52.4 MiB/s | 22 rolls | 1310 syncs | 1,238 µs | 6.0 % of the window |
| c5 | 6,091/s | 1 µs | 8,310/s | 6,613 B | 52.4 MiB/s | 22 rolls | 1006 syncs | 2,484 µs | 9.3 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4 | `w3_sync_wait` | 99.9 % of events, 89 % of time | 0.1 % of events, 11 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o4 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o4 | `w3_sync_wait` | 99.9 % of events, 86 % of time | 0.1 % of events, 11 % of time | 0.0 % of events, 3 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o4 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o5 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o5 | `w3_sync_wait` | 99.9 % of events, 90 % of time | 0.0 % of events, 9 % of time | 0.0 % of events, 1 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| o5 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c5 | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c5 | `w3_sync_wait` | 99.9 % of events, 89 % of time | 0.1 % of events, 11 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c5 | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c4 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 164079 syncs (100.0 %) | 10010 syncs (6.1 %) | 6.1 % | 80.7 % |
| o4 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 167879 syncs (100.0 %) | 10590 syncs (6.3 %) | 6.3 % | 82.2 % |
| o5 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 164832 syncs (100.0 %) | 10847 syncs (6.6 %) | 6.6 % | 85.5 % |
| c5 | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 164462 syncs (100.0 %) | 15401 syncs (9.4 %) | 9.4 % | 70.3 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c4 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 6.6 % | 99.5 % of what it was |
| o4 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 6.9 % | 99.4 % of what it was |
| o5 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 7.2 % | 99.4 % of what it was |
| c5 | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 10.1 % | 99.2 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c4 | 9,010 B | - | - | - |
| o4 | 8,947 B | - | - | - |
| o5 | 9,002 B | - | - | - |
| c5 | 9,023 B | - | - | - |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c4 | CPU 0 | 18.2 ms/s | 17 µs |
| o4 | CPU 1 | 18.5 ms/s | 16 µs |
| o5 | CPU 1 | 18.1 ms/s | 18 µs |
| c5 | CPU 2 | 18.3 ms/s | 17 µs |
