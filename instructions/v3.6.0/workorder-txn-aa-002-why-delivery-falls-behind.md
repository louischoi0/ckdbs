# Work order TXN-AA-002 - why Delivery falls behind at one warehouse: four workers waiting on one oldest order, and the walk that finds it

Status: **OPENED 2026-12-04 in workflow mode** (runner run 1796380875204,
auto gate on) on worktree `wf-txn-aa-002` from `abac23807`; Q0 is (b) by
the operator's run word, Q1 and R1's restatement are CLA's proposals
adopted under auto gate (§5a). Stages landed: see §9. **CLOSED
2026-12-04 at S4**: nothing built in the engine; over 600 s a scheduled
`PURGE` holds Delivery at 0.801, not 0.98 (`txn-aa-002-s4-close.md`),
the walk's growth in leaves is KG-520.

Written 2026-12-04 by CLA in a claude.ai
session on `txn-aa-002-delivery-falls-behind`, a branch of the session's
clone, from `b1f140d00` (`origin/dev`, `v3.6.10-8-gb1f140d00`), documents
only, on the operator's words of 2026-12-04, given in Korean and rendered
here (`raft-marks-2026-12-04.md` §18): *"For now, take this over and write a
milestone that deals with the Delivery p90 spike."* and *"And investigate
the request-completion asymmetry that appears only in kdbs."*

**Follows TXN-AA-001** (`workorder-txn-aa-001-what-a-contended-row-waits-for.md`,
open, S0 landed): that order's census named a queue relation's delete-marked
rows as its F3 and left them to its S3, H5 and Q3, on paper. This order
takes those three over, with the reading below that the larger share of a
Delivery's time is not the walk (`rule-document-ids.md` §2.3, §2.4).
Whether TXN-AA-001's S3 is thereby withdrawn is Q6.

**Nothing was built, run or measured for this file.** Every figure is
quoted from the perf archive (`louischoi0/df-perf-archive`) read at
`d1e0cef`, from the file named beside it, or is arithmetic over such
figures; every source statement is read in the tree at `b1f140d00`, whose
`src/` and `include/` are those of `d6b8084df` (`v3.6.11`, `origin/main`).

Inside this file `S0`, `R1`, `Q1` are `TXN-AA-002-S0`, `-R1`, `-Q1`.

Tags: `[operator]` the operator's word; `[measured]` quoted from the
archive, with its file; `[source-read]` read in the tree, with `path:line`
at `b1f140d00`; `[derived]` arithmetic over quoted figures; `[design]`
CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a wrong choice
turns a correct answer into a wrong one with no error.

Related: `txn-aa-001-s0-census.md` §2, §5; `docs/spec/heap-and-tuple.md`
§4.1c, §7.1; `docs/spec/txn.md` §4.3, §5; `docs/rules/keystoneid-invariant.md`
(K1); `docs/inflight/known-gaps.md` KG-059, KG-060; `bench/README.md` ("What
a change is judged by"); the archive's `harness/oltpc/src/oltpc.rs` and
`tmpl.rs`.

## 0. What TXN-AA-002 is

`[measured]` In the archive's C02 (1 warehouse, 16 terminals, 4 delivery
workers, `cores = 8`, `group`) the case `DBC-C02-ICR-KDS-0013` (v3.6.10,
provisional, 2 repetitions) is the only one in which **Delivery completes
fewer requests than were queued**: 53,588 and 54,622 Deliveries against
79,304 and 78,067 OrderStatus, a type with the same 4 % of the mix
(`raw/<rep>/driver.json`). Its Delivery p50 is 38.8 s and 25.9 s, its p90
156 s and 139 s, against the 80 s the benchmark allows. Every other C02 case
- KDS v3.6.4 with and without templates, PostgreSQL 17 - completes 0.99 to
1.02 Deliveries an OrderStatus.

`[derived]` **This is one finding, not two**: the p90 is the time a request
sits in the driver's deferred queue, and it sits there because four workers
finish 89 Deliveries a second where about 132 are queued (§1.2). The
asymmetry the operator asked about and the p90 are the same deficit.

`[measured]` `[derived]` **Two things make a Delivery cost 44.8 ms, and the
larger is not the walk**:

1. **A worker waits for a row another worker has already deleted**: 53.5 %
   of the workers' time is in `DELETE FROM oc_new_order WHERE no_key = ?`,
   19.8 % of which delete nothing; the last 4 s of the run hold 457 `X` waits
   of 21.3 ms mean on one relation, 61 % of the workers' time (§1.3).
2. **The walk for a district's oldest order passes its delivered orders**:
   20.4 % of the workers' time, 0.91 ms a statement against 0.21 ms in the
   same run's ramp (§1.4).

The census of TXN-AA-001 put Delivery's p50 "behind a queue relation's
delete-marked rows" (its §0, F3). **This order restates that**: the walk is
the smaller share, and it lengthens the larger one, because a loser waits
for the holder's whole transaction and the holder's transaction is ten
walks long (§1.5).

This order measures first, with two switches that already exist (§2, C1 and
C2), and builds nothing in the engine before those readings (R5).

## 1. What was read

### 1.1 The cases `[measured]`

`cases/DBC-C02-ICR-<case>/r1/raw/<rep>/driver.json`, counts over the 600 s
window; statement costs from `collect.json`'s `statement_stats`, end minus
start.

| case | engine, mode | Delivery / OrderStatus commits | Delivery p50 | p90 | districts skipped | oldest-order `SELECT` | its `DELETE` |
|---|---|---|---|---|---|---|---|
| `PGS-0001` (3 reps) | PostgreSQL 17, explicit | 1.00 - 1.01 | 2.6 - 2.7 ms | 13.9 - 14.7 ms | 4.2 % | not read | 0.125 ms (TXN-AA-001's census) |
| `KDS-0012` rep 1 | v3.6.4, templates off | 1.02 | 16.4 ms | 28.6 ms | 8.3 % | 0.315 ms | 0.327 ms |
| `KDS-0011` rep 1 | v3.6.4, `mixed` | 1.00 | 23.6 ms | 355.7 ms | 12.7 % | 0.531 ms | 0.870 ms |
| `KDS-0013` rep 1 | v3.6.10, `mixed`, `disk_queue = ring` | **0.68** | **38.8 s** | **156 s** | 19.8 % | 0.913 ms | 2.395 ms |
| `KDS-0013` rep 2 | the same | **0.70** | **25.9 s** | **139 s** | 19.6 % | 0.881 ms | 2.330 ms |

- **Delivery is explicit in every KDS case here**: under `mixed` only
  NewOrder and Payment are `CALL`s (`harness/oltpc/src/tmpl.rs:59-66`), so
  a Delivery is one transaction over the ten districts: per district the
  oldest-order `SELECT`, the `DELETE`, and five more statements where the
  `DELETE` took a row (`oltpc.rs:847-880`).
- **The four workers serve one warehouse**, each visiting districts 1 to 10
  in that order (`oltpc.rs:854`).
- **The percentiles are of completed requests only**: a Delivery counts
  when it was queued and completed inside the window (`oltpc.rs:1123-1128`,
  `:1148`). `[derived]` About 25,700 requests of `KDS-0013` rep 1 are in
  neither the count nor the percentiles, so 156 s understates the p90 of
  what was queued.

### 1.2 The deficit `[derived]`, `KDS-0013` rep 1

- 4 workers x 600 s over 53,588 Deliveries is **44.8 ms a Delivery**, 89 a
  second.
- Queued: the mix gives Delivery the 4 % it gives OrderStatus and
  StockLevel (`oltpc.rs:414-421`), which committed 79,304 and 79,518: about
  **132 a second**. `[assumed]` The driver records no count of queued
  requests; S0 asks for one.
- **Why `KDS-0013` and not `KDS-0011`**: the device was quick on
  `KDS-0013`'s day (TXN-AA-001's census §1), the terminals finished 1.84
  times the NewOrders (894,955 against 486,114), and so queued 1.83 times
  the Deliveries, while a Delivery cost more, not less. `KDS-0011`'s workers
  spent 607.8 s of their 2,400 s in the two statements above; `KDS-0013`'s
  spent 1,773.8 s. Past the point where the workers are never idle the
  queue only grows.
- `[assumed]` That PostgreSQL holds at `KDS-0013`'s rate: the operator's
  "about 95,000" case is not in the archive at `d1e0cef`. At 2.7 ms a
  Delivery its four workers have room for some 1,480 a second.

### 1.3 A worker waits for a row another worker deleted `[measured]`, `[derived]`

- **536,187 `DELETE`s, 430,220 of which took a row** (the count of the
  statement that follows only a taken row, `SELECT o_c_key ...`). 105,967
  deleted nothing, 19.8 %, which is the driver's `districts_skipped`
  (105,915): **a skipped district is a lost race, not an empty district.**
- **The `DELETE`s took 1,284.3 s, 53.5 % of the workers' 2,400 s.**
  `[derived]` Were all of it the losers', a loss costs 12.1 ms; an upper
  bound.
- **`sys.lock_waits` at the run's end** (`collect.json`, `engine_end`; the
  view is a ring of 32,768, the last 4.0 s of 4.90 M waits): 457 granted
  `X` waits on the tuples of one relation (`rel_oid` 4052), **mean 21.3 ms,
  p50 17.7 ms, p90 36.9 ms, max 88.1 ms**, 9.75 s in all against 16.0
  worker-seconds: 61 %. Rep 2: 628 waits, mean 16.9 ms, 10.59 s.
  `[assumed]` That 4052 is `oc_new_order`: the workload's only `DELETE` is
  that relation's, and an `INSERT` of a new key does not wait; the oid's
  name was not read.
- `[source-read]` **Why a loss costs the holder's transaction.** A writer
  meeting an undecided holder waits for its decide (`docs/spec/txn.md` §5,
  "Detection is followed by a wait, not a refusal"). Worker A deletes
  district d's oldest order and holds its `X` until A commits, after its
  remaining districts. Worker B, behind A, reads the same row - A's delete
  is undecided, so B's snapshot still holds the row - asks `X`, parks until
  A commits, runs again and deletes nothing. B has spent A's remaining
  transaction and delivered no order.
- `[derived]` **The same shape costs PostgreSQL little because its
  transaction is short**: 4.2 % of districts skipped at 2.7 ms a Delivery.
  The wait is the driver's shape; its length is the engine's.

### 1.4 The walk passes the delivered orders

- `[measured]` The statement is `SELECT no_key FROM oc_new_order WHERE
  no_key >= ? AND no_key <= ? ORDER BY no_key LIMIT 1` over one district's
  key range (`oltpc.rs:366`, `:856`); `o_key = d_key * 10,000,000 + o_id`,
  so a district's delivered orders are the low end of its range.
- `[source-read]` **Every slot is visited and classified**
  (`src/exec/step_vm.cpp:3059-3068`): a delete-marked row whose deleter the
  view sees is `kNoVersion` (`include/kds/txn/visibility.hpp:64-69`) and the
  walk goes on. A deleter at or above the window's floor costs a latched
  lookup (`visibility.hpp:79-83`); the memo that spares it is per writer
  (`:93-99`), and a district's delivered orders each have their own
  deleter.
- `[source-read]` **Nothing retires the row but `PURGE`**
  (`docs/spec/heap-and-tuple.md:371`, §4.1c; KG-059): no unasked purge of a
  user relation exists.
- `[measured]` **The cost rises inside a run**: the statement's mean over
  the 120 s ramp against its mean over the 600 s window is 0.208 to
  0.913 ms (`KDS-0013` rep 1), 0.185 to 0.881 ms (rep 2), 0.104 to
  0.531 ms (`KDS-0011`), 0.065 to 0.315 ms (`KDS-0012`).
- `[derived]` Set against the delivered orders a district holds at the
  window's middle (the ramp's deliveries taken at the window's skip rate),
  the three cases give 14 to 26 ns a passed row.
  `[assumed]` That this is the walk and not the latch or the run queue: no
  pages-visited figure was read and no `PURGE` A/B was run. It is H3.
- **The walk's share is 489.5 s, 20.4 % of the workers' time**, and ten
  walks, 9.1 ms, of every Delivery's hold.

### 1.5 How the two meet `[derived]`

A holder's transaction is ten districts long, and each district begins
with the walk. The walk's growth lengthens every hold; a longer hold is a
longer wait for each loser; workers that are never idle run closer
together and lose more often (8.3 %, 12.7 %, 19.8 % skipped as the Delivery
rate rose across the three cases). **Which of the two a remedy must reach
is not known from these files**, and is what S1 reads.

### 1.6 What is not verified

1. The count of Deliveries queued (§1.2).
2. That `rel_oid` 4052 is `oc_new_order` (§1.3).
3. The `X` waits over the whole window: the ring holds the last 4 s.
4. That the walk's cost is the delete-marked rows (§1.4).
5. When, inside the window, the queue began to grow: no per-second series
   of Delivery completions was read.
6. PostgreSQL at `KDS-0013`'s rate (§1.2).
7. Every candidate's gain. None was run.

## 2. The candidates `[design]`

Two exist today and need no engine build:

- **C1 - one transaction a district.** The driver's `--templates only`
  sends Delivery as one `CALL oc_dl` a district (`tmpl.rs:119-128`,
  `oltpc.rs:885-941`): the hold is one district's work, so a loss costs one
  district's, not the holder's remaining nine. It reads how much of the
  deficit is the hold's length. It also moves NewOrder's and Payment's
  shape only where `mixed` already had them, so the arms differ in Delivery
  and the two read-only types.
- **C2 - `PURGE` of the delivered range, on a schedule.** `PURGE FROM
  oc_new_order WHERE no_key BETWEEN <district's low> AND <last delivered>`
  (`heap-and-tuple.md` §4.1c), a district at a time, from a side session
  every N seconds. It reads H3, and what the statement that exists already
  buys. Its own cost is part of the reading: it takes the relation's `IX`,
  polls a horizon for up to 1 s, and frees leaf space only when the leaf
  next fills (KG-060).

Three would be engine work, and none is proposed before S1:

- **C3 - a walk that passes a leaf whose every slot is delete-marked and
  resolved for every reader, without visiting its slots.** Frees no key, so
  K1 is not touched. It needs a per-leaf fact that says so, and
  `[quiet-wrong]`: a fact set on a write path, or read by a view the
  horizon does not cover, hides a row a reader is entitled to. The leaves
  are still visited, so the walk still grows with the run, at a leaf's
  cost in place of a slot's.
- **C4 - delete-marked rows retired unasked once no reader can see them.**
  The remedy that bounds the walk. It widens K1's one exception (hard
  invariant 11) and owes the keyed tombstone KG-059 names; the operator's
  own word, not adoptable on a go-ahead.
- **C5 - a locking read that passes a held row** (`SKIP LOCKED`). Named so
  that it can be ruled on, and not proposed: `FOR UPDATE` is the one
  locking clause (`parser-v2.md` I11a), and the driver's statement would
  change for both engines.

TXN-AA-001's C2 (a release that wakes the first waiter) is that order's;
four workers on one row are among its waiters, and its reading at C02
should state Delivery's figures beside the terminals'.

## 3. The hypotheses `[design]`, and what would refute each

| | hypothesis | read by | refuted if |
|---|---|---|---|
| H1 | The asymmetry is a capacity deficit: Deliveries queued exceed Deliveries completed by the count the percentiles leave out, and the workers are never idle | a queued count in `driver.json`; the workers' idle time | queued is within 2 % of completed, or the workers idle a tenth of the window |
| H2 | More than half of the workers' time is `X` wait on `oc_new_order` behind another worker, over the whole window | `sys.lock_waits` summed by relation and mode over the window, or sampled every 4 s | under a third |
| H3 | The oldest-order walk passes every delivered order of its district | the statement's mean before and after a `PURGE` of the delivered range, in one run | the mean after the `PURGE` is above half the mean before it |
| H4 | With C1 the deficit closes: completed / queued at or above 0.98 and Delivery's p90 under 80 s, at no loss of NOPM | the archive's harness, `mixed` against `only`, interleaved | either figure is missed, or NOPM falls below `mixed`'s spread |
| H5 | With C2 the deficit closes in `mixed`, and the `PURGE` costs the terminals nothing they can read | the same harness, with and without the side session | either figure of H4 is missed, or any type's p50 or p99 rises above A's spread |

## 4. Rules

- **R1. This session and its host measure nothing.** C02's cell is
  `cores = 8` with 16 terminals beside it; every reading is the archive's
  harness's on the measurement host (TXN-AA-001-R2), under
  the method the operator names when the stage opens (`CLAUDE.md`, "A
  measurement names its method"). Until a reading exists the stage's record
  says **"C02 A/B not executed"**.
- **R2. The bar is `bench/README.md`'s, with Delivery's own two figures
  beside it**: throughput, each type's p50 and p99, the waits by class;
  and for Delivery the ratio completed / queued and the benchmark's
  `rt90_ok`. A figure of completed requests alone is not read as a p90
  where the ratio is under 0.98 (§1.1).
- **R3. No hard invariant moves.** Nothing here frees a key, rebinds an id
  or moves a row; C4 is written as an item for the operator's own word.
- **R4. The driver is the archive's, and a change to it is made for both
  engines.** This order asks for one counter (Deliveries queued) and uses
  two switches that exist; the workers' number and their district order
  are not changed for the judging cell (Q4).
- **R5. The premise is read before anything is built** (`CLAUDE.md`,
  "Re-measure a premise before building the fix"): S2 and S3 do not start
  before S1's readings.
- **R6. `[quiet-wrong]` items are not adopted on a standing go-ahead**: Q3
  (b)'s per-leaf fact and Q3 (c) wait for the operator's own mark.
- **R7. A switch added by this order defaults to today's behaviour**, and
  a default moves only on a C02 reading under R2 and the operator's word.

## 5. Items for the operator (TXN-AA-002-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 and S1, the readings; (b) through the close | (a): what is built depends on S1 | **(b)** `[operator]`, runner run 1796380875204 (§5a) |
| Q1 | The method S1 runs under | `DEV-GATED`, `DEV-FIXED` at a level, `DEV-ASIS` | `DEV-GATED`: the deficit appeared on a quick device, and a slow one hides it | **`DEV-GATED`**, CLA's proposal, adopted under auto gate (runner run 1796380875204), at S0's opening (§5a) |
| Q2 | What "Delivery keeps up" is | (a) completed / queued >= 0.98 and p90 <= 80 s; (b) the benchmark's 80 s alone | (a) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736053), at S2 (§5a) |
| Q3 `[quiet-wrong]` | What the engine does for a queue relation's delete-marked rows (taken over from TXN-AA-001-Q3) | (a) nothing new: `PURGE` on the operator's schedule, the cost documented; (b) C3, a leaf passed whole; (c) C4, rows retired unasked | read S1 first; (b) and (c) are the operator's own (R6) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736053), at S2 (§5a) |
| Q4 | The delivery workers' shape in the judging cell | (a) as it is: 4 workers, one warehouse, districts in order; (b) one worker a warehouse; (c) districts in a per-worker order | (a): the shape is the same for PostgreSQL, which holds it; `only` is read beside it, not in its place | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736053), at S2 (§5a) |
| Q5 | C5, a locking read that passes a held row | (a) not built; (b) written as its own order | (a) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736053), at S2 (§5a) |
| Q6 | TXN-AA-001's S3 | (a) withdrawn in favour of this order, its H5 and Q3 read here; (b) kept, this order waiting for it | (a) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796386455686), at S4 (§5a) |

## 5a. Marks

- **Q0 - (b), through the close.** `[operator]` The operator's word: the runner run
  1796380875204 asks for the whole milestone, every stage in the order's
  written order.
- **Q1 - `DEV-GATED`.** CLA's proposal, adopted under auto gate (runner run
  1796380875204). As run on the archive's harness: 90 s idle, the
  lone-syncer probe (`~/bench-runs/gf/bin/s1_probe.sh`) at or above 73,332
  syncs / 6 s (90 % of the fresh 81,480), then `run.py --idle 120`, which
  restores the base and idles 120 s before the rep; the probe reads before
  the restore's writes, so the idle after them is the archive's own gate.
- **R1 restated - the measurement host is this host.** `[source-read]` R1
  rests on "this session and its host measure nothing", written in a
  claude.ai session on a 4-core host (TXN-AA-001-R2). This session runs on
  the archive's host itself (`hosts/ICR-01.json`, 24 CPUs; `nproc` 24), with
  the archive's harness at `~/workspaces/db-perf-archive`. **Contradiction
  reported; R1 is read as "every reading is the archive's harness on
  ICR-01, under `mlock measure`, and is not published as an archive case"**
  (the archive's cases are the operator's to add, its `README.md`). CLA's
  proposal, adopted under auto gate (runner run 1796380875204).
- **R4's counter is built on an archive branch, not its `master`**:
  `txn-aa-002-s0-counters` (`3a3763e`) in the archive, worktree
  `~/bench-runs/txn-aa-002/dpa`. It changes no statement and no worker; it
  counts. Whether it reaches the archive's `master` is the operator's. CLA's
  proposal, adopted under auto gate (runner run 1796380875204).
- **S1's cut, to fit its 25 minutes**: one rep an arm (M, P, O), a 45 s
  ramp-up and a 210 s window. `DEV-GATED`'s 90 s idle and probe ran once
  before the set, and `run.py --idle 90` ran before each arm. The driver
  serves nothing after the window, and the C2 side session is the
  driver's opt-in `OLTPC_PURGE_EVERY_S` (archive `c574a7a`; R4, R7). CLA's
  proposal, adopted under auto gate (runner run 1796383716238).
- **Q3 - (a), nothing new in the engine** (`txn-aa-002-s2-decision.md`
  §0, §4). S1's walk costs about 2 µs a leaf whether its slots are
  delete-marked or retired, so retiring rows does not bound it. C3 and a
  variant that unlinks a leaf `PURGE` emptied are priced there as
  candidates for their own orders, both `[quiet-wrong]`, the unlink
  reopening DK-R5 by name. **Auto gate against R6**: (a) adopts no
  `[quiet-wrong]` behaviour, so the run's word and R6 do not meet. (b)
  and (c) still wait for the operator's own mark. CLA's proposal, adopted
  under auto gate (runner run 1796385736053).
- **Q2 (a), Q4 (a), Q5 (a)** (S2 record §4). CLA's proposals, adopted
  under auto gate (runner run 1796385736053). Q6 is left to S4, where
  TXN-AA-001's order receives its pointer.
- **S3's gate under Q3 (a): the review, and the full suite only if a
  build input moves.** §6 reads "review, full suite" for a stage that
  builds what Q3 adopts; under (a) S3 builds nothing (S2 record §5), and
  no build input has moved since the order's base `b1f140d00`, so the
  close's suite (S4) reads the same build inputs a suite here would. CLA's
  proposal, adopted under auto gate (runner run 1796386305695).

- **Q6 - (a), TXN-AA-001's S3 withdrawn in favour of this order.** Its
  H5 is this order's H3, refuted in S1, its Q3 answered here as (a) at S2, and nothing of its
  S3 is left unread here. TXN-AA-001's order carries the pointer, its Q3
  row and its S3 row marked withdrawn. CLA's proposal, adopted under auto
  gate (runner run 1796386455686).

## 6. Stages

Five stages, a large milestone. No group tags are fixed: S0 to S2 land no
build input.

| stage | what | gate |
|---|---|---|
| **S0** | The count: Deliveries queued in `driver.json`; `sys.lock_waits` summed by relation and mode over the window; the workers' time by statement; `rel_oid` 4052 named; the oldest-order statement's pages visited. One C02 run of `mixed`, no change to the engine. H1, H2 | documents and the archive's results; no suite |
| **S1** | The two switches that exist: `mixed` against `only` (C1), and `mixed` with and without the scheduled `PURGE` (C2), interleaved. H3, H4, H5 | the same |
| **S2** | The decision, on paper: which of the walk and the hold a remedy must reach, C3 and C4 priced against S1, Q3 and Q5 proposed | documents only |
| **S3** | What Q3 adopts, behind a setting that defaults to today's behaviour; none if Q3 is (a) | review, full suite |
| **S4** | The close: the readings, the known gaps written, the manual's word on a queue relation and `PURGE`, what waits | the close's suite; the C02 A/B is the measurement host's |

## 7. What TXN-AA-002 does not do

- It does not move a default, a hard invariant or the superblock version.
- It does not free a deleted key, compact a relation or move a row.
- It does not change the wake (TXN-AA-001's S2), the latch (its S1) or the
  commit path.
- It does not change the driver's workers or its statements; it asks the
  archive for one counter.
- It measures nothing in this session (R1).

## 8. What must be met first, and what waits for it

- Nothing precedes S0. S1 needs S0's counter. S2 needs S1.
- **Waits for this order**: TXN-AA-001-Q3; the manual's statement of what a
  relation used as a queue costs between `PURGE`s; whether C02's Delivery
  figures are read as the engine's at all while the ratio is under 0.98.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04, not opened

On `txn-aa-002-delivery-falls-behind` from `b1f140d00`, documents only:
this order, `raft-marks-2026-12-04.md` §18, the index and register rows, a
pointer in TXN-AA-001's order. Nothing built, run or measured; no suite
applies. The figures of §1 were computed from the archive's files at
`d1e0cef` and re-read against them before the commit, and the line
references against the tree at `b1f140d00`; no `critics-developer` review
was run on a documents-only step.

### Opened 2026-12-04 in workflow mode; S0 landed

- [opened] On worktree `wf-txn-aa-002` from `abac23807`. The runner run
  1796380875204 has auto gate on. Q0 is (b) by the run's word. Q1
  (`DEV-GATED`), R1's restatement (this host is ICR-01) and the archive
  branch are CLA's proposals adopted under auto gate (§5a).
- [measured] S0: one C02 rep of `KDS-0013` (`v3.6.10`, `DEV-GATED`, probe
  81,006 / 6 s), driver and collector on archive branch
  `txn-aa-002-s0-counters` at `3a3763e`. Pages visited were not read;
  they are cut to S1, with collector `85a8b43` and `475efdb`. The rep was discarded by
  the archive's guard for another `kds_server`'s 581 MiB of writes, and
  kept as a diagnostic reading. Archive driver `d27964b` (a lost district
  is read again) postdates §1's figures, so §1.3's "a skipped district is
  a lost race" is superseded. Record: `txn-aa-002-s0-census.md`. No
  engine change; no suite applies (§6). Overhead not measured; measured
  at the milestone's close.
- [verified] H1: completed / queued 0.546, the queue empty at 3 of 600
  one-second samples (`txn-aa-002-s0-census.md` §0).
- [verified] H2: `oc_new_order` (4052) waits were 1,296.6 s, 54.0 % of
  the workers' time over the whole window (census §1.3).
- [hypothesis] H6: Delivery completions fell from 120 to 47 a second
  inside the window, read as the delete-marked rows the walk passes;
  read in S1 (census §2).
- [verified] S0's `critics-developer` review: 11 document defects fixed
  (three figures said to sit within r2's reps, two below it; the queue's
  empty samples at seconds 6, 23, 24, not "the first 7"; "threefold" for
  2.5 times; re-reads 2.35 by the engine's count; tags; two more
  `rows_examined` sites, `step_vm.cpp:3103`, `:3167`; §5's Q0 and Q1
  rows). Applied in the archive (`475efdb`): `sys.relation_stats`'
  `est_delete_marked`, `leaves`, `leaf_divisions` collected, and the
  Delivery series folded into the per-second loop. Not applied:
  - the collector's `panic!` on a view a v3.5.3 server lacks (this order
    runs `v3.6.10` only; the fail-loud choice is the archive's);
  - `sys.relation_stats`' tree walk at the window's start (S1 reads its
    first seconds against a run without it);
  - CLAUDE.md's "the method is asked of the operator" against auto gate's
    "adopt" (recorded in §5a as made without operator input);
  - the cell script's `git describe` read in the main checkout (corrected
    in S1's script).

### S1 landed 2026-12-04

- [measured] S1: three arms of C02 `KDS-0013`, one rep each, run in the
  order M (`mixed`), P (`mixed` with a `PURGE` every 10 s, C2) and O
  (`--templates only`, C1). Each had a 45 s ramp-up and a 210 s window.
  `v3.6.10-10-g4e066de72`, the engine unchanged, `DEV-GATED` as cut
  (§5a). Driver archive `c574a7a`. Every guard clean, every consistency
  check passed. Record: `txn-aa-002-s1-switches.md`. No engine change; no
  suite applies (§6). Overhead not measured; measured at the milestone's
  close.
- [measured] Completed / queued: 0.868 (M), 0.980 (P), 0.997 (O).
  Delivery p90: 24.0 s, 3.34 s, 0.42 s. NOPM: 88,940, 88,970, 76,373.
- [refuted] H3, by its own in-run method: in P the oldest-order mean in
  the 3 s after a `PURGE` round is 1.04 times the 3 s before it. Across
  runs P's mean is 0.70 of M's, with delete-marked rows at 2.8 % of M's
  at the window's end. The walk still visits 158
  pages a call against M's 208, and still grows 0.208 to 0.476 ms inside
  P's window. That it passes the leaves a purge left in place, not
  delete-marked rows, is assumed: the leaf chain was not dumped (record
  §0.2).
- [refuted] H4, on its NOPM clause, in one rep: C1 closes the deficit and
  costs 14.1 % of NOPM.
- [verified] H5 on the deficit over 210 s, at the bar's edge (0.9804
  against 0.98 in one rep, p90 3.34 s, NOPM +0.03 %). Its terminals' clause is unread, since one rep gives no
  spread; OrderStatus p99 rose 17 %.
- [hypothesis] H6 restated: the Delivery rate falls with the walk's length
  in leaves, which `PURGE` slows but does not stop. Per minute (the third
  against the first), the rate held at 1.006 in P against 0.723 in M and
  0.802 in O. Cut to S2: the 600 s window, and the 64 to 80
  rows a `LIMIT 1` call examines.
- [verified] S1's `critics-developer` review. Fixed: the side session could
  start a round after the window's end. Not hit in P, which ran 21
  rounds; archive `c3eac14` stops it at the window's end and refuses
  `OLTPC_PURGE_EVERY_S=0`. Also fixed: five over-statements in the record,
  among them causal claims tagged as measured, "visible" rows, and the
  smoke's figure. Applied: H3 read by the order's in-run method, H4
  without S0's non-comparable spread, H6 per minute. Not applied: one
  helper for the oldest-order query written twice, the process-wide
  `OnceLock`, and the analyzer's fixed oid. The driver is a diagnostic
  branch, and each is one site.

### S2 landed 2026-12-04

- [verified] S2, documents only, on `wf-txn-aa-002` from `fb73a0412`.
  Record: `txn-aa-002-s2-decision.md`. Nothing built, run or measured; no
  suite applies (§6). Overhead not measured; measured at the milestone's
  close.
- [verified] The walk is paid in leaves: S1's per-page figures read 2.04 µs
  (M, delete-marked slots) and 1.88 µs (P, mostly retired slots), CPU
  1.73 and 1.64 µs. Retiring rows does not bound the walk; skipping or
  removing leaves does (record §1.2).
- [verified] The 64 to 80 rows a `LIMIT 1` call examines are the previous
  district's newest live orders. They sit on the leaf the head seek lands
  on for `o_key(dk, 0)`, examined and rejected below `low`
  (`step_vm.cpp:2504-2506`, `:3167`, `:3228`). How that leaf fills
  (append or median division) and its capacity are assumed, not read
  (record §1.3).
- [hypothesis] The walk sets the hold: from M to P, a Delivery's walk fell
  by 1.6 ms and its `DELETE` by 4.2 ms. One rep an arm (record §1.4).
- [discarded] C4, which is dominated: P retires rows on a schedule and its
  walk still grows. C3 and a leaf-unlink variant are priced and left to
  their own orders. Both are `[quiet-wrong]`; the unlink reopens DK-R5
  (`heap-and-tuple.md:338`).
- [verified] Q3 (a), Q2 (a), Q4 (a), Q5 (a): CLA's proposals, adopted under
  auto gate (runner run 1796385736053), §5a. Q6 is left to S4. S3 builds
  nothing. The close's measurement is proposed as P and M over the 600 s
  window (record §5).
- [verified] S2's `critics-developer` review. Fixed, 10 document defects:
  - the boundary leaf's fill was stated as `[source-read]`, as an append
    split. In M and O the next district's delete-marked keys can share the
    leaf, so it divides at the median. Both shapes are now stated and the
    shape is `[assumed]`;
  - rows below `low` are decoded or kernel-rejected, and counted at either
    `:3167` or `:3228`;
  - the slice-resume citation is now `step_vm.cpp:2796-2810`;
  - §1.4's deltas are now -1.6 and -4.2 ms;
  - the per-leaf gap is 9 % (5 % CPU);
  - 7 to 9 leaves a district;
  - the wait share is 48.9 %;
  - the DK-R5 scope is split from the seek's `[derived]` claim;
  - "its own order" now reads "candidate";
  - "first row emitted".

  Applied: §0's restatement of §4, cut to one line each. Not applied:
  - cutting §5a's R6 text to a pointer (the order carries each mark in
    full);
  - moving §1.3's decode-skip recommendation (it is written in the
    recommendation form and stays beside its evidence).

  Left to S3: §6's S3 gate reads "review, full suite", and S3 builds
  nothing under Q3 (a). The review's proposal is "full suite only if a
  build input moves" (CLAUDE.md: a docs-only change voids no run).

### S3 landed 2026-12-04

- [implemented] S3, documents only, on `wf-txn-aa-002` from `d0a679207`:
  the §5a mark on S3's gate and the register rows. Q3 is (a), so S3 adds
  no setting, no code and no test.
- [verified] No build input moved: `git diff --stat d0a679207` names this
  order and the two register rows only. No suite was run, and none is
  reported as a pass (§5a). Overhead not measured; measured at the
  milestone's close. What S3 leaves to S4 is the S2 record's §5,
  unchanged.
- [verified] S3's `critics-developer` review: no factual error; no build
  input moved since `b1f140d00`. Fixed: §5a's reason (the rule on a
  docs-only change keeps an existing run, and no run exists on this
  branch; the reason is now that nothing is built and no build input
  moved), one note carrying four facts split in two, a note repeating the
  S2 record's §5 cut to a pointer, and the register rows trimmed. Not
  applied: §6's "S0 to S2 land no build input" (a statement of the plan),
  and checking the runner run id against the runner's store (it is the
  run's own prompt).

### S4 landed 2026-12-04; TXN-AA-002 closed

- [implemented] S4, documents only, on `wf-txn-aa-002` from `52d6f4f6f`:
  the manual's bullet "A relation used as a queue" (`manual/sql/sql.md`
  §3 PURGE); KG-520, a leaf a `PURGE` emptied stays in the chain, with its
  register row; Q6 (a) marked (§5a), TXN-AA-001's S3, H5 and Q3 rows
  marked withdrawn to this order.
- [verified] The close's suite at `52d6f4f6f`, whose build inputs are
  `b1f140d00`'s: `ctest -LE bs-nightly -j4` under `mlock build`, 0 failed
  of 5,908: 5,906 passed, 2 skipped by their own guard, 3 disabled and not
  run, 275.8 s (`~/bench-runs/txn-aa-002/s4.suite.log`).
- [measured] The close's reading (`txn-aa-002-s4-close.md`): one P arm,
  45 s ramp-up and the 600 s window, `DEV-GATED` as cut, archive
  `c3eac14`. The archive's guard discarded the rep for 2,504 MiB of
  foreign writes (another `kds_server`), kept as a diagnostic. Completed
  / queued 0.801 against S1's 0.980 over 210 s; the oldest-order read
  0.235 to 0.958 ms; `oc_new_order`'s leaves 700 to 5,902 while its
  delete-marked rows ended at 6,604; `PURGE` 20.9 ms a statement, 0.5 %
  of the workers' time.
- [refuted] That Q3 (a) alone keeps Delivery at 0.98 over the case's
  window (S2 record §6.4), on one rep the guard discarded. Q3 stays (a): the remedies that reach the
  leaves are `[quiet-wrong]` and the operator's own (R6); C02's Delivery
  figures are not read as the engine's while the ratio is under 0.98.
- [verified] The overhead A/B does not apply: no build input moved between
  the opening commit `abac23807` and the close (record §2). Budget: 76 of
  the milestone's 80 minutes (S0 33, S1 24, S4's build and suite 5, its
  cell 14); cut: M at 600 s, the 120 s ramp-up, a second
  rep, a re-run after the discard (record §3).

- [verified] S4's `critics-developer` review, two passes. Fixed in the
  manual: a cost said to grow "with the deletes since the last `PURGE`"
  (S1 read no drop after a round), "it shortens the walk" (not shown), and
  advice to raise `<low>` to the last key delivered, which could skip rows;
  it now names the key the last read returned and the condition (inserts
  commit in key order). Fixed elsewhere: TXN-AA-001's H5 is this order's
  H3, not its H5; TXN-AA-001's H5, C3 and S5 rows marked; KG-520's
  citations; in the close record, S0's driver (it ran `d27964b`), "the
  deficit opens where S1's window ended" (it opened after 270 s), the S0
  and S1 columns filled from their records, 600 `PURGE`s by the driver
  against 599 by `statement_stats`, the guard's effect on the ratio, the
  suite's count (2 skipped are not passes) and the build and suite's
  5 minutes. Not applied: counting the 80 minutes per close rather than per
  milestone (the run's prompt reads "80 minutes per milestone"); and
  verifying the suite's command from its log (this session issued it:
  `mlock build -- sh -c 'scripts/build.sh && ctest --test-dir build
  --output-on-failure -LE bs-nightly -j4'`). Open, unverified: what
  `PURGE` replies to an empty window (`<oldest> = <low>`).
