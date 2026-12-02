# GF-S1: the tables, as s1_archive.sh printed them from this archive

### A cell a row, in the order run

| cell | arm | cores, durability | rate | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | `app.lock_wait` an operation | `sched.run_queue` an operation | `commit.wal_flush` an operation | failed | checks | server alive at return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | A | 1 cores, `group` | 2,299 tps | 5,287 µs | 6,353 µs | 11,641 µs | 0.57 ms | 6.68 ms | 7.93 ms | 23.08 ms | 50.89 ms | 1545.59 ms | 214 µs | 352 µs | 1,131 µs | 10,829 µs | 0 failed | 5 of 5 | yes |
| c1-arm | arm | 1 cores, `group` | 1,913 tps | 1,118 µs | 745 µs | 1,864 µs | 0.73 ms | 4.39 ms | 14.73 ms | 37.06 ms | 66.63 ms | 168.89 ms | 239 µs | 2,781 µs | 3,107 µs | 2,221 µs | 0 failed | 5 of 5 | yes |
| c1-aw | A-w | 1 cores, `group` | 2,749 tps | 3,960 µs | 4,707 µs | 8,667 µs | 0.65 ms | 6.79 ms | 7.85 ms | 20.34 ms | 31.54 ms | 831.23 ms | 216 µs | 356 µs | 1,155 µs | 8,504 µs | 0 failed | 5 of 5 | yes |
| c1-armw | arm-w | 1 cores, `group` | 1,855 tps | 1,165 µs | 821 µs | 1,986 µs | 0.72 ms | 4.66 ms | 14.85 ms | 38.26 ms | 74.49 ms | 222.55 ms | 239 µs | 2,835 µs | 3,117 µs | 2,285 µs | 0 failed | 5 of 5 | yes |
| c1-a2 | A | 1 cores, `group` | 2,690 tps | 4,172 µs | 4,887 µs | 9,059 µs | 0.43 ms | 6.64 ms | 7.74 ms | 21.01 ms | 41.81 ms | 675.54 ms | 211 µs | 350 µs | 1,133 µs | 8,813 µs | 0 failed | 5 of 5 | yes |
| c1-p | P | 1 cores, `group` | 2,554 tps | 3,607 µs | 5,034 µs | 8,641 µs | 0.40 ms | 6.98 ms | 8.18 ms | 26.80 ms | 58.25 ms | 477.08 ms | 221 µs | 364 µs | 1,179 µs | 9,321 µs | 0 failed | 5 of 5 | yes |
| c4-a1 | A | 4 cores, `group` | 4,592 tps | 2,824 µs | 1,225 µs | 4,049 µs | 0.10 ms | 1.63 ms | 3.57 ms | 17.01 ms | 34.15 ms | 663.47 ms | 347 µs | 529 µs | 743 µs | 4,100 µs | 0 failed | 5 of 5 | yes |
| c4-arm | arm | 4 cores, `group` | 3,496 tps | 614 µs | 399 µs | 1,013 µs | 0.13 ms | 2.13 ms | 5.51 ms | 22.16 ms | 45.39 ms | 186.70 ms | 836 µs | 1,570 µs | 1,145 µs | 1,340 µs | 0 failed | 5 of 5 | yes |
| c4-p | P | 4 cores, `group` | 3,240 tps | 5,319 µs | 1,616 µs | 6,935 µs | 0.11 ms | 2.02 ms | 5.14 ms | 25.86 ms | 63.58 ms | 460.05 ms | 354 µs | 471 µs | 683 µs | 7,161 µs | 0 failed | 5 of 5 | yes |
| c4-a2 | A | 4 cores, `group` | 2,408 tps | 6,125 µs | 4,253 µs | 10,378 µs | 0.12 ms | 1.91 ms | 5.07 ms | 31.52 ms | 103.14 ms | 1376.90 ms | 345 µs | 447 µs | 619 µs | 10,737 µs | 0 failed | 5 of 5 | yes |
| c8-a1 | A | 8 cores, `group` | 2,392 tps | 6,389 µs | 4,106 µs | 10,494 µs | 0.10 ms | 1.75 ms | 4.79 ms | 27.44 ms | 94.26 ms | 1361.71 ms | 585 µs | 448 µs | 353 µs | 10,823 µs | 0 failed | 5 of 5 | yes |
| c8-arm | arm | 8 cores, `group` | 2,418 tps | 2,380 µs | 1,413 µs | 3,794 µs | 0.08 ms | 2.18 ms | 7.33 ms | 39.62 ms | 104.36 ms | 578.23 ms | 2,523 µs | 1,785 µs | 730 µs | 4,380 µs | 0 failed | 5 of 5 | yes |
| c8-p | P | 8 cores, `group` | 2,346 tps | 6,986 µs | 3,726 µs | 10,712 µs | 0.09 ms | 2.63 ms | 11.08 ms | 37.50 ms | 87.69 ms | 395.72 ms | 604 µs | 465 µs | 359 µs | 10,968 µs | 0 failed | 5 of 5 | yes |
| c8-a2 | A | 8 cores, `group` | 2,167 tps | 6,786 µs | 5,352 µs | 12,138 µs | 0.10 ms | 1.92 ms | 6.90 ms | 26.82 ms | 100.90 ms | 2691.11 ms | 584 µs | 425 µs | 324 µs | 12,289 µs | 0 failed | 5 of 5 | yes |
| c4s-a1 | A | 4 cores, `strict` | 3,904 tps | 2,292 µs | 1,026 µs | 3,318 µs | 0.08 ms | 2.22 ms | 4.10 ms | 18.31 ms | 51.94 ms | 439.58 ms | 371 µs | 2,339 µs | 650 µs | 3,146 µs | 0 failed | 5 of 5 | yes |
| c4s-arm | arm | 4 cores, `strict` | 3,441 tps | 537 µs | 364 µs | 901 µs | 0.10 ms | 2.84 ms | 6.03 ms | 21.43 ms | 48.97 ms | 288.79 ms | 845 µs | 2,213 µs | 991 µs | 1,203 µs | 0 failed | 5 of 5 | yes |
| c4s-a2 | A | 4 cores, `strict` | 2,446 tps | 4,399 µs | 1,680 µs | 6,080 µs | 0.09 ms | 2.25 ms | 5.18 ms | 26.99 ms | 110.83 ms | 1566.27 ms | 374 µs | 4,284 µs | 636 µs | 5,960 µs | 0 failed | 5 of 5 | yes |
| c4s-p | P | 4 cores, `strict` | 1,730 tps | 6,534 µs | 2,406 µs | 8,940 µs | 0.08 ms | 3.44 ms | 11.91 ms | 63.34 ms | 198.87 ms | 813.84 ms | 381 µs | 7,358 µs | 450 µs | 8,233 µs | 0 failed | 5 of 5 | yes |

### The log's syncs, the rolls and the bodies, over each cell's window

| cell | arm | parked commits | log syncs | a log sync, mean | inline on the reactor (`contention_syncs_inline`) | the writer's (`contention_syncs_writer`) | of 8.2 to 16.4 ms | of 16.4 to 262 ms | of 262 ms and over | rolls | segments removed (`wal_segments_removed`), each reclaim's count | bodies noted in the window: pooled, built | a built body's build, each | a device write, mean | a cache flush, mean | flushes waited out a commit (`contention_wal_flush_wait_out_us`) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | A | 2,151/s | 4,188 syncs | 6,426 µs | 34 syncs | 4,149 syncs | 403 syncs | 104 syncs | 8 syncs | 6 rolls | 8 removed: steps of 1, 2, 1, 1, 2, 1 | not noted (A) | - | 34,182 µs | 1,699 µs | 0 µs |
| c1-arm | arm | 1,889/s | 38,505 syncs | 699 µs | 26 syncs | 38,469 syncs | 689 syncs | 56 syncs | 0 syncs | 6 rolls | 6 removed: steps of 2, 1, 1, 1, 1 | 5 pooled, 0 built | - | 2,287 µs | 404 µs | 0 µs |
| c1-aw | A-w | 2,689/s | 5,219 syncs | 5,155 µs | 22 syncs | 5,190 syncs | 312 syncs | 43 syncs | 7 syncs | 7 rolls | 7 removed: steps of 1, 2, 1, 1, 2 | 0 pooled, 8 built | 393 ms, 545 ms, 557 ms, 630 ms, 558 ms, 866 ms, 233 ms, 524 ms | 27,951 µs | 1,007 µs | 0 µs |
| c1-armw | arm-w | 1,795/s | 36,222 syncs | 744 µs | 8 syncs | 36,208 syncs | 711 syncs | 65 syncs | 0 syncs | 6 rolls | 7 removed: steps of 1, 2, 1, 1, 1, 1 | 5 pooled, 0 built | - | 3,043 µs | 433 µs | 0 µs |
| c1-a2 | A | 2,614/s | 5,071 syncs | 5,307 µs | 29 syncs | 5,035 syncs | 343 syncs | 78 syncs | 7 syncs | 7 rolls | 8 removed: steps of 2, 2, 1, 1, 2 | not noted (A) | - | 24,363 µs | 1,044 µs | 0 µs |
| c1-p | P | 2,670/s | 5,176 syncs | 5,203 µs | 44 syncs | 5,124 syncs | 536 syncs | 115 syncs | 1 syncs | 8 rolls | 8 removed: steps of 2, 2, 1, 2, 1 | 0 pooled, 8 built | 1031 ms, 589 ms, 863 ms, 925 ms, 1021 ms, 911 ms, 671 ms, 2396 ms | 16,591 µs | 1,510 µs | 0 µs |
| c4-a1 | A | 4,420/s | 55,356 syncs | 462 µs | 5 syncs | 55,331 syncs | 743 syncs | 78 syncs | 10 syncs | 12 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 5,303 µs | 327 µs | 2 µs |
| c4-arm | arm | 3,264/s | 68,848 syncs | 372 µs | 12 syncs | 68,831 syncs | 1039 syncs | 57 syncs | 0 syncs | 9 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 10 pooled, 0 built | - | 1,352 µs | 334 µs | 542 µs |
| c4-p | P | 3,235/s | 29,184 syncs | 896 µs | 7 syncs | 29,168 syncs | 1095 syncs | 159 syncs | 2 syncs | 9 rolls | 4 removed: steps of 1, 3 (read in 15 of 28 samples, on core 0 only) | 0 pooled, 10 built | 448 ms, 611 ms, 328 ms, 2045 ms, 524 ms, 708 ms, 848 ms, 707 ms, 254 ms, 2498 ms | 8,684 µs | 776 µs | 1 µs |
| c4-a2 | A | 2,414/s | 20,369 syncs | 1,333 µs | 8 syncs | 20,354 syncs | 691 syncs | 166 syncs | 8 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 16,392 µs | 867 µs | 1 µs |
| c8-a1 | A | 2,371/s | 22,358 syncs | 1,159 µs | 0 syncs | 22,351 syncs | 732 syncs | 146 syncs | 9 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 20,064 µs | 808 µs | 2 µs |
| c8-arm | arm | 2,271/s | 33,313 syncs | 796 µs | 5 syncs | 33,292 syncs | 995 syncs | 149 syncs | 2 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 7 pooled, 0 built | - | 7,427 µs | 728 µs | 2,191 µs |
| c8-p | P | 2,348/s | 20,333 syncs | 1,246 µs | 6 syncs | 20,320 syncs | 928 syncs | 279 syncs | 2 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 0 pooled, 8 built | 1994 ms, 2541 ms, 1204 ms, 566 ms, 1199 ms, 690 ms, 246 ms, 1929 ms | 13,040 µs | 1,119 µs | 1 µs |
| c8-a2 | A | 2,169/s | 19,710 syncs | 1,346 µs | 3 syncs | 19,700 syncs | 791 syncs | 143 syncs | 8 syncs | 7 rolls | not read (the field is core 0's; the sampler's session sat on another core) | not noted (A) | - | 17,497 µs | 891 µs | 1 µs |
| c4s-a1 | A | 3,608/s | 54,866 syncs | 463 µs | 0 syncs | 54,865 syncs | 837 syncs | 77 syncs | 7 syncs | 10 rolls | 6 removed: steps of 2, 1, 3 (read in 24 of 28 samples, on core 0 only) | not noted (A) | - | 4,996 µs | 321 µs | 1 µs |
| c4s-arm | arm | 3,171/s | 72,599 syncs | 347 µs | 7 syncs | 72,583 syncs | 938 syncs | 34 syncs | 0 syncs | 9 rolls | not read (the field is core 0's; the sampler's session sat on another core) | 10 pooled, 0 built | - | 1,139 µs | 304 µs | 531 µs |
| c4s-a2 | A | 2,341/s | 31,672 syncs | 819 µs | 0 syncs | 31,665 syncs | 922 syncs | 90 syncs | 6 syncs | 7 rolls | 8 removed: steps of 1, 2, 2, 1, 2 | not noted (A) | - | 9,840 µs | 576 µs | 1 µs |
| c4s-p | P | 1,596/s | 14,246 syncs | 1,836 µs | 0 syncs | 14,241 syncs | 852 syncs | 365 syncs | 0 syncs | 5 rolls | 8 removed: steps of 1, 2, 1, 2, 2 | 0 pooled, 6 built | 788 ms, 2034 ms, 1371 ms, 2344 ms, 3237 ms, 2510 ms | 17,579 µs | 1,548 µs | 1 µs |

### The A/A spread a group ((max - min) / min over the group's A runs of this pass)

| group | A runs | rate | the two spans | p99 | server CPU an operation |
|---|---|---|---|---|---|
| c1 | 2 runs | 17.0 % | 28.5 % | 21.7 % | 1.2 % |
| c4 | 2 runs | 90.7 % | 156.3 % | 202.0 % | 0.5 % |
| c8 | 2 runs | 10.4 % | 15.7 % | 7.0 % | 0.3 % |
| c4s | 2 runs | 59.6 % | 83.2 % | 113.4 % | 0.7 % |

### Each arm against the group's A runs (the mean of A; the change is arm / mean A - 1)

| group | arm | rate | change | the two spans | change | p50 | p99 | change | max | server CPU an operation | change | `app.lock_wait` | `sched.run_queue` |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1 | A, mean of 2 | 2,495 tps | - | 10,350 µs | - | 7.84 ms | 46.35 ms | - | 1546 ms and 676 ms | 213 µs | - | 351 µs | 1,132 µs |
| c1 | arm | 1,913 tps | -23.3 % | 1,864 µs | -82.0 % | 14.73 ms | 66.63 ms | +43.7 % | 169 ms | 239 µs | +12.5 % | 2,781 µs | 3,107 µs |
| c1 | A-w | 2,749 tps | +10.2 % | 8,667 µs | -16.3 % | 7.85 ms | 31.54 ms | -32.0 % | 831 ms | 216 µs | +1.6 % | 356 µs | 1,155 µs |
| c1 | arm-w | 1,855 tps | -25.6 % | 1,986 µs | -80.8 % | 14.85 ms | 74.49 ms | +60.7 % | 223 ms | 239 µs | +12.3 % | 2,835 µs | 3,117 µs |
| c1 | P | 2,554 tps | +2.4 % | 8,641 µs | -16.5 % | 8.18 ms | 58.25 ms | +25.7 % | 477 ms | 221 µs | +3.9 % | 364 µs | 1,179 µs |
| c4 | A, mean of 2 | 3,500 tps | - | 7,214 µs | - | 4.32 ms | 68.64 ms | - | 663 ms and 1377 ms | 346 µs | - | 488 µs | 681 µs |
| c4 | arm | 3,496 tps | -0.1 % | 1,013 µs | -86.0 % | 5.51 ms | 45.39 ms | -33.9 % | 187 ms | 836 µs | +141.8 % | 1,570 µs | 1,145 µs |
| c4 | P | 3,240 tps | -7.4 % | 6,935 µs | -3.9 % | 5.14 ms | 63.58 ms | -7.4 % | 460 ms | 354 µs | +2.3 % | 471 µs | 683 µs |
| c8 | A, mean of 2 | 2,280 tps | - | 11,316 µs | - | 5.85 ms | 97.58 ms | - | 1362 ms and 2691 ms | 585 µs | - | 437 µs | 339 µs |
| c8 | arm | 2,418 tps | +6.1 % | 3,794 µs | -66.5 % | 7.33 ms | 104.36 ms | +7.0 % | 578 ms | 2,523 µs | +331.6 % | 1,785 µs | 730 µs |
| c8 | P | 2,346 tps | +2.9 % | 10,712 µs | -5.3 % | 11.08 ms | 87.69 ms | -10.1 % | 396 ms | 604 µs | +3.3 % | 465 µs | 359 µs |
| c4s | A, mean of 2 | 3,175 tps | - | 4,699 µs | - | 4.64 ms | 81.38 ms | - | 440 ms and 1566 ms | 373 µs | - | 3,311 µs | 643 µs |
| c4s | arm | 3,441 tps | +8.4 % | 901 µs | -80.8 % | 6.03 ms | 48.97 ms | -39.8 % | 289 ms | 845 µs | +126.7 % | 2,213 µs | 991 µs |
| c4s | P | 1,730 tps | -45.5 % | 8,940 µs | +90.3 % | 11.91 ms | 198.87 ms | +144.4 % | 814 ms | 381 µs | +2.1 % | 7,358 µs | 450 µs |

### The readings, by plan.md's rules

- **H1, the figures**: A's lowest run 2,299 tps, A/A spread 17.0 %, so the line is 1,907 tps. The arm 1,913 tps (not under the line; -16.8 % against A's lowest; 26 of its 38,505 log syncs inline), the arm-w 1,855 tps (under the line; -19.3 % against A's lowest; 8 inline), the A-w 2,749 tps (+19.6 % against A's lowest; 22 inline).
- **H1 by plan.md's rules: not determined - the -w cells are void by the plan's test (inline syncs not 0: c1-armw 8, c1-aw 22), and the arm's own fall is not beyond the spread.** By the order's section 3 alone (the arm-w under A's lowest run by more than the spread): refuted.
- **H2, `strict`**: rate: A 3,904.3 and 2,445.93 tps, spread 59.6 %, band 987.56 to 6,232.23, the arm 3,441.03 tps - inside; p99: A 51.94 and 110.83 ms, spread 113.4 %, band -6.95 to 236.48, the arm 48.97 ms - inside. Not moved.
- **H2, `relaxed`**: not determined - cut (0 A runs, 0 arm runs).
- **H2 not determined** as a whole (a cell cut); what ran is above.
- **H3, c4**: A's mean 7,214 µs (runs 4,049 µs and 10,378 µs; spread 156.3 %), the arm 1,013 µs (fall 86.0 %), P 6,935 µs (fall 3.9 %; not determined (the arm's fall is inside the A/A spread)). A third or more beyond the spread: the arm no, P no.
- **H3, c8**: A's mean 11,316 µs (runs 10,494 µs and 12,138 µs; spread 15.7 %), the arm 3,794 µs (fall 66.5 %), P 10,712 µs (fall 5.3 %; P's fall is under half the arm's). A third or more beyond the spread: the arm yes, P no.
- **H3 not determined** as a whole; each core count is above.

## The server's threads over each window (s1_threads.py)

| cell | window | thread | on a CPU | of the window | waiting for a CPU | timeslices |
|---|---|---|---|---|---|---|
| c1-a1 | 27 s | kds_server (8 threads) | 12.52 s | 46.4 % | 2.13 s | 33,069 slices |
| c1-a1 | 27 s | kds-wal-writer (1 threads) | 0.07 s | 0.3 % | 11.93 s | 8,372 slices |
| c1-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-arm | 27 s | kds_server (8 threads) | 12.19 s | 45.2 % | 0.35 s | 50,686 slices |
| c1-arm | 27 s | kds-wal-writer (1 threads) | 0.23 s | 0.9 % | 9.34 s | 77,020 slices |
| c1-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-aw | 27 s | kds_server (8 threads) | 15.67 s | 58.0 % | 2.03 s | 29,812 slices |
| c1-aw | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 15.67 s | 10,451 slices |
| c1-aw | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-armw | 27 s | kds_server (8 threads) | 11.60 s | 42.9 % | 0.37 s | 48,819 slices |
| c1-armw | 27 s | kds-wal-writer (1 threads) | 0.21 s | 0.8 % | 8.97 s | 72,486 slices |
| c1-armw | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-a2 | 27 s | kds_server (8 threads) | 14.92 s | 55.2 % | 1.91 s | 29,971 slices |
| c1-a2 | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 14.88 s | 10,168 slices |
| c1-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c1-p | 27 s | kds_server (8 threads) | 15.90 s | 58.9 % | 2.46 s | 37,012 slices |
| c1-p | 27 s | kds-wal-writer (1 threads) | 0.09 s | 0.3 % | 14.05 s | 10,320 slices |
| c1-p | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-a1 | 27 s | kds_server (11 threads) | 43.33 s | 160.5 % | 2.03 s | 950,587 slices |
| c4-a1 | 27 s | kds-wal-writer (1 threads) | 0.52 s | 1.9 % | 1.59 s | 116,839 slices |
| c4-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-arm | 27 s | kds_server (11 threads) | 78.71 s | 291.5 % | 1.16 s | 535,772 slices |
| c4-arm | 27 s | kds-wal-writer (1 threads) | 0.55 s | 2.1 % | 0.81 s | 148,697 slices |
| c4-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-p | 27 s | kds_server (11 threads) | 32.29 s | 119.6 % | 1.37 s | 782,634 slices |
| c4-p | 27 s | kds-wal-writer (1 threads) | 0.31 s | 1.1 % | 0.89 s | 61,753 slices |
| c4-p | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4-a2 | 27 s | kds_server (11 threads) | 23.38 s | 86.6 % | 1.10 s | 563,132 slices |
| c4-a2 | 27 s | kds-wal-writer (1 threads) | 0.22 s | 0.8 % | 0.62 s | 42,968 slices |
| c4-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-a1 | 27 s | kds_server (15 threads) | 39.38 s | 145.8 % | 0.82 s | 3,404,158 slices |
| c8-a1 | 27 s | kds-wal-writer (1 threads) | 0.24 s | 0.9 % | 0.20 s | 47,404 slices |
| c8-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-arm | 27 s | kds_server (15 threads) | 163.92 s | 607.1 % | 0.43 s | 1,782,844 slices |
| c8-arm | 27 s | kds-wal-writer (1 threads) | 0.30 s | 1.1 % | 0.12 s | 70,095 slices |
| c8-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-p | 26 s | kds_server (15 threads) | 38.83 s | 149.3 % | 0.64 s | 2,890,274 slices |
| c8-p | 26 s | kds-wal-writer (1 threads) | 0.23 s | 0.9 % | 0.15 s | 43,842 slices |
| c8-p | 26 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c8-a2 | 27 s | kds_server (15 threads) | 35.29 s | 130.7 % | 0.77 s | 2,930,251 slices |
| c8-a2 | 27 s | kds-wal-writer (1 threads) | 0.22 s | 0.8 % | 0.18 s | 41,867 slices |
| c8-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-a1 | 27 s | kds_server (11 threads) | 38.98 s | 144.4 % | 1.86 s | 1,118,342 slices |
| c4s-a1 | 27 s | kds-wal-writer (1 threads) | 0.50 s | 1.9 % | 1.16 s | 117,227 slices |
| c4s-a1 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-arm | 27 s | kds_server (11 threads) | 78.12 s | 289.3 % | 1.18 s | 677,635 slices |
| c4s-arm | 27 s | kds-wal-writer (1 threads) | 0.58 s | 2.1 % | 0.73 s | 158,149 slices |
| c4s-arm | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-a2 | 27 s | kds_server (11 threads) | 25.60 s | 94.8 % | 1.23 s | 713,664 slices |
| c4s-a2 | 27 s | kds-wal-writer (1 threads) | 0.31 s | 1.2 % | 0.71 s | 68,002 slices |
| c4s-a2 | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |
| c4s-p | 27 s | kds_server (11 threads) | 17.82 s | 66.0 % | 0.73 s | 482,662 slices |
| c4s-p | 27 s | kds-wal-writer (1 threads) | 0.17 s | 0.6 % | 0.35 s | 31,005 slices |
| c4s-p | 27 s | others (0 threads) | 0.00 s | 0.0 % | 0.00 s | 0 slices |

## gesumm.py

### Latency and rate

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 2,299 tps | 0.57 ms | 6.68 ms | 7.93 ms | 23.08 ms | 50.89 ms | 1545.59 ms | 214 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c1-arm | 1,913 tps | 0.73 ms | 4.39 ms | 14.73 ms | 37.06 ms | 66.63 ms | 168.89 ms | 239 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c1-aw | 2,749 tps | 0.65 ms | 6.79 ms | 7.85 ms | 20.34 ms | 31.54 ms | 831.23 ms | 216 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1-armw | 1,855 tps | 0.72 ms | 4.66 ms | 14.85 ms | 38.26 ms | 74.49 ms | 222.55 ms | 239 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c1-a2 | 2,690 tps | 0.43 ms | 6.64 ms | 7.74 ms | 21.01 ms | 41.81 ms | 675.54 ms | 211 µs | 0 failed | 5 of 5 | 28 samples | rc 0 58s |
| c1-p | 2,554 tps | 0.40 ms | 6.98 ms | 8.18 ms | 26.80 ms | 58.25 ms | 477.08 ms | 221 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4-a1 | 4,592 tps | 0.10 ms | 1.63 ms | 3.57 ms | 17.01 ms | 34.15 ms | 663.47 ms | 347 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c4-arm | 3,496 tps | 0.13 ms | 2.13 ms | 5.51 ms | 22.16 ms | 45.39 ms | 186.70 ms | 836 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c4-p | 3,240 tps | 0.11 ms | 2.02 ms | 5.14 ms | 25.86 ms | 63.58 ms | 460.05 ms | 354 µs | 0 failed | 5 of 5 | 28 samples | rc 0 54s |
| c4-a2 | 2,408 tps | 0.12 ms | 1.91 ms | 5.07 ms | 31.52 ms | 103.14 ms | 1376.90 ms | 345 µs | 0 failed | 5 of 5 | 28 samples | rc 0 60s |
| c8-a1 | 2,392 tps | 0.10 ms | 1.75 ms | 4.79 ms | 27.44 ms | 94.26 ms | 1361.71 ms | 585 µs | 0 failed | 5 of 5 | 28 samples | rc 0 59s |
| c8-arm | 2,418 tps | 0.08 ms | 2.18 ms | 7.33 ms | 39.62 ms | 104.36 ms | 578.23 ms | 2,523 µs | 0 failed | 5 of 5 | 28 samples | rc 0 63s |
| c8-p | 2,346 tps | 0.09 ms | 2.63 ms | 11.08 ms | 37.50 ms | 87.69 ms | 395.72 ms | 604 µs | 0 failed | 5 of 5 | 27 samples | rc 0 62s |
| c8-a2 | 2,167 tps | 0.10 ms | 1.92 ms | 6.90 ms | 26.82 ms | 100.90 ms | 2691.11 ms | 584 µs | 0 failed | 5 of 5 | 28 samples | rc 0 80s |
| c4s-a1 | 3,904 tps | 0.08 ms | 2.22 ms | 4.10 ms | 18.31 ms | 51.94 ms | 439.58 ms | 371 µs | 0 failed | 5 of 5 | 28 samples | rc 0 56s |
| c4s-arm | 3,441 tps | 0.10 ms | 2.84 ms | 6.03 ms | 21.43 ms | 48.97 ms | 288.79 ms | 845 µs | 0 failed | 5 of 5 | 28 samples | rc 0 53s |
| c4s-a2 | 2,446 tps | 0.09 ms | 2.25 ms | 5.18 ms | 26.99 ms | 110.83 ms | 1566.27 ms | 374 µs | 0 failed | 5 of 5 | 28 samples | rc 0 55s |
| c4s-p | 1,730 tps | 0.08 ms | 3.44 ms | 11.91 ms | 63.34 ms | 198.87 ms | 813.84 ms | 381 µs | 0 failed | 5 of 5 | 28 samples | rc 0 64s |

### The wait by span

| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 2,151/s | 5,287 µs (45.0 %) | 6,353 µs (54.1 %) | 11,641 µs | 102 µs (0.9 %) | 6 % | 94 % | 0 % | 10,829 µs | 1,131 µs | 352 µs |
| c1-arm | 1,889/s | 1,118 µs (49.8 %) | 745 µs (33.2 %) | 1,864 µs | 380 µs (16.9 %) | 4 % | 39 % | 57 % | 2,221 µs | 3,107 µs | 2,781 µs |
| c1-aw | 2,689/s | 3,960 µs (45.2 %) | 4,707 µs (53.7 %) | 8,667 µs | 99 µs (1.1 %) | 6 % | 94 % | 0 % | 8,504 µs | 1,155 µs | 356 µs |
| c1-armw | 1,795/s | 1,165 µs (48.4 %) | 821 µs (34.1 %) | 1,986 µs | 421 µs (17.5 %) | 4 % | 40 % | 56 % | 2,285 µs | 3,117 µs | 2,835 µs |
| c1-a2 | 2,614/s | 4,172 µs (45.6 %) | 4,887 µs (53.4 %) | 9,059 µs | 98 µs (1.1 %) | 6 % | 94 % | 0 % | 8,813 µs | 1,133 µs | 350 µs |
| c1-p | 2,670/s | 3,607 µs (41.2 %) | 5,034 µs (57.6 %) | 8,641 µs | 106 µs (1.2 %) | 6 % | 94 % | 0 % | 9,321 µs | 1,179 µs | 364 µs |
| c4-a1 | 4,420/s | 2,824 µs (68.5 %) | 1,225 µs (29.7 %) | 4,049 µs | 73 µs (1.8 %) | 8 % | 89 % | 3 % | 4,100 µs | 743 µs | 529 µs |
| c4-arm | 3,264/s | 614 µs (43.9 %) | 399 µs (28.5 %) | 1,013 µs | 387 µs (27.6 %) | 8 % | 60 % | 32 % | 1,340 µs | 1,145 µs | 1,570 µs |
| c4-p | 3,235/s | 5,319 µs (75.9 %) | 1,616 µs (23.1 %) | 6,935 µs | 77 µs (1.1 %) | 7 % | 91 % | 2 % | 7,161 µs | 683 µs | 471 µs |
| c4-a2 | 2,414/s | 6,125 µs (58.2 %) | 4,253 µs (40.4 %) | 10,378 µs | 150 µs (1.4 %) | 6 % | 91 % | 2 % | 10,737 µs | 619 µs | 447 µs |
| c8-a1 | 2,371/s | 6,389 µs (60.5 %) | 4,106 µs (38.9 %) | 10,494 µs | 60 µs (0.6 %) | 7 % | 92 % | 1 % | 10,823 µs | 353 µs | 448 µs |
| c8-arm | 2,271/s | 2,380 µs (50.7 %) | 1,413 µs (30.1 %) | 3,794 µs | 903 µs (19.2 %) | 4 % | 62 % | 34 % | 4,380 µs | 730 µs | 1,785 µs |
| c8-p | 2,348/s | 6,986 µs (64.8 %) | 3,726 µs (34.6 %) | 10,712 µs | 70 µs (0.6 %) | 8 % | 91 % | 1 % | 10,968 µs | 359 µs | 465 µs |
| c8-a2 | 2,169/s | 6,786 µs (55.6 %) | 5,352 µs (43.9 %) | 12,138 µs | 58 µs (0.5 %) | 7 % | 92 % | 1 % | 12,289 µs | 324 µs | 425 µs |
| c4s-a1 | 3,608/s | 2,292 µs (67.7 %) | 1,026 µs (30.3 %) | 3,318 µs | 66 µs (2.0 %) | 9 % | 88 % | 3 % | 3,146 µs | 650 µs | 2,339 µs |
| c4s-arm | 3,171/s | 537 µs (42.0 %) | 364 µs (28.5 %) | 901 µs | 378 µs (29.6 %) | 8 % | 61 % | 31 % | 1,203 µs | 991 µs | 2,213 µs |
| c4s-a2 | 2,341/s | 4,399 µs (71.4 %) | 1,680 µs (27.3 %) | 6,080 µs | 82 µs (1.3 %) | 9 % | 89 % | 3 % | 5,960 µs | 636 µs | 4,284 µs |
| c4s-p | 1,596/s | 6,534 µs (72.5 %) | 2,406 µs (26.7 %) | 8,940 µs | 78 µs (0.9 %) | 8 % | 91 % | 1 % | 8,233 µs | 450 µs | 7,358 µs |

### The log's device and the data file's syncs

| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 155/s | 6,426 µs | 8,547/s | 1,897 B | 15.5 MiB/s | 6 rolls | 318 syncs | 25,393 µs | 29.9 % of the window |
| c1-arm | 1,426/s | 699 µs | 2,471/s | 5,404 B | 12.7 MiB/s | 6 rolls | 285 syncs | 10,431 µs | 11.0 % of the window |
| c1-aw | 193/s | 5,155 µs | 10,558/s | 1,756 B | 17.7 MiB/s | 7 rolls | 294 syncs | 17,668 µs | 19.2 % of the window |
| c1-armw | 1,341/s | 744 µs | 2,346/s | 5,639 B | 12.6 MiB/s | 6 rolls | 308 syncs | 12,395 µs | 14.1 % of the window |
| c1-a2 | 188/s | 5,307 µs | 10,303/s | 1,764 B | 17.3 MiB/s | 7 rolls | 273 syncs | 16,684 µs | 16.9 % of the window |
| c1-p | 192/s | 5,203 µs | 10,598/s | 1,772 B | 17.9 MiB/s | 8 rolls | 306 syncs | 19,576 µs | 22.2 % of the window |
| c4-a1 | 2,050/s | 462 µs | 23,948/s | 1,278 B | 29.2 MiB/s | 12 rolls | 405 syncs | 8,577 µs | 12.9 % of the window |
| c4-arm | 2,550/s | 372 µs | 7,704/s | 3,095 B | 22.7 MiB/s | 9 rolls | 501 syncs | 6,826 µs | 12.7 % of the window |
| c4-p | 1,081/s | 896 µs | 20,636/s | 1,139 B | 22.4 MiB/s | 9 rolls | 234 syncs | 25,182 µs | 21.8 % of the window |
| c4-a2 | 754/s | 1,333 µs | 16,160/s | 1,127 B | 17.4 MiB/s | 7 rolls | 214 syncs | 38,425 µs | 30.5 % of the window |
| c8-a1 | 828/s | 1,159 µs | 21,777/s | 847 B | 17.6 MiB/s | 7 rolls | 311 syncs | 24,612 µs | 28.3 % of the window |
| c8-arm | 1,234/s | 796 µs | 7,765/s | 2,239 B | 16.6 MiB/s | 7 rolls | 310 syncs | 24,208 µs | 27.8 % of the window |
| c8-p | 782/s | 1,246 µs | 22,353/s | 834 B | 17.8 MiB/s | 7 rolls | 263 syncs | 33,590 µs | 34.0 % of the window |
| c8-a2 | 730/s | 1,346 µs | 20,587/s | 849 B | 16.7 MiB/s | 7 rolls | 265 syncs | 23,745 µs | 23.3 % of the window |
| c4s-a1 | 2,032/s | 463 µs | 21,623/s | 1,203 B | 24.8 MiB/s | 10 rolls | 193 syncs | 16,615 µs | 11.9 % of the window |
| c4s-arm | 2,689/s | 347 µs | 8,405/s | 2,811 B | 22.5 MiB/s | 9 rolls | 406 syncs | 7,783 µs | 11.7 % of the window |
| c4s-a2 | 1,173/s | 819 µs | 15,283/s | 1,181 B | 17.2 MiB/s | 7 rolls | 167 syncs | 35,503 µs | 22.0 % of the window |
| c4s-p | 528/s | 1,836 µs | 13,279/s | 976 B | 12.4 MiB/s | 5 rolls | 131 syncs | 56,211 µs | 27.3 % of the window |

### Each span's events and time by length (time estimated from buckets)

| cell | span | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over |
|---|---|---|---|---|---|---|
| c1-a1 | log sync | 2.0 % of events, 0 % of time | 85.7 % of events, 42 % of time | 9.6 % of events, 18 % of time | 2.5 % of events, 15 % of time | 0.2 % of events, 25 % of time |
| c1-a1 | `w3_sync_wait` | 21.7 % of events, 1 % of time | 64.4 % of events, 25 % of time | 12.0 % of events, 25 % of time | 1.7 % of events, 13 % of time | 0.2 % of events, 35 % of time |
| c1-a1 | `w4_sync` | 1.0 % of events, 0 % of time | 86.5 % of events, 41 % of time | 9.8 % of events, 19 % of time | 2.5 % of events, 15 % of time | 0.2 % of events, 25 % of time |
| c1-arm | log sync | 80.5 % of events, 39 % of time | 17.6 % of events, 24 % of time | 1.8 % of events, 30 % of time | 0.1 % of events, 7 % of time | 0.0 % of events, 0 % of time |
| c1-arm | `w3_sync_wait` | 81.5 % of events, 17 % of time | 13.8 % of events, 24 % of time | 4.1 % of events, 44 % of time | 0.6 % of events, 15 % of time | 0.0 % of events, 0 % of time |
| c1-arm | `w4_sync` | 82.0 % of events, 36 % of time | 15.7 % of events, 21 % of time | 2.1 % of events, 34 % of time | 0.2 % of events, 9 % of time | 0.0 % of events, 0 % of time |
| c1-aw | log sync | 1.2 % of events, 0 % of time | 91.9 % of events, 59 % of time | 6.0 % of events, 15 % of time | 0.8 % of events, 9 % of time | 0.1 % of events, 17 % of time |
| c1-aw | `w3_sync_wait` | 22.6 % of events, 1 % of time | 69.6 % of events, 36 % of time | 7.0 % of events, 20 % of time | 0.6 % of events, 10 % of time | 0.2 % of events, 34 % of time |
| c1-aw | `w4_sync` | 0.8 % of events, 0 % of time | 92.3 % of events, 64 % of time | 6.0 % of events, 16 % of time | 0.9 % of events, 11 % of time | 0.1 % of events, 9 % of time |
| c1-armw | log sync | 78.6 % of events, 36 % of time | 19.2 % of events, 25 % of time | 2.0 % of events, 31 % of time | 0.2 % of events, 8 % of time | 0.0 % of events, 0 % of time |
| c1-armw | `w3_sync_wait` | 80.4 % of events, 16 % of time | 14.5 % of events, 25 % of time | 4.6 % of events, 47 % of time | 0.5 % of events, 11 % of time | 0.0 % of events, 0 % of time |
| c1-armw | `w4_sync` | 79.7 % of events, 32 % of time | 17.6 % of events, 22 % of time | 2.5 % of events, 36 % of time | 0.3 % of events, 10 % of time | 0.0 % of events, 0 % of time |
| c1-a2 | log sync | 1.7 % of events, 0 % of time | 89.8 % of events, 54 % of time | 6.8 % of events, 16 % of time | 1.5 % of events, 12 % of time | 0.1 % of events, 18 % of time |
| c1-a2 | `w3_sync_wait` | 22.9 % of events, 1 % of time | 67.0 % of events, 31 % of time | 8.7 % of events, 23 % of time | 1.1 % of events, 11 % of time | 0.3 % of events, 35 % of time |
| c1-a2 | `w4_sync` | 1.1 % of events, 0 % of time | 90.6 % of events, 58 % of time | 6.7 % of events, 17 % of time | 1.6 % of events, 14 % of time | 0.1 % of events, 10 % of time |
| c1-p | log sync | 1.8 % of events, 0 % of time | 85.6 % of events, 56 % of time | 10.4 % of events, 26 % of time | 2.2 % of events, 17 % of time | 0.0 % of events, 2 % of time |
| c1-p | `w3_sync_wait` | 20.5 % of events, 1 % of time | 65.7 % of events, 41 % of time | 12.2 % of events, 39 % of time | 1.5 % of events, 17 % of time | 0.0 % of events, 2 % of time |
| c1-p | `w4_sync` | 1.1 % of events, 0 % of time | 86.8 % of events, 56 % of time | 9.8 % of events, 25 % of time | 2.2 % of events, 17 % of time | 0.0 % of events, 2 % of time |
| c4-a1 | log sync | 95.9 % of events, 34 % of time | 2.6 % of events, 10 % of time | 1.3 % of events, 32 % of time | 0.1 % of events, 10 % of time | 0.0 % of events, 14 % of time |
| c4-a1 | `w3_sync_wait` | 69.0 % of events, 2 % of time | 14.6 % of events, 13 % of time | 15.4 % of events, 60 % of time | 1.0 % of events, 12 % of time | 0.1 % of events, 13 % of time |
| c4-a1 | `w4_sync` | 92.8 % of events, 13 % of time | 5.0 % of events, 8 % of time | 1.5 % of events, 13 % of time | 0.6 % of events, 18 % of time | 0.2 % of events, 47 % of time |
| c4-arm | log sync | 96.0 % of events, 38 % of time | 2.4 % of events, 11 % of time | 1.5 % of events, 45 % of time | 0.1 % of events, 6 % of time | 0.0 % of events, 0 % of time |
| c4-arm | `w3_sync_wait` | 88.4 % of events, 10 % of time | 8.7 % of events, 33 % of time | 2.8 % of events, 52 % of time | 0.1 % of events, 5 % of time | 0.0 % of events, 0 % of time |
| c4-arm | `w4_sync` | 95.7 % of events, 36 % of time | 2.7 % of events, 12 % of time | 1.5 % of events, 41 % of time | 0.2 % of events, 12 % of time | 0.0 % of events, 0 % of time |
| c4-p | log sync | 91.4 % of events, 18 % of time | 4.2 % of events, 9 % of time | 3.8 % of events, 49 % of time | 0.5 % of events, 21 % of time | 0.0 % of events, 3 % of time |
| c4-p | `w3_sync_wait` | 48.5 % of events, 1 % of time | 15.6 % of events, 7 % of time | 32.1 % of events, 67 % of time | 3.8 % of events, 23 % of time | 0.0 % of events, 2 % of time |
| c4-p | `w4_sync` | 85.8 % of events, 11 % of time | 7.4 % of events, 9 % of time | 5.2 % of events, 37 % of time | 1.6 % of events, 35 % of time | 0.0 % of events, 9 % of time |
| c4-a2 | log sync | 89.9 % of events, 12 % of time | 5.9 % of events, 10 % of time | 3.4 % of events, 30 % of time | 0.8 % of events, 28 % of time | 0.0 % of events, 21 % of time |
| c4-a2 | `w3_sync_wait` | 47.8 % of events, 1 % of time | 19.1 % of events, 6 % of time | 29.1 % of events, 54 % of time | 3.9 % of events, 31 % of time | 0.1 % of events, 7 % of time |
| c4-a2 | `w4_sync` | 76.8 % of events, 4 % of time | 15.0 % of events, 9 % of time | 5.3 % of events, 15 % of time | 2.6 % of events, 30 % of time | 0.3 % of events, 43 % of time |
| c8-a1 | log sync | 91.1 % of events, 12 % of time | 4.9 % of events, 8 % of time | 3.3 % of events, 33 % of time | 0.7 % of events, 21 % of time | 0.0 % of events, 26 % of time |
| c8-a1 | `w3_sync_wait` | 47.2 % of events, 1 % of time | 16.2 % of events, 5 % of time | 33.7 % of events, 63 % of time | 2.7 % of events, 17 % of time | 0.2 % of events, 15 % of time |
| c8-a1 | `w4_sync` | 82.9 % of events, 4 % of time | 10.1 % of events, 5 % of time | 4.8 % of events, 13 % of time | 1.9 % of events, 24 % of time | 0.3 % of events, 55 % of time |
| c8-arm | log sync | 91.3 % of events, 17 % of time | 5.3 % of events, 13 % of time | 3.0 % of events, 45 % of time | 0.4 % of events, 22 % of time | 0.0 % of events, 3 % of time |
| c8-arm | `w3_sync_wait` | 68.6 % of events, 2 % of time | 20.5 % of events, 19 % of time | 9.1 % of events, 45 % of time | 1.7 % of events, 33 % of time | 0.0 % of events, 0 % of time |
| c8-arm | `w4_sync` | 86.8 % of events, 10 % of time | 8.4 % of events, 12 % of time | 3.6 % of events, 30 % of time | 1.2 % of events, 42 % of time | 0.0 % of events, 7 % of time |
| c8-p | log sync | 90.0 % of events, 11 % of time | 4.1 % of events, 8 % of time | 4.6 % of events, 43 % of time | 1.4 % of events, 36 % of time | 0.0 % of events, 3 % of time |
| c8-p | `w3_sync_wait` | 40.0 % of events, 0 % of time | 16.9 % of events, 8 % of time | 35.0 % of events, 56 % of time | 8.2 % of events, 36 % of time | 0.0 % of events, 0 % of time |
| c8-p | `w4_sync` | 75.8 % of events, 4 % of time | 9.4 % of events, 8 % of time | 9.6 % of events, 30 % of time | 5.1 % of events, 49 % of time | 0.1 % of events, 10 % of time |
| c8-a2 | log sync | 91.2 % of events, 10 % of time | 4.0 % of events, 6 % of time | 4.0 % of events, 35 % of time | 0.7 % of events, 19 % of time | 0.0 % of events, 29 % of time |
| c8-a2 | `w3_sync_wait` | 43.0 % of events, 1 % of time | 14.9 % of events, 5 % of time | 39.2 % of events, 68 % of time | 2.8 % of events, 17 % of time | 0.1 % of events, 9 % of time |
| c8-a2 | `w4_sync` | 78.3 % of events, 3 % of time | 14.0 % of events, 6 % of time | 5.0 % of events, 10 % of time | 2.3 % of events, 17 % of time | 0.3 % of events, 65 % of time |
| c4s-a1 | log sync | 95.7 % of events, 33 % of time | 2.6 % of events, 8 % of time | 1.5 % of events, 37 % of time | 0.1 % of events, 13 % of time | 0.0 % of events, 10 % of time |
| c4s-a1 | `w3_sync_wait` | 73.2 % of events, 2 % of time | 10.7 % of events, 9 % of time | 15.2 % of events, 71 % of time | 0.8 % of events, 14 % of time | 0.0 % of events, 4 % of time |
| c4s-a1 | `w4_sync` | 94.2 % of events, 16 % of time | 3.9 % of events, 6 % of time | 1.4 % of events, 16 % of time | 0.3 % of events, 20 % of time | 0.1 % of events, 42 % of time |
| c4s-arm | log sync | 95.7 % of events, 40 % of time | 2.9 % of events, 15 % of time | 1.3 % of events, 41 % of time | 0.0 % of events, 4 % of time | 0.0 % of events, 0 % of time |
| c4s-arm | `w3_sync_wait` | 88.9 % of events, 12 % of time | 8.9 % of events, 35 % of time | 2.1 % of events, 45 % of time | 0.2 % of events, 8 % of time | 0.0 % of events, 0 % of time |
| c4s-arm | `w4_sync` | 95.4 % of events, 39 % of time | 3.2 % of events, 15 % of time | 1.3 % of events, 38 % of time | 0.1 % of events, 8 % of time | 0.0 % of events, 0 % of time |
| c4s-a2 | log sync | 94.6 % of events, 20 % of time | 2.2 % of events, 5 % of time | 2.9 % of events, 42 % of time | 0.3 % of events, 18 % of time | 0.0 % of events, 15 % of time |
| c4s-a2 | `w3_sync_wait` | 63.1 % of events, 1 % of time | 9.1 % of events, 4 % of time | 26.2 % of events, 69 % of time | 1.6 % of events, 16 % of time | 0.1 % of events, 9 % of time |
| c4s-a2 | `w4_sync` | 93.2 % of events, 11 % of time | 3.2 % of events, 4 % of time | 2.7 % of events, 19 % of time | 0.7 % of events, 24 % of time | 0.1 % of events, 43 % of time |
| c4s-p | log sync | 81.7 % of events, 8 % of time | 9.8 % of events, 9 % of time | 6.0 % of events, 38 % of time | 2.6 % of events, 45 % of time | 0.0 % of events, 0 % of time |
| c4s-p | `w3_sync_wait` | 42.3 % of events, 1 % of time | 17.9 % of events, 5 % of time | 31.5 % of events, 54 % of time | 8.3 % of events, 40 % of time | 0.0 % of events, 0 % of time |
| c4s-p | `w4_sync` | 77.2 % of events, 7 % of time | 13.4 % of events, 10 % of time | 5.8 % of events, 29 % of time | 3.5 % of events, 54 % of time | 0.0 % of events, 0 % of time |

### The long syncs, and H2

| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |
|---|---|---|---|---|---|---|---|
| c1-a1 | 515 syncs (12.3 %) | 58.0 % | 230 syncs (44.7 %) | 85 syncs (2.0 %) | 5 syncs (5.9 %) | 19.1 % | 49.2 % |
| c1-arm | 745 syncs (1.9 %) | 36.9 % | 148 syncs (19.9 %) | 30995 syncs (80.5 %) | 426 syncs (1.4 %) | 2.5 % | 28.3 % |
| c1-aw | 362 syncs (6.9 %) | 40.6 % | 151 syncs (41.7 %) | 61 syncs (1.2 %) | 7 syncs (11.5 %) | 13.8 % | 37.1 % |
| c1-armw | 776 syncs (2.1 %) | 38.9 % | 203 syncs (26.2 %) | 28486 syncs (78.6 %) | 518 syncs (1.8 %) | 3.0 % | 32.8 % |
| c1-a2 | 428 syncs (8.4 %) | 46.0 % | 190 syncs (44.4 %) | 87 syncs (1.7 %) | 9 syncs (10.3 %) | 13.9 % | 33.4 % |
| c1-p | 652 syncs (12.6 %) | 44.0 % | 228 syncs (35.0 %) | 94 syncs (1.8 %) | 10 syncs (10.6 %) | 15.7 % | 40.8 % |
| c4-a1 | 831 syncs (1.5 %) | 56.7 % | 156 syncs (18.8 %) | 53073 syncs (95.9 %) | 1218 syncs (2.3 %) | 2.7 % | 37.4 % |
| c4-arm | 1096 syncs (1.6 %) | 51.1 % | 225 syncs (20.5 %) | 66074 syncs (96.0 %) | 2046 syncs (3.1 %) | 3.6 % | 43.1 % |
| c4-p | 1256 syncs (4.3 %) | 73.1 % | 220 syncs (17.5 %) | 26688 syncs (91.4 %) | 524 syncs (2.0 %) | 2.9 % | 36.0 % |
| c4-a2 | 865 syncs (4.2 %) | 78.4 % | 285 syncs (32.9 %) | 18303 syncs (89.9 %) | 283 syncs (1.5 %) | 3.2 % | 43.4 % |
| c8-a1 | 887 syncs (4.0 %) | 80.0 % | 260 syncs (29.3 %) | 20366 syncs (91.1 %) | 527 syncs (2.6 %) | 4.4 % | 47.2 % |
| c8-arm | 1146 syncs (3.4 %) | 70.3 % | 310 syncs (27.1 %) | 30407 syncs (91.3 %) | 725 syncs (2.4 %) | 3.3 % | 46.6 % |
| c8-p | 1209 syncs (5.9 %) | 81.7 % | 339 syncs (28.0 %) | 18297 syncs (90.0 %) | 394 syncs (2.2 %) | 4.3 % | 50.5 % |
| c8-a2 | 942 syncs (4.8 %) | 83.1 % | 244 syncs (25.9 %) | 17977 syncs (91.2 %) | 345 syncs (1.9 %) | 4.1 % | 39.4 % |
| c4s-a1 | 921 syncs (1.7 %) | 59.0 % | 162 syncs (17.6 %) | 52522 syncs (95.7 %) | 431 syncs (0.8 %) | 1.2 % | 23.6 % |
| c4s-arm | 972 syncs (1.3 %) | 45.4 % | 214 syncs (22.0 %) | 69502 syncs (95.7 %) | 1737 syncs (2.5 %) | 2.8 % | 36.3 % |
| c4s-a2 | 1018 syncs (3.2 %) | 74.7 % | 171 syncs (16.8 %) | 29948 syncs (94.6 %) | 285 syncs (1.0 %) | 1.7 % | 32.1 % |
| c4s-p | 1217 syncs (8.5 %) | 83.2 % | 209 syncs (17.2 %) | 11635 syncs (81.7 %) | 86 syncs (0.7 %) | 2.4 % | 35.2 % |

### Log syncs begun beside a data-file sync, by length and by time

| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |
|---|---|---|---|---|---|---|---|
| c1-a1 | 403 syncs, 168 of them beside | 104 syncs, 59 of them beside | 8 syncs, 3 of them beside | 10,998 µs | 5,345 µs | 32.7 % | 83.2 % of what it was |
| c1-arm | 689 syncs, 122 of them beside | 56 syncs, 26 of them beside | 0 syncs, 0 of them beside | 3,511 µs | 628 µs | 12.3 % | 89.9 % of what it was |
| c1-aw | 312 syncs, 126 of them beside | 43 syncs, 25 of them beside | 7 syncs, 0 of them beside | 6,626 µs | 4,919 µs | 17.8 % | 95.4 % of what it was |
| c1-armw | 711 syncs, 162 of them beside | 65 syncs, 41 of them beside | 0 syncs, 0 of them beside | 3,867 µs | 647 µs | 15.7 % | 87.0 % of what it was |
| c1-a2 | 343 syncs, 132 of them beside | 78 syncs, 58 of them beside | 7 syncs, 0 of them beside | 7,357 µs | 4,976 µs | 19.3 % | 93.8 % of what it was |
| c1-p | 536 syncs, 172 of them beside | 115 syncs, 55 of them beside | 1 syncs, 1 of them beside | 8,365 µs | 4,614 µs | 25.2 % | 88.7 % of what it was |
| c4-a1 | 743 syncs, 98 of them beside | 78 syncs, 58 of them beside | 10 syncs, 0 of them beside | 2,436 µs | 406 µs | 14.5 % | 87.9 % of what it was |
| c4-arm | 1039 syncs, 198 of them beside | 57 syncs, 27 of them beside | 0 syncs, 0 of them beside | 1,534 µs | 328 µs | 14.9 % | 88.3 % of what it was |
| c4-p | 1095 syncs, 132 of them beside | 159 syncs, 86 of them beside | 2 syncs, 2 of them beside | 7,300 µs | 707 µs | 23.3 % | 78.9 % of what it was |
| c4-a2 | 691 syncs, 161 of them beside | 166 syncs, 124 of them beside | 8 syncs, 0 of them beside | 13,222 µs | 942 µs | 31.6 % | 70.6 % of what it was |
| c8-a1 | 732 syncs, 179 of them beside | 146 syncs, 78 of them beside | 9 syncs, 3 of them beside | 8,233 µs | 837 µs | 30.9 % | 72.2 % of what it was |
| c8-arm | 995 syncs, 203 of them beside | 149 syncs, 105 of them beside | 2 syncs, 2 of them beside | 7,148 µs | 577 µs | 30.0 % | 72.4 % of what it was |
| c8-p | 928 syncs, 198 of them beside | 279 syncs, 139 of them beside | 2 syncs, 2 of them beside | 10,558 µs | 829 µs | 36.3 % | 66.5 % of what it was |
| c8-a2 | 791 syncs, 140 of them beside | 143 syncs, 103 of them beside | 8 syncs, 1 of them beside | 8,199 µs | 1,049 µs | 25.3 % | 78.0 % of what it was |
| c4s-a1 | 837 syncs, 111 of them beside | 77 syncs, 51 of them beside | 7 syncs, 0 of them beside | 4,984 µs | 407 µs | 13.0 % | 88.1 % of what it was |
| c4s-arm | 938 syncs, 183 of them beside | 34 syncs, 31 of them beside | 0 syncs, 0 of them beside | 1,687 µs | 308 µs | 13.9 % | 88.7 % of what it was |
| c4s-a2 | 922 syncs, 89 of them beside | 90 syncs, 80 of them beside | 6 syncs, 2 of them beside | 11,117 µs | 636 µs | 23.7 % | 77.6 % of what it was |
| c4s-p | 852 syncs, 75 of them beside | 365 syncs, 134 of them beside | 0 syncs, 0 of them beside | 21,875 µs | 1,353 µs | 28.0 % | 73.7 % of what it was |

### What a sync covered, by its length

| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |
|---|---|---|---|---|
| c1-a1 | 57,493 B | 102,822 B | 125,075 B | 119,601 B |
| c1-arm | 8,770 B | 11,396 B | 15,068 B | 22,085 B |
| c1-aw | 72,948 B | 94,817 B | 114,730 B | 111,706 B |
| c1-armw | 9,074 B | 11,928 B | 18,627 B | 37,029 B |
| c1-a2 | 69,858 B | 95,442 B | 116,222 B | 116,521 B |
| c1-p | 69,871 B | 97,328 B | 102,964 B | 119,432 B |
| c4-a1 | 14,142 B | 34,437 B | 20,644 B | 115,071 B |
| c4-arm | 9,201 B | 13,030 B | 11,803 B | 30,955 B |
| c4-p | 19,506 B | 42,330 B | 40,412 B | 105,957 B |
| c4-a2 | 18,759 B | 68,959 B | 59,734 B | 138,300 B |
| c8-a1 | 19,310 B | 46,084 B | 51,887 B | 100,148 B |
| c8-arm | 12,911 B | 23,535 B | 24,730 B | 71,077 B |
| c8-p | 18,877 B | 56,001 B | 65,680 B | 115,306 B |
| c8-a2 | 19,146 B | 96,537 B | 41,994 B | 120,191 B |
| c4s-a1 | 12,301 B | 23,650 B | 18,898 B | 83,790 B |
| c4s-arm | 8,664 B | 10,763 B | 12,303 B | 44,122 B |
| c4s-a2 | 14,582 B | 29,876 B | 22,962 B | 85,303 B |
| c4s-p | 21,301 B | 33,141 B | 36,406 B | 68,281 B |

### The writer's thread

| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |
|---|---|---|---|
| c1-a1 | CPU 0 | 2.7 ms/s | 2,848 µs |
| c1-arm | CPU 0 | 8.5 ms/s | 243 µs |
| c1-aw | CPU 0 | 3.3 ms/s | 3,003 µs |
| c1-armw | CPU 0 | 7.9 ms/s | 248 µs |
| c1-a2 | CPU 0 | 3.2 ms/s | 2,934 µs |
| c1-p | CPU 0 | 3.2 ms/s | 2,715 µs |
| c4-a1 | CPU 0 | 19.2 ms/s | 29 µs |
| c4-arm | CPU 1 | 20.5 ms/s | 12 µs |
| c4-p | CPU 3 | 11.3 ms/s | 30 µs |
| c4-a2 | CPU 3 | 8.0 ms/s | 30 µs |
| c8-a1 | CPU 6 | 9.0 ms/s | 9 µs |
| c8-arm | CPU 3 | 11.1 ms/s | 4 µs |
| c8-p | CPU 7 | 9.0 ms/s | 7 µs |
| c8-a2 | CPU 3 | 8.3 ms/s | 9 µs |
| c4s-a1 | CPU 0 | 18.7 ms/s | 21 µs |
| c4s-arm | CPU 2 | 21.4 ms/s | 10 µs |
| c4s-a2 | CPU 0 | 11.5 ms/s | 22 µs |
| c4s-p | CPU 0 | 6.3 ms/s | 25 µs |

## Waits (last run) (s1_waits.py; every cell is run once and is its own last run)

| cell | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush` | `sched.run_queue` | `app.lock_wait` |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 28 s | 8,980 samples (31 late) | Commit 79 %, CPU 17 %, Application 2 %, System I/O 2 % | commit.wal_flush 79 %, cpu.on_cpu 17 %, app.lock_wait 2 %, sysio.wal_write 2 %, sysio.checkpoint 0 % | core 0: 79 % | 10,829 µs | 1,131 µs | 352 µs |
| c1-arm | 28 s | 8,951 samples (260 late) | CPU 69 %, Application 17 %, Commit 14 %, System I/O 0 % | cpu.on_cpu 69 %, app.lock_wait 17 %, commit.wal_flush 14 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 14 % | 2,221 µs | 3,107 µs | 2,781 µs |
| c1-aw | 28 s | 8,876 samples (0 late) | Commit 71 %, CPU 24 %, Application 3 %, System I/O 1 % | commit.wal_flush 71 %, cpu.on_cpu 24 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 71 % | 8,504 µs | 1,155 µs | 356 µs |
| c1-armw | 28 s | 8,969 samples (131 late) | CPU 67 %, Application 17 %, Commit 15 %, System I/O 0 % | cpu.on_cpu 67 %, app.lock_wait 17 %, commit.wal_flush 15 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 15 % | 2,285 µs | 3,117 µs | 2,835 µs |
| c1-a2 | 28 s | 8,915 samples (0 late) | Commit 76 %, CPU 20 %, Application 3 %, System I/O 1 % | commit.wal_flush 76 %, cpu.on_cpu 20 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 76 % | 8,813 µs | 1,133 µs | 350 µs |
| c1-p | 28 s | 8,902 samples (63 late) | Commit 75 %, CPU 21 %, Application 3 %, System I/O 1 % | commit.wal_flush 75 %, cpu.on_cpu 21 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 75 % | 9,321 µs | 1,179 µs | 364 µs |
| c4-a1 | 28 s | 8,463 samples (0 late) | Commit 62 %, CPU 29 %, Application 8 %, System I/O 1 % | commit.wal_flush 62 %, cpu.on_cpu 29 %, app.lock_wait 8 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | core 0: 15 %, core 1: 16 %, core 2: 16 %, core 3: 16 % | 4,100 µs | 743 µs | 529 µs |
| c4-arm | 28 s | 8,706 samples (51 late) | CPU 65 %, Application 18 %, Commit 16 %, System I/O 0 % | cpu.on_cpu 65 %, app.lock_wait 18 %, commit.wal_flush 16 %, sysio.checkpoint 0 %, sysio.wal_write 0 % | core 0: 4 %, core 1: 4 %, core 2: 4 %, core 3: 5 % | 1,340 µs | 1,145 µs | 1,570 µs |
| c4-p | 28 s | 8,579 samples (0 late) | Commit 73 %, CPU 21 %, Application 6 %, System I/O 1 % | commit.wal_flush 73 %, cpu.on_cpu 21 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 19 %, core 1: 17 %, core 2: 20 %, core 3: 17 % | 7,161 µs | 683 µs | 471 µs |
| c4-a2 | 28 s | 8,741 samples (9 late) | Commit 80 %, CPU 15 %, Application 4 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 15 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 18 %, core 1: 18 %, core 2: 20 %, core 3: 24 % | 10,737 µs | 619 µs | 447 µs |
| c8-a1 | 28 s | 8,653 samples (0 late) | Commit 85 %, CPU 10 %, Application 4 %, System I/O 1 % | commit.wal_flush 85 %, cpu.on_cpu 10 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 10 %, core 1: 11 %, core 2: 12 %, core 3: 9 %, core 4: 12 %, core 5: 10 %, core 6: 10 %, core 7: 11 % | 10,823 µs | 353 µs | 448 µs |
| c8-arm | 28 s | 8,687 samples (362 late) | CPU 51 %, Commit 34 %, Application 14 %, System I/O 1 % | cpu.on_cpu 51 %, commit.wal_flush 34 %, app.lock_wait 14 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 4 %, core 1: 4 %, core 2: 4 %, core 3: 4 %, core 4: 4 %, core 5: 4 %, core 6: 4 %, core 7: 5 % | 4,380 µs | 730 µs | 1,785 µs |
| c8-p | 28 s | 8,542 samples (0 late) | Commit 83 %, CPU 12 %, Application 4 %, System I/O 1 % | commit.wal_flush 83 %, cpu.on_cpu 12 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 8 %, core 1: 11 %, core 2: 9 %, core 3: 15 %, core 4: 10 %, core 5: 10 %, core 6: 9 %, core 7: 10 % | 10,968 µs | 359 µs | 465 µs |
| c8-a2 | 28 s | 8,523 samples (26 late) | Commit 84 %, CPU 11 %, Application 3 %, System I/O 1 % | commit.wal_flush 84 %, cpu.on_cpu 11 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | core 0: 10 %, core 1: 12 %, core 2: 12 %, core 3: 10 %, core 4: 10 %, core 5: 10 %, core 6: 11 %, core 7: 10 % | 12,289 µs | 324 µs | 425 µs |
| c4s-a1 | 28 s | 8,485 samples (0 late) | Commit 47 %, Application 31 %, CPU 21 %, System I/O 0 % | commit.wal_flush 41 %, app.lock_wait 31 %, cpu.on_cpu 21 %, commit.ceiling_wait 7 %, sysio.wal_write 0 % | core 0: 11 %, core 1: 10 %, core 2: 10 %, core 3: 9 % | 3,146 µs | 650 µs | 2,339 µs |
| c4s-arm | 28 s | 8,655 samples (186 late) | CPU 56 %, Application 25 %, Commit 19 %, System I/O 0 % | cpu.on_cpu 56 %, app.lock_wait 25 %, commit.wal_flush 13 %, commit.ceiling_wait 5 %, sysio.wal_write 0 % | core 0: 3 %, core 1: 3 %, core 2: 3 %, core 3: 3 % | 1,203 µs | 991 µs | 2,213 µs |
| c4s-a2 | 28 s | 8,668 samples (29 late) | Commit 53 %, Application 34 %, CPU 12 %, System I/O 1 % | commit.wal_flush 48 %, app.lock_wait 34 %, cpu.on_cpu 12 %, commit.ceiling_wait 5 %, sysio.wal_write 1 % | core 0: 12 %, core 1: 11 %, core 2: 11 %, core 3: 14 % | 5,960 µs | 636 µs | 4,284 µs |
| c4s-p | 28 s | 8,769 samples (0 late) | Commit 49 %, Application 41 %, CPU 9 %, System I/O 1 % | commit.wal_flush 43 %, app.lock_wait 41 %, cpu.on_cpu 9 %, commit.ceiling_wait 6 %, sysio.wal_write 1 % | core 0: 10 %, core 1: 11 %, core 2: 11 %, core 3: 11 % | 8,233 µs | 450 µs | 7,358 µs |

## The device's own counters over each cell's window (devsumm.py)

| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|---|
| c1-a1, its window | 27 s | 870 writes/s | 47.19 MiB/s | 34,182 µs | 173 flushes/s | 1,699 µs | 29.4 % of the time | 66.2 % of the time |
| c1-arm, its window | 27 s | 3,287 writes/s | 24.04 MiB/s | 2,287 µs | 1,450 flushes/s | 404 µs | 58.6 % of the time | 63.0 % of the time |
| c1-aw, its window | 27 s | 925 writes/s | 52.01 MiB/s | 27,951 µs | 210 flushes/s | 1,007 µs | 21.2 % of the time | 55.6 % of the time |
| c1-armw, its window | 27 s | 3,172 writes/s | 25.75 MiB/s | 3,043 µs | 1,358 flushes/s | 433 µs | 58.8 % of the time | 64.7 % of the time |
| c1-a2, its window | 27 s | 907 writes/s | 51.49 MiB/s | 24,363 µs | 207 flushes/s | 1,044 µs | 21.6 % of the time | 57.7 % of the time |
| c1-p, its window | 27 s | 947 writes/s | 51.91 MiB/s | 16,591 µs | 222 flushes/s | 1,510 µs | 33.5 % of the time | 62.3 % of the time |
| c4-a1, its window | 27 s | 5,412 writes/s | 92.13 MiB/s | 5,303 µs | 2,006 flushes/s | 327 µs | 65.7 % of the time | 88.8 % of the time |
| c4-arm, its window | 27 s | 6,263 writes/s | 48.77 MiB/s | 1,352 µs | 2,555 flushes/s | 334 µs | 85.4 % of the time | 94.0 % of the time |
| c4-p, its window | 27 s | 3,285 writes/s | 69.02 MiB/s | 8,684 µs | 1,082 flushes/s | 776 µs | 84.0 % of the time | 93.5 % of the time |
| c4-a2, its window | 27 s | 2,662 writes/s | 54.10 MiB/s | 16,392 µs | 779 flushes/s | 867 µs | 67.6 % of the time | 94.8 % of the time |
| c8-a1, its window | 27 s | 2,726 writes/s | 56.23 MiB/s | 20,064 µs | 818 flushes/s | 808 µs | 66.1 % of the time | 96.5 % of the time |
| c8-arm, its window | 27 s | 3,459 writes/s | 33.96 MiB/s | 7,427 µs | 1,252 flushes/s | 728 µs | 91.2 % of the time | 98.8 % of the time |
| c8-p, its window | 27 s | 2,702 writes/s | 56.35 MiB/s | 13,040 µs | 789 flushes/s | 1,119 µs | 88.3 % of the time | 96.5 % of the time |
| c8-a2, its window | 27 s | 2,542 writes/s | 52.51 MiB/s | 17,497 µs | 734 flushes/s | 891 µs | 65.4 % of the time | 96.9 % of the time |
| c4s-a1, its window | 27 s | 5,160 writes/s | 79.78 MiB/s | 4,996 µs | 2,037 flushes/s | 321 µs | 65.3 % of the time | 88.8 % of the time |
| c4s-arm, its window | 27 s | 6,456 writes/s | 46.54 MiB/s | 1,139 µs | 2,709 flushes/s | 304 µs | 82.3 % of the time | 93.3 % of the time |
| c4s-a2, its window | 27 s | 3,382 writes/s | 56.38 MiB/s | 9,840 µs | 1,154 flushes/s | 576 µs | 66.5 % of the time | 92.6 % of the time |
| c4s-p, its window | 27 s | 1,881 writes/s | 39.28 MiB/s | 17,579 µs | 529 flushes/s | 1,548 µs | 81.9 % of the time | 95.8 % of the time |

## The device's state by the lone syncer, 6 s a line (probe.txt)

```
00:07:29 (KST) lone syncer: 52768 syncs in 6.0 s, 8.2 ms and over 156; device: 52798 flushes, 108 us a flush, 259 us a write
00:13:23 (KST) lone syncer: 13931 syncs in 6.0 s, 8.2 ms and over 284; device: 13976 flushes, 428 us a flush, 45407 us a write
00:14:47 (KST) lone syncer: 29198 syncs in 6.0 s, 8.2 ms and over 119; device: 29238 flushes, 199 us a flush, 6192 us a write
00:16:08 (KST) lone syncer: 80472 syncs in 6.0 s, 8.2 ms and over 0; device: 80500 flushes, 69 us a flush, 173 us a write
00:20:02 (KST) lone syncer: 34732 syncs in 6.0 s, 8.2 ms and over 241; device: 34813 flushes, 171 us a flush, 21167 us a write
00:24:37 (KST) lone syncer: 11206 syncs in 6.0 s, 8.2 ms and over 266; device: 11247 flushes, 539 us a flush, 65085 us a write
00:25:59 (KST) lone syncer: 62617 syncs in 6.0 s, 8.2 ms and over 61; device: 62648 flushes, 89 us a flush, 1882 us a write
00:29:59 (KST) lone syncer: 13036 syncs in 6.0 s, 8.2 ms and over 346; device: 13073 flushes, 455 us a flush, 75387 us a write
```

## progress

```
15:07:23 start (s1_run.sh, 1400s allowed)
15:07:29 probe before c1: 52768 syncs in 6 s
15:07:29 cell c1-a1
15:08:30 cell c1-a1 rc 0 60s 
15:08:30 cell c1-arm
15:09:23 cell c1-arm rc 0 53s 
15:09:23 cell c1-aw
15:10:21 cell c1-aw rc 0 58s 
15:10:21 cell c1-armw
15:11:16 cell c1-armw rc 0 55s 
15:11:16 cell c1-a2
15:12:15 cell c1-a2 rc 0 58s 
15:12:15 cell c1-p
15:13:12 cell c1-p rc 0 56s 
15:13:23 probe before c4: 13931 syncs in 6 s
15:14:47 probe before c4: 29198 syncs in 6 s
15:16:08 probe before c4: 80472 syncs in 6 s
15:16:08 cell c4-a1
15:17:02 cell c4-a1 rc 0 53s 
15:17:02 cell c4-arm
15:17:58 cell c4-arm rc 0 55s 
15:17:58 cell c4-p
15:18:52 cell c4-p rc 0 54s 
15:18:52 cell c4-a2
15:19:53 cell c4-a2 rc 0 60s 
15:20:02 probe before c8: 34732 syncs in 6 s
15:20:02 cell c8-a1
15:21:01 cell c8-a1 rc 0 59s 
15:21:01 cell c8-arm
15:22:04 cell c8-arm rc 0 63s 
15:22:04 cell c8-p
15:23:06 cell c8-p rc 0 62s 
15:23:06 cell c8-a2
15:24:26 cell c8-a2 rc 0 80s 
15:24:37 probe before c4s: 11206 syncs in 6 s
15:25:59 probe before c4s: 62617 syncs in 6 s
15:25:59 cell c4s-a1
15:26:56 cell c4s-a1 rc 0 56s 
15:26:56 cell c4s-arm
15:27:49 cell c4s-arm rc 0 53s 
15:27:49 cell c4s-a2
15:28:44 cell c4s-a2 rc 0 55s 
15:28:44 cell c4s-p
15:29:48 cell c4s-p rc 0 64s 
15:29:48 CUT group c4r (c4r-a1:A c4r-arm:arm c4r-a2:A c4r-p:p): 55s left
15:29:59 probe at the end: 13036 syncs in 6 s
15:29:59 done 1356s
```
