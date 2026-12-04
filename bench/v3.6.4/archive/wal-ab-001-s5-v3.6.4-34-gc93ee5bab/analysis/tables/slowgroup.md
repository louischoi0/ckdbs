| group | cores | B slow seconds | W slow seconds | W under a quarter of B's | B window `flush_write` mean | W window `flush_write` mean (under 10 µs) | A cells' slow seconds (first, last) |
|---|---|---|---|---|---|---|---|
| r1c4 | 4 cores | 14 s | 0 s | yes | 64.4 µs | 1.3 µs | 0 s, 0 s |
| r1c8 | 8 cores | 6 s | 0 s | yes | 70.9 µs | 1.2 µs | 0 s, 0 s |
| r2c4 | 4 cores | 19 s | 0 s | yes | 176.5 µs | 1.2 µs | 0 s, 0 s |
| r2c8 | 8 cores | 5 s | 1 s | yes | 84.6 µs | 3.0 µs | 1 s, 0 s |
