# GB-S0 hole census: FQ §6.1's hole table against the compiler

Read-only source census. Worktree `wf-gb` at `4cefe2534`. Nothing was built or run;
every claim is `[source-read]` at the `path:line` beside it. Paths are relative to the
worktree root. Abbreviations: `sc` = `src/exec/step_compiler.cpp`, `cd` =
`src/server/command_dispatcher.cpp`, `kc` = `src/exec/kept_chain.cpp`,
`rc` = `src/exec/row_codec.cpp`, `sch` = `include/kds/exec/step_chain.hpp`.

Verdicts: **(P)** the literal is left as written in the compiled structure and is found
by its source byte (`AstValue::byte_offset`); **(T)** the compile transformed it (how is
stated), so a positional patch of the value would be wrong. **(S)** is a third class the
FQ table does not name: the literal's *value decides the shape* of the compiled form
(which arm, which kind, a refusal), so even a (P) site is patchable only while the new
value stays in the same class.

## 0. Facts every kind shares

### 0.1 What one lowered comparison does to its literal

| step | effect on the literal | evidence |
|---|---|---|
| `LowerComparison` copies `cond.val` into `StepPredicate::rhs.literal` | copy, byte kept | `sc:468-469`; `BETWEEN` gives two predicates from `val` / `val_high`, `sc:433-446` |
| `CoercePredicate` -> `CoerceLiteralToColumn(lhs, pred.rhs.literal)` **in place** | depends on the column type, below | `sc:260-278` |
| column `int8/16/32/64`, `uint64` | **left as written** (`kInt`); only refusals: non-integer `InvalidArgument`, wrapped literal `OutOfRange`, uint64 range `OutOfRange` | `rc:829-847`, `rc:682-685` |
| column `bool` | left as written; refused unless `0` or `1` | `rc:848-852` |
| column `char` / `varchar` | left as written (`kStr`) | `rc:853-858` |
| column `date` | **(T)** string parsed to epoch day: `val.type = kInt; val.int_val = days; val.str_val.clear(); val.raw_int_text.clear()` | `rc:701-707` |
| column `timestamp` | **(T)** string parsed to epoch micros, same rewrite | `rc:721-727` |
| column `decimal` | **(T)** int or string parsed and scaled: `val.type = kDecimal; val.int_val = unscaled; val.scale = scale; ...clear()` | `rc:769-780` |
| column `decimal128` | **(T)** as decimal, `kDecimalWide`, `dec_hi` set | `rc:806-820` |
| `LIKE` pattern | not coerced, left as written | `sc:471-475` |
| function conjunct's literal (`DATE(ts) = '...'`) | **(T)** coerced to the call's result type (date/timestamp); and the predicate embeds the statement's constants: `out.context = ContextOf(scope)` (`NOW()` frozen at compile) | `sc:355`, `sc:408-415`, `sch:493-494` |

In every case `byte_offset` survives (the coercion never writes it), so a coerced
literal is still *found* by its byte; what is lost is that the bound value can be
copied in. A coerced site needs the coercion re-run on the bound value, not a copy.

### 0.2 Copies a compile makes of one literal

| copy | where | byte kept? | evidence |
|---|---|---|---|
| the residual's own conjunct | `Step::residual[r].rhs.literal` | yes | `sc:3811-3813` |
| equality / bound propagation across a join-key class | a new `StepPredicate` on another step: `derived.rhs = p.rhs; derived.derived = true` (whole `Operand` copied, byte included; only across an identical `(type_val, len)` descriptor) | yes | `sc:984-992`, descriptor guard `sc:983`, comment `sc:900-903` |
| `kLookup`'s key | `step.key = candidate` (copy of the residual's `Operand`) | yes | `sc:3972-3975` |
| column Cabin probe | `probe.value = pred.rhs.literal` | yes | `sc:1963-1964` |
| embedded-probe operand (EB-S2) | `operand.literal = *lit` in `Step::from_row.embedded` | yes | `sc:1349-1352`, `sc:4032-4034` |

### 0.3 Encodings a compile makes of a literal (never patchable by position)

| encoding | where it lands | evidence |
|---|---|---|
| index bound bytes | `IndexProbe::low` / `high`, `EncodeIndexKeyColumn(col, *value, probe.low.subspan(at, width))` | `sc:1491-1509`; "Encoded here, at compile time" `sch:364-374` |
| value list on an index column | per-item bytes, `stable_sort` + `unique`, then `KeySet::bounds` | `sc:1521-1550` |
| value list on the tuple key | `KeySet::items` = `{uint64 key, leaf}`, `stable_sort` by key, `unique` | `sc:1052-1068` |
| tuple key range | `RangeBounds{low, high}` as `uint64`, with `> a` folded to `a + 1`, `< b` to `b - 1`, a missing end to `1` / `kMaxKeystoneId` | `sc:1119-1128`, `sc:1145-1151` |
| embedded key's code | `EmbeddedKeyWindowOf(schema, prefix, low, high)` -> `{lo, hi}`; `lo == hi` becomes `step.key` with a literal the compile built: `id.literal.type = kInt; id.literal.int_val = embedded->lo` (**no `byte_offset`**) | `sc:1307-1326`, `sc:4038-4047` |
| hashed key's home | `step.index->home = HashedKeyHomeOf(rel, ...)` | `sc:4067-4077`, `src/exec/hashed_key.cpp:81-92` |
| correlated index probe's literal prefix columns | encoded into the templates at compile | `sc:1876-1944` (encode inside), `sch:839-845` |
| expression-Cabin cover | `CabinProbe::cover` = a pair of `int64` keys | `sch:289-294`, `sc:2091-2148` |

### 0.4 Where a literal's value is shape (S)

| condition on the value | effect | evidence |
|---|---|---|
| tuple key literal negative, non-integer, or wrapped | no `kLookup`: the step stays a walk | `sc:1003-1013`, `sc:3963-3972` |
| tuple key range inverted (`low > high`), or `id < 0` | no `kRange` | `sc:1125`, `sc:1150` |
| a value the index key encoder refuses | the index is declined for the step; next arm or the walk | `sc:1494-1508`; list item `sc:1527` |
| `NULL` in a value list | item left out of the set | `sc:1523`, `sc:1045-1046` |
| embedded key value that does not encode | no window | `sc:1325` |
| administrator's plan variant | chosen from the statement's arguments at every compile: `managed->Choose(plan->statement, plan->arguments)` | `sc:3359-3362` |
| `join_order = planned` cost model | prices a two-sided range by its width and a key set by its item count | `src/exec/join_order.cpp:178`, `:187-194` |
| `planned`'s memo | keyed by `arg_hash` | `sc:3545-3557` |
| a literal out of its column's class | compile refusal (`OutOfRange`, `InvalidArgument`) that a patch would skip | `rc:682-685`, `rc:829-852` |

## 1. Point read (tuple key equality; `exec::Compile`, `kLookup` / `kProbe`)

Compile entry `exec::Compile` (`sc:2654`) -> `CompileBlock` (`sc:3013`) -> `CompileBound`
(`sc:3715`). The form is a `StepChain` (`sch:1080`): `steps`, `projection`,
`column_names`, `projection_types`, `limit`/`offset` (`sc:4411-4412`), `sort_keys`.

| literal site | lands after compile | P/T | evidence |
|---|---|---|---|
| `id = <lit>` on the tuple key, relation `key_form` issued | `step.residual[r].rhs.literal` and its copy `step.key->literal` | **P**, both occurrences | `sc:3972-3975`; EU patches both, `kc:120-131`, `kc:133-154`, `kc:216-225` |
| `<int64 col> = <lit>` residual beside the key | `step.residual[r].rhs.literal` | **P** | `rc:829-847`; `kc:144-147` admits `int64` only |
| the same key literal propagated to a joined step | derived conjunct, then that step's `key` | **P**, found by byte | `sc:984-988`; `kc:36-39` |
| residual on `date` / `timestamp` / `decimal` column | coerced in place | **T** (re-coerce) | section 0.1; EU declines: `kc:144-147` |
| residual on `char` / `varchar`, `int8/16/32`, `bool`, `uint64` | left as written | **P in source**, but EU does not patch it (`kc:144-147`; `Serve` writes only `int_val` and `raw_int_text`, `kc:223-224`) | `rc:829-858` |
| embedded primary key pinned whole | `step.key` literal with `byte_offset == 0` | **T** | `sc:4038-4044`; `kc:121-123` |
| value out of class (key outside `[1, 2^48-1]`, non-integer, wrapped) | shape | **S** | `kc:80-83`, `kc:205-207` |

**FQ row: holds**, and is narrower than it reads in three ways:
- on a relation whose `key_form` is not issued (embedded or hashed) **no chain is kept at
  all**, not just "an embedded key's code is never patched": `kc:116-119`;
- a chain with any of `key_set`, `range`, `cabin`, `index`, `build`, `sub_chains`,
  `fn_residual`, `bool_residual`, `from_row`, `hoisted`, `aggregate` is not kept:
  `kc:89`, `kc:110-115`;
- every hole must be covered by a slot, else nothing is kept: `kc:156-160`.

## 2. Index read (index step, equality prefix, residual; `KeySet`; range bounds)

Form: `Step::index` (`IndexProbe`, `sch:345-396`), optional `Step::key_set`, the
residual. Chosen by `LiteralIndexChoiceOf` (`sc:2185`) -> `IndexProbeOf` (`sc:1566`) ->
`IndexChoiceOver` (`sc:1432`).

| literal site | lands after compile | P/T | evidence |
|---|---|---|---|
| equality-prefix literal, as the access hint | **encoded** into `IndexProbe::low` and `high` at offset `at`, `width` bytes | **T** | `sc:1491-1509` |
| the same literal in the residual | `step.residual[r].rhs.literal`, by section 0.1's type rule | P for int/char/varchar/bool, T for date/timestamp/decimal | `sc:3811-3813`, section 0.1 |
| range bound after the prefix (`>=`/`<=`, or strict/open under `BoundEnds`) | encoded into `low` / `high` of the next key column | **T** | `sc:1453-1457`, `sc:1491-1509`; bound picked by `BoundsOnColumn` `sc:1253-1279` |
| value list on a prefix column | encoded per item, sorted, deduplicated, into `KeySet::bounds`; items carry only a leaf index | **T** | `sc:1521-1550` |
| hashed primary key pinned whole | `IndexProbe::home` (hash of the coerced values) | **T** | `sc:4067-4077` |
| ordered index walk seeded by a bound (CV) | encoded by the same `IndexChoiceOver` | **T** | `sc:1730-1735` |
| a value the encoder refuses | index declined | **S** | `sc:1494-1508` |

**FQ row contradicted in one cell.** "a hole is patched into: an equality prefix literal
left as written `[design]`" - the source leaves it as written only in the *residual*; the
copy the executor descends by is bytes in `low`/`high` (`sc:1499-1506`), and the
executor reads those bytes (`src/exec/step_vm.cpp:1564`, `:1625-1636`, `:1684`). A kept
index read must re-encode each hole's column into `low` and `high` (the offset and
width are `f(index, column)`, `sc:1481-1509`) *and* patch the residual, and must
re-check that the encoder accepts the value. The "never patched" cells hold: a value
list is `[source-read]` as transformed (`sc:1532-1536`); a range bound is settled as
**T, encoded** (`sc:1491-1509`), which answers "until S3 shows how the compile writes it".

## 3. A join on a key

Order: `CompileBlock` compiles the written order (`sc:3140-3168`), then asks, in rank:
the administrator's plan (`sc:3359-3408`), written order under `join_order = written`
or one relation (`sc:3413`), the descent skip (`sc:3420-3425`), the captured table under
`fixed` (`sc:3454-3456`, key = fetch id + relation oids, no literal), the pinned
statistics and the search (`sc:3506-3537`), `planned`'s memo (`sc:3545-3557`). Steps are
built by `CompileBound` per order.

| literal site | lands after compile | P/T | evidence |
|---|---|---|---|
| outer `id = <lit>` | outer step's residual + `key` | **P** | `sc:3972-3975` |
| the join key itself (`ON a.b_id = b.id`) | `kProbe`, `step.key` = a column operand; no literal | n/a | `sc:3977-3984` |
| equality propagation of the outer literal onto a joined column | derived residual conjunct on the other step, byte kept; may become that step's `kLookup` key | **P**, found by byte | `sc:984-992`, `sc:3972-3975` |
| lower/upper bound propagation (CB-S1) | derived `>=`/`<=`/`>`/`<` conjunct, byte kept; then **folded** into `RangeBounds` or encoded into an index bound of the joined step | residual copy **P**; the bound it feeds **T** | `sc:946-997`, `sc:1107-1151`, `sc:1491-1509` |
| a propagated equality that enters the joined step's index | encoded into that step's `IndexProbe::low/high` | **T** | `sc:4048-4062`, `sc:1491-1509` |
| literal prefix of a correlated index probe (literal + join key) | encoded into the templates | **T** | `sc:1876-1944`, `sch:839-845` |
| embedded key pinned by an outer row with a literal column | `from_row.embedded` operand literal, as coerced | P (int) | `sc:1349-1352` |
| any literal under an enabled administrator's plan | may choose the variant (order, pins) | **S** | `sc:3359-3362` |
| a range's width, a list's size under `planned` | prices the order | **S** | `join_order.cpp:178`, `:187-194` |

**FQ row: one cell resolved against its hedge.** "never patched: a literal the compile
copied into a derived conjunct, until S3 shows it is found by its byte" - it **is** found
by its byte: the derived conjunct takes the whole `Operand` (`derived.rhs = p.rhs`,
`sc:987`), and EU already relies on it (`include/kds/exec/kept_chain.hpp:36-39`,
`kc:133-154`). What stays unpatchable is not the derived conjunct but what a derived
conjunct is then *encoded* into (a range, an index bound), and a kept join is only
value-free where its order is: under `fixed` with a captured order or a chain of
descents alone, with no plan enabled. EU's `Key` carries `join_order` and both budgets
for this reason (`kept_chain.hpp:65-73`).

## 4. Keyed update, and its `RETURNING`

Path: `UpdateInner` (`cd:14863`) -> `ParseKeepingShape` (`cd:9093-9117`, a kept parse is
`Materialize()`d) -> `UpdateParsed` (`cd:15726`). **There is no single compiled object**;
what the statement computes before its walk:

| computed | reads | value-dependent? | evidence |
|---|---|---|---|
| relation oid, `TableAccess`, `CheckWriteAdmission` | catalog | no | `cd:15737-15765` |
| `CompileAssignments` -> `std::vector<CompiledAssignment>` | catalog + SET list | see below | `cd:15791`, `sc:2677-2782` |
| `values[i] = stmt.assignments[i].val` for a bare literal | **the AST**, not the compiled entry | yes (P) | `cd:15802-15807`; `CompiledAssignment::expr` null for a bare literal, `include/kds/exec/step_compiler.hpp:288-289` |
| `CompileWhere` -> one `Step`, always `kind = kScan` | catalog + WHERE | residual by section 0.1 | `cd:15813-15816`, `sc:2814-2816`, `sc:2853` |
| Cabin witness, SET read mask, Transition and FK assignment lists | catalog + shape | no | `cd:15846-15887` |
| FK forward hoist `ResolveForeignKeyParents` | `compiled[i].constant` | **per call** (takes locks, descends the parent) | `cd:15901-15914` |
| `DeclaredWriteBorrow(ta, stmt.where)` | **the AST's WHERE** | **T**: folded into `LockKey::Range(oid, lo, hi)` | `cd:15939-15940`, `cd:17720-17753` |
| `StatementWritePlan(...)` (administrator's plan, variant by arguments) | plan table + arguments | **S** | `cd:15949`, `cd:13661-13675` |
| `walk.BoundBy(FoldTupleKeyWindow(ta, stmt.where), pin)` | **the AST's WHERE** + `WriteEmbeddedWindowOf` | **T**: folded to a `[lo, hi)` window | `cd:15952`, `cd:17643-17718`, `cd:15394-15413` |
| `WriteKeyOf` (in `WriteWalk::PointKey`) | the `Step`, at walk time | **T** but re-derived per execution: `TupleKeyBound(pred.rhs)` or the embedded code | `cd:15370-15375`, `sc:2871-2884` |

| literal site | lands | P/T | evidence |
|---|---|---|---|
| `WHERE <tuple key> = <lit>` | `Step::residual` (left as written); the key is **not stored**, `WriteKeyOf` reads it off the residual each run | **P** in the Step; the `uint64` key is derived, cheap | `sc:2853`, `sc:2873-2877` |
| the same literal, second reader | the AST, read by `FoldTupleKeyWindow` / `DeclaredWriteBorrow` | must be patched (or re-folded) too | `cd:17658-17681` |
| embedded key pinned whole | `WriteKeyOf` returns the encoded id | **T** (re-derived from the Step) | `sc:2878-2882` |
| `SET col = <bare literal>` | `Assignment::val` in the AST -> `values[i]`; typed per row at the encode (`EncodeAssigned`) | **P** | `cd:15805`, `cd:16182` |
| `SET fk_col = <bare literal>` | also `CompiledAssignment::constant = a.val` (a copy, as written) | **P**, but its consumer is the per-call FK hoist | `sc:2749-2752` |
| `SET fk_col = <constant expression>` | `constant` = `EvaluateSetExpression(...)`, folded | **T**: "`} else if (auto folded = EvaluateSetExpression(*entry.expr, {}, StatementContext{}); folded.ok()) { entry.constant = std::move(folded.value());`" | `sc:2773-2775` |
| literal operand in a SET expression | `TypedSetExpr::literal` (`n->literal = e.literal`), then `CoerceInto` the type its context gives: integer into an integer type is left as written with a fit check; integer/numeric/string into decimal, string into date/timestamp are coerced in place | **P** for int-into-int and string-into-text; **T** otherwise; class check is **S** | `src/exec/set_expr.cpp:411-427`, `:434-489` |
| scalar subquery in SET | run once, its answer a constant of the tree | per call | `cd:15783-15789`, `include/kds/exec/set_expr.hpp:113-116` |

**`RETURNING`** is not part of the write's compile. `WithReturning` (`cd:14175`) runs
after the write: it **parses the statement again or materializes the kept parse again**
(`cd:14181-14182`), resolves the relation and `InitTableAccess` again
(`cd:14209-14214`), types each item with `exec::TypeQueryExpression` over the live
columns (`cd:14245-14280`), reads the rows from the transaction's trail
(`cd:14286-14292`) and evaluates each item per row (`cd:14317`). An item is an
expression, so it can carry literals (`RETURNING v + 1`); a `?` there is not reached by
the bind's walk and the parse is then not kept (`include/kds/parser/kept_parse.hpp:34-37`,
`src/parser/kept_parse.cpp:84-87`: `Body(UpdateStmt&)` walks assignments and WHERE only).
A kept form for it would hold: the typed items, the field descriptions and wire types -
all `f(catalog, statement text)`, no hole.

**FQ row: holds with two corrections.** (1) "the form carries ... `WriteKeyOf`'s key":
the source keeps no such key; it is recomputed from the `Step` each run (`cd:15372`),
so the form should carry the `Step` and re-derive. (2) the row omits the two readers of
the **AST's** WHERE (`FoldTupleKeyWindow`, `DeclaredWriteBorrow`) and the bare
literal's `Assignment::val`: a kept update that patches only the `Step` and
`CompiledAssignment` leaves the lock window and the SET value on the old values -
`[quiet-wrong]`. The foreign-key `constant` cell holds for an expression (`sc:2773-2775`);
for a bare literal it is a copy as written (`sc:2752`).

## 5. Index update (DU's index arm)

Same statement path as section 4. The arm is chosen and its keys collected **per
execution**, inside `WriteWalk::WriteByKeys` (`cd:15236-15327`):

| piece | compiled or collected | evidence |
|---|---|---|
| `CompileWhere`'s `Step` | compiled per statement (keepable, residual by section 0.1) | `cd:15813-15816` |
| unique key named whole: `WriteIndexKeyOf` encodes the key bytes from the residual's literals | derived per run (**T**: `EncodeIndexKeyColumn` into `out.key`) | `cd:15273-15276`, `sc:2897-2928` |
| index the WHERE enters: `WriteIndexArmOf` = `IndexProbeOf(..., with_lists=true, only)` -> probe bounds and `KeySet` | derived per run (**T**, section 0.3) | `cd:15314-15317`, `sc:2930-2947` |
| the tuple keys the entries name | **collected per call** by reading the index: `UniqueKeyRun`, `IndexArmKeys`, `KeystoneWindowKeys` | `cd:15277-15278`, `cd:15295-15297`, `cd:15318-15322` |
| rank against the tuple key range | `WriteRangeOutranksIndex` | `cd:15303-15306`, `sc:2949-2953` |

**FQ row: holds** ("collected per call, so only the compile is kept"). Its "a hole is
patched into: the index prefix literal `[design]`" is true only of the residual; the
probe the arm descends by is re-encoded from the residual on every run already, so
patching the residual (where its column type leaves the literal as written) is
sufficient *for the arm*, and the AST readers of section 4 still apply.

## 6. Keyed delete

`DeleteInner` (`cd:20267`): `ParseKeepingShape` (`cd:20272`), relation resolve and
`TableAccess` (`cd:20280-20291`), `CheckWriteAdmission` (`cd:20299`), `CompileWhere`
(`cd:20305-20308`), `WriteWalk` (`cd:20314`), `DeclaredWriteBorrow(ta, stmt.where)`
(`cd:20328`), `StatementWritePlan` (`cd:20330`), `BoundBy(FoldTupleKeyWindow(...))`
(`cd:20333`). Per row inside the walk, not before it: Transitions, the reverse FK check
`CheckNoChildrenBeforeDelete`, the assertion departure (`cd:20388-20420`, by offset from
`cd:20345`).

| literal site | lands | P/T | evidence |
|---|---|---|---|
| `WHERE <tuple key> = <lit>` | `Step::residual`; key re-derived by `WriteKeyOf` | **P** | `sc:2853`, `sc:2873-2877` |
| the same, in the AST | `FoldTupleKeyWindow`, `DeclaredWriteBorrow` | must follow the patch | `cd:20328`, `cd:20333` |
| other WHERE literals | residual, section 0.1 | by type | section 0.1 |

**FQ row ("per call until measured") states no cell to contradict.** The compiled part
is the update's less `CompileAssignments`; nothing else is computed before the walk.

## 7. `INSERT ... VALUES` (single row)

`InsertInner` (`cd:9119`) -> `ParseKeepingShape` (`cd:9121`) -> `InsertParsed`
(`cd:9285`) -> `InsertOneRow` (`cd:10088`). **No compiled structure exists**: every step
works on the AST's rows.

| step | depends on | evidence |
|---|---|---|
| relation resolve, `TableAccess`, `CheckWriteAdmission` | catalog (keepable) | `cd:9322`, `cd:9352`, `cd:9368` |
| KWP load's described oid + column-set digest | catalog | `cd:9405-9413` |
| column list -> target columns (`InsertTargetColumns`, `NormalizeListedInsertRows`) | catalog + list (keepable as a position map) | `cd:6917`, `cd:7008`, `cd:7097-7101` |
| positional shape (`NormalizeInsertRows`): full vs short form, **a `NULL` tuple key value means "issue an id"** | catalog + row length + **the key value's NULL-ness (S)** | `cd:7102-7110`, `cd:7147-7155` |
| VALUES expressions: `TypeSetExpression` then `EvaluateSetExpression`, written back into the row | typing = catalog + shape (keepable); the fold is the values' (**T**) | `cd:6963-6988` |
| `ON CONFLICT` arbiter | catalog + statement | `cd:9450-9455` |
| FK forward hoist `ResolveForeignKeyParents` over every row | values, locks, parent pages (per call) | `cd:9503-9512` |
| named key -> `KeystoneIdOf(key)`, range refusal | value | `cd:10148-10156` |
| embedded key: `EmbeddedRowId` encodes the id from the key columns' values | value (**T**) | `cd:10179-10187`, `cd:13181` |
| hashed key: `HashedKeyHomeOf` from the values as written | value (**T**) | `cd:10187-10191` |
| FK per-row answer, Transition initial-state check | values | `cd:10209-10230` |
| unique keys `UniqueKeysOf` + `CheckUniqueKeys` | values, locks, index pages | `cd:10241-10247` |
| assertion admission and reservation | values, registry | `cd:10249-10276`, `cd:10645` |
| `EncodeRow` (the type gate and coercion of every value) | values | `cd:10308-10312` |
| id issue `AllocateRowId`, placement, Cabin witness, index maintenance | values + pages | `cd:10498`, `cd:10608`, `cd:10629` |

Keepable (catalog only): the relation's `TableAccess` binding, the column-list position
map, the VALUES expressions' typed trees, the arbiter, which of FK / Transition / unique
/ assertion / Cabin hooks exist. Per call: every value, the key form's id or home, every
check. **FQ row ("per call until measured"): nothing to contradict**; the source adds
that there is no compile step to keep - the saving would be name resolution and
expression typing only.

## 8. `SELECT ... FOR UPDATE` by tuple key or unique key (DC)

`HandleSelect` routes a statement carrying a lock clause to `HandleLockingRead`
(`cd:12471`, `cd:12476`), which refuses `ANALYZE` and a pinned caller (`cd:12489-12497`),
applies DC-R7's gates and calls `RunLockingRead` (`cd:12573`, `cd:16523`). **It never
calls `exec::Compile` and never reaches `kept_chain::CompileOrServe`.** It runs:
`BeginWrite` (`cd:16531`), relation resolve + `CheckViewReads` + the views' and the
relation's borrow positions (`cd:16543-16558`), `InitTableAccess` (`cd:16559`),
**`CompileWhere`** (`cd:16567-16570`), **`CompileSelectList`** (`cd:16572`), then the
write's walk: `WriteWalk` (`cd:16593`), `DeclaredWriteBorrow` on the WHERE as the
relation's (`cd:16600-16602`), `BoundBy(FoldTupleKeyWindow(...))` (`cd:16603`), the
arms of `WriteByKeys` / `PointKey`, each row claimed in `U` (`cd:16618-16625`).

A kept form would hold: the `Step` of `CompileWhere` (residual by section 0.1), the
`SelectList` (`projection`, `names`, `types`, `type_mods`: `f(catalog, select list)`, no
literal - `include/kds/exec/step_compiler.hpp:249-258`), the relation oid and the borrow
declarations (the views it came through included), and - as for an update - a way to
re-fold the tuple key window and the declared range from the patched values. Literal
sites and verdicts are section 4's WHERE rows exactly. GB §3.4 lists "the `FOR UPDATE`
read included" under the point read's *chain*; **the source contradicts that grouping**:
a locking read has no chain, so EU's kept chain cannot serve it and it is a
`CompileWhere` form like the update's.

## A. How a hole is represented (kept parse, template bind)

- **In the kept AST, by node, carrying a byte and an ordinal.** The parser, with
  `AdmitHoles`, makes each `?` an `AstValue{type = kParam, byte_offset = the '?' byte,
  int_val = hole ordinal, str_val = "?"}` (`src/parser/parser.cpp:323-331`); in an
  expression it is an `Expr::kLiteral` node holding that value
  (`src/parser/kept_parse.cpp:136`). `KeptParse` records each hole's byte by ordinal
  (`hole_offsets_`, `kept_parse.cpp:163-167`, `:234-236`).
- **Filled by a walk of a copy of the AST**, not by index: `HoleWalk` visits every value
  position (`INSERT` rows, value expressions, conflict assignments; `UPDATE`
  assignments and WHERE; `DELETE` WHERE; `SELECT` WHERE and HAVING; predicate
  subqueries and boolean trees, copied on write) - `kept_parse.cpp:76-119`; a filled
  value keeps the marker's byte (`:153-160`, `:138-142`). `Materialize()` copies the
  statement and fills it (`:288-294`).
- **The value is typed when filled.** `HoleValueOfLiteral` lexes the argument's text:
  an integer literal -> `kInt` with `int_val` and `raw_int_text`; a numeric with a
  point or a string -> `kStr` with `str_val`, `bare_numeric` set for the numeric
  (`kept_parse.cpp:181-201`). There is no decimal type at the bind; a decimal is a
  string until the compile coerces it (section 0.1).
- **What forces the text path.** For a template: `BindKeptStatement` calls
  `HoleValueOfLiteral(arguments[hole.parameter].text)` and returns null on any
  failure (`cd:3696-3712`); the lexer admits only `kIntLit`, `kNumLit`, `kStrLit`
  (`kept_parse.cpp:185-189`), so a `NULL` argument (`kNullLit`, admitted for every
  parameter class, `src/exec/template_catalog.cpp:323`) and `TRUE`/`FALSE` (`kIdent`,
  the bool class, `:339-342`) give no kept bind and the statement runs
  `BindTemplateStatement`'s pasted text (`template_catalog.cpp:350-368`, `cd:3848-3853`).
  Also unkept: a statement whose kept parse is null or whose hole count differs from
  the template's (`include/kds/exec/template_table.hpp:93-106`), and
  `template_parses_kept_` off (`cd:3850`). The dispatcher picks the kept bind up by
  text match (`KeptFor`, `cd:9075-9081`).
- One template parameter used twice is two holes with two bytes
  (`template_catalog.cpp:359-365`), so an every-occurrence patch must cover both.

## B. What the dispatcher checks before serving a kept chain

`CommandDispatcher::SelectBody`, `cd:12734-12751`:
`keepable = kept != nullptr && v == nullptr && !analyze && !catalog_.AnyView() &&
!admin_plans_->any() && !clause.has_value() && session.template_call() == nullptr`
(`cd:12734-12736`) - a kept parse; no minted view (no DDL open anywhere); not
`ANALYZE`; no view in the instance; no administrator's plan enabled; no `PLAN (...)`
clause; **not inside a template's call** (so today a `CALL`'s point read is never served
from a kept chain). The `Key` it hands over: `default_namespace`, `join_order`,
`join_build_max_rows`, `sort_max_rows` (`cd:12737-12741`).

`kept_chain::Serve`, `kc:200-227`: a chain is kept and not a decline record (`:204`);
every bound value fits its slot's class (`:205-207`); the compile's declarations are
replayed into the borrow (`:208-210`, EU-R2); **then** the schema word and this core's
catalog version are read (`:211`, `ReadCatalogState` `:165-168`) and the whole `Key`
compared, a mismatch dropping the chain (`:212-215`); then the copy and patch
(`:216-225`). At keep time the state is read before and after the compile and the
chain kept only if it did not move (`kc:257-265`).

## C. Catalog facts each kind's compile reads (what a staleness key must cover)

| fact | read by | moves how |
|---|---|---|
| relation name -> oid, under the session's namespace and view | every kind: `ResolveRelation` (`cd:15737-15741`, `cd:9322`, `cd:20281`, `cd:16543`); `Compile` binds per block | DDL; `default_namespace` is a session fact (`kept_chain.hpp:68`) |
| `TableAccess::schema.columns` (type, len, visibility, dropped), `layout` | every kind: coercion `sc:261`, resolution, `NormalizeInsertRows` `cd:7102-7104` | column DDL (`generation`, column-set digest `cd:9405-9407`) |
| `schema.key_form`, `embedded_key`, `hidden_keystone`, `heap()` | point read (`kc:116-119`), ladder (`sc:3925`, `sc:4026-4047`, `sc:4067`), `WriteKeyOf` (`sc:2879`), insert (`cd:10175-10192`) | fixed at `CREATE TABLE`; a drop + create is a new oid |
| `access.indexes` (oid, name, key and covered columns, widths, `unique`, `building`, `keystone`) | index read (`sc:1572-1575`), index update (`sc:2900-2903`, `sc:2934`), unique checks, ordered walk (`sc:1719`) | `CREATE`/`DROP`/`REINDEX INDEX` bump the catalog version (`docs/spec/index.md:1322-1324`); an online build's `building` flag |
| an index's root | copied into `IndexProbe::root_page_id` (`sc:1398`) but **not descended from**: the executor takes the live `IndexRef` by oid (`step_vm.cpp:1942-1954`, `:1684`) | a root split updates the cache in place and bumps the **schema word, not the catalog version** (`docs/spec/index.md:1304-1308`) |
| Cabins: `access` column Cabins, `expr_cabins`, origin | index/join read ladder (`sc:1946-1968`, `sc:2009-2148`), update's witness (`cd:15846`) | Cabin DDL; the controller's auto Cabins |
| foreign keys `fkeys_out` / `fkeys_in`, Transitions, assertions | update (`sc:2745-2748`, `cd:15858-15887`), delete (per row), insert (`cd:9503`, `cd:10228`) | DDL |
| views (`AnyView`, absorption) | every read and locking read (`sc:3042-3050`, `cd:12673-12686`, `cd:16542`) | view DDL; EU keeps nothing while any view exists |
| administrator's plans (`any()`, `any_single()`, the variant by arguments) | join and one-relation reads (`sc:3359-3362`), writes (`cd:13664-13675`) | plan DDL - **and the arguments** |
| captured plans under `fixed`; statistics snapshot, priors, memo under `planned` | join only (`sc:3454-3456`, `sc:3506-3557`) | capture, `DROP PLAN`, statistics generation |
| `join_order`, `join_build_max_rows`, `sort_max_rows` | join (`cd:12687-12698`) | `SET` / configuration (in EU's `Key`) |
| extension availability, function catalog | function conjuncts (`sc:306-349`) | `CREATE`/`DROP EXTENSION` |
| the statement's `NOW()` | function conjuncts (`sc:355`), SET expressions | every statement - a form with a function conjunct is not value-free |

**Against GB-R9's proposed key** (`instructions/v3.6.0/workorder-gb-template-read-modify-write.md:256-261`:
"the template's own row version, every relation's oid it bound, its core's catalog
version, the plan clause"): the source shows facts a compile reads that move with **none
of those four**: (1) another core's DDL moves the instance's schema word and not this
core's catalog version until this core revalidates (`kept_chain.hpp:59-64`,
`include/kds/catalog/catalog.hpp:1740-1745`) - EU compares both for that reason;
(2) the session's `default_namespace`, `join_order` and the two budgets
(`kept_chain.hpp:65-73`); (3) an administrator's plan enabled or changed, and the
variant its arguments choose; (4) captured-plan and statistics state for a join whose
order is searched; (5) the existence of any view (absorption changes the block). An
index root move is the one fact that moves the word without invalidating anything a
kept chain needs (the executor re-reads the root). Whether a key "of the template's
own" can cover (1) without the instance word is **undetermined** from source alone: it
needs a per-relation version that every DDL on that relation moves on every core, and
no such counter was found in the files read (not searched exhaustively -
`include/kds/catalog/catalog.hpp` beyond the lines cited would settle it).

## D. Not determined

- Whether `EmbeddedKeyWindowOf` / `EmbeddedRowId` can refuse for a value in a way that
  changes shape beyond "no window": `include/kds/exec/embedded_key.hpp` and
  `src/exec/embedded_key.cpp` were not read; `sc:1325` shows only that a failure gives
  no window.
- The predicate-Cabin and expression-Cabin probe value forms (`sc:2009-2090`) were read
  in outline only; `CabinProbe::cover` is cited from the struct's contract (`sch:289-294`).
- `LowerBoolTree` (`sc:489-550`) was read in outline: its leaves go through
  `LowerComparison`, so section 0.1 applies, but its exact literal copies were not traced.
- No test was run; GB-R10's "a test per kind that fails with the rule taken out" is not
  covered by this census.
