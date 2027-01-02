# Standby - a second instance that follows the primary's archived log

What is built and enforcing. Built by HA-AA-001
(`instructions/v3.7.0/workorder-ha-aa-001-a-warm-standby.md`); the operator's
procedures are `manual/server/standby.md`. It rests on `backup.md` (the
backup it is laid out from, the archive it follows, the lineage) and on
`wal.md` §12 (the redo it runs and the undo its promotion runs).

A **standby** is a `kds_server` that applies each segment of another
instance's log as the WAL archive receives it, answers no statement that
reads a page, and becomes an ordinary server when an operator says
`PROMOTE`. The instance it follows is the **primary**. The primary knows
nothing of it: it archives its segments as `backup.md` §3 has it, and nothing
in it changes for being followed.

## 1. The role and its options

**SB1 - One role, two options.** `standby_promotable` (boot key, `on` by
default) is whether it may be promoted: an eligibility, never an act.
`standby_reads` (`off` by default) is whether it answers reads; `on` is
refused `NotImplemented` at every server's boot, since no standby answers one
yet. On an ordinary server neither has any other effect.

**SB2 - Laid out as a restore.** `--standby-from <backup_dir>
--standby-archive <dir>` lays a backup out, or a chain of them, by the
restore's own layout (`backup.md` B2, B4) onto a data file and a `wal_dir`
that hold nothing, and follows. `--standby-archive <dir>` alone follows again
with one laid out before. `--restore-data` and `--restore-incremental` apply
to the first form; every other mode but `--verify-backup`, which runs alone, is
refused beside either.

**SB3 - The marker** `[quiet-wrong]`. `<data_file>.standby` says that a volume
is a standby's. Its pages hold undecided writes and its log is the
primary's: a server started on it would undo, append, and never follow again.
So the marker is durable before the layout writes a byte, `Expeditor::Open`
refuses a data file that has one - one it cannot parse included - and
following is refused without one. It holds its state, `laying-out` and then
`following`, the backup's id and the lineage followed. The follower holds its
`flock`; a second follower is refused. It is found by the data file's real
path, so a symlink is followed; **a hard link, or a data file moved without
its marker, is not seen**.

## 2. Following

**SB4 - The primary's log and nothing else** `[quiet-wrong]`. The next segment
is `kds-<lineage followed>-<n>.log` for the next `n`, in order:

1. looked for every 100 ms; one that is absent, or shorter than a segment, is
   waited for, since a command may still be writing it;
2. copied into `<wal_dir>/incoming`, synced, and checked whole there: the
   volume's identity in its header, every record's tag and CRC, and that it
   continues the applied log and ends sealed;
3. renamed into `wal_dir`, whose directory is synced, and only then applied. So
   no page carries a record the local log lacks, and a refused file never
   enters the log.

A segment that is damaged, foreign, or cannot be read or copied **halts** the standby: it stays up, says
why, and asks for that segment again every 10 s, so a whole copy put in its
place is taken. None is skipped. **The lineage is read from the file's name
alone**: a segment's header carries the volume's identity, which a restored
sibling shares, so a sibling's segment put under this lineage's name is not
told apart by it.

**SB5 - It appends nothing.** The next LSN is the primary's to give. So the
replay (`server/standby_replay.hpp`) is recovery's analysis and redo carried
from segment to segment, with no undo and no checkpoint record, and between
two segments its pages hold writes of transactions not yet decided. Those may
not be read `[quiet-wrong]`: below the visibility floor such a write reads as
committed (`txn.md` §4.1). One thread applies.

**SB6 - The restart point** `[quiet-wrong]`. After a segment in which a
checkpoint run of the primary's completed, every page is written back and
synced, and then page 0 is written with the anchor and the transaction-id
ceiling in one image. A restart replays from there. Its redo start is the
lowest of: the last applied record; the first record of each undecided
transaction; the last mention of each pending leaf; the start of each
assertion's last whole snapshot; and **the begin record of the run completed
before the newest one began**, above which the log holds a whole image of any
page a later write here can tear. The anchor is computed from the replay's own
state and never copied from a checkpoint pair, which speaks for one core.
Local segments below it are removed. The derivation of each term is the header's.

A page the standby tears is healed by that rule. Page 0, a map page, and a page
whose image is missing because the primary's own anchor publish had failed are
refused by name: the standby is then laid out again.

## 3. What it answers

**SB7 - Four statements** (`server/standby_endpoint.hpp`), on the default port
over KWP/1 with the server's own TLS and SCRAM keys: `SHOW STANDBY`,
`PROMOTE`, `STOP` and `PING`. The first three need `admin` where
`auth = scram`. Every other is refused `Unsupported` with its byte position,
and there is no dispatcher in the process that could run one. They read what
the follower publishes in memory, and the archive's directory.

`SHOW STANDBY` is one row: `state` (`laying-out`, `following`, `halted`,
`promoting`), `lineage` (the one followed), `applied_lsn`, `last_mark_time` (the
wall clock of the last `CHECKPOINT_END` applied, `backup.md` B14a),
`restart_lsn`, `next_segment`, `segments_not_applied` (what the archive holds
from `next_segment` on, as `12-14,17`), `problem` (why it is halted, or why the
archive cannot be read) and `promotable`.

Out of descriptors, the endpoint tries its listener every 100 ms, as a server's
does (`protocol.md` §10), and logs nothing: it has no log.

A stop, by `STOP` or a signal, is taken between two segments and publishes a
restart point.

## 4. Promotion

**SB8 - What is promoted to** `[quiet-wrong]`. `PROMOTE` lists the archive once
and applies what it held then, up to the first segment that is missing, damaged
or foreign. That is the log's end, and the reply names each segment left and
why. A primary still archiving cannot hold the promotion off, and no segment past
the last one listed at the ask is applied.

**An archive that cannot be read promotes nothing**: an I/O error, a directory
that is not there, or a segment listed at the ask and gone since refuses
`PROMOTE`, and the standby follows on, since where the log ends is then not
known and a promotion cannot be taken back. **An archive directory already
empty at the ask is not told apart from one with nothing left**, and is promoted
short of what the primary archived.

**SB9 - Promotion is a mount's recovery** (`backup.md` B1). In order:

1. the last restart point is published, and its page-0 image carries **a fresh
   lineage**, drawn for this promotion, so it is durable before anything is
   appended (`backup.md` B12);
2. the marker is removed and its directory synced. **This is the promotion**: a
   crash before it leaves a standby, a crash after it an ordinary volume that a
   crash mount opens;
3. the same process mounts the volume as any server does - analysis, redo, undo,
   the completion checkpoint, the peers - and listens. `PROMOTE` is answered then,
   with `SHOW STANDBY`'s fields but `promotable` as they ended, `state` `promoted` and the new
   lineage, and the session is closed.

So a promoted instance holds exactly the transactions whose commit record lies
in the log it applied, each whole, and what a restore to that point lacks it
lacks too: statistics, Cabin sets and Waystone trails begin empty (`backup.md`
B6a). The promoted server's TLS files and users file, and where the standby is
promotable its core count and pool size, are checked when the standby starts and
not at the failover.

**SB10 - The engine decides no failover.** It detects no failure of another
host, promotes nothing unasked, and **stops nothing of the old primary's**. The
fresh lineage keeps the two archives apart; it keeps no client apart.

## 5. What a failover loses

The commits of segments the standby could not apply: what the primary had not
sealed, not archived, or not yet archived whole. With
`wal_seal_interval_s = n` (`backup.md` B11a) the oldest of them is at most **`n`
seconds, the archiver's look of up to 1 s, and the copy of one segment** old,
while archiving keeps up and core 0's reactor turns. With it `0` a segment
leaves when it fills, and there is no bound in time. While archiving fails,
`backup.md` B13 bounds it and `n` does not. The bound, and the time a promotion
takes, as measured:
`bench/v3.7.11/results-ha-aa-001-s4-v3.7.11-42-g2d08a172e.md`.

## 6. What it does not do

- No read is served, no tail of an unsealed segment is shipped, no commit waits
  for a second copy, and nothing decides, fences or redirects
  (the order's §0.1 and §6 name what follows it).
- A page freed on the primary stays allocated here: a free is not logged. After
  a promotion `sys.volume_census` counts them.
- What was not exercised, and what limits a promotion: `known-gaps.md` KG-553.

## 7. Tests

`tests/standby_replay_test.cpp` (the replay, the restart point and a promotion,
each cut at every write and sync), the follower's and the endpoint's cells
beside it, `scripts/sim.sh` under `--backup` (a standby at each seed, crashed),
and `tools/ha_drill.py`, run by hand: a primary killed under load and its
standby promoted.
