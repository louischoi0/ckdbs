# Backup and restore

What is built and enforcing. Built by BR (`instructions/v3.0.0/workorder-br-backup-restore.md`,
`instructions/v3.0.0/br-s0-census.md`); the operator's procedures are
`manual/server/backup-restore.md`.

## 1. The one foundation

**B1 - Restore is mount recovery; there is no second redo.** A backup is a
start LSN, a stop LSN, a data file and the log between them. Restoring it
lays them out and marks the restore owed; the mount recovers from the start
like any crash mount. A difference between restore and crash recovery is a
defect in recovery.

**B2 - A restore that has not reached its stop does not open.**
`[quiet-wrong]` guard. `MarkRestoreOwedOn` (`server/restore.hpp`) writes, in
page 0 of the laid-out volume, anchor slot 0 = `{start, start, stop,
segment(start)}` and `restore_backup_id` (superblock v23). Slot 0's durable
point is the stop, and analysis refuses a log that ends below it
(`wal/analysis.cpp`), so every mount until the restore completes - whoever
reads slot 0 - starts at the start and refuses short of the stop, named
"restore of backup N ... did not complete; the instance does not open". The
first anchor published after a completed recovery clears
`restore_backup_id` in the same page image (`SuperBlockCheckpointAnchor`).

**B2a - A restore cut short does not open at all** `[quiet-wrong]` guard.
B2's mark carries the stop and no target, and a log laid out in part, or not
yet cut, would pass it at the wrong point. So the data file is laid out as
`<data_file>.restoring` and takes its own name last, after every segment is
in place and the log is cut (`LayOutRestore`); a start that finds no
`data_file` and that name, or its copy's `.tmp`, is refused, naming it, and
makes no fresh volume (`RefuseUnfinishedRestore`). The restore run again
clears what the first left and starts over: the log directory only where a
mark in it, `restoring-<lineage>`, names the lineage page 0 of the
unfinished data file carries - any other directory that is not empty is
refused as before.

**B3 - The start is the durable redo start `D` at `BACKUP START`, pinned.**
`D` is what a crash mount starts from, so it is a valid start; no other LSN
is (analysis seeds losers only from `CHECKPOINT_BEGIN`s in range). `D` is
read and the pin set in one hold of `BackupControl`'s mutex, and the
recycler's bound and the BF reclaim gate are computed as `min(D, pin)` under
the same hold. Without the pin a page freed with no record during the window
would be named by a replayed record with its bit clear in the copy, and a
segment the restore needs could be removed.

**B4 - The start comes from the backup, never from the copied superblock.**
`[quiet-wrong]` guard. A fuzzy copy's page 0 can carry an anchor above pages
copied before it; B2's slot-0 rewrite replaces it.

## 2. Taking a backup

**B5 - The data copy is fenced** (`storage/page_write_fence.hpp`). Path B's
copier reads the data file through the device's write fence: armed, a write
and the copier's read of an overlapping page range never run at once, so no
copied page is torn by the engine's own write - headered, headerless, free
map or superblock. Disarmed, a data-file write pays three atomic operations
(BR-R6). The fence is what keeps path B's copy whole: the full-page images
the write fetch logs since DB (`wal.md` §10) heal a crash, and the copier
does not lean on them. Its STOP check is B9b's all the same: a copied page
that fails its checksum passes only where the backup's own log rebuilds it.

**B6 - The copy is bounded by the stop on both sides.** The copier copies to
the capacity read at START; STOP copies the tail the file grew, **then**
appends BACKUP_END, so every copied page's `page_lsn` is below the stop
(WAL-before-data). After the stop it writes every resident map region's
free and headerless map, **as it stands in memory**, into the copy
(`DevicePageStore::MapImages`) - never to the source's device, where a bit
ahead of an unlogged page's bytes is BI-Q12's hazard - so the copy's maps
carry the bit of every page a record up to the stop names, Waystone pages
included, which are created with no record (a crash's form of that hole is
closed by every mount discarding Waystone, `waystone-concpets.md`).

**B6a - A restore makes unlogged state unreachable** (`restore.hpp`).
Marking the restore owed is the layout's first write after the data copy,
and the copy takes the volume's name last of all (B2a), so an interrupted
layout never mounts. Then every
user page the copied maps call allocated whose bytes are all zero is given
back (`ForgetUnwrittenPages`): a logged one is recreated by its record, an
unlogged one was never written. At the restore's mount - as at every mount
(`waystone-concpets.md` §4c) - every Waystone root is cleared, each opted
pattern is given a fresh empty directory (`DiscardAdvisoryState`), so
nothing unlogged can reach a page given back (invariant 8, CR6);
`sys.access_stats` is memory-resident since DA and starts empty. `sys.statistics` (CY-S1) is emptied at
every mount too, after the rows a completed shutdown wrote are taken; a
backup is copied from a running instance, whose mount emptied the chain
before its listener bound, so a restore brings back no statistic
(`plan-stats.md` PS16). **The opt-in survives a restore and the
trails do not**: bit 0 of a `sys.patterns` row is logged and replayed like
any catalog write, while every trail is unlogged and discarded
(`BackupControlTest.ARestoreKeepsAWaystoneOptInAndNotItsTrail`).

**B7 - The stop is where the backup's log ends.** BACKUP_END is appended and
its segment sealed in one hold of the stream latch (`WalStream::AppendAndSeal`),
then synced; the stop is the record's end. A record another core appends
lands in the next segment.

**B8 - A backup carries its own log.** STOP's worker copies the segments
`[segment(start), segment(stop)]` into the backup, under the pin, and writes
the manifest last; the pin is released after it. Path D's log comes from the
backup too, not the snapshot, so a separate WAL volume needs no ordered
second snapshot. **The log is the writing build's**: since DH it can hold
`PACKED_PAGE_IMAGE` records (`wal.md` §10), which a build that predates DH
refuses at redo as a record type it has no applier for (`UNKNOWN`), so a backup restores on the build that wrote it or
a later one; a build that reads only format 1 of such an image refuses
its format 2 at redo too, by its format. The manifest's superblock version does not tell the two
apart - no superblock moved for the record kind - and B9's checks pass
such a backup on an older build: the refusal is redo's. **A copied
segment's bytes past its seal or the backup's stop are not always
zeroes**: where the log's body pool is on (`wal.md` §4.1) they can be an
earlier segment's of the same run. They are copied and checked as the
file's bytes and taken up by no reader, a restore's among them.

**B9 - A backup is a directory with a manifest** (`server/backup_manifest.hpp`):
format version, backup id, label, path (B or D), `git describe` of the
writing build, superblock version, page and segment size, lineage, **the
volume's identity** (`volume`, the superblock's `volume_id`, which the
backup's segments carry in their headers; `wal.md` §4.1), start and stop LSN
and segments, and every file with its size and CRC32C, closed by a CRC32C of
the text. An unknown format, another build's superblock or a mismatching
file is refused by name - **another build's superblock first**
(`CheckBackupBuild`), by a restore and by `--verify-backup` alike and before
a file is read, so a backup of an older superblock is refused as that and
not for the `volume` its manifest could not carry; and a mismatching file by
**its name and sizes, never a checksum's value**: a log segment's whole-file CRC32C is a function of its record key
and tags, which no text the server returns carries (`wal.md` §4.1). **A
backup's log is read under the manifest's identity**, there being no page 0
beside it to ask: a manifest that names no `volume` is refused by name, and
one that names another volume's finds every segment refused as that. **The
data file a restore lays out carries that identity too**: page 0 of the
backup's own data file, or of the snapshot named beside it (path D), is
compared with the manifest's `volume` before the restore is marked owed, and
another volume's is refused there, by the file's name, with nothing laid
out. A restore keeps the identity where it redraws the lineage (B12), because the
restored volume goes on reading the backup's own segments.

**B9a - Every page and every record a backup carries is checked by its own
CRC32C** (`restore.hpp`). The data file - path B's copy, or a snapshot's,
in the backup or named beside it - is walked against its own maps: every
page they call allocated, and every system page, must pass its checksum
unless it is headerless or all zeros (never written). STOP's worker runs it
before the manifest, so a backup holding a torn or damaged page fails and is
no backup; `--verify-backup` and the restore's layout run it again, the
layout before it marks anything. The log is scanned from the start: every
record must decode - its tag, under its segment's key, over its CRC32C
(`wal.md` §4.2) - to at least the stop. The manifest's per-file
CRC32C says the files are the ones written; these say what was written is
whole.

**B9b - A torn data page passes only where the backup's own log rebuilds it
whole** (ED-S2, ED-R2 `[quiet-wrong]` guard). The three checks of B9a pass
a page that fails its CRC32C **only if** a whole-page record of it -
`FULL_PAGE_IMAGE`, `PACKED_PAGE_IMAGE`, a page of a `BTREE_SPLIT`, or
`PAGE_INIT`, the records redo heals with (`wal/redo.cpp`) - lies in the
backup's log `[start, stop)` (`VerifyBackupLog`'s `whole_in_log`); a map
page never passes. STOP's worker copies the log first, then checks the data
file in the backup and names every page so passed in the manifest
(`torn_pages`, an optional line, so an older build reads the manifest and
refuses the page by its own check). `--verify-backup` and the layout
compute the same set from the log, so a snapshot named beside the backup is
judged the same way, and the layout returns the pages it passed
(`RestoreLayout::torn_pages`). The restore's mount heals each: redo lays
the whole-page record over the torn bytes, poisons a page whose first
record in range is not whole-page, and refuses the mount with any page
still poisoned. After the mount, `kds_server --restore-from` reads every
passed page from the data file (`CheckTornPagesHealed`) and, should one
still fail its checksum, exits naming it rather than serve the volume.
That last check runs after the completion checkpoint cleared the restore's
owed mark, so a later plain start of that volume would open it; the page
is still refused at its first read by its checksum, never served.

**B9c - A data file from outside the backup's window is refused**
`[quiet-wrong]` guard (`restore.hpp`). Path D's file is the operator's to
name, and the page checks above pass another day's: every page of it is whole.
**Too old**: page 0's redo start below the backup's start. START pinned the
durable redo start, which never moves back, so the file was written before
START, and a page changed between the two has no record in the backup's log.
A file with the same redo start is accepted, whenever it was taken: recovery
from there replays what it lacks. **Too new**: a whole page of a logged
class whose `page_lsn` is at or past the end of the log restored - the stop,
a target's cut, or the archive's end - since recovery undoes nothing past
that end. Both are `InvalidArgument`, naming the file, from the layout, which
is taken back, and from `--verify-backup`, which asks with the stop. What
neither shows is a newer file in which no logged page was written after the
end.

**B10 - One backup at a time.** An open backup is ended by `BACKUP ABORT`,
by an hour idle with nothing running (`[provisional]`), or by a restart;
none writes BACKUP_END, so none is a backup.
`BACKUP ABORT` waits for the copier to leave its chunk before it ends the
backup; another `BACKUP ABORT` or a `BACKUP STOP` meanwhile is refused.

**B15 - Every base backup carries its page table** (ED-S3,
`server/backup_chain.hpp`): `kds.crc`, the CRC32C of every page of the data
copy as the copier read it and as STOP's map images left it, one
little-endian `uint32` a page, named in the manifest with `data_pages`.
Path D carries none, so a path D backup is never a parent.

**B16 - An incremental copies what its parent cannot vouch for**
`[quiet-wrong]` guard (ED-R3). `BACKUP COPY TO '<dir>' INCREMENTAL FROM
'<parent>'` reads the parent's manifest and table at COPY: a path B backup
of this lineage, files matching, started at or before this start, at most
`kMaxIncrementalDepth` (8) incrementals deep (ED-Q3 (a)). The copier reads
every page as a full copy does and writes a page when **any** of: its id is
past the parent's table; its CRC32C differs from the parent's entry; it is
page 0; it is not all zeros and its type is not a logged one
(`storage::IsLoggedPageType`) or its `page_lsn` is at or past the parent's
start, or it fails its own checksum, so the incremental's finish checks it
as a full backup's would (`MustCopyPage`). The parent is read with the
backup's mutex released, so `BACKUP STATUS` and the recycler do not wait on
it; its files are verified whole at COPY, on the session's reactor. A page is skipped only when its bytes hash as the
parent's did and no record stamped it since the parent's start, so a miss
needs a change that moved no stamp **and** a CRC32C collision on that page
(ED-S0: `page_lsn` alone is not complete - sites that log after release
can leave a newer page with an older stamp). Its `kds.db` is sparse - the
written pages at their offsets - and `kds.pages` lists them; STOP's map
images are always among them. Its manifest is format 2 (a build before ED
refuses it by format, never restores a sparse copy as a volume) and names
`chain_depth` and its parent's backup id, start and stop. The free map is
not trusted across members: the last member's maps are the ones laid
down, and recovery repairs them as at any mount.

**B17 - A chain restores as one backup** (ED-R1). `--restore-from <full>
--restore-incremental <inc1> --restore-incremental <inc2> ...` names every
member, oldest first. Before anything is laid out, each member must name its
predecessor's backup id, start, stop and lineage at the next depth, and its
files must match its manifest (`CheckChain`): a missing, reordered or
foreign member, or a chain headed by an incremental, is refused
`InvalidArgument`, naming it. The base's data file is copied, every
member's listed pages laid over it oldest first, the file sized to the last
member's `data_pages`, and **every page checked against the last member's
table** (`AssembleChain`) - a chain that does not reproduce what its last
member read is refused naming the page. From there it is B9a's restore of
the last member: its window, its log, its identity; PITR reads the archive
past its stop as for one backup.

## 3. The WAL archive

**B11 - Every sealed segment is archived before it can be removed**
(`server/wal_archive.hpp`), or, where the log's body pool is on
(`wal.md` §4.1), before its file can become a later segment's body. On when `archive_dir` or `archive_command` is
set (one, never both). A thread archives in order every segment below the
durable LSN's; its floor joins the recycler's bound. `archive_dir` never
writes a different body under one name. **A command counts as having
archived its segment only on an exit 0 that was read**: an exit that could
not be read (`waitpid` failing - `ECHILD` while SIGCHLD is ignored) is a
failed attempt, retried and counted like any other, and the archiver puts
SIGCHLD's default disposition back at its start where the process inherited
it ignored. **A command may be bounded** (DS-S2): `archive_command_timeout_s`,
a boot key, `0` - the default - no bound, refused at boot where
`archive_command` is not set. A command still running at the bound is sent
`SIGTERM`, and `SIGKILL` `kCommandKillGrace` (5 s) later, to the process
group it is spawned to lead, so what its shell started and left in that
group ends with it; the group is signalled once more at the shell's exit,
before the exit is reaped. The attempt is a failure naming the bound,
counted and retried under the backoff, and its segment stays owed
**whatever the signalled command exited with**. A stop ends a
command the same way, bounded or not, and waits the grace at most. An
unbounded command leads no process group, so its signals reach its shell
alone. `archive_dir`'s copy is not
bounded.
**Constraint** (where the body pool is on): nothing outside the engine may
link, copy by reference or keep open a file of `wal_dir` after the engine
was told its archiving is done - an `archive_command` that exits 0 while a
process it started still reads `%p`, a tool run by hand in `wal_dir`.
**Effect**: a later reader of such a descriptor reads another segment's
bytes; a link or a shared extent made after the reclaim's test leaves a
later segment written through it, and a commit's sync into a shared extent
allocates and can fail for space, which fail-stops the log. What exists when
the segment is retired is seen - a second link by the link count, a copy by
reference by the extents' flag - and that segment is unlinked, not pooled;
no test closes what is made afterwards. A command that copies should copy
the bytes (`cp --reflink=never`). `archive_dir`'s own copy shares nothing.

**B11a - A segment may be sealed at an age** (HA-AA-001-S2;
`wal/seal_age.hpp`, `WalStream::SealAndRoll`). `wal_seal_interval_s`, a boot
key, `0` - the default - off, with no tick armed; refused at boot where no
archive is set. Set to `n`, core 0's tick (100 ms) seals the current segment
and creates the next once the segment has held a commit for `n` seconds, so
**a durable commit is in a sealed segment within `n` seconds and in the
archive one archive pass later**, while the server runs, core 0's reactor
turns and a pass - the copy or the command, and the up to 1 s the archiver
sleeps between looks - is shorter than `n`. Its terms:

- **Counted from a commit, not from any record.** A seal moves the log's
  position to a segment boundary, which the checkpoint cadence reads as log
  written (`wal.md` §11), so a run follows and writes its records to the new
  segment; those alone are never sealed for, and an instance nobody writes to
  stops.
- **What a mount leaves in the current segment is due at half the interval**:
  its age is not known.
- **Never ahead of the archive.** While a sealed segment still waits to be
  archived no other is sealed for its age: it would arrive no sooner, and an
  archive that is down would be owed one more an interval. So where a pass
  takes longer than `n`, a commit is out of the archive for the passes already
  owed and its own; and while archiving fails, B13 bounds the loss and `n`
  does not.
- **The tick is core 0's**, so a statement that holds that reactor delays the
  seal by its own length.
- **Each seal counts as log written** to the checkpoint cadence, up to 64 MiB:
  the period after one is taken where an instance this quiet would have
  skipped it, and the volume ask comes after 16 of them at the defaults.
- **A stopped server seals nothing**: a clean stop leaves its last segment
  unsealed and out of the archive, as without the key.
- The archive receives the whole 64 MiB file (HA-AA-001-Q3 (a)), whatever the
  segment holds. `SHOW META`'s `wal_archive_age_seals` counts them.

**B12 - Every archived name carries the lineage**:
`kds-<lineage>-<segment>.log`. A fresh lineage is drawn at creation and by
every restore, so a restored instance never writes over the original's
history (BR-R10).

**B13 - Fail-closed** (BR-Q2 (a)): while archiving fails and the WAL
filesystem has fewer than 4 segments free, `INSERT`, `UPDATE`, `DELETE`,
`CREATE`, `DROP`, `ALTER`, `PURGE`, `REINDEX` and `WAYSTONE` are refused
by name, `ResourceExhausted` at byte 0. `WAYSTONE` is on the list because
`ON` and `OFF` write a `sys.patterns` row (CF-S1b); no `SELECT` writes the
log, so reads go on. The space is looked at once a second from the first
failed attempt to the next success, so neither the backoff nor a retry that
hangs leaves it unread; an archive that succeeds and falls behind, and a
first attempt that never ends, close nothing. A file the log's body pool holds counts as a free
segment in that test: it is a segment's space already in hand.

## 4. Point-in-time recovery

**B14 - A target is an LSN at or past the stop** (BR-Q5 (b); the commit
record carries no time - a time names a checkpoint mark, B14a). The restore reads the archive's segments after the
stop under the backup's lineage, cuts the log at the first record at or past
the target (`LayOutRestore`), and recovers; a transaction open at the cut is
a loser. `latest` reads every archived segment. **An archived segment that does not
read to its seal is refused**, `Corruption`, naming it, by every target whose
point was not met before the damage `[quiet-wrong]`: an archive holds sealed
segments only, so an end short of one is damage whatever its bytes read as,
the last segment's included. **An archive that is not
there is refused, never read as an empty one**: a named archive that does
not exist is `NotFound`, one that cannot be read `IoError`, one that is not
a directory `InvalidArgument`, each before anything is laid out - under
`latest` a mistyped or unmounted archive would otherwise restore to the
backup's stop and answer OK. **A segment of the lineage missing below
one the archive holds is a hole and not the archive's end** `[quiet-wrong]`:
`latest` is refused `NotFound`, naming the missing segment and the ones after
it, before anything is laid out; so is a time that no mark below the hole
settles, its layout taken back; an LSN at or below the missing segment's
start restores. An existing archive holding no later segment restores to the
stop. A target equal to the stop still names an archive,
and it must exist.

**B14a - A target may be a time, resolved to a checkpoint mark** (ED-S1,
ED-Q1 (a)). Every `CHECKPOINT_END` carries the Unix time in microseconds
read just before it is appended (`wal/payload.hpp`), a trailing field, so no
record kind or superblock moved and a backup an older build wrote restores
here - its marks read as none (ED-R7). Checkpoint runs are one at a time for
the instance, so a run's end time is read after its `CHECKPOINT_BEGIN` was
appended, and every record below that begin was appended before a clock
read of that time. `--restore-target-time <time>` (a UTC
`YYYY-MM-DDTHH:MM:SS[.ffffff]Z` or Unix seconds) reads every archived
segment and cuts at the begin of the last run whose end time is at or
before the time, scanning in log order and stopping at the first later mark,
so a clock stepped back cannot carry the cut past an earlier later-timed
mark (ED-R4: the restore never opens past the time asked). The layout names
the LSN and the mark's time; **the resolution is the checkpoint cadence**
(`checkpoint_interval_ms`) **and a run's begin-to-end span**, which a
spread run's steps make nine tenths of `checkpoint_spread_percent` of the
interval (`wal.md` §8 item 2): the cut is the marked run's begin record, so
what committed between that record and the time is not restored. **A period
the idle test did not take leaves no mark** (`wal.md` §11, "A period not
taken"; WAL-AG-001): where the log moved, a run is forced within four
periods, so the resolution is up to four periods under a trickle; where
nothing was appended there is nothing past the last mark to restore. A run asked for by the log accumulated (`wal.md` §11; WAL-AH-001) is a mark as the clock's is, so marks are never further apart for it. **None of this bounds a time past the archive's
end**: where no later mark is met, nothing shows that the log reaches the time
asked - an archive that stopped hours before it and an instance idle up to it
read the same - so the restore opens at the last mark and its reply and the
restored instance's log, at `warn`, say that the archive ends before the time
asked, name the mark reached, and give the gap. A time that resolves below the stop is refused
`InvalidArgument` - a time after the stop but before the first mark past it
included, since the stop carries no time - a time before every mark
`NotFound`, a time of 0 and two targets at once `InvalidArgument`, and
nothing is left laid out by any of them. A wall clock is
not commit order: the time names a point of the log, never a commit.

## 5. What this does not do

Compression and encryption in the server are not built (ED-Q4 (b), ED-Q5
(b)): a backup and an archived segment are piped through the operator's own
tools (`manual/server/backup-restore.md` section 4a), and whatever a wrong
key or a damaged pipe lets through is refused - a backup's files by the
manifest's checks before anything is laid out, an archived segment by its
records' CRC32C during the layout, which is then taken back; the server never holds a key (ED-R5). An
object-storage target,
parallel copy, concurrent backups, a logical dump and a streaming standby
are not built; a standby that follows the archive, and its promotion, are
`standby.md`'s. A torn page in a path D copy (a snapshot that does not
freeze the filesystem) is healed where the backup's log rebuilds it (B9b)
and refused by the three checks where it does not. A power
cut of the running instance is mount recovery's, which heals a logged-class
tear (`wal.md` §10). A page the original freed after its map
region was copied stays allocated in the restore: a leak, as after a crash.
