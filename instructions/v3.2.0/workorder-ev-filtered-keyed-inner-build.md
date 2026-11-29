# Work order EV - a keyed inner that its own filter leaves small, built once instead of descended per outer row: explored first, weighed as a read-only gain

Status: **CLOSED 2026-11-29 on the operator's standing go-ahead, abandoned at G0, nothing built**: B1 dropped (EV-Q7 (d), §9). **OPENED 2026-11-29 on the operator's standing go-ahead** (go-ahead-achieving-milestone, `raft-marks-2026-11-29.md` §6, §8), on worktree `plan-cache-exploration-workorder` from `22ee93c88`, after EU-S0 (EV-Q5 (a)). EV-Q0 to EV-Q5 (a) are CLA's proposals adopted on the go-ahead; EV-Q6 (a) is CLA's proposal taken on the operator's renewed go-ahead "both and no verify push" (§6), which reached the item §4 had reserved to the operator. **WRITTEN 2026-11-29** (`raft-marks-2026-11-29.md`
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

`[measured]`, probe, unarchived (EU §0.1): scenario 2's `customer-statement` (`s2_freight.rs:1034-1035`)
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
than tried only when every keyed arm declined.

**This is a change to the build's contract, not an arm inside it** (B1 of
the review). `join-inner-build.md` §5 says *"no statistics, no
cardinality estimate choose the annotation"*. §2 says a captured shape's
build side *"moves only with the catalog or `join_build_max_rows`, never
with the statistics"*. §8 excludes, by decision, *"building for a
`kFilterScan` whose literal already bounds it"*. B1 reverses all three,
and EV-Q6 asks for that as the operator's own mark.

EV explores first:
- S0 censuses how often the shape occurs and measures what it costs;
- G0 admits the arm only if the shape is frequent and costly enough;
- G1 proves it by a spike with an equality harness.

### 0.3 The weights `[operator]` `[design]`

`[operator]` The CRUD weights, applied as EU §2 does. `[source-read]` The
build is a read-chain arm. The write ladder reads none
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

The arm ranks against the key descent by price, and **the crossover is
real** (B3). `join-inner-build.md` §5 dissolves it only because the arm a
build replaces there is a per-row *walk*. B1 replaces a per-row
*descent*, so at one outer row B1 pays a whole-inner walk where the
descent paid one lookup. So the price uses the cost model's own
selectivity constants on **both** sides (`join_order.hpp:52-54`):

- **build**: one walk of the inner, from its relation prior, plus the
  bucketing constant on the inner's prior times its filter's selectivity;
- **descent**: the outer's prior times *its* filter's selectivity, times
  one key descent. Using the outer's unfiltered prior would over-price the
  descent exactly where the outer is selective, which is where B1 loses
  most. *(Corrected at S0: this first cited scenario 2's `manifest-scan`,
  which is one relation and no join (`s2_freight.rs:1030`); the drivers'
  losing case is scenario 5's `stock-level`, §9.)*

No column statistics are added (W13). Two run-time bounds are kept:
- `join_build_max_rows` caps the *bucketed* rows (`join-inner-build.md`
  §7), and its decline falls back to the descent;
- the *walked* rows are not capped by it. A selective filter on a large
  inner passes the cap and still walks the whole relation, which can meet
  `max_rows_touched` (`parser-v2.md:236`) where the descent answered. B1
  is therefore declined at compile where the inner's prior walk would
  exceed what the descent touches by more than the budget allows (O-d).

**Under `fixed` the motivating cell does not reach B1 as captured** (B2).
`customer-statement`'s captured order puts `s2_cargos` outer (§0.1), so
`s2_cargos` is never the inner step that B1 serves. The keyed-inner order
is the written one (`FROM s2_freights JOIN s2_cargos`). The cell moves
only if the order search (`include/kds/exec/join_order.hpp`) prices B1, so
that a searched order puts `s2_cargos` inner, and the shape is then
captured again (EV-Q2).

## 3. The proof owed before B1 is spiked `[quiet-wrong]`

S0 writes each item with `path:line` at the opening commit. A gap stops
EV at G0.

- **O-a Contract.** B1 builds the inner step, never the outer, keeps
  emission order and dies with the statement (`join-inner-build.md` §3's
  rules). It must be shown that walk order and bucket order give the
  emission the key descents gave (`join-inner-build.md` §3 fact 3). A descent by key emits each outer row's one
  match. A bucket replays that row's matches in walk order. Because a key
  or a unique index admits at most one match per key, the two are equal.
  A non-unique index is out of B1's scope.
- **O-b Visibility.** The walk reads under the statement's snapshot. A
  row another core writes between the build and a probe is not visible to
  the statement in either arm. A probe miss is answered as no match only
  when the walk covered the whole inner relation. A walk that stopped (a
  stopping sub-chain, `join-inner-build.md` §6) does not license a miss, and its prefix map's
  positive-first rule applies.
- **O-c NULL and three-valued logic.** A NULL join value buckets nothing
  and matches nothing, as the descent did. The inner's filter is the
  descent's residual, applied at build rather than per probe, and it must
  be three-valued with the same result. **Any conjunct of the step that
  reads a column not its own** (an earlier step's or an enclosing row's)
  excludes the step, as it excludes every build today
  (`join-inner-build.md` §8, `BuildKeyOf`). Only a filter on the inner's
  own columns against literals or bound values qualifies (B4).
- **O-d Read scheduling and the row-touch budget.**
  `join-inner-build.md` §3 fact 2 says the inner is first read when the
  first outer row reaches it. That stays true, but the read becomes a walk
  where it was a descent. That changes the pages a statement touches and
  its yields, though not its answer. The statement's page and yield
  accounting must still be right (`sched.md` §3). A statement the descent
  answered must not be refused `max_rows_touched` because B1 walked
  (`parser-v2.md:236`; §2's compile-time decline).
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
- **EV-R2** No rewrite and no decorrelation (`parser-v2.md` §5, I12
  stands). B1 is an arm on whichever inner step the order places. The
  order search may place a keyed relation inside because B1 prices it
  there, which is a change to the cost model and not a rewrite (§2).
- **EV-R3** No column statistics are added (W13). The price is from
  relation priors, the cost model's selectivity constants and the run-time
  cap.
- **EV-R4** As EU-R4 and EU-R8, with PostgreSQL 18.7 in the same window
  for the ratio.
- **EV-R5** No new configuration key. `join_build_max_rows` stays the cap
  and the off-switch (`join-inner-build.md` §7).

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
| EV-Q2 | Captured orders under `fixed` | **(a)** a captured shape whose captured order already has a filtered keyed inner takes B1 at its next compile. A shape whose captured order does not, `customer-statement` included, reaches B1 only after `DROP PLAN` re-arms its capture and the B1-priced search captures again (§2); the close does this for its cells and records it. (b) B1 under `planned` only |
| EV-Q3 | The bar for G0 | **(a)** the shape's removable server CPU is 5 % or more of the statement's, on at least one driver's read mix: EU-Q2's figure, on the server's own line |
| EV-Q4 | `customer-statement` as the cell | **(a)** yes, with scenario 1's cross-join and scenario 3's `join-loan-user` as controls that B1 must not move |
| EV-Q5 | Order with EU | **(a)** opened after EU-S0, so both orders' W are measured on the same cells. (b) independently, now |
| EV-Q6 | The build's contract (§0.2) | **(a)** `join-inner-build.md` §2, §5 and §8 are revised for B1 alone: a filtered keyed inner's annotation may be priced from the planner's estimates, so under `fixed` it moves with a re-capture, and §8's exclusion of a literal-bounded `kFilterScan` is lifted for a keyed inner. (b) not revised, and EV ends at S0 with its census. **The operator's own mark**: it reverses decisions recorded in a spec |

| EV-Q7 | (written at EV-S0) Who chooses between the descent and B1. S0's census: a **shape rule** takes B1 wherever nothing prices it - the written order, every captured order under `fixed` (a captured compile reads no statistics, PS9), `written` mode - and scenario 5's `stock-level` would then walk 20,000 stock rows to replace about 200 descents (4 % of scenario 5's transaction mix, `s5_orderentry.rs:21-22`); a **price rule** compiles each eligible step both ways (up to 2^k chains an order) and, since a capture stores only the order (`captured_plans.hpp:23-28`), either `sys.plans` carries the arm (a catalog format change) or B1 runs under `planned` only and reaches no statement under the default `fixed` | (a) a shape rule; (b) a price rule under `planned` only; (c) a price rule with the arm in the capture; **(d) B1 dropped at G0**. **Reason for (d)**: (a) is a measured-loss rule on the drivers' own read mix; (b) serves nothing by default; (c) moves a persisted format and reverses recorded spec decisions (six in `join-inner-build.md`, four passages of `parser-v2.md`, census iv) for one shape - scenario 2's customer statement, 60 calls a run in a reporting phase - though its estimated saving (about 29 %, confidence low) would meet EV-Q3's bar: the drop rests on the rule, not the figure. **Not examined** (found at S0's review): (e) a run-time rule - the step compiles to `kProbe` with a B1 annotation and each outer row's descent also advances an inner build walk by `m` rows from a key mark, switching to the map when the walk completes; the compile stays `f(shape, catalog)`, so a capture and `fixed` are untouched, and its loss is bounded (about 2x the better arm) where (a)'s is not, but `stock-level` would still pay roughly +25 % to +100 % for `m` of 5 to 20 (estimate, confidence low), and it is new VM code on the `kProbe` dispatch (`step_vm.cpp:641-657`) with `BUILD` and `TUPLE_KEY` pins to re-rule |

### Marks

| item | mark | whose |
|---|---|---|
| EV-Q0 | **(a)** | CLA's proposal, adopted on the operator's standing go-ahead of 2026-11-29 (go-ahead-achieving-milestone; `raft-marks-2026-11-29.md` §8) |
| EV-Q1 | **(a)** `[quiet-wrong]`: premise re-read at `22ee93c88` - a tuple key or a unique index admits one visible row a key under a snapshot (O-a) | as EV-Q0 |
| EV-Q2 | **(a)** | as EV-Q0 |
| EV-Q3 | **(a)** | as EV-Q0 |
| EV-Q4 | **(a)** | as EV-Q0 |
| EV-Q5 | **(a)**: EU-S0 has run | as EV-Q0 |
| EV-Q6 | **(a)**, taken and not exercised: it governs the contract's revision, which only S2 would make, and G0 dropped B1 (EV-Q7) | CLA's proposal, taken on the operator's renewed go-ahead "both and no verify push" (§6) |
| EV-Q7 | **(d)** | written at S0, CLA's proposal adopted on the standing go-ahead of 2026-11-29 (go-ahead-achieving-milestone) |
## 7. Stages

- **EV-S0 the census, the proof and the premise** (no engine code):
  - (i) every join in the scenario drivers and the BS corpus whose inner
    is keyed on the join column and filtered, with its outer and inner
    cardinalities;
  - (ii) O-a to O-f written with `path:line`;
  - (iii) `customer-statement` under both orders, priced and measured.
    The captured order (`s2_cargos` outer) runs as captured. The written
    order (`s2_freights` outer, `s2_cargos` the keyed inner, the order B1
    serves) is forced by `CREATE PLAN ... ORDER`, and its key-descent loop
    is timed by a spike counter, which gives what B1 would replace;
  - (iv) W.

  G0's verdict follows, and a `critics-developer` review reads the proof.
- **EV-S1 the spike**: B1 behind no switch, on a spike branch never
  merged, with EV-R1's harness. G1 follows.
- **EV-S2 implementation**: B1 built, with its price in the order search
  (`include/kds/exec/join_order.hpp`) and the ladder.
  `join-inner-build.md` §2, §5 and §8 and `parser-v2.md` I12 are revised
  as EV-Q6 marks. The harness becomes a test.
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

As the header says. The `critics-developer` review's findings (B1 to B4,
C2, C7, D1, D2) are applied in the same branch.

### Opened 2026-11-29

From `22ee93c88`, after EU-S0 (EV-Q5 (a)); `raft-marks-2026-11-29.md` §8.

### EV-S0 - census, proof, premise; G0 (2026-11-29)

**Census** (read-only, at `0bf5003c4`), kept at
`bench/v3.5.1/archive/ev-s0-v3.5.1-142-g0bf5003c4/census.md`: over the
eqbench drivers, the BS scripts, `sim/` and the fuzz corpus, the joins
whose inner is reached by its tuple key with a filter of its own are
**scenario 2's customer statement** (60 calls a run, plus verify's I3),
**scenario 5's `stock-level`** (`s5_stock`, 20,000 rows, filtered by
`s_quantity < ?`, against about 200 order lines: B1 loses), the sim view
harness (40 and 10 rows, correctness only), and one fuzz file that never
compiles. No driver declares a unique secondary index. Scenario 3's
`join-no-literal` qualifies in its reverse order, and the search would
take it there. O-a, O-b, O-c and O-f hold as read (O-c's one gap: the map
needs one descriptor where the descent takes any integer width, a safe
decline); O-d: nothing checks `max_rows_touched` at compile, and a join's
inner walk does not yield (`sched.md:43`); **O-e: a captured compile reads
no statistics** (`step_compiler.cpp:3253-3257`), so a priced B1 cannot be
reproduced by a capture that stores only the order.

**Premise** `[measured]`, a probe, its output unarchived (scenario 2
loaded by `eqbench`, `cores = 1`, `bench/v3.5.1/archive/ev-s0-v3.5.1-142-g0bf5003c4/evprobe.*`;
the binary is `$HOME/bench-runs/eu-close/bin/kds_fix`, a release built from
a source copy whose `src/` and `include/` differ from `5365e4d0c`'s in
`src/exec/kept_chain.cpp` alone - the S2c skip without its 1-in-64 lapse -
which this join, declined by the kept chain, meets at most as one 0.4 µs
check in 64 calls): server CPU a call from `sys.statement_stats`'s
`cpu_us`, so not comparable with ER's client-side means. The captured
order (`s2_cargos` outer, the freights bucketed) costs **177.6 µs** a
call, 3,000 build rows (the mean over 2,060 calls: eqbench's 60 and the
probe's 2,000); the written order forced by a plan (`s2_freights` outer,
`s2_cargos` probed by key) **about 774 µs** (3,000 descents, 3,029 pages),
derived as (471.4 x 4,060 - 177.6 x 2,060) / 2,000 = 774.0 from the
cumulative mean after both runs. ER's close read server CPU 180 µs on KDS
and 138 µs on PostgreSQL (`workorder-er-grouped-join-over-a-walked-heap.md`, ER-S2). Estimate: B1 about 120 to 130 µs, 29 % under the
captured order (basis: the bucketing constant over 3,000 rows replaced by
3,000 map probes; confidence low, the probe cost unmeasured). The cost
model prices it the same way: 13,070 against 10,110 (census iii).

**G0.**

| cut | obligation | bar | G0 |
|---|---|---|---|
| B1 | O-a, O-b, O-c (its one gap a safe decline) and O-f hold as read; O-d's two items are unverified (the census's "Unverified"); O-e is not met: **no sound choice rule** (EV-Q7): a shape rule loses `stock-level`, a price rule needs a capture format change or serves nothing under `fixed` | about 29 % on one 60-call reporting shape (estimate) | **dropped** (EV-Q7 (d)) |

EV ends here, nothing built; `join-inner-build.md` is unchanged (EV-Q6 (a) not
exercised). What would reopen it: a capture that records each step's arm,
which would make every priced arm reproducible under `fixed`; or a
run-time rule of EV-Q7's (e) whose slice `m` is tied to something
structural, so `stock-level`'s loss goes; and, for either, a driver whose
read mix carries a filtered keyed inner at weight.

**Review** (`critics-developer`, at `d390b90be`): every `path:line` and the
774 µs derivation checked; fixed by the review in `f41bc0bba` - the status
(`abandoned`, not `closed-paper`), the known-gaps entry comparing server
CPU with ER's client mean, the probe's binary (`kds_fix`, one file of S2c
short of `5365e4d0c`), `stock-level`'s 4 % being of the transaction mix,
G0's obligations listed one by one, EV-Q6's wording; applied after it -
EV-Q7's run-time option (e) named as not examined, the reason's clause
that contradicted EV-Q3's bar removed, the probe's output saved beside its
scripts (`probe-output.txt`). Rejected: none.
