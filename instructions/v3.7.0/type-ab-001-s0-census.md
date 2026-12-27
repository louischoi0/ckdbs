# TYPE-AB-001-S0 - the census: who reads a decimal's precision, whether the purge run carries a conversion, and what names a column

Stage S0 of `workorder-type-ab-001-a-columns-type-changed.md`, on
`wf-type-ab-001` at `73f616b24` (`v3.7.8-36-g73f616b24`). No engine code was
changed. Tags: `[source-read]` at `73f616b24` with `path:line`; `[measured]`
by the kept probe `bench/v3.7.8/archive/type-ab-001-s0/precision_probe.py`,
its output beside it (a Release build of `73f616b24`, `cores = 2`; answers
only, no timing), or by the older file named; `[design]` CLA's, unbuilt.
`S1`, `R1`, `Q1` are `TYPE-AB-001-S1`, `-R1`, `-Q1`. In `path:line`,
`dispatcher` is `src/server/command_dispatcher.cpp`.

## 0. The answers

| | verdict |
|---|---|
| **H1** a raised precision changes nothing computed | **Refuted.** Every stored value reads the same, and the native compile's comparisons, joins and aggregates do not read `p`. The query layer and the `SET` typer take `(p, s)` as the type: they refuse statements they ran before, and **a quotient has fewer places** `[measured]` (§1) |
| **H2** the purge run carries a converting write | **Holds, with five changes** (§2): the relation's `X` kept for the whole run and not the purge's `IX` a slice; the column placed as a *dropped* one, by a transaction that commits before the first row is written; a read pass before any write; the holder's view minted again each slice; a value read and spilled outside the leaf's hold |
| **H3** a column's place in `SELECT *` is separable from its slot | **Refuted.** `pos` is both (§3). The converted column ends where its slot is: last, or at the clean dropped slot's place it reuses (Q5 (a)'s second arm) |
| **H4** the run's rate bounds the hold | **Holds as a method; the figure is the purge's**: 95,000 to 2,320,000 rows a second, median 284,000, over 34 runs of 400,000 rows at `v3.5.2` `[measured]` (§5). A conversion's own is S4's |
| **H5** a slot column can carry `NOT NULL` | **Holds, with two changes, one `[quiet-wrong]`** (§4) |

H2 is not refuted, so the order goes on (Q0 (a)).

**S1 and S2 visit these first, each a wrong answer with no error**
`[quiet-wrong]`:

1. The head's catalog row in the transaction that also writes rows: a crash
   undoes the row and leaves converted cells in a slot the layout calls
   vacant; a later `ADD COLUMN` reads them as its values (§2.2).
2. A row whose writer some reader does not see, converted in place: that
   reader goes to the older version, whose new cell is NULL (§2.3).
3. `NOT NULL` on a slot column with the encoder unchanged: a NULL is stored
   and no one refuses it (§4).
4. The tail's two catalog rows met by a scan of `sys.columns` between them: a
   parse finds no column of the name, or two, and keeps it (§2.5).
5. A Cabin left on the position the new column takes: it serves the column
   from a set that never saw the converted rows (§2.5).
6. A reply that says "last" for a column that reused a slot (§3).

## 1. H1: every reader of a decimal's `p` `[source-read]`

`p` is the high byte of `SysColumnRow::len` (`include/kds/catalog/rows.hpp:364`).

| reader | reads `p`? | under a raised `p` |
|---|---|---|
| the gate and the literal coercion, `src/exec/row_codec.cpp:437`, `:468`, `:889`, `:946` | yes | admits more; a literal past the old `p` was refused and now compares |
| decode, `row_codec.cpp:782`, `:794`; the wire's value, `src/wire/row_codec.cpp:178`; the load stream, `src/server/kwp_load_server.cpp:71` | scale only | the same |
| `CheckColumnsCompare`, `src/exec/step_compiler.cpp:210` | width and scale only | the same: **the join the order feared refused is not** |
| `SameDescriptor`, `step_compiler.cpp:1024` | yes, `len` whole | **S0 read one of its four uses.** It also gates the correlated index probe, the Cabin probe and the inner build, so a raise of one side made a join walk and put a plan's pinned access out of force: same answer, no message. S1 compares a decimal's scale |
| the index key, `src/exec/index_key.cpp:223`, `:243` | scale only; its width is the type's | an index stands as it is |
| Cabin, assertion and group keys, `MIN`, `MAX`, `SUM`, `AVG` | no: a decimal's `SUM` and `AVG` answer at the type's widest `p` (`src/exec/query_layer.cpp:1037`) | the same |
| `SameType`, `src/exec/set_expr.cpp:78`, under every operator, `COALESCE`, `CASE`, a `SET` | **yes** | a pair of one type before is two types: refused |
| a set operation's columns, `query_layer.cpp:668`; the layer's hash join, `:969` | **yes** | refused; the join is not hashed |
| `DecimalQuotient`, `set_expr.cpp:207` | **the dividend's**; the divisor's scale only | `38 - (p - s + s2)` bounds the places: **fewer digits**. A literal dividend takes the column's type, so `1 / d` moves too |
| `Unify`'s scaled values, `set_expr.cpp:701`, `:728`; `SIGN`, `:846`; `ROUND`, `TRUNC`, `CEIL`, `FLOOR`, `:890` | yes | a wider intermediate type; the same value |
| `ColumnSetDigest`, `schema.hpp:351` | yes, `len` whole | a load begun before is refused its next chunk, and a `PURGE DROPPED COLUMNS` stops between two slices, as for any column DDL |
| a live assertion's copy of its `BY` columns, `include/kds/exec/assertion_check.hpp:148` (**missed by S0, found by S1's cell**) | **yes**, through the literal coercion | a value past the old `p` was refused until the next mount; S1 coerces by the statement's own schema |
| a product's type and the range check, `set_expr.cpp:1236`, `:1385` | yes | an `OutOfRange` becomes a value |
| `sys.columns`, `DESCRIBE`, the wire's `type_mod` | yes | shows the new type |

`[measured]` 17 statements over one set of rows under both precisions: 8 the
same, 9 not.

- Refused after, answered before: `a = b` in the query layer, `a + b`,
  `COALESCE(a, b)`, a `UNION`, `SET b = a`, `SET a = a + b`. Each says so by
  name and byte.
- **Answered both times, differently**: `w / 3` over `decimal(19,2)` raised to
  `(38,2)` is `0.67` where it was `0.666666666666666667`; `1 / d` over
  `(10,6)` raised to `(18,6)` has 20 places where it had 22. `types.md`
  §3.2b's rule, applied to the new type: the manual says it beside the
  statement (S4).
- Admitted after, refused before: `SET a = a * 99999999`.

`[design]` **What C0 refuses for** (R5 read for a change that moves no
position, no name and no byte): a **view** that names the column and a
**template** naming the relation, whose text could stop compiling or answer
fewer digits out of sight. **An index, a Cabin, an assertion and a plan do
not refuse it**: none reads `p`, so none is made wrong and nothing is
rebuilt. S1 proves each by a cell.

**No other pair is C0.** Precisions on two sides of 18 are two widths; a
changed scale changes the value; an integer's width is its cell's; a `date`
and an `int32` are both 4 bytes and do not mean the same.

## 2. H2: the purge run against a converting write `[source-read]`

`PurgeColumnsRun` (dispatcher:22504) and `CleanDroppedCells`
(`src/exec/clean_dropped.cpp:44`).

### 2.1 What carries over

A walk of 16 leaves a slice; a btree resumed by tuple key and a heap by page;
the leaf held exclusive for one row's write; `HEAP_OVERWRITE` at `kNoTxnId`,
the header's writer and undo pointer kept, so no version, no undo, and no
loser for recovery; a redo that writes the row whole. A half-converted cell
is one no decoder reads, as a half-cleaned one is.

### 2.2 The column is placed dropped, and its transaction commits first `[quiet-wrong]`

The order calls the column "hidden". `kColumnHidden` is taken: it is a heap's
tuple key, and storage reads it (`rows.hpp:296`). **`kColumnDropped |
kColumnInSlot` is the state wanted, and it exists**: storage lays the column
out, no surface names it, `EncodeRow` writes it NULL, `RowSpills` releases its
spills, and `PURGE DROPPED COLUMNS` cleans it and frees the slot. So a crash
leaves what a `DROP COLUMN` leaves, reclaimed by the statement that exists.
No flag and no superblock move.

The placing transaction must **commit before the first row is written**. In
one transaction with the rows, as `IndexBuildRun`'s is, a crash undoes the
`sys.columns` row and not the rows, whose records are no transaction's; the
slot then reads vacant with its null bits cleared, which `RowLayout`'s vacant
rule (`include/kds/catalog/schema.hpp:272`) says never happens. Log order is
enough: the commit's record stands before the rows' in the one stream.

### 2.3 Every row's writer is resolved for every reader first `[quiet-wrong]`

The clean's own rule (`clean_dropped.hpp`, point 2), for a second reason. An
in-place write reaches no older version, so a snapshot that must go below the
head would read the new column NULL after the tail. A repeatable-read or
`READ ONLY` transaction older than a row's last write therefore holds the
statement off: it waits as the purge does, up to 1 s, then is refused
`TxnConflict` naming the key. The answer never turns back to false, so a row
once judged is judged for the run.

**A delete-marked row whose deleter is resolved is read by no one**, so a
value `CAST` refuses in it must not refuse the statement. Under `NOT NULL` its
cell is still given a value of the type: an index build that is not online - a
`UNIQUE` one, a `REINDEX`, one inside `BEGIN` - reads such a row and returns
its failure as its own (`src/exec/index_ddl.cpp:365`).

### 2.4 The relation's `X`, whole, not an `IX` a slice

The purge gives its `IX` back at every yield, and writers run between; R1
forbids that. `[design]` **The run takes `CREATE ASSERTION`'s hold**
(`TakeDdlBuildLock`, dispatcher:7921): the `X`, by a transaction that writes
nothing and is given back last. `S` with an `X` for the tail would admit a
child's foreign key check, but a mode is added and never upgraded
(`include/kds/txn/lock_table.hpp:273`), so the tail would wait with the
relation half given.

- **Readers are served**: a `SELECT` whose `IS` is refused reads on and never
  waits (`txn.md` §5).
- What waits: an `INSERT`, `UPDATE`, `DELETE`, a locking read, a load, and a
  write of a child relation that references this one. The run reports its
  progress at each slice, so a waiter's 1 s net does not end it.
- The heap's slot release, the tombstone retire and the index purge driver
  each try the relation's `IX` and put the relation off when refused
  (dispatcher:12814, `:12843`, `:12919`).
- **The holder's own view counts as a reader.** It is minted at `Begin`,
  before the grant (`src/txn/manager.cpp:151`), so a writer that commits while
  the statement waits is unresolved because of the statement itself, and §2.3
  would refuse it. The view is minted again after the grant and at every
  slice, as `DeclarationBuildRun::SliceView` does (dispatcher:5984).

The placing and the tail are DDL transactions of their own under that hold, and
**ask no relation lock**: the ask would wait for the statement's own holder. The
statement is several transactions, so it is **refused inside `BEGIN`**, as the
purge is. **C0 is one, and is transactional as `DROP COLUMN` is**
(`RewriteColumnRow`, `src/catalog/catalog.cpp:2276`): R6's "as a rename is"
does not say it, since a rename is undone by no `ROLLBACK` (`alter.md` AL6).

The statement epoch the purge waits for is **not needed**: it protects a
reader still bound to the dropped column's bytes, and the run writes only a
slot that no layout, older or newer, reads.

### 2.5 The tail

One DDL transaction: the old column flagged dropped, the new one's dropped
flag cleared and the old name, cabin policy and `NOT NULL` given to it.

**`[quiet-wrong]` One hold of `sys.columns`' root page over both writes is not
enough.** It orders writers (CT7). A reader's scan drops each page before the
next (`src/storage/heap/heap_chain.cpp:155`), so one already past the root
reads the first row before the tail and the second after it: `SELECT *` gives
both columns, or neither, and the memo keeps it until the next revalidation.
`[design]` **`ScanSchemaFromColumns` (`catalog.cpp:2795`) holds the root shared
for its whole scan**, on a memo miss only; the two callers that hold the root
already (`:2137`, and through it the tail) pass their hold. The alternative, a
word moved before and after with the fill made again, touches every memo. The
cell that shows it needs `sys.columns` longer than one page.

**`[quiet-wrong]` The new position is swept of Cabins, when the column is
placed and again in the tail.** A reusing `ADD` that rolls back can leave a
Cabin on the slot's position (dispatcher:22732), and a relation attaches a
Cabin by its position alone (`catalog.cpp:3020`), so the converted column would
be served by a set observed empty. `ADD COLUMN` holds the cure:
`SweepColumnCabins`, then `PositionDependant`, of the position taken
(dispatcher:7480).

A reader bound before it goes on with the old
column, whose bytes are whole until a purge, and a purge waits for its epoch.
A writer bound before it is refused its `IX` and re-reads the schema at its
grant. A load is refused by the column set's digest.

The old column's cells are cleaned and its spills released by a later `PURGE
DROPPED COLUMNS`. A declared column's bytes are never reused; one that held a
slot frees it. So a relation can convert as many declared columns as it has
free slots.

### 2.6 A read pass before any write `[design]`

The order writes as it converts and drops the column when a `CAST` refuses.
The refused value is the failure to expect, and it would leave a slot taken
until a purge. **The run walks twice**: first it judges every row's writer and
evaluates every `CAST`, writing nothing; then the column is placed and the
rows written. Under the `X` the second walk meets the rows the first judged. A
refused value then costs no slot and no write, and names its row. Trade-off:
one more read of the relation inside the hold; S4 measures both walks. What
can still stop the second walk - a cancel, a full disk, a crash - leaves the
dropped column of §2.2, and the refusal names the purge.

### 2.7 A value that spills

`CAST` to `varchar` or `bytea` can make a cell past 13 bytes, and an old
`varchar` cell can name a spill. A var-heap page is never fetched under the
leaf's hold (`clean_dropped.cpp:98`), so a row is read, converted and spilled
first and its cell written under a second hold; no writer can have moved it. A
crash between the two leaks the spill, as an `UPDATE`'s does.

### 2.8 Crash states, for S3

| crash | what the mount finds |
|---|---|
| in the first walk | the relation as it was |
| after the placing commit, in the second walk, or in the tail before its commit | the old column whole; a dropped slot column, partly filled, which a purge cleans |
| after the tail's commit | the new column whole; the old one dropped |

## 3. H3: one number `[source-read]`

`sys.columns.pos` is a column's index in `Schema::columns`. That order is what
`SELECT *`, `DESCRIBE` and a positional row follow, **and** what
`RowLayout::Build` lays the row out by: the declared columns packed in `pos`
order, then the slot columns, the j-th one in slot j
(`src/catalog/row_layout.cpp:100-157`). Exchanging the two rows' positions
moves every offset between them. A display order of its own is a new field in
a row with none free (`static_assert(kOnDiskSize == 99)`, `rows.hpp:338`): a
superblock move, which Q5 (a) does not ask for.

**`[quiet-wrong]` by the contract as it stands**: after a conversion a
positional `INSERT` of the same count puts its values in other columns. The
four statements of the order's §1.3 do it today `[measured]`: on `m (id, x
int32, y int64)`, `INSERT INTO m VALUES (NULL, 1, 100)` stored `x = 1, y =
100` before and `x = 100, y = 1` after, with no error. `alter.md` AL11 (the
operator's mark on FW-Q5) says a positional row is read against the current
list and is the writer's to re-read. **The place is not
always the last**: with every slot held, the column takes the lowest clean
dropped slot's position (`ChooseAddPosition`, `catalog.cpp:2084`), before any
column in a later slot. So **the reply gives the column's ordinal among the
live columns**, and the manual says to list the columns.

## 4. H5: `NOT NULL` in a slot `[source-read]`

Slot j's null bit exists whether or not a column holds the slot, so a `NOT
NULL` column there costs no layout: its bit is clear in every row. Two sites
stand in the way:

- `RowLayout::Build` calls such a column `Corruption` (`row_layout.cpp:134`).
- **`[quiet-wrong]` `EncodeColumn` refuses a NULL by the layout's bit and not
  by the column's `notnull`** (`row_codec.cpp:1150`). With only the first
  changed, `INSERT` and `UPDATE` store a NULL in a `NOT NULL` column.

Every other reader of `notnull` asks the flag: an index key or covered column
(`catalog.cpp:4683`, `:4703`; `index_ddl.cpp:46`), a transition, a carried
name (dispatcher:3936), a column list's omission (`:8407`). So a converted
column can be indexed, which one made by the four statements cannot
`[measured]`.

A build older than S2 reads the relation as `Corruption` when it opens it, by
name and never as other values. No superblock move is proposed, as
TYPE-AA-001's Q12 decided for a loud refusal; S3 reads it with a stand-in.

## 5. H4: the rate, from what was measured before `[measured]`

FA's cells (`bench/v3.5.2/archive/fa-s0-*` and `fa-s3-*`; `purge_cols`, the
host's NVMe, `cores` 1 and 4): `PURGE DROPPED COLUMNS` over 400,000 rows of an
`int64` key, two `int64`, a `char(100)` and two slots, 34 runs: 0.17 s to
4.20 s. FX's close (`bench/v3.5.3/results-fx-close-v3.5.3-250-g16e1e5f31.md`)
has a DDL waiting 0.40 to 1.82 s behind one. The perf archive (`1edfe08`)
holds no such cell. These are an older version's and set no bar.

Estimate: writers wait 3.5 s a million rows, up to 11 s, for the writing walk
alone (basis: the median and the slowest above, the purge's row and its log
record being the conversion's; confidence: low). The first walk, `CAST` and a
spill a row are not in it.

## 6. R5: everything that names a column `[source-read]`

| object | how it names it | asked by `DROP COLUMN` today | C1 |
|---|---|---|---|
| an index, its keys and covered columns; `$pkey_<oid>`, a primary key's | position | `PositionDependant`, dispatcher:7337 | refused; a primary key named as that |
| an embedded primary key | `sys.tables` | dispatcher:7566 | refused |
| the tuple key | position 0 | dispatcher:7557 | refused |
| a foreign key, child side | position | yes | refused |
| a transition | position | yes | refused |
| a column Cabin; an expression or predicate Cabin's key | position; text by positions | yes | refused |
| a view | dependency row | `ViewDependant` | refused |
| a template | text, by relation | `TemplateDependant` | refused |
| an assertion | text, by relation | `AssertionsOnRelation` | refused |
| **an administrator's enabled plan** | text, by relation | **no** | refused, through `EnabledPlanNaming` (dispatcher:21010), which `DROP TABLE` asks |
| a captured plan, a Waystone opt-in, relation statistics | relation or shape | no | nothing: an order or advice, never a value |
| access statistics | (relation, position) | - | forgotten at the new position, as `ADD` does |

So C1 asks `DROP COLUMN`'s questions and one more. A Cabin the controller
lands on the *old* position after the ask is `DROP COLUMN`'s case (CD-S0 P5): never
served, swept by a purge.

**The conversion is `CAST`'s** (R4; `CastAdmitted`, `set_expr.cpp:220`), its
rounding included: `decimal(10,4)` to `decimal(10,2)` rounds, `timestamp` to
`date` keeps the day, and neither is a refusal. `char(n)` refuses a longer
text. `varchar` to `varchar(N)` and `char` to `char(N)` are width changes,
which the order's §6 leaves out, so they stay C2 even where a slot would hold
them.

**The target is a column's type, the conversion `CAST`'s to that type without
its cell width**: `CAST` itself takes no `varchar(N)` or `bytea(N)`
(`CastTarget`, `set_expr.cpp:249`), and an unsized `varchar` is a 64-byte cell
no slot holds. So a text target is `varchar(16)`, as an added column's is, and
the refusal of a wider one says so.

**A column's own type is refused**, `AlreadyExists`, as a rename to the same
name is: C1 would else take a slot and move the column to change no value.

## 7. What changes from the order's §2 and §5

- **S1**: C0 transactional as `DROP COLUMN` is, refused for a view and a
  template only; a column's own type refused.
- **S2**: §2's five changes in place of the order's head, run and tail; the
  root held by the schema's scan; the two sweeps; H5's two sites; the ordinal
  in the reply.
- **S3**: §2.8's table; §2.5's scan and Cabin cells; an older build's stand-in
  for §4.
- **S4**: §1's and §3's warnings in the manual; the rate of both walks.
