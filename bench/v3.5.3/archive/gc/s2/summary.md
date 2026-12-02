| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 2994 | 0.10 | 1.80 | 3.97 | 20.59 | 53.83 | 735.51 | 347 | 0 | 5/5 | 3.3 % | 28 | rc 0 73s |
| c8-t32-r2 | 2233 | 0.09 | 2.11 | 5.39 | 31.84 | 120.98 | 1505.53 | 587 | 0 | 5/5 | 2.5 % | 28 | rc 0 72s |
| c1-t32 | 2425 | 0.37 | 6.65 | 7.84 | 21.14 | 47.83 | 706.77 | 210 | 0 | 5/5 | 2.6 % | 28 | rc 0 82s |
| c4-t8 | 1751 | 0.08 | 0.43 | 1.12 | 15.15 | 28.19 | 1413.90 | 342 | 0 | 5/5 | 1.9 % | 28 | rc 0 73s |
| c4-t32-perf | 1981 | 0.11 | 2.22 | 5.52 | 42.65 | 156.72 | 1467.09 | 378 | 0 | 5/5 | 2.2 % | 28 | rc 0 68s |
| c4-t32 | 217 | 1.98 | 25.01 | 56.99 | 323.03 | 2348.86 | 3462.05 | 1015 | 0 | 5/5 | 1.0 % | 28 | rc 0 94s |
| c8-t32 | 1602 | 0.11 | 2.50 | 7.22 | 37.77 | 178.90 | 4455.65 | 561 | 0 | 5/5 | 1.9 % | 28 | rc 0 94s |
| c16-t8-relaxed-perf2 | 4270 | 0.07 | 0.21 | 0.63 | 2.07 | 3.15 | 4225.11 | 670 | 0 | 5/5 | 4.4 % | 28 | rc 0 56s |

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 2960 | 7228 | 7 (0.1 %) | 2 (0.0 %) | 4887 (58.1 %) | 2257 (26.8 %) | 76 (0.9 %) | 5 %, 25051, 14.1 % | 29 % | 0 %, 0 % | 2.01 |
| c8-t32-r2 | 2133 | 11188 | 3 (0.0 %) | 1 (0.0 %) | 5375 (35.4 %) | 5758 (38.0 %) | 52 (0.3 %) | 17 %, 19667, 26.3 % | 15 % | 0 %, 0 % | 1.60 |
| c1-t32 | 2429 | 10144 | 22 (0.2 %) | 1 (0.0 %) | 4644 (45.8 %) | 5397 (53.2 %) | 81 (0.8 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.20 |
| c4-t8 | 1691 | 3891 | 0 (0.0 %) | 2 (0.0 %) | 2286 (58.8 %) | 1580 (40.6 %) | 23 (0.6 %) | 0 %, 0, 0.0 % | 5 % | 0 %, 0 % | 1.19 |
| c4-t32-perf | 1742 | 13957 | 7 (0.0 %) | 1 (0.0 %) | 6565 (38.5 %) | 7292 (42.7 %) | 92 (0.5 %) | 8 %, 34033, 18.2 % | 27 % | 0 %, 1 % | 2.14 |
| c4-t32 | 210 | 76269 | 96 (0.1 %) | 437 (0.6 %) | 50348 (65.0 %) | 24799 (32.0 %) | 589 (0.8 %) | 0 %, 2203561, 1.5 % | 8 % | 0 %, 0 % | 1.22 |
| c8-t32 | 1681 | 14938 | 2 (0.0 %) | 1 (0.0 %) | 6999 (33.0 %) | 7883 (37.2 %) | 53 (0.2 %) | 19 %, 26430, 29.6 % | 14 % | 0 %, 0 % | 1.67 |

| cell | device syncs/s | a sync us (mean; longest in the window, at least) | device writes/s | a write us (mean; longest in the window, at least) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum in the window, longest since the server's start) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 996 | 979; 524288 | 18795 | 1; 8192 | 1336 | 3 | 1.6 | 2.9 | 15 | 104003, 39968 | 7876, 663, 468 |
| c8-t32-r2 | 673 | 1476; 1048576 | 21059 | 1; 16384 | 3202 | 3 | 4.6 | 3.6 | 11 | 44080, 22967 | 11888, 322, 419 |
| c1-t32 | 173 | 5765; 524288 | 9777 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 12 | 59284, 29213 | 10187, 1096, 336 |
| c4-t8 | 1173 | 825; 1048576 | 12935 | 1; 512 | 753 | 2 | 0.8 | 1.4 | 9 | 32470, 22338 | 3779, 18, 0 |
| c4-t32-perf | 546 | 1823; 1048576 | 12190 | 1; 1024 | 819 | 2 | 1.3 | 5.4 | 9 | 187327, 65994 | 13352, 667, 503 |
| c4-t32 | 217 | 3433; 1048576 | 482 | 250; 8192 | 50 | 3330 | 785.2 | 2.8 | 1 | 13015, 14419 | 79837, 7115, 15776 |
| c8-t32 | 453 | 2239; 2097152 | 17494 | 1; 64 | 2781 | 1 | 1.8 | 5.6 | 9 | 44603, 53512 | 17733, 288, 380 |

Each span's commits and time by regime (a bucket's time estimated at 1.44 times its lower bound, scaled to the span's total):

| cell | span | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-r2 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-r2 | w2_flush | 100 % of n, 81 % of time | 0 % of n, 5 % of time | 0 % of n, 14 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-r2 | w3_sync_wait | 55 % of n, 1 % of time | 18 % of n, 5 % of time | 25 % of n, 58 % of time | 1 % of n, 11 % of time | 0 % of n, 24 % of time |
| c4-t32-r2 | w4_sync | 82 % of n, 7 % of time | 14 % of n, 10 % of time | 3 % of n, 13 % of time | 1 % of n, 13 % of time | 0 % of n, 57 % of time |
| c4-t32-r2 | w5_resume | 99 % of n, 77 % of time | 1 % of n, 11 % of time | 0 % of n, 1 % of time | 0 % of n, 11 % of time | 0 % of n, 0 % of time |
| c4-t32-r2 | device_sync | 90 % of n, 16 % of time | 7 % of n, 12 % of time | 3 % of n, 31 % of time | 0 % of n, 13 % of time | 0 % of n, 28 % of time |
| c8-t32-r2 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-r2 | w2_flush | 100 % of n, 97 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-r2 | w3_sync_wait | 49 % of n, 1 % of time | 18 % of n, 6 % of time | 31 % of n, 65 % of time | 2 % of n, 19 % of time | 0 % of n, 9 % of time |
| c8-t32-r2 | w4_sync | 77 % of n, 2 % of time | 15 % of n, 6 % of time | 5 % of n, 9 % of time | 2 % of n, 18 % of time | 1 % of n, 64 % of time |
| c8-t32-r2 | w5_resume | 99 % of n, 76 % of time | 1 % of n, 24 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32-r2 | device_sync | 89 % of n, 10 % of time | 6 % of n, 10 % of time | 4 % of n, 30 % of time | 1 % of n, 18 % of time | 0 % of n, 32 % of time |
| c1-t32 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32 | w3_sync_wait | 22 % of n, 1 % of time | 67 % of n, 29 % of time | 10 % of n, 23 % of time | 1 % of n, 11 % of time | 0 % of n, 36 % of time |
| c1-t32 | w4_sync | 1 % of n, 0 % of time | 90 % of n, 50 % of time | 8 % of n, 17 % of time | 1 % of n, 10 % of time | 0 % of n, 22 % of time |
| c1-t32 | w5_resume | 99 % of n, 74 % of time | 1 % of n, 22 % of time | 0 % of n, 3 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time |
| c1-t32 | device_sync | 1 % of n, 0 % of time | 89 % of n, 48 % of time | 8 % of n, 17 % of time | 1 % of n, 10 % of time | 0 % of n, 24 % of time |
| c4-t8 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | w2_flush | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | w3_sync_wait | 80 % of n, 3 % of time | 7 % of n, 5 % of time | 13 % of n, 68 % of time | 1 % of n, 18 % of time | 0 % of n, 7 % of time |
| c4-t8 | w4_sync | 92 % of n, 9 % of time | 4 % of n, 5 % of time | 3 % of n, 19 % of time | 1 % of n, 20 % of time | 0 % of n, 47 % of time |
| c4-t8 | w5_resume | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t8 | device_sync | 94 % of n, 18 % of time | 3 % of n, 6 % of time | 3 % of n, 38 % of time | 0 % of n, 19 % of time | 0 % of n, 20 % of time |
| c4-t32-perf | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-perf | w2_flush | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-perf | w3_sync_wait | 47 % of n, 1 % of time | 16 % of n, 7 % of time | 32 % of n, 55 % of time | 5 % of n, 30 % of time | 0 % of n, 8 % of time |
| c4-t32-perf | w4_sync | 80 % of n, 2 % of time | 7 % of n, 3 % of time | 9 % of n, 14 % of time | 4 % of n, 23 % of time | 1 % of n, 58 % of time |
| c4-t32-perf | w5_resume | 99 % of n, 68 % of time | 1 % of n, 8 % of time | 0 % of n, 2 % of time | 0 % of n, 22 % of time | 0 % of n, 0 % of time |
| c4-t32-perf | device_sync | 89 % of n, 9 % of time | 5 % of n, 6 % of time | 5 % of n, 31 % of time | 1 % of n, 26 % of time | 0 % of n, 28 % of time |
| c4-t32 | w1_drain | 96 % of n, 53 % of time | 4 % of n, 47 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32 | w2_flush | 75 % of n, 3 % of time | 24 % of n, 76 % of time | 1 % of n, 21 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32 | w3_sync_wait | 75 % of n, 0 % of time | 17 % of n, 1 % of time | 2 % of n, 1 % of time | 2 % of n, 4 % of time | 4 % of n, 95 % of time |
| c4-t32 | w4_sync | 19 % of n, 0 % of time | 74 % of n, 3 % of time | 2 % of n, 1 % of time | 2 % of n, 6 % of time | 3 % of n, 90 % of time |
| c4-t32 | w5_resume | 64 % of n, 7 % of time | 36 % of n, 88 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32 | device_sync | 22 % of n, 2 % of time | 75 % of n, 20 % of time | 2 % of n, 7 % of time | 0 % of n, 5 % of time | 0 % of n, 65 % of time |
| c8-t32 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c8-t32 | w3_sync_wait | 42 % of n, 0 % of time | 24 % of n, 10 % of time | 30 % of n, 47 % of time | 3 % of n, 15 % of time | 0 % of n, 28 % of time |
| c8-t32 | w4_sync | 72 % of n, 2 % of time | 18 % of n, 6 % of time | 7 % of n, 10 % of time | 2 % of n, 11 % of time | 1 % of n, 71 % of time |
| c8-t32 | w5_resume | 99 % of n, 73 % of time | 1 % of n, 20 % of time | 0 % of n, 0 % of time | 0 % of n, 7 % of time | 0 % of n, 0 % of time |
| c8-t32 | device_sync | 86 % of n, 6 % of time | 8 % of n, 8 % of time | 6 % of n, 28 % of time | 1 % of n, 13 % of time | 0 % of n, 45 % of time |

| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |
|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 0 | 18907 | 7123 | 7 | 2 | 4903 | 2134 | 78 |
| c4-t32-r2 | 1 | 19153 | 7887 | 8 | 2 | 4997 | 2798 | 83 |
| c4-t32-r2 | 2 | 18459 | 6499 | 6 | 1 | 4515 | 1900 | 76 |
| c4-t32-r2 | 3 | 19789 | 7371 | 8 | 1 | 5113 | 2182 | 66 |
| c8-t32-r2 | 0 | 5704 | 11945 | 2 | 1 | 5623 | 6266 | 53 |
| c8-t32-r2 | 1 | 5956 | 10841 | 3 | 1 | 5107 | 5680 | 50 |
| c8-t32-r2 | 2 | 5878 | 10313 | 3 | 1 | 5098 | 5159 | 53 |
| c8-t32-r2 | 3 | 6094 | 11243 | 3 | 1 | 5269 | 5921 | 49 |
| c8-t32-r2 | 4 | 6179 | 11440 | 3 | 1 | 5695 | 5685 | 56 |
| c8-t32-r2 | 5 | 6132 | 10883 | 3 | 1 | 4963 | 5868 | 48 |
| c8-t32-r2 | 6 | 6026 | 11177 | 3 | 1 | 5801 | 5317 | 55 |
| c8-t32-r2 | 7 | 5920 | 11685 | 2 | 1 | 5446 | 6184 | 51 |
| c1-t32 | 0 | 65583 | 10144 | 22 | 1 | 4644 | 5397 | 81 |
| c4-t8 | 0 | 11450 | 3895 | 0 | 1 | 2361 | 1505 | 27 |
| c4-t8 | 1 | 11241 | 3583 | 0 | 2 | 2138 | 1424 | 19 |
| c4-t8 | 2 | 11532 | 3991 | 0 | 2 | 2293 | 1674 | 22 |
| c4-t8 | 3 | 11430 | 4088 | 0 | 2 | 2350 | 1713 | 22 |
| c4-t32-perf | 0 | 11473 | 15037 | 8 | 1 | 7240 | 7691 | 97 |
| c4-t32-perf | 1 | 10453 | 12959 | 6 | 1 | 6563 | 6294 | 95 |
| c4-t32-perf | 2 | 11425 | 15435 | 7 | 1 | 6834 | 8486 | 107 |
| c4-t32-perf | 3 | 9737 | 12022 | 6 | 2 | 5458 | 6491 | 66 |
| c4-t32 | 0 | 2964 | 63293 | 69 | 278 | 42745 | 20054 | 147 |
| c4-t32 | 1 | 913 | 86971 | 123 | 527 | 58314 | 26988 | 1019 |
| c4-t32 | 2 | 907 | 99902 | 130 | 610 | 60730 | 37353 | 1078 |
| c4-t32 | 3 | 891 | 84410 | 121 | 695 | 56910 | 25560 | 1123 |
| c8-t32 | 0 | 4915 | 13661 | 3 | 1 | 6492 | 7107 | 59 |
| c8-t32 | 1 | 4753 | 13031 | 3 | 1 | 6180 | 6806 | 41 |
| c8-t32 | 2 | 4766 | 14869 | 2 | 1 | 7513 | 7313 | 41 |
| c8-t32 | 3 | 5001 | 14445 | 3 | 1 | 6584 | 7806 | 51 |
| c8-t32 | 4 | 4482 | 16528 | 2 | 1 | 7762 | 8715 | 48 |
| c8-t32 | 5 | 4331 | 19954 | 1 | 1 | 9469 | 10430 | 53 |
| c8-t32 | 6 | 4128 | 14098 | 1 | 1 | 6027 | 8018 | 51 |
| c8-t32 | 7 | 4304 | 13255 | 2 | 1 | 6048 | 7124 | 80 |

| cell | seconds | slow seconds (under 1,000 syncs) | their commits | their share of each span's time: w1, w2, w3, w4, w5 | syncs/s min, median, max |
|---|---|---|---|---|---|
| c4-t32-r2 | 27 | 12 | 26 % | 25 %, 40 %, 48 %, 56 %, 41 % | 94, 1012, 1775 |
| c8-t32-r2 | 27 | 18 | 45 % | 28 %, 30 %, 56 %, 83 %, 53 % | 0, 501, 2116 |
| c1-t32 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 67, 180, 275 |
| c4-t8 | 27 | 12 | 19 % | 19 %, 20 %, 41 %, 52 %, 30 % | 7, 1323, 2282 |
| c4-t32-perf | 27 | 21 | 46 % | 35 %, 34 %, 75 %, 85 %, 68 % | 12, 180, 2381 |
| c4-t32 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 0, 154, 523 |
| c8-t32 | 27 | 22 | 59 % | 35 %, 42 %, 79 %, 92 %, 70 % | 0, 166, 1948 |

| cell | seconds of | seconds | commits/s | device syncs/s | a sync us | syncers' time over wall time | commits a releasing sync | wait us a commit | w1 | w2 | w3 | w4 | w5 | w3 over w4 | w3 + w4 over a sync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-r2 | 1,000 syncs and over | 15 | 3772 | 1333 | 715 | 95 % | 1.96 | 4806 | 7 | 1 | 3410 | 1327 | 61 | 2.57 | 6.6 |
| c4-t32-r2 | under 1,000 syncs | 12 | 1644 | 574 | 1747 | 100 % | 2.16 | 14176 | 7 | 2 | 9124 | 4924 | 119 | 1.85 | 8.0 |
| c8-t32-r2 | 1,000 syncs and over | 9 | 2900 | 1410 | 688 | 97 % | 1.47 | 6205 | 3 | 1 | 4355 | 1801 | 44 | 2.42 | 8.9 |
| c8-t32-r2 | under 1,000 syncs | 18 | 1210 | 305 | 3299 | 100 % | 1.78 | 17157 | 2 | 1 | 6596 | 10498 | 61 | 0.63 | 5.2 |
| c1-t32 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32 | under 1,000 syncs | 27 | 2429 | 173 | 5765 | 100 % | 14.20 | 10144 | 22 | 1 | 4644 | 5397 | 81 | 0.86 | 1.7 |
| c4-t8 | 1,000 syncs and over | 15 | 2453 | 1732 | 585 | 101 % | 1.18 | 2626 | 0 | 2 | 1671 | 934 | 20 | 1.79 | 4.4 |
| c4-t8 | under 1,000 syncs | 12 | 738 | 475 | 1917 | 91 % | 1.24 | 9144 | 0 | 2 | 4842 | 4265 | 35 | 1.14 | 4.7 |
| c4-t32-perf | 1,000 syncs and over | 6 | 3868 | 1689 | 599 | 101 % | 1.76 | 5175 | 8 | 2 | 3043 | 2067 | 54 | 1.47 | 8.5 |
| c4-t32-perf | under 1,000 syncs | 21 | 947 | 219 | 4516 | 99 % | 2.87 | 24210 | 5 | 1 | 10677 | 13391 | 136 | 0.80 | 5.3 |
| c4-t32 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c4-t32 | under 1,000 syncs | 27 | 210 | 217 | 3433 | 75 % | 1.22 | 76269 | 96 | 437 | 50348 | 24799 | 589 | 2.03 | 21.9 |
| c8-t32 | 1,000 syncs and over | 5 | 3020 | 1562 | 579 | 90 % | 1.43 | 5236 | 3 | 1 | 3570 | 1623 | 38 | 2.20 | 9.0 |
| c8-t32 | under 1,000 syncs | 22 | 981 | 201 | 5175 | 104 % | 1.89 | 21729 | 1 | 1 | 9399 | 12266 | 63 | 0.77 | 4.2 |

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32-r2 | kds_server x11: 106.7 %, 45.9, 30122; kds-wal-writer x1: 1.0 %, 25.3, 2102 | 26870, 0 | 25 | 1 % |
| c8-t32-r2 | kds_server x15: 130.3 %, 28.9, 118225; kds-wal-writer x1: 0.8 %, 5.8, 1427 | 18174, 0 | 9 | 0 % |
| c1-t32 | kds_server x8: 50.9 %, 71.7, 1200; kds-wal-writer x1: 0.3 %, 489.4, 345 | 4622, 30 | 2859 | 62 % |
| c4-t8 | kds_server x11: 60.1 %, 32.3, 29566; kds-wal-writer x1: 1.0 %, 10.5, 2488 | 31666, 2 | 9 | 0 % |
| c4-t32-perf | kds_server x11: 67.3 %, 35.4, 20162; kds-wal-writer x1: 0.7 %, 12.9, 1157 | 14736, 0 | 24 | 0 % |
| c4-t32 | kds_server x11: 22.0 %, 1717.6, 17323; kds-wal-writer x1: 0.8 %, 133.6, 551 | 5874, 0 | 615 | 1 % |
| c8-t32 | kds_server x15: 97.6 %, 29.2, 85368; kds-wal-writer x1: 0.6 %, 3.6, 962 | 12213, 0 | 8 | 0 % |
| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-r2 | 28 | 8682 (25) | Commit 79 %, CPU 16 %, Application 5 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 16 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 19 %, 1: 21 %, 2: 18 %, 3: 21 % | 7876, 663, 468 |
| c8-t32-r2 | 28 | 8703 (0) | Commit 87 %, CPU 9 %, Application 3 %, System I/O 2 % | commit.wal_flush 87 %, cpu.on_cpu 9 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 11 %, 1: 11 %, 2: 9 %, 3: 11 %, 4: 12 %, 5: 11 %, 6: 11 %, 7: 11 % | 11888, 322, 419 |
| c1-t32 | 28 | 8910 (0) | Commit 74 %, CPU 21 %, Application 4 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 21 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 74 % | 10187, 1096, 336 |
| c4-t8 | 28 | 2106 (0) | Commit 89 %, CPU 9 %, System I/O 2 % | commit.wal_flush 89 %, cpu.on_cpu 9 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | 0: 23 %, 1: 20 %, 2: 23 %, 3: 23 % | 3779, 18, 0 |
| c4-t32-perf | 28 | 8844 (27) | Commit 85 %, CPU 11 %, Application 3 %, System I/O 1 % | commit.wal_flush 85 %, cpu.on_cpu 11 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 24 %, 1: 19 %, 2: 24 %, 3: 17 % | 13352, 667, 503 |
| c4-t32 | 28 | 8191 (109) | Commit 57 %, CPU 30 %, Application 13 %, System I/O 1 % | commit.wal_flush 57 %, cpu.on_cpu 30 %, app.lock_wait 13 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 24 %, 1: 10 %, 2: 12 %, 3: 10 % | 79837, 7115, 15776 |
| c8-t32 | 28 | 8816 (10) | Commit 90 %, CPU 7 %, Application 2 %, System I/O 2 % | commit.wal_flush 90 %, cpu.on_cpu 7 %, app.lock_wait 2 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 12 %, 1: 11 %, 2: 12 %, 3: 11 %, 4: 11 %, 5: 13 %, 6: 10 %, 7: 10 % | 17733, 288, 380 |
| c16-t8-relaxed-perf2 | 28 | 512 (20) | CPU 55 %, System I/O 45 % | cpu.on_cpu 55 %, sysio.wal_write 31 %, sysio.checkpoint 10 %, sysio.wal_roll 4 % |  | 0, 3, 0 |
