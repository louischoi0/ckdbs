# Work order ED - backup, a second pass: recovery to a time, an incremental backup, a backup that is compressed and encrypted, a snapshot's torn page healed

Status: **CLOSED NARROW 2026-12-01** (workflow mode, runner run
1796083912834, auto gate on; §4a's marks are CLA's proposals adopted under
it; §7's ED-S5 says what is narrow). Written
2026-11-26 on worktree `known-gaps-milestone-orders` from `8274c951`
(`v3.4.17-148-g8274c951e`) on the operator's word of 2026-11-26
(`instructions/v3.5.0/raft-marks-2026-11-26.md` §3). §1's `[source-read]` claims were read at
`8274c951`; the Stage log's at the commit each entry names.

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `docs/spec/backup.md`; `manual/server/backup-restore.md`;
`docs/spec/wal.md` §10; `docs/inflight/known-gaps.md`, "Backup and
restore (BR)", "Power cuts (BS-S4)";
`instructions/v3.0.0/workorder-br-backup-restore.md` (BR §0.2, BR-Q5);
`instructions/v3.4.0/workorder-db-torn-page-healing.md` (DB-Q7 (a)).
**Two entries of the same section are DS's, open on its own branch
today, and not ED's**: the backup tool's authentication and a hung
`archive_command`.

## 0. What ED is

`[source-read]` BR built two backup paths over one restore, a WAL
archive and PITR to an LSN (`CLAUDE.md`, "Backup and restore"). It left
unbuilt, by its §0.2: incremental backup, compression and encryption, an
object-storage target, a parallel copy, concurrent backups, a logical
dump, a streaming standby (KG-142). `[design]` ED takes
the four an operator of a financial system meets first, each a stage
that lands whole, and leaves the rest named.

## 1. The tree as read

`[source-read]` from `docs/inflight/known-gaps.md` at `8274c951`:

- **PITR targets an LSN, not a time** (`:1711`): the commit record
  carries no time (BR-Q5 (b)); an operator notes `SHOW META`'s
  `wal_durable_lsn`.
- **A torn page in a path D copy is refused, not healed** (`:1697`,
  verified at `c802fac9`, DB-Q7 (a)): every data page's CRC32C is
  checked when the backup stops, at `verify` and at the restore's
  layout; since DB the restore's mount would heal one whose image lies
  in `[start, stop]` - "no cell shows it, and relaxing the three checks
  is a successor's".
- **A restore leaks** (`:1706`) - DV's.
- **The copier's rate, chunk, fail-closed reserve and idle hour stay
  `[provisional]`** (`:1739`), each measured at one value.
- **A backup starts a thread after startup, which `sched.md` §9's
  invariant 1 forbids and no document declares** (`:1721`).
- **Restore and PITR over a log of packed images are covered only
  implicitly** (`:167`).

`[source-read]` in the code at `8274c951`: `TXN_COMMIT` has no payload -
"the envelope's" fields are all it carries
(`include/kds/wal/payload.hpp:40`); the manifest is
`include/kds/server/backup_manifest.hpp`; the backup's finish runs on a
thread (`include/kds/server/backup.hpp:87`, `:124`).

## 2. The mechanism `[design]`

1. **Recovery to a time (S1).** Two forms, ED-Q1's: a wall-clock time in
   a record the log already writes at a cadence - the checkpoint's begin
   record - so a time resolves to the last such mark at or before it,
   with the cadence as its stated resolution; or a time in every commit
   record, exact, at a record-format change every commit pays. Either
   way the restore still stops at an LSN, and the time is a way to name
   one.
2. **A snapshot's torn page (S2).** The three checks pass a page whose
   CRC fails **only if** an image or a `PAGE_INIT` of that page lies in
   the backup's own log `[start, stop]`; the manifest records each page
   so passed, and the restore's mount must heal every one or refuse.
3. **Incremental backup (S3).** A backup that names a parent copies the
   pages whose `page_lsn` is above the parent's start, every page of a
   class that carries no LSN or is unlogged, and its own log. A restore
   lays the chain down oldest first and then recovers as today, from the
   last member's start. The free map is not trusted across members: it
   is unlogged, and the restore's recovery repairs it.
4. **Compression and encryption (S4).** Applied by the copier to the
   stream it writes and by the archiver to a segment, recorded in the
   manifest; the checksums the restore verifies are over the plaintext.
   Which algorithm, which library and where a key comes from are the
   operator's (ED-Q4, ED-Q5): CLA proposes a toolchain and never decides
   one.

## 3. Rules

- **ED-R1. A restore opens only on a consistent image at its stop**
  `[quiet-wrong]`: restore stays mount recovery from the backup's start,
  never the copied anchor, and does not open short of the stop. An
  incremental chain with a missing, reordered or foreign member is
  refused by the manifest, never laid down.
- **ED-R2. A page passed with a failed CRC is healed or the restore
  refuses** `[quiet-wrong]`; no torn page is served.
- **ED-R3. An incremental backup misses no changed page** `[quiet-wrong]`:
  ED-S0 lists every page class and, for each, why `page_lsn` above the
  parent's start is a complete test or why the class is copied whole. A
  class it cannot argue is copied whole.
- **ED-R4. A recovery to a time never opens past the time asked**: the
  LSN it resolves to is at or before the last commit known to precede
  it, and the reply names the LSN and the resolution.
- **ED-R5. An encrypted backup's key never appears in an argv, a log
  line, an error or the manifest.**
- **ED-R6. A server that takes no backup pays nothing**; S1's record
  change, if ED-Q1 marks the exact form, is measured on a one-row
  commit.
- **ED-R7. A backup BR's build wrote restores under ED's build.**
- The standing rules, as DT's order lists them.

## 4. Items for the operator (ED-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| ED-Q0 | Is ED opened, and with what scope? | (a) S1-S4; (b) S1 and S2 only; (c) one of them | (a), in the order S2, S1, S3, S4 if a cut is wanted: the cheapest first |
| ED-Q1 | A time's form (BR-Q5 was marked (b), LSN only) | (a) a time in the checkpoint's begin record, resolution the cadence; (b) a time in every commit record; (c) stays LSN only | (a): no record every commit pays for, and a wall clock is not commit order, so an exact time is a weaker promise than it reads |
| ED-Q2 | Does ED-S0 gate S3? | (a) S0 is ED-R3's census; a class with no argument is copied whole, and if more than half a typical volume is such classes S3 is cut. (b) built regardless | (a) |
| ED-Q3 | An incremental chain's depth | (a) bounded, a stated maximum, each member naming its parent's identity; (b) unbounded | (a) |
| ED-Q4 | Compression | (a) a library the operator names, behind one interface; (b) none in ED - a pipe through the operator's own tool, documented; (c) CLA proposes zstd | (b) first, (c) if the operator wants it in the server |
| ED-Q5 | Encryption and its key | (a) AES-256-GCM through the OpenSSL the server already links for TLS, the key read from a file a boot key names; (b) a pipe through the operator's tool, as ED-Q4 (b); (c) none in ED | (b) with ED-Q4 (b), else (a) |
| ED-Q6 | The backup's thread started after startup (`:1721`) | (a) `sched.md` §9 declares it as an exception; (b) the thread is started with the instance and parked | (b) |
| ED-Q7 | The `[provisional]` constants | (a) each measured at three values in the close; (b) left | (a) |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **ED-S0** | ED-R3's census of page classes; the three CRC checks located; what a checkpoint's begin record can carry without a version move; a restore's time measured against the log length it replays | the census in §7; a results file; ED-Q2 read |
| **ED-S1** | Recovery to a time, as ED-Q1 marks | cells: a time between two marks; before the backup's stop (refused); the reply's LSN; the sim's backup cell with a time target |
| **ED-S2** | A snapshot's torn page healed | cells: a torn page with an image in range heals; one without is refused at the stop, at `verify` and at the layout; `io_sweep.py`'s tears over a path D copy |
| **ED-S3** | Incremental backup | cells: a chain of three restores to the same bytes as a full backup at the same stop; a missing member; a page of each class changed between members; PITR over a chain |
| **ED-S4** | Compression and encryption, as marked | cells: a flipped byte refused; a wrong key refused before any page is laid down; ED-R5 |
| **ED-S5** | The close: ED-R6's A/B, the constants (ED-Q7), `backup.md`, the manual, `known-gaps.md` | the operator's word on landing |

## 6. What ED does not do

- No streaming standby (CM is on a branch with no order on `main`), no
  logical dump, no object-storage target, no parallel copy, no
  concurrent backups.
- No change to path B's fence or to what a backup pins.
- Nothing of DS's two entries.

## 4a. Marks

Every mark below is **CLA's proposal, adopted under auto gate (runner run
1796083912834)**, on the operator's standing word for auto gate in that
run; none is the operator's own ruling, and each is reversible by one.

- **ED-Q0 (a)**: S1-S4, in the order's written stage order (S0 .. S5).
- **ED-Q1 (a)** as refined by ED-S0: the time rides in the checkpoint's
  `CHECKPOINT_END` record (not its begin record), and a time resolves to
  the `CHECKPOINT_BEGIN` its run appended; §7's ED-S0 says why.
- **ED-Q2 (a)**: ED-S0's census gates S3; read below, S3 is not cut.
- **ED-Q3 (a)**: a chain is at most 8 incrementals over one full backup
  (`kMaxIncrementalDepth`), each member naming its parent's identity.
- **ED-Q4 (b)** and **ED-Q5 (b)**: no codec and no key in the server;
  compression and encryption are a pipe through the operator's own tool,
  documented in the manual and exercised by S4's cells.
- **ED-Q6 (b)**: the backup's worker thread is started with the instance
  and parked.
- **ED-Q7 (a)**, cut by the measurement budget (`CLAUDE.md`, "A
  measurement has a time budget"): the copier's rate and chunk at three
  values each in the close; the fail-closed reserve and the idle hour are
  not measured (an hour's constant cannot be swept inside a 1-hour close),
  and stay `[provisional]`.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-26

On `known-gaps-milestone-orders` from `8274c951`, on the operator's word.
No stage is opened and no code is written. **Not reviewed**: the
`critics-developer` review was started and stopped before it reported,
so no line reference or reading in this order has a second reader behind
it.

### ED-S0 - census and premise, 2026-12-01

On worktree `wf-ed` from `4f0157ccb` (`v3.5.3-127-g4f0157ccb`), no engine
code; workflow mode, runner run 1796083912834, auto gate on. Every
`[source-read]` below was read at `4f0157ccb`.

**ED-R3's census: is `page_lsn >= parent.start` a complete test?**
`[source-read]` The page classes are `base/common.hpp:48-143`. The logged
ones are the whitelist DB built, `DevicePageStore`'s image predicate
(`src/storage/device_page_store.cpp:2926-2948`): `kHeap`, `kBtreeInternal`,
`kBtreeLeaf`, `kUndo`, `kVarHeap`, `kIndexInternal`, `kIndexLeaf`,
`kCabinBound`, `kAnchor`, `kHeapData`, less page 0, headerless pages and
every page of an unlogged owner or id (`sys.statistics`,
`catalog.cpp:4967`; a fenced index build's tree while it builds). Not
logged: page 0, `kFreeMap`, `kHeaderlessMap`, the Waystone directory's
headerless interiors, `kWaystone`, `kCatalog` (assigned, unused),
`kInvalid` (a created frame not yet formatted, or never written), and the
unlogged owners' pages.

For a logged class the argument is DB-S0's census
(`instructions/v3.4.0/workorder-db-torn-page-healing.md` §7, "What held"): every page-changing
record is appended under the hold that changed the page and stamps its
`page_lsn`, and no page byte is written through a read fetch. Then a page
whose bytes changed after the parent's `D` carries `page_lsn >= D`
(`>=`, not `>`: a record may sit at `D` itself). **But DB-S0 names the
exceptions that log after release**: the fenced index build's tree and the
online build's root are written and then imaged, and DB-S0 also notes that
"an unstamped PAGE_INIT is logged at 0". A page written by such a site and
not written again can carry a `page_lsn` below the parent's start while its
bytes are newer than the parent's copy; `page_lsn` alone is not a complete
test, so **ED-R3 is not argued for every logged-class page from
`page_lsn`**.

`[design]` So S3's test is not `page_lsn` alone. Every member of a chain
stores the CRC32C of every page it read (`kds.crc`, 4 bytes a page, 0.05% of
the volume); an incremental copies a page when **any** of: its id is at or
past the parent's capacity; its CRC32C differs from the parent's entry; its
`page_lsn >= parent.start`; its type is not in the logged whitelist or it
is page 0. A page is skipped only when its bytes hash as the parent's did
**and** its stamp says no record touched it since the parent's start, so a
miss needs both an unlogged change and a CRC32C collision on that page. The
restore then checks the assembled volume page by page against the last
member's `kds.crc` before it marks anything, so a chain that does not
reproduce what the last member read is refused (ED-R1).

**ED-Q2 read**: the classes copied whole by type are page 0, the maps (one
map page per 65,536 pages), Waystone trails and directories (opted
patterns only) and the `sys.statistics` chain - well under half a typical
volume, so S3 is not cut.

**The three CRC checks** `[source-read]`: one walk, `WalkDataFile`
(`src/server/restore.cpp`), reached from STOP's finish (`RunFinish`,
`VerifyDataFilePages`, `src/server/backup.cpp`), from `--verify-backup`
(`src/server/main.cpp`, `VerifyDataFilePages`) and from the layout
(`PrepareRestoredVolume` -> `ForgetUnwrittenPages`). Redo heals a torn page
with a whole-page record (`FULL_PAGE_IMAGE`, `PACKED_PAGE_IMAGE`, each page
of a `BTREE_SPLIT`, `PAGE_INIT`; `src/wal/redo.cpp:415-505`), poisons one
whose first record in range is not whole-page, and refuses the mount with
any page still poisoned (`redo.cpp:614`). A torn page no record in range
names is left as it is and refused at its first read by its checksum. S2's
pass set is therefore those four record kinds, and S2 adds a check after
the restore's mount that every passed page now reads whole.

**What a checkpoint record can carry without a version move**
`[source-read]`: `CHECKPOINT_END`'s decoder checks `in.size() >= needed`
(`CheckInputSize`, `src/wal/payload.cpp:38`), not equality (not every
decoder does: `BTREE_SPLIT`'s checks an exact size, `payload.cpp:619`), so a
trailing field on it (fixed 8 bytes, `payload.hpp:589`) costs no record
kind and no superblock move; at `4f0157ccb` no production code decodes the
end record at all (redo skips it), so an older build is untouched by the
longer record, and a BR-era log (an 8-byte END) restores under ED's build
(ED-R7). `CHECKPOINT_BEGIN` is variable (two counted tables) and would take
a trailing field the same way, but **the end record is the right carrier**:
a wall time read just before a record is appended can be older than a
commit another core appends ahead of that record, so a mark's time does not
bound the records before **its own** LSN. Checkpoint runs are one at a time
for the instance (`wal::CheckpointGate`, `CLAUDE.md` WAL row), so a run's
`CHECKPOINT_END` time is read after its `CHECKPOINT_BEGIN` was appended, and
every record below that begin was appended before the time was read. A time
`T` therefore resolves to the begin LSN of the last run whose end time is
`<= T` (scanning in log order and stopping at the first end time `> T`, so a
wall clock stepped back cannot carry the cut past an earlier later-timed
mark), and the cut there keeps only records appended before a clock read
`<= T` (ED-R4). The resolution is the checkpoint cadence
(`checkpoint_interval_ms`).

**A restore's time against the log it replays**: measured in the close
(`bench/v3.5.3/ed-close-...`), with the copier's constants, on the
release build; S0 builds no rig of its own, to stay inside the stage's
measurement budget - recorded here as cut from S0, not dropped.

**ED-S0 landed** at `c3e6ff71f` (docs only). Its review was folded into
ED-S1's `critics-developer` pass, which read the census against the code:
two claims were corrected (not every decoder reads `>=` its size -
`BTREE_SPLIT`'s is exact; no production code decodes `CHECKPOINT_END`, so
"an older build ignores the field" is true trivially), the conclusions
stand. The base suite at `4f0157ccb`: 5,632 of 5,633 passed; the one
failure, `KwpLoadServerTest.ALoadSessionOutlivesTheLifetimeCeilingThatEndsATextTransaction`,
ran while CLA rebuilt `kds_server` in the same tree and passed alone
(1,007 ms) and in every later suite - a contaminated run, not a reading of
the base.

### ED-S1 - recovery to a time, 2026-12-01

On `wf-ed`, `0fa951e3c` and the review's fixes at `c2ca693f0`.

- **Built** (B14a): `CHECKPOINT_END` carries a trailing Unix-microsecond
  wall time read before the append (`wal/payload.hpp`,
  `wal/checkpointer.cpp`); `--restore-target-time` /
  `RestoreRequest::target_time_us` reads every archived segment and cuts at
  the `CHECKPOINT_BEGIN` of the last run whose end time is at or before the
  time, stopping at the first later mark (`TimeMarks`,
  `server/restore.cpp`); `ParseTargetTime` takes UTC ISO-8601 or Unix
  seconds. The simulation's checkpoints read a fixed wall clock
  (`SimWallTimeUs`), so seeded runs and the golden log stay
  byte-deterministic; the golden log is re-pinned (`0xf47ec65c`), every end
  8 bytes longer.
- **Cells**: `PointInTimeTest.ARestoreToATimeEndsAtTheLastMarkAtOrBeforeIt`
  (a time between two marks restores rows 1-20 of 30, the cut above the
  stop and the mark's time named; a time whose mark is inside `[start,
  stop]` refused `InvalidArgument`; a time before every mark `NotFound`;
  two targets `InvalidArgument`; nothing left laid out),
  `PointInTimeTest.ATargetTimeParsesUtcAndUnixSecondsAndRefusesTheRest`,
  `WalPayloadTest.CheckpointEndCarriesAWallTimeAndReadsAPreEdEndAsNone`
  (ED-R7: an 8-byte end reads as no mark).
- **Cut**: the order's "the sim's backup cell with a time target". The
  simulation's backup image carries no log past its stop and the harness
  has no archive, so a time target there could only exercise the refusal;
  building an archive into the harness is beyond the stage. Recorded as
  not built (CLA's decision under auto gate).
- **Review** (`critics-developer`): checkpoint runs are serialized in every
  production path (`CheckpointGate` for the cadence, the startup thread for
  the mount's, after the cores are joined for shutdown's); a busy END retry
  reads the clock again. Two bugs, fixed: an END later than the time with
  no begin paired to it did not stop the scan (a stepped-back clock could
  carry the cut past it); `--restore-target-time 0` parsed to the "no
  target" value and restored to the stop - a 0 result is now refused.
  Taken: wiring a fixed clock into the sim (its proposal 1, which also
  fixed the golden log's determinism the suite caught). **Rejected**: one
  `SealAndArchive` for the LSN test's two inline recipes (it would change a
  landed test's pad rows for 16 lines); a shared `WallTimeUs()` helper
  (one test line); inlining `stopped_by_mark` (it names the condition).
- **Suite**: at `0fa951e3c` 5,634 of 5,636 - the two `WalGoldenLog` cells,
  fixed as above; **at `c2ca693f0` 5,636 of 5,636 passed** (`ctest -LE
  bs-nightly -j4`). Overhead not measured; measured at the milestone's
  close (ED-R6 names a one-row commit; the change adds 8 bytes to a
  checkpoint record, not to a commit).

### ED-S2 - a snapshot's torn page healed, 2026-12-01

On `wf-ed`, `fad0b5fb9` and the review's fixes at `8cfa6b68d`.

- **Built** (B9b): `VerifyBackupLog` collects every page a whole-page
  record in `[start, stop)` rebuilds (`FULL_PAGE_IMAGE`,
  `PACKED_PAGE_IMAGE`, each page of a `BTREE_SPLIT`, `PAGE_INIT` - redo's
  heals); the three checks pass a page that fails its CRC32C only when it
  is in that set, never a map page; STOP copies the log before it checks
  the data file and names the passed pages in the manifest (`torn_pages`,
  optional); `--verify-backup` and the layout compute the same set; the
  layout returns the pages, and `kds_server --restore-from` reads each from
  the data file after the mount (`CheckTornPagesHealed`), exiting naming one
  still torn.
- **Cells**: `PageChecksumTest.ASnapshotTornOnAPageItsLogRebuildsIsHealedByTheRestore`
  (a snapshot torn on a leaf updated after START: STOP's backup is `done`
  with `torn_pages` naming the leaf, the library `verify` passes it with the
  log and refuses it without, the layout returns it, the mount heals it,
  every row and the update are there, the page reads whole; the same tear on
  a page the log does not rebuild is refused at the layout naming it, nothing
  left), `PageChecksumTest.APassedTornPageStillTornAfterTheMountIsRefused`.
  The existing refusals (`ASnapshotWithATornPageFailsTheBackupByName`,
  `AnExternalSnapshotWithATornPageIsRefusedAtRestore`) stand unchanged.
- **Cut**: "`io_sweep.py`'s tears over a path D copy". The sweep drives
  `ckdbs-sim`, whose backup is path B's form and has no snapshot to tear;
  a path D mode in the harness is beyond the stage. Recorded as not built
  (CLA's decision under auto gate).
- **Review** (`critics-developer`): the pass set is exactly redo's - redo
  keeps no per-page filter below the scan start, a torn page is re-created
  at `page_lsn` 0 by `CreateOverTorn` so its whole-page record applies, a
  partial record first poisons it and the end of redo refuses a page still
  poisoned; page 0 is never imaged and `MarkRestoreOwedOn` checks it first.
  One bug, fixed: `--verify-backup` did not pass the log's set, so it
  refused a backup STOP had accepted. Taken: one name (`torn_pages`) for
  the set, one data-file block in STOP's finish. **Rejected**: inlining
  `ForgetUnwrittenPages` (`restore.hpp` documents it by that name);
  excluding page 0 inside the walk (the store's rule and the owed mark's
  check already cover it). **Unverified**, both in the safe direction (a
  valid restore refused, never a torn page served): a healed page freed
  during the mount before the completion checkpoint writes it, and a
  concurrent page write torn under the post-mount `pread`. **Not added**:
  a CLI cell for `--verify-backup` over a torn backup, a whole-page record
  only at or past the stop, the poison-then-heal path through the layout.
- **Suite**: at `fad0b5fb9` 5,637 of 5,638 -
  `CheckpointDataSyncTest.TheRunParksWhileItsDataSyncIsHeld` failed once
  under `-j4` (no output kept), passed 200 of 200 alone and on `ctest
  --rerun-failed`; S2 touches no checkpoint code. It gets a
  `known-gaps.md` entry at the close. **At `8cfa6b68d` 5,638 of 5,638
  passed.** Overhead: none on a server that takes no backup (the change is
  in the backup's finish and the restore).

### ED-S3 - incremental backup, 2026-12-01

On `wf-ed`, `03a298580`, and the review's fixes in `a10563f14`.

- **Built** (B15-B17, `server/backup_chain.{hpp,cpp}`): every path B backup
  carries `kds.crc`, the CRC32C of every page of its copy; `BACKUP COPY TO
  '<dir>' INCREMENTAL FROM '<parent>'` writes a sparse `kds.db` of the pages
  `MustCopyPage` names - id past the parent's table, CRC32C differs, page 0,
  not all zeros and of an unlogged type, `page_lsn` at or past the parent's
  start, or failing its own checksum - and lists them in `kds.pages`, STOP's
  map images among them; manifest format 2 names the chain depth (at most
  8) and the parent's identity. `--restore-incremental` names the chain
  oldest first; `CheckChain` refuses a missing, reordered or foreign member
  or a chain headed by an incremental before anything is read further;
  `AssembleChain` lays the pages over the base's copy and checks every page
  against the last member's table; the rest is the last member's restore.
  `storage::IsLoggedPageType` is the one list of logged types, which
  `DevicePageStore::ImagedClass` now asks.
- **Hypothesis and check** (ED-S0): `page_lsn >= parent.start` alone was
  the order's test; DB-S0's census names sites that log after release, so
  it was refuted as complete before S3 was built, and the CRC32C diff was
  added, with the assembled volume checked page by page against the last
  member's read.
- **Cells**: `IncrementalBackupTest.AChainOfThreeRestoresToTheLastStopAndARogueChainIsRefused`
  (a full backup and two incrementals over a btree, a heap with an index
  and spilled values changed between members and during each copy, and a
  relation created past the parent's capacity: the chain restores every row
  to the last stop, PITR `latest` over the chain to the archive's end, the
  first incremental writes under a quarter of its pages; `inc1` missing,
  the two reordered, and a chain headed by an incremental are refused,
  nothing laid out; and, from the review, a path D backup after the chain
  reads as depth 0).
- **Review** (`critics-developer`): the chain restores the bytes a full
  backup at the last window would, short of a CRC32C collision; the
  `page_lsn` bound is right at the parent's start (every change below it was
  on disk before the parent's read); the table matches the copy through
  STOP's tail, its map images and a retried STOP. Two bugs, fixed: the
  parent was never cleared, so a path D backup after an incremental wrote a
  format-2 manifest a restore refuses; the parent's files were read and
  verified under the backup's mutex, stalling `BACKUP STATUS` and the
  recycler - now read unlocked and the backup re-checked after. Taken: its
  open item 1, a page failing its own checksum is copied (the incremental's
  finish then refuses it as a full backup's would); the format refusal's
  wording. **Rejected**: verifying only the parent's `kds.crc` at COPY
  (changes B16's contract for a reactor-time saving; recorded in KG-477);
  moving `Fd`/`PreadAll` beside `PwriteAll` and exporting `HasFile` (about
  30 lines across two files, no behaviour); folding the chain's CRC pass
  into `WalkDataFile` (one read of the volume a chain restore, cross-module).
- **Suite**: at `03a298580` 5,639 of 5,639 passed; at `a10563f14` (the
  fixes, with S4) 5,641 of 5,641 passed.

### ED-S4 - compression and encryption, 2026-12-01

In `a10563f14` (with S3's fixes) and the review's doc fix after it.

- **Built, as marked** (ED-Q4 (b), ED-Q5 (b)): nothing in the server - no
  codec, no key. `manual/server/backup-restore.md` section 4a documents
  the pipe (a backup through `zstd` and `age` after `last_outcome=done`;
  the archive through `archive_command`), the three rules (an authenticated
  cipher, the key in a file never an argument, `--verify-backup` on the
  plain copy), and `backup.md` §5 states it. ED-R5 holds by construction:
  `kds_server` never receives a key.
- **Cells**: `WalArchiverTest.AnArchiveCommandMayPipeASegmentThroughTheOperatorsCompressor`
  (gzip; skipped where the host has none) and
  `BaseBackupTest.ABackupGarbledInTheOperatorsPipeIsRefusedBeforeAnythingIsLaidOut`
  (a wrong key's output or a damaged pipe: a garbage data file refused
  `Corruption` by the manifest, a garbage manifest by its own checksum,
  nothing laid out). "A flipped byte refused" is BR's
  `ARestoreRefusesATargetThatHoldsDataAndFilesTheManifestDoesNotName`.
- **Review** (`critics-developer`): correct; one false claim fixed - an
  archived segment is in no manifest, so a garbled one is caught by its
  records' CRC32C during the layout, which is then taken back. Taken: the
  gzip skip, a dead line. The headerless Waystone interiors fail
  `VerifyPageChecksum` by design, so every incremental copies them
  (advisory, rebuilt at every mount) - accepted.
- **Suite**: at `a10563f14` 5,641 of 5,641 passed; the review's doc fix
  and the two test cleanups after it are covered by the close's suite.

### ED-S5 - the close, 2026-12-01: closed narrow

On `wf-ed`; `origin/dev` merged at `c449e6d57` (it brought
`scripts/bs/sim-forever.{sh,md}`); the measurement committed at
`b55079668`.

- **Suite**: at `c449e6d57`, the merged tree with every stage's fixes,
  5,641 of 5,641 passed (`ctest -LE bs-nightly -j4`).
- **Measurement** (`bench/v3.5.3/results-ed-close-v3.5.3-136-ga10563f14.md`,
  `ck-tester`; A `v3.5.3-127-g4f0157ccb`, B `v3.5.3-136-ga10563f14`,
  release, interleaved, three rounds, one core, pinned to CPUs 0-7).
  ED-R6: select-pk 10K -0.2 % throughput, -0.3 % server CPU a statement - a
  null; update-lit +8 % and insert (the one-row commit) -11 %
  throughput / +11 % CPU, each **unresolved**: their rounds carry both signs
  (insert A 9.8K / 12.4K / 13.2K, B 11.0K / 8.0K / 12.3K) and update-lit
  spread 2.4x within one binary, the clients sharing the server's CPUs.
  ED adds no instruction to a commit's path (8 bytes to each
  `CHECKPOINT_END`, one a checkpoint); CLA reads no regression, and states
  the insert figure as not resolved by this run rather than as a pass. A
  restore's time against its log, B only: 87 MB of log in 0.39 s, 869 MB in
  13.6 s (median of three; the long runs spread 58 %) - a tenfold log took
  35x. The driver's pressure cell met the engine's documented
  `ResourceExhausted` refusal on A at 2,048 frames in round 2 and was
  dropped; no figure of it is reported.
- **Cut**: the copier's rate and chunk at three values (ED-Q7 (a) as
  marked, cut to fit), the fail-closed reserve and the idle hour; four
  cores, delete, the recovery cell, the row-set sweep; the stages' cuts
  above (the sim's time cell, `io_sweep.py` over a path D copy); ED-Q6 (b)
  is marked and not built. All of it is KG-477 (and KG-150 stands).
- **Why narrow**: the four stages landed whole with their reviews applied
  and every suite green, but the order's cells above are not all built, the
  constants are not measured, and the write cells of the A/B are not
  resolved.
- **Known gaps**: KG-143 and KG-145 retired; KG-142 restated; KG-476 (a
  checkpoint cell that failed once under load) and KG-477 added.
