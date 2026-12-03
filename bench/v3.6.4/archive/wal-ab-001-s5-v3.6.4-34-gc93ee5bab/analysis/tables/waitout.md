| cell | arm | cores | commits in the window | flush wait-outs (instance) | time in the wait-outs | a wait-out, mean | wait-out a commit | `commit.wal_flush` time (per-core rows summed) | **wait-out share of `commit.wal_flush`** | wait-out share of the reactors' wall time (cores x window) |
|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 4 cores | 101,902 commits | 34,120 wait-outs | 0.08 s | 2 µs | 1 µs | 557.0 s | **0.0 %** | 0.1 % |
| r1c4-b | B | 4 cores | 76,031 commits | 78,578 wait-outs | 21.70 s | 276 µs | 285 µs | 445.1 s | **4.9 %** | 20.1 % |
| r1c4-w | W | 4 cores | 97,698 commits | 37,425 wait-outs | 0.08 s | 2 µs | 1 µs | 592.3 s | **0.0 %** | 0.1 % |
| r1c4-a2 | A | 4 cores | 66,943 commits | 31,550 wait-outs | 0.15 s | 5 µs | 2 µs | 686.5 s | **0.0 %** | 0.1 % |
| r1c8-a1 | A | 8 cores | 32,241 commits | 57,644 wait-outs | 0.05 s | 1 µs | 2 µs | 787.7 s | **0.0 %** | 0.0 % |
| r1c8-b | B | 8 cores | 35,014 commits | 81,942 wait-outs | 25.12 s | 307 µs | 717 µs | 700.9 s | **3.6 %** | 11.6 % |
| r1c8-w | W | 8 cores | 47,016 commits | 72,939 wait-outs | 0.07 s | 1 µs | 1 µs | 737.6 s | **0.0 %** | 0.0 % |
| r1c8-a2 | A | 8 cores | 34,702 commits | 59,335 wait-outs | 0.05 s | 1 µs | 2 µs | 781.1 s | **0.0 %** | 0.0 % |
| r2c4-a1 | A | 4 cores | 52,953 commits | 24,858 wait-outs | 0.06 s | 2 µs | 1 µs | 719.7 s | **0.0 %** | 0.1 % |
| r2c4-w | W | 4 cores | 76,179 commits | 35,515 wait-outs | 0.07 s | 2 µs | 1 µs | 654.0 s | **0.0 %** | 0.1 % |
| r2c4-b | B | 4 cores | 39,414 commits | 77,069 wait-outs | 39.00 s | 506 µs | 989 µs | 436.9 s | **8.9 %** | 36.1 % |
| r2c4-a2 | A | 4 cores | 52,272 commits | 23,871 wait-outs | 0.05 s | 2 µs | 1 µs | 719.7 s | **0.0 %** | 0.0 % |
| r2c8-a1 | A | 8 cores | 79,256 commits | 98,044 wait-outs | 0.30 s | 3 µs | 4 µs | 636.5 s | **0.0 %** | 0.1 % |
| r2c8-w | W | 8 cores | 57,030 commits | 68,953 wait-outs | 0.51 s | 7 µs | 9 µs | 706.4 s | **0.1 %** | 0.2 % |
| r2c8-b | B | 8 cores | 45,087 commits | 107,049 wait-outs | 26.66 s | 249 µs | 591 µs | 673.4 s | **4.0 %** | 12.3 % |
| r2c8-a2 | A | 8 cores | 34,800 commits | 56,470 wait-outs | 0.04 s | 1 µs | 1 µs | 776.6 s | **0.0 %** | 0.0 % |
