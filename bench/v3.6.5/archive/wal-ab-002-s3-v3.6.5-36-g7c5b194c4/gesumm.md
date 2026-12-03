### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-a1 | 6,295 tps | 0.09 ms | 1.53 ms | 3.24 ms | 13.84 ms | 21.13 ms | 698.24 ms | 345 µs | 0 failed | 5 of 5 | 28 samples | rc 0 54s |
| c4-bp | 6,088 tps | 0.09 ms | 1.54 ms | 3.34 ms | 14.74 ms | 22.45 ms | 411.49 ms | 346 µs | 0 failed | 5 of 5 | 28 samples | rc 0 52s |
| c4-a2 | 6,319 tps | 0.10 ms | 1.54 ms | 3.28 ms | 12.86 ms | 22.11 ms | 433.93 ms | 350 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c2-bp | 5,730 tps | 0.11 ms | 2.59 ms | 4.43 ms | 12.94 ms | 21.81 ms | 125.17 ms | 263 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c2-a | 4,977 tps | 0.09 ms | 2.38 ms | 4.11 ms | 14.97 ms | 27.17 ms | 449.16 ms | 266 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-a1 | 5,885/s | 1,303 µs (59.0 %) | 836 µs (37.9 %) | 2,139 µs | 69 µs (3.1 %) | 9 % | 86 % | 5 % | 2,037 µs | 812 µs | 565 µs |
| c4-bp | 5,917/s | 1,421 µs (65.0 %) | 695 µs (31.8 %) | 2,116 µs | 69 µs (3.1 %) | 9 % | 86 % | 4 % | 2,216 µs | 802 µs | 576 µs |
| c4-a2 | 5,706/s | 1,584 µs (68.7 %) | 651 µs (28.2 %) | 2,235 µs | 72 µs (3.1 %) | 10 % | 86 % | 5 % | 1,929 µs | 840 µs | 586 µs |
| c2-bp | 5,670/s | 873 µs (45.7 %) | 852 µs (44.6 %) | 1,726 µs | 186 µs (9.7 %) | 5 % | 91 % | 3 % | 1,892 µs | 1,253 µs | 581 µs |
| c2-a | 4,730/s | 1,441 µs (50.3 %) | 1,132 µs (39.5 %) | 2,573 µs | 290 µs (10.1 %) | 7 % | 92 % | 2 % | 2,608 µs | 1,296 µs | 665 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c4-a1 | 3,407/s | 276 µs | 25,678/s | 1,532 B | 37.5 MiB/s | 16 rolls | 639 syncs | 3,992 µs | 9.4 % of the window |
| c4-bp | 3,378/s | 277 µs | 27,090/s | 1,467 B | 37.9 MiB/s | 16 rolls | 431 syncs | 8,837 µs | 14.1 % of the window |
| c4-a2 | 3,331/s | 281 µs | 24,927/s | 1,557 B | 37.0 MiB/s | 16 rolls | 651 syncs | 4,257 µs | 10.3 % of the window |
| c2-bp | 1,349/s | 713 µs | 22,031/s | 1,636 B | 34.4 MiB/s | 15 rolls | 461 syncs | 4,535 µs | 7.7 % of the window |
| c2-a | 1,224/s | 782 µs | 23,520/s | 1,316 B | 29.5 MiB/s | 12 rolls | 360 syncs | 6,873 µs | 9.2 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-a1 | log sync | 98.5 % of events, 57 % of time | 1.0 % of events, 7 % of time | 0.4 % of events, 17 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 10 % of time |
| c4-a1 | `w3_sync_wait` | 85.3 % of events, 5 % of time | 7.9 % of events, 15 % of time | 6.2 % of events, 53 % of time | 0.5 % of events, 16 % of time | 0.0 % of events, 11 % of time |
| c4-a1 | `w4_sync` | 95.4 % of events, 19 % of time | 3.5 % of events, 8 % of time | 0.6 % of events, 8 % of time | 0.3 % of events, 22 % of time | 0.1 % of events, 42 % of time |
| c4-bp | log sync | 98.4 % of events, 56 % of time | 1.0 % of events, 7 % of time | 0.6 % of events, 23 % of time | 0.1 % of events, 13 % of time | 0.0 % of events, 1 % of time |
| c4-bp | `w3_sync_wait` | 82.6 % of events, 4 % of time | 8.9 % of events, 15 % of time | 7.9 % of events, 59 % of time | 0.7 % of events, 21 % of time | 0.0 % of events, 0 % of time |
| c4-bp | `w4_sync` | 95.6 % of events, 24 % of time | 3.1 % of events, 9 % of time | 0.8 % of events, 14 % of time | 0.4 % of events, 43 % of time | 0.0 % of events, 10 % of time |
| c4-a2 | log sync | 98.7 % of events, 57 % of time | 0.8 % of events, 6 % of time | 0.4 % of events, 17 % of time | 0.1 % of events, 13 % of time | 0.0 % of events, 7 % of time |
| c4-a2 | `w3_sync_wait` | 85.2 % of events, 4 % of time | 8.2 % of events, 13 % of time | 6.0 % of events, 44 % of time | 0.6 % of events, 28 % of time | 0.0 % of events, 11 % of time |
| c4-a2 | `w4_sync` | 96.7 % of events, 25 % of time | 2.2 % of events, 8 % of time | 0.7 % of events, 13 % of time | 0.4 % of events, 23 % of time | 0.1 % of events, 32 % of time |
| c2-bp | log sync | 50.5 % of events, 16 % of time | 48.9 % of events, 72 % of time | 0.6 % of events, 9 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c2-bp | `w3_sync_wait` | 59.6 % of events, 13 % of time | 38.0 % of events, 50 % of time | 2.1 % of events, 27 % of time | 0.3 % of events, 10 % of time | 0.0 % of events, 0 % of time |
| c2-bp | `w4_sync` | 39.3 % of events, 13 % of time | 59.9 % of events, 72 % of time | 0.7 % of events, 10 % of time | 0.1 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| c2-a | log sync | 54.2 % of events, 16 % of time | 44.6 % of events, 56 % of time | 1.0 % of events, 15 % of time | 0.1 % of events, 7 % of time | 0.0 % of events, 7 % of time |
| c2-a | `w3_sync_wait` | 63.3 % of events, 8 % of time | 32.5 % of events, 32 % of time | 3.8 % of events, 29 % of time | 0.5 % of events, 19 % of time | 0.0 % of events, 12 % of time |
| c2-a | `w4_sync` | 50.5 % of events, 12 % of time | 47.8 % of events, 41 % of time | 1.3 % of events, 13 % of time | 0.3 % of events, 10 % of time | 0.1 % of events, 24 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c4-a1 | 453 syncs (0.5 %) | 36.2 % | 108 syncs (23.8 %) | 90659 syncs (98.5 %) | 2378 syncs (2.6 %) | 2.9 % | 48.2 % |
| c4-bp | 585 syncs (0.6 %) | 36.6 % | 171 syncs (29.2 %) | 89762 syncs (98.4 %) | 1729 syncs (1.9 %) | 2.2 % | 40.3 % |
| c4-a2 | 453 syncs (0.5 %) | 37.0 % | 112 syncs (24.7 %) | 88805 syncs (98.7 %) | 2549 syncs (2.9 %) | 3.1 % | 49.8 % |
| c2-bp | 233 syncs (0.6 %) | 12.1 % | 73 syncs (31.3 %) | 18384 syncs (50.5 %) | 1271 syncs (6.9 %) | 5.5 % | 35.7 % |
| c2-a | 376 syncs (1.1 %) | 28.3 % | 98 syncs (26.1 %) | 17921 syncs (54.2 %) | 1073 syncs (6.0 %) | 5.2 % | 31.0 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c4-a1 | 381 syncs, 85 of them beside | 67 syncs, 23 of them beside | 5 syncs, 0 of them beside | 1,051 µs | 253 µs | 11.0 % | 91.6 % of what it was |
| c4-bp | 520 syncs, 120 of them beside | 64 syncs, 51 of them beside | 1 syncs, 0 of them beside | 2,053 µs | 238 µs | 16.0 % | 85.9 % of what it was |
| c4-a2 | 378 syncs, 73 of them beside | 70 syncs, 39 of them beside | 5 syncs, 0 of them beside | 1,026 µs | 257 µs | 11.4 % | 91.4 % of what it was |
| c2-bp | 212 syncs, 54 of them beside | 21 syncs, 19 of them beside | 0 syncs, 0 of them beside | 1,193 µs | 685 µs | 9.3 % | 96.1 % of what it was |
| c2-a | 338 syncs, 75 of them beside | 33 syncs, 23 of them beside | 5 syncs, 0 of them beside | 1,621 µs | 736 µs | 10.8 % | 94.1 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c4-a1 | 11,047 B | 46,360 B | 29,567 B | 112,614 B |
| c4-bp | 11,318 B | 38,615 B | 25,612 B | 156,395 B |
| c4-a2 | 11,212 B | 46,265 B | 32,440 B | 102,729 B |
| c2-bp | 21,248 B | 31,925 B | 53,449 B | 119,919 B |
| c2-a | 22,374 B | 28,019 B | 48,730 B | 132,701 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c4-a1 | CPU 0 | 29.6 ms/s | 29 µs |
| c4-bp | CPU 3 | 29.6 ms/s | 26 µs |
| c4-a2 | CPU 0 | 29.0 ms/s | 29 µs |
| c2-bp | CPU 1 | 17.3 ms/s | 470 µs |
| c2-a | CPU 0 | 14.4 ms/s | 406 µs |
