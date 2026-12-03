### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 2,558 tps | 0.46 ms | 6.59 ms | 7.66 ms | 21.63 ms | 48.85 ms | 1382.82 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c1-b | 2,685 tps | 0.18 ms | 6.64 ms | 7.77 ms | 21.21 ms | 37.73 ms | 624.66 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 54s |
| c1-a2 | 2,668 tps | 0.57 ms | 6.61 ms | 7.69 ms | 20.93 ms | 36.07 ms | 571.00 ms | 209 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c2-a1 | 3,177 tps | 0.14 ms | 2.64 ms | 5.18 ms | 23.80 ms | 54.26 ms | 576.62 ms | 265 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c2-b | 3,562 tps | 0.11 ms | 2.67 ms | 5.20 ms | 24.27 ms | 47.24 ms | 608.93 ms | 285 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c2-a2 | 3,193 tps | 0.10 ms | 2.67 ms | 4.85 ms | 24.02 ms | 41.72 ms | 713.97 ms | 260 µs | 0 failed | 5 of 5 | 28 samples | rc 0 59s |
| c4-a1 | 4,580 tps | 0.11 ms | 1.64 ms | 3.58 ms | 16.23 ms | 33.66 ms | 415.22 ms | 340 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c4-b | 3,161 tps | 0.11 ms | 1.88 ms | 4.86 ms | 23.45 ms | 68.76 ms | 950.29 ms | 610 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c4-a2 | 3,493 tps | 0.09 ms | 1.69 ms | 3.81 ms | 20.00 ms | 53.42 ms | 690.31 ms | 359 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c8-a1 | 2,788 tps | 0.09 ms | 1.71 ms | 4.35 ms | 23.34 ms | 87.21 ms | 1366.44 ms | 589 µs | 0 failed | 5 of 5 | 28 samples | rc 0 63s |
| c8-b | 1,411 tps | 0.09 ms | 7.49 ms | 12.34 ms | 60.52 ms | 175.20 ms | 1447.78 ms | 1,868 µs | 0 failed | 5 of 5 | 28 samples | rc 0 77s |
| c8-a2 | 1,416 tps | 0.10 ms | 3.61 ms | 14.46 ms | 46.97 ms | 169.34 ms | 1733.26 ms | 572 µs | 0 failed | 5 of 5 | 28 samples | rc 0 76s |
| c4s-a | 1,934 tps | 0.08 ms | 2.60 ms | 7.16 ms | 32.69 ms | 143.57 ms | 2053.96 ms | 370 µs | 0 failed | 5 of 5 | 28 samples | rc 0 69s |
| c4s-b | 1,555 tps | 0.08 ms | 3.93 ms | 15.17 ms | 47.06 ms | 220.75 ms | 1218.16 ms | 966 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c4r-a | 5,079 tps | 0.08 ms | 1.11 ms | 2.56 ms | 9.04 ms | 13.79 ms | 2342.44 ms | 371 µs | 0 failed | 5 of 5 | 27 samples | rc 0 62s |
| c4r-b | 4,159 tps | 0.08 ms | 1.15 ms | 2.74 ms | 8.58 ms | 13.26 ms | 2150.50 ms | 345 µs | 0 failed | 5 of 5 | 26 samples | rc 0 71s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 2,609/s | 3,967 µs (43.7 %) | 5,014 µs (55.2 %) | 8,981 µs | 102 µs (1.1 %) | 6 % | 94 % | 0 % | 9,463 µs | 1,117 µs | 348 µs |
| c1-b | 2,581/s | 3,963 µs (44.2 %) | 4,899 µs (54.7 %) | 8,862 µs | 99 µs (1.1 %) | 7 % | 93 % | 0 % | 8,622 µs | 1,132 µs | 382 µs |
| c1-a2 | 2,591/s | 4,056 µs (44.7 %) | 4,923 µs (54.2 %) | 8,979 µs | 104 µs (1.1 %) | 6 % | 94 % | 0 % | 8,976 µs | 1,102 µs | 338 µs |
| c2-a1 | 3,173/s | 3,340 µs (52.4 %) | 2,664 µs (41.8 %) | 6,004 µs | 367 µs (5.8 %) | 7 % | 90 % | 2 % | 6,458 µs | 1,232 µs | 568 µs |
| c2-b | 3,580/s | 2,780 µs (61.3 %) | 1,281 µs (28.2 %) | 4,061 µs | 474 µs (10.5 %) | 7 % | 87 % | 6 % | 4,682 µs | 1,271 µs | 716 µs |
| c2-a2 | 3,091/s | 3,992 µs (57.7 %) | 2,358 µs (34.1 %) | 6,350 µs | 564 µs (8.2 %) | 7 % | 91 % | 1 % | 6,661 µs | 1,138 µs | 518 µs |
| c4-a1 | 4,145/s | 3,143 µs (67.6 %) | 1,439 µs (31.0 %) | 4,582 µs | 66 µs (1.4 %) | 8 % | 89 % | 3 % | 4,209 µs | 716 µs | 503 µs |
| c4-b | 2,791/s | 3,838 µs (67.7 %) | 1,596 µs (28.1 %) | 5,433 µs | 235 µs (4.1 %) | 7 % | 79 % | 14 % | 4,886 µs | 911 µs | 1,030 µs |
| c4-a2 | 3,262/s | 4,726 µs (68.2 %) | 2,123 µs (30.6 %) | 6,848 µs | 80 µs (1.2 %) | 7 % | 91 % | 3 % | 6,448 µs | 689 µs | 481 µs |
| c8-a1 | 2,666/s | 5,658 µs (61.8 %) | 3,447 µs (37.6 %) | 9,105 µs | 57 µs (0.6 %) | 8 % | 91 % | 1 % | 8,803 µs | 373 µs | 482 µs |
| c8-b | 1,381/s | 8,009 µs (49.5 %) | 7,600 µs (47.0 %) | 15,608 µs | 561 µs (3.5 %) | 5 % | 88 % | 6 % | 16,300 µs | 495 µs | 1,297 µs |
| c8-a2 | 1,292/s | 9,788 µs (43.7 %) | 12,507 µs (55.9 %) | 22,295 µs | 82 µs (0.4 %) | 6 % | 94 % | 0 % | 20,322 µs | 285 µs | 369 µs |
| c4s-a | 1,891/s | 4,808 µs (60.3 %) | 3,090 µs (38.8 %) | 7,899 µs | 75 µs (0.9 %) | 7 % | 90 % | 2 % | 7,590 µs | 497 µs | 5,662 µs |
| c4s-b | 1,371/s | 6,081 µs (72.8 %) | 1,885 µs (22.6 %) | 7,966 µs | 381 µs (4.6 %) | 7 % | 86 % | 7 % | 7,436 µs | 703 µs | 6,882 µs |
| c4r-a | 0/s | 0 µs (-) | 0 µs (-) | 0 µs | 0 µs (-) | - | - | - | 0 µs | 1,492 µs | 1,659 µs |
| c4r-b | 0/s | 0 µs (-) | 0 µs (-) | 0 µs | 0 µs (-) | - | - | - | 0 µs | 1,988 µs | 1,830 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 187/s | 5,292 µs | 10,338/s | 1,768 B | 17.4 MiB/s | 7 rolls | 309 syncs | 19,506 µs | 22.3 % of the window |
| c1-b | 197/s | 5,018 µs | 10,170/s | 1,801 B | 17.5 MiB/s | 7 rolls | 349 syncs | 18,747 µs | 24.2 % of the window |
| c1-a2 | 186/s | 5,253 µs | 10,292/s | 1,753 B | 17.2 MiB/s | 7 rolls | 292 syncs | 19,440 µs | 21.0 % of the window |
| c2-a1 | 780/s | 1,237 µs | 13,006/s | 1,692 B | 21.0 MiB/s | 8 rolls | 225 syncs | 22,584 µs | 18.8 % of the window |
| c2-b | 1,047/s | 913 µs | 15,731/s | 1,538 B | 23.1 MiB/s | 9 rolls | 227 syncs | 22,040 µs | 18.5 % of the window |
| c2-a2 | 703/s | 1,364 µs | 15,429/s | 1,401 B | 20.6 MiB/s | 8 rolls | 254 syncs | 18,934 µs | 17.8 % of the window |
| c4-a1 | 1,863/s | 514 µs | 22,566/s | 1,323 B | 28.5 MiB/s | 12 rolls | 309 syncs | 15,951 µs | 18.3 % of the window |
| c4-b | 1,536/s | 646 µs | 11,960/s | 1,796 B | 20.5 MiB/s | 9 rolls | 315 syncs | 24,238 µs | 28.3 % of the window |
| c4-a2 | 1,271/s | 763 µs | 18,961/s | 1,257 B | 22.7 MiB/s | 10 rolls | 265 syncs | 21,730 µs | 21.3 % of the window |
| c8-a1 | 1,093/s | 891 µs | 23,289/s | 873 B | 19.4 MiB/s | 8 rolls | 313 syncs | 20,844 µs | 24.2 % of the window |
| c8-b | 372/s | 2,666 µs | 12,231/s | 973 B | 11.4 MiB/s | 4 rolls | 280 syncs | 38,809 µs | 40.2 % of the window |
| c8-a2 | 275/s | 3,601 µs | 14,080/s | 824 B | 11.1 MiB/s | 4 rolls | 235 syncs | 40,828 µs | 35.5 % of the window |
| c4s-a | 832/s | 1,165 µs | 13,806/s | 1,090 B | 14.4 MiB/s | 6 rolls | 125 syncs | 40,513 µs | 18.8 % of the window |
| c4s-b | 615/s | 1,585 µs | 8,764/s | 1,301 B | 10.9 MiB/s | 4 rolls | 152 syncs | 57,411 µs | 32.3 % of the window |
| c4r-a | 32/s | 43,259 µs | 77/s | 406,544 B | 29.8 MiB/s | 12 rolls | 115 syncs | 82,448 µs | 35.0 % of the window |
| c4r-b | 11/s | 143,490 µs | 48/s | 446,541 B | 20.4 MiB/s | 9 rolls | 42 syncs | 90,401 µs | 13.9 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c1-a1 | log sync | 1.5 % of events, 0 % of time | 89.4 % of events, 55 % of time | 7.8 % of events, 19 % of time | 1.3 % of events, 13 % of time | 0.1 % of events, 14 % of time |
| c1-a1 | `w3_sync_wait` | 23.2 % of events, 1 % of time | 66.4 % of events, 34 % of time | 9.1 % of events, 26 % of time | 1.2 % of events, 15 % of time | 0.2 % of events, 25 % of time |
| c1-a1 | `w4_sync` | 0.9 % of events, 0 % of time | 90.1 % of events, 56 % of time | 7.6 % of events, 19 % of time | 1.3 % of events, 13 % of time | 0.1 % of events, 11 % of time |
| c1-b | log sync | 7.6 % of events, 0 % of time | 83.9 % of events, 53 % of time | 6.4 % of events, 16 % of time | 1.8 % of events, 15 % of time | 0.1 % of events, 16 % of time |
| c1-b | `w3_sync_wait` | 23.6 % of events, 1 % of time | 66.1 % of events, 34 % of time | 9.0 % of events, 25 % of time | 1.1 % of events, 12 % of time | 0.2 % of events, 28 % of time |
| c1-b | `w4_sync` | 1.6 % of events, 0 % of time | 89.4 % of events, 56 % of time | 7.0 % of events, 17 % of time | 1.9 % of events, 16 % of time | 0.1 % of events, 10 % of time |
| c1-a2 | log sync | 2.3 % of events, 0 % of time | 89.0 % of events, 54 % of time | 7.0 % of events, 17 % of time | 1.5 % of events, 12 % of time | 0.1 % of events, 17 % of time |
| c1-a2 | `w3_sync_wait` | 23.0 % of events, 1 % of time | 66.8 % of events, 32 % of time | 8.9 % of events, 24 % of time | 1.0 % of events, 12 % of time | 0.2 % of events, 31 % of time |
| c1-a2 | `w4_sync` | 1.0 % of events, 0 % of time | 90.5 % of events, 58 % of time | 7.1 % of events, 18 % of time | 1.3 % of events, 12 % of time | 0.1 % of events, 12 % of time |
| c2-a1 | log sync | 57.8 % of events, 12 % of time | 39.2 % of events, 32 % of time | 2.4 % of events, 23 % of time | 0.6 % of events, 16 % of time | 0.0 % of events, 17 % of time |
| c2-a1 | `w3_sync_wait` | 55.8 % of events, 3 % of time | 27.1 % of events, 12 % of time | 15.3 % of events, 53 % of time | 1.8 % of events, 23 % of time | 0.1 % of events, 10 % of time |
| c2-a1 | `w4_sync` | 56.3 % of events, 6 % of time | 38.9 % of events, 16 % of time | 3.4 % of events, 15 % of time | 1.1 % of events, 14 % of time | 0.3 % of events, 50 % of time |
| c2-b | log sync | 66.9 % of events, 15 % of time | 30.4 % of events, 39 % of time | 2.4 % of events, 31 % of time | 0.3 % of events, 15 % of time | 0.0 % of events, 0 % of time |
| c2-b | `w3_sync_wait` | 54.7 % of events, 3 % of time | 29.8 % of events, 15 % of time | 13.8 % of events, 57 % of time | 1.6 % of events, 25 % of time | 0.0 % of events, 0 % of time |
| c2-b | `w4_sync` | 55.2 % of events, 11 % of time | 40.7 % of events, 38 % of time | 3.6 % of events, 34 % of time | 0.5 % of events, 17 % of time | 0.0 % of events, 0 % of time |
| c2-a2 | log sync | 57.5 % of events, 8 % of time | 39.1 % of events, 34 % of time | 2.7 % of events, 23 % of time | 0.6 % of events, 15 % of time | 0.0 % of events, 21 % of time |
| c2-a2 | `w3_sync_wait` | 48.1 % of events, 2 % of time | 34.6 % of events, 12 % of time | 15.5 % of events, 44 % of time | 1.6 % of events, 15 % of time | 0.2 % of events, 27 % of time |
| c2-a2 | `w4_sync` | 47.4 % of events, 5 % of time | 48.0 % of events, 23 % of time | 3.5 % of events, 16 % of time | 1.0 % of events, 14 % of time | 0.2 % of events, 42 % of time |
| c4-a1 | log sync | 95.5 % of events, 30 % of time | 2.6 % of events, 8 % of time | 1.7 % of events, 38 % of time | 0.1 % of events, 12 % of time | 0.0 % of events, 12 % of time |
| c4-a1 | `w3_sync_wait` | 66.1 % of events, 2 % of time | 13.8 % of events, 11 % of time | 18.6 % of events, 63 % of time | 1.4 % of events, 16 % of time | 0.1 % of events, 9 % of time |
| c4-a1 | `w4_sync` | 92.2 % of events, 11 % of time | 5.0 % of events, 7 % of time | 2.0 % of events, 16 % of time | 0.6 % of events, 22 % of time | 0.2 % of events, 44 % of time |
| c4-b | log sync | 93.4 % of events, 23 % of time | 4.1 % of events, 11 % of time | 2.2 % of events, 40 % of time | 0.3 % of events, 19 % of time | 0.0 % of events, 7 % of time |
| c4-b | `w3_sync_wait` | 67.8 % of events, 1 % of time | 11.2 % of events, 7 % of time | 18.6 % of events, 56 % of time | 2.4 % of events, 26 % of time | 0.1 % of events, 9 % of time |
| c4-b | `w4_sync` | 91.3 % of events, 10 % of time | 4.0 % of events, 4 % of time | 3.7 % of events, 26 % of time | 1.0 % of events, 32 % of time | 0.1 % of events, 28 % of time |
| c4-a2 | log sync | 93.4 % of events, 21 % of time | 4.1 % of events, 8 % of time | 2.2 % of events, 33 % of time | 0.3 % of events, 15 % of time | 0.0 % of events, 22 % of time |
| c4-a2 | `w3_sync_wait` | 59.5 % of events, 1 % of time | 12.7 % of events, 4 % of time | 26.1 % of events, 63 % of time | 1.6 % of events, 13 % of time | 0.1 % of events, 19 % of time |
| c4-a2 | `w4_sync` | 88.9 % of events, 8 % of time | 7.6 % of events, 5 % of time | 2.4 % of events, 12 % of time | 1.0 % of events, 23 % of time | 0.2 % of events, 52 % of time |
| c8-a1 | log sync | 93.4 % of events, 15 % of time | 3.5 % of events, 8 % of time | 2.6 % of events, 33 % of time | 0.4 % of events, 18 % of time | 0.0 % of events, 25 % of time |
| c8-a1 | `w3_sync_wait` | 53.1 % of events, 1 % of time | 15.4 % of events, 7 % of time | 28.9 % of events, 58 % of time | 2.5 % of events, 19 % of time | 0.1 % of events, 15 % of time |
| c8-a1 | `w4_sync` | 85.5 % of events, 4 % of time | 8.8 % of events, 7 % of time | 3.8 % of events, 12 % of time | 1.7 % of events, 19 % of time | 0.3 % of events, 58 % of time |
| c8-b | log sync | 80.2 % of events, 4 % of time | 8.9 % of events, 10 % of time | 9.3 % of events, 39 % of time | 1.6 % of events, 25 % of time | 0.1 % of events, 21 % of time |
| c8-b | `w3_sync_wait` | 31.9 % of events, 0 % of time | 34.4 % of events, 16 % of time | 27.2 % of events, 37 % of time | 6.3 % of events, 34 % of time | 0.1 % of events, 13 % of time |
| c8-b | `w4_sync` | 61.3 % of events, 1 % of time | 22.1 % of events, 11 % of time | 11.8 % of events, 17 % of time | 4.4 % of events, 25 % of time | 0.4 % of events, 46 % of time |
| c8-a2 | log sync | 82.4 % of events, 4 % of time | 6.1 % of events, 5 % of time | 9.0 % of events, 30 % of time | 2.4 % of events, 28 % of time | 0.1 % of events, 33 % of time |
| c8-a2 | `w3_sync_wait` | 26.3 % of events, 0 % of time | 17.5 % of events, 5 % of time | 48.6 % of events, 59 % of time | 7.5 % of events, 34 % of time | 0.0 % of events, 2 % of time |
| c8-a2 | `w4_sync` | 66.7 % of events, 1 % of time | 13.5 % of events, 4 % of time | 12.8 % of events, 12 % of time | 6.3 % of events, 22 % of time | 0.7 % of events, 61 % of time |
| c4s-a | log sync | 90.5 % of events, 13 % of time | 5.5 % of events, 9 % of time | 3.3 % of events, 33 % of time | 0.7 % of events, 22 % of time | 0.0 % of events, 23 % of time |
| c4s-a | `w3_sync_wait` | 56.8 % of events, 1 % of time | 13.0 % of events, 5 % of time | 28.2 % of events, 72 % of time | 2.0 % of events, 20 % of time | 0.0 % of events, 1 % of time |
| c4s-a | `w4_sync` | 84.9 % of events, 5 % of time | 10.8 % of events, 7 % of time | 3.0 % of events, 10 % of time | 1.1 % of events, 13 % of time | 0.2 % of events, 64 % of time |
| c4s-b | log sync | 90.2 % of events, 10 % of time | 2.1 % of events, 3 % of time | 6.6 % of events, 52 % of time | 1.0 % of events, 34 % of time | 0.0 % of events, 1 % of time |
| c4s-b | `w3_sync_wait` | 50.9 % of events, 1 % of time | 13.2 % of events, 5 % of time | 33.0 % of events, 65 % of time | 2.9 % of events, 26 % of time | 0.0 % of events, 2 % of time |
| c4s-b | `w4_sync` | 90.1 % of events, 10 % of time | 3.1 % of events, 3 % of time | 4.9 % of events, 31 % of time | 1.9 % of events, 56 % of time | 0.0 % of events, 1 % of time |
| c4r-a | log sync | 60.5 % of events, 0 % of time | 9.4 % of events, 0 % of time | 16.4 % of events, 5 % of time | 10.6 % of events, 19 % of time | 3.1 % of events, 75 % of time |
| c4r-a | `w3_sync_wait` | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time |
| c4r-a | `w4_sync` | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time |
| c4r-b | log sync | 18.6 % of events, 0 % of time | 34.7 % of events, 1 % of time | 15.5 % of events, 1 % of time | 21.3 % of events, 11 % of time | 10.0 % of events, 87 % of time |
| c4r-b | `w3_sync_wait` | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time |
| c4r-b | `w4_sync` | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time | - of events, - of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c1-a1 | 462 syncs (9.2 %) | 45.3 % | 192 syncs (41.6 %) | 74 syncs (1.5 %) | 7 syncs (9.5 %) | 15.1 % | 41.1 % |
| c1-b | 448 syncs (8.4 %) | 47.0 % | 205 syncs (45.8 %) | 407 syncs (7.6 %) | 3 syncs (0.7 %) | 16.8 % | 45.4 % |
| c1-a2 | 437 syncs (8.7 %) | 45.8 % | 173 syncs (39.6 %) | 115 syncs (2.3 %) | 6 syncs (5.2 %) | 14.6 % | 38.7 % |
| c2-a1 | 637 syncs (3.0 %) | 56.2 % | 205 syncs (32.2 %) | 12177 syncs (57.8 %) | 388 syncs (3.2 %) | 3.5 % | 32.5 % |
| c2-b | 764 syncs (2.7 %) | 45.8 % | 219 syncs (28.7 %) | 18934 syncs (66.9 %) | 640 syncs (3.4 %) | 3.5 % | 32.3 % |
| c2-a2 | 646 syncs (3.4 %) | 58.9 % | 192 syncs (29.7 %) | 10912 syncs (57.5 %) | 491 syncs (4.5 %) | 4.8 % | 33.2 % |
| c4-a1 | 958 syncs (1.9 %) | 62.3 % | 253 syncs (26.4 %) | 48049 syncs (95.5 %) | 938 syncs (2.0 %) | 2.5 % | 37.0 % |
| c4-b | 1027 syncs (2.5 %) | 65.9 % | 280 syncs (27.3 %) | 38750 syncs (93.4 %) | 948 syncs (2.4 %) | 3.3 % | 47.4 % |
| c4-a2 | 874 syncs (2.5 %) | 70.7 % | 220 syncs (25.2 %) | 32054 syncs (93.4 %) | 518 syncs (1.6 %) | 2.4 % | 37.4 % |
| c8-a1 | 911 syncs (3.1 %) | 76.8 % | 295 syncs (32.4 %) | 27559 syncs (93.4 %) | 693 syncs (2.5 %) | 3.6 % | 43.2 % |
| c8-b | 1096 syncs (10.9 %) | 85.3 % | 429 syncs (39.1 %) | 8056 syncs (80.2 %) | 505 syncs (6.3 %) | 9.7 % | 57.2 % |
| c8-a2 | 853 syncs (11.5 %) | 90.5 % | 335 syncs (39.3 %) | 6120 syncs (82.4 %) | 222 syncs (3.6 %) | 8.8 % | 49.8 % |
| c4s-a | 902 syncs (4.0 %) | 77.2 % | 166 syncs (18.4 %) | 20329 syncs (90.5 %) | 249 syncs (1.2 %) | 2.0 % | 26.3 % |
| c4s-b | 1270 syncs (7.6 %) | 86.6 % | 206 syncs (16.2 %) | 14987 syncs (90.2 %) | 266 syncs (1.8 %) | 3.2 % | 41.5 % |
| c4r-a | 261 syncs (30.2 %) | 99.2 % | 121 syncs (46.4 %) | 523 syncs (60.5 %) | 212 syncs (40.5 %) | 42.3 % | 41.9 % |
| c4r-b | 136 syncs (46.7 %) | 99.4 % | 37 syncs (27.2 %) | 54 syncs (18.6 %) | 22 syncs (40.7 %) | 33.3 % | 16.5 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c1-a1 | 391 syncs, 143 of them beside | 65 syncs, 48 of them beside | 6 syncs, 1 of them beside | 8,268 µs | 4,764 µs | 23.5 % | 90.0 % of what it was |
| c1-b | 343 syncs, 158 of them beside | 98 syncs, 45 of them beside | 7 syncs, 2 of them beside | 8,372 µs | 4,340 µs | 28.1 % | 86.5 % of what it was |
| c1-a2 | 354 syncs, 130 of them beside | 76 syncs, 42 of them beside | 7 syncs, 1 of them beside | 7,991 µs | 4,786 µs | 22.2 % | 91.1 % of what it was |
| c2-a1 | 511 syncs, 141 of them beside | 117 syncs, 64 of them beside | 9 syncs, 0 of them beside | 6,523 µs | 1,043 µs | 18.7 % | 84.3 % of what it was |
| c2-b | 676 syncs, 147 of them beside | 88 syncs, 72 of them beside | 0 syncs, 0 of them beside | 5,391 µs | 752 µs | 20.5 % | 82.4 % of what it was |
| c2-a2 | 517 syncs, 144 of them beside | 120 syncs, 47 of them beside | 9 syncs, 1 of them beside | 5,454 µs | 1,157 µs | 19.3 % | 84.8 % of what it was |
| c4-a1 | 875 syncs, 189 of them beside | 74 syncs, 63 of them beside | 9 syncs, 1 of them beside | 4,080 µs | 422 µs | 20.0 % | 82.0 % of what it was |
| c4-b | 900 syncs, 184 of them beside | 123 syncs, 93 of them beside | 4 syncs, 3 of them beside | 5,833 µs | 468 µs | 29.9 % | 72.5 % of what it was |
| c4-a2 | 765 syncs, 161 of them beside | 100 syncs, 57 of them beside | 9 syncs, 2 of them beside | 7,252 µs | 605 µs | 22.7 % | 79.2 % of what it was |
| c8-a1 | 773 syncs, 208 of them beside | 129 syncs, 86 of them beside | 9 syncs, 1 of them beside | 6,379 µs | 683 µs | 26.1 % | 76.7 % of what it was |
| c8-b | 932 syncs, 278 of them beside | 157 syncs, 147 of them beside | 7 syncs, 4 of them beside | 11,635 µs | 1,701 µs | 42.4 % | 63.8 % of what it was |
| c8-a2 | 667 syncs, 189 of them beside | 178 syncs, 143 of them beside | 8 syncs, 3 of them beside | 15,506 µs | 2,459 µs | 37.7 % | 68.3 % of what it was |
| c4s-a | 746 syncs, 83 of them beside | 150 syncs, 83 of them beside | 6 syncs, 0 of them beside | 11,218 µs | 956 µs | 19.6 % | 82.1 % of what it was |
| c4s-b | 1104 syncs, 79 of them beside | 165 syncs, 126 of them beside | 1 syncs, 1 of them beside | 16,589 µs | 1,085 µs | 33.8 % | 68.4 % of what it was |
| c4r-a | 142 syncs, 76 of them beside | 92 syncs, 34 of them beside | 27 syncs, 11 of them beside | 37,476 µs | 47,501 µs | 36.7 % | 109.8 % of what it was |
| c4r-b | 45 syncs, 8 of them beside | 62 syncs, 24 of them beside | 29 syncs, 5 of them beside | 58,108 µs | 186,181 µs | 13.5 % | 129.8 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c1-a1 | 67,435 B | 96,054 B | 117,573 B | 129,513 B |
| c1-b | 19,648 B | 97,162 B | 119,646 B | 107,197 B |
| c1-a2 | 44,346 B | 96,958 B | 112,425 B | 97,619 B |
| c2-a1 | 26,618 B | 27,534 B | 59,261 B | 99,189 B |
| c2-b | 18,686 B | 30,180 B | 48,834 B | 81,181 B |
| c2-a2 | 24,701 B | 37,108 B | 54,440 B | 76,973 B |
| c4-a1 | 15,230 B | 29,904 B | 27,536 B | 135,837 B |
| c4-b | 13,196 B | 15,549 B | 34,967 B | 88,092 B |
| c4-a2 | 17,369 B | 37,578 B | 28,849 B | 113,246 B |
| c8-a1 | 16,591 B | 43,201 B | 39,476 B | 114,832 B |
| c8-b | 23,215 B | 66,831 B | 54,065 B | 144,795 B |
| c8-a2 | 30,434 B | 86,996 B | 83,633 B | 169,756 B |
| c4s-a | 16,261 B | 34,573 B | 27,936 B | 78,925 B |
| c4s-b | 17,301 B | 41,895 B | 19,624 B | 71,399 B |
| c4r-a | 183,627 B | 268,067 B | 437,388 B | 5,467,035 B |
| c4r-b | 126,402 B | 403,411 B | 378,786 B | 5,685,233 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c1-a1 | CPU 0 | 3.4 ms/s | 2,944 µs |
| c1-b | CPU 0 | 3.1 ms/s | 2,703 µs |
| c1-a2 | CPU 0 | 3.1 ms/s | 2,907 µs |
| c2-a1 | CPU 0 | 8.6 ms/s | 335 µs |
| c2-b | CPU 1 | 10.3 ms/s | 277 µs |
| c2-a2 | CPU 1 | 7.4 ms/s | 368 µs |
| c4-a1 | CPU 0 | 17.1 ms/s | 26 µs |
| c4-b | CPU 0 | 13.7 ms/s | 17 µs |
| c4-a2 | CPU 0 | 12.5 ms/s | 30 µs |
| c8-a1 | CPU 5 | 11.3 ms/s | 8 µs |
| c8-b | CPU 6 | 4.6 ms/s | 6 µs |
| c8-a2 | CPU 3 | 4.0 ms/s | 10 µs |
| c4s-a | CPU 1 | 8.6 ms/s | 26 µs |
| c4s-b | CPU 0 | 6.5 ms/s | 20 µs |
| c4r-a | CPU 3 | 0.6 ms/s | 42 µs |
| c4r-b | CPU 3 | 0.3 ms/s | 40 µs |
