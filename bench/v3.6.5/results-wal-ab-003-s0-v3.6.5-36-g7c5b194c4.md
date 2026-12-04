# WAL-AB-003-S0 - H1: `DEV-FIXED` is a method at `L100` and `L1000`; at `L0` its probe test fails by the letter at the probe's 0.1 µs resolution

[measured] WAL-AB-002's H1, run for the first time: 12 cells of arm A at 4
cores, 4 a level, each on a device made new. **H1 holds at `L100` and
`L1000`.** At `L0` both cell tests hold (rate 4.1 %, server CPU an
operation 2.9 %), and **the probe test fails by its letter**: one probe read
2.0 µs against the first's 1.9 µs, +5.3 %, a step of the probe's printed
resolution (0.1 µs), where 5 % of the level is 0.095 µs. By R1 no cell is
read at `L0` until the operator marks Q3 (the order's §5). That H1 is read
per level at all, where WAL-AB-002's H1 stops the whole method on a
refutation, is itself open (the order's Q4). Work order:
`instructions/v3.6.0/workorder-wal-ab-003-dev-fixed-levels.md`.

## Stamp

| row | value |
|---|---|
| Method | **`DEV-FIXED`**, cache mode `wt`, levels `L0`, `L100`, `L1000`. No figure here is set beside a `DEV-GATED`, `DEV-ASIS` or `DEV-TMPFS` figure (WAL-AB-002 R6) |
| Binary | arm A, `kds_server` built at `7c5b194c4` (`v3.6.5-36-g7c5b194c4`), `KDS_WAL_SEGMENT_POOL=OFF`, Release with frame pointers: WAL-AB-002-S3's `~/bench-runs/wal-ab-002/s3/bin-a` (sha256 `df399bd8...`), eqbench `cda601dd...`. No build input changed from `7c5b194c4` to the checkout `bd715dc8b` (`git diff` over `include src tests tools contrib sim CMakeLists.txt cmake` empty) |
| Rig | WAL-AB-002's `s0_h1.sh` unmodified (`bench/v3.6.5/archive/wal-ab-002-s0/rig/`); `/usr/local/sbin/kds-devfixed` sha256 `29da8034...`, equal to `rig/devfixed.sh` |
| Device | `/dev/kdsfixed`, 8,192 MiB memory-backed, 4 KiB blocks, `write_through`, `discard=1`, XFS `noatime,discard`; every cell's read-back in `devices.txt` (`irqmode` 0 / `completion_nsec` 0 at `L0`, `irqmode` 2 at `L100` and `L1000`) |
| Kernel | `7.3.6-300.fc45.x86_64` |
| Cell | GE's `cell.sh` unmodified: eqbench scenario 5, 32 terminals, 8 warehouses, `group`, 4 cores, a 30 s window, server on CPUs 0-3, harness on 16-23, `ash_interval_ms = 100`; the log and the data file on the device |
| Run | under `mlock measure`, asked 00:34:08 UTC 2026-12-04, held from 00:35:35 (87 s waiting for another session's suite, outside the budget); 00:35:35 to 00:45:44 UTC, 609 s. No `ORPHAN` line in the 60 s watchdog |
| Host load | per cell in its `host.txt`: load average 3.98 to 5.70 at a cell's start, "no build or test process" in every cell |
| Waits (last run) | each cell is its own last run: `sys.ash` over its window (`window.json`'s `ash`, 100 ms) in §3a; the wait statistics an operation (eqbench's `events`, from `out.json`) in §3 |
| Raw | `bench/v3.6.5/archive/wal-ab-003-s0/h1/` (the run directory, `gcsamples.jsonl` gzipped); `h1_check.py` beside it |

## 1. H1 `[measured]`

`h1_check.py`: spread is (max - min) / min over a level's four cells;
a probe is flushprobe.py's 500-sync p50 on the cell's own device before the
cell.

| level | cell | rate (tps) | server CPU an op (µs) | probe sync p50 (µs) | probe against the level's first |
|---|---|---|---|---|---|
| L0 | L0-a1 | 8,857 | 354 | 1.9 | +0.0 % |
| L0 | L0-a2 | 8,809 | 356 | 2.0 | +5.3 % |
| L0 | L0-a3 | 8,854 | 355 | 1.9 | +0.0 % |
| L0 | L0-a4 | 8,511 | 364 | 1.9 | +0.0 % |
| L100 | L100-a1 | 8,829 | 354 | 104.1 | +0.0 % |
| L100 | L100-a2 | 8,853 | 355 | 104.2 | +0.1 % |
| L100 | L100-a3 | 8,786 | 355 | 104.1 | +0.0 % |
| L100 | L100-a4 | 8,770 | 355 | 104.1 | +0.0 % |
| L1000 | L1000-a1 | 8,768 | 350 | 1,014.0 | +0.0 % |
| L1000 | L1000-a2 | 8,960 | 347 | 1,010.6 | -0.3 % |
| L1000 | L1000-a3 | 9,029 | 344 | 1,012.1 | -0.2 % |
| L1000 | L1000-a4 | 8,964 | 345 | 1,013.8 | -0.0 % |

| level | rate spread | CPU an op spread | widest probe from the first | H1 |
|---|---|---|---|---|
| L0 | 4.1 % | 2.9 % | 5.3 % | **refuted by the letter** (the probe test) |
| L100 | 1.0 % | 0.5 % | 0.1 % | **holds** |
| L1000 | 3.0 % | 1.9 % | 0.3 % | **holds** |

- **`L0`'s probe failure is the probe's resolution.** flushprobe.py prints
  each quantile to 0.1 µs; `L0-a2`'s p0 to p90 sat one step above the
  others' (p0 1.9 against 1.8, p25 and p50 2.0 against 1.9, p90 2.1
  against 2.0); its p99 (2.5) and max (19.9 µs) did not (`L0-a4`: 3.7 and
  22.1).
  5 % of 1.9 µs is 0.095 µs, under one printed step, so any one-step move
  refutes. The cell tests at `L0` hold, with the widest of the three
  levels' rate spread (4.1 %, `L0-a4` 3.5 % under the next lowest).
- Every cell returned 0, 0 transactions failed, checks 5 of 5, 28 samples
  in the window.

## 2. Latency, the full table `[measured]`

`L0`'s rows are S0's cells reported whole; nothing at `L0` is read past
H1 (R1, Q3).

eqbench's own over the mix (`gesumm.py`):

| cell | rate | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|
| L0-a1 | 8,857 tps | 0.08 ms | 1.35 ms | 2.73 ms | 9.22 ms | 12.85 ms | 38.55 ms |
| L0-a2 | 8,809 tps | 0.08 ms | 1.39 ms | 2.86 ms | 9.12 ms | 12.73 ms | 38.82 ms |
| L0-a3 | 8,854 tps | 0.10 ms | 1.46 ms | 3.11 ms | 8.34 ms | 11.64 ms | 34.20 ms |
| L0-a4 | 8,511 tps | 0.08 ms | 1.47 ms | 3.07 ms | 9.17 ms | 12.84 ms | 37.22 ms |
| L100-a1 | 8,829 tps | 0.09 ms | 1.50 ms | 3.04 ms | 8.45 ms | 11.80 ms | 35.09 ms |
| L100-a2 | 8,853 tps | 0.10 ms | 1.51 ms | 3.11 ms | 8.26 ms | 11.52 ms | 38.54 ms |
| L100-a3 | 8,786 tps | 0.09 ms | 1.42 ms | 2.84 ms | 9.44 ms | 13.18 ms | 33.48 ms |
| L100-a4 | 8,770 tps | 0.09 ms | 1.42 ms | 2.77 ms | 9.32 ms | 12.82 ms | 30.42 ms |
| L1000-a1 | 8,768 tps | 0.11 ms | 2.05 ms | 3.07 ms | 7.16 ms | 9.63 ms | 36.83 ms |
| L1000-a2 | 8,960 tps | 0.29 ms | 2.05 ms | 3.06 ms | 7.12 ms | 9.20 ms | 27.52 ms |
| L1000-a3 | 9,029 tps | 0.25 ms | 2.05 ms | 3.06 ms | 7.11 ms | 9.19 ms | 30.62 ms |
| L1000-a4 | 8,964 tps | 0.27 ms | 2.05 ms | 3.06 ms | 7.12 ms | 9.21 ms | 25.78 ms |

## 3. Waits `[measured]`

| cell | `w3_sync_wait` a commit | `w4_sync` a commit | `w1`+`w2`+`w5` | log syncs | a log sync, mean | data-file syncs, mean | `commit.wal_flush` an op | `sched.run_queue` an op | `app.lock_wait` an op |
|---|---|---|---|---|---|---|---|---|---|
| L0-a1 | 19 µs | 5 µs | 72 µs | 6,495/s | 5 µs | 192 µs | 88 µs | 953 µs | 764 µs |
| L0-a2 | 20 µs | 5 µs | 73 µs | 6,378/s | 5 µs | 203 µs | 91 µs | 970 µs | 734 µs |
| L0-a3 | 21 µs | 5 µs | 76 µs | 6,276/s | 5 µs | 195 µs | 94 µs | 970 µs | 703 µs |
| L0-a4 | 20 µs | 5 µs | 77 µs | 6,137/s | 5 µs | 199 µs | 94 µs | 998 µs | 765 µs |
| L100-a1 | 50 µs | 117 µs | 74 µs | 6,928/s | 118 µs | 437 µs | 226 µs | 922 µs | 669 µs |
| L100-a2 | 50 µs | 117 µs | 74 µs | 6,920/s | 118 µs | 443 µs | 226 µs | 927 µs | 646 µs |
| L100-a3 | 52 µs | 118 µs | 75 µs | 6,750/s | 119 µs | 452 µs | 228 µs | 925 µs | 684 µs |
| L100-a4 | 50 µs | 116 µs | 72 µs | 6,918/s | 117 µs | 428 µs | 222 µs | 932 µs | 699 µs |
| L1000-a1 | 476 µs | 1,018 µs | 44 µs | 970/s | 1,031 µs | 5,723 µs | 1,531 µs | 519 µs | 252 µs |
| L1000-a2 | 475 µs | 1,019 µs | 42 µs | 970/s | 1,032 µs | 5,952 µs | 1,528 µs | 495 µs | 232 µs |
| L1000-a3 | 477 µs | 1,020 µs | 40 µs | 969/s | 1,032 µs | 6,251 µs | 1,529 µs | 489 µs | 226 µs |
| L1000-a4 | 476 µs | 1,021 µs | 42 µs | 968/s | 1,032 µs | 6,178 µs | 1,531 µs | 492 µs | 238 µs |

Every cell rolled the log 21 or 22 times in its window, at 50 to 53 MiB/s.

## 3a. `sys.ash` over the window `[measured]`

`ash_summ.py` (in `archive/wal-ab-003-s1/launchers/`) over `window.json`'s
`ash` block: a sample is one task's state at a 100 ms instant on its core,
so samples run several to an instant; shares are of samples. The sampler
cannot show a wait shorter than its interval except by its frequency, nor
which statement waited (`docs/spec/sys-views.md` §6.7).

| cell | samples | instants a core | dropped / busy | CPU | Application | other classes | largest waits (share of samples) |
|---|---|---|---|---|---|---|---|
| L0-a1 | 7861 | 280 | 0 / 0 | 71.5 % | 24.9 % | 3.5 % | `app.lock_wait` 24.9 %, `commit.wal_flush` 3.5 %, `sysio.checkpoint` 0.1 % |
| L0-a2 | 7900 | 280 | 0 / 0 | 72.4 % | 23.9 % | 3.7 % | `app.lock_wait` 23.9 %, `commit.wal_flush` 3.6 %, `sysio.checkpoint` 0.1 % |
| L0-a3 | 7921 | 280 | 0 / 0 | 73.1 % | 23.0 % | 4.0 % | `app.lock_wait` 23.0 %, `commit.wal_flush` 3.9 %, `sysio.checkpoint` 0.1 % |
| L0-a4 | 7896 | 280 | 0 / 0 | 72.7 % | 23.8 % | 3.6 % | `app.lock_wait` 23.8 %, `commit.wal_flush` 3.5 %, `sysio.checkpoint` 0.0 % |
| L100-a1 | 7874 | 280 | 0 / 0 | 69.9 % | 22.0 % | 8.1 % | `app.lock_wait` 22.0 %, `commit.wal_flush` 8.0 %, `sysio.checkpoint` 0.1 % |
| L100-a2 | 7840 | 280 | 0 / 0 | 70.4 % | 21.2 % | 8.4 % | `app.lock_wait` 21.2 %, `commit.wal_flush` 8.3 %, `sysio.checkpoint` 0.1 % |
| L100-a3 | 7868 | 280 | 0 / 0 | 70.3 % | 21.7 % | 8.0 % | `app.lock_wait` 21.7 %, `commit.wal_flush` 7.9 %, `sysio.checkpoint` 0.1 % |
| L100-a4 | 7924 | 281 | 0 / 0 | 68.9 % | 22.4 % | 8.6 % | `app.lock_wait` 22.4 %, `commit.wal_flush` 8.5 %, `sysio.checkpoint` 0.1 % |
| L1000-a1 | 7968 | 280 | 0 / 0 | 41.9 % | 8.1 % | 50.0 % | `commit.wal_flush` 49.6 %, `app.lock_wait` 8.1 %, `sysio.wal_write` 0.3 % |
| L1000-a2 | 7938 | 280 | 0 / 0 | 42.0 % | 7.5 % | 50.6 % | `commit.wal_flush` 50.2 %, `app.lock_wait` 7.5 %, `sysio.wal_write` 0.3 % |
| L1000-a3 | 7957 | 280 | 0 / 0 | 44.1 % | 7.5 % | 48.4 % | `commit.wal_flush` 48.0 %, `app.lock_wait` 7.5 %, `sysio.wal_write` 0.2 % |
| L1000-a4 | 7952 | 280 | 0 / 0 | 42.3 % | 8.0 % | 49.7 % | `commit.wal_flush` 49.3 %, `app.lock_wait` 8.0 %, `sysio.wal_write` 0.2 % |

## 4. What it says about the engine

- **At each level the cells repeat** (§1), which is what H1 asks; no
  claim is made here across levels (WAL-AB-002 R6).
- **No transaction reached 262 ms at `L100` or `L1000`** (slowest
  38.54 ms). 5 log syncs at `L1000` fell in 8.2 to 16.4 ms (`L1000-a1`
  2, `a2` 1, `a3` 2, `gesumm.py`), none in a longer class. Reported with
  no bar (WAL-AB-002 §3).
- **Previous number for the same shape and method: none.** This is the
  first `DEV-FIXED` engine cell; WAL-AB-002-S3's A cells are `DEV-GATED`
  and are not set beside these (R6).

## 5. What this file cannot say

- Anything at `L0` past H1's own readings, until Q3 is marked.
- The `wc` mode, other core counts, or a power cut (WAL-AB-002 §7, R5).
- Whether the probe's resolution or the device moved in `L0-a2`: the raw
  syncs are not kept, only their quantiles.
