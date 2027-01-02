# 17-wal-write

All claims are of worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`), by reading and
grep only. Nothing was built, run or measured.

## Coverage

Every row of `slices/17-wal-write.txt` was read in full:
`include/kds/wal/{stream,log_device,file_log_device,manager,checkpointer,memory_log_device}.hpp`
and `src/wal/{stream,log_device,file_log_device,manager,checkpointer,memory_log_device}.cpp`
(8,296 lines). `docs/spec/wal.md` in full. Not read: nothing of the slice.

Outside the slice, as far as a claim needed: `src/wal/writer.cpp`, `src/storage/data_syncer.cpp`,
`src/storage/dirty_table_collector.cpp`, `src/server/superblock_checkpoint_anchor.cpp` and
`include/kds/storage/page_store_checkpoint_target.hpp` whole; parts of `src/wal/record.cpp`,
`src/wal/log_scanner.cpp`, `src/sched/scheduler.cpp`, `src/server/{expeditor,restore,standby}.cpp`,
`src/server/command_dispatcher.cpp`, `src/txn/manager.cpp` and `src/storage/device_page_store.cpp`.

## Findings

### 17-1. A directory listing that fails part-way at the log's open is taken as a complete one, and a time-targeted restore then ends early with no error

Lens: quiet-wrong
Severity: medium
Confidence: high for the code path; the trigger (a `readdir` error part-way) is rare on a local file system
Where: `src/wal/file_log_device.cpp:337-341` (the loop), `:342-347` (the skipped entry); reached by `src/server/restore.cpp:730`; the correct form is in `src/server/standby.cpp:267` and `:281-284`
Scenario:
- The loop is `for (; it != end; it.increment(ec))`, and `ec` is tested only inside the body. By the C++ standard a `directory_iterator` that reports an error becomes the end iterator, so after a failed `increment` the body is not entered again. The test at `:338` is unreachable for that error, and nothing tests `ec` after the loop.
- Initial state: `ckdbs` restore to a time. Segments 10 to 20 are laid out in the WAL directory, the backup stops in segment 12, and the checkpoint mark nearest below the target is in segment 19.
- `readdir` returns EIO (a failing disk, a network mount) after the entries of 10 to 15 and before those of 16 to 20. `Open` adopts 10 to 15. The gap check (`:386-390`) passes, since the missing ones are a suffix.
- `ScanLog` ends at segment 15, which is sealed, so `stopped_early` is false and the "does not decode past" refusal (`restore.cpp:756`) is not taken. `marks.resolved` is the last mark in segment 15, and the log is cut there (`:784`, `:800`).
- Outcome: the restore answers OK and lacks every commit between the mark in segment 15 and the one in segment 19. The only sign is an earlier `mark_time_us` in the report.
Checked:
- An LSN target is refused instead (`restore.cpp:787-796`), with a message naming a missing archive segment that is not missing. `VerifyBackupLog` refuses short of the stop (`restore.cpp:359`).
- A mount is not quiet: the last adopted segment is sealed, so the first append rolls and the rename meets the existing file (`RENAME_NOREPLACE`, `file_log_device.cpp:805-816`), which stops the log. That guard is accidental, and its message ("already exists") names the wrong cause.
- An entry whose `is_regular_file` fails is skipped the same way; only a skipped highest segment escapes the gap check.
- No entry in `known-gaps.md`, `bugs/`, `docs/pending/` or `docs/spec/` names it.
Proposal: test `ec` after the loop and refuse with the existing "cannot scan directory" message, as `standby.cpp` does; on an `is_regular_file` error other than "not found", refuse too. Trade-off: a transient listing error refuses an open that today might succeed by luck. In restore, also refuse when the scan's last segment is not `last_segment`.

### 17-2. A record's CRC32C over its whole payload is computed while the instance's one stream latch is held, page images included

Lens: scaling
Severity: low
Confidence: medium (the work under the latch was read; its share of the latch's hold is unmeasured)
Where: `src/wal/stream.cpp:553-554`, `src/wal/record.cpp:151-166`, `src/wal/manager.cpp:672-687`
Scenario: every appending core takes the one latch, and inside it `EncodeRecord` copies the payload, checksums it and computes the SipHash tag. Paid per record. For a row record that is about a hundred bytes. For a page image, which a write pays once after each fault-in or writeback of its page, it is up to 8 KiB, and for a split up to about 272 KiB; the other cores' commits wait behind it. `LogPageImage` already packs the image before the latch, so the payload is final by then.
Checked: recorded as considered and declined at BA-S12 (`instructions/v3.0.0/workorder-ba-parallelism.md:1929-1931`) on the premise that "a record's payload is about 100 B". That premise does not hold for image and split records. `wal.md` §6-1 records only the abandoned reserve/copy/publish split, which this is not: the copy and the cursor stay under the latch.
Proposal: for a payload above a threshold, compute its CRC before the latch and combine it under the latch with the CRC of the 24 covered header bytes (CRC32C combination by length); small records stay as they are. No format change. Trade-off: a second code path for the checksum, which needs an equivalence test. Measure the latch's hold split by record kind first; if images are a small share of it, drop this.

### 17-3. The segment preparer's thread is started inside the first append past half a segment, under the stream latch, and a refused thread stops the process

Lens: risk
Severity: low
Confidence: high for the path; the trigger needs the process at its thread limit
Where: `src/wal/file_log_device.cpp:457`, called from `src/wal/stream.cpp:565` and `:569-574`
Scenario: the first append past the middle of a segment runs `std::thread(...)` with the latch held. At a thread or memory limit the constructor throws `std::system_error`. Nothing in `src/wal` catches it; it leaves the append after the record was staged and the cursor moved, and a coroutine statement ends in `StopOnEscapedException` (`src/sched/coro.cpp:12-27`), which stops the process. A failed body build, by contrast, is dropped and the roll builds inline (`file_log_device.cpp:583-587`).
Checked: once per process, so the cost of the start itself under the latch is not a finding. The WAL writer and the data syncer start their threads at boot (`src/wal/writer.cpp:16`, `src/storage/data_syncer.cpp:8-15`), where a refusal meets no statement.
Proposal: start the preparer where the log is opened for writing. Trade-off: one idle thread in a process that never fills half a segment; a read-only open must not start it.

### 17-4. Two entry points of the write side have no production caller

Lens: dead
Severity: low
Confidence: high (grep over `src include sim tools fuzz tests`)
Where: `WalStream::Seal()` (`include/kds/wal/stream.hpp:432`, `src/wal/stream.cpp:386-390`); `Checkpointer::Start(bool* busy)` with a non-null `busy` (`include/kds/wal/checkpointer.hpp:830-836`, `src/wal/checkpointer.cpp:277`)
Scenario: `Seal()` is test-only; rolls use `SealLocked` and the seal-age path uses `SealAndRoll`. `Start(bool*)` is called by `Start()` with null and by nobody else: the cadence task calls `CollectDirty`, `CollectSliced` and `BeginWith` (`checkpointer.cpp:713-719`), so the header's text that the task "calls it again" describes a path that is gone.
Checked: no indirect use through a wrapper or a function pointer was found.
Proposal: fold `Start(bool*)` into `Start()` and correct the header. Keep `Seal()` only if marked as the tests' door, or move the tests to `SealAndRoll`. Trade-off: about a dozen test sites change.

## Recorded and still open

- KG-040: a segment roll does its I/O under the append latch. Its entry contradicts itself: it says no build order is open and DY-Q6 (b) stands, then that DY was reopened on 2026-12-02 (DY-Q6 is re-marked (a) in the order).
- Order DY, open (DY-S1 landed, DY-S2 not): `AdoptPrepared`, `NameAdopted`, `named_end_`, `kMaxUnnamedSegments` and the prepared header have no production caller. `stream.cpp:572` asks for a body with no header, so nothing can be adopted. Dead until DY-S2 lands; to be removed if DY is closed without it.
- KG-511: `WalStream::WaitOutFlushInFlight` is a `yield` loop.
- KG-029: a split-sized record can lose its ring drains and fail-stop the log.
- KG-037: a sync's cost grows by one test a live segment.
- KG-034: above one core the replay range is up to `cores` checkpoint intervals.
- KG-506: the next segment's body is built beside the commits' syncs.
- KG-513: a record torn across sectors is checked by the unkeyed CRC alone.
- KG-514: a pooled body can be out of the page cache.
- `docs/inflight/bugs/idle-checkpoint-writes-back-a-whole-prewritten-folio.md`, whose cause (`Prewrite`'s 1 MiB chunks) is in this slice.

## Checked and sound

- Append: the whole encode and cursor move are under one latch, so no reader meets a reserved and uncopied range; one flush is in flight at a time, and a roll and a detach wait it out.
- Fail-stop: the flag is raised before the flush claim or the sync gate is released, so no later sync can publish over a failed one; a strict commit whose sync failed answers `UnknownOutcome`.
- The writer publishes only the LSN it was asked for, which is always a flushed one; the durable point only rises.
- The per-segment sync skip reads the written mark before the sync and leaves the synced mark unmoved on a failure.
- Recycling: detach is bounded by the durable anchor, never reaches the append segment, and a body joins the pool only after the directory sync that made its removal durable; each segment's record key is drawn after the left segment's sync.
- Redo start: a page dirtied between the dirty walk and the begin record is covered by the cores' bound, read before the append, and by the publish, which writes every page with a recLSN of 0 or below the begin record before the anchor.
- A writeback cleans its frame only after its write, and the publish's sync ticket is issued after that; a backlog sync completes no ticket.
- Commit wake-up: the waiter is counted before its first read, and the writer fences before it reads the counts. A roll's sync publishes with no kick, so a waiter it covers can wait for its core's next turn, which the drain timer bounds at 1 ms by default: late, never lost.
- `MemoryLogDevice` models creation, naming, pooling and the prefix crash as the file device does; its one stated limit is that a cut is always a suffix.
- No production path reads the live log through `ScanLog` or `ReadAt` after the mount; every caller is the mount, a restore or a standby's own device.
