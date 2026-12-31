# PLAN-AE-001-S1 - the index against the walk, over the share of rows a value matches

**One shape does want two arms.** On a status column of 95 / 4 / 1 %, the index
the engine always takes serves the 1 % value 2.3 to 5.5 times faster than the
walk and the 95 % value 2.7 to 4.5 times slower. Without a `LIMIT` the two cross
at 3.6 to 7.7 % of the relation's rows, from 10,000 to 1,000,000 rows. **Under
`LIMIT 10` the crossing share falls as the relation grows**, 1.3 % at 10,000 rows
and 0.14 % at 1,000,000, so no fixed share finds it, and the loss is another
order: the index arm collects every matching entry before it returns ten rows,
and the hot value costs 4.8 ms where the walk costs 17 µs at 100,000 rows.

Stage S1 of
`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md`; `H1`,
`H2`, `Q1`, `R6` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-29, 12:02:33 to 12:09:00 UTC, and a top-up, 14:04:37 to 14:06:28 UTC |
| Branch, commit | `wf-plan-ae-001` at `6fbb56436` (`v3.7.9-54-g6fbb56436`), the driver uncommitted, sha256 `af3bbae8...` in the main run and `82acf4ab...` in the top-up (four relations and a layout seed a round added; the first version was not kept); no engine source differs from `f878c3287` |
| Binary | a Release build of `f878c3287`, run from a copy, sha256 `5562b968a081...` |
| Method | **`DEV-ASIS`** (Q4, CLA's proposal adopted under auto gate). Reads only, and 0 device bytes read in every timed single-session block (`/proc/<pid>/io`; the saturated blocks did not record it), so the drive's state enters no figure |
| Host | ukjin workstation, Core Ultra 7 270K Plus; server's reactor on CPU 2, client on CPU 4 (saturated: 4 to 7), all performance cores; data on `/dev/mapper/fedora-root`, xfs |
| Lock | `mlock measure`; the smoke check waited 59 min for it and the measurement 47 min, the top-up 55 min. A first top-up waited 55 min and measured nothing, its relation name being stale |
| Load before a relation | 4.52 at the start, 1.2 to 2.7 after the first relation, 1.8 to 2.9 in the top-up |
| Configuration | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536` (the `pool` relation 512), the rest default |
| Client | Python, one session; it counts rows and decodes none. The most it used of a call was 35 %, at the calls under 20 µs |
| Baseline | none: no earlier file reads an index against a walk on a skewed column (`plan-ae-001-s0-census.md` §1). PostgreSQL was not run |
| Raw | `bench/v3.7.9/archive/plan-ae-001-s1/`: every block (`s1.json`, `topup.json`), and `report.out`, with every cell's p0, p25, p50, p95 and p99 |

## What was run

`tools/plan_ae_001_s1.py`; tables by `tools/plan_ae_001_s1_report.py`. The
statement is `SELECT id, <column>, v FROM t WHERE <column> = <value> [LIMIT 10]`,
by three arms: `none` (no clause: what the engine does today), `index` and `scan`
(both forced by `PLAN STRICT (ACCESS ...)`). A round is a fresh server and a
fresh load; the arms run in adjacent blocks of the same number of calls, their
order rotated. Three rounds.

| relation | rows | kind | layout | width | pages of the walk |
|---|---|---|---|---|---|
| `n10k` | 10,000 rows | btree | scattered | 7 `int64` | 91 pages |
| `n100k` | 100,000 rows | btree | scattered | 7 `int64` | 901 pages |
| `clustered` | 100,000 rows | btree | each value in one run of the key | 7 `int64` | 901 pages |
| `heap` | 100,000 rows | heap | scattered | 7 `int64` | 901 pages |
| `wide` | 100,000 rows | btree | scattered | and `char(200)` | 3,449 pages |
| `n1m` | 1,000,000 rows | btree | scattered | 7 `int64` | 9,010 pages |
| `pool` | 100,000 rows | btree, **512 frames** | scattered | 7 `int64` | 901 pages |
| `n10k-top`, `n100k-top`, `heap-top`, `n1m-top` | as the names say | as above | scattered, **three placements, one a round** | 7 `int64` | as above |

The main run's three rounds load one placement of the rows, so its agreement
between rounds is one of timing. The top-up exists for what that leaves open
(its first round repeats the main run's placement, its other two are new):
`LIMIT 10` at 1,000,000 rows, the same under three placements, and the shares
between 3 and 10 % that the ladder skips.

- **Replies (R6).** Every arm of every cell returned exactly the generated
  data's rows in the first round, in every round of the top-up (under a `LIMIT`,
  ten of them), and the right count on every call. `ANALYZE` showed the arm asked
  for each time.
- **The floor.** `none` and `index` run one plan. Where a call is 100 µs or more
  their p50s agree, median ratio 0.98 to 1.00 a relation, but 9 of 369 rounds
  stray past 15 %, the widest 0.76 to 1.32: a verdict here needs all three rounds.
  **Under 100 µs `none` is 1 to 12 % faster**: the forced arms carry the `PLAN`
  text, about 1.8 µs, assumed the same for `scan`, which has no unforced twin.
- **Time**: 387 s and 111 s of measurement. With a tenth of the 216 minutes of
  lock waits counted, as the operator set for this run, the stage used about 30 minutes, 5 over
  its 25; the empty first top-up is 5.5 of them.
- **Not read**: a cell whose pages come from the drive. The data file is not
  opened `O_DIRECT`, so `pool`'s misses are served by the operating system's page
  cache.

## H1 holds: no arm is right for the shape

p50, `n100k`; the ratio is index over scan, a round each. "Better" is Q1's bar:
15 % at p50 in all three rounds.

| statement | matched | index | scan | ratio by round | better |
|---|---|---|---|---|---|
| `st = 1` | 95 % | 25,209 µs | 6,789 µs | 3.75, 4.06, 3.54 | scan |
| `st = 2` | 4 % | 1,382 µs | 1,447 µs | 0.94, 1.02, 0.95 | neither |
| `st = 3` | 1 % | 432 µs | 1,326 µs | 0.32, 0.35, 0.31 | index |
| `st = 1 LIMIT 10` | 95 % | 4,754 µs | 17 µs | 293, 285, 242 | scan |
| `st = 2 LIMIT 10` | 4 % | 219 µs | 19 µs | 11.7, 11.8, 11.7 | scan |
| `st = 3 LIMIT 10` | 1 % | 62 µs | 31 µs | 2.01, 1.99, 1.99 | scan |
| `zp = 1` | 13.4 % | 3,963 µs | 2,174 µs | 1.80, 1.97, 1.83 | scan |
| `zp = 2` | 6.7 % | 2,127 µs | 1,696 µs | 1.23, 1.34, 1.24 | scan |
| `zp = 5` | 2.7 % | 991 µs | 1,421 µs | 0.68, 0.75, 0.69 | index |
| `zp = 1000` | 0.013 % | 19 µs | 1,239 µs | 0.02, 0.02, 0.02 | index |
| `un = 50` (control) | 1 % | 434 µs | 1,336 µs | 0.32, 0.34, 0.32 | index |

- **The 95 / 4 / 1 % column holds H1 in every relation without a `LIMIT`**:
  `st = 1` is 2.7 to 4.5 times slower by the index, `st = 3` 2.3 to 5.5 times
  faster by it.
- Without a `LIMIT`, only the first two of the Zipf column's 1,000 values pass the
  bar at 100,000 rows, the third (4.5 %) is level, and the uniform control never
  loses by the index.
- **Under `LIMIT 10` the uniform control loses too**: `un = 50` is 62 µs by the
  index and 24 µs by the walk (2.58, 2.53, 2.58). That loss needs no skew.
- p99 and throughput agree with p50 at every single-session cell that passes
  the bar, 190 of them. p99 is the slowest call where a cell pooled 100 or fewer.
- **Under a `LIMIT 10` on scattered data the walk wins every `st` value from
  100,000 rows**, so there H1's split lies at a rarer value (`ld`, below). On
  clustered data it reverses: `st = 3 LIMIT 10` is 55 µs by the index and
  1,234 µs by the walk, which passes 99,000 rows to reach the first match.

Four sessions at once on `n100k`, the server's core at least 96 % busy by the
index and 93 % by the walk in every block shown. The verdicts stand; the
throughput ratio is index over scan, within about 15 % of the single session's:

| statement | matched | index | scan | ratio of QPS by round |
|---|---|---|---|---|
| `st = 1` | 95 % | 40 QPS | 148 QPS | 0.27, 0.24, 0.28 |
| `st = 2` | 4 % | 820 QPS | 716 QPS | 1.16, 1.07, 1.14 |
| `st = 3` | 1 % | 3,147 QPS | 858 QPS | 3.68, 3.38, 3.69 |
| `ld = 5` | 1 % | 3,142 QPS | 858 QPS | 3.69, 3.37, 3.68 |
| `ld = 6` | 3 % | 1,069 QPS | 756 QPS | 1.43, 1.31, 1.41 |
| `ld = 7` | 10 % | 352 QPS | 546 QPS | 0.65, 0.58, 0.65 |
| `ld = 8` | 30 % | 122 QPS | 305 QPS | 0.40, 0.37, 0.40 |
| `st = 3 LIMIT 10` | 1 % | 17,711 QPS | 39,880 QPS | 0.44, 0.44, 0.44 |

`st = 1` and `st = 2` under `LIMIT 10` are left out: their walks lasted 2 and 16 ms
a block, too short to read.

## H2 holds without a `LIMIT`, and not with one

The share at which the arms cross, interpolated along `ld`:

| relation | no `LIMIT`, by round | `LIMIT 10`, by round | `LIMIT 10`, a placement each round |
|---|---|---|---|
| `n10k` | 5.3, 5.3, 5.0 % | 1.2, 1.2, 1.2 % | 1.2, 1.3, 1.3 % |
| `n100k` | 4.9, 4.3, 4.9 % | 0.6, 0.6, 0.6 % | 0.56, 0.48, 0.50 % |
| `n1m` | 4.2, 3.6, 3.6 % | not read | **0.13, 0.15, 0.14 %** |
| `clustered` | 4.7, 6.0, 5.8 % | none: the walk is ahead at every `ld` value, each lying before `ld = 9`'s long run | not read |
| `heap` | 7.7, 7.7, 7.7 % | 0.5, 0.5, 0.5 % | 0.45, 0.38, 0.40 % |
| `wide` | 6.9, 6.0, 6.0 % | 0.6, 0.6, 0.6 % | not read |
| `pool` | 4.1, 4.2, 4.6 % | not read | not read |

- **Without a `LIMIT` H2 holds.** The interpolated crossover moves 1.5 times over a
  hundredfold of rows, and 2.1 times over everything read; H2's bound is 3. The
  ladder has no value between 3 and 10 %, so the top-up read inside the gap: at
  3.3, 4.0, 4.5 and 6.7 % the ratio is 0.95, 1.04, 1.10, 1.43 on `n1m-top` (median
  round), 0.87, 1.02, 1.03, 1.34 on `n100k-top` and 0.65, 0.74, 0.77, 1.09 on
  `n10k-top`. The crossings read from those are the better ones: **6.0 to 6.3 % at
  10,000 rows, 3.9 to 4.6 % at 100,000, 3.5 to 4.0 % at 1,000,000**, 1.8 times at
  the widest. `heap-top` is still at 0.98 at 6.7 %.
- **With `LIMIT 10` H2 is refuted by its own bound**: 1.2 to 1.3 % at 10,000 rows
  against 0.13 to 0.15 % at 1,000,000, about 9 times. The index arm collects
  `share x rows` entries and the walk passes `10 / share` rows, so the crossing
  share falls as one over the square root of the rows, 10 times over a
  hundredfold. A statement of 0.3 % is 3 times faster by the index at 10,000 rows
  and 3 times slower by it at 1,000,000.

**What survives of H2 is its purpose, one priced rule**, provided the price counts
rows and not shares. Fitted on `n100k`'s p50s alone:

| arm | fixed | a row matched (index) or examined (walk) | a row returned |
|---|---|---|---|
| index | 14.4 µs | 0.050 µs | 0.268 µs |
| walk | 15.5 µs | 0.012 µs | 0.066 µs |

with a walk under `LIMIT k` taken to examine `k / share` rows. Asked of the other
relations:

| relation | cells | wrong arm |
|---|---|---|
| `n10k` | 38 cells | 0 cells |
| `heap` | 24 cells | 0 cells |
| `wide` | 24 cells | 0 cells |
| `n1m` | 11 cells | 1 cell: `st = 2`, measured 7 % apart |
| `n10k-top` | 10 cells | 0 cells |
| `n100k-top` | 10 cells | 2 cells, measured 0 and 1 % apart |
| `heap-top` | 10 cells | 1 cell, measured 2 % apart |
| `n1m-top` | 10 cells | 2 cells, measured 4 and 12 % apart |
| `pool` | 11 cells | 0 cells |
| `clustered` | 24 cells | **6 cells**, all under `LIMIT 10` |

- **The price earns its place only under a `LIMIT`.** On scattered data it names
  all 68 `LIMIT 10` cells rightly; the ones that test it are the 29 at 10,000 and
  1,000,000 rows, since the rest share the fit's row count and mostly its rows. Without a
  `LIMIT` a plain "index below 5 % of the rows" does as well on these cells, though it was
  chosen after seeing them: the two are wrong at the same 6, none of which passes
  the bar.
- **It ranks and does not predict.** Its figure is 0.5 to 1.5 times the measured
  p50 for the index on `heap`, and as little as 0.28 times it on `pool`. It was
  fitted on one host.
- **What fails on clustered data is not the count of matches but where the first
  ones lie**, which no per-value frequency holds. Two of the six cost 7 and 23
  times (`st = 2`, `st = 3`: the price says walk, the rows are at the end); the
  other four 14 to 65 % the other way.

## Waits (last run)

The third round, `ash_interval_ms = 100`, inside the timed single-session blocks.
Totals are `sys.wait_stats` deltas; the samples are `sys.ash`'s for the session,
every one of them `cpu.on_cpu`:

| relation | arm | timed | on CPU | page read | run queue | samples |
|---|---|---|---|---|---|---|
| `n10k` | none | 5.0 s | 3.87 s | 0 s | 0.01 s | 19 samples |
| `n10k` | index | 5.1 s | 3.97 s | 0 s | 0.01 s | 16 samples |
| `n10k` | scan | 6.8 s | 5.62 s | 0 s | 0.02 s | 35 samples |
| `n100k` | none | 6.8 s | 6.14 s | 0 s | 0.01 s | 35 samples |
| `n100k` | index | 6.8 s | 6.16 s | 0 s | 0.01 s | 38 samples |
| `n100k` | scan | 7.4 s | 6.47 s | 0 s | 0.02 s | 72 samples |
| `clustered` | index | 3.7 s | 3.32 s | 0 s | 0.00 s | 18 samples |
| `clustered` | scan | 4.1 s | 3.52 s | 0 s | 0.01 s | 38 samples |
| `heap` | index | 4.2 s | 3.78 s | 0 s | 0.00 s | 18 samples |
| `heap` | scan | 4.5 s | 3.86 s | 0 s | 0.01 s | 40 samples |
| `wide` | index | 4.6 s | 4.15 s | 0 s | 0.00 s | 22 samples |
| `wide` | scan | 4.5 s | 3.93 s | 0 s | 0.03 s | 37 samples |
| `n1m` | none | 5.9 s | 5.79 s | 0 s | 0.05 s | 45 samples, 2 late |
| `n1m` | index | 5.8 s | 5.75 s | 0 s | 0.04 s | 46 samples, 3 late |
| `n1m` | scan | 2.6 s | 2.54 s | 0 s | 0.02 s | 25 samples |
| `pool` | index | 2.0 s | 1.72 s | 0.13 s (6 %) | 0.00 s | 10 samples |
| `pool` | scan | 1.8 s | 1.41 s | 0.23 s (13 %) | 0.00 s | 17 samples |

- The samples are fewer than 100 ms would give, so they are read for what they
  name and not for a share.
- A checkpoint ran inside `n1m`'s third round (0.14 s of `sysio.checkpoint` beside
  each index-plan arm, 0.02 s beside the walk). Its rounds agree with the others.
- `clustered`, `heap`, `wide` and `pool`'s `none` arm reads as their `index` arm;
  the `none` rows are from `extra.py`, the others from `report.out`, which holds
  the top-up's too, on CPU only.
- Not collected: any wait of the saturated blocks. The rest of the timed seconds is
  the client, the socket and server work outside `cpu.on_cpu` `[assumed]`: in
  `n10k`'s round the client's own CPU is 1.4 s of a gap of 3.5 s.

**In memory these statements wait for nothing: a wrong arm is lost CPU**, and at
the core's limit that is lost throughput.

## What it says about the engine

- **A returned row costs the index arm four times what it costs the walk**
  (0.27 against 0.07 µs), on top of 0.05 µs to collect its entry; the walk pays
  0.012 µs for each row it passes. The crossover is that arithmetic. It moves
  little with rows since both sides grow with them, and is highest on the heap,
  whose entry carries the rowid and needs no second descent.
- **A small pool moves it little** (4.1 to 4.6 %), while its misses are served
  from memory. Nothing here says where it lies on a drive.
- **KG-012 is consistent with this, and not attributed by it**: 1/16 of a relation
  is 6.25 %, past the crossover of a narrow btree of 100,000 rows or more, at it
  for one of 10,000 or of wide rows, and under the heap's.
- **The `LIMIT` loss is not chiefly a statistics problem** `[design]`. It comes of
  collecting every entry first. An index walk that stops at its `LIMIT` exists
  already, for an `ORDER BY` the entries' own order answers (`docs/spec/index.md`
  IX8c), `ORDER BY id` over a key pinned whole among them.
  Recommendation: in S4, time `... ORDER BY id LIMIT 10` against these cells, no
  build needed, and weigh taking the same walk where no order is asked.
  Basis: by the price above ten rows would cost about 18 µs at any share, against
  4.8 ms, with no estimate to be wrong and with `clustered`'s reversal gone.
  Trade-off: that figure is the price's and unmeasured; the plain `LIMIT` would be
  an engine change; and it does nothing for the shapes without a `LIMIT`.

## Limits

- `n1m` and `pool` ran as few as 10 calls a block at their slowest cells, so p99
  there is the slowest of 30 calls. `n1m`'s `st = 1 LIMIT 10` walk is one of
  them: its rounds read 155, 34 and 18 µs, so its ratio is "over 270", no figure.
- `n1m-top`'s cells past 3 % and without a `LIMIT` ran 10 to 12 calls a block too.
- Under a `LIMIT` the walk's time is that of the first ten matches' place, which
  one placement a round samples once: at 1,000,000 rows and 1 % the walk passed
  490, 665 and 1,910 rows. The ratios there vary by it, 17 to 29.
- The columns stand in for an application's; no such data set was named (order Q2).
- One host, one client library, loopback. No write ran beside the reads.
- Server CPU is in `report.out` and decided nothing.
