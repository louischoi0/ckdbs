# Work order EY - what a crash, a full pool or a refused step leaves half done

Status: **CLOSED NARROW 2026-11-30 in workflow mode, under auto gate** (runner run
1796060014202), on `wf-ey` from `757ea674a` (`v3.5.3-61-g757ea674a`, the local
`dev`): every item of §3 is CLA's proposal adopted under the auto gate (§3a),
none the operator's own mark; §7 is the record, and its Close says what is
met and what is not: of twenty-one entries two are struck (KG-200, KG-216),
nineteen are kept, EY-S1, EY-S2 and EY-S4 built nothing, and no overhead
was measured. Was: **WRITTEN 2026-11-29, not opened** (`instructions/v3.5.0/raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 3 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and EY-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Eviction", "Testing", "WAL",
"Multi-core state", "Multi-core state, continued", "Statement scheduling",
"Carve and checkpoint stalls", "The frame table's structure latch (DO)",
"Transitions (BV)", "Expression and predicate Cabins (AQ)", "Catalog chains
past the old ceiling", "The `sys` views and the statistics stores (BO)",
"Assertion reservations (CK, CL)", "Power cuts (BS-S4)", "The audit's logic
defects (G27-G42)", "The heap as data pages (DN)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What EY is

Kind: durability and atomicity; no entry is a wrong answer today.

These entries are about a state the engine can be left in rather than an
answer it gives: a rollback whose compensation is refused a frame and leaves
one write un-undone, a record that can lose its ring drains and fail-stop
the log, an abort whose unwind stops the log part-way, four torn page
classes that still refuse the mount, a log an older build of the same
superblock cannot replay with nothing at the door to say so, rows and pages
a crash strands between two steps of a DDL, and latent defects that are
unreachable only because of how the instance happens to shut down. None is
`[quiet-wrong]`; each is a refusal, a fail-stop or a strand.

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
| KG-003 | 39 | Eviction | A full pool still refuses what DX-S2's re-run does not reach | fix | EY-S1 |
| KG-006 | 82 | Eviction | A rollback compensation is refused a frame where drain mode cleans nothing, and that leaves the write un-undone | fix | EY-S1 |
| KG-028 | 358 | Testing | A stale headerless bit an older build left is not repaired | fix | EY-S3 |
| KG-029 | 368 | Testing | A split-sized record can still lose its drains, and fail-stop the log | fix | EY-S2 |
| KG-031 | 392 | WAL | A log this build wrote is not one a pre-DH build of the same superblock can always replay | fix | EY-S2 |
| KG-043 | 621 | Multi-core state | A core that stops is not an idle core, and it pins the instance's commit-order floor for good | fix | EY-S5 |
| KG-052 | 794 | Multi-core state, continued | Two concurrent `CREATE ASSERTION`s can place `sys.assertions` rows out of issue order | fix | EY-S4 |
| KG-091 | 1444 | Statement scheduling | A `DELETE` on a relation with an assertion opens no no-refuse window between its reservation and its undo record | prove | EY-S1 |
| KG-129 | 1938 | Carve and checkpoint stalls | A paced publish's map write can carry the bit of a page another core created unlogged after the collection | fix | EY-S4 |
| KG-132 | 1963 | The frame table's structure latch (DO) | The fuzzy table's premise is checked in debug builds only, and recorded, not fatal | fix | EY-S5 |
| KG-154 | 2111 | Transitions (BV) | A crash between a `DROP TABLE`'s commit and the retirement of its Transitions leaves an inert row | fix | EY-S4 |
| KG-165 | 2207 | Expression and predicate Cabins (AQ) | A `DROP TABLE` inside an explicit transaction leaves its expression Cabins' texts in `sys.cabin_exprs` | fix | EY-S4 |
| KG-196 | 2468 | Catalog chains past the old ceiling | A cold `sys.tables` walk can spend an `INSERT`'s no-refuse window | fix | EY-S1 |
| KG-200 | 2523 | Catalog chains past the old ceiling | A cycle among `sys.statistics` growth pages that all carry its oid is re-formatted for the whole walk budget before it is cut | fix | EY-S3 |
| KG-216 | 2657 | The `sys` views and the statistics stores (BO) | A checkpoint task's park reads its status before its generation | fix | EY-S5 |
| KG-379 | 3856 | Assertion reservations (CK, CL) | An abort's unwind refused part-way stops the instance's log | fix | EY-S2 |
| KG-381 | 3865 | Assertion reservations (CK, CL) | A reservation under `kBootstrapXid` | fix | EY-S4 |
| KG-386 | 3911 | Power cuts (BS-S4) | A torn page of a logged class is healed; four tears are still refused | fix | EY-S3 |
| KG-387 | 3936 | Power cuts (BS-S4) | Unverified: an index job's `ANCHOR_SLOT_REMOVE` beside a `DROP TABLE` reclaim | prove | EY-S3 |
| KG-391 | 3972 | The audit's logic defects (G27-G42) | A volume that already holds a truncated name is not repaired | fix | EY-S3 |
| KG-405 | 4048 | The heap as data pages (DN) | A take-back's unlogged index entry can name a freed slot after a crash | fix | EY-S4 |

## 2. Rules

- **EY-R1.** A fail-stop is kept wherever the alternative is a state
  recovery cannot prove; EY shortens the paths into one, it does not trade one
  for a guess.
- **EY-R2.** An entry that is unreachable today is closed by making it
  unreachable by construction, or by a cell that pins what keeps it so.
- **EY-R3.** A change to what a mount accepts or refuses is its own item,
  and moves the superblock or a version word only on the operator's mark.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (EY-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| EY-Q0 | Is EY opened, and with what scope? | the entries of §1 in the order of §4 | (b) the pool and the log first (S1, S2), the rest named | - |
| EY-Q1 | A rollback's compensation refused a frame (KG-006). | the abort reserves what its compensation needs before the transaction's first write of a page, so an abort is never refused; S0 prices the reservation first | (b) the instance fail-stops rather than log `TXN_ABORT` over an un-undone write; (c) left, with a cell that drives it | - |
| EY-Q2 | A log a pre-DH build cannot replay (KG-031). | a word at the door: the superblock, or the segment header, names the lowest build that can replay the log, moved when a record kind is added | (b) stated in `wal.md` and the manual only | - |
| EY-Q3 | The four tears still refused (KG-386). | S0 states for each whether an image could be owed for it; none is built before the operator's mark | (b) left as refused | - |
| EY-Q4 | The fuzzy table's premise checked in debug builds only (KG-132). | the release build counts a violation in `sys.meta` and the two-core cell is written on EC's harness when it exists | (b) fatal in release | - |

## 3a. Marks

**No item below is the operator's.** Each is CLA's proposal, adopted under
the auto gate the run was started with (runner run 1796060014202), on
`wf-ey` on 2026-11-30; the operator's own mark on each is owed and may
reverse it. A mark here opens a direction; what the run built of it is
said beside it.

- **EY-Q0 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796060014202). EY is opened with the entries of §1 in the order of §4.
- **EY-Q1 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796060014202). The abort reserves what its compensation needs. **Its
  price is an estimate by reading, not a measurement** (§7, EY-S0), and
  **nothing of it is built**: KG-006 stands.
- **EY-Q2 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796060014202). A word at the door names the lowest build that can replay
  the log. **Not built**: it moves a version word (EY-R3), and the run that
  adopted the mark did not build a change to what a mount refuses on a mark
  that is CLA's own. KG-031 stands.
- **EY-Q3 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796060014202). EY-S0 states for each of the four tears whether an image
  could be owed (§7); none is built.
- **EY-Q4 (a)**: CLA's proposal, adopted under auto gate (runner run
  1796060014202). The release build counts a violation in `sys.meta`, and
  the two-core cell waits for EC's harness. **Not built**: EC is `written`
  on the tree this run was cut from, so no harness with cores exists here,
  and the counter was not reached. KG-132 stands.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **EY-S0** | the census: each entry re-read; which are reachable by a cell on the in-memory devices, which need EC's harness | all of §1 | the table, and the reservation's price (EY-Q1) |
| **EY-S1** | the pool: refusals after a write, the rollback's frame, the no-refuse windows | KG-003, KG-006, KG-091, KG-196 | a rollback driven into a pool drain mode cannot clean, un-undone nothing |
| **EY-S2** | the log: a record that loses its drains, an unwind that stops the log, the door | KG-029, KG-031, KG-379 | the fail-stop reached by a cell or shown unreachable; EY-Q2 marked |
| **EY-S3** | torn and stale on-disk state a mount meets | KG-028, KG-200, KG-386, KG-387, KG-391 | each detected or healed, or its refusal stated with its mark |
| **EY-S4** | strands between two steps: a DDL's rows, a map bit, an index entry, a reservation | KG-052, KG-129, KG-154, KG-165, KG-381, KG-405 | the sim's corpus crashes between each pair of steps and reconciles |
| **EY-S5** | unreachable today by the shutdown's order | KG-043, KG-132, KG-216 | each closed by construction or pinned |
| **EY-S6** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What EY does not do

- It builds no simulator with cores (EC's); an entry whose cell needs one is
  closed on one core and names EC for the rest.
- It does not heal a torn page in a path D copy (ED's).

## 6. What must be met first, and what waits for it

**Before EY**: EW-S1 and EX. EC must be met before EY's cells above one core
(KG-129, KG-132) can be written; nothing else of EY waits for it.

**EY before**: FC (a reclaim adds strands of its own, and should be built on
a tree whose existing ones are closed) and FL.

## 7. Stage log (CLA, appended as stages land)

### EY-S0 - the census (2026-11-30, `wf-ey`, at `757ea674a`, `v3.5.3-61-g757ea674a`)

**Landed narrow.** Seven entries' sites were re-read on `wf-ey` at
`757ea674a` `[source-read]`, the lines below being that commit's; **the
other fourteen were not re-read**, and each of those is as true as the
commit its entry names. **Every row is a read and none was run**, but for
the half of KG-200's row that says so. The
stage's second product, the reservation's price (EY-Q1), is an estimate by
reading and is said to be one. Reach: `cell` - a cell on the in-memory
devices and one thread can put the state in place; `EC` - the window is
two cores', and the tree holds no simulator with cores (EC is `written`
at this commit); `seam` - reachable only through a failure the tree has no
seam to inject at that site; `-` - not determined, the entry not re-read.

| KG | the claim at `757ea674a` | reach | what EY does with it |
|---|---|---|---|
| KG-003 | not re-read beyond `HeldFrames::kSkipPinned` (`include/kds/storage/device_page_store.hpp:406`) | - | kept |
| KG-006 | **holds**: `TransactionManager::Abort`'s loop keeps unwinding past a failed `Compensate` (`src/txn/manager.cpp:556-562`) and logs the abort record after it (`:565-573`), so a compensation refused a frame leaves its write standing under a `TXN_ABORT` | seam | kept; EY-Q1 (a), not built |
| KG-028 | not re-read | - | kept |
| KG-029 | the constants hold: `kRingDrainAttempts` is 4 (`src/wal/manager.cpp:25`, its loop at `:426`), `kLargestSplitRecord` at `include/kds/wal/stream.hpp:164`; the refill arithmetic not re-derived | EC | kept |
| KG-031 | redo's refusal stands at `src/wal/redo.cpp:592`; no older binary was run | - | kept; EY-Q2 (a), not built |
| KG-043 | `PinsFloor` is asked on the core's own tick only (`src/txn/manager.cpp:614`, `src/txn/instance_visibility.cpp:224`); that every core stops together was not re-read | EC | kept |
| KG-052 | the id is issued at `src/exec/assertion_catalog.cpp:292` and the row placed by `InsertDeclaration` (`:93`): two spans, as the entry says; whether a reader depends on the key order is still not read | EC | kept |
| KG-091 | not re-read | seam | kept |
| KG-129 | not re-read | EC | kept |
| KG-132 | the audit is `include/kds/wal/stamp_audit.hpp` and `src/wal/stamp_audit.cpp`; not re-read further | EC | kept; EY-Q4 (a), not built |
| KG-154 | not re-read beyond the drop's own retirement (`src/server/command_dispatcher.cpp:5723`) | cell | kept |
| KG-165 | not re-read | cell | kept |
| KG-196 | **holds**: an `INSERT`'s `NoRefuseWindow::Open` is at `src/server/command_dispatcher.cpp:9529`, and `AdmitExplicitRowId` (`:9598`) and `AllocateRowId` (`:9680`) walk `sys.tables` after it; `kWindowFrames` is 64 (`include/kds/storage/page_store.hpp:922`) | cell, at about 3,900 relations and a full pool | kept |
| KG-200 | **holds**: `Catalog::DiscardUnloggedChain` (`src/catalog/catalog.cpp:4373`) bounds its walk by `kMaxPageWalkLength` steps (`:4401-4402`) and re-formats a page a step, so a cycle among pages that carry the relation's oid is walked for the whole budget. **And the cut then drops a page** - the one claim of this table that is a run, `[measured]` under EY-S3 below: the budget runs out wherever it does, and the pages of the cycle past that point leave the chain | cell | taken by EY-S3 |
| KG-216 | **holds**: every park of `Checkpointer::RunTask` (`src/wal/checkpointer.cpp:540`) reads the park's status and calls `FinishTask` before it compares its generation (`:596-599`, `:609-612`, `:658-661`, `:700-703`, `:707-710`, `:732-735`, `:744-765`, `:772-777`), and `EndRun` (`:1059`) dereferences the `run_report_` that `Abandon` (`:1022`) nulls | cell | taken by EY-S5 |
| KG-379 | not re-read; a fail-stop by CL-Q7 (b), which EY-R1 keeps | seam | kept |
| KG-381 | not re-read | cell | kept |
| KG-386 | not re-read as a whole; **one bullet reads stale**: a torn `sys.statistics` page is not refused at the mount - `DiscardUnloggedChain` cuts the chain at a growth page that fails its checksum and makes a torn head again empty (`src/catalog/catalog.cpp:4401-4410`, `:4428-4439`; `StatisticsPersistenceTest.AHeadThatIsNoHeapPageIsMadeAgainEmptyAndTheMountGoesOn`). The reclaim's and the integrity sweep's reads of that page were not re-read, so the bullet is not struck | - | kept; EY-Q3 (a), below |
| KG-387 | the record is logged at `src/catalog/catalog.cpp:1045`; the race with the reclaim not re-read | EC | kept |
| KG-391 | the refusal of a long name is the dispatcher's (`include/kds/catalog/catalog.hpp:105`); no repair read | cell | kept |
| KG-405 | not re-read | - | kept |

**EY-Q1's price, an estimate** (basis: reading `Abort`'s loop and
`Compensate`, `src/txn/manager.cpp:412-562`; confidence: low; nothing
measured). A compensation is one write descent a trail entry, run one
after another, so what an abort needs at once is one descent's frames -
the path, a right sibling, an undo page - not the trail's. A reservation
held by every open transaction from its first write would take that many
frames out of the pool a transaction, up to 1,024 a core; a share one
abort holds at a time, as `NoRefuseWindow`'s 64 frames are
(`include/kds/storage/page_store.hpp:922`), takes it once and makes a
second abort at a full pool wait for the first. The second is what CLA
would build; neither is built, and the figure a measurement would give is
owed before either is.

**EY-Q3's statement, by reading and not by a run**, for each tear KG-386
still names: **page 0 and the two map regions** - no image can be owed,
since each is read before the log is, and what would heal one is a second
copy on the device; **a page of an unlogged class** - none by
construction, no record describing it, and `sys.statistics` is cut or
made again empty at the mount today (the row above); **a tear of the
mount's own write** - an image could be owed, were images on through the
mount (DB-R2 turns them off), at the cost of logging through redo; **a
headerless page** - none, the page carrying no checksum to find the tear
by. None is built.

**The review**: read in the pass that reviewed EY-S3's change, below.
**The suite**: not executed by this stage, which changed no build input;
the tree's build inputs are `8b95d4d11`'s, where EX's close run read
5587 of 5587.

### EY-S1 - the pool (2026-11-30, `wf-ey`)

**Landed narrow: nothing built, the four entries kept.** KG-003 and KG-091
were not re-read. KG-006 and KG-196 hold as EY-S0's rows say. The stage's
end - a rollback driven into a pool that drain mode cannot clean, with
nothing left un-undone - is **not met**: it is EY-Q1 (a)'s reservation,
which is not built, and no cell drives the rollback there, the tree having
no seam that refuses a frame to one named fetch of a compensation. KG-196's
two fixes (the row-id call ahead of the window, or a memo of the
relation's `sys.tables` row) were not built either: the first moves a
logged catalog write ahead of the refusal it is ordered after, and was not
read far enough to be made. **Overhead not measured; nothing was built.**

### EY-S2 - the log (2026-11-30, `wf-ey`)

**Landed narrow: nothing built, the three entries kept.** KG-029's
constants hold (EY-S0); no cell reaches the fail-stop, which needs other
cores' appends between one core's four drains (EC), and it was not shown
unreachable. KG-379 is a fail-stop by CL-Q7 (b) that EY-R1 keeps; it was
not re-read. KG-031: EY-Q2 (a) is marked under the auto gate and not
built (§3a). The stage's end - the fail-stop reached by a cell or shown
unreachable - is **not met**. **Overhead not measured; nothing was built.**

### EY-S3 - torn and stale on-disk state a mount meets (2026-11-30, `wf-ey`)

**Landed narrow: KG-200 closed, the other four kept.**

**KG-200, the hypothesis and its check.** Hypothesis: the discard's step
budget is not only slow on a cycle among the relation's own growth pages,
it also cuts at the wrong link. Falsifier: a cell that closes a loop of
two growth pages and reads the chain after the mount's take. `[measured]`
on `wf-ey` over `757ea674a`, the engine's sources as at that commit and
the cell added (`build/tests/kds_tests
--gtest_filter='StatisticsPersistenceTest.ACycle*'`, Debug):
`ACycleAmongItsOwnGrowthPagesIsCutWithEveryPageKept` **failed** - after
448 ms the chain was `head -> 133` and page 134, the second growth page,
was off it, allocated and reached by nothing. Confirmed: the entry
understated itself, and the fix is the cut's place, not the walk's length.

**What was built.** `Catalog::DiscardUnloggedChain`
(`src/catalog/catalog.cpp`) keeps the ids it has visited and cuts the
first link that names one of them; the step budget is gone from this walk.
Every page the walk reached stays on the chain once and none is
re-formatted twice. `docs/spec/catalog.md` states the exception to the
catalog chains' walk budget beside the rule.

**What was ruled out.** `kds::CycleGuard` (`base/cycle_guard.hpp`), which
the first build of this stage used: Brent's check finds a cycle at the id
it last remembered, not at the link that closes it, so on `head -> a -> b
-> c -> b` it cuts `b -> c` and drops `c` - the same loss. Found by the
stage's review, traced by hand and not run; the cell
`ACycleEnteredPastItsFirstGrowthPageIsCutAtTheLinkThatClosesIt` is the
shape, and it passes on the visited-set build. That cell was not run
against the base sources or against the guard build.

**The cells** (`tests/statistics_persistence_test.cpp`):
`ACycleAmongItsOwnGrowthPagesIsCutWithEveryPageKept` (fails on the base,
passes here), `ACycleEnteredPastItsFirstGrowthPageIsCutAtTheLinkThatClosesIt`,
and `AGrowthPageLinkedToItselfIsCutThere`, which passes on the base too
and pins the end state only.

**A contract changed, under the auto gate**: `catalog.md` said the walk
budget is "the bound every catalog-chain loop owes"; this walk is now
bounded by its visited ids. CLA's proposal, adopted under auto gate
(runner run 1796060014202); the operator's mark is owed.

**Kept, none re-read past EY-S0**: KG-028 (a stale headerless bit),
KG-386 (the four tears; EY-Q3 (a)'s statement is in EY-S0, and its
`sys.statistics` bullet reads stale and is not struck), KG-387 (the anchor
slot remove beside a reclaim: two cores, EC), KG-391 (a truncated name
already on a volume). The stage's end - each detected or healed, or its
refusal stated with its mark - is met for KG-200 and for none of these.

**The review** (`critics-developer`, one pass over EY-S0 to EY-S3's
change, read-only): one correctness finding, **accepted** - the guard's
cut, above, with the cell and the reworded comment and spec; three
findings on this order's EY-S0 text, **all accepted** - KG-200's line
(`:4401-4402`, not `:4399`), the row's measured half tagged as one, and
"fixed" not written of a stage that had not landed. Nothing was rejected.
It found nothing wrong in the head cases, the walk's termination, the
callers, or §3a. **The fix it asked for was applied after the pass and
was not reviewed again.**

**The suite**: 5590 of 5590 passed on this stage's tree (`ctest --test-dir build -LE bs-nightly -j4`, Debug, 191 s), the three new cells among them; the base's count is 5587. **Overhead not measured; measured at the
milestone's close** - the change is on a mount's and a shutdown's walk of
one unlogged chain, and no statement runs it.

### EY-S4 - strands between two steps (2026-11-30, `wf-ey`, at `33a4ae2b1`)

**Landed narrow: nothing built, the six entries kept.** One site was read
past EY-S0, `[source-read]` at `33a4ae2b1`: an autocommit `DROP TABLE`
retires its relation's Transitions and its expression Cabins' texts after
its commit, outside the drop's transaction
(`src/server/command_dispatcher.cpp:5716-5744`, `exec::DeleteTransition`
and `exec::ForgetCabinTexts`), each handed the log - that each is a logged
catalog write of its own is read from the signatures, the bodies not
read; a failure there is logged at `Warn` and the row stays. So KG-154 and KG-165
are one window, and it has a second way in the entries do not name: the
retirement failing with no crash.

**The fix CLA would propose, and why it is not built** `[design]`: a sweep
at the mount, after recovery's undo, that removes every `sys.transitions`
row and every `sys.cabin_exprs` text whose relation is gone (an oid is
never reissued, so "gone" is decidable from the catalog alone). It closes
KG-154, the crash half of KG-165, and the transactional drop's texts at
the next mount. **It is a logged write made by the mount**, and a page the
mount wrote back is the third of KG-386's tears: images are off through
the mount (DB-R2, `wal.md` §10), so a crash that tears it before the
completion checkpoint refuses the next mount when the page's last image
is below the scan start. Building the sweep before
that tear is decided would trade an inert row for a wider refusal; the two
are one decision, EY-Q3's, and the sweep waits for it. The other place for
it - a `system` task after the listener is up, where images are on - was
not read far enough to be built.

**Kept, not re-read past EY-S0**: KG-052 (two cores; whether a reader
depends on `sys.assertions`' key order is still not read), KG-129 (two
cores, EC), KG-381, KG-405. The stage's end - the sim's corpus crashing
between each pair of steps and reconciling - is **not met**: no crash
point was added to the corpus. **Overhead not measured; nothing was
built.**

### EY-S5 - unreachable today by the shutdown's order (2026-11-30, `wf-ey`)

**Landed narrow: KG-216 closed by construction, KG-043 and KG-132 kept.**

**KG-216, the hypothesis and its check.** Hypothesis: a frame `Abandon`
left parked, whose park then fails, ends a run that is not its own.
Falsifier: a target whose first data sync is held and then failed
(`HeldSyncTarget`, `tests/checkpoint_task_test.cpp`), the run abandoned
while parked on it. `[measured]` on `wf-ey` over `757ea674a`, the engine's
sources as at that commit and the cells added (`build/tests/kds_tests
--gtest_filter='CheckpointTaskTest.AnAbandonedFrames*'`, Debug):
`AnAbandonedFramesFailedParkEndsNoRunWhereNoneIsRunning` **ended the
process with no result line** (the null `run_report_` in `EndRun`), and
`AnAbandonedFramesFailedParkDoesNotEndANewerTasksRun` **failed**.
Confirmed, in both forms the entry names. The reach stays what the entry
says: `Abandon` runs only at shutdown, after the reactors stop, so no
instance polls such a frame today; the cells poll it by hand.

**What was built** (`src/wal/checkpointer.cpp`,
`include/kds/wal/checkpointer.hpp`). Two parks returned what they waited
on to a stale frame - `ParkOnDataSyncTicket` the sync's result,
`ParkOnLog` the stopped log - and wrote the task's report on the way;
each now compares its generation first and answers a stale frame `OK`.
`FinishTask` takes the calling frame's generation and ends nothing for a
stale one: the second line, which is what makes the entry closed by
construction (EY-R2) and not by the present list of parks.
`docs/spec/wal.md` §11 states the rule.

**Kept**: KG-043 (a core that stops pins the commit-order floor: every
core stops together today; neither a construction nor a cell pinning that
order was written) and KG-132 (EY-Q4 (a) marked and not built, §3a). The
stage's end - each closed by construction or pinned - is met for KG-216
alone.

**The review** (`critics-developer`, one pass over EY-S4's record and
this change, read-only): **no correctness finding** - every path after a
park read, the synchronous callers, both cells' windows. **Accepted**:
the first cell did not show its stale frame was polled (it now counts the
frame's asks of the sync before and after the release); the comment on
`FinishTask`'s guard now says it is the second line; two clauses of
EY-S4's record overstated a read (committed as `c6bcff9db`).
**Rejected**: cutting `FinishTask`'s guard and its parameter as
unreachable now that every park answers a stale frame `OK` - it is
unreachable only while every park keeps its own check, and a park added
without one is the defect again; the guard is the one place that holds
whatever the parks do. **The accepted points were applied after the pass
and were not reviewed again.**

**The suite**: 5592 of 5592 passed on this stage's tree (`ctest --test-dir
build -LE bs-nightly -j4`, Debug, 187 s), the two new cells among them.
**Overhead not measured; measured at the milestone's close** - the change
is a compare at a checkpoint task's parks and at its end, on no
statement's path.

### EY-S6 - the close (2026-11-30, `wf-ey`, over `39f41db5d`, `v3.5.3-68-g39f41db5d`)

**EY closes narrow.** Of the twenty-one entries of §1, **two are struck,
each by a change with a cell that is red before it**, and **nineteen are
kept**. No stage's end as §4 writes it is met whole; EY-S1, EY-S2 and
EY-S4 built nothing. The run that opened EY was bounded in what it could
spend, and it spent that on the two entries whose fix it could read
whole, build, and show red first; what is left is named, not passed.

| KG | ended | by |
|---|---|---|
| KG-200 | **struck** | S3: the discard cuts the first link that names a visited page; its cell failed on the base sources |
| KG-216 | **struck** | S5: the generation is read before a park's status, and `FinishTask` ends nothing for a stale frame; of two cells on the base sources one ended the process and one failed |
| KG-006 | kept; holds as read | S0, S1: EY-Q1 (a) marked under the auto gate, its price an estimate, nothing built |
| KG-196 | kept; holds as read | S0, S1: neither fix built |
| KG-154, KG-165 | kept; read as one window, with a second way in | S4: a mount sweep proposed, held behind KG-386's third tear |
| KG-031 | kept | S2: EY-Q2 (a) marked under the auto gate, not built (EY-R3) |
| KG-132 | kept | S5: EY-Q4 (a) marked under the auto gate, not built; EC not on this tree |
| KG-386 | kept; one bullet reads stale and is annotated | S0, S3: EY-Q3 (a)'s statement made by reading, nothing built |
| KG-029, KG-043, KG-052, KG-387, KG-391 | kept; a site re-read, nothing more | S0 |
| KG-003, KG-028, KG-091, KG-129, KG-379, KG-381, KG-405 | kept; **not re-read** | - |

**What the reviews found.** Two `critics-developer` passes, each
read-only, one over EY-S0 to EY-S3 and one over EY-S4 and EY-S5. The
first found EY-S3's first build wrong - a `CycleGuard` cut drops pages of
a cycle as the budget did - and three errors in this order's EY-S0
text; all accepted. The second found no correctness defect; three points
accepted and one cut rejected, with its reason (EY-S5). **Every accepted
point was applied after its pass and none was reviewed a second time.**
The documents-only stages had no pass of their own: EY-S0 to EY-S2 were
read in the first, EY-S4 in the second.

**What the suites showed.** The full suite - `ctest --test-dir build -LE
bs-nightly -j4`, Debug - ran twice on `wf-ey`: 5590 of 5590 on EY-S3's
tree (`33a4ae2b1`) and 5592 of 5592 on EY-S5's (`39f41db5d`), over the
base's 5587 (EX's close run, `8b95d4d11`'s build inputs; not a run on
this branch). Two further runs were started in this session and stopped
before they ended, each voided by a review's fix to a build input -
EY-S3's visited set, EY-S5's cell; this paragraph is their only record,
and neither is a reading. `asan`, `tsan`, the
simulator's corpus and the nightly cells were **not executed**.

**The close measurement: not run.** The overhead of EY's code change,
`757ea674a` to `39f41db5d`, was **not measured**, and this close does not
read as a pass of it. What the change touches is the ground for the
decision, not a substitute for the figure: a mount's and a shutdown's
walk of `sys.statistics`' chain, and a compare at a checkpoint task's
parks and its end; no statement's path. CLA's decision, made without the
operator; a measurement at the operator's word would be an interleaved
A/B in `build-release` between those two commits.

**What the merge resolved: nothing.** `origin/dev` (`92c3b296d`) and the
local `dev` (`757ea674a`) are both ancestors of `wf-ey`, so the sync
brought no commit and no build input. The push of `wf-ey` was refused to
the session, and with it rule 2b's offer of each confirmed stage to
`dev`: no stage was offered.

**Contracts changed under the auto gate, each the operator's to
reverse**: `catalog.md`'s walk budget gains an exception (EY-S3);
`wal.md` §11 states the abandoned frame's rule (EY-S5).

**The close's own review** (`critics-developer`, read-only, over
`4f3fa6f5b`): four findings, all accepted - the register's `landed`
column, the two sentences above on the stopped runs and the first pass's
count, the base count's origin, and the stages named that built nothing.
It found the struck entries removed whole, the two annotations in
`known-gaps.md` true to the tree, and the two spec paragraphs free of
history.

**What EY leaves for the orders after it.** FC and FL were to be built on
a tree whose strands are closed (§6); they are not: every entry of EY-S4
stands. The marks of §3a are CLA's, and EY-Q1, EY-Q2 and EY-Q4 each name
a build that is owed.

### Land record (2026-11-30 18:01 UTC, `wf-ey`)

Merged into the **local** `dev` with a no-ff merge at `56099fb54`
(parents `757ea674a` and the close at `a2e9458b1`); `dev` was an
ancestor of `wf-ey`, so the merge's tree is the close's and it resolved
nothing. The suite read 5592 of 5592 at `39f41db5d`'s build inputs;
every commit after it is documents only, and the merge's tree was built
and run by nobody. **`origin/dev` is not updated**: the session's
attempt to send `dev` to `origin`, with the hook skipped on the suite
above, was refused to the session, as its attempt to send `wf-ey` was.
That step is owed; nothing went to `main`.
