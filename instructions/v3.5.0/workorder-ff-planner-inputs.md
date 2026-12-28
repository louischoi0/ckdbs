# Work order FF - the planner's inputs: priors, selectivity, and an arm chosen by a count rather than a rank

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 10 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FF-S0 waits for the operator's
word.

**Note, 2026-12-28**: `PLAN-AE-001` (written, not opened) takes FF-S0's
sweep of selectivity for a read and gives FF-Q2 its evidence; column
statistics, if built, are `PLAN-AE-002`'s. An arm declined by the engine
from a count stays FF-Q1's.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Testing", "The join planner (CB)",
"Plan statistics (CY)", "Key sets (CU)", "A write found by a key (DU)", "The
heap as data pages (DN)", "Views (DP)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FF is

Kind: plan statistics and access choice.

The engine chooses a join order from a cost model and everything else by
rank. A step's kind, a write's arm and a key set are taken by rule at every
relation size, and past a share of the relation the index arm costs more
than the walk it replaced (KG-325); an indexed read was measured slower than
the unindexed one (KG-012). Under the model, a relation is priced at an
assumed size until its prior is published, a subset no run measured is
priced from three constants, the prior samples four root children, a heap's
prior counts its deleted rows, and there are no column statistics. FF is the
order that decides how far statistics go into the choice of an arm, under
the managed-plan contract: the engine does not change a plan on its own.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

16 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-012 | 164 | Testing | An indexed `books-by-genre` is slower than the unindexed one at 10,000 loans | fix | FF-S3 |
| KG-202 | 2549 | The join planner (CB) | An aggregated join's `SUM` can overflow in one join order and not in another | fix | FF-S4 |
| KG-204 | 2565 | The join planner (CB) | The planner prices a relation at `kAssumedRelationRows` until its prior is published | fix | FF-S1 |
| KG-205 | 2573 | The join planner (CB) | A join subset no run measured is estimated from priors and constant selectivities | fix | FF-S2 |
| KG-206 | 2581 | The join planner (CB) | The prior samples at most four root children and their leaves | fix | FF-S1 |
| KG-208 | 2603 | The join planner (CB) | A block of more than four relations is ordered greedily from priors alone | fix | FF-S2 |
| KG-209 | 2607 | The join planner (CB) | Which kind serves a step is still chosen by rank, not by statistics | fix | FF-S3 |
| KG-275 | 2984 | Plan statistics (CY) | Relation priors and managed objects are kept across a clean shutdown only | fix | FF-S1 |
| KG-276 | 2993 | Plan statistics (CY) | A `GATHER` is behind OLTP by its slicing only | fix | FF-S4 |
| KG-277 | 3008 | Plan statistics (CY) | No column or column-group statistics | mark | FF-S2 |
| KG-279 | 3023 | Plan statistics (CY) | The closing mark is a count, not a checksum | fix | FF-S1 |
| KG-319 | 3436 | Key sets (CU) | A set is taken at every relation size | fix | FF-S3 |
| KG-325 | 3501 | A write found by a key (DU) | The arm is taken by rank and never by a count, and past a share of the relation the index arm costs more than the walk it replaced | measure | FF-S3 |
| KG-397 | 4009 | The heap as data pages (DN) | A heap's planner prior counts its deleted rows until they are released | fix | FF-S1 |
| KG-398 | 4017 | The heap as data pages (DN) | A new join shape is priced blind for about 10 ms | fix | FF-S1 |
| KG-432 | 4205 | Views (DP) | The posterior statistics key and the `planned` memo key carry the base relations only | fix | FF-S2 |

## 2. Rules

- **FF-R1.** The managed-plan contract stands: a captured or an
  administrator's plan is not changed by a statistic; a count chooses an arm
  only where `join_order` lets the engine search.
- **FF-R2.** No statistic is gathered on a statement's path, and nothing
  gathers on its own (CY's rule) unless an item changes that by the operator's
  mark.
- **FF-R3.** A choice by count never refuses a statement its rank-chosen arm
  answers.
- **FF-R4.** Statistics stay unlogged.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FF-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FF-Q0 | Is FF opened, and with what scope? | S0's census of mis-chosen arms first | (b) the arm-by-count alone | - |
| FF-Q1 | An arm chosen by a count (KG-209, KG-319, KG-325, KG-012). | the ladder keeps its rank and gains one decline: an index or set arm is declined where the published prior and the bound's estimated share put its descents above the walk's pages, with `ANALYZE` naming the decline | (b) a full cost comparison of every arm; (c) plan pins only, as today | - |
| FF-Q2 | Column or column-group statistics (KG-277). | the operator's: W13 ruled them out at CY. S0 reports which mis-choices of its census only a column statistic would have avoided | - | - |
| FF-Q3 | Priors kept across a crash (KG-275). | left unlogged; a crash re-seeds within ER's 10 ms | (b) logged | - |
| FF-Q4 | An aggregate that overflows in one join order and not another (KG-202). | the fold's overflow made order-independent or the difference stated in `aggregate.md`; S0 says which is possible | - | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FF-S0** | the census: on the scenarios' statements and a synthetic sweep of selectivity, the arm taken against the cheapest arm by server CPU | all of §1 | the mis-choices, each with the statistic that would have avoided it |
| **FF-S1** | the prior: its sample, a heap's deleted rows, the unpublished relation, the blind 10 ms | KG-204, KG-206, KG-275, KG-279, KG-397, KG-398 | the prior's error measured against true counts at height 2 and 3 |
| **FF-S2** | subsets and keys: constant selectivities, blocks above four relations, the view's key | KG-205, KG-208, KG-277, KG-432 | FF-Q2 marked |
| **FF-S3** | the arm by a count | KG-012, KG-209, KG-319, KG-325 | FF-Q1 marked; S0's mis-choices re-run |
| **FF-S4** | a gather beside OLTP, and an answer that depends on the order | KG-202, KG-276 | FF-Q4 marked |
| **FF-S5** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FF does not do

- It builds no automatic re-gather
  (`docs/pending/statistics-staleness-and-regather.md` is pending with the
  operator).
- It changes no captured plan.

## 6. What must be met first, and what waits for it

**Before FF**: EW-S1 and FE-S1.

**FF before**: FG (a shape whose relation never gets a prior is searched at
every compile, KG-300) and FH (a new arm is added to a ladder that can
decline it).

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
