# VHEAP-AA-001-S6 - the close: what the var-heap's release and reuse cost, and what they give

**Values assigned at random are written faster and their chain stops growing; no cost stands on
C01, C02 or C04, or on an update that spills nothing.** At one core, values of 3,072 B: +13.5 % throughput,
p99 606 µs against 2,482, 162 pages grown against 233,323 in 16 s. 200 B: +1.8 %, p99 124 µs
against 146, 28 pages against 52,647. **The engine changed three times on the way, over seven gate runs, three of them red;
all are below.** C03 settles nothing.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-vheap-aa-001-superseded-values-given-back.md`, S6 |
| `A`, and `A2` the same file | `7919c0ccd` (`v3.7.11-101-g7919c0ccd`), the commit the milestone was cut from; `server-A` `5e6714f6a49d36a4...` |
| `B` | `wf-vheap-aa-001` at `ece31d027` (`v3.7.11-112-gece31d027`) **with S6 uncommitted**, `varheap_reuse` at its default, on. Four builds, oldest first: `updates-1`'s with the key alone; `server-C` `a1895f74b6ce0700...`, a superseded slot handed over; `server-D` `d79e46eed65cced4...`, the 1 ms tick only under load; `server-E` `271698eea33ede11...`, a step's releases never under 0.1 ms. **`server-E` is built from the sources the commit that adds this file holds** |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe. CLA's proposal, adopted under auto gate (runner run 1798778372857), not the operator's. No sync cost is read, and neither is what a shorter log saves at a drive |
| Host | the ukjin workstation; the server on CPUs 0-3 (`oltpc`, four cores) or one of them, the clients elsewhere. No build or suite beside a cell; load average before a cell 0.32 to 3.61 in the gate runs, the run's own |
| Window | 2027-01-01: `updates-1` 13:48 to 13:52, `updates-2` and `-3s` 14:40 to 14:53, `oltpc-1` 14:54 to 15:20, `oltpc-2` 15:32 to 15:54, `updates-4` and `idle` 15:54 to 16:05, `oltpc-3` 16:55 to 17:08, `updates-5` 17:08 to 17:18 (KST). Every run under `mlock measure` |
| Driver | `tools/vheap_aa_001_close.py`; the archive's `oltpc`, templates `mixed` |
| Raw | `archive/vheap-aa-001-s6/`: `rule.md`, each run's JSON (gzip) and report, `parts.txt`, `diag.py`, `c02.py`. **Each rule was written before the run it governs; those after the first were written knowing the runs before them** |

**The bar**: red where `B`'s median lies outside the spread of all of `A`'s and `A2`'s loads, on the losing side, in throughput or a
type's p50 or p99. Delivery is left out, its latency a deferred queue's. The round under ASH is in no median.

## The gate

| cell | run, engine | tps `A` | tps `B` | outside on the losing side |
|---|---|---|---|---|
| C01, 10 warehouses, 16 terminals | `oltpc-2`, D | 13,477 | 13,465 (+0.2 %) | none of 9 |
| C02, 1 warehouse, 16 terminals | `oltpc-3`, E, ten rounds | 13,654 | 13,620 (-0.5 %) | none of 9 |
| C04, 10 warehouses, 1 terminal | `oltpc-2`, D | 3,365 | 3,393 (+0.2 %) | none of 9 |
| `plain`, an int64 (H6) | `updates-5`, E | 173,852 | 174,306 (+0.04 %) | none of 3 |
| `spill 200 B` | `updates-5`, E | 128,321 | 130,478 (+1.8 %) | none of 3 |
| `spill 3072 B` | `updates-5`, E | 29,164 | 33,099 (+13.5 %) | none of 3 |

A change is against `A` and `A2` together. C01 and C04 were not run on `server-E`: it differs from D only in a step whose page work and
stage moves pass 0.1 ms, and the two note 114 and 33 values a second, under two a step. That is read, not measured.

p50 / p99, µs:

| | new_order `A` | `B` | payment `A` | `B` | order_status `A` | `B` | stock_level `A` | `B` |
|---|---|---|---|---|---|---|---|---|
| C01 | 1,423 / 8,027 | 1,437 / 7,389 | 631 / 2,387 | 639 / 2,394 | 795 / 3,374 | 800 / 3,386 | 703 / 2,106 | 709 / 2,004 |
| C02 | 1,042 / 4,081 | 1,032 / 4,071 | 973 / 4,536 | 974 / 4,575 | 407 / 1,228 | 404 / 1,210 | 420 / 1,076 | 423 / 1,096 |
| C04 | 377 / 1,617 | 375 / 1,613 | 74 / 1,083 | 74 / 1,089 | 101 / 924 | 101 / 942 | 149 / 368 | 149 / 379 |

| update, µs | p0 | p25 | p50 | p95 | p99 | p99.9 | CPU µs/op | log B/op | pages grown |
|---|---|---|---|---|---|---|---|---|---|
| `plain` `A` | 15.1 | 84.7 | 85.5 | 88.8 | 92.3 | 1,112.8 | 4.56 | 147 | 2 |
| `plain` `B` | 14.4 | 84.5 | 85.3 | 88.5 | 92.2 | 1,094.3 | 4.54 | 147 | 2 |
| 200 B `A` | 19.8 | 114.1 | 116.3 | 123.4 | 146.0 | 2,134.4 | 6.68 | 654 | 52,647 |
| 200 B `B` | 19.9 | 115.0 | 116.0 | 120.5 | 124.2 | 1,172.2 | 6.56 | 447 | 28 |
| 3,072 B `A` | 50.6 | 480.8 | 485.4 | 590.9 | 2,482.1 | 5,309.5 | 32.89 | 7,457 | 233,323 |
| 3,072 B `B` | 60.3 | 443.2 | 447.0 | 487.8 | 606.4 | 2,579.0 | 28.95 | 3,568 | 162 |

Of 2,087,650 values of 200 B superseded in a load, 2,068,468 went to a next value with no release between; of 529,589 of 3,072 B,
509,844. None was dropped.

CPU µs an operation, `A` and `B`, no bar: C01 213.4 and 215.4, C02 224.5 and 224.6, C04 185.3 and 185.9.
**Idle** (`idle`, D): 25.2 and 24.6 ms of CPU a second on `A` and `A2`, 26.6 on `B`: the 10 ms tick is some 1.7 ms a second, 0.2 % of a core.

## The red runs

| run, engine | what was red | what was done |
|---|---|---|
| `updates-1`, the key alone, 3 s cells | 200 B: tps -4.2 %, p50 +1.6 %, **p99 467 µs against 136** | the cause was the release step, which every session of core 0 waits out. Two changes: a superseded slot handed to the next value of its length with no release between, and a step of 0.2 ms each 1 ms where it was 2 ms each 10. `updates-2` on `server-C` was green, at the longer cell below |
| `oltpc-1`, `server-C` | C04: tps -6.0 %, new_order p50 +2.8 % and p99 +24.7 %, order_status p50 +12.6 %, payment p50 +2.7 % and p99 +16.0 %. C02: payment p50 +2.9 %, and tps -1.0 % a stated cost (p 0.0024). C01 held | C04's loads stood in two groups, `A2`'s last in the slow one. Two causes **read, neither proved**: a drive still busy from the load before, and a 1 ms tick for 30 values a second. The tick is 10 ms now unless much moves, and every load waits 10 s |
| `oltpc-2`, `server-D` | C02: order_status p50 413 µs, `A`'s largest 412 (p 0.0088); nothing else of 27 | the earlier runs had it at 402 against 406, and 398 against 403 with the key off: no direction repeats. `oltpc-3` ran twice the rounds under a tighter rule and read 403.5 against 406.5 and 407.0, p 0.94. **No cause was found, and none is claimed** |

Two things a reader should hold against the gate. **The cells of the spilling updates were lengthened after a red run**, from 3 s to 16, one whole
checkpoint period: a page's first write after a mount logs its image, the fills write old pages where growth wrote new ones, and a 3 s cell from a fresh
mount counts that five times too often. `parts.txt` shows it: on `server-E` the first second's p99 is 192 µs and every later one's 122 to 123; on `A` 157, then 131 to 133.
At 3 s (`updates-3s`, `server-C`) the 200 B p99 read 136.1 µs against `A`'s largest of 136.0, still outside. **And the bar reads red by chance**: with no difference at
all, the median of five loads falls beyond ten others on the losing side in 10 of 455 orders, 2.2 % a figure, about 0.6 in 27.

## Waits

ASH at 10 Hz in the last round of each gate run, share of samples, `A` / `B`:

| cell | CPU | commit flush | row lock | page read |
|---|---|---|---|---|
| C01 | 56.3 / 55.9 | 35.1 / 34.2 | 5.4 / 6.3 | 3.3 / 3.5 |
| C02 | 24.4 / 24.9 | 22.1 / 23.6 | 53.2 / 51.0 | 0.3 / 0.5 |
| C04 | 43.2 / 39.6 | 48.3 / 59.4 | 2.5 / - | 5.9 / 1.0 |
| `plain` | 49.1 / 49.3 | 50.9 / 50.7 | - | - |
| 200 B | 48.9 / 49.9 | 50.9 / 50.1 | - | - |
| 3,072 B | 47.5 / 48.3 | 51.3 / 51.7 | - | - |

C04 has about 100 samples an arm. At 3,072 B an operation waits 139 µs for its flush against 157, and a checkpoint 0.4 against 5.1.

## What it says of the engine

- **Most of what the reuse saves is log and page growth, not space alone.** An append that grows a chain logs the old tail's image for its link; a fill
  logs the value. Half the log an operation at 3,072 B is the throughput gained.
- **A background step on a session's core is a p99**, whatever its share of CPU: 2 ms each 10 held one operation in a hundred up for its length.
  Cut ten times finer the same work costs each operation a little and the tail nothing.
- **C01 to C04 supersede few spilled values** (33 to 345 a second): they say what the milestone costs those who do not use it, and not what it gives.

## What is not read

- **C03** was cut to 10 warehouses in a 256 MiB pool, and its `A` loads spread 1,554 to 7,235 tps (`oltpc-1`, `server-C`, B +27 %, p 0.84): nothing under a factor of two shows, and it was not run again.
  So S5's hypothesis, that a fill on a relation larger than the pool pays a read growth would not, is **open**.
- The spilling cells at more than one core; lengths that vary; a real log device.

**Over its budget.** The stage has 25 minutes and the close 80; the runs above hold the measurement lock for about 105, the builds, three whole suites and the simulators beside that. The red runs are the cause.
The time waited for the lock was not timed.
