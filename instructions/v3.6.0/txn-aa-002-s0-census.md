# TXN-AA-002-S0 - the count: Deliveries queued, the window's lock waits by relation, the workers' time by statement

[measured] One C02 rep of `DBC-C02-ICR-KDS-0013` (`mixed`, `cores = 8`,
`group`, `disk_queue = ring`), ramp-up from 2026-12-04 10:48 UTC, window
10:50:03 to 11:00:03 UTC (`driver.json`, `window`). It
was taken on worktree `wf-txn-aa-002` at `abac23807` with the engine
unchanged: the archive config's binary `kds_server-v3.6.10`
(`sha256:24145633...`). The driver and collector are archive branch
`txn-aa-002-s0-counters` at `3a3763e` (driver `d27964b` plus the counters
below). Method `DEV-GATED` (order §5a, Q1): the probe read 81,006 syncs in
6 s against the gate's 73,332, then `run.py --idle 120`. Raw output:
`~/bench-runs/dpa/runs/20261204-054556/DBC-C02-ICR-KDS-0013/rep1-discard1/`
(outside the tree). The measure lock was granted at once: launched 10:44 UTC, the cell's first line 10:44:20 UTC (`s0.progress`).

Tags as in the order: `[measured]`, `[source-read]` at `abac23807` (whose
`src/` is the order's), `[derived]`, `[design]`, `[assumed]`.

## 0. What S0 found

1. **H1 holds** `[measured]`. 78,028 Deliveries were queued in the window
   and 42,566 completed: **0.546**. The deferred queue read empty at 3 of
   the window's 600 one-second samples (seconds 6, 23 and 24), and held
   35,458 at its end.
2. **H2 holds** `[measured]`. `oc_new_order` (`rel_oid` 4052, now named)
   took **102,115 lock waits, 1,296.6 s, over the whole window: 54.0 % of
   the four workers' 2,400 s**, mean 12.7 ms, no deadlock. The ring's last
   seconds are all `X`.
3. **New: the Delivery rate falls by 61 % inside the window**
   `[measured]`. Completions were 120 a second in the first minute and 47
   in the last: per minute 7,219, 5,957, 5,283, 4,721, 3,690, 3,409,
   3,273, 3,166, 3,001, 2,847. About 130 are queued a second. `[assumed]`
   Something the run accumulates slows a Delivery. The walk's growth (§1.4 of the order)
   is the candidate; this rep cannot tell it from the hold, because its
   counters are cumulative. That is H6 below.
4. **The premise of the order's §1.3 moved with the driver**
   `[source-read]`. Archive commit `d27964b`, after the order's `d1e0cef`,
   reads a lost district again (up to 5 times) instead of counting it
   skipped. So a loss now costs a retry, and §1.3's "a skipped district is
   a lost race" no longer holds. Losses are now `delivery_lost_race`: here
   101,888, **2.39 a Delivery**. Under the same driver PostgreSQL
   (`PGS-0004` r1 rep 1) loses 0.56 a Delivery and completes 1.004
   Deliveries per OrderStatus. The figures of the order's §1.1 were taken
   before `d27964b` and are not comparable with these (that commit's
   message).

## 1. The readings

### 1.1 Driver (`driver.json`) `[measured]`

| figure | this rep | `KDS-0013` r2, reps 1-3 (driver `d27964b`, archive) |
|---|---|---|
| NOPM | 87,538 | 86,983 / 85,376 / 88,605 |
| Deliveries queued in the window | **78,028** (130.0 a second) | not counted |
| Deliveries completed | 42,566 | 44,735 / 45,503 / 44,832 |
| completed / queued | **0.546** | - |
| completed / OrderStatus | 0.548 | 0.579 / 0.599 / 0.573 |
| Delivery p50, p90, p99 | 49.6 s, 214.8 s, 265.4 s | p90 212.3 / 195.6 / 216.0 s |
| lost races, a Delivery | 2.39 | 2.39 / 2.37 / 2.38 |
| districts skipped (lost 5 times) | 7,630 | 7,961 / 7,744 / 7,970 |
| queue depth at minute 1, 5, 10 | 563, 12,055, 35,458 | not counted |

The other types' p50 and p99, in ms: NewOrder 2.74 and 22.4, Payment 3.64
and 26.3, OrderStatus 0.65 and 16.4, StockLevel 1.52 and 12.7.

### 1.2 The workers' time by statement (`sys.statement_stats`, end less start) `[measured]`

| statement | calls | total | share of 2,400 s | mean |
|---|---|---|---|---|
| `DELETE FROM oc_new_order WHERE no_key = ?` | 525,712 | 1,306.6 s | **54.4 %** | 2.485 ms |
| oldest-order `SELECT ... ORDER BY no_key LIMIT 1` | 525,715 | 481.8 s | **20.1 %** | 0.916 ms |
| `SELECT o_c_key FROM oc_orders WHERE o_key = ?` | 422,893 | 2.9 s | 0.1 % | 0.007 ms |

`[derived]` That is 12.35 oldest-order reads a Delivery: ten districts plus
2.35 re-reads after a loss (the driver counts 2.39 losses a Delivery; the
engine's counters and the driver's count over different edges of the
window). The `DELETE`'s total is within 0.8 % of the
relation's lock-wait total, so **almost all of a `DELETE`'s time is the
wait**.

### 1.3 Lock waits by relation over the window (`sys.relation_stats`, end less start) `[measured]`

| relation | waits | time | mean |
|---|---|---|---|
| `oc_warehouse` (4000) | 4,031,612 | 2,414.1 s | 0.60 ms |
| `oc_district` (4010) | 541,031 | 592.1 s | 1.09 ms |
| **`oc_new_order` (4052)** | **102,115** | **1,296.6 s** | **12.70 ms** |
| `oc_stock` (4083) | 17,177 | 12.9 s | 0.75 ms |
| `oc_customer` (4023) | 550 | 2.4 s | 4.31 ms |

The terminals' waits on `oc_warehouse` and `oc_district` are TXN-AA-001's.
The ring (`sys.lock_waits`, the last seconds) holds 399 waits on 4052,
all `tuple X granted`: mean 23.8 ms, p50 19.4, p90 42.2, max 89.8 ms. The
mean is nearly twice the window's 12.7 ms, consistent with §0.3's slowing.

### 1.4 The walk `[measured]`, `[source-read]`

`sys.access_stats` for `oc_new_order Range no_key`: 544,388 uses, 37.27 M
rows examined, **68.5 a use**, one matched a use. The uses exceed the
statement's 525,715 calls by 18,673; what else records this shape is
unverified. `[source-read]` `rows_examined` counts a visible row that
reached the residual (`src/exec/step_vm.cpp:3228`), was rejected by the
scan kernel (`:3167`) or was folded in place (`:3103`). A slot whose version the reader cannot see
returns before the count (`kNoVersion`, `:3061-3066`). **So a passed
delete-marked row is not in this figure, and the pages the walk visited
were not read in this rep.** That reading (order §6, S0's "pages visited")
is cut to S1: archive commit `85a8b43` adds `rows_examined`, `pages`,
`page_reads` and `cpu_us` to the collector's `sys.statement_stats` read.
The 68.5 visible rows a use under `LIMIT 1` are themselves unexplained:
unverified, read with S1's `pages` figure.

## 2. Hypotheses after S0

| | status | evidence |
|---|---|---|
| H1 | **holds** | completed / queued 0.546; queue empty at 3 of 600 one-second samples |
| H2 | **holds** | 54.0 % of worker time in `oc_new_order` waits, whole window |
| H6 (new) `[design]` | open, read in S1 | The fall in Delivery completions inside the window (120 to 47 a second) follows the delete-marked rows the walk passes. Refuted if, in S1's `PURGE` arm, the last minute's completions stay below two thirds of the first minute's |

**What S1 needs from S0**:
- the counter (built, `3a3763e`);
- the collector's `pages` (built, `85a8b43`), and `sys.relation_stats`' `est_delete_marked`, `leaves`, `leaf_divisions` (`475efdb`);
- for H6, a per-minute reading of the oldest-order statement's mean. The
  collector snapshots only at the window's ends, so S1 adds a 60 s
  snapshot of `sys.statement_stats` for that one shape, or reads it from
  the queue series against a `PURGE` arm.

## 3. What this reading is not

- **One rep, discarded by the archive's guard**. 581 MiB of foreign writes
  were made by another `kds_server` on the host, not this run's, against
  the guard's 256 MiB limit, at 0.05 foreign cores. The retry was stopped
  for the stage's time budget. Of the figures both read (§1.1), NOPM, the
  Delivery p90 and the losses a Delivery sit within r2's three reps;
  Deliveries completed (42,566 against 44,735 to 45,503), completed /
  OrderStatus (0.548 against 0.573 to 0.599) and districts skipped (7,630
  against 7,744 to 7,970) sit below them. It is a diagnostic reading, not an archive
  case, and nothing is published (order §5a, R1).
- **No change to the engine**, and no suite applies (order §6, S0's gate).
- The time: 33 min of the stage's 25, the rep's drain of the deferred
  queue after the window included (about 8 min). The overrun is the
  drain's, which the budget did not foresee. S1's cells stop the driver at
  the window's end; S1 states how.
