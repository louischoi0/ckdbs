# WAL-AB-001-S4: with the pool on, the log's own write takes 17 to 141 µs where it took 1 µs and the reactors spin it out at 0.90 to 0.99 µs of CPU a µs, the rate is not readable inside an A/A spread of 31 % and 97 %, H4 is refuted by the spans, H5 is not read and H7 fails one clause by 116 µs

[benchmark] Measured 2026-12-03, 17:48 to 18:08 (KST), on `wal-ab-001-s2-wip` for
`instructions/v3.6.0/workorder-wal-ab-001-recycled-segment-body.md` S4,
version `v3.6.4-34-gc93ee5bab` (B) against `v3.6.4-17-g1c4edbfe8` (A).
One pass, 16 cells, one round, every cell run once and every cell its own
last run (`ash_interval_ms = 100`). **The pass is weaker than the order asks
in four ways, each stated where it bites**: one round (a B cell has no B/B
spread and an A/A pair is one pair, a floor on the spread); the pool's
counters were not read in four of the six B cells (the sampler's session was
not on core 0); `strict` and `relaxed` have one A each; and the device moved
under the pass (the lone syncer's probe reads 59,645 syncs in 6 s before the
first group and 32,178 to 43,024 before the others).

## What the pass says

**1. The pool does not move the commit's two spans out of their A/A interval
at 4 and 8 cores, and the order's H4 is refuted on that reading**:
`w3_sync_wait` + `w4_sync` a commit is 5,433 µs at 4 cores against A's 4,582
and 6,848 µs, and 15,608 µs at 8 cores against 9,105 and 22,295 µs. The A/A
intervals are 49 % and 145 % of their lower ends wide, so the reading is "this
run cannot see a difference", and it is also "no difference was seen". Log
syncs of 262 ms and over are 4 in `c4-b` and 7 in `c8-b` where A has 9, 9, 9
and 8, and 0 in `c2-b` (A: 9, 9) and 1 in `c4s-b` (A: 6): none left at 2
cores, fewer at 4 cores and in `strict`, about as many at 8.

**2. With the pool on, the server spends 26 to 1,482 µs of CPU an operation
waiting for its own log write, and that covers the whole of its extra CPU.**
Server CPU an operation is 610 µs (`c4-b`), 1,868 µs (`c8-b`) and 966 µs
(`c4s-b`) against A's 340 to 359, 572 to 589 and 370 µs, and 285 µs
(`c2-b`) against 260 to 265 µs. The excess over A is 0.90 to 0.99 µs of
thread CPU for each µs the reactors spend in `WaitOutFlushInFlight` in all
four cells (KG-511's spin; every term a delta over the same two samples of
the window, a commit), and the extra CPU is in the reactor threads and in no other
(the WAL writer thread is 1 to 4 µs an operation in every `group` and `strict` cell). The wait-out
is long because the log's own write (`flush_write`, the `pwrite` of the
staged bytes) is slow in B: 17.0, 75.1, 140.8 and 97.7 µs on the mean at 2,
4, 8 cores and 4 cores `strict`, against 0.7 to 1.4 µs in every A cell and 0.7 µs in
`c1-b`. **The slow writes come in runs of seconds, 52 of the 108 seconds of
the four B cells, none of the 240 seconds with a log write in the nine A cells, and a run starts in the second of a roll or the next.** Why a write
into the log is slow in B is not determined by what was kept (below).

**3. The rate cannot be read.** A/A intervals are 4.3 %, 0.5 %, 31.1 % and
97.0 % of the lower rate at 1, 2, 4 and 8 cores; `c4-b` (3,161 tps) is 9.5 %
under A2 and 332 tps under the interval, `c8-b` (1,411 tps) is the same as
A2 (1,416 tps), `c2-b` is 12 % over a 0.5 % interval, `c1-b` is 17 tps over
a 110 tps one. The device's mean cache flush orders the cells inside most
groups (a table below).

**4. The pool's counters are readable only from a session on core 0**
(`src/server/command_dispatcher.cpp`, in the branch that prints
`wal_first_segment`, `wal_segments_removed`), and the sampler's session was
on core 0 in `c1-b` and `c4r-b` only. **H5 is therefore not read at 2, 4 and
8 cores**, and H4's first clause cannot be tested against a taken body.

## Stamp

| item | value |
|---|---|
| Executed | 2026-12-03 08:48:54 to 09:07:51 UTC (17:48:54 to 18:07:51 KST), 1,137 s of the 1,380 s the pass was allowed (`progress`); none of the 16 cells cut |
| Lock | `mlock measure`; asked 08:48:54 UTC (`lock-asked.txt`), the pass began 08:48:54 UTC (`progress`): waited 0 s at the clock's one-second resolution |
| Worktree / branch | `wal-ab-001-s2-wip` (`/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip`) |
| B | `c93ee5bab`, `git describe --tags` = `v3.6.4-34-gc93ee5bab`; `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_WAL_SEGMENT_POOL=ON` (`build-pool/CMakeCache.txt`: `-O3 -DNDEBUG`, no frame pointers); segment format 3 (S2: a SipHash tag per record) and the body pool of S3 |
| A | `1c4edbfe8` (`v3.6.4-17-g1c4edbfe8`), the order's opening commit; `Release`, `-O3 -DNDEBUG`, built from a detached worktree (`~/bench-runs/wal-ab-001/srcA`); segment format 2 and no pool code |
| **Confound** | **B differs from A by 17 commits, so by more than the pool**: S2's format 3 (and the identity and the open's scrub marker that ship with it) is in B and not in A. S2's H3 read the tag at no per-statement CPU outside its floor at `relaxed` (`bench/v3.6.4/results-wal-ab-001-s2-h3-v3.6.4-27-gcc122ae7e.md`); `c1-b` and `c4r-b` below carry format 3 with the pool off or idle and their CPU an operation is A's, which is what separates the format from the pool where it matters (finding 2) |
| Binary provenance | measured copies in `~/bench-runs/wal-ab-001/s4/bin-a/` and `bin-b/` (on disk, xfs), every server started from a copy. A `kds_server` sha256 `59297125261455a1d0a8b1f501694bf4de7cb03a59475c9afdcb804bc0a90199` (source mtime 2026-12-03 01:53:01 EST, after commit `1c4edbfe8` of 2026-12-03 11:58 +0900); B `kds_server` sha256 `8295aab12fd1810e2aa17768bdd135b7b8cf5859e2b50c3bb43a0379bfc5a104` (source `build-pool/kds_server`, same hash today, mtime 03:32:07 EST); eqbench sha256 `cda601dd8c6d539d150cea23bcca07df1a090af8bb196c60c6f058c24a6b6e7e` in both (GF's copy). **B's binary is 5 min 59 s older than commit `c93ee5bab` (03:38:06 EST)**: it was built from the stage's working tree before the commit was made. No file under `src/`, `include/`, `CMakeLists.txt` or `tools/` differs between `c93ee5bab` and the worktree's present HEAD `62f5abed8` (`git diff --stat` is empty), and the tree at the time of the build was not hashed, so that the binary is `c93ee5bab`'s code is read from the stage's record and not proved here. Hashes: `archive/.../binaries-sha256.txt`; each cell's own `binaries.txt` carries the hash it ran |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`, each cell's `device.txt`), on `nvme0n1` (Sandisk Optimus 5100 500GB, `/sys/block/nvme0n1/device/model`); data file, log and the pool in one fresh directory a cell under `~/bench-runs/wal-ab-001/s4/run/<cell>/data`. Not tmpfs |
| Host | Intel Core Ultra 7 270K Plus, 24 logical CPUs (P cores 0-7, E cores 8-23), Linux 7.3.6, governor `performance`. The server on CPUs `0..cores-1`, the harness and every reader on 16-23 (`archive/ge/cell.sh`, unmodified) |
| Server config | `cores` 1, 2, 4, 8 (`group`); 4 (`strict`); 4 (`relaxed`); `buffer_pool_frames = 262144`, `ash_interval_ms = 100`, `log_level = warn`; a fresh server and fresh directory a cell (each cell's `kds.conf`) |
| Cell | eqbench scenario 5, `--seed 1`, 8 warehouses, 32 terminals, 50 alone operations a kind, 10 s warm-up, 30 s mix (`bench/v3.6.2/archive/ge/cell.sh`, the command line in `launchers/s4_run.sh`: `cell.sh <run> <tag> <bin> <cores> 32 8 <durability> 30`). A table is the mix's timed window, deltas between its first and last 1 Hz sample inside it (27 s of samples, 28 samples; 27 and 26 in `c4r-a` and `c4r-b`). The harness's figures (rate, latency, server CPU an operation, the operation count) are the whole 30 s mix's; a window delta is never divided by the mix's operation count (corrected in review: the wait-out and thread tables had been). Row count: **not swept** (bench rule 9's 200, 1K and 10K were not run: the cell is GE's fixed scenario of 8 warehouses and this pass varies cores and durability) |
| Samples | 1 Hz `sys.commit_wait_spans`, the span histogram, `sys.meta`'s `wal_`, `cwf_`, `contention_`, `sched_`, `load_c` fields, and every server thread's schedstat (`gesample.py`); the block device's row of `/proc/diskstats` (`devsample.py`); a 1 Hz count of `*.body` files in the cell's `wal_dir` (its maximum kept) |
| Code state | no source changed in this stage; the suite was not executed (no build input changed in the measurement; the stage's own suite is S3's record) |
| Cut by `plan.md` before the first cell | a second round (a B cell has no B/B spread; an A/A pair is one pair a core count); the second A of `strict` and of `relaxed`; a `perf` cell. The probe waited 75 s once at most (it did, once, before the 4-core group) |
| PostgreSQL floor | not measured for this shape (an A/B between two KDS binaries has no twin) |

The pass's rules were written before any cell ran
(`archive/.../launchers/plan.md`); each hypothesis below is read by them and
by nothing seen after.

## The device, per group

The lone syncer's probe (`s1_probe.sh`, GE-S2's `syncbench`, 6 s) before each
group; the 4-core group's first probe read under the 33,000 threshold and the
launcher waited 75 s and probed again.

| before | at (UTC) | syncs in 6 s | of 8.2 ms and over | the device's cache flush, mean | the device's write, mean |
|---|---|---|---|---|---|
| c1 | 08:49:00 | 59,645 syncs | 121 syncs | 95 µs | 98 µs |
| c2 | 08:51:59 | 36,391 syncs | 156 syncs | 157 µs | 11,431 µs |
| c4 (first) | 08:55:07 | 32,178 syncs | 158 syncs | 179 µs | 13,387 µs |
| c4 (second) | 08:56:30 | 43,024 syncs | 193 syncs | 133 µs | 7,305 µs |
| c8 | 08:59:28 | 37,322 syncs | 175 syncs | 154 µs | 11,650 µs |
| c4s | 09:03:18 | 34,976 syncs | 241 syncs | 165 µs | 27,534 µs |
| c4r | 09:05:36 | 33,674 syncs | 246 syncs | 177 µs | 12,760 µs |

**The device was not one device across the pass.** The first group's probe is
59,645 syncs in 6 s at a 95 µs cache flush; every later one is 32,178 to
43,024 syncs at 133 to 179 µs. Inside a group the probe is taken once, before
the first cell, so the second A of a group ran on whatever the two cells before
it left. What each cell's device did (`devsample.py`, the window):

| cell | device writes | bytes the device wrote | a device write, mean | cache flushes | a cache flush, mean | the device flushing | the device with I/O in flight |
|---|---|---|---|---|---|---|---|
| c1-a1 | 930 writes/s | 52.22 MiB/s | 34,068 µs | 201 flushes/s | 1,184 µs | 23.8 % of the time | 59.5 % of the time |
| c1-b | 966 writes/s | 51.00 MiB/s | 23,603 µs | 220 flushes/s | 1,147 µs | 25.3 % of the time | 58.5 % of the time |
| c1-a2 | 898 writes/s | 49.65 MiB/s | 25,417 µs | 205 flushes/s | 1,151 µs | 23.6 % of the time | 57.7 % of the time |
| c2-a1 | 2,657 writes/s | 63.58 MiB/s | 13,493 µs | 784 flushes/s | 593 µs | 46.5 % of the time | 70.7 % of the time |
| c2-b | 3,091 writes/s | 44.08 MiB/s | 6,694 µs | 1,058 flushes/s | 536 µs | 56.8 % of the time | 65.8 % of the time |
| c2-a2 | 2,480 writes/s | 61.29 MiB/s | 13,704 µs | 718 flushes/s | 642 µs | 46.1 % of the time | 68.7 % of the time |
| c4-a1 | 5,302 writes/s | 91.62 MiB/s | 6,202 µs | 1,910 flushes/s | 346 µs | 66.1 % of the time | 89.7 % of the time |
| c4-b | 4,244 writes/s | 51.95 MiB/s | 7,191 µs | 1,518 flushes/s | 502 µs | 76.2 % of the time | 94.7 % of the time |
| c4-a2 | 3,784 writes/s | 71.86 MiB/s | 12,232 µs | 1,288 flushes/s | 511 µs | 65.9 % of the time | 92.3 % of the time |
| c8-a1 | 3,410 writes/s | 62.81 MiB/s | 10,512 µs | 1,174 flushes/s | 583 µs | 68.5 % of the time | 95.6 % of the time |
| c8-b | 1,713 writes/s | 33.46 MiB/s | 27,374 µs | 386 flushes/s | 1,904 µs | 73.5 % of the time | 98.7 % of the time |
| c8-a2 | 1,509 writes/s | 36.93 MiB/s | 43,102 µs | 293 flushes/s | 2,172 µs | 63.7 % of the time | 98.3 % of the time |
| c4s-a | 2,571 writes/s | 45.90 MiB/s | 13,249 µs | 836 flushes/s | 799 µs | 66.8 % of the time | 94.3 % of the time |
| c4s-b | 2,047 writes/s | 25.62 MiB/s | 15,147 µs | 606 flushes/s | 1,348 µs | 81.7 % of the time | 96.2 % of the time |
| c4r-a | 723 writes/s | 74.21 MiB/s | 95,890 µs | 45 flushes/s | 4,248 µs | 19.2 % of the time | 96.7 % of the time |
| c4r-b | 282 writes/s | 44.51 MiB/s | 243,393 µs | 16 flushes/s | 7,407 µs | 12.0 % of the time | 98.0 % of the time |

Inside each group the rate is in the reverse order of the device's mean cache
flush in `c1`, `c4s`, `c4r` and between `c4-a1` and `c4-a2` and between
`c8-a1` and `c8-a2` (346 to 511 µs a flush, 4,580 to 3,493 tps; 583 to 2,172
µs, 2,788 to 1,416 tps), and the two places where B is the lowest of its
group while its flush is not the longest are `c4-b` (502 µs against A2's 511,
3,161 against 3,493 tps) and `c8-b` (1,904 µs against 2,172, 1,411 against
1,416 tps). **A/A at 4 and 8 cores moves with the device's flush mean (one pair
each, an association and not an isolated cause), and a cell's rate is read
against its flush time as well as against its arm.**

Host load, per cell (`host.txt`: `/proc/loadavg` and the pattern
`cc1plus|cmake --build|ctest|kds_tests`). The one process that matches is the
shell that launched the pass (pid 2464606, a `bash -c` whose command line the
pattern finds; the line is cut at 120 characters in the file, so the matched
word is not shown), the same one in every cell, and no compiler, `cmake` or
test process was listed. The load average carries the cell's own server and
harness (about 2 to 4 runnable). 
| cell | began (UTC) | load average at the start (1, 5, 15 min) | at the end | process matching `cc1plus`, `cmake --build`, `ctest`, `kds_tests` |
|---|---|---|---|---|
| c1-a1 | 08:49:00 | 2.64, 4.43, 4.12 | 2.24, 3.97, 3.98 | one: the launching shell, pid 2464606, at the start and the end |
| c1-b | 08:50:00 | 2.24, 3.97, 3.98 | 2.67, 3.80, 3.91 | one: the launching shell, pid 2464606, at the start and the end |
| c1-a2 | 08:50:54 | 2.67, 3.80, 3.91 | 2.47, 3.50, 3.80 | one: the launching shell, pid 2464606, at the start and the end |
| c2-a1 | 08:51:59 | 2.35, 3.46, 3.79 | 2.00, 3.14, 3.65 | one: the launching shell, pid 2464606, at the start and the end |
| c2-b | 08:53:00 | 2.00, 3.14, 3.65 | 3.20, 3.28, 3.67 | one: the launching shell, pid 2464606, at the start and the end |
| c2-a2 | 08:53:59 | 3.20, 3.28, 3.67 | 3.18, 3.21, 3.62 | one: the launching shell, pid 2464606, at the start and the end |
| c4-a1 | 08:56:30 | 0.91, 2.46, 3.31 | 2.00, 2.47, 3.26 | one: the launching shell, pid 2464606, at the start and the end |
| c4-b | 08:57:25 | 2.00, 2.47, 3.26 | 2.83, 2.57, 3.25 | one: the launching shell, pid 2464606, at the start and the end |
| c4-a2 | 08:58:21 | 2.60, 2.53, 3.23 | 2.22, 2.43, 3.15 | one: the launching shell, pid 2464606, at the start and the end |
| c8-a1 | 08:59:28 | 2.03, 2.38, 3.13 | 2.71, 2.49, 3.12 | one: the launching shell, pid 2464606, at the start and the end |
| c8-b | 09:00:33 | 2.71, 2.49, 3.12 | 4.30, 2.90, 3.20 | one: the launching shell, pid 2464606, at the start and the end |
| c8-a2 | 09:01:51 | 4.30, 2.90, 3.20 | 3.12, 2.89, 3.17 | one: the launching shell, pid 2464606, at the start and the end |
| c4s-a | 09:03:18 | 3.09, 2.89, 3.17 | 2.12, 2.59, 3.04 | one: the launching shell, pid 2464606, at the start and the end |
| c4s-b | 09:04:28 | 2.12, 2.59, 3.04 | 2.69, 2.65, 3.03 | one: the launching shell, pid 2464606, at the start and the end |
| c4r-a | 09:05:36 | 2.43, 2.59, 3.00 | 3.83, 2.97, 3.11 | one: the launching shell, pid 2464606, at the start and the end |
| c4r-b | 09:06:39 | 3.83, 2.97, 3.11 | 4.48, 3.34, 3.23 | one: the launching shell, pid 2464606, at the start and the end |

## Rate and latency

Every cell, ordered by group, the arm's A cells around B. A rate is `tps`;
latencies are the mix's per-operation latency (the eqbench transaction
mixes), `p0` the fastest, `max` the slowest of the cell. Server CPU is the
harness's reading of the whole process over the mix.

| cell | arm | cores, durability | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | operations | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | A | 1, `group` | 2,558 tps | 0.46 ms | 6.59 ms | 7.66 ms | 21.63 ms | 48.85 ms | 1382.82 ms | 211 µs | 76,786 operations | 0 failed | 5 of 5 checks |
| c1-b | B | 1, `group` | 2,685 tps | 0.18 ms | 6.64 ms | 7.77 ms | 21.21 ms | 37.73 ms | 624.66 ms | 211 µs | 80,560 operations | 0 failed | 5 of 5 checks |
| c1-a2 | A | 1, `group` | 2,668 tps | 0.57 ms | 6.61 ms | 7.69 ms | 20.93 ms | 36.07 ms | 571.00 ms | 209 µs | 80,106 operations | 0 failed | 5 of 5 checks |
| c2-a1 | A | 2, `group` | 3,177 tps | 0.14 ms | 2.64 ms | 5.18 ms | 23.80 ms | 54.26 ms | 576.62 ms | 265 µs | 95,344 operations | 0 failed | 5 of 5 checks |
| c2-b | B | 2, `group` | 3,562 tps | 0.11 ms | 2.67 ms | 5.20 ms | 24.27 ms | 47.24 ms | 608.93 ms | 285 µs | 107,951 operations | 0 failed | 5 of 5 checks |
| c2-a2 | A | 2, `group` | 3,193 tps | 0.10 ms | 2.67 ms | 4.85 ms | 24.02 ms | 41.72 ms | 713.97 ms | 260 µs | 95,794 operations | 0 failed | 5 of 5 checks |
| c4-a1 | A | 4, `group` | 4,580 tps | 0.11 ms | 1.64 ms | 3.58 ms | 16.23 ms | 33.66 ms | 415.22 ms | 340 µs | 137,429 operations | 0 failed | 5 of 5 checks |
| c4-b | B | 4, `group` | 3,161 tps | 0.11 ms | 1.88 ms | 4.86 ms | 23.45 ms | 68.76 ms | 950.29 ms | 610 µs | 94,887 operations | 0 failed | 5 of 5 checks |
| c4-a2 | A | 4, `group` | 3,493 tps | 0.09 ms | 1.69 ms | 3.81 ms | 20.00 ms | 53.42 ms | 690.31 ms | 359 µs | 104,824 operations | 0 failed | 5 of 5 checks |
| c8-a1 | A | 8, `group` | 2,788 tps | 0.09 ms | 1.71 ms | 4.35 ms | 23.34 ms | 87.21 ms | 1366.44 ms | 589 µs | 83,820 operations | 0 failed | 5 of 5 checks |
| c8-b | B | 8, `group` | 1,411 tps | 0.09 ms | 7.49 ms | 12.34 ms | 60.52 ms | 175.20 ms | 1447.78 ms | 1,868 µs | 42,344 operations | 0 failed | 5 of 5 checks |
| c8-a2 | A | 8, `group` | 1,416 tps | 0.10 ms | 3.61 ms | 14.46 ms | 46.97 ms | 169.34 ms | 1733.26 ms | 572 µs | 42,492 operations | 0 failed | 5 of 5 checks |
| c4s-a | A | 4, `strict` | 1,934 tps | 0.08 ms | 2.60 ms | 7.16 ms | 32.69 ms | 143.57 ms | 2053.96 ms | 370 µs | 60,451 operations | 0 failed | 5 of 5 checks |
| c4s-b | B | 4, `strict` | 1,555 tps | 0.08 ms | 3.93 ms | 15.17 ms | 47.06 ms | 220.75 ms | 1218.16 ms | 966 µs | 46,659 operations | 0 failed | 5 of 5 checks |
| c4r-a | A | 4, `relaxed` | 5,079 tps | 0.08 ms | 1.11 ms | 2.56 ms | 9.04 ms | 13.79 ms | 2342.44 ms | 371 µs | 155,806 operations | 0 failed | 5 of 5 checks |
| c4r-b | B | 4, `relaxed` | 4,159 tps | 0.08 ms | 1.15 ms | 2.74 ms | 8.58 ms | 13.26 ms | 2150.50 ms | 345 µs | 131,013 operations | 0 failed | 5 of 5 checks |

Each B rate beside the A/A interval of its group (the spread this pass
measured, from two runs; `strict` and `relaxed` have one A each and therefore
no interval; **R11: no claim is made inside an interval**):

| group | A1 | A2 | A/A interval (low to high) | width, of the lower | B | B against the interval | B against A1, A2 |
|---|---|---|---|---|---|---|---|
| c1 (1 core, `group`) | 2,558 tps | 2,668 tps | 2,558 to 2,668 tps | 4.3 % | 2,685 tps | above by 15.2 % of the interval width | +5.0 %, +0.6 % |
| c2 (2 cores, `group`) | 3,177 tps | 3,193 tps | 3,177 to 3,193 tps | 0.5 % | 3,562 tps | above by 2347.4 % of the interval width | +12.1 %, +11.6 % |
| c4 (4 cores, `group`) | 4,580 tps | 3,493 tps | 3,493 to 4,580 tps | 31.1 % | 3,161 tps | below by 30.5 % of the interval width | -31.0 %, -9.5 % |
| c8 (8 cores, `group`) | 2,788 tps | 1,416 tps | 1,416 to 2,788 tps | 97.0 % | 1,411 tps | below by 0.4 % of the interval width | -49.4 %, -0.4 % |
| c4s (4 cores, `strict`) | 1,934 tps | no A2 (cut by the plan) | no interval | - | 1,555 tps | not readable against an interval | -19.6 % against the one A |
| c4r (4 cores, `relaxed`) | 5,079 tps | no A2 (cut by the plan) | no interval | - | 4,159 tps | not readable against an interval | -18.1 % against the one A |

At 1 core B is above both A runs by 0.6 to 5.0 %, inside any reading of the
noise this rig has; `c2-b` is 11.6 to 12.1 % over two A runs that agree to
0.5 %, which one pair of runs cannot make a spread (the 4-core pair differs by
31 %); `c4-b` is 9.5 % under A2 and 31 % under A1; `c8-b` equals A2 (-0.4 %)
and is 49 % under A1. **No B rate is read as a gain or a loss here.** In
`strict` and `relaxed` B is 19.6 % and 18.1 % under the one A, with no floor
to read it against; in `relaxed` the pool took nothing (below), so the pool
is not the cause there, and format 3, the device (B's cache flush is 7,407 µs
against A's 4,248 µs) or the noise are the candidates, unseparated.

**The tail is not shorter.** `max` is 609 ms at 2 cores, 950 ms at 4, 1,448 ms
at 8 and 1,218 ms at 4 cores `strict` in B; the A cells' are 415 to 714 ms
at 2 and 4 cores, 1,366 and 1,733 ms at 8, 2,054 ms in `strict`. The order's
one-line purpose names "the second-long transaction gone at two cores and
above": `c8-b` (1,448 ms) and `c4s-b` (1,218 ms) have one, and so do A's cells at 8
cores (1,366 and 1,733 ms) and in `strict` (2,054 ms). `p99` is above both A's in `c4-b`
(68.76 ms against 33.66 and 53.42) and `c4s-b` (220.75 ms against 143.57),
inside the A pair at 2 cores and 3 % over the higher A at 8 cores
(175.20 ms against 87.21 and 169.34).

## Where a commit waits

The commit's span decomposition (`sys.commit_wait_spans`), per parked
commit: `w3_sync_wait` (parked behind a sync in flight) and `w4_sync` (the
sync that releases it) are the durability waits; `w1_drain`, `w2_flush` and
`w5_resume` are the rest of the commit's own path. `relaxed` parks no commit.

| cell | commits | `w3_sync_wait` + `w4_sync` a commit | `w1_drain` + `w2_flush` + `w5_resume` a commit |
|---|---|---|---|
| c1-a1 | 70,445 commits | 8,981 µs (`w3` 3,967 µs, `w4` 5,014 µs) | 102 µs |
| c1-b | 69,707 commits | 8,862 µs (`w3` 3,963 µs, `w4` 4,899 µs) | 99 µs |
| c1-a2 | 69,972 commits | 8,979 µs (`w3` 4,056 µs, `w4` 4,923 µs) | 104 µs |
| c2-a1 | 85,673 commits | 6,004 µs (`w3` 3,340 µs, `w4` 2,664 µs) | 367 µs |
| c2-b | 96,672 commits | 4,061 µs (`w3` 2,780 µs, `w4` 1,281 µs) | 474 µs |
| c2-a2 | 83,456 commits | 6,350 µs (`w3` 3,992 µs, `w4` 2,358 µs) | 564 µs |
| c4-a1 | 111,938 commits | 4,582 µs (`w3` 3,143 µs, `w4` 1,439 µs) | 66 µs |
| c4-b | 75,365 commits | 5,433 µs (`w3` 3,838 µs, `w4` 1,596 µs) | 235 µs |
| c4-a2 | 88,086 commits | 6,848 µs (`w3` 4,726 µs, `w4` 2,123 µs) | 80 µs |
| c8-a1 | 71,995 commits | 9,105 µs (`w3` 5,658 µs, `w4` 3,447 µs) | 57 µs |
| c8-b | 37,292 commits | 15,608 µs (`w3` 8,009 µs, `w4` 7,600 µs) | 561 µs |
| c8-a2 | 34,894 commits | 22,295 µs (`w3` 9,788 µs, `w4` 12,507 µs) | 82 µs |
| c4s-a | 51,076 commits | 7,899 µs (`w3` 4,808 µs, `w4` 3,090 µs) | 75 µs |
| c4s-b | 37,024 commits | 7,966 µs (`w3` 6,081 µs, `w4` 1,885 µs) | 381 µs |
| c4r-a | 0 parked commits (`relaxed` parks none) | - | - |
| c4r-b | 0 parked commits (`relaxed` parks none) | - | - |

| group | A1, the two spans a commit | A2 | interval | B | B against the interval |
|---|---|---|---|---|---|
| c1 (1 core, `group`) | 8,981 µs | 8,979 µs | 8,979 to 8,981 µs | 8,862 µs | below |
| c2 (2 cores, `group`) | 6,004 µs | 6,350 µs | 6,004 to 6,350 µs | 4,061 µs | below |
| c4 (4 cores, `group`) | 4,582 µs | 6,848 µs | 4,582 to 6,848 µs | 5,433 µs | inside |
| c8 (8 cores, `group`) | 9,105 µs | 22,295 µs | 9,105 to 22,295 µs | 15,608 µs | inside |
| c4s (4 cores, `strict`) | 7,899 µs | no A2 | none | 7,966 µs | not readable (+0.9 % against the one A) |

At 2 cores B's two spans are 32 % under the lower A. At 4 and 8 cores they
are inside the A pair, which is 49 % and 145 % wide. **What B adds is in the
other three spans at 4 and 8 cores and in `strict`**: `w1_drain` + `w2_flush`
+ `w5_resume` a commit is 235 µs (4 cores), 561 µs (8) and 381 µs (`strict`)
against 57 to 82 µs in A and 75 µs in `strict`; at 2 cores B's 474 µs lies
between A's 367 and 564 µs. That is the slow log write and the part of the
wait-out that falls inside a commit's own flush (`w2_flush`, the commit's
flush: its write and any wait-out inside it, 146 µs on the mean in `c4-b`
against 1.2 and 1.3 µs in A, 437 µs in `c8-b` against 1.1 and 0.8 µs). **It
is not the whole wait-out**: the three spans summed over every commit of the
window are 17.73 s (`c4-b`), 20.91 s (`c8-b`) and 14.12 s (`c4s-b`) against
25.55, 56.45 and 27.08 s of wait-out, so at most 69, 37 and 52 % of the
wait-out is inside a commit's own path and the rest is on flushes no commit
span times (which ones was not examined).

### Log syncs by length

Syncs of the log through the instance's gate (`device_sync`), the window:

| cell | log syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | of those, begun beside a data-file sync | a log sync, mean (device time) |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 5,045 syncs | 74 syncs | 4,509 syncs | 391 syncs | 65 syncs | 6 syncs | 1 of 6 syncs | 5,292 µs |
| c1-b | 5,323 syncs | 407 syncs | 4,468 syncs | 343 syncs | 98 syncs | 7 syncs | 2 of 7 syncs | 5,018 µs |
| c1-a2 | 5,028 syncs | 115 syncs | 4,476 syncs | 354 syncs | 76 syncs | 7 syncs | 1 of 7 syncs | 5,253 µs |
| c2-a1 | 21,069 syncs | 12,177 syncs | 8,255 syncs | 511 syncs | 117 syncs | 9 syncs | 0 of 9 syncs | 1,237 µs |
| c2-b | 28,282 syncs | 18,934 syncs | 8,584 syncs | 676 syncs | 88 syncs | 0 syncs | 0 of 0 syncs | 913 µs |
| c2-a2 | 18,986 syncs | 10,912 syncs | 7,428 syncs | 517 syncs | 120 syncs | 9 syncs | 1 of 9 syncs | 1,364 µs |
| c4-a1 | 50,315 syncs | 48,049 syncs | 1,308 syncs | 875 syncs | 74 syncs | 9 syncs | 1 of 9 syncs | 514 µs |
| c4-b | 41,467 syncs | 38,750 syncs | 1,690 syncs | 900 syncs | 123 syncs | 4 syncs | 3 of 4 syncs | 646 µs |
| c4-a2 | 34,321 syncs | 32,054 syncs | 1,393 syncs | 765 syncs | 100 syncs | 9 syncs | 2 of 9 syncs | 763 µs |
| c8-a1 | 29,515 syncs | 27,559 syncs | 1,045 syncs | 773 syncs | 129 syncs | 9 syncs | 1 of 9 syncs | 891 µs |
| c8-b | 10,051 syncs | 8,056 syncs | 899 syncs | 932 syncs | 157 syncs | 7 syncs | 4 of 7 syncs | 2,666 µs |
| c8-a2 | 7,427 syncs | 6,120 syncs | 454 syncs | 667 syncs | 178 syncs | 8 syncs | 3 of 8 syncs | 3,601 µs |
| c4s-a | 22,464 syncs | 20,329 syncs | 1,233 syncs | 746 syncs | 150 syncs | 6 syncs | 0 of 6 syncs | 1,165 µs |
| c4s-b | 16,614 syncs | 14,987 syncs | 357 syncs | 1,104 syncs | 165 syncs | 1 syncs | 1 of 1 syncs | 1,585 µs |
| c4r-a | 865 syncs | 523 syncs | 81 syncs | 142 syncs | 92 syncs | 27 syncs | 11 of 27 syncs | 43,259 µs |
| c4r-b | 291 syncs | 54 syncs | 101 syncs | 45 syncs | 62 syncs | 29 syncs | 5 of 29 syncs | 143,490 µs |

`c1-b` (the pool off at 1 core, format 3) has 7 syncs of 262 ms and over where
`c1-a1` and `c1-a2` have 6 and 7: the class is as A's where B builds every
body (1 core). At 2 and 4 cores and in `strict` it falls from 9, 9, 9, 9 and 6 to 0,
4 and 1; at 8 cores it does not (7 against 9 and 8). **Where B still has one,
the sync was mostly begun beside a data-file sync** (3 of 4, 4 of 7, 1 of 1)
where A's were mostly not (1 of 9, 2 of 9, 1 of 9, 3 of 8, 0 of 6): a
reading (inferred) is that the residue of the class in B is the data file's
and what the pool removes is the part a body's build added. It rests on
counts of 1 to 9 a cell, one round, and is not a result.

Per roll (the window; the longest hold is the cell's, since the server's
start, and the instance's roll steps are on every core):

| cell | rolls | hold a roll (mean) | longest hold in the cell so far | create a roll | body wait a roll | body built inline a roll | header a roll | rename a roll | directory sync a roll | bodies hit / waited / inline |
|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 7 rolls | 6,219 µs | 21,316 µs | 2,457 µs | 0 µs | 0 µs | 2,070 µs | 21 µs | 364 µs | 7 / 0 / 0 rolls |
| c1-b | 7 rolls | 6,191 µs | 14,338 µs | 2,245 µs | 0 µs | 0 µs | 217 µs | 21 µs | 2,006 µs | 7 / 0 / 0 rolls |
| c1-a2 | 7 rolls | 1,167 µs | 4,173 µs | 560 µs | 0 µs | 0 µs | 208 µs | 19 µs | 330 µs | 7 / 0 / 0 rolls |
| c2-a1 | 8 rolls | 3,000 µs | 19,715 µs | 717 µs | 0 µs | 0 µs | 178 µs | 20 µs | 516 µs | 8 / 0 / 0 rolls |
| c2-b | 9 rolls | 3,255 µs | 17,839 µs | 543 µs | 0 µs | 0 µs | 268 µs | 18 µs | 254 µs | 9 / 0 / 0 rolls |
| c2-a2 | 8 rolls | 4,164 µs | 13,455 µs | 467 µs | 0 µs | 0 µs | 158 µs | 19 µs | 287 µs | 8 / 0 / 0 rolls |
| c4-a1 | 12 rolls | 4,206 µs | 17,142 µs | 584 µs | 0 µs | 0 µs | 163 µs | 29 µs | 390 µs | 12 / 0 / 0 rolls |
| c4-b | 9 rolls | 4,453 µs | 14,370 µs | 2,060 µs | 0 µs | 0 µs | 232 µs | 23 µs | 1,803 µs | 9 / 0 / 0 rolls |
| c4-a2 | 10 rolls | 5,308 µs | 21,604 µs | 1,934 µs | 0 µs | 0 µs | 1,415 µs | 41 µs | 475 µs | 10 / 0 / 0 rolls |
| c8-a1 | 8 rolls | 7,900 µs | 20,671 µs | 1,949 µs | 0 µs | 0 µs | 1,620 µs | 28 µs | 300 µs | 8 / 0 / 0 rolls |
| c8-b | 4 rolls | 14,182 µs | 31,770 µs | 1,800 µs | 0 µs | 0 µs | 950 µs | 24 µs | 824 µs | 4 / 0 / 0 rolls |
| c8-a2 | 4 rolls | 16,787 µs | 35,021 µs | 1,104 µs | 0 µs | 0 µs | 566 µs | 44 µs | 490 µs | 4 / 0 / 0 rolls |
| c4s-a | 6 rolls | 1,210 µs | 13,006 µs | 433 µs | 0 µs | 0 µs | 127 µs | 19 µs | 285 µs | 6 / 0 / 0 rolls |
| c4s-b | 4 rolls | 5,224 µs | 13,273 µs | 480 µs | 0 µs | 0 µs | 206 µs | 18 µs | 254 µs | 4 / 0 / 0 rolls |
| c4r-a | 12 rolls | 978,422 µs | 2,173,824 µs | 7,706 µs | 0 µs | 0 µs | 5,680 µs | 26 µs | 1,996 µs | 12 / 0 / 0 rolls |
| c4r-b | 9 rolls | 1,726,151 µs | 2,130,116 µs | 22,374 µs | 0 µs | 0 µs | 20,312 µs | 32 µs | 2,025 µs | 9 / 0 / 0 rolls |

**Every roll in every cell found its body built ahead (hit)**; none waited
for a build and none built inline, in A and B alike. At 8 cores a roll holds
the log for 14,182 µs (B) and 16,787 µs (A2) against 7,900 µs (A1), which
follows the device and not the arm.

**In `relaxed` a roll holds the log for about a second.** The mean hold is
978,422 µs (A, 12 rolls) and 1,726,151 µs (B, 9 rolls), of which 970,670 and
1,703,746 µs are the wait at the sync gate (`wal_roll_sync_gate_us`), against
2,259 to 3,606 µs at the same gate in the 4-core `group` cells; the live
segments a roll's sync looked at reached 20 (A) and 17 (B). The slowest
transaction of the cell (2,342 ms in A, 2,150 ms in B) is as long as the
longest hold the server has seen (2,174 and 2,130 ms), and the stream was
held by a roll for about 43 % (A) and 58 % (B) of the window's 27 s (hold a
roll times rolls). The pool is idle in these cells (taken 0), so this is no
pool cost; the second-long transaction in `relaxed` is a roll's wait at the
sync gate, and which sync it waits for was not examined.

## Server CPU: the wait-out is the excess

**Finding 2, with the data in one table.** A's mean server CPU an operation
in the group, B's excess over it, and what the reactors spent in
`WalStream::WaitOutFlushInFlight` (`contention_wal_flush_wait_outs` and
`_us`, the instance's: `Contention::Read()` sums every core's slot, and the
`load_c<k>_` per-core tallies add up to it in every cell; the window's delta
over the window's operations, estimated as the mix's count times the
window's 27 s over the mix's wall time, since the harness counts the mix
only). The ratio column is taken from window deltas alone, a commit: B's
thread CPU a commit (schedstat) less the mean of its group's A cells, over
B's wait-out a commit. The harness's columns (server CPU, the A mean, the
excess) are the whole mix's:

| cell | server CPU an operation | the group's A mean | excess over it | flush wait-outs an operation | time in the wait-out an operation | time in one wait-out | excess thread CPU a µs of wait-out (the window, a commit) | log writes (`flush_write`), mean |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 211 µs | 210 µs | +1 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | 0.7 µs (64,707 writes) |
| c1-b | 211 µs | 210 µs | +1 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | 0.7 µs (64,091 writes) |
| c1-a2 | 209 µs | 210 µs | -1 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | 0.7 µs (64,259 writes) |
| c2-a1 | 265 µs | 262 µs | +2 µs | 0.06 times an operation | 0 µs | 6 µs | under 10 µs an operation, no ratio | 1.1 µs (77,675 writes) |
| c2-b | 285 µs | 262 µs | +23 µs | 0.12 times an operation | 26 µs | 214 µs | 0.90 µs a µs | 17.0 µs (87,024 writes) |
| c2-a2 | 260 µs | 262 µs | -2 µs | 0.07 times an operation | 1 µs | 11 µs | under 10 µs an operation, no ratio | 1.1 µs (74,641 writes) |
| c4-a1 | 340 µs | 350 µs | -10 µs | 0.29 times an operation | 2 µs | 7 µs | under 10 µs an operation, no ratio | 1.4 µs (94,264 writes) |
| c4-b | 610 µs | 350 µs | +260 µs | 1.07 times an operation | 299 µs | 281 µs | 0.97 µs a µs | 75.1 µs (66,431 writes) |
| c4-a2 | 359 µs | 350 µs | +10 µs | 0.33 times an operation | 19 µs | 56 µs | 0.49 µs a µs | 1.3 µs (72,936 writes) |
| c8-a1 | 589 µs | 581 µs | +8 µs | 1.08 times an operation | 1 µs | 1 µs | under 10 µs an operation, no ratio | 1.4 µs (51,631 writes) |
| c8-b | 1,868 µs | 581 µs | +1287 µs | 3.05 times an operation | 1,482 µs | 487 µs | 0.96 µs a µs | 140.8 µs (26,882 writes) |
| c8-a2 | 572 µs | 581 µs | -8 µs | 1.46 times an operation | 1 µs | 1 µs | under 10 µs an operation, no ratio | 1.2 µs (23,073 writes) |
| c4s-a | 370 µs | 370 µs | +0 µs | 0.46 times an operation | 1 µs | 2 µs | under 10 µs an operation, no ratio | 1.2 µs (51,055 writes) |
| c4s-b | 966 µs | 370 µs | +596 µs | 1.19 times an operation | 645 µs | 544 µs | 0.99 µs a µs | 97.7 µs (37,008 writes) |
| c4r-a | 371 µs | 371 µs | +0 µs | 0.00 times an operation | 0 µs | 23 µs | under 10 µs an operation, no ratio | not noted (`relaxed`) |
| c4r-b | 345 µs | 371 µs | -26 µs | 0.00 times an operation | 0 µs | 0 µs | under 10 µs an operation, no ratio | not noted (`relaxed`) |

In the four B cells where the wait-out is 26 µs an operation or more, B's
excess thread CPU is 0.90, 0.97, 0.96 and 0.99 µs for each µs waited out.
Read instead with the harness's whole-mix excess (the fourth column) over
the window's wait-out an operation, the same ratio is 0.89, 0.87, 0.87 and
0.92: the two readings differ by the window's share of the mix, and neither
exceeds 1. (Corrected in review: an earlier reading of 0.99, 0.97, 0.97 and
1.03 had put the window's wait-out over the whole mix's operations, which
understates the wait-out an operation by about 10 %.) In every other cell
the wait-out is 19 µs an operation or less and the CPU is within the
group's two A cells (`c4-a2`, +10 µs against a wait-out of 19 µs, is the one
other cell with a ratio printed, 0.49, at a size the A pair's own spread
covers). KG-511 (`docs/inflight/known-gaps.md`) carries a fit of 0.88 (0.83
to 0.94) from other cells; this pass reads 0.90 at 2 cores, inside it, and
0.96 to 0.99 at 4 and 8 cores and `strict`, above it, and its own baseline
is the group's A mean and not a fit.

**Whose CPU.** Every thread's on-CPU time in the window
(`/proc/<pid>/task/*/schedstat`), the busiest `cores` threads being the
reactors:

| cell | operations in the window (estimated: the mix's x window / mix) | reactors (the busiest `cores` threads), CPU in the window | reactors, an operation | `kds-wal-writer`, an operation | every other thread, an operation | sum of threads, an operation | harness's server CPU an operation |
|---|---|---|---|---|---|---|---|
| c1-a1 | 69,074 operations | 14.73 s over 1 thread | 213 µs | 1 µs | 2 µs | 216 µs | 211 µs |
| c1-b | 72,503 operations | 14.59 s over 1 thread | 201 µs | 1 µs | 2 µs | 204 µs | 211 µs |
| c1-a2 | 72,050 operations | 14.54 s over 1 thread | 202 µs | 1 µs | 2 µs | 204 µs | 209 µs |
| c2-a1 | 85,791 operations | 22.91 s over 2 threads | 267 µs | 3 µs | 2 µs | 271 µs | 265 µs |
| c2-b | 96,181 operations | 27.88 s over 2 threads | 290 µs | 3 µs | 1 µs | 294 µs | 285 µs |
| c2-a2 | 86,217 operations | 21.84 s over 2 threads | 253 µs | 2 µs | 2 µs | 257 µs | 260 µs |
| c4-a1 | 123,686 operations | 39.89 s over 4 threads | 323 µs | 4 µs | 2 µs | 328 µs | 340 µs |
| c4-b | 85,369 operations | 52.24 s over 4 threads | 612 µs | 4 µs | 2 µs | 618 µs | 610 µs |
| c4-a2 | 94,322 operations | 33.16 s over 4 threads | 352 µs | 4 µs | 2 µs | 357 µs | 359 µs |
| c8-a1 | 75,298 operations | 44.75 s over 8 threads | 594 µs | 4 µs | 2 µs | 601 µs | 589 µs |
| c8-b | 38,091 operations | 76.90 s over 8 threads | 2,019 µs | 3 µs | 3 µs | 2,025 µs | 1,868 µs |
| c8-a2 | 38,228 operations | 20.94 s over 8 threads | 548 µs | 3 µs | 3 µs | 554 µs | 572 µs |
| c4s-a | 52,230 operations | 20.23 s over 4 threads | 387 µs | 4 µs | 2 µs | 394 µs | 370 µs |
| c4s-b | 41,982 operations | 41.35 s over 4 threads | 985 µs | 4 µs | 2 µs | 991 µs | 966 µs |
| c4r-a | 137,745 operations | 50.80 s over 4 threads | 369 µs | 0 µs | 1 µs | 370 µs | 371 µs |
| c4r-b | 113,378 operations | 38.33 s over 4 threads | 338 µs | 0 µs | 1 µs | 339 µs | 345 µs |

The reactors carry the whole excess (c4-b: 612 µs an operation against
323 and 352; c8-b: 2,019 against 594 and 548; c4s-b: 985 against 387) and
the writer thread and everything else are the same as A's (2 to 4 µs and
1 to 3 µs an operation). The engine's other threads (the body preparer, started at the first roll,
among them; the threads carry one name) are 1 to 3 µs an operation in B as in
A, **so the pool's rename, open and take cost no more CPU than the build they
replace, as far as this table shows**. Over the window's operations the sum
of threads is within 25 µs an operation of the harness's whole-mix figure in
every cell but `c8-b` (2,025 against 1,868 µs: the window is the busier part
of that cell's mix). (Corrected in review: a gap of 17 to 74 µs an operation
read here before was the window's CPU put over the whole mix's operations.)

**Share of the server's time.** The wait-out against the reactors' wall time
(`cores` times the window) and against the `commit.wal_flush` wait, both
over the same window (`sys.wait_stats`' delta between the window's first and
last sample, every core's row summed):

| cell | time in the wait-out, whole window | of the reactors' wall time (`cores` x the window) | of the `commit.wal_flush` time (the window's `sys.wait_stats` delta) |
|---|---|---|---|
| c2-a1 | 0.03 s | 0.1 % | 0.0 % |
| c2-b | 2.52 s | 4.7 % | 0.6 % |
| c2-a2 | 0.06 s | 0.1 % | 0.0 % |
| c4-a1 | 0.25 s | 0.2 % | 0.0 % |
| c4-b | 25.55 s | 23.7 % | 6.0 % |
| c4-a2 | 1.77 s | 1.6 % | 0.3 % |
| c8-a1 | 0.08 s | 0.0 % | 0.0 % |
| c8-b | 56.45 s | 26.1 % | 9.4 % |
| c8-a2 | 0.05 s | 0.0 % | 0.0 % |
| c4s-a | 0.05 s | 0.0 % | 0.0 % |
| c4s-b | 27.08 s | 25.1 % | 8.8 % |

B's reactors spend 23.7 to 26.1 % of their wall time spinning at 4 and 8
cores and `strict` and 4.7 % at 2; A's spend 0.0 to 1.6 %. Against the
commit's wait the wait-out is 6.0, 9.4 and 8.8 % at 4, 8 cores and `strict`
and 0.6 % at 2 cores; a commit at a time it reads the same (wait-out a
commit over `w1` to `w5` a commit: 339 of 5,668 µs, 1,514 of 16,169 µs,
731 of 8,348 µs, 26 of 4,536 µs). (Corrected in review: 5.5, 8.2, 7.8 and
0.5 % had set the window's wait-out against the whole mix's
`commit.wal_flush`.) Q6's bar is a quarter of a commit's wait, and it is
read in S5; these are S4's figures and each is under it. **The numerator
overstates the commit's share**: the wait-out is the instance's, and the
commit's own spans cover at most 69, 37 and 52 % of it at 4, 8 cores and
`strict` (above, "Where a commit waits"), so the part of the wait-out a
commit waits through is smaller than these figures, which therefore bound
it from above. The count is 1.2, 3.1 and 1.3 wait-outs a commit at 4 cores,
8 cores and `strict`, which by the same bound includes wait-outs met
outside any commit.

### Why the write is slow: what the kept data can and cannot decide

The four candidates the question carried, tested against the data:

| candidate | what it predicts | what the data shows | read |
|---|---|---|---|
| (a) the flush wait-out spin (KG-511) is longer or more frequent in B | CPU excess equals wait-out time; wait-out per event or per operation up | excess = 0.90 to 0.99 x wait-out; per operation 1.07 against 0.29 and 0.33 (4 cores), 3.05 against 1.08 and 1.46 (8 cores), 1.19 against 0.46 (`strict`); per event 281, 487, 544 µs against 7 and 56, 1 and 1, 2 µs | **holds, and both: more often and each longer** |
| (b) the reclaim on core 0's writer thread (`ReclaimDetached`: open, `fstat`, `FIEMAP`, rename, under `reclaim_mutex_`) holds peers | writer CPU up; roll-blocked and drain-latch waits up | writer 1 to 4 µs an operation in every group and `strict` cell; `contention_wal_roll_blocked_wait_us` 113,817 µs (4 cores) against 146,421 and 140,188; at 8 cores 308,321 against 368,793 and 418,342; `contention_wal_drain_latch_wait_us` 55,452 against 87,895 and 129,563 (4), 252,914 against 164,844 and 274,328 (8: inside the A pair) | **not supported**: nothing the reclaim could hold is longer than A's; the reclaim's own mutex wait is not a counter, and this does not exclude a part of the slow write that is the file system's |
| (c) fewer, longer syncs in B, CPU spent while waiting | log-sync mean longer, CPU in the sync wait | log-sync mean 646 µs (4) against 514 and 763; 2,666 against 891 and 3,601 (8); 1,585 against 1,165 (`strict`); the CPU is in the wait-out of the *write*, not in `w3`/`w4`, which hold no thread | **not the cause of the CPU** |
| (d) S2's format, not the pool | `c1-b` and `c4r-b` (format 3, no taking) show the excess; B's fast seconds differ from A's | `c1-b` 211 µs against 211 and 209; `c4r-b` 345 against 371 (A); inside B's own cells the seconds with a fast write (1.07 to 1.25 µs) read the same as A's (1.08 to 1.39 µs) | **not the cause** (the tag is on every record of every segment; the slow writes are in some seconds only) |

**What makes the write slow is not decided.** The measured facts: (1) the
slow writes (a one-second mean over 10 µs) are 8, 16, 14 and 14 of 27 seconds
in `c2-b`, `c4-b`, `c8-b`, `c4s-b` and 0 in every A second (240 with a log write) and in
`c1-b` (27); (2) in a slow second the mean write is 58 to 253 µs and in the
same cell's other seconds 1.07 to 1.25 µs; (3) a run of slow seconds starts in
the second of a roll or the next (`c2-b` seconds 3, 11, 17; `c4-b` 7, 15;
`c8-b` 10; `c4s-b` began before the window) and ends in the second of a roll
or the next (`c4s-b` 14 to 15; `c8-b` 23; `c4-b` 10; `c2-b` 16) or between two
(`c2-b` 4 and 19);
(4) the commit rate in the slow seconds of `c2-b`, `c4-b`, `c8-b` and `c4s-b`
is 3,332, 3,106, 1,341 and 1,092 a second against 3,685, 2,333, 1,425 and
1,672 in the others, no consistent sign:

| cell | seconds in the window | seconds with a log write averaging over 10 µs | commits a second, those seconds | commits a second, the other seconds | a log write, mean, those seconds | a log write, mean, the other seconds | server threads' CPU a second (every thread; `an7.py`), those seconds | server threads' CPU a second, the other seconds |
|---|---|---|---|---|---|---|---|---|
| c1-a1 | 27 s | 0 s | - | 2,609 commits/s | - | 0.74 µs | - | 0.55 CPU-s/s |
| c1-b | 27 s | 0 s | - | 2,582 commits/s | - | 0.72 µs | - | 0.55 CPU-s/s |
| c1-a2 | 27 s | 0 s | - | 2,592 commits/s | - | 0.69 µs | - | 0.55 CPU-s/s |
| c2-a1 | 27 s | 0 s | - | 3,173 commits/s | - | 1.11 µs | - | 0.86 CPU-s/s |
| c2-b | 27 s | 8 s | 3,332 commits/s | 3,685 commits/s | 58.0 µs | 1.12 µs | 1.19 CPU-s/s | 0.99 CPU-s/s |
| c2-a2 | 27 s | 0 s | - | 3,091 commits/s | - | 1.08 µs | - | 0.82 CPU-s/s |
| c4-a1 | 27 s | 0 s | - | 4,146 commits/s | - | 1.36 µs | - | 1.50 CPU-s/s |
| c4-b | 27 s | 16 s | 3,106 commits/s | 2,333 commits/s | 109.9 µs | 1.25 µs | 2.70 CPU-s/s | 0.86 CPU-s/s |
| c4-a2 | 27 s | 0 s | - | 3,262 commits/s | - | 1.28 µs | - | 1.25 CPU-s/s |
| c8-a1 | 27 s | 0 s | - | 2,666 commits/s | - | 1.39 µs | - | 1.68 CPU-s/s |
| c8-b | 27 s | 14 s | 1,341 commits/s | 1,425 commits/s | 253.3 µs | 1.07 µs | 4.71 CPU-s/s | 0.86 CPU-s/s |
| c8-a2 | 27 s | 0 s | - | 1,454 commits/s | - | 1.18 µs | - | 0.87 CPU-s/s |
| c4s-a | 27 s | 0 s | - | 1,892 commits/s | - | 1.20 µs | - | 0.76 CPU-s/s |
| c4s-b | 27 s | 14 s | 1,092 commits/s | 1,672 commits/s | 234.8 µs | 1.21 µs | 2.35 CPU-s/s | 0.67 CPU-s/s |

The reading consistent with (1) to (3), **inferred and not measured**: the
slow seconds are the ones on a segment whose body the pool handed over, and
the fast ones on a segment whose body was built; a handed-over file is a
retired segment's, whose pages may have left the page cache, so the first
write into each 4 KiB page of it would read it first (a read-modify-write).
That is GE-S3's candidate (3) for its arm ("a pooled body's pages may be out
of the page cache where A's were just written, so a log write into one may
first read it", `bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`,
stamp), unmeasured there and here: **no counter distinguishes a taken body from
a built one in these cells, the device's reads were not kept
(`devsample.py` keeps writes and flushes), and the page cache's state was not
read.** What the data does support for the inference is the control the cells
supply for free: 0 slow seconds in 240 A seconds, 0 in `c1-b` where the pool
is off, and runs that start at a roll in the four B cells.

Bytes the device wrote that were not the log, a roll (an indirect view of how
many bodies were written in the window; the data file's and checkpoint's
writes are in it, and `c4r-b`, where the pool took 0, reads 72 against A's
100, so the floor of this reading is about 30 MiB a roll):

| cell | log bytes written (`wal_append_lsn`) | bytes the device wrote | bytes the device wrote that were not the log | rolls | not-log bytes a roll |
|---|---|---|---|---|---|
| c1-a1 | 471 MiB (17.4 MiB/s) | 1,410 MiB (52.2 MiB/s) | 939 MiB (34.8 MiB/s) | 7 rolls | 134 MiB |
| c1-b | 472 MiB (17.5 MiB/s) | 1,377 MiB (51.0 MiB/s) | 905 MiB (33.5 MiB/s) | 7 rolls | 129 MiB |
| c1-a2 | 465 MiB (17.2 MiB/s) | 1,341 MiB (49.6 MiB/s) | 876 MiB (32.4 MiB/s) | 7 rolls | 125 MiB |
| c2-a1 | 567 MiB (21.0 MiB/s) | 1,717 MiB (63.6 MiB/s) | 1,150 MiB (42.6 MiB/s) | 8 rolls | 144 MiB |
| c2-b | 623 MiB (23.1 MiB/s) | 1,190 MiB (44.1 MiB/s) | 567 MiB (21.0 MiB/s) | 9 rolls | 63 MiB |
| c2-a2 | 557 MiB (20.6 MiB/s) | 1,655 MiB (61.3 MiB/s) | 1,098 MiB (40.7 MiB/s) | 8 rolls | 137 MiB |
| c4-a1 | 769 MiB (28.5 MiB/s) | 2,474 MiB (91.6 MiB/s) | 1,705 MiB (63.1 MiB/s) | 12 rolls | 142 MiB |
| c4-b | 553 MiB (20.5 MiB/s) | 1,403 MiB (51.9 MiB/s) | 849 MiB (31.5 MiB/s) | 9 rolls | 94 MiB |
| c4-a2 | 614 MiB (22.7 MiB/s) | 1,940 MiB (71.9 MiB/s) | 1,327 MiB (49.1 MiB/s) | 10 rolls | 133 MiB |
| c8-a1 | 524 MiB (19.4 MiB/s) | 1,696 MiB (62.8 MiB/s) | 1,172 MiB (43.4 MiB/s) | 8 rolls | 147 MiB |
| c8-b | 307 MiB (11.4 MiB/s) | 904 MiB (33.5 MiB/s) | 597 MiB (22.1 MiB/s) | 4 rolls | 149 MiB |
| c8-a2 | 299 MiB (11.1 MiB/s) | 997 MiB (36.9 MiB/s) | 698 MiB (25.9 MiB/s) | 4 rolls | 175 MiB |
| c4s-a | 388 MiB (14.4 MiB/s) | 1,240 MiB (45.9 MiB/s) | 852 MiB (31.6 MiB/s) | 6 rolls | 142 MiB |
| c4s-b | 294 MiB (10.9 MiB/s) | 692 MiB (25.6 MiB/s) | 398 MiB (14.7 MiB/s) | 4 rolls | 100 MiB |
| c4r-a | 807 MiB (29.8 MiB/s) | 2,004 MiB (74.2 MiB/s) | 1,200 MiB (44.4 MiB/s) | 12 rolls | 100 MiB |
| c4r-b | 558 MiB (20.5 MiB/s) | 1,202 MiB (44.5 MiB/s) | 650 MiB (24.1 MiB/s) | 9 rolls | 72 MiB |

At 2 cores B's 63 MiB a roll is 74 to 81 MiB under A's 137 and 144; at 4
cores and `strict` it is 39 to 48 MiB under; at 8 cores it is no
less (149 against 147 and 175). Read with the floor, this fits "most bodies
taken at 2 cores, some at 4 cores and `strict`, none seen at 8", and it does
not match the slow-second shares (30, 59, 52, 52 %), so it is **not
used for H5**.

## The pool's counters

`wal_pool_*` are printed in the branch of `SHOW META` that holds core 0's
(`src/server/command_dispatcher.cpp`, the same branch as `wal_first_segment`
and `wal_segments_removed`; `sys.meta` carries the reading session's core's
fields). The sampler's session was on core 0 in `c1-b` and `c4r-b` only
(the placer moves a session; in `c8-b` it was on six different cores). The
plan's premise that the sampler keeps every `wal_` field "and so the pool's
counts" was wrong in that it holds only where the session is on core 0.

| cell | sampler's session on core | pool counts read | `wal_pool_pooled` | `_taken` | `_refused` | `_overflow` | `_held` | `_built` (window start to end) | `*.body` files, the most seen in the cell's `wal_dir` |
|---|---|---|---|---|---|---|---|---|---|
| c1-b | core 0 | read | 0 to 0 bodies | 0 to 0 bodies | 0 to 0 bodies | 0 to 0 bodies | 0 to 0 bodies | 9 to 16 bodies | 0 files |
| c2-b | core 1 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 2 files |
| c4-b | core 3 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 4 files |
| c8-b | cores 1, 2, 3, 5, 6, 7 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 3 files |
| c4s-b | core 1 | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | 3 files |
| c4r-b | core 0 | read | 0 to 0 bodies | 0 to 0 bodies | 0 to 0 bodies | 0 to 0 bodies | 0 to 0 bodies | 9 to 18 bodies | 4 files |

`c1-b` is H7's cell: every pool count is 0 in all 53 samples, `built` rises
by 7 with the window's 7 rolls (the one-core device builds every body), and no
`*.body` file was seen in the 53 polls. `c4r-b` read the counters, and they
show the pool idle: `wal_first_segment` and `wal_segments_removed` were 0 in
all 59 samples (nothing was retired, so nothing could be pooled), 17 rolls,
`built` 18 and `taken` 0 (cell totals to the last sample; the window's
`built` is 9). The four `*.body` files seen there were made after
the sampler's last reading (inferred: the shutdown's checkpoint retires and
pools; not verified, the directory's state over time was not kept). **A
`*.body` count is therefore a cell's maximum, the shutdown included, and not
the window's.** In the four group and `strict` cells the A pair retires
segments in the window (`c4-a2`: `wal_first_segment` 1 to 9), so B's pool was
filling there; whether it filled in time is the unread H5.

## Waits (last run)

Every cell ran `ash_interval_ms = 100` and is its own last run (no cell's
rate is set beside a run without the sampler). `sys.ash` shares are of the
samples (32 sessions; the sampler never shows `ON_CPU`: a session on a CPU,
runnable, or between statements reads `cpu.on_cpu`, `sys-views.md` §6.7);
the exact figures are eqbench's `sys.wait_stats` deltas over the mix, an
operation. No sample was dropped (`ash_dropped` 0 in every cell). The
`relaxed` cells hold 3,860 and 4,855 samples where the others hold 8,400 to
8,900, not explained here.

| cell | ASH samples | by class | `commit.wal_flush` an operation (exact) | `sched.run_queue` an operation | `app.lock_wait` an operation |
|---|---|---|---|---|---|
| c1-a1 | 8,926 samples | Commit 78 %, CPU 18 %, Application 2 %, System I/O 2 % | 9,463 µs | 1,117 µs | 348 µs |
| c1-b | 8,782 samples | Commit 75 %, CPU 20 %, Application 3 %, System I/O 1 % | 8,622 µs | 1,132 µs | 382 µs |
| c1-a2 | 8,905 samples | Commit 75 %, CPU 20 %, Application 3 %, System I/O 1 % | 8,976 µs | 1,102 µs | 338 µs |
| c2-a1 | 8,737 samples | Commit 63 %, CPU 30 %, Application 6 %, System I/O 1 % | 6,458 µs | 1,232 µs | 568 µs |
| c2-b | 8,727 samples | Commit 51 %, CPU 39 %, Application 9 %, System I/O 1 % | 4,682 µs | 1,271 µs | 716 µs |
| c2-a2 | 8,757 samples | Commit 68 %, CPU 25 %, Application 6 %, System I/O 1 % | 6,661 µs | 1,138 µs | 518 µs |
| c4-a1 | 8,521 samples | Commit 65 %, CPU 27 %, Application 8 %, System I/O 1 % | 4,209 µs | 716 µs | 503 µs |
| c4-b | 8,713 samples | Commit 51 %, CPU 38 %, Application 10 %, System I/O 1 % | 4,886 µs | 911 µs | 1,030 µs |
| c4-a2 | 8,446 samples | Commit 73 %, CPU 20 %, Application 6 %, System I/O 1 % | 6,448 µs | 689 µs | 481 µs |
| c8-a1 | 8,426 samples | Commit 79 %, CPU 15 %, Application 5 %, System I/O 1 % | 8,803 µs | 373 µs | 482 µs |
| c8-b | 8,828 samples | Commit 71 %, CPU 21 %, Application 7 %, System I/O 2 % | 16,300 µs | 495 µs | 1,297 µs |
| c8-a2 | 8,832 samples | Commit 91 %, CPU 6 %, Application 2 %, System I/O 1 % | 20,322 µs | 285 µs | 369 µs |
| c4s-a | 8,725 samples | Commit 54 %, Application 35 %, CPU 11 %, System I/O 1 % | 7,590 µs | 497 µs | 5,662 µs |
| c4s-b | 8,877 samples | Commit 42 %, Application 34 %, CPU 23 %, System I/O 1 % | 7,436 µs | 703 µs | 6,882 µs |
| c4r-a | 4,855 samples | CPU 68 %, Application 29 %, System I/O 3 % | 0 µs | 1,492 µs | 1,659 µs |
| c4r-b | 3,860 samples | CPU 69 %, Application 28 %, System I/O 3 % | 0 µs | 1,988 µs | 1,830 µs |

| cell | top events by ASH samples |
|---|---|
| c1-a1 | commit.wal_flush 77.8 %, cpu.on_cpu 18.3 %, app.lock_wait 2.4 %, sysio.wal_write 1.3 %, sysio.checkpoint 0.3 % |
| c1-b | commit.wal_flush 75.1 %, cpu.on_cpu 20.3 %, app.lock_wait 3.2 %, sysio.wal_write 1.2 %, sysio.checkpoint 0.3 % |
| c1-a2 | commit.wal_flush 74.9 %, cpu.on_cpu 20.4 %, app.lock_wait 3.3 %, sysio.wal_write 1.1 %, sysio.checkpoint 0.3 % |
| c2-a1 | commit.wal_flush 62.8 %, cpu.on_cpu 30.2 %, app.lock_wait 6.3 %, sysio.wal_write 0.6 %, sysio.checkpoint 0.2 % |
| c2-b | commit.wal_flush 51.1 %, cpu.on_cpu 39.1 %, app.lock_wait 9.1 %, sysio.wal_write 0.5 %, sysio.checkpoint 0.1 % |
| c2-a2 | commit.wal_flush 67.7 %, cpu.on_cpu 25.5 %, app.lock_wait 6.1 %, sysio.wal_write 0.5 %, sysio.checkpoint 0.2 % |
| c4-a1 | commit.wal_flush 64.8 %, cpu.on_cpu 26.6 %, app.lock_wait 8.0 %, sysio.wal_write 0.5 %, sysio.checkpoint 0.1 % |
| c4-b | commit.wal_flush 50.7 %, cpu.on_cpu 38.1 %, app.lock_wait 10.3 %, sysio.wal_write 0.6 %, sysio.checkpoint 0.2 % |
| c4-a2 | commit.wal_flush 73.4 %, cpu.on_cpu 19.9 %, app.lock_wait 6.0 %, sysio.wal_write 0.6 %, sysio.checkpoint 0.1 % |
| c8-a1 | commit.wal_flush 79.4 %, cpu.on_cpu 14.7 %, app.lock_wait 4.9 %, sysio.wal_write 0.9 %, sysio.checkpoint 0.2 % |
| c8-b | commit.wal_flush 70.8 %, cpu.on_cpu 21.0 %, app.lock_wait 6.6 %, sysio.wal_write 1.2 %, sysio.checkpoint 0.4 % |
| c8-a2 | commit.wal_flush 90.8 %, cpu.on_cpu 6.2 %, app.lock_wait 1.5 %, sysio.wal_write 1.2 %, sysio.checkpoint 0.3 % |
| c4s-a | commit.wal_flush 47.0 %, app.lock_wait 34.6 %, cpu.on_cpu 10.5 %, commit.ceiling_wait 7.0 %, sysio.wal_write 0.8 % |
| c4s-b | commit.wal_flush 34.9 %, app.lock_wait 33.6 %, cpu.on_cpu 22.8 %, commit.ceiling_wait 7.6 %, sysio.wal_write 1.0 % |
| c4r-a | cpu.on_cpu 68.3 %, app.lock_wait 29.0 %, sysio.wal_write 2.1 %, sysio.checkpoint 0.6 % |
| c4r-b | cpu.on_cpu 69.2 %, app.lock_wait 27.7 %, sysio.wal_write 2.7 %, sysio.checkpoint 0.4 % |

Where a commit waits for the log (`commit.wal_flush`) the share of the
samples falls in B at 2, 4 cores and `strict` (51 against 63 and 68 %; 51
against 65 and 73 %; 42 against 54 %) and `cpu.on_cpu` rises (39 against 30
and 25 %; 38 against 27 and 20 %; 23 against 11 %): the sessions are on a CPU
or queued behind a reactor that is spinning, not waiting for the device, which
is the wait-out as the sampler would show it (inferred: the sampler has no
state for a spinning reactor). At 8 cores B (71 % commit, 21 % CPU) lies between A1 (79 %, 15 %) and A2
(91 %, 6 %). `app.lock_wait` is 1,030 µs an operation
in `c4-b` against 503 and 481 and 1,297 µs in `c8-b` against 482 and 369: the
rows' locks are held across the slower commit.

## The hypotheses, read by `plan.md`

### H4: no log sync of 262 ms and over once the pool has filled, spans outside the A/A spread (4 and 8 cores)

**Refuted, by `plan.md`'s second route, on one round.** The plan: held if 0
syncs of the class in `c4-b` and `c8-b` and the pool had handed out a body
before the window or `built` did not move, and the two spans outside the A/A
interval; refuted by a sync of that class in a window where every body was a
taken one, or by the spans inside the A/A interval.

| clause | `c4-b` | `c8-b` | result |
|---|---|---|---|
| log syncs of 262 ms and over | 4 syncs (A: 9, 9) | 7 syncs (A: 9, 8) | not 0 |
| a body handed out before the window / `built` not moving | not read (counters not kept) | not read | not read |
| the two spans a commit against the A/A interval | 5,433 µs, inside 4,582 to 6,848 µs | 15,608 µs, inside 9,105 to 22,295 µs | **inside: refuted** |
| a sync of the class in a window where every body was taken | not readable (no counter) | not readable | not read |

The first clause fails on its count at both core counts and its premise is
unreadable; the second clause fails at both. **That the A pair is 49 % and
145 % wide means the run cannot see a difference between B and A at these core
counts, not that there is none**: the order's H4 is refuted as the plan
words it and the pool's effect on the tail is not shown or excluded. What
the counts do show is in the log-sync table: 4 against 9 and 9 at 4 cores, 0
against 9 and 9 at 2, 1 against 6 in `strict`, and 7 against 9 and 8 at 8.

### H5: fewer than one body in ten built, over B's window at 2, 4 and 8 cores

**Not read.** The plan reads `wal_pool_built`'s delta against
`wal_pool_taken`'s in `c2-b`, `c4-b` and `c8-b`; those fields were not in
any sample of those cells (above). The one cell with the counters in a
group-like shape, `c4r-b` (`relaxed`, not one of the three), read `built` 9 and
`taken` 0 in its window, because no segment was retired in it; by the plan's
rule that would read as refuted, and it is no reading of H5, which asks
about "after the first checkpoints" at the log rate of `group`. The indirect
evidence (not-log bytes a roll, slow-write seconds, 2 to 4 `*.body` files
seen) says the pool took bodies in part of the window and does not say what
share.

### H7: one core is today's

`c1-b`, read against `c1-a1` and `c1-a2`:

| clause | `c1-b` | interval or bound | result |
|---|---|---|---|
| `wal_pool_pooled`, `_taken`, `_refused`, `_overflow`, `_held` in every sample | 0 in 53 of 53 samples | 0 | held |
| a `*.body` file seen | 0 files in 53 polls | none | held |
| rate | 2,685 tps | 2,558 to 2,668 tps (width 110 tps) | 17 tps over, 15 % of the width: **held** |
| `w3_sync_wait` + `w4_sync` a commit | 8,862 µs (8,862.2) | 8,979 to 8,981 µs (8,978.6 to 8,980.9, width 2.3 µs) | 116 µs under, 50 times the width: **not met** |

**Refuted by the plan's letter, on the spans clause alone**: the interval the
two A runs span is 2.3 µs wide (8,980.9 and 8,978.6 µs, a coincidence of two
runs), and `c1-b` is 116 µs (1.3 %) under it, in the direction of a shorter
wait. The
criterion is not moved after the data. The context the plan's width test
lacks: the rate of these two A runs differs by 4.3 % and the A spans of an
earlier day's one-core pair differ by 28 % (11,641 and 9,059 µs, GF-S1), so
the pair of 2 µs is not this rig's spread. What `c1-b` shows on its own:
server CPU an operation 211 µs against 211 and 209, the device's log write
0.7 µs as A's, the syncs of 262 ms and over 7 against 6 and 7, and the one-core
mount did not pool (every pool count 0, no file), the order's "byte for byte
in behaviour" read in what the engine did and not in the span's last digit.

### R8, `kMaxPooledBodies`

`wal_pool_overflow` and `wal_pool_held` are read only in `c1-b` and `c4r-b`
(0 and 0 in both: nothing was retired or the pool is off). At 2, 4 and 8
cores they are **not read**, so whether the cap of 4 bound is unknown. The
maximum number of `*.body` files seen in a cell is 2 (`c2-b`), 4 (`c4-b`),
3 (`c8-b`), 3 (`c4s-b`), 4 (`c4r-b`, made after the last sample); 4 is the
cap, reached in two cells. **No value is proposed from one round.**

### R11, Q6 to Q8

Every rate is given with its A/A interval, and no claim is made inside one.
For the order's items, what S4 supplies and no mark (Q6 to Q8 are the
operator's, and S5 reads Q6): **Q6**, the wait-out against a commit's wait is
6.0, 9.4 and 8.8 % at 4 cores, 8 cores and `strict`, and 0.6 % at 2 cores,
under a quarter in every cell, and an upper bound, since part of the
wait-out is outside any commit; the wait-out is also 24 to 26 % of the
reactors' wall time at 4 and 8 cores. **Q7**, the 2-core cell: the pool's
effects are there at a lower intensity (wait-out 26 µs an operation, slow
writes in 8 of 27 seconds, 0 syncs of 262 ms and over, spans 32 % under the
lower A) and the boundary at 2 is not a place where the pool does nothing.
**Q8**, the bar: H4 is not met at 4 and 8 cores, H7's span clause is not met
by 116 µs, and `c4-b`'s rate is under its A/A interval; read as written the
close is narrow.

## Against this engine's own earlier numbers

The same shape (scenario 5, 32 terminals, 8 warehouses, `group`, 4 cores and
`strict`) was run on 2026-12-03 for GF-S1 (`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`,
`v3.6.2-33-g8a5b2fb88`, built with frame pointers) and for GE-S3
(`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`,
`v3.6.2-18-g3ddad5856`). **The device differs by day and pass, and so does the
engine's commit; a row is context and no delta is a result.**

| shape | figure | GE-S3, A (two runs) | GF-S1, A (two runs) | this pass, A (two runs) | GF-S1, the hard-link arm (one run) | this pass, B (the real pool) |
|---|---|---|---|---|---|---|
| 1 core, `group` | rate | 2,960 tps (2,628 to 2,969 over its passes) | 2,299 and 2,690 tps | 2,558 and 2,668 tps | 1,913 tps | 2,685 tps (pool off) |
| 4 cores, `group` | rate | 3,288 and 3,127 tps | 4,592 and 2,408 tps | 4,580 and 3,493 tps | 3,496 tps | 3,161 tps |
| 4 cores, `group` | server CPU an operation | 343 to 347 µs | 345 and 347 µs | 340 and 359 µs | 836 µs | 610 µs |
| 4 cores, `group` | wait-out an operation | 1.8 and 4.8 µs | 2 and 1 µs | 2 and 19 µs | 542 µs | 299 µs |
| 8 cores, `group` | rate | 3,072 and 2,708 tps | 2,392 and 2,167 tps | 2,788 and 1,416 tps | 2,418 tps | 1,411 tps |
| 8 cores, `group` | server CPU an operation | 585 and 581 µs | 585 and 584 µs | 589 and 572 µs | 2,523 µs | 1,868 µs |
| 8 cores, `group` | wait-out an operation | 7.7 and 1.0 µs | 2 and 1 µs | 1 and 1 µs | 2,191 µs | 1,482 µs |
| 4 cores, `strict` | rate | - | 3,904 and 2,446 tps | 1,934 tps (one run) | 3,441 tps | 1,555 tps |
| 4 cores, `strict` | server CPU an operation | - | 371 and 374 µs | 370 µs | 845 µs | 966 µs |
| 4 cores, `strict` | wait-out an operation | - | 1 to 2 µs | 1 µs | 531 µs | 645 µs |

This pass's A cells have the CPU and wait-out of the earlier A cells at every
core count (340 to 359, 572 to 589, 370 µs; wait-outs of 1 to 19 µs), so A's
CPU an operation matches the earlier A cells' at every core count. **The real pool reproduces the
signature GF-S1's hard-link arm showed, on a different mechanism**: server
CPU an operation 610, 1,868 and 966 µs here against 836, 2,523 and 845 µs
there, wait-outs of 299, 1,482 and 645 µs against 542, 2,191 and 531 µs.
(This pass's wait-outs are over the window's operations; whether GF-S1's and
GE-S3's were taken over a window's operations or a whole mix's was not
re-read here, so a difference of about 10 % between the passes is not
readable from this row.) The
arm's 4-core spans (1,013 µs, GF-S1) are not reproduced by B (5,433 µs): the
arm took every body from a pool made before the window, and B's pool fills
from retirement. The 4-core `strict` rate of A, 1,934 tps, is half of GF-S1's
3,904 and 2,446 tps, and the 8-core A2 (1,416 tps) is under its earlier 2,167
and 2,392 tps: this pass's device was slower in those cells (cache flushes of
799 and 2,172 µs a flush above), which is the rate's order inside this pass
and is not a regression of A across the passes (the CPU is the same).

## What the pass cannot say

- **That the pool takes a body, or how many.** No cell of the four read the
  counters; the indirect views (not-log bytes a roll, slow-write seconds, the
  `*.body` files) agree on direction and not on share.
- **Whether the slow write is a cold file.** The reading (a handed-over file's
  pages out of the page cache) is an inference from where slow seconds start
  and where they never occur; the device's reads, the cache's residency and
  the write's offset were not recorded.
- **A rate effect in either direction.** One round, A/A intervals of 4.3, 0.5,
  31.1 and 97.0 %, a device that moved by 3.7 times in its cache flush
  between the two A of the 8-core group.
- **Anything about `strict` and `relaxed` beyond their one pair**, and
  anything about B/B spread.
- **Whether `c4r-b`'s 18 % under A is the format, the device or the noise.**
- **That B's binary is `c93ee5bab`'s code**, beyond the stage's record (the
  binary is older than the commit by 5 min 59 s and no source differs from
  today's HEAD).

## What this says about the engine

**The pool removes the body's fsync from the log's path, and the log's own
write becomes the slow step in about half the seconds.** At 2 and 4 cores and
in `strict` the class of 262 ms syncs falls (0, 4, 1 against 9 and 6), which
is what a log without a 64 MiB build beside it should show; the same cells
then spend 24 to 26 % of their reactors' wall time in a `sched_yield` loop
behind a `pwrite` that took 58 to 253 µs where it took 1. The spin is KG-511,
at 0.90 to 0.99 µs of CPU a µs here against the entry's 0.88, and it makes the
pool's cost visible as CPU, not as rate: inside B's cells the commit rate in
the slow seconds against the fast ones is 10 % lower (`c2-b`), 33 % higher
(`c4-b`), 6 % lower (`c8-b`) and 35 % lower (`c4s-b`), no consistent sign, and
the machine had CPUs free (the 8-core reactors average 36 % busy). **That is
a first data point for H6's premise that commits wait flushes out and the rate
does not move with it (S5's to read)**: the wait-out is a
cost in CPU of one reactor in four at 4 and 8 cores and at most 6 to 9 % of
the commit's wait, and the rate follows the device.

**The expectation the pool was built on is not borne out at 4 and 8 cores**:
the order (H4) expected the commit's two spans to leave the A/A spread when
no body is built beside the log's sync, and GE-S3's hard-link arm saw
57 to 81 % lower spans. The real pool's spans are inside the A pair at both,
and the second-long transaction is still there at 8 cores (1,448 ms) and in
`strict` (1,218 ms), and in `relaxed`, with the pool idle, at 2.1 to 2.3 s (a
roll's wait at the sync gate). What differs between the arm and the pool is that the
arm took every body and the pool takes what retirement has given it; whether
the pool's spans would fall with a full pool (and the cost with them) is a
question the counters should have answered and did not.

**Where the next measurement should look is the log's write and not the
sync**: the sync means (646 µs at 4 cores and 2,666 µs at 8) are inside A's range
(514 to 763 µs and 891 to 3,601 µs). If
the slow write is a handed-over file's cold pages, the cost is the pool's own
and a read ahead of the take would remove it (a design to test, not one
built: a 64 MiB read a take, against a write path that needs no read).

## Open for S5

What S5 needs to read the pool's effect and the wait-out, from what this
pass could not: (1) the pool's counts in every sample (printed on every core
beside `wal_roll_*`, or a sampler placed on core 0), so a window says taken
against built per second; (2) the device's reads in `devsample.py`
(`/proc/diskstats` fields 3, 4 and 6) and `fincore` of the pool's files each
second, so a slow second can be set against reads and residency; (3) one
cell with `perf trace -e pwrite64 --duration 0.05` (the binaries have no frame
pointers; the trace needs none) naming the file descriptor and offset of the
slow writes; (4) a B cell with the pool's files read before each take
(`cat` of each `pool-*.body` as it appears), at 4 and 8 cores in `group`,
interleaved with B and A: if the slow seconds go and the wait-out goes with
them, the rate difference between B and that cell, set against the A/A pair of
the same rounds, is what the wait-out costs the rate (H6), and C5 could not
return more than that.

Driver and launcher: `archive/wal-ab-001-s4-v3.6.4-34-gc93ee5bab/launchers/`
(`plan.md`, `s4_run.sh`, `s4_launch.sh`, `prepare.sh`); the analysis scripts
and tables as printed are in the archive's `analysis/`; every cell's raw output
is in the archive (`gcsamples.jsonl.gz`, the device samples, the pool file
counts, the probes, `progress`, `watchdog`).

The archive: `bench/v3.6.4/archive/wal-ab-001-s4-v3.6.4-34-gc93ee5bab/`.
`gesumm.md` there is the rig's summarizer over the 16 cells
(`bench/v3.6.2/archive/ge/gesumm.py`).
