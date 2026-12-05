# WAL-AD-002-S0 - the 30 s arm on C02: smoke rep and the mount after `kill -9`

[measured] One stage's reading, not the milestone's results file (that is
`results-wal-ad-002-s1-v3.6.12.md`, written at S2). Work order:
`instructions/v3.6.0/workorder-wal-ad-002-checkpoint-cadence-on-c02.md`.
Raw output: `archive/wal-ad-002-s0/`.

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`** (Q1 (a), adopted under auto gate, runner run 1796452121849) |
| Version | `v3.6.12` (the measured binary `~/bench-runs/dpa/bin/kds_server-v3.6.12`, sha256 `27983327b296...f363bc`, equal to `KDS-0015`'s); the tree that wrote this file `v3.6.11-79-g12e4eed3a` on `wf-wal-ad-002`, no build input differs from `v3.6.12` |
| Config | `KDS-0016` (db-perf-archive): `KDS-0015` with `checkpoint_interval_ms = 30000`, port 15626, its own data dir; nothing else differs (db-perf-archive `configs/KDS-0016.json` at `4d809bf`; not copied here, its prose is Korean) |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; server on P-cores 0-7 (`cores = 8`), driver E-cores 8-11, collector E-core 12 |
| Gate | 90 s idle, then the lone-syncer probe: 77,717 syncs / 6 s before the smoke, 77,878 before the kill run (need 73,332 = 90 % of the rested 81,480); then the harness restores the base and idles 90 s more |
| Lock | `mlock measure`, acquired with no wait both times: 06:30:38 to 06:42:40 UTC (smoke and the 115 s kill) and 06:49:42 to 06:56:46 UTC (the 300 s kill, §2a); 19 min of the stage's 25 |
| Harness | db-perf-archive `c59c530`, run `20261205-013214-smoke` (a smoke run, not published) |
| ASH | **none**: the archive's collector does not read `sys.ash` (its `samples` is 0 and `waits` empty), so this file carries the cumulative wait statistics instead. S1 must add an ASH read at each rep's end (R5) |

## 1. Smoke rep, 30 s arm: 45 s ramp-up + 210 s window

NOPM 93,222; tpm 207,108; failed 0; aborts: serialization 24, others 0.
The archive's consistency checks (TPC-C 3.3.2, conditions 1-4) pass.

The driver reports these percentiles. It records no p0 or p25, so the table
has neither column; the S1 results file says so too.

| type | commits | p50 ms | p90 ms | p95 ms | p99 ms | p99.9 ms | max ms | mean ms | rt90 |
|---|---|---|---|---|---|---|---|---|---|
| delivery | 28,775 | 1184.44 | 4705.29 | 5324.47 | 5835.31 | 6104.79 | 6156.13 | 1756.17 | pass |
| new_order | 326,276 | 2.59 | 9.14 | 12.46 | 17.95 | 195.98 | 821.65 | 4.37 | pass |
| order_status | 28,984 | 0.48 | 2.18 | 3.47 | 12.68 | 96.86 | 539.39 | 1.44 | pass |
| payment | 311,806 | 3.38 | 13.10 | 15.97 | 22.26 | 357.26 | 742.24 | 5.89 | pass |
| stock_level | 29,037 | 1.38 | 2.70 | 3.48 | 11.09 | 43.10 | 411.25 | 1.88 | pass |

Waits over the window (`sys.wait_stats`' NULL-core total rows, end minus
start, which equal the sum of the 8 cores' rows; "s / window s" is the time
divided by the 210.0 s window - for `cpu.on_cpu` the cores busy, for the
rest the tasks waiting on average):

| event | class | count | s | s / window s |
|---|---|---|---|---|
| idle.background | Idle | 4,798 | 1,674.6 | 7.97 |
| commit.wal_flush | Commit | 680,660 | 1,626.6 | 7.75 |
| app.lock_wait | Application | 1,775,202 | 1,371.3 | 6.53 |
| cpu.on_cpu | CPU | - | 684.6 | 3.26 |
| sched.run_queue | Scheduler | 9,161,284 | 88.1 | 0.42 |
| sysio.wal_write | System I/O | 535 | 7.0 | 0.03 |
| sysio.checkpoint | System I/O | 5,511 | 4.2 | 0.02 |

Correction (review, 2026-12-05): this table first summed the per-core rows
and the NULL-core total row together, so every figure was twice its value.
`commit.wal_flush`'s 680,660 waits now agree with the 680,086 parked commits
below, and its 2,390 µs a wait agrees with the five spans' sum a parked
commit (2,389 µs).

The byte counters H1 reads. The script is `archive/wal-ad-002-s0/rig/arm_read.py`, and
every figure is the window's delta:

| reading | value |
|---|---|
| parked commits (`sys.commit_wait_spans` `commits`, summed over cores) | 680,086 |
| device bytes written (`/proc/diskstats`, nvme0n1) | 16.85 GB, **24,771 B a parked commit** |
| log appended (`wal_append_lsn`) | 5.55 GB, 8,160 B a parked commit |
| `pool_fetch_image_bytes` / `pool_fetch_images` | 771.5 MB / 224,505 |
| `contention_checkpoint_pages_written` | 347,076 |
| `wal_rolls` | 83 |
| commit wait (`w3_sync_wait` + `w4_sync`) a parked commit | 2,255 µs |
| `device_sync`: count, mean (call to return, the sync gate's wait included, `sys-views.md` §6.6a) | 584,145, 279.1 µs |
| device busy (`io_ms` over the window) | 75.9 % |

**Not comparable across methods.** The 35.3 KB per transaction recorded for
`KDS-0015` was not measured with this method, and its denominator is
different. It is cited, not compared (R2). The 5 s arm is read in S1,
interleaved with the 30 s arm.

**Finding, and the reading fixed for S1.** `sys.meta` reports the
session's core's fields (`sys-views.md` §7). The collector read the start
of this window on core 1 and the end on core 3, so the window delta of a
per-core field means nothing. `wal_image_bytes` and `wal_packed_image_bytes`
are such fields (`wal.md`, FD-S1), and `arm_read.py` leaves them out. It
reads only instance-wide fields: the stream's `wal_append_lsn` and
`wal_rolls`, and the contention census. `pool_*` is instance-wide
`[source-read]`: `sys.meta` prints `page_store_.pool_counters()`
(`src/server/command_dispatcher.cpp:2808`), whose `fetch_images` and
`fetch_image_bytes` are single atomics on the store
(`include/kds/storage/device_page_store.hpp:2000-2008`,
`src/storage/device_page_store.cpp:2914-2915, 3676-3677`), and one store
serves every core (`page.md` §6).

## 2. H3: the mount after `kill -9` under C02's load, 30 s, 8 cores

The rig is `archive/wal-ad-002-s0/rig/kill_mount.py`. It restores
`KDS-0016`'s base, starts the server as the harness does, runs the C02
driver (16 terminals, templates mixed) with no ramp-up, and after 115 s of
load sends `kill -9` to the pid it started. It then restarts the server
and times the start until the server accepts.

| reading | value |
|---|---|
| kill | 115.0 s into the load, about 23 s after the last cadence run's anchor (core 2's, at epoch 1796452925); three cadence runs (cores 1, 0, 2) completed under load |
| replay range | from the fold, redo start 479,582,664 (core 3's contribution, published by the clean start's completion checkpoint and not replaced before the kill), to 3,611,383,560 (the mount's completion checkpoint): **3.13 GB**, the whole run's log since the clean start |
| mount, start to accepting | **12.58 s** (the first start, on the clean base: 0.11 s) |
| recovery phases | analysis 4.01 s, redo 6.41 s, undo 0.005 s, completion checkpoint 2.01 s |
| records | 16,069,142 scanned, 392,917 committed, 36,082 aborted, 11 rolled back (108 compensations), redo applied 4,247,330, skipped 15,793,211, 0 pages healed, torn tail 0 |
| checks after the mount (R6) | **pass**, all four: W_YTD = sum(D_YTD); D_NEXT_O_ID - 1 = max(O_ID) = max(NO_O_ID); NEW-ORDER rows contiguous; sum(O_OL_CNT) = ORDER-LINE rows |

The log directory's size at the kill **was not measured**. The rig summed
only the data directory's top-level files, and the segments live under
`kds.db.wal/`, so the rig's reading of 0.0 MiB is wrong and is not used.
Estimate: about 3.0 GiB, segments 7 to 53 (basis: recycling removes only
below the fold's segment, 7; confidence: medium). The archived
`rig/kill_mount.py` has the fix applied after the run: it reads
`kds.db.wal/` recursively. That is the only line that differs from the
script that ran.

**Mechanism** `[source-read]`, `[measured]`. One cadence run per interval
checkpoints one core in turn (`wal.md` §11, DH-Q10 (a)). The log's
`anchor published` lines (`raw/kill_anchor_and_recovery.log`) are each
core's own anchor. Each one's `redo_start` is about the log's end one run
earlier (core 2's 2,056,748,440 at 925 against a durable LSN of
2,065,222,144 at 894). Recovery does not start there. It starts at the
superblock's fold, which is the **lowest** redo start over every core's
latest anchor (`wal.md` §3 and §11, `superblock_checkpoint_anchor.hpp`).
At the kill, cores 3 to 7 still held the anchors of the clean start's
completion checkpoint, at about 479.58 M. Two readings agree on this:

- Recovery committed 392,917 transactions. That is about 115 s of this
  cell's commits (207,108 tpm), not the 55 s a start at 2,056,748,440
  would hold.
- The range is 195 B a scanned record from the fold (3.13 GB over
  16,069,142). From core 2's anchor it would be 97 B. The smoke rep reads
  about 200 B (8,160 B of log a parked commit, over 40.9 records a commit
  from the recovery counts).

The kill therefore read the mount's warm-up, not the steady state at 30 s.
At eight cores a core's turn comes every 8 periods (240 s), so the first
rotation after a start had not finished at 115 s. In the steady state the
fold's redo start is the oldest core's: up to `cores` periods old, plus
about one more (`wal.md` §11). Estimate: at 30 s and 8 cores, a replay
range of 8 to 9 periods, 240 to 270 s of log, or 6.3 to 7.7 GB at this
cell's 26.4 to 28.4 MB/s (basis: the fold rule and the rates read here,
the smoke window's `wal_append_lsn` and the kill run's anchors from 894 to
925; confidence: medium). A kill must fall at least 270 s into the load to
read that state. Q3 (a) sets no bar; Q5 weighs it.

### 2a. The steady state: `kill -9` at 300 s of load

The review found the 115 s kill read the warm-up, so S0 ran the same rig
again with `kill -9` after 300 s of load, past one 240 s rotation. Rig:
`rig/run_s0_kill300.sh`; raw output: `raw/kill300/`. Gate 3 read 77,868
syncs / 6 s (need 73,332). The `mlock measure` lock was acquired at
06:49:42 UTC with no wait, and the run ended at 06:56:46 UTC.

| reading | value |
|---|---|
| kill | 300.2 s into the load |
| the fold at the kill | each core's latest `redo_start`, from the anchors before the kill: core 0's is 1,260,690,384 (published at epoch 1796453544, about 235 s before the kill), the lowest; the others run from 1,917,477,624 (core 1) to 6,671,643,280 (core 6) |
| replay range | 1,260,690,384 to 8,244,289,480 (the mount's first completion checkpoint): **6.98 GB**, inside the 6.3 to 7.7 GB estimated above |
| log directory at the kill | **6,784 MiB** (`kds.db.wal/`, read at the kill by the fixed rig; `kill_mount.json`'s `log_bytes_at_kill` was read after the mount had recycled the log, so its 128 MiB is not this figure) |
| mount, start to accepting | **24.51 s** |
| recovery phases | analysis 9.13 s, redo 14.60 s, undo 0.013 s; the remaining 0.77 s is the completion checkpoint and the start |
| records | 34,317,227 scanned, 836,361 committed, 77,161 aborted, 1 rolled back (52 compensations), redo applied 4,039,349, skipped 38,691,588, 0 pages healed |
| checks after the mount (R6) | **pass**, all four |

**H3's reading, for Q3 and Q5.** At 30 s, 8 cores and C02's load, the
mount after `kill -9` took 24.51 s with a 6.98 GB replay range, which is
about 269 s of log (the fold's LSN was the log's end at about epoch
1796453510, core 6's anchor at 1796453511 reading a durable LSN of
1,268,393,680; the kill was at about 1796453779, 06:56:19 UTC). Analysis
and redo scale with the range: 0.69 µs a scanned record here, against
0.65 µs at 115 s. The worst case is the kill just before the oldest core's
anchor is replaced, and this kill fell there: the next cadence run, core
0's turn, was due at 1796453778.8 (30 s after core 6's at 1796453748.8,
`raw/kill300/checkpoints_before_kill.txt`) and had published no anchor
before the kill. The worst case is therefore this reading plus at most one
run's duration (up to 5.9 s in this run) of log. Estimate: 25 s (basis:
this reading and the per-record rate above; confidence: medium). Q3 (a)
sets no bar.

`[assumed]` The mount at 5 s and 8 cores was not measured, so no figure
here can be set beside 12.58 s or 24.51 s. WAL-AD-001's 1.30 to 3.40 s was measured
at 1 and 4 cores, on scenario 5 and in another cell. It is cited, not
compared.

## 3. What S1 needs from this stage

- The arms are `KDS-0015` (5 s) and `KDS-0016` (30 s), interleaved: 5, 30
  / 30, 5 / 5, 30 under Q2 (b).
- An ASH read at each rep's end (R5). The archive's collector has none.
- `arm_read.py` as fixed above: instance-wide fields only.
- **R7 against the set.** One rep of the scenario's full 120 s + 600 s is
  about 16 minutes with the gate. Basis: 720 s of load, plus the harness's
  147 s and the gate's 96 s, both measured in this stage. Not even one
  interleaved pair of reps (about 32 minutes) fits a 25-minute stage, and
  the budget is kept (Q4 (a)). S1 cuts what does not fit and names the cut.
- **H3 is read** (§2a): the steady state is 24.51 s at a 6.98 GB replay.
  S1 runs no kill.
