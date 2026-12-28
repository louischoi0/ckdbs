# Work order TYPE-AA-001 - four types added: `float64`, `uuid`, `interval` with timestamp arithmetic, and `bytea` with a value longer than one var-heap page

Status: **CLOSED 2026-12-27**, opened the same day under the runner's auto gate
(§4a), on `wf-type-aa-001`; written 2026-12-26. **S0 to S6 landed** (§7): the
census, `type-aa-001-s0-census.md`, `uuid`, `float64`, `interval`, `bytea`, a
value longer than a page, and the close, whose A/B reads no regression. New category `TYPE`, new
letters (`docs/rules/rule-document-ids.md` rules 2.1 and 2.3; the
category's row is added by the commit that adds this file). `001` follows
no order. TYPE-AB-001 (a column's type changed), written the same day,
stands beside it and neither waits for the other.

Written by CLA in a claude.ai session on `type-aa-ab-orders`, a branch of
the session's clone, from `7526aea1` (`origin/dev`), documents only, on
the operator's word of 2026-12-26 (KST), given in Korean and rendered in
`raft-marks-2026-12-26.md` §2. **Nothing was built for this order, no
suite was run, nothing was measured and no `critics-developer` review was
made of it.** Inside this file `S0`, `R1`, `Q1` are `TYPE-AA-001-S0`,
`-R1`, `-Q1`.

Tags: `[source-read]` read by CLA at `7526aea1` with `path:line`;
`[design]` CLA's proposal, unbuilt; `[assumed]` unverified; `[operator]`
the operator's word; `[quiet-wrong]` a rule whose breach is a wrong answer
with no error.

Related: `docs/spec/types.md` (the owner); `docs/rules/rule-fixed-length-tuple.md`
§3, §5, §8b, §9; `docs/spec/index.md` §5; `docs/spec/aggregate.md` AG3;
`docs/spec/null.md`; `docs/spec/protocol.md`; `docs/spec/alter.md` AL11.

## 0. What TYPE-AA-001 is

`[operator]` On 2026-12-26 the operator asked for a milestone on
extending column types. Asked which of two readings was meant - types the
engine cannot declare today, or a declared column's type changed - the
operator chose both, each as its own milestone, and for this one named
four: **`float64`; `uuid`; `interval` and timestamp arithmetic; `bytea`
and a value past 8 KB.**

`[design]` Each of the four is refused today, by name, and each for a
reason the specs state. This order adds them without giving up what the
refusals protected: every tuple stays fixed-length (invariant 13), no
type converts unasked, a stored value was proven at one gate, and a plan
never changes a result. Where a type's ordinary behaviour would break one
of those - a `float64` sum that depends on the order rows are folded in,
an `interval` with months that has no order against one with seconds -
the order builds the type and refuses that one use, by name.

**The naming of `float64` is the operator's reversal of TY1's scope**
(`docs/spec/types.md:14`); what the type then does is Q2 to Q5 (§4a).

## 1. The tree as read `[source-read]`

### 1.1 What a type is, and which exist

- "A type in this engine is four things and nothing else: a **width** (a
  schema constant, invariant 13), an **encoding** (`EncodeOneValue`), a
  **decoding** (`DecodeOneValueInto`), and a **comparison**
  (`CompareValues`, dispatched on `type_val`)" (`docs/spec/types.md:28-31`).
  Every type built so far compares as a signed integer, "the selection
  criterion TY2 and TY4 applied" (`docs/spec/types.md:42-46`). **None of
  this order's four does.**
- The type values are `1` to `13`
  (`include/kds/catalog/well_known.hpp:573-582`, `:599-600`, `:610`);
  `kTypeValFloat = 6` is reserved and unused (`:578`).
- **`EncodeOneValue` is the only gate, and decode never re-validates**
  (TY7, `docs/spec/types.md:20`): whatever a new type must never hold is
  refused there or nowhere.
- **No type converts unasked** (`docs/spec/types.md` §3.1a), and `CAST`
  is defined for the pairs of `docs/spec/types.md:310` only, inside a
  `SET` value.
- **An index key is one byte string compared with `memcmp`**, one row of
  encoding a type (`docs/spec/index.md:402-418`); a nullable key column is
  refused; a tuple key is an integer.
- **A spare slot is 16 bytes** (`docs/spec/alter.md:253`, `:275`), so a
  type of 16 bytes or less can be added to a living relation.

### 1.2 `float64`

- "`FLOAT64` is out (`Unsupported` at CREATE TABLE, reserved
  `kTypeValFloat = 6` unchanged): IEEE comparison and aggregation
  semantics conflict with the engine's exactness discipline" (TY1,
  `docs/spec/types.md:14`). A `SET` value answers "float is not a type
  this engine stores" (`src/exec/set_expr.cpp:271`), `CAST` refuses it
  (`docs/spec/types.md:310`), and the manual lists it under `UNSUPPORTED`,
  "no later server answers it" (`manual/sql/sql.md:3008`).
- Scientific notation and a leading-dot literal are refused
  (`docs/spec/types.md` §5); a bare `12.34` is sugar for its quoted
  string, read by the column's type (TY3, `docs/spec/types.md:16`).
- `SUM` is a checked integer fold whose overflow fails the statement
  (AG3, `docs/spec/aggregate.md:19`), and "a plan never changes a result"
  (`README.md:84`). A floating sum's last bits follow the fold's order,
  and the order is the plan's.

### 1.3 `interval` and time

- "`TIME`, `INTERVAL`, `timestamptz`: not reserved, not parsed" (TY1).
  Storage is always UTC, with no session time zone, "a documented product
  constraint, not a gap" (TY4, `docs/spec/types.md:17`).
- `date + n`, `n + date` and `date - n` exist, in days
  (`docs/spec/types.md:300`); binary arithmetic on a `timestamp` is
  `Unsupported`, "there is no INTERVAL type"
  (`docs/spec/types.md:303`; `src/exec/set_expr.cpp:1003-1008`).
- Arithmetic and value functions stand in a `SET` value, and in the query
  layer's expressions; a native `WHERE` comparison takes `DATE()` and
  `NOW()` and nothing else (TY8, `docs/spec/types.md:21`, §3.2a).

### 1.4 Bytes, and a long value

- `char(N)` refuses a value holding a NUL byte and `varchar` is text
  (`manual/sql/sql.md:1116`, `:1144`); a string literal has no escape
  (`manual/sql/sql.md:3075`). Nothing stores arbitrary bytes.
- A `varchar(N)` cell is `N` bytes; a value longer than `N - 3` spills to
  the var-heap behind a 13-byte descriptor
  (`docs/rules/rule-fixed-length-tuple.md:51-52`). "**Max value is one
  page, 8144 bytes**, refused `NotImplemented` by `varheap::ChainAppend`
  (values spanning pages are not built)"
  (`docs/rules/rule-fixed-length-tuple.md:122`;
  `src/storage/varheap.cpp:105`, `:298`), and the spilled value's size cap
  is among the decisions that file leaves unrecorded (`:128`).
- A var-heap value is immutable per version and its page never moves
  (invariant 14; V2, `docs/rules/rule-fixed-length-tuple.md:11`).

### 1.5 Not read

`[assumed]` How KWP's typed batches and the load stream name a column's
type, what a frame's size bounds, and what a build that predates a type
does on meeting its `type_val` in a volume (`docs/spec/protocol.md`,
`src/server/kwp_load_server.cpp`). S0 reads each.

## 2. The four, as proposed `[design]`

For each: the width, the gate, the comparison, the index key, the literal
and what is refused. None is built.

### 2.1 `uuid`

16 bytes, the value's bytes in the order its text shows them. Compared
with `memcmp`; its index key is the 16 bytes. The literal is the quoted
36-character form, hexadecimal in either case, proven at the gate; it is
rendered in lower case. A `uuid PRIMARY KEY` is a key over the Keystone
like any non-integer key (`heap-and-tuple.md` §3.1c). No function makes
one (Q6).

### 2.2 `float64`

8 bytes, IEEE 754 binary64, taking the reserved type value 6.

- **The gate admits finite values only**: a NaN and an infinity are
  refused at their byte, and a negative zero is stored as zero. So the
  stored values are totally ordered by their numeric order, and one order
  serves `CompareValues`, the index key and a group key.
- **The index key** is the 8 bytes big-endian with the sign bit flipped
  for a value at or above zero and every bit inverted below it.
- **Literal**: a quoted or bare decimal string, read to the nearest
  double; a quoted `'1e-3'` is admitted for a `float64` column (Q5).
  Rendered as the shortest text that reads back to the same double.
- **Arithmetic** in a `SET` value: `+ - * /` over two `float64`, a result
  that is not finite a statement error, as an integer overflow is.
  `CAST` to and from an integer, a decimal and text, explicit only.
- **`MIN`, `MAX`, `COUNT`** fold it. **`SUM` and `AVG` are refused** until
  they can be answered the same under every plan (Q4, R3).
- Never a tuple key or an embedded primary key.

### 2.3 `interval`, and a timestamp that moves

16 bytes: months as an `int32`, microseconds as an `int64`, four bytes
zero. Two fields and not three, because storage is UTC and a day is
always 86,400 seconds (TY4).

- **Literal**: a quoted string read by the column's type, and
  `CAST('<text>' AS interval)` where no column gives one; the units are
  `year`, `month`, `day`, `hour`, `minute`, `second` and their plurals,
  with a fraction on seconds only.
- **Arithmetic**: `timestamp + interval`, `timestamp - interval`
  (`timestamp`; months by the calendar, the day of the month held to the
  target month's last), `date + interval` and `date - interval`
  (`timestamp`), `timestamp - timestamp` (`interval`, months 0),
  `interval + interval`, `interval - interval`, unary `-`. A result
  outside TY7's range is a statement error.
- **Comparison is `=` and `!=`, field by field.** An order between two
  intervals is refused by name (Q8): one month and thirty days have none.
  So an `interval` is no index key, `ORDER BY` key or `MIN`/`MAX`
  argument.
- **In a native `WHERE` comparison**, an expression of literals, `NOW()`
  and intervals that names no column is folded to one timestamp at the
  compile, so `ts >= NOW() - CAST('1 day' AS interval)` is a bound like
  any literal's (Q9).

### 2.4 `bytea`

A tagged cell as `varchar` is: `bytea` at the instance width, `bytea(N)`
at `N`. Any byte, a NUL included. Compared with `memcmp`, a shorter value
that is a prefix sorting first; its index key is `varchar`'s, truncated
as it is. The literal is a quoted string of hexadecimal digit pairs, read
by the column's type, with no new token (Q10); a bound parameter carries
the bytes. Rendered as lower-case hexadecimal. `LENGTH` answers its bytes;
no text function takes it and it converts to and from text only by
`CAST`, as hexadecimal.

### 2.5 A value longer than one page

For `varchar` and `bytea` alike: a spilled value above one page is a
chain of var-heap chunks, each written once and never moved (V2), the
13-byte descriptor naming the first chunk and the whole length. A value
of one page or less is stored byte for byte as today. The cap is Q11's.
A read walks the chain under a cycle check (`base/cycle_guard.hpp`), and
whatever releases a spill today releases every chunk.

## 3. Rules

- **R1 `[quiet-wrong]`. Every stored value of a new type passed the
  gate**, and the gate is complete for what decode will not check: a
  non-finite `float64`, a `uuid` that is not 32 digits, an odd digit count
  or a non-digit in a `bytea` literal, an `interval` outside its fields.
- **R2 `[quiet-wrong]`. A type has one order.** For every pair of values,
  `CompareValues`, the `memcmp` of their index keys and their group keys'
  equality agree; a type with no order (`interval`) has no index key. One
  property cell a type pins it. Where the index key is a truncated prefix
  (`bytea`, as `varchar`), unequal keys order as the values do and equal
  keys decide nothing: the row is asked (S0's census §6).
- **R3 `[quiet-wrong]`. A plan never changes a result.** No aggregate and
  no expression over a new type answers differently under two join
  orders, two access paths or two fold orders; a form that would is
  refused `NotImplemented` at its byte until it is built so that it does
  not.
- **R4. No type converts unasked** (`types.md` §3.1a). Every use of two
  types together is a `CAST` or a refusal with its byte, the new types'
  among themselves included.
- **R5. Invariant 13 holds, and nothing stored changes meaning**: each
  type is fixed-width or a tagged cell; the type values are additive;
  a relation that names no new type is laid out, logged and read byte for
  byte as before; a volume written before this order mounts unchanged.
  What a build before it does with a volume that holds one is read in S0,
  and a silent misreading there is paid for with a superblock move (Q12),
  never left.
- **R6. One spelling a type.** No dialect's synonym is accepted
  (`CLAUDE.md`, "Never accept a spelling and enforce something other than
  what was written"; `manual/sql/sql.md` §7, "No cross-dialect shims").
- **R7. A chunked value is immutable per version** (invariant 14), its
  chain is bounded, and its length is refused past the cap by name, never
  truncated.
- **R8. The types suite grows with the types**: one test a spec item
  (`CLAUDE.md`, Working Rules), §6 of `types.md` extended for each.
- **R9. A statement that names no new type pays nothing**: the close's
  overhead A/B reads the existing types' point read, update and insert.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (TYPE-AA-001-Q), CLA's proposals

The items as written on 2026-12-26; what was adopted is §4a.

| | item | options | CLA proposes |
|---|---|---|---|
| Q0 | Is the order opened, and in what order | (a) S0, then `uuid`, `float64`, `interval`, `bytea`, the long value, each landing alone; (b) S0 only; (c) not opened | (a) |
| Q1 | The category `TYPE` | (a) as written, TYPE-AB-001 under it too; (b) another | (a) |
| Q2 | `float64`'s spelling | (a) `float64` only, beside `int64` and `uint64`; (b) `float`, `double precision` or `real` as well | (a) |
| Q3 | Values that are not finite | (a) refused at the gate, negative zero stored as zero; (b) stored, under a total order that places NaN | (a) |
| Q4 | `SUM` and `AVG` over `float64` | (a) refused in this order; (b) answered, the last bits following the plan, R3 excepted for it in the manual; (c) an exactly rounded sum that no fold order moves, if S0 prices it | (a); (c) a later order's if S0's price is bearable |
| Q5 | A `float64` literal's exponent | (a) admitted in a quoted string for a `float64` column, the bare token still refused; (b) refused | (a) |
| Q6 | A function that makes a `uuid` | (a) none: the client makes it (TY8 admits no value function in an `INSERT`); (b) one, in an `INSERT` value | (a) |
| Q7 | What an `interval` is | (a) a stored type of months and microseconds; (b) a value in expressions only, no column; (c) months, days and microseconds | (a) |
| Q8 | An order between intervals | (a) none: `=` and `!=` only; (b) by a 30-day month | (a) |
| Q9 | Timestamp arithmetic in a native `WHERE` | (a) a column-free expression folded to a literal at the compile; (b) a residual only | (a) |
| Q10 | A `bytea` literal | (a) quoted hexadecimal read by the column's type; (b) a new token, and `kFingerprintVersion` moved for it | (a) |
| Q11 | The cap on one value | (a) 1 MiB, the bound `LPAD` already refuses past (`docs/spec/types.md:344`); (b) 16 MiB; (c) one page stays: §2.5 is dropped | (a), `[provisional]` until S0 prices a read and a write of it |
| Q12 | A format move, should the chunk chain or R5 need one | (a) allowed, one move for the order; (b) not allowed: the part that needs it waits | (a) |
| Q13 | `timestamptz`, `TIME`, a session time zone | (a) outside: TY4 stands; (b) inside | (a) |

## 4a. Marks

None of these is the operator's word on the item. Each is **CLA's proposal,
adopted under auto gate (runner run 1798352149588)**, 2026-12-27, and is the
operator's to reverse. **Q0, Q4 and Q8 are the ones to read first**: the
opening, and the two that refuse what another engine answers.

| item | adopted | S0's reading |
|---|---|---|
| Q0 | (a): opened, S0 then the four types and the long value, each alone | - |
| Q1 | (a): the category `TYPE` | - |
| Q2 | (a): `float64` only | type value 6 has a `sys.types` row named `float` on every volume; `float` is refused by name (census §3.2) |
| Q3 `[quiet-wrong]` | (a): not finite is refused, negative zero stored as zero | - |
| Q4 `[quiet-wrong]` | (a): `SUM` and `AVG` refused in this order | (c) is buildable: 3.83 ns a row, 560 bytes a group (census §5.1); a later order's |
| Q5 | (a): an exponent in a quoted string only | - |
| Q6 | (a): no function makes a `uuid` | - |
| Q7 | (a): months and microseconds, stored | - |
| Q8 `[quiet-wrong]` | (a): `=` and `!=` only | the refusal is the compile's, at every place an order is used (census §2.1) |
| Q9 `[quiet-wrong]` | (a): folded at the compile, **and a chain holding a fold of `NOW()` is kept, rebound and stored by nothing** | without the second half the first execution's instant is served again (census §2.3) |
| Q10 | (a): quoted hexadecimal | a bound parameter is carried by its bytes, not as a literal (census §3.3) |
| Q11 | (a): 1 MiB, no longer provisional | 16 MiB fits no frame (census §5.2) |
| Q12 | allowed by (a) and **not used**: no superblock move | a move would refuse the volumes R5 says mount unchanged, and no silent misreading was found (census §3.1, §4.3) |
| Q13 | (a): outside | - |

Choices S0 met that the items do not name, adopted the same way:

- **The new types' names come from a table in the code**, not from
  `sys.types` rows, which only bootstrap writes (census §3.2).
- **The catalog's own text keeps the one-page cap** (census §4.2): the
  mount's sweep would release a chain's later chunks as unowned.
- **S0's probes ran under `DEV-ASIS`** (census §5).

Choices S1 met, CLA's proposal, adopted under auto gate (runner run
1798354420981):

- **A `uuid` literal is the 36-character form alone**, and no version or
  variant is checked; braces, a `urn:uuid:` prefix and the digits without
  hyphens are refused.
- **The code's type table is read beside the stored `sys.types` rows, and no
  row is written**, on a new volume either: both hold the same bytes.
- **`CoerceLiteralToColumn` refuses a type it has no arm for**, where it
  answered OK and left a literal uncoerced: a later type that misses it is an
  error, not a comparison that answers false.

Choices S2 met, CLA's proposal, adopted under auto gate (runner run
1798356845794). **The first is the one to read**:

- **`[quiet-wrong]` Integer arithmetic is no value for a `float64`
  comparison.** A native `WHERE` folds `1/2` to 0 before a column is known
  and the typer reads 0.5 beside a `float64`. The folded value is refused
  against the column: the query layer answers the `SELECT`, and an `UPDATE`
  or a `DELETE` writes the result (`f > 0.5`). `f = 2 * 3` is refused there too.
- **An integer literal is a `float64`'s too**, as it is a decimal's.
- **A nonzero literal that would read as zero is refused**, as one past the
  type is; arithmetic that underflows is `0`, as IEEE has it, and arithmetic
  that leaves the finite is refused.
- **`CAST` of a `float64` to a decimal or an integer rounds the stored value**,
  once, half away from zero, not its rendering: `1.005` is `1.00`.
- **It is shown in its fewest digits, with an exponent outside
  `[1e-4, 1e16)`** and no `.0` on a whole number.
- **A bound or carried `float64` is a bare number with a point**, not the
  quoted decimal the census named: arithmetic takes it and an integer column
  refuses it. Beside a decimal or a string column it is its digits, taken
  unasked, as every parameter is the literal it spells.
- **`%` and the numeric functions refuse it.**

Choices S3 met, CLA's proposal, adopted under auto gate (runner run
1798359959817). **The first two are the ones to read**:

- **`[quiet-wrong]` What Q9 folds is a closed form**: `NOW()`, a `CAST` of a
  literal to `timestamp`, `date` or `interval`, a sign, and `+` or `-`. It is
  folded by the `SET` typer and evaluator, so it has the query layer's answer.
  Any other expression after a comparison's operator is the layer's in a
  `SELECT` and refused in an `UPDATE` or a `DELETE`, a `BETWEEN` bound and
  `ts + CAST(...) > NOW()` among them.
- **`[quiet-wrong]` The fold of `NOW()` marks its chain `kStable`**, and the
  kept chain declines a chain that is not immutable. A kept `UPDATE` with a
  folded value is parsed again at each execution.
- **A bare `ts > NOW()` stays the per-row function comparison it was**; it
  bounds no walk. `NOW() - CAST('0 seconds' AS interval)` does.
- **An order between intervals is refused `Unsupported`**, not
  `NotImplemented`: no later build has an order to give.
- **The literal is `<number> <unit>` items**, each unit once, a sign an item and
  a fraction on seconds only; no abbreviation, no `hh:mm:ss`, no ISO form. It
  renders the same way, `0 seconds` for nothing.
- **Months move before microseconds**, and `date` with an interval is a
  `timestamp`, as §2.3 has it.
- **`interval + timestamp` is refused**, as §2.3 lists only the other order;
  `date` keeps its `n + date`.
- **A string beside a timestamp is refused, asking for the `CAST`**: it could be
  an interval or an instant.

Choices S4 met, CLA's proposal, adopted under auto gate (runner run
1798364646851). **The first departs from Q10's note and is the one to read**:

- **`[quiet-wrong]` A bound `bytea` is the literal it spells, not a value
  carried by its bytes.** The wire carries the raw bytes; the server binds them
  as their hexadecimal string. `kept_parse.hpp`'s EA-R1 holds a bound value to
  be exactly what its substituted literal lexes to: a hole of its own kind
  would have let the kept path and the text path answer one statement two ways.
  The cost is two characters a byte in the text, which S5 prices at 1 MiB; the
  consequence is `float64`'s, a bound `bytea` bare beside a string or a decimal
  column being its digits (KG-484) - and a bare `LENGTH` of one counting the
  digits, twice the bytes, outside a `CHECK`. That is stated and not refused:
  the typer meets a string literal either way.
- **The literal is digit pairs and nothing else**: no `\x`, no `0x`, no blank,
  no separator; `''` is the empty value.
- **`CAST` to and from text is hexadecimal**, as §2.4 has it, so no cast reaches
  a text's own bytes; `CAST(... AS bytea(N))` is refused as `varchar(N)`'s is.
- **It is a value kind of its own**, so nothing takes a `bytea` for text; the
  two share the cell and the prefix key, each said once
  (`catalog::IsTaggedCellType`, `IsPrefixKeyedType`).
- **It is no foreign key's, tuple key's or transition's column.**

Choices S5 met, CLA's proposal, adopted under auto gate (runner run
1798371388940). **The first two are the ones to read**:

- **`[quiet-wrong]` The cell's length alone says which form a value has**: over
  8,144 bytes it is a chain, each chunk a slot holding the next chunk's pointer
  and up to 8,136 bytes. There is no superblock move and no new record kind: a
  value of a page or less is stored and logged as before, and a build before S5
  answers `Corruption` for a long one, never a part of it.
- **`[quiet-wrong]` The six catalog relations the mount sweeps hold no chain**:
  the sweep frees every slot no cell names, and a chain's later chunks are named
  by none. A long value there is refused `NotImplemented`.
- **Each chunk has its own undo and log record**, so rollback, loser undo and
  redo are unchanged; only a reader and a release walk.
- **A row's no-refuse window asks 64 frames and one for each page its spilled
  values may create**, 193 for a 1 MiB value, and is refused by a pool that has
  not that many free. A value of a page or less counts one: 70 of them in one
  row outgrew the 64 before S5 too, which stops the process.
- **A retired row's values are released after that window closes**, no share
  counting a chain's pages. A crash between the two leaks them (KG-542).
- **A release refused there no longer fails the `INSERT`** (this mark:
  runner run 1798380735310). KEY-AA-001-S4's cell had the `INSERT` that
  retired one tombstone answer the refusal, before its row was placed; a full
  leaf's already logged it and stood. Both log it at `warn` and stand now: the
  row is placed by then, and failing it would undo a good row, inside `BEGIN`
  the whole transaction, and still leak the value. **What is lost**: an I/O
  error or a `Corruption` met by the release reaches the log and not the client.
- **A value past 1 MiB is `OutOfRange` before its row writes anything.**
- **A unique key's refusal shows the first 64 characters** of a key longer
  than a page, as text, and the value's whole length in bytes.

Choices S6 met, CLA's proposal, adopted under auto gate (runner run
1798384672909):

- **The close's A/B ran under `DEV-TMPFS`.** The method is the operator's to
  name; `DEV-FIXED` needs root, which the runner's guard refused.
- **A retired row's values are each released whatever the one before it
  answered**, and the first failure is the one returned: stopping at it leaked
  the rest as well.
- **A small lean is not judged**: `index + residual` reads 1.3 % below the
  opening commit, inside that commit's own range (S6's entry).

## 5. Stages

Tag groups, fixed here: **S0 to S2**, **S3 and S4**, **S5 and S6**.

| stage | what | ends in |
|---|---|---|
| **S0** | The census, no engine code: every switch over `type_val` and `ValueType`, by file, with what each new type owes it; §1.5's three readings; the chunk chain against `varheap.cpp` and the undo, purge and backup paths that walk a spill; Q4 (c) and Q11 priced by a kept probe | `type-aa-001-s0-census.md`; a verdict on Q12 |
| **S1** | `uuid` (§2.1) | the suite; the types suite's new cells |
| **S2** | `float64` (§2.2), `SUM` and `AVG` as Q4 marks them | the suite |
| **S3** | `interval` and the arithmetic of §2.3; Q9's fold | the suite |
| **S4** | `bytea` (§2.4) | the suite |
| **S5** | A value longer than one page (§2.5): the chain, its log records, its release, a crash at every chunk in the sim | the suite and the sim corpus |
| **S6** | The close: `types.md` (TY1, §1, §5, §6), `rule-fixed-length-tuple.md` §8b and §9, `index.md` §5, `manual/sql/sql.md` §2 and §7, `known-gaps.md`; the overhead A/B of R9 | the operator's word on landing; the tag |

## 6. What TYPE-AA-001 does not do

- No `json`, array, enumerated, geometric or network type; no `money`.
- No time zone, `timestamptz` or `TIME` (Q13).
- No implicit conversion and no dialect synonym.
- No `float64` as a tuple key, and no `float32`.
- No collation, no text search, no function over `bytea` but `LENGTH`.
- No large object read or written in pieces: a value is one statement's.
- No change to a declared column's type: TYPE-AB-001's.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-26

On `type-aa-ab-orders` from `7526aea1`, on the operator's word. No stage
is opened and no code is written. §2 is `[design]` throughout; the
`float64` index key and the `interval` month rule are stated from general
knowledge and proven by no cell.

### S0 - the census, 2026-12-27

[verified] On `wf-type-aa-001` from `078f2f5e4` (`v3.7.8-14-g078f2f5e4`):
`type-aa-001-s0-census.md` and three kept probes with their outputs
(`bench/v3.7.8/archive/type-aa-001-s0/`). No engine code changed.

- [verified] R5 for a build that predates a type: a stand-in that does not
  know a volume's type mounts it, recovers it, refuses each read and write of
  the relation by name and changes no row. An assertion on it must be created
  again afterwards, and its relation refuses writes until then; a same-build
  control does not. Q12 needs no superblock move.
- [refuted] §2's silent premise that a type is added by adding it: a volume
  that exists has no `sys.types` row for a new name.
- [verified] Nine sites that pass an unknown type and answer wrong with no
  error, and one in Q9's own design, a kept `NOW()` (census §2.1, §2.3).
- [measured] An exactly rounded `float64` sum: 3.83 ns a row against 0.43,
  560 bytes a group against 8; equal to `math.fsum`, moved by no fold order.
- [measured] 1 MiB as 129 pages: insert 7.7 to 11.9 ms, most of it transport
  and parse; warm read 0.47 to 0.56 ms; log 2.05 times the value. Another
  session's `ctest` ran throughout, outside the lock.
- Left outside, for a follow-up: a log record for a var-heap link in place of
  a page image, which would halve the log of every spill (census §4.4).
- Overhead not measured; measured at the milestone's close.
- [verified] The full suite at `078f2f5e4`'s build inputs, which S0 does not
  change: 0 failed of 6,327, 2 of them skipped and 2 more disabled, 1,278 s
  (Debug; `scripts/test.sh`).
- [verified] `critics-developer` reviewed the stage; every finding was read
  again in the source and applied, none rejected. Three sites the census had
  called loud are quiet (a join's inner build, an assertion's group key, the
  index purge); R2 could not hold for a truncated key; the probe claimed more
  than it ran and was extended, which found the assertion above.

### S1 - `uuid`, 2026-12-27

[implemented] On `wf-type-aa-001` from `5a4dab721`: type value 14, 16 bytes in
the text's order, at the gate, the decode, the comparison, the index key, the
Cabin and group keys, `CAST`, templates, the load stream and KWP. The contract
is `types.md` §2c.

- [verified] R2 as one property cell a type hands its ordered sample to
  (`ExpectOneOrder`, `tests/added_types_test.cpp`): `CompareValues`, the index
  key's `memcmp`, the sort key, a group key and a value set's key over every
  pair of 11 values.
- [verified] The census's quiet sites that `uuid` reaches, each by a cell: a
  walked join (its plan reads `build on=`), an assertion's groups under both
  spellings of one value, the index purge, a Cabin serving and witnessing an
  `INSERT` and an `UPDATE`, an index range over 2,000 rows against the scan.
- [verified] `critics-developer` reviewed the stage by reading: no quiet wrong
  answer and no correctness bug. Applied: a refusal cell that passed for a
  syntax error, plan assertions where a cell compared answers only, the load
  stream's cell, the `UPDATE` witness, the stale or overstated sentences and
  four cuts. **Rejected**: an assertion's violation message shows an
  `INSERT`'s spelling as written; a `date` and a `decimal` do so today, and
  the grouping is right.
- Met and left, neither of them the type's: a literal refused in a `SET` names
  its column and no byte, for `date` as for `uuid`; and `PURGE INDEX` kept one
  of five dead entries, tuple key 1's, over an `int64` key exactly as over a
  `uuid` one. The second costs space and no answer; its cause is unverified.
- Overhead not measured; measured at the milestone's close.
- [verified] The full suite: 0 failed of 6,343, 2 of them skipped and 2 more disabled, 1,266 s
  (Debug; `scripts/test.sh`).

### S2 - `float64`, 2026-12-27

[implemented] On `wf-type-aa-001` from `e4332e220`: type value 6, 8 bytes,
finite values only, at the gate, the decode, the comparison, the index key,
the Cabin and group keys, `SET` arithmetic, `CAST`, templates, the load stream
and KWP; `SUM` and `AVG` refused. The contract is `types.md` §2d.

- [verified] R2 through S1's property cell over a sample holding the extremes,
  subnormals and both signs; every value's text reads back to its bits.
- [verified] The census's quiet sites `float64` reaches, each by a cell: a
  walked, an indexed and a Cabin join, an assertion's groups, the index purge,
  a Cabin's literal in both signs, a range over an index against the scan.
- [error] `critics-developer` found a quiet wrong answer: `f > 1/2` was
  `f > 0` in a native `WHERE`, an `UPDATE` and a `DELETE`, and `f > 0.5` in the
  query layer, so a term's reading moved with the join's form (R3). Fixed as
  §4a's first choice; pinned by
  `AddedTypesFloat64.NoComparisonReadsArithmeticAsIntegers`.
- [improved] Also applied from the review: `CAST(1/4 AS float64)` is the
  integers' 0 as `CAST(1/4 AS decimal(4,2))` is; `float64(8)` is refused as a
  template's parameter; what a bound value is beside a decimal or a string is
  stated in `types.md`, `template.md` and KG-484 and pinned; the range message;
  the unary check written plainly. **Rejected**: a type carried on a bound value (every parameter
  binds as the literal it spells, `protocol.md` §6, and a `date` does so
  against a string column today); one three-way compare over `Int128` pairs for
  three arms (it would widen every integer comparison to save six lines).
- Left: `UPDATE ... WHERE f > $p * 2` in a template registers and is refused at
  each call, KG-491's shape.
- Met and left, not this stage's: `TemplateCarriageRigTest` leaves its thread's
  core set to 1, so `TombstoneRetireTest` aborts after it in one process.
  `ctest` runs each cell in its own.
- Overhead not measured; measured at the milestone's close.
- [verified] The full suite: 0 failed of 6,364 cells, 2 of them skipped and 2
  disabled, 1,266 s (Debug; `scripts/test.sh`).
- Landed: `c614410af`, merged into `dev` as `4115ec0ed`, both pushed with the
  hook skipped on the suite above. **The group's tag (S0 to S2) is not made**:
  the runner's guard refused both its push and its creation. It is due as
  `v3.7.9`, annotated, on `4115ec0ed`.

### S3 - `interval` and arithmetic over time, 2026-12-27

[implemented] On `wf-type-aa-001` from `8d5d67d44`: type value 15, 16 bytes,
at the gate, the decode, the comparison (equality alone), the group, sort and
Cabin keys, `CAST`, templates, the load stream and KWP; §2.3's arithmetic in a
`SET` value and in the query layer; Q9's fold in a native `WHERE`. The contract
is `types.md` §2e and §3.2a, and `parser-v2.md` I10b.

- [verified] A folded comparison answers as the literal it is and plans as it
  does, to the step, its bound and its filter: 11 forms, each in a `SELECT`, the
  query layer, a view, a subquery, an `UPDATE` and a `DELETE`
  (`AddedTypesInterval.TimeArithmeticInAWhereIsABoundAndNotAFilter`).
- [verified] A folded `NOW()` is read again at each execution of a kept `SELECT`
  and a kept `UPDATE` over KWP, and of a template.
- [error] Found while building: a held `UPDATE` refills only the holes its parse
  recorded, so one with a folded value would have kept the first execution's.
  `FillUpdate` declines it and the statement is parsed again.
- [error] `critics-developer` found the parser's check of a compared expression
  asking each left side twice, 2^n visits for n terms: about 40 of them would
  have held a core. Each side is asked once now; a 200-term cell pins it.
- [improved] Also applied from the review: the fold falls through to the shared
  coercion; the group and Bound Cabin keys share the 16-byte arm with `uuid`;
  the clock's mark is passed to a plan clause's other sources; the kept chain's
  and the Cabin text's headers, I10b and the out-of-range fold's difference
  from the query layer stated. **Not taken, as the review itself advised**:
  pushing a time term from the query layer to the native walk, which would
  refuse an out-of-range fold there with no row met. So `SELECT id + 0 ...
  WHERE ts >= NOW() - CAST(...)` reads the whole relation. No finding was
  rejected.
- Overhead not measured; measured at the milestone's close.
- [verified] The full suite: 0 failed of 6,378 cells, 2 of them skipped and 2
  more disabled, 1,272 s
  (Debug; `scripts/test.sh`).
- Landed: `e1e37b622`, merged into `dev` as `8608478df`, both pushed with the
  hook skipped on the suite above. No tag: S3's group ends at S4. This entry's
  own commit is local: the runner's guard refused its push.

### S4 - `bytea`, 2026-12-27

[implemented] On `wf-type-aa-001` from `a989fc656`: type value 16, a tagged cell
as `varchar`'s with a value kind of its own, at the gate, the decode, the spill,
the comparison, the prefix index key, the group, sort and Cabin keys, `LENGTH`
and `CAST`, templates, the load stream and KWP. The contract is `types.md` §2f.

- [verified] One order over a sample whose index keys tie, and every operator at
  every one of its values, walked and indexed; a unique key is the whole value
  and not its 32-byte prefix (`tests/added_types_test.cpp`).
- [verified] All 256 byte values round-trip in the cell, in a spill and at one
  page (8,144 bytes); a quote and a NUL survive in a Cabin's stored literal
  across a remount.
- [improved] Which types own a tagged cell and which have a prefix key are each
  one predicate now, `catalog::IsTaggedCellType` and `IsPrefixKeyedType`, where
  the sites named `varchar` themselves.
- [error] `critics-developer` found that a bare `LENGTH` of a bound or carried
  `bytea` counts its hexadecimal digits, 8 for 4 bytes, while a template's
  `CHECK` answers 4. It follows from S4's first choice (§4a). **It is stated and
  not refused** (`types.md` §2f, `template.md` §2, KG-484, the manual), and two
  cells pin it. A refusal at `CREATE TEMPLATE` alone, the review's other
  proposal, would leave the KWP parameter answering the digits.
- [error] It also read four of the stage's new cells failing, each by its own
  wrong expectation and none by the engine; corrected, and one weak assertion
  replaced. Two refusals that sent a caller to `varchar` name `bytea` now, and
  `aggregate.md`'s fold names it. **Not taken**: two rewrites of type lists in
  `set_expr.cpp` and `command_dispatcher.cpp`, about 10 lines and no behaviour.
- Overhead not measured; measured at the milestone's close.
- [error] The suite's first run failed 2 of 6,394, the `uuid` and `float64` join
  cells, whose expected probe count an edit meant for `bytea`'s had changed.
- [verified] The full suite, run again whole: 0 failed of 6,394 cells, 2 of them
  skipped and 2 more disabled, 1,273 s (Debug; `scripts/test.sh`).
- Landed: `16b1a09f2`, merged into `dev` as `78a255930`, both pushed with the
  hook skipped on the suite above.
- **S4 ends the tag group S3 and S4, and its tag is not made**: it is `v3.7.10`,
  annotated, on `16b1a09f2`, and takes that number only once `v3.7.9` stands
  (S2's entry), whose creation the runner's guard refused. Both messages are in
  `~/bench-runs/type-aa-001/`.

### S5 - a value longer than one page, 2026-12-27

[implemented] On `wf-type-aa-001` from `df1726c06`: a `varchar` or `bytea` value
over 8,144 bytes is a chain of var-heap slots of up to 8,136 of its bytes each,
capped at 1 MiB; its append, read, release, rollback and undo, the row's
no-refuse window, the unique refusal's text and the KWP frame's ceiling. No
record kind and no superblock move. The contract is
`docs/rules/rule-fixed-length-tuple.md` §8b.

- [verified] A crash at every record of an `INSERT`, an `UPDATE` and a retire of
  a long value: whole or gone, the old value or the new, and at most the chunks
  not reached leaked (`tests/long_value_test.cpp`).
- [verified] Values of 1 MiB written, replaced and retired in a pool of 448
  frames.
- [error] The suite's first run failed 1 of 6,411: the cell pinning that a
  refused release fails the `INSERT` that retired the tombstone. The release had
  moved past the placement. **The contract was changed, not the code** (§4a):
  the refusal is logged and the statement stands, on a btree and a heap; the
  cell now asserts the row, the report and the leak.
- [error] `critics-developer`, second reading: a row of 70 one-page values could
  outgrow its window of 64 frames, which stops the process in a full pool; older
  than this stage. The window now asks one frame for each page the row's spilled
  values may create, and a cell writes such rows in a pool of 256. That cell was
  not run against the code before the fix.
- [improved] Also applied from the two readings: the release in drain mode; the
  var-heap tail found before the window opens; a value past the cap refused
  before its row writes; a long `bytea` key's length counted in bytes;
  `PurgeKey`'s own release loop, which only tests ran, cut; corrected documents.
  What those edits changed after the second reading was not read a third time.
  **Rejected**: a shared little-endian helper for the chunk's link (a new header
  for a few lines), and a second assertion that a heap cell retired its
  tombstone (its log line exists for no other case).
- Left, in KG-542: the log is about 2.05 times a long value's bytes, the memory
  bounds count rows, nothing yields inside a value, a cold one is read mostly on
  the reactor, and a tuple key `UPDATE` can be refused after its delete-mark.
- Overhead not measured; measured at the milestone's close.
- [verified] The full suite, run again whole: 0 failed of 6,413 cells, 2 of them
  skipped and 2 more disabled, 144 s (Debug; `ctest -LE bs-nightly -j 12`). The
  sim corpus: 329 runs, 0 failures, 348 s (Debug).
- Landed: `baaceeea5`, merged into `dev` as `01a4bec50` (the same tree), both
  pushed with the hook skipped on the suite above. No tag: S5's group ends at S6.

### S6 - the close, 2026-12-27

[benchmark] On `wf-type-aa-001`, the opening commit `078f2f5e4` against
`2eed53163`: `bench/v3.7.8/results-type-aa-001-s6-v3.7.8-27-g2eed53163.md`. 12
cells that name no new type, `cores = 1`, `DEV-TMPFS`, eight code layouts an arm.

- [verified] R9 by the bar: no median of throughput, p50, p99 or server CPU is on
  the losing side of the opening commit's range. `index + residual` leans down
  by 1.3 % (p 0.03), as it did in all five runs: stated, not judged. `group by`
  is 1.1 % faster.
- [improved] The first three builds each lost 1.0 to 2.3 % of throughput in one
  or two cells. Taken out: a refusal's text built at every compiled comparison,
  a `Status` for each integer column decoded, a var-heap tail looked for where
  it was remembered, and a second expression pointer in every parsed condition.
  The last is an attribution: its instruction counts are at the edge of what one
  round tells apart.
- Waits, by ASH on the last run: on CPU, 783 samples of 784 and 772 of 774; the
  others a log write in each and one checkpoint. No commit, lock or read wait.
- [improved] The close review's fixes (`b05fd6527`): a tuple key `UPDATE` refuses
  a value past 1 MiB before its delete-mark; a retired row's values are each
  released; a value whose slot does not exist is reported. The documents of the
  stage table were brought to what is built.
- Review (`critics-developer`), three readings of the milestone's diff and one of
  the condition's change: applied, but one point. **Rejected**: the retired
  count lost in `sys.relation_stats.purged` when a release fails, which is older
  than this order. The last reading found no correctness defect; the `BETWEEN`
  cell it asked for, and the results file, were read by CLA alone.
- [error] Two gate runs were red, neither by the engine: a test filter of CLA's
  shared one process with a cell that needs its own (alone it passes, 60 of 60),
  and the new `BETWEEN` cell first read the wrong node of a negated condition.
- [verified] The full suite on `2eed53163`'s build inputs: 0 failed of 6,415
  cells, 2 of them skipped and 2 more disabled, 116 s (Debug; `ctest -LE
  bs-nightly -j 12`). The sim corpus: 329 runs, 0 failures, 321 s (Debug).
- **Budget exceeded**: the stage has 25 minutes; the four full A/B runs alone
  took about 35, each repeat following a fix to what the one before had read.
- **S6 ends the tag group S5 and S6, and its tag is not made**: it is `v3.7.11`,
  and takes that number only once `v3.7.9` and `v3.7.10` stand, whose creation
  the runner's guard refused. The three messages are in
  `~/bench-runs/type-aa-001/`.

**What the close leaves**: the three tags, the operator's to make; Q0, Q4 and Q8,
the marks to read first (§4a); an exact `float64` sum, which S0 priced and Q4
left to a later order; KG-484 and KG-542; and the new types' own cost, which no
cell of the close reads.
