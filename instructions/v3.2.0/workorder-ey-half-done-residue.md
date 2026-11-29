# Work order EY - what a crash, a full pool or a refused step leaves half done

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 3 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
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
`instructions/v3.2.0/known-gaps-coverage.md`.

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
counted over its top-level entries, the number `known-gaps-coverage.md` uses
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

Nothing has landed.
