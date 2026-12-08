# WAL-AG-001-S0 - the idle census: what an idle instance writes, and what waits on a run

Stage S0 of `workorder-wal-ag-001-an-idle-instance-writes-nothing.md`,
landed 2026-12-08 on `wal-ag-001-idle-checkpoint-skip` from `61a0993ec`
(`origin/dev`), documents and the census's raw files only. Written by CLA
under the operator's standing go-ahead of 2026-12-08
(go-ahead-achieving-milestone); every mark below is CLA's proposal adopted
under that word, not the operator's own per-item mark.

Tags: `[measured]` read in this stage, with its file; `[source-read]` at
`61a0993ec`; `[archive]` the perf archive at `01a29ad`
(`louischoi0/df-perf-archive`, the local clone), a figure taken from its raw
files; `[design]` CLA's reading.

## 1. The idle census `[measured]`

**Method**: not a performance figure, a count, so no device method applies
(`CLAUDE.md`, "A measurement names its method": the count of calls does not
depend on the device's state). `build-release` at `v3.6.24-7-g61a0993ec`,
`kds.conf.sample` with its paths and port changed and `cores` 1 and 8 (8 is
C02's), a fresh volume each, no session for 330 s, under
`strace -f -tt -y` of every write and sync call. The window is the 295 s
after the mount's first 30 s and before the shutdown's last 5 s: twenty
cadence periods of 15 s. Raw files, the run script and the counter:
`bench/v3.6.24/archive/wal-ag-001-s0-v3.6.24-7-g61a0993ec/`.

| file | `cores = 1` | `cores = 8` | a period |
|---|---|---|---|
| the log (`wal-0-0.log`) | 38 `pwrite`, 1,664 B; 40 `fdatasync` | 40 `pwrite`, 1,760 B; 40 `fdatasync` | 2 writes, 2 syncs |
| the data file (`kds.db`) | 20 `pwrite`, 163,840 B; 40 `fsync` | 20 `pwrite`, 163,840 B; 40 `fsync` | 1 page (page 0), 2 syncs |
| the engine's log (`kdb.log`) | 40 `write`, 28,881 B | 40 `write`, 28,892 B | 2 lines |
| an `eventfd` | 35 `write`, 8 B each | 39 | a reactor's wake, no I/O |

Per minute, either core count: **16.3 sync calls** (8.1 of the log, 8.1 of
the data file), 33 KB to the data file, 350 B to the log, 5.9 KB of lines.

**Every disk write and sync of the window falls inside one cluster a
period**, about 1.5 s long (the run's pace): the begin record's write and
`fdatasync`, the end record's write and `fdatasync`, a data-file `fsync`
(the publish's collection and maps), page 0's write and `fsync` (the
anchor), and the run's two `INFO` lines (`anchor published`, `run:`). The
ticks beside the checkpoint - the 50 ms reclaim and heap-release ticks, the
1 s index-purge, plan-persist and backup ticks, the 1 ms log drain, the
writeback tick with its transaction-id lead - **wrote and synced nothing**
over the window. An idle run appends 88 bytes of log, its own two records
(`[archive]`: the deltas between C02's mount and shutdown runs are 88
bytes).

**H1's premise holds and H2 holds whole**: the checkpoint is every write an
idle instance makes. **Q9 has nothing to carry**: no other idle writer was
found, so no follow-up order is proposed.

The count does not depend on the core count: one cadence run a period for
the instance (`wal.md` §11), whichever core takes it.

## 2. H5 - the log a loaded instance appends a period `[archive]`

The archive holds KDS cases for C02 only (C01, C03 and C04 hold PostgreSQL's
alone), so H5 is read at C02. From `engine.log`'s `anchor published` lines,
the `checkpoint_lsn` difference between two successive runs - the log a run
saw since the last - over the measured window (the first 24 runs of each
file are the load's and the mounts' and are left out):

| case, rep | window runs | smallest | p10 | median |
|---|---|---|---|---|
| DBC02-KDS-0025 r1 | 49 | 23.4 MiB | 471.6 MiB | 527.8 MiB |
| DBC02-KDS-0025 r2 | 49 | 26.8 MiB | 459.6 MiB | 526.4 MiB |
| DBC02-KDS-0025 r3 | 49 | 30.2 MiB | 441.4 MiB | 494.9 MiB |
| DBC02-KDS-0029 r1 | 47 | 179.1 MiB | 320.1 MiB | 388.0 MiB |
| DBC02-KDS-0029 r2 | 47 | 260.9 MiB | 327.8 MiB | 393.2 MiB |
| DBC02-KDS-0029 r3 | 47 | 273.6 MiB | 314.4 MiB | 383.8 MiB |

`cores = 8`, `checkpoint_interval_ms = 15000`. **The smallest is 23.4 MiB,
above 12.8 MiB, so the rule skips no period of these windows** (H5 held at
C02). The test is per core (§4): a core's own log since its last run spans
up to `cores` runs, which only widens the margin. C01, C03 and C04 are not
read; S2's loaded cell reads one load beside the build.

## 3. What waits on a run's records (R4, Q8) `[source-read]`

| waiter | what it reads of a run | under a skip |
|---|---|---|
| **A restore to a time** (`backup.md` B14a) | the last `CHECKPOINT_END` whose time is at or before the target; the cut is that run's begin record, and what committed after it is not restored | **coarser**: a trickle skipped until 12.8 MiB gathered would leave hours between marks (one small write a second appends far below 12.8 MiB in an hour), and a restore to a time would lose that span's commits where today it loses at most a period and a run. **The one waiter that a skip leaves worse** - §4 |
| A backup's start (`backup.md` B3) | the durable redo start `D` at `BACKUP START` | older by at most the skipped log; the backup copies more log, never a wrong start |
| The archive (`backup.md` §3) | sealed segments | nothing: a run seals nothing, and an idle instance seals no segment |
| The recycler (`wal.md` §11 item 4) | `D` | moves less often; holds the skipped log, bounded as the redo is |
| A dropped relation's reclaim (`drop-table.md`) | the durable redo start passing the drop | later, by the same bound; a `DROP` appends records, so §4's time bound forces a run within four periods - **at one core only, as written here; S1's review found that at two cores and above one forced run leaves the other cores' marks below the write and `D` with them, and S1 adds the data floor (`wal.md` §11), which forces each core past it in turn** |
| The warm-up (`wal.md` §3) | every core's first publish | unchanged: a core with no mark runs, so the warm-up ends in `cores` periods as today |
| A restore's own clearing (`backup.md` B2) | the first anchor after the recovery | the mount's completion checkpoint, synchronous, untouched (R4) |
| Mount, shutdown, `SYNC` | their own synchronous runs (`RunGated`, `kAnyCore`) | untouched (R4) |

## 4. What S0 changes in the order's design `[design]`

1. **The mark is per core, not the instance's (Q2 (a) revised to (a')).**
   The anchor is a fold: its redo start is the oldest core's contribution
   (`wal.md` §3, §11). With one instance-wide mark, each run would be taken
   once 12.8 MiB had gathered since *any* core's run, a core's own turn
   would come every `cores` such runs, and its contribution - so the redo
   and the log kept - would age by `cores x 12.8 MiB` (102 MiB at eight
   cores), breaking R3. Measured per core, from the asking core's own last
   published cadence run, a contribution is at most the threshold and a
   period's appends behind the log, which is R3's bound. Still Q2 (a)'s
   base: the append point as that publish left it, so a run's own records
   count toward no later test. The cost: a trickle takes about `cores` times
   the runs an instance-wide mark would; the idle instance is still the case
   of zero, since each core's log since its own run is the other cores' 88
   byte runs at most.
2. **Q3 is revised to (b'), and Q8 marked (b)**: §3's restore-to-a-time
   resolution is a waiter that a skip leaves worse, which is the order's own
   condition for Q3 (b). Revised so that it does not undo the aim: **a run
   is forced only where the log has moved since the instance's newest
   cadence publish and four periods have passed since it**
   (`CheckpointGate::kIdleSkipMaxPeriods`, a constant, so R6 keeps one
   setting). Nothing appended since - the idle instance - is never forced.
   A trickle reads a restore-to-a-time resolution of four periods (one
   minute at the default cadence) against one with the skip off, and keeps
   three runs of four. R4 says a restore is not left worse without the
   operator's word; the standing go-ahead is that word for this proposal
   only, and it is listed first in the close's report.
3. **Q5 (a)** stands as proposed: the test sits in `CheckpointGate::TryEnter`
   after the turn and before the hold, so the asking core's ask is stamped
   and its entry is not, and the core in turn stays in turn.
4. **Q6 (a)** stands: `checkpoint_skip_log_percent`, default 20, 0 to 100,
   0 for every period.
5. **Q9 (c)**: nothing beside the checkpoint was found to report.
6. **Q10 (a)**: the multi-core harness takes `--skip-log-percent` and a
   cell crashes seeds after skipped periods.
7. **Q7 (a)** stands for S2: the idle cell repeated on the build, a trickle
   cell, and a loaded cell, base against build in one window.
