# Work order EX - the quiet-wrong entries: each closed, shown unreachable by a cell that would fail, or put to the operator

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 2 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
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
`instructions/v3.2.0/known-gaps-coverage.md`.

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
counted over its top-level entries, the number `known-gaps-coverage.md` uses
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
- It does not build `PURGE DROPPED COLUMNS` as a run (KG-161, FA's), though
  that entry's gate is `[quiet-wrong]`: FA's item says so.

## 6. What must be met first, and what waits for it

**Before EX**: EW-S1 (numbers). It needs no simulator with cores: its rigs
are two-core rigs of the kind the tree has.

**EX before**: EY, EZ, FA and FC: each builds on a path EX verifies (the
undo read, the name window, the purge horizon premise KG-404 that every heap
`DELETE` and FC's releases rest on).

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
