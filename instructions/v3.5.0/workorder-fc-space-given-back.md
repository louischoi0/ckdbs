# Work order FC - space given back: pages no root reaches, values never released, and the purges that nothing drives

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 7 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FC-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "WAL", "Keystone ids", "Page
reclamation", "The read and update paths (BN)", "Backup and restore (BR)",
"Column slots and `ADD`/`DROP COLUMN` (BW)", "The online index build (CI)",
"The heap as data pages (DN)", "Index entry purge (DD)", "The unasked index
purge (DW)", "A primary key over the Keystone (DR)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FC is

Kind: space; reclamation and purge.

A volume only grows in several ways the specs state one at a time. DV counts
the pages no root reaches and sweeps none; a spilled value an `UPDATE`
re-assigns is never released; a deleted row of a btree stays until an
operator's `PURGE`, and its index entries until a purge nothing drives
unless a key that is off by default is on; a heap abandons partly filled
pages at each restart and releases slots by whole walks; a restore leaks;
`PURGE` is bounded by one open snapshot and polls; rows are never resized
after a `DROP COLUMN`. FC is the order that asks, for a volume under a year
of OLTP churn, what its size converges to.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

37 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-035 | 460 | WAL | A refused catalog report on a new page, or a catalog row no empty page holds, spends one page | fix | FC-S1 |
| KG-059 | 888 | Keystone ids | An engine-internal purge of a user relation still owes a keyed tombstone, and none is built; `PURGE` frees a key by design | mark | FC-S3 |
| KG-060 | 903 | Keystone ids | What bounds `PURGE` | measure | FC-S3 |
| KG-074 | 1186 | Page reclamation | Pages no root reaches stay leaked | measure | FC-S1 |
| KG-075 | 1232 | Page reclamation | Every `WAYSTONE OFF`, and every committed `DROP TABLE` that ends an opt-in, leaves that row's Waystone pages allocated; a mount no longer does | fix | FC-S1 |
| KG-076 | 1252 | Page reclamation | At `cores > 1`, a reclaim waits for every core's first checkpoint | fix | FC-S1 |
| KG-077 | 1257 | Page reclamation | A crash forgets the free list | fix | FC-S1 |
| KG-078 | 1260 | Page reclamation | A drop committed during a run is freed at the next checkpoints, not at once | fix | FC-S1 |
| KG-079 | 1266 | Page reclamation | A refused reclaim stays pending | fix | FC-S1 |
| KG-081 | 1272 | Page reclamation | BF-R10's per-page owner checks inside a descent, a chain walk and a var-heap fetch are not built | mark | FC-S1 |
| KG-084 | 1289 | Page reclamation | A `REINDEX` on a relation whose anchor is full is refused | fix | FC-S1 |
| KG-117 | 1812 | The read and update paths (BN) | A spilled value an UPDATE re-assigns is still never released | fix | VHEAP-AA-001 (moved 2026-12-30) |
| KG-144 | 2045 | Backup and restore (BR) | A restore leaks | fix | FC-S1 |
| KG-160 | 2169 | Column slots and `ADD`/`DROP COLUMN` (BW) | Rows are never resized after a `DROP COLUMN` | mark | FC-S5 |
| KG-361 | 3755 | The online index build (CI) | A build holds every core's undo for its length | fix | FC-S2 |
| KG-363 | 3765 | The online index build (CI) | A refusal between H2 and H3 leaks the root page | fix | FC-S1 |
| KG-400 | 4027 | The heap as data pages (DN) | Partly filled pages are abandoned at each restart | fix | FC-S5 |
| KG-401 | 4031 | The heap as data pages (DN) | The release is slow and walks whole | fix | FC-S5 |
| KG-402 | 4036 | The heap as data pages (DN) | `PURGE` on a heap walks the whole heap | fix | FC-S3 |
| KG-406 | 4057 | Index entry purge (DD) | Nothing drives it on a btree unless `index_purge_driver` is on, and the key is off by default | mark | FC-S4 |
| KG-407 | 4063 | Index entry purge (DD) | A purge of a row `PURGE`'s window is about eight times dearer an entry | fix | FC-S3 |
| KG-408 | 4069 | Index entry purge (DD) | A leaf's first entry is never removed | fix | FC-S4 |
| KG-409 | 4073 | Index entry purge (DD) | Spilled covered churn under one key is never purged | fix | FC-S3 |
| KG-410 | 4075 | Index entry purge (DD) | A DDL on another core is not queued for by the purge | fix | FC-S4 |
| KG-413 | 4094 | The unasked index purge (DW) | It is off by default | mark | FC-S4 |
| KG-414 | 4098 | The unasked index purge (DW) | What it costs where it works | measure | FC-S4 |
| KG-415 | 4112 | The unasked index purge (DW) | A row that goes back and forth between a few values pays for nothing | measure | FC-S4 |
| KG-416 | 4121 | The unasked index purge (DW) | A slice is 16 leaves on core 0's reactor, and a statement of that core waits it out | fix | FC-S4 |
| KG-417 | 4128 | The unasked index purge (DW) | One pass at a time, first queued first walked, 320 leaves a second at most | fix | FC-S4 |
| KG-418 | 4136 | The unasked index purge (DW) | An older view makes a pass fruitless, and nothing backs off | fix | FC-S4 |
| KG-419 | 4142 | The unasked index purge (DW) | Its state is memory's, and so is its signal's | fix | FC-S4 |
| KG-420 | 4147 | The unasked index purge (DW) | A rolled-back `INSERT`'s dead entries are in no count | fix | FC-S4 |
| KG-421 | 4151 | The unasked index purge (DW) | A heap's first pass may be bought by its deletes | fix | FC-S4 |
| KG-422 | 4154 | The unasked index purge (DW) | The row is not purged | fix | FC-S4 |
| KG-423 | 4159 | The unasked index purge (DW) | A leaf's first entry stays | fix | FC-S4 |
| KG-438 | 4259 | A primary key over the Keystone (DR) | A moved key's old entry is purged only beside a retired slot, unless `index_purge_driver` is on | fix | FC-S4 |
| KG-452 | 4346 | A primary key over the Keystone (DR) | A btree's indexed key keeps its dead entries until a purge, and its delete-marked rows until a statement | fix | FC-S4 |

## 2. Rules

- **FC-R1.** K1 keeps its one named exception: no key is freed by anything
  but `PURGE` unless the operator marks a second exception (DW-Q4 (c),
  unmarked).
- **FC-R2.** Nothing is freed on a count: a page is freed because a walk
  from every root did not reach it at a point recovery can prove, or it is not
  freed.
- **FC-R3.** Every release rests on the horizon premise EX verifies
  (KG-404); FC adds no new view kind that the horizon does not register.
- **FC-R4.** A pass that frees is a run that yields (FA's rule) and backs
  off where an older view makes it fruitless.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FC-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FC-Q0 | Is FC opened, and with what scope? | S0's churn census first; stages in the order of the bytes each leaves | (b) the index purge driver's default alone | - |
| FC-Q1 | A sweep of unreached pages (KG-074, KG-075, KG-144). | the operator's: DV-Q7 (a) built none. FC proposes a sweep at a mount that asks, after the census, for the classes DV-S0 measured as leaking | (b) left counted | - |
| FC-Q2 | The deferred release of a superseded spilled value (KG-117). | built to `heap-and-tuple.md` §3.4's stated rule | (b) left | **moved to VHEAP-AA-001** (operator, 2026-12-30) |
| FC-Q3 | `index_purge_driver` on by default (KG-406, KG-413, KG-438, KG-452). | the operator's, after S0 prices it at the CRUD weights: its cost where it works is KG-414 | - | - |
| FC-Q4 | An engine-internal purge of a btree's deleted rows, and the keyed tombstone it owes (KG-059, KG-422). | the operator's: it is K1's second exception or the tombstone's design | - | - |
| FC-Q5 | Rows resized after `DROP COLUMN` (KG-160). | named and not built: a `REBUILD` is its own order | (b) built | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FC-S0** | the census: a churn workload at the CRUD weights run to a steady state, the volume's bytes by class from `sys.volume_census` and the space views | all of §1 | bytes per class per million operations; the ranking |
| **FC-S1** | pages no root reaches, a restore's leaks, the reclaim's own gates | KG-035, KG-074, KG-075, KG-076, KG-077, KG-078, KG-079, KG-081, KG-084, KG-144, KG-363 | FC-Q1 marked; what is swept shown by the census |
| **FC-S2** | undo held | KG-361 | a build's hold on undo measured |
| **FC-S3** | `PURGE`'s bounds | KG-059, KG-060, KG-402, KG-407, KG-409 | what wakes its wait; FC-Q4 marked |
| **FC-S4** | the index purge: its driver, its pacing, what it never removes | KG-406, KG-408, KG-410, KG-413, KG-414, KG-415, KG-416, KG-417, KG-418, KG-419, KG-420, KG-421, KG-422, KG-423, KG-438, KG-452 | FC-Q3 marked; the pass backs off under an old view |
| **FC-S5** | the heap's release and a dropped column's bytes | KG-160, KG-400, KG-401 | FC-Q5 marked |
| **FC-S6** | the close: S0's workload again | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FC does not do

- It does not change what a tombstone means to a reader, and it adds no
  `VACUUM`.
- It does not reclaim a previous run's undo pages at mount unless S0 ranks
  them (UP4).

## 6. What must be met first, and what waits for it

**Before FC**: EW-S1, EX (KG-404), EY (existing strands closed first) and
FA-S3 (a pass that is a run).

**FC before**: FM (a volume's size moves every walk's cost) and FL.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.

### KG-117 moved out, 2026-12-30

`[operator]` KG-117 is a milestone of its own
(`instructions/v3.7.0/raft-marks-2026-12-30.md` §1, §2):
`instructions/v3.7.0/workorder-vheap-aa-001-superseded-values-given-back.md`.
§1's row, FC-Q2 and FC-S2 say so. This order keeps its other 36 entries and is
still not opened.
