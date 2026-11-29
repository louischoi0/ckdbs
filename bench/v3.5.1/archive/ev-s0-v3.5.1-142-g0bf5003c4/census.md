# EV-S0 census, proof obligations and B1 change surface (read-only)

2026-11-29 11:34 UTC. Read on worktree `plan-cache-exploration-workorder` at
`0bf5003c4` (`v3.5.1-142-g0bf5003c4`). Nothing was built, run or measured;
every figure below is `[source-read]` or an Estimate from the cost model's
own constants, never `[measured]`. The premise probe beside it
(`evprobe.sh`, `evprobe.py`) ran after this census; its figures are in the
order's §9.

Note on the eqbench schema: `create_table` makes every relation's first
column `PRIMARY KEY` (`tools/eqbench/src/scenarios/mod.rs:240-262`), an
`int64`, so every `x.id`-style first column in the scenario drivers is the
Keystone tuple key. No scenario driver creates a unique secondary index, so
the "unique index on the join column" half of EV-Q1 (a) has **no instance**
in the drivers.

---

## (i) Census

Where looked: `tools/eqbench/src/scenarios/{s0..s5,smoke}.rs`; BS corpus:
`scripts/bs/difftest.py`, `scripts/bs/fuzz_seeds.py`, `sim/workload.cpp`,
`sim/view_diff.cpp`, `fuzz/corpus/fuzz_sql/*` (399 files, 28 contain JOIN).
Not looked: `tests/` (EV-R1's harness scope, not the census's), the Python
originals under `tools/*.py`. `s0_stockmarket.rs`, `s4_cabinopt.rs` and
`smoke.rs` hold no join statement (grep for JOIN/EXISTS found none).

### Qualifying (inner reached by its tuple key on the join column, own filter on inner columns)

| # | statement (path:line) | written order: outer -> inner | inner key kind | inner's own filter | cardinalities (defaults) | frequency |
|---|---|---|---|---|---|---|
| Q1 | s2 `customer-statement`: `SELECT s2_cargos.org_id, SUM(s2_freights.cbm) FROM s2_freights JOIN s2_cargos ON s2_freights.cargo_id = s2_cargos.id WHERE s2_cargos.org_id = ? GROUP BY s2_cargos.org_id` (`s2_freight.rs:1032-1036`) | `s2_freights` (HEAP, walked, no filter) -> `s2_cargos` (BTREE) | tuple key `s2_cargos.id` (`s2_freight.rs:652-667`) | `org_id = ?`, unindexed literal equality (only indexes: `s2_freight.rs:724-725`) | cargos 4000, organizations 300, freights <= bookings 3000 (`s2_freight.rs:557-561`); a booking pops a distinct cargo from a pool (`s2_freight.rs:391`, `:924`), so ~13 cargos and ~10 freights an org; EV §0.1's probe: matched=9, build_rows=3000 | phase `customer-statement`: `manifest_customers` 10 x `manifest_passes` 5 = 50 recorded + 10 warm-up (`s2_freight.rs:1021-1060`) |
| Q2 | s2 verify I3: same join, no `GROUP BY`, `SELECT s2_freights.id, ...` (`s2_freight.rs:1068-1072`) | as Q1 | as Q1 | as Q1 | as Q1 | up to `verify` 100 calls (`s2_freight.rs:1131-1134`), untimed verification |
| Q3 | s5 `stock-level`: `SELECT COUNT(DISTINCT s5_stock.s_i_id) FROM s5_order_lines JOIN s5_stock ON s5_stock.s_key = s5_order_lines.ol_s_key WHERE s5_order_lines.ol_key >= ? AND ... <= ? AND s5_stock.s_quantity < ?` (`s5_orderentry.rs:159-163`) | `s5_order_lines` (BTREE, tuple key window) -> `s5_stock` (BTREE) | tuple key `s_key` (`s5_orderentry.rs:15`) | `s_quantity < ?`, one range end | stock = warehouses 2 x items 10,000 = 20,000 (`s5_orderentry.rs:683-685`, load `:341-352`); `s_quantity` uniform [10,100], threshold uniform [10,20] (`s5_orderentry.rs:613`, Rng::range inclusive `mod.rs:351-352`) -> keeps 0-11 %, mean ~5.5 % (~1,100 rows); outer = 20 orders x lines [5,15] (`s5_orderentry.rs:615-618`, `:372`) ~ 200 rows | `stock-level` alone phase `alone` 300 + `warmup` 10 (`s5_orderentry.rs:690-691`, `:757`); 4 % of `mix` (`s5_orderentry.rs:21-22`) |
| Q4 | sim view harness: `... FROM r1 JOIN r2 ON r1.a = r2.k` + `Where(rng, {"r1.a","r2.c","r1.id","r2.d"})` (`sim/view_diff.cpp:157-160`); also `RandomOuter` cases 0/1, `x.k = <view>.a` with a filter over `x.*` (`sim/view_diff.cpp:205-224`) | `r1` -> `r2` (or the view's body -> `r2`) | tuple key `r2.k` (`sim/view_diff.cpp:16-21`) | a drawn conjunct on `r2.c`/`r2.d` (when `Where` draws one; it draws none 1 time in 4, `:72-77`); an `OR` term (`:59-62`) is a bool conjunct and excludes the build (`step_compiler.cpp:2237-2238`) | r1 40 rows, r2 10 rows (`sim/view_diff.cpp:22-23`) | `kQueriesPerView` 8 per view (`:27`); BS nightly, correctness only |
| Q5 | fuzz corpus `d2d8e8e3...`: `SELECT t.id FROM t JOIN u ON t.id = u.id WHERE u.status = 'open'` | `t` -> `u` | would be `u.id` | `u.status = 'open'` | **never compiles**: the fuzz instance creates only `t` and `c` (`fuzz/fuzz_instance.hpp:39-41`), so `u` is refused at bind | n/a |

### Structurally qualifying only in the non-written order (B1 serves the inner step of whichever order the search places, EV-R2)

| # | statement | the order B1 would serve | why it matters |
|---|---|---|---|
| R1 | s3 `join-no-literal`: `SELECT s3_loans.book_id, s3_users.member_code FROM s3_users JOIN s3_loans ON s3_loans.user_id = s3_users.id WHERE s3_users.id BETWEEN 1 AND 16` (`s3_library.rs:279-284`) | `s3_loans` (HEAP, 1000) outer -> `s3_users` (BTREE, 200) inner keyed on its tuple key, own filter `id BETWEEN 1 AND 16` | **B1 moves this cell under the cost model** at the default `indexed=0` (`s3_library.rs:388-389`). Estimate from `join_order.cpp:74-277` with priors 200/1000: today's order (users kRange 16 -> loans built) = 36 + 3000 + 96 = 3,132; the B1 order (loans walked -> users built, own = 200 x 0.3 x 0.3 = 18 since a kScan prices each range end at `kRangeEndSelectivity`, `join_order.cpp:162-163`) = 1000 + 236 + 1090 = 2,326, under 3,132 x (1 - 0.10) = 2,819 (`kStatsSwitchMargin`, `step_compiler.cpp:2939`) -> reorders (confidence: medium; band centres not computed). This is `join-inner-build.md` §9's own validation cell and is **not** in EV-Q4's control list. Frequency: `ops` 200 + `warmup` 20 (`s3_library.rs:392-393`). With `indexed=1` the index probe order prices ~2,016 and stays |
| R2 | s1 `compare-one` (`s1_backtest.rs:717-723`), `r.model_id = ?` with `r.model_id = m.id` | `s1_model_results` -> `s1_models` | not B1: equality propagation (parser-v2.md I12) gives `m.id = ?`, a literal on the inner's tuple key, which the ladder makes `kLookup` (`step_compiler.cpp:3775-3787`) before any join arm; frequency `compare_rounds` 4 x 8 models (`s1_backtest.rs:878-882`) |

### Close, not qualifying

| statement (path:line) | why not |
|---|---|
| s1 cross-section join (`backtest-read`, `backtest-replay`, `qps-cross-join-*`, `join-conn-*`; `s1_backtest.rs:702-709`) | inners `s1_daily_bars`, `s1_symbols` are keyed but carry no filter of their own; the filter `t.session_no = ?` is the outer's. EV-Q4 control |
| s1 `read-join-point` (`s1_backtest.rs:728-734`) | driver `b.id = ?` lookup, inners keyed, no inner filter; and a chain of descents alone is never searched (`step_compiler.cpp:3234-3243`) |
| s1 `read-join-exists` (`s1_backtest.rs:736-741`), s3 `exists-correlated` (`s3_library.rs:286-291`) | sub-chain inner joined on a non-key column (`b.symbol_id`, `loans.user_id`) |
| s1 `compare-all` (`s1_backtest.rs:710-716`) | no filter |
| s3 `join-loan-user` (`s3_library.rs:344-350`) | inner `users` filtered by `users.id = ?` - its own tuple key; propagation makes it `kLookup` (as R2). EV-Q4 control |
| `scripts/bs/difftest.py:171-173`, `:191-193`, `:187-189` | join / LEFT JOIN / EXISTS on `x.a = y.a`, a non-key column; LEFT JOIN is the query layer's |
| `sim/workload.cpp:577-585` | `x.v = y.v`, non-key |
| `scripts/bs/fuzz_seeds.py:56` `t JOIN c USING (id)`; `:31` LEFT JOIN on `c.pid` | no inner filter; non-key and query layer |
| fuzz corpus (other 27 JOIN files) | no inner filter, a literal on the key (`1270ca63...`: `WHERE t.id = 1`, propagated), outer/full joins, or a relation `u`/`v` the fuzz instance does not have |

**Census result.** One timed driver statement is the motivating shape and
B1 would win it (Q1, 50 calls a run); one timed driver statement has the
shape and B1 would lose it badly if taken unpriced (Q3: walk 20,000 stock
rows to replace ~200 descents); one timed statement not in the order's
controls is moved by a priced B1 (R1).

**Correction to the order** (`workorder-ev-filtered-keyed-inner-build.md:164-167`):
§2 cites "scenario 2's `manifest-scan`: `operation_id = ?` freights against
4,000 cargos" as a join where B1 loses. Evidence: `manifest-scan` is
`SELECT * FROM s2_freights WHERE operation_id = ?` (`s2_freight.rs:1030`),
one relation, no join. The B1-loses case in the drivers is Q3 (s5
`stock-level`).

---

## (ii) Proof obligations O-a .. O-f, from the code

### The ladder today

- Section 4 of the compile, per step: `tuple_key`/`index`/`cabin` admitted
  by the pin (`step_compiler.cpp:3722-3728`), `walk = pin.Admits(kScan)`
  (`:3745`).
- **The tuple key arm is first and ends the ladder for the step**: an
  equality of the step's tuple key to a literal is `kLookup`
  (`:3775-3787`), to an earlier step's or an enclosing row's column is
  `kProbe` (`:3792-3797`). Every later arm sits inside
  `if (step.kind == AccessKind::kScan)` (`:3815`), so a keyed inner never
  reaches the filter scan or the build.
- Below it, in order: tuple key set (`:3805-3810`), inclusive tuple key
  range, embedded key arms, literal index, correlated index probe
  (`:3874-3884`), the four Cabin arms with the correlated Cabin probe
  carrying the build as its miss fallback (`:3925-3943`), cover and set
  Cabins, then **`kFilterScan` for an unindexed literal equality**
  (`:3970-3975`, `HasUnindexedEqualityFilter` at `:1133-1144`), and last
  the bare walk with the build annotation (`:3976-3983`).
- `BuildAnnotationOf` (`:2234-2242`) declines: no `inner_build`, `BUILD OFF`,
  any function or bool conjunct, or `HasUnindexedEqualityFilter`; then
  `BuildKeyOf` (`:2195-2223`): exactly one conjunct may read another
  relation and it must be a correlated equality, **not on the tuple key**
  (`IsTupleKey(eq->own)`, `:2211`), same descriptor both sides. The comment
  at `:2186-2193` says that tuple key decline is load-bearing: it is why a
  `SCAN`/`NOT TUPLE_KEY`/`BUILD ON` pin on a keyed join cannot build.
- The VM dispatches `kLookup`/`kProbe` to the point arm before it looks at
  `step.build` (`step_vm.cpp:641-647` vs `:657`), so a build annotation on a
  `kProbe` step would be dead.

### O-a Contract (inner only, emission order, statement lifetime)

- Inner only: the annotation is set only on a step of the chain the ladder
  walks; the outer (step 0) has no correlated equality, so `BuildKeyOf`
  finds no key (comment `step_compiler.cpp:4040-4043`).
- Emission: the first outer row's walk buckets every row passing the
  non-correlated residual, in walk order (`step_vm.cpp:3220-3283`); the
  probe replays a bucket front to back, no sort, no dedup
  (`step_vm.cpp:1432-1527`). A bucket keyed on a tuple key holds at most one
  entry: bucketing runs inside `AcceptTupleAt` after MVCC, so one visible
  version per slot is bucketed, and a tuple key names at most one committed
  row (invariant 11, K1). So per outer row the probe emits the 0 or 1 row
  the descent emits. Holds for B1 as read; a non-unique index (EV-Q1 (b)) is
  outside it.
- Lifetime: `StatementStore::builds` (`step_vm.cpp:235-240`), one map per
  step id per statement.

### O-b Visibility; a miss

- One snapshot a statement in every isolation level (`join-inner-build.md`
  §4, `:97-101`); the probe re-runs `AcceptTupleAt` - MVCC under that
  snapshot and the **full** residual - on every entry
  (`step_vm.cpp:1503-1525`).
- A top-level build publishes only if the walk ended `ok`, unstopped and
  under the cap (`step_vm.cpp:1327-1333`); only a published (`kBuilt`) map
  is probed (`:1307-1312`), so a top-level miss (`bucket.empty()`,
  `:1476-1477`) is conclusive.
- Stopping sub-chain: the prefix form (`WalkPrefixAndProbe`,
  `step_vm.cpp:1373-1428`): replay, conclusive only once `kBuilt`, else
  resume at the key mark (`WalkMark`, `:180-187`; a heap's mark is a place).
  A B1 inner in an `EXISTS` keyed on the inner's tuple key would take this
  path unchanged (`BuiltWalk` routes by `record_through_stops_`,
  `:991-998`).
- Concurrent writes on other cores between build and probe: invisible to
  the snapshot either way; a shifted btree slot is O-f.

### O-c NULL, three-valued logic, foreign conjuncts

- NULL outer value: descent -> `KeyFromOperand` returns `NotFound` for any
  non-`kInt` or negative value (`step_vm.cpp:121-139`), treated as no row
  (`:674-679`); probe -> `MakeValueKey` empty, emits nothing
  (`step_vm.cpp:1471-1474`). Equal.
- Inner side: a tuple key column is never NULL (invariant 5/11); an
  unkeyable row buckets nothing and does not press the cap
  (`step_vm.cpp:3252-3264`).
- Filter at build vs per probe: bucketing evaluates every conjunct but the
  key (`EvaluateAllExceptChecked`, `step_vm.cpp:3222-3226`); the probe
  re-evaluates the whole residual, so three-valued results agree.
- Foreign conjuncts: `BuildKeyOf` declines a second conjunct reading
  another relation (`step_compiler.cpp:2205-2213`); bool/function conjuncts
  decline (`:2237-2238`) - so an `OR` filter on the inner's own columns
  also declines (stricter than O-c needs; safe).
- **Gap to state**: the descent accepts an outer value of any integer type
  (`KeyFromOperand`), while the map keys by `MakeValueKey` and `BuildKeyOf`
  requires `SameDescriptor` (`:2212`). Kept, B1 declines (never miscomputes)
  a cross-width join the descent serves. Lifted without a normaliser it
  would be `[quiet-wrong]` exposure (unverified whether `MakeValueKey`
  normalises int widths; check `stats::MakeValueKey`).

### O-d Read scheduling, yields, row-touch budget

- Budget: `max_rows_touched`, default 100,000,000 (`parser-v2.md:236`,
  `include/kds/exec/budget.hpp:60`), charged once per decoded tuple in
  `AcceptTupleAt` (`step_vm.cpp:3199-3205`, `Budget::ChargeRow`
  `budget.hpp:113-117`), refusal text `src/exec/budget.cpp:7-16`. B1 charges
  the whole inner once (every row decoded, filter or not) plus each probed
  entry; the descent charges ~1 per outer row. Q1: ~4,000 + 3,000 + ~10 vs
  ~6,000; Q3: ~20,000 + ~200 + matches vs ~400. No driver comes near 1e8.
  No compile-time budget check exists today; §2's "declined at compile"
  rule would be new code reading the prior.
- Yields: `sched.md:43` - "a join's inner walk under one outer page ... do
  not yield; `exec::Budget` bounds them". B1 turns a 1-leaf descent into a
  whole-relation walk that does not yield, inside the first outer row (Q3:
  20,000 rows on one turn). Whether a nested walk's page miss goes to the
  page reader threads (`page.md` §12: "a top-level `SELECT`'s descent and a
  `SELECT`'s walk awaited on a reactor") is unverified; check
  `RunWalkStep`'s fetch path.
- First read time (`join-inner-build.md` §3 fact 2) is unchanged: the inner
  is first read when the first outer row reaches it.

### O-e Plans: `fixed`, `BUILD ON|OFF`, `ACCESS ... TUPLE_KEY`

- A captured order is compiled through the full ladder at every compile
  (`run_captured`, `step_compiler.cpp:3285-3296`); what is captured is an
  order and nothing else (`include/kds/exec/captured_plans.hpp:23-28`,
  `CapturedOrder` `:101-103`), and **the captured lookup runs before the
  statistics are pinned - "a captured shape's compile reads no fact"**
  (`step_compiler.cpp:3253-3257`, plan-stats.md PS9). Consequence: if B1's
  choice is made by price inside the ladder, a captured compile has no
  price to make it with. EV-Q2 (a) as written ("a captured shape whose
  captured order already has a filtered keyed inner takes B1 at its next
  compile") holds only if B1 is a shape rule; if it is price-chosen, the
  capture must also carry the arm (a `CapturedOrder`/`sys.plans` row format
  change, superblock 37) or B1 runs under `planned` only (EV-Q2 (b)).
- Capture key is fetch id + every relation oid (`step_compiler.cpp:3129-3139`,
  `captured_plans.hpp:70-73`); the eqbench drivers drop and recreate their
  relations each run (`s2_freight.rs:165-166`, `s3_library.rs:412`), so a
  fresh run's shape is captured anew from a search - no `DROP PLAN` is
  needed for the S0/close cells (it is for a long-lived instance).
- `BUILD ON`: `ArmPin::Admits` admits only `kScan` under it
  (`admin_plans.hpp:136-140`), so the tuple key arm is skipped and the step
  reaches the walk ranks; today the filter scan rank or `BuildKeyOf`'s
  tuple key decline refuses the pin `Unsupported`
  (`step_compiler.cpp:4047-4051`). B1 lifting the tuple key decline makes
  `BUILD ON` on a keyed inner **met** where it was refused - an existing
  plan that was declined would start applying. `BUILD OFF` is checked in
  `BuildAnnotationOf` (`:2237`) and keeps its meaning if B1 goes through
  that function.
- `ACCESS <r> TUPLE_KEY`: `walk = false` (`:3745`); if B1 is gated on
  `walk`, the descent stays, and the class check (`:4031-4039`,
  `ArmClassOf` `admin_plans.hpp:155-167`: `kScan` is class `SCAN`) would
  otherwise refuse a B1 `kScan` step under a `TUPLE_KEY` pin.
  `SCAN` / `NOT TUPLE_KEY` pins: today a keyed join under them walks per
  outer row (the `:2186-2193` comment); with B1 they would build.
- Plan DDL refuses `BUILD ON` beside a keyed pin (`plan_ddl.cpp:414-420`);
  unchanged.

### O-f Location hints

- Btree entry: `VerifyTupleAt` (Keystone id at the slot vs the bucketed
  key), miss -> `exec::LocateRow` by tuple key (`step_vm.cpp:1503-1525`);
  heap: same, `LocateRow` through the Keystone index
  (`join-inner-build.md:37-45`). B1 keys the map on the tuple key itself,
  so the bucketed key and the verification key coincide. Holds as read.

### Where the planner prices a build

- Constants: `kAssumedRelationRows` 100,000, `kDescentCost` 20,
  `kEqualitySelectivity` 0.01 / `kRangeEndSelectivity` 0.3 /
  `kOtherSelectivity` 0.5, `kBuildInsertCost` 2, `kBuildProbeCost` 1
  (`include/kds/exec/join_order.hpp:43-59`); `kBuildCapMargin` 4
  (`:185-188`).
- `Estimate` (`src/exec/join_order.cpp:74-277`): `kLookup`/`kProbe` cost
  `set_values x 20` per execution (`:243-246`); `kScan`/`kFilterScan` with
  `step.build`, not declined by the posterior, and `own <= join_build_max_rows
  / (informed ? 4 : 1)` -> `once = relation_rows + own x 2`, `per_execution
  = 1 + matches` (`:257-273`); else a per-row walk. The quarter rule is
  `:263-264`.
- The search compiles every order through the ladder and prices the chain
  (`step_compiler.cpp:3384-3430`); an order must beat the written order by
  10 % when informed (`:2936-2939`, `:3340-3341`).

---

## (iii) What a minimal B1 changes

Decision points and functions:

1. **Tuple key arm** (`step_compiler.cpp:3747-3798`): a `kProbe` on an inner
   step carrying an own-column filter must be able to become `kScan` +
   `build` (the VM ignores `build` on `kProbe`, `step_vm.cpp:641-657`).
   Gate on `walk` (`:3745`) so `TUPLE_KEY` pins keep the descent.
2. **`BuildKeyOf`** (`:2195-2223`): admit `IsTupleKey(eq->own)` for B1 only
   (`:2211`), which changes the `SCAN`/`NOT TUPLE_KEY`/`BUILD ON` behaviour
   the `:2186-2193` comment calls load-bearing (O-e). Keep `SameDescriptor`.
3. **`BuildAnnotationOf`** (`:2234-2242`): lift the
   `HasUnindexedEqualityFilter` decline for a keyed inner - Q1's filter
   (`org_id = ?`) is exactly that shape. Keep the bool/function declines.
4. **Unique index** (EV-Q1 (a)'s second half): the correlated index probe
   arm (`:3874-3884`) would need the same downgrade; no driver statement
   exercises it (census), so it is untestable by the drivers.
5. **Who chooses descent vs B1** - the real decision:
   - (a) a shape rule in the ladder (step 1-3 alone): the ladder stays
     `f(shape, catalog)`, the existing `kScan`+`build` branch prices it, and
     the search can only accept or reject whole orders. But every order
     that places a filtered keyed inner inside then takes B1 - including
     the written order of an unsearched block, a captured order (priced
     never, PS9), `join_order = written`, and an admin plan's order - so Q3
     (s5 `stock-level`) takes a 20,000-row walk in place of ~200 descents
     wherever it is not searched away. And the written order is the
     search's baseline (`step_compiler.cpp:3340`), so Q3's written chain
     itself becomes the B1 chain.
   - (b) a price rule: `compile_order` (`step_compiler.cpp:3093-3118`)
     compiles each eligible step both ways and `EstimateChain` picks - up to
     2^k chains per order for k eligible steps, against CB's measured
     15 us for six orders (`:3236-3239`); the ladder is no longer
     `f(shape, catalog)` (parser-v2.md:151, :162); a captured compile, which
     pins no statistic (`:3253-3257`), needs the arm in the capture
     (`captured_plans.hpp:23-28`, `sys.plans`, superblock 37) or defaults to
     the descent.
6. **Compile-time `max_rows_touched` decline** (EV §2, O-d): new; reads the
   prior from `CostInputs::written_rows`, only available on a searched
   compile.
7. **Not to change**: `WalkAndBuild`/`WalkPrefixAndProbe`/`ProbeBuild`
   (`step_vm.cpp:1300-1527`), `BuildIsArmable` (`:1281-1288`; it declines a
   step with `range`, so B1 on a tuple-key-filtered inner such as R1 walks
   the whole inner, not its key window).
8. **Side effects to check**: a `kProbe` is trail-replayable and a
   `kScan`+build is not (`step_chain.hpp:176-178`, `:891-894`), so an
   opted Waystone shape whose inner was a probe loses replay (advisory,
   invariant 8; the waystone contract suite compares configurations);
   EU's kept chain is for chains of descents alone (`kept_chain.cpp`; B1
   does not touch such a chain if gated on a non-descent driver - not
   verified line by line).

**Can the cost model price "keyed inner built" with no new statistics?**
Yes, if the ladder emits `kScan` + `build` for the step: the existing branch
(`join_order.cpp:257-273`) reads the relation prior, the literal
selectivity constants, `key_join` (`:128-129`, `:217`: at most one match a
row) and the quarter cap; nothing else is read. Estimate for Q1 with priors
freights 3,000 / cargos 4,000: captured order (cargos filter scan 4,000,
own 40 -> freights built: 3,000 + 6,000, 40 x 1.75) = 13,070; B1 order
(freights 3,000 -> cargos built: 4,000 + 80, 3,000 x 1.01) = 10,110, 23 %
under, past the 10 % margin -> the search would take it (confidence:
medium). Q3: descent 200 x 20 = 4,000 vs B1 20,000 + 6,000 x 2 + 200 x ~1
= 32,200 -> descent kept if priced. What it **cannot** do is price B1 on a
compile that pins no statistics (captured, `written`, unsearched blocks):
there the choice must be a default.

---

## (iv) Spec text B1 contradicts (quoted)

- `join-inner-build.md:25-27` (§2): "When a join's inner step would be a
  **walked join** — a `kScan` whose residual binds an own column by
  equality to an earlier step's or an enclosing chain's column, with no
  index and no Cabin to serve it". B1's step has a tuple key to serve it.
- `join-inner-build.md:53-57` (§2): "the annotation is the compile's again
  at every compile given that order, so the build side of a captured shape
  moves only with the catalog or `join_build_max_rows`, never with the
  statistics." (contradicted by a price-chosen B1, option 5(b))
- `join-inner-build.md:115-119` (§5): "The build is the **last arm of the
  structure ladder**, tried only when the tuple key arms, both index arms,
  and both Cabin arms declined — i.e. for exactly the walked-join shape.
  ... No statistics, no cardinality estimate choose the annotation".
- `join-inner-build.md:127-128` (§5): "The crossover a planner needs
  statistics to find is dissolved rather than estimated". B1's crossover is
  not dissolved (EV B3; Q3 is the instance).
- `join-inner-build.md:290-292` (§8): "building for a `kFilterScan` whose
  literal already bounds it (it still walks per outer row, so the same win
  is forgone — a decision, not an impossibility)". Note: Q1's inner in the
  B1 order is not a `kFilterScan` (it is `kProbe`); the code's decline that
  B1 must lift is `HasUnindexedEqualityFilter` in `BuildAnnotationOf`
  (`step_compiler.cpp:2238`), which the spec names only by the kind.
- `join-inner-build.md:14-15` (§1): "A join on a column with **no index
  and no Cabin** walks the inner relation once per outer row" - the gap the
  build is scoped to; B1 is outside it.
- `parser-v2.md:188`: "When a join's inner step would walk per outer row —
  no index, no Cabin, no literal to propagate —".
- `parser-v2.md:149` (CX-S5 in I12): "so a join entered by the inner
  relation's tuple key, the first step and a step with an unindexed literal
  equality cannot meet it" (`BUILD ON`).
- `parser-v2.md:142` (I12): "each step's access arm is `f(shape, catalog)`
  again at every compile ... and the compile pins no statistic"; `:151`:
  "the access ladder stays `f(shape, catalog)` given each step's
  predecessors"; `:162`: "**Still `f(shape, catalog)`.** First-seen order
  everywhere, no data consulted" (all three contradicted by 5(b) only).
- Code comments that state the same contract: `captured_plans.hpp:23-28`
  ("Each step's access arm and build annotation are the compile's again at
  every compile"), `step_compiler.cpp:1145-1150` (index selection: "No
  statistics, no cardinality estimate ... chooses an index" - relevant to
  the unique index half), `step_compiler.cpp:2186-2193` (the tuple key
  decline is load-bearing).
- Not contradicted: `join-inner-build.md` §3's three facts (`:72-89`) and
  hard rules (`:91-93`), §4, §6, §7 - B1 builds the inner, keeps walk
  order, dies with the statement, feeds no Waystone.

## Unverified, and how to check

- Whether `stats::MakeValueKey` normalises integer widths (read it) - O-c.
- Whether a nested inner walk's page miss leaves the reactor (read
  `RunWalkStep`'s leaf fetch) - O-d.
- The band centres behind the R1/Q1/Q3 estimates (`stats::BandCentre`) and
  the real priors (S0's `ANALYZE` on the loaded scenarios).
- EU kept-chain eligibility against a B1 chain (`src/exec/kept_chain.cpp`).
