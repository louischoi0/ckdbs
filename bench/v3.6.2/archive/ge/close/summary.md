# GE's close: the tables, as summ.sh printed them from this archive

## The cells, in the order they ran (gcab.py; A is 5168f2ee3, B is 3ddad5856)

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | commit.wal_flush an operation | sched.run_queue an operation | app.lock_wait an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 4,556 tps | 0.10 ms | 1.64 ms | 3.66 ms | 16.30 ms | 33.34 ms | 446.69 ms | 346 µs | 0 failed | 4,169 µs | 735 µs | 521 µs |
| c4-t32-b1 | 4,234 tps | 0.10 ms | 1.71 ms | 3.78 ms | 16.66 ms | 40.10 ms | 681.61 ms | 356 µs | 0 failed | 4,666 µs | 747 µs | 524 µs |
| c1-t32-a1 | 3,069 tps | 0.45 ms | 6.61 ms | 7.67 ms | 17.52 ms | 31.39 ms | 405.85 ms | 211 µs | 0 failed | 7,351 µs | 1,125 µs | 349 µs |
| c1-t32-b1 | 2,982 tps | 0.48 ms | 6.64 ms | 7.68 ms | 18.00 ms | 31.26 ms | 528.21 ms | 211 µs | 0 failed | 7,648 µs | 1,129 µs | 347 µs |
| c4-t32-b2 | 3,875 tps | 0.11 ms | 1.77 ms | 4.05 ms | 16.81 ms | 53.74 ms | 980.94 ms | 355 µs | 0 failed | 5,404 µs | 731 µs | 522 µs |
| c4-t32-a2 | 3,625 tps | 0.12 ms | 1.78 ms | 3.73 ms | 19.80 ms | 64.71 ms | 1,033.61 ms | 347 µs | 0 failed | 6,097 µs | 703 µs | 479 µs |
| c1-t32-b2 | 2,621 tps | 0.42 ms | 6.64 ms | 7.76 ms | 21.32 ms | 49.18 ms | 563.75 ms | 211 µs | 0 failed | 9,164 µs | 1,117 µs | 337 µs |
| c1-t32-a2 | 2,647 tps | 0.54 ms | 6.64 ms | 7.81 ms | 21.35 ms | 38.41 ms | 566.63 ms | 212 µs | 0 failed | 9,016 µs | 1,128 µs | 339 µs |
| c4-t32-a3p | 4,558 tps | 0.10 ms | 1.72 ms | 3.89 ms | 16.32 ms | 33.15 ms | 429.40 ms | 365 µs | 0 failed | 4,059 µs | 766 µs | 541 µs |
| c4-t32-b3p | 4,557 tps | 0.10 ms | 1.71 ms | 3.76 ms | 15.96 ms | 32.95 ms | 448.10 ms | 354 µs | 0 failed | 4,164 µs | 739 µs | 513 µs |
| c4-t32-b4 | 4,138 tps | 0.11 ms | 1.74 ms | 3.98 ms | 17.15 ms | 44.24 ms | 550.07 ms | 362 µs | 0 failed | 4,794 µs | 757 µs | 534 µs |
| c4-t32-a4 | 3,962 tps | 0.11 ms | 1.71 ms | 3.88 ms | 17.29 ms | 50.44 ms | 1,139.36 ms | 374 µs | 0 failed | 5,085 µs | 744 µs | 544 µs |
| c4-t32-a5 | 3,413 tps | 0.11 ms | 1.70 ms | 3.82 ms | 20.59 ms | 54.06 ms | 623.63 ms | 348 µs | 0 failed | 6,562 µs | 719 µs | 507 µs |
| c4-t32-b5 | 3,510 tps | 0.10 ms | 1.76 ms | 3.99 ms | 20.52 ms | 47.15 ms | 690.20 ms | 364 µs | 0 failed | 6,237 µs | 737 µs | 516 µs |

## The pairs, H8 and H8a (pairs.py)

| pair | rate B over A | p50 | p99 | server CPU an operation | `commit.wal_flush` an operation |
|---|---|---|---|---|---|
| 4 cores, the grid, A run first | -7.1 % (4,556 -> 4,234 tps) | 3.66 -> 3.78 ms | 33.34 -> 40.10 ms | 346 -> 356 µs (+2.9 %) | 4,169 -> 4,666 µs (+11.9 %) |
| 4 cores, the grid, B run first | +6.9 % (3,625 -> 3,875 tps) | 3.73 -> 4.05 ms | 64.71 -> 53.74 ms | 347 -> 355 µs (+2.3 %) | 6,097 -> 5,404 µs (-11.4 %) |
| 4 cores, added, under `perf`, A run first | -0.0 % (4,558 -> 4,557 tps) | 3.89 -> 3.76 ms | 33.15 -> 32.95 ms | 365 -> 354 µs (-3.0 %) | 4,059 -> 4,164 µs (+2.6 %) |
| 4 cores, added, B run first | +4.4 % (3,962 -> 4,138 tps) | 3.88 -> 3.98 ms | 50.44 -> 44.24 ms | 374 -> 362 µs (-3.1 %) | 5,085 -> 4,794 µs (-5.7 %) |
| 4 cores, added, A run first | +2.9 % (3,413 -> 3,510 tps) | 3.82 -> 3.99 ms | 54.06 -> 47.15 ms | 348 -> 364 µs (+4.5 %) | 6,562 -> 6,237 µs (-5.0 %) |
| 1 core, the grid, A run first | -2.8 % (3,069 -> 2,982 tps) | 7.67 -> 7.68 ms | 31.39 -> 31.26 ms | 211 -> 211 µs (+0.2 %) | 7,351 -> 7,648 µs (+4.1 %) |
| 1 core, the grid, B run first | -1.0 % (2,647 -> 2,621 tps) | 7.81 -> 7.76 ms | 38.41 -> 49.18 ms | 212 -> 211 µs (-0.6 %) | 9,016 -> 9,164 µs (+1.6 %) |

- **4 cores, H8 on the grid's two pairs**: server CPU an operation: A's two runs differ 0.4 %, B's 0.2 %; B is worse than A by +2.9 % and +2.3 % in the two pairs (a negative figure is B better); rate: A's two runs differ 25.7 %, B's 9.3 %; B is worse than A by +7.1 % and -6.9 % in the two pairs (a negative figure is B better); H8 is **refuted** against the larger run-to-run difference and refuted against the smaller.
- **4 cores, H8a on the two added plain pairs**: B's server CPU an operation is -3.1 % and +4.5 % against A's; its regression clause (above A by more than 1 % in both) is **not met**.
- **4 cores, the eight plain runs, server CPU an operation**: A 346, 347, 374, 348 µs (its runs span 8.0 %), B 356, 355, 362, 364 µs (2.5 %); B over A +1.6 % on the means and +3.2 % on the medians.
- **4 cores, the eight plain runs, rate**: A 4,556, 3,625, 3,962, 3,413 tps (its runs span 33.5 %), B 4,234, 3,875, 4,138, 3,510 tps (20.6 %); B over A +1.3 % on the means and +5.6 % on the medians.
- **4 cores, the four plain pairs, B less A in server CPU an operation**: +10, +8, -12, +16 µs; mean +5.5 µs; the paired 95 % interval (Student's t, 3 degrees of freedom) is -13.5 to +24.5 µs, -3.8 to +6.9 % of A's mean.
- **4 cores, the same with the pair of `a4` left out** (the one cell with a flush wait-out of 28.7 µs a commit; gcsumm.py's table): B less A +10, +8, +16 µs, +3.2 % on the means; every plain run of B (355 to 364 µs) is above every such run of A (346 to 348 µs).
- **1 core, H8 on the grid's two pairs**: server CPU an operation: A's two runs differ 0.7 %, B's 0.1 %; B is worse than A by +0.2 % and -0.6 % in the two pairs (a negative figure is B better); rate: A's two runs differ 15.9 %, B's 13.8 %; B is worse than A by +2.8 % and +1.0 % in the two pairs (a negative figure is B better); H8 is **not refuted** against the larger run-to-run difference and not refuted against the smaller.

## The spans and the device's syncs (gcsumm.py)

| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 4556 | 0.10 | 1.64 | 3.66 | 16.30 | 33.34 | 446.69 | 346 | 0 | 5/5 | 5.0 % | 28 | rc 0 57s |
| c4-t32-b1 | 4234 | 0.10 | 1.71 | 3.78 | 16.66 | 40.10 | 681.61 | 356 | 0 | 5/5 | 4.5 % | 28 | rc 0 55s |
| c1-t32-a1 | 3069 | 0.45 | 6.61 | 7.67 | 17.52 | 31.39 | 405.85 | 211 | 0 | 5/5 | 3.1 % | 28 | rc 0 55s |
| c1-t32-b1 | 2982 | 0.48 | 6.64 | 7.68 | 18.00 | 31.26 | 528.21 | 211 | 0 | 5/5 | 3.1 % | 28 | rc 0 55s |
| c4-t32-b2 | 3875 | 0.11 | 1.77 | 4.05 | 16.81 | 53.74 | 980.94 | 355 | 0 | 5/5 | 4.0 % | 28 | rc 0 55s |
| c4-t32-a2 | 3625 | 0.12 | 1.78 | 3.73 | 19.80 | 64.71 | 1033.61 | 347 | 0 | 5/5 | 4.0 % | 28 | rc 0 59s |
| c1-t32-b2 | 2621 | 0.42 | 6.64 | 7.76 | 21.32 | 49.18 | 563.75 | 211 | 0 | 5/5 | 2.7 % | 28 | rc 0 58s |
| c1-t32-a2 | 2647 | 0.54 | 6.64 | 7.81 | 21.35 | 38.41 | 566.63 | 212 | 0 | 5/5 | 2.8 % | 28 | rc 0 57s |
| c4-t32-a3p | 4558 | 0.10 | 1.72 | 3.89 | 16.32 | 33.15 | 429.40 | 365 | 0 | 5/5 | 4.9 % | 28 | rc 0 63s |
| c4-t32-b3p | 4557 | 0.10 | 1.71 | 3.76 | 15.96 | 32.95 | 448.10 | 354 | 0 | 5/5 | 5.0 % | 28 | rc 0 62s |
| c4-t32-b4 | 4138 | 0.11 | 1.74 | 3.98 | 17.15 | 44.24 | 550.07 | 362 | 0 | 5/5 | 4.5 % | 28 | rc 0 53s |
| c4-t32-a4 | 3962 | 0.11 | 1.71 | 3.88 | 17.29 | 50.44 | 1139.36 | 374 | 0 | 5/5 | 4.4 % | 28 | rc 0 55s |
| c4-t32-a5 | 3413 | 0.11 | 1.70 | 3.82 | 20.59 | 54.06 | 623.63 | 348 | 0 | 5/5 | 3.8 % | 28 | rc 0 58s |
| c4-t32-b5 | 3510 | 0.10 | 1.76 | 3.99 | 20.52 | 47.15 | 690.20 | 364 | 0 | 5/5 | 3.9 % | 28 | rc 0 59s |

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 4348 | 4330 | 9 (0.2 %) | 1 (0.0 %) | 2927 (67.6 %) | 1335 (30.8 %) | 57 (1.3 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.69 |
| c4-t32-b1 | 3961 | 5021 | 9 (0.2 %) | 1 (0.0 %) | 3271 (65.1 %) | 1685 (33.6 %) | 54 (1.1 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.76 |
| c1-t32-a1 | 3057 | 7366 | 22 (0.3 %) | 1 (0.0 %) | 3174 (43.1 %) | 4100 (55.7 %) | 69 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 13.93 |
| c1-t32-b1 | 2956 | 7712 | 23 (0.3 %) | 1 (0.0 %) | 3321 (43.1 %) | 4296 (55.7 %) | 72 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 13.91 |
| c4-t32-b2 | 3490 | 6144 | 9 (0.1 %) | 1 (0.0 %) | 3779 (61.5 %) | 2298 (37.4 %) | 57 (0.9 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 0 % | 1.84 |
| c4-t32-a2 | 3504 | 6249 | 8 (0.1 %) | 1 (0.0 %) | 3652 (58.4 %) | 2529 (40.5 %) | 59 (0.9 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.90 |
| c1-t32-b2 | 2640 | 9063 | 22 (0.2 %) | 1 (0.0 %) | 4081 (45.0 %) | 4885 (53.9 %) | 74 (0.8 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.05 |
| c1-t32-a2 | 2684 | 8855 | 22 (0.3 %) | 1 (0.0 %) | 3602 (40.7 %) | 5144 (58.1 %) | 86 (1.0 %) | 0 %, 0, 0.0 % | 1 % | 0 %, 0 % | 14.09 |
| c4-t32-a3p | 4315 | 4259 | 10 (0.2 %) | 1 (0.0 %) | 2966 (69.6 %) | 1227 (28.8 %) | 55 (1.3 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.68 |
| c4-t32-b3p | 4458 | 4134 | 9 (0.2 %) | 1 (0.0 %) | 2774 (67.1 %) | 1295 (31.3 %) | 55 (1.3 %) | 0 %, 0, 0.0 % | 32 % | 0 %, 0 % | 1.73 |
| c4-t32-b4 | 3962 | 4819 | 10 (0.2 %) | 1 (0.0 %) | 3271 (67.9 %) | 1478 (30.7 %) | 59 (1.2 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.76 |
| c4-t32-a4 | 3829 | 4981 | 9 (0.2 %) | 10 (0.2 %) | 3429 (68.8 %) | 1475 (29.6 %) | 58 (1.2 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.73 |
| c4-t32-a5 | 3308 | 6686 | 8 (0.1 %) | 2 (0.0 %) | 4236 (63.4 %) | 2368 (35.4 %) | 72 (1.1 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.80 |
| c4-t32-b5 | 3428 | 6285 | 9 (0.1 %) | 1 (0.0 %) | 3984 (63.4 %) | 2224 (35.4 %) | 66 (1.1 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.85 |

| cell | commits counted | waited through 1 sync | 2 | 3 | 4 | 5 or more |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 117400 | 8 % | 89 % | 4 % | 0 % | 0 % |
| c4-t32-b1 | 106931 | 8 % | 89 % | 4 % | 0 % | 0 % |
| c1-t32-a1 | 82550 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c1-t32-b1 | 79832 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c4-t32-b2 | 94240 | 8 % | 89 % | 3 % | 0 % | 0 % |
| c4-t32-a2 | 94609 | 7 % | 91 % | 3 % | 0 % | 0 % |
| c1-t32-b2 | 71285 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c1-t32-a2 | 72485 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c4-t32-a3p | 116508 | 8 % | 88 % | 4 % | 0 % | 0 % |
| c4-t32-b3p | 120357 | 7 % | 89 % | 3 % | 0 % | 0 % |
| c4-t32-b4 | 106991 | 8 % | 88 % | 3 % | 0 % | 0 % |
| c4-t32-a4 | 103358 | 8 % | 88 % | 4 % | 0 % | 0 % |
| c4-t32-a5 | 89306 | 7 % | 90 % | 3 % | 0 % | 0 % |
| c4-t32-b5 | 92567 | 7 % | 89 % | 3 % | 0 % | 0 % |

| cell | device syncs/s | a sync us (mean; longest in the window, at least) | device writes/s | a write us (mean; longest in the window, at least) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum in the window, longest since the server's start) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 2003 | 479; 262144 | 23269 | 1; 1024 | 1398 | 3 | 0.8 | 0.9 | 12 | 79998, 18795 | 4169, 735, 521 |
| c4-t32-b1 | 1748 | 549; 524288 | 21853 | 1; 1024 | 1325 | 2 | 0.7 | 0.7 | 11 | 29778, 10421 | 4666, 747, 524 |
| c1-t32-a1 | 221 | 4497; 262144 | 12048 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 8 | 15629, 11798 | 7351, 1125, 349 |
| c1-t32-b1 | 215 | 4626; 262144 | 11627 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 8 | 5469, 12689 | 7648, 1129, 347 |
| c4-t32-b2 | 1494 | 645; 524288 | 20095 | 1; 512 | 1244 | 2 | 0.7 | 0.8 | 11 | 52537, 13776 | 5404, 731, 522 |
| c4-t32-a2 | 1319 | 737; 524288 | 20800 | 1; 16384 | 1320 | 5 | 1.7 | 0.5 | 10 | 28477, 10165 | 6097, 703, 479 |
| c1-t32-b2 | 189 | 5252; 524288 | 10447 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 7 | 21855, 15436 | 9164, 1117, 337 |
| c1-t32-a2 | 192 | 5184; 524288 | 10637 | 1; 128 | 0 | 0 | 0.0 | 0.0 | 7 | 51608, 14380 | 9016, 1128, 339 |
| c4-t32-a3p | 2046 | 467; 262144 | 23029 | 1; 1024 | 1312 | 3 | 0.9 | 0.5 | 12 | 39120, 23232 | 4059, 766, 541 |
| c4-t32-b3p | 1931 | 497; 262144 | 24201 | 1; 16384 | 1435 | 4 | 1.4 | 0.6 | 12 | 57580, 13454 | 4164, 739, 513 |
| c4-t32-b4 | 1794 | 524; 262144 | 21664 | 1; 1024 | 1309 | 2 | 0.8 | 1.8 | 11 | 94588, 30485 | 4794, 757, 534 |
| c4-t32-a4 | 1730 | 543; 262144 | 20715 | 3; 262144 | 1436 | 77 | 28.7 | 0.5 | 11 | 47091, 10796 | 5085, 744, 544 |
| c4-t32-a5 | 1387 | 698; 524288 | 19371 | 1; 16384 | 1145 | 5 | 1.7 | 0.7 | 10 | 137215, 282804 | 6562, 719, 507 |
| c4-t32-b5 | 1414 | 681; 524288 | 19977 | 1; 16384 | 1249 | 5 | 1.7 | 0.8 | 10 | 51357, 27303 | 6237, 737, 516 |

Each span's commits and time by regime (a bucket's time estimated at 1.44 times its lower bound, scaled to the span's total):

| cell | span | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a1 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a1 | w2_flush | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a1 | w3_sync_wait | 67 % of n, 2 % of time | 16 % of n, 14 % of time | 16 % of n, 60 % of time | 1 % of n, 13 % of time | 0 % of n, 11 % of time |
| c4-t32-a1 | w4_sync | 92 % of n, 12 % of time | 6 % of n, 8 % of time | 2 % of n, 15 % of time | 1 % of n, 23 % of time | 0 % of n, 41 % of time |
| c4-t32-a1 | w5_resume | 99 % of n, 87 % of time | 1 % of n, 9 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a1 | device_sync | 96 % of n, 32 % of time | 3 % of n, 10 % of time | 2 % of n, 36 % of time | 0 % of n, 10 % of time | 0 % of n, 12 % of time |
| c4-t32-b1 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b1 | w2_flush | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b1 | w3_sync_wait | 63 % of n, 2 % of time | 17 % of n, 13 % of time | 18 % of n, 60 % of time | 1 % of n, 13 % of time | 0 % of n, 13 % of time |
| c4-t32-b1 | w4_sync | 92 % of n, 10 % of time | 5 % of n, 5 % of time | 2 % of n, 15 % of time | 1 % of n, 20 % of time | 0 % of n, 51 % of time |
| c4-t32-b1 | w5_resume | 99 % of n, 91 % of time | 1 % of n, 9 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b1 | device_sync | 95 % of n, 28 % of time | 3 % of n, 9 % of time | 2 % of n, 35 % of time | 0 % of n, 11 % of time | 0 % of n, 16 % of time |
| c1-t32-a1 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a1 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a1 | w3_sync_wait | 23 % of n, 1 % of time | 71 % of n, 47 % of time | 5 % of n, 18 % of time | 1 % of n, 9 % of time | 0 % of n, 25 % of time |
| c1-t32-a1 | w4_sync | 1 % of n, 0 % of time | 93 % of n, 72 % of time | 6 % of n, 18 % of time | 1 % of n, 6 % of time | 0 % of n, 4 % of time |
| c1-t32-a1 | w5_resume | 100 % of n, 81 % of time | 0 % of n, 13 % of time | 0 % of n, 0 % of time | 0 % of n, 6 % of time | 0 % of n, 0 % of time |
| c1-t32-a1 | device_sync | 2 % of n, 0 % of time | 91 % of n, 66 % of time | 6 % of n, 18 % of time | 1 % of n, 6 % of time | 0 % of n, 11 % of time |
| c1-t32-b1 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b1 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b1 | w3_sync_wait | 23 % of n, 1 % of time | 71 % of n, 46 % of time | 5 % of n, 18 % of time | 1 % of n, 10 % of time | 0 % of n, 24 % of time |
| c1-t32-b1 | w4_sync | 1 % of n, 0 % of time | 92 % of n, 68 % of time | 7 % of n, 20 % of time | 1 % of n, 6 % of time | 0 % of n, 6 % of time |
| c1-t32-b1 | w5_resume | 99 % of n, 83 % of time | 0 % of n, 11 % of time | 0 % of n, 6 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b1 | device_sync | 3 % of n, 0 % of time | 90 % of n, 64 % of time | 7 % of n, 19 % of time | 1 % of n, 6 % of time | 0 % of n, 11 % of time |
| c4-t32-b2 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b2 | w2_flush | 100 % of n, 97 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b2 | w3_sync_wait | 60 % of n, 1 % of time | 19 % of n, 13 % of time | 20 % of n, 57 % of time | 2 % of n, 21 % of time | 0 % of n, 9 % of time |
| c4-t32-b2 | w4_sync | 87 % of n, 7 % of time | 9 % of n, 8 % of time | 2 % of n, 13 % of time | 1 % of n, 27 % of time | 0 % of n, 46 % of time |
| c4-t32-b2 | w5_resume | 99 % of n, 89 % of time | 1 % of n, 11 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b2 | device_sync | 94 % of n, 24 % of time | 3 % of n, 10 % of time | 2 % of n, 34 % of time | 0 % of n, 16 % of time | 0 % of n, 17 % of time |
| c4-t32-a2 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a2 | w2_flush | 100 % of n, 94 % of time | 0 % of n, 6 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a2 | w3_sync_wait | 60 % of n, 2 % of time | 20 % of n, 10 % of time | 17 % of n, 55 % of time | 2 % of n, 22 % of time | 0 % of n, 11 % of time |
| c4-t32-a2 | w4_sync | 88 % of n, 7 % of time | 7 % of n, 5 % of time | 3 % of n, 13 % of time | 1 % of n, 21 % of time | 0 % of n, 54 % of time |
| c4-t32-a2 | w5_resume | 99 % of n, 89 % of time | 1 % of n, 10 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a2 | device_sync | 92 % of n, 22 % of time | 6 % of n, 13 % of time | 2 % of n, 29 % of time | 0 % of n, 17 % of time | 0 % of n, 20 % of time |
| c1-t32-b2 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b2 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b2 | w3_sync_wait | 23 % of n, 1 % of time | 67 % of n, 33 % of time | 9 % of n, 25 % of time | 1 % of n, 11 % of time | 0 % of n, 30 % of time |
| c1-t32-b2 | w4_sync | 1 % of n, 0 % of time | 90 % of n, 58 % of time | 7 % of n, 18 % of time | 2 % of n, 16 % of time | 0 % of n, 9 % of time |
| c1-t32-b2 | w5_resume | 100 % of n, 80 % of time | 0 % of n, 11 % of time | 0 % of n, 9 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b2 | device_sync | 2 % of n, 0 % of time | 89 % of n, 55 % of time | 7 % of n, 16 % of time | 2 % of n, 14 % of time | 0 % of n, 15 % of time |
| c1-t32-a2 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a2 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a2 | w3_sync_wait | 23 % of n, 1 % of time | 68 % of n, 39 % of time | 9 % of n, 28 % of time | 1 % of n, 12 % of time | 0 % of n, 20 % of time |
| c1-t32-a2 | w4_sync | 1 % of n, 0 % of time | 91 % of n, 57 % of time | 7 % of n, 18 % of time | 1 % of n, 10 % of time | 0 % of n, 16 % of time |
| c1-t32-a2 | w5_resume | 99 % of n, 70 % of time | 0 % of n, 12 % of time | 0 % of n, 18 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a2 | device_sync | 2 % of n, 0 % of time | 90 % of n, 57 % of time | 7 % of n, 18 % of time | 1 % of n, 11 % of time | 0 % of n, 14 % of time |
| c4-t32-a3p | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a3p | w2_flush | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a3p | w3_sync_wait | 66 % of n, 2 % of time | 16 % of n, 14 % of time | 17 % of n, 61 % of time | 1 % of n, 16 % of time | 0 % of n, 7 % of time |
| c4-t32-a3p | w4_sync | 91 % of n, 13 % of time | 7 % of n, 11 % of time | 2 % of n, 15 % of time | 1 % of n, 22 % of time | 0 % of n, 39 % of time |
| c4-t32-a3p | w5_resume | 100 % of n, 92 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a3p | device_sync | 96 % of n, 34 % of time | 3 % of n, 10 % of time | 1 % of n, 36 % of time | 0 % of n, 11 % of time | 0 % of n, 10 % of time |
| c4-t32-b3p | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b3p | w2_flush | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b3p | w3_sync_wait | 66 % of n, 2 % of time | 18 % of n, 14 % of time | 15 % of n, 60 % of time | 1 % of n, 14 % of time | 0 % of n, 10 % of time |
| c4-t32-b3p | w4_sync | 90 % of n, 14 % of time | 7 % of n, 10 % of time | 2 % of n, 15 % of time | 1 % of n, 29 % of time | 0 % of n, 32 % of time |
| c4-t32-b3p | w5_resume | 99 % of n, 88 % of time | 1 % of n, 12 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b3p | device_sync | 94 % of n, 32 % of time | 4 % of n, 13 % of time | 1 % of n, 34 % of time | 0 % of n, 12 % of time | 0 % of n, 10 % of time |
| c4-t32-b4 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b4 | w2_flush | 100 % of n, 96 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b4 | w3_sync_wait | 63 % of n, 2 % of time | 19 % of n, 14 % of time | 17 % of n, 57 % of time | 1 % of n, 12 % of time | 0 % of n, 15 % of time |
| c4-t32-b4 | w4_sync | 91 % of n, 11 % of time | 6 % of n, 7 % of time | 2 % of n, 17 % of time | 1 % of n, 23 % of time | 0 % of n, 42 % of time |
| c4-t32-b4 | w5_resume | 99 % of n, 85 % of time | 1 % of n, 11 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b4 | device_sync | 95 % of n, 29 % of time | 3 % of n, 10 % of time | 2 % of n, 35 % of time | 0 % of n, 11 % of time | 0 % of n, 14 % of time |
| c4-t32-a4 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a4 | w2_flush | 100 % of n, 29 % of time | 0 % of n, 18 % of time | 0 % of n, 53 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a4 | w3_sync_wait | 64 % of n, 1 % of time | 15 % of n, 12 % of time | 19 % of n, 61 % of time | 2 % of n, 21 % of time | 0 % of n, 5 % of time |
| c4-t32-a4 | w4_sync | 92 % of n, 12 % of time | 4 % of n, 6 % of time | 3 % of n, 21 % of time | 1 % of n, 27 % of time | 0 % of n, 35 % of time |
| c4-t32-a4 | w5_resume | 99 % of n, 89 % of time | 1 % of n, 10 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a4 | device_sync | 95 % of n, 29 % of time | 2 % of n, 7 % of time | 2 % of n, 41 % of time | 0 % of n, 15 % of time | 0 % of n, 9 % of time |
| c4-t32-a5 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a5 | w2_flush | 100 % of n, 85 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 12 % of time | 0 % of n, 0 % of time |
| c4-t32-a5 | w3_sync_wait | 62 % of n, 1 % of time | 11 % of n, 4 % of time | 27 % of n, 76 % of time | 1 % of n, 14 % of time | 0 % of n, 5 % of time |
| c4-t32-a5 | w4_sync | 90 % of n, 7 % of time | 6 % of n, 5 % of time | 3 % of n, 13 % of time | 1 % of n, 26 % of time | 0 % of n, 49 % of time |
| c4-t32-a5 | w5_resume | 99 % of n, 81 % of time | 1 % of n, 7 % of time | 0 % of n, 0 % of time | 0 % of n, 12 % of time | 0 % of n, 0 % of time |
| c4-t32-a5 | device_sync | 94 % of n, 24 % of time | 3 % of n, 7 % of time | 2 % of n, 36 % of time | 0 % of n, 18 % of time | 0 % of n, 15 % of time |
| c4-t32-b5 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b5 | w2_flush | 100 % of n, 95 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b5 | w3_sync_wait | 59 % of n, 1 % of time | 16 % of n, 6 % of time | 23 % of n, 67 % of time | 1 % of n, 13 % of time | 0 % of n, 12 % of time |
| c4-t32-b5 | w4_sync | 88 % of n, 7 % of time | 9 % of n, 6 % of time | 2 % of n, 11 % of time | 1 % of n, 16 % of time | 0 % of n, 60 % of time |
| c4-t32-b5 | w5_resume | 99 % of n, 83 % of time | 1 % of n, 8 % of time | 0 % of n, 0 % of time | 0 % of n, 9 % of time | 0 % of n, 0 % of time |
| c4-t32-b5 | device_sync | 93 % of n, 23 % of time | 5 % of n, 11 % of time | 2 % of n, 31 % of time | 0 % of n, 15 % of time | 0 % of n, 21 % of time |

| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 0 | 28441 | 4180 | 9 | 1 | 2819 | 1289 | 61 |
| c4-t32-a1 | 1 | 28479 | 4299 | 9 | 1 | 2883 | 1358 | 49 |
| c4-t32-a1 | 2 | 29032 | 4312 | 9 | 1 | 2918 | 1330 | 53 |
| c4-t32-a1 | 3 | 31461 | 4509 | 11 | 1 | 3075 | 1360 | 62 |
| c4-t32-b1 | 0 | 26250 | 4913 | 9 | 1 | 3160 | 1679 | 64 |
| c4-t32-b1 | 1 | 26591 | 5025 | 10 | 1 | 3303 | 1658 | 53 |
| c4-t32-b1 | 2 | 26929 | 5005 | 9 | 1 | 3237 | 1707 | 51 |
| c4-t32-b1 | 3 | 27178 | 5138 | 10 | 1 | 3382 | 1695 | 50 |
| c1-t32-a1 | 0 | 82550 | 7366 | 22 | 1 | 3174 | 4100 | 69 |
| c1-t32-b1 | 0 | 79832 | 7712 | 23 | 1 | 3321 | 4296 | 72 |
| c4-t32-b2 | 0 | 22289 | 5960 | 8 | 1 | 3668 | 2214 | 69 |
| c4-t32-b2 | 1 | 24190 | 6436 | 9 | 1 | 3961 | 2412 | 53 |
| c4-t32-b2 | 2 | 24848 | 6326 | 10 | 1 | 3839 | 2421 | 55 |
| c4-t32-b2 | 3 | 22923 | 5816 | 8 | 1 | 3629 | 2127 | 50 |
| c4-t32-a2 | 0 | 23420 | 6184 | 7 | 1 | 3673 | 2437 | 66 |
| c4-t32-a2 | 1 | 23794 | 6445 | 8 | 1 | 3617 | 2766 | 53 |
| c4-t32-a2 | 2 | 25009 | 6475 | 9 | 1 | 3825 | 2570 | 69 |
| c4-t32-a2 | 3 | 22395 | 5857 | 7 | 1 | 3473 | 2329 | 46 |
| c1-t32-b2 | 0 | 71285 | 9063 | 22 | 1 | 4081 | 4885 | 74 |
| c1-t32-a2 | 0 | 72485 | 8855 | 22 | 1 | 3602 | 5144 | 86 |
| c4-t32-a3p | 0 | 28920 | 4492 | 10 | 1 | 3121 | 1293 | 67 |
| c4-t32-a3p | 1 | 28858 | 4157 | 10 | 2 | 2901 | 1191 | 52 |
| c4-t32-a3p | 2 | 29422 | 4215 | 9 | 2 | 2922 | 1234 | 48 |
| c4-t32-a3p | 3 | 29321 | 4175 | 10 | 1 | 2922 | 1189 | 53 |
| c4-t32-b3p | 0 | 29975 | 4042 | 9 | 1 | 2705 | 1267 | 59 |
| c4-t32-b3p | 1 | 29157 | 4088 | 9 | 1 | 2742 | 1276 | 60 |
| c4-t32-b3p | 2 | 30325 | 4099 | 9 | 1 | 2766 | 1270 | 52 |
| c4-t32-b3p | 3 | 30913 | 4302 | 10 | 1 | 2877 | 1364 | 50 |
| c4-t32-b4 | 0 | 26210 | 4587 | 9 | 1 | 3086 | 1421 | 69 |
| c4-t32-b4 | 1 | 26424 | 4902 | 10 | 1 | 3277 | 1560 | 54 |
| c4-t32-b4 | 2 | 27156 | 4817 | 10 | 1 | 3244 | 1506 | 55 |
| c4-t32-b4 | 3 | 27208 | 4965 | 10 | 1 | 3469 | 1425 | 59 |
| c4-t32-a4 | 0 | 26281 | 5137 | 9 | 9 | 3515 | 1531 | 73 |
| c4-t32-a4 | 1 | 25719 | 4864 | 9 | 10 | 3422 | 1369 | 54 |
| c4-t32-a4 | 2 | 26092 | 4926 | 10 | 10 | 3402 | 1450 | 55 |
| c4-t32-a4 | 3 | 25294 | 4992 | 9 | 10 | 3374 | 1550 | 50 |
| c4-t32-a5 | 0 | 22009 | 6731 | 8 | 1 | 4285 | 2348 | 89 |
| c4-t32-a5 | 1 | 21559 | 6104 | 7 | 1 | 3808 | 2225 | 62 |
| c4-t32-a5 | 2 | 21460 | 6379 | 8 | 1 | 3959 | 2348 | 63 |
| c4-t32-a5 | 3 | 24287 | 7433 | 10 | 2 | 4816 | 2530 | 75 |
| c4-t32-b5 | 0 | 23065 | 6233 | 9 | 1 | 3907 | 2241 | 75 |
| c4-t32-b5 | 1 | 22903 | 6380 | 8 | 1 | 4050 | 2261 | 59 |
| c4-t32-b5 | 2 | 23548 | 6530 | 9 | 1 | 4241 | 2204 | 74 |
| c4-t32-b5 | 3 | 23062 | 5991 | 9 | 1 | 3732 | 2192 | 58 |

| cell | seconds | slow seconds (under 1,000 syncs) | their commits | their share of each span's time: w1, w2, w3, w4, w5 | syncs/s min, median, max |
|---|---|---|---|---|---|
| c4-t32-a1 | 27 | 4 | 5 % | 3 %, 4 %, 21 %, 24 %, 8 % | 71, 2299, 3284 |
| c4-t32-b1 | 27 | 4 | 7 % | 6 %, 6 %, 16 %, 31 %, 10 % | 215, 1815, 2666 |
| c1-t32-a1 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 125, 224, 284 |
| c1-t32-b1 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 100, 228, 287 |
| c4-t32-b2 | 27 | 8 | 10 % | 5 %, 7 %, 28 %, 51 %, 15 % | 2, 1785, 2784 |
| c4-t32-a2 | 27 | 9 | 11 % | 9 %, 10 %, 39 %, 51 %, 17 % | 22, 1384, 2978 |
| c1-t32-b2 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 82, 196, 258 |
| c1-t32-a2 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 82, 199, 288 |
| c4-t32-a3p | 27 | 4 | 6 % | 4 %, 5 %, 17 %, 31 %, 8 % | 162, 2275, 3188 |
| c4-t32-b3p | 27 | 4 | 6 % | 4 %, 5 %, 19 %, 16 %, 9 % | 207, 1956, 3500 |
| c4-t32-b4 | 27 | 4 | 7 % | 6 %, 7 %, 16 %, 28 %, 12 % | 174, 1761, 2819 |
| c4-t32-a4 | 27 | 6 | 8 % | 5 %, 1 %, 30 %, 27 %, 13 % | 13, 1802, 2867 |
| c4-t32-a5 | 27 | 7 | 12 % | 10 %, 9 %, 27 %, 36 %, 27 % | 104, 1456, 2207 |
| c4-t32-b5 | 27 | 9 | 17 % | 14 %, 15 %, 35 %, 47 %, 28 % | 31, 1541, 2888 |

| cell | seconds of | seconds | commits/s | device syncs/s | a sync us | syncers' time over wall time | commits a releasing sync | wait us a commit | w1 | w2 | w3 | w4 | w5 | w3 over w4 | w3 + w4 over a sync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 1,000 syncs and over | 23 | 4868 | 2294 | 416 | 96 % | 1.66 | 3564 | 9 | 1 | 2429 | 1070 | 55 | 2.27 | 8.4 |
| c4-t32-a1 | under 1,000 syncs | 4 | 1357 | 329 | 2988 | 98 % | 2.91 | 20119 | 7 | 1 | 13216 | 6802 | 92 | 1.94 | 6.7 |
| c4-t32-b1 | 1,000 syncs and over | 23 | 4306 | 1957 | 483 | 95 % | 1.72 | 4277 | 10 | 1 | 2959 | 1254 | 53 | 2.36 | 8.7 |
| c4-t32-b1 | under 1,000 syncs | 4 | 1973 | 543 | 1911 | 104 % | 2.58 | 14361 | 7 | 1 | 7183 | 7098 | 73 | 1.01 | 7.5 |
| c1-t32-a1 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-a1 | under 1,000 syncs | 27 | 3057 | 221 | 4497 | 99 % | 13.93 | 7366 | 22 | 1 | 3174 | 4100 | 69 | 0.77 | 1.6 |
| c1-t32-b1 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-b1 | under 1,000 syncs | 27 | 2956 | 215 | 4626 | 99 % | 13.91 | 7712 | 23 | 1 | 3321 | 4296 | 72 | 0.77 | 1.6 |
| c4-t32-b2 | 1,000 syncs and over | 19 | 4448 | 2048 | 471 | 97 % | 1.74 | 4345 | 9 | 1 | 3015 | 1266 | 53 | 2.38 | 9.1 |
| c4-t32-b2 | under 1,000 syncs | 8 | 1217 | 178 | 5392 | 96 % | 3.65 | 21752 | 5 | 1 | 10408 | 11255 | 84 | 0.92 | 4.0 |
| c4-t32-a2 | 1,000 syncs and over | 18 | 4683 | 1835 | 527 | 97 % | 1.83 | 3954 | 8 | 1 | 2502 | 1388 | 55 | 1.80 | 7.4 |
| c4-t32-a2 | under 1,000 syncs | 9 | 1146 | 286 | 3426 | 98 % | 2.76 | 25012 | 6 | 1 | 13052 | 11859 | 94 | 1.10 | 7.3 |
| c1-t32-b2 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-b2 | under 1,000 syncs | 27 | 2640 | 189 | 5252 | 100 % | 14.05 | 9063 | 22 | 1 | 4081 | 4885 | 74 | 0.84 | 1.7 |
| c1-t32-a2 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-a2 | under 1,000 syncs | 27 | 2684 | 192 | 5184 | 100 % | 14.09 | 8855 | 22 | 1 | 3602 | 5144 | 86 | 0.70 | 1.7 |
| c4-t32-a3p | 1,000 syncs and over | 23 | 4779 | 2326 | 411 | 95 % | 1.64 | 3560 | 10 | 1 | 2600 | 895 | 53 | 2.91 | 8.5 |
| c4-t32-a3p | under 1,000 syncs | 4 | 1647 | 441 | 2168 | 96 % | 2.73 | 15927 | 7 | 1 | 9078 | 6765 | 76 | 1.34 | 7.3 |
| c4-t32-b3p | 1,000 syncs and over | 23 | 4932 | 2192 | 445 | 98 % | 1.69 | 3583 | 9 | 1 | 2370 | 1149 | 53 | 2.06 | 7.9 |
| c4-t32-b3p | under 1,000 syncs | 4 | 1727 | 432 | 2002 | 86 % | 2.97 | 13196 | 7 | 1 | 9396 | 3700 | 91 | 2.54 | 6.5 |
| c4-t32-b4 | 1,000 syncs and over | 23 | 4305 | 2017 | 464 | 94 % | 1.71 | 4195 | 10 | 1 | 2984 | 1144 | 56 | 2.61 | 8.9 |
| c4-t32-b4 | under 1,000 syncs | 4 | 1990 | 511 | 1879 | 96 % | 2.72 | 12579 | 7 | 1 | 6837 | 5637 | 97 | 1.21 | 6.6 |
| c4-t32-a4 | 1,000 syncs and over | 21 | 4530 | 2140 | 448 | 96 % | 1.67 | 3870 | 10 | 10 | 2618 | 1178 | 55 | 2.22 | 8.5 |
| c4-t32-a4 | under 1,000 syncs | 6 | 1376 | 298 | 2911 | 87 % | 3.13 | 17776 | 6 | 1 | 12776 | 4898 | 95 | 2.61 | 6.1 |
| c4-t32-a5 | 1,000 syncs and over | 20 | 3923 | 1708 | 573 | 98 % | 1.74 | 5298 | 8 | 2 | 3510 | 1718 | 60 | 2.04 | 9.1 |
| c4-t32-a5 | under 1,000 syncs | 7 | 1549 | 471 | 1993 | 94 % | 2.43 | 16729 | 7 | 1 | 9492 | 7068 | 161 | 1.34 | 8.3 |
| c4-t32-b5 | 1,000 syncs and over | 18 | 4287 | 1841 | 531 | 98 % | 1.78 | 4582 | 9 | 1 | 3103 | 1412 | 57 | 2.20 | 8.5 |
| c4-t32-b5 | under 1,000 syncs | 9 | 1712 | 558 | 1673 | 93 % | 2.30 | 14811 | 7 | 1 | 8396 | 6294 | 113 | 1.33 | 8.8 |

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32-a1 | kds_server x11: 157.5 %, 75.0, 40164; kds-wal-writer x1: 1.9 %, 50.8, 4229 | 54068, 9 | 25 | 1 % |
| c4-t32-b1 | kds_server x11: 147.8 %, 63.6, 43277; kds-wal-writer x1: 1.7 %, 44.8, 3691 | 47174, 4 | 26 | 1 % |
| c1-t32-a1 | kds_server x8: 64.5 %, 82.4, 1101; kds-wal-writer x1: 0.4 %, 657.1, 439 | 5885, 83 | 3015 | 95 % |
| c1-t32-b1 | kds_server x8: 62.6 %, 81.7, 1162; kds-wal-writer x1: 0.4 %, 633.8, 425 | 5700, 96 | 3003 | 90 % |
| c4-t32-b2 | kds_server x11: 130.5 %, 62.4, 38996; kds-wal-writer x1: 1.4 %, 35.0, 3172 | 40334, 7 | 23 | 1 % |
| c4-t32-a2 | kds_server x11: 126.7 %, 54.6, 29685; kds-wal-writer x1: 1.3 %, 37.0, 2775 | 35586, 5 | 28 | 1 % |
| c1-t32-b2 | kds_server x8: 55.6 %, 73.3, 1125; kds-wal-writer x1: 0.3 %, 559.1, 377 | 5055, 54 | 2987 | 73 % |
| c1-t32-a2 | kds_server x8: 56.8 %, 74.2, 1131; kds-wal-writer x1: 0.3 %, 571.7, 383 | 5141, 45 | 3003 | 83 % |
| c4-t32-a3p | kds_server x11: 164.8 %, 73.8, 44370; kds-wal-writer x1: 2.4 %, 49.6, 4320 | 55237, 5 | 24 | 1 % |
| c4-t32-b3p | kds_server x11: 164.1 %, 70.5, 38937; kds-wal-writer x1: 2.2 %, 51.3, 4057 | 52114, 9 | 27 | 1 % |
| c4-t32-b4 | kds_server x11: 150.1 %, 65.8, 45298; kds-wal-writer x1: 1.7 %, 41.1, 3810 | 48430, 3 | 23 | 1 % |
| c4-t32-a4 | kds_server x11: 151.1 %, 66.7, 32999; kds-wal-writer x1: 1.6 %, 45.6, 3667 | 46711, 0 | 26 | 1 % |
| c4-t32-a5 | kds_server x11: 120.3 %, 55.7, 31359; kds-wal-writer x1: 1.3 %, 38.8, 2921 | 37452, 3 | 28 | 1 % |
| c4-t32-b5 | kds_server x11: 130.3 %, 53.7, 39835; kds-wal-writer x1: 1.4 %, 33.1, 2992 | 38145, 13 | 23 | 1 % |

## Waits (gcwaits.py; the window in s, the exact figures in µs an operation)

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 28 | 8431 (0) | Commit 64 %, CPU 28 %, Application 8 %, System I/O 1 % | commit.wal_flush 64 %, cpu.on_cpu 28 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 15 %, 2: 16 %, 3: 18 % | 4169, 735, 521 |
| c4-t32-b1 | 28 | 8471 (0) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 16 %, 2: 17 %, 3: 17 % | 4666, 747, 524 |
| c1-t32-a1 | 28 | 8870 (0) | Commit 72 %, CPU 23 %, Application 4 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 23 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 72 % | 7351, 1125, 349 |
| c1-t32-b1 | 28 | 8872 (0) | Commit 72 %, CPU 23 %, Application 3 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 23 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 72 % | 7648, 1129, 347 |
| c4-t32-b2 | 28 | 8596 (0) | Commit 70 %, CPU 23 %, Application 7 %, System I/O 1 % | commit.wal_flush 70 %, cpu.on_cpu 23 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 19 %, 2: 19 %, 3: 16 % | 5404, 731, 522 |
| c4-t32-a2 | 28 | 8637 (0) | Commit 73 %, CPU 20 %, Application 6 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 20 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 19 %, 2: 20 %, 3: 16 % | 6097, 703, 479 |
| c1-t32-b2 | 28 | 8898 (0) | Commit 75 %, CPU 21 %, Application 3 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 21 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 75 % | 9164, 1117, 337 |
| c1-t32-a2 | 28 | 8909 (32) | Commit 78 %, CPU 18 %, Application 3 %, System I/O 1 % | commit.wal_flush 78 %, cpu.on_cpu 18 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 78 % | 9016, 1128, 339 |
| c4-t32-a3p | 28 | 8378 (10) | Commit 62 %, CPU 29 %, Application 9 %, System I/O 1 % | commit.wal_flush 62 %, cpu.on_cpu 29 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 15 %, 3: 15 % | 4059, 766, 541 |
| c4-t32-b3p | 28 | 8494 (0) | Commit 63 %, CPU 28 %, Application 8 %, System I/O 1 % | commit.wal_flush 63 %, cpu.on_cpu 28 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 15 %, 2: 16 %, 3: 17 % | 4164, 739, 513 |
| c4-t32-b4 | 28 | 8492 (0) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 17 %, 3: 17 % | 4794, 757, 534 |
| c4-t32-a4 | 28 | 8429 (32) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 16 %, 2: 16 %, 3: 16 % | 5085, 744, 544 |
| c4-t32-a5 | 28 | 8595 (31) | Commit 72 %, CPU 21 %, Application 7 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 21 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 16 %, 2: 16 %, 3: 22 % | 6562, 719, 507 |
| c4-t32-b5 | 28 | 8567 (0) | Commit 73 %, CPU 20 %, Application 6 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 20 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 18 %, 2: 19 %, 3: 17 % | 6237, 737, 516 |

## The profiled pair: self time by symbol, A against B (perfdiff.py; perf.self.txt lists a symbol at 0.3 % of the samples or over)

- A (c4-t32-a3p): 40,716 samples, 198.1 billion cycles in the 20 s; listed symbols sum to 49.1 %.
- B (c4-t32-b3p): 39,041 samples, 189.7 billion cycles in the 20 s (-4.3 % against A); listed symbols sum to 49.6 %.
- Symbols of the span statistics or of the commit's park listed in either cell (0.3 % or over): 0.

| thread | symbol | A | B | B less A |
|---|---|---|---|---|
| kds_server | `pthread_mutex_lock@@GLIBC_2.2.5` | 1.55 % | 0.31 % | -1.24 points |
| kds_server | `pthread_mutex_trylock@@GLIBC_2.34` | 4.65 % | 5.12 % | +0.47 points |
| kds_server | `__GI___pthread_mutex_unlock_usercnt` | 3.61 % | 3.15 % | -0.46 points |
| kds_server | `__GI___lll_lock_wait` | 0.75 % | 0.93 % | +0.18 points |
| kds_server | `kds::Latch::LockReportingWait() [clone .isra.0]` | 1.01 % | 1.18 % | +0.17 points |
| kds_server | `kds::wal::EncodePackedRowPayload(std::span<std::byte const, 1844674407` | 0.64 % | 0.77 % | +0.13 points |
| kds_server | `malloc` | 1.34 % | 1.47 % | +0.13 points |
| kds_server | `__libc_malloc2` | 0.58 % | 0.70 % | +0.12 points |
| kds_server | `std::__cxx11::basic_string<char, std::char_traits<char>, std::allocato` | 0.57 % | 0.69 % | +0.12 points |
| kds_server | `kds::storage::DevicePageStore::UnpinFrameAt(unsigned int, void*)` | 1.14 % | 1.03 % | -0.11 points |
| kds_server | `__memmove_avx_unaligned_erms` | 1.20 % | 1.30 % | +0.10 points |
| kds_server | `nft_do_chain` | 1.28 % | 1.37 % | +0.09 points |

- Listed in A only (under 0.3 % in the other): `bpf_task_storage_get` 0.31 %.
- Listed in B only (under 0.3 % in the other): `__skb_datagram_iter` 0.30 %; `check_heap_object` 0.32 %; `entry_SYSCALL_64` 0.34 %; `kds::server::CommandDispatcher::UpdateParsed(kds::` 0.31 %; `kds::storage::DevicePageStore::FetchAndPin(unsigne` 0.32 %.

## The device's own counters over each cell's window (devsumm.py)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 5,325 writes/s | 90.89 MiB/s | 5,891 µs | 2,014 flushes/s | 327 µs | 65.8 % of the time | 89.6 % of the time |
| c4-t32-b1, its window | 27 s | 4,885 writes/s | 85.70 MiB/s | 5,729 µs | 1,820 flushes/s | 356 µs | 64.8 % of the time | 90.0 % of the time |
| c1-t32-a1, its window | 27 s | 1,038 writes/s | 59.77 MiB/s | 14,848 µs | 235 flushes/s | 739 µs | 17.3 % of the time | 50.9 % of the time |
| c1-t32-b1, its window | 27 s | 1,023 writes/s | 56.91 MiB/s | 15,643 µs | 232 flushes/s | 804 µs | 18.6 % of the time | 52.2 % of the time |
| c4-t32-b2, its window | 27 s | 4,433 writes/s | 81.02 MiB/s | 9,594 µs | 1,505 flushes/s | 411 µs | 61.9 % of the time | 91.8 % of the time |
| c4-t32-a2, its window | 27 s | 3,792 writes/s | 74.30 MiB/s | 14,115 µs | 1,284 flushes/s | 473 µs | 60.8 % of the time | 92.8 % of the time |
| c1-t32-b2, its window | 27 s | 896 writes/s | 49.22 MiB/s | 23,148 µs | 204 flushes/s | 1,192 µs | 24.3 % of the time | 57.9 % of the time |
| c1-t32-a2, its window | 27 s | 904 writes/s | 50.63 MiB/s | 23,258 µs | 205 flushes/s | 1,114 µs | 22.8 % of the time | 57.2 % of the time |
| c4-t32-a3p, its window | 27 s | 5,396 writes/s | 88.63 MiB/s | 6,380 µs | 2,059 flushes/s | 325 µs | 66.8 % of the time | 88.9 % of the time |
| c4-t32-b3p, its window | 27 s | 5,329 writes/s | 92.96 MiB/s | 6,416 µs | 1,932 flushes/s | 337 µs | 65.2 % of the time | 89.5 % of the time |
| c4-t32-b4, its window | 27 s | 4,889 writes/s | 81.87 MiB/s | 5,569 µs | 1,830 flushes/s | 358 µs | 65.6 % of the time | 90.0 % of the time |
| c4-t32-a4, its window | 27 s | 4,936 writes/s | 83.61 MiB/s | 6,931 µs | 1,783 flushes/s | 372 µs | 66.4 % of the time | 90.0 % of the time |
| c4-t32-a5, its window | 27 s | 3,978 writes/s | 72.48 MiB/s | 8,325 µs | 1,404 flushes/s | 480 µs | 67.4 % of the time | 91.8 % of the time |
| c4-t32-b5, its window | 27 s | 4,092 writes/s | 74.56 MiB/s | 8,328 µs | 1,411 flushes/s | 475 µs | 67.0 % of the time | 92.2 % of the time |

## The device's state by the lone syncer, 6 s a line (probe.txt)

```
21:37:14 (KST) lone syncer: 70392 syncs in 6.0 s, 8.2 ms and over 56; device: 70422 flushes, 78 us a flush, 250 us a write
21:38:18 (KST) lone syncer: 45593 syncs in 6.0 s, 8.2 ms and over 235; device: 45623 flushes, 125 us a flush, 4705 us a write
21:39:22 (KST) lone syncer: 45444 syncs in 6.0 s, 8.2 ms and over 233; device: 45478 flushes, 127 us a flush, 6262 us a write
21:40:24 (KST) lone syncer: 45585 syncs in 6.0 s, 8.2 ms and over 235; device: 45624 flushes, 125 us a flush, 2585 us a write
21:41:27 (KST) lone syncer: 43800 syncs in 6.0 s, 8.2 ms and over 187; device: 43831 flushes, 130 us a flush, 4740 us a write
21:42:31 (KST) lone syncer: 43376 syncs in 6.0 s, 8.2 ms and over 210; device: 43411 flushes, 132 us a flush, 6800 us a write
21:43:38 (KST) lone syncer: 36725 syncs in 6.0 s, 8.2 ms and over 191; device: 36766 flushes, 158 us a flush, 12322 us a write
21:44:45 (KST) lone syncer: 37671 syncs in 6.0 s, 8.2 ms and over 118; device: 37701 flushes, 152 us a flush, 11332 us a write
21:45:50 (KST) lone syncer: 35377 syncs in 6.0 s, 8.2 ms and over 244; device: 35408 flushes, 164 us a flush, 5950 us a write
21:48:36 (KST) lone syncer: 54283 syncs in 6.0 s, 8.2 ms and over 148; device: 54323 flushes, 105 us a flush, 256 us a write
21:49:47 (KST) lone syncer: 45734 syncs in 6.0 s, 8.2 ms and over 111; device: 45764 flushes, 124 us a flush, 4217 us a write
21:51:50 (KST) lone syncer: 42815 syncs in 6.0 s, 8.2 ms and over 116; device: 42846 flushes, 134 us a flush, 2591 us a write
21:52:52 (KST) lone syncer: 43436 syncs in 6.0 s, 8.2 ms and over 171; device: 43465 flushes, 133 us a flush, 6835 us a write
21:53:54 (KST) lone syncer: 61230 syncs in 6.0 s, 8.2 ms and over 58; device: 61253 flushes, 92 us a flush, 1113 us a write
21:55:01 (KST) lone syncer: 35000 syncs in 6.0 s, 8.2 ms and over 241; device: 35033 flushes, 166 us a flush, 7151 us a write
```

## The launcher's own record (progress; a launcher's 'rc=' is the status of the date it printed, always 0 - a cell's own rc is its line's)

```
21:37:08 (KST) asked 1796215028
21:37:08 (KST) locked 1796215028 (close_run.sh, cap 780s)
21:37:14 (KST) probe before c4-t32-a1: 70392 syncs in 6 s
21:37:14 (KST) cell c4-t32-a1
21:38:11 (KST) cell c4-t32-a1 rc 0 57s
21:38:18 (KST) probe before c4-t32-b1: 45593 syncs in 6 s
21:38:18 (KST) cell c4-t32-b1
21:39:14 (KST) cell c4-t32-b1 rc 0 55s
21:39:22 (KST) probe before c1-t32-a1: 45444 syncs in 6 s
21:39:22 (KST) cell c1-t32-a1
21:40:17 (KST) cell c1-t32-a1 rc 0 55s
21:40:24 (KST) probe before c1-t32-b1: 45585 syncs in 6 s
21:40:24 (KST) cell c1-t32-b1
21:41:20 (KST) cell c1-t32-b1 rc 0 55s
21:41:27 (KST) probe before c4-t32-b2: 43800 syncs in 6 s
21:41:27 (KST) cell c4-t32-b2
21:42:23 (KST) cell c4-t32-b2 rc 0 55s
21:42:31 (KST) probe before c4-t32-a2: 43376 syncs in 6 s
21:42:31 (KST) cell c4-t32-a2
21:43:30 (KST) cell c4-t32-a2 rc 0 59s
21:43:38 (KST) probe before c1-t32-b2: 36725 syncs in 6 s
21:43:38 (KST) cell c1-t32-b2
21:44:36 (KST) cell c1-t32-b2 rc 0 58s
21:44:45 (KST) probe before c1-t32-a2: 37671 syncs in 6 s
21:44:45 (KST) cell c1-t32-a2
21:45:43 (KST) cell c1-t32-a2 rc 0 57s
21:45:50 (KST) probe at the end: 35377 syncs in 6 s
21:45:50 (KST) done 522s
21:45:50 (KST) returned 1796215550 rc=0
21:48:29 (KST) asked 1796215709
21:48:29 (KST) locked 1796215709 (close_perf.sh)
21:48:36 (KST) probe before c4-t32-a3p: 54283 syncs in 6 s
21:48:36 (KST) cell c4-t32-a3p (perf)
21:49:40 (KST) cell c4-t32-a3p rc 0 63s
21:49:47 (KST) probe before c4-t32-b3p: 45734 syncs in 6 s
21:49:47 (KST) cell c4-t32-b3p (perf)
21:50:49 (KST) cell c4-t32-b3p rc 0 62s
21:50:49 (KST) done (perf pair) 140s
21:50:49 (KST) returned 1796215849 rc=0
21:51:43 (KST) asked 1796215903
21:51:43 (KST) locked 1796215903 (close_more.sh)
21:51:50 (KST) probe before c4-t32-b4: 42815 syncs in 6 s
21:51:50 (KST) cell c4-t32-b4
21:52:45 (KST) cell c4-t32-b4 rc 0 53s
21:52:52 (KST) probe before c4-t32-a4: 43436 syncs in 6 s
21:52:52 (KST) cell c4-t32-a4
21:53:48 (KST) cell c4-t32-a4 rc 0 55s
21:53:54 (KST) probe before c4-t32-a5: 61230 syncs in 6 s
21:53:54 (KST) cell c4-t32-a5
21:54:54 (KST) cell c4-t32-a5 rc 0 58s
21:55:01 (KST) probe before c4-t32-b5: 35000 syncs in 6 s
21:55:01 (KST) cell c4-t32-b5
21:56:01 (KST) cell c4-t32-b5 rc 0 59s
21:56:01 (KST) done (two pairs more) 258s
21:56:01 (KST) returned 1796216161 rc=0
```

## The host at each cell's start and end (host.txt, as the cell wrote it: UTC)

```
c4-t32-a1: 2026-12-02T12:37:14Z 1.15 0.90 0.75 2/1423 871264 2026-12-02T12:38:11Z 2.60 1.32 0.91 1/1421 872848 
c4-t32-b1: 2026-12-02T12:38:18Z 2.50 1.34 0.92 2/1416 873171 2026-12-02T12:39:13Z 3.04 1.65 1.05 1/1422 874585 
c1-t32-a1: 2026-12-02T12:39:22Z 2.72 1.63 1.04 2/1428 874755 2026-12-02T12:40:17Z 2.17 1.66 1.09 1/1413 876078 
c1-t32-b1: 2026-12-02T12:40:24Z 2.24 1.68 1.10 2/1422 876400 2026-12-02T12:41:19Z 2.15 1.73 1.15 1/1415 877978 
c4-t32-b2: 2026-12-02T12:41:27Z 1.97 1.70 1.14 2/1421 878120 2026-12-02T12:42:22Z 1.89 1.72 1.18 2/1409 879896 
c4-t32-a2: 2026-12-02T12:42:31Z 1.81 1.71 1.18 2/1400 880125 2026-12-02T12:43:30Z 3.15 2.05 1.33 1/1400 881360 
c1-t32-b2: 2026-12-02T12:43:38Z 2.96 2.05 1.34 2/1407 881619 2026-12-02T12:44:36Z 2.38 2.02 1.37 1/1412 882840 
c1-t32-a2: 2026-12-02T12:44:45Z 2.17 1.98 1.36 3/1397 883067 2026-12-02T12:45:42Z 2.66 2.12 1.45 2/1397 884279 
c4-t32-a3p: 2026-12-02T12:48:36Z 0.37 1.29 1.23 2/1404 887906 2026-12-02T12:49:39Z 2.41 1.70 1.38 1/1404 889668 
c4-t32-b3p: 2026-12-02T12:49:47Z 2.34 1.71 1.39 3/1389 889878 2026-12-02T12:50:49Z 3.70 2.17 1.56 1/1388 891633 
c4-t32-b4: 2026-12-02T12:51:50Z 1.56 1.82 1.48 2/1397 893086 2026-12-02T12:52:44Z 2.05 1.89 1.52 1/1389 894211 
c4-t32-a4: 2026-12-02T12:52:52Z 1.89 1.86 1.52 3/1397 894342 2026-12-02T12:53:47Z 2.08 1.90 1.55 1/1399 895481 
c4-t32-a5: 2026-12-02T12:53:54Z 1.99 1.89 1.54 2/1400 895699 2026-12-02T12:54:53Z 2.75 2.12 1.65 1/1400 896838 
c4-t32-b5: 2026-12-02T12:55:01Z 2.61 2.10 1.64 2/1449 897037 2026-12-02T12:56:00Z 2.85 2.22 1.71 1/1400 898192 
```

## What each cell's server logged beside conflicts (serverlog.other, lines)

```
c4-t32-a1: 10 lines
c4-t32-b1: 10 lines
c1-t32-a1: 10 lines
c1-t32-b1: 10 lines
c4-t32-b2: 10 lines
c4-t32-a2: 10 lines
c1-t32-b2: 10 lines
c1-t32-a2: 10 lines
c4-t32-a3p: 10 lines
c4-t32-b3p: 10 lines
c4-t32-b4: 10 lines
c4-t32-a4: 10 lines
c4-t32-a5: 10 lines
c4-t32-b5: 10 lines
```
