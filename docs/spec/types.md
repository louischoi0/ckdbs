# KDS Types — DATE, TIMESTAMP, DECIMAL, UUID, FLOAT64, INTERVAL, BYTEA, VECTOR (Specification)

**Status:** Official specification. `decimal` in its fixed-width forms,
`date`, `timestamp`, `uuid`, `float64`, `interval`, `bytea`, `vector(N)`, `char(N)` and `varchar(N)` are
declarable; the spelling `float` is refused at CREATE TABLE, naming `float64`. Consistent with
`docs/rules/rule-fixed-length-tuple.md` (invariant 13),
`docs/spec/parser-v2.md`, `docs/spec/aggregate.md`,
`docs/spec/heap-and-tuple.md`, `docs/spec/cabin.md`.

## 0. Decision Record `[CONFIRMED]`

| # | Decision | Choice |
|---|---|---|
| TY1 | Types | **`DATE`, `TIMESTAMP`, `DECIMAL(p,s)`** — all fixed-width, so invariant 13 is untouched. `UUID` is 16 bytes, ordered as its text is (§2c). `FLOAT64` stores finite values only, which gives it one order, and `SUM`/`AVG` over it are refused, since their last bits would follow the plan (§2d). `INTERVAL` is months and microseconds, equal or not and never ordered (§2e). `BYTEA` is any bytes in a `varchar`'s cell (§2f). `VECTOR(N)` is N `float32`, equal or not and never ordered, in the row or in the var-heap by its declaration (§2g). `TIME`, `timestamptz`: not reserved, not parsed |
| TY2 | DECIMAL representation | **Scaled int64**: the unscaled value in 8 bytes, `1 ≤ p ≤ 18`, `0 ≤ s ≤ p`. Comparison, grouping and SUM reuse the checked-int64 machinery verbatim (`aggregate.md` AG3). A variable-width numeric violates invariant 13 by construction; `p > 18` is a *separate type* (int128, 16 bytes — a different schema constant, so the two coexist), never a widening of this one: `decimal(p, s)` with `19 ≤ p ≤ 38` selects `kTypeValDecimalWide` at the one DDL site, and only that declaration does: `decimal128` is the type's name, never a spelling a declaration takes (§2a) |
| TY3 | Literals | **Quoted string literals** — `'2026-08-06'`, `'12.34'` — and a bare `12.34`, which is sugar for the quoted string of its spelling (§2). The column's `type_val` decides the interpretation. There is no decimal-point token and no date token beyond the fused `digits . digits`, and `kFingerprintVersion` did not move for either form |
| TY4 | Time encoding | `DATE` = **days since 1970-01-01, int32** (4 bytes). `TIMESTAMP` = **microseconds since the epoch, UTC, int64** (8 bytes). **Storage is always UTC**; there is no session time zone, no conversion, no `timestamptz` — rendering what UTC means locally is the client's act, and this is a documented product constraint, not a gap |
| TY5 | Value model | `DATE`/`TIMESTAMP` **reuse `AstValue` kInt** — the value *is* an integer; only its rendering differs, and rendering happens at the emission boundary (§3.3), not in the value. **A value that is no single integer adds a kind**: `kDecimal` carrying the unscaled int64 plus its scale (and `kDecimalWide` for the 16-byte type, §2a; `uuid` adds `kUuid`, §2c; `float64` adds `kFloat`, §2d; `interval` adds `kInterval`, §2e; `bytea` adds `kBytes`, §2f; `vector` adds `kVector`, §2g). One new kind per representation, not three, is what keeps every switch over `ValueType` from growing arms that behave identically |
| TY6 | Mixed-scale comparison | Column–literal: the literal is normalized **to the column's scale at compile time**, and digits beyond `s` are a positioned statement error — rounding a literal to make it match is a silent wrong answer. Column–column (a join residual): **same `(p, s)` only**; differing scales answer `Unsupported`. Rescaling under overflow semantics is not offered |
| TY7 | Validation | `EncodeOneValue` is the **only gate**: it parses `YYYY-MM-DD`, `YYYY-MM-DD HH:MM:SS[.ffffff]` and decimal strings, rejects out-of-range and malformed input as a positioned statement error, and range-checks against the type's width. The valid `DATE` range is **1900-01-01 .. 2999-12-31** and `TIMESTAMP`'s is its microsecond equivalent; outside is a positioned encode error. Decode never re-validates — stored bytes were proven at the gate, same principle the codec already runs on |
| TY8 | Value functions | `NOW()`, `CURRENT_DATE`, arithmetic on dates: **none in a predicate, a select list or an `INSERT` value** (AP-S4's `DATE()` and `NOW()` in a WHERE comparison and a compared value that is time arithmetic apart, §3.2a). A value function imports an evaluation-time question (once per statement? per row?) that "the query is the plan" has no slot for. **A `SET` value is the exception since BJ**, and the question has an answer there: `NOW()` and `CURRENT_DATE` are one value per statement (`StatementContext`), and date arithmetic is `date +/- days`, `date - date` and §2e's forms over a timestamp (§3.2b) |
| TY9 | Catalog | Purely additive `type_val`s: `kTypeValDate = 11`, `kTypeValTimestamp = 12`, `kTypeValDecimalWide = 13`; `kTypeValUuid = 14` (§2c); `kTypeValInterval = 15` (§2e); `kTypeValBytea = 16` (§2f); `kTypeValVector = 17` (§2g); DECIMAL and FLOAT64 reuse the reserved `kTypeValDecimal = 7` and `kTypeValFloat = 6`. No existing relation changes meaning. `(p, s)` persists **packed into `SysColumnRow::len`** (§4a): no format change, no version bump |

---

## 1. What a type is here `[CONFIRMED]`

A type in this engine is four things and nothing else: a **width** (a schema
constant, invariant 13), an **encoding** (`EncodeOneValue`), a **decoding**
(`DecodeOneValueInto`), and a **comparison** (`CompareValues`, dispatched on
`type_val`). Everything downstream — btree clustering, GROUP BY key
encoding, Cabin key matching, the probe memo, trail replay — consumes those
four and needs no per-type knowledge. The types here are designed to keep
it that way:

| type | width | on-disk | compares as |
|---|---|---|---|
| `DATE` | 4 | int32 LE, epoch days | signed int |
| `TIMESTAMP` | 8 | int64 LE, UTC micros | signed int |
| `DECIMAL(p,s)`, `p ≤ 18` | 8 | int64 LE, unscaled | signed int (same-scale, TY6) |
| `DECIMAL(p,s)`, `19 ≤ p ≤ 38` (named `decimal128`) | 16 | int128 as two LE uint64 halves | signed int128 (same-scale, same-width, §2a) |
| `UUID` | 16 | its bytes in the order the text writes them | those bytes, unsigned (§2c) |
| `FLOAT64` | 8 | IEEE 754 binary64 LE, finite, no negative zero | its number (§2d) |
| `INTERVAL` | 16 | microseconds int64 LE, months int32 LE, four zero bytes | equal or not, both fields (§2e) |
| `BYTEA`, `BYTEA(N)` | the cell's: the instance's, or N | a tagged cell, a longer value in the var-heap | its bytes, unsigned (§2f) |

All but `UUID`, `FLOAT64`, `INTERVAL` and `BYTEA` compare as signed integers, which means **every ordered structure in
the engine works on them unmodified**: a BTREE clustered on nothing new, a
`kRange`'s bounds, MIN/MAX through the existing int arm, first-seen group
keys encoding the int as they encode any int. This is not a coincidence; it
is the selection criterion TY2 and TY4 applied.

## 2. Grammar & DDL `[CONFIRMED]`

```
type ::= ... existing ... | DATE | TIMESTAMP | UUID | FLOAT64 | INTERVAL | BYTEA [ ( int ) ] | DECIMAL ( int , int )
```

`DATE`/`TIMESTAMP`/`DECIMAL` are type names in the DDL
position only — unreserved, like every keyword this parser matches, so
columns named `date` remain legal. `DECIMAL(p, s)` requires both arguments
(no `DECIMAL`, no `DECIMAL(p)` — a default scale is a silent decision about
someone's money); `p` and `s` outside TY2's bounds are positioned errors at
CREATE TABLE.

Value positions take **string literals** (TY3) and a bare `12.34`. The
rule is one sentence: **a bare numeric literal is the quoted string of its
spelling, exactly** — the lexer fuses `digits . digits` (both sides
mandatory; `12.` and `.5` are errors) into one token, the parser produces
the AstValue `'12.34'` would, and the fingerprint hashes the same argument
bytes, so the two spellings are one statement everywhere: one pattern_id,
one arg_hash, one meaning, one set of errors. No new `ValueType`, no new
coercion path, no carve-outs — a bare `1.5` into a varchar column stores
the string `1.5`, as the quoted form always did. There is no scientific
notation: `1e5` lexes as an integer and an identifier.

Fusing the token moved no stored `pattern_id` (digit-dot-digit parsed in no
production before), so `kFingerprintVersion` did not move
(`src/parser/fingerprint.cpp` at `kNumLit`, pinned by the golden corpus).

## 2b. `char(N)` and `varchar(N)` `[CONFIRMED]`

```
type ::= ... | CHAR [ ( int ) ] | VARCHAR [ ( int ) ]
```

Both take an **optional** single argument, which is why the grammar
brackets them and `DECIMAL`'s are not bracketed — a bare `decimal` is
refused because a default scale decides what a value *means*, and neither
default here decides anything.

**`char(N)` — a fixed cell of N bytes.** `char` alone is `char(N=1)`, the
standard's own default. Values are zero-padded to `N` and read back to the
first NUL; a longer value is refused naming `N`, and a value *containing*
a NUL is refused, because the type could not read it back as written.
Comparison is byte-wise over the unpadded value, so `'ab' <> 'ab '` — there
is no `PAD SPACE` collation, a divergence the manual states.

**`varchar(N)` — the tagged cell, with N as that column's width.** `N` is
this column's `kds.inline_cell_width`, in the same unit and validated by
the same `storage::CheckInlineCellWidth`, so `16 ≤ N ≤ 4096` and
`varchar(8)` is refused. **There is no second threshold and no second name
for one.** `N` is a width, not a length cap: a value longer than `N − 3`
spills to the var-heap exactly as it always has, and the only length
refusal is 1 MiB, the cap on one value
(`docs/rules/rule-fixed-length-tuple.md` §8b). A bare `varchar` takes the instance's width.
`ALTER … TYPE varchar(M)` over a `varchar` is refused: changing a cell's width rewrites
every row (`docs/rules/rule-fixed-length-tuple.md` §4).

**Neither costs a format event**, which is the point of putting both in
`len` — §4a's argument, reused unchanged: a `char`'s `len` is its width,
and a `varchar`'s is 0 for "the instance's" or the declared `N`. Reading 0
that way is what lets an existing file mount byte-identical. `DESCRIBE`
renders `char(8)` and `varchar(32)`, and a bare `varchar` renders **no**
width, because the instance's number is not a property of the column and
must not be reported as one.

The full rules: `docs/rules/rule-fixed-length-tuple.md` §4.

## 2a. The wide decimal `[CONFIRMED]`

TY2's separate type. **A type is still four things**: width 16 (int128,
two LE uint64 halves via explicit helpers — invariant 6, never a memcpy of
the builtin), the shared digit-walk parser at a 38-digit cap
(`10^38 − 1 < 2^127`; one template body serves both widths), an int128
comparison behind the same equal-kind/equal-scale contract, and a
hand-peeled rendering. Everything else is the narrow type's machinery:
coercion through `CoerceLiteralToColumn`, grouping/DISTINCT under a tag of
its own, `SUM`/`AVG` through an int128 accumulator beside the int64 one
(which is a product contract and does not widen), the Cabin key, and the
wire's 16 LE bytes with `(p, s)` in `type_mod`.

Four rules. **The declared precision selects the width at the one DDL
site**: `decimal(p ≤ 18, s)` is the 8-byte type, `decimal(19 ≤ p ≤ 38, s)`
the 16-byte one — one declaration selects exactly one type, by precision
and only by precision. `decimal128` is the wide type's name (its `sys.types`
row), not a declaration: the parser takes a type-argument list for
`DECIMAL`, `CHAR`, `VARCHAR` and `BYTEA` alone, so `decimal128(24, 6)`, in a column
or a `CAST`, is refused *"type 'decimal128' takes no arguments"*, and a bare
`decimal128` column is refused for having no precision or scale. DESCRIBE renders
the type a column *got* (`decimal128(24,6)`); that rendering is output only,
and the declaration that reaches it is `decimal(24, 6)`.
**Cross-width comparison is refused at compile** like cross-scale, and
must be: at run time the pair is a kind mismatch answering false per row —
zero rows wearing a right answer's shape. **`kDecimalWide` is a
`ValueType` of its own**, not a width flag on `kDecimal`, so every
consumer that reads `int_val` is surfaced by the compiler instead of
silently truncating; the value is `Int128FromHalves(dec_hi, int_val)`.
And **an integer literal that wrapped int64 is refused wherever `int_val`
is the value** — the wide arm reads the preserved digit text, and date,
timestamp, narrow-decimal, signed-integer and `bool` coercion refuse a
wrapped literal outright rather than coercing the value it wrapped to. A
`uint64` column reads the digits and refuses a literal outside
`[0, 2^64 - 1]` `OutOfRange` - compared, one answered false under every
operator, `!=` and `>` included - and a tuple key bounds a range or keys a lookup
only from a literal that did not wrap. Purely additive: no format
change, no version bump, one `sys.types` row (`decimal128`, oid 33,
type_val 13). `p > 38` has no representation and is refused.

## 2c. `uuid` `[CONFIRMED]`

16 bytes, fixed width, no type argument (`uuid(16)` is refused), **stored in
the order the text writes them**: the first two digits are the first byte.

**The literal is one form**: a quoted string of 36 characters,
`'123e4567-e89b-12d3-a456-426614174000'` - eight, four, four, four and
twelve hexadecimal digits with a `-` between the groups - in either case.
Braces, a `urn:uuid:` prefix, the digits without hyphens, blanks and an
integer literal are refused. No version or variant is checked: any 128 bits
are a `uuid`. **It renders in lower case**, so `'123E...'` and `'123e...'`
are one value under every key.

**It has one order, its bytes' unsigned order**, which is the order of the
rendered text. `<`, `ORDER BY`, `MIN`/`MAX`, `BETWEEN`, an index's entries
and `GREATEST`/`LEAST` read it (`base/uuid.hpp`); an index key is the 16
bytes themselves (`index.md` §5). The value is a kind of its own,
`ValueType::kUuid`, its bytes as two big-endian halves in `dec_hi` and
`int_val`, for §2a's reason: a `switch` over the kinds with no arm for it is
a compiler warning. A group key and a value set's key carry a tag of its own.

It is a key column of an index, a unique index or a `HEAP`'s `PRIMARY KEY`
(over a hidden Keystone, `heap-and-tuple.md` §3.1b), a `GROUP BY` column, an
assertion's `GROUP BY` column, a Cabin's column and a template's parameter
or carried value. It is not a tuple key (invariant 11), a foreign key's
column or a transition's. `SUM` and `AVG` over it are refused, as is every
arithmetic and text function; `COUNT`, `MIN` and `MAX` answer.

**Nothing converts it unasked** (§3.1a): compared with a string column it is
refused at the compile. `CAST` takes it to text and text to it (§3.2b).
**No function makes one**: a `uuid` is the caller's.

**A type's name is the code's.** `sys.types` rows are written by bootstrap
alone, so a volume that exists has none for a type a later build adds.
The catalog answers `uuid` from a table of its own (`kCodeTypes`,
`catalog.cpp`) beside the stored rows, on a new volume and an old one alike,
and `sys.types` shows it; no row is written, no format changes and
no superblock version moves. **A build that predates the type** mounts a
volume holding one and refuses, by name, each read and write of a relation
that has such a column. An assertion on such a relation that an older build
mounted enforces nothing afterwards and its relation refuses writes until
`DROP ASSERTION` and `CREATE ASSERTION`.

## 2d. `float64` `[CONFIRMED]`

8 bytes, IEEE 754 binary64, no type argument. The type value is 6, whose
stored `sys.types` row says `float`: `kCodeTypes` answers for that value in
the row's place, so the type is `float64` on every volume and the row stays
as it is. **`float64` is the one spelling**: `float` is refused
`Unsupported`, naming it; `real` and `double precision` are no types.

**`[quiet-wrong]` Only a finite value is stored, and never a negative zero.**
`AdmitFloat64` is the one door: a NaN and an infinity are `OutOfRange` and
`-0` is stored as `0`. So the stored values have one total order, their
numeric order, and equal numbers are equal bits: `CompareValues`, the index
key (`index.md` §5), the sort key, a group key and a value set's key agree
(`base/float64.hpp`). Decode checks nothing (TY7). The value is a kind of its
own, `ValueType::kFloat`, its bits in `int_val`.

**The literal** is a quoted string of decimal digits with an optional sign,
point and exponent (`'12.5'`, `'-1e-3'`), a bare `12.5`, or an integer
literal, read from its digits and **rounded once to the nearest double**. An
exponent stands in a quoted string only; `inf`, `nan`, hexadecimal and blanks
are refused. A magnitude past the type is `OutOfRange` at both ends, a nonzero
text that would read as zero included. In a predicate the literal is rounded as a stored one is,
so `f = 0.1` finds the row `0.1` was inserted into.

**It renders in the fewest digits that read back to the same value**, with
no fraction it has not (`0.1`, `-2.5`, `100000`), and with an exponent outside
`[1e-4, 1e16)` in magnitude (`1e+16`, `2.5e-05`).

**`SUM` and `AVG` over it are refused** `NotImplemented` at their byte,
`DISTINCT` and an expression of one included: a floating sum's last bits
follow the order its rows are folded in, which is the plan's, and a plan
never changes a result. `SUM(CAST(f AS decimal(p,s)))` is exact.
`COUNT`, `MIN` and `MAX` answer.

**`[quiet-wrong]` No comparison reads arithmetic as integers.** Beside a
`float64` the typer reads each literal as one, so `1/2` is 0.5 in a `SET`
value and in the query layer; a native `WHERE` folds a compared value's
arithmetic as integers before a column is known (`parser-v2.md` I10a), where
it is 0. So a folded value (`AstValue::computed`) is refused `NotImplemented`
against a `float64` column: the query layer answers the `SELECT` and hands no
such term to the native walk, and an `UPDATE`, a `DELETE` and a `CREATE CABIN`
are refused.

It is a key column of an index, a unique index or a `HEAP`'s `PRIMARY KEY`
(over a hidden Keystone, never embedded), a `GROUP BY` column, an assertion's
`GROUP BY` column, a Cabin's column and a template's parameter or carried
value. It is not a tuple key, a foreign key's column, a transition's or an
assertion's `SUM`. **Nothing converts it unasked** (§3.1a): against a column of
any other type it is refused at the compile. **A bound value is the literal it
spells** (`protocol.md` §6), a `float64` parameter's a bare number with a point:
beside a decimal it is that decimal, under `CAST(? AS decimal(p,s))` its
digits are what is rounded, and a `varchar` column stores them; an integer
column refuses it. Its arithmetic and its `CAST`s
are §3.2b's. What §2c says of a build that predates a type holds for it.

## 2e. `interval` `[CONFIRMED]`

16 bytes, no type argument: **months as an int32 and microseconds as an
int64**, then four zero bytes (`base/interval.hpp`). Two fields and not three:
storage is UTC (TY4), where a day is always 86,400 seconds, and only a month
has no fixed length. The value is a kind of its own, `ValueType::kInterval`,
its months in `dec_hi` and its microseconds in `int_val`.

**The literal** is a quoted string of `<number> <unit>` items apart by blanks,
each with its own sign and each unit once, in any order: `year`, `month`, `day`,
`hour`, `minute`, `second`, singular or plural, in either case. A fraction of
one to six digits stands on seconds only. `'1 day'`, `'-1 month 2 hours'`,
`'2.5 seconds'`. A year is twelve months, and a day, an hour and a minute are
their microseconds. An empty string, a bare number, a unit twice, an
abbreviation and `INTERVAL '1 day'` are refused; a field past its width is
`OutOfRange`. Where no column gives the type it is `CAST('1 day' AS interval)`.

**It renders** as the same items, largest unit first, each with its field's
sign and none that is zero: `'25 hours'` reads back `1 day 1 hour`, and an
interval of nothing is `0 seconds`. The rendering reads back to the same
value.

**`[quiet-wrong]` Two intervals are equal or they are not, and neither is the
greater.** One month and thirty days have no order. `=` and `!=` compare both
fields, so `'1 month' = '30 days'` is false and `'1 day' = '24 hours'` is
true. Every use of an order is refused `Unsupported` at its compile
(`exec::HasNoOrder`): `<`, `<=`, `>`, `>=`, `BETWEEN`, `ORDER BY`,
`MIN`, `MAX`, `GREATEST`, `LEAST`, and a key column of an index, a unique
index or a `PRIMARY KEY`. `SUM` and `AVG` are refused; `COUNT`, `DISTINCT` and `GROUP
BY` answer. It is a Cabin's column, an assertion's `GROUP BY` column and a
template's parameter or carried value, and no tuple key, foreign key's column or
transition's. **Nothing converts it unasked** (§3.1a); `CAST` takes it to text
and text to it.

**Arithmetic over time** (`[quiet-wrong]`; in a `SET` value, in the query layer, and
folded in a native `WHERE`, §3.2a):

| form | result |
|---|---|
| `timestamp + interval`, `timestamp - interval` | `timestamp` |
| `date + interval`, `date - interval` | `timestamp`, from the day's first instant |
| `timestamp - timestamp` | `interval` of no months |
| `interval + interval`, `interval - interval`, unary `-` and `+` | `interval`, field by field |

**The months move first, by the calendar, and the microseconds after them.**
A day of the month the target month has not is held to its last:
`2026-01-31` and one month is `2026-02-28`, and one month back from there is
`2026-01-28`. A result outside TY7's range, or a field past its width, is
`OutOfRange` at that row. Every other form is refused, `interval + timestamp`
and `interval * 2` among them. **A string beside a
timestamp is not read as an interval**: `ts - '1 day'` is refused, asking for
the `CAST`, since the string could as well be an instant.

What §2c says of a build that predates a type holds for it.

## 2f. `bytea` `[CONFIRMED]`

**Any bytes, a NUL included, in a `varchar`'s cell**: `bytea` at the instance's
`inline_cell_width`, `bytea(N)` at N, bounded by the same validator, N a width
and not a cap (§2b). A value past `N - 3` bytes spills to the var-heap, and the
longest is `varchar`'s, 1 MiB. The two types share the cell's code
(`catalog::IsTaggedCellType`). The value is a kind of its own,
`ValueType::kBytes`, so nothing takes one for text.

**The literal** is a quoted string of hexadecimal digit pairs in either case,
`'00ff'`, two digits a byte; `''` is the empty value. An odd number of digits,
a character that is no digit - a blank, a `-`, the `\x` or `0x` another
dialect writes - and an integer are refused, the refusal counting the character. **It
renders in lower case.** No token is new: the column gives the string its
type.

**`[quiet-wrong]` It has one order, its bytes' unsigned order**, a value below
every longer one it begins. An index key is its first 32 bytes, zero-padded,
as `varchar`'s is (`index.md` §6): two values may share a key, so equal keys
ask the row, and no `ORDER BY` of it reads an index's order. A `PRIMARY KEY` or a unique
index compares the whole value.

It is a key column of an index, a unique index or a `HEAP`'s `PRIMARY KEY`
(over a hidden Keystone), a covered column, a `GROUP BY` column, an assertion's
`GROUP BY` column, a Cabin's column and a template's parameter or carried value.
It is not a tuple key, a foreign key's column, a transition's or an
assertion's `SUM`. `COUNT`, `MIN` and `MAX` answer; `SUM` and `AVG` are
refused.

**Nothing converts it unasked** (§3.1a), text included. `LENGTH` answers its
bytes; `||`, `LIKE` and every other text function refuse it. `CAST` takes it to text
and text to it **as hexadecimal**, never as the text's own bytes:
`CAST('41' AS bytea)` is the one byte `A` is written with.

**A bound value is the literal it spells** (`protocol.md` §6): a `bytea`
parameter carries its raw bytes on the wire and binds as their hexadecimal
string, so any byte binds, a quote included, into every statement. Beside a
`varchar` or a decimal column it is therefore that string of digits, and
**`[quiet-wrong]` `LENGTH(?)` counts the digits**, twice the bytes, as
`LENGTH('0011')` does; write `LENGTH(CAST(? AS bytea))`. A template's `CHECK`
types its names, so there `LENGTH($p)` counts the bytes.

What §2c says of a build that predates a type holds for it.

## 2g. `vector(N)` `[CONFIRMED]`

**N `float32` numbers, N in `[1, 4096]` and always written**: a bare `vector` is
refused, as a bare `decimal` is. The value is its 4N bytes, little-endian, a kind of its
own, `ValueType::kVector`.

    vector(N)                 out of the row
    vector(N) OUT OF ROW      the same, said
    vector(N) IN ROW          N up to 1,023, and where the row still fits its page

- **The place is where the column's cell keeps the value.** In the row the cell is
  `max(16, 4N + 3)` bytes; out of it, 16, the value in the var-heap from four
  dimensions on (one to three fit the 16-byte cell itself). Both are the
  tagged cell of `rule-fixed-length-tuple.md` §3, so a row is one length (invariant 13).
- **`[quiet-wrong]` The place is on the column's row, never derived from N**
  (§4a): the default may move between builds, and a stored cell is the one its column
  was declared with. `DESCRIBE` and `sys.columns` therefore always write it, `vector(3) OUT OF ROW`.
  A view's column has no declaration and shows `vector`.
- **The default was measured** (`bench/v3.7.11/results-type-ac-001-s4-v3.7.11-136-g211d3401d.md`):
  in the row, an `UPDATE` of another column logs the vector in its before-image, 7 % of that
  statement's throughput at 64 dimensions and 15 % at 128. What the default gives up is a search's: in the row
  it is 1.1 to 1.2 times as fast with its pages in memory and 1.9 to 2.2 times with them on the drive
  (`bench/v3.7.11/archive/plan-af-001-s5/place.txt`).
- `ADD COLUMN` places one in a slot, out of the row; `IN ROW` is refused there. No
  `ALTER ... TYPE` changes an N or a place.

**The literal** is a quoted string, `'[0.1, -2, 3e-4]'`: exactly N numbers, blanks
allowed about them, each rounded once to the nearest `float32`. **The gate**
(`exec::AdmitVector`) is one for every road a value takes: each element finite, a negative zero
stored as zero, a number past the type's range, or a nonzero one that would read as zero, `OutOfRange`. It renders with no
blanks, in the fewest digits that read back to the same `float32`. No token is new: the
column gives the string its type.

**`[quiet-wrong]` Two vectors are equal or they are not.** `=` and `!=` compare two of one N,
by their bytes, which are their values' since the gate leaves one zero and no NaN; `IN`, `NULLIF` and a join's equality
ask the same. Two Ns are refused at the compile, and a stored length that is not the column's 4N is `Corruption`.
Every use of an order is refused `Unsupported` at its byte (`exec::HasNoOrder`, `interval`'s refusal), and
so is every use as a key (`VectorIsNoKey`): a key or covered column of an index, a primary, unique or foreign key, a
Cabin's key, a transition, an assertion's column, `GROUP BY`, `DISTINCT`, and `UNION`, `INTERSECT` and `EXCEPT`
(`UNION ALL` answers). `SUM` and `AVG` are refused; `COUNT` answers.

**Nothing converts it unasked** (§3.1a). `CAST` takes it to text and text to
`vector(N)`; no N becomes another.

**A bound value is its 4N bytes** (`protocol.md` §6). `[quiet-wrong]` Where a kept write gives it to a column whole - a
`VALUES` row's, but under `ON CONFLICT DO UPDATE`, or a `SET`'s - it goes as those bytes
(`KeptParse::TakesBytes`); everywhere else, and in a column of another type, it is the literal it
spells. Both roads pass the one gate and store the same bytes.

**The distances**: `l2_distance(a, b)`, `cosine_distance(a, b)` and
`inner_product(a, b)`, `kImmutable`, both arguments of one N, the answer a `float64`. Of two
untyped arguments one is written `CAST('...' AS vector(N))`.

- `l2_distance` is the square root of the sum of squared differences; `cosine_distance` is `1 - a.b /
  sqrt(a.a * b.b)`, the quotient held to [-1, 1]; `inner_product` is the product itself, larger being nearer.
- **`[quiet-wrong]` One specification, the same bits on every CPU** (`exec/vector_distance.hpp`): the
  sums run in `float32` over 32 lanes, element `i` in lane `i mod 32`, a multiply and then an add and never a fused one, the lanes folded in halves; what
  follows a sum is done once in `float64`. The kernels are scalar, SSE2 and AVX2, one source compiled per register width with contraction off, and the
  fastest the CPU has is chosen at start. **A kernel is added only where a host has run the corpus on it**, so an AArch64 build runs the scalar.
- **A refusal and never a number that sorts wrongly**: a sum past the finite is `OutOfRange`; a cosine
  with a vector of zeros, which has no direction, is `InvalidArgument`; one where either vector's sum of squares is below `float32`'s
  least normal number, `OutOfRange`. A NULL argument answers NULL.
- **Where they are called**: in a select list, an `ORDER BY`, a `SET` value and a `WHERE` comparison. A distance between a column and a text
  constant is the step chain's in any `WHERE`, and in the select list and the `ORDER BY` of an outermost `SELECT` that folds nothing, where one call
  named twice is one value a row. Any other form - two columns in a select list or an `ORDER BY`, a `CAST`, a `NULL`, a call inside an expression - is the query layer's,
  which holds every row its `WHERE` kept and gives its core back nowhere (`known-gaps.md` KG-558). In such a `SELECT` an unqualified `ORDER BY` name is an
  output's before a column's, as the layer reads it. `[quiet-wrong]` **A native sort whose keys hold a distance ends in the tuple key** ascending,
  each relation's in written order over a join, unless the statement wrote that key: the rows a `LIMIT` keeps are then one answer, whatever arm found them
  and whatever order a join ran in. The layer leaves ties to arrival. Under a `LIMIT` a row is asked of the sort's heap once its distances are computed and
  before its other columns are decoded (`Step::ask_columns`), so a text kept out of the row is read for the rows the heap took; over a join that is
  the last step's relation, and no statement with a subquery, relation past 64 columns or step leaving a trail does it. `ANALYZE` prints `distances=`,
  those computed, and a step's `vector_pages=`, the var-heap page reads of its vectors, a shared page once a value, beside `examined=` and `sorted=`. A locking read refuses one in its list or its `ORDER BY`, and an alias beside one. No Cabin keys on one.
- **A native walk's slice counts the vector pages it read** (`sched.md` §3): one as a leaf in a walk, one as a descent in an index step or a key
  loop.

What §2c says of a build that predates a type holds for it.

## 3. Semantics `[CONFIRMED]`

### 3.1 Literal coercion is a compile-time act

A predicate `WHERE price = '12.34'` against a `DECIMAL(10,2)` column
compiles to a comparison whose right side is **already the scaled integer
1234** — the string is parsed once, at compile, by the same routine
`EncodeOneValue` uses (one parser, two callers, zero drift). Per-row
evaluation is then an int64 comparison, which keeps the residual path on
the integer cost profile and lets the raw-byte residual optimization apply
to these types for free. The same holds for `'2026-08-06'` against a
`DATE` column. A literal that does not parse as the column's type is a
positioned error at compile, not a row-by-row false.

### 3.1a A comparison converts no type

W3's rule (§3.2b) holds for every comparison a WHERE, an `ON` or a
subquery predicate compiles, not only for a SET value. A pair the rule
refuses used to reach `CompareValues` as a kind mismatch and answer false
per row - `WHERE n = '20'` returned no rows and `DELETE` reported
`DELETED 0` - so it is refused at compile, `InvalidArgument` with the byte,
whether or not a row would have matched.

- **A literal takes the kind its column's encode takes**
  (`CoerceLiteralToColumn`): an integer column and `uint64` an integer
  literal, `bool` `0` or `1`, `char`/`varchar` a string literal. A bare
  numeric is the string of its spelling (§2), so `n = 20.0` is refused like
  `n = '20'`. `date`, `timestamp` and `decimal` keep the spellings §3.1 and
  §3.2a give them - a string, or an epoch integer for a date or a
  timestamp, or an integer for a decimal - `uuid` a string (§2c) and `float64` a string, a bare numeric or an
  integer (§2d), and `interval` and `bytea` a string (§2e, §2f), which are their own forms, not conversions (operator, 2026-10-13: the epoch integer stays). An integer
  outside a narrow column's width is not refused: compared by value it is
  simply false.
- **Two columns compare only inside one family** (`TypeFamilyOf`,
  `step_compiler`'s `CheckColumnsCompare`), for a column-column conjunct and
  for an outer column against a subquery's projected value: every integer
  width and signedness; a decimal of the same width and scale (TY6's
  `Unsupported`); `char` with `varchar`; a date with a date; a timestamp
  with a timestamp; a `uuid` with a `uuid`; a `float64` with a `float64`; an `interval` with an `interval`, under `=` and `!=`; a `bytea` with a `bytea`. **Integers compare by value** (operator, 2026-10-13,
  option (b)): `CompareValues` reads a `uint64` above `INT64_MAX` through
  its digits whichever side it is on, so an `int32` -1 is less than a
  `uint64` 5.
- **A catalog view takes the same literal rule** (operator, 2026-10-13).
  Each view declares its columns' types (`exec::CatalogView::column_types`):
  every integer a `uint64` and every string a `varchar`, the two kinds its
  builders emit. A literal is judged against the column before any row is
  read, so `sys.tables WHERE name = 5`, `oid = 'x'` and `oid = -1` are
  refused on a populated view and on an empty one alike.

### 3.2 DECIMAL arithmetic

**In a predicate, a select list or an `INSERT` value there is none** - no `+`,
no `*`, no expressions (the grammar has none there; §3.2a's time arithmetic
holds no decimal). **A `SET` value is an
expression** since BJ, and §3.2b states it. What exists everywhere else is
comparison (TY6) and aggregation: `SUM` over `DECIMAL(p,s)`
folds unscaled int64 through the checked adder and yields `DECIMAL(18,s)`
semantics — overflow is a statement error exactly as AG3 states, and the
answer's scale is the column's. `MIN`/`MAX` are int comparisons. `SUM`
over `DATE`/`TIMESTAMP` is refused (`InvalidArgument`) — a sum of dates is
a statement nobody meant; `MIN`/`MAX` over them are exact and useful.
`COUNT` is type-blind as always.

**`AVG`** is decided in `docs/spec/aggregate.md` §3.4, which owns it: the
answer is at the argument column's declared scale, rounded half-even on
the exact integer pair, and a column that declared no scale (the integer
types) is refused at compile.

### 3.2a Functions over time (AP-S4)

Two scalar functions, in a WHERE comparison only (`parser-v2.md` I10;
`include/kds/exec/functions.hpp`):

- **`DATE(timestamp) -> date`**, `kImmutable`: the UTC day the instant
  falls on, by **floor** division of TY4's microseconds by 86,400,000,000 -
  `1969-12-31 23:00:00` is `1969-12-31`, not the epoch day. A NULL argument
  is NULL. Its comparison literal is coerced as a `DATE` column's is
  (`'YYYY-MM-DD'`, or an epoch day in range).
- **`NOW() -> timestamp`**, `kStable`: the statement's instant, in TY4's
  UTC microseconds, read once per statement - every call in a statement is
  one value. There is no session time zone, so there is nothing to convert.

**`[quiet-wrong]` A compared value may be time arithmetic, folded at the
compile** (`parser-v2.md` I10b): `ts >= NOW() - CAST('1 day' AS interval)` is a
bound like any literal's, and serves a range, an index and a Cabin as one. The fold is
§2e's typer and evaluator over the statement's one instant, so it equals what
the query layer answers, but for a result out of range: the fold is refused at
the compile, whether or not a row is met. The value's type must be the column's: a `timestamp`
against a `date` is refused. **A chain compiled over a folded `NOW()` belongs to
the execution that compiled it**: it is `kStable` (`StepChain::determinism`), and
no kept statement, template or plan holds its value.

Both sides of a comparison must be of one type: `v = NOW()` over an
`int64` column is refused `InvalidArgument` at the call's byte.

**One catalog** (FP-S1, `instructions/v3.6.0/workorder-fp-extension-interface.md`
FP-R9, FP-M1): every scalar function - these two and §3.2b's - is one
`FunctionEntry`, found by one `FindFunction`, declaring its purity. An entry
has a **row form** (an evaluator over the column's value: `DATE`, `NOW`) or a
**value form** (§3.2b's typer and evaluator), or both, and a position admits
an entry by its form, never its name: a native WHERE comparison and a
Cabin's key take only a row form, so `UPPER(x) = 'A'` is refused
`NotImplemented` in an `UPDATE`'s or `DELETE`'s WHERE and in `CREATE CABIN`,
and a `SELECT` answers it through the query layer (`parser-v2.md` I19).
Every entry's purity is `kImmutable` but `NOW`'s (`kStable`); each is pinned
by `tests/function_conjunct_test.cpp`'s `FunctionCatalogTest`.

### 3.2b A SET value is typed at compile and evaluated per row (BJ-S3, BJ-S4)

**Built: parsing, typing and evaluation of the core family (BJ-S2..S4)** - a
SET value that is an expression is typed at compile and evaluated per row
against the row's before-image (`instructions/v3.0.0/workorder-bj-expression-update.md`),
and one that does not type is refused for what is wrong with it, at compile,
whether or not a row matches. **Evaluation**: integer, uint64 and decimal
arithmetic is checked in its own type at every node, so a result outside the
type is `OutOfRange` at that row (never a wrap), integer `/` truncates toward
zero and `%` takes the dividend's sign, a division by zero is `InvalidArgument`,
a NULL operand yields NULL before a zero divisor is judged, and `||` yields
the concatenation (a `char(N)` target's length and a NOT NULL target are the
row's encode verdicts). Every assignment reads the before-image and the values
are written together. **What a row decodes for it** (BN-R2,
`workorder-bn-opt-read-update-path.md`): a relation with a Cabin, an index or
an assertion decodes the row whole for its hooks; any other decodes only the
columns its SET expressions read (`exec::SetExpressionColumns`), and the
evaluator refuses `Corruption` a column the decode left out (`exec::kUndecoded`)
rather than read a default. The new image is the row's own bytes with only the
assigned cells re-encoded (`exec::EncodeAssigned`, BN-R3, `heap-and-tuple.md`
§3.4). A failure names the failing operator's byte, the
expression's first byte and the row's tuple key. `exec::TypeSetExpression` (`include/kds/exec/set_expr.hpp`) is the
one place the rules below live. §3.2's "there is none" stands for every other
position: the grammar admits an expression in a SET value only.

**No implicit conversion** (W3, BJ-Q2 (b)). An operator's operands are one
exact type; there is no widening of an integer or of a decimal's precision,
and a scale difference is TY6's refusal. An untyped literal takes the other
operand's type, or the target's, through `CoerceLiteralToColumn` and the
integer gate `CheckIntegerLiteralFits`, so a literal that does not fit is a
positioned compile error. `varchar` and `char` are one family for `||` and for
the assignment (a `char(N)`'s length is a per-row check, as for a bare
literal; a `varchar`'s N is a cell width and a longer value spills). Under
`*` or `/`, beside a decimal, an integer literal (or an expression of them)
is scale 0 and a `NULL` keeps the decimal's type, however the literal is
spelled or ordered; an `int64` column is never one. A literal past int64 is
refused `OutOfRange` where it is written, never stored as the number the
lexer wrapped it to.

| operator | operands | result | refused |
|---|---|---|---|
| `+` `-` `*` `/` `%` | two of one integer type (`int8`..`int64`, `uint64`) | that type | `bool`, text, a mix of two types |
| `+` `-` `%` | two `decimal(p,s)` of one `(p,s)` | that decimal | a different `(p,s)` |
| `*` | two decimals of one `(p,s)` | `decimal(min(p1+p2,38), s1+s2)`, which must be the target's | a different `(p,s)` |
| `*` | a decimal and an integer **literal** | that decimal | an `int64` column |
| `/` | two decimals of one `(p,s)`, or a decimal and an integer literal in either order - a literal divisor is a scalar, a literal dividend takes the divisor's `(p,s)` (`2 / price` is `2.00 / price`) | `decimal(P, S)` of the dividend's `(p,s)`: with `I = p-s+s2` integer digits, `S = max(s, min(s+16, 38-I))` and `P = min(I+S, 38)` - up to 16 more places than the dividend, as many as leave room for the integer digits | a different `(p,s)`; the result is never narrowed implicitly - `ROUND` or `CAST` does it (BJ-Q3 (a)) |
| `||` | `varchar`/`char` and string literals | `varchar` | any other type |
| `+` `-` `*` `/` | two `float64`, a number literal beside one being one | `float64`, the nearest double; a result that is not finite is `OutOfRange`, a zero divisor `InvalidArgument`, and one too small to hold is `0` | `%`; a column of any other type |
| unary `-` | a signed integer, a decimal, a `float64` or an `interval` | that type | `uint64` ("an unsigned value has no negation"), text, `bool` |
| unary `+` | an integer, a decimal, a `float64` or an `interval` | that type | text, `bool` |
| `date + n`, `n + date`, `date - n` | `date` and an integer type or literal (days) | `date` | a decimal or text operand, `date + date`, `n - date` |
| `date - date` | two dates | `int32` (days) | |
| any other binary operator | `date` | `InvalidArgument` | |
| `+` `-` over a `timestamp` or an `interval`, `date` with an `interval` | §2e's table | §2e's table | every other pair, and every other operator |
| unary `-` `+` | `date`, `timestamp` | `InvalidArgument` | |
| `=` `!=` `<` `<=` `>` `>=` | two of one type (the text family counts as one), or a literal and a column | `bool` | two types, a bare number with a point beside another literal; an order between two `interval` (§2e) |
| `AND` `OR` `NOT` | `bool`, or a `NULL` | `bool`, three-valued | any other type |
| `IS [NOT] NULL` | any type | `bool`, never NULL | |
| `CASE`, `COALESCE`, `GREATEST`, `LEAST` | every result one type (the text family counts as one) | that type | two types; a `CASE` condition that is not `bool`; `GREATEST` and `LEAST` over `interval` |
| `NULLIF(a, b)` | `a` and `b` of one type | `a`'s type | two types |
| `CAST(x AS T)`, `x::T` | an integer or a decimal to an integer, a decimal or text; text to an integer, a decimal, a date or a timestamp; a date or a timestamp to text, a date or a timestamp; a `uuid`, an `interval` or a `bytea` to text and text to each; a `float64` to an integer, a decimal or text, and each of those to a `float64`, a number written under the cast read as one; `bool` to `bool` | `T` | every other pair; `float`; `varchar(N)` and `bytea(N)` (a column's cell width) |

**Boolean values, CASE, null handling and CAST (BJ-S5).** A comparison, `AND`,
`OR`, `NOT` and `IS [NOT] NULL` yield a `bool`, which a `bool` column takes
and nothing else does; `AND` and `OR` are three-valued and evaluate left to
right, skipping the right operand once the left decides, so `b != 0 AND a / b
> 1` is safe. A comparison does not chain (`a < b < c` is refused). The
precedence is PostgreSQL's. A simple `CASE x WHEN a` is the searched form
`WHEN x = a`; no matching branch and no `ELSE` is NULL, and a NULL condition
is not true. `GREATEST` and `LEAST` skip NULLs. `CAST` narrows a scale by
rounding half away from zero and refuses a result its target cannot hold
(`OutOfRange`), a string that is not a number, a `uuid` or a `bytea`'s digits (`InvalidArgument`) and a
`char(N)` too long - nothing is truncated or wrapped. **A `float64` cast to an
integer or a decimal is the stored value, rounded once**, not its rendering:
`1.005` is stored just below 1.005, so `CAST(... AS decimal(10,2))` is `1.00`.
A cast to `float64` is what the operand's digits read as. A timestamp cast to a
date floors to its day. `SET (a, b) = (x, y)` is `a = x, b = y`, both read from
the before-image. `IN`, `BETWEEN`, `LIKE`, `EXISTS`, `IS TRUE`, `<>` and a
boolean literal are not in the grammar.

**Scalar functions (BJ-S6, BJ-Q5).** A name that is not in the table is refused
`unknown function` at its byte; an argument that is the wrong type is refused
naming the function, what it needs and what it was given. Every function is
NULL for a NULL argument except `CONCAT`, which skips them.

| function | arguments | result |
|---|---|---|
| `ABS(x)`, `SIGN(x)` | an integer or a decimal | the argument's type (`SIGN` of a decimal is `-1`, `0` or `1` at its scale) |
| `CEIL(x)`, `FLOOR(x)` | an integer or a decimal | an integer: itself; a decimal: scale 0 (see below) |
| `ROUND(x [, n])`, `TRUNC(x [, n])` | an integer or a decimal, and `n` a whole-number **literal** 0..38 | an integer: itself; a decimal: scale `n` (see below). `ROUND` rounds half away from zero |
| `MOD(a, b)` | as `%` | as `%` |
| `UPPER`, `LOWER` | text | `varchar`; ASCII letters only, other bytes are left as they are |
| `LENGTH(s)` | text or a `bytea` | `int32`, in **bytes** (as `char(N)` and `varchar` widths are) |
| `SUBSTRING(s, from [, count])` | text, whole numbers | `varchar`; 1-based, a position before the first counts against `count`, a negative `count` is refused |
| `TRIM`, `LTRIM`, `RTRIM(s [, chars])` | text | `varchar`; strips spaces, or any of `chars` |
| `POSITION(sub IN s)` | text, text | `int32`, 0 when absent |
| `REPLACE(s, from, to)` | text | `varchar`; an empty `from` replaces nothing |
| `LPAD`, `RPAD(s, n [, fill])` | text, a whole number, text | `varchar` of `n` bytes: a longer `s` is cut on the right, as the reference dialect does; refused past 1 MiB |
| `CONCAT(a, b, ...)` | text | `varchar` |
| `NOW()` | none | `timestamp`: **one value per statement**, the statement's clock (`StatementContext`), carried across a park |
| `CURRENT_DATE` | none, written without parentheses | `date`; a column of that name, in any case, wins - a `SET` value reads a column as every column name resolves, ignoring case - so the function is unreachable on a relation that has one (BJ-Q4) |
| `DATE(ts)` | a timestamp | `date`, the day it falls in |

**A scaled decimal.** `ROUND`, `TRUNC`, `CEIL`, `FLOOR` and, for a decimal,
`SIGN` yield a decimal of a fixed scale and **no precision of their own**,
and so do `ABS` and a nested `ROUND` over one: it takes the precision of the
column it is assigned to, or of the decimal it is added to, and is refused if
that is another scale. So `SET price = ROUND(price / 3, 2)` is a
`decimal(10, 2)` whatever the quotient's width; a value too wide for the
precision it lands in is `OutOfRange` at the row. In a **comparison** it takes
the wider of its own and the other side's precision, so what is compared never
fails to fit; two of one scale keep the wider, whichever is written first.
Used with nothing to take a precision from it is the argument's own precision
at that scale. An untyped scaled decimal under `*` or `/`, or two of different
scales, needs a `CAST`. **A quotient is divided once**: `ROUND(a / b, n)`,
`TRUNC`, `CEIL`, `FLOOR` and `CAST(a / b AS decimal(p, s))` take the exact
quotient to `n` (or `s`) places in one division with their own rounding, never
a quotient already rounded to its natural scale; `ROUND(ROUND(x, 4), 2)` is two
roundings because it says two. `ROUND` and `TRUNC` over a NULL, and `ABS(NULL)`,
are NULL of whatever type the context wants. Nothing in the engine reads a function's purity yet
(`functions.hpp` declares it for the WHERE catalog, whose entries are not
these), so none is declared for them: `NOW()` and `CURRENT_DATE` are the two
stable ones, and the rest are pure.

**A scalar subquery (BJ-S7, BJ-Q6).** A `(SELECT ...)` is a value of the SET,
and it is **run once, before the walk**, through the SELECT path in the
statement's own view: inside `BEGIN` it sees the transaction's writes, and a
statement that parks keeps its first answer across the park. It returns one
column and at most one row - more is `InvalidArgument`, **even over a WHERE
that matches no row**, because the answer is taken before any row is - and no
row is NULL. Its type is its column's, and the assignment needs it to be the
target's like any other value. An aggregated column's type is its
function's: `MIN`/`MAX` and a grouping column answer one of the column's
values, so they are typed in its own `(p, s)` and `SET d = (SELECT MAX(d) FROM
t)` assigns, while a decimal `SUM` or `AVG` is typed at the type's maximum
precision (18, or 38 for `decimal128`) at the column's scale, and needs a
`CAST` to a narrower column. So `SET v = v + (SELECT SUM(v) FROM t)` raises
every row by the sum the table had before the statement, not by a sum that
grows as the walk writes - as a WHERE-position subquery is evaluated over the
relation as it stood, before the first write (`parser-v2.md` R2). A subquery
that reads the row being updated (a correlated one) is `NotImplemented`, as is
one over a catalog view and the row form `SET (a, b) = (SELECT ...)`: a per-row
sub-chain under the write walk's exclusive leaf would be the page-latch cycle
`docs/rules/rules.md` §3's page latch row forbids, and a view always sees its
own transaction's writes.

It is **run wherever it is written**: a subquery inside a `CASE` branch no row
takes, or after a `COALESCE` that settles, still runs, and its error (more than
one row) fails the statement. It reads at the UPDATE's own snapshot, so the
statement sees one state of the database, and it is also an ordinary SELECT to
the engine: it records a Waystone trail and `SHOW ACCESS` statistics as one.
Its errors name bytes of the UPDATE.

`NULL` types as its context's type, and a NULL operand yields NULL (BJ-R4).
Whether a NULL result fits a `NOT NULL` target is the row's verdict. The
whole expression must be the target column's type, or the statement is
refused naming both types: "the expression is `int32` but column `v` is
`int64`". The tuple key is read, never written (BJ-R5).

**Where a SET value differs from the reference dialect, on purpose:**

- **Exact types** (BJ-Q2 (b)): `int32 + int64` needs a `CAST`. The one
  departure is a scaled decimal (`ROUND`/`TRUNC`/`CEIL`/`FLOOR` over a
  decimal), which takes its context's precision.
- `CAST('1.5' AS int64)` is 2; PostgreSQL refuses it.
  `CAST(18446744073709551615 AS uint64)` is refused (a bare integer literal
  resolves to int64 first); `-128::int8` is admitted through the fused minus
  where PostgreSQL refuses both spellings.
- Strings are bytes: `LENGTH` counts them and `UPPER`/`LOWER` change ASCII
  letters only.
- **A decimal quotient has more places than its operands** and is never
  narrowed implicitly; the quotient is divided once.
- **A scalar subquery is run once, before the walk, wherever it is
  written**, so one in a `CASE` branch no row takes still runs and its error
  stands; and a WHERE-position subquery in the same statement is re-run per
  row of the read walk that collects the targets, before any row is written
  (`parser-v2.md` R2).
- A simple `CASE x WHEN a` is the searched form with `x` repeated, so a
  nested one multiplies its operand's size; the parser bounds an expression
  at 4,096 nodes (`kMaxExprSize`, `src/parser/parser.cpp`), counting a
  shared child per reference. The operand is not held once on the node.

### 3.3 Rendering happens at the boundary

`FormatValue` takes the column's `type_val` (signature
`FormatValue(std::uint32_t type_val, const AstValue&)`, with `0` preserving
the untyped behaviour for every existing caller). A `DATE` renders
`2026-08-06`, a `TIMESTAMP` renders `2026-08-06 09:15:00.250000` — always
six fractional digits when non-zero, none when zero — and a
`DECIMAL(p,s)` renders with exactly `s` fractional digits (`12.30`, not
`12.3` — the scale is part of the value's meaning). A `UUID` renders in lower case (§2c), a `FLOAT64` in its fewest digits (§2d), an `INTERVAL` as its units (§2e), a `BYTEA` as its hexadecimal digits (§2f). **Decode does not
format**: a date's `AstValue` is its integer, `raw_int_text` stays empty,
and the string exists only for rows actually emitted — the same
per-row-string discipline the int decoder documents, and the reason TY5
chose kInt reuse over a rendered representation.

### 3.4 NULLs, keys, and the rest

A NULL date is a NULL like any other (`docs/spec/null.md`), skipped by
aggregates, one group under GROUP BY. The Keystone tuple key remains uint64 —
none of these types can be column 0. Cabin keys, probe keys, and Waystone
trails treat the types as the integers they are; no trust-model text
changes.

## 4. Where each piece lives `[CONFIRMED]`

- `well_known.hpp`: `kTypeValDate`, `kTypeValTimestamp`,
  `kTypeValDecimalWide`; width table entries; `IsIntegerTypeVal` excludes
  them (a date is not an integer type to SUM-type-checking, deliberately —
  that is what makes §3.2's SUM refusal a one-line check).
- `SysColumnRow`: `(p, s)` persistence per TY9 (§4a).
- Parser DDL: the type productions; positioned bound checks.
- `EncodeOneValue` / `DecodeOneValueInto`: one arm per type, plus the
  shared text parsers (`ParseDateLiteral`, `ParseTimestampLiteral`,
  `ParseDecimalLiteral`) used by encode and by compile-time coercion.
- `AstValue`: `kDecimal` (unscaled int64 + `std::uint8_t scale`) and
  `kDecimalWide`.
- `CompareValues`: `kTypeValDecimal/DecimalWide/Date/Timestamp` dispatch
  to the int arms; a decimal↔decimal comparison asserts equal scales (TY6
  proved it at compile).
- Step compiler: literal coercion (§3.1); TY6's mixed-scale and §2a's
  mixed-width refusals; SUM argument rules (§3.2).
- `FormatValue`: the `type_val` parameter (§3.3) and its renderers.

## 4a. `(p, s)` rides in `len` `[CONFIRMED]`

`SysColumnRow` is exactly packed — `kOnDiskSize` is the sum of its members
and there is no reserved field — but `len` carries a width for only some
types: `RowLayout::ColumnWidth` reads it for `char`, `varchar`, `bytea`, `vector` and the
decimal pair, and derives every other width from `type_val` alone.

So `(p, s)` — two values bounded by 38 — pack into `len`'s low sixteen
bits, precision high and scale low, with explicit shift/mask helpers
(`PackDecimalLen`, `DecimalPrecisionOf`, `DecimalScaleOf` in
`catalog/rows.hpp`; invariant 6 forbids a compiler bitfield for a
persisted format). Sixteen bits stay zero and available. No superblock
version bump followed, so no pre-existing data file stopped mounting.

**A vector's `len` is its N and its place** (`PackVectorLen`, §2g): N in bits 0 to 12, bit 16 set where
the value is out of the row, the element in bits 24 to 27 (0, `float32`, the only
one), the rest zero. A `len` this build would not write is a column it refuses. `TypeModOf`
answers it **without the place**: two columns of one N in two places are one type, to a client, to
a join and to an expression.

What it costs: `len` is not readable as "a width" without knowing the
column's type. The two paths that read it that way — `sys.columns` and
`DESCRIBE` — render the *declared type* instead (`decimal(10,2)`,
`char(8)`, `varchar(32)`, `date`) through one function, `ColumnTypeText`,
so they cannot come to disagree. `sys.columns` exposes `type` rather than
`len`; `DESCRIBE`'s `type=` carries the parameters.

## 5. What is refused

`SUM` and `AVG` over a `float64`, and any value of it that is not finite (§2d) ·
every order between two `interval`, and its `SUM` and `AVG` (§2e) · `SUM` and `AVG` over a `uuid`, a `bytea` or a `vector` (§2c, §2f, §2g) ·
every order between two `vector`, every key over one, and two Ns in one comparison or distance (§2g) ·
the spelling `float` (§2d) · time zones and `timestamptz` (TY4) · cross-scale
DECIMAL comparison and rescaling (TY6) · cross-width DECIMAL comparison
(§2a) · `p > 38` (§2a) · arithmetic, value functions and `CAST` outside a
`SET` value (TY8, §3.2, §3.2b), beyond §3.2a's two WHERE functions and its folded value ·
scientific notation (in a quoted `float64` or `vector` literal alone, §2d, §2g) and a bare leading-dot literal (§2) · any implicit
conversion (§3.1a; `'2026-08-06'` into a varchar column stays a plain
string).

## 6. Contract tests

1. **Round trip**: for each type, encode → decode → format reproduces the
   literal exactly, across the range edges — TY7's `DATE` range
   `1900-01-01 .. 2999-12-31` and its `TIMESTAMP` equivalent — with the
   two rejections just outside them.
2. **Ordering**: btree clustering, `kRange` bounds, MIN/MAX and ORDER-less
   scans agree with integer order on all types; `DECIMAL('12.30')`
   equals `DECIMAL('12.3')` at scale 2.
3. **Coercion errors**: `'12.345'` into `DECIMAL(10,2)`, `'2026-02-30'`,
   `'not a date'`, `p`/`s` bound violations — each a positioned error, at
   compile for predicates and at encode for INSERT.
4. **Mixed-scale join residual** answers `Unsupported` with position.
5. **Aggregates**: `SUM` over DECIMAL exact at scale, overflow at the
   int64 edge is a statement error; `SUM` over DATE refused; `MIN`/`MAX`
   over all types exact; GROUP BY on a DATE key groups and emits
   first-seen.
6. **Fingerprint invariance**: the golden corpus, pre-existing statements
   only, hashes identically; a new statement with a date literal hashes as
   a string-literal statement.
7. **Rendering**: §3.3's formats pinned, including trailing-zero scale and
   the `type_val = 0` compatibility of every existing `FormatValue` caller.
8. **Catalog**: `(p, s)` survives a restart, and the types are visible
   through the catalog views.
9. **`uuid`** (`tests/added_types_test.cpp`): §2c's literal, its refusals
   and its bytes; **one order across every key the engine makes of a value**
   - `CompareValues`, the index key's `memcmp`, the sort key, a group key
   and a value set's key over every pair of a sample, in a form a type added
   later hands its own sample to; one answer walked, indexed and through a
   Cabin; an assertion's groups; a volume with no `sys.types` row for it.
10. **`float64`** (`tests/added_types_test.cpp`): §2d's literal and its
   refusals; the rendering read back to the same bits; the one order over a
   sample that holds the extremes, the subnormals and both signs; `SUM` and
   `AVG` refused in the native fold and in the query layer; arithmetic and
   every `CAST` pair; one answer walked, indexed and through a Cabin.
11. **`interval`** (`tests/added_types_test.cpp`): §2e's literal, its refusals
   and its rendering; equality agreeing across every key the engine makes of
   a value; every use of an order refused by name; §2e's table, month ends
   and both ends of TY7's range included; the fold equal to the query layer's
   answer, and read again at every execution of a kept statement
   (`tests/kwp_session_test.cpp`) and of a template (`tests/template_test.cpp`).
12. **`bytea`** (`tests/added_types_test.cpp`): §2f's literal, its refusals and
   its rendering; every byte stored in the cell and in a spill, across the
   cell's edge and to one page; the one order over a sample whose index keys
   tie, and every operator at every one of its values walked and indexed; a
   unique key that is the whole value; `LENGTH`, `CAST` and every refused use;
   one answer walked, indexed and through a Cabin; a covered spill assigned
   again and kept by the purge (`tests/index_purge_test.cpp`).
13. **A value longer than one page**, `varchar`'s and `bytea`'s, which share the
   cell's code (`tests/long_value_test.cpp`): `docs/rules/rule-fixed-length-tuple.md`
   §8, item 8, its crash cells over a `varchar`.
14. **`vector`** (`AddedTypesVector` in `tests/added_types_test.cpp`): §2g's literal, its gate and its rendering, in both places; every
   use of an order and of a key refused at its byte; two Ns refused wherever two meet; a read by the column's place and not
   its N. By its bytes and by its literal a bind answers alike (`tests/kwp_session_test.cpp`). **Every kernel the CPU has equals
   a reference written apart from them**, bit for bit, over 103 lengths and six kinds of element (`tests/vector_distance_test.cpp`).
   `ckdbs-sim --vectors` crashes relations that hold one in each place.

## 7. Open items — do not assume

Nothing is recorded here as open; §5's refusals are the current rules, and
`docs/rules/rule-fixed-length-tuple.md` §4 owns the `inline_cell_width`
default.
