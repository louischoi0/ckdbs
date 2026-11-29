# Work order FD - the log's volume, the replay range above one core, and what the per-core engine left

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 8 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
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
`instructions/v3.2.0/known-gaps-coverage.md`.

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
counted over its top-level entries, the number `known-gaps-coverage.md` uses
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
| FD-Q0 | Is FD opened, and with what scope? | the measurements first (S1), code only where they ask | (b) the measurements only | - |
| FD-Q1 | The replay range at eight cores (KG-034). | measured over five rounds: mount time, log directory size, reclaim delay; a retry of a lost turn sooner than a whole period is proposed only if the range passes `cores + 1` intervals in the run | (b) one instance-wide run (BP-Q5 (b), a recovery-correctness change, not taken) | - |
| FD-Q2 | Packing the other whole-page records (KG-032). | their volume measured on the index build and the split; packed only above a share S1 reports | (b) packed regardless | - |
| FD-Q3 | The dead code (KG-036, KG-394). | removed, each with the cell that shows nothing reads it | (b) kept as canaries | - |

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

Nothing has landed.
