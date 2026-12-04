| second | r2c4-a1: log write, mean | tail, MiB in cache | tail taken | device reads | r2c4-b: log write, mean | tail, MiB in cache | tail taken | device reads | r2c4-w: log write, mean | tail, MiB in cache | tail taken | device reads |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0.8 µs | 64 MiB (segment 8) | no | 0 reads | 683.2 µs (slow) | 2 MiB (segment 8) | yes | 789 reads | 0.9 µs | 64 MiB (segment 8) | yes | 0 reads |
| 2 | 1.0 µs | 64 MiB (segment 8) | no | 39 reads | 398.0 µs (slow) | 13 MiB (segment 8) | yes | 1677 reads | 1.0 µs | 64 MiB (segment 8) | yes | 80 reads |
| 3 | 1.0 µs | 64 MiB (segment 8) | no | 25 reads | 277.4 µs (slow) | 24 MiB (segment 8) | yes | 1850 reads | 1.1 µs | 64 MiB (segment 8) | yes | 47 reads |
| 4 | no log write | 64 MiB (segment 8) | no | 0 reads | 120.2 µs (slow) | 35 MiB (segment 8) | yes | 2124 reads | 1.0 µs | 64 MiB (segment 8) | yes | 0 reads |
| 5 | 1.2 µs | 64 MiB (segment 8) | no | 0 reads | 271.2 µs (slow) | 49 MiB (segment 8) | yes | 2188 reads | 0.9 µs | 64 MiB (segment 9) | yes | 25 reads |
| 6 | 0.7 µs | 64 MiB (segment 8) | no | 0 reads | 262.1 µs (slow) | 64 MiB (segment 8) | yes | 1941 reads | 0.8 µs | 64 MiB (segment 9) | yes | 15 reads |
| 7 | 1.3 µs | 64 MiB (segment 9) | no | 0 reads | 242.6 µs (slow) | 12 MiB (segment 9) | yes | 2015 reads | 1.1 µs | 64 MiB (segment 9) | yes | 79 reads |
| 8 | 1.2 µs | 64 MiB (segment 9) | no | 54 reads | 190.7 µs (slow) | 24 MiB (segment 9) | yes | 1972 reads | 1.1 µs | 64 MiB (segment 9) | yes | 48 reads |
| 9 | 1.1 µs | 64 MiB (segment 9) | no | 35 reads | 289.0 µs (slow) | 34 MiB (segment 9) | yes | 1600 reads | 1.3 µs | 64 MiB (segment 10) | no | 0 reads |
| 10 | 1.1 µs | 64 MiB (segment 9) | no | 0 reads | 758.9 µs (slow) | 41 MiB (segment 9) | yes | 1019 reads | 1.4 µs | 64 MiB (segment 10) | no | 12 reads |
| 11 | 0.9 µs | 64 MiB (segment 9) | no | 0 reads | 654.4 µs (slow) | 47 MiB (segment 9) | yes | 1020 reads | 0.7 µs | 64 MiB (segment 10) | no | 7 reads |
| 12 | 1.1 µs | 64 MiB (segment 9) | no | 0 reads | 310.3 µs (slow) | 59 MiB (segment 9) | yes | 1491 reads | 1.0 µs | 64 MiB (segment 10) | no | 75 reads |
| 13 | 1.1 µs | 64 MiB (segment 10) | no | 0 reads | 331.4 µs (slow) | 6 MiB (segment 10) | yes | 2055 reads | 1.1 µs | 64 MiB (segment 10) | no | 46 reads |
| 14 | 1.2 µs | 64 MiB (segment 10) | no | 0 reads | 117.6 µs (slow) | 20 MiB (segment 10) | yes | 2163 reads | 0.7 µs | 64 MiB (segment 11) | yes | 0 reads |
| 15 | no log write | 64 MiB (segment 10) | no | 0 reads | 284.1 µs (slow) | 30 MiB (segment 10) | yes | 1166 reads | 1.1 µs | 64 MiB (segment 11) | yes | 0 reads |
| 16 | 1.2 µs | 64 MiB (segment 10) | no | 0 reads | 346.0 µs (slow) | 33 MiB (segment 10) | yes | 708 reads | 1.4 µs | 64 MiB (segment 12) | yes | 80 reads |
| 17 | 1.4 µs | 64 MiB (segment 11) | no | 0 reads | 408.5 µs (slow) | 44 MiB (segment 10) | yes | 1629 reads | 1.4 µs | 64 MiB (segment 12) | yes | 48 reads |
| 18 | 1.3 µs | 64 MiB (segment 11) | no | 0 reads | 291.2 µs (slow) | 58 MiB (segment 10) | yes | 1753 reads | 1.4 µs | 64 MiB (segment 13) | yes | 0 reads |
| 19 | 1.6 µs | 64 MiB (segment 11) | no | 39 reads | 27.0 µs (slow) | 64 MiB (segment 11) | no | 627 reads | 1.4 µs | 64 MiB (segment 13) | yes | 0 reads |
| 20 | 1.4 µs | 64 MiB (segment 12) | no | 26 reads | 0.8 µs | 64 MiB (segment 11) | no | 0 reads | 1.6 µs | 64 MiB (segment 13) | yes | 0 reads |
| 21 | 1.1 µs | 64 MiB (segment 12) | no | 0 reads | 0.9 µs | 64 MiB (segment 11) | no | 0 reads | 1.3 µs | 64 MiB (segment 14) | yes | 133 reads |
| 22 | 1.3 µs | 64 MiB (segment 12) | no | 0 reads | 1.1 µs | 64 MiB (segment 11) | no | 27 reads | 1.4 µs | 64 MiB (segment 14) | yes | 81 reads |
| 23 | 1.3 µs | 64 MiB (segment 12) | no | 0 reads | 0.6 µs | 64 MiB (segment 11) | no | 39 reads | 1.4 µs | 64 MiB (segment 14) | yes | 0 reads |
| 24 | 1.3 µs | 64 MiB (segment 13) | no | 0 reads | 1.1 µs | 64 MiB (segment 12) | no | 2 reads | 1.5 µs | 64 MiB (segment 15) | yes | 0 reads |
| 25 | 1.4 µs | 64 MiB (segment 13) | no | 73 reads | 0.8 µs | 64 MiB (segment 12) | no | 0 reads | 1.6 µs | 64 MiB (segment 15) | yes | 0 reads |
| 26 | 0.9 µs | 64 MiB (segment 13) | no | 48 reads | 0.8 µs | 64 MiB (segment 12) | no | 0 reads | 0.9 µs | 64 MiB (segment 15) | yes | 0 reads |
| 27 | 1.5 µs | 64 MiB (segment 14) | no | 0 reads | 1.3 µs | 64 MiB (segment 12) | no | 315 reads | 1.0 µs | 64 MiB (segment 16) | yes | 27 reads |
