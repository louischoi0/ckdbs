# Work order BTREE-AB-001 - an emptied leaf taken out of a range walk: Delivery's oldest-order walk bounded

Status: **OPEN 2026-12-05** (workflow mode, auto gate, runner run
1796462031074, on worktree `wf-btree-ab-001` from `b11d63b7a`); Q0 (a)
and Q2 (a) marked as CLA's proposals under auto gate; **S0 landed** (the
census, H1 holds in-process, `btree-ab-001-s0-census.md`); **S1 landed**
(F1 behind `pass_emptied_leaves`, off by default; runner run
1796462932893). Written by CLA in a Claude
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
  auto gate.
- **R2. A proof precedes every build** `[quiet-wrong]`: for F2, that a
  table entry exists only while its leaf holds no keyed slot, across the
  placement door, a split, a heap relation (excluded by page kind) and a
  parked walk; for F3, every descent consumer named.
- **R3. F2 carries a byte-for-byte contract suite**, as Cabin does, and a
  spec section stating its class: authoritative while present, droppable
  wholesale with no result change.
- **R4. Behind a setting that defaults to today's walk.**
- **R5. Measurements' method is the operator's** (`CLAUDE.md`).
- **R6. Landing** is `rule-dev-branch.md`'s; overhead at the close.

## 3. Items for the operator (BTREE-AB-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 and S1 (census and F1); (b) through the close | (a) until Q1 is marked | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796462031074), 2026-12-05 |
| Q1 `[quiet-wrong]` | TXN-AA-002-Q3 (b): may a reader trust a fact about a leaf it does not read | (a) yes, as F2; (b) yes, as F3 (DK-R5 reopened); (c) no: F1 only | (a): one or two stages against F3's several, droppable, nothing on disk; F3 if a bound across restarts and runs longer than 600 s is required | open; **the operator's own mark only** (R1) |
| Q2 | Whether F1 is inside TXN-AA-002-R6 | (a) outside by the letter (no stored fact); (b) inside Q3 (b)'s title | (a): the predicate is the read's own under the same hold | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796462031074), 2026-12-05, at S0 (S1 builds on it) |
| Q3 | F2's table shape | (a) 2-way sets, sized to the dead leaves of every district; (b) direct-mapped | (a): direct-mapped thrashes about 9 % of a district's dead leaves (record §4.4) | open until S2 |
| Q4 | The close's measurement | C02 A/B, method the operator's | asked at the close | open |

## 4. Stages

Five stages: a large milestone; no group tags (nothing lands on `main`
from this order, `rule-dev-branch.md` rule 6).

| stage | what | gate |
|---|---|---|
| **S0** | The census: every reader of a leaf chain, every placement door, every descent consumer; H1 by a spike if a run is allowed | documents only; review |
| **S1** | F1 behind a setting, per Q2 | review; full suite |
| **S2** | F2 or F3 on paper per Q1: the proof (R2), the spec section (R3), Q3 | documents only; **stops for Q1** |
| **S3** | The form Q1 marks, behind a setting, with its contract suite | review; full suite; simulator corpus |
| **S4** | The close: H2 to H4 by Q4, overhead A/B, KG-520 restated | the close's suite |

## 5. What BTREE-AB-001 does not do

- It does not skip a row whose deleter is undecided, return 0 rows from a
  losing `DELETE`, or reuse an emptied leaf for appends (record §4.4,
  rejected).
- It does not change the driver or the templates.
- It does not touch Delivery's non-walk hold `K` (DLV-5, refuted as
  designed nothing).

## 6. What must be met first

- The operator opens the order (Q0). S3 waits for Q1's mark.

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
