# GE's second close A/B: the tables, as summ.sh printed them from this archive

## The cells, in the order they ran (gcab.py; A is 5168f2ee3, B' is a20f3c1cc)

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | commit.wal_flush an operation | sched.run_queue an operation | app.lock_wait an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,037 tps | 0.09 ms | 1.76 ms | 4.54 ms | 21.47 ms | 64.72 ms | 1,098.64 ms | 450 µs | 0 failed | 6,751 µs | 819 µs | 724 µs |
| c4-t32-b1 | 3,362 tps | 0.10 ms | 1.74 ms | 4.01 ms | 20.58 ms | 68.84 ms | 701.20 ms | 411 µs | 0 failed | 6,232 µs | 733 µs | 586 µs |
| c4-t32-b2 | 3,322 tps | 0.10 ms | 1.77 ms | 4.12 ms | 21.49 ms | 65.72 ms | 716.65 ms | 517 µs | 0 failed | 5,483 µs | 834 µs | 781 µs |
| c4-t32-a2 | 2,915 tps | 0.11 ms | 1.86 ms | 4.53 ms | 21.84 ms | 91.94 ms | 1,562.04 ms | 539 µs | 0 failed | 6,754 µs | 805 µs | 764 µs |
| c4-t32-a3 | 2,798 tps | 0.10 ms | 1.84 ms | 4.42 ms | 27.33 ms | 77.64 ms | 1,363.06 ms | 451 µs | 0 failed | 7,738 µs | 825 µs | 667 µs |
| c4-t32-b3 | 3,511 tps | 0.07 ms | 1.76 ms | 3.98 ms | 20.98 ms | 57.74 ms | 659.62 ms | 457 µs | 0 failed | 5,312 µs | 778 µs | 708 µs |
| c4-t32-b4 | 3,127 tps | 0.09 ms | 1.75 ms | 4.17 ms | 22.40 ms | 54.92 ms | 688.51 ms | 537 µs | 0 failed | 5,868 µs | 821 µs | 822 µs |
| c4-t32-a4 | 3,512 tps | 0.11 ms | 1.79 ms | 3.92 ms | 20.84 ms | 47.72 ms | 654.29 ms | 386 µs | 0 failed | 5,997 µs | 729 µs | 564 µs |
| c1-t32-a1 | 2,635 tps | 0.41 ms | 6.66 ms | 7.81 ms | 21.10 ms | 40.18 ms | 709.40 ms | 213 µs | 0 failed | 9,035 µs | 1,141 µs | 351 µs |
| c1-t32-b1 | 2,715 tps | 0.32 ms | 6.68 ms | 7.76 ms | 20.94 ms | 39.88 ms | 740.28 ms | 213 µs | 0 failed | 8,668 µs | 1,144 µs | 347 µs |
| c4-t32-a5 | 2,221 tps | 0.12 ms | 2.07 ms | 5.63 ms | 37.26 ms | 120.29 ms | 1,649.98 ms | 691 µs | 0 failed | 9,146 µs | 852 µs | 913 µs |
| c4-t32-b5 | 3,679 tps | 0.10 ms | 1.79 ms | 4.12 ms | 20.18 ms | 54.93 ms | 1,104.24 ms | 527 µs | 0 failed | 4,211 µs | 833 µs | 863 µs |
| c4-t32-b6 | 2,846 tps | 0.11 ms | 1.82 ms | 4.52 ms | 21.87 ms | 111.74 ms | 1,075.86 ms | 592 µs | 0 failed | 6,433 µs | 870 µs | 935 µs |
| c4-t32-a6 | 3,221 tps | 0.12 ms | 1.80 ms | 4.13 ms | 21.80 ms | 61.75 ms | 591.94 ms | 513 µs | 0 failed | 5,816 µs | 789 µs | 745 µs |
| c4-t32-a7 | 2,252 tps | 0.12 ms | 2.16 ms | 5.72 ms | 32.53 ms | 135.75 ms | 1,458.17 ms | 365 µs | 0 failed | 11,533 µs | 670 µs | 458 µs |
| c4-t32-b7 | 3,788 tps | 0.11 ms | 1.75 ms | 3.63 ms | 19.73 ms | 52.92 ms | 590.34 ms | 342 µs | 0 failed | 5,735 µs | 692 µs | 483 µs |
| c4-t32-b8 | 3,323 tps | 0.10 ms | 1.73 ms | 4.12 ms | 20.22 ms | 42.54 ms | 680.76 ms | 351 µs | 0 failed | 6,834 µs | 707 µs | 500 µs |
| c4-t32-a8 | 3,588 tps | 0.11 ms | 1.76 ms | 3.89 ms | 19.89 ms | 48.99 ms | 649.10 ms | 345 µs | 0 failed | 6,163 µs | 699 µs | 497 µs |

## The pairs and H9 (pairs2.py)

| pair | ran first | server CPU an operation, A -> B' | B' less A | flush wait-out a commit, A; B' | rate | p50 | p99 | `commit.wal_flush` an operation |
|---|---|---|---|---|---|---|---|---|
| 4 cores, pair 1 | A | 449.8 -> 411.0 µs | -38.8 µs (-8.6 %) | 109.3; 79.5 µs | 3,037 -> 3,362 tps (+10.7 %) | 4.54 -> 4.01 ms | 64.72 -> 68.84 ms | 6,751 -> 6,232 µs (-7.7 %) |
| 4 cores, pair 2 | B-prime | 538.8 -> 517.2 µs | -21.6 µs (-4.0 %) | 225.3; 191.2 µs | 2,915 -> 3,322 tps (+14.0 %) | 4.53 -> 4.12 ms | 91.94 -> 65.72 ms | 6,754 -> 5,483 µs (-18.8 %) |
| 4 cores, pair 3 | A | 450.7 -> 457.0 µs | +6.4 µs (+1.4 %) | 93.9; 132.0 µs | 2,798 -> 3,511 tps (+25.5 %) | 4.42 -> 3.98 ms | 77.64 -> 57.74 ms | 7,738 -> 5,312 µs (-31.4 %) |
| 4 cores, pair 4 | B-prime | 386.3 -> 537.1 µs | +150.8 µs (+39.0 %) | 47.1; 212.2 µs | 3,512 -> 3,127 tps (-10.9 %) | 3.92 -> 4.17 ms | 47.72 -> 54.92 ms | 5,997 -> 5,868 µs (-2.2 %) |
| 4 cores, pair 5 | A | 691.0 -> 526.8 µs | -164.2 µs (-23.8 %) | 375.5; 179.0 µs | 2,221 -> 3,679 tps (+65.7 %) | 5.63 -> 4.12 ms | 120.29 -> 54.93 ms | 9,146 -> 4,211 µs (-54.0 %) |
| 4 cores, pair 6 | B-prime | 513.4 -> 591.6 µs | +78.2 µs (+15.2 %) | 178.8; 292.5 µs | 3,221 -> 2,846 tps (-11.6 %) | 4.13 -> 4.52 ms | 61.75 -> 111.74 ms | 5,816 -> 6,433 µs (+10.6 %) |
| 4 cores, pair 7 | A | 365.2 -> 342.2 µs | -23.0 µs (-6.3 %) | 0.8; 1.0 µs | 2,252 -> 3,788 tps (+68.2 %) | 5.72 -> 3.63 ms | 135.75 -> 52.92 ms | 11,533 -> 5,735 µs (-50.3 %) |
| 4 cores, pair 8 | B-prime | 344.8 -> 351.3 µs | +6.5 µs (+1.9 %) | 0.9; 0.7 µs | 3,588 -> 3,323 tps (-7.4 %) | 3.89 -> 4.12 ms | 48.99 -> 42.54 ms | 6,163 -> 6,834 µs (+10.9 %) |
| 1 core, pair 1 | A | 213.3 -> 212.8 µs | -0.5 µs (-0.2 %) | 0.0; 0.0 µs | 2,635 -> 2,715 tps (+3.0 %) | 7.81 -> 7.76 ms | 40.18 -> 39.88 ms | 9,035 -> 8,668 µs (-4.1 %) |
| 1 core, pair 2 | | not run, or a cell of it has no result | | | | | | |

- **4 cores, the 8 pairs, server CPU an operation**: A 450, 539, 451, 386, 691, 513, 365, 345 µs (mean 467.5, median 450.2, its runs span 100.4 %); B' 411, 517, 457, 537, 527, 592, 342, 351 µs (mean 466.8, median 487.1, 72.9 %); B' over A -0.2 % on the means and +8.2 % on the medians.
- **4 cores, rate (rules nothing)**: A mean 2,943 tps, B' 3,370 (+14.5 %); A's runs span 61.6 %, B''s 33.1 %.
- **4 cores, H9 (i)**, all 8 pairs: B' less A -38.8, -21.6, +6.4, +150.8, -164.2, +78.2, -23.0, +6.5 µs; mean -0.7 µs (-0.2 % of A's mean); the paired 95 % interval (Student's t, 7 degrees of freedom) is -77.1 to +75.7 µs, -16.5 to +16.2 % of A's mean: it **holds 0**.
- **4 cores, H9 (ii)**, the 2 pairs with no flush wait-out over 5 µs a commit (left out: pair 1, 2, 3, 4, 5, 6): B' less A -23.0, +6.5 µs; mean -8.2 µs (-1.8 % of A's mean); the paired 95 % interval (Student's t, 1 degrees of freedom) is -195.5 to +179.0 µs, -41.8 to +38.3 % of A's mean: it **holds 0**.
- **4 cores, H9 (iii)**: B' is above A in 4 of 8 pairs; a one-sided sign test gives 63.7 %, **not under 5 %**.
- **4 cores, H9**: **not refuted - no regression is measured** (0 of its 3 clauses met).
- **1 core**: 1 of 2 pairs ran; the rule needs both and has no reading. Pair 1: A 213.3, B' 212.8 µs (-0.2 %).

## The flush wait-out beside the CPU (covar.py; written after the cells were read)

| cell | binary | flush wait-out a commit | server CPU an operation | the model's residual | rate | a device write, mean |
|---|---|---|---|---|---|---|
| c4-t32-a1 | A | 109.3 µs | 449.8 µs | -0.3 µs | 3,037 tps | 10 µs |
| c4-t32-b1 | B-prime | 79.5 µs | 411.0 µs | -5.9 µs | 3,362 tps | 6 µs |
| c4-t32-b2 | B-prime | 191.2 µs | 517.2 µs | +1.7 µs | 3,322 tps | 14 µs |
| c4-t32-a2 | A | 225.3 µs | 538.8 µs | -13.8 µs | 2,915 tps | 15 µs |
| c4-t32-a3 | A | 93.9 µs | 450.7 µs | +14.1 µs | 2,798 tps | 7 µs |
| c4-t32-b3 | B-prime | 132.0 µs | 457.0 µs | -6.2 µs | 3,511 tps | 11 µs |
| c4-t32-b4 | B-prime | 212.2 µs | 537.1 µs | +3.0 µs | 3,127 tps | 17 µs |
| c4-t32-a4 | A | 47.1 µs | 386.3 µs | -9.0 µs | 3,512 tps | 4 µs |
| c4-t32-a5 | A | 375.5 µs | 691.0 µs | +5.8 µs | 2,221 tps | 24 µs |
| c4-t32-b5 | B-prime | 179.0 µs | 526.8 µs | +22.0 µs | 3,679 tps | 16 µs |
| c4-t32-b6 | B-prime | 292.5 µs | 591.6 µs | -13.3 µs | 2,846 tps | 22 µs |
| c4-t32-a6 | A | 178.8 µs | 513.4 µs | +1.9 µs | 3,221 tps | 14 µs |
| c4-t32-a7 | A | 0.8 µs | 365.2 µs | +10.8 µs | 2,252 tps | 1 µs |
| c4-t32-b7 | B-prime | 1.0 µs | 342.2 µs | -5.3 µs | 3,788 tps | 1 µs |
| c4-t32-b8 | B-prime | 0.7 µs | 351.3 µs | +4.0 µs | 3,323 tps | 1 µs |
| c4-t32-a8 | A | 0.9 µs | 344.8 µs | -9.6 µs | 3,588 tps | 1 µs |

- **The model over the 16 cells at 4 cores** (written after they were read; it rules nothing): server CPU an operation = 353.6 µs + 0.88 x the flush wait-out a commit, -7.0 µs for B'. Standard errors 5.0 µs, 0.02 and 5.4 µs; the residuals' standard deviation is 10.8 µs on 13 degrees of freedom; the model holds 99.0 % of the cells' variance.
- **B' less A at one wait-out**: -7.0 µs, 95 % interval -18.6 to +4.7 µs (-5.3 to +1.3 % of the model's CPU at no wait-out).
- **What a wait-out costs**: 0.88 µs of server CPU an operation for each µs a commit's flushes were waited out (95 % interval 0.83 to 0.94).
- **The 4 cells with a wait-out of 5 µs a commit or under**: c4-t32-a7 365.2 µs at 2,252 tps; c4-t32-b7 342.2 µs at 3,788 tps; c4-t32-b8 351.3 µs at 3,323 tps; c4-t32-a8 344.8 µs at 3,588 tps.
- **The same term on fewer cells**: without c4-t32-a5, the cell with the largest wait-out -5.6 µs (-18.3 to +7.2; the first A/B's +11.3 µs is outside); over the 12 cells with a wait-out above 5 µs a commit only -6.5 µs (-22.0 to +8.9; the first A/B's +11.3 µs is outside); with both cuts -3.7 µs (-21.8 to +14.3; the first A/B's +11.3 µs is inside).
- **Leaving out one cell at a time**, the term runs from -10.1 to -4.8 µs.
- **A slope of its own for B'** (the model with an arm x wait-out term): -0.006 µs a µs, 95 % interval -0.121 to +0.109; no difference of slope is visible.
- **The wait-out by binary** (it is measured after the binary is chosen, so a binary could move it): mean 128.9 µs a commit in A's 8 cells, 136.0 in B''s 8.

## The spans and the device's syncs (gcsumm.py)

| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3037 | 0.09 | 1.76 | 4.54 | 21.47 | 64.72 | 1098.64 | 450 | 0 | 5/5 | 3.3 % | 28 | rc 0 55s |
| c4-t32-b1 | 3362 | 0.10 | 1.74 | 4.01 | 20.58 | 68.84 | 701.20 | 411 | 0 | 5/5 | 3.6 % | 28 | rc 0 59s |
| c4-t32-b2 | 3322 | 0.10 | 1.77 | 4.12 | 21.49 | 65.72 | 716.65 | 517 | 0 | 5/5 | 3.7 % | 28 | rc 0 58s |
| c4-t32-a2 | 2915 | 0.11 | 1.86 | 4.53 | 21.84 | 91.94 | 1562.04 | 539 | 0 | 5/5 | 3.2 % | 28 | rc 0 59s |
| c4-t32-a3 | 2798 | 0.10 | 1.84 | 4.42 | 27.33 | 77.64 | 1363.06 | 451 | 0 | 5/5 | 3.2 % | 28 | rc 0 59s |
| c4-t32-b3 | 3511 | 0.07 | 1.76 | 3.98 | 20.98 | 57.74 | 659.62 | 457 | 0 | 5/5 | 3.9 % | 28 | rc 0 59s |
| c4-t32-b4 | 3127 | 0.09 | 1.75 | 4.17 | 22.40 | 54.92 | 688.51 | 537 | 0 | 5/5 | 3.5 % | 28 | rc 0 59s |
| c4-t32-a4 | 3512 | 0.11 | 1.79 | 3.92 | 20.84 | 47.72 | 654.29 | 386 | 0 | 5/5 | 3.9 % | 28 | rc 0 59s |
| c1-t32-a1 | 2635 | 0.41 | 6.66 | 7.81 | 21.10 | 40.18 | 709.40 | 213 | 0 | 5/5 | 2.7 % | 28 | rc 0 58s |
| c1-t32-b1 | 2715 | 0.32 | 6.68 | 7.76 | 20.94 | 39.88 | 740.28 | 213 | 0 | 5/5 | 2.8 % | 28 | rc 0 62s |
| c4-t32-a5 | 2221 | 0.12 | 2.07 | 5.63 | 37.26 | 120.29 | 1649.98 | 691 | 0 | 5/5 | 2.5 % | 28 | rc 0 63s |
| c4-t32-b5 | 3679 | 0.10 | 1.79 | 4.12 | 20.18 | 54.93 | 1104.24 | 527 | 0 | 5/5 | 4.1 % | 28 | rc 0 57s |
| c4-t32-b6 | 2846 | 0.11 | 1.82 | 4.52 | 21.87 | 111.74 | 1075.86 | 592 | 0 | 5/5 | 3.1 % | 28 | rc 0 56s |
| c4-t32-a6 | 3221 | 0.12 | 1.80 | 4.13 | 21.80 | 61.75 | 591.94 | 513 | 0 | 5/5 | 3.5 % | 28 | rc 0 58s |
| c4-t32-a7 | 2252 | 0.12 | 2.16 | 5.72 | 32.53 | 135.75 | 1458.17 | 365 | 0 | 5/5 | 2.6 % | 28 | rc 0 64s |
| c4-t32-b7 | 3788 | 0.11 | 1.75 | 3.63 | 19.73 | 52.92 | 590.34 | 342 | 0 | 5/5 | 4.1 % | 28 | rc 0 60s |
| c4-t32-b8 | 3323 | 0.10 | 1.73 | 4.12 | 20.22 | 42.54 | 680.76 | 351 | 0 | 5/5 | 3.7 % | 28 | rc 0 59s |
| c4-t32-a8 | 3588 | 0.11 | 1.76 | 3.89 | 19.89 | 48.99 | 649.10 | 345 | 0 | 5/5 | 3.9 % | 28 | rc 0 59s |

| cell | parked commits/s | booked: wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | unattributed: commits, wait us a commit, share of the time | written before drain | roll overlapped: commits, time | commits a releasing sync |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 2841 | 7132 | 10 (0.1 %) | 57 (0.8 %) | 4194 (58.8 %) | 2793 (39.2 %) | 77 (1.1 %) | 0 %, 0, 0.0 % | 29 % | 0 %, 0 % | 1.68 |
| c4-t32-b1 | 3141 | 6509 | 9 (0.1 %) | 34 (0.5 %) | 4473 (68.7 %) | 1901 (29.2 %) | 92 (1.4 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 1 % | 1.80 |
| c4-t32-b2 | 3086 | 5881 | 10 (0.2 %) | 76 (1.3 %) | 3690 (62.7 %) | 2024 (34.4 %) | 81 (1.4 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 0 % | 1.70 |
| c4-t32-a2 | 2736 | 7134 | 9 (0.1 %) | 91 (1.3 %) | 3978 (55.8 %) | 2964 (41.5 %) | 92 (1.3 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 0 % | 1.88 |
| c4-t32-a3 | 2728 | 7367 | 9 (0.1 %) | 45 (0.6 %) | 4785 (65.0 %) | 2443 (33.2 %) | 85 (1.2 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 1 % | 1.83 |
| c4-t32-b3 | 3409 | 5273 | 10 (0.2 %) | 76 (1.4 %) | 3342 (63.4 %) | 1777 (33.7 %) | 68 (1.3 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 0 % | 1.70 |
| c4-t32-b4 | 3011 | 5967 | 11 (0.2 %) | 106 (1.8 %) | 3803 (63.7 %) | 1971 (33.0 %) | 77 (1.3 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 0 % | 1.67 |
| c4-t32-a4 | 3348 | 6277 | 9 (0.1 %) | 18 (0.3 %) | 4145 (66.0 %) | 2036 (32.4 %) | 69 (1.1 %) | 0 %, 0, 0.0 % | 30 % | 0 %, 0 % | 1.79 |
| c1-t32-a1 | 2664 | 8920 | 22 (0.3 %) | 1 (0.0 %) | 3683 (41.3 %) | 5136 (57.6 %) | 78 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.07 |
| c1-t32-b1 | 2690 | 8680 | 23 (0.3 %) | 1 (0.0 %) | 3817 (44.0 %) | 4763 (54.9 %) | 77 (0.9 %) | 0 %, 0, 0.0 % | 2 % | 0 %, 0 % | 14.03 |
| c4-t32-a5 | 2125 | 9248 | 10 (0.1 %) | 109 (1.2 %) | 5750 (62.2 %) | 3289 (35.6 %) | 89 (1.0 %) | 0 %, 0, 0.0 % | 29 % | 0 %, 0 % | 1.83 |
| c4-t32-b5 | 3533 | 4482 | 11 (0.3 %) | 108 (2.4 %) | 2725 (60.8 %) | 1569 (35.0 %) | 68 (1.5 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.55 |
| c4-t32-b6 | 2571 | 7063 | 10 (0.1 %) | 127 (1.8 %) | 3913 (55.4 %) | 2937 (41.6 %) | 76 (1.1 %) | 0 %, 0, 0.0 % | 29 % | 0 %, 0 % | 1.71 |
| c4-t32-a6 | 3090 | 5921 | 10 (0.2 %) | 94 (1.6 %) | 3440 (58.1 %) | 2303 (38.9 %) | 73 (1.2 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 1 % | 1.72 |
| c4-t32-a7 | 2235 | 11455 | 8 (0.1 %) | 1 (0.0 %) | 5742 (50.1 %) | 5633 (49.2 %) | 70 (0.6 %) | 0 %, 0, 0.0 % | 29 % | 0 %, 0 % | 2.17 |
| c4-t32-b7 | 3660 | 5867 | 8 (0.1 %) | 1 (0.0 %) | 3992 (68.1 %) | 1797 (30.6 %) | 68 (1.2 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.86 |
| c4-t32-b8 | 3215 | 6991 | 9 (0.1 %) | 1 (0.0 %) | 4294 (61.4 %) | 2604 (37.2 %) | 83 (1.2 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 1 % | 1.83 |
| c4-t32-a8 | 3448 | 6357 | 8 (0.1 %) | 1 (0.0 %) | 3757 (59.1 %) | 2525 (39.7 %) | 66 (1.0 %) | 0 %, 0, 0.0 % | 31 % | 0 %, 0 % | 1.87 |

| cell | commits counted | waited through 1 sync | 2 | 3 | 4 | 5 or more |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 76587 | 8 % | 84 % | 8 % | 0 % | 0 % |
| c4-t32-b1 | 84765 | 7 % | 89 % | 4 % | 0 % | 0 % |
| c4-t32-b2 | 83238 | 8 % | 86 % | 6 % | 0 % | 0 % |
| c4-t32-a2 | 73842 | 7 % | 88 % | 5 % | 0 % | 0 % |
| c4-t32-a3 | 73595 | 7 % | 88 % | 5 % | 0 % | 0 % |
| c4-t32-b3 | 91935 | 7 % | 86 % | 7 % | 0 % | 0 % |
| c4-t32-b4 | 81180 | 7 % | 85 % | 8 % | 0 % | 0 % |
| c4-t32-a4 | 90347 | 7 % | 89 % | 4 % | 0 % | 0 % |
| c1-t32-a1 | 71934 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c1-t32-b1 | 72639 | 6 % | 94 % | 0 % | 0 % | 0 % |
| c4-t32-a5 | 58395 | 7 % | 87 % | 6 % | 0 % | 0 % |
| c4-t32-b5 | 95232 | 7 % | 83 % | 10 % | 0 % | 0 % |
| c4-t32-b6 | 69307 | 7 % | 85 % | 8 % | 0 % | 0 % |
| c4-t32-a6 | 83324 | 7 % | 85 % | 8 % | 0 % | 0 % |
| c4-t32-a7 | 60350 | 7 % | 91 % | 2 % | 0 % | 0 % |
| c4-t32-b7 | 98821 | 7 % | 91 % | 3 % | 0 % | 0 % |
| c4-t32-b8 | 86819 | 8 % | 89 % | 3 % | 0 % | 0 % |
| c4-t32-a8 | 93100 | 8 % | 90 % | 3 % | 0 % | 0 % |

| cell | device syncs/s | a sync us (mean; longest in the window, at least) | device writes/s | a write us (mean; longest in the window, at least) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum in the window, longest since the server's start) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 1407 | 686; 524288 | 14697 | 10; 32768 | 1768 | 176 | 109.3 | 0.9 | 8 | 123654, 70433 | 6751, 819, 724 |
| c4-t32-b1 | 1334 | 718; 524288 | 17683 | 6; 8192 | 1491 | 168 | 79.5 | 4.9 | 9 | 229561, 127622 | 6232, 733, 586 |
| c4-t32-b2 | 1458 | 661; 524288 | 16103 | 14; 262144 | 1787 | 330 | 191.2 | 0.2 | 9 | 8312, 16363 | 5483, 834, 781 |
| c4-t32-a2 | 1057 | 923; 1048576 | 16088 | 15; 524288 | 1820 | 339 | 225.3 | 1.2 | 8 | 84850, 17238 | 6754, 805, 764 |
| c4-t32-a3 | 1159 | 814; 524288 | 15514 | 7; 262144 | 1414 | 181 | 93.9 | 0.6 | 8 | 524437, 453467 | 7738, 825, 667 |
| c4-t32-b3 | 1564 | 619; 524288 | 17929 | 11; 8192 | 2209 | 204 | 132.0 | 0.5 | 9 | 25726, 15274 | 5312, 778, 708 |
| c4-t32-b4 | 1430 | 678; 524288 | 15291 | 17; 262144 | 2116 | 302 | 212.2 | 1.3 | 9 | 105792, 73881 | 5868, 821, 822 |
| c4-t32-a4 | 1374 | 706; 524288 | 18720 | 4; 32768 | 1755 | 90 | 47.1 | 1.2 | 9 | 47128, 20838 | 5997, 729, 564 |
| c1-t32-a1 | 191 | 5217; 524288 | 10487 | 1; 64 | 0 | 0 | 0.0 | 0.0 | 7 | 24269, 17235 | 9035, 1141, 351 |
| c1-t32-b1 | 194 | 5094; 524288 | 10528 | 1; 128 | 0 | 0 | 0.0 | 0.0 | 7 | 28956, 13928 | 8668, 1144, 347 |
| c4-t32-a5 | 925 | 1060; 1048576 | 12167 | 24; 1048576 | 1465 | 545 | 375.5 | 0.6 | 6 | 20567, 19675 | 9146, 852, 913 |
| c4-t32-b5 | 1784 | 544; 1048576 | 16747 | 16; 65536 | 2390 | 265 | 179.0 | 0.4 | 10 | 39292, 23634 | 4211, 833, 863 |
| c4-t32-b6 | 1182 | 823; 1048576 | 13910 | 22; 131072 | 2058 | 365 | 292.5 | 0.6 | 8 | 22976, 13117 | 6433, 870, 935 |
| c4-t32-a6 | 1401 | 694; 524288 | 16008 | 14; 262144 | 2115 | 261 | 178.8 | 2.9 | 9 | 160571, 83829 | 5816, 789, 745 |
| c4-t32-a7 | 768 | 1271; 1048576 | 14733 | 1; 1024 | 974 | 2 | 0.8 | 0.5 | 7 | 25397, 15457 | 11533, 670, 458 |
| c4-t32-b7 | 1423 | 680; 524288 | 21332 | 1; 1024 | 1320 | 3 | 1.0 | 1.7 | 10 | 87009, 38411 | 5735, 692, 483 |
| c4-t32-b8 | 1351 | 716; 524288 | 18128 | 1; 1024 | 1119 | 2 | 0.7 | 3.2 | 9 | 132319, 125531 | 6834, 707, 500 |
| c4-t32-a8 | 1361 | 708; 524288 | 20259 | 1; 1024 | 1293 | 2 | 0.9 | 0.5 | 10 | 47444, 16699 | 6163, 699, 497 |

Each span's commits and time by regime (a bucket's time estimated at 1.44 times its lower bound, scaled to the span's total):

| cell | span | under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a1 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a1 | w2_flush | 99 % of n, 19 % of time | 1 % of n, 24 % of time | 0 % of n, 57 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a1 | w3_sync_wait | 63 % of n, 1 % of time | 10 % of n, 6 % of time | 25 % of n, 67 % of time | 2 % of n, 19 % of time | 0 % of n, 6 % of time |
| c4-t32-a1 | w4_sync | 91 % of n, 6 % of time | 4 % of n, 3 % of time | 3 % of n, 12 % of time | 1 % of n, 18 % of time | 0 % of n, 61 % of time |
| c4-t32-a1 | w5_resume | 99 % of n, 73 % of time | 1 % of n, 8 % of time | 0 % of n, 2 % of time | 0 % of n, 17 % of time | 0 % of n, 0 % of time |
| c4-t32-a1 | device_sync | 95 % of n, 23 % of time | 2 % of n, 6 % of time | 2 % of n, 37 % of time | 0 % of n, 16 % of time | 0 % of n, 18 % of time |
| c4-t32-b1 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b1 | w2_flush | 100 % of n, 11 % of time | 0 % of n, 20 % of time | 0 % of n, 67 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time |
| c4-t32-b1 | w3_sync_wait | 61 % of n, 1 % of time | 13 % of n, 5 % of time | 25 % of n, 63 % of time | 1 % of n, 13 % of time | 0 % of n, 17 % of time |
| c4-t32-b1 | w4_sync | 89 % of n, 9 % of time | 7 % of n, 8 % of time | 3 % of n, 15 % of time | 1 % of n, 24 % of time | 0 % of n, 44 % of time |
| c4-t32-b1 | w5_resume | 99 % of n, 69 % of time | 1 % of n, 6 % of time | 0 % of n, 2 % of time | 0 % of n, 23 % of time | 0 % of n, 0 % of time |
| c4-t32-b1 | device_sync | 94 % of n, 22 % of time | 3 % of n, 8 % of time | 2 % of n, 37 % of time | 0 % of n, 15 % of time | 0 % of n, 17 % of time |
| c4-t32-b2 | w1_drain | 100 % of n, 94 % of time | 0 % of n, 2 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b2 | w2_flush | 99 % of n, 9 % of time | 1 % of n, 18 % of time | 0 % of n, 69 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time |
| c4-t32-b2 | w3_sync_wait | 64 % of n, 2 % of time | 12 % of n, 6 % of time | 24 % of n, 77 % of time | 1 % of n, 9 % of time | 0 % of n, 7 % of time |
| c4-t32-b2 | w4_sync | 90 % of n, 8 % of time | 6 % of n, 5 % of time | 2 % of n, 13 % of time | 1 % of n, 17 % of time | 0 % of n, 58 % of time |
| c4-t32-b2 | w5_resume | 99 % of n, 74 % of time | 1 % of n, 10 % of time | 0 % of n, 12 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time |
| c4-t32-b2 | device_sync | 95 % of n, 24 % of time | 3 % of n, 8 % of time | 2 % of n, 37 % of time | 0 % of n, 13 % of time | 0 % of n, 18 % of time |
| c4-t32-a2 | w1_drain | 100 % of n, 93 % of time | 0 % of n, 2 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a2 | w2_flush | 99 % of n, 7 % of time | 1 % of n, 16 % of time | 1 % of n, 62 % of time | 0 % of n, 15 % of time | 0 % of n, 0 % of time |
| c4-t32-a2 | w3_sync_wait | 57 % of n, 1 % of time | 18 % of n, 9 % of time | 24 % of n, 72 % of time | 1 % of n, 15 % of time | 0 % of n, 3 % of time |
| c4-t32-a2 | w4_sync | 83 % of n, 5 % of time | 13 % of n, 8 % of time | 2 % of n, 9 % of time | 1 % of n, 16 % of time | 0 % of n, 62 % of time |
| c4-t32-a2 | w5_resume | 99 % of n, 63 % of time | 1 % of n, 14 % of time | 0 % of n, 10 % of time | 0 % of n, 12 % of time | 0 % of n, 0 % of time |
| c4-t32-a2 | device_sync | 91 % of n, 17 % of time | 6 % of n, 11 % of time | 3 % of n, 33 % of time | 0 % of n, 20 % of time | 0 % of n, 18 % of time |
| c4-t32-a3 | w1_drain | 100 % of n, 98 % of time | 0 % of n, 1 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a3 | w2_flush | 99 % of n, 13 % of time | 1 % of n, 23 % of time | 0 % of n, 62 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-a3 | w3_sync_wait | 58 % of n, 1 % of time | 13 % of n, 5 % of time | 26 % of n, 66 % of time | 2 % of n, 20 % of time | 0 % of n, 8 % of time |
| c4-t32-a3 | w4_sync | 89 % of n, 7 % of time | 6 % of n, 5 % of time | 3 % of n, 15 % of time | 1 % of n, 20 % of time | 0 % of n, 54 % of time |
| c4-t32-a3 | w5_resume | 99 % of n, 69 % of time | 1 % of n, 7 % of time | 0 % of n, 4 % of time | 0 % of n, 14 % of time | 0 % of n, 6 % of time |
| c4-t32-a3 | device_sync | 93 % of n, 20 % of time | 4 % of n, 9 % of time | 2 % of n, 35 % of time | 0 % of n, 18 % of time | 0 % of n, 18 % of time |
| c4-t32-b3 | w1_drain | 100 % of n, 96 % of time | 0 % of n, 2 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b3 | w2_flush | 99 % of n, 12 % of time | 1 % of n, 15 % of time | 1 % of n, 73 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b3 | w3_sync_wait | 65 % of n, 2 % of time | 18 % of n, 9 % of time | 16 % of n, 57 % of time | 1 % of n, 15 % of time | 0 % of n, 17 % of time |
| c4-t32-b3 | w4_sync | 90 % of n, 9 % of time | 7 % of n, 7 % of time | 2 % of n, 12 % of time | 1 % of n, 22 % of time | 0 % of n, 49 % of time |
| c4-t32-b3 | w5_resume | 99 % of n, 79 % of time | 1 % of n, 12 % of time | 0 % of n, 9 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-b3 | device_sync | 94 % of n, 25 % of time | 4 % of n, 12 % of time | 2 % of n, 32 % of time | 0 % of n, 13 % of time | 0 % of n, 17 % of time |
| c4-t32-b4 | w1_drain | 100 % of n, 91 % of time | 0 % of n, 3 % of time | 0 % of n, 6 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b4 | w2_flush | 99 % of n, 10 % of time | 1 % of n, 13 % of time | 1 % of n, 75 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time |
| c4-t32-b4 | w3_sync_wait | 66 % of n, 1 % of time | 14 % of n, 6 % of time | 19 % of n, 56 % of time | 2 % of n, 16 % of time | 0 % of n, 20 % of time |
| c4-t32-b4 | w4_sync | 91 % of n, 8 % of time | 6 % of n, 5 % of time | 3 % of n, 14 % of time | 1 % of n, 19 % of time | 0 % of n, 54 % of time |
| c4-t32-b4 | w5_resume | 99 % of n, 72 % of time | 1 % of n, 10 % of time | 0 % of n, 11 % of time | 0 % of n, 7 % of time | 0 % of n, 0 % of time |
| c4-t32-b4 | device_sync | 94 % of n, 23 % of time | 3 % of n, 8 % of time | 2 % of n, 34 % of time | 0 % of n, 15 % of time | 0 % of n, 20 % of time |
| c4-t32-a4 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a4 | w2_flush | 100 % of n, 43 % of time | 0 % of n, 31 % of time | 0 % of n, 26 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a4 | w3_sync_wait | 62 % of n, 1 % of time | 14 % of n, 5 % of time | 21 % of n, 60 % of time | 2 % of n, 18 % of time | 0 % of n, 15 % of time |
| c4-t32-a4 | w4_sync | 89 % of n, 8 % of time | 8 % of n, 6 % of time | 3 % of n, 13 % of time | 1 % of n, 19 % of time | 0 % of n, 53 % of time |
| c4-t32-a4 | w5_resume | 99 % of n, 84 % of time | 1 % of n, 14 % of time | 0 % of n, 0 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-a4 | device_sync | 93 % of n, 23 % of time | 5 % of n, 11 % of time | 2 % of n, 29 % of time | 0 % of n, 17 % of time | 0 % of n, 20 % of time |
| c1-t32-a1 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a1 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a1 | w3_sync_wait | 23 % of n, 1 % of time | 68 % of n, 36 % of time | 8 % of n, 24 % of time | 1 % of n, 10 % of time | 0 % of n, 29 % of time |
| c1-t32-a1 | w4_sync | 1 % of n, 0 % of time | 91 % of n, 56 % of time | 7 % of n, 16 % of time | 1 % of n, 8 % of time | 0 % of n, 20 % of time |
| c1-t32-a1 | w5_resume | 99 % of n, 75 % of time | 1 % of n, 16 % of time | 0 % of n, 9 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-a1 | device_sync | 1 % of n, 0 % of time | 91 % of n, 56 % of time | 7 % of n, 16 % of time | 1 % of n, 8 % of time | 0 % of n, 19 % of time |
| c1-t32-b1 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b1 | w2_flush | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c1-t32-b1 | w3_sync_wait | 23 % of n, 1 % of time | 68 % of n, 35 % of time | 8 % of n, 23 % of time | 1 % of n, 9 % of time | 0 % of n, 32 % of time |
| c1-t32-b1 | w4_sync | 1 % of n, 0 % of time | 91 % of n, 60 % of time | 7 % of n, 18 % of time | 1 % of n, 12 % of time | 0 % of n, 10 % of time |
| c1-t32-b1 | w5_resume | 99 % of n, 76 % of time | 1 % of n, 17 % of time | 0 % of n, 3 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time |
| c1-t32-b1 | device_sync | 2 % of n, 0 % of time | 91 % of n, 57 % of time | 7 % of n, 16 % of time | 1 % of n, 10 % of time | 0 % of n, 17 % of time |
| c4-t32-a5 | w1_drain | 100 % of n, 91 % of time | 0 % of n, 2 % of time | 0 % of n, 7 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a5 | w2_flush | 98 % of n, 7 % of time | 1 % of n, 24 % of time | 1 % of n, 62 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time |
| c4-t32-a5 | w3_sync_wait | 56 % of n, 1 % of time | 16 % of n, 7 % of time | 25 % of n, 48 % of time | 3 % of n, 20 % of time | 0 % of n, 24 % of time |
| c4-t32-a5 | w4_sync | 85 % of n, 5 % of time | 7 % of n, 5 % of time | 6 % of n, 20 % of time | 2 % of n, 26 % of time | 0 % of n, 44 % of time |
| c4-t32-a5 | w5_resume | 99 % of n, 60 % of time | 1 % of n, 10 % of time | 0 % of n, 17 % of time | 0 % of n, 14 % of time | 0 % of n, 0 % of time |
| c4-t32-a5 | device_sync | 93 % of n, 14 % of time | 3 % of n, 5 % of time | 3 % of n, 37 % of time | 1 % of n, 22 % of time | 0 % of n, 22 % of time |
| c4-t32-b5 | w1_drain | 100 % of n, 95 % of time | 0 % of n, 1 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b5 | w2_flush | 99 % of n, 14 % of time | 1 % of n, 9 % of time | 1 % of n, 76 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time |
| c4-t32-b5 | w3_sync_wait | 72 % of n, 2 % of time | 14 % of n, 12 % of time | 13 % of n, 53 % of time | 1 % of n, 12 % of time | 0 % of n, 21 % of time |
| c4-t32-b5 | w4_sync | 91 % of n, 10 % of time | 6 % of n, 6 % of time | 2 % of n, 16 % of time | 1 % of n, 18 % of time | 0 % of n, 50 % of time |
| c4-t32-b5 | w5_resume | 99 % of n, 76 % of time | 1 % of n, 10 % of time | 0 % of n, 14 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b5 | device_sync | 95 % of n, 28 % of time | 3 % of n, 9 % of time | 2 % of n, 37 % of time | 0 % of n, 8 % of time | 0 % of n, 17 % of time |
| c4-t32-b6 | w1_drain | 100 % of n, 92 % of time | 0 % of n, 2 % of time | 0 % of n, 6 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b6 | w2_flush | 98 % of n, 8 % of time | 1 % of n, 23 % of time | 1 % of n, 68 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-b6 | w3_sync_wait | 62 % of n, 1 % of time | 19 % of n, 11 % of time | 17 % of n, 47 % of time | 2 % of n, 20 % of time | 0 % of n, 21 % of time |
| c4-t32-b6 | w4_sync | 86 % of n, 5 % of time | 10 % of n, 7 % of time | 3 % of n, 10 % of time | 1 % of n, 25 % of time | 0 % of n, 53 % of time |
| c4-t32-b6 | w5_resume | 99 % of n, 70 % of time | 1 % of n, 17 % of time | 0 % of n, 13 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b6 | device_sync | 93 % of n, 18 % of time | 4 % of n, 9 % of time | 2 % of n, 34 % of time | 0 % of n, 18 % of time | 0 % of n, 21 % of time |
| c4-t32-a6 | w1_drain | 100 % of n, 93 % of time | 0 % of n, 2 % of time | 0 % of n, 5 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a6 | w2_flush | 99 % of n, 10 % of time | 0 % of n, 10 % of time | 1 % of n, 80 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time |
| c4-t32-a6 | w3_sync_wait | 64 % of n, 2 % of time | 16 % of n, 8 % of time | 19 % of n, 65 % of time | 1 % of n, 17 % of time | 0 % of n, 9 % of time |
| c4-t32-a6 | w4_sync | 90 % of n, 6 % of time | 7 % of n, 4 % of time | 3 % of n, 11 % of time | 1 % of n, 19 % of time | 0 % of n, 60 % of time |
| c4-t32-a6 | w5_resume | 99 % of n, 75 % of time | 1 % of n, 8 % of time | 0 % of n, 6 % of time | 0 % of n, 10 % of time | 0 % of n, 0 % of time |
| c4-t32-a6 | device_sync | 94 % of n, 22 % of time | 3 % of n, 8 % of time | 2 % of n, 34 % of time | 0 % of n, 14 % of time | 0 % of n, 21 % of time |
| c4-t32-a7 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a7 | w2_flush | 100 % of n, 93 % of time | 0 % of n, 7 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a7 | w3_sync_wait | 47 % of n, 1 % of time | 22 % of n, 11 % of time | 27 % of n, 52 % of time | 3 % of n, 25 % of time | 0 % of n, 11 % of time |
| c4-t32-a7 | w4_sync | 79 % of n, 3 % of time | 12 % of n, 5 % of time | 7 % of n, 13 % of time | 2 % of n, 22 % of time | 0 % of n, 58 % of time |
| c4-t32-a7 | w5_resume | 99 % of n, 79 % of time | 1 % of n, 11 % of time | 0 % of n, 2 % of time | 0 % of n, 8 % of time | 0 % of n, 0 % of time |
| c4-t32-a7 | device_sync | 91 % of n, 12 % of time | 4 % of n, 7 % of time | 4 % of n, 33 % of time | 1 % of n, 20 % of time | 0 % of n, 28 % of time |
| c4-t32-b7 | w1_drain | 100 % of n, 99 % of time | 0 % of n, 1 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b7 | w2_flush | 100 % of n, 96 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b7 | w3_sync_wait | 61 % of n, 2 % of time | 17 % of n, 6 % of time | 20 % of n, 59 % of time | 1 % of n, 18 % of time | 0 % of n, 16 % of time |
| c4-t32-b7 | w4_sync | 90 % of n, 9 % of time | 7 % of n, 6 % of time | 2 % of n, 13 % of time | 1 % of n, 23 % of time | 0 % of n, 49 % of time |
| c4-t32-b7 | w5_resume | 99 % of n, 80 % of time | 1 % of n, 10 % of time | 0 % of n, 5 % of time | 0 % of n, 4 % of time | 0 % of n, 0 % of time |
| c4-t32-b7 | device_sync | 93 % of n, 23 % of time | 5 % of n, 12 % of time | 2 % of n, 30 % of time | 0 % of n, 16 % of time | 0 % of n, 18 % of time |
| c4-t32-b8 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b8 | w2_flush | 100 % of n, 98 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-b8 | w3_sync_wait | 60 % of n, 1 % of time | 11 % of n, 5 % of time | 28 % of n, 77 % of time | 1 % of n, 13 % of time | 0 % of n, 4 % of time |
| c4-t32-b8 | w4_sync | 90 % of n, 6 % of time | 6 % of n, 4 % of time | 2 % of n, 10 % of time | 1 % of n, 16 % of time | 0 % of n, 65 % of time |
| c4-t32-b8 | w5_resume | 99 % of n, 74 % of time | 1 % of n, 7 % of time | 0 % of n, 0 % of time | 0 % of n, 20 % of time | 0 % of n, 0 % of time |
| c4-t32-b8 | device_sync | 95 % of n, 22 % of time | 3 % of n, 7 % of time | 2 % of n, 34 % of time | 0 % of n, 15 % of time | 0 % of n, 21 % of time |
| c4-t32-a8 | w1_drain | 100 % of n, 100 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a8 | w2_flush | 100 % of n, 97 % of time | 0 % of n, 3 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a8 | w3_sync_wait | 59 % of n, 2 % of time | 16 % of n, 7 % of time | 23 % of n, 73 % of time | 1 % of n, 14 % of time | 0 % of n, 3 % of time |
| c4-t32-a8 | w4_sync | 87 % of n, 6 % of time | 9 % of n, 6 % of time | 2 % of n, 9 % of time | 1 % of n, 21 % of time | 0 % of n, 57 % of time |
| c4-t32-a8 | w5_resume | 99 % of n, 88 % of time | 1 % of n, 10 % of time | 0 % of n, 2 % of time | 0 % of n, 0 % of time | 0 % of n, 0 % of time |
| c4-t32-a8 | device_sync | 93 % of n, 22 % of time | 5 % of n, 11 % of time | 2 % of n, 31 % of time | 0 % of n, 18 % of time | 0 % of n, 19 % of time |

| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 0 | 19504 | 6998 | 12 | 60 | 4072 | 2766 | 88 |
| c4-t32-a1 | 1 | 18530 | 7050 | 9 | 60 | 4248 | 2660 | 72 |
| c4-t32-a1 | 2 | 19628 | 7688 | 10 | 56 | 4595 | 2949 | 78 |
| c4-t32-a1 | 3 | 19044 | 6775 | 11 | 50 | 3853 | 2790 | 71 |
| c4-t32-b1 | 0 | 20976 | 6388 | 9 | 31 | 4272 | 1982 | 94 |
| c4-t32-b1 | 1 | 20784 | 6360 | 9 | 38 | 4343 | 1885 | 85 |
| c4-t32-b1 | 2 | 21323 | 6778 | 9 | 35 | 4803 | 1832 | 100 |
| c4-t32-b1 | 3 | 21730 | 6503 | 9 | 30 | 4470 | 1907 | 87 |
| c4-t32-b2 | 0 | 20363 | 5573 | 10 | 74 | 3431 | 1981 | 78 |
| c4-t32-b2 | 1 | 20968 | 6165 | 12 | 69 | 3821 | 2178 | 86 |
| c4-t32-b2 | 2 | 20424 | 5704 | 10 | 89 | 3540 | 1981 | 85 |
| c4-t32-b2 | 3 | 21567 | 6065 | 11 | 74 | 3950 | 1955 | 75 |
| c4-t32-a2 | 0 | 18412 | 7158 | 9 | 86 | 4001 | 2965 | 98 |
| c4-t32-a2 | 1 | 17780 | 6814 | 8 | 97 | 3751 | 2882 | 76 |
| c4-t32-a2 | 2 | 18832 | 7354 | 10 | 96 | 4073 | 3075 | 100 |
| c4-t32-a2 | 3 | 18864 | 7192 | 10 | 86 | 4077 | 2928 | 91 |
| c4-t32-a3 | 0 | 19673 | 8282 | 11 | 43 | 5437 | 2698 | 93 |
| c4-t32-a3 | 1 | 17358 | 6694 | 8 | 48 | 4319 | 2249 | 70 |
| c4-t32-a3 | 2 | 18210 | 7181 | 9 | 45 | 4615 | 2411 | 100 |
| c4-t32-a3 | 3 | 18420 | 7207 | 9 | 44 | 4696 | 2383 | 75 |
| c4-t32-b3 | 0 | 23155 | 5296 | 10 | 75 | 3343 | 1800 | 68 |
| c4-t32-b3 | 1 | 23537 | 5579 | 11 | 76 | 3527 | 1882 | 82 |
| c4-t32-b3 | 2 | 22314 | 5019 | 8 | 72 | 3187 | 1690 | 62 |
| c4-t32-b3 | 3 | 23057 | 5182 | 10 | 81 | 3303 | 1728 | 60 |
| c4-t32-b4 | 0 | 20372 | 6105 | 11 | 107 | 3886 | 2020 | 81 |
| c4-t32-b4 | 1 | 19804 | 5704 | 10 | 110 | 3536 | 1967 | 81 |
| c4-t32-b4 | 2 | 21285 | 6381 | 13 | 98 | 4142 | 2048 | 79 |
| c4-t32-b4 | 3 | 19831 | 5645 | 9 | 109 | 3620 | 1842 | 65 |
| c4-t32-a4 | 0 | 22812 | 6337 | 9 | 17 | 4234 | 2001 | 76 |
| c4-t32-a4 | 1 | 22705 | 6471 | 9 | 17 | 4324 | 2043 | 77 |
| c4-t32-a4 | 2 | 22874 | 6345 | 9 | 19 | 4145 | 2108 | 64 |
| c4-t32-a4 | 3 | 22017 | 5945 | 8 | 20 | 3867 | 1992 | 58 |
| c1-t32-a1 | 0 | 71934 | 8920 | 22 | 1 | 3683 | 5136 | 78 |
| c1-t32-b1 | 0 | 72639 | 8680 | 23 | 1 | 3817 | 4763 | 77 |
| c4-t32-a5 | 0 | 14782 | 9312 | 12 | 105 | 5726 | 3392 | 78 |
| c4-t32-a5 | 1 | 14333 | 9480 | 10 | 104 | 6021 | 3243 | 102 |
| c4-t32-a5 | 2 | 13681 | 8639 | 9 | 117 | 5479 | 2955 | 80 |
| c4-t32-a5 | 3 | 15662 | 9507 | 11 | 109 | 5763 | 3528 | 96 |
| c4-t32-b5 | 0 | 23092 | 4234 | 10 | 108 | 2581 | 1476 | 59 |
| c4-t32-b5 | 1 | 24202 | 4383 | 13 | 107 | 2566 | 1622 | 76 |
| c4-t32-b5 | 2 | 23673 | 4443 | 11 | 109 | 2753 | 1502 | 68 |
| c4-t32-b5 | 3 | 24445 | 4850 | 12 | 110 | 2993 | 1668 | 68 |
| c4-t32-b6 | 0 | 17898 | 7160 | 12 | 126 | 4031 | 2909 | 81 |
| c4-t32-b6 | 1 | 18278 | 7950 | 12 | 125 | 4544 | 3178 | 91 |
| c4-t32-b6 | 2 | 16658 | 6705 | 8 | 125 | 3551 | 2955 | 66 |
| c4-t32-b6 | 3 | 16589 | 6340 | 9 | 132 | 3452 | 2683 | 64 |
| c4-t32-a6 | 0 | 21504 | 5969 | 11 | 90 | 3449 | 2346 | 73 |
| c4-t32-a6 | 1 | 19935 | 5636 | 9 | 105 | 3117 | 2332 | 72 |
| c4-t32-a6 | 2 | 21528 | 6493 | 11 | 83 | 3926 | 2397 | 78 |
| c4-t32-a6 | 3 | 20478 | 5546 | 10 | 99 | 3236 | 2132 | 68 |
| c4-t32-a7 | 0 | 14900 | 11642 | 7 | 1 | 5831 | 5725 | 78 |
| c4-t32-a7 | 1 | 15018 | 11178 | 8 | 1 | 5599 | 5482 | 87 |
| c4-t32-a7 | 2 | 15173 | 11176 | 8 | 1 | 5725 | 5381 | 61 |
| c4-t32-a7 | 3 | 15263 | 11821 | 8 | 1 | 5814 | 5943 | 55 |
| c4-t32-b7 | 0 | 24437 | 6015 | 8 | 1 | 4076 | 1844 | 85 |
| c4-t32-b7 | 1 | 24802 | 5864 | 8 | 1 | 4042 | 1751 | 61 |
| c4-t32-b7 | 2 | 24752 | 5834 | 8 | 1 | 3978 | 1783 | 64 |
| c4-t32-b7 | 3 | 24841 | 5756 | 8 | 1 | 3874 | 1810 | 63 |
| c4-t32-b8 | 0 | 20755 | 6640 | 8 | 1 | 4085 | 2464 | 82 |
| c4-t32-b8 | 1 | 21383 | 7148 | 9 | 1 | 4388 | 2660 | 89 |
| c4-t32-b8 | 2 | 21196 | 6782 | 9 | 1 | 4135 | 2566 | 71 |
| c4-t32-b8 | 3 | 23491 | 7346 | 10 | 1 | 4537 | 2710 | 88 |
| c4-t32-a8 | 0 | 22114 | 6009 | 7 | 1 | 3474 | 2460 | 67 |
| c4-t32-a8 | 1 | 22518 | 5887 | 8 | 1 | 3477 | 2338 | 62 |
| c4-t32-a8 | 2 | 23770 | 6502 | 8 | 1 | 3856 | 2571 | 66 |
| c4-t32-a8 | 3 | 24711 | 6955 | 9 | 1 | 4169 | 2707 | 69 |

| cell | seconds | slow seconds (under 1,000 syncs) | their commits | their share of each span's time: w1, w2, w3, w4, w5 | syncs/s min, median, max |
|---|---|---|---|---|---|
| c4-t32-a1 | 27 | 11 | 21 % | 15 %, 13 %, 49 %, 68 %, 37 % | 46, 1438, 3699 |
| c4-t32-b1 | 27 | 7 | 11 % | 10 %, 35 %, 20 %, 45 %, 40 % | 210, 1364, 2451 |
| c4-t32-b2 | 27 | 10 | 17 % | 22 %, 74 %, 29 %, 58 %, 30 % | 119, 1716, 3281 |
| c4-t32-a2 | 27 | 15 | 33 % | 31 %, 83 %, 46 %, 77 %, 51 % | 20, 965, 2738 |
| c4-t32-a3 | 27 | 13 | 22 % | 20 %, 46 %, 49 %, 62 %, 46 % | 0, 1356, 2568 |
| c4-t32-b3 | 27 | 9 | 15 % | 14 %, 37 %, 39 %, 52 %, 25 % | 173, 1916, 3104 |
| c4-t32-b4 | 27 | 11 | 21 % | 19 %, 28 %, 49 %, 55 %, 36 % | 199, 1590, 3263 |
| c4-t32-a4 | 27 | 7 | 11 % | 9 %, 13 %, 34 %, 39 %, 16 % | 83, 1379, 2496 |
| c1-t32-a1 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 52, 206, 273 |
| c1-t32-b1 | 27 | 27 | 100 % | 100 %, 100 %, 100 %, 100 %, 100 % | 100, 191, 287 |
| c4-t32-a5 | 27 | 17 | 30 % | 31 %, 83 %, 66 %, 77 %, 56 % | 0, 608, 3005 |
| c4-t32-b5 | 27 | 5 | 8 % | 6 %, 10 %, 32 %, 20 %, 13 % | 139, 1811, 2773 |
| c4-t32-b6 | 27 | 13 | 19 % | 19 %, 37 %, 46 %, 44 %, 34 % | 9, 1023, 2971 |
| c4-t32-a6 | 27 | 7 | 12 % | 11 %, 9 %, 32 %, 49 %, 15 % | 154, 1473, 2714 |
| c4-t32-a7 | 27 | 19 | 39 % | 25 %, 31 %, 67 %, 91 %, 54 % | 0, 223, 2588 |
| c4-t32-b7 | 27 | 9 | 14 % | 13 %, 14 %, 33 %, 68 %, 30 % | 64, 1557, 2888 |
| c4-t32-b8 | 27 | 8 | 17 % | 13 %, 14 %, 30 %, 49 %, 38 % | 125, 1543, 2144 |
| c4-t32-a8 | 27 | 9 | 18 % | 14 %, 15 %, 32 %, 52 %, 23 % | 62, 1393, 2903 |

| cell | seconds of | seconds | commits/s | device syncs/s | a sync us | syncers' time over wall time | commits a releasing sync | wait us a commit | w1 | w2 | w3 | w4 | w5 | w3 over w4 | w3 + w4 over a sync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 1,000 syncs and over | 16 | 3774 | 2052 | 452 | 93 % | 1.54 | 3979 | 11 | 63 | 2708 | 1136 | 62 | 2.38 | 8.5 |
| c4-t32-a1 | under 1,000 syncs | 11 | 1483 | 469 | 2174 | 102 % | 2.51 | 18802 | 7 | 34 | 9697 | 8930 | 134 | 1.09 | 8.6 |
| c4-t32-b1 | 1,000 syncs and over | 20 | 3783 | 1669 | 580 | 97 % | 1.74 | 5253 | 9 | 24 | 3993 | 1165 | 62 | 3.43 | 8.9 |
| c4-t32-b1 | under 1,000 syncs | 7 | 1307 | 378 | 2460 | 93 % | 2.49 | 16889 | 8 | 110 | 8447 | 7987 | 337 | 1.06 | 6.7 |
| c4-t32-b2 | 1,000 syncs and over | 17 | 4070 | 1934 | 487 | 94 % | 1.68 | 4307 | 10 | 24 | 3171 | 1034 | 68 | 3.07 | 8.6 |
| c4-t32-b2 | under 1,000 syncs | 10 | 1412 | 647 | 1546 | 100 % | 1.79 | 13596 | 14 | 332 | 6234 | 6873 | 143 | 0.91 | 8.5 |
| c4-t32-a2 | 1,000 syncs and over | 12 | 4134 | 1803 | 525 | 95 % | 1.72 | 4315 | 9 | 23 | 3222 | 994 | 67 | 3.24 | 8.0 |
| c4-t32-a2 | under 1,000 syncs | 15 | 1618 | 460 | 2169 | 100 % | 2.33 | 12894 | 9 | 229 | 5525 | 6988 | 143 | 0.79 | 5.8 |
| c4-t32-a3 | 1,000 syncs and over | 14 | 4085 | 1858 | 533 | 99 % | 1.71 | 4462 | 10 | 31 | 3152 | 1210 | 59 | 2.60 | 8.2 |
| c4-t32-a3 | under 1,000 syncs | 13 | 1267 | 406 | 2195 | 89 % | 2.42 | 17451 | 8 | 92 | 10456 | 6721 | 173 | 1.56 | 7.8 |
| c4-t32-b3 | 1,000 syncs and over | 18 | 4342 | 2058 | 470 | 97 % | 1.65 | 3534 | 10 | 57 | 2399 | 1008 | 60 | 2.38 | 7.2 |
| c4-t32-b3 | under 1,000 syncs | 9 | 1544 | 575 | 1683 | 97 % | 2.05 | 15052 | 9 | 184 | 8647 | 6098 | 113 | 1.42 | 8.8 |
| c4-t32-b4 | 1,000 syncs and over | 16 | 4024 | 2002 | 495 | 99 % | 1.60 | 3730 | 11 | 96 | 2439 | 1122 | 62 | 2.17 | 7.2 |
| c4-t32-b4 | under 1,000 syncs | 11 | 1536 | 599 | 1571 | 94 % | 1.99 | 14490 | 10 | 144 | 8999 | 5207 | 131 | 1.73 | 9.0 |
| c4-t32-a4 | 1,000 syncs and over | 20 | 4030 | 1705 | 557 | 95 % | 1.74 | 4543 | 9 | 18 | 3048 | 1403 | 65 | 2.17 | 8.0 |
| c4-t32-a4 | under 1,000 syncs | 7 | 1400 | 427 | 2401 | 103 % | 2.35 | 20540 | 7 | 22 | 13164 | 7248 | 99 | 1.82 | 8.5 |
| c1-t32-a1 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-a1 | under 1,000 syncs | 27 | 2664 | 191 | 5217 | 100 % | 14.07 | 8920 | 22 | 1 | 3683 | 5136 | 78 | 0.72 | 1.7 |
| c1-t32-b1 | 1,000 syncs and over | 0 | - | | | | | | | | | | | | |
| c1-t32-b1 | under 1,000 syncs | 27 | 2690 | 194 | 5094 | 99 % | 14.03 | 8680 | 23 | 1 | 3817 | 4763 | 77 | 0.80 | 1.7 |
| c4-t32-a5 | 1,000 syncs and over | 10 | 4107 | 2028 | 453 | 92 % | 1.64 | 3937 | 10 | 26 | 2790 | 1054 | 56 | 2.65 | 8.5 |
| c4-t32-a5 | under 1,000 syncs | 17 | 992 | 295 | 3441 | 102 % | 2.51 | 21802 | 11 | 304 | 12747 | 8573 | 167 | 1.49 | 6.2 |
| c4-t32-b5 | 1,000 syncs and over | 22 | 3989 | 2063 | 471 | 97 % | 1.52 | 3567 | 12 | 107 | 2024 | 1361 | 64 | 1.49 | 7.2 |
| c4-t32-b5 | under 1,000 syncs | 5 | 1530 | 556 | 1726 | 96 % | 2.11 | 14968 | 9 | 130 | 10766 | 3951 | 114 | 2.73 | 8.5 |
| c4-t32-b6 | 1,000 syncs and over | 14 | 4020 | 1954 | 583 | 114 % | 1.65 | 4840 | 10 | 98 | 2626 | 2043 | 62 | 1.29 | 8.0 |
| c4-t32-b6 | under 1,000 syncs | 13 | 1010 | 351 | 2261 | 79 % | 2.08 | 16593 | 11 | 251 | 9427 | 6768 | 136 | 1.39 | 7.2 |
| c4-t32-a6 | 1,000 syncs and over | 20 | 3677 | 1727 | 560 | 97 % | 1.66 | 4175 | 10 | 97 | 2666 | 1330 | 71 | 2.00 | 7.1 |
| c4-t32-a6 | under 1,000 syncs | 7 | 1414 | 472 | 2092 | 99 % | 2.26 | 18889 | 9 | 68 | 9192 | 9530 | 89 | 0.96 | 8.9 |
| c4-t32-a7 | 1,000 syncs and over | 8 | 4597 | 2037 | 473 | 96 % | 1.76 | 3983 | 10 | 1 | 3092 | 827 | 53 | 3.74 | 8.3 |
| c4-t32-a7 | under 1,000 syncs | 19 | 1241 | 233 | 4206 | 98 % | 3.39 | 23109 | 5 | 1 | 9876 | 13129 | 97 | 0.75 | 5.5 |
| c4-t32-b7 | 1,000 syncs and over | 18 | 4717 | 1863 | 513 | 96 % | 1.81 | 3874 | 8 | 1 | 3136 | 673 | 56 | 4.66 | 7.4 |
| c4-t32-b7 | under 1,000 syncs | 9 | 1546 | 544 | 1822 | 99 % | 2.16 | 18029 | 7 | 1 | 9218 | 8656 | 146 | 1.06 | 9.8 |
| c4-t32-b8 | 1,000 syncs and over | 19 | 3806 | 1717 | 550 | 94 % | 1.73 | 5264 | 9 | 1 | 3592 | 1600 | 61 | 2.25 | 9.4 |
| c4-t32-b8 | under 1,000 syncs | 8 | 1813 | 480 | 2123 | 102 % | 2.55 | 15603 | 7 | 1 | 7794 | 7611 | 190 | 1.02 | 7.3 |
| c4-t32-a8 | 1,000 syncs and over | 18 | 4229 | 1792 | 538 | 96 % | 1.77 | 4671 | 8 | 1 | 3130 | 1469 | 63 | 2.13 | 8.5 |
| c4-t32-a8 | under 1,000 syncs | 9 | 1887 | 499 | 1930 | 96 % | 2.47 | 13914 | 6 | 1 | 6567 | 7258 | 82 | 0.90 | 7.2 |

| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s | syncs: the writer's, inline | the writer's run-queue wait us a sync it made | over w3_sync_wait a commit |
|---|---|---|---|---|
| c4-t32-a1 | kds_server x11: 137.7 %, 49.4, 31051; kds-wal-writer x1: 1.3 %, 27.2, 3005 | 37992, 0 | 19 | 0 % |
| c4-t32-b1 | kds_server x11: 137.9 %, 53.8, 27684; kds-wal-writer x1: 1.3 %, 34.9, 2823 | 36016, 4 | 26 | 1 % |
| c4-t32-b2 | kds_server x11: 171.9 %, 50.5, 28358; kds-wal-writer x1: 1.4 %, 33.1, 3097 | 39333, 11 | 23 | 1 % |
| c4-t32-a2 | kds_server x11: 159.1 %, 45.4, 23761; kds-wal-writer x1: 1.0 %, 26.9, 2229 | 28539, 6 | 25 | 1 % |
| c4-t32-a3 | kds_server x11: 128.2 %, 47.3, 31061; kds-wal-writer x1: 1.1 %, 25.7, 2458 | 31279, 1 | 22 | 0 % |
| c4-t32-b3 | kds_server x11: 166.2 %, 56.2, 28961; kds-wal-writer x1: 1.5 %, 36.4, 3309 | 42220, 1 | 23 | 1 % |
| c4-t32-b4 | kds_server x11: 171.6 %, 51.0, 26329; kds-wal-writer x1: 1.3 %, 31.1, 3031 | 38609, 0 | 22 | 1 % |
| c4-t32-a4 | kds_server x11: 135.0 %, 54.2, 25113; kds-wal-writer x1: 1.3 %, 39.1, 2895 | 37089, 0 | 28 | 1 % |
| c1-t32-a1 | kds_server x8: 56.5 %, 72.8, 1112; kds-wal-writer x1: 0.3 %, 566.1, 382 | 5120, 33 | 2986 | 81 % |
| c1-t32-b1 | kds_server x8: 57.2 %, 72.0, 1144; kds-wal-writer x1: 0.3 %, 574.6, 388 | 5202, 29 | 2983 | 78 % |
| c4-t32-a5 | kds_server x11: 160.0 %, 34.5, 26569; kds-wal-writer x1: 0.9 %, 18.0, 1965 | 25429, 14 | 19 | 0 % |
| c4-t32-b5 | kds_server x11: 188.8 %, 58.9, 27050; kds-wal-writer x1: 1.6 %, 41.8, 3765 | 48156, 2 | 23 | 1 % |
| c4-t32-b6 | kds_server x11: 169.3 %, 51.6, 23876; kds-wal-writer x1: 1.1 %, 25.9, 2505 | 31904, 8 | 22 | 1 % |
| c4-t32-a6 | kds_server x11: 164.9 %, 51.7, 22818; kds-wal-writer x1: 1.3 %, 35.2, 2974 | 37838, 2 | 25 | 1 % |
| c4-t32-a7 | kds_server x11: 85.2 %, 43.8, 28016; kds-wal-writer x1: 0.8 %, 17.4, 1632 | 20722, 0 | 23 | 0 % |
| c4-t32-b7 | kds_server x11: 130.6 %, 61.3, 31317; kds-wal-writer x1: 1.4 %, 40.3, 2996 | 38426, 2 | 28 | 1 % |
| c4-t32-b8 | kds_server x11: 118.1 %, 52.1, 31603; kds-wal-writer x1: 1.3 %, 34.7, 2857 | 36459, 2 | 26 | 1 % |
| c4-t32-a8 | kds_server x11: 124.4 %, 55.5, 29771; kds-wal-writer x1: 1.3 %, 38.2, 2886 | 36734, 1 | 28 | 1 % |

## Waits (gcwaits.py; the window in s, the exact figures in µs an operation)

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 28 | 8639 (89) | Commit 66 %, CPU 26 %, Application 7 %, System I/O 1 % | commit.wal_flush 66 %, cpu.on_cpu 26 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 16 %, 2: 18 %, 3: 16 % | 6751, 819, 724 |
| c4-t32-b1 | 28 | 8596 (55) | Commit 66 %, CPU 26 %, Application 7 %, System I/O 1 % | commit.wal_flush 66 %, cpu.on_cpu 26 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 16 %, 2: 17 %, 3: 17 % | 6232, 733, 586 |
| c4-t32-b2 | 28 | 8413 (253) | Commit 59 %, CPU 31 %, Application 9 %, System I/O 1 % | commit.wal_flush 59 %, cpu.on_cpu 31 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 13 %, 1: 16 %, 2: 14 %, 3: 16 % | 5483, 834, 781 |
| c4-t32-a2 | 28 | 8581 (369) | Commit 65 %, CPU 27 %, Application 7 %, System I/O 1 % | commit.wal_flush 65 %, cpu.on_cpu 27 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 17 %, 3: 17 % | 6754, 805, 764 |
| c4-t32-a3 | 28 | 8455 (157) | Commit 69 %, CPU 24 %, Application 7 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 24 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 21 %, 1: 15 %, 2: 16 %, 3: 17 % | 7738, 825, 667 |
| c4-t32-b3 | 28 | 8617 (81) | Commit 59 %, CPU 31 %, Application 9 %, System I/O 1 % | commit.wal_flush 59 %, cpu.on_cpu 31 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 14 %, 3: 15 % | 5312, 778, 708 |
| c4-t32-b4 | 28 | 8510 (218) | Commit 58 %, CPU 32 %, Application 9 %, System I/O 1 % | commit.wal_flush 58 %, cpu.on_cpu 32 %, app.lock_wait 9 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 15 %, 1: 14 %, 2: 16 %, 3: 14 % | 5868, 821, 822 |
| c4-t32-a4 | 28 | 8611 (56) | Commit 69 %, CPU 23 %, Application 6 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 23 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 18 %, 2: 18 %, 3: 16 % | 5997, 729, 564 |
| c1-t32-a1 | 28 | 8883 (32) | Commit 74 %, CPU 22 %, Application 3 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 22 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 74 % | 9035, 1141, 351 |
| c1-t32-b1 | 28 | 8889 (0) | Commit 75 %, CPU 20 %, Application 3 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 20 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 75 % | 8668, 1144, 347 |
| c4-t32-a5 | 28 | 8386 (289) | Commit 64 %, CPU 28 %, Application 8 %, System I/O 1 % | commit.wal_flush 64 %, cpu.on_cpu 28 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 15 %, 2: 14 %, 3: 18 % | 9146, 852, 913 |
| c4-t32-b5 | 28 | 8578 (115) | Commit 53 %, CPU 37 %, Application 10 %, System I/O 0 % | commit.wal_flush 53 %, cpu.on_cpu 37 %, app.lock_wait 10 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 12 %, 1: 13 %, 2: 13 %, 3: 15 % | 4211, 833, 863 |
| c4-t32-b6 | 28 | 8739 (138) | Commit 61 %, CPU 29 %, Application 9 %, System I/O 1 % | commit.wal_flush 61 %, cpu.on_cpu 29 %, app.lock_wait 9 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 18 %, 2: 14 %, 3: 13 % | 6433, 870, 935 |
| c4-t32-a6 | 28 | 8403 (177) | Commit 60 %, CPU 31 %, Application 8 %, System I/O 1 % | commit.wal_flush 60 %, cpu.on_cpu 31 %, app.lock_wait 8 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 16 %, 1: 14 %, 2: 17 %, 3: 14 % | 5816, 789, 745 |
| c4-t32-a7 | 28 | 8792 (6) | Commit 80 %, CPU 14 %, Application 4 %, System I/O 2 % | commit.wal_flush 80 %, cpu.on_cpu 14 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 20 %, 1: 19 %, 2: 20 %, 3: 21 % | 11533, 670, 458 |
| c4-t32-b7 | 28 | 8529 (0) | Commit 67 %, CPU 25 %, Application 7 %, System I/O 1 % | commit.wal_flush 67 %, cpu.on_cpu 25 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 17 %, 2: 17 %, 3: 17 % | 5735, 692, 483 |
| c4-t32-b8 | 28 | 8618 (17) | Commit 75 %, CPU 18 %, Application 6 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 18 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 19 %, 2: 18 %, 3: 21 % | 6834, 707, 500 |
| c4-t32-a8 | 28 | 8559 (0) | Commit 68 %, CPU 24 %, Application 7 %, System I/O 1 % | commit.wal_flush 68 %, cpu.on_cpu 24 %, app.lock_wait 7 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 15 %, 1: 15 %, 2: 18 %, 3: 20 % | 6163, 699, 497 |

## The device's own counters over each cell's window (devsumm.py)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 4,069 writes/s | 67.96 MiB/s | 11,097 µs | 1,388 flushes/s | 478 µs | 66.3 % of the time | 93.5 % of the time |
| c4-t32-b1, its window | 27 s | 3,825 writes/s | 69.97 MiB/s | 8,145 µs | 1,324 flushes/s | 509 µs | 67.4 % of the time | 92.6 % of the time |
| c4-t32-b2, its window | 27 s | 4,053 writes/s | 69.18 MiB/s | 8,358 µs | 1,499 flushes/s | 461 µs | 69.0 % of the time | 92.0 % of the time |
| c4-t32-a2, its window | 27 s | 3,333 writes/s | 63.36 MiB/s | 12,003 µs | 1,051 flushes/s | 662 µs | 69.5 % of the time | 94.2 % of the time |
| c4-t32-a3, its window | 27 s | 3,561 writes/s | 63.59 MiB/s | 11,834 µs | 1,210 flushes/s | 571 µs | 69.0 % of the time | 93.5 % of the time |
| c4-t32-b3, its window | 27 s | 4,382 writes/s | 72.83 MiB/s | 7,414 µs | 1,559 flushes/s | 444 µs | 69.2 % of the time | 92.7 % of the time |
| c4-t32-b4, its window | 27 s | 4,137 writes/s | 68.06 MiB/s | 9,902 µs | 1,420 flushes/s | 489 µs | 69.5 % of the time | 93.4 % of the time |
| c4-t32-a4, its window | 27 s | 4,065 writes/s | 75.55 MiB/s | 10,044 µs | 1,368 flushes/s | 482 µs | 65.9 % of the time | 92.3 % of the time |
| c1-t32-a1, its window | 27 s | 910 writes/s | 50.35 MiB/s | 30,183 µs | 204 flushes/s | 1,135 µs | 23.1 % of the time | 57.8 % of the time |
| c1-t32-b1, its window | 27 s | 912 writes/s | 51.83 MiB/s | 25,071 µs | 206 flushes/s | 1,108 µs | 22.8 % of the time | 56.5 % of the time |
| c4-t32-a5, its window | 27 s | 2,871 writes/s | 50.31 MiB/s | 14,029 µs | 942 flushes/s | 682 µs | 64.2 % of the time | 95.7 % of the time |
| c4-t32-b5, its window | 27 s | 4,904 writes/s | 78.47 MiB/s | 6,047 µs | 1,813 flushes/s | 379 µs | 68.7 % of the time | 92.1 % of the time |
| c4-t32-b6, its window | 27 s | 3,817 writes/s | 75.58 MiB/s | 9,772 µs | 1,211 flushes/s | 536 µs | 64.8 % of the time | 94.5 % of the time |
| c4-t32-a6, its window | 27 s | 3,910 writes/s | 67.92 MiB/s | 10,199 µs | 1,391 flushes/s | 501 µs | 69.6 % of the time | 93.1 % of the time |
| c4-t32-a7, its window | 27 s | 2,676 writes/s | 55.17 MiB/s | 32,406 µs | 781 flushes/s | 786 µs | 61.4 % of the time | 95.5 % of the time |
| c4-t32-b7, its window | 27 s | 4,039 writes/s | 76.76 MiB/s | 9,617 µs | 1,415 flushes/s | 472 µs | 66.7 % of the time | 91.8 % of the time |
| c4-t32-b8, its window | 27 s | 3,959 writes/s | 72.50 MiB/s | 9,998 µs | 1,343 flushes/s | 509 µs | 68.3 % of the time | 92.3 % of the time |
| c4-t32-a8, its window | 27 s | 4,061 writes/s | 75.21 MiB/s | 9,572 µs | 1,358 flushes/s | 500 µs | 67.9 % of the time | 92.0 % of the time |

## The device's state by the lone syncer, 6 s a line (probe.txt)

```
23:12:21 (KST) lone syncer: 45408 syncs in 6.0 s, 8.2 ms and over 233; device: 45449 flushes, 128 us a flush, 4340 us a write
23:13:25 (KST) lone syncer: 38260 syncs in 6.0 s, 8.2 ms and over 127; device: 38288 flushes, 150 us a flush, 10753 us a write
23:14:33 (KST) lone syncer: 35601 syncs in 6.0 s, 8.2 ms and over 244; device: 35640 flushes, 163 us a flush, 11654 us a write
23:15:41 (KST) lone syncer: 37210 syncs in 6.0 s, 8.2 ms and over 106; device: 37243 flushes, 153 us a flush, 11154 us a write
23:16:49 (KST) lone syncer: 36939 syncs in 6.0 s, 8.2 ms and over 156; device: 36973 flushes, 157 us a flush, 12205 us a write
23:17:56 (KST) lone syncer: 35415 syncs in 6.0 s, 8.2 ms and over 241; device: 35444 flushes, 164 us a flush, 8435 us a write
23:19:04 (KST) lone syncer: 38337 syncs in 6.0 s, 8.2 ms and over 106; device: 38370 flushes, 150 us a flush, 10712 us a write
23:20:12 (KST) lone syncer: 34960 syncs in 6.0 s, 8.2 ms and over 241; device: 34989 flushes, 166 us a flush, 7099 us a write
23:21:20 (KST) lone syncer: 34466 syncs in 6.0 s, 8.2 ms and over 145; device: 34495 flushes, 167 us a flush, 12492 us a write
23:22:26 (KST) lone syncer: 34312 syncs in 6.0 s, 8.2 ms and over 147; device: 34374 flushes, 172 us a flush, 12571 us a write
23:23:36 (KST) lone syncer: 33806 syncs in 6.0 s, 8.2 ms and over 111; device: 33852 flushes, 173 us a flush, 11921 us a write
23:24:51 (KST) lone syncer: 9357 syncs in 6.0 s, 8.2 ms and over 372; device: 9394 flushes, 647 us a flush, 107226 us a write
23:26:13 (KST) lone syncer: 45366 syncs in 6.0 s, 8.2 ms and over 235; device: 45414 flushes, 127 us a flush, 6503 us a write
23:27:18 (KST) lone syncer: 44196 syncs in 6.0 s, 8.2 ms and over 190; device: 44227 flushes, 129 us a flush, 10513 us a write
23:28:23 (KST) lone syncer: 33780 syncs in 6.0 s, 8.2 ms and over 207; device: 33846 flushes, 174 us a flush, 11880 us a write
23:29:29 (KST) lone syncer: 36340 syncs in 6.0 s, 8.2 ms and over 105; device: 36389 flushes, 163 us a flush, 14639 us a write
23:30:47 (KST) lone syncer: 9476 syncs in 6.0 s, 8.2 ms and over 377; device: 9554 flushes, 877 us a flush, 143233 us a write
23:32:10 (KST) lone syncer: 35212 syncs in 6.0 s, 8.2 ms and over 243; device: 35264 flushes, 168 us a flush, 12217 us a write
23:33:19 (KST) lone syncer: 34280 syncs in 6.0 s, 8.2 ms and over 106; device: 34323 flushes, 167 us a flush, 12259 us a write
23:34:26 (KST) lone syncer: 35028 syncs in 6.0 s, 8.2 ms and over 241; device: 35070 flushes, 167 us a flush, 3295 us a write
23:35:34 (KST) lone syncer: 36005 syncs in 6.0 s, 8.2 ms and over 144; device: 36044 flushes, 160 us a flush, 12079 us a write
```

## The launcher's own record (progress)

```
23:12:14 (KST) asked 1796220734
23:12:14 (KST) locked 1796220734 (close2_run.sh, cap 1345s)
23:12:21 (KST) probe before c4-t32-a1: 45408 syncs in 6 s
23:12:21 (KST) cell c4-t32-a1
23:13:17 (KST) cell c4-t32-a1 rc 0 55s
23:13:25 (KST) probe before c4-t32-b45408: 38260 syncs in 6 s
23:13:25 (KST) cell c4-t32-b45408
23:14:25 (KST) cell c4-t32-b45408 rc 0 59s
23:14:33 (KST) probe before c4-t32-b2: 35601 syncs in 6 s
23:14:33 (KST) cell c4-t32-b2
23:15:33 (KST) cell c4-t32-b2 rc 0 58s
23:15:41 (KST) probe before c4-t32-a35601: 37210 syncs in 6 s
23:15:41 (KST) cell c4-t32-a35601
23:16:41 (KST) cell c4-t32-a35601 rc 0 59s
23:16:49 (KST) probe before c4-t32-a3: 36939 syncs in 6 s
23:16:49 (KST) cell c4-t32-a3
23:17:48 (KST) cell c4-t32-a3 rc 0 59s
23:17:56 (KST) probe before c4-t32-b36939: 35415 syncs in 6 s
23:17:56 (KST) cell c4-t32-b36939
23:18:56 (KST) cell c4-t32-b36939 rc 0 59s
23:19:04 (KST) probe before c4-t32-b4: 38337 syncs in 6 s
23:19:04 (KST) cell c4-t32-b4
23:20:04 (KST) cell c4-t32-b4 rc 0 59s
23:20:12 (KST) probe before c4-t32-a38337: 34960 syncs in 6 s
23:20:12 (KST) cell c4-t32-a38337
23:21:12 (KST) cell c4-t32-a38337 rc 0 59s
23:21:20 (KST) probe before c1-t32-a1: 34466 syncs in 6 s
23:21:20 (KST) cell c1-t32-a1
23:22:18 (KST) cell c1-t32-a1 rc 0 58s
23:22:26 (KST) probe before c1-t32-b34466: 34312 syncs in 6 s
23:22:26 (KST) cell c1-t32-b34466
23:23:28 (KST) cell c1-t32-b34466 rc 0 62s
23:23:36 (KST) probe before c4-t32-a5: 33806 syncs in 6 s
23:23:36 (KST) cell c4-t32-a5
23:24:39 (KST) cell c4-t32-a5 rc 0 63s
23:24:51 (KST) probe before c4-t32-b33806: 9357 syncs in 6 s
23:24:51 (KST) probe before c4-t32-b33806: slow; the device is left idle 75 s
23:26:13 (KST) probe before c4-t32-b33806: 45366 syncs in 6 s
23:26:13 (KST) cell c4-t32-b33806
23:27:10 (KST) cell c4-t32-b33806 rc 0 57s
23:27:18 (KST) probe before c4-t32-b6: 44196 syncs in 6 s
23:27:18 (KST) cell c4-t32-b6
23:28:14 (KST) cell c4-t32-b6 rc 0 56s
23:28:23 (KST) probe before c4-t32-a44196: 33780 syncs in 6 s
23:28:23 (KST) cell c4-t32-a44196
23:29:21 (KST) cell c4-t32-a44196 rc 0 58s
23:29:29 (KST) probe before c4-t32-a7: 36340 syncs in 6 s
23:29:29 (KST) cell c4-t32-a7
23:30:34 (KST) cell c4-t32-a7 rc 0 64s
23:30:47 (KST) probe before c4-t32-b36340: 9476 syncs in 6 s
23:30:47 (KST) probe before c4-t32-b36340: slow; the device is left idle 75 s
23:32:10 (KST) probe before c4-t32-b36340: 35212 syncs in 6 s
23:32:10 (KST) cell c4-t32-b36340
23:33:10 (KST) cell c4-t32-b36340 rc 0 60s
23:33:19 (KST) probe before c4-t32-b8: 34280 syncs in 6 s
23:33:19 (KST) cell c4-t32-b8
23:34:19 (KST) cell c4-t32-b8 rc 0 59s
23:34:26 (KST) probe before c4-t32-a34280: 35028 syncs in 6 s
23:34:26 (KST) cell c4-t32-a34280
23:35:26 (KST) cell c4-t32-a34280 rc 0 59s
23:35:26 (KST) CUT pair c1-t32 2: its second cell could not begin by the cap (1392s of 1345s)
23:35:34 (KST) probe at the end: 36005 syncs in 6 s
23:35:34 (KST) done 1400s
23:35:34 (KST) returned 1796222134 rc=0
```

## The 60 s watchdog's record (watchdog)

```
23:13:14 (KST) progress age 53s: 14:12:21 cell c4-t32-a1
23:14:14 (KST) progress age 49s: 14:13:25 cell c4-t32-b45408
23:15:14 (KST) progress age 41s: 14:14:33 cell c4-t32-b2
23:16:14 (KST) progress age 33s: 14:15:41 cell c4-t32-a35601
23:17:14 (KST) progress age 25s: 14:16:49 cell c4-t32-a3
23:18:14 (KST) progress age 18s: 14:17:56 cell c4-t32-b36939
23:19:14 (KST) progress age 10s: 14:19:04 cell c4-t32-b4
23:20:14 (KST) progress age 2s: 14:20:12 cell c4-t32-a38337
23:21:14 (KST) progress age 2s: 14:21:12 cell c4-t32-a38337 rc 0 59s
23:22:14 (KST) progress age 54s: 14:21:20 cell c1-t32-a1
23:23:15 (KST) progress age 49s: 14:22:26 cell c1-t32-b34466
23:24:15 (KST) progress age 39s: 14:23:36 cell c4-t32-a5
23:25:15 (KST) progress age 24s: 14:24:51 probe before c4-t32-b33806: slow; the device is left idle 75 s
23:26:15 (KST) progress age 2s: 14:26:13 cell c4-t32-b33806
23:27:15 (KST) progress age 5s: 14:27:10 cell c4-t32-b33806 rc 0 57s
23:28:15 (KST) progress age 1s: 14:28:14 cell c4-t32-b6 rc 0 56s
23:29:15 (KST) progress age 52s: 14:28:23 cell c4-t32-a44196
23:30:15 (KST) progress age 46s: 14:29:29 cell c4-t32-a7
23:31:15 (KST) progress age 28s: 14:30:47 probe before c4-t32-b36340: slow; the device is left idle 75 s
23:32:15 (KST) progress age 5s: 14:32:10 cell c4-t32-b36340
23:33:15 (KST) progress age 5s: 14:33:10 cell c4-t32-b36340 rc 0 60s
23:34:15 (KST) progress age 56s: 14:33:19 cell c4-t32-b8
23:35:15 (KST) progress age 49s: 14:34:26 cell c4-t32-a34280
```

## The host at each cell's start and end (host.txt, as the cell wrote it: UTC)

```
c4-t32-a1: 2026-12-02T14:12:21Z 3.30 4.61 3.04 2/1673 1006180 2026-12-02T14:13:16Z 3.62 4.40 3.05 1/1635 1007609 
c4-t32-b1: 2026-12-02T14:13:25Z 3.14 4.27 3.03 2/1391 1007851 2026-12-02T14:14:24Z 3.51 4.11 3.05 1/1405 1009143 
c4-t32-b2: 2026-12-02T14:14:33Z 3.35 4.06 3.04 2/1409 1009385 2026-12-02T14:15:32Z 3.08 3.82 3.01 1/1421 1010837 
c4-t32-a2: 2026-12-02T14:15:41Z 2.69 3.71 2.98 2/1381 1010993 2026-12-02T14:16:40Z 3.26 3.64 3.00 1/1385 1013148 
c4-t32-a3: 2026-12-02T14:16:49Z 3.21 3.61 3.00 3/1397 1013444 2026-12-02T14:17:48Z 2.96 3.48 3.00 1/1416 1015015 
c4-t32-b3: 2026-12-02T14:17:56Z 2.80 3.44 2.99 2/1417 1015278 2026-12-02T14:18:55Z 2.75 3.29 2.96 3/1427 1016763 
c4-t32-b4: 2026-12-02T14:19:04Z 2.62 3.25 2.95 2/1420 1017150 2026-12-02T14:20:03Z 2.57 3.10 2.92 1/1420 1018919 
c4-t32-a4: 2026-12-02T14:20:12Z 2.44 3.06 2.91 2/1422 1019093 2026-12-02T14:21:11Z 2.99 3.09 2.92 1/1434 1020626 
c1-t32-a1: 2026-12-02T14:21:20Z 2.83 3.05 2.91 2/1427 1020872 2026-12-02T14:22:18Z 2.66 2.94 2.88 1/1428 1022431 
c1-t32-b1: 2026-12-02T14:22:26Z 2.60 2.93 2.88 2/1421 1022586 2026-12-02T14:23:28Z 2.92 2.92 2.88 1/1422 1024136 
c4-t32-a5: 2026-12-02T14:23:36Z 2.77 2.89 2.87 2/1443 1024368 2026-12-02T14:24:39Z 2.85 2.86 2.85 1/1429 1025807 
c4-t32-b5: 2026-12-02T14:26:13Z 1.07 2.24 2.63 2/1417 1027695 2026-12-02T14:27:10Z 2.33 2.35 2.64 1/1424 1029271 
c4-t32-b6: 2026-12-02T14:27:18Z 2.36 2.36 2.64 3/1429 1029678 2026-12-02T14:28:14Z 5.19 2.97 2.83 13/1534 1031775 1031002 /bin/bash -c source /home/ukjin/.claude/shell-snapshots/snapshot-bash-1796097935517-0q7dxi.sh 2>/dev/null || tru 1031114 cmake --build build --target kds_server -j 12 1031686 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031695 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031701 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031703 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031711 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031715 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031729 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031741 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031754 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031759 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031765 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1031768 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 
c4-t32-a6: 2026-12-02T14:28:23Z 6.69 3.36 2.96 14/1557 1032687 1031002 /bin/bash -c source /home/ukjin/.claude/shell-snapshots/snapshot-bash-1796097935517-0q7dxi.sh 2>/dev/null || tru 1031114 cmake --build build --target kds_server -j 12 1031695 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032211 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032215 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032239 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032243 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032254 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032258 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032266 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032537 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032630 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032666 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 1032670 /usr/libexec/gcc/x86_64-redhat-linux/16/cc1plus -quiet -I /home/ukjin/bench-runs/dpa/src/ckdbs-v3.6.3/include -I 2026-12-02T14:29:21Z 5.91 3.73 3.11 2/1685 1034862 
c4-t32-a7: 2026-12-02T14:29:29Z 5.60 3.73 3.12 2/1664 1035092 2026-12-02T14:30:33Z 3.78 3.54 3.09 1/1645 1037312 
c4-t32-b7: 2026-12-02T14:32:10Z 1.29 2.79 2.87 2/1684 1040719 2026-12-02T14:33:10Z 2.58 2.86 2.88 1/1641 1042817 
c4-t32-b8: 2026-12-02T14:33:19Z 2.56 2.84 2.88 3/1633 1042971 2026-12-02T14:34:18Z 2.56 2.78 2.85 1/1452 1044631 
c4-t32-a8: 2026-12-02T14:34:26Z 2.44 2.75 2.84 2/1449 1044939 2026-12-02T14:35:25Z 2.26 2.64 2.79 1/1444 1046196 
```

## What each cell's server logged beside conflicts (serverlog.other, lines)

```
c4-t32-a1: 10 lines
c4-t32-b1: 10 lines
c4-t32-b2: 10 lines
c4-t32-a2: 10 lines
c4-t32-a3: 10 lines
c4-t32-b3: 10 lines
c4-t32-b4: 10 lines
c4-t32-a4: 10 lines
c1-t32-a1: 10 lines
c1-t32-b1: 10 lines
c4-t32-a5: 10 lines
c4-t32-b5: 10 lines
c4-t32-b6: 10 lines
c4-t32-a6: 10 lines
c4-t32-a7: 10 lines
c4-t32-b7: 10 lines
c4-t32-b8: 10 lines
c4-t32-a8: 10 lines
```
