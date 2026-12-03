| cell | seconds in the window | seconds with a log write averaging over 10 µs | commits a second, those seconds | commits a second, the other seconds | a log write, mean, those seconds | a log write, mean, the other seconds | server threads' CPU a second (every thread; `an7.py`), those seconds | server threads' CPU a second, the other seconds |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 27 s | 0 s | - | 2,609 commits/s | - | 0.74 µs | - | 0.55 CPU-s/s |
| c1-b | 27 s | 0 s | - | 2,582 commits/s | - | 0.72 µs | - | 0.55 CPU-s/s |
| c1-a2 | 27 s | 0 s | - | 2,592 commits/s | - | 0.69 µs | - | 0.55 CPU-s/s |
| c2-a1 | 27 s | 0 s | - | 3,173 commits/s | - | 1.11 µs | - | 0.86 CPU-s/s |
| c2-b | 27 s | 8 s | 3,332 commits/s | 3,685 commits/s | 58.0 µs | 1.12 µs | 1.19 CPU-s/s | 0.99 CPU-s/s |
| c2-a2 | 27 s | 0 s | - | 3,091 commits/s | - | 1.08 µs | - | 0.82 CPU-s/s |
| c4-a1 | 27 s | 0 s | - | 4,146 commits/s | - | 1.36 µs | - | 1.50 CPU-s/s |
| c4-b | 27 s | 16 s | 3,106 commits/s | 2,333 commits/s | 109.9 µs | 1.25 µs | 2.70 CPU-s/s | 0.86 CPU-s/s |
| c4-a2 | 27 s | 0 s | - | 3,262 commits/s | - | 1.28 µs | - | 1.25 CPU-s/s |
| c8-a1 | 27 s | 0 s | - | 2,666 commits/s | - | 1.39 µs | - | 1.68 CPU-s/s |
| c8-b | 27 s | 14 s | 1,341 commits/s | 1,425 commits/s | 253.3 µs | 1.07 µs | 4.71 CPU-s/s | 0.86 CPU-s/s |
| c8-a2 | 27 s | 0 s | - | 1,454 commits/s | - | 1.18 µs | - | 0.87 CPU-s/s |
| c4s-a | 27 s | 0 s | - | 1,892 commits/s | - | 1.20 µs | - | 0.76 CPU-s/s |
| c4s-b | 27 s | 14 s | 1,092 commits/s | 1,672 commits/s | 234.8 µs | 1.21 µs | 2.35 CPU-s/s | 0.67 CPU-s/s |
