# GE-S3: the tables, as summ.sh printed them from this archive

## ab.py, the second pass (A is GE-S1's binary, B the arm; the order the cells ran in, then the runs of other passes)

### A run a row

| cell | run | arm | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | rate | p50 | p99 | max | rolls in the window | log syncs of 262 ms and over | of 16.4 to 262 ms | of 8.2 to 16.4 ms | the arm's bodies in the window: pooled, built | over the whole cell: pooled, built | a device write, mean | a cache flush, mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | c4-t32-a1 | A | 4,214 µs | 2,913 µs | 7,127 µs | 3,288 tps | 4.09 ms | 61.51 ms | 1407.04 ms | 9 rolls | 10 syncs | 97 syncs | 851 syncs | - | - | 8,994 µs | 516 µs |
| c4-t32 | c4-t32-b1 | B | 1,142 µs | 704 µs | 1,846 µs | 3,343 tps | 5.02 ms | 59.41 ms | 294.33 ms | 9 rolls | 0 syncs | 100 syncs | 940 syncs | 10 pooled, 0 built | 19 pooled, 0 built | 3,082 µs | 413 µs |
| c4-t32 | c4-t32-a2 | A | 4,680 µs | 3,406 µs | 8,085 µs | 3,127 tps | 4.44 ms | 74.82 ms | 1596.79 ms | 9 rolls | 9 syncs | 98 syncs | 850 syncs | - | - | 12,986 µs | 612 µs |
| c4-t32 | c4-t32-b2 | B | 688 µs | 410 µs | 1,097 µs | 3,554 tps | 5.26 ms | 49.41 ms | 183.24 ms | 10 rolls | 0 syncs | 24 syncs | 1078 syncs | 10 pooled, 0 built | 20 pooled, 0 built | 1,290 µs | 329 µs |
| c4-t32 | pass1/c4-t32-a1 | A, another pass | 3,355 µs | 1,652 µs | 5,007 µs | 4,215 tps | 3.88 ms | 35.53 ms | 454.93 ms | 11 rolls | 11 syncs | 81 syncs | 914 syncs | - | - | 5,750 µs | 371 µs |
| c4-t32 | pass1/c4-t32-a2 | A, another pass, left out for cause | 11,909 µs | 11,999 µs | 23,909 µs | 1,260 tps | 12.02 ms | 220.35 ms | 1431.57 ms | 4 rolls | 6 syncs | 218 syncs | 680 syncs | - | - | 40,765 µs | 3,558 µs |
| c8-t32 | c8-t32-a1 | A | 4,776 µs | 2,948 µs | 7,724 µs | 3,072 tps | 4.05 ms | 59.71 ms | 1555.14 ms | 9 rolls | 8 syncs | 90 syncs | 884 syncs | - | - | 10,212 µs | 569 µs |
| c8-t32 | c8-t32-b1 | B | 2,711 µs | 675 µs | 3,386 µs | 4,430 tps | 4.41 ms | 35.71 ms | 190.44 ms | 12 rolls | 0 syncs | 78 syncs | 950 syncs | 13 pooled, 0 built | 22 pooled, 0 built | 3,144 µs | 343 µs |
| c8-t32 | c8-t32-b2 | B | 3,113 µs | 735 µs | 3,847 µs | 4,591 tps | 4.02 ms | 34.05 ms | 164.29 ms | 12 rolls | 0 syncs | 89 syncs | 923 syncs | 13 pooled, 0 built | 23 pooled, 0 built | 3,451 µs | 365 µs |
| c8-t32 | c8-t32-a2 | A | 5,337 µs | 3,676 µs | 9,013 µs | 2,708 tps | 4.54 ms | 84.79 ms | 1554.39 ms | 8 rolls | 9 syncs | 114 syncs | 892 syncs | - | - | 12,885 µs | 747 µs |
| c8-t32 | pass1/c8-t32-a1 | A, another pass, left out for cause | 10,061 µs | 12,579 µs | 22,640 µs | 1,368 tps | 12.94 ms | 205.07 ms | 1618.94 ms | 4 rolls | 8 syncs | 190 syncs | 737 syncs | - | - | 51,909 µs | 2,961 µs |
| c1-t32 | c1-t32-a1 | A | 3,340 µs | 4,328 µs | 7,668 µs | 2,969 tps | 7.67 ms | 31.93 ms | 750.76 ms | 9 rolls | 7 syncs | 34 syncs | 378 syncs | - | - | 21,801 µs | 817 µs |
| c1-t32 | c1-t32-b1 | B | 1,067 µs | 1,390 µs | 2,457 µs | 2,009 tps | 11.94 ms | 68.96 ms | 233.40 ms | 5 rolls | 0 syncs | 44 syncs | 810 syncs | 6 pooled, 0 built | 15 pooled, 0 built | 2,237 µs | 423 µs |
| c1-t32 | c1-t32-b2 | B | 731 µs | 941 µs | 1,672 µs | 2,371 tps | 10.38 ms | 53.61 ms | 179.30 ms | 7 rolls | 0 syncs | 36 syncs | 511 syncs | 7 pooled, 0 built | 16 pooled, 0 built | 1,446 µs | 287 µs |
| c1-t32 | c1-t32-a2 | A | 3,373 µs | 4,321 µs | 7,694 µs | 2,952 tps | 7.67 ms | 33.43 ms | 753.23 ms | 8 rolls | 8 syncs | 47 syncs | 360 syncs | - | - | 26,516 µs | 801 µs |

### The reading, by the rule written before the cells ran

| cell | A, mean of the two spans | B, mean | the fall | A/A in this pass | B/B in this pass | A/A over GE-S2's runs | A/A over the runs of GE-S1's binary the rule counts | with the runs left out for cause | a third or more | larger than the spread | GE-Q2 (a)'s first clause |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 7,606 µs (2 runs) | 1,472 µs (2 runs) | 80.7 % | 13.4 % | 68.3 % | 37.7 % (4 runs) | 74.6 % (7 runs) | 416.2 % (8 runs) | yes | yes | met |
| c8-t32 | 8,368 µs (2 runs) | 3,617 µs (2 runs) | 56.8 % | 16.7 % | 13.6 % | 18.5 % (2 runs) | 42.7 % (4 runs) | 258.5 % (5 runs) | yes | yes | met |
| c1-t32 | 7,681 µs (2 runs) | 2,065 µs (2 runs) | 73.1 % | 0.3 % | 47.0 % | 10.8 % (2 runs) | 18.4 % (4 runs) | none left out | yes | yes | no bar at this core count (GE-R8's row) |

### Beside the bar, no bar: the rate and the commit's latency, B against A (means of the runs)

| cell | rate, A | rate, B | change | p50, A | p50, B | p99, A | p99, B | change | max, A (each run) | max, B (each run) | `w4_sync`, A | `w4_sync`, B | change | `w3_sync_wait`, A | `w3_sync_wait`, B | change |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 3,207 tps | 3,448 tps | 7.5 % | 4.26 ms | 5.14 ms | 68.17 ms | 54.41 ms | -20.2 % | 1407 ms, 1597 ms | 294 ms, 183 ms | 3,159 µs | 557 µs | -82.4 % | 4,447 µs | 915 µs | -79.4 % |
| c8-t32 | 2,890 tps | 4,511 tps | 56.1 % | 4.30 ms | 4.21 ms | 72.25 ms | 34.88 ms | -51.7 % | 1555 ms, 1554 ms | 190 ms, 164 ms | 3,312 µs | 705 µs | -78.7 % | 5,056 µs | 2,912 µs | -42.4 % |
| c1-t32 | 2,960 tps | 2,190 tps | -26.0 % | 7.67 ms | 11.16 ms | 32.68 ms | 61.29 ms | 87.5 % | 751 ms, 753 ms | 233 ms, 179 ms | 4,325 µs | 1,166 µs | -73.0 % | 3,356 µs | 899 µs | -73.2 % |

## ab.py, the first pass (void as an A/B: its arm zeroed a pool before each of its cells)

### First pass: A run a row

| cell | run | arm | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | rate | p50 | p99 | max | rolls in the window | log syncs of 262 ms and over | of 16.4 to 262 ms | of 8.2 to 16.4 ms | the arm's bodies in the window: pooled, built | over the whole cell: pooled, built | the pool's build before the load | a device write, mean | a cache flush, mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | pass1/c4-t32-a1 | A | 3,355 µs | 1,652 µs | 5,007 µs | 4,215 tps | 3.88 ms | 35.53 ms | 454.93 ms | 11 rolls | 11 syncs | 81 syncs | 914 syncs | - | - | - | 5,750 µs | 371 µs |
| c4-t32 | pass1/c4-t32-b1 | B | 2,149 µs | 1,250 µs | 3,400 µs | 2,477 tps | 7.38 ms | 104.29 ms | 467.85 ms | 8 rolls | 2 syncs | 128 syncs | 1049 syncs | 8 pooled, 0 built | 17 pooled, 0 built | 19.8 s | 5,223 µs | 568 µs |
| c4-t32 | pass1/c4-t32-b2 | B | 4,670 µs | 2,618 µs | 7,288 µs | 1,589 tps | 14.42 ms | 166.65 ms | 458.48 ms | 5 rolls | 2 syncs | 142 syncs | 1197 syncs | 5 pooled, 0 built | 14 pooled, 0 built | 47.8 s | 12,945 µs | 1,410 µs |
| c4-t32 | pass1/c4-t32-a2 | A | 11,909 µs | 11,999 µs | 23,909 µs | 1,260 tps | 12.02 ms | 220.35 ms | 1431.57 ms | 4 rolls | 6 syncs | 218 syncs | 680 syncs | - | - | - | 40,765 µs | 3,558 µs |
| c8-t32 | pass1/c8-t32-a1 | A | 10,061 µs | 12,579 µs | 22,640 µs | 1,368 tps | 12.94 ms | 205.07 ms | 1618.94 ms | 4 rolls | 8 syncs | 190 syncs | 737 syncs | - | - | - | 51,909 µs | 2,961 µs |

### First pass: The reading, by the rule written before the cells ran

| cell | A, mean of the two spans | B, mean | the fall | A/A in this pass | B/B in this pass | A/A over GE-S2's runs | A/A over the runs of GE-S1's binary the rule counts | with the runs left out for cause | a third or more | larger than the spread | GE-Q2 (a)'s first clause |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 14,458 µs (2 runs) | 5,344 µs (2 runs) | 63.0 % | 377.5 % | 114.4 % | 37.7 % (4 runs) | 416.2 % (6 runs) | none left out | yes | no | not met |

### First pass: Beside the bar, no bar: the rate and the commit's latency, B against A (means of the runs)

| cell | rate, A | rate, B | change | p50, A | p50, B | p99, A | p99, B | change | max, A (each run) | max, B (each run) | `w4_sync`, A | `w4_sync`, B | change | `w3_sync_wait`, A | `w3_sync_wait`, B | change |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32 | 2,737 tps | 2,033 tps | -25.7 % | 7.95 ms | 10.90 ms | 127.94 ms | 135.47 ms | 5.9 % | 455 ms, 1432 ms | 468 ms, 458 ms | 6,826 µs | 1,934 µs | -71.7 % | 7,632 µs | 3,410 µs | -55.3 % |

## One core (onecore.py)

| over the window | c1-t32-a1 | c1-t32-b1 | c1-t32-b2 | c1-t32-a2 |
|---|---|---|---|---|
| rate | 2,969 tps | 2,009 tps | 2,371 tps | 2,952 tps |
| `w3_sync_wait` + `w4_sync` a commit | 7,668 µs | 2,457 µs | 1,672 µs | 7,694 µs |
| log syncs (`wal_syncs`) | 5,736 syncs | 33,099 syncs | 42,175 syncs | 5,758 syncs |
| of them inline on the reactor (`contention_syncs_inline`) | 51 syncs | 3,196 syncs | 7,632 syncs | 96 syncs |
| of them the writer thread's (`contention_syncs_writer`) | 5,685 syncs | 29,903 syncs | 34,543 syncs | 5,662 syncs |
| group batches (`wal_group_batches`) | 89 batches | 5,621 batches | 10,281 batches | 135 batches |
| commits through three or more syncs | 0 % | 43 % | 41 % | 0 % |
| the writer's wait for the CPU a log sync | 2,946 µs | 293 µs | 227 µs | 2,941 µs |
| `sched.run_queue` an operation | 1,126 µs | 2,679 µs | 2,792 µs | 1,139 µs |
| `app.lock_wait` an operation | 347 µs | 2,472 µs | 2,161 µs | 348 µs |
| the server's CPU an operation | 210 µs | 230 µs | 230 µs | 211 µs |
| p50 | 7.67 ms | 11.94 ms | 10.38 ms | 7.67 ms |
| p99 | 31.93 ms | 68.96 ms | 53.61 ms | 33.43 ms |
| max | 751 ms | 233 ms | 179 ms | 753 ms |

## gesumm.py

### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,288 tps | 0.11 ms | 1.70 ms | 4.09 ms | 20.14 ms | 61.51 ms | 1407.04 ms | 343 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c4-t32-b1 | 3,343 tps | 0.12 ms | 2.02 ms | 5.02 ms | 23.76 ms | 59.41 ms | 294.33 ms | 863 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-a2 | 3,127 tps | 0.10 ms | 1.79 ms | 4.44 ms | 20.31 ms | 74.82 ms | 1596.79 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-t32-b2 | 3,554 tps | 0.11 ms | 2.06 ms | 5.26 ms | 21.96 ms | 49.41 ms | 183.24 ms | 810 µs | 0 failed | 5 of 5 | 28 samples | rc 0 51s |
| c8-t32-a1 | 3,072 tps | 0.08 ms | 1.65 ms | 4.05 ms | 20.08 ms | 59.71 ms | 1555.14 ms | 585 µs | 0 failed | 5 of 5 | 28 samples | rc 0 64s |
| c8-t32-b1 | 4,430 tps | 0.07 ms | 1.91 ms | 4.41 ms | 19.09 ms | 35.71 ms | 190.44 ms | 830 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c8-t32-b2 | 4,591 tps | 0.07 ms | 1.80 ms | 4.02 ms | 19.24 ms | 34.05 ms | 164.29 ms | 681 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c8-t32-a2 | 2,708 tps | 0.10 ms | 1.79 ms | 4.54 ms | 25.20 ms | 84.79 ms | 1554.39 ms | 581 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c1-t32-a1 | 2,969 tps | 0.48 ms | 6.54 ms | 7.67 ms | 17.85 ms | 31.93 ms | 750.76 ms | 210 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-t32-b1 | 2,009 tps | 0.16 ms | 5.74 ms | 11.94 ms | 40.24 ms | 68.96 ms | 233.40 ms | 230 µs | 0 failed | 5 of 5 | 28 samples | rc 0 50s |
| c1-t32-b2 | 2,371 tps | 0.46 ms | 4.90 ms | 10.38 ms | 31.53 ms | 53.61 ms | 179.30 ms | 230 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c1-t32-a2 | 2,952 tps | 0.47 ms | 6.62 ms | 7.67 ms | 17.92 ms | 33.43 ms | 753.23 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 3,176/s | 4,214 µs (58.5 %) | 2,913 µs (40.5 %) | 7,127 µs | 71 µs (1.0 %) | 7 % | 90 % | 3 % | 7,036 µs | 683 µs | 482 µs |
| c4-t32-b1 | 2,921/s | 1,142 µs (51.2 %) | 704 µs (31.6 %) | 1,846 µs | 383 µs (17.2 %) | 7 % | 66 % | 27 % | 1,904 µs | 1,125 µs | 1,480 µs |
| c4-t32-a2 | 2,904/s | 4,680 µs (57.3 %) | 3,406 µs (41.7 %) | 8,085 µs | 86 µs (1.1 %) | 7 % | 90 % | 2 % | 7,534 µs | 673 µs | 488 µs |
| c4-t32-b2 | 3,336/s | 688 µs (47.1 %) | 410 µs (28.0 %) | 1,097 µs | 363 µs (24.9 %) | 7 % | 61 % | 32 % | 1,498 µs | 1,116 µs | 1,507 µs |
| c8-t32-a1 | 2,988/s | 4,776 µs (61.4 %) | 2,948 µs (37.9 %) | 7,724 µs | 52 µs (0.7 %) | 7 % | 91 % | 1 % | 7,775 µs | 371 µs | 480 µs |
| c8-t32-b1 | 4,029/s | 2,711 µs (76.1 %) | 675 µs (19.0 %) | 3,386 µs | 175 µs (4.9 %) | 14 % | 80 % | 6 % | 3,111 µs | 554 µs | 800 µs |
| c8-t32-b2 | 4,320/s | 3,113 µs (79.6 %) | 735 µs (18.8 %) | 3,847 µs | 63 µs (1.6 %) | 12 % | 87 % | 1 % | 3,503 µs | 493 µs | 653 µs |
| c8-t32-a2 | 2,715/s | 5,337 µs (58.9 %) | 3,676 µs (40.5 %) | 9,013 µs | 53 µs (0.6 %) | 7 % | 92 % | 1 % | 9,248 µs | 355 µs | 458 µs |
| c1-t32-a1 | 2,945/s | 3,340 µs (43.0 %) | 4,328 µs (55.7 %) | 7,668 µs | 101 µs (1.3 %) | 6 % | 94 % | 0 % | 7,708 µs | 1,126 µs | 347 µs |
| c1-t32-b1 | 1,930/s | 1,067 µs (38.1 %) | 1,390 µs (49.6 %) | 2,457 µs | 346 µs (12.3 %) | 13 % | 45 % | 43 % | 2,904 µs | 2,679 µs | 2,472 µs |
| c1-t32-b2 | 2,299/s | 731 µs (37.9 %) | 941 µs (48.7 %) | 1,672 µs | 259 µs (13.4 %) | 21 % | 38 % | 41 % | 2,098 µs | 2,792 µs | 2,161 µs |
| c1-t32-a2 | 2,932/s | 3,373 µs (43.3 %) | 4,321 µs (55.5 %) | 7,694 µs | 94 µs (1.2 %) | 6 % | 94 % | 0 % | 7,739 µs | 1,139 µs | 348 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 1,300/s | 747 µs | 18,345/s | 1,284 B | 22.5 MiB/s | 9 rolls | 314 syncs | 20,120 µs | 23.4 % of the window |
| c4-t32-b1 | 2,044/s | 471 µs | 8,455/s | 2,595 B | 20.9 MiB/s | 9 rolls | 457 syncs | 11,328 µs | 19.2 % of the window |
| c4-t32-a2 | 1,068/s | 909 µs | 18,366/s | 1,209 B | 21.2 MiB/s | 9 rolls | 268 syncs | 26,881 µs | 26.7 % of the window |
| c4-t32-b2 | 2,578/s | 369 µs | 8,196/s | 2,908 B | 22.7 MiB/s | 10 rolls | 438 syncs | 7,659 µs | 12.4 % of the window |
| c8-t32-a1 | 1,199/s | 799 µs | 25,628/s | 877 B | 21.4 MiB/s | 9 rolls | 295 syncs | 22,631 µs | 24.7 % of the window |
| c8-t32-b1 | 2,225/s | 405 µs | 25,964/s | 1,135 B | 28.1 MiB/s | 12 rolls | 390 syncs | 11,998 µs | 17.3 % of the window |
| c8-t32-b2 | 2,151/s | 428 µs | 33,403/s | 934 B | 29.8 MiB/s | 12 rolls | 315 syncs | 14,596 µs | 17.0 % of the window |
| c8-t32-a2 | 936/s | 1,045 µs | 25,243/s | 811 B | 19.5 MiB/s | 8 rolls | 287 syncs | 25,251 µs | 26.8 % of the window |
| c1-t32-a1 | 213/s | 4,677 µs | 11,577/s | 1,771 B | 19.6 MiB/s | 9 rolls | 351 syncs | 15,926 µs | 20.7 % of the window |
| c1-t32-b1 | 1,226/s | 766 µs | 3,494/s | 3,908 B | 13.0 MiB/s | 5 rolls | 275 syncs | 8,847 µs | 9.0 % of the window |
| c1-t32-b2 | 1,562/s | 556 µs | 3,553/s | 4,446 B | 15.1 MiB/s | 7 rolls | 324 syncs | 6,645 µs | 8.0 % of the window |
| c1-t32-a2 | 214/s | 4,659 µs | 11,526/s | 1,774 B | 19.5 MiB/s | 8 rolls | 346 syncs | 17,547 µs | 22.5 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c4-t32-a1 | log sync | 94.7 % of events, 22 % of time | 2.5 % of events, 6 % of time | 2.4 % of events, 37 % of time | 0.3 % of events, 13 % of time | 0.0 % of events, 22 % of time |
| c4-t32-a1 | `w3_sync_wait` | 60.5 % of events, 1 % of time | 11.0 % of events, 7 % of time | 26.6 % of events, 72 % of time | 1.8 % of events, 16 % of time | 0.0 % of events, 5 % of time |
| c4-t32-a1 | `w4_sync` | 88.4 % of events, 5 % of time | 7.1 % of events, 5 % of time | 2.9 % of events, 11 % of time | 1.2 % of events, 14 % of time | 0.3 % of events, 65 % of time |
| c4-t32-b1 | log sync | 95.7 % of events, 32 % of time | 2.4 % of events, 10 % of time | 1.7 % of events, 44 % of time | 0.2 % of events, 14 % of time | 0.0 % of events, 0 % of time |
| c4-t32-b1 | `w3_sync_wait` | 80.5 % of events, 5 % of time | 14.1 % of events, 27 % of time | 4.7 % of events, 48 % of time | 0.7 % of events, 20 % of time | 0.0 % of events, 0 % of time |
| c4-t32-b1 | `w4_sync` | 93.7 % of events, 22 % of time | 3.7 % of events, 11 % of time | 2.2 % of events, 37 % of time | 0.4 % of events, 30 % of time | 0.0 % of events, 0 % of time |
| c4-t32-a2 | log sync | 92.9 % of events, 18 % of time | 3.8 % of events, 8 % of time | 2.9 % of events, 39 % of time | 0.3 % of events, 17 % of time | 0.0 % of events, 17 % of time |
| c4-t32-a2 | `w3_sync_wait` | 53.1 % of events, 1 % of time | 17.0 % of events, 9 % of time | 27.6 % of events, 66 % of time | 2.3 % of events, 20 % of time | 0.1 % of events, 4 % of time |
| c4-t32-a2 | `w4_sync` | 84.9 % of events, 5 % of time | 9.6 % of events, 7 % of time | 3.7 % of events, 14 % of time | 1.5 % of events, 26 % of time | 0.3 % of events, 48 % of time |
| c4-t32-b2 | log sync | 95.8 % of events, 38 % of time | 2.7 % of events, 13 % of time | 1.5 % of events, 47 % of time | 0.0 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c4-t32-b2 | `w3_sync_wait` | 87.6 % of events, 9 % of time | 8.6 % of events, 28 % of time | 3.7 % of events, 60 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c4-t32-b2 | `w4_sync` | 95.0 % of events, 35 % of time | 3.3 % of events, 15 % of time | 1.6 % of events, 44 % of time | 0.1 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| c8-t32-a1 | log sync | 93.3 % of events, 18 % of time | 3.6 % of events, 8 % of time | 2.7 % of events, 40 % of time | 0.3 % of events, 16 % of time | 0.0 % of events, 19 % of time |
| c8-t32-a1 | `w3_sync_wait` | 53.5 % of events, 1 % of time | 14.3 % of events, 7 % of time | 30.2 % of events, 72 % of time | 1.9 % of events, 17 % of time | 0.0 % of events, 4 % of time |
| c8-t32-a1 | `w4_sync` | 87.7 % of events, 5 % of time | 8.0 % of events, 5 % of time | 2.8 % of events, 11 % of time | 1.2 % of events, 21 % of time | 0.3 % of events, 58 % of time |
| c8-t32-b1 | log sync | 94.6 % of events, 32 % of time | 3.7 % of events, 14 % of time | 1.6 % of events, 43 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 0 % of time |
| c8-t32-b1 | `w3_sync_wait` | 67.0 % of events, 2 % of time | 14.1 % of events, 17 % of time | 17.9 % of events, 71 % of time | 0.9 % of events, 11 % of time | 0.0 % of events, 0 % of time |
| c8-t32-b1 | `w4_sync` | 92.1 % of events, 22 % of time | 5.4 % of events, 14 % of time | 2.0 % of events, 34 % of time | 0.5 % of events, 30 % of time | 0.0 % of events, 0 % of time |
| c8-t32-b2 | log sync | 94.8 % of events, 32 % of time | 3.5 % of events, 12 % of time | 1.6 % of events, 43 % of time | 0.2 % of events, 13 % of time | 0.0 % of events, 0 % of time |
| c8-t32-b2 | `w3_sync_wait` | 63.2 % of events, 1 % of time | 15.0 % of events, 11 % of time | 20.6 % of events, 74 % of time | 1.2 % of events, 14 % of time | 0.0 % of events, 0 % of time |
| c8-t32-b2 | `w4_sync` | 91.8 % of events, 22 % of time | 5.6 % of events, 12 % of time | 2.0 % of events, 31 % of time | 0.6 % of events, 34 % of time | 0.0 % of events, 0 % of time |
| c8-t32-a2 | log sync | 90.0 % of events, 13 % of time | 6.0 % of events, 9 % of time | 3.5 % of events, 39 % of time | 0.5 % of events, 17 % of time | 0.0 % of events, 22 % of time |
| c8-t32-a2 | `w3_sync_wait` | 48.0 % of events, 1 % of time | 19.0 % of events, 8 % of time | 30.4 % of events, 63 % of time | 2.5 % of events, 19 % of time | 0.1 % of events, 9 % of time |
| c8-t32-a2 | `w4_sync` | 82.3 % of events, 4 % of time | 10.6 % of events, 5 % of time | 5.3 % of events, 17 % of time | 1.5 % of events, 18 % of time | 0.3 % of events, 57 % of time |
| c1-t32-a1 | log sync | 1.9 % of events, 0 % of time | 90.8 % of events, 63 % of time | 6.6 % of events, 18 % of time | 0.6 % of events, 7 % of time | 0.1 % of events, 12 % of time |
| c1-t32-a1 | `w3_sync_wait` | 23.0 % of events, 1 % of time | 70.9 % of events, 45 % of time | 5.2 % of events, 17 % of time | 0.6 % of events, 10 % of time | 0.2 % of events, 26 % of time |
| c1-t32-a1 | `w4_sync` | 1.0 % of events, 0 % of time | 91.9 % of events, 67 % of time | 6.5 % of events, 19 % of time | 0.6 % of events, 8 % of time | 0.1 % of events, 7 % of time |
| c1-t32-b1 | log sync | 80.0 % of events, 32 % of time | 17.5 % of events, 26 % of time | 2.4 % of events, 36 % of time | 0.1 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c1-t32-b1 | `w3_sync_wait` | 73.8 % of events, 13 % of time | 22.6 % of events, 45 % of time | 3.3 % of events, 36 % of time | 0.2 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| c1-t32-b1 | `w4_sync` | 67.0 % of events, 15 % of time | 29.7 % of events, 52 % of time | 3.0 % of events, 26 % of time | 0.3 % of events, 7 % of time | 0.0 % of events, 0 % of time |
| c1-t32-b2 | log sync | 86.9 % of events, 43 % of time | 11.8 % of events, 27 % of time | 1.2 % of events, 25 % of time | 0.1 % of events, 4 % of time | 0.0 % of events, 0 % of time |
| c1-t32-b2 | `w3_sync_wait` | 80.4 % of events, 19 % of time | 17.8 % of events, 50 % of time | 1.7 % of events, 26 % of time | 0.1 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c1-t32-b2 | `w4_sync` | 76.7 % of events, 23 % of time | 21.9 % of events, 57 % of time | 1.3 % of events, 17 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c1-t32-a2 | log sync | 2.8 % of events, 0 % of time | 90.0 % of events, 61 % of time | 6.2 % of events, 17 % of time | 0.8 % of events, 7 % of time | 0.1 % of events, 15 % of time |
| c1-t32-a2 | `w3_sync_wait` | 23.1 % of events, 1 % of time | 71.0 % of events, 43 % of time | 5.1 % of events, 16 % of time | 0.5 % of events, 6 % of time | 0.3 % of events, 34 % of time |
| c1-t32-a2 | `w4_sync` | 1.2 % of events, 0 % of time | 91.7 % of events, 67 % of time | 6.1 % of events, 18 % of time | 0.9 % of events, 9 % of time | 0.1 % of events, 7 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 958 syncs (2.7 %) | 72.6 % | 248 syncs (25.9 %) | 33241 syncs (94.7 %) | 601 syncs (1.8 %) | 3.0 % | 42.4 % |
| c4-t32-b1 | 1040 syncs (1.9 %) | 57.3 % | 254 syncs (24.4 %) | 52825 syncs (95.7 %) | 1470 syncs (2.8 %) | 3.5 % | 46.9 % |
| c4-t32-a2 | 957 syncs (3.3 %) | 73.7 % | 265 syncs (27.7 %) | 26788 syncs (92.9 %) | 514 syncs (1.9 %) | 3.0 % | 42.9 % |
| c4-t32-b2 | 1102 syncs (1.6 %) | 49.4 % | 217 syncs (19.7 %) | 66653 syncs (95.8 %) | 1583 syncs (2.4 %) | 3.0 % | 39.0 % |
| c8-t32-a1 | 982 syncs (3.0 %) | 74.5 % | 232 syncs (23.6 %) | 30232 syncs (93.3 %) | 812 syncs (2.7 %) | 3.8 % | 42.6 % |
| c8-t32-b1 | 1028 syncs (1.7 %) | 53.7 % | 248 syncs (24.1 %) | 56850 syncs (94.6 %) | 869 syncs (1.5 %) | 2.1 % | 41.0 % |
| c8-t32-b2 | 1012 syncs (1.7 %) | 55.6 % | 231 syncs (22.8 %) | 55048 syncs (94.8 %) | 765 syncs (1.4 %) | 1.9 % | 36.1 % |
| c8-t32-a2 | 1015 syncs (4.0 %) | 78.1 % | 305 syncs (30.0 %) | 22741 syncs (90.0 %) | 656 syncs (2.9 %) | 4.2 % | 44.3 % |
| c1-t32-a1 | 419 syncs (7.3 %) | 36.9 % | 200 syncs (47.7 %) | 112 syncs (1.9 %) | 7 syncs (6.2 %) | 15.5 % | 42.0 % |
| c1-t32-b1 | 854 syncs (2.6 %) | 41.4 % | 129 syncs (15.1 %) | 26470 syncs (80.0 %) | 577 syncs (2.2 %) | 3.3 % | 25.7 % |
| c1-t32-b2 | 547 syncs (1.3 %) | 29.4 % | 128 syncs (23.4 %) | 36659 syncs (86.9 %) | 737 syncs (2.0 %) | 2.8 % | 27.6 % |
| c1-t32-a2 | 415 syncs (7.2 %) | 38.5 % | 193 syncs (46.5 %) | 161 syncs (2.8 %) | 15 syncs (9.3 %) | 15.7 % | 43.5 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 851 syncs, 167 of them beside | 97 syncs, 79 of them beside | 10 syncs, 2 of them beside | 6,250 µs | 576 µs | 25.3 % | 77.1 % of what it was |
| c4-t32-b1 | 940 syncs, 200 of them beside | 100 syncs, 54 of them beside | 0 syncs, 0 of them beside | 2,896 µs | 381 µs | 21.8 % | 81.0 % of what it was |
| c4-t32-a2 | 850 syncs, 176 of them beside | 98 syncs, 87 of them beside | 9 syncs, 2 of them beside | 8,608 µs | 671 µs | 28.4 % | 73.8 % of what it was |
| c4-t32-b2 | 1078 syncs, 195 of them beside | 24 syncs, 22 of them beside | 0 syncs, 0 of them beside | 1,839 µs | 324 µs | 14.7 % | 87.9 % of what it was |
| c8-t32-a1 | 884 syncs, 161 of them beside | 90 syncs, 70 of them beside | 8 syncs, 1 of them beside | 5,737 µs | 605 µs | 27.1 % | 75.8 % of what it was |
| c8-t32-b1 | 950 syncs, 195 of them beside | 78 syncs, 53 of them beside | 0 syncs, 0 of them beside | 3,803 µs | 331 µs | 20.0 % | 81.8 % of what it was |
| c8-t32-b2 | 923 syncs, 175 of them beside | 89 syncs, 56 of them beside | 0 syncs, 0 of them beside | 4,432 µs | 352 µs | 19.3 % | 82.2 % of what it was |
| c8-t32-a2 | 892 syncs, 213 of them beside | 114 syncs, 88 of them beside | 9 syncs, 4 of them beside | 7,651 µs | 756 µs | 30.7 % | 72.4 % of what it was |
| c1-t32-a1 | 378 syncs, 170 of them beside | 34 syncs, 29 of them beside | 7 syncs, 1 of them beside | 7,091 µs | 4,235 µs | 23.4 % | 90.6 % of what it was |
| c1-t32-b1 | 810 syncs, 109 of them beside | 44 syncs, 20 of them beside | 0 syncs, 0 of them beside | 2,457 µs | 708 µs | 10.6 % | 92.5 % of what it was |
| c1-t32-b2 | 511 syncs, 120 of them beside | 36 syncs, 8 of them beside | 0 syncs, 0 of them beside | 2,049 µs | 513 µs | 10.2 % | 92.4 % of what it was |
| c1-t32-a2 | 360 syncs, 159 of them beside | 47 syncs, 32 of them beside | 8 syncs, 2 of them beside | 6,788 µs | 4,263 µs | 22.8 % | 91.5 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c4-t32-a1 | 16,243 B | 58,876 B | 31,923 B | 150,931 B |
| c4-t32-b1 | 10,324 B | 17,963 B | 19,224 B | 50,909 B |
| c4-t32-a2 | 18,150 B | 56,651 B | 39,467 B | 173,061 B |
| c4-t32-b2 | 9,012 B | 15,302 B | 12,055 B | 63,707 B |
| c8-t32-a1 | 17,211 B | 42,717 B | 27,261 B | 128,389 B |
| c8-t32-b1 | 12,601 B | 22,093 B | 24,795 B | 86,923 B |
| c8-t32-b2 | 13,810 B | 23,874 B | 26,461 B | 110,208 B |
| c8-t32-a2 | 19,201 B | 37,984 B | 49,587 B | 122,317 B |
| c1-t32-a1 | 53,834 B | 95,697 B | 115,105 B | 120,449 B |
| c1-t32-b1 | 8,909 B | 20,360 B | 17,212 B | 31,050 B |
| c1-t32-b2 | 8,673 B | 19,629 B | 19,985 B | 19,998 B |
| c1-t32-a2 | 45,271 B | 96,032 B | 113,629 B | 99,077 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c4-t32-a1 | CPU 2 | 12.5 ms/s | 30 µs |
| c4-t32-b1 | CPU 1 | 17.2 ms/s | 14 µs |
| c4-t32-a2 | CPU 3 | 10.5 ms/s | 26 µs |
| c4-t32-b2 | CPU 0 | 20.8 ms/s | 12 µs |
| c8-t32-a1 | CPU 4 | 12.3 ms/s | 8 µs |
| c8-t32-b1 | CPU 5 | 22.2 ms/s | 6 µs |
| c8-t32-b2 | CPU 1 | 22.6 ms/s | 7 µs |
| c8-t32-a2 | CPU 2 | 10.2 ms/s | 8 µs |
| c1-t32-a1 | CPU 0 | 3.6 ms/s | 2,946 µs |
| c1-t32-b1 | CPU 0 | 6.8 ms/s | 293 µs |
| c1-t32-b2 | CPU 0 | 7.8 ms/s | 227 µs |
| c1-t32-a2 | CPU 0 | 3.7 ms/s | 2,941 µs |

## classes.py

### The two spans a commit, by the class of the event they were spent in (estimated split of an exact sum)

| cell | `w3_sync_wait` + `w4_sync` | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a1 | 7,127 µs | 630 µs (8.8 %) | 3,345 µs (46.9 %) | 1,071 µs (15.0 %) | 2,081 µs (29.2 %) |
| c4-t32-b1 | 1,846 µs | 597 µs (32.3 %) | 808 µs (43.8 %) | 441 µs (23.9 %) | 0 µs (0.0 %) |
| c4-t32-a2 | 8,085 µs | 871 µs (10.8 %) | 3,536 µs (43.7 %) | 1,847 µs (22.8 %) | 1,831 µs (22.7 %) |
| c4-t32-b2 | 1,097 µs | 461 µs (42.0 %) | 593 µs (54.0 %) | 43 µs (3.9 %) | 0 µs (0.0 %) |
| c8-t32-a1 | 7,724 µs | 654 µs (8.5 %) | 3,745 µs (48.5 %) | 1,424 µs (18.4 %) | 1,900 µs (24.6 %) |
| c8-t32-b1 | 3,386 µs | 737 µs (21.8 %) | 2,141 µs (63.2 %) | 508 µs (15.0 %) | 0 µs (0.0 %) |
| c8-t32-b2 | 3,847 µs | 636 µs (16.5 %) | 2,540 µs (66.0 %) | 671 µs (17.4 %) | 0 µs (0.0 %) |
| c8-t32-a2 | 9,013 µs | 773 µs (8.6 %) | 3,993 µs (44.3 %) | 1,672 µs (18.5 %) | 2,574 µs (28.6 %) |
| c1-t32-a1 | 7,668 µs | 4,434 µs (57.8 %) | 1,385 µs (18.1 %) | 670 µs (8.7 %) | 1,179 µs (15.4 %) |
| c1-t32-b1 | 2,457 µs | 1,562 µs (63.6 %) | 739 µs (30.1 %) | 156 µs (6.3 %) | 0 µs (0.0 %) |
| c1-t32-b2 | 1,672 µs | 1,255 µs (75.1 %) | 355 µs (21.3 %) | 61 µs (3.7 %) | 0 µs (0.0 %) |
| c1-t32-a2 | 7,694 µs | 4,366 µs (56.7 %) | 1,304 µs (17.0 %) | 599 µs (7.8 %) | 1,425 µs (18.5 %) |

### The same split's bounds: each event at its bucket's lower edge, or at its upper (and never beyond the exact sum less the other classes' lower edges)

| cell | in events of under 8.2 ms | in events of 8.2 to 16.4 ms | in events of 16.4 to 262 ms | in events of 262 ms and over |
|---|---|---|---|---|
| c4-t32-a1 | 6.5 to 13.0 % | 34.0 to 53.9 % | 11.0 to 22.1 % | 22.0 to 34.0 % |
| c4-t32-b1 | 22.5 to 45.1 % | 30.6 to 58.5 % | 16.6 to 33.3 % | 0.0 to 0.0 % |
| c4-t32-a2 | 7.5 to 15.0 % | 31.7 to 50.7 % | 15.9 to 31.7 % | 15.0 to 29.9 % |
| c4-t32-b2 | 30.9 to 57.3 % | 39.8 to 66.2 % | 2.9 to 5.8 % | 0.0 to 0.0 % |
| c8-t32-a1 | 6.1 to 12.2 % | 35.1 to 55.1 % | 13.2 to 26.5 % | 17.5 to 30.3 % |
| c8-t32-b1 | 16.4 to 32.7 % | 48.2 to 71.7 % | 11.2 to 22.5 % | 0.0 to 0.0 % |
| c8-t32-b2 | 11.9 to 23.7 % | 48.1 to 73.9 % | 12.5 to 25.0 % | 0.0 to 0.0 % |
| c8-t32-a2 | 6.2 to 12.4 % | 32.4 to 52.8 % | 13.4 to 26.9 % | 20.3 to 36.2 % |
| c1-t32-a1 | 39.6 to 70.4 % | 12.5 to 24.9 % | 6.1 to 12.2 % | 11.0 to 22.0 % |
| c1-t32-b1 | 44.0 to 74.7 % | 21.0 to 41.9 % | 4.4 to 8.8 % | 0.0 to 0.0 % |
| c1-t32-b2 | 51.5 to 82.8 % | 14.7 to 29.4 % | 2.5 to 5.1 % | 0.0 to 0.0 % |
| c1-t32-a2 | 39.6 to 68.8 % | 12.0 to 23.9 % | 5.4 to 10.9 % | 13.8 to 26.6 % |

### Log syncs of each class begun beside a data-file sync

| cell | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|
| c4-t32-a1 | 601 of 33241 syncs (1.8 %) | 211 of 889 syncs (23.7 %) | 167 of 851 syncs (19.6 %) | 79 of 97 syncs (81.4 %) | 2 of 10 syncs (20.0 %) |
| c4-t32-b1 | 1470 of 52825 syncs (2.8 %) | 234 of 1333 syncs (17.6 %) | 200 of 940 syncs (21.3 %) | 54 of 100 syncs (54.0 %) | 0 of 0 syncs |
| c4-t32-a2 | 514 of 26788 syncs (1.9 %) | 85 of 1090 syncs (7.8 %) | 176 of 850 syncs (20.7 %) | 87 of 98 syncs (88.8 %) | 2 of 9 syncs (22.2 %) |
| c4-t32-b2 | 1583 of 66653 syncs (2.4 %) | 260 of 1851 syncs (14.0 %) | 195 of 1078 syncs (18.1 %) | 22 of 24 syncs (91.7 %) | 0 of 0 syncs |
| c8-t32-a1 | 812 of 30232 syncs (2.7 %) | 177 of 1172 syncs (15.1 %) | 161 of 884 syncs (18.2 %) | 70 of 90 syncs (77.8 %) | 1 of 8 syncs (12.5 %) |
| c8-t32-b1 | 869 of 56850 syncs (1.5 %) | 161 of 2212 syncs (7.3 %) | 195 of 950 syncs (20.5 %) | 53 of 78 syncs (67.9 %) | 0 of 0 syncs |
| c8-t32-b2 | 765 of 55048 syncs (1.4 %) | 89 of 2029 syncs (4.4 %) | 175 of 923 syncs (19.0 %) | 56 of 89 syncs (62.9 %) | 0 of 0 syncs |
| c8-t32-a2 | 656 of 22741 syncs (2.9 %) | 97 of 1508 syncs (6.4 %) | 213 of 892 syncs (23.9 %) | 88 of 114 syncs (77.2 %) | 4 of 9 syncs (44.4 %) |
| c1-t32-a1 | 7 of 112 syncs (6.2 %) | 681 of 5214 syncs (13.1 %) | 170 of 378 syncs (45.0 %) | 29 of 34 syncs (85.3 %) | 1 of 7 syncs (14.3 %) |
| c1-t32-b1 | 577 of 26470 syncs (2.2 %) | 384 of 5779 syncs (6.6 %) | 109 of 810 syncs (13.5 %) | 20 of 44 syncs (45.5 %) | 0 of 0 syncs |
| c1-t32-b2 | 737 of 36659 syncs (2.0 %) | 297 of 4976 syncs (6.0 %) | 120 of 511 syncs (23.5 %) | 8 of 36 syncs (22.2 %) | 0 of 0 syncs |
| c1-t32-a2 | 15 of 161 syncs (9.3 %) | 695 of 5190 syncs (13.4 %) | 159 of 360 syncs (44.2 %) | 32 of 47 syncs (68.1 %) | 2 of 8 syncs (25.0 %) |

### Second by second: the 8.2 to 16.4 ms syncs beside a body's build, the checkpoint's seconds, the roll

| cell | body seconds | log syncs of 8.2 to 16.4 ms in them | the other seconds | in them | seconds of 10 data-file syncs and over | data-file syncs in one | log syncs in one | log syncs in another second | the rolls' hold, summed | a roll's sync, mean | the next body at the roll: ready, waited for, built inline |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 20 seconds | 560 syncs, 28.0 a second, 2.13 % of the log syncs there | 7 seconds | 291 syncs, 41.6 a second, 3.31 % of the log syncs there | 9 seconds | 10 to 59 syncs | 60 to 2,179 syncs | 181 to 2,595 syncs | 51,488 µs | 16 µs | 9, 0, 0 rolls |
| c4-t32-b1 | 0 seconds | - | 27 seconds | 940 syncs, 34.8 a second, 1.70 % of the log syncs there | 12 seconds | 12 to 82 syncs | 372 to 3,796 syncs | 1,596 to 4,100 syncs | 10,261 µs | 41 µs | 9, 0, 0 rolls |
| c4-t32-a2 | 17 seconds | 452 syncs, 26.6 a second, 2.67 % of the log syncs there | 10 seconds | 398 syncs, 39.8 a second, 3.35 % of the log syncs there | 11 seconds | 10 to 42 syncs | 43 to 2,065 syncs | 0 to 3,295 syncs | 83,765 µs | 21 µs | 9, 0, 0 rolls |
| c4-t32-b2 | 0 seconds | - | 27 seconds | 1078 syncs, 39.9 a second, 1.55 % of the log syncs there | 10 seconds | 21 to 75 syncs | 1,329 to 2,665 syncs | 2,600 to 3,087 syncs | 8,152 µs | 13 µs | 10, 0, 0 rolls |
| c8-t32-a1 | 15 seconds | 401 syncs, 26.7 a second, 2.74 % of the log syncs there | 12 seconds | 483 syncs, 40.2 a second, 2.72 % of the log syncs there | 7 seconds | 10 to 64 syncs | 59 to 1,721 syncs | 4 to 2,750 syncs | 25,416 µs | 44 µs | 9, 0, 0 rolls |
| c8-t32-b1 | 0 seconds | - | 27 seconds | 950 syncs, 35.2 a second, 1.58 % of the log syncs there | 11 seconds | 14 to 59 syncs | 421 to 2,348 syncs | 2,188 to 3,009 syncs | 167,776 µs | 13 µs | 12, 0, 0 rolls |
| c8-t32-b2 | 0 seconds | - | 27 seconds | 923 syncs, 34.2 a second, 1.59 % of the log syncs there | 10 seconds | 13 to 53 syncs | 348 to 2,307 syncs | 2,126 to 2,927 syncs | 53,330 µs | 946 µs | 12, 0, 0 rolls |
| c8-t32-a2 | 18 seconds | 500 syncs, 27.8 a second, 3.36 % of the log syncs there | 9 seconds | 392 syncs, 43.6 a second, 3.78 % of the log syncs there | 7 seconds | 16 to 69 syncs | 43 to 1,440 syncs | 17 to 2,835 syncs | 50,120 µs | 204 µs | 8, 0, 0 rolls |
| c1-t32-a1 | 14 seconds | 154 syncs, 11.0 a second, 5.68 % of the log syncs there | 13 seconds | 224 syncs, 17.2 a second, 7.38 % of the log syncs there | 12 seconds | 10 to 54 syncs | 119 to 256 syncs | 148 to 283 syncs | 15,809 µs | 18 µs | 9, 0, 0 rolls |
| c1-t32-b1 | 0 seconds | - | 27 seconds | 810 syncs, 30.0 a second, 2.45 % of the log syncs there | 8 seconds | 24 to 45 syncs | 236 to 1,634 syncs | 373 to 2,147 syncs | 14,155 µs | 77 µs | 5, 0, 0 rolls |
| c1-t32-b2 | 0 seconds | - | 27 seconds | 511 syncs, 18.9 a second, 1.21 % of the log syncs there | 9 seconds | 15 to 104 syncs | 728 to 1,664 syncs | 397 to 2,149 syncs | 11,247 µs | 173 µs | 7, 0, 0 rolls |
| c1-t32-a2 | 16 seconds | 176 syncs, 11.0 a second, 5.62 % of the log syncs there | 11 seconds | 184 syncs, 16.7 a second, 6.98 % of the log syncs there | 9 seconds | 16 to 56 syncs | 120 to 251 syncs | 110 to 291 syncs | 42,020 µs | 24 µs | 8, 0, 0 rolls |

## Rolls and the longest syncs, second by second (rollsync.py)

| cell | rolls | syncs of 262 ms and over | each second, three counts: rolls / syncs of 262 ms and over / syncs of 16.4 to 262 ms | each long sync's place, as a fraction of its segment's seconds (0 the roll, 0.5 the body's ask, 1 the next roll) |
|---|---|---|---|---|
| c4-t32-a1 | 9 rolls | 10 syncs | 0/0/0 0/1/7 1/0/5 0/0/0 0/1/0 1/0/0 0/0/10 0/1/0 1/0/8 0/0/10 1/1/0 0/0/9 1/1/3 0/0/0 0/1/0 1/0/0 0/1/7 1/0/3 0/0/0 0/1/0 1/0/0 0/1/11 1/0/6 0/0/0 0/0/0 0/1/0 0/0/18 | before the first roll, 0.67, 0.67, 0.00, 0.00, 0.67, 0.50, 0.67, 0.50, 1.50 |
| c4-t32-b1 | 9 rolls | 0 syncs | 1/0/0 0/0/4 1/0/0 0/0/0 0/0/0 1/0/1 0/0/6 0/0/4 1/0/0 0/0/0 0/0/0 0/0/6 1/0/15 0/0/12 0/0/8 1/0/4 0/0/8 0/0/0 1/0/0 0/0/0 0/0/0 0/0/10 1/0/1 0/0/1 0/0/0 1/0/1 0/0/19 | - |
| c4-t32-a2 | 9 rolls | 9 syncs | 0/1/7 0/0/4 1/0/2 0/1/0 0/0/2 0/0/18 1/0/12 0/1/3 0/0/0 0/0/0 0/1/12 1/0/1 1/0/0 0/1/0 0/0/0 1/0/10 0/1/0 1/0/0 0/0/0 0/1/2 1/0/10 0/0/2 1/1/0 0/0/0 0/1/3 0/0/9 1/0/1 | before the first roll, 0.25, 0.20, 0.80, 0.33, 0.50, 0.67, 0.00, 0.50 |
| c4-t32-b2 | 10 rolls | 0 syncs | 1/0/0 0/0/0 0/0/0 1/0/6 0/0/0 0/0/0 1/0/0 0/0/0 0/0/3 1/0/0 0/0/0 0/0/0 1/0/0 0/0/4 1/0/0 0/0/0 0/0/2 1/0/0 0/0/6 0/0/0 1/0/0 0/0/0 0/0/0 1/0/3 0/0/0 0/0/0 1/0/0 | - |
| c8-t32-a1 | 9 rolls | 8 syncs | 0/1/1 0/0/0 1/0/2 0/0/8 0/1/3 1/0/0 0/0/0 0/1/12 1/0/7 0/1/0 1/0/0 0/0/0 0/0/2 0/0/2 0/1/6 0/0/17 1/0/7 0/1/0 1/0/5 0/0/0 0/1/0 1/0/0 0/0/0 0/1/11 1/0/5 1/0/2 0/0/0 | before the first roll, 0.67, 0.67, 0.50, 0.67, 0.50, 0.67, 0.67 |
| c8-t32-b1 | 12 rolls | 0 syncs | 1/0/1 0/0/2 1/0/10 0/0/0 1/0/0 0/0/0 0/0/1 1/0/8 0/0/0 1/0/3 0/0/20 1/0/2 0/0/10 1/0/0 0/0/0 1/0/0 0/0/0 1/0/10 0/0/0 1/0/0 0/0/0 0/0/1 1/0/10 0/0/0 1/0/0 0/0/0 0/0/0 | - |
| c8-t32-b2 | 12 rolls | 0 syncs | 1/0/0 0/0/0 0/0/2 1/0/10 0/0/0 1/0/0 0/0/0 1/0/0 0/0/10 1/0/0 0/0/0 1/0/2 0/0/0 1/0/8 0/0/0 1/0/0 0/0/0 0/0/1 1/0/12 0/0/4 1/0/0 0/0/0 0/0/1 1/0/9 0/0/23 1/0/7 0/0/0 | - |
| c8-t32-a2 | 8 rolls | 9 syncs | 0/0/1 0/0/0 0/1/8 0/0/16 0/0/5 1/1/1 0/0/19 1/0/10 0/0/0 0/1/0 0/0/0 1/0/0 0/0/16 0/1/8 0/0/8 0/1/2 1/0/0 0/0/4 1/1/2 0/0/0 0/1/0 1/0/0 0/0/7 0/1/4 1/0/2 1/1/1 0/0/0 | before the first roll, 0.00, 0.50, 0.40, 0.80, 0.00, 0.67, 0.67, 0.00 |
| c1-t32-a1 | 9 rolls | 7 syncs | 1/0/0 0/0/4 0/1/2 1/0/0 0/0/0 0/1/0 1/0/2 0/0/2 0/1/0 0/0/0 1/0/1 0/0/2 0/1/1 1/0/2 0/0/0 0/1/1 1/0/5 0/0/2 0/1/0 1/0/0 0/0/0 0/0/5 0/0/2 1/0/0 0/1/0 0/0/0 1/0/3 | 0.67, 0.67, 0.50, 0.67, 0.67, 0.67, 0.33 |
| c1-t32-b1 | 5 rolls | 0 syncs | 0/0/0 0/0/0 0/0/0 1/0/0 0/0/1 0/0/0 0/0/1 1/0/0 0/0/0 0/0/2 0/0/0 0/0/4 1/0/14 0/0/0 0/0/2 0/0/0 0/0/0 0/0/0 1/0/3 0/0/14 0/0/1 0/0/0 0/0/0 0/0/2 1/0/0 0/0/0 0/0/0 | - |
| c1-t32-b2 | 7 rolls | 0 syncs | 1/0/0 0/0/0 0/0/0 1/0/4 0/0/0 0/0/0 0/0/0 1/0/0 0/0/0 0/0/0 0/0/0 1/0/0 0/0/0 0/0/1 0/0/1 0/0/0 1/0/0 0/0/0 0/0/1 0/0/0 1/0/0 0/0/0 0/0/1 0/0/8 0/0/20 1/0/0 0/0/0 | - |
| c1-t32-a2 | 8 rolls | 8 syncs | 0/0/0 0/1/4 1/0/0 0/0/2 0/1/0 0/0/0 1/0/3 0/0/2 0/1/0 1/0/0 0/0/0 0/1/0 1/0/2 0/0/1 0/1/0 0/0/12 1/0/13 0/0/0 0/1/1 1/0/0 0/0/0 0/1/0 1/0/2 0/0/2 0/1/0 0/0/0 1/0/3 | before the first roll, 0.50, 0.67, 0.67, 0.50, 0.67, 0.67, 0.50 |

## Waits (last run) (gcwaits.py; the window in s, the exact figures in µs an operation)

| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 28 | 8633 (0) | Commit 74 %, CPU 19 %, Application 6 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 19 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 19 %, 1: 18 %, 2: 18 %, 3: 20 % | 7036, 683, 482 |
| c4-t32-b1 | 28 | 8687 (385) | CPU 63 %, Commit 20 %, Application 16 %, System I/O 1 % | cpu.on_cpu 63 %, commit.wal_flush 20 %, app.lock_wait 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 5 %, 1: 5 %, 2: 5 %, 3: 5 % | 1904, 1125, 1480 |
| c4-t32-a2 | 28 | 8643 (33) | Commit 76 %, CPU 18 %, Application 5 %, System I/O 1 % | commit.wal_flush 76 %, cpu.on_cpu 18 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 17 %, 1: 21 %, 2: 17 %, 3: 22 % | 7534, 673, 488 |
| c4-t32-b2 | 28 | 8627 (187) | CPU 65 %, Application 18 %, Commit 16 %, System I/O 0 % | cpu.on_cpu 65 %, app.lock_wait 18 %, commit.wal_flush 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 4 %, 1: 4 %, 2: 5 %, 3: 4 % | 1498, 1116, 1507 |
| c8-t32-a1 | 28 | 8380 (32) | Commit 77 %, CPU 16 %, Application 6 %, System I/O 1 % | commit.wal_flush 77 %, cpu.on_cpu 16 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 11 %, 1: 9 %, 2: 9 %, 3: 8 %, 4: 10 %, 5: 10 %, 6: 9 %, 7: 10 % | 7775, 371, 480 |
| c8-t32-b1 | 28 | 7978 (56) | Commit 53 %, CPU 34 %, Application 12 %, System I/O 1 % | commit.wal_flush 53 %, cpu.on_cpu 34 %, app.lock_wait 12 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 6 %, 1: 7 %, 2: 7 %, 3: 7 %, 4: 7 %, 5: 6 %, 6: 7 %, 7: 6 % | 3111, 554, 800 |
| c8-t32-b2 | 28 | 7842 (0) | Commit 60 %, CPU 29 %, Application 11 %, System I/O 1 % | commit.wal_flush 60 %, cpu.on_cpu 29 %, app.lock_wait 11 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 7 %, 1: 8 %, 2: 8 %, 3: 7 %, 4: 7 %, 5: 7 %, 6: 7 %, 7: 7 % | 3503, 493, 653 |
| c8-t32-a2 | 28 | 8513 (0) | Commit 81 %, CPU 13 %, Application 5 %, System I/O 1 % | commit.wal_flush 81 %, cpu.on_cpu 13 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 10 %, 1: 9 %, 2: 12 %, 3: 9 %, 4: 12 %, 5: 10 %, 6: 10 %, 7: 10 % | 9248, 355, 458 |
| c1-t32-a1 | 28 | 8889 (0) | Commit 72 %, CPU 23 %, Application 3 %, System I/O 1 % | commit.wal_flush 72 %, cpu.on_cpu 23 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 72 % | 7708, 1126, 347 |
| c1-t32-b1 | 28 | 8945 (162) | CPU 65 %, Commit 19 %, Application 16 %, System I/O 0 % | cpu.on_cpu 65 %, commit.wal_flush 19 %, app.lock_wait 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 19 % | 2904, 2679, 2472 |
| c1-t32-b2 | 28 | 8915 (64) | CPU 69 %, Application 17 %, Commit 14 %, System I/O 0 % | cpu.on_cpu 69 %, app.lock_wait 17 %, commit.wal_flush 14 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 14 % | 2098, 2792, 2161 |
| c1-t32-a2 | 28 | 8895 (32) | Commit 73 %, CPU 23 %, Application 3 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 23 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 73 % | 7739, 1139, 348 |

## The device's own counters (devsumm.py)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 3,820 writes/s | 73.63 MiB/s | 8,994 µs | 1,273 flushes/s | 516 µs | 65.7 % of the time | 92.4 % of the time |
| c4-t32-b1, its window | 27 s | 5,424 writes/s | 46.83 MiB/s | 3,082 µs | 2,082 flushes/s | 413 µs | 86.0 % of the time | 94.5 % of the time |
| c4-t32-a2, its window | 27 s | 3,452 writes/s | 68.40 MiB/s | 12,986 µs | 1,078 flushes/s | 612 µs | 66.0 % of the time | 93.7 % of the time |
| c4-t32-b2, its window | 27 s | 6,246 writes/s | 45.91 MiB/s | 1,290 µs | 2,594 flushes/s | 329 µs | 85.5 % of the time | 94.1 % of the time |
| c8-t32-a1, its window | 27 s | 3,646 writes/s | 66.18 MiB/s | 10,212 µs | 1,261 flushes/s | 569 µs | 71.8 % of the time | 95.0 % of the time |
| c8-t32-b1, its window | 27 s | 5,785 writes/s | 61.66 MiB/s | 3,144 µs | 2,258 flushes/s | 343 µs | 77.6 % of the time | 88.2 % of the time |
| c8-t32-b2, its window | 27 s | 5,594 writes/s | 62.62 MiB/s | 3,451 µs | 2,165 flushes/s | 365 µs | 78.9 % of the time | 88.4 % of the time |
| c8-t32-a2, its window | 27 s | 2,924 writes/s | 59.08 MiB/s | 12,885 µs | 938 flushes/s | 747 µs | 70.1 % of the time | 96.2 % of the time |
| c1-t32-a1, its window | 27 s | 1,020 writes/s | 57.07 MiB/s | 21,801 µs | 229 flushes/s | 817 µs | 18.7 % of the time | 52.5 % of the time |
| c1-t32-b1, its window | 27 s | 2,867 writes/s | 24.98 MiB/s | 2,237 µs | 1,232 flushes/s | 423 µs | 52.2 % of the time | 60.1 % of the time |
| c1-t32-b2, its window | 27 s | 3,525 writes/s | 28.74 MiB/s | 1,446 µs | 1,567 flushes/s | 287 µs | 44.9 % of the time | 52.4 % of the time |
| c1-t32-a2, its window | 27 s | 974 writes/s | 55.77 MiB/s | 26,516 µs | 231 flushes/s | 801 µs | 18.5 % of the time | 51.7 % of the time |

## The first pass: the device's own counters (devsumm.py over pass1/)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c4-t32-a1, its window | 27 s | 4,816 writes/s | 82.40 MiB/s | 5,750 µs | 1,803 flushes/s | 371 µs | 66.8 % of the time | 89.9 % of the time |
| c4-t32-b1, its window | 27 s | 4,022 writes/s | 37.13 MiB/s | 5,223 µs | 1,488 flushes/s | 568 µs | 84.5 % of the time | 96.0 % of the time |
| c4-t32-b2, its window | 27 s | 2,130 writes/s | 26.63 MiB/s | 12,945 µs | 614 flushes/s | 1,410 µs | 86.5 % of the time | 97.9 % of the time |
| c4-t32-a2, its window | 27 s | 1,376 writes/s | 34.22 MiB/s | 40,765 µs | 191 flushes/s | 3,558 µs | 68.1 % of the time | 98.7 % of the time |
| c8-t32-a1, its window | 27 s | 1,339 writes/s | 33.96 MiB/s | 51,909 µs | 235 flushes/s | 2,961 µs | 69.5 % of the time | 98.7 % of the time |

## The device's state by the lone syncer, 6 s a line (pass1/probe.txt, then probe.txt)

```
20:42:48 (KST) lone syncer: 27386 syncs in 6.0 s, 8.2 ms and over 162; device: 27416 flushes, 188 us a flush, 16145 us a write
20:44:37 (KST) pool: 40 files, 2561 MiB, 20.418481949 s
20:44:44 (KST) lone syncer: 22608 syncs in 6.0 s, 8.2 ms and over 274; device: 22638 flushes, 261 us a flush, 10540 us a write
20:46:05 (KST) lone syncer: 56428 syncs in 6.0 s, 8.2 ms and over 136; device: 56462 flushes, 101 us a flush, 321 us a write
20:46:44 (KST) lone syncer: 58979 syncs in 6.0 s, 8.2 ms and over 100; device: 59026 flushes, 96 us a flush, 497 us a write
20:49:47 (KST) lone syncer: 37022 syncs in 6.0 s, 8.2 ms and over 164; device: 37059 flushes, 157 us a flush, 7859 us a write
20:51:03 (KST) lone syncer: 13449 syncs in 6.0 s, 8.2 ms and over 356; device: 13496 flushes, 454 us a flush, 72823 us a write
20:52:26 (KST) lone syncer: 46523 syncs in 6.0 s, 8.2 ms and over 229; device: 46554 flushes, 123 us a flush, 7749 us a write
20:52:53 (KST) lone syncer: 39523 syncs in 6.0 s, 8.2 ms and over 138; device: 39561 flushes, 145 us a flush, 5594 us a write
20:53:52 (KST) lone syncer: 46864 syncs in 6.0 s, 8.2 ms and over 201; device: 46890 flushes, 122 us a flush, 4819 us a write
20:56:49 (KST) lone syncer: 10119 syncs in 6.0 s, 8.2 ms and over 333; device: 10156 flushes, 602 us a flush, 66765 us a write
20:58:12 (KST) lone syncer: 42625 syncs in 6.0 s, 8.2 ms and over 179; device: 42657 flushes, 133 us a flush, 5189 us a write
21:00:06 (KST) lone syncer: 44363 syncs in 6.0 s, 8.2 ms and over 236; device: 44569 flushes, 134 us a flush, 6248 us a write
21:22:35 (KST) pool: 24 files, 1537 MiB, 3.754808980 s
21:24:11 (KST) lone syncer: 56496 syncs in 6.0 s, 8.2 ms and over 165; device: 56519 flushes, 101 us a flush, 116 us a write
21:26:07 (KST) lone syncer: 41663 syncs in 6.0 s, 8.2 ms and over 109; device: 41691 flushes, 137 us a flush, 6720 us a write
```
