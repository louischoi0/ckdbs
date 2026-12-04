# WAL-AE-001-S0 - the census: an update's two records, their readers, and what E1 and E2 would have appended

Stage S0 of `workorder-wal-ae-001-update-as-one-record.md`, on
`wf-wal-ae-001` from `200d6a654` (`v3.6.5-51-g200d6a654`), runner run
1796345114311 (auto gate). Documents, a driver and a spike patch; **no engine
code lands**. Tags as the order's: `[source-read]` read at `200d6a654`,
`[measured]` with its results file, `[design]` CLA's, `[assumed]`
unverified.

The measurement is `bench/v3.6.5/results-wal-ae-001-s0-v3.6.5-51-g200d6a654.md`;
this file states what was read in the tree and what the figures answer.

## 1. The order's §1, re-read at `200d6a654` `[source-read]`

Every citation of the order's §1 (read at `887763b5`) stands at `200d6a654`,
each re-read there; all but two stand line for line. Between the two,
IO-AA-001's S1 and S2 moved engine code (11 files under `src/` and
`include/`, the disk seam and `command_dispatcher.cpp` among them), none of
it at a line §1 cites, but `command_dispatcher.cpp` gained one line at
`:813`, so the order's §0 `:17227` and `:17312` are `:17228` and `:17313`
here.

| §1 claim | at `200d6a654` |
|---|---|
| the undo append through `AppendUndo` | `src/server/command_dispatcher.cpp:17228` (`txn_->AppendUndo(*scope.txn, rec, id, image)`) |
| the row record through `WalManager::AppendRow` | `:17313`, `RecordType::kHeapOverwrite`, the payload `EncodeHeapWrite`'s |
| 32-byte header; 20 fixed bytes each | `include/kds/wal/record.hpp:342`; `include/kds/wal/payload.hpp:151` (`kHeapWriteFixedSize`), `:384` (`kUndoWriteFixedSize`) |
| the undo record's 28-byte tail header | `include/kds/txn/undo_page.hpp:367-371` (`kUndoRecordTailHeaderSize == 28`); the record 44 bytes (`:253`) |
| redo writes the undo record at its offset; lays the tuple | `ApplyUndoWrite` `src/wal/redo.cpp:206-223`; `ApplyHeapWrite` `:108-146`, each through its own page's LSN gate |
| analysis reads each undo append for its transaction's head | `src/wal/analysis.cpp:146-161`, packed or not (`AsRowRecord`) |
| a split's one record carries every page it wrote | `include/kds/storage/log_page_image.hpp:46-122` |
| writeback asks the log's durability alone | `src/storage/device_page_store.cpp:2329` (the run's gate); no rule orders an undo page's write against a data page's |

## 2. The writers of the two kinds `[source-read]`

- **`UNDO_WRITE`** (packed: `PACKED_UNDO_WRITE`, kind 41) has one writer,
  `UndoLog::LogUndoWrite` (`src/txn/undo_log.cpp:36-66`), behind every
  `AppendUndo`: an update's overwrite (`command_dispatcher.cpp:17228`), an
  insert's and a delete mark's records with no image (`:11681`, `:21823`,
  `src/txn/manager.cpp:259`), and a DDL's catalog undo (`:12244`).
- **`HEAP_OVERWRITE`** (packed: kind 39) has five writers: the update walk
  (`:17313`), the catalog's row write (`src/catalog/catalog.cpp:334`),
  `PURGE DROPPED COLUMNS` (`src/exec/clean_dropped.cpp:92`), a rollback's
  compensation (`src/txn/row_compensation.cpp:48`), and nothing else.
- **E1 merges one pair only**: the update walk's `AppendUndo` and its
  `HEAP_OVERWRITE`. The catalog's pair, the compensation and the purge stay
  E0's kinds (the order's §7: no other record is merged).

## 3. What sits between the two records today `[source-read]`

Between `AppendUndo` (`:17228`) and the row record (`:17313`), in log order:

1. the undo page's own records, before the undo append: a `PAGE_INIT` when
   the tail is full (`UndoLog::TailFor`, `undo_log.cpp:81-149`), and a page
   image when the undo page owes one (`device_page_store.cpp:2892-2910`);
2. **the index entries the update maintains** (`exec::MaintainIndexes`,
   `:17272`, logged under the transaction through `IndexWriteLogFor`): the
   row record is logged after them on purpose, so that redo never reaches a
   version no index entry names (`index.md` §12.1, the comment at `:17289`).

**Consequence for E1** `[design]`: one record for both parts is appended at
the row record's place, so the undo part is logged after the index entries,
not before them as today. Two things follow, both S1's:

- the undo page holds the undo record in memory from `UndoPageAppend`
  (`undo_log.cpp:171`) until the E1 record stamps it; today that window ends
  inside `UndoLog::Append`, while `tail` (the undo page's write hold) is
  still held. Under E1 either the undo page's hold is kept across index
  maintenance - a second page held exclusive across B-tree descents, a new
  latch order - or the undo page is left unstamped and unheld across it, which
  the writeback's gate does not cover (a copy then carries a record the log
  does not have). S1 must choose and prove one.
- analysis reads the undo head from the E1 record; a crash between the index
  entries and the E1 record leaves index entries logged for an update whose
  undo record is not, which recovery's undo phase must not need: today it
  never does, since the row record (the only thing an undo restores) follows
  both.

## 4. The readers `[source-read]`

**Of the log records** - the only readers E1 and E2 change:

| reader | reads | where |
|---|---|---|
| redo | `UNDO_WRITE` → the undo page at its offset; `HEAP_OVERWRITE` → the slot | `src/wal/redo.cpp:206-223`, `:108-146`, the dispatch `:367-373` |
| analysis | `UNDO_WRITE`'s page and offset → the transaction's undo head | `src/wal/analysis.cpp:146-161` |
| every row-record reader | the packed kinds rebuilt first | `AsRowRecord` (`payload.hpp`, GA-R6) |
| a backup's restore, PITR | mount recovery from the backup's start (`backup.md`) - redo and analysis above, no reader of its own | |
| tests | `tests/row_records.hpp`, `wal_packed_row_test.cpp`, `wal_payload_test.cpp`, `undo_log_test.cpp`, `insert_wal_test.cpp`, `keystone_id_test.cpp`, `wal_stream_test.cpp` | |

**Of the undo record on its page** - unchanged by either candidate, since
both rebuild the same page bytes (R3):

| reader | where |
|---|---|
| a version walk | `src/txn/visibility.cpp:20` (`undo.Read`) |
| the undecided-insert walk | `src/server/command_dispatcher.cpp:10575` |
| the online index build | `src/exec/index_ddl.cpp:379` (`undo.Walk`) |
| recovery's undo phase | `src/txn/recovery_undo.cpp:273` |
| a live rollback | its in-memory trail, not the page (`src/txn/manager.cpp:241`, `:524`) |

## 5. E2's heal case reduces to the writeback order `[source-read]`, a premise for S1

The order's E2 is unsafe "when the data page is healed from an image taken
after the record". In this tree a page owes an image at two moments only: its
fault-in (`device_page_store.cpp:883`, `owes_image = why == kFault`) and every
writeback copy (`:2281`); the image is logged at the first write fetch after
either, **before** that write changes the page (`:2892-2910`). So an image
logged after record R was taken after a fault-in or a copy after R, and a
fault-in after R needs the frame evicted - written - after R. A copy after
R need not be a write: the debt is set at the copy, not the clean (`:2278-2281`),
so a deferred or unwritten run leaves an image past R owed with the device
still before R. But a heal needs a torn page, and a tear is a device write;
an image past R can reach redo as a heal only behind a write of the data
page past R, so E2a's rule at the write covers the heal case as well.
`[hypothesis]`, for S1's proof (which must also show that redo lays an
image only to heal, or in log order after R), not adopted.

## 6. The spike `[design]`, and what was cut

The spike (`~/bench-runs/wal-ae-001/spike.patch` at its sha256 `99f5516adc590910...`,
copied beside the results file as
`bench/v3.6.5/archive/wal-ae-001-s0/spike.patch`; never landed) changes no record.

- **Bytes.** At the update's row record it takes the undo append's payload
  (carried in a `thread_local` from `LogUndoWrite`, paired by the tail's
  target page and slot) and the row record's, and counts each as
  `AppendRow` appends it (packed where shorter): **E0** the two records;
  **E1** one record, a 32-byte header naming the data page, the undo part
  and the row part with the shared fields once - the writer's `trx_id` (the
  header's), the row's `undo_ptr` (the undo part's page and offset),
  `target_page_id` and `target_slot` (the header's page, the row's slot) -
  and also `tail_len` (28 + `image_len`), which the order's list does not
  name; **E2** E1 without the before-image. E1 is counted in an 8-byte
  aligned field order (the image from offset 48 as today's undo payload has
  it) and, beside it, in an unaligned one (`e1n`, `e2n`): the packer works on
  8-byte words, so the order moves the packed size.
- **E2a's order.** At every write of a data page that holds an update since
  its last write - **a write is a copy whose clean ran** (the device write
  done; a deferred or unwritten run is never cleaned) - each such update is
  *held* if its undo page was written at or past the undo record, else
  *broken*; a broken one is resolved when its undo page is next written, and
  the time between is the wait E2a's rule would have imposed, **apart where
  the undo page went out in the same `WriteBack` call**, which E2a's rule
  would only reorder (ids sort the call's pages, and undo and heap pages
  share the free map). There is no `fdatasync` between two writes, so the
  order read holds for a process crash, not a power cut.
- **Review** (critics-developer, one pass on the spike before any run): eight
  findings. Applied before the run: the same-call reorder counted as broken
  (1); a copy counted as a write (2); E1's field order (3, both orders now
  counted); `tail_len` dropped beyond the order's list (4, stated above).
  Taken into the report: the running maximum and the two open levels read
  from the run's end, not as deltas (5). Stated, not fixed: a data page freed
  with an update owed stays owed (6); a copy can carry a `page_lsn` below a
  record already in the page (7), which errs toward *broken*; the spike's own
  cost - an allocation per undo append, four packs and a mutex per update -
  so no throughput or wait of this binary is set beside GA's (8).

**Cut under the stage's 25 minutes** (building counted): the first release
build of the host's tree took about 13 minutes (after two configure and compile failures of the host's toolchain, resolved by wf-gd's uncommitted host patch, never landed) and the spike's rebuild 3 min 1 s,
leaving one run of four cells - `S5_1`, `S5_4` (the bench's pool, 65,536
frames), `S5_4q` (a quarter, 16,384) and `W64` - at `group`. **Not run**:
`S5_1q`, `W16`, `W256`, `SP`, and every cell at `strict` (WAL-AE-001-Q1's
mark). The log's bytes do not depend on the durability; the E2a order and
its waits may, and S3 reads both.

## 7. What the figures answer `[measured]`

From `bench/v3.6.5/results-wal-ae-001-s0-v3.6.5-51-g200d6a654.md`:

| | `S5_1` | `S5_4` | `S5_4q` | `W64` update |
|---|---|---|---|---|
| E0 a pair (today's two records, packed) | 179.9 B | 180.9 B | 181.2 B | 158.8 B |
| E1 a pair | 129.1 B | 130.2 B | 130.5 B | 104.0 B |
| E2 a pair | 96.7 B | 98.3 B | 98.5 B | 80.0 B |
| **E1 saves of the whole log** | **5.3 %** | **6.8 %** | **6.8 %** | **20.8 %** |
| E2 saves of the whole log | 8.6 % | 11.0 % | 11.1 % | 29.9 % |
| **updates whose undo page was written after their data page, across writeback calls, of the updates written** | **41.6 %** | **98.7 %** | **99.1 %** | 0.2 % |
| E2a's wait from a data page's write to its undo page's, mean over every resolved wait (same-call ones included) | 36,451 µs | 58,182 µs | 55,464 µs | 319,609 µs |

- **H1 stands** `[verified]`: E1 takes 50.7 to 54.8 B out of every update
  (the order estimated about 48 B), 5.3 to 6.8 % of scenario 5's whole log -
  **Q2's bar for E1, a twentieth, is met** in every scenario 5 cell,
  narrowly at one core.
- **H2 is refuted** `[refuted]`: E2a's order is broken for 41.6 % of the
  updates at one core and 98.7 to 99.1 % at four - four to ten times the
  tenth H2 allows - and the rule would hold each such data page's write a
  mean 36 to 58 ms. E2b, falling back to E1 wherever the order does not
  hold, keeps E2's saving for at most 0.6 % of updates at four cores, and
  the writer cannot know at the update which those are. E2's bytes (8.6 to
  11.1 %) are therefore out of reach; at one core they are under Q2's tenth
  for E2 even with the order held.

**The plan this re-forms** (rule-workflow-mode.md: a plan is not left on a
disproved premise):

- **S1 opens for E1 alone**: the proof of H3, with §3's two findings - the
  undo part logged after the index entries, and the undo page's hold or
  stamp across index maintenance - as its first items, and Q3's check.
- **H4 is not proven, and E2 stays on paper**: CLA's proposal for Q4 moves
  from (a) to (b), to be marked at S1's opening. §5's heal reduction is
  recorded for any later order that takes E2 up, under a writeback order
  this one does not have.
- **S2 builds E1 only**; S3 measures it against the opening commit as the
  order states.
