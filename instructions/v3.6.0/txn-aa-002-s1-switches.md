# TXN-AA-002-S1 - the two switches that exist: `--templates only` (C1) and a scheduled `PURGE` (C2), against `mixed`

[measured] Three arms of C02's `DBC-C02-ICR-KDS-0013` (1 warehouse, 16
terminals, 4 delivery workers, `cores = 8`, `group`, `disk_queue = ring`),
one rep each, run back to back in the order M, P, O from 2026-12-04
11:35:31 to 11:53:28 UTC (`s1.progress`). Taken on worktree `wf-txn-aa-002`
at `4e066de72` (`v3.6.10-10-g4e066de72`) with the engine unchanged: the
archive config's binary `kds_server-v3.6.10`. Driver and collector:
archive branch `txn-aa-002-s0-counters` at `c574a7a` (§3). Method
`DEV-GATED` as cut for the stage's budget (§4): probe 1 read 71,980
syncs / 6 s, under the gate's 73,332; probe 2, after another 90 s idle,
read 79,852 and passed. Every arm's guard read it clean (foreign CPU 0.046
to 0.071 cores, foreign writes 2.7 to 9.0 MiB), and each passed the four
consistency conditions. Raw output, outside the tree:
`~/bench-runs/dpa/runs/20261204-0{63531,64131,64730}-smoke/DBC-C02-ICR-KDS-0013/rep1/`;
the figures are `~/bench-runs/txn-aa-002/analyze_s1.py`'s. The measure lock
was granted at once.

| arm | what | run |
|---|---|---|
| **M** | `mixed`, as S0 | `20261204-063531` |
| **P** | `mixed`, and a side session that every 10 s purges each district's delivered range (C2) | `20261204-064131` |
| **O** | `--templates only`: Delivery as one `CALL oc_dl` a district (C1) | `20261204-064730` |

Tags as in the order: `[measured]`, `[source-read]` at `4e066de72` (whose
`src/` is the order's), `[derived]`, `[assumed]`.

## 0. What S1 found

1. **`PURGE` on a schedule closes the deficit over the 210 s window and
   costs the terminals no throughput** `[measured]`. Completed / queued
   0.868 in M, **0.980** in P; Delivery p90 24.0 s in M, **3.34 s** in P;
   NOPM 88,940 and 88,970. One rep each, so no spread is read (§2, H5).
2. **`PURGE` does not stop the walk's growth** `[measured]`. Inside P the
   oldest-order read still rose from 0.208 to 0.476 ms (client, first and
   last 30 s), while the relation's delete-marked rows read 8,703 at the
   window's end (305,929 in M). Only the window's two ends were read;
   `[derived]` between rounds they rise by about one round's deletes
   (273,059 / 21, about 13,000). The read visited **158 pages a call in
   P against 208 in M**. **Within P a purge does not lower the read at all**:
   its mean in the 3 s after each of rounds 2 to 21 is 1.04 times the 3 s
   before (0.340 against 0.326 ms), and by the second of the 10 s period
   it lies flat at 0.325 to 0.353 ms. H3 is refuted by the order's own
   method (§2).
   `[source-read]` A purge retires a slot and keeps its directory entry,
   and a leaf is rebuilt only when an insert fills it
   (`docs/spec/heap-and-tuple.md` §4.1c, "A purged leaf takes its keys
   back"; KG-060). `[derived]` A district's keys only ascend, so a leaf
   below its insert point is never filled again and stays in the chain
   with its retired slots. `[assumed]` That the walk's cost follows these
   leaves rather than the delete-marked rows in them, and that they are
   the 158 pages: the leaf chain was not dumped.
3. **One transaction a district (C1) removes the wait and costs 14 % of
   NOPM** `[measured]`. In O, `oc_new_order`'s lock waits were 1.0 s,
   0.1 % of the workers' time (410.5 s, 48.9 %, in M), no race was lost,
   and Delivery kept up: 0.997, p90 0.42 s. But **NOPM fell from 88,940 to
   76,373** and every terminal type's p50 rose (NewOrder 2.67 to 3.41 ms).
   `[derived]` With no wait to stall it, the walk ran longest here: 0.432 to 1.288 ms
   inside the window, 23.8 % of the workers' time. H4 is refuted on its
   NOPM clause (§2). `[assumed]` Where the terminals' 14 % went is not
   read here. The arm differs from M in Delivery, OrderStatus and
   StockLevel (order §2, C1).
4. **The hold is the larger share; the walk grows beside it**
   `[measured]`. In M the `DELETE` took 49.4 % of the workers' time and
   the walk 14.9 %, against 54.4 % and 20.1 % over S0's 600 s. M's
   Delivery rate fell from 138.7 to 95.7 a second (first and last 30 s)
   as the walk's mean rose from 0.23 to 0.68 ms. `[derived]` That the
   walk's growth causes the fall is an inference from two series moving
   together.
5. **A `LIMIT 1` walk examines 64 to 80 rows a call (`rows_examined`) in every arm**
   (68.2 M, 64.5 P, 79.9 O; 69.2 in the smoke on a near-fresh base). It
   does not follow the delete-marked count, and it is still unexplained:
   cut to S2.

## 1. The readings `[measured]`

### 1.1 Driver (`driver.json`), 210 s window

| figure | M | P | O |
|---|---|---|---|
| NOPM | 88,940 | 88,970 | **76,373** |
| Deliveries queued / completed | 28,031 / 24,324 | 28,073 / 27,524 | 24,231 / 24,148 |
| completed / queued | 0.868 | **0.980** | **0.997** |
| Delivery p50, p90, p99 | 5.45, 24.01, 30.05 s | 1.17, 3.34, 5.11 s | 0.05, 0.42, 1.04 s |
| lost races a Delivery | 2.22 | 2.11 | 0 |
| districts skipped (lost 5 times) | 3,191 | 3,039 | 0 |
| queue at the window's end | 3,703 | 545 | 76 |
| Delivery completions a second, per 30 s | 138.7, 143.9, 128.9, 99.2, 110.1, 94.3, 95.7 | 130.0, 134.8, 135.1, 134.0, 138.8, 127.5, 117.2 | 122.9, 140.9, 110.9, 125.4, 97.1, 114.5, 93.1 |
| NewOrder p50 / p99 ms | 2.67 / 22.40 | 2.61 / 22.74 | 3.41 / 24.96 |
| Payment p50 / p99 ms | 3.59 / 27.20 | 3.40 / 26.03 | 3.95 / 31.89 |
| OrderStatus p50 / p99 ms | 0.49 / 14.34 | 0.49 / 16.81 | 0.62 / 15.08 |
| StockLevel p50 / p99 ms | 1.41 / 12.57 | 1.38 / 12.98 | 1.69 / 12.83 |
| failed | 0 | 0 | 3 (`oc_pay` refused, rolled back) |

In O the queue held fewer than 80 throughout. Its completions follow what
was queued, and O's terminals queued 14 % fewer.

### 1.2 The oldest-order read

| figure | M | P | O |
|---|---|---|---|
| client mean per 30 s, ms | 0.230, 0.321, 0.400, 0.589, 0.552, 0.681, 0.680 | 0.208, 0.243, 0.318, 0.332, 0.356, 0.432, 0.476 | 0.432, 0.531, 0.708, 0.823, 1.041, 1.165, 1.288 |
| engine mean (`statement_stats`), ms | 0.425 | 0.297 | 0.740 |
| share of the workers' 840 s | 14.9 % | 11.7 % | 23.8 % |
| pages a call | 208.0 | 158.3 | 207.2 |
| rows examined a call (`rows_examined`) | 68.2 | 64.5 | 79.9 |
| CPU a call, µs | 359 | 259 | 594 |

The client figure is `oldest_calls_1s` and `oldest_us_1s`. It covers every
Delivery's read whenever that Delivery was queued, timed by the second it
ended in.

### 1.3 `oc_new_order` (`sys.relation_stats`, end less start)

| figure | M | P | O |
|---|---|---|---|
| deletes in the window | 240,708 | 273,059 | 241,487 |
| purged in the window | 0 | 321,034 | 0 |
| delete-marked at start / end (deletes less purged since mount) | 65,221 / 305,929 | 56,678 / 8,703 | 61,718 / 303,205 |
| leaves at start / end | 901 / 4,429 | 863 / 2,720 | 837 / 3,863 |
| lock waits, time, share of the workers' time | 53,761, 410.5 s, 48.9 % | 57,714, 348.3 s, 41.5 % | 3,755, 1.0 s, 0.1 % |
| the `DELETE`'s share of the workers' time, its mean | 49.4 %, 1.407 ms | 42.0 %, 1.065 ms | (inside the `CALL`) |

`est_delete_marked` read NULL. That is its contract for a relation no
searched join names (`docs/spec/sys-views.md:514`), so the table derives
the count from the view's `deletes` and `purged`.

### 1.4 The `PURGE` side session (P)

21 rounds and 210 statements, none refused, 5.0 s in all: **23.8 ms a
statement**, 10.95 ms of it CPU (`statement_stats`). That is 0.6 % of the
workers' 840 s, on a fifth connection. Over the window it retired
321,034 rows, more than the 273,059 deleted, because its first round also
took the ramp-up's rows.

## 2. Hypotheses after S1

| | status | evidence |
|---|---|---|
| H3 | **refuted** | The order's method, in one run: in P the mean after a round is 1.04 of the mean before it (3 s each side, rounds 2 to 21), not under half. Across runs P's mean is 0.70 of M's (0.297 against 0.425 ms), which a purge's effect on the walk is not shown to cause (§0.2) |
| H4 | **refuted** on its NOPM clause, one rep | Deficit closed (0.997, p90 0.42 s). NOPM 76,373 against M's 88,940, -14.1 % in one rep; no spread of this window exists (S0's are not comparable, §4) |
| H5 | **holds on the deficit at 210 s; the terminals' clause is unread** | 0.980 and p90 3.34 s, NOPM +0.03 %. No spread exists for "above A's spread" with one rep. OrderStatus p99 rose 14.34 to 16.81 ms (+17 %), NewOrder p99 +1.5 %, StockLevel p99 +3.3 %, Payment p99 -4.3 % |
| H6 | **not refuted, restated** | Per minute, as the census names it (minute 3 of the window's 3.5 against minute 1): P 1.006, M 0.723, O 0.802; P's is above the two thirds that refutes it. But P's walk still grew 2.3 times, so the fall follows the walk's length in leaves, which `PURGE` slows and does not stop. Whether P holds 0.98 over a 600 s window is unread |
| H2 | consistent | M: 48.9 % of the workers' time in `oc_new_order` waits over 210 s |

**For S2** `[derived]`: the deficit is the hold (H2) lengthened by the walk
(§0.4), and:
- C1 removes the hold and costs throughput;
- C2 bounds the delete-marked rows but not the leaves the walk passes.

A remedy that reaches the walk must pass or remove the leaves that a
purge emptied. That is the order's C3 (a leaf passed whole) or a leaf
unlinked once empty; neither frees a key. The 64 to 80 rows a
`LIMIT 1` call examines are a second lead on the walk's cost.

## 3. The driver change (archive branch, not its `master`)

`c574a7a` on `txn-aa-002-s0-counters`, on top of S0's `475efdb`:
- **Nothing is served after the window.** `DeliveryQueue::pop` checks
  `stop` before it takes a request. What is left is the queue's last
  sample, and the run no longer works the backlog off after the window
  (S0's 8 minutes).
- **The oldest-order read is timed by the client per second**
  (`series.oldest_calls_1s`, `oldest_us_1s`), in both Delivery forms.
- **`OLTPC_PURGE_EVERY_S`**, unset by default, KDS only, starts the C2
  side session. From the window's start, every N seconds, it reads each
  district's oldest order and runs `PURGE FROM oc_new_order WHERE no_key
  BETWEEN <district low> AND <oldest - 1>`. The window ends below the
  oldest order the session sees, so a Delivery's undecided delete is
  never in it. Its counts are in `driver.json`'s `purge`. It changes no
  statement and no worker of either engine (R4). At `c574a7a` the side
  session stopped on `stop`, which is set just after the window's end, so
  a round could start past the end and overlap the collector's end
  snapshot. P read 21 rounds (window starts 0 to 200 s), so none did. The
  stage's review bounded the rounds by the window's end instead, and
  refuses `OLTPC_PURGE_EVERY_S=0`: archive `c3eac14`, built, not run in a
  measured arm.

A 30 s smoke of P before the cell (`20261204-063106-smoke`) confirmed
that `PURGE` is admitted on this connection. Its only figure read here is
§0.5's 69.2 rows examined a call.

## 4. What this reading is not, and what was cut

- **One rep an arm, 45 s ramp-up and a 210 s window**, not the case's
  120 s and 600 s, to fit the stage's 25 minutes. The measurement took
  24 minutes: 11:29 to 11:31 the driver build and the smoke, 11:32:19 to
  11:53:28 the cell. Cut, and read nowhere here: the 600 s window, in
  which S0 saw the Delivery rate fall for ten minutes; a spread for H4's
  and H5's clauses; and interleaving beyond one M, P, O pass.
- **`DEV-GATED` as cut**: the 90 s idle and the probe ran once before the
  set, not before each arm. `run.py --idle 90`, after the base's restore,
  stood between the arms. CLA's proposal, adopted under auto gate (runner
  run 1796383716238).
- **The figures are not comparable with S0's** except as shapes: the
  window is 210 s, not 600 s, and nothing is served after it.
- No change to the engine. No suite applies (order §6, S1's gate). This
  is a diagnostic reading, not an archive case, and nothing is published
  (order §5a, R1).
