# PLAN-AA-001-S3 - `ORDER BY <tuple key> [DESC] LIMIT 1` over an index probe pinned whole, base against build

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.6.0/workorder-plan-aa-001-tuple-key-order-over-an-index-probe.md`, Q5 (a) as revised, Q6 (a) |
| Arm A (base) | `v3.6.24-3-g540b5a9d3`, the commit the milestone opened from |
| Arm B (build) | `v3.6.24-4-g851b5280a`, S0 to S2 |
| Build | `build-release` of each commit, from `git archive` copies under `~/bench-runs/plan-aa-001/` |
| Method | **`DEV-ASIS`**: the host's NVMe, the probe not read. The cells are reads served from the buffer pool after a load under `durability = relaxed`; both arms share each window |
| Server | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, one server per arm per round, each pinned to its own CPU (2 and 4, swapped every round) |
| Driver | `tools/plan_aa_001_s3.py`, 5 rounds, 3,000 calls a cell per arm, arms alternating block by block, the arm order reversed every other round |
| Window | 2026-12-08 09:33:18 to 09:33:29 UTC (18:33 (KST)); load average 4.4 to 5.2, no compiler running |
| Raw | `archive/plan-aa-001-s3/s3.json`, `s3.log` |

**These are relative figures.** Each B/A is read inside one window, under one
method (`bench/README.md`, "A figure is relative evidence only"); no figure
here is a baseline for another run.

## Data set

Three relations `oc<n>` (n = 10, 100, 1000), `(id int64, cust int64, pad
int64) BTREE`, one index `oc<n>_cust (cust)`: customer 1 holds `n` rows and
200 others 20 each, shuffled through the tuple key. The cells read customer 1.

## Result

Per-call figures from `sys.statement_stats` by delta over each block; the
median of 5 rounds, with the rounds' range. `wall_us` is the client's.

| cell | rows_examined A → B | pages A → B | cpu_us A (range) | cpu_us B (range) | cpu B/A | wall_us A → B |
|---|---|---|---|---|---|---|
| `desc10` | 10 → 1 | 11 → 2 | 7.3 (7.0-7.7) | 4.7 (4.1-4.8) | 0.65 | 22.6 → 19.3 |
| `desc100` | 100 → 1 | 101 → 2 | 33.7 (32.5-34.6) | 5.6 (5.1-5.7) | 0.17 | 50.8 → 20.4 |
| `desc1000` | 1,000 → 1 | 1,001 → 2 | 295.7 (294.6-306.3) | 5.1 (4.5-5.2) | 0.017 | 319.1 → 19.7 |
| `asc10` | 1 → 1 | 2 → 2 | 4.5 (4.4-4.9) | 4.6 (4.2-4.9) | 1.01 | 25.0 → 19.8 |
| `asc100` | 1 → 1 | 2 → 2 | 8.8 (7.9-9.0) | 5.2 (5.0-6.2) | 0.59 | 24.0 → 21.3 |
| `asc1000` | 1 → 1 | 2 → 2 | 49.1 (48.3-49.7) | 6.9 (6.3-8.5) | 0.14 | 66.3 → 22.4 |
| `point` (control) | 1 → 1 | 1 → 1 | 3.1 (2.9-3.2) | 3.1 (2.9-3.1) | 0.99 | 15.8 → 15.8 |

Every cell's first reply is identical across the arms (`replies_agree`).

## Waits (last run)

The last round's servers sampled `sys.ash` at 100 ms: A 3 samples, B 2, all
`RUNNABLE / cpu.on_cpu / CPU`. `sys.wait_stats` reads `cpu.on_cpu` alone, no
commit, IO or lock wait. The cells are CPU-bound reads; the window is too
short for ASH to say more than that.

## Reading

- **The descending read is now bounded by the `LIMIT`, not by the key's
  rows** (H1): at the base its `rows_examined` is the customer's row count
  and its CPU grows with it (7.3, 33.7, 295.7 us at 10, 100, 1,000); at the
  build one row is read and the CPU is flat (4.7 to 5.6 us).
- **The ascending read already resolved one row; its cost was the
  collection** (H2, census §1): the base's CPU grows with the key's entries
  (4.5, 8.8, 49.1 us) at one row examined; the build's stays flat (4.6 to
  6.9 us). At 10 rows the two are inside one another's range.
- **The control did not move** (B/A 0.99, ranges overlapping): the compile
  path's added test costs nothing measurable on a point read.
- **Q6's bar is met**: `rows_examined` a call is 1 = `LIMIT` + `OFFSET` at
  every size, no entry dropped by a residual in these cells.
- The perf archive's OrderStatus read (`DBC02-KDS-0025`, 119.8 rows a call)
  is context for why the order was written, not a baseline (Q5 as revised);
  whether the archive's case moves is unmeasured here.
- Not measured: a residual that rejects most of a key's rows (KG-345's
  cost), a heap relation, a string key column, more than one core.
