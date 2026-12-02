# GE-S2: the tables, as summ.sh printed them from this archive

## gesumm.py

### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 4,438 tps | 0.11 ms | 1.69 ms | 3.59 ms | 16.34 ms | 35.42 ms | 557.29 ms | 340 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c4-t32-b | 4,608 tps | 0.11 ms | 1.64 ms | 3.63 ms | 15.83 ms | 35.47 ms | 406.74 ms | 339 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-c | 3,506 tps | 0.12 ms | 1.84 ms | 4.00 ms | 19.70 ms | 66.47 ms | 1209.65 ms | 359 µs | 0 failed | 5 of 5 | 28 samples | rc 0 59s |
| c4-t32-d | 4,159 tps | 0.11 ms | 1.75 ms | 3.96 ms | 17.46 ms | 45.48 ms | 509.93 ms | 365 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-floor | 8,776 tps | 0.07 ms | 1.35 ms | 2.81 ms | 9.15 ms | 12.77 ms | 37.29 ms | 357 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c4-t32-logalone | 4,785 tps | 0.10 ms | 1.59 ms | 3.50 ms | 15.69 ms | 20.70 ms | 650.04 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 51s |
| c8-t32-a | 3,748 tps | 0.08 ms | 1.67 ms | 3.98 ms | 18.61 ms | 41.92 ms | 1052.38 ms | 614 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c8-t32-b | 3,263 tps | 0.09 ms | 1.71 ms | 4.07 ms | 20.83 ms | 63.41 ms | 1036.53 ms | 587 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c8-t32-floor | 6,261 tps | 0.07 ms | 1.83 ms | 3.79 ms | 14.04 ms | 20.57 ms | 53.06 ms | 797 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c8-t32-logalone | 4,577 tps | 0.09 ms | 1.66 ms | 3.61 ms | 17.05 ms | 21.50 ms | 549.66 ms | 647 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-t32-a | 2,838 tps | 0.49 ms | 6.66 ms | 7.71 ms | 19.43 ms | 31.98 ms | 654.82 ms | 210 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1-t32-b | 2,628 tps | 0.43 ms | 6.65 ms | 7.79 ms | 21.03 ms | 40.93 ms | 636.29 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 61s |
| c1-t32-wcpu | 2,593 tps | 0.22 ms | 3.30 ms | 9.02 ms | 25.48 ms | 39.72 ms | 723.88 ms | 217 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1-t32-floor | 3,947 tps | 0.16 ms | 2.79 ms | 7.36 ms | 17.63 ms | 25.17 ms | 48.87 ms | 214 µs | 0 failed | 5 of 5 | 28 samples | rc 0 49s |
| c1-t32-logalone | 3,028 tps | 0.48 ms | 6.54 ms | 7.56 ms | 19.40 ms | 25.05 ms | 574.92 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 54s |
| c4-t8-a | 2,620 tps | 0.07 ms | 0.42 ms | 1.11 ms | 14.42 ms | 17.92 ms | 698.05 ms | 334 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 4,168/s | 3,080 µs (64.6 %) | 1,623 µs (34.0 %) | 4,702 µs | 66 µs (1.4 %) | 7 % | 90 % | 3 % | 4,491 µs | 696 µs | 480 µs |
| c4-t32-b | 4,215/s | 3,079 µs (65.6 %) | 1,553 µs (33.1 %) | 4,632 µs | 63 µs (1.3 %) | 7 % | 90 % | 3 % | 4,207 µs | 706 µs | 488 µs |
| c4-t32-c | 3,401/s | 3,903 µs (60.5 %) | 2,477 µs (38.4 %) | 6,380 µs | 67 µs (1.0 %) | 7 % | 91 % | 3 % | 6,339 µs | 712 µs | 489 µs |
| c4-t32-d | 3,911/s | 3,577 µs (71.5 %) | 1,358 µs (27.1 %) | 4,935 µs | 70 µs (1.4 %) | 8 % | 88 % | 4 % | 4,680 µs | 780 µs | 547 µs |
| c4-t32-floor | 8,028/s | 19 µs (22.4 %) | 1 µs (0.7 %) | 20 µs | 66 µs (76.9 %) | 94 % | 6 % | 0 % | 80 µs | 968 µs | 757 µs |
| c4-t32-logalone | 4,566/s | 2,654 µs (66.0 %) | 1,304 µs (32.4 %) | 3,959 µs | 63 µs (1.6 %) | 8 % | 89 % | 4 % | 3,793 µs | 749 µs | 537 µs |
| c8-t32-a | 3,431/s | 3,987 µs (62.6 %) | 2,328 µs (36.6 %) | 6,315 µs | 51 µs (0.8 %) | 9 % | 90 % | 1 % | 5,733 µs | 390 µs | 514 µs |
| c8-t32-b | 3,077/s | 4,750 µs (62.9 %) | 2,732 µs (36.2 %) | 7,482 µs | 66 µs (0.9 %) | 7 % | 92 % | 1 % | 7,149 µs | 375 µs | 477 µs |
| c8-t32-floor | 5,688/s | 7 µs (10.9 %) | 1 µs (1.2 %) | 7 µs | 53 µs (88.0 %) | 98 % | 2 % | 0 % | 55 µs | 782 µs | 1,106 µs |
| c8-t32-logalone | 4,302/s | 2,812 µs (67.6 %) | 1,297 µs (31.2 %) | 4,110 µs | 49 µs (1.2 %) | 10 % | 88 % | 2 % | 3,925 µs | 453 µs | 585 µs |
| c1-t32-a | 2,822/s | 3,510 µs (42.4 %) | 4,679 µs (56.5 %) | 8,189 µs | 94 µs (1.1 %) | 6 % | 94 % | 0 % | 8,246 µs | 1,106 µs | 335 µs |
| c1-t32-b | 2,587/s | 4,376 µs (47.7 %) | 4,700 µs (51.2 %) | 9,075 µs | 99 µs (1.1 %) | 6 % | 94 % | 0 % | 9,104 µs | 1,127 µs | 348 µs |
| c1-t32-wcpu | 2,437/s | 4,147 µs (71.6 %) | 1,474 µs (25.5 %) | 5,622 µs | 168 µs (2.9 %) | 46 % | 54 % | 1 % | 5,543 µs | 2,505 µs | 1,352 µs |
| c1-t32-floor | 3,611/s | 0 µs (0.1 %) | 0 µs (0.2 %) | 0 µs | 136 µs (99.7 %) | 100 % | 0 % | 0 % | 125 µs | 3,039 µs | 1,554 µs |
| c1-t32-logalone | 2,973/s | 3,228 µs (43.1 %) | 4,169 µs (55.6 %) | 7,397 µs | 100 µs (1.3 %) | 6 % | 93 % | 0 % | 7,361 µs | 1,170 µs | 368 µs |
| c4-t8-a | 2,468/s | 1,573 µs (64.2 %) | 856 µs (34.9 %) | 2,429 µs | 21 µs (0.9 %) | 11 % | 88 % | 0 % | 2,305 µs | 16 µs | 0 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 1,747/s | 551 µs | 23,362/s | 1,247 B | 27.8 MiB/s | 12 rolls | 271 syncs | 15,177 µs | 15.2 % of the window |
| c4-t32-b | 1,805/s | 535 µs | 23,020/s | 1,307 B | 28.7 MiB/s | 12 rolls | 286 syncs | 19,111 µs | 20.2 % of the window |
| c4-t32-c | 1,291/s | 750 µs | 20,308/s | 1,203 B | 23.3 MiB/s | 10 rolls | 251 syncs | 22,864 µs | 21.3 % of the window |
| c4-t32-d | 1,828/s | 524 µs | 20,742/s | 1,365 B | 27.0 MiB/s | 11 rolls | 303 syncs | 17,005 µs | 19.1 % of the window |
| c4-t32-floor | 6,020/s | 1 µs | 8,053/s | 6,583 B | 50.6 MiB/s | 21 rolls | 36 syncs | 124,478 µs | 16.6 % of the window |
| c4-t32-logalone | 2,178/s | 444 µs | 23,634/s | 1,317 B | 29.7 MiB/s | 13 rolls | 1036 syncs | 0 µs | 0.0 % of the window |
| c8-t32-a | 1,463/s | 658 µs | 29,222/s | 884 B | 24.6 MiB/s | 10 rolls | 367 syncs | 18,530 µs | 25.2 % of the window |
| c8-t32-b | 1,184/s | 820 µs | 27,225/s | 854 B | 22.2 MiB/s | 9 rolls | 341 syncs | 18,788 µs | 23.7 % of the window |
| c8-t32-floor | 4,841/s | 1 µs | 5,650/s | 7,099 B | 38.3 MiB/s | 16 rolls | 43 syncs | 125,875 µs | 20.0 % of the window |
| c8-t32-logalone | 2,289/s | 412 µs | 31,850/s | 967 B | 29.4 MiB/s | 12 rolls | 1246 syncs | 0 µs | 0.0 % of the window |
| c1-t32-a | 202/s | 4,921 µs | 11,203/s | 1,730 B | 18.5 MiB/s | 7 rolls | 313 syncs | 13,218 µs | 15.3 % of the window |
| c1-t32-b | 187/s | 5,303 µs | 10,208/s | 1,825 B | 17.8 MiB/s | 8 rolls | 331 syncs | 17,982 µs | 22.0 % of the window |
| c1-t32-wcpu | 1,067/s | 644 µs | 3,636/s | 4,892 B | 17.0 MiB/s | 7 rolls | 205 syncs | 20,140 µs | 15.3 % of the window |
| c1-t32-floor | 2,576/s | 0 µs | 2,576/s | 9,713 B | 23.9 MiB/s | 10 rolls | 73 syncs | 51,150 µs | 13.8 % of the window |
| c1-t32-logalone | 235/s | 4,211 µs | 11,399/s | 1,808 B | 19.7 MiB/s | 8 rolls | 694 syncs | 0 µs | 0.0 % of the window |
| c4-t8-a | 1,704/s | 566 µs | 19,223/s | 933 B | 17.1 MiB/s | 7 rolls | 127 syncs | 27,042 µs | 12.7 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a | log sync | 94.3 % of events, 28 % of time | 3.7 % of events, 11 % of time | 1.9 % of events, 38 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 12 % of time |
| c4-t32-a | `w3_sync_wait` | 64.3 % of events, 2 % of time | 16.5 % of events, 13 % of time | 18.2 % of events, 64 % of time | 0.9 % of events, 12 % of time | 0.1 % of events, 8 % of time |
| c4-t32-a | `w4_sync` | 88.9 % of events, 10 % of time | 7.8 % of events, 10 % of time | 2.5 % of events, 18 % of time | 0.7 % of events, 22 % of time | 0.2 % of events, 41 % of time |
| c4-t32-b | log sync | 95.0 % of events, 29 % of time | 3.2 % of events, 9 % of time | 1.7 % of events, 35 % of time | 0.1 % of events, 13 % of time | 0.0 % of events, 14 % of time |
| c4-t32-b | `w3_sync_wait` | 65.5 % of events, 2 % of time | 15.9 % of events, 12 % of time | 17.5 % of events, 60 % of time | 1.0 % of events, 13 % of time | 0.1 % of events, 13 % of time |
| c4-t32-b | `w4_sync` | 90.8 % of events, 10 % of time | 6.2 % of events, 7 % of time | 2.0 % of events, 15 % of time | 0.9 % of events, 31 % of time | 0.2 % of events, 37 % of time |
| c4-t32-c | log sync | 91.5 % of events, 20 % of time | 6.2 % of events, 13 % of time | 1.9 % of events, 28 % of time | 0.3 % of events, 17 % of time | 0.0 % of events, 22 % of time |
| c4-t32-c | `w3_sync_wait` | 57.2 % of events, 1 % of time | 21.5 % of events, 10 % of time | 19.3 % of events, 55 % of time | 1.9 % of events, 20 % of time | 0.1 % of events, 14 % of time |
| c4-t32-c | `w4_sync` | 86.6 % of events, 6 % of time | 9.7 % of events, 6 % of time | 2.4 % of events, 10 % of time | 1.1 % of events, 22 % of time | 0.2 % of events, 55 % of time |
| c4-t32-d | log sync | 95.7 % of events, 29 % of time | 2.3 % of events, 7 % of time | 1.7 % of events, 37 % of time | 0.2 % of events, 14 % of time | 0.0 % of events, 12 % of time |
| c4-t32-d | `w3_sync_wait` | 64.5 % of events, 1 % of time | 14.5 % of events, 11 % of time | 19.6 % of events, 60 % of time | 1.2 % of events, 13 % of time | 0.1 % of events, 15 % of time |
| c4-t32-d | `w4_sync` | 92.8 % of events, 13 % of time | 4.2 % of events, 5 % of time | 1.9 % of events, 16 % of time | 1.0 % of events, 33 % of time | 0.1 % of events, 33 % of time |
| c4-t32-floor | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4-t32-floor | `w3_sync_wait` | 100.0 % of events, 90 % of time | 0.0 % of events, 10 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4-t32-floor | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c4-t32-logalone | log sync | 96.2 % of events, 35 % of time | 2.4 % of events, 8 % of time | 1.4 % of events, 33 % of time | 0.1 % of events, 7 % of time | 0.0 % of events, 17 % of time |
| c4-t32-logalone | `w3_sync_wait` | 69.7 % of events, 2 % of time | 13.0 % of events, 11 % of time | 16.8 % of events, 67 % of time | 0.4 % of events, 11 % of time | 0.1 % of events, 8 % of time |
| c4-t32-logalone | `w4_sync` | 95.6 % of events, 12 % of time | 3.1 % of events, 4 % of time | 1.0 % of events, 9 % of time | 0.1 % of events, 6 % of time | 0.2 % of events, 70 % of time |
| c8-t32-a | log sync | 93.8 % of events, 21 % of time | 3.7 % of events, 11 % of time | 2.2 % of events, 39 % of time | 0.2 % of events, 14 % of time | 0.0 % of events, 16 % of time |
| c8-t32-a | `w3_sync_wait` | 55.7 % of events, 1 % of time | 19.6 % of events, 12 % of time | 23.1 % of events, 62 % of time | 1.5 % of events, 15 % of time | 0.1 % of events, 10 % of time |
| c8-t32-a | `w4_sync` | 86.4 % of events, 7 % of time | 9.3 % of events, 9 % of time | 3.1 % of events, 16 % of time | 1.0 % of events, 27 % of time | 0.2 % of events, 42 % of time |
| c8-t32-b | log sync | 91.9 % of events, 17 % of time | 5.2 % of events, 11 % of time | 2.5 % of events, 35 % of time | 0.4 % of events, 18 % of time | 0.0 % of events, 18 % of time |
| c8-t32-b | `w3_sync_wait` | 51.9 % of events, 1 % of time | 18.9 % of events, 8 % of time | 26.8 % of events, 64 % of time | 2.4 % of events, 19 % of time | 0.1 % of events, 8 % of time |
| c8-t32-b | `w4_sync` | 85.0 % of events, 6 % of time | 10.1 % of events, 8 % of time | 3.3 % of events, 14 % of time | 1.4 % of events, 21 % of time | 0.2 % of events, 51 % of time |
| c8-t32-floor | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c8-t32-floor | `w3_sync_wait` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c8-t32-floor | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c8-t32-logalone | log sync | 95.9 % of events, 32 % of time | 2.6 % of events, 9 % of time | 1.4 % of events, 37 % of time | 0.1 % of events, 6 % of time | 0.0 % of events, 15 % of time |
| c8-t32-logalone | `w3_sync_wait` | 65.1 % of events, 2 % of time | 15.4 % of events, 13 % of time | 19.3 % of events, 73 % of time | 0.2 % of events, 5 % of time | 0.1 % of events, 8 % of time |
| c8-t32-logalone | `w4_sync` | 94.5 % of events, 12 % of time | 4.1 % of events, 5 % of time | 1.0 % of events, 9 % of time | 0.1 % of events, 8 % of time | 0.2 % of events, 67 % of time |
| c1-t32-a | log sync | 1.8 % of events, 0 % of time | 91.7 % of events, 62 % of time | 5.6 % of events, 14 % of time | 0.8 % of events, 9 % of time | 0.1 % of events, 15 % of time |
| c1-t32-a | `w3_sync_wait` | 23.3 % of events, 1 % of time | 69.4 % of events, 40 % of time | 6.5 % of events, 21 % of time | 0.7 % of events, 12 % of time | 0.2 % of events, 25 % of time |
| c1-t32-a | `w4_sync` | 0.7 % of events, 0 % of time | 92.7 % of events, 64 % of time | 5.7 % of events, 15 % of time | 0.7 % of events, 8 % of time | 0.1 % of events, 13 % of time |
| c1-t32-b | log sync | 2.5 % of events, 0 % of time | 88.3 % of events, 53 % of time | 7.8 % of events, 18 % of time | 1.3 % of events, 12 % of time | 0.1 % of events, 16 % of time |
| c1-t32-b | `w3_sync_wait` | 22.8 % of events, 1 % of time | 66.0 % of events, 32 % of time | 10.1 % of events, 27 % of time | 0.8 % of events, 13 % of time | 0.2 % of events, 27 % of time |
| c1-t32-b | `w4_sync` | 1.0 % of events, 0 % of time | 90.0 % of events, 61 % of time | 7.7 % of events, 21 % of time | 1.2 % of events, 11 % of time | 0.0 % of events, 7 % of time |
| c1-t32-wcpu | log sync | 93.1 % of events, 18 % of time | 4.6 % of events, 12 % of time | 2.0 % of events, 37 % of time | 0.2 % of events, 11 % of time | 0.0 % of events, 22 % of time |
| c1-t32-wcpu | `w3_sync_wait` | 65.0 % of events, 0 % of time | 14.2 % of events, 11 % of time | 19.6 % of events, 52 % of time | 0.9 % of events, 9 % of time | 0.2 % of events, 27 % of time |
| c1-t32-wcpu | `w4_sync` | 89.8 % of events, 9 % of time | 7.1 % of events, 8 % of time | 2.5 % of events, 19 % of time | 0.5 % of events, 13 % of time | 0.1 % of events, 51 % of time |
| c1-t32-floor | log sync | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1-t32-floor | `w3_sync_wait` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1-t32-floor | `w4_sync` | 100.0 % of events, 100 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time | 0.0 % of events, 0 % of time |
| c1-t32-logalone | log sync | 5.9 % of events, 0 % of time | 89.3 % of events, 65 % of time | 4.1 % of events, 12 % of time | 0.6 % of events, 5 % of time | 0.1 % of events, 17 % of time |
| c1-t32-logalone | `w3_sync_wait` | 24.3 % of events, 1 % of time | 69.2 % of events, 42 % of time | 6.2 % of events, 21 % of time | 0.2 % of events, 4 % of time | 0.2 % of events, 31 % of time |
| c1-t32-logalone | `w4_sync` | 1.5 % of events, 0 % of time | 93.4 % of events, 70 % of time | 4.3 % of events, 13 % of time | 0.7 % of events, 5 % of time | 0.1 % of events, 12 % of time |
| c4-t8-a | log sync | 94.1 % of events, 25 % of time | 4.0 % of events, 11 % of time | 1.6 % of events, 34 % of time | 0.2 % of events, 15 % of time | 0.0 % of events, 15 % of time |
| c4-t8-a | `w3_sync_wait` | 81.3 % of events, 4 % of time | 10.5 % of events, 10 % of time | 7.6 % of events, 60 % of time | 0.6 % of events, 15 % of time | 0.0 % of events, 11 % of time |
| c4-t8-a | `w4_sync` | 93.2 % of events, 17 % of time | 4.7 % of events, 9 % of time | 1.6 % of events, 22 % of time | 0.4 % of events, 18 % of time | 0.1 % of events, 34 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c4-t32-a | 940 syncs (2.0 %) | 60.5 % | 193 syncs (20.5 %) | 44470 syncs (94.3 %) | 654 syncs (1.5 %) | 2.1 % | 31.7 % |
| c4-t32-b | 905 syncs (1.9 %) | 61.3 % | 241 syncs (26.6 %) | 46289 syncs (95.0 %) | 635 syncs (1.4 %) | 2.1 % | 37.6 % |
| c4-t32-c | 787 syncs (2.3 %) | 67.3 % | 237 syncs (30.1 %) | 31902 syncs (91.5 %) | 580 syncs (1.8 %) | 2.6 % | 36.5 % |
| c4-t32-d | 959 syncs (1.9 %) | 63.1 % | 243 syncs (25.3 %) | 47236 syncs (95.7 %) | 818 syncs (1.7 %) | 2.3 % | 37.5 % |
| c4-t32-floor | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 162551 syncs (100.0 %) | 27398 syncs (16.9 %) | 16.9 % | 18.8 % |
| c4-t32-logalone | 845 syncs (1.4 %) | 57.4 % | 48 syncs (5.7 %) | 56571 syncs (96.2 %) | 2149 syncs (3.8 %) | 3.8 % | 62.9 % |
| c8-t32-a | 967 syncs (2.4 %) | 68.5 % | 259 syncs (26.8 %) | 37076 syncs (93.8 %) | 896 syncs (2.4 %) | 3.5 % | 47.5 % |
| c8-t32-b | 942 syncs (2.9 %) | 71.7 % | 269 syncs (28.6 %) | 29387 syncs (91.9 %) | 741 syncs (2.5 %) | 3.8 % | 44.4 % |
| c8-t32-floor | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 130718 syncs (100.0 %) | 25386 syncs (19.4 %) | 19.4 % | 22.7 % |
| c8-t32-logalone | 907 syncs (1.5 %) | 58.6 % | 60 syncs (6.6 %) | 59302 syncs (95.9 %) | 3469 syncs (5.8 %) | 6.0 % | 75.6 % |
| c1-t32-a | 352 syncs (6.4 %) | 38.1 % | 151 syncs (42.9 %) | 101 syncs (1.8 %) | 6 syncs (5.9 %) | 14.1 % | 34.3 % |
| c1-t32-b | 463 syncs (9.2 %) | 46.5 % | 216 syncs (46.7 %) | 128 syncs (2.5 %) | 11 syncs (8.6 %) | 16.5 % | 42.1 % |
| c1-t32-wcpu | 639 syncs (2.2 %) | 70.5 % | 151 syncs (23.6 %) | 26827 syncs (93.1 %) | 927 syncs (3.5 %) | 4.4 % | 27.7 % |
| c1-t32-floor | 0 syncs (0.0 %) | 0.0 % | 0 syncs (-) | 69553 syncs (100.0 %) | 8985 syncs (12.9 %) | 12.9 % | 18.3 % |
| c1-t32-logalone | 305 syncs (4.8 %) | 34.4 % | 51 syncs (16.7 %) | 375 syncs (5.9 %) | 6 syncs (1.6 %) | 13.8 % | 42.1 % |
| c4-t8-a | 863 syncs (1.9 %) | 64.1 % | 133 syncs (15.4 %) | 43291 syncs (94.1 %) | 350 syncs (0.8 %) | 1.2 % | 20.4 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c4-t32-a | 874 syncs, 148 of them beside | 57 syncs, 44 of them beside | 9 syncs, 1 of them beside | 4,338 µs | 469 µs | 16.7 % | 85.1 % of what it was |
| c4-t32-b | 826 syncs, 180 of them beside | 69 syncs, 59 of them beside | 10 syncs, 2 of them beside | 5,640 µs | 428 µs | 21.7 % | 80.0 % of what it was |
| c4-t32-c | 664 syncs, 160 of them beside | 113 syncs, 76 of them beside | 10 syncs, 1 of them beside | 6,487 µs | 596 µs | 22.6 % | 79.5 % of what it was |
| c4-t32-d | 857 syncs, 170 of them beside | 93 syncs, 72 of them beside | 9 syncs, 1 of them beside | 4,495 µs | 431 µs | 19.5 % | 82.4 % of what it was |
| c4-t32-floor | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 17.2 % | 99.5 % of what it was |
| c4-t32-logalone | 799 syncs, 48 of them beside | 34 syncs, 0 of them beside | 12 syncs, 0 of them beside | 449 µs | 444 µs | 3.9 % | 100.0 % of what it was |
| c8-t32-a | 880 syncs, 188 of them beside | 77 syncs, 69 of them beside | 10 syncs, 2 of them beside | 5,254 µs | 490 µs | 28.1 % | 74.5 % of what it was |
| c8-t32-b | 798 syncs, 174 of them beside | 135 syncs, 94 of them beside | 9 syncs, 1 of them beside | 5,561 µs | 631 µs | 26.0 % | 77.0 % of what it was |
| c8-t32-floor | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 1 µs | 1 µs | 19.9 % | 99.4 % of what it was |
| c8-t32-logalone | 858 syncs, 58 of them beside | 38 syncs, 0 of them beside | 11 syncs, 2 of them beside | 601 µs | 399 µs | 8.8 % | 97.1 % of what it was |
| c1-t32-a | 305 syncs, 132 of them beside | 41 syncs, 19 of them beside | 6 syncs, 0 of them beside | 6,458 µs | 4,668 µs | 18.5 % | 94.9 % of what it was |
| c1-t32-b | 393 syncs, 179 of them beside | 64 syncs, 37 of them beside | 6 syncs, 0 of them beside | 7,405 µs | 4,888 µs | 23.0 % | 92.2 % of what it was |
| c1-t32-wcpu | 572 syncs, 126 of them beside | 60 syncs, 24 of them beside | 7 syncs, 1 of them beside | 3,110 µs | 531 µs | 21.3 % | 82.4 % of what it was |
| c1-t32-floor | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 syncs, 0 of them beside | 0 µs | 0 µs | 14.1 % | 98.7 % of what it was |
| c1-t32-logalone | 260 syncs, 38 of them beside | 39 syncs, 12 of them beside | 6 syncs, 1 of them beside | 3,773 µs | 4,281 µs | 12.4 % | 101.7 % of what it was |
| c4-t8-a | 740 syncs, 76 of them beside | 115 syncs, 57 of them beside | 8 syncs, 0 of them beside | 6,665 µs | 494 µs | 13.7 % | 87.3 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c4-t32-a | 15,402 B | 38,387 B | 26,459 B | 168,542 B |
| c4-t32-b | 15,509 B | 36,890 B | 27,992 B | 190,308 B |
| c4-t32-c | 17,497 B | 28,364 B | 36,518 B | 125,390 B |
| c4-t32-d | 14,713 B | 28,722 B | 24,203 B | 149,438 B |
| c4-t32-floor | 8,806 B | - | - | - |
| c4-t32-logalone | 14,194 B | 18,541 B | 11,662 B | 54,509 B |
| c8-t32-a | 15,577 B | 51,793 B | 35,614 B | 151,749 B |
| c8-t32-b | 17,641 B | 39,603 B | 37,202 B | 99,470 B |
| c8-t32-floor | 8,286 B | - | - | - |
| c8-t32-logalone | 13,132 B | 25,288 B | 10,127 B | 67,310 B |
| c1-t32-a | 41,422 B | 95,469 B | 114,109 B | 127,857 B |
| c1-t32-b | 48,836 B | 99,285 B | 117,246 B | 100,823 B |
| c1-t32-wcpu | 15,571 B | 29,951 B | 30,694 B | 71,598 B |
| c1-t32-floor | 9,713 B | - | - | - |
| c1-t32-logalone | 24,655 B | 90,876 B | 104,259 B | 106,474 B |
| c4-t8-a | 10,275 B | 12,665 B | 13,494 B | 45,286 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c4-t32-a | CPU 3 | 16.9 ms/s | 28 µs |
| c4-t32-b | CPU 1 | 17.4 ms/s | 29 µs |
| c4-t32-c | CPU 1 | 12.8 ms/s | 24 µs |
| c4-t32-d | CPU 3 | 17.2 ms/s | 24 µs |
| c4-t32-floor | CPU 2 | 17.5 ms/s | 14 µs |
| c4-t32-logalone | CPU 3 | 20.3 ms/s | 27 µs |
| c8-t32-a | CPU 7 | 14.6 ms/s | 8 µs |
| c8-t32-b | CPU 4 | 12.5 ms/s | 9 µs |
| c8-t32-floor | CPU 0 | 14.5 ms/s | 3 µs |
| c8-t32-logalone | CPU 6 | 21.7 ms/s | 8 µs |
| c1-t32-a | CPU 0 | 3.3 ms/s | 2,947 µs |
| c1-t32-b | CPU 0 | 3.1 ms/s | 2,889 µs |
| c1-t32-wcpu | CPU 1 | 5.0 ms/s | 1 µs |
| c1-t32-floor | CPU 0 | 0.8 ms/s | 2 µs |
| c1-t32-logalone | CPU 0 | 3.7 ms/s | 2,815 µs |
| c4-t8-a | CPU 0 | 13.9 ms/s | 10 µs |

## classes.py

### The two spans a commit, by the class of the event they were spent in (estimated split of an exact sum)

| cell | `w3_sync_wait` + `w4_sync` | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a | 4,702 µs | 786 µs (16.7 %) | 2,260 µs (48.1 %) | 732 µs (15.6 %) | 924 µs (19.6 %) |
| c4-t32-b | 4,632 µs | 693 µs (15.0 %) | 2,083 µs (45.0 %) | 875 µs (18.9 %) | 981 µs (21.2 %) |
| c4-t32-c | 6,380 µs | 748 µs (11.7 %) | 2,412 µs (37.8 %) | 1,313 µs (20.6 %) | 1,907 µs (29.9 %) |
| c4-t32-d | 4,935 µs | 698 µs (14.2 %) | 2,361 µs (47.8 %) | 898 µs (18.2 %) | 978 µs (19.8 %) |
| c4-t32-floor | 20 µs | 20 µs (99.7 %) | 0 µs (0.3 %) | 0 µs (0.0 %) | 0 µs (0.0 %) |
| c4-t32-logalone | 3,959 µs | 562 µs (14.2 %) | 1,891 µs (47.8 %) | 371 µs (9.4 %) | 1,134 µs (28.6 %) |
| c8-t32-a | 6,315 µs | 873 µs (13.8 %) | 2,861 µs (45.3 %) | 1,216 µs (19.3 %) | 1,364 µs (21.6 %) |
| c8-t32-b | 7,482 µs | 784 µs (10.5 %) | 3,451 µs (46.1 %) | 1,461 µs (19.5 %) | 1,786 µs (23.9 %) |
| c8-t32-floor | 7 µs | 7 µs (100.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) |
| c8-t32-logalone | 4,110 µs | 613 µs (14.9 %) | 2,163 µs (52.6 %) | 254 µs (6.2 %) | 1,080 µs (26.3 %) |
| c1-t32-a | 8,189 µs | 4,436 µs (54.2 %) | 1,447 µs (17.7 %) | 791 µs (9.7 %) | 1,515 µs (18.5 %) |
| c1-t32-b | 9,075 µs | 4,317 µs (47.6 %) | 2,171 µs (23.9 %) | 1,086 µs (12.0 %) | 1,500 µs (16.5 %) |
| c1-t32-wcpu | 5,622 µs | 747 µs (13.3 %) | 2,441 µs (43.4 %) | 569 µs (10.1 %) | 1,865 µs (33.2 %) |
| c1-t32-floor | 0 µs | 0 µs (100.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) | 0 µs (0.0 %) |
| c1-t32-logalone | 7,397 µs | 4,334 µs (58.6 %) | 1,235 µs (16.7 %) | 337 µs (4.5 %) | 1,492 µs (20.2 %) |
| c4-t8-a | 2,429 µs | 433 µs (17.8 %) | 1,133 µs (46.7 %) | 400 µs (16.5 %) | 462 µs (19.0 %) |

### The same split's bounds: each event at its bucket's lower edge, or at its upper (and never beyond the exact sum less the other classes' lower edges)

| cell | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|
| c4-t32-a | 12.3 to 24.7 % | 36.0 to 56.5 % | 11.5 to 22.9 % | 14.3 to 28.2 % |
| c4-t32-b | 11.3 to 22.7 % | 34.5 to 53.3 % | 14.2 to 28.4 % | 15.9 to 31.6 % |
| c4-t32-c | 8.8 to 17.6 % | 27.9 to 47.3 % | 15.5 to 30.9 % | 22.9 to 37.6 % |
| c4-t32-d | 10.4 to 20.8 % | 35.6 to 57.0 % | 13.3 to 26.5 % | 14.5 to 29.0 % |
| c4-t32-floor | - | - | - | - |
| c4-t32-logalone | 10.8 to 21.6 % | 36.8 to 54.2 % | 7.2 to 14.4 % | 21.5 to 34.3 % |
| c8-t32-a | 10.0 to 20.0 % | 33.9 to 53.1 % | 13.8 to 27.5 % | 15.1 to 30.1 % |
| c8-t32-b | 7.4 to 14.8 % | 32.9 to 54.6 % | 13.8 to 27.7 % | 16.7 to 31.5 % |
| c8-t32-floor | - | - | - | - |
| c8-t32-logalone | 11.3 to 22.6 % | 40.5 to 58.2 % | 4.7 to 9.3 % | 19.3 to 32.0 % |
| c1-t32-a | 36.8 to 68.2 % | 12.2 to 24.4 % | 6.7 to 13.4 % | 12.9 to 25.8 % |
| c1-t32-b | 31.4 to 60.8 % | 16.1 to 32.2 % | 8.0 to 16.1 % | 11.3 to 22.7 % |
| c1-t32-wcpu | 9.9 to 19.7 % | 32.2 to 54.9 % | 7.5 to 15.0 % | 24.6 to 46.1 % |
| c1-t32-floor | - | - | - | - |
| c1-t32-logalone | 39.3 to 71.1 % | 11.6 to 23.1 % | 3.1 to 6.2 % | 14.2 to 28.4 % |
| c4-t8-a | 12.1 to 24.2 % | 31.1 to 58.5 % | 11.1 to 22.2 % | 13.0 to 25.9 % |

### Log syncs of each class begun beside a data-file sync

| cell | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a | 654 of 44470 syncs (1.5 %) | 156 of 1763 syncs (8.8 %) | 148 of 874 syncs (16.9 %) | 44 of 57 syncs (77.2 %) | 1 of 9 syncs (11.1 %) |
| c4-t32-b | 635 of 46289 syncs (1.4 %) | 125 of 1540 syncs (8.1 %) | 180 of 826 syncs (21.8 %) | 59 of 69 syncs (85.5 %) | 2 of 10 syncs (20.0 %) |
| c4-t32-c | 580 of 31902 syncs (1.8 %) | 94 of 2172 syncs (4.3 %) | 160 of 664 syncs (24.1 %) | 76 of 113 syncs (67.3 %) | 1 of 10 syncs (10.0 %) |
| c4-t32-d | 818 of 47236 syncs (1.7 %) | 55 of 1158 syncs (4.7 %) | 170 of 857 syncs (19.8 %) | 72 of 93 syncs (77.4 %) | 1 of 9 syncs (11.1 %) |
| c4-t32-floor | 27398 of 162551 syncs (16.9 %) | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs |
| c4-t32-logalone | 2149 of 56571 syncs (3.8 %) | 66 of 1395 syncs (4.7 %) | 48 of 799 syncs (6.0 %) | 0 of 34 syncs (0.0 %) | 0 of 12 syncs (0.0 %) |
| c8-t32-a | 896 of 37076 syncs (2.4 %) | 237 of 1465 syncs (16.2 %) | 188 of 880 syncs (21.4 %) | 69 of 77 syncs (89.6 %) | 2 of 10 syncs (20.0 %) |
| c8-t32-b | 741 of 29387 syncs (2.5 %) | 215 of 1649 syncs (13.0 %) | 174 of 798 syncs (21.8 %) | 94 of 135 syncs (69.6 %) | 1 of 9 syncs (11.1 %) |
| c8-t32-floor | 25386 of 130718 syncs (19.4 %) | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs |
| c8-t32-logalone | 3469 of 59302 syncs (5.8 %) | 195 of 1603 syncs (12.2 %) | 58 of 858 syncs (6.8 %) | 0 of 38 syncs (0.0 %) | 2 of 11 syncs (18.2 %) |
| c1-t32-a | 6 of 101 syncs (5.9 %) | 614 of 5010 syncs (12.3 %) | 132 of 305 syncs (43.3 %) | 19 of 41 syncs (46.3 %) | 0 of 6 syncs (0.0 %) |
| c1-t32-b | 11 of 128 syncs (8.6 %) | 607 of 4467 syncs (13.6 %) | 179 of 393 syncs (45.5 %) | 37 of 64 syncs (57.8 %) | 0 of 6 syncs (0.0 %) |
| c1-t32-wcpu | 927 of 26827 syncs (3.5 %) | 190 of 1339 syncs (14.2 %) | 126 of 572 syncs (22.0 %) | 24 of 60 syncs (40.0 %) | 1 of 7 syncs (14.3 %) |
| c1-t32-floor | 8985 of 69553 syncs (12.9 %) | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs | 0 of 0 syncs |
| c1-t32-logalone | 6 of 375 syncs (1.6 %) | 820 of 5669 syncs (14.5 %) | 38 of 260 syncs (14.6 %) | 12 of 39 syncs (30.8 %) | 1 of 6 syncs (16.7 %) |
| c4-t8-a | 350 of 43291 syncs (0.8 %) | 51 of 1861 syncs (2.7 %) | 76 of 740 syncs (10.3 %) | 57 of 115 syncs (49.6 %) | 0 of 8 syncs (0.0 %) |

### Second by second: the 8.2 to 16.4 ms syncs beside a body's build, the checkpoint's seconds, the roll

| cell | body seconds | log syncs of 8.2 to 16.4 ms in them | the other seconds | in them | seconds of 10 data-file syncs and over | data-file syncs in one | log syncs in one | log syncs in another second | the rolls' hold, summed | a roll's sync, mean | the next body at the roll: ready, waited for, built inline |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 18 seconds | 552 syncs, 30.7 a second, 1.81 % of the log syncs there | 9 seconds | 322 syncs, 35.8 a second, 1.93 % of the log syncs there | 9 seconds | 17 to 58 syncs | 246 to 2,277 syncs | 453 to 2,803 syncs | 45,061 µs | 459 µs | 12, 0, 0 rolls |
| c4-t32-b | 20 seconds | 597 syncs, 29.9 a second, 1.78 % of the log syncs there | 7 seconds | 229 syncs, 32.7 a second, 1.52 % of the log syncs there | 10 seconds | 14 to 49 syncs | 173 to 2,395 syncs | 1,369 to 2,817 syncs | 54,704 µs | 32 µs | 12, 0, 0 rolls |
| c4-t32-c | 19 seconds | 463 syncs, 24.4 a second, 2.15 % of the log syncs there | 8 seconds | 201 syncs, 25.1 a second, 1.51 % of the log syncs there | 11 seconds | 10 to 44 syncs | 34 to 2,498 syncs | 17 to 2,530 syncs | 31,505 µs | 14 µs | 10, 0, 0 rolls |
| c4-t32-d | 17 seconds | 514 syncs, 30.2 a second, 1.77 % of the log syncs there | 10 seconds | 343 syncs, 34.3 a second, 1.69 % of the log syncs there | 8 seconds | 13 to 60 syncs | 250 to 2,204 syncs | 1,503 to 2,929 syncs | 101,579 µs | 278 µs | 11, 0, 0 rolls |
| c4-t32-floor | 0 seconds | - | 27 seconds | 0 syncs, 0.0 a second, 0.00 % of the log syncs there | 1 seconds | 11 to 11 syncs | 6,073 to 6,073 syncs | 5,584 to 6,405 syncs | 525 µs | 0 µs | 21, 0, 0 rolls |
| c4-t32-logalone | 20 seconds | 569 syncs, 28.4 a second, 1.32 % of the log syncs there | 7 seconds | 230 syncs, 32.9 a second, 1.46 % of the log syncs there | 7 seconds | 45 to 247 syncs | 773 to 3,046 syncs | 787 to 3,007 syncs | 28,452 µs | 50 µs | 13, 0, 0 rolls |
| c8-t32-a | 18 seconds | 532 syncs, 29.6 a second, 2.00 % of the log syncs there | 9 seconds | 348 syncs, 38.7 a second, 2.71 % of the log syncs there | 7 seconds | 19 to 85 syncs | 66 to 760 syncs | 4 to 2,948 syncs | 61,852 µs | 49 µs | 10, 0, 0 rolls |
| c8-t32-b | 18 seconds | 383 syncs, 21.3 a second, 1.77 % of the log syncs there | 9 seconds | 415 syncs, 46.1 a second, 4.03 % of the log syncs there | 10 seconds | 10 to 59 syncs | 41 to 1,993 syncs | 489 to 3,076 syncs | 102,205 µs | 31 µs | 9, 0, 0 rolls |
| c8-t32-floor | 0 seconds | - | 27 seconds | 0 syncs, 0.0 a second, 0.00 % of the log syncs there | 1 seconds | 12 to 12 syncs | 4,838 to 4,838 syncs | 3,893 to 6,000 syncs | 361 µs | 0 µs | 16, 0, 0 rolls |
| c8-t32-logalone | 20 seconds | 610 syncs, 30.5 a second, 1.38 % of the log syncs there | 7 seconds | 248 syncs, 35.4 a second, 1.42 % of the log syncs there | 12 seconds | 33 to 188 syncs | 1,339 to 2,956 syncs | 1,077 to 2,953 syncs | 33,380 µs | 49 µs | 12, 0, 0 rolls |
| c1-t32-a | 12 seconds | 142 syncs, 11.8 a second, 7.72 % of the log syncs there | 15 seconds | 163 syncs, 10.9 a second, 4.50 % of the log syncs there | 8 seconds | 13 to 51 syncs | 124 to 274 syncs | 73 to 278 syncs | 36,419 µs | 25 µs | 7, 0, 0 rolls |
| c1-t32-b | 12 seconds | 155 syncs, 12.9 a second, 8.24 % of the log syncs there | 15 seconds | 238 syncs, 15.9 a second, 7.49 % of the log syncs there | 10 seconds | 10 to 57 syncs | 88 to 233 syncs | 99 to 289 syncs | 17,634 µs | 0 µs | 8, 0, 0 rolls |
| c1-t32-wcpu | 14 seconds | 250 syncs, 17.9 a second, 1.96 % of the log syncs there | 13 seconds | 322 syncs, 24.8 a second, 2.01 % of the log syncs there | 10 seconds | 10 to 35 syncs | 145 to 1,838 syncs | 611 to 1,658 syncs | 55,573 µs | 24 µs | 7, 0, 0 rolls |
| c1-t32-floor | 0 seconds | - | 27 seconds | 0 syncs, 0.0 a second, 0.00 % of the log syncs there | 3 seconds | 15 to 16 syncs | 2,498 to 2,578 syncs | 2,412 to 2,688 syncs | 187 µs | 0 µs | 10, 0, 0 rolls |
| c1-t32-logalone | 12 seconds | 134 syncs, 11.2 a second, 6.06 % of the log syncs there | 15 seconds | 126 syncs, 8.4 a second, 3.05 % of the log syncs there | 6 seconds | 101 to 128 syncs | 196 to 282 syncs | 107 to 384 syncs | 63,246 µs | 0 µs | 8, 0, 0 rolls |
| c4-t8-a | 14 seconds | 344 syncs, 24.6 a second, 1.55 % of the log syncs there | 13 seconds | 396 syncs, 30.5 a second, 1.66 % of the log syncs there | 5 seconds | 14 to 27 syncs | 936 to 1,393 syncs | 699 to 2,881 syncs | 24,046 µs | 68 µs | 7, 0, 0 rolls |

## Rolls and the longest syncs, second by second (rollsync.py)

| cell | rolls | syncs of 262 ms and over | each second, three counts: rolls / syncs of 262 ms and over / syncs of 16.4 to 262 ms | each long sync's place, as a fraction of its segment's seconds (0 the roll, 0.5 the body's ask, 1 the next roll) |
|---|---|---|---|---|
| c4-t32-a | 12 rolls | 9 syncs | 1/0/0 0/1/0 1/0/1 0/0/8 0/1/0 1/0/0 0/1/0 1/0/1 0/0/7 1/0/4 0/0/2 0/1/1 1/0/2 0/1/9 1/0/0 0/1/0 1/0/0 0/0/1 0/1/8 1/0/1 0/1/0 1/0/0 0/1/2 1/0/8 0/0/2 1/0/0 0/0/0 | 0.50, 0.67, 0.50, 0.67, 0.50, 0.50, 0.67, 0.50, 0.50 |
| c4-t32-b | 12 rolls | 10 syncs | 1/0/9 0/0/0 0/1/0 1/0/0 0/1/1 1/0/8 0/1/1 1/0/0 0/0/0 0/0/5 1/0/12 0/1/0 1/0/0 0/0/1 1/0/0 0/1/9 1/0/2 0/1/0 1/0/0 0/0/1 0/1/5 1/0/2 0/1/3 1/0/0 0/1/2 1/0/8 0/1/0 | 0.67, 0.50, 0.50, 0.50, 0.50, 0.50, 0.67, 0.50, 0.50, 0.50 |
| c4-t32-c | 10 rolls | 10 syncs | 0/1/0 1/0/1 0/0/10 0/1/0 1/0/2 1/1/0 0/0/1 0/1/10 0/0/13 0/0/10 1/1/1 0/0/0 0/1/1 1/0/6 0/1/0 1/0/0 0/0/0 0/1/9 1/0/6 0/0/1 0/1/0 1/0/1 0/0/8 0/1/1 1/0/29 0/0/2 1/0/1 | before the first roll, 0.67, 0.00, 0.40, 0.00, 0.67, 0.50, 0.67, 0.67, 0.67 |
| c4-t32-d | 11 rolls | 9 syncs | 0/1/11 1/0/1 0/0/0 0/1/1 1/0/14 0/0/13 1/0/1 0/1/1 1/0/0 0/0/0 0/0/12 1/0/1 0/1/0 1/0/1 0/0/0 0/1/9 1/0/2 0/0/1 1/0/0 0/1/1 1/0/11 0/1/0 1/0/0 0/0/0 0/1/4 1/0/9 0/1/0 | before the first roll, 0.67, 0.50, 0.50, 0.67, 0.50, 0.50, 0.67, 0.33 |
| c4-t32-floor | 21 rolls | 0 syncs | 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 1/0/0 1/0/0 1/0/0 0/0/0 1/0/0 | - |
| c4-t32-logalone | 13 rolls | 12 syncs | 0/1/0 1/0/0 0/1/0 1/0/0 0/0/0 0/1/16 1/0/7 0/0/6 1/0/1 0/1/1 1/0/0 0/1/1 1/0/0 0/0/0 1/1/0 0/1/0 1/0/0 0/0/0 0/1/0 1/0/2 1/1/0 0/1/0 1/0/0 0/0/0 1/1/0 0/1/0 1/0/0 | before the first roll, 0.50, 0.67, 0.50, 0.50, 0.00, 0.50, 0.67, 0.00, 0.50, 0.00, 0.50 |
| c8-t32-a | 10 rolls | 10 syncs | 0/0/9 1/1/1 0/0/0 0/1/1 1/0/0 0/0/11 1/0/0 0/1/0 1/0/0 0/0/0 0/1/3 1/0/3 0/1/0 1/0/0 0/0/1 1/0/10 0/0/1 0/2/0 1/0/0 0/0/0 0/0/16 0/0/3 0/1/10 1/0/2 0/1/3 1/0/2 0/1/1 | 0.00, 0.67, 0.50, 0.67, 0.50, 0.67, 0.67, 0.80, 0.50, 0.50 |
| c8-t32-b | 9 rolls | 9 syncs | 0/0/8 0/1/9 1/0/2 0/0/0 0/1/0 0/0/1 1/0/20 0/0/8 0/1/1 1/0/0 0/1/1 1/0/13 0/0/3 0/1/1 1/0/0 0/0/4 0/1/9 1/0/8 0/0/0 0/1/1 0/0/29 1/1/9 1/0/0 0/1/0 0/0/0 1/0/1 0/0/7 | before the first roll, 0.50, 0.67, 0.50, 0.67, 0.67, 0.50, 0.00, 0.33 |
| c8-t32-floor | 16 rolls | 0 syncs | 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 1/0/0 0/0/0 1/0/0 0/0/0 1/0/0 | - |
| c8-t32-logalone | 12 rolls | 11 syncs | 0/1/0 1/0/0 0/1/1 0/0/24 1/0/6 1/0/2 0/1/1 1/0/0 0/1/1 0/0/0 1/0/0 0/1/0 1/0/0 0/1/0 1/0/0 0/0/0 1/1/0 0/1/0 1/0/0 0/1/0 1/0/0 0/0/3 1/0/0 0/0/0 0/1/0 1/0/0 0/1/0 | before the first roll, 0.33, 0.50, 0.33, 0.50, 0.50, 0.00, 0.50, 0.50, 0.67, 0.33 |
| c1-t32-a | 7 rolls | 6 syncs | 0/0/0 0/0/1 1/0/0 0/0/2 0/1/3 1/0/1 0/0/0 0/0/0 0/1/0 1/0/1 0/0/5 0/0/2 0/1/1 1/0/1 0/0/3 0/1/0 0/0/0 1/0/0 0/0/7 0/1/8 1/0/2 0/0/0 0/0/1 1/0/1 0/0/2 0/1/0 0/0/0 | 0.67, 0.75, 0.75, 0.50, 0.67, 0.67 |
| c1-t32-b | 8 rolls | 6 syncs | 1/0/4 0/0/0 0/1/1 1/0/3 0/0/5 0/0/9 0/1/1 1/0/3 0/0/0 0/1/0 0/0/3 1/0/3 0/0/8 0/1/1 0/0/0 1/0/1 0/0/5 1/0/0 0/0/0 0/0/0 0/1/3 1/0/1 0/0/2 0/1/0 0/0/1 1/0/5 0/0/5 | 0.67, 0.75, 0.50, 0.50, 0.75, 0.50 |
| c1-t32-wcpu | 7 rolls | 7 syncs | 0/0/0 0/1/0 0/0/2 1/0/6 0/0/14 0/1/12 0/0/3 1/0/1 0/0/3 0/1/0 1/0/0 0/0/0 0/0/1 0/1/2 1/0/4 0/0/0 0/0/0 0/1/1 1/0/5 0/0/0 0/0/0 0/1/5 1/0/0 0/0/1 0/1/0 1/0/0 0/0/0 | before the first roll, 0.50, 0.67, 0.75, 0.75, 0.75, 0.67 |
| c1-t32-floor | 10 rolls | 0 syncs | 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 1/0/0 0/0/0 1/0/0 0/0/0 0/0/0 0/0/0 | - |
| c1-t32-logalone | 8 rolls | 6 syncs | 0/0/0 0/0/1 1/0/0 0/0/1 0/0/0 1/0/0 0/0/0 0/1/0 1/0/0 0/0/0 0/1/0 1/0/0 0/0/0 0/1/0 0/0/3 1/0/3 0/0/6 0/1/0 1/0/0 0/0/0 0/1/0 0/0/0 1/0/0 0/0/0 0/1/1 1/0/8 0/0/16 | 0.67, 0.67, 0.50, 0.67, 0.50, 0.67 |
| c4-t8-a | 7 rolls | 8 syncs | 0/0/19 0/0/7 0/1/6 1/0/2 0/0/0 0/1/0 0/0/2 1/0/11 0/0/1 0/1/0 0/0/0 1/0/1 0/0/10 0/2/0 1/0/0 0/0/1 0/1/4 0/0/9 1/0/0 0/0/1 0/1/1 0/0/3 1/0/9 0/0/0 0/1/0 0/0/15 1/0/13 | before the first roll, 0.50, 0.50, 0.67, 0.67, 0.50, 0.50, 0.50 |

## H3's arithmetic (s0/ge-s0-h3.py; times in µs)

| cell | device syncs | E[S] us | rest low | rest even | rest high | w3 measured us | w3 / even | share of sync time in syncs >= 8.2 ms | commits waiting 2 syncs | time a sync in flight |
|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 47173 | 551 | 15473 | 36103 | 61890 | 3080 | 0.09 | 61 % | 90 % | 96 % |
| c4-t32-b | 48732 | 535 | 17396 | 40590 | 69583 | 3079 | 0.08 | 61 % | 90 % | 97 % |
| c4-t32-c | 34861 | 750 | 48912 | 114129 | 195649 | 3903 | 0.03 | 67 % | 91 % | 97 % |
| c4-t32-d | 49358 | 524 | 15441 | 36030 | 61766 | 3577 | 0.10 | 63 % | 88 % | 96 % |
| c4-t32-floor | 162553 | 1 | 0 | 1 | 3 | 19 | 16.81 | 0 % | 6 % | 0 % |
| c4-t32-logalone | 58811 | 444 | 22395 | 52256 | 89582 | 2654 | 0.05 | 57 % | 88 % | 97 % |
| c8-t32-a | 39508 | 658 | 21688 | 50605 | 86751 | 3987 | 0.08 | 68 % | 90 % | 96 % |
| c8-t32-b | 31978 | 820 | 31122 | 72618 | 124488 | 4750 | 0.07 | 72 % | 92 % | 97 % |
| c8-t32-floor | 130717 | 1 | 0 | 1 | 3 | 7 | 5.93 | 0 % | 2 % | 0 % |
| c8-t32-logalone | 61816 | 412 | 17440 | 40694 | 69761 | 2812 | 0.07 | 59 % | 88 % | 94 % |
| c1-t32-a | 5463 | 4921 | 25747 | 60075 | 102986 | 3510 | 0.06 | 38 % | 94 % | 100 % |
| c1-t32-b | 5058 | 5303 | 30452 | 71055 | 121808 | 4376 | 0.06 | 47 % | 94 % | 99 % |
| c1-t32-wcpu | 28806 | 644 | 38078 | 88848 | 152311 | 4147 | 0.05 | 70 % | 54 % | 69 % |
| c1-t32-floor | 69553 | 0 | 0 | 2 | 6 | 0 | 0.04 | 0 % | 0 % | 0 % |
| c1-t32-logalone | 6349 | 4211 | 28595 | 66723 | 114382 | 3228 | 0.05 | 34 % | 93 % | 99 % |
| c4-t8-a | 46015 | 566 | 21432 | 50007 | 85727 | 1573 | 0.03 | 64 % | 88 % | 96 % |

## Waits (last run) (gcwaits.py; the window in s, the exact figures in µs an operation)

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a | 28 | 8504 (0) | Commit 67 %, CPU 25 %, Application 7 %, System I/O 1 % | commit.wal_flush 67 %, cpu.on_cpu 25 %, app.lock_wait 7 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 18 %, 2: 17 %, 3: 17 % | 4491, 696, 480 |
| c4-t32-b | 28 | 8467 (0) | Commit 65 %, CPU 27 %, Application 8 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 17 %, 2: 15 %, 3: 16 % | 4207, 706, 488 |
| c4-t32-c | 28 | 8602 (0) | Commit 72 %, CPU 21 %, Application 6 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 21 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 18 %, 2: 18 %, 3: 17 % | 6339, 712, 489 |
| c4-t32-d | 28 | 8463 (39) | Commit 63 %, CPU 29 %, Application 8 %, System I/O 1 % | commit.wal_flush 63 %, cpu.on_cpu 29 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 17 %, 3: 15 % | 4680, 780, 547 |
| c4-t32-floor | 28 | 7936 (0) | CPU 71 %, Application 25 %, Commit 4 %, System I/O 1 % | cpu.on_cpu 71 %, app.lock_wait 25 %, commit.wal_flush 4 %, sysio.checkpoint 1 % | 0: 1 %, 1: 1 %, 2: 1 %, 3: 1 % | 80, 968, 757 |
| c4-t32-logalone | 28 | 8444 (0) | Commit 63 %, CPU 29 %, Application 8 %, System I/O 0 % | commit.wal_flush 63 %, cpu.on_cpu 29 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 16 %, 3: 15 % | 3793, 749, 537 |
| c8-t32-a | 28 | 8260 (55) | Commit 75 %, CPU 18 %, Application 6 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 18 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 9 %, 1: 10 %, 2: 9 %, 3: 10 %, 4: 9 %, 5: 10 %, 6: 9 %, 7: 10 % | 5733, 390, 514 |
| c8-t32-b | 28 | 8341 (0) | Commit 78 %, CPU 15 %, Application 6 %, System I/O 1 % | commit.wal_flush 78 %, cpu.on_cpu 15 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 8 %, 1: 10 %, 2: 10 %, 3: 11 %, 4: 11 %, 5: 9 %, 6: 10 %, 7: 9 % | 7149, 375, 477 |
| c8-t32-floor | 28 | 6949 (0) | CPU 67 %, Application 29 %, Commit 3 %, System I/O 1 % | cpu.on_cpu 67 %, app.lock_wait 29 %, commit.wal_flush 3 %, sysio.checkpoint 1 % | 0: 0 %, 1: 0 %, 2: 0 %, 3: 0 %, 4: 0 %, 5: 0 %, 6: 0 %, 7: 1 % | 55, 782, 1106 |
| c8-t32-logalone | 28 | 8031 (0) | Commit 68 %, CPU 23 %, Application 8 %, System I/O 0 % | commit.wal_flush 68 %, cpu.on_cpu 23 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 8 %, 1: 9 %, 2: 8 %, 3: 9 %, 4: 9 %, 5: 8 %, 6: 8 %, 7: 9 % | 3925, 453, 585 |
| c1-t32-a | 28 | 8870 (0) | Commit 73 %, CPU 22 %, Application 4 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 22 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 73 % | 8246, 1106, 335 |
| c1-t32-b | 28 | 8945 (0) | Commit 77 %, CPU 18 %, Application 3 %, System I/O 2 % | commit.wal_flush 77 %, cpu.on_cpu 18 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 77 % | 9104, 1127, 348 |
| c1-t32-wcpu | 28 | 8854 (0) | CPU 49 %, Commit 36 %, Application 14 %, System I/O 1 % | cpu.on_cpu 49 %, commit.wal_flush 36 %, app.lock_wait 14 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 36 % | 5543, 2505, 1352 |
| c1-t32-floor | 28 | 8817 (0) | CPU 76 %, Application 21 %, Commit 3 %, System I/O 0 % | cpu.on_cpu 76 %, app.lock_wait 21 %, commit.wal_flush 3 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | 0: 3 % | 125, 3039, 1554 |
| c1-t32-logalone | 28 | 8847 (0) | Commit 70 %, CPU 25 %, Application 4 %, System I/O 1 % | commit.wal_flush 70 %, cpu.on_cpu 25 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 70 % | 7361, 1170, 368 |
| c4-t8-a | 28 | 1980 (0) | Commit 84 %, CPU 14 %, System I/O 2 % | commit.wal_flush 84 %, cpu.on_cpu 14 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 21 %, 1: 20 %, 2: 21 %, 3: 21 % | 2305, 16, 0 |

## syncbench: the first pass (H4, H5)

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 8,770 syncs/s | 53 µs | 114 µs | 253 µs | - | - | 156 µs | 2,607 µs | 13,283 µs |
| 4096 B, 200 µs | two | 9,188 syncs/s | 88 µs | 218 µs | 447 µs | 96 % | 43 µs | 536 µs | 3,959 µs | 15,625 µs |
| 4096 B, 200 µs | twofd | 8,037 syncs/s | 89 µs | 249 µs | 10,486 µs | 95 % | 43 µs | 1,817 µs | 3,883 µs | 13,543 µs |
| 4096 B, 200 µs | one | 3,127 syncs/s | 53 µs | 320 µs | 10,857 µs | - | - | 4,223 µs | 4,753 µs | 12,554 µs |
| 16384 B, 200 µs | one | 4,037 syncs/s | 53 µs | 248 µs | 2,265 µs | - | - | 2,027 µs | 10,668 µs | 168,935 µs |
| 16384 B, 200 µs | two | 14 syncs/s | 39,280 µs | 139,601 µs | 1,014,619 µs | 93 % | 23,394 µs | 810,676 µs | 770,289 µs | 1,747,971 µs |
| 16384 B, 200 µs | twofd | 6,891 syncs/s | 93 µs | 291 µs | 10,648 µs | 97 % | 43 µs | 2,590 µs | 3,891 µs | 13,046 µs |
| 16384 B, 200 µs | one | 4,505 syncs/s | 53 µs | 222 µs | 2,749 µs | - | - | 1,620 µs | 4,961 µs | 50,894 µs |
| 4096 B, 0 µs | one | 1 syncs/s | 1,882,505 µs | 1,456,626 µs | 2,144,614 µs | - | - | 3,423,600 µs | 3,393,614 µs | 4,784,907 µs |
| 4096 B, 0 µs | two | 1 syncs/s | 2,281,235 µs | 2,634,186 µs | 2,604,179 µs | 67 % | 2,057,636 µs | 2,560,397 µs | 2,838,325 µs | 4,655,706 µs |
| 4096 B, 0 µs | twofd | 2 syncs/s | 1,006,410 µs | 1,384,659 µs | 2,601,404 µs | 62 % | 186,981 µs | 2,657,444 µs | 2,761,154 µs | 4,659,282 µs |
| 4096 B, 0 µs | one | 1 syncs/s | 851,576 µs | 1,255,434 µs | 2,255,106 µs | - | - | 3,118,512 µs | 3,223,229 µs | 4,505,768 µs |

| bytes | rounds | write + fdatasync p50 | mean | p99 | RWF_DSYNC write p50 | mean | p99 |
|---|---|---|---|---|---|---|---|
| 4,096 B | 1,500 rounds | 115 µs | 470 µs | 13,162 µs | 115 µs | 438 µs | 13,015 µs |
| 16,384 B | 1,500 rounds | 112 µs | 382 µs | 13,215 µs | 112 µs | 390 µs | 13,279 µs |
| 65,536 B | 1,500 rounds | 142 µs | 676 µs | 13,447 µs | 142 µs | 675 µs | 13,475 µs |
| 4,096 B | 1,500 rounds | 115 µs | 340 µs | 2,576 µs | 116 µs | 277 µs | 1,275 µs |
| 16,384 B | 1,500 rounds | 111 µs | 339 µs | 10,688 µs | 111 µs | 331 µs | 10,650 µs |
| 65,536 B | 1,500 rounds | 129 µs | 576 µs | 11,058 µs | 129 µs | 574 µs | 10,962 µs |
| 4,096 B | 1,500 rounds | 109 µs | 1,278 µs | 13,295 µs | 109 µs | 381 µs | 13,269 µs |
| 16,384 B | 1,500 rounds | 111 µs | 392 µs | 13,347 µs | 111 µs | 381 µs | 13,322 µs |
| 65,536 B | 1,500 rounds | 144 µs | 757 µs | 16,325 µs | 150 µs | 762 µs | 16,375 µs |

## syncbench: the pass of x/ (the lone syncer for 20 s, then the four phases)

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 5,870 syncs/s | 53 µs | 170 µs | 1,052 µs | - | - | 1,027 µs | 4,266 µs | 23,105 µs |
| 4096 B, 200 µs | one | 5,901 syncs/s | 53 µs | 170 µs | 398 µs | - | - | 1,847 µs | 4,163 µs | 14,927 µs |
| 4096 B, 200 µs | two | 7,914 syncs/s | 93 µs | 253 µs | 3,092 µs | 96 % | 43 µs | 917 µs | 3,616 µs | 16,712 µs |
| 4096 B, 200 µs | twofd | 7,914 syncs/s | 92 µs | 253 µs | 3,148 µs | 96 % | 43 µs | 1,361 µs | 3,910 µs | 14,893 µs |
| 4096 B, 200 µs | one | 5,763 syncs/s | 53 µs | 174 µs | 1,899 µs | - | - | 1,018 µs | 3,692 µs | 15,802 µs |

| write, gap | phase | syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 117,393 syncs | 115522 syncs, 8.8 s (44 % of the syncs' time) | 1194 syncs, 1.7 s (8 % of the syncs' time) | 640 syncs, 8.7 s (44 % of the syncs' time) | 37 syncs, 0.8 s (4 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one | 47,209 syncs | 46868 syncs, 3.6 s (44 % of the syncs' time) | 18 syncs, 0.0 s (0 % of the syncs' time) | 321 syncs, 4.4 s (55 % of the syncs' time) | 2 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | two | 63,313 syncs | 61037 syncs, 6.7 s (42 % of the syncs' time) | 1838 syncs, 2.9 s (18 % of the syncs' time) | 370 syncs, 5.1 s (32 % of the syncs' time) | 68 syncs, 1.3 s (8 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | twofd | 63,316 syncs | 62049 syncs, 6.9 s (43 % of the syncs' time) | 679 syncs, 1.0 s (6 % of the syncs' time) | 580 syncs, 8.0 s (50 % of the syncs' time) | 8 syncs, 0.1 s (1 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one | 46,101 syncs | 45195 syncs, 3.5 s (44 % of the syncs' time) | 655 syncs, 1.0 s (12 % of the syncs' time) | 220 syncs, 3.0 s (37 % of the syncs' time) | 31 syncs, 0.5 s (7 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |

## syncbench: the pass of dev/ (the four phases, the device's counters beside them)

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 10,796 syncs/s | 53 µs | 93 µs | 243 µs | - | - | 146 µs | 1,246 µs | 10,616 µs |
| 4096 B, 200 µs | two | 10,176 syncs/s | 88 µs | 197 µs | 399 µs | 97 % | 43 µs | 186 µs | 2,880 µs | 12,508 µs |
| 4096 B, 200 µs | twofd | 8,328 syncs/s | 94 µs | 240 µs | 2,143 µs | 97 % | 43 µs | 789 µs | 91,635 µs | 767,346 µs |
| 4096 B, 200 µs | one | 10,338 syncs/s | 53 µs | 97 µs | 245 µs | - | - | 149 µs | 1,406 µs | 10,667 µs |

| write, gap | phase | syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 86,368 syncs | 86158 syncs, 6.4 s (80 % of the syncs' time) | 73 syncs, 0.1 s (2 % of the syncs' time) | 137 syncs, 1.5 s (18 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | two | 81,409 syncs | 80730 syncs, 8.8 s (55 % of the syncs' time) | 49 syncs, 0.0 s (0 % of the syncs' time) | 628 syncs, 7.1 s (45 % of the syncs' time) | 2 syncs, 0.1 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | twofd | 66,624 syncs | 64339 syncs, 7.0 s (44 % of the syncs' time) | 2088 syncs, 3.0 s (19 % of the syncs' time) | 117 syncs, 1.7 s (11 % of the syncs' time) | 75 syncs, 1.9 s (12 % of the syncs' time) | 5 syncs, 2.3 s (15 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one | 82,703 syncs | 82472 syncs, 6.1 s (77 % of the syncs' time) | 76 syncs, 0.2 s (2 % of the syncs' time) | 155 syncs, 1.7 s (21 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |

## syncbench: a segment body built beside the lone syncer (body/)

| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |
|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 13,128 syncs/s | 53 µs | 76 µs | 221 µs | - | - | 140 µs | 529 µs | 4,703 µs |
| 4096 B, 200 µs | one+body | 6,403 syncs/s | 53 µs | 164 µs | 340 µs | - | - | 784 µs | 29,662 µs | 358,573 µs |
| 4096 B, 200 µs | one | 9,641 syncs/s | 53 µs | 104 µs | 227 µs | - | - | 151 µs | 258,355 µs | 2,143,292 µs |
| 4096 B, 200 µs | one+body | 5,992 syncs/s | 53 µs | 169 µs | 433 µs | - | - | 1,652 µs | 43,557 µs | 567,019 µs |
| 4096 B, 200 µs | one+body-datasync | 7,174 syncs/s | 53 µs | 139 µs | 945 µs | - | - | 256 µs | 29,388 µs | 536,537 µs |
| 4096 B, 200 µs | one+body-range | 6,772 syncs/s | 53 µs | 148 µs | 970 µs | - | - | 422 µs | 33,645 µs | 464,615 µs |
| 4096 B, 200 µs | one | 9,477 syncs/s | 53 µs | 105 µs | 256 µs | - | - | 153 µs | 1,863 µs | 11,246 µs |

| write, gap | phase | syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4096 B, 200 µs | one | 157,540 syncs | 157373 syncs, 11.5 s (96 % of the syncs' time) | 166 syncs, 0.4 s (3 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 1 syncs, 0.1 s (1 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one+body | 76,834 syncs | 76400 syncs, 5.7 s (46 % of the syncs' time) | 41 syncs, 0.1 s (1 % of the syncs' time) | 376 syncs, 4.2 s (34 % of the syncs' time) | 12 syncs, 0.3 s (2 % of the syncs' time) | 5 syncs, 2.3 s (18 % of the syncs' time) | 5 bodies | 4,597 µs | 488,044 µs | 5 syncs | 5 syncs |
| 4096 B, 200 µs | one | 115,690 syncs | 115555 syncs, 8.5 s (71 % of the syncs' time) | 87 syncs, 0.2 s (2 % of the syncs' time) | 42 syncs, 0.4 s (4 % of the syncs' time) | 3 syncs, 0.2 s (2 % of the syncs' time) | 3 syncs, 2.6 s (22 % of the syncs' time) | - | - | - | - | - |
| 4096 B, 200 µs | one+body | 71,906 syncs | 71297 syncs, 5.4 s (44 % of the syncs' time) | 241 syncs, 0.5 s (4 % of the syncs' time) | 329 syncs, 3.6 s (30 % of the syncs' time) | 35 syncs, 1.0 s (8 % of the syncs' time) | 4 syncs, 1.7 s (14 % of the syncs' time) | 5 bodies | 4,691 µs | 406,037 µs | 5 syncs | 5 syncs |
| 4096 B, 200 µs | one+body-datasync | 86,084 syncs | 85087 syncs, 6.5 s (54 % of the syncs' time) | 688 syncs, 1.0 s (8 % of the syncs' time) | 302 syncs, 3.4 s (28 % of the syncs' time) | 6 syncs, 0.7 s (6 % of the syncs' time) | 1 syncs, 0.4 s (3 % of the syncs' time) | 4 bodies | 600,526 µs | 188 µs | 3 syncs | 3 syncs |
| 4096 B, 200 µs | one+body-range | 81,264 syncs | 80043 syncs, 6.1 s (50 % of the syncs' time) | 957 syncs, 1.7 s (14 % of the syncs' time) | 253 syncs, 2.9 s (24 % of the syncs' time) | 9 syncs, 0.9 s (7 % of the syncs' time) | 2 syncs, 0.6 s (5 % of the syncs' time) | 5 bodies | 282,588 µs | 5,602 µs | 5 syncs | 0 syncs |
| 4096 B, 200 µs | one | 113,723 syncs | 113349 syncs, 8.5 s (70 % of the syncs' time) | 69 syncs, 0.2 s (1 % of the syncs' time) | 305 syncs, 3.4 s (28 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | 0 syncs, 0.0 s (0 % of the syncs' time) | - | - | - | - | - |

## The device's own counters (devsumm.py)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| idle | 11 s | 9 writes/s | 0.06 MiB/s | 1,748 µs | 4 flushes/s | 143 µs | 0.1 % of the time | 1.6 % of the time |
| syncbench `one`, pass `h4` | 7 s | 13,578 writes/s | 16.03 MiB/s | 83 µs | 10,423 flushes/s | 90 µs | 93.7 % of the time | 98.8 % of the time |
| syncbench `two`, pass `h4` | 7 s | 12,433 writes/s | 15.63 MiB/s | 158 µs | 10,183 flushes/s | 186 µs | 189.5 % of the time | 100.0 % of the time |
| syncbench `twofd`, pass `h4` | 7 s | 10,196 writes/s | 15.63 MiB/s | 293 µs | 8,223 flushes/s | 202 µs | 166.4 % of the time | 99.9 % of the time |
| syncbench `one` (again), pass `h4` | 7 s | 12,952 writes/s | 15.65 MiB/s | 76 µs | 9,973 flushes/s | 94 µs | 93.8 % of the time | 98.8 % of the time |
| c4-t32-d, its window | 27 s | 5,014 writes/s | 87.38 MiB/s | 5,817 µs | 1,841 flushes/s | 358 µs | 66.0 % of the time | 90.1 % of the time |
| c4-t32-logalone, its window | 27 s | 4,409 writes/s | 69.32 MiB/s | 2,882 µs | 2,158 flushes/s | 319 µs | 68.8 % of the time | 88.4 % of the time |
| c8-t32-logalone, its window | 27 s | 4,683 writes/s | 69.14 MiB/s | 2,667 µs | 2,302 flushes/s | 306 µs | 70.5 % of the time | 90.8 % of the time |
| c1-t32-logalone, its window | 27 s | 528 writes/s | 39.64 MiB/s | 17,296 µs | 239 flushes/s | 773 µs | 18.5 % of the time | 47.8 % of the time |
| syncbench `one`, pass `body` | 11 s | 16,945 writes/s | 16.20 MiB/s | 58 µs | 13,094 flushes/s | 71 µs | 92.6 % of the time | 98.7 % of the time |
| syncbench `one+body`, pass `body` | 11 s | 8,242 writes/s | 40.70 MiB/s | 1,233 µs | 6,261 flushes/s | 131 µs | 81.8 % of the time | 99.0 % of the time |
| syncbench `one`, pass `paced` | 11 s | 12,091 writes/s | 16.26 MiB/s | 426 µs | 9,314 flushes/s | 100 µs | 93.1 % of the time | 99.0 % of the time |
| syncbench `one+body`, pass `paced` | 11 s | 7,775 writes/s | 40.06 MiB/s | 1,439 µs | 5,883 flushes/s | 137 µs | 80.6 % of the time | 99.1 % of the time |
| syncbench `one+body-datasync`, pass `paced` | 11 s | 9,464 writes/s | 39.84 MiB/s | 540 µs | 7,169 flushes/s | 135 µs | 97.0 % of the time | 99.2 % of the time |
| syncbench `one+body-range`, pass `paced` | 11 s | 8,747 writes/s | 45.01 MiB/s | 176 µs | 6,571 flushes/s | 137 µs | 90.0 % of the time | 99.1 % of the time |
| syncbench `one` (again), pass `paced` | 11 s | 12,019 writes/s | 15.63 MiB/s | 82 µs | 9,250 flushes/s | 102 µs | 94.3 % of the time | 98.8 % of the time |

## gcsumm.py (GC's tables over the same cells; units in the headings)

| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 4438 | 0.11 | 1.69 | 3.59 | 16.34 | 35.42 | 557.29 | 340 | 0 | 5/5 | 4.8 % | 28 | rc 0 58s |
| c4-t32-b | 4608 | 0.11 | 1.64 | 3.63 | 15.83 | 35.47 | 406.74 | 339 | 0 | 5/5 | 4.8 % | 28 | rc 0 56s |
| c4-t32-c | 3506 | 0.12 | 1.84 | 4.00 | 19.70 | 66.47 | 1209.65 | 359 | 0 | 5/5 | 3.9 % | 28 | rc 0 59s |
| c4-t32-d | 4159 | 0.11 | 1.75 | 3.96 | 17.46 | 45.48 | 509.93 | 365 | 0 | 5/5 | 4.5 % | 28 | rc 0 56s |
| c4-t32-floor | 8776 | 0.07 | 1.35 | 2.81 | 9.15 | 12.77 | 37.29 | 357 | 0 | 5/5 | 9.1 % | 28 | rc 0 49s |
| c4-t32-logalone | 4785 | 0.10 | 1.59 | 3.50 | 15.69 | 20.70 | 650.04 | 347 | 0 | 5/5 | 5.1 % | 28 | rc 0 51s |
| c8-t32-a | 3748 | 0.08 | 1.67 | 3.98 | 18.61 | 41.92 | 1052.38 | 614 | 0 | 5/5 | 4.1 % | 28 | rc 0 56s |
| c8-t32-b | 3263 | 0.09 | 1.71 | 4.07 | 20.83 | 63.41 | 1036.53 | 587 | 0 | 5/5 | 3.6 % | 28 | rc 0 55s |
| c8-t32-floor | 6261 | 0.07 | 1.83 | 3.79 | 14.04 | 20.57 | 53.06 | 797 | 0 | 5/5 | 6.5 % | 28 | rc 0 50s |
| c8-t32-logalone | 4577 | 0.09 | 1.66 | 3.61 | 17.05 | 21.50 | 549.66 | 647 | 0 | 5/5 | 5.0 % | 28 | rc 0 55s |
| c1-t32-a | 2838 | 0.49 | 6.66 | 7.71 | 19.43 | 31.98 | 654.82 | 210 | 0 | 5/5 | 3.0 % | 28 | rc 0 58s |
| c1-t32-b | 2628 | 0.43 | 6.65 | 7.79 | 21.03 | 40.93 | 636.29 | 211 | 0 | 5/5 | 2.6 % | 28 | rc 0 61s |
| c1-t32-wcpu | 2593 | 0.22 | 3.30 | 9.02 | 25.48 | 39.72 | 723.88 | 217 | 0 | 5/5 | 2.8 % | 28 | rc 0 58s |
| c1-t32-floor | 3947 | 0.16 | 2.79 | 7.36 | 17.63 | 25.17 | 48.87 | 214 | 0 | 5/5 | 4.1 % | 28 | rc 0 49s |
| c1-t32-logalone | 3028 | 0.48 | 6.54 | 7.56 | 19.40 | 25.05 | 574.92 | 211 | 0 | 5/5 | 3.1 % | 28 | rc 0 54s |
| c4-t8-a | 2620 | 0.07 | 0.42 | 1.11 | 14.42 | 17.92 | 698.05 | 334 | 0 | 5/5 | 2.7 % | 28 | rc 0 58s |

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 4168 | 4768 | 9 (0.2 %) | 1 (0.0 %) | 3080 (64.6 %) | 1623 (34.0 %) | 56 (1.2 %) | 0 %, 0, 0.0 % | 32 % | 0 %, 0 % | 1.76 |
| c4-t32-b | 4215 | 4695 | 9 (0.2 %) | 1 (0.0 %) | 3079 (65.6 %) | 1553 (33.1 %) | 53 (1.1 %) | 0 %, 0, 0.0 % | 32 % | 0 %, 0 % | 1.73 |
| c4-t32-c | 3401 | 6447 | 9 (0.1 %) | 1 (0.0 %) | 3903 (60.5 %) | 2477 (38.4 %) | 57 (0.9 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.95 |
| c4-t32-d | 3911 | 5005 | 10 (0.2 %) | 2 (0.0 %) | 3577 (71.5 %) | 1358 (27.1 %) | 58 (1.2 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.72 |
| c4-t32-floor | 8028 | 86 | 23 (27.1 %) | 2 (2.1 %) | 19 (22.4 %) | 1 (0.7 %) | 41 (47.8 %) | 0 %, 0, 0.0 % | 16 % | 0 %, 0 % | 1.07 |
| c4-t32-logalone | 4566 | 4021 | 9 (0.2 %) | 1 (0.0 %) | 2654 (66.0 %) | 1304 (32.4 %) | 52 (1.3 %) | 0 %, 0, 0.0 % | 32 % | 0 %, 0 % | 1.64 |
| c8-t32-a | 3431 | 6366 | 4 (0.1 %) | 1 (0.0 %) | 3987 (62.6 %) | 2328 (36.6 %) | 46 (0.7 %) | 0 %, 0, 0.0 % | 19 % | 0 %, 0 % | 1.58 |
| c8-t32-b | 3077 | 7549 | 3 (0.0 %) | 1 (0.0 %) | 4750 (62.9 %) | 2732 (36.2 %) | 62 (0.8 %) | 0 %, 0, 0.0 % | 19 % | 0 %, 0 % | 1.64 |
| c8-t32-floor | 5688 | 60 | 16 (27.4 %) | 2 (3.3 %) | 7 (10.9 %) | 1 (1.2 %) | 35 (57.3 %) | 0 %, 0, 0.0 % | 12 % | 0 %, 0 % | 1.02 |
| c8-t32-logalone | 4302 | 4159 | 5 (0.1 %) | 1 (0.0 %) | 2812 (67.6 %) | 1297 (31.2 %) | 43 (1.0 %) | 0 %, 0, 0.0 % | 19 % | 0 %, 0 % | 1.43 |
| c1-t32-a | 2822 | 8283 | 22 (0.3 %) | 1 (0.0 %) | 3510 (42.4 %) | 4679 (56.5 %) | 71 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.05 |
| c1-t32-b | 2587 | 9174 | 22 (0.2 %) | 1 (0.0 %) | 4376 (47.7 %) | 4700 (51.2 %) | 76 (0.8 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 13.99 |
| c1-t32-wcpu | 2437 | 5790 | 65 (1.1 %) | 2 (0.0 %) | 4147 (71.6 %) | 1474 (25.5 %) | 101 (1.7 %) | 0 %, 0, 0.0 % | 1 % | 0 %, 0 % | 2.41 |
| c1-t32-floor | 3611 | 136 | 91 (66.9 %) | 2 (1.4 %) | 0 (0.1 %) | 0 (0.2 %) | 43 (31.4 %) | 0 %, 0, 0.0 % | 0 % | 0 %, 0 % | 1.40 |
| c1-t32-logalone | 2973 | 7498 | 24 (0.3 %) | 1 (0.0 %) | 3228 (43.1 %) | 4169 (55.6 %) | 76 (1.0 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 12.83 |
| c4-t8-a | 2468 | 2450 | 0 (0.0 %) | 1 (0.1 %) | 1573 (64.2 %) | 856 (34.9 %) | 19 (0.8 %) | 0 %, 0, 0.0 % | 6 % | 0 %, 0 % | 1.19 |

| cell | commits counted | waited through 1 sync | 2 | 3 | 4 | 5 or more |
|---|---|---|---|---|---|---|
| c4-t32-a | 112527 | 7 % | 90 % | 3 % | 0 % | 0 % |
| c4-t32-b | 113801 | 7 % | 90 % | 3 % | 0 % | 0 % |
| c4-t32-c | 91836 | 7 % | 91 % | 3 % | 0 % | 0 % |
| c4-t32-d | 105586 | 8 % | 88 % | 4 % | 0 % | 0 % |
| c4-t32-floor | 216730 | 94 % | 6 % | 0 % | 0 % | 0 % |
| c4-t32-logalone | 123258 | 8 % | 89 % | 4 % | 0 % | 0 % |
| c8-t32-a | 92639 | 9 % | 90 % | 1 % | 0 % | 0 % |
| c8-t32-b | 83070 | 7 % | 92 % | 1 % | 0 % | 0 % |
| c8-t32-floor | 153478 | 98 % | 2 % | 0 % | 0 % | 0 % |
| c8-t32-logalone | 116162 | 10 % | 88 % | 2 % | 0 % | 0 % |
| c1-t32-a | 76208 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c1-t32-b | 69857 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c1-t32-wcpu | 65785 | 46 % | 54 % | 1 % | 0 % | 0 % |
| c1-t32-floor | 97496 | 100 % | 0 % | 0 % | 0 % | 0 % |
| c1-t32-logalone | 80275 | 6 % | 93 % | 0 % | 0 % | 0 % |
| c4-t8-a | 66625 | 11 % | 88 % | 0 % | 0 % | 0 % |

| cell | device syncs/s | a sync us (mean; longest in the window, at least) | device writes/s | a write us (mean; longest in the window, at least) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum in the window, longest since the server's start) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 1747 | 551; 262144 | 23362 | 1; 1024 | 1443 | 2 | 0.8 | 0.6 | 12 | 45061, 13726 | 4491, 696, 480 |
| c4-t32-b | 1805 | 535; 262144 | 23020 | 1; 1024 | 1433 | 3 | 0.9 | 0.5 | 12 | 54704, 22171 | 4207, 706, 488 |
| c4-t32-c | 1291 | 750; 1048576 | 20308 | 1; 512 | 1320 | 2 | 0.6 | 0.8 | 10 | 31505, 13305 | 6339, 712, 489 |
| c4-t32-d | 1828 | 524; 262144 | 20742 | 1; 32768 | 1214 | 6 | 1.9 | 0.7 | 11 | 101579, 43733 | 4680, 780, 547 |
| c4-t32-floor | 6020 | 1; 16 | 8053 | 1; 16 | 103 | 2 | 0.0 | 0.0 | 21 | 525, 128 | 80, 968, 757 |
| c4-t32-logalone | 2178 | 444; 524288 | 23634 | 1; 16384 | 1336 | 4 | 1.3 | 0.4 | 13 | 28452, 11248 | 3793, 749, 537 |
| c8-t32-a | 1463 | 658; 524288 | 29222 | 1; 262144 | 3836 | 22 | 24.5 | 3.0 | 10 | 61852, 39269 | 5733, 390, 514 |
| c8-t32-b | 1184 | 820; 524288 | 27225 | 1; 64 | 3663 | 1 | 0.9 | 7.6 | 9 | 102205, 62804 | 7149, 375, 477 |
| c8-t32-floor | 4841 | 1; 8 | 5650 | 2; 16 | 119 | 2 | 0.0 | 0.0 | 16 | 361, 40 | 55, 782, 1106 |
| c8-t32-logalone | 2289 | 412; 262144 | 31850 | 1; 64 | 3520 | 1 | 0.6 | 1.3 | 12 | 33380, 22073 | 3925, 453, 585 |
| c1-t32-a | 202 | 4921; 524288 | 11203 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 7 | 36419, 14380 | 8246, 1106, 335 |
| c1-t32-b | 187 | 5303; 524288 | 10208 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 8 | 17634, 10092 | 9104, 1127, 348 |
| c1-t32-wcpu | 1067 | 644; 524288 | 3636 | 1; 128 | 0 | 0 | 0.0 | 0.0 | 7 | 55573, 14203 | 5543, 2505, 1352 |
| c1-t32-floor | 2576 | 0; 32 | 2576 | 2; 256 | 0 | 0 | 0.0 | 0.0 | 10 | 187, 35 | 125, 3039, 1554 |
| c1-t32-logalone | 235 | 4211; 524288 | 11399 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 8 | 63246, 17004 | 7361, 1170, 368 |
| c4-t8-a | 1704 | 566; 524288 | 19223 | 1; 512 | 1129 | 2 | 0.9 | 0.6 | 7 | 24046, 19255 | 2305, 16, 0 |

Each span's commits and time by regime (a bucket's time estimated at 1.44 times its lower bound, scaled to the span's total):

| cell | span | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a | w2_flush | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a | w3_sync_wait | 64 % of n, 2 % of time | 17 % of n, 13 % of time | 18 % of n, 64 % of time | 1 % of n, 12 % of time | 0 % of n, 8 % of time |
| c4-t32-a | w4_sync | 89 % of n, 10 % of time | 8 % of n, 10 % of time | 2 % of n, 18 % of time | 1 % of n, 22 % of time | 0 % of n, 41 % of time |
| c4-t32-a | w5_resume | 99 % of n, 87 % of time | 1 % of n, 12 % of time | 0 % of n, 0 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-a | device_sync | 94 % of n, 28 % of time | 4 % of n, 11 % of time | 2 % of n, 38 % of time | 0 % of n, 10 % of time | 0 % of n, 12 % of time |
| c4-t32-b | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b | w2_flush | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b | w3_sync_wait | 65 % of n, 2 % of time | 16 % of n, 12 % of time | 17 % of n, 60 % of time | 1 % of n, 13 % of time | 0 % of n, 13 % of time |
| c4-t32-b | w4_sync | 91 % of n, 10 % of time | 6 % of n, 7 % of time | 2 % of n, 15 % of time | 1 % of n, 31 % of time | 0 % of n, 37 % of time |
| c4-t32-b | w5_resume | 99 % of n, 89 % of time | 1 % of n, 10 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b | device_sync | 95 % of n, 29 % of time | 3 % of n, 9 % of time | 2 % of n, 35 % of time | 0 % of n, 13 % of time | 0 % of n, 14 % of time |
| c4-t32-c | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-c | w2_flush | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-c | w3_sync_wait | 57 % of n, 1 % of time | 22 % of n, 10 % of time | 19 % of n, 55 % of time | 2 % of n, 20 % of time | 0 % of n, 14 % of time |
| c4-t32-c | w4_sync | 87 % of n, 6 % of time | 10 % of n, 6 % of time | 2 % of n, 10 % of time | 1 % of n, 22 % of time | 0 % of n, 55 % of time |
| c4-t32-c | w5_resume | 99 % of n, 90 % of time | 1 % of n, 10 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-c | device_sync | 92 % of n, 20 % of time | 6 % of n, 13 % of time | 2 % of n, 28 % of time | 0 % of n, 17 % of time | 0 % of n, 22 % of time |
| c4-t32-d | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-d | w2_flush | 100 % of n, 65 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 31 % of time | 0 % of n, 0 % of time |
| c4-t32-d | w3_sync_wait | 65 % of n, 1 % of time | 14 % of n, 11 % of time | 20 % of n, 60 % of time | 1 % of n, 13 % of time | 0 % of n, 15 % of time |
| c4-t32-d | w4_sync | 93 % of n, 13 % of time | 4 % of n, 5 % of time | 2 % of n, 16 % of time | 1 % of n, 33 % of time | 0 % of n, 33 % of time |
| c4-t32-d | w5_resume | 99 % of n, 89 % of time | 1 % of n, 10 % of time | 0 % of n, 0 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-d | device_sync | 96 % of n, 29 % of time | 2 % of n, 7 % of time | 2 % of n, 37 % of time | 0 % of n, 14 % of time | 0 % of n, 12 % of time |
| c4-t32-floor | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-floor | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-floor | w3_sync_wait | 100 % of n, 90 % of time | 0 % of n, 10 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-floor | w4_sync | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-floor | w5_resume | 100 % of n, 96 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-floor | device_sync | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-logalone | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-logalone | w2_flush | 100 % of n, 87 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 9 % of time | 0 % of n, 0 % of time |
| c4-t32-logalone | w3_sync_wait | 70 % of n, 2 % of time | 13 % of n, 11 % of time | 17 % of n, 67 % of time | 0 % of n, 11 % of time | 0 % of n, 8 % of time |
| c4-t32-logalone | w4_sync | 96 % of n, 12 % of time | 3 % of n, 4 % of time | 1 % of n, 9 % of time | 0 % of n, 6 % of time | 0 % of n, 70 % of time |
| c4-t32-logalone | w5_resume | 100 % of n, 91 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-logalone | device_sync | 96 % of n, 35 % of time | 2 % of n, 8 % of time | 1 % of n, 33 % of time | 0 % of n, 7 % of time | 0 % of n, 17 % of time |
| c8-t32-a | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-a | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-a | w3_sync_wait | 56 % of n, 1 % of time | 20 % of n, 12 % of time | 23 % of n, 62 % of time | 1 % of n, 15 % of time | 0 % of n, 10 % of time |
| c8-t32-a | w4_sync | 86 % of n, 7 % of time | 9 % of n, 9 % of time | 3 % of n, 16 % of time | 1 % of n, 27 % of time | 0 % of n, 42 % of time |
| c8-t32-a | w5_resume | 99 % of n, 70 % of time | 1 % of n, 22 % of time | 0 % of n, 0 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time |
| c8-t32-a | device_sync | 94 % of n, 21 % of time | 4 % of n, 11 % of time | 2 % of n, 39 % of time | 0 % of n, 14 % of time | 0 % of n, 16 % of time |
| c8-t32-b | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-b | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-b | w3_sync_wait | 52 % of n, 1 % of time | 19 % of n, 8 % of time | 27 % of n, 64 % of time | 2 % of n, 19 % of time | 0 % of n, 8 % of time |
| c8-t32-b | w4_sync | 85 % of n, 6 % of time | 10 % of n, 8 % of time | 3 % of n, 14 % of time | 1 % of n, 21 % of time | 0 % of n, 51 % of time |
| c8-t32-b | w5_resume | 99 % of n, 63 % of time | 1 % of n, 16 % of time | 0 % of n, 1 % of time | 0 % of n, 20 % of time | 0 % of n, 0 % of time |
| c8-t32-b | device_sync | 92 % of n, 17 % of time | 5 % of n, 11 % of time | 2 % of n, 35 % of time | 0 % of n, 18 % of time | 0 % of n, 18 % of time |
| c8-t32-floor | w1_drain | 100 % of n, 97 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-floor | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-floor | w3_sync_wait | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-floor | w4_sync | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-floor | w5_resume | 100 % of n, 83 % of time | 0 % of n, 17 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-floor | device_sync | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-logalone | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-logalone | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-logalone | w3_sync_wait | 65 % of n, 2 % of time | 15 % of n, 13 % of time | 19 % of n, 73 % of time | 0 % of n, 5 % of time | 0 % of n, 8 % of time |
| c8-t32-logalone | w4_sync | 95 % of n, 12 % of time | 4 % of n, 5 % of time | 1 % of n, 9 % of time | 0 % of n, 8 % of time | 0 % of n, 67 % of time |
| c8-t32-logalone | w5_resume | 99 % of n, 72 % of time | 1 % of n, 28 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-logalone | device_sync | 96 % of n, 32 % of time | 3 % of n, 9 % of time | 1 % of n, 37 % of time | 0 % of n, 6 % of time | 0 % of n, 15 % of time |
| c1-t32-a | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a | w3_sync_wait | 23 % of n, 1 % of time | 69 % of n, 40 % of time | 6 % of n, 21 % of time | 1 % of n, 12 % of time | 0 % of n, 25 % of time |
| c1-t32-a | w4_sync | 1 % of n, 0 % of time | 93 % of n, 64 % of time | 6 % of n, 15 % of time | 1 % of n, 8 % of time | 0 % of n, 13 % of time |
| c1-t32-a | w5_resume | 99 % of n, 81 % of time | 0 % of n, 16 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a | device_sync | 2 % of n, 0 % of time | 92 % of n, 62 % of time | 6 % of n, 14 % of time | 1 % of n, 9 % of time | 0 % of n, 15 % of time |
| c1-t32-b | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b | w3_sync_wait | 23 % of n, 1 % of time | 66 % of n, 32 % of time | 10 % of n, 27 % of time | 1 % of n, 13 % of time | 0 % of n, 27 % of time |
| c1-t32-b | w4_sync | 1 % of n, 0 % of time | 90 % of n, 61 % of time | 8 % of n, 21 % of time | 1 % of n, 11 % of time | 0 % of n, 7 % of time |
| c1-t32-b | w5_resume | 99 % of n, 83 % of time | 0 % of n, 12 % of time | 0 % of n, 6 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b | device_sync | 3 % of n, 0 % of time | 88 % of n, 53 % of time | 8 % of n, 18 % of time | 1 % of n, 12 % of time | 0 % of n, 16 % of time |
| c1-t32-wcpu | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-wcpu | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-wcpu | w3_sync_wait | 65 % of n, 0 % of time | 14 % of n, 11 % of time | 20 % of n, 52 % of time | 1 % of n, 9 % of time | 0 % of n, 27 % of time |
| c1-t32-wcpu | w4_sync | 90 % of n, 9 % of time | 7 % of n, 8 % of time | 2 % of n, 19 % of time | 0 % of n, 13 % of time | 0 % of n, 51 % of time |
| c1-t32-wcpu | w5_resume | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-wcpu | device_sync | 93 % of n, 18 % of time | 5 % of n, 12 % of time | 2 % of n, 37 % of time | 0 % of n, 11 % of time | 0 % of n, 22 % of time |
| c1-t32-floor | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-floor | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-floor | w3_sync_wait | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-floor | w4_sync | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-floor | w5_resume | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-floor | device_sync | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-logalone | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-logalone | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-logalone | w3_sync_wait | 24 % of n, 1 % of time | 69 % of n, 42 % of time | 6 % of n, 21 % of time | 0 % of n, 4 % of time | 0 % of n, 31 % of time |
| c1-t32-logalone | w4_sync | 2 % of n, 0 % of time | 93 % of n, 70 % of time | 4 % of n, 13 % of time | 1 % of n, 5 % of time | 0 % of n, 12 % of time |
| c1-t32-logalone | w5_resume | 100 % of n, 78 % of time | 0 % of n, 12 % of time | 0 % of n, 2 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time |
| c1-t32-logalone | device_sync | 6 % of n, 0 % of time | 89 % of n, 65 % of time | 4 % of n, 12 % of time | 1 % of n, 5 % of time | 0 % of n, 17 % of time |
| c4-t8-a | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8-a | w2_flush | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8-a | w3_sync_wait | 81 % of n, 4 % of time | 10 % of n, 10 % of time | 8 % of n, 60 % of time | 1 % of n, 15 % of time | 0 % of n, 11 % of time |
| c4-t8-a | w4_sync | 93 % of n, 17 % of time | 5 % of n, 9 % of time | 2 % of n, 22 % of time | 0 % of n, 18 % of time | 0 % of n, 34 % of time |
| c4-t8-a | w5_resume | 100 % of n, 94 % of time | 0 % of n, 5 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8-a | device_sync | 94 % of n, 25 % of time | 4 % of n, 11 % of time | 2 % of n, 34 % of time | 0 % of n, 15 % of time | 0 % of n, 15 % of time |

| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 0 | 27273 | 4523 | 8 | 1 | 2913 | 1539 | 62 |
| c4-t32-a | 1 | 28527 | 4939 | 9 | 1 | 3262 | 1606 | 61 |
| c4-t32-a | 2 | 28731 | 4858 | 9 | 1 | 3183 | 1612 | 53 |
| c4-t32-a | 3 | 28008 | 4740 | 8 | 1 | 2951 | 1733 | 46 |
| c4-t32-b | 0 | 28532 | 4671 | 8 | 1 | 3034 | 1565 | 62 |
| c4-t32-b | 1 | 28665 | 4874 | 9 | 1 | 3237 | 1574 | 53 |
| c4-t32-b | 2 | 28274 | 4547 | 8 | 1 | 2949 | 1540 | 48 |
| c4-t32-b | 3 | 28346 | 4687 | 9 | 1 | 3094 | 1533 | 51 |
| c4-t32-c | 0 | 22866 | 6561 | 8 | 1 | 4015 | 2470 | 67 |
| c4-t32-c | 1 | 23112 | 6587 | 9 | 1 | 4009 | 2505 | 62 |
| c4-t32-c | 2 | 23008 | 6339 | 9 | 1 | 3752 | 2524 | 52 |
| c4-t32-c | 3 | 22859 | 6302 | 8 | 1 | 3838 | 2407 | 48 |
| c4-t32-d | 0 | 25747 | 4885 | 9 | 1 | 3481 | 1332 | 61 |
| c4-t32-d | 1 | 25833 | 5096 | 10 | 3 | 3648 | 1372 | 64 |
| c4-t32-d | 2 | 27673 | 5245 | 11 | 1 | 3742 | 1432 | 59 |
| c4-t32-d | 3 | 26348 | 4782 | 10 | 3 | 3429 | 1291 | 49 |
| c4-t32-floor | 0 | 54569 | 86 | 23 | 2 | 20 | 1 | 41 |
| c4-t32-floor | 1 | 55531 | 120 | 37 | 2 | 21 | 1 | 60 |
| c4-t32-floor | 2 | 55698 | 96 | 27 | 2 | 20 | 1 | 46 |
| c4-t32-floor | 3 | 50967 | 39 | 5 | 2 | 16 | 1 | 16 |
| c4-t32-logalone | 0 | 30928 | 4144 | 10 | 1 | 2740 | 1326 | 67 |
| c4-t32-logalone | 1 | 30477 | 3901 | 9 | 1 | 2570 | 1276 | 45 |
| c4-t32-logalone | 2 | 30950 | 4017 | 9 | 2 | 2683 | 1275 | 48 |
| c4-t32-logalone | 3 | 30932 | 4021 | 9 | 1 | 2623 | 1341 | 47 |
| c8-t32-a | 0 | 11138 | 6436 | 3 | 1 | 4208 | 2174 | 50 |
| c8-t32-a | 1 | 11866 | 6415 | 3 | 1 | 3998 | 2369 | 44 |
| c8-t32-a | 2 | 11269 | 6263 | 3 | 1 | 3751 | 2471 | 37 |
| c8-t32-a | 3 | 12121 | 6315 | 4 | 1 | 3921 | 2346 | 43 |
| c8-t32-a | 4 | 10972 | 6156 | 3 | 1 | 3779 | 2331 | 41 |
| c8-t32-a | 5 | 11510 | 6749 | 4 | 1 | 4283 | 2411 | 51 |
| c8-t32-a | 6 | 11608 | 6219 | 4 | 1 | 3909 | 2254 | 51 |
| c8-t32-a | 7 | 12172 | 6365 | 4 | 1 | 4038 | 2269 | 53 |
| c8-t32-b | 0 | 9683 | 6922 | 3 | 1 | 4377 | 2477 | 64 |
| c8-t32-b | 1 | 10236 | 7877 | 4 | 1 | 4708 | 3104 | 60 |
| c8-t32-b | 2 | 10893 | 7541 | 3 | 1 | 4856 | 2619 | 62 |
| c8-t32-b | 3 | 10899 | 7750 | 4 | 1 | 4912 | 2778 | 55 |
| c8-t32-b | 4 | 11013 | 7739 | 3 | 1 | 5002 | 2666 | 67 |
| c8-t32-b | 5 | 10202 | 7365 | 3 | 1 | 4872 | 2427 | 62 |
| c8-t32-b | 6 | 10240 | 7716 | 3 | 1 | 4623 | 3020 | 68 |
| c8-t32-b | 7 | 9918 | 7414 | 3 | 1 | 4590 | 2763 | 58 |
| c8-t32-floor | 0 | 18920 | 59 | 14 | 2 | 7 | 1 | 35 |
| c8-t32-floor | 1 | 19433 | 57 | 14 | 2 | 7 | 1 | 33 |
| c8-t32-floor | 2 | 19735 | 63 | 19 | 2 | 6 | 1 | 35 |
| c8-t32-floor | 3 | 19297 | 60 | 16 | 2 | 6 | 1 | 35 |
| c8-t32-floor | 4 | 18831 | 58 | 16 | 2 | 6 | 1 | 33 |
| c8-t32-floor | 5 | 19196 | 54 | 14 | 2 | 6 | 1 | 31 |
| c8-t32-floor | 6 | 19096 | 66 | 19 | 2 | 7 | 1 | 37 |
| c8-t32-floor | 7 | 19089 | 66 | 20 | 2 | 7 | 1 | 37 |
| c8-t32-logalone | 0 | 15054 | 3997 | 5 | 1 | 2733 | 1212 | 46 |
| c8-t32-logalone | 1 | 14715 | 4212 | 5 | 1 | 2838 | 1323 | 44 |
| c8-t32-logalone | 2 | 14339 | 4040 | 4 | 1 | 2744 | 1249 | 40 |
| c8-t32-logalone | 3 | 14642 | 4307 | 5 | 1 | 2663 | 1596 | 41 |
| c8-t32-logalone | 4 | 14625 | 4263 | 5 | 1 | 2996 | 1217 | 44 |
| c8-t32-logalone | 5 | 14157 | 4144 | 5 | 1 | 2834 | 1264 | 41 |
| c8-t32-logalone | 6 | 14434 | 4016 | 4 | 1 | 2731 | 1237 | 42 |
| c8-t32-logalone | 7 | 14212 | 4298 | 5 | 1 | 2966 | 1279 | 48 |
| c1-t32-a | 0 | 76208 | 8283 | 22 | 1 | 3510 | 4679 | 71 |
| c1-t32-b | 0 | 69857 | 9174 | 22 | 1 | 4376 | 4700 | 76 |
| c1-t32-wcpu | 0 | 65794 | 5790 | 65 | 2 | 4147 | 1474 | 101 |
| c1-t32-floor | 0 | 97496 | 136 | 91 | 2 | 0 | 0 | 43 |
| c1-t32-logalone | 0 | 80275 | 7498 | 24 | 1 | 3228 | 4169 | 76 |
| c4-t8-a | 0 | 16666 | 2481 | 0 | 1 | 1632 | 824 | 23 |
| c4-t8-a | 1 | 16530 | 2359 | 0 | 1 | 1529 | 812 | 16 |
| c4-t8-a | 2 | 16960 | 2420 | 0 | 1 | 1472 | 926 | 20 |
| c4-t8-a | 3 | 16491 | 2539 | 0 | 1 | 1660 | 860 | 18 |

| cell | seconds | slow seconds (under 1,000 syncs) | their commits | their share of each span's time: w1, w2, w3, w4, w5 | syncs/s min, median, max |
|---|---|---|---|---|---|
| c4-t32-a | 27 | 7 | 14 % | 9 %, 11 %, 27 %, 41 %, 20 % | 246, 1829, 2801 |
| c4-t32-b | 27 | 6 | 12 % | 8 %, 10 %, 23 %, 44 %, 16 % | 171, 1904, 2818 |
| c4-t32-c | 27 | 10 | 15 % | 12 %, 14 %, 43 %, 60 %, 20 % | 17, 1392, 2530 |
| c4-t32-d | 27 | 5 | 8 % | 6 %, 5 %, 24 %, 31 %, 12 % | 250, 2073, 2929 |
| c4-t32-floor | 27 | 0 | 0 % | 0 %, 0 %, 0 %, 0 %, 0 % | 5585, 6009, 6408 |
| c4-t32-logalone | 27 | 2 | 3 % | 3 %, 3 %, 7 %, 3 %, 4 % | 773, 2196, 3045 |
| c8-t32-a | 27 | 10 | 18 % | 12 %, 15 %, 43 %, 61 %, 29 % | 4, 1395, 2950 |
| c8-t32-b | 27 | 13 | 30 % | 21 %, 26 %, 48 %, 68 %, 47 % | 41, 1062, 3075 |
| c8-t32-floor | 27 | 0 | 0 % | 0 %, 0 %, 0 %, 0 %, 0 % | 3893, 4772, 5997 |
| c8-t32-logalone | 27 | 0 | 0 % | 0 %, 0 %, 0 %, 0 %, 0 % | 1077, 2409, 2956 |
| c1-t32-a | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 73, 214, 278 |
| c1-t32-b | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 88, 176, 289 |
| c1-t32-wcpu | 27 | 11 | 29 % | 27 %, 30 %, 48 %, 51 %, 32 % | 145, 1114, 1838 |
| c1-t32-floor | 27 | 0 | 0 % | 0 %, 0 %, 0 %, 0 %, 0 % | 2412, 2585, 2689 |
| c1-t32-logalone | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 107, 244, 383 |
| c4-t8-a | 27 | 2 | 4 % | 3 %, 4 %, 8 %, 10 %, 4 % | 697, 1648, 2882 |

| cell | seconds of | seconds | commits/s | device syncs/s | a sync us | syncers' time over wall time | commits a releasing sync | wait us a commit | w1 | w2 | w3 | w4 | w5 | w3 over w4 | w3 + w4 over a sync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a | 1,000 syncs and over | 20 | 4835 | 2182 | 442 | 96 % | 1.66 | 3779 | 9 | 1 | 2604 | 1113 | 52 | 2.34 | 8.4 |
| c4-t32-a | under 1,000 syncs | 7 | 2261 | 504 | 1908 | 96 % | 2.68 | 10812 | 6 | 1 | 5988 | 4739 | 78 | 1.26 | 5.6 |
| c4-t32-b | 1,000 syncs and over | 21 | 4778 | 2156 | 444 | 96 % | 1.66 | 3748 | 9 | 1 | 2702 | 985 | 51 | 2.74 | 8.3 |
| c4-t32-b | under 1,000 syncs | 6 | 2243 | 576 | 1723 | 99 % | 2.54 | 11755 | 6 | 1 | 5887 | 5788 | 72 | 1.02 | 6.8 |
| c4-t32-c | 1,000 syncs and over | 17 | 4585 | 1819 | 524 | 95 % | 1.86 | 3857 | 9 | 1 | 2639 | 1154 | 54 | 2.29 | 7.2 |
| c4-t32-c | under 1,000 syncs | 10 | 1390 | 394 | 2528 | 99 % | 2.74 | 20972 | 7 | 1 | 10994 | 9895 | 75 | 1.11 | 8.3 |
| c4-t32-d | 1,000 syncs and over | 22 | 4404 | 2143 | 440 | 94 % | 1.65 | 4048 | 10 | 2 | 2962 | 1017 | 56 | 2.91 | 9.0 |
| c4-t32-d | under 1,000 syncs | 5 | 1741 | 440 | 2322 | 102 % | 2.94 | 15662 | 7 | 1 | 10420 | 5150 | 83 | 2.02 | 6.7 |
| c4-t32-floor | 1,000 syncs and over | 27 | 8028 | 6020 | 1 | 0 % | 1.07 | 86 | 23 | 2 | 19 | 1 | 41 | 32.06 | 33.2 |
| c4-t32-floor | under 1,000 syncs | 0 | - | | | | | | | | | | | | |
| c4-t32-logalone | 1,000 syncs and over | 25 | 4759 | 2290 | 432 | 99 % | 1.63 | 3917 | 10 | 1 | 2546 | 1308 | 52 | 1.95 | 8.9 |
| c4-t32-logalone | under 1,000 syncs | 2 | 2150 | 780 | 881 | 69 % | 2.02 | 6917 | 7 | 1 | 5650 | 1206 | 54 | 4.69 | 7.8 |
| c8-t32-a | 1,000 syncs and over | 17 | 4471 | 2081 | 446 | 93 % | 1.50 | 3918 | 4 | 1 | 2774 | 1099 | 40 | 2.52 | 8.7 |
| c8-t32-a | under 1,000 syncs | 10 | 1664 | 412 | 2476 | 102 % | 2.10 | 17548 | 2 | 1 | 9527 | 7943 | 74 | 1.20 | 7.1 |
| c8-t32-b | 1,000 syncs and over | 14 | 4146 | 1825 | 528 | 96 % | 1.52 | 4841 | 4 | 1 | 3555 | 1234 | 48 | 2.88 | 9.1 |
| c8-t32-b | under 1,000 syncs | 13 | 1926 | 494 | 1979 | 98 % | 2.03 | 13827 | 2 | 1 | 7522 | 6206 | 96 | 1.21 | 6.9 |
| c8-t32-floor | 1,000 syncs and over | 27 | 5688 | 4841 | 1 | 0 % | 1.02 | 60 | 16 | 2 | 7 | 1 | 35 | 9.19 | 10.3 |
| c8-t32-floor | under 1,000 syncs | 0 | - | | | | | | | | | | | | |
| c8-t32-logalone | 1,000 syncs and over | 27 | 4302 | 2289 | 412 | 94 % | 1.43 | 4159 | 5 | 1 | 2812 | 1297 | 43 | 2.17 | 10.0 |
| c8-t32-logalone | under 1,000 syncs | 0 | - | | | | | | | | | | | | |
| c1-t32-a | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-a | under 1,000 syncs | 27 | 2822 | 202 | 4921 | 100 % | 14.05 | 8283 | 22 | 1 | 3510 | 4679 | 71 | 0.75 | 1.7 |
| c1-t32-b | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-b | under 1,000 syncs | 27 | 2587 | 187 | 5303 | 99 % | 13.99 | 9174 | 22 | 1 | 4376 | 4700 | 76 | 0.93 | 1.7 |
| c1-t32-wcpu | 1,000 syncs and over | 16 | 2922 | 1346 | 503 | 68 % | 2.28 | 4236 | 66 | 2 | 3052 | 1018 | 97 | 3.00 | 8.1 |
| c1-t32-wcpu | under 1,000 syncs | 11 | 1730 | 661 | 1062 | 70 % | 2.80 | 9606 | 62 | 2 | 6837 | 2595 | 110 | 2.64 | 8.9 |
| c1-t32-floor | 1,000 syncs and over | 27 | 3611 | 2576 | 0 | 0 % | 1.40 | 136 | 91 | 2 | 0 | 0 | 43 | 0.24 | 1.2 |
| c1-t32-floor | under 1,000 syncs | 0 | - | | | | | | | | | | | | |
| c1-t32-logalone | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-logalone | under 1,000 syncs | 27 | 2973 | 235 | 4211 | 99 % | 12.83 | 7498 | 24 | 1 | 3228 | 4169 | 76 | 0.77 | 1.8 |
| c4-t8-a | 1,000 syncs and over | 25 | 2564 | 1775 | 541 | 96 % | 1.19 | 2324 | 0 | 1 | 1503 | 801 | 19 | 1.88 | 4.3 |
| c4-t8-a | under 1,000 syncs | 2 | 1265 | 816 | 1223 | 100 % | 1.22 | 5621 | 0 | 1 | 3337 | 2262 | 21 | 1.48 | 4.6 |

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32-a | kds_server x11: 148.3 %, 58.0, 36889; kds-wal-writer x1: 1.7 %, 49.1, 3668 | 47148, 12 | 28 | 1 % |
| c4-t32-b | kds_server x11: 149.9 %, 62.7, 36245; kds-wal-writer x1: 1.7 %, 52.7, 3784 | 48724, 2 | 29 | 1 % |
| c4-t32-c | kds_server x11: 127.4 %, 52.2, 38543; kds-wal-writer x1: 1.3 %, 30.7, 2722 | 34843, 8 | 24 | 1 % |
| c4-t32-d | kds_server x11: 149.2 %, 65.5, 43169; kds-wal-writer x1: 1.7 %, 43.8, 3872 | 49339, 3 | 24 | 1 % |
| c4-t32-floor | kds_server x11: 311.0 %, 73.3, 88242; kds-wal-writer x1: 1.7 %, 85.9, 5964 | 162529, 1 | 14 | 74 % |
| c4-t32-logalone | kds_server x11: 165.9 %, 71.9, 45053; kds-wal-writer x1: 2.0 %, 58.8, 4579 | 58784, 14 | 27 | 1 % |
| c8-t32-a | kds_server x15: 222.8 %, 34.7, 192594; kds-wal-writer x1: 1.5 %, 12.2, 3122 | 39497, 1 | 8 | 0 % |
| c8-t32-b | kds_server x15: 190.3 %, 32.7, 163699; kds-wal-writer x1: 1.2 %, 10.3, 2514 | 31969, 0 | 9 | 0 % |
| c8-t32-floor | kds_server x15: 496.9 %, 34.6, 463967; kds-wal-writer x1: 1.5 %, 16.4, 4702 | 130709, 0 | 3 | 52 % |
| c8-t32-logalone | kds_server x15: 294.8 %, 41.2, 309747; kds-wal-writer x1: 2.2 %, 18.2, 4891 | 61788, 6 | 8 | 0 % |
| c1-t32-a | kds_server x8: 59.4 %, 77.9, 1137; kds-wal-writer x1: 0.3 %, 596.3, 402 | 5384, 72 | 2990 | 85 % |
| c1-t32-b | kds_server x8: 54.7 %, 83.1, 1191; kds-wal-writer x1: 0.3 %, 541.1, 372 | 4980, 70 | 2934 | 67 % |
| c1-t32-wcpu | kds_server x8: 56.5 %, 58.2, 999; kds-wal-writer x1: 0.5 %, 0.7, 3031 | 28723, 73 | 1 | 0 % |
| c1-t32-floor | kds_server x8: 84.3 %, 84.3, 111; kds-wal-writer x1: 0.1 %, 4.5, 3 | 58, 69486 | 2088 | 2518583 % |
| c1-t32-logalone | kds_server x8: 62.9 %, 86.0, 981; kds-wal-writer x1: 0.4 %, 661.8, 446 | 5981, 360 | 2988 | 93 % |
| c4-t8-a | kds_server x11: 85.6 %, 39.1, 39002; kds-wal-writer x1: 1.4 %, 16.8, 3596 | 46006, 2 | 10 | 1 % |
