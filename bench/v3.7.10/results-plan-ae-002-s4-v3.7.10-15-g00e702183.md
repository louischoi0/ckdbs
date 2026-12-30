# PLAN-AE-002-S4 - what `ADVISE PLAN` names, against what is faster

**Over one relation the advice named the faster arm in all 118 cells whose arms lie 15 % or more
apart, of 126** (H3 not refuted). **All 32 cells the ladder served 15 % or more
slower than the walk got a plan, and issued as given it served them at 0.98 to 1.02 of the
forced walk**, 1.2 to 3.6 times faster than today (H5 not refuted there). **Over a join it named an order within 15 % of the best
measured one in 104 of 106 cells**, and repaired 10 of the 11 a capture had ordered wrong. **H5
does not hold for a join whose loss is an arm and not an order**: where the join key and the filter
have an index each, the best arm stays up to 232 times away, and no advice reaches it.

Stage S4 of
`instructions/v3.7.0/workorder-plan-ae-002-column-statistics-behind-the-workload.md`; `H3`, `H5`,
`R12`, `Q8` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-30, 15:33:02 to 15:39:25 UTC, the joins first |
| Branch, commit | `wf-plan-ae-002` at `00e702183` (`v3.7.10-15-g00e702183`), with S4's engine source uncommitted: the source this file's commit adds |
| Binary | a Release build of that tree, run from a copy, sha256 `516da7672b8b...` |
| Method | **`DEV-ASIS`** (CLA's proposal, adopted under auto gate). Reads only; 0 device bytes read in every timed block, so the drive's state enters no figure |
| Host | ukjin workstation, Core Ultra 7 270K Plus; the server's reactor on CPU 2, the client on CPU 4, both performance cores; load average 5.91 at the start, its own build just ended, 1.0 to 1.4 at each timed relation, no compiler running |
| Lock | `mlock measure`, asked for at 15:33:02 UTC and given at once: no wait |
| Configuration | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, `statistics_update = manual`; each relation's columns gathered once, by the engine's own sample of 200 leaves |
| Client | Python, one session |
| Baseline | the arms of the same round. The joins' p50s are `bench/v3.7.9/archive/plan-ae-001-s2/s2.json`'s, of the binary of `f878c3287`: **a look-up, not a timing of this build** |
| Raw | `bench/v3.7.10/archive/plan-ae-002-s4/`: every reply, every block with its p0, p25, p50, p95, p99 and, for the last repeat, its waits (`final.json`), and the cells' table (`report.out`). `before-the-review/` is a run of the source as reviewed, 15:04 to 15:11 UTC: the same counts, 33 plans, issued at 0.77 to 1.15 of the walk, both ends at 10,000 rows. The review's changes touch no cell of this rig |

## What was run

`tools/plan_ae_002_s4.py`. **`one`**: `SELECT id, <column>, v FROM t WHERE <column> = <value>` over
PLAN-AE-001-S1's relations and 21 values, unforced and by each forced arm in adjacent blocks of 0.1 s, the order
rotated, three repeats; the advice asked for each value. Where the walk was 15 % or more the
faster, the plan answered was created as given, and the statement timed beside the forced walk, three
repeats. **`joins`**: PLAN-AE-001-S2's cells; the plan is created and the order it runs read by `ANALYZE`.

## One relation

p50, microseconds; the status column, 95 / 4 / 1 %, and the value nearest the crossing.

| relation | value | rows matched | today | index | walk | advised | today, planned |
|---|---|---|---|---|---|---|---|
| 10,000 | `st = 1` | 95 % | 2,225 | 2,226 | 818 | walk | 818 |
| 10,000 | `st = 3` | 1 % | 37.7 | 39.6 | 133.4 | index | - |
| 100,000 | `st = 1` | 95 % | 24,967 | 24,880 | 6,993 | walk | 7,024 |
| 100,000 | `st = 2` | 4 % | 1,335 | 1,342 | 1,469 | index | - |
| 100,000 | `zp = 2` | 6.7 % | 2,070 | 2,076 | 1,726 | walk | 1,720 |
| 100,000, heap | `st = 1` | 95 % | 19,298 | 19,339 | 6,932 | walk | 6,987 |
| 100,000, heap | `zp = 2` | 6.7 % | 1,602 | 1,602 | 1,731 | walk, 8 % the slower | - |
| 1,000,000 | `st = 1` | 95 % | 247,322 | 246,540 | 69,649 | walk | 69,832 |
| 1,000,000 | `zp = 3` | 4.5 % | 16,985 | 16,940 | 16,019 | index, 6 % the slower | - |

- **The wrong names are all inside 15 %**: the two above are the only cells where the arm named was the slower.
- **p99 moves with p50**: the median block's fell 1.1 to 3.6 times in 31 of the 32 planned cells. In the other, 100,000 rows at
  `ld = 7`, it rose from 3.0 to 5.0 ms: two of three planned blocks were disturbed, one with a p50 of 2,875 microseconds against 1,981 beside it.
  The run before the review read that cell at 1.00 of the walk by p50 and shows no such p99. In a block of a few long calls p99 is its slowest call.
- **Every other value of a planned column kept its better arm**: no value 15 % or more
  apart ran the worse one under a plan advised from another value.
- At 10,000 rows the walk reads in two modes, about 220 and 370 microseconds for one statement in one block, so a ratio there
  can move by a third between runs.
- **An estimate can be wrong by two orders and name the right arm**: a value on 0.01 % of the rows that the sample missed
  is priced by its average share, up to 100 times the rows it has. Both prices then lie far below the crossing.
- **Waits**: none but the CPU's. In the last repeat of every cell the unforced arm spent 9.49 s on CPU, 16 ms in the run queue
  and 33 ms in the background's checkpoint and log write; the walk 15.2 s, 59 ms and 8 ms. Nothing was read from the device.

## Joins

| | cells | within 15 % of the best order | a captured order within 15 % |
|---|---|---|---|
| all | 106 | 104 | 95 |
| those a capture ordered wrong | 11 | 10 | 0 |

- **The two misses**: `pair-100k`, `j1`, `zp = 1` at 1.22, which **a capture had right and the advice makes worse**, the cost
  model's known error there; and the same join for `st = 3` under `LIMIT 10` at 1.33, a capture's being 1.29.
- One advice moved between the two runs: `pair-10k`, `j1`, `zp = 1`, whose orders lie 10 % apart, once the relations had priors.
- **What no order reaches**: on `single` relations the best arm enters by the join key's index and filters after, and the ladder
  takes the literal's (`index.md` §8a). It is 1.4 to 232 times faster for a hot value, and is not advised.
- **Found by this rig**: with no join run yet, no relation had a prior, each was assumed 100,000 rows, and
  orders up to 12 times the best were named. The advice now takes the rows from the columns' samples.

## What this does not say

One host; everything in memory, where a miss would price the index's entries far above
these constants; one session; one fresh gather, so no stale statistic was advised from; `int64` columns;
no aggregate timed, though one is priced as if its rows were returned; no two filters on correlated columns.
The prices were fitted on this host and these relations, so **H3 here is a check of the sample and the
code, not of the prices elsewhere**.
