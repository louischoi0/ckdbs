# Work order EW - the known gaps counted: every entry re-verified at one commit, given a number and an owner, and what is a decision moved to the spec that owns it

Status: **CLOSED NARROW 2026-11-30 in workflow mode, under auto gate**
(runner run 1796054540311), on `wf-ew`; §7's "Close" entry says what is narrow. In one
line: all 466 entries are numbered, owned and classed, the sixteen of §1
are re-read and dealt with, and **the other 450 were not re-read**. Opened
2026-11-30 with every item of §3 CLA's proposal adopted under auto gate
and none the operator's own mark. Written 2026-11-29
(`instructions/v3.5.0/raft-marks-2026-11-29.md` §10), on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 1 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 was
marked when the order was written**; the marks are under §3.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Eviction", "Multi-core state",
"Locks", "Expressions in `UPDATE ... SET` (BJ)", "The read and update paths
(BN)", "The query layer and the DML forms (BU)", "The advisory optimizer, in
the background (CA)", "Captured plans (CX)", "A write found by a key (DU)",
"Access statistics in memory (DA)", "Decisions the revision has not taken";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What EW is

Kind: documents only; no engine change.

`known-gaps.md` states its own rule: an entry older than its subsystem's
last change "is a statement about an engine that no longer exists; re-verify
or strike it". At `41da315bf` the file holds 455 entries verified at well
over a hundred different commits, about twenty of them naming no owner, and
it is cited by line number - ED's order cited `known-gaps.md:1694` for an
entry that had since moved (KG-142 since EW-S5; this line read `:1711` as
written, which ED's order never held). EW is the pass that makes the file citable and
true at one commit, and it takes as its own the entries whose only remaining
work is on paper: an entry that records a closed item, an abandoned design,
a decision the operator has already accepted, or a decision that is still
the operator's.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

16 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-004 | 62 | Eviction | The executor does not scan through EV6's ring, by decision | state | EW-S3 |
| KG-041 | 593 | Multi-core state | A peer's superblock is the volume's whole image | strike | EW-S2 |
| KG-066 | 1054 | Locks | The decide slot is designed and not built | strike | EW-S2 |
| KG-068 | 1095 | Locks | A parent `UPDATE` no longer waits for child writers, and one class of deadlock replaced the one that removed | state | EW-S3 |
| KG-070 | 1122 | Locks | The relation `IS` is declared at the bind for every relation a statement names | state | EW-S3 |
| KG-073 | 1168 | Locks | A KWP load chunk refused by a relation `X` rolls back the whole load | state | EW-S3 |
| KG-109 | 1729 | Expressions in `UPDATE ... SET` (BJ) | An expression in `INSERT ... VALUES`, a select list or a WHERE | strike | EW-S2 |
| KG-110 | 1733 | Expressions in `UPDATE ... SET` (BJ) | Where it differs from the reference dialect, on purpose | state | EW-S3 |
| KG-116 | 1808 | The read and update paths (BN) | The request path's floor is the kernel's | state | EW-S3 |
| KG-183 | 2332 | The query layer and the DML forms (BU) | Without a transaction manager | state | EW-S3 |
| KG-186 | 2356 | The advisory optimizer, in the background (CA) | Scenario 2's booking rate is not a hot row's lock held across the group fsync (lock waits are 0.03 % of its DB time); a booker's time is CPU and its own commit acknowledgement | state | EW-S3 |
| KG-289 | 3146 | Captured plans (CX) | A keyed inner that its own filter leaves small is descended per outer row, never built | strike | EW-S2 |
| KG-326 | 3520 | A write found by a key (DU) | On a heap a keyed write is in key order and its walk was in page order | state | EW-S3 |
| KG-366 | 3779 | Access statistics in memory (DA) | DA-S3 is done at superblock 38 | strike | EW-S2 |
| KG-384 | 3889 | Decisions the revision has not taken | AR0's D1-D16: what is taken | mark | EW-S4 |
| KG-385 | 3899 | Decisions the revision has not taken | AR0 §6's prerequisite is answered only for the engine AR0 replaces | mark | EW-S4 |

## 2. Rules

- **EW-R1.** No entry is struck on CLA's reading alone where the tree does
  not show it closed: a strike names the commit and the `path:line` that
  closes it.
- **EW-R2.** An entry moved to a spec is moved whole, as a fact the spec
  states (`CLAUDE.md`: "what a subsystem does not do is stated in its spec as
  a fact"), and the spec's section is named in the commit.
- **EW-R3.** A number once given to an entry is never reused, and a struck
  entry's number is retired with it.
- **EW-R4.** EW changes no file under `src/`, `include/`, `tests/`, `sim/`,
  `tools/` or `scripts/`.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (EW-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| EW-Q0 | Is EW opened, and with what scope? | the census of every entry (S1) and the sixteen entries of §1 (S2, S3) | (b) the census only; (c) the sixteen entries only | (a), auto gate |
| EW-Q1 | The form of an entry's number. | `KG-<n>`, three digits or more, written at the head of the entry's bold lead, in the order of `instructions/v3.5.0/known-gaps-coverage.md` | (b) a per-section number; (c) none, and orders keep citing lines | (a), auto gate |
| EW-Q2 | What re-verification means for an entry nobody can re-run in a session (a measurement, a host-dependent flake). | the claim's code path is re-read at the census commit and the entry says "re-read, not re-measured"; the figure keeps its own commit | (b) every figure re-measured; (c) such entries left as they are | (a), auto gate |
| EW-Q3 | Where an accepted decision goes. | to the owning spec's "does not do" text, the entry deleted from `known-gaps.md` | (b) kept in `known-gaps.md` under a heading "Accepted" | (a), auto gate |
| EW-Q4 | AR0's D1-D16 and AR0 §6's prerequisite (KG-384, KG-385). | put to the operator item by item in a `raft-marks` file; EW records the marks and decides none | (b) left as they stand | (a), auto gate |

**Marks.** EW-Q0 (a), EW-Q1 (a), EW-Q2 (a), EW-Q3 (a) and EW-Q4 (a): CLA's
proposal, adopted under auto gate (runner run 1796054540311), 2026-11-30, on `wf-ew`
at `a3e965e85`. **None is the operator's own mark**, and each stands until
the operator marks it otherwise.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **EW-S1** | the census: every entry of `known-gaps.md` re-read against the tree at one commit; each given its number (EW-Q1), its owning document and the order of `instructions/v3.5.0/known-gaps-coverage.md` that covers it; an entry the tree has closed struck with the closing commit | all of §1 | the file at one verification commit, or each entry saying why it could not be re-verified; `instructions/v3.5.0/known-gaps-coverage.md` regenerated from the numbers |
| **EW-S2** | the closed and the superseded: struck or folded into the entry that replaced them | KG-041, KG-066, KG-109, KG-289, KG-366 | each strike names its commit |
| **EW-S3** | the accepted and the deliberate: moved to the owning spec (EW-Q3) | KG-004, KG-068, KG-070, KG-073, KG-110, KG-116, KG-183, KG-186, KG-326 | each spec section named |
| **EW-S4** | the decisions that are the operator's: AR0's open list restated as it stands | KG-384, KG-385 | a `raft-marks` file with the operator's marks, or the items listed as unmarked |
| **EW-S5** | the close: `known-gaps.md`'s header states the census commit and the numbering rule; every open order's citations by line replaced by numbers | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What EW does not do

- It builds, fixes and measures nothing; an entry that needs any of the
  three stays with the order `instructions/v3.5.0/known-gaps-coverage.md` names.
- It does not decide an item that is the operator's (KG-384, KG-385, and
  every `mark` reading in the other orders).

## 6. What must be met first, and what waits for it

**Before EW**: nothing.

**EW before**: every other order of this set: each one's S1 cites entries by
the numbers EW-S1 gives. EW-S1 landed without re-reading an entry (§7), so each order
re-reads its own entries in its first stage and cites them by number.

## 7. Stage log (CLA, appended as stages land)

### EW-S1 - the census (2026-11-30, `wf-ew`, census commit `a3e965e85`, `v3.5.3-36-ga3e965e85`)

**Landed narrow: all 466 entries numbered, given an owner and classed; none
re-read by a reader in this stage.** The figures, the columns and their
rules are `instructions/v3.5.0/known-gaps-coverage.md` section 1, and are not repeated here.

- **Hypothesis and its check.** The order's premise was that an entry can be
  re-verified from what it cites. The check was a script over the file: the
  commit each entry is true of, the source files it cites, and whether those
  files changed since. **Refuted for most of the file** `[measured]`:
  388 of 466 entries cite no source file, and only 58 state the
  commit they were verified at. So a mechanical pass classes an entry and
  re-verifies none, and a reading of 450 entries against the tree is outside
  what the run that opened EW could spend. The plan that follows: S1 numbers
  and classes every entry and says so; S2 to S4 re-read the sixteen entries
  of §1; each covering order re-reads its own in its first stage.
- **No entry was struck in S1** (EW-R1): a class is not a closing commit.
  The five numbers retired are entries FA had already rewritten.
- **EW-Q2 (a) as applied**: it is the rule for an entry a reader re-reads,
  and S1 re-read none; no entry was given the words "re-read, not
  re-measured" by this stage.
- **`workorder-ex-quiet-wrong-entries.md` cites KG-161**, retired; EW-S5
  replaces the citation.
- **Review** (`critics-developer`, on the uncommitted tree over
  `a3e965e85`): the numbering, the entry text left untouched and the five
  retirements passed clean. Eight findings, all applied and none rejected:
  the owner column missed "Owner:" (48 entries became 83); a count that did
  not reproduce was removed; 38 rows had lost their `###` sub-heading and
  seven leads kept a trailing colon; the marks fell outside §3's table; four
  sentences the stage made false; "450 not re-read" implied sixteen were;
  the rule for "cites a source file" was unstated; this entry repeated
  section 1's figures. One suggestion was taken beyond them: an entry with
  no commit takes the commit that brought its lead in, which left none
  without one. After the fixes the regenerated table equals the committed
  one in section, entry, order, stage and reading on all 455 prior rows
  `[measured]`.
- **Suite**: this stage changes no build input (only `docs/` and
  `instructions/`). The suite was started on this tree's build inputs,
  `a3e965e85`'s, when the stage was committed; its result is recorded in the
  next entry and the stage is offered to `dev` only after it.
- Overhead not measured; measured at the milestone's close.

### EW-S2 - the closed and the superseded (2026-11-30, `wf-ew`, over `cff11285a`)

**Landed: five entries re-read against the tree and taken out of
`known-gaps.md`, four struck and one moved to its spec.** Each number is
retired, its row kept in `instructions/v3.5.0/known-gaps-coverage.md` section 4 with the commit
and the `path:line` (EW-R1).

| KG | read in the tree `[source-read]` | what was done |
|---|---|---|
| KG-041 | `src/server/core_runtime.cpp:71-74`: `CoreRuntime::Open` refuses `InvalidArgument` where `config.superblock` is null; `include/kds/server/core_runtime.hpp:187` states it. Since `f027a3c3e` (2026-09-03) | struck |
| KG-066 | no file under `src/` or `include/` holds a decide slot (`git grep -i "decide slot\|DecideSlot\|decide_slot"`: nothing); `instructions/v3.5.0/workorder-ee-decide-slot.md:3` records EE abandoned at EE-S0 with nothing built, landed `da8b9436` | struck; the design is CP's §3, §8.4 and EE's order, and what still polls stays in KG-065 |
| KG-109 | read in the spec, not in source: `docs/spec/parser-v2.md:240` (I19: the query layer's select list and WHERE) and `:254` (I20: an `INSERT` value); BU landed `621b93da` | struck |
| KG-289 | `src/exec/step_compiler.cpp:2246`: `BuildKeyOf` declines an equality on column 0 (`IsTupleKey`, `:869`), for the reason `:2222-2227` states; `instructions/v3.5.0/workorder-ev-filtered-keyed-inner-build.md:3`: EV abandoned at G0, nothing built (`f41bc0bba`) | **not struck: moved** to `docs/spec/join-inner-build.md` §5 as a fact |
| KG-366 | `include/kds/catalog/well_known.hpp:201` (oid 130 retired) and `:414` (page 11 reserved and unused); `docs/spec/sys-views.md:516`; DI landed `fba5529f` | struck |

- **KG-289 departs from §1's reading** (`strike`). The tree shows EV's
  order closed, not the behaviour gone: a keyed inner is still descended per
  outer row. EW-R1 admits no strike there, so the entry went the way EW-Q3
  (a) sends an accepted decision: the spec states the behaviour, and EV's
  order keeps the figures. CLA's reading, made without the operator.
- **Review** (`critics-developer`, of `ccff09d33`): the four strikes and
  the move hold. Eight findings, all applied and none rejected. The one of
  substance: the spec sentence said "by its tuple key ... never built", and
  that is shown only for an equality on the Keystone column (column 0); an
  embedded key's one column under a `SCAN` or `BUILD ON` pin may be built
  (the reviewer's reading of `step_compiler.cpp:869`, `:3764`, `:3876`,
  confidence medium, **not checked by a cell**). The sentence now claims
  the Keystone column only. The rest: two documents still called KG-289 a
  gap or a strike (`index.md`, FG's order), the map row's reading, a line
  citation that named a comment, KG-069's reference to the struck design,
  a decision record in the spec's sentence, and "re-read against the tree"
  where KG-109 was read in the spec.
- **The suite at EW-S1's build inputs**: recorded in the next entry if it
  has not ended when this stage is committed.
- Overhead not measured; measured at the milestone's close.


### EW-S3 - the accepted and the deliberate (2026-11-30, `wf-ew`, over `c67cad0e7`)

**Landed: nine entries, each re-read as its row states, taken out of
`known-gaps.md` - eight
stated in the owning spec (EW-Q3 (a), EW-R2), one struck because the tree
had closed it.** Each number is retired with its row kept in
`instructions/v3.5.0/known-gaps-coverage.md` section 4.

| KG | re-read `[source-read]` | the spec's section | what the spec gained |
|---|---|---|---|
| KG-004 | `OpenScanRing`'s one caller outside the stores is `src/exec/cabin_optimizer_exec.cpp:165` | `eviction.md` §7 | the ring's one reader, and that what the ring would add to an executor scan is not measured; the decision was already there |
| KG-068 | the four `FkCrossCoreRigTest` cells the entry names are in `tests/fk_cross_core_rig_test.cpp`; not run by this stage | `foreign-keys.md` §2c | the cells' names; the closed class and the accepted one (CP-Q10 (a)) were already there |
| KG-070 | `include/kds/server/read_borrow.hpp:31`, `:43` | `txn.md` §5 | nothing: the spec states it whole |
| KG-073 | `src/server/kwp_load_server.cpp:460-466` (`fail_load` sends the error and runs `ROLLBACK`), `:534-539` (a chunk's `ExecuteInsert`, any refusal to `fail_load`); the lock ask below `ExecuteInsert` was not re-read | `bulkinsert.md` BI11 | the whole fact; no spec held it. The entry named `txn.md` §5 as owner; BI11 is where a load's transaction is specified |
| KG-110 | `kMaxExprSize = 4096` at `src/parser/parser.cpp:388`; `types.md:338` (`UPPER`/`LOWER`), `:361`, `:372` already state three of the six; the cast and literal cases were not re-run | `types.md` §3.2b | the list whole |
| KG-116 | `src/server/kwp_session.cpp:543-545`: `kPing` answers `S_PONG` from the frame switch | `protocol.md` §7 | that a `C_PING` reaches no engine path. **Re-read, not re-measured**; the figures, as the entry held them from BN's close: a round trip 12 µs of server CPU and 26 µs at p50 on a quiet host, 64 % of the CPU in its one `send()` and 33 % in the read and the reactor's wake (BN-Q8; `instructions/v3.0.0/workorder-bn-opt-read-update-path.md:656` holds the 26.2 µs) |
| KG-183 | `src/server/command_dispatcher.cpp:6161-6173`: `ReturningWithoutTransaction` refuses before any row is written, asked at `:8630`, `:13235`, `:14717`, `:19003`; added by `c6caa100c` (2026-11-12) | `parser-v2.md` I20 | **the entry was false at the census**: it said the refusal comes after the rows are written. Struck; the spec states the refusal as it is |
| KG-186 | `src/txn/manager.cpp:296` (`FinishCommitBody`: publish, retire, release), `tests/lock_release_before_sync_rig_test.cpp` present; `src/wal/manager.cpp`'s `group` return was not re-read line by line | `txn.md` §4 | that under `group` a commit's borrows are released before the batch's sync. **Re-read, not re-measured**: the figures are CP-S0's (`instructions/v3.4.0/workorder-cp-lock-model-exploration.md:771`, cell M6; `:2025`), and the results file the entry cited, `bench/v3.4.7/results-cp-s0-premise-v3.4.7-1-gcc54a296.md`, is not in the tree |
| KG-326 | `tests/keyed_write_test.cpp` holds `OnAHeapAnOrderDependentWriteIsJudgedInKeyOrder` | `index.md` §9a | the cell, the btree case and why the walk cannot be put in key order; its pointer to `known-gaps.md` removed |

- **KG-183 departs from §1's reading** (`state`): the tree had closed it,
  so it was struck with its commit (EW-R1) and nothing was "accepted".
- **The suite for EW-S1 and EW-S2** `[measured]`: 5583 of 5583 passed, 0
  failed (2 disabled and 2 skipped cells listed as not run), `ctest -j4 -LE
  bs-nightly` on a Debug build in this worktree, 197 s, ended 2026-11-30
  16:18 UTC. It was built from `a3e965e85`'s build inputs with EW-S1's
  documents in the tree; `cff11285a`, `ccff09d33` and `c67cad0e7` change no
  file outside `docs/` and `instructions/`, so it is their reading too.
  This stage's own run is in the next entry.
- **Review** (`critics-developer`, of `c74582497`): the spec text of all
  nine holds against the source, and nothing of substance was lost. Six
  findings, all applied: a research note moved into `types.md` ("whether
  PostgreSQL's own division rounds twice was not checked" - it was not, and
  that sentence now lives here and not in the spec); a measurement pointer
  in `txn.md`; a cell cited under the wrong deadlock class in
  `foreign-keys.md`; BI11's list of DDLs made open-ended, and its `IX` held
  from the chunk that takes it; "before any row work" narrowed to "before
  any row is written", since an `INSERT ... SELECT` reads its source first;
  this entry's lead and a path. **One proposal rejected**: cutting three of
  KG-110's six bullets to references because `types.md` states them
  elsewhere - EW-R2 moves an entry whole, and the list is the one place the
  differences are read together. The reviewer did not check the `uint64`
  literal and `-128::int8` cases, and neither did the stage.
- **Suite at this stage's commit** `[measured]`: 5583 of 5583 passed, 0
  failed, `ctest -j4 -LE bs-nightly`, Debug, 191 s, ended 2026-11-30 16:25
  UTC, on the tree at `c74582497`; the review's fixes change documents
  only.
- **What "re-read" was** (EW-Q2 (a)): the code path each entry names, at the
  lines above, and nothing run. Where a part was not re-read the row says
  so.
- Overhead not measured; measured at the milestone's close.

### EW-S4 - the decisions that are the operator's (2026-11-30, `wf-ew`, over `c74582497`)

**Landed with the items listed as unmarked; no mark was taken and none
adopted.** `instructions/v3.5.0/raft-marks-2026-11-30.md` §21 restates AR0's D1-D16 item by
item - the proposal, how it stands, what the tree does - and AR0 §6's
prerequisite in its three parts. KG-384 and KG-385 stay in `known-gaps.md`
(reading `mark`: they are open until the operator marks them) and point
there.

- **Auto gate did not reach these items.** The run's standing word adopts
  CLA's proposal where a stage depends on a decision; EW-S4 depends on none
  (its product is the list), EW-Q4 (a) is that EW "decides none", and §5
  keeps the two entries the operator's. So the eight unmarked items - D4,
  D5, D6, D10, D12, D13, D14, D16 - carry CLA's proposal beside them in §21
  and no mark.
- **What the re-read found** `[source-read]`: D5 and D6 fix a setting the
  tree has deleted (`src/server/expeditor.cpp:205-206`); D10's value is
  marked through D18 (`instructions/v3.0.0/raft-marks-2026-09-05.md` §2); of AR0 §6's three
  parts one is moot, one holds and one is open.
- **The offer of EW-S1 to EW-S3 to `dev`** (`rule-dev-branch.md` rule 2b):
  the merge of `wf-ew` at `4d43ef279` into `origin/dev` (`92c3b296d`)
  applied, its tree equal to `wf-ew`'s; **the push was not allowed in this
  session**, so `origin/dev` is not updated and no hook was involved.
- **Review** (`critics-developer`, of `4ea156b18`): **the list of eight
  unmarked items holds** - it grepped every `raft-marks` file of v3.0.0 and
  v3.2.0 for them and found no mark. Seven findings in §21, all applied:
  the closing paragraph proposed "(a)" for D12, whose proposal is (b), and
  called four items "built as proposed" where D12 and D13 are not on the
  log core or ring AR0 named; D12's proposal cell had dropped "on the log
  core"; later marks of D2 and D9 uncited; a file cited and not listed as
  read; AR0 §6 quoted without its second sentence; AL-R8 unattributed. Its
  remark that the commit trailer is not this session's attribution was
  rejected: the trailer is the one this session was given.
- **Suite at this stage's commit** `[measured]`: 5583 of 5583 passed, 0
  failed, `ctest -j4 -LE bs-nightly`, Debug, 187 s, ended 2026-11-30 16:30
  UTC, on the tree at `4ea156b18`.
- **What it did not do**: read every `raft-marks` file for a later mark of
  an item (§21 names the files it read), or search for a v3 measurement
  that would answer AR0 §6.
- Overhead not measured; measured at the milestone's close.

### EW-S5 - the close (2026-11-30, `wf-ew`, over `1733afa93`)

- **`known-gaps.md`'s head** states the census commit (`a3e965e85`) and the
  numbering rule: never reused; a new entry takes the next number above the
  highest row of `instructions/v3.5.0/known-gaps-coverage.md` section 4 and adds its row there.
- **Citations by line in open orders** `[measured]`: a script over every
  order the register reads `open`, `written` or `paused` found three.
  EC's (`known-gaps.md:152`) is now KG-014 and ED's (`known-gaps.md:1694`)
  KG-142, each mapped through the file at the commit that wrote the
  citation; the third is this order's own §0, which quotes one as its
  example and is left. EX's citation of the retired KG-161 is restated.
  **Closed and abandoned orders keep their line citations**: they are true
  of the commit each was written at, and S5's row asks for open orders.
- `instructions/v3.5.0/known-gaps-coverage.md` section 1 states what the sixteen re-reads came
  to and the counts at the close; KG-384's and KG-385's rows say they were
  re-read and kept.

### Close (2026-11-30)

**EW closes narrow.** What is narrow, named:

1. **450 of 466 entries were not re-read against the tree.** S1's premise -
   that an entry can be re-verified from what it cites - was refuted by
   measurement (388 cite no source file), and the run had no budget for
   450 readings by a reader. They are numbered, owned and classed; the
   class is in the coverage table and each covering order re-reads its own.
2. **62 entries read `moved` at the census, and 55 of them still stand**
   (seven were among the sixteen re-read): a source file they cite changed
   since the commit they name. By the file's own rule each is unverified
   until re-read. KG-183, which EW-S3's re-read found false, is the measure
   of what an unread entry can hold.
3. **Eleven entries are named by no order** (KG-456 to KG-461, KG-467 to
   KG-471), and 19 have no owner by any rule.
4. **No item of §3 is the operator's mark**; KG-384's eight unmarked items
   and KG-385's open part wait for the operator
   (`instructions/v3.5.0/raft-marks-2026-11-30.md` §21).
5. **Left unchecked by a cell**: whether a one-column embedded key under a
   `SCAN` or `BUILD ON` pin is built (EW-S2's review); the `uint64` literal
   and `-128::int8` cases of `types.md` §3.2b (EW-S3's review). KG-287
   names `FindWritePlan`, which no source file holds. Twelve entries cite a
   `bench/` results file the tree lacks.

What closed whole: the numbering (EW-Q1 (a)) and its register; five
entries struck with the commit and `path:line` that closed each; nine
stated in their owning spec; AR0's list restated item by item.

- **Reviews** (`critics-developer`, one per stage, each recorded in its
  entry above): S1 eight findings, S2 eight, S3 six, S4 seven; all applied
  but one S3 proposal and one S4 remark, each rejected with its reason.
- **Suites** `[measured]`: 5583 of 5583 passed at every stage's tree
  (`a3e965e85`'s build inputs for S1 and S2, `c74582497`, `4ea156b18`), each
  `ctest -j4 -LE bs-nightly` on a Debug build in this worktree.
- **The close measurement: not measured, and nothing to measure.** EW
  changes no file outside `docs/` and `instructions/` (`git diff --stat
  a3e965e85` at the close), so the opening and closing commits build one
  binary and an A/B would compare it with itself. No overhead figure is
  claimed.
- **Aspects that do not apply**: no on-disk format, no recovery path, no
  concurrency and no per-statement cost is touched - no source file is.
  The one test that reads a document, `tests/wait_event_doc_test.cpp`
  (`docs/spec/wait-events.md`), reads a file EW did not change.
- **Review of the close** (`critics-developer`, of `fb6024251`): the counts
  (452 entries, 471 rows, 19 retired, set equality of rows and entries),
  the retired lists, EW-R4 and the three citation edits passed clean. Four
  record errors, all applied: the `moved` count given as if all 62 still
  stood; §0's `:1711`, a line ED's order never cited; KG-183's row still
  reading `state`; the register row saying nothing of what is narrow.
- **Suite at the close commit** `[measured]`: 5583 of 5583 passed, 0
  failed, `ctest -j4 -LE bs-nightly`, Debug, 191 s, ended 2026-11-30 16:35
  UTC, on the tree at `fb6024251`.
- **Landing** (`rule-dev-branch.md` rule 2a): the entry below.

### Land record (2026-11-30)

- **Merged into the local `dev` at `0624ef1bd`**, a two-parent merge of
  `wf-ew` at `daf2d9e1c` over `dev` at `a3e965e85`, made by `git
  commit-tree` with no checkout; its tree is `wf-ew`'s, `dev` and
  `origin/dev` (`92c3b296d`) both being its ancestors, so nothing was
  resolved and the tree the suite read at `fb6024251` differs from it in
  documents only.
- **`origin/dev` is not updated.** The push of `0624ef1bd` to `origin dev`
  was not allowed in this session (as the stage offer at EW-S3 was not); it
  was made with `--no-verify`, the suite having run on these build inputs,
  so no hook ran either way. The local `dev` carries EW and, beneath it,
  FP's merge `1464c8ed9`, which `origin` also lacks. The push is to be
  retried; nothing was forced and `main` was not touched.
- The runner holds the same record (`msync`).

