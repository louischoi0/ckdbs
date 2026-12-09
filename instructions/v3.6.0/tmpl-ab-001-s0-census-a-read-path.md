# TMPL-AB-001-S0 census, appendix A - GB-S0's census re-read at `55f069866`: the read path and the key (sections 0 to 3, B, C, D)

Appendix to `tmpl-ab-001-s0-census.md`, which carries the stage's reading and designs;
this file is the cite-by-cite table behind its §2 and §3.1. Written
2026-12-09 by a reading agent of the S0 session and kept as it reported,
but for this header.

Read-only source census. Worktree `wf-tmpl-ab-001` at `55f069866`
(`git describe --tags`: `v3.6.28-5-g55f069866`), against the census
`instructions/v3.6.0/gb-s0-hole-census.md`, which was written on `wf-gb` at
`4cefe2534`. **Nothing was built, run or tested; no file in the worktree was
edited.** Every claim below is `[source-read]` at the `path:line` beside it
unless it carries another tag. Paths are relative to the worktree root.

Abbreviations as in the old census: `sc` = `src/exec/step_compiler.cpp`,
`cd` = `src/server/command_dispatcher.cpp`, `kc` = `src/exec/kept_chain.cpp`,
`rc` = `src/exec/row_codec.cpp`, `sch` = `include/kds/exec/step_chain.hpp`.
Added here: `cat` = `src/catalog/catalog.cpp`, `cath` =
`include/kds/catalog/catalog.hpp`, `jo` = `src/exec/join_order.cpp`.

Scope: sections 0.1 to 0.4, 1, 2, 3, B, C, D and questions Q-a to Q-e.
Sections 4 to 8 and A belong to another reader and are **not read** here.

Method for the line drift: each old cite was mapped through the hunks of
`git diff -U0 4cefe2534 55f069866 -- <file>` by
a line mapper kept outside the tree (`linemap.py`, not archived), and the mapped text was
compared with the old text; the functions named in the tables were then read
at `55f069866`. "holds" in a table means the cited text is byte-identical at
the current cite and the claim reads true against it.

## Result first

1. **Every cite of the assigned sections maps to identical text; one
   dispatcher line changed.** In `sc` only the line numbers moved (lines
   before 1619 did not move; later ones moved by +5 to +71). `rc`, `kc`, `jo`,
   `src/exec/hashed_key.cpp` and `src/exec/embedded_key.cpp` have no diff at
   all. The one changed cite is old `cd:10228`, now `cd:11653`:
   `if (!ta.transitions.empty() && !moved) {` (was
   `if (!ta.transitions.empty()) {`).
2. **The kept chain's gate is unchanged, `session.template_call() == nullptr`
   included** (`cd:14317-14319`), and `kept_chain::Key` is unchanged
   (`include/kds/exec/kept_chain.hpp:65-73`).
3. **No per-relation version that every DDL on the relation moves exists**
   (Q-a). The per-relation facts that exist are the relation's `oid`, a
   per-column `generation` moved only by a slot-reusing `ADD COLUMN`
   (`cat:2177`), and `ColumnSetDigest`, a function of one core's cached
   schema (`include/kds/catalog/schema.hpp:345-363`). Under R1's last
   sentence the schema word stays in the key and H6's second half reads
   refuted, unless a new counter is built `[design]`.
4. **The schema word is moved by more than relation DDL** (Q-b): by a root
   growth of the clustered tree as well as of an index (`cat:3240`), by both
   endings of every catalog-writing transaction
   (`src/txn/manager.cpp:311-316`, called at `:365` and `:625`), by
   `WAYSTONE ON/OFF` (`cat:3572`, `cat:3583`), by template DDL (`cd:4194`,
   `cd:4238`, `cd:4585`), by a mount's delete-mark finalization (`cat:1249`).
5. **Four DDL families move no counter at all**: extension, assertion, plan
   DDL, statistics publish (Q-a table).
6. **New inputs and new shape conditions the old census does not list** are
   collected per section below; the ones with the widest reach: the
   statement's own `PLAN (...)` clause is rank 0 of the join order
   (`sc:3279-3398`, absent from section 3's rank list); an embedded key
   window with `lo == hi` compiles a lookup and any other a range
   (`sc:4095-4104`), a value-decided shape; `ORDER BY <tuple key>` with a
   `LIMIT` over an index probe that pins its index whole now clears the sort
   and reads `ix.unique` (`sc:1747-1768`, `sc:4262-4281`), new since the
   census.

## 0. Facts every kind shares

### 0.1 What one lowered comparison does to its literal

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `LowerComparison` copies `cond.val` into `StepPredicate::rhs.literal`, byte kept | `sc:468-469` | `sc:468-469` | holds | function read whole, `sc:428-478` |
| `BETWEEN` gives two predicates from `val` / `val_high` | `sc:433-446` | `sc:433-446` | holds | |
| `CoercePredicate` -> `CoerceLiteralToColumn(lhs, pred.rhs.literal)` in place | `sc:260-278` | `sc:260-283` | holds | the cited lines are identical; the function's body ends at `sc:283` |
| column `int8/16/32/64`, `uint64`: left as written; refusals only | `rc:829-847`, `rc:682-685` | `rc:831-848`, `rc:682-685` | holds | `rc` has no diff; the switch arm's own lines are 831-848, the old range starts two lines above it |
| column `bool`: left as written, refused unless 0 or 1 | `rc:848-852` | `rc:849-853` | holds | no diff; the arm's own lines |
| column `char` / `varchar`: left as written (`kStr`) | `rc:853-858` | `rc:854-859` | holds | no diff; the arm's own lines |
| column `date`: (T) parsed to epoch day | `rc:701-707` | `rc:701-707` | holds | |
| column `timestamp`: (T) parsed to epoch micros | `rc:721-727` | `rc:721-727` | holds | |
| column `decimal`: (T) scaled, `kDecimal` | `rc:769-780` | `rc:769-780` | holds | |
| column `decimal128`: (T) `kDecimalWide`, `dec_hi` | `rc:806-820` | `rc:806-820` | holds | |
| `LIKE` pattern not coerced | `sc:471-475` | `sc:471-475` | holds | |
| function conjunct's literal coerced to the call's result type; `out.context = ContextOf(scope)` | `sc:355`, `sc:408-415`, `sch:493-494` | `sc:355`, `sc:408-415`, `sch:493-494` | holds | `LowerFunctionConjunct` read whole, `sc:351-417`; `StatementContext { now_us; default_namespace }` at `include/kds/exec/functions.hpp:90-93` |
| `byte_offset` survives every coercion | (prose) | `rc:665-864` | holds | `CoerceLiteralToColumn` read whole; no arm writes `byte_offset` |

Not listed by the old census, same function:

- A `kNull` or `kParam` literal returns `OK` from `CoerceLiteralToColumn`
  before any type arm (`rc:669-671`). A `NULL` literal therefore passes the
  coercion on every column type and is turned away later, by the index key
  encoder (`src/exec/index_key.cpp:169-177`, `NotImplemented`) or by the
  callers that leave a `kParam`/`kNull` operand out (`sc:1027`, `sc:1265`,
  `sc:1293`, `sc:1988`).
- The function conjunct's `context` carries `default_namespace` as well as
  `now_us` (`include/kds/exec/functions.hpp:90-93`): a session fact enters
  the compiled predicate, beside the statement's clock.

### 0.2 Copies a compile makes of one literal

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| the residual's own conjunct, `Step::residual[r].rhs.literal`, byte kept | `sc:3811-3813` | `sc:3868-3870` | holds | |
| equality / bound propagation: `derived.rhs = p.rhs; derived.derived = true`, across an identical descriptor only | `sc:984-992`, guard `sc:983`, comment `sc:900-903` | `sc:984-992` (assignment at `sc:987-988`), `sc:983`, `sc:900-903` | holds | `PropagateEqualities` read whole, `sc:913-998`; guard is `SameDescriptor` |
| `kLookup`'s key: `step.key = candidate` | `sc:3972-3975` | `sc:4029-4032` | holds | |
| column Cabin probe: `probe.value = pred.rhs.literal` | `sc:1963-1964` | `sc:1991-1992` | holds | `CabinProbeOf` at `sc:1974-1995` |
| embedded-probe operand: `operand.literal = *lit` in `Step::from_row.embedded` | `sc:1349-1352`, `sc:4032-4034` | `sc:1349-1352`, `sc:4089-4091` | holds | `EqualitySourceOn` `sc:1345-1364`, `EmbeddedProbeOnStep` `sc:1371-1386` |

Not listed by the old census:

- The expression-Cabin probe copies the function conjunct's coerced literal:
  `ProbeFor(ref, pred.rhs.plain.literal)` (`sc:2049`, in `ExprCabinProbeOf`
  `sc:2037-2054`). It is a copy of a (T) literal (0.1's last row), byte kept.
- `LowerBoolTree` (`sc:489-543`, read whole) makes no copy of its own: each
  leaf is lowered by `LowerComparison` or `LowerFunctionConjunct` and the
  resulting `StepPredicate` is moved into the tree; subquery leaves go
  through `lower`. Section 0.1 applies to every leaf (this closes section
  D's third item).

### 0.3 Encodings a compile makes of a literal

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| index bound bytes in `IndexProbe::low` / `high` | `sc:1491-1509`, `sch:364-374` | `sc:1491-1509`, `sch:364-374` | holds | `IndexChoiceOver` read whole, `sc:1432-1553` |
| value list on an index column: per-item bytes, `stable_sort` + `unique`, `KeySet::bounds` | `sc:1521-1550` | `sc:1521-1550` | holds | |
| value list on the tuple key: `KeySet::items`, sorted, unique | `sc:1052-1068` | `sc:1052-1068` | holds | `TupleKeySetOf` `sc:1048-1071` |
| tuple key range as `uint64`, `> a` to `a + 1`, `< b` to `b - 1`, a missing end to `1` / `kMaxKeystoneId` | `sc:1119-1128`, `sc:1145-1151` | `sc:1119-1128`, `sc:1145-1151` | holds | `TupleKeyRangeOf` `sc:1107-1152` |
| embedded key's code: window `{lo, hi}`; `lo == hi` becomes `step.key` with a built literal, no `byte_offset` | `sc:1307-1326`, `sc:4038-4047` | `sc:1307-1326`, `sc:4095-4104` | holds | lookup arm `sc:4095-4101`, range arm `sc:4102-4104`; see Q-d |
| hashed key's home: `step.index->home = HashedKeyHomeOf(rel, ...)` | `sc:4067-4077`, `src/exec/hashed_key.cpp:81-92` | `sc:4124-4134`, `src/exec/hashed_key.cpp:81-92` | holds | `hashed_key.cpp` has no diff |
| correlated index probe's literal prefix encoded into the templates | `sc:1876-1944`, `sch:839-845` | `sc:1904-1972` (function `CorrelatedIndexProbeOf` `sc:1904-1953`, encode `sc:1938-1943`), `sch:839-845` | holds | |
| expression-Cabin cover: a pair of `int64` keys | `sch:289-294`, `sc:2091-2148` | `sch:289-294`, `sc:2119-2176` (`CoverCabinProbeOf` `sc:2119-2158`, pair built `sc:2153-2154`) | holds | |

Not listed by the old census:

- The predicate-Cabin probe is found by the **canonical text of the coerced
  literal conjunction**: `PredicateKey()` (`sc:2107`, in
  `PredicateCabinProbeOf` `sc:2069-2110`, match loop `sc:2078-2107`). The
  literal's value selects which Cabin, or none: a (T) encoding and an (S)
  condition at once.
- `HashedKeyHome` returns `0` (no home) for a `NULL` or `kParam` value, a
  failed coercion or a failed encode (`src/exec/hashed_key.cpp:46-79`); the
  compile reads that at `sc:4126-4133`. A value decides whether the step has
  a home.

### 0.4 Where a literal's value is shape (S)

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| tuple key literal negative, non-integer or wrapped: no `kLookup` | `sc:1003-1013`, `sc:3963-3972` | `sc:1003-1013`, `sc:4020-4029` | holds | `TupleKeyBound` |
| tuple key range inverted, or `id < 0`: no `kRange` | `sc:1125`, `sc:1150` | `sc:1125`, `sc:1150` | holds | |
| a value the index key encoder refuses: index declined | `sc:1494-1508`, list item `sc:1527` | `sc:1494-1508`, `sc:1527` | holds | |
| `NULL` in a value list: item left out | `sc:1523`, `sc:1045-1046` | `sc:1523`, `sc:1045-1046` | holds | |
| embedded key value that does not encode: no window | `sc:1325` | `sc:1325` | holds | `return window.ok() ? window.value() : std::nullopt;`; "no window" is not the only outcome, Q-d |
| administrator's plan variant chosen from the arguments at every compile | `sc:3359-3362` | `sc:3416-3419` | holds | `managed->Choose(plan->statement, plan->arguments)` at `sc:3419` |
| `planned` cost model prices a range by its width and a key set by its count | `jo:178`, `jo:187-194` | `jo:178`, `jo:187-194` | holds | `jo` has no diff |
| `planned`'s memo keyed by `arg_hash` | `sc:3545-3557` | `sc:3602-3614` | holds, incomplete | the key has seven members, below |
| a literal out of its column's class: compile refusal | `rc:682-685`, `rc:829-852` | `rc:682-685`, `rc:831-853` | holds | |

(S) conditions present at `55f069866` and not in the old table:

| condition on the value | effect | current cite | new since `4cefe2534`? |
|---|---|---|---|
| embedded key window with `lo == hi` (equal two-sided bounds on the last key column, or a window the clamp at the top of the id space collapses) | `kLookup` with a byte-less literal; any other non-empty window is `kRange` | `sc:4095-4104`; clamp `src/exec/embedded_key.cpp:104`; the write side reads the same test, `sc:2921-2924` | no (unlisted) |
| two conjuncts on the same end of a tuple key range | which is `strict` is decided by comparing the two values | `sc:1132-1141` | no (unlisted) |
| a value list with no item that is a key | no `KeySet` at all | `sc:1059` | no (unlisted) |
| duplicate values in a list | collapsed; the set's item count is a function of the values | `sc:1061-1067`, `sc:1532-1536` | no (unlisted) |
| hashed key value that does not coerce or encode, or is `NULL` | home `0`: the step keeps the index without the home | `sc:4126-4133`, `src/exec/hashed_key.cpp:46-79` | no (unlisted) |
| expression-Cabin cover with `*low > *high`, `first > last`, or a non-integer literal | no cover probe | `sc:2133-2152` | no (unlisted) |
| a Cabin set value that cannot be keyed | no Cabin probe | `sc:1861-1867` (`CabinSetOf` `sc:1838-1871`) | no (unlisted) |
| the literal's canonical text | which predicate Cabin, or none | `sc:2078-2107` | no (unlisted) |
| correlated index probe: an encoder refusal on a literal prefix column | the literal prefix stops there | `sc:1938-1942` | no (unlisted) |
| `LIMIT` + `OFFSET` against `sort_max_rows` | a `PLAN` clause's, an administrator's or a captured order whose added sort could refuse is declined; the search is priced by it | `jo:283-286` (`Wanted`, `limit + offset`), `jo:290-293`, `jo:342-345` (`AddedSortCannotRefuse`); called at `sc:3363`, `sc:3434`, `sc:3535`, `sc:3761` | no (unlisted) |
| memo key members beyond `arg_hash` | `{block, arg_hash, generation, catalog_word = catalog.cache_built_at(), catalog_version = catalog.catalog_version(), join_build_max_rows, sort_max_rows}` | `sc:3606-3615` | no (unlisted) |

`LIMIT` and `OFFSET` are `std::optional<std::uint64_t>` in the AST
(`include/kds/sql/ast.hpp:875`, `:1109`) and are copied into the chain
(`sc:4482-4483`). Whether a `?` or a template hole may stand in `LIMIT`:
**not read** (section A's).

## 1. Point read

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| compile entry `exec::Compile` | `sc:2654` | `sc:2682` | holds | read whole `sc:2682-2703`; refuses a locking statement; `out.determinism = DeterminismOf(out)` at `sc:2701` |
| `CompileBlock` | `sc:3013` | `sc:3070` | holds | read whole `sc:3070-3768` |
| `CompileBound` | `sc:3715` | `sc:3772` | holds | read whole `sc:3772-4528`; ladder `sc:3966-4325`, projection `sc:4357-4381`, sort elision `sc:4437-4481`, class `sc:4492-4501` |
| the form is a `StepChain` | `sch:1080` | `sch:1080` | holds | |
| `limit` / `offset` copied | `sc:4411-4412` | `sc:4482-4483` | holds | `chain.limit = stmt.limit; chain.offset = stmt.offset;` |
| `id = <lit>`, `key_form` issued: residual literal and its copy `step.key->literal`, P, both patched by EU | `sc:3972-3975`; `kc:120-131`, `kc:133-154`, `kc:216-225` | `sc:4029-4032`; `kc:120-131`, `kc:133-154`, `kc:216-225` | holds | `kc` has no diff (269 lines) |
| `<int64 col> = <lit>` residual beside the key: P; EU admits `int64` only | `rc:829-847`; `kc:144-147` | `rc:831-848`; `kc:144-147` | holds | |
| key literal propagated to a joined step: derived conjunct, then that step's `key`; found by byte | `sc:984-988`; `kc:36-39` | `sc:984-988`; `include/kds/exec/kept_chain.hpp:36-39` | holds; **cite corrected** | `kc:37-44` is the `Slot` struct; the propagation sentence the census means is in the header, which section 3 of the old census cites correctly |
| residual on `date` / `timestamp` / `decimal`: T; EU declines | section 0.1; `kc:144-147` | section 0.1; `kc:144-147` | holds | |
| residual on `char` / `varchar`, `int8/16/32`, `bool`, `uint64`: P in source, not patched by EU; `Serve` writes only `int_val` and `raw_int_text` | `kc:144-147`, `kc:223-224`, `rc:829-858` | `kc:144-147`, `kc:223-224`, `rc:831-859` | holds | |
| embedded primary key pinned whole: `step.key` literal with `byte_offset == 0`, T | `sc:4038-4044`; `kc:121-123` | `sc:4095-4101`; `kc:121-123` | holds | |
| value out of class: S | `kc:80-83`, `kc:205-207` | `kc:80-83`, `kc:205-207` | holds | `Fits` |
| `key_form` not issued: no chain kept | `kc:116-119` | `kc:116-119` | holds | |
| a chain with `key_set`, `range`, `cabin`, `index`, `build`, `sub_chains`, `fn_residual`, `bool_residual`, `from_row`, `hoisted`, `aggregate` is not kept | `kc:89`, `kc:110-115` | `kc:89`, `kc:110-115` | holds | |
| every hole covered by a slot, else nothing kept | `kc:156-160` | `kc:156-160` | holds | |

Inputs of this compile the old section does not list (all read by a point
read's `CompileBlock` / `CompileBound`):

| input | kind | current cite |
|---|---|---|
| the statement's context: `scope.context`, else `StatementContextNow()` | statement / session | `sc:3094` |
| `catalog.AnyView()` and `AbsorbViews(..., default_namespace, lens)` | catalog + session | `sc:3099-3106` |
| `catalog.ResolveRelation(schema, table_name, namespace, byte, view)` | catalog + session + the minted view | `sc:3123-3126` |
| `CheckViewReads` | catalog | `sc:3130` |
| `declare->Position` (the borrow's declarations) | statement | `sc:3137-3145` |
| `catalog.InitTableAccess(oid)` | catalog (this core's memo) | `sc:3146` |
| the `PLAN (...)` clause, `plan->clause` | statement text | `sc:3178` |
| `single_planned`: `plan->admin->any_single()` and `plan->fetch_id` | instance + statement shape | `sc:3188-3192` |
| the administrator's plan for a one-relation read | instance + arguments | `sc:3416-3465` |
| `column.visible()` for `*` | catalog | `sc:2672-2675` |
| `schema.columns.size() <= 64` (the column-mask rule) | catalog | `sc:3940`, `sc:4513` |
| auto-origin Cabins: not an input unless a pin names one | catalog | `CabinGate` `sc:1782-1815`, origin test `sc:1803-1814` |
| **new since the census**: `ORDER BY <tuple key>` alone + `LIMIT` over an index probe that pins its index whole: `step.emit_order = walk_order`, the sort cleared | statement shape + catalog (`ix.unique`) | `DriverOrder::tuple_key_alone` `sc:1619-1621`, set `sc:1645`, test `sc:1653`; `PinsItsIndexWhole` `sc:1747-1768` (`chosen->unique` at `sc:1767`); arm `sc:4262-4281`; sort cleared `sc:4479-4481` |

The new arm does not reach EU's kept shapes (a step with an `index` is
declined, `kc:110-115`), but it is an input of a read's compile that a
wider kept form has to cover: the presence of `ORDER BY` and of `LIMIT`,
and the index's `unique` flag.

## 2. Index read

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| form: `Step::index` (`IndexProbe`) | `sch:345-396` | `sch:345-396` | holds | |
| chosen by `LiteralIndexChoiceOf` | `sc:2185` | `sc:2213` | holds | read whole `sc:2213-2236` |
| -> `IndexProbeOf` | `sc:1566` | `sc:1566` | holds | read whole `sc:1566-1589` |
| -> `IndexChoiceOver` | `sc:1432` | `sc:1432` | holds | read whole `sc:1432-1553` |
| equality-prefix literal encoded into `low` and `high`: T | `sc:1491-1509` | `sc:1491-1509` | holds | |
| the same literal in the residual, by 0.1's type rule | `sc:3811-3813` | `sc:3868-3870` | holds | |
| range bound after the prefix encoded into the next key column; bound picked by `BoundsOnColumn` | `sc:1453-1457`, `sc:1491-1509`, `sc:1253-1279` | `sc:1453-1457`, `sc:1491-1509`, `sc:1253-1279` | holds | |
| value list on a prefix column: encoded, sorted, deduplicated, `KeySet::bounds` | `sc:1521-1550` | `sc:1521-1550` | holds | |
| hashed primary key pinned whole: `IndexProbe::home` | `sc:4067-4077` | `sc:4124-4134` | holds | |
| ordered index walk seeded by a bound (CV), same `IndexChoiceOver` | `sc:1730-1735` | `sc:1735-1740` | holds | `OrderedIndexChoiceOf` has a new early return at `sc:1700` for `tuple_key_alone` |
| a value the encoder refuses: index declined | `sc:1494-1508` | `sc:1494-1508` | holds | |
| the executor descends by the encoded bytes | `sc:1499-1506`; `src/exec/step_vm.cpp:1564`, `:1625-1636`, `:1684` | `sc:1499-1506`; `src/exec/step_vm.cpp:1569`, `:1630-1641`, `:1689` | holds | `step_vm.cpp` moved by +5; text identical |
| offset and width are `f(index, column)` | `sc:1481-1509` | `sc:1481-1509` | holds | |
| value list transformed | `sc:1532-1536` | `sc:1532-1536` | holds | |

Inputs the old section does not list:

- `probe.root_page_id = ix.root_page_id` (`sc:1398`, in `ProbeOverIndex`
  `sc:1395-1408`) is in section C, not here; it holds.
- **New since the census**: a read's compile reads `chosen->unique`
  (`sc:1767`) and, through `PinsItsIndexWhole` (`sc:1747-1768`),
  `step.index->ranged`, the index's key-from column, `key_set`, `home` and
  `eq_prefix`. The outcome is `step.emit_order` and a cleared sort
  (`sc:4262-4281`, `sc:4479-4481`): the chain's shape now depends on whether
  the index is unique, for a statement with `ORDER BY <tuple key>` and a
  `LIMIT`.
- `LiteralIndexChoiceOf` (`sc:2213-2236`) and the ladder beside it read the
  statement's pin (`pin.form`), which comes from a `PLAN` clause or an
  administrator's plan: an input of the index choice that is not a catalog
  fact of the relation.

## 3. A join on a key

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `CompileBlock` compiles the written order | `sc:3140-3168` | `sc:3197-3225` (`compile_order` lambda `sc:3201-3224`; written order compiled `sc:3226-3230`) | holds | |
| rank: the administrator's plan | `sc:3359-3408` | `sc:3416-3465` | holds; **the rank list is incomplete** | rank 0 is the statement's own `PLAN (...)` clause, `sc:3279-3398`. No hunk of the diff touches it: it was present at `4cefe2534` and the old list leaves it out |
| written order under `join_order = written` or one relation | `sc:3413` | `sc:3470` | holds | `if (!plan->search \|\| single) return best;` |
| the descent skip | `sc:3420-3425` | `sc:3477-3482` | holds | |
| the captured table under `fixed`, key = fetch id + relation oids, no literal | `sc:3454-3456` | `sc:3511-3513` (captured arm `sc:3511-3558`) | holds, incomplete | the key is `CapturedKey{fetch_id, n, oids}` **plus the views**, `FillKeyViews`, `sc:3237-3248`; `may_capture = view == nullptr && plan->capture` at `sc:3512` |
| the pinned statistics and the search | `sc:3506-3537` | `sc:3563-3594` (pin `sc:3563-3564`, priors `sc:3575-3582`; search `sc:3631-3680`; capture `sc:3694-3728`) | holds | statistics key built at `sc:3253-3262` |
| `planned`'s memo | `sc:3545-3557` | `sc:3602-3614` | holds | key members at `sc:3606-3615`, section 0.4 |
| outer `id = <lit>`: residual + `key`, P | `sc:3972-3975` | `sc:4029-4032` | holds | |
| the join key itself: `kProbe`, a column operand, no literal | `sc:3977-3984` | `sc:4034-4041` | holds | |
| equality propagation onto a joined column: derived conjunct, byte kept | `sc:984-992`, `sc:3972-3975` | `sc:984-992`, `sc:4029-4032` | holds | |
| bound propagation (CB-S1): derived conjunct, then folded into `RangeBounds` or an index bound | `sc:946-997`, `sc:1107-1151`, `sc:1491-1509` | `sc:946-997`, `sc:1107-1151`, `sc:1491-1509` | holds | |
| a propagated equality that enters the joined step's index: T | `sc:4048-4062`, `sc:1491-1509` | `sc:4105-4119`, `sc:1491-1509` | holds | |
| literal prefix of a correlated index probe: T | `sc:1876-1944`, `sch:839-845` | `sc:1904-1972`, `sch:839-845` | holds | |
| embedded key pinned by an outer row with a literal column: "P (int)" | `sc:1349-1352` | `sc:1349-1352` | holds, **narrower than the code** | an embedded key column may be `date` (`include/kds/exec/embedded_key.hpp:37-38`), whose literal is coerced (T, 0.1): the operand is P for integer and `bool` columns and T for `date`. Its refusal surfaces per outer row at run time, `src/exec/step_vm.cpp:720-745` |
| any literal under an enabled administrator's plan may choose the variant: S | `sc:3359-3362` | `sc:3416-3419` | holds | |
| a range's width, a list's size under `planned`: S | `jo:178`, `jo:187-194` | `jo:178`, `jo:187-194` | holds | |
| `derived.rhs = p.rhs` | `sc:987` | `sc:987` | holds | |
| EU relies on the byte | `include/kds/exec/kept_chain.hpp:36-39`, `kc:133-154` | same | holds | |
| EU's `Key` carries `join_order` and both budgets | `kept_chain.hpp:65-73` | `include/kds/exec/kept_chain.hpp:65-73` | holds | the header's only change is a doc path at line 12 |

Inputs of the join compile the old section does not list
(`include/kds/exec/join_order.hpp:95-155`, `PlanOptions`: `admin`, `search`,
`statistics`, `memo`, `captured`, `statement`, `arguments`,
`join_build_max_rows`, `sort_max_rows`, `fetch_id`, `arg_hash`,
`literals_known`, `advise_against`, `advise_pins`, `clause`, `capture`):

| input | current cite | note |
|---|---|---|
| the statement's own `PLAN (...)` clause, rank 0 | `sc:3178`, `sc:3279-3398` | it outranks everything; declined where its added sort could refuse, `sc:3363` |
| the views in the captured key | `sc:3246-3247` | |
| a minted view `v` (a DDL open anywhere) disables the capture and the memo | `sc:3512`, `sc:3602`; minted by `ResolveNames`, `include/kds/server/command_dispatcher.hpp:1513-1534`, `ViewFor` `:1496` | |
| `fetch_id`, `arg_hash`, `literals_known = param_count == 0` | filled at `cd:14305-14309` | |
| `plan.arguments` from the kept parse | `cd:14286-14289` | |
| `LIMIT` + `OFFSET` against `sort_max_rows` | `jo:283-293`, `jo:342-345`; `sc:3363`, `sc:3434`, `sc:3535`, `sc:3761` | section 0.4 |
| the cost model reads a relation's transitions and an index's `unique` | `jo:37-40` (`access->TransitionOn`), `jo:223` | catalog facts beyond section C's row for the search |
| `BuildKey` / build annotation (`join_build_max_rows`) | `sc:2259-2306` | in EU's `Key` |
| the options are handed over only if `plan.search \|\| admin_plans_->any() \|\| clause.has_value()` | `cd:14327-14328` | under `fixed` with no plan and no clause the compile gets no options |

## B. What the dispatcher checks before serving a kept chain

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `SelectBody` holds the gate | `cd:12734-12751` | `cd:14317-14334` (`SelectBody` starts at `cd:14159`) | holds | text identical |
| the `keepable` condition | `cd:12734-12736` | `cd:14317-14319` | holds | quoted below; comment at `cd:14310-14316` |
| the `Key` handed over: `default_namespace`, `join_order`, `join_build_max_rows`, `sort_max_rows` | `cd:12737-12741` | `cd:14320-14324` | holds | |
| `Serve`: kept and not a decline record | `kc:204` | `kc:204` | holds | |
| every bound value fits its slot's class | `kc:205-207` | `kc:205-207` | holds | |
| declarations replayed into the borrow | `kc:208-210` | `kc:208-210` | holds | |
| then the schema word and this core's catalog version are read | `kc:211`, `kc:165-168` | `kc:211`, `kc:165-168` | holds | |
| the whole `Key` compared, a mismatch dropping the chain | `kc:212-215` | `kc:212-215` | holds | |
| copy and patch | `kc:216-225` | `kc:216-225` | holds | |
| at keep time the state is read before and after the compile | `kc:257-265` | `kc:257-265` | holds | |

The gate at `wf-tmpl-ab-001` `55f069866`, `cd:14317-14324`:

```cpp
const bool keepable = kept != nullptr && v == nullptr && !analyze &&
                      !catalog_.AnyView() && !admin_plans_->any() &&
                      !clause.has_value() && session.template_call() == nullptr;
exec::kept_chain::Key key;
key.default_namespace = context->default_namespace;
key.join_order = static_cast<std::uint8_t>(join_order);
key.join_build_max_rows = plan.join_build_max_rows;
key.sort_max_rows = plan.sort_max_rows;
```

Findings beside the table:

- **`!catalog_.AnyView()` is "no view row was ever seen on this volume", not
  "no view in the instance".** `Catalog::AnyView` (`cat:4133-4151`) reads the
  `views_seen` word (0 unprobed, 1 none, 2 seen); the word moves only up, and
  a dropped view's tombstone (`kTypeDroppedView`) counts as seen. After one
  `CREATE VIEW` and its `DROP VIEW` the gate stays closed for the life of
  the volume. The old census's "no view in the instance" understates it.
- `CompileOrServe` (`kc:231-267`) holds two things the old section does not
  state: a statement that declined `kDeclinesBeforeSkip = 4` times is
  skipped for `kSkipLapse = 64` executions (`kc:242-248`).
- The call site is `cd:14329-14334`; the view absorption before it is
  `cd:14256-14269`, the `PlanOptions` fill `cd:14270-14309`, the
  `join_order` read `cd:14240`.

## C. Catalog facts each kind's compile reads

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| relation name -> oid, under the session's namespace and view: `ResolveRelation` | `cd:15737-15741`, `cd:9322`, `cd:20281`, `cd:16543` | `cd:17293-17297`, `cd:10567`, `cd:22492`, `cd:18429`; in the compile `sc:3123-3126` | holds | `default_namespace` at `include/kds/exec/kept_chain.hpp:68` holds |
| `TableAccess::schema.columns`, `layout`: coercion, resolution, `NormalizeInsertRows` | `sc:261`, `cd:7102-7104` | `sc:261`, `cd:8313-8315` | holds | |
| column DDL moves `generation` and the column-set digest | `cd:9405-9407` | `cd:10650-10652` | holds, **overstated** | `generation` moves only on a slot-reusing `ADD COLUMN` (`cat:2177`); the digest is a function of a core's cached schema, not a stored counter (Q-a) |
| `schema.key_form`, `embedded_key`, `hidden_keystone`, `heap()` | `kc:116-119`, `sc:3925`, `sc:4026-4047`, `sc:4067`, `sc:2879`, `cd:10175-10192` | `kc:116-119`, `sc:3982`, `sc:4083-4104`, `sc:4124`, `sc:2921`, `cd:11599-11616` | holds | fixed at `CREATE TABLE` |
| `access.indexes`: index read, index update, ordered walk | `sc:1572-1575`, `sc:2900-2903`, `sc:2934`, `sc:1719` | `sc:1572-1575`, `sc:2957-2960`, `sc:2991`, `sc:1724` | holds | a read now also reads `unique`, `sc:1767` |
| `CREATE`/`DROP`/`REINDEX INDEX` bump the catalog version | `docs/spec/index.md:1322-1324` | `docs/spec/index.md:1349-1351`; code `cat:4764`, `cat:4858`, `src/exec/index_ddl.cpp:1013`, `:709` | holds | the online build's ready flag also bumps, `cat:4788` |
| an index's root copied into `IndexProbe::root_page_id`, not descended from | `sc:1398`, `step_vm.cpp:1942-1954`, `:1684` | `sc:1398`, `src/exec/step_vm.cpp:1947-1959`, `:1689` | holds | |
| a root split bumps the schema word, not the catalog version | `docs/spec/index.md:1304-1308` | `docs/spec/index.md:1331-1335`; code `cat:3240` in `AdoptRoot` `cat:3218-3248` | holds, **wider in code** | `AdoptRoot` with `index_oid == 0` is the clustered tree's root (`UpdateDescPage`); a root growth of the relation's own tree moves the word too (callers `cd:9624-9628`, `cd:9671`) |
| Cabins: column Cabins, `expr_cabins`, origin | `sc:1946-1968`, `sc:2009-2148`, `cd:15846` | `sc:1974-1996`, `sc:2037-2176`, `cd:17424` | holds | |
| foreign keys, transitions, assertions: update, delete, insert | `sc:2745-2748`, `cd:15858-15887`, `cd:9503`, `cd:10228` | `sc:2787-2790`, `cd:17436-17465`, `cd:10748`, **`cd:11653`** | **changed** at one cite | old `if (!ta.transitions.empty()) {`; now `if (!ta.transitions.empty() && !moved) {` |
| views: `AnyView`, absorption | `sc:3042-3050`, `cd:12673-12686`, `cd:16542` | `sc:3099-3107`, `cd:14256-14269`, `cd:18428` | holds | "EU keeps nothing while any view exists" is "ever existed", section B |
| administrator's plans: `any()`, `any_single()`, the variant by arguments | `sc:3359-3362`, `cd:13664-13675` | `sc:3416-3419`, `cd:15167-15178` | holds | |
| captured plans, statistics snapshot, priors, memo | `sc:3454-3456`, `sc:3506-3557` | `sc:3511-3513`, `sc:3563-3614` | holds | |
| `join_order`, `join_build_max_rows`, `sort_max_rows` | `cd:12687-12698` | `cd:14270-14281` | holds | |
| extension availability, function catalog | `sc:306-349` | `sc:306-349` | holds | `CREATE`/`DROP EXTENSION` move no counter (Q-a) |
| the statement's `NOW()` | `sc:355` | `sc:355` | holds | |
| EU compares both the word and the core's version | `kept_chain.hpp:59-64`, `catalog.hpp:1740-1745` | `include/kds/exec/kept_chain.hpp:59-64`; `cath:1740` (`catalog_version_`), `cath:1745` (`BumpWord`, old 1744), `cath:1746` (`cache_built_at_`) | holds | |

Facts a compile reads that the old table does not carry:

| fact | read by | current cite | moves how |
|---|---|---|---|
| the statement's own `PLAN (...)` clause | every read with one | `sc:3178`, `sc:3279-3398`; gate `cd:14319` | statement text; the old table has no row for it, section B names it |
| `column.visible()` | `*` | `sc:2672-2675` | `ADD`/`DROP COLUMN` |
| `schema.columns.size() <= 64` | the column mask | `sc:3940`, `sc:4513` | `ADD COLUMN` |
| a Cabin's `origin` | the Cabin gate | `sc:1803-1814` | the controller's auto Cabins, an administrator's pin |
| a relation's transitions; an index's `unique` | the search's cost model | `jo:37-40`, `jo:223` | transition DDL, index DDL |
| a minted view (a DDL open on any core) | name resolution, capture, memo | `include/kds/server/command_dispatcher.hpp:1496`, `:1513-1534`; `sc:3512`, `sc:3602` | `InstanceVisibility::NoteDdlOpened`, `include/kds/txn/instance_visibility.hpp:391-394` |
| the function conjunct's `default_namespace` | function conjuncts | `include/kds/exec/functions.hpp:90-93`, `sc:355` | `USE` |
| the predicate Cabin's canonical text | the predicate-Cabin probe | `sc:2078-2107` | Cabin DDL **and the literal** |

## D. Not determined - what this reading settles

| old item | status | evidence |
|---|---|---|
| whether `EmbeddedKeyWindowOf` / `EmbeddedRowId` can refuse for a value in a way that changes shape beyond "no window" | **settled: yes, in two ways** | Q-d |
| predicate-Cabin and expression-Cabin probe value forms read in outline only | **settled**: both read whole | `sc:2037-2054` (expression: copies the coerced literal, `sc:2049`), `sc:2069-2110` (predicate: `PredicateKey()` `sc:2107`), cover `sc:2119-2158` |
| `LowerBoolTree` read in outline | **settled**: read whole; no copy of its own | `sc:489-543` |
| no test was run | **still true** | nothing was built or run by this reading either |

Still not determined after this reading:

- Whether a `?` or a template hole may stand in `LIMIT` / `OFFSET`: not read
  (section A's).
- Sections 4 to 8 and A: not read (another reader's).
- `docs/spec/catalog.md` CT2 (lines 48-96) names two boundary `Revalidate`
  sites and three in-statement ones; the code calls `Revalidate` at more
  sites (`cd:1566-1590` the statement head's scope, and `cd:6726`, `cd:7036`,
  `cd:7322`, `cd:7908`, `cd:7997`, `cd:12582`, `cd:16216`, `cd:22110`,
  `src/exec/index_purge_driver.cpp:39`, `src/exec/cabin_optimizer_exec.cpp:43`,
  `src/exec/heap_release.cpp:42`). Whether the spec's count is meant as
  exhaustive is `unverified`; it is a doc/code difference to raise, not a
  finding about behaviour.
- `include/kds/exec/template_table.hpp:43-45`'s header comment ("What is not
  kept: a statement's parse...") disagrees with the struct below it, which
  keeps parses (`:55-73`). A stale comment; which one states the contract is
  for `docs/spec/template.md` to say, and that file was not re-read here.

## Q-a. Is there a per-relation version every DDL on that relation moves, visible on every core?

**No.** On `wf-tmpl-ab-001` at `55f069866`, `include/kds/catalog/catalog.hpp`
and `src/catalog/catalog.cpp` were read for every counter, and no member is a
per-relation version or generation.

What exists:

| counter / fact | scope | where | visible on another core without `Revalidate`? |
|---|---|---|---|
| the instance schema word | instance, one atomic | `include/kds/catalog/instance_words.hpp:37` `std::atomic<std::uint64_t> schema_word{0};` (contract `:30-36`, `cath:261-274`); read by `schema_word_now()` `cath:312-314` | yes |
| `catalog_version_` | **one core's** catalog object | `cath:1740`; `catalog_version()` `cath:1467` (comment `cath:1455-1466`) | no; `docs/spec/catalog.md:40-43`: nothing shared may be validated against it |
| `cache_built_at_` | one core | `cath:1746`, `cache_built_at()` `cath:294`, `MemoIsCurrent()` `cath:323-326` | no |
| `CatalogCache::generation_` | one core, the whole memo | `include/kds/catalog/catalog_cache.hpp:339`; `++generation_` `src/catalog/catalog_cache.cpp:219` | no |
| `views_seen` | instance, one atomic, moves only up | `include/kds/catalog/instance_words.hpp:70`; `cat:4133-4151` | yes |
| `DdlGeneration` / `open_ddl_` | instance | `include/kds/txn/instance_visibility.hpp:391-398`, members `:731-732` | yes |
| `AdminPlans` counters | instance | `include/kds/exec/admin_plans.hpp:295`, `:299`, `:424-430` | yes |
| relation `oid` | per relation, tombstoned, never reissued | `include/kds/catalog/rows.hpp:35-48` (`SysObjectRow`, no version field) | a row fact |
| `SysColumnRow::generation` | per column | `include/kds/catalog/rows.hpp:284`; moved only at `cat:2177`: `row.generation = schema.value().columns[pos].generation + 1;` (a slot-reusing `ADD COLUMN`) | only through a core's memo |
| `ColumnSetDigest(const Schema&)` | per relation, **computed**, not stored | `include/kds/catalog/schema.hpp:345-363`: FNV-1a over each column's pos, oid, generation, flags less `kColumnSlotClean`, type, len, name | only through a core's memo |

`SysTableRow` (`include/kds/catalog/rows.hpp:101` on) and `TableAccess`
(`include/kds/catalog/schema.hpp:439-677`) carry no version, stamp or
generation; `TableAccess` carries no relation name either. There is no
index-list generation and no per-relation counter for Cabins, foreign keys
or transitions.

`BumpVersion` (`cat:1118-1131`) is `++catalog_version_; cache_.Invalidate();
... BumpWord(cause);`. `BumpWord` (`cat:1133-1147`) is `fetch_add(1)` on the
word and `if (cache_built_at_ == prev) cache_built_at_ = prev + 1;`.
`Revalidate` (`cat:1149-1160`) drops a stale memo and does not touch
`catalog_version_`.

What each DDL kind moves:

| DDL | this core's `catalog_version_` | schema word | `DdlScopeFor` (moves `DdlGeneration`) | site |
|---|---|---|---|---|
| `CREATE TABLE` | yes | yes | yes, `cd:9245` | `cat:1302` (`InsertObjectRow`), `cat:1448` (`InsertRelationRow`), `cat:1469` (`InsertColumnRow`) |
| `DROP TABLE` | yes | yes | yes, `cd:7652` | `cat:2748` |
| `RENAME TABLE` | yes | yes | **no** | `cat:1974`; called at `cd:7142` in `HandleAlter` `cd:6987-7332` |
| `RENAME COLUMN` | yes | yes | **no** | `cat:2077`; `cd:7119` |
| `ADD COLUMN` | yes | yes | yes, `cd:7404` | `cat:2202` (slot reuse), else `cat:1469` |
| `DROP COLUMN` | yes | yes | yes, `cd:7490` | `cat:2272` |
| `PURGE DROPPED COLUMNS` | yes, only if a flag was written | yes, same | yes, `cd:22274` | `cat:2320` (`MarkColumnsSlotClean`) |
| `CREATE INDEX` | yes | yes | yes, `cd:6831` | `cat:4764`; the online build's finish `cat:4788` (`ClearIndexBuilding`, from `src/exec/index_ddl.cpp:977`) |
| `DROP INDEX` | yes | yes | yes, `cd:6774` | `cat:4858` |
| `REINDEX INDEX` | yes | yes | yes, `cd:6748` | `src/exec/index_ddl.cpp:785` (`ForReindex`), `:1013` -> `cat:4764`, `:709` -> `cat:4858` |
| `CREATE CABIN` / `DROP CABIN` | yes | yes | **no** | `cat:3858`, `cat:3888` (`kWordMovesCabin`); `HandleCabin` `cd:6864`, `cd:6929`, `cd:6957`; also the Cabin controller, `src/exec/cabin_optimizer_exec.cpp:324`, `:341`, `:467`, and `cd:7220` |
| foreign key (in `CREATE TABLE`) | yes | yes | with its `CREATE TABLE` | `cat:4041` |
| `CREATE` / `DROP TRANSITION` | yes | yes | **no** | `src/exec/transition.cpp:440`, `:454` via `NoteDeclarationsChanged` (`cath:251`); `HandleTransition` `cd:7939` |
| `CREATE` / `DROP ASSERTION` | **no** | **no** | no | `src/exec/assertion_catalog.cpp:386-391` ("deliberately **no version bump**"), `:488-489`; `cd:7852`, `cd:7858`, `cd:7908` |
| `CREATE` / `DROP VIEW` | yes | yes | yes, `cd:16028` | `cat:4256`, `cat:4292`; and the object row `cat:1302` |
| `CREATE` / `DROP NAMESPACE` | yes | yes | yes, `cd:7739` | `cat:1302`, `cat:2575` |
| `CREATE` / `ALTER` / `DROP PLAN` | **no** | **no** | no | `cd:21412`, `cd:21615` -> `cd:21747`, `cd:5238` -> `cd:5287`, `cd:5216`; state in `AdminPlans` atomics |
| `CREATE` / `ALTER` / `DROP TEMPLATE` | yes | yes | no | `cd:4238`, `cd:4585`, `cd:4194`, each `NoteDeclarationsChanged` and `templates_->Clear()` (`cd:4239`, `cd:4586`, `cd:4195`) |
| `CREATE` / `DROP EXTENSION` | **no** | **no** | no | `cd:3737`, `cd:3760`; no bump in `src/exec/extension_catalog.cpp` |
| statistics `PUBLISH` and the rest of `HandleStatistics` | **no** | **no** | no | `cd:6334`, `cd:6502`, `cd:6542`; `cat:4524-4533` |
| `WAYSTONE ON` / `OFF` | yes | yes | no | `cat:3572`, `cat:3583` |

In every "yes / yes" row the bump is on the core that ran the DDL; another
core sees the **word** at once and sees the catalog content (and, where it
revalidates, its own memo rebuilt) only at its next `Revalidate`. Its own
`catalog_version_` does not move for another core's DDL.

**Could a set of per-relation facts stand in for the schema word?** Not with
what exists. The only per-relation candidates are `{oid, ColumnSetDigest}`
(R1's "each bound relation's ... oid and column-set generation"). A key of
those alone lets these slip past, each of which changes what a compile of a
statement on that relation reads:

- `CREATE INDEX`, `DROP INDEX`, `REINDEX INDEX`, and the online build's
  ready flag (the index list, sections 2 and C);
- `CREATE CABIN` / `DROP CABIN` and the controller's auto Cabins;
- `CREATE` / `DROP TRANSITION` (read by an insert's, an update's and the
  cost model's paths);
- a new child table's foreign key (the parent's `fkeys_in` moves with no
  change to the parent's columns);
- `RENAME TABLE` (the name -> oid binding moves; neither the oid nor the
  digest does) and namespace DDL;
- `CREATE` / `DROP VIEW` over the relation;
- what moves no counter even today: assertion, extension and plan DDL, a
  statistics publish;
- `PURGE DROPPED COLUMNS`' clean flag, left out of the digest by design
  (`include/kds/catalog/schema.hpp:345-363`).

Two further constraints, both from source: the digest is a function of a
core's memo, so it is only as fresh as the word-driven `Revalidate` that
rebuilt the memo - reading it without the word reads a possibly stale
schema; and a form shared by every core cannot be keyed on `catalog_version`,
which is one core's count.

Reading against the work order: under R1's last sentence ("Where no
per-relation version can stand for the instance's schema word, the word
stays in the key and H6's second half is reported refuted, not worked
around",
`instructions/v3.6.0/workorder-tmpl-ab-001-a-body-kept-compiled.md:234-236`),
the source at `55f069866` supports keeping the word. A per-relation counter
moved by every row of the table above would be new engine state `[design]`
and is not licensed by this census.

## Q-b. What moves the schema word that is not a DDL on a relation

Every site that moves the word, at `wf-tmpl-ab-001` `55f069866`:

| site | cause | DDL on a relation? |
|---|---|---|
| `cat:1249` | `FinalizeDeleteMarksAtMount` | no: mount |
| `cat:1302`, `cat:1448`, `cat:1469` | object / relation / column row inserts | yes; `cat:1302` also `CREATE NAMESPACE` and a view's object row |
| `cat:1974`, `cat:2077`, `cat:2202`, `cat:2272`, `cat:2320` | renames, `ADD`/`DROP COLUMN`, the purge's clean flag | yes |
| `cat:2575` | `DropNamespace` | no: a namespace |
| `cat:2748` | `DropTable` | yes |
| `cat:3572`, `cat:3583` | `WritePatternWaystone`: `WAYSTONE ON/OFF`, and `EndPatternsNaming` after a `DROP TABLE` (`cd:6320`) | **no**: an acceleration opt-in |
| `cat:3858`, `cat:3888` | Cabin create / drop, the controller's included | on a relation, but advisory acceleration; the controller's are unasked |
| `cat:4041` | `CreateForeignKey` | yes |
| `cat:4256`, `cat:4292` | view create / drop | a view |
| `cat:4764`, `cat:4788`, `cat:4858` | index create, ready, drop | yes |
| `cat:1163` | `InvalidateAfterCompensation` (`cat:1162-1164`), called at `cd:13043` in `EndDdlScopeById` when the transaction held DDL, **on commit and on rollback** | the end of a DDL transaction, a second move for the same DDL |
| `src/exec/transition.cpp:440`, `:454` | transition create / drop | yes |
| `cd:4194`, `cd:4238`, `cd:4585` | `DROP` / `CREATE` / `ALTER TEMPLATE` | **no**: a template |
| `cat:3240` (`BumpWord` alone, no version) | `AdoptRoot` `cat:3218-3248`: a new root of an index **or of the clustered tree** (`index_oid == 0`); callers `cat:3214` (`PublishRoot`, from `cd:9463` and `src/exec/index_maintain.cpp:276`), `cd:9671` (`LogTreeSplit`, from `cd:9411` and `cd:9624-9628`) | **no: ordinary DML** (a tree growing a level) |
| `src/txn/manager.cpp:311-316` (`fetch_add` on the word, outside the catalog) | `MoveSchemaWordIfCatalogWriter`: `if (txn.wrote_catalog_ && schema_word_ != nullptr) schema_word_->fetch_add(1)`; called at commit `src/txn/manager.cpp:365` and abort `:625`; `wrote_catalog_` set through `MarkHoldsDdl` `cd:13109` (callers `cd:13026`, `cd:13138`, `cd:13143`) | the decide of any catalog-writing transaction; a second or third move for one DDL |

Word pointer wired at `src/server/core_runtime.cpp:263-264` and
`src/server/expeditor.cpp:1449`. `PurgeSettledDeleteMarks` (`cat:1273-1276`)
and `DropCache` (`cat:1279-1287`) do not move it.

Consequences for a key that holds the word: (1) a relation's tree growing a
level drops every word-keyed entry in the instance; on a loading or growing
table this is a DML-rate event, bounded by the number of root growths (a
tree's height), not by DDL; (2) one DDL moves the word two to three times
(write, decide, compensation), so an entry kept between two of those moves
is dropped again; (3) `WAYSTONE ON/OFF` and template DDL on an unrelated
template drop every entry. The rate of (1) on the consumer bodies is
`unverified`; a counter of `AdoptRoot` calls during a run would read it.

## Q-c. `kept_chain` as it stands

`Key` (`include/kds/exec/kept_chain.hpp:65-73`, unchanged): `schema_word`,
`catalog_version`, `default_namespace`, `join_order`, `join_build_max_rows`,
`sort_max_rows`. The first two are filled by `ReadCatalogState`
(`kc:165-168`), the rest by the caller (`cd:14320-14324`).

Keep-time (`SlotsOf`, `kc:86-162`; `Keep` `kc:173-193`; `CompileOrServe`
`kc:231-267`). Declined shapes:

| declined | cite |
|---|---|
| a hoisted or aggregated chain | `kc:89` |
| no hole at all | `kc:91` |
| a step that is not `kLookup` / `kProbe` | `kc:109` |
| a step with `key_set`, `range`, `cabin`, `index`, `build`, `sub_chains`, `fn_residual`, `bool_residual` or `from_row` | `kc:110-115` |
| a relation whose `key_form != kKeyFormIssued` | `kc:116-119` |
| a key literal with `byte_offset == 0` | `kc:121-123` |
| a residual hole on a column that is not `int64` | `kc:144-147` |
| a bound value its slot does not admit (`Decline::kValue`) | `kc:125-128`, `kc:148-151` |
| a hole no slot covers | `kc:156-160` |
| the catalog state moved across the compile | `kc:257-265` |
| a statement that declined 4 times, for the next 64 executions | `kc:242-248` |

Serve-time (`Serve`, `kc:200-227`): kept and no decline record (`:204`);
`Fits` per slot (`:205-207`, `Fits` at `kc:80-83`); declarations replayed
(`:208-210`); the state read (`:211`); the key compared, a mismatch
resetting the slot (`:212-215`); the chain copied and `int_val` /
`raw_int_text` patched (`:216-225`).

`session.template_call() == nullptr` **is still in `keepable`**, at
`cd:14319` (quoted in section B). A `CALL`'s point read is not served from a
kept chain at `55f069866`.

## Q-d. Can `EmbeddedKeyWindowOf` / `EmbeddedRowId` refuse for a value in a way that changes shape beyond "no window"?

**Yes.** `src/exec/embedded_key.cpp` has no diff against `4cefe2534`;
`include/kds/exec/embedded_key.hpp` changed in comments only.

`EmbeddedKeyWindowOf` (`src/exec/embedded_key.cpp:65-107`):

| outcome | cite |
|---|---|
| `InvalidArgument` for a shape that is not a window | `:70-75` |
| the encoder's refusal passed through | `:79-80`, `:86-89`; `CodeOf` `:23-43` -> `EncodeIndexKeyColumn`: non-integer `InvalidArgument` `src/exec/index_key.cpp:77-82`, integer outside the column's width `OutOfRange` `:83-87`, `NULL` `NotImplemented` `:169-177`, `bool` not 0/1 `:196-199` |
| `from.code > to.code` -> `nullopt` | `:90` |
| `window.hi = hi >= kMaxKeystoneId ? kMaxKeystoneId : hi + 1` (the clamp) | `:104` |
| `lo > hi` -> `nullopt` | `:105` |

`EmbeddedKeyId` (`:47-63`) refuses `OutOfRange` for the one key the id space
cannot name (`:57-61`).

Three findings:

1. At compile every refusal and every empty window collapse to "no window":
   `return window.ok() ? window.value() : std::nullopt;` (`sc:1325`). But
   "no window" is not a terminal shape: the step falls through to the index,
   Cabin, filter and build arms (`sc:4105-4252`). The value therefore
   decides among every lower arm of the ladder, not between "window" and
   "walk".
2. **A non-empty window is itself two shapes.** `lo == hi` compiles
   `kLookup` with a literal the compile built and no `byte_offset`
   (`sc:4095-4101`); any other window compiles `kRange` (`sc:4102-4104`). A
   two-sided range on the last key column whose bounds are equal, or one the
   clamp at `:104` collapses at the top of the id space, becomes a lookup.
   `WriteKeyOf` reads the same test (`sc:2921-2924`).
3. For a `from_row.embedded` operand that is a literal, nothing is encoded
   at compile; the refusal surfaces per outer row at run time
   (`src/exec/step_vm.cpp:720-745`: `NotImplemented` / `OutOfRange` from
   `EmbeddedKeyId` gives no row, any other status is an error). A patched
   literal there needs no shape check, only the column's coercion.

`EmbeddedRowId` is now `cd:14684-14723` (callers `cd:11163`
`ConflictTupleKeyOf`, which maps a refusal to `nullopt`; `cd:11607` the
insert; `cd:17598` the key `UPDATE`). It refuses `NULL` `InvalidArgument`
(`:14693-14697`), a coercion refusal (`:14698-14701`), `EmbeddedKeyId`'s
refusal (`:14705-14709`) and a `keyidentity` mismatch (`:14713-14719`).
These are statement refusals on the write paths, with no compiled shape
behind them; their place in a kept write is sections 4 to 7's, **not read**
here.

## Q-e. `template_table.hpp`

`include/kds/exec/template_table.hpp` (no `.cpp` exists; +27/-7 against
`4cefe2534`):

| question | answer | cite |
|---|---|---|
| what an entry holds | `KeptTemplate`: `name`, `namespace_oid`, `def`, `statements{hole_text, parse}`, `parameter_types` (new since the census), `schema_word` | `:54-95`; `parameter_types` `:86`; `schema_word` `:87-88` |
| new helpers | `KeptParseOf` | `:102-107` |
| which statements get a kept parse | all but `kCheck` | `KeepStatementParses` `:110-125`, skip `:119` |
| how an entry is keyed | by the **case-folded name alone** (`Folded` `:206-212`), and found only under the caller's schema word | `Find(name, schema_word)` `:136-148` |
| partitioning | `kPartitions = 16`, `std::hash(folded) % kPartitions`, one latch a partition (`LatchKind::kPlanTable`) | `:129`, `:213-215`, `:202` |
| how an entry is dropped | found under another word -> erased in `Find`; a full partition first drops its entries under another word in `Keep`, then gives up if still full; `Clear` drops all | `:142-145`, `:168-181`, `:189-194` |
| what `Find` compares | the folded name and `entry->schema_word == schema_word`; **not the namespace** | `:136-148` |
| memory bound | `kMaxKeptPerPartition = 64`: 1,024 definitions; **no byte bound** | `:132` |
| per-definition bounds | 64 statements, 16 parameters, 32 carried names | `include/kds/exec/template_catalog.hpp:86-91` |
| other readers | `Held` / `Holds`, for `sys.templates` | `:152-162`; `src/server/sys_views.cpp:1235` |
| owner | the `Expeditor`: one table for the instance | `include/kds/server/expeditor.hpp:1068-1069` |

At the `CALL` head (`cd`):

- the word is read **before** the lookup and before the row read:
  `const std::uint64_t word = catalog_.schema_word_now();` (`cd:4879`),
  then `templates_->Find` (`cd:4880-4881`), then `exec::FindTemplate`'s row
  read on a miss (`cd:4883`);
- a read definition is stamped with the word read first:
  `read->schema_word = word; templates_->Keep(read);` (`cd:4901-4902`), so a
  DDL between the word's read and the row's read leaves an entry stamped
  with the older word, which the next `Find` drops;
- the namespace is compared after the lookup (`cd:4905-4912`), not in the
  key: two templates of one folded name in two namespaces share one slot;
- `Clear` is called by every template DDL (`cd:4195`, `cd:4239`, `cd:4586`);
- a kept parse is bound by `BindKeptStatement` (`cd:4607-4623`, used at
  `cd:4969-4972`) and `BindCarriedStatement` (`cd:4631` on); the switch is
  `template_parses_kept_`, `include/kds/server/command_dispatcher.hpp:4053`;
- a `CALL`'s body statements are dispatched inside the one statement head
  (`StatementEpochScope` `cd:1566-1590`, constructed once at `cd:1644`;
  body dispatch `cd:5067-5069`), with no `Revalidate` between two of them.

The old cites `template_table.hpp:87-88` and `:136-142` hold.

Bearing on S1: the table is already the instance-wide, word-keyed structure
the work order names; re-keying it by "the template's own" key needs the
word replaced, and Q-a reads that nothing per-relation can replace it. Its
drop rule inherits every row of Q-b's table, the clustered root growth
included.

## Recommendations

Each is `[design]`, CLA's proposal, decided by the operator.

- Recommendation: keep the schema word in the S1 key and report H6's second
  half refuted. / Basis: Q-a; R1's last sentence. / Trade-off: an unrelated
  DDL, a tree's root growth, `WAYSTONE ON/OFF` and a second template's DDL
  each drop every kept form; the cost is a recompile per form per move.
- Recommendation: before S1, count `AdoptRoot` calls during one consumer
  run. / Basis: Q-b item (1) is the only word move driven by DML; its rate
  bounds how often a kept body is recompiled under load. / Trade-off: one
  spike counter, never committed, inside S0's budget.
- Recommendation: if the operator wants H6's second half, the least new
  state that carries it is a per-relation counter moved at every
  `BumpVersion` site that names a relation, held in an instance-shared
  table, with the root-growth move left on the word. / Basis: the Q-a table
  lists the sites; all but assertion, plan, extension and statistics already
  pass through `BumpVersion`. / Trade-off: new shared state on a
  `[quiet-wrong]` path, a test per DDL kind, and the four families that move
  nothing today need their own answer; outside what TMPL-AB-001 licenses as
  written.
- Recommendation: S1's "test per member" list takes the (S) rows added in
  section 0.4 and the new inputs of sections 1 to 3 and C, in particular the
  embedded `lo == hi` rule, the `PLAN` clause, `ORDER BY` + `LIMIT` over a
  unique index, and `LIMIT + OFFSET` against `sort_max_rows`. / Basis: each
  is a compile input absent from the old census. / Trade-off: more cells
  before the first kind is kept.
- Recommendation: file the `AnyView` reading (ever seen, not existing) where
  the kept chain's rule is stated. / Basis: section B; a volume that ever
  held a view serves no kept chain. / Trade-off: none for this order; it
  narrows what an A/B on such a volume reads.

## Verification

- Method: `git diff -U0 4cefe2534 55f069866` hunk mapping for every old
  cite, text compared; the named functions read at `55f069866`.
- Outcome: all cites of sections 0, 1, 2, 3, B, C map to identical text
  except `cd:11653`.
- Not verified: anything by execution (nothing was built or run); sections 4
  to 8 and A; `docs/spec/template.md`; the rate of root growth on a consumer
  body; whether `LIMIT` admits a hole.
- The worktree's only untracked file at the time of writing is
  `tools/tmpl_ab_001_s0_premise.py`, which this reading did not create or
  touch.
