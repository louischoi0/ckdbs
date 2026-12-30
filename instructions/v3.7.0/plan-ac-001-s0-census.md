# PLAN-AC-001-S0 - the census: who reads a tree or a range, what a value may move, and where a template would prove what one call alone makes true

Stage S0 of `workorder-plan-ac-001-a-where-normalised.md`, on
`wf-plan-ac-001` at `726dd41d9` (`v3.7.10-26-g726dd41d9`). No engine code was
changed. Tags: `[source-read]` at `726dd41d9` with `path:line`; `[measured]`
by `bench/v3.7.10/archive/plan-ac-001-s0/where_normal_probe.py`, its output
beside it; `[design]` CLA's, unbuilt. `step_compiler.cpp`, `step_vm.cpp`,
`query_layer.cpp`, `kept_chain.cpp` and `kept_write.cpp` are under `src/exec/`,
`parser.cpp` and `kept_parse.cpp` under `src/parser/`, `command_dispatcher.cpp`
under `src/server/`.

## 0. The answers

- **Every store keyed by the fingerprint and the arguments, or that checks
  itself at the bind, holds under H5. A template does not `[quiet-wrong]`**
  (§2): registration compiles with a placeholder, and every integer
  parameter's is `1`. Two parameters are then one value, so part B would
  prove `(id = $a AND ..) OR (id = $b AND ..)` one row, which is true of
  the calls where they are equal and of no other. S3 owes it a rule (§2.1).
- **H5 has a second trap, in S2: an emptiness may not live in the chain as
  AB's does** (§3). `StepChain::reads_nothing` is the text's fact and is
  copied with a kept chain, refuses a `CREATE PLAN`, and ends a stored plan.
- **Q5 (a) stands.** A value moves an arm today, and `PLAN STRICT` answers
  `PLAN_UNMET` for the bind that cannot meet it (§2.2).
- **One premise of the order's §1.1 is out of date and its conclusion holds**:
  `float64` is a declarable type since. Its stored values are finite with no
  negative zero, so they have one order (`docs/spec/types.md` §2d);
  `interval` has none, and only `=` and `!=` reach it (§2e there), which part
  A swaps for one another. R1 covers every declarable type.
- **§1.2's figures stand under the lock** (§5), and two are smaller than the
  order feared: a write under an inverted tuple key range reads no page
  already, and an inverted range on an index reads one.
- **None of the three forms was found in a workload's statements** (§6).

## 1. Every reader of a tree or a range `[source-read]`

| reader | what it does | what this order owes it |
|---|---|---|
| `Flatten` `parser.cpp:1757`, by `Conjuncts` `:1778` and `FoldedConjuncts` `:1847` | the top-level `AND`-list; the size cap `CheckGroupSizes` `:1742` is asked before | part A between the cap and `Flatten`, after `FoldConstants` `:1793` |
| `CREATE CABIN` `parser.cpp:2356` | `Conjuncts`, then a tree is refused | **part A must not be in `Conjuncts`**: `(NOT (v != 1))` is refused today and stays so |
| `ParseConditions` `parser.cpp:1869`, the query layer's pushed term | `FoldedConjuncts` | nothing: part A reaches a pushed term by itself |
| `LowerBoolTree` `step_compiler.cpp:569` | one `BoolPredicate` a tree | nothing |
| `ListConjunctOn` `step_compiler.cpp:1166` | a root `OR` of equalities on one column is a key set | nothing: `NOT (v NOT IN (..))` becomes one |
| `TupleKeyRangeOf` `:1253`, `BoundsOnColumn`, `EqualityOnColumn` | bounds and equalities off the flat residual | nothing |
| `SteersAccess` `:1391` | a **derived bound** may not steer a step keyed by an outer row | part B's bound is `derived` and takes the same rule |
| `PropagateEqualities` `:1058` | crosses a literal between equal columns | part B before it, so a drawn `t.v = 5` reaches the joined column |
| `HasSubqueryPredicate`, `WhyUnplanned` | a block with a subquery is not reordered | nothing: part A moves no subquery out of the block |
| `CompileBound` `:4159` on, `LowerConjuncts` | a flat `EXISTS` is hoisted and a flat subquery is asked before any tree (`step_vm.cpp:3479`) | **a subquery leaf part A frees must stay a one-leaf tree, as `LIKE` does in `Flatten`** (R2): `NOT (k = 1 OR NOT (v = 2 AND EXISTS (..)))` leaves its `EXISTS` with no `NOT` above it, and flat it would be hoisted |
| `ExprCabinProbeOf` `:2183`, `PredicateCabinProbeOf` `:2215`, `CoverCabinProbeOf` | a Cabin matched against the flat comparisons and calls, by canonical text | nothing: `NOT (v != 5)` and `v = 5` keep the same rows, and a drawn conjunct is one the `WHERE` implies |
| `CompileWhere` `:3001`, `WriteKeyOf` `:3090`, `WriteIndexKeyOf` `:3133` | a write's residual, and its key | part B here too, and §2.1's rule |
| `FoldTupleKeyWindow` `command_dispatcher.cpp:20986`, `DeclaredWriteBorrow` `:21057` | the declared window, off the **parsed** list | part A narrows it to the hand-written one's; part B does not reach it, so it stays wider, never smaller (R9) |
| `NamedValues` `command_dispatcher.cpp:23300`, `WithValue` | `ADVISE PLAN`'s values a `WHEN ARG(k)` can name, off the **parsed** list | nothing: part A lets one more equality be named, by its byte; part B's is not in the list |
| `HandleCatalogView` `command_dispatcher.cpp:14440` on | flat conjuncts; a tree is refused at its first byte | part A makes `NOT (name != 's')` answered; what is left a tree must keep the byte of its `NOT` |
| `HoleWalk`, `ArithmeticLift` `kept_parse.cpp` | fill holes in written order, a tree's too | nothing: part A keeps the leaves' order |
| `KeptParse::FillUpdate` `kept_parse.cpp:412`, `KeptWrite::KeepWhere` `kept_write.cpp:135` | keep an `UPDATE`'s flat `WHERE`, one comparison a condition | nothing: a tree keeps none, so no drawn conjunct is kept |
| the join planner, `join_order.cpp:440` on | multiplies each conjunct's share | **part B's conjunct and its tree would both be counted**: S3 leaves the drawn one out of the share |
| `Expand` `view_absorb.cpp:137` | parses a view's stored text again | nothing: the grammar does not move, so no view changes form and an older build still reads it |

`BETWEEN` is not in R1's list. Under a `NOT` it is kept as `LIKE` is, with its
`NOT` above it; `NOT (v NOT BETWEEN 1 AND 5)` is still `v BETWEEN 1 AND 5`, by
`NOT NOT`. Rewriting it gives an `OR`, which no arm enters. **A `BETWEEN`
with a NULL end is not unknown**: `NOT (n BETWEEN NULL AND 5)` answers the
rows over 5 `[measured]`, so part C reads its two halves and never the whole.

## 2. Every store, and what a bind that moves an arm does to it `[source-read]`

| store | key, or what it checks | under H5 |
|---|---|---|
| join order memo | `PlanMemoKey`: `arg_hash` in it (`include/kds/exec/plan_memo.hpp`) | holds |
| captured orders, administrator's plans | the shape and its relations; an order and pins, the arm the ladder's at every compile | holds: a pin no arm meets is declined, and the rows are those of any order |
| posteriors | the shape; row counts, which only price | holds, once an empty run records none (§3) |
| Waystone trails | `fetch_id`, `arg_hash` | holds |
| Cabin controller's signals | `pattern_id` and candidate; frequencies, never served | holds |
| kept chain | tuple key descents alone, no boolean residual (`kept_chain.cpp:145`), so never part B's; each hole rebound | holds for the rows; **an emptiness copied with it would not** (§3) |
| kept `UPDATE` `WHERE` | no tree (above); each hole rebound | the same |
| column statistics | the column | holds |
| Cabin value sets (column, expression, predicate) | the Cabin and the value; matched against the residual at every compile | holds: a drawn `v = 5` records and reads the set of 5, whole; an empty run opens no step and records none |
| **a template's stored plan and its one-row proof** | **the statement's ordinal**, made at registration under placeholders | **does not hold for part B** |

### 2.1 The template

`PlaceholderFor` (`command_dispatcher.cpp:3904`) gives every integer parameter
`1`, every decimal `0`, every string `'x'`.

- *One-row proof* (`NamesOneRow`, `:4140`; `KeyUpdateNamesOneRow`,
  `step_compiler.cpp:3105`): `(id = $a AND k = 0) OR (id = $b AND k = 1)
  FOR UPDATE` with `INTO` is refused at registration today `[measured]`.
  With part B it would compile to `id = 1` and pass; a call with two values
  claims two rows `[quiet-wrong]`.
- *Stored plan*: the same text would store the index's arm. A call with two
  values declines it (`PLAN` without `STRICT`) and answers right, compiling
  twice.
- *Part A is safe*: it is the shape's. `NOT (id != $a)` is `id = $a` whatever
  is passed, and names at most one row for a NULL too.
- *Part C is safe only if nothing at registration reads an emptiness*:
  `KeyUpdateNamesOneRow` accepts a `WHERE` that names no row, so `id > $a AND
  id < $b`, empty under two equal placeholders, would register and then be
  refused at a call.

**The rule S3 builds `[design]`**: at registration a value that stands for a
name is equal to another only where both are the same name, so `(v = $a AND
..) OR (v = $a AND ..)` is drawn and `$a` against `$b`, or against a literal,
is not. **A value computed from a name is equal to nothing**: `$a + 1` folds
to `2` there, and one whose fold is refused stands as `1` (`ParseBoundValue`,
`parser.cpp:1510`). A carried name's placeholder is a constant too
(`PlaceholderOfType`), so it is a name here. At a call the values are compared
as any statement's. **The rule S2 builds**: registration asks for no emptiness.

**Constraint: a template registered by an earlier build stores the plan of
the unnormalised text.** Effect: `NOT (v != $a)` registers `PLAN (ACCESS s
SCAN)` today `[measured]`, logged, and keeps its walk after the upgrade until
`ALTER TEMPLATE ... REPLAN`. A captured join order stays as captured likewise,
until `DROP PLAN`.

### 2.2 Pins `[measured]`

| statement on `s` | today | after |
|---|---|---|
| `id = 5 PLAN STRICT (ACCESS s TUPLE_KEY)` | 1 row | same |
| `id = -5`, the same clause | `PLAN_UNMET` | same: **a value already moves what a strict pin meets** |
| part B's tree, one value, `STRICT (ACCESS s INDEX s_by_v)` | `PLAN_UNMET` | 1 row; `PLAN_UNMET` for two values |
| the same tree, `STRICT (ACCESS s SCAN)` | 1 row | same: the pin restricts the ladder |
| `id = 1 AND id = 2`, `STRICT (ACCESS s TUPLE_KEY)` | 0 rows | same (R6) |

## 3. The form S2 builds `[design]`

- **A fact of its own beside `reads_nothing`.** Both end a run before a page
  is read and both keep it out of the statistics (`ExecuteChain`,
  `step_vm.cpp:4013`; `EvaluateSubChain`, `:540`; `RecordExecution`,
  `command_dispatcher.cpp:15755`). Only `reads_nothing` may refuse
  `WAYSTONE ON` (`:21911`), `CREATE PLAN` (`:23025`) and `ADVISE PLAN`
  (`:23495`), and end `PlanClauseOf` (`:14846`): all three answer a
  contradictory example today `[measured]`, and must still, the shape being
  asked for and not its value.
- **The chain holds whether it may be empty, the bind whether it is.** The
  first is the text's: a conjunct with a NULL literal, `IS NULL` on a `NOT
  NULL` column, or two literal conjuncts on one column. A statement with none
  pays one test of a flag (H6), and a kept chain with one is judged again
  after its holes are filled. `id = ? AND id = ?` is kept and rebound today:
  binds (1,1), (1,1), (1,2), (1,1) answer 1, 1, 0 and 1 rows `[measured]`.
- **Judged on the lowered, coerced flat conjuncts**, propagated ones
  included, by `CompareValues`. An `OR`'s branches are not read. `t.v = 1 AND
  u.id = 2` under `t.v = u.id` is walked: a column with an equality of its own
  is given none (`PropagateEqualities`).
- **For a write and a locking read: an exit of its own, not an empty bound.**
  `WriteWalk::BoundBy` (`:18257`) bounds the walk alone: `id = 1 AND id = 2`
  descends by `PointKey` and `v = 1 AND v = 2` by its index before any walk; a
  `WHERE` with a subquery is not bounded at all; and `PinIsMet` (`:18559`)
  reads any bound as the tuple key's arm, so `k = 1 AND k = 2 PLAN STRICT
  (ACCESS s TUPLE_KEY)`, unmet today, would be met. So the statement binds its
  pin as now and then answers 0 rows, before its window is declared.
- **`NamesNoRow` (`step_compiler.cpp:3083`) does not learn of it**, being the
  writes' `reads_nothing`: it passes a key `UPDATE` (`:3109`) and refuses
  `CREATE PLAN` over a write (`command_dispatcher.cpp:22854`). Its third
  reader does need the emptiness: a foreign key's parent is read and locked
  before the walk (`:18828`).
- **`UPDATE ... FROM` and `DELETE ... USING` are outside H4 as drawn**: their
  `WHERE` is moved into an `EXISTS` (`MoveUnderExists`, `parser.cpp:3985`), so
  its emptiness is a sub-block's and the target is walked to no row. S2 lifts
  it to the statement or reads H4 without the two forms.
- **`IS NULL` on a `NOT NULL` column is sound**: a column added later is
  nullable unless a conversion proved every row (`docs/spec/alter.md` AL11,
  AL12). The native chain has no outer join, and the query layer pushes no
  term into a nullable source (`query_layer.cpp:1012` on).
- **The query layer's own terms are not judged**: a pushed one empties its
  own walk, and the block's other sources are still walked. H4 is read for
  native statements.

## 4. What an answer today fixes for S1 `[measured]`

- Each refusal inside a `NOT` names a byte that part A must keep: a mistyped
  literal (32), an unknown column (37), two types compared (28), an
  interval's order (28).
- `NOT (k = (SELECT many) OR id >= 0)` is refused for the subquery's rows and
  its mirror answers. After part A `id < 0` is a flat conjunct asked first,
  so both answer. **And the other way** `[source-read]`: over `t JOIN u`,
  `NOT (u.w = 5 OR t.k = (SELECT many))` is asked at `u`'s step today, and
  split its subquery is asked at `t`'s, so a `t` row that joins nothing refuses
  a statement that answered. H1 is read with both, a row's error being the only
  difference, and R8 is of the compile's refusals. The hand-written equal
  refuses today.
- `UPDATE s SET id = 50 WHERE NOT (id != 3)` is refused, since it names no
  key; part A makes it one row's.

## 5. The cost `[measured]`

Release binary of `726dd41d9` (sha256 `024cf5303af17e2f...`), `cores = 2`,
8,192 frames, `t` and `u` of 200,000 rows on xfs over
`/dev/mapper/fedora-root`, method `DEV-ASIS` (CLA's choice; every read is of a
warm page), the client's time, median of 7, under `mlock measure`, which
printed no wait warning; loadavg 0.62. The order's own script, `probe4.py`, was
not on the host, so this one was written anew. The last of four runs: two stopped on an
error of the script, and the third's answers are this one's.

| part | statement | as written | its hand-written equal |
|---|---|---|---|
| A | `NOT (v < 5000 OR v > 5010)` | 8.563 ms, 1,429 pages | 0.048 ms, 12 pages |
| A | `NOT (id != 5000)` | 7.538 ms, 1,429 pages | 0.035 ms, 1 page |
| A | `NOT (v NOT IN (5000, 5001))` | 8.483 ms, 1,429 pages | 0.041 ms, 4 pages |
| A | `UPDATE`, `NOT (v != 5000)` | 10.960 ms | 0.396 ms |
| A | `UPDATE`, `NOT (id < 5000 OR id > 5010)` | 18.454 ms | 1.125 ms |
| B | `(v = 5000 AND k = 0) OR (v = 5000 AND k = 1)` | 7.698 ms, 1,429 pages | 0.330 ms, 2 pages |
| B | the same over a join | 10.130 ms, 1,430 pages | 0.532 ms, 3 pages |
| B | the same, `UPDATE` | 18.548 ms | 0.765 ms |
| C | `k = NULL` | 5.508 ms, 1,429 pages | nothing to read |
| C | `v = NULL`, `v` indexed | 5.526 ms, 1,429 pages | nothing to read |
| C | `id IS NULL` | 5.772 ms, 1,429 pages | nothing to read |
| C | `id >= 9 AND id <= 1` | 4.590 ms, 1,429 pages | nothing to read |
| C | `v >= 9 AND v <= 1`, `v` indexed | 0.120 ms, 1 page | nothing to read |
| C | `k = 1 AND k = 2` | 3.123 ms, 1,429 pages | nothing to read |
| C | the same over a join | 3.119 ms, 1,429 pages | nothing to read |
| C | `v = 1 AND v = 2`, `v` indexed | 0.124 ms, 2 pages | nothing to read |
| C | `id = 1 AND id = 2` | 0.074 ms, 1 page | nothing to read |
| C | `UPDATE`, `k = NULL` | 10.630 ms | nothing to read |
| C | `UPDATE`, `k = 1 AND k = 2` | 10.877 ms | nothing to read |
| C | `UPDATE`, `id >= 9 AND id <= 1` | 0.426 ms | nothing to read |

The hand-written equal of part B is `v = 5000 AND k IN (0, 1)`. The cells
under 1 ms are loose: part B's hand-written equal read 0.113 to 0.532 ms.
S4 runs the same file.

## 6. How often the forms occur

Searched by pattern in the Python, SQL, C++ and Go files of `tools/`,
`scripts/`, `bench/` and `db-perf-archive`, one line at a time: no driver's
statement holds any of the three. The hits are tests: PLAN-AB-001's scripts and
this probe, one seed of `scripts/bs/fuzz_seeds.py` (a `NOT` over a `LIKE`,
which stays as written), and `scripts/bs/difftest.py:153`, whose random `NOT`
groups are read against PostgreSQL. A statement split over lines is not seen by
the search, and **no application's statements were at hand: unread**. The
order's `[assumed]`, that `col = :a` bound to NULL is the common one, stays
assumed.
