# Work order FA - what still stops a core: the statements, the passes and the syncs that do not give their reactor back

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 5 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FA-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "WAL", "Multi-core state,
continued", "Statement scheduling", "Carve and checkpoint stalls", "The
frame table's structure latch (DO)", "Column slots and `ADD`/`DROP COLUMN`
(BW)", "Catalog chains past the old ceiling", "Key sets (CU)", "Ordered
walks (CV)", "Assertion reservations (CK, CL)";
`instructions/v3.2.0/known-gaps-coverage.md`.

## 0. What FA is

Kind: scheduling; latency of co-located sessions.

DT, DE, DZ and DO each cut the longest holds of a reactor and each left a
list. Together the lists are every way one session, or one background pass,
still makes every other session of its core wait: an `INSERT` and a write by
one key never yield; a parent `DELETE`'s reverse foreign-key check walks a
child relation under one leaf's hold; a write's page miss blocks; a one-core
`strict` commit syncs on its reactor; a carve can wait out a data-file sync;
the checkpoint keeps pieces on its reactor; and `PURGE DROPPED COLUMNS`, the
catalog's delete-mark purge, `WAYSTONE ON`'s scan and the Cabin controller's
seeded build are whole walks in one callback. FA is one order because they
share one measure - the longest poll of a reactor - and one mechanism
family: a slice, a park, or a thread.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

21 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-039 | 518 | WAL | On a one-core instance a `strict` commit syncs on its reactor, so every other session waits out each commit's sync | fix | FA-S4 |
| KG-054 | 820 | Multi-core state, continued | The Cabin controller's seeded build stops core 0 for a whole-relation walk | fix | FA-S3 |
| KG-087 | 1317 | Statement scheduling | Only a `SELECT`'s outermost walk, a write's walk and key loop, a relation-`X` build (or an online `CREATE INDEX`), a `GATHER STATISTICS` and a `PURGE INDEX` yield | fix | FA-S1 |
| KG-088 | 1355 | Statement scheduling | What a write's pause costs and what it can refuse | measure | FA-S1 |
| KG-089 | 1417 | Statement scheduling | A write's page miss still stops its core: DT measured it and built nothing for it | fix | FA-S2 |
| KG-092 | 1454 | Statement scheduling | A page read still stops its core for every reader but two | fix | FA-S2 |
| KG-093 | 1473 | Statement scheduling | What the read that leaves costs, and where it stops | measure | FA-S2 |
| KG-124 | 1885 | Carve and checkpoint stalls | A `relaxed` carve's longest stall is still a data-file `fsync` at `cores = 1` | fix | FA-S4 |
| KG-125 | 1899 | Carve and checkpoint stalls | The early carve's page-0 write can wait out a staged checkpoint batch | fix | FA-S4 |
| KG-126 | 1906 | Carve and checkpoint stalls | What a cadence checkpoint still does on its reactor, since DZ | measure | FA-S4 |
| KG-127 | 1923 | Carve and checkpoint stalls | The collector's slice is sized and not measured apart | measure | FA-S4 |
| KG-128 | 1929 | Carve and checkpoint stalls | A claim staged across a park is longer than a write's | fix | FA-S4 |
| KG-130 | 1953 | The frame table's structure latch (DO) | A synchronous dirty-table walk stalls its caller for the whole walk | fix | FA-S5 |
| KG-131 | 1958 | The frame table's structure latch (DO) | A fetch can still wait milliseconds with no long hold | fix | FA-S5 |
| KG-161 | 2176 | Column slots and `ADD`/`DROP COLUMN` (BW) | `PURGE DROPPED COLUMNS` does not yield its core | fix | FA-S3 |
| KG-197 | 2484 | Catalog chains past the old ceiling | `WAYSTONE ON` scans the whole of `sys.patterns` under page 9's exclusive hold | fix | FA-S3 |
| KG-199 | 2514 | Catalog chains past the old ceiling | The delete-mark purge walks the whole catalog with no yield | fix | FA-S3 |
| KG-316 | 3417 | Key sets (CU) | A write by list gives its core back every slice of descents | fix | FA-S1 |
| KG-320 | 3447 | Key sets (CU) | A statement driven by a set never yields, takes no cancel and streams no row before its end | measure | FA-S1 |
| KG-340 | 3613 | Ordered walks (CV) | A reverse walk's leaf miss is a blocking read on its reactor | fix | FA-S2 |
| KG-382 | 3869 | Assertion reservations (CK, CL) | A checkpoint's `ASSERT_PENDING` list is as long as the open reservations, and is written under the registry's one directory latch | fix | FA-S3 |

## 2. Rules

- **FA-R1.** The bar is a reactor's longest poll outside a statement's own
  slice, read from `sched_hold_out_run` and the wait views, per cell; S0 sets
  its value from what DZ and DT met (10 ms) unless the operator sets another.
- **FA-R2.** A pass made a run holds nothing across a yield that a statement
  could wait on past the fault net.
- **FA-R3.** A slice costs work that never waits nothing a same-binary
  control can show (DT-R4's form).
- **FA-R4.** Where making a pass a run is `[quiet-wrong]` (KG-161's gate),
  it is its own item and the operator's mark.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FA-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FA-Q0 | Is FA opened, and with what scope? | S0's census over every entry, then the stages in the order S0 ranks them by the co-located p99 they cost | (b) the background passes only (S3), which touch no statement | - |
| FA-Q1 | The reverse foreign-key check under the parent leaf's hold (KG-087). | S0 sizes it; the check is made before the leaf is taken exclusive where D9(a)'s `S` already keeps child writers off, argued in the item | (b) left, sized | - |
| FA-Q2 | A write's page miss (KG-089, KG-092). | re-measured on a device as slow as DE-S0's; the cold-leaf park is built only past DT-Q1's bar there | (b) built regardless; (c) left | - |
| FA-Q3 | A one-core `strict` commit (KG-039). | the deferred path at one core: the writer kicks the one reactor, as the entry's "to build" says | (b) left: `group` is the one-core answer | - |
| FA-Q4 | The carve (KG-124, KG-125). | a block sized to the sync, the entry's unbuilt remedy, priced in S0 | (b) left | - |
| FA-Q5 | `PURGE DROPPED COLUMNS` as a run (KG-161). | the operator's: its gate is `[quiet-wrong]` | - | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FA-S0** | the census: every entry's longest poll measured in one harness at `cores` 1 and 4, ranked | all of §1 | the ranking; the bar's value |
| **FA-S1** | statements that never yield: `INSERT`, a write by one key, a collection, a set-driven statement, the reverse foreign-key check | KG-087, KG-088, KG-316, KG-320 | FA-Q1 marked; what yields measured |
| **FA-S2** | a page read on the reactor: a write's miss, a reverse walk's leaf, the readers DE left | KG-089, KG-092, KG-093, KG-340 | FA-Q2 read on the slow device |
| **FA-S3** | background passes in one callback | KG-054, KG-161, KG-197, KG-199, KG-382 | each a run or a slice; FA-Q5 marked for KG-161 |
| **FA-S4** | the commit, the carve and the checkpoint's residue | KG-039, KG-124, KG-125, KG-126, KG-127, KG-128 | the longest poll under the bar at 1 Mi dirty frames; a crash cell for the staged persist |
| **FA-S5** | the frame table's synchronous walk and its fetch waits | KG-130, KG-131 | measured; built only past the bar |
| **FA-S6** | the close: the same harness again, the overhead measurement | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FA does not do

- It does not release the append latch across a segment roll (DY's: KG-040,
  KG-095, KG-100); every cell of FA reports the roll's share apart so that it
  is not charged to FA.
- It does not build the scan ring's own order or the optimistic page read
  (BG and CW, closed).

## 6. What must be met first, and what waits for it

**Before FA**: EW-S1 and EX. DY must be met before FA's close can read its
bar in a cell whose log rolls; FA's S0..S3 do not wait for it.

**FA before**: FB (a cancel is taken where a statement yields, so KG-097 and
KG-267 follow FA-S1), FC (a purge pass that is a run) and FM.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
