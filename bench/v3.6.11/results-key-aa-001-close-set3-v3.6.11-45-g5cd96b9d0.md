# KEY-AA-001 close, set 3 - the opening commit with a `PURGE` session (arm P) beside the close's eight reps: what the short types' p99 follows

[measured] Measured 2026-12-04 23:46:52 to 2026-12-05 00:00:25 UTC (2026-12-05
08:46:52 to 09:00:25 (KST)) on `wf-key-aa-001` at `752da4b5d`
(`v3.6.11-58-g752da4b5d`, documents only past the closing binary). The server
is the close's release build of `863b0c2a5` (`v3.6.10-24-g863b0c2a5`, the
milestone's opening commit, **A**), the same file the close's A reps ran. It
is read beside the close's eight reps of A and of **B** (`5cd96b9d0`,
`v3.6.11-45-g5cd96b9d0`), measured 2026-12-04 17:46:54 to 18:43:45 UTC and
recorded in `results-key-aa-001-close-v3.6.11-45-g5cd96b9d0.md`, which this
file continues and does not replace. Work order
`instructions/v3.6.0/workorder-key-aa-001-key-rebound-and-updated.md` §3 (H4),
§6 S6; `docs/inflight/known-gaps.md` KG-524. **Method `DEV-GATED` as
TXN-AA-002-S1 cut it** (KEY-AA-001-Q8, as the close ran it). No figure here is
compared with a figure of another method.

**In one line**: the opening commit's own binary, run twice back to back with
arm P's `PURGE` session, reads NewOrder's p99 at 22.32 and 25.00 ms,
OrderStatus's at 14.48 and 20.28 ms and StockLevel's at 12.12 and 15.45 ms,
beside a device write time of 2.964 and 3.842 ms and a commit wait of 2,232
and 2,868 µs a commit; **the second rep is at B's highest reps or above them
in those three types with no engine retire in the binary**. Across the opening
commit's six reps those three p99s rank with the device's write time in the
rep at +0.89, +0.89 and +0.94 (Spearman, n = 6) and with the rep's commit wait
a commit, which is a part of every latency, at +0.94, +0.94 and +1.00: **on
that binary they follow what the log's sync met in the rep, and the method as
cut (one probe a set, none a rep) does not hold the device closely enough to
read a 1 to 2 ms p99 difference**. Whether Delivery keeping up adds to it is
not separated: of the six reps only these two come near keeping up (0.968
and 0.999), and they are the lowest and the highest. B's four reps follow the same order in NewOrder's p99
with one exception and do not in OrderStatus's. The retire's log is 0.75 %
more bytes a commit and is not the cause. **What the device does not account for is Payment's p99 in B's two
`ash_interval_ms = 100` reps**, 30.70 and 30.86 ms against 26.45 to 28.54 ms
in all four reps of the opening commit at that configuration. H4's verdict
stands as the close recorded it; the regression is neither cleared nor fixed,
and its cause is narrowed, not found.

## Stamp

| | |
|---|---|
| Method | `DEV-GATED` as TXN-AA-002-S1 cut it (xfs on `/dev/mapper/fedora-root`, `nvme0n1`): 90 s idle and one lone-syncer probe before the set, 79,271 syncs / 6 s at 23:48:28 UTC against the gate's 73,332 (90 % of the rested 81,480); the harness restores the base and idles 90 s before every rep; **no probe a rep** |
| Version | A `v3.6.10-24-g863b0c2a5`, `kSuperBlockVersion` 44. B, read from the close's file, `v3.6.11-45-g5cd96b9d0` |
| Binary | the close's copy `~/bench-runs/key-aa-001-s6/run/kds_server.base`, sha256 `960b07519cf14978...`, as in the close's Stamp; nothing was built for this set; pinned by the harness with `taskset -c 0-7` (the host is P/E hybrid) |
| Driver | the close's: the perf archive's `oltpc` and `harness/run.py`, unmodified, this run's copy of the archive branch `txn-aa-002-s0-counters` at `c3eac14`, on CPUs 8-11, the collector on CPU 12 |
| Cell | `DBC-C02-ICR-KDS-0013` as the close ran it (1 warehouse, 16 terminals, 4 delivery workers, `--templates mixed`, `cores = 8`, `durability = group`, `disk_queue = ring`, `buffer_pool_frames = 131072`; 45 s ramp-up + 210 s window, `--idle 90`, `--attempts 1`), **with TXN-AA-002-S1's arm P**: `OLTPC_PURGE_EVERY_S=10`, a side session that from the window's start purges each district's delivered range every 10 s, one `PURGE FROM` a district (21 rounds, 210 statements, 0 refused, 5.57 and 6.04 s of statements in the two reps) |
| Order | AP5, AP6, back to back behind one gate |
| Configuration | `ash_interval_ms = 100` with `sys.ash` read at the window's end in both reps: the configuration of A2, B2, B4 and A4, in which both B reps stood above both A reps in three types |
| Lock | `mlock measure`, asked and granted at 23:46:52 UTC, no wait: 813 s |
| Host | 1-min load at the reps' starts 0.14 and 1.28 on 24 CPUs; no compiler or `ctest` at the set's start; the harness's guard read both reps clean (foreign CPU 0.053 and 0.050 cores); both reps passed the four consistency conditions (`reps/*.checks.json`). Two reads by this session ran inside the set, each pinned to CPU 20: the analysis script over the close's eight reps for 6 s at 23:47:48 UTC, about half a minute before the probe, and one read of AP5's `driver.json` at 23:54:34 UTC, 7 s after AP6's harness run began and before its ramp-up |
| Waits | `sys.wait_stats`' window delta in both reps; `sys.ash` at 10 Hz in both ("Waits (last run)"); `sys.commit_wait_spans` whole at each rep's end (`reps/*.commit_wait_spans.jsonl`, since mount, not a window delta, and with no arm M counterpart) |
| PostgreSQL | not run. The floor for this cell is the perf archive's `DBC-C02-ICR-PGS-0004`, another harness series; no figure of it is set beside these |
| Archive | `archive/key-aa-001-close-set3-v3.6.11-45-g5cd96b9d0/`: the rig (`ab_cell3.sh`, its launcher and watchdog, `timed.sh`, `k2_meta.py`, `k4_ap.py`, `k5_follow.py`), the progress, probe, lock and watchdog logs, each rep's `driver.json`, `host_load.json`, `checks.json` and commit spans, `ap.summary.json` (every figure below, all ten reps), `ap.tables.md`, `ap.follow.md`, `times.txt`. Each rep's `collect.json` and the raw ASH reads stay outside the tree under `~/bench-runs/dpa/runs/` (`ap.runs`) and `~/bench-runs/key-aa-001-s6/run/` |

### Cut to fit the budget (80 minutes for the close; 62 min 30 s spent before this set)

- **Two reps, one arm, one configuration.** No arm M rep and no B rep ran
  in this set, so the set has no neighbour of the arms it is read against:
  it is read beside reps of sets gated the same way 5 to 6 hours earlier.
- **No probe a rep**, as in the close. AP6 started on a drive rested 90 s
  behind AP5 and not probed; what it met is in the table.
- **Arm P is another workload than arm M** (a `PURGE` session beside the
  mix). By `bench/README.md` a spread is one arm's; where the six reps of
  the opening commit are read together below, it is as a diagnostic and
  said so.
- **No fix, no suite and no A/B after it**: this set took 13 min 33 s and
  leaves 3 min 57 s of the close's budget.
- The driver gives no p0 and no p25 for C02; its percentiles are as it
  writes them.

## What was asked, and what the set says

KG-524 left three things unverified as the cause of B's higher p99 in the
short types: the retire's own log, Delivery's 10 % more commits, the drive.
The close's two arms differ in two ways at once - B carries the engine's
retire, and B's Delivery keeps up - so this set runs the one arm that
separates them: the opening commit with Delivery kept up by the statement.

| | hypothesis (KG-524) | reading | on what |
|---|---|---|---|
| a | the retire's log lengthens a group's flush | **refuted at its size** | log bytes a commit 10,390 to 10,635 in B against 10,411 to 10,510 in A's arm M, +0.75 % on the means (`sys.meta`'s `wal_append_lsn`, window delta, all eight reps); arm P's 10,472 and 10,669. Core 1's commits a releasing sync 1.144 to 1.155 in B against 1.131 to 1.161 in A |
| b | Delivery keeping up is what costs the p99 | **not separated** | A's four arm M reps hold 0.899 to 0.921 and none keeps up, so only AP5 and AP6 bear on it; within one binary (A's six reps) NewOrder's, OrderStatus's and StockLevel's p99 rank with completed / queued at +0.26, +0.26 and +0.14 and with commit wait a commit at +0.94, +0.94 and +1.00; AP5 holds 0.968 with the lowest p99 of the ten reps in all three. Not excluded as a part: AP6, at 0.999, is also the rep with the longest commit wait, and two reps do not separate the two |
| c | the drive | **supported, not isolated** | the same binary read 2.964 and 3.842 ms a device write in two adjacent reps, a step of 0.878 ms against 0.336 ms across A's four arm M reps and 0.208 ms across B's four; commit wait a commit ranks with it at +0.94 in A's six reps and +0.84 in all ten. Whether B itself raises the device's write time (3.241 to 3.449 ms against 2.992 to 3.328 ms) is not separable under this cut |

**H4 is not re-judged here.** By the order's reading (the base's spread, arm
M, a configuration at a time) the close's verdict stands as recorded: no arm
M rep was added. What the set changes is what that verdict rests on. Read
against all six reps of the opening commit - two arms, a diagnostic and not
a spread - B's reps are above the highest of them in NewOrder's p99 once, by
0.18 ms (B2's 25.18 against AP6's 25.00), in OrderStatus's and StockLevel's
never (AP6's 20.28 and 15.45 ms are above every B rep), and **in Payment's
twice, by 2.16 and 2.32 ms** (B4's 30.70 and B2's 30.86 against A2's 28.54).

## The ten reps

AP5 and AP6 are this set's; the eight others are the close's, read again
from each rep's `driver.json` and `collect.json` by `rig/k4_ap.py`. The rows
from "log bytes a commit" to "seconds under half the median" were not read
at the close.

| figure | A2 | A4 | AP5 | AP6 | B2 | B4 | A1 | A3 | B1 | B3 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| binary, arm | A, arm M | A, arm M | A, arm P | A, arm P | B, arm M | B, arm M | A, arm M | A, arm M | B, arm M | B, arm M |
| `ash_interval_ms` | 100 ms | 100 ms | 100 ms | 100 ms | 100 ms | 100 ms | 1,000 ms | 1,000 ms | 1,000 ms | 1,000 ms |
| NOPM | 84,249 NOPM | 86,890 NOPM | 89,552 NOPM | 83,720 NOPM | 83,327 NOPM | 85,849 NOPM | 86,850 NOPM | 85,695 NOPM | 90,800 NOPM | 87,324 NOPM |
| commits, all types | 3,109.5 tps | 3,208.2 tps | 3,314.7 tps | 3,102.8 tps | 3,087.7 tps | 3,179.9 tps | 3,205.3 tps | 3,165.1 tps | 3,362.8 tps | 3,235.9 tps |
| Delivery completed / queued | 24,018 / 26,636 deliveries = 0.902 | 24,915 / 27,447 deliveries = 0.908 | 27,325 / 28,224 deliveries = 0.968 | 26,451 / 26,475 deliveries = 0.999 | 26,215 / 26,399 deliveries = 0.993 | 26,832 / 27,084 deliveries = 0.991 | 24,621 / 27,378 deliveries = 0.899 | 24,911 / 27,056 deliveries = 0.921 | 28,200 / 28,611 deliveries = 0.986 | 27,452 / 27,577 deliveries = 0.995 |
| Delivery queue at the end | 2,614 queued | 2,528 queued | 895 queued | 20 queued | 180 queued | 249 queued | 2,753 queued | 2,141 queued | 407 queued | 121 queued |
| failed / serialization aborts | 0 failed / 11 aborts | 0 failed / 18 aborts | 0 failed / 11 aborts | 0 failed / 18 aborts | 0 failed / 24 aborts | 0 failed / 10 aborts | 0 failed / 22 aborts | 0 failed / 18 aborts | 0 failed / 25 aborts | 0 failed / 25 aborts |
| NewOrder commits | 294,870 commits | 304,114 commits | 313,432 commits | 293,020 commits | 291,644 commits | 300,472 commits | 303,975 commits | 299,933 commits | 317,799 commits | 305,634 commits |
| NewOrder p50 | 2.75 ms | 2.71 ms | 2.69 ms | 2.69 ms | 2.73 ms | 2.67 ms | 2.68 ms | 2.72 ms | 2.47 ms | 2.60 ms |
| NewOrder p90 | 11.07 ms | 10.58 ms | 8.69 ms | 11.39 ms | 11.36 ms | 10.87 ms | 10.93 ms | 11.09 ms | 10.42 ms | 11.16 ms |
| NewOrder p95 | 13.23 ms | 12.88 ms | 12.43 ms | 13.78 ms | 13.55 ms | 13.11 ms | 13.12 ms | 13.14 ms | 12.92 ms | 13.03 ms |
| NewOrder p99 | 23.25 ms | 22.58 ms | 22.32 ms | 25.00 ms | 25.18 ms | 23.38 ms | 22.49 ms | 22.99 ms | 22.50 ms | 25.00 ms |
| NewOrder p99.9 | 314.37 ms | 222.72 ms | 198.09 ms | 272.33 ms | 350.85 ms | 253.78 ms | 175.76 ms | 313.83 ms | 345.23 ms | 320.14 ms |
| NewOrder max | 604.32 ms | 850.04 ms | 887.74 ms | 622.86 ms | 723.08 ms | 666.75 ms | 683.16 ms | 706.11 ms | 629.84 ms | 699.25 ms |
| Payment commits | 281,523 commits | 290,470 commits | 299,506 commits | 279,821 commits | 278,582 commits | 286,915 commits | 290,350 commits | 286,357 commits | 303,651 commits | 291,931 commits |
| Payment p50 | 3.61 ms | 3.62 ms | 3.62 ms | 3.52 ms | 3.50 ms | 3.55 ms | 3.49 ms | 3.49 ms | 3.28 ms | 3.37 ms |
| Payment p90 | 13.49 ms | 12.98 ms | 12.83 ms | 13.48 ms | 13.58 ms | 13.09 ms | 13.26 ms | 13.23 ms | 12.87 ms | 13.04 ms |
| Payment p95 | 16.67 ms | 16.17 ms | 16.11 ms | 16.67 ms | 16.68 ms | 16.36 ms | 16.35 ms | 16.27 ms | 16.02 ms | 15.96 ms |
| Payment p99 | 28.54 ms | 26.73 ms | 26.45 ms | 27.63 ms | 30.86 ms | 30.70 ms | 26.87 ms | 26.12 ms | 25.41 ms | 27.62 ms |
| Payment p99.9 | 360.61 ms | 359.49 ms | 348.90 ms | 361.28 ms | 360.92 ms | 361.83 ms | 365.45 ms | 361.98 ms | 347.47 ms | 360.34 ms |
| Payment max | 604.36 ms | 832.23 ms | 898.80 ms | 625.34 ms | 723.08 ms | 670.49 ms | 683.26 ms | 706.10 ms | 629.82 ms | 697.78 ms |
| OrderStatus commits | 26,226 commits | 27,037 commits | 27,873 commits | 26,084 commits | 25,933 commits | 26,718 commits | 27,059 commits | 26,656 commits | 28,216 commits | 27,174 commits |
| OrderStatus p50 | 0.51 ms | 0.50 ms | 0.50 ms | 0.49 ms | 0.50 ms | 0.49 ms | 0.50 ms | 0.50 ms | 0.47 ms | 0.49 ms |
| OrderStatus p90 | 2.54 ms | 2.53 ms | 2.37 ms | 2.52 ms | 2.56 ms | 2.49 ms | 2.54 ms | 2.50 ms | 2.33 ms | 2.46 ms |
| OrderStatus p95 | 4.76 ms | 4.74 ms | 4.03 ms | 5.43 ms | 5.43 ms | 4.90 ms | 4.87 ms | 4.82 ms | 4.47 ms | 5.39 ms |
| OrderStatus p99 | 17.32 ms | 16.87 ms | 14.48 ms | 20.28 ms | 16.39 ms | 16.94 ms | 15.49 ms | 16.92 ms | 16.98 ms | 17.15 ms |
| OrderStatus p99.9 | 81.50 ms | 75.76 ms | 65.64 ms | 88.92 ms | 92.31 ms | 70.61 ms | 64.55 ms | 100.00 ms | 114.90 ms | 67.35 ms |
| OrderStatus max | 501.02 ms | 541.02 ms | 365.00 ms | 463.16 ms | 533.94 ms | 662.61 ms | 679.53 ms | 614.31 ms | 508.11 ms | 399.53 ms |
| StockLevel commits | 26,358 commits | 27,192 commits | 27,943 commits | 26,213 commits | 26,047 commits | 26,836 commits | 27,112 commits | 26,810 commits | 28,328 commits | 27,356 commits |
| StockLevel p50 | 1.51 ms | 1.52 ms | 1.49 ms | 1.45 ms | 1.44 ms | 1.47 ms | 1.44 ms | 1.43 ms | 1.29 ms | 1.34 ms |
| StockLevel p90 | 2.93 ms | 2.88 ms | 2.91 ms | 2.84 ms | 2.89 ms | 2.85 ms | 2.86 ms | 2.85 ms | 2.58 ms | 2.74 ms |
| StockLevel p95 | 4.00 ms | 3.79 ms | 3.83 ms | 3.98 ms | 4.08 ms | 3.89 ms | 3.90 ms | 3.94 ms | 3.49 ms | 3.98 ms |
| StockLevel p99 | 13.73 ms | 12.69 ms | 12.12 ms | 15.45 ms | 13.91 ms | 14.51 ms | 13.38 ms | 13.69 ms | 12.68 ms | 13.71 ms |
| StockLevel p99.9 | 55.20 ms | 77.46 ms | 54.75 ms | 76.85 ms | 75.41 ms | 66.09 ms | 65.84 ms | 79.08 ms | 67.99 ms | 67.21 ms |
| StockLevel max | 381.74 ms | 489.68 ms | 630.26 ms | 533.38 ms | 538.18 ms | 344.39 ms | 680.76 ms | 675.69 ms | 508.03 ms | 420.51 ms |
| Delivery commits | 24,018 commits | 24,915 commits | 27,325 commits | 26,451 commits | 26,215 commits | 26,832 commits | 24,621 commits | 24,911 commits | 28,200 commits | 27,452 commits |
| Delivery p50 | 2.96 s | 3.42 s | 2.41 s | 1.23 s | 0.52 s | 0.79 s | 2.64 s | 2.99 s | 0.62 s | 0.57 s |
| Delivery p90 | 14.04 s | 14.13 s | 6.34 s | 4.05 s | 2.76 s | 3.14 s | 17.53 s | 9.01 s | 2.68 s | 3.03 s |
| Delivery p95 | 16.98 s | 16.81 s | 7.45 s | 4.88 s | 4.32 s | 4.07 s | 20.27 s | 11.07 s | 3.22 s | 3.93 s |
| Delivery p99 | 19.40 s | 21.39 s | 7.87 s | 5.88 s | 5.04 s | 5.16 s | 25.62 s | 15.45 s | 4.83 s | 5.50 s |
| Delivery p99.9 | 20.98 s | 22.31 s | 8.01 s | 6.24 s | 5.22 s | 5.60 s | 26.12 s | 17.24 s | 5.18 s | 5.80 s |
| Delivery max | 21.18 s | 22.47 s | 8.05 s | 6.30 s | 5.26 s | 5.72 s | 26.22 s | 17.46 s | 5.25 s | 5.91 s |
| commit wait a commit (`commit.wal_flush`) | 2,675.1 µs | 2,508.6 µs | 2,232.0 µs | 2,867.9 µs | 2,833.8 µs | 2,639.3 µs | 2,595.7 µs | 2,668.8 µs | 2,556.9 µs | 2,684.9 µs |
| lock wait a commit (`app.lock_wait`) | 2,051.0 µs | 2,060.0 µs | 2,129.8 µs | 1,862.2 µs | 1,847.3 µs | 1,916.5 µs | 1,984.3 µs | 1,991.2 µs | 1,780.5 µs | 1,803.7 µs |
| CPU a commit (`cpu.on_cpu`) | 1,017.5 µs | 1,013.0 µs | 1,033.8 µs | 951.2 µs | 946.9 µs | 964.2 µs | 980.6 µs | 989.3 µs | 886.4 µs | 915.1 µs |
| Scheduler a commit | 146.2 µs | 149.2 µs | 135.2 µs | 126.5 µs | 121.7 µs | 121.6 µs | 151.9 µs | 147.0 µs | 111.9 µs | 117.7 µs |
| System I/O a commit | 50.4 µs | 50.4 µs | 45.2 µs | 54.9 µs | 59.3 µs | 52.4 µs | 49.9 µs | 52.6 µs | 46.9 µs | 52.3 µs |
| User I/O a commit | 3.3 µs | 0.9 µs | 1.8 µs | 2.9 µs | 2.0 µs | 2.2 µs | 2.1 µs | 1.8 µs | 1.7 µs | 1.9 µs |
| server CPU a commit | 842.6 µs | 845.9 µs | 837.3 µs | 798.0 µs | 776.8 µs | 799.8 µs | 819.7 µs | 815.9 µs | 747.3 µs | 756.0 µs |
| device, a write | 3.231 ms | 2.992 ms | 2.964 ms | 3.842 ms | 3.449 ms | 3.296 ms | 3.099 ms | 3.328 ms | 3.241 ms | 3.267 ms |
| device, written | 21.22 GiB | 21.64 GiB | 22.79 GiB | 21.56 GiB | 21.17 GiB | 21.80 GiB | 21.74 GiB | 21.46 GiB | 22.42 GiB | 22.02 GiB |
| log bytes a commit | 10,499 bytes | 10,411 bytes | 10,472 bytes | 10,669 bytes | 10,635 bytes | 10,592 bytes | 10,443 bytes | 10,510 bytes | 10,390 bytes | 10,562 bytes |
| core 1: `w3_sync_wait` + `w4_sync` a commit | 2,679 µs | 2,462 µs | 2,288 µs | 2,851 µs | 2,863 µs | 2,643 µs | 2,571 µs | 2,480 µs | 2,646 µs | 2,740 µs |
| core 1: commits a releasing sync | 1.149 commits | 1.131 commits | 1.131 commits | 1.151 commits | 1.147 commits | 1.144 commits | 1.161 commits | 1.141 commits | 1.150 commits | 1.155 commits |
| checkpoints in the window | 42 runs | 42 runs | 42 runs | 42 runs | 42 runs | 42 runs | 42 runs | 42 runs | 42 runs | 41 runs |
| checkpoints, summed duration | 36.76 s | 37.90 s | 35.48 s | 39.39 s | 41.98 s | 38.66 s | 37.39 s | 38.64 s | 36.64 s | 38.09 s |
| checkpoints, median duration | 964 ms | 951 ms | 504 ms | 1,035 ms | 1,079 ms | 1,002 ms | 857 ms | 1,022 ms | 860 ms | 994 ms |
| checkpoints over 1 s | 19 runs | 20 runs | 16 runs | 22 runs | 22 runs | 21 runs | 20 runs | 22 runs | 19 runs | 20 runs |
| checkpoint pages flushed | 667,564 pages | 684,457 pages | 701,195 pages | 681,625 pages | 673,086 pages | 690,302 pages | 686,091 pages | 676,642 pages | 700,617 pages | 680,706 pages |
| seconds under half the median commits a second | 25 s of 210 | 31 s of 210 | 27 s of 210 | 31 s of 210 | 32 s of 210 | 32 s of 210 | 27 s of 210 | 29 s of 210 | 32 s of 210 | 33 s of 210 |
| `oc_new_order` deletes / retired (`purged`) | 239,603 / 0 rows | 246,295 / 0 rows | 270,137 / 318,912 rows | 262,865 / 309,249 rows | 260,106 / 260,145 rows | 265,555 / 265,612 rows | 243,747 / 0 rows | 246,197 / 0 rows | 279,182 / 279,260 rows | 271,691 / 271,760 rows |
| delete-marked at start / end | 60,844 / 300,447 rows | 63,395 / 309,690 rows | 59,511 / 10,736 rows | 57,874 / 11,490 rows | 46 / 7 rows | 67 / 10 rows | 67,213 / 310,960 rows | 60,957 / 307,154 rows | 81 / 3 rows | 70 / 1 rows |
| leaves at start / end | 863 / 4,203 leaves | 874 / 4,316 leaves | 895 / 2,768 leaves | 883 / 2,632 leaves | 459 / 2,198 leaves | 506 / 2,295 leaves | 922 / 4,365 leaves | 832 / 4,231 leaves | 474 / 2,369 leaves | 459 / 2,280 leaves |
| `oc_new_order` lock waits, time | 51,906 waits, 376.7 s | 55,301 waits, 397.7 s | 59,728 waits, 402.5 s | 53,728 waits, 323.5 s | 51,118 waits, 308.0 s | 55,491 waits, 337.4 s | 53,723 waits, 382.4 s | 54,172 waits, 382.0 s | 57,286 waits, 329.9 s | 55,070 waits, 320.1 s |
| ASH: samples in the window / read / late | 39,372 / 47,310 / 17 samples | 39,485 / 47,553 / 48 samples | 39,066 / 46,962 / 81 samples | 38,711 / 46,666 / 48 samples | 38,083 / 46,007 / 0 samples | 38,365 / 46,282 / 37 samples | not read | not read | not read | not read |
| ASH: last sample read, after the window | 3.92 s | 3.94 s | 4.92 s | 4.02 s | 3.93 s | 3.92 s | not read | not read | not read | not read |
| ASH: Commit share | 52.4 % | 50.9 % | 48.7 % | 55.3 % | 55.3 % | 53.2 % | not read | not read | not read | not read |
| ASH: Application share | 35.8 % | 36.8 % | 39.2 % | 33.2 % | 33.2 % | 35.3 % | not read | not read | not read | not read |
| ASH: CPU share | 10.9 % | 11.5 % | 11.4 % | 10.5 % | 10.5 % | 10.5 % | not read | not read | not read | not read |
| ASH: System I/O share | 0.8 % | 0.9 % | 0.8 % | 0.9 % | 1.0 % | 0.9 % | not read | not read | not read | not read |
| ASH: User I/O share | 0.0 % | 0.0 % | 0.0 % | 0.0 % | 0.0 % | 0.0 % | not read | not read | not read | not read |
| ASH: in `commit.wal_flush` for 10 ms or more, of session samples | 18.24 % | 17.59 % | 16.09 % | 20.38 % | 19.96 % | 18.70 % | not read | not read | not read | not read |
| ASH: in `commit.wal_flush` for 20 ms or more | 13.99 % | 13.58 % | 12.42 % | 15.35 % | 15.35 % | 14.81 % | not read | not read | not read | not read |
| ASH: in `app.lock_wait` for 10 ms or more | 1.75 % | 1.60 % | 1.60 % | 0.91 % | 1.07 % | 0.94 % | not read | not read | not read | not read |
| ASH: in `app.lock_wait` for 20 ms or more | 0.28 % | 0.28 % | 0.30 % | 0.09 % | 0.14 % | 0.14 % | not read | not read | not read | not read |
| guard: foreign CPU | 0.049 cores | 0.05 cores | 0.053 cores | 0.05 cores | 0.048 cores | 0.048 cores | 0.054 cores | 0.05 cores | 0.048 cores | 0.054 cores |
| 1-min load at the rep's start | 0.93 tasks | 0.88 tasks | 0.14 tasks | 1.28 tasks | 0.94 tasks | 0.94 tasks | 0.23 tasks | 1.05 tasks | 0.74 tasks | 0.26 tasks |
| the four consistency conditions | passed | passed | passed | passed | passed | passed | passed | passed | passed | passed |

"device, a write" is `nvme0n1`'s write time over its writes across the rep
(`/proc/diskstats`, the collector's), queueing included: what the rep met
and partly what it made. "core 1" rows are `sys.meta`'s `commit_wait`
section as the collector's session read it, one core's commits (about an
eighth). A checkpoint row is a `sys.checkpoints` row new at the window's
end. "seconds under half the median" counts the driver's 1 s commit series.

- **AP5 and AP6 are one binary, one arm, one gate, six minutes apart, and
  bracket every other rep on the device and on the commit wait**: 2.964 and
  3.842 ms a write, 2,232 and 2,868 µs of commit wait a commit, 16.09 and
  20.38 % of session samples 10 ms or more into a commit wait (of the six
  reps ASH was read in); a median checkpoint of 504 and 1,035 ms, the lowest
  of the ten and the second highest (B2's 1,079 ms). AP5 ran first, behind 90 s of idle and the
  probe, on a drive this session had not written to for five hours (what
  other sessions wrote in between is not read); AP6 ran 90 s behind AP5's
  22.79 GiB.
- **AP6 reads as B's reps read, on the opening commit's binary**: NewOrder's
  p99 25.00 ms (B: 22.50 to 25.18), OrderStatus's 20.28 ms (B: 16.39 to
  17.15), StockLevel's 15.45 ms (B: 12.68 to 14.51), commit wait a commit
  2,868 µs (B: 2,557 to 2,834), lock wait a commit 1,862 µs (B: 1,781 to
  1,917; A's arm M: 1,984 to 2,060), CPU a commit 951 µs (B: 886 to 964; A's
  arm M: 981 to 1,018). **Payment's p99 does not**: 27.63 ms, inside A's arm
  M (26.12 to 28.54) and under B's two 100 ms reps.
- **Arm P keeps Delivery up less evenly than the engine's retire does**:
  0.968 and 0.999 against B's 0.986 to 0.995, Delivery's p50 2.41 and 1.23 s
  against 0.52 to 0.79 s, and 10,736 and 11,490 delete-marked rows at the
  window's end against 1 to 10. AP5's 0.968 is under H5's bar of 0.98: its
  terminals ran the fastest of the ten reps but B1 (89,552 NOPM) and queued
  28,224 deliveries, the most but B1's.

## What the p99 follows

The ten reps in order of commit wait a commit (`rig/k5_follow.py`):

| rep | binary, arm | `ash_interval_ms` | commit wait a commit | device, a write | Delivery completed / queued | NOPM | NewOrder p99 | Payment p99 | OrderStatus p99 | StockLevel p99 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| AP5 | A, arm P | 100 ms | 2,232 µs | 2.964 ms | 0.968 | 89,552 NOPM | 22.32 ms | 26.45 ms | 14.48 ms | 12.12 ms |
| A4 | A, arm M | 100 ms | 2,509 µs | 2.992 ms | 0.908 | 86,890 NOPM | 22.58 ms | 26.73 ms | 16.87 ms | 12.69 ms |
| B1 | B, arm M | 1,000 ms | 2,557 µs | 3.241 ms | 0.986 | 90,800 NOPM | 22.50 ms | 25.41 ms | 16.98 ms | 12.68 ms |
| A1 | A, arm M | 1,000 ms | 2,596 µs | 3.099 ms | 0.899 | 86,850 NOPM | 22.49 ms | 26.87 ms | 15.49 ms | 13.38 ms |
| B4 | B, arm M | 100 ms | 2,639 µs | 3.296 ms | 0.991 | 85,849 NOPM | 23.38 ms | 30.70 ms | 16.94 ms | 14.51 ms |
| A3 | A, arm M | 1,000 ms | 2,669 µs | 3.328 ms | 0.921 | 85,695 NOPM | 22.99 ms | 26.12 ms | 16.92 ms | 13.69 ms |
| A2 | A, arm M | 100 ms | 2,675 µs | 3.231 ms | 0.902 | 84,249 NOPM | 23.25 ms | 28.54 ms | 17.32 ms | 13.73 ms |
| B3 | B, arm M | 1,000 ms | 2,685 µs | 3.267 ms | 0.995 | 87,324 NOPM | 25.00 ms | 27.62 ms | 17.15 ms | 13.71 ms |
| B2 | B, arm M | 100 ms | 2,834 µs | 3.449 ms | 0.993 | 83,327 NOPM | 25.18 ms | 30.86 ms | 16.39 ms | 13.91 ms |
| AP6 | A, arm P | 100 ms | 2,868 µs | 3.842 ms | 0.999 | 83,720 NOPM | 25.00 ms | 27.63 ms | 20.28 ms | 15.45 ms |

Spearman rank correlation, all ten reps (n = 10):
| p99 of | commit wait a commit | device, a write | Delivery completed / queued | commits a second | lock wait a commit |
| --- | --- | --- | --- | --- | --- |
| NewOrder | +0.90 | +0.83 | +0.70 | -0.71 | -0.50 |
| Payment | +0.64 | +0.43 | +0.32 | -0.71 | -0.15 |
| OrderStatus | +0.60 | +0.49 | +0.42 | -0.24 | -0.43 |
| StockLevel | +0.85 | +0.79 | +0.52 | -0.81 | -0.33 |
| (commit wait a commit) | +1.00 | +0.84 | +0.58 | -0.76 | -0.50 |

Spearman rank correlation, the opening commit's six (arm M and arm P) (n = 6):
| p99 of | commit wait a commit | device, a write | Delivery completed / queued | commits a second | lock wait a commit |
| --- | --- | --- | --- | --- | --- |
| NewOrder | +0.94 | +0.89 | +0.26 | -0.94 | -0.60 |
| Payment | +0.60 | +0.31 | -0.26 | -0.60 | -0.37 |
| OrderStatus | +0.94 | +0.89 | +0.26 | -0.94 | -0.60 |
| StockLevel | +1.00 | +0.94 | +0.14 | -1.00 | -0.77 |
| (commit wait a commit) | +1.00 | +0.94 | +0.14 | -1.00 | -0.77 |

Spearman rank correlation, the closing commit's four (n = 4):
| p99 of | commit wait a commit | device, a write | Delivery completed / queued | commits a second | lock wait a commit |
| --- | --- | --- | --- | --- | --- |
| NewOrder | +1.00 | +0.80 | +0.80 | -0.80 | +0.40 |
| Payment | +0.80 | +1.00 | +0.40 | -1.00 | +0.80 |
| OrderStatus | -0.40 | -0.80 | +0.20 | +0.80 | -0.60 |
| StockLevel | +0.40 | +0.80 | +0.20 | -0.80 | +1.00 |
| (commit wait a commit) | +1.00 | +0.80 | +0.80 | -0.80 | +0.40 |

Rank correlations over 4, 6 and 10 points are descriptions of these reps,
not tests; the two configurations are pooled in them, which the close's
file did not do for a spread.

- **Within the opening commit's binary the three p99s rank with the
  device's write time in the rep** at +0.89, +0.89 and +0.94, the one
  column here that is not itself a part of the latency (and it is partly
  what the rep made, as said above). Their rank with commit wait a commit
  (+0.94, +0.94, +1.00) and commit wait's with the throughput (-1.00) are
  in part built in: a commit's wait is inside every writing transaction's
  latency, and 16 closed-loop terminals commit as fast as their latency
  lets them. What the columns say together is that a rep that met a slower
  sync is slower in every figure at once. Delivery's completed / queued
  ranks with the three at +0.14 to +0.26, which says little: four of the
  six reps do not keep up at all.
- **On the closing commit's binary, of the three, NewOrder's p99 alone
  ranks with commit wait** (+1.00 over its four reps): OrderStatus's ranks
  with it at -0.40 and StockLevel's at +0.40. Four points.
- **B's reps lie on the same order in NewOrder's p99 but one**: B1, B4 and
  B2 sit among the opening commit's reps of like commit wait (22.50 ms at
  2,557 µs beside 22.49 at 2,596; 23.38 at 2,639 beside 22.99 at 2,669;
  25.18 at 2,834 beside 25.00 at 2,868). **B3 does not**: 25.00 ms at
  2,685 µs, where A3 and A2 read 22.99 and 23.25 ms at 2,669 and 2,675 µs.
  One rep; not explained.
- **Payment's p99 is the type that does not follow** (+0.60 within the
  opening commit, +0.64 over all ten): B4 and B2 read 30.70 and 30.86 ms at
  2,639 and 2,834 µs, AP6 27.63 ms at 2,868 µs. B's two default-configuration
  reps read 25.41 and 27.62 ms, so the excess is in B's `ash_interval_ms =
  100` reps alone. Whether the 10 Hz sampler meets B's Payment differently,
  or two reps fell so, is not read.

## The stalls, in both arms

- **The cell's stalls fall on the checkpoint's cadence.** Every rep runs 41 or 42
  checkpoints in its 210 s (the 5 s cadence), which together last 35.48 to
  41.98 s, 16.9 to 20.0 % of the window, 16 to 22 of them over 1 s; the 25 to
  33 seconds in which the cell commits under half its median rate fall
  mostly 5 s apart (`rig/k2_meta.py` prints them). A checkpoint writes
  15,900 to 16,700 pages a run to the device the log syncs on. That p99.9
  (176 to 351 ms for NewOrder) and the maxima (604 to 888 ms) fall inside
  checkpoint runs is not read: no latency carries its instant here.
- **Read with the ranks above, a short type's p99 here is a reading of how
  the log's sync fares on the drive in that rep** as much as of the build:
  the same binary moved its median checkpoint from 504 to 1,035 ms between
  two adjacent reps.
- B's checkpoints are not longer than the opening commit's by more than the
  reps' own spread: 36.64 to 41.98 s summed against 36.76 to 38.64 s (arm
  M) and 35.48 and 39.39 s (arm P); pages flushed 673,086 to 700,617
  against 667,564 to 686,091 (arm M) and 701,195 and 681,625 (arm P).

## Waits (last run)

Both reps of this set read `sys.ash` at `ash_interval_ms = 100` once the
driver had ended and before the server stopped, as the close's A2, B2, B4
and A4 did; the window is the driver's 210 s on the instance's monotonic
clock (the host's offset re-read at this analysis: unchanged to the
millisecond). The last sample read is 4.92 and 4.02 s after the window's
end. A share is of the window's non-idle samples, the background's
included; the long-wait rows are of session samples.

| figure | AP5 | AP6 | A's arm M, 100 ms (A2, A4) | B, 100 ms (B2, B4) |
|---|---|---|---|---|
| commit wait a commit (`sys.wait_stats`) | 2,232.0 µs | 2,867.9 µs | 2,675.1 and 2,508.6 µs | 2,833.8 and 2,639.3 µs |
| lock wait a commit | 2,129.8 µs | 1,862.2 µs | 2,051.0 and 2,060.0 µs | 1,847.3 and 1,916.5 µs |
| CPU a commit | 1,033.8 µs | 951.2 µs | 1,017.5 and 1,013.0 µs | 946.9 and 964.2 µs |
| Scheduler a commit | 135.2 µs | 126.5 µs | 146.2 and 149.2 µs | 121.7 and 121.6 µs |
| System I/O a commit | 45.2 µs | 54.9 µs | 50.4 and 50.4 µs | 59.3 and 52.4 µs |
| User I/O a commit | 1.8 µs | 2.9 µs | 3.3 and 0.9 µs | 2.0 and 2.2 µs |
| ASH samples in the window / late | 39,066 / 81 samples | 38,711 / 48 samples | 39,372 / 17 and 39,485 / 48 samples | 38,083 / 0 and 38,365 / 37 samples |
| ASH Commit share | 48.7 % | 55.3 % | 52.4 and 50.9 % | 55.3 and 53.2 % |
| ASH Application share | 39.2 % | 33.2 % | 35.8 and 36.8 % | 33.2 and 35.3 % |
| ASH CPU share | 11.4 % | 10.5 % | 10.9 and 11.5 % | 10.5 and 10.5 % |
| ASH System I/O share | 0.8 % | 0.9 % | 0.8 and 0.9 % | 1.0 and 0.9 % |
| in `commit.wal_flush` for 10 ms or more | 16.09 % | 20.38 % | 18.24 and 17.59 % | 19.96 and 18.70 % |
| in `commit.wal_flush` for 20 ms or more | 12.42 % | 15.35 % | 13.99 and 13.58 % | 15.35 and 14.81 % |
| in `app.lock_wait` for 10 ms or more | 1.60 % | 0.91 % | 1.75 and 1.60 % | 1.07 and 0.94 % |
| in `app.lock_wait` for 20 ms or more | 0.30 % | 0.09 % | 0.28 and 0.28 % | 0.14 and 0.14 % |

**What bounds the cell is unchanged**: the log's sync and row locks, 49 to
55 % and 33 to 39 % of the samples. The close read "the longer waits in B
are commit waits" from B2 and B4 standing above A2 and A4 in the share of
samples 10 ms or more into a commit wait; AP6, without the engine's retire,
stands above all four (20.38 %), and AP5 under all four (16.09 %). That
share follows the rep, not the arm.

## Against this engine's earlier figures for the cell

TXN-AA-002-S1 ran arm P once on the archive's `v3.6.10` binary under the
same cut of the method (`instructions/v3.6.0/txn-aa-002-s1-switches.md`
§1.1; its `ash_interval_ms` is not read here):

| figure | TXN-AA-002-S1 P (`v3.6.10`, one rep) | AP5 | AP6 | delta, AP5 / AP6 |
|---|---|---|---|---|
| NOPM | 88,970 NOPM | 89,552 NOPM | 83,720 NOPM | +0.7 % / -5.9 % |
| completed / queued | 0.980 | 0.968 | 0.999 | -0.012 / +0.019 |
| Delivery p50 | 1.17 s | 2.41 s | 1.23 s | +106 % / +5 % |
| NewOrder p50 / p99 | 2.61 / 22.74 ms | 2.69 / 22.32 ms | 2.69 / 25.00 ms | p99 -1.8 % / +9.9 % |
| Payment p50 / p99 | 3.40 / 26.03 ms | 3.62 / 26.45 ms | 3.52 / 27.63 ms | p99 +1.6 % / +6.1 % |
| OrderStatus p99 | 16.81 ms | 14.48 ms | 20.28 ms | -13.9 % / +20.6 % |
| StockLevel p99 | 12.98 ms | 12.12 ms | 15.45 ms | -6.6 % / +19.0 % |
| `oc_new_order` delete-marked at the end | 8,703 rows | 10,736 rows | 11,490 rows | +23 % / +32 % |

S1's one rep lies between this set's two in every p99 but Payment's, where
it is 0.42 ms under both. **The arm's rep-to-rep spread on one binary - 12 %
in NewOrder's p99, 40 % in OrderStatus's, 27 % in StockLevel's - is wider
than the difference the close read between A and B in those types** (4.5 and
5.9 %, 5.3 %, 7.6 % on the means). Payment's is not: 4.5 % between AP5 and
AP6 against the close's 11.4 % at `ash_interval_ms = 100`.

## Not verified

- The cause of Payment's p99 in B2 and B4, and of NewOrder's in B3.
- Whether B raises the device's write time itself. It needs the device
  held: `DEV-FIXED` at a level, or this method with a probe a rep and more
  than two reps a configuration.
- Arm M's own rep-to-rep spread on the opening commit beyond its four reps;
  arm P stands in for it here and is another workload.
- H4 for a relation that deletes nothing; H5 and the p99 over 600 s; H6
  behind a gate - as the close's file left them.
- Every figure is this host's: one NVMe, 8 P cores for the server.
