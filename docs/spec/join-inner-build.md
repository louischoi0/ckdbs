# The statement-local inner build (spec)

Status: **built.** §3 is accepted into `docs/spec/parser-v2.md` §5 as the
third sanctioned mechanism beside `ORDER BY` and equality propagation.

Related docs: `docs/spec/parser-v2.md` §5 (the contract this must not break),
`docs/spec/cabin.md` §4a (the machinery this reuses), `docs/spec/index.md`
§8a, `docs/spec/crosscore.md`.

---

## 1. The gap

A join on a column with **no index and no Cabin** walks the inner
relation once per outer row — O(outer × inner) — and nothing else in the
engine improves it: equality propagation needs a literal, the correlated
index probe (`index.md` §8a) needs an index, the correlated Cabin probe
(`cabin.md` §4a) needs a Cabin and key repetition. A **per-statement
build** needs no declaration and no repetition; this spec is that
operator, shaped to this engine's contracts. Its cost floor is one inner
pass plus k cheap probes, and the inner pass is work no design removes.

## 2. What it is, in one paragraph

When a join's inner step would be a **walked join** — a `kScan` whose
residual binds an own column by equality to an earlier step's or an
enclosing chain's column, with no index and no Cabin to serve it — the
executor builds, **once per statement**, an in-memory map from the join
column's values to the matching rows' tuple keys (and location hints), by
letting the **first outer row's inner walk double as the build**. Every
later outer row probes the map instead of walking. The map is discarded
when the statement ends. Nothing is declared, persisted, recorded,
replayed, or shared.
A join on a **cabined** column takes the same map for the keys its Cabin
has not observed (§5a).

**A location hint is verified on a btree** (BD-R3 E3,
`instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`). The
statement writes nothing between its build and its probes, but another
core may, and a leaf places a row where its key sorts, shifting the rows
after it. So a probe reads an entry through `VerifyTupleAt` - the
Keystone id at the slot against the bucketed tuple key - and resolves a miss by a
tuple key lookup (`step_vm.cpp`'s build probe, `exec::LocateRow`); a
heap's entry is verified the same way, and its miss's lookup goes through
its Keystone index (`heap-and-tuple.md` §3.1b).

**The side it builds is chosen since CB-S2** (`instructions/v3.2.0/workorder-cb-join-planner.md`
§3.3): the build hashes the inner step of the chain as before, and the join
planner chooses which relation is the inner step - the one whose build its
cost model prices cheapest, and a build it expects past `join_build_max_rows`
is priced as the per-row walk it falls back to. §3 below is the argument for
the build inside one chain; the chain's order is no longer written order
(`parser-v2.md` I12). **Under `join_order = fixed` (CX-S0) the side is
fixed with the order**: a captured order names which relation is inside,
and the annotation is the compile's again at every compile given that
order, so the build side of a captured shape moves only with the catalog
or `join_build_max_rows`, never with the statistics. **An administrator's
plan may pin it** (CX-S5, `parser-v2.md` I12): `BUILD <relation> OFF`
takes the build's rank from that step, and `BUILD <relation> ON` holds
the step to the build - the keyed arms ranked above it stand aside - met
only where this spec's rule would annotate the step; neither changes the
rule, the rank of the filter scan above it, or the cap's run-time decline
(§7).

## 3. Why this does not break the chain's contract

`docs/spec/parser-v2.md` §5 (I12) is the constraint: the chain is the plan -
the written order, or the join planner's for a planned block - it runs front
to back, and decorrelation rewrites are forbidden by name. Three facts keep
the build inside that contract:

1. **The outer relation still drives.** The build changes how an inner
   *match set* is located, never which relation iterates or what joins
   what. It is the same claim the correlated index probe and the
   correlated Cabin probe make: a correlated probe of a structure is not
   a reorder. The build is a correlated probe of a structure whose
   lifetime is one statement.
2. **The lazy build never changes read scheduling.** The inner relation
   is first read exactly when written order says it is — when the first
   outer row reaches the inner step. The build is that walk's side
   effect, precisely the Recording pattern `cabin.md` §4 states
   ("it was going to scan anyway; recording is a side effect").
3. **Emission order is untouched.** The map's buckets are appended in
   walk order, so a probe replays each key's matches in exactly the
   order the walk would have emitted them — for a named key and an
   issued one alike, since build order *is* the walk's order, whatever
   that order is. (This is stronger
   than the tuple-key-sort argument IX8a and the Cabin serve need, because the
   build captures order rather than reconstructing it.)

What the build must **not** do, stated as hard rules: never build the
outer side; never reorder emission; never survive the statement; never
feed Waystone (search-class, like every set-returning kind).

## 4. Trust class: none, and that is the point

The map is not a fourth trust class. It is the statement's **own read**,
MVCC-filtered under the statement's snapshot at the moment of the build
— and the snapshot is fixed for the statement in every isolation level,
so a row visible at build time is visible at every later probe of the
same statement. There is no write hook (a SELECT statement writes nothing
between build and probe — and only SELECT compiles the build: a DML
statement's `WHERE` sub-chain is excluded in §8, because its own writes
between outer rows are exactly what would invalidate the map), no
observation threshold, no cap-authority question, no persistence class.
`ANALYZE` reports `inner_built=1 build_rows=N build_probes=k−1`:
`build_probes` counts the outer rows *served from* the map, which is
k−1 because the first row's walk was the build; `build_rows` counts rows
*bucketed*, which a discarded map keeps, so `inner_built=0 build_rows=N`
is the honest rendering of "it got N rows in and threw them away".
`IsTrailReplayable` does not move.

## 5. The selection rule stays `f(shape, catalog)`

The build is the **last arm of the structure ladder**, tried only when
the tuple key arms, both index arms, and both Cabin arms declined — i.e. for
exactly the walked-join shape. **A relation the join enters by its tuple key is
therefore descended once per outer row and never built**, however few rows its
own filter leaves: the tuple key arm ends the ladder for the step, and
`BuildKeyOf` declines a tuple key equality, so no pin reaches a build either
(`src/exec/step_compiler.cpp`). No rule that builds such an inner is adopted;
the rules examined, the one named and not examined, and what the descents cost
on scenario 2 are `instructions/v3.2.0/workorder-ev-filtered-keyed-inner-build.md`
§9 (EV-Q7 (d)). The correlated Cabin probe ranked above it carries the
same annotation as its miss's fallback (§5a). No statistics, no cardinality estimate
choose the annotation: the lazy form is what removes the need for one.
Since CC-S3 the order that puts a relation on the inner side - and so
decides whether a build pays - is priced from the join planner's estimates
(`plan-stats.md`), a build priced only under a quarter of
`join_build_max_rows` and never where one declined; the lazy build stays
the runtime guard. At k = 1 the statement
pays one walk plus the build's per-row constant, and a stopping
sub-chain pays it only on the prefix it walks anyway (§6). The
crossover a planner needs statistics to find is dissolved rather than
estimated — the same move the correlated Cabin probe made.

The constant is **paid on every bucketed inner row of the first walk**
(37.2 ns/row at 10,000 inner rows, measured against `bench/` at `1769487`,
which puts the plain join's break-even under k = 2); k = 1 pays it with no
payback. Driving the constant down is the design work, not deciding when
to pay it. **Deferring the build to the second outer row is declined**: it
moves the k = 1 loss to k = 2 rather than removing it, an argument from
arithmetic over the measured parts; reopening it means building and
measuring one.

Ladder order is also the economics: a converged Cabin serve beats any
per-statement rebuild, so banked structures stay ahead of the build, and
the build stays ahead of the walk.

## 5a. A correlated Cabin probe's miss falls to the build (DQ)

A join on a cabined inner column compiles to the correlated Cabin probe
(`cabin.md` §4a), ahead of the build, and **carries the build's annotation
as its miss's fallback**. The annotation is the one this section's rule
gives the step as a walk. It has the same `BuildKeyOf` key, which is the
conjunct the probe is keyed on, and the same declines: a function or
boolean conjunct, a second conjunct reading another relation, §8's filter
scan, a DML `WHERE` sub-chain, a scalar sub-chain. The one difference is
the walk class. An administrator's plan pinning `ACCESS <relation> CABIN`
keeps the fallback, and `BUILD <relation> OFF` alone takes it (DQ-Q5,
DQ-Q9). `BUILD ... ON` beside a Cabin pin is still refused, because `ON`
is the walk's. The step stays `kCabinProbe`: the annotation marks no
kind, and nothing keyed on a kind changes.

At execution the probe's three answers are:

- **A hit** is served from the set, as before.
- **A miss that records nothing** goes to the build's arm instead of walking
  the inner relation whole. This covers a key's first sighting, a value the
  value cap refuses, a NULL outer key, a recording the banking gate
  declines (`cabin.md` §6a), and a store that is switched off. The
  statement's first such miss walks and buckets, and every later one
  probes the map. Past `join_build_max_rows` the step walks per miss for
  the rest of the statement, as §7 says.
- **A miss due to record** is the recording walk, unchanged
  (`WalkAndRecord`). It is a whole walk with one key announced, and it
  neither reads nor fills the map.

**In a sub-chain** (a correlated `EXISTS`, `NOT EXISTS`, `IN`'s per-row
form) the fallback is §6's prefix form. A miss replays the bucket the
walks so far filled. A replayed row that qualifies is conclusive, and an
absence is conclusive only once the map covers the relation. Otherwise the
miss resumes the walk at the mark and extends the map. So within
`join_build_max_rows` every inner row is visited at most once by the
statement's fallback walks. Past it the map freezes, keeps serving its
prefix, and each later miss walks from the frozen mark (§6). The recording walk's completion license
(`cabin.md` §4a) runs through the stop in a walk of its own, which neither
reads nor moves the map or its mark (DQ-S0 (ii), DQ-S3).

So the Cabin observes exactly what it observed before: the same sightings,
recordings, commits and declines, and the same counters. Nothing is banked
from the map. A set's only source is still the announced walk (`cabin.md`
§6), because the map is a statement's unannounced read and holds only the
rows passing the step's other conjuncts (DQ-R2).

**What it buys** (DQ-S0, `bench/v3.5.0/results-dq-s0-premise-v3.5.0-96-g68e5a69fd.md`):

- Where the gate declines every recording, the probe used to walk once per
  outer row in every statement. That was 116x to 249x the uncabined join,
  and at the engine's defaults a refusal for the row-touch budget where the
  uncabined join answers. It now walks once a statement.
- **The cap bounds it.** The fallback is the build, so past
  `join_build_max_rows` its map declines and every miss walks, as the
  uncabined join's would.
- What it leaves: a statement whose misses are all recording touches still
  walks once per outer row (`known-gaps.md`, Cabin).

A converged join is untouched: every key is a hit and the fallback is
never reached. `ANALYZE` reports the existing fields together:
`cabin_hits`, `cabin_misses`, `inner_built`, `build_rows`, `build_probes`.
The plan statistics fold a Cabin step's decline only where its fallback
bucketed rows and published no map (DQ-Q10).

The cost model prices the step as the Cabin probe it is (DQ-Q6), so no
order and no capture moves with it. The Cabin controller's signal does
move, as any cheaper walk moves it: a step's `pages` falls where the map
replaced walks.

## 6. The stopping sub-chain: a prefix map, positive-first

A correlated `EXISTS`-class sub-chain's inner walk **stops at the first
qualifying row**, so the first outer row's walk yields a partial map.
The design does not complete it — it makes partiality safe:

- **The map is a walk-order prefix.** Rows are bucketed up to a
  high-water mark, and every walk traverses the engine's one walk
  order, so what the map covers is a position, not a guess. **The mark is a
  key** - the last tuple key the walk covered, a resume skipping every row
  at or below it - because another core's placement can shift a marked
  leaf's rows between two walks, and keys only move right (BD-R3 E4).
- **A hit is conclusive.** A bucketed row, re-checked against the full
  residual, proves the row exists — the positive-only rule
  `docs/spec/parser-v2.md` §6 states for `Exists` replay: a partial
  structure can prove presence, never absence.
- **A miss resumes the walk at the mark.** Rows before the mark are
  exactly the bucketed ones and the probe already answered them for
  this key, so the resumed walk starts where the last one stopped,
  extends the map, and advances the mark. A walk that reaches the end
  completes the map, and later misses become conclusive absences.

**Every inner row is visited at most once per statement**, so the
statement pays at most one full pass plus probes, with no earn gate, no
publication gate, and no budget carve-out (every charged row is a row the
statement's own walk visits). The plain join of §2 is the degenerate
case: its first walk never stops, so the mark reaches the end immediately
and the map is total from the second outer row on.

What the prefix trades is **the sum of the per-outer-row walks for the
longest single walk, plus the build constant on every row of that walk**,
so the crossover is where the sum exceeds the max by more than the
constant (k ≈ 5 against `bench/` at `1769487`); the rule holds at every k,
its cost does not.

The class is what compiles to an `Exists`-kind stopping walk —
`EXISTS`, `NOT EXISTS` (its hit proves existence, its completed miss
proves absence; both conclusive), and `IN (subquery)`'s per-row form
(parser-v2 §2: `IN` compiles to `Exists`). A scalar sub-chain also
stops early, but its cardinality check is conclusive only against a
*complete* map; it stays excluded (§8).

Under the cap (§7) a frozen map stops extending but keeps serving its
prefix: hits stay conclusive, misses walk from the frozen mark — still
never worse than the plain walk.

The alternative form — walk on through the stop and publish only a
completed map, the license `cabin.md` §4a grants a recording Cabin walk —
is **rejected** for the build: it prices a data-dependent break-even and
pays unearned completion walks, which the prefix form deletes along with
the publication gate and the budget carve-out.

## 7. Memory, and the cap

The map holds one entry per inner row: the join-column value (bucketed),
the tuple key, and a location hint — the Cabin's 24-byte entry is the natural
unit, reused rather than redesigned. Bounded by a config knob:

- `join_build_max_rows` (default `65536`, `kDefaultJoinBuildMaxRows`) —
  rows, not bytes, following `aggregate_max_groups`' argument. **Refusal
  semantics are the Cabin's, not the aggregate's**: past the cap the step
  reverts to per-row walks for the rest of the statement — always legal,
  never an error, because the map is a shortcut and the walk is always
  there. (The aggregate fails its statement because it has no fallback;
  the build always has one.) `0` disables the build outright — the
  opposite reading of the row-touch budget's zero, deliberately, because
  "unlimited map" has a number where "unlimited work" does not.

The knob is one number checked per build; whether it scopes per statement
or per step when a chain carries two walked inners, and whether a catalog
row count may decline a build, are decisions unrecorded here.

## 8. Cross-core, and the other exclusions

A build is core-local execution state: a statement runs whole on its
session's core (`crosscore.md` CC1), so no other core reads it.

Out of scope, by decision: multi-column join keys (the Cabin's scope
rule, `cabin.md` §2); non-equality joins; spill-to-disk; building for a
`kFilterScan` whose literal already bounds it (it still walks per outer
row, so the same win is forgone — a decision, not an impossibility);
**a step with any conjunct besides the keyed equality that reads a column
not its own** — an earlier step's or an enclosing row's, against a literal
or in any comparison — excluded not by choice but because the map would be
wrong: it buckets the rows passing every
other conjunct once, against the first outer row, and such a conjunct's
verdict changes with the outer row (a correlated `EXISTS` filtering on
`outer.state = 'closed'` beside its join answered only for the first outer
row's state; `BuildKeyOf`, `step_compiler.cpp`);
**any sub-chain compiled through `CompileWhere`** — the build is a SELECT
feature, because a DML statement's own writes between outer rows
invalidate a map its first outer row built (§4's no-write argument is a
SELECT argument); **scalar sub-chains** (§6's conclusiveness needs
`Exists` semantics); and any reuse of a map across statements — that last
one is what the Cabin *is*, and building a second, unauthoritative cache
of the same shape would be two structures answering one question. The
map a Cabin probe's miss falls to (§5a) is that same statement-local map,
and nothing of it is banked into the Cabin: a set is announced before the
walk that fills it (`cabin.md` §6), and the map holds only the rows passing
the step's other conjuncts.

## 9. Validation

`tools/scenario3_library.py`'s `join-no-literal` and `exists-correlated`
phases under `--index-mode none` (no `--cabin`) are the build's cells,
`--verify`'s ordered row-for-row checks the correctness gate; the join
cell's acceptance is a ratio against the walk, never a wall-clock class.
§3 is `parser-v2.md` §5's third sanctioned mechanism; the decisions §7 and
§8 leave unrecorded are recorded nowhere.
