# Work order TYPE-AC-001 - a vector column: `vector(N)` of `float32` up to 4,096, kept in the row or in the var-heap by its declaration, and three distances that are the same bits on every CPU

Status: **WRITTEN 2026-12-30, not opened.** Category `TYPE`, new letters
(`docs/rules/rule-document-ids.md` rule 2.3); `001` follows no order. **It
stands behind VHEAP-AA-001** (the var-heap given back), on the operator's
word. The search that reads few rows of many, an exact top-N by distance, is
PLAN-AF-001 (`workorder-plan-af-001-the-nearest-rows-by-distance.md`), written
after it the same day; an approximate index is gated behind that one's figures
and may never be written. **Amended 2026-12-30** where a call may stand and what
the query layer costs (§1.2, §2.3, R8, Q8; §7).

Written by CLA in a claude.ai session on `vheap-type-ac-orders` from
`909ea42e2` (`origin/dev`, `v3.7.9-56-g909ea42e2`), documents and two probes
only, on the operator's words of 2026-12-30 (KST), given in Korean and
rendered in `raft-marks-2026-12-30.md` §1 and §2. **Nothing was built for
this order in the engine, no suite was run and no `critics-developer` review
was made of it**; what was measured is §1.4's. Inside this file `S0`, `R1`,
`Q1`, `H1` are `TYPE-AC-001-S0`, `-R1`, `-Q1` and this order's `H1`.

Tags: `[source-read]` read by CLA at `909ea42e2` with `path:line`;
`[measured]` with its file; `[design]` CLA's proposal, unbuilt; `[assumed]`
unverified; `[operator]` the operator's word; `[quiet-wrong]` a rule whose
breach is a wrong answer with no error.

Related: `docs/spec/types.md` (the owner); `docs/rules/rule-fixed-length-tuple.md`
§3, §4, §8b; `instructions/v3.7.0/type-aa-001-s0-census.md` §2 (every place a
type is known by its number); `docs/spec/extension.md`; `docs/spec/protocol.md`
§6; `docs/inflight/known-gaps.md` KG-542;
`workorder-vheap-aa-001-superseded-values-given-back.md`.

## 0. What TYPE-AC-001 is

`[operator]` Marked on 2026-12-30 (`raft-marks-2026-12-30.md` §1, §2, §4):

| | marked |
|---|---|
| M1 | **The scope**: a conditioned search over vectors that belong to OLTP rows, and nothing wider |
| M2 | **Where a vector is kept**: by its dimension, in the row or in the var-heap; the dimension sets the default and the declaration may say otherwise. The boundary starts at 128, provisional, and is settled by a measurement |
| M3 | **The dimension's cap: 4,096** |
| M4 | **KG-117 is its own milestone, first** |
| M5 | **`[quiet-wrong]` A distance is the same bits whatever the CPU** |
| M6 | **A vector is a column a client uses as it uses any other**: no one workload is its consumer |

`[design]` This order builds the type and the distances. A statement it
serves is `WHERE tenant_id = 7`, some hundreds or thousands of rows, and a
distance over them; it adds no structure that finds a near vector.

**No workload is named, and none is owed** (M6). So the surface takes no
exception of its own where another column's rule already answers - a NULL's
place in an order, a search the query layer answers - and what a search costs
is a figure the manual gives, not a bar one workload set.

**The README says the opposite today**: "vector search are not a good fit"
(`README.md:57`). It is corrected when there is something to describe, at the
close (Q9).

## 1. The tree as read `[source-read]`

### 1.1 What carries a vector already

- A tagged cell of a declared width in `[16, 4096]` bytes
  (`include/kds/storage/tagged_cell.hpp:79`, `:85`), a value past it in the
  var-heap, and past 8,144 bytes a chain of 8,136-byte chunks
  (`include/kds/storage/varheap.hpp:173`, `:223`). Which types own such a cell
  is one predicate (`catalog::IsTaggedCellType`,
  `include/kds/catalog/well_known.hpp:637`).
- **A row's payload is at most 8,115 bytes**
  (`include/kds/storage/heap/heap_page.hpp:219`).
- A `SPARE` slot holds a cell of at most 16 bytes
  (`src/catalog/row_layout.cpp:138`), so a column whose bytes are in the
  var-heap can be added to a relation that has one.
- `SysColumnRow::len` is 32 bits and carries `(p, s)` for a decimal; **a
  column's description on the wire carries it for decimals alone**
  (`TypeModOf`, `include/kds/catalog/rows.hpp:374`), so a vector's dimension
  would not reach a client.

### 1.2 What does not

- **Nine places pass a type they do not know, each a wrong answer with no
  error** (census §2.1). They come first.
- **An extension cannot carry this**: it adds scalar functions, no type, and
  is called in a native `WHERE` comparison alone (`docs/spec/extension.md` §1,
  §4). Every argument of an entry has one type and no parameter of it
  (`include/kds/exec/functions.hpp:136`), so a dimension is checked by nothing
  there.
- **`ORDER BY` a distance is answered by the query layer, which holds every
  row its `WHERE` kept** (`manual/sql/sql.md:2190`), and what bounds it counts
  rows, not bytes (`:1214`): 1,048,576 rows of 768 dimensions are 3.2 GB
  `[design: arithmetic]`. **It also holds its core to the end**: a layer walk
  is run where it stands and takes no yield
  (`src/server/command_dispatcher.cpp:15949`, `:16253`), and reads a cold page
  on the reactor (`docs/spec/page.md:187`). PLAN-AF-001's subject.
- **A native `WHERE` call takes columns and no constant** (I10,
  `src/parser/parser.cpp:1664`), so a distance to a given vector is the
  layer's in a `SELECT` and refused in an `UPDATE` or a `DELETE`.

### 1.3 What each place costs `[design: arithmetic]`

Rows a leaf holds, a row's other columns taken as 100 bytes and the vector's
cell as 4N + 3:

| dimensions | bytes | rows a leaf, in the row | values a page, in the var-heap |
|---|---|---|---|
| 64 | 256 | 21 | 31 |
| 128 | 512 | 12 | 15 |
| 256 | 1,024 | 7 | 7 |
| 384 | 1,536 | 4 | 5 |
| 768 | 3,072 | 2 | 2 |
| 1,536 | 6,144 | - | 1 |

Kept in the var-heap, a leaf holds 57 such rows whatever the dimension.
**A value is one page to 2,036 dimensions, two to 4,068, and three at
4,096**: 16,384 bytes are 112 past two chunks. In the row the cell's ceiling
allows 1,023.

In the row, an `UPDATE` of another column logs the whole before-image, the
vector in it: `wal_update_delta` shortens the new row alone
(`manual/server/server.md:181`), and packing leaves out zero bytes, which a
`float32` seldom has. In the var-heap the same `UPDATE` touches 16 bytes of it.

### 1.4 Measured `[measured]`

`bench/v3.7.9/archive/type-ac-001/output.txt`, two kept probes, no engine
code; one cloud VM of 2 CPUs, not quieted, data in cache: a diagnostic, and
no bar rests on it.

L2 squared, 768 dimensions, one specification of 32 lanes and a pairwise
fold; the medians of three runs:

| kernel | multiply, then add | fused |
|---|---|---|
| scalar | 532 to 534 ns | - |
| SSE2 | 114 to 122 ns | - |
| AVX2 | 87 to 88 ns | 95 to 97 ns |
| AVX-512 | 95 to 97 ns | 87 to 89 ns |

- **Without a fused multiply-add the four kernels gave the same bits on all
  256 vectors.** With one, 46 of 256 differed from the scalar.
- So M5 costs AVX2 nothing here and AVX-512 about 8 ns of 89, and it needs no
  instruction past the x86-64 baseline.
- **Why it matters**: 8 lanes against 16 disagreed on 52 % of 100,000
  distances; the first 10 rows were the same for all 20 queries, and the first
  1,000 were in another order for 17.

Not measured: AArch64, a cold page, and anything inside a statement.

## 2. The design `[design]` but for M1 to M5

### 2.1 The declaration

    vector(N)                      1 <= N <= 4096, required
    vector(N) IN ROW               refused past 1,023, or where the row does not fit
    vector(N) OUT OF ROW

Bare, it is in the row to 128 dimensions and out of it above (M2). **Which of
the two a column is, is written on its row in `sys.columns`** beside N, in
`len`'s bits: derived from N again at each read, a build that moved the
boundary would read a stored row wrong `[quiet-wrong]`. Both forms are the
tagged cell that exists - 4N + 3 bytes, or 16 - so every row of the relation
is one length (invariant 13), and the codec below `ColumnWidth` learns
nothing.

`ADD COLUMN` takes the out-of-row form alone, in a slot. A bare `vector(64)`
there is refused, naming `OUT OF ROW`: it is not taken as something other
than what it says elsewhere.

`rule-fixed-length-tuple.md` V1 allows one quantity that decides where a
value goes, the cell's width. It still does: what is new is how a vector
column's width is chosen when its declaration does not say. V1 is amended to
say so.

### 2.2 The value

Type value 17, a value kind of its own (`types.md` TY5), its bytes `float32`
little-endian.

- **The gate**: exactly N numbers, each finite; a negative zero is stored as
  zero; a number is rounded once to the nearest `float32`, and one past its
  range is `OutOfRange`.
- **The literal** is a quoted string, `'[0.1, -2, 3e-4]'` (TY3), read by the
  column it is compared with or assigned to. No token is new and
  `kFingerprintVersion` stands. It renders as the fewest digits that read
  back to the same `float32`.
- **On the wire** a value is its 4N bytes, and a column's description carries
  N.
- **It is equal or not, and has no order.** `=` and `!=` compare N-long
  vectors of one N; everything that orders or keys is refused at the compile
  with its byte: `<` and its kin, `BETWEEN`, `ORDER BY` the column, `MIN`,
  `MAX`, `SUM`, `AVG`, `GROUP BY`, `DISTINCT`, an index's key or covered
  column, a primary, unique or foreign key, a Cabin, a transition and an
  assertion's column.
- **Nothing converts it unasked.** `CAST` takes it to text and text to
  `vector(N)`; so TYPE-AB-001's conversion through a slot reaches the
  out-of-row form with nothing added.

### 2.3 The distances

`l2_distance(a, b)`, `cosine_distance(a, b)`, `inner_product(a, b)`, built in,
immutable, both arguments of one N, the answer a `float64`. No operator is
added. `inner_product` is the product itself, larger being nearer; it is not
negated.

**One specification** (M5): the sums run in `float32` over 32 lanes, element
`i` in lane `i mod 32`, a multiply and then an add, never fused; a tail
shorter than 32 fills the first lanes; the lanes fold in halves, lane `j`
taking lane `j + n/2`. What follows a sum - the square root, the cosine's
quotient - is done once in `float64`, whose operations IEEE rounds one way.
Scalar, SSE2, AVX2, AVX-512 and NEON kernels each answer those bits; the
fastest the CPU has is chosen once at start, as the checksum's is
(`src/storage/crc32c.cpp:43`).

A sum that leaves the finite is `OutOfRange`, never an infinity that sorts.

They are called in a select list, a `SET` value, an `ORDER BY` and a `WHERE`
comparison. **With a constant argument, which is every search, all but the
`SET` value are the query layer's until PLAN-AF-001**, and an `UPDATE`'s or a
`DELETE`'s `WHERE` refuses it until then; between two columns a native `WHERE`
takes one now. The manual says what the layer holds: every row the `WHERE`
kept, in memory, and its core until the search ends.

### 2.4 Hypotheses

- **H1.** Every site the census lists takes the type through the arm
  `bytea` has, but where it orders, keys or groups, which refuse.
- **H2.** Two arguments of one N is a compile's fact: a column's N, a
  literal's count and a parameter's length are all known there or at the bind.
- **H3.** At 128 dimensions and below, the row is the better place for a
  search and not a worse one for a keyed read or another column's `UPDATE`,
  past a figure S4 states.
- **H4.** The specification costs no kernel more than a tenth against the
  best form of that CPU.
- **H5.** A bound vector carried as its literal costs less than the statement
  it is in. If S0 refutes it, Q5 returns to the operator.
- **H6.** A relation with no vector pays nothing.

## 3. Rules

- **R1 `[quiet-wrong]`. The census's nine sites are visited first**, and each
  has a cell over a vector column.
- **R2 `[quiet-wrong]`. One distance, one answer**: every kernel equals the
  scalar bit for bit over a kept corpus - every N from 1 to 96, 1,023, 1,024,
  2,036, 2,037, 4,068, 4,069 and 4,096, denormal, huge and tiny elements -
  and the suite runs every kernel its CPU has.
- **R3 `[quiet-wrong]`. The compiler fuses nothing**: the kernels' file is
  built with contraction off, since a compiler may fuse a multiply and an add
  unasked where the target has the instruction, and R2's corpus is what
  notices.
- **R4 `[quiet-wrong]`. A dimension never disagrees in silence**: two Ns in
  one call or one comparison are refused at the compile, and a stored value
  whose length is not its column's 4N is `Corruption`.
- **R5.** A column's place is read from its catalog row, never from N.
- **R6.** Every tuple stays one length (invariant 13), a var-heap value
  immutable (14), and no stored type changes meaning. A volume written before
  mounts unchanged; an older build refuses a statement on a relation with a
  vector by name, as census §3.1 measured of an unknown type.
- **R7.** One spelling: no dialect's type name, function name or operator.
- **R8.** A native walk that reads vectors yields by the pages it read, the
  var-heap's among them: today's slice counts the outer walk's. The query
  layer's walk yields nowhere (§1.2), and this order does not change that.
- **R9.** A statement that names no vector pays nothing.
- The standing rules, as TYPE-AA-001's order lists them.

## 4. Items for the operator (TYPE-AC-001-Q), CLA's proposals

M1 to M6 are marked (§0), and Q3 (a) and Q8 (a)
(`raft-marks-2026-12-30.md` §4). Every other item below is unmarked.

| | item | options | CLA proposes |
|---|---|---|---|
| Q0 | Is the order opened, and when | (a) S0 and S1 at once, S2 on once VHEAP-AA-001 has closed; (b) all of it after VHEAP-AA-001; (c) not opened | (b), M4 as given; S0 alone may run beside it |
| Q1 | How a declaration names its place | (a) `IN ROW` and `OUT OF ROW`; (b) another spelling | (a) |
| Q2 | A distance's spelling | (a) three functions; (b) operators as well, `<->` among them | (a) |
| Q3 `[quiet-wrong]` | `cosine_distance` with a vector of zeros, which has no direction | (a) the statement refused `InvalidArgument`; (b) NULL, the row then last with no word said; (c) a zero vector refused at the store | (a). **Marked (a)** (operator, 2026-12-30) |
| Q4 `[quiet-wrong]` | The specification under M5 | (a) 32 lanes, no fused multiply-add; (b) 32 lanes, fused: a CPU without the instruction pays a software one; (c) another lane count, if S0's AArch64 reading asks for it | (a) |
| Q5 `[quiet-wrong]` | How a bound vector is carried | (a) as the literal it spells, EA-R1's rule, exact since the digits read back; (b) by its bytes, a hole of its own kind, which EA-R1 would have to admit | (a), held to H5 |
| Q6 | The elements | (a) `float32` alone, four bits of `len` kept for another; (b) `float16` as well | (a) |
| Q7 | `=` and `!=` | (a) answered; (b) refused | (a) |
| Q8 | A search by distance until PLAN-AF-001 | (a) answered by the query layer, its memory and its hold on the core stated; (b) refused `NotImplemented` until the native form is built | (a), for a search of few rows; (b) is the safer one beside an OLTP load. **Marked (a)** (operator, 2026-12-30) |
| Q9 | The README's sentence | (a) corrected at this order's close, to M1's scope; (b) at the next order's | (b): a search the engine recommends is that order's |
| Q10 | The boundary's bar (M2) | (a) the largest of 64, 128, 256 and 384 at which a keyed read and another column's `UPDATE` lose at most 10 % of their throughput against the out-of-row form `[provisional]`; (b) another figure | (a) |

## 5. Stages

Tag groups, fixed here: **S0 to S2**, **S3 to S5**.

| stage | what | ends in |
|---|---|---|
| **S0** | The census, no engine code: TYPE-AA-001-S0's sites read again for this type, and those added since; `len`'s bits and every reader of them; the cost of a literal and a bound value at 768 and 4,096 (H5); the kernels on AArch64, if a host is given | `type-ac-001-s0-census.md`; a verdict on H1, H2 and H5 |
| **S1** | The type in both places: the declaration, the catalog row, the gate, the decode, the spill, the refusals of §2.2, `ADD COLUMN`, `DESCRIBE` | the suite; R1's and R5's cells |
| **S2** | The value outside: literal, `CAST`, KWP both ways, the load stream, a template's parameter and carried value, the sim's integrity check | the suite; the sim corpus with a vector column in both places |
| **S3** | The kernels and the three functions, in a `WHERE`, a select list, a `SET` value and an `ORDER BY`; R8's yield | the suite; R2's corpus on every kernel; H4 `[measured]` |
| **S4** | The boundary (M2, Q10): both places at 64, 128, 256 and 384 dimensions, over a keyed read, an `UPDATE` of another column, an `UPDATE` of the vector and a conditioned walk with a distance, warm and cold | the figure; the default set to it |
| **S5** | The close: `types.md` (TY1, a section of its own, §5, §6), `rule-fixed-length-tuple.md` V1 and §4, `protocol.md` §6, `manual/sql/sql.md`, `known-gaps.md`; the overhead A/B of R9 on C01 to C04 | the operator's word on landing; the tag |

A cell is judged by throughput, p50 and p99, server CPU beside them and no
bar. The method is asked of the operator when S4 opens.

## 6. What TYPE-AC-001 does not do

- No top-N by distance that keeps only the rows it answers, no approximate
  search and no index over a vector: the next orders'.
- No embedding made by the engine, no sparse or binary vector, no `float16`.
- No arithmetic between vectors, no element read or written alone, no
  aggregate.
- No comparison of two dimensions, and no implicit cut or padding.
- No change to where any other type's value is kept.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-30

Documents and the two probes of §1.4, from `909ea42e2`. No engine code; the
suite not executed; no review. §1.1 and §1.2 were read from source and specs
in the writing session; the census's nine sites were taken from its text at
`078f2f5e4` and not read again. An earlier probe of the day, shown to the
operator before M5 was given, was fused and is not kept: its figures are not
this order's. Not read: the kept parse's handling of a long hole, the load
stream's value path, and the typer's descriptor for a type with a parameter.

### Amended 2026-12-30

Found by reading for PLAN-AF-001, at `bd079c23e`; `[design]` CLA's, no item
marked by it. The order as first written had two things wrong: it said a
distance is called in a native `WHERE`, where a native call takes no constant;
and it gave the query layer's cost as memory alone, where its walk also holds
the core to its end. §1.2, §2.3, R8 and Q8 say so now. Q8's proposal is
unchanged and its other option is stated more strongly.

### M6, Q3 and Q8 marked, 2026-12-30

`[operator]` A vector is a column like any other, with no first consumer (M6);
Q3 (a) and Q8 (a) (`raft-marks-2026-12-30.md` §4). §0's open question is
closed by M6.
