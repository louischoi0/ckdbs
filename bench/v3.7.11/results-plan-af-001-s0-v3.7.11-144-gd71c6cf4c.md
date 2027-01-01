# PLAN-AF-001-S0 - a search by distance as the query layer answers it, and the session beside it

**A search of 1,000 rows holds its core for 1.8 to 6.1 ms when its vectors are in memory and for 95 to 112 ms when they are not, and the p99 of a point read beside it is that long.** The native chain that exists already reaches
the same rows and computes a distance over each in a half to under a third of the time, 4 to 6 times faster at 10,000. **H3 is held**: reaching a vector costs 0.22 to 0.77 µs a row and its distance 0.03 to 0.09 in all cells but one.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-plan-af-001-the-nearest-rows-by-distance.md`, S0 |
| Engine | `wf-plan-af-001` at `d71c6cf4c` (`v3.7.11-144-gd71c6cf4c`), no engine change; release with frame pointers; `server-d71c6cf4c` `017b8b4b64015861...` |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe (`/dev/mapper/fedora-root`). CLA's proposal, adopted under auto gate (runner run 1798818293113), not the operator's. No timed cell writes |
| Host | the ukjin workstation; the server on CPU 0, `cores = 1`; the reader on CPU 8, the probe on CPU 10. No build or suite beside a cell; load average 1.46 to 3.97, the run's own |
| Window | 2027-01-02 00:58 to 01:16 (KST), under `mlock measure`, no wait for the lock |
| Driver | `tools/plan_af_001_s0.py`. After the run one thing was changed in it: the probe's samples were kept sorted, and are kept in time order now |
| Data | a btree of 200,000 rows, the vector out of its row, tenants of 100 to 100,000 rows scattered over the keys |
| Raw | `archive/plan-af-001-s0/`: `rule.md`, written before any timed run; `run1.json.gz`; `run1.txt` with every percentile, wait and profile |

`search` is §0's statement, the layer's. `dist` is the native chain over the same rows with one distance a row, **a forecast of the native form and not a reading of it**: it sorts nothing and lets no row out. `seen` is `dist` without
the distance, `filter` without the vector. Two timed rounds and one under ASH; a figure is the median of the two. Their throughputs, warm and alone, differ by under 2 % in `search`'s cells but one (11 %),
1 to 6 % in `dist`'s and `seen`'s, 6 to 14 % in `filter`'s. A `search` of 100,000 rows ran 2 to 4 times a round warm, and a cold cell of 10,000 or more 1 to 3 times but for `dist` at 100,000: a p50 there is one statement's time, the slower of two where two ran.

## One session, nobody beside it

Time a row, the statement's p50 over its rows:

| rows, warm | 384: `search` / `dist` | 768 | 1,536 |
|---|---|---|---|
| 100 | 2.21 / 1.06 µs | 2.90 / 1.26 µs | 4.05 / 1.59 µs |
| 1,000 | 1.82 / 0.89 µs | 2.63 / 1.06 µs | 6.05 / 1.71 µs |
| 10,000 | 3.05 / 0.76 µs | 4.22 / 0.87 µs | 6.80 / 1.10 µs |
| 100,000 | 3.23 / 0.53 µs | 4.22 / 0.60 µs | 8.19 / 0.79 µs |

| `search`, 768 | throughput | p0 / p25 / p50 / p95 / p99 | server CPU a row |
|---|---|---|---|
| 100 | 3,294 tps | 271 / 288 / 290 / 297 / 307 µs | 2.68 µs |
| 1,000 | 373 tps | 2,282 / 2,519 / 2,627 / 2,796 / 2,877 µs | 2.30 µs |
| 10,000 | 23.4 tps | 41.2 / 41.8 / 42.2 / 46.4 / 48.7 ms | 4.24 µs |
| 100,000 | 2.27 tps | 418 / 418 / 422 / 479 / 479 ms | 4.39 µs |

From 10,000 rows a large part of `search` is memory: `malloc`, `free` and the kernel's page faults lead its profile after the copy. **What it holds over the walk**, MiB:

| rows | 384 | 768 | 1,536 | `dist`, any |
|---|---|---|---|---|
| 1,000 | 6.7 MiB | 11.1 MiB | 19.7 MiB | 0.5 MiB |
| 10,000 | 62 MiB | 106 MiB | 194 MiB | 1.3 MiB |
| 100,000 | 620 MiB | 1,065 MiB | 1,938 MiB | 9.5 MiB |

For `search` that is 3.3 to 4.6 times the vectors themselves, where KG-558 reckoned one copy.

Off the device, a pool of 512 frames:

| rows, cold | 384: `search` / `dist` | 768 | 1,536 | reads a row |
|---|---|---|---|---|
| 100 | 10.6 / 10.5 ms | 11.4 / 11.2 ms | 9.7 / 9.6 ms | 2.05 to 2.21 |
| 1,000 | 104 / 104 ms | 112 / 109 ms | 95 / 89 ms | 1.99 to 2.26 |
| 10,000 | 580 / 570 ms | 1,020 / 991 ms | 1,026 / 854 ms | 1.61 to 2.74 |

**The two forms cost nearly the same cold**: `dist` is within 3 % of `search` at 384 and 768 dimensions, 6 % under it at 1,000 rows of 1,536 and 17 % at 10,000, two statements a round. 100,000 rows are the kernel's read-ahead over half the relation (1.9 to 15 µs a row) and no figure of a random read.

## H3, where a resident row's time goes

| µs a row | 1,000 rows: to the vector / the distance | 10,000 | 100,000 |
|---|---|---|---|
| 384 | 0.395 / 0.035 µs | 0.355 / 0.043 µs | 0.215 / 0.035 µs |
| 768 | 0.537 / 0.054 µs | 0.453 / 0.052 µs | 0.278 / 0.052 µs |
| 1,536 | 0.774 / 0.452 µs | 0.639 / 0.089 µs | 0.428 / 0.082 µs |

**Held, by both tests, at every N.** The 0.452 is not the kernel's: server CPU puts that cell at 0.18, and its `dist` read 1.54 µs a row with the probe beside it. It is not noise either, both rounds read it (0.44, 0.46), and its cause was not found. Of `dist`'s samples at 10,000 rows and 768 dimensions the kernel is 4.6 % with its call, the copies 24 %,
the descent to the row's leaf 16 %, the page header's check 11 %, the frame table 8 %. The row without its vector is 0.27 to 0.49 µs.

## The session beside it

p99 of a point read of a resident row, 200 a second, some 1,000 samples a cell; beside nobody it is 0.46 to 0.52 ms:

| rows | warm: `search` | warm: `dist` | cold: `search` | cold: `dist`, by round |
|---|---|---|---|---|
| 100 | 0.49 to 0.64 ms | 0.39 to 0.45 ms | 10 to 27 ms | 4.5 to 13.5 ms |
| 1,000 | 2.1, 2.5, 6.0 ms | 1.1, 1.3, 1.6 ms | 98 to 134 ms | 4.6 and 27.0, 7.2 and 27.3, 4.8 and 7.7 ms |
| 10,000 | 30, 43, 70 ms | 1.2, 1.3, 1.5 ms | 582 to 1,000 ms | 5.9 to 49 ms |
| 100,000 | 319, 417, 670 ms | 6.1 to 8.2 ms | 492 to 1,451 ms | 9.9 to 47 ms |

- **`search` holds its core from end to end**: from 1,000 rows the p99 beside it is the statement's length. At 100 warm rows it is not told from a read beside nobody.
- **`dist` already yields on its slice.** What stays is a statement shorter than a slice, one hold of its own length, and, by the source and not timed apart, the collection of its index entries, read whole before the first row: the p99 is 6 to 8 ms at 100,000 rows, 4.4 for `filter`, which has it too.
- **The cold `dist` cells above 8 ms are likely in part the probe's own queue**: with one answer a slice or two it falls behind 200 a second, and the two rounds of one cell read up to 6 times apart. The samples were kept sorted, so this run cannot show it. The lower round is then the nearer to one read's wait.
- `filter` at 768 dimensions, for H2: 0.65 ms at 1,000 rows, 1.14 at 10,000, 4.4 at 100,000.

## Waits (last run)

ASH at 10 Hz over each cell's 1 to 2.5 s (some 10 to 30 samples, so the shares are coarse, and 0 or 1 under `search`) and `sys.wait_stats`, which is exact. Warm: CPU 100 %. Cold, 1,000 rows, a statement:

| | 384 | 768 | 1,536 |
|---|---|---|---|
| `io.var_heap_read` | 990 in 90.0 ms, 91 µs each | 998 in 94.2 ms, 94 µs | 1,000 in 76.5 ms, 76 µs |
| `io.page_read` | 874 in 8.2 ms, 9 µs each | 873 in 9.0 ms, 10 µs | 875 in 7.5 ms, 9 µs |
| CPU | 6.0 ms | 6.6 ms | 9.8 ms |

ASH shows nothing of `search` cold: the sampler runs on the core the search holds.

## What it says of the engine

- **The vectors are read one after another and the leaves are not**, and that is 81 to 86 % of a cold search of 1,000 rows: a leaf asked for ahead costs 9 to 10 µs of wait, a value 76 to 94. H4's first half is read; its second, that asking ahead turns it into a park, is S4's.
- **Q4's gate is likely to open.** By `dist`, the lower round of each, a cold search of 1,000 rows sets a neighbour's p99 at 3.2 to 5.8 times its resident one; the gate asks for 2.
- **H2 may fail by its letter at 1,000 rows.** `dist` holds 1.9 times `filter`'s p99 there, both shorter than a slice; at 10,000 it is 1.15 times.
- The distance is not worth work before the fetch is: 2 to 9 % of `dist`'s samples. The copy out of the page is the largest single part of a resident row.

## What is not read

More than one core; a search with a join; a vector in its row, which TYPE-AC-001-S4 read at 100 and 1,000 rows; 64 to 256 dimensions; a real drive under a log, since nothing writes; cold figures as the drive's own, whose state was not gated.

**Budget**: the run 17.3 minutes, the smokes 3.7, the review's probes some 2, the build 0.7: about 24 of the stage's 25.
