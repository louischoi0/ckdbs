# TYPE-AC-001-S0 - the census: every place a vector must be named, `len`'s readers, and what carrying one as its literal costs

Stage S0 of `workorder-type-ac-001-a-vector-column.md`, on `wf-type-ac-001`
at `5f951b832` (`v3.7.11-132-g5f951b832`). No engine code was changed. Tags:
`[source-read]` at `5f951b832` with `path:line`; `[measured]` by the probes
under `bench/v3.7.11/archive/type-ac-001-s0/`; `[design]` CLA's, unbuilt.
`S1`, `R1`, `Q1` are `TYPE-AC-001-S1`, `-R1`, `-Q1`. "The first census" is
`type-aa-001-s0-census.md`, whose §2 is not repeated where it still holds.

## 0. The answers

- **H1 holds with exceptions, and the exceptions are where the risk is.**
  `bytea`'s arm is the right one wherever a value is carried, stored or
  spilled. It is the wrong one in three classes: where a value is ordered,
  where it keys a group, and wherever `len` is read, which for `bytea` is a
  cell's width and for a vector is not (§2, §3).
- **H2 holds** `[source-read]`: N is the column's `len`, a literal's count at
  its coercion, and a bound value's length at the bind. Five sites compare two
  types without their `len` and two calls ask an argument's type without it:
  each would admit two Ns (§2.2).
- **H5 is refuted for a write** `[measured]`: at 768 dimensions the literal
  costs 29 µs, where an `INSERT` of the same bytes takes 21 µs at the client
  with its log on tmpfs; at 4,096, 159 µs against 42 µs. It holds for a write
  that waits for the NVMe's sync, and for a search (§4). Q5 is re-proposed: **(b),
  by its bytes, where the kept bind answers, its literal made only where something
  asks for it; (a) where the text path answers.**
- **Nothing refuses a type in `GROUP BY` or `DISTINCT` today.** An interval
  is refused an order and may be a group; a vector is refused both, so those
  refusals are new checks and no arm of an old one (§2.3).
- **Two gaps in the order's own text** (§3.2): a vector of 1 to 3 dimensions
  is under the cell's 16-byte floor, and an index or a Cabin over a distance
  between two columns is not among the order's refusals.
- **AArch64: not read.** No such host was given and none of its tools are
  here. Q4 (a) stands on x86-64 alone.

## 1. What carries a type now `[source-read]`

53 files under `src/`, `include/`, `sim/` and `contrib/` name a `kTypeVal*` or
a `ValueType::k*`. The value takes **a kind of its own, `kVector`**, its 4N
bytes in `str_val` as `kBytes` holds a `bytea`'s: carried as `kBytes` it would
compare with a `bytea`, render as hexadecimal and take an order, and no switch
would say so. `TypeFamilyOf` (`src/exec/row_codec.cpp:1118`) gives it a family of
its own for the same reason: in `kBytes`'s, `CheckColumnsCompare` admits a vector
against a `bytea` `[quiet-wrong]`.

`kVector` follows `kBytes` in the enumeration, whose last name one reader
spells as the bound: `src/stats/column_statistics.cpp:611` refuses a saved
statistic of a later kind, and so would drop the whole saved file of an
instance holding one. It moves with the kind.

`IsTaggedCellType` (`include/kds/catalog/well_known.hpp:637`) takes the type,
and with it every caller: `SchemaCanSpill`, `ColumnSpills`, `PrepareBytesFold`,
`SameOwedEntry`, the gather, the sim's integrity check. `IsPrefixKeyedType`
(`:644`) follows it, so `OrderPreservingKey` (`src/exec/step_compiler.cpp:2338`)
and `HasHistogram` (`src/exec/column_gather.cpp:54`) answer no for a vector with
nothing added.

## 2. The sites

### 2.1 The first census's nine, read again

| site now | today's answer to an unnamed type | a vector owes |
|---|---|---|
| `CoerceLiteralToColumn`, `src/exec/row_codec.cpp:1083` | a refusal, no longer silent | the parse and R4's count; idempotent for `kVector`, whose length is then checked |
| `OrderPreservingKey`, `step_compiler.cpp:2338` | by `IsPrefixKeyedType` | nothing |
| `CheckAggregateArgType`, `step_compiler.cpp:745`; the layer's, `src/exec/query_layer.cpp:1109` | `MIN` and `MAX` refuse an interval alone | `[quiet-wrong]` the refusal; `COUNT(DISTINCT v)` as well (§2.3) |
| `ORDER BY`, `step_compiler.cpp:5530`; `query_layer.cpp:728`, `:1343` | refuses an interval alone | `[quiet-wrong]` the refusal, at all three |
| the operators: `OrdersIntervals` (`include/kds/exec/row_codec.hpp:276`), called at `step_compiler.cpp:275`, `:3345`, `src/exec/cabin_expr.cpp:310`; `CheckOrdered`, `src/exec/set_expr.cpp:170` | intervals alone | `[quiet-wrong]` the refusal; `CheckOrdered` covers `GREATEST` and `LEAST` |
| `CompareValues`, `row_codec.cpp:1604` | false | `[quiet-wrong]` equality of bytes, which is the values' since the gate leaves one zero and no NaN; any other operator answers false |
| `MakeValueKey`, `src/stats/cabin_store.cpp:30` | no key, and a walked join on the column returns **no rows** | `[quiet-wrong]` `kBytes`'s arm, its own kind in the key |
| `EncodeGroupKey`, `src/exec/bound_cabin.cpp:29` | appends nothing | unreachable once an assertion's `BY` refuses a vector, which `ResolveAssertionColumns` (`src/exec/assertion_catalog.cpp:166`) does for no type today; the refusal is the fix |
| `SameOwedEntry`, `src/exec/index_maintain.cpp:327` | by `IsTaggedCellType` | nothing, and a vector is no covered column |

"Needs an order" is one predicate asked in eight places. **S1 makes it one
function of the type** `[design]`: `OrdersIntervals` and `IntervalHasNoOrder`
become the test and the refusal of a type with no order, and name which one.

### 2.2 Since the first census, or not in it

| site | what goes wrong if missed |
|---|---|
| `PlanConversion`, `src/exec/convert_column.cpp:31` | `[quiet-wrong]` **the `CAST` it builds drops a tagged cell's width**, right for `varchar(16)` and wrong for `vector(4)`: the N must reach the `CAST`, or three numbers are converted under a column of four |
| `Cast`, `src/exec/set_expr.cpp:1723` | `[quiet-wrong]` the column it coerces under has a `type_val` and no `len`: N unknown to the gate |
| `SameType`, `set_expr.cpp:78`; the set operation's, `query_layer.cpp:667`; the layer's join key, `:966`; **`INSERT ... SELECT`'s own**, `src/server/command_dispatcher.cpp:11755` | `[quiet-wrong]` a type's `len` is compared for a decimal alone: `a.v3 = b.v4` is admitted and answers false on every row, where R4 refuses |
| `CheckColumnsCompare`, `step_compiler.cpp:212` | the same, in the native compile; a subquery's side carries its type mod, so N must be in it (§3) |
| `ResolveCall`, `step_compiler.cpp:402`, and the Cabin's, `cabin_expr.cpp:246` | `[quiet-wrong]` an argument's type is asked and not its N: two Ns in one distance |
| `SpillPages`, `row_codec.cpp:1260` | `[quiet-wrong]` **it counts pages by the value's length, and an `INSERT`'s value is still its text**, which may be shorter than its bytes: `[1,1,1,1]` is 9 bytes and its value 16, so 0 pages are counted for a value that spills. The no-refuse window is then too small. A vector's pages are its column's 4N's, never its value's |
| `DecodeOneValueInto`, `row_codec.cpp:710` | R4's check belongs here: an inline cell's length and a spilled cell's are both in the cell, before any page is read |
| the covered columns, `src/exec/index_ddl.cpp:638` | no type is asked: a vector is admitted in a covering index |
| `Catalog::CreateCabin`, `src/catalog/catalog.cpp:3874`, the door the DDL, the policy and the optimizer (`src/exec/cabin_optimizer_exec.cpp:302`) all take; a Cabin's conjunct, `cabin_expr.cpp` | no type is asked: a Cabin keyed on a vector is built. `CREATE TABLE` turns that door's refusal into a warning (`command_dispatcher.cpp:10621`), so `v vector(3) CABIN` is refused at its byte before it |
| `Compare`, `set_expr.cpp:1584`, which answers an expression's `=`, `IN` and `NULLIF` | loud: `Corruption`. Equality of bytes, as an interval's arm is |
| the value written for a deleted row that does not convert, `convert_column.cpp:117` | an empty cell under a `NOT NULL` column, which R4 then calls `Corruption` at the next conversion (`:47` decodes deleted rows). S2: `ReadOldValue` takes an empty cell under a delete-mark as a value that does not convert, and no other reader does `[design]` |
| `EncodeValue`, `src/wire/row_codec.cpp:170` | its `type_mod` is a description's from one caller and a column's raw `len` from the other (`:167`): an arm that reads N masks it |
| `HoleValueOfCell`, `PlaceholderOfType`, `CarriesType`, `command_dispatcher.cpp:4276`, `:4242`, `:4178`; `ValueClassOf`, `src/exec/template_catalog.cpp:36` | loud; the placeholder needs N numbers, from the type mod |
| the refusal of an `ALTER ... TYPE` from one N to another, `command_dispatcher.cpp:8446` | it says a cell's width; the reason is the dimension |

`PlanConversion`, `Cast`, the deleted row's cell, `EncodeValue` and the template
sites are S2's, `ResolveCall` is S3's, and the rest are S1's. Each has a cell.

### 2.3 Grouping and identity `[design]`

Refused at the compile, at the byte: `GROUP BY` (`step_compiler.cpp:826`;
`query_layer.cpp:1049`), `SELECT DISTINCT` (`query_layer.cpp:1160`),
`COUNT(DISTINCT v)` (both compiles), and **`UNION`, `INTERSECT` and `EXCEPT`
with a vector in their columns**, which key whole rows (`query_layer.cpp:1796`)
and which the order does not name. `UNION ALL` keys nothing and is answered,
as are `COUNT(v)`, `IS NULL`, `v IN (...)`, `v IN (SELECT ...)`, `CASE`,
`COALESCE` and `NULLIF`: each asks equality or nothing.

`v IN (SELECT ...)` in the layer and its equi-join compare by `OrderKeyOf`
(`query_layer.cpp:77`, `:1382`), so `OrderKeyOf` takes a vector's bytes as it
takes an interval's identity. **It therefore refuses nothing**: a sort whose
compile forgot to ask would sort by bytes `[quiet-wrong]`, and the three
`ORDER BY` sites of §2.1 are the only guard.

## 3. `len`

### 3.1 Its bits and its readers `[design]`

| bits | hold |
|---|---|
| 0 to 12 | N, 1 to 4,096 (4,096 needs the thirteenth) |
| 16 | 1 where the column is out of row |
| 24 to 27 | the element, 0 for `float32` (Q6) |
| the rest | zero, and a set one is a column this build refuses |

`TypeModOf` (`include/kds/catalog/rows.hpp:386`) answers a vector's `len` **with
the place bit cleared**: a client, a carried value and a subquery's result see
N and no place, and two columns of one N in two places are one type.

Who reads `len`, and what each does with these bits `[source-read]`:

| reader | verdict |
|---|---|
| `RowLayout::ColumnWidth`, `src/catalog/row_layout.cpp:30` | `[quiet-wrong]` **returns `len` as the width of a tagged cell**: a vector needs an arm of its own, never the shared one |
| `CheckDeclarableColumnTypes`, `src/catalog/schema.cpp:210` | checks `len` as a width: its own arm, which checks N, the element and the spare bits |
| `ColumnTypeText`, `rows.cpp:424` | prints `len`: its own arm, `vector(768)`, with ` IN ROW` or ` OUT OF ROW` after it, since the default may move under a stored column |
| `SetTypeName`, `set_expr.cpp:2551` | `vector(N)` |
| a `SetType`'s `len`, filled raw from a column at `set_expr.cpp:583`, `:2588` and `command_dispatcher.cpp:17452` | through `TypeModOf` at all three, or one N in two places is two types and `INSERT`, `SET` and `IN (SELECT ...)` between them are refused |
| `CoerceInto`, `set_expr.cpp:490`; `CheckColumnsCompare`, whose sides may be one raw and one masked (`step_compiler.cpp:263`); the sites of §2.2 | N, masked on both sides |
| `SameDescriptor`, `step_compiler.cpp:1039` | raw: two places are two descriptors, so an equality is not propagated between them. An optimisation lost, no answer |
| `ColumnSetDigest`, `include/kds/catalog/schema.hpp:356`; `ColumnStatistic`'s match, `include/kds/stats/column_statistics.hpp:117`; the catalog's row codec | raw, and right |
| `DecimalScaleOf` and `DecimalPrecisionOf`'s callers | each behind a decimal's `type_val` |
| `WireTypeLen`, `src/wire/row_codec.cpp:93` | does not read it: a vector answers -1, variable. Its 4N is checked where the value is taken |

### 3.2 What the declaration has to say beside the order's text `[design]`

- **A cell is at least 16 bytes** (`storage::CheckInlineCellWidth`), and 4N + 3
  is 7, 11 and 15 for one to three dimensions. The width in row is
  `max(16, 4N + 3)`. Out of row, a value of at most 13 bytes lies in the
  16-byte cell itself, so for those three N the two places are one cell.
- `vector` with no `(N)` is refused, as a bare `decimal` is; the parser's
  arity list (`src/parser/parser.cpp:233`) takes the name, and the place is
  read after the type and before `NULL` (`ParseColumnDefNamed`, `:2091`).
- `ADD COLUMN`'s width check (`src/catalog/catalog.cpp:2182`) refuses a wide
  cell already; the refusal that names `OUT OF ROW` is asked before it. So
  that `vector(3)` is not an exception nobody wrote down, a declaration whose
  place is in row is refused there whatever its N.
- A distance between two columns is an immutable call, so **a Cabin keyed on
  one** (`cabin_expr.cpp:236`) would be admitted as soon as the functions are in
  the catalog. Refused with a vector's other Cabins: its maintenance would read
  two spilled values a write.

## 4. What a vector costs as its literal `[measured]`

**Method**: `carry_probe.cpp` runs no device. `statement_probe.py` ran under
`DEV-TMPFS`, the log on tmpfs, and under `DEV-ASIS`, the log on the host's
NVMe whatever its state, two runs each; CLA's choice under the auto gate, and
no bar but H5's rests on them. Under `mlock measure`, no compile or `ctest`
beside them, load average 1.1 to 1.4 on 24 CPUs, pinned to the P cores.
Release build of `5f951b832`, g++ 16.2.1, `kds_server` sha256
`70f1eb28c062a2ec...`, one core, the data file on XFS
(`/dev/mapper/fedora-root`). Single-client probes, so no waits were collected
through ASH.

**The literal**, one value, each of 16 read back to its bits:

| N | its text | rendered | lexed | parsed | in all | by its bytes |
|---|---|---|---|---|---|---|
| 128 | 1,535 B | 2.3 µs | 0.5 µs | 1.0 µs | 3.8 µs | 0.01 µs |
| 768 | 9,497 B | 16.8 µs | 2.4 µs | 10.0 µs | 29.2 µs | 0.10 µs |
| 1,536 | 19,209 B | 32.8 µs | 4.9 µs | 20.6 µs | 58.3 µs | 0.19 µs |
| 4,096 | 52,003 B | 92.5 µs | 13.3 µs | 53.6 µs | 159.4 µs | 0.48 µs |

Elements drawn as a unit vector's are, the mean of two runs; any finite bit
pattern costs 17 to 25 % more. The copies between the steps are not in it, nor is
a negative zero's change in the last column, which checks and copies.

**The statement**, its value a `varchar` of 4N bytes carried as bytes into a
16-byte cell, client p50, both runs:

| statement | N | log on tmpfs | log on the NVMe | the literal |
|---|---|---|---|---|
| `INSERT` | 128 | 15.5 µs, 14.8 µs | 133 µs, 150 µs | 3.8 µs |
| `INSERT` | 768 | 21.3 µs, 20.9 µs | 142 µs, 165 µs | **29.2 µs** |
| `INSERT` | 4,096 | 42.4 µs, 42.0 µs | 266 µs, 350 µs | **159.4 µs** |
| `UPDATE` by key | 768 | 17.5 µs, 17.0 µs | 137 µs, 157 µs | **29.2 µs** |
| `UPDATE` by key | 4,096 | 28.8 µs, 28.5 µs | 177 µs, 202 µs | **159.4 µs** |
| 100 rows' values by an index | 768 | 146 µs, 143 µs | 149 µs, 145 µs | 29.2 µs |
| 1,000 rows' values by an index | 768 | 2,587 µs, 2,526 µs | 2,554 µs, 2,540 µs | 29.2 µs |
| 100 rows' values by an index | 4,096 | 1,124 µs, 1,058 µs | 1,187 µs, 1,042 µs | 159.4 µs |

The client's own work is in every statement's figure, which favours H5. The
same value carried today as a literal, a `bytea`'s hexadecimal, costs an
`INSERT` 8 µs more at 768 and 42 µs more at 4,096 on tmpfs: the road is the
engine's, and a vector's digits are dearer than hexadecimal's.

**Reading.** The NVMe's column is mostly the wait for a sync, which a
transaction of several writes, a group commit and a `relaxed` one share or do
not make; the literal's cost is the core's, held, and shared with nobody. So
**H5 is refuted for a write from 768 dimensions**. It stands at 128, and for a
search, where the literal is about a fifth of reading 100 rows' values and one to
two hundredths of reading 1,000.

**Q5, re-proposed** `[design]`. **A hole's value stays the literal it spells,
and the bytes are that literal already parsed**, kept beside it; its text is
made only where something asks for it. So EA-R1's rule holds to every observer
and the render, the lexing and the parse are left out where a vector column
takes the value. `BindKept` (`src/server/kwp_session.cpp:256`) leaves the `?` in
the dispatched text, as it does today for a string no literal spells. What S2
owes, each `[quiet-wrong]` but the last:

1. **One gate** for both roads: N, each element finite, a negative zero stored as
   zero.
2. **A consumer that is no vector takes the text**: bound into a `varchar`, the
   value is stored as `'[1,2]'` on both roads, which one it is depending on
   whether another parameter is NULL. In an expression the hole is typed as the
   string literal it is, at `LiteralType` (`set_expr.cpp:329`), `CoerceInto` and the
   rebinding of holes (`:2441`), or `SET v = ?` is refused outright.
3. **The argument stream takes the text** (`BoundStatement::arguments`,
   `src/parser/kept_parse.cpp:368`), so the argument hash and an administrator's
   `ARG(k)` see one value on both roads. Neither is asked of every statement.
4. **The query layer reads the text again** where the native compile of a kept
   `SELECT` declines it (`command_dispatcher.cpp:16012`): with a `?` there its
   grammar refuses what the literal's would answer, so that fallback is handed
   the text with the literals in it. Loud, and a refusal that depends on the road.

`include/kds/parser/kept_parse.hpp` says at EA-R1 and at `HoleValue` what a hole
carries, and is amended by name. A bind holding a NULL, and a statement whose
parse is not kept, take the text path as today, so `LiteralOf` has its arm as
well. S2 runs one corpus through both roads.

Sizes: a frame is 16 MiB (`include/kds/wire/kwp.hpp:59`), so an `INSERT` of
4,096 dimensions holds about 320 rows as literals, and the load stream's
batches about 1,000.

**The kernels on this host**, the order's probe, unfused and fused, 256
vectors of 768 dimensions: scalar 175 ns, SSE2 46 ns, AVX2 35.6 ns, AVX2
fused 35.3 ns; the unfused three the same bits on all 256, the fused
differing on 46. This CPU has no AVX-512. H4 is S3's to read.

## 5. What the stages take from this

- **S1**: §3's `len`, the width arm first; the kind, its family and the saved
  statistics' bound; the one no-order predicate; §2.3's refusals; its rows of
  §2.2. R1's cells are the nine's and those rows'.
- **S2**: its rows of §2.2; the kept bind by bytes, §4's four points.
- **S3**: N asked of both arguments in `ResolveCall` and in the layer; the
  Cabin over a distance refused. The native slice counts a walk's own pages
  (`src/exec/step_vm.cpp:2127`, `:2563`) and no var-heap page (R8).
  **Recommendation**: no NEON kernel until a host can run R2's corpus on it.
  Basis: an AArch64 build answers the same bits by the scalar. Trade-off: some
  four times the time there.
- **S4**: the gather's sample of an in-row vector sorts cells of up to 4,095
  bytes; harmless to an answer, and read if the boundary's cells show it.

## 6. Not read, not measured

- AArch64, AVX-512 on this host, and any kernel inside a statement.
- The kept write slots and captured plans against a `kVector` literal: read by
  their headers, to be driven by S2's cells.
- The literal's cost on an E core, and under other sessions' load.
- The server CPU figures in the probes' output come in 10 ms ticks: over 100
  executions they resolve nothing below 100 µs, and no reading above uses them.
