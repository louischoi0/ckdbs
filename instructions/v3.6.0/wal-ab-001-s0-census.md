# WAL-AB-001-S0 - the census: two writers and one reader of a record's checksum, one writer and one reader of a segment's header, no identity of a volume that outlives a restore, and a device that is told nothing of the core count

Written by CLA on worktree `wal-ab-001-recycled-segment-body` from
`1c4edbfe8` (`origin/dev` at `30855b2ae` and the order's opening commit),
in an interactive session under the operator's standing go-ahead of
2026-12-03 (`raft-marks-2026-12-03.md` §6). Documents only: **no build
input changed, nothing was built, run or measured**. The order is
`workorder-wal-ab-001-recycled-segment-body.md`; C1 to C5, H1 to H8, R1 to
R11 and Q0 to Q8 are its §2 to §5. GF's census and proof are
`gf-s0-census.md` and `gf-s2-proof.md`, whose reader numbers (R1 to R13),
zero-assumption numbers (Z1 to Z14), protocol rules (P1 to P8, E1) and
lemmas ((a) to (i)) are used here; where this file writes "the reader R7"
it is GF's, and "R7" alone is this order's rule.

Tags as the order's. A line number is `[source-read]` at `1c4edbfe8`,
read in this stage unless it is cited "(GF)", which is GF's reading
carried by §6's diff and not re-read.

**The result in five lines.**

1. **A record's checksum has two writers and one reader**, all through
   two functions: `EncodeRecord` (called at `src/wal/stream.cpp:402`, the
   seal's `PAD`, and `:502`, every append) and `DecodeRecord` (called at
   `src/wal/record.cpp:204`, inside `RecordReader::Next`). No other code
   under `src`, `include`, `sim`, `tools` or `contrib` computes or tests
   it (§1).
2. **A segment's header has one writer and one reader**: `EncodeSegmentHeader`
   at `stream.cpp:189` and `DecodeSegmentHeader` at
   `src/wal/log_scanner.cpp:14`, inside `ValidateSegmentHeader`, which
   `ScanLog` calls once a segment (`:123`). Every reader of records is a
   caller of `ScanLog` (§2), so R4's checklist is one function and its six
   callers.
3. **The superblock holds no value that is a volume's for life.**
   `lineage_id` is random and never 0, but a restore draws a fresh one
   while it keeps the backup's segments (`src/server/restore.cpp:60-62`);
   `create_time` is unix seconds. **C2 needs a field the superblock
   lacks**, so Q2's condition for a superblock move is met (§3).
4. **The device is told nothing of the core count.**
   `FileLogDevice::Open` takes a directory, a core id (always 0), a
   segment size and the anchor's segment (`src/server/expeditor.cpp:958-960`);
   the running count is the superblock's `core_count()`, read 16 lines on
   for the stream's latch (`:970-976`). C4's policy is
   one more argument at that call (§4).
5. **One suite compares the log's bytes, and it pins them**:
   `tests/wal_golden_log_test.cpp` takes a CRC32C over every byte of every
   segment of a simulated run, headers included, and asserts that two runs
   agree and that the answer is `kGoldenLogCrc`. C1 and C2 move the pin
   whatever their source, and a value drawn from the operating system -
   the seed, or a `volume_id` drawn inside the bootstrap the simulator
   also runs - breaks the two-run test as well. **Both values must reach
   a simulation from its own inputs** (§5), which is a change to C1's and
   R3's words that S1 must state.

## 1. Every writer and reader of a record's checksum

The rule today `[source-read]`: `crc32c` (bytes 4 to 7) is
`storage::Crc32c` over bytes 8 to `total_len`
(`include/kds/wal/record.hpp:338-341`, `kRecordCrcCoverageOffset`;
`src/wal/record.cpp:128-130`, `:146-151`). `Crc32c(data)` is
`Crc32cExtend(kCrc32cInit, data)` with `kCrc32cInit = 0`
(`include/kds/storage/crc32c.hpp:36`, `:47-49`), and
`Crc32cExtend(Crc32cExtend(kCrc32cInit, a), b)` is the CRC32C of `a`
followed by `b` (`:31-35`). **So "a CRC that starts from a seed" is one
call with another first argument**: where that argument is
`Crc32cExtend(kCrc32cInit, the seed's bytes)`, the value is the CRC32C of
the seed's bytes followed by the record's. No new function is owed for
C1 as the order writes it.

| # | what | where | who calls it |
|---|---|---|---|
| W1 | `EncodeRecord` computes the CRC last, over the final bytes | `record.cpp:127-130` | `WalStream::SealLocked` for the `PAD` (`stream.cpp:399-402`); `WalStream::AppendLocked` for every other record (`stream.cpp:501-502`). **No other caller** under `src`, `include`, `sim`, `tools`, `contrib` |
| X1 | `DecodeRecord` recomputes and compares | `record.cpp:146-151` | `RecordReader::Next` (`record.cpp:204`). **No other caller** outside tests; `payload.hpp:28`, `:66`, `:440`, `:618` and `payload.cpp:92`, `:657` name it in comments only |
| X2 | `RecordReader` | `record.hpp:408-425`, `record.cpp:173-222` | constructed once, `log_scanner.cpp:144`, inside `ScanLog` |

Both writers encode into the stream's ring under the stream's latch, with
the stream's append point as the record's LSN; a record never spans a
segment, and a roll flushes the ring before it creates the next segment
(`stream.cpp:288`, `:294`, `:465-491`). **So at each encode the segment
the record will lie in is the stream's current one**, and one seed held
by the stream, changed where `StartSegment` and `ScanTail` set the append
point (`stream.cpp:205-209`, `:226-230`), is the right seed for every
record encoded.

**What sizes a record without encoding it** (no CRC, unchanged by C1):
`EncodedRecordSize` at `stream.cpp:452`, `src/wal/manager.cpp:563`,
`:580`, `:619`, `src/server/backup.cpp:337`, `sim/instance.cpp:481`.

**Other CRC32C users are not the log's** and are untouched: the page
checksum (`src/storage/page_header.cpp`, `device_page_store.cpp`), a
backup's page table and manifest (`src/server/backup.cpp:210`, `:355-356`,
`backup_manifest.cpp`, `backup_chain.cpp`), the Waystone
(`include/kds/stats/waystone.hpp`). A backup's manifest keeps a CRC of
each segment's file whole (reader R9, GF), which a seed inside the file
does not change.

## 2. Every writer and reader of a segment's header

The header today `[source-read]`: one 4 KiB block
(`record.hpp:455-458`), of which 40 bytes are used - `magic` (0),
`format_version` (8), `core_id` (12), `segment_no` (16), `start_lsn` (24),
`crc32c` (32, over bytes 0 to 31), `reserved` (36)
(`record.hpp:429-446`). `EncodeSegmentHeader` zeroes the whole block and
writes the fields (`record.cpp:224-239`); `DecodeSegmentHeader` refuses a
bad magic, a CRC mismatch, a version 0 or above `kSegmentFormatVersion`,
and a version below `kMinReadableSegmentFormatVersion`, each `Corruption`
(`record.cpp:241-280`); the two version refusals name the version, the
other two are fixed strings. Both constants are 2
(`record.hpp:464`, `:469`). **A new field takes bytes 40 and up of a block
that is zero there today; the header's CRC covers only bytes 0 to 31 and
must be widened to cover it.**

| # | what | where |
|---|---|---|
| HW1 | the one writer: `WalStream::StartSegment` fills the fields, encodes into `header_block_`, and hands the block to `CreateSegmentTimed` | `stream.cpp:183-199` |
| HX1 | the one reader: `ValidateSegmentHeader` decodes and refuses a `core_id`, a `segment_no` or a `start_lsn` that is not the one asked for | `log_scanner.cpp:10-33`; declared `include/kds/wal/log_scanner.hpp:67` |
| HX2 | its one caller: `ScanLog`, once a segment, before the body is read | `log_scanner.cpp:120-126` |

The device never decodes a header: it writes the block it is handed
(`src/wal/file_log_device.cpp:112-127`, `:552-556`) and `Open` reads a
file's size only (`:300-317`). `PrepareSegment` can carry a header
(`:344-351`, `:431-441`) and `AdoptPrepared` compares one byte for byte
(`:453-455`); **the stream's one ask is headerless** (`stream.cpp:515`),
so on this tree a header is written only by the creating roll, after the
body is whole (GF census §1, re-read: unchanged).

**The six callers of `ScanLog`, which are every reader of records**
(readers R1 to R7 of GF's census §2.2, each re-read at its call):

| reader | call | what it would be handed under C1 and C2 |
|---|---|---|
| the stream's open | `ScanLogToEnd`, `stream.cpp:218-222` (`log_scanner.cpp:205-211`) | the last segment's header: **the stream must take that segment's seed from it**, to go on appending there |
| analysis | `src/wal/analysis.cpp:200` | each segment's own |
| redo | `src/wal/redo.cpp:629` | each segment's own |
| assertion recovery | `src/exec/assertion_recover.cpp:366` | each segment's own |
| a backup's verification | `src/server/restore.cpp:315`, over `OpenReadOnly` (`:310`) | each segment's own; **the identity it compares against is the backup's, not a mounted volume's** |
| a restore's target scan | `src/server/restore.cpp:693`, over `Open` (`:688`) | the same |

`ScanLog` reads each header before that segment's body (`:120-144`), so a
seed taken from the header inside `ScanLog` reaches the one
`RecordReader` with **no caller's signature changed for C1**. C2's
comparison needs the expected identity at the same place, which no
caller passes today (§3).

**Readers of a segment's bytes that decode nothing** (GF's R8 to R13,
carried): `CutLogAt` (`restore.cpp:95-121`), a backup's copy, the
archiver, a restore's layout, the device's open, the simulator's backup
(`sim/instance.cpp:493-499`, `:526-535`). Each moves or sizes whole files;
none is on R4's list. **R4 names "the archive's verification": no such
decoder exists.** `src/server/wal_archive.cpp` copies a file and compares
it whole with a copy already there (GF's reader R10), so that entry of
R4's list is empty and the list closes on `ScanLog`.

**Tools** `[source-read]`:

| tool | what it reads | under C1 and C2 |
|---|---|---|
| `tools/dh_image_census.py:82-88` | a segment's magic, then each record's 32-byte header by `struct.unpack_from("<IIQQBBHI")`; "the walker validates no CRC" (`:13`) | reads on as it does today: the record's layout does not move and bytes 0 to 39 of the segment's header keep their meaning. Its docstring's sentence on the format (`:7-13`) owes the version. **It is already short of today's format**: it stops at a type above 40 (`:94`) and type 41, `kPackedUndoWrite`, is assigned (`record.hpp:298-299`); not this order's, noted |
| `tools/kds_backup.py:207-220` | an archived segment's file name (lineage and segment number), no byte of it | unchanged |
| `tools/br_drill.py:323-336` (GF) | flips a bit of a backup's `wal/wal-0-0.log`; the restore refuses by the manifest's CRC | unchanged |
| `tools/dh_close.py:170-193` | sizes and counts files under the log's directory | unchanged |
| `tools/mount_cost_benchmark.py:24` | names `ScanLog` in a comment | unchanged |

**Tests that name the codec** (lines matching `EncodeRecord`,
`DecodeRecord`, `RecordReader`, `EncodeSegmentHeader`,
`DecodeSegmentHeader`, `kSegmentFormatVersion` or `ValidateSegmentHeader`,
comments among them; `grep -c` at `1c4edbfe8`): `wal_record_test.cpp` 34, `wal_payload_test.cpp` 9,
`file_log_device_test.cpp` 7, `wal_segment_adopt_test.cpp` 4,
`wal_stream_test.cpp` 4, `memory_log_device_test.cpp` 3,
`assertion_wal_test.cpp`, `file_rig_crash.hpp`,
`sorted_leaf_crash_test.cpp`, `wal_checkpointer_test.cpp` and
`wal_manager_test.cpp` 2 each, and one each in
`assertion_build_test.cpp`, `index_reclaim_job_test.cpp`,
`insert_wal_test.cpp`, `keystone_id_test.cpp`, `undo_log_test.cpp`,
`wal_log_scanner_test.cpp`, `wal_packed_row_test.cpp`,
`wal_shared_stream_test.cpp`: 19 files, 79 lines. **Tests that call
`ScanLog` or `ScanLogToEnd`**: 40 lines in 13 files
(`wal_log_scanner_test.cpp` 19 of them), which change only if the
expected identity is an argument of the scan (§3).

**The one suite that compares a log's bytes**:
`tests/wal_golden_log_test.cpp:220-266`. `LogCrc` reads every segment of
a `SimInstance`'s `MemoryLogDevice` whole, "including the segment headers
and the zeroed tails", and takes one CRC32C over them;
`TheSingleCoreScriptIsDeterministic` asserts two runs agree and
`TheSingleCoreScriptWritesThePinnedBytes` that the answer is
`kGoldenLogCrc` (`:195`, `0x93dd78e9`), "re-pin in the same commit and
say why". `sim/instance.cpp:286-287` keeps the same promise for the
simulated wall clock: "a seeded run - and the golden log - writes the
same bytes every time".

## 3. Where a volume's identity lives today

`[source-read]` `SuperBlockFields` (`include/kds/server/superblock.hpp:337-418`)
at version 43 (`:313`):

| field | what it is | is it the volume's for life? |
|---|---|---|
| `create_time` (`:344`) | unix seconds at `CreateFresh` | kept for life, but two volumes made in one second share it |
| `lineage_id` (`:402-408`) | "names the history this volume's log belongs to", random and never 0 (`DrawLineageId`, `src/server/superblock.cpp:28-33`, over `std::random_device`); drawn at bootstrap (`src/bootstrap/bootstrap.cpp:115`) | **no: `MarkRestoreOwedOn` draws a fresh one** (`restore.cpp:60-62`) **while the restored log directory holds the backup's segments** (reader R11) and, after a cut, an unsealed one the stream goes on appending to (`CutLogAt`, `restore.cpp:95-121`) |
| `restore_backup_id` (`:417`) | nonzero while a restore is owed | no |
| `core_count` (`:398`) | the count last mounted with, not pinned | no |

**So a segment stamped with `lineage_id` would be refused after every
restore, or the rule would be "this lineage or an earlier one of the same
volume", which the superblock keeps no list of.** A backup's log range can
itself span two lineages (a backup taken soon after a restore). The
lineage is a history's name, carried by a backup's manifest
(`expeditor.cpp:1377`, `backup.cpp:373`) and by the archive's file names
(`expeditor.cpp:1387`); it is not the value C2 needs. Nothing else on a
volume is an identity: no uuid, instance id or database id exists under
`src`, `include` or `sim`.

**C2's value `[design]`**: a new field, `volume_id`, 64 bits, random and
never 0, fixed once at `BootstrapDatabase` and **never redrawn**, so the backup's
segments and the restored volume agree by construction. **A restore does
not copy page 0 byte for byte**: `MarkRestoreOwedOn` decodes it, changes
the lineage, the restore id and anchor slot 0, and encodes it again
(`restore.cpp:57-75`), so the id survives a restore only as a member of
`SuperBlockFields` that `Decode` and `Encode` both carry - an obligation
S2's cell pins. It is appended past the superblock's last field, moving
no offset (the pattern of `:515-522`). **The bootstrap takes the value
from its caller**: the server draws it, and the simulator, which runs the
same `BootstrapDatabase` (`sim/instance.cpp:56`, `sim/mc_instance.cpp:68`;
its signature is `include/kds/bootstrap/bootstrap.hpp:83-86`), passes its
own, since the id is in every segment's header and the golden log pins
those bytes (§5). **`kSuperBlockVersion` moves 43 to 44**, which by Q2 (a) and
`CLAUDE.md`'s superblock rule raises `y` at the close.

**What the move buys beside the field** `[source-read]`: R2's two
refusals already exist by the version and need no new code path.

- A volume of version 43 is refused at `Decode` by its version, as every
  earlier format event is (`superblock.hpp:306-312` is the last, FQ's).
- A backup of version 43 is refused at restore by name: the manifest
  carries `superblock_version` (`include/kds/server/backup_manifest.hpp:46`;
  `backup.cpp:370`) and `restore.cpp:499-506` refuses one that is not this
  build's.

Without the move, a version-43 volume would reach this build's log
reader and be refused there by the segment's version
(`record.cpp:263-273`) - also by name, but after the data file was
opened, and only because C1's event raises
`kMinReadableSegmentFormatVersion` to 3 with `kSegmentFormatVersion`
(`record.hpp:464-470`).

**What an identity does not tell apart**: a volume and a restore of it
share `volume_id` by design. A restore refuses a log directory that is
not empty or absent (`restore.cpp:531-536`, GF), so the two never share
one by the engine's doing; an operator who points the original's data
file at the restored copy's log directory is not refused by C2.
`[assumed]` out of KG-512's case, which is "a fresh data file started on a
log directory another instance left"; S1 states it as C2's bound.

**Where the comparison would sit** `[design]`: in `ValidateSegmentHeader`
beside `core_id`'s (`log_scanner.cpp:20-24`), so every scan refuses a
foreign segment as `Corruption` before it reads a record of it. The
expected value must reach `ScanLog`. The mount's readers have the
superblock. **A backup's verification has no page 0**:
`VerifyBackupLog(backup_dir, manifest, ...)` runs at `restore.cpp:510`,
before the data file is chosen (`:515-529`), and on path D page 0 is the
operator's snapshot, outside the backup; the manifest carries
`superblock_version`, `lineage_id` and no identity
(`backup_manifest.hpp:40-50`). So either the manifest gains the id - a
key the parser treats as it treats `torn_pages`, optional, so that an
older backup still parses and is refused by its superblock's version
(`backup_manifest.cpp:293-300` lists the required keys) - or the
verification compares nothing. S1 chooses, and writes how the value
reaches the scan.

## 4. How the device learns the core count at `Open`

It does not. `[source-read]`:

- `FileLogDevice::Open(dir, core_id = 0, segment_size, first_needed)`
  (`include/kds/wal/file_log_device.hpp:89-91`); the mount's call passes
  `wal_dir`, `/*core_id=*/0`, `kDefaultSegmentSize` and the anchor's
  segment (`expeditor.cpp:958-960`). The `core_id` is the stream's name
  on disk and is 0 on every volume this build mounts (one stream for the
  instance); it is not a count.
- The running count is the superblock's `core_count()`, "the running
  count, recorded by bootstrap at every mount", which the same function
  reads for the stream's latch 16 lines on (`expeditor.cpp:970-976`,
  `shared_stream = core_count() > 1`) and which is not pinned
  (`superblock.hpp:387-398`).
- A restore opens the device itself, with no instance and no count
  (`restore.cpp:310`, `:688`).

**C4 as it can be built `[design]`**: one argument more at `Open` - whether
this run may pool - `true` at the mount when `core_count() > 1`, the stream's own predicate, `false`
at every other open (a restore's, a test's by default). Read once, kept
in the object, written nowhere (R6). **P1 runs at every read-write open
whatever the argument says**, which is what makes a mount at one core
after a run at four remove the pool's files (H2, H7).

## 5. The seed's source, and what compares bytes

- **The engine has two random sources today.** `std::random_device`, in
  `DrawLineageId` (`superblock.cpp:28-33`), called at bootstrap
  (`bootstrap.cpp:115`), at a restore (`restore.cpp:60`) and for a
  backup's id (`backup.cpp:113`); and OpenSSL's `RAND_bytes`, for SCRAM's
  salts and nonces (`src/server/scram.cpp:285`, `:293`) and a session's
  identity (`expeditor.cpp:1983`), "the one unguessable-byte source this
  build has" (`expeditor.cpp:32-35`) - **behind `KDS_WITH_TLS`**, so a
  build without TLS does not have it. No `getrandom` and no read of
  `/dev/urandom` exists under `src` or `include`. The log's value cannot
  rest on a source one build option removes, nor on what the host's
  library makes of `std::random_device`, which was not read; `getrandom`
  is the operating system's own and needs neither.
- **The simulator compares replies** ("every reply compared byte for
  byte", `sim/loop.hpp:369`, `sim/loop.cpp:1197`, `:2090`; "same seed,
  same ops, byte for byte" of the workload, `sim/workload.hpp:41`) **and
  one suite compares the log itself** (§2, the golden log).
  `EncodeRecord`'s comment promises "an encoded record must be a pure
  function of its inputs so the simulator can compare streams byte for
  byte" (`record.cpp:120-121`, `record.hpp:381-385`).
- **So a simulated log must be a function of the simulation's inputs**,
  the seed and the identity both. `[design]`, for S1 to write as built:
  **the device draws the seed**, since the device is the object that
  differs between a server and a simulation - `FileLogDevice` from the
  operating system (`getrandom`), refusing the creation if it cannot;
  `MemoryLogDevice` from a generator fixed at its construction. **This is
  a change to C1 ("drawn ... from the operating system's random source")
  and to R3**, not a detail under them: R3 becomes `FileLogDevice`'s
  rule, and the memory device is a test double whose seeds are known by
  design. S1 states it.
- **`kGoldenLogCrc` is re-pinned at S2**, in the commit that moves the
  format, with the reason (the test's own instruction).

## 6. GF's census and proof, re-read at `1c4edbfe8`

`git diff ca4e8125a 1c4edbfe8` (the census's commit) and `git diff
a87902f51 1c4edbfe8` (the proof's), over `src`, `include`, `sim`,
`tools`, `tests`, `contrib`, `scripts` and `CMakeLists.txt`, change:
`CMakeLists.txt`, `include/kds/server/command_dispatcher.hpp`,
`src/server/command_dispatcher.cpp`, `src/exec/step_vm.cpp`,
`tools/gd_census.py`, `tools/gd_s2_m1.py`, and - the census's commit only
- `include/kds/wal/commit_span_log.hpp` and
`tests/commit_wait_spans_test.cpp`. **No file under `src/wal`, no header
under `include/kds/wal` but that one, and nothing under `sim` differs.**

- **One citation moved**: the reader R5's `recovery_torn_tail` is
  `src/server/command_dispatcher.cpp:3241` (census §2.2: `:3220`).
- **Every other `path:line` of the two files stands by the diff.** Those
  this order's proof rests on were re-read in this stage and agree line
  for line: `record.cpp:128-130`, `:135-151`, `:173-222`, `:224-239`;
  `record.hpp:327-341`, `:429-470`; `log_scanner.cpp:10-33`, `:120-126`,
  `:144-199`; `stream.cpp:77-99`, `:174-210`, `:213-232`, `:236-284`,
  `:352-381`, `:383-419`, `:450-519`; `file_log_device.cpp:283-327`,
  `:344-351`, `:379-396`, `:398-445`, `:476-582`, `:584-605`, `:607-634`,
  `:762-802`, `:804-824`, `:833-882`. The lines of `expeditor.cpp`,
  `restore.cpp`, `backup.cpp`, `wal_archive.cpp`, `analysis.cpp`,
  `redo.cpp`, `manager.cpp`, `memory_log_device.cpp` and `sim/` that GF
  cites and this stage did not open are carried, "(GF)".
- **One sentence of GF's census is narrowed**: §1 there says
  "`AdoptPrepared` has no caller in `src`, `include`, `sim` or `tools`".
  The function is defined (`file_log_device.cpp:447-468`); it has no
  caller, which is what the sentence means and what the proof's (i) uses.
- **The order's §1 stands as written**, each line re-read:
  `record.hpp:327-336` and `:338-341`; `record.cpp:224-239` and
  `:215-218`; `file_log_device.hpp:27-33` (carried);
  `log_device.hpp:216-221` (carried). Its `[assumed]` list of readers is
  complete by §2 above.

## 7. What bears on each hypothesis today

| | what the census found |
|---|---|
| H1 | the seed's only path to a reader is the header `ScanLog` already reads first (§2); nothing returns a header's bytes to a client - no `sys` view reads a segment (GF census §2.2, carried), no statement reads a file by a path a client names (`IMPORT STATISTICS` takes its document inline, `src/server/command_dispatcher.cpp:6214-6218`), `DecodeRecord`'s refusals are fixed strings (`record.cpp:137`, `:143`, `:150`), `DecodeSegmentHeader`'s print at most a version (`:243-272`), and `ValidateSegmentHeader`'s print `core_id`, `segment_no` and `start_lsn` (`log_scanner.cpp:21-30`), which S2 must not extend to the seed (R3). **A backup and the archive carry every header**, so a reader of either holds the seeds of segments already written; S1 states what that reader is in the threat model |
| H2 | C1 and C2 touch `record.cpp`, `record.hpp`, `log_scanner.cpp` and `stream.cpp:183-199`, `:213-232`; of the lines GF's lemmas rest on, **(a1)'s step 3** (`EncodeSegmentHeader` zeroes the whole block, `record.cpp:229`) and **(e)'s reader** (`record.cpp:191-221`) are in those files, and S1 re-argues both. C4 touches `Open`, which (b) rests on |
| H3 | the seeded CRC is `Crc32cExtend(state, bytes)` where today's is `Crc32cExtend(0, bytes)` (§1): the same call over the same bytes, the seed's 8 bytes folded once a segment into `state`. Read, not measured; S2 measures |
| H4 to H6 | nothing read here bears on them; they are S4's and S5's |
| H7 | §4: the policy is an argument, and P1 at every open |
| H8 | (a3) of GF's proof §3.3, re-read: a mix that keeps the record's first sector carries the engine's own CRC, and whether it passes does not depend on the seed. S1 owes the statement |

## 8. What the census changes in the plan

1. **Q2**: the superblock moves, 43 to 44, for `volume_id` (§3). By the
   order's own Q2 (a) that raises `y` at the close; the close's tag is
   then a `y` tag and replaces its `z` tag (`CLAUDE.md`, Version
   Management).
2. **R2's refusals of an older volume and an older backup ride the
   superblock's version** (§3); S2's cells pin both, and the segment's
   own version test stays as the backstop for a log read without a
   superblock (a restore's scans).
3. **R4's checklist is `ScanLog` and its six callers** (§2), with no
   decoder of a record outside it; a reader built later (EJ's change
   feed, written and not built) is a seventh caller and gets the seed
   from the same place.
4. **The seed is drawn by the device, and the identity is handed to the
   bootstrap** (§3, §5): a change to C1's and R3's words, which S1
   states.
5. **`kGoldenLogCrc` is re-pinned at S2** (§2, §5), and the manifest
   gains the identity or the backup's verification compares none (§3).
6. **S2's test edits**: 79 lines in 19 files name the codec and 40 lines
   in 13 files call a scan (§2); none is a contract suite of
   `CLAUDE.md`'s list.

## 9. Not done here

- Nothing was run. No log was read back, and §2's claim that no code
  outside the two codecs touches the CRC is a `grep` over `Crc32c`,
  `EncodeRecord`, `DecodeRecord`, `RecordReader`, `EncodeSegmentHeader`,
  `DecodeSegmentHeader` and `kRecordCrc` at `1c4edbfe8`, not a build with
  the functions removed.
- The drivers under `tools/`, `bench/` and `scripts/` were searched for
  a decoder of a segment's bytes (the stage's review): none but §2's
  table. `bench/v3.6.2/archive/gf`'s probes fill pool and segment files
  with zeros and decode nothing.
- The pool's lines in `memory_log_device.cpp` and `sim/` (GF census §7)
  were not re-read; S3 reads them where it builds.
- Whether `std::random_device` on this host's library reads the
  operating system's source was not read; §5 proposes `getrandom` so that
  nothing rests on it.

## 10. The stage's review

`critics-developer`, on the staged file at `1c4edbfe8`, read against the
tree; 17 findings, **all applied, none rejected**. Three were errors of
substance: the golden log's pin was missed and §5 said nothing compares a
log's bytes (now §2, §5 and the result's line 5); a `volume_id` drawn
inside the bootstrap would have broken the simulator's determinism
whatever the device drew (§3); and `RAND_bytes` is a second random
source (§5). The rest: the tests that call a scan were uncounted and the
79 are lines, comments among them (§2); a backup's verification has no
page 0 and the manifest no identity (§3); a restore re-encodes page 0
(§3); FQ's entry, the lines of `crc32c.hpp` and the lineage's two uses
were miscited; the refusals' wording; `kMinReadableSegmentFormatVersion`
moving with the version; two tools; R4's "archive's verification" naming
no decoder; and the device's draw being a change to C1 and R3, not a
detail. The review's own greps confirmed the central claims: two callers
of `EncodeRecord`, one of `DecodeRecord`, one encoder and one decoder of
a header, six callers of `ScanLog`.
