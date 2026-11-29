2026-11-29 09:01 UTC

# EU-S0 census: what a kept compiled chain would have to key on or re-check

Read-only census in the worktree `plan-cache-exploration-workorder` at `fe3cc190f`. No file of the repo was edited; nothing was built or run. Every `path:line` is at `fe3cc190f`. Marks: **(K)** must be a cache key, **(R)** cheap re-check per execution, **(U)** unclear. "SC" = `src/exec/step_compiler.cpp`, "CD" = `src/server/command_dispatcher.cpp`, "CAT" = `src/catalog/catalog.cpp`.

## 0. Contradictions with the work order (reported before the census)

1. **Correction: A2's example (a `REPEATABLE READ` view compiling the pre-`ADD COLUMN` schema) is false.** Evidence: the schema, indexes and Cabins a compile reads come from `Catalog::InitTableAccess(oid)` (CAT:2843), which takes no view. It serves the per-core memo or `ScanSchemaFromColumns`, and that function scans `sys.columns` with a null view (CAT:2787). `docs/spec/alter.md:360` says "Readers are not isolated" for ADD/DROP COLUMN. The `ReadView` reaches only name resolution: relation names (`ResolveRelation`→`FindTableOidByName`, CAT:2374-2398, CAT:1717-1738), namespaces (CAT:2384) and views (`view_absorb.cpp:174`). The column set is always the latest rows, undecided ones included. A2's real hazard is narrower. A chain filled under a **minted** view binds names as that view sees them. A view is minted only while some DDL is open (`ViewFor`, CD:10362; inside an explicit transaction it is the transaction's own view, CD:10377-10379). `ResolveNames` re-runs the compile under a minted view when `DdlGeneration` moves (`include/kds/server/command_dispatcher.hpp:1456-1470`).
2. **`IndexProbe::root_page_id` is written and never read on an execute path.** Q-g / A3 treat it as a hazard. It is written at SC:1362, and a grep of `src/` and `include/` finds no reader of `step.index->root_page_id`. The VM gets the root from the live `TableAccess`: it re-binds every step's `TableAccess` by `rel_oid` at each run (`src/exec/step_vm.cpp:313`), and `LiveIndexOf` matches by `index_oid` and checks `entry_width` (step_vm.cpp:1927-1940). Every seek uses `ix->root_page_id` of that live ref (step_vm.cpp:1684, 1996, 2100). A dropped or reshaped index makes `LiveIndexOf` return null, and the step walks (step_vm.cpp:1564-1565).
3. **The CX-S6 §8 cores=2 slowdown is not specific to the compile** (see §(i)). The whole statement scales the same way, and so does the parse-side `front`, which touches no shared structure.

## Q-a. Inputs of `exec::Compile` for a client SELECT

The signature is `Compile(catalog, stmt, view, declare, context, plan)` (`include/kds/exec/step_compiler.hpp:98-102`). The one client call site is CD:11683. The others are not a client SELECT's: CD:17283/17312 (`WAYSTONE OFF/ON` example), CD:17804 (`CREATE PLAN`), CD:18096 (`ADVISE PLAN`), CD:8405/12795/12805/12971/13491 (subquery and view checks, the query-layer probe, `CREATE VIEW` deps).

### Parameters

| input | where read | mark | note |
|---|---|---|---|
| `stmt` (AST, with bound literals) | throughout; FOR UPDATE refused SC:2625 | **K** (shape) + rebind (values) | values are §Q-b; `stmt.views_settled` set by the dispatcher's pre-absorb, CD:11628-11641 |
| `view` (ReadView*) | `ResolveRelation(..., view)` SC:3028-3031; `AbsorbViews` SC:3007 (skipped on the client path, views_settled); `may_capture = view == nullptr` SC:3268; memo off under a view SC:3358 | **K** as "null only": fill and serve only with `view == nullptr` | see §0.1. A minted view also gates the capture and the memo |
| `declare` (PositionSink*) | SC:3042-3050 (views, then the relation, between name and schema); nested via `LowerSubquery`→`CompileBlock` SC:2554 | **R**: must be re-run every execution (Q-c) | also fills `run->binding` (`include/kds/server/read_borrow.hpp:99`), which Waystone's opt-in lookup reads (CD:11792) |
| `context` (StatementContext) | copied into the Scope SC:3000; `default_namespace` SC:3008/3023, SC:3046-3049; `now_us` copied into every `FunctionPredicate` (SC:319, field `include/kds/exec/step_chain.hpp:494`) | `default_namespace`: **K**; `now_us`: **rebind** | made by `StatementContextFor` (CD:113-117): wall clock and session namespace. `NOW()` is evaluated from `pred.context.now_us` at run (`src/exec/functions.cpp:46-47`) |
| `plan` (PlanOptions*) | null unless `search \|\| admin_plans_->any()` (CD:11683-11684); null → `CompileBound` directly, SC:3086-3089 | **K** (null vs non-null, by join_order and admin any()) | fields below |

### `PlanOptions` fields (`include/kds/exec/join_order.hpp:94-144`; filled CD:11642-11681)

| field | read at | mark |
|---|---|---|
| `admin` (AdminPlans*) | `any_single()` SC:3083-3085, `any()`+`Find` SC:3172-3173, `CountServed` SC:3174, `CountDeclined` SC:3200 | **K**: an admin-plans version (none exists, see Q-d) or the `Find` result. Counters must be bumped on reuse or the `sys.meta` counts change |
| `search` (= join_order != written) | SC:3209, SC:3226 | **K** (`join_order`) |
| `captured` (fixed only) | SC:3267-3314, `Capture` SC:3467 | **K**: the `Find` result. No version counter exists. `CountServed/Declined/...` SC:3286, 3294, 3303, 3311, 3462, 3475 |
| `memo` (planned only) | SC:3358-3386, `Store` SC:3447 | **K** (planned): the memo key already holds generation, catalog word, catalog_version, both caps, arg_hash (SC:3363-3370) |
| `statistics` (PlanStatsSource*) | `Pin()` SC:3319-3320, after the descent skip and the captured hit; `every_prior` SC:3330-3337 decides capture | **K** under `planned` (generation, `snapshot->generation()`). Under `fixed`, only until the capture. A captured hit reads none (SC:3255-3257) |
| `statement` (text) | `Choose(statement, arguments)` SC:3175; `Capture(..., statement)` SC:3467 | **K** via arguments (variant). Text only for capture |
| `arguments` | `Choose` SC:3175 → `PlanRuleHolds` (`src/exec/admin_plans.cpp:50-57`); kept parse's (CD:11660-11663) | **K**: the chosen variant (per binding, CX:518) |
| `join_build_max_rows` | memo key SC:3369; cost `src/exec/join_order.cpp:263` | **K** where a search runs; not read on a captured/admin path. The run-time cap is the VM's |
| `sort_max_rows` | `AddedSortCannotRefuse` SC:3190-3191, SC:3291, SC:3517; cost join_order.cpp:290-344 | **K** (decides admin/captured decline) |
| `fetch_id` | shape key SC:3130-3140, single plan SC:3084 | **K** (identity of the shape) |
| `arg_hash`, `literals_known` | memo only, SC:3358-3365 | **K** under planned |
| `advise_against`, `advise_pins` | SC:3502-3521 (ADVISE only) | n/a (not on the client path) |

### Global, instance, core, session and catalog state read by the compile or its callees

| state | where | mark |
|---|---|---|
| per-core catalog memo / `TableAccess` (schema, layout, `embedded_key`, `key_form`, `heap()`, `indexes` with `building`, `unique`, `entry_width`/`key_width`, Cabin refs) | `InitTableAccess` SC:3051 → CAT:2843-3080 (index flags CAT:3041-3043 region, `ref.building` from `kIndexFlagBuilding`) | **K**: the schema word (`cache_built_at`) with the `IS` taken first (Q-c) |
| relation name → oid | `ResolveRelation` SC:3028; memo hit only when `view == nullptr` (CAT:1726-1738) | **K** (schema word + namespace + null view) |
| `CheckViewReads` (a body binds only its creation-time relations) | SC:3035 | **K** (schema word) |
| `catalog.AnyView()` | SC:3004; CD:11628; instance word (CAT:4124-4140) | **R** (one acquire load) |
| view bodies | `AbsorbViews` CD:11631-11632, `view_absorb.cpp:174` | **K** (schema word: create/drop view bump, CAT:4247, CAT:4283) |
| Cabin servability at compile = `sys.cabins.status == active` | `IsCabinServing` (`include/kds/catalog/rows.hpp:1013-1015`), filtered at CAT:~2945; `CabinGate::On` SC:1739-1745 (controller-made Cabins excluded unless pinned) | **K** (schema word: create/drop bump CAT:3849, CAT:3879). An unservable or empty set is a run-time miss→walk in the VM (step_vm.cpp:912-924, 1041-1052): result-safe |
| expression/predicate Cabin `F` | `ExprCabinProbeOf` SC:1973-1990, `PredicateCabinProbeOf` SC:2005-2046, `CoverCabinProbeOf` SC:2055-2094 | **K** (schema word); `f` is a `shared_ptr` kept alive by the chain (step_chain.hpp:287) |
| index `building` flag | skipped at SC:1538, SC:1684, SC:1857; `IndexOn` (`include/kds/catalog/schema.hpp:656-661`) | **K** (schema word: "sys.indexes ready" bump CAT:4769) |
| hashed-key form | SC:3880-3890 | **K** (fixed at CREATE TABLE) |
| admin-plans `enabled_` count | `any()` / `any_single()` (`include/kds/exec/admin_plans.hpp:213-217`) | **K**, or **R** if a version word is added. No version exists today |
| captured table | `CapturedPlans::Find` (`src/exec/captured_plans.cpp:38-44`, partition latch) | **K**/**R**: no version word; capture is first-install-wins, never replaced except `DROP PLAN`/erase |
| `join_order` | `join_order()` relaxed load (`include/kds/server/command_dispatcher.hpp:2235-2237`), read once a statement at CD:11615 | **K** |
| statistics generation | `PlanStats::generation()` acquire (`include/kds/stats/plan_stats.hpp:164`); a per-core `PlanStatsSource` caches the last pinned snapshot and may lag the generation (`src/stats/plan_stats.cpp:991-1006`) | **K** under planned (the snapshot's own generation, not the word's) |
| `catalog_version()` (per-core) | memo key SC:3368 | **K** under planned (already in the memo key) |
| wall clock | `StatementContextNow` (`src/exec/functions.cpp:101-111`) via CD:113-117; SC:3000 fallback | **rebind** per execution |
| session default namespace (`USE`) | CD:116, `Session::set_default_namespace` CD:15934 | **K** |
| session priority | not read by `exec::Compile` (grep: no hit in SC, view_absorb, join_order) | not an input |
| Waystone opt-in | read **after** the compile from `run->binding` (CD:11786-11798) | not a compile input, but needs the declarations re-run (Q-c) |
| `FunctionEntry` table | `FindFunction` SC:278 | static; not an input |
| fingerprint version | `plan_catalog.cpp:713`, 766-768 | static per binary |
| `PlannableBlock` / `WhyUnplanned` (joins, `*`, subquery predicate) | SC:2960-2967, SC:3082-3089 | AST-only, part of the shape **K** |

## Q-b. Places where a bound literal's value (not its type) becomes chain structure

Values reach the compile as real `AstValue`s: a kept parse fills its holes before the compile (`src/parser/kept_parse.cpp:~150-158`), and a NULL bind is not kept (`docs/spec/protocol.md:84`).

1. **Coercion refusal**: `CoerceLiteralToColumn` can refuse a value (out of range, too long) at SC:258 and SC:376 → a refusal for one binding and a chain for another. The rebind must coerce again and refuse at the same byte.
2. **Tuple-key lookup vs. scan**: `TupleKeyBound` drops non-int, wrapped and negative values (SC:967-977). `id = 5` gives `kLookup` (SC:3775-3788); `id = -1` leaves a scan → a different `kind` and `klass` (SC:4224-4226).
3. **Tuple-key range**: `TupleKeyRangeOf` (SC:1071-1116): `< 0` → nullopt (SC:1089); inverted `low > high` → nullopt, a plain scan (SC:1114); a strict end gives `strict` and `open`, which decide rank (SC:3825-3826, SC:3992-4007); `> v` is folded to `v + 1`.
4. **Key set (IN on tuple key)**: `TupleKeySetOf` (SC:1012-1035) drops NULL and negative items, sorts and dedupes them; an empty set → no set, a walk. The item count and order are structure.
5. **List conjunct cap**: `ListConjunctOn` (SC:985-1003) requires `children.size() <= 1 << kKeySetLeafBits`. This is a count, fixed by the parse, so it is AST shape.
6. **Index choice and bounds**: `IndexChoiceOver` (SC:1396-1517). An equality value that does not encode makes that index decline → another index or arm (SC:1463-1472). A NULL list item is skipped (SC:1487). Encoded list items are sorted and deduped, and the item count becomes structure (SC:1496-1514). Empty → decline (SC:1494). `probe.low/high` bytes are the encoded values (rebindable bytes).
7. **Correlated index probe**: a literal prefix column that does not encode ends the prefix early (SC:1874-1878) → `eq_prefix` differs. `LiteralIndexChoiceOf` compares that prefix against the literal choice (SC:2168-2170).
8. **Embedded primary key**: `EmbeddedKeyWindowOnStep` (SC:1271-1290). A value that does not encode → nullopt; `lo == hi` → `kLookup` with the encoded id literal (SC:3851-3857), otherwise `kRange` (SC:3858-3860). The equality-vs-range kind depends on values.
9. **Hashed key home**: `HashedKeyHomeOf` (SC:3886-3889) → `IndexProbe::home` from the literal values. `HashedKeyHome` returns 0 for NULL, param, or a coercion/encode failure (`src/exec/hashed_key.cpp:46-75`).
10. **Cabin probes**: `CabinProbeOf` copies the literal into `probe.value` (SC:1927). `CabinSetOf` drops NULL, dedupes by `MakeCabinKey`, and an unkeyable value declines the set (SC:1792-1803). `PredicateCabinProbeOf` matches a predicate Cabin by the **text including the literal** (SC:2014-2018, SC:2039-2043): the value decides whether the arm exists at all. `CoverCabinProbeOf` (the DATE() fold) folds the int bounds, declines when `low > high` (SC:2084), and computes `cover(first, last)` from the values (SC:2087-2090).
11. **Equality propagation**: `PropagateEqualities` copies literal conjuncts across a join class (SC:943-957). Only kind and descriptor are checked, so this is shape-only, but the derived conjuncts carry the values (rebind must reach them).
12. **`SteersAccess` / bounds**: AST-kind only (SC:1209-1243). Not value-dependent.
13. **Variant `ARG(k)`**: `Choose(statement, arguments)` (SC:3175; `admin_plans.cpp:50-57`) → a different order and pins per binding.
14. **`NOW()`**: not folded; `now_us` is copied into each `FunctionPredicate` (SC:319) and evaluated at run (`functions.cpp:46-47`). It must be rebound per execution. A D2 class follows (SC:541-554).
15. **`DATE(ts)` comparisons**: the literal is coerced to the result type (SC:372-379). It is not folded except through Cover (item 10).
16. **LIMIT / OFFSET**: `chain.limit/offset` are copied (SC:4212-4213). `has_value` decides `DriverOrderOf` (SC:1595) and the reverse walk (SC:4193). The values decide `AddedSortCannotRefuse` → an admin/captured decline (SC:3190, SC:3291) and the search's cost (`join_order.cpp:282-338`). **LIMIT and OFFSET accept only an integer literal, never `?`** (`ParsePaginationCount`, `src/parser/parser.cpp` after :3202). So for a prepared statement they are part of the fixed text, not a bound value.
17. **Memo**: the `arg_hash` key (SC:3365) is value-dependent, under planned only.

## Q-c. What a chain carries, and where the `IS` is declared

- **Catalog-derived values in the chain**: `Step::rel_oid` (SC:3538), `rel_name` (display, SC:3543); `IndexProbe{index_oid, root_page_id (unused at run, §0.2), key_width, entry_width, key_cols, covered_cols, low/high}` (SC:1359-1371); `CabinProbe::cabin_id` and `shared_ptr f` (SC:1754-1760, SC:1945-1953); `filter_columns`/`read_columns` masks from the schema's column count (SC:3696-3699, SC:4243-4247); projection types/mods and `*` headings from the schema (SC:2596-2616 area, output SC:4107-4113); `BuildKey::col_pos` (SC:2215-2218); `key_form`-derived `home`. The chain holds **no `TableAccess*`**: the Scope does (SC:3053), and the VM re-binds by oid (step_vm.cpp:313) and checks `StillOwned` (step_vm.cpp:314, 329).
- **Per-compile diagnostics in the chain**: `plan_note` (source, plan name, variant, declined reason, generation, estimated rows, ratios; SC:3215-3219, SC:3488-3522), `planned`/`planned_relations` (SC:3244-3251). Reused, they misreport ANALYZE and `statement_plan_source_` (CD:11744-11749).
- **Per-execution state is not in the chain**: the trail collector, replay, sorter and stats live in `run->scratch()` (CD:11836-11856, CD:11864); the build map, cursors and frames are the VM's. Nothing per-execution found in `StepChain` (`include/kds/exec/step_chain.hpp:1069-1178`) except `FunctionPredicate::context.now_us`.
- **The `IS` borrow**: declared inside the compile at SC:3042-3050, after `ResolveRelation` (SC:3028) and before `InitTableAccess` (SC:3051); views first (SC:3043-3045). `ReadBorrow::Position` = `binding_->Declare` plus a non-blocking `TryAcquire(IS)` (`read_borrow.hpp:98-114`). The borrow object is made before the compile (CD:11611-11612). A kept chain needs a declaration path that takes the `IS` on every relation and view oid, and rebuilds `run->binding`, **before** it reads the schema word or the kept state.
- **Side effects inside the compile that a reuse skips**: the admin/captured `Count*` counters (SC:3174, 3200, 3286, 3294, 3303, 3311, 3462, 3475); `Capture` (SC:3467); `memo->Store` (SC:3447); `NoteStatementCompiled` (CD:11741).

## Q-d. Invalidating events and whether each moves the schema word

The word is the instance's `schema_word` (`include/kds/catalog/instance_words.hpp:37`). `BumpVersion` = `++catalog_version_`, memo drop, `BumpWord` (CAT:1115-1128, fetch_add CAT:1133). `Revalidate` drops the memo at a boundary (CAT:1146-1153).

| event | moves the word? | cite |
|---|---|---|
| CREATE TABLE / sys.objects, sys.tables, sys.columns insert | yes | CAT:1299, 1445, 1466 |
| a catalog-writing transaction's decide | yes (twice: the catalog and the txn manager) | CAT:1160; `src/txn/manager.cpp:287-289` |
| RENAME TABLE / COLUMN | yes | CAT:1965, 2068 |
| ALTER ADD / DROP COLUMN, PURGE DROPPED COLUMNS | yes | CAT:2193, 2263, 2311 |
| DROP TABLE / DROP NAMESPACE | yes | CAT:2739, 2566 |
| CREATE / DROP VIEW | yes | CAT:4247, 4283 |
| CREATE INDEX row, building→ready flip, DROP INDEX | yes | CAT:4745, 4769, 4839 |
| a root move (`AdoptRoot`) | yes (`BumpWord` alone, the memo patched in place) | CAT:3209-3231 |
| Cabin create / drop (user or controller) | yes | CAT:3849, 3879 |
| FK create | yes | CAT:4032 |
| Transition create / drop | yes | `src/exec/transition.cpp:440, 454` |
| Waystone opt-in / off | yes | CAT:3563, 3574 |
| **sys.plans write** (capture, CREATE/ALTER/DROP PLAN) | **no**: no `BumpVersion` in `src/exec/plan_*.cpp`, `captured_plans.cpp`, `admin_plans.cpp`; only `AllocateRowId` (`plan_catalog.cpp:542, 837, 856`), which does not bump (`include/kds/catalog/catalog.hpp:262-264`). `AdminPlans` keeps `enabled_`/`plans_` counts only (`admin_plans.cpp:84-101`) | needs a new word |
| **statistics publish** | **no**: a separate generation (`plan_stats.hpp:164`) | key it (planned) |
| **SET JOIN_ORDER** | **no**: a relaxed store (`command_dispatcher.hpp:2232-2234`) | key it |
| **USE** | **no**: a session field (CD:15934) | key it |
| **RESET SESSION** | **no**; it resets the namespace, isolation, durability and priority (`include/kds/server/session.hpp:179-184`) and clears every statement and portal (`src/server/kwp_session.cpp:934-938`) | a per-statement cache dies with the statement |
| `sort_max_rows` / `join_build_max_rows` change | no word; dispatcher members (CD:11643-11644) | key them |

## Q-e (i-extra). Why compile per call costs 1.5-1.8x more at cores=2 (hypotheses only)

Source: `bench/v3.4.12/results-cx-s6-compile-share-v3.4.12-112-g9712f5f0.md` §8, one connection, server `taskset -c 2` vs `-c 2,3` on the 8-CPU Xeon VM.

- **H0 (strongest; not compile-specific).** The ratio cores=2/cores=1 for server `total_us` per call is 1.49-1.64x (11.83/7.37, 83.26/51.86, 123.70/82.95, 95.55/62.70, 21.96/13.40, 20.27/12.68). The ratio for `front` (lex, fingerprint, parse, borrow, resolution; no shared structure for lex/parse) is 1.44-1.68x. The spike is 1.51-1.89x. A slowdown spread over pure-CPU phases points at the host (vCPUs 2,3 possibly SMT siblings or sharing a physical core; the second reactor's idle wake/block cycle; frequency), not at the engine's shared state. Unverified. Method: re-run pinned to two non-sibling CPUs (`lscpu -e`), and with the second reactor's CPU isolated.
- **H1: latches armed only above one core.** `Latch` is null at `cores = 1` for the lock table's partitions, the read-view window, the Cabin store and the assertion registry (`include/kds/base/latch.hpp:19-24`; the lock table, `include/kds/txn/lock_table.hpp:93`, 594-598, 880). The compile's `declare` → `ReadBorrow::Position` → `LockTable::TryAcquire(IS)` takes the partition mutex once per relation **inside the timed compile** (`read_borrow.hpp:112-113`; `src/txn/lock_table.cpp:142-172`). The cells' per-call relation count (1-3) matches the absolute delta (0.7-4 µs) only loosely.
- **H2: instance-wide shared atomics written per compile.** `CapturedPlans::CountServed` fetch_add (`include/kds/exec/captured_plans.hpp:187`, called SC:3286) for cells 2-3. `AdminPlans::CountServed/CountDeclined` (`admin_plans.hpp:280-281`, SC:3174, 3200) for cells 4-5. With one session these lines are written by one core only, so no ping-pong. The partition latch of `CapturedPlans::Find` / `AdminPlans::Find` (`captured_plans.cpp:40`, `admin_plans.cpp:65`) is constructed at any core count (unlike H1's), so it does not differ by cores. Weak.
- **H3: shared read words.** Every head and compile reads the schema word (`catalog.hpp:306-319`), `AnyView` (CAT:4126), admin `enabled_` (`admin_plans.hpp:213`), `join_order_` (`command_dispatcher.hpp:2236`) and the statistics generation (`plan_stats.hpp:164`). These are read-mostly, so cache-line sharing costs only after a write. Weak.
- **H4: session placement.** A lone session is never moved (`include/kds/server/load_placer.hpp:16-19`), so this is excluded for a one-connection cell. Which core accepted the connection (core 0 also runs the WAL drain and the cadence checkpoint, per CLAUDE.md's WAL row) is not recorded in §8. Unverified.

## P1: where `CompileBlock` compiles the written order first, and what P1 must preserve

The written order is compiled at **SC:3121** (`auto best = compile_order(order); if (!best.ok()) return best;`), before the admin `Find` (SC:3173) and the captured `Find` (SC:3306). The order in force is compiled at SC:3188 (admin, `compile_order(perm, pins)`) and SC:3289 (captured, `run_captured`). `compile_order` is SC:3093-3116.

`best` (the written chain) is used, and P1 must still produce or replace, for:

1. **The refusal**: SC:3122 returns the written order's refusal. Without pins, `CompileBound`'s refusals appear independent of slot order: column resolution (SC:721-815; messages name no slot order), coercion (SC:246-269), function lowering (SC:277-381), HAVING and aggregated ORDER BY (SC:4077-4088), ORDER BY outer (SC:4131-4134). That independence is a claim from reading the code; no test was found for it. Pins add order-in-force-only refusals (SC:4031-4051), which today mean a decline to the written order (SC:3189-3203). P1: when the order in force fails for any reason, compile the written order and return its result.
2. **`written_sorted`** (SC:3141), which `AddedSortCannotRefuse` reads for every non-written order (SC:3190, SC:3291; ADVISE SC:3517). It depends on the written driver's step: sort elision at SC:4169-4211 reads `steps[0]`'s kind, emit order and `heap()`. So it cannot be derived from the AST alone.
3. **The decline fallback**: the admin decline (SC:3199-3203) and the captured decline (SC:3294-3295) run the written chain.
4. **The admin's written-order reuse** (SC:3186-3187): when the variant's perm is the written one and has no pins, P1 is already one compile.
5. **The descent skip** (SC:3233-3238): it is evaluated on the written chain's kinds and runs before the captured table is asked (CX-R6). Values decide it per binding (Q-b items 2, 8), so P1 on the captured path must still know whether the written chain is all `kLookup`/`kProbe`.
6. **Unkeyed / over-ceiling** (SC:3302-3313) return the written chain. **`plan->search == false` or single** returns `best` (SC:3226).
7. **Observable counts and notes**: `PlanSource` values (`kCaptured`, `kDeclined`, `kAdminDeclined`, SC:3178-3219, SC:3285-3296), the `Count*` counters, and `plan_note.declined_because` must stay as today.
8. **Step ids**: `next_step_id = base + refs.size()` (SC:3123) and the stamping by written position (SC:3112-3114) are independent of which order compiles first.
9. **Side-effect freedom of a second compile**: a planned block has no subquery predicate (`WhyUnplanned` SC:2960-2967; single SC:3085), so `compile_order` re-runs no `declare` (only `LowerSubquery` would, SC:2554). Its declarations happen once, in the binding loop (SC:3042-3050). P1 keeps this property.

## Not verified

- Whether every `CompileBound` refusal without pins is order-independent (point 1 above) is read, not tested. Method: a corpus cell that compiles every permutation of each refused corpus statement and compares code and byte.
- H0 to H4: no run was made. The VM topology of `/home/louis` was not checked.
- What the `sys.cabins` scan filters at CAT:~2945 was read; whether a controller-dropped Cabin always goes through `Catalog::DropCabin` was not traced end to end. Method: grep the controller's drop path down to `DropCabin`.
