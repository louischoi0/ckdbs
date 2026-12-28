# TYPE-AA-001-S6 - what a statement that names no new type pays

[benchmark] Nothing that leaves the opening commit's range: over 12 cells and
eight code layouts an arm, every median of the closing tree is inside that
range, or better than it, in throughput, p50, p99 and server CPU. The first
three builds were not: each lost 1.0 to 2.3 % of throughput in one or two cells,
and what they paid for was taken out before this reading.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-type-aa-001-four-types-added.md`, S6: R9, the close |
| Arm A (opening) | `v3.7.8-14-g078f2f5e4`, server sha256 `e137ff8229231d63...`; its `src` is that of `v3.7.8` |
| Arm B (closing) | `v3.7.8-27-g2eed53163`, sha256 `08c2ccc3f93c4bf6...`; built before its commit from the same `src` and `include` (`diff -rq`, empty) |
| Layouts | Eight links an arm (`bench/v3.7.5/archive/plan-ab-001-s4/layouts.sh`), each binary's sha256 in the JSON |
| Build | `Release`, from copies under `~/bench-runs/type-aa-001/s6/` |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over `/dev/mapper/fedora-root`, `durability = relaxed`. CLA's choice under the auto gate, not the operator's: `DEV-FIXED` needs root, which the runner's guard refused |
| Host | Intel Core Ultra 7 270K Plus, kernel 7.3.10; the server on CPU 2, clients on other CPUs |
| Shape | `cores = 1`, `buffer_pool_frames = 16384`, 8 clients in a closed loop over KWP, 1.2 s a cell, two passes, the second in reverse order |
| Window | 2026-12-27 17:22:42 to 17:31:31 UTC (2026-12-28 02:22 to 02:31 (KST)), under `mlock measure`; load average 1.26 to 3.45 before a run, 0 competing builds, 0 statements refused |
| Raw | `archive/type-aa-001-s6/`: `run5-final.*` is this reading, `run1` to `run4` the earlier ones, `count.txt` the instruction counts |
| Perf archive | `db-perf-archive` at `1edfe08`: a text search of its documents finds none of these cells; its cases are TPC-C shaped. Its raw files were not read |

**The budget was exceeded.** The stage has 25 minutes; the four full A/B runs
alone held the measuring lock about 35 minutes, beside the two-cell run, the
builds and the suites. Each repeat followed a fix to a loss the run before it
had read. The lock printed no wait warning; the time spent waiting for it was
not recorded.

## 1. Throughput

The median over 16 runs (range). `p` is a permutation test over the eight
layouts, uncorrected for the number of tests.

| cell | tps A | tps B | B / A | against A's range | p |
|---|---|---|---|---|---|
| point int | 153,419 (152,538 to 155,052) tps | 153,665 (150,697 to 154,837) tps | +0.2 % | inside | 0.98 |
| point named | 194,741 (193,207 to 196,872) tps | 194,604 (192,036 to 196,162) tps | -0.1 % | inside | 0.38 |
| point varchar | 154,896 (153,228 to 156,197) tps | 154,252 (151,954 to 156,429) tps | -0.4 % | inside | 0.36 |
| point spilled | 151,217 (150,026 to 152,937) tps | 150,462 (147,959 to 151,737) tps | -0.5 % | inside | 0.03 |
| index + residual | 77,406 (76,383 to 78,234) tps | 76,411 (74,805 to 77,765) tps | -1.3 % | inside | 0.03 |
| join | 95,283 (94,363 to 96,857) tps | 95,592 (94,342 to 96,328) tps | +0.3 % | inside | 0.95 |
| group by | 23,126 (22,440 to 23,263) tps | 23,392 (22,974 to 23,608) tps | +1.1 % | above | 0.00 |
| update int | 144,628 (143,318 to 146,502) tps | 143,564 (142,665 to 146,032) tps | -0.7 % | inside | 0.06 |
| update varchar | 144,703 (143,314 to 145,738) tps | 143,524 (141,548 to 146,034) tps | -0.8 % | inside | 0.04 |
| insert int | 159,190 (158,208 to 160,582) tps | 159,139 (158,159 to 160,410) tps | -0.0 % | inside | 0.87 |
| insert varchar | 151,140 (149,232 to 152,107) tps | 150,664 (149,782 to 151,685) tps | -0.3 % | inside | 0.21 |
| insert spilled | 121,776 (120,362 to 122,823) tps | 121,744 (120,738 to 122,708) tps | -0.0 % | inside | 0.98 |

- **No regression by the bar**: no median of B is on the losing side of A's range.
- **`index + residual` leans down by 1.3 %** (p 0.03), with its p50 1.3 % up. It
  leaned the same way in all five runs (-2.3, -1.7, -2.0, -1.1, -1.3 %), so a
  small cost is likely left. It is inside the range: stated, not judged.
- `point spilled` (-0.5 %, p 0.03) and `update varchar` (-0.8 %, p 0.04) lean
  down too, inside the range. `group by` is 1.1 % faster, above it.

## 2. Latency and server CPU

Medians over the same runs; the ranges are in `run5-final.txt`.

| cell | p50 A | p50 B | B / A | p99 A | p99 B | B / A | server CPU A | B |
|---|---|---|---|---|---|---|---|---|
| point int | 63.60 µs | 63.60 µs | +0.0 % | 73.70 µs | 73.25 µs | -0.6 % | 5.22 µs | 5.21 µs |
| point named | 45.50 µs | 45.60 µs | +0.2 % | 54.35 µs | 54.20 µs | -0.3 % | 3.85 µs | 3.85 µs |
| point varchar | 62.85 µs | 63.05 µs | +0.3 % | 73.35 µs | 73.50 µs | +0.2 % | 5.15 µs | 5.18 µs |
| point spilled | 64.30 µs | 64.80 µs | +0.8 % | 75.65 µs | 75.75 µs | +0.1 % | 5.31 µs | 5.34 µs |
| index + residual | 78.75 µs | 79.80 µs | +1.3 % | 187.30 µs | 198.35 µs | +5.9 % | 11.57 µs | 11.73 µs |
| join | 63.70 µs | 63.50 µs | -0.3 % | 134.60 µs | 133.00 µs | -1.2 % | 9.16 µs | 9.14 µs |
| group by | 302.90 µs | 299.30 µs | -1.2 % | 707.80 µs | 705.30 µs | -0.4 % | 41.87 µs | 41.37 µs |
| update int | 43.15 µs | 43.00 µs | -0.3 % | 85.65 µs | 86.35 µs | +0.8 % | 5.62 µs | 5.66 µs |
| update varchar | 54.75 µs | 52.45 µs | -4.2 % | 83.40 µs | 84.30 µs | +1.1 % | 5.62 µs | 5.68 µs |
| insert int | 58.45 µs | 58.35 µs | -0.2 % | 111.95 µs | 111.95 µs | +0.0 % | 5.00 µs | 5.00 µs |
| insert varchar | 59.15 µs | 59.35 µs | +0.3 % | 109.10 µs | 109.20 µs | +0.1 % | 5.33 µs | 5.36 µs |
| insert spilled | 70.55 µs | 69.25 µs | -1.8 % | 149.20 µs | 150.70 µs | +1.0 % | 6.92 µs | 6.92 µs |

`index + residual`'s p99 runs from 169 to 285 µs over the two arms, so its
+5.9 % (p 0.27) tells nothing apart.

The percentiles, the median over the runs:

| cell | arm | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|
| point int | A | 18.9 µs | 32.7 µs | 63.6 µs | 70.1 µs | 73.7 µs |
| point int | B | 18.5 µs | 32.7 µs | 63.6 µs | 70.5 µs | 73.2 µs |
| point named | A | 15.1 µs | 26.5 µs | 45.5 µs | 52.2 µs | 54.4 µs |
| point named | B | 15.0 µs | 27.3 µs | 45.6 µs | 52.0 µs | 54.2 µs |
| point varchar | A | 18.7 µs | 32.4 µs | 62.8 µs | 70.0 µs | 73.3 µs |
| point varchar | B | 18.8 µs | 32.5 µs | 63.0 µs | 69.8 µs | 73.5 µs |
| point spilled | A | 18.9 µs | 33.2 µs | 64.3 µs | 71.5 µs | 75.7 µs |
| point spilled | B | 19.1 µs | 33.3 µs | 64.8 µs | 72.2 µs | 75.8 µs |
| index + residual | A | 36.5 µs | 76.7 µs | 78.8 µs | 159.1 µs | 187.3 µs |
| index + residual | B | 37.5 µs | 77.8 µs | 79.8 µs | 160.8 µs | 198.4 µs |
| join | A | 29.8 µs | 62.2 µs | 63.7 µs | 128.1 µs | 134.6 µs |
| join | B | 29.8 µs | 62.0 µs | 63.5 µs | 127.6 µs | 133.0 µs |
| group by | A | 77.9 µs | 300.0 µs | 302.9 µs | 609.2 µs | 707.8 µs |
| group by | B | 84.5 µs | 296.4 µs | 299.3 µs | 603.5 µs | 705.3 µs |
| update int | A | 19.9 µs | 36.9 µs | 43.1 µs | 82.1 µs | 85.7 µs |
| update int | B | 20.5 µs | 39.0 µs | 43.0 µs | 83.3 µs | 86.3 µs |
| update varchar | A | 20.1 µs | 35.3 µs | 54.8 µs | 77.5 µs | 83.4 µs |
| update varchar | B | 20.3 µs | 35.8 µs | 52.5 µs | 79.1 µs | 84.3 µs |
| insert int | A | 17.1 µs | 30.4 µs | 58.5 µs | 74.4 µs | 112.0 µs |
| insert int | B | 17.1 µs | 30.4 µs | 58.3 µs | 74.4 µs | 112.0 µs |
| insert varchar | A | 17.7 µs | 30.9 µs | 59.2 µs | 93.3 µs | 109.1 µs |
| insert varchar | B | 17.5 µs | 30.9 µs | 59.3 µs | 93.9 µs | 109.2 µs |
| insert spilled | A | 21.1 µs | 40.5 µs | 70.5 µs | 109.8 µs | 149.2 µs |
| insert spilled | B | 20.6 µs | 40.8 µs | 69.2 µs | 110.2 µs | 150.7 µs |

## 3. What the earlier builds paid, and what was removed

| run | arm B | outside A's range, on the losing side | removed after it |
|---|---|---|---|
| 1, 15:55 UTC | `b05fd6527` | `index + residual` -2.3 % tps, p50 +2.4 %; `join` p50 +0.9 % | the refusal of an ordered interval comparison built its text at every compiled comparison |
| 2, 16:08 UTC | run 1's with that | `group by` -1.0 % tps, p50 +1.0 %; `insert spilled` -1.2 % tps | a `Status` returned for each integer column decoded; `FindTail` called for each row that spills though the tail was remembered |
| 3, 16:43 UTC | run 2's with those | `index + residual` -2.0 % tps, p50 +2.2 %; `point spilled` p50 +0.7 % | a second expression pointer in every parsed `Condition` |
| 4, two cells | the closing tree | `point int` -0.4 % tps (p 0.22; its lowest run 143,466 tps) | nothing; run 5 reads the same binaries at +0.2 % |
| 5, 17:22 UTC | the closing tree | none | - |

User instructions a statement (`count_ab.py`, `perf stat`, one round each; A's
own counts move by about 0.4 %):

| cell | A | run 1's B | run 2's B | run 3's B | the closing B |
|---|---|---|---|---|---|
| index + residual | 180,013 to 180,768 instructions | 183,145 instructions | 181,181 instructions | 181,464 instructions | 180,399 instructions |
| group by | 1,142,348 to 1,144,799 instructions | 1,158,983 instructions | 1,157,209 instructions | 1,124,120 instructions | not counted |

The counts support the first removal and the integer half of the second. They do
not prove the third: run 3's build stood 0.5 % above A, at the edge of what one
round tells apart. Its loss was attributed to the wider `Condition` because the
cell came back inside the range once that member was gone.

## Waits (last run)

One more run of the first layout of each arm sampled `sys.ash` at 100 ms over
the whole server, its load included; its figures enter no median above.

| arm | on CPU | `sysio.wal_write` | `sysio.checkpoint` |
|---|---|---|---|
| A | 783 samples | 1 sample | 0 samples |
| B | 772 samples | 1 sample | 1 sample |

`sys.wait_stats` reads run queue and CPU beside them, and no commit, lock, read
or eviction wait. The cells are bound by the server's one CPU, which is where
the cost R9 asks about would show.

## What this says about the engine

- **The losses found were not the new types' own arms but what came beside
  them**: an error text built where there was no error, a `Status` around a
  decode that cannot fail, and one more shared pointer in a struct every parse
  builds.
- A text point read here is about 58,000 instructions, so 1 % of it is some 580:
  a string built and dropped at each comparison is enough to be read.

## Not read

- The new types' own cost: `uuid`, `float64`, `interval`, `bytea` and a value of
  more than a page have no cell here. S0's probe priced a 1 MiB value.
- More than one core; `group` and `strict` commit; a real drive; a pool smaller
  than the data.
- The TPC-C shaped scenarios. Their statements are templated or named; `point
  named`, whose parse is kept, is the nearest cell (-0.1 %).
