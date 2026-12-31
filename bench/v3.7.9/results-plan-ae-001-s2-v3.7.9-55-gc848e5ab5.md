# PLAN-AE-001-S2 - a join filtered on a skewed column: the order a fresh server captures, against every order

**H3 holds where the indexes give the orders a choice, and is empty where they do
not.** With an index on the join key and the filter column together (`pair`), the
order captured on priors alone is slower than the best order at 10 of 53 cells,
by 1.2 to 226 times, and at each of the ten the engine's own cost model names the
best order once it is given the true share. With one index a column (`single`) the
captured order is the best of the orders timed at all 53 cells, and 37 of them still lose to
**another way into `t`, which no order reaches**: in the two filtered shapes the
ladder enters `t` by the literal's index and shuts out the join key's, up to 88 times
without a `LIMIT`.

**One capture serves every value, so a true frequency alone does not repair it.**
Where the shape's first run is folded before its order is captured, the first
value fixes the order for all: a rare one first, and the 13.4 % value runs 49 to
53 times slower than it could at 100,000 rows; a hot one first, and the rare value
of another shape runs 136 to 147 times slower.

Stage S2 of
`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md`; `H3`,
`Q1`, `Q4`, `R6` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-29: captures 15:06:17 to 15:09:35 UTC, measurement 15:09:35 to 15:19:00 UTC |
| Branch, commit | `wf-plan-ae-001` at `c848e5ab5` (`v3.7.9-55-gc848e5ab5`), the driver uncommitted (sha256 `0dfde8d1...` in the measurement, the committed one differing by a line of its docstring; the captures ran the version before two orders of the three-relation shape and a lower cut were added, which its capture path does not read); no engine source differs from `f878c3287` |
| Binary | S1's: a Release build of `f878c3287`, run from a copy, sha256 `5562b968a081...` |
| Method | **`DEV-ASIS`** (Q4 for S2, CLA's proposal adopted under auto gate). Reads only; 0 device bytes read in every timed block |
| Host | ukjin workstation, Core Ultra 7 270K Plus; server's reactor on CPU 2, client on CPU 4 (saturated: 4 to 7); data on `/dev/mapper/fedora-root`, xfs |
| Lock | the captures ran under `mlock build` after waiting 50 min, the measurement under `mlock measure` after 8 min |
| Load before a relation | 0.30 to 2.28 before a round (one minute); no compiler or test process at the start |
| Configuration | `cores = 1`, `join_order = fixed` (the default), `durability = relaxed`, `buffer_pool_frames = 65536`, the rest default |
| Client | S1's (`drain`): it counts rows and decodes none; at most 28 % of a call |
| Baseline | none: CY-S0 (`bench/v3.4.12/results-cy-s0-premise-v3.4.12-18-ge0cd5a93.md`) read uniform columns only, on another host, and the perf archive at `0c0af0b` holds no join-order case. PostgreSQL was not run |
| Raw | `bench/v3.7.9/archive/plan-ae-001-s2/`: `s2.json` (every block), `capture.json`, `report.out` (every arm's p0, p25, p50, p95, p99, throughput and server CPU, and each arm's `ANALYZE` steps) |

## What was run

`tools/plan_ae_001_s2.py`; tables by `tools/plan_ae_001_s2_report.py`. `t` holds
`n` rows with S0's skewed columns `st` and `zp` and the control `un`, scattered,
and `cu`, ten rows a customer; `c` holds n / 10 customers in 100 regions; `g` the
100 regions. **The planner's 0.01 is exact for every column but the skewed one**,
so what goes wrong is the skew's.

| shape | statement (`X` is `st`, `zp` or `un`) | orders forced |
|---|---|---|
| `j1` | `t JOIN c ON t.cu = c.id WHERE t.X = v` | `tc`, `ct` |
| `j2` | the same, `AND c.rg = 7` | `tc`, `ct` |
| `j3` | `t JOIN c JOIN g ON c.rg = g.id WHERE t.X = v AND g.nm = 7` | all six |

| design | indexes on `t` |
|---|---|
| `single` | `(cu)`, `(st)`, `(zp)`, `(un)` |
| `pair` | `(cu, st)`, `(cu, zp)`, `(cu, un)`, `(st)`, `(zp)`, `(un)` |

- **Arms**: `none` (the captured order, as the engine runs it); each order by `PLAN
  STRICT (ORDER (...))`, its access left to the engine; `+scan`, the first `t`-first
  order with `t` walked; on `single`, `+cu`, a `c`-first order with `ACCESS t INDEX t_cu`.
- **Sizes**: 100,000 and 10,000 rows of `t`, 24 cells each; 1,000,000 rows, 5 cells.
  Three rounds, each a fresh server, load and placement, the arms' order rotated.
- **Captures**: 128, each a fresh server on a copy of one loaded volume that had
  never run a join: 8 shapes, first on the hottest or the rarest value, two designs,
  two sizes, and asked again **soon** (60 ms: priors published, no posterior) or
  **late** (2.6 s: the steward's 1 s step has folded the first run).
- **Replies (R6)**: every arm returned exactly the generated data's join, in every
  round at 10,000 and 100,000 rows and in the first at 1,000,000 (under a `LIMIT`,
  ten of its rows), and the right count on every call. Each forced order was seen to
  run in `ANALYZE`.
- **The floor**: `none` against its own order forced is 0.89 to 1.02, no round of 318
  past 15 %. The `PLAN` text costs the forced arms 0.8 to 1.9 µs, which shows on calls
  under 30 µs.
- **Not timed**: orders that would touch more than 2,000,000 rows, listed in
  `report.out`. On `single` they are `c`-first orders that read a value's entries once
  a customer (`j2 st=1`, 9.5 million), at 20 cells with the next; on both designs, `t,
  g, c` for the 95 % value. The count ignores a `LIMIT`'s stop, which cut four `LIMIT`
  arms of `single` that might have been quick.
- **Time**: 9.4 min of measurement, 3.3 of captures, 1.7 of a smoke check; with a
  tenth of the 58 minutes of lock waits, about 20 of the stage's 25.

## What is captured

| design | shape | soon, either first value | late, hot first | late, rare first |
|---|---|---|---|---|
| `single` | `j1`, `j2` | `tc` | `tc` | `tc` |
| `single` | `j3` | `gtc` | `gtc` | `gtc`; at 10,000 rows on `zp`, `tcg` |
| `pair` | `j1` | `tc` | **`ct`** | `tc` |
| `pair` | `j2` | `ct` | `ct` | on `st`, `ct`; on `zp`, **`tc`** |
| `pair` | `j3` | `gct` | `gct` | on `st`, `gct`; on `zp`, **`gtc`** (100,000 rows), **`tcg`** (10,000) |
| both | `j1`, `j2` with `LIMIT 10` | as without | as soon | as soon |

- **With no posterior the first value does not matter**: 64 of 64 captures gave the
  same order for hot and rare, since no price reads the literal.
- **With one, it does.** A posterior is the last runs' true count, keyed by the shape
  and not by the value (`docs/spec/plan-stats.md` PS2), so the first value's
  frequency is taken for every value's, and `fixed` then keeps the order.
- Under the `LIMIT` a cut run folds nothing, so late is soon, but for the two cells
  at 10,000 rows whose reply held fewer than ten rows.
- **Which of the two a statement gets is a matter of its timing**: whether its second
  run comes before the steward's next step, up to 1 s.

## What the priors-only order costs

`pair`, p50, three rounds; a cell is listed where the best order beats the captured
one by Q1's 15 % in every round. `single` has none. `pair`'s `j1 st=1 LIMIT
10` neighbour `st=3` (1 %) misses the bar by one round (1.37, 1.03, 1.33).

| cell | share | rows of `t` | captured | best order | captured / best, by round | p99, captured / best |
|---|---|---|---|---|---|---|
| `j1 st=1` | 95 % | 100,000 rows | `tc`, 46,755 µs | `ct`, 35,626 µs | 1.31, 1.32, 1.29 | 47,319 / 36,663 µs |
| `j1 st=1` | 95 % | 10,000 rows | `tc`, 4,321 µs | `ct`, 3,138 µs | 1.43, 1.38, 1.31 | 5,500 / 3,489 µs |
| `j2 zp=1000` | 0.013 % | 1,000,000 rows | `ct`, 840 µs | `tc`, 77 µs | 11.0, 10.7, 11.2 | 937 / 170 µs |
| `j2 zp=1000` | 0.013 % | 100,000 rows | `ct`, 69 µs | `tc`, 23 µs | 3.00, 3.00, 2.97 | 81 / 25 µs |
| `j2 zp=1000` | 0.01 % | 10,000 rows | `ct`, 22 µs | `tc`, 18 µs | 1.22, 1.20, 1.21 | 24 / 20 µs |
| `j3 zp=1000` | 0.013 % | 1,000,000 rows | `gct`, 837 µs | `gtc`, 83 µs | 10.1, 9.9, 10.2 | 970 / 177 µs |
| `j3 zp=1000` | 0.013 % | 100,000 rows | `gct`, 71 µs | `gtc`, 26 µs | 2.73, 2.68, 2.67 | 98 / 28 µs |
| `j3 zp=1000` | 0.01 % | 10,000 rows | `gct`, 25 µs | `tcg`, 20 µs | 1.24, 1.23, 1.25 | 27 / 21 µs |
| `j1 st=1 LIMIT 10` | 95 % | 100,000 rows | `tc`, 4,709 µs | `ct`, 21 µs | 226, 218, 194 | 5,053 / 23 µs |
| `j1 st=1 LIMIT 10` | 95 % | 10,000 rows | `tc`, 472 µs | `ct`, 21 µs | 22.6, 22.1, 22.5 | 571 / 23 µs |

- **A true frequency would have repaired all ten, and broken one.** `EstimateChain`,
  written again for these shapes in the report script, gives the order and the
  `switch=` ratio of all 64 `soon` captures. Given each cell's true share in place of
  0.01, it names the measured best order at the ten, and an order inside the bar at
  105 of the 106 cells. The one it loses is `j1 zp=1` (13.4 %) on `pair` at 100,000
  rows: it leaves `tc`, the best, for `ct`, 1.19 to 1.23 times slower. There the
  literal is right and the model's prices are not.
- **The rare value's loss grows with the relation**, the `c`-first order probing
  n / 1,000 customers whatever the value; the hot value's grows only under the `LIMIT`.
- The `LIMIT` row is S1's finding again: the `t`-first order collects 95,000 entries
  for ten rows.
- Throughput and p99 agree with p50 at every arm of every cell that passes the bar.

## What a captured order costs the other values

`pair`, 100,000 rows: the orders a late capture fixed, priced by the forced arms.

| shape | first value | order kept | then this value | its p50 | best order's p50 | ratio by round |
|---|---|---|---|---|---|---|
| `j2` on `zp` | 0.013 % | `tc` | 13.4 % | 5,910 µs | 115 µs | **49, 53, 52** |
| `j2` on `zp` | 0.013 % | `tc` | 1.34 % | 760 µs | 77 µs | 9.5, 10.0, 10.1 |
| `j3` on `zp` | 0.013 % | `gtc` | 13.4 % | 6,212 µs | 119 µs | **52, 52, 53** |
| `j3` on `zp` | 0.013 % | `gtc` | 1.34 % | 800 µs | 79 µs | 10.3, 10.1, 10.2 |
| `j1` on `zp` | 13.4 % | `ct` | 0.013 % | 3,394 µs | 23 µs | **145, 147, 136** |
| `j1` on `zp` | 13.4 % | `ct` | 13.4 % | 8,548 µs | 7,013 µs | 1.23, 1.21, 1.19 |
| `j1` on `st` | 95 % | `ct` | 1 % | 3,844 µs | 680 µs | 5.7, 5.8, 5.4 |

At 10,000 rows the same captures cost 24, 28 to 29 and 22 times at their worst.

- **The wrong literal's truth costs more than the constant did.** The blind 0.01
  loses 3 times at worst on `j2` and `j3` at this size; the order fixed by the rare
  value's true count loses 50.
- In absolute time the rare value's loss is small (46 µs a call at 100,000 rows) and
  the hot value's is not (5.8 ms).
- `j1` on `zp`: the posterior made the engine leave its best order for the very value
  it had counted. That is the cell above that a true share breaks too.

## Where no order helps: `single`

`j2` at 100,000 rows, p50:

| value | share | captured `tc` | `ct`, the engine's access | `tc`, `t` walked | `ct`, `t_cu` pinned |
|---|---|---|---|---|---|
| `st = 1` | 95 % | 41,200 µs | not timed, 9.5 million entries | 22,203 µs | **521 µs** |
| `st = 3` | 1 % | 610 µs | 23,068 µs | 1,502 µs | **422 µs** |
| `zp = 1` | 13.4 % | 6,285 µs | 284,596 µs | 4,429 µs | **441 µs** |
| `zp = 1000` | 0.013 % | **21 µs** | 386 µs | 1,240 µs | 410 µs |

- **A `c`-first order here reads the literal's whole entry list once a customer.**
  `docs/spec/index.md` §8a gives a literal's index precedence over the join key's at
  equal prefix length, "encoded once"; the step then reads 1,000 entries for each of
  100 customers where the join key's holds 10. The model prices that rightly and never
  picks the order.
- So the captured order is the best **order**, and pinning one index beats it by 1.2
  to 88 times wherever the value matches 1 % or more, in `j2` at every size and in `j3`
  at the two it was read at (no `LIMIT`; with one, `j2 st=1` 174 to 212 times).
  **The uniform control loses too** (`j2 un = 50`, 1.31 to 1.50 times): this is not the
  skew's doing, though the skew sets its size.
- By Q1's bar over every arm, 18 of 24 cells lose on `single` at 100,000 rows, 16 of
  24 at 10,000 and 3 of 5 at 1,000,000, against 6, 5 and 2 on `pair`. In `j1` the
  better arm is `t` walked, S1's crossover, not the join key's index.

Four sessions at once, 100,000 rows, the server's core at least 91 % busy; median QPS:

| cell | `single`: `tc` | `single`: `ct` + `t_cu` | `pair`: `tc` | `pair`: `ct` |
|---|---|---|---|---|
| `j2 st=1` | 24 QPS | 2,560 QPS | 26 QPS | 2,496 QPS |
| `j2 st=3` | 1,976 QPS | 3,301 QPS | 2,103 QPS | 14,469 QPS |
| `j2 zp=1` | 162 QPS | 3,120 QPS | 175 QPS | 9,393 QPS |
| `j2 zp=1000` | 57,946 QPS | 3,312 QPS | 58,944 QPS | 15,683 QPS |

## Waits (last run)

The third round, `ash_interval_ms = 100`, inside the timed single-session blocks,
every arm together; totals are `sys.wait_stats` deltas.

| relation | timed | on CPU | run queue | checkpoint I/O | samples |
|---|---|---|---|---|---|
| `single-100k` | 35.9 s | 33.9 s | 0.09 s | 0.20 s | 222 samples, 63 late |
| `pair-100k` | 17.3 s | 15.6 s | 0.02 s | 0.05 s | 97 samples |
| `single-10k` | 20.5 s | 17.8 s | 0.02 s | 0.24 s | 52 samples, 1 late |
| `pair-10k` | 12.5 s | 9.7 s | 0.02 s | 0 s | 50 samples |
| `single-1m` | 9.1 s | 8.9 s | 0.16 s | 0.32 s | 85 samples, 5 late |
| `pair-1m` | 6.8 s | 6.6 s | 0.19 s | 0.24 s | 57 samples, 2 late |

No page read appears, and no session sample is anything but `cpu.on_cpu`: a wrong
order in memory is lost CPU. `idle.background` (up to 6.5 s a relation) is the
background tasks' parked time and is left out. Not collected: any wait of the
saturated blocks.

## What it says about the engine

- **A column statistic would choose the right order for a value, and `fixed` would
  then keep it for every other value.** The statistic pays only with a plan that
  reads the value: `join_order = planned`, or a stored plan whose variants test
  `ARG(k)`. For S4: this bounds what PLAN-AE-002 can promise under the default.
- **Under `fixed` the posterior is already a value-specific statistic used as a
  shape's**, today, with no column statistic built. **For the operator to weigh**
  `[design]`: capture from the priors alone, the posterior's counts left out of a
  capturing search.
  - Basis: without a `LIMIT` the constants' order lost at most 3 times at 100,000 rows
    and 11 at 1,000,000; the order a posterior fixed lost up to 147 at 100,000. No late
    capture was run at 1,000,000 rows; there `j2`'s `tc` costs the 13.4 % value 46
    times (69,977 against 1,521 µs), so a rare value first would lose more again.
  - Trade-off: a shape the constants misjudge for every value loses its correction, and
    `DROP PLAN`, which captures again, would no longer supply one. The posterior also
    carries the declined builds, which a capture should still read. It amends
    `parser-v2.md` I12 and `plan-stats.md` PS9 and PS12.
- **§8a's precedence costs more on `single` than the missing statistic does, and
  turning it round is no free repair.** The gain is 1.2 to 88 times, the uniform
  control included. But no price reads the literal, so with the join key's index taken
  the model would capture the `c`-first order for every value, as it does on `pair`
  (inferred from the replica, not run), and the rare value would pay: `j2 zp=1000` 410
  against 21 µs at 100,000 rows and 4,808 against 74 µs at 1,000,000.
  - So the rule and the frequency are one question for `single`: a right choice for each
    value needs both. For S4.
  - It would amend §8a (EB-S2) and, if a prior decided it, IX9. CU-Q13 is the nearest
    precedent: a value list already yields to a join key's probe.
  - Without a build, an operator has a pin, or an index on both columns: `pair` runs
    `j2 st=3` in 73 µs, where `single`'s best arm takes 422.

## Limits

- One order of the `FROM` list was written, `t` first; `fixed` keeps the written order
  unless another is 10 % cheaper.
- Each arm has its own number of calls, so p99s rest on different samples; slow arms ran
  5 or 10 a block, and their p99 is the slowest of 15 or 30 calls.
- `late` was read at one delay, after one run. Under `planned`, or after more runs of
  mixed values, the posterior is a moving mean, not read here.
- The model replica holds no build and no posterior.
- A Transition on the column, which raises its 0.01 (`plan-ae-001-s0-census.md` §5), was
  not declared. No heap, no clustered layout, no index-less join key was read.
- One host, one client library, loopback, in memory; no write beside the reads. The
  columns stand in for an application's (order Q2).
