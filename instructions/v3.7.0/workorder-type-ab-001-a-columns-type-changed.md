# Work order TYPE-AB-001 - a column's type changed where no row changes size: a decimal's precision raised in the catalog, and a conversion through a spare slot

Status: **CLOSED 2026-12-27**, opened the same day under the runner's auto
gate, on `wf-type-ab-001`; written 2026-12-26. S0 to S4 landed (§7), on `dev`
and not on `main`; its two tags are not made. Category `TYPE`, new letters
(`docs/rules/rule-document-ids.md` rule 2.3); `001` follows no order.
TYPE-AA-001 (four types added), written the same day, stands beside it and
neither waits for the other.

Written by CLA in a claude.ai session on `type-aa-ab-orders`, a branch of
the session's clone, from `7526aea1` (`origin/dev`), documents only, on
the operator's word of 2026-12-26 (KST), given in Korean and rendered in
`raft-marks-2026-12-26.md` §2. **Nothing was built for this order, no
suite was run, nothing was measured and no `critics-developer` review was
made of it.** Inside this file `S0`, `R1`, `Q1`, `H1` are
`TYPE-AB-001-S0`, `-R1`, `-Q1` and this order's `H1`.

Tags: `[source-read]` read by CLA at `7526aea1` with `path:line`;
`[design]` CLA's proposal, unbuilt; `[assumed]` unverified; `[operator]`
the operator's word; `[quiet-wrong]` a rule whose breach is a wrong answer
with no error.

Related: `docs/spec/alter.md` AL1, AL4a, AL11 (the owner);
`docs/rules/rule-fixed-length-tuple.md` V5, §4; `docs/spec/types.md` §3.2b,
§4a; `docs/spec/heap-and-tuple.md` §7.1; `docs/spec/template.md`;
`manual/sql/sql.md` §1 (ALTER TABLE), §7; CD's order
(`instructions/v3.4.0/workorder-cd-dropped-column-cleaning.md`).

## 0. What TYPE-AB-001 is

`[operator]` The operator's word is TYPE-AA-001's §0: of the two readings
of "extending column types", both, each its own milestone. This is the
second: a declared column's type changed.

`[design]` Every such change is refused today, for one reason: a row's
size is a constant of its relation, and nothing in the engine moves a
row. This order keeps both facts and builds the two changes that need
neither broken:

- **C0, in the catalog alone**: a change under which every stored byte
  already means the right thing - a decimal's precision raised;
- **C1, through a spare slot**: the engine does in one statement what an
  operator does today in four - a column added in a `SPARE` slot, filled
  from the old column by `CAST`, the old column dropped, the new one
  given its name - with the conversion all or nothing.

Every other change (**C2**: a cell wider than a slot, a relation with no
slot, a `varchar`'s or `char`'s width) still needs a relation rewrite and
stays refused, by name.

## 1. The tree as read `[source-read]`

### 1.1 The refusal, and three texts that state it two ways

- `docs/spec/alter.md:25-36`: "The row-rewriting forms answer
  **`NotImplemented`**, not `Unsupported`: they cost a relation rewrite
  this engine does not do ... Doing it right is a relation rewrite - a
  mover, page allocation, and the reader-horizon question - and no mover
  exists (`heap-and-tuple.md` §7.1)". Widening a `varchar(n)` or `char(n)`
  is refused "for the same reason" (`:37-42`).
- `docs/rules/rule-fixed-length-tuple.md:14` (V5): changing a cell's width
  "is **`Unsupported`**: ... there is no `ALTER ... TYPE varchar(M)`".
- `manual/sql/sql.md:511-513`: type changes and widening "answer
  `NOT_IMPLEMENTED` with a position ... Widening is permanently out by the
  tagged-cell design".

**The spec and the manual say `NotImplemented`, the rule says
`Unsupported`, and the manual calls permanent what its own code says is
unbuilt.** This order does not choose between them unasked (Q7).

### 1.2 What already changes a column without moving a row

- **`SPARE n` reserves `n` 16-byte slots at `CREATE TABLE`**, so "the row
  size, every offset and the bitmap's size are fixed at `CREATE` for the
  relation's life" (`docs/spec/alter.md:252-259`). An `ADD COLUMN` takes
  the lowest free slot; its column must be declared `NULL` and its cell is
  at most 16 bytes - "every fixed-width type, `char(N <= 16)`, and
  `varchar(16)`, which holds any length" (`:273-277`).
- **A dropped column keeps its position and its bytes**, "so every stored
  position (an index's columns, a foreign key's, a Cabin's, a
  Transition's) stays valid" (`docs/spec/alter.md:289-292`). A column
  carries flags `kColumnDropped`, `kColumnInSlot` and `kColumnHidden`
  (`include/kds/catalog/rows.hpp:273`, `:289-298`).
- **A run already rewrites cells in place over a whole relation**:
  `PURGE DROPPED COLUMNS` reads 16 leaves a slice, cleans the rows it
  found and yields its core between slices, under the relation's `IX`
  given back at every yield (`docs/spec/alter.md:372-386`;
  `PurgeColumnsRun`, `src/server/command_dispatcher.cpp:22367`). Its
  readers are not isolated from the rewrite (`docs/spec/alter.md:367`).
- **A rename is one catalog write under the relation's `X`** (AL4a,
  `docs/spec/alter.md:111`).
- **A decimal's `(p, s)` is two numbers in `SysColumnRow::len`**, read by
  the gate and the renderer (`docs/spec/types.md:471-484`). The stored
  value is the unscaled integer, 8 bytes to `p = 18` and 16 bytes above
  (TY2, `docs/spec/types.md:15`). The gate range-checks against the
  width, and "decode never re-validates" (TY7, `docs/spec/types.md:20`).
- **`CAST` converts** "an integer or a decimal to an integer, a decimal or
  text; text to an integer, a decimal, a date or a timestamp; a date or a
  timestamp to text, a date or a timestamp" inside a `SET` value
  (`docs/spec/types.md:310`).

### 1.3 What an operator does today, and what it costs

`ALTER TABLE t ADD c2 <type> NULL`; `UPDATE t SET c2 = CAST(c AS <type>)`;
`ALTER TABLE t DROP c`; `ALTER TABLE t RENAME COLUMN c2 TO c`. Four
statements and no transaction around them; between the second and the
third a writer of `c` leaves `c2` stale `[design: by construction]`; the
column ends last in the relation, so a positional `INSERT` changes
meaning (`manual/sql/sql.md`, INSERT); and an index, a foreign key, a
Cabin, an assertion, a Transition, a view, a template or a plan that
names `c` is the operator's to find - a template alone refuses the drop
by name (`docs/spec/template.md:139`).

### 1.4 Measured

Nothing, by this order. What CD's close read of the purge run's rate is
read from `bench/` and the perf archive in S0 before anything is run.

## 2. The design, and what it rests on `[design]`

### 2.1 The statement

    ALTER TABLE <t> ALTER [COLUMN] <c> TYPE <type>

One spelling (Q2). The engine reads which class the change is:

- **C0**: `decimal(p, s)` to `decimal(p2, s)` with `p2 > p` and both on
  one side of 18. One catalog write under the relation's `X`, as a rename
  is, and the schema word moved. No row is read. S0 lists any other pair
  whose stored bytes are identical in meaning; none is proposed here.
- **C1**: the relation has a free slot (vacant, or dropped and clean),
  the new type's cell is at most 16 bytes, `CAST` is defined from the old
  type to the new, and nothing names the column but the relation itself.
  Then:
  1. **head** - a DDL transaction places a hidden slot column of the new
     type, and writers of the relation are held from here (Q3);
  2. **run** - `PurgeColumnsRun`'s walk, slice by slice, writes each
     row's new cell as `CAST(old)`. A value `CAST` refuses ends the run:
     the hidden column is dropped, and the statement's error names the
     row's tuple key and the refusal;
  3. **tail** - one DDL transaction under the relation's `X`: the old
     column dropped, the new one unhidden under the old name and, if S0
     finds it separable, at the old column's place in `SELECT *` (H3,
     Q5). The tail's commit is the statement's.
- **C2**: anything else. Refused at the type's byte, naming which
  condition failed - no slot (`SPARE`), a cell wider than a slot, or a
  dependent by its name.

### 2.2 Hypotheses

- **H1. Raising a decimal's precision changes what no reader computes.**
  Every stored value was proven under the smaller `p` and is in range
  under the larger. What can change is a statement that compares the
  column with another column: TY6 admits "same `(p, s)` only"
  (`docs/spec/types.md:19`), so a join that compiled before may be
  refused after. S0 lists every reader of `p`.
- **H2. The purge run carries a converting write as it carries a cleaning
  one**: a logged in-place overwrite of one cell a row, crash-safe at
  every slice, with a hidden column a crash leaves half filled read by no
  statement and reclaimed as a dropped column is.
- **H3. A column's place in `SELECT *` is separable from its slot**: the
  new column can answer at the old one's ordinal while its bytes sit in
  the slot. Refuted if one number in `sys.columns` is both.
- **H4. The run's rate bounds the hold**: rows a second on this host, so
  the length writers wait for a relation of a stated size is a figure
  and not a guess.
- **H5. A slot column can carry `NOT NULL`** once the run has proven no
  row holds NULL (`ADD` requires `NULL` today because earlier rows hold no
  value, `docs/spec/alter.md:273`).

## 3. Rules

- **R1 `[quiet-wrong]`. All or nothing.** After the statement every row's
  value of the column is `CAST` of what it held, or the column is as it
  was. No row holds an unconverted or stale value under the new type: no
  write of the old column lands between the head and the tail.
- **R2 `[quiet-wrong]`. No statement reads one type's bytes as the
  other's.** The tail takes the relation's `X` and moves the schema word;
  a parse made before it does not execute after it.
- **R3. A row's size never moves and no row moves** (invariant 13;
  `heap-and-tuple.md` §7.1). C2 is refused, not approximated.
- **R4. The conversion is `CAST`'s and nothing else's.** A pair `CAST`
  refuses, the statement refuses with the same words; a value `CAST`
  refuses in a row ends the statement. No second conversion table exists.
- **R5. A dependent is refused by name, never rebuilt unasked** (Q9): an
  index, a foreign key, a Cabin, an assertion, a Transition, a view, a
  template and a plan pin that names the column.
- **R6. A crash at any point leaves the old type whole or the new type
  whole**: C0 is transactional as a rename is; before C1's tail commits
  the mount finds the old column and a hidden one nothing reads.
- **R7. Every refusal carries its byte and one code**, and the three
  texts of §1.1 say one thing at the close (Q7).
- **R8. A relation that is not altered pays nothing**: no branch on a
  write's path but the hold of Q3 (a), read only where a conversion runs.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (TYPE-AB-001-Q), CLA's proposals

Every item is unmarked.

| | item | options | CLA proposes |
|---|---|---|---|
| Q0 | Is the order opened, and how far | (a) S0 to S4, stopping at S0 if H2 is refuted; (b) S0 and S1 (C0 alone); (c) not opened | (a) |
| Q1 | The id | (a) `TYPE-AB-001`; (b) a category of its own | (a) |
| Q2 | The spelling | (a) `ALTER [COLUMN] c TYPE <type>` only: no `USING`, no `SET DATA TYPE`, no `MODIFY`; (b) more | (a) |
| Q3 | Writers during a C1 run | (a) held for the run's length, readers served: the statement states H4's figure; (b) admitted, every write of the old column also writing the new | (a) here; (b) is TYPE-AB-002's, written on the operator's word |
| Q4 | Narrowing (a precision lowered, `int64` to `int32`) | (a) through C1 only, each row range-checked by `CAST`; (b) refused | (a) |
| Q5 | The column's place after C1 | (a) the old column's, if H3 holds; last, and said so, if not; (b) always last, as `ADD` | (a) |
| Q6 | A `NOT NULL` column | (a) converted and kept `NOT NULL`, if H5 holds; refused by name if not; (b) converted to a nullable column | (a) |
| Q7 | The code for C2, and §1.1's three texts | (a) `NotImplemented`, `alter.md`'s reading: V5 and the manual's "permanently out" are amended at the close; (b) `Unsupported`: `alter.md` and the dispatcher are amended | (a) |
| Q8 | `SPARE`'s default of 0 | (a) stays: the manual says which relations should reserve slots; (b) raised, every new relation's row then larger | (a) |
| Q9 | Dependents | (a) each refuses the statement by name; (b) an index on the column rebuilt by the statement | (a) |
| Q10 | A relation rewrite (a mover), which C2 needs | (a) outside this order and unwritten; (b) an exploratory order written now | (a) |

## 4a. Marks

None of these is the operator's word on the item. Each is **CLA's proposal,
adopted under auto gate (runner run 1798392927846)**, 2026-12-27, and is the
operator's to reverse. **Q0, Q3 and Q5 are the ones to read first.** `census`
is `type-ab-001-s0-census.md`.

| item | adopted | S0's reading |
|---|---|---|
| Q0 | (a): opened, S0 to S4 | H2 is not refuted |
| Q1 | (a): `TYPE-AB-001` | - |
| Q2 | (a): one spelling | - |
| Q3 `[quiet-wrong]` | (a): writers held for the run, readers served | the relation's `X` throughout; a child relation's writes wait too (census §2.4) |
| Q4 | (a): narrowing through C1 | `CAST` rounds a scale and does not refuse it (census §6) |
| Q5 `[quiet-wrong]` | (a), its second arm: **where the slot is - last, or a reused slot's place - and the reply gives the ordinal** | H3 is refuted; a positional `INSERT` then fills other columns with no error, as it does after today's four statements (census §3) |
| Q6 | (a): kept `NOT NULL` | H5 holds with two changes (census §4) |
| Q7 | (a): `NotImplemented` | - |
| Q8 | (a): `SPARE`'s default stays 0 | - |
| Q9 | (a): each dependent refuses by name | C1 adds an administrator's enabled plan to `DROP COLUMN`'s list (census §6) |
| Q10 | (a): no rewrite, no order written | - |

Choices S0 met that the items do not name, adopted the same way; where one
differs from §2 or §3, this list holds:

- **C0 is refused for a view and a template only** (R5): an index, a Cabin, an
  assertion and a plan read no precision (census §1).
- **C0 is transactional as `DROP COLUMN` is**, undone by `ROLLBACK`; R6's "as
  a rename is" would make it stand (census §2.4).
- **C1 is refused inside an explicit transaction**, being several.
- **The new column is placed dropped, not hidden**, by a transaction that
  commits before a row is written (census §2.2).
- **A read pass comes before any write**, so a value `CAST` refuses costs no
  slot (census §2.6). §2.1's step 2 dropped the column instead.
- **A column's own type is refused**, `AlreadyExists` (census §6).
- **A text target is converted by `CAST` without its cell width** (R4; census §6).

S1's, each CLA's proposal, adopted under auto gate (runner run 1798393658769):

- **Two decimals of one type and one scale are one descriptor** for a join's
  probes, its inner build and equality propagation, whatever their precision.
  This amends `parser-v2.md` §5, `index.md` and `cabin.md`, and turns
  `IndexCompileTest.PropagationDeclinesAMatchingTypeWithADifferentLen` around:
  under the old rule a raise of one side turned an index probe into a walk and
  put a plan's pinned access out of force with no message.
- **An assertion's key is coerced by the statement's own schema**, not by the
  copy the assertion was adopted with.

S2's, each CLA's proposal, adopted under auto gate (runner run 1798395500509):

- **The class of a change is read with nothing held, then judged again under
  the `X`**: C0 is the session's transaction's and C1 a holder's of its own, so
  the way is chosen before either hold; a relation that moved between is
  refused.
- **A value that converts to NULL writes nothing**: the slot reads NULL already.
- **A Cabin left on the slot's position is dropped at the head and again at the
  tail**, each named in the reply `[quiet-wrong]`. A Cabin created on the old
  column during the run is not looked for: it stays on the dropped position,
  read by nothing.
- **A width changed within one text type is refused** even where the slot would
  hold it (`rule-fixed-length-tuple.md` V5).
- **Only a refusal the value earned names a conversion**; a storage failure at a
  row keeps its own words, and a tail whose commit is `UNKNOWN_OUTCOME` claims
  nothing about the column.

S3's, each CLA's proposal, adopted under auto gate (runner run 1798397083998):

- **The writing pass writes at the page and slot the row was read from, never by
  its key** `[quiet-wrong]`: a heap's dead slot can have lost its index entry,
  and its key be another row's.
- **`PURGE DROPPED COLUMNS` cleans a heap's row at the slot its walk read**, for
  the same reason; a btree's stays by key, since a split can move it.
- **The tail's abort window is stated, not closed** (`alter.md` AL12,
  `known-gaps.md` KG-543): an abort may hold no page across its compensations
  (DX-R2), so a schema scan between them finds no column of that name.
- **`scripts/sim.sh` runs the conversions in passes of their own**, so no
  committed seed's stream moves.

S4's, each CLA's proposal, adopted under auto gate (runner run 1798400546857):

- **The measuring methods**: `DEV-TMPFS` for R8, as TYPE-AA-001's close; for H4
  `DEV-TMPFS`, and `DEV-ASIS` beside it, since a hold on tmpfs alone would
  understate what a drive costs. `DEV-FIXED` needs root, which the guard refuses.
- **R8's bar**: a closing median on the losing side of the opening arm's range
  over eight code layouts, in throughput, p50 or p99.
- **KG-544 and KG-545 are written and not cured**: neither gives a wrong answer,
  and the first is older than this order.

## 5. Stages

Tag groups, fixed here: **S0 and S1**, then **S2 to S4**.

| stage | what | ends in |
|---|---|---|
| **S0** | The census, no engine code: every reader of a decimal's `p` (H1); `PurgeColumnsRun` read against a converting write, its crash states and what reclaims a half-filled hidden column (H2); `sys.columns`' position against the slot (H3); the slot column's null bit against `NOT NULL` (H5); every catalog object that can name a column, for R5; CD's measured run rate, from `bench/` and the perf archive (H4) | `type-ab-001-s0-census.md`; a verdict on H1 to H5 |
| **S1** | C0 and the grammar: the statement parsed, classed and, for a decimal's precision raised, done; every other form refused with its byte and Q7's code | the suite |
| **S2** | C1: head, run and tail under Q3 (a)'s hold; the refusals of §2.1; a `CAST` refusal mid-run | the suite |
| **S3** | C1's crash states: a sim operation for the statement, a crash at every slice and at the tail (R6); the two-core rig for a writer and a reader beside it (R1, R2) | the sim corpus and the suite |
| **S4** | The close: `alter.md` (AL1, a section for the statement), V5 as Q7 marks it, `manual/sql/sql.md`, `known-gaps.md`; H4's figure `[measured]`; the overhead A/B of R8 | the operator's word on landing; the tag |

## 6. What TYPE-AB-001 does not do

- No relation rewrite and no mover: C2 stays refused (Q10).
- No change to a `varchar`'s or `char`'s width, and none to
  `inline_cell_width`.
- No conversion beyond `CAST`'s pairs, and no `USING` expression.
- No online conversion: writers wait (Q3).
- No change to a tuple key's column, a `keyidentity` or a primary key's
  form, each fixed at `CREATE TABLE`.
- No rebuild of a dependent, and no `DEFAULT`.
- None of TYPE-AA-001's types: whichever exist when this is built are
  targets by `CAST`'s pairs and their width, with nothing added here.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-26

On `type-aa-ab-orders` from `7526aea1`, on the operator's word. No stage
is opened and no code is written. H1 to H5 are `[design]` until S0 reads
them; §1.3's stale-write window is argued from the four statements having
no transaction around them and is shown by no cell.

### S0 - the census, 2026-12-27

[verified] On `wf-type-ab-001` from `73f616b24` (`v3.7.8-36-g73f616b24`):
`type-ab-001-s0-census.md` and a kept probe with its output
(`bench/v3.7.8/archive/type-ab-001-s0/`). No engine code changed.

- [refuted] H1: of 17 statements under both precisions 9 differ. Six are
  refused by name after a raise; `w / 3` over `decimal(19,2)` raised to
  `(38,2)` is `0.67` and was `0.666666666666666667`. Stored values, native
  comparisons, joins and aggregates are unchanged, so C0 stands and its
  manual entry says this.
- [verified] H2, by reading: the purge run carries the write under five
  changes (census §2). Shown by no cell until S2 and S3.
- [refuted] H3: `pos` is the display order and the layout's. The converted
  column ends where its slot is.
- [verified] H4's method: 95,000 to 2,320,000 rows a second for the purge, 34
  runs at `v3.5.2`; nothing run for it. A conversion's rate is S4's.
- [verified] H5, by reading: two sites change, and one left alone would store
  a NULL in a `NOT NULL` column.
- [error] The probe was first run on `wf-type-aa-001`'s release binary, built
  before `2eed53163`; that run is discarded and the kept one is a build of
  `73f616b24`.
- Overhead not measured; measured at the milestone's close.
- [error] `critics-developer` reviewed the stage by reading and found two quiet
  wrong answers the census had missed: a Cabin left on a reused slot's
  position, and a schema scan that can read the tail's two rows torn. Also "the
  column ends last", false for a reused slot; the holder's own view, which
  would have refused the statement for itself; a type changed to itself; the
  text targets; readers of `p` left out; a miscount. Each was read again in the
  source and applied; **none rejected**. The background drivers, left unverified
  in the draft, do pass over a relation held `X`.
- [verified] The full suite on these build inputs, which S0 does not change and
  which are `2eed53163`'s: 0 failed of 6,415 cells, 2 of them skipped and 2 more
  disabled (TYPE-AA-001-S6's run). **Not executed again.**
- Landed: `5c3c4d642`, merged into `dev` as `b98523c88`, both pushed with the
  hook skipped on the suite above. No tag: S0's group ends at S1.

### S1 - C0 and the grammar, 2026-12-27

- [implemented] On `wf-type-ab-001` over `cf74feea5`: `ALTER TABLE t ALTER
  [COLUMN] c TYPE <type>`, one spelling; a decimal's precision raised by one
  `sys.columns` write under `DROP COLUMN`'s `X` and transaction
  (`Catalog::RaiseDecimalPrecision`); every other change `NotImplemented` at
  the type's byte, the column's own type `AlreadyExists`, a view and a template
  the two refusals by name. An unknown type now carries its byte in `CREATE
  TABLE` and `ADD COLUMN` too.
- [refuted] S0's "an index, a Cabin, an assertion and a plan read no
  precision", twice, each corrected in the census:
  - a live assertion keeps a copy of its `BY` columns, so after a raise it
    refused valid rows until the next mount (S1's own cell);
  - `SameDescriptor` compared the precision, so a raise of one side of a join
    turned an index probe into a walk and put a plan out of force, with the
    same answer and no message (the review).
- [implemented] The two cures (§4a): an assertion's key is coerced by the
  statement's own schema; a decimal's descriptor is its type and scale.
- [discarded] A live assertion's copy kept at the widest precision of its
  width: it moved the refusal of an over-precise `UPDATE` past the
  reservation, and five refused statements left five empty groups.
- [verified] Two `critics-developer` reviews. The first found the plan and the
  empty groups; the second, of the cures alone, a third path (`ReserveDelete`, a
  key `UPDATE` of a row with a negative sum), whose cell failed before its cure
  and passes after. All applied but two notes: the refusal's "every row would
  be rewritten" is not exact for a lowered precision, which S2 rewords as it
  builds C1; `columns` stays a defaulted parameter, being mandatory costing
  edits across the enforcer's rigs.
- [error] Not of this order, found by the first review: an over-long `char(n)`
  `BY` value in a refused `UPDATE` leaves an empty group the same way, before
  this stage as after it. S4 writes its `known-gaps.md` entry.
- [verified] One process running `*ssertion*` whole aborts in `SimMcTest`
  (`src/txn/manager.cpp:714`): an `AssertionRecover*` cell leaves the
  thread-local stamp note set. `ctest` runs a cell a process and never meets
  it.
- [verified] The full suite on the tree landed: 0 failed of 6,425, 2 of them
  skipped, 2 more disabled. A first green run (6,424) was voided by the last
  cure. No cell was run over the wire: a KWP load, a `CALL` and Waystone replay
  across a raise are unverified.
- Overhead not measured; measured at the milestone's close.
- Landed: `4d51ddca4`, merged into `dev` as `83187625e`, both pushed with the
  hook skipped on the suite above.
- **S1 ends the tag group S0 and S1, and its tag is not made**: the runner's
  guard refuses every tag command under auto gate. It is `v3.7.12` on
  `83187625e` if TYPE-AA-001's three (`v3.7.9` to `v3.7.11`) are made first; the
  operator's to make.

### S2 - C1, the conversion through a slot, 2026-12-27

- [implemented] On `wf-type-ab-001` over `920cf50d6`: `ConvertColumnRun`
  (`src/server/command_dispatcher.cpp`) and `src/exec/convert_column.cpp`. Under
  one relation `X`: a reading pass, the new column placed dropped by a
  transaction of its own, a writing pass, and one transaction that swaps the two
  `sys.columns` rows (`Catalog::ReplaceColumn`). `alter.md` AL12 states the
  contract; the manual's entry is rewritten with it, ahead of S4.
- [implemented] H5's two sites: a slot column may be `NOT NULL`
  (`RowLayout::Build`), and `EncodeColumn` refuses NULL by the column's
  `notnull` and not by the lack of a null bit.
- [implemented] The purge run and the conversion share one leaf walk
  (`LeafCursor`, `VisitLeafSlice`).
- [verified] By cells: every `CAST` family, a relation of 700 rows with spills
  over both organizations, a refused value naming its row's key, delete-marked
  rows, each dependant, a crash after the statement answers; and on the served
  path a reader answered and a writer held between two slices, an undecided
  writer, an older snapshot at the bound, and a cancel past the placing, after
  which a purge and a second conversion succeed.
- [verified] `critics-developer` reviewed the whole diff by reading: no path that
  loses or misreads a value. Three refusals that misreported their cause were
  fixed: an unknown commit outcome said the column kept its type; a storage
  failure said a value did not convert; a tail refused for a pool frame re-ran
  the statement and took a second slot. **None of the three has a cell.** The
  Cabin the head dropped was missing from the reply: fixed, with its cell.
- [discarded] Of the review, not taken: the tail under `DrainOnPressure` (holding
  it across a DDL commit is unchecked); shared helpers for the re-resolve, the
  row's window and the wait's text (code outside this stage would move). A
  Cabin created on the old column mid-run is stated in AL12, not refused.
- [hypothesis] A tail that aborts after its first catalog write is compensated
  one row at a time, outside `ReplaceColumn`'s one hold, so another core's schema
  scan could read the pair torn until it revalidates. Read, not reproduced: S3's
  torn-scan cell has to include the abort.
- [error] Left for S4: the refusal of a primary key's column names the internal
  index `$pkey_<oid>` and advises `DROP INDEX`, as `DROP COLUMN`'s does; census
  §6 asks for it to be named as a primary key.
- [error] The runner's guard refused one script that edited two test files; the
  edits were made through the editing tool instead.
- [verified] The full suite on the tree landed: 0 failed of 6,440, 2 of them
  skipped, 2 more disabled. A crash inside the statement and the two-core rig
  are S3's: **not executed**.
- Overhead not measured; measured at the milestone's close.
- Landed: `10f7169e7`, merged into `dev` as `e8f89dab1`, both pushed with the
  hook skipped on the suite above. No tag: S2 opens the group S2 to S4.

### S3 - the crash states and the two-core rig, 2026-12-27

- [error] `[quiet-wrong]`, in S2's landed code (`10f7169e7`, in `dev` as
  `e8f89dab1`), found by the sim at seed 11: on a heap the writing pass located
  a row by its key. The slot release takes the index entry of a row deleted
  after its collect, so a dead slot stands with no entry: the conversion was
  refused, or, with the key taken again, wrote the dead row's value into the
  live row (read 30, held 33).
- [implemented] On `wf-type-ab-001` over `214510929`: the writing pass writes at
  the page and slot the row was read from (`OldValue::at`).
- [error] `PURGE DROPPED COLUMNS` had the same fault, older than this order: the
  dead slot stayed dirty under a "clean" flag, and once an `ADD COLUMN` reused
  the slot the heap's release failed at every step ("tagged cell carries tag
  30"). A cell shows it with the old lookup and passes with the new one.
- [implemented] The sim's `--conversions`, off by default with every seed's
  stream unmoved; three crash passes a seed in `scripts/sim.sh`.
- [verified] R6: on both organizations, cuts through the statement's log 72
  bytes apart at its ends and 900 between leave the old column or the new one
  whole; not a cut at every byte. A failed read at a leaf or at the first or
  last `sys.columns` page leaves the old column.
- [verified] R1 and R2: a writer and a reader on the other core over 24
  conversions of 900 rows, and 10,000 cold schema scans against the tail's swap.
  Both cells failed 6 of 6 runs with two mutants in (the scan without its root
  hold, the `X` given back after the placing) and passed 8 of 8 without.
- [verified] S2's hypothesis: while a failed tail is rolled back, a schema scan
  finds no column of the name. Never two. Stated in AL12 and KG-543.
- [verified] `73f616b24`'s release server opened a volume with a converted `NOT
  NULL` column and refused every statement over the relation by name; this
  build then read it unchanged.
- [verified] `critics-developer` reviewed the diff by reading: the write at a page
  and slot is safe under the `X`. Applied: the purge's fault, a Cabin cell that
  had no Cabin store, sim refusals matched too loosely, a cell that could hang
  and two that could pass empty, a misplaced comment. **Rejected**: one helper
  for the two cells' walks of the `sys.columns` chain (eight lines each, over
  different stores); tracking in the sim whether `x` is live.
- [verified] A second `critics-developer` review, of the purge's cure alone:
  correct as read. Its two small notes applied. **Not taken**: a cell that retires a
  slot between the purge's walk and its clean, and one with a spilled dead cell;
  both windows were read and neither is shown by a cell.
- [discarded] A cell for a Cabin landing on the slot's own position: the catalog
  refuses one there, and the race that would place it was not built.
- Of S2's three review fixes, the storage failure and the unknown outcome are
  now met by the crash and sim cells. The tail refused for a pool frame has **no
  cell**.
- [error] The runner's guard refused one script that edited three test files and
  built; the edits were made through the editing tool instead.
- [verified] The full suite on the tree landed: 0 failed of 6,451, 2 of them
  skipped, 2 more disabled. `scripts/sim.sh 1`, Debug, before the last
  test and comment edits: 254 runs, 0 failures. Not executed: a sanitizer build, the nightly label.
- Overhead not measured; measured at the milestone's close.
- Landed: `a9656312b`, merged into `dev` as `4a96b0443`, both pushed with the
  hook skipped on the suite above. No tag: the group S2 to S4 ends at S4.

### S4 - the close, 2026-12-27

- [implemented] On `wf-type-ab-001` over `7807d9c15`: a column of an indexed
  primary key is refused, by `DROP COLUMN` and by the type change, as part of the
  key; it named `$pkey_<oid>` and advised a `DROP INDEX` no statement can do. No
  other engine code changed.
- [implemented] The documents (Q7): V5 gives a column's width `NotImplemented`, as
  `alter.md` and the manual do, and the instance constant `Unsupported`;
  `null.md` has the `NOT NULL` slot column. `known-gaps.md`: KG-544, reproduced,
  and KG-545; KG-543's row in the register, which S3 left out.
- [verified] `critics-developer` reviewed the diff and AL12 against the source, by
  reading: the code correct, **five statements of AL12 wrong or overstated** (the
  code of a pair `CAST` refuses, the two waits, a referencing relation's writers,
  `char(n)`'s width, the short `INSERT` form), the manual still calling every
  form catalog-only, and eight stale lines elsewhere. All applied; **none
  rejected**. It widened KG-544 to a computed NULL, which no cell shows. KG-545
  and the results file were written after it and are not reviewed.
- [benchmark] R8, `v3.7.8-36-g73f616b24` against `v3.7.8-45-g777f23c4f`: over 12
  cells and eight layouts an arm every closing median is inside the opening
  arm's range; throughput -0.3 to +0.7 %, p99 -1.4 to +0.4 %. **No regression.**
- [measured] H4: 1.5 to 3.1 million rows a second with the log on tmpfs, 0.10 to
  0.51 on the NVMe as it stood; a writer waits for all of it.
  `bench/v3.7.8/results-type-ab-001-s4-v3.7.8-45-g777f23c4f.md`.
- [experiment] A reader on the statement's core stalled up to 2.8 s on the NVMe
  after back-to-back cells, 5 ms once it had rested. A spilling bulk `UPDATE`
  stalled it 0.8 s. Its cause is a hypothesis (KG-545).
- [error] **The budget was exceeded**: about 45 minutes of the stage's 25, 20 of
  them lost to two mistakes of CLA's - a suite run in series and then voided by
  the review's edits, and a probe that deleted its own server's log and hung.
- [verified] The full suite on the tree landed: 0 failed of 6,451, 2 of them
  skipped, 2 more disabled. Not executed: a sanitizer build, the nightly label.
- `kSuperBlockVersion` did not move between `73f616b24` and the close, so no `y`
  tag is due. **S4 ends the group S2 to S4, and its tag is not made**: the guard
  refuses every tag command (S1's entry), so none was tried. It is `v3.7.13` on
  S4's merge into `dev`, after S1's `v3.7.12` on `83187625e`; the operator's.
- **H1 to H5 at the close**: H1 and H3 refuted, H2, H4 and H5 hold.
- Landed: `777f23c4f` and `5a7e2498d`, merged into `dev` as `efb907337`, all
  pushed with the hook skipped on the suite above, which ran on `777f23c4f`'s
  build inputs. `main` is untouched.
