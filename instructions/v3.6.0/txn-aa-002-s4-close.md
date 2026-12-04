# TXN-AA-002-S4 - the close: a scheduled `PURGE` over the 600 s window

Written 2026-12-04 on worktree `wf-txn-aa-002` at `52d6f4f6f`
(`v3.6.10-13-g52d6f4f6f`). Order:
`workorder-txn-aa-002-why-delivery-falls-behind.md`. The engine is
unchanged since the order's base `b1f140d00`, and the server run is the
archive's `kds_server-v3.6.10`, as in S0 and S1.

| Stamp | |
|---|---|
| Method | `DEV-GATED` as S1 cut it (order §5a): 90 s idle, the lone-syncer probe once before the arm (82,000 syncs / 6 s against the 73,332 gate), then `run.py --idle 90` after the base's restore |
| Cell | C02 `DBC-C02-ICR-KDS-0013`, `mixed`, one rep, 45 s ramp-up, **600 s window**, `OLTPC_PURGE_EVERY_S=10` (arm P of S1) |
| Driver | archive branch `txn-aa-002-s0-counters` at `c3eac14` (S1's review: the side session bounded by the window's end) |
| Run | `~/bench-runs/dpa/runs/20261204-072142-smoke/DBC-C02-ICR-KDS-0013/rep1-discard1/`, outside the tree; analysis `~/bench-runs/txn-aa-002/s4.analysis.txt` from `analyze_s1.py` |
| Time | 12:20:05 to 12:34:20 UTC; no wait for `mlock measure` (the lock was taken at once) |
| Guard | **discarded**: 2,504 MiB of foreign writes against the 256 MiB limit, 2,089 MiB of it another `kds_server`'s, while this session held `mlock measure`. Kept as a diagnostic reading, as S0's rep was; nothing is published (order R1) |

## 0. What the close read

**A `PURGE` every 10 s does not hold Delivery at 0.98 over the 600 s
window** `[measured]`, one discarded rep. Completed / queued **0.801**
(62,317 of 77,835); S1's 210 s window read 0.980. The deficit opens
after S1's window would have ended: the queue held under 1,300 for the
first 270 s (915 at 210 s), then grew to 15,514 at the window's end.

| | S1 P, 210 s | **S4 P, 600 s** | S0 M, 600 s (other driver) |
|---|---|---|---|
| completed / queued | 0.980 | **0.801** | 0.546 |
| Delivery p50 / p90 / p99 | 1.17 / 3.34 / 5.11 s | 9.23 / 75.28 / 119.49 s | 49.6 / 214.8 / 265.4 s |
| NOPM | 88,970 | 87,232 | 87,538 |
| Delivery completions a second, first and last 30 s | 130.0 and 117.2 | 130.2 and 67.0 | 120 and 47 (first and last minute) |
| oldest-order read (client mean), first and last 30 s | 0.208 and 0.476 ms | **0.235 and 0.958 ms** | - |
| pages a call (engine) | 158.3 | **245.6** | 208 (S1's M, 210 s) |
| `oc_new_order` leaves, window start and end | 863 and 2,720 | **700 and 5,902** | - |
| delete-marked rows, window start and end | 56,678 and 8,703 | 45,918 and 6,604 | - |
| `oc_new_order` lock waits, share of the workers' time | 41.5 %, mean 6.03 ms `[derived]` | 48.9 %, mean 8.39 ms | 54.0 % |

- S0's column is a shape only: its driver (`d27964b` with S0's counters,
  `3a3763e`) served the backlog after the window, and its oldest-order
  read is not timed by the client; S1 and S4 share `c574a7a`'s counting
  (S1 record §3). S1's lock-wait mean is 348.3 s over 57,714 waits (S1
  record §1.3).
- **The p90 of 75.28 s is not read as Delivery's** (order R2): the ratio is
  under 0.98, so 15,518 queued requests are in neither the count nor the
  percentiles, and the driver's `rt90_ok` true is not a pass.

## 1. What it settles

1. **S2 §6.4, read once on a discarded rep: (a) does not hold 0.98 at
   600 s** `[measured]`. The
   purge keeps the delete-marked rows near zero (6,604 at the end) while
   the relation's leaves grow 8.4 times (700 to 5,902) and the walk with
   them (245.6 pages a call over the window against 158 in S1's 210 s).
   That is KG-520 at the window's length: what grows is leaves, which no
   purge removes.
2. **H3 again, in-run**: the read in the 3 s after a round is 0.99 of the 3 s
   before it (0.541 against 0.546 ms, 59 rounds); flat across the 10 s
   period (0.505 to 0.577 ms).
3. **The rate falls by minute as in S0**: Delivery completions 8,096 in the
   first minute, 3,966 in the tenth, 0.490 of it (S0's M: 120 to 47 a second).
   `[assumed]` What a Delivery's hold gains from the walk's growth is the
   same as S2 §1.4: the `DELETE`'s mean is 1.570 ms here, its waits 48.9 % of
   the workers' time.
4. **The purge itself is cheap** `[measured]`: 600 statements in 60
   rounds, none refused (the driver; `statement_stats` counted 599), 20.9 ms a statement, 8.9 ms CPU, 0.5 % of the workers' time
   (S1: 23.8 ms, 0.6 %).

**What it does not change**: Q3 stays (a), the order's decision. The
remedies that reach the leaves, TXN-AA-002's C3 and a leaf unlink, are
`[quiet-wrong]` and the operator's own (R6); this reading is their
evidence, not their mark. C02's Delivery figures are not read as the
engine's while the ratio is under 0.98 (order §8).

## 2. The overhead A/B

**Not executed, and none applies**: no build input moved between the
opening commit `abac23807` and the closing commit, so an A/B of the two
would run one binary twice (`git diff --stat abac23807 HEAD -- src include
tests CMakeLists.txt cmake` is empty). The close's measurement was spent on
the reading above (S2 record §5).

## 3. What was cut, and what this reading is not

- **One discarded rep.** The guard named foreign writes that `mlock
  measure` did not hold off (another `kds_server`, 2,089 MiB). The figures
  the conclusion rests on are the engine's own counts (leaves, pages a
  call, delete-marked rows), which follow the rows inserted and deleted,
  and the ratio, which a foreign writer can lower: it is read as a
  diagnostic, not as the engine's figure; the latencies are read as
  shapes only.
- **Cut for the milestone's 80 minutes** (S0 33 min, S1 24 min, S4's build
  and suite 5 min, 12:15:03 to 12:19:55 UTC, this cell 14 min: 76 minutes): the M arm at 600 s (S0's
  stands beside it as a shape), the case's 120 s ramp-up (45 s here, as
  S1), a second rep and a spread, and a re-run after the discard.
- `[assumed]` That the 245.6 pages a call are the leaves `PURGE` left in
  place: the leaf chain was not dumped (as in S1).
