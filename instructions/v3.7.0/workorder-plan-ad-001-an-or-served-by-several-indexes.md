# Work order PLAN-AD-001 - an `OR` across columns served by several indexes: each branch's tuple keys collected, made distinct and sorted, then resolved once

Status: **WRITTEN 2026-12-17, not opened.** New letters in `PLAN`
(`docs/rules/rule-document-ids.md` rule 2.3). It continues the set CU built
for one column (`instructions/v3.4.0/workorder-cu-key-set-access.md`) and
needs neither PLAN-AB-001 nor PLAN-AC-001, whose rewrites bring more
statements to it (§1.3).

Written by CLA on `plan-ad-001-or-by-several-indexes` from `8d02f30cf`
(`origin/dev`, `v3.7.5-6-g8d02f30cf`), documents only, on the operator's
word of 2026-12-17 (KST), given in Korean and rendered in
`raft-marks-2026-12-17.md` §3. **Nothing was built for this order, no suite
was run and no `critics-developer` review was made of it.** Inside this file
`S0`, `R1`, `Q1` are `PLAN-AD-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `8d02f30cf` with `path:line`; `[measured]` a figure
of §1.2's probe; `[design]` CLA's proposal, unbuilt; `[assumed]` unverified;
`[operator]` the operator's word.

## 0. What PLAN-AD-001 is

`v = 5000 OR id = 7`, with an index on `v` and `id` the tuple key, walks the
relation: an `OR` across columns is a residual and never a key. Each branch
alone is a descent.

**The method is the operator's** `[operator]`, as CLA recommended it: the
branches' tuple keys are collected from their indexes, made distinct and
sorted, and each is resolved once, in order, the `OR` asked again of every
row. It is the place PostgreSQL's `BitmapOr` takes, with tuple keys for a
bitmap `[assumed]`. The other method, Oracle's expansion into a `UNION ALL`
of branches that exclude one another `[assumed]`, is not taken.

## 1. Survey

### 1.1 What the code does `[source-read]`

- **An index step is already two phases.** Phase 1 collects the entries'
  tuple keys between a pair of bounds, each once by `seen_tuple_keys_`;
  they are sorted; phase 2 resolves each through the clustered tree, or on
  a heap at the entry's rowid (`src/exec/step_vm.cpp:1683` on).
- **Phase 1 already runs over several pairs of bounds** for a value list on
  one column of one index, into one seen set (IX8b, CU-R2 `[quiet-wrong]`).
  What is missing is several indexes.
- **A write collects the same way**: `CollectWriteKeys`
  (`src/server/command_dispatcher.cpp:14810`) appends each range's keys,
  drops those outside the window, sorts, makes distinct, and each is written
  by the point arm, ascending. **It has a cap**: past `max_locks_per_txn`
  entries the first collection is dropped and the next arm answers (DU-Q2).
  A read has none.
- **Output order is the tuple key's** for every index step (IX8a), so a
  structure never reorders a reply.
- **An index is a superset**: maintenance is append-only (IX1), a stale
  entry is subtracted by the residual, and duplicates are expected.
- **Index selection is `f(shape, catalog)`: "no statistics, no data, no
  cardinality estimate"** (IX9, `docs/spec/index.md:679`). The spec states
  the price: a 200-row range 11 % slower with the index than without.
- **`IndexProbeOf`** (`src/exec/step_compiler.cpp:1566`) gives one index's
  probe for a step's conjuncts; the tuple key's arms are `TupleKeyBound`,
  `TupleKeySetOf`, `TupleKeyRangeOf`.
- **The kinds and the set**: a value list is an annotation on the
  single-value kind, "so `sys.access_stats` names the structure that served
  and no persisted number moves" (`include/kds/exec/step_chain.hpp`,
  `KeySet`). Several structures have no such kind (Q2).

### 1.2 What it costs `[measured]`

One probe, 2026-12-17 (KST): release binary of `f76f3c381` (its parser and
executor sources are those of `5783d6c4e`), `t` of 200,000 rows with an
index on `v`, client time, median of 7, warm, no measurement lock and other
servers on the host: orders of magnitude only.

| `WHERE` | time |
|---|---|
| `v = 5000 OR id = 7` | 6.61 ms, 2 rows, a full walk |
| `v = 5000` | 0.03 ms |

The walk grows with the relation and the union with the rows matched. **How
often applications write the form is unread**, and CLA recommended it behind
PLAN-AC-001 and the outer join for that reason.

### 1.3 What the readings say `[design]`

- **The union loses when a branch is wide.** `v > 0 OR id = 7` would collect
  an index whole and resolve every row by a descent. IX9 forbids asking the
  data at the compile, so the guard is at the run: a cap on what is
  collected, past which the step walks, as a write's does (R5, Q3).
- **One branch without an arm makes the union useless**: the relation must
  be walked for it. The arm is taken whole or not at all.
- **The neighbours**: `(:a IS NULL OR v = :a)` is PLAN-AB-001's and leaves
  no `OR`. PLAN-AC-001 part A turns `NOT (v != 1 AND id != 7)` into this
  order's shape. Its part B takes `(v = 5 AND ..) OR (v = 5 AND ..)` first,
  by a conjunct every arm above this one can read.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 `[quiet-wrong]` | The union returns what the walk returns, byte for byte and in its order, each row once: under stale entries, a key that left and came back, a row two branches name, a writer between two branches' collections | one cell differs from the same statement under `indexes = off` |
| H2 | A union of narrow branches costs the sum of its branches | §1.2's statement reads above three times the sum of its branches' medians |
| H3 | With the cap, no statement costs more than the walk by more than what was collected before it | a statement whose collection passes the cap reads above 1.2 times its walk |
| H4 | A statement with no `OR` across columns pays nothing read | its compile CPU rises beyond the rep spread, or its chain moves |
| H5 `[quiet-wrong]` | A write by the union leaves what its walk leaves: rows, count, locks, index entries | one cell of the write differential differs |

## 3. Rules

- **R1** The arm stands only where **every** branch of one top-level `OR`
  conjunct has an arm of its own on this step. A branch is a comparison or
  an `AND` of them; its arm is what the ladder's own function gives for the
  branch's conjuncts and the step's top-level ones. A branch that can name
  no row (`v = NULL`, a negative tuple key) is left out of the collection
  and stays in the residual.
- **R2** `[quiet-wrong]` One seen set for all branches. An entry one branch's
  index left behind may name a row that now passes by another's.
- **R3** The `OR` stays in the residual whole, and so does every other
  conjunct: the step downgraded to a walk answers the same.
- **R4** `[quiet-wrong]` The emission order is the tuple key's (IX8a), and
  any sort dropped on that ground stands when the step declines to the walk.
- **R5** The choice of the arm is `f(shape, catalog)` (IX9). What is bounded
  by data is bounded at the run: past the cap the collected keys are dropped
  before a row is emitted and the step walks. Nothing is remembered from it.
- **R6** It ranks below every arm a top-level conjunct gives, and replaces
  only a step that would walk its relation whole. No statement leaves the
  structure that serves it today.
- **R7** Every index read counts its use (`sys.indexes`), a declined
  collection's walk included in the statement's pages. A building index, an
  index dropped under the chain and `indexes = off` decline as they do for
  one index; one branch's decline is the step's.
- **R8** No page is held across two branches' walks, and no new order of
  latches is added.
- **R9** No on-disk format changes. A trail is neither recorded nor
  replayed for the step.

## 4. Items (PLAN-AD-001-Q), CLA's proposals

The method of §0 is the operator's; every item below is unmarked.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether the order is opened, and when | (a) after PLAN-AC-001; (b) now; (c) leave written until a statement that needs it is named | the operator's; CLA recommended (a) |
| Q1 | Which arms a branch may have | (a) the tuple key's equality, list and range, and an index's probe, list and range with both ends; (b) equalities and lists only; (c) a Cabin's too | (a). Not (c): a Cabin answers only for observed values, so a branch's decline would hang on the run's history |
| Q2 | What the step is called | (a) a kind of its own, `kIndexUnion`, its number appended; (b) an annotation on the first branch's kind, as `KeySet` is | (a): no one structure served it, and `sys.access_stats` would name one. S0 reads every place that stores or switches on a kind |
| Q3 | The cap on a read's collection | (a) a constant of entries, provisional until S3 reads the crossover; (b) a share of the relation's rows, from the published prior; (c) none | (a): (b) makes the run depend on a statistics generation; (c) is R5's refutation. The write's cap stays `max_locks_per_txn` |
| Q4 | Which step of a join may take it | (a) the driving step only; (b) any step no join key reaches | (a) first: an inner step is asked once per outer row and would collect again each time, where a walk is built once |
| Q5 | A `LIMIT` with no sort left to do | (a) the union, all branches collected first; (b) the walk, which stops early | (a): the walk's early stop hangs on where the rows lie. S3 reads `LIMIT 1` on a common and on a rare value |
| Q6 | Writes and `FOR UPDATE` | (a) in this order, at S2; (b) a follow-up | (a): the collection, the cap and the point write stand already |
| Q7 | Plans and pins | (a) `ACCESS <relation> INDEX <name>` pins one index and so declines the union, a captured plan prints a form that reads back, and no syntax to pin a union is added; (b) a syntax for it | (a), after S0 reads what `plan_clause=` must print |
| Q8 | The most branches a union takes | (a) 8, provisional; more walks; (b) the value list's bound | (a): each branch is a descent and a pair of bounds, and no statement with more is known |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no build: every switch on and store of an access kind (Q2); plans, pins and templates (Q7); a heap's two questions - what order the declined walk emits (R4) and whether two entries of one tuple key can carry two rowids; the cells of CU and DU that can be taken over | `plan-ad-001-s0-census.md` |
| S1 | Reads: the arm at the compile (R1, R6), phase 1 over several indexes, the cap (R5), `ANALYZE`'s lines a branch; H1's differential against `indexes = off`, with stale entries and a concurrent writer | code, cells, `docs/spec/index.md` §8 and §9, `parser-v2.md` I10, `manual/sql/sql.md` |
| S2 | `UPDATE`, `DELETE`, `FOR UPDATE` (Q6); H5 | code, cells, `docs/spec/index.md` §9a, the same texts |
| S3 | The reading under `mlock measure`: §1.2 again; the crossover that sets the cap, over the share of rows matched, in memory and past it; Q5's `LIMIT`; H2, H3, H4; C01 and C02 for no loss. The close | `bench/<version>/results-plan-ad-001-s3-<describe>.md` |

Four stages: one `z` tag at the close. The full suite and a
`critics-developer` review stand at each stage that lands code.

## 6. What PLAN-AD-001 does not do

- It answers no `OR` whose branches read two relations
  (`a.x = 1 OR b.y = 2`): no set of one relation's tuple keys holds it. That
  is the case the `UNION ALL` method covers and this one gives up.
- It intersects no two indexes for an `AND`.
- It drops no sort onto an index's order (IX8c): a union has none but the
  tuple key's.
- It adds no estimate to the choice of an arm, and does not close IX9's
  stated crossover for a single index.
- It reads no branch that is a function, a `LIKE`, a subquery or a nested
  `OR`; such a branch has no arm, and the step walks.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-17

Documents only, from `8d02f30cf`. Nothing built; the suite not executed; no
review. §1.1 was read from source in the writing session; §1.2 is one probe
without the lock; what is said of PostgreSQL and Oracle was not checked.
