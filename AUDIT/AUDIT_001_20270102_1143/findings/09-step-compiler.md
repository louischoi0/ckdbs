# 09-step-compiler

Read at `08b0c1efe` (`v3.7.12`), worktree `audit-whole-engine`. Every claim is `[source-read]` unless tagged otherwise. Nothing was built or run; no scenario below was executed.

## Coverage

Read in full: `include/kds/exec/plan_printer.hpp` 1-71, `include/kds/exec/step_chain.hpp` 1-1452, `include/kds/exec/step_compiler.hpp` 1-379, `src/exec/plan_printer.cpp` 1-695, `src/exec/step_compiler.cpp` 1-5884.
Outside the slice, in part, to refute or confirm: `src/exec/step_vm.cpp`, `src/exec/chain_frame.cpp`, `include/kds/exec/chain_frame.hpp`, `src/exec/embedded_key.cpp`, `src/exec/index_key.cpp`, `src/exec/kept_chain.cpp`, `src/exec/row_codec.cpp` (coercion, `CompareValues`), `docs/spec/index.md` §8-§9, `docs/spec/parser-v2.md` (subquery sections), `docs/inflight/known-gaps.md` and `docs/pending/` (by grep).

## Findings

### 09-1. A subquery whose projected value is an enclosing block's column is placed and classified as if it read nothing outside, so a join can answer empty or wrong and a nested `EXISTS` can answer from the first outer row only
Lens: quiet-wrong
Severity: high
Confidence: high (every link read in code; not executed)
Where: `src/exec/step_compiler.cpp:3467` (`sub.value = projection[0]`), `:3511` (the projection resolves outward through `ResolveColumn`), `:3178-3183` (`SubChainEscapes`), `:3193-3218` (`DeepestReferenceIntoThisChain`), `:3220-3247` (`ReferencesAnOuterChain`), `:5070-5074` and `:5099-5101` (placement); read at run time in `src/exec/step_vm.cpp:432-433`, `:500-523`, `:533-537`
Scenario: none of the three walkers looks at `SubChain::value`.
- **(a) Join, placed a step too early.** `a(id, bid, x)` holds (1, 10, 7), `b(id, y)` holds (10, 7), `c(id, k)` holds one row with k = 1. `SELECT a.id FROM a JOIN b ON a.bid = b.id WHERE a.x IN (SELECT b.y FROM c WHERE c.k = 1)`. `sub.value` is `{up 1, slot 1}`, `sub.lhs` is slot 0 and the sub-chain's steps name nothing outside, so it attaches to step 0. Step 0 evaluates it before `b` has been read: slot 1 still holds the frame's default value, which is NULL (`include/kds/exec/chain_frame.hpp:47-65`). `IN` is UNKNOWN, the row is dropped and the reply is empty with no error. Right answer: `1`. `NOT IN` and the scalar form take the same path. If some `a` rows pass and step 1 runs, later `a` rows compare with the previous row's `b.y`. The written order stands, because a block with a subquery predicate is never reordered (`:4064-4070`).
- **(b) Nested under `OR`, cached.** `SELECT id FROM t WHERE t.a = 1 OR EXISTS (SELECT c.k FROM c WHERE c.x IN (SELECT t.z FROM d))`. The `EXISTS` is classified uncorrelated, so `EvaluateTreeConjuncts` takes `AnsweredOnce` and the first outer row that asks decides the answer for every later one.
- **(c) The same `EXISTS` as a flat conjunct** is hoisted (`:5095-5098`) and run on a frame with no slots, so a legal statement is refused `Corruption` ("a sub-chain's value column is unresolvable") once `c` and `d` hold a row.
Checked: `LowerSubquery` refuses only a projection of more than one column and a type mismatch (`:3455-3466`). `CanResolve` tests that the slot exists, not that it is filled (`chain_frame.hpp:98-106`), so (a) passes it. Single-relation outer with a flat `IN` is right (slot 0, read per row). A write builds its runner per row, so (b)'s cache does not reach it. No test projecting an outer column from a value subquery was found by grep, and no record in `known-gaps.md`, `bugs/`, `docs/pending/` or the specs.
Proposal: have all three walkers consider `sub.value` when `has_value`, each at the sub-chain's own depth (a direct child's reference to this block is `up == 1`; for a sub-chain nested in the block being classified, `up > 1` escapes the block). Add cells for (a), (b) and (c). Trade-off: such sub-chains run per outer row, which is what they mean.

### 09-2. An uncorrelated `IN (SELECT ...)`, `NOT IN` or scalar subquery is re-run for every outer row, where the spec says it is hoisted and executed once
Lens: perf
Severity: medium
Confidence: high
Where: `src/exec/step_compiler.cpp:5084-5102` (the comment states it); `docs/spec/parser-v2.md:77`, `:80`
Scenario: `SELECT id FROM t WHERE v IN (SELECT k FROM s WHERE s.flag = 1)`. Per outer row that reaches the sub-chain, the walk of `s` starts again: up to a match for `IN`, to the end where nothing matches. With N such rows and M rows in `s`, up to N x M rows are examined, where a set built once examines M. The spec promises a prefix sub-chain "executed exactly once", "its result bound as a value (scalar) or a probe set (`IN`)".
Checked: only `EXISTS`/`NOT EXISTS` are hoisted (`:5095`), and `EvaluateTreeConjuncts` re-evaluates every `has_value` sub-chain (`step_vm.cpp:433`). An index on `s` shortens each run, not their number. No entry found in `known-gaps.md`.
Proposal: keep a statement-local answer per uncorrelated value sub-chain: the scalar's one value, or a capped hash set with a "holds NULL" and an "is empty" flag so `NOT IN` keeps its three-valued answer; past the cap, today's path. Fix 09-1 first: a value sub-chain wrongly read as uncorrelated would then be cached wrongly. Trade-off: memory per statement. Otherwise correct the two spec lines.

### 09-3. An ordered index walk displaces a narrower range on another index that shares the equality prefix
Lens: perf
Severity: medium
Confidence: high on the choice, medium on how often it costs
Where: `src/exec/step_compiler.cpp:2498-2512` (`other_range` is asked only where `eq == 0`), `:5494-5502`
Scenario: indexes `(a, d)` and `(a, b)`; `WHERE a = 1 AND d BETWEEN 5 AND 6 ORDER BY b LIMIT 10`. The ladder takes `(a, d)` with the range. The order step then moves to `(a, b)`, whose entries carry no `d`, so each `a = 1` entry costs a row descent until ten rows pass `d`. With 100,000 rows at `a = 1` and 20 in the window, it resolves most of the 100,000 where the range plus a 20-row sort resolves 20. Paid per execution.
Checked: `docs/spec/index.md` §9 says the walk "never displaces a lookup, a key set, a correlated probe or a longer prefix" and "reads no statistic"; it does not name a displaced range. KG-345 records the per-entry descent of an ordered walk, not the loss of a range the ladder had already chosen. The no-prefix case is guarded (EB-S1).
Proposal: where the ladder's probe is ranged and the order's index is another one, keep the ladder's. Trade-off: a wide range with a small `LIMIT` then sorts; an administrator's plan still selects the walk. This is a rule of `index.md` §9, so it needs the operator's decision.

### 09-4. One sub-chain anywhere in a statement makes every step decode every column, hoisted sub-chains included
Lens: perf
Severity: medium
Confidence: high
Where: `src/exec/step_compiler.cpp:3259-3265` (`HasAnySubChain`), `:5833-5840` (`read_columns`), `:5120-5123` (`filter_columns`)
Scenario: `SELECT COUNT(*) FROM wide WHERE EXISTS (SELECT 1 FROM flag WHERE flag.id = 1)`. The `EXISTS` is hoisted and reads nothing of `wide`, yet `wide` gets `kAllColumns`: each visible row is copied, every column decoded and every spilled value fetched from the var-heap, and the fold over the page's bytes is disarmed (`step_vm.cpp:4264-4280`). Where a step carries a sub-chain itself, `filter_columns` is also `kAllColumns`, so a row passes through the full decode before its residual is tested (`step_vm.cpp:3971-3977`).
Checked: the scan kernel still rejects rows by the literal conjuncts it can compile, before the decode (`step_vm.cpp:3787-3793`, `:3825`), so the cost falls on rows it keeps and on conjuncts it does not take. `docs/spec/aggregate.md:71` mentions that such a step decodes every column; no gap entry found.
Proposal: first, drop `chain.hoisted` from `HasAnySubChain`: a hoisted chain runs against an empty frame and can read no step's columns. Second, collect the columns a sub-chain reads at `up == depth` into the masks, with the walker of 09-1. Trade-off: the second part is `[quiet-wrong]` if a reference is missed (a stale slot), so it should share that one walker, after 09-1. The first part also stops the refusal of a corrupt cell the statement never reads.

### 09-5. An uncorrelated `EXISTS` that holds a subquery correlated only to the `EXISTS`'s own block is classified correlated and re-run per outer row
Lens: perf
Severity: low
Confidence: high
Where: `src/exec/step_compiler.cpp:3235-3238`
Scenario: `SELECT id FROM t WHERE EXISTS (SELECT 1 FROM a WHERE EXISTS (SELECT 1 FROM b WHERE b.aid = a.id))`. The inner sub-chain's `up == 1` names `a`, inside the block being classified, but `SubChainEscapes(sub)` answers true for any `up > 0`. The outer `EXISTS` is not hoisted and its walk of `a` and `b` is paid once per row of `t`, not once per statement. The comment above the line states the depth rule that the code does not apply. `docs/spec/parser-v2.md:262` says an uncorrelated `EXISTS` runs once.
Checked: the answer is right either way. `kMaxSubqueryDepth` is 4 (`include/kds/parser/ast.hpp:216`), so the shape is admitted.
Proposal: pass the depth down and report an escape only where `up` exceeds it; the same walker serves 09-1 and 09-4. Trade-off: the classification becomes less conservative, so it must land with 09-1's fix.

## Recorded and still open

- H55: `ORDER BY <tuple key>, <more>` keeps the full sort (`step_compiler.cpp:2412-2413`, `:5759`).
- H72: the ordered-walk elision is decided twice from `stmt.order_by` (`:5146`/`:5497` and `:5664-5688`).
- H83: the "fall back to the written chain" rule is spelled at several sites; four read here (`:4522-4527`, `:4594-4603`, `:4700-4706`, `:4947-4950`).
- KG-312, KG-332 (`docs/pending/keyed-write-beside-a-subquery.md`): a write whose `WHERE` holds a subquery takes no arm and no bound.
- KG-343: an index probe pinned only in part keeps the sort for a tuple key order.
- KG-288: a block run in another order than its written one compiles twice.

## Checked and sound

- Residual: every access arm leaves the whole predicate in the residual; the one conjunct class erased, drawn copies, still stands in its tree.
- Tuple key bounds: strict ends, overflow at the domain ends, negative and inverted bounds (`TupleKeyRangeOf`); an embedded key's window clamps out-of-width ends.
- Index bounds: a strict end is read inclusive and re-tested; an encoder refusal falls to the walk; loosest-wins bounds are a superset.
- Lists and `OR`: NULL items match nothing; `DrawCommon` and `UnionBranchOf` keep three-valued answers; `EmptyBy` is re-asked for kept chains.
- `IN`/`NOT IN` with a NULL probe, a NULL in the result and an empty result (`EvaluateSubChain`), given a correctly placed sub-chain.
- Differing key types: a correlated probe needs the identical type descriptor; integer widths and signs compare by value.
- Order elision: a build and a Cabin arm keep the sort; a heap's walk is never taken as ordered.
- Left joins are declined by the native compile and answered by the query layer, so the compiler's NOT NULL reasoning meets inner joins only.
- Dead code: every exported function grepped has a production caller; the `kParam` guards were not shown to be unreachable (`src/parser/kept_parse.cpp:237` and `src/parser/parser.cpp:360` construct that type), so no dead finding is made.
