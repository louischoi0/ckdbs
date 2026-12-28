# TYPE-AA-001-S0 - the census: every place a type is known by its number, what each new type owes it, and what a long value costs

Stage S0 of `workorder-type-aa-001-four-types-added.md`, on
`wf-type-aa-001` at `078f2f5e4` (`v3.7.8-14-g078f2f5e4`). No engine code was
changed. Tags: `[source-read]` at `078f2f5e4` with `path:line`; `[measured]`
by the three kept probes under `bench/v3.7.8/archive/type-aa-001-s0/`, their
outputs beside them; `[design]` CLA's, unbuilt. `S1`, `R1`, `Q1` are
`TYPE-AA-001-S1`, `-R1`, `-Q1`.

## 0. The answers

- **Q12: no superblock move is needed, and one would cost.** A mount refuses every
  other version (`src/server/superblock.cpp:88`), so a move would refuse the
  very volumes R5 says mount unchanged. R5 asks for one only against a silent
  misreading, and none was found: a build that does not
  know a type mounts the volume, recovers it and refuses each statement on
  that relation by name (§3.1 `[measured]`), and a chunked value is
  `Corruption` to it, never a short value (§4.3 `[source-read]`).
- **An existing volume has no `sys.types` row for a new type** (§3.2): the
  rows are written once, at bootstrap. The new names resolve from a table in
  the code, or `CREATE TABLE t (id int64, u uuid)` is `unknown type` on every
  volume that exists.
- **Nine sites pass a type they do not know, each a wrong answer with no
  error** (§2.1 `[quiet-wrong]`). A stage adding a type visits these first.
- **Q9's fold can freeze `NOW()`** (§2.3 `[quiet-wrong]`): a folded call is a
  plain literal, and the kept chain admits literals.
- **The log of a chained value is 2.05 times its bytes** `[measured]`, as a
  spilled `varchar`'s is today: each growth logs an image of the tail (§4.4).
- **Q11: 1 MiB stands; 16 MiB cannot be carried** (§5.2): a frame's ceiling is
  16 MiB, and a hexadecimal literal is two bytes a byte.
- **Q4 (c) is buildable**: 3.83 ns a row against 0.43, and 560 bytes a group
  against 8 `[measured]` (§5.1). (a) stands for this order.

## 1. What carries a type `[source-read]`

31 files under `src/`, `include/`, `sim/` and `contrib/` name a `kTypeVal*`
and 36 name a `ValueType::k*`. A value travels as an `AstValue`, whose kind
(`include/kds/parser/ast.hpp:68`) says how to read it; a column says its
`type_val`.

**Each new type takes a `ValueType` of its own** `[design]`, TY5's rule of one
kind a representation: `kFloat`, `kUuid`, `kInterval`, `kBytes`. Carried as
`kStr`, a `uuid` or a `bytea` would compare with text at run time, render its
raw bytes, and pass every switch below with no compiler warning; as `kInt`, a
`float64`'s bits would order as an integer. A `uuid` fits the two halves
`dec_hi` and `int_val`, and an `interval` its months and microseconds in the
same two, so neither allocates a value; a `bytea` uses `str_val`.

Type values: `float64` 6 (reserved), then `uuid` 14, `interval` 15,
`bytea` 16 `[design]`.

## 2. Every switch, and what each type owes it `[source-read]`

### 2.1 The nine that pass an unknown type `[quiet-wrong]`

| site | what its default does | what goes wrong |
|---|---|---|
| `CoerceLiteralToColumn`, `src/exec/row_codec.cpp:867` | answers OK, the literal as written | the comparison is a kind mismatch: false on every row, `DELETED 0` |
| `OrderPreservingKey`, `src/exec/step_compiler.cpp:1738` | true for all but `char` and `varchar` | an ordered index walk over a **truncated** `bytea` key returns rows out of order |
| `CheckAggregateArgType`, `step_compiler.cpp:662`, and the layer's `kMin`/`kMax`, `src/exec/query_layer.cpp:1086` | `MIN` and `MAX` are asked nothing | an `interval`'s extreme is the first row folded: the plan's order |
| `ORDER BY`, `step_compiler.cpp:4476`, and the layer's sort | the key's type is asked nothing | an `interval` sorts by whatever `OrderKeyOf` makes of it |
| the comparison operators' typing (`Unify` in `src/exec/set_expr.cpp`; `CheckColumnsCompare`, `step_compiler.cpp:200`) | the operator is not asked against the type | `<` between intervals is admitted once the type has a family |
| `CompareValues`, `row_codec.cpp:1339`, last line | false | any pair a compile let through |
| `MakeValueKey`, `src/stats/cabin_store.cpp:30`, under the **statement's inner build** (`src/exec/step_vm.cpp:1481`, `:3400`) | no key: the row is not bucketed and the probe emits nothing, as for a NULL | a walked join `ON a.u = b.u` returns **no rows**. A Cabin alone would only decline |
| `EncodeGroupKey`, `src/exec/bound_cabin.cpp:26`, with `KeyFor`, `src/exec/assertion_check.cpp:59` | appends nothing, and has no error to return | every value of the column is **one assertion group**; with only the coercion missing, one value is two groups and the bound is split |
| `SameOwedEntry`, `src/exec/index_maintain.cpp:327`, under the purge (`src/exec/index_purge.cpp:78`) | not `varchar`: not the same entry | after an `UPDATE` that assigns an equal spilled `bytea` an index covers, the purge **removes the live entry**, and a read by the index misses the row |

A missing arm is a compiler warning at most: `-Wall` is on and `-Werror` is
not (`CMakeLists.txt:12`). `FormatValue`'s default answers `NULL`
(`row_codec.cpp:1335`), which a `CAST` to `varchar` would return as text
(`set_expr.cpp:1589`): no tenth site, since `CastAdmitted` refuses a source it
does not name, but the two arms land together.

**`OrderKeyOf` cannot be where an interval is refused**: the layer uses it for
equality too (`IN (SELECT ...)`, `query_layer.cpp:1349`). The refusal is the
compile's, at the byte, for `<`, `<=`, `>`, `>=`, `BETWEEN`, `ORDER BY`,
`MIN`, `MAX`, `GREATEST`, `LEAST` and a key column. `[design]`

### 2.2 The rest, by file

"Loud" is a refusal by name where the arm is missing.

| site | `uuid` | `float64` | `interval` | `bytea` | if missed |
|---|---|---|---|---|---|
| `RowLayout::ColumnWidth`, `src/catalog/row_layout.cpp:12` | 16 | 8 | 16 | `len` or the instance's | loud |
| `SchemaCanSpill`, `src/catalog/schema.cpp:163` | - | - | - | true | loud at the first long value |
| `CheckDeclarableColumnTypes`, `schema.cpp:173` | - | - | - | the cell width | every `INSERT` refused |
| `EncodeOneValue`, `DecodeOneValueInto`, `CoerceLiteralToColumn`, `row_codec.cpp` | R1's gate | R1's gate | R1's gate | R1's gate; a pending spill | §2.1 for the last |
| `ResolveSpills`, `row_codec.cpp:1236` | - | - | - | **sets `kStr` whatever the column** | a `bytea` past the cell reads as text `[quiet-wrong]` |
| `CompareValues`, `OrderKeyOf`, `TypeFamilyOf`, `FormatValue` | yes | yes | equality | yes | §2.1 |
| `CompileScanKernelTerm`, `row_codec.cpp:1426` | none needed | none needed | none needed | none needed | the residual answers |
| `IndexKeyColumnWidth`, `EncodeIndexKeyColumn`, `src/exec/index_key.cpp` | 16 | 8 | refuse | 32-byte prefix, as `varchar` | loud |
| `HashedKeyHome`, `src/exec/hashed_key.cpp:59` | by its key | by its key | - | the whole value, as text | homes collide on a shared prefix; the index decides |
| `SameOwedEntry`, `src/exec/index_maintain.cpp:327` | - | - | - | with `varchar` | **§2.1** |
| `ColumnSpills`, `src/exec/catalog_spills.cpp:24` | - | - | - | with `varchar` | the value is never released |
| `PrepareBytesFold`, `src/exec/aggregate.cpp:350` | - | - | - | excluded, with `varchar` | loud on a spilled value |
| the group keys, `aggregate.cpp:122` and `src/exec/bound_cabin.cpp:26`; `MakeValueKey`, `src/stats/cabin_store.cpp:30` | a tag of its own | a tag | a tag | a tag | the aggregate's (`EncodeValue`) loud; the other two **§2.1** |
| `GroupKeyKinds`, `bound_cabin.cpp:77` (a logged key read back) | a tag | a tag | a tag | a tag | a logged key not read back: the relation refuses its writes. `CheckGroupKeyKinds` (`assertion_check.cpp:137`) looks at dates, timestamps and decimals only and says nothing of a new kind |
| a Cabin's stored literal, `src/exec/cabin_expr.cpp:57`, `:409`, `:470` | write, read, quote | same | same | same | a declaration that does not read back |
| `CastAdmitted`, `CastTarget`, `SetTypeName`, `Cast`, `CoerceInto`, `ResultType`, `set_expr.cpp:200`, `:224`, `:2203`, `:1561`, `:456`, `:1140` | text | integer, decimal, text; `+ - * /` | text; §2.3 of the order | text as hexadecimal | loud |
| `WireTypeLen`, wire `EncodeValue`, `src/wire/row_codec.cpp:86`, `:162` | 16 | 8 | 16 | variable | loud |
| `LiteralOf`, `BindKept`, `src/server/kwp_session.cpp:58`, `:228` | quoted | a quoted decimal | quoted | see §3.3 | loud |
| the load stream's `ValueOf`, `src/server/kwp_load_server.cpp:57` | yes | yes, finite only | yes | yes | loud |
| `CarriesType`, `PlaceholderOfType`, `HoleValueOfCell`, `src/server/command_dispatcher.cpp:3871`, `:3931`, `:3957` | yes | yes | yes | yes | loud: "a type no carried name takes" |
| `ColumnRowOf`, `command_dispatcher.cpp:8908`; `ParseTypeSpec`, `src/parser/parser.cpp:211`; `ColumnTypeText`, `src/catalog/rows.cpp:407` | - | - | - | an optional width | `bytea(64)` refused, or shown as `bytea` |
| `TypeWord`, `src/server/sys_views.cpp:1340` | yes | yes | yes | yes | shows NULL |
| `IsTransitionColumnType`, `src/exec/transition.cpp:67`; the assertion's `SUM`, `src/exec/assertion_catalog.cpp:199`; a foreign key, `src/catalog/foreign_key.cpp:17`; the tuple key, `schema.cpp:217` | refused by name today, and stays so | same | same | same | - |
| `sim/integrity.cpp:343` | - | - | - | with `varchar`, and the chain | the sim checks nothing of it |
| `tools/kwp.py` `renderer_for` | yes | yes | yes | yes | raw bytes shown |

`EmbeddedKeyColumnBits` (`schema.cpp:65`), `kept_chain.cpp:145` and the
scan kernel decline a type they do not name, which is right for all four.

### 2.3 `NOW()` folded into a literal `[quiet-wrong]`

Q9's (a) folds `NOW() - CAST('1 day' AS interval)` to a timestamp "at the
compile". Three things keep a compile's result past its statement: the kept
chain (`src/exec/kept_chain.cpp`), a template's stored plan and its core slots
(`include/kds/exec/kept_write.hpp`), and captured plans. The kept chain
declines a step with a function residual (`kept_chain.cpp:112`), which is what
keeps `NOW()` out of it today; a folded call is no function residual, so
`WHERE id = ? AND ts >= NOW() - ...` would be kept with the first execution's
instant in it.

**S3 marks a chain that holds a fold of `NOW()`** and nothing keeps, rebinds
or stores one so marked; the instant is the statement's own
(`StatementContext`). A cell executes one prepared statement and one template
twice, across an instant that changes the answer. `[design]`

## 3. §1.5's three readings

### 3.1 What a build that predates a type does `[measured]`

`unknown_type_probe.py`: a stand-in build, this tree with `kTypeValDate`
renumbered to 99 and nothing else, given a volume whose `date` columns are of
type value 11, killed with a transaction open. It mounted, recovered (the
loser's `INSERT` with a spilled value and its `UPDATE` undone) and served and
wrote the relation without the type. On a btree and a heap holding it, each of
`SELECT`, `INSERT`, `UPDATE`, `DELETE` and `CREATE INDEX` was refused with
"column 'd' has an unrecognized type_val 11". This build then mounted the
volume again and read both relations' rows right: the dates, the 3,000-byte
values compared whole, and a row by the index.

Two things the older build does do, each loud or asked for:

- **`DROP TABLE` works**, on a relation it cannot read.
- **An assertion on such a relation is lost to enforcement.** The older
  build's mount cannot revive it, and this build's next mount reads
  "0 enforcing, 1 unrecovered": the relation refuses its writes, naming the
  cure, until `DROP` and `CREATE ASSERTION`, after which the bound holds
  again. The control, this build in the older one's place, keeps the
  assertion enforcing throughout. S1's manual text says so.

Not driven: a Cabin or a view over the type, a checkpoint forced while the
older build runs, and a chain (§4.3 is read, not run). A build that knows
`kTypeValFloat` as unstorable refuses a `float64` column the same way
(`row_layout.cpp:38` `[source-read]`).

### 3.2 Where a type's name comes from `[source-read]`

`ResolveTypeByName` and `ResolveTypeByVal` (`src/catalog/catalog.cpp:2830`,
`:3079`) read `sys.types`, whose rows bootstrap alone writes (`:825`). So on a
volume that exists today a new type has no name to declare and shows as
`?type_val=14`. And type value 6 has a row, `float`, of length 4, on every
volume: declared by it, a `float64` column would be spelled `float` and
described as `float`, against R6 and Q2.

`[design]` The four are resolved from a table in the code, asked before the
rows, by name and by value; `sys.types` the view lists them; bootstrap writes
the rows it writes today, so a new volume and an old one are the same bytes
and an older build reads either. `float` is refused by name, naming
`float64`. S1 builds the table; S2 to S4 add rows to it.

### 3.3 The wire `[source-read]`

- A column's `type_oid` **is** its `type_val` (`src/wire/row_codec.cpp:129`),
  in a result, a bound parameter and the load stream alike. `protocol.md` §6
  already gives `FLOAT64` (IEEE 754 LE) and `BYTES` a wire form; `uuid` is its
  16 bytes and `interval` its 16 as stored `[design]`.
- A bound value becomes a literal (`LiteralOf`). A `bytea` would be sent as
  hexadecimal, twice its bytes, into the text; `BindKept` already carries a
  string by its bytes, and a `bytea` takes that road with its own kind, so a
  parameter holding any byte, a quote included, binds. `BindKept` declines a
  set holding a NULL, and the text path then answers, so `LiteralOf` needs
  the hexadecimal arm too: there a value is twice its bytes. `[design]`
- **A frame is at most 16 MiB** (`include/kds/wire/kwp.hpp:59`): a statement,
  a parameter set and one row of a result each fit in one. `EncodeFrame`
  (`src/wire/frame_codec.cpp:39`) checks nothing: a row past it is sent and
  the client reads a broken stream. No relation reaches that today below some
  2,060 columns; at 1 MiB a value, sixteen do. S5 owes a refusal by name.

## 4. The chunk chain against `varheap.cpp` `[source-read]`, `[design]`

### 4.1 The shape

A chunk is an ordinary var-heap value whose first 8 bytes are the next
chunk's pointer (`EncodePtr`; page `0xFFFFFFFF` ends it) and whose rest is up
to 8,136 bytes of the value. **The last chunk is written first**, so each is
written once with its link in it, and none is touched again (invariant 14,
R7). 1 MiB is 129 chunks. The cell is today's `kSpilled` cell: the length is
the whole value's, the pointer the first chunk's, and **the length alone says
which form it is**: past 8,144 it is a chain. A value of 8,144 bytes or less
is stored as today.

### 4.2 Each path that touches a spill

| path | today | with a chain |
|---|---|---|
| encode, `row_codec.cpp:219` | one `ChainAppend`, one `AppendedSpill` | one of each a chunk; the caller's `on_append` logs and notes each |
| rollback, `src/txn/manager.cpp:456`; `ReleaseSpillsAbove`, `:645`; a loser's undo, `src/txn/recovery_undo.cpp:51` | one trail entry and undo record an append | **nothing to build**: each chunk has its own, and is released by it, with no walk |
| redo, `src/wal/redo.cpp:230` | `VARHEAP_APPEND`, `PAGE_INIT`, a page image | the same records, one set a chunk |
| read, `ResolveSpills`, `row_codec.cpp:1236` | one page, length compared | the walk: a cycle check, the chunks' bytes counted against the cell's length, no page held across two |
| release: `ReleaseRetiredSpills` (`src/exec/tombstone_retire.cpp:43`), `PurgeKey` (`src/exec/purge_key.cpp:62`), `CleanDroppedCells` (`src/exec/clean_dropped.cpp:104`) | `(page, slot)` pairs, after the leaf's hold is dropped | the reference carries the length; one shared function reads a chunk's link, then releases it, then goes on |
| the mount's sweep, `src/exec/varheap_sweep.cpp:82` | catalog relations only; a slot no row names is released | **must never meet a chain**: it would release chunks two onward as unowned `[quiet-wrong]`. The catalog's one-page caps stay (`declaration_relation.cpp:164`, `assertion_catalog.cpp:277`, `plan_catalog.cpp:344`, `captured_plans.cpp:53`), each an explicit check at `kMaxValueSize` |
| `DROP TABLE`'s reclaim, `src/server/page_reclaim.cpp:427`; the volume census, `src/server/volume_census.cpp:133` | walk the relation's page chain | nothing: every chunk is in a page of that chain |
| a backup | copies pages and a log range | nothing |
| `PURGE INDEX`'s and `REINDEX`'s compare, `index_maintain.cpp:327` | two spills of one length are taken as one value | the same |

A crash between a retire's record and its releases leaks the chunks not yet
released, BH-R7's gap (`purge_key.cpp:64`), wider by the chain's length.

### 4.3 An older build and a chain

It reads the cell as one spill of the whole length, fetches the first chunk,
finds 8,144 bytes at most and answers `Corruption` naming both lengths
(`row_codec.cpp:1250`). Its retire releases the first chunk and leaks the
rest: space, no answer. Neither is a silent misreading.

### 4.4 What a chain costs, and what is not built

- **2.05 times its bytes in the log** `[measured]` (§5.2). `LogSpill`
  (`src/exec/wal_row_log.cpp:49`) logs the old tail as a full page image for
  its link, and with whole-page chunks each append grows the chain. A record
  for the link alone would halve it for every spill, long or not; it is a new
  record kind, which moves no superblock (`superblock.hpp`, the note on
  kind 44). Not in this order: a follow-up.
- **The bytes of a superseded value are never reused.** An `UPDATE` that
  assigns a long value leaves the old one until `DROP TABLE` (KG-117), and
  even a released slot's page is not reformatted (`varheap.hpp`, `Release`).
  At 1 MiB a value, a thousand updates of one row keep 1 GiB. S5 states it in
  the manual; S6 widens KG-117.
- **The memory bounds count rows, not bytes**: `sort_max_rows` is 1,048,576
  by default and `join_build_max_rows` 65,536. A sort or a join build holding
  long values is bounded by neither in bytes. Stated by S5, not solved.
- **A long value in an assertion's `BY` is refused** past 65,535 bytes of key
  (`kMaxAssertKeyBytes`, `assertion_check.cpp:452`), by name, at the write.
- A chain's reads are synchronous, one page a chunk, with no yield between
  them `[source-read]`; warm, 1 MiB is under the 2 ms slice (§5.2).

## 5. The two prices `[measured]`

**Method**: `DEV-ASIS` (the host's NVMe, whatever its state; nothing is read
across cells), CLA's choice under the auto gate, as PLAN-AB-001-S0's. Both
under `mlock measure`. **The host was not quiet**: another session's `ctest`
(`goal-1798346850929-r1`) ran through every run, outside the lock; load
average 2.1 to 2.4 on 24 CPUs. The figures are prices for a decision, and no
bar rests on them. Release build of `078f2f5e4`, `kds_server` sha256
`665ecf873a8c98aa...`, XFS on `/dev/mapper/fedora-root`. Waits were not
collected through ASH: these are single-client probes, not scenario cells.

### 5.1 Q4 (c): an exactly rounded sum

`exact_sum_probe.cpp`: a fixed-point accumulator over the whole double range,
rounded once. 10,000,000 values, the best of five.

| fold | a row | a group's state |
|---|---|---|
| `int64` checked add, today's | 0.41 ns | 8 bytes |
| `float64` plain add | 0.43 ns | 8 bytes |
| exact | 3.83 ns | 560 bytes |
| exact, ten rows a group | 13.20 ns | 560 bytes |

Four fold orders of the same values gave four plain sums and **one exact
sum**; on 200,000 values it equals Python's `math.fsum` bit for bit.

**Reading.** The price a row is small beside a decoded row; the state is what
a `GROUP BY` of many groups pays, 560 MB a million groups. (c) is bearable for
a later order; this one refuses `SUM` and `AVG` `NotImplemented` at their
byte (R3). `SUM(DISTINCT)` is refused with it.

### 5.2 Q11: a value of many pages

`long_value_probe.py`. A long value is stood in for by one `INSERT` of N rows
of one 8,136-byte `varchar` each: the same appends, records and reads as N
chunks, with N tuples besides, whose own cost the `inline` line shows. Median
of seven; two runs.

| N | stands for | insert, two runs | the same with 40-byte values | log | read with the values, two runs | read without |
|---|---|---|---|---|---|---|
| 1 | one page | 0.263 ms, 0.340 ms | 0.296 ms, 0.326 ms | 16.3 KiB | 0.041 ms, 0.037 ms | 0.035 ms, 0.028 ms |
| 129 | 1 MiB | 11.884 ms, 7.749 ms | 0.420 ms, 0.515 ms | 2,104.4 KiB | 0.471 ms, 0.562 ms | 0.064 ms, 0.087 ms |
| 516 | 4 MiB | 38.285 ms, 34.143 ms | 1.563 ms, 1.357 ms | 8,416.6 KiB | 2.285 ms, 2.247 ms | 0.268 ms, 0.338 ms |
| 2,063 | 16 MiB | 599.318 ms, 161.471 ms | 6.191 ms, 4.732 ms | 33,669.7 KiB | 14.502 ms, 16.191 ms | 0.641 ms, 0.739 ms |

A statement carrying one literal refused for its size, so transport and parse
alone, the Python client's own time included: 1 MiB 7.753 ms and 7.729 ms;
2 MiB, a 1 MiB `bytea` in hexadecimal, 16.136 ms and 16.223 ms; 15 MiB
161.065 ms and 114.902 ms.

**Reading.** At 1 MiB a warm read stays inside one 2 ms slice and most of an
insert's time is the statement's own transport and parse; at 4 MiB the read
passes the slice. 16 MiB does not fit a frame at all, as a literal, a
parameter or a row. **Q11 (a), 1 MiB, stands**, no longer provisional.

## 6. What the stages take from this

- **S1**: the table of types in the code (§3.2); a `ValueType` for `uuid`; the
  property cell of R2 in a form each later type joins; §2.1 for one type, with
  a cell each for a walked join, an assertion's groups and the index purge.
  **The property is one-way for a truncated key**: `memcmp` of two index keys
  never contradicts `CompareValues`, and equal keys decide nothing, the row
  does. `x'61'` and `x'6100'` share a zero-padded key, as such `varchar`s do.
- **S2**: `float` refused naming `float64`; the texts that say a float is
  unstorable (§2.2's sites, `protocol.md` §6, `kwp_session.cpp:129`).
- **S3**: the refusals of §2.1 at the compile; §2.3's mark on a fold of
  `NOW()`.
- **S4**: `ResolveSpills` by the column's type; the three `varchar`-only
  tests that become "a tagged cell" (`SchemaCanSpill`, `ColumnSpills`,
  `PrepareBytesFold`), said once.
- **S5**: §4; a row past a frame refused by name; `sim/integrity.cpp`.

## 7. Not read, not measured

- A cold chain's read on the device, and a chain under a full buffer pool:
  S5's to try.
- A long value under contention or beside other sessions' commits.
- The kept write slots and captured plans were read for §2.3 by their
  headers, not driven; S3's cell drives them.
