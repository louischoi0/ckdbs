| cell | arm | seconds in the window | seconds with a log write | **slow seconds (mean over 10 µs)** | window `flush_write` mean | mean in the slow seconds | mean in the other seconds | device reads a second, slow seconds | device reads a second, other seconds | MiB read a second, slow seconds | MiB read a second, other seconds |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 27 s | 27 s | **0 s** | 1.3 µs | - | 1.34 µs | - | 14 reads/s | - | 0.21 MiB/s |
| r1c4-b | B | 27 s | 27 s | **14 s** | 64.4 µs | 110.6 µs | 1.33 µs | 2,538 reads/s | 152 reads/s | 9.94 MiB/s | 0.71 MiB/s |
| r1c4-w | W | 27 s | 27 s | **0 s** | 1.3 µs | - | 1.32 µs | - | 46 reads/s | - | 16.90 MiB/s |
| r1c4-a2 | A | 27 s | 26 s | **0 s** | 1.1 µs | - | 1.15 µs | - | 9 reads/s | - | 0.14 MiB/s |
| r1c8-a1 | A | 27 s | 25 s | **0 s** | 1.1 µs | - | 1.11 µs | - | 11 reads/s | - | 0.12 MiB/s |
| r1c8-b | B | 27 s | 25 s | **6 s** | 70.9 µs | 354.2 µs | 1.12 µs | 1,056 reads/s | 7 reads/s | 4.17 MiB/s | 0.08 MiB/s |
| r1c8-w | W | 27 s | 26 s | **0 s** | 1.2 µs | - | 1.18 µs | - | 23 reads/s | - | 6.07 MiB/s |
| r1c8-a2 | A | 27 s | 25 s | **0 s** | 1.1 µs | - | 1.13 µs | - | 12 reads/s | - | 0.11 MiB/s |
| r2c4-a1 | A | 27 s | 25 s | **0 s** | 1.3 µs | - | 1.27 µs | - | 14 reads/s | - | 0.15 MiB/s |
| r2c4-w | W | 27 s | 27 s | **0 s** | 1.2 µs | - | 1.22 µs | - | 30 reads/s | - | 12.73 MiB/s |
| r2c4-b | B | 27 s | 27 s | **19 s** | 176.5 µs | 254.0 µs | 0.91 µs | 1,568 reads/s | 48 reads/s | 6.13 MiB/s | 0.22 MiB/s |
| r2c4-a2 | A | 27 s | 26 s | **0 s** | 1.2 µs | - | 1.23 µs | - | 7 reads/s | - | 0.10 MiB/s |
| r2c8-a1 | A | 27 s | 27 s | **1 s** | 1.9 µs | 11.3 µs | 1.34 µs | 0 reads/s | 12 reads/s | 0.00 MiB/s | 0.22 MiB/s |
| r2c8-w | W | 27 s | 27 s | **1 s** | 3.0 µs | 42.6 µs | 1.37 µs | 50 reads/s | 25 reads/s | 24.81 MiB/s | 6.57 MiB/s |
| r2c8-b | B | 27 s | 26 s | **5 s** | 84.6 µs | 481.0 µs | 1.09 µs | 1,407 reads/s | 12 reads/s | 5.49 MiB/s | 0.12 MiB/s |
| r2c8-a2 | A | 27 s | 26 s | **0 s** | 1.2 µs | - | 1.17 µs | - | 7 reads/s | - | 0.09 MiB/s |
