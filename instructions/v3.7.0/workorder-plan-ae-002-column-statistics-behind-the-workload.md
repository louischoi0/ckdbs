# Work order PLAN-AE-002 - column statistics gathered behind the workload, and an access path advised from them

Status: **CLOSED 2026-12-30**, opened the same day under the runner's auto gate (§4a), written
2026-12-28; S0 to S5 landed (§7). Its gate was read as met on 2026-12-30
(PLAN-AE-001-S4), which proposed it whole after `PLAN-AG-001`'s S5 reads
`CAP`; it was opened ahead of that order, itself not opened (§4a, Q0). **Follows PLAN-AE-001**
(`workorder-plan-ae-001-what-a-skewed-column-costs.md`), which leaves to it
the build its measurement justifies. It reopens CY-S2, not built by the
operator's ruling W13 of 2026-11-18, and carries CX-S7's advisor to the
access path.

Written by CLA on `plan-ae-column-statistics` from `6de94af6c`
(`origin/dev`), documents only, on the operator's word of 2026-12-28 (KST),
given in Korean and rendered in `raft-marks-2026-12-28.md` §1. **Amended the
same day on the operator's word** (§2 there): who updates a statistic is a
setting, the engine by default, and what "asynchronous" means. **Nothing was
built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `PLAN-AE-002-S0`, `-R1`, `-Q1`.

Tags: as PLAN-AE-001's.

Related: `instructions/v3.4.0/workorder-cy-managed-statistics.md` (CY-S2's
design, CY-R1 to R10, its marks), `docs/spec/plan-stats.md` §9,
`docs/rules/rules.md` §3a, `docs/spec/parser-v2.md` I12, `docs/spec/index.md`
IX9, `docs/pending/statistics-staleness-and-regather.md` (ruled and deleted at S5; held at `d38234a28`).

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

**What "asynchronous" means** is the operator's too (`raft-marks-2026-12-28.md`
§2): a query's execution has nothing to do with a statistic's update, and
**never waits for one**.

A design, a review finding or a test that would make a statistic more exact
or more recent by making a statement slower is refused on this ground.

### 0.2 Who updates a statistic `[operator]`

**A setting chooses, and the engine is its default**:

| value | who updates |
|---|---|
| **`auto`** (default) | the engine, by itself, in the background |
| `manual` | the user, by an explicit statement; the engine starts nothing |

This rules on the first two questions of
`docs/pending/statistics-staleness-and-regather.md`: the engine does gather
on its own, on by default, and staleness is a trigger, not only a flag. It
replaces CY-R3 ("the model changes only by an explicit act") for what the
setting covers (Q10). **§0.1 weighs more for it**: an instance nobody has
configured now runs gathers, so a gather the workload can feel is a
regression of the default.

### 0.3 The two parts

- **A**: column statistics (CY-S2's object: NULL fraction, distinct count,
  most-common values, histogram), gathered as §0.1 says.
- **B**: `ADVISE PLAN` proposing how a relation is read, one relation
  included, from A's statistics. **Without B, A does not touch the index
  chosen for `status = 'DONE'`**: IX9 reads no statistic, and this order
  leaves IX9 as it is.

An automatic update moves a statistic, not a captured plan: under
`join_order = fixed`, the default, the engine still changes no plan by
itself. It advises; a DBA or an agent issues the `CREATE PLAN`.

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
- **A relation's written rows are already counted**, per core, for
  `sys.relation_stats` (`inserts`, `updates`, `deletes`;
  `docs/spec/sys-views.md` §6.2): in memory, from zero at each start,
  bounded in relations. An automatic gather can read them; no write need
  carry anything new.
- **The steward already updates row priors by itself**, once a second and
  within a page budget (PS4). It reads no column.
- **Published objects**, their versions, lock, pending, restore, export and
  import are built for a relation (PS18 to PS22), memory-resident and kept
  across a clean shutdown only.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | **Under the default, `auto`, the workload does not see the gathers**, nor one made to run without end: throughput and each type's p50 and p99 stay inside the spread of the same cell under `manual` with no gather, at `cores = 1` and above | one of them leaves the spread, in the worse direction, at any cell of S1's matrix |
| H2 | Statements that read no column statistic - point reads and every write - cost the same with the feature built and unused | throughput, p50 or p99 leaves A's spread |
| H3 | At the sample H1 allows, the estimate names the better arm wherever the arms differ by 15 % or more | one such cell of PLAN-AE-001-S1 is named wrong |
| H4 `[quiet-wrong]` | No reply changes: under no statistic, a gathered, a stale, a partial and a deliberately false one | one differential cell differs |
| H5 | The advice, issued as given, brings a mis-served statement to within 15 % of its best arm | one of PLAN-AE-001's shapes does not |
| H6 | An instance with no writes gathers nothing after its first pass and writes nothing to its device for statistics | one gather, or one device write, attributed to it in an idle hour |

**H1 outranks H3.** If the two cannot be met together the gather is cut down
until H1 holds, and H3 is reported as missed.

## 3. Rules

**The gather** - R1 to R7 are how §0.1 is kept.

- **R1 - asynchronous** `[operator]`. A gather is a background task of the
  instance, apart from every query's execution. No query starts one, runs a
  part of one, or waits for one: not for a missing statistic, a stale one,
  or one being gathered. Its state and outcome are read from a view. What
  an explicit gather's own issuer sees is Q3.
- **R2 - nothing on a statement's path.** `INSERT`, `UPDATE`, `DELETE` and
  every read add no counter, no sample, no latch and no branch for column
  statistics. Staleness is judged from the counts `sys.relation_stats`
  already keeps; no new modification count is added.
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
  shows when it was gathered, by whom (the engine or a user) and what share
  it read. Neither blocks its use.
- **R7 - `manual` means nothing runs.** Under it, with no gather requested,
  there is no task, no tick and no memory for one.
- **R13 - the setting** `[operator]`: §0.2's two values, `auto` the default.
  An explicit gather is accepted under both.
- **R14 - an automatic gather is a request like any other**: the same queue,
  R3 to R5, one at a time. It has no right to run by an hour or an age. A
  relation not written since its last gather is not gathered again.
- **R15 - a lock stops the engine.** An automatic update replaces no locked
  object, whoever made it.

**The use**

- **R8** `[quiet-wrong]` A statistic never changes a result: none declares a
  result empty, skips a step or shortens a walk; every rows value is clamped
  at 1 (CY-R2).
- **R9** No statement waits for a statistic. A compile reads the published
  immutable copy; where there is none, today's constant prices it, byte for
  byte as now (CY-R4).
- **R10** **IX9 stands**: no compile picks an index, or declines one, by a
  statistic. Column statistics are read by `EstimateChain`, `ANALYZE`'s
  estimates and `ADVISE PLAN`. **A captured order does not move, an
  automatic update included** (CX); under `join_order = planned` it may,
  which is what that value chooses.
- **R11** `[quiet-wrong]` An object is keyed by relation, column oid and
  column generation, never by name (CY-R7), and is dropped by a change of
  the column's type (TYPE-AB-001 came after CY and is not in its design).
- **R12** `ADVISE PLAN` applies nothing (CX-R5). It reports each arm's
  priced rows, the statistic's age and coverage, and `source=const` where
  only a constant priced it; from a constant alone it proposes no pin.

## 4. Items (PLAN-AE-002-Q), CLA's proposals

The priority of §0.1 is the operator's, and **Q5 is the operator's mark**; every other item is adopted
under auto gate in §4a. **Q1, Q2 and Q3 change a mark the operator gave in CY**, on the ground that §0.1 is
the later word; the operator may put CY's back.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether it is opened, and how much | (a) A and B; (b) B alone, over relation counts and constants; (c) not | by PLAN-AE-001-S4's verdict |
| Q1 | **The bar for "no effect"**. CY-Q14 (a) allows 5 % at `cores = 1` | (a) inside the spread at every core count, with a gather running without end; (b) CY-Q14 as marked | (a): §0.1 names no allowance. A spread is what a measurement can show; "none" cannot be shown |
| Q2 | **How much is read**. CY-Q4 (a) walks the whole relation by default | (a) sampled by default, at the smallest share PLAN-AE-001-S3 found to hold, with a cap in leaves whatever the relation's size; a whole walk only when written; (b) as marked | (a): a cap makes a gather's cost independent of the relation's size, and accuracy is what gives way. Known price: a sample's distinct count is its least reliable part |
| Q3 | **What the statement answers**. The relation gather answers at its end | (a) a column gather answers `QUEUED` with an id, its state in `sys.statistics`; the relation form is left as it is; (b) both become asynchronous; (c) an option word | (a): (b) changes a built statement's contract, which is worth its own word. The operator's "asynchronous" is about queries and does not settle this |
| Q4 | A gather that was cut short | (a) publish above a floor of leaves read, coverage shown; below it nothing, the old object kept; (b) always publish; (c) never | (a), the floor from PLAN-AE-001-S3 |
| Q5 | **Who starts a gather** | (a) an explicit statement only; (b) a setting chooses the engine or the user, the engine by default | **(b), the operator's mark** (2026-12-28, `raft-marks-2026-12-28.md` §2). CLA had proposed (a) |
| Q6 | Where the task runs | (a) a batch core where there is one, else the least busy at each slice; (b) core 0 | (a) if S0 finds that a task may change cores between slices, else one core chosen at the start. Not (b): core 0 carries the log and the stewards |
| Q7 | A page not in the pool | (a) read through a small private set of frames, so the workload's pages stay; (b) skip it and sample only resident leaves; (c) as any read | (a), if `eviction.md`'s scan ring can carry it. (b) costs no device read but samples hot data only, a bias of unknown size; it is the fallback if (a) misses H1 |
| Q8 | What the advice may propose for a skewed column | (a) `ACCESS` pins, and up to 3 `WHEN ARG(k) = <hot value>` variants before an `ELSE`; (b) one pin for the shape | (a): §0's example needs both arms in one shape |
| Q9 | A captured compile and the literal | CY-Q18 (a): the column's average, never the literal's own frequency | (a), as marked |
| Q10 | **What the setting covers**, and its name | (a) column statistics and a relation's published object, `statistics_update = auto \| manual`; the steward's row priors stay as built under both; (b) column statistics only; (c) the steward's priors too, stopped under `manual` | (a). Not (c): without priors the planner prices every relation at one assumed size, which nobody choosing `manual` asked for |
| Q11 | Where it is set | (a) a boot key and an administrator's statement at run time, as `join_order`; (b) a boot key only | (a) |
| Q12 | **When `auto` finds a statistic stale** | (a) rows written since the last gather, from the existing counts, past a share of the relation (10 %, provisional) and a floor of rows; the counts lost at a restart are read as "unknown" and wait for new writes; (b) by age | (a): (b) gathers relations nobody wrote. Known gap: an instance restarted often may gather late, which §0.1 accepts |
| Q13 | **Which columns `auto` gathers** | (a) those an index or a foreign key names; any other on a user's request, and kept up to date from then on; (b) every column; (c) those a `WHERE` was seen to compare | (a): the arm to be judged is an index's. (c) is closer to the need but asks something of a statement's path (R2) |
| Q14 | An object a user gathered or imported, under `auto` | (a) replaced when stale unless locked; (b) never replaced by the engine | (a) for a gathered one, (b) for an imported one, whose purpose is to hold another instance's figures. This changes CY-Q16 (a) for a relation's gathered object. The engine's versions take no place in the history of 8 that a user restores from |

## 4a. Marks

But for Q5, which is the operator's (`raft-marks-2026-12-28.md` §2), each is **CLA's proposal, adopted under auto
gate (runner run 1798631443867)**, 2026-12-30; none is the operator's word on the item, and each is the
operator's to change. "Census" is `plan-ae-002-s0-census.md`.

| | adopted |
|---|---|
| Q0 | (a), A and B, **opened now, ahead of `PLAN-AG-001`**: the runner was given the order to run, and that order is not opened. PLAN-AE-001-S4's proposal stands without it, plain `LIMIT` shapes left out of the advice. If `CAP` is built later, the one-relation case may no longer need these statistics, and S4's advice is read again |
| Q1 | (a): inside the spread at every core count, a gather running without end |
| Q2 | (a): 200 leaves, evenly spaced; fewer are read whole. **The whole walk stays `NotImplemented`** in this order (census §7) |
| Q3 | (a): `QUEUED` and an id; the relation form unchanged |
| Q4 | (a), the floor being the sample, 200 leaves or the whole of a smaller relation: a gather cut short publishes nothing |
| Q5 | (b), the operator's |
| Q6 | (a)'s second arm: one core chosen at the start, no task moving between cores (census §2.1): a batch core other than 0, else the least busy other than 0, else core 0 |
| Q7 | (a): the scan ring, with a release of its held page and the miss refusal paired with a warm read, **the refusal's note cleared on every way out** `[quiet-wrong]` (census §3) |
| Q8 | (a) |
| Q9 | (a), as CY-Q18 |
| Q10 | (a), an engine-made relation object being the sample's estimate and not a whole walk (census §6) |
| Q11 | (a) |
| Q12 | (a), with a least gap between two gathers of one relation, which starts none (census §5) |
| Q13 | (a) |
| Q14 | (a) for a gathered object, (b) for an imported one |
| R5 | "a fixed memory cap with sketches" is read as the cap alone: a sample of 200 leaves is held exactly under it (census §6, CY-Q20) |
| S1's method (`DEV-...`) | not adopted here; adopted as S1 opened, below |

**Adopted as S1 was built**, 2026-12-30, each **CLA's proposal, adopted under auto gate (runner run
1798632098116)**, none the operator's word:

| | adopted |
|---|---|
| S1's method | **`DEV-TMPFS`**: the log on tmpfs, the data file on the host's NVMe. A smoke on the NVMe alone read write cells falling with their place in the run. Syncs end at once under it, so the look finds the log quiet most often and a gather has the most chances to step: the harshest arm for H1's CPU, latch and pool cost. **It cannot read contention for a log device**; a gather writes nothing and syncs nothing, its reads are of the data file |
| The step | a one-poll `maintenance` task of its own that keeps nothing (census's finding on `GatherRun`), started by the log drain's tick; with `wal_drain_interval_us = 0` a gather of columns is refused `NotImplemented` |
| The thresholds `[provisional]` | a tenth of a core over 50 ms is busy; a busy look is followed by the next 10 ms later; a rest of 200 times a step, 2 ms to 1 s; 10 minutes without progress ends a gather |
| `auto`'s pace `[provisional]` | 4 relations a second, 100 microseconds a tick; due at a tenth of the rows and at least 1000; 10 minutes between two gathers of a relation; a failed one due again only by new writes |
| Q3's place of the state | **two views of their own**, `sys.column_statistics` and `sys.statistics_gathers`, where Q3 said `sys.statistics`: that view is a row a relation and its columns are a published contract |
| Results in S1 | memory alone, gone at every stop; R15's lock, `PENDING`, versions and the shutdown's save are S2's |

**Adopted as S2 was built**, 2026-12-30, each **CLA's proposal, adopted under auto gate (runner run
1798638117965, carried on by run 1798639121408)**, none the operator's word:

| | adopted |
|---|---|
| A relation's lock | covers its columns: `LOCK STATISTICS ON t` stops every act on a column's published version and the engine's gather (R15). A column has a lock of its own beside it |
| R11 `[quiet-wrong]` | a version carries its column's type and is a statistic of no other: every reader and act asks (`ColumnStatistic::Describes`). No `ALTER` calls the store, so a rolled-back one loses nothing |
| Q14, in the history | a user's version the engine replaces enters it; the engine's own never does |
| Q10, the relation's object | the engine replaces a **gathered, stale, unlocked** one with its sample's estimate, as it publishes that relation's columns. It makes none where there is none, the steward's prior pricing that relation already and more freshly, and gathers no relation for this alone |
| Q12 | staleness is judged a column, from the act that published its version |
| `origin = engine` | a third origin for both kinds of object, in place of S1's `gathered_by` |
| The views | `sys.column_statistics` is a row a version by `state`, the history with it, where a relation's history is a view of its own |
| The document | text a reader can edit, `KDS-STATISTICS 1 COLUMN`, naming the type; another type's is refused |
| One column a statement | `RESTORE` and `IMPORT`, a version number and a document being one column's; `EXPORT` one, or `ALL COLUMNS` |
| CY-Q23 | the mount reads the columns' objects with the priors and not after the listener opens: it empties the chain whole (PS16), and decoding is the smaller part |
| The saved form | `SysStatisticsRow` grows from 56 to 256 bytes for a piece of a byte stream. No superblock moves; the first mount after an upgrade finds a chain it does not read and starts with no statistic, once |

**Adopted as S3 was built**, 2026-12-30, each **CLA's proposal, adopted under auto gate (runner run
1798639844240)**, none the operator's word:

| | adopted |
|---|---|
| How a compile gets a version | in the planner's snapshot, under its generation: no new latch, and the order memo's key covers it. The steward installs a gather's within a second; an operator's act installs its own at once |
| CY-R9, CY-Q19: a band | **none on a column's estimate, a departure.** A literal's share cannot be held by a hysteresis computed at publish, and rounding alone adds error. At least 10 minutes lie between two engine gathers of a relation and the 10 % switch margin stands. The cost: each published version moves the generation, and `planned`'s memos miss once |
| CY-Q17, extended | a value never seen takes the constant beside a list that is the whole column too, not only outside a histogram |
| Values left in the var-heap | a column that has any prices its listed values alone |
| CY-Q18 under `fixed` | equality by the column's average, a two-ended range by the average window of its width, a one-ended range by the constant; every compile under `fixed` that searches, the deferred ones included. A capture does not wait for a column statistic |
| A join key | containment, only where both sides are known, by a statistic or by being the tuple key; else as before |
| Rank | a measured `card(T)` over a statistic, a statistic over a transition's bound |
| The sources' names | `const`, `bound`, `prior`, `stat`, `obs`, a set joined by `+`: CY had four, without `prior` |
| The tuple key column | reads no statistic; and a column statistic's `rows` is no relation's prior |

**Adopted as S4 was built**, 2026-12-30, each **CLA's proposal, adopted under auto gate (runner run
1798642228370)**, none the operator's word:

| | adopted |
|---|---|
| The arms priced | the index the ladder takes against the walk. A second index and a Cabin are not weighed, and no arm is pinned in a join |
| The prices `[provisional]` | PLAN-AE-001-S1's fit, constants of the code: they rank, and are printed with no unit |
| The margin `[provisional]` | the walk is proposed at 1.25 times the index's price, past 6.4 % of the rows, where the prices cross at 4.8 %: the arms were measured to cross at 3.5 to 7.7 % |
| R12 | `src=const` is shown for the arm and for the column, a catalog bound counting as one, and proposes no pin |
| `LIMIT` | a plan is proposed where the arms read to their end. An early stop is priced by nobody (PLAN-AE-001's proposal) |
| Q8 | the example's value first, then the commonest, up to 3, each a `WHEN` variant that walks; the `ELSE` unpinned; every value of a column of more than 3 hot ones: one `ELSE` that walks |
| Which literals | integers of 64 signed bits and strings, of one equality of the statement's own text; a range or a list gets its prices and no plan |
| Joins, by value | the `ELSE` is the average binding's order, a value that wants another has a variant, and **such an advice reads no posterior**, one counting whichever value ran last. Where a range or a list decides the example's order, the plan leaves that order out and says so |
| A relation with no prior | takes its rows from its columns' samples, in the advice alone. Without it an order of up to 12 times the best was named |
| `sys.plan_advice` | `arms` and `statistics`, text, before `proposal` |
| S4's method | `DEV-ASIS`: reads, in memory, nothing written between them. The joins are not timed again: the order advised is looked up among PLAN-AE-001-S2's p50s |

**Adopted at S5, the close**, 2026-12-30, each **CLA's proposal, adopted under auto gate (runner run
1798645598107)**, none the operator's word:

| | adopted |
|---|---|
| The default | **`statistics_update = auto` ships**, H1 not refuted on the whole (§7, S5) |
| S5's method | `DEV-TMPFS`, as S1; the A/B is `origin/dev` as merged in against the merged tree, which is the milestone's own difference |
| The budget | exceeded, for the repeats that decide H1 and H2: a miss was not to be reported as a pass, and §0.1 puts this measurement before the rest |
| `docs/pending/statistics-staleness-and-regather.md` | deleted, as that directory asks of a ruled question: 1 and 2 are the operator's (`raft-marks-2026-12-28.md` §2), 3 and 4 are Q12 and R15, CLA's. Last held at `d38234a28` |

## 5. Stages


| | stage | lands |
|---|---|---|
| S0 | The census, no build: R3's signals and what each costs to read; whether a task may move between cores; the scan ring; the write and read paths shown to need no change (R2); CY's marks against §0.1 and §0.2, one by one; whether the existing row counts can be read for Q12 without a latch a record takes | `plan-ae-002-s0-census.md` |
| **S1** | **The gather with nothing reading it**: the setting (Q5, Q10, Q11), the queue, what `auto` requests (Q12, Q13), the task, giving way, the sample, the sketches, the cap, `CANCEL`; its result is shown and not used. **H1, H2 and H6 are measured here, under `auto`, and the order stops here if H1 is refuted and a smaller sample does not bring it back** | code, cells, `plan-stats.md`, `bench/<version>/results-plan-ae-002-s1-<describe>.md` |
| S2 | The objects: publish, lock, pending, history, export and import for a column; the clean shutdown's save; R11, R15, Q14 | code, cells, `plan-stats.md` §9, `sys-views.md`, `manual/sql/sql.md` |
| S3 | The estimator: `EstimateChain` and `ANALYZE` read them, each estimate's source named; H4's differential over the four contract suites | code, cells, `plan-stats.md`, `parser-v2.md` I12 |
| S4 | The advice: one relation admitted, arms priced by PLAN-AE-001-S1's crossover, Q8's text, `sys.plan_advice`; H3, H5 | code, cells, `parser-v2.md` I12, `manual/sql/sql.md` |
| S5 | The close: H1 and H2 again on the whole; C01 to C04 under `auto` and under `manual`, for no loss; **`auto` ships as the default only with H1 held** | results, `README.md` ("Statistics move only when an operator moves them" is then false), `docs/pending/statistics-staleness-and-regather.md` ruled, `known-gaps.md` KG-012, KG-209, KG-277 |

**S1's matrix**: point read, single-row `INSERT` and `UPDATE`, C02, each with
`manual` and no gather, `auto`, and gathers requested without end; `cores = 1` and 4;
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
- No automatic change of a plan: an automatic update changes statistics
  only.
- No gather started by a query, as a synchronous update would be.
- No index chosen or declined by the engine from a count: that is FF-Q1's.
- No decorrelation, no merge join, no change of a plan in mid-statement.
- No promise of how accurate or how recent a statistic is.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-28

Documents only, from `6de94af6c`. Nothing built or measured; the suite not
executed; no review. §1 was read from source and specs in the writing
session; whether R3's signals exist in a usable form and whether the scan
ring can carry Q7 (a) were not checked, and are S0's.

### Amended 2026-12-28, not opened

Documents only, on `plan-ae-002-automatic-gather` from `c30163e8`
(`origin/dev`), on the operator's word (`raft-marks-2026-12-28.md` §2): §0.2
added, Q5 marked (b) against CLA's proposal, R1, R2, R6, R7 and R10
rewritten to it, R13 to R15, H6 and Q10 to Q14 added.

### PLAN-AE-001's verdict received 2026-12-30, not opened

Documents only, on `wf-plan-ae-001`. **The gate is met and CLA proposes Q0 (a), after
`PLAN-AG-001`'s S5 reads `CAP`** (PLAN-AE-001 §7, S4): `CAP` may serve the
one-relation case without a column statistic, which would leave this order the joins. H4 of that order is refuted: 1 % of the
leaves is not enough. Proposed to the items below, all still unmarked:

- **Q2, Q4**: the sample and the floor counted in leaves, not per cent: 200, evenly spaced, the
  one count that held at every counted cell to 1,000,000 rows (PLAN-AE-001-S3). Below the
  floor nothing is published and only the advice is lost; published from fewer, the advice can
  name the worse arm (2.5 times slower, one draw in five). A statistic that keeps only the commonest values was not
  read there.
- **H3, H5, S4**: the arms are advised only where the share is clear of the crossing, 3.5 to
  6.3 % of the rows on a narrow btree, 6.0 to 6.9 % on a wide one, 6.7 % or more on a heap, on one host; a plain `LIMIT` is left
  out, the exact count itself naming an arm 7 and 23 times slower than today's on clustered data.
- **Q8 (a) is needed unless `CAP` is built**: one shape wants both arms (H1 there), so one
  uncapped pin is wrong for a value.
- **R12**: were `CAP` built, amended so that a `CAP` pin may be proposed from a constant; an
  uncapped pin still may not.
- **Q9 (a)**: a captured order reads the column's average, so one order still serves every value;
  which order that is, and what it costs, was not read. S2's ten cells are repaired by variants
  or under `planned`.

### S0 landed 2026-12-30: the census

[verified] `plan-ae-002-s0-census.md`, on `wf-plan-ae-002` from `fbe8b5e63` (`v3.7.10-10-gfbe8b5e63`), source read and
one probe, no engine code. **The order was opened with it** (§4a, Q0).

- **R3's signals need no new counter.** Statements in progress and their share of each core, reads in flight, the
  log's unsynced bytes and a checkpoint run in flight are words S1 can load. The pool's need an accessor, today's
  taking every page stripe. The other cores are asked too, CY-Q31's harm having been on another core.
- **No task moves between cores**, so Q6 takes its second arm. Below eight cores the only batch core is core 0.
- **S1 may not extend `GatherRun`.** A parked run holds the statement epoch, a unit stamp and a memo pin, and would stop
  dropped relations' and unlinked leaves' pages from being freed for as long as the workload is busy. Each slice is a task of its own, and holds nothing after it.
- **The scan ring carries Q7 (a)** with a release and the miss refusal. `[quiet-wrong]` A refusal's note left on the thread
  makes the next statement run twice, a write included: S1 clears it on every way out, with a cell.
- **R2 holds as written**, and Q12 reads counts that have no latch. [measured] Reading them as the tree does today takes 78 to
  126 µs once eight cores have written; one relation's lookup, 1.8 ns (`bench/v3.7.10/archive/plan-ae-002-s0/`).
- **CY's 42 rules and items**: five replaced, nine narrowed, the rest standing or spent (census §6).
- **Owed by S1**: what a look costs under load, the thresholds, the evenness of the two descents, the faults a gather makes in
  a full pool, a stop or a crash in the middle of one.

Review (`critics-developer`): the design's direction stands; sixteen findings and four minor ones, all taken, none
rejected. The heaviest: the refusal's note, a slice's steps in an order that could race a reclaim, a signal
rejected for a false reason, and a page copy timed from the cache and called a cold one, for which the probe was run again.
The corrections were not reviewed again. **Suite: not executed**, no build input changed. Overhead: not measured, nothing built;
measured at S1 and the close. **Not offered to `dev`**: rule 2b asks a green suite on the commit.

### S1 landed 2026-12-30: the gather, read by nothing

[implemented] On `wf-plan-ae-002` at `253b203e0` (`v3.7.10-12-g253b203e0`), from `f50654003`; the measurement and this entry
in the commit after it. Contract: `docs/spec/plan-stats.md` §10 (PS25 to PS31). What was adopted: §4a.

- **Built**: `statistics_update`, `GATHER STATISTICS ON t (a, b) | ALL COLUMNS`, `CANCEL GATHER`, the queue, `auto`'s
  request, the step, the look, the sample of 200 leaves, `sys.column_statistics` and `sys.statistics_gathers`.
- **Not built here**: R15's lock, versions, export and import, the shutdown's save. All S2's. **Until then `LOCK STATISTICS` does
  not stop a gather of columns**, and every stop empties the results.
- **H1: not refuted where repeated; one cell is open.** Over three rounds 7 of 90 comparisons read worse than `manual`'s
  spread and 17 better. The `past-1c` cells were repeated for 8 rounds and hold. `past-4c` light's update p50, 1,083 and 1,074 µs against
  1,027 to 1,068, was not repeated for want of budget; the engine without the feature read 1,126 there. **S5 repeats it first.**
- **H2: refuted by its own rule in one cell of run 2, then not refuted** against an A/A of 14 rounds, whose rule was
  written before it. Two readings of `past-4c` light stand unrepeated, S5's too.
- **H6: held over 40 s**, not an hour: one gather, then nothing asked, stepped or written.
- **A saturated instance gathers nothing**: 33 steps over every saturated cell with gathers asked for without end. S3's
  accuracy is worth nothing on an instance that is never quiet; §0.1 ranks that last.
- **S0's owed**: a look's cost under load shows in no figure above; the thresholds are §4a's; the descents' evenness, a stop and a
  refused read in the middle of a gather each have a cell. A crash in the middle needs none, nothing being written.
- **Found by the first full suite**: no gather ran above one core, the look having read a mark of the log that a
  writer thread's sync does not move. Fixed, with a two-core cell.

Review (`critics-developer`), twice. The first found and fixed four defects: a failed gather asked for again for ever, one that got
nowhere never ending, a late `CANCEL` still publishing, a wrong byte. Of its open findings, the pool signal, the busy
look's rest, a comment and three simplifications were taken; rejected: one helper shared with `SET JOIN_ORDER`
(code outside the stage) and a duplicated test lambda; the cold catalog was priced and shows no longer hold. The second read
the later edits: no defect that could change an answer; two cells that would pass without what they name, a refused
frame at the catalog's lookup ending a gather, and four small ones, all taken; rejected: folding two older copies of a refusal's
byte into one helper. **The second's fixes were not reviewed again.**

Suite: `ctest` less `bs-nightly`, Debug, `-j4`, on `253b203e0`'s sources: **6,516 passed, 0 failed**, 2 skipped, 2 disabled, 361 s. Two
earlier runs in the stage: 2 failed, then 0. **Not offered to `dev`**: the run's instruction merges at the close.
Results: `bench/v3.7.10/results-plan-ae-002-s1-v3.7.10-12-g253b203e0.md`. **Over the 25-minute budget**, about 60 by estimate, of the
milestone's 80.

### S2 landed 2026-12-30: the objects

[implemented] On `wf-plan-ae-002`, from `1366a4582` (`v3.7.10-13-g1366a4582`), in the commit that adds this entry. Contract:
`docs/spec/plan-stats.md` PS18, PS21, PS25 to PS27 and PS30 to PS33. What was adopted: §4a.

- **Built**: for a column, `PENDING`, `FORCE`, `PUBLISH`, `DISCARD PENDING`, `LOCK`, `UNLOCK`, `RESTORE`, `DELETE`, `EXPORT` and
  `IMPORT`; the last 8 replaced versions; the clean shutdown's save and the mount's load; R11, R15 and Q14.
- **Nothing was added to a statement's path** (R2). What a gather's end asks more is asked by trying: the relation store's latch, around the publish.
- **No plan reads a column statistic yet.** S3's.
- **What S1 left to it is done**: a lock stops the engine; what no column answers to is let go at the relation's next gather or a clean stop.
- **Known**: an act that holds the relation store's latch as its relation is dropped can leave an object of a dead oid, which costs its bytes
  until a clean stop and is shown nowhere. A link from the steward to this store would close it; not taken, for that little.

Review (`critics-developer`): a first run was cut off with its session and had changed nothing; the second found and fixed six
defects, the heaviest an out-of-bounds read reached by an `IMPORT` whose `common` has no `=`, and a version counter lost at a clean stop
after a `DELETE`. Of its open findings, three were taken: a columns' save that finds no room no longer costs the relations theirs, `UNLOCK
... ALL COLUMNS` says what is missing, and what a type change does to a lock is stated. Rejected: the steward's link
(above); removing `Results()`, which the cells read; six reference aliases in one handler, style alone. **What was changed after
it was not reviewed again.** The save's second try has no cell: nothing in the rig refuses a page there.

Suite: `ctest` less `bs-nightly`, Debug, `-j4`, on the sources of this commit: **6,524 passed, 0 failed**, 2 skipped, 2 disabled, 366 s.
**Overhead: not measured; measured at the milestone's close**, the shutdown's and the mount's added time with it.
**Not offered to `dev`**: the run's instruction merges at the close.

### S3 landed 2026-12-30: the estimator

[implemented] On `wf-plan-ae-002`, from `4f93202c0`, in the commit that adds this entry. Contract: `docs/spec/plan-stats.md`
§11 (PS34 to PS39), §6's `src=`, `parser-v2.md` I12. What was adopted: §4a.

- **Built**: `exec::EstimateChain` prices literals, value lists, `OR` and `NOT` groups, windows, NULLs and join keys by the published
  column statistics; `ANALYZE` names each step's sources. No arm is chosen by one (KG-209), and no statement takes a latch it did not.
- **H4: not refuted.** In the four contract suites, replies are byte for byte the same with no statistic, a gathered one, a partial one and two false ones,
  stale after writes, under `planned` and under a captured order.
- **An estimate against a count**: eight types, three shapes, sixteen predicates each, and joins from both sides. No accuracy was read on a real
  workload, and no plan was timed: that is S5's.
- **Left as approximations**: a `NOT` over `IS NULL`, two range ends inside an `OR`, a price kept by the 10 % margin where only constants spoke.
- **For the operator**: `CREATE PLAN ... AS SEARCHED` prices the literals of its example, though its order then serves every binding.
  CY-Q18 names captures alone.

Review (`critics-developer`): no path by which a statistic changes a reply or makes a statement wait. It fixed six wrong prices, the heaviest a
join on spilled values priced as every pair (40,000 rows for 200), and made the average window cheaper to compute. Its first open finding was taken:
a range that crosses a join by propagation was counted twice, 10 rows estimated for 100, now once, with a cell. Also taken: three
statements of the spec, and one helper inlined. Rejected: a new generation only where a figure differs, since a version is replaced after a tenth of the rows
were written or by an act, and an unchanged one costs one search a shape; sharing a cell helper of three suites. **The crossed range's fix was
not reviewed again.** One run of its own aborted at `IndexWriteLockTest` in a process holding many suites ("core 1 ran core 0's owning sync"); alone
it passes 6 of 6, and `ctest` runs each cell in a process of its own. Not verified at the base commit.

Suite: `ctest` less `bs-nightly`, Debug, `-j4`, on the sources of this commit: **6,543 passed, 0 failed**, 2 skipped, 2 disabled, 361 s.
**Overhead: not measured; measured at the milestone's close.** **Not offered to `dev`**: the run's instruction merges at the close.

### S4 landed 2026-12-30: the advice

[implemented] On `wf-plan-ae-002`, from `00e702183`, in the commit that adds this entry. Contract: `docs/spec/plan-stats.md`
§12 (PS40 to PS42), `parser-v2.md` I12, `manual/sql/sql.md`. What was adopted: §4a. Figures:
`bench/v3.7.10/results-plan-ae-002-s4-v3.7.10-15-g00e702183.md`.

- **Built**: `ADVISE PLAN` takes one relation, prices the ladder's index against the walk, and names up to three hot values that walk
  before an unpinned `ELSE`; a join's order is advised by value; `arms=`, `statistics=`, and the same two in `sys.plan_advice`. It applies nothing, and no
  compile that runs reads any of it.
- **H3: not refuted.** The faster arm is named in all 118 cells of 126 whose arms lie 15 % apart; a join's advised order is within 15 % of the best
  in 104 of 106. The prices were fitted on this host and these relations: it checks the sample and the code, not the prices elsewhere.
- **H5: not refuted for one relation**, 32 mis-served cells at 0.98 to 1.02 of the walk once the plan was issued, 1.2 to 3.6 times faster.
  **Refuted for a join whose loss is an arm**: up to 232 times stays where the join key and the filter have an index each, no arm being pinned in a join.
- **Found by the rig**: with no prior, each joined relation was assumed 100,000 rows and orders 12 times the best were named. The advice
  takes the rows from the columns' samples.
- **One join the advice makes worse**: `pair-100k`, `j1`, `zp = 1`, 1.22 times, the cost model's known error.
- **For the operator**: whether a join's advice should pin an arm, which would reach the cells H5 is refuted in.

Review (`critics-developer`): no compile that runs moves, no reply changes. It fixed two proposals, a `uint64` past 2^63 - 1 named by a negative
number and a plan text cut inside a comment, with a cell each, and one statement of the spec. Its first open finding was taken: a join's rule of all named values
could pin what a list beside them decides, and is now proposed only where the named values decide the order, with a cell. **That fix was not reviewed again.** Stated in
the spec and not changed: a join's searches have no bound but the statement's equalities, and a literal's price is not carried across a join. Rejected:
two equalities on one column naming either, which matches nothing or repeats itself; splitting the handler in two and sharing the count of
`ARG(k)` with the parser, moves of code that change nothing.

Suite: `ctest` less `bs-nightly`, Debug, `-j4`, on the sources of this commit: **6,552 passed, 0 failed**, 2 skipped, 2 disabled, 366 s.
**Overhead: not measured; measured at the milestone's close.** **Not offered to `dev`**: the run's instruction merges at the close.

### S5 landed 2026-12-30: the close

[measured] On `wf-plan-ae-002`: `origin/dev` (`2e183c7e2`) taken in at `1b03cdd81` with no conflict, then the commit that adds
this entry. Figures: `bench/v3.7.10/results-plan-ae-002-s5-v3.7.10-24-g1b03cdd81.md`. What was adopted: §4a.

- **H1: not refuted, and `auto` ships as the default.** Beside sessions that pause, 3,600 updates a cell: p99 1,985 µs under `auto`, 1,994 under
  gathers without end, 2,017 under `manual`, 1,993 without the feature.
- **H2: refuted once by its rule, and not repeated.** The update p99 of `past-4c` light read +36 % (p 0.032) under `manual` in one run, and `auto` +31 %
  against `manual` (0.006) two runs later. Most of the stalls behind it are the data drive's: without the drive one a cell in every arm, and no difference for `manual`.
  The runs pooled still lean worse at that one figure; the last, another mix of 20 times the updates, does not, and would miss a loss under 8 to 10 %.
- **C01 to C04**: no loss found. `auto` against the engine without the milestone, on one volume: +0.2 %, +0.8 %, -1.9 % (C03, whose rounds
  would hide some 20 %); C04 +5.1 % on two volumes. **No gather steps there and no plan there reads a statistic**: this says the feature costs them nothing, not that it helps them.
- **Overhead: that A/B**; server CPU -1.1, -1.0 and -0.4 %.
- **A stop and a mount**: nothing measurable for a workload's statistics; an estimated 28 and 3 ms for a store at its ceiling.
- **H3 and H5 are S4's, H4 S3's, H6 S1's, held over 40 s and not an hour.** H5 stands refuted for a join whose loss is an arm.

Review (`critics-developer`), over the milestone whole: no defect that changes a reply or makes a statement wait. It found one wrong price, taken: a bound
written on both sides of a join was counted twice, 4 rows estimated for 40, now once, with a cell; two different bounds stay independent, and
the spec says so. A second reading, of that fix and of these documents, recomputed the figures from the raw output and found three false statements
and six too strong or stale, all corrected; one corner of the fix, a bound derived from a third column, is stated in PS36 and not built, an estimate alone moving with it. Of the first's findings on the close's driver, all were taken: a false mount time, a store with no control, an unbalanced rotation, refusals not printed.
**CLA's correction of that rotation brought an error of its own**, two arms twice a round where there are four, found after the runs and stated in the
results with the contrasts read inside shared rounds. None rejected.

Suite: `ctest` less `bs-nightly`, Debug, `-j4`, on the sources of this commit: **6,556 passed, 0 failed**, 2 skipped, 2 disabled; also green on the
merge before the review's fix. Not executed: a sanitizer build, the nightly label.

**Over the budget**: some 58 minutes measured where a stage has 25, and the milestone's 80 passed.

- `kSuperBlockVersion` did not move, so no `y` tag is due. **No `z` tag was made**: `dev` takes no version tag (`rule-dev-branch.md` rule 6).
- **For the operator**: whether a join's advice should pin an arm (S4); whether `CREATE PLAN ... AS SEARCHED` should price its example's literals (S3);
  whether a capture leaves the first value's folded count out (KG-277); every item of §4a but Q5.
- **Left owed**: an accuracy read on a real workload, a plan timed under `planned` as its statistics move, a log on a real device, an hour idle, the
  prices of PS40 on another host.
- Landed: merged into `dev` by the close's merge of `wf-plan-ae-002`. `main` is untouched.
