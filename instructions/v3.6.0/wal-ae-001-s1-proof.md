# WAL-AE-001-S1 - the proof of H3: an update's undo append and row record as one record (E1), redone byte for byte as today's two

Stage S1 of `workorder-wal-ae-001-update-as-one-record.md`, on
`wf-wal-ae-001` from `f559e0288` (S0's landing, base `200d6a654`,
`v3.6.5-51-g200d6a654`), runner run 1796347976530 (auto gate). Documents
only; **no engine code lands, nothing is built or run**. Tags as the
order's: `[source-read]` read at `f559e0288` (engine code as at
`200d6a654`, which S0 did not change), `[design]` CLA's, unbuilt,
`[proof]` a step argued from what is cited, `[assumed]` unverified and
handed to S2 as a cell.

Scope, by S0's reading and the marks made at this stage's opening: **E1
alone** (Q4 (b): E2 stays on paper, H4 is not proven); **Q3 (a)**: redo
checks the slot against the undo part before it applies either part.
Inside this file `U` is the undo page the record is appended to, `D` the
data page (a heap data page or a clustered leaf) holding the row, `L` the
E1 record's LSN, and `E0'` the log the same execution would have written
under today's kinds with the pair adjacent at E1's place (§2).

## 1. Census §3 first: where the record goes, and how `U` is held `[design]`, `[proof]`

`[source-read]` Today the walk does, in this order
(`src/server/command_dispatcher.cpp`):

1. `AppendUndo` (`:17228`): `UndoLog::TailFor` takes `U` exclusive
   (`undo_log.cpp:81-149`, logging a `PAGE_INIT` or the owed image first),
   `UndoPageAppend` writes the record (`:171`), `LogUndoWrite` appends
   `UNDO_WRITE` and stamps `U` (`:36-66`), and `U`'s `PageRef` is released
   at `Append`'s return; `TransactionManager::AppendUndo` then advances the
   transaction's `last_undo_ptr_` (`src/txn/manager.cpp:730-736`);
2. `NoteOverwrite` (the live rollback's trail), and the overwrite of `D`
   (`:17240-17246`) - `D` held exclusive by the walk's write `PageRef`
   throughout, `page_again` a re-fetch of a page the walk already holds;
3. the Cabin witness, then `exec::MaintainIndexes` (`:17261-17279`), which
   logs each index entry (`INDEX_INSERT` or one `BTREE_SPLIT`) as it is
   made;
4. `HEAP_OVERWRITE` appended and `D` stamped (`:17299-17316`).

IX13 (`index.md` §12.1) puts every index entry before the row record it
points at. An E1 record carries the row part, so it is appended at step 4's
place, **after** the index entries. Three ways to hold `U` from step 1's
`UndoPageAppend` to that append were weighed:

| | how `U` stands across step 3 | verdict |
|---|---|---|
| (i) | `U` kept exclusive across `MaintainIndexes` | **rejected**: a new latch pair (`U` before every index page a descent or split takes), and every version walk on another core that reads `U` (`visibility.cpp:20`) and every writeback copy of `U` (shared latch, `device_page_store.cpp:2248-2250`) waits out a B-tree descent |
| (ii) | `U` released unstamped | **rejected**: a copy taken in the window carries the record with `page_lsn` below `L`; the WAL gate (`:2329`) passes it, so `U` on the device holds a record the log may never hold. Recovery then rebuilds a `U` whose bytes past the last logged record are not `E0'`'s - R3 broken for a crash in the window |
| (iii) | **index maintenance moved ahead of the undo append**: `MaintainIndexes`, then steps 1 and 2, the E1 record and both stamps, then the Cabin witness; `U` held exclusive from `TailFor` to `U`'s stamp | **chosen** |

`[proof]` (iii) adds no latch pair and lengthens no hold over any device
read or descent:

- `D` is held exclusive by the walk from its claim to the statement's step
  past this row, as today. The order of acquisition stays `D` then index
  pages (step 3, today's pair) and `D` then `U` (step 1, today's pair);
  `U` and an index page are never held together, as today.
- Between `TailFor` and `U`'s stamp the walk runs `UndoPageAppend`,
  `NoteOverwrite`, `D`'s overwrite (a page it holds), the E1 encode, one
  `AppendRow` and two `StampPageLsn` calls - no descent, no page fetch that
  can wait, no `co_await`. Today `U` is held across one `AppendRow` too
  (`LogUndoWrite`), so the one wait `U`'s hold can meet - the log's append
  - is today's.
- **No reader sees the reordering**: every party that can observe an index
  entry and the row together reaches the row through `D`, which the walk
  holds exclusive across steps 3 to 4 in either order. There is no
  index-only scan (`CLAUDE.md`, the Secondary indexes row), and the online
  build's catch-up reads rows through `D` and versions through `U`
  (`src/exec/index_ddl.cpp:379`), both behind the walk's holds.
  `MaintainIndexes` reads neither `D` nor the overwrite: it encodes keys
  from `row` and copies covered cells from `encoded` (the buffer, not the
  page; `src/exec/index_maintain.cpp:188-198`), and fetches only index
  pages and the anchor.

**What the reordering changes, for S2 to carry as cells** `[assumed]`:

- a refusal inside `MaintainIndexes` now leaves `D` untouched and no undo
  record appended (today it leaves both done and the trail to compensate);
  the entries made before the refusal stay, as dangling entries, which
  IX1 drops on sight and which today's refusal leaves too. Whether a
  statement re-run after such a refusal (`PoolRerunDue`,
  `StructuralRerunDue`, `command_dispatcher.cpp:1284-1288`) meets its own
  earlier entry, and appends a second, must be read at S2 and pinned by a
  cell;
- `NoteOverwrite` stays before `D`'s overwrite and the Cabin witness after
  it; neither is logged. The witness goes past both stamps, outside `U`'s
  hold: it fetches `D` for its epoch (`command_dispatcher.cpp:14427`) and
  appends to the instance's one Cabin store, neither of which may sit
  inside the window below. A refusal in `MaintainIndexes` now leaves no
  witness either.

**The undo head is published after the record** `[design]`: `AppendUndo`
splits into a reserve (`TailFor` and `UndoPageAppend`, returning the
pointer and the held `U`) and a publish (`last_undo_ptr_ = ptr`) called
only after the E1 record is appended. Today's rule - the head advances only
past a record the log has (`manager.cpp:733-736`) - is kept exactly. The
checkpoint's begin record reads `last_undo_ptr_` on the transaction's own
core between tasks (`TransactionManager::Snapshot`, `manager.cpp:694-718`;
`Checkpointer`, `src/wal/checkpointer.cpp:274`), and the walk does not
suspend between reserve and publish, so no begin record names a head whose
E1 record is not appended before it.

## 2. What is compared `[proof]`

For an execution under E1, `E0'` is the log with each E1 record at `L`
replaced by its `UNDO_WRITE` at `L_u` and its `HEAP_OVERWRITE` at `L_h`,
`L_u < L_h`, adjacent, at `L`'s place; every other record is the same
record in the same order. `E0'` is a log today's writer can emit: (iii)
moves the index entries before the undo append, and today's redo,
analysis and undo read no order between records of different pages but the
per-page LSN order and IX13, both kept. **H3 is proven against `E0'`**;
`E0'`'s recovery is today's, so it is correct by today's argument.

**Byte for byte** means every byte of `U` and `D` but `page_lsn`, and
`page_lsn` under the map `L_u -> L`, `L_h -> L` (identity elsewhere): an E1
record stamps both pages with its one LSN, as a split's record stamps every
page it names (`wal.md` §10). A page's checksum is computed at writeback
over the copy (`device_page_store.cpp:2296-2298`) and is not compared; it
follows from the bytes. Analysis's output - the transaction table, each
undo head, the dirty page table and `max_page_id` - is compared under the
same map.

**A crash cut** is a durable log prefix. Every cut of the E1 log maps to a
cut of `E0'` at the same place; the cut of `E0'` between `L_u` and `L_h`
has no E1 counterpart (§5 reads what it was for).

## 3. The record, and the layout `[design]`

One new kind, **`UPDATE_ROW` (42)**, packed as GA packs (`PACKED_UPDATE_ROW`
(43), the one encoding chosen per record where shorter, GA-R5's "exactly one
encoding"). The header names `D` (`page_id`) and the writer's transaction
(`txn_id`). The payload:

| field | width | is today's |
|---|---|---|
| `undo_page_id` | 4 | `UNDO_WRITE`'s header `page_id` |
| `undo_offset` | 2 | `UndoWritePayload::offset` |
| `slot` | 2 | `HeapWritePayload::slot` (and the tail's `target_slot`) |
| `tuple_len` | 2 | `HeapWritePayload::tuple_len`; the image's length too (below) |
| `undo_type`, `undo_flags`, `undo_reserved` | 1 + 1 + 2 | the tail's `type`, `flags`, `reserved` |
| `prior_trx_id` | 8 | `UndoWritePayload::prior_trx_id` |
| `prior_undo_ptr` | 8 | `UndoWritePayload::prior_undo_ptr` |
| `txn_prev_undo_ptr` | 8 | the tail's |
| `tuple_key` | 8 | the tail's |
| before-image | `tuple_len` | the tail's image |
| new tuple | `tuple_len` | `HEAP_OVERWRITE`'s tuple |

Fixed part 46 bytes, padded to 48 so the image starts 8-aligned (S0's
`e1` count used that alignment; `e1n` beside it). **Dropped as shared**,
each rebuilt by the decoder into exactly the bytes today's record carried:

- `UNDO_WRITE.trx_id` and `HEAP_OVERWRITE.trx_id` = the header's `txn_id`
  (`[source-read]`: `new_trx_id = scope.txn->id()`, `:17230`, and the row
  record is appended only with a transaction, `:17299`);
- `HEAP_OVERWRITE.undo_ptr` = `EncodeUndoPtr(undo_page_id, undo_offset)`
  (`:17231`, `new_undo_ptr = ptr.value()`);
- the tail's `target_page_id` = the header's `page_id`, `target_slot` =
  `slot` (`:17224-17225`);
- the tail's `image_len` and `UndoWritePayload::tail_len` = `tuple_len` and
  `28 + tuple_len`: the before-image is `payload_copy`, the version the
  walk read from the same slot, and a row's size is a schema constant
  (invariant 13), so the two lengths are one. `[source-read]` The writer
  already guarantees it: `EncodeAssigned` refuses a `payload_copy` that is
  not `layout.row_size` as `Corruption` and builds `encoded` as a copy of
  it (`src/exec/row_codec.cpp:1027-1032`), before any undo record or log
  append. No new writer check is owed; a debug assert at the encode is
  enough.

`undo_type` stays a field, not implied, so that the decoder rebuilds the
tail through `EncodeUndoRecordTail` unchanged and refuses any type but
`kOverwrite` (R5 below).

**The decoder** rebuilds two `DecodedRecord`s - an `UNDO_WRITE` naming `U`
and a `HEAP_OVERWRITE` naming `D`, each with the header's LSN - and every
reader past it is today's applier (`ApplyUndoWrite`, `ApplyHeapWrite`,
`src/wal/redo.cpp:206-223`, `:108-146`) on exactly the payload today's
writer would have handed it. `[proof]` By construction the two rebuilt
payloads equal `E0'`'s byte for byte: every field of each is either
carried or rebuilt from a carried one by the equalities above, which hold
at the writer by the cited lines. S2 pins it: a codec cell encodes today's
pair, merges, decodes, and compares the payloads byte for byte.

## 4. Redo `[proof]`

**R2's form.** Whole or not at all is the record's CRC's (the scan ends the
log before a torn record, as for a split, `redo.cpp:572-576`). The visitor
decodes (unpacks) the payload whole into a buffer of the pass, rebuilds the
two `DecodedRecord`s, and runs `apply_page` once for `U` and once for `D`,
in that order, each through its own load, poison and `page_lsn` gates
(`redo.cpp:398-513`), as a split runs it once per page.

**R5's refusals, before either page is laid.** A refusal after `U` was laid
would leave `U` changed; so the checks run first, on the pages the gates
admit, and only then do the two appliers run:

1. **the payload**, read with no page loaded, whatever the gates: not
   exactly one encoding (packed or not); a length not `48 + 2 * tuple_len`;
   `undo_type` not `kOverwrite`; a header `txn_id` of `kNoTxnId`; an
   `undo_page_id` that is `0`, `0xFFFFFFFF` or the header's `page_id`; or
   a record `UndoPageWriteAt`'s payload-only checks refuse
   (`src/txn/undo_page.cpp:264-275`: `CheckRecord`, an offset inside the
   header, a record past the page). `Corruption`, naming the kind and the
   LSN;
2. **the pages the gates admit**: `U` not an undo page, or `D` neither a
   heap data page nor a B+ tree leaf (a check today's appliers do not
   make); and **Q3 (a)'s check** on `D`: the tuple read at `slot` carries
   Keystone id `tuple_key` and header `trx_id == prior_trx_id`. The read
   refuses a free, dead or out-of-range slot as well (`ApplyHeapWrite`'s
   free check, `redo.cpp:122-128`; `heap_page.cpp:488-495`, `:505-508`),
   including `slot == nr_slots`, today's append arm (`:512-516`), which
   E1 refuses where `E0'` would apply it. `Corruption` naming the slot, the
   key found and the key expected.

`apply_page` is today's lambda; the checks above are a pre-pass reading the
two pages through the same gates (a `D` not admitted - poisoned, absent
with no creating record, or at or past `L` - is not read). The pre-pass
holds both pages' pins across the pair. This is new to redo: a split
holds no page across its pages, it decodes every image before the first
is laid (`redo.cpp:571-590`), so its refusals are the payload's alone;
E1's item 2 reads a page.

**Why Q3's check never refuses a record today's redo would apply**:
`[proof]` when `D` is admitted, `page_lsn(D) < L`, and `D` holds exactly
the state after every record of `D` below `L` in log order: the device
copy of `D` is whole at some `page_lsn = P` and holds every change of a
record at or below `P` and none above (copies under the page latch,
`device_page_store.cpp:2126-2139`; every change of `D` is stamped under the
hold that made it), or `D` was healed by an image at `L_i < L` (§6);
redo then lays every record of `D` in `(P, L)` in order. At the writer,
under `D`'s exclusive hold, the slot held `payload_copy` with `trx_id` and
Keystone `id` when the walk read it, and nothing wrote the slot before the
overwrite (`:17212-17218`, no `co_await`); every change of `D` after the
read and before `L` is a change of another slot or none. So the state redo
reaches at `L` holds at `slot` the tuple of key `tuple_key` (`id`, `:17228`)
and `trx_id == prior_trx_id` (`rec.prior_trx_id = trx_id`, `:17222`).
`[assumed]` the premise that **no unlogged change rewrites a tuple's
`trx_id` or Keystone id** on a heap data page or a leaf. Swept at review
(`[source-read]`, `f559e0288`): the `trx_id` writers are
`OverwriteTuple`, `DeleteMark`, `ClearDeleteMark` and `WriteNewTuple`
(`heap_page.cpp:284`, `:311`, `:337`, `:394`), and every live caller
logs a record whose redo sets `trx_id`, or rebuilds a leaf logged as an
image, or takes back under the hold a placement no record describes
(`command_dispatcher.cpp:11566-11580`). **The premise is not "no
unlogged header change"**: a `DELETE` rewrites `undo_ptr`
(`command_dispatcher.cpp:21843`), and its `HEAP_DELETE_MARK` redo sets
`trx_id` alone (`redo.cpp:148-159`), so Q3's check must never compare
`undo_ptr`. S2's crash rig, cut at every record over every row shape, is
the premise's cell, and a counterexample makes the check refuse a mount
loudly, never pass a wrong one.

**Byte for byte, record by record** `[proof]`. For each of `U` and `D` the
gate is a function of that page's `page_lsn` alone, and `E0'` presents to
`U` the record `UNDO_WRITE@L_u` and to `D` the record `HEAP_OVERWRITE@L_h`,
where E1 presents the rebuilt records of §3 at `L`. Since no record of `U`
or `D` lies strictly between `L_u` and `L_h` in `E0'`, nor at `L` in E1
besides the pair, the page_lsn comparisons agree under the map:
`page_lsn(U) >= L_u` iff `page_lsn(U) >= L` for every `page_lsn` that is a
mapped value of `U`'s records, and likewise for `D`. Each applier is
deterministic in (page bytes, payload), and the payloads are equal (§3), so
each page leaves the record with the same bytes, `page_lsn` mapped.
Induction over the log gives every page.

## 5. Every record order, and every crash cut `[proof]`

The writer appends, in log order, for one update: (a) the var-heap's
records and the spill's `kVarHeapAppend` undo records (`SpillLogFor`,
unchanged, before any of the below); (b) the index entries; (c) `U`'s
`PAGE_INIT` or image, if `TailFor` owes one; (d) the E1 record. Today's
order is (a), (c), `UNDO_WRITE`, (b), `HEAP_OVERWRITE`; `E0'`'s is (a),
(b), (c), `UNDO_WRITE`, `HEAP_OVERWRITE`. The cuts:

| cut after | E1 recovery | `E0'` recovery at the same cut | equal |
|---|---|---|---|
| (a) | spill undo records in the loser's chain; `D` prior; undo releases the spill | the same | yes, by §4 |
| (b) | entries for a version no row record wrote: dangling, dropped by IX1; the loser's head is (a)'s; `D` prior | the same (`E0'` has no `UNDO_WRITE` yet) | yes |
| (c) | `U` re-formatted or imaged, no record at the offset | the same | yes |
| (d) | both parts redone per gate; head = `(undo_page_id, undo_offset)`; a loser compensates from the record | the same at `L_h` | yes, by §4 and §7 |
| - | (no cut) | between `L_u` and `L_h`: the undo record logged, the row not; the loser's undo writes the prior image the slot already holds, logs a compensation record | no E1 cut |

The last row is a state E1 never makes durable, so H3, which compares cuts
of both logs, has nothing to compare there; its recovery reaches row (c)'s
`D`, with a dead record on `U` that no version names. Today's own order
differs from `E0'`'s only in where (b) falls; each of its cuts recovers `D`
to the prior tuple, and none needs an index entry undone.

## 6. Every writeback order of the two pages, and a heal of either `[proof]`

**Copies are whole and stamped.** A writeback copy takes the page's latch
shared (`device_page_store.cpp:2248-2250`). Under (iii), `U` is held
exclusive from `TailFor` to its stamp at `L` and `D` from the walk's claim
past its stamp at `L`, so every copy of either holds the page before the
change with `page_lsn < L`, or after it with `page_lsn >= L`. The latch
covers another core only: a share is admitted under this core's own
exclusive hold (`page_latch.hpp`'s rules), and at one core the latch is
not armed at all. On the walk's own core the cover is that nothing in the
window suspends, and the one writeback the window can reach, an inline
drain from a fetch, skips pinned frames (`HeldFrames::kSkipPinned`,
`device_page_store.cpp:984`, `:2183`); `U` and `D` are pinned. The WAL gate
writes a copy with `page_lsn >= L` only once the log is durable past `L`
(`:2329`). So on the device after a crash each page is, independently,
*before* or *after*, and *after* implies E1 durable.

| log | `U` on device | `D` on device | E1 redo | `E0'` redo |
|---|---|---|---|---|
| E1 not durable | before | before | nothing | nothing (neither record durable, as the gate implies) |
| durable | before | before | both parts | both records |
| durable | after | before | `D`'s part; `U` skipped by its gate | `HEAP_OVERWRITE` only |
| durable | before | after | `U`'s part; `D` skipped, Q3 not run | `UNDO_WRITE` only |
| durable | after | after | nothing | nothing |

Each row ends with both pages *after*, equal under the map by §4. The third
and fourth rows are the two writeback orders; neither needs the other page's
state, because each part's applier reads its own page alone - the property
E2 lacks (S0's census §5 and the order's §2) and E1 keeps.

**A torn `U`.** `U` fails its checksum at load: `apply_page` poisons it and
skips `U`'s part (`redo.cpp:433-440`); `D`'s part runs on its own gate.
`U`'s heal is its next whole-page record in range - an image logged at a
write fetch after a copy, or a `PAGE_INIT` - and every record of `U` after
it is laid on it. Under (iii) `U`'s owed image is logged inside `TailFor`,
under the hold, **before** `UndoPageAppend` (`device_page_store.cpp:2867-2919`),
so an image of `U` lies either below `L` (taken before this change; E1's part
is laid on it after the heal) or above it (taken after; it holds the change,
and E1's part was skipped as poisoned). Both are today's readings of
`UNDO_WRITE@L_u`, since no record of `U` lies between `L_u` and `L` in the
map. A `U` no record heals refuses the mount at the pass's end
(`:634-639`), as today.

**A torn `D`.** The same, with `D`'s image owed at the walk's claim (its
first write fetch after a copy), below every record of this update.
Q3's check runs only on an admitted, unpoisoned `D`, so a torn `D` is never
read for it; after a heal below `L` the check reads the state §4 states.

**Pre-pass and poison together**: a page poisoned or not admitted is not
read by the pre-pass, so R5's checks never read a torn page, and a refusal
of one part's check refuses the record before the other part is laid.

**A failed E1 append** (review finding 1) `[design]`, `[proof]`. The
before/after split above assumes the append succeeds. Under (iii) both `U`
and `D` hold their changes before the append, so a refused append leaves
two mutations no record describes, where today a refused `HEAP_OVERWRITE`
leaves one, backed by a durable `UNDO_WRITE` (`include/kds/wal/stream.hpp:142-148`:
"the next mount's undo retires the placement from its durable undo
record" - under E1 there is none). The writer therefore keeps two rules:

1. **Everything that can refuse runs before `D` is overwritten**: the E1
   payload is encoded whole (packed or not) into its buffer after
   `UndoPageAppend` returns the pointer and before `OverwriteTuple`. A
   refusal there leaves an unpublished record on `U` and `D` untouched -
   today's `LogUndoWrite` failure exactly (`undo_log.cpp:57-65`; the head
   is not advanced, `manager.cpp:733-736`).
2. **A refusal of the append itself, after `D`'s overwrite, stops the log**,
   whatever refused it - the rule `WalManager` already keeps for a full ring
   ("a refused record after a mutation is the case fail-stop exists for,
   whatever refused it", `src/wal/manager.cpp:555-559`), extended to every
   status of this append. After a stop no page is written back
   (`device_page_store.cpp:2046-2053`), so neither change reaches the
   device, and the next mount recovers the durable prefix: the cut after
   (c) of §5.

With both, every path out of the writer is either the record appended (the
table above) or a cut of §5.

## 7. Analysis's undo head `[proof]`

Analysis reads an E1 record (packed or not) as it reads `UNDO_WRITE`
(`src/wal/analysis.cpp:146-161`): the transaction's head becomes
`(undo_page_id << shift) | undo_offset` - **from the payload, not the
header**, which names `D`. It notes **both pages dirty** at `L`, `U` and
`D`, and raises `max_page_id` over both, as for a split's pages
(`analysis.cpp:120-133`). `E0'`'s analysis sets the head at `L_u` to the
same pointer and notes `U` at `L_u` and `D` at `L_h`: the same table under
the map. Its outcome and the checkpoint's seed (§1, the head published
after the record) are unchanged. A record that does not decode ends the
mount by name, as GA-R6 states for the packed kinds.

**Recovery's undo phase, a version walk, the online build, a backup's
restore**: each reads the undo record from `U`'s bytes (S0's census §4,
second table) or is mount recovery itself (`backup.md`); `U`'s bytes are
`E0'`'s by §4 and §6, so each reads today's before-image (H5's part that a
proof can give; S2's rig reads the rest).

## 8. R6 and what S2 inherits `[design]`

- **The format event**: kinds 42 and 43; this build reads every E0 kind,
  and the four other writers (§2 of S0's census: the catalog's pair, the
  compensation, `PURGE DROPPED COLUMNS`, a DDL's catalog undo) stay E0's.
  An older build meets 42 at analysis first: it must refuse by name there
  or reach redo's unknown-kind refusal (`redo.cpp:604-613`) before any use
  of analysis's undo heads; S2 reads which, and pins it. A backup or PITR
  whose range holds kind 42 or 43 restores only on this build or later
  (R6), since restore is mount recovery. The `sys` statistics' row and
  packed-row kind lists (`command_dispatcher.cpp:2996-3001`) take the two
  kinds. S2 waits for WAL-AB-001's close and Q5 (the order's §8).
- **Cells**, besides the order's S2 list: the codec's merge-and-split
  round trip (§3); the refusal of each R5 item with no page changed; Q3's
  check refusing a record laid over a slot whose key or `trx_id` differs;
  the reorder's refusal-in-maintenance and re-run (§1); a crash at each cut
  of §5 against an `E0'` run of the same seed, compared page by page under
  the map; the two one-page-after rows of §6 forced through the store's
  copy hooks; a torn `U` and a torn `D`, each healed below and above `L`.
- **Found at review, outside this order**: a `DELETE` rewrites a tuple's
  `undo_ptr` that its `HEAP_DELETE_MARK`'s redo does not (§4); no effect
  was found. It is not filed at this stage: a `known-gaps.md` number is
  taken from the coverage register on `dev` (rule of that file), and S4,
  the close, files it with the order's other `known-gaps.md` restatements.
- **Not proven here**: H4 (E2, Q4 (b)); H5 beyond §7's reading; the
  premise `[assumed]` in §4.

## 9. What H3's proof rests on

H3 holds for E1 under (iii), Q3 (a), R5's pre-pass and §6's two rules
for a failed append, given: the walk's
exclusive hold of `D` across steps 3 to 4 and no suspension between `U`'s
reserve and its stamp (`[source-read]`, the walk's own comments at
`:17212-17218` and `WriteWalk::Claim`); copies of a page under its latch;
the WAL gate on the copy's `page_lsn`; the redo's per-page gates; and §4's
`[assumed]` premise. If S2 finds any of these does not hold in the code it
builds on, the proof is re-opened before the code lands.
