| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 2268 | 0.12 | 1.83 | 4.52 | 35.01 | 136.66 | 1525.74 | 343 | 0 | 5/5 | 2.6 % | 28 | rc 0 65s |
| c8-t32 | 2990 | 0.09 | 1.69 | 3.87 | 20.10 | 63.19 | 672.90 | 575 | 0 | 5/5 | 3.4 % | 28 | rc 0 65s |
| c1-t32 | 2390 | 0.53 | 6.63 | 7.78 | 21.61 | 53.18 | 668.09 | 210 | 0 | 5/5 | 2.5 % | 28 | rc 0 64s |
| c4-t8 | 2452 | 0.08 | 0.42 | 1.07 | 14.34 | 17.84 | 628.67 | 331 | 0 | 5/5 | 2.5 % | 28 | rc 0 65s |

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 2337 | 11120 | 6 (0.1 %) | 2 (0.0 %) | 5917 (53.2 %) | 5126 (46.1 %) | 70 (0.6 %) | 0 %, 0, 0.0 % | 29 % | 0 %, 0 % | 2.12 |
| c8-t32 | 2779 | 8548 | 3 (0.0 %) | 1 (0.0 %) | 5131 (60.0 %) | 3358 (39.3 %) | 55 (0.6 %) | 0 %, 0, 0.0 % | 19 % | 0 %, 0 % | 1.64 |
| c1-t32 | 2446 | 10196 | 22 (0.2 %) | 1 (0.0 %) | 4369 (42.8 %) | 5716 (56.1 %) | 89 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.23 |
| c4-t8 | 2309 | 2682 | 0 (0.0 %) | 2 (0.1 %) | 1608 (59.9 %) | 1053 (39.3 %) | 20 (0.7 %) | 0 %, 0, 0.0 % | 6 % | 0 %, 0 % | 1.20 |

| cell | commits counted | waited through 1 sync | 2 | 3 | 4 | 5 or more |
|---|---|---|---|---|---|---|
| c4-t32 | 63084 | 6 % | 92 % | 2 % | 0 % | 0 % |
| c8-t32 | 75013 | 7 % | 92 % | 1 % | 0 % | 0 % |
| c1-t32 | 66057 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c4-t8 | 62349 | 11 % | 88 % | 0 % | 0 % | 0 % |

| cell | device syncs/s | a sync us (mean; longest in the window, at least) | device writes/s | a write us (mean; longest in the window, at least) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum in the window, longest since the server's start) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 752 | 1324; 1048576 | 15643 | 1; 16384 | 1115 | 4 | 1.9 | 2.1 | 12 | 117837, 42183 | 11505, 638, 454 |
| c8-t32 | 1056 | 905; 524288 | 24409 | 1; 32 | 3413 | 1 | 1.1 | 3.3 | 14 | 99096, 142201 | 8156, 354, 452 |
| c1-t32 | 174 | 5739; 524288 | 9808 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 12 | 30476, 16228 | 10383, 1099, 338 |
| c4-t8 | 1539 | 626; 524288 | 17977 | 1; 1024 | 1151 | 2 | 1.1 | 0.7 | 12 | 37227, 17119 | 2525, 13, 0 |

Each span's commits and time by regime (a bucket's time estimated at 1.44 times its lower bound, scaled to the span's total):

| cell | span | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32 | w2_flush | 100 % of n, 71 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 29 % of time | 0 % of n, 0 % of time |
| c4-t32 | w3_sync_wait | 51 % of n, 1 % of time | 17 % of n, 7 % of time | 29 % of n, 55 % of time | 4 % of n, 25 % of time | 0 % of n, 12 % of time |
| c4-t32 | w4_sync | 79 % of n, 3 % of time | 11 % of n, 5 % of time | 6 % of n, 14 % of time | 3 % of n, 28 % of time | 0 % of n, 50 % of time |
| c4-t32 | w5_resume | 99 % of n, 82 % of time | 1 % of n, 16 % of time | 0 % of n, 2 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32 | device_sync | 90 % of n, 13 % of time | 5 % of n, 7 % of time | 4 % of n, 32 % of time | 1 % of n, 24 % of time | 0 % of n, 24 % of time |
| c8-t32 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32 | w3_sync_wait | 53 % of n, 1 % of time | 14 % of n, 5 % of time | 31 % of n, 73 % of time | 1 % of n, 11 % of time | 0 % of n, 10 % of time |
| c8-t32 | w4_sync | 86 % of n, 4 % of time | 10 % of n, 5 % of time | 4 % of n, 11 % of time | 1 % of n, 16 % of time | 0 % of n, 63 % of time |
| c8-t32 | w5_resume | 99 % of n, 75 % of time | 1 % of n, 22 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32 | device_sync | 93 % of n, 16 % of time | 4 % of n, 8 % of time | 3 % of n, 36 % of time | 0 % of n, 13 % of time | 0 % of n, 26 % of time |
| c1-t32 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32 | w3_sync_wait | 23 % of n, 1 % of time | 66 % of n, 30 % of time | 10 % of n, 25 % of time | 1 % of n, 15 % of time | 0 % of n, 29 % of time |
| c1-t32 | w4_sync | 1 % of n, 0 % of time | 90 % of n, 47 % of time | 8 % of n, 16 % of time | 2 % of n, 10 % of time | 0 % of n, 27 % of time |
| c1-t32 | w5_resume | 99 % of n, 66 % of time | 1 % of n, 19 % of time | 0 % of n, 14 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32 | device_sync | 1 % of n, 0 % of time | 89 % of n, 49 % of time | 8 % of n, 17 % of time | 2 % of n, 11 % of time | 0 % of n, 23 % of time |
| c4-t8 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | w2_flush | 100 % of n, 92 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | w3_sync_wait | 80 % of n, 4 % of time | 12 % of n, 11 % of time | 8 % of n, 59 % of time | 1 % of n, 16 % of time | 0 % of n, 9 % of time |
| c4-t8 | w4_sync | 92 % of n, 13 % of time | 6 % of n, 9 % of time | 2 % of n, 17 % of time | 0 % of n, 21 % of time | 0 % of n, 39 % of time |
| c4-t8 | w5_resume | 100 % of n, 90 % of time | 0 % of n, 7 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | device_sync | 93 % of n, 23 % of time | 5 % of n, 12 % of time | 2 % of n, 31 % of time | 0 % of n, 17 % of time | 0 % of n, 17 % of time |

| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |
|---|---|---|---|---|---|---|---|---|
| c4-t32 | 0 | 14665 | 10211 | 6 | 1 | 5307 | 4837 | 60 |
| c4-t32 | 1 | 18106 | 12605 | 8 | 2 | 6715 | 5786 | 94 |
| c4-t32 | 2 | 15765 | 11125 | 7 | 2 | 6324 | 4726 | 67 |
| c4-t32 | 3 | 14561 | 10184 | 6 | 1 | 5099 | 5027 | 51 |
| c8-t32 | 0 | 9481 | 8980 | 3 | 1 | 5315 | 3597 | 64 |
| c8-t32 | 1 | 9566 | 8367 | 3 | 1 | 5080 | 3234 | 48 |
| c8-t32 | 2 | 9240 | 8679 | 3 | 1 | 5322 | 3300 | 53 |
| c8-t32 | 3 | 9671 | 8387 | 3 | 1 | 5141 | 3195 | 46 |
| c8-t32 | 4 | 9837 | 8311 | 3 | 1 | 4723 | 3527 | 56 |
| c8-t32 | 5 | 8899 | 8440 | 3 | 1 | 5271 | 3110 | 56 |
| c8-t32 | 6 | 9114 | 8774 | 3 | 1 | 5154 | 3559 | 57 |
| c8-t32 | 7 | 9221 | 8466 | 3 | 1 | 5068 | 3332 | 62 |
| c1-t32 | 0 | 66057 | 10196 | 22 | 1 | 4369 | 5716 | 89 |
| c4-t8 | 0 | 14702 | 2688 | 0 | 2 | 1589 | 1075 | 22 |
| c4-t8 | 1 | 15760 | 2576 | 0 | 2 | 1530 | 1026 | 17 |
| c4-t8 | 2 | 15651 | 2645 | 0 | 2 | 1552 | 1070 | 21 |
| c4-t8 | 3 | 16248 | 2817 | 0 | 2 | 1753 | 1043 | 19 |

| cell | seconds | slow seconds (under 1,000 syncs) | their commits | their share of each span's time: w1, w2, w3, w4, w5 | syncs/s min, median, max |
|---|---|---|---|---|---|
| c4-t32 | 27 | 16 | 31 % | 23 %, 17 %, 63 %, 73 %, 44 % | 0, 414, 2445 |
| c8-t32 | 27 | 12 | 27 % | 23 %, 26 %, 38 %, 57 %, 37 % | 58, 1026, 2015 |
| c1-t32 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 74, 170, 289 |
| c4-t8 | 27 | 6 | 10 % | 14 %, 13 %, 24 %, 34 %, 14 % | 557, 1413, 2877 |

| cell | seconds of | seconds | commits/s | device syncs/s | a sync us | syncers' time over wall time | commits a releasing sync | wait us a commit | w1 | w2 | w3 | w4 | w5 | w3 over w4 | w3 + w4 over a sync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 1,000 syncs and over | 11 | 3957 | 1507 | 642 | 97 % | 1.85 | 5271 | 7 | 2 | 3182 | 2023 | 57 | 1.57 | 8.1 |
| c4-t32 | under 1,000 syncs | 16 | 1223 | 232 | 4366 | 102 % | 3.15 | 24137 | 5 | 1 | 12003 | 12030 | 98 | 1.00 | 5.5 |
| c8-t32 | 1,000 syncs and over | 15 | 3662 | 1497 | 675 | 101 % | 1.56 | 6330 | 3 | 1 | 4321 | 1957 | 48 | 2.21 | 9.3 |
| c8-t32 | under 1,000 syncs | 12 | 1674 | 506 | 1757 | 89 % | 1.93 | 14615 | 3 | 1 | 7346 | 7190 | 75 | 1.02 | 8.3 |
| c1-t32 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32 | under 1,000 syncs | 27 | 2446 | 174 | 5739 | 100 % | 14.23 | 10196 | 22 | 1 | 4369 | 5716 | 89 | 0.76 | 1.8 |
| c4-t8 | 1,000 syncs and over | 21 | 2659 | 1764 | 530 | 94 % | 1.20 | 2159 | 0 | 2 | 1366 | 772 | 19 | 1.77 | 4.0 |
| c4-t8 | under 1,000 syncs | 6 | 1087 | 754 | 1408 | 106 % | 1.18 | 7163 | 0 | 2 | 3672 | 3462 | 26 | 1.06 | 5.1 |

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32 | kds_server x11: 82.9 %, 38.8, 19802; kds-wal-writer x1: 0.8 %, 23.0, 1577 | 20280, 8 | 31 | 1 % |
| c8-t32 | kds_server x15: 168.6 %, 33.8, 143016; kds-wal-writer x1: 1.1 %, 9.5, 2232 | 28505, 0 | 9 | 0 % |
| c1-t32 | kds_server x8: 51.1 %, 72.2, 1156; kds-wal-writer x1: 0.3 %, 496.4, 348 | 4659, 27 | 2877 | 66 % |
| c4-t8 | kds_server x11: 79.7 %, 39.6, 36984; kds-wal-writer x1: 1.3 %, 15.7, 3254 | 41554, 2 | 10 | 1 % |
| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32 | 28 | 8734 (0) | Commit 80 %, CPU 15 %, Application 5 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 15 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 26 %, 2: 20 %, 3: 17 % | 11505, 638, 454 |
| c8-t32 | 28 | 8426 (0) | Commit 80 %, CPU 14 %, Application 5 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 14 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 10 %, 1: 10 %, 2: 10 %, 3: 10 %, 4: 11 %, 5: 10 %, 6: 10 %, 7: 10 % | 8156, 354, 452 |
| c1-t32 | 28 | 8929 (30) | Commit 79 %, CPU 17 %, Application 3 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 17 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 79 % | 10383, 1099, 338 |
| c4-t8 | 28 | 2012 (0) | Commit 85 %, CPU 13 %, System I/O 2 % | commit.wal_flush 85 %, cpu.on_cpu 13 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 20 %, 1: 21 %, 2: 21 %, 3: 23 % | 2525, 13, 0 |
