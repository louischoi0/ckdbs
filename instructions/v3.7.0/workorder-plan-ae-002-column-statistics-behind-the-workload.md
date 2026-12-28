# Work order PLAN-AE-002 - column statistics gathered behind the workload, and an access path advised from them

Status: **WRITTEN 2026-12-28, not opened, and gated**: it opens only on the
operator's word after PLAN-AE-001-S4's verdict. **Follows PLAN-AE-001**
(`workorder-plan-ae-001-what-a-skewed-column-costs.md`), which leaves to it
the build its measurement justifies. It reopens CY-S2, not built by the
operator's ruling W13 of 2026-11-18, and carries CX-S7's advisor to the
access path.

Written by CLA on `plan-ae-column-statistics` from `6de94af6c`
(`origin/dev`), documents only, on the operator's word of 2026-12-28 (KST),
given in Korean and rendered in `raft-marks-2026-12-28.md` §1. **Nothing was
built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `PLAN-AE-002-S0`, `-R1`, `-Q1`.

Tags: as PLAN-AE-001's.

Related: `instructions/v3.4.0/workorder-cy-managed-statistics.md` (CY-S2's
design, CY-R1 to R10, its marks), `docs/spec/plan-stats.md` §9,
`docs/rules/rules.md` §3a, `docs/spec/parser-v2.md` I12, `docs/spec/index.md`
IX9, `docs/pending/statistics-staleness-and-regather.md`.

## 0. What PLAN-AE-002 is

### 0.1 The priority, before anything else `[operator]`

> **Gathering column statistics is asynchronous and must not affect the
> engine's performance. That comes before the statistics being accurate,
> and before their being up to date.**

This is the operator's requirement of 2026-12-28. It ranks three things, and
every choice below is settled by the rank:

1. **The workload's throughput, p50 and p99**: not given up for either of
   the others.
2. **Accuracy**: given up first. A coarser sample, a partial walk or no
   statistic at all is an acceptable outcome.
3. **Freshness**: given up as readily. A statistic may be old, a gather may
   take hours, and no time to finish is promised.

A design, a review finding or a test that would make a statistic more exact
or more recent by making a statement slower is refused on this ground.

### 0.2 The two parts

- **A**: column statistics (CY-S2's object: NULL fraction, distinct count,
  most-common values, histogram), gathered as §0.1 says.
- **B**: `ADVISE PLAN` proposing how a relation is read, one relation
  included, from A's statistics. **Without B, A does not touch the index
  chosen for `status = 'DONE'`**: IX9 reads no statistic, and this order
  leaves IX9 as it is.

The engine still changes no plan by itself. It advises; a DBA or an agent
issues the `CREATE PLAN`.

## 1. Survey `[source-read]`

- **`GATHER STATISTICS ON t`** counts a relation's rows and leaves as a
  sliced run: 16 leaves a slice, at least 2 ms a slice with its wait, the
  relation's `IS` held a slice at a time (`GatherRun`,
  `src/server/command_dispatcher.cpp`; PS20). A column list, `ALL COLUMNS`,
  `GROUP` and `SAMPLE` are refused `NotImplemented`.
- **It is not asynchronous to its issuer**: the statement answers when the
  walk ends. It walks every leaf, on its session's core.
- **It was felt before it was paced**: an unpaced loop of gathers slowed
  OLTP on another core by up to 48 % at p99 (CY-Q31). The pace is a fixed
  rate; **no code read in the run makes a gather slow down because the
  workload is busy**, and a gather of a cold relation larger than the pool
  turns the pool over (KG-276).
- **A binding rule already stands**: a statistic queues no statement, a
  record takes no shared latch, a compile reads a published copy, a
  switched-off consumer collects nothing (`docs/rules/rules.md` §3a). §0.1
  goes further: it also covers what a gather takes of CPU, pool and device.
- **A scan ring is specified** (EV6, `docs/spec/eviction.md` §5): a
  background bulk scan cycles in a few frames of its own. The gather does
  not use it (KG-276).
- **Published objects**, their versions, lock, pending, restore, export and
  import are built for a relation (PS18 to PS22), memory-resident and kept
  across a clean shutdown only.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | **A gather running without end is not seen by the workload**: throughput and each type's p50 and p99 stay inside the spread of the same cell with no gather, at `cores = 1` and above | one of them leaves the spread, in the worse direction, at any cell of S1's matrix |
| H2 | Statements that read no column statistic - point reads and every write - cost the same with the feature built and unused | throughput, p50 or p99 leaves A's spread |
| H3 | At the sample H1 allows, the estimate names the better arm wherever the arms differ by 15 % or more | one such cell of PLAN-AE-001-S1 is named wrong |
| H4 `[quiet-wrong]` | No reply changes: under no statistic, a gathered, a stale, a partial and a deliberately false one | one differential cell differs |
| H5 | The advice, issued as given, brings a mis-served statement to within 15 % of its best arm | one of PLAN-AE-001's shapes does not |

**H1 outranks H3.** If the two cannot be met together the gather is cut down
until H1 holds, and H3 is reported as missed.

## 3. Rules

**The gather** - R1 to R7 are how §0.1 is kept.

- **R1 - asynchronous.** A column gather's statement is answered when the
  request is queued, not when it is done. The work is a background task of
  the instance; no session waits for it, its issuer's included. Its state
  and outcome are read from a view.
- **R2 - nothing on a statement's path.** `INSERT`, `UPDATE`, `DELETE` and
  every read add no counter, no sample, no latch and no branch for column
  statistics. No modification count is kept to decide staleness.
- **R3 - it gives way, and does not merely keep a pace.** Between slices the
  task looks at whether the engine is busy - runnable statements on its
  core, pool pressure, a backlog at the device - and while it is, it does
  not run. The fixed pace is its ceiling when idle, never its entitlement.
  The signals must be ones the engine already keeps (R2); S0 names them.
- **R4 - what is dropped is the statistic, never the statement.** A gather
  that finds no quiet time shrinks its sample, then stops. It publishes what
  it has with its coverage stated, or nothing, by Q4. It never raises its
  share in order to finish, has no deadline, and is refused and cancelled
  before any statement is.
- **R5 - it takes little.** A bounded sample by leaf, a fixed memory cap
  with sketches (CY-Q20 (a)), one gather at a time in the instance, no
  buffer kept warm for it and none of the workload's pages pushed out for
  it, no log record, no lock beyond a slice's `IS`.
  **No page latch or pin outlives a slice**: a scan ring holds its last page
  until its next `Fetch`, and a writer's exclusive request waits for it
  (`eviction.md` §5), so a gather that paused holding one would stop a write.
- **R6 - age and coverage are shown, and correct nothing.** Each object
  shows when it was gathered and what share it read. Neither triggers a
  gather or blocks its use.
- **R7 - off means nothing.** With no gather requested there is no task, no
  tick and no memory for one.

**The use**

- **R8** `[quiet-wrong]` A statistic never changes a result: none declares a
  result empty, skips a step or shortens a walk; every rows value is clamped
  at 1 (CY-R2).
- **R9** No statement waits for a statistic. A compile reads the published
  immutable copy; where there is none, today's constant prices it, byte for
  byte as now (CY-R4).
- **R10** **IX9 stands**: no compile picks an index, or declines one, by a
  statistic. Column statistics are read by `EstimateChain`, `ANALYZE`'s
  estimates and `ADVISE PLAN`. A captured order does not move (CX).
- **R11** `[quiet-wrong]` An object is keyed by relation, column oid and
  column generation, never by name (CY-R7), and is dropped by a change of
  the column's type (TYPE-AB-001 came after CY and is not in its design).
- **R12** `ADVISE PLAN` applies nothing (CX-R5). It reports each arm's
  priced rows, the statistic's age and coverage, and `source=const` where
  only a constant priced it; from a constant alone it proposes no pin.

## 4. Items (PLAN-AE-002-Q), CLA's proposals

The priority of §0.1 is the operator's; every item is unmarked. **Q1, Q2 and
Q3 would change a mark the operator gave in CY**, on the ground that §0.1 is
the later word; until marked, CY's stand.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether it is opened, and how much | (a) A and B; (b) B alone, over relation counts and constants; (c) not | by PLAN-AE-001-S4's verdict |
| Q1 | **The bar for "no effect"**. CY-Q14 (a) allows 5 % at `cores = 1` | (a) inside the spread at every core count, with a gather running without end; (b) CY-Q14 as marked | (a): §0.1 names no allowance. A spread is what a measurement can show; "none" cannot be shown |
| Q2 | **How much is read**. CY-Q4 (a) walks the whole relation by default | (a) sampled by default, at the smallest share PLAN-AE-001-S3 found to hold, with a cap in leaves whatever the relation's size; a whole walk only when written; (b) as marked | (a): a cap makes a gather's cost independent of the relation's size, and accuracy is what gives way. Known price: a sample's distinct count is its least reliable part |
| Q3 | **What the statement answers**. The relation gather answers at its end | (a) a column gather answers `QUEUED` with an id, its state in `sys.statistics`; the relation form is left as it is; (b) both become asynchronous; (c) an option word | (a): (b) changes a built statement's contract, which is worth its own word |
| Q4 | A gather that was cut short | (a) publish above a floor of leaves read, coverage shown; below it nothing, the old object kept; (b) always publish; (c) never | (a), the floor from PLAN-AE-001-S3 |
| Q5 | **Who starts a gather** | (a) an explicit statement only, as CY-R3; (b) the engine as well, in the background | (a) in this order. The operator's "asynchronous" is read as how a gather runs, not who starts it; (b) is the pending item of `statistics-staleness-and-regather.md`, which the operator set aside, and R2 rules out its modification counter |
| Q6 | Where the task runs | (a) a batch core where there is one, else the least busy at each slice; (b) core 0 | (a) if S0 finds that a task may change cores between slices, else one core chosen at the start. Not (b): core 0 carries the log and the stewards |
| Q7 | A page not in the pool | (a) read through a small private set of frames, so the workload's pages stay; (b) skip it and sample only resident leaves; (c) as any read | (a), if `eviction.md`'s scan ring can carry it. (b) costs no device read but samples hot data only, a bias of unknown size; it is the fallback if (a) misses H1 |
| Q8 | What the advice may propose for a skewed column | (a) `ACCESS` pins, and up to 3 `WHEN ARG(k) = <hot value>` variants before an `ELSE`; (b) one pin for the shape | (a): §0's example needs both arms in one shape |
| Q9 | A captured compile and the literal | CY-Q18 (a): the column's average, never the literal's own frequency | (a), as marked |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no build: R3's signals and what each costs to read; whether a task may move between cores; the scan ring; the write and read paths shown to need no change (R2); CY's marks against §0.1, one by one | `plan-ae-002-s0-census.md` |
| **S1** | **The gather with nothing reading it**: the queue, the task, giving way, the sample, the sketches, the cap, `CANCEL`; its result is shown and not used. **H1 and H2 are measured here, and the order stops here if H1 is refuted and a smaller sample does not bring it back** | code, cells, `plan-stats.md`, `bench/<version>/results-plan-ae-002-s1-<describe>.md` |
| S2 | The objects: publish, lock, pending, history, export and import for a column; the clean shutdown's save; R11 | code, cells, `plan-stats.md` §9, `sys-views.md`, `manual/sql/sql.md` |
| S3 | The estimator: `EstimateChain` and `ANALYZE` read them, each estimate's source named; H4's differential over the four contract suites | code, cells, `plan-stats.md`, `parser-v2.md` I12 |
| S4 | The advice: one relation admitted, arms priced by PLAN-AE-001-S1's crossover, Q8's text, `sys.plan_advice`; H3, H5 | code, cells, `parser-v2.md` I12, `manual/sql/sql.md` |
| S5 | The close: H1 and H2 again on the whole; C01 to C04 with a gather running and without, for no loss | results, `known-gaps.md` KG-012, KG-209, KG-277 |

**S1's matrix**: point read, single-row `INSERT` and `UPDATE`, C02, each with
no gather, one gather, and gathers requested without end; `cores = 1` and 4;
data inside the pool and past it, the second being where a gather costs the
most. Interleaved, under the method the operator names. The matrix is larger
than a stage's 25 minutes: past the pool and C02 are read first, and what is
cut is stated, or the operator lifts the budget.

The full suite and a `critics-developer` review stand at each stage that
lands code; the review is told §0.1 first. The no-wait contract suite gains
the gather's cells (`docs/rules/rules.md` §3a).

## 6. What PLAN-AE-002 does not do

- **No column-group statistics (CY-S3).** They wait until a real statement
  is named that carries two equality conditions on correlated columns of one
  relation, and whose arm or order is chosen wrongly **with** this order's
  statistics in place. No scenario statement has the shape (CY-S0). The
  reopening is an order of its own, `PLAN-AE-003`, under §0.1's priority.
- No automatic gather or re-gather (Q5), no staleness trigger.
- No index chosen or declined by the engine from a count: that is FF-Q1's.
- No decorrelation, no merge join, no change of a plan in mid-statement.
- No promise of how accurate or how recent a statistic is.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-28

Documents only, from `6de94af6c`. Nothing built or measured; the suite not
executed; no review. §1 was read from source and specs in the writing
session; whether R3's signals exist in a usable form and whether the scan
ring can carry Q7 (a) were not checked, and are S0's.
