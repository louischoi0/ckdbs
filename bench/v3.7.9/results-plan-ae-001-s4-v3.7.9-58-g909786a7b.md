# PLAN-AE-001-S4 - the `LIMIT` loss without a statistic: an index walk that stops, against the two arms of today

**The largest losses S1 found need no column statistic.** `WHERE c = v ORDER BY id LIMIT
10`, which the engine already answers by walking the index in entry order and stopping,
read 14 to 20 µs at every one of 55 cells: any share from 0.01 to 95 %, 10,000 to
1,000,000 rows, scattered, clustered, a heap. The plain `LIMIT 10` the engine runs today
took up to 40,956 µs on the same cells. The ordered walk is better than it by the 15 % bar
at 38 of 55 cells and worse at none.

**Without a `LIMIT` the loss stands**, at a value that matches many rows: the fewest at which
S1's walk beat the index by the bar were 1,000 of 10,000, and 6,680 of 100,000.

Stage S4 of
`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md`, whose §7 holds
the verdict this file feeds. S1 asked for the timing.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, 11:30:23 to 11:32:05 UTC |
| Branch, commit | `wf-plan-ae-001` at `909786a7b` (`v3.7.9-58-g909786a7b`), the driver uncommitted, sha256 `c9535330...`, committed unchanged with this file; no engine source differs from `f878c3287` |
| Binary | S1's: a Release build of `f878c3287`, run from a copy, sha256 `5562b968a081...` |
| Method | **`DEV-ASIS`**, on the terms adopted for S1 (Q4): reads in memory, 0 device bytes read in every timed block |
| Host | ukjin workstation, Core Ultra 7 270K Plus; server's reactor on CPU 2, client on CPU 4; data on `/dev/mapper/fedora-root`, xfs |
| Lock | `mlock measure`; it waited for nothing. The smoke check ran under `mlock build` |
| Load before a relation | 0.55 at the start, 1.42 at the end, its own |
| Configuration | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, the rest default |
| Time | 102 s of measurement and 11 s of smoke check, of the stage's 25 minutes |
| Baseline | the plain statement, in the same run; its p50s agree with S1's (4,754 µs for `st = 1` at 100,000 rows in both). PostgreSQL was not run |
| Raw | `bench/v3.7.9/archive/plan-ae-001-s4/`: `s4.json` (every block), `report.out` (every cell's p0, p25, p50, p95, p99, throughput, server CPU and ratios), `extra.py` and `extra.out` (the counts below) |

## What was run

`tools/plan_ae_001_s4.py`, over S1's functions: S0's data, a fresh server, load and
placement each of three rounds, the arms in adjacent blocks with their order rotated.
Five relations of S1's (`n10k`, `n100k`, `clustered`, `heap`, `n1m`), eleven values each.

| arm | statement | what runs |
|---|---|---|
| `plain` | `WHERE c = v LIMIT 10` | the index probe, every entry collected first: today |
| `scan` | the same, `PLAN STRICT (ACCESS t SCAN)` | the walk, stopped at ten rows |
| `ordered` | `WHERE c = v ORDER BY id LIMIT 10`, no clause | the index in entry order, stopped at ten rows (`docs/spec/index.md` IX8c, IX9's last rule) |
| `ordered-scan` | the same, `PLAN STRICT (ACCESS t SCAN)` | the walk; on a heap, with a sort |

- **Replies (R6).** `ordered` and `ordered-scan` returned exactly the data's first ten rows
  by id, in order, and `plain` and `scan` ten rows of the value, in every round.
- **The arms' calls differ**: 30 to 3,000 a block, 10 at the least on `n1m`.

## What it reads

p50 in µs; the ratio is plain over ordered, a round each.

| relation | value | share | plain | scan | ordered | plain / ordered |
|---|---|---|---|---|---|---|
| `n1m` | `st = 1` | 95 % | 40,956 | 16 | **20** | 1,960, 2,140, 2,090 |
| `n1m` | `st = 3` | 1 % | 629 | 29 | **17** | 29.5, 37.0, 36.2 |
| `n1m` | `ld = 3` | 0.1 % | 58 | 103 | **19** | 3.01, 3.19, 3.16 |
| `n1m` | `ld = 1` | 0.01 % | 20 | 1,084 | **18** | 1.06, 1.09, 1.09 |
| `n100k` | `st = 1` | 95 % | 4,754 | 16 | **19** | 246, 231, 250 |
| `n100k` | `un = 50`, the control | 1 % | 59 | 24 | **19** | 3.37, 2.84, 3.08 |
| `n100k` | `zp = 1000` | 0.013 % | **16** | 940 | 17 | 0.97, 0.97, 0.96 |
| `clustered` | `st = 2` | 4 % | 165 | 1,177 | **18** | 9.01, 9.20, 8.82 |
| `clustered` | `st = 3` | 1 % | 52 | 1,230 | **19** | 2.75, 2.80, 2.74 |
| `heap` | `st = 1` | 95 % | 8,315 | 15 | **18** | 474, 476, 401 |
| `heap` | `st = 3` | 1 % | 88 | 30 | **18** | 5.41, 4.85, 4.95 |

- **Against today**: better by the bar at 38 of 55 cells, p99 and throughput agreeing in
  every round at all 38, and at most 4 % (0.6 µs) slower at the rest.
- **Against a perfect choice between today's two arms** - what an exact statistic could buy
  at most - it is at worst 1.24 times, 3.8 µs, where the first rows the walk meets match
  (pooled; 1.30 in the worst round). Against the walk alone it is better at 33 cells, worse by the bar at 5.
- **Clustered data stops being a case.** `st = 2` and `st = 3`, which the exact count sends to
  an arm 7 and 23 times slower than today's (S1, S3), run 9 and 2.8 times faster than today.
- **Why**: at most 247 entries were read at any cell, the matching entries of the leaves the
  walk entered, and ten rows examined. The plain statement read 950,000 for `st = 1` on `n1m`.
- **On a heap the order must come from the index**: `ordered-scan` sorts there, 1,247 to
  4,610 µs.

## Where stopping early does not help

Without a `LIMIT` every matching row is returned, so nothing can stop early and the arm is
the whole question. From S1's cells (`extra.out`), the fewest rows matched at which the walk
wins by the bar:

| relation | rows matched | index | scan |
|---|---|---|---|
| `n10k` | 1,000 rows | 365 µs | 203 µs |
| `n100k` | 6,680 rows | 2,127 µs | 1,696 µs |
| `clustered`, `heap`, `wide`, `pool` | 10,000 rows | 2,342 to 4,628 µs | 1,830 to 3,310 µs |
| `n1m-top` | 66,796 rows | 25,028 µs | 17,185 µs |

**A one-relation statement that loses here matches 1,000 rows or more**, on what was read.
S1's statement returns every match; an aggregate, a second conjunct or a sort on another
column may return few, and was not read. A join is the exception: S2's rare value, 134 rows of
1,000,000, loses 11 times.

**Two remedies remain, both unbuilt**: a column's frequency behind a plan that reads the value,
and `PLAN-AG-001`'s change C, `CAP n`, which gives the index up past `n` entries and walks. At
S1's 0.050 µs an entry, 4 % of 100,000 rows collected and dropped would add about 0.2 ms to
`st = 1`'s walk of 6.8 ms, against 25.2 ms today `[design]`, unmeasured. `CAP` needs the
relation's row count and no column statistic.

## Waits (last run)

The third round, `ash_interval_ms = 100`, every timed block together: 12.9 s
`cpu.on_cpu`, 0.05 s run queue, no page read, no checkpoint I/O; 86 session samples, all
`cpu.on_cpu`. As in S1, a wrong arm in memory is lost CPU.

## What it says about the engine `[design]`

- **Recommendation: let a plain `LIMIT` take the same walk.** It is change A of
  `PLAN-AG-001` (written 2026-12-30, on `origin/dev` at `84c967649`, not opened), whose H2
  asks that `st = 1 LIMIT 10` read within twice `st = 3 LIMIT 10`: the ordered spelling reads
  19.5 against 17.2 µs at 100,000 rows.
  Basis: the table above; without `ORDER BY` the emission order is no contract
  (`parser-v2.md` I11), and the plain probe already resolves in tuple key order (IX8a).
  Trade-off: up to 0.6 µs at a rare value, and the walk refuses a unique index, a range, a
  key set and a prefix pinned in part (KG-343), which keep today's cost. Not built, not
  decided here.
- **Until then a statement can write `ORDER BY id`**, and pays nothing for it by the figures
  above.

## Limits

- One statement shape, `LIMIT 10`, one equality, no other conjunct. A residual that drops
  most rows makes the ordered walk go on; it then reads at most what the plain probe
  collects, a leaf at a time, and that was not timed.
- No `OFFSET`, no join, no saturated block, no pool under pressure, no write beside the reads.
- One host, one session, loopback, in memory. Reading a cell's pages from the drive was cut,
  as in S1.
- `n1m`'s `plain` ran as few as 10 calls a block, so its p99 there is the slowest of 30.
- The columns stand in for an application's (order Q2).
