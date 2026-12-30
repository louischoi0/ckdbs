# Work order PLAN-AE-001 - what a skewed column costs a plan: the index against the walk, and a join's order, read before any column statistic is built

Status: **CLOSED 2026-12-30** (§7; opened 2026-12-29, §4a; written 2026-12-28). New letters in
`PLAN` (`docs/rules/rule-document-ids.md` rule 2.3). Exploratory: it measures and
builds nothing in the engine. PLAN-AE-002, written the same day, is the
build it decides on.

Written by CLA on `plan-ae-column-statistics` from `6de94af6c`
(`origin/dev`), documents only, on the operator's word of 2026-12-28 (KST),
given in Korean and rendered in `raft-marks-2026-12-28.md` §1. **Nothing was
built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `PLAN-AE-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `6de94af6c`; `[measured]` with its results file;
`[design]` CLA's proposal, unbuilt; `[assumed]` unverified; `[operator]` the
operator's word.

Related: `instructions/v3.4.0/workorder-cy-managed-statistics.md` (CY: S0's
gate, S2 and S3's design), `instructions/v3.5.0/workorder-ff-planner-inputs.md`
(FF), `docs/spec/index.md` §9 (IX9), `docs/spec/plan-stats.md`,
`docs/spec/parser-v2.md` I12.

## 0. What PLAN-AE-001 is

The engine does not know how a column's values are distributed. CY-S0 asked
in November whether that costs a scenario statement anything, found that it
did not, and the operator took the gate as not passed "for now" (W13). **Two
things were outside that reading**: every scenario column was uniform, and
only join orders were compared, never the arm that reads one relation.

This order reads both, and a third thing the operator's word makes
necessary: **how rough an estimate can be and still choose rightly**. If a
small, old sample chooses as well as an exact count, the gathering can be
made as light as PLAN-AE-002's priority asks.

## 1. Survey

### 1.1 What the code does `[source-read]`

- **Selectivity is three constants**: 0.01 for an equality, 0.3 for one end
  of a range, 0.5 for the rest (`include/kds/exec/join_order.hpp`,
  `kEqualitySelectivity` and the two after it). `EstimateChain`'s conjunct
  loop prices by operator and column, not by the literal's value.
- **They reach a join's order only.** Which index a step takes, and whether
  it takes one, is `f(shape, catalog)`: the longest usable key prefix, then
  the lowest oid (IX9). An index stands ahead of a walk however unselective
  its key (KG-209). **So a column statistic alone changes no index choice.**
- **`ADVISE PLAN` refuses a statement over one relation** `Unsupported`, and
  its proposal is an order with no `ACCESS` pin (`HandleAdvisePlan`,
  `parser-v2.md` I12).
- **Either arm can be forced today, with no build**: a statement's own
  clause, `PLAN (ACCESS t SCAN)` or `PLAN (ACCESS t INDEX <name>)`
  (`manual/sql/sql.md`).

### 1.2 What was measured before `[measured]`

| what | reading | where |
|---|---|---|
| join order, 5 scenario joins at 3 sizes, **uniform columns** | no forced order beat the planner's by 15 % in any of 15 cells; the constants were 0.08x to 12.5x of the truth | `bench/v3.4.12/results-cy-s0-premise-v3.4.12-18-ge0cd5a93.md` |
| a 200-row range | 11 % slower with the index than without | `docs/spec/index.md` §9 |
| an equality returning about 1/16 of `books` | 164.6 µs indexed, 148.5 µs not; not attributed | KG-012 |
| a write by an index arm | level at 1 row in 10, 11.2 % slower at 1 in 2, at 100,000 rows | KG-325 |

CY-S0's figures are server CPU as well as p50, and older than the rule of
2026-12-04 that judges by throughput, p50 and p99 (`bench/README.md`). They
are quoted, never pooled with this order's.

### 1.3 What CY-S0 left owed

Its log names two cases a reopening would rest on: a skewed column, and the
first compile with relation priors and no posterior - the one `fixed`
captures and keeps.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | On a skewed column, one shape's hot value is served better by the walk and its rare value by the index, so no single arm is right for the shape | one arm is best, or within the spread of best, at every value in every cell |
| H2 | The crossover, as a share of the relation's rows, moves little enough with row count that one priced rule finds it | the share at which the arms cross differs by more than 3x across the row counts read |
| H3 | Under `fixed`, a first compile with priors alone captures a join order on a skewed column that a true frequency would not have chosen, and it is slower | every captured order is within the spread of the best forced order |
| H4 | **A rough estimate chooses as well as an exact one**: a sample of at most 1 % of the leaves names the same arm as the true count everywhere but near the crossover | it names the wrong arm at a cell where the arms differ by 15 % or more |
| H5 | **An old estimate chooses as well as a new one**: a distribution gathered before the relation doubled, its skew kept, names the same arms | as H4 |

H4 and H5 are what lets accuracy and freshness give way in PLAN-AE-002. If
either is refuted, the refusal is reported to the operator before that order
is opened; the priority itself is not re-argued here.

## 3. Rules

- **R1** No engine change, no setting, no new statistic. Arms are forced by
  the statement's `PLAN` clause, orders by `join_order` or that clause.
- **R2** The estimate of H4 and H5 is computed **outside the server**, by a
  kept script over the generated data. It stands in for a gather and is
  stated as one that was not run in the engine.
- **R3** Leaves are sampled, not rows, since that is what a gather would
  read. The data is laid out twice: the skewed column scattered over the
  tuple key, and clustered along it, where a leaf sample is at its worst.
- **R4** The bar is throughput, p50 and p99 (`bench/README.md`, "What a
  change is judged by"); server CPU is reported beside them and decides
  nothing.
- **R5** The perf archive is read first; a case it holds is not measured
  again (`CLAUDE.md`).
- **R6** Every arm's reply is compared with the other's. A difference is a
  bug, filed and reported, and stops the stage `[quiet-wrong]`.

## 4. Items (PLAN-AE-001-Q), CLA's proposals

Q0 to Q4 are marked in §4a, Q4 as S1 opened.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether and when it is opened | (a) now; (b) after the TPC-C work in hand | the operator's. A single-key transaction gains almost nothing from this, so CLA sees no harm in (b) |
| Q1 | **The gate that opens PLAN-AE-002** | (a) one shape, on a distribution a KDS application plausibly has, where the arm or order taken today is 15 % or more worse at p50 than the one a true frequency would choose, in each of 3 interleaved pairs, with p99 and throughput no better; (b) build regardless; (c) a scenario statement only | (a): CY-Q15's 15 % kept, its metric moved to today's bar. (c) is what CY-S0 already answered |
| Q2 | Which distributions | (a) a status column (95 / 4 / 1 %), a Zipf column (s = 1), and a uniform one as control; (b) (a) and a real data set the operator names | (a), and (b) where one is named: the first two are CLA's idea of an OLTP column, not evidence that one exists |
| Q3 | Sizes and cores | (a) 10,000, 100,000 and 1,000,000 rows, in memory, `cores = 1`; one cell past the pool | (a): the widest that fits the stage's 25 minutes; what is cut is stated |
| Q4 | The method (`DEV-...`) | asked when S1 opens | `DEV-ASIS` is enough for reads held in memory, where no device is read; the cell past the pool needs a gated or fixed one |

## 4a. Marks

Each is **CLA's proposal, adopted under auto gate (runner run
1798531062799, or the run its row names)**, 2026-12-29; none is the operator's word on the item, and
each is the operator's to change.

| | adopted |
|---|---|
| Q0 | (a), opened now: the runner was given the order to run |
| Q1 | (a): 15 % at p50, in each of 3 interleaved pairs, p99 and throughput no better |
| Q2 | (a): the three columns, and a fourth of stated shares that places the crossover (`plan-ae-001-s0-census.md` §4). No real data set was named |
| Q3 | (a), cut to what S1's 25 minutes hold |
| Q4 | `DEV-ASIS` for every S1 cell, held to cells that read no device: each block records the server's device bytes read, and a cell with any is not compared. The cell past the pool is served by the operating system's page cache (the data file is not opened `O_DIRECT`) and is stated as that; a cell that reads the drive needs a gated or fixed method, and is cut to S1's budget (runner run 1798541624487) |
| Q4, for S2 | `DEV-ASIS` again, on Q4's terms: joins held in memory, each block's device bytes recorded, a cell with any not compared (runner run 1798553475310) |
| S4, the verdict | **Q1's gate is met, and PLAN-AE-002 is proposed whole, after PLAN-AG-001's S5 reads `CAP`** (§7, S4; the stage corrected from S3 at the close). It is not opened by this mark: its header asks the operator's word, and §2 asks that H4's refutation be reported first (runner run 1798630061031) |
| H4's bound | "at most 1 % of the leaves" is read as "or one leaf, where that is more": at 10,000 rows one leaf of 91 is already 1.1 % (runner run 1798538358929) |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no run: the archive's and `bench/`'s readings of an indexed read against a walk; which statements of the scenarios and of C01 to C04 have an indexed, non-unique equality or range; that the `PLAN` clause forces each arm (`ANALYZE`, `arm=plan`); the data generator and the sampling script | `plan-ae-001-s0-census.md`, the scripts |
| S1 | One relation: index against walk over the share of rows matched (0.01 % to 95 %), Q2's columns, Q3's sizes, a narrow and a wide row, a btree and a heap, with and without `LIMIT 10`. H1, H2 | `bench/<version>/results-plan-ae-001-s1-<describe>.md` |
| S2 | Joins: a two- and a three-relation join filtered on the skewed column, every order forced, against the order a fresh server captures with priors and no posterior, first on a hot and first on a rare value. H3, and CY-S0's owed case | `...-s2-...` |
| S3 | The estimate: samples of 0.1, 1, 5 and 100 % of leaves, taken before and after the relation doubles, each put through S1's crossover; the arm named against the best arm measured. H4, H5. Offline, no load on a server | `...-s3-...`, with the smallest sample that held |
| S4 | The verdict against Q1, put to the operator: open PLAN-AE-002 whole, its advice alone, or neither | this file §7, `known-gaps.md` KG-012, KG-209, KG-277 |

S1 to S3 land results and no code, so the suite is not owed; each results
file gets a review of its arithmetic from the raw output, as CY-S0's did.

## 6. What PLAN-AE-001 does not do

- It opens neither CY-S2 nor FF. **It takes over from FF** the part of FF-S0
  that sweeps selectivity for a read, and gives FF-Q2 its evidence; an
  engine that itself declines an index by a count stays FF-Q1's.
- It measures no correlated pair of columns (CY-S3; PLAN-AE-002 §6).
- It measures no write's arm: KG-325 holds that reading.
- It does not measure a gather's effect on a running workload. No column
  gather exists to measure; that is PLAN-AE-002's first gate.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-28

Documents only, from `6de94af6c`. Nothing built or measured; the suite not
executed; no review. §1.1 was read from source and specs in the writing
session. The perf archive was not read.

### S0 landed 2026-12-29

[verified] The `PLAN` clause forces each arm: 8 shapes on a btree and a heap,
both arms, `arm=plan` and nothing declined, each reply's count that of the
generated data, both orders of a join; at `f878c3287`
(`v3.7.9-52-gf878c3287`), 10,000 rows, `cores = 1`. Nothing was timed.
`plan-ae-001-s0-census.md`; raw output in
`bench/v3.7.9/archive/plan-ae-001-s0/`.

- No kept reading sets an index against a walk on a skewed column, and no
  scenario statement filters one at a share near a walk's.
- The index arm collects a value's every entry under a `LIMIT 10`: 9,500
  read for 10 rows, against 10 examined by the walk. H1's likeliest witness.
- [hypothesis] H4 is at risk on clustered data: a 1 % sample of leaves never
  saw a 1 % value in 90 % of trials. S3 decides.
- §1.1 is corrected by census §5 (a Transition raises the equality's 0.01; a
  closed tuple key range is priced by its span). §5's "no run" is read as "no
  timing": the clause check ran a server.
- Beyond the stage: five examples of `manual/sql/sql.md` used an alias
  without `AS`, which the grammar refuses, and were corrected.

Review (`critics-developer`): no fault in the scripts' logic; seven wrong or
overstated claims of the census, all corrected; its point that replies were
compared only with each other was taken after it, `arms.py` now checking the
data's own counts, and that edit was run but not reviewed again. Not taken:
naming the index that ran, each predicate having one. **Suite: not
executed**, no build input changed. Overhead: not measured, nothing built.
**Not offered to `dev`**: rule 2b takes a stage whose suite is green and rule 3
names an unrun one, so the close carries it (`rule-dev-branch.md`).

### S1 landed 2026-12-29

[measured] `bench/v3.7.9/results-plan-ae-001-s1-v3.7.9-54-g6fbb56436.md`, raw
output in `bench/v3.7.9/archive/plan-ae-001-s1/`; on `wf-plan-ae-001` at
`6fbb56436` (`v3.7.9-54-g6fbb56436`), `DEV-ASIS`, eleven relations, three rounds,
every reply that of the generated data.

- [verified] **H1.** `st = 1` (95 %) is 2.7 to 4.5 times slower by the index the
  engine takes, `st = 3` (1 %) 2.3 to 5.5 times faster by it, at p50, with p99 and
  throughput agreeing.
- [verified] **H2 without a `LIMIT`**: the arms cross at 6.0 to 6.3 % of the rows
  at 10,000 rows and 3.5 to 4.0 % at 1,000,000.
- [refuted] **H2 under `LIMIT 10`**: 1.2 to 1.3 % against 0.13 to 0.15 %, past its
  3x. A price that counts rows still names the arm on scattered data; on
  clustered data it fails, 6 cells of 24, for what no frequency holds.
- **The `LIMIT 10` loss needs no skew** (the uniform control loses 2.6 times): the
  index arm collects every entry first. For S4: time `ORDER BY id LIMIT 10`, whose
  walk stops (IX8c), before weighing a statistic for these shapes.
- Q1's gate is S4's to read; S1 gives it its first shape.
- **Cut**: a cell that reads the drive (Q4). About 30 minutes of the 25, a tenth of
  the lock waits counted; one top-up attempt measured nothing, its relation name
  being stale.

Review (`critics-developer`, twice: the main run, then the top-up and the
corrected file): no fault in the driver affecting a figure and no verdict changed;
12 and 12 findings on the text, all taken. The second round's corrections were not
reviewed again. **Suite: not executed**, no build input changed. Overhead: not
measured, nothing built. **Not offered to `dev`**, as S0.

### S2 landed 2026-12-29

[measured] `bench/v3.7.9/results-plan-ae-001-s2-v3.7.9-55-gc848e5ab5.md`, raw
output in `bench/v3.7.9/archive/plan-ae-001-s2/`; on `wf-plan-ae-001` at
`c848e5ab5` (`v3.7.9-55-gc848e5ab5`), `DEV-ASIS`, two index designs, up to
1,000,000 rows, three rounds, 128 captures, every reply that of the generated data.

- [verified] **H3, where the indexes give the orders a choice** (join key and filter
  column in one index): the order captured on priors alone loses to the best order at
  10 of 53 cells, 1.2 to 11 times without a `LIMIT` and to 226 with one. The engine's
  model given the true share repairs all ten, and loses 1.2 times at one other.
- [refuted] **H3 with one index a column**: the captured order is the best of those
  timed at all 53 cells. What loses there is the index `t` is entered by: §8a's
  precedence of a literal's index costs 1.2 to 88 times where the joined relation is
  filtered too (`j2`, `j3`), the uniform control included; in `j1` it is the better entry
  for a rare value.
- **One order serves every value.** CY-S0's owed case is worse once the shape's first
  run is folded (up to 1 s): the first value's count fixes the order, and another value
  then runs up to 53 times (hot after rare) or 147 times (rare after hot) slower. A
  column statistic under `fixed` would do the same.
- For S4: a statistic pays only with a plan that reads the value; the capture's use of
  the posterior and §8a's precedence are put there with their costs, neither decided.
- **Cut**: a Transition on the column, a heap, clustered rows, a join key with no
  index, a late capture at 1,000,000 rows. About 20 minutes of the 25, a tenth of the
  lock waits counted.

Review (`critics-developer`): the figures recomputed and right; two claims wrong and
corrected - the model replica had run without the engine's priors (105 of 106 cells,
not all), and a recommendation to turn §8a round had missed what it costs a rare
value - and nine smaller ones taken. The corrections were not reviewed again. Not
taken: merging the two scripts' verdicts and remount helpers, S1's driver being the
record of its run. **Suite: not executed**, no build input changed. Overhead: not
measured, nothing built. **Not offered to `dev`**, as S0.

### S3 landed 2026-12-30

[measured] `bench/v3.7.9/results-plan-ae-001-s3-v3.7.9-57-gbc0958618.md`, raw output in
`bench/v3.7.9/archive/plan-ae-001-s3/`; on `wf-plan-ae-001` at `bc0958618`
(`v3.7.9-57-gbc0958618`), offline, 2,000 trials a sample size, 185 cells of S1. The rules,
an unseen value's meaning among them, were committed before the first run.

- [refuted] **H4 as written.** At 1 % of the leaves 20 of 168 scattered cells and 7 of 17
  clustered ones name the worse arm in more than 5 % of trials, one of them 2.5 times
  slower in 19 %. **By §2 this is reported to the operator before PLAN-AE-002 is
  opened**; S4 carries it.
- **The smallest sample that held is a count of leaves, not a share: 200, evenly
  spaced**, at every counted cell and layout. Random leaves need 400 of 901 on clustered data.
- [verified] **H5, for leaves of the same number**: age adds no error while the skew is
  kept, which the data keeps by construction. A row count as old as the sample needs about
  twice the leaves under a `LIMIT`.
- Rough beats nothing: today's arm is the worse one at 88 of the 185 cells; a 1 % sample
  leaves 15 past 15 % in expectation, a 5 % one 3.
- For S4, CLA's `[design]`: size a gather in leaves, advise the walk only clear of the
  crossing, leave plain `LIMIT` shapes out, the exact count itself misnaming two of them
  on clustered data by 7 and 23 times.
- **Not read**: a statistic that keeps only the commonest values, S2's join orders under a
  sampled share, a skew that drifts, a doubled clustered relation under a `LIMIT`. About 6
  minutes of the 25, a tenth of a 45-minute lock wait counted; a first run was cut off with
  its session before any output.

Review (`critics-developer`): the figures recomputed, some by separate code, no fault in the script
and both verdicts standing; sixteen findings on the text, all taken, the heaviest a
recommendation of 100 spaced leaves that rested on the random ones' figures, now 200 and
checked against every cell. The corrections were not reviewed again. **Suite: not
executed**, no build input changed. Overhead: not measured, nothing built. **Not offered
to `dev`**, as S0.

### S4 landed 2026-12-30: the verdict

[measured] `bench/v3.7.9/results-plan-ae-001-s4-v3.7.9-58-g909786a7b.md`, raw output in
`bench/v3.7.9/archive/plan-ae-001-s4/`; on `wf-plan-ae-001` at `909786a7b`
(`v3.7.9-58-g909786a7b`), `DEV-ASIS`, 55 cells, three rounds, every reply that of the
generated data. The timing S1 asked for, 102 s.

**Reported to the operator before PLAN-AE-002 is opened, as §2 requires: H4 is refuted.**
A sample of 1 % of the leaves does not choose as well as an exact count (S3: 20 of 168
scattered cells and 7 of 17 clustered ones named wrong in more than 5 % of trials). 200
evenly spaced leaves did, at every counted cell.

**1. Q1's gate is met.** `WHERE st = 1` with no `LIMIT`, on the 95 / 4 / 1 % column: the
index the engine takes is 2.7 to 4.5 times slower at p50 than the walk in every round, p99
and throughput agreeing (S1). S2 adds ten join cells of 53, 1.2 to 11 times without a
`LIMIT`. "A distribution an application plausibly has" is Q2's assumption: no real data set
was named, and S0 found no scenario statement that filters at such a share.

**2. How much of the loss is a column statistic's to repair.**

| loss | size | what repairs it |
|---|---|---|
| a plain `LIMIT` on one relation | the largest: to 2,140 times; the uniform control 1.1 times at 10,000 rows, 2.7 to 36 at more | **no statistic**: a walk that stops, 14 to 20 µs at all 55 cells (S4). `PLAN-AG-001`, change A |
| one relation, no `LIMIT`: **the gate's shape** | 1.2 to 4.5 times | a frequency and a plan that reads the value; **or `PLAN-AG-001`'s change C, `CAP n`**: one pin for every value, its `n` from the row count, unmeasured |
| a join, one index on both columns | 1.2 to 11 times | a frequency, in a variant or under `planned`. Under `fixed`, PLAN-AE-002-Q9 (a) gives one order for every value, not priced here |
| a join, one index a column, the joined relation filtered too | 1.2 to 88 times | `index.md` §8a's precedence and a frequency together (S2) |

**3. The verdict, CLA's proposal: open PLAN-AE-002 whole, after `PLAN-AG-001`'s S5 reads
`CAP`** (its H5; `CAP` is built at its S3, on a further word of the operator by its Q0 (a)) (§4a; adopted under auto gate as the proposal put to the operator, the order itself
**not opened**).

- **Not its advice alone, as the engine stands.** Relation counts and the constants price every
  value of a column alike, so an advice from them cannot tell `st = 1` from `st = 3`. With `CAP`
  built, and PLAN-AE-002-R12 amended to admit a `CAP` pin priced by a constant, it could: a bound drawn from the row count serves both.
- **Not neither**: the gate is met by its own terms. Of S3's 101 counted cells without a `LIMIT`
  today's arm is the worse one at 35; a random sample of 1 % of the leaves leaves 6 past 15 %
  in expectation, one of 5 % leaves 1.
- **`PLAN-AG-001` first**: its change A removes the largest losses with no estimate to be wrong,
  on clustered data too, where the exact count errs; and its C may take the gate's own shape. If
  C holds its H5, what is left for a statistic is joins, and Q1's gate is read again on
  S2's ten cells before PLAN-AE-002 is opened.
- **`PLAN-AG-001` is itself not opened.** If it is not to be, this proposal stands without it,
  plain `LIMIT` shapes still left out.
- **Trade-off**: waiting leaves the losses of the table in place. A single-key transaction gains
  nothing either way (Q0), and PLAN-AE-002's default, `auto`, puts a gather on every instance.
- **Meanwhile, with no build**: `ORDER BY id` beside a `LIMIT`; a stored plan with a
  `WHEN ARG(k) = <hot value>` variant, or the statement's own `PLAN` clause.

What it changes in PLAN-AE-002 is proposed there (its §7), unmarked.

**4. Left to the operator, neither decided**: whether a capture leaves out the posterior's
counts (`parser-v2.md` I12, `plan-stats.md` PS9, PS12), and `index.md` §8a's precedence. S2
holds the cost of each side.

Review (`critics-developer`): the figures recomputed from the raw output by separate code, no fault
in the driver, the gate met. Twelve findings on the text and the reasoning, all taken. The
heaviest: the first verdict left out `CAP`, counted `LIMIT` losses it had given to
`PLAN-AG-001`, and read `fixed` against PLAN-AE-002-Q9. The corrections were not reviewed again.
**Suite: not executed**, no build input changed. Overhead: not measured, nothing built. **Not
offered to `dev`**, as S0.

### The close, 2026-12-30

On `wf-plan-ae-001`, `origin/dev` at `84c967649` merged in as `85bb97ade`
(`v3.7.9-69-g85bb97ade`). One conflict, `instructions/milestones.md`: both sides had added
rows, and all are kept. `PLAN-AG-001`'s file came with the merge, and S4 was read against
it: `CAP`'s reading is its S5's, not its S3's, corrected in S4's entry.

- **The hypotheses**: H1 holds; H5 holds for samples of the same number of leaves, the skew
  kept by construction and a doubled clustered relation's `LIMIT` cells not read; H2 holds without a `LIMIT` and is refuted under one; H3
  holds where one index carries both columns and is refuted with one index a column; H4 is
  refuted, 200 evenly spaced leaves being what held.
- **The gate (Q1) is met.** Proposed and not opened: PLAN-AE-002 whole, after `PLAN-AG-001`'s S5
  reads `CAP` (S4).
- **Left to the operator, neither decided**: whether a capture leaves out the posterior's counts,
  and `index.md` §8a's precedence (S4, 4).
- [verified] The full suite at `85bb97ade` (Debug, `-j4`), the first of this milestone: 0 failed of
  6,491, 2 of them skipped, 2 more disabled. Only documents changed after it. Not executed: a
  sanitizer build, the nightly label.
- **Overhead: not measured, and none is owed.** The branch changes no build input: beside
  documents it adds nine Python scripts under `tools/`.
- [verified] `critics-developer`, over the branch whole: the headline figures of S1 to S4
  recomputed from the raw output by separate code and right, no verdict changed, no row lost by
  the merge. Eight findings on the text, all applied, none rejected: the stage that reads `CAP`;
  a condition missing from KG-209's join line; H5's limits; PLAN-AE-002-R12 against an advised
  `CAP`; one order for every value, now in KG-277; this list's gaps; an alias in `README.md`;
  stale status lines. The corrections were not reviewed again. It did not read S0's census, S2's
  model replica or the wait tables.
- **Left owed**: a cell that reads the drive, a real data set, a Transition on the column, a join
  over a heap, on clustered rows or with no index on its key, a late capture at 1,000,000 rows,
  S2's orders under a sampled share, a statistic that keeps only the commonest values, a skew
  that drifts, a doubled clustered relation under a `LIMIT`.
- `kSuperBlockVersion` did not move, so no `y` tag is due. **No `z` tag was made**: `dev` takes
  no version tag (`rule-dev-branch.md` rule 6), and nothing the engine enforces changed.
- Landed: merged into `dev` by the close's merge of `wf-plan-ae-001`. `main` is untouched.
