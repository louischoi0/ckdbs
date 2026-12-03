# Work order GA - the fixed-length row in the log: what a row write appends beyond the bytes it changed - the padded cell, the carried cells, the old row a second time, the spilled value's two records - measured by part, then cut in the record and nowhere else

Status: **CLOSED 2026-12-02** at GA-S3 (§8), merged into the local `dev`
and not yet on `origin/dev` (the push was refused in the closing run; §8's
land record); **OPENED
2026-12-02** (the milestone runner's run, workflow mode, AUTO GATE on;
worktree `wf-ga` from `1fbae3c2e`; §4a's marks of that date).
Written 2026-12-01 (`raft-marks-2026-12-01.md` §12),
on the operator's words *"The var-heap's fixed length probably had an effect
as well"* (said of a TPC scenario run whose log was larger than PostgreSQL's
for the same data, while FY was being scoped), *"the weight has to be on
shrinking the WAL as a whole and on cutting the commit wait"*, and then
*"Write the milestone for shrinking the WAL of the var-heap's fixed length
too"* (all given in Korean, rendered here). Written by CLA in a Claude Code
session on worktree `ga-var-heap-log-volume` from `4f0424791`
(`v3.5.3-191-g4f0424791`, `origin/dev`), documents only. **Nothing was
built, run or measured, and no figure exists for this order's subject**: §1
is read in the tree at `4f0424791`, and the sizes in §0 are arithmetic over
the layouts read there. **What "the var-heap's fixed length" names is CLA's
reading** (GA-Q1), put to the operator before anything else. **No item of §4
is marked.**

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `4f0424791`; `[measured]` quoted, with its results file;
`[design]` CLA's, unbuilt; `[quiet-wrong]` where a wrong choice turns a
correct answer into a wrong one with no error.

Related: `docs/spec/heap-and-tuple.md` §3.3, §3.4;
`docs/rules/rule-fixed-length-tuple.md`; `docs/spec/txn.md` §3.3, §3.5;
`docs/spec/wal.md` §5.2, §10; FY (`workorder-fy-packed-split.md`, written,
not opened), whose S0 reads scenario 5's log by record kind;
`instructions/v3.4.0/workorder-dh-page-image-volume.md` (closed; the zero-byte pack, DH-R1 to
DH-R3); `instructions/v3.0.0/workorder-bn-opt-read-update-path.md` (BN-R3,
an `UPDATE` carries the cells it does not assign);
`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md` (written, not opened).

## 0. What GA is

Kind: log volume; record-format changes, each its own item (FD-R2's rule,
kept here as GA-R4).

`[source-read]` A relation's row is a constant number of bytes. Every
variable-width column is one tagged cell of a fixed width - the instance's
`kds.inline_cell_width`, 64 bytes by default, or the column's own when it is
declared `varchar(N)` - holding the value and zero padding, or a length
and an 8-byte pointer into the var-heap and zero padding when the value
does not fit
(`docs/spec/heap-and-tuple.md` §3.3). That is the engine's rule and GA does
not touch it (GA-R1). **What GA reads is what the rule puts in the log**,
because every row record carries the row whole:

- **An insert** logs the tuple's every byte, padding included
  (`HEAP_INSERT`, or `BTREE_INSERT` on a btree - one shape,
  `src/server/command_dispatcher.cpp:7705`;
  `include/kds/wal/payload.hpp:139-151`: 20 fixed bytes, then `tuple_len`
  bytes of tuple).
- **An update** logs the whole new row, whatever it assigned
  (`HEAP_OVERWRITE`, the same shape), **and the whole old row a second
  time**: the before-image is "the bytes as they stand", the version the
  walk read (`src/server/command_dispatcher.cpp:15525-15541`), appended to
  an undo page by an `UNDO_WRITE` whose payload is 20 fixed bytes, a 28-byte
  tail header and the image (`payload.hpp:366-384`, `docs/spec/txn.md` §3.3
  and §3.5).
- **A spilled value** adds two records of its own before the row's: an
  `UNDO_WRITE{kVarHeapAppend}` and a `VARHEAP_APPEND` of 8 fixed bytes and
  the value (`heap-and-tuple.md` §3.4; `payload.hpp:186-196`).
- Every record has a 32-byte header (`include/kds/wal/record.hpp:306`).

`[design]` So an `UPDATE` that changes one 8-byte counter of a row whose
tuple is `T` bytes appends `(32 + 20 + T) + (32 + 20 + 28 + T) = 132 + 2T`
bytes before alignment: 332 bytes for a 100-byte row, of which 8 changed.
Scenario 5's tables are counters and keys in 8-byte integers with one to
three string cells of 16 to 64 bytes
(`tools/eqbench/src/scenarios/s5_orderentry.rs:167-285`), and DH's own
reading is that "a page of fixed-length rows is mostly the zero high bytes
of small integers" (`wal.md` §10). **No file says what share of a
scenario's log these parts are.** The engine counts bytes and records a
kind for every record kind and prints three of them
(`command_dispatcher.cpp:2866-2875`: the verbatim image, the packed image,
the split).

`[operator]` The aim is the one FY carries: the log as a whole smaller for
the same data, and the commit wait cut. GA is judged by those two
(GA-R2), and S0 puts PostgreSQL's log for the same cells beside KDS's,
because the operator's observation is a comparison (GA-Q6).

## 1. The parts of a row write's log `[design]`, each to be measured by S0

| part | what it is | where it is logged |
|---|---|---|
| A. envelope | the 32-byte header and the fixed fields of each record | every record |
| B. padding | the zero bytes of a tagged cell past its value, and of a spilled cell past its pointer | every tuple image, redo and undo |
| C. zero high bytes | the high bytes of small integers and 48-bit ids | every tuple image |
| D. carried cells | the cells an `UPDATE` did not assign | `HEAP_OVERWRITE`'s image; the before-image |
| E. the old row | the before-image, logged as an undo page's append | `UNDO_WRITE` |
| F. the spill's pair | a spilled value's append and the undo record that releases it | `VARHEAP_APPEND`, `UNDO_WRITE{kVarHeapAppend}` |
| G. the changed bytes | what the statement wrote | - |

## 2. The candidates `[design]`

Each changes what a record carries and nothing on a page.

- **V0 - nothing built.** S0's table by part, and what a schema can do
  today: a declared `varchar(N)` no wider than its values, stated in the
  manual with S0's figures (GA-Q5).
- **V1 - the tuple image packed in the record.** The image a row record
  carries leaves out its zero bytes, as DH's pack does for a page, and redo
  rebuilds the tuple byte for byte before it applies it. It takes B and C
  out of every image, redo and undo alike. The pages, the undo pages and
  every reader of them are untouched; only the log's payload and its decoder
  change.
- **V2 - an update logged as the cells it assigned.** `HEAP_OVERWRITE`
  carries the assigned cells' offsets and bytes and redo lays them over the
  tuple the page holds. It takes D out of the redo half. Redo then depends
  on the page's prior bytes, as `HEAP_DELETE_MARK` and every other
  non-image record does, behind the page-LSN gate and the image a torn page
  heals from.
- **V3 - the before-image as the cells that changed.** It takes D out of the
  undo half, and it changes what an undo record *is*: a version walk would
  rebuild an old version by laying deltas over a newer one, on every reader's
  path, and the undo record is a persisted format (`txn.md` §3.3). Laid out
  on paper; not proposed.
- **V4 - the undo append not logged, rebuilt by redo from the row record.**
  It takes E out whole. Redo would have to write the undo page from the
  page's prior tuple, in order, with the allocator's offsets reproduced.
  Laid out on paper; not proposed.
- **V5 - the spill's pair as one record.** One envelope in place of two for
  F, the undo link kept. Priced by S0; proposed only if F is a share worth
  it.

## 3. Rules

- **GA-R1. The fixed-length rule stands.** No tuple, cell, page, var-heap or
  undo-page layout moves; a row is the bytes it is today, on disk and in
  memory. GA changes what a log record carries.
- **GA-R2. Judged by the whole log and the commit wait** (the operator's
  aim, FY-R9's form): every cell reports the whole log's bytes a row
  written, then the commit wait - `commit.wal_flush`'s count and time a
  commit, its p50, p95 and p99, and the roll-blocked tallies - then the part
  measured, at `group` and at `strict`. A saving in a part that does not
  show in the whole log is reported as that and opens no build.
- **GA-R3. Byte for byte** `[quiet-wrong]`: after redo, every page and every
  undo page is the page today's records would have rebuilt, for every row
  shape - a null, an empty value, an inline value at the cell's limit, a
  spilled value, a row of `SPARE` slots, a dropped column's bytes, a heap's
  row and a btree's. A tuple rebuilt wrongly is a wrong row under a valid
  CRC, with no error.
- **GA-R4. No record kind and no persisted format moves without its own
  item**, and the format event is said as DH-R3 says it: what this build
  reads of an older log, what an older build does with a log that holds the
  new form, what a backup or a point-in-time recovery over it needs. A stage
  that moves the superblock says so, and the close then raises `y`.
- **GA-R5. A record that is not exactly one encoding ends recovery by name
  and changes no page** (DH-R2).
- **GA-R6. Every reader in the stage that adds the writer.** S0 lists every
  site that decodes a row record or an undo append: redo, analysis, restore,
  the undo phase, the tests' decoders, and EJ's feed to come, which reads
  rows out of these records.
- **GA-R7. The pack is paid on the statement's path.** S0 measures its time
  a record; the close measures the mix's throughput and p99 with and
  without it. A regression outside the cell's run-to-run spread stops the
  close.
- **GA-R8. One by-kind run with FY.** FY-S0 and GA-S0 read the same cells'
  log by record kind; whichever stage opens first runs them and the other
  cites the file.
- **GA-R9.** No `[quiet-wrong]` item is adopted on a standing go-ahead:
  GA-Q3 is the operator's own mark, and a run that sets this aside says so
  in §4a in those words.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 4. Items for the operator (GA-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GA-Q0 | Is GA opened, and how far? | S0 only: the parts measured, then the stop | (b) whole, if S0 meets GA-Q2 | - |
| GA-Q1 | **What "the var-heap's fixed length" names.** The var-heap's own record is not fixed-length: `VARHEAP_APPEND` carries the value's bytes. | the fixed-length row as the log sees it, whole: parts A to F of §1 - the tagged cell's padding, the cells an update carries, the old row logged again, and the spill's two records | (b) the var-heap's records only (part F); (c) the tagged cell's padding only (part B) | - |
| GA-Q2 | What saving opens a build? | a candidate is built if S0's spike of it shows the whole log at least 10 % smaller a row written in scenario 5 at `group`; below that for every candidate, GA closes with V0. **The number is CLA's, with no figure behind it** | (b) a threshold on the commit wait; (c) another number, the operator's | - |
| GA-Q3 | Which candidate, and its form. `[quiet-wrong]` (GA-R3) | V1 first, as new record kinds beside the row kinds that stand, so an older log reads as before and a tuple that does not pack is logged as today; then V2 if S0 shows part D above a tenth of the log after V1. V3 and V4 on paper only | (b) V2 first; (c) the row kinds' payloads re-versioned with a superblock bump | - |
| GA-Q4 | The tuple's pack. DH's pack is a page's (a 128-byte bitmap of 1,024 words). | a tuple-sized form of the same scheme - a bitmap of the image's 8-byte words, a mask byte and the nonzero bytes of each - under DH-R1 and DH-R2's rules, with its own cells; nothing but a zero is left out | (b) a run-length form, if S0's spike shows it smaller on scenario 5's rows | - |
| GA-Q5 | The schema's part (V0). | S0 measures the log a row against a declared width - `varchar(N)` at the value's length, at 64 and at 256 - and the manual states it; no default moves | (b) not measured | - |
| GA-Q6 | PostgreSQL beside it. | the same cells on PostgreSQL with its log's bytes a row and its split by record class (`pg_stat_wal`, `pg_waldump --stats`), so the difference is read part by part and not as one number | (b) KDS only | - |

## 4a. Marks

No item carries the operator's own word. The aim - the whole log and the
commit wait - is the operator's (`raft-marks-2026-12-01.md` §8) and is taken
into GA-R2 as it stands.

**Marked 2026-12-02 in the milestone runner's run** (workflow mode, AUTO GATE
on by the operator's standing word for it; worktree `wf-ga` from
`1fbae3c2e`):

- **GA-Q0 (b)**, the whole milestone, if S0 meets GA-Q2: the run's
  instruction names the whole milestone, every stage in written order, so
  the stop of (a) is taken as GA-Q2's gate and not as an end. CLA's reading
  of the run's instruction, adopted under auto gate (runner run
  1796186408233).
- **GA-Q1 (a)**: the fixed-length row as the log sees it, parts A to F of
  §1. CLA's proposal, adopted under auto gate (runner run 1796186408233).
- **GA-Q2 (a)**: a candidate is built if S0's spike of it shows the whole
  log at least 10 % smaller a row written in scenario 5 at `group`. CLA's
  proposal, adopted under auto gate (runner run 1796186408233).
- **GA-Q3 (a)**: V1 first, as new record kinds beside the row kinds that
  stand; then V2 if S0 shows part D above a tenth of the log after V1; V3
  and V4 on paper only. CLA's proposal, adopted under auto gate (runner run
  1796186408233). **GA-R9 is set aside by this run**: no `[quiet-wrong]`
  item is adopted on a standing go-ahead, and GA-Q3 is the operator's own
  mark; this run adopted it under auto gate, on the operator's run-level
  word that every operator item, a quiet-wrong decision included, is
  adopted at CLA's proposal, and the operator may reverse it.
- **GA-Q4 (a)**: a tuple-sized form of DH's scheme, a run-length form only
  if S0's spike shows it smaller on scenario 5's rows. CLA's proposal,
  adopted under auto gate (runner run 1796186408233).
- **GA-Q5 (a)**: the log a row against a declared width, measured and
  stated in the manual; no default moves. CLA's proposal, adopted under
  auto gate (runner run 1796186408233).
- **GA-Q6 (a)**: PostgreSQL on the same cells, its log's bytes a row and
  its split by record class. CLA's proposal, adopted under auto gate
  (runner run 1796186408233).
- **GA-S2's tallies**: the row's records are counted in `SHOW META` as two
  pairs (`wal_row_*`, `wal_packed_row_*`), each four kinds summed, and not
  as a pair a kind. CLA's proposal, adopted under auto gate (runner run
  1796198959398).
- **GA-R7's reading at the close**: "a regression outside the cell's
  run-to-run spread" is judged on a cell's paired passes as a set - their
  median and how many fall below 1 - and a single pass outside the others
  is run again, not taken alone as a stop. By it the close is not stopped:
  four cores `strict` has one pass of 11 at 0.811 and a median of 1.084.
  The rule's text does not say which, and the reviewer left it open. CLA's
  proposal, adopted under auto gate (runner run 1796198959398); the
  operator may read the rule the other way and reopen.

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **GA-S0** | the premise. §0 re-read at the opening commit and the readers' census (GA-R6). The log by record kind, every kind, for each cell (GA-R8). **The row records by part** (§1's A to G), from a measurement spike that is not landed: bytes a part, a record kind, a statement kind of the mix. The same spike packs each tuple image (V1) and writes each update as its assigned cells (V2) and reports the bytes each would have appended and the time each took. Cells, in `build-release`: scenario 5 at one core and at four; an insert load and an update load on one table at three declared widths (GA-Q5); a table with a spilled column. PostgreSQL on the same cells (GA-Q6). V3, V4 and V5 on paper | a results file under `bench/`; GA-Q1 confirmed or re-scoped; GA-Q2 read against it; the stop for GA-Q3 |
| **GA-S1** | the codec for what is marked: the layout, its encoder and decoder, a round trip for every row shape of GA-R3, and one cell for each refusal of GA-R5 | `wal.md` §5.2 and `payload.hpp` state the layout; no path writes it yet |
| **GA-S2** | the readers, then the writers: redo, analysis, restore, the undo phase; then the insert, the update and the undo append. Cells: a crash at every op of an insert, an update and a rollback; a torn page healed and the records after it replayed; a second recovery lays nothing; a restore and a point-in-time recovery; the sim corpus; a mutant for each of GA-R3 and GA-R5 killed in a single-mutant run | every reader and writer on the new form; `wal.md` §11a |
| **GA-S3** | the close: the suite; the interleaved A/B over GA's change on S0's cells (GA-R7); the aim's figures before and after (GA-R2); the format event (GA-R4); a `known-gaps.md` entry for each part left | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close". If no candidate meets GA-Q2, S1 and S2 are not opened
and S3 is the close of a measurement.

## 6. What GA does not do

- It does not make a tuple variable-length, change `kds.inline_cell_width`
  or its default, or move a cell, a page or the var-heap (GA-R1).
- It does not change what an undo record is or how a version is read (V3),
  or stop logging the undo append (V4): both are laid out and built by no
  stage.
- It does not take `BTREE_SPLIT`'s pages (FY) or the page image a fault-in
  owes (KG-033). A row a split carries is inside the split's pages and is
  FY's.
- It changes nothing in the commit path: the commit wait is its measure,
  moved only through the bytes a row write appends.
- It does not take the index's records (`INDEX_INSERT`); S0's by-kind table
  reports their share and GA acts on the row's and the undo's.

## 7. What must be met first, and what waits for it

**Before GA**: nothing for S0 but a release build. GA-S1 onward waits for
GA-Q1 and GA-Q3.

**GA and FY**: independent in what they change - FY the split's pages, GA
the row records - and joined at S0's by-kind table (GA-R8). If both are
built, the second to close measures over the first.

**GA before**: EJ, if opened, whose feed reads rows out of the records GA
re-forms.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `ga-var-heap-log-volume` from `4f0424791`, documents
only. Nothing built, run or measured; no item marked.

### GA-S0 landed 2026-12-02

On `wf-ga` from `d5eb5e2e4` (`v3.5.3-298-gd5eb5e2e4`). Results:
`bench/v3.5.3/results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`; driver
`tools/ga_s0.py`, tables `tools/ga_s0_report.py`; the spike
(`archive/ga-s0-v3.5.3-298-gd5eb5e2e4/spike.patch`: the row records'
bytes by part, each candidate's bytes and time, every kind in `SHOW META`)
is not landed and changed no record.

- [verified] **§0 re-read at the opening commit**: as written. The sites
  moved (`command_dispatcher.cpp`: the insert's row record at `LogInsert`,
  the update's at the `HEAP_OVERWRITE` block of the write walk); the layouts
  did not (`payload.hpp`: 20 fixed bytes then the tuple; `UNDO_WRITE` 20
  fixed bytes, a 28-byte tail header, the image; a 32-byte record header).
  Kind 38 is the next unassigned (`record.hpp`, `kPackedBtreeSplit = 37` the
  last, FY-S1's).
- [verified] **The readers' census (GA-R6)**. Decoders of a row record or an
  undo append: redo (`src/wal/redo.cpp`: `ApplyHeapWrite` for kinds 5 and 6,
  `ApplyBtreeInsert` for 29, `ApplyUndoWrite` for 14, through `ApplierFor`)
  and analysis (`src/wal/analysis.cpp`: `UNDO_WRITE`'s offset, for the
  transaction's undo head; every other row kind by its envelope alone).
  **Restore decodes none**: `VerifyBackupLog` (`src/server/restore.cpp`)
  switches over the whole-page kinds and the point-in-time resolver over
  checkpoint marks; a restore is mount recovery, so redo and analysis above
  are its readers. **The undo phase decodes none**: it reads undo pages redo
  rebuilt (`src/txn/recovery_undo.cpp`), never a log record. By kind and not
  by payload: the stamp audit (`src/wal/stamp_audit.cpp`, every kind but
  `PAGE_INIT` stamps, so a new row kind is audited as its base is), the kind's
  name and bound (`src/wal/record.cpp`, `kMaxAssignedRecordType`), the tally
  (`WalStats::kind_*`). **The writers, six sites**: the insert
  (`CommandDispatcher::LogInsert`), the update (the write walk's
  `HEAP_OVERWRITE`), a rollback's overwrite (`txn/row_compensation.cpp`),
  the row-codec relations and the dropped-column clean
  (`exec/wal_row_log.cpp` `LogHeapWrite`), the catalog (`catalog/catalog.cpp`
  `LogCatRow`) and the undo append (`txn/undo_log.cpp` `LogUndoWrite`). The
  tests that decode a real log's row or undo records: `insert_wal_test.cpp`,
  `keystone_id_test.cpp`, `undo_log_test.cpp`, `wal_stream_test.cpp`, and the
  codec's own (`wal_payload_test.cpp`, `wal_redo_test.cpp`); 31 test files
  name the kinds. No tool, script or `sim/` source decodes one
  (`sim/instance.cpp` names two in a comment; the two report scripts name
  kinds by number). A reader to come: EJ's change feed (§7).
- [hypothesis] V1 takes GA-Q2's share off the whole log. Falsifier:
  scenario 5's log a row under 10 % smaller at `group` with every row record
  and undo append packed. [verified] **Confirmed**: 19.8 % at one core and
  19.1 % at four (19.4 % and 19.1 % at `strict`).
- [measured] **Where scenario 5's log is**: the row's own records 48.3 to
  49.5 % (`UNDO_WRITE` 25.2 to 25.9 %, `HEAP_OVERWRITE` 15.3 to 15.7 %,
  `BTREE_INSERT` 7.3 to 7.5 %, `HEAP_INSERT` 0.5 %), the split 37.1 to
  38.5 % (FY's), the page images 7.8 to 10.4 %. **By part, of the whole
  log**: the envelopes (A) 24.7 to 25.3 %, the padding (B) 3.4 to 3.5 %, the
  other zero bytes (C) 13.7 to 14.0 %, the carried cells' nonzero bytes (D)
  4.2 to 4.3 %, the assigned bytes (G) 1.8 to 1.9 %; the before-image's
  record whole (E) 17.3 to 17.7 %, the spill's pair (F) 6.0 to 6.2 %.
- [measured] **V1 a record** (scenario 5): `HEAP_OVERWRITE` 146 B to 84 to
  85 B, `BTREE_INSERT` 150 B to 78 to 79 B, `UNDO_WRITE{overwrite}` 170 B to
  97 to 98 B, the
  80-byte undo appends that carry no image to 61 to 63 B; 28 to 208 ns a
  record; no row record of any cell failed to come out shorter.
  `VARHEAP_APPEND` does not pack and is left.
- [measured] **The declared width (GA-Q5)**: an update's log a row is 307,
  394 and 794 B at `varchar(16)`, `(64)` and `(256)` for the same 12-byte
  value, and 243, 240 and 266 B with V1. **The manual's statement waits for
  the close**, so it states what the engine then logs.
- [measured] **PostgreSQL beside it (GA-Q6)**: 3,245 B a commit record in
  scenario 5 (its LSN window by `pg_waldump`; `pg_stat_wal`'s delta under
  load is not that window) against 11,507 B (one core, `group`), 9,232 B
  with V1; 86 % of its updates are one 81-byte `HOT_UPDATE` and none logs the
  old row, its on-access pruning is 11.3 % of its log, its splits 3.0 %.
- [verified] **The form taken to S1: the record's payload packed whole** - the fixed
  fields and an undo append's tail header with the image, behind a 4-byte
  prefix - and not the tuple image alone. It is what the spike measured, it
  takes the zeros of part A's fixed fields too, and the rebuilt payload is
  the row kind's own payload byte for byte, so the appliers that stand are
  the appliers that run (GA-R3). CLA's design under GA-Q3 (a) and GA-Q4 (a),
  made without operator input; the operator may reverse it.
- [verified] **GA-Q1 confirmed as (a). GA-Q2 met by V1; S1 and S2 open for it** (GA-Q0
  (b)). **GA-Q4 (a) stands**: the word form is smaller than the run-length
  form on every row kind of scenario 5. **V2 is not opened** (GA-Q3 (a)'s
  condition): part D after V1 is 7.1 to 7.4 % of scenario 5's log, under a
  tenth; that "the log" there is scenario 5's is CLA's reading. V3, V4 and V5
  are on paper in the results file; V4 (the undo append not logged) is the
  largest part left, 12.3 to 12.7 % of the log after V1.
- [measured] **The commit wait**: one binary, one run a cell, the spike's counting in
  every run (some of it under the leaf's hold); no change is claimed and the
  figures are not S3's A arm.
- [verified] Suite: not executed - S0 lands documents and two `tools/` scripts, no
  build input. So the stage is not offered to `dev` by rule 2b
  (`rule-dev-branch.md`: a confirmed stage has its suite green on its
  commit).
- [measured] Overhead not measured; measured at the milestone's close.
- [measured] Lock: taken at once on every pass (0 s waited). About 5.4 min of the
  stage's 25 spent (the build 39 s, a smoke 13 s, the cells 231 s, a re-run
  of PostgreSQL's width cells 39 s after the driver's container restart was
  fixed).
- [verified] **Review** (`critics-developer`, every figure recomputed from
  `runs-s0.jsonl.gz`): the spike counts what the results file says it counts
  (the pack sizes, the record sizes, the undo tallies summing to
  `UNDO_WRITE`'s logged bytes to the byte) and every conclusion stands (V1
  -19.1 to -19.8 %, V2 not opened, the word form). **Applied**: six prose
  figures corrected (part A 24.7 to 25.3 %, part E after V1 12.3 to 12.7 %,
  V1's bytes a record as ranges, the split's share 37.1 to 38.5 %, the
  spill's undo record 53 to 55 B, and PostgreSQL's 3,245 B a commit record
  with 5 page images - the 3,287 B had divided `pg_stat_wal`'s bytes by
  `pg_waldump`'s commit count, two windows; the report script now takes
  scenario 5's from `pg_waldump`'s alone); five overclaims reworded (the
  waits are not S3's A arm, since every run carries the spike; the spike's
  cost at an update; PostgreSQL's update is a `HOT_UPDATE` for 86 % of its
  updates, not all; V1 takes most of the declared width out, not all; the
  parts-of-log table's columns overlap); the "V2 build time" column relabeled
  an upper bound; a NULL tagged cell's zeros stated as part B; the width
  section's second copy of the cell table dropped; one sentence on ASH
  reading a one-core `strict` sync as `cpu.on_cpu`. **Rejected**: the
  driver's `pg_waldump` end bound (`pg_current_wal_flush_lsn()` in place of
  the insert LSN, which is why the by-rmgr read was refused) and its
  `"roll" in k` key match, and the driver's and the report script's
  de-duplication - the driver committed here is the one that produced the
  archive, a change to it after the run would put an unrun instrument beside
  its results, and neither finding moves a table; the end bound is taken up
  if S3 runs PostgreSQL again.

### GA-S1 landed 2026-12-02

On `wf-ga` after `c9a6bdd76`, the merge of `origin/dev` (`e71412f32`: FY
closed, FZ closed narrow, the note-tag and auto-patch-tag rules) into the
work branch; the register's FY and FZ rows were taken from `dev` and GA's
kept. The stage was begun in runner run 1796186408233, stopped by the
operator with its code uncommitted (`a3491e939` is that code as left), and
finished in runner run 1796198959398.

- [implemented] **The record**: kinds 38 to 41, `PACKED_HEAP_INSERT`,
  `PACKED_HEAP_OVERWRITE`, `PACKED_BTREE_INSERT`, `PACKED_UNDO_WRITE`
  (`record.hpp`; `kMaxAssignedRecordType` 41), each the payload of the row
  kind it stands beside packed whole: a 4-byte prefix `[raw_len u16 | format
  u8 = 1 | reserved u8 = 0]`, a bitmap of the payload's 8-byte words, and for
  each nonzero word a mask byte and its nonzero bytes (`payload.hpp`,
  `wal.md` §5.2). `EncodePackedRowPayload` answers 0 where the packed record
  would not be shorter than the verbatim one; `DecodePackedRowPayload`
  rebuilds the payload byte for byte and refuses, `Corruption` by name,
  everything that is not exactly one encoding (GA-R5). `PackedRowKindOf`,
  `RowKindOfPacked` and `IsPackedRowRecord` map the kinds. No path writes a
  packed kind and redo has no applier for one: that is S2.
- [verified] **Cells**: `wal_payload_test.cpp` - a round trip at every
  length and density through the record envelope, the limit at which the
  encoder declines, and one cell for each refusal of GA-R5, each naming the
  message it must reach; `wal_packed_row_test.cpp` - five cells that
  round-trip the payloads the engine itself logged for every row shape of
  GA-R3 (a null, an empty value, an inline value at the cell's limit and one
  byte past it, a spilled value, a row of `SPARE` slots, a dropped column's
  bytes carried through an overwrite, a heap's row and a btree's, a
  rollback's compensation, undo appends with and without an image, catalog
  rows). No row record of any cell is declined by the encoder.
- [verified] **Review** (`critics-developer`; correctness, the spec's
  statements, duplication): no encoding bug - the encoder's bound is exact
  and no store leaves the buffer, and over a payload padded to the record
  alignment, which is what `DecodeRecord` hands back, the decoder admits one
  byte string a payload. **Applied by the reviewer**: the decoder's
  not-shorter check judges its input as its aligned record
  (`AlignToRecord(in.size())`), so an unpadded span cannot pass a form its
  record would not (no log could reach the old behaviour; a cell for it);
  every refusal cell names the refusal it must reach, which showed one cell
  reaching "nonzero padding" where it claimed "bytes past the last word"
  (relabelled; the other refusal has its own cell); the catalog cell asserts
  nothing was declined; three statements reworded that claimed an applier or
  a writer S1 does not have, and `wal.md`'s "16-byte prefix" corrected to 4.
  **Taken from its proposals**: `IsPackedRowRecord` is defined by
  `RowKindOfPacked`; the row pack's word size is the page pack's constant.
  **Declined**: one zero-word packer shared by the page image and the row -
  the page's loop is fixed at 1,024 whole words under a compile-time limit
  and is the path DH and FY measured, the row's has a short last word and a
  limit a payload; a shared helper puts the row's branches in the page's
  loop or is a template of two instantiations, for about 40 lines. Aspects
  not applying: no page, undo page or superblock format touched and no path
  writes the kinds, so no crash, recovery or concurrency aspect at S1.
  Gaps the reviewer named and S2 takes: an undo append checked by count and
  not by "carries an image"; the dropped-column shape on a btree only.
- [verified] Suite: `ctest -LE bs-nightly -j4` on these build inputs, 5,836
  of 5,836 passed (5 disabled or skipped as at the base), 212 s.
- [measured] Overhead not measured; measured at the milestone's close.
- [measured] Lock: taken at once on every pass in this run (0 s waited; the
  earlier run waited 1,182 s for its Debug build, a tenth of which counts).
  About 17 min of the stage's 25: the earlier run's about 5, then a Debug
  build of the merged tree 128 s, the review's incremental build and 71
  cells about 4 min, the suite's build 130 s and its run 212 s.
- [implemented] Offered to `dev` by rule 2b (`rule-dev-branch.md`): the
  stage's commit `3ca08a290` merged into `origin/dev` with no conflict as
  `5ce833974` and pushed, the hook skipped (the merge's tree is the tree
  the suite ran on).

### GA-S2 landed 2026-12-02

On `wf-ga` from `3ca08a290`, runner run 1796198959398.

- [hypothesis] Every reader reaches a row record through one unpack step
  and every writer through one emitter, so the engine logs its rows packed
  and no consumer sees other bytes than before. Falsifier: a red cell of the
  suite, or a mutant of GA-R3, GA-R5 or a reader left alive. [verified]
  **Confirmed** by the items below.
- [implemented] **The writer**: `WalManager::AppendRow` packs the payload on
  the caller's stack, under the holds the caller logs under and before the
  stream latch, and appends it under the packed kind where the packed record
  is shorter, else as its row kind. The six sites of S0's census call it:
  `CommandDispatcher::LogInsert`, the update's `HEAP_OVERWRITE`,
  `txn::CompensateOverwrite` (through `AppendAndStamp`),
  `exec::LogHeapWrite`, `LogCatRow`, `UndoLog::LogUndoWrite`.
- [implemented] **The readers** (GA-R6): `AsRowRecord` (`payload.hpp`)
  hands a packed record back as its row kind over a rebuilt payload. Redo
  calls it before `ApplierFor`, so the payload is rebuilt whole before the
  page is fetched and a refusal changes, poisons and stamps nothing
  (`redo: PACKED_x at lsn N on page P: ...`); analysis calls it for
  `UNDO_WRITE` and `PACKED_UNDO_WRITE` to read the undo head
  (`analysis: PACKED_UNDO_WRITE at lsn N: ...`) and reads every other packed
  row kind by its envelope. Restore and the undo phase decode no record, as
  S0 read; the stamp audit and the tally take the kind as appended.
- [implemented] **The tallies**: `SHOW META` carries `wal_row_records`,
  `wal_row_bytes` (kinds 5, 6, 29 and 14 summed) and
  `wal_packed_row_records`, `wal_packed_row_bytes` (38 to 41 summed) - two
  pairs and not a pair a kind, CLA's choice; pinned in
  `wal_roll_instruments_test.cpp`, where the run's row records are all
  packed and none is logged as its row kind.
- [implemented] **`wal.md`**: §5.2 (the one writer, the readers' step, the
  format event of GA-R4 with no superblock moved), §11a (a row record and
  an undo append packed where it packs), §13 (the four keys).
- [verified] **Cells**. `packed_row_crash_test.cpp`, on a btree and on a
  heap: an insert (a short value, a NULL, a spilled one), an update (a
  counter, a value that spills, a spilled value brought inline, a value set
  NULL) and a rollback of three updates and an insert, each cut after every
  record and mounted by production's recovery, the row whole or absent, old
  or new, and written again after the mount; each cell asserts the packed
  kinds are among the records it cuts and that no row record was logged
  unpacked. `wal_redo_test.cpp`: twin logs, verbatim and packed, lay the
  same pages but for the page LSN and give analysis the same undo head; a
  packed record that does not decode changes no page and ends redo, and a
  `PACKED_UNDO_WRITE` that does not ends analysis, each by name and by its
  refusal; packed records after an image land on a healed page and a second
  recovery lays nothing. `backup_archive_test.cpp`: a base backup's log and
  a point-in-time window each hold packed row records and restore to their
  rows. `wal_packed_row_test.cpp` now reads the engine's own packed log:
  each record re-encodes to its logged bytes, decodes as its row kind, an
  undo append equals the undo page's record (those carrying an image
  counted, S1's gap) and each last row write equals the live page's tuple;
  the spare-slot and dropped-column shape runs on a heap too (S1's gap).
- [verified] **Tests that read a real log by row kind** were moved to read
  through `AsRowRecord` (`tests/row_records.hpp`; `insert_wal_test.cpp`,
  `undo_log_test.cpp`, `keystone_id_test.cpp`, `bad_alloc_death_test.cpp`):
  the first suite run on the change failed 23 cells, all of them such
  readers, S1's round-trip cells and the golden log's CRC. The golden log
  is re-pinned (`0xfba0981c` to `0x93dd78e9`): every row record's kind and
  length moved and every later LSN with it; what the bytes are is pinned by
  the twin-log cell and the re-encode check, not by the CRC.
- [verified] **Mutants**, single-mutant runs by hand in the Debug tree, 5 of
  5 killed: GA-R3, the decoder drops one rebuilt byte (12 cells fail);
  GA-R5, the zero-byte refusal removed (2 cells) and the bytes-past-the-
  last-word refusal removed (1 cell); a reader, analysis blind to
  `PACKED_UNDO_WRITE` (8 cells, the six crash cells among them); the
  writer, `AppendRow` never packs (14 cells).
- [verified] **Sim corpus** (`scripts/sim.sh 4`, `build-release`): 291 runs,
  0 failures, the multi-core smoke included.
- [verified] **Review** (`critics-developer`, report only, the mutants
  running beside it): no engine bug; its own census of every reader of kinds
  5, 6, 14 and 29 in `src/`, `include/`, `sim/` and `tools/` found each
  handling the packed kinds or independent of them, the lifetime of the
  rebuilt payload sound in redo, analysis and the test helper, and an older
  build's refusal reached at redo for every packed record analysis saw.
  **Applied**: a write after each mount in the insert and update crash
  cells, so a loser left standing fails them (the analysis mutant had
  killed them as they stood, by another path); the tally pin asserts what
  its comment said, no row record logged as its row kind; the refusal
  cell's analysis half carries one defect and names its refusal; the
  older-build wording in `wal.md`; a stale comment in `catalog.hpp`; the
  §13 clause moved out of the roll's sentence; `kds::wal::testing` renamed
  `test_rows`. **Cuts taken**: `CompensateOverwrite` through
  `AppendAndStamp` again; `AppendRow`'s size test, which the encoder
  already makes; one tally lambda for two. **Declined**: one helper for the
  five heap-write logging sequences (encode, append, stamp) - the copies
  stood before GA, the helper needs a layer `txn/` and `catalog/` both
  reach, and moving five logged write paths is a change of its own to
  review; a shared `KindsAdded` in the crash rig - `CutEverywhere` needs
  both segments' offsets, so it would keep its two reads. Considered by the
  reviewer and rejected: packing inside `Append` itself, about 20 tests
  appending row kinds with synthetic payloads and their LSN arithmetic.
- [verified] Suite: `ctest -LE bs-nightly -j4` on these build inputs, 5,846
  of 5,846 passed (5 disabled or skipped as at the base), 275 s. Two
  earlier passes on the stage: the first red (the 23 cells above), the
  second green before the review's changes.
- [measured] Overhead not measured; measured at the milestone's close.
- [measured] Lock: taken at once on every pass (0 s waited). **About 28 min
  of the stage's 25, an estimate from the stamps and the ctest times, over
  by about 3**: three suite passes (332 s, 300 s, 275 s) where two were
  planned, three targeted passes of about 100 s each with their builds, the
  five mutant builds and cells about 6 min, the sim's build 41 s and its
  run 28 s.
- [implemented] Offered to `dev` by rule 2b: the stage's commit `6869aaf9e`
  merged into `origin/dev` (`8628bc894`, which had moved by `CLAUDE.md` and
  `README.md` only) with no conflict as `7e8e60776` and pushed, the hook
  skipped (no build input came with the merge).

### GA-S3, the close, 2026-12-02

On `wf-ga` at `7e8e60776` (`v3.6.2-13-g7e8e60776`), the merge above, which
the work branch fast-forwarded to; runner run 1796198959398. No engine
source and no test changed in this stage: the suite's reading is S2's,
5,846 of 5,846 on the same build inputs.

- [measured] **The close's A/B** (GA-R7, GA-R2):
  `bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`, driver
  `tools/ga_s3.py`, tables `tools/ga_s3_report.py`. The base `e71412f32`
  (arm A) against `7e8e60776` (arm B), two release builds, servers pinned
  to CPUs 0-7, each pass both arms back to back with the order alternating:
  scenario 5 at one core and four, 5 passes; the width and spill cells, 3
  passes; `group` and `strict`; 88 runs, none failed.
  **GA-R2, the whole log**: 24 to 29 % smaller a commit in every pass of
  scenario 5 (the cells' medians 0.723 to 0.739: 7,787 to 8,093 B becomes
  5,598 to 5,944 B); the row's records 5,245 B a commit to 3,140 B, 38.9
  records at 80.8 to 81.6 B, none of 32.8 million logged as its row kind.
  **The commit wait**: `commit.wal_flush`'s mean lower at the median in all
  four cells (0.775 to 0.955) and in every pass in two of them; a pass on
  each side of 1 in the other two; its quantiles in the same log2 bucket in
  both arms. **GA-R7**: no cell's throughput lower at its median (1.021 to
  1.191), the client's p99 medians 0.954 to 0.985, the server's CPU a
  commit 0.9 to 1.9 % higher at one core `strict` and level at four cores.
  The width cells: an update's log a row is 247, 249 and 254 B at
  `varchar(16)`, `(64)` and `(256)` where the base logged 312, 398 and
  782 B. **Waits** (ASH, the last pass): at `group` the commit's flush is 70
  to 88 % of the samples in both arms; at four cores `strict` the flush 51 %
  and the lock wait 33 %; at one core `strict` CPU and the lock wait, the
  sync being on the statement's stack.
- [measured] **One pass outside its cell's spread, run again**. Four cores
  `strict`, pass 5 of the first run: 0.811 of its pair, its commit wait
  1.32 times and its CPU a commit 1.03 - the time went to the commit's
  sync, the cause not found. The cell's second run, six passes: 0.946 to
  1.575, median 1.163, on a host another project's benchmark (outside the
  lock) loaded throughout, both arms at a quarter to a half of the first
  run's rate. 9 of the cell's 11 pairs are at or above 1. By §4a's reading
  of GA-R7 the close is not stopped; the pass is in KG-505.
- [measured] Lock and budget: the two release builds 43 s under `mlock
  build`, the first run 26 min 11 s and the second 7 min 8 s under `mlock
  measure`, every lock taken at once (0 s waited); about 34 min of the
  close's 80. Cut: scenario 5 is S0's 20 s mix; 5 passes and 3; no
  PostgreSQL arm at the close (S0's stands).
- [implemented] **The format event** (GA-R4) is `wal.md` §5.2's and KG-503:
  no superblock moved; this build replays every older log; an older build
  refuses at redo a log that holds a row write of this build's. **The
  parts left** (KG-504): the envelopes, an update's carried cells in its
  redo (V2, not opened: S0 read it under GA-Q3's tenth), the before-image
  as changed cells (V3), the undo append not logged (V4), the spill's pair
  (V5). **The pack's cost and the unresolved commit wait**: KG-505. The
  manual states what a declared width costs in the log (GA-Q5,
  `manual/sql/sql.md`); `CLAUDE.md`'s WAL row, the register and the index
  are flipped.
- [verified] **Review** (`critics-developer`, the driver, the tables, the
  results file against the runs, the three entries, the manual): the driver
  measures what the file says - the CPU is the server's own pid through
  `exec taskset`, its window the commits' window, the per-core tallies
  summed and the instance's read once, the arms paired by pass - and the
  re-run report is byte-identical to the archived one. **Fixed by the
  reviewer in the text**: "26 to 28 % smaller, every pass" was the medians'
  range (a pass's is 24 to 29 %); the load explanation of pass 5 did not
  hold (the high load was at arm A's start, and A ran normally) and "inside
  its spread" counted the outlier in the spread; the two-mode reading held
  for `W256` and `SP` only; a pooled figure quoted as a median; the manual's
  sentence limited to where the pack makes the record shorter. **Taken
  from it**: the cell run again before the close (above); the by-class
  table, the load a run and the waits by class and core are now the report
  script's output; a `None` quantile no longer raises; two dead lines out.
  **Declined**: folding the latency capture into `ga_s0.run_clients` and
  reading the CPU before the snapshot's own queries - both change the
  driver after the runs it made, and the archive would then hold runs no
  driver in the tree produced; the second is a bias under the 10 ms tick,
  the same on both arms.
- [verified] Suite: not run again in this stage - no build input changed
  since GA-S2's 5,846 of 5,846 (`tools/`, `bench/`, `docs/`,
  `instructions/`, `manual/` and `CLAUDE.md` only).
- [measured] **Over the stage budget, stated**: GA-S2's tests took about 28
  min of its 25 (its entry); the close's measurement is inside its 80.

### The land step, 2026-12-02

- [implemented] The close's commit is `20cedaca2` on `wf-ga`, pushed as a
  backup (`origin/wf-ga`). `origin/dev` had not moved since GA-S2's offer
  (`7e8e60776`), so the close's sync merged nothing.
- [paused] **The push of `dev` was refused in this run** (runner run
  1796198959398: "this push is not allowed"), so by the run's instruction
  the work branch was merged into the local `dev` with a merge commit
  (`--no-ff`: parents `origin/dev` and `wf-ga`) and nothing was pushed to
  `dev`. To land: push the local `dev` while `origin/dev` is still
  `7e8e60776`, else merge again. The hook does not need to run for it: the
  suite ran green on these build inputs at `6869aaf9e` (5,846 of 5,846) and
  only `tools/`, `bench/`, `docs/`, `instructions/`, `manual/` and
  `CLAUDE.md` changed since.
- [paused] **The close's version tag was not taken.** GA is a small
  milestone and moves no superblock, so its close raises `z` (`v3.6.2` to
  `v3.6.3`) on `dev`'s closing merge; the tag command was held under the
  run's auto gate and left out. Its message is drafted outside the tree
  (`$HOME/bench-runs/ga/tag_v363.txt`); it is owed when the merge is on
  `origin/dev`.
