| cell | slow seconds | log writes in them | device reads in them | reads per log write | MiB read in them | a read, mean (device time, `/proc/diskstats`) | a log write, mean in them | other seconds: reads per log write |
|---|---|---|---|---|---|---|---|---|
| r1c4-b | 14 s | 38,237 | 35,530 | 0.93 | 139.2 MiB | 238 µs | 110.6 µs | 0.070 |
| r1c8-b | 6 s | 4,697 | 6,333 | 1.35 | 25.0 MiB | 639 µs | 354.2 µs | 0.007 |
| r2c4-b | 19 s | 22,899 | 29,797 | 1.30 | 116.4 MiB | 470 µs | 254.0 µs | 0.038 |
| r2c8-b | 5 s | 5,274 | 7,034 | 1.33 | 27.5 MiB | 582 µs | 481.0 µs | 0.010 |
