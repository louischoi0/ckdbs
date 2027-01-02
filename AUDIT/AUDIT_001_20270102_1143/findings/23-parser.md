# 23-parser

## Coverage

Read in full, every line: `include/kds/parser/` `ast.hpp` 1-1557, `fingerprint.hpp` 1-375,
`kept_parse.hpp` 1-274, `lexer.hpp` 1-130, `parser.hpp` 1-478, `plan_clause.hpp` 1-124,
`token.hpp` 1-195; `src/parser/` `ast.cpp` 1-78, `fingerprint.cpp` 1-509, `kept_parse.cpp`
1-462, `lexer.cpp` 1-350, `parser.cpp` 1-5503, `plan_clause.cpp` 1-411. Nothing in the slice
was skipped.

Partly read outside the slice, as far as a claim needed: `src/exec/query_layer.cpp`
(590-760, 995-1040, 1800-1886), `src/server/kwp_session.cpp` (255-420, 755-800),
`src/server/command_dispatcher.cpp` (16040-16080, 18154-18260, 18585-18640),
`src/exec/admin_plans.cpp` (20-75), `src/sched/coro.cpp` (8-30). `docs/spec/parser-v2.md` was
read through I10 and by grep after it; `docs/spec/plan-stats.md` by section and grep only.

Nothing was built or run. Frame and type sizes below were read from artifacts that were
already on the host, not from HEAD's own build: frames by disassembling the release binary
`~/bench-runs/io-af-001/bin/kds_server` (`v3.7.11-92-g97f5f75c2`), type sizes by `gdb` on the
debug binary `~/bench-runs/audit-001/build/kds_server`. They are estimates for HEAD: the parser
sources changed between `97f5f75c2` and HEAD.

## Findings

### 23-1. A subquery inside a WHERE's time arithmetic recurses with no bound, so one statement of about 18 KB overflows the reactor's stack and kills the instance

Lens: risk (crash, DoS)
Severity: critical
Confidence: high for the unbounded recursion (every link read); medium for the byte count (estimate)
Where: `src/parser/parser.cpp:1474` (`ParseTimeExpression`), `:1497-1511` (`ParseComparisonRhs`),
`:1137-1162` (`ParseExprPrimary`, the `(SELECT` arm), `:1150` (`ParseSubqueryAfterOpen(0, ...)`)
Scenario: any session that may issue a statement sends
`SELECT a FROM t WHERE a=NOW()-(SELECT a FROM t WHERE a=NOW()-(SELECT a FROM t WHERE a=NOW()-( ...`.
1. `ParseComparisonRhs` reads `NOW`, sees `()` and then `-`, and calls `ParseTimeExpression`.
2. That reads `NOW()` through `ParseExprFunction`, whose `DepthScope` ends when it returns, and
   enters `ParseExprAdditive` -> `Multiplicative` -> `Unary` -> `Postfix` -> `Primary`.
3. `Primary` meets `(`. It *tests* `expr_depth_ >= kMaxExprDepth` but the `(SELECT` arm takes no
   `DepthScope`; only the non-subquery arm does (`:1163`). `expr_depth_` is still 0.
4. It calls `ParseSubqueryAfterOpen(0, ...)`: the subquery depth restarts at 0, so
   `kMaxSubqueryDepth` never counts either, and `bool_nest_` is untouched.
5. `ParseSelect(0)` -> `ParseOptionalWhere` -> ... -> `ParseComparisonRhs`: step 1 again.
None of the three counters moves from one level to the next. `IsTimeArithmetic`, which would
refuse the form, runs only after the operand has been parsed. The result is SIGSEGV on a reactor
thread, so every session of the instance is lost. No table need exist: the parser resolves no name.
Estimate of the size: the frames on the cycle sum to about 15.6 KB a level in the release binary
above, so the default 8 MiB stack holds about 540 levels, at 32 bytes of text a level about
17 KB of SQL. A named `C_PARSE` reaches it too: `KeptParse::Of` parses any text up to 64 KiB
(`kwp_session.cpp:776-777`), so no bind or execute is needed there.
`CAST(...) - (SELECT ...` opens the same hole. `CAST((SELECT ...` is bounded, at 64 levels, but
each of them restarts the subquery depth at 0, so about 320 nested blocks are admitted where the
spec says 4.
Checked: no `DepthScope` or other counter in `ParseTimeExpression`, `ParseComparisonRhs`,
`ParseSubqueryAfterOpen` or `ParseSelect`; no stack size is set on the worker threads
(`expeditor.cpp:2692`, no `stacksize` in `src/` or `include/`); no statement length limit below
`kMaxFrame` (16 MiB) was found by grep; no test, spec or gap entry names the form.
`docs/spec/parser-v2.md` I15 R3 states "recursion is bounded, at compile and at execute".
Proposal: take a `DepthScope scope(expr_depth_)` in the `(SELECT` arm of `ParseExprPrimary`, and
carry the enclosing subquery depth rather than 0 (a member beside `query_depth_`), so a value
subquery counts toward `kMaxSubqueryDepth`. Simplest for this path: refuse `(SELECT` at its byte
while a time expression is being read, since `IsTimeArithmetic` refuses it always. Trade-off: a
SET value's subquery that nests more than 4 in all would newly be refused. Add the statement to the
fuzz seeds and a test at each cap.

### 23-2. A chain of set operations has no cap, and compiling it recurses once per operand, so about 185 KB of `SELECT 1 UNION ALL ...` overflows the stack and kills the instance

Lens: risk (crash, DoS)
Severity: critical
Confidence: high for the recursion; medium for the byte count (estimate)
Where: `src/parser/parser.cpp:4751-4769` and `:4813-4829` (the `while` loops of `ParseQueryExpr` and
`ParseQueryTerm`, no count); `src/exec/query_layer.cpp:635-645` (`Runner::Compile` calls itself on
`*q.lhs` before any check), `:1815` (`Execute` the same)
Scenario: `SELECT 1 UNION ALL SELECT 1 UNION ALL ... ` with N operands. The parse loop builds a
left-leaning tree N deep without recursing. The native grammar has refused the statement, so
`TryQueryLayer` (`command_dispatcher.cpp:18602-18613`) -> `RunLayerQuery` -> `RunQuery` ->
`Runner::Compile` then descends `lhs` N levels. Its release frame is 816 bytes with the return
address, so 8 MiB holds about 10,280 levels; at 18 bytes of text an operand that is about 185 KB,
well inside the 16 MiB frame. A much longer chain also overflows in the destructor, since
`Query::lhs` is a `shared_ptr` chain (`ast.hpp:1219`) released one nested call per node, and that
is reached even when the parse fails at the end.
Checked: `Expr` has exactly this guard and its comment gives the reason, "every stage that walks the
tree - the destructor included - recurses once per level" (`parser.cpp`, `kMaxExprHeight`); `Query`
has none. No limit in `RunQuery`, `RunLayerQuery` or `TryQueryLayer`. `LayerLimits` caps rows, not
operands. Not in `known-gaps.md` or `docs/pending/`.
Proposal: count set operations per statement in the two loops and refuse `Unsupported` at the
operator's byte past a cap (256, as `kMaxExprHeight`). Trade-off: a generated statement over more
operands is refused; flattening a run of `UNION ALL` into one n-ary node would lift that later.

### 23-3. The 4,096-condition cap is asked only after the whole list is built, so a 16 MiB `IN` list costs several GB before it is refused

Lens: risk (unbounded memory)
Severity: medium
Confidence: high for the order of events; medium for the figure (estimate)
Where: `src/parser/parser.cpp:2049-2074` (`ParseValueList`, no count and no `reserve`), `:1786` and
`:1945` (`CheckGroupSizes`, called from `FoldedConjuncts` once the tree is complete)
Scenario: `SELECT a FROM t WHERE a IN (1,1,1,...)` filling a 16 MiB frame holds about 8 million
items. Each becomes a `BoolExpr` of 632 bytes, so about 5 GB, more while the vector grows by
doubling. Either the host's OOM killer takes the server, or `std::bad_alloc` escapes the coroutine
and `StopOnEscapedException` stops the instance (`src/sched/coro.cpp:10-28`). A few sessions with
shorter lists add up to the same. An `a = 1 OR a = 1 OR ...` chain is built the same way
(`ParseBoolChain`). `NOT IN` is worse in one respect: it is a `kAnd`, and `CheckGroupSizes` descends
into an `AND` leaf by leaf, so no cap applies to it at all.
Checked: no byte or item limit in the lexer, `C_PARSE` or the dispatcher was found. The query grammar
stops at its own count inside the loop (`parser.cpp:5269-5275`), so the pattern exists.
Proposal: count conditions as they are pushed and refuse at the first past the cap. Trade-off: none
for `IN`; capping `NOT IN` would refuse lists that run today, so that half is the operator's choice.

### 23-4. The duplicate-binding check is quadratic over a FROM list nothing caps, so one long join list holds a reactor for seconds to minutes

Lens: risk (stall)
Severity: medium
Confidence: high for the quadratic loop; low for the time (estimate)
Where: `src/parser/parser.cpp:3896-3927` (`CheckDistinctBindings`), called from `ParseSelect`; the
list is filled by `ParseJoins`, which has no count
Scenario: `SELECT a.x FROM t AS a JOIN t AS b ON a.x=b.x JOIN t AS c ON ...` with n joins under
distinct aliases compares n^2/2 pairs. At about 30 bytes a join, 1 MiB is some 35,000 relations and
6e8 comparisons; 16 MiB is 256 times that. The parse never yields, so every session on that core
waits, and a cancel or `statement_ceiling_ms` has no point at which to act.
Checked: the comment says the list is one "that the depth cap keeps tiny"; the depth cap bounds
nesting, not joins. `kMaxPlannedRelations` (16) bounds what is planned, not what is parsed.
Proposal: refuse `Unsupported` in `ParseJoins` past a fixed relation count, or test bindings through
a folded-name set above some n. Trade-off: a count is one more limit to document.

### 23-5. A prepared statement with `LIMIT ?`, `OFFSET ?` or `LIKE ?` keeps no parse, so every execution lexes and parses it again

Lens: perf
Severity: medium
Confidence: high
Where: `src/parser/parser.cpp:3834-3843` (`ParsePaginationCount` takes a `kIntLit` only), `:1393-1396`
(`LIKE` takes a `kStrLit` only), `src/parser/kept_parse.cpp` (`KeptParse::Of`: a refused parse is
`nullopt`)
Scenario: paid per execution of a named statement. `SELECT ... WHERE id > ? ORDER BY id LIMIT ?` is
the usual keyset page of a driver that binds its limit. `AdmitHoles` covers only what `ParseValue`
reads, so the `?` after `LIMIT` refuses the parse, `C_PARSE` keeps nothing, and every `C_BIND` +
`C_EXECUTE` substitutes text and parses it whole: the cost EA-S1 removed for other reads (weight 45).
Checked: `protocol.md` §5 lists what is not kept and covers this only as "a statement the native
grammar reads with its holes"; neither clause is named there or in `known-gaps.md`. The answer is
right either way.
Proposal: let both productions read a hole under `AdmitHoles` and fill it in `HoleWalk`. Trade-off:
`limit`/`offset` are plain integers in the AST and need a hole form, and a bound value that is
negative or no integer must refuse as the text does (EA-R1).

### 23-6. Every WHERE condition is a 600-byte object whatever it says, and an `IN` list holds one per value

Lens: perf
Severity: low
Confidence: high for the structure; the cost is not measured
Where: `include/kds/parser/ast.hpp` (`Condition`, `BoolExpr`), `src/parser/parser.cpp:2049-2074`,
`src/parser/kept_parse.cpp` (`HoleWalk::Cond`, `Tree`)
Scenario: per condition, per parse. `Condition` is 600 bytes and `BoolExpr` 632; `id = 5` uses a name
and one value, the rest is two optional `FunctionCall`s, a second value and a second column. It is
moved through `ParseOneCondition`, `ParseBoolNot`, two `ParseBoolChain` levels and `Flatten`. An `IN`
list of 100 values is 63 KB, grown by doubling because `ParseValueList` reserves nothing, with the
column's two strings copied per value. A prepared `IN (?, ...)` copies that tree again at every
execution that materializes it (KG-290 records the copy, not its size).
Checked: KG-290 covers materialization in general. No entry covers the object's size or the list.
Proposal: hold a value list as one leaf with a `std::vector<AstValue>`, and box the function-call
fields of `Condition`. Trade-off: every reader of an `IN` tree (key sets, unions, `LowerBoolTree`)
changes, under a `[quiet-wrong]` rule; measure first.

### 23-7. `ARG(k)` counts a literal in the select list, but the plan's key leaves the select list out, so a plan's rule can read the wrong argument

Lens: quiet-wrong (of the plan chosen, never of a row)
Severity: low
Confidence: medium
Where: `src/parser/lexer.cpp:129` (every literal token is an argument),
`src/parser/fingerprint.cpp` (`FoldBody`, the `select_list_open_` window),
`include/kds/parser/fingerprint.hpp:146-148`, `src/exec/admin_plans.cpp:39-47` (`Choose`)
Scenario: an administrator creates a two-variant plan for `SELECT id FROM t WHERE k = 5`, the first
variant `WHEN ARG(1) = 5`. A client runs
`SELECT id, l2_distance(v, '[1,2]') AS d FROM t WHERE k = 5`. Both have one `fetch_id`, because the
select list is outside it, and the same relation, so the plan is found; but `ARG(1)` is now the
vector's text, the rule is false and the `ELSE` variant runs. Nothing reports it. Rows are the same
under every variant (CX-R2).
Checked: `fingerprint.hpp:146` states the premise as fact, "the select list holds no literal and no
`?`". It stopped holding when a distance to a constant entered the native select list (PLAN-AF-001).
Trails are not harmed: `arg_hash` differs, so they miss. Not traced: the whole path from a distance
statement's compile to `AdminPlans::Find`.
Proposal: count arguments from the `FROM` on for a plan's rule, or refuse an `ARG` rule on a shape
whose select list holds a literal; correct the comment. Trade-off: renumbering changes stored rules.

### 23-8. The query grammar refuses an `IN` list past 127 values, where the native grammar takes 4,096

Lens: risk (a limit no document states)
Severity: low
Confidence: high
Where: `src/parser/parser.cpp:5269-5275`, `kMaxExprArgs`
Scenario: `SELECT id FROM t WHERE id IN (<200 values>)` runs. The same statement with `id AS x`, or
`DISTINCT`, goes to the query layer and is refused `Unsupported`, "an IN list of more than 127
values", although that layer would push the term back to a native walk.
Checked: no mention of the limit in `docs/` or `manual/` (grep for the number, the constant and the
message).
Proposal: bound this list by `kMaxExprSize` (4,096 nodes), which already applies to the node.
Trade-off: a term that is not pushed down costs its list per row.

### 23-9. `PURGE 'INDEX' <name>` is read as `PURGE INDEX <name>`

Lens: quiet-wrong (a spelling accepted as another)
Severity: low
Confidence: high
Where: `src/parser/parser.cpp:4192` compares the token's text and not its type
Scenario: a string literal or a `$index` parameter after `PURGE` whose text is `index` is taken for
the word, and the index named next is purged. The next branch, for `DROPPED`, does test the type.
Checked: every other contextual word in the file goes through `IsWord`, `ExpectKeyword` or a type test.
Proposal: `IsWord(lexer_.Peek(), "INDEX")`. No trade-off.

### 23-10. Two parser functions have no production caller

Lens: dead
Severity: low
Confidence: high
Where: `parser::StatementTypeName` (`src/parser/ast.cpp`, 40 lines, called by `tests/parser_test.cpp:526`
only, documented as "for logging"); `FingerprintAccumulator::Reset` (`src/parser/fingerprint.cpp`, no
caller found in `src/`, `include/` or the tests searched). `FingerprintAccumulator::complete()` has no
caller in `src/` or `include/` outside the class either.
Scenario: none at run time. `Reset` is a second list of the class's fields, to be kept in step by hand.
Checked: the mechanical list names the first two; grep confirms.
Proposal: delete them and the one test. Trade-off: none.

## Recorded and still open

- H4 (`docs/pending/v3-4-and-architecture-audit.md`): an unterminated string literal is accepted to
  the end of the text (`src/parser/lexer.cpp`, `ScanToken`), so `UPDATE t SET s = 'x WHERE id = 5`
  writes every row. Still so at `08b0c1efe`; reachable on the debug text port, refused at `C_BIND`.
- H5 (same file): an INSERT's shape ends at its first parenthesised group, so an upsert, a
  `RETURNING` and an `INSERT ... SELECT` share the plain INSERT's `pattern_id`. Statistics only.
- KG-178: a statement opening with `(` reaches neither grammar.
- KG-290: a kept parse is materialized at most executions.

## Checked and sound

- Precedence of `OR`/`AND`/`NOT`/`BETWEEN`/comparison, `||`, `+ -`, `* / %`, unary and `::` in all
  three expression grammars, the lexer's fused `-5` in binary position included (`a -1 * 2`).
- Integer folding in a compared value: checked builtins, `INT64_MIN / -1`, division by zero, wrapped
  literals refused; `LIMIT`, type arguments, `SPARE` and an assertion's bound decode from digits.
- `NOT` pushed to the leaves and constant null tests folded: each step holds in three-valued logic.
- Trailing text is refused after every statement, so `DELETE FROM t AS x WHERE ...` does not run bare.
- Kept parse: holes are numbered in token order, a hole the walk does not reach or a `?` a literal
  could fuse with keeps no parse, and a fold that refuses at the bind falls back to the text path.
- Stack depth elsewhere: `NOT`, parentheses, unary signs, CASE, calls, derived tables are all counted.
- The native HAVING production is refused at every compile, but a completed parse is what gives such a
  statement its `fetch_id` in the statistics, so it is not dead weight.
- The parser holds no shared state: no scaling finding.
