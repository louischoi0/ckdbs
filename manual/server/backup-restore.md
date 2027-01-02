# Backup and Restore

How to take a backup of a running `kds_server`, keep a WAL archive, verify,
list and expire backups, and restore - to a backup's stop or to a later LSN.
Verified against `src/server/backup.cpp`, `src/server/restore.cpp`,
`src/server/wal_archive.cpp`, `src/server/main.cpp` and
`tools/kds_backup.py` (BR, `instructions/v3.0.0/workorder-br-backup-restore.md`;
the design is `docs/spec/backup.md`).

---

## 1. What a backup is

A backup is a **directory with a manifest**. A directory without a
`backup_manifest` is not a backup.

```
<dir>/backup_manifest       written last, synced; its last line checksums the rest
<dir>/kds.db                the data file (path B's copy, or a snapshot's)
<dir>/wal/wal-0-<n>.log     the log segments from the backup's start to its stop
```

Every backup has a **start** and a **stop** (both LSNs). Restoring it is
mount recovery from the start, and **the restored instance does not open
until its recovery has passed the stop**. A backup carries its own log for
that window, so it restores with the WAL archive off.

The users file and the TLS key and certificate are configuration, not data:
they are never in a backup. Keep them with your configuration.

Two ways to take one:

| Path | The data file comes from | Needs |
|---|---|---|
| **B - base backup** | the server, which copies it while serving | nothing |
| **D - snapshot** | an atomic snapshot you take between START and STOP | a snapshot that freezes the filesystem (LVM, ZFS, btrfs), or `scripts/backup/snapshot-freeze.sh` |

One backup runs at a time.

## 2. Path B: a base backup

```sh
tools/kds_backup.py base --target /backups/2026-10-12
```

This runs, on the server:

| Statement | What it does |
|---|---|
| `BACKUP START '<label>'` | pins the log from the durable redo start (the start LSN) and logs `BACKUP_BEGIN` |
| `BACKUP COPY TO '<dir>'` | the server copies its data file into `<dir>/kds.db` on a thread, under a write fence so no page is copied half-written; returns at once |
| `BACKUP STATUS` | `copying=1` until the copy is done (`pages_copied=`, `data_pages=`) |
| `BACKUP STOP TO '<dir>'` | copies the pages the file grew, logs `BACKUP_END` (the stop), copies the maps, then on a thread copies the log and writes the manifest; the pin is released after |

`BACKUP STATUS` says `state=idle last_outcome=done` when the backup is
whole. The directories are paths **on the server's host**. The statements
need the admin role and run only outside an explicit transaction.

The copier runs at up to 256 MiB/s (`[provisional]`). While it copies, a
write to the data file that meets the page range being read waits for that
read (`SHOW META`: `backup_fence_writes_waited`).

### 2a. An incremental backup

```sql
BACKUP START 'mon';
BACKUP COPY TO '/backups/mon' INCREMENTAL FROM '/backups/sun';
BACKUP STOP TO '/backups/mon';
```

An incremental copies only the pages that changed since its parent, a
path B backup this build wrote (it carries a page table, `kds.crc`).
The parent may itself be an incremental; a chain is a full backup and at
most 8 incrementals. The copier still reads the whole data file - the
saving is in what is written and kept, not in what is read. Its directory
holds a sparse `kds.db`, the list of the pages it holds (`kds.pages`), its
own page table and its own log. **It is not restorable alone**: a restore
names the whole chain, oldest first.

```sh
kds_server --restore-from /backups/sun \
           --restore-incremental /backups/mon \
           --restore-incremental /backups/tue --config new.conf
```

The chain is checked before anything is written: each member must name the
one before it, so a missing, reordered or foreign member is refused, naming
it. The data file is laid down from the chain and every page is checked
against what the last member read; then the restore is the last member's -
its stop, and its archive for a target past it. Keep every member of a
chain until its last one is expired; a build before this one refuses an
incremental's manifest by its format.

## 3. Path D: a snapshot backup

```sh
tools/kds_backup.py snapshot --target /backups/snap-1 \
    --command 'scripts/backup/snapshot-lvm.sh vg0 data /srv/kds/kds.db'
```

`kds_backup` runs `BACKUP START`, then your command (with `KDS_BACKUP_DIR`
and `KDS_BACKUP_ID` set), then `BACKUP STOP TO '<dir>'`. Your command takes
an atomic snapshot of the volume holding the data file and either copies the
data file into `$KDS_BACKUP_DIR/kds.db` or keeps the snapshot elsewhere (you
then name its data file at restore).

**The snapshot must be atomic**: every write the kernel accepted in it, none
half in it. An LVM, ZFS or btrfs snapshot is; so is
`scripts/backup/snapshot-freeze.sh <server-pid> <data_file>`, which stops the
server process (`SIGSTOP`), copies the data file and resumes it - for hosts
with no snapshot-capable volume (the server stalls for the copy). A cloud
disk snapshot that does not freeze the filesystem is a crash image and may
hold a torn page, which the backup and the restore refuse (§8). A power
cut of the running server is different: its mount heals a torn data page
from the page image the log holds for it.

**The log does not come from the snapshot.** `BACKUP STOP` copies the
window's segments into the backup after the snapshot, so a separate WAL
volume needs no second snapshot and no ordering.

**The snapshot is the one taken between START and STOP.** One from before
START's redo start, or with a page written after the point restored to, is
refused by the restore, and by `--verify-backup` with `--restore-data`.

## 4. The WAL archive

Set one of these in `kds.conf`:

```
archive_dir = /archive/kds          # copy, fsync the file, fsync the directory
archive_command = cp --reflink=never %p /archive/kds/%f   # exit 0 means durable; %p path, %f name
```

Archiving is on when either is set; setting both is refused at startup.
Every sealed segment is archived, in order, as
`kds-<lineage, 16 hex>-<segment>.log`. **No segment is removed from the log
before it is archived.** `SHOW META`: `wal_archive_next_segment`,
`wal_archive_lag_segments`, `wal_archived`, `wal_archive_failures`,
`wal_archive_blocking`, and while failing `wal_archive_last_error`.

A failure is retried with backoff (1 s doubling to 30 s). If the archive
keeps failing **and** the WAL filesystem has less than 4 segments (256 MiB)
free, every statement that writes the log - `INSERT`, `UPDATE`, `DELETE`,
`CREATE`, `DROP`, `ALTER`, `PURGE`, `REINDEX`, `WAYSTONE` - is refused with `ERR` naming the
archive's failure, until archiving recovers. Reads go on. Fix the archive
destination; nothing else is needed.

`archive_dir` never overwrites: a name already present with the same bytes
is skipped (a restart), and with different bytes stops archiving with
`wal_archive_last_error`. An `archive_command` must be idempotent.

**An `archive_command` copies the bytes and lets go of the file.** A server
built with `-DKDS_WAL_SEGMENT_POOL=ON` (the default) and run at two cores
or more reuses a retired segment's file as a later segment's body, so
nothing may hard-link, copy by reference (`cp --reflink=always`, a
snapshotting copy) or keep open a file of `wal_dir` once the command has
exited 0: what it holds would then be read, or written, as another
segment. A link or a shared copy that exists when the segment is retired is
detected and the file is deleted instead of reused; one made later is not
detected. On such a server an archived segment, or a backup's, can hold
bytes of earlier segments after its last record; they are never read as
records, and `recovery_torn_tail=1` in `SHOW META` after a clean stop means
the log's last segment was a reused file, not that a write was lost.

**A command that never exits holds the archive**, and with it every segment
after its own. Bound it:

```
archive_command_timeout_s = 300     # 0, the default: no bound
```

A command still running after that many seconds is sent `SIGTERM`, and
`SIGKILL` five seconds later, together with everything still in its process
group. The attempt is a failure - `wal_archive_failures` counts it and
`wal_archive_last_error` names the bound - and the segment is tried again
under the usual backoff. **A command that was signalled archived nothing,
whatever it exited with**: a handler that cleans up and exits 0 does not get
its segment removed from the log. Choose a bound well above the slowest
upload of one segment: a bound below it fails every attempt.

A bounded command runs in a process group of its own, which is how the
signal reaches what it started; a process it moves to another group or
session outlives the bound, and a terminal's Ctrl-C does not reach it. A
server stop ends a bounded command the same way, waiting the five seconds
at most. The key is a boot key, applies to `archive_command` only, and is
refused at startup without one.

**Bound the time a commit stays out of the archive.** Only a sealed segment
is archived, and a segment is sealed when its 64 MiB are full, so a server
that writes little can hold its last commits for hours on its own disk:

```
wal_seal_interval_s = 60            # 0, the default: only a full segment is sealed
```

A segment that has held a commit for that many seconds is sealed and handed
to the archive as it is. A commit then reaches the archive within the
interval and the time one segment takes to archive, **while the server runs
and archiving keeps up**: nothing is sealed ahead of an archive that is
behind, and a server that was stopped leaves its last segment unarchived. To
have everything in the archive before a planned stop: end the clients, commit
one more row, read `wal_append_lsn` from `SHOW META` and divide it by 67108864,
and stop once `wal_archive_next_segment` is above that quotient; if it is not
within the interval and a few seconds, commit another row and read both again.
(`wal_archive_lag_segments=0` does not say so: it counts sealed segments, and
not the one still being written.)
**The cost is archive space**: each seal archives a whole 64 MiB file, at 60
seconds up to 90 GiB a day for a server that commits all day and fills none;
a compressing `archive_command` removes little of it on a server that reuses
segment files (above), whose tails are not zeroes. A server nobody writes to
seals nothing. A checkpoint follows a seal at the next
`checkpoint_interval_ms`. `SHOW META`: `wal_archive_age_seals`. A boot key, refused at
startup without `archive_dir` or `archive_command`.

**Lineage.** A volume's history has a lineage id (`SHOW META`:
`wal_lineage`). Every restore that opens takes a new one, so a restored
instance archiving into the same place never writes over the original's
segments.

## 4a. Compressed and encrypted backups

The server writes plain files and holds no codec and no key. Compress and
encrypt with tools of your own, after `BACKUP STATUS` says
`last_outcome=done`:

```sh
tar -C /backups -cf - sun | zstd -q | \
    age -R /etc/kds/backup-recipients.txt > /vault/sun.tar.zst.age
```

and for the archive, in the command the archiver runs (section 4):

```
archive_command = zstd -q -c %p | age -R /etc/kds/backup-recipients.txt > /vault/wal/%f.zst.age
```

To restore, decrypt and decompress into a directory and restore from it as
usual (`age -d -i <key file> ... | zstd -d | tar -xf -`; the archive's
segments into one directory under their own names, for
`--restore-archive`). Three rules keep it safe:

- **Use an authenticated cipher** (`age`, `gpg`), never a bare block mode:
  a wrong key or a damaged file must fail in the tool. Should one decrypt
  to garbage anyway, the restore still refuses it: a backup's files before
  it writes anything - every file is checked against the manifest's size
  and CRC32C, and the manifest against its own - and an archived segment,
  which no manifest lists, by its records' checks as it is laid out, the
  layout then taken back.
- **Keep the key out of the command line and the server**: a key file or a
  recipient list, as above; `kds_server` never sees it, so no log line,
  error or manifest can carry it.
- **Verify the plain copy**: `kds_server --verify-backup <dir>` after
  decrypting, before you rely on it.

## 5. Verify, list, expire

```sh
tools/kds_backup.py verify /backups/2026-10-12          # = kds_server --verify-backup
tools/kds_backup.py list /backups
tools/kds_backup.py expire /backups --keep 7 --archive /archive/kds
tools/kds_backup.py expire /backups --keep-since 1760000000 --archive /archive/kds
```

`verify` checks the manifest and every file's size and CRC32C, that every
segment from the start to the stop is present and that the log decodes -
every record's tag and CRC32C - from the start to the stop, and **every data page by
its own CRC32C** (allocated pages against the file's own maps; headerless
pages carry none and never-written pages are zeros). For a snapshot kept
outside the backup, name its data file: `kds_backup verify DIR
--snapshot-data FILE`. On success it stamps `last_verified`, which `list`
shows.

The same page check runs when a backup stops - a data file in the backup
with a page that fails it fails the backup (`BACKUP STATUS`:
`last_outcome=failed`, the pages named) and no manifest is written - and
again when a restore lays a backup out, before it changes anything. `expire` removes the backups outside the
retention (it refuses a retention that keeps none) and the archived segments
of a retained backup's lineage below the oldest retained start of that
lineage. **It never removes a segment a retained backup needs**, and never
touches a lineage no retained backup names (that may be a live history).

## 6. Restore

```sh
tools/kds_backup.py restore /backups/2026-10-12 --config /etc/kds/new.conf
# or directly:
kds_server --restore-from /backups/2026-10-12 --config /etc/kds/new.conf
```

The configured `data_file` and `wal_dir` **must hold nothing**, but what an interrupted
restore of them left (below). The restore checks the manifest, verifies every file, copies the data file as
`<data_file>.restoring` and marks the restore owed in it, gives back the
pages the copy holds as never written (a second read of the data file),
copies the segments, cuts the log at the target, gives the data file its
name, and mounts it: recovery
replays from the backup's start, and the instance opens only once it has
passed the stop. It then serves, or exits with `--restore-only`. Path D: name
the snapshot's data file with `--restore-data <file>` when the backup does
not hold one.

**A restore interrupted before the data file has its name does not open**: a
plain start is refused while `<data_file>.restoring` is there and
`<data_file>` is not. Run the restore again; it removes what the first one
left, in the same `data_file` and `wal_dir`, and starts over.

`SHOW META` on the restored instance prints `recovery_restore_backup=`,
`recovery_restore_start=` and `recovery_restore_stop=` for the mount that
completed it.

## 7. Point-in-time recovery

```sh
kds_server --restore-from /backups/b --restore-archive /archive/kds \
           --restore-target 812345678 --config new.conf
kds_server --restore-from /backups/b --restore-archive /archive/kds \
           --restore-target latest --config new.conf
kds_server --restore-from /backups/b --restore-archive /archive/kds \
           --restore-target-time 2026-12-01T09:30:00Z --config new.conf
```

A target is an **LSN**, `latest`, or a **time**. The restore reads the archived segments after the backup's
stop under the backup's lineage, cuts the log at the first record at or past
the target, and recovers: everything committed before that record is there,
nothing after it is, and a transaction open at the cut is rolled back.
`latest` replays every archived segment, and is refused where one is missing
below another that is there. A target below the stop is refused.

To find an LSN: `SHOW META` prints `wal_durable_lsn`, the log's durable end;
note it before an operation you may want to undo, and restore to it.

**A time** (`YYYY-MM-DDTHH:MM:SS[.ffffff]Z`, UTC, or Unix seconds) is not
recorded per commit: every checkpoint writes a wall-clock mark, and the
restore cuts at the start of the last checkpoint whose mark is at or before
the time. It never restores past the time asked, and it may stop short of
it by up to one checkpoint interval (`checkpoint_interval_ms`) and the time
a checkpoint takes to write its pages (nine tenths of
`checkpoint_spread_percent` of the interval): that is the resolution. The restore prints the LSN it cut at and the mark's time.
**Where the archive ends before the time asked**, that bound does not hold:
the restore opens at the last mark the archive holds, however old, and prints
`WARNING: the archive ends before the time asked`, with the point reached and
the gap, which the instance's log repeats. An instance that was idle up to
the time asked prints the same. A time
whose mark is below the backup's stop, or earlier than every mark, is
refused before anything is laid out; a backup taken by a build before this
one has no marks in its own log, so its time targets resolve only to marks
in the archive written since.

## 8. Refusals and what to do

| Message | Cause | What to do |
|---|---|---|
| `BACKUP START: backup N (...) is open` | one backup at a time | `BACKUP STOP` or `BACKUP ABORT` it |
| `BACKUP ... inside a transaction is not implemented` | inside `BEGIN` | run it in autocommit |
| `BACKUP STOP: ...'s data copy has X of Y pages` | the copy is still running | wait for `copying=0` |
| `BACKUP STOP: ...'s data copy failed` | the copier hit an I/O error | `BACKUP ABORT`, fix the target, take a new backup |
| `BACKUP ABORT: backup N is already being aborted` | another session's abort is waiting for the copier | nothing; that one ends it |
| `BACKUP STOP: <dir> holds <name>` | the directory is not new | a new directory |
| `backup: <dir> has no backup_manifest` | not a backup, or STOP never finished | take a new backup |
| `backup: manifest format N is not this build's` | another build's backup | restore with the build that wrote it |
| `restore: backup N was written by ... (superblock S, ...); this build reads superblock T only` | a backup of an older volume format - every backup taken before superblock 45 (a 52-bit row key) included | restore with the build that wrote it, then move its tables ([server.md](server.md) §7); there is no migration |
| `backup N: wal/wal-0-K.log is ... the manifest says ...` | a file was changed or damaged | use another backup; the restore wrote nothing |
| `backup N: segment K (lsn ...) is not in the backup` | a segment is missing | use another backup |
| `data file: N of M written page(s) fail their checksum (page ...)` | a torn page (a snapshot that did not freeze the filesystem) or damage | take the backup again; for path D use a freezing snapshot |
| `...: the data file was taken before backup N started` / `after the point restored to` | `--restore-data` names a snapshot from another day | name the snapshot taken between this backup's START and STOP; for a later one, a target past the LSN the message gives also works |
| `backup N: its log decodes only to lsn ...` | a damaged segment the manifest's checksum did not catch | use another backup |
| `restore: ... already holds data` | the target is not empty | an empty target |
| `<data_file>.restoring is the data file of a restore that did not finish` | the restore was interrupted | run the restore again |
| `restore: target lsn T is below ... stop lsn` | the target precedes the backup's stop | an older backup |
| `restore: the archive's history ... ends at lsn E ... segment K is missing` | the archive does not reach the target | a lower target, or find segment K |
| `restore: segment K is missing from <dir>, which holds segment(s) ... after it` | a hole in the archive: a segment was deleted, or the server ran for a time with the archive off | find segment K, or name a target LSN at or below the one the message gives |
| `restore: ... does not decode past lsn ...; an archived segment is damaged` / `ScanLog: segment K is damaged` | an archived segment does not read to its seal | find a whole copy of that segment, or name a target below the LSN given |
| `restore: the WAL archive <dir> does not exist` / `cannot be read` / `is not a directory` | the archive path is mistyped, not mounted, or not readable | fix or mount the archive path; the restore wrote nothing |
| `archive_command: its exit could not be read (waitpid: ...)` in `wal_archive_last_error` | the server was started with SIGCHLD ignored and it was set so again after start | start the server with SIGCHLD at its default; the segment is retried |
| `archive_command ran past archive_command_timeout_s = N and was ended` in `wal_archive_last_error` | the command hung, or the bound is shorter than one segment's upload | fix the destination, or raise the bound; the segment is retried |
| `restore of backup N (start ..., stop ...) did not complete; the instance does not open` | the log does not reach the stop, or recovery failed | the message's tail says which; a restore that stops short never opens |
| `ERR ... the WAL archive is failing (...)` on a write | §4's fail-closed | fix the archive destination |

An open backup idle for an hour with nothing running is aborted
(`[provisional]`); a server restart ends any open backup. Neither leaves a
`BACKUP_END`, so neither can be mistaken for a backup.

## 9. What a backup does not do

No compression or encryption in the server (section 4a pipes a backup
through tools of your own), no object-storage target, parallel copy,
concurrent backups or logical dump. A second server that follows the archive
and can take over is [standby.md](standby.md)'s. A torn page in a
crash-consistent snapshot is passed only where the backup's own log
rebuilds it whole - a page written after `BACKUP START` - and the restore
then heals it and checks it; any other torn page is refused by name at
`BACKUP STOP`, `--verify-backup` and the restore.

## 10. A server that authenticates

`BACKUP START`, `COPY`, `STOP` and `ABORT` are `admin` statements. On an
`auth = scram` server name an `admin` user, and on a `tls = on` port ask for
TLS; the options stand before the sub-command:

```
KDS_PASSWORD=... tools/kds_backup.py --user backup_admin \
    --tls-ca /etc/kds/server.crt --host db.example base --target /backups/b1
```

| Option | Meaning |
|---|---|
| `--user <name>` | authenticate by SCRAM-SHA-256. The password is read from `KDS_PASSWORD`; without it, it is asked for on a terminal, and refused where there is none. No option takes a password |
| `--tls` | TLS 1.3, the server's certificate and name verified against the system's CAs |
| `--tls-ca <file>` | the same, verified against this CA or self-signed certificate |
| `--tls-insecure` | TLS with nothing verified, said on stderr. SCRAM has no channel binding here, so this channel does not notice a relay |

`tools/ckdbs_cli.py` takes the same four. `verify`, `restore`, `list` and
`expire` open no session and need none of them.
