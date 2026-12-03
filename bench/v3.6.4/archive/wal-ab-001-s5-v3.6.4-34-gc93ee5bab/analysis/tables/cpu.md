| cell | arm | server CPU an operation (harness, whole mix) | the group's A mean | excess over it | log writes (`flush_write`, window) | a log write, mean | thread CPU a commit (window, every thread) | excess thread CPU a commit over the group's A mean | wait-out a commit (window) | excess CPU per µs of wait-out |
|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 348 µs | 348 µs | -0 µs | 85,873 writes | 1.3 µs | 369 µs | +2 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r1c4-b | B | 559 µs | 348 µs | +212 µs | 66,260 writes | 64.4 µs | 652 µs | +285 µs | 285 µs | 1.00 µs/µs |
| r1c4-w | W | 350 µs | 348 µs | +2 µs | 80,756 writes | 1.3 µs | 371 µs | +3 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r1c4-a2 | A | 348 µs | 348 µs | +0 µs | 54,231 writes | 1.1 µs | 366 µs | -2 µs | 2 µs | wait-out under 10 µs a commit: no ratio |
| r1c8-a1 | A | 584 µs | 588 µs | -4 µs | 21,328 writes | 1.1 µs | 613 µs | -4 µs | 2 µs | wait-out under 10 µs a commit: no ratio |
| r1c8-b | B | 1,338 µs | 588 µs | +750 µs | 23,772 writes | 70.9 µs | 1,342 µs | +725 µs | 717 µs | 1.01 µs/µs |
| r1c8-w | W | 618 µs | 588 µs | +30 µs | 31,716 writes | 1.2 µs | 653 µs | +36 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r1c8-a2 | A | 592 µs | 588 µs | +4 µs | 23,125 writes | 1.1 µs | 620 µs | +4 µs | 2 µs | wait-out under 10 µs a commit: no ratio |
| r2c4-a1 | A | 353 µs | 354 µs | -1 µs | 43,114 writes | 1.3 µs | 374 µs | -1 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r2c4-w | W | 364 µs | 354 µs | +10 µs | 61,951 writes | 1.2 µs | 368 µs | -8 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r2c4-b | B | 1,276 µs | 354 µs | +922 µs | 33,000 writes | 176.5 µs | 1,353 µs | +977 µs | 989 µs | 0.99 µs/µs |
| r2c4-a2 | A | 355 µs | 354 µs | +1 µs | 42,694 writes | 1.2 µs | 377 µs | +1 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r2c8-a1 | A | 615 µs | 607 µs | +8 µs | 56,304 writes | 1.9 µs | 650 µs | +9 µs | 4 µs | wait-out under 10 µs a commit: no ratio |
| r2c8-w | W | 619 µs | 607 µs | +12 µs | 40,171 writes | 3.0 µs | 660 µs | +19 µs | 9 µs | wait-out under 10 µs a commit: no ratio |
| r2c8-b | B | 1,216 µs | 607 µs | +609 µs | 30,307 writes | 84.6 µs | 1,187 µs | +546 µs | 591 µs | 0.92 µs/µs |
| r2c8-a2 | A | 598 µs | 607 µs | -8 µs | 23,218 writes | 1.2 µs | 632 µs | -9 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
