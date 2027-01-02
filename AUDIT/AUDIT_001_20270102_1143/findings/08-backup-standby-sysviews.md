# 08 - backup, restore, standby, archive, sys views

Read in worktree `audit-whole-engine` at `08b0c1efe` (v3.7.12), by reading only: nothing was built
or run, so no scenario below has been reproduced.

## Coverage

Read in full: every range of `slices/08-backup-standby-sysviews.txt` - `include/kds/server/`
{backup, backup_chain, backup_manifest, gather_look, restore, standby, standby_endpoint,
standby_replay, sys_views, wal_archive, warm_counters}.hpp and `src/server/` {backup, backup_chain,
backup_manifest, gather_look, restore, standby, standby_endpoint, standby_replay, sys_views,
wal_archive}.cpp. Specs: `docs/spec/backup.md` and `docs/spec/standby.md` whole;
`docs/spec/sys-views.md` and `manual/server/backup-restore.md` in part; of `docs/spec/wal.md` only
what the greps returned. Outside the slice, in part: `main.cpp`, `expeditor.cpp`,
`command_dispatcher.cpp`, `recovery.cpp`, `redo.cpp`, `stream.cpp`, `catalog.cpp`, `index_tree.cpp`,
`btree.cpp`, `statement_stats.cpp`. Not read: `tools/kds_backup.py` (grep only), the test bodies.

## Findings

### 08-1. A hole in the WAL archive silently ends `--restore-target latest`, and a time target, at the hole

Lens: quiet-wrong
Severity: high
Confidence: high
Where: `src/server/restore.cpp:704-728` (the loop breaks at the first `not_found`), `:787-797` (only
an LSN target is refused short), `src/server/main.cpp:600-615` (the reply), `src/server/expeditor.cpp:1682`
(the archiver starts at the lowest local segment), `src/server/standby.cpp:258` (`ArchivedSegments`,
which restore does not call)
Scenario: (1) Backup stops in segment 100; segments 101-120 are archived. (2) The server runs once
without `archive_dir`; segments 121-140 are recycled unarchived. (3) Archiving is configured again and
resumes at the lowest local segment, 141, under the same lineage; 141-200 are archived. (4)
`--restore-from B --restore-archive A --restore-target latest` copies 101-120, finds 121 absent and
breaks. The scan ends cleanly at a sealed segment, nothing is refused, the instance opens and serves.
Every commit in 121-200 is absent and the only trace is `segments to 120`. One archived file deleted
or expired by a retention job gives the same result. A time target inside 141-200 is answered with the
last mark at or below segment 120.
Checked: the G41 guard (`:603-618`) covers only an absent or unreadable directory. `stopped_early`
(`:756`) is false, since each segment present is sealed. `backup.md` B14 says "`latest` reads every
archived segment", which is false here. The standby reports the same condition
(`segments_not_applied`). No entry in `known-gaps.md`, `bugs/` or `pending/`; the G31 note there is
about the archiver, not the restore.
Proposal: after the loop, list the lineage's segments with `ArchivedSegments(archive, lineage,
last_segment + 1)`; if any exists, refuse, naming the missing one and the later ranges. Trade-off: an
archive with a real hole then needs an explicit target below it (an LSN target already works) or a flag
that accepts the short end.

### 08-2. A path D data file taken outside the backup's window is accepted, and its stale pages are served

Lens: quiet-wrong
Severity: medium
Confidence: high
Where: `src/server/restore.cpp:382-396` (only the volume id is compared), `:48-79`
(`MarkRestoreOwedOn` overwrites slot 0's anchor without reading it), `:559-568`, `:661-668` (the
manifest check is skipped when `--restore-data` is named), `src/server/main.cpp:560-567`
Scenario: too old - the operator names yesterday's snapshot of the same volume. Pages changed between
that snapshot and the backup's start LSN carry valid checksums and no record at or above the start, so
redo never touches them: their rows are yesterday's, beside pages that are today's. The mount passes
the stop and answers OK. Too new - a snapshot taken after `BACKUP STOP` holds pages stamped past the
stop; redo skips on `page_lsn` and never undoes them, so rows written after the stop appear in part.
`--verify-backup --restore-data` passes both, and compares no volume id either.
Checked: the checksum walk (`:139-215`) tests checksums and the maps only. `redo.cpp:576-580` names
`page_lsn` as the one gate; a grep of recovery found no refusal of a page stamped past the log's end.
The manual (section 3) states that the snapshot is taken between START and STOP; nothing enforces it.
Proposal: in `MarkRestoreOwedOn`, before the overwrite, refuse a copied slot 0 whose `redo_start_lsn`
is below the manifest's start. START pins the durable redo start and the anchor never moves back, so
that is the test for "too old". For "too new", without a target, refuse a logged page whose `page_lsn` is at or
above the stop in the walk that already reads every page; with a target the bound is the cut. Trade-off: one
header compare a page, and headerless pages have to stay exempt.

### 08-3. A PITR restore interrupted by a crash leaves a volume that a plain start opens at the wrong point

Lens: quiet-wrong
Severity: medium
Confidence: high
Where: `src/server/restore.cpp:685` (the final name is given), `:691-699` (backup segments), `:707-728`
(archive segments), `:800` (the cut), `:622-630` (`TakeBack`, a destructor), `:572-574`
Scenario: an operator restores to just before an erroneous `DELETE`. `kds.db` is renamed into place
owing only the backup's stop; the archive's segments are copied; power is lost before `CutLogAt`.
`TakeBack` never runs. A plain start of the configured server finds a whole log, recovers through its
end and opens with the `DELETE` applied; the first anchor clears the owed mark. Lost during the copy
instead, it opens at whatever segment was last copied. The restore re-run is refused "already holds
data", which invites the plain start.
Checked: the owed anchor carries only the stop (`:675-677`), so analysis refuses only an end below it
(`expeditor.cpp:1165-1180`). The manual's section 6 promises that an interrupted restore "never opens
short of the stop", which is true and does not cover a target. No recorded item found.
Proposal: keep the data file at `<data_file>.restoring` until the log is laid out and cut, and rename
last; a mount then finds segments and no volume. Trade-off: the re-run must be allowed to clear its own
`.restoring` file and the WAL directory beside it. That also removes the leftover `.restoring`, which
`:672` and `:686` return past today.

### 08-4. Two concurrent `BACKUP ABORT`s end the backup under the running copier: freed vectors and a write to a closed, reusable descriptor

Lens: risk
Severity: medium
Confidence: high
Where: `src/server/backup.cpp:539-561` (`Abort`), `:503-537` (`EndLocked`), `:199-244` (`CopyPages`),
`src/server/command_dispatcher.cpp:2893-2895`
Scenario: a path B copy runs. Session 1 on core 1 aborts: it sets the cancel flag, moves `worker_` out,
releases `mu_` and joins. Session 2 on core 2 aborts inside that join: the state is still `kOpen` and
`copier_running_` still true, so it moves an empty thread, joins nothing and runs `EndLocked`, which
closes `copy_fd_`, resets `parent_` and frees `page_crc_` and `copied_pages_`. The copier is still in
its chunk: it indexes the freed vector and calls `pwrite` on `copy_fd_`. If it loaded the descriptor
before the close and another thread opened a file with that number, 1 MiB of data pages lands in that
file - a WAL segment being created is one candidate.
Checked: `mu_` is not held across the join; `Abort` has no "aborting" state; `HandleBackup` calls it
directly on any core with no serialization. The window is the rest of one chunk: a read, a write and the
throttle's sleep. The earlier audit's slice listed these races as sound
(`docs/pending/whole-engine-audit-second-run-twelve-slices.md:117`); this interleaving contradicts that.
`ExpireIfAbandoned` is safe (`copier_running_` is tested).
Proposal: under `mu_`, refuse a second abort while the first is joining (a flag set beside the cancel),
or have `Abort` wait on a condition variable for `!copier_running_`. Trade-off: one more state.

### 08-5. A time target past the archive's end is answered with the last mark, however old, as if within the cadence

Lens: quiet-wrong
Severity: medium
Confidence: high
Where: `src/server/restore.cpp:748`, `:764-786` (`later_found` is read only as the scan's stop reason),
`src/server/main.cpp:607-609`
Scenario: the archive stopped receiving at 09:00 and the primary is lost at 10:30. The operator asks
for 10:00. The scan meets no later mark, resolves to the 08:59 mark and opens OK, printing "the
checkpoint mark of ... at or before the time asked; resolution: the checkpoint cadence". The gap is an
hour. An LSN target in the same position is refused `NotFound` (`:787-797`).
Checked: `backup.md` B14a gives the resolution as the cadence, up to four periods, and does not mention an
archive that ends early. KG-538 records the four periods only. The mark's own time is printed, in
microseconds, so the answer is visible to an operator who converts it.
Proposal: when `later_found` is false, say that the archive's history ends at that mark and cannot show
the time was reached; refuse unless a flag accepts it. Trade-off: an instance that was idle up to the
time asked looks the same and needs the flag.

### 08-6. The archive's fail-closed gate is evaluated only after an attempt ends, so the log can fill the disk and fail-stop first

Lens: risk
Severity: medium
Confidence: high for the mechanism; low for how often it is met
Where: `src/server/wal_archive.cpp:140-180` (`UpdateBlocking` once a pass, then a wait of the backoff),
`:244` (an unbounded command is waited for without limit), `:328-345`,
`include/kds/server/wal_archive.hpp:128`, `src/wal/stream.cpp:103-107`
Scenario: three ways past the 4-segment reserve. (a) The last evaluation read 5 segments free; the next
is a backoff away (`kMaxBackoff`, 30 s, `wal_archive.cpp:34`), and the log writes 320 MiB in between. (b) `archive_dir` is a hung
mount, or `archive_command` hangs with no timeout set: no attempt ends, `failing` is never true and the
gate never closes. (c) Archiving succeeds but falls behind: each pass ends with `failing` false and
`blocking_` is stored false whatever the free space. Each ends in `ENOSPC` at a segment's creation,
which fail-stops the log for every core (`stream.cpp:190-210`), where B13 intends a named refusal.
Checked: `UpdateBlocking` has one caller (`:172`). KG-149 records the missing bound and KG-151 that
archiving falls behind; neither says the gate stays open, and B13 is written for "archiving fails".
Proposal: evaluate free space on a 1 s tick independent of attempts, and close on "a sealed segment is
owed and the reserve is reached" rather than on the last attempt's result. Trade-off: one `statvfs` a
second off the reactor, and writes refused while a slow archive is still succeeding.

### 08-7. `WalArchiver::Stop` can miss a command just spawned and then wait for it without bound

Lens: risk
Severity: low
Confidence: high for the code path; low for its likelihood
Where: `src/server/wal_archive.cpp:114-127`, `:226-246`, `:296-325`
Scenario: with no `archive_command_timeout_s`, (a) `Stop` loads `child_` as 0 between the archiver's
`posix_spawn` and its store at `:237`; no signal is sent and the join lasts as long as the command.
A server's stop then hangs at its end. (b) `Stop` signals a command whose `SIGTERM` handler exits 0;
`ended` is set only on the bounded path, so the attempt returns OK and the segment is counted archived.
Checked: the comment at `:297-301` states the rule for a signalled command, and only the bounded path
applies it. (b) has no consequence found: no call of `Stop` but the destructor's was found in
`expeditor.cpp`, so no checkpoint recycles after it, and the next start offers the segment again.
Proposal: route the unbounded command through the same polling loop with an infinite bound, reading
`stop_requested_`. Trade-off: one wake per `kChildPoll` while a command runs.

### 08-8. `sys.tables` and `sys.relation_stats` scan `sys.tables` once a relation, and a drop that commits in between refuses the whole view

Lens: perf, risk
Severity: low
Confidence: high for the cost; medium for the race
Where: `src/server/sys_views.cpp:417-426`, `:949-955`, `src/catalog/catalog.cpp:1730-1738`
Scenario: cost, per statement over the view: `GetSysTableRow` reads the whole `sys.tables` chain and
decodes every row, once for each of N relations, so N squared row decodes on one reactor with no yield.
Race: a monitoring session lists the relations; on another core `DROP TABLE t` then commits; the loop
reaches `t`, `ScanAll` skips the mark of a settled deleter (`catalog.cpp:118-129`) and the statement
fails `NotFound: no sys.tables row for this oid`.
Checked: a `REPEATABLE READ` reader opened before the drop is not stuck on it: the drop overwrites the
`sys.objects` row in place, so the filtered list leaves the relation out (`ddl-transactional.md` 5a).
What is left is the window between the list and the row read. The code comment refuses a missing row on
purpose, for a damaged catalog.
Proposal: read `sys.tables` once into a map by oid, before the list. Trade-off: a relation created
between the two reads has no row and needs one re-read before it is called damage.

### 08-9. `CurrentRootOf` answers the descriptor page as the root when the anchor cannot be read

Lens: risk
Severity: low
Confidence: high
Where: `src/server/sys_views.cpp:491-504`
Scenario: the pool is full and the anchor's `GetForRead` answers `ResourceExhausted` (or `IoError`).
Only `Corruption` is passed on, so `sys.tables.root_page_id` names the descriptor page, and
`sys.relation_stats` computes the tree's shape from that page. An operator following the page id with a
page-level view reads the wrong page.
Checked: the fallback is right for a relation with no anchor, which returns earlier (`:494`). Nothing in
the engine reads the value back.
Proposal: return every failed status. Trade-off: the view is refused under a full pool, as others are.

### 08-10. A restore checks the build after it has read the incrementals' files, and never the base's build in a chain

Lens: risk
Severity: low
Confidence: high
Where: `src/server/restore.cpp:538-546`
Scenario: a chain taken by another build is restored. Each member's files are checksummed before the
build is compared, and only the last member's build is compared; a base from another build is not named.
Checked: `backup.md` B9 puts the build first. Where the builds differ the outcome is mostly time lost:
the log replayed is the last member's, whose build is checked.
Proposal: run `CheckBackupBuild` over the base and every member before the first `VerifyBackupFiles`.
Trade-off: none found.

### 08-11. Dead weight in the slice is one constant

Lens: dead
Severity: low
Confidence: high
Where: `include/kds/server/gather_look.hpp:46`
Scenario: `GatherLook::kReasons` has no reader in `src`, `include` or `tests`.
Checked: the linker's other candidates here are test seams: `BackupControl::active`
(`tests/backup_restore_test.cpp:606`) and `WalArchiver::Kick` (`tests/backup_archive_test.cpp:405`).
Proposal: delete the line. Trade-off: none.

## Recorded and still open

- H44 (`docs/pending/v3-4-and-architecture-audit.md:875`): `sys.indexes` visits every entry of every
  index, and `sys.relation_stats`, with `SHOW BUDGET`, every btree's leaf count, whatever the projection
  (`sys_views.cpp:808-809`, `:971`), in one unyielding run on the reactor.
- G31 (`docs/pending/archiver-stalls-on-a-hole-among-leftover-segments.md`): the archiver starts at
  `lowest_segment()` and never passes a hole (`expeditor.cpp:1682`).
- KG-149: `archive_command` has no bound unless one is set. 08-6 (b) and 08-7 build on it.
- KG-150: backup threads start after startup. KG-151, KG-152: the archive's cost and its provisional constants.
- KG-144: a restore leaks pages. KG-392: no cell for an unreadable archive. KG-538: a time's resolution.
- KG-477: the owed mark clears before the torn-page check; an incremental's parent is verified on the reactor.
- KG-512: a volume and its restore share an identity.
- KG-553: PROMOTE over an empty archive directory promotes short; lineage is read from file names only.
- KG-486: every `CALL` is recorded under fetch id 0, so a template's cost is not separable.
- KG-212, KG-213: statistics records dropped when a part is busy, and the record's unpriced words.

## Checked and sound

- START reads the durable redo start and pins it in one hold; recycling and reclaim take the lower of the two.
- STOP's order: tail copied, BACKUP_END appended and sealed, log synced, maps laid over the copy; a retry reuses its first capacity.
- Incrementals: `MustCopyPage`, then `AssembleChain` checks every page of the result against the last member's table; `CheckChain` compares identity and order.
- `TimeMarks` stops at the first later mark; `CutLogAt` zeroes the cut segment before it removes the later ones.
- A damaged archived segment in the middle is refused (`stopped_early`).
- Standby: fetch, check, rename, sync, apply; a crash between rename and apply re-applies, and a position inside a segment refetches it whole.
- PROMOTE refuses an unreadable archive and a segment that vanished after it was listed; the marker lands before the server opens.
- The fail-closed gate covers a `CALL`'s body: each write goes through `DispatchInner` (`command_dispatcher.cpp:2406-2410`), and the load stream asks for itself (`:12046`).
- Statement statistics are recorded under a tried latch (one clock pair, one hash lookup, no allocation after a shape's first); session waits are copied between two id checks.
