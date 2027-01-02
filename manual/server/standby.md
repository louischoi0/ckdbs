# A Warm Standby

How to run a second server that follows a primary's WAL archive, and how to
make it the server when the primary is lost. Verified against
`src/server/standby.cpp`, `src/server/standby_endpoint.cpp` and
`src/server/main.cpp`; the design is `docs/spec/standby.md`, and archiving and
backups are [backup-restore.md](backup-restore.md).

---

## 1. What it is

A standby is a `kds_server` on another host. It starts from a backup, applies
each log segment the primary archives, and keeps doing so. **It answers no
query** until you promote it. Then it finishes recovery, as a server does after
a crash, and serves.

- **Nothing fails over by itself.** You decide that the primary is gone, you
  stop it, and you say `PROMOTE`.
- **A failover can lose the last commits**: those that had not reached the
  archive. Section 2 says how many seconds of them.
- A client is not redirected. Point it at the promoted server yourself.

## 2. The primary: archive, and bound the loss

```
archive_dir = /archive/kds        # or archive_command
wal_seal_interval_s = 10          # 0, the default: a segment leaves only when it is full
```

The standby reads the archive as a directory of its own host: a mount both hosts
see, or whatever an `archive_command` copies to. **Keep the archive off the
primary's host and disk**: the bound below counts a commit as safe once it is in
the archive. Whatever carries a segment must
write it under another name and rename it, or fill it from its start: a file is
taken as arrived once it has its full 64 MiB. Compressed or encrypted segments
([backup-restore.md](backup-restore.md) section 4a) have to be put back into
plain files, under their own names, first.

**What a failover loses.** A commit is in the archive at most

> the interval + up to 1 s until the archiver looks + the time one 64 MiB segment takes to copy

after it was made, while archiving keeps up and no statement holds the server's
first core, which delays the seal by its own length. **It is not the interval alone**:
at an interval of 5 s, with the archive on the log's own drive, the oldest commit
outside it was up to 6.1 s old on a quiet server and 7.4 s under load. With the
interval at `0` there is no bound: a server that writes little can hold hours of
commits. While archiving fails, nothing bounds it but the log's disk: watch
`wal_archive_failures` and `wal_archive_lag_segments` in `SHOW META`.

Each seal archives a whole 64 MiB. An interval near the time a segment takes to
fill costs throughput: at 1 s, 38 % under one write-heavy load. At 60 s no cost
was found under the same load, which fills a segment sooner than that, so none was
sealed for its age.

**Keep the segments a standby still needs.** `kds_backup.py expire` removes
archived segments below the oldest backup it retains, and does not know of the
standby. A standby that was down for longer finds its next segment gone, waits
for it, and has to be laid out again.

## 3. Lay the standby out

1. Take a backup of the primary ([backup-restore.md](backup-restore.md)), with
   its archive on, and put it where the standby's host reads it.
2. Write the standby's configuration as the server it will become: its own
   `data_file`, `wal_dir`, `port`, `buffer_pool_frames`, TLS files and users
   file, and **an `archive_dir` or `archive_command`**, which it does not use
   until it is promoted. `data_file` and `wal_dir` must hold nothing. Run the
   primary's build.
3. Start it:

```sh
kds_server --config /etc/kds/standby.conf \
           --standby-from /backups/2026-12-31 --standby-archive /archive/kds
```

Later starts leave the backup out, and resume from the standby's own restart
point:

```sh
kds_server --config /etc/kds/standby.conf --standby-archive /archive/kds
```

The file `<data_file>.standby` marks the volume, and a server refuses to serve
one that has it. **Move the two together, never delete it by hand, and never
reach the data file by a hard link**, which the refusal does not see.

| Key | Default | Meaning |
|---|---|---|
| `standby_promotable` | `on` | `off`: `PROMOTE` is refused |
| `standby_reads` | `off` | `on` is refused at startup: no standby answers a query yet |

## 4. Watch it

The port answers four statements: `SHOW STANDBY`, `PROMOTE`, `STOP` and `PING`.
With `auth = scram` the first three need an `admin` user.

```sh
tools/ckdbs_cli.py --port 15432 SHOW STANDBY
```

| Column | Meaning |
|---|---|
| `state` | `laying-out`, `following`, `halted` or `promoting` |
| `lineage` | the history followed, as 16 hex digits, the form in the archive's file names. The primary's `wal_lineage` in `SHOW META` is the same number in decimal |
| `applied_lsn` | how far the log is applied; the primary's `wal_append_lsn` less this is how far behind it is |
| `last_mark_time` | when the primary finished the last checkpoint applied (UTC) |
| `restart_lsn` | where a restart of the standby resumes |
| `next_segment` | the segment it waits for |
| `segments_not_applied` | what the archive holds from that segment on |
| `problem` | why it is halted, or why the archive cannot be read |
| `promotable` | `standby_promotable` |

**`halted`** means that the next segment is there and was refused: damaged,
another volume's, or not readable or copyable (`problem` says which).
The standby asks for it again every 10 seconds: put a whole copy in its place and
it goes on. A segment that is missing is waited for, and is no problem by itself:
`next_segment` standing still while the primary archives is.

`STOP`, or a signal, ends it cleanly.

## 5. Fail over

**First, whether to.** A primary that can be started again on its own disk loses
no commit (under `durability = relaxed`, only those of its last moments). A
promotion loses what section 2 says.

1. **Stop the old primary, and make sure it stays stopped**: its process, its
   service unit, its host, or its network. **Nothing in either server does this
   for you.** Two servers that both take writes are two histories, and no tool
   joins them.
2. **Compare the archive with the standby.**

   ```sh
   tools/ckdbs_cli.py --port 15432 SHOW STANDBY
   ls -lv /archive/kds/kds-<lineage>-*.log | tail -3     # the lineage SHOW STANDBY prints
   ```

   Go on when `state` is `following`, `segments_not_applied` and `problem` are
   empty, and `next_segment` is one past the newest file listed. Anything else
   means that `PROMOTE` would stop before `next_segment`: that file is missing,
   damaged, or shorter than 67108864 bytes. If something is still copying it,
   wait.

   **An archive whose mount is missing looks like an empty directory**, and the
   standby cannot tell the two apart: an empty listing is a reason to stop.

   If the old primary's disk can be read, its `data_file` and `wal_dir`
   together, opened by `kds_server` on another host, lose nothing: prefer that.
   Otherwise, with its process stopped, copy each `wal-0-<n>.log` of its
   `wal_dir` from `next_segment` on to `kds-<lineage>-<n>.log` in the archive,
   under another name first and then renamed; no `.tmp` and no `.body` file. The
   standby takes the sealed ones. The last is usually unsealed, and the standby
   reads `halted` at it, `damaged or was never sealed`: remove that copy from the
   archive, and the comparison above holds within 10 seconds.
3. **Promote.**

   ```sh
   tools/ckdbs_cli.py --port 15432 --timeout 600 PROMOTE
   ```

   It applies what the archive held at that moment, finishes recovery, and
   answers when the new server listens, on the same port. That took 0.7 s on a
   quiet server and 4.6 to 6.8 s under load, on one development host. The answer
   names the point reached and, in `segments_not_applied` and `problem`, any
   segment left behind and why. The session then closes. **A client that gives up
   first does not take the promotion back**: connect again and ask `SHOW STANDBY`,
   which a promoted server refuses.
4. **Take `--standby-archive` out of its service unit now**: a promoted volume is
   refused under it, at the next restart. Point the clients at the server, and
   take a backup of it at once: it has a lineage of its own, and no backup yet.

`PROMOTE` is refused, and the standby follows on, where the archive cannot be
read. If the process ends during a promotion, start it again: with
`--standby-archive` if `<data_file>.standby` is still there, and as an ordinary
server if it is gone.

**The old primary does not come back as it was.** Lay it out again as a standby
of the new one, from a backup of the new one, onto an empty `data_file` and
`wal_dir`.

## 6. Switch over on purpose

A server that is stopped archives nothing more, so its last segment stays behind.
To lose nothing, with `wal_seal_interval_s` set on the primary:

1. End the clients, then commit one more row on the primary.
2. Read `wal_append_lsn` from its `SHOW META` and divide it by 67108864. Wait
   until `wal_archive_next_segment` is above that quotient. If it is not within
   the interval and a few seconds, commit another row and read both again: a seal
   fell between the commit and the reading.
3. Stop the primary, and go on from step 2 of section 5.

## 7. Refusals and what to do

| Message | Cause | What to do |
|---|---|---|
| `... is a standby's volume (...): ... it is not started as a server` | a standby's volume started without `--standby-archive` | follow with it, or promote it |
| `standby: ... exists; a standby is laid out onto nothing` | the target holds a data file | an empty `data_file` and `wal_dir` |
| `standby: ... is a layout that did not finish` | the first start was cut off | remove the data file, `wal_dir` and the marker, and lay it out again |
| `standby: ... is a standby already` | `--standby-from` on one laid out before | `--standby-archive` alone |
| `standby: ... is not a standby's volume; ...` | `--standby-archive` on a volume that was promoted, or never laid out | start it as an ordinary server if it was promoted |
| `standby stopped: ...; seed the standby again from a backup` | a page or the local log cannot be repaired | remove the data file, `wal_dir` and the marker, and lay it out again |
| `standby: another process follows with this volume` | a second follower | leave the first |
| `standby: the WAL archive <dir> does not exist` | mistyped or not mounted | fix the path |
| `... this instance is a standby and answers SHOW STANDBY, PROMOTE, STOP and PING alone` | a query sent to a standby | send it to the primary |
| `PROMOTE ...: standby_promotable = off` | the key | start it again with the key on |
| `...; not promoted, and following still` | the archive could not be read, or lost a segment since `PROMOTE` was sent | mount the archive and ask again |
| `the standby is promoted and its server did not start: ...` | the promotion stands and the server's own start failed | fix what it names and start `kds_server` as any other |

## 8. Not tried

A standby of a standby, and two standbys on one archive. A promoted server begins
with cold statistics and an empty cache, as a restored one does.
