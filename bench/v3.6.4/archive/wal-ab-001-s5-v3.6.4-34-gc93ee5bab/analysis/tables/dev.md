| cell | arm | device writes | bytes the device wrote | a device write, mean | cache flushes | a cache flush, mean | the device flushing | the device with I/O in flight | device reads (side reader, same window) | bytes the device read | a device read, mean |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 4,898 writes/s | 87.2 MiB/s | 8,019 µs | 1,747 flushes/s | 372 µs | 65.0 % of the time | 90.6 % of the time | 14 reads/s | 0.2 MiB/s | 830 µs |
| r1c4-b | B | 4,197 writes/s | 55.2 MiB/s | 6,203 µs | 1,539 flushes/s | 494 µs | 76.1 % of the time | 93.7 % of the time | 1,442 reads/s | 5.7 MiB/s | 241 µs |
| r1c4-w | W | 4,292 writes/s | 61.7 MiB/s | 7,425 µs | 1,487 flushes/s | 513 µs | 76.3 % of the time | 91.3 % of the time | 45 reads/s | 16.1 MiB/s | 726 µs |
| r1c4-a2 | A | 2,684 writes/s | 59.3 MiB/s | 15,120 µs | 784 flushes/s | 807 µs | 63.2 % of the time | 95.1 % of the time | 10 reads/s | 0.2 MiB/s | 1,588 µs |
| r1c8-a1 | A | 1,421 writes/s | 37.8 MiB/s | 47,936 µs | 223 flushes/s | 2,980 µs | 66.5 % of the time | 98.6 % of the time | 11 reads/s | 0.1 MiB/s | 1,089 µs |
| r1c8-b | B | 1,638 writes/s | 36.3 MiB/s | 38,017 µs | 300 flushes/s | 2,358 µs | 70.8 % of the time | 98.4 % of the time | 226 reads/s | 0.9 MiB/s | 673 µs |
| r1c8-w | W | 1,953 writes/s | 39.9 MiB/s | 28,142 µs | 471 flushes/s | 1,513 µs | 71.3 % of the time | 97.8 % of the time | 21 reads/s | 5.1 MiB/s | 1,442 µs |
| r1c8-a2 | A | 1,482 writes/s | 37.6 MiB/s | 48,621 µs | 256 flushes/s | 2,605 µs | 66.8 % of the time | 98.4 % of the time | 11 reads/s | 0.1 MiB/s | 1,649 µs |
| r2c4-a1 | A | 2,396 writes/s | 49.9 MiB/s | 23,084 µs | 658 flushes/s | 970 µs | 63.8 % of the time | 95.8 % of the time | 13 reads/s | 0.1 MiB/s | 2,020 µs |
| r2c4-w | W | 2,958 writes/s | 46.9 MiB/s | 12,705 µs | 914 flushes/s | 846 µs | 77.3 % of the time | 94.1 % of the time | 30 reads/s | 13.2 MiB/s | 1,280 µs |
| r2c4-b | B | 2,008 writes/s | 31.6 MiB/s | 16,915 µs | 547 flushes/s | 1,502 µs | 82.1 % of the time | 98.1 % of the time | 1,144 reads/s | 4.5 MiB/s | 467 µs |
| r2c4-a2 | A | 2,230 writes/s | 47.4 MiB/s | 22,891 µs | 659 flushes/s | 980 µs | 64.6 % of the time | 95.7 % of the time | 7 reads/s | 0.1 MiB/s | 4,080 µs |
| r2c8-a1 | A | 3,495 writes/s | 70.0 MiB/s | 11,825 µs | 1,113 flushes/s | 631 µs | 70.2 % of the time | 95.6 % of the time | 12 reads/s | 0.2 MiB/s | 1,804 µs |
| r2c8-w | W | 2,572 writes/s | 48.9 MiB/s | 15,474 µs | 735 flushes/s | 998 µs | 73.4 % of the time | 96.6 % of the time | 27 reads/s | 7.5 MiB/s | 1,826 µs |
| r2c8-b | B | 1,796 writes/s | 40.6 MiB/s | 27,826 µs | 388 flushes/s | 1,932 µs | 75.0 % of the time | 98.2 % of the time | 243 reads/s | 1.0 MiB/s | 614 µs |
| r2c8-a2 | A | 1,479 writes/s | 37.7 MiB/s | 37,666 µs | 294 flushes/s | 2,106 µs | 62.0 % of the time | 98.3 % of the time | 6 reads/s | 0.1 MiB/s | 1,946 µs |
