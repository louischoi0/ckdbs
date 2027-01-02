# TYPE-AC-001-S5 - the close: what a vector type costs a statement that names none

**Nothing read.** On C01, C02 and C04, and at one core where CPU binds, no throughput, p50 or p99 of the closing build lies outside the opening build's spread on the
losing side (R9, H6). **C03 settles nothing**: one binary's loads span 2,598 to 6,671 tps there.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-type-ac-001-a-vector-column.md`, S5 |
| `A`, and `A2` the same file | `5f951b832` (`v3.7.11-132-g5f951b832`), the commit the milestone was cut from; `server-A` `6cd385b746d47159...` |
| `B` | `wf-type-ac-001` at `f86db4fd8` (`v3.7.11-137-gf86db4fd8`) **with S5's one engine change uncommitted**, `VectorPagesRead` inline; `server-B` `ae72589feee4de9a...`. The commit that adds this file holds its sources |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe. CLA's proposal, adopted under auto gate (runner run 1798814372868), not the operator's. No sync cost is read |
| Host | the ukjin workstation; the server on CPUs 0-3 (`oltpc`) or 0 (`keys`), the clients elsewhere. No build or suite beside a cell; load average before a load 1.29 to 3.76, the run's own |
| Window | 2027-01-02 00:01 to 00:42 (KST), under `mlock measure`, no wait for the lock |
| Driver | `tools/vheap_aa_001_close.py` and `tools/key_ab_001_close.py`, unchanged; the archive's `oltpc`, templates `mixed` |
| Raw | `archive/type-ac-001-s5/`: `rule.md`, written before any timed run; `run.sh`; each run's JSON (gzip) and report |

**The bar**: red where `B`'s median lies outside the spread of all ten `A` and `A2` loads, on the losing side, in throughput or a type's p50 or p99. Five rounds; the sampled one is in no median. Nothing was red, so nothing was run twice.

## C01 to C04

| cell | tps `A`, `A2` | tps `B` | `A`'s spread | outside, losing side |
|---|---|---|---|---|
| C01, 10 warehouses, 16 terminals | 13,370, 13,383 | 13,384 (+0.1 %) | 12,641 to 14,113 | none of 9 |
| C02, 1 warehouse, 16 terminals | 13,207, 13,163 | 13,194 (+0.1 %) | 12,974 to 13,371 | none of 9 |
| C03, cut: 10 warehouses in 256 MiB | 3,541, 6,022 | 4,074 (-24.5 %, p 0.21) | 2,598 to 6,671 | none of 9, and nothing resolved |
| C04, 10 warehouses, 1 terminal | 3,359, 3,344 | 3,480 (+3.8 %) | 3,040 to 3,468 | none of 9 |

p50 / p99, µs, `A` then `B`:

| | new_order | payment | order_status | stock_level |
|---|---|---|---|---|
| C01 | 1,448 / 7,493, 1,436 / 7,977 | 635 / 2,205, 631 / 2,219 | 804 / 3,038, 802 / 2,981 | 715 / 1,839, 705 / 1,895 |
| C02 | 1,057 / 4,183, 1,057 / 4,237 | 998 / 4,797, 985 / 4,769 | 410 / 1,302, 411 / 1,326 | 419 / 1,079, 425 / 1,133 |
| C03 | 3,035 / 63,334, 2,573 / 52,457 | 708 / 16,402, 665 / 15,914 | 3,989 / 35,557, 3,460 / 30,558 | 800 / 18,020, 798 / 13,516 |
| C04 | 383 / 1,700, 377 / 1,624 | 76 / 851, 74 / 837 | 104 / 941, 102 / 869 | 152 / 387, 151 / 359 |

Server CPU an operation, no bar, `A` and `B`: C01 220 and 218 µs, C02 229 and 229, C04 192 and 189.

## One core, 16 sessions

| | tps `A`, `A2` | tps `B` | µs, p0 / p25 / p50 / p95 / p99 / p99.9, `A` with `A2` | `B` |
|---|---|---|---|---|
| int64 key, read | 210,502, 209,741 | 209,431 (-0.2 %) | 14 / 57 / 58 / 120 / 123 / 305 | 13 / 57 / 58 / 120 / 123 / 325 |
| read as text | 151,000, 151,420 | 155,485 (+3.0 %) | 28 / 89 / 90 / 182 / 185 / 193 | 19 / 85 / 87 / 177 / 180 / 188 |
| range of 100 | 65,848, 65,806 | 65,844 (+0.0 %) | 66 / 207 / 219 / 425 / 453 / 465 | 70 / 206 / 217 / 424 / 452 / 465 |
| update | 168,789, 168,958 | 172,941 (+2.5 %) | 19 / 89 / 90 / 94 / 119 / 193 | 18 / 87 / 88 / 91 / 116 / 190 |
| insert | 181,033, 180,949 | 181,742 (+0.4 %) | 18 / 78 / 80 / 102 / 123 / 281 | 22 / 78 / 79 / 102 / 122 / **488** |
| two-column key, read | 175,392, 175,482 | 178,647 (+1.8 %) | 16 / 68 / 69 / 143 / 148 / 407 | 16 / 67 / 68 / 140 / 145 / 373 |
| read as text | 134,682, 134,962 | 138,267 (+2.5 %) | 35 / 100 / 101 / 205 / 208 / 215 | 37 / 97 / 98 / 200 / 203 / 212 |
| range of 100 | 62,110, 62,289 | 62,720 (+0.8 %) | 70 / 219 / 232 / 450 / 480 / 493 | 70 / 218 / 231 / 448 / 476 / 526 |
| update | 158,273, 158,086 | 162,473 (+2.7 %) | 23 / 95 / 96 / 100 / 132 / 197 | 21 / 92 / 93 / 98 / 128 / 195 |
| insert | 177,606, 176,772 | 178,059 (+0.7 %) | 20 / 81 / 82 / 105 / 126 / 167 | 23 / 80 / 82 / 104 / 126 / 153 |

- **The 2 to 3 % gains are not claimed.** They pass `A`'s spread, and the milestone holds no change that would speed a text read or an `UPDATE` with no vector. Two builds
  have differed by up to 2.2 points on this host in cells their change was not on the path of (KG-554), so code placement is the likely cause, unverified. What placement gives it can take: a cost of that size could be hidden here as well.
- The insert's p99.9 rose over the int64 key and fell over the two columns. It is outside the bar and was not looked into.
- The driver's third table is declared differently on the two arms, so it is in the raw output and read by nobody.

## Waits

ASH at 10 Hz in the last round, share of samples, `A` / `B`:

| cell | CPU | commit flush | row lock | page read |
|---|---|---|---|---|
| C01 | 58.6 / 56.1 | 33.1 / 35.0 | 5.1 / 5.6 | 3.2 / 3.3 |
| C02 | 24.5 / 22.1 | 20.3 / 19.6 | 54.7 / 57.8 | 0.4 / 0.5 |
| C03 | 65.4 / 64.9 | 16.9 / 16.9 | 8.0 / 8.1 | 9.6 / 10.1 |
| C04, about 110 samples | 35.1 / 35.8 | 56.8 / 53.8 | 3.6 / 4.7 | 4.5 / 5.7 |
| one core, int64 key | 77.9 / 77.9 | 22.1 / 22.1 | - | - |
| one core, two columns | 78.0 / 79.3 | 22.0 / 20.7 | - | - |

An operation's waits, `A` / `B`: C02's row lock 727 and 715 µs; C01's flush 281 and 273 µs, its run queue 240 and 234.

## What it says of the engine

- **A type is added at no cost a whole statement shows** where every arm it adds hangs on a column's type: the walk's own per-row question was the one that did not, and it is an empty loop now.
- C02 is bound by its row lock and C01 by its flush and its CPU, as before the milestone: neither would show a cost of some nanoseconds, which is why the one-core cells were run.

## What is not read

- C03 at its own size; a log on a drive; a cost under about 1 % at four cores or under the 2 to 3 % two layouts differ by at one.
- What a vector costs a statement that names one: `results-type-ac-001-s4-v3.7.11-136-g211d3401d.md`. The gain of the bound value's bytes over its literal was priced in S0 by its parts and not measured as built.

**Budget**: 41 minutes under the measurement lock, the builds 2, the suite 10, of the close's 80.
