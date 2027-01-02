# TYPE-AC-001-S4 - a vector in its row against the same vector in the var-heap, by dimension

**No dimension tested holds Q10's bar, 64 included, so a declaration that names no place keeps its vector out of the row.** An `UPDATE` of another column
loses 7 % in the row at 64 dimensions, 15 % at 128, 24 % at 256, warm; cold it loses more at every dimension, though that cell is too noisy to price it. **What the
default gives up is the search**: in the row, the 10 nearest of 100 scattered rows are answered 1.13 times as fast warm and 5.8 to 7.5 times as fast cold. H3 is refuted at 128.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-type-ac-001-a-vector-column.md`, S4 |
| Engine | `wf-type-ac-001` at `211d3401d` (`v3.7.11-136-g211d3401d`) **with S4's engine change uncommitted**: an `UPDATE` reads no vector its SET list does not. `server-s4` `d142cb5c55be7435...`. The commit that adds this file differs from it in the place a bare declaration takes, which no cell leaves unsaid |
| `before` | `211d3401d`'s own binary, `server-before` `0c299f506182fdf3...` |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe (`/dev/mapper/fedora-root`). CLA's proposal, adopted under auto gate (runner run 1798811016021), not the operator's |
| Host | the ukjin workstation; the server on CPU 0, `cores = 1`, 16 Python sessions on CPUs 8 to 23. No build or suite beside a cell; load average before a cell 2.22 to 4.44, the run's own |
| Window | 2027-01-01 23:07 to 23:22 (KST), and `before` 23:27 to 23:28, under `mlock measure`, no wait for the lock |
| Driver | `tools/type_ac_001_s4.py`, release build |
| Data | 200,000 rows a btree: id, tenant (indexed, 2,000 of them scattered over the keys), an int64, a char(64), and the vector |
| Raw | `archive/type-ac-001-s4/`: `rule.md`, written before any timed run; `run1.json.gz`, `run1.txt` with every percentile; `before.*` |

**The bar** (Q10 (a)): in-row throughput over out-of-row, a pair a round, two timed rounds, 0.90 or more in all four gate cells.

## The gate

Throughput in the row / out of it, and the ratio's two pairs:

| dimensions | `get` warm | `other` warm | `get` cold | `other` cold | |
|---|---|---|---|---|---|
| 64 | 201,030 / 206,519 tps, 0.972 and 0.975 | 151,172 / 162,904 tps, 0.927 and 0.928 | 75,584 / 77,472 tps, 0.967 and 0.984 | 4,771 / 6,585 tps, **0.658 and 0.873** | fails, on one cell |
| 128 | 195,973 / 207,019 tps, 0.946 and 0.947 | 138,516 / 163,340 tps, **0.847 and 0.849** | 73,570 / 77,863 tps, 0.925 and 0.965 | 6,567 / 7,964 tps, **0.679 and 1.037** | fails |
| 256 | 192,500 / 208,236 tps, 0.923 and 0.926 | 123,385 / 161,971 tps, **0.760 and 0.764** | 75,024 / 77,166 tps, 0.972 twice | 4,681 / 6,650 tps, **0.627 and 0.790** | fails |
| 384 | 189,413 / 208,177 tps, 0.909 and 0.910 | 95,903 / 162,801 tps, **0.507 and 0.671** | 73,470 / 76,060 tps, 0.960 and 0.972 | 4,757 / 6,648 tps, **0.708 and 0.723** | fails |

`get` is a keyed read of every column but the vector, `other` an `UPDATE` of the int64 by key.

- **64 fails on `other` cold alone, and that cell resolves no 10 %.** Its out-of-row side is one workload at every dimension and read 4,092 to 9,450 tps over twelve loads. In the row was the slower in 11
  of 12 pairs, all three at 64, and the cause is in the log: 6,499 B an operation against 1,034, a page's first image holding vectors that do not pack. So the direction is read and its size is not.
  The rule written beforehand runs a cell again where its pairs stand on both sides of 0.90 or its median is within 0.02 of it. Neither is so at 64, and it was not run again.
- **Nothing under 64 was tested**, so a smaller boundary that holds is neither shown nor excluded.
- A cold gate cell is read only where each operation reads the device: 0.96 to 1.25 reads an operation in every one.

| µs, p0 / p25 / p50 / p95 / p99 / p99.9 | in the row | out of it |
|---|---|---|
| `get` warm, 64 | 13 / 60 / 61 / 127 / 131 / 174 | 14 / 59 / 60 / 123 / 126 / 178 |
| `other` warm, 64 | 18 / 96 / 97 / 111 / 126 / 1,578 | 18 / 91 / 92 / 96 / 102 / 330 |
| `other` warm, 128 | 18 / 102 / 104 / 121 / 162 / 2,130 | 17 / 91 / 92 / 96 / 101 / 383 |
| `other` warm, 384 | 48 / 119 / 125 / 175 / 268 / 2,197 | 18 / 91 / 92 / 97 / 102 / 378 |
| `get` cold, 64 | 67 / 180 / 199 / 287 / 364 / 520 | 14 / 178 / 198 / 289 / 369 / 560 |

Server CPU an operation, no bar, `other` warm: 5.49, 6.09, 6.96 and 8.14 µs in the row by dimension, 4.98 to 5.04 out of it. Log an operation: 554, 894, 1,583 and 2,354 B against 225 to 228.

## What is not in the gate

In-row throughput over out-of-row, the median of two pairs:

| | 64 | 128 | 256 | 384 |
|---|---|---|---|---|
| the 10 nearest of a tenant's 100 rows, warm | 1.134 | 1.133 | 1.133 | 1.120 |
| the same, cold | **5.8** (537 / 92 tps) | **7.5** (702 / 93 tps) | **7.1** (641 / 91 tps) | **6.9** (624 / 91 tps) |
| the 10 nearest of 1,000 rows in key order, warm | 1.061 | 1.084 | 1.033 | 1.030 |
| a keyed read of every column, warm | 1.038 | 1.028 | 1.024 | 1.018 |
| an `UPDATE` of the vector, warm | 1.064 | 1.035 | 1.064 | 1.058 |
| `get` with a pool of 4,096 frames (`tight`) | **0.480** | **0.422** | **0.384** | **0.367** |

- **`tight` is the largest loss the row has.** The 200,000 rows are 3,175 leaves with the vector out of the row at any dimension, and 9,524 to 50,000 with it in. A pool that holds the
  first and not the second reads the device for 0.59 to 0.93 of its keyed reads, against 0.01. Its size was chosen to show that, so it is the worst case and not a typical one.

## What S4 changed in the engine, and what that did

The smoke run read one `io.var_heap_read` an operation in an `UPDATE` that names no vector. An index, a Cabin or an assertion had the row decoded whole, the vector with it, where none of the
three can read one. Out of the row at 128 dimensions, one timed round: **155,369 tps before, 163,340 after, +5.1 %**, p99 107 µs to 101. In the row, 141,037 and 138,516.
**It decides the verdict at 128 warm**: before it the ratio there read 0.908, which would have held.

## Waits

ASH at 10 Hz in the last round, share of samples, and `sys.wait_stats` an operation:

| cell, 64 dimensions | in the row | out of it |
|---|---|---|
| `get` warm | CPU 100 % | CPU 100 % |
| `other` warm | commit flush 52 %, CPU 48 %; flush 28 µs, run queue 33 µs | 52 %, 48 %; 26 µs, 31 µs |
| `get` cold | page read 83 %, CPU 17 %; read 166 µs | 95 %, 5 %; 165 µs |
| `other` cold | CPU 53 %, commit flush 47 %; flush 690 µs, run queue 693 µs, read 165 µs | 50 %, 50 %; 567 µs, 662 µs, 143 µs |
| search cold | run queue 12.8 ms, page read 1.4 ms | run queue 77.4 ms, **var-heap read 9.5 ms**, page read 1.0 ms |

## What it says of the engine

- **The cold search's factor is mostly a missing read-ahead, not the place.** Its rows' leaves are asked of the kernel ahead (`read_ahead_pages`) and some 100 of them cost 1.0 to 1.4 ms of wait. The same
  rows' values in the var-heap are read one after another, some 95 µs each, on the reactor. Asking for them ahead is open to PLAN-AF-001, and would move this figure. Read from the waits, not tried.
- **What the row costs is the log and the pool**: an `UPDATE` of eight bytes logs the vector in its before-image, and a page's image carries them all.
- Fetching a value from a var-heap page in memory costs a search 12 % and a keyed read 2 to 4 %.

## What is not read

- A device under the log. The row logs 2.5 to 10 times as much an `other`, so a real one would more likely widen the gap than close it: an estimate, not a reading.
- More than one core; dimensions under 64 and over 384; `range` and the vector's own `UPDATE` cold.
- Page images at the default cadence: the 10 s interval makes them 1.5 times as dense, against the row.
- Two timed rounds a cell, `before` one.

**Budget**: the run held the lock 15 minutes, `before` one and the smokes two; builds 10, and the suite. **Over the stage's 25.**
