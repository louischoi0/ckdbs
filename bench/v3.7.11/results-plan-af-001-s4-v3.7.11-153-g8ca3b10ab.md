# PLAN-AF-001-S4 - a cold search that sets its rows aside, and the session beside it

**The stage stands by its rule.** A search of 1,000 rows off the device takes 23.0, 28.1 and 51.1 ms at 384, 768 and 1,536 dimensions, a point read beside it, where it took 107.8, 112.8 and 115.3, and that read's p99 is 1.56, 1.87 and 2.59 ms where it was
4.94, 4.92 and 4.85. Both hold in both rounds at all three. A resident search's p50 moves by -0.5 to +1.2 %. **A cold `filter` is unchanged and is now the worst neighbour of 1,000 rows** (4.7 to 8.3 ms), and beside a cold search of 10,000 rows the p99 still reads 1.5 to 5.3 ms.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-plan-af-001-the-nearest-rows-by-distance.md`, S4 |
| Engine | on `wf-plan-af-001`: **A** `50d9630ab` (`v3.7.11-150-g50d9630ab`, `54fe09f159512d30...`), S3's binary; **B** `8ca3b10ab` (`v3.7.11-153-g8ca3b10ab`, `c0a84225e570fc05...`); both release with frame pointers, interleaved |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe (`/dev/mapper/fedora-root`). S0's, CLA's proposal, adopted under auto gate, not the operator's. No timed cell writes |
| Host | the ukjin workstation; the server on CPU 0, `cores = 1`; the reader on CPU 8, the probe on CPU 10. No build or suite beside a cell |
| Window | 2027-01-02 03:36 to 03:45 (KST), under `mlock measure`, no wait for the lock |
| Driver | `tools/plan_af_001_s4.py`, S3's cells over the volumes S0's run loaded |
| Raw | `archive/plan-af-001-s4/`: `rule.md`, written before the timed run; `run1.json.gz`; `run1.txt` with every percentile and wait |

Two timed rounds and one under ASH; a figure is the median of the two. The probe is S3's, some 50 point reads a second; its p99 is over both rounds' samples together, so about the sixth largest of 600 beside a `search` of 1,000 rows, and the fourth or fifth of 300 to 420 elsewhere. `B32` is B with `read_ahead_pages = 32`; the default is 16.

## 1,000 rows off the device

A point read beside it:

| | 384, A | 384, B | 768, A | 768, B | 1,536, A | 1,536, B |
|---|---|---|---|---|---|---|
| search, tps | 4.65 | **21.64** | 4.43 | **17.74** | 4.33 | **9.81** |
| p0 | 100.2 ms | 21.1 | 106.6 | 25.7 | 110.8 | 46.5 |
| p25 | 106.9 | 22.5 | 111.3 | 27.4 | 113.7 | 49.9 |
| p50 | 107.8 | **23.0** | 112.8 | **28.1** | 115.3 | **51.1** |
| p95 | 110.3 | 24.3 | 116.0 | 30.0 | 119.0 | 53.6 |
| p99 | 112.5 | **25.0** | 117.4 | **30.5** | 123.1 | **54.3** |
| the point read's p50 | 1.15 ms | 0.35 | 2.28 | 0.29 | 0.91 | 0.29 |
| its p95 | 4.43 | 0.85 | 4.56 | 0.87 | 4.42 | 0.95 |
| its p99 | 4.94 | **1.56** | 4.92 | **1.87** | 4.85 | **2.59** |
| its p99 by round | 5.25, 4.72 | 1.56, 1.41 | 4.80, 4.92 | 1.51, 1.87 | 4.99, 4.75 | 2.35, 2.59 |
| server CPU a row | 14.6 µs | 9.0 | 15.1 | 9.6 | 15.7 | 11.9 |

A's cells of 1,000 rows hold 53 to 57 statements over the two rounds and B's 118 to 261, so a p99 of A's is its slowest. Alone the search goes from 103.4, 110.4 and 112.6 ms to 23.2, 27.8 and 49.7, 4.5, 3.9 and 2.3 times the throughput.

Other sizes, p50 with nobody beside it, and the point read's p95 and p99 beside 10,000:

| | 384, A | 384, B | 768, A | 768, B | 1,536, A | 1,536, B |
|---|---|---|---|---|---|---|
| 100 rows | 10.4 ms | 2.68 | 11.2 | 2.99 | 11.4 | 3.71 |
| 10,000 rows | 563 ms | 154 | 982 | 220 | 1,047 | 253 |
| beside 10,000: p95 | 7.35 ms | 0.83 | 6.09 | 1.00 | 5.41 | 0.84 |
| p99 | 10.3 ms | 4.93 | 7.74 | 5.30 | 6.80 | 1.54 |
| p99 by round | 10.6, 10.3 | 1.44, 5.22 | 7.74, 8.03 | 7.04, 5.30 | 6.80, 6.23 | 4.43, 1.39 |

**Beside 10,000 rows two to seven reads in some 310 still wait 4 to 9 ms**, and the p99 stands among them, so it moves between rounds. What makes them wait was not looked for.

## The other neighbours, cold, 1,000 rows

| | 384, A | 384, B | 768, A | 768, B | 1,536, A | 1,536, B |
|---|---|---|---|---|---|---|
| `filter`, p50 | 8.71 ms | 8.73 | 11.7 | 11.7 | 38.2 | 38.2 |
| the point read's p99 | 7.86 ms | 8.05 | 8.94 | 8.30 | 4.48 | 4.70 |
| `range`, p50 | 1.53 ms | 1.38 | 2.61 | 2.35 | 4.24 | 3.92 |
| the point read's p99 | 1.77 ms | 1.14 | 2.33 | 1.62 | 2.80 | 1.94 |

`filter` reads no vector and nothing here reaches it. `range`, whose vectors are neighbours on disk, gains 8 to 10 %.

## Resident, 768 dimensions

p50, by round:

| rows | `search`, A | `search`, B | `filter`, A | `filter`, B | `dist`, A | `dist`, B |
|---|---|---|---|---|---|---|
| 100 | 198, 199 µs | 199, 199 | 59.1, 59.1 | 59.5, 59.7 | 126, 124 | 125, 125 |
| 1,000 | 1,130, 1,136 µs | 1,148, 1,147 | 448, 446 | 450, 450 | 1,056, 1,037 | 1,040, 1,040 |
| 10,000 | 8.85, 8.87 ms | 8.81, 8.82 | 3.44, 3.38 | 3.42, 3.38 | 8.68, 8.42 | 8.47, 8.47 |

All nine within the rule's 2 % or A's own spread. The largest is `search` at 1,000 rows, +1.2 %, outside A's spread in both rounds, and its p99 there was 1,459 µs in one round against A's 1,202 and 1,227 in the other. `filter` and `dist` read no slower, H5's check on this stage; the milestone's A/B is S5's.

## Waits (last run)

1,000 rows cold, a statement alone (`sys.wait_stats`):

| | 384, A | 384, B | 768, A | 768, B | 1,536, A | 1,536, B |
|---|---|---|---|---|---|---|
| `io.var_heap_read` | 89.9 ms | 12.8 | 95.1 | 16.5 | 96.7 | 25.3 |
| `io.page_read` | 7.8 ms | 3.8 | 9.5 | 4.4 | 11.1 | 17.1 |
| CPU | 5.0 ms | 6.4 | 5.3 | 6.5 | 5.6 | 6.9 |
| `sched.run_queue`, times | 47 | 2 | 50 | 2 | 51 | 2 |
| ASH, `io.var_heap_read` | 0 of 15 | 14 of 15 | 0 of 15 | 15 of 15 | 0 of 16 | 15 of 15 |

Beside a point read ASH reads B parked in 29 of 32 samples, 29 of 35 and 30 of 34, and A on the CPU in all.

**H4's second half is held, and not by the rule's own figure alone.** The rule takes the core's time as the statement's less ASH's share of the park, which gives 0 to 6 ms against 91 to 97 of A's vector reads. That figure is too low: **the sampler runs between two polls** `[source-read]` (`include/kds/sched/ash_sampler.hpp`), so a sample that falls due while
a statement holds the core is taken after it has parked. Read from `sys.wait_stats`, B's CPU and its heap pages, which it still reads on the core, are 10.2, 10.9 and 24.0 ms alone and 10.9, 12.1 and 25.7 beside: under half as well. What that leaves out is a vector read where the walk stands after four parks; how many there were is not counted.

## The width

At 768 dimensions and 1,000 rows B32's search is 23.5 ms against 28.1 and its neighbour's p99 2.47 against 1.87 (3.11 and 2.27 by round against 1.51 and 1.87). It lowers one and raises the other, so by the rule nothing is put to the operator and 16 stays.

## What it says of the engine

- **The vectors' reads were the wait, and most of them are now made together and off the core**: `io.var_heap_read` falls 71 to 79 ms a statement, and CPU rises 1.2 to 1.4.
- **A search at 1,536 dimensions gains half of what the others do**: its vectors wait twice as long as at 384 and its heap pages cost more than in A (17.1 ms against 11.1), where at 384 and 768 they cost less. Why was not looked for.
- **What is left of a cold search is the heap's own pages and CPU**, 39 to 48 % of it, and a cold `filter` is nothing else. Recommendation: read why a `filter` of 1,000 rows, which waits 7 to 11 µs a page at 384 and 768, keeps a neighbour 8 ms. Basis: it is the worst neighbour left, and older than this order. Trade-off: it is a walk's
  reads and not a distance's, so an order of its own.

## What is not read

More than one core; a join, which sets no row aside; a vector in its row; 100,000 cold rows; two cold searches at once, which share the disk queue; `read_ahead_pages = 0` but in the smoke; the drive's state, not gated.

**Budget**: the run 8.3 minutes, the smoke about 3. With the suite (9.9), the simulation (2) and the builds the stage is **past its 25 minutes**.
