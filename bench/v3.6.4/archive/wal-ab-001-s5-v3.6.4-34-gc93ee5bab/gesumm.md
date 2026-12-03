### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | 4,129 tps | 0.10 ms | 1.68 ms | 3.90 ms | 16.58 ms | 37.44 ms | 594.78 ms | 348 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| r1c4-b | 3,377 tps | 0.11 ms | 1.81 ms | 4.63 ms | 21.45 ms | 64.74 ms | 1092.56 ms | 559 µs | 0 failed | 5 of 5 | 28 samples | rc 0 57s |
| r1c4-w | 3,899 tps | 0.10 ms | 1.73 ms | 4.01 ms | 19.72 ms | 41.67 ms | 611.10 ms | 350 µs | 0 failed | 5 of 5 | 28 samples | rc 0 61s |
| r1c4-a2 | 2,553 tps | 0.09 ms | 1.88 ms | 4.90 ms | 24.92 ms | 84.92 ms | 1410.81 ms | 348 µs | 0 failed | 5 of 5 | 28 samples | rc 0 59s |
| r1c8-a1 | 1,353 tps | 0.12 ms | 8.33 ms | 14.60 ms | 54.39 ms | 190.14 ms | 1716.65 ms | 584 µs | 0 failed | 5 of 5 | 28 samples | rc 0 69s |
| r1c8-b | 1,438 tps | 0.10 ms | 8.05 ms | 14.12 ms | 54.77 ms | 158.23 ms | 1513.15 ms | 1,338 µs | 0 failed | 5 of 5 | 28 samples | rc 0 61s |
| r1c8-w | 1,942 tps | 0.09 ms | 2.69 ms | 10.59 ms | 43.93 ms | 158.64 ms | 1383.23 ms | 618 µs | 0 failed | 5 of 5 | 28 samples | rc 0 69s |
| r1c8-a2 | 1,411 tps | 0.09 ms | 6.50 ms | 14.52 ms | 46.79 ms | 118.81 ms | 1732.50 ms | 592 µs | 0 failed | 5 of 5 | 28 samples | rc 0 77s |
| r2c4-a1 | 2,181 tps | 0.10 ms | 1.95 ms | 8.05 ms | 31.67 ms | 97.37 ms | 1423.30 ms | 353 µs | 0 failed | 5 of 5 | 28 samples | rc 0 78s |
| r2c4-w | 2,975 tps | 0.11 ms | 2.00 ms | 5.37 ms | 26.78 ms | 74.84 ms | 549.11 ms | 364 µs | 0 failed | 5 of 5 | 28 samples | rc 0 64s |
| r2c4-b | 1,524 tps | 0.10 ms | 4.45 ms | 14.43 ms | 56.24 ms | 175.70 ms | 1354.92 ms | 1,276 µs | 0 failed | 5 of 5 | 28 samples | rc 0 63s |
| r2c4-a2 | 2,187 tps | 0.10 ms | 2.11 ms | 5.90 ms | 33.44 ms | 105.30 ms | 1439.08 ms | 355 µs | 0 failed | 5 of 5 | 28 samples | rc 0 64s |
| r2c8-a1 | 3,109 tps | 0.11 ms | 1.85 ms | 4.46 ms | 20.95 ms | 78.86 ms | 1104.81 ms | 615 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| r2c8-w | 2,339 tps | 0.10 ms | 1.97 ms | 5.47 ms | 34.70 ms | 94.54 ms | 1473.92 ms | 619 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| r2c8-b | 1,881 tps | 0.09 ms | 3.40 ms | 9.14 ms | 44.49 ms | 123.68 ms | 1494.74 ms | 1,216 µs | 0 failed | 5 of 5 | 28 samples | rc 0 68s |
| r2c8-a2 | 1,372 tps | 0.12 ms | 3.96 ms | 14.47 ms | 50.75 ms | 287.50 ms | 1726.33 ms | 598 µs | 0 failed | 5 of 5 | 28 samples | rc 0 77s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | 3,774/s | 3,476 µs (63.6 %) | 1,925 µs (35.2 %) | 5,401 µs | 66 µs (1.2 %) | 8 % | 89 % | 3 % | 4,958 µs | 715 µs | 507 µs |
| r1c4-b | 2,816/s | 3,738 µs (63.8 %) | 1,906 µs (32.6 %) | 5,644 µs | 210 µs (3.6 %) | 7 % | 80 % | 13 % | 4,774 µs | 864 µs | 889 µs |
| r1c4-w | 3,618/s | 4,285 µs (70.7 %) | 1,701 µs (28.1 %) | 5,986 µs | 77 µs (1.3 %) | 7 % | 90 % | 3 % | 5,424 µs | 708 µs | 497 µs |
| r1c4-a2 | 2,479/s | 5,312 µs (51.8 %) | 4,867 µs (47.5 %) | 10,179 µs | 76 µs (0.7 %) | 6 % | 92 % | 2 % | 9,994 µs | 621 µs | 441 µs |
| r1c8-a1 | 1,194/s | 11,760 µs (48.2 %) | 12,546 µs (51.4 %) | 24,306 µs | 108 µs (0.4 %) | 6 % | 94 % | 0 % | 21,351 µs | 283 µs | 377 µs |
| r1c8-b | 1,297/s | 11,302 µs (56.5 %) | 8,460 µs (42.3 %) | 19,761 µs | 256 µs (1.3 %) | 6 % | 92 % | 3 % | 17,739 µs | 397 µs | 811 µs |
| r1c8-w | 1,741/s | 8,138 µs (51.9 %) | 7,477 µs (47.7 %) | 15,615 µs | 62 µs (0.4 %) | 7 % | 93 % | 1 % | 13,909 µs | 334 µs | 432 µs |
| r1c8-a2 | 1,285/s | 10,627 µs (47.2 %) | 11,804 µs (52.4 %) | 22,431 µs | 78 µs (0.3 %) | 6 % | 94 % | 0 % | 20,370 µs | 281 µs | 375 µs |
| r2c4-a1 | 1,961/s | 7,373 µs (54.3 %) | 6,132 µs (45.1 %) | 13,505 µs | 86 µs (0.6 %) | 7 % | 91 % | 2 % | 12,090 µs | 626 µs | 468 µs |
| r2c4-w | 2,821/s | 5,878 µs (68.5 %) | 2,611 µs (30.4 %) | 8,489 µs | 96 µs (1.1 %) | 7 % | 91 % | 2 % | 7,990 µs | 667 µs | 472 µs |
| r2c4-b | 1,460/s | 5,640 µs (50.9 %) | 4,952 µs (44.7 %) | 10,591 µs | 492 µs (4.4 %) | 6 % | 85 % | 9 % | 10,668 µs | 1,143 µs | 2,026 µs |
| r2c4-a2 | 1,936/s | 7,125 µs (51.7 %) | 6,559 µs (47.6 %) | 13,684 µs | 85 µs (0.6 %) | 7 % | 91 % | 2 % | 12,044 µs | 634 µs | 451 µs |
| r2c8-a1 | 2,935/s | 4,888 µs (60.9 %) | 3,089 µs (38.5 %) | 7,977 µs | 54 µs (0.7 %) | 8 % | 91 % | 1 % | 7,555 µs | 386 µs | 489 µs |
| r2c8-w | 2,112/s | 8,038 µs (64.9 %) | 4,270 µs (34.5 %) | 12,308 µs | 78 µs (0.6 %) | 7 % | 92 % | 1 % | 10,921 µs | 390 µs | 485 µs |
| r2c8-b | 1,670/s | 7,816 µs (52.3 %) | 6,825 µs (45.7 %) | 14,641 µs | 294 µs (2.0 %) | 5 % | 91 % | 3 % | 12,706 µs | 409 µs | 748 µs |
| r2c8-a2 | 1,289/s | 10,139 µs (45.4 %) | 12,113 µs (54.3 %) | 22,252 µs | 65 µs (0.3 %) | 6 % | 94 % | 0 % | 20,940 µs | 301 µs | 392 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | 1,701/s | 565 µs | 20,655/s | 1,343 B | 26.5 MiB/s | 11 rolls | 301 syncs | 19,197 µs | 21.4 % of the window |
| r1c4-b | 1,493/s | 647 µs | 12,703/s | 1,704 B | 20.6 MiB/s | 9 rolls | 315 syncs | 21,792 µs | 25.4 % of the window |
| r1c4-w | 1,446/s | 678 µs | 21,304/s | 1,235 B | 25.1 MiB/s | 11 rolls | 334 syncs | 21,467 µs | 26.6 % of the window |
| r1c4-a2 | 781/s | 1,255 µs | 16,855/s | 1,123 B | 18.1 MiB/s | 7 rolls | 226 syncs | 21,541 µs | 18.0 % of the window |
| r1c8-a1 | 208/s | 4,779 µs | 13,796/s | 800 B | 10.5 MiB/s | 4 rolls | 266 syncs | 44,594 µs | 43.9 % of the window |
| r1c8-b | 283/s | 3,474 µs | 13,606/s | 858 B | 11.1 MiB/s | 4 rolls | 264 syncs | 39,621 µs | 38.7 % of the window |
| r1c8-w | 478/s | 2,070 µs | 18,429/s | 764 B | 13.4 MiB/s | 6 rolls | 246 syncs | 49,426 µs | 45.0 % of the window |
| r1c8-a2 | 238/s | 4,154 µs | 14,598/s | 788 B | 11.0 MiB/s | 4 rolls | 252 syncs | 35,610 µs | 33.2 % of the window |
| r2c4-a1 | 647/s | 1,521 µs | 13,519/s | 1,195 B | 15.4 MiB/s | 6 rolls | 249 syncs | 31,387 µs | 28.9 % of the window |
| r2c4-w | 909/s | 1,068 µs | 19,240/s | 1,121 B | 20.6 MiB/s | 9 rolls | 269 syncs | 32,425 µs | 32.3 % of the window |
| r2c4-b | 515/s | 1,927 µs | 8,864/s | 1,379 B | 11.7 MiB/s | 5 rolls | 266 syncs | 38,527 µs | 38.0 % of the window |
| r2c4-a2 | 637/s | 1,539 µs | 12,952/s | 1,183 B | 14.6 MiB/s | 6 rolls | 208 syncs | 38,375 µs | 29.6 % of the window |
| r2c8-a1 | 1,116/s | 869 µs | 26,769/s | 843 B | 21.5 MiB/s | 9 rolls | 386 syncs | 20,147 µs | 28.8 % of the window |
| r2c8-w | 735/s | 1,348 µs | 19,625/s | 859 B | 16.1 MiB/s | 7 rolls | 285 syncs | 30,562 µs | 32.3 % of the window |
| r2c8-b | 370/s | 2,670 µs | 17,673/s | 801 B | 13.5 MiB/s | 5 rolls | 259 syncs | 40,881 µs | 39.2 % of the window |
| r2c8-a2 | 274/s | 3,605 µs | 14,046/s | 817 B | 10.9 MiB/s | 4 rolls | 241 syncs | 40,761 µs | 36.4 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| r1c4-a1 | log sync | 95.9 % of events, 27 % of time | 2.0 % of events, 7 % of time | 2.0 % of events, 38 % of time | 0.2 % of events, 13 % of time | 0.0 % of events, 15 % of time |
| r1c4-a1 | `w3_sync_wait` | 63.8 % of events, 1 % of time | 13.7 % of events, 12 % of time | 21.2 % of events, 66 % of time | 1.2 % of events, 14 % of time | 0.1 % of events, 7 % of time |
| r1c4-a1 | `w4_sync` | 90.3 % of events, 8 % of time | 6.4 % of events, 7 % of time | 2.2 % of events, 12 % of time | 1.0 % of events, 24 % of time | 0.2 % of events, 49 % of time |
| r1c4-b | log sync | 94.8 % of events, 23 % of time | 2.5 % of events, 8 % of time | 2.3 % of events, 41 % of time | 0.3 % of events, 18 % of time | 0.0 % of events, 11 % of time |
| r1c4-b | `w3_sync_wait` | 65.0 % of events, 1 % of time | 12.2 % of events, 9 % of time | 20.9 % of events, 62 % of time | 1.7 % of events, 18 % of time | 0.1 % of events, 9 % of time |
| r1c4-b | `w4_sync` | 92.5 % of events, 8 % of time | 3.0 % of events, 3 % of time | 3.1 % of events, 17 % of time | 1.4 % of events, 33 % of time | 0.1 % of events, 39 % of time |
| r1c4-w | log sync | 93.7 % of events, 25 % of time | 3.7 % of events, 9 % of time | 2.3 % of events, 39 % of time | 0.3 % of events, 19 % of time | 0.0 % of events, 7 % of time |
| r1c4-w | `w3_sync_wait` | 58.0 % of events, 1 % of time | 13.1 % of events, 5 % of time | 27.3 % of events, 75 % of time | 1.7 % of events, 18 % of time | 0.0 % of events, 1 % of time |
| r1c4-w | `w4_sync` | 86.9 % of events, 10 % of time | 9.4 % of events, 9 % of time | 2.4 % of events, 16 % of time | 1.2 % of events, 33 % of time | 0.1 % of events, 33 % of time |
| r1c4-a2 | log sync | 90.1 % of events, 13 % of time | 5.7 % of events, 10 % of time | 3.6 % of events, 33 % of time | 0.5 % of events, 15 % of time | 0.0 % of events, 29 % of time |
| r1c4-a2 | `w3_sync_wait` | 46.4 % of events, 1 % of time | 18.4 % of events, 7 % of time | 33.0 % of events, 75 % of time | 2.1 % of events, 15 % of time | 0.0 % of events, 2 % of time |
| r1c4-a2 | `w4_sync` | 78.7 % of events, 3 % of time | 15.4 % of events, 7 % of time | 4.2 % of events, 9 % of time | 1.4 % of events, 13 % of time | 0.4 % of events, 68 % of time |
| r1c8-a1 | log sync | 76.3 % of events, 3 % of time | 7.7 % of events, 6 % of time | 11.9 % of events, 29 % of time | 4.0 % of events, 31 % of time | 0.2 % of events, 31 % of time |
| r1c8-a1 | `w3_sync_wait` | 18.6 % of events, 0 % of time | 19.0 % of events, 6 % of time | 51.5 % of events, 50 % of time | 10.6 % of events, 33 % of time | 0.2 % of events, 11 % of time |
| r1c8-a1 | `w4_sync` | 57.6 % of events, 1 % of time | 17.8 % of events, 6 % of time | 14.4 % of events, 13 % of time | 9.5 % of events, 28 % of time | 0.7 % of events, 53 % of time |
| r1c8-b | log sync | 81.5 % of events, 4 % of time | 5.1 % of events, 5 % of time | 10.8 % of events, 36 % of time | 2.5 % of events, 30 % of time | 0.1 % of events, 25 % of time |
| r1c8-b | `w3_sync_wait` | 22.9 % of events, 0 % of time | 19.8 % of events, 6 % of time | 49.4 % of events, 49 % of time | 7.7 % of events, 30 % of time | 0.2 % of events, 15 % of time |
| r1c8-b | `w4_sync` | 67.1 % of events, 1 % of time | 13.3 % of events, 7 % of time | 12.7 % of events, 17 % of time | 6.6 % of events, 32 % of time | 0.3 % of events, 44 % of time |
| r1c8-w | log sync | 86.0 % of events, 6 % of time | 6.5 % of events, 8 % of time | 5.8 % of events, 32 % of time | 1.5 % of events, 32 % of time | 0.1 % of events, 23 % of time |
| r1c8-w | `w3_sync_wait` | 34.1 % of events, 0 % of time | 26.9 % of events, 11 % of time | 31.5 % of events, 42 % of time | 7.2 % of events, 36 % of time | 0.2 % of events, 10 % of time |
| r1c8-w | `w4_sync` | 69.7 % of events, 2 % of time | 13.6 % of events, 6 % of time | 10.4 % of events, 16 % of time | 5.8 % of events, 32 % of time | 0.5 % of events, 44 % of time |
| r1c8-a2 | log sync | 78.1 % of events, 3 % of time | 7.8 % of events, 7 % of time | 11.4 % of events, 33 % of time | 2.5 % of events, 25 % of time | 0.1 % of events, 31 % of time |
| r1c8-a2 | `w3_sync_wait` | 20.4 % of events, 0 % of time | 19.9 % of events, 6 % of time | 52.5 % of events, 58 % of time | 7.2 % of events, 28 % of time | 0.1 % of events, 8 % of time |
| r1c8-a2 | `w4_sync` | 60.3 % of events, 1 % of time | 18.1 % of events, 6 % of time | 14.5 % of events, 14 % of time | 6.6 % of events, 23 % of time | 0.6 % of events, 56 % of time |
| r2c4-a1 | log sync | 91.3 % of events, 10 % of time | 3.6 % of events, 6 % of time | 4.1 % of events, 31 % of time | 1.0 % of events, 25 % of time | 0.1 % of events, 28 % of time |
| r2c4-a1 | `w3_sync_wait` | 45.0 % of events, 1 % of time | 12.3 % of events, 4 % of time | 38.5 % of events, 62 % of time | 4.1 % of events, 26 % of time | 0.1 % of events, 7 % of time |
| r2c4-a1 | `w4_sync` | 77.1 % of events, 3 % of time | 13.0 % of events, 6 % of time | 6.4 % of events, 11 % of time | 3.0 % of events, 20 % of time | 0.4 % of events, 61 % of time |
| r2c4-w | log sync | 90.0 % of events, 15 % of time | 5.9 % of events, 12 % of time | 3.3 % of events, 37 % of time | 0.8 % of events, 29 % of time | 0.0 % of events, 7 % of time |
| r2c4-w | `w3_sync_wait` | 46.4 % of events, 1 % of time | 18.8 % of events, 7 % of time | 31.2 % of events, 63 % of time | 3.4 % of events, 24 % of time | 0.1 % of events, 5 % of time |
| r2c4-w | `w4_sync` | 76.0 % of events, 6 % of time | 16.9 % of events, 16 % of time | 4.8 % of events, 21 % of time | 2.2 % of events, 38 % of time | 0.1 % of events, 18 % of time |
| r2c4-b | log sync | 81.8 % of events, 7 % of time | 10.4 % of events, 11 % of time | 6.3 % of events, 40 % of time | 1.3 % of events, 29 % of time | 0.0 % of events, 13 % of time |
| r2c4-b | `w3_sync_wait` | 43.2 % of events, 1 % of time | 35.6 % of events, 14 % of time | 16.4 % of events, 34 % of time | 4.7 % of events, 37 % of time | 0.2 % of events, 15 % of time |
| r2c4-b | `w4_sync` | 63.8 % of events, 2 % of time | 24.8 % of events, 11 % of time | 7.9 % of events, 18 % of time | 3.2 % of events, 31 % of time | 0.2 % of events, 37 % of time |
| r2c4-a2 | log sync | 91.7 % of events, 11 % of time | 3.0 % of events, 5 % of time | 4.5 % of events, 35 % of time | 0.7 % of events, 21 % of time | 0.1 % of events, 29 % of time |
| r2c4-a2 | `w3_sync_wait` | 44.8 % of events, 1 % of time | 11.6 % of events, 4 % of time | 39.5 % of events, 65 % of time | 4.0 % of events, 24 % of time | 0.1 % of events, 6 % of time |
| r2c4-a2 | `w4_sync` | 80.1 % of events, 2 % of time | 9.3 % of events, 4 % of time | 7.0 % of events, 12 % of time | 3.1 % of events, 20 % of time | 0.5 % of events, 61 % of time |
| r2c8-a1 | log sync | 91.4 % of events, 16 % of time | 5.6 % of events, 12 % of time | 2.7 % of events, 36 % of time | 0.3 % of events, 18 % of time | 0.0 % of events, 19 % of time |
| r2c8-a1 | `w3_sync_wait` | 49.3 % of events, 1 % of time | 22.3 % of events, 10 % of time | 26.4 % of events, 61 % of time | 2.0 % of events, 17 % of time | 0.1 % of events, 12 % of time |
| r2c8-a1 | `w4_sync` | 79.2 % of events, 5 % of time | 15.4 % of events, 10 % of time | 3.5 % of events, 13 % of time | 1.7 % of events, 28 % of time | 0.2 % of events, 44 % of time |
| r2c8-w | log sync | 91.3 % of events, 11 % of time | 3.5 % of events, 5 % of time | 4.3 % of events, 38 % of time | 0.9 % of events, 24 % of time | 0.0 % of events, 23 % of time |
| r2c8-w | `w3_sync_wait` | 41.9 % of events, 0 % of time | 11.7 % of events, 3 % of time | 41.6 % of events, 59 % of time | 4.6 % of events, 22 % of time | 0.2 % of events, 16 % of time |
| r2c8-w | `w4_sync` | 81.8 % of events, 4 % of time | 7.5 % of events, 3 % of time | 7.3 % of events, 19 % of time | 3.1 % of events, 28 % of time | 0.3 % of events, 46 % of time |
| r2c8-b | log sync | 79.0 % of events, 5 % of time | 11.5 % of events, 10 % of time | 7.4 % of events, 33 % of time | 2.1 % of events, 34 % of time | 0.1 % of events, 17 % of time |
| r2c8-b | `w3_sync_wait` | 29.5 % of events, 0 % of time | 31.9 % of events, 9 % of time | 32.0 % of events, 48 % of time | 6.5 % of events, 36 % of time | 0.1 % of events, 6 % of time |
| r2c8-b | `w4_sync` | 59.1 % of events, 2 % of time | 26.8 % of events, 10 % of time | 9.1 % of events, 15 % of time | 4.8 % of events, 33 % of time | 0.3 % of events, 39 % of time |
| r2c8-a2 | log sync | 82.6 % of events, 4 % of time | 5.5 % of events, 4 % of time | 9.7 % of events, 32 % of time | 2.1 % of events, 24 % of time | 0.1 % of events, 36 % of time |
| r2c8-a2 | `w3_sync_wait` | 24.9 % of events, 0 % of time | 14.3 % of events, 4 % of time | 53.2 % of events, 60 % of time | 7.5 % of events, 32 % of time | 0.1 % of events, 4 % of time |
| r2c8-a2 | `w4_sync` | 70.4 % of events, 1 % of time | 11.0 % of events, 3 % of time | 12.4 % of events, 12 % of time | 5.3 % of events, 18 % of time | 0.8 % of events, 66 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| r1c4-a1 | 991 syncs (2.2 %) | 66.0 % | 255 syncs (25.7 %) | 44055 syncs (95.9 %) | 810 syncs (1.8 %) | 2.6 % | 39.7 % |
| r1c4-b | 1063 syncs (2.6 %) | 69.3 % | 270 syncs (25.4 %) | 38241 syncs (94.8 %) | 1002 syncs (2.6 %) | 3.6 % | 44.5 % |
| r1c4-w | 1010 syncs (2.6 %) | 65.9 % | 275 syncs (27.2 %) | 36595 syncs (93.7 %) | 604 syncs (1.7 %) | 2.5 % | 46.8 % |
| r1c4-a2 | 877 syncs (4.2 %) | 77.9 % | 202 syncs (23.0 %) | 18998 syncs (90.1 %) | 472 syncs (2.5 %) | 4.2 % | 31.7 % |
| r1c8-a1 | 900 syncs (16.0 %) | 91.1 % | 386 syncs (42.9 %) | 4279 syncs (76.3 %) | 222 syncs (5.2 %) | 12.3 % | 60.1 % |
| r1c8-b | 1029 syncs (13.5 %) | 90.8 % | 405 syncs (39.4 %) | 6225 syncs (81.5 %) | 409 syncs (6.6 %) | 11.4 % | 54.8 % |
| r1c8-w | 959 syncs (7.4 %) | 86.1 % | 366 syncs (38.2 %) | 11109 syncs (86.0 %) | 215 syncs (1.9 %) | 5.4 % | 60.0 % |
| r1c8-a2 | 906 syncs (14.1 %) | 89.8 % | 336 syncs (37.1 %) | 5019 syncs (78.1 %) | 345 syncs (6.9 %) | 12.2 % | 48.5 % |
| r2c4-a1 | 892 syncs (5.1 %) | 83.5 % | 254 syncs (28.5 %) | 15949 syncs (91.3 %) | 309 syncs (1.9 %) | 4.1 % | 44.0 % |
| r2c4-w | 1017 syncs (4.1 %) | 73.1 % | 303 syncs (29.8 %) | 22080 syncs (90.0 %) | 341 syncs (1.5 %) | 3.1 % | 48.6 % |
| r2c4-b | 1073 syncs (7.7 %) | 81.8 % | 326 syncs (30.4 %) | 11371 syncs (81.8 %) | 411 syncs (3.6 %) | 6.2 % | 54.1 % |
| r2c4-a2 | 902 syncs (5.2 %) | 84.2 % | 262 syncs (29.0 %) | 15781 syncs (91.7 %) | 357 syncs (2.3 %) | 4.2 % | 42.2 % |
| r2c8-a1 | 910 syncs (3.0 %) | 71.9 % | 285 syncs (31.3 %) | 27520 syncs (91.4 %) | 704 syncs (2.6 %) | 4.3 % | 52.2 % |
| r2c8-w | 1034 syncs (5.2 %) | 84.7 % | 372 syncs (36.0 %) | 18118 syncs (91.3 %) | 372 syncs (2.1 %) | 3.8 % | 49.5 % |
| r2c8-b | 948 syncs (9.5 %) | 84.7 % | 378 syncs (39.9 %) | 7890 syncs (79.0 %) | 359 syncs (4.6 %) | 8.2 % | 54.9 % |
| r2c8-a2 | 881 syncs (11.9 %) | 92.0 % | 327 syncs (37.1 %) | 6108 syncs (82.6 %) | 279 syncs (4.6 %) | 9.6 % | 51.0 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| r1c4-a1 | 899 syncs, 182 of them beside | 82 syncs, 70 of them beside | 10 syncs, 3 of them beside | 4,958 µs | 446 µs | 23.2 % | 78.9 % of what it was |
| r1c4-b | 940 syncs, 164 of them beside | 119 syncs, 104 of them beside | 4 syncs, 2 of them beside | 4,961 µs | 485 µs | 27.8 % | 75.0 % of what it was |
| r1c4-w | 880 syncs, 186 of them beside | 127 syncs, 88 of them beside | 3 syncs, 1 of them beside | 7,460 µs | 503 µs | 27.8 % | 74.1 % of what it was |
| r1c4-a2 | 756 syncs, 133 of them beside | 113 syncs, 69 of them beside | 8 syncs, 0 of them beside | 5,829 µs | 1,055 µs | 19.4 % | 84.1 % of what it was |
| r1c8-a1 | 665 syncs, 181 of them beside | 226 syncs, 201 of them beside | 9 syncs, 4 of them beside | 17,997 µs | 2,928 µs | 46.3 % | 61.3 % of what it was |
| r1c8-b | 829 syncs, 236 of them beside | 194 syncs, 167 of them beside | 6 syncs, 2 of them beside | 12,653 µs | 2,290 µs | 41.6 % | 65.9 % of what it was |
| r1c8-w | 752 syncs, 189 of them beside | 196 syncs, 169 of them beside | 11 syncs, 8 of them beside | 18,400 µs | 1,131 µs | 48.3 % | 54.7 % of what it was |
| r1c8-a2 | 736 syncs, 190 of them beside | 163 syncs, 144 of them beside | 7 syncs, 2 of them beside | 12,046 µs | 3,057 µs | 35.4 % | 73.6 % of what it was |
| r2c4-a1 | 709 syncs, 125 of them beside | 174 syncs, 126 of them beside | 9 syncs, 3 of them beside | 11,433 µs | 1,100 µs | 30.6 % | 72.3 % of what it was |
| r2c4-w | 812 syncs, 177 of them beside | 200 syncs, 123 of them beside | 5 syncs, 3 of them beside | 11,931 µs | 723 µs | 34.4 % | 67.7 % of what it was |
| r2c4-b | 882 syncs, 193 of them beside | 186 syncs, 129 of them beside | 5 syncs, 4 of them beside | 12,409 µs | 1,230 µs | 40.1 % | 63.9 % of what it was |
| r2c4-a2 | 769 syncs, 144 of them beside | 124 syncs, 115 of them beside | 9 syncs, 3 of them beside | 11,656 µs | 1,101 µs | 31.4 % | 71.5 % of what it was |
| r2c8-a1 | 799 syncs, 189 of them beside | 103 syncs, 94 of them beside | 8 syncs, 2 of them beside | 6,368 µs | 625 µs | 31.2 % | 71.9 % of what it was |
| r2c8-w | 847 syncs, 230 of them beside | 178 syncs, 139 of them beside | 9 syncs, 3 of them beside | 14,042 µs | 845 µs | 39.7 % | 62.7 % of what it was |
| r2c8-b | 734 syncs, 210 of them beside | 209 syncs, 166 of them beside | 5 syncs, 2 of them beside | 14,293 µs | 1,628 µs | 44.0 % | 61.0 % of what it was |
| r2c8-a2 | 718 syncs, 184 of them beside | 153 syncs, 138 of them beside | 10 syncs, 5 of them beside | 14,534 µs | 2,441 µs | 38.8 % | 67.7 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| r1c4-a1 | 14,835 B | 65,468 B | 25,426 B | 148,253 B |
| r1c4-b | 13,532 B | 24,831 B | 26,873 B | 134,734 B |
| r1c4-w | 16,412 B | 48,223 B | 26,081 B | 130,393 B |
| r1c4-a2 | 20,010 B | 67,878 B | 46,114 B | 118,410 B |
| r1c8-a1 | 35,114 B | 114,851 B | 83,596 B | 181,644 B |
| r1c8-b | 31,252 B | 91,464 B | 68,100 B | 141,251 B |
| r1c8-w | 20,848 B | 64,865 B | 77,761 B | 170,199 B |
| r1c8-a2 | 32,705 B | 101,463 B | 85,183 B | 191,594 B |
| r2c4-a1 | 19,048 B | 111,156 B | 57,110 B | 121,475 B |
| r2c4-w | 18,927 B | 66,860 B | 52,934 B | 121,921 B |
| r2c4-b | 17,684 B | 48,809 B | 45,729 B | 93,075 B |
| r2c4-a2 | 19,417 B | 77,348 B | 57,588 B | 170,498 B |
| r2c8-a1 | 16,427 B | 64,558 B | 36,534 B | 170,621 B |
| r2c8-w | 19,449 B | 41,949 B | 59,408 B | 126,939 B |
| r2c8-b | 26,869 B | 77,789 B | 72,803 B | 129,667 B |
| r2c8-a2 | 32,359 B | 82,872 B | 70,723 B | 166,810 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| r1c4-a1 | CPU 3 | 16.2 ms/s | 27 µs |
| r1c4-b | CPU 0 | 13.8 ms/s | 19 µs |
| r1c4-w | CPU 0 | 14.7 ms/s | 26 µs |
| r1c4-a2 | CPU 1 | 8.2 ms/s | 28 µs |
| r1c8-a1 | CPU 1 | 3.5 ms/s | 11 µs |
| r1c8-b | CPU 0 | 4.2 ms/s | 8 µs |
| r1c8-w | CPU 0 | 6.0 ms/s | 8 µs |
| r1c8-a2 | CPU 1 | 3.8 ms/s | 9 µs |
| r2c4-a1 | CPU 0 | 6.8 ms/s | 27 µs |
| r2c4-w | CPU 0 | 9.6 ms/s | 25 µs |
| r2c4-b | CPU 0 | 5.3 ms/s | 15 µs |
| r2c4-a2 | CPU 0 | 6.8 ms/s | 28 µs |
| r2c8-a1 | CPU 1 | 11.7 ms/s | 8 µs |
| r2c8-w | CPU 0 | 8.3 ms/s | 8 µs |
| r2c8-b | CPU 4 | 5.0 ms/s | 9 µs |
| r2c8-a2 | CPU 4 | 3.9 ms/s | 10 µs |
