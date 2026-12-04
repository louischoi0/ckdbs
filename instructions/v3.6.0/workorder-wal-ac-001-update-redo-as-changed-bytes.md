# Work order WAL-AC-001 - an update's redo and undo as the bytes it changed: GA's V2 and V3 read where GA's cells did not look, before a format event for the row's records and the undo record

Status: **WRITTEN 2026-12-03, AMENDED 2026-12-04, not opened**
(`raft-marks-2026-12-03.md` §10, `raft-marks-2026-12-04.md` §1). **The
amendment** puts step 2 - the undo record as the old bytes of the ranges
the update changed, GA's V3 - into this order beside step 1, on the
operator's words, given in Korean and rendered here: *"Put the undo delta
in, and check first whether it steals."* The steal question is answered in
§1a, read at `d020817e` (`origin/dev`); the rest of §1 stays as read at
`bb30ac859`. The file keeps its name so that the citations to it stand.

The order as first written (`raft-marks-2026-12-03.md` §10),
on the operator's words, each given in Korean and rendered here: *"Is there
a way to cut the size of the WAL files (redo, undo, operation and so on) by
compression or by merging data?"*; *"The full page image as it is has parts
that do not fit kdbs, does it not?"*; *"What about delta encoding?"*; then,
to CLA's answer, which laid out two steps - (1) `HEAP_OVERWRITE` logged as
the byte ranges that changed, (2) the undo record kept as the changed
ranges' old bytes - *"Write the exploratory milestone for step 1."* Written
by CLA in a claude.ai session on `wal-ac-001-update-redo-changed-bytes`, a
branch of the session's clone, from `bb30ac859` (`origin/dev`), documents
only. **Nothing was built, run or measured.** §1 is read in the tree at
`bb30ac859`; every figure is quoted from the file named beside it.

**Follows GA** (`workorder-ga-fixed-length-row-in-the-log.md`, closed
2026-12-02), under `docs/rules/rule-document-ids.md` §3: GA measured this
order's candidate as its V2 and did not open it, and what GA left to this
order is the question whether V2 pays on a row shape GA's cells did not
hold. **CLA's answer of step 1 was given before GA's S0 was re-read; §0
states what GA had already measured, which the answer did not.** Inside
this file `S0`, `R1`, `Q1` are `WAL-AC-001-S0`, `-R1`, `-Q1`.

**Exploratory, measurement first.** A census and a spike (S0) come before
any engine change, and a proof (S1) before the build.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `bb30ac859`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md`
§1, §2 (V2 to V5), §3 (GA-R1 to GA-R9);
`bench/v3.5.3/results-ga-s0-v3.5.3-298-gd5eb5e2e4.md` ("V2, and part D
after V1"); `bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`;
`docs/inflight/known-gaps.md` KG-503, KG-504, KG-505; `docs/spec/wal.md`
§5.2, §9, §10, §11a; `docs/spec/txn.md` §3.3, §3.5;
`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md` (written, not
opened); `workorder-gb-template-read-modify-write.md` (open; GB-R5);
`workorder-wal-ab-001-recycled-segment-body.md` (open, a format event).

## 0. What WAL-AC-001 is

`[source-read]` An `UPDATE` appends the row twice: the old row whole as an
undo page's append (`UNDO_WRITE`, `src/server/command_dispatcher.cpp:17211`)
and the new row whole as `HEAP_OVERWRITE` (`:17272-17300`), each packed
since GA - its zero bytes left out (`include/kds/wal/payload.hpp:582-591`).
The new row's record still carries every nonzero byte of every cell the
statement did not assign.

`[measured]` **GA read exactly this and did not open it** (KG-504;
`results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`):

- In scenario 5 the carried cells' nonzero bytes are 7.1 to 7.4 % of the
  log with V1, half of it in the redo record (3.6 to 3.7 %), "which is all
  V2 can reach"; V2 packed takes 3.3 to 3.4 points of the whole log. Under
  GA-Q3's tenth, so not opened.
- In the single-counter update cells (W16, W64, W256) the redo half is 8.1
  to 9.5 % of the log with V1.
- A record: `HEAP_OVERWRITE` 84 to 85 B with V1 becomes 52 B with V2 packed
  in scenario 5; 72 to 80 B becomes 48 B in the W cells. **32 of those 52
  bytes are the record's header**, which no candidate here takes.
- The spike's timed span, both images classified and V2 built, was 263 to
  524 ns an update - an upper bound on V2's build.

**So in the cells GA ran, this order's whole reach is known: about 3.5
points of the log, 8 to 9.5 at most.** What GA's cells did not hold:

1. `[measured]` **A row whose carried cells are full.** The carried bytes
   left in a packed redo image were 28 B in scenario 5 and 23 B in every W
   cell: the W cells widened the *declared* width around one 12-byte value,
   so what they widened was padding, which V1 already takes. `[design]` V2's
   saving an update is the carried cells' nonzero bytes and their mask
   bytes; no cell read it for a row carrying more than 28 of them.
2. `[operator]` **The shapes the engine is built for.** GA-Q3's "the log"
   was read as scenario 5's (CLA's reading, the results file says so). The
   operator's named shapes - a ledger transaction, a stock trade, an
   e-commerce order (the operator's words in GB's status) - are one row read by key and written
   back with one or two cells changed: the statement V2 shortens. No file
   reads their log by part.
3. `[design]` **The form.** GA's V2 logs the assigned *cells*. A record of
   the *bytes that differ* between the two images the walk already holds is
   a second form: it needs no schema in the codec, and it omits an assigned
   cell's bytes that did not change. Not spiked.
4. `[design]` **The bar.** GA-Q3's tenth is "CLA's, with no figure behind
   it" (GA-Q2's own words for its number); GB's line, the operator's, is
   1 % (GB-R5), given for GB only.

**The undo half (added 2026-12-04).** `[measured]` GA laid V3 out on paper
and did not propose it (`results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`, "V3, V4
and V5 on paper"): its reach is the carried bytes of the before-image, 3.6
to 3.7 % of scenario 5's log after V1 (28 B an update), and its obligation
is a new persisted undo-record format (`txn.md` §3.3), a version walk that
rebuilds an old version by laying deltas over a newer one (`txn.md` §3.7),
and a rollback that composes them. GA's reason for not proposing it was
"the gain is under V2's and the obligation is on the read path". The
operator has now asked for it. `[design]` **With both halves the reach in
scenario 5 is about 7 points of the log** (V2's 3.3 to 3.4 plus V3's 3.6 to
3.7, GA's figures added; never measured together), under GA-Q3's tenth;
whether a full row or the operator's shapes reach further is S0's question
for both halves alike.

**What WAL-AC-001 is not.** KG-504 names the larger parts left after GA: the
envelopes (part A, 24.7 to 25.3 % of the log before GA) and the undo
append's logging (V4, 12.3 to 12.7 % after V1). This order takes neither
(§7).

**In one line**: the update statement's redo record and its undo record
each carry only the byte ranges the update changed - the new bytes and the
old bytes - measured on full rows and on the operator's shapes, and built
only if a figure there says so, behind two proofs: that redo over the
page's prior bytes yields the same page, and that a version walk and a
rollback laying the old bytes over the newer tuple yield the before-image
today's record holds.

## 1. The tree as read `[source-read]`, at `bb30ac859`

- **The payload.** `HEAP_INSERT` and `HEAP_OVERWRITE` share one shape: 20
  fixed bytes - `trx_id`, `undo_ptr`, `slot`, `tuple_len` - then the tuple
  from the Keystone word on (`include/kds/wal/payload.hpp:127-151`). A
  record's header is 32 bytes (`include/kds/wal/record.hpp:342`).
- **The update's writer.** The write walk has both images in hand: the
  before-image `image` it appends as undo (`command_dispatcher.cpp:17211`)
  and the new tuple `encoded.value()` it logs (`:17289-17298`), through
  `WalManager::AppendRow`, which packs (`src/wal/manager.cpp:587`).
- **The other writers of `HEAP_OVERWRITE`**: a rollback's compensation
  (`src/txn/row_compensation.cpp:48`), a catalog row
  (`src/catalog/catalog.cpp:334`), the dropped-column clean
  (`src/exec/clean_dropped.cpp:92` through `LogHeapWrite`,
  `src/exec/wal_row_log.cpp:132`).
- **Redo.** `ApplyHeapWrite` decodes the payload and lays the whole tuple
  with its two header fields (`src/wal/redo.cpp:108-146`,
  `PageView::RedoWriteTuple`, `src/storage/heap/heap_page.cpp:477`); an
  overwrite naming a free slot is `Corruption` (`redo.cpp:125-131`).
- **The gate.** A record is applied only where the page's `page_lsn` is
  below its LSN, and the page is then stamped (`redo.cpp:486`, `:514`;
  `wal.md` §9). `[design]` Today an overwrite's record is also an image of
  its tuple: replayed over a tuple in any state it yields the same bytes.
  `HEAP_DELETE_MARK` and the slot records are not images and rest on the
  gate alone.
- **The packed kinds** are 38 to 41 (`record.hpp:284-287`), the highest
  assigned (`:298-299`); `kSuperBlockVersion` is 44
  (`include/kds/server/superblock.hpp:322`), moved by WAL-AB-001-S2.
- **Readers of a row record's payload**, as GA-S0 listed them at
  `7e8e60776` (GA's §8): redo and analysis; restore and the undo phase
  decode none. `[assumed]` unchanged at `bb30ac859`; S0 re-reads.

## 1a. Steal, and who reads the before-image `[source-read]`, at `d020817e`

Read on 2026-12-04 for the amendment, before the undo half was written in.

**KDS steals.** A page holding an uncommitted change can reach the disk,
and recovery is built on it:

- The writeback's only gate is the log's: flush-before-evict, the log
  durable up to the page's LSN before its frame is reused
  (`docs/spec/eviction.md:45`, EV2). The batch gate in
  `DevicePageStore::WriteBack` (`src/storage/device_page_store.cpp:2094`)
  asks `IsDurable(run_lsn)` (`:2329`) and asks nothing of any transaction.
  No reading here found a test of a transaction's state on that path.
- `txn.md` §3.3 (`docs/spec/txn.md:412`) states it: the log inside the
  replay range does not cover a write whose page was written back before a
  checkpoint, so recovery's undo phase walks `txn_prev_undo_ptr`'s chain
  on the undo pages rather than the log.
- Recovery repeats history: redo restores uncommitted writes by design
  (`src/wal/recovery.cpp:51-56`), then the undo phase rolls each loser back
  (`:97-108`, `RecoveryUndo::RollBack`, `src/txn/recovery_undo.cpp:305`),
  laying each overwrite record's image over the slot
  (`recovery_undo.cpp:236-238`, `CompensateOverwrite`).

**So the before-image cannot be dropped from the durable state.** Even
under no-steal, redo's repeated history would put a loser's bytes on the
page and the undo phase would need the old bytes to take them off. What
this order may change is the undo record's *form*, not whether it exists
or is logged. (Whether it is logged is V4, §7.)

**The readers of an undo record's image**, at `d020817e`:

| reader | where | what it does with the image today |
|---|---|---|
| a version walk (every MVCC reader below the newest version) | `src/txn/visibility.cpp:20`, `:35` | `payload.assign(image)`: replaces the walk's payload with the record's image, newest record first; a `kDeleteMark` record keeps the payload, "the newer undo record already restored them on the way down" (`:38-43`) |
| recovery's undo phase | `src/txn/recovery_undo.cpp:236-238`, through `UndoLog::Read` (`src/txn/undo_log.cpp:180`) | lays the image over the slot as the loser's compensation, whose own `HEAP_OVERWRITE` is a whole image |
| redo of `UNDO_WRITE` | `src/wal/redo.cpp:206-223` | writes the record, image included, at its offset on the undo page |

`[source-read]` **A live rollback does not read the undo page**: the
transaction's in-memory trail keeps its own copy of the image
(`src/txn/manager.cpp:241`) and compensates from it (`:524`). `[design]`
The trail is memory; the undo half need not touch it.

`[design]` **The walk is already the shape a delta needs.** It starts from
the newest tuple and steps to older records one at a time, carrying one
payload; the `kDeleteMark` arm already relies on a newer record having
restored bytes on the way down. A delta record would lay its old bytes over
that payload where today the image replaces it: one record read a step, as
today. What changes is the correctness obligation, not the number of reads.

## 2. The candidates `[design]`

Each changes what the update statement's redo record carries, and nothing
else.

**C1 - the assigned cells** (GA's V2). The record names the slot, the two
header fields and, for each cell the statement assigned, its offset and
bytes; packed whole as GA packs.

**C2 - the bytes that differ.** The record carries runs `(offset, length,
bytes)` over the tuple, computed by comparing the before-image with the new
tuple in the walk; packed whole. The codec reads no schema.

**C0 - today's record**, the control, and what is logged whenever a
candidate's record is not shorter (R7).

**Redo, for C1 and C2**: the applier reads the tuple the page holds at the
slot, lays the runs over it, and writes the two header fields as today.

**The undo half (added 2026-12-04).** For the update statement's undo
record only:

**U1 - the old bytes of the changed ranges** (GA's V3). A new
`UndoRecordType` beside `kOverwrite` whose image is runs `(offset, length,
old bytes)` over the tuple, the same ranges as the redo record's (C2's runs,
or C1's cells if Q3 picks C1), so the two halves are computed once in the
walk. The 44-byte header (`txn.md` §3.3) is kept; `image_len` is the runs'
length. The `UNDO_WRITE` that logs it is packed as GA packs.

**U0 - today's `kOverwrite` record**, the control, and what is written
whenever U1's record is not shorter (R7), and by every other writer of an
overwrite's undo (a catalog row, the dropped-column clean, whatever S0's
census finds).

**A version walk over U1**: lay the record's old bytes over the walk's
payload at their offsets. **Recovery's undo over U1**: read the tuple at
the slot (re-found by key as today), lay the old bytes over it, and
compensate with the whole rebuilt image, so the compensation record is
today's. `[design]` **Laying old bytes is idempotent on either side of the
update**: over the post-image it yields the pre-image, and over the
pre-image (a crash after the `UNDO_WRITE` and before the row record, or a
walk that met the record before the row was written) it yields the
pre-image again. The record carries values, never a difference such as an
XOR, so no order of application doubles it.

**The pair, if both halves are taken**: one walk computes the ranges once;
the redo record carries their new bytes and the undo record their old
bytes. Each half is built and measured on its own as well (Q0, Q8).

**What it does not propose**: whether the undo append is logged (V4), the
spill's pair (V5), a record's header, an insert, a split or a page image;
any undo record but the update statement's overwrite; the in-memory trail
of a live rollback.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | There is a cell of Q1's - a full row, or one of the operator's shapes - where the carried cells' nonzero bytes in the redo record are at least Q2's share of the log a commit | every cell reads under it; the order then closes after S0 with the figures recorded, as GA closed V2 |
| H2 | C2's record is shorter than C1's on those cells by more than its run headers cost | C2 is not shorter, or shorter only on cells where C1 already meets Q2 |
| H3 | Building the record costs no more than GA's bound (263 to 524 ns an update, classification included), and the statement's CPU a commit does not rise outside the cell's spread | S0's timed span is above it, or S3's A/B reads the CPU outside the spread |
| H4 | **Redo of a C1 or C2 record over the page yields, byte for byte, the page today's record yields** `[quiet-wrong]`: every change to a tuple's bytes or to which slot holds it, between two records of that page, is itself a logged record stamped on the page, so the tuple redo finds is the before-image the writer compared against | S0's census finds a writer of a tuple's bytes that logs nothing or does not stamp (a flag bit set in place, a cell zeroed, a row moved), or S1's proof finds an order of records - an image's heal, a split, a slot's reuse, a rollback, a restore over an incremental chain - under which the tuple differs |
| H5 | The saving shows in the whole log a commit (GA-R2's form), not only in the record | S3 reads the whole log inside the A/A spread |
| H6 | A statement that is not an `UPDATE`, and an `UPDATE` whose record falls back to C0, pay nothing | any such cell reads above A outside the floor |
| H7 | There is a cell of Q1's where the before-image's carried nonzero bytes in the undo record, plus H1's redo share, are at least Q2's share of the log a commit | every cell reads under it with both halves; the undo half then closes after S0 with its figures recorded |
| H8 | **A version walk over U1 records yields, at every step, byte for byte the payload today's walk yields** `[quiet-wrong]`: every change to a tuple's bytes between two versions on its chain is an update statement's record whose ranges cover it, so the newer payload differs from the older only inside the ranges | S0's census finds a writer that changes a tuple's bytes and leaves no undo record on its chain, or one whose undo is U0 next to a U1 that assumed its bytes (the dropped-column clean zeroing a cell in place, a flag word set in place, a catalog row), or S1's proof finds a payload that differs at any step - after a leaf division, a slot's reuse, a rollback's compensation, a `PURGE`, a purge of the chain's tail, a restore over an incremental chain |
| H9 | **Recovery's undo over U1 rebuilds the image today's undo phase lays** `[quiet-wrong]`, whether the crash fell after the row record or between the `UNDO_WRITE` and the row record | S1's proof or S2's crash rig, cut at every record, finds a loser whose rolled-back tuple differs from today's |
| H10 | A version walk step over U1 costs no more than today's `payload.assign` of the whole image, and a read-heavy cell's CPU a statement does not rise outside its spread (reads weigh 45, `CLAUDE.md`) | S0's timed span of the walk step is above today's, or S3's read cell reads its CPU outside the spread |

No hypothesis claims the commit wait. GA's close read it lower at the
median and unresolved in half its cells (KG-505); S3 reports it and claims
nothing from it.

## 4. Rules

- **R1. Measure before building.** S1 opens only on S0's reading and the
  operator's word (Q0, Q2).
- **R2. Nothing else on a page moves** (GA-R1, narrowed 2026-12-04). No
  tuple, page or var-heap layout changes, and no undo record but the update
  statement's overwrite, which U1 adds as a new type beside `kOverwrite`
  with `txn.md` §3.3's header unchanged. Only the update statement's redo
  record and that undo record change: a rollback's compensation, a catalog
  row and the dropped-column clean keep the whole image in both.
- **R2a. The undo half is a persisted-format change** (added 2026-12-04):
  undo pages live on the volume and in a backup, so an older build meeting
  a U1 record refuses it by name at the walk and at recovery's undo, and a
  backup or PITR over a volume holding U1 records needs this build. Stated
  with R5's format event, not as a second one.
- **R2b. The read path is judged** (added 2026-12-04): the undo half lands
  only with H8 proved and H10 measured; GA's reason for not proposing V3
  was this path.
- **R3. Byte for byte** `[quiet-wrong]` (GA-R3): after redo every page is
  the page today's records would have rebuilt, for every row shape GA-R3
  lists and for every order of records H4 lists. The proof comes before the
  code.
- **R4. A record that cannot be laid ends recovery by name and changes no
  page** (GA-R5): a run outside the tuple, a length that disagrees with the
  slot's, a free slot, a payload that is not exactly one encoding.
- **R5. The format event is its own item** (GA-R4), said as DH-R3 says it:
  a new record kind beside those that stand, what this build reads of an
  older log (everything), what an older build does with a log holding the
  new kind (refuses it at redo by name, KG-503's reading), what a backup or
  a point-in-time recovery over it needs. The build does not land while
  another format event is open (§8).
- **R6. Every reader in the stage that adds the writer** (GA-R6). EJ's feed
  to come would no longer find an updated row whole in one record; its
  order takes a note in S0 (Q6).
- **R7. Never longer.** An update whose candidate record is not shorter
  than its packed image is logged as today.
- **R8. Judged by the whole log** (GA-R2): every cell reports the whole
  log's bytes a commit first, then the commit wait, then the part; the last
  run of a repeated cell collects its waits through ASH.
- **R9. No `[quiet-wrong]` item is adopted on a standing go-ahead** (GA-R9):
  Q4 and the proof's acceptance are the operator's own marks.
- **R10. No constant without a figure.** A run's minimum length, a bar and
  a fallback threshold are S0's figures or the operator's, not this file's.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 5. Items for the operator (WAL-AC-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 only, both halves: the census and a spike that is not landed, then a stop | (b) through S1's proof; (c) whole, if S0 meets Q2 | |
| Q1 | Which cells S0 reads. | GA's six (`tools/ga_s0.py`: S5_1, S5_4, W16, W64, W256, SP) as the control; a **full-row** cell - GA's W table with values that fill their cells - at three widths, which bounds the saving from above; and one cell a shape of the operator's: a ledger row read by key and written back with its balance changed, and GB's read-modify-write template where GB has landed it | (b) GA's cells and the full-row cell only; (c) cells the operator names | |
| Q2 | What saving opens the build. | a tenth of the whole log a commit, beyond V1, in a cell of the operator's shapes - GA-Q3's number kept, the full-row cell alone not enough | (b) GB-R5's 1 %; (c) another number, the operator's | |
| Q3 | The form. | C2 if S0 shows it shorter than C1 on the cells that meet Q2, else C1 | (b) C1 whatever S0 shows, as GA spiked it | |
| Q4 `[quiet-wrong]` | Whether the record lets redo check the tuple it is laid over. | the record carries a 4-byte checksum of the prior tuple's bytes; redo compares before it lays and refuses by name on a mismatch - 4 bytes a record against H4 failing silently | (b) no check: the page-LSN gate and S1's proof; (c) checked in the simulation and debug builds only | |
| Q5 | The format event. | one new record kind, its payload packed as GA packs, the superblock moved once, after WAL-AB-001's close | (b) held until another order's format event, and landed with it | |
| Q6 | EJ's feed. | a note in EJ's order: an updated row is the before-image with the record laid over it; nothing of the feed is built here | (b) the order waits for EJ's census | |
| Q7 | A writer S0 finds that changes a tuple's bytes and logs nothing. | the order stops for the operator and the finding gets a `docs/inflight/bugs/` file: it is a statement about today's engine, whatever becomes of this order | - | |
| Q8 | Whether the two halves are judged and built together. (2026-12-04) | each half judged on its own against Q2 and built only if it meets it; when both do, one format event carries both | (b) the pair judged together against Q2, built together or not at all; (c) the undo half only if the redo half is built | |
| Q9 `[quiet-wrong]` | Whether a U1 record lets the walk and the undo phase check the payload it is laid over. (2026-12-04) | the record carries a 4-byte checksum of the post-image's bytes inside its ranges; the undo phase compares and refuses by name on a mismatch, the version walk compares in simulation and debug builds only, since it runs on every old-version read | (b) checked on both paths in every build; (c) no check: H8's proof alone | |
| Q10 | A writer S0 finds that changes a tuple's bytes in place under a chain whose records would be U1 (H8's refutation). (2026-12-04) | that writer's change takes a U0 record or the chain is cut at it, decided per writer in S1 with the operator's mark; never a U1 laid across it | (b) the undo half is dropped and the order carries the redo half only | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census and the spike, no landed engine code. **Every writer of a tuple's bytes on a page**, and for each whether it is logged and stamps (H4's premise): the insert, the update, the delete mark and its clear, the Keystone word's flag writes, a rollback, the dropped-column clean, a leaf's division, a heap slot's reuse, the var-heap's cell. GA's readers' census re-read at the opening commit. **For the undo half: §1a's readers re-read, every writer of an overwrite's undo record, and every writer that changes a tuple's bytes in place with no undo record on its chain** (H8's premise, Q10). The spike in the update walk, as GA-S0's was: for each cell of Q1 the carried nonzero bytes in the redo image and in the before-image, C1's and C2's record and U1's plain and packed, the timed span, and the whole log a commit with each half and with both; **the version walk's step timed, today's `payload.assign` against a laying of runs, on a read cell over a chain of 1, 4 and 16 versions** (H10). H1, H2, H7 answered, H3's and H10's bounds read; a stop | `instructions/v3.6.0/wal-ac-001-s0-census.md`; `bench/<version>/results-wal-ac-001-s0-<describe>.md`; the driver under `tools/` |
| **S1** | the proof of H4 and R3 on paper, record kind by record kind and order by order; the record's layout (Q3, Q4), its fallback (R7) and its refusals (R4). **For the undo half, if S0 keeps it: the proof of H8 and H9, chain by chain and order by order, U1's layout (Q9), each in-place writer's disposition (Q10), and R2a's statement.** A stop for Q4, Q9, Q10 and the proofs' marks | `instructions/v3.6.0/wal-ac-001-s1-proof.md` |
| **S2** | the build: the codec, the update walk's writer, redo's applier, the kind's name, bound and tally; **the undo half's type, writer, the version walk's and the undo phase's laying, and the older build's refusal (R2a)**; the format event (R5). Cells: every row shape of GA-R3 rebuilt byte for byte; the crash rig cut at every record, **the undo phase's rolled-back tuple compared with today's at every cut (H9)**; a torn page healed from its image and then patched; a record laid after a split and after a slot's reuse; **a version walk over U1 records of every row shape compared step by step with a U0 walk of the same history, after a leaf division, a slot's reuse, a rollback and a purge of the chain's tail (H8)**; the checks' mismatches refused by name (Q4, Q9); an update that falls back | code; `wal.md` §5.2, §9, §11a; `txn.md` §3.3, §3.7 |
| **S3** | GA-S3's form (`tools/ga_s3.py`): the opening commit against the closing one, interleaved with A/A, `group` and `strict`, one core and four, Q1's cells **and a read cell whose readers walk old versions**; the whole log a commit, the commit wait, throughput, the server's CPU a commit **and a read statement**; the last pass with ASH. H3, H5, H6, **H10** answered | `bench/<version>/results-wal-ac-001-s3-<describe>.md` |
| **S4** | the close: KG-504's V2 **and V3** entries restated with what was read, KG-503 extended to the new kind **and the new undo type**, EJ's note (Q6), the manual's statement of what an update logs **and what a backup taken by this build needs to restore (R2a)** | specs, `known-gaps.md`, `manual/server/` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, the close.

## 7. What WAL-AC-001 does not do

- Change any undo record but the update statement's overwrite, or the live
  rollback's in-memory trail (§1a).
- Drop the before-image from the durable state: KDS steals and recovery
  repeats history (§1a), so the old bytes stay on the undo page in one form
  or the other.
- Stop logging the undo append (V4), join the spill's pair (V5), or shorten
  a record's header (part A) - each larger than this order's reach by GA's
  figures, each its own order if the operator asks for it.
- Touch a page image, a split's record or an insert's.
- Compress a flush, a segment or the archive.
- Claim the commit wait.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1: no engine code lands in either.
- **S2 is a format event and waits for WAL-AB-001's close**, which is open
  with its own (segment format 3, superblock 44 at S2); two format events
  are not open at once (R5). The undo half's new type (R2a) is part of the
  same event, not a second one.
- GB is open and writes in the update walk; S2 lands after the GB stage
  that last touches `command_dispatcher.cpp`'s write walk, or rebases on it.
- EJ does not wait for this order; it takes Q6's note.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written on `wal-ac-001-update-redo-changed-bytes` from `bb30ac859`,
documents only. §1 read at `bb30ac859`; GA's results files are quoted for
every figure and nothing was run for this order. The session's clone is
shallow and carries no tag, so no `git describe` version is stated.

### Amended 2026-12-04

On the operator's words (`raft-marks-2026-12-04.md` §1), on
`wal-ac-001-undo-delta` from `d020817e` (`origin/dev`), documents only.
The undo half (GA's V3) was added: §0's undo paragraph, §1a (steal and the
image's readers, read at `d020817e`), U1 and U0 in §2, H7 to H10, R2
narrowed and R2a, R2b added, Q8 to Q10, the undo half's work in S0 to S4,
and §7 restated. **The steal question was answered before the undo half
was written: KDS steals, and recovery repeats history, so the before-image
stays durable and only its form is open** (§1a). Nothing was built, run or
measured; GA's figures are quoted. The title gained "and undo"; the file
name did not change, so the citations to it stand.
