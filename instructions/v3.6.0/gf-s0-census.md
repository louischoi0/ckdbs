# GF-S0 - the census: every reader of the log's bytes, every place a zeroed body is assumed, the retirement's path, the arm's refusal traced, and what bears on (a) to (i) today

Written by CLA on worktree `wf-gf` from `ca4e8125a`
(`v3.6.2-25-gca4e8125a`, `origin/dev`), in workflow mode under auto gate
(runner run 1796221841790). Documents, four shell scripts and two Python
drivers (`bench/v3.6.2/archive/gf/s0/`); **no build input changed and
nothing was built**. Two runs were made of binaries GE built - the arm's
(`v3.6.2-20-g7b5b8b8f9`, sha256 `0e5294b1...`) and the base's
(`v3.6.2-18-g3ddad5856`, sha256 `1ad3a74a...`) - and one probe of the file
system, each under the build lock (waited 0 s). `git diff 3ddad5856
ca4e8125a -- src include sim` is empty, so the base binary is the opening
tree's code, and `git diff 3ddad5856 7b5b8b8f9` adds 41 lines to
`src/wal/file_log_device.cpp` and nothing else, so the opening tree's line
numbers hold for the arm outside `BuildBody`. The order is
`workorder-gf-segment-body-off-the-commits-sync.md`.

Tags as the order's. A line number is `[source-read]` at `ca4e8125a`.
**"Residue"** is what a recycled body holds where the stream has not
written: the bytes of every segment its file was before. It is zero where
none of them wrote - past each one's seal, in a file first built by
zeroing. R, P and (a) to (i) are the order's §2.

## 1. The order's §1, re-read at `ca4e8125a`

`ca4e8125a` differs from the order's `b838f688d` by four files under
`instructions/` only, so no citation moved, and every claim of §1 stands.
One citation is corrected and one sentence narrowed:

- BC-R4's comment in `DetachBelow` is `src/wal/file_log_device.cpp:816-817`
  (§1: `:814-815`); `:811-815` is the refusal above an unnamed segment
  (DY's lemma D).
- **Narrowed**: §1 says the header is written "at the build where the ask
  carried one (`:435-441`) or when a later ask brings it (`:413-424`)". On
  this tree **no ask carries one**: the stream's one call is
  `device_->PrepareSegment(next)` (`src/wal/stream.cpp:515`), headerless,
  and `AdoptPrepared` has no caller in `src`, `include`, `sim` or `tools`.
  DY-S2, which adds both, is unlanded (`wf-dy-s2-unlanded`, `7602e3598`).
  So on `dev` every roll is a creating one (`CreateSegmentTimed`, `:476`):
  it takes the body built ahead (`:541-544`) or builds it (`:545-551`),
  and writes the header itself (`:552-556`).

## 2. Every reader of the log's bytes

**One walk reads records**: `ScanLog` (`src/wal/log_scanner.cpp:35-203`)
over `RecordReader` (`src/wal/record.cpp:173-222`), with six callers.
Every other reader reads a segment's file whole, as bytes.

### 2.1 The walk

| step | what it does | line |
|---|---|---|
| segment header | magic, CRC, version, `core_id`, **`segment_no` and `start_lsn = segment_no × size`**; a mismatch is `Corruption` and refuses the scan | `log_scanner.cpp:10-33`, `:120-126` |
| a record is accepted on | a header that is not all zero; `total_len` at least 32, a multiple of 8 and no longer than what is left; the CRC32C over bytes 8 to `total_len`; **`lsn == base + cursor`** | `record.cpp:136-151`, `:204-221` |
| a clean end | **the next 32 bytes (or all that is left, when fewer) are all zero**: `nullopt`, `stopped_early` unset | `record.cpp:191-202` |
| a torn end | anything else that fails the tests: `nullopt`, `stopped_early` set | `record.cpp:204-218` |
| past a `PAD` | nothing after it in the segment is read | `log_scanner.cpp:147-153` |
| a seal with no `PAD` | told **by length**: fewer than 32 bytes left **and a later segment exists**; the reader's `stopped_early` is then dropped | `log_scanner.cpp:175-177`, `:187-190` |
| the last segment, unsealed | `stopped_early` is the reader's; the tail visitor is handed the bytes past the end | `log_scanner.cpp:178-185` |
| the last segment, sealed by a `PAD` | the end is the segment's boundary, `stopped_early` unset | `log_scanner.cpp:196-199` |

### 2.2 A table a reader

| # | reader | where | reads from | what it does with `stopped_early` | on residue |
|---|---|---|---|---|---|
| R1 | the stream's open (`ScanTail`) | `src/wal/stream.cpp:213-232` | the last segment's first record | not read; the end is the append point, the tail goes to `ScrubTail` | (a), §9; the scrub writes the tail (§3, Z4) |
| R2 | analysis | `src/wal/analysis.cpp:200-218` | the anchor's redo start, or the head when the anchor is 0 | copied to its result (`:206`); refuses only an end below the anchor's durable point (`:212-218`), **a test that is off when the anchor is 0** | ends where R1 did; reports torn |
| R3 | redo | `src/wal/redo.cpp:628-632` | analysis's redo start | not read | none |
| R4 | assertion recovery | `src/exec/assertion_recover.cpp:366-378` | the assertion's base | not read; a run the scan ended inside is no base | none |
| R5 | the mount's report | `src/server/mount_recovery.cpp:53`, `:97`; `src/server/command_dispatcher.cpp:3220` | R2's result | the log line "tail was torn" and `recovery_torn_tail=1`; **no refusal** | reads torn where nothing tore (GF-Q9) |
| R6 | a backup's verification (`VerifyBackupLog`) | `src/server/restore.cpp:305-353` | the backup's start, read-only | not read; refuses only an end short of the stop (`:340-346`) | none |
| R7 | a restore's target scan | `src/server/restore.cpp:688-721` | the backup's start, over the backup's segments and the archive's | **`Corruption`, "an archived segment is damaged"** (`:714-721`), unless a cut or a time mark stopped the scan | **refuses a sound log in one shape** (§2.3) |
| R8 | a restore's cut (`CutLogAt`) | `src/server/restore.cpp:95-121` | writes | writes zeros from the cut to the segment's end and removes later segments | removes the residue it meets |
| R9 | a backup's copy | `src/server/backup.cpp:437-446`; `CopyFileDurably`, `src/server/backup_manifest.cpp:167-203` | each segment's file by name, whole, `read` and `pwrite` | none; the manifest keeps the file's size and CRC, `VerifyBackupFiles` re-reads both (`backup_manifest.cpp:334-369`) | carried into the backup ((f)); the copy shares nothing (a byte copy) |
| R10 | the archiver | `src/server/wal_archive.cpp:138`, `:178-196` | each sealed segment's file by name; `SameBytes` against a copy already there (`:184-192`); **the live path handed to `archive_command`** (`:197`) | none | carried into the archive ((f)); (g) |
| R11 | a restore's layout | `src/server/restore.cpp:649-657`, `:665-686` | the backup's and the archive's files, whole | none; the size is tested by the device's open that follows (`file_log_device.cpp:313`) | carried into the restored log |
| R12 | the device's open | `src/wal/file_log_device.cpp:283-327` | at and above the anchor's segment: the file's size only; **below it: nothing, the file is not opened** (`:290-292`) | none | none; (b) |
| R13 | the simulator's backup | `sim/instance.cpp:493-499`, `:526-535` | whole segments by `ReadAt`, laid out by `WriteAt` | none | carried, as R9 and R11 |

No `sys` view reads a segment's bytes. One tool does: `tools/br_drill.py:323-336`
flips a bit of a backup's `wal/wal-0-0.log` to see the restore refuse it by
the manifest's CRC, which residue does not change. EJ's change feed would
be a seventh caller of the walk; it is written, not built.

### 2.3 The one shape in which residue is read as damage `[source-read]`, not run

Records are 8-byte aligned and a header is 32 bytes, so a segment sealed
with no `PAD` leaves a tail of 8, 16 or 24 bytes (`stream.cpp:388-412`;
none where the last record ends at the boundary). Where that tail is all
zero `RecordReader::Next` reads a clean end. Where it is not,
`DecodeRecord` answers "fewer bytes than a header" (`record.cpp:136-138`)
and `stopped_early` is set. The scanner drops that where a later segment
exists and keeps it **where the segment is the last one read**
(`log_scanner.cpp:175-185`). Then:

- **R7 refuses the restore** when the last segment laid out was sealed
  with no `PAD`: "an archived segment is damaged", on a log that is whole.
  Both of a restore's last segments can have the shape: the backup's stop
  segment, sealed by `AppendAndSeal` (`backup.cpp:332`) and read last when
  the archive holds nothing after it (`restore.cpp:665`), and the
  archive's last, which is archived only once sealed
  (`wal_archive.cpp:138-139`).
- **R5 reads torn** after a crash between such a seal and the next
  segment's creation.
- **The open's scrub never zeroes it**: a tail of 32 bytes or fewer is
  returned untouched (`stream.cpp:253-255`), and no append writes there -
  the next append rolls.

**Two conditions, both needed**: the new segment is sealed with no `PAD`,
and a segment the file was before wrote into those last bytes - its own
last record or its `PAD` reaching within 24 bytes of the end. Estimate of
the first alone: one seal in 8 to 340 (basis: the tail is what a record
that did not fit left, a multiple of 8 uniform below that record's length
- 3 values of 25 for a 200-byte record, 3 of 1,029 for an 8 KiB page
image; confidence: low). The rate of the shape is that times the second
condition's, which rises with each reuse of a file. Unverified; the check
is a count over a scenario 5 cell's sealed segments.

**What it changes**: GF-Q9 (a)'s third clause, "R shown never to leave an
unsealed segment with residue where a restore reads a log whole", is not
enough as worded - the segment here is sealed. GF-S2 owes one of two
`[design]` answers, each the operator's item: the seal writes the short
tail as zeros in the flush it already makes (at most 24 bytes, no reader
changes), or the reader ends clean where fewer than 32 bytes are left (a
reader changes what it reports; GF-Q9 (c) names that as a reason not to
build).

## 3. Every place a zeroed body is assumed

| # | where | what is assumed | under R |
|---|---|---|---|
| Z1 | `record.cpp:178-202`; `include/kds/wal/record.hpp:404-407`; `include/kds/wal/log_scanner.hpp:26-34`, `:84-85`; `include/kds/wal/analysis.hpp:100` | "a segment's never-written bytes read as zeroes"; a stream that runs out of records is "a clean stop" and `stopped_early` is "the torn tail", metered | the end of a stream on residue is found by the `lsn` test and reads torn |
| Z2 | `log_scanner.cpp:163-177`; `stream.cpp:409-412` (`SealLocked`) | the short tail "is left as the zeroes the segment was created with" | §2.3 |
| Z3 | `stream.cpp:236-284` (`ScrubTail`) | "a mostly empty 64 MiB segment is the common tail"; a clean tail is a test and no write | Z4 |
| Z4 | the same, `:264-282` | the blocks written are those from the first non-zero one to the last | the tail is non-zero up to where the file's earlier segments were sealed, which for a segment a roll sealed is within one record of its end: **up to 16,384 writes of 4 KiB and the open's sync** (`stream.cpp:94`). H4's mechanism stands as read; its size is GF-S5's |
| Z5 | `stream.cpp:241-244` | the 32 bytes kept at the end are what makes a torn tail torn to the later scans | they are residue: every scan of the mount reports torn until the first append overwrites them |
| Z6 | `restore.cpp:91-94` (`CutLogAt`) | "a zeroed tail is the unsealed end of a stream" | holds: the cut writes its own zeros |
| Z7 | `restore.cpp:708-713` | "every archived segment is sealed, so an archive read whole ends cleanly" | §2.3 |
| Z8 | `log_device.hpp:137-139`, `:160`, `:194` | `CreateSegment`: "readable as zeroes but for `header`"; "bytes never written read as zeroes" | the contract's sentence changes: GF-S2 owes its replacement |
| Z9 | `file_log_device.hpp:28`, `:136`, `:260-266`; `file_log_device.cpp:109-111`, `:129-134`, `:506-514`, `:522-526`; `stream.hpp:46`, `:270`, `:497-500`; `sim/faults.hpp:27` | comments: the body is reserved, zeroed and synced; the header goes over a zeroed first block; the open zeroes past the tail | reworded with the build |
| Z10 | `file_log_device.cpp:772-776` | "`fdatasync`, not `fsync`: a segment is prewritten at creation, so its size and extents are already durable" | (h): holds for a pool file only if it is full size with every extent written **and none shared** (§5) |
| Z11 | `file_log_device.cpp:460-464`, `:576-578` | a segment enters the table clean (`synced == written == 0`): "nothing else is in the file" | a pool file's bytes were synced as the retired segment's, which lay wholly below `D`; GF-S2 owes the lemma |
| Z12 | `memory_log_device.hpp:77-87`; `memory_log_device.cpp:39-40`, `:53`, `:72-73`, `:152-154` | a created or adopted segment is an empty map and reads zeros | §7 |
| Z13 | **a fresh instance's first recovery**: `WalStream::Open` creates segment 0 and scans nothing (`stream.cpp:77-79`), then recovery scans from the head with the durable-point test off (`mount_recovery.cpp:23-25`, `expeditor.cpp:1073-1075`) | segment 0's body holds no record | §6. Under GF-Q3 (a) the pool is empty at every open, so segment 0 is built; the lemma for (b) must say so |
| Z14 | `docs/spec/wal.md` §4.1 ("reserves, zeroes and fsyncs it"; "a sealed segment is immutable"), §4.2 ("a clean tail costs a memory test and no I/O - ... about 5 ms a mount"; "the scans after the open still report the torn tail"; the torn-tail rule, which names the CRC and `total_len` and not the `lsn` test), §11 step 4 ("the unlinks and one directory sync"; "the filesystem frees a removed file's blocks at its last close"); `docs/spec/client-manual.md:512-516` (`wal_roll_body_hit`, `_waited`, `_inline`: three outcomes) | | GF-S2 quotes each with its replacement |

`docs/spec/backup.md` B8 and B11 say nothing of what a copied segment
holds past its seal; nothing there is false under R and GF-Q5's sentence
is an addition.

## 4. The retirement's path

| step | thread | what it does | line |
|---|---|---|---|
| the bound | the publishing core | `min(D, pin, archive floor)`, under the backup control's hold | `expeditor.cpp:1399-1409` |
| detach | the publishing core, under the stream latch with the flush in flight waited out (or tried and skipped) | the table lets go of each segment below the bound; **no I/O**; refused above the first unnamed segment | `stream.cpp:352-381`; `file_log_device.cpp:804-824` |
| reclaim | the WAL writer thread, **after a pass's sync** (`src/wal/writer.cpp:124-131`, `:173`, `:198-202`); the caller's thread where there is no writer (`src/wal/manager.cpp:171`) | segments at or above the archiver's hold stay queued (`:839-849`); each other file is unlinked by its own name (`:859-860`); one directory sync for the batch (`:872`); a failure requeues | `file_log_device.cpp:833-882` |
| at an open | the startup thread | **every file numbered below the anchor's segment is queued unopened** (`:290-292`): its size, header, extents and link count are not read. The first reclaim after the mount unlinks them | `file_log_device.cpp:283-293` |

**The descriptors a detached segment leaves open**: one kind. A sync's
pass copies the table as owners (`file_log_device.cpp:762-770`) and keeps
each segment's descriptor to its end. It calls `fdatasync` only where
`written != synced` (`:780-781`); a detached segment lay wholly below `D`,
so its counters are equal (GF-S2 owes that as a lemma, with Z11) and no
call reaches it - and one that did would write nothing. `ReadAt` and
`WriteAt` index the live table alone (`:645`, `:680`). The archiver, a
backup's copy and a restore open by path.

**The order against a name's durability, and why (d) is load-bearing.**
Today a crash before the batch's directory sync can bring a removed name
back, and the next open queues it unopened. Under R a file whose header
was overwritten before its old name was durably gone could come back
**named for segment `m` with the header of `n`**. No mount reads it. **The
archiver does**: it starts from the lowest segment on disk, the leftovers
below the anchor included (`expeditor.cpp:1388-1390`,
`file_log_device.cpp:826-831`). `ArchiveOne(m)` then fails at every retry
where the destination refuses a different body under a name it holds -
`archive_dir` does (`wal_archive.cpp:184-190`) - so the archiver's floor
stays at `m`, the log stops recycling, and B13 refuses writes once fewer
than 4 segments are free; or, where the command overwrites, as the
manual's own `cp %p` does, the wrong body replaces the archived segment.
(d)'s cell is a crash between the rename into the pool and its directory
sync, with the archive on.

## 5. The archive's copy `[measured]`

`bench/v3.6.2/archive/gf/s0/reflink_probe.sh`, output in
`reflink_probe.out.txt`; 2026-12-02 23:38 (KST). The manual's own example
is `archive_command = cp %p /archive/kds/%f`
(`manual/server/backup-restore.md:127`). On this host - `cp` of GNU
coreutils 9.11, xfs with `reflink=1` - a plain `cp` of an 8 MiB file to a
directory of the same filesystem:

| | source | copy |
|---|---|---|
| link count after `cp` | 1 | 1 |
| extents after `cp` | 1, flagged `shared` | 1, the same blocks, flagged `shared` |
| source after one 4 KiB overwrite | 3 extents: the block rewritten moved to a new place, the other two still `shared` | unchanged |

- **GF-Q10 (a)'s test does not see it**: the link count is 1. A copy by
  reference is found only by the extents' flags (`FIEMAP`,
  `FIEMAP_EXTENT_SHARED`), which is GF-Q10 (c).
- **(h) fails on such a file**: each first write into a shared extent
  allocates (measured: the block moved). That the allocation falls inside
  the sync a commit waits on and can fail for space at an append is
  `[assumed]`, the order's §2 (g).
- The archived copy itself stays whole. A hard link (`ln`) raises the
  link count to 2 and is what GF-Q10 (a) does see.
- **One more reader of this class**, `[source-read]`: an `archive_command`
  that exits 0 while a process it started still reads `%p`. Today that
  reader holds an unlinked inode nobody writes; under R it reads the next
  segment's bytes. The archiver waits only for the command's own exit
  (`wal_archive.cpp:239`, `:286`).

## 6. The arm's refusal, reproduced and traced `[measured]`

`bench/v3.6.2/archive/gf/s0/refusal_repro.sh`, its lines in `progress`;
2026-12-02 23:35 (KST); `cores = 2`, `durability = group`, a pool of one
zeroed 64 MiB file.

| start | binary | segment 0's body | recovery's line | outcome |
|---|---|---|---|---|
| one | arm | the pool's file, zeros (inode 213916306) | "stream holds no records, nothing to recover" | listens; one table, 4,000 rows inserted; stopped |
| two | arm, a fresh data file in a fresh directory | **the same inode**, holding start one's log under a rewritten header | "**12128 records scanned, 41 committed** ... **redo applied 12087**"; the catalog audit then finds 1 relation | `startup failed: WalManager: lsn 791496 is at or past the append point 4096; no such record was logged` |
| three | base, no pool | built | "stream holds no records" | listens |

**The reader that took the stale records up is recovery's analysis, and
redo after it** (R2, R3):

1. The stream of a fresh instance scans nothing: the device holds no
   segment, so `WalStream::Open` creates segment 0 and sets the append
   point to 4096 (`stream.cpp:77-79`, `:205-207`).
2. Recovery then scans **from the head** - the anchor is 0 - **with the
   durable-point test off** (`mount_recovery.cpp:23-25`,
   `analysis.cpp:212`).
3. The pooled file had been segment 0, and the header written over its
   first block is the same header. Every stale record sits where its
   `lsn` names, so the walk accepts all 12,128, and **redo replays 12,087
   of them into the fresh data file**.
4. **The refusal is raised three steps later, by a sync of the store**:
   the mount raises the transaction-id ceiling past what the log names
   and persists the superblock before the completion checkpoint
   (`expeditor.cpp:1241-1251`); that sync's flush asks the WAL gate for
   `page_lsn` 791496 (`src/storage/device_page_store.cpp:2022-2045`,
   `ERROR [pagestore] WAL gate refused a flush up to page_lsn 791496`),
   and `WalManager::EnsureDurable` refuses an LSN at or past its append
   point (`src/wal/manager.cpp:440-452`). Read from the code and the order
   of the log's lines - start two prints neither the ceiling's line nor
   the checkpoint's - and not stepped through.

So nothing refused the stale records as records: the instance stopped
because pages replayed from them carried LSNs above a log that had only
just begun. GE-S3's LSN (67108776, 88 bytes under 64 MiB) is the same
shape with a full segment of stale log.

**The same take-up exists on `dev` with no pool** `[measured]`
(`used_dir_probe.sh`, `used_dir_probe.progress`; the base binary, 23:38
(KST)): a fresh data file whose `wal_dir` names another instance's log
directory **starts, and serves the other instance's table** - "12128
records scanned ... redo applied 12087", `SELECT COUNT(*) FROM gf_t`
answers 4000, **no refusal**. A segment's header carries a magic, a
version, `core_id`, `segment_no` and `start_lsn` (`record.cpp:224-239`)
and nothing of the data file it belongs to, and a fresh mount adopts every
segment from 0 (`expeditor.cpp:958-960`). This is not R's and GF does not
close it (a stamp is a format event, GF-R1). **It is owed a
`known-gaps.md` entry**, taken at GF-S1's opening merge so that its number
follows GE's KG-506 to KG-510, which are not on `dev` yet.

## 7. Whether the simulator can hold a body with residue

**The bytes, yes; a body that begins with them, no.** `[source-read]`
`MemoryLogDevice` keeps a segment as a sparse map of bytes over a durable
base (`memory_log_device.cpp:139-166`); `WriteAt` takes any bytes at any
offset, which is how `CreateFromBackup` already lays whole segments out
(`sim/instance.cpp:526-535`). What is missing is the path: `CreateSegment`
and `AdoptPrepared` push an empty map (`:39-40`, `:72-73`) and
`ReclaimDetached` clears a retired one (`:232-235`). Both harnesses
recycle (`sim/instance.cpp:211-225`, `sim/mc_instance.cpp:109`) on
512 KiB segments (`sim/instance.hpp:64`, `sim/mc_instance.hpp:69`), 1/128
of the server's.

GF-S3's device `[design]`, a change to those three calls and `Crash()`: a
switch under which `ReclaimDetached` keeps a retired segment's base in a
pool, `CreateSegment` and `AdoptPrepared` take the pool's first as the new
segment's base and write the header over it, and `Crash()` empties the
pool (GF-Q3 (a)). Three things it cannot model and a cell plants by hand:
a hole over residue (the simulated cut is a suffix,
`memory_log_device.cpp:316-321`; `wal_stream_test.cpp:516` is the existing
cell on zeros), a file the run did not build, and a shared extent or a
second link, which are the file system's and belong to `FileLogDevice`'s
cells at GF-S4.

## 8. FA-S4's policy as built

`[source-read]` On only where `cores = 1` (`expeditor.cpp:2068-2081`,
`SyncGroupInlineWhileFast`); above one core every `group` sync is the
writer's. The comment and the five constants are
`include/kds/wal/manager.hpp:436-469`. The owner's drain makes the batch's
sync itself and times it (`manager.cpp:712-722`): past
`kInlineSyncBudgetNs` (5 ms) the writer gets the next `handoff_penalty_`
syncs - 64 at first, doubled each time the first inline sync after a run
is slow again, to 16,384 (`kMaxGroupHandoffSyncs`); 1,024 fast inline
syncs in a row (`kInlineForgiveRun`) return it to 64. The run is counted
in syncs the writer finished (`manager.cpp:683-692`), and the inline sync
that ends it waits for a moment the writer is idle, 8 passes at most
(`kProbeWaits`, `:697-703`). **The policy learns only from a sync it made
itself.** No setting and no call turns it off, so the "-w" spike is one
call removed (`expeditor.cpp:2081`).

## 9. A table a lemma: what bears on it today

| | the lemma | what holds it today | what the census found |
|---|---|---|---|
| (a) | no old record is read as the stream's | `lsn == base + cursor` (`record.cpp:215`); numbers never restart in a device's life (`wal.md` §4.1); `CreateSegmentTimed` takes only `end_segment()` (`:479`) | **sound for every record header an earlier segment of the run wrote**, at any number of reuses: each names an `lsn` below the new segment's first, and the new header overwrites the whole first block. **Not shown for the bytes inside an old record's payload**: a payload logged verbatim (a page image) can hold 32 bytes and more that are a well-formed record for `lsn = n × size + o` - CRC32C has no key - and under R such bytes lie past the stream's end at every mount, where today zeros lie (a clean shutdown seals nothing: `WalStream::Seal` has no caller, and `AppendAndSeal`'s one is `backup.cpp:332`). `ScanTail` would accept one at the end's own position before the scrub runs (`stream.cpp:218-222`). By accident the three tests must pass together at that one position; by a writer who chooses a page's bytes it is a construction. **Constraint**: R lets bytes a client wrote into a page be read as the log / **Effect**: a record of the client's making replayed at a mount. Whether a client can place such bytes is `[assumed]`; GF-S2 owes the lemma or the refusal to build, and GF-S3 a cell that plants such a record in an old payload |
| (b) | no file crosses a mount, a restore, a cut or a fresh instance; no file the run did not build | nothing: below the anchor a file is unopened (`:290-292`); a fresh mount adopts what it finds (§6) | `[design]` the pool is emptied before the first creation of every open, a fresh instance's among them, and the lemma can rest on nothing a mount checks; a restore lays out onto an empty or absent directory (`restore.cpp:533-536`), so a pool kept inside `wal_dir` cannot survive one. A restore and a cut are another run, which only this lemma covers |
| (c) | a leftover temporary file is never a pool file | `BuildBody` unlinks the leftover of its own number first (`:380`); `Open` adopts only `<prefix><n>.log` (`:58-92`) | stands if the pool's names fail `ParseSegmentNo` and are not `.tmp` names; a leftover of a number the run has not reached stays until that number is created |
| (d) | the old name durably gone before the header is overwritten; nothing through a held descriptor | the unlink's one directory sync (`:872`); BC-R4 | §4 |
| (e) | the seal and the tail still end the stream; residue is not read as damage | the scanner's `PAD` rule and its seal by length | §2.3's shape fails; otherwise R5 reads torn and nothing refuses |
| (f) | a backup, a restore and the archive carry the residue | byte copies with a whole-file CRC (R9 to R11) | no reader refuses a file for it; R6 ignores `stopped_early`; R7 is (e)'s shape |
| (g) | the archive's copy shares nothing | nothing | §5 |
| (h) | a pool file is full size, every extent written, none shared | `Reserve` and `Prewrite` on a file the run made | holds for a file this run built or took and never handed out; §5's shared extent breaks it with no error |
| (i) | DY's lemmas stand | `:485-495`, `:607-634` | nothing on this tree adopts (§1); GF-S4's take sits in `BuildBody`, under both the creating roll and DY-S2's adoption |

(a) and (b) rest on GF-Q3 (a), which carries no mark yet.

## 10. A table a hypothesis

| | what bears on it today |
|---|---|
| H1 | §8: with the base's long syncs present nearly every run ends on a slow probe and the writer keeps the syncs (51 and 96 inline in GE-S3's one-core cells); with them gone the owner keeps them (3,196 and 7,632). Read, not measured |
| H2 | nothing read bears on it |
| H3 | `Prewrite` is 64 writes of 1 MiB and one `fsync` of the whole body (`file_log_device.cpp:135-163`); nothing more read |
| H4 | Z4; a clean shutdown seals nothing ((a)'s row), so it pays as a kill does |
| H5 | a fresh instance has nothing to pool until its first reclaim, which follows the first anchor above segment 0 and runs after a writer's pass; under GF-Q3 (a) the segments a mount found are never pooled; a segment the archiver has not reached is not pooled (GF-R10). The first rolls of every cell and of every mount build by zeroing, by design |

## 11. What the census changes in the plan

1. **(a) is not proved by the `lsn` test alone** (§9): GF-S2 owes a lemma
   for old payload bytes or says R is not built, and GF-S3 owes the cell.
2. **GF-Q9 (a) is not enough as worded** (§2.3).
3. **GF-Q10 (a) is not enough on a file system that copies by reference**
   (§5): GF-S2 proposes (c)'s extent test beside the link count, or the
   constraint in `backup.md` B11 and the manual with the example changed
   (`cp --reflink=never`).
4. **Two cells more**: (d)'s with the archive on (§4), and (b)'s, a fresh
   instance started on a directory that holds pool files (§6).
5. **A `known-gaps.md` entry is owed** for a fresh data file on a used
   log directory (§6), outside GF's scope.
6. **GF-S1 needs GE on `dev`**: `include/kds/wal/commit_span_log.hpp` at
   `a20f3c1cc` is on `wf-ge` only (`git merge-base --is-ancestor
   a20f3c1cc origin/dev` fails), and GE's runner session was at work when
   this was written (`msync status GE`: a note of run 1796219899182 at
   2026-12-02 23:12 (KST)). GF-S0 read KG-506 to KG-510 from `wf-ge` by
   commit and needed nothing else of it.

## 12. Not done here

- §2.3's shape, §4's archiver path and (a)'s payload case are read, not
  run: their cells are GF-S3's and GF-S4's.
- No scenario cell was run and nothing was measured against a bar.
- The host's kernel source was not read; §5 is a measurement of this
  host's `cp` and xfs, not a statement about another file system.
- `refusal_load.py` printed the names of `sys.meta`'s WAL fields and not
  their values (its split is wrong); nothing above rests on them, and the
  script is kept as it ran.
