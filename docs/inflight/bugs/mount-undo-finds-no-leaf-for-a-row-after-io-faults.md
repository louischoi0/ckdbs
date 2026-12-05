# After injected page-write and log-sync failures, a reboot's undo finds no leaf for a row and refuses the mount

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
aarch64) host running `scripts/bs/sim-forever.sh`, with the same local
portability patch `mc-crash-run-reads-an-aborted-append.md` describes.
Nothing in that patch touches recovery, the WAL, the buffer pool or the
fault devices. Not yet run on `v3.6.11`, on `v3.6.12` (`90716c791`) or on
`dev` at `2ad2b8c19`, nor on an x86-64 Linux host.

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

**What it costs.** A refusal: the volume does not mount after a log
fail-stop, so the instance cannot restart without help. No wrong answer
is shown. It ranks below a quiet wrong answer and above a slow one,
because the data stays out of reach until it is repaired by hand.

**Fix.** Not known. The first step is to read the reduced case's log at
the reboot: undo's loser records for row id 4, the relation they name,
and leaf 153 and its right siblings as the failed page writes left them.
