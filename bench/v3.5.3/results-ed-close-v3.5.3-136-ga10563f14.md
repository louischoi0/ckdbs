# ED's close - the interleaved A/B and a restore's time against its log

Measured 2026-11-30 (20:05-20:40 local) on `wf-ed`: **A** ED's opening commit
`4f0157ccb` (`v3.5.3-127-g4f0157ccb`), **B** `a10563f14`
(`v3.5.3-136-ga10563f14`), tree clean. Each a release build
(`CMAKE_BUILD_TYPE=Release`) of a `git archive` of its commit under
`$HOME/bench-runs/ed/src-{A,B}`, built at once in parallel (about 8 min);
binaries copied: A sha256 `a55dc81c95a0...`, B `20401b6d6eb0...` (both built
2026-11-30 20:03:57, copies made after). xfs (`/dev/mapper/fedora-root`),
never tmpfs. Host is P/E hybrid: the driver and every server pinned to CPUs
0-7 (`taskset -c 0-7`). Port 27633 (cell 1), 27634 and 27635 (cell 2).
Server defaults but for the cell's `cores`; `durability` the driver's.
Raw files: `bench/v3.5.3/archive/ed-close-v3.5.3-136-ga10563f14/`.

**What ED's change is.** `CHECKPOINT_END` gains a trailing 8-byte wall time,
one per checkpoint and not per commit; everything else is in BACKUP/restore
paths that a server taking no backup never runs (ED-R6).

## Cell 1 - ED-R6: a server that takes no backup pays nothing

Driver `tools/db_close.py` (unmodified), `--cores 1 --clients 4`, 3 s warm-up,
15 s window, fresh server and data file per cell, A then B per round, three
rounds (the third a separate invocation, `--rounds 1`, after the first
invocation's default pressure cell crashed in round 2, see below). Medians
of three; latency client-side, us; `insert` is the one-row commit cell.

| cell | A stmt/s | B stmt/s | A server CPU us/stmt | B server CPU us/stmt | A p0 / p25 / p50 / p90 / p99 | B p0 / p25 / p50 / p90 / p99 |
|---|---|---|---|---|---|---|
| select-pk 10K | 106,369 | 106,155 | 6.12 | 6.10 | 13.6 / 26.6 / 33.9 / 57.3 / 89.7 | 13.1 / 26.7 / 34.2 / 57.5 / 84.6 |
| update-lit 10K | 6,526 | 7,046 | 16.27 | 15.25 | 129.0 / 244.9 / 268.2 / 451.8 / 13,774 | 129.6 / 250.7 / 270.7 / 419.2 / 11,317 |
| insert (one-row commit) | 12,387 | 11,041 | 8.50 | 9.42 | 126.8 / 255.5 / 268.2 / 364.7 / 678 | 125.9 / 255.1 / 268.0 / 388.2 / 1,269 |

Per-round statements a second, rounds 1/2/3: select-pk A 107,171 / 105,978 /
106,369, B 97,151 / 106,155 / 106,959; update-lit A 5,407 / 13,001 / 6,526, B
6,930 / 13,017 / 7,046; insert A 9,803 / 12,387 / 13,191, B 11,041 / 8,026 /
12,315. `bad` 0 in all 18 runs. Host load average at each run's end, rounds
1/2/3: select-pk 13.1 / 5.5 / 0.8 (A), 10.8 / 6.0 / 1.4 (B); the first round
started minutes after the builds and ran on a loaded host.

**No cost of ED is shown.** The deltas B against A are select-pk -0.2 %
throughput and -0.3 % CPU a statement, p50 +0.9 %; update-lit +8 % and -6 %
CPU; insert -11 % and +11 % CPU. The write cells' deltas are inside this
run's floor: update-lit's rounds ran 5.4K / 13.0K / 6.5K statements a second
under A (a 2.4x spread within one binary) with p50 constant near 270 us, so
the clients, sharing CPUs 0-7 with the server, set the rate; insert swings
8.0K to 13.2K across rounds with both signs between A and B. The p99 columns
are the same tail event (update-lit's p99 of 11-14 ms is the same under both
binaries, and insert's moved against B in one round only). Only select-pk,
which is steady (round spread under 2 % once the host is quiet), is a
precise null: a read touches no ED code. Estimate: ED's added cost on a
commit is nil - the 8 bytes are written once per checkpoint, not per
commit (basis: the change's description; confidence: medium) - and this run
cannot resolve anything under about +/-10 % on a one-core write.

The first invocation's default pressure cell (`update-lit:1000000:2048`,
`buffer_pool_frames 2048`) ran A and B in round 1 and failed A in round 2
with `buffer pool full: buffer_pool_frames 2048 cannot hold another
mutation's 64 frames`; it is no cell of this close, its figures are not
reported, and the third round ran with `--pressure ""`. Whether that
refusal is new at B was not checked (not run against A of FD's close at
this pool size).

**Waits.** Not broken down: no cell moved a p50 by more than 1 %, and the
write cells' differences are the floor, so no wait could be attributed; each
line of `ab.jsonl` carries `sys.wait_stats` deltas.

## Cell 2 - a restore's time against the log it replays (B only)

`tools/ed_restore_time.py` (new): a 20,000-row table `t(id int64, v int64)`
loaded on a B server (`br_drill`'s config: `durability = relaxed`,
`checkpoint_interval_ms = 200`, 4,096 frames), four writer connections
(70 % INSERT, 30 % UPDATE) running throughout; two path B base backups
(`BACKUP START`, `COPY`, `STOP`) of the one volume, the writers kept
running 2 s (short) and 20 s (long) after the data copy ended; each backup
then restored three times with `kds_server --restore-from <dir>
--restore-only` into a fresh directory, the wall time of that process. Log
bytes are the manifest's `stop_lsn - start_lsn`.

| backup | window after copy | start_lsn | stop_lsn | log bytes | restore wall s (3 runs) | median s | MB of log a second |
|---|---|---|---|---|---|---|---|
| short | 2 s | 4,096 | 87,226,656 | 87,222,560 | 0.390 / 0.450 / 0.346 | 0.390 | 224 |
| long | 20 s | 174,716,048 | 1,044,051,064 | 869,335,016 | 9.361 / 14.806 / 13.611 | 13.611 | 64 |

A tenfold log takes 35x the wall time: 10x the bytes, and per byte 3.5x
slower in the long one. The restore is not a flat cost per byte - the long
backup's three runs spread 9.4 to 14.8 s (a 58 % range) on a host shared
with other sessions - so the table gives a scale (a restore is seconds per
gigabyte of log on this volume, not minutes) and no fitted rate. With two
points and run-to-run spread this size, no slope is claimed. The short
backup's window began at LSN 4,096, the long's at 174.7 MB: the log is the
window's, so a backup's restore time is set by how long its backup window
stayed open under write load, which is ED's own copy-window knob, not the
data size (the data file was 12 MB in both).

## Cut, not measured

- The copier's rate and chunk at three values (ED-Q7): **cut**.
- The fail-closed reserve: **cut**.
- The idle hour: **cut**.
- Four-core A/B, the other CRUD cells (select at other sizes, update at
  200/1K/100K), delete (no delete workload in `tools/db_s0_premise.py`), and
  the recovery cell of `db_close.py` (`--no-recovery`): cut to fit the budget.
- Row-set sweep (rule 9): cell 1 is 10K rows only; cell 2 is one volume.
- No PostgreSQL floor, no Oracle control: not measured for this shape.
- The test suite was not run for this measurement (no code changed).
