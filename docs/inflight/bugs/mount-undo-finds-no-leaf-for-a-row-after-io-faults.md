# After a log fail-stop, a reboot's undo does not find a rolled-back row where its record says, and refuses the mount

**What is wrong.** `ckdbs-sim` seed `1000000001324` with `--faults io`
injects failed page writes and then a failed log sync. The log fail-stops,
and the harness reboots the instance. Recovery's undo pass then refuses
the mount:

```
seed=1000000001324 iteration=0: reboot failed: recovery of core 0: undo: undo: row id 4
  is in no leaf from page 153 rightward, where its key sorts
  [armed op 12 page-fail-write; armed op 29 page-fail-write; abandoned checkpoint
  after op 47: injected fault: page-fail-write; fired 1 by op 48; armed op 49
  log-fail-sync; armed op 50 page-fail-write; fired 1 by op 54;
  log fail-stopped after op 54]
```

Undo, rolling back a loser, descends to the leaf where row id 4's key
sorts and walks right from page 153 without finding the row. The volume
then does not open. `wal.md` §6 item 5 says that a failed log write or
sync stops the log until a restart, that the restart's recovery replays
the durable prefix, and that "the next mount's undo retires the
placement from its durable undo record". So a mount refused after a
fail-stop is a defect. Which relation's row id 4 undo was looking for is
**not established**. The minimized history below has two candidates: `a0`
(a btree) deletes `id = 4` inside an open `REPEATABLE READ` transaction,
and `t3` (a btree) takes a named insert of `id = 4`. Which loser record
undo was applying, and what the failed page writes left on disk under it,
is not read yet.

**Verified at** `v3.6.10` (`6d7bdcfcc`), on the Termux (Android,
aarch64) host running `scripts/bs/sim-forever.sh`, with a local
portability patch: an Android API level target, `libandroid-execinfo`, a
`const_cast` `atomic_ref` load in `page_latch.hpp`, `sched_setaffinity`
for `pthread_setaffinity_np`, an `RWF_NOWAIT` define, and `errno N` for
`strerrorname_np`.
Nothing in that patch touches recovery, the WAL, the buffer pool or the
fault devices. Seen again on `v3.7.0` (`a0892a26e`), below. Not yet run
on `v3.7.1` (`97bcd6975`), which sim-forever runs from 2026-12-10, nor on
an x86-64 Linux host.

It was found in sim-forever's round for one-core seeds `1000000001320..`.
All 9 of that seed's `--faults io` cells failed with the same line: modes
`clean`, `sync-crash` and `crash`, each under profiles `uniform`,
`zipfian` and `colliding`. The 18 cells with `--faults none` and
`--faults grow` passed. Across 432 rounds on `v3.6.10` (3,456 one-core
seeds), it is the only one-core seed that failed.

**Smallest reproduction known.** It is deterministic.

```
ckdbs-sim --seed 1000000001324 --ops 1500 --iterations 2 --mode clean \
          --profile uniform --faults io --fault-rate 40
```

The minimizer reduced the history from 1,500 ops to 55 in 195 replays,
and `--replay` of the reduced case fails the same way twice. The reduced
case keeps:

- the DDL: heaps `t0`, `t1`, `p0` and `k0` (`k0` a heap with a composite
  key), btrees `t2`, `t3`, `t4`, `c0` (an FK child of `p0`) and `a0` (under
  the assertion `a0_cap`, `COUNT(*) <= 3` by `v`); `DROP TABLE` of `t2`
  and `t0`;
- `PURGE DROPPED COLUMNS FROM t1`;
- explicit transactions with `FOR UPDATE` reads, one committed;
- an open `REPEATABLE READ` transaction that inserts into `t4`, `t3` and
  `a0`, deletes `a0`'s id 4, inserts `t1` and `a0` again, and sends
  `ROLLBACK`;
- the faults: `page-fail-write` twice early, a checkpoint abandoned on
  one, then `log-fail-sync` and `page-fail-write` before that `ROLLBACK`;
  the log fail-stops after the named `INSERT INTO t3 ... (4, ...)` that
  follows.

The case file is
`~/sim-forever/failures/20261204T151034Z-seed-1000000001324_mode-clean_faults-io_profile-uniform/case.sim`
on that host. It is not committed, and the seed reproduces it.

**On `v3.7.0`, two more seeds and a heap form, each reduced to a dozen
ops.** sim-forever on `v3.7.0` (`a0892a26e`, 878 rounds, 7,024 one-core
seeds) failed this way at two more seeds, again in their `--faults io`
cells only:

- `1000000014256`, 6 cells (`clean`, `sync-crash`, `crash` under
  `uniform` and `zipfian`): `undo: row id 549755813892 is in no leaf from
  page 156 rightward, where its key sorts`, with `log fail-stopped after op
  44`. It is the btree form above.
- `1000000012506`, 3 cells (the three modes under `colliding`): `undo: row
  id 549755813889 is no longer at page 134 slot 3 (found nothing); a heap
  or catalog page never moves a row, so the page is not the one the record
  was written against`, with `log fail-stopped after op 22`. It is the same
  refusal on a heap.

Neither needs a failed page write. The only fault is `log-fail-sync`. The
minimizer took `1000000012506` from 1,500 ops to 9 and `1000000014256` to
13, and `--replay` of each fails the same way:

`1000000012506` (heap):

```
CREATE TABLE t0 (id int64 PRIMARY KEY, v int64, name varchar) SPARE 1 HEAP
BEGIN ISOLATION LEVEL REPEATABLE READ
INSERT INTO t0 (v, name) VALUES (2, 'ujmi')
INSERT INTO t0 (id, v, name) VALUES (549755813888, 4, '<long>')
  -- fault: log-fail-sync armed
INSERT INTO t0 (id, v, name) VALUES (549755813887, 3, '<long>')
INSERT INTO t0 (v, name) VALUES (4, 'ovmvwwoavrhllmg')
UPDATE t0 SET v = 2 WHERE v = 4
ROLLBACK
UPDATE t0 SET name = '...' WHERE id = 3
```

`1000000014256` (btree `t2`):

```
CREATE TABLE t1 (...) SPARE 1 HEAP;  CREATE TABLE p0 (...);  CREATE TABLE t2 (...)
INSERT INTO t2 (id, v, name) VALUES (549755813888, 264, 'fkhq')
INSERT INTO t2 (v, name) VALUES (987, 'ckkvwjwgys')
BEGIN ISOLATION LEVEL REPEATABLE READ
INSERT INTO t2 (v, name) VALUES (703, '<long>')
  -- fault: log-fail-sync armed
INSERT INTO t2 (v, name) VALUES (192, 'bolof')
INSERT INTO t1 (id, v, name) VALUES (549755813888, 633, '...')
INSERT INTO t2 (v, name) VALUES (973, '<long>')
UPDATE t2 SET v = 636 WHERE id IN (549755813892, 0, 549755813892)
ROLLBACK
INSERT INTO p0 (v, name) VALUES (119, 'iiii')
```

The two have one shape. An explicit `REPEATABLE READ` transaction inserts
a row whose id is issued above a named key of `549755813888`, then
updates that row, with a log sync failure armed between. It sends
`ROLLBACK`, one more write follows, and the log has fail-stopped by the
reboot. Which statement's sync failed is not read. The mount's undo then
looks for the updated row and does not find it where its record says. In
`1000000014256` the row is `549755813892`, which the `UPDATE` names. In
`1000000012506` the `UPDATE` moves the row with `v = 4`, inserted after
the named key, and by the issue order that row is the refused
`549755813889`. Whether the rollback's own compensation reached the page
before the stop (`wal.md` §6 item 5 says it must not) is the first thing
to read.

The case files are under
`~/sim-forever/failures/20261209T185603Z-seed-1000000012506_mode-clean_faults-io_profile-colliding/`
and
`~/sim-forever/failures/20261209T223418Z-seed-1000000014256_mode-clean_faults-io_profile-uniform/`
(`case.sim`) on that host. They are not committed; the seeds reproduce
them:

```
ckdbs-sim --seed 1000000012506 --ops 1500 --iterations 2 --mode clean \
          --profile colliding --faults io --fault-rate 40
ckdbs-sim --seed 1000000014256 --ops 1500 --iterations 2 --mode clean \
          --profile uniform --faults io --fault-rate 40
```

**What it costs.** A refusal: the volume does not mount after a log
fail-stop, so the instance cannot restart without help. No wrong answer
is shown. It ranks below a quiet wrong answer and above a slow one,
because the data stays out of reach until it is repaired by hand.

**One mechanism with this shape is found and fixed** (AUDIT_001 18-1,
`RecoveryUndo`, `docs/spec/wal.md` §12). A transaction inserts a row, writes
it again and rolls back; the crash keeps the rollback's last `SLOT_RETIRE` and
loses the `TXN_ABORT` after it. The mount undoes the transaction again, newest
record first: the update's record finds no row and refused the mount, before
the insert's record, which accounts for it, was read. Both messages above are
that refusal, on a btree and on a heap. Cut at every record by
`PackedRowCrashTest.ARollbackOfAnInsertedThenWrittenRowCutAtEveryRecordMounts`.

**What keeps this file open.** That these three runs took that path is not
shown. Their case files are on the other host, and the seeds no longer draw
these histories: on `audit-001-recovery`, over the source of `v3.7.12`
without the fix, all three commands above end `SIM ok`. Replaying one of the
case files over a build with the fix closes it.
