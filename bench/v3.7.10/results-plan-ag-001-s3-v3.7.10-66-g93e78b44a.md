# PLAN-AG-001-S3 - what a `CAP` costs where it is passed

**A bound of 5 % of the rows, passed, costs 1.04 to 1.09 times the walk it falls
to** (H5's bar: 1.25), and 1.08 where a test drops the first nine tenths of the
index's run, which the bound does not count and the step still reads. **It saves a
quarter of the statement that wants every row of a common value**: 13.4 ms by the
index, 10.4 under `CAP 5000`. A statement without a bound reads as in S2.

Stage S3 of
`instructions/v3.7.0/workorder-plan-ag-001-an-index-step-reads-what-it-needs.md`;
`H5`, `S5` are that order's. S5 repeats H5.

## Stamp

| | |
|---|---|
| Date | 2026-12-31, 01:49:54 to 01:52:01 UTC (run 1) and 01:52:09 to 01:54:25 (run 2) |
| Branch, commit | `wf-plan-ag-001` at `93e78b44a` (`v3.7.10-66-g93e78b44a`) |
| Binaries | Release: new, sha256 `9b440ab0ff5a...`; S2's engine, `a299e0db6`, `7ce06de20c6e...` |
| Method | **`DEV-ASIS`** (CLA's proposal, adopted under auto gate). The relation is in memory |
| Host | ukjin workstation; the server on CPU 2, the client on CPU 4; the server not being read is stopped (`SIGSTOP`) |
| Lock | both runs under `mlock measure`, which did not wait. Load average 3.12 and 1.47 at the starts; a review of the stage was running on the host, its builds held off by the lock and its other work not |
| Configuration | `cores = 1`, `durability = relaxed`, one session |
| Data | `t` of 200,000 rows on 2,000 pages, S0's probe's (`archive/plan-ag-001-s0/index_step_probe.py`) |
| Shape | 5 loads (both servers started and loaded anew) of 5 rounds, 0.15 s a cell, the order of the cells reversed every other round |
| Baseline | the walk, in the same binary. `db-perf-archive` holds no case of these statements; PostgreSQL was not run |
| Raw | `archive/plan-ag-001-s3/`: `cap_cost.py`, `cap1.txt`, `cap2.txt` |

## The cells

Client time in µs, the median over run 1's loads; "of the walk" is the ratio inside
a load, its median and range. The third group is run 2's: run 1 kept its rows at the
head of the index's run, where the bound is met at once.

| group | cell | p50 (p99) | of the walk |
|---|---|---|---|
| 40,107 entries, every row wanted | index | 13,352.6 (17,987.0) | 1.317 (1.309-1.445) |
| | walk | 10,141.5 (14,650.2) | 1 |
| | `CAP 100` | 10,158.2 (14,795.7) | 1.001 (1.000-1.004) |
| | `CAP 1000` | 10,181.5 (14,722.3) | 1.004 (1.002-1.006) |
| | `CAP 5000` | 10,399.1 (15,021.2) | 1.026 (1.023-1.027) |
| | `CAP 10000`, 5 % of the rows | 10,561.8 (15,023.0) | **1.041** (1.037-1.045) |
| | `CAP 1000000`, not passed | 13,393.1 (17,901.4) | 1.321 (1.315-1.420) |
| 1,983 entries | index | 1,407.5 (1,591.3) | 0.462 (0.450-0.489) |
| | walk | 3,049.3 (3,284.9) | 1 |
| | `CAP 1000` | 3,132.0 (3,319.9) | 1.025 (1.019-1.032) |
| | `CAP 1000000`, not passed | 1,435.0 (1,599.9) | 0.469 (0.464-0.490) |
| 40,107 entries, a test drops the first nine tenths | index | 2,670.0 (3,165.2) | 0.695 (0.627-0.721) |
| | walk | 3,701.8 (4,671.0) | 1 |
| | `CAP 1000`, 37,069 entries read | 4,003.5 (7,212.5) | **1.081** (1.079-1.206) |
| | `CAP 1000000`, not passed | 2,682.6 (2,990.3) | 0.694 (0.630-0.725) |
| a list of 9 values, 17,892 entries | index | 6,524.0 (8,827.1) | 0.445 (0.443-0.473) |
| | walk | 14,671.7 (16,202.8) | 1 |
| | `CAP 10000`, 5 % of the rows | 15,983.9 (16,442.2) | **1.090** (1.085-1.093) |
| | `CAP 1000000`, not passed | 6,520.7 (8,693.9) | 0.444 (0.442-0.477) |

Run 2's other cells agree: 1.038 and 1.091 at 5 % of the rows. Every reply was equal.

**The statement without a bound**, the new binary against S2's: 0.984 to 0.998 at the
medians of run 1 and 0.989 to 1.008 of run 2, single loads from 0.907 to 1.076.

## What it says

- **A bound costs what was collected before it was passed**: about 0.042 µs an entry
  (10,561.8 less 10,141.5 over 10,001).
- **The bound does not cap the entries read.** Where the kept entries stand at the end
  of a long run, `CAP 1000` read 37,069. It cost 0.3 ms here, and grows with the run.
- **A bound set too low is the dear error.** On 1,983 entries, `CAP 1000` more than
  doubles the statement, 1.4 to 3.1 ms, where the walk it falls to costs that. A
  `cap_declined` beside a high `calls` is how it is seen.
- The two arms cross between 1,983 and 40,107 rows of 200,000; PLAN-AE-001-S1 read 3.5
  to 6.3 % of a relation.

## Limits

One session on warm pages, one relation, no concurrency: throughput under load, waits
and server CPU were not read, and neither were cold pages, where a descent costs more
and the walk's pages are read ahead. A cell holds 24 to 544 samples a load, so a p99
is its load's worst one to five. **Loads 2 and 3 of run 2 were disturbed**: that
group's walk read 5,868 and 6,353 µs at p50 in them against 3,693 to 3,702 in the
others, and the p99 of 7,212.5 is a median over them too; the undisturbed loads read
4,195 and 4,322, and one 7,213. Overhead on C01 to C04 is not measured; it is measured
at the milestone's close.

The stage's later commits change what a statement is refused for and what a clause
inherits from a stored plan, not the capped step; these cells were not run again.
