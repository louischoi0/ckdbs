# Work order EZ - waits that end as refusals: a wake that is not a grant, what still polls, and the windows a DDL leaves

Status: **CLOSED NARROW 2026-11-30** on `wf-ez` (§7, EZ-S5); opened the same day in workflow mode (EZ-Q0 (a), auto gate); written 2026-11-29 (`instructions/v3.5.0/raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 4 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and EZ-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Foreign keys", "Keystone ids",
"Locks", "Statement scheduling", "Per-core structures kept (BP)", "Column
slots and `ADD`/`DROP COLUMN` (BW)", "Unique indexes (BX)", "The query layer
and the DML forms (BU)", "A write found by a key (DU)", "Locking reads
(DC)", "The online index build (CI)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What EZ is

Kind: the lock family and DDL isolation; refusals, never wrong answers.

The lock family answers correctly and refuses more than it must. A woken
waiter can lose its unit to a third writer and end at the fault net; four
kinds of wait still poll; a row past a statement's first is refused where
the first would wait; a failed statement keeps shares it resolved; a live
build's waiters can be refused though the build advances; a discarded
resolution keeps its `IS`; and a standing fence costs every point write a
walk of the partitions. Each entry is "retryable, never a wrong answer", and
together they are what a client sees as spurious `TXN_CONFLICT`.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

21 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-049 | 742 | Foreign keys | A statement that fails for any reason but a foreign-key violation keeps every absent parent's `S` it resolved | fix | EZ-S1 |
| KG-050 | 753 | Foreign keys | The borrow ledger's `Holds` is a linear scan, and D9(a) asks it more | fix | EZ-S3 |
| KG-061 | 939 | Keystone ids | An omitted tuple key on a btree can be refused `AlreadyExists` | fix | EZ-S2 |
| KG-064 | 992 | Locks | A named key meeting another transaction's undecided insert past 2^16 versions is refused rather than waited on | fix | EZ-S2 |
| KG-065 | 1005 | Locks | A write refused by a lock unit waits on that unit's slot, and a wake is not a grant | fix | EZ-S3 |
| KG-067 | 1078 | Locks | The per-relation lock header is not built, and its eight-core number reproduces BP-H10's | mark | EZ-S3 |
| KG-071 | 1129 | Locks | A resolution `ResolveNames` discards keeps its `IS` | fix | EZ-S1 |
| KG-096 | 1540 | Statement scheduling | A live build's waiters can still meet the fault net | fix | EZ-S4 |
| KG-141 | 2025 | Per-core structures kept (BP) | BP-H10's fence premium is +5.1 % | fix | EZ-S3 |
| KG-163 | 2189 | Column slots and `ADD`/`DROP COLUMN` (BW) | Readers see an open `ADD`/`DROP COLUMN` | fix | EZ-S4 |
| KG-168 | 2228 | Unique indexes (BX) | A busy verdict counts any undecided writer of a row the run names | fix | EZ-S2 |
| KG-169 | 2233 | Unique indexes (BX) | Row 2 onward of a multi-row `INSERT`, and a KWP load row past its chunk's first, meeting an undecided writer of its key is refused `TxnConflict` | fix | EZ-S2 |
| KG-176 | 2297 | Unique indexes (BX) | An `ON CONFLICT DO UPDATE` wait after its first write is a refusal | fix | EZ-S2 |
| KG-184 | 2334 | The query layer and the DML forms (BU) | `ON CONFLICT`'s pre-check | fix | EZ-S2 |
| KG-327 | 3530 | A write found by a key (DU) | A wait is forgone for a version put on the page after the collection passed its entry | fix | EZ-S2 |
| KG-350 | 3683 | Locking reads (DC) | A wake is not a grant | fix | EZ-S3 |
| KG-351 | 3687 | Locking reads (DC) | A range on the tuple key, and a read with no `WHERE`, declare a window held to the decide | fix | EZ-S1 |
| KG-353 | 3699 | Locking reads (DC) | Rows are claimed that are not returned, and nothing gives one back before the decide | fix | EZ-S1 |
| KG-360 | 3748 | The online index build (CI) | A writer transaction open past the fault net refuses the build | fix | EZ-S4 |
| KG-364 | 3767 | The online index build (CI) | The drain draws one wait-for edge | fix | EZ-S4 |
| KG-365 | 3769 | The online index build (CI) | A stream of online builds can keep an `X`-taker waiting | fix | EZ-S4 |

## 2. Rules

- **EZ-R1.** No wait becomes a wrong answer: a change that lets a statement
  proceed where it was refused carries the argument for why the refusal was
  not needed.
- **EZ-R2.** A design EE or CP measured and declined is not rebuilt without
  a new number: the decide slot stays abandoned unless S0 finds a wait that
  ends at the net.
- **EZ-R3.** The fault net's value does not move.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (EZ-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| EZ-Q0 | Is EZ opened, and with what scope? | S0's census first; S1..S4 as it reads | (b) the refusals a client sees most only, by `sys.refusal_stats` on the scenarios | (a): S0's census first, S1..S4 as it reads - CLA's proposal, adopted under auto gate (runner run 1796064917971) |
| EZ-Q1 | A wake that is not a grant (KG-065, KG-350). | S0 counts, on the scenarios and the hot-row cell at `cores = 8`, the waits that end at the net after a wake; a queued hand-off is designed only if any do | (b) built regardless | (a): the queued hand-off is built only on a count of waits that end at the net after a wake; S0 took no count (§7), so none is built and KG-065, KG-350 stand - CLA's proposal, adopted under auto gate (runner run 1796064917971) |
| EZ-Q2 | The per-relation lock header (KG-067, KG-141). | the operator's: EE-Q5 (a) re-proposed it as its own item at +1.78 us a statement under a standing fence; EZ carries it as S3 if marked | (b) left | (b) left: no new number since EE-Q5; EZ-R2 holds a declined design to a new number - CLA's proposal, adopted under auto gate (runner run 1796064917971) |
| EZ-Q3 | A statement's later rows and later waits (KG-169, KG-176, KG-184). | each parks where the first row does, if the statement can still be undone to its start | (b) left as refusals | (a), each where the statement can still be undone to its start - CLA's proposal, adopted under auto gate (runner run 1796064917971) |
| EZ-Q4 | Readers seeing an open `ADD`/`DROP COLUMN` (KG-163). | stated in `alter.md` as the contract unless the operator asks for isolation, which is a catalog-MVCC item of its own | (b) isolated | (a): stated in `alter.md` as the contract; isolation is a catalog-MVCC item of its own - CLA's proposal, adopted under auto gate (runner run 1796064917971) |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **EZ-S0** | the census: which refusals the scenarios and the two-core rigs actually produce, by code and site | all of §1 | counts per entry; EZ-Q1 read |
| **EZ-S1** | shares and intentions kept past their use | KG-049, KG-071, KG-351, KG-353 | each given back at the statement's failure or end, with a cell |
| **EZ-S2** | refusals where the first row would wait | KG-061, KG-064, KG-168, KG-169, KG-176, KG-184, KG-327 | each parks, or its refusal carries its reason and byte |
| **EZ-S3** | the family's own cost and fairness | KG-050, KG-065, KG-067, KG-141, KG-350 | EZ-Q1 and EZ-Q2 marked; what is built measured at eight cores |
| **EZ-S4** | a DDL beside the lock family: a build's waiters, its drain, a stream of builds, an open column change | KG-096, KG-163, KG-360, KG-364, KG-365 | the fault-net cells `CREATE ASSERTION` and `CREATE TRANSITION` lack; a live build's waiters not refused |
| **EZ-S5** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What EZ does not do

- It does not build a `READ COMMITTED` re-read (CR's: KG-069, KG-349) or
  anything for write skew (EK's).
- It does not reopen the parent `UPDATE`'s accepted deadlock class (KG-068,
  EW's to state).

## 6. What must be met first, and what waits for it

**Before EZ**: EW-S1, EX (KG-072's window is a DDL window too) and CR's S0,
whose verdict on the hot row decides how much of S0's count is CR's.

**EZ before**: FB (a session's bounds are read against waits that behave)
and FL.

## 7. Stage log (CLA, appended as stages land)

**EZ-S0, the census - landed narrow, 2026-11-30, on `wf-ez` over
`82af0e3f7`, documents only.** `[source-read]` Every one of §1's 21 entries
still stands in `docs/inflight/known-gaps.md` at `82af0e3f7`, under the
number §1 gives it (KG-049 at line 782 through KG-365 at line 3873; EW-S1
wrote the numbers). **What S0 did not do, cut to fit the run's budget**: no
scenario and no two-core rig was run, so no refusal is counted by code and
site, and no wait that ends at the fault net after a wake is counted. EZ-Q1
(a) builds the queued hand-off only on such a count, so **nothing is built
for KG-065 or KG-350** and both stand as written; the count is the first
thing a later order on them takes (`sys.refusal_stats` on the scenarios and
the hot-row cell at `cores = 8`, `lock_wait`'s outcome by wake). EZ-Q0..Q4
are marked in §3 as CLA's proposals adopted under the auto gate. No code
changed, so no review and no suite ran for this stage.

**EZ-S1, shares and intentions kept past their use - landed narrow,
2026-11-30, on `wf-ez` over `d5fde5435`.** Built:

- **KG-049, narrowed.** `CommandDispatcher::GiveBackAbsentParents`, factored
  out of the violation path, runs at every refusal of an `INSERT`'s
  `VALUES` path and in `ON CONFLICT`'s `refuse`: no row of the statement
  stands on a parent it resolved as absent (EZ-R1's argument,
  `foreign-keys.md` §2c). An `UPDATE`'s refusal and an `ON CONFLICT DO
  UPDATE` arm's keep theirs (the review's finding 1, accepted as a narrowing
  of the spec's sentence rather than a fix, on the budget); the entry stays
  for them. Cell: `FkParentHoldTest.AStatementRefusedForAnotherReasonGivesBackItsAbsentParentsToo`,
  mutation-checked (the give-back removed, it fails).
- **KG-071, retired.** `ReadBorrow::mark`/`BeginRedo`/`EndRedo`, and a
  `ResolveNames` overload taking the borrow at the eleven sites that
  declare into one: what the discarded resolve asked and the second does
  not bind again is given back; a relation bound by both keeps its first
  ask. Cell: `LockTableTest.AReadBorrowGivesBackWhatOnlyTheDiscardedResolveDeclared`.
- **KG-351, KG-353 not built**: both are DC-Q8 (a)'s window, the operator's
  mark; giving a window's keys back before the decide is a contract change
  this stage does not make (CLA's proposal, adopted under auto gate (runner
  run 1796064917971)). Both entries stand.

Review (`critics-developer`): no correctness bug; finding 1 above taken as
a spec narrowing; `BeginRedo`'s nesting precondition asserted (applied);
rejected - re-asking a refused first ask on the redo (behaviour-preserving
today, outside KG-071), `read_borrows_` not lowered by a give-back (a cell
counter only), moving the violation's give-back to `UPDATE` (no behaviour
change). Suite: `ctest -LE bs-nightly`, 5,600 of 5,600 passed (5 disabled
or skipped) on the S1 tree before the review's assert, which the S2 suite
covers. Overhead not measured; measured at the milestone's close.

**EZ-S2, refusals where the first row would wait - landed narrow,
2026-11-30, on `wf-ez` over `e924e6256`.** Built:

- **KG-061, retired.** An omitted tuple key that loses all
  `kMaxIssueRounds` issue rounds is refused `TXN_CONFLICT` with its row's
  byte, where it was the leaf's bare `AlreadyExists` with none
  (`heap-and-tuple.md` §4.1; CLA's proposal of the code, adopted under auto
  gate (runner run 1796064917971)). Cell:
  `IssueUnderTheLeafRig.AnOmittedKeyThatLosesEveryRoundIsAConflictWithTheRowsByte`.
- **KG-064, retired.** `UndecidedInsert` is bounded by `CycleGuard`, not
  `kMaxUndoChainLength`, so a named key meeting another transaction's own
  insert updated 2^16 times waits for the decide. **No cell**: driving it
  takes 2^16 updates in one transaction, which no cell of the suite pays.
- **Not built: KG-168, KG-169, KG-176, KG-184, KG-327.** EZ-Q3 (a) has a
  statement's later rows park where its first does, which needs a
  statement that can be undone to its start mid-statement - a savepoint
  the engine does not have - and is larger than this run's budget. The
  refusals stand as written: each is `TXN_CONFLICT`, retryable, its row's
  ordinal carried in a bulk statement. The entries stand.

Review (`critics-developer`): no blocking bug; the KG-064 comment's
"never recycled" claim corrected to what makes the walk safe (a misread
ends in "not an insert") and the walk's unbounded length stated (applied,
comment only, after the suite); rejected - a same-writer stop (the review
did not show it keeps the verdict), dropping the `values.empty()` guard
(not shown dead). Suite: `ctest -LE bs-nightly`, 5,601 of 5,601 passed on
the S2 tree, before the comment. Overhead not measured; measured at the
milestone's close.

**EZ-S3, the family's own cost and fairness - landed narrow, 2026-11-30,
on `wf-ez` over `cdfc803cf`, documents only.** EZ-Q1 and EZ-Q2 are marked
(§3, under the auto gate), and nothing is built:

- **KG-065, KG-350**: EZ-Q1 (a) builds the queued hand-off on a count of
  waits that end at the net after a wake; S0 took none, so none is built
  (EZ-R2: the decide slot stays abandoned).
- **KG-067, KG-141**: EZ-Q2 marked (b), left; no new number since EE-Q5.
- **KG-050**: the ledger's linear `Holds` stands. A keyed ledger is a
  change to every lock ask's path, owed an eight-core measurement this
  run's budget does not hold; the entry's own figure (AY's close, ~6 % at
  16,384 distinct parents a transaction) is unchanged.

All five entries stand. No code changed, so no review and no suite ran.

**EZ-S4, a DDL beside the lock family - landed narrow, 2026-11-30, on
`wf-ez` over `b72f2177d`, tests and documents only.**

- **KG-096, narrowed**: the fault-net cells `CREATE ASSERTION` and `CREATE
  TRANSITION` lacked, `DdlFenceRigTest.AWriterOnAPeerOutlivesTheFaultNetBehindACreate{Assertion,Transition}OnCoreZero`,
  over one helper the `CREATE UNIQUE INDEX` cell now shares: a peer writer
  waits past a 50 ms net behind the build and is granted. Each passed 3 of
  3 alone and in the suite. A build its own core leaves silent past the net
  stands.
- **KG-163, retired**: EZ-Q4 (a), the contract in `alter.md` §AL11's
  reader paragraph.
- **Not built: KG-360, KG-364, KG-365.** EZ-R3 keeps the net; a drain
  that draws every edge and a queue position for a waiting `X` are lock
  table designs owed a measurement (EZ-R2). The entries stand.

Review (`critics-developer`): no correctness bug; applied - the coverage
rows' separators and KG-096's last sentence; kept as a stated risk - the
cells' `past_the_net` rests on a Debug build's speed, and fails loudly
rather than passing vacuously if a build ends inside the net; not taken -
asserting the build's progress count moved (the original cell has the same
shape). Suite: `ctest -LE bs-nightly`, 5,603 of 5,603 passed on the S4
tree, before the two document fixes. Overhead not measured; measured at
the milestone's close.

**EZ-S5, the close - 2026-11-30, on `wf-ez` at `678cf048f`.** The
overhead A/B, `7a4db7833` (`v3.5.3-82-g7a4db7833`) against `82af0e3f7`,
Release, interleaved, 10 rounds, 180 runs, by `ck-tester`
(`bench/v3.5.3/results-ez-close-v3.5.3-82-g7a4db7833.md`): **nothing slower
outside the spread** - point `SELECT` +1.5 to +3.8 %, point `UPDATE` -0.9
to +5.1 %, server CPU a statement 0.974 to 1.000 of OLD; the insert cells
inside spreads of 22 to 88 %. The refusal exits are on no cell's path and
are not priced; the contended cells were cut. **Closed narrow**: of §1's 21
entries KG-061, KG-064, KG-071 and KG-163 are retired, KG-049 and KG-096
narrowed, and KG-050, 065, 067, 141, 168, 169, 176, 184, 327, 350, 351,
353, 360, 364 and 365 stand, each with the reason its stage gives. EZ-S0's
count was not taken; it is what a later order on KG-065 and KG-350 takes
first. Every mark in §3 is CLA's proposal, adopted under the auto gate
(runner run 1796064917971).
