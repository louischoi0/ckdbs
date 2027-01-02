# PLAN-AG-001-S4 - `SKIP` against the walk, by how many values the leading column holds

**For a window of 100 rows, `SKIP` allowed to run on beats the walk at every count of
values read on 2,000 pages: 0.02 of it at 5 values, 0.17 at 1,000, 0.22 at 2,000 and
0.50 at 10,000.** H6's line, the relation's pages, is not where they cross: on 200
pages that is near 2,000 values, ten a page. **With no `CAP`, a step that passes the
default 1,024 values costs 1.05 to 1.11 of the walk on 2,000 pages and 1.34 on 200**;
1,024 is kept (Q9). A statement without `SKIP` reads 0.999 to 1.019 of S3's engine at
the medians, which these cells do not tell from none.

Stage S4 of
`instructions/v3.7.0/workorder-plan-ag-001-an-index-step-reads-what-it-needs.md`;
`H4`, `H6`, `Q9`, `S5` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-31, 03:14:06 to 03:17:56 UTC (run 2, the figures below); run 1 02:58:59 to 03:01:20; run 3 ended 03:20:14 |
| Branch, commit | `wf-plan-ag-001` at `dc9e1f033` (`v3.7.10-73-gdc9e1f033`); run 2's binary was built from that source just before its commit. Run 1 is `9fe0003c6` |
| Binaries | Release: S4's, sha256 `96b8edfef136...` (run 1 `84abc30431db...`); S3's engine, `93e78b44a`, `9b440ab0ff5a...` |
| Method | **`DEV-ASIS`** (CLA's proposal, adopted under auto gate). The relations are in memory |
| Host | ukjin workstation; the server on CPU 2, the client on CPU 4; the server not being read is stopped (`SIGSTOP`) |
| Lock | every run under `mlock measure`, which did not wait. Load average 2.44 at run 2's start; a review of the stage was on the host during run 1 and had ended before run 2 |
| Configuration | `cores = 1`, `durability = relaxed`, one session |
| Data | `b`, 200,000 rows on about 2,000 pages, and `s`, 20,000 on about 200; columns of 5 to 10,000 random values, `ts` 1 to n shuffled; one index `(v<n>, ts)` at a time |
| Shape | 5 loads (3 in run 1; both servers started and loaded anew) of 5 rounds, 0.12 s a cell, the order of the cells reversed every other round |
| Baseline | the walk, in the same binary. `db-perf-archive` holds no case of these statements; PostgreSQL was not run |
| Raw | `archive/plan-ag-001-s4/`: `skip_cost.py`, `skip1.txt`, `skip2.txt`, `skip3.txt` |

## The cells

`SELECT id, ts FROM <t> WHERE ts BETWEEN 5000 AND 5099`, 100 rows. Client time in µs,
run 2's median over the loads, p50 (p99); the ratio to the walk is inside a load, its
median and range. "List" is the statement with every value of the column written in an
`IN`. Bold: the default bound was passed and the step walked.

| table | values | walk | `SKIP` | of the walk | `SKIP CAP 1000000` | of the walk | list, of the walk |
|---|---|---|---|---|---|---|---|
| `b` | 5 | 3,283.8 (3,655.8) | 71.4 (77.2) | 0.022 (0.022-0.023) | 71.5 (76.9) | 0.022 | 0.022 |
| | 100 | 3,283.3 (3,647.6) | 98.4 (124.9) | 0.030 (0.030-0.031) | 98.9 (108.8) | 0.030 | 0.037 |
| | 500 | 3,278.6 (3,660.3) | 337.0 (452.4) | 0.102 (0.080-0.110) | 269.1 (437.2) | 0.083 | 0.145 |
| | 1,000 | 3,296.7 (3,641.7) | 560.1 (756.5) | 0.169 (0.163-0.178) | 553.3 (693.0) | 0.169 | 0.243 |
| | 1,500 | 3,289.8 (3,509.2) | 3,658.4 (4,019.0) | **1.106** (1.088-1.125) | 633.6 (788.2) | 0.193 | 0.501 |
| | 2,000 | 3,284.6 (3,628.9) | 3,625.6 (4,125.0) | **1.105** (1.093-1.117) | 705.9 (912.3) | 0.215 | 0.601 |
| | 4,000 | 3,283.6 (3,587.4) | 3,516.6 (3,886.5) | **1.069** (1.064-1.071) | 1,081.4 (1,297.0) | 0.327 | - |
| | 10,000 | 3,304.8 (3,658.2) | 3,457.9 (3,788.8) | **1.046** (1.031-1.055) | 1,677.7 (1,946.1) | 0.502 | - |
| `s` | 5 | 494.7 (670.4) | 68.4 (74.4) | 0.138 (0.138-0.141) | 68.5 (74.3) | 0.138 | 0.141 |
| | 50 | 494.3 (661.8) | 78.5 (91.3) | 0.159 (0.158-0.163) | 79.0 (88.4) | 0.160 | 0.182 |
| | 100 | 494.3 (666.8) | 88.3 (103.1) | 0.179 (0.175-0.186) | 87.4 (102.0) | 0.178 | 0.228 |
| | 200 | 494.0 (649.3) | 104.3 (126.8) | 0.211 (0.198-0.220) | 104.3 (126.4) | 0.211 | 0.330 |
| | 400 | 493.6 (658.1) | 128.9 (250.8) | 0.262 (0.258-0.266) | 128.7 (248.0) | 0.262 | 0.756 |
| | 1,000 | 494.8 (657.1) | 263.5 (422.2) | 0.533 (0.515-0.673) | 268.9 (422.5) | 0.543 | 1.408 |
| | 2,000 | 494.7 (672.5) | 662.7 (858.1) | **1.340** (1.333-1.375) | 511.1 (678.7) | 1.023 (1.000-1.092) | 3.649 |

Run 1's cells agree. Every reply inside a group was equal.

**The statements without `SKIP`**, S4's engine against S3's:

| cell | S3's p50 (p99) | S4's p50 (p99) | ratio, median and range |
|---|---|---|---|
| 40,000 entries, one kept in ten | 11,098.3 (13,695.1) | 11,264.4 (14,639.1) | 1.012 (0.903-1.140) |
| 2,000 entries, all kept | 1,450.4 (1,609.8) | 1,469.3 (1,644.4) | 1.019 (0.981-1.060) |
| a test drops 40,000 entries | 342.7 (419.6) | 342.8 (418.4) | 0.999 (0.987-1.196) |
| a list of 50 values, 100 rows | 94.4 (108.5) | 94.5 (102.6) | 1.002 (0.953-1.043) |

**Run 1 read the third cell at 1.116 (1.100-1.440)**, a regression: the code that
collects one entry had been taken out of the loop for `SKIP` to share, and an entry the
test drops went through it. The test now stands before the call. Run 3 forced the call
inline as well: 1.002 to 1.121 of the version with the call, so that was dropped.

## What it says

- **Past about one value a leaf, `SKIP` is a read of the index's leaves.** `ANALYZE`
  reads 1,049 pages at 1,000 values, 1,094 at 2,000 and 1,151 at 10,000: a value whose
  seek ends in the leaf in hand is found there. S0's estimate counted a descent a value
  and put the line near 1,600.
- **What grows past there is the work inside a leaf**, about 0.12 µs a value from 2,000
  to 10,000.
- **The default bound gives up statements that would win.** On 2,000 pages 1,500 values
  cost 3.7 ms with no `CAP` and 0.6 with one: read by H6's words, a cell on `SKIP`'s
  side of the line where the walk is faster, by the bound and not by the skip. A holder
  that knows the column writes a `CAP`; `cap_declined` beside `skip_values=1024` is how
  it is seen.
- **It is kept at 1,024 for the small relation**, where a passed bound already costs a
  third of the walk. The whole skip of 2,000 values costs what the walk does there, so a
  default of that size, passed, would about double the statement.
- `SKIP` beats the list of every value from 50 values up and is level with it at 5.

## Limits

One window of 100 rows: a wider one adds a row's lookup each, as any index step pays,
and moves every line toward the walk. One row width, about 100 rows a page. One session
on warm pages, no concurrency: throughput under load, waits and server CPU were not
read, and neither were cold pages. A slow cell holds about 50 to 400 samples a load, so
its p99 is the load's worst one to four.

**The cells without `SKIP` do not resolve 2 %.** The two servers of one load differ by up
to 14 % either way in the first of them, its cause not read; three of the five loads
read S4 1 to 2 % slower on the kept entries. S5 repeats H4's cells with more loads.
Overhead on C01 to C04 is not measured; it is measured at the milestone's close.
