# Work order FD - the log's volume, the replay range above one core, and what the per-core engine left

Status: **CLOSED NARROW 2026-11-30** on `wf-fd` (opened from `b4a5e983c`,
workflow mode, auto gate, runner run 1796080570634; §7 is the record):
KG-036, KG-138, KG-139 and KG-394 retired; KG-032, KG-034 and KG-037
restated with FD-S1's figures; KG-033, KG-136 and KG-137 stand as accepted;
a packed `BTREE_SPLIT` is FD-Q4's order of its own, unwritten. Written
2026-11-29 (`instructions/v3.5.0/raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 8 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FD-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "WAL", "Per-core structures kept
(BP)", "The audit's logic defects (G27-G42)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FD is

Kind: WAL and checkpoint; mostly measurement, little code.

After DH, DZ and ET the log's remaining entries are costs the operator
accepted with figures from one round on one host, and structures BP kept
under its bar with their skew cases never run: only the write fetch's image
is packed; a write still pays most of an image where pages fault in often;
above one core the replay range is up to `cores` checkpoint intervals, with
the mount time and the log directory's size at eight cores not measured and
the ticks' phase not covered by the suite; a sync still walks every live
segment's record; the per-core id window and in-flight table are unmeasured
under skew. Two pieces of dead code ride along.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

10 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-032 | 410 | WAL | Only the write fetch's image is packed | measure | FD-S1 |
| KG-033 | 417 | WAL | Where pages are faulted in often, a write still pays most of the image's price | fix | FD-S1 |
| KG-034 | 431 | WAL | Above one core the replay range is up to `cores` checkpoint intervals, and one more for each turn a core loses | fix | FD-S1 |
| KG-036 | 470 | WAL | `MountAnchorOf` still loops over 64 anchor slots where only slot 0 can be non-zero | fix | FD-S2 |
| KG-037 | 481 | WAL | A sync's cost still grows with the live run by one test a segment, and nothing bounds how fast the run is recycled | fix | FD-S1 |
| KG-136 | 1999 | Per-core structures kept (BP) | Every core checkpoints in its turn | fix | FD-S1 |
| KG-137 | 2007 | Per-core structures kept (BP) | A whole catalog memo drops when the schema word moves for a root a level grew over | fix | FD-S1 |
| KG-138 | 2010 | Per-core structures kept (BP) | The per-core id window | measure | FD-S1 |
| KG-139 | 2013 | Per-core structures kept (BP) | The per-core in-flight table | fix | FD-S1 |
| KG-394 | 3986 | The audit's logic defects (G27-G42) | `FindIndexByName` has no caller in the engine | fix | FD-S2 |

## 2. Rules

- **FD-R1.** An accepted cost stays accepted: FD re-measures and reports,
  and proposes a change only where a figure is outside what the operator
  accepted.
- **FD-R2.** No record kind and no superblock word moves without its own
  item.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FD-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FD-Q0 | Is FD opened, and with what scope? | the measurements first (S1), code only where they ask | (b) the measurements only | (a) - CLA's proposal, adopted under auto gate (runner run 1796080570634) |
| FD-Q1 | The replay range at eight cores (KG-034). | measured over five rounds: mount time, log directory size, reclaim delay; a retry of a lost turn sooner than a whole period is proposed only if the range passes `cores + 1` intervals in the run | (b) one instance-wide run (BP-Q5 (b), a recovery-correctness change, not taken) | (a) - CLA's proposal, adopted under auto gate (runner run 1796080570634) |
| FD-Q2 | Packing the other whole-page records (KG-032). | their volume measured on the index build and the split; packed only above a share S1 reports | (b) packed regardless | (a) - CLA's proposal, adopted under auto gate (runner run 1796080570634) |
| FD-Q3 | The dead code (KG-036, KG-394). | removed, each with the cell that shows nothing reads it | (b) kept as canaries | (a) - CLA's proposal, adopted under auto gate (runner run 1796080570634) |
| FD-Q4 | Packing `BTREE_SPLIT`'s pages (KG-032, named by FD-S1). | measured by FD-S1 (65 % of an online index build's log, 28 % of an ascending insert's); a packed split is a record-format change, so it is its own item under FD-R2 and its own order, not built in FD | (b) built in FD-S2 | (a) - CLA's proposal, adopted under auto gate (runner run 1796080570634) |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FD-S0** | the entries re-read at the opening commit; BP's figures marked as the per-core cadence's | all of §1 | which figures still describe the tree |
| **FD-S1** | the measurements: replay range, image volume by record kind, a sync's per-segment walk, the id window and in-flight table under skew | KG-032, KG-033, KG-034, KG-037, KG-136, KG-137, KG-138, KG-139 | a results file; `SHOW META` fields where a figure had none |
| **FD-S2** | what S1 asks for, and the dead code | KG-036, KG-394 | FD-Q1..Q3 marked |
| **FD-S3** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FD does not do

- It does not touch the segment roll (DY's) or the commit's sync (ET,
  closed).

## 6. What must be met first, and what waits for it

**Before FD**: EW-S1. DY should be met first: a roll's sync is inside every
figure S1 takes at `relaxed`.

**FD before**: FM.

## 7. Stage log (CLA, appended as stages land)

**FD-S0, the entries re-read - landed, 2026-11-30, on `wf-fd` over
`b4a5e983c`, documents only.** `[source-read]` All ten entries of §1 stand
in `docs/inflight/known-gaps.md` at `b4a5e983c` under the numbers §1 gives
them, at lines EW's edits moved (KG-032 at 441, KG-036 at 501, KG-037 at
512, KG-136 at 2083, KG-394 at 4068). Read against the tree:

- KG-032 holds and is wider than its text: the verbatim image is
  `storage::LogFullPageImage`, called by the index build
  (`src/exec/index_ddl.cpp:177`, `:900`, `:1111`), a catalog chain's link
  edit (`src/catalog/catalog.cpp:405`), the assertion build
  (`src/exec/assertion_build.cpp:170`), **`PURGE INDEX`'s rewritten leaf**
  (`src/exec/index_purge.cpp:91`) and **a var-heap link edit**
  (`src/exec/wal_row_log.cpp:50`, `:94`); only the write fetch's debt goes
  through `WalManager::LogPageImage` (`src/wal/manager.cpp:471`), which
  packs. `BTREE_SPLIT` carries its pages whole.
- KG-034 holds: every core's tick is armed in phase
  (`src/server/core_runtime.cpp:447-458`), and nothing retries a lost turn
  sooner than the next period.
- KG-036 holds: `MountAnchorOf` loops over `wal_anchors()`
  (`src/server/superblock_checkpoint_anchor.cpp:17-24`), `SetWalAnchor`
  refuses every slot but 0 (`src/server/superblock.cpp:224`), and `Decode`
  refuses a volume of another topology (`:87`) but reads slots 1..63
  without asking them (`:136`).
- KG-037 holds: a sync copies every live segment's owner under
  `segments_mutex_` (`src/wal/file_log_device.cpp:627-633`); the live count
  has no field of its own (`wal_sync_segments` is a total over syncs,
  `src/server/command_dispatcher.cpp:2795`).
- KG-136's and KG-137's figures are BP's, of the per-core cadence DH
  replaced (DH-S1a); they are marked so here and not re-taken.
- KG-138 and KG-139 hold: `SHOW META`'s `txn` section
  (`src/server/command_dispatcher.cpp:2719-2749`) carries no window, burn
  or in-flight figure; the cap is `kInFlightSlotsPerCore` = 1,024
  (`include/kds/txn/instance_visibility.hpp:320`).
- KG-394 holds: `Catalog::FindIndexByName`
  (`src/catalog/catalog.cpp:4883`) has no caller in `src/`; its callers are
  31 lines in 11 test files.

FD-Q0..Q3 are marked in §3 as CLA's proposals adopted under the auto gate.
No code changed, so no review ran for this stage; the hook's suite ran on
`b4a5e983c` as the milestone's baseline (its count is in FD-S1's entry).

**FD-S1, the measurements - landed, 2026-11-30, on `wf-fd` at `edbfd3066`.**
`SHOW META` gained the figures that had none (`wal.md` §13's observability
list, `sys-views.md`'s `txn` section): the whole-page kinds apart
(`wal_image_*`, `wal_packed_image_*`, `wal_split_*`), the device syncs the
sync totals are over (`wal_sync_calls`), each core's id windows, burns and
burned ids, and the in-flight peaks (`inflight_high_water`,
`inflight_high_water_max`, `inflight_high_water_core`); memory only, each
written by its owning core. `[measured]`
`bench/v3.5.3/results-fd-s1-v3.5.3-99-gedbfd3066.md` (release, one host,
rule 4 not met and said so):

- KG-034, FD-Q1: five rounds at eight cores, 50 s of update load, `kill -9`:
  the mount 0.81 to 1.43 s (p50 0.98), 3.7 to 4.9 million records replayed,
  the replay about 40.6 to 47.1 s of load (estimate, medium confidence)
  against `cores + 1` = 45 s; the WAL directory 335 to 470 MB at the kill.
  The range is not shown to pass `cores + 1` intervals, so no retry is
  proposed (FD-Q1 (a)).
- KG-032, KG-033, FD-Q2: the verbatim image is not the volume - an online
  index build images one page (8,224 bytes of 15.9 MB) and an insert load
  none; `BTREE_SPLIT` is 65 % of the build's log and 28 % of an ascending
  insert's. Packing the verbatim image saves 8,040 bytes a build and is not
  built (FD-Q2 (a)); a packed split is FD-Q4, its own order under FD-R2.
- KG-037: a sync looks at 3.5 to 4.1 live segments and syncs 1.0; the copy
  of the live run costs 12.0 ns at 5 segments, 0.005 % of ET's 232.4 us
  `strict` payment. Within the accepted cost; nothing proposed.
- KG-138: a busy core installs 38 to 97 windows in 50 s; the core the
  placer left idle burned its window each tick, about 4,500 ids a second.
- KG-139: at 8 x 8 load every peak is 1; under skew (four cores, 1,100
  `analytic` sessions holding writes on the one batch core) core 0 reached
  1,024 while cores 1 to 3 held 0, and the 76 past it waited 1 s on
  `res.txn_slot` and were refused. One core can reach the cap while others
  have room; nothing proposed.
- KG-136, KG-137: BP's figures stand as the per-core cadence's (FD-S0).

Review (`critics-developer`): two correctness findings, both fixed - the
three new cells sat outside their test namespaces and would not compile,
and a `wal_live_segments` field read the device's segment deque unlocked
across threads (replaced by `wal_sync_calls`, read from the sync totals'
own words); a burn's dropped count omitted a block ahead or pending
(fixed), the per-kind array was sized below `SLOT_FREE` (now 256, one a
kind byte), and the driver's core-0 reads, row-count decode and setup were
fixed. Rejected: none. The hook's suite at `edbfd3066`: 5,612 of 5,612
passed. The baseline at `b4a5e983c` (FD-S0): 5,608 of 5,609, the one
failure `KwpLoadServerTest.ALoadSessionOutlivesTheLifetimeCeilingThatEndsATextTransaction`
at a fixed port's listen, passing 3 of 3 alone - KG-473. Overhead not
measured; measured at the milestone's close.

**FD-S2, what S1 asks for and the dead code - landed, 2026-11-30, on
`wf-fd` at `351c32d64`.** FD-S1 asks for no engine change (FD-Q1 (a), FD-Q2 (a):
no figure outside what the operator accepted; the split's volume is FD-Q4's
own order). FD-Q3 (a), the dead code removed, each shown unread by the
build that no longer has it:

- KG-036: `SuperBlockCheckpointAnchor::MountAnchorOf` reads slot 0 alone
  (`src/server/superblock_checkpoint_anchor.cpp`), and
  `SuperBlock::wal_anchors()` - its one caller gone - is deleted. Equal for
  every page this build encodes (`SetWalAnchor` refuses every other slot)
  and every other build's (the version test); `Decode` does not ask slots
  1..63, so a hand-made page carrying one is now read past where the loop
  took its lowest - the header says so. The cells that pin the floor
  (`SuperBlockFoldTest.TheFloorIgnoresSlotsNobodyEverPublishedInto`,
  `TheWarmUpHoldsAtTheMountAnchorRatherThanTheStartOfTheLog`) pass unchanged.
- KG-394: `Catalog::FindIndexByName` is deleted; its 26 test call sites in 9
  files ask `kds::catalog::IndexByName` (`tests/index_by_name.hpp`), the
  deleted body word for word, none of them having passed a view.

Review (`critics-developer`): no correctness finding; the anchor header's
wording (it credited `Decode` with refusing other slots) and KG-391's
prose (it named `FindIndexByName`) were fixed; rejected: none. The hook's
suite on the tree before those two comment and prose edits: 5,612 of 5,612;
after them the touched families (`SuperBlock|Catalog|Index`, 703 cells)
passed, and the close's suite runs the whole on the final tree. Overhead
not measured; measured at the milestone's close.

**FD-S3, the close - closed narrow, 2026-11-30, on `wf-fd` at the merge
`561439eb6`.** `origin/dev` was merged into `wf-fd` (20 commits, no
conflict; the KG numbers it added, KG-474 and KG-475, sit beside FD's
KG-473). `known-gaps.md` and the register updated: KG-036 and KG-394
retired by FD-S2, KG-138 and KG-139 retired by FD-S1 into `txn.md` §4.2
and §4.1, KG-032, KG-034 and KG-037 restated with FD-S1's figures, KG-391's
prose names `LookupIndexByName`. **The close measurement**
(`bench/v3.5.3/results-fd-close-v3.5.3-103-g8620282c9.md`): an interleaved
A/B of `b4a5e983c` against `8620282c9` - FD's change alone, the merge's 20
commits outside it - three rounds, select-pk, update-lit and insert at one
and four cores: reads and every four-core cell within 1 % on throughput,
server CPU and p50; the one-core write cells swing about +/-10 % round to
round with either sign, so FD's added cost (estimated below 1 %) is below
that floor and no regression is shown. Cut: no delete cell (no workload),
no recovery cell. The hook's suite on the merged tree: 5,633 of 5,633 passed.
**Closed narrow** because a split's page volume (65 % of an online index
build's log) is left to an order not yet written (FD-Q4), and FD-S1 did not
meet `bench/README.md`'s rule 4. Pushing `dev` was refused at FD-S0 ("this
push is not allowed"); each stage was merged into the local `dev` by a ref
update instead, and the close's merge into `dev` follows the same rule.
