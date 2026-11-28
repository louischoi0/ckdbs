# Work order ER - scenario 2's customer statement: a grouped join over a walked heap at six times PostgreSQL's server CPU, explained before it is cut

Status: **CLOSED 2026-11-28 on the operator's standing go-ahead** (`raft-marks-2026-11-28.md` §31), on worktree `er-grouped-join-over-a-walked-heap` from `96b22d48f`: S0 and S1 at `d9d7e6cf6`, S2's results `bench/v3.5.1/results-er-close-v3.5.1-91-gd9d7e6cf6.md` (customer-statement 846.1 µs to 209.3 µs; PostgreSQL 166.3 µs). ER-Q0, Q1 and Q5 (a) adopted on the go-ahead; Q2, Q3, Q4 not reached. **WRITTEN 2026-11-28** (§25), on the operator's word *"write work milestones for the three causes
behind the current performance gap, and push"*; the second of the three EO
names. Written by CLA in a claude.ai session in the main checkout on
`main` at `c43dbf46` (`v3.4.17-332-gc43dbf46`), documents only, no
worktree. **Every `[source-read]` claim with a `path:line` was read by CLA
at `c43dbf46`**; nothing was built or run.

Tags: `[operator]`, `[source-read]`, `[measured]` (quoted), `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `bench/v3.5.1/results-eo-close-v3.5.1-63-g9543cf720.md` (rows at
lines 116, 170-171 and 1255; "What the numbers say", item 4);
`docs/spec/join-inner-build.md`; `docs/spec/parser-v2.md` I12, I19;
`docs/spec/aggregate.md`; `instructions/v3.2.0/workorder-cx-managed-plans.md`.

## 0. What ER is

`[measured]` EO, scenario 2, one booker: `customer-statement` is
**881.1 µs against 147.5 µs (0.17x)**; KDS's breakdown is compile 3.9 µs,
**execution 826.2 µs**, no disk read, no lock wait; PostgreSQL's execution
136.7 µs. The plan is chosen fast; the time is in running it.

`[source-read]` The statement (`tools/eqbench/src/scenarios/s2_freight.rs:1034-1035`):

```sql
SELECT s2_cargos.org_id, SUM(s2_freights.cbm)
FROM s2_freights JOIN s2_cargos ON s2_freights.cargo_id = s2_cargos.id
WHERE s2_cargos.org_id = ? GROUP BY s2_cargos.org_id
```

`s2_freights` is a HEAP walked by this statement and indexed only on
`operation_id` (`:30`, `:724`); `s2_cargos` is a BTREE keyed by `id`
(`:27`), 4,000 cargos by default (`:560`), with no index on `org_id`. The
filter is on the inner side, the grouping key is the filter's own column,
and nothing indexes the join column on the heap.

`[design]` Where 826 µs can go, none of it verified:

- **H1 the written order**: `s2_freights` outer, every freight row probing
  `s2_cargos` by key and discarding the rows of other customers - one
  descent per freight row, with `join_order = fixed` keeping whatever order
  was captured.
- **H2 the query layer**: a grouped join may be declined by the native
  compile and answered by the query layer (`parser-v2.md` I19), which walks
  each relation natively and joins and folds above them, row by row.
- **H3 no build**: the statement-local inner build (`join-inner-build.md`)
  is taken only by the walked-join shape; a grouped join may not carry the
  annotation, so neither side is bucketed once.
- **H4 the fold**: EH's native fold takes only a global fold over one
  relation (`aggregate.md` §1), so this fold reads every joined row
  through the frame.

PostgreSQL's plan for the same shape is a hash join with the filtered
`cargos` built (about 1/20 of 4,000 rows) and `freights` scanned once.

## 1. Rules

- **ER-R1** `[quiet-wrong]` Any new arm or order answers what the written
  order answers, NULLs and duplicates included, and is pinned by the
  inner-build and index contract suites' byte-for-byte comparison.
- **ER-R2** "The DB does not change a plan freely" holds: a new order or
  arm reaches a statement only through the plan sources `CX` defines
  (captured, administrator's, searched under `planned`), never by
  bypassing `join_order = fixed`.
- **ER-R3** Read is weighted 45 (`CLAUDE.md`'s CRUD weights): a remedy
  that moves cost onto writes states the move.

## 2. Items for the operator (ER-Q), CLA's proposals

| item | question | proposal | mark |
|---|---|---|---|
| ER-Q0 | Open after EP | **(a)** yes; it can run beside EQ | **(a)**, adopted on the operator's standing go-ahead of 2026-11-28 (go-ahead-achieving-milestone) |
| ER-Q1 | The diagnosis | **(a)** `ANALYZE` of the statement on KDS at `eqbench`'s scale, with the arm, order, build and fold each relation took, and `ADVISE PLAN` beside it | **(a)**, adopted on the same go-ahead |
| ER-Q2 | If H1 or H3 | **(a)** the grouped join takes the inner build on the filtered side (the build keyed by `cargos.id`, the heap walked once), reachable by a captured or administrator's plan; (b) the searched order under `planned` only | **not reached**: S0 found the searched order already builds the heap with the filtered `cargos` outer once a prior prices it; ER-Q5 holds what S0 did find |
| ER-Q3 | If H2 | **(a)** the native compile admits a grouped inner equi-join whose grouping keys are one relation's columns, with the fold above the join; scope written at S0 | **not reached**: H2 does not hold (`class=JoinSelect`, native) |
| ER-Q4 | If H4 alone | **(a)** recorded, no cut: EH's bytes fold over a join is a separate order | **not reached**: H4 is not where the time is (S0) |
| ER-Q5 | (written at S0) H1 holds as **a blind price**: the 830 µs order is the written one, chosen while no prior prices either relation, and a heap never has one | **(a)** a heap's prior is read from its Keystone index tree (one entry a row), and a planned run's wanted priors are seeded by an early steward step within about 10 ms instead of at the next 1 s step; (b) the heap prior alone (the cell stays blind up to a second); (c) recorded, no cut; (d) a blind cost model that prefers a filtered relation outer with no fact to rest on. **Reason for (a)**: both halves are statistics, no new arm or order (ER-R1, ER-R2: the searched order under `fixed` reaches the statement as before), and together they move the cell; (d) is a rewrite rule S0 has no evidence for (§4) | **(a)**, adopted on the same go-ahead |

## 3. Stages

- **ER-S0 diagnosis**: ER-Q1; which of H1 to H4 holds, each with its
  server CPU share; the same statement at 200 and 20,000 cargos to see
  which term scales.
- **ER-S1 the remedy** for what S0 shows (ER-Q2, ER-Q3), with contract
  cells.
- **ER-S2 the close**: scenario 2 on `eqbench`, OLD against NEW
  interleaved, PostgreSQL in the same window; `manifest-scan` and
  `voyage-rollup` as controls; the standard cells inside their floor.

## 4. What ER does not do

- No index added to the scenario to make the cell pass: the scenario's
  schema is EO's.
- No general cost-based rewrite beyond the shape S0 names.
- No change to `join_order`'s default.

## 5. Stage log (CLA, appended as stages land)

### Written 2026-11-28

In the main checkout on `main` at `c43dbf46`, documents only. Not opened;
no build, no run.

### Opened 2026-11-28 on the standing go-ahead

On worktree `er-grouped-join-over-a-walked-heap` from `96b22d48f`
(`v3.5.1-90-g96b22d48f`), on the operator's standing go-ahead of
2026-11-28 (go-ahead-achieving-milestone; `raft-marks-2026-11-28.md` §31).
ER-Q0 (a) and ER-Q1 (a) adopted.

### ER-S0 - the diagnosis

`[measured]` On `er-grouped-join-over-a-walked-heap` at `96b22d48f`
(`v3.5.1-90-g96b22d48f`), `build-release`, `cores = 1`, `group`, the
server pinned to CPUs 0-7 and `eqbench` to 8-23, scenario 2 one booker at
its defaults (300 organizations, 4,000 cargos, 3,000 freights after the
booking phase). Every `ANALYZE` time below carries `ANALYZE`'s own per-row
instrument.

| run | `customer-statement` |
|---|---|
| fresh server, first run | mean 831.4 µs, p50 831.0 µs, p99 859.5 µs - EO's 826 µs reproduced |
| the same server, second run (tables dropped and made again, new oids) | mean 314.6 µs, **p50 189.1 µs**, p99 859.5 µs - **bimodal within one phase** |

What each order costs, `ANALYZE` on the loaded data:

| order | steps | rows examined | pages | DB time |
|---|---|---|---|---|
| written: `s2_freights` walked, `s2_cargos` probed by key | `Scan` 3,000; `Probe` 3,000 opens, 6 matched | 6,000 | 3,029 | **0.98 ms** |
| searched: `s2_cargos` filtered outer, `s2_freights` built | `FilterScan` 4,000, 9 matched; `Scan ... build on=col3`, `build_rows=3000 build_probes=8` | 7,006 | 75 | **0.21-0.27 ms** |

`[measured]` `ADVISE PLAN` proposes `ORDER (s2_cargos, s2_freights)` with
`in_force=uncaptured`; the searched `ANALYZE` prints `capture=deferred`,
and `sys.statistics` holds a prior for `s2_cargos` (4,096, its band) and
**none for `s2_freights`**.

`[source-read]` Why the cell is bimodal: under `join_order = fixed` an
uncaptured shape is searched at every compile (`parser-v2.md` I12), and a
relation without a published prior is priced at `kAssumedRelationRows`,
100,000 (`include/kds/exec/join_order.hpp:43`,
`src/exec/step_compiler.cpp:3337`). Both relations at 100,000 price the
written order cheapest; `s2_cargos` at its prior prices the build order
cheapest. A prior is seeded only for a relation a searched block *wants*
(`plan-stats.md` PS2), at the steward's next step, once a second
(`src/server/expeditor.cpp:2390`, PS4): the booking phase's one-relation
statements want nothing, so `s2_cargos`'s prior first arrives up to a second
after the statement's first compile, and a 50-operation phase of 0.8 ms
runs inside that second whole or in part. `s2_freights` is a heap, and
`ReadRelationPrior` read its data chain's head as a btree root, failed the
page type check and discarded the seed silently, every time
(`src/stats/plan_stats.cpp`, `known-gaps.md` "A heap has no sampled
planner prior"); so the block is never captured, and it is searched again
at every compile.

`[measured]` Which term scales, `--set cargos=`:

| cargos | freights | cell mean | written `ANALYZE` | searched `ANALYZE` |
|---|---|---|---|---|
| 200 | 200 | 73.4 µs | 0.49 ms (200 probes) | the search keeps the written order (`est=0:181,1:1`) |
| 4,000 | 3,000 | 831.4 µs | 0.98 ms | 0.21-0.27 ms |
| 20,000 | 3,000 | 930.9 µs | 0.98 ms (3,000 probes) | 0.53 ms (`FilterScan` 20,000) |

The written order scales with the heap's rows (one descent each, about
330 ns); the searched one with the cargos walked.

**Verdict.** H1 holds, as a blind price rather than a missing arm: the
830 µs is the written order, run while no prior prices the block. H2 does
not hold (`class=JoinSelect`, the native compile). H3 does not hold: the
searched order takes the build. H4 is not where the time is: the fold reads
6 rows. EO's 0.17x was measured inside the blind window; the searched
order is 0.21-0.27 ms on `ANALYZE` against PostgreSQL's 136.7 µs, and that
residue is the walk's per-row cost over 7,006 rows, which ER does not cut
(§4). ER-Q2, Q3 and Q4 are not reached; ER-Q5 is written and adopted.

### ER-S1 - the remedy (ER-Q5 (a))

`[source-read]` What changed, on `er-grouped-join-over-a-walked-heap`
over `96b22d48f`:

- **A heap's prior** (`plan-stats.md` PS1): `stats::ReadRelationPrior`
  samples a heap's Keystone index - the root its anchor's slot names, no
  slot discarding the seed (BY-R10: a reclaimed tree), the index's pages
  checked against the index's oid - by the clustered tree's own stratified
  descent, a leaf's entries counted as its rows.
- **The early step** (PS4a): `PlanStats::SeedWanted`, every 10 ms on core
  0's `system` group (`src/server/expeditor.cpp`), a relaxed exchange and a
  return unless `WantPriors` queued an oid; it takes the parts' wanted oids
  alone (`Part::TakeWanted`, shared with `Merge`), seeds them within one
  page budget and publishes on a change. It merges and folds no posterior.
  A spent budget raises the word again; a full pool's refusal does not.
  `StewardStep` raises it when it leaves wanted oids.
- Tests: `PlanStatsTest.AHeapsPriorIsItsKeystoneIndexsEntries` (exact at
  one leaf, within 1.5x at a grown root, published by the steward) and
  `PlanStatsTest.TheEarlyStepSeedsWantedPriorsAndFoldsNoPosterior`.

`[measured]` The s2 cell on the S1 tree before the review's changes, the
S0 setup: `customer-statement` **mean 202.7 µs, p50 186.1 µs, p99 315.0 µs**
against S0's 831.4 µs on the base; `ANALYZE` prints `order=captured` - the
block now has every prior, so `fixed` captures the searched order
`(s2_cargos, s2_freights)`. The close (S2) is the measurement of record.

**What moves for other shapes.** A join block holding a heap is now
captured under `join_order = fixed` once its priors are published, where it
was searched at every compile: it keeps the order priced at its capture, as
every btree block already did (`parser-v2.md` I12). No new arm or order is
reachable (ER-R1, ER-R2). The cost moves onto no write (ER-R3): the early
step runs on core 0 and reads at most 16 pages for a new shape's relations,
once.

**Review** (`critics-developer`, per step).
- **Two bugs, fixed by the review in place.** (1) A heap whose anchor holds
  no slot for its Keystone index fell back to the catalog's root, which a
  reclaim may have freed and reused: the seed is now discarded. (2)
  `StewardStep` could leave wanted oids without raising the early step's
  word, so they waited a second.
- **Applied.** A full pool's refusal no longer raises the 10 ms retry (risk
  1). `ReadNode`'s `std::function` became a template helper
  (`InternalFacts`). The wanted list's copy is one `Part::TakeWanted`. A
  grown-root assertion was added to the heap test.
- **Rejected.** One anchor-reading helper shared with `ClusteredRoot`:
  that duplication predates ER, and the two callers charge the page budget
  differently. A negative cache for a seed that is always discarded (risk
  2): no such relation was found, and each retry stays inside one budget.
  Raising the word on a failed publish (risk 3): it would rebuild a
  snapshot every 10 ms while an installer holds the latch.

Overhead not measured; measured at the milestone's close.

### ER-S2 - the close

`[measured]` `bench/v3.5.1/results-er-close-v3.5.1-91-gd9d7e6cf6.md`
(`ck-tester`, 2026-11-28 20:06-20:56 UTC, about 50 minutes, no gate
hold): NEW `d9d7e6cf6` against OLD `96b22d48f`, interleaved, a fresh
server a cell, `cores = 1`, `group`, PostgreSQL 18.7 fresh a cell for
scenario 2; 212 runs, every check passed.

| `customer-statement` | OLD mean | NEW mean | PostgreSQL mean | NEW/OLD | NEW/PostgreSQL |
|---|---|---|---|---|---|
| one booker, 4,000 cargos, 5 rounds | 846.1 µs | **209.3 µs** (p50 187.7) | 166.3 µs | 0.25 | 1.26 |
| four bookers | 851.2 µs | 221.6 µs | 155.8 µs | 0.26 | 1.42 |
| one booker, 1,000 operations | 695.6 µs | 201.1 µs | 159.4 µs | 0.29 | 1.26 |
| 200 cargos | 65.0 µs | 23.9 µs | 23.3 µs | 0.37 | 1.03 |
| 20,000 cargos | 643.8 µs | 402.2 µs | 484.3 µs | 0.62 | **0.83** |

Server CPU an operation 814 µs to 180 µs (PostgreSQL 138 µs); the saving
is execution alone. Scenario 2's controls (booking, `manifest-scan`,
`voyage-rollup`) are inside their floors, server CPU ratios 0.99-1.03.
Across 13 other cells (scenarios 0, 1, 3, 4 and 5) no phase is resolvably
slower, the median server CPU ratio 0.96-1.02 a cell; scenario 1's joins
over its heap `s1_daily_stats` are resolvably faster (0.57-0.93x), as a
captured heap block would make them, which the close did not verify by
`ANALYZE`. Scenario 5's write means read +12 % to +22 % inside floors of
36-98 %, the tail of log flush stalls both arms meet; p50 within 1.3 %.

**Verdict.** ER closes: the 0.17x EO measured was the blind window, and the
statement runs at 1.26x PostgreSQL's mean at EO's scale and ahead of it at
20,000 cargos. The residue - the walk's per-row cost over 7,006 rows - is
outside this order (§4).

Status: **CLOSED 2026-11-28** on the operator's standing go-ahead.
