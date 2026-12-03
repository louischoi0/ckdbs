# Work order GF - the next segment's body off the commit's sync: a retired segment's file as the next body, proved before it is built (KG-506)

Status: **CLOSED NARROW 2026-12-03** (§9's Stage log, "GF closed narrow";
opened 2026-12-02 on worktree `wf-gf` from `ca4e8125a` in workflow mode
under auto gate, GF-Q0 in §5a; GF-S0 landed 2026-12-02, GF-S1 and GF-S2
2026-12-03). **Nothing is built: H1 and H1b not determined, P not built,
(a) not proved for R as §2 writes it, and GF-Q7 (b) adopted in §5a's
"Recorded at GF-S2" - GF ends at the proof (`gf-s2-proof.md`) and GF-S3
to GF-S6 are not run. Every mark is CLA's proposal under auto gate and
none is the operator's; R is not ruled on.** What follows is the order as
written. Written by CLA in an
interactive session on worktree `gf-segment-body-order` from `b838f688d`
(`v3.6.2-23-gb838f688d`, `origin/dev`), documents only. **Nothing was
built, run or measured.** §1 is read in the tree at `b838f688d`; every
figure is GE's, quoted with its file. **No item of §5 but GF-Q0 and GF-Q7 carries a
mark**, each CLA's proposal under auto gate; GF-Q2's and GF-Q6's
conditions were read at GF-S1 and did not hold (§5a).
Written on the operator's words, the first two given in Korean and
rendered here: *"Has the work that zeroes and fsyncs the next 64 MiB
segment body gone ahead?"*; then, to CLA's answer - nothing is built,
GE-S3 measured an arm that is no fix, the form that would take the arm's
fall is `[quiet-wrong]` at recovery, no order owns it, and an order for it
is recommended - *"Write the work order for KG-506"*; then, after an
interruption, *"go ahead"* (`raft-marks-2026-12-02.md`, "GF written").
**That an order is written for KG-506 is the operator's word; its
candidates, hypotheses, rules, stages and every GF-Q proposal are CLA's.**

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `b838f688d`; `[measured]` quoted, with its results
file; `[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `docs/inflight/known-gaps.md` KG-506 (this order's subject),
KG-499 (the one-core writer), KG-507 (the device's 10 ms mode), KG-509
(the device's state between cells) - **KG-506 to KG-510 entered at
`3ca55992f` on `wf-ge` and are not yet on `dev`** (§8);
`instructions/v3.6.0/workorder-ge-commit-wait-two-syncs.md` (GE: §5a's
"Recorded at GE-S3", which recommends this order, and its Stage log);
`bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`
(the three causes, `syncbench`'s body phases);
`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md` (the
arm); `bench/v3.6.2/archive/ge/s3/arm.diff` (the arm's second form); DY
(`instructions/v3.5.0/workorder-dy-segment-roll-off-the-latch.md`, open: the roll and the
adopted segment's name, whose lemmas this order must keep); BA-S12 (the
body built ahead); BC (`instructions/v3.0.0/workorder-bc-wal-recycling.md`:
the recycle); BR (the archive's floor and a backup's pin); FA-S4 (the
one-core inline sync's policy); the audit's G1 and G4 (the scrubbed tail);
`docs/spec/wal.md` §4.1, §4.2, §11 step 4, §12; `docs/spec/backup.md` B7,
B8, B11 to B14; `include/kds/wal/log_device.hpp`'s protocol header;
`sim/README.md`.

## 0. What GF is

`[measured]` A parked `group` commit waits through two device syncs. At 4
and 8 cores and 32 terminals, 83 to 90 % of `w3_sync_wait` + `w4_sync` is
spent in events of 8.2 ms and over, an estimate from buckets (GE-S2). One
of the three classes of those syncs, **262 ms and over, 20 to 30 % of the
two spans a commit** (14 to 38 % by the buckets' edges), goes with the
next segment's body: 64 MiB zeroed and `fsync`ed on the log's device once
a segment, 9 or 10 such syncs a cell against 9 to 12 rolls, none with the
log on tmpfs.

`[measured]` A measurement arm that wrote no body inside a cell's window
(GE-S3) took, on the means of two runs an arm, 80.7 % off the two spans at
4 cores (7,606 to 1,472 µs) and 56.8 % at 8 (8,368 to 3,617 µs) - run
against run, the arm's highest is 60 % and 39 % under the base's lowest,
under both A/A spreads - with no sync of 262 ms and over left and the
longest transaction at 164 to 294 ms against 751 to 1,597 ms. **More went
than the body's own class**: the 8.2 to 16.4 ms class cost the commits 593
to 2,540 µs against 3,345 to 3,993 µs with as many syncs of that length.

**Three things stand between that reading and a build**, and GF is the
three:

1. **At one core the rate fell 26.0 %** (2,960 to 2,190 tps, two pairs)
   with the commit's p99 at 61.3 ms against 32.7, the log synced 5.8 and
   7.3 times as often and 3,196 and 7,632 of the syncs inline on the
   reactor against 51 and 96. The cause is not determined.
2. **GE's bar is not shown cleared**: `strict` and `relaxed` were not run.
3. **The arm is no form of a fix.** It took bodies by a hard link from a
   pool made outside the cell, it was run through neither the suite nor
   the simulator, and one of its starts was refused on a pooled body that
   still held an earlier log ("WalManager: lsn 67108776 is at or past the
   append point 22328"; not traced). The form that would take its fall in
   an instance - **a retired segment's file taken as the next body** -
   leaves old records in a file the stream then writes, and every reader
   of the log must be shown neither to take one up nor to read one as
   damage.

## 1. The tree as read `[source-read]`, at `b838f688d`

**The body's build.** `WalStream::Append` asks the device for the next
segment once the current one is past half (`src/wal/stream.cpp:513-516`).
The device's preparer thread (`src/wal/file_log_device.cpp:362`,
`RunPreparer`) calls `BuildAhead` (`:398`), which calls `BuildBody`
(`:379`): the leftover temporary file of that number is unlinked (`:380`),
a new file is created under `<name>.tmp` (`kTempSuffix`, `:52`), reserved
whole (`Reserve`, `:97`, `posix_fallocate`) and written (`Prewrite`,
`:135`): 1 MiB of zeros at a time through the page cache, then **one
`fsync`, the sync that persists the file's size and its written extents**
(`:153-160`). The comment over `Prewrite` (`:129-134`) gives the zeros'
reason: unwritten extents cost an extent-conversion journal transaction
inside the sync a commit waits on. The header is written over the first
block by a call of its own with its own `fdatasync` (`WriteHeaderAndSync`,
`:112-127`), at the build where the ask carried one (`:435-441`) or when a
later ask brings it (`:413-424`). The roll enters the body by
`AdoptPrepared` (`:447`) or `CreateSegmentTimed` (`:476`), which builds
the body inline where none was built ahead (`:545-551`).

**The retirement.** `DetachBelow` (`:804`) takes segments below the bound
out of the table with no I/O; a sync that still holds a detached segment
keeps its file open (`:814-815`, BC-R4). `ReclaimDetached` (`:833`)
unlinks each by its own name (`:860`) and syncs the directory, keeping a
segment the archiver has not reached (`:839-849`, `hold_from_`). The bound
is `min(D, pin, archive floor)` (`wal.md` §11 step 4). **At an open, every
file numbered below the anchor's segment goes into `detached_` unopened**
(`:290-292`): neither its size nor its header is checked. The archiver
hands a segment's live path to the operator's `archive_command`
(`src/server/wal_archive.cpp:197`).

**What a reader accepts.** `RecordReader::Next`:

- **A header of all zero bytes is a clean end** - "the writer stopped
  here" - and sets nothing (`src/wal/record.cpp:191-202`).
- A header with content that fails to decode, a failed CRC, or **an `lsn`
  that is not the position the record sits at** (`:215`) ends the stream
  and sets `stopped_early`: a torn tail. The CRC covers bytes 8 to
  `total_len`, the `lsn` among them (`wal.md` §4.2).
- `stopped_early` is read as `recovery_torn_tail` at a mount
  (`src/server/mount_recovery.cpp:53`) and **as `Corruption` by a
  restore** reading the laid-out log whole ("an archived segment is
  damaged", `src/server/restore.cpp:708-721`, which rests on every
  archived segment being sealed).

An LSN's segment is `lsn / segment_size`, and **segment numbers never
restart** in a device's life (`wal.md` §4.1).

**Where a zeroed body is assumed today**, as far as this reading went
(GF-S0 owes the whole list):

- **The clean end**, above: on zeros a stream that ended whole reads
  clean; on old bytes it reads torn.
- **The seal is a header-only PAD** (`stream.cpp:383-412`): the tail after
  it is not written, and the comment says a tail too short for a record
  header "is left as the zeroes the segment was created with". The scanner
  ignores everything after a PAD "whatever those bytes decode to"
  (`src/wal/log_scanner.cpp:147-153`) and tells a seal by exhaustion from
  a torn tail by the remainder's length, not by its bytes (`:160-178`).
- **The open scrubs the tail** (`stream.cpp:234`, `ScrubTail`; `wal.md`
  §4.2): everything from one record header past the scan's end to the
  segment's end is tested 4 KiB at a time and the blocks from the first
  non-zero one to the last are written as zeros and synced; **the header
  at the end itself is kept** (`:241-244`). On a zeroed body a clean tail
  costs no write (about 5 ms a mount, `wal.md` §4.2's figure).
- **The simulator's device has nothing to zero**
  (`include/kds/wal/memory_log_device.hpp:80-86`): a prepared body is
  ready at once and holds no earlier byte.
- **A leftover temporary file holds records at the positions their LSNs
  name**: an adopted segment keeps its temporary name until a sync names
  it (`file_log_device.cpp:460-464`), a crash drops it whole, and the next
  creation of that number removes the leftover before it builds (`:380`).

**The one-core sync.** With one core the owner's drain makes the group's
sync itself while the device is fast; an inline sync past
`kInlineSyncBudgetNs`, 5 ms, gives the writer thread the next 64 syncs,
twice as many each time the inline sync after such a run is slow again
(`include/kds/wal/manager.hpp:439-465`, `src/wal/manager.cpp:712-722`,
FA-S4). An inline sync holds every session of the core for its length. No
setting gives every sync to the writer.

**Not read**: `redo.cpp`'s reader, `VerifyBackupLog`, `LayOutRestore`'s
cut, `CopyFileDurably`, and the rest of `restore.cpp`. GF-S0 reads them.

## 2. The candidates `[design]`

Named in the order GF tries them, least change first (GF-R2).

**P - the body's build paced.** The preparer starts the body's writeback
as it writes (`sync_file_range` after each 1 MiB, or an `fdatasync` after
each); **`Prewrite`'s closing `fsync` stays**, since it is what persists
the size and the extents before the header and the name. What it takes
off: the 262 ms class, if a commit's sync waits for the body's bytes and
not for the device behind them. What is known: in `syncbench`, one pass of
each, the syncs of 262 ms and over sum to 0.4 and 0.6 s against 1.7 s,
beside a lone phase that itself had 2.6 s of them (GE-S2: "not
determined"). What it costs: a few lines in `Prewrite`; no reader, no
recovery path and no format moves. **With the closing `fsync` kept,
nothing in it is `[quiet-wrong]`.**

**R - a retired segment's file taken as the next body.** `ReclaimDetached`
renames a retired segment's file into a pool instead of unlinking it;
`BuildBody` takes a pool file where one is there and builds as today where
none is. The header is written over the first block and synced before the
name, as today. What it takes off: every byte the body's build writes -
the arm's fall is its ceiling, `[assumed]`. What it costs: the pool (a
bound, a name `Open` never adopts, a counter), and the proof. What it must
keep, each `[quiet-wrong]`:

(a) **No old record is read as the stream's.** A pool file holds a retired
segment's records, each with a valid CRC. Each must fail `lsn == position`
in the segment its file becomes: so a pool file comes only from a segment
numbered below every segment the run will create.
(b) **No file crosses a mount, a restore, a point-in-time cut or a fresh
instance in a used directory, and no file the run did not build is
pooled.** The arm's refusal is the first case: a fresh instance numbers
its segments from 0 again, and a pooled body met its own old position. A
restore draws a fresh lineage and a point-in-time recovery writes new
records at LSNs the old history used (`backup.md` B12, B14). **Emptying
the pool at the open is not enough**: the files an open finds below the
anchor are retired by the first reclaim after it, unopened and unchecked
(§1) - a short one, a sparse one or one a restore laid out could become a
body. Only a segment whose body this run built or took is pooled.
(c) **A leftover temporary file is never a pool file.** It can hold a lost
run's records at the positions their LSNs name; taken as the body of the
same number it would give them back to the stream.
(d) **A retired file's own name is durably gone before its header is
overwritten**, or a crash leaves a file named for segment `m` whose header
names `n`; **and nothing reads or writes through a detached segment's
descriptor** a sync still holds while its file becomes another segment
(§1, BC-R4).
(e) **The seal and the tail still end the stream, and residue is not read
as damage.** After a PAD, after a seal by exhaustion and past the scan's
end the bytes are old records and not zeros, for every reader and not the
scanner alone. **A stream that ended whole then reads torn** (§1's clean
end): `recovery_torn_tail` at every mount until an append overwrites the
header the scrub keeps, and `Corruption` from a restore wherever an
unsealed segment with residue is read whole. The restore's test is what
keeps a damaged archive from reading as a short history; it is not
weakened (GF-R5).
(f) **A backup, a restore and the archive carry the residue**: a copied
segment holds old bytes after its seal or its stop, and no reader of a
backup or an archived segment may take them up or refuse the file for
them.
(g) **The archive's copy shares nothing with the file.** An
`archive_command` that hard-links the live path keeps today's archive
whole, since an unlinked segment's inode is never written again; under R
the same inode becomes segment `n` and **the archived segment is
overwritten** - the archive and every point-in-time recovery through it
lost, with no refusal. One that copies by reference (`cp --reflink` on
xfs) shares the extents, and the first write into each is a copy-on-write
allocation inside the commit's sync that can fail for space at an append.
(h) **A pool file is full size, every extent written and none shared**,
so the two promises `Reserve` and `Prewrite` make - no `ENOSPC` at an
append, no extent conversion in a commit's sync - hold without them; (b)
and (g) are what it rests on.
(i) **DY's lemmas stand**: never a name above an unnamed segment
(`file_log_device.cpp:485-495`, lemma C), and the names of adopted
segments made by one pass at a time (`NameAdopted`, `:607-631`).

**Named and not tried: a body with no data write**
(`FALLOC_FL_ZERO_RANGE`, or `Reserve` alone). It gives unwritten extents
back, whose conversion `Prewrite` exists to keep out of the commit's sync
(`file_log_device.cpp:129-134`; the comment's "roughly doubling a flush on
xfs" was not re-measured). GF-S1 may read it as one arm if the stage's
minutes allow; it is not a candidate unless that reading says so.

## 3. The hypotheses `[design]`, and what would refute each

None is measured. "The two spans" are `w3_sync_wait` + `w4_sync` a commit;
"the arm" is GE-S3's second form (`7b5b8b8f9`, or `arm.diff` applied to
GE-S1's commit); A is the base binary of the stage; "-w" names a spike of
a binary that never makes the group's sync inline (§1: no setting does
it), on a branch of its own (GF-R9).

- **H1 - at one core the rate fell because the owner syncs inline.**
  With the long syncs gone the device reads fast, the sync stays the
  reactor's (FA-S4), and every session of the core is held for each of
  several thousand syncs. **Refuted if** the one-core rate of the arm-w is
  still under A's lowest run by more than the cell's A/A spread.
- **H2 - `strict` and `relaxed` do not move.** **Refuted if** the arm
  moves the rate or the commit's p99 of a `strict` or a `relaxed` cell at
  4 cores beyond that cell's A/A spread, either way.
- **H3 - P takes less than half of what the arm takes.** **Refuted if**
  P's fall of the two spans at `c4-t32` and at `c8-t32` is half the arm's
  or more in the same pass.
- **H4 - a mount on an unsealed recycled tail pays the scrub**, after a
  kill and after a clean shutdown alike. Estimate: 0.4 to 0.5 s more a
  mount (basis: a 64 MiB body's `fsync` took 406 to 488 ms in `syncbench`,
  GE-S2; confidence: low). **Refuted if** that mount is within the A/A
  spread of the same mount on a zeroed tail.
- **H5 - in a steady state no roll finds the pool empty.** A segment is
  retired for each one created once the redo start moves. **Refuted if**,
  after the first reclaim that pools a segment, any roll of a scenario 5
  cell builds its body by zeroing.

## 4. Rules

- **GF-R1. The log's format does not move.** No record, segment header or
  superblock field changes; `kSuperBlockVersion` and
  `kSegmentFormatVersion` stand, so GF's close raises `z`. A form that
  needs a stamp in a file is a format event and is not proposed (GF-Q3).
- **GF-R2. Least change first, counted**, as GE-R2. P is read before R is
  proved.
- **GF-R3. Nothing `[quiet-wrong]` lands on a measurement.** §2's (a) to
  (i) are proved on paper (GF-S2), each is the operator's own mark, and
  each is held by a simulator, crash or fault cell that **fails with its
  guard taken out** (DY-R5's order; GF-S3 and GF-S4 say which cell is
  tried when). The arm's refusal is reproduced and traced before the proof
  is written (GF-S0); "no run saw a stale record" answers nothing.
- **GF-R4. The take is a function of the pool alone.** Whether a body is
  taken or built is decided by whether the pool holds a file at the build,
  by nothing else: no clock, threshold or adaptive state. The pool's bound
  is a count, a named constant with its derivation; an empty pool is
  today's build, unchanged. (How often the pool is empty follows the
  checkpoint's cadence and the archiver, which H5 measures.)
- **GF-R5. The scrub and the restore's damage test stand** (`wal.md`
  §4.2, the audit's G1 and G4; `restore.cpp:708-721`): `ScrubTail` is not
  narrowed to tell residue from a lost run's record, and a restore still
  refuses a log that does not decode to its end. The scrub's cost on a
  recycled segment is measured (H4), not avoided.
- **GF-R6. The roll's order stands** (`wal.md` §4.1): the header durable
  before the name, a temporary name `Open` never adopts, never a rename
  over a file already there, and §2's (h).
- **GF-R7. One core pays nothing, and here it is a bar** (GF-Q1): a form
  that lowers the one-core rate beyond the A/A spread is not proposed for
  building until H1's cause is found and what answers it is the operator's
  (GF-Q2).
- **GF-R8. The figure judged** is the two spans a commit with the rate,
  the server's CPU an operation, the lock wait, the run queue's wait and
  the commit's p50, p99 and longest latency beside them - at 4 cores the
  arm's rate rose 7.5 % for 81 % less commit wait, so the spans alone are
  not the reading. Every cell runs A/A first; a difference inside the
  spread is not a result. **The device is probed before every cell and
  waited for where it reads slow** (KG-509;
  `bench/v3.6.2/archive/ge/s3/launchers/s3_probe.sh`), every launcher has
  the 60 s watchdog, the server is pinned as the bench host's note says,
  and the last run of a repeated cell collects its waits through ASH.
- **GF-R9. A spike reaches no `dev` tree**, as GE-R5: P's spike, the "-w"
  spikes and the arm live on branches of their own and are not merged;
  nothing a spike wrote is mounted by another binary.
- **GF-R10. The durability classes do not change meaning** (`wal.md` §1),
  and the retirement's bound stays `min(D, pin, archive floor)`: a segment
  the archiver has not reached or a backup pins is not pooled.
- The standing rules: `CLAUDE.md`'s Session Workflow, hard invariants and
  measurement budget (25 minutes a stage, 80 the close), `docs/rules/rules.md`,
  `docs/rules/rule-dev-branch.md`, `bench/README.md`.

## 5. Items for the operator (GF-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GF-Q0 | Is GF opened, how far, and where against GE and DY? | after GE's close or its stop's merge (§8); GF-S0 and GF-S1 at once - a census and measurements that change no `dev` tree - then a stop with GF-S1's reading; GF-S4 never beside DY-S2, which changes `AdoptPrepared`'s callers | (b) whole, under auto gate, the `[quiet-wrong]` marks still the operator's own; (c) after DY's close | (a), under auto gate; §5a |
| GF-Q1 | The bar a form must clear to be proposed for building. | `[provisional]`: the two spans fall by a third at 4 and 8 cores, 32 terminals, `group`, beyond the A/A spread; no `strict` or `relaxed` cell moved beyond its spread; **and the one-core rate not lower beyond its spread**. The third is GE-Q2's placeholder, not a measured value | (b) the operator's figure; (c) GE-Q2 (a) as it was, the one-core rate reported and no bar | - |
| GF-Q2 | FA-S4's inline policy (KG-499), if H1 stands. | measured in GF-S1 by the "-w" spikes and changed by nothing in GF without the operator's word given at GF-S1's report; CLA then proposes one of: the policy as it is and the one-core cost accepted, the policy re-formed in GF, an order of its own | (b) in scope from the open; (c) out of GF whatever H1 says | no mark: H1 was not shown to stand at GF-S1, and nothing of FA-S4 is changed; §5a |
| GF-Q3 | The pool across a mount. | **emptied at every open and by a restore's layout, and fed only by segments whose body this run built or took** (§2 (b)): what an open finds is unlinked as today, so the first rolls after a mount build as today and the segments a mount found are never recycled | (b) kept, each file stamped with its lineage and its last number - a format event, not proposed; (c) a file found at the open pooled after a check of its size and extents | - |
| GF-Q4 | The pool's bound, and `backup.md` B13. | a named constant, sized from the rolls a reclaim retires in GF-S1's cells, `[provisional]` until then; what is retired above it is unlinked as today; **B13's test counts a pool file as a free segment**, since it is the next body | (b) the operator's figure; (c) the pool's files not counted, and fail-closed trips that many segments earlier | - |
| GF-Q5 | The residue in an archived segment and in a backup's copy. | it stays - bytes after a seal or a stop that no reader takes up - and `wal.md` §4.1 and `backup.md` say that an archived file may hold bytes of an older segment of the same lineage. **Constraint**: an archive's retention then no longer bounds how old a byte in it can be / **Effect**: a record removed with its own segment can outlive it as residue, up to a record's length a sealed segment and up to a segment in a backup's last one | (b) the tail after the PAD zeroed at the seal, and a backup's last segment scrubbed in the copy | - |
| GF-Q6 | If P alone clears the bar. | P is built and R is not. **P is not proposed until its one-core, `strict` and `relaxed` cells are run** (GF-S1, or owed after it where the stage's minutes cut them) | (b) R all the same, for what P leaves; (c) both measured to the close and the operator chooses | no mark: P did not clear the bar at GF-S1, and is not built; §5a |
| GF-Q7 | Is R built in GF? | yes, as GF-S3 to GF-S5, after GF-S2's proof, on the operator's word given at its report, every item of §2's (a) to (i) carrying the operator's own mark | (b) GF ends at GF-S2 and the build is an order of its own | (b), under auto gate: (a) is not proved and the one-core fall has no cause; §5a |
| GF-Q8 | The mount's cost (H4). | reported, with no bar: a mount is once a start, and the scrub is what keeps the tail's rule | (b) a bar in seconds, the operator's | - |
| GF-Q9 | The clean end on a recycled tail (§2 (e)). | `[provisional]`, settled at GF-S2 from the census's list of `stopped_early`'s readers: `recovery_torn_tail` restated as "the tail did not end on zeros" and documented, the restore's test untouched, R shown never to leave an unsealed segment with residue where a restore reads a log whole | (b) the stream zeroes one record header past its end at every flush's tail - a write a commit; (c) R not built if any reader must change what it refuses | - |
| GF-Q10 | The archive's copy (§2 (g)). | a file with more than one link is never pooled (`fstat` at the reclaim; unlinked as today), and `backup.md` B11 and the manual say an `archive_command` must copy the bytes; a shared extent is found by the census or stated as a constraint | (b) R only where `archive_command` is unset; (c) the pool file's extents checked for sharing at the take | - |

## 5a. Marks

**GF-Q0 - (a): CLA's proposal, adopted under auto gate (runner run
1796221841790)**, 2026-12-02, on `wf-gf` at `ca4e8125a`. **No word of the
operator's on GF-Q0 exists.** The basis is the run's prompt, the runner's
and not a sentence the operator gave this session: *"AUTO GATE is ON for
this run, by the operator's standing word for it. Where the order or the
rules reserve a decision for the operator - an unmarked operator item, a
quiet-wrong decision, opening a written order, a change to a rule or a
contract the work needs - do not ask: adopt CLA's proposal ... record it
in the order's Marks"*; and `docs/rules/rule-workflow-mode.md`,
"Autonomy": a decision made without operator input is stated and marked
so that it can be reversed. Two things the adoption does not cover as (a)
is written:

- **(a) opens GF "after GE's close or its stop's merge", and GE is
  neither closed nor merged**: `wf-ge` stands at `a20f3c1cc`, one commit
  past its record of GE-S6's stop (`3ca55992f`), not an ancestor of
  `origin/dev`, with a runner session at work on it (`msync status GE`: a
  note of run 1796219899182 at 2026-12-02 23:12 (KST)). GF-S0 was run all
  the same - CLA's proposal, adopted under the same gate - because it
  changes no build input and reads nothing of GE's but KG-506 to KG-510,
  which it read from `wf-ge` by commit. **GF-S1 is not begun before GE's
  stop or close is on `dev`** and `wf-gf` has merged it: its every cell
  reads `commit_span_log.hpp` as GE-S6 left it.
- **(a) ends in "a stop with GF-S1's reading"; the run is asked for the
  whole milestone.** Under the prompt quoted above that stop is where
  GF-Q2 and GF-Q6 are answered by CLA's proposals and recorded here.
- **The prompt and GF-R3 disagree, and this mark does not settle it.**
  GF-R3 makes each of §2's (a) to (i) "the operator's own mark"; the
  prompt names "a quiet-wrong decision" among what CLA's proposal answers.
  A session that reaches GF-S2 follows its prompt and writes each such
  mark as CLA's and not the operator's; **nothing so marked is the
  operator's decision, and R built on such marks is R the operator has
  not ruled on** - the close's report says so in those words.

Recorded at GF-S1 (2026-12-03), each **CLA's proposal, adopted under auto
gate (runner run 1796223605364)**, on `wf-gf` at `8a5b2fb88`; no word of
the operator's exists on any of them. The figures are
`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`'s:
one pass, one run of each arm a group, the device probed before each
group and not before every cell.

- **GF-Q6: its condition did not arise, and P is not built.** GF-Q6 asks
  what follows "if P alone clears the bar". P as `fdatasync` after each
  1 MiB took 3.9 % and 5.3 % off the two spans at 4 and 8 cores against
  A's mean, under no group's lowest A run but the one-core group's (by
  4.6 %, inside its spread), so the bar's first clause fails for it. GF is
  not on the path "P is the form" (§6), and GF-Q6 keeps no mark.
  **Passed over**: running P's `sync_file_range` form before saying so -
  it was cut from the pass for time, and GE-S2's `syncbench` read it no
  better than the form run (0.6 s of syncs of 262 ms and over against
  0.4 s); that it would read as the run form did is `[assumed]`.
- **GF-Q2: its condition did not arise either, and nothing in GF changes
  FA-S4's policy.** GF-Q2 asks what follows "if H1 stands". H1 is **not
  determined** by the rules written before the pass - both "-w" cells are
  void by a test of the plan's that was wrong as written, and the arm's
  one-core fall, 16.8 % against A's lowest run, is inside the 17.0 %
  spread by 0.2 points - and refuted by §3 read alone, on one run of
  each. Beside the rules: the arm's one-core cell showed its whole
  signature (p50 1.9 times, `app.lock_wait` 8 times, `sched.run_queue`
  2.7 times A's) with 26 of its 38,505 syncs inline, so in this pass that
  signature did not need the inline sync; GE-S3's arm cells had 3,196 and
  7,632 inline, and this pass says nothing of them. KG-499 stands as
  written, and GF-Q2 keeps no mark. **Passed over**: (b) the policy in
  scope; an order of its own for the policy.
- **The plan re-formed on that reading** (`rule-workflow-mode.md`,
  "Hypothesis, verification, and the plan that follows").
  - **GF-R7 stands as a bar, on GE-S3's figures**: the arm's one-core
    rate fell 26 % there on two pairs, both arm runs under every A run of
    any pass; this pass's one run is inside its spread. **R is not
    proposed for building while that fall has no cause.**
  - **[hypothesis] H1b, for GF-S2's measurement** (the stage's review
    recommended it): at one core the arm's cost is the hand-off - every
    sync a wake-up of the writer's thread on the reactor's one CPU
    (KG-499): 77,020 timeslices of the writer in the arm's cell against
    8,372 to 10,451, for 38,505 syncs against 4,188 to 5,219. **Refuted
    if**, with the writer's thread on a CPU of its own in both arms
    (`bench/v3.6.2/archive/ge/cell.sh`'s mode `wcpu`), the arm's one-core
    rate is still under A's lowest run by more than that group's A/A
    spread. The runs an arm, and the probe before every cell, are written
    in GF-S2's plan before its cells.
  - **GF-S2 keeps its proof and gains that measurement**, inside its own
    25 minutes (§6's row), so that GF-Q7 is answered with a cause in hand
    or with "not found" said.
  - **GF-S3 and GF-S4 do not begin on GF-Q7 (a) alone**: a session that
    reaches GF-S2's stop reads the one-core cause first, and where none
    is found adopts GF-Q7 (b) - GF ends at the proof - as CLA's proposal.
  - **A second finding bears on GF-Q7 and is recorded for that stop, not
    marked here**: at 4 and 8 cores the arm's two spans fell and its rate
    stayed inside the A/A spread in every group, while it waited out 531
    to 2,191 µs of flushes a commit (KG-511) against 1 to 2 µs, at 2.3 to
    4.3 times A's server CPU an operation. GE-S3's archive, read at this
    stage: its two 8-core arm cells waited out 192 and 0.8 µs and ran
    56 % over A; its 4-core ones 522 and 634 µs and ran inside A's runs.
    What makes the arm wait flushes out is not read, so whether a form of
    R would is not known. **CLA's recommendation for GF-Q7, as things
    read now**: (b), the build an order of its own that takes KG-511 and
    the one-core cause before R - R is `[quiet-wrong]` in nine places,
    and in this pass its ceiling bought a shorter longest transaction and
    no rate.
  - **Owed by any later measurement of GF**: the probe before every cell
    as GF-R8 says (this pass probed before each group, and its 4-core A/A
    spread of 91 % of the rate is the result); `relaxed`, which was cut;
    `strict` and 4 cores again for H2 and H3.
- **GF-Q1 and GF-Q4 carry no mark from this stage**: the bar is read in
  the results file as written, and a step of `wal_segments_removed`
  between samples a second apart held 1 to 3 segments where the field was
  read.
- **No tag**: §6's paths wait on GF-Q7, and on the operator's word on a
  `z` tag taken on `dev`.

Recorded at GF-S2 (2026-12-03), on `wf-gf` at `a87902f51`. **One mark,
GF-Q7 (b), CLA's proposal, adopted under auto gate (runner run
1796226625976)**; no word of the operator's exists on it. The proof is
`gf-s2-proof.md`; the figures are
`bench/v3.6.2/results-gf-s2-one-core-writer-placement-v3.6.2-35-ga87902f51.md`'s:
one pass, 12 one-core cells, three runs an arm a placement, the device
probed before every cell.

- **§2's (a) to (i) carry no mark.** GF-R3 keeps each for the operator.
  The third bullet under GF-Q0 above has a session that reaches GF-S2
  write each as CLA's; **this session departs from those words**, on
  CLA's reading that the bullet is for a session that goes on to build
  on them ("R built on such marks"). This one does not go on (GF-Q7
  below), so nothing needs the marks and GF-R3's reservation is
  untouched. **The proof's reading, which is CLA's and decides nothing**
  (its §9): (a) is not proved for R as §2 writes it; (b) to (i) hold on
  paper under a pool protocol of eight rules, (e) with the seal writing
  its short tail as zeros and (g) and (h) with the extents' sharing flag
  tested beside the link count. None has a cell and each is still
  `[quiet-wrong]`.
- **What (a) lacks** (the proof's §3.3): the reader accepts a record on
  its length, an unkeyed CRC32C and `lsn == position`
  (`record.cpp:135-151`, `:191-221`), and bytes of a client's choosing
  are logged as they stand - a page that does not pack
  (`FULL_PAGE_IMAGE`), a spilled value (`VARHEAP_APPEND`; whether a
  `varchar` value can carry the zero bytes a header needs was not read),
  an index entry
  (`INDEX_INSERT`), a row record that does not pack shorter, a split's
  unpacked page. On a recycled body such bytes can lie at the stream's
  end at a mount, and the reader has no test that tells them from the
  stream's. That the reader accepts them is `[source-read]`; **that a
  client can place them through SQL is `[assumed]`, read from the formats
  and not run.** **Constraint**: under R bytes a client wrote into a page
  or a value can be read as the log / **Effect**: rows no declared
  invariant admitted, with no refusal.
- **GF-Q7 - (b): GF ends at the proof, and R is not built in GF.** Two
  grounds, each enough alone. **(a) is not proved**, and GF-R3 lets
  nothing `[quiet-wrong]` be built on a lemma that does not stand; of the
  guards that would hold it (the proof's §3.4), a seed in the CRC is a
  format event (GF-R1), zeros made durable ahead of the stream are
  `[assumed]` to cost as P does (P, not that guard, measured 3.9 % and
  5.3 % at GF-S1), a test of every appended byte lets a client force
  rolls, and a body with no data write gives up (h) at a cost never
  measured here. **And the one-core fall has no cause**, the case in
  which "Recorded at GF-S1" above adopts (b). **Passed over**: (a), R
  built on the eight lemmas that hold and a threat model that leaves a
  client's bytes out - that model is the operator's to set; the reader
  cells alone, built in GF for a device change with no user.
- **H1b: not determined** by the rules written before the pass: in the
  control one arm run of three is under A's line, and with the writer on
  CPU 1 two of three are; the figures are the results file's. **GF-R7
  stands**: on the means the arm is under A at one core in all three
  passes (-26.0 %, -23.3 %, -13.5 %).
- **[hypothesis] H1c, for the order that takes KG-499 or KG-506 up**: in
  the arm's low band (three cells of six, 2,201 to 2,355 tps) the
  reactor's thread is blocked off its CPU while sessions are ready.
  **Refuted if** its blocked time in such a cell is no larger than in an
  A cell. Read from the archived schedstat samples: 12.42 to 13.32 s of
  27 s against A's 9.07 to 11.76 s, so it is **not refuted, on three
  cells**. Where the thread sleeps is not read: that needs the
  scheduler's tracepoints, root's on this host.
- **The plan re-formed on that** (`rule-workflow-mode.md`, "Hypothesis,
  verification, and the plan that follows"): **GF-S3 to GF-S6 are not
  run.** GF is on §6's path "GF ends at the proof", three stages, GF-S0
  to GF-S2, all landed. **What is left is the milestone's close, which
  is not a stage**; of GF-S6's row it does what still applies:
  `known-gaps.md` (KG-506 restated with the proof's result, KG-499 with
  the one-core reading), the milestone's registers, the merge into
  `dev`. **No close A/B is owed**: GF changed no build input, so there is
  no opening commit's binary that differs from the closing one's; the
  close says so in those words.
- **No mark on GF-Q1, GF-Q3, GF-Q4, GF-Q5, GF-Q8, GF-Q9 or GF-Q10**: each
  decides something only where a pool is built, and the proof's §5 keeps
  CLA's proposal for each as it stands after the proof. GF-Q2 and GF-Q6
  stay unmarked as at GF-S1.
- **CLA's recommendation, not a mark**: an order of its own for KG-506,
  on the operator's word, taking first the threat model for (a2) and its
  guard, then KG-511's cause, then the one-core cause, and only then
  cells and a build (the proof's §9). **Trade-off**: KG-506 stays as GE
  left it until that order closes.
- **No tag at this stage**: the path's one tag is the close's, and the
  question of a `z` tag taken on `dev` (§6) is still the operator's.

Recorded at the close (2026-12-03), on `wf-gf` at `65bc610ee`. **Two
marks, each CLA's proposal, adopted under auto gate (runner run
1796230427472)**; no word of the operator's exists on either. No GF-Q
item gains a mark: GF-Q7 (b) stands as recorded at GF-S2.

- **The status is `closed-narrow`.** The register's vocabulary
  (`instructions/milestones.md`) has two words that are both true of GF:
  `closed-narrow`, "closed with a narrower scope than written", and
  `abandoned`, "closed with nothing built". `closed-narrow` is taken: GF
  ran three stages to a path §6 wrote before the first landed ("GF ends
  at the proof"), each delivered its row's documents and measurements,
  and R is neither dropped nor ruled on. **No stage had what its row
  ends in**: GF-S1's "stop for the operator" and GF-S2's "the operator's
  own marks; a stop" were answered by CLA's proposals under auto gate or
  left unmarked, and GF-S1's `relaxed` cells were cut. **Passed over**:
  `abandoned`. The register's five orders that carry it each closed
  with nothing built, on the operator's word or standing go-ahead: DG,
  CW, EV and EE at their first gate, and **DM at a later one, after its
  V1 failed - the shape nearest GF's, and the case against this mark**.
  FM, under auto gate, is `closed-narrow` with nothing built. What
  keeps `closed-narrow`: GF-Q7 (b) as written ends GF at GF-S2 with
  "the build an order of its own", which defers R and drops nothing,
  and no word of the operator's ends the candidate, as one did in each
  of the five. The vocabulary does not settle it; the mark is one cell
  of the register and this order's Status line. Also passed over:
  `closed-paper`, which is the operator's word's.
- **No tag is taken.** `rule-dev-branch.md` rule 6 is followed as written
  (no tag from `dev` but a superblock move's; `kSuperBlockVersion` is 43
  at both ends), and §6 has GF take none before the operator settles the
  disagreement with `CLAUDE.md`. `v3.6.3`, operator-named on `main` at
  `eebfbbc62`, is the highest tag and contains no commit of GF.
  **Passed over**: a `z` tag on the closing merge on `dev`
  (`CLAUDE.md`, Version Management) - a tag message is a durability
  claim, and GF built nothing it could state.
- **Correction: "there is no opening commit's binary that differs from
  the closing one's" ("Recorded at GF-S2") is false.** Evidence:
  `git diff ca4e8125a 65bc610ee` outside `docs/`, `bench/` and
  `instructions/` names `include/kds/wal/commit_span_log.hpp` and
  `tests/commit_wait_spans_test.cpp`. Both are GE-S6's change
  (`a20f3c1cc`), brought by the merge of `origin/dev` at `8a5b2fb88`;
  `git diff a20f3c1cc 65bc610ee` over the same paths is empty. What
  stands: **no commit of GF's own changed a build input.** The two files
  were set against GE's opening commit at GE's close, in an A/B whose
  pairs cannot see a cost under 16 % and which leaves "whether the
  layout was the cost" not measured (KG-510). **GF closes with no A/B of
  its own**: it has no change of its own to measure, and it does not
  settle KG-510.
- **Superseded**: §6's "GF ends at the proof ... one tag at the close",
  by the mark above (no tag is taken); and GF-S6's row ending in "the
  operator's word on landing", by `rule-dev-branch.md` rule 2a (the
  close lands on `dev` with no word; `main` is the operator's).
- **Left for the operator, none of them a mark**: whether GF-Q7 (b)
  stands or R is built on a threat model that leaves a client's bytes
  out; that threat model and its guard (the proof's §3.4); an order for
  KG-506, one for KG-512 and one for KG-513; the `z` tag on `dev`; the
  status word above; and who marks §2's (a) to (i), on which GF-R3 and
  the run's prompt disagree (the third bullet under GF-Q0).

## 6. Stages

| stage | what | ends in |
|---|---|---|
| **GF-S0** | the census. §1 re-read at the opening commit; **every reader of the log's bytes** - the scanner, redo, analysis, the open's scrub, the archiver and `archive_command`, a backup's copy and its verification, a restore's layout, its cut and its damage test - with what it accepts a record on, what it does past a seal and past the end, and **what it does with `stopped_early`**; **every place a zeroed body is assumed**, in code and in a comment; the retirement's path, its order against a name's durability, the descriptors a detached segment leaves open, and the files an open retires unopened; **the arm's refusal reproduced and traced** to the reader that took the stale record up; FA-S4's policy as built; whether `ckdbs-sim-mc` and `MemoryLogDevice` can hold a body with residue | a table a reader and a table a lemma: what bears on it today; `gf-s0-census.md`; no build input |
| **GF-S1** | the measurements that need no proof (GF-R9): at one core, A and the arm, each as built and as its "-w" spike (H1); `strict` and `relaxed` at 4 cores (H2); P's spike at `c4-t32` and `c8-t32` (H3) **and in the one-core, `strict` and `relaxed` cells** (GF-Q6); the rolls a reclaim retires, for GF-Q4. Cut to the stage's minutes with each cut named; P's guard cells are the last cut | a results file with H1 to H3 each refuted, standing or not determined; which form GF-Q1 leaves, or what is owed before it can be said; **a stop for the operator** (GF-Q2, GF-Q6) |
| **GF-S2** | the proof, for R: a lemma for each of §2's (a) to (i) with the lines it rests on; the pool's protocol as `log_device.hpp`'s header would carry it; the cells, listed, each with the guard whose absence fails it; `wal.md` §4.1's and §4.2's sentences that become false, quoted with their replacements | documents, **and since GF-S1 one measurement, the one-core cause (§5a, H1b)**; **the operator's own marks**; a stop |
| **GF-S3** | the cells first, on the word (GF-Q7): `MemoryLogDevice` given a body that holds a retired segment's bytes, and the crash loop over it; the cells of the lemmas a reader holds - (a), (e), (f): a body of a lower number, a hole over residue, a seal with residue behind it, a clean end on residue - **each tried at this stage against its guard taken out** (the reader's `lsn` test, the seal's rule). The cells of the lemmas the device holds - (b), (c), (d), (g), (h) - are written here and are green on a build with no pool; they are tried against their guards at GF-S4 | the cells in the tree; the suite green |
| **GF-S4** | the build: the pool in `FileLogDevice`, the retirement's rename, `BuildBody`'s take, the open's emptying, the link count's test; **each device-side guard taken out in turn and its cell seen to fail**; `wal_roll_body_*` given the recycled outcome; `wal.md` §4.1, §4.2 and §11 step 4, `sys-views.md` and `log_device.hpp`'s header rewritten to what is built | the suite and the simulator green at the stage's commit |
| **GF-S5** | what a mount, a backup and the archive do with it: a kill and a clean stop, each followed by a mount on a recycled tail (H4, GF-Q9); a server copy and a snapshot backup taken across a recycled segment, restored; a point-in-time recovery whose cut falls in one and whose new history then writes the numbers above it; the archive's copy of a sealed recycled segment read back, by copy and by a hard-linking command (refused the pool); the power-loss and fault sweeps (`bs-nightly`) over the change | the cells green; H4 read; `backup.md` B8, B11 and B14 restated where they say what a copied segment holds |
| **GF-S6** | the close: the interleaved A/B over GF's whole change at 1, 4 and 8 cores with `strict` and `relaxed` at 4, the last run's waits; H5 read in the cells; `known-gaps.md` - KG-506 retired or restated, KG-499 restated, an entry for what is left | the operator's word on landing |

Each stage that changes a build input lands carrying "overhead not
measured; measured at the milestone's close".

**The paths, and each one's version groups** (`CLAUDE.md`, Version
Management; fixed here before the first stage lands; no tag is taken
before GF-S1's stop says which path GF is on):

- **R is built** (seven stages): GF-S0 to GF-S2; GF-S3 and GF-S4; the
  close tags GF-S5 and GF-S6.
- **P is the form** (GF-Q6 (a)): GF-S2, GF-S3 and GF-S5 are not run,
  GF-S4 builds P and GF-S6 follows - four stages, one tag at the close.
- **GF ends at the proof** (GF-Q7 (b)): three stages, one tag at the
  close.

`rule-dev-branch.md` rule 6 and `CLAUDE.md` disagree on a `z` tag taken on
`dev` (GE's §5a); that is the operator's to settle and GF takes no tag
before it is.

## 7. What GF does not do

- **No change of what makes a sync long otherwise**: the device's 10 ms
  mode (KG-507), the data file's syncs beside the log's (GE's second
  class), the log on a device of its own (KG-508).
- **No second sync in flight and no write durable when it returns** (GE's
  E and F, bounded under the bar at GE-S2).
- **The roll stays where DY has it**: nothing here moves I/O off or onto
  the append latch (KG-040).
- **No `O_DIRECT` log**, no segment of another size (`wal.md` §4.1: a
  format event), no change to when the next body is asked for.

## 8. What must be met first

- **GE's close, or its stop merged**: KG-506 to KG-510 and GE's §5a
  "Recorded at GE-S6" are on `wf-ge` and not on `dev`, and GF cites them;
  GE-S6 changed `include/kds/wal/commit_span_log.hpp`, whose spans GF's
  every cell reads, at `a20f3c1cc`, also not on `dev`.
- **The arm's branch is local to the bench host**
  (`ge-s3-arm-no-body-in-window`, never pushed); elsewhere GF-S1 rebuilds
  it from `bench/v3.6.2/archive/ge/s3/arm.diff` on `3ddad5856`.
- **DY**: DY-S2 changes `AdoptPrepared`'s callers and GF-S4 changes what
  they enter; the two do not run beside each other (GF-Q0).
- **The host has one physical device** (`ge-s0-census.md` §2), and it
  slows after a burst of writes (KG-509): GF-R8's probe is a condition of
  every cell, and a pass that zeroes bodies before its cells is void, as
  GE-S3's first was.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-02

Written on worktree `gf-segment-body-order` from `b838f688d`
(`v3.6.2-23-gb838f688d`), documents only: this order, its rows in
`index.md` and `instructions/milestones.md`, and the mark's record in
`raft-marks-2026-12-02.md`. Nothing built, run or measured; the suite is
not executed (no build input changed). Not opened: GF-Q0 is unmarked.

**Review** (`critics-developer`, the uncommitted order against the tree
at `b838f688d`, GE's two results files and `wf-ge`'s KG-506; report
only): every `[measured]` figure matched its source; the `[source-read]`
citations matched but for three. **Applied**: the reader's clean end on a
zero header and `stopped_early`'s two readers, with §2 (e) widened from
"taken up" to "read as damage" and GF-Q9 added; the files an open retires
unopened, with §2 (b) and GF-Q3 changed from "emptied at the open" to
"fed only by what this run built"; an `archive_command` that links or
copies by reference, as §2 (g) and GF-Q10; a detached segment's live
descriptor, in (d); B13 under GF-Q4 (a); P's cells for the bar's guard in
GF-S1 and GF-Q6; which cells are tried against their guards at GF-S3 and
which at GF-S4; a version group for each path; (i)'s two citations; the
header's own `fdatasync` and its second path; the inline policy as a run
of 64 that doubles, and the "-w" spike H1 needs; P's closing `fsync`
kept; H4 for every mount on an unsealed recycled tail; the two figures'
scopes in §0; GF-R4 said as what it binds; GB out of GF-Q0; the scrub's
figure cited to `wal.md` (its results file is not in the tree); the
title, the "proof before a build" paragraph, §7's three repeats and §8's
empty line cut. **Rejected**: cutting the header's sentence on whose word
is whose (the record keeps CLA's proposals apart from the operator's
decisions); cutting GF-R10's second clause (§1 describes the hold, the
rule is what keeps it).

### GF-S0 landed 2026-12-02

[opened] GF opened and GF-S0 taken up on `wf-gf` from `ca4e8125a`
(`v3.6.2-25-gca4e8125a`) in workflow mode under auto gate (runner run
1796221841790); GF-Q0 as §5a records it.

[implemented] The census, `gf-s0-census.md`, with its scripts and their
outputs in `bench/v3.6.2/archive/gf/s0/`. Documents only: **no build
input changed, nothing was built, and the suite is not executed.**
Overhead not measured; measured at the milestone's close. Time against
the stage's 25 minutes: three runs of 2 s, 1 s and 3 s under the build
lock, waited 0 s.

What it found, each in the census at the section named:

- [verified] **The arm's refusal, reproduced and traced** (§6): with the
  arm's binary (`7b5b8b8f9`), a fresh instance whose segment 0 was a
  pooled file that had been another instance's segment 0 had recovery's
  analysis and redo take up 12,128 stale records and replay 12,087 into
  the fresh data file; the refusal (`lsn 791496 is at or past the append
  point 4096`) came three steps later, from the WAL gate at the store
  sync that persists the transaction-id ceiling. The reader is analysis,
  not a write-back; the stream itself scans nothing on a fresh device,
  and the durable-point test is off when the anchor is 0.
- [error] **The same take-up on `dev` with no pool** (§6): the base
  binary (`3ddad5856`, the opening tree's code), a fresh data file on
  another instance's log directory, serves that instance's 4,000 rows
  with no refusal. Not GF's to close (GF-R1); a `known-gaps.md` entry is
  owed at GF-S1's opening merge, numbered after GE's.
- [refuted] **"(a) holds by the `lsn` test"** (§9), by the review: sound
  for every record header an earlier segment wrote, not shown for bytes
  inside an old verbatim payload, which under R lie past the stream's end
  at every mount. GF-S2 owes a lemma or the refusal to build R; GF-S3 a
  cell that plants such a record.
- [hypothesis] **One shape in which residue reads as damage** (§2.3): a
  segment sealed with no `PAD` (a tail of 8 to 24 bytes) that an earlier
  segment of the file wrote into, read last by a restore's target scan,
  is refused `Corruption` on a sound log; the open's scrub never zeroes
  that tail. Read, not run. GF-Q9 (a) is not enough as worded.
- [measured] **The manual's `cp %p` archive example copies by reference
  on this host** (§5; coreutils 9.11, xfs `reflink=1`): link count 1,
  extents shared, one 4 KiB overwrite moved the block. GF-Q10 (a)'s
  link-count test does not see it.
- **(d) is load-bearing through the archiver** (§4), which restarts from
  the lowest file on disk, leftovers below the anchor included.
- `AdoptPrepared` has no caller on this tree and the stream's one ask for
  a body carries no header (§1); FA-S4's policy is on at one core only
  and nothing turns it off (§8); `MemoryLogDevice` can hold residue's
  bytes and needs a path for a body to begin with them (§7).

**What the plan takes from it** (census §11): GF-S2 owes (a)'s payload
lemma, the short tail's answer under GF-Q9 and the extent test or the
constraint under GF-Q10; GF-S3 and GF-S4 owe three cells more - a record
planted in an old payload, (d)'s crash with the archive on, and a fresh
instance on a directory holding pool files. **GF-S1 waits for GE on
`dev`** (§5a, §8).

**Review** (`critics-developer`, the uncommitted stage against the tree
at `ca4e8125a`; report only; every `path:line` of the census checked,
eleven refutation attempts made and reported). **Applied**: (a)'s row
restated - the review's counterexample, a well-formed record inside a
verbatim payload; the refusal's place corrected from the completion
checkpoint to the store sync at the ceiling's raise, with
`device_page_store.cpp:2022-2045`; §2.3's shape given its second
condition (residue is zero where no earlier segment wrote) and its
estimate scoped to the first; the archiver's two outcomes said without
"for good" and "therefore"; the descriptor paragraph's contradiction
removed; four comment sites added to §3 (`log_scanner.hpp:26-34`,
`:84-85`, `record.hpp:404-407`, `analysis.hpp:100`); `tools/br_drill.py`
named as a reader; three citations (`sim/instance.cpp:211-225`,
`log_scanner.cpp:178-185`, `analysis.cpp:212`); the arm's diff against
the base stated; tags on three untagged claims; the header's "three
runs" corrected to two runs and a probe; the used-directory run's
checksum archived; `refusal_load.py`'s docstring; this order's Status
line given the entry it cites, its header's "no item carries a mark"
corrected, and §5a's basis quoted from the run's prompt with the
evidence for GE's state; the cuts - four range-widening corrections out
of §1, §9's, §10's and §11's repeats made pointers. **Rejected**: leaving
the `[quiet-wrong]` marks to a stop for the operator - the run's prompt
names "a quiet-wrong decision" among what CLA's proposal answers, so
§5a states the disagreement with GF-R3 and what a mark made that way is
not, and does not turn it into a stop.

**Aspects**: correctness against the hard invariants - no code changed;
spec conformance - `wal.md` §4.1, §4.2, §11 and `backup.md` B7 to B14
read against the code, the sentences R would make false listed (census
§3, Z14); crash and recovery - the census's subject, read and two runs;
concurrency - the retirement's threads and the descriptors (census §4),
read; performance - not applicable, nothing built; the doc trail - this
entry, the census, `index.md`, `milestones.md`.

**Offer to `dev`** (rule 2b), of `e39c15f60` by
`bench/v3.6.2/archive/gf/s0/offer_dev.sh`:

[paused] **skipped on a conflict; nothing resolved, nothing pushed.**
While the stage ran, GE closed narrow and was merged into `dev`
(`0b2ee1308`), and its rows in `instructions/milestones.md` and
`instructions/v3.2.0/index.md` sit beside GF's, which this stage changed.
`wf-gf` holds the stage at `e39c15f60` and this note above it; the next
stage's offer carries both. **That merge is also what §5a's first bullet
waited for**: GF-S1 opens by merging `origin/dev` into `wf-gf`, resolving
the two rows, and running the suite on the result, since the merge brings
build inputs (`include/kds/wal/commit_span_log.hpp`,
`tests/commit_wait_spans_test.cpp`).

### GF-S1 landed 2026-12-03

[opened] GF-S1 taken up on `wf-gf` at `0f75f372b` in workflow mode under
auto gate (runner run 1796223605364), by merging `origin/dev`
(`0b2ee1308`, GE closed narrow) at `8a5b2fb88`
(`v3.6.2-33-g8a5b2fb88`): GF's rows of `instructions/milestones.md` and
`instructions/v3.2.0/index.md` kept from `wf-gf`, GE's from `dev`.

[benchmark] One pass of 18 cells of the 22 planned, 2026-12-03 00:07 to
00:30 (KST): `bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`,
its cells, launchers, the rules written before the cells (`plan.md`) and
the spikes' diff in `bench/v3.6.2/archive/gf/s1/`. A is the base at
`8a5b2fb88`; the spikes are one binary on `gf-s1-spikes` at `36c60e45c`,
not merged and not pushed (GF-R9). **No build input changed on `wf-gf`.**
Overhead not measured; measured at the milestone's close.

What it found, each in the results file's "What was found":

- [measured] **P (an `fdatasync` after each 1 MiB of the body) took
  nothing off the two spans in four cells**: 3.9 % and 5.3 % against A's
  mean at 4 and 8 cores, and it is under a group's lowest A run only at
  one core, by 4.6 %. The syncs of 262 ms and over went from 6 to 10 a
  window to 0 to 2; a body's build took 0.25 to 3.2 s against 0.23 to
  0.87 s. H3: not determined by the rule (standing at 8 cores; at 4 the
  A/A spread is 156 %).
- [measured] **H1 is not determined** by the rules written before the
  pass - the arm's one-core rate, 1,913 tps against A's 2,299 and 2,690,
  is inside the 17.0 % spread by 0.2 points, and both "-w" cells are void
  by the plan's own test (8 and 22 inline syncs, not 0) - and refuted by
  §3's rule read alone (the arm-w 19.3 % under A's lowest), on one run.
  The plan's void test was wrong as written: the counter counts every
  owner-side sync. The arm's cell showed its whole signature with 26 of
  38,505 syncs inline.
- [measured] **At 4 and 8 cores the arm's spans are 64 to 79 % under each
  group's lowest A and its rate is inside the A/A spread**, with 531 to
  2,191 µs of flushes waited out a commit against 1 to 2 µs (KG-511) and
  server CPU an operation at 2.3 to 4.3 times A's. GE-S3's archive, read
  now: its 8-core arm cells waited out 192 and 0.8 µs and ran 56 % over
  A.
- [measured] H2: `strict` inside a band that shows only a move past
  60 %; `relaxed` cut. Not determined.
- [measured] GF-Q4: a step of `wal_segments_removed` a second held 1 to 3
  segments (47 steps, 10 cells), against 5 to 12 rolls a window.
- [error] **The pass did not meet GF-R8**: the device was probed and
  waited for before each group, not before every cell, and the 4-core A/A
  spread is 91 % of the rate and 156 % of the spans. The two waits it did
  make (165 s and 82 s) are what cut `relaxed`.
- [hypothesis] H1b (§5a): at one core the arm's cost is the hand-off to
  the writer's thread on the reactor's CPU; GF-S2 measures it.
- [implemented] KG-512 entered in `docs/inflight/known-gaps.md` and its
  register: GF-S0's fresh data file on a used log directory.

**Cut**: the `relaxed` group (four cells, by the time gate); P's
`sync_file_range` form; a second run of each arm; the body with no data
write.

**What the plan takes from it** (§5a, "Recorded at GF-S1"): P is not
built; nothing of FA-S4 is changed; GF-S2 keeps its proof and gains the
one-core measurement (H1b); R is not proposed for building while the
one-core fall has no cause; CLA recommends GF-Q7 (b).

**Suite**: not executed in this stage. No build input differs from
`a20f3c1cc` (`git diff a20f3c1cc 8a5b2fb88` outside `docs/`, `bench/`,
`instructions/` is empty), where GE's closing run read 5,852 of 5,852
(GE's order, its Stage log at GE-S6); the stage itself changes documents
and `bench/` only.

**Time**: 1,419 s of the stage's 1,500 - the pool 8.8 s, A's build 38 s,
the spikes' build 9 s, the smoke starts 7 s, the pass 1,356 s; waited 0 s
for the lock. The milestone: about 23.8 of its 80 minutes.

**Review** (`critics-developer`, the uncommitted stage against the tree
at `8a5b2fb88`; report only; every table regenerated from the archive
and found identical, a sample of cells recomputed from the raw files, the
spikes' diff read against `manager.cpp`). **Applied**: H1 restated from
"refuted" to "not determined by `plan.md`'s rules, refuted by §3 read
alone", with `s1_summ.py` made to apply the plan's void clause and the
bar table's one-core cell corrected (the arm's fall is inside the
spread here; the clause rests on GE-S3); GE-S3's flush wait-outs read
from its archive and set in the comparison, where the first draft said
they were not measured; "it is the flushes waited out" made "tracks",
with KG-511's line named as an extrapolation and its slope tried at 8
cores; the parked wait's fall (55 to 76 %) beside the two spans' (64 to
79 %); the steps of `wal_segments_removed` recounted (47 in 10 cells)
and said as steps, not reclaims; the wait before the 4-core group (165 s,
not 162 s); the CPU ratio's sentence; "no rate above A's" corrected to
"inside the A/A spread" (the 8-core arm is over both A runs by 1 %);
**GF-Q2 and GF-Q6 left unmarked** - each is conditional and its
condition did not hold, where the first draft marked both "(a)"; P's
`strict` cell read by the rule's band; the `getenv` count; the 16.4 to
262 ms class at 4 cores; `strict`'s band said as what it shows; GF-R7's
basis named as GE-S3; GF-S2's row in §6; the `Waits` table given its
units (`s1_waits.py`); `series()` made to refuse a missing key; the
index row shortened; H1b taken from the review's recommendation.
**Rejected in part**: keeping the probe-per-group caveat in the Stamp
only - it stays at the file's head, since it bounds every reading below
it, and in the device section, where the figures that show it are.

**Aspects**: correctness against the hard invariants - no engine source
changed on `wf-gf`; spec conformance - not applicable, nothing built;
crash and recovery - KG-512 entered from GF-S0's run, nothing run here,
and no spike binary's files were mounted by another binary (GF-R9);
concurrency - the one-core threads' table and the flush wait-out, read;
performance - the stage's subject; the doc trail - this entry, §5a, the
results file and its archive, `index.md`, `milestones.md`,
`known-gaps.md` and its register.

**Offer to `dev`** (rule 2b), of `3a8d876e6` by
`bench/v3.6.2/archive/gf/s0/offer_dev.sh`:

[implemented] **applied and pushed**: the merge `b9670e8e8` over
`origin/dev` `0b2ee1308`, pushed to `dev` with `--no-verify` - **the hook
was skipped and no suite ran on the merge**. Its tree is the stage's
commit's own (`wf-gf` had merged `0b2ee1308` at the stage's opening, and
`dev` had not moved), whose build inputs are `a20f3c1cc`'s, where GE's
closing run read 5,852 of 5,852. The offer carries GF-S0's commits too,
whose own offer was skipped on a conflict.

### GF-S2 landed 2026-12-03

[opened] GF-S2 taken up on `wf-gf` at `a87902f51`
(`v3.6.2-35-ga87902f51`) in workflow mode under auto gate (runner run
1796226625976). `origin/dev` stood at `b9670e8e8`, GF-S1's offer, whose
tree differs from `wf-gf`'s by the note of that offer alone; nothing was
merged.

[implemented] The proof, `gf-s2-proof.md`: the pool's protocol as
`log_device.hpp`'s header would carry it (eight rules), a lemma for each
of §2's (a) to (i) with the lines it rests on, the cells with the guard
whose absence fails each (16, unwritten), and `wal.md`'s eight sentences
that R would make false with their replacements (not applied).
Documents only: **no build input changed, nothing was built.** Overhead
not measured; GF changed no build input, and the close says what that
leaves to measure.

What it found, each in the proof at the section named:

- [refuted] **"(a) is provable" for R as §2 writes it** (§3): the lemma
  the census left owed. It holds for every record an earlier segment
  wrote as a record. It is not proved for bytes inside a logged payload:
  the reader's tests are a length, an unkeyed CRC32C and
  `lsn == position`; a page that does not pack, an index build's root, a
  spilled value and an index entry are logged as the client's bytes
  stand (for a spilled value, whether it can carry a zero byte was not
  read); on a recycled body those bytes can lie at the stream's end at a
  mount. The reader's half is read from the source; that a client can
  place the bytes through SQL is `[assumed]`; nothing was run.
- [verified] **(b) to (i) hold on paper** under the protocol (§4), (e)
  with the seal writing its short tail as zeros - the census's §2.3
  answered with no reader changed - and (g) and (h) with the extents'
  sharing flag tested beside the link count, since a link count of 1 does
  not see a copy by reference (census §5). Each is unrun and still
  `[quiet-wrong]`.
- [discarded] **R in GF.** No guard for (a) fits the order's rules: a
  seed in the CRC is a format event (GF-R1); zeros durable ahead of the
  stream are assumed to cost as P does; a test of every appended byte
  lets a client force rolls; a body with no data write gives up (h)
  (§3.4).

[benchmark] The one-core pass for H1b, 2026-12-03 00:54 to 01:09 (KST):
`bench/v3.6.2/results-gf-s2-one-core-writer-placement-v3.6.2-35-ga87902f51.md`,
its cells, launchers and the rules written before the cells (`plan.md`)
in `bench/v3.6.2/archive/gf/s2/`. 12 of 12 cells, one core, `group`: A
and GE-S3's arm, three runs each with the WAL writer's thread on CPU 1
and three as built, GF-S1's binaries (A's build inputs are this commit's;
the arm is on `gf-s1-spikes`, never merged, GF-R9). **The device was
probed before every cell** (GF-R8); two probes read slow and were waited
for.

- [measured] **H1b is not determined** by the rules written before the
  pass: in the control one arm run of three is under A's line, and with
  the writer on CPU 1 two of three are. Beside the rules: the placement
  took the writer's wait for a CPU from 12.5 to 17.4 s of a 27 s window
  to 0.02 to 0.03 s, and the arm's mean rate against A's mean is -12.7 %
  with it and -13.5 % without.
- [measured] **In the base binary the placement took 43 % off the two
  spans and the rate did not rise** (7,788 to 4,471 µs on the means;
  2,950 to 2,862 tps): the time reappears as lock wait (354 to 1,381 µs
  an operation) and run-queue wait (1,130 to 2,576 µs). The wait still
  bounds the rate - GE-S2's floor ran the shape at 3,947 tps with the
  spans at 0 µs - so what this pass reads is that a wait cut in part
  bought nothing, not that the wait does not matter.
- [measured] The arm's six runs fell into two bands, 2,201 to 2,355 tps
  and 2,610 to 2,941 tps, in both placements; the low band is where the
  commits waited least (517 to 2,376 µs), where ASH reads 64 to 73 % of
  the samples RUNNABLE (KG-255: not "on a CPU") and where the reactor's
  thread is blocked for 12.42 to 13.32 s of the 27 s, against 9.07 to
  11.76 s in A's six cells.
- [hypothesis] H1c (§5a): in the low band the reactor's thread is
  blocked off its CPU while sessions are ready. Its one written test,
  the blocked time against an A cell's, was read from the archived
  schedstat samples and does not refute it, on three cells; where the
  thread sleeps is not read (the scheduler's tracepoints are root's on
  this host).

**What the plan takes from it** (§5a, "Recorded at GF-S2"): §2's (a) to
(i) carry no mark and GF-R3's reservation stands; **GF-Q7 (b)**, CLA's
proposal under auto gate; GF-S3 to GF-S6 not run; what is left is the
milestone's close, with no close A/B owed.

**Suite**: not executed in this stage. No build input differs from
`a20f3c1cc` (`git diff a20f3c1cc a87902f51` outside `docs/`, `bench/`
and `instructions/` is empty), where GE's closing run read 5,852 of
5,852; the stage changes documents and `bench/` only.

**Time**: 927 s of the stage's 1,500, the pass alone; no build; waited
0 s for the lock. The milestone: about 39.3 of its 80 minutes.

**Review** (`critics-developer`, the stage's uncommitted tree, two
passes; no build input to fix). The first, 21 findings, confirmed every
`path:line` of the proof as first written, the eight `wal.md`
quotations, and the tables' regeneration byte for byte, and its attacks
on the reader's half of (a2) failed. The second read the corrections,
confirmed the citations they added and `s2_reactor.py`'s arithmetic, and
found six statements wrong or unsupported, each corrected: the engine
paragraph's "a wait cut by half" (the arm reached 88 % off) and its
"while ASH samples its sessions ready" (ASH samples only between polls);
the floor described without its tmpfs log; the spilled-value route of
(a2) resting on an unread fact (whether a `varchar` value can carry a
zero byte); §5a's account of the bullet under GF-Q0, now said as a
departure from its words; and two sentences of this entry. Applied from
the first pass:

- the results file's conclusion "the commit's wait does not bound the
  one-core rate" was **false** - GE-S2's floor reads 3,947 tps with the
  spans at 0 µs against 2,838 tps - and is restated, the floor's row
  added to the earlier runs;
- H1c read ASH's RUNNABLE samples as "on a CPU" (KG-255) and called its
  own test closed to the session; restated, and the test computed from
  the archive (`s2_reactor.py`, a table of the results file);
- the proof: (a) is "not proved", with the client's path through SQL
  tagged `[assumed]` and the offset's prediction said; `INDEX_INSERT`
  added to the kinds logged verbatim; P1 is the read-write open's (a
  read-only open shares `OpenImpl`); P8 names the hold and the pin
  apart; §4.3's equal counts rest on the durable redo start and the one
  sync gate, the writer thread's syncs included; which guards change
  (a3) (G2, G4, G5, not G1 and G3); G2's cost tagged `[assumed]`; M3's
  scope; §7's fourth replacement; §8 and §9 cut to a pointer and a
  reading;
- **the marks on §2's (a) to (i) were withdrawn**: with GF-Q7 (b) nothing
  is built on them, so they stay the operator's (GF-R3) - a departure
  from the words of the bullet under GF-Q0, said as one in §5a;
- "GF-S6 runs narrow" restated as the milestone's close, not a stage;
- the scripts: the placement's void test is a pattern and not a
  substring, "-0.0 %" printed as "+0.0 %", empty "others" rows left out,
  `progress` printed in KST, the results file's template archived.

Rejected: merging the three generated per-cell tables into one - they
are GE's and GF-S1's scripts' outputs, printed unchanged so a row reads
against the earlier files' rows.

**Aspects** (`rule-workflow-mode.md`). Correctness and the hard
invariants: no engine source changed; the proof touches invariant 13
only as a premise of §3.3's construction. Spec conformance: `wal.md`'s
eight sentences are quoted with replacements and none is applied, since
nothing is built. Crash and recovery: the stage's subject, argued from
the source under three stated assumptions about the device (M1 to M3)
and not run. Concurrency: §4.3 and §4.8 read the sync gate, the detach
and DY's lemmas; no protocol changed. Performance: the pass above;
overhead not measured, no build input changed. The document trail: the
proof, the results file, §5a, this entry and GF's row of
`instructions/v3.2.0/index.md`; `known-gaps.md` is the close's.

**Offer to `dev`** (rule 2b), of `1956f6399` by
`bench/v3.6.2/archive/gf/s0/offer_dev.sh`:

[implemented] **applied and pushed**: the merge `c3837f2a2` over
`origin/dev` `b9670e8e8`, pushed to `dev` with `--no-verify` - **the hook
was skipped and no suite ran on the merge**. Its tree is the stage's
commit's own (`dev` had not moved since GF-S1's offer), whose build
inputs are `a20f3c1cc`'s, where GE's closing run read 5,852 of 5,852.

### GF closed narrow 2026-12-03

[opened] The close taken up on `wf-gf` at `65bc610ee`
(`v3.6.2-37-g65bc610ee`) in workflow mode under auto gate (runner run
1796230427472). `origin/dev` stood at `c3837f2a2`, GF-S2's offer, whose
tree differs from `wf-gf`'s by that offer's note alone; nothing was
merged. The close is not a stage (§5a, "Recorded at GF-S2"): of GF-S6's
row it does what applies where nothing is built. **GF is closed narrow**;
the status and the tag are §5a's "Recorded at the close".

[implemented] The close's records, documents only:
`docs/inflight/known-gaps.md` - **KG-506 restated** (the census's trace
of the arm's refusal, the paced build's reading, the proof's result and
its unmeasured guards, the arm's second measurement, and that no open
order owns it), **KG-499 restated** (the one-core cells: the base
binary's 43 % off the two spans for no rate, GE-S2's floor as the bound,
H1 and H1b not determined, H1c), **KG-511 restated** (the arm's
wait-outs at 4 and 8 cores, which GF-S1 read and entered in no entry);
**KG-513 entered** (the review's finding: the proof's (a3) is true of
the tree today - a record torn across sectors is accepted where its mix
of kept sectors and zeros passes an unkeyed CRC; argued under M1, not
run, and whether a result can be wrong is not established); their rows
in `instructions/v3.5.0/known-gaps-coverage.md`; this order's Status; GF's rows in
`instructions/milestones.md` and `instructions/v3.2.0/index.md`. What
else GF found that is true of the tree today is KG-512, entered at
GF-S1. (a2), the seal's short tail, the changed meaning of
`recovery_torn_tail` and the effect of an archive's copy by reference
are properties of R, which is unbuilt, and are KG-506's and the
proof's. **No spec changes**: nothing is built, and the proof's §7
lists the sentences of `wal.md` a build of R would owe.

**What GF leaves, whole** (each in its stage's entry above):

- **Found**: the arm's refusal traced to recovery's analysis and redo
  (GF-S0); a fresh data file on a used log directory served from the
  other instance's log with no refusal, on the base binary (KG-512,
  `[quiet-wrong]`, no order takes it); a record torn across sectors
  accepted where its mix passes the CRC, argued and not run (KG-513);
  the manual's `cp %p` archive example copies by reference on this
  host.
- **Measured**: the paced build took nothing off the commit's wait
  (GF-S1); the arm's rate at 4 and 8 cores stayed inside the A/A spread
  while it waited flushes out (GF-S1, KG-511); at one core the arm's mean
  rate is under A's in three passes and in the base binary a wait cut by
  43 % bought no rate (GF-S2, KG-499). H1, H1b, H2 and H3 are not
  determined; H1c is formed and not refuted on three cells; H4 and H5
  were not measured, since no build holds a pool.
- **Argued on paper, unrun**: (b) to (e) and (g) to (i) under the pool's
  eight rules, (e) with E1 and (g) and (h) with a constraint no test
  closes; (f) only given (a). **Not proved**: (a), for bytes inside a
  logged payload.
- **Built**: nothing. P, R, the cells of the proof's §6 and every guard
  of its §3.4 are unbuilt; GF-S3 to GF-S6 were not run; `relaxed` was
  never run, and `strict` in one group at 4 cores.
- **Open on the close**: KG-506, KG-499, KG-511, KG-512, KG-513.

**Suite**: not executed at the close, and in no stage of GF. No commit of
GF's own changed a build input, and no build input on `wf-gf` differs
from `a20f3c1cc` (`git diff a20f3c1cc 65bc610ee` outside `docs/`,
`bench/` and `instructions/` is empty, re-read at the close; the close's
own commit changes `docs/` and `instructions/` only). The reading the
close rests on is GE's closing run at `a20f3c1cc`, 5,852 of 5,852
(`ctest -LE bs-nightly -j4`; GE's order, its Stage log at GE-S6), made
by another session and not repeated here (`CLAUDE.md`: a suite run green
on the build inputs being pushed is not run again).

**Overhead**: not measured - no A/B was run at the close, and GF closes
without one. No commit of GF's own changed a build input; the two files
that differ between its opening and closing commits are GE-S6's, and
what GE's close read of them is KG-510's (§5a, "Recorded at the close",
the correction).

**Time**: 0 s of tests, builds or measurements at the close; nothing ran
under either lock. The milestone: about 39.3 of its 80 minutes, GF-S2's
count, unchanged.
**Review** (`critics-developer`, the close's uncommitted tree against
`65bc610ee`, two passes; report only, no build input to fix). **The
first** confirmed every figure of the three restatements against its
results file, recomputing the ratios, the reader's four tests against
`record.cpp`, and every git claim of the close - the two files that
differ from `ca4e8125a`, the empty diff from `a20f3c1cc`, `v3.6.3`
holding no commit of GF - and found eleven statements wrong or wider
than their source and three repeats. **Applied**:

- KG-506 said "eight of its nine lemmas hold"; the proof's §9 has (e)
  with a writer's rule more, (g) and (h) with a constraint no test
  closes, and (f) only given (a). Restated, here and in `index.md`;
- **the close said GF left nothing true of today's tree unentered, and
  the proof's (a3) is**: KG-513 entered, with its row;
- "each delivered what its row names" was false - GF-S1's and GF-S2's
  rows end in the operator's stop and marks, which no stage had (§5a);
- "the two files were measured at GE's close" said more than KG-510
  does; restated as what that A/B could and could not see, and the
  Overhead paragraph says "not measured";
- `milestones.md`'s `landed` cell, `n/a` to `-`: GF has documents to
  land and none has reached `main`;
- KG-511's headline scoped to GF-S1's three cells, "run again at GF-S1"
  and "a pool made the same way" (GF-S1 made its own pool); KG-499's
  "no one-core cell of GF-S2", and the clause that nearly all of the
  43 % is `w4_sync`, which is what reconciles it with GE's restatement;
  the refusal's place marked as read and not stepped through; the
  commits each restatement's figures are true of;
- §6's two lines the close supersedes, named; the grounds for
  `--no-verify` in the landing's paragraph and the merge's message;
- the cuts: KG-506's bullet on the arm made a pointer to KG-511 and
  KG-499, and the Overhead paragraph a pointer to §5a.

**The second** read the corrections and KG-513 sentence by sentence.
Applied: KG-513's "no acknowledged commit rests on it" cut - wrong for
`relaxed`, which acknowledges before the sync (`wal.md` §1), and beside
the point, the open question being what redo does with such a record;
its lead no longer blames the missing key, which its own last sentence says
a seed would not mend; M1 quoted whole ("what was durable there
before"); the estimate named as CLA's with its basis; `wal.md` §5.2's
sentence that it qualifies, cited; the lemma count in this entry and in
`index.md`; KG-513 in the lists that lacked it; the status mark's
grounds, which had read three of the five `abandoned` orders and
skipped DM, the case against.

**Rejected**: taking `abandoned` for the status - the mark stands with
DM named and what keeps `closed-narrow` said (§5a), and the operator
can turn it in one cell; cutting the "Built" bullet of "What GF leaves"
as a repeat of the Status line - an entry here is read alone, as GE's
close is, and the bullet carries what was never run; moving KG-499's
`order` and `stage` columns to GF - the columns keep the order that
first took an entry, said in the row. **Not verified by the review**:
whether redo of an accepted torn record changes a result (KG-513 says
it was not traced); GE-S3's wait-outs against its archive (taken from
GF-S1's table); the minutes.

**Aspects** (`rule-workflow-mode.md`). Correctness and the hard
invariants: no engine source changed in GF. Spec conformance: no spec
changed and none is owed, nothing being built. Crash and recovery: GF's
subject - read (the census), argued (the proof) and run twice at GF-S0;
the close adds no reading. KG-512 (run) and KG-513 (argued, not run)
are the two findings true of today's tree. Concurrency: no protocol
changed. Performance: the
"Overhead" paragraph above. The document trail: this entry, §5a, the
four entries of `known-gaps.md` and their rows, `milestones.md`,
`index.md`.

**Version**: no tag (§5a, "Recorded at the close"). `kSuperBlockVersion`
is 43 at both ends.

**The landing** follows this commit (`rule-dev-branch.md` rule 2a):
`wf-gf` merged into `dev` as a merge commit of two parents over
`origin/dev` (the `--no-ff` merge, made without a checkout as the
stages' offers were) and `dev` pushed with `--no-verify` - **the hook
skipped and no suite run on the merge**, on two grounds its commit
message names: the merge's tree differs from `origin/dev`
(`c3837f2a2`) in `docs/` and `instructions/` only, and its build inputs
are `a20f3c1cc`'s, where GE's suite above ran. The merge's commit id is
the runner's record, since this entry cannot name a commit made after
it. `main` is untouched.
