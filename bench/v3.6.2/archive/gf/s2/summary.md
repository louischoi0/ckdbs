# GF-S2: the tables, as s2_archive.sh printed them from this archive

### A cell a row, in the order run

| cell | arm | cores, durability | rate | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | `app.lock_wait` an operation | `sched.run_queue` an operation | `commit.wal_flush` an operation | failed | checks | server alive at return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | A | 1 cores, `group` | 3,003 tps | 2,479 µs | 762 µs | 3,241 µs | 0.12 ms | 3.21 ms | 8.50 ms | 22.77 ms | 35.90 ms | 509.75 ms | 217 µs | 1,427 µs | 2,629 µs | 3,515 µs | 0 failed | 5 of 5 | yes |
| c1w-arm1 | arm | 1 cores, `group` | 2,201 tps | 163 µs | 354 µs | 517 µs | 0.15 ms | 4.26 ms | 12.33 ms | 33.83 ms | 59.37 ms | 170.23 ms | 233 µs | 2,761 µs | 3,180 µs | 892 µs | 0 failed | 5 of 5 | yes |
| c1-a1 | A | 1 cores, `group` | 3,054 tps | 3,416 µs | 4,125 µs | 7,541 µs | 0.65 ms | 6.60 ms | 7.67 ms | 17.24 ms | 27.14 ms | 436.35 ms | 211 µs | 349 µs | 1,126 µs | 7,360 µs | 0 failed | 5 of 5 | yes |
| c1-arm1 | arm | 1 cores, `group` | 2,307 tps | 1,021 µs | 1,355 µs | 2,376 µs | 0.38 ms | 5.31 ms | 10.79 ms | 32.37 ms | 54.19 ms | 224.60 ms | 233 µs | 2,083 µs | 2,706 µs | 2,667 µs | 0 failed | 5 of 5 | yes |
| c1w-arm2 | arm | 1 cores, `group` | 2,941 tps | 1,747 µs | 637 µs | 2,384 µs | 0.18 ms | 3.48 ms | 9.36 ms | 26.35 ms | 41.43 ms | 148.63 ms | 223 µs | 1,722 µs | 2,751 µs | 2,266 µs | 0 failed | 5 of 5 | yes |
| c1w-a2 | A | 1 cores, `group` | 2,716 tps | 4,107 µs | 1,669 µs | 5,776 µs | 0.25 ms | 3.34 ms | 8.86 ms | 23.77 ms | 43.76 ms | 1084.85 ms | 218 µs | 1,347 µs | 2,559 µs | 4,871 µs | 0 failed | 5 of 5 | yes |
| c1-arm2 | arm | 1 cores, `group` | 2,739 tps | 1,600 µs | 2,690 µs | 4,290 µs | 0.32 ms | 6.45 ms | 8.04 ms | 28.75 ms | 47.47 ms | 175.07 ms | 224 µs | 1,200 µs | 1,902 µs | 4,583 µs | 0 failed | 5 of 5 | yes |
| c1-a2 | A | 1 cores, `group` | 2,739 tps | 4,023 µs | 4,537 µs | 8,560 µs | 0.23 ms | 6.64 ms | 7.74 ms | 20.87 ms | 40.73 ms | 637.48 ms | 212 µs | 341 µs | 1,132 µs | 8,597 µs | 0 failed | 5 of 5 | yes |
| c1w-a3 | A | 1 cores, `group` | 2,867 tps | 3,307 µs | 1,089 µs | 4,395 µs | 0.21 ms | 3.29 ms | 8.90 ms | 22.67 ms | 39.22 ms | 462.71 ms | 217 µs | 1,367 µs | 2,542 µs | 4,268 µs | 0 failed | 5 of 5 | yes |
| c1w-arm3 | arm | 1 cores, `group` | 2,355 tps | 179 µs | 337 µs | 517 µs | 0.48 ms | 3.98 ms | 11.52 ms | 31.79 ms | 53.30 ms | 185.95 ms | 231 µs | 2,573 µs | 3,129 µs | 864 µs | 0 failed | 5 of 5 | yes |
| c1-a3 | A | 1 cores, `group` | 3,058 tps | 3,076 µs | 4,187 µs | 7,263 µs | 0.44 ms | 6.58 ms | 7.67 ms | 17.74 ms | 28.77 ms | 454.16 ms | 211 µs | 371 µs | 1,132 µs | 7,293 µs | 0 failed | 5 of 5 | yes |
| c1-arm3 | arm | 1 cores, `group` | 2,610 tps | 1,483 µs | 2,411 µs | 3,894 µs | 0.15 ms | 6.25 ms | 8.82 ms | 29.58 ms | 46.65 ms | 209.77 ms | 225 µs | 1,536 µs | 2,146 µs | 3,892 µs | 0 failed | 5 of 5 | yes |

### The log's syncs, the rolls and the bodies, over each cell's window

| cell | arm | parked commits | log syncs | a log sync, mean | inline on the reactor (`contention_syncs_inline`) | the writer's (`contention_syncs_writer`) | of 8.2 to 16.4 ms | of 16.4 to 262 ms | of 262 ms and over | rolls | segments removed (`wal_segments_removed`), each reclaim's count | bodies noted in the window: pooled, built | a built body's build, each | a device write, mean | a cache flush, mean | flushes waited out a commit (`contention_wal_flush_wait_out_us`) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | A | 2,861/s | 40,110 syncs | 382 µs | 628 syncs | 39,472 syncs | 506 syncs | 36 syncs | 6 syncs | 9 rolls | 8 removed: steps of 2, 1, 2, 1, 2 | not noted (A) | - | 3,728 µs | 290 µs | 0 µs |
| c1w-arm1 | arm | 2,039/s | 38,583 syncs | 349 µs | 3,867 syncs | 34,712 syncs | 570 syncs | 13 syncs | 0 syncs | 6 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 6 pooled, 0 built | - | 1,169 µs | 324 µs | 0 µs |
| c1-a1 | A | 2,962/s | 5,803 syncs | 4,651 µs | 88 syncs | 5,706 syncs | 312 syncs | 37 syncs | 9 syncs | 8 rolls | 10 removed: steps of 2, 2, 2, 1, 2, 1 | not noted (A) | - | 21,808 µs | 749 µs | 0 µs |
| c1-arm1 | arm | 2,296/s | 39,865 syncs | 674 µs | 146 syncs | 39,710 syncs | 657 syncs | 13 syncs | 0 syncs | 7 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 6 pooled, 0 built | - | 1,468 µs | 319 µs | 0 µs |
| c1w-arm2 | arm | 2,743/s | 37,788 syncs | 388 µs | 4,351 syncs | 33,432 syncs | 613 syncs | 23 syncs | 0 syncs | 7 rolls | 8 removed: steps of 2, 2, 1, 2, 1 | 8 pooled, 0 built | - | 2,289 µs | 342 µs | 0 µs |
| c1w-a2 | A | 2,406/s | 27,833 syncs | 663 µs | 160 syncs | 27,668 syncs | 643 syncs | 47 syncs | 10 syncs | 7 rolls | 10 removed: steps of 2, 2, 1, 2, 1, 2 | not noted (A) | - | 7,461 µs | 455 µs | 0 µs |
| c1-arm2 | arm | 2,720/s | 26,229 syncs | 1,025 µs | 106 syncs | 26,112 syncs | 570 syncs | 22 syncs | 0 syncs | 8 rolls | 7 removed: steps of 2, 1, 1, 2, 1 | 7 pooled, 0 built | - | 2,513 µs | 354 µs | 0 µs |
| c1-a2 | A | 2,723/s | 5,291 syncs | 5,074 µs | 52 syncs | 5,232 syncs | 302 syncs | 70 syncs | 6 syncs | 7 rolls | 7 removed: steps of 1, 2, 1, 2, 1 | not noted (A) | - | 20,653 µs | 1,068 µs | 0 µs |
| c1w-a3 | A | 2,664/s | 32,467 syncs | 540 µs | 329 syncs | 32,130 syncs | 616 syncs | 43 syncs | 7 syncs | 8 rolls | 7 removed: steps of 2, 1, 1, 2, 1 | not noted (A) | - | 8,075 µs | 398 µs | 0 µs |
| c1w-arm3 | arm | 2,188/s | 41,219 syncs | 330 µs | 107 syncs | 41,103 syncs | 538 syncs | 13 syncs | 0 syncs | 7 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 6 pooled, 0 built | - | 1,031 µs | 299 µs | 0 µs |
| c1-a3 | A | 3,010/s | 6,131 syncs | 4,306 µs | 362 syncs | 5,761 syncs | 356 syncs | 27 syncs | 7 syncs | 8 rolls | 8 removed: steps of 1, 2, 2, 1, 2 | not noted (A) | - | 14,167 µs | 720 µs | 0 µs |
| c1-arm3 | arm | 2,650/s | 27,432 syncs | 842 µs | 7,567 syncs | 19,854 syncs | 392 syncs | 15 syncs | 0 syncs | 8 rolls | 7 removed: steps of 2, 1, 1, 1, 2 | 7 pooled, 0 built | - | 2,315 µs | 312 µs | 0 µs |

### The A/A spread a group ((max - min) / min over the group's A runs of this pass)

| group | A runs | rate | the two spans | p99 | server CPU an operation |
|---|---|---|---|---|---|
| c1w | 3 runs | 10.6 % | 78.2 % | 21.9 % | 0.8 % |
| c1 | 3 runs | 11.6 % | 17.9 % | 50.1 % | 0.6 % |

### Each arm against the group's A runs (the mean of A; the change is arm / mean A - 1)

| group | arm | rate | change | the two spans | change | p50 | p99 | change | max | server CPU an operation | change | `app.lock_wait` | `sched.run_queue` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w | A, mean of 3 | 2,862 tps | - | 4,471 µs | - | 8.75 ms | 39.63 ms | - | 510 ms and 1085 ms and 463 ms | 217 µs | - | 1,381 µs | 2,576 µs |
| c1w | arm | 2,201 tps | -23.1 % | 517 µs | -88.4 % | 12.33 ms | 59.37 ms | +49.8 % | 170 ms | 233 µs | +7.1 % | 2,761 µs | 3,180 µs |
| c1w | arm | 2,941 tps | +2.8 % | 2,384 µs | -46.7 % | 9.36 ms | 41.43 ms | +4.5 % | 149 ms | 223 µs | +2.5 % | 1,722 µs | 2,751 µs |
| c1w | arm | 2,355 tps | -17.7 % | 517 µs | -88.4 % | 11.52 ms | 53.30 ms | +34.5 % | 186 ms | 231 µs | +6.3 % | 2,573 µs | 3,129 µs |
| c1 | A, mean of 3 | 2,950 tps | - | 7,788 µs | - | 7.69 ms | 32.21 ms | - | 436 ms and 637 ms and 454 ms | 211 µs | - | 354 µs | 1,130 µs |
| c1 | arm | 2,307 tps | -21.8 % | 2,376 µs | -69.5 % | 10.79 ms | 54.19 ms | +68.2 % | 225 ms | 233 µs | +10.6 % | 2,083 µs | 2,706 µs |
| c1 | arm | 2,739 tps | -7.2 % | 4,290 µs | -44.9 % | 8.04 ms | 47.47 ms | +47.4 % | 175 ms | 224 µs | +6.2 % | 1,200 µs | 1,902 µs |
| c1 | arm | 2,610 tps | -11.5 % | 3,894 µs | -50.0 % | 8.82 ms | 46.65 ms | +44.8 % | 210 ms | 225 µs | +6.7 % | 1,536 µs | 2,146 µs |

### The reading of H1b, by plan.md's rules

- **Voids** (read apart, not runs of their arm): none.
- **The probes**: 14 before 12 cells, the lowest 10,284 and the highest 56,730 syncs in 6 s. Under 33,000 and waited for (75 s, then probed again): c1-a2 (29,588 syncs in 6 s); c1-arm3 (10,284 syncs in 6 s). Cells run on a device that still read slow: none.
- **`c1` (every thread on CPU 0)**: A 3,054, 2,739, 3,058 tps (3 runs; lowest 2,739; A/A spread 11.6 %), so the line is 2,420 tps. The arm 2,307, 2,739, 2,610 tps (3 runs; 1 of 3 runs under the line). The arm's mean against A's mean: -13.5 %; the arm's highest against A's lowest: +0.0 %.
- **`c1w` (the writer on CPU 1)**: A 3,003, 2,716, 2,867 tps (3 runs; lowest 2,716; A/A spread 10.6 %), so the line is 2,429 tps. The arm 2,201, 2,941, 2,355 tps (3 runs; 2 of 3 runs under the line). The arm's mean against A's mean: -12.7 %; the arm's highest against A's lowest: +8.3 %.
- **The control**: the arm's one-core fall is mixed in `c1`.
- **H1b by plan.md's rules: not determined - the control's fall is mixed.** The order's clause read without the control (the arm under A's lowest `c1w` run by more than that group's spread) holds for some arm runs and not for others.

## The server's threads over each window (s1_threads.py)

| cell | window | thread | on a CPU | of the window | waiting for a CPU | timeslices |
|---|---|---|---|---|---|---|
| c1w-a1 | 27 s | kds_server (8 threads) | 17.93 s | 66.4 % | 1.59 s | 23,536 slices |
| c1w-a1 | 27 s | kds-wal-writer (1 threads) | 0.18 s | 0.7 % | 0.03 s | 114,995 slices |
| c1w-arm1 | 27 s | kds_server (8 threads) | 13.71 s | 50.8 % | 0.33 s | 46,355 slices |
| c1w-arm1 | 27 s | kds-wal-writer (1 threads) | 0.18 s | 0.7 % | 0.03 s | 101,620 slices |
| c1-a1 | 27 s | kds_server (8 threads) | 16.91 s | 62.6 % | 2.28 s | 29,684 slices |
| c1-a1 | 27 s | kds-wal-writer (1 threads) | 0.10 s | 0.4 % | 17.13 s | 11,532 slices |
| c1-arm1 | 27 s | kds_server (8 threads) | 14.42 s | 53.4 % | 0.64 s | 50,623 slices |
| c1-arm1 | 27 s | kds-wal-writer (1 threads) | 0.24 s | 0.9 % | 12.50 s | 79,495 slices |
| c1w-arm2 | 27 s | kds_server (8 threads) | 17.68 s | 65.5 % | 1.36 s | 34,531 slices |
| c1w-arm2 | 27 s | kds-wal-writer (1 threads) | 0.18 s | 0.7 % | 0.03 s | 96,728 slices |
| c1w-a2 | 27 s | kds_server (8 threads) | 15.23 s | 56.4 % | 1.82 s | 30,713 slices |
| c1w-a2 | 27 s | kds-wal-writer (1 threads) | 0.14 s | 0.5 % | 0.02 s | 79,145 slices |
| c1-arm2 | 27 s | kds_server (8 threads) | 16.38 s | 60.7 % | 0.98 s | 40,525 slices |
| c1-arm2 | 27 s | kds-wal-writer (1 threads) | 0.19 s | 0.7 % | 15.72 s | 52,297 slices |
| c1-a2 | 27 s | kds_server (8 threads) | 15.54 s | 57.6 % | 2.12 s | 29,430 slices |
| c1-a2 | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 15.72 s | 10,551 slices |
| c1w-a3 | 27 s | kds_server (8 threads) | 16.71 s | 61.9 % | 1.86 s | 27,569 slices |
| c1w-a3 | 27 s | kds-wal-writer (1 threads) | 0.15 s | 0.5 % | 0.02 s | 91,495 slices |
| c1w-arm3 | 27 s | kds_server (8 threads) | 14.62 s | 54.1 % | 0.38 s | 41,665 slices |
| c1w-arm3 | 27 s | kds-wal-writer (1 threads) | 0.21 s | 0.8 % | 0.02 s | 120,389 slices |
| c1-a3 | 27 s | kds_server (8 threads) | 17.15 s | 63.5 % | 2.17 s | 29,403 slices |
| c1-a3 | 27 s | kds-wal-writer (1 threads) | 0.10 s | 0.4 % | 17.42 s | 11,606 slices |
| c1-arm3 | 27 s | kds_server (8 threads) | 16.18 s | 59.9 % | 1.16 s | 55,576 slices |
| c1-arm3 | 27 s | kds-wal-writer (1 threads) | 0.15 s | 0.6 % | 12.96 s | 39,799 slices |

## The reactor's thread over each window (s2_reactor.py; blocked = the window less its time on a CPU and its wait for one)

| cell | window | the reactor's thread on a CPU | waiting for a CPU | blocked | blocked, of the window | its timeslices | the next `kds_server` thread on a CPU |
|---|---|---|---|---|---|---|---|
| c1w-a1 | 27 s | 17.82 s | 0.12 s | 9.07 s | 33.6 % | 20,652 slices | 0.05 s |
| c1w-arm1 | 27 s | 13.67 s | 0.01 s | 13.32 s | 49.3 % | 43,496 slices | 0.03 s |
| c1-a1 | 27 s | 16.77 s | 0.26 s | 9.97 s | 36.9 % | 25,637 slices | 0.06 s |
| c1-arm1 | 27 s | 14.37 s | 0.09 s | 12.54 s | 46.4 % | 47,697 slices | 0.03 s |
| c1w-arm2 | 27 s | 17.62 s | 0.06 s | 9.32 s | 34.5 % | 31,251 slices | 0.04 s |
| c1w-a2 | 27 s | 15.11 s | 0.13 s | 11.76 s | 43.5 % | 27,462 slices | 0.05 s |
| c1-arm2 | 27 s | 16.33 s | 0.13 s | 10.54 s | 39.0 % | 37,358 slices | 0.04 s |
| c1-a2 | 27 s | 15.43 s | 0.24 s | 11.34 s | 42.0 % | 26,051 slices | 0.05 s |
| c1w-a3 | 27 s | 16.59 s | 0.14 s | 10.28 s | 38.1 % | 23,960 slices | 0.06 s |
| c1w-arm3 | 27 s | 14.56 s | 0.02 s | 12.42 s | 46.0 % | 38,663 slices | 0.04 s |
| c1-a3 | 27 s | 17.03 s | 0.24 s | 9.73 s | 36.0 % | 25,880 slices | 0.05 s |
| c1-arm3 | 27 s | 16.13 s | 0.12 s | 10.75 s | 39.8 % | 51,661 slices | 0.04 s |

## gesumm.py

### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | 3,003 tps | 0.12 ms | 3.21 ms | 8.50 ms | 22.77 ms | 35.90 ms | 509.75 ms | 217 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1w-arm1 | 2,201 tps | 0.15 ms | 4.26 ms | 12.33 ms | 33.83 ms | 59.37 ms | 170.23 ms | 233 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c1-a1 | 3,054 tps | 0.65 ms | 6.60 ms | 7.67 ms | 17.24 ms | 27.14 ms | 436.35 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-arm1 | 2,307 tps | 0.38 ms | 5.31 ms | 10.79 ms | 32.37 ms | 54.19 ms | 224.60 ms | 233 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c1w-arm2 | 2,941 tps | 0.18 ms | 3.48 ms | 9.36 ms | 26.35 ms | 41.43 ms | 148.63 ms | 223 µs | 0 failed | 5 of 5 | 28 samples | rc 0 52s |
| c1w-a2 | 2,716 tps | 0.25 ms | 3.34 ms | 8.86 ms | 23.77 ms | 43.76 ms | 1084.85 ms | 218 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-arm2 | 2,739 tps | 0.32 ms | 6.45 ms | 8.04 ms | 28.75 ms | 47.47 ms | 175.07 ms | 224 µs | 0 failed | 5 of 5 | 28 samples | rc 0 52s |
| c1-a2 | 2,739 tps | 0.23 ms | 6.64 ms | 7.74 ms | 20.87 ms | 40.73 ms | 637.48 ms | 212 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c1w-a3 | 2,867 tps | 0.21 ms | 3.29 ms | 8.90 ms | 22.67 ms | 39.22 ms | 462.71 ms | 217 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c1w-arm3 | 2,355 tps | 0.48 ms | 3.98 ms | 11.52 ms | 31.79 ms | 53.30 ms | 185.95 ms | 231 µs | 0 failed | 5 of 5 | 28 samples | rc 0 52s |
| c1-a3 | 3,058 tps | 0.44 ms | 6.58 ms | 7.67 ms | 17.74 ms | 28.77 ms | 454.16 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-arm3 | 2,610 tps | 0.15 ms | 6.25 ms | 8.82 ms | 29.58 ms | 46.65 ms | 209.77 ms | 225 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | 2,861/s | 2,479 µs (72.5 %) | 762 µs (22.3 %) | 3,241 µs | 179 µs (5.2 %) | 55 % | 45 % | 1 % | 3,515 µs | 2,629 µs | 1,427 µs |
| c1w-arm1 | 2,039/s | 163 µs (17.4 %) | 354 µs (37.8 %) | 517 µs | 420 µs (44.8 %) | 69 % | 29 % | 2 % | 892 µs | 3,180 µs | 2,761 µs |
| c1-a1 | 2,962/s | 3,416 µs (44.7 %) | 4,125 µs (54.0 %) | 7,541 µs | 99 µs (1.3 %) | 6 % | 94 % | 0 % | 7,360 µs | 1,126 µs | 349 µs |
| c1-arm1 | 2,296/s | 1,021 µs (38.3 %) | 1,355 µs (50.8 %) | 2,376 µs | 291 µs (10.9 %) | 5 % | 48 % | 48 % | 2,667 µs | 2,706 µs | 2,083 µs |
| c1w-arm2 | 2,743/s | 1,747 µs (67.5 %) | 637 µs (24.6 %) | 2,384 µs | 205 µs (7.9 %) | 56 % | 44 % | 1 % | 2,266 µs | 2,751 µs | 1,722 µs |
| c1w-a2 | 2,406/s | 4,107 µs (69.0 %) | 1,669 µs (28.1 %) | 5,776 µs | 173 µs (2.9 %) | 46 % | 53 % | 1 % | 4,871 µs | 2,559 µs | 1,347 µs |
| c1-arm2 | 2,720/s | 1,600 µs (35.7 %) | 2,690 µs (60.0 %) | 4,290 µs | 193 µs (4.3 %) | 5 % | 71 % | 24 % | 4,583 µs | 1,902 µs | 1,200 µs |
| c1-a2 | 2,723/s | 4,023 µs (46.5 %) | 4,537 µs (52.4 %) | 8,560 µs | 97 µs (1.1 %) | 6 % | 94 % | 0 % | 8,597 µs | 1,132 µs | 341 µs |
| c1w-a3 | 2,664/s | 3,307 µs (72.4 %) | 1,089 µs (23.8 %) | 4,395 µs | 171 µs (3.7 %) | 46 % | 53 % | 1 % | 4,268 µs | 2,542 µs | 1,367 µs |
| c1w-arm3 | 2,188/s | 179 µs (19.3 %) | 337 µs (36.3 %) | 517 µs | 414 µs (44.5 %) | 66 % | 33 % | 2 % | 864 µs | 3,129 µs | 2,573 µs |
| c1-a3 | 3,010/s | 3,076 µs (41.8 %) | 4,187 µs (56.9 %) | 7,263 µs | 97 µs (1.3 %) | 6 % | 93 % | 0 % | 7,293 µs | 1,132 µs | 371 µs |
| c1-arm3 | 2,650/s | 1,483 µs (36.3 %) | 2,411 µs (59.0 %) | 3,894 µs | 192 µs (4.7 %) | 19 % | 62 % | 18 % | 3,892 µs | 2,146 µs | 1,536 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c1w-a1 | 1,485/s | 382 µs | 3,628/s | 5,607 B | 19.4 MiB/s | 9 rolls | 201 syncs | 16,857 µs | 12.5 % of the window |
| c1w-arm1 | 1,429/s | 349 µs | 1,565/s | 9,431 B | 14.1 MiB/s | 6 rolls | 258 syncs | 7,702 µs | 7.4 % of the window |
| c1-a1 | 215/s | 4,651 µs | 11,600/s | 1,793 B | 19.8 MiB/s | 8 rolls | 331 syncs | 15,585 µs | 19.1 % of the window |
| c1-arm1 | 1,476/s | 674 µs | 4,237/s | 3,701 B | 15.0 MiB/s | 7 rolls | 269 syncs | 8,443 µs | 8.4 % of the window |
| c1w-arm2 | 1,399/s | 388 µs | 3,502/s | 5,595 B | 18.7 MiB/s | 7 rolls | 254 syncs | 12,940 µs | 12.2 % of the window |
| c1w-a2 | 1,031/s | 663 µs | 3,750/s | 4,862 B | 17.4 MiB/s | 7 rolls | 227 syncs | 20,881 µs | 17.6 % of the window |
| c1-arm2 | 971/s | 1,025 µs | 7,895/s | 2,306 B | 17.4 MiB/s | 8 rolls | 270 syncs | 10,564 µs | 10.6 % of the window |
| c1-a2 | 196/s | 5,074 µs | 10,679/s | 1,774 B | 18.1 MiB/s | 7 rolls | 312 syncs | 17,081 µs | 19.7 % of the window |
| c1w-a3 | 1,202/s | 540 µs | 3,929/s | 4,964 B | 18.6 MiB/s | 8 rolls | 260 syncs | 17,659 µs | 17.0 % of the window |
| c1w-arm3 | 1,526/s | 330 µs | 1,698/s | 9,270 B | 15.0 MiB/s | 7 rolls | 273 syncs | 7,248 µs | 7.3 % of the window |
| c1-a3 | 227/s | 4,306 µs | 11,838/s | 1,752 B | 19.8 MiB/s | 8 rolls | 308 syncs | 13,122 µs | 15.0 % of the window |
| c1-arm3 | 1,016/s | 842 µs | 7,000/s | 2,563 B | 17.1 MiB/s | 8 rolls | 365 syncs | 7,231 µs | 9.8 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c1w-a1 | log sync | 96.2 % of events, 29 % of time | 2.5 % of events, 10 % of time | 1.3 % of events, 38 % of time | 0.1 % of events, 9 % of time | 0.0 % of events, 15 % of time |
| c1w-a1 | `w3_sync_wait` | 75.9 % of events, 0 % of time | 15.1 % of events, 25 % of time | 8.3 % of events, 37 % of time | 0.5 % of events, 8 % of time | 0.2 % of events, 29 % of time |
| c1w-a1 | `w4_sync` | 93.4 % of events, 17 % of time | 3.9 % of events, 8 % of time | 2.1 % of events, 31 % of time | 0.5 % of events, 25 % of time | 0.0 % of events, 19 % of time |
| c1w-arm1 | log sync | 94.6 % of events, 31 % of time | 3.9 % of events, 17 % of time | 1.5 % of events, 49 % of time | 0.0 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c1w-arm1 | `w3_sync_wait` | 95.8 % of events, 6 % of time | 3.6 % of events, 48 % of time | 0.6 % of events, 39 % of time | 0.0 % of events, 7 % of time | 0.0 % of events, 0 % of time |
| c1w-arm1 | `w4_sync` | 94.4 % of events, 31 % of time | 4.1 % of events, 18 % of time | 1.5 % of events, 48 % of time | 0.0 % of events, 2 % of time | 0.0 % of events, 0 % of time |
| c1-a1 | log sync | 2.2 % of events, 0 % of time | 91.6 % of events, 64 % of time | 5.4 % of events, 15 % of time | 0.6 % of events, 8 % of time | 0.2 % of events, 13 % of time |
| c1-a1 | `w3_sync_wait` | 23.1 % of events, 1 % of time | 71.7 % of events, 45 % of time | 4.2 % of events, 14 % of time | 0.7 % of events, 12 % of time | 0.3 % of events, 29 % of time |
| c1-a1 | `w4_sync` | 0.9 % of events, 0 % of time | 93.1 % of events, 72 % of time | 5.3 % of events, 16 % of time | 0.6 % of events, 7 % of time | 0.1 % of events, 5 % of time |
| c1-arm1 | log sync | 80.4 % of events, 39 % of time | 18.0 % of events, 31 % of time | 1.6 % of events, 28 % of time | 0.0 % of events, 2 % of time | 0.0 % of events, 0 % of time |
| c1-arm1 | `w3_sync_wait` | 73.6 % of events, 16 % of time | 23.5 % of events, 48 % of time | 2.8 % of events, 31 % of time | 0.1 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c1-arm1 | `w4_sync` | 66.2 % of events, 16 % of time | 30.7 % of events, 54 % of time | 2.9 % of events, 26 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c1w-arm2 | log sync | 94.5 % of events, 28 % of time | 3.8 % of events, 16 % of time | 1.6 % of events, 48 % of time | 0.1 % of events, 7 % of time | 0.0 % of events, 0 % of time |
| c1w-arm2 | `w3_sync_wait` | 74.6 % of events, 1 % of time | 17.6 % of events, 40 % of time | 7.2 % of events, 45 % of time | 0.6 % of events, 15 % of time | 0.0 % of events, 0 % of time |
| c1w-arm2 | `w4_sync` | 92.1 % of events, 21 % of time | 5.1 % of events, 13 % of time | 2.5 % of events, 44 % of time | 0.3 % of events, 22 % of time | 0.0 % of events, 0 % of time |
| c1w-a2 | log sync | 93.3 % of events, 16 % of time | 4.2 % of events, 10 % of time | 2.3 % of events, 39 % of time | 0.2 % of events, 8 % of time | 0.0 % of events, 27 % of time |
| c1w-a2 | `w3_sync_wait` | 63.7 % of events, 0 % of time | 23.1 % of events, 22 % of time | 11.6 % of events, 30 % of time | 1.2 % of events, 9 % of time | 0.4 % of events, 39 % of time |
| c1w-a2 | `w4_sync` | 88.6 % of events, 8 % of time | 6.4 % of events, 7 % of time | 4.1 % of events, 27 % of time | 0.8 % of events, 16 % of time | 0.1 % of events, 43 % of time |
| c1-arm2 | log sync | 73.5 % of events, 25 % of time | 24.2 % of events, 46 % of time | 2.2 % of events, 26 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c1-arm2 | `w3_sync_wait` | 48.0 % of events, 6 % of time | 48.3 % of events, 64 % of time | 3.5 % of events, 24 % of time | 0.2 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| c1-arm2 | `w4_sync` | 32.7 % of events, 4 % of time | 63.2 % of events, 73 % of time | 3.7 % of events, 18 % of time | 0.3 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c1-a2 | log sync | 1.9 % of events, 0 % of time | 90.9 % of events, 57 % of time | 5.7 % of events, 14 % of time | 1.3 % of events, 13 % of time | 0.1 % of events, 16 % of time |
| c1-a2 | `w3_sync_wait` | 23.2 % of events, 1 % of time | 68.1 % of events, 33 % of time | 7.3 % of events, 20 % of time | 1.2 % of events, 13 % of time | 0.2 % of events, 34 % of time |
| c1-a2 | `w4_sync` | 1.1 % of events, 0 % of time | 91.9 % of events, 65 % of time | 5.7 % of events, 16 % of time | 1.2 % of events, 14 % of time | 0.0 % of events, 5 % of time |
| c1w-a3 | log sync | 93.0 % of events, 20 % of time | 5.0 % of events, 13 % of time | 1.9 % of events, 41 % of time | 0.1 % of events, 11 % of time | 0.0 % of events, 15 % of time |
| c1w-a3 | `w3_sync_wait` | 66.9 % of events, 0 % of time | 22.8 % of events, 28 % of time | 9.0 % of events, 30 % of time | 1.1 % of events, 14 % of time | 0.3 % of events, 28 % of time |
| c1w-a3 | `w4_sync` | 89.3 % of events, 13 % of time | 7.3 % of events, 10 % of time | 2.8 % of events, 30 % of time | 0.6 % of events, 30 % of time | 0.1 % of events, 17 % of time |
| c1w-arm3 | log sync | 95.6 % of events, 33 % of time | 3.1 % of events, 18 % of time | 1.3 % of events, 46 % of time | 0.0 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c1w-arm3 | `w3_sync_wait` | 95.2 % of events, 6 % of time | 4.1 % of events, 50 % of time | 0.6 % of events, 39 % of time | 0.0 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c1w-arm3 | `w4_sync` | 95.2 % of events, 33 % of time | 3.4 % of events, 19 % of time | 1.3 % of events, 46 % of time | 0.0 % of events, 2 % of time | 0.0 % of events, 0 % of time |
| c1-a3 | log sync | 6.2 % of events, 0 % of time | 87.4 % of events, 67 % of time | 5.8 % of events, 17 % of time | 0.4 % of events, 5 % of time | 0.1 % of events, 11 % of time |
| c1-a3 | `w3_sync_wait` | 23.6 % of events, 1 % of time | 70.7 % of events, 49 % of time | 5.0 % of events, 18 % of time | 0.6 % of events, 9 % of time | 0.2 % of events, 23 % of time |
| c1-a3 | `w4_sync` | 1.5 % of events, 0 % of time | 91.8 % of events, 70 % of time | 6.1 % of events, 18 % of time | 0.5 % of events, 5 % of time | 0.1 % of events, 5 % of time |
| c1-arm3 | log sync | 75.1 % of events, 25 % of time | 23.4 % of events, 52 % of time | 1.4 % of events, 20 % of time | 0.1 % of events, 3 % of time | 0.0 % of events, 0 % of time |
| c1-arm3 | `w3_sync_wait` | 53.6 % of events, 5 % of time | 42.9 % of events, 60 % of time | 3.3 % of events, 24 % of time | 0.3 % of events, 10 % of time | 0.0 % of events, 0 % of time |
| c1-arm3 | `w4_sync` | 39.0 % of events, 4 % of time | 56.5 % of events, 69 % of time | 4.2 % of events, 22 % of time | 0.2 % of events, 4 % of time | 0.0 % of events, 0 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c1w-a1 | 548 syncs (1.4 %) | 61.7 % | 142 syncs (25.9 %) | 38566 syncs (96.2 %) | 1548 syncs (4.0 %) | 4.3 % | 24.7 % |
| c1w-arm1 | 583 syncs (1.5 %) | 51.5 % | 136 syncs (23.3 %) | 36493 syncs (94.6 %) | 791 syncs (2.2 %) | 2.6 % | 23.0 % |
| c1-a1 | 358 syncs (6.2 %) | 35.7 % | 164 syncs (45.8 %) | 128 syncs (2.2 %) | 15 syncs (11.7 %) | 14.9 % | 39.2 % |
| c1-arm1 | 670 syncs (1.7 %) | 29.7 % | 136 syncs (20.3 %) | 32038 syncs (80.4 %) | 486 syncs (1.5 %) | 2.6 % | 24.7 % |
| c1w-arm2 | 636 syncs (1.7 %) | 55.3 % | 184 syncs (28.9 %) | 35729 syncs (94.5 %) | 877 syncs (2.5 %) | 3.0 % | 27.6 % |
| c1w-a2 | 700 syncs (2.5 %) | 74.0 % | 204 syncs (29.1 %) | 25973 syncs (93.3 %) | 1044 syncs (4.0 %) | 5.3 % | 31.3 % |
| c1-arm2 | 592 syncs (2.3 %) | 28.7 % | 149 syncs (25.2 %) | 19276 syncs (73.5 %) | 365 syncs (1.9 %) | 3.6 % | 26.9 % |
| c1-a2 | 378 syncs (7.1 %) | 42.8 % | 149 syncs (39.4 %) | 103 syncs (1.9 %) | 9 syncs (8.7 %) | 15.5 % | 38.7 % |
| c1w-a3 | 666 syncs (2.1 %) | 66.7 % | 224 syncs (33.6 %) | 30186 syncs (93.0 %) | 1039 syncs (3.4 %) | 4.2 % | 32.8 % |
| c1w-arm3 | 551 syncs (1.3 %) | 49.1 % | 114 syncs (20.7 %) | 39403 syncs (95.6 %) | 824 syncs (2.1 %) | 2.6 % | 23.9 % |
| c1-a3 | 390 syncs (6.4 %) | 33.2 % | 174 syncs (44.6 %) | 383 syncs (6.2 %) | 7 syncs (1.8 %) | 13.2 % | 33.7 % |
| c1-arm3 | 407 syncs (1.5 %) | 23.6 % | 115 syncs (28.3 %) | 20597 syncs (75.1 %) | 458 syncs (2.2 %) | 4.1 % | 31.9 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c1w-a1 | 506 syncs, 109 of them beside | 36 syncs, 32 of them beside | 6 syncs, 1 of them beside | 1,717 µs | 322 µs | 19.5 % | 84.2 % of what it was |
| c1w-arm1 | 570 syncs, 127 of them beside | 13 syncs, 9 of them beside | 0 syncs, 0 of them beside | 1,962 µs | 306 µs | 14.5 % | 87.7 % of what it was |
| c1-a1 | 312 syncs, 138 of them beside | 37 syncs, 23 of them beside | 9 syncs, 3 of them beside | 6,551 µs | 4,317 µs | 21.1 % | 92.8 % of what it was |
| c1-arm1 | 657 syncs, 128 of them beside | 13 syncs, 8 of them beside | 0 syncs, 0 of them beside | 2,494 µs | 626 µs | 9.6 % | 92.8 % of what it was |
| c1w-arm2 | 613 syncs, 162 of them beside | 23 syncs, 22 of them beside | 0 syncs, 0 of them beside | 2,710 µs | 316 µs | 21.1 % | 81.4 % of what it was |
| c1w-a2 | 643 syncs, 159 of them beside | 47 syncs, 43 of them beside | 10 syncs, 2 of them beside | 3,090 µs | 528 µs | 24.5 % | 79.7 % of what it was |
| c1-arm2 | 570 syncs, 131 of them beside | 22 syncs, 18 of them beside | 0 syncs, 0 of them beside | 3,610 µs | 928 µs | 12.7 % | 90.6 % of what it was |
| c1-a2 | 302 syncs, 115 of them beside | 70 syncs, 32 of them beside | 6 syncs, 2 of them beside | 7,363 µs | 4,653 µs | 22.5 % | 91.7 % of what it was |
| c1w-a3 | 616 syncs, 184 of them beside | 43 syncs, 39 of them beside | 7 syncs, 1 of them beside | 3,185 µs | 424 µs | 24.9 % | 78.4 % of what it was |
| c1w-arm3 | 538 syncs, 106 of them beside | 13 syncs, 8 of them beside | 0 syncs, 0 of them beside | 1,807 µs | 289 µs | 14.5 % | 87.8 % of what it was |
| c1-a3 | 356 syncs, 151 of them beside | 27 syncs, 21 of them beside | 7 syncs, 2 of them beside | 6,904 µs | 3,909 µs | 21.2 % | 90.8 % of what it was |
| c1-arm3 | 392 syncs, 104 of them beside | 15 syncs, 11 of them beside | 0 syncs, 0 of them beside | 2,797 µs | 758 µs | 13.6 % | 90.1 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c1w-a1 | 13,052 B | 23,065 B | 34,900 B | 124,655 B |
| c1w-arm1 | 10,164 B | 12,401 B | 15,331 B | 24,911 B |
| c1-a1 | 50,703 B | 96,848 B | 114,713 B | 92,447 B |
| c1-arm1 | 8,034 B | 20,708 B | 26,139 B | 42,101 B |
| c1w-arm2 | 13,304 B | 20,531 B | 34,329 B | 149,774 B |
| c1w-a2 | 15,883 B | 36,162 B | 46,673 B | 139,229 B |
| c1-arm2 | 8,236 B | 48,511 B | 39,311 B | 85,140 B |
| c1-a2 | 63,851 B | 96,152 B | 111,875 B | 107,364 B |
| c1w-a3 | 15,288 B | 23,318 B | 36,388 B | 100,238 B |
| c1w-arm3 | 10,103 B | 14,637 B | 14,977 B | 27,505 B |
| c1-a3 | 24,087 B | 94,449 B | 114,399 B | 110,032 B |
| c1-arm3 | 8,865 B | 43,139 B | 59,029 B | 96,510 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c1w-a1 | CPU 1 | 6.5 ms/s | 1 µs |
| c1w-arm1 | CPU 1 | 6.8 ms/s | 1 µs |
| c1-a1 | CPU 0 | 3.7 ms/s | 2,952 µs |
| c1-arm1 | CPU 0 | 8.8 ms/s | 314 µs |
| c1w-arm2 | CPU 1 | 6.8 ms/s | 1 µs |
| c1w-a2 | CPU 1 | 5.1 ms/s | 1 µs |
| c1-arm2 | CPU 0 | 7.2 ms/s | 599 µs |
| c1-a2 | CPU 0 | 3.4 ms/s | 2,972 µs |
| c1w-a3 | CPU 1 | 5.4 ms/s | 1 µs |
| c1w-arm3 | CPU 1 | 7.9 ms/s | 1 µs |
| c1-a3 | CPU 0 | 3.6 ms/s | 2,842 µs |
| c1-arm3 | CPU 0 | 5.6 ms/s | 472 µs |

## Waits (s1_waits.py; every cell collects its waits through ASH, the last run of each arm of each group is the last run of bench/README.md's rule)

| cell | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush` | `sched.run_queue` | `app.lock_wait` |
|---|---|---|---|---|---|---|---|---|
| c1w-a1 | 28 s | 8,860 samples (33 late) | CPU 56 %, Commit 29 %, Application 15 %, System I/O 0 % | cpu.on_cpu 56 %, commit.wal_flush 29 %, app.lock_wait 15 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 29 % | 3,515 µs | 2,629 µs | 1,427 µs |
| c1w-arm1 | 28 s | 8,914 samples (63 late) | CPU 73 %, Application 19 %, Commit 7 %, System I/O 0 % | cpu.on_cpu 73 %, app.lock_wait 19 %, commit.wal_flush 7 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 7 % | 892 µs | 3,180 µs | 2,761 µs |
| c1-a1 | 28 s | 8,859 samples (33 late) | Commit 71 %, CPU 24 %, Application 4 %, System I/O 1 % | commit.wal_flush 71 %, cpu.on_cpu 24 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 71 % | 7,360 µs | 1,126 µs | 349 µs |
| c1-arm1 | 28 s | 8,930 samples (96 late) | CPU 64 %, Commit 20 %, Application 15 %, System I/O 0 % | cpu.on_cpu 64 %, commit.wal_flush 20 %, app.lock_wait 15 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 20 % | 2,667 µs | 2,706 µs | 2,083 µs |
| c1w-arm2 | 28 s | 8,853 samples (0 late) | CPU 61 %, Commit 22 %, Application 16 %, System I/O 0 % | cpu.on_cpu 61 %, commit.wal_flush 22 %, app.lock_wait 16 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 22 % | 2,266 µs | 2,751 µs | 1,722 µs |
| c1w-a2 | 28 s | 8,870 samples (0 late) | CPU 44 %, Commit 44 %, Application 12 %, System I/O 1 % | cpu.on_cpu 44 %, commit.wal_flush 44 %, app.lock_wait 12 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 44 % | 4,871 µs | 2,559 µs | 1,347 µs |
| c1-arm2 | 28 s | 8,880 samples (65 late) | CPU 50 %, Commit 40 %, Application 10 %, System I/O 1 % | cpu.on_cpu 50 %, commit.wal_flush 40 %, app.lock_wait 10 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 40 % | 4,583 µs | 1,902 µs | 1,200 µs |
| c1-a2 | 28 s | 8,893 samples (0 late) | Commit 74 %, CPU 21 %, Application 3 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 21 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 74 % | 8,597 µs | 1,132 µs | 341 µs |
| c1w-a3 | 28 s | 8,895 samples (0 late) | CPU 48 %, Commit 38 %, Application 13 %, System I/O 1 % | cpu.on_cpu 48 %, commit.wal_flush 38 %, app.lock_wait 13 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 38 % | 4,268 µs | 2,542 µs | 1,367 µs |
| c1w-arm3 | 28 s | 8,903 samples (65 late) | CPU 73 %, Application 20 %, Commit 7 %, System I/O 0 % | cpu.on_cpu 73 %, app.lock_wait 20 %, commit.wal_flush 7 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 7 % | 864 µs | 3,129 µs | 2,573 µs |
| c1-a3 | 28 s | 8,866 samples (0 late) | Commit 69 %, CPU 26 %, Application 3 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 26 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 69 % | 7,293 µs | 1,132 µs | 371 µs |
| c1-arm3 | 28 s | 8,883 samples (33 late) | CPU 54 %, Commit 33 %, Application 13 %, System I/O 0 % | cpu.on_cpu 54 %, commit.wal_flush 33 %, app.lock_wait 13 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 33 % | 3,892 µs | 2,146 µs | 1,536 µs |

## The device's own counters over each cell's window (devsumm.py)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c1w-a1, its window | 27 s | 3,507 writes/s | 59.17 MiB/s | 3,728 µs | 1,499 flushes/s | 290 µs | 43.4 % of the time | 56.2 % of the time |
| c1w-arm1, its window | 27 s | 3,254 writes/s | 30.91 MiB/s | 1,169 µs | 1,452 flushes/s | 324 µs | 47.1 % of the time | 59.4 % of the time |
| c1-a1, its window | 27 s | 1,088 writes/s | 58.38 MiB/s | 21,808 µs | 236 flushes/s | 749 µs | 17.7 % of the time | 50.8 % of the time |
| c1-arm1, its window | 27 s | 3,399 writes/s | 26.89 MiB/s | 1,468 µs | 1,505 flushes/s | 319 µs | 48.0 % of the time | 54.6 % of the time |
| c1w-arm2, its window | 27 s | 3,296 writes/s | 39.18 MiB/s | 2,289 µs | 1,419 flushes/s | 342 µs | 48.5 % of the time | 55.3 % of the time |
| c1w-a2, its window | 27 s | 2,721 writes/s | 55.25 MiB/s | 7,461 µs | 1,075 flushes/s | 455 µs | 49.0 % of the time | 67.7 % of the time |
| c1-arm2, its window | 27 s | 2,417 writes/s | 31.27 MiB/s | 2,513 µs | 1,002 flushes/s | 354 µs | 35.5 % of the time | 49.0 % of the time |
| c1-a2, its window | 27 s | 982 writes/s | 54.70 MiB/s | 20,653 µs | 212 flushes/s | 1,068 µs | 22.6 % of the time | 56.6 % of the time |
| c1w-a3, its window | 27 s | 3,027 writes/s | 59.60 MiB/s | 8,075 µs | 1,215 flushes/s | 398 µs | 48.3 % of the time | 64.9 % of the time |
| c1w-arm3, its window | 27 s | 3,465 writes/s | 32.68 MiB/s | 1,031 µs | 1,549 flushes/s | 299 µs | 46.4 % of the time | 58.6 % of the time |
| c1-a3, its window | 27 s | 1,003 writes/s | 56.27 MiB/s | 14,167 µs | 245 flushes/s | 720 µs | 17.7 % of the time | 50.1 % of the time |
| c1-arm3, its window | 27 s | 2,475 writes/s | 32.23 MiB/s | 2,315 µs | 1,031 flushes/s | 312 µs | 32.2 % of the time | 47.3 % of the time |

## The device's state by the lone syncer, 6 s a line, before every cell (probe.txt)

```
00:54:22 (KST) lone syncer: 45310 syncs in 6.0 s, 8.2 ms and over 236; device: 45351 flushes, 126 us a flush, 431 us a write
00:55:27 (KST) lone syncer: 45697 syncs in 6.0 s, 8.2 ms and over 235; device: 45746 flushes, 127 us a flush, 5193 us a write
00:56:28 (KST) lone syncer: 42444 syncs in 6.0 s, 8.2 ms and over 204; device: 42488 flushes, 135 us a flush, 4712 us a write
00:57:30 (KST) lone syncer: 44920 syncs in 6.0 s, 8.2 ms and over 234; device: 44973 flushes, 128 us a flush, 7669 us a write
00:58:31 (KST) lone syncer: 44068 syncs in 6.0 s, 8.2 ms and over 183; device: 44108 flushes, 129 us a flush, 3499 us a write
00:59:31 (KST) lone syncer: 43456 syncs in 6.0 s, 8.2 ms and over 120; device: 43522 flushes, 132 us a flush, 6360 us a write
01:00:34 (KST) lone syncer: 44852 syncs in 6.0 s, 8.2 ms and over 233; device: 44887 flushes, 128 us a flush, 2947 us a write
01:01:34 (KST) lone syncer: 29588 syncs in 6.0 s, 8.2 ms and over 203; device: 29626 flushes, 196 us a flush, 10668 us a write
01:02:56 (KST) lone syncer: 56730 syncs in 6.0 s, 8.2 ms and over 137; device: 56766 flushes, 100 us a flush, 219 us a write
01:04:05 (KST) lone syncer: 43523 syncs in 6.0 s, 8.2 ms and over 88; device: 43574 flushes, 134 us a flush, 11849 us a write
01:05:14 (KST) lone syncer: 43119 syncs in 6.0 s, 8.2 ms and over 184; device: 43141 flushes, 132 us a flush, 7551 us a write
01:06:14 (KST) lone syncer: 45338 syncs in 6.0 s, 8.2 ms and over 233; device: 45368 flushes, 126 us a flush, 6562 us a write
01:07:20 (KST) lone syncer: 10284 syncs in 6.0 s, 8.2 ms and over 372; device: 10319 flushes, 577 us a flush, 74512 us a write
01:08:42 (KST) lone syncer: 40134 syncs in 6.0 s, 8.2 ms and over 124; device: 40163 flushes, 143 us a flush, 6617 us a write
01:09:43 (KST) lone syncer: 45118 syncs in 6.0 s, 8.2 ms and over 147; device: 45147 flushes, 126 us a flush, 8190 us a write
```

## progress (the archived file's times are UTC; converted here)

```
00:54:16 (KST) start (s2_run.sh, 1260s allowed)
00:54:22 (KST) probe before c1w-a1: 45310 syncs in 6 s
00:54:22 (KST) cell c1w-a1
00:55:20 (KST) cell c1w-a1 rc 0 58s pid 1174789's current affinity list: 0 pid 1174789's new affinity list: 1
00:55:27 (KST) probe before c1w-arm1: 45697 syncs in 6 s
00:55:27 (KST) cell c1w-arm1
00:56:20 (KST) cell c1w-arm1 rc 0 53s pid 1176615's current affinity list: 0 pid 1176615's new affinity list: 1
00:56:28 (KST) probe before c1-a1: 42444 syncs in 6 s
00:56:28 (KST) cell c1-a1
00:57:23 (KST) cell c1-a1 rc 0 55s
00:57:30 (KST) probe before c1-arm1: 44920 syncs in 6 s
00:57:30 (KST) cell c1-arm1
00:58:23 (KST) cell c1-arm1 rc 0 53s
00:58:31 (KST) probe before c1w-arm2: 44068 syncs in 6 s
00:58:31 (KST) cell c1w-arm2
00:59:24 (KST) cell c1w-arm2 rc 0 52s pid 1180858's current affinity list: 0 pid 1180858's new affinity list: 1
00:59:31 (KST) probe before c1w-a2: 43456 syncs in 6 s
00:59:31 (KST) cell c1w-a2
01:00:26 (KST) cell c1w-a2 rc 0 55s pid 1182652's current affinity list: 0 pid 1182652's new affinity list: 1
01:00:34 (KST) probe before c1-arm2: 44852 syncs in 6 s
01:00:34 (KST) cell c1-arm2
01:01:27 (KST) cell c1-arm2 rc 0 52s
01:01:34 (KST) probe before c1-a2: 29588 syncs in 6 s
01:02:56 (KST) probe before c1-a2: 56730 syncs in 6 s
01:02:56 (KST) cell c1-a2
01:03:57 (KST) cell c1-a2 rc 0 60s
01:04:05 (KST) probe before c1w-a3: 43523 syncs in 6 s
01:04:05 (KST) cell c1w-a3
01:05:06 (KST) cell c1w-a3 rc 0 60s pid 1189399's current affinity list: 0 pid 1189399's new affinity list: 1
01:05:14 (KST) probe before c1w-arm3: 43119 syncs in 6 s
01:05:14 (KST) cell c1w-arm3
01:06:07 (KST) cell c1w-arm3 rc 0 52s pid 1191199's current affinity list: 0 pid 1191199's new affinity list: 1
01:06:14 (KST) probe before c1-a3: 45338 syncs in 6 s
01:06:14 (KST) cell c1-a3
01:07:09 (KST) cell c1-a3 rc 0 55s
01:07:20 (KST) probe before c1-arm3: 10284 syncs in 6 s
01:08:42 (KST) probe before c1-arm3: 40134 syncs in 6 s
01:08:42 (KST) cell c1-arm3
01:09:35 (KST) cell c1-arm3 rc 0 53s
01:09:43 (KST) probe at the end: 45118 syncs in 6 s
01:09:43 (KST) done 927s
```
