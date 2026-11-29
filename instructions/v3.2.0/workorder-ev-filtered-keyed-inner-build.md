# Work order EV - a keyed inner that its own filter leaves small, built once instead of descended per outer row: explored first, weighed as a read-only gain

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md`
§4), on the operator's word *"write a milestone for item 2 as well"*
(given in Korean, rendered here). Item 2 was the second finding of CLA's
planner-path report of 2026-11-29; the same report's recommendation 2 (a
reordered block's second compile) is EU's P1 (EU §3), not this order.
Written by CLA on worktree `plan-cache-exploration-workorder` from
`23e092f1b` (`v3.5.1-124-g23e092f1b`). Documents only. Nothing was built.

**Every `[source-read]` claim with a `path:line` was read by CLA at
`23e092f1b`.** The `[measured]` plan in §0.1 is from the same probe as
EU's §0.1: a release `kds_server` at `4ca8ec4ea`, whose engine sources
equal `23e092f1b`'s, at `cores = 1`, with scenario 2 loaded through
`eqbench` at its defaults. S0 re-measures it (EV-R4).

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]` and
`[quiet-wrong]`, as in DT's order.

Related:
- `docs/spec/join-inner-build.md`: §2 (the side chosen since CB-S2), §3
  (the contract and its hard rules), §5 (the selection rule) and §7 (the
  cap).
- `instructions/v3.2.0/workorder-er-grouped-join-over-a-walked-heap.md`:
  ER-Q2 (a), the same arm, written and not reached; ER-S2's figures.
- `instructions/v3.2.0/workorder-cb-join-planner.md` §3.3.
- `docs/spec/plan-stats.md` (relation priors; no column statistics, W13).
- `instructions/v3.2.0/workorder-eu-prepared-chain-reuse.md`: the other
  half of the 2026-11-29 report.

## 0. What EV is

### 0.1 Correction to the report that prompted it

Correction: the report's item 2 said "the join does not choose its build
side: it always buckets the inner relation". That is false as stated.

Evidence: `join-inner-build.md` §2 says *"the side it builds is chosen
since CB-S2: ... the join planner chooses which relation is the inner
step - the one whose build its cost model prices cheapest"*. ER-S0 found
that the searched order already puts the filtered `cargos` outer and
builds the heap once a prior prices it (ER-Q2's row).

What the plan does show is narrower, and it is EV's subject.

`[measured]` Scenario 2's `customer-statement` (`s2_freight.rs:1034-1035`)
at the probe:

```
planned order=captured
step 1 FilterScan s2_cargos     opens=1 examined=4000 matched=9
step 0 Scan s2_freights build on=col3   inner_built=1 build_rows=3000 build_probes=8
DB time 0.32 ms
```

The filter leaves 9 cargos, but the build buckets all 3,000 freights,
because the build is always the inner step's (§3 rule: *"never build the
outer side"*). The other order would build 9 rows and walk the freights
once. That order is not open to the build today:
- it puts `s2_cargos` inner, and `s2_cargos` is a btree joined on its own
  tuple key (`s2_cargos.id`);
- so the tuple key arm takes the step, at one descent per freight row;
- the build is *"the last arm of the structure ladder, tried only when the
  tuple key arms, both index arms, and both Cabin arms declined"*
  (`join-inner-build.md` §5).

So the cheap plan is the one PostgreSQL runs: a hash join built on the
filtered `cargos`, with `freights` scanned once (ER's §0). KDS cannot
reach it, because a keyed inner is never built.

`[measured]` (quoted) ER-S2: `customer-statement` is 209.3 µs on KDS
against 166.3 µs on PostgreSQL 18.7, 1.26x
(`workorder-er-grouped-join-over-a-walked-heap.md:241`).

Estimate: bucketing 3,000 rows costs about 112 µs, of which a 9-row build
would pay about 0.3 µs; 3,000 probes of a 9-entry map in its place cost
tens of µs (basis: the bucketing constant, 37.2 ns a row at 10,000 inner
rows, `join-inner-build.md` §5; the probe cost is unmeasured; confidence:
low). If that holds, the cell moves to about PostgreSQL's figure or below.

### 0.2 What EV does

`[design]` EV asks whether a **keyed inner whose own filter leaves few
rows** should take the statement-local build as an arm. That arm would be
ranked by price against the per-outer-row key descent it replaces, rather
than tried only when every keyed arm declined. EV explores first:
- S0 censuses how often the shape occurs and measures what it costs;
- G0 admits the arm only if the shape is frequent and costly enough;
- G1 proves it by a spike with an equality harness.

### 0.3 The weights `[operator]` `[design]`

`[operator]` CRUD weights 45 / 25 / 20 / 10, a direction and not a bar
(`CLAUDE.md`, Working Rules, 2026-11-28).

`[source-read]` The build is a read-chain arm. The write ladder reads none
of it: an `UPDATE ... FROM` or `DELETE ... USING` is the statement's
`WHERE` made one `EXISTS` sub-chain (`parser-v2.md` I20), and the build
declines every sub-chain compiled through `CompileWhere`
(`join-inner-build.md` §8). So EV serves **read alone**. Its weighted share is
`W = 0.45 · r_read / c_read`, with update, insert and delete at 0.

`[design]` Estimate: EV's W is below EU's on the scenario mixes. EV moves
one join shape. EU moves every prepared statement's compile across all
four kinds (basis: EU §0.1 and §2; confidence: medium). So EV-Q5 proposes
that EV opens after EU's S0 has given W for both, unless the operator
orders otherwise.

## 1. The tree as read `[source-read]`

- **The build's hard rules**: never build the outer side, never reorder
  emission, never survive the statement and never feed Waystone
  (`join-inner-build.md` §3, `:91-93`).
- **The lazy build**: the first outer row's inner walk doubles as the
  build. Every later outer row probes the map. A probe reads a btree
  entry through `VerifyTupleAt`, and a miss resolves by a tuple key
  lookup (`join-inner-build.md` §2, BD-R3 E3).
- **The selection rule**: the annotation is `f(shape, catalog)`. The
  order that puts a relation inside is priced from the planner's
  estimates. A build is priced only under a quarter of
  `join_build_max_rows`, and never where one declined
  (`join-inner-build.md` §5, CC-S3).
- **No column statistics** (`plan-stats.md`, the operator's ruling W13).
  A filter's selectivity is not measured: the cost model assumes a fixed
  fraction per conjunct kind - 0.01 for an equality to a literal, 0.3 for
  one end of a range, 0.5 otherwise (`include/kds/exec/join_order.hpp:52-54`)
  - so the arm can be priced by a constant guess of how many rows a filter
  keeps, never by the column. §2 says what it is priced by.
- **Under `join_order = fixed`** a captured order names the inner side,
  and the annotation is the compile's again at every compile given that
  order (`join-inner-build.md` §2). An administrator's
  `BUILD <relation> ON | OFF` pins or takes the build (CX-S5).

## 2. Candidate `[design]`

**B1 the filtered keyed inner, built.** A join step whose inner relation
is reached by its tuple key (or by a unique index) on the join column,
and which carries a filter of its own on the inner's columns, may take
the statement-local build:
- the first outer row walks the inner once under the filter and buckets
  the matched rows by the join column;
- every later outer row probes the map;
- a probe miss means no match, because the walk saw every row the filter
  admits under the statement's snapshot (§3, O-b).

The arm ranks against the key descent by price:

- **build**: one walk of the inner, from its relation prior, plus the
  bucketing constant on at most the inner's rows, capped by
  `join_build_max_rows`;
- **descent**: the outer's estimated rows times one key descent.

Both are priced from relation priors alone, so no column statistics are
needed. The filter shrinks only the bucketed count, which the lazy build
pays as it finds it. An unselective filter is bounded by the cap's
run-time decline (`join-inner-build.md` §7), which falls back to the descent the arm replaced.

## 3. The proof owed before B1 is spiked `[quiet-wrong]`

S0 writes each item with `path:line` at the opening commit. A gap stops
EV at G0.

- **O-a Contract.** B1 builds the inner step, never the outer, keeps
  emission order and dies with the statement (§3's rules). It must be
  shown that walk order and bucket order give the emission the key
  descents gave (§3 fact 3). A descent by key emits each outer row's one
  match. A bucket replays that row's matches in walk order. Because a key
  or a unique index admits at most one match per key, the two are equal.
  A non-unique index is out of B1's scope.
- **O-b Visibility.** The walk reads under the statement's snapshot. A
  row another core writes between the build and a probe is not visible to
  the statement in either arm. A probe miss is answered as no match only
  when the walk covered the whole inner relation. A walk that stopped (a
  stopping sub-chain, §6) does not license a miss, and its prefix map's
  positive-first rule applies.
- **O-c NULL and three-valued logic.** A NULL join value buckets nothing
  and matches nothing, as the descent did. The inner's filter is the
  descent's residual, applied at build rather than per probe, and it must
  be three-valued with the same result.
- **O-d Read scheduling.** §3 fact 2 says the inner is first read when the
  first outer row reaches it. That stays true, but the read becomes a walk
  where it was a descent. That changes the pages a statement touches and
  its yields, though not its answer. The statement's page and yield
  accounting must still be right (`sched.md` §3).
- **O-e Plans.** How a captured order under `fixed` meets the new arm
  (EV-Q2). `BUILD ON` / `OFF` keep their meaning (CX-S5). An
  administrator's `ACCESS <relation> TUPLE_KEY` pin keeps the descent.
- **O-f Location hints.** A probe of a btree entry is verified at the slot
  (BD-R3 E3), and a heap's through its Keystone index, exactly as the
  build does today.

## 4. Rules

- **EV-R1** `[quiet-wrong]` B1 answers what the descent answers: the same
  rows in the same emission order, with the same refusals. No stage lands
  without an equality harness green over every join statement in
  `tests/`, the inner-build contract suite (which compares configurations
  byte for byte, `CLAUDE.md`) and a randomized two-core interleaving of
  writes on the inner relation during a built statement.
- **EV-R2** No rewrite and no decorrelation. B1 is an arm on an inner step
  that the planner already placed, and `parser-v2.md` §5 (I12) stands.
- **EV-R3** No column statistics are added (W13). The price is from
  relation priors and the run-time cap alone.
- **EV-R4** Re-measure the premise before building, in `build-release`,
  through `eqbench`. Each cell is an interleaved A/B, with the server
  pinned to P-cores 0 to 7 and the harness on 16 to 23, and PostgreSQL
  18.7 in the same window for the ratio. The time budget is 20 minutes a
  stage and about an hour for the close.
- **EV-R5** No new configuration key. `join_build_max_rows` stays the cap
  and the off-switch (`join-inner-build.md` §7).
- **EV-R6** The weights order the work and never pass or fail it (§0.3).

## 5. Gates

| gate | when | passes if | else |
|---|---|---|---|
| **G0 - admission** | S0 | O-a to O-f hold as read, **and** the census finds the shape in at least one scenario driver's read mix, with a removable share that reaches EV-Q3's bar | not built, with the census and the figure in §9 |
| **G1 - proof of concept** | S1 | the spike's equality harness passes with no difference, the suite is green on the spike, and the saving is resolved outside the A/B floor on the shape, with no resolvable loss on any other join cell | not implemented |
| **G2 - implementation** | S2 | the full suite and the four comparing contract suites are green, and the standard point cells are inside their floor | does not land |

## 6. Items for the operator (EV-Q), CLA's proposals

| item | question | proposal |
|---|---|---|
| EV-Q0 | Is EV opened, and with what scope? | **(a)** S0, then S1 if G0 admits, then S2 if G1 passes. (b) S0 alone |
| EV-Q1 | B1's scope | **(a)** an inner reached by its tuple key or a unique index on the join column, with a filter of its own. (b) also a non-unique index, which needs O-a's emission argument rewritten for many matches per key. `[quiet-wrong]` exposure grows with (b) |
| EV-Q2 | Captured orders under `fixed` | **(a)** a captured shape takes B1 at its next compile like any arm the ladder ranks, since the order is what is captured and not the arm (`join-inner-build.md` §2). `DROP PLAN` is not needed. (b) only under `planned` and for shapes not yet captured |
| EV-Q3 | The bar for G0 | **(a)** the shape's removable server CPU is 5 % or more of the statement's, on at least one driver's read mix: EU-Q2's figure, on the server's own line |
| EV-Q4 | `customer-statement` as the cell | **(a)** yes, with scenario 1's cross-join and scenario 3's `join-loan-user` as controls that B1 must not move |
| EV-Q5 | Order with EU | **(a)** opened after EU-S0, so both orders' W are measured on the same cells. (b) independently, now |

## 7. Stages

- **EV-S0 the census, the proof and the premise** (no engine code):
  - (i) every join in the scenario drivers and the BS corpus whose inner
    is keyed on the join column and filtered, with its outer and inner
    cardinalities;
  - (ii) O-a to O-f written with `path:line`;
  - (iii) `customer-statement` under both orders, priced and measured.
    The written order is forced by `CREATE PLAN ... ORDER`, and the
    filtered-inner order's cost is measured by a spike counter around the
    key descent loop;
  - (iv) W.

  G0's verdict follows, and a `critics-developer` review reads the proof.
- **EV-S1 the spike**: B1 behind no switch, on a spike branch never
  merged, with EV-R1's harness. G1 follows.
- **EV-S2 implementation**: B1 built. `join-inner-build.md` §2 and §5 and
  `parser-v2.md` I12 revised. The harness becomes a test.
- **EV-Sz the close**: the S0 cells and the controls (EV-Q4) as an
  interleaved A/B over the milestone's change, with PostgreSQL in the
  window. Results go to `bench/v3.5.1/results-ev-close-<describe>.md`.

## 8. What EV does not do

- It does not decorrelate a subquery. A correlated `EXISTS` is still run
  per outer row. That is the same report's item 3, a spec decision
  (`parser-v2.md` §5), and it has no order.
- It does not add column statistics (W13).
- It does not build an outer side, or a map that outlives the statement.
- It does not touch the write ladder.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-11-29

On worktree `plan-cache-exploration-workorder` from `23e092f1b`,
documents only. Not opened; no build. The plan quoted in §0.1 is the
probe's, on a release binary at `4ca8ec4ea` (engine sources equal to
`23e092f1b`'s), and §0.1's correction is recorded there.
