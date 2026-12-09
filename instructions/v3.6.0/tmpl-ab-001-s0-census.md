# TMPL-AB-001-S0 - the census, the premise and the designs

Written by CLA in a Claude Code session of the milestone runner (run
1796787009614, workflow mode, auto gate on) on worktree `wf-tmpl-ab-001` at
`55f069866` (`v3.6.28-5-g55f069866`, cut from `origin/dev`), 2026-12-09.
Documents and tools only: no engine file is changed. The order is
`workorder-tmpl-ab-001-a-body-kept-compiled.md`; inside this file `H1`,
`R1`, `Q2`, `S2` are the order's.

Tags as the order's: `[source-read]` at `55f069866` with `path:line`;
`[measured]` a figure of the file named beside it; `[computed]` arithmetic
over cited figures; `[design]` CLA's, unbuilt; `[quiet-wrong]` where a wrong
choice turns a correct answer into a wrong one with no error. `cd` is
`src/server/command_dispatcher.cpp`, `sc` `src/exec/step_compiler.cpp`,
`kc` `src/exec/kept_chain.cpp`, `tt` `include/kds/exec/template_table.hpp`,
`cat` `src/catalog/catalog.cpp`, `kwp` `src/server/kwp_session.cpp`.

Three appendices carry the tables this file reads from:

- `tmpl-ab-001-s0-census-a-read-path.md` (**A**): GB-S0's census sections
  0 to 3, B, C and D re-read cite by cite, and five questions on the key;
- `tmpl-ab-001-s0-census-b-write-path.md` (**B**): its sections 4 to 8 and
  A re-read, four maps (the call's head, a body statement's dispatch,
  `WithReturning`, the four descents) and the compile inputs by kind;
- `tmpl-ab-001-s0-census-c-archive.md` (**C**): the perf archive at its
  `c52b168`, its templates by statement kind and what it has measured.

The premise's figures are
`bench/v3.6.28/results-tmpl-ab-001-s0-premise-v3.6.28-5-g55f069866.md`
(**the results file**).

## 0. Result first

1. **The order is open and its items are marked** (order §4,
   `raft-marks-2026-12-09.md` §4): Q0 (b) on the run's own instruction; Q1
   (a), Q2 (a), Q3 (a), Q5 (a) and Q6 (a) CLA's proposals, adopted under
   auto gate (runner run 1796787009614); Q4 (a) the operator's own. GB-S4
   and GB-S5 are this order's S1 to S5.
2. **The premise holds on the counter, on the bodies the ceiling target is
   read in** `[measured]` (§4, the results file): of a ten-line NewOrder
   call's 272 us in the server the eleven updates' compiles are 8.9 %, the
   twelve inserts' typing and fold 8.9 %, the `RETURNING` front end repeated
   6.1 % and its read-back descents 1.1 %; weighted by `mixed`'s calls
   26.1 % of a call is compile-like (the read-back descent's 1.1 % with
   it), and the kept parses' materialize and
   the call's parse and binds are another 17.7 %. Every part of the order's
   §0.1 but P5 is over R4's line on a body of `mixed`.
3. **Against a call's elapsed time at C02 the same parts are about 1 %**
   `[computed]` (§4 reading 5): 40 to 67 us of the archive's 5.84 ms; a
   transaction's DB time there (all five types) is 72 to 74 % commit wait. R4's counter is met; R4's A/B at C02 is
   expected to read each form as level, which Q6 (a) keeps and says. This
   is the risk of the milestone's yield, stated before a form is built.
4. **By hypothesis**:

   | | S0's reading | what follows |
   |---|---|---|
   | H1 | over the line on every consumer body: 2.2 to 8.9 % of D, 6.9 % and 8.9 % on Payment and NewOrder (GB's transfer, 2.4 %, compiles under R2, §5.2); a copy of the compiled form gives back half of it where the expressions are heavy | S2 builds, the form patched in place |
   | H2 | the part is 3.2 to 12.6 % of D (GB-S0: 0.9 to 1.4 us a statement; here 0.84 to 3.70 us), its front end 1.2 to 6.1 % and its descent 0.7 to 4.8 %; the design's `[quiet-wrong]` bounds are §5.3's | S2 builds, cells first |
   | H3 | over the line: 1.9 to 8.9 % of D, 8.9 % on NewOrder | S3 builds |
   | H4 | the compile alone is under the line (0.6 to 0.9 %); 1.1 to 2.1 % with the statement's materialize and bind; no consumer in `mixed` | S4 re-measures the three together before building |
   | H5 | at the line gross (1.1 to 1.4 %, 1.4 to 1.6 % with the second claim; 0.7 and 0.9 % on the whole Delivery's body), an estimate of 0.6 to 0.8 % net of a re-validation that does not exist to time; no consumer in `mixed` | S5 opens on a spike of the re-validation and is not built under the line net |
   | H6 | **first half: the list is §3.2. Second half: holds for a definition and its parses, refuted for compiled forms** - no per-relation version exists, so the word stays in a form's key (R1's last sentence) | S1 builds the definition's generation; the close's documents say the refutation |
   | H7 | not S0's | the close |
   | H8 | a point read's compile is 9.5 % of a Payment call (in `mixed`); a join on a key 5.9 % of `oc_sl`; a range read 24.0 % of `oc_os`; a keyed delete 0.2 to 0.4 % (under the line alone); **an index read and an index update have no consumer** | S4: the point read first; §7 |
   | H9 | the head's parse and binds are 5.3 to 9.3 % of D (1.2 % on `oc_sl`); the binds are nine tenths of it on a NewOrder; the bound text alone is under the line (0.4 to 0.9 %); a `CHECK` 3.9 to 6.2 % where a body holds one | S1's second commit: §7 |

5. **Three things the figures changed in the designs**: a form is patched
   in place under its in-use flag and not copied at a serve (§5.2); a form
   keeps its statement's `WHERE` and not the statement's whole AST (§5.2,
   §6); a form's bytes are bounded per core in bytes (§6).
6. **The review's findings are applied** (§8): seven in the designs, two of
   them `[quiet-wrong]` (where the hand-on reads its row, and `ON CONFLICT`).
7. **Not measured**: an unpatched base binary and an A/A floor; any
   throughput; the re-validation H5 needs; a multi-core or contended cell.
   The suite was not executed (documents and one tool; no build input
   changed). Overhead not measured; measured at the milestone's close.

## 1. The consumers (Q2 (a)): each body by statement kind

`[source-read]` `tools/gb_bodies.py` (the `target` forms) and the archive's
`harness/oltpc/src/tmpl.rs` and `oltpc.rs` at `c52b168` (C §1). Counts are
statements a call of the body runs; `L` is a NewOrder's line count, 5 to 14
in a templated order.

| kind | GB transfer | GB trade | GB order entry | NewOrder `oc_no_l<L>_d<d>` | Payment `oc_pay` | Delivery `oc_dl` | Delivery `oc_dlw` | StockLevel `oc_sl` | OrderStatus `oc_os` |
|---|---|---|---|---|---|---|---|---|---|
| keyed update + `RETURNING ... INTO` | 2 | 2 | 2 | 1 + L | 2 | 1 | 10 | - | - |
| keyed update, nothing carried | - | - | - | - | 1 | 1 | 10 | - | - |
| `INSERT ... VALUES`, btree, key named | - | - | 1 | 1 + L, and 1 with `RETURNING ... INTO` | - | - | - | - | - |
| `INSERT ... VALUES`, heap | 2 (key issued) | 2 (key issued) | - | - | 1 (key named) | - | - | - | - |
| `SELECT ... FOR UPDATE` by key | 1 | - | - | - | - | 1 | - | - | - |
| `FOR UPDATE` first row of a key window, `OPTIONAL` | - | - | - | - | - | - | 10 | - | - |
| point read that does not lock | - | - | - | - | 1 | - | - | - | - |
| keyed delete | - | - | - | - | - | 1 | 10 | - | - |
| update over a key window | - | - | - | - | - | 1 | 10, `RETURNING SUM ... INTO` | - | - |
| `CHECK` | 1 | 2 | 1 | - | - | 1 | - | - | - |
| join on a key | - | - | - | - | - | - | - | 1 | - |
| range read | - | - | - | - | - | - | - | - | 1 |
| index read, index update | - | - | - | - | - | - | - | - | - |

Which mode of the archive's driver runs which body (C §1.1): `mixed`, the
mode the ceiling target is read in, sends NewOrder and Payment as calls and
nothing else; `only` adds `oc_dl`, `oc_sl` and `oc_os`; `only-dlw` replaces
`oc_dl` by `oc_dlw`. Per 100 transactions of `mixed`, 83.9 calls run 1,115
statements `[computed]` (C §1.6):

| kind | per 100 transactions | share |
|---|---|---|
| keyed update + `RETURNING ... INTO` | 515.5 | 46.2 % |
| btree `INSERT ... VALUES`, key named | 429.5 | 38.5 % |
| btree `INSERT ... VALUES` + `RETURNING ... INTO` | 40.9 | 3.7 % |
| keyed update, nothing carried | 43 | 3.9 % |
| heap `INSERT ... VALUES` | 43 | 3.9 % |
| point read | 43 | 3.9 % |

Readings:

1. **The two kinds S2 and S3 name are 96.1 % of what `mixed` runs inside a
   call** (1,072.0 of 1,115.0; the rounded shares above sum to 96.2), the
   NewOrder line pair alone (the `oc_stock` update with its `RETURNING` and
   the `oc_order_line` insert) 69.7 %.
2. **`mixed` holds no `FOR UPDATE` read, no delete, no `CHECK`, no window
   update, no join and no range read.** Their consumers are GB's bodies
   (the transfer's `FOR UPDATE` read; a `CHECK` in all three) and the
   archive's `only` and `only-dlw` modes, measured in C02 alone (C §2.4).
3. **H8's kinds by consumer**: a point read that does not lock - Payment's
   last statement, in `mixed`; a keyed delete - `oc_dl` and `oc_dlw`; a join
   on a key - `oc_sl`; **an index read and an index update have no consumer**
   and stay named gaps by R5 (the archive's two secondary indexes are read by
   explicit statements only, C §1.4). Beside H8's list: a window update
   (`oc_dl`, `oc_dlw`) and a range read (`oc_os`).
4. **The archive's columns are `int64` and `varchar` alone**, every key a
   single `int64` Keystone named by the client, no foreign key (C §1.4):
   every hole of its bodies is class (P), left as written by the compile
   (A §0.1). GB's transfer compares and assigns a `decimal(18,2)`, class (T).
5. **What a form must admit to serve the NewOrder line pair** (C §1.3): in
   a keyed update's `SET`, `CASE WHEN`, `SUBSTRING(<varchar>, a, b)::int64`
   and `varchar || varchar`; in an insert's `VALUES`, arithmetic over
   carried names, `MOD` and a carried `varchar(24)`; a key computed from a
   parameter and a carried name - in an insert's `VALUES`, typed and folded
   as any `VALUES` expression, **not** a parse's `value_arithmetic_`, which
   is set by a `WHERE` condition's arithmetic only
   (`src/parser/parser.cpp:5149-5161`; no statement of `mixed` holds one).
   A form that admitted bare holes alone would miss at least 777 of
   `mixed`'s 1,115 statements (the line pair; NewOrder's orders insert and
   Payment's third and fourth statements besides).
6. **A NewOrder call is sent unnamed, its text parsed at every call**
   (C §1.2), over 100 template names: 48.8 % of `mixed`'s calls. A form
   keyed by a session's named statement would miss them; a form hangs from
   the template (§3).

## 2. GB-S0's census re-read at `55f069866`

`[source-read]`, cite by cite in A and B. The census
(`gb-s0-hole-census.md`) was written at `4cefe2534`.

1. **Every claim of its sections 0 to 8 and A to C holds in substance**;
   the cites of `cd` moved by +1,245 to +2,211 lines and those of `sc` by
   +5 to +71 after line 1619; `row_codec.cpp`, `kept_chain.cpp`,
   `join_order.cpp`, `hashed_key.cpp`, `embedded_key.cpp`, `set_expr.cpp`
   and `heap_store.cpp` have no diff (A "Result first", B §2).
2. **What changed since, in the paths a form would stand on** (B §3 to §9):
   - `CompileAssignments` hands back `key_at`, and a tuple key assignment is
     no assigned cell (`cd:17348-17353`, `cd:17377`): a key `UPDATE` moves
     its row (KEY-AA-001) through `move_key` (`cd:17607-17795`);
   - `WithReturning`'s trail filter takes `kInsertOver` beside `kInsert`
     (`cd:15787-15804`);
   - a statement that reads a carried name is bound at its dispatch by
     `BindCarriedStatement` and **has no text path** (`cd:4631-4670`);
   - a parse that holds value arithmetic is filled and folded at `Bind`,
     and `Materialize` returns a copy of that (`kept_parse.cpp:288-294`,
     `:304-311`): two whole-statement copies a call for such a statement;
   - a `FOR UPDATE` read admits `ORDER BY <tuple key> LIMIT <n>`, declares
     no range and stops at its first rows (`cd:14154`, `cd:18501-18502`,
     `cd:18568-18571`);
   - a stored `PLAN` clause is parsed with its statement once, and
     **resolved at each execution**: `StatementWritePlan`
     (`cd:15181-15209`) and, for a `TUPLE_KEY` pin, a second `WriteKeyOf`
     in `PinIsMet` (`cd:17238`).
3. **Compile inputs the old census does not list** (A §0.4, §1 to §3, §C):
   the statement's own `PLAN (...)` clause as rank 0 of a join's order
   (`sc:3279-3398`); an embedded key window whose two ends are equal
   compiles a lookup and any other a range (`sc:4095-4104`), a
   value-decided shape; `ORDER BY <tuple key>` with a `LIMIT` over an index
   pinned whole clears the sort and reads the index's `unique`
   (`sc:1747-1768`, `sc:4262-4281`); `LIMIT + OFFSET` against
   `sort_max_rows` declines a clause, a plan or a captured order
   (`join_order.cpp:283-293`); a `NULL` literal passes every coercion and
   is turned away later (`row_codec.cpp:669-671`).
4. **Two things the old census says less than the code does**:
   `!catalog_.AnyView()` in the kept chain's gate means no view row was
   ever seen on the volume - a dropped view keeps it closed
   (`cat:4133-4151`); and a root split moves the schema word for the
   relation's own tree as well as for an index (`cat:3240`, callers
   `cd:9624-9628`, `cd:9671`).
5. **No leaf position is remembered on any write path** (B §1, §13): the
   third argument of `LocateByTupleKey` is the leaf's latch mode
   (`cd:13182-13211`), and between a `FOR UPDATE` read and a later write of
   the same key only the lock units and the carried cells survive. The
   existing re-validation, `VerifyTupleAt`, fetches its page shared
   (`src/exec/tuple_verify.cpp:15`).
6. **A `CALL` keeps nothing of itself over KWP** (B §10): `KeptParse::Of`
   keeps four statement kinds and `CALL` is none
   (`kept_parse.cpp:220-223`), so every bind pastes the parameters into
   the text (`kwp:724-725`) and every execute lexes the line again
   (`cd:4871`); each argument's text is then lexed once per hole of every
   statement (`cd:4617`, `cd:4643`).

## 3. R1's list: everything a kept thing's making reads `[source-read]`

### 3.1 The counters that exist

A, Q-a and Q-b:

- **No per-relation version exists.** A relation carries its `oid`, a
  per-column `generation` moved only by a slot-reusing `ADD COLUMN`
  (`cat:2177`) and `ColumnSetDigest`, computed from one core's cached
  schema (`include/kds/catalog/schema.hpp:345-363`). `{oid, digest}` would
  let index DDL and the online build's ready flag, Cabin DDL, transition
  DDL, a new child's foreign key, `RENAME TABLE`, namespace DDL and view
  DDL go by.
- **The schema word** (`include/kds/catalog/instance_words.hpp:37`) is
  the one counter every core sees at once. It is moved by every relation,
  column, index, Cabin, foreign-key, transition, view and namespace DDL -
  and by more: **a tree's root growth, the clustered tree's included**
  (`cat:3240`, ordinary DML), both endings of every catalog-writing
  transaction (`src/txn/manager.cpp:311-316`, at `:365` and `:625`),
  `WAYSTONE ON/OFF` (`cat:3572`, `cat:3583`), each template DDL
  (`cd:4194`, `cd:4238`, `cd:4585`) and a mount (`cat:1249`).
- **A core's `catalog_version_`** (`include/kds/catalog/catalog.hpp:1740`)
  is one core's count; nothing shared is validated against it
  (`docs/spec/catalog.md:40-43`).
- **Four DDL families move no counter**: assertion, extension and plan
  DDL, and a statistics publish (A Q-a's table).

### 3.2 What a definition's making reads, and what a form's compile reads

**A definition** (`KeptTemplate`: the parsed body with its stored clauses
applied, one kept parse a statement, the parameters' types) is made at
`cd:4882-4904` by `TemplateBodyOf` (`cd:4353-4385`), `KeepStatementParses`
(`tt:110-125`) and `ParameterSetType` (`cd:3972-3987`) from **the
template's row**: its source, its stored plans, its namespace. It holds no
catalog state (`tt:62-63`, `tt:84-85`). **One catalog read is made in its
making**: `TemplateBodyOf` refuses a row whose bound relation is gone
(`FirstGoneRelation`, `cd:4363-4370`). Leaving it out of the definition's
key (§3.3) is sound only because no bound relation can go while its
template's row stands: every DDL that would drop or rename one refuses
while a template names it (`TemplateDependant`'s callers `cd:7091`,
`cd:7196`, `cd:7561`, `cd:16057`; `DROP NAMESPACE` `cd:7773`; `DROP INDEX`
of a held index `cd:6796`), and a mount starts the table empty, so a row a
crash left is checked at its first call. A new DDL that can remove a bound
relation without that refusal must move the definition's generation too.

**A compiled form** reads what B §14 lists by kind: 44 inputs for a keyed
update, 28 for `INSERT ... VALUES`, 21 for a `FOR UPDATE` read; for a
point read EU's key and gate (A §B, §Q-c) and A §1's added inputs. By
class, with what stands for each in the key `[design]`:

| class of input | members (B §14.1's numbers) | covered by |
|---|---|---|
| the statement's text and stored clause | 4, 18, 23, 24, 35 | the definition the form hangs from: a `REPLAN`, a `DROP` and a re-`CREATE` make a new definition, which has no form |
| the relation's catalog facts: name to oid, columns, layout, key form, indexes, Cabins, foreign keys, transitions, the view map | 6, 8 to 15, 27, 31, 38, 39 | the instance's schema word as it reads now **and** the compiling core's catalog version, read before and after the compile and compared at every serve (EU's pair, `ReadCatalogState`, `kc:165-168`, `kc:211-215`, `kc:257-265`); nothing kept points into a `TableAccess`, which is not held past its statement (`include/kds/catalog/catalog.hpp:810-823`) - see §5.2 |
| memory state that moves with no catalog word: the assertion registry, the lock table | 7, 16 | **not kept**: read at every execution, as today (`CheckWriteAdmission`, `cd:9731-9759`) |
| the administrator's plans | 36, 37 | read at every execution from `AdminPlans`' own instance counters (`include/kds/exec/admin_plans.hpp:295`, `:299`): a form is served only while no administrator's single-relation plan is enabled, and `WritePlanFor` runs as today otherwise |
| extension availability; the statement's clock | 12 (`blocked_by`), 19, 26 | **no form** for a statement with a function conjunct, a `NOW()` or `DATE()` residual, or over a relation whose expression Cabin an absent module blocks |
| a view minted while a DDL is open on any core | 6 | no form served while one is minted (EU's `v == nullptr`) |
| the session: namespace, isolation, role, read-only, an `ANALYZE` in flight, priority, durability | 3, 5, 17, 29, 30, 43, 44 | the namespace is the definition's (a call runs in its template's namespace only, `cd:4905-4912`); the rest are read at every execution, and no form is served under a write's `ANALYZE` |
| settings: `template_parses_kept_`, `indexes_enabled_`, `locks_`, and for a read `join_order`, `join_build_max_rows`, `sort_max_rows` | 33, 41, 42 | the first off keeps no form; the second and third are read where they are read today, inside the walk; the read's three are EU's `Key` members (`include/kds/exec/kept_chain.hpp:65-73`) |
| the call's values | 1, 2, 20, 21, 22, 25, 28, 32, 34, 37, 40 | R2, per kind in §5 |

### 3.3 The key `[design]`

Two levels, because the two things kept read different inputs.

**The definition is keyed by a generation of the template table's own**:
one instance counter moved by nothing but a write of a `sys.templates` row.
`Find` serves an entry only under the generation it was read under, and
the generation is read before the row (FQ-R4's order, `cd:4879`,
unchanged). It moves where the word moves for a template's row today:
after the row's write in `CREATE`, `DROP` and `ALTER TEMPLATE ... REPLAN`
(`cd:4194`, `cd:4238`, `cd:4585`), and nowhere else. **No transaction
writes a template's row**: the three handlers refuse inside a transaction
(`cd:4160`, `cd:4472`), are serialized by the plan DDL claim (`cd:4165`,
`cd:4481`), and the row is placed and retired outside any transaction
(`kBootstrapXid`, `wal::kNoTxnId`: `src/exec/declaration_relation.cpp:232-238`,
`:295`), visible to every core at its placement and read with no
visibility test (`ScanDeclarations`, `:94-119`). So the move after the
write is FQ-R4's whole protocol (`tt:27-41`), and **the generation must not
also move at `MoveSchemaWordIfCatalogWriter`'s sites**: those fire for
every catalog-writing transaction, and moving the generation there would
drop every definition at every DDL - H6's second half lost again, with no
correctness gained. The three row writers are the only ones
(`CreateTemplateRow`, `ReplaceTemplateRow`, `DropTemplateRow`; `DROP INDEX`
refuses a held index and rewrites no row, `cd:6796`). Two readers of the
word besides `Find` move to the generation with it: `Keep`'s eviction of
entries under another word (`tt:168-181`) and `sys.templates`' `kept` and
`kept_parses` (`src/server/sys_views.cpp:1230-1235`), which otherwise read
0 after any DDL while the definition is still served. With this, a definition and its parses
survive a DDL on any relation, a tree's root growth, `WAYSTONE ON/OFF` and
a mount's finalization: **H6's second half holds for a definition and its
parses**, and S1's cell reads `sys.templates`' `kept` across each.

**A compiled form is keyed by the definition it hangs from and by EU's
pair**, per core: forms live in a table of the core's own, found by the
definition's address and the statement's index, and each carries the
instance's schema word and that core's catalog version as EU's
`ReadCatalogState` reads them (`kc:165-168`).
A form is served only when both read as they did around its compile; a
mismatch drops it and the statement compiles as it does today, the form
kept again from that compile. **No per-relation version can stand for the
word (§3.1), so by R1's last sentence the word stays in a form's key and
H6's second half is refuted for compiled forms**: an unrelated DDL, a
tree's root growth or `WAYSTONE ON/OFF` drops every form on every core,
each rebuilt by the next call of its statement at the cost of the compile
every call pays today. A root growth is bounded by a tree's height (one a
level a tree, for its life), so it is not a rate under load; an unrelated
DDL at a rate is the case the refutation costs, and it is said in the
close's documents.

Why a form is a core's and not the instance's: its validity reads a
core's catalog version, which nothing shared may be validated against
(§3.1), and a core's own table needs no latch on the serve path. What it
costs is memory, forms times cores (§6, R9). A form shared by every core
under the word alone would need the proof that no catalog fact a compile
reads changes on a core without a word move; S0 did not make it, and
nothing here depends on it.

Recommendation: keep the two levels as above. / Basis: §3.2 - a
definition's making reads the row alone, a form's reads the catalog; A
Q-b - the word moves on DML (a root growth) and on every other template's
DDL, which today drops every definition and parse in the instance. /
Trade-off: one new instance counter, moved at three sites after the row's
write, and the `FirstGoneRelation` argument of §3.2 resting on every
dropping or renaming DDL's template refusal, against a cell per mover in S1;
A's own recommendation was to keep the word for everything, which is what
a form does here.

### 3.4 S1's cells, one per member, each failing with the member taken out

For the definition: a `REPLAN`, a `DROP`, a `DROP` and re-`CREATE` under
the name, a create refused after its row's write (a durability failure,
`cd:4240`), a call racing the row's write and the generation's move on a
second core (the carriage rig's form), and a DDL inside a transaction on
a bound relation's neighbour that commits and that aborts (the generation
does not move, the definition is served). For a form (landed with the first
kind, S2, since S1 keeps none): a DDL of each row of A Q-a's table on the
bound relation - column add, drop and rename, table rename, index create,
drop and reindex and the online build's ready flag, Cabin create and drop,
transition create and drop, a child's foreign key, a view create - on the
serving core and on another; a root growth; an administrator's plan
enabled and disabled; an assertion created (not in the key: the cell reads
that the registry is still asked at every execution); a setting of §3.2's
row changed; `ANALYZE`. Beside them R2's cells per kind (§5) and, from
A's list, the embedded window with equal ends, a statement with a `PLAN`
clause, `ORDER BY` with `LIMIT` over a unique index, and `LIMIT + OFFSET`
against `sort_max_rows`, where a kind that holds them is kept.

## 4. The premise `[measured]`

The results file carries the stamp, the method, every table and what was
cut. Method: in-server counters of a spike over `55f069866`, `cores = 1`,
`durability = relaxed`, one KWP client, ten arms of 3,000 calls a cell,
medians; no throughput figure, no A/B, compared with GB-S0's file alone.
**D** is `DispatchInner`'s span over the `CALL`; shares are of D with the
spike's copy probes in it (0.7 to 3.9 % of D), so a share of the build's
own D is that much higher.

| part (order §0.1) | GB transfer / trade / order entry | Payment | NewOrder, ten lines | `oc_dl` / `oc_dlw` (one district) | `oc_sl` / `oc_os` |
|---|---|---|---|---|---|
| D, us a call | 25.35 / 26.65 / 18.79 | 37.74 | 272.39 | 27.68 / 48.20 | 49.23 / 7.34 |
| P1 the `CALL`'s parse and its binds | 6.1 / 7.0 / 7.3 % | 6.4 % | 9.3 % | 5.3 / 5.8 % | 1.2 / 6.1 % |
| the body's `CHECK`s (two in trade) | 4.6 / 6.2 / 4.7 % | - | - | 3.9 % / - | - |
| P2 `RETURNING`, whole | 6.8 / 9.6 / 10.5 % | 5.4 % | 12.6 % | 3.2 / 9.5 % | - |
| its front end repeated | 2.8 / 5.0 / 4.5 % | 2.3 % | 6.1 % | 1.2 / 1.3 % | - |
| its read-back descent | 1.9 / 2.1 / 2.8 % | 0.7 % | 1.1 % | 0.8 / 4.8 % | - |
| P3 a keyed update's compile | 2.4 / 4.4 / 4.4 % | 6.9 % | 8.9 % | 3.7 / 2.2 % | - |
| a stored clause resolved at the execution | 1.9 / 2.0 / 2.8 % | 2.6 % | 1.3 % | 2.7 / 1.6 % | - |
| P4 an insert's typing and fold | 3.2 / 1.9 / 7.2 % | 2.8 % | 8.9 % | - | - |
| the `FOR UPDATE` read's compile | 0.9 % / - / - | - | - | 0.8 / 0.6 % | - |
| a keyed delete's compile | - | - | - | 0.4 / 0.2 % | - |
| a read's compile (point read; join; range) | - | 9.5 % | - | - | 5.9 / 24.0 % |
| a kept parse materialized | 4.0 / 4.7 / 5.6 % | 5.3 % | 9.3 % | 3.3 / 1.7 % | 0.6 / 2.9 % |
| P5 the write's descent to a key the read claimed | 1.4 % / - / - | - | - | 1.1 / 0.7 % | - |

Readings:

1. **H1, H3 and the front end of H2 are several times GB-S0's shares on
   the archive's bodies**, because their `SET` and `VALUES` expressions are
   heavier than GB's: one `oc_stock` update's `CompileAssignments` is 2.08
   us (GB's transfer: 0.21 us), one `oc_order_line` insert's typing 2.14 us,
   one `RETURNING`'s second materialize of the 10.3 KiB statement 1.26 us.
2. **Net of the form's own cost** (H1's test): a copy of the compiled
   assignments at each serve costs 1.00 us of the 2.08 us it saves on the
   stock line and 0.52 of 1.59 us on Payment's customer update, a `Step`'s
   copy 0.04 us. Served by copy the update's form nets 4.9 % of a NewOrder
   call; patched in place it nets the compile less the patch, which S0
   did not time (Estimate: under 0.05 us a statement; basis: a patch is one
   store a site and a statement of these bodies has 1 to 8 sites;
   confidence medium). The designs take the patch in place (§5.2).
3. **Estimate: a form's run leaves out up to 44 % of a NewOrder call's D**
   (basis: P3 8.9 + the clause's resolve 1.3 + the `RETURNING` front end
   6.1 and descent 1.1 + P4 8.9 + materialize 9.3 + the two binds 8.2, each
   in its present shape; confidence medium for the 26 % that is compile,
   low for the rest, which a form replaces by a patch and a fold that still
   cost something).
4. **What is under the line alone**: the bound text nobody reads (0.4 to
   0.9 %), the `FOR UPDATE` read's compile (0.6 to 0.9 %), a keyed delete's
   compile (0.2 to 0.4 %), `ParseTemplateCall` on a NewOrder (0.3 %; 1.1 to
   1.9 % on GB's bodies, Payment and `oc_dl`) and, net by estimate, P5.
5. **The same parts against a call's elapsed time** `[computed]`: a call
   of `mixed` is 152 us of D here on average, 40 us of it compile-like and
   67 us with the materialize, parse and binds; the archive's call at C02
   in `templates mixed` is 5.84 ms elapsed and 451 us of CPU (C §2.5,
   `c52b168`), so the parts are 0.7 to 1.1 % of a call's elapsed time
   there. The three reps of one archive case stand 5 to 13 % apart in NOPM
   (C §2.4). Estimate: the A/B at C02 cannot tell a kept form from level
   (confidence medium); C04, one terminal with no lock wait, has no KDS
   case in the archive and is where a CPU saving is likeliest to be read.
   An effect through shorter lock holds at C02 is unverified.
6. **Against GB-S0, same method**: the transfer's update compiles in 0.32
   us (0.43), its `RETURNING` costs 0.89 us (1.00), its second descent 0.35
   us (0.37); nothing GB-S1 to GB-S3, TMPL-AA-001 or KEY-AA-001 landed moved
   a part by more than GB-S0's own reading error. New since: a stored
   clause resolved at each execution, 0.20 to 0.49 us a write.

Beside the premise (results file §6): a log append stalled a call for
0.12 s twice in ten arms, which ASH does not sample; and `oc_dlw`'s first
statement walked 510 to 560 delete-marked slots a call in a cell that
delivers one district's orders back to back (8.2 us, 17 % of the call),
which is the retire's and no part of this order.

## 5. The designs `[design]`

### 5.1 The call's head (P1, H9; S1's second commit)

What the head does, step by step, is B §10 (M-1). What of it a kept
definition can hold, in the order S1 would take them, each built only over
R4's line on §4's figure for it:

| | today | kept | refusals |
|---|---|---|---|
| a | **the bound text of every statement is built at every call** (`cd:4968`), a new string a statement, though a statement served by its kept parse reads it for few things: `KeptFor`'s match (`cd:10320-10326`, a whole-text compare at each pick-up, twice for a carrying write), the text a refusal's byte is mapped through, and three readers that take the text as the statement's line - `DispatchInner`'s verb routing (`cd:2137`), `WithReturning`'s `RETURNING` word test (`cd:15681`) and `WritePlanFor`'s gate and variant `Choose` (`cd:15167`, `cd:15177`); each must take the verb, the returning flag and the arguments from the bound statement before the text can go | the text built where it is first read - a statement with no kept parse, a refusal, a fall to the text path; the call's own dispatch hands its bound statement over by identity, with no text to match | a refusal builds the text and maps its byte as today (`TemplateRefusalMessage`, `cd:5151-5161`): R6's bytes are computed from the same text, later |
| b | each argument's text is lexed once per hole of every statement (`HoleValueOfLiteral`, `cd:4617`, `cd:4643`) | lexed once a call, the typed value held in the run beside the argument | the refusals of `template.md` §4's five are `CheckTemplateArgument`'s, unchanged and before this |
| c | `row_write`, `def.writes()` and each `CHECK`'s parse and typing are recomputed per call though each is a function of the definition (`cd:4930-4942`, `cd:4072-4105`) | computed where the definition is read, held in it; a `CHECK` evaluates its kept typed tree | a `CHECK` whose tree cannot be typed keeps none and runs as today |
| d | a `CALL` prepared with `?` is pasted and lexed again at every execute (§2 item 6) | the `CALL`'s own parse kept where it was prepared - the name and each argument's position - and the bound parameters handed to the head as typed values | every refusal that names a byte of the `CALL` line needs the pasted text: built then, as in (a) |

(d) reaches `kwp_session.cpp` and the unnamed statement a NewOrder is
sent as (§1 item 6), which keeps no parse today (`kwp:683-687`); it is
taken last and only if (a) to (c) leave the head over the line.

### 5.2 The keyed update's form (H1; S2)

Kept, per statement and core: the relation's oid; the statement's `WHERE`
as the compile last read it - the condition list alone, not the statement
(§6: the whole AST is two thirds of a NewOrder form's bytes, and the three
folds below take the `WHERE`, not the statement: `cd:16906`, `cd:17518`,
`cd:17530`); the `Step` of `CompileWhere`;
the compiled assignments; the Cabin witness, the `SET` read mask and the
transition and foreign-key assignment lists (`cd:17424-17465`) - **kept as
positions, not as the `TransitionRef*` and `ForeignKeyRef*` they are
today**: those point into the cached `TableAccess`, which a caller must
not hold past its statement (`include/kds/catalog/catalog.hpp:810-823`;
the cache is dropped at an `Invalidate`, `catalog_cache.hpp:110-113`), so
the form re-points them into the execution's own `InitTableAccess`; the
resolved write plan of a stored clause (`StatementWritePlan`'s
`AdminPlan`, `cd:15181-15209`); for each hole, the sites it was copied to
- found by `byte_offset` and verified equal to the build's bound value
(EU's method, `kc:120-160`).

Run from the form: the sites are patched **in place, under an in-use
flag** - §4 reading 2: a copy at each serve costs half of the compile it
saves on the statements that matter. A keyed update parks on a held row
(`cd:17850-17853`) and yields on slices, so a second call of the statement
on the core can start before the first ends; the flag sends that one to
the compile, counted in `form_compiles` (§5.7), and it is cleared on every
path out of the statement, a refusal's and a cancelled task's included
(an RAII guard; a cell that parks one call and runs a second). `InitTableAccess` is asked at every execution -
its answer is not held past a statement
(`include/kds/catalog/catalog.hpp:810-823`). **Re-derived from the call's
values at every execution, never kept**: the point key (`WriteKeyOf`,
`cd:16906`), the folded tuple key window and the declared write range
(`FoldTupleKeyWindow`, `DeclaredWriteBorrow`, `cd:19584-19681`) - each
reads the `WHERE`, so the form patches its kept `WHERE`'s values too and
runs the folds on it, which is the old census's
`[quiet-wrong]` note kept: a patch of the step and assignments alone would
leave a stale window and a stale range. **S2 lists every read of the
`UpdateStmt` after its compile before the form drops the AST**; a member
still read is kept in the form beside the `WHERE`. Also per execution, as
today:
admission, the registry, the foreign-key hoist, the borrow, the descent,
`apply`.

**R2, the keyed update's cells** (a hole is patched only where the compile
left it as written; anything else compiles, counted): a hole compared to
or assigned into a `date`, `timestamp`, `decimal` or `decimal128` column
(T); a foreign-key column's constant (T, `sc:2794`); a constant `SET`
expression the compile folded (`sc:2815-2816`); a `NULL`, `TRUE` or
`FALSE` argument (no kept parse binds it); a negative or non-integer key
(S: no point key); a hole in an embedded key's window (S, A Q-d); a value
out of its column's class (S, a refusal the compile must produce). **No
form** for: a statement with a subquery or a function conjunct, a key
assignment (`move_key`), `ON CONFLICT`, a statement with no kept parse
(a hole in its `RETURNING` list is one: the bind's walk does not reach
`RETURNING`, `kept_parse.cpp:84-87`), or a parse with `WHERE` arithmetic
(`value_arithmetic_`, `parser.cpp:5149-5161`) until a stage shows the
folded copy patched. No statement of `mixed` holds `WHERE` arithmetic;
`oc_dlw`'s computed window bounds do. What the NewOrder line pair needs
instead is a hole patched **inside a typed `SET` tree** (`CASE WHEN`,
`SUBSTRING(...)::int64`, §1 item 5): a site in the compiled assignment's
expression, not a bare `SET` literal (`cd:17376`) - S2's to admit, with the
`SET` constant fold's cell above.

Consumers: every body but `oc_sl` and `oc_os`. GB's transfer assigns a
`decimal(18,2)` and so compiles under R2; the archive's are served.

### 5.3 G2: a carrying write's values handed on from the row it holds (H2, `[quiet-wrong]`; S2)

Today (B §12, M-3): after the write, `WithReturning` materializes the kept
parse a second time, resolves the relation and its table access again,
types each item, scans the transaction's trail for the statement's keys,
and for each key descends from the root (`ReadRowByKey`, `cd:15816`),
decodes every column and evaluates the items. It takes the page's head
version with no visibility test (`cd:15814-15820`), on the strength of the
statement's own claim.

Kept in the update's form: the `RETURNING` items typed
(`TypeQueryExpression`'s trees), their field descriptions (`type_val`,
`TypeModOf`, `cd:15727-15737`) and the set of columns they read. The
typing is one function, called by `WithReturning` and by the form's
build, so the two cannot type an item two ways.

Run: in `apply`, **after the row's write has succeeded** - `OverwriteTuple`
(`cd:18162`) and, with a log, its record appended and the undo published
(`cd:18176-18188`) - and still under the leaf's exclusive hold, a carrying
statement decodes the columns its items read from `encoded.value()`, the
after-image `EncodeAssigned` built (`cd:18032-18036`), and evaluates the
items into a row the statement holds. Not earlier: between the encode
and the overwrite the no-refuse window is open (`cd:17997`) and the index
half, the undo reservation and the overwrite can still refuse; an item
evaluated there would put its own refusal ahead of theirs. **An item's
evaluation failure is held, never returned from `apply`**, and raised
where `WithReturning` raises it today (`cd:15829`), after the statement's
write. The row is handed to the sink where `WithReturning` emits today -
after the write has ended, `Describe` first whether or not a row was
written (a statement that matched no row describes and emits nothing,
which `BindCarried` reads as today) - so the order of a statement's
effects and refusals is unchanged, a statement re-run after a refusal or
park that wrote nothing starts with no row (the held row and held error
are reset at each `apply` entry), and nothing is emitted from inside the
no-refuse window.

Why this is the same value: the after-image is the bytes `OverwriteTuple`
copies into the slot verbatim behind the MVCC header
(`src/storage/heap/heap_page.cpp:292-297`), and the head version
`ReadRowByKey` copies back is those bytes (`cd:10509-10518`), the row
being claimed by the transaction from before the write to its decide (R3:
which version is unchanged, only where it is read from). The items hold no
call value: a hole in `RETURNING` keeps no parse and so no form
(`kept_parse.cpp:84-87`), so a kept typed item cannot carry an earlier
call's literal. **Bounds, each a cell before the change**:

- one row only: a keyed update's point arm. `RETURNING SUM ... INTO` over
  a window keeps the trail and its descents and takes only the kept typed
  items (the front end's repeat leaves, the descents stay), because a
  walked update yields and a row held across a park is new state;
- a key-assigning `UPDATE` keeps `WithReturning` whole;
- a spilled `varchar` cell assigned by the statement and returned by it:
  the after-image holds the cell's reference and the decode resolves it
  through the var-heap under the leaf's hold, as `apply` already resolves
  the before-image's spills (`cd:17889`); that a value appended inside
  this row's no-refuse window resolves there is **unverified**, S2's
  first cell (both paths, a value over the inline width);
- a form that cannot be built keeps nothing, and the old path produces
  every value and every refusal;
- a client's `RETURNING` is not touched: the hand-on is taken only where
  the statement runs from a form inside a call.

H2's test is the order's: one series of calls run both ways and compared
reply for reply, and the two-core carriage rig unchanged.

### 5.4 `INSERT ... VALUES`' form (H3; S3)

No compiled structure exists (B §6). Kept: the relation's oid; the column
list's position map (`InsertTargetColumns`, today computed once per value
expression, `cd:8179`); each `VALUES` expression typed
(`TypeSetExpression`, `cd:8183`); the arbiter (`cd:10694-10700`); the
whole-statement copy `EvaluateInsertExpressions` makes (`cd:8176`) is not
made. Per execution, as today: the fold of each expression over the
call's values (`EvaluateSetExpression`), the named key's range
(`NamedKeyId`), an embedded id or a hashed home, the foreign-key, unique,
transition and assertion checks, the encode and the placement. Its
`RETURNING ... INTO` (NewOrder's second statement) takes §5.3's hand-on
from the row `EncodeRow` built (`cd:11735-11744`), **only once that row
is placed** (its `kInsert` or `kInsertOver` trail entry appended), its
item failures held as §5.3's. `[quiet-wrong]`: an `INSERT ... ON CONFLICT`
with `RETURNING` keeps `WithReturning` whole - under `DO NOTHING` a
conflicting row returns no row, and under `DO UPDATE` the returned row is
the update arm's after-image (`cd:15691-15695`, `cd:15801`), neither of
them the row `EncodeRow` built.

R2's cells: an expression the typer coerces from a hole into a `date`,
`timestamp` or `decimal` target (T) - the typed tree is kept and the
coercion runs in the fold, so the cell is that the fold's answer is the
compile's; a `NULL` first value, which means "issue an id" and is a shape
(`cd:8318-8321`); a row count other than one. No form for `ON CONFLICT`
with a subquery, a KWP load stream, or multi-row `VALUES`.

Consumers: GB's three bodies (heap, key issued), NewOrder (btree, key
named and computed), Payment (heap, key named).

### 5.5 The `FOR UPDATE` read's form (H4), and H8's kinds (S4)

A `FOR UPDATE` read compiles no chain (B §7): kept are the `Step` of
`CompileWhere`, the `SelectList` and the kept `WHERE`, patched and folded as
§5.2; a first-rows read keeps `first_rows` and its window fold. Consumers:
GB's transfer; `oc_dl` (by key) and `oc_dlw` (a window's first row,
computed bounds) in the archive's `only` and `only-dlw` modes; none in
`mixed`.

A point read that does not lock (Payment's last statement) is EU's kept
chain as it stands: today `keepable` refuses it for
`session.template_call() == nullptr` (`cd:14319`) because the chain's slot
is one session's. The form is the chain hung from the definition per core
(§3.3) under EU's `Key`, `SlotsOf`'s rules unchanged (`kc:86-162`).
A keyed delete's pre-walk is the update's less its assignments (B §11.4):
the same form with no assignment list. A window update is §5.2 with its
window re-derived. A join on a key and a range read are a `StepChain` with
shapes EU declines (`kc:110-115`); a form for them is new ground beyond
EU's slots and is built only if §4 puts it over the line on a consumer,
else named.

### 5.6 One key read, then written (H5, Q3 (a); S5)

B §13 (M-4): four descents stand for one key in a `FOR UPDATE` read
followed by an `UPDATE ... RETURNING` of the same key - the claim's, the
read-back's, the update's and the `RETURNING`'s. §5.3 removes the fourth.
The second and third need a position remembered across two statements of
a call and re-validated under the leaf's exclusive hold: the page fetched
by id, its epoch compared, the slot's Keystone id compared (the pairing
rule, `include/kds/storage/page_header.hpp:183-186`), any mismatch a
fresh descent. No such exclusive form exists (`VerifyTupleAt` is shared,
and `btree::Location` forbids reaching a slot by re-fetching its page,
`include/kds/storage/btree/btree.hpp:128-138`), so S5 is a new primitive
on a `[quiet-wrong]` path. Consumers of the pair: GB's transfer; `oc_dl`
(a `FOR UPDATE` read then a delete of the same key); none in `mixed`.

### 5.7 R8's column and counters

`sys.templates` gains one column beside `kept` and `kept_parses`:
**`kept_forms`**, the number of compiled forms held for the template's
statements, summed over the cores (the quantity R9 bounds). Two counters
beside it, per core and merged when read as the access statistics are:
`form_serves`, executions run from a form, and `form_compiles`, executions
of a statement that has or could have a form and were sent to the compile
- by R2 (a transformed or shape-deciding value) or by the key (§3.3). No
record waits; a build with no template registered collects nothing
(`docs/rules/rules.md` §3a).

## 6. R9: a form's bytes

`[measured]` (results file §4): one arm under `TMPL_SPIKE_BYTES`, the heap
bytes each part of an execution leaves live, by `malloc_usable_size` under
replaced `operator new` and `delete`. A form also holds its inline
structures: `Step` 744 B, `CompiledAssignment` 128 B an assignment,
`SelectList` 96 B.

| kind, on a consumer statement | compiled parts, heap bytes | the statement's AST, heap bytes |
|---|---|---|
| keyed update + `RETURNING`: NewOrder's `oc_stock` line | 9,161 (assignments 8,009; write plan 520; `RETURNING` items typed 496; step 136) | 10,533 |
| the same kind: Payment's `oc_customer` update | 4,992 | 4,960 |
| the same kind: GB transfer's source account | 1,840 | 1,824 |
| a window update (`oc_dl`'s fifth statement) | 416 | 1,296 |
| `FOR UPDATE` read by key | 248 (step 136, select list 112) | 640 |
| `FOR UPDATE` first row of a window | 392 | 1,320 |
| keyed delete | 136 | 656 |
| point read (Payment's last statement), the chain | 1,736 | 1,672 |
| join on a key (`oc_sl`), the chain | 2,456 | 2,376 |
| range read (`oc_os`), the chain | 1,552 | 1,592 |
| `INSERT ... VALUES`: NewOrder's `oc_order_line` line | **not read** by S0: 1,300 is what `EvaluateInsertExpressions` leaves live (the folded row); the typed trees §5.4 keeps are freed inside it. S3's figure for the body is below | 9,312 |

A body, every statement's parts together: `gb_transfer` 5,256 compiled and
6,120 of AST; `gb_trade` 8,776 and 9,616; `gb_order_entry` 7,040 and 8,232;
`oc_pay` 11,058 and 13,184; **a ten-line NewOrder 108,378 and 206,963**;
`oc_dl` 4,112 and 5,384; `oc_dlw1` 4,752 and 6,200; `oc_sl` 2,456 and 2,376;
`oc_os` 1,552 and 1,592.

**As S3 read it** `[measured]` (TMPL-AB-001-S3, on `wf-tmpl-ab-001` at the
stage's commit, the child of `cd50c79d3`; a Debug build, the cell
`TemplateFormTest.TheConsumersBodiesAsWrittenKeepAFormForEveryWrite`, which
prints it): **a five-line NewOrder's thirteen forms - six updates and seven
inserts - count 112,752 B against the core's ceiling**, by the forms' own
accounting (`UpdateFormBytes`, `InsertFormBytes`, the typed `RETURNING`
items), not by the allocator. The accounting is not split by kind in the
figure. Estimate: about 21 KB a line, a stock update and an order-line
insert together, so about 11 KB the insert's form (basis: this table's
9,161 B for the stock line's compiled parts and the body's three other
forms at about 2 KB each; confidence low - the form's accounting and the
allocator's are two methods). At the archive's 100 NewOrder templates of
9.5 lines on average that is about 20 MiB a core, inside reading 2's
"under 22 MiB" and the 32 MiB ceiling, with a third to spare and not half.

Readings:

1. **The statements' ASTs are two thirds of what a NewOrder's forms would
   hold if a form kept its statement whole** (207 of 315 KB). The folds a
   form re-runs read the `WHERE` alone, and a `WHERE` of these bodies is
   one to three conditions: the form keeps that (§5.2). Its bytes were not
   read apart from the AST's. Estimate: under 0.5 KiB a statement (basis:
   a keyed delete's whole AST, a `WHERE` of one condition and little else,
   is 656 B; confidence medium).
2. **Per core, the archive's templates are about 10 MiB of compiled parts**
   `[computed]`: 100 NewOrder templates of 5 to 14 lines (9.5 on average,
   104 KB each by the ten-line body's 108 KB scaled by statements) and the
   four or five small bodies a mode registers; 29 MiB if each form kept its AST. At eight cores, about 79 MiB
   against 230 MiB. These compiled figures count an insert by the folded
   row it leaves live (1,300 B a line, not the form), each `RETURNING`'s
   items with one inline `TypedSetExpr` (184 B), and a chain by
   `compile_chain`'s bytes in `raw/bytes.json`. The definitions' own kept parses (the ASTs, one copy
   for the instance) are held today and are not new.
3. **Nothing bounds it by count alone**: the table holds 1,024 definitions
   (`tt`, 16 partitions of `kMaxKeptPerPartition` 64), a body up to 64
   statements, and a statement of the stock line's weight is 9 KiB: about
   0.6 GiB a core at the catalog's bounds.

**R9's bound `[design]`**: a ceiling in bytes on the forms one core holds.
A form's bytes are computed where it is built, by one function that sums
its own containers (the kept `WHERE`, the step, the assignments' trees,
the typed items, the write plan), and S2 lands a cell that reads that
function against this section's figure for the stock line (9,161 B and
the inline sizes) within a tenth. A form whose bytes would pass the
ceiling is not kept: its statement compiles at every call as today,
counted in `form_compiles` (§5.7), and nothing is evicted to make room -
a word move empties the core's table (§3.3) and it fills again in call
order.

Recommendation: 32 MiB a core, a named constant with this derivation, set
in S2. / Basis: the archive's whole template set is about 10 MiB a core
compiled; the inserts' typed trees, not read, are at most 11 MiB more
(`ins_eval` asks for 10,173 B gross a line, the statement's copy in it,
over 1,150 insert statements) and the kept `WHERE`s about 1 MiB by
estimate: under 22 MiB. 32 MiB holds that with half as much again, and is
256 MiB at eight cores beside the 1 GiB pool the archive's cases run (C §2.2). /
Trade-off: an instance whose templates pass it pays today's compile on
the statements left out, visibly (`kept_forms` under the statements'
count, `form_compiles` rising); a constant is raised by a build, where a
setting would be a new name for the operator to carry - S2's to settle,
and no setting is added by this census.

## 7. What S0 leaves to the stages

Each stage re-measures its own premise on a spike before it builds
(`CLAUDE.md`, "Re-measure a premise before building the fix"); S0's figures
say which parts open over R4's line.

**S1.** First commit: the template table's generation and the table
re-keyed by it (§3.3), with §3.4's cells for a definition; nothing compiled
kept. Second commit, the head, by §4 and the results file's §3:

- (b), each argument lexed once a call: the two binds are 4.1 to 4.8 % of
  D on GB's bodies, 3.9 % on a Payment and 8.2 % on a NewOrder - over the
  line - but S0 did not split a bind into the argument's lex and the
  copy and fill of the parse. S1 splits it first and builds (b) on that
  figure; what is left of a bind leaves with the forms of S2 and S3, which
  patch their sites from the typed values (b) holds.
- (c), a `CHECK`'s typed tree kept: 3.9 to 6.2 % of the four bodies that
  hold one (GB's three, `oc_dl`) - built. `row_write` and `def.writes()`
  are inside the head's untimed remainder, 0.1 to 0.5 us (0.2 to 0.9 % of
  D, 1.4 % on `oc_os`, an upper bound that holds timer cost too): not
  built for their own figure.
- (a), the bound text built only where it is read: 0.4 to 0.9 % of D,
  under the line alone on every body - **not built in S1**. A statement
  run from a form does not read the text; (a) is taken with the form that
  removes its last reader on the served path (§5.1's five readers), or
  not at all.
- (d), the `CALL`'s own parse kept: `ParseTemplateCall` and the bind's
  paste are 2.8 % of a Payment and 0.6 % of a NewOrder, which is sent
  unnamed and keeps no parse - 0.9 % of a call weighted by `mixed`. Taken
  last and only if (b) and (c) leave the head over the line, as §5.1 says.

*As S1 read it (2026-12-09,
`bench/v3.6.28/results-tmpl-ab-001-s1-head-split-v3.6.28-5-g55f069866.md`).*
(b) is built for a body whose kept parses hold at least two holes a
parameter: the arguments' lexes are 2.9 % of a NewOrder and one lex an
argument leaves about 1.9 % of it, while a body that holds each parameter
once would pay for it (`oc_dl` -0.2 %). **(c)'s premise was wrong in one
part**: a `CHECK`'s typing is not a function of the definition - a
carried name's type is its column's, read at the call - so §5.1's "kept
typed tree" is not built; the predicate's text and parse are kept (2.1 to
3.8 % of the four bodies) and a call types the kept parse (0.7 to 1.1 %).
(a) and (d) are not built: (d)'s `call_parse` is 0.45 % of a `mixed` call
weighted by D. The forms of S2 and S3 find each argument's lexed value in
the run only for a body over the two-hole rule; elsewhere they lex.

**S2.** The keyed update's form and G2 (§5.2, §5.3): over the line on
every consumer (§4). Before the form: R2's cells, the cell for a hole
inside a typed `SET` tree (the stock line needs it; without it the form
serves none of NewOrder's eleven updates), the in-use flag's cell, §5.3's
bounds as cells - the spilled `varchar` cell first, which is unverified -
and the ceiling of §6 with its accounting cell. The stored clause's
resolved plan is kept in the form (1.3 to 2.8 % of D). §3.4's cells for a
form land here.

**S3.** Opens on a cell S2 left: the consumers' bodies registered as
written (`tools/tmpl_ab_001_s0_premise.py`), each `UPDATE` read for
whether it keeps a form - S2's cells hold the stock line's shape
re-spelled, not the bodies. Then `INSERT ... VALUES`' form (§5.4): over
the line (1.9 to 8.9 %).
Its first figure is the typed trees' bytes, which S0 did not read (§6).
**As S3 landed**: the cell exists
(`TheConsumersBodiesAsWrittenKeepAFormForEveryWrite`) - every `UPDATE` and
every `INSERT` of a five-line NewOrder (13), a Payment (4) and a Delivery
(3) keeps a form and a second call runs each from it; the bytes are §6's
"As S3 read it". Of §5.4, not kept: the column list's position map (the
row's reshape asks it at each execution; the typing that asked it once a
value expression is what the form removes) and the arbiter (no statement
with a conflict clause keeps a form). §5.4's R2 cell for a hole the typer
coerces into a `date`, `timestamp` or `decimal` is a decline: that
coercion judges the literal's value at the typing, not in the fold, so
such a hole keeps no form; a `CAST`'s runs in the fold and is kept.

**S4.** In this order, one a commit, each on its own re-measured figure:

1. the point read that does not lock - 9.5 % of a Payment call, the one
   kind of H8 `mixed` holds;
2. the `FOR UPDATE` read and the keyed delete, as the update's form with
   less in it: each compile is under the line alone (0.6 to 0.9 %, 0.2 to
   0.4 %), so S4 reads the compile, the materialize and the bind together
   on GB's transfer and `oc_dl` and builds only what that sum puts over
   the line;
3. a join on a key (5.9 % of `oc_sl`) and a range read (24.0 % of
   `oc_os`): over the line on templates the archive registers, read by its
   `only` mode alone, and new ground beyond EU's slots. CLA's proposal:
   built last, each only if its re-measure holds and its review finds the
   shape's key complete; otherwise a named gap at the close.

A window update's compile is 0.9 % of `oc_dl` and is not a kind of its
own: it is S2's form where S2 admits a window, or today's path. **An index
read and an index update have no consumer: named gaps at the close (R5).**

*As S4 landed (2026-12-09).* Item 1 is built: the point read keeps EU's
chain in a slot of the core's forms (order §9, S4), for one relation,
compiled under its stored clause - §5.5's "the chain hung from the
definition per core", with one thing §5.5 did not say: a body's `SELECT`
carries a stored clause, under which a named statement keeps no chain, so
the form is held to one relation, where the clause's compile reads nothing
outside the definition and EU's key. Its premise was S0's counter, not
re-measured (M13). **Items 2 and 3 are not built and were not
re-measured** (M16): the milestone's budget had about 11 minutes left at
the stage's open, and none of the four kinds is in `mixed`. H4 is not
tested. They are the close's to name.

**S5.** Opens on a spike of the re-validation alone (the leaf fetched by
id under an exclusive hold, epoch and slot compared) timed against the
0.31 to 0.35 us descent it replaces. S0's estimate puts it under the line
net (0.6 to 0.8 % of D, confidence low) with no consumer in `mixed`; if
the spike agrees, S5 builds nothing and says so, and H5's pair stays a
named gap.

*As S5 landed (2026-12-09).* **The spike was not run and nothing is
built** (order §9, S5; M18): the milestone's budget was passed at S4, and
the stage adopted the estimate above in the counter's place, so H5 is
**not tested**, neither met nor refuted. Computed from §4's figures, not
measured: a re-validation saves 1 % of a call only where it costs 0.09 us
or less on GB's transfer and 0.03 us or less on `oc_dl`, and at no cost on
the whole Delivery's body. The source re-read at `f2147c9fd` finds §5.6 as
written: three descents for the pair, no position carried between two
statements of a call, no exclusive re-validation. The pair is
`known-gaps.md` KG-542, and a later order that takes it opens on this
spike.

**S6.** The close's A/B under Q5 (a), C02 and C04 in `templates mixed`,
its method CLA's proposal at the stage's open. §4 reading 5 is what to
expect: about 1 % of a call's elapsed time at C02. The close's documents
say that H6's second half is refuted for compiled forms (§3.3), name the
kinds not built, and re-state KG-483, KG-490, KG-491 and KG-497.

*As S6 read it (2026-12-09; the close stopped, order §9, S6; M20 to M25;
`bench/v3.6.28/results-tmpl-ab-001-close-v3.6.28-13-gee0737a68.md`).*
§4 reading 5's expectation - a level reading at C02, about 1 % of a call's
elapsed time - was for the NVMe's commit path; the close ran `DEV-TMPFS`
(M21), where it expected CPU to bind, and at C02 it does not: row locks
are 71 % of the ASH samples in both arms. What the forms do there is not
level. They take about 26 % of a transaction's instructions out, as the
counter of §4 put it for a `mixed` call's compile-like share (26.1 %),
and the cycles do not fall: the frame-table latch's wait a transaction
rises by 65 to 94 us, and Delivery's p50 goes from 8.7 to 83.0 ms with
OrderStatus' and StockLevel's p50 and p99 above the opening commit's
range - a regression, on which the close stopped. At C04, one terminal,
the forms read NOPM 1.28 to 1.55 of the opening commit's. **§6's estimate
of a core's forms held**: about 20 MiB a core for the archive's template
set by estimate, and the server's anonymous memory at a window's start is
136 to 178 MiB more with the forms on eight cores; that memory is not
what costs - last-level cache misses a transaction are level (0.95 to
0.97). H6's second half stays refuted for compiled forms (§3.3); the kinds
not built are named in `known-gaps.md` KG-483, KG-490 and KG-542, and the
latch in KG-541.

**Beside the order**, for their owners (results file §6): the log
append's stall on a statement's stack, which ASH does not sample; the
delete-marked window a first-row read walks until the retire runs, to be
read again when the archive measures its `only-dlw` mode; a stored
clause's resolve at each execution, which S2 removes for an update and
which a delete and a read keep.

## 8. The review, applied

`critics-developer` read the census, the status files and the driver
before the premise was measured. Applied, all in this stage's files:

1. §3.3: the generation moves after the row's write and **not** at a
   transaction's endings - no transaction writes a template's row, and a
   move at `MoveSchemaWordIfCatalogWriter`'s sites would drop every
   definition at every DDL; the two other readers of the word that move
   to the generation are named; §3.4's cells follow.
2. §3.2: a definition's making does read the catalog once
   (`FirstGoneRelation`); why that read stays out of the key is stated,
   with what would break it.
3. §5.3 `[quiet-wrong]`: the hand-on reads the row after the overwrite
   and the record's append, not after the encode, an item's failure is
   held and raised where it is raised today, and the held row is reset at
   each `apply`.
4. §5.2 and §1: the NewOrder line pair holds no `WHERE` arithmetic; what
   it needs is a hole patched inside a typed `SET` tree.
5. §5.4 `[quiet-wrong]`: `ON CONFLICT ... RETURNING` keeps `WithReturning`
   whole.
6. §5.2: transition and foreign-key lists kept as positions, never as
   pointers into a `TableAccess`.
7. §5.1 (a): three more readers of the bound text.
8. The status files said "S0 landed" before it had; corrected, and set
   again only by the landing commit.
9. The driver's report read `call_carry` from the wrong slot, and its
   shares are of a D that holds the copy probes: the report prints D less
   the probes, and the results file states both.
10. §1: 96.1 %, the `CHECK` in all three of GB's bodies, 777 as a lower
    bound.

Rejected, with the reason: renaming the driver's `kind_of` and folding
its two check blocks into a helper - the driver's measuring path is the
one the archived arms ran, and it is not edited after the run for six
lines; cutting §3.2's member numbers - the table is R1's list, which the
order asks S0 to fix in one place, and the numbers tie each class to B's
rows. Left as read and unverified: the server's frame limit against the
loader's 500-row batches (every arm's load passed its checks).

A second pass read the results file and §0, §4, §6 and §7 against the raw
arms after they were written and found 22 defects, none moving a decision
of §7: figures and ranges corrected in place (a range that left out
`oc_dl` or `oc_dlw1`; KiB against KB; the binds' share on GB's bodies), the
archive's 72 to 74 % commit wait re-attached to a transaction's DB time,
the 26.1 % said to hold the read-back descent (25.0 % without it), and
the results file's stamp brought to `bench/README.md`: its method named
(`DEV-ASIS`, read for counters only), units in every cell, the host's
load as recorded per arm, the copy's path. Stated and not fixed: waits
were collected for the last arm whole, not per cell, and the driver did
not look for `cmake --build` or `ctest` beside `cc1plus`.
