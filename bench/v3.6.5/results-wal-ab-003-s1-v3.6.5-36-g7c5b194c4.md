# WAL-AB-003-S1 - the body pool under `DEV-FIXED` at `L100` and `L1000`: fewer bytes and less CPU at each, no roll cost to take away, and the pool's fill not decided

[measured] WAL-AB-002-S3's arms run under `DEV-FIXED` (`wt`) at the two
levels where S0's H1 holds: A (the pool off) and B' (on), A, B', A, B' at
4 cores a level. **H4 and H5 hold at each level**: at `L100` B' writes
13.6 and 14.3 % fewer device bytes a transaction than the low end of A's
interval and costs 1.4 and 3.1 % less server CPU an operation; at `L1000`
8.3 and 10.5 %, and 2.3 and 2.6 %. **H6 is refuted at both levels read**:
the two arms' roll seconds read alike, so the pool buys bytes and CPU only
there. **H7 is not decided**: 33 to 47 % of the bodies the rolls used were
still built in the 15 to 20 s after the pool's first body. **H3 is not
decided at `L100`** and holds at `L1000`. Work order:
`instructions/v3.6.0/workorder-wal-ab-003-dev-fixed-levels.md`.

## Stamp

| row | value |
|---|---|
| Method | **`DEV-FIXED`**, `wt`, `L100` and `L1000`. `L0` not run: H1 is refuted there by the letter (S0; the order's Q3). Nothing here is set beside another method's or level's figure (WAL-AB-002 R6) |
| Binaries | A: `bin-a`, B': `bin-bp`, both built at `7c5b194c4` (`v3.6.5-36-g7c5b194c4`), `KDS_WAL_SEGMENT_POOL` OFF and ON (WAL-AB-002-S3's builds; sha256 in each run's `binaries-sha256.txt`) |
| Device | `/dev/kdsfixed`, 8,192 MiB memory-backed, 4 KiB blocks, `write_through`, `discard=1`, XFS `noatime,discard`, made new for every cell (read-backs in each run's `devices.txt`: `irqmode` 2, `completion_nsec` 100,000 or 1,000,000) |
| Kernel | `7.3.6-300.fc45.x86_64` |
| Launcher | `archive/wal-ab-003-s1/launchers/s1_run.sh` as it stands after the review. **Neither run used it as archived**: run1 ran it with no quiet-host gate, run2 with a gate that matched command lines (below); the gate now matches process names, and the default levels are `L100 L1000`. Each cell: flushprobe.py's 500 syncs, then GE's `cell.sh` unmodified (scenario 5, 32 terminals, 8 warehouses, `group`, a 30 s window, server on CPUs 0-3, harness on 16-23), `devsample.py` and `s5side.py` beside it |
| Runs | **run1** 00:46:00 to 00:53:36 UTC 2026-12-04 (456 s): its `L1000` group is read; **its `L100` group is void** (below). **run2** 00:54:07 to 01:02:27 UTC (500 s, of which 300 s a gate's wait): `L100` read. Both under `mlock measure`, held at once. No `ORPHAN` line in either watchdog |
| Host | per cell in its `host.txt`. run2: load average 0.33 to 3.97 at a cell's start, and at `l100-a2` and `l100-bp2` another session's `mlock build -- cmake --build ... --target kds_tests` waiting on the lock, no compiler running. run1's `L1000` group: 4.58 to 7.14, falling from the void group's build, and the same kind of lock-waiting `mlock build` (`--target kds_server`) listed, no compiler running |
| Waits (last run) | each cell is its own last run: `sys.ash` over its window in §3a; the wait statistics an operation (eqbench's `events`, from `out.json`) in §3 |
| Raw | `bench/v3.6.5/archive/wal-ab-003-s1/run1/`, `run2/` (every `.jsonl` gzipped); `s1_summ.py`, `h3_seconds.py`, `h7_after_fill.py`, `ash_summ.py` and `gesumm.py` regenerate every table here from them |
| Previous number, same shape and method | A: S0's four cells a level (`results-wal-ab-003-s0-...`): `L100` 8,770 to 8,853 tps and 354 to 355 µs, here 8,760 and 8,763 tps and 355 µs; `L1000` 8,768 to 9,029 tps and 344 to 350 µs, here 8,962 and 9,005 tps and 342 and 346 µs. B': none |

**Run1's `L100` group is void** (`bench/README.md`'s host rule): another
session's `cmake --build` of the main checkout at `-j24` ran beside
`l100-a1` and `l100-bp1` (load average 15.44 at `l100-bp1`'s start, a
compiler in its `host.txt`), though the measurement lock was held.
`l100-a1` read 5,144 tps with a 1,486 ms transaction. The group was run
again as run2, and the launcher gained a gate: before a cell, up to 300 s
for no compiler or test process. **As run2 ran it, the gate matched a
command line**, so it also waited on a build that was itself waiting for
the lock: `l100-bp2` started after the full 300 s, with load 0.33 and no
compiler, so the cell is clean; the gate now matches process names only.

## 1. The cells `[measured]`

| cell | arm | level | rate (tps) | server CPU an op (µs) | device MiB written | device KiB a transaction (estimate) | seconds with a log write over 10 µs | rolls | `w3`+`w4` a commit, roll seconds | the other seconds | pool in the window: taken / read / built | first body pooled, from the window start |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| l100-a1 | A | L100 | 8,763 | 355 | 4,466 | 19.33 | 0 of 27 | 22 | 167 µs (22 s) | 165 µs (5 s) | 0 / 0 / 21 | never |
| l100-bp1 | B' | L100 | 9,026 | 344 | 3,976 | 16.71 | 0 of 27 | 23 | 167 µs (23 s) | 167 µs (4 s) | 10 / 10 / 12 | +7.7 s |
| l100-a2 | A | L100 | 8,760 | 355 | 4,483 | 19.41 | 0 of 27 | 22 | 167 µs (22 s) | 167 µs (5 s) | 0 / 0 / 21 | never |
| l100-bp2 | B' | L100 | 8,769 | 350 | 3,828 | 16.56 | 8 of 27 | 21 | 165 µs (21 s) | 162 µs (6 s) | 9 / 9 / 12 | +12.8 s |
| l1000-a1 | A | L1000 | 9,005 | 342 | 3,847 | 16.20 | 0 of 27 | 22 | 1,499 µs (22 s) | 1,493 µs (5 s) | 0 / 0 / 22 | never |
| l1000-bp1 | B' | L1000 | 9,154 | 333 | 3,583 | 14.85 | 0 of 27 | 23 | 1,496 µs (23 s) | 1,491 µs (4 s) | 8 / 8 / 15 | +11.3 s |
| l1000-a2 | A | L1000 | 8,962 | 346 | 4,045 | 17.12 | 0 of 27 | 22 | 1,499 µs (22 s) | 1,492 µs (5 s) | 0 / 0 / 23 | never |
| l1000-bp2 | B' | L1000 | 9,157 | 334 | 3,502 | 14.50 | 0 of 27 | 23 | 1,494 µs (22 s) | 1,488 µs (5 s) | 9 / 9 / 14 | +7.1 s |

"Device KiB a transaction" is the device's bytes in the window (the log
and the data file both: the device holds both) over eqbench's mix rate
times the sampled seconds - an estimate, as WAL-AB-002-S3's. Every cell
returned 0, 0 transactions failed, checks 5 of 5. Probes: `L100` p50 104.1
to 104.3 µs, `L1000` 1,009.7 to 1,014.2 µs.

## 2. Latency, the full table `[measured]`

| cell | rate | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|
| l100-a1 | 8,763 tps | 0.07 ms | 1.44 ms | 2.86 ms | 9.12 ms | 12.63 ms | 31.62 ms |
| l100-bp1 | 9,026 tps | 0.09 ms | 1.43 ms | 2.88 ms | 8.72 ms | 12.10 ms | 37.23 ms |
| l100-a2 | 8,760 tps | 0.08 ms | 1.51 ms | 3.08 ms | 8.48 ms | 11.69 ms | 31.64 ms |
| l100-bp2 | 8,769 tps | 0.09 ms | 1.42 ms | 2.84 ms | 9.48 ms | 13.00 ms | 36.44 ms |
| l1000-a1 | 9,005 tps | 0.29 ms | 2.05 ms | 3.06 ms | 7.12 ms | 9.20 ms | 31.32 ms |
| l1000-bp1 | 9,154 tps | 0.33 ms | 2.05 ms | 3.05 ms | 7.12 ms | 9.19 ms | 31.61 ms |
| l1000-a2 | 8,962 tps | 0.20 ms | 2.05 ms | 3.06 ms | 7.13 ms | 9.20 ms | 25.33 ms |
| l1000-bp2 | 9,157 tps | 0.28 ms | 2.05 ms | 3.06 ms | 7.09 ms | 9.18 ms | 28.70 ms |

## 3. Waits `[measured]`

| cell | `w3_sync_wait` a commit | `w4_sync` a commit | `w1`+`w2`+`w5` | through two syncs | `commit.wal_flush` an op | `sched.run_queue` an op | `app.lock_wait` an op |
|---|---|---|---|---|---|---|---|
| l100-a1 | 50 µs | 117 µs | 73 µs | 75 % | 224 µs | 923 µs | 704 µs |
| l100-bp1 | 50 µs | 117 µs | 72 µs | 76 % | 224 µs | 899 µs | 660 µs |
| l100-a2 | 50 µs | 117 µs | 76 µs | 74 % | 227 µs | 934 µs | 664 µs |
| l100-bp2 | 47 µs | 117 µs | 89 µs | 73 % | 236 µs | 891 µs | 706 µs |
| l1000-a1 | 478 µs | 1,020 µs | 41 µs | 97 % | 1,531 µs | 491 µs | 233 µs |
| l1000-bp1 | 477 µs | 1,018 µs | 42 µs | 98 % | 1,529 µs | 478 µs | 227 µs |
| l1000-a2 | 477 µs | 1,020 µs | 41 µs | 98 % | 1,530 µs | 496 µs | 234 µs |
| l1000-bp2 | 475 µs | 1,017 µs | 42 µs | 98 % | 1,527 µs | 476 µs | 222 µs |

## 3a. `sys.ash` over the window `[measured]`

`ash_summ.py` over `window.json`'s `ash` block: a sample is one task's
state at a 100 ms instant on its core, so samples run several to an
instant; shares are of samples. The sampler cannot show a wait shorter
than its interval except by its frequency, nor which statement waited
(`docs/spec/sys-views.md` §6.7).

| cell | samples | instants a core | dropped / busy | CPU | Application | other classes | largest waits (share of samples) |
|---|---|---|---|---|---|---|---|
| l100-a1 | 7890 | 280 | 0 / 0 | 69.2 % | 22.3 % | 8.5 % | `app.lock_wait` 22.3 %, `commit.wal_flush` 8.4 %, `sysio.checkpoint` 0.1 % |
| l100-bp1 | 7845 | 280 | 0 / 0 | 69.9 % | 22.2 % | 7.9 % | `app.lock_wait` 22.2 %, `commit.wal_flush` 7.8 %, `sysio.checkpoint` 0.1 % |
| l100-a2 | 7857 | 280 | 0 / 0 | 69.9 % | 21.8 % | 8.3 % | `app.lock_wait` 21.8 %, `commit.wal_flush` 8.2 %, `sysio.checkpoint` 0.1 % |
| l100-bp2 | 7951 | 280 | 0 / 0 | 69.5 % | 22.8 % | 7.7 % | `app.lock_wait` 22.8 %, `commit.wal_flush` 7.7 %, `sysio.checkpoint` 0.1 % |
| l1000-a1 | 7992 | 280 | 0 / 0 | 42.6 % | 7.8 % | 49.6 % | `commit.wal_flush` 49.2 %, `app.lock_wait` 7.8 %, `sysio.wal_write` 0.4 % |
| l1000-bp1 | 7962 | 280 | 0 / 0 | 43.9 % | 7.2 % | 48.9 % | `commit.wal_flush` 48.6 %, `app.lock_wait` 7.2 %, `sysio.wal_write` 0.3 % |
| l1000-a2 | 7957 | 280 | 0 / 0 | 42.7 % | 7.2 % | 50.1 % | `commit.wal_flush` 49.6 %, `app.lock_wait` 7.2 %, `sysio.wal_write` 0.3 % |
| l1000-bp2 | 7951 | 280 | 0 / 0 | 41.6 % | 7.6 % | 50.8 % | `commit.wal_flush` 50.4 %, `app.lock_wait` 7.6 %, `sysio.wal_write` 0.2 % |

## 4. The hypotheses, at `DEV-FIXED`

A's interval is given both ways, since the order's Q1 is open: (a) the
two A cells here, (b) with S0's four at the level. No verdict differs
between them.

| id | `L100` | `L1000` | verdict |
|---|---|---|---|
| H3 | `l100-bp2` had 8 seconds with a mean log write over 10 µs (10.6 to 58.4 µs), the other three cells none. **7 of them came before the pool had taken any body** (`h3_seconds.py`: taken 0), so they are not seconds whose tail is a taken body; one (+23.0 s, 38.3 µs, a roll in it, 6 taken by then) may be, and which file was the tail is not recorded (`s5side.py`'s file list read empty on this device) | 0 such seconds in any cell | **`L100` not decided; `L1000` holds** |
| H4 | B' 16.71 and 16.56 KiB a transaction against A's (a) [19.33, 19.41], (b) [19.26, 19.62] | B' 14.85 and 14.50 against (a) [16.20, 17.12], (b) the same | **holds at each level** |
| H5 | B' 344 and 350 µs against (a) [355, 355], (b) [354, 355] | B' 333 and 334 against (a) [342, 346], (b) [342, 350] | **holds at each level** |
| H6 | roll seconds against the others (§1): A 167/165 and 167/167 µs, B' 167/167 and 165/162 µs | A 1,499/1,493 and 1,499/1,492, B' 1,496/1,491 and 1,494/1,488; S0's four A cells 1,496 to 1,499 against 1,485 to 1,489 | **refuted at both levels read** (the clause is "at every level"; `L0` is not read) |
| H7 | after the pool's first body: pooled / taken / built 12 / 9 / 7 (44 % built) and 9 / 8 / 4 (33 %) | 4 / 8 / 5 (38 %) and 11 / 9 / 8 (47 %) | **not decided** (bar: under 10 %) |
| H8 | not run (the order's §4 cut) | not run | **not executed** |

- **H4**: B' built 9 fewer bodies than A at `L100` (576 MiB) against 490
  to 655 MiB fewer device bytes, cell against cell; 7 to 9 fewer at
  `L1000` (448 to 576 MiB) against 264 to 543 MiB. That the bytes saved are
  the built bodies' is `[design]`: the device also holds the data file.
- **H5**: that the CPU saved is the zeroing's is `[design]`, not measured.
- **H6**: at `L1000` a roll second reads 5 to 12 µs a commit above the
  other seconds in all 8 cells, both arms alike (0.4 to 0.8 %). The test
  is weak: 21 to 23 of 27 seconds hold a roll, so "the other seconds" are
  4 to 6. A roll whose body was built ahead pays the build in an earlier
  second, which this split cannot see; and B''s roll seconds mix taken and
  built bodies (33 to 47 % built).
- **H7**: the window starts at the pool's first body, later than "after
  the first checkpoints" as H7 is written - the conservative side. In two
  cells bodies entered the pool faster than rolls took them (pooled 12
  against 9 taken, 11 against 9) and rolls still built, so the built share
  is not a shortfall of retirement alone; why rolls built is not read.
  R7 is met: since WAL-AB-002-S2 the pool's counts are the instance's one
  device's, read whole on whatever core answers.
- **H3**: the 7 pre-take seconds fall at +1 to +9 s of the one cell that
  started after the gate's 300 s idle (load 0.33), a confound of the cell
  order. Until its first take B' runs A's code path for the log write
  `[assumed]`.

The rate is reported, no bar (WAL-AB-002 Q6): at `L100` B' 8,769 and
9,026 against A's 8,760 and 8,763; at `L1000` 9,154 and 9,157 against
8,962 and 9,005. No transaction reached 262 ms at either level; the
slowest was 37.23 ms at `L100` and 31.61 ms at `L1000`.

## 5. What it says about the engine

- **At `L100` and `L1000` on `DEV-FIXED`, at 4 cores, a roll costs a
  commit about the same with the pool or without it**: the pool has no
  roll cost there to take away.
- **What the pool buys there is bytes and CPU**: at `L100` 13.6 and 14.3 %
  of the device's bytes a transaction and 1.4 and 3.1 % of the server's
  CPU an operation; at `L1000` 8.3 and 10.5 %, and 2.3 and 2.6 %.
- **A third to a half of the rolls still built a body** while the pool
  held bodies; a cell whose window opens later would read whether that
  settles.

## 6. What this file cannot say

- `L0` (Q3), `wc`, 1, 2 and 8 cores (H8 included), a second round.
- Whether H3's +23.0 s second was a taken body's: a reader of the wal
  directory on the device is needed (`s5side.py` reads none there).
- Where the 7 slow log-write seconds before any take in `l100-bp2` come
  from: the cell order (after a 300 s idle) is a confound, and A's cells,
  here and in S0, show none.
- Anything on the host's NVMe: this is `DEV-FIXED` only.
