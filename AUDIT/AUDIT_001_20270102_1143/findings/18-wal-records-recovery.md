# 18-wal-records-recovery

Every claim is `[source-read]` at `08b0c1efe` (`v3.7.12`) in worktree
`audit-whole-engine`. Nothing was built, run or reproduced; no figure here
is measured.

## Coverage

**Read in full** (the whole slice, 26 files): `include/kds/wal/`
{analysis, byte_code, commit_span_log, durability, high_water,
log_anchor_update, log_page_init, log_scanner, payload, record, recovery,
redo, seal_age, stamp_audit, writer}`.hpp` and `src/wal/` {analysis,
byte_code, commit_span_log, high_water, log_scanner, payload, record,
recovery, redo, stamp_audit, writer}`.cpp`; `docs/spec/wal.md`.

**Read beside it, to close a chain**: `src/server/mount_recovery.cpp` and
`src/txn/recovery_undo.cpp` whole; parts of `src/wal/stream.cpp`,
`src/wal/manager.cpp`, `src/wal/checkpointer.cpp`, `src/txn/manager.cpp`,
`src/txn/row_compensation.cpp`, `src/server/expeditor.cpp`,
`src/server/standby_replay.cpp`, `src/server/restore.cpp`,
`src/storage/device_page_store.cpp`, `src/storage/heap/heap_page.cpp`,
`src/storage/btree/btree.cpp`, `tests/recovery_undo_test.cpp`,
`tests/packed_row_crash_test.cpp`, `sim/loop.cpp`, `sim/instance.cpp`.

**Not read in full**: `docs/spec/page.md` (only §2 to §2b); the page-level
primitives redo calls (`heap_page`, `varheap`, `undo_page`), which are other
slices'. `src/txn/recovery_undo.cpp` is slice 19's file: 18-1 may appear there too.

## Findings

### 18-1. A crash between a rollback's `SLOT_RETIRE` and its `TXN_ABORT` leaves a volume that never mounts, when the transaction had updated or deleted a row it inserted

Lens: risk (a refused mount)
Severity: high
Confidence: high for the mechanism; medium that it is the cause of the open bug named below
Where: `src/txn/recovery_undo.cpp:153` (heap: only `kInsert` may find no row), `:160-171` (else `Corruption`), `:245-256` (leaf: only `kInsert` and `kInsertOver` may find no row, else `Corruption`); `src/txn/manager.cpp:641-642` and `:688` (live compensations in reverse, each appended by itself, `TXN_ABORT` after the last); `src/txn/row_compensation.cpp:24-36` and `src/storage/heap/heap_page.cpp:368-383` (the insert's compensation retires the slot); `include/kds/txn/recovery_undo.hpp:65-77` (the contract it breaks)
Scenario:
1. `BEGIN; INSERT t (id 7); UPDATE t SET ... WHERE id = 7; ROLLBACK`. The undo chain, newest first, is `kOverwrite(7)` then `kInsert(7)`.
2. The live rollback logs the overwrite, then `SLOT_RETIRE`, then `TXN_ABORT`: three separate appends. Another core's commit, or the drain, makes the log durable between the last two. Every further row the transaction wrote before row 7 adds its compensations to that window.
3. Power is lost. Redo replays the durable prefix, so the slot is dead. Analysis finds no end record and calls the transaction a loser.
4. Undo walks the chain from its head. `kOverwrite(7)` comes first and finds no row: on a heap `here` is empty, on a leaf `SearchLeaf` skips the dead slot. Both answer `Corruption`, and the mount is refused.
5. Each later mount replays the same prefix and refuses again. A crash inside the mount's own undo pass reaches the same state, since it logs the same compensations.

`kDeleteMark` over the transaction's own insert behaves the same. `recovery_undo.hpp` states that every compensation is "a no-op on re-application". That holds for each record alone, not for a chain whose older record removes the row a newer one names.
Checked:
- An insert-over (`kInsertOver`) is not affected: its compensation keeps the slot.
- `RecoveryUndoTest.RunningTwiceIsAByteForByteNoOp` (`tests/recovery_undo_test.cpp:249`) overwrites row 42 and inserts row 43, two different rows. `ARollbackCutAtEveryRecordMountsWithTheRowsAsTheyWere` (`tests/packed_row_crash_test.cpp:192`) cuts at every record, but updates rows 5 and 9 and inserts 7. Neither holds this shape.
- **Open bug `docs/inflight/bugs/mount-undo-finds-no-leaf-for-a-row-after-io-faults.md`** lists its cause as "Not known" and has the same two messages (heap and btree). Its two reduced cases share the shape "inserts a row, then updates that row, then `ROLLBACK`". By elimination the row was there when the `UPDATE` was logged, and only its own rollback could retire it. How the retire became durable in those seeds was not traced.
Proposal: when `kOverwrite` or `kDeleteMark` finds no row, walk the rest of the same chain for an older `kInsert` of the same key (on a heap also the same page and slot); if there is one, count the record already done, else refuse as today. Add the insert-then-update and insert-then-delete shapes to the cut-at-every-record cell, on a heap and a btree. Basis: a retired slot is the end state of that chain. Trade-off: an extra chain walk on the path that refuses today. On a leaf the key alone does not name the relation, so the two records' pages should also agree on `owner_oid`, or a real mismatch could pass as done.

### 18-2. Damage in an earlier log segment is read as a torn tail at mount, so committed transactions after it are dropped and rolled back in silence

Lens: quiet-wrong
Severity: high (needs media damage, not only a crash)
Confidence: high
Where: `src/wal/log_scanner.cpp:176-199` (an unsealed segment ends the scan whether or not later segments exist); `src/wal/analysis.cpp:245-259` (the only refusal: the end is below the anchor's durable point); `src/wal/stream.cpp:82` (`WalStream::Open` scans the last segment only); `src/server/mount_recovery.cpp:53,70,74` (`scan_end` and the stream's append point are both recorded and never compared)
Scenario:
1. The anchor's redo start is in segment k. Commits are acknowledged through segment k+2.
2. One record of segment k, above `anchor.durable_lsn`, is damaged on the device (a bit flip, a lost sector).
3. At the next mount `WalStream::Open` resumes at the true end, in k+2. Analysis stops in segment k.
4. Every transaction whose `TXN_COMMIT` lies past the damage is a loser or unseen. Its changes are undone or never redone, and the completion checkpoint then moves the anchor past the lost range.
5. The instance serves. The only trace is `recovery_torn_tail=1`, which a pooled body also gives for a log that lost nothing (`src/wal/record.cpp:229-232`). If the damaged sector reads as zeroes at a record's start, even that stays 0 (`record.cpp:242-244`).

This state cannot be a crash's tail. `wal.md` §4.1 ("A roll's order is durable") and `WalStream::StartSegment` (`stream.cpp:165-181`) sync a segment's records and seal before the next segment exists.
Checked:
- Every use of `end_lsn`, `scan_end`, `stopped_early` and `appended_lsn` in `src` and `include`: no comparison at mount.
- Two sibling readers do refuse it: `StandbyReplay` (`src/server/standby_replay.cpp:120-127`) and restore to a target (`src/server/restore.cpp:750-762`, whose comment names this hazard).
- `known-gaps.md`, `bugs/`, `docs/pending/`, `wal.md`: no entry. KG-513 is another case (a torn record that is accepted).
- The legitimate unsealed middle segment, under 32 bytes left, is handled apart (`sealed_by_exhaustion`, `log_scanner.cpp:189-192`).
Proposal: in `ScanLog`, answer `Corruption` naming the segment and LSN when a segment that is neither sealed nor sealed by exhaustion has `segment_no + 1 < end_segment`. One test then covers mount, restore and standby. Trade-off: a volume with such damage is refused instead of opened short, so the operator needs a stated way out (restore, or an explicit override).

### 18-3. A restore to a time accepts an archived segment whose damage reads as zeroes, and restores to an earlier mark as if it were the last one

Lens: quiet-wrong
Severity: medium (needs damage of one form in an archive file)
Confidence: high for the code path; the restored point is reported, so an operator who reads it can see it
Where: `src/server/restore.cpp:756` (the guard tests `stopped_early` only); `src/wal/record.cpp:242-244` (an all-zero header ends a scan with `stopped_early` false); `src/server/restore.cpp:713-726` (archived segments are copied with no check of their contents)
Scenario: an archived segment in the middle of the range has a zeroed run starting at a record boundary (a hole left by a partial copy, a lost block). The scan ends there with `stopped_early == false` and `sealed == false`. The guard at `:756` does not fire. With `target_time_us`, `marks.resolved` is the last mark before the hole, and when it is at or past the backup's stop the log is cut there. The marks and commits after it, up to the time asked for, are left out and the restore succeeds.
Checked: with `target_lsn` the same damage is refused, though as "segment N is missing" (`restore.cpp` near `:795`), which names the wrong cause. The comment above the guard states that every archived segment is sealed, which is the test it should make.
Proposal: 18-2's test in `ScanLog` covers every segment but the last. For the last, refuse when `last_segment > manifest.stop_segment` and the scan ended with `sealed == false`. Trade-off: none found; the archive holds sealed segments only.

### 18-4. Each drain pass with a commit pending takes the writer's mutex and signals its thread, even when its sync request changes nothing

Lens: scaling
Severity: low
Confidence: medium (the path is read; its cost is not measured)
Where: `src/wal/writer.cpp:21-38` (`RequestSync` takes `mutex_` and calls `notify_one` whenever the LSN is above `durable_`), `:133-140` (the writer sleeps in `wait_until` during the sync gap); `src/wal/manager.cpp:867-869` and `:295` (asked on every drain with a pending group commit)
Scenario: N cores have commits parked during the default 800 us gap. Each core's reactor drains once an iteration and calls `RequestSync` again with an LSN already requested. Each call takes one instance-wide mutex and wakes the writer, which tests `rejoined()` and sleeps again.
Checked: the wake cannot just be dropped. `NoteCommitParked` relies on the following `RequestSync` to make the writer read the count (`include/kds/wal/writer.hpp:213-216`).
Proposal: skip the lock and the signal when the request did not raise `requested_` and no commit has parked on this core since its last request. Measure the writer's wakes per sync first. Trade-off: the no-lost-wake argument has to be written again for the skipped case.

### 18-5. The writer's per-core waiter counts share cache lines across 16 cores

Lens: scaling
Severity: low
Confidence: high for the layout; the effect is not measured
Where: `include/kds/wal/writer.hpp:272` (`std::array<std::atomic<std::uint32_t>, 64>`, unpadded), `:209-222` (written by each core as its commits park and leave), `src/wal/writer.cpp:225` (read by the writer on each kick round)
Scenario: every parked commit on any of cores 0 to 15 writes the same 64-byte line twice, beside the other cores' writes and the writer's read of it.
Checked: `commits_parked_` (`:287`) is one instance-wide counter written once per parked commit, so padding the array alone leaves one shared write.
Proposal: align each slot to a cache line, and count parked commits in the same slot, summed by the writer. Trade-off: 4 KiB instead of 256 bytes, and a sum over the cores in `rejoined()`.

### 18-6. Analysis unpacks every page image of every page-list record only to read the page ids, and redo unpacks them again

Lens: perf (mount time only)
Severity: low
Confidence: high for the double work; its share of a mount is not measured
Where: `src/wal/analysis.cpp:121-134` (`DecodeSplitPages` into a fresh vector, then only `image.page_id` is used), `src/wal/redo.cpp:803-822` (the same decode)
Scenario: a mount after a split-heavy load. Each packed split in the range is decoded twice, all its 8 KiB images included.
Checked: the early decode has one effect worth keeping: a malformed record is refused before redo changes any page.
Proposal: a header-only walk of the page list (ids, lengths, bounds) for analysis. Trade-off: a payload that passes its CRC and still does not unpack would be refused in redo, after earlier pages were written.

### 18-7. The 12-byte `PAGE_INIT` form can no longer reach this build

Lens: dead
Severity: low
Confidence: high
Where: `include/kds/wal/payload.hpp:69` (`kPageInitPayloadSizeLegacy`), `src/wal/payload.cpp:95-113` (the two-form decode); `include/kds/wal/record.hpp:595-600` (segment format 3 is the oldest readable)
Scenario: no failure. The 24-byte form dates from `1e219a7a7` (2026-08-13) and segment format 3 from `b29335adf` (2026-12-03), so every readable segment was written by a build that writes 24 bytes. A record cut to the short form would be read as owner 0 instead of refused.
Checked: the encoder writes only 24 bytes (`payload.cpp:73-93`); the 12-byte form is built only in `tests/wal_payload_test.cpp`.
Proposal: require 24 bytes, and drop the constant, its tests and the sentence in `page.md` §2a. Trade-off: none for a mountable volume.

## Recorded and still open

- KG-513: a record torn across sectors is accepted when the mix carries its CRC (`DecodeRecord`).
- KG-034: above one core the replay range, and so mount time, grows with cores times the checkpoint interval.
- `bugs/mount-undo-finds-no-leaf-for-a-row-after-io-faults.md`: see 18-1 for a mechanism.
- `bugs/mount-undo-refuses-a-stale-page-of-another-class.md`: the heap arm still refuses such a page.
- G50: the `ASSERT_COMMIT` fold has no production writer (`EncodeAssertCommit` is test-only); kept until the operator rules.

## Checked and sound

- `byte_code`: canonical codes, the Kraft check and the 8-byte loads and stores stay in bounds; unspent input is refused.
- Packed page images (both formats) and packed row kinds 38 to 41 and 43: encoder and decoder agree on limits; padding, reserved fields and trailing bytes are checked; the rebuild is the exact inverse.
- Leftover bytes of a pooled segment body: the tag under the segment's own key, `lsn == position` and the scrub's marker each reject them.
- The active-transaction table: the snapshot and the begin record have no suspension between them, and an `ASSERT_PENDING` alone makes no loser.
- Redo start and page-LSN gates: the first nonzero recLSN wins, images and `PAGE_INIT` pass the same gate, and the stamp follows the mutation.
- `RedoUpdateRow` checks both pages before it writes either; a packed split is unpacked whole before its first page is laid.
- `WalWriter`'s snapshot rule, sticky failure and kick fences, and the `CommitSpanLog` seqlock order.
