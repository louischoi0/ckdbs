# TXN-AA-002-S2 - the decision, on paper: the walk is the lever, measured in leaves; Q3 is (a)

Documents only. Written 2026-12-04 on worktree `wf-txn-aa-002` at
`fb73a0412` (S1 landed). Nothing was built, run or measured for this
file. Every figure is S1's (`txn-aa-002-s1-switches.md`, cited by
section) or arithmetic over S1's figures. Every source statement was read
in the tree at `fb73a0412`, whose `src/` and `include/` are those of the
order's `b1f140d00`.

Tags as in the order: `[measured]` (quoted from S1's record), `[source-read]`
(`path:line` at `fb73a0412`), `[derived]`, `[design]`, `[assumed]`,
`[quiet-wrong]`.

## 0. What S2 decides

1. **A remedy must reach the walk, and S1 shows that the walk is measured
   in leaves, not in rows** (§1, §2). The hold is the larger share of a
   Delivery's time, but the hold's length is what the walk sets. M to P
   saved 1.6 ms of walk a Delivery, and the `DELETE` (the wait) fell by
   4.2 ms with it. The hold's other factor is the driver's shape (Q4) and
   TXN-AA-001's wake, not this order's.
2. **The walk costs about 2 µs a leaf, whether the leaf's slots are
   delete-marked (M) or retired by `PURGE` (P)** (§1.2). Retiring rows,
   by `PURGE` or by C4, therefore does not bound the walk. Only skipping
   leaves or removing them does.
3. **C4 is dominated, and S2 does not propose it.** It widens K1 and buys
   what P already buys on a schedule: few delete-marked rows and a walk
   that still grows (§3.3).
4. **C3 (a leaf passed whole) and a variant that unlinks a leaf `PURGE`
   emptied are priced, not proposed for this order** (§3.1, §3.2). Both
   are `[quiet-wrong]`. The unlink variant is the one that bounds the
   walk, and it reopens the descent protocol by name (DK-R5). Each is
   left as a candidate for its own order, for the operator's own mark (R6).
5. **Q3 is (a)**, nothing new in the engine (§4).
6. **The 64 to 80 rows a `LIMIT 1` call examines are explained**
   `[source-read]`, with one `[assumed]` step. They are the previous
   district's newest, live orders, on the leaf the head seek lands on. They
   are not the walk's cost (§1.3).
7. **Q2, Q4, Q5 are (a); Q6 is left to S4** (§4).

## 1. What the walk is

### 1.1 Its path `[source-read]`

- The statement `SELECT no_key FROM oc_new_order WHERE no_key >= ? AND
  no_key <= ? ORDER BY no_key LIMIT 1`, with bounds `o_key(dk, 0)` and
  `o_key(dk, 9_999_999)` (archive `harness/oltpc/src/oltpc.rs:366`,
  `:870`), compiles to a `kRange` step on the clustered relation. Its sort
  is elided because one ascending tuple key is the walk's order
  (`src/exec/step_compiler.cpp:4368-4391`). The sink stops the walk at the
  first emitted row (`src/server/command_dispatcher.cpp:9928-9939`,
  `include/kds/exec/pagination.hpp:95`), and the walk checks the stop per
  slot (`src/exec/step_vm.cpp:2562`, `:2635`).
- **The head seek descends to the leaf that covers `low`**
  (`step_vm.cpp:2679-2688`, `src/storage/btree/btree.cpp:1378-1382`). From
  there the walk visits every leaf in the chain, and every slot of each
  leaf (`step_vm.cpp:2645-2659`), until the first row it emits.
- **A delete-marked row whose deleter the view sees** is `kNoVersion` and
  is dropped under the span (`step_vm.cpp:3060-3067`). A slot `PURGE`
  retired fails `TryReadTupleIn` and is dropped too (`:3058-3060`).
  Neither counts in `rows_examined`, which counts a decoded row
  (`:3228`) or a kernel-rejected one (`:3167`).
- **Nothing removes a leaf.** A purged slot keeps its directory entry,
  and a leaf is rebuilt only when an insert fills it
  (`docs/spec/heap-and-tuple.md:320`, "A purged leaf takes its keys
  back"). A district's keys only ascend, so a delivered leaf is never
  filled again `[derived]`.

### 1.2 Its cost is per leaf `[derived]` from S1 §1.2

| figure | M | P | O |
|---|---|---|---|
| engine mean a call | 0.425 ms | 0.297 ms | 0.740 ms |
| pages a call | 208.0 | 158.3 | 207.2 |
| **mean a page** | **2.04 µs** | **1.88 µs** | 3.57 µs |
| CPU a call | 359 µs | 259 µs | 594 µs |
| **CPU a page** | **1.73 µs** | **1.64 µs** | 2.87 µs |

M's leaves hold delete-marked rows. P's leaves are mostly retired slots,
because a purge round leaves 8,703 delete-marked rows in all, against M's
305,929 (S1 §1.3). The cost a leaf differs by 9 % (5 % in CPU), and the cost a call
differs by the leaf count. **What the walk pays for is the leaves.**
O's higher cost a page is read beside its higher per-type p50s (S1 §1.1),
not explained here `[assumed]`. Inside P a purge round does not lower the
read at all (1.04 after against before, S1 §0.2): it removes rows, not
leaves.

### 1.3 The 64 to 80 rows examined `[source-read]`, one step `[assumed]`

- `o_key(dk, 0) = dk * 10,000,000` lies below every key of district `dk`
  and above every key of district `dk - 1` (`oltpc.rs:54-56`). The head
  seek lands on the last leaf whose `min_key` is at or below it
  (`btree.cpp:1378-1382`): **the leaf where district `dk - 1`'s
  NewOrders insert**, holding that district's newest, undelivered orders.
- `[assumed]` How that leaf fills depends on whether it still holds
  district `dk`'s lowest keys. The load inserts every district's new
  orders in one ascending key run (`oltpc.rs:237-253`), so a district
  boundary most likely falls inside a leaf that holds both districts'
  keys. While it holds a `dk` key (delete-marked and never retired in M
  or O), `dk - 1`'s next key sorts inside it, and a full leaf that is not
  the rightmost divides at the median (`btree.cpp:862-863`, `:1201-1209`):
  it keeps between half a leaf and a whole leaf of `dk - 1`'s rows, less
  the `dk` keys it carries. Once no `dk` key is left (in P a purge retires
  them, and the next fill compacts them away, `btree.cpp:786-813`), the
  key sorts above every key, and a full leaf takes the append split,
  mid-chain as at the tail, which moves nothing (`:1140`, `:1211-1218`):
  the leaf fills from one key to full. Which shape each boundary leaf is
  in was not read.
- The walk visits that leaf first. Its `dk - 1` rows are visible and below
  `low`, so each one is decoded, or rejected by the scan kernel, and
  rejected by the residual, which carries both bounds
  (`step_vm.cpp:2504-2506`). Each one counts in `rows_examined` (`:3167`,
  `:3228`). Its delete-marked `dk` keys, if any, and district `dk`'s
  delivered leaves count nothing. The walk emits the first live row: one
  more.
- `[derived]` Under the append shape, at a mean fill of half the leaf,
  across 9 of the 10 districts (district 1's covering leaf holds no
  earlier district's rows), the count is 0.45 times the leaf's capacity,
  plus 1; `[assumed]` a capacity of about 140 to 175 slots for a 24-byte
  row gives 64 to 80. Under the median shape the mean fill is higher, and
  the capacity the same count implies lower. The layout's slot cost was
  not read, and no per-district figure exists.
- **It is not the walk's cost**: about 70 decodes a call, against 158 to
  208 leaves. It does not follow the delete-marked count either (S1 §0.5),
  because the rows counted are the previous district's live ones.
  Recommendation: start the first leaf's slot loop at the lower bound of
  `low`, since a leaf's slots are in key order by placement (invariant 4).
  / Basis: this skips the ~70 decodes. / Trade-off: the gain is about 70
  decodes a call, estimated at 1 % to 2 % of the walk (basis: ~50 to
  100 ns a decode against 425 µs a call, confidence low). It is not
  proposed for this order.
- `[assumed]` A side effect, not read: every oldest-order walk holds,
  shared, the leaf that the previous district's NewOrders take exclusive.

### 1.4 How the walk sets the hold `[derived]` from S1 §1.2, §1.3

Over the 840 worker-seconds of each arm:

| a Delivery's share | M (24,324) | P (27,524) | change |
|---|---|---|---|
| the walk | 125.2 s, **5.1 ms** | 98.3 s, **3.6 ms** | -1.6 ms |
| the `DELETE` (the wait for the holder) | 415.0 s, **17.1 ms** | 352.8 s, **12.8 ms** | -4.2 ms |
| all of it | 34.5 ms | 30.5 ms | -4.0 ms |

Each millisecond of walk saved went with about 2.7 ms less spent in the
`DELETE`. A loser waits for the holder's remaining districts, and each of
those districts begins with a walk (order §1.5). That inference rests on
one rep of each arm and two series that move together, not on a reading
of the wait's composition `[assumed]`.

## 2. Which of the two a remedy must reach

- **The hold's factors**:
  - four workers on one district order: the driver's shape, Q4;
  - a loser waiting for the holder's decide: `txn.md` §5. The wake there
    is TXN-AA-001's;
  - the holder's transaction length: ten walks and ten `DELETE`s.

  Of these, only the walk is this order's (order §7: the wake, the latch
  and the commit path are not changed).
- **C1 removes the hold** and costs 14.1 % of NOPM (S1 §0.3). It is the
  driver's form, kept beside `mixed` and not in its place (Q4).
- **The walk's growth is what H6 reads**: the Delivery rate falls as the
  walk grows. P's rate held at 1.006 over 210 s while its walk still grew
  2.3 times (S1 §2). Whether P holds 0.98 at 600 s is unread, and the
  answer decides whether (a) is enough. S4's close reading should be P
  over the case's 600 s window (§5).

**The answer: the walk, in leaves.** The hold multiplies the walk's
growth into the deficit.

## 3. The candidates, priced against S1 `[design]`

### 3.1 C3 - a leaf passed whole, on a per-leaf fact

- **What it saves**: each passed leaf's slot loop. It keeps the fetch,
  the hold and the chain step. Estimate: the cost a leaf falls from
  1.7 µs CPU to 0.2 to 0.5 µs, so the walk falls 70 % to 90 % (basis: a
  pool hit's fetch and shared hold against a loop over ~150 slots, each
  one `TryReadTupleIn` and `Classify`; the split of 1.73 µs between the
  fetch and the loop was not read; confidence low). In M that is up to
  4.6 ms of the 5.1 ms walk a Delivery. By §1.4's ratio it also shortens
  the wait, which is `[assumed]`.
- **What it does not do**: bound the walk. The leaf count still grows
  with every delivered order, at about 17 leaves a second across the
  relation (M's 901 to 4,429 over 210 s, S1 §1.3), and the walk is still
  linear in it. It defers the deficit and does not remove it.
- **`[quiet-wrong]`**: the fact "every slot of this leaf is retired or
  delete-marked with a deleter every reader sees" is a horizon statement.
  If it is set under a write's hold, or read by a view the horizon does
  not cover, a reader passes a row it is entitled to, with no error.
  Making the fact persistent also adds a page field to an invariant-4
  leaf. Making it memory-only per frame (dropped on eviction) keeps it
  advisory in shape, but the reader's check against its own view is
  still the quiet-wrong point.

### 3.2 The unlink variant - a leaf that `PURGE` emptied is removed from the chain

- **What it saves**: the walk is bounded by the leaves still holding a
  row. Under P's 10 s rounds that is the delete-marked rows since the
  last round, about 13,000 across 10 districts (S1 §0.2), or 7 to 9
  leaves a district at the §1.3 capacity, plus the covering leaf. That is
  8 to 10 pages a call against 158 `[derived]`, estimated at ~20 µs a call
  (basis: §1.2's 2 µs a page; confidence medium). The walk's growth stops
  at the purge's cadence.
- **What it costs**: the engine has no structural modification that
  removes a leaf. The page epoch is moved only by a division or a
  compaction (`heap-and-tuple.md` §3.1a), and:
  - `[source-read]` **"D1 and D2 hold only while no leaf is removed and
    no `min_key` is rewritten (DK-R5): a merge or a rebalance reopens them
    by name"** (`docs/spec/heap-and-tuple.md:338`): the write descent's
    coverage check and its move-right. `[derived]` `BtreeSeekLeaf`'s
    "lands to the left and walks forward" argument (same line) rests on
    leaves only ever being spliced in on the right, so it is reopened too.
    Every one is `[quiet-wrong]`.
  - A walk parked at a slice boundary holds no pin and resumes at the
    page `cur` names (`step_vm.cpp:2796-2810`), whose safety argument
    covers a split only. An unlink could free that page under it.
  - A new logged record and its redo, a torn-page case, a parent
    separator removed under the split's parent-hold rule, and the free
    map's one release primitive.
- **K1 is not touched**: the leaf's keys are already retired by `PURGE`,
  the operator's statement. The variant is only as frequent as the
  operator's schedule.
- It is a BTREE order of its own, not a TXN stage. Estimate: larger than
  this order's S3 (basis: the DK work order reopened by name, plus a WAL
  record kind; confidence medium).

### 3.3 C4 - rows retired unasked

P already retires rows every 10 s, and its walk still grows (§1.2). C4
would buy that schedule without the operator's statement, at the price of
K1's exception (hard invariant 11) and KG-059's keyed tombstone. Without
the unlink it does not bound the walk. **Not proposed.** It stays the
operator's own item under R3 and R6.

### 3.4 C5 - a locking read that passes a held row

It would remove the loser's wait, the larger share (48.9 % of M's
workers' time in `oc_new_order` lock waits, S1 §1.3). It changes the driver's statement for both engines (R4),
adds a second locking clause against `parser-v2.md` I11a, and makes a
benchmark result depend on a clause PostgreSQL's arm would also need.
**Q5: (a), not built.**

### 3.5 What is left for this order

| | reaches | bounds the walk | engine build | `[quiet-wrong]` | proposed here |
|---|---|---|---|---|---|
| `PURGE` on a schedule (C2) | the rows, and the leaf count partly (P's 2,720 leaves against M's 4,429) | no | none | no | **yes, as (a)** |
| C3 | the walk's cost a leaf | no | a per-leaf fact | yes | no: its own order |
| unlink | the leaves | yes, at the schedule | a structural modification | yes, DK-R5 | no: its own order |
| C4 | the rows, unasked | no | the retire path, the tombstone | yes, K1 | no |
| C5 | the wait | n/a | a locking clause | no | no (Q5 (a)) |

## 4. The marks

- **Q3 - (a): nothing new in the engine.** `PURGE` runs on the operator's
  schedule, and its cost and its limit are documented at S4: the manual's
  word on a queue relation, and a known gap for the leaves a purge leaves
  in the chain. CLA's proposal, adopted under auto gate (runner run
  1796385736053). **Auto gate against R6**: the run's word adopts CLA's
  proposal on a `[quiet-wrong]` item, while R6 holds (b) and (c) for the
  operator's own mark. Proposal (a) adopts no `[quiet-wrong]` behaviour,
  so the two do not meet here. Had CLA proposed (b), the conflict would
  have been reported, not resolved. C3 and the unlink variant are
  written in §3 as candidates for their own orders and wait for the
  operator's own mark.
- **Q5 - (a): C5 is not built.** CLA's proposal, adopted under auto gate
  (runner run 1796385736053).
- **Q2 - (a): completed / queued >= 0.98 and p90 <= 80 s.** S1 showed
  why: M's p90 of completed requests, 24.0 s, met the benchmark's 80 s at
  0.868. CLA's proposal, adopted under auto gate (runner run
  1796385736053).
- **Q4 - (a): the workers' shape as it is.** `only` is read beside it, not
  in its place. CLA's proposal, adopted under auto gate (runner run
  1796385736053).
- **Q6 - left to S4**, where the close writes TXN-AA-001's pointer. CLA's
  proposal stays (a).

## 5. What follows for S3 and S4

- **S3 builds nothing**: Q3 is (a), and the order's §6 says "none if Q3 is
  (a)". S3 lands as a record of that, with no build input and no suite.
- **S4, the close**:
  - the manual's word on a relation used as a queue: `PURGE` on a
    schedule, its cost (S1 §1.4: 23.8 ms a statement, 0.6 % of the
    workers' time), and that the walk still grows in leaves;
  - a `known-gaps.md` entry: a leaf `PURGE` empties stays in the chain,
    and a range walk pays for it;
  - Q6, with TXN-AA-001's pointer.
- **The close's reading**: CLAUDE.md's overhead A/B is opening commit
  against closing commit, and with no engine change it reads the same
  binary twice. Recommendation: the close spends its measurement on P
  (and M beside it) over the case's 600 s window, to read whether (a)
  holds 0.98 where S0 saw the rate fall for ten minutes (H6). / Basis:
  §2, the one unread figure that decides whether (a) is enough. /
  Trade-off: about 2 x (120 s ramp + 600 s window + restore and idle),
  about 30 minutes, inside the milestone's 80 minutes, which S0 and S1
  have already partly spent.

## 6. What is not verified

1. The split of a leaf's 1.73 µs between the fetch and the slot loop:
   C3's estimate rests on it. Method: a per-leaf timer, or an A/B on a
   synthetic relation with full and empty leaves.
2. The leaf capacity, which fill shape each boundary leaf is in, and the
   per-district `rows_examined` (§1.3). Method: the layout's slot size
   from `heap/`, a dump of each boundary leaf's keys, and one oldest-order
   call a district on a post-run base with `ANALYZE`.
3. That the walk's saving causes §1.4's shorter wait. It is one rep a
   arm, and two series that move together.
4. That P holds 0.98 at 600 s (§2, §5).
5. The shared hold on the previous district's insert leaf (§1.3), and
   what it costs NewOrder.
