# Work order FH - access paths one shape wide: key sets, ordered walks, keyed writes and the key forms

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 12 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FH-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "The scan row (BM)", "Key sets
(CU)", "A write found by a key (DU)", "Ordered walks (CV)", "Locking reads
(DC)", "The heap as data pages (DN)", "Views (DP)", "A primary key over the
Keystone (DR)"; `instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FH is

Kind: the executor; reads 45, updates 25.

CU, CV, DU, DR, EB and DN each built an access path for the shapes its order
named, and each listed the neighbours it left: one list an index probe; a
list on a join's inner relation is a filter; a write whose `WHERE` holds a
subquery takes no arm and walks its relation twice; `ORDER BY <tuple key>
DESC` without a `LIMIT` is still a sort; a reverse walk makes one descent
per leaf; a one-sided range on an indexed column is no index range for a
write; a hashed key's home serves one shape; a descending prefix of an
embedded key is sorted; a non-absorbable view folds its whole body on every
read; the scan kernel holds a conjunct against a literal only. Each is a
shape answered correctly by a slower path.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

32 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-122 | 1856 | The scan row (BM) | The kernel holds a conjunct against a literal only | fix | FH-S4 |
| KG-305 | 3362 | Key sets (CU) | A list on a join's inner relation is a filter wherever the join key enters that relation by an index or a Cabin | fix | FH-S1 |
| KG-306 | 3368 | Key sets (CU) | An index set displaces a literal Cabin probe and a strict tuple key range | fix | FH-S1 |
| KG-309 | 3384 | Key sets (CU) | One list an index probe | fix | FH-S1 |
| KG-310 | 3387 | Key sets (CU) | A list that reaches a longer prefix displaces a single probe | fix | FH-S1 |
| KG-312 | 3397 | Key sets (CU) | A write whose `WHERE` holds a subquery walks its relation twice, whatever key the clause names | fix | FH-S3 |
| KG-313 | 3406 | Key sets (CU) | A write over a bound on the tuple key reads its window since DU-S1 | fix | FH-S3 |
| KG-314 | 3409 | Key sets (CU) | A list on a relation the write only reads | fix | FH-S3 |
| KG-315 | 3412 | Key sets (CU) | A write finds its rows through an index since DU-S2, and through no Cabin | fix | FH-S3 |
| KG-318 | 3432 | Key sets (CU) | The shape is exact | fix | FH-S1 |
| KG-328 | 3538 | A write found by a key (DU) | A collection is held in memory whole | fix | FH-S3 |
| KG-329 | 3542 | A write found by a key (DU) | A held row's resume collects again | fix | FH-S3 |
| KG-331 | 3568 | A write found by a key (DU) | A collection's read error is the statement's | fix | FH-S3 |
| KG-332 | 3572 | A write found by a key (DU) | A write whose `WHERE` holds a subquery takes no arm and no bound | fix | FH-S3 |
| KG-333 | 3575 | A write found by a key (DU) | `PURGE` takes no list and no index | fix | FH-S3 |
| KG-334 | 3577 | A write found by a key (DU) | A one-sided or strict range on an indexed column is no index range | fix | FH-S3 |
| KG-339 | 3606 | Ordered walks (CV) | A root growth on another core makes the rest of a reverse walk pay hops | measure | FH-S2 |
| KG-341 | 3619 | Ordered walks (CV) | A reverse walk makes one descent per leaf | fix | FH-S2 |
| KG-342 | 3623 | Ordered walks (CV) | The reverse walks are priced without their descents | fix | FH-S2 |
| KG-343 | 3628 | Ordered walks (CV) | `ORDER BY <tuple key> DESC` without a `LIMIT` is still a sort | fix | FH-S2 |
| KG-344 | 3630 | Ordered walks (CV) | An ordered index step's decline holds every match | fix | FH-S2 |
| KG-345 | 3638 | Ordered walks (CV) | An ordered index walk resolves entry by entry | fix | FH-S2 |
| KG-348 | 3664 | Locking reads (DC) | A locking read finds its rows by the write's arms and no others | fix | FH-S3 |
| KG-396 | 4001 | The heap as data pages (DN) | A heap's Keystone bounded at one end, with no order to stop it, is a walk | fix | FH-S2 |
| KG-427 | 4188 | Views (DP) | A non-absorbable view folds its whole body on every read | fix | FH-S5 |
| KG-437 | 4247 | A primary key over the Keystone (DR) | A page by key keeps its cost beside a conjunct on another column | fix | FH-S1 |
| KG-443 | 4294 | A primary key over the Keystone (DR) | A hashed key's home serves one shape | fix | FH-S4 |
| KG-445 | 4308 | A primary key over the Keystone (DR) | A row off its home stays off it | fix | FH-S4 |
| KG-447 | 4317 | A primary key over the Keystone (DR) | A hashed relation's walk is in hash order | fix | FH-S4 |
| KG-448 | 4322 | A primary key over the Keystone (DR) | A row may name another key's home | fix | FH-S4 |
| KG-449 | 4325 | A primary key over the Keystone (DR) | A descending prefix of an embedded key is sorted | fix | FH-S2 |
| KG-450 | 4334 | A primary key over the Keystone (DR) | An embedded key's literal prefix with a join on a column past the key is a range per outer row | measure | FH-S1 |

## 2. Rules

- **FH-R1.** A new arm answers byte for byte what the arm it replaces
  answers; the contract suites (index, cabin, inner-build, waystone) are
  extended with it.
- **FH-R2.** An arm is built for a shape S0 finds in a scenario or that the
  operator names; a shape nobody runs is listed and left.
- **FH-R3.** The CRUD weights order the stages: a read's shape before a
  write's of the same gain.
- **FH-R4.** Every new arm can be declined by FF's count and pinned or
  forbidden by a plan.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FH-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FH-Q0 | Is FH opened, and with what scope? | S0's census; then the shapes it ranks, at most one stage a shape family | (b) the write shapes only (the pending question below decides the largest) | - |
| FH-Q1 | A write whose `WHERE` holds a subquery (KG-312, KG-332). | the operator's: `docs/pending/keyed-write-beside-a-subquery.md` is pending | - | - |
| FH-Q2 | A reverse walk's descents and its price (KG-341, KG-342, KG-339). | a leaf's left sibling reached without a descent only if DK's and DM's findings allow it; else priced with its descents so the planner sees it | (b) left | - |
| FH-Q3 | The hashed key's home for more shapes (KG-443, KG-445, KG-447, KG-448). | S0 counts which shapes the scenarios' hashed relations run; none built before it | - | - |
| FH-Q4 | A non-absorbable view's fold (KG-427). | the conjuncts that are safe to push into a derived table pushed, with the query layer's BU-Q7 `[quiet-wrong]` rule restated for each | (b) left | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FH-S0** | the census: every entry's shape searched for in the scenarios and the drivers; each priced against the arm that would serve it | all of §1 | the ranking by weighted server CPU |
| **FH-S1** | key sets and index entry | KG-305, KG-306, KG-309, KG-310, KG-318, KG-437, KG-450 | each ranked shape served, contract suites extended |
| **FH-S2** | ordered and reverse walks | KG-339, KG-341, KG-342, KG-343, KG-344, KG-345, KG-396, KG-449 | FH-Q2 marked |
| **FH-S3** | writes found by a key, and the locking read's arms | KG-312, KG-313, KG-314, KG-315, KG-328, KG-329, KG-331, KG-332, KG-333, KG-334, KG-348 | FH-Q1 marked |
| **FH-S4** | the key forms and the kernel | KG-122, KG-443, KG-445, KG-447, KG-448 | FH-Q3 marked |
| **FH-S5** | views | KG-427 | FH-Q4 marked |
| **FH-S6** | the close: the scenarios, the overhead measurement on the shapes not touched | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FH does not do

- It builds no index-only scan and no new index kind.
- It does not make a set-driven statement yield (KG-320, FA's).

## 6. What must be met first, and what waits for it

**Before FH**: EW-S1 and FF-S3.

**FH before**: FJ (a Cabin arm for a list or a write is an access path too,
KG-304, KG-315's Cabin half) and FM.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
