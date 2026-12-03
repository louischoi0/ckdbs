# Work order FU - the quiet-wrong premises no cell holds: a cell that fails without each rule, and a cell that pins each admitted wrong answer before anything decides it

Status: **CLOSED 2026-12-01** (FU-S4), opened the same day under auto gate
(runner run 1796116755543) on `wf-fu` from `2153965c6`; written 2026-12-01 (`raft-marks-2026-12-01.md` §6),
on the operator's word *"Look at the current known gaps, and write
milestones that correct, improve and fix the quiet-wrong entries, sorted
entry by entry and grouped"* (given in Korean, rendered here). Order 2 of
the five written on that word (FT to FX); `instructions/v3.5.0/known-gaps-coverage.md` §5 holds
the grouping and the sequence. Written by CLA in a Claude Code session on
worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`,
`origin/dev`), documents only. **Nothing was built, run or measured.** Every
entry of §1 is taken from `docs/inflight/known-gaps.md` at `fc4311c25` and
carries that entry's own verification commit; **none was re-verified in the
session that wrote this order**. **No item of §3 is marked.**

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in FT's order. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "The online index build (CI)", "The
heap as data pages (DN)", "Column slots and `ADD`/`DROP COLUMN` (BW)",
"Assertion admission", "Transactions";
`workorder-ex-quiet-wrong-entries.md` §7 (EX-S3, EX-S5);
`instructions/v3.5.0/workorder-fl-cells-the-suite-lacks.md` (written, not opened);
`docs/spec/index.md` §10.3; `docs/spec/heap-and-tuple.md` §4.1c.

## 0. What FU is

Kind: tests only. **No engine change and no contract decision**, so FU needs
no `[quiet-wrong]` mark of its own and can run before, or beside, FT.

Two rules marked `[quiet-wrong]` are held by review alone: CI-R7's mutant
survives 455 index cells (KG-359), and no cell holds a leased autocommit
view across a heap release (KG-404). Five more entries describe a wrong
answer the engine admits by decision, and four of the five are "read, not
run" or "reasoned, not cell-tested": no cell in the tree shows the row. FV
and FW change or ratify those answers; a decision taken over an answer
nobody has run is the risk FU removes. Each such cell pins **what is**, is
named for it, and is the cell that goes red when FV or FW builds the cure.

## 1. The entries, as read in `known-gaps.md` at `fc4311c25`

Reading: `prove` - a cell that fails without the rule; `pin` - a cell that
states the answer the engine gives today, the entry's wrong answer
included.

| KG | section of `known-gaps.md` | entry | what no cell holds | reading | stage |
|---|---|---|---|---|---|
| KG-359 | The online index build (CI) | CI-R7 has no test that fails without it | a row whose head writer was in flight at the backfill's copy and rolled back below the floor before the walk; the mutant (`src/exec/index_ddl.cpp:333` at `ce82d7090`) survives | prove | FU-S1 |
| KG-404 | The heap as data pages (DN) | `PURGE`'s `[quiet-wrong]` horizon premise is load-bearing on every heap `DELETE` | a leased autocommit view (`RegisterReader`, through `AutocommitSnapshot`) parked mid-walk keeping a tombstone from the release | prove | FU-S2 |
| KG-158 | Column slots and `ADD`/`DROP COLUMN` (BW) | A positional `INSERT` written before a column change is caught by its count only in part | the three admissions: a key-omitted old row after a `DROP`; an old full row after a `DROP` and an `ADD`; the equal-width old row on a hidden-Keystone heap (read, not run) | pin | FU-S3 |
| KG-378 | Assertion admission | A departure that raises a SUM is never admitted | `CHECK SUM(x) <= 100 GROUP BY grp`, `(1, 1, -50)`, `(2, 1, 140)`, then the `DELETE` of row 1 (read, not run) | pin | FU-S3 |
| KG-063 | Transactions | An autocommit `SELECT` can answer a commit a crash would lose | the read driven across a crash, on `tests/no_write_commit_test.cpp`'s fixture | pin | FU-S3 |
| KG-459 | Transactions | A relay that reads a table in tuple key order from the highest key it has seen can skip a committed row | key 10 committing after key 11 beside a reader resuming above 11 (reasoned by EI-S0, not cell-tested) | pin | FU-S3 |
| KG-347 | Locking reads (DC) | `FOR UPDATE` takes `U`, which is PostgreSQL's `FOR NO KEY UPDATE` | nothing: `LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused` pins it. S0 confirms the cell still does and FU writes none | - | FU-S0 |

KG-458 (a unique key's refusal answering a commit not yet durable) is
already measured by EL-S0's cells (`tests/el_token_recipe_rig_test.cpp`)
and KG-460 (write skew) is pinned by `tests/write_skew_census_test.cpp`; FU
names them and writes nothing for them.

## 2. Rules

- **FU-R1.** A `prove` cell is shown to kill its mutant: the rule's line
  removed, the cell red, the line restored, the cell green, in a
  single-mutant run. EX-S3's runner restored a file with its old
  modification time and left three mutants' objects in the tree; FU's run
  rebuilds after each restore and records `git status` clean.
- **FU-R2.** A `pin` cell is named as pinning what is, its comment names its
  `KG-<n>` and the answer the entry calls wrong, and it asserts that answer.
  It is not disabled and not marked expected-to-fail: it is the cell FV or
  FW turns.
- **FU-R3.** FU changes no file under `src/` or `include/` but a testing
  seam, and a seam costs a production statement nothing (`rules.md` §3a).
  A cell that cannot stand without a new seam in a production path stops
  for FU-Q1.
- **FU-R4.** Where a cell's run differs from its entry's text, the entry is
  rewritten in the same stage and the difference is the stage's first line.
  A cell that shows the answer is **not** given leaves `known-gaps.md` with
  one entry struck, the cell kept.
- **FU-R5.** A cell whose interleaving is put in place on one thread says
  so; "two cores drove it" is claimed only of a cell on `TwoCoreRig` or
  EC's harness.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, and the measurement budget.

## 3. Items for the operator (FU-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FU-Q0 | Is FU opened, and with what scope? | the seven rows of §1, S0 first | (b) the two `prove` rows only | - |
| FU-Q1 | A seam a cell needs in a production path (FU-R3). | none is added by FU: the cell is described in its entry, as EX-S3 did for CI-R7, and the seam is put to the operator | (b) a seam compiled only under the test build | - |
| FU-Q2 | FL (`instructions/v3.5.0/workorder-fl-cells-the-suite-lacks.md`) is the suite's missing cells, written and not opened. Do FU's cells wait for it? | no: FU takes the cells whose premise is `[quiet-wrong]`, and FL's §1 does not name these seven entries (KG-359 and KG-404 are EX's there) | (b) folded into FL | - |

## 3a. Marks

No item carries the operator's word. Under the runner's auto gate (runner
run 1796116755543, 2026-12-01), on `wf-fu` at `2153965c6`:

- **FU-Q0 (a)**: opened, the seven rows of §1, S0 first - CLA's proposal,
  adopted under auto gate (runner run 1796116755543).
- **FU-Q1 (a)**: no seam in a production path; a cell that would need one is
  described in its entry - CLA's proposal, adopted under auto gate (runner
  run 1796116755543).
- **FU-Q2 (a)**: FU's cells do not wait for FL - CLA's proposal, adopted
  under auto gate (runner run 1796116755543).

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FU-S0** | the census: each entry's path re-read at the opening commit, and for each the fixture and seam its cell stands on, or why none can | all of §1 | a table: the cell's fixture, or "no seam" with what one would cost |
| **FU-S1** | CI-R7's cell: `testing_race::ActOnFetchStore` on the append's first fetch of the index tree's root, between `IndexStagedRow`'s copy and `trusted`; the writer begun before the `CREATE INDEX` so the floor passes its id while the build runs | KG-359 | the mutant killed (FU-R1); KG-359 struck or rewritten |
| **FU-S2** | a leased autocommit view parked mid-walk across `HeapSlotRelease::Collect`, and a mutant of `RegisterReader` that leaves the view unregistered | KG-404 | the mutant killed; KG-404 struck or rewritten |
| **FU-S3** | the pins: KG-158's three admissions (the heap's run, not read), KG-378's example, KG-063's read across a crash, KG-459's skipped key | KG-158, KG-378, KG-063, KG-459 | each cell green on the answer the entry describes, or the entry corrected (FU-R4) |
| **FU-S4** | the close: the suite, `known-gaps.md`, `instructions/v3.5.0/known-gaps-coverage.md` | - | the operator's word on landing |

**The overhead measurement**: FU changes no production code, so its close
states "no production change; overhead not applicable" with the `git diff
--stat` that shows it. If FU-Q1 (b) is marked and a seam lands in a
production file, the close measures it.

## 5. What FU does not do

- It decides no contract and builds no cure: the wait (FV), the admissions
  (FW) and the remedies (FX) are their own orders.
- It writes no cell for KG-051 or KG-072: their cells are in the tree, one
  disabled and red, and FT owns them.
- It does not run the suite's other surviving mutants: that is FL's.

## 6. What must be met first, and what waits for it

**Before FU**: nothing. It is independent of FT.

**FU before**: FV-S1 (KG-063's pin is the cell the wait turns), FW-S1 and
FW-S3 (KG-378's and KG-158's pins).

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `quiet-wrong-residue` from `fc4311c25`, documents only.
Nothing built, run or measured; no item marked.

### FU-S0 - the census (2026-12-01, `wf-fu` from `2153965c6`, `v3.5.3-231-g2153965c6`)

Each entry's path re-read at `2153965c6`; nothing in §1 has moved since
`fc4311c25`. `[source-read]` unless marked.

| KG | path at `2153965c6` | the cell's fixture | seam |
|---|---|---|---|
| KG-359 | `IndexStagedRow`, `src/exec/index_ddl.cpp:325`; CI-R7's line is `:333` (`if (row.head_in_flight && superseder == row.trx_id) return false;`), the `AppendVersion` whose index-root fetch lies between the copy and the decision at `:351` (`trusted` is defined at `:332`, tested after the append) | `fk_parent_hold_test.cpp`'s fixture: two single-thread dispatchers over `testing_race::ActOnFetchStore`, one catalog, transaction manager and lock table; the writer begun before the build, so its id sorts below the build's and the floor passes it once it rolls back; the build driven through `exec::IndexBuild::ForCreate(..., online=true)`, `Announce`, `Step`, `Finish` in the cell, since a dispatcher that cannot park keeps the `X` build (`command_dispatcher.cpp:5455-5464`, `may_park_`; `index.md` §10.3) | the test store's fetch action on the index root, after the writer's own write; none in `src/` |
| KG-404 | `HeapSlotRelease::Collect`, `src/exec/heap_release.cpp:114`; the lease taken in `txn::AutocommitSnapshot`, `include/kds/txn/manager.hpp:938` | the same dispatcher, a heap over two data pages: an autocommit `SELECT`'s walk, the second page's fetch running a `DELETE` and `StepHeapRelease` on another session (one thread); the mutant skips `RegisterReader` in `AutocommitSnapshot` | the test store's fetch action; none in `src/` |
| KG-158 | `NormalizeInsertRows`, `src/server/command_dispatcher.cpp:7095` | `sim::SimInstance`, SQL only | none |
| KG-378 | `AssertionEnforcer::ReserveDelete`, `src/exec/assertion_check.cpp:835`; `Departed`, `src/exec/bound_cabin.cpp:353` | `sim::SimInstance`, SQL only | none |
| KG-063 | `TransactionManager::FinishCommitBody`, `src/txn/manager.cpp:296` | `no_write_commit_test.cpp`'s file rig: a `relaxed` insert, an autocommit read at `group`, a snapshot with no flush, a mount | none |
| KG-459 | the issue cursor `sys.tables.next_id`, `heap-and-tuple.md` §4.1, §4.1a (a contract of the cursor, no one code line) | a single-thread dispatcher, two sessions: an issued key held open, a later one committed, a relay reading above its mark | none |
| KG-347 | - | `LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused`, `tests/locking_read_test.cpp:582`: **run green at `2153965c6`** `[measured]` (`build/tests/kds_tests --gtest_filter=LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused` in the worktree's Debug tree, 1 passed); FU writes none | - |

No row needs a seam in a production path, so FU-Q1 is not reached. The two
`prove` cells put their interleaving in place on one thread (FU-R5).

**Suite** `[measured]`: the full suite (`ctest -LE bs-nightly -j4`, Debug)
at `2153965c6`, 5719 of 5719 passed, 219.7 s; S0 changes no build input.
**Review** (`critics-developer`): one citation corrected (`:349` to `:351`,
the append), the KG-359 fixture re-cited to `fk_parent_hold_test.cpp`
(`purge_key_test.cpp` holds no lock table) with the writer's begin before the
build and the dispatcher's park condition beside `index.md` §10.3, the KG-347
run named with its tree; none rejected.

### FU-S1 - CI-R7's cell (2026-12-01, `wf-fu` from `f1624013c`)

**The cell differs from the order's text in one step** (FU-R4): after the
rollback the floor does not pass the writer by itself. `Reclaim`, the pass
that raises it, runs from a commit's publication only once the commit window
holds `kReclaimFloor` (1,024) entries (`instance_visibility.hpp:726`), so the
cell calls `txns_->visibility().Reclaim()` in the seam, in place of the
commits a busy instance publishes meanwhile; the floor stops at the build,
which is in flight, and the cell asserts `ResolvedForEveryReader(writer)`.
The build is driven through `exec::IndexBuild` (`ForCreate` online,
`Announce`, `Step`, `Finish`) on `fk_parent_hold_test.cpp`'s two-dispatcher
fixture, one thread (FU-R5).

The cell: `FuPremiseTest.ARowWhoseHeadWriterRolledBackUnderTheBackfillIsIndexedAtItsRestoredVersion`
(`tests/fu_premise_cells_test.cpp`). The writer begins before the build,
updates row 1 `v = 10 -> 20` after the announce, and is rolled back at the
build's first fetch of the index root, between the copy and `trusted`.

**FU-R1, the single-mutant run** `[measured]` (`/tmp/fu-mutant.sh`, Debug,
on the final cell): `src/exec/index_ddl.cpp:333` removed, rebuilt - **red**:
`SELECT id FROM t WHERE v = 10` answers no row (the restored version has no
entry, KG-359's wrong answer); restored, rebuilt - **green**; `git status`
of the file clean. The index arm is shown on the untouched row
(`ANALYZE ... WHERE v = 30`, `index_scanned=`), since `ANALYZE` prints it
only for a probe that scanned an entry.

**KG-359 struck** from `known-gaps.md`; its register row in
`instructions/v3.5.0/known-gaps-coverage.md` is marked retired by FU-S1.

**Review** (`critics-developer`): the seam lands between the copy
(`:293`) and `trusted` (`:378`); the direct `Reclaim` cannot pass a live id;
nothing skipped by driving the build outside the dispatcher changes the
outcome. Applied: the build takes its transaction's own view instead of a
second mint. **Rejected**: extracting the two-dispatcher fixture shared with
`fk_parent_hold_test.cpp` into a header - a cross-file refactor of cells FU
does not own.

**Suite** `[measured]`: full suite (`ctest -LE bs-nightly -j4`, Debug) on the
stage's build inputs, 5720 of 5720 passed, 208.7 s. No file under `src/` or
`include/` changed (FU-R3). Overhead: no production change.

### FU-S2 - the leased autocommit view across a heap release (2026-12-01, `wf-fu` from `b81e6bc41`)

The cell: `FuPremiseTest.AnAutocommitWalkParkedBetweenPagesKeepsTheTombstonesAheadOfItFromTheRelease`
(`tests/fu_premise_cells_test.cpp`, one thread, FU-R5). A hidden-Keystone
heap of 600 rows over at least two data pages; an autocommit `SELECT
COUNT(*)` walks it; at the walk's fetch of the second page, another session
deletes the 100 rows `a >= 500` (none on the first page, asserted), commits,
and runs `StepHeapRelease(16)` 50 times. The walk counts 600; a fresh read
counts 500. The walk is held at a synchronous fetch, not a `SelectRun`
park; the lease's lifetime is the statement's either way.

**FU-R1, the single-mutant run** `[measured]` (`/tmp/fu-mutant.sh`, Debug):
`include/kds/txn/manager.hpp:943` (`out.lease = std::move(lease.value());`
in `AutocommitSnapshot`) removed, so the lease dies at return and the view
leaves no mark on the horizon - rebuilt, **red**: the walk counts 500 of
the 600 its view sees, with no error; restored, rebuilt - **green**;
`git status` of the file clean.

**KG-404 rewritten** (FU-R4), not struck: the autocommit half is held, and
the entry now names what no cell holds - a `READ ONLY` transaction's lease
(`BeginReadOnly`, `RefreshReader`) and a `READ COMMITTED` statement's
re-minted view. The register row is annotated.

**Review** (`critics-developer`): the seam is the walk's, the lease is the
release's only fence (`heap_release.cpp:114`; no lock, borrow or epoch
hold), so the kill is causal; the cell proves the one-core horizon path, not
the cross-core publication. Applied: KG-404's claim that the cells held "the
two view kinds that exist" was false - three registration paths exist -
and is corrected. **Not taken**: a `READ ONLY` cell on the same fixture,
proposed by the review; FU's §1 does not name it, and the entry now says so.

**Suite** `[measured]`: full suite (`ctest -LE bs-nightly -j4`, Debug),
5721 of 5721 passed, 217.4 s. No file under `src/` or `include/` changed
(FU-R3).

### FU-S3 - the pins (2026-12-01, `wf-fu` from `bc2884ea3`)

**Every run matches its entry's text** (FU-R4): no entry needed rewriting,
only the clauses that said "read, not run", "not cell-tested" or "no cell"
were replaced by the pin's name. `[measured]`, Debug, each cell green on the
answer its entry calls wrong (FU-R2):

| KG | cell | the answer pinned |
|---|---|---|
| KG-158 | `FuAdmittedAnswerTest.Kg158PinsAKeyOmittedOldRowAfterADropAdmittedWithItsFirstValueAsTheKey` | after `DROP COLUMN c`, `INSERT ... VALUES (7, 8, 9)` (before it: `a, b, c` with an issued key) is admitted as `id = 7, a = 8, b = 9` |
| KG-158 | `...Kg158PinsAnOldFullRowAfterADropAndAnAddAdmittedWithTheDroppedValueInTheNewColumn` | after `DROP c`, `ADD d`, the old full row `(5, 1, 2, 3)` is admitted, `d = 3` |
| KG-158 | `...Kg158PinsTheEqualWidthOldRowOnAHiddenKeystoneHeapAdmittedAfterADropAndAnAdd` | on a hidden-Keystone heap, after `DROP b`, `ADD d`, the old row `('x', 1, 2)` is admitted, `d = 2` - EX-S0's reading, now run |
| KG-378 | `...Kg378PinsADeleteOfANegativeContributionAdmittedAboveTheBound` | under `CHECK SUM(x) <= 100 GROUP BY grp`, the `DELETE` of `(1, 1, -50)` is accepted and the group sums to 140; an arrival is still refused `ASSERTION_VIOLATION` |
| KG-063 | `NoWriteCommitTest.Kg063PinsAnAutocommitReadAtGroupAnsweringACommitTheNextCrashLoses` | an autocommit read at `group` answers a `relaxed` commit's row before its sync; the mount after a cut with no flush has no row |
| KG-459 | `FuAdmittedAnswerTest.Kg459PinsARelayResumingAboveItsMarkSkippingAKeyThatCommittedLater` | a relay that read up to the later key and resumes above it never reads the earlier key, which committed after (one thread, two sessions) |

The `FuAdmittedAnswerTest` cells are `tests/fu_admitted_answers_test.cpp`, on
`sim::SimInstance`; KG-063's is on `no_write_commit_test.cpp`'s file rig.

**Review** (`critics-developer`): each cell asserts its entry's answer and
turns red on the named cure (FW's refusals, FV's wait, a commit-ordered
feed). Applied: KG-378's trailing check named its refusal
(`ERR ASSERTION_VIOLATION`) instead of any `ERR`; a missing `<vector>`
include; one known-gaps line reflowed. None rejected.

**Suite** `[measured]`: full suite (`ctest -LE bs-nightly -j4`, Debug),
5727 of 5727 passed, 220.7 s. No file under `src/` or `include/` changed
(FU-R3).

### FU-S4 - the close (2026-12-01 09:52 UTC, `wf-fu` at `713e26d63`)

- **What FU delivered**: the two `prove` cells, each killing its mutant in a
  single-mutant run (FU-R1) - CI-R7 (KG-359, struck) and the autocommit
  lease across a heap release (KG-404, rewritten: the `READ ONLY` lease and a
  `READ COMMITTED` statement's re-minted view stay held by no cell) - and six
  pins for KG-158 (three), KG-378, KG-063 and KG-459, each green on the
  answer its entry calls wrong and named for it (FU-R2). KG-347's existing
  cell re-run green in S0. Every interleaving is on one thread (FU-R5); none
  is claimed of two cores.
- **What bounds it**: the cells hold one core's horizon path, not the
  cross-core publication; KG-359's cell stands in for the commits that
  raise the floor with a direct `Reclaim`; no mutant but the two named was
  run (FL's); every run, the suite's and the mutants', is the Debug tree's.
- **Suite** `[measured]`: the full suite (`ctest -LE bs-nightly -j4`, Debug)
  at the close's build inputs (`713e26d63`): 5727 of 5727 passed, 220.7 s.
  The close commit and the `origin/dev` merge that follows it bring no
  build input (documents only).
- **The overhead measurement**: no production change, overhead not
  applicable. `git diff --stat 2153965c6..713e26d63 -- src include` is
  empty; the milestone's whole diff is three test files, `tests/CMakeLists.txt`
  and documents (8 files, +563 -36).
- **Superblock**: `kSuperBlockVersion` unmoved, so no version is raised.
- **Marks**: FU-Q0 (a), FU-Q1 (a), FU-Q2 (a), all CLA's proposals adopted
  under auto gate (runner run 1796116755543), none the operator's.
- **Review** (`critics-developer`): the close's claims match the stage log
  and the tree. Applied: `milestones.md`'s `landed` cell set to `-` (it names
  a commit on `main`, and FU lands on `dev`); the Debug tree named in the
  bounds. None rejected.
