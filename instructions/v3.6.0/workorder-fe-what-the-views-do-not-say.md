# Work order FE - what the views do not say: the statistics stores', the wait events' and `ANALYZE`'s residue

Status: **CLOSED NARROW 2026-12-01** (§7, FE-S6): 10 entries built, 46
stated as built in their owning specs, FE-S5 built nothing; the close's
A/B found no regression with `cores = 4` not run. **OPENED 2026-12-01** in
workflow mode under the auto gate (runner run 1796088024227), on worktree `wf-fe` cut from `dev` at `5549c2fd7`
(`v3.5.3-142-g5549c2fd7`); every FE-Q item is marked with CLA's proposal,
adopted under auto gate (§3). Written 2026-11-29 (`instructions/v3.5.0/raft-marks-2026-11-29.md`
§10), on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 9 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only. §1 is the entries as they stood at
`41da315bf`; FE-S0 re-read each in `known-gaps.md` on `wf-fe` at
`5549c2fd7` (§4a).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "WAL", "Page reclamation",
"Placement per transaction (BL)", "Unique indexes (BX)", "The join planner
(CB)", "The `sys` views and the statistics stores (BO)", "What a statement
shape costs (DF-S1)", "Transactions and the read horizon (DF-S2)", "Index
and relation usage (DF-S3)", "Space (DF-S4)", "A row is one binding's
(DI-S1)", "Wait events and ASH (CJ)", "Captured plans (CX)", "Key sets
(CU)", "A write found by a key (DU)", "Locking reads (DC)", "Access
statistics in memory (DA)", "The unasked index purge (DW)", "Views (DP)", "A
primary key over the Keystone (DR)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FE is

Kind: observability; memory-resident state only.

BO, DF, DI, DA and CJ built the `sys` views and each closed with a list of
what a view cannot tell: a write's read cost is in no column; a shape past a
part's 4,096 loses its record every time; a dropped relation's rows stay
until a restart; `sys.ash` never shows ON_CPU and leaves four record fields
at zero; two inline syncs are booked to no wait event; a session's level, a
hashed relation's budget and a reused page's owner read wrong or not at all;
`ANALYZE` of a write names the arm and none of its cost. FE is one order
because one rule governs all of it - no statistic queues a statement
(`rules.md` §3a) - and because FM's attribution and FF's arm-by-count both
read these columns.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

56 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-038 | 502 | WAL | Two inline syncs are still booked to no wait event | measure | FE-S2 |
| KG-080 | 1270 | Page reclamation | `SHOW PAGE` of a reused id shows its new owner's bytes | fix | FE-S4 |
| KG-105 | 1663 | Placement per transaction (BL) | A session's level is not observable per session | fix | FE-S5 |
| KG-173 | 2257 | Unique indexes (BX) | `sys.relation_stats` counts `ON CONFLICT DO UPDATE`'s updated rows as inserts | fix | FE-S4 |
| KG-203 | 2559 | The join planner (CB) | A reordered plan's `ANALYZE` numbers steps one way and columns another | fix | FE-S1 |
| KG-211 | 2623 | The `sys` views and the statistics stores (BO) | `SHOW PAGE` names every page that is not a btree page `HEAP` | fix | FE-S4 |
| KG-212 | 2628 | The `sys` views and the statistics stores (BO) | A view's read costs the writer of a latched part the records that meet its copy | fix | FE-S5 |
| KG-213 | 2640 | The `sys` views and the statistics stores (BO) | DL-Q4's two words are unpriced | fix | FE-S5 |
| KG-214 | 2647 | The `sys` views and the statistics stores (BO) | A shape past a part's 4,096 statement shapes loses its record, every time | fix | FE-S3 |
| KG-215 | 2653 | The `sys` views and the statistics stores (BO) | An in-process restart keeps the statistics stores | fix | FE-S5 |
| KG-217 | 2672 | What a statement shape costs (DF-S1) | A write's read cost is in no column | fix | FE-S1 |
| KG-219 | 2685 | What a statement shape costs (DF-S1) | `sys.statement_stats` and `sys.statement_histogram` copy every shape under each part's latch | measure | FE-S3 |
| KG-220 | 2688 | What a statement shape costs (DF-S1) | `sys.refusal_stats` assumes one writer a core | fix | FE-S5 |
| KG-222 | 2703 | Transactions and the read horizon (DF-S2) | A view's age is its minter's statement head, not a clock read at the mint | fix | FE-S4 |
| KG-223 | 2712 | Transactions and the read horizon (DF-S2) | The horizon's three fields are not one snapshot | fix | FE-S4 |
| KG-224 | 2716 | Transactions and the read horizon (DF-S2) | A reader of the fields reads its own view | fix | FE-S4 |
| KG-225 | 2719 | Transactions and the read horizon (DF-S2) | A view the engine holds outside a session has no row in `sys.session_state` | fix | FE-S4 |
| KG-226 | 2723 | Transactions and the read horizon (DF-S2) | The counts assume one writer a core | fix | FE-S5 |
| KG-228 | 2732 | Transactions and the read horizon (DF-S2) | `wait_aborts` takes a statement whose descent noted a stale path | fix | FE-S4 |
| KG-230 | 2749 | Index and relation usage (DF-S3) | `sys.access_stats` has no `rows_examined` and `rows_matched` | fix | FE-S1 |
| KG-231 | 2754 | Index and relation usage (DF-S3) | An index a write's `WHERE` subquery reads through is counted nowhere | fix | FE-S1 |
| KG-232 | 2758 | Index and relation usage (DF-S3) | `lock_deadlocks` is not every deadlock | fix | FE-S4 |
| KG-233 | 2761 | Index and relation usage (DF-S3) | `last_used` is a statement's head, not the run's own instant | fix | FE-S4 |
| KG-236 | 2782 | Space (DF-S4) | `est_delete_marked` exists only for a relation the steward seeds | fix | FE-S4 |
| KG-237 | 2787 | Space (DF-S4) | It is a sample of at most four leaves | fix | FE-S4 |
| KG-238 | 2790 | Space (DF-S4) | An append is counted nowhere | fix | FE-S4 |
| KG-239 | 2792 | Space (DF-S4) | The count is taken under the divided leaf's exclusive hold | fix | FE-S4 |
| KG-240 | 2795 | Space (DF-S4) | `est_delete_marked` can be older than the relation's last seed | fix | FE-S4 |
| KG-241 | 2797 | Space (DF-S4) | `leaf_divisions` and `leaf_compactions` are the process's | fix | FE-S5 |
| KG-243 | 2809 | A row is one binding's (DI-S1) | A `SELECT` the native grammar does not parse has no fetch id | fix | FE-S5 |
| KG-244 | 2816 | A row is one binding's (DI-S1) | A statement refused part way through its bind is the row of what it had declared by then | fix | FE-S5 |
| KG-245 | 2819 | A row is one binding's (DI-S1) | More than 16 distinct relations are not told apart | fix | FE-S3 |
| KG-246 | 2821 | A row is one binding's (DI-S1) | A dropped relation's rows stay until a restart | fix | FE-S3 |
| KG-248 | 2834 | A row is one binding's (DI-S1) | A shape's slot grew to 768 bytes from 624 and its key to 168 from 24 | measure | FE-S3 |
| KG-249 | 2837 | A row is one binding's (DI-S1) | `sys.ash`'s `fingerprint` is the text's | fix | FE-S5 |
| KG-255 | 2874 | Wait events and ASH (CJ) | `sys.ash` never shows ON_CPU | fix | FE-S5 |
| KG-256 | 2877 | Wait events and ASH (CJ) | `ash_capture_arg_hash` does nothing outside its unit test | mark | FE-S5 |
| KG-257 | 2882 | Wait events and ASH (CJ) | Records not filled | fix | FE-S2 |
| KG-258 | 2886 | Wait events and ASH (CJ) | An unscoped park | fix | FE-S2 |
| KG-259 | 2889 | Wait events and ASH (CJ) | A reactor's idle block is not capped at the next sample time | fix | FE-S2 |
| KG-260 | 2892 | Wait events and ASH (CJ) | `session_id` | fix | FE-S5 |
| KG-261 | 2894 | Wait events and ASH (CJ) | The settings are process-wide | fix | FE-S5 |
| KG-262 | 2896 | Wait events and ASH (CJ) | A `sys` view answers no aggregate | fix | FE-S5 |
| KG-264 | 2900 | Wait events and ASH (CJ) | S4 | fix | FE-S2 |
| KG-303 | 3345 | Captured plans (CX) | A shape running uncaptured is visible only in aggregate | fix | FE-S5 |
| KG-322 | 3477 | Key sets (CU) | Each list length is its own statement shape | fix | FE-S3 |
| KG-336 | 3587 | A write found by a key (DU) | `ANALYZE` of a write names the arm that answered and nothing of its cost | fix | FE-S1 |
| KG-337 | 3591 | A write found by a key (DU) | Bytes a refusal names under `ANALYZE` are counted from the statement's first word | fix | FE-S1 |
| KG-355 | 3708 | Locking reads (DC) | `sys.statement_stats` counts a locking read's calls, time and rows and not what it examined | fix | FE-S1 |
| KG-367 | 3783 | Access statistics in memory (DA) | A forget orders the writes, not the statements | fix | FE-S3 |
| KG-368 | 3786 | Access statistics in memory (DA) | A part's bound is per core | fix | FE-S3 |
| KG-369 | 3790 | Access statistics in memory (DA) | A dropped relation's shapes stay until a restart | fix | FE-S3 |
| KG-424 | 4162 | The unasked index purge (DW) | `sys.meta`'s `index_purge` section is core 0's | fix | FE-S5 |
| KG-428 | 4192 | Views (DP) | `ANALYZE` does not mark which conjuncts came from a view | fix | FE-S1 |
| KG-446 | 4314 | A primary key over the Keystone (DR) | A hashed relation's `SHOW BUDGET` reads half its ids as issued | fix | FE-S4 |
| KG-453 | 4353 | A primary key over the Keystone (DR) | An embedded relation's `next_id` is its highest key's id plus one | fix | FE-S4 |

## 2. Rules

- **FE-R1.** `rules.md` §3a holds for every column added: a record writes
  its own core's words or tries and drops; a switched-off consumer collects
  nothing.
- **FE-R2.** A column's cost on a point read is measured against a
  same-binary control, and a column that costs above the floor is behind a
  setting.
- **FE-R3.** A view never fails the statement it describes.
- **FE-R4.** Nothing here is logged or persisted.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FE-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FE-Q0 | Is FE opened, and with what scope? | S1 and S2 first - the columns FM and FF need; the rest in §4's order | (b) whole | (a), CLA's proposal, adopted under auto gate (runner run 1796088024227) |
| FE-Q1 | A write's read cost and `sys.access_stats`' `rows_examined` / `rows_matched` (KG-217, KG-230, KG-355, KG-336). | counted in the dispatcher's write walk and the locking read, into the existing per-core part | (b) `ANALYZE` only | (a), CLA's proposal, adopted under auto gate (runner run 1796088024227) |
| FE-Q2 | A part's bound and a dropped relation's rows (KG-214, KG-246, KG-369). | a reclaim on core 0's tick, never on a statement's record - the form DI-S1 took out was on the statement's path | (b) a larger part; (c) left | (a), CLA's proposal, adopted under auto gate (runner run 1796088024227) |
| FE-Q3 | `ash_capture_arg_hash` (KG-256). | the operator's ruling, as the entry says; CLA's proposal at FE-S0: (a) nothing hashed from a bind value is published (WD11) - the key stays inert outside its unit test and `wait-events.md` says so | (b) publish the hash | (a), CLA's proposal, adopted under auto gate (runner run 1796088024227) |
| FE-Q4 | ON_CPU in `sys.ash` (KG-255). | stated as the sampler's limit; `sys.wait_stats`' `cpu.on_cpu` is the figure | (b) a sampler on its own thread | (a), CLA's proposal, adopted under auto gate (runner run 1796088024227) |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FE-S0** | the entries re-read; each sorted into a missing column, a wrong reading, a bound, or a statement of what a view is | all of §1 | the sorted table |
| **FE-S1** | what a statement cost: writes, locking reads, the query layer, `ANALYZE` of a write | KG-203, KG-217, KG-230, KG-231, KG-336, KG-337, KG-355, KG-428 | FE-Q1 marked; the columns' cost measured |
| **FE-S2** | waits with no event and records not filled | KG-038, KG-257, KG-258, KG-259, KG-264 | every inline sync booked; `wal.md` §2, §6, §16 corrected as KG-038 lists |
| **FE-S3** | bounds and forgetting | KG-214, KG-219, KG-245, KG-246, KG-248, KG-322, KG-367, KG-368, KG-369 | FE-Q2 marked |
| **FE-S4** | readings that are wrong or loose | KG-080, KG-173, KG-211, KG-222, KG-223, KG-224, KG-225, KG-228, KG-232, KG-233, KG-236, KG-237, KG-238, KG-239, KG-240, KG-446, KG-453 | each corrected or its view's text says what it reads |
| **FE-S5** | identity and scope: a session, a process, an instance, a core | KG-105, KG-212, KG-213, KG-215, KG-220, KG-226, KG-241, KG-243, KG-244, KG-249, KG-255, KG-256, KG-260, KG-261, KG-262, KG-303, KG-424 | FE-Q3, FE-Q4 marked |
| **FE-S6** | the close: the overhead measurement on a point read and a point write | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 4a. The entries sorted (FE-S0)

Re-read in `known-gaps.md` on `wf-fe` at `5549c2fd7`: every entry stands
as §1 gives it, at a new line (the file moved, the `KG-<n>` did not). Class:
**col** - a column or a count missing; **wrong** - a view reads something
other than what its name says; **bound** - a bound of a store, reached or
not; **is** - a statement of what a view is, true as built, which belongs in
the owning spec. Disposition is CLA's plan at S0 `[design]`, re-planned at a
stage where the tree says otherwise (the Stage log records it).

| KG | class | disposition at S0 |
|---|---|---|
| 217 | col | build: a walked or keyed `UPDATE`/`DELETE` counts the rows it judged and the pages they sat on (FE-Q1 (a)); the query layer's and a subquery's chain stated |
| 355 | col | build: the locking read by the same count |
| 230 | col | build: `rows_examined`, `rows_matched` a shape in `sys.access_stats` |
| 336 | col | build: `ANALYZE` of a write prints the count |
| 337 | wrong | check the offset; fix or state |
| 231 | col | state, or count if the chain's counters reach the record |
| 203 | is | state in `parser-v2.md` I12 |
| 428 | is | state in `view.md` |
| 038 | col | build: the two inline syncs booked; `wal.md` §2, §6, §16 corrected |
| 257 | col | state the unfilled fields in `wait-events.md` |
| 258 | col | state |
| 259 | wrong | build where the cap is local, else state |
| 264 | is | state |
| 214, 368 | bound | state the bound; the key raises it |
| 246, 369 | bound | build: a reclaim of a dropped relation's rows on core 0's tick (FE-Q2 (a)) |
| 219, 248 | bound | state (FM prices copies) |
| 245, 322, 367 | is | state |
| 211 | wrong | build: `SHOW PAGE` spells the page type |
| 173 | wrong | build or state, as the count's path allows |
| 446, 453 | wrong | build or state, as `SHOW BUDGET`'s reading allows |
| 080, 222, 223, 224, 225, 228, 232, 233, 236-240 | wrong / is | state each in the view's text |
| 105, 212, 213, 215, 220, 226, 241, 243, 244, 249, 260, 261, 262, 303, 424 | is | state, building where a column is one word |
| 255 | is | FE-Q4 (a): stated as the sampler's limit |
| 256 | is | FE-Q3 (a): stated, nothing published |

## 5. What FE does not do

- It adds no persisted statistics and no column statistics (FF's question).
- It does not price the columns DF already added (KG-218, KG-227, KG-234,
  KG-247 are FM's).

## 6. What must be met first, and what waits for it

**Before FE**: EW-S1. It waits for no engine order and may run beside
EX..FD.

**FE before**: FF (an arm chosen by a count needs the count) and FM (an
unlocated cost is located with these columns).

## 7. Stage log (CLA, appended as stages land)

- **FE-S0 landed** 2026-12-01 on `wf-fe` from `5549c2fd7`, documents only:
  §4a, the order's status and §3's marks (auto gate). Review
  (`critics-developer`): every §1 id once in §4a, no disposition against its
  entry; its question on the open date rejected, the clock read 2026-12-01
  UTC. Suite: the full suite at `5549c2fd7`, whose build inputs this stage
  does not change (recorded at FE-S1). Overhead not measured; measured at
  the milestone's close.
- **FE-S1 landed** 2026-12-01 on `wf-fe` (commit below `9a708b3cc`).
  Built: a write's and a locking read's row walk counts the rows it judged
  and their pages (`CommandDispatcher::write_examined_`, counted in
  `WriteWalk::Qualify` and the leaf's look), carried across a park, handed
  to `sys.statement_stats`' `rows_examined`/`pages` (KG-217's write half,
  KG-355) and printed by `ANALYZE` of a write as `examined rows= pages=`
  (KG-336, a declined arm's rows and the walk's together); `sys.access_stats`
  `rows_examined`/`rows_matched` a shape (KG-230; 56-byte slots, the key's
  range `[112, 256 MiB]` and default 458,752 - a contract change adopted
  under auto gate, runner run 1796088024227). Stated: KG-203 (`parser-v2.md`
  I12), KG-428 (`view.md`), KG-337 (already `parser-v2.md`'s contract: a
  byte is the analysed statement's), KG-217's query-layer and subquery
  remainder and KG-231 (`sys-views.md` §6.1). Hypothesis "every write row
  passes `Qualify`" held; refuted at the first cell: the leaf's look
  passes unwanted leaves under `Judge` alone, so the look counts and gives
  a wanted leaf's count back. Review (`critics-developer`): no correctness
  bug; applied - a subquery `WHERE` counted twice (collection and write
  pass), one saturation helper; stated as limits - a held row's resume
  counts it again, a page known by its frame; rejected - one `Examined`
  in `ParkedWrite` (`session.hpp` does not see `DispatchOutcome`). Suite:
  5644/5644 green on the stage's tree (4 cells pinning the old NULL
  contract updated first). Overhead not measured; measured at the
  milestone's close (FE-S6's point read and point write).
- **FE-S2 landed** 2026-12-01 on `wf-fe` (from `7ab964147`). Built: a DDL's
  sync on its statement's stack and a `group` commit's inline drain on a
  dispatcher that cannot park are booked to `commit.wal_flush` (KG-038;
  cell `StrictCommitWaitTest.AGroupCommitsInlineDrainAndADdlsSyncAreBookedToo`);
  a reactor's idle block ends at the ASH sampler's next due time (KG-259;
  no cell - `Scheduler::IdleTimeoutMs` is private, a gap left). Corrected:
  `wal.md` §2 and §16 name `LogDevice`, §6's heading loses `[PROPOSED]`.
  Stated: KG-257, KG-258, KG-264 (`wait-events.md`, "What the events do not
  cover"). Not done: the EG close's bench file's bare numbers (KG-038's last
  clause) - a results file is not rewritten after the fact; left in
  `known-gaps.md`. Review (`critics-developer`): one bug, fixed - a timer at
  deadline 0 read as "no cap" and fired up to `max_idle_block_ms` late; p1
  of a DDL's booking made the appended LSN on its recommendation; no nested
  scope found; a `strict` DDL with a commit record books two waits, both
  real syncs. Suite: 5645/5645 green on the stage's tree. Overhead not
  measured; measured at the milestone's close.
- **FE-S3 landed** 2026-12-01 on `wf-fe` (from `a39720a85`). Built (FE-Q2
  (a)): a relation's reclaim, when it finishes on core 0's tick, forgets
  its rows in `sys.statement_stats` and its shapes in `sys.access_stats`
  (`PageReclaimer::SetOnRelationReclaimed`, `StatementStats::ForgetRelation`,
  `AccessStats::ForgetRelation`; KG-246, KG-369), never on a statement's
  path. Stated in `sys-views.md` §6.1: KG-214, KG-368 (bounds), KG-322,
  KG-245, KG-367, KG-219 and KG-248 (the copy's growth, FM's to price).
  Review (`critics-developer`): no correctness bug; one `rules.md` §3a
  violation applied under auto gate (runner run 1796088024227) - the
  forget took each part's latch blocking on the tick; it now tries, and
  the reclaimer asks a busy forget again at its next step (cell
  `StatisticsNoWaitContract.ARelationsForgetLeavesAHeldPartForItsNextAsk`);
  its doc note applied - `sys.relation_stats` and `sys.indexes` keep a
  dropped relation's counts. Suite: 5648/5648 green on the stage's tree.
  Overhead not measured; measured at the milestone's close.
- **FE-S4 landed** 2026-12-01 on `wf-fe` (from `20332949f`). Built:
  `SHOW PAGE` names a page by its type byte and reads slots only of a
  slotted page (KG-211); `sys.relation_stats` counts an upsert's updated
  rows as updates, the reply's count unchanged (KG-173). Stated in
  `sys-views.md` §7a: KG-080, KG-222..KG-225, KG-228, KG-232, KG-233,
  KG-236..KG-240, KG-446, KG-453 - each read as built; none corrected in
  code, the order's "or its view's text says what it reads". Review
  (`critics-developer`): one bug, fixed - `kCatalog` is an unused type and
  not a slot directory, so it is no longer read as slots. Suite: 5650/5650
  green on the stage's tree. A shell edit was refused by the environment
  and made with the editor instead (msync note). Overhead not measured;
  measured at the milestone's close.
- **FE-S5 landed** 2026-12-01 on `wf-fe` (from `9a730202e`), documents
  only. **Re-planned at S5**: no entry built - the run's budget kept for
  the close measurement - so every entry is stated in `sys-views.md` §7a,
  "Identity and scope": KG-105, KG-212, KG-213, KG-215, KG-220, KG-226,
  KG-241, KG-243, KG-244, KG-249, KG-255 (FE-Q4 (a)), KG-256 (FE-Q3 (a)),
  KG-260, KG-261, KG-262, KG-303, KG-424. A per-session level column
  (KG-105) and a session id joined to the handshake (KG-260) were the
  candidates and are left to a later order. Review (`critics-developer`):
  every bullet matches its entry, the process-wide claims checked in code
  (`LeafStats`, `StatementStats`, `TxnStats` static; `AccessStats` the
  Expeditor's). Suite: no build input changed since FE-S4's 5650/5650 at
  `9a730202e`. Overhead not measured; measured at the milestone's close.
- **FE-S6, the close**, 2026-12-01 on `wf-fe`. Measurement
  (`ck-tester`, `bench/v3.5.3/results-fe-close-v3.5.3-147-g9a730202e.md`,
  commit `c71852491`): interleaved A/B, `build-release`, `5549c2fd7` (A)
  against `9a730202e` (B), `cores = 1`, server on CPUs 0-7, five rounds -
  point `SELECT` by key 6.36 / 6.35 us server CPU (-0.1 %), point `UPDATE`
  by key 7.82 / 7.67 us over the settled rounds (-2 %, inside A's spread;
  A's two first rounds ran on a loaded host), walked `UPDATE` over 200 rows
  17.50 / 17.56 us (+0.4 %): **no delta outside its spread**. Cut to the
  budget: `cores = 4`, the row-count sweep, an insert and a delete cell.
  Suite: 5650/5650 at `9a730202e`, the last build input; nothing since
  changes one. `known-gaps.md`: each of the 56 entries carries the stage
  that closed or stated it. **Closed narrow**: FE-S5 was re-planned to
  statements, KG-336 is closed in part (no DB-time line), KG-259 has no
  cell, and `cores` above 1 is unmeasured. Every push of the run was
  refused by the environment (msync notes); the work is merged into the
  local `dev`.
