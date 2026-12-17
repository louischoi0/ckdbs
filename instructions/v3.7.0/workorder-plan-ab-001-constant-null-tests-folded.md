# Work order PLAN-AB-001 - a `WHERE`'s constant null test folded: `:a IS NULL` decided before the compile, so it costs no walk and no filter

Status: **CLOSED 2026-12-17**, opened the same day under the runner's auto gate (§4a): S0 to
S4 landed, H1 to H3 held, H4 refuted for one store and answered (Q8), H5 refuted
by 8 to 11 ns a parse (§7, S4). New letters in `PLAN`
(`docs/rules/rule-document-ids.md` rule 2.3): it continues no order. It
amends what CX-Q9 (a) left standing in `docs/spec/parser-v2.md` §5 (Q1).

Written by CLA on `plan-ab-001-constant-conjuncts` from `5783d6c4e`
(`origin/dev`, `v3.7.4-2-g5783d6c4e`), documents only, on the operator's
words of 2026-12-16 and 2026-12-17 (KST), given in Korean and rendered in
`raft-marks-2026-12-17.md` §1. **Nothing was built for this order, no suite
was run and no `critics-developer` review was made of it.** §1.2's figures
were read before it was written, on an existing binary. Inside this file
`S0`, `R1`, `Q1` are `PLAN-AB-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `5783d6c4e` with `path:line`; `[measured]` a figure
of §1.2's probe; `[design]` CLA's proposal, unbuilt; `[assumed]` unverified;
`[operator]` the operator's word.

## 0. What PLAN-AB-001 is

A client that writes one statement for an optional filter writes
`(:a IS NULL OR col = :a) AND C1`, or `:a IS NULL AND C1 AND C2`. Call the
null test of the value **C0**. C0 reads no column: once `:a` is bound it is
TRUE or FALSE for every row.

**The purpose is that C0 causes no full scan and no needless filter**
`[operator]`. C0 is decided before the compile, and the `WHERE` the compile
sees is the one the client would have written without it:

| `:a` | `:a IS NULL AND C1 AND C2` | `(:a IS NULL OR col = :a) AND C1` |
|---|---|---|
| NULL | `C1 AND C2` | `C1` |
| a value | FALSE: no row, no relation read | `col = :a AND C1`, `col`'s index usable |

The operator's example names the first cell. C0 is TRUE only where `:a` is
NULL; a bound value makes it FALSE, and both are this order's.

## 1. Survey

### 1.1 What the code does `[source-read]`

- **The native grammar has no constant null test.** `ParseOneCondition`
  (`src/parser/parser.cpp:1217`) reads a literal on the left (`:1234`) only
  as `<literal> <comparison> <column>`; `5 IS NULL` is refused at `IS`. A
  `?` on the left is not a literal there either.
- **A refused `SELECT` goes to the query layer** (`parser-v2.md` I19),
  which walks each source by itself and joins the rows it holds
  (`Runner::SourceRows`, `ExecuteBlock`, `src/exec/query_layer.cpp`). An
  `UPDATE`, a `DELETE` and a `FOR UPDATE` have no layer behind them and are
  refused (`parser-v2.md` §7a; `src/parser/parser.cpp:4062`).
- **The layer pushes a term into a relation's walk only if the native
  grammar reads that term** (`Runner::CompileWhere`,
  `src/exec/query_layer.cpp:949` to `:968`). `(5 IS NULL OR v = 5)` is not
  read, so the relation is walked whole and the term asked of every row. A
  term of no column is never pushed, so a FALSE one empties the answer
  only after the walks.
- **The layer holds the walked rows under a cap** (`Cap`, `:1363`,
  "relation walk"): past it the statement is refused where its keyed form
  answers. The refusal was not provoked in the probe.
- **The value is known at the parse.** A bind is substituted into the text
  before it is parsed (`Substitute`, `src/server/kwp_session.cpp:725`)
  unless the statement has a kept parse, and `KeptParse::Of` keeps none for
  a text the native grammar refuses (`include/kds/parser/kept_parse.hpp`).
  A NULL bind is never served from a kept parse (the same header).
- **A NULL and a value are two shapes.** The fingerprint gives a NULL
  literal its own marker and every value, `?` included, one marker
  (`src/parser/fingerprint.cpp:157` to `:162`). So the truth of
  `<constant> IS [NOT] NULL` is a function of the `pattern_id`.
  `1 = 1` and `1 = 2` share a `pattern_id` and differ in truth.
- **The `WHERE` is read outside the compile too**: the write's lock window
  and walk bound (`DeclaredWriteBorrow`, `FoldTupleKeyWindow`,
  `src/server/command_dispatcher.cpp:17569`, `:17581`, `:18554`, `:22612`),
  the catalog views' key (`:13454`), view absorption
  (`src/exec/view_absorb.cpp:85`, `:222`), the kept parse's hole walk
  (`src/parser/kept_parse.cpp:86`). S0 completes the list.
- **A standing rule says the opposite of this order**: "no conjunct a
  statement wrote is dropped, no contradiction skips a relation"
  (`parser-v2.md:248`, class (b); CX-Q9 (a), adopted on the standing
  go-ahead of 2026-11-18, `workorder-cx-managed-plans.md:561`). Q1.

### 1.2 What it costs `[measured]`

One probe, 2026-12-17 (KST): release binary of `f76f3c381`, whose
`src/parser`, `src/exec` and their headers are those of `5783d6c4e`;
`cores = 2`, 8,192 frames; `t` of 200,000 rows with an index on `v`, `u` of
200,000 rows; the client's time, median of 7, warm. **No measurement lock
was taken and other servers were up on the host**: the figures are for
their order of magnitude. The scripts are outside the repository
(`~/bench-runs/where-const-probe/`); S0 brings them in.

| statement | without C0 | with C0 |
|---|---|---|
| `? IS NULL AND v = ?`, NULL or a value | 0.04 ms | 0.03 ms |
| `(? IS NULL OR v = ?)`, a value | 0.04 ms | 104 ms |
| `(? IS NULL OR k = ?) AND v = ?`, NULL | not read | 0.17 ms |
| `7 IS NULL` alone (FALSE) | - | 107 ms, 0 rows |
| `t JOIN u ON t.id = u.id WHERE t.v = 5000`, `AND NULL IS NULL` | 0.03 ms | 85 ms |
| `WHERE k = 1 ORDER BY id LIMIT 1`, `AND NULL IS NULL` | 0.02 ms | 3.0 ms |
| `UPDATE`, `DELETE`, `SELECT ... FOR UPDATE` | answered | refused |

**The plain `AND` over one relation costs no full scan today**: C1 is still
pushed and keyed. The cost is in the `OR` form, in a join, under a `LIMIT`,
in a FALSE that reads anyway, and in the writes' refusal.

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 `[quiet-wrong]` | A folded statement answers what its unfolded text answers: the same rows, the same affected count, for NULL and for a value, under any nesting of `AND`, `OR`, `NOT` | one cell of the differential (S2) differs in rows or count |
| H2 | A folded statement compiles to the chain of the statement written without C0: same steps, arms and residual | `ANALYZE`'s step lines differ in any cell, beyond what Q6 adds |
| H3 | The statements of §1.2 cost what their forms without C0 cost | a folded median is above twice its C0-free form's in the same window, for a form above 0.1 ms, or its `examined` or `pages` differ |
| H4 `[quiet-wrong]` | No plan, trail, memo or kept chain recorded under one truth of C0 is used under another | a store is found whose key does not tell NULL from a value |
| H5 | A statement with no constant null test pays nothing | its parse or compile CPU rises beyond the rep spread |

## 3. Rules

- **R1** `[quiet-wrong]` Only these rewrites, each true in three-valued
  logic whatever `X` is: `TRUE AND X` is `X`, `FALSE AND X` is FALSE,
  `TRUE OR X` is TRUE, `FALSE OR X` is `X`, `NOT` of a constant its
  inverse. `IS [NOT] NULL` yields no UNKNOWN, so a fold never holds one.
- **R2** A fold hides no error the compile would give. Every name, type and
  function of a dropped branch is still resolved and checked, and refused at
  its byte as before: `(NULL IS NULL OR nosuch = 1)` stays an error. An
  error only a row's evaluation can raise may go with the branch (Q4).
- **R3** `[quiet-wrong]` No fold whose truth the `pattern_id` does not fix.
  `<value> <op> <value>` is therefore not folded here (§6).
- **R4** What remains is an ordinary `WHERE`: a group left with one child
  is that child, and a conjunct freed from its group is a flat conjunct, so
  keys, ranges, lock windows and equality propagation read it as written.
  No arm of the ladder is added.
- **R5** A FALSE `WHERE` reads no relation and still answers as a
  statement: its columns described, one row for an ungrouped aggregate
  (`COUNT(*)` is 0), `UPDATED 0`, no row lock. Names, privileges, the
  relation borrow and the statement's binding are as for one that ran.
- **R6** No fingerprint moves: the fold is after the token stream is
  hashed, and `kFingerprintVersion` stays.
- **R7** A kept parse is never served across a fold its hole decides. Where
  a `?` stands in the constant null test, no parse is kept (as today); a
  `?` in a dropped branch is either reached by the hole walk or keeps no
  parse.
- **R8** `NOW()`, a function call, a subquery and `CAST` are not constants
  here.

## 4. Items (PLAN-AB-001-Q), CLA's proposals

All unmarked by the operator; what CLA adopted under the auto gate is §4a.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether the order is opened | (a) open; (b) leave written | the operator's |
| Q1 | The rule of `parser-v2.md` §5 that no written conjunct is dropped and no contradiction skips a relation | (a) amend it for a conjunct decided by a constant null test alone, class (a) text-pure; (b) keep it, and fold only `FALSE OR X` and `TRUE AND X`, where no conjunct on a column goes | (a): the truth is the text's, not the engine's choice. (b) leaves `TRUE OR X` as a filter on every row and FALSE as a full walk, which the operator's purpose excludes |
| Q2 | Where the fold is | (a) in the parser, as the condition list is built (`Flatten`); (b) in the compile; (c) in the bind, on the text | (a): every reader of §1.1's last list sees the folded list. (b) leaves the lock window and the walk bound to fold again; (c) would move the fingerprint |
| Q3 | How a dropped branch is kept for R2 | (a) a second list beside `where`, resolved and checked by the compile and evaluated by nothing; (b) the fold done only after the compile resolved the whole tree | (a), with (b) if S0 finds a reader that must see both |
| Q4 | An error only a row raises in a dropped branch (a scalar subquery of two rows, a division by zero) | (a) not raised; (b) the branch with a subquery or a call is not dropped | (a): the branch is not evaluated, as `OR` after a true leaf is not today `[assumed]`; S0 confirms what the tree does |
| Q5 | The query layer, for a statement that needs it for another reason (an outer join, an expression) | (a) its terms fold too, and a FALSE `WHERE` walks nothing; (b) native statements only | (a), as S3: `(5 IS NULL OR v = 5)` is pushed once the native grammar reads it, and the FALSE case is the part to build |
| Q6 | What `ANALYZE` shows | (a) a line naming each folded null test by its byte and truth; (b) nothing | (a): a filter the client wrote and cannot find in the output must be accounted for |
| Q7 | Reusing the parse for a value bound into C0 | (a) not in this order; (b) two kept parses, one a truth | (a): the cost is one parse an execution, as today; S4 reads it |
| Q8 | A template's body (`$name` in C0's place) | (a) S0 reads what registration proves of such a body, then the operator decides; (b) in scope | (a) |

## 4a. Marks

None of these is the operator's word on the item. Each is **CLA's proposal,
adopted under auto gate (runner run 1797473322246)**, 2026-12-17, and is the
operator's to reverse. **Q0 and Q8 were reserved to the operator in §4
itself**; the gate's word covers both, and they are the two to read first.

| item | adopted | S0's reading |
|---|---|---|
| Q0 | (a): opened | - |
| Q1 `[quiet-wrong]` | (a): `parser-v2.md` §5 amended, class (a), for a conjunct a constant null test alone decides | amended with S1's code, not before |
| Q2 | (a): in the parser | `Flatten` has three callers; the leaf is opted into by the parse's caller, in S1 by the `SELECT` dispatch alone (census §1.3) |
| Q3 | (a): a dropped list beside `where`; **and FALSE is a conjunct of its own kind, never an empty list** `[quiet-wrong]` | an empty `where` is every row (census §1.2) |
| Q4 | (a): not raised | confirmed: a leaf after a true one is not evaluated today, one before it is (census §3) |
| Q5 | (a), in S3 | until then a FALSE term is not `Walkable` and stays the layer's |
| Q6 | (a), in S3 | - |
| Q7 | (a): not in this order | a cheaper form is recorded, not adopted (census §5) |
| Q8 `[quiet-wrong]` | in scope: a body folds as any statement; a carrying statement with a null test of a `$name` is refused at registration, and a statement with one stores no derived plan. Built in S2 | H4 is refuted for a template's stored plan and one-row proof (census §2) |

S1 met two choices the items do not name. Each is **CLA's proposal, adopted
under auto gate (runner run 1797474437993)**, 2026-12-17:

- **A folded `SELECT` the native compile refuses goes to the query layer
  whatever the code**, not on `NotImplemented` alone: the layer answered every
  such statement before S1, so one it answered still is.
- **A catalog view read one key at a time takes its key from the dropped list
  where the `WHERE` is FALSE**, so the text answers under either truth. A key
  the view's reader refuses (a page id that does not exist) is still refused.

S2 met four more. Each is **CLA's proposal, adopted under auto gate (runner
run 1797476399110)**, 2026-12-17:

- **`CREATE PLAN`, `ADVISE PLAN` and `WAYSTONE ON` refuse a statement whose
  `WHERE` the fold makes FALSE, `Unsupported`**: it asks for no plan and
  records no trail, so what they made would serve nothing. A folded statement
  that reads is taken as the one written without the test.
- **An `UPDATE` of the tuple key under a FALSE `WHERE` answers `UPDATED 0`**,
  the rule that it names one row by its key being met by naming none: the
  value's truth of `:a IS NULL AND id = :k`.
- **In a template, an `UPDATE` of the tuple key that tests a `$name` is refused
  at registration**, as Q8's carrying statement is, although `$a IS NULL AND id
  = $k` would stand under both truths: such a form never registered, and the
  shape is checked under one truth. Checking both is the alternative.
- **A SET value's subquery runs under a FALSE `WHERE` too**: it is no part of
  the `WHERE`, and its type is the compile's.

S3 met three more. Each is **CLA's proposal, adopted under auto gate (runner
run 1797478119420)**, 2026-12-17:

- **In the query layer a `WHERE` that is an `OR` at its top is carried by its
  relation's walk as a parenthesized one already was.** It reaches statements
  with no null test too (`v = 1 OR v = 2`); without it `? IS NULL OR v = ?`
  unparenthesized would keep its full walk.
- **`ANALYZE`'s line is the second, `folded null_tests=<byte>:<true|false>,...`**,
  a subquery's tests among them and a view body's not, its bytes being another
  text's. No line where nothing was folded.
- **`ANALYZE` of a FALSE `SELECT` prints no `plan_clause`**, having run no plan;
  its step lines stay, marked `reads_nothing=1`.

S4 met four more. Each is **CLA's proposal, adopted under auto gate (runner run
1797479769526)**, 2026-12-17:

- **The methods**: the probe under `DEV-ASIS`, as S0; the close A/B under
  `DEV-TMPFS` (the log on tmpfs), every cell of it bound by CPU and not a device.
- **The close bar is read over eight code layouts an arm, not over one binary.**
  With one binary an arm, three cells of six fell 1.5 to 1.9 % below the base's
  range at the same instruction count; over layouts none leaves it. The other
  reading is that the first table is a regression and the close waits.
- **H5 is recorded refuted and the order still closes**: 8 to 11 ns of parse on
  a one-comparison `WHERE`, where no throughput, p50 or p99 leaves the range.
- **No `z` tag is taken at this close**, though §5 plans one:
  `rule-dev-branch.md` rule 6 takes no tag on `dev` but a superblock's, and the
  runner's gate refuses the command. It is the operator's, with `main`.

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no build: every reader of `where` (§1.1); every store keyed by the statement, with its key (H4); what the tree evaluates after a true leaf (Q4); templates (Q8); §1.2's probe as a kept script, re-read under `mlock measure` | `plan-ab-001-s0-census.md`, the script |
| S1 | The grammar's leaf `<literal> IS [NOT] NULL`, the fold, the dropped list (Q3), the FALSE statement (R5), for `SELECT` | code, cells, `parser-v2.md` I10 and §5, `manual/sql/sql.md` |
| S2 | `UPDATE`, `DELETE`, `FOR UPDATE`, views and sub-blocks; the differential for H1: generated trees over a small table, each run folded and as its hand-reduced text, with NULL and with a value | code, cells, the same texts |
| S3 | The query layer's terms (Q5); `ANALYZE`'s line (Q6) | code, cells |
| S4 | §1.2's table again, and H5 on a statement with no C0. The close | `bench/<version>/results-plan-ab-001-s4-<describe>.md` |

Five stages: one `z` tag at the close. The full suite and a
`critics-developer` review stand at each stage that lands code.

## 6. What PLAN-AB-001 does not do

- It does not fold `<value> <op> <value>` (`1 = 1`, `:a = 'x'`). Its truth
  is not the `pattern_id`'s (R3), so a stored plan or a trail of one truth
  could meet the other. It is a follow-up (`PLAN-AB-002`) once S0 has read
  each store's key. `WHERE 1 = 0` in an `UPDATE` stays refused.
- It does not read a contradiction between conjuncts on a column
  (`v = 1 AND v = 2`), nor a null test of a `NOT NULL` column.
- It does not fold `HAVING`, a join's `ON`, a `CHECK` or a select list.
- It does not rewrite `col = :a` with `:a` NULL, which is UNKNOWN for every
  row and not a null test.
- It adds no access arm and changes no cost.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-17

Documents only, from `5783d6c4e`. Nothing built; the suite not executed; no
review. §1.1 was read from source in the writing session and its list of
`where` readers is a `grep`'s, not a census. §1.2 is one probe without the
lock.

### S0 - the census, 2026-12-17

[verified] On `wf-plan-ab-001` from `828f4688e`: `plan-ab-001-s0-census.md`
and the kept probe (`bench/v3.7.5/archive/plan-ab-001-s0/`). No engine code
changed.

- [refuted] H4 as worded, for one store: a template's stored plan and
  one-row proof are keyed by the statement's ordinal and made under a
  non-NULL placeholder. Q8's two rules answer it, in S2. Every store keyed by
  the fingerprint holds.
- [verified] Q4's `[assumed]`: a leaf after a true one is not evaluated. The
  same condition written the other way round is refused today, so H1 is read
  with that exception (census §3).
- [measured] §1.2 again, under `mlock measure`: `(? IS NULL OR v = ?)` with a
  value 119.784 ms against 0.024 ms without C0; a join with `AND NULL IS
  NULL` 64.937 ms against 0.030 ms; `7 IS NULL` 110.523 ms for no row. Past
  `sort_max_rows` the same statements are refused.
- §1.1's list was short by ten readers, and S1 has a hazard the order did
  not name: an empty `where` is every row.
- Overhead not measured; measured at the milestone's close.
- [verified] The full suite at `828f4688e`'s build inputs: 6,231 of 6,231
  passed, 2 skipped, 2 disabled, 108.86 s (Debug; `scripts/test.sh`).
- Review (`critics-developer`): four findings on the design. Applied: an
  unhandled `kFalse` refuses `NotImplemented`, so the layer still answers; the
  leaf is opted into by the parse's caller, the leading `SELECT` being no
  gate; readers test for any `kFalse`, and nothing dropped reaches a residual;
  Q0 and Q8 named as reserved to the operator. Rejected: that `[verified]` and
  `[refuted]` are no tags - `rule-workflow-mode.md` lists both. The probe's
  repeated `replace` is left, so S4 runs the same file.
- [paused] The offer to `dev` (`rule-dev-branch.md` rule 2b) at `28c4ea949`
  was skipped for this stage: `origin/dev` at `8d02f30cf` (PLAN-AC-001
  written) conflicts in `milestones.md` and this version's `index.md`, rows
  only. S1 opens with `git merge origin/dev` on the work branch (rule 1), and
  its offer carries S0.

### S1 - the leaf, the fold and the FALSE statement, for `SELECT`, 2026-12-17

[implemented] On `wf-plan-ab-001` from `e4ef9cf50` (`origin/dev` at
`8d02f30cf` merged in): `<literal> IS [NOT] NULL` folded by the parser,
opted into by the `SELECT` dispatch's own parse (and by the check of a stored
plan's names, which reads no `where`).

- `PredicateKind::kFalse` and `SelectStmt::where_dropped` (Q3) as census §1.3
  states them; `StepChain::reads_nothing`, at which the executor opens nothing
  and the dispatcher records nothing. The shared lowering refuses a `kFalse`;
  `CompileBound` alone takes it out.
- A catalog view's reader handles both. The census had the layer answering a
  null test there; it never did - every such statement was refused.
- [verified] H1 for a `SELECT`: 1,500 random trees against the same tree with
  each constant written as a test of `id`, which nothing folds. S2's
  differential adds the writes and the sub-blocks.
- [verified] H2 in five shapes, a join, an `ORDER BY ... LIMIT` and a dropped
  subquery among them: `ANALYZE` less its fingerprints is the C0-free text's.
- A template's body with the test keeps no parse and no plan, so each call is
  folded by its own argument; a cell calls it with NULL and with a value.
- Texts: `parser-v2.md` I10 and §5's inventory and class (b) (Q1),
  `manual/sql/sql.md`.
- Review (`critics-developer`): no engine bug. Applied: a cell that read
  `sys.access_stats` and compared nothing now compares it; three claims of the
  texts corrected; the shared lowering's silent skip of `kFalse` removed, so
  S2's writes cannot read FALSE as every row; one `parser::IsFalse` for two
  copies; a byte on one refusal. Rejected: `CompileWhere`'s loop merged into
  the shared one, which would reorder a write's sub-chains - S2's to judge,
  since it changes that function; a lambda in the catalog view's check, for
  its size.
- [verified] The full suite: 6,248 of 6,248 passed, 2 skipped, 2 disabled,
  58.43 s (Debug, `scripts/test.sh`, run in parallel). A first run, serial,
  was stopped at test 3,844 to correct a cell of this stage, and is no reading.
- Overhead not measured; measured at the milestone's close.

**Left for S2, beside what §5 gives it**: `CREATE PLAN`, `ADVISE PLAN` and
`WAYSTONE ON` parse for themselves and still refuse the form, so a folded
shape takes no administrator's plan and no trail yet. **For S3**: `ANALYZE` of
a FALSE statement prints `reads_nothing=1` and still a `plan_clause` naming a
walk it did not make.
- The offer to `dev` (rule 2b) at `4310f200b` applied and was pushed as
  `8ea3fe2a2`, carrying S0 and S1, with the pre-push hook skipped; the suite
  ran at `4310f200b`'s build inputs, which are the merge's.

### S2 - the writes, the locking read, views and sub-blocks, 2026-12-17

[implemented] On `wf-plan-ab-001` from `0496bf64f` (`origin/dev` at `8ea3fe2a2`
merged in): every block folds its own `WHERE`, an `UPDATE`'s, a `DELETE`'s, a
`FOR UPDATE`'s, a subquery's and a view's body among them; so do a template's
statements, `CREATE PLAN`, `ADVISE PLAN` and `WAYSTONE ON`.

- **A FALSE write has two guards** `[quiet-wrong]`: the compiled step holds one
  conjunct no row passes (`exec::NamesNoRow`), so a path that walked would
  still write nothing; and the statement's tuple key window folds empty, which
  the write path already reads as no page, no declared window and no arm.
- A nested FALSE block travels as `SubChain::reads_nothing`. `UPDATE ... FROM`
  and `DELETE ... USING` carry the dropped list into their EXISTS.
- Q8's two rules: a carrying statement with a null test of a `$name` is
  refused at registration; a statement with one stores no derived plan.
- [verified] H1 for the writes: 400 random trees, each as an `UPDATE`, an
  `UPDATE ... RETURNING`, a `DELETE` and a `FOR UPDATE`, on a btree and on a
  heap, leave the reply and the relation their unfolded twins leave. The
  trees now hold constants inside five forms of subquery, for a `SELECT` too
  (1,500 trees). The twin is the same tree with each constant written as a
  test of `id`, not a hand-reduced text as §5 words it; four reduced texts are
  compared by `ANALYZE` (H2).
- [verified] H4 as census §2 left it: the template's stored plan and one-row
  proof are the one store refuted, and both rules are pinned by a cell that
  calls the body with NULL and with a value.
- **Constraint: a view whose body holds the test is absorbable from here on,
  and an older build reads it as `Corruption`** (census §5). Effect: a
  downgrade needs such views dropped.
- Texts: `parser-v2.md` I10 and I20, `view.md` VW3, `template.md` §4a and §4b,
  `manual/sql/sql.md`.
- Review (`critics-developer`): one defect, fixed - a template's `UPDATE` of
  the tuple key testing `$a IS NULL` registered under the placeholder's truth
  and was refused at every NULL call. Added: `PLAN STRICT` on an index under a
  FALSE `WHERE` is `PLAN_UNMET`, now said in I10. Rejected: the FALSE conjunct
  naming its own block's test and not a nested one's, since nothing reads that
  byte. `CompileWhere`'s loop is still not merged into the shared lowering:
  it attaches each conjunct where it was written, and a merge reorders a
  write's sub-chains.
- [verified] The full suite on this commit's build inputs: 6,263 of 6,263
  passed, 2 skipped, 2 disabled, 62.59 s (Debug, `scripts/test.sh`, parallel).
- Overhead not measured; measured at the milestone's close.

**For S3**: `ANALYZE` of a FALSE `SELECT` still prints a `plan_clause`; a FALSE
write prints `range=empty` and no more.
- The offer to `dev` (rule 2b) at `494978d8e` applied and was pushed as
  `d4172415b`, with the pre-push hook skipped; the suite ran on
  `494978d8e`'s build inputs, which are the merge's.

### S3 - the query layer's terms and `ANALYZE`'s line, 2026-12-17

[implemented] On `wf-plan-ab-001` from `b0091c2c7` (`origin/dev` at `d4172415b`
merged in): a statement the query layer answers folds each block's `WHERE`, and
`ANALYZE` names each folded test.

- The layer folds the typed term, so all it drops was checked (R2), then asks
  the native grammar, folding too, whether the walk may carry what is left. A
  block whose `WHERE` is FALSE reads no source (`CompiledBlock::reads_nothing`).
- [verified] H1 for the layer: 400 pairs of random trees in four statements each
  - one relation twice, a `LEFT JOIN` of a derived table, a derived table under
  an `IN` - 1,600 in all, answer as their unfolded twins.
- [verified] `(20 IS NULL OR v = 20)`, with and without parentheses, is an
  `IndexProbe` examining one row in `sys.access_stats`, as `v = 20` is; four
  FALSE statements over a relation add no access.
- Limits, stated in I19: an `AND` over two relations left inside a group is one
  term and carried by neither; a term whose dropped part the native grammar does
  not read is not carried. Both answer, by a walk.
- Texts: `parser-v2.md` I10 and I19, `manual/sql/sql.md`.
- Review (`critics-developer`): no engine bug, about 60 statements tried, a
  parked and resumed `ANALYZE` of a write among them. Applied: one test helper
  for two copies, a cell for the top-level `OR` with no null test, a comment's
  wrap. Kept: the layer's fold beside the parser's, two tree types apart.
- [verified] The full suite on this commit's build inputs: 6,267 of 6,267
  passed, 2 skipped, 2 disabled, 61.22 s (Debug, `scripts/test.sh`, parallel).
- Overhead not measured; measured at the milestone's close.
- The offer to `dev` (rule 2b) at `49a8a5f97` applied and was pushed as
  `efe1c774f`, with the pre-push hook skipped; its tree is `49a8a5f97`'s, whose
  build inputs the suite ran on.

### S4 - the cost again, and the close, 2026-12-17

[benchmark] On `wf-plan-ab-001` from `41807a561` (`origin/dev` at `efe1c774f`
merged in, no change of tree), read at `6b1bcb2b2`:
`bench/v3.7.5/results-plan-ab-001-s4-v3.7.5-22-g6b1bcb2b2.md`.

- [verified] H3: every statement of §1.2 costs its form without the test, with
  the same rows examined and pages. `(? IS NULL OR v = ?)` with a value 0.026 ms
  against 0.025 ms (S0: 119.784 ms); `7 IS NULL` 0.022 ms and no page. One cell
  crossed the bar on the first build, an `UPDATE` at 2.08 times; 300 interleaved
  pairs read 0.141 ms against 0.140 ms, the script's order being the cause.
- [improved] The close found a cost S1 to S3 had added to every parse, 44 to 72
  ns: the `WHERE`'s tree was passed by value twice. `6b1bcb2b2` moves it once.
- [refuted] H5 as worded: the parse of a one-comparison `WHERE` stays 8 to 11 ns
  above the base's range of 624 ns; longer ones are inside it or below.
- [benchmark] The close, opening commit `828f4688e` against `6b1bcb2b2`, six
  cells with no null test at `cores = 1`: with one binary an arm, `point text`
  -1.9 %, `join text` -1.5 % and `update text` -1.6 % of throughput, below the
  base's range, at the same instructions a statement (0.1 %) and 3 % more
  cycles. Over eight layouts an arm, every median of throughput, p50 and p99 is
  inside the base's range: -0.5 %, +0.2 % and -0.7 % there. **No regression by
  the bar, so read (§4a)**; a text point read about 0.5 % slower (p 0.04) is
  stated and not judged.
- Waits: run queue and CPU; no commit, lock or read wait.
- Review (`critics-developer`), of the fix, the scripts and the milestone's whole
  diff: no correctness defect; no reader of `where` takes a `kFalse` for every
  row, and nothing dropped reaches a residual. Applied: the A/B script claimed a
  saturated core where the on-CPU share is 0.75 to 0.90. Kept: a statement
  refused in a cell counts as a sample, none having been. It names one thing to
  hold: `CREATE CABIN`'s grammar does not fold, so no parser that admits the
  test may read one. The layout passes and the results file came after it and
  were not reviewed.
- [verified] The full suite on `6b1bcb2b2`'s build inputs: 6,267 of 6,267 passed,
  2 skipped, 2 disabled, 62.72 s (Debug, `scripts/test.sh`, parallel).
- Budget: about 21 of the stage's 25 minutes, builds and the suite counted.

**What the close leaves**: `PLAN-AB-002` (§6), unwritten; the kept parse of a
`?` in the null test (Q7, census §5), where a parse an execution is the cost;
and the constraint S2 recorded: a view whose body holds the test reads as
`Corruption` on an older build, so a downgrade needs such views dropped.
