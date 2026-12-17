# Work order PLAN-AB-001 - a `WHERE`'s constant null test folded: `:a IS NULL` decided before the compile, so it costs no walk and no filter

Status: **WRITTEN 2026-12-17, not opened.** New letters in `PLAN`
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

All unmarked.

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
