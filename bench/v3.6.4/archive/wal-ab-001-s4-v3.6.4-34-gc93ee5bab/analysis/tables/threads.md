| cell | operations in the window (estimated: the mix's x window / mix) | reactors (the busiest `cores` threads), CPU in the window | reactors, an operation | `kds-wal-writer`, an operation | every other thread, an operation | sum of threads, an operation | harness's server CPU an operation |
|---|---|---|---|---|---|---|---|
| c1-a1 | 69,074 | 14.73 s over 1 threads | 213 µs | 1 µs | 2 µs | 216 µs | 211 µs |
| c1-b | 72,503 | 14.59 s over 1 threads | 201 µs | 1 µs | 2 µs | 204 µs | 211 µs |
| c1-a2 | 72,050 | 14.54 s over 1 threads | 202 µs | 1 µs | 2 µs | 204 µs | 209 µs |
| c2-a1 | 85,791 | 22.91 s over 2 threads | 267 µs | 3 µs | 2 µs | 271 µs | 265 µs |
| c2-b | 96,181 | 27.88 s over 2 threads | 290 µs | 3 µs | 1 µs | 294 µs | 285 µs |
| c2-a2 | 86,217 | 21.84 s over 2 threads | 253 µs | 2 µs | 2 µs | 257 µs | 260 µs |
| c4-a1 | 123,686 | 39.89 s over 4 threads | 323 µs | 4 µs | 2 µs | 328 µs | 340 µs |
| c4-b | 85,369 | 52.24 s over 4 threads | 612 µs | 4 µs | 2 µs | 618 µs | 610 µs |
| c4-a2 | 94,322 | 33.16 s over 4 threads | 352 µs | 4 µs | 2 µs | 357 µs | 359 µs |
| c8-a1 | 75,298 | 44.75 s over 8 threads | 594 µs | 4 µs | 2 µs | 601 µs | 589 µs |
| c8-b | 38,091 | 76.90 s over 8 threads | 2,019 µs | 3 µs | 3 µs | 2,025 µs | 1,868 µs |
| c8-a2 | 38,228 | 20.94 s over 8 threads | 548 µs | 3 µs | 3 µs | 554 µs | 572 µs |
| c4s-a | 52,230 | 20.23 s over 4 threads | 387 µs | 4 µs | 2 µs | 394 µs | 370 µs |
| c4s-b | 41,982 | 41.35 s over 4 threads | 985 µs | 4 µs | 2 µs | 991 µs | 966 µs |
| c4r-a | 137,745 | 50.80 s over 4 threads | 369 µs | 0 µs | 1 µs | 370 µs | 371 µs |
| c4r-b | 113,378 | 38.33 s over 4 threads | 338 µs | 0 µs | 1 µs | 339 µs | 345 µs |
