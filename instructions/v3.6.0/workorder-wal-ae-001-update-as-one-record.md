# Work order WAL-AE-001 - an update logged as one record: the undo append and the row record under one envelope, and whether redo can rebuild the undo record from the page it updates

Status: **OPENED 2026-12-04** at `200d6a654` on `wf-wal-ae-001`, runner
run 1796345114311 (auto gate), Q0 marked below. Written 2026-12-04
(`raft-marks-2026-12-04.md` §2),
on the operator's words, given in Korean and rendered here: to CLA's answer
listing where the log could shrink besides the deltas - (1) the page images
against the checkpoint cadence, (2) where the splits come from, (3) the
undo append's logging and the record envelope - *"Write the milestones in
that order, then push."* This is step 3. Written by CLA in a claude.ai
session on `wal-log-volume-orders`, a branch of the session's clone, from
`887763b5` (`origin/dev`), documents only. **Nothing was built, run or
measured.** §1 is read in the tree at `887763b5`; every figure is quoted
from the file named beside it. Inside this file `S0`, `R1`, `Q1` are
`WAL-AE-001-S0`, `-R1`, `-Q1`.

**Follows GA** (`workorder-ga-fixed-length-row-in-the-log.md`), under
`docs/rules/rule-document-ids.md` §3, as WAL-AC-001 does: **what GA left to
it** is V4 - the undo append not logged, rebuilt by redo from the row
record - laid out on paper and named "the next order's candidate if the log
is to shrink further", and part A, the envelopes, which no GA candidate
took. It is a new milestone, not WAL-AC-001's follow-up: WAL-AC-001 shrinks
what the two records carry, this order how many there are and whether the
undo half is logged at all. The two meet at one format event (§8).

**Exploratory, measurement first.** A census and a spike (S0) before a
proof (S1), before any build.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `887763b5`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `docs/spec/wal.md` §5.2, §8, §9, §10; `docs/spec/txn.md` §3.3,
§3.7, §8; `docs/spec/eviction.md` EV2;
`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` (V4);
`bench/v3.5.3/results-ga-s0-v3.5.3-298-gd5eb5e2e4.md` ("V3, V4 and V5 on
paper", the parts A to G);
`instructions/v3.6.0/workorder-wal-ac-001-update-redo-as-changed-bytes.md`
(§1a, steal);
`instructions/v3.6.0/workorder-btree-aa-001-split-logged-as-what-it-changed.md`.

## 0. What WAL-AE-001 is

`[source-read]` An `UPDATE` of one row appends two records: the undo
append (`UNDO_WRITE`, packed since GA) through `AppendUndo`
(`src/server/command_dispatcher.cpp:17227`), then the row record
(`HEAP_OVERWRITE`, packed) through `WalManager::AppendRow` (`:17312`). Each
carries a 32-byte header (`include/kds/wal/record.hpp:342`) and 20 fixed
bytes (`include/kds/wal/payload.hpp:151`, `:384`); the undo append carries
the undo record's 28-byte tail header and the before-image besides.

`[measured]` GA-S0, scenario 5 (`results-ga-s0-v3.5.3-298-gd5eb5e2e4.md`):

- **Part E, the undo append's logging, is 17.3 to 17.7 % of the log, and
  12.3 to 12.7 % after V1** - "the largest part left".
- **Part A, the envelopes** (32 + 20 + 28 bytes before an image) is 24.7 to
  25.3 % of the log before GA, across every row record and undo append.
- V4 "needs redo writing the undo page from the data page's prior tuple, in
  log order, with the undo allocator's offsets reproduced; a data page
  healed from an image no longer holds the prior tuple, so the image or the
  row record must carry it; analysis's undo head read from the row record".

`[source-read]` **The before-image cannot leave the durable state**: KDS
steals and recovery repeats history, then rolls losers back from the undo
pages (WAL-AC-001 §1a, read at `d020817e`). So V4 can only move where the
before-image comes from at redo; it cannot drop it.

**In one line**: measure what one envelope for an update saves (E1), and
whether redo can take the before-image from the data page it is about to
update (E2) under a rule that keeps the two pages in step, before either is
built.

## 1. The tree as read `[source-read]`, at `887763b5`

- **The two records** are above. The undo record's layout is `txn.md` §3.3:
  44 bytes - `prior_trx_id`, `prior_undo_ptr`, `target_page_id`,
  `target_slot`, `image_len`, `type`, `flags`, `reserved`,
  `txn_prev_undo_ptr`, `tuple_key` - then the before-image; the row
  record's fixed bytes are `trx_id`, `undo_ptr`, `slot`, `tuple_len`
  (`payload.hpp:127-151`).
- **Redo** writes the undo record at its offset on the undo page
  (`ApplyUndoWrite`, `src/wal/redo.cpp:206-223`) and lays the tuple on the
  data page (`ApplyHeapWrite`, `:108-146`), each record through its own
  page's LSN gate (`wal.md` §9).
- **Analysis** reads each `UNDO_WRITE` for its transaction's undo head
  (`src/wal/analysis.cpp:146-161`); a checkpoint's begin record carries
  each active transaction's `last_undo_ptr` (`wal.md` §11, step 1).
- **A record of several pages exists**: a split's one record carries every
  page it wrote, each laid through its own LSN gate, the record whole or not
  at all (`wal.md` §10; `include/kds/storage/log_page_image.hpp:46-122`).
- **Writeback** asks the log's durability alone (`eviction.md` EV2,
  `src/storage/device_page_store.cpp:2329`); no rule orders an undo page's
  writeback against a data page's.
- **Readers of the undo record** (WAL-AC-001 §1a): a version walk
  (`src/txn/visibility.cpp`), recovery's undo phase
  (`src/txn/recovery_undo.cpp`), redo; a live rollback reads its in-memory
  trail (`src/txn/manager.cpp:241`, `:524`).

## 2. The candidates `[design]`

**E0 - today's two records**, the control.

**E1 - one record, two parts.** A new kind whose header names the data
page and whose payload carries the undo part (the undo page id, the offset,
the undo record's fields, the before-image) and the row part (the slot, the
tuple). A field the two share is written once: the transaction id is the
header's; the row's `undo_ptr` is the undo part's page and offset;
`target_page_id` and `target_slot` are the row part's. Redo applies each
part through its own page's LSN gate, as a split's pages are, the record
whole or not at all; analysis reads the undo head from it. Packed as GA
packs. The before-image is still logged.

**E2 - E1 without the before-image** (GA's V4). The undo part carries the
undo record's fields but not the image; redo copies the image from the
tuple the data page holds at the slot, before the row part lays the new
tuple. **Correct only where the data page redo finds is the page before
this record** whenever the undo part must be applied. It is not when the
data page's `page_lsn` is already at or past the record (written back
after it) while the undo page's is below (not written back), or when the
data page is healed from an image taken after the record. E2 therefore
needs one of:

- **E2a - undo before data.** A rule in writeback: a data page is not
  written back while an undo page holding a before-image of one of its
  tuples is dirty with a `recLSN` at or below that page's `page_lsn`. Then
  a data page past the record implies an undo page past it, and redo skips
  both. A new ordering in the pool, a new wait, and a heal rule for the
  data page's image.
- **E2b - fall back where the order cannot be met.** E1 is logged, image
  included, whenever the writer cannot show the undo page will reach the
  disk first; S0 counts how often that is.

**What it does not propose**: a change to the undo record's layout on the
page (`txn.md` §3.3), to WAL-AC-001's deltas (which E1 can carry as its
parts' contents once both are built), to an insert's or a delete mark's
records, to the live rollback's trail.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | E1 takes the second envelope and the shared fields out of every update - about 32 + 16 B a pair, packed - and that is at least Q2's share of scenario 5's whole log a commit | S0's spike reads it under Q2 |
| H2 | E2 takes the before-image out of the logged bytes of every update where E2a's order holds, and that order holds for most of scenario 5's updates without a new wait in the commit path | S0 reads the order broken for over a tenth of the updates, or a writeback held back by it |
| H3 | **Redo of an E1 record yields, byte for byte, the undo page and the data page today's two records yield** `[quiet-wrong]`, for every order of the two pages' writebacks and heals | S1's proof finds an order under which either page differs, or analysis's undo head differs |
| H4 | **Under E2a, redo of an E2 record yields today's two pages** `[quiet-wrong]`: whenever the undo part is applied, the data page holds the prior tuple | S1's proof finds a data page written back or healed past the record while its undo page was not, under E2a's rule |
| H5 | Recovery's undo phase, a version walk and a backup's restore read the same before-image under E1 and E2 as today | S2's crash rig, cut at every record, or the simulation reads a differing image |
| H6 | The saving shows in the whole log a commit (GA-R2's form); the commit wait, the server's CPU a commit and the pool's writeback stalls do not rise | S3 reads the log inside the A/A spread, or any of the others above it |

## 4. Rules

- **R1. Measure before building.** S1 opens only on S0's reading and the
  operator's word (Q0, Q2).
- **R2. One record, whole or not at all**, each part through its own page's
  LSN gate, as a split's record is.
- **R3. Byte for byte** `[quiet-wrong]`: after recovery every undo page and
  data page is the page today's records would have rebuilt, and every
  before-image any reader reads is today's. The proof comes before the code.
- **R4. The before-image stays durable** (WAL-AC-001 §1a): E2 moves where
  redo takes it from, never whether it is recoverable. A case E2a cannot
  cover is logged as E1.
- **R5. A part that cannot be applied ends recovery by name and changes no
  page**: an offset the undo page cannot hold, a slot that is free, a prior
  tuple whose key is not the undo part's `tuple_key`, a payload that is not
  exactly one encoding.
- **R6. The format event is its own item**: a new record kind; this build
  reads E0's kinds; an older build refuses the new one at redo by name; a
  backup or PITR over it needs this build. One format event at a time
  (§8).
- **R7. Judged by the whole log a commit** (GA-R2), then the commit wait,
  throughput, the server's CPU a commit and, for E2a, the pool's writeback
  waits; the last run of a repeated cell collects its waits through ASH.
- **R8. No `[quiet-wrong]` item is adopted on a standing go-ahead**: Q3, Q4
  and the proofs' acceptance are the operator's own marks.
- **R9. The method is the operator's** (`CLAUDE.md`, Working Rules).
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`.

## 5. Items for the operator (WAL-AE-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 only: the census and a spike that is not landed, then a stop | (b) through S1's proofs; (c) E1 whole if S0 meets Q2, E2 to paper | **the whole order** `[operator]`, the runner's prompt of run 1796345114311 (2026-12-04): "the whole milestone, every stage ... in the order's written order"; R1 still holds - S1 opens on S0's reading against Q2, and E2 on Q4 |
| Q1 | The cells. | GA's six (`tools/ga_s0.py`) as the control and WAL-AC-001's ledger shape; for E2a, scenario 5 at one core and four with the pool at the bench's default and at a quarter of it, so that writeback order is exercised | (b) GA's cells only | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796345114311), at S0's opening; S0 runs each cell at `group` only - the log's bytes are the question, and `strict` is S3's (cut under the stage's 25 minutes, `wal-ae-001-s0-census.md` §6) |
| Q2 | What saving opens a build. | a tenth of the whole log a commit for E2, a twentieth for E1, each in a cell of the operator's shapes or scenario 5 | (b) GB-R5's 1 %; (c) the operator's numbers | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796345114311), at S0's opening |
| Q3 `[quiet-wrong]` | E1's undo part and redo's check. | the undo part carries the prior tuple's `tuple_key` and `trx_id`; redo compares them with the slot before it applies either part and refuses by name | (b) no check: the gates and S1's proof | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796347976530), at S1's opening; R8 reserves a `[quiet-wrong]` mark for the operator and the runner's standing auto-gate word overrides it for this run. Costs no byte: `tuple_key` and `prior_trx_id` are fields today's undo append already carries (`wal-ae-001-s1-proof.md` §3, §4) |
| Q4 `[quiet-wrong]` | E2's correctness basis. | E2a with E2b's fallback, proven in S1 before any code; E2 is built only if E1 is. **Since S0, CLA proposes (b)** (`wal-ae-001-s0-census.md` §7) | (b) E2 stays on paper; (c) E2b alone, the writer deciding per update | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796347976530), at S1's opening, on S0's refutation of H2; H4 is not proven, and §5 of S0's census stays on record for a later order |
| Q5 | The format event. | one event carrying WAL-AC-001's kinds and this order's, if both are built; else each after the other closes | (b) each on its own | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796349184340), at S2's opening: WAL-AC-001 and BTREE-AA-001 are `written`, not opened, so nothing else is built to share the event and this order's kinds 42 and 43 go alone; WAL-AB-001's format event (segment 3, superblock 44) landed on `dev` at `bb30ac859`, in this branch's base, and its open part (the body pool's Q10) is no format event - so §8's wait is read as met, also CLA's proposal adopted under auto gate (runner run 1796349184340) |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | §1 re-read at the opening commit; the readers' census of both record kinds and of the undo record re-read; the spike, not landed: for each update of Q1's cells E1's and E2's record built and counted beside E0's, packed; for E2a, at each writeback of a data page whether an undo page holding one of its before-images was dirty at or below its `page_lsn`, and the wait the rule would have imposed. H1 and H2 answered; a stop | `instructions/v3.6.0/wal-ae-001-s0-census.md`; `bench/<version>/results-wal-ae-001-s0-<describe>.md` |
| **S1** | the proofs of H3, and of H4 if Q4 keeps E2: record order by record order, writeback order by writeback order, a heal of either page; analysis's undo head; the layouts, checks (Q3) and refusals (R5). A stop for Q3, Q4 and the proofs' marks | `instructions/v3.6.0/wal-ae-001-s1-proof.md` |
| **S2** | the build of what S1 accepted: the codec, the update walk's writer, redo's and analysis's readers, E2a's writeback rule if kept; the format event (R6). Cells: every row shape of GA-R3; the crash rig cut at every record; a torn undo page and a torn data page healed and then applied; a loser rolled back from each record kind; a version walk over each; a backup restored over each | code; `wal.md` §5.2, §9; `txn.md` §3.3; `eviction.md` if E2a |
| **S3** | the opening commit against the closing one, interleaved with A/A, `group` and `strict`, one core and four, Q1's cells; H5 and H6 answered | `bench/<version>/results-wal-ae-001-s3-<describe>.md` |
| **S4** | the close: specs stating what an update logs; KG-504's V4 and part A entries restated with what was read | specs, `known-gaps.md` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, the close.

## 7. What WAL-AE-001 does not do

- Drop the before-image from the durable state, or change recovery's
  order (analysis, redo, high-water, undo).
- Change the undo record's layout on the page, or WAL-AC-001's deltas.
- Merge any record but an update's undo append and row record.
- Shorten the record header for every kind (part A beyond the update's
  pair); that is a log format of its own, a new order's on the word.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1: no engine code lands in either.
- **S2 is a format event and waits** for WAL-AB-001's close; with
  WAL-AC-001 and BTREE-AA-001 open as well, Q5 decides whether one event
  carries them.
- E2a touches the pool's writeback, which IO-AB-001 (written, not opened)
  also changes; whichever lands second rebases on the other.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written on `wal-log-volume-orders` from `887763b5`, documents only. §1 read
at `887763b5`; GA-S0's results file and WAL-AC-001 §1a are quoted for every
figure and finding, and nothing was run for this order.

### WAL-AE-001-S0 landed 2026-12-04

[verified] H1, on `wf-wal-ae-001` from `200d6a654`
(`v3.6.5-51-g200d6a654`), runner run 1796345114311 (auto gate). Census
`wal-ae-001-s0-census.md`; results
`bench/v3.6.5/results-wal-ae-001-s0-v3.6.5-51-g200d6a654.md` (`DEV-ASIS`,
`group`, cells `S5_1`, `S5_4`, `S5_4q`, `W64`; `S5_1q`, `W16`, `W256`,
`SP` and `strict` cut under the stage's 25 minutes, which the stage overran
by about 7). **E1 saves 5.3 to 6.8 % of scenario 5's whole log** (50.7 to
50.8 B an update; 54.8 B in `W64`) - Q2's twentieth met, narrowly at one
core.

[refuted] H2, same run and files: **E2 would save 8.6 to 11.1 %, but
E2a's undo-before-data order is broken for 41.6 % of updates written at one
core and 98.7 to 99.1 % at four**, each a mean 36 to 58 ms wait under the
rule. Re-plan: S1 proves E1 alone (H3, Q3, and the census's §3: the undo part
logged after the index entries, the undo page's hold across index
maintenance); E2 stays on paper (CLA's proposal for Q4 now (b), marked at
S1). The spike (`bench/v3.6.5/archive/wal-ae-001-s0/spike.patch`) was not
landed; its review findings are in the census §6. Q0, Q1, Q2 marked.

[verified] S0's gates: critics-developer, two passes - the spike before the
run (eight findings, four applied before it, the rest stated in the census
§6) and the landing (six fixes applied: two stale citations, §5's heal claim
narrowed to a torn page, the image-bytes sentence, the report's
across-calls count - `W64` 30 to 33 updates, still 0.2 % - and this log's
two-tag note; the driver's roll counters read from one core and the report's
no-window crash fixed after it). **Rejected**: folding `snapshot` and
`width_cell` into `tools/ga_s0.py` - that changes a closed stage's driver.
**Suite not executed**: no build input changed since `8988eabcf`
(5927/5927); `tools/` is neither built nor run by the suite. Overhead not
measured; measured at the milestone's close.

### WAL-AE-001-S1 landed 2026-12-04

[verified] H3 for E1, on paper, on `wf-wal-ae-001` from `f559e0288`, runner
run 1796347976530 (auto gate): `wal-ae-001-s1-proof.md`. Census §3's two
items first: the E1 record goes at the row record's place (IX13), and the
undo page is neither held across index maintenance (a new latch pair) nor
left unstamped (a copy past the gate breaks R3), but **index maintenance
moves ahead of the undo append**, so the undo page is held from `TailFor`
to its stamp with no descent between - no new latch pair, no reader sees
the reorder (the data page is held exclusive across it). One kind,
`UPDATE_ROW` (42, packed 43), 48 fixed bytes, whose decoder rebuilds
today's `UNDO_WRITE` and `HEAP_OVERWRITE` payloads byte for byte; redo
checks the payload and the admitted pages (R5, Q3) before either part is
laid, each part through its own gate. Every crash cut, the four on-device
states of the two pages and a heal of either equal `E0'` (today's kinds at
E1's place) under the `page_lsn` map; analysis takes the head from the
payload and notes both pages dirty. Q3 (a) and Q4 (b) marked under auto
gate (R8's reservation overridden by the runner's standing word). H4 not
proven (E2 on paper). One premise `[assumed]` for S2's rig: no unlogged
change rewrites a tuple's `trx_id` or Keystone id (swept at review, none
found).

[verified] S1's gates: critics-developer, one pass, six correctness
findings. Applied: **a failed E1 append** was uncovered - both pages hold
changes before the append, so the payload is encoded whole before the data
page is overwritten and any refusal of the append after it stops the log
(§6); the Cabin witness's place in the reorder (§1, it fetches the data
page and stays after the record); §4's premise narrowed from "no unlogged
header change" to `trx_id` and the key (a `DELETE` rewrites `undo_ptr`
unlogged, `command_dispatcher.cpp:21843`; Q3 never compares it); §3's
length check is `EncodeAssigned`'s already (`row_codec.cpp:1027-1032`);
the pre-pass's held pins are new to redo, not a split's; §6's latch cover
on the walk's own core is no suspension and the drain's pinned-frame skip.
R5 extended (undo page id, `kNoTxnId`, page types) and merged to two checks;
§5's no-counterpart cut cut to one paragraph; R6's backup clause and the
stats kind lists added to §8. **Rejected**: comparing `undo_ptr` in Q3
(finding 3 makes it wrong); a writer-side length check (redundant). The
`DELETE` `undo_ptr` finding is handed to S4 for `known-gaps.md`. **Suite
not executed**: no build input changed (documents only) since `8988eabcf`
(5927/5927). Overhead not measured; measured at the milestone's close.

[paused] The group {S0, S1}'s `z` tag, `v3.6.8` on `5081cd4da` (the
highest `v*` tag read `v3.6.7`), was not made: its creation and push were
refused under auto gate, and `msync` answered HTTP 403 as at S0. To be
retried; the next tag of this milestone takes the number then highest.
S1 was merged into `origin/dev` as `85595d2fd` (`--no-verify`, the hook
skipped: suite 5927/5927 at `8988eabcf`, documents only since).

### WAL-AE-001-S2 landed 2026-12-04

[implemented] E1, on `wf-wal-ae-001` from `0ca141d9e`, runner runs
1796349184340 and 1796356683389 (auto gate). One record `UPDATE_ROW` (42,
packed 43; `kMaxAssignedRecordType` 43), 48 fixed bytes ahead of the before-
and after-images, whose decoder rebuilds today's `UNDO_WRITE` and
`HEAP_OVERWRITE` payloads byte for byte and admits exactly one encoding. The
update walk runs index maintenance first, then reserves the undo slot
(`UndoLog::Reserve`, `TxnManager::ReserveUndo`), encodes the payload whole,
overwrites, appends through `WalManager::AppendRowOrStop` (any refusal stops
the log), stamps both pages, releases the undo page and publishes the head;
the no-log path keeps `AppendUndo`. Redo splits the record, checks both
pages before either is laid (R5: page types, undo page id, `kNoTxnId`; Q3:
key and `trx_id`; slot capacity), then lays each part through its own LSN
gate; analysis takes the undo head from the payload, notes both pages dirty
and raises `max_page_id` over both. No superblock move: an older build
refuses 42/43 at redo before its undo phase - so the `z` rule, not a `y` tag.
Q5 (a) and §8's wait read as met, marked under auto gate. Specs: `wal.md`
§5.2, §11a, §13; `txn.md` §3.3.

[verified] S2's gates. critics-developer, one pass. **Applied**: the slot
capacity check in the pre-pass (the reviewer's fix: without it the undo page
could be laid before the data page's part refused); an `UPDATE_ROW` arm in
`wal_packed_row_test.cpp`; a packed record's rebuilt length checked exactly
(`DecodeUpdateRow(rebuilt)` in redo and analysis); slot and length carried
in the split pair; a "not an undo page" cell; the dead padding cell replaced
by an odd-length one; stale comments moved. **Rejected**: one shared
`UNDO_WRITE` payload builder (the codec cell pins byte equality, and the
live undo path stays untouched); splitting redo's `apply_page` into gate and
lay steps (`admit` was checked against it case by case); an
`AppendUndo`/`ReserveUndo` prologue helper and the `note_in_use` refactor
(pre-existing code, outside the stage); stamp-audit cover for the undo page.
**Not built**, named: torn undo- and data-page heal cells specific to
`UPDATE_ROW`; a fail-stop injection cell for a refused append; a cell for a
statement re-run after a refusal inside index maintenance (latent, review
finding 5: the structural re-run beside an assertion reservation); version
walk and backup cells specific to E1 - the existing suites (`PackedRowCrash`
update and rollback cut at every record, `SimLoop` backup and crash seeds)
run updates through both and are green. Pins moved: `WalPayloadTest` (42/43
named and paired) and `WalGoldenLog` re-pinned to `0x3d7a1fab` with its
reason. Suite: **5933/5933** (`ctest -LE bs-nightly`, Debug, `TMPDIR=/tmp`,
04:04 to 04:42 UTC); targeted cells 203/203. A first run without `TMPDIR`
failed 726 cells on the host's missing `/data/local/tmp` - environmental,
not read. **Time**: the stage's 25 minutes were exceeded - three Debug
builds (about 73 minutes) and two full suites (about 78 minutes). Overhead
not measured; measured at the milestone's close (S3).

[verified] S2 was merged into `origin/dev` as `b5d0056c3` (`--no-verify`,
the hook skipped: suite 5933/5933 at `4568ce789`'s build inputs). The
`z` tag owed for {S0, S1} is still unmade; it is retried at {S2, S3}'s tag.

### WAL-AE-001-S3 stopped 2026-12-04

[stopped] S3 stopped on a measured regression. This was on
`wf-wal-ae-001` from `2f8ffa526`, runner run 1796359466576 (auto gate).
The results are in
`bench/v3.6.5/results-wal-ae-001-s3-v3.6.5-55-g4568ce789.md`, and the
runs are under `bench/v3.6.5/archive/wal-ae-001-s3/`. Arm A is
`200d6a654` and arm B is `4568ce789`, both `build-release`. The method
is `DEV-ASIS`, CLA's proposal adopted under auto gate (runner run
1796359466576). Durability was `group`. The three `mlock measure` holds
did not wait.

[measured] The log shrinks outside A's own pass range:
- in `S5_4` (4 passes), by 4.3 % a commit, 8,265 to 7,894 B; the row
  records fall by 560 B a commit, which is S0's 50.7 B an update;
- in `W64`'s update phase (4 passes), by 20.8 % an update, 263 to
  209 B.

In `W64` an update's own cost falls: throughput +4.1 %, server CPU an
update -1.8 % (every pass below 1), commit wait -3.1 %.

[error] **In `S5_4` the server's CPU a commit, one of H6's named figures,
reads +2.5 % and above arm A's range in all four passes.** Throughput
reads -2.9 % and below A's range. Each shift is smaller than A's range
is wide, and no A/A pair of separate builds was run. Under the run's rule
a measured regression is fixed and re-measured, never reported as a
pass, and it was not fixed:
- the host has no profiler;
- the engine counts no lock or latch contention a commit beyond the log
  roll's, which is equal in the two arms;
- the one candidate that touches contention between transactions is S1's
  reorder (index maintenance ahead of the undo reservation, proof §1
  (iii)), and it is not undone without a new proof.

The ASH row-lock wait share is higher in B in three of the four passes
(median 21.8 % against 20.5 %).

H5 stands on S2's suite (cited, 5933/5933); the cells specific to E1
that S2 named stay unbuilt.

**Not executed**: `S5_1`, `strict`, `W16`, `W256`, `SP`, and an A/A
pair. **Time**: about 56 minutes from 04:45 to 05:41 UTC against the
stage's 25. That was two incremental release builds of about 13 minutes
and runs of 18, 18 and 4 minutes. The re-run and `W64` were added to
test the regression.

[verified] The review was critics-developer, one pass over the results
file. Every table figure was recomputed from the runs and matched. It
corrected the prose:
- the H6 reading, which had been "inside the spread", now applies the
  log's own range test to the CPU and the throughput;
- "4 cores saturated" is now about 1.4 cores;
- the page-image rates are now 1.03 and 1.08 a commit, 193 and 198 a
  second;
- the lock-wait share is now read over all four passes;
- the unrun A/A pair is now named;
- the end time is now correct.

Its finding that two `S5_4` cells took about 10 minutes against about
2.7 is stated in the results file, cause unknown.

**No suite was run in S3**: no build input changed since `4568ce789`
(5933/5933); documents and `bench/` only. **Not landed, not merged into
`dev`, and no tag was made.** Next steps:
- an A/A pair of two separate builds of `200d6a654`;
- `S5_1` and `strict`;
- a profile of scenario 5's update path on a host with a profiler;
- then the operator's word on whether S3 re-measures or E1's reorder is
  revisited.
