# PLAN-AB-001-S4 - a constant null test folded: what it costs now, and what a statement without one pays

[benchmark] `(? IS NULL OR v = ?)` with a value reads 0.026 ms where S0 read
119.784 ms, and its form without the test 0.025 ms. A statement with no null
test reads the opening commit's throughput, p50 and p99, inside the range that
commit has over eight code layouts.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-plan-ab-001-constant-null-tests-folded.md`, S4: H3, H5, the close |
| Arm A (opening) | `v3.7.5-5-g828f4688e`, server sha256 `0204efafa03e9ce2...`; A2 a copy of it |
| Arm B (closing) | `v3.7.5-22-g6b1bcb2b2`, sha256 `c4a09c81b04023d8...`; built before its commit from the same `src` and `include` (`diff -rq`, empty) |
| First build | `v3.7.5-21-g41807a561`, sha256 `d46911000648028b...`: the tree as S3 left it, before this stage's fix (§2) |
| Build | `Release`, GCC 16.2.1, from `git archive` copies under `~/bench-runs/plan-ab-001/s4/` |
| Method | The probe and the write pairs: **`DEV-ASIS`**, as S0. The A/B: **`DEV-TMPFS`**, the log on tmpfs, the data file on xfs over `/dev/mapper/fedora-root`, `durability = relaxed`. Both CLA's choice under the auto gate, not the operator's. The microbenchmark touches no device |
| Host | Intel Core Ultra 7 270K Plus, kernel 7.3.8; the server on CPU 2, clients on CPUs 6 to 23 |
| Window | 2026-12-17 04:00 to 04:18 UTC (13:00 to 13:18 (KST)), each run under `mlock measure`, which printed no wait warning; load average 1.67 to 3.14 before a run. The compile count reads 1 in the first A/B, its own shell's command line, and 0 in the layout passes |
| Raw | `archive/plan-ab-001-s4/`, with the scripts |
| Perf archive | `db-perf-archive` at `1edfe08` read first: no document in it names `IS NULL`, and no case isolates a parse |

About 21 minutes were used, builds and the suite counted.

## 1. H3: a folded statement against its form without the test

S0's script, unchanged. The client's median of 7; rows examined and pages a run
from `sys.statement_stats`, the same for both forms in every row.

| statement | S0, with the test | now, with the test | now, without | examined, pages |
|---|---|---|---|---|
| `? IS NULL AND v = ?`, NULL | 0.035 ms | 0.027 ms | 0.025 ms | 1 row, 2 pages |
| `? IS NULL AND v = ?`, 7 | 0.030 ms | 0.024 ms | - | 0 rows, 0 pages |
| `(? IS NULL OR v = ?)`, 5000 | 119.784 ms | 0.026 ms | 0.025 ms | 1 row, 2 pages |
| `(? IS NULL OR v = ?) AND k = ?`, 5000 | 3.212 ms | 0.027 ms | 0.026 ms | 1 row, 2 pages |
| `(? IS NULL OR k = ?) AND v = ?`, NULL | 0.035 ms | 0.027 ms | 0.025 ms | 1 row, 2 pages |
| `7 IS NULL` | 110.523 ms | 0.022 ms | - | 0 rows, 0 pages |
| join, `AND NULL IS NULL` | 64.937 ms | 0.031 ms | 0.029 ms | 2 rows, 3 pages |
| join, `AND 7 IS NULL` | 65.159 ms | 0.025 ms | - | 0 rows, 0 pages |
| `k = 1 ORDER BY id LIMIT 1`, `AND NULL IS NULL` | 3.012 ms | 0.026 ms | 0.025 ms | 1 row, 1 page |
| `COUNT(*)`, `k = 1 AND NULL IS NULL` | 2.795 ms | 2.356 ms | 2.340 ms | 200,000 rows, 1,429 pages |
| `UPDATE` | refused | 0.150 ms | 0.146 ms | 1 row, 1 page |
| `DELETE` of no row | refused | 0.145 ms | 0.149 ms | 0 rows, 0 pages |
| `FOR UPDATE` | refused | 0.026 ms | 0.025 ms | 1 row, 1 page |

The S0 column is another window: read it for its order of magnitude.

**H3 holds, after one cell had to be read again.** On the first build the
script gave the `UPDATE` 0.329 ms with the test and 0.158 ms without: 2.08
times, past H3's bar of twice for a form above 0.1 ms. The script runs the
seven folded executions first, so the server's first writes fall on that form.
`update_pair.py` alternates the two forms over 300 pairs:

| pair | with the test, p50 (p99) | without, p50 (p99) |
|---|---|---|
| `UPDATE` | 0.141 ms (0.535 ms) | 0.140 ms (0.403 ms) |
| `UPDATE`, the plain text as both | 0.140 ms (0.165 ms) | 0.139 ms (0.169 ms) |
| `DELETE` of no row | 0.138 ms (0.163 ms) | 0.137 ms (0.162 ms) |
| `DELETE`, the plain text as both | 0.137 ms (0.399 ms) | 0.137 ms (0.249 ms) |

The script's answers table differs from S0's in nine statements, each refused or
warned at before: eight now answer, and the template that would carry a row by a
null test is still refused, under its own name (Q8).

## 2. H5: the parse and the compile of a statement with no null test

`compile_split_bench`'s shapes and three with a longer `WHERE`, one source for
both arms (`h5_source.py`); six runs an arm, alternating, each the median of
five repeats of 20,000. The median over runs, and A's range.

| shape | parse A | parse, first build | parse B | compile A | compile B |
|---|---|---|---|---|---|
| point read by key | 624 ns (622 to 629) | +45 ns | **+11 ns** | 260 ns (259 to 265) | +2 ns |
| one relation | 624 ns (621 to 627) | +46 ns | **+8 ns** | 282 ns (278 to 284) | -8 ns |
| two-relation join | 1,438 ns (1,430 to 1,454) | +48 ns | +4 ns | 640 ns (636 to 645) | -4 ns |
| three-relation join | 2,030 ns (2,027 to 2,033) | +52 ns | -10 ns | 960 ns (954 to 970) | -14 ns |
| literal on the left | 1,070 ns (1,066 to 1,071) | +52 ns | -22 ns | 354 ns (349 to 355) | -12 ns |
| two groups | 2,029 ns (2,017 to 2,034) | +60 ns | -26 ns | 778 ns (773 to 787) | +9 ns |
| eight conjuncts | 2,830 ns (2,819 to 2,868) | +72 ns | -94 ns | 742 ns (735 to 746) | -34 ns |

- **The first build paid 44 to 72 ns on every parse.** `FoldedConjuncts` and
  `Conjuncts` took the `WHERE`'s tree by value, two moves of it whether or not
  anything was folded. `6b1bcb2b2` passes it by reference, through `Flatten` too.
- **H5 is refuted as worded, by 8 to 11 ns**: the parse of a one-comparison
  `WHERE` is still above A's range. Every longer shape is inside it or below.

## 3. The close: throughput, p50 and p99

`close_ab.py`: `cores = 1`, 8 clients in a closed loop. The server sets the
pace (8, 12 and 17 clients read the same throughput), with its on-CPU share at
0.75 to 0.90. No cell holds a null test; no statement was refused.

**One binary an arm**, six rounds of 2.5 s a cell, the median over rounds:

| cell | A | A2 | B | B against A and A2 |
|---|---|---|---|---|
| point text | 154,412 tps | 154,616 tps | 151,558 tps | -1.9 %, **below** their range |
| point named | 187,886 tps | 187,688 tps | 187,896 tps | 0.0 %, inside |
| index + residual text | 77,555 tps | 77,310 tps | 78,025 tps | +0.8 %, inside |
| join text | 95,998 tps | 95,516 tps | 94,401 tps | -1.5 %, **below** |
| update text | 144,768 tps | 144,384 tps | 142,187 tps | -1.6 %, **below** |
| delete of no row text | 172,727 tps | 172,292 tps | 173,930 tps | +0.8 %, inside |

Read alone this is a regression in three cells. A statement's user instructions
and cycles there (`count_ab.py`, `perf stat`, three rounds) say it is not work:

| cell | instructions A | B | cycles A | B |
|---|---|---|---|---|
| point text | 59,151 | 59,095 (-0.1 %) | 21,682 | 22,294 (+2.8 %) |
| join text | 129,934 | 130,088 (+0.1 %) | 42,372 | 43,880 (+3.6 %) |
| update text | 67,032 | 66,963 (-0.1 %) | 23,892 | 24,606 (+3.0 %) |

The same instructions in more cycles is what another placement of the code
would do. A and A2 are one file, so their range holds no placement. **So each
arm was linked eight ways** (`layouts.sh`: the same objects in a random order
behind a random pad) and run twice a layout, 1.2 s a cell, the second pass in
the reverse order. Median over 16 runs (range); `p` is a permutation test over
the eight layouts, uncorrected for 24 tests:

| cell | tps A | tps B | B / A | p |
|---|---|---|---|---|
| point text | 153,346 (151,801 to 155,772) tps | 152,510 (151,412 to 153,593) tps | -0.5 % | 0.04 |
| point named | 187,902 (186,235 to 189,237) tps | 187,555 (185,008 to 189,295) tps | -0.2 % | 0.66 |
| index + residual text | 76,812 (75,978 to 77,453) tps | 77,132 (76,527 to 77,749) tps | +0.4 % | 0.06 |
| join text | 94,785 (94,015 to 95,449) tps | 95,004 (93,590 to 95,653) tps | +0.2 % | 0.79 |
| update text | 142,818 (140,538 to 144,314) tps | 141,794 (140,312 to 143,869) tps | -0.7 % | 0.12 |
| delete of no row text | 173,904 (171,472 to 175,151) tps | 173,448 (170,736 to 175,398) tps | -0.3 % | 0.52 |

| cell | p50 A | p50 B | p99 A | p99 B | server CPU A | B |
|---|---|---|---|---|---|---|
| point text | 63.35 µs | 63.80 µs | 73.00 µs | 73.70 µs | 5.21 µs | 5.25 µs |
| point named | 43.70 µs | 46.95 µs | 55.40 µs | 55.85 µs | 4.04 µs | 4.05 µs |
| index + residual text | 79.35 µs | 78.90 µs | 175.50 µs | 198.25 µs | 11.69 µs | 11.62 µs |
| join text | 64.05 µs | 63.90 µs | 134.15 µs | 132.15 µs | 9.20 µs | 9.20 µs |
| update text | 42.85 µs | 42.80 µs | 87.20 µs | 87.60 µs | 5.71 µs | 5.76 µs |
| delete of no row text | 50.40 µs | 50.75 µs | 77.40 µs | 78.75 µs | 4.47 µs | 4.49 µs |

- **No regression by the bar**: every median of B, in throughput, p50 and p99,
  is inside A's range over its layouts (`layout_report.py` prints each range).
- **What is left is a text point read about 0.5 % slower** (p 0.04 in
  throughput, 0.02 in server CPU). It agrees in sign with §2's 8 to 11 ns and
  is inside the range, so it is stated and not judged.
- Two medians look large and are two-valued cells: `point named`'s p50 sits at
  43 or 47 µs in both arms, and `index + residual`'s p99 runs from 171 to 274 µs
  in both. `point named`'s p50 leans to the upper value in B (p 0.01) at the
  same throughput (-0.2 %) and instructions (+0.2 %); no cause was looked for.
- Single passes cross the range, in either direction: the first put `delete of
  no row`'s p99 above it (83.3 µs), the second did not (76.6 µs); the second put
  `update text` at its lower edge, the first did not. Both passes are pooled.

Latency over the one-binary rounds, the median over rounds:

| cell | arm | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|
| point text | A | 19.3 µs | 32.5 µs | 63.1 µs | 69.2 µs | 72.7 µs |
| point text | B | 19.7 µs | 33.2 µs | 64.5 µs | 70.8 µs | 74.3 µs |
| point named | A | 16.0 µs | 41.6 µs | 43.3 µs | 53.5 µs | 55.2 µs |
| point named | B | 15.8 µs | 39.7 µs | 43.5 µs | 53.6 µs | 55.4 µs |
| index + residual text | A | 34.1 µs | 76.7 µs | 78.7 µs | 163.9 µs | 175.3 µs |
| index + residual text | B | 29.4 µs | 76.3 µs | 78.3 µs | 160.9 µs | 175.6 µs |
| join text | A | 28.9 µs | 61.7 µs | 63.2 µs | 127.2 µs | 131.9 µs |
| join text | B | 30.6 µs | 62.8 µs | 64.3 µs | 129.3 µs | 133.4 µs |
| update text | A | 20.1 µs | 37.0 µs | 43.2 µs | 82.2 µs | 85.2 µs |
| update text | B | 20.4 µs | 40.8 µs | 42.8 µs | 84.8 µs | 87.5 µs |
| delete of no row text | A | 15.9 µs | 28.9 µs | 50.8 µs | 62.2 µs | 77.2 µs |
| delete of no row text | B | 15.9 µs | 28.6 µs | 51.5 µs | 60.2 µs | 76.3 µs |

## Waits (last run)

The sixth round of the one-binary run sampled `sys.ash` at 100 ms over the whole
server, its load included: A 777 samples and B 799, all `RUNNABLE /
cpu.on_cpu` but one in each (`sysio.checkpoint`). `sys.wait_stats` reads run
queue and CPU; no commit, lock or read wait. The cells are bound by the server's
CPU, which is where a parse's cost would show.

## What this says about the engine

A/B figures of one binary an arm carry the linker's choice: on this host it was
worth about 2 % of throughput at a CPU-bound cell, as large as the effect being
looked for, and an A/A control of one file does not show it. The instruction
count told the two apart in one run.

## Not read

- A statement that inserts: no path of this order is on it.
- More than one core, group or strict commit, a pool smaller than the data.
- The TPC-C shaped scenarios: their statements are named or templated, and the
  `point named` cell, whose parse is kept, is the nearest here.
- Whether placement alone explains the first three cells: the layouts show their
  differences do not survive it, not which function moved.
