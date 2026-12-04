# WAL-AB-004-S1 - the body pool on the host's drive under `DEV-GATED`: no roll waits on the read-back and the wal directory stays inside the pool's bound; the rate inside A's interval; every B' cell above A's CPU, two by about 3 %

[measured] A (the pool off) and B' (on), built at `8207dfd4f`, run
A, B', A, B', A, B' at 4 cores on the host's NVMe, each cell behind
`DEV-GATED`'s gate. **H3 and H4 hold**: no roll of any cell waited on its
body ahead or built it inline, and B''s wal directory at its highest
second is 1,280 MiB at most against a bar of 1,344 (A's highest 1,088 plus
4 x 64 MiB), the pooled bodies reaching the bound (4) once. **H1 holds,
inside A's A/A interval**: B' read 6,166 to 6,614 tps against A's 5,862 to
6,840, so nothing is claimed either way (WAL-AB-002 R6). **H2 is refuted
by the letter**: B' read 343, 352 and 353 µs of server CPU an operation
against A's 337 to 343, every cell above A's high end (342.65 unrounded):
`c4-bp1` by 2.7 %, `c4-bp3` by 3.1 %, `c4-bp2` by 0.2 %; its cause is not
traced. B' wrote 15.2 to 16.6 KiB to the device a transaction against A's
19.6 to 20.1 (no bar). Work order:
`instructions/v3.6.0/workorder-wal-ab-004-pool-read-back-on-the-drive.md`.

## Stamp

| row | value |
|---|---|
| Method | **`DEV-GATED`** (the operator's, 2026-12-04): the host's NVMe (`nvme0n1`), a cell started on a lone-syncer probe at or above 73,332 syncs in 6 s after 90 s idle, one re-probe after 60 s more. Nothing here is set beside a `DEV-FIXED`, `DEV-ASIS` or `DEV-TMPFS` figure (WAL-AB-002 R6) |
| Binaries | A: `bin-a`, B': `bin-bp`, both built at `8207dfd4f` (`v3.6.7-6-g8207dfd4f`) by `archive/wal-ab-004-s1/launchers/build.sh`, `KDS_WAL_SEGMENT_POOL` OFF and ON; eqbench WAL-AB-001-S4's copy. sha256 in `run/binaries-sha256.txt` |
| Kernel | `7.3.6-300.fc45.x86_64` |
| Launcher | `archive/wal-ab-004-s1/launchers/s1_run.sh` as archived: the quiet-host gate (process names, up to 300 s), the probe gate, GE's `cell.sh` unmodified (scenario 5, 32 terminals, 8 warehouses, `group`, a 30 s window, server on CPUs 0-3, harness on 16-23, `ash_interval_ms = 100`), `devsample.py` and WAL-AB-001-S5's `s5side.py` (warm = 0) beside it |
| Run | 01:43:35 to 01:59:34 UTC 2026-12-04 (959 s; 2026-12-04 10:43 to 10:59 (KST)) under `mlock measure`. An earlier start at 01:39 ran nothing (the launcher lacked its execute bit). No `ORPHAN` line in the watchdog |
| Host | load average 0.63 to 1.00 at each cell's start, no compiler, build or test process (each cell's `host.txt`). Three long-running `kds_server`s of other projects wrote 0.1 to 0.4 MB in a 5 s read during `c4-a1` (a session observation, `/proc/<pid>/io`; not archived) |
| Waits (last run) | each cell is its own last run: `sys.ash` over its window in §3a; eqbench's wait events an operation in §3 |
| Raw | `bench/v3.6.7/archive/wal-ab-004-s1/run/` (every `.jsonl` gzipped). `s1_summ.py` (§1, §4), WAL-AB-002-S3's `s3_summ.py` (§1's KiB a transaction), GE's `gesumm.py` (§2, §3) and WAL-AB-003-S1's `ash_summ.py` (§3a) regenerate every table from it |
| Previous number, same shape and method | WAL-AB-002-S3 (`DEV-GATED`, 4 cores, at `7c5b194c4`, another build): A 6,295 and 6,319 tps, 345 and 350 µs; B' 6,088 tps, 346 µs (one cell). Here A 5,862 and 6,840 tps, 337 and 343 µs. Not read as a delta: another build (WAL-AB-004 §2) |

**`c4-a1` is reported, not read** (the order's R2): its probe read 61,020
and, 60 s later, 59,201 syncs in 6 s, under the gate, with 86 to 93 µs a
device flush against 69 to 72 µs at WAL-AB-002-S3's rested probes. It is
the first cell after another session's measurement (IO-AA-001-S4) let go
of the lock. Every later probe passed (78,526 to 80,228). That the drive
was still in that run's state is `[assumed]`. A's interval rests on two
cells, `c4-a2` and `c4-a3`.

## 1. The cells `[measured]`

| cell | arm | gated | rate (tps) | server CPU an op (µs) | device MiB written | device KiB a transaction (estimate) | device MiB read | pool reads x 64 MiB | pool: taken / read / built | first body pooled, from the window start |
|---|---|---|---|---|---|---|---|---|---|---|
| c4-a1 | A | **no** | 4,976 | 344 | 2,470 | 18.82 | 18.5 | 0 | 0 / 0 / 13 | never |
| c4-bp1 | B' | yes | 6,202 | 352 | 2,721 | 16.64 | 53.1 | 320 | 5 / 5 / 11 | +5.3 s |
| c4-a2 | A | yes | 6,840 | 337 | 3,526 | 19.55 | 314.0 | 0 | 0 / 0 / 18 | never |
| c4-bp2 | B' | yes | 6,614 | 343 | 2,882 | 16.53 | 205.1 | 576 | 9 / 9 / 8 | +8.1 s |
| c4-a3 | A | yes | 5,862 | 343 | 3,104 | 20.08 | 3.3 | 0 | 0 / 0 / 15 | never |
| c4-bp3 | B' | yes | 6,166 | 353 | 2,463 | 15.15 | 163.4 | 512 | 8 / 8 / 7 | +5.2 s |

Rate and CPU an op are eqbench's over its 30 s mix; the device and pool
columns span the samples inside `window.json`'s 28 s window (27 s between
the first and last device sample). "Device" is the
whole `nvme0n1`: the log, the data file and anything else on it. "KiB a
transaction" is the device's bytes over eqbench's mix rate times the
sampled seconds, an estimate (as WAL-AB-002-S3's). Every cell returned 0,
0 transactions failed, checks 5 of 5.

**The device's reads do not isolate the read-back.** B''s cells read 53
to 205 MiB from the device while the preparer read 320 to 576 MiB of taken
bodies, but A's gated cells, which read no body, read 3.3 and 314 MiB:
the data file's reads share the count and vary by two orders of magnitude
between A's cells. What share of the read-back the drive served rather
than the page cache is **unverified**; reading it needs the preparer's
reads counted apart (a per-thread `read_bytes` from `/proc/<pid>/task/<tid>/io`
beside each cell).

## 2. Latency, the full table `[measured]`

| cell | rate | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|
| c4-a1 | 4,976 tps | 0.09 ms | 1.58 ms | 3.39 ms | 16.98 ms | 32.82 ms | 552.74 ms |
| c4-bp1 | 6,202 tps | 0.09 ms | 1.55 ms | 3.29 ms | 13.67 ms | 21.61 ms | 417.47 ms |
| c4-a2 | 6,840 tps | 0.09 ms | 1.51 ms | 3.13 ms | 12.50 ms | 20.20 ms | 513.99 ms |
| c4-bp2 | 6,614 tps | 0.09 ms | 1.53 ms | 3.27 ms | 13.80 ms | 20.74 ms | 402.94 ms |
| c4-a3 | 5,862 tps | 0.10 ms | 1.54 ms | 3.29 ms | 14.22 ms | 21.83 ms | 675.91 ms |
| c4-bp3 | 6,166 tps | 0.09 ms | 1.60 ms | 3.42 ms | 14.20 ms | 21.30 ms | 596.83 ms |

## 3. Waits `[measured]`

| cell | `w3_sync_wait` a commit | `w4_sync` a commit | `w1`+`w2`+`w5` | through two syncs | `commit.wal_flush` an op | `sched.run_queue` an op | `app.lock_wait` an op | a log sync, mean | data-file syncs, mean |
|---|---|---|---|---|---|---|---|---|---|
| c4-a1 | 2,845 µs | 1,249 µs | 72 µs | 88 % | 3,468 µs | 772 µs | 565 µs | 422 µs | 9,353 µs |
| c4-bp1 | 1,348 µs | 808 µs | 71 µs | 85 % | 2,029 µs | 817 µs | 607 µs | 276 µs | 10,274 µs |
| c4-a2 | 1,195 µs | 629 µs | 65 µs | 87 % | 1,697 µs | 793 µs | 559 µs | 269 µs | 3,538 µs |
| c4-bp2 | 1,200 µs | 542 µs | 68 µs | 86 % | 1,770 µs | 814 µs | 584 µs | 255 µs | 3,841 µs |
| c4-a3 | 1,670 µs | 824 µs | 70 µs | 86 % | 2,433 µs | 800 µs | 575 µs | 305 µs | 6,802 µs |
| c4-bp3 | 1,579 µs | 655 µs | 70 µs | 85 % | 2,062 µs | 823 µs | 595 µs | 281 µs | 6,663 µs |

**The rate follows the drive's sync time, in both arms.** A's two gated
cells differ by 16.7 % in rate (6,840 over 5,862) with a log sync of 269
against 305 µs and a data-file sync of 3,538 against 6,802 µs;
`commit.wal_flush` an operation is the largest wait in every cell. The
gate admits a drive at 90 % of its rested probe, and inside that band the
cells spread this wide: it is why H1 reads inside A's interval.

## 3a. `sys.ash` over the window `[measured]`

| cell | samples | instants a core | dropped / busy | CPU | Application | other classes | largest waits (share of samples) |
|---|---|---|---|---|---|---|---|
| c4-a1 | 8459 | 280 | 0 / 0 | 29.6 % | 9.0 % | 61.4 % | `commit.wal_flush` 60.8 %, `app.lock_wait` 9.0 %, `sysio.wal_write` 0.5 % |
| c4-bp1 | 8254 | 281 | 0 / 0 | 44.0 % | 13.9 % | 42.1 % | `commit.wal_flush` 41.6 %, `app.lock_wait` 13.9 %, `sysio.wal_write` 0.4 % |
| c4-a2 | 8144 | 280 | 0 / 0 | 47.0 % | 14.1 % | 39.0 % | `commit.wal_flush` 38.7 %, `app.lock_wait` 14.1 %, `sysio.wal_write` 0.2 % |
| c4-bp2 | 8238 | 280 | 0 / 0 | 46.8 % | 13.7 % | 39.5 % | `commit.wal_flush` 39.1 %, `app.lock_wait` 13.7 %, `sysio.wal_write` 0.3 % |
| c4-a3 | 8271 | 280 | 0 / 0 | 40.8 % | 12.1 % | 47.1 % | `commit.wal_flush` 46.6 %, `app.lock_wait` 12.1 %, `sysio.wal_write` 0.3 % |
| c4-bp3 | 8286 | 280 | 0 / 0 | 41.5 % | 12.8 % | 45.6 % | `commit.wal_flush` 45.1 %, `app.lock_wait` 12.8 %, `sysio.wal_write` 0.4 % |

## 4. The roll and the wal directory `[measured]`

| cell | arm | roll body: hit / waited / inline | wait on the body (µs) | wal directory, highest second (MiB) | most files at once | pooled bodies, highest second (MiB) | bodies then |
|---|---|---|---|---|---|---|---|
| c4-a1 | A | 12 / 0 / 0 | 0 | 896 | 14 | 0 | 0 |
| c4-bp1 | B' | 15 / 0 / 0 | 0 | 1,280 | 20 | 256 | 4 |
| c4-a2 | A | 17 / 0 / 0 | 0 | 1,088 | 17 | 0 | 0 |
| c4-bp2 | B' | 17 / 0 / 0 | 0 | 1,152 | 18 | 192 | 3 |
| c4-a3 | A | 15 / 0 / 0 | 0 | 1,088 | 17 | 0 | 0 |
| c4-bp3 | B' | 15 / 0 / 0 | 0 | 1,024 | 16 | 192 | 3 |

The roll counts are the window's (sys.meta on core 0, the log's core);
the directory's highest second is over the whole cell, start to stop.

## 5. The hypotheses (gated cells; A's interval from `c4-a2`, `c4-a3`)

| id | reading | verdict |
|---|---|---|
| H1 | B' 6,202 / 6,614 / 6,166 tps against A's 5,862 to 6,840 | **holds**, every B' cell inside A's interval; no difference claimed either way (WAL-AB-002 R6) |
| H2 | B' 352 / 343 / 353 µs an op against A's 337 to 343 | **refuted by the letter**: every B' cell over A's high end (`c4-a3`, 342.65 µs unrounded): `c4-bp1` +2.7 %, `c4-bp3` +3.1 %, `c4-bp2` +0.2 % (343.24). A's interval is two cells (`c4-a1`, not read, 344) |
| H3 | waited 0, inline 0 in every B' cell, as in A | **holds** |
| H4 | B''s highest 1,280 / 1,152 / 1,024 MiB against 1,088 + 256 = 1,344 | **holds**; the bound reached once (`c4-bp1`, 4 bodies) |

**H2's cause is not traced.** The read-back's own copy is too small to be
it, as an estimate: 320 to 576 MiB a window read from the page cache at a
few GiB/s is about 0.1 to 0.2 CPU-seconds, against an excess of about 1.7
CPU-seconds (3 % of 353 µs times about 166,000 operations in `c4-bp3`'s
window): about a tenth of it (basis: memory copy rate on this host not
measured here, taken as 3 to 5 GiB/s; confidence: low). The candidates are a device
read's completion on the server's CPUs and the noise of a two-cell
interval. Method that would decide it: the preparer thread's CPU time
(`/proc/<pid>/task/<tid>/stat`) and `read_bytes` beside each cell, and
more A cells. No `DEV-FIXED` reading of H2 is set beside this one
(WAL-AB-002 R6).

## 6. What this does not show

- The read-back's share served by the drive (§1).
- H7, H8, `L0` (WAL-AB-004 §6), a longer cell, 1, 2 or 8 cores.
- KG-513's wider form: a durability gap no measurement closes.
