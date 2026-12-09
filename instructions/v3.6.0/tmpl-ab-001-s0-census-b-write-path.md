# TMPL-AB-001-S0 census, appendix B - GB-S0's census re-read at `55f069866`: the write path and the call (sections 4 to 8, A; maps M-1 to M-4)

Appendix to `tmpl-ab-001-s0-census.md`, which carries the stage's reading and designs;
this file is the cite-by-cite table behind its §2, §3.2 and §5. Written
2026-12-09 by a reading agent of the S0 session and kept as it reported,
but for this header. "The brief" in its §1 is the S0 session's request to
the agent, whose two premises the source contradicted.

Scope: `instructions/v3.6.0/gb-s0-hole-census.md` (written against `4cefe2534`) re-read
against worktree `wf-tmpl-ab-001` at `55f069866`. Read-only: nothing was built, run or
edited in the worktree. Sections 0 to 3, B, C and D belong to another reader and are not
covered.

Every current cite below is `[source-read]` on `wf-tmpl-ab-001` at `55f069866` unless a
row says `unverified` or `not read`. Old-commit text was read from `git show 4cefe2534:<path>`
copies kept outside the tree and compared with `diff`
over function ranges.

Abbreviations: `cd` = `src/server/command_dispatcher.cpp`, `cdh` =
`include/kds/server/command_dispatcher.hpp`, `sc` = `src/exec/step_compiler.cpp`,
`sch` = `include/kds/exec/step_compiler.hpp`, `kp` = `src/parser/kept_parse.cpp`,
`tc` = `src/exec/template_catalog.cpp`, `tch` = `include/kds/exec/template_catalog.hpp`,
`tt` = `include/kds/exec/template_table.hpp`, `kwp` = `src/server/kwp_session.cpp`.

Dependency tags used in the maps: **C** = a function of (catalog + statement text) alone;
**V** = the call's values; **S** = storage (pages, locks, undo, WAL, registries in memory);
**X** = session or transaction state (isolation, role, namespace, the open transaction).

## Contents

1. Two premises of the brief the source contradicts
2. Files unchanged since `4cefe2534`, and the line shift
3. Section 4 - keyed update and its `RETURNING`
4. Section 5 - index update
5. Section 6 - keyed delete
6. Section 7 - `INSERT ... VALUES`
7. Section 8 - `SELECT ... FOR UPDATE`
8. Section A - how a hole is represented
9. New pre-walk computation the old census does not list
10. M-1 the call's head
11. M-2 a body statement's dispatch inside a call
12. M-3 `WithReturning` for a carrying write
13. M-4 a `FOR UPDATE` read followed by an `UPDATE` of the same key
14. Staleness-key inputs (three flat lists)
15. Not read
16. Recommendations

---

## 1. Two premises of the brief the source contradicts

| premise | source | cite |
|---|---|---|
| `LocateByTupleKey` takes a leaf hint | Its third parameter `storage::PageAccess leaf` is the **latch mode** of the leaf the descent returns: "`leaf` is exclusive for every caller that writes the slot it is handed, and shared for a locking read". No caller passes a page id. | `cd:13182-13211` (comment at `cd:13190-13191`), decl `cdh:3458-3459` |
| `KeySet::items = {key, leaf}` carries a page | `KeySet::Item::leaf` is "the first leaf of the conjunct that names the value" - an index into the boolean tree's leaves, not a page. | `include/kds/exec/step_chain.hpp:600-612` |

Consequence: on `wf-tmpl-ab-001` at `55f069866` no write descent, no locking read and no
`RETURNING` read accepts or produces a remembered leaf. The only remembered `(page, slot,
epoch)` in the tree is the read VM's memo of a `SELECT` chain (`src/exec/step_vm.cpp:762-779`
use, `:832-842` set, fields `:3625-3630`), which no write path reaches.

## 2. Files unchanged since `4cefe2534`, and the line shift

`git diff --stat 4cefe2534 55f069866 -- <path>` is empty for `src/exec/set_expr.cpp`,
`include/kds/exec/set_expr.hpp`, `src/exec/row_codec.cpp`, `src/exec/kept_chain.cpp`,
`src/exec/hashed_key.cpp`, `src/exec/heap_store.cpp`. An old cite into one of these holds at
the same line (`set_expr.cpp:411-427` and `set_expr.hpp:113-116` were re-read; the other
lines of these files hold by this argument only).

Changed: `cd` (3,802 lines of diff), `sc` (hunks at 1619-1770, `CompileAssignments`, after
`WriteKeyOf`, `CompileBound`), `sch`, `kp` (+17), `include/kds/parser/kept_parse.hpp`
(+8/-1), `tc` (+764), `src/parser/parser.cpp` (+371), `tt`, `include/kds/server/session.hpp`,
`kwp` (8 lines), `src/storage/btree/btree.cpp` (315 lines).

Shift of `cd` from old to current: +1245 at `InsertInner`, +1503 at `WithReturning`, +1511 at
`UpdateInner`, +1556 at `UpdateParsed`, +1886 at `RunLockingRead`, +1941 at
`FoldTupleKeyWindow`, +2211 at `DeleteInner`.

---

## 3. Section 4 - keyed update and its `RETURNING`

Path: `UpdateInner` -> `ParseKeepingShape` -> `UpdateParsed`. "There is no single compiled
object" **holds**: `UpdateParsed` on `wf-tmpl-ab-001` at `55f069866` builds a
`std::vector<CompiledAssignment>`, one `Step`, a `WriteWalk` and locals, and keeps none.

### 3.1 The path and the pre-walk table

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `UpdateInner` is the entry | `cd:14863` | `cd:16374-16388` | holds | `ParseKeepingShape` at `cd:16379`, `UpdateParsed(...)` at `cd:16386-16387` |
| `ParseKeepingShape`: a kept parse is `Materialize()`d | `cd:9093-9117` | `cd:10338-10362` (`kept->Materialize()` at `cd:10347`) | holds | body identical by `diff` |
| `UpdateParsed` | `cd:15726` | `cd:17282-18398` | changed | pre-walk changed only by KEY-AA-001-S5 (rows below); the walk tail gained `move_key` |
| relation oid, `TableAccess`, `CheckWriteAdmission` (catalog, no value) | `cd:15737-15765` | resolve `cd:17293-17297`, `ReadBorrow` `cd:17302-17303`, `InitTableAccess` `cd:17305`, `ReturningWithoutTransaction` `cd:17309`, `CheckWriteAdmission` `cd:17319` (def `cd:9731-9759`) | holds | `CheckWriteAdmission` also reads the assertion registry (`enforcer_->CannotEnforce(oid)`, `cd:9744`), which is memory state, not catalog |
| `CompileAssignments` -> `std::vector<CompiledAssignment>` | `cd:15791`, `sc:2677-2782` | `cd:17348-17353`, `sc:2705-2824` | **changed** | new out-parameter: "`std::optional<std::uint32_t> key_at; ... exec::CompileAssignments(ta, stmt.assignments, &compiled, &resolve_subquery, &key_at)`"; a tuple key assignment is admitted on a btree that declares its key (`entry.key = keystone \|\| embedded;` `sc:2785`), refused only on a hidden Keystone (`Unsupported`, `sc:2766-2772`) and a heap (`NotImplemented`, `sc:2773-2779`) |
| `values[i] = stmt.assignments[i].val` for a bare literal, read from the AST | `cd:15802-15807`; `sch:288-289` | `cd:17372-17378`; `sch:287-288` | **changed** | the copy line is the same ("`if (compiled[i].expr == nullptr) values[i] = stmt.assignments[i].val;`" `cd:17376`); the next line is now "`if (!compiled[i].key) assigned.push_back({compiled[i].column_no, &values[i]});`" `cd:17377` - a key assignment is not an assigned cell. `CompiledAssignment` gained `bool key` (`sch:294-297`) |
| `CompileWhere` -> one `Step`, always `kind = kScan` | `cd:15813-15816`, `sc:2814-2816`, `sc:2853` | `cd:17384-17387`, `sc:2843-2848` (signature), `sc:2858` ("`out.kind = AccessKind::kScan;  // the caller walks the relation itself`") | holds | |
| Cabin witness, SET read mask, Transition and FK assignment lists | `cd:15846-15887` | `CabinsWitness(ta)` `cd:17424` (`cdh:3129`), `hooked` `cd:17425`, `set_read_mask` `cd:17426-17429`, transitions `cd:17436-17447`, `fk_assignments` `cd:17457-17465` | holds | |
| FK forward hoist `ResolveForeignKeyParents`, per call | `cd:15901-15914` | `cd:17469-17492` | holds | |
| `DeclaredWriteBorrow(ta, stmt.where)` folds the AST's WHERE into `LockKey::Range(oid, lo, hi)` | `cd:15939-15940`, `cd:17720-17753` | call `cd:17517-17518`; def `cd:19648-19681` (fold at `cd:19669`, one-key window answers none at `cd:19678`, range at `cd:19680`) | holds | |
| `StatementWritePlan(...)` | `cd:15949`, `cd:13661-13675` | call `cd:17527`; `WritePlanFor` `cd:15164-15179`; `StatementWritePlan` `cd:15181-15209` | holds | body identical by `diff`; see section 9.2 for what a stored clause costs here |
| `walk.BoundBy(FoldTupleKeyWindow(ta, stmt.where), pin)` | `cd:15952`, `cd:17643-17718`, `cd:15394-15413` | call `cd:17530`; `FoldTupleKeyWindow` `cd:19584-19646`; `BoundBy` `cd:16928-16955` | **changed** | `FoldTupleKeyWindow` lost its `unfolded` bookkeeping: the old lines "`if (w.unfolded == nullptr) w.unfolded = &cond;`" and "`unread(cond);`" are gone; a conjunct that does not fold is now "`continue;`" (`cd:19602`, `cd:19611`). The fold itself is unchanged |
| `WriteKeyOf` in `WriteWalk::PointKey`, re-derived per execution | `cd:15370-15375`, `sc:2871-2884` | `cd:16904-16909` (`exec::WriteKeyOf(ta_, predicates_)` at `cd:16906`); `sc:2913-2926` | holds | |

### 3.2 Literal sites

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `WHERE <tuple key> = <lit>` lands in `Step::residual`; the key is not stored | `sc:2853`, `sc:2873-2877` | `sc:2858`, `sc:2895` (`LowerComparison(scope, cond, out.residual)`), `sc:2915-2919` | holds | literal copied at `sc:470` ("`pred.rhs.literal = cond.val;`") |
| the same literal's second reader is the AST (`FoldTupleKeyWindow` / `DeclaredWriteBorrow`) | `cd:17658-17681` | `cd:19591-19611` (`TupleKeyLiteral` def `cd:12760-12784`) | holds | the WHERE is folded **twice** per statement: inside `DeclaredWriteBorrow` (`cd:19669`) and again for `BoundBy` (`cd:17530`) |
| embedded key pinned whole: `WriteKeyOf` returns the encoded id | `sc:2878-2882` | `sc:2920-2924` | holds | |
| `SET col = <bare literal>`: `Assignment::val` -> `values[i]`, typed per row at `EncodeAssigned` | `cd:15805`, `cd:16182` | `cd:17376`; `exec::EncodeAssigned(ta.schema, ta.layout, id, payload_copy, assigned, ...)` `cd:18032-18036` | holds | |
| `SET fk_col = <bare literal>`: `constant = a.val` | `sc:2749-2752` | `sc:2794` ("`if (fk != nullptr) entry.constant = a.val;`") | holds | |
| `SET fk_col = <constant expression>`: folded | `sc:2773-2775` | `sc:2815-2816` | holds | quoted line identical |
| literal operand in a SET expression: `TypedSetExpr::literal`, `CoerceInto` | `src/exec/set_expr.cpp:411-427`, `:434-489` | same lines | holds | file unchanged; `:411-427` re-read, `:434-489` by the unchanged-file argument |
| scalar subquery in SET runs once | `cd:15783-15789`, `set_expr.hpp:113-116` | `cd:17336-17347`; `include/kds/exec/set_expr.hpp:113-116` | holds | |

### 3.3 `RETURNING`

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `WithReturning` runs after the write | `cd:14175` | `cd:15678-15838` | holds | guard is a text scan of every write: `ContainsWordIgnoringCase(line, "RETURNING")` `cd:15681` (def `cd:8098`) |
| it parses again or materializes the kept parse again | `cd:14181-14182` | `cd:15685` | holds | a second full AST copy per carrying write |
| resolves the relation and `InitTableAccess` again | `cd:14209-14214` | `cd:15713-15717` | holds | |
| types each item with `exec::TypeQueryExpression` | `cd:14245-14280` | `cd:15761-15784` (`add_field` `cd:15727-15737`, `column_node` `cd:15738-15745`, resolver `cd:15746-15760`) | holds | |
| reads the rows from the transaction's trail | `cd:14286-14292` | `cd:15787-15804` | **changed** | the filter gained an action for a key placed over a tombstone: "`const bool placed = e.action == txn::TrailAction::kInsert \|\| e.action == txn::TrailAction::kInsertOver;`" and "`(wrote == kInsert && placed) \|\| (wrote == kOverwrite && placed)`" |
| evaluates each item per row | `cd:14317` | `cd:15828` | holds | each row is found by a descent first: `ReadRowByKey` `cd:15816` (def `cd:10509-10518`) - a per-row cost the old census's paragraph does not name |
| a `?` in a `RETURNING` item is not reached; the parse is not kept | `kept_parse.hpp:34-37`, `kp:84-87` | `include/kds/parser/kept_parse.hpp:28-40`; `kp:84-87` | holds | `Body(UpdateStmt&)` still walks assignments and WHERE only |

**FQ row "holds with two corrections"** still reads the same on `wf-tmpl-ab-001` at
`55f069866`: `WriteKeyOf`'s key is recomputed from the `Step` each run (`cd:16906`), and the
AST's WHERE has two readers besides the `Step`.

---

## 4. Section 5 - index update

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| arm chosen and keys collected per execution inside `WriteWalk::WriteByKeys` | `cd:15236-15327` | `cd:16770-16861` | holds | |
| `CompileWhere`'s `Step` compiled per statement | `cd:15813-15816` | `cd:17384-17387` | holds | |
| unique key named whole: `WriteIndexKeyOf` encodes the key bytes | `cd:15273-15276`, `sc:2897-2928` | `cd:16807-16814`; `sc:2954-2985` (`EncodeIndexKeyColumn` `sc:2974`; skips `!ix.unique \|\| ix.building \|\| ix.keystone` `sc:2960`) | holds | |
| `WriteIndexArmOf` = `IndexProbeOf(..., with_lists=true, only)` | `cd:15314-15317`, `sc:2930-2947` | `cd:16848-16859`; `sc:2987-3004` | holds | gated by `d_.indexes_enabled_` (a setting, `cdh:633-634`) |
| tuple keys collected per call: `UniqueKeyRun`, `IndexArmKeys`, `KeystoneWindowKeys` | `cd:15277-15278`, `cd:15295-15297`, `cd:15318-15322` | `cd:16807-16814`, `cd:16825-16832`, `cd:16848-16859`; defs `cd:14804`, `cd:14827`, `cd:14817` | holds | the three bodies were not read |
| rank against the tuple key range: `WriteRangeOutranksIndex` | `cd:15303-15306`, `sc:2949-2953` | `cd:16837-16840`; `sc:3006-3010` | holds | |
| value list arm (`WriteKeySetOf`) | not listed | `cd:16794-16802`; `sc:2943-2946` | n/a | present in the old tree inside the same range; named here because `PinIsMet` calls it again (section 9.2) |

`WriteWalk` (old `cd:14889-15725`, current `cd:16400-17280`) differs from the old class only
in `Judge`: a tombstone under a placed-over key is read through undo (`TombstoneUnder`, new;
`[source-read]` by `diff`), KEY-AA-001's. Nothing in `WriteByKeys`, `PointKey`, `BoundBy` or
`PinIsMet` changed.

**FQ row: holds.**

---

## 5. Section 6 - keyed delete

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `DeleteInner` | `cd:20267` | `cd:22478` | holds | |
| `ParseKeepingShape` | `cd:20272` | `cd:22483` | holds | |
| relation resolve and `TableAccess` | `cd:20280-20291` | resolve `cd:22492-22496`, `ReadBorrow` `cd:22498-22499`, `InitTableAccess` `cd:22501` | holds | `AnalyzeWithReturning` `cd:22489`, `ReturningWithoutTransaction` `cd:22504` |
| `CheckWriteAdmission` | `cd:20299` | `cd:22510` | holds | |
| `CompileWhere` | `cd:20305-20308` | `cd:22516-22519` | holds | `NoteStatementCompiled` `cd:22521` |
| `WriteWalk` | `cd:20314` | `cd:22525` | holds | `WriteSliceFor` `cd:22526` |
| `DeclaredWriteBorrow(ta, stmt.where)` | `cd:20328` | `cd:22539` | holds | |
| `StatementWritePlan` | `cd:20330` | `cd:22541` | holds | |
| `BoundBy(FoldTupleKeyWindow(...))` | `cd:20333` | `cd:22544` | holds | `Unmet` `cd:22545`, `NoteWritePlan` `cd:22546`, `BorrowOrWait(declared, kFutile)` `cd:22547-22553` |
| per row: Transitions, reverse FK check, assertion departure | `cd:20388-20420` | `mark` `cd:22558-22639`: `Claim(..., kExclusive)` `cd:22591-22592`, `CheckTransitionDelete` `cd:22602-22606`, `CheckNoChildrenBeforeDelete` `cd:22615-22628`, `DeleteMarkClaimed(...)` `cd:22632` | **changed** | the assertion departure, the undo record, the mark, the log record and the retire note are no longer inline: they are `DeleteMarkClaimed` (def `cd:22381`), shared with a key `UPDATE`'s old-key half. New local before `mark`: "`PageId noted_leaf = kInvalidPageId;`" |
| `WHERE <tuple key> = <lit>` -> residual; key re-derived | `sc:2853`, `sc:2873-2877` | `sc:2858`, `sc:2915-2919` | holds | point arm: `mark_at` `cd:22650-22660` (`LocateByTupleKey` `cd:22651`), `PointKey` `cd:22662-22663`, `WriteByKeys` `cd:22686` |
| the same, in the AST | `cd:20328`, `cd:20333` | `cd:22539`, `cd:22544` | holds | |

**FQ row: nothing to contradict**, as before. "Nothing else is computed before the walk"
holds for the pre-walk; `DeleteMarkClaimed`'s body was not read.

---

## 6. Section 7 - `INSERT ... VALUES`

"No compiled structure exists" **holds** on `wf-tmpl-ab-001` at `55f069866`.

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `InsertInner` | `cd:9119` | `cd:10364-10374` | holds | |
| `ParseKeepingShape` | `cd:9121` | `cd:10366` | holds | |
| `InsertParsed` | `cd:9285` | `cd:10530-10800` | holds | the body before the row loop is identical by `diff` |
| `InsertOneRow` | `cd:10088` | `cd:11528` | **changed** | new parameter `bool moved` (a key `UPDATE`'s new-key half calls it with `/*moved=*/true`, `cd:17784`); when `moved`, the Transition insert check (`cd:11654-11655`) and the unique-key check (`cd:11668-11676`) are skipped |
| relation resolve, `TableAccess`, `CheckWriteAdmission` | `cd:9322`, `cd:9352`, `cd:9368` | `cd:10564-10572`, `cd:10597`, `cd:10613` | holds | before them: the row cap `too_many` `cd:10535-10559` (setting `max_insert_rows_`), `ReadBorrow` `cd:10576-10577`; after: relation `IX` `cd:10629-10632` |
| KWP load's described oid + column-set digest | `cd:9405-9413` | `cd:10650-10658` | holds | |
| column list -> target columns | `cd:6917`, `cd:7008`, `cd:7097-7101` | `InsertTargetColumns` `cd:8121-8144`, `NormalizeListedInsertRows` `cd:8219-8279`, `NormalizeInsertRows` `cd:8306-8312` | holds | `InsertTargetColumns` is called once **per value expression** (`cd:8179`), each call a `FindColumn` per listed column |
| positional shape; a `NULL` tuple key value means "issue an id" | `cd:7102-7110`, `cd:7147-7155` | `cd:8313-8321`, `cd:8358-8368` | holds | lines `cd:8313-8321` are identical to old `cd:7102-7110` |
| VALUES expressions: `TypeSetExpression` then `EvaluateSetExpression` | `cd:6963-6988` | `cd:8172-8200` (`TypeSetExpression` `cd:8183`, `EvaluateSetExpression` `cd:8194`) | **changed** | new parameter `bool fold = true` (GB-S1): registration calls it with `fold = false`, which "types every expression and evaluates none". At a call the default runs, unchanged. "`parser::InsertStmt out = written;`" copies the whole statement at `cd:8176`, as the old line `cd:6966` did |
| `ON CONFLICT` arbiter | `cd:9450-9455` | `cd:10694-10700` (`ResolveConflictArbiter` def `cd:11076`) | holds | DO NOTHING pre-pass `cd:10702-10721` |
| FK forward hoist over every row | `cd:9503-9512` | `cd:10748-10757` | holds | |
| named key -> `KeystoneIdOf(key)`, range refusal | `cd:10148-10156` | `NamedKeyId` `cd:11510-11524`, called `cd:11577`; `KeystoneIdOf` `cd:8397-8404` | **changed** | the inline code is now the helper `NamedKeyId` |
| embedded key: `EmbeddedRowId` | `cd:10179-10187`, `cd:13181` | `cd:11599-11610`; def `cd:14684` | holds | |
| hashed key: `HashedKeyHomeOf` | `cd:10187-10191` | `cd:11611-11615` | holds | |
| FK per-row answer, Transition initial-state check | `cd:10209-10230` | `cd:11637-11645`, `cd:11654-11655` | holds | Transition check skipped when `moved` |
| unique keys `UniqueKeysOf` + `CheckUniqueKeys` | `cd:10241-10247` | `cd:11668-11676` (defs `cd:19765`, `cd:19785`) | holds | skipped when `moved` |
| assertion admission and reservation | `cd:10249-10276`, `cd:10645` | `enforcer_->AdmitInsert` `cd:11704-11712`; `ReserveInsert` `cd:12145` | holds | |
| `EncodeRow` | `cd:10308-10312` | `cd:11735-11744` | holds | |
| id issue `AllocateRowId`, placement, Cabin witness, index maintenance | `cd:10498`, `cd:10608`, `cd:10629` | `AllocateRowId` `cd:11975`; `BtreeInsert` `cd:11805`, `HeapInsert` `cd:11845`; `NoteCabinWrite` `cd:12100`; `MaintainIndexes` `cd:12121` | holds | new beside them: `NamedKeyVerdict` `cd:11868` (def `cd:10848`), `NoteInsertOver` `cd:12175` (a key placed over its tombstone), `NoteInsert` `cd:12186` |

**FQ row: nothing to contradict**, as before; the saving of a kept form is still name
resolution and expression typing only.

---

## 7. Section 8 - `SELECT ... FOR UPDATE`

"It never calls `exec::Compile` and never reaches `kept_chain::CompileOrServe`" **holds**:
`RunLockingRead` on `wf-tmpl-ab-001` at `55f069866` calls `CompileWhere` and
`CompileSelectList` and a `WriteWalk`.

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| `HandleSelect` routes a lock clause to `HandleLockingRead` | `cd:12471`, `cd:12476` | `cd:14056-14057`; `HandleLockingRead` `cd:14062-14157` | holds | `HandleSelect` `cd:13975-14060` |
| refuses `ANALYZE` and a pinned caller | `cd:12489-12497` | `cd:14075-14083` | holds | |
| DC-R7's gates, then `RunLockingRead` | `cd:12573`, `cd:16523` | gates `cd:14092-14151`; call `cd:14156`; `RunLockingRead` `cd:18409-18629` | **changed** | the old inline `ORDER BY` / `LIMIT` / `OFFSET` refusals are replaced by "`if (Status s = LockingReadPagination(shape, at); !s.ok()) return Refused(s);`" (`cd:14154`, def `cd:182-204`), which admits `ORDER BY <one column> [ASC] LIMIT <n>` |
| `BeginWrite` | `cd:16531` | `cd:18417` | holds | |
| resolve + `CheckViewReads` + borrow positions | `cd:16543-16558` | resolve `cd:18429-18434`, `CheckViewReads` `cd:18436`, `ReadBorrow` and positions `cd:18438-18444` | holds | |
| `InitTableAccess` | `cd:16559` | `cd:18445` | holds | |
| `CompileWhere` | `cd:16567-16570` | `cd:18453-18456` | holds | |
| `CompileSelectList` | `cd:16572` | `cd:18458`; def `sc:3012-3020` | holds | |
| `WriteWalk` | `cd:16593` | `cd:18488` | holds | |
| `DeclaredWriteBorrow` on the WHERE as the relation's | `cd:16600-16602` | `cd:18501-18502` | **changed** | "`first_rows.has_value() ? std::nullopt : DeclaredWriteBorrow(ta, where_on_relation)`": a first-rows read declares no range |
| `BoundBy(FoldTupleKeyWindow(...))` | `cd:16603` | `cd:18503` | holds | no pin: a locking read takes no `PLAN` |
| arms `WriteByKeys` / `PointKey`, each row claimed in `U` | `cd:16618-16625` | `claim` `cd:18518-18527`, `claim_at` `cd:18529-18536`, `PointKey` `cd:18542-18547`, `WriteByKeys` `cd:18552-18557` | **changed** | "`bool answered = first_rows == std::uint64_t{0};`" (`cd:18540`); `WriteByKeys` only "`if (!answered && !first_rows.has_value())`"; the walk stops at `claimed.size() >= *first_rows` (`cd:18568-18571`) |
| `SelectList` is `f(catalog, select list)`, no literal | `sch:249-258` | `sch:249-258` | holds | same lines |

The old section names the claim pass only. The emit pass on `wf-tmpl-ab-001` at `55f069866`
(`cd:18585-18623`) descends again per claimed key - see M-4.

---

## 8. Section A - how a hole is represented

| claim | old cite | current cite | holds/changed | note |
|---|---|---|---|---|
| a `?` is `AstValue{kParam, byte_offset, int_val = ordinal, str_val = "?"}` | `src/parser/parser.cpp:323-331` | `src/parser/parser.cpp:323-331` | holds | same lines |
| in an expression it is an `Expr::kLiteral` node | `kp:136` | `kp:132-154` (`ExprOf`) | holds | |
| `hole_offsets_` by ordinal | `kp:163-167`, `:234-236` | `kp:238-241` | holds | `KeptParse::Of` `kp:213-243`; four statement kinds only `kp:220-223` |
| filled by a walk of a copy of the AST (`HoleWalk`) | `kp:76-119` | `kp:55-180` (`Body(InsertStmt&)` `kp:77-83`, `Body(UpdateStmt&)` `kp:84-87`, `Body(DeleteStmt&)` `kp:88`, `Cond` `kp:99-117`) | **changed** | `Cond` now also walks a compared value's expression: "`c.val_expr = ExprOf(c.val_expr); c.val_high_expr = ExprOf(c.val_high_expr);`" (`kp:103-104`, TMPL-AA-001-S3) |
| a filled value keeps the marker's byte | `kp:153-160`, `:138-142` | `Value` `kp:156-163`, `Take` `kp:166-174` | holds | |
| `Materialize()` copies the statement and fills it | `kp:288-294` | `kp:304-311` | **changed** | new first line "`if (folded.has_value()) return *folded;`": a statement with value arithmetic was filled and folded at `Bind` and `Materialize` returns a copy of that |
| `HoleValueOfLiteral` types the value when filled | `kp:181-201` | `kp:184-204` | holds | |
| `BindKeptStatement` returns null on any failure | `cd:3696-3712` | `cd:4607-4623` | **changed** | the last lines are now "`auto bound = parser::Bind(...); return bound.ok() ? bound.value() : nullptr;`": `Bind` can refuse (its fold) and a refusal is the text path |
| the lexer admits only `kIntLit`, `kNumLit`, `kStrLit` | `kp:185-189` | `kp:189-190` | holds | |
| `NULL` admitted for every parameter class | `tc:323` | `tc:759` | holds | `CheckTemplateArgument` `tc:757-784` |
| `TRUE`/`FALSE` are `kIdent` | `tc:339-342` | `tc:775-778` | holds | |
| the statement then runs `BindTemplateStatement`'s pasted text | `tc:350-368`, `cd:3848-3853` | `tc:786-804`; `cd:4968-4972` | **changed** | old: "`if (template_parses_kept_) {`"; current: "`if (template_parses_kept_ && !statement.reads_carried) {`" - a statement that reads a carried name is bound at its dispatch by `BindCarriedStatement` (`cd:4631-4670`, called `cd:5028-5032`) and **has no text path**: a NULL / TRUE / FALSE argument or a missing kept parse is a refusal (`NotImplemented`, `cd:4635-4639`, `cd:4646-4654`) |
| unkept: null kept parse or a differing hole count | `tt:93-106` | `tt:102-107` (`KeptParseOf`), `tt:110-125` (`KeepStatementParses`, `CHECK` skipped at `tt:119`) | holds | |
| `template_parses_kept_` off | `cd:3850` | `cd:4969` | holds | setter `cdh:2821` |
| the dispatcher picks the kept bind up by text match (`KeptFor`) | `cd:9075-9081` | `cd:10320-10326` | holds | identical by `diff`: "`Trim(line) != Trim(bound->text)`", a full string compare per pick-up |
| one parameter used twice is two holes with two bytes | `tc:359-365` | `tc:795-801` | holds | |

---

## 9. New pre-walk computation the old census does not list

All of `RunTemplateCheck`, `CheckOfCall`, `ReadsUnboundName`, `BindCarriedStatement`,
`CarrySink`, `BindCarried`, `HoleValueOfCell`, `ParameterSetType`, `NamedKeyId`,
`DeleteMarkClaimed` and `LockingReadPagination` are absent from `cd` at `4cefe2534` (a
`grep` of the old copy returns no match), so every row here is new since the old census.

### 9.1 GB-S1 - registration's compile

| new computation | where | per call? | tag |
|---|---|---|---|
| `EvaluateInsertExpressions(..., fold)` | `cd:8172-8200` | the `fold = false` form runs at registration only; a call runs the old form | C at registration |
| `TemplateBodyOf`: `ParseTemplate` + `ApplyTemplatePlans` | `cd:4353-4385` (`cd:4371`, `cd:4380`) | only on a template-table miss (`cd:4882-4904`) | C |
| `KeepStatementParses`, `ParameterSetType` loop, `Keep` | `cd:4896`, `cd:4897-4900`, `cd:4902`; `tt:110-125`, `tt:168-181` | only on a miss | C |

### 9.2 GB-S3 - a stored `PLAN` clause "resolved at each execution"

The clause is spliced into the statement's text once, when the template body is built:
`ApplyTemplatePlans` (`tc:1028-1052`) does `statement.text.replace(statement.plan_at, was,
clause)` at `tc:1041`, shifts the later holes' offsets (`tc:1043-1045`) and sets
`plan_stored = true`. That runs on a template-table miss only (`cd:4380`).

Per execution, on `wf-tmpl-ab-001` at `55f069866`:

| step | cite | cost | tag |
|---|---|---|---|
| clause text lexed and parsed | none when the kept parse serves: the clause was parsed once into `UpdateStmt::plan` / `DeleteStmt::plan` with the statement, and `Materialize()` copies it (`kp:304-311`) | an AST copy of the plan items with the statement | C |
| the same, when the statement runs its bound text | re-parsed with the whole statement (`ParseKeepingShape` `cd:10338-10362`) | a parse | C |
| `WritePlanFor`: `admin_plans_->any_single()`, `KeptFor`, `Choose(statement, &kept->arguments)` | `cd:15164-15179`; `include/kds/exec/admin_plans.hpp:299` | a plan-table probe; `Choose` only when an administrator's single-relation plan exists | C + V (variant by arguments) |
| `StatementWritePlan`: `SpecFromItems`, `bindings{table}`, `ResolvePlanVariant`, `WritePinAdmitted`, `CheckPinNames`, `make_shared<exec::AdminPlan>` | `cd:15181-15209` (`cd:15192`, `cd:15193`, `cd:15195`, `cd:15199`, `cd:15200`, `cd:15202`); `src/exec/plan_ddl.cpp:105-125`, `:127-145`, `:295-343`; `cd:21274-21300` | a name resolve, not a parse: item strings copied, binding names compared (`BindingPosition`), one `shared_ptr` allocation; `CheckPinNames` returns at once for a pin with no name (`TUPLE_KEY`), a linear `SameName` scan of `ta.indexes` for `INDEX <name>` | C |
| `BoundBy(..., plan.pin())` -> `PinIsMet` | `cd:16948-16954`, `cd:17230-17256` | a `TUPLE_KEY` pin calls `exec::WriteKeyOf` **again** (`cd:17238`), then `WriteKeySetOf` | V |
| `plan.Unmet`, `NoteWritePlan` | `cd:17531`, `cd:17532`; `cd:15211-15232`; `cdh:3216-3232` | | C |

So a stored clause costs no clause-text parse on the kept path; it costs the resolve above,
all of which is `f(catalog + text)` except the variant choice and `PinIsMet`.

### 9.3 TMPL-AA-001

| new computation | where | per call? | tag |
|---|---|---|---|
| `ParseBoundValue`: a compared key computed from integers, literal-only arithmetic folded at parse | `src/parser/parser.cpp:1433-1466` (callers `:1323`, `:1335`, `:1411`) | at a call only for a statement that runs its bound text; a kept-parse statement does not parse | C at registration, V on the text path |
| `Bind`'s fold: "`Statement filled = kept->statement_; Fill; FoldConditionArithmetic; bound->folded = std::move(filled)`" | `kp:288-294` (`value_arithmetic_` set at `kp:232`; `FoldConditionArithmetic` `src/parser/parser.cpp:5163`) | **every call**, for each statement whose parse holds value arithmetic: one full AST copy + fill + fold at `Bind`, and `Materialize` then copies `*folded` again at each `ParseKeepingShape` | V |
| `kwp`'s `BindKept` falls to the text path on a fold refusal | `kwp:221-270` | per BIND | V |
| OPTIONAL skip test `ReadsUnboundName` | `cd:4784-4793`, used `cd:5008-5013` | every call, for each statement with `reads_carried` | V (which names are bound) |
| `BindCarriedStatement`: `HoleValueOfLiteral` per parameter hole, `HoleValueOfCell` per carried hole, `Bind` | `cd:4631-4670`; `HoleValueOfCell` `cd:3922-3964` | every call, per statement that reads a carried name | V |
| `HoleValueOfCell` re-spells a carried decimal / date / timestamp cell as a string (`FormatDecimal`, `bare_numeric`); an integer as `kInt` + `std::to_string` | `cd:3922-3964` | per carried hole | V; the reading statement's compile coerces the string again |
| `CarrySink` built for **every** non-`CHECK` statement, carrying or not | `cd:5036` (class `cd:4678-4728`) | every statement | - |
| `BindCarried` after a carrying statement | `cd:4734-4779`, called `cd:5080` | per carrying statement | V |
| `RETURNING SUM(col) INTO`: `SUM(` and `)` are blanked out of the text (`tch:149`); `WithReturning` emits one row per written row and the sink sums | `cd:4744-4753`; `cd:15816` | one `ReadRowByKey` descent **per written row** | S |
| `RunTemplateCheck` | `cd:4052-4124`, via `CheckOfCall` `cd:4798-4825`, called `cd:5017-5024` | **every call, per `CHECK`**: names vector, `BindTemplateStatement` text, `CHECK` blanked, hole byte map (`TemplateBoundByte`), `parser.ParseExpression()` (`cd:4072-4073`), `TypeQueryExpression` (`cd:4105`), `EvaluateQueryExpression` (`cd:4114`) | the parse and the typing are C; only the evaluation is V |
| first-rows locking read: `stmt.limit` -> `first_rows`, `LockingReadFirstRowsOn` | `cd:18463`, `cd:18464-18468` (def `cd:211-232`), `LockingReadPagination` `cd:14154` | per statement | C (reads `NamesTupleKey`, `access.heap()`, through-a-view, a subquery in WHERE) |
| a first-rows read declares no range and stops its walk at `first_rows` | `cd:18501-18502`, `cd:18568-18571` | per statement | S |

### 9.4 KEY-AA-001 (landed in the same interval; touches the same functions)

| new computation | where | tag |
|---|---|---|
| `key_at` out of `CompileAssignments`; the `ON CONFLICT` key refusal | `cd:17348-17360` | C |
| `KeyUpdateNamesOneRow` | `cd:17393-17397`; `sc:2928-2941`; `sch:316-317` | V (reads the residual) - run only when a key is assigned |
| `key_after`, `move_key` (two `LocateByTupleKey`, `TupleKeyPlaced`, `DeleteMarkClaimed`, `InsertOneRow(..., moved)`) | `cd:17584-17603`, `cd:17607-17795` (`cd:17623`, `cd:17760`, `cd:17711`, `cd:17777`, `cd:17784`), invoked `cd:17796-17798` | S - only for a key `UPDATE` |
| `Judge`'s `TombstoneUnder` | inside `WriteWalk`, `cd:16461-16570` | S - only on `kNeedsUndoWalk` |

---

## 10. M-1 The call's head

From the dispatcher recognising `CALL` to the first body statement's dispatch, on
`wf-tmpl-ab-001` at `55f069866`.

| # | step | cite | tag |
|---|---|---|---|
| 1 | `DispatchAsync`: `BeginStatement`, `DispatchAndStage` | `cd:1229`, `cd:1242`, `cd:1289`; `DispatchAndStage` `cd:1597-1623` | X |
| 2 | `StageStatement`: per-dispatch resets; `StatementEpochScope` - the catalog revalidation, once per dispatched statement, so **once per `CALL`**, not per body statement | `cd:1626-1706` (`cd:1628-1675`, `cd:1644`) | X + C |
| 3 | `StampStatement` | `cd:2118-2132` | X |
| 4 | `DispatchInner`: `SplitFirstToken`, the ANALYZE strip, the role gate (`RequiredRole`; `CALL` is in the read-only-rank list), the call-in-flight re-entry, the archive gate, the failed-transaction gate, the read-only gate, then the `IEquals` chain to `CALL` | `cd:2134`, `cd:2137`, `cd:2149-2159`, `cd:2171-2183` (`cd:2074`), `cd:2192-2194`, `cd:2202-2206`, `cd:2214`, `cd:2247`, `cd:2293` | X + text |
| 5 | `HandleCall`: `OwnStatement`; in-flight check | `cd:4829`, `cd:4842-4853`, `cd:4855-4861` | X |
| 6 | explicit-transaction refusal | `cd:4865-4870` | X |
| 7 | `exec::ParseTemplateCall(line)`: **lexes the whole line**; each argument copied as `TemplateArgument{text, type, byte_offset}` | `cd:4871`; `tc:703-755` (`tc:735-736`); `tch:232-243` | V |
| 8 | `at_name` string built | `cd:4873` | V; built on every call, its consumers are refusals |
| 9 | `catalog_.schema_word_now()` | `cd:4879`; `include/kds/catalog/catalog.hpp:311-313` | C |
| 10 | `templates_->Find(name, word)`: `Folded(name)` string, hash, a partition latch, an entry under another word erased | `cd:4880-4881`; `tt:136-148` | C |
| 11 | miss path: `FindTemplate`, `TemplateBodyOf`, `KeepStatementParses`, `ParameterSetType` loop, `Keep` | `cd:4882-4904` | C (not per call) |
| 12 | namespace check | `cd:4905-4912` | C + X |
| 13 | argument count | `cd:4914-4920` | V |
| 14 | `CheckTemplateArgument` per argument | `cd:4921-4927`; `tc:757-784` | V against C |
| 15 | `row_write` (`any_of` over the statements) and the role check | `cd:4930-4932`, `cd:4933-4939` | **C** - a function of the definition alone, recomputed per call |
| 16 | `def.writes()` | `cd:4942` | **C** - definition alone (body not read) |
| 17 | `HandleBegin("BEGIN READ WRITE" / "BEGIN READ ONLY", ...)` - the transaction begins from a statement text | `cd:4943-4946` | X + S (`HandleBegin`'s body not read) |
| 18 | `make_unique<TemplateCallRun>`; `fresh->line = std::string(line)` | `cd:4948`, `cd:4949`; `include/kds/server/session.hpp:463-510` | 1 allocation + a copy of the line |
| 19 | arguments moved in, resized with `?` marks for carried names; `carried.resize` | `cd:4951-4957`, `cd:4958` | V |
| 20 | `bound.reserve`, `kept_bound.resize` | `cd:4964-4965` | 2 allocations |
| 21 | **per statement**: `fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments))` | `cd:4968`; `tc:786-804` | V; a new `std::string` for **every** statement, `CHECK`s and kept-served ones included |
| 22 | **per statement** not reading a carried name: `BindKeptStatement` -> a `values` vector, `HoleValueOfLiteral` (a lex of the argument's text) per hole, `parser::Bind` | `cd:4969-4972`; `cd:4607-4623`; `kp:184-204`; `kp:251-302` | V |
| 23 | `set_template_call` | `cd:4974` | X |
| 24 | body loop: the yield test | `cd:4981`, `cd:4989-5001`; `ParkedCommitIsDurable` `cd:1027-1031` | X + S |

**Computed per call that is a function of the definition alone**: steps 15 and 16; the
plan-clause resolve of each statement (section 9.2); each `CHECK`'s parse and typing
(`cd:4072-4073`, `cd:4105`); for a statement served by its kept parse, the pasted text of
step 21 has two uses only - `KeptFor`'s match key and the text `Bind` keeps
(`kp:251-302`) - and its content is a function of the values, but neither use needs it to be
built.

**Per-statement allocations at the head** (`[source-read]`, counted from the code, not
measured): the bound text (1 `std::string`, step 21); in `BindKeptStatement` the `values`
vector and each string-typed `HoleValue`; in `Bind` a `make_shared<BoundStatement>`, a
second copy of the text (the caller's `const std::string&` is copied in), and the
`argument_texts`, `kinds` and `arguments` vectors (`kp:251-302`); with value arithmetic, one
full AST copy (`kp:288-294`).

**A `CALL` sent over KWP as a named prepared statement with `?`**
(`wf-tmpl-ab-001` at `55f069866`):

| step | cite | finding |
|---|---|---|
| PARSE | `kwp:673` (`PlaceholderCount`), `kwp:680` (`FingerprintOf`), `kwp:683-687` (`KeptParse::Of(stmt.sql)` for a named statement) | `KeptParse::Of` keeps only `SELECT` / `INSERT` / `UPDATE` / `DELETE` (`kp:220-223`), and `src/parser/` holds no `"CALL"`, so `stmt.kept` is null for a `CALL` |
| BIND | `kwp:699-747`: `BindKept` at `kwp:720` only when `stmt->kept != nullptr`, else `Substitute(stmt->sql, params.value())` at `kwp:724-725` (`kwp:188-211`; `ScanPlaceholders` `kwp:151-175`) | every BIND builds a new text: a byte scan plus `LiteralOf` per parameter |
| EXECUTE | `kwp:791-838`: `session_.set_bound_statement(portal->bound)` `kwp:831` (null here), `action.sql = portal->sql` `kwp:835` | the substituted text is dispatched as a statement |
| dispatch | `cd:4871` | `ParseTemplateCall` **lexes the whole `CALL` line again at each execute**; each argument's text is then lexed again by `HoleValueOfLiteral` once per hole of every statement (`cd:4617`, `cd:4645`) |

So the server keeps nothing of a prepared `CALL` between executes but the SQL text and its
placeholder count.

---

## 11. M-2 A body statement's dispatch inside a call

Common steps in `HandleCall`'s loop, per body statement:

| # | step | cite | tag |
|---|---|---|---|
| 1 | yield test | `cd:4989-5001` | X + S |
| 2 | OPTIONAL skip (`ReadsUnboundName`) | `cd:5008-5013` | V |
| 3 | `CHECK` -> `CheckOfCall` | `cd:5017-5024` | C + V |
| 4 | carried bind (`BindCarriedStatement`), once per statement per call | `cd:5028-5032` | V |
| 5 | `CarrySink carry(statement.into_sum)`; `set_result_sink(&carry)` when the statement carries | `cd:5036`, `cd:5042` | X |
| 6 | `set_bound_statement(run->kept_bound[run->next])` | `cd:5051` | X |
| 7 | fetch, plan and pattern ids zeroed | `cd:5055-5057` | X |
| 8a | a `SELECT`: `StampStatement` + `RunToEnd(HandleSelect(text, session, false, nullptr, nullptr, /*top_level=*/false))` | `cd:5065-5067` | |
| 8b | any other: `DispatchInner(text, session)` - the whole of M-1 step 4 again: first-token split, role gate, re-entry test, archive gate, failed-transaction gate, read-only gate, the `IEquals` chain | `cd:5069`; `cd:2134-2509` | X + text |
| 9 | unfinished return; `BindCarried`; `rows.push_back`; `from_kept_parse = false` | `cd:5075`, `cd:5080`, `cd:5082`, `cd:5084` | |

A body statement does **not** pass `StageStatement` (step 8 calls `DispatchInner` /
`HandleSelect` directly), so `StatementEpochScope` (`cd:1644`) is not re-taken per
statement.

### 11.1 `UPDATE`

| # | step | cite | tag |
|---|---|---|---|
| 1 | `DispatchInner` routes `UPDATE` -> `AnalyzedWrite(HandleUpdate(...))` | `cd:2488-2489`; `HandleUpdate` `cd:15127-15129` | text |
| 2 | `RunWalkWrite`: `BeginWrite` (in the call's transaction: `EnsureStatementBoundary`, `statement_trail_mark_ = scope.txn->trail().size()`) | `cd:15234-15325` (`cd:15273`); `BeginWrite` `cd:19212-19237` (`cd:19230`, `cd:19235`); `EnsureStatementBoundary` `cd:12890-12912` | X |
| 3 | `StatementContextFor` (`now_us`, `default_namespace`) | `cd:15276`; `cd:126-130` | X |
| 4 | `SnapshotFor` | `cd:15289`; def `cd:19183` | X + S |
| 5 | `UpdateInner` -> `ParseKeepingShape` -> `KeptFor`: `Trim(line) != Trim(bound->text)` | `cd:16379`; `cd:10338-10362`; `cd:10320-10326` | V (a full compare of the bound text) |
| 6 | `NoteKeptParseServed`; `kept->Materialize()`: a copy of the AST and a `HoleWalk` fill, or a copy of `folded` | `cd:10328-10336`; `cd:10347`; `kp:304-311` | C (the AST) + V (the fill) |
| 7 | `AnalyzeWithReturning` | `cd:17289` (def `cd:15155-15163`) | X |
| 8 | `ResolveRelation` under `ResolveNames` | `cd:17293-17297`; `cdh:1514-1552` | C + X (namespace) |
| 9 | `ReadBorrow` | `cd:17302-17303` | S (definition not read) |
| 10 | `InitTableAccess` | `cd:17305`; `include/kds/catalog/catalog.hpp:810-823` | C |
| 11 | `ReturningWithoutTransaction` | `cd:17309`; `cd:8152-8158` | X |
| 12 | `CheckWriteAdmission` | `cd:17319`; `cd:9731-9759` | C + S (registry) |
| 13 | subquery resolver; `CompileAssignments` | `cd:17336-17347`; `cd:17348-17353`; `sc:2705-2824` | C; V where a constant expression is folded (`sc:2815-2816`) or a scalar subquery runs |
| 14 | `values` / `assigned` | `cd:17372-17378` | V (bare literals copied from the AST) |
| 15 | `CompileWhere` | `cd:17384-17387`; `sc:2843-2911` | C for the shape; V for each literal's coercion (`CoercePredicate` `sc:260-282`) |
| 16 | `NoteStatementCompiled` | `cd:17400`; `cdh:1105` | X |
| 17 | `WriteWalk`; `WriteSliceFor` | `cd:17404`; `cd:17406` (def `cd:984-998`) | X |
| 18 | Cabin witness, read mask, Transition list, FK assignment list | `cd:17424-17465` | C |
| 19 | FK hoist `ResolveForeignKeyParents` | `cd:17469-17492` | V + S |
| 20 | `DeclaredWriteBorrow` | `cd:17517-17518`; `cd:19648-19681` | V |
| 21 | `StatementWritePlan` (section 9.2) | `cd:17527` | C (+ V for a variant) |
| 22 | `BoundBy(FoldTupleKeyWindow(ta, stmt.where), plan.pin())`; `Unmet`; `NoteWritePlan` | `cd:17530-17532` | V |
| 23 | `evaluate_set`, `key_after`, `move_key` closures | `cd:17566-17603`, `cd:17607-17795` | - |
| 24 | `BorrowOrWait(declared, kFutile, kUpdate)` | `cd:17800-17815` | S |
| 25 | point arm: `walk.PointKey()` -> `write_at` -> `LocateByTupleKey(ta, key)` (exclusive leaf) -> `apply` | `cd:18292-18312` (`cd:18295`); `cd:18255-18285` (`cd:18260`, `cd:18268`) | V then S |
| 26 | `apply`: `Qualify`, `Claim(..., kUpdate)`, `enforcer_->AnyOn`, `DecodeAndResolve`, `evaluate_set`, FK verdict, transition, unique, `NoRefuseWindow`, `AdmitAndReserveUpdate`, `EncodeAssigned`, undo and WAL, `NoteOverwrite`, `page_store_.Get(page_id)` (a fetch by page id, not a descent), `OverwriteTuple`, `AppendRowOrStop(kUpdateRow)`, `NoteCabinWrite` | `cd:17839-18214` (`cd:17840`, `cd:17850-17851`, `cd:17876`, `cd:17889`, `cd:17908`, `cd:17932`, `cd:17945`, `cd:17971-17979`, `cd:17997`, `cd:18001`, `cd:18032-18036`, `cd:18100-18130`, `cd:18138`, `cd:18159`, `cd:18162`, `cd:18177`, `cd:18204`) | S |
| 27 | `FinishWrite(WithReturning(...))` | `cd:15320-15321` | M-3 |

Steps 7 to 18, 21 and the shape half of 13 and 15 are a function of (catalog + statement
text); steps 5, 6, 14, 20, 22 and the coercion half of 15 read the call's values.

### 11.2 `INSERT ... VALUES`

| # | step | cite | tag |
|---|---|---|---|
| 1 | route | `cd:2445-2446`; `HandleInsert` `cd:9675-9704` | text |
| 2 | `BeginWrite`; `StatementContextFor` | `cd:9682`; `cd:9688` | X |
| 3 | `InsertInner` -> `ParseKeepingShape` (`KeptFor`, `Materialize`) | `cd:10364-10374` (`cd:10366`) | C + V |
| 4 | `too_many` | `cd:10535-10559` | setting + V (row count) |
| 5 | `ResolveRelation`; `ReadBorrow` | `cd:10564-10572`; `cd:10576-10577` | C + X; S |
| 6 | `ON CONFLICT` subquery compile | `cd:10585-10595` | C |
| 7 | `InitTableAccess`; `CheckWriteAdmission` | `cd:10597`; `cd:10613` | C; C + S |
| 8 | relation `IX`: `BorrowOrWait(scope, LockKey::Relation(ta.oid), kCapable)` -> `BorrowChain`, whose first intention checks `catalog_.MemoIsCurrent()` | `cd:10629-10632`; `cd:19463`, `cd:19513`, `cd:19542-19554` | S + C |
| 9 | described oid + `ColumnSetDigest` (KWP load only) | `cd:10650-10658` | C |
| 10 | `EvaluateInsertExpressions` (a whole-statement copy, `InsertTargetColumns` per expression, type, fold) | `cd:10659-10664`; `cd:8172-8200` | C for the typing; V for the fold |
| 11 | `NormalizeInsertRows` | `cd:10675-10678`; `cd:8306-8371` | C + V (row length, the key's NULL-ness) |
| 12 | `ReturningWithoutTransaction` | `cd:10679` | X |
| 13 | arbiter; DO NOTHING pre-pass | `cd:10694-10700`; `cd:10702-10721` | C; S |
| 14 | FK hoist | `cd:10748-10757` | V + S |
| 15 | row loop -> `InsertOneRow` | `cd:10761-10782`; `cd:11528` | V + S |
| 16 | `FinishWrite(WithReturning(InsertInner))` | `cd:9691-9695` | M-3 |

### 11.3 `SELECT ... FOR UPDATE`

| # | step | cite | tag |
|---|---|---|---|
| 1 | `HandleSelect`: `make_shared<SelectRun>`; `StatementContextFor`; `SnapshotFor` | `cd:13975-14060` (`cd:13985`, `cd:13995`, `cd:14000`) | X; 1 allocation |
| 2 | `KeptFor`; `admin_plans_->any()`; `kept->Materialize()`; fingerprint | `cd:14015`, `cd:14021`, `cd:14026`, `cd:14027-14036` | V; C |
| 3 | lock clause -> `HandleLockingRead` | `cd:14056-14057` | text |
| 4 | ANALYZE / pinned refusals; role; read-only; explicit transaction; `AbsorbFor` (returns at once when `!catalog_.AnyView()`); sys view; join / aggregate; `LockingReadPagination` | `cd:14075-14083`, `cd:14092-14097`, `cd:14098-14104`, `cd:14107-14112`, `cd:14119-14126` (def `cd:20636`), `cd:14131-14138`, `cd:14140-14151`, `cd:14154` | X + C + text |
| 5 | `RunLockingRead`: `BeginWrite` | `cd:18417` | X |
| 6 | resolve; `CheckViewReads`; `ReadBorrow` and positions; `InitTableAccess` | `cd:18429-18434`, `cd:18436`, `cd:18438-18444`, `cd:18445` | C; S |
| 7 | `CompileWhere`; `CompileSelectList` | `cd:18453-18456`; `cd:18458` | C (+ V in the coercion) |
| 8 | `first_rows`; `LockingReadFirstRowsOn`; `NoteStatementCompiled` | `cd:18463`, `cd:18464-18468`, `cd:18469` | C |
| 9 | `WriteWalk`; `DeclaredWriteBorrow` (none for a first-rows read); `BoundBy(FoldTupleKeyWindow(...))`; `BorrowOrWait` | `cd:18488`, `cd:18501-18502`, `cd:18503`, `cd:18504-18510` | V; S |
| 10 | claim pass and emit pass | `cd:18518-18571`, `cd:18585-18623` | S - M-4 |

### 11.4 `DELETE`

Route `cd:2508-2509`; `DeleteInner` as section 5's table, in that order. Its pre-walk is the
`UPDATE`'s less `CompileAssignments`, the value copy, the Cabin / Transition / FK assignment
lists and the FK hoist.

---

## 12. M-3 `WithReturning` for a carrying write

On `wf-tmpl-ab-001` at `55f069866`, every step after the write:

| # | step | cite | tag |
|---|---|---|---|
| 1 | guard: `ContainsWordIgnoringCase(line, "RETURNING")` - a scan of the statement text, run for every write | `cd:15681` (def `cd:8098`) | text |
| 2 | `ParseKeepingShape(line, &session)`: `KeptFor`'s full text compare again, then a second `Materialize()` | `cd:15685` | C + V |
| 3 | statement kind pick | `cd:15693-15708` | text |
| 4 | `ReturningWithoutTransaction` | `cd:15712` | X |
| 5 | `ResolveRelation` + `InitTableAccess`, again | `cd:15713-15716`, `cd:15717` | C |
| 6 | field description: `f.type_oid = type.type_val; f.type_mod = catalog::TypeModOf(type.type_val, type.len)` | `add_field` `cd:15727-15737` | C |
| 7 | column node, resolver, per-item `exec::TypeQueryExpression` | `cd:15738-15745`, `cd:15746-15760`, `cd:15761-15784` | C |
| 8 | **how the rows are found**: a scan of the transaction's trail from `statement_trail_mark_`, taking each entry of this relation whose action matches the write's kind; only `tuple_key` is read, though the entry carries `page_id` and `slot` | `cd:15787-15804`; `include/kds/txn/manager.hpp:122-139` (`page_id` `:125`, `slot` `:126`) | S (memory) |
| 9 | `SinkFor`; `Describe` | `cd:15807` (def `cd:13244`), `cd:15808` | X |
| 10 | per key: `ReadRowByKey` - a full descent (`exec::LocateRow`, shared leaf), `ReadTuple(slot)`, the payload copied, the leaf released | `cd:15816`; `cd:10509-10518`; `src/exec/heap_store.cpp:188-201` | S |
| 11 | `DecodeAndResolve` of **all** columns | `cd:15820` | S + C |
| 12 | `EvaluateQueryExpression` per item | `cd:15828` | S |
| 13 | `EncodeValueRow`; `Emit` | `cd:15832`, `cd:15833` | - |
| 14 | `out.returning = true`; a text reply only when `session.result_sink() == nullptr` | `cd:15835`, `cd:15836` | X |

**Which row version, under which visibility rule.** `ReadRowByKey` returns
`RowOnPage{trx_id, deleted}` beside the payload; `WithReturning` inspects neither
(`cd:15816-15820`, comment `cd:15814-15815`). It takes the page's head version with no
visibility test, relying on the statement's own row claim. `RunLockingRead`'s emit does test
both (`cd:18605-18612`).

**How the carried cell is taken, stored and typed.**

| step | cite |
|---|---|
| `CarrySink::Describe` keeps the fields; `EncodeValueRow` copies the row's values into `pending_`; `Emit` keeps the first row, or adds into the sum when `summing_` (an overflow is `OutOfRange`) | `cd:4678-4728` |
| `BindCarried`, a plain carry: `carried.cell = std::move(sink.row()[i]); carried.type_val = sink.fields()[i].type_oid; carried.type_mod = sink.fields()[i].type_mod` | `cd:4772-4776` |
| so the carried type is the `RETURNING` item's: the column's `type_val`, and `TypeModOf(type_val, len)` | `cd:15727-15737` |
| `RETURNING SUM(col) INTO`: an `int64` cell from `sink.sum()`, `type_val = kTypeValInt64`, `type_mod = 0` | `cd:4744-4753` |
| no row: `OPTIONAL` leaves the names unbound; otherwise `NotFound` | `cd:4738`, `cd:4739-4743` |
| more than one row without `SUM`: `Unsupported`; a count mismatch: `Corruption`; a NULL cell: `NotImplemented` | `cd:4755-4758`, `cd:4759-4764`, `cd:4766-4771` |
| the cell reaches a later statement through `HoleValueOfCell`, as an integer or a re-spelled string | `cd:3922-3964` |

**How a client's `RETURNING` differs.** It runs the same `WithReturning`. The differences
are outside it: the sink (`CarrySink` for a call, the KWP or text sink for a client), the
statement text (`INTO ...` and, for a sum, `SUM(` and `)` are blanked - `tch:138`,
`tch:149`), `BindCarried` afterwards (`cd:5080`), and no text reply when a sink is set
(`cd:15836`).

---

## 13. M-4 A `FOR UPDATE` read followed by an `UPDATE` of the same key in one call

Shape: `SELECT ... WHERE id = k FOR UPDATE` then `UPDATE ... WHERE id = k RETURNING ... INTO`.
On `wf-tmpl-ab-001` at `55f069866` it makes **four descents** from the relation's root for
the one key:

| # | descent | function | cite | returns | released |
|---|---|---|---|---|---|
| 1 | the claim's | `LocateByTupleKey(ta, key, storage::PageAccess::kRead)` -> `exec::LocateRow` -> `btree::BtreeLookup` | `cd:18529-18536`; `cd:13182-13211`; `src/exec/heap_store.cpp:188-201`; `src/storage/btree/btree.cpp:1387-1431` | `TupleKeyLookup{kAt, btree::Location{page_id, slot, PageRef leaf}}`, the leaf held shared (`cdh:3453-3457`; `include/kds/storage/btree/btree.hpp:139-143`) | when `claim_at` returns |
| 2 | the read-back | `ReadRowByKey(page_store_, ta, key, walk.payload_copy)` | `cd:18598`; `cd:10509-10518` | the payload copied, `RowOnPage{trx_id, deleted}`; checked against DC-R1 (`cd:18605-18612`) | on return |
| 3 | the update's | `LocateByTupleKey(ta, key)` | `cd:18260` | a `Location` with the leaf held **exclusive**, across `apply` (`cd:18268`) | when `write_at` returns |
| 4 | the `RETURNING`'s | `ReadRowByKey` | `cd:15816` | the payload copied | on return |

(Inside the update's `apply`, `page_store_.Get(page_id)` at `cd:18159` is a fetch by page id
under the held location, not a fifth descent.)

**What survives from statement 1 to statement 2**: the transaction's `U` unit on the row
and the relation's intention, in the lock holdings (`Claim`, `cd:16583-16628`); and the
carried cells in `TemplateCallRun::carried` (`include/kds/server/session.hpp:463-510`).
**No page id, slot or epoch survives**: a locking read adds no trail entry, and `claimed`
(`cd:18518-18527`) holds ids only and is a local of `RunLockingRead`.

**From the `UPDATE` to its `RETURNING`**: the trail entry written by `NoteOverwrite`
(`cd:18138`) carries `page_id` and `slot` (`include/kds/txn/manager.hpp:125-126`);
`WithReturning` reads `tuple_key` only (`cd:15787-15804`).

**The page-epoch field and what a re-validation would use.**

| item | cite |
|---|---|
| the field: `PageHeaderFields::page_epoch`, at `kPageEpochOffset = 16` | `include/kds/storage/page_header.hpp:45`, `:58` |
| accessors: `GetPageEpoch`, `SetPageEpoch`, `BumpPageEpoch`; `PageView::PageEpoch()` | `include/kds/storage/page_header.hpp:192`, `:193`, `:194`; `include/kds/storage/heap/heap_page.hpp:290` |
| the pairing rule: an epoch match alone never accepts; the Keystone id is compared too | `include/kds/storage/page_header.hpp:183-186`; `docs/spec/heap-and-tuple.md:28-38` |
| the epoch's writers: compaction (`SetPageEpoch(bytes, epoch + 1)`) and a split (`SetPageEpoch(old_bytes, old_epoch + 1)`) | `src/storage/btree/btree.cpp:889`, `:1053`; `docs/spec/heap-and-tuple.md:317`, `:232` |
| the existing re-validation: `VerifyTupleAt(store, page_id, slot, expected_tuple_key, recorded_epoch, expected_owner)` | decl `include/kds/exec/tuple_verify.hpp:121-123`; def `src/exec/tuple_verify.cpp:10-` (`store.GetForRead(page_id)` at `:15`, type and owner `:23-30`, epoch `:39`, `ReadTuple` `:44`, Keystone id compare `:55`); outcomes `tuple_verify.hpp:77-98`, `:100-112` |
| `CurrentPageEpoch` | `include/kds/exec/tuple_verify.hpp:139`, `:145` |
| other building blocks a write re-validation could reuse: `SearchLeaf`, `leaf.removed()`, `LeafStillCoversKey` | `include/kds/storage/btree/btree.hpp:160` (def `src/storage/btree/btree.cpp:1074`); `include/kds/storage/heap/heap_page.hpp:281`; `src/storage/btree/btree.cpp:108-123` |
| page fetches: `PageStore::Get`, `GetForRead` | `include/kds/storage/page_store.hpp:292`, `:323` |

Constraint: `VerifyTupleAt` fetches the page shared only (`src/exec/tuple_verify.cpp:15`);
it has no exclusive form, and `btree::Location`'s rule is that `slot` is true only while
`leaf` is held and the page is never re-fetched to reach it
(`include/kds/storage/btree/btree.hpp:128-138`). Effect: a write that re-validated a
remembered `(page, slot, epoch)` could not call `VerifyTupleAt` as it stands; it needs an
exclusive fetch with the same checks `[design]`.

**An existing "leaf hint"**: none on the write path (section 1). The read VM's memo
(`src/exec/step_vm.cpp:762-779`, `:832-842`, `:3625-3630`) is the one remembered
`(page, slot, epoch)` and is a `SELECT` chain's.

---

## 14. Staleness-key inputs

Every input the pre-walk computation reads, by statement kind, on `wf-tmpl-ab-001` at
`55f069866`. Marks: `catalog`, `session`, `setting`, `plan`, `value`, `storage`. A callee
whose body was not read is listed with what its call site passes and marked `callee not
read`; its own inputs are not enumerated and the list is incomplete there.

Guards that exist today and already cover part of this: the template table's schema word
(`tt:136-148`, `cd:4879`); `Catalog::MemoIsCurrent()` at a writer's first relation
intention (`cd:19542-19554`; `include/kds/catalog/catalog.hpp:323-326`); `ResolveNames`'
re-resolve when `DdlGeneration` moved (`cdh:1514-1552`); `InitTableAccess`'s contract that
its result is not held past the statement (`include/kds/catalog/catalog.hpp:810-823`).

### 14.1 Keyed `UPDATE`

| # | input | read at | mark |
|---|---|---|---|
| 1 | the statement's bound text (the `KeptFor` match) | `cd:10320-10326` | value |
| 2 | `session.bound_statement()` and its `arguments`, `folded` | `cd:10338-10362`; `kp:304-311` | session, value |
| 3 | `write_analysis_` (an `ANALYZE` in flight) | `cd:15155-15163`, used `cd:17289` | session |
| 4 | `stmt.schema`, `stmt.table_name` | `cd:17293-17297` | catalog (text) |
| 5 | `context.default_namespace` | `cd:17295`; `cd:126-130` | session |
| 6 | name -> oid, the view map (`ResolveNames`, `DdlGeneration`) | `cd:17293-17297`; `cdh:1514-1552` | catalog |
| 7 | `ReadBorrow`'s lock state | `cd:17302-17303` | storage (callee not read) |
| 8 | `TableAccess.oid` | `include/kds/catalog/schema.hpp:440` | catalog |
| 9 | `TableAccess.schema`: `columns` (each `SysColumnRow`: `oid`, `pos`, `name`, `type_val`, `len`, `notnull`, `flags`, `generation`, `cabin_policy`), `spare_slots`, `embedded_key`, `key_form`, `hidden_keystone()` | `include/kds/catalog/schema.hpp:62-115` (`:66`, `:71`, `:79`, `:86`, `:96-98`); `include/kds/catalog/rows.hpp:231-` (`:254`, `:262`, `:271`) | catalog |
| 10 | `TableAccess.desc_page_id`, `clustered_type` / `heap()`, `varheap_page_id`, `anchor_page_id` | `include/kds/catalog/schema.hpp:442`, `:443`, `:445`, `:451`, `:461` | catalog |
| 11 | `TableAccess.layout`: `row_size`, `offsets`, `cell_ends`, `null_bits`, `live_columns` | `include/kds/catalog/schema.hpp:237-`, `:244`, `:250`, `:257`, `:265`, `:468` | catalog |
| 12 | `cabin_columns`, `cabin_ids`, `expr_cabins` (each `blocked_by`) | `include/kds/catalog/schema.hpp:490`, `:502`, `:527`, `:529`; read `cd:9752-9757`, `cd:17424` | catalog (+ extension availability for `blocked_by`) |
| 13 | `fkeys_out`, `fkeys_in` | `include/kds/catalog/schema.hpp:552`, `:553`; read `sc:2794`, `cd:17457-17465` | catalog |
| 14 | `transitions` | `include/kds/catalog/schema.hpp:565`; read `cd:17436-17447` | catalog |
| 15 | `indexes` (each `IndexRef`: `index_oid`, `root_page_id`, `key_width`, `entry_width`, `nkeys`, `ncovered`, `unique`, `building`, `keystone`, `rowid`, `name`, `key_cols`, `covered_cols`) | `include/kds/catalog/schema.hpp:603-640`; read `sc:2954-3004`, `src/exec/plan_ddl.cpp:127-145` | catalog |
| 16 | `enforcer_->CannotEnforce(oid)` | `cd:9744` | storage (the assertion registry, memory) |
| 17 | whether the session is in an explicit transaction (`ReturningWithoutTransaction`) | `cd:17309`; `cd:8152-8158` | session |
| 18 | `stmt.assignments`: column names, each value's class, each expression tree | `sc:2705-2824` | catalog (text); value where a hole stands |
| 19 | a SET expression's functions and types (`TypeSetExpression`) | `sc:2798` | catalog (callee not read) |
| 20 | a constant SET expression's folded value | `sc:2815-2816` | value |
| 21 | a scalar subquery's answer | `cd:17336-17347` | storage, value |
| 22 | bare-literal SET values, copied from the AST | `cd:17376` | value |
| 23 | `stmt.on_conflict` against `key_at` | `cd:17354-17360` | catalog (text) |
| 24 | `stmt.where`: the conjunct shape | `sc:2843-2911` | catalog (text) |
| 25 | `stmt.where`: each literal, coerced by its column's type and width | `sc:260-282`, `sc:428-478` | value |
| 26 | `context.now_us` (a `NOW()` / `DATE()` residual) | `sc:2850`; `include/kds/exec/functions.hpp:90-93` | session (per statement) |
| 27 | the catalog pointer `CompileWhere` keeps for subqueries and functions; `filter_columns` | `sc:2851`, `sc:2908-2909` | catalog |
| 28 | `KeyUpdateNamesOneRow` (only with a key assignment) | `cd:17393-17397`; `sc:2928-2941` | value |
| 29 | the statement's snapshot | `cd:15289`; `cd:19183` | session, storage |
| 30 | `session->priority()` -> `PagesPerSlice` | `cd:17406`; `cd:984-998` | session, setting |
| 31 | `CabinsWitness(ta)` | `cd:17424`; `cdh:3129` | catalog (body not read beyond its signature) |
| 32 | FK hoist: `compiled[i].constant`, the parent's locks and pages | `cd:17469-17492` | value, storage |
| 33 | `locks_ == nullptr` | `cd:19650` | setting (instance configuration) |
| 34 | the folded tuple key window: `NamesTupleKey(schema, col)`, each integer literal | `cd:19584-19646`; `cd:12760-12784`; `cd:170-173` | catalog, value |
| 35 | `stmt.plan` (the `PLAN` clause items) | `cd:17527`; `src/exec/plan_ddl.cpp:105-125` | plan (text) |
| 36 | `admin_plans_->any_single()` and the plan table's variants | `cd:15164-15179`; `include/kds/exec/admin_plans.hpp:299` | plan |
| 37 | the bound arguments, for a variant's `WHEN` (`Choose`) | `cd:15164-15179` | value |
| 38 | `ResolvePlanVariant`, `WritePinAdmitted`, `CheckPinNames` (index names) | `cd:15195-15200`; `src/exec/plan_ddl.cpp:295-343`; `cd:21274-21300` | plan, catalog |
| 39 | `WriteEmbeddedWindowOf` (the embedded key's columns and their literals) | `cd:16939-16940`; `sc:2948-2952` | catalog, value |
| 40 | `PinIsMet`: `WriteKeyOf`, `WriteKeySetOf` | `cd:17230-17256` | value |
| 41 | `d_.indexes_enabled_` | `cd:16848`; `cdh:633-634` | setting |
| 42 | `template_parses_kept_` | `cd:4969`, `cd:5029`; `cdh:2821` | setting |
| 43 | the session's isolation (`EnsureStatementBoundary`), read-only state, role | `cd:19218-19237`; `cd:12890-12912`; `cd:2171-2183` | session |
| 44 | `effective_durability_` | `cd:2118-2132` | session |

### 14.2 `INSERT ... VALUES`

| # | input | read at | mark |
|---|---|---|---|
| 1 | the bound text and the bound statement | `cd:10320-10326`; `cd:10366` | value, session |
| 2 | `max_insert_rows_` and the row count | `cd:10535-10559`; `cdh:633-634` | setting, catalog (text) |
| 3 | `stmt.schema`, `stmt.table_name`, the session's default namespace, name -> oid | `cd:10564-10572` | catalog, session |
| 4 | `ReadBorrow`'s lock state | `cd:10576-10577` | storage (callee not read) |
| 5 | `stmt.on_conflict`'s subquery | `cd:10585-10595` | catalog (text) |
| 6 | the whole `TableAccess` (items 8 to 15 of 14.1) | `cd:10597` | catalog |
| 7 | `enforcer_->CannotEnforce(oid)`; `expr_cabins[].blocked_by` | `cd:10613`; `cd:9744`, `cd:9752-9757` | storage, catalog |
| 8 | the relation's `IX` and `catalog_.MemoIsCurrent()` at the first intention | `cd:10629-10632`; `cd:19542-19554` | storage, catalog |
| 9 | `stmt.described.oid`, `ColumnSetDigest` (KWP load) | `cd:10650-10658`; `include/kds/catalog/schema.hpp:345-363` | catalog |
| 10 | `stmt.columns` -> target columns (`FindColumn` per listed column), `layout.live_columns` | `cd:8121-8144`; `cd:8223-8240` | catalog |
| 11 | `stmt.value_exprs`: each tree, its target's type (`TypeSetExpression`) | `cd:8183` | catalog (callee not read) |
| 12 | each expression's value (`EvaluateSetExpression`), `context.now_us` | `cd:8194` | value, session |
| 13 | `ta.schema.hidden_keystone()`, `written.described.oid`, `ta.layout.live_columns`, `ta.layout.column_set_changed()` | `cd:8313-8315` | catalog |
| 14 | each row's length; the first value's NULL-ness (an issued key) | `cd:8318-8321`, `cd:8266-8267` | value (a shape) |
| 15 | each listed column's `notnull` | `cd:8242-8249` | catalog |
| 16 | whether the session is in an explicit transaction | `cd:10679` | session |
| 17 | the arbiter: `stmt.on_conflict` against `ta.indexes` | `cd:10694-10700`; `cd:11076` | catalog (callee not read) |
| 18 | FK hoist: `ta.fkeys_out`, the rows' values, parent locks and pages | `cd:10748-10757` | catalog, value, storage |
| 19 | arity against the live columns | `cd:11557-11565` | catalog, value |
| 20 | the named key (`NamedKeyId`, `KeystoneIdOf`, the `[1, 2^48 - 1]` range) | `cd:11577`; `cd:11510-11524`; `cd:8397-8404` | value |
| 21 | `ta.schema.key_form`, `embedded_key`; `EmbeddedRowId`; `HashedKeyHomeOf` | `cd:11599-11615` | catalog, value |
| 22 | `ta.fkeys_out` per row; `ta.transitions` (the initial states) | `cd:11637-11645`, `cd:11654-11655` | catalog, value, storage |
| 23 | `ta.indexes` unique keys; their locks and pages | `cd:11668-11676` | catalog, value, storage |
| 24 | the assertion registry | `cd:11704-11712`, `cd:12145` | storage |
| 25 | `EncodeRow`: schema, layout, the var-heap | `cd:11735-11744` | catalog, value, storage |
| 26 | placement: `desc_page_id`, `heap()`, `anchor_page_id`; `sys.tables.next_id` (`AllocateRowId`) | `cd:11805`, `cd:11845`, `cd:11975` | catalog, storage |
| 27 | Cabin witness, index maintenance | `cd:12100`, `cd:12121` | catalog, storage |
| 28 | `template_parses_kept_`; the session's isolation, read-only state, role, durability | as 14.1 items 42 to 44 | setting, session |

### 14.3 `SELECT ... FOR UPDATE`

| # | input | read at | mark |
|---|---|---|---|
| 1 | the bound text and the bound statement | `cd:14015`, `cd:14026` | value, session |
| 2 | the session's snapshot | `cd:14000` | session, storage |
| 3 | `admin_plans_->any()` | `cd:14021`; `include/kds/exec/admin_plans.hpp:295` | plan |
| 4 | the statement fingerprint | `cd:14027-14036` | catalog (text) |
| 5 | `analyze`, `pinned` | `cd:14075-14083` | session |
| 6 | the session's role; read-only transaction; explicit-transaction rule | `cd:14092-14097`, `cd:14098-14104`, `cd:14107-14112` | session |
| 7 | `catalog_.AnyView()` and the view absorb | `cd:14119-14126`; `cd:20636` | catalog (`AbsorbViews` not read) |
| 8 | whether the name is a `sys` view | `cd:14131-14138` | catalog |
| 9 | the shape: one relation, no join, no aggregate | `cd:14140-14151` | catalog (text) |
| 10 | `stmt.order_by`, `stmt.limit`, `stmt.offset` (`LockingReadPagination`) | `cd:14154`; `cd:182-204` | catalog (text); `stmt.limit` is a value if a hole may stand there - `unverified` |
| 11 | name -> oid, the session's default namespace | `cd:18429-18434` | catalog, session |
| 12 | `CheckViewReads`; the views' and the relation's borrow positions | `cd:18436`, `cd:18438-18444` | catalog, storage |
| 13 | the whole `TableAccess` (items 8 to 15 of 14.1) | `cd:18445` | catalog |
| 14 | `stmt.where`: shape, each literal's coercion, `context.now_us` | `cd:18453-18456`; `sc:2843-2911` | catalog (text), value, session |
| 15 | the select list -> `SelectList{projection, names, types, type_mods}` | `cd:18458`; `sc:3012-3020`; `sch:249-258` | catalog |
| 16 | `LockingReadFirstRowsOn`: `NamesTupleKey`, `access.heap()`, through-a-view, a subquery in WHERE, `stmt.lock->byte_offset` | `cd:18464-18468`; `cd:211-232` | catalog |
| 17 | `first_rows` | `cd:18463` | value or text (item 10) |
| 18 | `locks_ == nullptr`; the folded window | `cd:18501-18503`; `cd:19648-19681`, `cd:19584-19646` | setting, value |
| 19 | `WriteEmbeddedWindowOf`; `d_.indexes_enabled_` | `cd:16939-16940`; `cd:16848` | catalog, value, setting |
| 20 | `DescribeStar` / `RenderedThrough`, `DescribeFields` | `cd:18585-18592` | catalog |
| 21 | `template_parses_kept_`; isolation; durability | as 14.1 items 42 to 44 | setting, session |

---

## 15. Not read

Named so that no line above is taken for more than it is.

- Bodies: `HandleBegin`, `HandleCommit` (`cd:18792`) past its head, `RunToEnd`, `SinkFor`
  (`cd:13244`), `ReadBorrow`, `CheckViewReads`, `CabinsWitness` (`cdh:3129`, signature
  only), `ResolveForeignKeyParents`, `ResolveConflictArbiter` (`cd:11076`), `EmbeddedRowId`
  (`cd:14684`), `exec::HashedKeyHomeOf`, `UniqueKeyRun` (`cd:14804`), `KeystoneWindowKeys`
  (`cd:14817`), `IndexArmKeys` (`cd:14827`), `DeleteMarkClaimed` (`cd:22381`),
  `exec::TypeQueryExpression`, `exec::TypeSetExpression`, `CheckConjuncts`,
  `exec::IndexProbeOf` (`sc:1566`), `exec::AbsorbViews`, `ParseTemplate`, `TemplateDef::writes()`.
- `src/exec/row_codec.cpp`: no line read in this pass; its old cites hold by the
  unchanged-file argument of section 2 only.
- `SelectBody` and the kept chain for a call's non-locking `SELECT`: the other reader's
  sections.
- The number of `IEquals` comparisons `DispatchInner` makes before it reaches `UPDATE`
  (`cd:2260-2488`): not counted.
- Whether `stmt.limit` of a locking read can be a hole in a template body: `unverified`
  (check: `ParseTemplate`'s hole admission in `tc`, and `HoleWalk`'s `Body(SelectStmt&)`).
- No cost here is measured. Every "per call" statement is a reading of the code path, not a
  profile.

## 16. Recommendations

- Recommendation: a kept body's staleness key takes the three lists of section 14 as its
  member list, with the registry reads (14.1 item 16, 14.2 items 7 and 24) and the lock
  reads left per call rather than keyed.
  Basis: they are memory state that moves without a catalog word (`cd:9731-9759` says the
  admission "can land mid-statement").
  Trade-off: those checks stay on the per-call path.
- Recommendation: a kept update carries the `Step` and re-derives the point key, the folded
  window and the declared range from the call's values, rather than storing any of the three.
  Basis: all three are read from two places today (the residual at `cd:16906`, the AST at
  `cd:19584-19646`), and the old census's `[quiet-wrong]` note on patching only one of them
  still holds on `wf-tmpl-ab-001` at `55f069866`.
  Trade-off: `WriteKeyOf` and `FoldTupleKeyWindow` stay per call; both are scans of a short
  conjunct list.
- Recommendation: "a carrying write's row read once" takes the row from the write itself
  (the after-image built at `cd:18032-18036`, or the trail entry's `page_id` / `slot` at
  `include/kds/txn/manager.hpp:125-126`) rather than from a remembered leaf across
  statements.
  Basis: descent 4 of M-4 re-reads a row the statement holds claimed and has just encoded;
  no visibility test is made there today (`cd:15814-15820`), so nothing is given up.
  Trade-off: the after-image holds assigned cells in encoded form, so the items need the
  same decode `WithReturning` runs at `cd:15820`; a spilled `varchar` cell's read is
  `unverified`.
- Recommendation: removing descents 2 and 3 of M-4 (the read-back, and the update's after a
  claim in the same call) needs a new exclusive-fetch re-validation; it is a larger change
  than the `RETURNING` one and is decided separately.
  Basis: `VerifyTupleAt` is shared-only (`src/exec/tuple_verify.cpp:15`) and
  `btree::Location` forbids re-fetching a page to reach a slot
  (`include/kds/storage/btree/btree.hpp:128-138`).
  Trade-off: a remembered `(page, slot, epoch)` across statements is a new piece of
  per-call state with its own `[quiet-wrong]` surface (the pairing rule,
  `include/kds/storage/page_header.hpp:183-186`).
