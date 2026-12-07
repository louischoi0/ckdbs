# Work order BTREE-AC-001 - a root-growth refusal answered with no re-run: why BA-S14's re-run did not take a concurrent load's `INSERT`, and the cure

Status: **CLOSED NARROW 2026-12-07**, untagged (§8, S2), opened at `91d6d77b4`
(`v3.6.22-5-g91d6d77b4`), in workflow mode on worktree `wf-btree-ac-001`,
under auto gate (Marks, §4a). S0, S1 and S2 landed. Narrow: the close's
suite is not green, its one red cell pre-existing and unrelated (§8, S2).

Written 2026-12-07 by CLA in a claude.ai
session in a clone's checkout on `dev` at `057d9e02a`
(`v3.6.22-4-g057d9e02`), documents only, on the operator's words of
2026-12-07, given in Korean and rendered here: *"Look at the recent root
insert btree issue"*, then *"Write a milestone and push to dev"*
(`raft-marks-2026-12-07.md` §9). **Nothing was built, run or measured.**
Inside this file `S0`, `R1`, `Q1` are `BTREE-AC-001-S0`, `-R1`, `-Q1`.

**Source**: `docs/inflight/bugs/root-growth-refusal-reaches-a-concurrent-load-insert.md`
(`057d9e02a`), and CLA's reading of the code at that commit, §1 below.
Names no order it follows: BA-S14 (BA, closed) built the re-run and FX-S1
(FX, closed narrow) the stale root's re-read; both are two-letter orders
and gain no number (`docs/rules/rule-document-ids.md` §3).

Tags: `[source-read]` at `057d9e02a`, in the checkout named above;
`[observed]` the bug file's run of `v3.6.22` (`522fd8c4a`), whose
`src/storage/btree/`, `src/server/command_dispatcher.cpp` and
`src/server/kwp_session.cpp` are byte-identical to `dev`'s by that file;
`[design]` CLA's reading, unverified.

## 0. What BTREE-AC-001 is

`[observed]` A four-connection OLTP-C load into a fresh `cores = 8`
instance had one prepared single-row `INSERT INTO oc_stock`, inside an
explicit 1,000-row transaction, refused `TXN_CONFLICT retryable=1` by
`SecureParents`' grown-over check one second in. The statement had written
nothing, which is the refusal BA-S14 re-runs inside the engine and KG-057
says "no longer reaches the client". It reached the client, and the
loader, which retries nothing, stopped.

The order finds why the re-run was not taken, by a rig that reaches the
refusal and reads the re-run's own test at it, and then builds the cure
that reading names. It is a correctness-of-contract order: nothing wrong
was answered, but a documented guarantee did not hold in the case most
likely to need it - several sessions growing one fresh tree's root.

## 1. What is read already `[source-read]`

1. **The path is the re-running one.** A KWP `C_EXECUTE` is dispatched by
   `TcpServer::SubmitStatement` through `DispatchAsync`
   (`src/server/tcp_server.cpp:846`), whose first run and every re-run sit
   under `MayParkScope(allowed = true)`
   (`src/server/command_dispatcher.cpp:1228`, `:1321`). So `EndWrite`'s
   `(may_park_ || reruns_structural_)` (`:19864`) held. The bug file's
   candidate 1 as worded - an execute reaching `EndWrite` with neither
   flag - is not this path.
2. **The refusal is marked and carried.** `SecureParents` notes the
   refusal before it returns (`src/storage/btree/btree.cpp:625-627`);
   `InsertOneRow`'s caller returns `Refused(carried)` with the code
   unchanged for a single-row statement
   (`src/server/command_dispatcher.cpp:10644-10656`), so
   `StructuralRerunDue`'s code test (`:1458`) held.
3. **The 35 us is one run's time, not the statement's.** `DispatchAndStage`
   reads its start per run and logs per run (`:1539`, `:1560`, `:1734`),
   so the bug file's inference from 35 us to "no re-run" does not follow
   from the time.
4. **The log's line count does say it.** A refused placement logs one
   `[btree]` warning (`:11896-11900`) and one `[query]` warning
   (`:1722-1736`) per run. `[observed]` `kds.log` holds one of each. So
   exactly one run was refused; had a re-run then succeeded the client
   would have read `INSERTED`. `StructuralRerunDue` returned false on its
   first asking, and the bug file's candidate 3 is out.
5. **The deadline is unlikely.** `RerunAdmitted`'s deadline is the fault
   net, 1 s by default (`include/kds/txn/lock_table.hpp:461`), and the
   run's `kds.conf` sets no `lock_wait_fault_net_ms`. Its `Streamed()`
   test reads a portal made new at each `C_BIND`
   (`src/server/kwp_session.cpp:736`). Candidate 2 is not ruled out by
   reading alone: whether `AwaitStatementWaits` ran first and spent the
   statement's one deadline is H2's question.

What is left is the thread-local note itself being false when
`StructuralRerunDue` read it (`:1458`): cleared by `EndWrite`, or by
another statement's `StageStatement`.

## 2. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | The statement's trail had moved before the placement was refused, so `EndWrite`'s `trail().size() == statement_trail_mark_` failed and it cleared the note (`:19864-19867`). The encode precedes the placement and "a spill is a trail entry" (`:11604-11606`); a foreign-key check's hold or an assertion reservation are the other writers to read | the rig's refusal with the trail's size and the mark logged at `EndWrite`; `oc_stock`'s schema read for a spilled cell at `inline_cell_width = 64` | the two equal at every refusal the rig reaches |
| H2 | The refused run's outcome carried a wait (`StatementWaitsPending`, `:756-764`), so `AwaitStatementWaits` parked the statement between `EndWrite` and `StructuralRerunDue` (`:1252`, `:1315`), and another statement of the core cleared the thread-local in `StageStatement` (`:1571`) | which of the outcome's wait fields were set on the refused run; the note's value at `EndWrite`'s exit and at `:1315` | no wait field set, or the note unchanged between the two points |
| H3 | Neither: the note was cleared inside the run by a caller that recovered from an earlier refusal after the placement's (`:10731`, `:12216`, `:13086`, `src/exec/step_vm.cpp`), or `txn_`/`clock_` was null | the same two readings, and a watch on `ClearStructuralRefusal`'s callers in the rig | H1 or H2 holding |
| H4 | The cure makes the refusal unreachable from a client in the rig, and a statement that did write before its refusal is still answered, never re-run | the rig run 20 times with the cure: zero refusals answered, `contention_structural_reruns` above zero; a cell whose statement writes a row first and is then refused | a refusal answered, or a re-run of a statement that wrote |

## 3. Rules

- **R1. The cause is read before a cure is built** (`CLAUDE.md`,
  "Re-measure a premise before building the fix"): S1 builds what S0's
  reading names, and S0 ends by naming it.
- **R2. `[quiet-wrong]`: a statement that wrote is never re-run.** BA-R11
  and `txn.md` §9 (no statement-level rollback) stand. If H1 holds, the
  cure is not "ignore the trail": an entry written before the refusal is
  either undone exactly before the re-run or kept from being written
  before the placement is secured, and which is Q2's.
- **R3. The note's lifetime is one run's.** If H2 holds, the fact travels
  on the run's own outcome, as `poison_withheld` does (BA-S15, `:1332`),
  never on a thread-local read after a suspension point.
- **R4. The rig is a suite cell**, not a bench: sessions on different
  cores, each in an explicit transaction, inserting ascending keys from
  disjoint ranges into one fresh BTREE relation, reading
  `contention_structural_reruns` and `contention_refused_btree_secure`
  from `sys.meta`. If the multi-core harness (`ckdbs-sim-mc`) reaches it
  deterministically, the cell lives there.
- **R5. No setting, no format event, no default moved.** A guarantee
  already documented is made to hold.
- **R6. Landing** is `docs/rules/rule-dev-branch.md`'s. No overhead A/B
  unless the cure adds work to a statement that is not refused (Q3).

## 4. Items for the operator (BTREE-AC-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through the close | (b) | open |
| Q1 | If the rig does not reach the refusal in S0's budget | (a) close narrow with the readings by code alone; (b) force it by a test seam that grows the root between a descent and its secure | (b): the seam exists in kind (`after_write_scope_for_test_`), and a refusal seen once in 23 loads may not come in 25 minutes | open |
| Q2 | H1's cure, if H1 holds | (a) the trail entry's write moved after the placement is secured; (b) the entry undone before the re-run; (c) the refusal kept, documented as answered | (a) where the entry is a spill's (the order is the encode's, and BB §1.4's "borrow precedes encode" is untouched); (c) is KG-057 restated and no cure | open |
| Q3 | The close's measurement | (a) the suite and the rig only; (b) an overhead A/B as well | (a), unless S1 touches the unrefused path | open |
| Q4 | Whether the same test is audited at the other six sites BA-S14 names and at the pool's re-run (`pool_refused_`, same trail test, `:19878-19880`) | (a) in S0's census; (b) not in this order | (a): one test, one reading | open |

## 4a. Marks

Every mark below is **CLA's proposal, adopted under auto gate (runner run
1796651682535)**, not the operator's word; each can be reversed.

- **Q0 (b)**: opened through the close.
- **Q1 (b)**: the seam `storage::ForceGrownOverForTest`
  (`include/kds/storage/insert_placement.hpp`), read in `SecureParents` only
  where a tree is about to grow a level. The natural two-core race also
  reached the refusal in every run (§8a), so the seam is kept for the
  deterministic cells, not because the race failed to reach it.
- **Q2 (b), restricted to spills - a departure from the order's proposal
  (a)**: before a re-run, the statement's own trail entries above
  `statement_trail_mark_` are compensated and dropped **only when every one
  of them is a `kVarHeapAppend`** (the statement placed no row); any other
  entry keeps today's answer (R2). Why not (a): moving the spill after the
  secure puts the var-heap append - a page fetch that can miss, an undo
  append and a `VARHEAP_APPEND` record - inside the hold of the leaf and
  every secured parent, a no-refuse window it does not fit, and changes the
  placement's interface for every insert. Why (b) is exact for a spill:
  the compensation is `TransactionManager::Compensate`'s var-heap arm,
  `ReleaseVarHeapSlot` logged under the transaction's id; a released slot
  is a tombstone never reused and releasing it again is a no-op
  (`include/kds/storage/varheap.hpp:249-267`, `src/storage/varheap.cpp`'s
  `PageAppend` taking only slot `nr_slots`), so the undo record the append
  left in the chain, re-released by a loser's undo
  (`src/txn/recovery_undo.cpp:51-72`), does nothing; a live `ROLLBACK`
  walks the trail, not the chain (`TransactionManager::Abort`), and never
  sees the dropped entries; a version walk reads a `kVarHeapAppend` link as
  no version (`src/txn/visibility.cpp:54-61`); no row ever named the
  released value. (c) is KG-057 restated and no cure. **Narrowed at S1**
  (CLA's proposal, adopted under auto gate, runner run 1796652915794): no
  release in an explicit transaction holding an assertion reservation,
  the pool re-run's `[quiet-wrong]` guard, because an `UPDATE` reserves
  before it spills and a re-run the release admitted would reserve again.
  There the refusal is answered as before the cure.
- **Q3 (a)**: the suite and the rig only. The cure runs only on a statement
  already refused; an unrefused statement's path gains nothing to execute.
  If S1's diff reaches the unrefused path, this mark is re-read at S1.
- **Q4 (a)**: the census is §8a's item 4.
- **The close narrow on a pre-existing red cell** (CLA's proposal, adopted
  under auto gate, runner run 1796654059368): the close's suite fails only
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
  which failed before this order opened (`f1ccec2d3`, `6bcd4f139`), is filed
  in `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`
  and lies in drop and reclaim, which this order does not touch (§6). Per
  `CLAUDE.md`'s "A close reads its suite green, or names what is not", it is
  named and the close is narrow; it is not fixed here and not read as a pass.

## 5. Stages

Three stages: a small milestone, `z` raised once at its close.

| stage | what | gate |
|---|---|---|
| **S0** | The rig (R4, Q1), the readings of H1 to H3 at a reached refusal, the census of Q4, and the cure named; the bug file amended with §1 and the reading | review; the rig's cell red as written (it documents the bug) or tagged expected-fail |
| **S1** | The cure under R2 and R3; the rig's cell green; `heap-and-tuple.md` §5's re-run sentence and KG-057 restated; the bug file deleted (`docs/inflight/bugs/` holds what is not yet fixed) | review; full suite |
| **S2** | The close: H4's 20 runs, Q3 | the close's suite |

## 6. What BTREE-AC-001 does not do

- It does not make the grown-over refusal itself rarer (a secure that
  re-reads the root, a B-link move at the root: BA-Q10 and DK-Q10 stand).
- It does not change db-perf-archive's loader, whose missing retry is
  tracked there.
- It does not touch the index trees' three unmarked sites
  (`include/kds/storage/insert_placement.hpp`), whose refusals are
  answered by design.

## 7. What must be met first

- The operator opens the order (Q0). Nothing else precedes S0.

## 8a. S0's readings (`[measured]` on worktree `wf-btree-ac-001` at `91d6d77b4` plus S0's rig, Debug)

The rig is `tests/btree_ac_root_growth_rerun_rig_test.cpp` (R4): one
fresh `CREATE TABLE t (id int64 PRIMARY KEY, s varchar(W)) BTREE`, rows of
a 20-byte string, `W = 16` (capacity 13: every row spills) or `W = 32`
(inline). `kAnsweredAfterASpill = true` holds the bug as the spilled
cells' expectation until S1 flips it.

1. **`oc_stock` spills every row** `[source-read]`: db-perf-archive's
   dialect renders `Str(24)` as `varchar(24)` (`harness/oltpc/src/dialect.rs:22`),
   capacity 21, and the loader writes ten `rng.word(24)` values a row
   (`harness/oltpc/src/oltpc.rs:203`). The encode precedes the descent
   (`src/server/command_dispatcher.cpp:11599-11606`), so ten or eleven
   `kVarHeapAppend` trail entries precede every refusal the placement can
   raise.
2. **Forced cells** (seam, one session on core 0, 400 rows): with inline
   rows the one refused growth is re-run, in `BEGIN` and in autocommit -
   no client answered, `contention_structural_reruns` +1, `COUNT(*)` 400.
   With spilled rows the refusal reaches the client
   (`would grow a level over page`) with 0 re-runs, in both.
3. **The race** (two cores, one `BEGIN` of 600 rows each, keys from
   1,000,000 and 2,000,000, 5 rounds a run, 10 runs each):

   | rows | secure refusals | parent / descend | re-runs | writers answered |
   |---|---|---|---|---|
   | spilled | 25 (2 or 3 a run) | 0 / 0 | 0 | 25 |
   | inline | 29 (2 to 4 a run) | 0 / 0 | 29 | 0 |

   **H1 verified; H2 and H3 refuted on this path**: the same race on the
   same `DispatchAsync` path re-runs every refusal when no trail entry
   precedes it, so neither a park nor another clearer reaches the note;
   the spill is the whole difference. The bug reproduces in every run
   of the two-core cell, far more often than the 1 in 23 loads observed.
4. **Q4 census** `[source-read]`: of the four marking sites, descend,
   parent and secure are on the insert path, after the encode, so all
   three carry the bug for a spilled row (only secure was reached here);
   the lookup site precedes any spill (an `UPDATE` encodes after it finds
   its row), and an `UPDATE` moving a key re-enters the insert path. The
   pool re-run (`pool_refused_`, `:19878-19880`) applies the same trail
   test, so a pool refusal after a spill is answered too; the cure covers
   it by the same compensation, its assertion-reservation guard
   unchanged. **A fourth place, refuted at S1** `[measured]`: `EndWrite`'s
   first two trail tests, the undecided-holder wait (`NoteBlockingWriter`)
   and the relation-lock wait, read the same mark, but a named key's `X`
   borrow is taken before the encode (`BorrowOrWait` ahead of `encode()`,
   "the borrow always precedes the encode"), so its wait is noted with the
   trail at the mark: two S1 cells (a spilled `INSERT` behind another
   session's undecided insert, and behind its undecided delete, of the
   key) parked with the cure disabled, and were dropped as covering
   nothing the cure changes. A spill can precede such a wait only by a
   race on the issued-key round or the hashed-home fallback; the cure
   covers those by the same release, with no cell.
5. **The cure named for S1** (Q2 as marked in §4a): at the top of
   `EndWrite`'s refused arm, before all four trail tests, a refused
   statement whose trail above `statement_trail_mark_` is all
   `kVarHeapAppend` has those entries compensated and dropped (a
   `TransactionManager` method over the tail), so every test reads an
   unmoved trail; any other entry above the mark keeps the refusal (R2).
   Two requirements: a release that fails (a full pool) keeps the entries
   and today's answer, and runs holding no pin, as `Abort` does; and the
   transaction's `last_undo_ptr_` is not moved back - the compensated
   records stay in the chain, so the transaction still writes a commit
   record, which recovery's reading of those records needs. The note stays
   a run's (R3 is moot: H2 refuted).

## 8b. S2's readings (`[measured]` on worktree `wf-btree-ac-001`, Debug)

H4, the rig run 20 times as 20 processes (`build/tests/kds_tests
--gtest_filter='BtreeAcRootGrowthRerunRigTest.*'`, one XML each, under
`mlock build`), the two-core cells' recorded properties summed:

| tree | cells run | failed | cell | secure refusals | re-runs | writers answered |
|---|---|---|---|---|---|---|
| `ddb5f0a0a` (S1's code, 7 cells) | 140 | 0 | spilled | 50 | 50 | 0 |
| | | | inline | 62 | 62 | 0 |
| S2's tree (9 cells) | 180 | 0 | spilled | 52 | 52 | 0 |
| | | | inline | 58 | 58 | 0 |

**H4 verified**: zero refusals answered, `structural_reruns` above zero
(per run 0 to 5: a run whose race met no refusal reads 0). Against S0's
uncured reading (spilled: 25 refusals, 0 re-runs, 25 answered), the
spilled cell now matches the inline control. The R2 cells, in autocommit
and inside `BEGIN`, answered their one refusal and re-ran nothing in every
run. The bar cell fails when the bar is removed from `EndWrite` (a mutation
run: 1 re-run, 0 answered), so it discriminates.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-07, not opened

Written from the bug file and the reading of §1 at `057d9e02a`. Not built,
the suite not executed, nothing measured. Category `BTREE`, letters `AC`
(after `AA` and `AB`).

### S0 - 2026-12-07, landed

[verified] H1 holds, H2 and H3 refuted on this path; the cure is named
(§4a Q2, §8a item 5). Opened at `91d6d77b4` under auto gate, every mark
CLA's proposal (§4a). Built: the seam `storage::ForceGrownOverForTest`
(read only where a clustered tree is about to grow a level) and the rig
`tests/btree_ac_root_growth_rerun_rig_test.cpp` (four forced cells, two
two-core cells), its spilled cells holding the bug as their expectation
(`kAnsweredAfterASpill = true`, S1 flips it). Readings in §8a: on the race,
spilled rows met 25 refusals in 10 runs, re-ran none and answered all 25.
Inline rows met 29 and re-ran all 29.

- **Review** (`critics-developer`): correct and lean. Applied: (1) the
  seam disarmed by a guard on every exit, which the reviewer edited into
  the rig; (2) §4a's `ROLLBACK` citation corrected (it walks the trail,
  not the chain); (3) §8a item 4 gains a fourth place, the
  undecided-holder and lock waits dropped after a spill; (4) §8a item 5
  moves the cure to the top of `EndWrite`, with two requirements: a
  failed release keeps the answer, and `last_undo_ptr_` is kept.
  Rejected for now: folding the rig helpers into `two_core_rig.hpp`,
  because it touches ten other suites and needs its own change; and a
  `FirstAnswered` helper, a two-line saving.
- **Suite** (Debug, `ctest -LE bs-nightly -j4`, on the tree committed
  here): 6,106 of 6,107 passed. **Not green**: one cell failed,
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
  (68 vs 40). That is pre-existing and recorded:
  `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`,
  same figures at `f1ccec2d3`. It fails 10 of 10 runs alone, and S0
  touches nothing in drop or reclaim. It is named here and narrows the
  close; it is not read as a pass.
- **Not offered to `dev`** (`rule-dev-branch.md` 2b: the suite is not
  green); the close's merge carries it.
- Overhead not measured; measured at the milestone's close (Q3 (a): the
  suite and the rig).

### S1 - 2026-12-07, landed

[implemented] The cure (§4a Q2 as narrowed): `TransactionManager::
ReleaseSpillsAbove` compensates and pops a trail tail above a mark when it is
all `kVarHeapAppend`, keeping `last_undo_ptr_`, holding no pin, draining on
a full pool, and stopping with the rest kept on a failed release. `EndWrite`
calls it on a refused statement before its four trail tests, where a wait
or a re-run could follow, and not in an explicit transaction holding an
assertion reservation. The rig's spilled cells now hold the contract: the
two forced spilled cells re-run their refusal and read every row's value
back, and the two-core spilled cell answers no writer. A new R2 cell: one
400-row `INSERT` refused after placing rows is answered, re-run 0 times, and
leaves 0 rows. With the cure disabled (a mutation run), the three spilled
cells fail. `heap-and-tuple.md` §5 and KG-057 are restated. The bug file is
deleted.

- **Review** (`critics-developer`): no correctness bug found; it made no
  edits. Applied:
  - (R-1) The two cells for §8a item 4's "fourth place" passed with the
    cure disabled. A named key's borrow precedes the encode, so they were
    dropped and item 4 corrected (`[refuted]`).
  - (R-2) A spilled `UPDATE` re-run inside `BEGIN` could reserve an
    assertion delta twice. Index trees note no structural refusal (premise
    (a) false), but a clustered key move could. The release is barred under
    a pending reservation, the pool re-run's guard (§4a Q2, narrowed).
  - (S-1) The structural and pool predicates are computed once.
  - (S-2) The empty-tail test comes first.
  - (S-3) The value read-back is added.
  Not done: a crash cell for a loser whose chain names released slots.
  Recovery's re-release is the no-op S0 read from the code; the cell is
  rig time beyond this stage.
- **Suite** (Debug, `ctest -LE bs-nightly -j4`, on the tree committed
  here): 6,107 of 6,108 passed. **Not green**: the one failure is the same
  pre-existing `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
  (68 vs 40), filed in
  `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`.
  It is named here, narrows the close, and is not read as a pass.
- **Not offered to `dev`** (`rule-dev-branch.md` 2b: the suite is not
  green).
- Q3 re-read: the diff adds nothing a statement that is not refused
  executes (the new block is under `!result.ok()`), so Q3 (a) stands.
  Overhead not measured; measured at the milestone's close as Q3 (a).

### S2 - 2026-12-07, landed (the close, narrow)

[verified] H4 holds (§8b): over 20 runs, each tree's spilled two-core cell
re-ran every refusal it met (50 of 50, then 52 of 52) and answered none. Q3 (a): the
suite and the rig, no overhead A/B (the diff executes only on a refused
statement).

- **Review** (`critics-developer`, the milestone's whole diff
  `91d6d77b4..4209c9dbe`): no correctness bug; R2 holds (the release
  admits only what an inline row's statement was already re-run with); the
  compensation is exact (logged, idempotent at a loser's undo, a failed
  release keeps the rest and the answer). Applied:
  - (1) `heap-and-tuple.md` §5's spill sentence names the
    assertion-reservation bar and any write's encode, not only an `INSERT`'s;
  - (2) two cells: the R2 cell inside `BEGIN`
    (`AStatementThatPlacedRowsInsideBeginIsAnsweredNotReRun`), and the bar
    cell (`ASpilledRefusalUnderAPendingReservationIsAnswered`), red under
    the mutation named in §8b;
  - (3) `EndWrite`'s trail test computed once after the release
    (`trail_moved`), used by its four tests;
  - (4) the reservation guard computed once (`reservation_free`), read
    only for a refused statement, so an answered one asks no lookup;
  - the rig's forced run folded into one helper (`RunOnceForced`), used
    by the forced, R2 and bar cells.
  Rejected: (5) the seam's count as a `bool` - it saves four lines of a test
  seam and drops nothing that is wrong; (6) `std::all_of` in
  `ReleaseSpillsAbove`, cosmetic; (7) a `FirstAnswered` helper, declined
  at S0 and not reopened.
- **Suite** (Debug, `ctest -LE bs-nightly -j4` under `mlock build`, on the
  tree committed here, `origin/dev` at `e6a5c5903` merged in, docs only):
  6,109 of 6,110 passed. **Not green**: the one failure is the pre-existing
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
  (68 vs 40), filed in
  `docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`;
  named, the close narrow (§4a), not read as a pass. The same suite before
  the review's changes, at `ddb5f0a0a`: 6,107 of 6,108, the same one cell.
- **Overhead**: not measured by an A/B, by Q3 (a); the close's measurement
  is the suite and the rig (§8b). Time: about 16 minutes of the
  80-minute milestone budget at this stage, no lock wait read.
- **Version**: `kSuperBlockVersion` unmoved (`superblock.hpp` unchanged
  since `91d6d77b4`), so `z` is due: `v3.6.23` on the landing commit.
  **Not created**: the session's `git tag -a` was refused by the runner's
  auto-gate guard as a history-changing command, recorded with msync; the
  close is untagged until a session or the operator annotates it on the
  dev merge that lands this close.
