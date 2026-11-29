# Work order FJ - Cabin and Waystone: the one store's gate, the controller that accelerates nothing unasked, and the directories

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 14 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FJ-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Multi-core state", "Page
reclamation", "The read and update paths (BN)", "Column slots and
`ADD`/`DROP COLUMN` (BW)", "Expression and predicate Cabins (AQ)", "The
advisory optimizer, in the background (CA)", "The Waystone opt-in (CF)",
"Catalog chains past the old ceiling", "The Cabin controller's signal is a
candidate's (DI-S2)", "Captured plans (CX)", "Key sets (CU)", "The audit's
logic defects (G27-G42)", "A primary key over the Keystone (DR)";
`instructions/v3.2.0/known-gaps-coverage.md`.

## 0. What FJ is

Kind: the droppable accelerators; invariants 8 and 9 bound every item.

Both accelerators are droppable without changing a result, so every entry
here is a cost or a gap in what they accelerate. A Cabin builds rarely on a
busy instance because the banking gate refuses while anything is unresolved
anywhere; a cabined join can be refused for its budget where the uncabined
join answers; with the controller on and no plan naming its Cabins it
accelerates nothing; a list observes nothing and a list that misses can
never end the miss; a column Cabin's `CREATE` takes no relation lock; an
orphan set lives until a restart. Waystone: two cores can strand a trail,
nothing deepens a directory, an opt-in lapses at a fingerprint bump, every
mount dirties every `sys.patterns` page and warms up again.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

29 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-044 | 631 | Multi-core state | Two cores recording one pattern can strand a trail in a directory slot | fix | FJ-S4 |
| KG-045 | 645 | Multi-core state | Nothing deepens a Waystone directory, and a deepening would be a third root writer | fix | FJ-S4 |
| KG-046 | 659 | Multi-core state | A Cabin builds rarely on a busy instance, and that is the price of one store | fix | FJ-S1 |
| KG-047 | 683 | Multi-core state | A cabined join whose misses are all recording touches walks once per outer row, and can be refused for its budget where the uncabined join answers | mark | FJ-S1 |
| KG-082 | 1277 | Page reclamation | An orphan Cabin set lives until a restart | fix | FJ-S3 |
| KG-115 | 1798 | The read and update paths (BN) | Waystone records a trail for a point `SELECT` by tuple key only if an operator opted the shape in | measure | FJ-S4 |
| KG-162 | 2183 | Column slots and `ADD`/`DROP COLUMN` (BW) | The CABIN AUTO controller's memory-resident entry is keyed by (relation, position) | fix | FJ-S3 |
| KG-164 | 2194 | Column slots and `ADD`/`DROP COLUMN` (BW) | A column `CREATE CABIN` takes no relation lock | fix | FJ-S3 |
| KG-166 | 2215 | Expression and predicate Cabins (AQ) | A column Cabin's `CREATE` and `DROP` take no relation lock | fix | FJ-S3 |
| KG-185 | 2344 | The advisory optimizer, in the background (CA) | The advisory work still runs on the statement | fix | FJ-S2 |
| KG-189 | 2398 | The Waystone opt-in (CF) | Warm-up after every mount | fix | FJ-S4 |
| KG-190 | 2402 | The Waystone opt-in (CF) | An opt-in lapses at a `kFingerprintVersion` bump | fix | FJ-S4 |
| KG-191 | 2408 | The Waystone opt-in (CF) | The refill: a whole-chain scan of `sys.patterns` per core per schema word move, while anything is opted | measure | FJ-S4 |
| KG-192 | 2415 | The Waystone opt-in (CF) | An opt-in is a shape under what it bound | fix | FJ-S4 |
| KG-193 | 2431 | The Waystone opt-in (CF) | The opted path's own costs are left as built | fix | FJ-S4 |
| KG-194 | 2439 | The Waystone opt-in (CF) | The mount's per-opted-row directory create is unmeasured | measure | FJ-S4 |
| KG-195 | 2445 | The Waystone opt-in (CF) | Measured at CF-S2's close, at `cores = 1` | measure | FJ-S4 |
| KG-198 | 2503 | Catalog chains past the old ceiling | Every mount dirties every `sys.patterns` page | fix | FJ-S4 |
| KG-251 | 2849 | The Cabin controller's signal is a candidate's (DI-S2) | A candidate is a relation and a column position, not a column | fix | FJ-S2 |
| KG-252 | 2854 | The Cabin controller's signal is a candidate's (DI-S2) | A fingerprint whose candidacy moves between two columns of one relation is two signals | fix | FJ-S2 |
| KG-253 | 2858 | The Cabin controller's signal is a candidate's (DI-S2) | One fingerprint is now as many signals as the relations it targets, plus one for its executions with no candidacy, under the same 4,096 cap | measure | FJ-S2 |
| KG-254 | 2865 | The Cabin controller's signal is a candidate's (DI-S2) | A dropped relation's signals are not forgotten at the drop | fix | FJ-S2 |
| KG-291 | 3172 | Captured plans (CX) | With the cabin controller on and no plan naming its Cabins, the controller accelerates nothing | fix | FJ-S2 |
| KG-304 | 3357 | Key sets (CU) | A Cabin set is served only when every value is already observed, and a list observes nothing | fix | FJ-S1 |
| KG-307 | 3372 | Key sets (CU) | A list that misses is counted against its Cabin and can never be the statement that ends the miss | fix | FJ-S1 |
| KG-323 | 3483 | Key sets (CU) | The Cabin controller no longer sees a filter beside a list | fix | FJ-S1 |
| KG-390 | 3966 | The audit's logic defects (G27-G42) | The Cabin controller parks a candidate on a failed catalog read it cannot tell from a permanent refusal | fix | FJ-S2 |
| KG-393 | 3981 | The audit's logic defects (G27-G42) | `IsPinnedClassFrame` takes the map latch for every Bound Cabin frame it is asked about, on a volume with a Waystone directory | fix | FJ-S3 |
| KG-454 | 4356 | A primary key over the Keystone (DR) | `WAYSTONE ON` over a read by an embedded key is refused `Unsupported` | fix | FJ-S1 |

## 2. Rules

- **FJ-R1.** Invariants 8 and 9: no item makes either structure
  authoritative beyond what `cabin.md` C1 states, and deleting either
  wholesale changes no result.
- **FJ-R2.** An accelerator never turns a rows-returning statement into a
  refusal (`cabin.md` §4a).
- **FJ-R3.** CF's premise stands: Waystone is opt-in, and nothing here
  records for a shape nobody opted.
- **FJ-R4.** PO11 stands unless marked: the controller chooses no
  statement's arm.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FJ-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FJ-Q0 | Is FJ opened, and with what scope? | S0, then the Cabin stages; Waystone's (S4) only if S0 finds an opted shape in use that pays | (b) Cabin only | - |
| FJ-Q1 | A recording touch that walks per outer row (KG-047). | the operator's, between DQ-Q2 (b) and (c) as the entry lists them; CLA proposes (c), a bounded number of recording walks a statement | - | - |
| FJ-Q2 | The banking gate (KG-046). | S0 measures how often a Cabin fills on the scenarios' write rates; a per-relation gate is designed only if it does not | (b) the per-value record `cabin.md` §6a lacks | - |
| FJ-Q3 | The controller and plans (KG-291). | `ADVISE PLAN` proposes the `ACCESS ... CABIN` pin for a Cabin the controller made, applying nothing | (b) PO11 reopened | - |
| FJ-Q4 | Column Cabin DDL and the relation lock (KG-164, KG-166, KG-162). | it takes the relation `IS` and is keyed by the column's identity, not its position | (b) left | - |
| FJ-Q5 | Waystone's future (KG-044, KG-045, KG-189, KG-190, KG-198). | the operator's: CF kept it opt-in; if S0 finds no opted shape that pays, FJ proposes removal as CF-Q's unpicked arm rather than repair | - | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FJ-S0** | the census: on the scenarios with the controller on, which Cabins fill, which are read, which opted shapes replay | all of §1 | fill and serve rates; FJ-Q2 read |
| **FJ-S1** | what a Cabin serves and observes | KG-046, KG-047, KG-304, KG-307, KG-323, KG-454 | FJ-Q1, FJ-Q2 marked |
| **FJ-S2** | the controller: its signal, its candidates, its reach | KG-185, KG-251, KG-252, KG-253, KG-254, KG-291, KG-390 | FJ-Q3 marked |
| **FJ-S3** | a Cabin's DDL and its leftovers | KG-082, KG-162, KG-164, KG-166, KG-393 | FJ-Q4 marked |
| **FJ-S4** | Waystone | KG-044, KG-045, KG-115, KG-189, KG-190, KG-191, KG-192, KG-193, KG-194, KG-195, KG-198 | FJ-Q5 marked |
| **FJ-S5** | the close: the four byte-for-byte contract suites green and extended | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FJ does not do

- It does not make the seeded build yield (KG-054, FA's) or free a cleared
  directory's pages (KG-075, FC's).
- It takes up no concept note (CN-6's cache relations are cited, not
  opened).

## 6. What must be met first, and what waits for it

**Before FJ**: EW-S1, FG-S1 and FH-S1.

**FJ before**: FL and FM.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
