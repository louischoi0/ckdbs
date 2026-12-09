# Goal run G1796799834719: C02 with the stock driver on both sides - KDS with the branch's four settings against PostgreSQL, and the settings against their defaults (`DEV-ASIS`)

[measured] **Engine-only, stock driver, archive windows (120 s + 600 s):
KDS with `leaf_division_cut = run`, `wal_sync_gap_us = 800`,
`wal_pool_bodies = 16` and `wal_update_delta = on` reads @@head@@ times
PostgreSQL 17.12 in `PGS-0004`'s configuration (`DBC02-PGS-17.12-AD`), on
`goal-1796789189035-r2` with the binary of `04b8ccef0`
(`v3.6.28-14-g04b8ccef0`). The ratio of the means is @@ratio@@.**
@@goal@@

**Preliminary.** @@reps@@ reps (@@state@@), so the archive's CV factor is
not applied: it needs three reps a side. The rep score is the TPS times the
archive's failure, deadlock, abort and rt90 factors
(`registry/score.json`). @@spread@@.

[measured] **The four settings against their defaults, same binary, same
stock driver (screening: 120 s + 480 s, one rep each, order `sa sd`):
@@sd@@ TPS against @@sa@@, +@@sdpct@@ %**, the device writing @@sdkb@@ KB
a commit against @@sakb@@.

This file follows
`results-goal-g1796799834719-c02-v3.6.28-13-ga79aa0f60.md`, whose KDS
cells ran goal run 1's patched driver and are **driver-inclusive**; no
figure of that file is multiplied with a figure of this one.

## Stamp

| | |
|---|---|
| Date and time executed | screening pair 2026-12-09 09:26 to 09:49 UTC (18:26 to 18:49 (KST)); decisive cells from 09:50 UTC (18:50 (KST)); this file written @@NOW@@ |
| Branch | `goal/1796789189035/r2` (worktree `goal-1796789189035-r2`), head `@@HEAD@@` when written |
| Binary | `kds_server_fix`: Release (`build-release`, target `kds_server`), built 09:24 UTC from the tree that became `04b8ccef0` (`git describe --tags` = `v3.6.28-14-g04b8ccef0`; the commit followed the build with no source change), sha256 `143700b3e05a2e15...`. The harness's `version.txt` repeats its config's string (`v3.6.28 (1ac95b5ce ...)`) and is not the binary's |
| Method | **`DEV-ASIS`**: the host's NVMe whatever its state; the harness's 2 s probe recorded and not gated on. Screening pair: 60 s idle before each cell (CLA's choice). Decisive cells: 30 s idle before each, the operator's instruction of 2026-12-09 (archive windows, two reps a side, interleaved, under the measurement lock) |
| Device | `nvme0n1` (Sandisk Optimus 5100 500GB), XFS on LVM |
| Host | Intel Core Ultra 7 270K Plus (hybrid), Linux 7.3.8-300.fc45; server on CPUs 0-7, driver on 8-11, collector on 12 (the archive's placement) |
| Harness | the private copy of `db-perf-archive` at `c52b168` (`harness/run.py`) the first results file describes; the archive's checkout was left as it is and nothing was published |
| Driver | **the archive's stock `oltpc`, unmodified, in every cell of this file**; KDS cells with the archive case's options (`--templates only-dlw`, `KDS-v3.6.28-AB`'s) |
| Scenario | the archive's C02: 1 warehouse, 16 terminals, seed 1. Decisive cells 120 s ramp-up + 600 s measured (the archive's); screening pair 120 s + 480 s (cut to fit one stage's 25-minute budget) |
| Cases | `d-pg-N` = `DBC02-PGS-17.12-AD` (PostgreSQL 17.12, `shared_buffers` 1 GB, P cores 0-7). `d-kds-N` and `sd-1` = `SD`: the archive's `KDS-v3.6.28-AB` settings + `leaf_division_cut = run`, `wal_sync_gap_us = 800`, `wal_pool_bodies = 16`, `wal_update_delta = on`. `sa-1` = `SA`: the same with the four at their defaults (`median`, 0, 4, `off`) |
| Order | decisive: `PG KDS PG KDS`, one harness run a cell, a cell started only if it could end by 10:50 UTC (@@notrun@@). The lock was another session's from 09:49:07 to 09:50:40 UTC |
| Score | per rep: TPS times the archive's failure, deadlock, abort and rt90 factors. **The CV factor is not applied** |
| Percentiles | the driver reports p50, p90, p95, p99, p99.9 and max per transaction type; no p0 and no p25, so none is here |
| Waits | the harness samples no ASH; the wait table is the engine's wait statistics (`sys.wait_stats`), end less start of the window, microseconds a commit (KDS cells only) |
| Host quiet | every cell under the host's measurement lock (`mlock measure`); the guard column of each cell is in the first table |
| Raw | `bench/v3.6.28/archive/goal-g1796799834719-c02-v3.6.28-14-g04b8ccef0/` (cells `d-*`, `sa-1`, `sd-1`, the scripts, the suite's tail) |

## The decisive cells (stock driver, 120 s + 600 s)

| cell | side | TPS | score (rep) | device KB/commit | device write MiB/s | serialization aborts | deadlocks | failed | checks |
|---|---|---|---|---|---|---|---|---|---|
@@rows@@

**Ratio (KDS over PostgreSQL, in-session cells only): @@ratio@@** on the
means of the rep scores (@@mk@@ over @@mp@@). PostgreSQL's in-session
cells are the denominator by the operator's instruction: the first
session's one cell read 2,203 TPS where the archive's three reps of the
same case read 2,484 to 2,664 (`db-perf-archive` at `c52b168`,
`DBC02-PGS-17.12-AD` r3), so the session's device gives less than the
archive's sessions did and nothing is read across the two.

Tail latency beside PostgreSQL's (ms; the reps of a side in the order
they ran):

| transaction | KDS p50 | PG p50 | KDS p99 | PG p99 | KDS p99.9 | PG p99.9 |
|---|---|---|---|---|---|---|
@@tail@@

Every figure of every cell (the PostgreSQL cells have no log or wait
rows):

@@dectab@@

## The four settings against their defaults (screening, 120 s + 480 s)

@@scrtab@@

- One rep each, order `sa sd`, so the pair is not balanced against the
  device's drift: the probe read 13,560 syncs/s before `sa-1` and 4,490
  before `sd-1`, which is against `sd`. The first results file's
  `za zd zd za` cells are the balanced reading of two of the four
  settings (+16.9 %, patched driver).
- `sd-1`'s log synced 353 times a second against 1,342 (`wal_sync_gap_us`),
  built 15 segment bodies against 45 (`wal_pool_bodies`), logged an update
  in 121 bytes against 166 (`wal_update_delta`), and its lock wait a commit
  fell from 2,122 to 1,025 µs.
- No type's p99.9 rose (NewOrder 180 -> 147 ms, Payment 222 -> 117 ms,
  Delivery 223 -> 193 ms); NewOrder's and Delivery's p99 rose (37.8 ->
  41.9 ms, 37.8 -> 44.5 ms) and OrderStatus's p90 rose from 3.9 to
  11.2 ms. Estimate: a read-only transaction's `COMMIT` parks until the
  durable LSN covers its snapshot (`wal.md` §6), so it waits out the gap
  as a writer's does (basis: the spec's text, not a measurement of this
  cell; confidence: medium).

## The gap and a reclaim (`04b8ccef0`), the suite and the kill -9 check

- `WalWriter::Pass` waited the sync gap out with a reclaim asked for; now
  a reclaim, pending or arriving, ends the gap (test
  `WalWriter.AReclaimEndsTheSyncGap`).
- Suite on that tree (Debug, `ctest -LE bs-nightly -j4`, 307 s, ended
  09:23 UTC): **6,192 of 6,193**; the one failure is
  `DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
  which also fails at the base (BUG-001).
- kill -9 once with the four settings (`wal_sync_gap_us = 800`,
  `wal_update_delta = on` among them), stock driver, C02: the server was
  killed 40 s into the run and mounted again in 5 s; recovery scanned
  5,771,195 records (141,244 committed, 720 aborted, 8 rolled back, redo
  applied 1,424,456, 4 compensations) and the four consistency checks
  read true, with 991,616 order lines.

## Against this engine's previous number

The archive's `DBC02-KDS-v3.6.28-AA` (stock driver, `--templates only`,
three reps, `db-perf-archive` at `c52b168`) scores 2,859 (2,956 / 2,860 /
2,726 TPS) against `DBC02-PGS-17.12-AD`'s 2,613 (2,613 / 2,664 / 2,484):
1.09 inside the archive's own sessions. `sa-1` here (the settings at
their defaults, `only-dlw`) read @@sa@@ in a 480 s window; the session's
device is not the archive's sessions' and nothing is read across.

## Insight

In every KDS cell the commit's wait for the log is the largest wait (8.7
to 9.2 ms a commit in the screening pair) and the device's write rate
stays between 37 and 48 MiB/s whatever the engine sends it; throughput
moved with the bytes and the flushes a commit costs the device. The four
settings remove bytes and flushes that carry nothing a commit needs
(median cuts' split images, a sync for every few commits, zero-filled
segment bodies, an updated row's unchanged bytes): 20.1 -> 13.2 KB a
commit. What is left at 13.2 KB is the log's 6.8 KB and the checkpoint's
page writes; the checkpoint's share is the largest stream no change of
this goal has touched.

## What was cut

- A third rep a side and the CV factor: not in the time the run had.
- The 30 s checkpoint arm (`SH` = `SD` + `checkpoint_interval_ms = 30000`,
  `wal_pool_bodies = 32`): its cell was past one stage's 25-minute budget;
  bypass claim C2 to run it was denied, and it was not run.
- The screening pair's window was cut from 600 s to 480 s to fit that
  budget.
