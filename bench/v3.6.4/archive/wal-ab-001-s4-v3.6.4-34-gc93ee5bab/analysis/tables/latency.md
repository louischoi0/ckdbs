| cell | arm | cores, durability | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | operations | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | A | 1, `group` | 2,558 tps | 0.46 ms | 6.59 ms | 7.66 ms | 21.63 ms | 48.85 ms | 1382.82 ms | 211 µs | 76,786 | 0 failed | 5 of 5 |
| c1-b | B | 1, `group` | 2,685 tps | 0.18 ms | 6.64 ms | 7.77 ms | 21.21 ms | 37.73 ms | 624.66 ms | 211 µs | 80,560 | 0 failed | 5 of 5 |
| c1-a2 | A | 1, `group` | 2,668 tps | 0.57 ms | 6.61 ms | 7.69 ms | 20.93 ms | 36.07 ms | 571.00 ms | 209 µs | 80,106 | 0 failed | 5 of 5 |
| c2-a1 | A | 2, `group` | 3,177 tps | 0.14 ms | 2.64 ms | 5.18 ms | 23.80 ms | 54.26 ms | 576.62 ms | 265 µs | 95,344 | 0 failed | 5 of 5 |
| c2-b | B | 2, `group` | 3,562 tps | 0.11 ms | 2.67 ms | 5.20 ms | 24.27 ms | 47.24 ms | 608.93 ms | 285 µs | 107,951 | 0 failed | 5 of 5 |
| c2-a2 | A | 2, `group` | 3,193 tps | 0.10 ms | 2.67 ms | 4.85 ms | 24.02 ms | 41.72 ms | 713.97 ms | 260 µs | 95,794 | 0 failed | 5 of 5 |
| c4-a1 | A | 4, `group` | 4,580 tps | 0.11 ms | 1.64 ms | 3.58 ms | 16.23 ms | 33.66 ms | 415.22 ms | 340 µs | 137,429 | 0 failed | 5 of 5 |
| c4-b | B | 4, `group` | 3,161 tps | 0.11 ms | 1.88 ms | 4.86 ms | 23.45 ms | 68.76 ms | 950.29 ms | 610 µs | 94,887 | 0 failed | 5 of 5 |
| c4-a2 | A | 4, `group` | 3,493 tps | 0.09 ms | 1.69 ms | 3.81 ms | 20.00 ms | 53.42 ms | 690.31 ms | 359 µs | 104,824 | 0 failed | 5 of 5 |
| c8-a1 | A | 8, `group` | 2,788 tps | 0.09 ms | 1.71 ms | 4.35 ms | 23.34 ms | 87.21 ms | 1366.44 ms | 589 µs | 83,820 | 0 failed | 5 of 5 |
| c8-b | B | 8, `group` | 1,411 tps | 0.09 ms | 7.49 ms | 12.34 ms | 60.52 ms | 175.20 ms | 1447.78 ms | 1,868 µs | 42,344 | 0 failed | 5 of 5 |
| c8-a2 | A | 8, `group` | 1,416 tps | 0.10 ms | 3.61 ms | 14.46 ms | 46.97 ms | 169.34 ms | 1733.26 ms | 572 µs | 42,492 | 0 failed | 5 of 5 |
| c4s-a | A | 4, `strict` | 1,934 tps | 0.08 ms | 2.60 ms | 7.16 ms | 32.69 ms | 143.57 ms | 2053.96 ms | 370 µs | 60,451 | 0 failed | 5 of 5 |
| c4s-b | B | 4, `strict` | 1,555 tps | 0.08 ms | 3.93 ms | 15.17 ms | 47.06 ms | 220.75 ms | 1218.16 ms | 966 µs | 46,659 | 0 failed | 5 of 5 |
| c4r-a | A | 4, `relaxed` | 5,079 tps | 0.08 ms | 1.11 ms | 2.56 ms | 9.04 ms | 13.79 ms | 2342.44 ms | 371 µs | 155,806 | 0 failed | 5 of 5 |
| c4r-b | B | 4, `relaxed` | 4,159 tps | 0.08 ms | 1.15 ms | 2.74 ms | 8.58 ms | 13.26 ms | 2150.50 ms | 345 µs | 131,013 | 0 failed | 5 of 5 |
