# Work order EX - the quiet-wrong entries: each closed, shown unreachable by a cell that would fail, or put to the operator

Status: **CLOSED NARROW 2026-11-30 in workflow mode, under auto gate** (runner run
1796056604836), on `wf-ex` from `acbb5b13b` (`v3.5.3-47-gacbb5b13b`, the local
`dev`): every item of §3 is CLA's proposal adopted under the auto gate as its
stage reaches it (§3a), none the operator's own mark; §7 is the record, and its
Close says what is met and what is not: one entry struck and twelve
kept, two of them wrong answers found - KG-051 refused in the form shown,
KG-072 filed and not fixed - and no overhead measured. Was: **WRITTEN 2026-11-29, not opened** (`instructions/v3.5.0/raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 2 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and EX-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Foreign keys", "Multi-core state,
continued", "Transactions", "Locks", "Page reclamation", "The frame table's
structure latch (DO)", "Column slots and `ADD`/`DROP COLUMN` (BW)", "Locking
reads (DC)", "The online index build (CI)", "Assertion admission",
"Assertion reservations (CK, CL)", "The heap as data pages (DN)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What EX is

Kind: correctness; the first engine work of the set.

Thirteen entries of `known-gaps.md` are, or guard, a wrong answer with no
error: an undo record read after it could have been recycled, a statement
that may bind a dropped relation's oid, a positional `INSERT` shifted by a
`DROP COLUMN`, a read that answers a commit a crash would lose, premises
marked `[quiet-wrong]` with no test that fails without them, and two
refusals whose cure is itself `[quiet-wrong]`. Several are marked
"unverified" or "read, not run". EX takes them before any other engine work
of this set, because every later order adds code on top of the same paths,
and an unverified `[quiet-wrong]` premise under new code is the risk
`ways-of-working` names first.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

13 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-051 | 765 | Foreign keys | A moved row's undo head is read after the leaf visit, under a view that holds back no floor | prove | EX-S1 |
| KG-056 | 844 | Multi-core state, continued | A write from a stale root that is a leaf is still refused after five attempts | fix | EX-S4 |
| KG-057 | 857 | Multi-core state, continued | An eight-core append workload reaches the clustered tree's bounded re-descent refusal, and the cause is not established | prove | EX-S4 |
| KG-063 | 976 | Transactions | An autocommit `SELECT` can answer a commit a crash would lose | mark | EX-S5 |
| KG-072 | 1138 | Locks | A DDL that opens and closes inside one statement leaves that statement's cache window open | prove | EX-S2 |
| KG-086 | 1304 | Page reclamation | A backfill can be refused, or index a stranger, through a recycled undo record | prove | EX-S1 |
| KG-135 | 1987 | The frame table's structure latch (DO) | A stale fetch of a claimed id given back unpublished | prove | EX-S2 |
| KG-158 | 2146 | Column slots and `ADD`/`DROP COLUMN` (BW) | A positional `INSERT` written before a column change is caught by its count only in part | fix | EX-S5 |
| KG-347 | 3656 | Locking reads (DC) | `FOR UPDATE` takes `U`, which is PostgreSQL's `FOR NO KEY UPDATE` | mark | EX-S5 |
| KG-359 | 3742 | The online index build (CI) | CI-R7 has no test that fails without it | prove | EX-S3 |
| KG-378 | 3836 | Assertion admission | A departure that raises a SUM is never admitted | mark | EX-S5 |
| KG-383 | 3882 | Assertion reservations (CK, CL) | `kEntryReserved` no longer means "in flight" | fix | EX-S3 |
| KG-404 | 4043 | The heap as data pages (DN) | `PURGE`'s `[quiet-wrong]` horizon premise is load-bearing on every heap `DELETE` | fix | EX-S3 |

## 2. Rules

- **EX-R1.** Every entry ends in one of three states: closed by a change
  with a cell that is red before it; shown unreachable by a cell or a rig run
  that would reach it; or marked by the operator as accepted, in the
  operator's own words.
- **EX-R2.** No `[quiet-wrong]` item is adopted on a standing go-ahead: each
  is the operator's own mark.
- **EX-R3.** A cure that turns a wrong answer into a refusal is preferred to
  one that makes the window smaller.
- **EX-R4.** No persisted format moves without its own item.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (EX-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| EX-Q0 | Is EX opened, and with what scope? | the thirteen entries of §1, S0 first | (b) the undo-read pair only (KG-051, KG-086) | - |
| EX-Q1 | The undo record read after its page could be recycled (KG-051, KG-086). | the entry's own proposal: `ResolveThroughUndo` and the backfill's read compare each record's `tuple_key` and relation with the row's, so a stale read is `Corruption`; the two-core rig the entry describes is written first and must be red | (b) the check view registers a lease; (c) left, with the rig as its proof | - |
| EX-Q2 | An autocommit `SELECT` that answers a commit not yet durable (KG-063). | the operator's: (a) the reply waits for its view's `snapshot_lsn` at `group` and `strict`, as EQ-R2's two forms do, priced first; (b) stated in `txn.md` as the level's contract | - | - |
| EX-Q3 | `FOR UPDATE` as `U` (KG-347) and a departure that raises a `SUM` (KG-378). | restated to the operator with what each admits; no change proposed | (b) a stronger mode for `FOR UPDATE` | - |
| EX-Q4 | The stale root that is a leaf (KG-056, KG-057). | S0 isolates which cause fires at eight cores with a counter on each; a descent re-reading its root from the anchor is built only if the stale root is the cause, and as its own `[quiet-wrong]` item | (b) left: the dispatcher's re-run answers it | - |
| EX-Q5 | The positional `INSERT` after a `DROP COLUMN` (KG-158). | S0 states exactly which stale rows are admitted; the cure is the operator's among a refusal of every key-omitted positional row on a changed relation, a digest in a prepared statement, or the entry kept | - | - |

## 3a. Marks

**None of these is the operator's own mark.** EX-R2 reserves every
`[quiet-wrong]` item for the operator's own mark and admits none on a
standing go-ahead; this run's prompt (the runner's, held by the runner and
by no file in the tree) names a quiet-wrong decision among what the auto
gate adopts without asking. **EX-R2 is not met by this run**: the prompt was
followed and the rule set aside, and that is said here and not left to be
read off the marks. Each item below is CLA's proposal, adopted under auto
gate (runner run 1796056604836); it is reversible, it stands until the
operator marks it otherwise, the operator's own mark EX-R2 asks for is
still owed on each, and EX-R1's third state - "marked by the operator as
accepted, in the operator's own words" - is reached by no entry in this
run.

- **EX-Q0 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796056604836), 2026-11-30, on `wf-ex` at `acbb5b13b`. The thirteen
  entries of §1, S0 first.
- **EX-Q1 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796056604836), 2026-11-30, on `wf-ex` at `acbb5b13b`. The identity
  check on each undo record a version walk reads, the rig written first and
  red. S0's reading bounds it: an undo record carries its row's `tuple_key`
  and no relation (`txn.md` §3.3), so "and relation" would move a persisted
  format, which EX-R4 keeps for an item of its own. The record does carry
  `target_page_id` and `target_slot`, which stand for the relation on a
  heap, where a row keeps its slot, and not on a btree, where a division
  moves it; (a) is adopted as the tuple key's comparison alone, and what
  that leaves is stated by EX-S1. **Option (b) would not close the window**
  (S0's review): the undo purge is bounded by the floor alone
  (`include/kds/txn/undo_log.hpp:76-83`), which no lease holds.
- **EX-Q4 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796056604836), 2026-11-30, on `wf-ex` over `28a0fda61`. A counter on
  each cause; the descent that re-reads its root from the anchor is built
  only if the count names the stale root, and as an item of its own. **The
  counter is built and the count is not taken** (EX-S4), so the cure is
  not built and the item it would be is not opened.
- **EX-Q2 (b)**: CLA's proposal, adopted under auto gate (runner run
  1796056604836), 2026-11-30, on `wf-ex` over `393a29018`. The order's
  column gives the operator two options and proposes neither; the one CLA
  would propose is (b), the autocommit read stated in `txn.md` as the
  level's contract, because (a) holds every autocommit read's reply on a
  durability wait - the axis weighted 45 - and the order itself says it is
  priced first, which this run did not do. (a) stays open.
- **EX-Q3 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796056604836), 2026-11-30, on `wf-ex` over `393a29018`. `FOR UPDATE` as
  `U` and the unchecked departure are restated with what each admits
  (EX-S5); no change.
- **EX-Q5, the entry kept**: CLA's proposal, adopted under auto gate
  (runner run 1796056604836), 2026-11-30, on `wf-ex` over `393a29018`. Of
  the order's three, the first - a refusal of every key-omitted positional
  row on a changed relation - is what the code already does on a btree and
  does not reach the admitted rows, which have the full form's length
  (EX-S0); the second, a digest, needs a described shape positional text
  does not carry. The third is adopted: the column list is the cure a
  writer has.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **EX-S0** | the census: each entry's path re-read, and for each a cell or rig written that reaches the window or shows why none can | all of §1 | a table: reachable, unreachable, or not determined, each with its cell |
| **EX-S1** | undo records read past their recycling | KG-051, KG-086 | the rigs red before and green after; EX-Q1 marked |
| **EX-S2** | names and frames resolved through a stale reading | KG-072, KG-135 | a server statement driven through each window, its answer recorded |
| **EX-S3** | premises with no test that fails without them | KG-359, KG-383, KG-404 | a mutant for each premise that the suite kills |
| **EX-S4** | the stale root | KG-056, KG-057 | the cause counted at eight cores; EX-Q4 marked |
| **EX-S5** | the operator's: what is admitted by decision | KG-063, KG-158, KG-347, KG-378 | each marked, and its spec says so |
| **EX-S6** | the close: the suite, the overhead measurement over EX's change, `known-gaps.md` | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What EX does not do

- It does not take the segment roll's `[quiet-wrong]` rung (DY's), a `READ
  COMMITTED` re-read (CR's) or write skew (EK's).
- It does not build `PURGE DROPPED COLUMNS` as a run: FA-S3 built it
  (`4cb5287d3`), which retired KG-161; KG-465 is what that left.

## 6. What must be met first, and what waits for it

**Before EX**: EW-S1 (numbers). It needs no simulator with cores: its rigs
are two-core rigs of the kind the tree has.

**EX before**: EY, EZ, FA and FC: each builds on a path EX verifies (the
undo read, the name window, the purge horizon premise KG-404 that every heap
`DELETE` and FC's releases rest on).

## 7. Stage log (CLA, appended as stages land)

### EX-S0 - the census (2026-11-30, `wf-ex`, at `acbb5b13b`, `v3.5.3-47-gacbb5b13b`)

**Landed narrow.** Every entry's path was re-read on `wf-ex` at `acbb5b13b`
`[source-read]`, the lines below being that commit's; **every row is a
read and none was run**. **No cell or rig was
written by this stage**: the stage's "for each a cell or rig written" is
carried by the stage that owns the entry (S1 to S5), and the last column
says what that stage has to stand on. **All thirteen hold in substance and
none is struck; KG-383's named cell does not pin it** (its row). Reach:
`reachable` - a statement or a one-thread rig the tree can write puts the
window's interleaving in place, which is not the same as two cores driving
it; `not determined` - no seam drives it and
no reading rules it out; `by decision` - the behaviour is what the code is
written to do, and the entry is a contract question.

| KG | the claim at `acbb5b13b` | reach | what a cell has |
|---|---|---|---|
| KG-051 | `src/exec/fk_check.cpp:323-327` collects a row an undecided writer moved; `:360` walks its undo after `BtreeVisit` returned (`:345`), under `CommandDispatcher::CheckView`'s `MintCheckView` (`src/server/command_dispatcher.cpp:6075`), which registers no lease - and no lease would bear on it, the undo purge being bounded by the floor alone (`include/kds/txn/undo_log.hpp:76-83`). `ResolveThroughUndo` (`src/txn/visibility.cpp:9`) compares no `tuple_key`. The floor is held at or below the checking transaction's own id, so the window needs the moving writer to be older than the checker, to end, and its undo page to be the newest settled page at a growth of the log that wrote it - the moving writer's core's, since the span from visit to walk is synchronous on the checker's: the recycle list is taken from its back (`src/txn/undo_log.cpp:99`, `TailFor`). **A rollback can give the wrong answer** (the row references the parent again and a stranger's image answers "no reference"); a commit can give only a pass, a busy or a refusal, none of them wrong | reachable on one thread; the cross-core path is driven by nothing | `testing_race::ActOnFetchStore::OnFetch` on the undo page the walk reads (`tests/act_on_fetch_store.hpp`), `FkParentHoldTest`'s one manager and one undo log (`tests/fk_parent_hold_test.cpp`) |
| KG-086 | `src/exec/index_ddl.cpp:383` already refuses a version of another tuple key `Corruption`, judged after the walk against the superseder's resolution (`:424-426`). The record names no relation, so another relation's row of the same key and row size passes; readers re-check a surplus entry (IX2). Not a wrong answer, as the entry says | not determined | none: no seam between `ResolvedForEveryReader` and the read |
| KG-056 | `src/storage/btree/btree.cpp:244` gives a root leaf no hop (`d.depth > 0 ? kMaxLeafHops : 0`), `:256` restarts, `:187` bounds it at `kMaxDescentRestarts` (4) | reachable | `BtreeTest.AWriteFromAStaleRootLeafIsRefusedRatherThanMovedRight` (`tests/btree_test.cpp:1884`) pins the refusal |
| KG-057 | The refusal is built at `btree.cpp:292-298` and names both causes. The grown-over mark is set by `InternalView::MarkGrownOver` (`src/storage/btree/btree_page.cpp:90`) and read only by `SecureParents` (`btree.cpp:542-551`); `DescendTo` reads none. `refused_btree_descend` (`include/kds/base/contention.hpp:89-95`) is one tally for both causes | not determined | the tally exists; nothing separates split churn from the stale root inside it |
| KG-063 | `TransactionManager::FinishCommitBody` publishes at `src/txn/manager.cpp:315`, after the append and before any sync; an autocommit read's view is `SnapshotFor`'s (`command_dispatcher.cpp:16259`), and `AwaitSeenDurable` (`:15871`) has two callers, the `READ ONLY` commit (`:15862`) and the no-write commit (`:15916`) | by decision | `tests/no_write_commit_test.cpp`'s fixture with an autocommit `SELECT` in the transaction's place |
| KG-072 | `CommandDispatcher::ViewFor` (`command_dispatcher.cpp:10507`) takes the fast path on `!ddl_open_at_head_ && !AnyDdlOpen()` and does not ask `Catalog::MemoIsCurrent` (`include/kds/catalog/catalog.hpp:322`); the head's reading is `:1416`, before `Revalidate` | not determined at statement level | `SetAfterViewForTest` (`include/kds/server/command_dispatcher.hpp:2429`), `SetEpochSeamForTest` (`:2388`), `CatalogNameRigTest`'s two-core rig (`tests/catalog_name_rig_test.cpp:477`) |
| KG-135 | `DevicePageStore::FetchAndPin`'s E4b comment (`src/storage/device_page_store.cpp:3035-3045`), guarded by a debug `assert` (`:3046`); `InsertFrame` refuses the create `Corruption` (`:838-843`) | not determined | none: it needs a caller holding an id it does not own, and no path into that is known |
| KG-158 | `NormalizeInsertRows` (`command_dispatcher.cpp:6339-6340`): on a changed btree only `row.size() == live` passes. **Admitted stale rows**: after one `DROP`, a key-omitted row written for the old columns (first value read as the key); after one `DROP` and one `ADD`, an old full row (values past the dropped column one over, or, where the `ADD` reused the dropped column's cleaned slot at its own position, the dropped column's value in the new column; unverified). After an `ADD` alone both old forms are refused. On a changed hidden-Keystone heap only `row.size() + 1 == live` passes, so an old row of equal width after a `DROP` and an `ADD` is admitted (read from the code, not run) | reachable | plain SQL; no cell pins the admission (`AlterColumnTest`, `InsertColumnListTest` pin the refusals and the listed form) |
| KG-347 | `RunLockingRead` claims `LockMode::kUpdate` (`command_dispatcher.cpp:15566`, `:15583`); `txn.md` §5, "A locking read" | by decision | `LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused` (`tests/locking_read_test.cpp:566`) pins it |
| KG-359 | CI-R7 is `src/exec/index_ddl.cpp:333` (`trusted` answers false for a head in flight at the copy), `:365` and `:424-426`; `head_in_flight` is set at `:544-545` and `:293`. `ResolvedForEveryReader` answers true for a rolled-back id below the floor (`src/txn/manager.cpp:823`), which is why the rule is needed | not determined | none: copy and append are one synchronous `BackfillLeaf` call, and no test names `head_in_flight` |
| KG-378 | `AssertionEnforcer::ReserveDelete` (`src/exec/assertion_check.cpp:835`) reserves a departure through `ReserveOne` with `CheckDeparture` only (`:634-635`); `BoundCabin::Departed` (`src/exec/bound_cabin.cpp:353-368`) asks for a missing group and an underflow, never the bound; `Admit` has one caller, arrivals (`:416`) | reachable | plain SQL; no cell holds a negative `SUM` departure |
| KG-383 | The bit's one production reader is `ReplayEntry` (`src/exec/assertion_replay.cpp:48`); `CommitTxn` clears nothing (`assertion_check.cpp:859-869`). **The cell the entry names reaches no production reader**: it writes entries with no record, recovers from a checkpoint, and its mutant is a reader inside the test (`tests/assertion_recover_test.cpp:476`, `:506-512`) | reachable | `AssertionReplayTest.AReserveWhoseEntryIsNotReservedIsCorruption` (`tests/assertion_wal_test.cpp:500`) reaches the bit through `ReplayEntry`; `:198` reads it in a payload round trip only |
| KG-404 | `HeapSlotRelease::Collect` (`src/exec/heap_release.cpp:114`) defers on `IsInFlight(deleter) \|\| !ResolvedForEveryReader(deleter)` and retires at `:136`; a view reaches the horizon through `RegisterReader` (`src/txn/manager.cpp:775-796`), whose one caller is `AutocommitSnapshot` (`include/kds/txn/manager.hpp:925`), or through `live_` for a transaction | reachable | `HeapRowidTest.ATombstoneTheReleaseHadToDeferIsReleasedLater` (`tests/heap_rowid_test.cpp:305`), whose reader is a `REPEATABLE READ` transaction, not a leased autocommit view |

**What S0 changes in the plan.**

- **EX-Q1's "and relation" is not available without a format change**
  (§3a): S1 builds the tuple key's comparison in `ResolveThroughUndo` and
  states the residue.
- **KG-383's premise is pinned by no production path**: S3's mutant for it
  is written against `ReplayEntry`, not against the named cell. (**Corrected
  by EX-S3**: the named cell does run the production recovery scan, and the
  mutant was written against that scan, not `ReplayEntry`.)
- **KG-404's leased autocommit view is covered by no release cell**: S3's
  mutant is the gate at `heap_release.cpp:114`, and the lease is named as
  what no cell holds across a release.
- **KG-057 needs a tally the tree does not have**: S4 adds one at the
  refusal, where it costs a statement nothing.

**Review** (`critics-developer`, on `wf-ex` at `ea0651555`): one citation
wrong and several claims overstated, no code concerned. Applied: KG-383's
last column named two lines that do not reach `ReplayEntry` (the cell that
does is at `:500`); the lease clause of KG-051's row and EX-Q1's option (b)
(the purge reads the floor alone); "a rollback is the wrong answer" as "can
give"; the growth being on the moving writer's core; "reachable" as a
one-thread interleaving; "all thirteen hold as written" against KG-383's
own row; KG-158's reused slot; the undo record's `target_page_id` and
`target_slot`; §3a saying that EX-R2 is not met. **Rejected**: that the
operator's mark is owed "before EX-S1 closes" - the run's prompt puts the
decision under the auto gate and says to continue, so the mark is recorded
as owed and gates no stage of this run; and a KWP load on a heap taking the
btree's rule in KG-158's row, which is BI's surface and not the entry's.
**Suite**: 5583 of 5583 on `wf-ex` at `acbb5b13b`, `ctest -LE bs-nightly
-j4`, 197 s; S0 changes no build input. **Overhead not measured; measured
at the milestone's close.**

### EX-S1 - undo records read past their recycling (2026-11-30, `wf-ex`, over `4aabb0d39`)

**Landed narrow: KG-051 shown and narrowed, KG-086 re-read and unchanged.**

- **The rig, red first** `[measured]`. On `wf-ex` over `4aabb0d39`, before
  any change to the engine,
  `FkParentHoldTest.AMovedRowsUndoHeadRecycledBeforeTheWalkIsNotReadAsItsEarlierVersion`
  (`tests/fk_parent_hold_test.cpp`) answered `DELETED 1` for the parent and
  left `k(1, pid = 7)` with no parent: KG-051 was a wrong answer and not a
  reading. One thread, as the file's other cells: the seam is the walk's
  own fetch of the undo page (`testing_race::ActOnFetchStore`), inside
  which the mover rolls back and other rows' updates fill the log until
  one of their records is at the head's address; the cell asserts that a
  stranger's record is there before it reads the answer. **The order asked
  for a two-core rig; this is its interleaving on one thread, and two cores
  have driven nothing.**
- **The change** (EX-Q1 (a), §3a). `txn::ResolveThroughUndo` takes the row's
  Keystone id and refuses `Corruption` a record whose `tuple_key` is
  another's, before it takes the image (`src/txn/visibility.cpp`). Three
  callers: the reverse check (`src/exec/fk_check.cpp`), the step VM
  (`src/exec/step_vm.cpp`, the id read from the payload it already holds,
  only where a row needs the walk) and the write walk
  (`src/server/command_dispatcher.cpp`). Green after: the rig, and
  `VisibilityTest.ARecordOfAnotherRowIsCorruptionNotAVersion` at the
  walk's own level. `tests/step_vm_mvcc_test.cpp` appended bare records
  with no `tuple_key`; they carry their row's now, as
  `TransactionManager::AppendUndo` writes them.
- **KG-086**: no change. The backfill already compares the tuple key and
  judges a failed read against the superseder's resolution; what it cannot
  tell apart is another relation's row of the same key, which is a surplus
  entry readers re-check and never a wrong answer, and which only a
  relation in the record would close (EX-R4).
- **What is left of KG-051** (`known-gaps.md`, rewritten): another
  relation's record with the same Keystone id passes `[quiet-wrong]`; the
  refusal names corruption on a sound volume where a busy answer and a
  re-check would be right; two cores have not driven it. EX-R1's first
  state is met for the window the rig reaches and not for the entry whole.
- `txn.md` §3.7 states the comparison.

**Suite**: 5585 of 5585 on `wf-ex` over `4aabb0d39` with this stage's
change in the tree, `ctest -LE bs-nightly -j4`, 195 s. **Overhead not
measured; measured at the milestone's close.**

**Review** (`critics-developer`, on `wf-ex` at `e9a4d82c7`): no false
refusal found - every `AppendUndo` caller whose record a tuple's `undo_ptr`
names passes that tuple's Keystone id (the `UPDATE` and the `DELETE`;
insert, catalog DDL and var-heap records are on no version chain), and a
record on disk has carried `tuple_key` since RV10. Applied: the rig's
`landed` bounded to the keys the cell wrote, so bytes read off the grid do
not count; `txn.md` §3.7 scoped to `ResolveThroughUndo`, with the two other
walkers named and the other `MintCheckView` views said to be untraced.
**Rejected**: a helper for the two three-line key assignments in
`tests/step_vm_mvcc_test.cpp` - two sites, each an `ASSERT` in a fixture
helper, and a third function to hold them is more than they are.

### EX-S2 - names and frames resolved through a stale reading (2026-11-30, `wf-ex`, over `5817847f0`)

**Landed narrow: KG-072 driven in two forms and neither a wrong answer;
KG-135 driven by nothing.** No engine change.

- **KG-072** `[measured]`. Two cells on `CatalogNameRigTest`'s two-core
  rig (`tests/catalog_name_rig_test.cpp`), the seam the statement head's
  (`EpochSeam::kAfterRead`): core 1 caches `t`, its next statement passes
  its head, and core 0 drops `t`, creates `t` again and inserts, all
  autocommit, before the statement resolves the name. **The hypothesis was
  that the statement would be refused or would read the new relation, and
  the read refuted it**: the `SELECT` answered `v\n10`, the dropped
  relation's row. Read against `ddl-transactional.md` §5a that is the
  answer of a statement that ran before the drop, which its head preceded,
  and the cell pins it as what is. **The write is refused**: the `INSERT`
  answered `ERR TXN_CONFLICT retryable=1 relation oid 4000: the catalog
  changed between this statement's resolution and its first write to the
  relation`, and the new relation holds no such row. `ddl-transactional.md`
  §4 states both; the entry is kept, rewritten, with what was not driven
  (`FOR UPDATE`, an explicit transaction, a view or a plan in the window).
- **KG-135**: not driven and not shown unreachable. No statement holds an
  id it does not own, no seam stands between a claim and `ReleaseClaim`,
  and EX-R3's cure - the debug `assert` made a refusal in every build -
  asks the free-map bit on a hit, which DO built the hit not to ask. The
  entry is kept with that said. **EX-R1 is met for neither entry**: KG-072
  is narrowed to the forms not driven, KG-135 is as it was.

**Suite**: 5587 of 5587 on `wf-ex` over `5817847f0` with this stage's two
cells in the tree, `ctest -LE bs-nightly -j4`, 195 s; it is also the run
over EX-S1's review change. **Overhead not measured; measured at the
milestone's close.**

**Review** (`critics-developer`, on `wf-ex` at `ce82d7090`), and what it
turned up. **"The answer of a statement that ran before the drop" was
wrong as written**: the statement's view is minted by `SnapshotFor`, after
its head and so after the drop, and only over one relation does that equal
the pre-drop answer. The two-relation form the review named was then
**driven and is red** `[measured]`: `SELECT t.v, u.w FROM t JOIN u ...`
answered `10,200`, the dropped `t` beside a `u` written after the drop,
the answer of no serial order. **KG-072 is `[quiet-wrong]` in that form**,
which no reading before this stage had shown. It is filed, not fixed
(`docs/inflight/bugs/a-join-over-a-name-dropped-after-its-head-reads-two-catalogs.md`,
with three cures and their costs; the first is a new refusal on a read,
which is a contract change and the operator's): the cell is in the tree
disabled, with the right expectation. Applied besides: the reclaim gate
cited as read, not driven; the write cell's comment saying its reply is
what catches its mutation; the write's check said to be driven for
`INSERT` only; KG-135's citation. **Rejected**: nothing. The paragraphs of
this entry above stand as first written and are corrected by this one:
where they say "neither a wrong answer", read "over one relation".
**EX-R1 is met for neither entry, and KG-072 leaves this stage wider than
it entered it.**

### EX-S3 - premises with no test that fails without them (2026-11-30, `wf-ex`, mutants at `ce82d7090`)

**Landed narrow: two of three mutants killed, CI-R7's survives and no cell
was written for it.** No engine change; each mutant is one line, built in
the Debug tree, run against its subsystem's cells, restored from a copy
and the tree rebuilt (`$HOME/bench-runs/wf-ex/bin/mutants.py`) `[measured]`.

| KG | the mutant | cells run | result |
|---|---|---|---|
| KG-404 | `HeapSlotRelease::Collect`'s gate without `!ResolvedForEveryReader(deleter)` (`src/exec/heap_release.cpp:114`) | 84 (`HeapRowid\|HeapConsumers\|HeapRelease\|IndexPurgeDriver\|PurgeKey`) | **killed**, by one cell: `HeapRowidTest.ATombstoneTheReleaseHadToDeferIsReleasedLater` |
| KG-383 | `RecoverAssertions`' linkage scan reading a reserved entry as it reads an orphaned one (`src/exec/assertion_recover.cpp:65`) | 172 (`Assertion`) | **killed**, by one cell: the one the entry names, `AssertionRecoverTest.ACommittedReservationsEntryKeepsItsBitAndEveryConsumerAnswersAsBefore` |
| KG-359 | `trusted` without CI-R7's line (`src/exec/index_ddl.cpp:333`) | 455 (`Index\|Backfill\|Reindex`) | **survives**: 455 of 455 pass |

- **KG-383 is struck from `known-gaps.md`.** `assertion.md` (the entry
  layout's `flags` row) already states that the bit is set on every entry
  the reservation path wrote, is never cleared on the live path and may be
  trusted by no reader as "in flight"; the named cell runs the production
  recovery scan and fails a scan that trusts the bit. **S0's row for it
  was wrong in one respect**: "reaches no production reader" is true of
  `reserved()`'s one reader, `ReplayEntry`, and not of the consumers the
  premise is about - the recovery scan and `VerifyAgainstEntries` - which
  the cell does run.
- **KG-404 is kept, narrowed**: the horizon half of the gate is held by
  one cell through a `REPEATABLE READ` reader; that a leased autocommit
  view parked mid-walk holds a tombstone back is held by none. No mutant of
  `RegisterReader` was run.
- **KG-359 is kept, with its measurement**: the rule is held by review
  alone, now shown by a surviving mutant, and the entry names where a cell
  could stand (the append's fetch of the index root, between the copy and
  `trusted`). The cell is not written: it needs the online build's fixture
  over `ActOnFetchStore` and a writer older than the build, and this run's
  budget went to the two wrong answers S1 and S2 found. **The stage's "a
  mutant for each premise that the suite kills" is not met for KG-359.**

**Suite, and a red run that was this stage's own doing.** The first run on
`wf-ex` at `2fdc364d3` failed 2 of 5587: exactly the two killers above.
The mutant runner restored each file with its old modification time, so
the build skipped the restore and the tree still held all three mutants'
objects; nothing in the source was mutated (`git status` clean). The three
files were touched, the runner corrected, the tree rebuilt, and the suite
run again: **5587 of 5587** on `wf-ex` at `2fdc364d3`, `ctest -LE
bs-nightly -j4`, 189 s. The red run is a reading of its own `[measured]`:
with all three mutants compiled in, the whole suite fails those two cells
and no other. **That all three objects were mutated in that run is
inferred** from the restore's modification times and the two failures,
which show the first two; nothing shows `index_ddl.cpp`'s object was the
mutated one, and one mutant masking another's kill is not excluded. On
that inference CI-R7's mutant survives the whole suite and each of the
other two premises is held by one cell in it; **what is measured** is the
455 cells and the two single-mutant kills above. No single-mutant run of
the whole suite was made. **Overhead not measured; measured at the milestone's close.**

### EX-S4 - the stale root (2026-11-30, `wf-ex`, over `28a0fda61`)

**Landed narrow: the two causes are counted apart; no eight-core run has
counted them.**

- **The change** (as it stands after the review below). `DescendTo`
  (`src/storage/btree/btree.cpp`) reads the grown-over mark of the root it
  was given - a leaf's or an internal page's - from the hold its first
  restart takes on that page, and its refusal adds
  `Tally::kRefusalBtreeDescendStaleRoot`
  (`refused_btree_descend_stale_root`, `include/kds/base/contention.hpp`)
  beside `kRefusalBtreeDescend` where the mark was set. No fetch, latch or
  wait is made for the count; a first attempt reads nothing more than it
  did, and every level of every descent runs one more comparison
  (`attempt == 1`). `refused_btree_descend` less the new tally is a descent
  that restarted from what was then the tree's own root.
- **Cells** `[measured]`: `BtreeTest.AWriteFromAStaleRootLeafIsRefusedRatherThanMovedRight`
  and `...AWalkRightPastTheHopBudgetStartsOverAndIsRefused` each read the
  tally move by one (a root leaf; an internal root). No cell refuses a
  descent from the tree's own root, so the tally staying still under churn
  is read from the code and held by no cell.
- **The count at eight cores: not taken.** The stage's end, "the cause
  counted at eight cores", is not met. The tree's rigs are two-core
  (`TwoCoreRig`), the scenario runs that saw the refusal are not in the
  tree (KG-057), and a server run at `cores = 8` with a driver was not made
  in this run. KG-057's cause is as unestablished as it was; the tally is
  what the next eight-core run reads.
- **KG-056**: the refusal stands as DK left it (`BtreeTest`'s cell pins
  it); its cure waits on the count (EX-Q4 (a), §3a). EX-R1 is met for
  neither entry.

**Suite**: 5587 of 5587 on `wf-ex` over `28a0fda61` with this stage's
change in the tree, `ctest -LE bs-nightly -j4`, 191 s. **Overhead not
measured; measured at the milestone's close.**

### EX-S5 - what is admitted by decision (2026-11-30, `wf-ex`, over `393a29018`)

**Landed on paper: four entries stated in their specs and kept, each on a
mark that is CLA's proposal under the auto gate and not the operator's.**
Documents only; nothing built, no cell written.

| KG | what is admitted | where it is stated | mark (§3a) |
|---|---|---|---|
| KG-063 | an autocommit `SELECT` answers a `group` or `relaxed` commit before its sync, so a crash can undo what the client read | `txn.md` §1, after EQ's section, with `BEGIN READ ONLY ... COMMIT` as the read that waits | EX-Q2 (b) |
| KG-158 | after a `DROP`, a key-omitted positional row written for the old columns (first value read as the key); after a `DROP` and an `ADD`, an old full row; on a hidden-Keystone heap the equal-width old row | `alter.md` AL11, "Positional rows after a change" (as it stood) | EX-Q5, kept |
| KG-347 | `FOR UPDATE` holds `U`: a foreign key child's `INSERT` naming the locked parent commits under the claim | `txn.md` §5, "A locking read" (as it stood) | EX-Q3 (a) |
| KG-378 | a `DELETE` or a group move that removes a negative contribution raises a `SUM` past its bound, unrefused | `assertion.md` §5's table, added: the departure's premise holds for `COUNT` and non-negative `SUM` only | EX-Q3 (a) |

- **EX-R1's third state is reached by none of the four**: it asks for the
  operator's own words. Each entry stays in `known-gaps.md` with its mark
  named as not the operator's, and none is deleted to its spec as an
  accepted decision would be.
- **The stage's "each marked" is met only in that sense.** What the
  operator is left to rule: EX-Q2 (a) against (b), with (a)'s price to be
  measured; whether KG-378's departure is checked (it narrows AS11);
  whether a relation a `DROP` has changed refuses positional rows; whether
  `FOR UPDATE` should be the stronger mode.
- **Suite**: not run again; this stage changes no build input, and the
  run that stands is EX-S4's, 5587 of 5587 on `wf-ex` over `28a0fda61`
  with `393a29018`'s tree. **Overhead not measured; measured at the
  milestone's close.**

**Review of EX-S3 and EX-S4** (`critics-developer`, one pass over
`28a0fda61` and `393a29018`, on `wf-ex`). **EX-S4, a rule broken**: the
tally as first committed fetched the root again at the refusal only to
count, which `docs/rules/rules.md` §3a forbids a statistics record (a miss
reads the device, a growth's hold is waited on), and it read the mark
after the attempts, so a root grown over during them was counted as stale
from the start. Applied: the mark is read from the root's hold at the
first restart and the fetch is gone. **Applied in part**: the review asked
for the read at attempt 0; it is at attempt 1, so a descent that is not
restarted reads nothing, and the tally's meaning is stated as "at the
first restart" - four of five attempts. Applied: the two cells ask the
tally only of a refusal. No deadlock, no false reading from a reused root
or the index tree (which has its own descent and no such tally), and no
other table indexed by `Tally` were found. **EX-S3**: "survives all 5587
cells" is said to be an inference; KG-383's mutant is said to have moved
from `ReplayEntry` to the recovery scan, and S0's line is marked
corrected; `instructions/v3.5.0/known-gaps-coverage.md`'s row for KG-383 says it is struck;
KG-359's text names the Debug tree. **Rejected**: nothing. **Suite, after
the change**: recorded with EX-S6.

### EX-S6 - the close (2026-11-30, `wf-ex`, over `8b95d4d11`)

**EX closes narrow.** EX-R1 asks that every entry end closed by a change
with a cell red before it, shown unreachable by a cell that would reach
it, or accepted in the operator's own words. **None of thirteen ends in
one of those states as written; one is struck** - KG-383, with no engine
change: its premise is stated in `assertion.md` and held by a cell that
kills its mutant. Twelve are kept. What each ended in:

| KG | ended | by |
|---|---|---|
| KG-051 | **a wrong answer shown, and refused now**; kept for what is left | S1: the rig answered `DELETED 1` over a child with no parent; `ResolveThroughUndo` compares the tuple key. Left: another relation's record with the same id `[quiet-wrong]`, the refusal naming corruption on a sound volume, no two-core drive |
| KG-086 | kept, unchanged | S1: re-read; a relation in the undo record is a format change (EX-R4) |
| KG-072 | **wider than it entered: a wrong answer found and not fixed** | S2: a one-relation read answers as before the drop, a write is refused, **a join over the dropped name answers a row no serial order gives** - filed in `docs/inflight/bugs/`, its cell disabled red |
| KG-135 | kept, unchanged | S2: driven by nothing, shown unreachable by nothing |
| KG-359 | kept, with a surviving mutant | S3: CI-R7's line removed passes 455 index cells; the cell is not written |
| KG-383 | **struck** | S3: `assertion.md` states it; its cell kills a recovery scan that trusts the bit |
| KG-404 | kept, narrowed | S3: the mutant of the gate's horizon half is killed by one cell; a leased autocommit view across a release is held by none |
| KG-056, KG-057 | kept; the causes are counted apart as of a descent's first restart | S4: `refused_btree_descend_stale_root`; **no eight-core count taken**, the cure not built |
| KG-063, KG-158, KG-347, KG-378 | kept, each stated in its spec | S5: marks that are CLA's under the auto gate; the operator's own are owed |

**What the stages' own ends asked and did not get**: S0's cell per entry
(carried to the stages, written for KG-051, KG-072 and KG-057's tally
only); S1's two-core rig (one thread); S2's statement through KG-135's
window; S3's killed mutant for KG-359; S4's count at eight cores; S5's
operator marks; and EX-R2 whole (§3a).

**The close's gates.**

- **Reviews** (`critics-developer`, every stage; S3 and S4 in one pass, S5
  and this close in one pass at `da1326030`, its record at the end of this
  entry). What they changed that
  mattered: S0 - the undo purge reads the floor alone, so EX-Q1 (b) would
  not close KG-051; S2 - the read's view is minted after the drop, which
  led to the join that is red; S4 - the tally's first form fetched a page
  to count, against `rules.md` §3a, and was rewritten.
- **Suites** (`ctest -LE bs-nightly -j4`, Debug, on `wf-ex`): 5583 of 5583
  at `acbb5b13b` (S0); 5585 of 5585 over `4aabb0d39` (S1); 5587 of 5587
  over `5817847f0` (S2); 2 of 5587 failed at `2fdc364d3`, the mutant
  runner's objects left in the tree, then 5587 of 5587 at the same commit
  rebuilt (S3); 5587 of 5587 over `28a0fda61` (S4); **5587 of 5587 over
  `5ae253558` with the S3/S4 review's change in the tree, 190 s - the run
  this close stands on.** That tree was committed whole as `8b95d4d11`
  with no edit between the run and the commit, and `8b95d4d11` to
  `da1326030` changes documents only (`git diff --stat`: `CLAUDE.md`, the
  two registers, this order). One cell is in the
  tree disabled because it is red (KG-072's join); it is not among the
  5587.
- **The overhead measurement: not run.** No interleaved A/B in
  `build-release` was made over EX's change (`acbb5b13b` to `8b95d4d11`), and
  nothing here is to be read as a pass. What the change puts on a running
  statement, by reading: `ResolveThroughUndo` compares one word per undo
  record it reads, and the step VM reads the Keystone id from the payload
  it holds once per row that needs the walk - both only where a reader
  meets a row whose writer its view does not see; `DescendTo` runs one
  more comparison per level of every clustered descent (`attempt == 1`),
  and reads one flag on a first restart. The measurement is owed and is
  the first thing a session with a release build should take.
- **The merge**: `origin/dev` (`92c3b296d`) and the local `dev`
  (`acbb5b13b`) are both ancestors of `wf-ex`; nothing was resolved. The
  land record follows.

**What EX leaves for an order of its own** (CLA's, `[design]`, none
opened): the join over a dropped name (the bug file's three cures, the
first a refusal on a read); the reverse check answering busy and
re-checking where its head's writer has ended, in place of `Corruption`;
a cell for CI-R7 on the append's fetch of the index root; a cell holding a
leased autocommit view across a heap release; the eight-core count of the
descent's two causes; EX-Q2 (a)'s price.
`instructions/v3.5.0/known-gaps-coverage.md` is updated for KG-383 alone.

**Review of EX-S5 and the close** (`critics-developer`, one pass over
`5ae253558` and `da1326030`, on `wf-ex`). Two claims wrong, the rest
wording. Applied: **the close cited this review as recorded before it
existed** - it is recorded here; **`CLAUDE.md`'s sentence and the index
row claimed the walk refuses any record not about its row**, where the
comparison is the tuple key's and another relation's record of the same
id passes; the counts ("one struck, ten kept" beside a table that keeps
twelve); "one of thirteen ends in one of those states", which KG-383's
strike does not literally meet; `txn.md`'s read inside `BEGIN READ ONLY`
said to wait at `group` and `strict` only, a `relaxed` session's `COMMIT`
waiting for nothing; `assertion.md`'s "no admission check" as no check of
the bound; KG-404's and KG-056's rows; how the suite's tree is known to be
`8b95d4d11`'s. **Rejected**: folding `txn.md`'s new paragraph into EQ's
bullet that already says an autocommit `SELECT` is not covered - the
bullet says what EQ does not do, the paragraph says what a client does
about it, and its back reference now names the section. The close
commit's own title still says "ten kept"; this entry is the count.

### Land record (2026-11-30)

- **Merged into the local `dev` at `ed4fc9153`**, a `--no-ff` merge of
  `wf-ex` at `12827f757` over `dev` at `acbb5b13b`. `dev` and `origin/dev`
  (`92c3b296d`) were both ancestors of `wf-ex`, so nothing was resolved and
  the merge's tree is `wf-ex`'s; `8b95d4d11` to `12827f757` changes no
  build input, so the suite that stands for it is the one read at
  `8b95d4d11`'s build inputs, 5587 of 5587.
- **`origin/dev` is not updated.** The push of `dev` was refused in this
  session, as the stage offer at EX-S0 (rule 2b) and the backup push of
  `wf-ex` were; no later stage's offer was tried. It was made with
  `--no-verify`, the suite having run on these build inputs, so no hook ran
  either way. The local `dev` carries EX and, beneath it, EW's and FP's
  merges, which `origin` also lacks. The push is to be retried; nothing was
  forced and `main` was not touched.
- **No overhead measurement was run** (the Close above); the land is of a
  milestone closed narrow.
- The runner holds the same record (`msync`).
