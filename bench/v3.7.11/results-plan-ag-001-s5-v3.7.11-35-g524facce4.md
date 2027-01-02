# PLAN-AG-001-S5 - the whole milestone beside the engine without it

**A plain `LIMIT 10` on a value of 95 % of the rows takes 16.1 µs, as on one of 2 % (H2 not refuted). C01 to C04 show
no confirmed loss.** Throughput read -0.8 %, +0.1 %, -9.9 % (p 0.34) and +0.1 % against the engine without the milestone. None of
their statements is served by any of the four changes.

**Three readings went against the milestone:**

- **H4 was refuted in the first run by the count its rule set** (4 slow loads of 8 against the control's 2, one cell).
  The repeat, 24 loads under a rule written before it, does not refute it. The stated cost of an index step that
  drops nothing is 0.3 to 0.7 % at p50, and 2.6 % on an `EXISTS` of half a key that no row passes.
- **C02's Stock-Level p99 read +5.0 % (p 0.004)**, a loss by the rule. The repeat of 9 rounds reads -0.6 % (p 0.67).
- **An `EXISTS` that no row passes, its pages in no cache, is 1.19 times slower**, in every one of four loads. It is no
  cell of H3 and has no bar; it is registered as KG-552.

Stage S5 of `instructions/v3.7.0/workorder-plan-ag-001-an-index-step-reads-what-it-needs.md`; `H1` to `H6` are that
order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-31, 03:48:33 to 04:48:49 UTC |
| Branch, commit | `wf-plan-ag-001` at `524facce4` (`v3.7.11-35-g524facce4`), `origin/dev` at `6a4f8f106` taken in |
| Binaries | Release, run from copies. `base`: `origin/dev` at `6a4f8f106`, sha256 `44f55635c760...`; `base2` is the same file. `new`: `524facce4`, `970731131111...`; the two differ by this milestone alone. `s1`: S1's engine, `e44c5cd2d`, `11312c372237...` |
| Method | **`DEV-TMPFS`** for C01 to C04, the log on `/dev/shm` and the data file on the host's NVMe: it cannot read contention for a log device. **`DEV-ASIS`** for the cells, which write nothing while timed. Both are CLA's proposals, adopted under auto gate |
| Host | ukjin workstation, load average 1.65 to 3.99 at the starts and ends of the runs |
| Lock | `mlock measure`, every run, given without a wait |
| Configuration | scenarios: `cores = 4`, `durability = group`, templates `mixed`, the driver's settings of PLAN-AE-002-S5 |
| Baseline | arm `base`. `db-perf-archive` (`0c0af0b`) was read first: its C01 to C04 are 600 s runs of released versions, so nothing here is set beside them. PostgreSQL was not run |
| Raw | `archive/plan-ag-001-s5/`: every run's output, the rules (`rule.md`, each part written before its run), `close_cells.py`, `speeds.py`. The other drivers: `tools/plan_ae_001_s1.py`, `tools/plan_ac_001_s4.py`, and S3's and S4's under `bench/v3.7.10/archive/` |

## H2 - a `LIMIT` over a common value

100,000 rows, no clause, 3 rounds, medians.

| statement | p50 | p99 | PLAN-AE-001-S1's p50, not the same run |
|---|---|---|---|
| `st = 1 LIMIT 10`, 95 % of the rows | 16.1 µs | 17.4 µs | 4,754 µs |
| `st = 3 LIMIT 10`, 2 % of the rows | 16.2 µs | 17.6 µs | 62 µs |

The ratio is 1.0 against a bar of 2. **Not refuted.**

## H3 and H4 - where nothing is saved

`warm`: 8 server loads, everything in memory; medians over the loads. The ratio is `new` over the mean of `base` and
`base2` inside a load, its median and range at p50, and its median at p99.

| | cell | `base` p50 / p99 | `new` p50 / p99 | ratio p50 (range) | ratio p99 |
|---|---|---|---|---|---|
| H3 | `LIMIT 1`, one entry | 17.8 / 19.1 µs | 17.8 / 19.1 µs | 0.999 (0.997 to 1.006) | 0.999 |
| H3 | `LIMIT 1`, 30 entries, none passes | 22.7 / 24.2 µs | 22.3 / 23.8 µs | 0.975 (0.951 to 0.999) | 0.977 |
| H3 | `LIMIT 10`, 40,107 entries, none passes | 8,483 / 9,454 µs | 7,485 / 8,336 µs | 0.845 (0.730 to 0.957) | 0.802 |
| H3 | `EXISTS`, 2,000 outer rows, one inner | 2,002 / 2,177 µs | 1,975 / 2,132 µs | 0.986 (0.968 to 1.002) | 0.972 |
| H3 | the same, none passes | 1,506 / 1,697 µs | 1,421 / 1,629 µs | 0.937 (0.896 to 0.990) | 0.935 |
| H3 | `EXISTS`, 99 x 2,000, half a key, none passes | 56.5 / 57.2 ms | 61.3 / 61.7 ms | **1.0495** (0.910 to 1.140) | 1.024 |
| H4 | one entry, no conjunct on the key | 17.8 / 19.2 µs | 17.8 / 19.2 µs | 1.000 (0.995 to 1.004) | 1.001 |
| H4 | one entry, a conjunct keeps it | 18.5 / 20.0 µs | 18.7 / 20.0 µs | 1.006 (0.997 to 1.021) | 1.000 |
| H4 | 1,983 entries, a conjunct keeps all | 1,494 / 1,652 µs | 1,520 / 1,705 µs | 1.022 (0.962 to 1.054) | 1.022 |
| H4 | three conjuncts keep all | 1,541 / 1,679 µs | 1,586 / 1,733 µs | 1.016 (0.978 to 1.051) | 1.019 |
| H4 | no conjunct on the key | 1,472 / 1,620 µs | 1,509 / 1,681 µs | 1.021 (0.969 to 1.059) | 1.022 |
| H4 | **no conjunct on the key, no row passes** | 712 / 790 µs | 745 / 855 µs | 1.038 (0.956 to 1.101) | 1.049 |
| H4 | an `UPDATE`, a conjunct keeps all | 813 / 900 µs | 818 / 898 µs | 1.006 (0.975 to 1.018) | 1.008 |
| H4 | covered, a conjunct keeps all | 1,516 / 1,662 µs | 1,546 / 1,706 µs | 1.012 (0.943 to 1.048) | 1.017 |
| H4 | `EXISTS`, 2,000 x 100, a conjunct keeps all | 13.8 / 14.2 ms | 2.91 / 3.07 ms | 0.211; of `s1` 1.017 | 0.211; of `s1` 1.020 |

The bar is 1.05, or two more loads than the control with every block 5 % worse. The bold H4 cell had 4 such loads and
the control 2: **refuted by the count**. The bold H3 cell had 3 and 3, and lies 0.0005 under the bar.

**Every binary's loads fall into two speeds some 10 % apart**, `base`'s too, and 8 loads do not say how often each comes. The
repeat, 24 loads of the two cells and a third:

| cell | `base` / `base2` / `new` p50 | mean ratio p50 / p99 | loads in the slow speed, `base` / `base2` / `new` | Fisher p | inside the fast speed |
|---|---|---|---|---|---|
| `EXISTS`, half a key, none passes | 56.5 / 56.3 / 57.9 ms | 1.009 / 1.002 | 8 / 6 / 4 | 0.93 | 1.026 |
| a conjunct keeps all | 1,471 / 1,473 / 1,474 µs | 1.005 / 1.007 | 0 / 1 / 1 | 0.56 | 1.003 |
| no conjunct on the key, no row passes | 704 / 700 / 709 µs | 1.010 / 1.012 | 0 / 1 / 1 | 0.56 | 1.007 |

The rule: refuted at a mean ratio of 1.05, or Fisher p under 0.05. **Neither hypothesis is refuted, and Q1 (a), both changes
always on, is not asked again.** The mean of the `EXISTS` is helped by `new` having had fewer slow loads, so its cost
is the 2.6 %.

**One reading beside the rule, not settled**: against `s1`, `LIMIT 10` that no row passes reads 1.118 in the first run (7,485 against
6,672 µs), so S2 to S4 may have given back part of what S1 gained there. It is still 0.845 of `base`, and `s1` was not in the repeat.

## Pages not in memory

A pool of 512 frames under 2,000 pages; 4 loads. `pool` leaves the file in the page cache, `device` drops it. No bar.

| cell | mode | `base` p50 / p99 | `new` p50 / p99 | ratio p50 (range) |
|---|---|---|---|---|
| `EXISTS`, 9 x 2,000, none passes | pool | 22.4 / 22.7 ms | 22.5 / 22.8 ms | 1.005 (0.987 to 1.018) |
| the same | device | 28.9 / 30.5 ms | 34.4 / 35.2 ms | **1.186 (1.180 to 1.207)** |
| the same, a tenth pass | pool | 1,489 / 1,658 µs | 50.1 / 52.9 µs | 0.034 |
| the same, a tenth pass | device | 1,348 / 1,562 µs | 50.6 / 54.4 µs | 0.037 |
| `LIMIT 10`, 40,107 entries, none passes | pool | 12.2 / 12.9 ms | 10.2 / 10.4 ms | 0.835 (0.765 to 0.845) |
| the same | device | 22.7 / 23.8 ms | 19.8 / 21.1 ms | 0.873 (0.831 to 0.892) |
| `LIMIT 10`, 40,107 entries | pool | 2,458 / 2,649 µs | 22.3 / 23.8 µs | 0.009 |
| the same | device | 2,350 / 2,605 µs | 23.0 / 55.9 µs | 0.010 |

The cause of the 1.186 is unverified. By reading, a step that stops resolves in three passes there, each sorted alone.

## H5 - a plan's `CAP`

200,000 rows, 3 loads, medians. In `cap.txt` the arm named "S2's engine" is `base` here.

| statement | index p50 / p99 | walk p50 / p99 | capped p50 / p99 | capped over the walk |
|---|---|---|---|---|
| 40,107 entries, `CAP 5000` | 13.4 / 17.9 ms | 10.1 / 14.4 ms | 10.4 / 15.4 ms | 1.027 |
| 40,107 entries, `CAP 10000`, 5 % of the rows | as above | as above | 10.5 / 15.2 ms | **1.045** |
| every value of a list, `CAP 10000` | 6.56 / 8.59 ms | 14.5 / 16.3 ms | 16.0 / 16.3 ms | 1.095 |
| a test drops the first nine tenths, `CAP 1000` | 2.55 / 3.25 ms | 3.62 / 4.02 ms | 3.92 / 4.44 ms | 1.086 |

The bar is 1.25. **Not refuted.**

## H6 - a plan's `SKIP`

A window of 100 rows, 3 loads, p50. `SKIP` has the default bound of 1,024 values; `SKIP CAP` one it does not reach.

| pages | leading values | walk | `SKIP` | `SKIP CAP` | `SKIP CAP` over the walk |
|---|---|---|---|---|---|
| 2,000 | 5 | 3,297 µs | 71.5 µs | 71.7 µs | 0.022 |
| 2,000 | 100 | 3,292 µs | 97.9 µs | 98.2 µs | 0.030 |
| 2,000 | 500 | 3,292 µs | 276 µs | 272 µs | 0.082 |
| 2,000 | 1,000 | 3,307 µs | 533 µs | 536 µs | 0.163 |
| 2,000 | 1,500 | 3,343 µs | 3,731 µs | 623 µs | 0.186 |
| 2,000 | 2,000 | 3,301 µs | 3,627 µs | 703 µs | 0.212 |
| 2,000 | 4,000 | 3,313 µs | 3,548 µs | 1,094 µs | 0.330 |
| 2,000 | 10,000 | 3,331 µs | 3,468 µs | 1,656 µs | 0.504 |
| 200 | 5 | 495 µs | 68.0 µs | 68.0 µs | 0.137 |
| 200 | 100 | 494 µs | 85.4 µs | 85.4 µs | 0.173 |
| 200 | 200 | 497 µs | 95.7 µs | 95.6 µs | 0.193 |
| 200 | 400 | 495 µs | 128 µs | 127 µs | 0.257 |
| 200 | 1,000 | 496 µs | 263 µs | 271 µs | 0.547 |
| 200 | 2,000 | 498 µs | 668 µs | 505 µs | 1.011 |

**Not refuted for the skip itself.** With no `CAP` the walk is faster at 1,500 values on 2,000 pages, inside the hypothesis' own line: that is
S4's default bound, chosen there, 1.04 to 1.12 of the walk past it and 1.34 on the small relation. p99s are in `skip.txt`.

## H1 - the answers

No wrong answer stands at `524facce4`. The close's review found one at `85e9d889c`: a heap read under an `OFFSET` with no `LIMIT`
skipped other rows by `CAP` or `SKIP` than by the walk; it is refused as unmet now, with cells that fail without the fix. The review compared
103,115 statements with the walk otherwise and none differed. S0's probe on `new`: every group's replies equal, every row S0 kept unchanged.

## C01 to C04

The archive's scenarios cut to size, 10 s measured, 6 rounds of three arms, means. `p` is the one-sided permutation of the
rounds for `new` being worse than the base pair. The rule: a loss at p under 0.05 for throughput, under 0.01 for a p50 or p99.

| scenario | measure | `base` | `base2` | `new` | difference | p |
|---|---|---|---|---|---|---|
| C01 | throughput | 13,249 tps | 13,242 tps | 13,140 tps | -0.8 % | 0.18 |
| C01 | New-Order p50 / p99 | 1,438 / 8,273 µs | 1,423 / 8,533 µs | 1,443 / 8,301 µs | +0.9 / -1.2 % | 0.17 / 0.63 |
| C01 | Payment p50 / p99 | 632 / 2,528 µs | 632 / 2,522 µs | 639 / 2,560 µs | +1.0 / +1.4 % | 0.19 / 0.28 |
| C01 | Order-Status p50 / p99 | 801 / 3,693 µs | 795 / 3,609 µs | 801 / 3,616 µs | +0.4 / -1.0 % | 0.17 / 0.54 |
| C01 | Stock-Level p50 / p99 | 708 / 2,184 µs | 707 / 2,270 µs | 712 / 2,208 µs | +0.7 / -0.9 % | 0.22 / 0.56 |
| C01 | server CPU | 213 µs/op | 214 µs/op | 215 µs/op | +0.9 % | 0.040 |
| C02 | throughput | 13,467 tps | 13,435 tps | 13,461 tps | +0.1 % | 0.61 |
| C02 | New-Order p50 / p99 | 1,034 / 4,157 µs | 1,031 / 4,144 µs | 1,038 / 4,202 µs | +0.5 / +1.3 % | 0.11 / 0.039 |
| C02 | Payment p50 / p99 | 967 / 4,692 µs | 972 / 4,760 µs | 963 / 4,749 µs | -0.6 / +0.5 % | 0.86 / 0.33 |
| C02 | Order-Status p50 / p99 | 405 / 1,322 µs | 405 / 1,307 µs | 408 / 1,344 µs | +0.7 / +2.2 % | 0.17 / 0.12 |
| C02 | Stock-Level p50 / p99 | 427 / 1,096 µs | 424 / 1,098 µs | 427 / 1,151 µs | +0.3 / **+5.0 %** | 0.33 / **0.004** |
| C02 | server CPU | 222 µs/op | 223 µs/op | 223 µs/op | +0.2 % | 0.42 |
| C03 | throughput | 2,202 tps | 1,702 tps | 1,758 tps | -9.9 % | 0.34 |
| C03 | New-Order p50 / p99 | 4.72 / 149 ms | 4.25 / 237 ms | 4.69 / 206 ms | +4.5 / +6.3 % | 0.33 / 0.40 |
| C03 | Payment p50 / p99 | 0.99 / 26.9 ms | 0.97 / 37.3 ms | 1.02 / 36.6 ms | +4.0 / +14.3 % | 0.33 / 0.30 |
| C03 | Order-Status p50 / p99 | 3.66 / 53.3 ms | 2.93 / 66.4 ms | 3.44 / 55.0 ms | +4.5 / -8.1 % | 0.38 / 0.65 |
| C03 | Stock-Level p50 / p99 | 1.05 / 22.4 ms | 0.99 / 35.2 ms | 1.06 / 31.3 ms | +3.4 / +8.7 % | 0.33 / 0.37 |
| C03 | server CPU | 373 µs/op | 423 µs/op | 405 µs/op | +1.6 % | 0.42 |
| C04 | throughput | 3,173 tps | 3,221 tps | 3,200 tps | +0.1 % | 0.52 |
| C04 | New-Order p50 / p99 | 386 / 1,999 µs | 384 / 1,802 µs | 385 / 1,909 µs | -0.1 / +0.5 % | 0.53 / 0.47 |
| C04 | Payment p50 / p99 | 74.5 / 1,197 µs | 74.5 / 1,159 µs | 74.0 / 1,153 µs | -0.7 / -2.1 % | 0.85 / 0.76 |
| C04 | Order-Status p50 / p99 | 114 / 1,103 µs | 116 / 977 µs | 117 / 1,073 µs | +2.0 / +3.2 % | 0.45 / 0.36 |
| C04 | Stock-Level p50 / p99 | 154 / 411 µs | 153 / 382 µs | 152 / 412 µs | -0.9 / +4.0 % | 0.94 / 0.15 |
| C04 | server CPU | 188 µs/op | 187 µs/op | 188 µs/op | +0.6 % | 0.057 |

C02 again, 9 rounds, one question asked, that p99, a loss at p under 0.05:

| measure | `base` | `base2` | `new` | difference | p |
|---|---|---|---|---|---|
| Stock-Level p99 | 1,114 µs | 1,101 µs | 1,101 µs | -0.6 % | 0.67 |
| throughput | 13,411 tps | 13,382 tps | 13,413 tps | +0.1 % | 0.60 |

**Not confirmed.** **C03 reads the drive and little else**: its rounds run from 901 to 4,010 tps, so its -9.9 % says nothing and a loss of that
size would not show. No transaction failed in the sampled rounds. Delivery, a deferred queue, is in the raw files and not judged.

## Waits (last run of each cell)

ASH at 100 ms and `sys.wait_stats` deltas, seconds over all sessions.

| cell | `base` | `new` |
|---|---|---|
| C01 | commit flush 41.2 s, run queue 40.3 s, CPU 30.3 s, page read 17.0 s, lock wait 11.4 s | 40.5 s, 38.4 s, 29.9 s, 19.7 s, 11.0 s |
| C02 | lock wait 114.7 s, commit flush 29.7 s, CPU 28.7 s, run queue 16.4 s | 113.8 s, 29.6 s, 28.8 s, 15.9 s |
| C03 | run queue 54.6 s, page read 41.3 s, lock wait 20.8 s, commit flush 13.1 s | 41.3 s, 48.8 s, 17.5 s, 13.1 s |
| C04 | CPU 4.6 s, page read 2.7 s, var-heap read 2.3 s, commit flush 1.2 s | 4.3 s, 3.2 s, 2.5 s, 1.2 s |

The cells of H2 to H6 run one session with nothing beside it, and their waits were not collected.

## What was cut, and the budget

- **Cut**: the archive's own durations and sizes, a log on a real device, a sanitizer build, a heap in the timed cells, `s1` in the repeat,
  a scenario in which any of the four changes serves a statement: C01 to C04 have none.
- **The stage is over its 25 minutes**: 60 were measured. The runs as planned took 42; the two repeats their rules asked for
  took 18. They were not cut because an unanswered miss would have been reported as a pass. Two suites and two release builds stand beside them.
