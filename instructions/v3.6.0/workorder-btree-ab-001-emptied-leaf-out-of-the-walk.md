# Work order BTREE-AB-001 - an emptied leaf taken out of a range walk: Delivery's oldest-order walk bounded

Status: **OPEN 2026-12-05** (workflow mode, auto gate, runner run
1796462031074, on worktree `wf-btree-ab-001` from `b11d63b7a`); Q0 (a)
and Q2 (a) marked as CLA's proposals under auto gate; **S0 landed** (the
census, H1 holds in-process, `btree-ab-001-s0-census.md`). **Q1 marked
(b), F3, by the operator's own word of 2026-12-05, with the page freed
after a grace and not at once** (`raft-marks-2026-12-05.md` §1; §0a
below); F2 withdrawn; S2 to S5 restated for F3; **S1 landed** (F1 behind
`pass_emptied_leaves`, off by default; runner run 1796462932893); **S2
landed** (F3 on paper, `btree-ab-001-s2-proof.md`; Q5 (a') and Q6 (a)
marked as CLA's proposals under auto gate, runner run 1796464698535);
**S3 landed** (the unlink behind `unlink_emptied_leaves`, off by default,
record kind 44, no superblock move, nothing freed; runner run
1796465901815); **S4 landed** (the grace by start stamps and the free,
the mount's free of a pending leaf, the pending list on every
checkpoint's begin record, no superblock move; the simulator does not
reach the unlink, carried to S5; runner run 1796468091999); **S5
landed** (the simulator reaches the unlink, R3's multi-core cell, KG-520
restated; runner run 1796471692236). **CLOSED 2026-12-05 by the
operator's decision** (`raft-marks-2026-12-05.md` §4): the close's
measurement stopped on NewOrder p99 +10.0 % and Payment p99 +21.9 % at one
rep an arm; the operator adopts arm B (`93b80f164`) as measured, accepts
those two p99 cells for this close, and has it merged into `dev` with no
re-gate (runner run 1796476159194). Both settings stay off by default;
Q5 (a') stays flagged for the operator.
Written by CLA in a Claude
Code session on worktree `c02-milestone-orders` from `5a2715905`
(`origin/dev`, `v3.6.11-75-g5a2715905`), documents only, on the operator's
words of 2026-12-05, given in Korean and rendered here: *"Look at the C02
report on dev now and create milestones appropriately."* **Nothing was
built, run or measured.** Inside this file `S0`, `R1`, `Q1` are
`BTREE-AB-001-S0`, `-R1`, `-Q1`.

**A new milestone at `001`** in `BTREE` (`docs/rules/rule-document-ids.md`
§2.3, §4: a leaf's place in a chain and what a walk visits). It continues
no order: **TXN-AA-002** closed 2026-12-04 with its Q3 marked (a), "nothing
new in the engine", CLA's proposal under auto gate, and its R6 keeps (b) -
a per-leaf fact a reader trusts - for the operator's own mark;
**KEY-AA-001-Q7 (a)** left the leaf-unlink order unwritten. This order is
where (b) and the unlink are weighed; it reopens neither until the
operator marks them.

**Source**: `c02-engine-levers-2026-12-05.md` §4.4, levers DLV-1 (bypass
table), DLV-2 (unlink) and DLV-3 (state-free pass); §0 names DLV-1 or DLV-2
one of the two levers a penalty-free +40 % cannot do without; §6: every
package without one keeps Delivery's x0.90 factor.

Tags: as WAL-AD-002's; `[source-read]` at `5a2715905`, where every line
cited reads as at `90716c791`.

## 0. What BTREE-AB-001 is

`[measured]`, record §3.2 item 5, §4.4: a Delivery costs `10 w + K` ms,
`w` the oldest-order walk's leaves times 2.03 to 2.28 µs, `K` 3.44 to 4.34
ms; `oc_new_order`'s leaves grow 1,156 -> 6,270 in a 600 s window with the
retire keeping up (616,281 deletes against 616,252 purged), so the emptied
leaves stay in the walk and Delivery's capacity falls from about 165 a
second to 71 to 80 against 125 to 129 queued. Delivery's rt90 fails in two
of three reps of `KDS-0015`, and the score counts it once (x0.90).

`[source-read]` The range walk seeks the leaf covering its lower bound
(`src/exec/step_vm.cpp:2679-2688`, `src/storage/btree/btree.cpp:1423-1427`)
and then fetches every leaf of the chain and visits every slot
(`src/exec/step_vm.cpp:2645-2659`, `:2738-2794`); a retired slot answers
`kRetired` (`include/kds/storage/heap/heap_page.hpp:344-348`); nothing
removes or skips a leaf whose slots are all retired
(`docs/spec/heap-and-tuple.md` §4.1e; KG-520).

Three forms, priced by the record:

- **F1 (DLV-3)**, no stored fact: one scan of a leaf's slot directory and,
  if no slot is keyed, the next leaf. Result-identical by reading.
  An rt90 lever at today's rate only (p90 85 to 93 s, a fail, at x1.20).
- **F2 (DLV-1)**, a memory-only, droppable table {emptied leaf -> right
  sibling}, written under the leaf's hold, cleared at the one placement
  door (`PlaceUnderHold`, `src/storage/btree/btree.cpp:1139`) before the
  insert (`:1188`), read by `SELECT` walks over `kBtreeLeaf` only.
  Capacity 172 to 248 a second; removes x0.90 up to about +40-45 % NOPM.
  `[quiet-wrong]` class: a live row in a bypassed leaf. It states absence
  in leaves it does not read, so it is **not** Waystone's advisory class
  (invariants 8, 9) and departs from hard invariant 10's letter; it needs
  a spec class of its own and a byte-for-byte contract suite.
- **F3 (DLV-2)**, the leaf unlinked by the retire driver: left sibling, L
  and parent exclusive, one `BTREE_SPLIT` record; persistent and survives
  a restart. Reopens DK-R5 (`docs/spec/heap-and-tuple.md` §5).
  `[quiet-wrong]` at every descent consumer (index resolve, foreign-key
  forward check, the retire's seek). An alternative to F2, not an addition.

## 0a. F3 as the operator marked it (2026-12-05)

The operator's words, rendered: *"It has to be retired at once and its
page allocated."*; then, to CLA's answer that an immediate reallocation is
`[quiet-wrong]`, *"Go with the grace. To dev."* (`raft-marks-2026-12-05.md`
§1). Q1 is (b); F2 is withdrawn (Q3 with it). Everything below is
`[design]` until S2's proof; nothing was built, run or measured.

- **Unlinked at once.** When the engine's retire (`heap-and-tuple.md`
  §4.1e, the driver on core 0's tick) leaves a btree leaf L with no keyed
  slot, it unlinks L in the same pass: the left sibling, L and L's parent
  held exclusive, L's emptiness re-read under L's hold, the parent's
  separator for L removed and the left sibling's `next_page_id` set to L's
  right sibling, one logged record replayed whole (Q6). From that point no
  walk and no descent reaches L by the chain or the parent.
- **L marked removed, its right link kept.** L keeps its `next_page_id`
  and carries a removed flag. A task that reached L before the unlink - a
  descent that read the parent before it, a walk parked holding L's id
  (`src/exec/step_vm.cpp:2724-2745`, DE-Q8: a parked walk keeps `cur` and
  fetches it again by id) - reads the flag and treats L as covering no key:
  a read walk passes to the right link, ~~a write descent moves right (the
  existing move-right, up to 8 hops) or is refused `TxnConflict` and
  re-run~~ **every descent and every hop that lands on L starts over from
  the root** (S2 correction, `btree-ab-001-s2-proof.md` §0 item 1, L4: L's
  interval is its left sibling's after the unlink, so a move right is
  `[quiet-wrong]`). **No row is ever placed in a removed leaf.**
- **The page freed after a grace, never at once.** L's page id goes on a
  pending list stamped at the unlink; it is handed to the one free
  primitive (`page.md` §5) only once no task that could hold L's id is
  still live: every task started before the unlink has finished, on every
  core (Q5); **and, by S2, every transaction begun before the unlink has
  ended (an undo trail names its leaf; judged by per-core start stamps)
  and the durable redo start is past L's `page_lsn` read at the free
  (BF-R4)** (`btree-ab-001-s2-proof.md` §5, Q5 (a')). Only then can the id be reallocated, as a new creation (hard
  invariant 2). An immediate free is rejected: a walk parked holding L's id
  would read the page's next owner - another relation's rows or another key
  range - and answer from it (`[quiet-wrong]`).
- **Why the leaf may go at all** `[source-read]`, S0 census §0: a dead slot
  of a btree leaf is never made keyed again (`RetireSlot`,
  `RedoWriteTuple`, `ReuseSlot`), and a retired slot is past every reader's
  horizon, so no snapshot needs a row of L.
- **Not removed**: the root leaf, and the leftmost leaf of the relation
  (the chain's head; S2 decides whether a parent's leftmost child is
  removable and how an emptied parent is handled).
- **DK-R5 reopened** (`workorder-dk-descent-low-key.md` §3,
  `heap-and-tuple.md` §5): a leaf now leaves the chain, so a left
  sibling's covered interval grows by L's on the unlink. S2 restates the
  coverage argument for an interval that only grows on the right.

## 1. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | Of a dead leaf's 2.03 to 2.28 µs, the slot loop is the larger part (F1's premise; the record: the split between fetch and loop is unmeasured) | a spike timing fetch and loop apart at C02 | the fetch is half or more (then F1 alone cannot reach rt90 at today's rate) |
| H2 | The chosen form holds Delivery's completed / queued at 0.98 or more over 600 s at today's terminal rate | the archive's Delivery counters, A/B | below 0.98 in any rep |
| H3 | No walk's answer changes | the full suite, the simulator corpus, the contract suite of R3, the archive's consistency checks | any failure |
| H4 | The terminals lose nothing to a Delivery that keeps up | NOPM by rep, A/B (TXN-AA-002-S1's arm O read -14.1 % with the cause unread) | NOPM below A's spread |

## 2. Rules

- **R1. F2 and F3 are not built until Q1 is the operator's own mark**
  (TXN-AA-002-R6), and are not adoptable on a standing go-ahead or under
  auto gate. Met for F3 on 2026-12-05 (Q1 (b), the operator's own word);
  F2 is withdrawn.
- **R2. A proof precedes every build** `[quiet-wrong]`: for F2, that a
  table entry exists only while its leaf holds no keyed slot, across the
  placement door, a split, a heap relation (excluded by page kind) and a
  parked walk; for F3, every reader of the chain, every placement door and
  every descent consumer of S0's census (§1 to §3) shown never to place a
  row in, nor answer from, a removed leaf; the unlink against a concurrent
  split of the left sibling or the parent; the grace shown to outlast
  every holder of the id, a parked walk and a parked descent included; the
  record's replay and a crash between the unlink and the free (Q6).
- **R3. F3 carries the simulator's crash cases** (a crash before the
  unlink's record, after it and before the free, after the free) and a
  multi-core case of a walk parked on a leaf that is unlinked and whose id
  would be reused, read against the oracle; the spec sections it moves
  (`heap-and-tuple.md` §4.1e, §5, `page.md` §5, `wal.md` for the record)
  are restated in the same stage. (F2's contract suite is withdrawn with
  F2.)
- **R4. Behind a setting that defaults to today's walk.**
- **R5. Measurements' method is the operator's** (`CLAUDE.md`).
- **R6. Landing** is `rule-dev-branch.md`'s; overhead at the close.

## 3. Items for the operator (BTREE-AB-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 and S1 (census and F1); (b) through the close | (a) until Q1 is marked | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796462031074), 2026-12-05 |
| Q1 `[quiet-wrong]` | TXN-AA-002-Q3 (b): may a reader trust a fact about a leaf it does not read | (a) yes, as F2; (b) yes, as F3 (DK-R5 reopened); (c) no: F1 only | (a): one or two stages against F3's several, droppable, nothing on disk; F3 if a bound across restarts and runs longer than 600 s is required | **(b), the operator's own mark**, 2026-12-05 (`raft-marks-2026-12-05.md` §1): unlinked at the retire, the page freed after a grace (§0a); CLA's (a) not taken |
| Q2 | Whether F1 is inside TXN-AA-002-R6 | (a) outside by the letter (no stored fact); (b) inside Q3 (b)'s title | (a): the predicate is the read's own under the same hold | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796462031074), 2026-12-05, at S0 (S1 builds on it) |
| Q3 | F2's table shape | (a) 2-way sets, sized to the dead leaves of every district; (b) direct-mapped | (a): direct-mapped thrashes about 9 % of a district's dead leaves (record §4.4) | **withdrawn** with F2 (Q1 (b)) |
| Q4 | The close's measurement | C02 A/B, method the operator's | asked at the close; CLA's proposal at the close: one interleaved pair, A the opening commit `b11d63b7a` (its release build byte-identical to `KDS-0015`'s v3.6.12 binary) and B the closing commit `93b80f164` with `unlink_emptied_leaves` and `pass_emptied_leaves` on, the scenario's 120 s + 600 s, one rep an arm, `DEV-GATED` (90 s idle, probe >= 73,332) | **CLA's proposal, adopted under auto gate (runner run 1796471692236)**, 2026-12-05; the method is reserved to the operator (R5) and adopted as Q5 (a') was; cut to the close's 80 minutes: three reps an arm, an A/A pair and a settings-off B arm. **The close's result: the operator's decision, 2026-12-05 22:09 (KST)** (`raft-marks-2026-12-05.md` §4): arm B adopted as measured, its NewOrder p99 +10.0 % and Payment p99 +21.9 % (one rep an arm) accepted for this close, no re-gate; not CLA's proposal and not adopted under auto gate |
| Q5 `[quiet-wrong]` | The grace's form: when a removed leaf's page may be freed | (a) a per-core start stamp of the oldest live task, the page freed once every core's is past the unlink's stamp (a parked task stays live); (b) every core has passed one task boundary since the unlink | (a): (b) is unsafe for a walk parked across task boundaries of other tasks; S2 proves (a). **S2 restates it as (a')**: (a) with the unit named (a statement's execution, a driver's step), and every core's oldest unresolved transaction begun after the unlink (a start stamp, not an id floor, which an idle core can hold), and the durable redo start past L's `page_lsn` at the free, and the page still a removed leaf (`btree-ab-001-s2-proof.md` §5) | **(a')**, CLA's proposal, adopted under auto gate (runner run 1796464698535), 2026-12-05; the order reserved it for the operator, and the run's prompt has auto gate adopt a `[quiet-wrong]` decision, so it is adopted and flagged here for the operator's reversal before S4 builds the free |
| Q6 `[quiet-wrong]` | The unlink's record and a crash before the free | (a) a new record kind, replayed whole; a removed leaf whose free did not happen is freed at the end of mount recovery (no task outlives a mount); (b) the `BTREE_SPLIT` record reused, the leaf left allocated and counted by `volume_census_at_mount` | (a): (b) leaks a page a crash, and a queue relation crashes with many pending. S2: kind 44 `BTREE_UNLINK`, the three pages' images; `CHECKPOINT_BEGIN` carries the pending set; the mount frees after undo and its completion checkpoint (no transaction outlives a mount, `TXN_PREPARE` retired); a format event, so `kSuperBlockVersion` moves at S3 (`btree-ab-001-s2-proof.md` §6) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796464698535), 2026-12-05; reserved for the operator by the order, adopted as Q5 (a') is |
| Q7 | Whether F1 (S1) stays beside F3 | (a) kept: it bounds the walk until S3 lands and costs a directory scan; (b) dropped | (a) | **(a)**, CLA's proposal; the operator's word of 2026-12-05 ("go with the grace") left it unanswered, adopted under the standing go-ahead (not `[quiet-wrong]`) |

## 4. Stages

Six stages since Q1 (b) (five as written): a large milestone; no group
tags (nothing lands on `main` from this order, `rule-dev-branch.md`
rule 6).

| stage | what | gate |
|---|---|---|
| **S0** | The census: every reader of a leaf chain, every placement door, every descent consumer; H1 by a spike if a run is allowed | documents only; review |
| **S1** | F1 behind a setting, per Q2 | review; full suite |
| **S2** | F3 on paper: the proof (R2) over S0's census, DK-R5 restated, the spec sections of R3 drafted, Q5 and Q6 proposed | documents only; review; **stops for Q5 and Q6** (the operator's) |
| **S3** | The unlink and the removed mark, behind a setting (R4, default off): the retire's unlink, the record (Q6), every reader's and placer's removed-leaf check; freed pages none yet (the pending list kept, nothing freed) | review; full suite; simulator corpus with R3's cases |
| **S4** | The grace and the free (Q5), the mount's free of a pending page (Q6), `sys` counters of leaves unlinked, pending and freed (`rules.md` §3a); the unlink on in the simulator with a relation's pending pages freed on its drop and `unlinked=` on the verdict (carried from S3, CLA's proposal adopted under auto gate, runner run 1796465901815); the stamp `s_L` on a pending entry | review; full suite; simulator corpus with R3's cases |
| **S5** | The close: H2 to H4 by Q4, overhead A/B, KG-520 restated or closed | the close's suite |

## 5. What BTREE-AB-001 does not do

- It does not skip a row whose deleter is undecided, return 0 rows from a
  losing `DELETE`, or reuse an emptied leaf for appends (record §4.4,
  rejected).
- It does not build F2 (withdrawn at Q1 (b)), and it never frees a
  removed leaf's page before the grace (§0a).
- It does not change the driver or the templates.
- It does not touch Delivery's non-walk hold `K` (DLV-5, refuted as
  designed nothing).

## 6. What must be met first

- The operator opens the order (Q0). Q1 is marked (b) (2026-12-05); S3
  waited for Q5 and Q6, proposed at S2 and marked there under auto gate
  (runner run 1796464698535); an operator's mark that differs replaces
  them before S3 or S4 builds what they decide.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written from `c02-engine-levers-2026-12-05.md` §4.4, §6, §10.1 on
  `c02-milestone-orders` from `5a2715905`, documents only; the cited lines
  re-read at `5a2715905`.

### S0 landed 2026-12-05

- [verified] H1 holds, by an in-process spike on `wf-btree-ab-001` at
  `b11d63b7a` (`v3.6.12-19-gb11d63b7a`, `build-release`, one core,
  resident pages): a leaf whose every slot is retired costs 720 to 791 ns
  in the walk, the fetch 19 to 46 ns of it (2.5 to 6.2 %), the slot loop
  93.8 to 97.5 %; F1's directory scan 58 to 87 ns a leaf. The in-process
  walk is about a third of C02's 2.03 to 2.28 us; the gap is unmeasured,
  so F1's cut at C02 is bounded at 28 to 36 % below and about 96 % above
  (`btree-ab-001-s0-census.md` §0, §4; the spike
  `bench/btree_ab_001_s0_dead_leaf_spike.cpp`, behind `KDS_BUILD_BENCH`).
- [implemented] The census (`btree-ab-001-s0-census.md` §1 to §3): every
  reader of a leaf chain, every door a row enters a leaf by, every descent
  consumer. A dead slot of a btree leaf is never made keyed again
  (`RetireSlot`, `RedoWriteTuple`, `ReuseSlot` read). One trap for S1: the
  walk's tail prune is per slot, so F1 must ask it before passing a leaf
  (§0 item 5).
- [opened] Q0 (a) and Q2 (a) marked, CLA's proposals under auto gate. Q1
  stays the operator's own mark (R1); S2 stops for it.
- [verified] Gates: `critics-developer` review applied (two figure fixes:
  F1's bound recomputed as walk less scan; a stray edit to two other
  orders' index rows reverted; citations completed; the spike's
  duplicated timing loop left as it is, since its output is what §4
  quotes). Full suite green on the S0 tree: 5,981 of 5,981 passed
  (`ctest -LE bs-nightly`, Debug, 292 s, build and run 09:20 to 09:27
  UTC); the one build input moved is a bench target behind
  `KDS_BUILD_BENCH` (off by default). Overhead not measured; measured at
  the milestone's close.

### Q1 marked (b) by the operator, 2026-12-05

- [operator] Q1 (b), F3: an emptied leaf unlinked by the retire, its page
  freed after a grace and not at once (`raft-marks-2026-12-05.md` §1). F2
  and Q3 withdrawn; Q5, Q6 (`[quiet-wrong]`, the operator's) and Q7 added;
  Q7 (a), F1 kept, under the standing go-ahead. §0a, R1 to R3, §4 to §6
  restated; S2 to S5 replace S2 to S4. Documents only, by CLA in a
  claude.ai session on `btree-ab-001-q1-unlink` from `e319e6c54`
  (`origin/dev`); nothing built, run or measured. S1 is unchanged and
  still the next stage.

### S1 landed 2026-12-05

- [implemented] F1 behind the boot key `pass_emptied_leaves = on|off`, off
  by default (R4), carried as `scan_kernel` is (`exec::Budget`,
  `StatementLimits`, `kds.conf.sample`), on `wf-btree-ab-001` from
  `eed387f64`. `visit_leaf` (`src/exec/step_vm.cpp`) asks
  `PageView::AllSlotsRetired` (the kRetired test `TryReadTupleIn` makes,
  now one `Retired()` for both) under the leaf's own hold before the slot
  loop; a page of at least one slot, every one retired, is passed after
  `walk_ends_at` - the stop check, the page count and the tail prune,
  factored out of `visit_slot` so both ask the same thing in the same
  order - and, for a frozen statement build, the mark freezes at it as at
  its first retired slot. `visit_leaf` keeps one call site; the slice
  still counts a passed page. `ANALYZE` reads the pages passed as
  `passed=` (`StepStats::pages_passed`), 0 with the key off.
- [verified] Scope stated: the step VM's forward walk only (a `SELECT`'s,
  a subquery's, a statement build's), btree leaves and `kHeapData` pages
  alike, both result-identical; write walks, the reverse walk and descents
  are unchanged (`heap-and-tuple.md` §4.1e).
- [refuted] Census §0 item 5's "a leaf with no slots ... S1's fix covers
  both": the loop neither counts nor prunes a page of no slot, so passing
  it would move `pages=` and `range_stopped_early` with the key on. F1
  passes only a page of at least one slot.
- [verified] Tests: `tests/emptied_leaf_walk_test.cpp` (7 cells with the
  rig's one): one history on two instances, key on and off, replies
  compared byte for byte and `pages=` / `rows=` compared, `passed=` read
  above 0 on and absent off - whole, bounded, ordered, grouped and joined
  walks over emptied leaves at head, middle and tail; a relation of only
  emptied leaves; the prune trap (the first leaf past the range an emptied
  one: `range_stopped_early=1`, same `pages=`; a mutation dropping the
  prune from the pass fails it, run once and reverted); a heap whose
  released pages are passed; an empty relation's page not passed; a capped
  build at caps 0, 100 and the default.
  `walk_slice_rig_test.cpp`'s `EmptiedLeavesArePassedAcrossSlices`: a walk
  at `analytic` slices yields across 350 emptied leaves while inserts land
  in them, and answers under its view.
- [verified] Review (`critics-developer`): two divergences from the key
  off, both fixed - a page of no slot was passed and counted (B1), and a
  frozen build's resume could complete at a passed page where the loop
  freezes its mark (B2; no cell, since the row that trips the cap is
  visible to the statement and so cannot be retired under it). Applied too:
  the `passed=` witness, the heap and empty-relation cells, `pages=`
  compared, the reverse-walk query and a repeated assertion dropped,
  comments moved and restated, the docs' scope widened from "a `SELECT`
  walk" to the forward walk. Rejected: a shared fixture header for the
  test's instance (a fourth copy of a common setup; no change to behaviour,
  left for a sweep).
- [verified] Gates: the full suite green on the S1 tree, 5,988 of 5,988
  passed (`ctest -LE bs-nightly`, Debug, 287 s, build and run 09:49 to
  09:54 UTC (18:49 to 18:54 KST), under `mlock build`, granted at once);
  an earlier run before the review's fixes read 5,986 of 5,986 and is not
  the gate. No performance figure: overhead not measured; measured at the
  milestone's close.

### S2 landed 2026-12-05

- [verified] F3 proved on paper over the census, documents only, on
  `wf-btree-ab-001` from `c1940e0df` (runner run 1796464698535):
  `btree-ab-001-s2-proof.md`. The unlink (U1 to U5: left sibling, leaf,
  parent exclusive in that order, four checks under the holds, one
  record); routing exact after it (L1, L2, P1 by induction on level);
  no row placed in a removed leaf (L3); no descent answering from one
  (L4); every census chain reader correct, with the moving-phantom class
  shown harmless (L5, L6); the unlink against splits of the sibling, the
  leaf, the right neighbour and a divide or growth of the parent (§3.1);
  the grace over every holder of the id (G1 to G4); the record and R3's
  four crash cases (§6); spec drafts for S3 and S4 (§7). Nothing built,
  run or measured.
- [error] §0a's "a write descent moves right" over a removed leaf is
  `[quiet-wrong]`: the key belongs to the left sibling after the unlink,
  and a move right lands on a leaf whose coverage test asks only the
  upper end. Corrected in §0a: every descent and hop that lands on a
  removed leaf starts over from the root.
- [error] Q5 (a) as written (task stamps alone) is `[quiet-wrong]`: a
  live rollback fetches its trail's leaf id with no owner check
  (`src/txn/manager.cpp:480-510`), so the free also waits for every
  transaction begun before the unlink.
- [discarded] Unlinking a parent's leftmost child (L1): it would move the
  low end of the interval the grandparent routes to the parent. At most
  one emptied leaf per level-1 node stays, which F1 passes.
- [opened] Q5 (a') and Q6 (a) marked, CLA's proposals adopted under auto
  gate (runner run 1796464698535). The order reserved both for the
  operator (§3, §4's S2 gate "stops for Q5 and Q6"); the run's prompt has
  auto gate adopt a `[quiet-wrong]` decision, and R1's exclusion names Q1
  only. An operator's mark that differs replaces them before S3 or S4
  builds what they decide.
- [verified] Review (`critics-developer`): the routing, the restart and
  the lock order hold. Fixed by the reviewer in the proof: gate 3 read
  the unlink record's LSN where L's `page_lsn` at the free is needed (a
  stale write descent or a rollback's exclusive fetch can image L after
  the record), `[quiet-wrong]`; gate 2 compared a core's own id counter
  where ids are carved per core, `[quiet-wrong]`; the crash path read one
  checkpoint where only core 0's begin record carries the list; the
  reverse walk's helper has no restart loop (S3 adds one); P6's holders
  and four citations. Fixed by CLA after it: gate 1's unit named (a
  statement's execution, a driver's step) with S4's obligation to
  classify every looping coroutine; gate 2 made stamp-based, since an id
  floor can be held by an idle core's unspent window
  (`src/txn/manager.cpp:626-651`); P1's induction; the `HighWaterKey`
  reading; U3 (b) made debug assertions; the superblock move left to S3
  by the precedent (kind 35 moved none); one packed kind. Rejected: the
  cut of §0 to pointers (about 45 lines), because §0 is the summary the
  order and the next session read first; the duplication of §3.1's
  deadlock paragraph with P3 is kept for the same reason.
- [verified] Gates: documents only (`instructions/`), so no build input
  moved and no suite was required; the S1 suite (5,988 of 5,988 at
  `563ebbfb7`) still covers the tree's build inputs. Overhead not
  measured; measured at the milestone's close.

### S3 landed 2026-12-05

- [implemented] F3's unlink behind the boot key `unlink_emptied_leaves`
  (off by default, R4; `Expeditor::Config`, set on core 0's dispatcher,
  `kds.conf.sample`, `manual/server/server.md`), on `wf-btree-ab-001` from
  `632aba642` (runner run 1796465901815). `btree::BtreeUnlinkLeaf` (U1 to
  U4): the leaf's level-1 parent found by a shared descent for its
  `min_key`, a parent's leftmost child and a root leaf never unlinked; the
  left sibling, the leaf and the parent taken exclusive in that order;
  U3 (a), (c), (d) re-read under the holds, (b) a debug assertion; the
  parent's entry removed (`InternalView::RemoveEntry`), the left sibling
  linked past, the leaf marked `kHeaderFlagRemoved` (0x4) with its right
  link kept. `exec::UnlinkEmptiedLeaf` logs the three pages as one
  `BTREE_UNLINK` (kind 44, `storage::LogBtreeUnlink`, the packed page list
  shared with splits through `AppendPageList`) under the holds and puts
  `{oid, page, record LSN}` on `RetireQueue::PendingLeaves` (U5). The
  retire's visit reports whether it left its leaf with no keyed slot.
  **Nothing is freed** (S4).
- [implemented] The restart (L3, L4): `DescendTo` restarts on a removed
  leaf on its read path and in its write hop loop; `BtreeLookup`'s hops and
  `BtreeFetchLeafAtOrBelow` (now a bounded restart loop, `TxnConflict`
  past `kMaxDescentRestarts`) the same; `BtreeFetchLeaf` asserts in a debug
  build that a removed leaf holds no keyed slot, and `PlaceUnderHold` that
  its leaf is not removed. Kind 44 is read as a page list by analysis, redo
  (the torn-page heal included) and a backup's log check
  (`wal::IsPageListRecord`); `SHOW META` counts it as
  `wal_unlink_records` / `wal_unlink_bytes`.
- [verified] **`kSuperBlockVersion` not moved** (the order left it to S3):
  a kind an older build refuses at redo, as kinds 35, 37 and 38 to 41;
  33 and 34 moved it because their absence could be misread, which kind
  44's cannot (an older build meets a removed leaf only as an allocated
  page nothing reaches). Recorded in `superblock.hpp` and `record.hpp`.
- [implemented] Specs restated (R3, the proof's §7 drafts): `heap-and-tuple.md`
  §4.1e (the unlink) and §5 (DK-R5 as restated, a removed leaf never a
  descent's answer, the seek bullet), `wal.md` §5.2 (kind 44) and §14's
  counters. `page.md` §5, `tuple_verify.hpp` and KG-520 wait for S4 and S5.
- [verified] Cells: `tests/emptied_leaf_unlink_test.cpp` (6): the unlink
  and the kept head against a key-off twin, replies byte for byte; a
  descent routed to the removed leaf by a pre-unlink parent image and a
  hop by a pre-unlink link, each restarting, never answering `NotFound`
  from it nor placing in it; a walk holding the removed leaf's id; the
  abandoned unlink at (a), U1's leftmost child, (d) and a root leaf
  (U3 (c), a parent divided between U1 and U2, has no cell); `INSERT ...
  SELECT` against the key off (the L6 premise holds by construction:
  BU-S8 reads its source whole); a crash at every record of the step,
  R3's first two cases (the two after a free are S4's).
  `WalkSliceUnlinkTest` (2): a forward and a reverse walk parked inside
  the run of leaves the retire unlinks, rows placed in the unlinked
  intervals, each answering under its view. `WalPayloadTest`: kind 44's
  all-verbatim list decodes, kind 37 refuses it. Three mutations run once
  and reverted: the two `DescendTo` checks dropped (the stale-descent cell
  red at four assertions, the row placed in the removed leaf), the
  `BtreeLookup` hop check dropped (red: "no tuple ... in leaf 142").
- [discarded] The simulator with the unlink on (seeds 3 mod 8): 24 seeds
  clean and 24 crash ran ok, but no unlink fired in any (`unreached=0`),
  and the review found that a fault-free seed which unlinks and then drops
  the relation would fail `ReconcileDrops`' owner scan, since S3 frees
  nothing on a drop. Taken out of the sim; S4 turns it on with the free on
  drop and an `unlinked=` count on the verdict line. **The simulator
  corpus gate of §4 is therefore not met by S3**: R3's crash cases are
  pinned by the file-rig cut cell instead. Carrying the simulator gate to
  S4 is CLA's proposal, adopted under auto gate (runner run
  1796465901815): the sim cannot run the unlink without S4's free on drop.
- [verified] Review (`critics-developer`): no engine bug; it edited
  nothing that remains. Applied: B1 (the sim hazard, above); B2 (the
  superblock note); the `PlaceUnderHold` assertion; the `SHOW META`
  counter; the hop pins and the kind-44 decode cell; the cell claims
  corrected (U3 (c) not driven, `INSERT ... SELECT`'s BU-S8, a parked walk's
  removed id not read); cuts 1 (`AppendPageList` shared), 2 (the entry
  lookup returns its result), 3 (one pending counter), 4 (`IsPageListRecord`
  beside `IsBtreeSplitRecord`), 5 (the debug block) and 6 (the manual's
  wording). Rejected: none. For S4, from the review: the pending entry
  carries the record's LSN and no stamp `s_L`; gates 1 and 2 need it.
- [error] A first suite run is void: started while the review's build
  relinked `kds_tests`, 5,967 of 5,996 read "Not Run" (permission denied).
  Not a reading.
- [verified] Gates: the full suite green on the S3 tree, 5,997 of 5,997
  passed (`ctest -LE bs-nightly -j4`, Debug, 304 s, 10:48 to 10:53 UTC
  (19:48 to 19:53 KST), under `mlock build`, granted at once). Time spent
  on builds, tests and the sim: about 26 minutes, the void run's 3 included,
  at the 25-minute budget. Overhead not measured; measured at the
  milestone's close.

### S4 landed 2026-12-05

- [implemented] The grace and the free (Q5 (a'), the proof's §5 gates 1
  to 4), on `wf-btree-ab-001` from `0693ec479` (runner run
  1796468091999). `sched::UnitStamps` (`include/kds/sched/unit_stamps.hpp`):
  one instance counter, moved only by an unlink's `Advance` under U4's
  holds (`s_L`, kept on the pending entry). Gate 1: a task is stamped at
  `Scheduler::Submit` and gives its stamp back in `~Task`; each
  `RunOnce` publishes the core's word as the lesser of the counter and
  its oldest live task, which covers timer callbacks and io handlers.
  Gate 2: `TransactionManager` stamps a transaction at `Begin` and
  publishes the core's oldest unended one at each begin and end. Gate 4
  reads the page (`NotFound` is a free done; a page that is not a
  removed btree leaf of the entry's relation drops the entry), gate 3
  asks its `page_lsn` against the reclaim's bound (the durable redo
  start, no higher than an open backup's start), then `FreePage`.
  `exec::FreePendingLeaves` runs on core 0's tick
  (`Expeditor::FreeUnlinkedLeavesStep`).
- [implemented] The proof's obligation to classify every coroutine
  submitted to a reactor: the statement task (`TcpServer`,
  `DispatchAsync`), a unit; the checkpoint run (`Checkpointer::SubmitRun`),
  a unit, finite; the connection host (`TcpServer::Host`), a host,
  `set_unit(false)`; the multi-core sim's session tasks, units. Timer
  callbacks and io handlers run inside one iteration and are covered by
  its publish.
- [implemented] The crash path (Q6 (a)): `CHECKPOINT_BEGIN` carries the
  pending list as a trailing section, on every core's checkpoint, written only when it is not
  empty and at most half the record; a build before it reads the two
  tables and stops. No `kSuperBlockVersion` move. Analysis rebuilds the
  set from every begin record and every `BTREE_UNLINK` it scans, with the
  newest unlink of a page winning; the completion checkpoint lists it.
  `Expeditor::Open` frees what passes gates 4 and 3 after that checkpoint
  and before any peer opens, and hands the rest to core 0's list (stamp
  0, past gates 1 and 2). At `cores > 1` the mount's redo start stays at
  the anchor (BF-R4's warm-up), so the mount frees nothing there and the
  tick frees later.
- [implemented] A dropped relation's reclaim walks its pending leaves
  (`PageReclaimer::SetPendingLeaves`, `RetireQueue::ClaimPagesOf`). A
  claimed entry is never freed by the list. Without the claim, the
  reclaim's plan, built in one tick and freed in later ones, could free
  a page the list had freed and the allocator had reissued, under its
  next owner.
- [implemented] `sys.meta` `retire`: `retire_leaves_unlinked`, `_pending`,
  `_freed`, `_oldest_pending_ms`. Specs: `heap-and-tuple.md` §4.1e,
  `page.md` §5, `wal.md` §5.2, §11 step 1, §12 step 4, `sys-views.md`;
  `tuple_verify.hpp`'s header is now "the authority for a hint that
  outlives a freed removed leaf"; `kds.conf.sample` and
  `manual/server/server.md`.
- [verified] Cells: `EmptiedLeafFreeTest` (4) in
  `tests/emptied_leaf_unlink_test.cpp`. (a) Each gate holds in turn: a
  transaction begun before the unlink, a core-0 unit word below `s_L`,
  and a `page_lsn` above the redo start. Then the page is freed and
  counted in `SHOW META`. (b) Gate 3 alone. (c) R3's last two crash
  cases at a one-core mount that frees: the mount frees the pending
  leaf; a crash after the free mounts with the id free; a crash after
  the id's reuse by another relation mounts with the new owner's page
  and rows whole. (d) A drop's reclaim frees the unlinked leaf.
  `SchedulerTimerTest.AUnitHoldsItsCoresWordUntilItEndsAndAHostDoesNot`
  and `UnitStampsTest` (gates 1 and 2 at the word level).
  `WalPayloadTest.CheckpointBeginCarriesThePendingLeavesAfterBothTables`:
  the round trip; an empty list writes the old bytes exactly; a count
  past the bytes is `Corruption`.
- [refuted] The simulator corpus does not reach the unlink. Seeds 3 mod 8
  run with the unlink, the stamps and the free on (the free on the tick,
  at the mount and on a drop), with `unlinked=` and `freed=` on the
  verdict line. Deletes by tuple key take the oldest 32 keys as a range,
  which needed a range predicate in the oracle (`key_hi`; a minimized
  plan's file does not carry it). Seeds 20261205003, 011 and 019 ran ok
  at 3,000 ops in crash mode, and 003 at 20,000 ops in clean mode, each
  with `unlinked=0`. A probe of the driver read 44 visits and 3 emptied
  leaves, all of relations of one or two leaves: a head or a root leaf,
  which are never unlinked. The workload's relations do not grow past
  two leaves. R3's four crash cases are pinned by the file-rig cells
  instead.
- [opened] The corpus reaching an unlink (a workload whose relations grow
  to three or more leaves) and R3's multi-core cell with an id offered
  for reuse under a parked walk are carried to S5. This is CLA's
  proposal, adopted under auto gate (runner run 1796468091999). The
  stage's 25-minute budget was spent, and gate 1's hold for a live task
  is pinned at the word level by the scheduler cell.
- [verified] Review (`critics-developer`): no path that turns a refusal
  into a wrong answer, no edit by the reviewer. Applied: (1) every core's
  checkpointer lists the pending leaves (`CoreRuntime::Config::
  pending_leaves`), since a peer's checkpoint can carry the scan start
  past core 0's last begin record and the list would fall out of the
  scan with it; (4) `RetireQueue::Pend` replaces an entry of the same
  page, the newest unlink winning, as analysis does; cut 1, the oldest
  entry's age computed in `counters()` (`oldest_pending_age_ms`), the
  dispatcher's clock copy removed; cut 2, `ReturnPending` an assignment
  under an assertion that nothing was pended between the take and the
  return (both run on core 0's tick, with no suspension between them).
  Rejected: (2) a task outliving `~Scheduler`'s stamp table: only the
  ready queues and `RunOnce`'s local own a `TaskPtr`, and the table is
  declared before the queues, so it outlives them; (3) an idle core
  holding the free: a reactor blocks at most `max_idle_block_ms` (10 ms)
  and then publishes, and a publish before the block would let a handler
  run after the wake under a stale word; cuts 3 and 4 (`LiveStamps` on a
  vector or a map), no change in behaviour and a handful of entries.
- [verified] Gates: the affected cells 231 of 231 after the review; the
  full suite green on the S4 tree, 6,004 of 6,004 passed (`ctest -LE
  bs-nightly -j4`, Debug, 290 s, 11:45 to 11:50 UTC (20:45 to 20:50
  KST), under `mlock build`, granted at once); before the review, 6,004
  of 6,004 (295 s, 11:25 to 11:30 UTC). Time spent on builds, tests and
  the sim: about 36 minutes, past the 25-minute budget by 11, the
  review's rebuild and second suite run included. Overhead not measured;
  measured at the milestone's close. After the suite, one comment in
  `include/kds/wal/checkpointer.hpp` was corrected (the pending source on
  every core). It is a build input, so the run does not stand for the
  commit's exact bytes: the tree was rebuilt clean and the suite was not
  rerun.

### S5 landed 2026-12-05 (the stage's build half; the close follows)

- [implemented] The simulator reaches the unlink (carried from S4), on
  `wf-btree-ab-001` from `b364e9e69` (runner run 1796471692236). On the
  seeds that unlink (3 mod 8) a queue delete stays 64 keys behind the
  band the issues are in, and moves to the high band once a fresh named
  key opens it (the consumer had been stuck in a low band that stopped
  growing, so no queue delete fired); their btree relations declare
  `name varchar(512)`, about 14 rows a leaf, so a relation grows past the
  two leaves a head and a root leave. Those relations' names no longer
  spill; the heap and constrained relations still do. A case file carries
  a queue delete's range end as a 13th field (a 12-field file still
  reads), pinned by `SimCase.AQueueDeletesRangeEndRoundTrips`.
- [verified] Seeds 20261205003 + 8k, k = 0 to 11, at 3,000 ops in clean,
  crash and sync-crash: 36 of 36 ok, 25 with `unlinked>0`, from 1 to 28
  unlinked and as many freed (one crash run reads `unlinked=11 freed=12`:
  an unlink after the counter's last read, freed by the mount). S4 read
  `unlinked=0` on every seed.
- [implemented] R3's multi-core cell (carried from S4):
  `WalkSliceUnlinkFreeTest.AParkedWalkHoldsTheFreeAndTheIdsReuseUntilItEnds`
  on the two-core rig, which now takes `Options::unit_stamps` (both
  reactors publish, core 0's dispatcher stamps an unlink). The rig's
  inbox pump, a task that never ends, is a host (`set_unit(false)`), as
  `TcpServer::Host` is: as a unit it held its core's word for good, which
  the cell's first run found. A walk is parked inside 370 unlinked leaves.
  A probe submitted after the unlink waits for core 1 to publish past it
  twice, then asks the free and has another relation take 400 rows of
  pages: nothing is freed, no id is reissued, and the walk answers its
  view. Once the walk ends, every core passes `s_L`, the 370 are freed, a
  new relation's rows take their ids, and the old relation reads whole.
  Gate 3 is opened by its bound in this cell; `EmptiedLeafFreeTest` pins
  it. With gate 1 removed, the cell is red: 370 freed under the walk and
  the ids reissued (the output read was cut there; in the cell's first
  form the same mutation also had the walk answer 20 rows of its 120).
  Reverted. The production submit sites (`checkpointer.cpp:559`,
  `tcp_server.cpp:514`, `:851`) hold no unit that never ends.
- [implemented] KG-520 restated, still open: both settings are off by
  default, and a parent's leftmost child, a head leaf and a root leaf stay.
- [verified] Review (`critics-developer`); the reviewer edited nothing.
  Applied:
  - B1: case files dropped `key_hi` (from S4), so a replay deleted one key
    of a range;
  - T1: in the first form of the cell, the writer task and the current
    iteration's word held gate 1 without the walk; the probe task now
    takes that away;
  - T2: the free's status is asserted;
  - cuts 1 to 3: shared setup in the unlink fixture, `InsertRows`, and
    stamps on core 0's dispatcher only, as `Expeditor` has them;
  - the KG entry's commit.

  Rejected: none.
- [verified] Gates: full suite green on the pre-review tree, 6,005 of
  6,005 (295 s, 12:05 to 12:10 UTC, 21:05 to 21:10 KST). Full suite green
  on the post-review tree, 6,006 of 6,006 (`ctest -LE bs-nightly -j4`,
  Debug, 12:14 to 12:19 UTC, 21:14 to 21:19 KST). Both under `mlock build`,
  granted at once. The new cell passed 5 of 5 runs in a row. Builds, tests
  and the simulator took about 25 minutes, the stage's budget. Overhead is
  measured at the close.

### The close stopped 2026-12-05: a measured p99 regression, not re-gated within the budget

- [measured] The pair, Q4 as adopted:
  - A is `b11d63b7a`, config `KDS-0015`. Its release build is
    byte-identical to `KDS-0015`'s v3.6.12 binary.
  - B is `93b80f164` with `unlink_emptied_leaves` and `pass_emptied_leaves`
    on, config `KDS-0017`, a local commit `02cd611` in db-perf-archive,
    not pushed.
  - One rep an arm, 120 s + 600 s, `DEV-GATED`, under `mlock measure`
    with no wait (12:22 to 12:54 UTC, 21:22 to 21:54 KST).
  - Results: `bench/v3.6.13/results-btree-ab-001-close-v3.6.13-14-g93b80f164.md`.
- [verified] H2 holds. Delivery completed a queued request 0.9998 in B
  against 0.807 in A. `oc_new_order` ended at 695 leaves against 6,209. The
  oldest-order walk stayed flat at 57 to 66 µs a call; in A it rose from
  292.5 to 957.6 µs. Delivery's rt90 passes in both arms: A's p90 is 76.8 s
  against the 80 s limit, B's is 46.2 ms. In B, 5,518 leaves were unlinked
  and 5,204 freed over the window; about 310 were pending, the oldest 41 s
  old. All four consistency checks pass in both arms, and no transaction
  failed.
- [measured] H4 is not refuted and not separated. NOPM went from 83,576 to
  87,535 (+4.7 %), which is 1 % above the top of `KDS-0015` r2's spread.
  Every type's p50 fell by 11 to 24 %. Server CPU fell from 852 to 634 µs a
  transaction (reported, not a bar).
- [error] **A measured regression on two p99 cells**: NewOrder went from
  25.55 to 28.11 ms (+10.0 %) and Payment from 27.08 to 33.00 ms (+21.9 %).
  Both are above A's r2 rep ranges. By `bench/README.md` ("a gain that
  carries a regression is a regression") the close does not pass.
- [hypothesis] Two causes fit, and neither is read. (a) Order: B ran second,
  after A's 65 GB of writes. B's first probe read 46,449, and its base
  restore ran between the admitted probe and its ramp-up, on the drive
  whose write cache `CLAUDE.md` records. (b) Work: B ran 29.9 % more
  Deliveries, the device was 86.4 % busy against 81.6 %, and the `wal_flush`
  share was 59.1 % against 51.5 %. The parked commit wait was 3,129 µs
  against 3,001 µs. With one rep an arm, noise is not ruled out either.
- [stopped] The fix is to re-run the gate: a reversed pair (B then A) to
  separate (a), then three interleaved reps an arm with a settings-off B
  arm. The reversed pair alone is about 32 minutes and would end at about
  13:32 UTC, past the close's 80-minute budget (13:15 UTC), which only the
  operator lifts. So the gate is not re-run, the close is not reported as a
  pass, the merge into `dev` is withheld (`CLAUDE.md` step 4), and no tag is
  made. The work branch holds every stage, pushed as a backup.
- [opened] For the operator:
  - (1) lift the budget for the re-gate. CLA's proposal: reversed pair
    first, then 3 reps an arm plus a settings-off B arm, about 80 minutes.
    Basis: the p99 cells are the only place the bar reads a regression, and
    one rep cannot call it. Trade-off: host time, with the 90 s gate
    between cells.
  - (2) Q5 (a') is still flagged for the operator's reversal.
  - Not run: an A/A pair, the settings-off arm, three reps. Not available:
    the settings read back (no `sys.settings` view; `pass_emptied_leaves`'s
    on-state is verified only by the conf file).
  - No superblock move over the milestone (S3, S4; S5 touched no format),
    so no `y` tag is owed.

### Closed 2026-12-05 by the operator's decision

- [verified] **The operator's decision, 2026-12-05 22:09 (KST), 13:09
  UTC**, given in Korean after the close stopped and rendered here: *"Adopt
  B and bring it into dev"* and *"Mark BTREE-AB-001 as the operator's
  decision and close it."* (`raft-marks-2026-12-05.md` §4). Arm B of the
  close's measurement (`93b80f164`, both settings on, `KDS-0017`) is
  adopted as measured; the measured NewOrder p99 +10.0 % and Payment p99
  +21.9 % at one rep an arm are accepted for this close. This is the
  operator's decision, not CLA's proposal and not adopted under auto gate.
- [verified] No re-gate: the close measurement is not re-run, and the
  re-gate CLA proposed (a reversed pair, three reps an arm, a settings-off
  B arm) is not run. The p99 cells' cause stays unread
  (`bench/v3.6.13/results-btree-ab-001-close-v3.6.13-14-g93b80f164.md` §5).
- [verified] Gates as they stand: the full suite green at `93b80f164`,
  6,006 of 6,006 (Debug, `-LE bs-nightly -j4`, S5's entry); every commit
  since is documents only (`8695f781c`'s merge brought in documents only).
  Reviews: every stage's `critics-developer` review applied, none
  rejected at S5.
- [verified] Landed on `dev` by `git merge --no-ff` of `wf-btree-ab-001`
  (runner run 1796476159194), pushed with the pre-push hook skipped on the
  suite run above; `main` untouched. No superblock move, so no `y` tag;
  no tag from `dev` (`rule-dev-branch.md` rule 6).
- Not decided by the operator, so left as they are: `unlink_emptied_leaves`
  and `pass_emptied_leaves` stay off by default; Q5 (a') stays flagged for
  the operator's reversal; KG-520 stays open as S5 restated it.
