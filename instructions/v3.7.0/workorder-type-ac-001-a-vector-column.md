# Work order TYPE-AC-001 - a vector column: `vector(N)` of `float32` up to 4,096, kept in the row or in the var-heap by its declaration, and three distances that are the same bits on every CPU

Status: **CLOSED 2027-01-01**, opened the same day under auto gate (runner run 1798801973068, on
`wf-type-ac-001` from `5f951b832`), S0 to S5 landed; written 2026-12-30. **To confirm by the operator: a
bare `vector(N)` is out of the row at any N**, which empties M2's "the dimension sets the default" (§4a). Category `TYPE`, new letters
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

Bare, it is in the row to 128 dimensions and out of it above (M2); **since S4, which
found no boundary that holds Q10's bar, it is out of the row at any N** (§4a). **Which of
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

## 4a. Marks under auto gate

None is the operator's. Each is **CLA's proposal, adopted under auto gate (runner run 1798801973068)**,
2027-01-01, where §4 has no operator's mark:

| | adopted |
|---|---|
| Q0 | (b): VHEAP-AA-001 closed 2027-01-01, so S0 on |
| Q1, Q2, Q6, Q7, Q10 | (a) each |
| Q4 `[quiet-wrong]` | (a), on x86-64's readings; AArch64 not read |
| Q5 `[quiet-wrong]` | **changed by S0, which refuted H5 for a write from 768 dimensions: (b), by its bytes, where the kept bind answers, its literal made only where something asks for it, and (a), its literal, where the text path does**, both through one gate (census §4) |
| Q9 | (b): the README's sentence is PLAN-AF-001's |
| S0's method | `DEV-TMPFS` and `DEV-ASIS`, for H5 alone |
| `len` | N in bits 0 to 12, the place in bit 16, the element in bits 24 to 27 (census §3.1) |
| beside §2.1 | the cell in row is `max(16, 4N + 3)` bytes; `ADD COLUMN` refuses an in-row place whatever the N; `vector` with no `(N)` is refused |
| beside §2.2 | `UNION`, `INTERSECT` and `EXCEPT` over a vector are refused, `UNION ALL` answered; a Cabin keyed on a distance is refused |

S2's two, each **CLA's proposal, adopted under auto gate (runner run 1798804887084)**, 2027-01-01:

| | adopted |
|---|---|
| Q5 `[quiet-wrong]` | **(b) narrowed: a bound vector goes by its bytes only where it is a whole value a kept write gives a column - a `VALUES` row's, not under `ON CONFLICT DO UPDATE`, or a `SET`'s - and by its literal everywhere else**, a `SELECT`, a `DELETE`, a `WHERE`, an expression, a bind with a NULL and a `CALL`'s argument. Basis: H5 was refuted for a write alone. Trade-off: a search still parses its vector once. It leaves the query layer and the expression's typer (census §4, points 2 and 4) as they were |
| a deleted row's value that does not convert to a vector | N zeros, and not the empty cell census §2.2 had a reader take: a `CREATE INDEX`'s backfill decodes a deleted row whole, and an empty cell there is `Corruption` |

S3's, each **CLA's proposal, adopted under auto gate (runner run 1798808294666)**, 2027-01-01:

| | adopted |
|---|---|
| the kernels of §2.3 | scalar, SSE2 and AVX2; **no AVX-512 and no NEON**. Basis: no host here can run R2's corpus on either, and §1.4 read AVX-512 unfused no faster than AVX2. Trade-off: an AArch64 build runs the scalar, three to ten times AVX2's time here |
| the cosine's quotient | held to [-1, 1], which a `float32` sum's rounding can pass |
| a cosine whose squares underflow `[quiet-wrong]` | `OutOfRange` where either vector's sum of squares is below `FLT_MIN`; a vector of zeros stays Q3's `InvalidArgument`. Basis: with every square but one lost it answered 0.0116 for 0.8591. Trade-off: a vector shorter than about 1.1e-19 has no cosine, some of which were answered rightly |
| a distance of two untyped arguments | refused, asking for a `CAST`: a literal alone names no N |
| a row form that may refuse its row | a second pointer on a catalog entry (`evaluate_or_refuse`), which no Cabin runs; the extension interface is unchanged |
| R8 | a vector's var-heap pages count as leaves in a walk and as descents in an index step or a key loop; another type's spilled values count nothing, as before (R9) |

S4's, each **CLA's proposal, adopted under auto gate (runner run 1798811016021)**, 2027-01-01:

| | adopted |
|---|---|
| S4's method | `DEV-TMPFS`, the data file on the NVMe |
| the boundary (M2, Q10) | **none: a declaration that names no place keeps its vector out of the row, at any N.** Basis: Q10 (a) asks for the largest N tested that holds all four gate cells, and none did: 128 and above fail warm, 64 cold alone. **It empties M2's "the dimension sets the default", which is the operator's**, until an N is shown to hold. Alternative: 64, which holds three cells of four and fails in the one that resolves no 10 %. Trade-off: a search is 1.13 times as fast in the row warm and 5.8 to 7.5 times cold, so a relation searched by distance should say `IN ROW`. The place is on the column's row (R5), so a later default changes no stored relation |
| `ADD COLUMN v vector(N)` | accepted with no place named: §2.1 refused it only because it said another place elsewhere. `IN ROW` stays refused |
| a hook and a vector | an `UPDATE` decodes no vector its SET list does not read, whatever index, Cabin or assertion the relation has: none of the three may read one |

S5's, **CLA's proposal, adopted under auto gate (runner run 1798814372868)**, 2027-01-01:

| | adopted |
|---|---|
| S5's method | `DEV-TMPFS`, the data file on the NVMe: what R9 asks after is CPU |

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

### S0 - the census, 2027-01-01

On `wf-type-ac-001` at `5f951b832` (`v3.7.11-132-g5f951b832`). No engine code.
`type-ac-001-s0-census.md`; the probes and their output in
`bench/v3.7.11/archive/type-ac-001-s0/`.

- [opened] Under auto gate, its items adopted in §4a.
- [verified] H1, with exceptions: `bytea`'s arm is wrong where a value is ordered, where it keys a
  group and wherever `len` is read as a width. H2 holds. Both readings of the source.
- [refuted] H5, for a write from 768 dimensions: the literal costs 29.2 µs at 768 dimensions and 159.4 µs at 4,096, where an
  `INSERT` of the same bytes takes 21 µs and 42 µs at the client with the log on tmpfs. It holds
  where the write waits for the NVMe's sync, and for a search of 100 rows. Q5 re-proposed and adopted (§4a).
- [error] The order's text missed that one to three dimensions are under a cell's 16-byte floor, that a
  set operation keys whole rows, and that a Cabin could be keyed on a distance (census §2.3, §3.2).
- [measured] The kernels on this host: unfused AVX2 35.6 ns, fused 35.3 ns, scalar, SSE2 and AVX2 one
  set of bits over 256 vectors.

Review (`critics-developer`), every finding applied, none rejected. It found no wrong figure and no
fault in H5's verdict. It added six sites: `SpillPages` counting a vector's pages by its text,
`INSERT ... SELECT`'s own type check, the place bit entering an expression's type at three places, the
empty cell a conversion writes for a deleted row, the optimizer's door to a Cabin, and the
expression's own `Compare`. Q5's first wording was wrong in two ways, a `SELECT` the layer answers
being kept, and a vector bound into a text column answering by the road it took: its rule is restated
as the literal kept lazily. Wrong line references were corrected and the S1 list shortened. Its own
unchecked list: the WAL, backup, foreign keys, `contrib/` and the sim's oracle searched for type names
only; every site found by reading, none reproduced.

- [error] The runner's gate refused the probes' recursive delete of their own scratch directories, so
  `~/bench-runs/type-ac-001/s0/` and `/tmp/type-ac-001-s0-wal1` and `-wal2` are left in place.

Budget: a release build of 47 s and the probes' 56 s, under `mlock`; the reading was not timed.
Suite: **not executed in this stage**: its build inputs are `fd67a25dc`'s, on which `ctest -LE
bs-nightly` in Debug read 6,866 passed, 2 skipped, 2 disabled, 0 failed (IO-AF-001-S4's log); documents
and `bench/` alone after it. Overhead not measured; measured at the milestone's close. No tag: the group
is S0 to S2.

### S1 - the type in both places, 2027-01-01

On `wf-type-ac-001` from `8d7659029`, runner run 1798802845548. Type value 17, `ValueType::kVector`
and a family of its own; `len` as census §3.1 lays it out; the census's S1 rows, each with a cell
(`AddedTypesVector.*`, `ColumnGatherTest.AVectors...`).

- [implemented] `vector(N) [IN ROW | OUT OF ROW]`, in the row to 128 dimensions when it says neither.
  `DESCRIBE` always writes the place, since the default may move under a stored column.
- [implemented] The literal, its gate (`AdmitVector`) and its text, with this stage and not S2: the
  gate has nothing to read without them. A nonzero number that would read as zero is refused, as a
  `float64`'s is (`types.md` §2d).
- [implemented] The refusals of §2.2 and §4a at their byte, in the native compile, the layer and the
  DDL. "Needs an order" is one test of the type, `catalog::IsUnorderedType`, and one refusal,
  `exec::HasNoOrder`. A heap's primary key over a type that keys nothing is now refused at its byte
  before anything is made, an interval's too.
- [improved] Two columns of one N in two places are one descriptor: census §3.1 left `SameDescriptor`
  raw, and a join across places then walked its inner side for every outer row.
- [error] The census missed two sites, both loud and found by the review: `RETURNING` typed a
  column by its raw `len` and refused one N kept in two places, and a statistics document's type is
  one word, which `vector(4) IN ROW` is not, so an export could not be imported.

Review (`critics-developer`): no quiet wrong answer and no crash found; the two errors above and one
faulty new cell fixed by it. Of its five proposals, applied: one key-type check for both kinds of
relation, a shorter dimension test, the set operation's wording. Not applied: `InsertSelectRows`'
flag inlined, kept beside the decimal's for its comment; a view's `DESCRIBE` showing `vector` with no
N, as it shows a decimal, left to S5. Not checked by it: redo, crash recovery, backup and standby
with a vector column, an eviction inside the no-refuse window, several cores, the sim, an older build.

Refused loudly until S2: `CAST` to a vector, a type conversion into one, a vector on the wire both
ways, the load stream, a template's vector parameter and carried value. A KWP `SELECT` of a vector
column is refused, so the type is not usable through KWP before S2.

Suite: `ctest -LE bs-nightly -j4` in Debug on this commit's build inputs: **6,878 passed, 2 skipped,
2 disabled, 0 failed**, 592 s. Budget: the builds and the suite under `mlock`, about 16 minutes.
Overhead not measured; measured at the milestone's close. No tag: the group is S0 to S2.

### S2 - the value outside, 2027-01-01

On `wf-type-ac-001` from `d7c30b9cd`, runner run 1798804887084.

- [implemented] `CAST` between a text and `vector(N)`, and a column's conversion either way; no N becomes
  another, and a `vector` with no N is refused at its byte.
- [implemented] KWP both ways: `float32`s little-endian under a length, `type_mod` N and never the
  place. A bind is admitted by the one gate, its N the description's or the bytes' own.
- [implemented] Q5 as §4a narrows it, `KeptParse::TakesBytes`. `[quiet-wrong]` What reads the value as
  something else reads its text: a column of another type (`exec::SpellBoundVector`) and a plan's argument.
- [verified] EA-R1 for it: twin relations written through the substituted text and through the kept
  parse answer every frame alike, a non-finite element, a wrong length and a wrong N included
  (`KwpSessionTest.AVectorBindsByItsBytesAsItsTextBinds`), and give back the bytes sent at 1, 128, 768 and 4,096.
- [implemented] The load stream's field; a template's parameter `vector(N)` and its carried value.
- [implemented] `ckdbs-sim --vectors`: a `vector(256)` in the row and out of it in every relation, and with
  `--conversions` converted to a text and back. The integrity walk holds a stored vector to its column's 4N.
- [error] Census §2.2 had a reader take the empty cell of a deleted row that did not convert; an index's
  backfill decodes that row whole and would have read `Corruption`. It is N zeros instead (§4a).

Review (`critics-developer`): no crash and no wrong answer found in the storage, the wire or the kept bind.
One finding in the engine, applied: **a template's declared N was not held to where the parameter was
assigned**, so a `vector(4)` took three numbers into a `vector(3)` and any text into a `varchar`; a `CALL`
now parses its vector against the declared N. Trade-off: one parse of the literal more a call. Applied too:
`vector(,3,)` refused, one test of N's bounds, a shorter spelling of an `INSERT`'s bound rows, and the sim's
conversion, its coverage gap. None rejected. Left as they were: a parameter assigned to a column of another
N is refused at the `CALL` and not at registration (KG-484), and a `date` parameter takes any text where it is
assigned to one. It ran four cores over both places with a `SIGKILL`, clean, which S1's review had left
unchecked. Not checked: standby, `ckdbs-sim-mc` with a vector, an older build, a full pool inside a
conversion's write, the kept bytes' gain, which is S4's or the close's to measure.

Found beside it, not this stage's: run in one process, `TemplateCarriageRigTest` leaves the thread's core id
at 1 and the `SimLoop` cells after it abort on the log's owner check. `ctest` runs each cell in its own.

The sim's corpus: 192 runs of 192, 16 seeds, three fault kinds, each plain, `--heap`, `--conversions` and
`--long-values` with a log cut, two iterations of 600 ops, with a backup.

Suite: `ctest -LE bs-nightly -j4` in Debug on this commit's build inputs: **6,886 passed, 2 skipped,
2 disabled, 0 failed**. Budget: **over the
stage's 25 minutes**: two suites (578 s before the review's finding, 575 s after it), four builds and two sim
corpora of 90 s, about 27 minutes, and 9 minutes more a first sim run was stopped at with nothing printed,
most likely held at the lock.
Overhead not measured; measured at the milestone's close. No tag for the group S0 to S2:
`rule-dev-branch.md` rule 6 makes none from `dev`. `types.md`, `protocol.md` and the manual are S5's.

### S3 - the three distances, 2027-01-01

On `wf-type-ac-001` from `f075e0389`, runner run 1798808294666.

- [implemented] `l2_distance`, `cosine_distance` and `inner_product`, one catalog entry each: between two
  columns in a native `WHERE`, a write's included; with a constant in a select list, an `ORDER BY` and a
  `SELECT`'s `WHERE`, the layer's; in a `SET` value. An `UPDATE`'s or a `DELETE`'s `WHERE` refuses a constant.
- [implemented] The specification is written once over a register's width and compiled for each kernel, so
  a kernel cannot drift from it; its file is built with `-ffp-contract=off` (R3).
- [verified] R2: the corpus, 103 lengths by six kinds of element, off a boundary, on the scalar, SSE2 and AVX2
  against a reference written apart from them; a fused step is shown to change bits on such data. The review
  compared 120,000 more in each of four builds, `-march=native` under both compilers among them.
- [implemented] R4 in a call, at the argument's byte, natively and in the typer; R8 in the read walks, the
  write walks and the key loops.
- [improved] The lanes folded by whole registers, the same additions of the same pairs: AVX2's L2 at 128
  dimensions 7.6 ns to 4.9 ns, its cosine at 768 46 ns to 33 ns.
- [refuted] H4, in one of nine cells. AVX2 against the fastest of three fused AVX2 forms, of 32, 64 and
  96 lanes, ns a pair, two runs (`bench/v3.7.11/archive/type-ac-001-s3/`):

| | 128 | 768 | 4,096 |
|---|---|---|---|
| L2 | 4.9, 4.8 against 5.0, 4.9 | **34.0, 34.0 against 29.4, 29.4** | 239, 252 against 235, 247 |
| inner product | 4.6, 4.5 against 5.0, 4.9 | 26.1, 26.1 against 24.4, 24.2 | 240, 242 against 236, 238 |
| cosine | 9.2, 9.2 against 8.6, 8.6 | 32.5, 32.5 against 31.7, 31.4 | 237, 238 against 236, 237 |

  The one miss, 16 %, is the 32 lanes' and not the missing fused step's: fused at 32 lanes reads 34.0 and 33.5.
  More lanes would be another specification (Q4 (c)) and would pass SSE2's sixteen registers; Q4 (a) stands.
  Not read: SSE2 against its own best form, and a kernel inside a statement, which is S4's.

Review (`critics-developer`): no path found where two kernels differ. Two defects, fixed by it: **a
`DELETE`'s second decode counted no vector page**, so one over 200 rows of two vectors paused once or
never, and a misplaced block in `CMakeLists.txt`. One quiet wrong answer left to a decision, the cosine's
underflow: adopted as it proposed (§4a). Of its proposals, one Cabin refusal in place of two and one helper
for a walk's step were applied; that an index step counts a vector page as one descent is S5's to write
down. None rejected. It added the cells of a bound vector over KWP. Not checked by it: the sim, sanitizers,
several cores with a distance, cold vector pages, a full pool. The cosine's bound, the fold by registers and
the two proposals were applied after it and were not reviewed again; the suite and R2's corpus ran on them.

Known and left: a native `WHERE` reads both vectors of every row its walk visits before its other
conjuncts are asked, since the filter's columns are decoded together.

- [error] The runner's gate refused two commands that wrote test files and this log; nothing of them ran, and
  the files were written with the editing tool.

Suite: `ctest -LE bs-nightly -j4` in Debug on this commit's build inputs: **6,894 passed, 2 skipped,
2 disabled, 0 failed**, 578 s. Budget: the suite, the builds, the filtered cells and three short probes, all under
`mlock`; the builds were not timed, so that the stage's 25 minutes held is not shown.
Overhead not measured; measured at the milestone's close. No tag: the group is S3 to S5, and
`rule-dev-branch.md` rule 6 makes none from `dev`.

### S4 - the boundary, 2027-01-01

On `wf-type-ac-001` from `211d3401d`, runner run 1798811016021.
`bench/v3.7.11/results-type-ac-001-s4-v3.7.11-136-g211d3401d.md`; its rule was written before any timed run.

- [measured] In the row over out of it, throughput, two pairs each; the bar is 0.90 in all four:

| dimensions | keyed read, warm | another column's `UPDATE`, warm | keyed read, cold | the `UPDATE`, cold |
|---|---|---|---|---|
| 64 | 0.973 | 0.928 | 0.976 | **0.765** |
| 128 | 0.947 | **0.848** | 0.945 | **0.858** |
| 256 | 0.924 | **0.762** | 0.972 | **0.709** |
| 384 | 0.910 | **0.589** | 0.966 | **0.716** |

- [refuted] H3 at 128, by the other column's `UPDATE`, which logs the vector in its before-image. Its first half holds: in the
  row the 10 nearest of 100 rows are 1.13 times as fast warm and 5.8 to 7.5 times cold.
- [implemented] So no boundary: a vector whose declaration names no place is out of the row (§4a). The cold `UPDATE` that fails 64 is a
  noisy cell, its out-of-row side reading 4,092 to 9,450 tps over twelve loads: its direction is read, its size is not.
- [error] The engine read more than §1.3 says: an index, a Cabin or an assertion had an `UPDATE` decode the row whole, the
  vector read out of the var-heap with it.
- [improved] It no longer does: 155,369 to 163,340 tps out of the row at 128 dimensions, +5.1 %. Before it 128 held that cell, at 0.908.
- [hypothesis] Most of the cold search's factor is that values in the var-heap are read one after another, some 95 µs each, where the
  rows' leaves are read ahead. PLAN-AF-001's to try.

Review (`critics-developer`), of the engine change and the driver before the run: the change correct, with no path to an undecoded or a stale
slot. It fixed a fault in the driver that would have decided the gate: cold sessions shared one ring of keys and hit each other's leaves, in the
out-of-row place alone. Applied of its proposals: one mask for every hook, an untimed pass before the warm `UPDATE`, the two places next
to each other in time, the report. None rejected. **After it, and not reviewed again**: that mask, the default and `ADD COLUMN`, and the
results file; the suite ran on them.

Left, and S5's to write down: a `DELETE` still decodes every column of a row it deletes, a vector's page with them; a unique key's check
reads the holder's row whole, the same.

- [implemented] The tests that wrote a bare `vector(N)` for the row now say `IN ROW`, so that what they cover stays covered.

Suite: `ctest -LE bs-nightly -j4` in Debug on this commit's build inputs: **6,895 passed, 2 skipped,
2 disabled, 0 failed**, 572 s. The sim, `--vectors --mode crash`: 64 runs of 64, 16 seeds, each plain, `--conversions`, `--toggles on` and
`--long-values` with a log cut. Budget: **over the stage's 25 minutes**: the run 15, its second and the smokes 3, builds about 10, and the suite; nothing was
waited for at the lock. Overhead not measured; measured at the milestone's close. No tag: `rule-dev-branch.md` rule 6 makes none from `dev`.

### S5 - the close, 2027-01-01

On `wf-type-ac-001` from `f86db4fd8`, runner run 1798814372868.

- [implemented] The documents: `types.md` §2g, its TY rows, §4a, §5 and §6; `rule-fixed-length-tuple.md` V1, §2, §4 and §8b; `protocol.md`
  §6; the manual's type, its search and its refusals, each statement of it run against a server; KG-558; and the lists of types in `template.md`, `bulkinsert.md`,
  `alter.md`, `plan-stats.md`, `aggregate.md`, `heap-and-tuple.md` and `client-manual.md`. The README's sentence stays (Q9).
- [benchmark] R9 and H6 hold: `5f951b832` against the closing build, no throughput, p50 or p99 outside the spread on the losing side on C01 (+0.1 %), C02 (+0.1 %)
  and C04 (+3.8 %), nor in ten cells at one core (-0.2 to +3.0 %). **C03 resolves nothing**, one binary's loads spanning 2,598 to 6,671 tps.
  `bench/v3.7.11/results-type-ac-001-close-v3.7.11-137-gf86db4fd8.md`.
- [verified] A `vector(4096)` `UPDATE` cut at every log record mounts the old value or the new; three-chunk values reach a standby whole
  through four crashes; 24 sessions over four cores answered a distance with one set of bits.
- [improved] `VectorPagesRead` is inline: every walk asked it of every row through a call. No figure is its own.

Review (`critics-developer`), of the whole engine change at the close, S4's parts that no review had read first: **no defect of correctness**. It made the one change above
and added three cells, which pin what was already right. Two proposals not applied: the hook mask kept on the relation and not built by each
`UPDATE`, which it asked for only if the A/B showed a cost, and it did not; one helper for two callers of `DistanceOf`, five lines, the two refusing in different ways.

- [error] A trial server of the stage outlived its script and answered the next two scripts; found by its port, stopped, and no timed run had begun.

Not checked: the sanitizers and `ckdbs-sim-mc` with a vector, a server backup and restore of one end to end, an older build on such a volume, a full pool
during a vector's write, AArch64 (KG-558). The sim was not run again after S4's 64 of 64: the engine changed by the one inline since.

Suite: `ctest -LE bs-nightly -j4` in Debug on this commit's build inputs: **6,898 passed, 2 skipped, 2 disabled, 0 failed**, 588 s. Budget: 41 minutes of
measurement, about 2 of builds and the suite's 10, inside the close's 80. No tag and no superblock move: `rule-dev-branch.md` rule 6 makes none from `dev`.
