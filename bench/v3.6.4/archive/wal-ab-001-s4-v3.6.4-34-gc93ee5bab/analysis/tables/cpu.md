| cell | server CPU an operation | the group's A mean | excess over it | flush wait-outs an operation | time in the wait-out an operation | time in one wait-out | excess thread CPU a µs of wait-out (the window, a commit) | log writes (`flush_write`), mean |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 211 µs | 210 µs | +1 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | 0.7 µs (64,707 writes) |
| c1-b | 211 µs | 210 µs | +1 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | 0.7 µs (64,091 writes) |
| c1-a2 | 209 µs | 210 µs | -1 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | 0.7 µs (64,259 writes) |
| c2-a1 | 265 µs | 262 µs | +2 µs | 0.06 times an operation | 0 µs | 6 µs | under 10 µs an operation, no ratio | 1.1 µs (77,675 writes) |
| c2-b | 285 µs | 262 µs | +23 µs | 0.12 times an operation | 26 µs | 214 µs | 0.90 µs a µs | 17.0 µs (87,024 writes) |
| c2-a2 | 260 µs | 262 µs | -2 µs | 0.07 times an operation | 1 µs | 11 µs | under 10 µs an operation, no ratio | 1.1 µs (74,641 writes) |
| c4-a1 | 340 µs | 350 µs | -10 µs | 0.29 times an operation | 2 µs | 7 µs | under 10 µs an operation, no ratio | 1.4 µs (94,264 writes) |
| c4-b | 610 µs | 350 µs | +260 µs | 1.07 times an operation | 299 µs | 281 µs | 0.97 µs a µs | 75.1 µs (66,431 writes) |
| c4-a2 | 359 µs | 350 µs | +10 µs | 0.33 times an operation | 19 µs | 56 µs | 0.49 µs a µs | 1.3 µs (72,936 writes) |
| c8-a1 | 589 µs | 581 µs | +8 µs | 1.08 times an operation | 1 µs | 1 µs | under 10 µs an operation, no ratio | 1.4 µs (51,631 writes) |
| c8-b | 1,868 µs | 581 µs | +1287 µs | 3.05 times an operation | 1,482 µs | 487 µs | 0.96 µs a µs | 140.8 µs (26,882 writes) |
| c8-a2 | 572 µs | 581 µs | -8 µs | 1.46 times an operation | 1 µs | 1 µs | under 10 µs an operation, no ratio | 1.2 µs (23,073 writes) |
| c4s-a | 370 µs | 370 µs | +0 µs | 0.46 times an operation | 1 µs | 2 µs | under 10 µs an operation, no ratio | 1.2 µs (51,055 writes) |
| c4s-b | 966 µs | 370 µs | +596 µs | 1.19 times an operation | 645 µs | 544 µs | 0.99 µs a µs | 97.7 µs (37,008 writes) |
| c4r-a | 371 µs | 371 µs | +0 µs | 0.00 times an operation | 0 µs | 23 µs | under 10 µs an operation, no ratio | not noted (`relaxed`) |
| c4r-b | 345 µs | 371 µs | -26 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | not noted (`relaxed`) |
