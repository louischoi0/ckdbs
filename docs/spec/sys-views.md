# The `sys` views, and `SHOW` as sugar over `SELECT`

**Owns** SV1-SV5, the registry of `sys` views, each view's filter class and
key, the four memory-resident statistics views and `sys.meta`. Built by BO
(`instructions/v3.4.0/workorder-bo-sys-statistics-show-sugar.md`, the work
order that holds the reasoning and the stage logs). The registry is
`include/kds/server/sys_views.hpp`; every builder is a `CommandDispatcher`
member in `src/server/sys_views.cpp`; the `SHOW` rewrite is
`CommandDispatcher::HandleShow`'s table in `src/server/command_dispatcher.cpp`.

## 1. The rules

- **SV1 - one `SELECT`, one view.** Every `SHOW <target> [<argument>]`, and
  `DESCRIBE`/`DESC <t>`, names exactly one view `sys.<v>` and is rewritten
  by the dispatcher into one `SELECT` over it - its AST, built from the
  line with no parse, not its text, so a refusal
  on the argument names the byte the client wrote: a fixed column list (or
  `*`) and, where the target takes an argument, a fixed `WHERE` on the
  view's key. It runs through `HandleCatalogView`, the function a `SELECT
  ... FROM sys.<v>` reaches, and no other.
- **SV2 - the same result.** The `SHOW` spelling and the `SELECT` it stands
  for answer the same rows, the same columns in the same order and the same
  values, and refuse with the same code at the same byte. The `show_sugar`
  contract suite (`tests/show_sugar_contract_test.cpp`) pins it through
  both protocols.
- **SV3 - nothing only `SHOW` can read.** A value a `SHOW` reports is a
  column of a view. A counter with no row of its own is a `sys.meta` field.
- **SV4 - a view is the only place the data logic lives.** A `SHOW` target
  is a view plus one rewrite entry; no `SHOW` handler reads a source.
- **SV5 - a view answers as an ordinary table** (the operator's W4: *"Every
  sys-related table must be output in the form of an ordinary table."*). A
  view's result is described and emitted through the statement's
  `ResultSink` as a relation's `SELECT` is: on KWP a typed `S_ROW_DESC` and
  typed row batches, never one `TEXT` column; on the newline protocol the
  header line and rows a relation's `SELECT` prints. **`ANALYZE` is the one
  text-lines reply left**: a plan, not a table.

## 2. What a view admits

A view is materialized by its builder and then filtered, so it admits less
than a relation:

- **Admitted:** a projection, `*`, a qualified column (`FROM sys.tables AS
  t ... WHERE t.oid = 100`), `WHERE` conjuncts `column op literal` and
  `column BETWEEN literal AND literal`,
  `ORDER BY` under each column's declared type, `LIMIT` and `OFFSET`, and a
  view in a `SET` value's subquery.
- **Typed.** A column is `uint64`, `int64` where a value can be negative
  (`sys.lock_waits`' `key` and `advisory_class`, `sys.advisory_locks`' `class`
  and `id`), `varchar` or `timestamp` (UTC
  microseconds, `types.md` TY4). A `WHERE` literal is coerced to the
  column's type before any row is read (`types.md` §3.1a): `name = 5`,
  `oid = 'x'`, and against a `uint64` a negative integer and one past
  2^64 - 1 are refused with the literal's byte. A `uint64` compares unsigned; `sys.patterns.fetch_id` uses
  the full 64-bit range.
- **NULL** is a value a row does not have - an unreadable index's height, a
  Cabin's counters where no store runs, a relation's name for an oid the
  catalog no longer lists - never a 0 that reads as one.
- **Refused:** aggregation (AG12: a view's rows come from no step chain), a
  join, a subquery predicate, a boolean conjunct (`OR`, an `IN`
  list, `LIKE`, a `NOT` that leaves one, `parser-v2.md` I10;
  `NotImplemented`), a function call (`NotImplemented`), a
  column-to-column comparison, and `ANALYZE` over a view. A panel that needs
  counts reads the rows and counts them (`tools/ash_panel.py`). A form only the
  query layer reads (`parser-v2.md` I19: a value expression, an alias,
  `DISTINCT`, a set operation) is refused `NotImplemented` at the view's
  byte. The aggregation, join, `ANALYZE`, subquery-predicate and
  column-to-column refusals carry no byte (`known-gaps.md`).

## 3. Filter class (BO-Q2) `[quiet-wrong]`

A view that reports **schema objects** answers under the session's read
view, as `ddl-transactional.md` §5a requires: `tables`, `objects`,
`columns`, `namespaces`, `indexes`, `fkeys` (a foreign key is listed where
its child relation is visible). Every other view reports **engine state**
and reads no session view, so it neither filters nor ends a statement
boundary under an open DDL. A view on the wrong side of the line either
leaks an uncommitted `CREATE TABLE` or hides engine state a diagnostic
needs, with no error.

## 4. A view's key (BO-Q12)

A view may declare one key column (`sys_views.hpp`):

- **`kRequired`** - `sys.page_slots` by `page_id`: it cannot be
  materialized whole (it would read every page), so a `SELECT` without
  `page_id = <literal>` is refused `InvalidArgument` naming the key.
- **`kChecked`** - `sys.columns` by `rel_name`: optional; when written, a
  name that resolves to nothing is refused, never answered with no rows
  (`[quiet-wrong]` otherwise: a refusal turned into an empty answer). A
  bare name takes its namespace from a `namespace = '<literal>'` conjunct
  when there is one, else from the session (NS5). `primary_key` (DR-Q24) is the column's place in the relation's primary
  key, from 1, and 0 for a column outside it: the first column where the
  key is the Keystone, the declared key's columns in key order where it is
  not, and no column of a relation with a hidden Keystone and no declared
  key. `tuple_key` stays what it was: 1 on a visible Keystone column.
  The last column, `key_bits`, is the bits the column takes in an embedded
  primary key (`heap-and-tuple.md` §3.1c): its `BITS`, or its type's width
  where it has none, which no `BITS` equals; NULL for every other column.

The builder takes the first key conjunct as a bound on what it reads and
returns only what it names, so that conjunct is not compared again.

## 5. The registry

| view | filter | key | what a row is |
|---|---|---|---|
| `tables` | schema | - | a relation: oid, namespace, name, descriptor and root page ids, `clustered_type` (`HEAP`, `BTREE`, `CHAIN`), `next_id`, spare slots and how many are free |
| `columns` | schema | `rel_name`, checked | a live, visible column of a relation (no dropped column, no heap's hidden key); for a view named by `rel_name` (`DESCRIBE <view>`), each of the view's columns, named as the view names them and typed as its body returns them (`view.md` VW7) |
| `views` | schema | - | a view (`view.md` VW8): `oid`, `namespace_oid`, `namespace`, `name`, `absorbable`, `columns` (the view's names, `, `-joined), `reads` (the oids it reads), `source_text` (its body, a native `*` stored expanded) |
| `objects` | schema | - | a table object of `sys.objects` |
| `types` | engine | - | a registered type |
| `patterns` | engine | - | a `sys.patterns` row - a shape ever opted in to Waystone (`waystone-concpets.md` §4): `oid`, `fetch_id` (decimal), `fingerprint_version`, `stmt_class`, `waystone`, `use_count`, `last_seen`, `waystone_root`, `dir_depth`, and what the row's `WAYSTONE ON` bound (DI-S3) - `namespace`, `relation_oids`, `relations`, as §6.1 prints a statistics row's. `waystone` (1 or 0) replaced `origin` and `pinned` at CF-S1b, and is 1 only for a current-version row with the opt-in bit set, so a lapsed row reads 0 and its `fingerprint_version` says why; `use_count`/`last_seen` frozen at 0 since BL-S4; root and depth NULL where the row has no directory |
| `namespaces` | schema | - | a namespace, `sys` and `public` first |
| `indexes` | schema | - | a secondary index, its keys, covered columns, height and entries, how often it served a read (§6.2b) and how often its leaves split (§6.2c) |
| `fkeys` | schema | - | a declared foreign key, listed where its child is visible |
| `access_stats` | engine | - | an access shape `(rel, kind, columns)`, every core's part merged (§6.2d) |
| `relation_stats` | engine | - | a relation's Keystone budget, its tree's shape, the join planner's prior, its write activity (§6.2), its lock waits (§6.2a) and its space (§6.2c) |
| `cabins` | engine | - | a Cabin and its store counters; `key_origin` (`engine`, or `extension` where the key calls an extension's function) and `supplier` (that module's; NULL otherwise) (FP-S4) |
| `assertions` | engine | - | an assertion, whether it is enforcing, and its counters |
| `transitions` | engine | - | a declared Transition, verbatim |
| `statistics` | engine | - | the planner's relation statistics (CY-S1b, CY-S4, `plan-stats.md` PS23): `relation_oid`, `namespace`, `name`, `kind` (`relation`), `state` (`published`, `pending`, or `none` for a locked relation that holds nothing), `origin` (`gathered`, `imported`, `engine` for the estimate the engine's own gather put in a stale one's place, or `observed` for the steward's sampled prior, whose `version`, `leaves` and `made_at` are NULL), `version`, `rows`, `leaves`, `made_at`, `locked`, `used` (1 on the row the planner prices the relation from), `document` (the row's export text, `EXPORT STATISTICS`'s answer) |
| `statistics_history` | engine | - | the replaced managed versions of a relation, oldest first, the last 8 (CY-Q12 (a)), the engine's own never among them: `relation_oid`, `namespace`, `name`, `version`, `origin`, `rows`, `leaves`, `made_at` |
| `column_statistics` | engine | - | a version of a column's statistic; the join planner prices by the `published` one (PLAN-AE-002, `plan-stats.md` PS25, PS30, PS32, §11): `relation_oid`, `namespace`, `name`, `column`, `state` (`published`, `pending`, `replaced`, oldest first, or `none` for a locked column that holds nothing), `origin` (`gathered` by a user, `imported`, `engine`), `version`, `locked` (the column's own lock; its relation's is `sys.statistics`'), `gather_id` (NULL for an imported one), `made_at`, `leaves_read` of `leaves`, `rows_read`, the relation's `rows`, the sample's `nulls` and `spilled`, `distinct_values` as estimated, `common` and `buckets` (how many of each), `common_values` (`value=rows`, the most first) and `histogram` (the bounds), both text joined by `, `, and `document` (the export text). A column gone since, or a version of a type its column no longer has, has no row |
| `statistics_gathers` | engine | - | a gather of columns (`plan-stats.md` PS27, PS30): the last 64 finished, oldest first, the running one, then the queue: `gather_id`, `relation_oid`, `namespace`, `name`, `columns`, `requested_by` (`engine` or `user`), `state` (`queued`, `running`, `published`, `cancelled`, `no_quiet_time`, `failed`), `core`, `leaves_read`, `steps`, `requested_at`, `finished_at`, `detail` (why one published nothing) |
| `plans` | engine | - | a managed plan's `sys.plans` row (`plan_id`, `name`, `origin`, `state`, `fetch_id`, `relations` as written, `join_order` as run, `variants`, `written_at`, `statement` with its literals written `?`). `origin` is `captured` (a captured join order, CX-S1a; `state` `enabled`, `variants` NULL), `admin` (an administrator's plan, CX-S1b) or `holder` (a plan made under the `plan` capability, FR-S2, read as an administrator's is in every column), and `creator`, the column before `statement`, is the user that made an administrator's or a holder's plan - NULL for a captured one and where the session had no name (`auth = off`). An administrator's or a holder's `state` is `enabled`, `disabled`, or `invalid` where a relation it names is gone or its fetch id is another fingerprint version's. **Either origin reads `invalid` where a rename has put its key out of every statement's reach** (DI-S4, `exec::PlanRowCanMatch`): a relation its stored statement names is no longer named that, or a column the statement writes by its binding is no longer one - derived at the read from the row and the catalog, nothing written, and only what is established (an unqualified column's rename is not). An administrator's plan has its `join_order` its `ELSE` variant's, and `variants` every variant in rule order as `<name> WHEN <rule> ORDER (<binding>, ...)` or `<name> ELSE ORDER (...)`, each followed by ` ACCESS <binding> <pin>, ...` where the variant pins an arm (CX-S3a), joined by `; `. A row this build cannot read shows `unreadable` and its text as stored |
| `extensions` | engine | - | one row per linked extension module and per created row (FP-S2, `extension.md`): `name`, `version`, `interface_version`, `supplier`, `state`, `problem`. `state` is `created` (a `sys.extensions` row and a valid module), `linked` (a valid module, no row), `invalid` (the registry kept the module out of the build's catalog; `problem` says why, NULL otherwise) or `unavailable` (a row whose module is not linked). Reads no session view |
| `templates` | engine | - | one row per templated transaction registered (FQ-S1, `template.md` §5): `name`, `namespace` (the one it was created in and is called from), `parameters`, `statements`, `state` (`bound` where registration compiled the body and every relation and view it bound is there, `registered` for a row from before GB-S1, or `invalid` for a row this build cannot read or one a bound relation of is gone, `problem` saying why and NULL otherwise; derived at each read), `kept` (1 while the instance's table holds the template's definition under the schema word as it stands, so its next call reads no row; `template.md` §6), `kept_parses` (of its statements, how many that kept definition holds a parse for, the rest parsing their text at each call; NULL while no definition is kept), `revision` (the row's: 1 at `CREATE TEMPLATE`, one more at each `ALTER TEMPLATE ... REPLAN`, 0 for a row from before GB-S3, NULL for one with no head), `plans` (GB-S3, `template.md` §4b: each statement that runs under a `PLAN` clause as `<ordinal> <setter> <clause>`, `; ` between two, the setter one of `written`, `registration`, `replan`, `admin`; empty where every statement's arm is chosen at the call), `source` (the `CREATE TEMPLATE` statement verbatim, without the row's head and without any stored plan). Nothing is kept compiled, so no column says what is. Reads no session view |
| `functions` | engine | - | every function a statement may call (FP-S2): `extension` (NULL for a built-in, else the extension's name), `name` (unqualified), `purity` (`immutable`, `stable`, `volatile_statement`, `volatile_row`), `arity` (the fewest arguments), `arg_type`, `result_type` (NULL where the entry declares none, as a value-form-only built-in's polymorphic arguments). Built-ins and the functions of valid linked modules; reads no session view |
| `lever_log` | engine | - | what the holders of the `plan` capability did (FR-S4, `parser-v2.md` I12, `exec/admin_plans.hpp` `LeverRecord`): one row a lever statement a session below admin ran - `CREATE PLAN`, `ALTER PLAN`, `DROP PLAN`, `ADVISE PLAN` - oldest first: `seq` (counts every record of the run, so a gap at the head is what the bound dropped), `at`, `user`, `lever`, `outcome` (`ok`, `permission` - the plan was not the session's, `resource_exhausted` - a holder's bound, or `refused`), `statement` (the words up to its `FOR`, one space between, cut at 256 bytes on a character: the verb, the plan's name, an `ALTER`'s action with a replaced variant's rule as written, and no literal of the example, a malformed one's included; last, as the column that can hold commas). The instance's last 1,024, memory only, emptied by a restart; an administrator's plan DDL, a holder's other statements, and a plan statement refused before it is routed (a session without the capability, a `READ ONLY` transaction, the archive's fail-closed gate) are no rows |
| `plan_advice` | engine | - | an `ADVISE PLAN`'s latest advice for one statement shape (CX-S7, `parser-v2.md` I12): `fetch_id`, `relations` as written, `in_force` (the plan it was priced against: `written`, `captured`, `uncaptured`, `searched`, or `admin:<plan>/<variant>`), `searched` (0 for a join the search never orders and for one relation), `proposed_order`, `cost_ratio` (the proposal's cost over the plan in force's, as text with three decimals; under 1 cheaper), `generation` (the statistics generation read), `advised_at`, `arms` (one relation's, each with its rows, price and sources; NULL for a join), `statistics` (the compared columns' statistics, with their age at the advice; NULL where none has one; `plan-stats.md` §12), and `proposal`, the `CREATE PLAN` text over the statement's shape with its literals `?` (NULL for a block `CREATE PLAN` refuses, a subquery predicate's, and where no pin is proposed). Memory only, one table for the instance, emptied by a restart, oldest first; bounded at 1,024 shapes `[provisional]`, the oldest dropped past it; a relation dropped since reads `oid <n>`. Never read by a compile |
| `cabin_optimizer` | engine | - | a managed entry of the Cabin controller; refused where no controller runs |
| `lock_waits` | engine | - | one lock wait (§6.3) |
| `advisory_locks` | engine | - | one holder of one advisory key at one mode, now (§6.3a) |
| `statement_stats` | engine | - | one statement shape (§6.1) |
| `statement_histogram` | engine | - | one non-empty log2 latency bucket of one statement shape (§6.1a) |
| `refusal_stats` | engine | - | one error code a core has refused a statement with (§6.1b) |
| `checkpoints` | engine | - | one checkpoint run (§6.4) |
| `volume_census` | engine | - | the mount's census: one `allocated` row, then one class and owner of the pages it found allocated and reached by no root (§6.4a) |
| `wait_event_names` | engine | - | one wait event of the registry (§6.5) |
| `wait_stats` | engine | - | one event on one core, plus a NULL-core total row per event (§6.6) |
| `wait_histogram` | engine | - | one non-empty log2 bucket of one event on one core (§6.6) |
| `commit_wait_spans` | engine | - | one span or count of the commits that parked on one core, a NULL-core total row for each, and the instance's `device_write`, `device_sync`, `device_sync_beside_data` and `data_sync` (§6.6a) |
| `commit_wait_span_histogram` | engine | - | one non-empty log2 bucket of one span on one core, or of the instance's device writes and syncs (§6.6a) |
| `run_queue_waits` | engine | - | one part of the run queue's wait, or one scheduling group's polls, on one core, and a NULL-core total row for each (§6.6b) |
| `run_queue_histogram` | engine | - | one non-empty log2 bucket of one part or one group's polls on one core (§6.6b) |
| `txn_histogram` | engine | - | one non-empty log2 bucket of the lives of one core's explicit transactions, by access mode (§6.1c) |
| `session_waits` | engine | - | one event a session has waited on, cumulative (§6.6) |
| `session_state` | engine | - | one session's statement task as last published (§6.6) |
| `ash` | engine | - | one active-session sample (§6.7) |
| `page_slots` | engine | `page_id`, required | one page's header row, then one row per slot - or, on an internal node, its leftmost child, then one row per entry |
| `meta` | engine | - | one `sys.meta` field: `(section, field, value)`, the session's core's (§7) |

| spelling | answers with |
|---|---|
| `SHOW META` | `SELECT * FROM sys.meta` |
| `SHOW TABLES`, `NAMESPACES`, `PATTERNS`, `ACCESS`, `CABINS`, `INDEXES`, `FKEYS`, `ASSERTIONS`, `TRANSITIONS`, `PLANS`, `VIEWS`, `CABIN_OPTIMIZER` | `SELECT * FROM sys.tables`, `sys.namespaces`, `sys.patterns`, `sys.access_stats`, `sys.cabins`, `sys.indexes`, `sys.fkeys`, `sys.assertions`, `sys.transitions`, `sys.plans`, `sys.views`, `sys.cabin_optimizer` |
| `SHOW BUDGET` | `SELECT oid, namespace, name, next_id, ids_issued, ids_remaining, budget_used_ppm, budget_warning, budget_exhausted FROM sys.relation_stats` |
| `SHOW PAGE <id>` | the header and slot columns of `sys.page_slots WHERE page_id = <id>`; `SHOW PAGE <id> VALUES` adds `value`, the payload in hex |
| `DESCRIBE <t>`, `DESC <t>` | `SELECT * FROM sys.columns WHERE rel_name = <t>` |

`lock_waits`, `advisory_locks`, `statement_stats`, `statement_histogram`,
`refusal_stats`, `txn_histogram`, `checkpoints` and `relation_stats`'
activity have no `SHOW` spelling (BO-Q10), and neither do `types`,
`objects` or an unkeyed `columns`. `SHOW TRACES`, `SHOW TRACE` and
`TRACE ON` are retired with the trace sink nothing ever installed (BO-Q9);
an unknown target is refused at its byte.

## 6. The statistics views

**Memory-resident** (BO-Q5 (b)): no oid, no root page, no format change;
emptied by a restart and by a restore. Each keeps **one part per core**
(`stats::kStatsParts`, asserted equal to `kMaxCores`): the core a row
describes is its part's only writer. **A write never fails, delays or
reorders what it describes, and never waits** (`docs/rules/rules.md` §3a;
DL-S2) - in one of two shapes:

- **a row of fixed counters takes no latch**: relaxed single-writer words
  in a part that is never moved, which a builder on any core reads as they
  stand - `sys.relation_stats`' activity and lock columns, the leaf
  counts, `sys.indexes`' usage, `sys.access_stats`, the Cabin store's
  counts (`stats/counter_table.hpp`, `stats/access_stats.hpp`), as
  `sys.refusal_stats` and the transaction counts always were. A row's
  columns may differ by an event in flight. **Such a part is a fixed table
  allocated whole at its core's first row** - about 576 KiB a core for the
  relation counts, 384 KiB each for the leaf counts and the index usage,
  192 KiB for the Cabin probe counts, where the maps they replaced grew
  with use - and never grown: its bound is the store's own (§6.2, §6.2b);
- **a row that is more than counters is under its part's latch**
  (`LatchKind::kStatsRing`), which a record takes by the try form:
  `sys.statement_stats`, `sys.lock_waits`, `sys.checkpoints`, `sys.ash`,
  the planner's parts. The one other taker is a builder's copy - room made
  before the hold, nothing merged or decoded under it - and a record that
  meets it is dropped and counted, apart from the bound's drops:
  `statement_stats_busy`, `lock_waits_busy`, `checkpoints_busy`,
  `ash_busy`, `plan_stats_part_busy` (`sys.meta`).

A row past a bound or an allocation that fails is dropped and counted in
`sys.meta` (SV3). No row is read by the engine, so none can change a
result - a lost or wrong row costs a reader's insight, never an answer. **No switch**
(BO-Q8): recording is always on - but for `sys.access_stats` (§6.2d),
which kept the `access_statistics` key it had as a catalog relation
(DA-Q4 (a)). At BO's close it cost 0.35-0.52 us of
server CPU per point statement, inside the measurement's spread
(`bench/v3.3.0/results-bo-close-v3.3.0-23-g86d1fe1a.md`); that number is of
the statement's record before DF widened it. What DF added costs a tuple
key read about +0.5 us more at `cores = 1` - §6.1's cost columns +0.44 us
(`bench/v3.4.13/results-cx-close-bisect-v3.4.13-1-g11f72ce9.md`), §6.1c,
§6.2b, §6.6's two ages and §7's `txn` fields +0.07 us together - and an
index-served read +0.18 us beyond §6.1's share, which was not measured on
that shape; a write is inside the measurement's floor
(`bench/v3.4.13/results-df-close-final-v3.4.13-17-gc16b4fc2.md`). `sys.refusal_stats` (§6.1b) and the transaction statistics
(§6.1c, §7's `txn` counts) are the two stores with no latch: each a fixed
table of single-writer words a core.

### 6.1 `sys.statement_stats` (`stats/statement_stats.hpp`)

One row per `(fetch_id, plan_id, kind, binding)` for the instance, the
cores' parts merged at read - `plan_id` (FO-S3), the last column but one, the hash
of the statement's own `PLAN (...)` clause and 0 where it wrote none, so one
shape under two clauses is two rows side by side, and a clause's
`plan_source` is `clause` or `clause_declined` (`parser-v2.md` I11b);
`sys.statement_histogram` carries the same `plan_id`, last: `binding`, `namespace`, `relations`, `relation_oids` (below),
`calls`, `refused`, `total_us`, `max_us`, `first_seen`, `last_seen`,
`plan_source`, `plan_name`, `variant`, the cost columns below
and `shape_text`, the first statement seen, cut to 256 bytes at a character
boundary. **`plan_source`** (CX-R11) is where the shape's join order came
from at its latest compile, on the core that saw the shape last: `admin`
(an administrator's plan, named by `plan_name` and `variant`, which are
NULL otherwise), `captured`, `searched`, `deferred` (searched, not
captured), `unkeyed`, `over_ceiling`, `declined` (a captured order declined
for the statement), `admin_declined` (a plan's variant declined; `plan_name`
and `variant` name it) or `written`. **NULL is a block the join planner
did not order and no plan chose**: a statement over one relation under
every `join_order` - unless it has an administrator's plan (CX-S3b), which
reads `admin` or `admin_declined` - and under `planned` and `fixed` also a join of tuple
key descents alone, a `SELECT *` join and a join with a subquery
predicate, each of which runs its written order unsearched (under
`written` those three read `written`). A subquery's compile never sets
it: the row is the statement's.
It is how a DBA or an agent finds a shape that runs uncaptured. `kind` is the first whitespace-separated token, upper-cased, when
it is a verb the dispatcher routes, else `OTHER`; only `SELECT`, `INSERT`, `UPDATE`
and `DELETE` carry a fingerprint, so every other kind is one row at `fetch_id = 0` -
but `ANALYZE <statement>`, which is kind `ANALYZE` under the shape of the
statement it names, a refused `ANALYZE DELETE` included.
Recorded once per statement at its end, timed whole - a park, a re-run and
the group commit are one call; a refused statement is a call. A statement
the engine issues itself (a listener's `ROLLBACK`, a KWP load's
`BEGIN`/`COMMIT`) and a load chunk are not counted. 4096 shapes per core;
`statement_stats_dropped`. **A shape's slot is 816 bytes** beside its
176-byte key and its text - about 1.2 KB a shape with a 256-byte text - so
a core's part holds at most about 5 MB and 64 cores' about 310 MB, each
allocated on a shape's first statement and kept until the instance stops.

**A row is one binding's** (`stats/statement_binding.hpp`, DI-R2). A fetch
id is a hash of the statement's text and holds no namespace and no oid, so
one text is two statements wherever a name in it resolves to two relations:
under two namespaces (`USE`, NS5), or over a relation dropped and created
again under its name (DT2). The row's key therefore carries what the
statement bound: **the distinct relations it declared at its binds, in
first-declared order** - a join's, a subquery's, a write's target and then
its subqueries', a query layer statement's as its compile describes them -
**and the namespace its unqualified names were resolved in**. It is the
resolution that answered: a resolve made again because a DDL moved under
it forgets the first, and a query layer walk, which runs or not by the
data, declares nothing into it. Two statements that resolved any
reference differently are never one row: under one default namespace two
written names are one relation only where they are one name, so equal
lists are equal resolutions of every reference, and the namespace is what
tells `a.t JOIN b.t JOIN t` under `USE a` from the same text under
`USE b`. A statement that writes every name qualified has no namespace and
is one row whatever namespace its session is in.

- `binding`: `bound`; `none`, a statement that declared no relation -
  refused before its bind, naming none, or of a kind with no fingerprint;
  or `over`, a statement that declared more than 16 distinct relations,
  whose binding is not held: every such statement of a shape is that one
  row, and the row is no binding's.
- `namespace`: the name of the namespace the unqualified names were
  resolved in, `oid <n>` once it is gone; NULL where the statement wrote
  none, and for `none` and `over`.
- `relations`: the bound relations, each `ns.name`, or `oid <n>` once it
  is gone, joined by `, ` as `sys.plans`' are; NULL for `none` and `over`.
- `relation_oids`: the same relations by oid, joined the same way. **The
  identity a reader groups and joins by**: a name moves with a rename, and
  a relation dropped and created again reads the same name on two rows.

A statement refused part way through its bind is the row of what it had
declared by then - a `SELECT` refused in its compile, a write refused past
its target - unless the query layer answers in a native compile's place,
whose binds are then no part of it. **A `SELECT` the native grammar does not parse has no
fetch id** - a set operation, and every other form only the query layer
reads - so it is kind `SELECT` at `fetch_id = 0`, one row a binding: the
row of every such text over those relations. `plan_source`, `plan_name` and `variant` are the row's
own binding's. The relations are not the references of a captured order's
key (`sys.plans`' `relations`, a searched block's references with their
repeats): for a planned block with no self-join the two are the same
relations in the same order.

**A relation that is gone keeps its rows until its pages are reclaimed**
(FE-S3, FE-Q2 (a)): its oid is never reissued, so its rows take no further
call, and they stay readable and count against the part's bound until the
reclaim of its pages finishes (`drop-table.md` DT1; a create that never
stood is reclaimed the same way) - then core 0's tick, where the reclaim
steps, forgets every row whose binding names it
(`StatementStats::ForgetRelation`, trying each part's latch and asking a
busy part again at the next step) and every `sys.access_stats` shape of
it. **No statement reclaims**: a record does nothing but record
(`rules.md` §3a). An `over` row cannot tell its relations and stays, and
`sys.relation_stats` and `sys.indexes` keep a dropped relation's counts
until a restart (their stores forget nothing).

**The bounds, as built** (FE-S3): a part holds 4,096 shapes and a new
shape that meets its core's part full is dropped and counted
(`statement_stats_dropped`), every time, while the known ones go on counting
(KG-214); the bound is a core's, so the merged view may hold more rows than
one part does (KG-368, `sys.access_stats` too, whose key raises its bound).
A shape is the token stream's, so `IN (1, 2)` and `IN (1, 2, 3)` are two
shapes in every store keyed by fetch id (KG-322). More than 16 distinct
relations are one `over` row a shape (KG-245). A view's read copies a part
under its latch, a shape's slot being 816 bytes and its key 176: what that
copy delays - the records it drops, counted in `*_busy` - grew with them
and is FM's to price (KG-219, KG-248). An `sys.access_stats` forget orders
the writes, not the statements (DA-R5): a `SELECT` whose borrow was refused
and that records after an `ADD COLUMN`'s forget can re-admit the reused
position's shape (KG-367).

**What a shape costs**, between `variant` and `shape_text`: `conflicts`,
`rows`, `rows_examined`, `pages`, `compile_us`, `timed_calls`, `cpu_us`,
`sched_us`, `commit_us`, `io_us`, `net_us`, `app_us`, `other_us`,
`page_reads`, `log_bytes`, `log_records`; and `cap_declined`, the last column. **A column the engine could not
fill for any call of the shape is NULL, never 0, and a call it could not
fill for is in no sum.** The time split, the page reads and the log are
the statement's whole, its re-runs and waits included; `rows`, the chain's
counts and `compile_us` are its last run's. Every one of them is summed
over the shape's calls - `compile_us` over the calls that compiled one, so
`compile_us / calls` is a mean per call (per compile only where every call compiled), never one compile. A refused call adds no `rows`
and no chain count; it keeps its time, its log and, where it got that far,
its compile.

- `conflicts`: the calls refused `TxnConflict`, a subset of `refused`, by
  the code the client was told - so a deadlock's victim is one.
- `rows`: what a statement gave its result sink - produced, not what a KWP
  `max_rows` let leave - or reported affected; a `RETURNING` write's rows
  are counted once, as affected.
- `cap_declined`: of the calls whose chain ran to its end, those whose driving
  step passed its plan's `CAP`, or `SKIP`'s own bound, and walked (`index.md` IX8e, IX8f) - 0 for a write,
  which takes no `CAP`.
- `rows_examined`, `pages`: the rows and pages the statement's own step
  chain counted (`pages` exact on a walk and one a keyed access, whatever
  the tree's height), summed over the calls whose chain ran to its end: a
  native `SELECT`'s, a fold's, an `ANALYZE`'s. **An `UPDATE`, a `DELETE`
  and a locking read count their row walk** (FE-S1, FE-Q1 (a)): every row
  `WriteWalk::Qualify` judged - by a key, through an index, or walked, a
  delete-marked slot included, a leaf its look passed over included - and
  the pages those rows sat on, a page counted as the walk moves onto it,
  so an empty leaf counts none; a parked write's resume counts on from its
  park. A `WHERE` holding a subquery is counted by its collection pass,
  which judges every row, and its write pass adds nothing. **Its limits**:
  a resume after a held row judges that row and its leaf again and counts
  them (one row and one page over); a page is known by its frame, so one
  evicted between the look and the visit counts twice, and another loaded
  into the same frame within the walk counts none; a statement re-run whole
  records its last run. **NULL where nothing of the statement's own counts**: an `INSERT`;
  a query-layer `SELECT`; a view's `SELECT`. A subquery's chain - a
  `SELECT`'s or a write's `WHERE`'s - and a query-layer walk's are in no
  row (KG-217's remainder, stated at FE-S1).
- `compile_us`: from the head of the call's last run to its own chain
  compiled - a `SELECT`'s chain, an `UPDATE`'s or `DELETE`'s `WHERE` - so
  the parse and the name resolution are inside it, and for an `UPDATE` so
  are its `SET` subqueries, which run before its `WHERE` compiles. NULL for
  a shape that compiles none.
- `timed_calls`: the calls that ran inside a task of their own session,
  which is every statement a listener submits and no statement a
  synchronous dispatch runs outside a task. **Only those have a time split,
  page reads and a log count**, and each of the columns below is NULL where
  `timed_calls` is 0.
- `cpu_us` and the six after it: the session's wait statistics at the
  statement's end less at its head, what `ANALYZE`'s DB-time line reads
  (§6.6). `cpu_us` is ON_CPU time; `sched_us`, `commit_us`, `io_us`,
  `net_us` and `app_us` are the wait classes Scheduler, Commit, User I/O,
  Network and Application (`wait-events.md`); `other_us` is every other
  class of DB time, so the seven sum to the timed calls' DB time. The
  stall a blocking read puts on the core's other tasks is no statement's
  (CJ-Q8).
- `page_reads`: the statement's own blocking reads, the counts of
  `io.page_read`, `io.var_heap_read` and `io.scan_ring_read` in that
  delta. There is no hit count: `pages` is a logical count.
- `log_bytes`, `log_records`: the log records the statement's task
  appended, by encoded size, booked at the append to the session of the
  task being polled (`sched::BookLogAppend`). They include what a statement
  appends under no transaction (an issued key's mark, a tombstone's retire)
  and an autocommit statement's commit record; an explicit transaction's
  commit record is its `COMMIT`'s. A record appended outside a statement
  of the session - a checkpoint's, the listener's `ROLLBACK` at a close or
  at the lifetime ceiling - is no shape's.

### 6.1a `sys.statement_histogram` (`stats/statement_stats.hpp`)

A shape's latency distribution: `fetch_id`, `kind`, `binding`, `namespace`,
`relation_oids` (the `sys.statement_stats` row's, the columns the two views
join by), `bucket`, `lo_us`, `count`. Every call's elapsed time - `total_us`'s, a refused call's
included - falls in one of `sys.wait_histogram`'s 32 buckets (§6.6): bucket
k holds `[2^k, 2^(k+1))` microseconds, the last is open-ended, and bucket 0
takes everything under 2 us. One row per shape and non-empty bucket, the
cores' parts merged as `sys.statement_stats`' are; a shape's counts sum to
its `calls`. It shares the shape's slot and bound.

### 6.1b `sys.refusal_stats` (`stats/refusal_stats.hpp`)

How statements were refused: `core`, `code`, `count`, `last_seen`. One row
per core and code with at least one refusal; `code` is the name of the
wire's pinned category the client was told (`protocol.md` §11:
`TXN_CONFLICT`, `ALREADY_EXISTS`, ...), and a refusal built from a bare
message reads `INVALID_ARGUMENT`, as its line reads back. A deadlock's
victim reads `TXN_CONFLICT`; `sys.lock_waits`' `outcome` tells the two
apart, in a ring that overwrites. Counted once per refused statement at
its end, where `sys.statement_stats`' call is, so a refusal the session
layer answers before the dispatcher - a protocol error - is in neither.
Bounded by the registry: 64 codes a core, a fixed 1 KB, no allocation, and
keyed by nothing a client can mint. Read without a latch, so a row's
`count` and `last_seen` may differ by a refusal in flight.

### 6.1c `sys.txn_histogram` (`stats/txn_stats.hpp`)

How long explicit transactions live: `core`, `access`, `bucket`, `lo_us`,
`count`. A life runs from the head of the transaction's `BEGIN` to the
instant its end is handled - its `COMMIT`, its `ROLLBACK`, the listener's
rollback at the lifetime ceiling or at a close - and falls in one of
`sys.wait_histogram`'s 32 buckets (§6.6). A `strict` commit that parks for
its sync is recorded before that park, so its wait is not in its life.
`access` is `read write` or `read only`: a `BEGIN ... READ ONLY`
transaction's life is kept apart. One row per core, access mode and
non-empty bucket. **An autocommit statement's transaction is not here**;
its statement is in `sys.statement_histogram`. The store is §7's `txn`
counts' (a fixed 0.6 KB a core, no latch, no allocation), and an instance
with no clock records no life.

### 6.2 `sys.relation_stats`' activity (`stats/relation_stats.hpp`)

`inserts`, `updates`, `deletes`, `purged`: the rows a relation's write
statements reported since the instance started, every core's summed.
`key_rebinds` and `rebind_spills`, the last two columns: the rows placed
over a tombstone of their key on a btree, and the spilled values those
tombstones named (`heap-and-tuple.md` §4.1d, §3.4a); a
rebind is an insert too. Both count at the placement, as the activity
columns count at the answer: a rebind that is rolled back or taken back
stays counted, though its tombstone and values stand whole again, so
`rebind_spills` is an upper bound on the values a rebind left to be
released. A
statement is counted when it answers, not when its transaction decides -
rows an explicit transaction rolls back, or an autocommit statement whose
deferred commit a fail-stopped log aborts, stay counted. A KWP load chunk's
rows are inserts. `purged` counts the tombstones the engine retired on a btree relation -
the driver's, an `INSERT`'s at a full leaf and one naming a deleted key
(`heap-and-tuple.md` §4.1e) - counted on the core that retired them and
whatever the statement beside them decides, a retire being no
transaction's (PU6). A heap's
slot release is not counted here. The budget columns are exact, through `BudgetOf`; `height` reads
the clustered tree's root, and `leaves` counts the children of its level-1
nodes, reading no leaf - NULL on a heap, which has no node over its pages:
`GATHER STATISTICS ... PENDING` counts them, in slices, moving no plan
(`sys.statistics.leaves`); `est_rows` and `generation` are the join
planner's published prior (`plan-stats.md` §6). **The bound, 4096 relations
per core, counts every relation a core has written since the instance
started, dropped ones included** (BO-Q15 (b)): past it, that core's writes
of a relation new to it are dropped, the view under-counts the relation,
and `relation_stats_dropped` above 0 says so. **Three readers act on these
counters and under-count with it**, until a restart: the planner's refresh of
a published statistic and its retry of a failed gather (`plan-stats.md`), which
read such a relation as unwritten and leave its figures as they are, and the
unasked index purge (`index.md` §2.3, where built), which is never offered it.
Plans can then run on old figures; no answer depends on one.

**The retire's notes** (`exec/tombstone_retire.hpp`, `sys.meta` section
`retire`): `retire_notes`, the notes `DELETE`s left the btree retire's
driver since the instance started; `retire_notes_dropped`, those a queue
at its bound refused; `retire_notes_pending`, those held now. A dropped
note costs its tombstone the driver's visit and no answer
(`known-gaps.md` KG-522). With `unlink_emptied_leaves` on (BTREE-AB-001
F3): `retire_leaves_unlinked`, the emptied leaves unlinked since the
instance started; `retire_leaves_pending`, those awaiting their grace now
(a mount's included); `retire_leaves_freed`, those freed since the instance
started (a mount's included); `retire_leaves_oldest_pending_ms`, how long
the oldest pending one has waited, 0 when none does. Read when asked;
nothing waits on them.

### 6.2a `sys.relation_stats`' lock waits (`stats/relation_stats.hpp`)

`lock_waits`, `lock_wait_us`, `lock_deadlocks`, `lock_fault_nets`: the lock
waits registered on a unit of the relation since the instance started,
every core's summed - how many, their time, and how many of them ended
`deadlock` and `fault_net`. **Counted where a `sys.lock_waits` row is
recorded** (§6.3), from that row's relation, time and outcome, so the four
keep what that ring has overwritten - and a row the ring lost to a
reader's copy (`lock_waits_busy`), since these columns take no latch - and
are bounded by it in nothing else: what records no row there is in none of
them. `lock_deadlocks` summed is
therefore the deadlocks that wrote a row, not every deadlock refusal - a
victim whose slot had already flipped writes none, nor does an online index
build's drain - and a wait a destroyed frame ended (`cancelled`) is in
`lock_waits` and `lock_wait_us` alone. They share §6.2's store, part and
bound: a relation's first wait on a core is that core's first sight of it.

### 6.2b `sys.indexes`' usage (`stats/index_stats.hpp`)

`probes`, `ranges`, `entries_scanned`, `rows_resolved`, `last_used`: how
often each secondary index served a read since the instance started, every
core's summed. Folded from the executor's per-step counters where a chain's
run is recorded: for every step an index served, the times the step walked
it between one pair of bounds - `probes` for an equality step, `ranges` for
a range step - the entries it read there and the tuple keys it then
descended for, and the instant of the latest such run: `last_used` is the
head of that run's statement - kept on the monotonic clock, so the fold
reads no clock, and shown as the wall instant that long before the read -
and is NULL for an index no read has used and on an instance with no
clock. **A walk is counted where the index is
read**: an index step under another step counts once per row of the outer,
a value list once per value (`index.md` IX8b), an index union once for each
branch's index (IX18) - one that then declined past its bound included, having
read it - and a step that names an
index and walks its relation instead - the `indexes` key off, the index
dropped under a compiled chain, a correlated probe that could not key -
counts nothing. **A write's collection through an index is a use of it**
(DU, `index.md` §9a): counted by the dispatcher where the statement first
collects and writes from what it read - not at a resume, and not where the
collection was past its bound and the walk answered. A union's (IX18) is a use
of each branch's index, a row two branches name being the first's.

**A run is folded when it completes.** A stopped run (a `LIMIT`) folds the
prefix it ran; an `ANALYZE` runs its statement, and that run is a use like
any other; a statement refused before or during its run folds nothing of
it. Each relation walk of a query-layer statement is a run of its own, so
a layer statement refused after a walk finished has folded that walk.

**What is not a step is not counted.** A unique index's check descents and
a foreign key's are not a step: `unique` is what says such an index is in
use. A write's maintenance of an index is no use, and the dispatcher's walk
of an `UPDATE`'s or a `DELETE`'s `WHERE` reads none; a write's own read
through the query layer - `INSERT ... SELECT`'s source - is a run and is
counted. The chain a write's `WHERE` subquery runs can be served by an
index, and its counters are dropped where it runs, so that use is counted
nowhere. `REINDEX` builds under a new oid, so a rebuilt index starts at 0.

**The instance owns the store**, unlike §6's others: a restart, a restore
and a second instance in one process each start empty with no reset. One
part per core (`stats/oid_parts.hpp`, §6.2's shape), the core a statement
ran on its only writer. **No latch** (§6): a core's first sight of an
index claims its row - a part's first sight of any index is the one
allocation; the counts are single-writer relaxed words that are never
moved or released, so the core keeps the pointer to an index's counts (its
dispatcher's eight-slot cache, by oid) and a repeated read adds through it
with no lookup and no allocation. A reader reads the words as they stand,
so a row's columns may differ by a run in flight. Bounded at
4096 indexes a core, dropped ones included; past it a new index's counts
are dropped and `index_stats_dropped` (`sys.meta`) says so. **Nothing reads
a count**: no advisor, no automatic drop (DF-R3).

### 6.2c Space (`stats/plan_stats.hpp`, `stats/leaf_stats.hpp`)

**`est_delete_marked`** on `sys.relation_stats`: an estimate of the
relation's delete-marked rows - rows a `DELETE` marked that the engine has
not retired yet, which still take their room. It is the join planner's steward's
sample (`plan-stats.md` §4): the delete-marked slots of the leaves it read
for the relation's prior, scaled as it scales their live slots, exact for a
tree of one leaf. **As old as the relation's last seed that read a leaf**:
the steward comes back to a relation no sooner than 10 s after its last
seed, and later the more relations it keeps - it spends 16 page reads a
1 s step, a relation of height 2 costing about six - and **NULL for a
relation it has not sampled a leaf of**: it seeds a relation a searched
join block named, or one whose prior a clean shutdown carried, and no
other. Undecided
versions count as they lie, as PS1's do. **It is not a planner fact**
(DF-R8): it is kept beside the prior in a table this view alone reads, it
is in no snapshot, and it moves no `generation`.

**`leaf_divisions` and `leaf_compactions`** on `sys.relation_stats`, and
**`leaf_divisions`** on `sys.indexes`: how often the tree's leaves divided,
and how often a clustered leaf was compacted in place, since the process
started. Counted where the act is done, by the oid that owns the tree's
pages. **A division moves rows**: a full leaf whose new key sorts inside it
gives half its rows to a new leaf. **An append is not one**: a clustered
tree grown by a fresh leaf to the right of a full one, nothing moved - what
a rising key produces - is counted nowhere, so a relation loaded in key
order reads 0 however many leaves it has. An index leaf has no append
shape, so every split of one is a division, a build's and a rebuild's
included. A compaction is the rebuild in place of a full clustered leaf
over slots a rollback or a retire emptied, taken in place of a division
(`heap-and-tuple.md` §5); an index leaf is never compacted - `PURGE
INDEX` takes entries out of one in place (`index.md` §2.2) - and
`sys.indexes` has no such column. A mount's replay
counts nothing. The store is the process's, as §6's are but §6.2b's -
the storage layer has no instance to ask - bounded at 8192 trees a core,
relations and indexes together; past it a new tree's counts are dropped and
`leaf_stats_dropped` (`sys.meta`) says so. A tree's first division on a
core allocates its count, under the divided leaf's hold; a failed
allocation drops the count, never the split.

### 6.2d `sys.access_stats` (`stats/access_stats.hpp`)

`rel_oid`, `namespace`, `rel_name`, `kind`, `columns`, `column_mask`,
`uses`, `last_seen`, `rows_examined`, `rows_matched`: one row per access
shape `(kind, rel_oid, column_mask)` for the instance, every core's part
merged - `uses` summed and saturating, `last_seen` the latest, on the
instance's monotonic clock in ns. **`rows_examined` and `rows_matched`**
(FE-S1, KG-230) are the shape's step's `exec::StepStats` pair summed over
its executions, saturating - the rows the step filtered and those that
passed its residual, the selectivity `ANALYZE` prints as `sel=` - for a
native `SELECT`'s chain, sub-chains and hoisted steps included, by the
step's `step_id`; nothing else records a shape. What a shape is and what counts is `heap-and-tuple.md` §7's. **Rows
in key order** (DA-Q2 (a)): `rel_oid`, then the kind's name, then
`column_mask`. A catalog relation at page 11 until DA, whose dead
bootstrap left at superblock 38 (oid 130 retired, page 11 reserved and
unused); memory-resident since DA, like every view of this section, and
the instance's
(`Expeditor`'s, handed to every core; DA-R6), so a restart, a restore and
a second instance in one process each start empty.

**A part is a flat table of 56-byte slots, at most half of them live**
(DA-Q8 (a), DA-Q11 (a)), allocated whole at its core's first record and
never grown, **and takes no latch** (§6; DL-S2): a slot's state is one
atomic word, a record claims or adds, and a column change's forget marks a
slot dead where it stands and waits for nothing - the slot is free again,
for its own shape from zero or for a new one, and no tombstone counts
against the bound. A reader leaves out a slot that changed hands under its
copy; its bytes are the boot key `access_stats_bytes_per_core`
(DA-Q12 (a): `[112, 256 MiB]`, default 458,752, 4,096 shapes a core;
40-byte slots, `[80, ...]` and 327,680 before FE-S1 added the two counts -
a configured value below 112 is refused at boot since). A new
shape past a part's bound, or every record of a part whose table could not
be allocated, is dropped and counted: `sys.meta`'s `access_stats_dropped`,
beside `access_stats_shapes_per_core`. `access_statistics = off` records
nothing and allocates nothing. Measured at DA-S0 against the page it
replaced: the page-11 write cost 11.6 % of a point `SELECT`'s throughput
at `cores = 8`, outside the measurement's spread, and +0.60 us of server
CPU at `cores = 1`, inside it
(`bench/v3.4.14/results-da-s0-premise-v3.4.14-30-g673f025d.md`).

### 6.3 `sys.lock_waits` (`stats/lock_wait_log.hpp`)

One row per lock wait that parked, written when it ends: `seq`, `core`,
`started`, `waited_us`, `unit`, `mode`, `rel_oid`, `key`, `waiter_trx`,
`holder_trx`, `outcome` (`granted`, `deadlock`, `fault_net`,
`cancelled`, and `timeout`, an advisory wait's own bound reached, `txn.md` §5a)
and `advisory_class`.
**An `advisory` row has no relation**: `rel_oid` is NULL, `advisory_class` its
class (NULL for every other unit) and `key` its id, both `int64`; it is
counted into no relation's lock columns (§6.2a).
`unit`, `rel_oid` and `key` name the unit that refused, where
the wait is registered; `mode` is what was asked - since AY-S2 they can be
two units. `unit` is one of `relation`, `range`, `tuple`, `index key`
(the slice unit left at CP-S2a), `advisory`; `mode` one of `IS`, `IX`, `S`, `U`, `X`
(`U` since CP-S2b: an `UPDATE`'s version claim, and a parent `DELETE`'s
wait on a child row's writer, whose probe asks `U`, `txn.md` §5). `granted` is a flipped slot, not a grant, so a re-run that parks
again is a second row. A waiter refused at the edge for closing a cycle is
a `deadlock` row with `waited_us` 0. A path that polls a holder with no slot
behind it is no wait here (`known-gaps.md`, Locks). A ring of 4096 per
core; `lock_waits_recorded`, `_overwritten`, `_dropped`.

### 6.3a `sys.advisory_locks` (`txn::LockTable::AdvisoryHolds`)

The advisory keys held as the view is read (`txn.md` §5a): `class` and `id`
(`int64`), `mode` (`S`, `X`), `holder_trx`, and `waiters`, the statements
registered on the key. A transaction that took a key `SHARED` and then
`EXCLUSIVE` is two rows. Read from the lock table a partition at a time under its
latch, so two rows can be of two instants; no core, which the table does not keep
for a holder.

### 6.4 `sys.checkpoints` (`stats/checkpoint_log.hpp`)

One row per checkpoint run, a projection of BI's `CheckpointRunReport`
handed over by `Checkpointer::EndRun`; the checkpointer writes nothing else
(BI-S2's rule: no catalog page). `seq`, `core`, `started` (the wall instant
at the end less the run's length on the injected clock), `duration_us`,
`steps`, `pages_flushed`, `dirty_at_start`, `log_wait_us`, `data_wait_us`,
`resumed`, `outcome` (`completed`, `failed`), and four columns that are
**the instance's log over the run's length, not the run's own waits**:
`log_syncs_beside_data` and `log_sync_beside_data_us` (the log syncs whose
device call began beside a data-file sync, and their time: §6.6a's
`device_sync_beside_data` at the run's end less at its begin) and `commits`
and `commit_sync_us` (the commits booked on every core and their
`w3_sync_wait + w4_sync`, the same difference of §6.6a's rows). Each is read
with no latch at the run's two ends, so a commit that resumes across an end
is in one run or none. `pace_wait_us`, last, is the part of `duration_us`
the run parked for its pace (`wal.md` §8 item 2): it waited on nothing
there. A `resumed` run took up a
failed run's snapshot and took none of its own (`dirty_at_start` 0); it can
itself fail, which is why `resumed` is a column and not an outcome. The
waits are a task run's park times plus a synchronous call's time inside the
phases that wait on the log (the gates, the end record) and on the data
file's sync (a step's, the publish's); a log gate inside the publish's
writeback and a claim wait are inside the phases that hold them and in
neither column. An abandoned task writes no row. The runs before a crash
are gone with the process; the mount's recovery block stays in `sys.meta`.
A ring of 1024 per core; `checkpoints_recorded`, `_overwritten`,
`_dropped`. **A period not taken is no row** (`wal.md` §11, WAL-AG-001):
`sys.meta`'s `checkpoints` section counts them, `checkpoints_idle_skipped`
over the process, beside `checkpoint_log_since_mark`, the log appended since
the oldest core's last cadence publish; both are printed only where the
instance's gate is wired, and read 0 with `checkpoint_skip_log_percent = 0`.
Beside them (`wal.md` §11, WAL-AH-001): `checkpoint_log_since_newest_mark`,
the log appended since the newest cadence publish of any core, which the
volume ask reads; `checkpoint_wal_bytes`, the threshold a run is asked for
at (`checkpoint_wal_percent` of `max_wal_size_mb`; 0 with no cadence); and
`checkpoints_by_volume`, the runs entered on a volume ask over the process.

### 6.4a `sys.volume_census` (`server/volume_census.hpp`)

The mount's volume census, where the boot key `volume_census_at_mount`
asked for one (default `off`; DV-S1,
`instructions/v3.5.0/workorder-dv-unreachable-page-reclaim.md`). The census
marks every page a root the catalog names reaches - each catalog chain and
its var-heap chain, every live relation and every pending tombstone by the
reclaim's own walk (`PageReclaimer::ReachFrom`), each assertion's Bound
Cabin chain, each pattern row's Waystone directory, the run's undo pages -
and then counts every allocated id above the fixed range and outside the
maps that nothing marked. **The first row is the census itself** -
`page_class` `allocated`, `owner_oid` NULL, `pages` the volume's allocated
pages - then one row per `page_class` (a page type's name, or
`waystone_dir` for a headerless page, `unreadable`, `unformatted`) and
`owner_oid`, with `pages` and `complete`.

- **`complete = 0` says the count proves nothing**: a root did not walk
  whole - an unreadable page, a link to a page of another class, a page
  reached twice - and the mount's log line names the first reason.
- **It is the mount's count and is never taken again at a read**: a mark is
  whole only with no writer, which holds after recovery and the renewal and
  before any listener, where the mount takes it. No rows where the key is
  off or the census could not name its roots (logged `WARN [census] not
  taken: ...`; the mount still opens); the one `allocated` row where
  nothing is unreached.
- **A page a queued reclaim job owes reads reached**, through the root
  that names it: a tombstone's from the catalog (`PendingReclaims`), and a
  crash loser's `CREATE TABLE` this mount's undo handed to the reclaim
  (`drop-table.md` DT1) from the reclaim's own queue
  (`PageReclaimer::UndoneCreates`), since no row names it. No job has run a
  step when the mount counts. A job a crash cut after its first frees walks
  short of what it once reached, and the mark then reads not whole.
- **A previous run's undo page is counted apart**, on the log line only: a
  tuple's `undo_ptr` may still name it, so no root list proves it
  unreachable (`txn.md` §4.1).
- **Nothing is freed by it**, and nothing reads it but a `SELECT`.
- The mount logs `INFO [census] <n> page(s) allocated, <n> reached, <n>
  reached by no root (<class> owner <oid>: <n>, ...), <n> previous-run undo
  page(s); the mark is whole`, the parenthesis only where a page is
  unreached; a mark that is not whole ends `; the mark is not whole, so the
  count proves nothing: <the first refusal>` (`DescribeVolumeCensus`).
- **Cost**: one read of every allocated page the roots reach, one of every
  unmarked page, and one `sys.tables` scan per relation, on core 0 before
  the listener binds. At `v3.4.17-182-g82235ad2c`, Release, warm page
  cache, one relation holding nearly all of the volume: +179 ms at 0.25 GiB allocated,
  +660 ms at 1 GiB, +1,878 ms at 4 GiB, about 0.5 to 0.7 s a GiB, over a
  mount of 64 ms to 123 ms without it (medians 75.4 ms to 117.7 ms)
  (`bench/v3.5.0/results-dv-close-v3.4.17-182-g82235ad2c.md`). A cold cache
  and a volume of many relations were not measured.

### 6.5 `sys.wait_event_names` (`stats/wait_event.hpp`)

The wait-event registry, one row per event (CJ's WE01,
`instructions/v3.4.0/workorder-cj-wait-events-ash.md`): `event_id`, `name`
(`class.event`, the only public contract), `class`, `kind` (`timed`,
`counter`), `in_db_time` (0 for `idle.*` alone) and `p1`-`p3`, what the
event's parameters mean, NULL where it has none. `event_id` is the table
index, internal and not stable across versions; 0 is the reserved
`cpu.on_cpu`. A compile-time table: no ring, no counters, nothing to
overflow. An engine-state view, reading no session view.

### 6.6 Wait statistics (`sched/wait_state.hpp`)

Cumulative, always on, memory only (CJ's WE05, WD4, `docs/spec/wait-events.md`
names every event). A core's counters have one writer, that core, and are
relaxed atomics any core reads without a latch, so a row is a moment's view:
two columns of one row may differ by a wait in flight.

- `wait_stats`: `core`, `event`, `class`, `count`, `total_us`, `max_us`. The
  `cpu.on_cpu` row is the core's ON_CPU time (count 0). `core` is NULL on the
  total rows (the sum over cores, `max_us` the largest). A synchronous read's
  time is the core's stall, not one task's (CJ-Q8).
- `wait_histogram`: `core`, `event`, `bucket`, `lo_us`, `count`; bucket k holds
  waits of [2^k, 2^(k+1)) microseconds, 32 buckets, bucket 0 everything under
  2 us.
- `session_waits`: `session_id`, `event`, `count`, `total_us`; a session's
  `cpu.on_cpu` row is its ON_CPU time and its RUNNABLE time is `sched.run_queue`.
  A session's rows leave with it; a background task is no session. **The
  sessions are listed with no latch** (§6; DL-S2): a session's words live in
  a slot that is never moved or freed, taken at its first statement and
  given back at its end by a compare-exchange, and both views walk the
  slots and read each as it stands - a slot that changed hands under the
  read is left out, and past 1,048,576 sessions at once a session is
  counted and not listed.
- `session_state`: `session_id`, `state`, `event`, `p1`-`p3`, `elapsed_us`,
  `txn_age_us`, `view_age_us`. A
  session between statements shows IDLE on `idle.client`. `session_id` is the
  engine's private counter, not the KWP handshake id. **The two ages are what
  the session holds open** (DF-Q8 (a)), which is how the session holding the
  read horizon (§7) is found: `txn_age_us` is the time since its explicit
  transaction's `BEGIN`, of either access mode, and `view_age_us` the time
  since the read view it holds was minted - its transaction's, which under
  READ COMMITTED is re-minted at each statement and under REPEATABLE READ is
  `BEGIN`'s, or its running autocommit statement's. Each is counted from the
  head of the statement that did it, on the answering core's clock; each is
  NULL with nothing held, and on an instance with no clock. An online index
  build's view is re-minted at every slice and its age follows.

**DB time** (I3) is ON_CPU + `sched.run_queue` + every timed event outside
`idle.*`; `ANALYZE` prints a statement's as `DB time 4.21 ms = CPU 1.02 +
commit.wal_flush 2.95 + ...` when the statement runs inside a task of its own
session (the sum of the parts as printed, each rounded to 10 us). A cross-core
step has no site today (every statement runs on its session's core, AT-S9), so
no cross-core line prints.

### 6.6a A parked commit's wait by span (`stats/commit_span.hpp`, `wal/commit_span_log.hpp`)

What `commit.wal_flush` was spent on, for the commits that parked in the
dispatcher (`docs/spec/wait-events.md`, `commit.wal_flush`, names the five
spans and what each holds). Cumulative, always on, memory only, read with
no latch as §6.6's views are; emptied by a restart.

- `commit_wait_spans`: `core`, `span`, `count`, `total_us`, `max_us`. For
  each core, in this order: the five spans `w1_drain`, `w2_flush`,
  `w3_sync_wait`, `w4_sync`, `w5_resume` - each a count of commits, their
  summed time and the longest - then `flush_write` (the device write that
  carried the record, the part of it inside the wait and so a part of
  `w2_flush`; no row for a record already written at the park), and five
  counts: `commits` (parked commits whose
  spans were booked), `unattributed` (parked commits with no span booked,
  `total_us` their whole waits), `written_before_drain` (commits whose
  record a flush other than their core's drain began to write first),
  `roll_overlapped` (commits whose wait a segment roll ended inside or was
  running at the resume of, `total_us` their whole waits, counted whether
  or not their spans were) and `releasing_syncs` (device syncs that
  released at least one of the core's commits, so `commits` over it is the
  core's commits a releasing sync); then five counts more,
  `syncs_waited_1`, `syncs_waited_2`, `syncs_waited_3`, `syncs_waited_4`
  and `syncs_waited_5_or_more`: the booked commits that were not durable
  at their park, by how many device syncs ended from the park to their
  durable point, the covering one included - a 2 is a commit for which one
  sync ended inside the wait without covering it, whether or not that sync
  was running at the park, and a 1 also holds a commit whose covering sync
  was noted before its park and published after; then two rows that are
  **parts of `w3_sync_wait` and `w4_sync`, never added to the five spans**:
  `w4_beside_data`, a commit's `w4_sync` booked a second time where the
  log sync that covered it began beside a data-file sync
  (`device_sync_beside_data`'s test, below), and `w3_beside_data`, its
  `w3_sync_wait` booked a second time where the log sync served just before
  the covering one began beside a data-file sync, was called before the
  covering one and ended inside or after that span - the sync the commit
  waited out. A sync two or more before the covering one is not looked at,
  and one the ring has written over costs the commit that row. A count row's `max_us`, and its
  `total_us` where it has no time, read 0. `core` is NULL on a total row
  for each (the sum over cores, `max_us` the largest). **The five span rows
  of a core sum to the park-to-resume time of its `commits`**, which is
  `commit.wal_flush`'s time for the same waits plus the instants between
  the stamps and the wait's scope.
- **Two rows more are the instance's alone, under a NULL core**:
  `device_write` and `device_sync`, every device write of the log's bytes
  and every device sync of the log once, whoever waited on it - a roll's
  and an inline sync's included. A sync's time here is from the syncing
  thread's call to its return, the sync gate's wait included; the device's
  own time is `sys.meta`'s `wal_sync_tail_us` and `wal_sync_rest_us` over
  `wal_sync_calls` (§7).
- **Two more, the data file's syncs on the log's clock**, under a NULL
  core: `data_sync`, every sync of the data file a served instance's data
  syncer made - an `fsync` or a checkpoint step's backlog `fdatasync` -
  failed or not, from its call to its return (a writeback start - an
  eviction drain's, or a step's under `checkpoint_backlog = writeback` - is
  no sync and is not a row here, and the writes it starts are seen by no row
  below); and
  `device_sync_beside_data`, the log's device syncs whose device call began
  while a data-file sync was in flight or within 16.384 ms after one
  ended - a part of `device_sync`, never beside it. The log sync asks as
  its device call begins, with two loads and no wait; a data-file sync
  that begins after the question is not seen. An instance whose data
  syncer was given no log (the simulator's, a tool's) reads 0 in both.
- `commit_wait_span_histogram`: `core`, `span`, `bucket`, `lo_us`, `count`,
  `bytes`, in `wait_histogram`'s buckets, one row per core, span and
  non-empty bucket for the five spans, `flush_write`, `w3_beside_data` and
  `w4_beside_data`, and under a NULL
  core for `device_write`, `device_sync`, `device_sync_beside_data` and
  `data_sync`. `bytes` is NULL but on three rows. On `data_sync` it is the
  data file's bytes the store wrote to the device since the sync before
  began, those a writeback start had already sent among them - at most what
  the bucket's syncs had to push; a page written while a sync
  is in its device call is the next sync's. On `device_write` and `device_sync`
  rows it is the log's bytes the bucket's events carried: how far
  each event's LSN stood above the highest one noted before it - what a
  write wrote (a new segment's header with it, across a roll), what a sync
  newly covered (0 for a sync that published nothing new). Each of the two
  rows' first event since the mount carries none.

**Where a reading is loose.** A row is a moment's view of words one core
writes. The events a commit is cut at are kept for the last 16,384 device
writes and 16,384 device syncs: a commit that waited across more than that
is `unattributed`, and so is one whose wait ended on the log's stop or
that its core drained more than 256 times under. No two threads note a
device event at once - the log's writes are one at a time and a sync is
noted inside the sync gate - and `sys.meta`'s `wal_span_notes_dropped`
counts a note that met another all the same; it reads 0. A sync that
ended before a commit parked and published its durable point after, with
two more syncs noted between, is not found: that commit is cut at a
later sync that covers it, its time after `w2_flush` then misplaced among
the last three spans, or is `unattributed`. `w4_sync` is weighted by commit and
`device_sync` by sync, so the two means differ wherever syncs release
unequal numbers of commits. The stamps are read on the process's steady
clock, the wait events on the core's.

### 6.6b The run queue's wait by cause, and a poll's length (`sched/wait_state.hpp`'s `RunQueueTotals`)

What `sched.run_queue` was, cut at its cause, and two figures beside it
(FZ-S1, `instructions/v3.6.0/workorder-fz-run-queue-wait.md`;
`docs/spec/wait-events.md`, `sched.run_queue`). Cumulative, always on,
memory only, read with no latch as §6.6's views are; emptied by a restart.
Booked on the core for every task, a background task's as well, as the
event's core row is.

- `run_queue_waits`: `core`, `part`, `count`, `total_us`, `max_us`. For
  each core, in this order: `submitted` (a task's submission to its first
  poll), `yielded` (a yield to the poll that resumes it) - **the two sum to
  the core's `sched.run_queue` row** - then `resumed`: a task parked inside
  a wait event's scope, from the start of the scheduler round that resumes
  it to its resume. `resumed` is not in `sched.run_queue`: it is a part of
  the time of the event the task parked on (`commit.wal_flush`, a lock
  wait), booked beside that event and never taken out of its total. It is
  measured from the round's start, not the wake, so it bounds the
  wake-to-resume neither way: a wake before the round began is short by its
  wait for the round, which is in no row, and a wake by an earlier poll of
  the same round is over by the polls ahead of that wake (a commit's whole
  is `commit_wait_spans`' `w5_resume`). A yield inside
  a wait event's scope ends as a `resumed` too. Then `poll.foreground`,
  `poll.maintenance` and `poll.system`: every poll of the group, its
  length, a parked task's re-poll that finds its predicate still false
  included. `core` is NULL on a total row for each (the sum over cores,
  `max_us` the largest).
- `run_queue_histogram`: `core`, `part`, `bucket`, `lo_us`, `count`, in
  `wait_histogram`'s buckets, one row per core, part and non-empty bucket.

While a task waits in the queue its `sched.run_queue` parameters are set
(`sys.ash` reads them): p1 the scheduling group's index, p2 the tasks queued
ahead of it in that group when it was queued, parked ones included.
`sys.meta`'s `sched` section carries the session's core's three parts as
`sched_rq_<part>_count` and `sched_rq_<part>_us`.

**What no row holds.** A statement's clock starts when its connection's
read builds its task, so the time its bytes sat in the socket before the
reactor read them is in no row; the client's latency less the server's
booked time is the only reading of it.

### 6.7 `sys.ash` (`sched/ash_sampler.hpp`, `stats/ash_ring.hpp`)

The active-session history (CJ's WE06-WE09). Each core's reactor samples its
own tasks once per `ash_interval_ms` (default 1000) on a drift-free grid: a
task that is not IDLE, background tasks included (`session_kind` =
`background`). A long step yields one batch at the real time with `late` = 1
(more than a tenth of an interval after its due time), nothing interpolated.
The sampler runs between polls, so `state` is never ON_CPU: CPU time reads as
RUNNABLE (CJ-Q12); `sys.wait_stats` carries the exact figure.

Columns: `sample_ts_us` (the instance's monotonic clock, not wall time), `core`,
`session_id`, `session_kind`, `state`, `event`, `class`, `sched_group`, `late`,
`arg_hash_valid` (1: `p1` is the statement's argument hash), `fingerprint` (the
statement's `fetch_id`, 0 before a statement names one and for a kind that
carries none - a `SELECT`, an `INSERT`, an `UPDATE` and a `DELETE` carry one), `p1`-`p3`,
`wait_elapsed_us`. The 64-byte record also holds `step_id`, `origin_session`
and `trx_id`, which nothing fills yet and the view does not show.
**`fingerprint` names a text, not a binding**: a sample joined to
`sys.statement_stats` by it meets every binding's row of that text (§6.1),
and nothing in the engine makes that join.

A view read copies each core's ring under that ring's own latch - the raw
records, into room made before the hold, decoded after it - so a query
during sampling sees whole records, and merges by time (ties by core, then
ring order). **The sampler takes the latch by the try form** (§6): a
sample that meets a view's copy is not taken and is counted (`sys.meta`'s
`ash_busy`), because the sampler runs on its core's reactor and a wait of
its would stop the core's statements. The ring is memory only, a fixed `ash_ring_bytes_per_core`
(default 4 MiB, 1-64 MiB, restart-only) overwritten oldest-first; a restart
begins empty. Filters are `WHERE` on the columns above.

**Settings** (`kds.conf` keys, runtime change by `SET ASH`, admin): `ash_enabled`
(on), `ash_interval_ms` (1000, 100-10000), `ash_capture_arg_hash` (off),
`ash_ring_bytes_per_core`. Off keeps the ring; on continues it. The settings are
process-wide, so two instances in one process share them.

## 7. `sys.meta`

**Tall** (BO-Q4): `(section, field, value)`, every value text, so a field
added or removed needs no schema change. The fields are the session's
core's, as `SHOW META`'s always were; the instance-wide ones read the same
on every core - among them the contention census, the four statistics
stores' counts, the backup and archive blocks, the log's durable and append
positions and roll totals, and the `load` block, which carries every
core's load. A field whose writer emits no
`=` is refused `Corruption`, never shown without a value. The field list
lives with the code that writes each section (`CommandDispatcher::MetaSections`).

**The `waystone` section** (CF-S1b, CF-S1c) carries `waystone_recording`
and `waystone_replay`, the instance's boot ceilings under their keys' own
names (`on`/`off`), and `waystone_opted`, the instance's opted count (one
load, `waystone-concpets.md` §4b). Nothing records until an operator opts
a shape in, so a config reading `waystone_recording = on` means less than it
did, and this section, the boot log line and `WAYSTONE ON`'s reply say so.

**The `join_order` section** (CX-S0, `parser-v2.md` I12) carries
`join_order`, the instance's value in force (`planned`, `fixed` or
`written` - the boot key's, or the last `SET JOIN_ORDER`'s), and the
instance's captured-plan table, the same on every core: `captured_plans`,
the shapes it holds; `captured_served`, the compiles that found a captured
order; and the planned blocks that ran without one, by reason -
`capture_deferred` (searched, not captured: a relation had no published
prior, or a DDL was open), `capture_unkeyed` (no key fits the block),
`capture_over_ceiling` (the table's ceiling) and `capture_declined` (the
captured order did not compile for the statement, or adds a sort its
`LIMIT` does not bound), the last three having run their written order.
`captured_served` counts a declined compile too: it found an order. Then `sys.plans`' side (CX-S1a): `captured_pending`, the captures waiting for the persisting task; `captured_persisted`, the rows it wrote in this run; `captured_loaded`, the captures this mount installed from the relation. And the administrator's plans (CX-S1b): `admin_plans`, the plans the instance's table holds - every one whose relations exist; `admin_plans_enabled`, how many of them are served; `plan_served`, the compiles that found an enabled plan; `plan_declined`, the variants declined for a statement, which ran its written order; `holder_plans`, how many of `admin_plans` are a holder's (FR-S2).

**The `column_statistics` section** (PLAN-AE-002, `plan-stats.md` §10) is the
instance's, the same on every core: `statistics_update`, the setting in force;
`gathers_requested`, `gathers_requested_by_engine` and `gathers_published`;
`gather_steps`, with their time (`gather_step_us`) and the longest
(`gather_step_us_max`); `gather_leaves`, the leaves copied; `gather_warm_reads`,
the page reads handed to the disk queue; `gather_looks`, the looks at whether the
instance was quiet, and `gather_gave_way_<what>`, those that found it busy, by
what they found first (`statements`, `share`, `stale`, `reads`, `log`,
`checkpoint`, `pool`); and `column_statistics_bytes`, what the store holds, every version counted.

**The `owed_values` section** (VHEAP-AA-001-S2, `heap-and-tuple.md` §3.4a)
is the instance's, the same from every core: the superseded spilled values
since the instance started, each as a count (`owed_values_<name>`) and as
their bytes (`owed_bytes_<name>`). `noted`, taken in from commits;
`pending`, held now; `released`; `refused`, whose release failed;
`forgotten`, whose relation was dropped. `noted` is the sum of the other
four. A value whose slot the next value took (§3.4d there) counts as
`released`, and one on offer as `pending`. `dropped`, beside them, is what a full queue did not take: those and
the refused stay allocated until `DROP TABLE`.

**The `varheap_reuse` section** (VHEAP-AA-001-S3, `heap-and-tuple.md` §3.4b)
is the instance's too: var-heap pages, each as `varheap_pages_<name>`. Since
the instance started: `noted`, found emptied, by a release or by the walk after
a mount; `set_back`, offered to appends, made empty first where a slot was
left; `dropped`, past the table's 2^20; `lost`, whose look or
set-back failed. Now: `pending`, noted or waiting out their grace; `listed`,
offered to appends and not yet found full. And the released slots (-S5,
§3.4c there), each as `varheap_slots_<name>`. Since the instance started:
`noted`, by a release; `filled` again; `dropped`, given up at the
table's 2^20; `refused`, taken by an append that then could not read its page or
found the slot not as noted: normally 0; `handed`, superseded values written over by the next
value with no release (-S6, §3.4d there), among `filled`. Now: `pending`, noted or waiting out their grace; `offered`. A slot
whose page emptied first leaves the list and is counted with the page.
With the boot key `varheap_reuse` off both sections read 0.

**The `index_purge` section** (DW, `index.md` §2.3) exists only on the
dispatcher that runs the unasked index purge - core 0's, where
`index_purge_driver` is on - so a session on another core, or any session
with the key off, reads none. It carries `index_purge_passes`, the
relations whose pass ended, however it ended; `index_purge_queued`, the
relations waiting for one, the running pass's not among them (so a lone
relation reads 0 here but in the 50 ms between the offer that queues it
and the step that starts its pass); and the passes' totals from the process's
start: `index_purge_entries_read`, `index_purge_entries_removed` and
`index_purge_rows_skipped`, the rows whose unit a writer held.

**The `disk_queue` section** (IO-AA-001-S3, R4) names the disk seam's
backend in force, chosen once at `Start` (`sched.md` §2): `disk_queue`,
`thread`, `ring` or `sim`; then the instance's counts since `Start`:
`disk_queue_submitted`, requests handed on rather than completed at the ask;
`disk_queue_completed`, those of them read; `disk_queue_full`, requests B-ring
made at the ask because the asking core's slots were all in flight;
`disk_queue_submit_failures`, submissions the kernel refused, whose reads the
asking core's reactor made itself (the first is logged at `warn`). Absent
where the dispatcher holds no queue (a tool, a mount). Under a window
(`page.md` §12.1; on by default) two more follow, absent while it is off: `read_ahead_pages`, its
width, and `read_ahead_asked`, the pages asked for since the mount - of the
kernel, not of the disk queue.

**The `warm` section** (IO-AE-001) is the instance's `WARM`s: `warm_keys_per_second`,
the rate in force (0, the default, is off), then the counters `page.md` §12.3 lists,
since `Start`. `disk_queue_submitted` counts the reads asked for a warm too, and
`warm_reads_asked` is its part of them.

**The `commit_wait` section** (GC-S1, §6.6a) carries this core's row of
`sys.commit_wait_spans`: `cwf_commits`; for each of the five spans and for
`flush_write`, `cwf_<span>_n`, `cwf_<span>_us` and `cwf_<span>_max_us`;
then `cwf_unattributed`, `cwf_unattributed_us`, `cwf_written_before_drain`,
`cwf_roll_overlapped`, `cwf_roll_overlapped_us` and `cwf_releasing_syncs`.
Empty on a dispatcher whose thread is bound to no core. Beside it, in the
log's own fields: `wal_sync_tail_us` and `wal_sync_rest_us` (core 0's, with
`wal_sync_calls`: the device's time in the tail segment's `fdatasync` and
in the others'), `wal_span_notes_dropped` (the instance's, the same on
every core), and two `contention` tallies, summed over the instance as
every `contention_*` field is - `wal_flush_wait_outs` and
`wal_flush_wait_out_us`, the times a flush found another thread's write in
flight and how long it waited it out - with each core's share in the
`load` section (`load_c<k>_wal_flush_wait_outs`,
`load_c<k>_wal_flush_wait_out_us`, absent when 0).

**The `txn` section** (CS-Q8 (a), `txn.md` §1) carries this core's
`read_only_begins`, the `BEGIN ... READ ONLY` transactions it opened, and
`read_only_write_refusals`, the statements it refused
`READ_ONLY_TRANSACTION` inside one (at the head or at `BeginWrite`'s second
line). Both are per core, count from the process's start, and are absent
on a dispatcher with no transaction manager. No wait event goes with them:
a read-only transaction adds no wait.

**How this core's read-write transactions ended** (DF-Q13 (a),
`stats/txn_stats.hpp`), six counts from the process's start, each counted
where its cause is known, so the six partition the transactions the core
decided:

- `commits`: a commit published - autocommit and explicit alike, a parked
  `strict` commit once its record is durable. Not a second name for the
  log's commit counts: those count records appended, by rung, and keep a
  staged `strict` commit a failed sync then aborts.
- `rollbacks`: the client's `ROLLBACK`, and a load stream's own abort. A
  `ROLLBACK` that ends nothing - after the lifetime sweep has already rolled
  the transaction back - is not counted.
- `ceiling_rollbacks`: the listener's sweep at `txn_lifetime_ceiling_ms`.
- `close_rollbacks`: a connection that went away with a transaction open,
  and a load listener detaching with a load in progress.
- `aborts`: the engine rolled the transaction back because a statement or a
  commit failed - an autocommit statement's, an autocommit or explicit
  `COMMIT`'s, a parked `strict` commit's whose sync never came, a load
  stream's failed chunk or a frame not legal inside it. A failed statement
  inside an explicit transaction decides nothing and counts nothing: the
  rollback that follows does.
- `wait_aborts`: an autocommit write gave its transaction up before it had
  written a row - to wait for a row's writer or a relation's lock, or to run
  again after a stale descent (`txn.md` §5) - counted when it is given up,
  whether the statement then runs again or is refused. One client statement
  can make several.

A `READ ONLY` transaction decides nothing and is in none of the six; nor is
the lock-holder transaction a declaration's build takes and always rolls
back, nor a mount's losers (`recovery_rolled_back`).

**The id window and the in-flight table** (FD-S1): `txn_windows`, the id
windows this core's sequence installed (`txn.md` §4.2) - a burn's fresh
window among them, so the windows a spent one asked for are `txn_windows`
less `txn_window_burns`; `txn_window_burns`, the idle burns it made, and
`txn_window_burned_ids`, the ids those burns dropped; `txn_window_remaining`,
the ids left in its window now; `inflight_high_water`, the most transactions
this core's in-flight table has held at once (its cap is 1,024,
`txn.md` §4.1), and `inflight_high_water_max` with `inflight_high_water_core`,
the highest of every core's and the core holding it. Memory only, from
words each core writes for itself; a restart zeroes them.

**The read horizon, the instance's** (DF-Q8 (a)): `read_horizon_lsn`, the
oldest snapshot LSN a live read view holds on any core, which bounds every
purge (`txn.md` §4.1); `read_horizon_core`, the core whose bound that is;
and `read_horizon_age_us`, how long ago the view holding it was minted -
the oldest such view of that core, counted from the head of the statement
that minted it. The three read the same on every core. **The statement
that reads them holds a view of its own while it runs**, so with nothing
older held it reads its own - its core, and an age near 0 - and no `SELECT`
sees the `none` the LSN and the core hold with no view held anywhere. The
age is `none` for a view nobody stamped (an instance with no clock). A KWP
load chunk's view is stamped by a clock read of its own, a chunk being no
staged statement. The three are read without a latch from words
each core publishes for itself, so they are a moment's view: a core in the
middle of minting a view has lowered its bound and not yet published the
stamp. `sys.session_state`'s `view_age_us` names the session (§6.6).

**The `connections` section** (DJ-S1, `protocol.md` §10,
`server/connection_limits.hpp`), the instance's and the same on every core:
`max_connections` and `reserved_admin_connections`, the cap and the reserve
as they apply (`0` and `0` for no limit; the reserve `0` where no gate
stamps a role); `connection_sessions`, the sessions holding a seat now, on
every core together - a session being a default-port connection from the
end of its handshake to its close, so a cancel connection, a connection
still in its handshake, a debug text session and a load session are not in
it; `connection_refusals`, the sessions the cap refused since the process
started; and
`idle_session_closes`, the default port's connections
`idle_session_timeout_s` closed (the debug text port's are closed and not
counted). Read relaxed from three words written where a session is seated,
refused or closed - a count, never a decision - and absent on a dispatcher
with no instance behind it.

## 7a. What a reading is, where it is loose (FE-S4, FE-S5)

Stated at FE-S4 and FE-S5 (`instructions/v3.6.0/workorder-fe-what-the-views-do-not-say.md`);
each is the engine as built.

- **`sys.page_slots` (`SHOW PAGE`)** names a page by its type byte (FE-S4,
  KG-211): `HEAP`, `HEAP_DATA`, `BTREE_LEAF`, `BTREE_INTERNAL`, `UNDO`,
  `VAR_HEAP`, `ANCHOR`, the maps and the rest, `UNKNOWN(<n>)` for a byte no
  type has; slots are read only of a slotted page (heap, heap data, btree
  leaf; `CATALOG` is assigned and unused, a catalog chain's pages being
  `HEAP`), any other being its header row's type and LSN alone. It
  reads any page id a client names, a freed and reused one included, so a
  reused id shows its new owner's bytes (KG-080).
- **`sys.relation_stats`' `inserts` and `updates`**: an `INSERT ... ON
  CONFLICT DO UPDATE`'s updated rows are `updates` (FE-S4, KG-173), while
  its reply's one `rows=` count stays inserted plus updated (CG-Q7 (a)).
- **The read horizon's fields** (§7; KG-222..KG-225): a view's age is its
  minter's statement head, not a clock read at the mint, so it overstates
  by the parse and the catalog revalidation, and a statement resumed after
  a park mints under the head its core staged last; the three fields are
  published in two stores a reader pairs unguarded, so one mid-mint core
  answers its new bound with its old stamp; a reader of them reads its own
  view where nothing older is held; a view the engine holds outside a
  session (a declaration build's lock holder) is in the fields and in no
  `sys.session_state` row, and a session the listener has run no statement
  for has no row.
- **`wait_aborts`** (KG-228) takes a statement whose descent noted a stale
  path and which then failed, having written nothing, for another reason:
  the site tests the note, not the refusal's code.
- **`lock_deadlocks`** (KG-232) counts the deadlocks that write a
  `sys.lock_waits` row; a victim whose slot had flipped and an online
  build's drain write none and are in no column.
- **`sys.indexes`' `last_used`** (KG-233) is a statement's head, not the
  run's instant; a resumed statement stamps the head its core staged last.
- **`est_delete_marked`** (KG-236..KG-240) exists only for a relation the
  join planner's steward seeds (a searched join block named it, or a clean
  shutdown carried its prior), else NULL; it is a sample of at most four
  leaves above height 1 scaled by the prior's leaf count, so clustered
  deletes read 0 or many times their number; a seed that read no leaf
  keeps the estimate before it. `leaf_divisions` counts no append, so says
  nothing of growth (`leaves` does, on a btree); a division is counted under the
  divided leaf's exclusive hold, a core's first division of any tree
  allocating there (unmeasured).
- **`SHOW BUDGET` and the budget columns** read the issue mark (KG-453):
  an embedded key's relation names every row's id, so `next_id` is its
  highest key's id plus one and is read as ids issued.

**Identity and scope** (FE-S5): whose a figure is - a session's, a core's,
the process's or the instance's.

- **A session's `SET PRIORITY` level is in no view** (KG-105): `sys.meta`
  describes the instance and the asking session's core; `SET PRIORITY`'s
  reply names the level, and the partition's numbers (`batch_sessions`,
  `batch_cores`, `load_c<k>_partition_moves_out`) are the instance's.
- **The statistics stores are the process's, not the instance's**
  (KG-215, KG-241): `sys.statement_stats`, `sys.refusal_stats`, the
  transaction counts and `leaf_divisions`/`leaf_compactions` live in
  process-wide parts, so an in-process restart (`sim/`, a test's second
  instance) sees the rows the first wrote; a real restart empties them.
  `sys.access_stats` is the instance's (DA-R6).
- **One writer a core is a premise, not a check** (KG-220, KG-226):
  `sys.refusal_stats` and the transaction counts are a core's words, so two
  threads recording as one core lose counts; `commits` is counted by the
  transaction manager, and a fixture's manager naming no core counts into
  core 0. `sys.refusal_stats`' 64 codes are asserted against the wire
  registry's last entry as it stands.
- **A view's read costs the latched part's writer the records that meet
  its copy** (KG-212): never a wait (DL-S2) - a record tries and is dropped
  and counted in `sys.meta`'s `*_busy`; what that does to the described
  statements' tail is unmeasured. **Two words every core writes on a
  statement's path are unpriced beyond DL's close** (KG-213): the pool's
  hit count and `CapturedPlans::CountServed`, each found inside the floor
  on a contended host.
- **A row's identity** (KG-243, KG-244, KG-249): a `SELECT` the native
  grammar does not parse is `fetch_id = 0`, one row a binding whose
  `shape_text` is the first seen; a statement refused part way through its
  bind is the row of what it had declared by then; `sys.ash`'s
  `fingerprint` is the text's, so a sample joined to `sys.statement_stats`
  by it meets every binding's row.
- **`sys.ash`** (KG-255, KG-260, KG-261, FE-Q3, FE-Q4): the sampler runs
  between polls, so it never shows ON_CPU - `sys.wait_stats`' `cpu.on_cpu`
  is the CPU figure (FE-Q4 (a)); its `session_id` is a private counter,
  not the KWP handshake id; `SET ASH` and the `ash_*` keys are the
  process's, so two instances in one process share one switch;
  `ash_capture_arg_hash` does nothing outside its unit test and nothing
  hashed from a bind value is published (WD11; FE-Q3 (a)).
- **A `sys` view answers no aggregate** (AG12, KG-262): a panel counts
  client-side; `tools/ash_panel.sql` is the data contract.
- **A shape running uncaptured is counted, not listed** (KG-303):
  `sys.meta` counts deferred, unkeyed, over-ceiling and declined blocks for
  the instance, and `ANALYZE` names one statement's reason.
- **`sys.meta`'s `index_purge` section is core 0's** (KG-424): a session
  on another core reads none, and `key_updates` is in no view.

## 8. What is not here

- `sys.sessions` (W2: excluded by the operator).
- Per-relation page counts and spills (BO-Q13). Delete-marked rows and
  leaf divisions, which BO-Q13 also excluded, are §6.2c's (DF-Q9 (a)).
- An exact count of a relation's delete-marked rows: §6.2c's is a sample.
- A cross-core `sys.meta`: every core's fields readable from one session
  needs a field-by-field census of what is readable across cores
  (`known-gaps.md`).
