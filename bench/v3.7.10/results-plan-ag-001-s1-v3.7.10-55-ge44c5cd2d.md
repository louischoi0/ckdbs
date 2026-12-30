# PLAN-AG-001-S1 - an index step that stops when it has what it needs

**`LIMIT 10` on a value 40,107 rows hold goes from 2,215 to 22.6 µs, and an
`EXISTS` over 2,000 inner rows an outer row from 10.0 ms to 0.12.** Where the
change saves nothing, H3's two named cells hold: an `EXISTS` with one inner row
reads -1.4 % at p50, and a `LIMIT` no row satisfies -1.3 to -19.7 %. **One cell is
unsettled**: an `EXISTS` over half a key that no row passes reads +1.4 % at the
median, and +14 to +15 % in one server load of five.

Stage S1 of
`instructions/v3.7.0/workorder-plan-ag-001-an-index-step-reads-what-it-needs.md`;
`H2`, `H3`, `S5` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, 23:22:39 to 23:24:16 UTC |
| Branch, commit | `wf-plan-ag-001` at `e44c5cd2d` (`v3.7.10-55-ge44c5cd2d`). The stage's last source commit, `77151b361`, differs from it under `src/` and `include/` in comments only |
| Binaries | Release: old, the engine at `dddffbe85` (`v3.7.10-51-gdddffbe85`), sha256 `14df6a7125df...`; new, `11312c372237...` |
| Method | **`DEV-ASIS`** (CLA's proposal, adopted under auto gate). No cell reads or writes the device: the relations are in memory, and no write runs while a cell is timed |
| Host | ukjin workstation; the server on CPU 2, the client on CPU 4; the two servers are up together and the one not being read is stopped (`SIGSTOP`) |
| Lock | `mlock measure`; no wait. Load average 1.26 at the start |
| Configuration | `cores = 1`, `durability = relaxed`, one session |
| Data | `t` of 200,000 rows, S0's probe's (`archive/plan-ag-001-s0/index_step_probe.py`) |
| Shape | 5 loads (both servers started and loaded anew) of 3 interleaved pairs, a block of at least 0.1 s a side |
| Baseline | the engine before the stage. `db-perf-archive` holds no case of these statements; PostgreSQL was not run |
| Raw | `archive/plan-ag-001-s1/`: `stream_ab.py`, `final2.txt` (this table), and the runs named below |

## The cells

Client time in µs, median over the 15 pairs. The change is the median of the
pairs' changes, its range in brackets. Every reply was equal between the two.

| cell | old, p50 (p99) | new, p50 (p99) | p50 change | p99 change |
|---|---|---|---|---|
| LIMIT 10 of 40,107 | 2,214.6 (2,407.4) µs | 22.6 (24.1) µs | -99.0 % (-99.0 to -99.0) | -99.0 % (-99.0 to -99.0) |
| LIMIT 10, no row passes | 8,419.0 (8,569.8) µs | 6,677.3 (6,850.7) µs | -19.7 % (-36.9 to -9.2) | -19.4 % (-36.9 to -5.4) |
| LIMIT 1, 1 entry | 17.7 (19.1) µs | 18.1 (19.5) µs | +2.3 % (+1.7 to +2.9) | +2.3 % (+0.8 to +5.5) |
| LIMIT 1, 30 entries | 18.9 (20.3) µs | 18.2 (19.5) µs | -3.9 % (-4.5 to -3.2) | -3.9 % (-4.9 to -2.7) |
| LIMIT 1, 300 entries | 29.7 (31.4) µs | 18.3 (19.6) µs | -38.5 % (-38.9 to -38.2) | -37.9 % (-38.8 to -37.2) |
| LIMIT 1, 30 entries, none passes | 22.8 (24.2) µs | 22.4 (23.8) µs | -1.3 % (-5.6 to +0.2) | -1.3 % (-5.7 to +1.9) |
| LIMIT 1, 300 entries, none passes | 71.6 (78.4) µs | 62.0 (67.7) µs | -13.2 % (-26.9 to -2.5) | -12.5 % (-34.1 to -5.2) |
| EXISTS 2000 x 1 | 1,999.4 (2,148.4) µs | 1,978.2 (2,095.2) µs | -1.4 % (-5.0 to +0.8) | -3.4 % (-34.3 to +0.6) |
| EXISTS 2000 x 1, none passes | 1,489.1 (1,678.1) µs | 1,377.7 (1,585.9) µs | -7.4 % (-8.9 to +2.5) | -4.6 % (-10.7 to +7.0) |
| NOT IN 2000 x 1 | 1,584.7 (1,788.9) µs | 1,479.3 (1,699.2) µs | -7.6 % (-10.6 to +0.9) | -4.0 % (-10.4 to +2.8) |
| EXISTS 2000 x 100 | 11,019.2 (11,267.0) µs | 2,321.4 (2,494.6) µs | -78.9 % (-79.9 to -78.6) | -77.9 % (-78.6 to -77.1) |
| EXISTS 2000 x 100, none passes | 59,012.2 (59,012.2) µs | 52,621.6 (52,621.6) µs | -10.9 % (-23.2 to +2.5) | -10.9 % (-23.2 to +2.5) |
| EXISTS 99 x 2000 | 9,996.0 (10,094.3) µs | 118.4 (240.0) µs | -98.8 % (-99.0 to -98.8) | -97.6 % (-98.6 to -97.3) |
| EXISTS 99 x 2000, half a key, a tenth pass | 14,125.8 (14,235.3) µs | 664.7 (861.0) µs | -95.3 % (-96.0 to -95.0) | -94.3 % (-95.5 to -93.2) |
| EXISTS 99 x 2000, half a key, none passes | 56,416.0 (56,416.0) µs | 57,523.5 (57,523.5) µs | +1.4 % (-14.6 to +15.3) | +1.4 % (-14.6 to +15.3) |

`a x b` is `a` outer rows with `b` inner entries each. "Half a key" is a join on the
first column of a two-column index. A slow cell's block holds two statements, so
its p99 is its slower one and is no percentile.

- **What is read falls to what is needed**: `LIMIT 10` reads 10 entries where it
  read 40,107.
- **Most cells where no row passes gain too**, 7 to 20 % at the median; the
  30-entry `LIMIT 1` (-1.3 %) and the half key (+1.4 %) do not. A run over an index
  pinned whole does without the collection's hash set and sort, which is read as
  the reason `[assumed]`; no profile was taken.
- **`LIMIT 1` over one entry loses 0.4 µs, +2.3 %**, in all 15 pairs. It is under
  H3's 5 %.

## The unsettled cell

`EXISTS`, 99 outer rows over 2,000 entries of half a key, none passing. By load:

| load | old p50, µs | new p50, µs | change, three pairs |
|---|---|---|---|
| 1 | 63,252 to 67,166 | 57,304 to 57,381 | -14.6, -9.3, -9.7 % |
| 2 | 56,020 to 56,678 | 64,550 to 64,730 | +15.1, +14.2, +15.3 % |
| 3 | 56,151 to 56,416 | 57,030 to 57,347 | +1.4, +2.1, +1.1 % |
| 4 | 57,990 to 58,392 | 57,419 to 57,594 | -1.5, -0.9, -1.0 % |
| 5 | 55,920 to 56,080 | 57,701 to 58,141 | +3.7, +4.0, +2.9 % |

Each side has one load of five 12 to 19 % slow and is steady within a load, so the
spread is read as the process's, not the statement's `[assumed]`; the same binary
against itself (`diag-aa.txt`) read one load in six 9 to 11 % apart. **Load 2 taken
alone breaks H3's bar**, and is not set aside: loads 3 and 5 leave a loss of 1 to 4 %
possible. S5 repeats the cell with longer blocks and more loads.

## What was changed on a reading

- The first form lost 9 to 15 % where no row passes (output not kept in the tree).
  One kept key in place of a hash set, and rows collected without a copy, removed
  that.
- **How many passes the unsettled cell should take was not settled by measuring.**
  Its medians read +4.0 % in steps (`diag-steps.txt`), +2.3 % with the second pass
  whole (`diag-whole.txt`) and +3.1 % in three passes (`diag-three.txt`), each inside
  the spread above. Three passes are CLA's choice by reading: more would read the
  relation's pages once a pass, fewer would collect a run whose ninth row passes.
- One-row `EXISTS` read +5 to +6 % (`final.txt`) until the descent's own leaf hold
  was kept for the first read (`held1.txt`).

## Not measured, and cut

- **The overhead on C01 to C04**: measured at the milestone's close (S5).
- **H2's own cell** (`st = 1` against `st = 3`), S5.
- **Pages not in memory**, where a sub-chain over half a key reads the relation in up
  to three orders: S5, on a small pool.
- p0 is in the raw file; p25, server CPU and waits were not collected. One session on
  one core has no row lock and no commit to wait for.
- The stage's time: this run took 1 min 37 s. The earlier runs and the builds
  were not totalled.
