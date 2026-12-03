| group | A1, the two spans a commit | A2 | interval | B | B against the interval |
|---|---|---|---|---|---|
| c1 (1 cores, `group`) | 8,981 µs | 8,979 µs | 8,979 to 8,981 µs | 8,862 µs | below |
| c2 (2 cores, `group`) | 6,004 µs | 6,350 µs | 6,004 to 6,350 µs | 4,061 µs | below |
| c4 (4 cores, `group`) | 4,582 µs | 6,848 µs | 4,582 to 6,848 µs | 5,433 µs | inside |
| c8 (8 cores, `group`) | 9,105 µs | 22,295 µs | 9,105 to 22,295 µs | 15,608 µs | inside |
| c4s (4 cores, `strict`) | 7,899 µs | no A2 | none | 7,966 µs | not readable (+0.9 % against the one A) |
