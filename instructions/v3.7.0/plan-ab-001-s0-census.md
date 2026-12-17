# PLAN-AB-001-S0 - the census: who reads a `WHERE`, what is kept per statement, what a true leaf hides, and what a folded FALSE must not become

Stage S0 of `workorder-plan-ab-001-constant-null-tests-folded.md`, on
`wf-plan-ab-001` at `828f4688e` (`v3.7.5-5-g828f4688e`); `src/parser`,
`src/exec` and `src/server/command_dispatcher.cpp` are those of the order's
`5783d6c4e` (`git diff --stat`, empty). No engine code was changed. Tags:
`[source-read]` at `828f4688e` with `path:line`; `[measured]` by
`bench/v3.7.5/archive/plan-ab-001-s0/where_const_probe.py`, its output beside
it (its first two lines are the run's `date` and a count of compile and
`ctest` processes); `[design]` CLA's, unbuilt.

## 0. The answers

- **`[quiet-wrong]` An empty `where` means every row** (§1.2): a FALSE folded
  to an empty list would make `DELETE FROM t WHERE 7 IS NULL` delete the
  relation. FALSE is therefore a conjunct of its own kind, never an absence.
- **Five productions share `Flatten`, not one** (§1.1). A leaf admitted there
  reaches writes, `CREATE CABIN`'s predicate and the query layer's pushed
  terms in S1, before the stages that handle them. S1 gates it.
- **H4 holds for every store keyed by the fingerprint and is refuted for one
  that is not: a template** (§2). Its stored plan and its one-row proof are
  made once, under a non-NULL placeholder, and serve NULL calls too.
- **H1, H2, H3 and H5 stay open**: H1 is read with Q4's exception (§3), H2
  could fail at `HasSubqueryPredicate` and at step ids (§1.2, §1.3), and H5's
  leaf is tried on a branch that exists already (`parser.cpp:1234`).
- **Q4's assumption is confirmed, with a correction** (§3): a leaf after a
  true one is not evaluated, a leaf before it is. Today the same condition
  answers or refuses by the order it was written in.
- **§1.2's figures stand under the lock** (§4), and the cap's refusal, which
  the order's probe did not provoke, was provoked.
- **H3's `examined` and `pages` cannot be read for an unfolded form**: a
  statement the layer answers counts 0 of both in `sys.statement_stats`.

## 1. Every reader of `where` `[source-read]`

### 1.1 Who builds the list

`Flatten` (`src/parser/parser.cpp:1667`) is called by `ParseOptionalWhere`
(`:1704`), `ParseConditions` (`:1712`) and `CREATE CABIN` (`:2190`).
`ParseOptionalWhere` serves `SELECT` and every nested block, `DELETE`
(`:3778`) and `UPDATE` (`:4014`). `ParseConditions`' one caller is the query
layer's pushed term (`src/exec/query_layer.cpp:958`). `UPDATE ... FROM` and
`DELETE ... USING` move the list into an `EXISTS` (`ExistsOver`, `:3813`), so
whatever is kept beside `where` has to move with it. `kMaxBoolConditions` is
counted on the written tree (`:1686`); counting after the fold would admit a
tree refused today.

### 1.2 Who reads it

| reader | what it does | what the fold owes it |
|---|---|---|
| `CompileBound` `step_compiler.cpp:3835`; `CompileWhere` `:2870` | lower each conjunct | FALSE, and the dropped branches resolved and then discarded |
| `HasSubqueryPredicate` `:3045` | a block holding a subquery is not reordered and takes no `PLAN` | must not see a dropped branch, or H2 fails |
| `DeclaredWriteBorrow` `command_dispatcher.cpp:19729` | **`where.empty()` declares the whole id space** | FALSE never empty |
| `FoldTupleKeyWindow` `:19654`; callers `:17581`, `:18555`, `:21468` (`CREATE PLAN` of a write, a pin's arm), `:22617`, and `DeclaredWriteBorrow`'s at `:17569`, `:18554`, `:22612` | the key window, by conjunct kind | nothing: passes by a kind it does not know |
| `HandleCatalogView` `:13454`, `:13481`, `:13554`, `:13625` | the view's key, then each conjunct against its rows | FALSE; dropped names resolved against the view's columns |
| `RunLockingRead` `:18506`, `:18548`; template compile `:20931`, `:21113`; `CREATE PLAN` of a write `:21382`; `UPDATE` `:17436`; `DELETE` `:22590` | hand the list to `CompileWhere` | the dropped list beside it |
| `StampBlock` `view_absorb.cpp:85`; splice `:222` | a view body's names take its lens; its conjuncts are appended to the reader's | the dropped list stamped and appended too; FALSE carries over by being a conjunct |
| `WhereOnRelation` `view_absorb.cpp:285` | a window's conjuncts through a view | nothing |
| `HoleWalk::Where` `kept_parse.cpp:95` | fills each `?` | a `?` it does not reach keeps no parse, which is R7 with no code |
| `ArithmeticFold` `parser.cpp:5093` | folds a compared value's arithmetic at the bind | nothing while such a parse is not kept |
| `CompileCabinExpr` `cabin_expr.cpp:535` | a Cabin's predicate | not a `WHERE`: the leaf stays refused (measured: refused at `IS`) |
| `Runner::CompileWhere` `query_layer.cpp:958` | a pushed term, if every conjunct is `Walkable` | TRUE pushes nothing and the term, already typed, goes; FALSE is not `Walkable` and stays the layer's until S3 |
| `Expand` `view_absorb.cpp:120` | parse a stored view text again | see §5 |
| `PlanRowCanMatch` `plan_catalog.cpp:663` | parse a stored plan's shape, every `?` read as `0`, for its relations and its `fetch_id` only (`:670` to `:687`) | nothing: it reads no `where` |

The order's §1.1 list missed the template compile, `CREATE PLAN` of a write,
`CREATE CABIN`, the bind's arithmetic fold, `HasSubqueryPredicate`,
`WhereOnRelation` and the two stored-text parses.

### 1.3 The form S1 builds `[design]`

- **FALSE is `PredicateKind::kFalse`, a conjunct with no column**, everything
  else written being in the dropped list. No reader that does not know the
  kind reads it as "every row": `DeclaredWriteBorrow` and the window decline
  it, `Walkable` and `CompileConjunct` refuse it.
- **A compile that does not handle it refuses `NotImplemented`, by name.**
  Left to `LowerComparison` it would be `InvalidArgument`, and a failed
  compile reaches the query layer on `NotImplemented` alone
  (`command_dispatcher.cpp:14389`): a statement the layer answers today would
  be refused.
- **Its readers ask whether any conjunct is `kFalse`**, not whether the list
  is that one: a view's splice appends a body's conjuncts to the reader's
  (`view_absorb.cpp:222`), in either direction.
- **The dropped list is `where_dropped`** beside `where` (Q3 (a)), compiled
  once a block - `CompileBound` runs up to 24 times for one block
  (`kMaxExhaustiveJoinRelations`) - taking no step id of the chain. **Nothing
  of it reaches a residual or a `sub_chains`** `[quiet-wrong]`: a predicate
  Cabin is matched against the lowered residual (`step_compiler.cpp:2056`),
  and a leaked `v = 1` would serve that Cabin's rows to a statement that
  dropped it.
- **The leaf is opted into by the parse's caller, not by the leading word.**
  Template bodies, view bodies, `FOR UPDATE` and sub-blocks all start with
  `SELECT`. S1 opts in the `SELECT` dispatch's own parse
  (`command_dispatcher.cpp:14077`) and, there, the outermost block's `WHERE`;
  every other parse refuses the leaf as today until S2 opts it in with what
  it needs. So S1 stores no template plan, no one-row proof and no
  `absorbable` made under the fold. The layer's `ParseConditions` is S3's.

## 2. Every store kept per statement (H4) `[source-read]`

| store | key | tells NULL from a value |
|---|---|---|
| captured orders, administrator's plans | `CapturedKey` `captured_plans.hpp:70`: `fetch_id`, relation oids, view oids | yes |
| join order memo | `PlanMemoKey` `plan_memo.hpp:35`: `PlanKey`, `arg_hash`, catalog stamps | yes |
| posteriors | `PlanKey` `plan_key.hpp:25`: `fetch_id`, oids | yes |
| Waystone trails, `sys.patterns` | `InstanceKey` `instance_key.hpp:37`: `fetch_id`, `arg_hash`; the row's binding | yes |
| Cabin controller's signals | `SignalKey` `optimizer_signals.hpp`: `pattern_id`, candidate | yes |
| `sys.statement_stats`, ASH | `fetch_id`, kind, binding; reported, never served | yes |
| the layer's walk cache | `pushed_key` `query_layer.cpp:1358`: the term's text, literals in it; one statement long | yes |
| kept parse, and the chain kept on it | one named statement; a bind holding a NULL is not served (`kwp_session.cpp:230`) | yes: every bind it serves is a value |
| a template statement's kept parse | the template and the statement's ordinal; an argument `NULL` is no hole's value (`HoleValueOfLiteral`, `BindKeptStatement` `command_dispatcher.cpp:4651`), so the bound text answers | yes: every call it serves binds values |
| a template's definition | the template's name | **not asked**: no truth is stored in it, the parse being per call or kept by the rule above |
| **a template's stored plan and its one-row proof** | **the statement's ordinal** (`template.md` §4a, §4b) | **no** |

`fetch_id` leaves out the select list alone, so a NULL in a `WHERE` is always
in it. A view's body is not in the reader's `fetch_id`; its truth is the
view's oid's, under which a body never changes, and `CapturedKey` holds it.
`PlanKey` does not: one text under two namespaces, naming two views over one
base relation, is one memo entry and one posterior already, whatever the
bodies hold. Both choose an order, and every order returns the same rows; the
fold adds no new case.

**What the template's gap does**, the statement being `WHERE ($a IS NULL OR
col = $a)`, registered with the placeholder `1` (`PlaceholderFor`,
`command_dispatcher.cpp:3827`) and so folded to `col = 1`:

- *Stored plan*: the arm for `col = $a` is pinned (`ACCESS t INDEX ...`). A
  NULL call cannot meet it, the clause is not `STRICT`, so it is declined and
  the ladder runs. The rows are right; the plan `sys.templates` shows is not
  the one a NULL call runs.
- *One-row proof* (GB-R2): `SELECT x INTO $x FROM t WHERE ($a IS NULL OR id =
  $a) FOR UPDATE` would pass as one row. A NULL call claims **every** row and
  is then refused `Unsupported` for holding more than one (`BindCarried`,
  `:4790`), or carries the row of a one-row relation. Today such a body is
  refused at registration (measured).

**Q8, proposed and adopted**: a body folds as any statement does, with two
rules built in S2: a *carrying* statement holding a null test of a `$name` is
refused `NotImplemented` at registration, and a statement holding one stores
no derived plan. `$carried IS NULL` needs no rule: a statement reading a
carried name must keep a parse (GB-R4), and this one keeps none.

## 3. What is evaluated after a true leaf (Q4) `[source-read]` `[measured]`

`EvaluateTri` (`chain_frame.cpp:260`) walks an `OR` left to right and stops at
the first TRUE; the layer's `Logic` (`set_expr.cpp:1899`) does the same.

| condition over ten rows, the subquery giving ten | today |
|---|---|
| `(NULL IS NULL OR id = (SELECT ...))` | 10 rows |
| `(id = (SELECT ...) OR NULL IS NULL)` | refused, cardinality |
| native tree, `(id >= 0 OR k = (SELECT ...))` | 10 rows |
| native tree, `(k = (SELECT ...) OR id >= 0)` | refused, cardinality |
| `id = (SELECT ...) AND 7 IS NULL` | refused, cardinality |
| `7 IS NULL AND id = (SELECT ...)` | 0 rows |

So Q4 (a) holds as proposed, and its effect is that the written order stops
mattering: the refused rows above become the answered ones. **H1 is read with
that exception**: a statement refused today for a row's error in a branch the
fold drops may answer; no statement that answers today answers otherwise.

R2 today, to be kept: an unknown column, an unknown relation in a subquery and
a mistyped literal in a branch that decides nothing are each refused at their
byte. `k = 1 / 0` in one is answered, by the layer after the native parse
refuses it, and stays so.

**Two refusals go away**: `1.5 IS NOT NULL` is refused today ("a numeric
literal here has no type"), and so is a decimal bound into `? IS NULL`, since
a bind is spelled into the text. `TRUE IS NULL` reads `TRUE` as a column and
is refused; it stays so (R8).

## 4. The cost `[measured]`

Release binary of `828f4688e` (sha256 `1dd50089a3a161d2...`), `cores = 2`,
8,192 frames, `t` and `u` of 200,000 rows on xfs over `/dev/mapper/fedora-root`
(`DEV-ASIS`, CLA's choice and not
the operator's; every cell reads warm pages), the client's time, median of 7,
under `mlock measure`, which printed no wait warning; loadavg 1.51 after this
stage's own build. Raw: `probe-v3.7.5-5-g828f4688e.txt`.

| statement | with C0 | without C0 |
|---|---|---|
| `? IS NULL AND v = ?`, NULL | 0.035 ms | 0.022 ms |
| `? IS NULL AND v = ?`, 7 | 0.030 ms | - |
| `(? IS NULL OR v = ?)`, 5000 | 119.784 ms | 0.024 ms |
| `(? IS NULL OR v = ?) AND k = ?`, 5000 | 3.212 ms | 0.024 ms |
| `(? IS NULL OR k = ?) AND v = ?`, NULL | 0.035 ms | 0.023 ms |
| `7 IS NULL` | 110.523 ms, 0 rows | - |
| join, `AND NULL IS NULL` | 64.937 ms | 0.030 ms |
| join, `AND 7 IS NULL` | 65.159 ms, 0 rows | - |
| `k = 1 ORDER BY id LIMIT 1`, `AND NULL IS NULL` | 3.012 ms | 0.022 ms |
| `COUNT(*)`, `k = 1 AND NULL IS NULL` | 2.795 ms | 2.337 ms |
| `UPDATE`, `DELETE`, `FOR UPDATE` | refused | 0.349, 0.142, 0.021 ms |

Under `sort_max_rows = 100000` (`probe-cap-100000-...txt`) the `OR` form, `7
IS NULL` and both joins are refused `ResourceExhausted` where their C0-free
forms answer: on a relation past the cap (1,048,576 rows by default) C0 is not
a slow statement but a refused one.

S4 runs the same script. A folded `SELECT` is a native one, so its `examined`
and `pages` will be counted and H3 is read on them then.

## 5. What else S1 to S3 meet

- **A FALSE run is no observation.** `RecordPlanStats`
  (`command_dispatcher.cpp:14895`) would fold 0 rows a step as the shape's
  posterior, and the planner would capture an order for a block that reads
  nothing. A FALSE chain is compiled in its written order, with no plan source
  asked, and records no statistics of a run.
- **A view becomes absorbable.** `... WHERE NULL IS NULL AND v = 1` is a
  derived table today with a warning. A view created before the fold keeps its
  stored `absorbable = 0` and its answers. **Constraint: such a view created
  after it does not read on an older build** (`Corruption`,
  `view_absorb.cpp:122`), as with every form the native grammar has gained.
  Effect: a downgrade needs those views dropped.
- **`ARG(k)` does not move**: arguments are the token stream's, not the
  list's.
- **A text value holding a quote in C0 stays refused** (no kept parse, no
  spelling). **Recommendation, not adopted: keep the parse with C0 read as
  FALSE.** Basis: a kept parse serves no bind that holds a NULL, so `? IS
  NULL` is FALSE for every bind it serves; it would also save the parse Q7
  accepts. Trade-off: the hole leaves the AST, so "every hole reached" needs
  an exception on a `[quiet-wrong]` path. S4 reads the parse's cost first.
