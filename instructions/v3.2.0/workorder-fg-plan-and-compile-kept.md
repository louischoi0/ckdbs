# Work order FG - the plan and the compile kept: what managed plans and the prepared statement left

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 11 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FG-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "The read and update paths (BN)",
"Captured plans (CX)", "A write found by a key (DU)", "Views (DP)";
`instructions/v3.2.0/known-gaps-coverage.md`.

## 0. What FG is

Kind: captured and administrator plans; the statement front end.

CX made the plan a managed object and EA, EM and EU cut the front end's
repeated work only where no cut can change an answer. What they left: a
captured plan has no state of its own and a declined variant marks nothing;
a capture is lost in a crash within about a second of it, and can be made by
a compile the statement then discards; a row naming a dropped relation can
outlive the drop; plan DDL does not wait for plan DDL; a reordered block
compiles twice and only a key-descent chain is kept; a kept parse is copied
at every execution, 4 % to 11 % of a call in scenario 5; a text statement is
lexed twice; a write's plan is narrower than a read's.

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
| KG-113 | 1774 | The read and update paths (BN) | A prepared statement's parse is kept only where it is a named statement's and its bind carries no NULL | fix | FG-S3 |
| KG-114 | 1788 | The read and update paths (BN) | A text statement over KWP lexes its text twice | fix | FG-S3 |
| KG-280 | 3031 | Captured plans (CX) | A compile of a captured shape can wait for the captured-plan table's latch | fix | FG-S2 |
| KG-281 | 3041 | Captured plans (CX) | A capture is lost if the instance crashes within about a second of it | fix | FG-S2 |
| KG-282 | 3053 | Captured plans (CX) | A captured plan has no state of its own | fix | FG-S1 |
| KG-283 | 3063 | Captured plans (CX) | An administrator's plan is checked against one statement, once | fix | FG-S1 |
| KG-284 | 3075 | Captured plans (CX) | A declined variant marks nothing | fix | FG-S1 |
| KG-285 | 3085 | Captured plans (CX) | Plan DDL does not wait for plan DDL | fix | FG-S2 |
| KG-286 | 3093 | Captured plans (CX) | Every `ALTER PLAN` leaves its old row's text in `sys.plans`' var-heap until the next mount's sweep | fix | FG-S2 |
| KG-287 | 3099 | Captured plans (CX) | A multi-variant plan lexes a write's text a second time at every compile | measure | FG-S3 |
| KG-288 | 3113 | Captured plans (CX) | A block run in an order other than its written one compiles twice, and only a key-descent chain is kept across executions | fix | FG-S3 |
| KG-290 | 3162 | Captured plans (CX) | A kept parse is materialized at every execution | fix | FG-S3 |
| KG-292 | 3194 | Captured plans (CX) | A one-relation plan puts every one-relation `SELECT` through the plan table, a point read included | fix | FG-S3 |
| KG-294 | 3221 | Captured plans (CX) | A named Cabin pin is by the column's name, and its drop RESTRICT has a window | fix | FG-S2 |
| KG-295 | 3242 | Captured plans (CX) | A plan a rename put out of reach reads `invalid`, where the rename is established from its row | fix | FG-S1 |
| KG-297 | 3284 | Captured plans (CX) | A row naming a dropped relation can outlive the drop until the next mount | fix | FG-S2 |
| KG-298 | 3297 | Captured plans (CX) | A mount refuses on a `sys.plans` it cannot scan or cannot delete from | fix | FG-S2 |
| KG-300 | 3311 | Captured plans (CX) | A shape whose relation never gets a prior is searched at every compile, with no memo | fix | FG-S2 |
| KG-302 | 3336 | Captured plans (CX) | A capture can be made by a compile the statement then discards | fix | FG-S1 |
| KG-335 | 3579 | A write found by a key (DU) | A write's plan is narrower than a read's | fix | FG-S4 |
| KG-430 | 4197 | Views (DP) | A plan made through a view is never judged out of reach by a rename | fix | FG-S1 |

## 2. Rules

- **FG-R1.** EA-R1 stands and is `[quiet-wrong]`: nothing kept across
  executions may answer differently from a fresh parse and compile; every
  reuse names what invalidates it and has a cell that moves each.
- **FG-R2.** A plan's state moves only on an act an operator can see in
  `sys.plans`.
- **FG-R3.** A capture is never the reason a statement is refused.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FG-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FG-Q0 | Is FG opened, and with what scope? | the plan's state and lifetime first (S1, S2); the compile's reuse (S3) on the operator's own mark | (b) S1 and S2 only | - |
| FG-Q1 | A captured plan's state (KG-282, KG-284). | `DISABLED` and a stored `INVALID` for a captured row, moved by `ALTER PLAN` and by the mount's check, never by one binding's decline | (b) derived only, as built | - |
| FG-Q2 | Keeping more than a key-descent chain, and cutting `Materialize` (KG-288, KG-290, KG-113). | the operator's own mark, as CX-Q37 and EU-Q9 left it; S0 prices each shape at the CRUD weights first | - | - |
| FG-Q3 | Plan DDL beside plan DDL and beside `DROP TABLE` (KG-285). | it waits at the lock family's fault net as other DDL does | (b) left refused at once | - |
| FG-Q4 | A capture within a second of a crash (KG-281). | left: a lost capture is searched again | (b) a capture logged at its making | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FG-S0** | the entries re-read; the front end's share re-measured on scenario 5 and the scenarios' prepared statements | all of §1 | shares per shape |
| **FG-S1** | a plan's state: captured, declined, invalid by a rename, through a view | KG-282, KG-283, KG-284, KG-295, KG-302, KG-430 | FG-Q1 marked |
| **FG-S2** | a plan's lifetime: the table's latch, a crash, a dropped relation, the mount, plan DDL | KG-280, KG-281, KG-285, KG-286, KG-294, KG-297, KG-298, KG-300 | FG-Q3, FG-Q4 marked; the persisting task's cells are FL's |
| **FG-S3** | the compile and the parse kept | KG-113, KG-114, KG-287, KG-288, KG-290, KG-292 | FG-Q2 marked; each reuse with its invalidation cells |
| **FG-S4** | a write's plan | KG-335 | what a write's plan can pin stated or widened |
| **FG-S5** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FG does not do

- It builds no compiled-chain cache for every shape (CX-S6, not built by
  ruling) unless FG-Q2 marks it.
- It does not reopen the keyed inner built once (EV, abandoned; KG-289 is
  stated in `join-inner-build.md` §5 since EW-S2).

## 6. What must be met first, and what waits for it

**Before FG**: EW-S1 and FF-S1 (KG-300 is a prior's absence).

**FG before**: FJ (a Cabin the controller made is read only through a plan
that names it, KG-291).

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
