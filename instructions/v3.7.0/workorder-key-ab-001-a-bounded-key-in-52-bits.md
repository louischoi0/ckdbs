# Work order KEY-AB-001 - a btree's primary key bounded by its declaration, in a 52-bit Keystone, and a wider key sent to a heap

Status: **CLOSED 2026-12-31**, opened the same day, under auto gate (§4a); S0 to S5 landed, H5 refuted as
written by 0.3 % (S5's log). New letters in `KEY`
(`docs/rules/rule-document-ids.md` rule 2.3). It continues DR
(`instructions/v3.5.0/workorder-dr-primary-key-over-keystone.md`) and BK
(`instructions/v3.0.0/workorder-bk-keystone-48.md`).

Written by CLA on `key-ab-001-bounded-key-52` from `2b45d3ac`
(`origin/dev`), documents only, on the operator's words of 2026-12-28 (KST),
given in Korean and rendered in `raft-marks-2026-12-28.md` §3. **Nothing was
built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `KEY-AB-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `2b45d3ac`; `[measured]` with its results file;
`[design]` CLA's proposal, unbuilt; `[operator]` the operator's word;
`[quiet-wrong]` where a wrong choice turns a correct answer into a wrong one
with no error.

Related: `docs/spec/heap-and-tuple.md` §3.1b, §3.1c, §4;
`docs/rules/keystoneid-invariant.md` K4; `docs/spec/index.md` IX5;
`manual/sql/sql.md` (`CREATE TABLE`).

## 0. What KEY-AB-001 is

A btree stores its rows in the order of the Keystone id. A primary key whose
columns fit the id is stored in its own order; a wider one is scattered by a
hash (DR's F2). The operator requires that **a btree keep the order of its
primary key, whatever the number of columns** `[operator]`.

CLA first described a tree sorted by the key's bytes, which would give that
to every key and change the identity under every index, lock, log record and
foreign key. The operator chose the bounded form instead:

1. **The user may bound a key column in the declaration**, so that `int32`
   and `int64` columns take only the bits they need.
2. **The Keystone id grows from 48 to 52 bits**, out of the word's reserved
   field.
3. **A btree admits only a primary key inside that range.**
4. **A wider key is a heap's**, and the manual says so.

```sql
CREATE TABLE order_line (
  w_id int32, d_id int32, o_id int64, ol_number int32, ...,
  PRIMARY KEY (w_id BITS 12, d_id BITS 4, o_id BITS 26, ol_number BITS 6)
) BTREE;                                                     -- 48 of 52 bits
```

What it gives up, by choice: an unbounded `int64`, a string or a decimal in a
btree's primary key. Which values fit is the user's to know in advance.

## 1. Survey

### 1.1 The word `[source-read]`

- The Keystone word is `id:48 | flags:8 | reserved:8`, bytes 0-5, 6 and 7
  (`include/kds/storage/keystone.hpp`). `flags` and `reserved` are written 0
  and read by nothing. **The four bits above the id are `flags`', not
  `reserved`'s**, so taking them from `reserved` moves `flags` up by four:
  `id:52 | flags:8 | reserved:4`. BK took eight bits the same way.
- Most of the tree reads `kKeystoneIdBits` or `kMaxKeystoneId`. **Four places
  do not follow the constant by themselves**:
  - a Waystone trail's packed key, a 16-bit step id above the id, asserts
    `16 + kKeystoneIdBits <= 64` (`include/kds/exec/trail_replay.hpp`). At
    52 it does not compile, which is the good case;
  - `kMaxTupleKey`, a literal `1 << 48` (`src/exec/kept_chain.cpp:15`).
    Left alone it is a quiet decline, or worse `[quiet-wrong]`;
  - `kHashedKeyIssuedBase`, `1 << 47` (`include/kds/catalog/rows.hpp`), F2's;
  - `Keystone::Encode` takes `reserved` as a whole byte and says it always
    fits; at four bits it does not.
- **Three 48s are not the id's and stay**: `kMaxTxnId`, `kMaxTrxId`, and a
  heap's rowid (32-bit page, 16-bit slot).
- A btree page's `min_key`, a separator, an index entry's tuple key, a lock
  key and an undo record's are eight zero-extended bytes already.

### 1.2 The key `[source-read]`

- **Embedded today**: up to four of `int8`, `int16`, `int32`, `date`, `bool`,
  48 bits together, each at its type's whole width
  (`include/kds/exec/embedded_key.hpp`; `catalog::KeyEmbeds`). An `int64`
  beside another column never embeds.
- **Four is two limits**: `kMaxEmbeddedKeyColumns`, four bytes in
  `sys.tables`' row, and `kMaxIndexKeyColumns`, an array of four in
  `sys.indexes`' (`include/kds/catalog/rows.hpp`). The second also bounds
  every secondary index, and a heap's primary key.
- `sys.tables`' row holds 64 retired bytes, written 0 and never read
  (`kRetiredNameOffset`).
- The id is the code plus 1, so a key that fills every bit has one
  combination that is refused.
- A value that does not encode leaves a read to the ladder's other arms
  (§3.1c): with bounds this becomes a common case (R6).
- **A volume mounts under one superblock version only**
  (`kSuperBlockVersion = 44`), and a backup restores under its own. A
  version moved is every existing volume reloaded.

### 1.3 What was measured before `[measured]`

- A 100-row range by the key, btree: 45.8 µs and 3 pages in key order,
  137.4 µs and 101 pages through F2's emulation
  (`bench/v3.5.0/results-dr-s0-premise-v3.5.0-114-ge9df68d02.md`, M9).
- F2's insert was 23 % to 27 % dearer than an issued key's with the same
  index, its data file 26 % to 28 % larger (DR §1.8).
- **The perf archive's schema gains nothing**: its clients already pack the
  key into one `int64` by hand (`ol_key = o_key * 100 + n`,
  `instructions/v3.6.0/tmpl-ab-001-s0-census-c-archive.md`). That arithmetic
  is what this order moves into the engine.

### 1.4 What it takes back

**DR-Q2 and DR-R10 are the operator's marks of 2026-11-23**: a btree carries
a primary key of several types and columns, a range over it served. This
order narrows them, on the later word: a btree carries such a key inside 52
bits, and the hashed form goes (R4).

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | A relation whose key is one `int64` first column costs what it did: point read, insert, update, range | throughput, p50 or p99 leaves A's spread |
| H2 | A bounded key reads, ranges and inserts as today's embedded key of the same width does | as H1, against an embedded key |
| H3 `[quiet-wrong]` | Id order is key order, and one key is one id, for every column count from 1 to 8, every bound and the edges of each | one differential cell differs from the same rows in a heap |
| H4 `[quiet-wrong]` | No reader of an id drops its top four bits | one id at or above 2^48 is not found, or found as another, by any access kind, lock, rollback, recovery, Cabin, trail, foreign key or index |
| H5 | An order's lines read by the leading columns touch the pages a hand-packed `int64` key touches | more pages are read for the same rows |

## 3. Rules

- **R1 - the word** is `id:52 | flags:8 | reserved:4`. The id is 1 to
  2^52 - 1; the other fields are written 0. K4's budget is 2^52 a relation.
- **R2 - the declaration.** `BITS <n>` after a column's name in the key's
  list, on an integer column: the column holds 0 to 2^n - 1 as a key. A
  column without it counts its type's whole width, as today. **The sum is at
  most 52**, over at most **eight** columns `[operator]`. Fixed for the
  relation's life; the catalog keeps each column's bits and refuses a row
  whose sum or bounds it could not have written.
- **R3 - a value outside its bound is refused**, `OutOfRange`, naming the
  column, its bound and the value's byte, on every path that places a row:
  `INSERT`, a key `UPDATE`, `ON CONFLICT`, bulk load, a template, a type
  conversion. Never truncated, wrapped or masked `[quiet-wrong]`.
- **R4 - a btree's declared primary key is the Keystone or embedded, and
  nothing else** `[operator]`. A key that is neither is refused at
  `CREATE TABLE`, before anything is made, at the key's byte. **The refusal
  tells the user what to do**: the bits the key needs, that a btree has 52,
  `BITS` where a column could take it, and `HEAP`. F2 is then made by
  nothing.
- **R5 - a heap is as it was**, but for eight key columns: any indexable
  type, no bound, the unique index the authority. `BITS` on a heap is Q5.
- **R6** `[quiet-wrong]` **A read's constant outside a bound names no row and
  is not a refusal.** An equality with it answers nothing, a range is cut to
  the bound (`BETWEEN 5 AND 999` on `BITS 4` is 5 to 15), a join key outside
  it matches nothing, `!=` and `NOT IN` keep every row. None of them may turn
  the read into a walk where the bound settles it.
- **R7 - the fast path is not touched**: no test, load or branch is added to
  a statement on a relation whose key is one `int64` first column (DR-R9).
- **R8 - one superblock move for the whole order**, landed with its first
  format change. A volume of an older version is refused by name, never read
  as the new one.

## 4. Items (KEY-AB-001-Q), CLA's proposals

§0's four points, the eight columns and "in the key's order" are the
operator's. Every item below is unmarked.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether and when it is opened | (a) now; (b) after the TPC-C work in hand | the operator's. The archive's scenarios gain nothing (§1.3), and every volume must be reloaded |
| Q1 | The spelling | (a) `BITS n` in the key's list; (b) `BITS n` on the column; (c) a range of values, `BETWEEN 0 AND 4095`, the bits derived | (a), the form shown to the operator. (c) reads better and wastes bits that are not a power of two; it can be added later over the same catalog form |
| Q2 | Negative values under `BITS` | (a) refused: 0 to 2^n - 1; (b) a signed form | (a): keys are counts and codes. A column that needs its sign is declared without `BITS` |
| Q3 | **`CREATE TABLE` with a wide key and no storage clause**, which means `BTREE` today | (a) refused as R4 says; (b) made a `HEAP`, the reply saying so | (a): a table whose kind depends on its key's width surprises later. The price: a `varchar PRIMARY KEY` with no clause, accepted today, is refused |
| Q4 | F2's code | (a) deleted with R4: no volume that holds such a relation mounts (R8); (b) kept unreachable | (a) |
| Q5 | `BITS` on a heap | (a) refused `Unsupported`: a heap has nothing to bound; (b) accepted and enforced as a check | (a) |
| Q6 | A single `int64` first column | (a) as today, 1 to 2^52 - 1, no `BITS`; (b) `BITS` admitted there too | (a): it is the Keystone itself, issued when omitted, and R7 protects it |
| Q7 | Secondary indexes of up to eight columns | (a) yes, the limit is one constant; (b) a primary key only | (a) |
| Q8 | A trail's packed key (§1.1) | (a) the step id given 12 bits, a chain past 4,095 steps recording no trail; (b) a two-word key | (a), if S0 shows no chain can pass it |
| Q9 | Existing volumes | (a) refused at mount, reloaded by the user; (b) a converting mount | (a), as at superblock 41. S0 states the steps a user takes |

## 4a. Marks

None of these is the operator's mark. Each is **CLA's proposal, adopted under
auto gate (runner run 1798711052967)**, 2026-12-31, and is the operator's to
change. An item stands as proposed until the stage that needs it adopts it.

| what | adopted in S0 |
|---|---|
| Q0 | (a): opened. The operator's standing word opened the run; no reason to wait was found |
| Q8 | (a), **with its condition refuted**: a chain can pass 4,095 steps. It then records no trail, whole, and a replay passes over such an id. A trail is advisory, so the cost is a descent (census §5) |
| Q9 | (a): refused at mount, reloaded by the user; the steps are census §6's |
| **A fifth place for §1.1** | an index step's key set packs its leaf in 16 bits below the key: S1 makes it 12 (census §1.1) |
| `n` in `BITS n` | 1 to the type's non-negative bits: 7, 15, 31, and 52 for `int64` and `uint64`; more is refused by name. No `BITS` on `bool` or `date` (census §2) |
| Where the bits live | `sys.tables`' row, beside the key's positions; in memory a byte of the column's row, never `len` (census §1.4) |
| **How R6 finds no row** `[quiet-wrong]` | the bound is judged by each execution's literal, never by a kept mark; and "does the `WHERE` pin the key whole" is asked of the shape alone (census §3.2) |

Adopted in S1, 2026-12-31, each **CLA's proposal, adopted under auto gate
(runner run 1798711633622)** and the operator's to change:

| what | adopted in S1 |
|---|---|
| Q7 | (a): `kMaxIndexKeyColumns` is 8, a secondary index's and a heap key's too |
| An index list's cap | 4,096 values, the twelve bits themselves. S0 kept 65,536 with the last leaf shared; the grammar admits no more than 4,096 conditions, so no list is longer and the sharing had no case |
| A bounded column's code | in the encoder now, not in S2: a stored bound that the encoder ignored would be a wrong id with no error. R3's text and byte, and R6, stay S2's |

Adopted in S2, 2026-12-31, each **CLA's proposal, adopted under auto gate
(runner run 1798713405010)** and the operator's to change:

| what | adopted in S2 |
|---|---|
| Q1 | (a): `BITS n` in the key's list, and not on a column's own `PRIMARY KEY` |
| Q2 | (a): 0 to 2^n - 1, no negative value |
| Q5 | (a): `BITS` on a heap refused `Unsupported` |
| Q6 | (a): a single `int64` key takes no `BITS`, `Unsupported`, wherever it is declared |
| A key with `BITS` that does not embed | refused in S2 already, at the key's byte: until S3 it would be hashed, its bound enforced by nothing |
| **R7, one exception** | the empty test of a block reads one byte a conjunct, its column's bits, on every relation, a single `int64` key's too. S0's design (census §3.2) implies it and R7's letter forbids it; H1 reads its cost at the close |
| `WriteKeyOf` | answers by the shape on **every** embedded key: `b BETWEEN 5 AND 5` no longer pins a key column, so a key `UPDATE` by it is refused as the contract says. Two parameters equal at a template's registration passed as one key before |
| `sys.columns.key_bits` | the bits each embedded key column takes, bounded or not; NULL elsewhere |

Adopted in S3, 2026-12-31, each **CLA's proposal, adopted under auto gate
(runner run 1798715693243)** and the operator's to change:

| what | adopted in S3 |
|---|---|
| Q3 | (a): a table with no storage clause is a `BTREE`, and its wide key is refused. A `varchar PRIMARY KEY` with no clause, accepted until now, is refused |
| Q4 | (a): F2's code is deleted. Its premise holds but for a volume written by a build between S1 and S3, which is superblock 45 and may hold a hashed relation: that relation is refused `Corruption` where it is loaded, "carries key form 2" |
| R4's code | `InvalidArgument`, as a ninth key column's and a `BITS` out of range are; a wide key is not `Unsupported`, though a btree can admit none |
| R4's advice | the widest integer column of the key is the one named for `BITS`, and none where no bound could make the key fit; `HEAP, without BITS` where the key has one, since a heap refuses it (Q5) |

Adopted in S5, 2026-12-31, each **CLA's proposal, adopted under auto gate
(runner run 1798718660876**, the last two **run 1798725982756)** and the operator's to change:

| what | adopted in S5 |
|---|---|
| The method | `DEV-TMPFS`: the milestone's cost is CPU, read where CPU binds. The method is the operator's to name |
| The arms and the rule | `A` and `A2` one binary of `fa8c027ae`, `B` the closing one; a cell is refuted where `B`'s median lies outside their loads' spread on the losing side (`bench/v3.7.11/archive/key-ab-001-s5/rule.md`) |
| A checkpoint in a cell | none: `checkpoint_interval_ms = 600000` in `keys` |
| A fourth run of `keys` | CLA had written that none follows the third; withdrawn for the operator's instruction that a measured regression is fixed and the gate re-run. All four readings are reported |
| C01 and C02 | not repeated on the closing commit, the budget being spent (KG-554) |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census and the proof, no build: every reader and writer of an id and each literal 48 (H4); the encoding's order and uniqueness over bounds (H3), the reserved combination included; every table in tests, tools, drivers and extensions that declares a wide key on a btree (R4 breaks each); Q8, Q9 | `key-ab-001-s0-census.md` |
| S1 | The word and the catalog, one superblock move: 52 bits, the four places of §1.1, eight key columns in both rows, each column's bits | code, cells at ids from 2^48 to 2^52 - 1 for every structure of H4, `keystoneid-invariant.md`, `heap-and-tuple.md` §4 |
| S2 | The declaration and the encoder: `BITS`, R3 on every path, R6's reads, the range, the key's `UPDATE`, `ON CONFLICT`, the join; `DESCRIBE` and `sys.columns` show the bits | code, H3's differential against a heap, `heap-and-tuple.md` §3.1c, `manual/sql/sql.md` |
| S3 | The btree's limit: R4's refusal and its text, F2 removed, the tables S0 found moved to `HEAP` or bounded | code, cells, the same texts |
| S4 | The manual whole: the choice between `BTREE` and `HEAP` by key, how to choose `BITS`, what happens when a bound is outgrown, 2^48 to 2^52 wherever it is named; `README.md`'s terminology line | `manual/sql/sql.md`, `README.md` |
| S5 | The close: H1, H2, H5; C01 and C02 for no loss | `bench/<version>/results-key-ab-001-close-<describe>.md`, `known-gaps.md` |

The full suite and a `critics-developer` review stand at each stage that
lands code.

**In the manual already**, landed with this order because it is true of the
tree today: a key that does not embed is better on a `HEAP`. S3 turns the
advice into the rule.

## 6. What KEY-AB-001 does not do

- No tree sorted by a wide key's bytes, and no Keystone wider than its word.
- No bound changed after `CREATE TABLE`: a relation that outgrows one is
  made again with a wider one. The manual says to leave room.
- No reference by a primary key's own value: a child holds the parent's
  Keystone id, as today.
- No string, decimal, uuid or timestamp in a btree's primary key.
- No automatic choice of bits from the data.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-28

Documents only, from `2b45d3ac`. Nothing built or measured; the suite not
executed; no review. §1.1's four places come from a search for the constants
and for literal 48s in `src/` and `include/`; a site that spells the width
another way is S0's to find.

### S0 - the census and the proof, 2026-12-31

On `wf-key-ab-001` from `fa8c027ae` (`v3.7.11-49-gfa8c027ae`), no engine code:
`key-ab-001-s0-census.md`.

- [refuted] H4 as the tree stands: a fifth place packs an id, an `IN` list's
  index step, and answers `Corruption` at or above 2^48. S1's to mend.
- [verified] H3 on a model of the encoding, not on the engine: 688,298 keys
  of 1,012 small shapes and 160,416 edge keys of 3,200 shapes to 52 bits, in
  order and one id each
  (`bench/v3.7.11/archive/key-ab-001-s0/encoding_proof.out`).
- [discarded] An empty read found by a mark set when its literal is coerced:
  a template's kept `UPDATE` changes the literal and keeps the mark.
- Reviewed by `critics-developer`: 7 findings and 4 cuts. The findings are all
  applied; of the cuts, the repeated list, one table row, the fitting packings
  and one bullet of §7. The heaviest finding was the discarded mark, which the
  first draft proposed.
- **Suite: not executed in S0.** No build input changed: `src`, `include`,
  `tests`, `sim`, `contrib`, `cmake`, `scripts` and `CMakeLists.txt` equal
  `2d08a172e`'s, whose full suite read 6,713 passed, 2 skipped, 2 disabled,
  0 failed (HA-AA-001-S3).
- Overhead not measured; measured at the milestone's close. No budget spent:
  nothing was built or timed.

### S1 - the word and the catalog, 2026-12-31

On `wf-key-ab-001` from `7e2e908aa`, superblock 44 -> 45.

- [implemented] The word is `id:52 | flags:8 | reserved:4`; `Encode` refuses a
  `reserved` past 15. An index list carries its leaf in 12 bits below the key
  and a trail its step in 12 above it; an execution that finds a row at a step
  past 4,095 records nothing, and a replay passes over such a step. A kept
  chain takes every id.
- [implemented] Eight key columns in both catalog rows, and each embedded
  column's bits in `sys.tables`' beside its position, in 16 of the 64 retired
  bytes; checked at the door and at every load. A bound on a column outside
  the key is refused. No statement declares one yet: `BITS` is S2's.
- [verified] H4 on the engine: one script over three bases of ids - a small
  one, one across 2^48 and one ending at 2^52 - 1 - gives one answer for each
  statement, on a btree and a heap (`tests/keystone_wide_id_test.cpp`): every
  access kind, a trail, a foreign key both ways, a unique index, an assertion,
  a Cabin, a rollback, a key `UPDATE`, and a crash with a loser in flight. One
  session: two ids apart in the top four bits are told apart in the lock table
  by a cell of their own.
- `(2147483647, 32767)` on `(int32, int16)` is now a key, at id 2^48.
- Reviewed by `critics-developer`: no engine defect; a stale cell, eight
  statements 48 bits had left, four weak tests, five cuts. All applied. The
  weak test that mattered: a wrapped `int64` past its bound was refused by the
  wrong check in the cell, and the guard for it had none.
- **Suite**: 6,730 passed, 0 failed, 2 skipped, 2 disabled, 492 s in `./build` at
  `-j4`. The run before it had 5 red cells, all pins of the old widths or the
  old index row (two are goldens, re-pinned with the reason).
- Not in S1: `README.md` and `manual/` still say 48 bits and four columns (S4).
- `Schema` is 8 bytes larger, as S0 said. Overhead not measured; measured at
  the milestone's close. No measurement budget spent.

### S2 - the declaration and the encoder, 2026-12-31

On `wf-key-ab-001` from `5c1034651`; no format change.

- [implemented] `BITS n` in a btree's `PRIMARY KEY` list, refused by name and
  byte where it bounds nothing. R3 at the one door, `EmbeddedRowId`, before the
  window is asked: the column, its bound, the value and its own byte. R6 by the
  bits a compiled comparison carries, judged by `EmptyBy` at each execution; a
  range's ends cut to what the column holds; and where a key's values can be no
  row's, the lookup of id 0 in place of a walk. `DESCRIBE` and `sys.columns`
  show `key_bits`.
- [verified] H3 on the engine: 48 random key shapes of one to eight columns,
  bounded and whole-width, `date` and `bool` among them, answer 40 statements
  each as a heap with the same rows does - equalities, one- and two-sided and
  strict ranges, `!=`, `IN`, `NOT IN`, `OR`, `UPDATE`, `DELETE` and a join by the
  whole key - one constant in three outside its bound
  (`tests/bounded_key_test.cpp`).
- [verified] A template's kept `UPDATE` is judged by each call's value: a call
  outside the bound writes nothing and the next one inside it writes its row.
- A value list whose every value is outside a bound is walked, as one inside is.
- Reviewed by `critics-developer`: no engine defect; twelve findings, all
  applied, R7's as the exception in §4a. The two that mattered were tests: R3's
  code was not asserted, and a `uint64` past int64 had no cell.
- **Suite**: 6,743 passed, 0 failed, 2 skipped, 2 disabled, 487 s in `./build` at
  `-j4`, thirteen cells more than S1.
- Not in S2: the key past position 255 has a clause in the refusal and no text of
  its own (S3); the manual whole (S4).
- Overhead not measured; measured at the milestone's close. No measurement
  budget spent.

### S3 - the btree's limit, 2026-12-31

On `wf-key-ab-001` from `f7c0ed209`; no format change.

- [implemented] R4: a btree's key that is neither the Keystone nor embedded is
  refused before anything is made, at the key's byte: the bits it takes, `BITS`
  on the column it would help, a type no code holds, a column past position 255
  by its own text, and `HEAP`. The catalog refuses a btree with a hidden
  Keystone and no embedded key, at its door and at every load.
- [discarded] F2: `exec/hashed_key`, `kKeyFormHashed`, `IndexProbe::home`, the
  insert's home, the read's descent to it and `TUPLE_KEY (HOME)`, with their
  cells and seven of `known-gaps.md`'s entries (KG-443 to KG-448, KG-452).
- [implemented] The tables of census §4 moved to `HEAP` or bounded, the token
  recipe users were given (`docs/spec/client-manual.md` §3) to `HEAP`. The tools
  of closed milestones are left, each a record of its own version.
- [verified] The simulator's keyed relation is an embedded key, `id BITS 20`,
  one time in two: its cells reconcile, and 24 runs beside them (seeds 101 to
  112, clean and crash, two iterations of 2,000 operations at most, shapes on)
  had no failure.
- [error] The refusal first named the key's first integer column, `a` in `(a
  int8, k int64)`, which no bound of `a` could help, and `HEAP` to a key with
  `BITS`, which a heap refuses. Found by the review; mended, with cells.
- Reviewed by `critics-developer`: those two, Q4's premise (§4a), five documents
  and comments F2 had left behind, two cells of a held view lost with F2's (put
  back on a heap, `tests/primary_key_test.cpp`), two cuts. All applied.
- **Suite**: 6,729 passed, 0 failed, 2 skipped, 2 disabled, 492 s in `./build` at
  `-j4`, on the reviewed tree; F2's cells are gone from the count.
- Not in S3: the manual whole, `README.md` and the reload steps (S4).
- Overhead not measured; measured at the milestone's close. No measurement
  budget spent.

### S4 - the manual whole, 2026-12-31

On `wf-key-ab-001` from `50df13917`; documents only.

- [implemented] `manual/sql/sql.md`, "Choosing a primary key": `BTREE` or `HEAP`
  by the key, how to choose `BITS`, and what to do when a bound is outgrown.
  `manual/server/server.md` §7: moving an older volume's tables, census §6's
  steps; its paragraph of every version since 20 is cut to the one this build
  mounts. 48 bits to 52 wherever the id's width is named, `README.md` included.
- [verified] The steps were run on release servers of `fa8c027ae` (superblock 44)
  and `50df13917` (`bench/v3.7.11/archive/key-ab-001-s4/`): the older volume is
  refused and left as it was, and its rows joined to four parents read the same
  after the move, 27 of 27 ids of the bounded table being new; a bound widened
  keeps a child's joins and a grandchild's, 11 rows each.
- [error] The first draft's steps lost data without an error: a child loaded
  without its own ids left the tables that reference it on other rows. Found by
  the review, which ran them. It also found steps in an order the engine refuses.
- Reviewed by `critics-developer`: eight findings in the two procedures, and
  statements older than this order (which tables have a hidden key, a heap as a
  parent in `foreign-keys.md`). All applied but one part: a warning both
  procedures give is kept in both, as the review itself advised. Three were run
  by the review and not by the drill: an assertion's and a plan's refusal of the
  `DROP`, a transition's of a loaded row, and a sort past `sort_max_rows`.
- **Suite: not executed in S4.** No build input changed: S3's run, 6,729 passed,
  0 failed, 2 skipped, 2 disabled, stands for the same `src`, `include`,
  `tests`, `sim`, `contrib`, `cmake` and `CMakeLists.txt`.
- Overhead not measured; measured at the milestone's close. No measurement
  budget spent; two release builds took 84 s, and are the close's two arms.

### S5 - the close, 2026-12-31

On `wf-key-ab-001` from `604baa26e`, code to `b2e06c69e` (`v3.7.11-57-gb2e06c69e`):
`bench/v3.7.11/results-key-ab-001-close-v3.7.11-57-gb2e06c69e.md`, `DEV-TMPFS`.

- [verified] H1 and H2 at `b2e06c69e`: no figure on the losing side of the opening
  commit's spread. An `int64` key's point read +0.36 % in throughput, a bounded
  key's +2.00 %, its range +3.61 %. **The fourth run of the rule**: the three before
  it were each red in one cell, on `50df13917` (the `int64` range, -1.19 %), `11895e699`
  (the bounded range, -0.73 %) and `2f434b801` (the bounded read's p50, +0.44 %).
  A loss under about 2 % is not excluded: two builds differ by as much (KG-554).
- [improved] What each red run led to: the Keystone id of a payload read inline;
  a filter's integer and the Keystone word loaded whole (`base/little_endian.hpp`);
  a read by an embedded key naming its values where they lie.
- [refuted] H5 as written, by 0.3 %: 2.1465 pages an order against 2.1400 for the
  archive's packed row, which is 4 bytes narrower. Equal at an equal width; the
  hashed form it replaces read 11.0177.
- [measured] C01 +1.89 % and C02 +1.67 % in throughput, no loss, at `11895e699`; not
  executed on the two commits after it (KG-554).
- [error] A standby cell damaged nothing one time in 256, writing the byte the
  segment already held; mended (`tests/standby_follow_test.cpp`).
- Reviewed by `critics-developer` at each code change. On the last: no defect; the
  header's comment applied; pointers through the join's probe not taken, a change to two
  more files with nothing measured.
- **Suite**: 6,729 passed, 0 failed, 2 skipped, 2 disabled, 495 s in `./build` at
  `-j4`, on `b2e06c69e`'s build inputs.
- **Budget: over**, about 125 minutes against the close's 80, from the three re-runs.
- **The tag is not made.** The superblock's move raises `y`: `v3.8.0`, due on
  `f3c9dd1f4`, the close's merge into `dev`. The runner's gate held the tag command,
  so it is the operator's to make.
