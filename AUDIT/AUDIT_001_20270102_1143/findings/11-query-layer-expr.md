# 11-query-layer-expr - findings

Tree: worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Every claim is
`[source-read]`; nothing was built, run or measured.

## Coverage

Read in full, every line of the slice (7,728 lines):

- `include/kds/exec/`: `aggregate.hpp`, `bytes_fold.hpp`, `catalog_view.hpp`, `convert_column.hpp`, `functions.hpp`, `pagination.hpp`, `query_layer.hpp`, `set_expr.hpp`, `vector_distance.hpp`, `view_absorb.hpp`
- `src/exec/`: `aggregate.cpp`, `convert_column.cpp`, `functions.cpp`, `query_layer.cpp`, `set_expr.cpp`, `vector_distance.cpp`, `view_absorb.cpp`

Not read in the slice: nothing. Read in part, where a claim needed it:
`src/parser/parser.cpp` (expression and query grammar), `src/server/command_dispatcher.cpp`
(layer door, walks, `INSERT ... SELECT`), `src/exec/row_codec.cpp`,
`src/exec/step_compiler.cpp`, `src/exec/type_literals.cpp`, `src/wire/row_codec.cpp`, `tests/query_layer_test.cpp`.
Specs: aggregate, null and view whole; parser-v2 I10, I11, I16, I19, I20;
types sections 2b, 3.2a, 3.2b.

## Findings

### 11-1. A comma or `CROSS` join whose equality is in `WHERE` is built as the whole cross product first, and refused once that product passes `sort_max_rows`, however small the answer is
Lens: perf, and risk (a legal statement is refused)
Severity: medium
Confidence: high
Where:
- `src/exec/query_layer.cpp:954-985` (hash keys are collected from the `ON` tree only)
- `src/exec/query_layer.cpp:990-1045` (`CompileWhere`: a term reading two relations goes to `cb.where`)
- `src/exec/query_layer.cpp:1508-1532` (`JoinRows`: with no `eq`, every pair is a candidate and every kept row counts against `Cap`)
- `src/exec/query_layer.cpp:1705-1734` (`ExecuteBlock`: `WHERE` runs after the last join)
Scenario: `ord` and `cust` hold 2,000 rows each. `SELECT o.id, c.name FROM ord o, cust c WHERE o.cust_id = c.id` has 2,000 rows. `JoinRows` has neither `on` nor `eq`, so it emits all 4,000,000 pairs; at the default cap of 1,048,576 rows the statement is refused `ResourceExhausted`. Two relations of 1,025 rows are enough. Below the cap the cost is one row copy per pair, per statement. The same statement written `JOIN ... ON o.cust_id = c.id` is hashed (or native).
Related, same cause: a one-relation term in an `INNER` join's `ON` (`ON a.id = b.id AND b.st = 5`) is carried by no walk when the layer answers, so the whole relation is held first; only `WHERE` terms are pushed.
Checked: no rewrite moves a `WHERE` term into a join before execution. `docs/spec/parser-v2.md:347` records that `WHERE` runs after the joins and that the hash reads `ON` only, so this is as specified, not a wrong answer. H9 records the non-equality `ON` loop outside the row budget, not this form. No entry in `known-gaps.md` names it.
Proposal: at compile, for an inner, cross or comma join on no outer join's nullable side, add a `WHERE` term `a.x = b.y` of one type to the first join where both sides are bound (`Join::eq`), keep the term as the residual, and push one-relation `ON` terms of `INNER` joins as `WHERE` terms are. Trade-off: the move must stop at every nullable side (BU-Q7 is `[quiet-wrong]`), so it needs its own outer-join cells. A bare column equality raises no error, so moving it changes no refusal; any other term could.

### 11-2. Every layer walk is a whole `SELECT *`: no column mask, no row quota, no early stop
Lens: perf, and risk
Severity: medium
Confidence: high
Where:
- `src/server/command_dispatcher.cpp:17833-17843` (`WalkRelation` sets only `from` and `where`)
- `src/server/command_dispatcher.cpp:17702-17726` (`LayerWalkSink` keeps every projected column, refuses past the cap)
- `src/exec/query_layer.cpp:1743-1768` (every item evaluated for every row), `:1775-1804` (`LIMIT` cuts afterwards), `:1383-1391` (`EXISTS` runs the query whole)
Scenario: `big` holds 2,000,000 rows. `SELECT a * 2 FROM big LIMIT 10` is a layer statement; its walk is refused at row 1,048,577 although ten rows answer it. At 1,000,000 rows it is answered after decoding every column of every row, spilled values included. `SELECT SUM(a * b) FROM big` and an `EXISTS (...)` the layer runs hold all rows the same way.
A second effect: a row past the `LIMIT` is still evaluated, so `SELECT 100 / a FROM t LIMIT 1` is refused for a zero in a row it would not return.
Checked: KG-182 records that rows are held and copied per stage. The missing mask, quota and early stop, and the refusal under `LIMIT`, are not in it. The compiled tree already names the columns read (`ForEachColumn`).
Proposal: give `LayerHost::WalkRelation` the set of columns read and an optional row quota (one source, no join, sort, group or `DISTINCT`, every `WHERE` term pushed: `offset + limit`; `EXISTS`: 1). As a later step, fold a one-source block from the sink instead of from held rows. Trade-off: the walk cache key must carry the mask and quota, or a second reader of the same walk sees a cut set - a quiet-wrong risk if missed.

### 11-3. The result of the outermost query, and of every source read once, is copied into a cache nothing reads
Lens: perf
Severity: low
Confidence: high
Where:
- `src/exec/query_layer.cpp:1865` (`if (!q.correlated) q.cached = out;`), `:1806` (the cached copy is returned by value)
- `src/exec/query_layer.cpp:1475` and `:1461` (`walks_` returned by value), `:1708` (`rows = first.value()` copies again)
Scenario: per layer statement, `SELECT a * 2 FROM t` over N rows holds the walk's N rows in `walks_`, copies them into the returned `StatusOr`, copies them into `rows`, then copies the finished result into `q.cached`. `RunQuery` executes the outermost query once, so that last copy is never read.
Checked: the cache is needed by an uncorrelated subquery evaluated per outer row, which is where KG-182 notes the by-value return. The unread copies are the addition.
Proposal: hold walks and cached results as `std::shared_ptr<const ...>`, cache only a subquery, and move from `first.value()`. Trade-off: none in behaviour; `JoinRows` and the filter must copy a row only when they keep it.

### 11-4. `x [NOT] IN ((SELECT ...))`, with doubled parentheses, is read as a one-value list, so `NOT IN` over an empty result drops every row
Lens: quiet-wrong
Severity: low (an unusual spelling; generated SQL is its likely source)
Confidence: high for the path; medium for which reading the operator wants
Where:
- `src/parser/parser.cpp:5261-5270` (only a `SELECT` directly after the `(` is a table subquery; else a value list)
- `src/parser/parser.cpp:1139-1141` (the inner `(SELECT` then parses as a scalar subquery)
- `src/exec/query_layer.cpp:1392-1398` (no row is NULL, more than one row is refused)
Scenario: `b` is empty. `SELECT id FROM a WHERE id NOT IN (SELECT aid FROM b)` returns every row of `a`. `SELECT id FROM a WHERE id NOT IN ((SELECT aid FROM b))` compares with one NULL, is unknown, and returns no row. With two rows in `b` it is refused `CardinalityViolation`. PostgreSQL reads the doubled form as the table subquery (from CLA's knowledge of it; not run).
Checked: the native grammar reads the same text through `ParseValueList` and `ParseValue` (`parser.cpp:1350-1362`, `:2049-2058`), which refuse a `(`, so the statement does reach the layer. No test or spec line holds `IN ((`.
Proposal: after `IN (`, when the next tokens are one or more `(` then `SELECT` and the group closes the list, parse it as the table subquery; or refuse the form by name. Trade-off: a list such as `IN ((SELECT MAX(x) FROM b), 3)` must stay a value list, so the choice is made only after the matching `)`.

### 11-5. An `ORDER BY` position past int64 wraps and sorts by another column
Lens: quiet-wrong
Severity: low (no reasonable client writes it)
Confidence: high
Where: `src/exec/query_layer.cpp:705-712` (`OutputColumn` reads `e.literal.int_val` with no wrap test); `include/kds/parser/ast.hpp:155-161` (`IntLiteralWrapped` exists for this)
Scenario: `SELECT a, b FROM t ORDER BY 18446744073709551617` - the lexer wraps the digits to 1, so the rows come back sorted by `a`. The contract is a refusal: the position is not in the select list.
Checked: the native grammar takes no position, so the statement reaches the layer; `ParseValue` keeps the digits in `raw_int_text` (`parser.cpp:320-327`); `ParseQuery`'s `ORDER BY` (`parser.cpp:5143-5172`) tests nothing. Every other reader of a literal found in the slice tests the wrap.
Proposal: refuse `OutOfRange` when `IntLiteralWrapped(e.literal)`. Trade-off: none.

### 11-6. `types.md` section 3.2b denies the purity contract section 3.2a states and the code enforces
Lens: risk (two contradicting contracts in one authoritative spec)
Severity: low
Confidence: high
Where: `docs/spec/types.md:660-663` ("Nothing in the engine reads a function's purity yet ... so none is declared for them") against `docs/spec/types.md:529-539` ("one `FunctionEntry` ... declaring its purity"; "Every entry's purity is `kImmutable` but `NOW`'s") and `src/exec/functions.cpp:80-91` ("Every purity here is load-bearing").
Scenario: a value function is added by the older sentence with no thought given to its purity. Declared immutable where it is not, it would be folded or used as a Cabin key and answer from a stale value. The field's default (`kVolatileRow`, `functions.hpp:148`) limits this to an entry that declares the wrong purity.
Checked: the newer text and the code agree; only the older sentence is stale.
Proposal: delete the stale sentence. Trade-off: none.

### 11-7. `Aggregator::Merge` and `MergeGroup` have no caller but a test
Lens: dead
Severity: low
Confidence: high
Where: `src/exec/aggregate.cpp:682-787`, `:789` onward
Scenario: no statement merges two folds: every statement runs whole on its session's core. The linker drops both functions (`mechanical-dead-candidates.md`), yet each new aggregate must carry a merge arm and its test.
Checked: no caller in `src/exec` or `src/server`. `docs/spec/aggregate.md:53-60` (AG-M) declares mergeable state as an invariant on purpose, so this is the operator's choice, not an oversight.
Proposal: keep AG-M as a property of the state and delete the code, or keep it if a parallel fold is planned. Trade-off: deleting removes the only executable proof of AG-M.

Rest of the mechanical list for this slice, all test seams, skip: `ScopedStatementClockForTest`, `ScopedTestFunction`, `VectorKernels`.

## Recorded and still open

- KG-177: the query grammar's refusals by name reach no client (`TryQueryLayer` returns nothing on a parse failure).
- KG-178: a statement opening with `(` is an unknown command.
- KG-179: an aggregate or a `GROUP BY` key reading an enclosing query's column is refused, with a misleading message.
- KG-180: a lone `NULL` is typed `varchar`.
- KG-181: `UPDATE ... FROM` reads its `FROM` row only in the `WHERE`.
- KG-182: held rows, per-stage copies, by-value cached subquery, linear `IN (subquery)` probe (11-2 and 11-3 add to it).
- KG-202: an aggregated join's `SUM` can overflow in one join order and not in another.
- KG-399: the layer refuses `keyidentity`.
- KG-542, KG-558: the memory bounds count rows, not bytes; in the layer each walk and each join stage has the whole cap to itself, and nothing bounds their sum per statement.
- H9 (`docs/pending/v3-4-and-architecture-audit.md`): the layer's joins and correlated loops charge no row budget, never yield and see no cancel.
- H84 (same file): the layer's second fold (`GroupRows`) and private copies of `set_expr` helpers.

## Checked and sound

- Outer joins: a `WHERE` term is never pushed to a nullable side; `RIGHT`/`FULL` after a comma is refused; a NULL join key matches nothing and the row is null-extended.
- `IN`/`NOT IN` over a subquery: an empty set is decided before a NULL operand; a NULL member makes a non-match unknown.
- `UNION`/`INTERSECT`/`EXCEPT [ALL]`, `DISTINCT`, `GROUP BY`: NULLs are one value, multiplicities hold, keys are length-prefixed.
- An aggregate over no row gives one row ungrouped and none grouped, also where `WHERE` folds to false.
- Correlation indexes across grouped, `ON` and nested scopes; only an uncorrelated result is cached; `walks_` is keyed by namespace and pushed text.
- Int and decimal arithmetic in checked 128-bit; one rounding per quotient; `AVG` half-even in both folds; date, timestamp and interval results range-checked.
- `CASE`, `COALESCE`, `BETWEEN`, `LIKE`: one type, lazy evaluation, three-valued; `LIMIT`/`OFFSET` over ties is a stable sort then a cut.
- View splicing: lens stamps keep the two texts apart; a body that cannot be absorbed stays a derived table.
- `INSERT ... SELECT`: no implicit conversion, and a decimal's precision is checked per row.
- `convert_column`'s judge and write passes agree; the vector kernels share one specification.
