# WAL-AB-001-S5: the pool's slow log write is a cold file - every second whose tail segment was a taken body was slow (41 of 41), and keeping the body in the page cache leaves 1 slow second in 107 where B has 44 in 105, and none of B's CPU excess; the wait-out is 3.6 to 8.9 % of a commit's wait, so H6 is refuted; the rate follows the device (rank correlation -0.96)

[benchmark] Measured 2026-12-03, 18:39 to 18:58 (KST), on `wal-ab-001-s2-wip` for
`instructions/v3.6.0/workorder-wal-ab-001-recycled-segment-body.md` S5,
version `v3.6.4-34-gc93ee5bab` (B, and W: B's binary with a reader beside
it) against `v3.6.4-17-g1c4edbfe8` (A). One pass, 16 cells, two rounds of
four cells at 4 cores and four at 8, every cell its own last run
(`ash_interval_ms = 100`). **The pass is weaker than the order asks in six
ways, each stated where it bites**: (1) two rounds, so a B or W cell has no
repeat and the A/A pair of a group is one pair, 0 to 127 % wide; (2) the
device moved under the pass (the lone syncer's probe reads 53,549, 35,915,
35,878, 11,158 and then 45,305 syncs in 6 s); (3) the pool's counts were read
over the whole window in 4 of the 8 B and W cells (the sampler's session
moves between cores and the counts print on core 0 only), and in the other 4
over 2 to 10 of the 27 lines; (4) **W is a rig's arm and not a build**, an
outside reader that cannot ship; (5) **the slow write's mechanism is shown
by the page cache's contents, the device's reads and an intervention (W), and
not by a trace of the write** (the trace was cut by `plan.md`); (6) **why the
kernel reclaims the log's pages with about 14 GiB free is not established**.

## What the pass says

**1. The pool's slow log write is a cold file, and it is the whole of B's CPU
excess.** In the four B cells 44 of the 105 seconds with a log write were slow
(a second's `flush_write` mean over 10 µs); **every one of the 41 seconds in
which the segment being written was a body the pool had handed over (its
inode seen under a `pool-*.body` name) was slow, and 3 of the 64 other
seconds were slow** (each the second of a roll, which holds writes into both the old and the new segment). The tail and taken rules were written after the cells, and with the side lines moved a second either way the count is 37 to 40 of 39 to 43 ("The direct evidence", below). In those seconds the bytes of the tail in the page cache equal
the bytes already written into it (cached ahead of the write head: median -1
to +1 MiB, against 29 to 32 MiB in the other seconds), the device reads
7.00 MiB/s against 0.25 MiB/s in B's other seconds, in 4 KiB reads at 0.93 to
1.35 a log write. The 11 bodies B took had 0 to 7 MiB of their 64 in the cache
at the last line that showed them (mean 0.9 MiB): the pool hands out its
oldest file (`TakePooled`, `src/wal/file_log_device.cpp:493`, `pool_.front()`), and
a segment first shows under a pool name 5 to 13 segments behind the tail
(median 9) and is taken 1 to 6 s later (B's mean 2.5 s). Every body B took had
lost its pages while still a segment, before it was pooled; that depth alone
makes a body cold is not shown: in `r2c4-b`, the cell whose `kswapd` took
least (91 MiB), the three newest bodies were pooled 5 to 7 segments behind
the tail and read 62 to 64 MiB at their last line (each body's residency
line by line; corrected in review, which read "what makes a body cold is
its age at retirement"). **W**, which keeps
the pool's bodies and the two highest-numbered segments in the cache, has 1
slow second of 107 (B: 44 of 105; A: 1 of 207), a window mean of 1.2 to 3.0 µs
a log write against B's 64.4 to 176.5 µs, a wait-out of 1 to 9 µs a commit
against B's 285 to 989, and server CPU an operation within 2 to 30 µs of A
where B is 212 to 922 µs over. By `plan.md`'s criterion the cold-body
question is **held**.

**2. The wait-out is not a quarter of a commit's wait in any cell, and H6 is
refuted by its first clause.** The wait-out is 4.9, 3.6, 8.9 and 4.0 % of
`commit.wal_flush` in the four B cells (an upper bound: part of the wait-out
is outside any commit) and 0.0 to 0.1 % in the four W cells; against the
reactors' wall time it is 20.1, 11.6, 36.1 and 12.3 % in B. W removes 98.5 % or
more of it (1 to 9 µs against 285 to 989 µs a commit) and W's rate is inside
its group's A interval in 2 groups and above it in 2, never above it in both
rounds at one core count. **Q6's quantity is under a quarter in every pooled
cell at 4 and 8 cores (highest 8.9 %).** Q6 is the operator's; nothing is
marked here.

**3. The rate follows the device, and this pass cannot see an arm's effect on
it.** The same binary, A, ranges 2,181 to 4,129 tps at 4 cores (89 % of the
lowest) and 1,353 to 3,109 tps at 8 (130 %); the rank correlation of the
rate with the device's mean cache flush over the 16 cells is -0.96 (-0.95
over the 8 A cells alone). W is above B in all 4 groups, in both run orders
(+15, +35, +95, +24 %), by amounts the A/A spread at the core count covers
in 3 of 4 groups (`r2c4`'s +95 % is over the 4-core A spread, 89 %; corrected
in review, which read "by amounts the A/A spread covers").

**4. The kernel's `kswapd` took 91 to 889 MiB of file pages in every cell's
26 s window with 13.5 to 14.1 GiB of memory free, and the log's own segment
files lost cached bytes equal to 51 to 66 % of what it took** (their net fall
between successive side lines, so a lower bound on what reclaim took from
them; not read from `vmstat`, see below the kernel's table). Why it runs with
that much free is not established (below).

**5. H5 is not held where the counts exist** (built is 30, 80, 67 and 40 % of
built plus taken in the four cells with a full window of counts) and the
other four cells have 2 to 10 lines; the files' own evidence (a segment's
inode seen under a pool name) puts the share of bodies not taken at 11 to
86 % in all 8. **R8**: by the counters the pool held 4 bodies (the cap) and
overflowed once in one cell (`r2c4-b`), and `refused` was 0 in every line that
has them; in the four thin cells the counters stop 2 to 26 s before the
window's end, and the files show 3 pool bodies at once inside `r1c4-b`'s
window and 4 at once after the window's end in `r1c4-b`, `r1c4-w` and
`r2c4-w`, where the counters were not read.

**6. The second-long transaction is still there** in B (1,093 to 1,513 ms
slowest) and at 8 cores in W (1,383, 1,474 ms), and **absent at 4 cores in
W** (549, 611 ms) in both rounds, where A's slowest are 595, 1,411, 1,423 and
1,439 ms; log syncs of 262 ms and over are 4, 6, 5, 5 in B against 7 to 10 in
A. No window had every body taken (highest: 8 of 9 segments).

## Stamp

| item | value |
|---|---|
| Executed | 2026-12-03 09:39:21 to 09:58:39 UTC (18:39:21 to 18:58:39 KST), 1,158 s of the 1,380 s the pass was allowed (`progress`); none of the 16 cells cut. Before it, two smoke cells (29 s and 31 s, 8 s windows, W at 4 cores; the second, 09:37:35 to 09:38:06 UTC, 18:37:35 to 18:38:06 KST, is kept under `smoke/`; the first used a reader that warmed every file and is not kept) and a no-server cache probe; the stage's time is 60 s + 1,158 s = 1,218 s of the 1,500 s budget |
| Lock | `mlock measure`; asked 09:39:21 UTC (`lock-asked.txt`), the pass began 09:39:21 UTC (`progress`): waited 0 s at the clock's one-second resolution |
| Worktree / branch | `wal-ab-001-s2-wip` (`/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip`), HEAD `115604c5a` (`v3.6.4-38-g115604c5a`), no tracked file modified when this file was written (`git status` lists only this file and its archive, both untracked; corrected in review, which read "`git status` empty") |
| B | `c93ee5bab`, `git describe --tags` = `v3.6.4-34-gc93ee5bab`; `-DCMAKE_BUILD_TYPE=Release -DKDS_WAL_SEGMENT_POOL=ON` (`-O3 -DNDEBUG`, no frame pointers); segment format 3 and the body pool of S3 |
| W | **B's binary** (same sha256) and, beside the server, `launchers/s5side.py` with `warm = 1`: five times a second `posix_fadvise(WILLNEED)` over every `pool-*.body` and the two highest-numbered `wal-*.log` files, and once a second a whole read of each of those found short of its size in the cache (`fincore`). It runs on CPUs 16-23 with the harness, never the server's. **A rig's arm, not a build** |
| A | `1c4edbfe8` (`v3.6.4-17-g1c4edbfe8`), the order's opening commit; `Release`, `-O3 -DNDEBUG`; segment format 2, no pool code |
| **Confound** | **B and W differ from A by 17 commits, so by more than the pool** (S4's file names it: S2's format 3, the identity and the open's scrub marker). S4's `c1-b` and `c4r-b` carried format 3 with the pool off or idle and their CPU an operation was A's; this pass adds that W, which is B's binary, has A's CPU an operation again |
| Binary provenance | S4's copies, unmoved: `~/bench-runs/wal-ab-001/s4/bin-a/kds_server` sha256 `59297125261455a1d0a8b1f501694bf4de7cb03a59475c9afdcb804bc0a90199` and `bin-b/kds_server` sha256 `8295aab12fd1810e2aa17768bdd135b7b8cf5859e2b50c3bb43a0379bfc5a104` (both re-hashed when this file was written and equal to each cell's own `binaries.txt`; both copies' mtime 2026-12-03 03:43:09 EST = 08:43:09 UTC = 17:43:09 KST, the copying; the sources' mtimes, from S4's file: A 01:53:01 EST, B 03:32:07 EST). **B's binary is 5 min 59 s older than commit `c93ee5bab` (03:38:06 EST)** (S4's finding, unchanged here): no file under `src/`, `include/`, `CMakeLists.txt` or `tools/` differs between `c93ee5bab` and HEAD `115604c5a` (`git diff --stat` empty), and the tree at the time of the build was not hashed, so that B is `c93ee5bab`'s code is read from the stage's record and not proved here. `eqbench` sha256 `cda601dd8c6d539d150cea23bcca07df1a090af8bb196c60c6f058c24a6b6e7e` in both. Hashes: `archive/.../binaries-sha256.txt` |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`, each cell's `device.txt`), on `nvme0n1` (Sandisk Optimus 5100 500GB, from S4's file); data file, log and the pool in one fresh directory a cell under `~/bench-runs/wal-ab-001/s5/run/<cell>/data`. Not tmpfs |
| Host | Intel Core Ultra 7 270K Plus, 24 logical CPUs (P cores 0-7, E cores 8-23), 32 GiB (`MemTotal`), Linux 7.3.6, governor `performance`; the server on CPUs `0..cores-1`, the harness and every reader on 16-23 (`archive/ge/cell.sh`, unmodified) |
| Server config | `cores` 4 and 8, `durability = group`, `buffer_pool_frames = 262144`, `ash_interval_ms = 100`, `log_level = warn`; a fresh server and fresh directory a cell (each cell's `kds.conf`) |
| Cell | eqbench scenario 5, `--seed 1`, 8 warehouses, 32 terminals, 50 alone operations a kind, 10 s warm-up, 30 s mix (`bench/v3.6.2/archive/ge/cell.sh <run> <tag> <bin> <cores> 32 8 group 30`, from `launchers/s5_run.sh`). Groups of four cells, the lone syncer's probe before each: round 1 `r1c4` and `r1c8` in the order A, B, W, A; round 2 `r2c4` and `r2c8` in the order A, W, B, A. A table is the mix's timed window, deltas between its first and last 1 Hz sample inside it (28 samples, 27 s). **Every ratio takes its numerator and its denominator over those same two samples** (a commit from the spans' own `commits` row; the instance's `contention_*` tallies, which sum every core, from `sys.meta`); where a figure is the harness's, over the whole 30 s mix, it says so. The side reader's tables use its own 1 Hz lines inside the window (27 lines, 26 s). Row count: **not swept** (rule 9's 200, 1K and 10K were not run: the cell is GE's fixed scenario of 8 warehouses; this pass varies the arm and the core count) |
| Samples | 1 Hz `sys.commit_wait_spans`, the span histogram, `sys.meta`, every server thread's schedstat (`gesample.py`); the block device's row of `/proc/diskstats` (`devsample.py`); and `s5side.py`'s 1 Hz line: the pool's counts (from a session that was on core 0), every `wal_dir` file as [name, inode, size, bytes in the page cache], the device's reads, `/proc/vmstat` reclaim counts and `/proc/meminfo` |
| Code state | no source changed in this stage; the suite was not executed (no build input changed) |
| Cut by `plan.md` before the first cell | 1 and 2 cores, `strict` and `relaxed` (S4 has one round of each); a third round; a trace of the slow writes by descriptor and offset (`perf trace`, `strace`); a `perf` cell. The time gate cut nothing; the probe waited once (before `r2c8`: 11,158 syncs, then 45,305 after 75 s) |
| PostgreSQL floor | not measured for this shape (an A/B between two KDS binaries has no twin) |

The pass's rules were written before any cell ran
(`archive/.../launchers/plan.md`); each question below is read by them and by
nothing seen after. The analysis scripts, `analysis/`, print every table here.

## The device, per group

The lone syncer's probe (GF's `s1_probe.sh`, 6 s) before each group; the
`r2c8` group's first probe read under the 33,000 threshold and the launcher
waited 75 s and probed again.

| before | at (UTC) | syncs in 6 s | of 8.2 ms and over | the device's cache flush, mean | the device's write, mean |
|---|---|---|---|---|---|
| r1c4 | 09:39:27 | 53,549 syncs | 164 syncs | 106 µs | 1,297 µs |
| r1c8 | 09:43:29 | 35,915 syncs | 243 syncs | 161 µs | 8,611 µs |
| r2c4 | 09:48:16 | 35,878 syncs | 241 syncs | 162 µs | 11,421 µs |
| r2c8 (first) | 09:52:57 | 11,158 syncs | 263 syncs | 534 µs | 81,773 µs |
| r2c8 (after the 75 s wait) | 09:54:19 | 45,305 syncs | 233 syncs | 127 µs | 3,223 µs |

**The device was not one device across the pass.** Inside a group the probe
is taken once, before the first cell, so the later cells ran on whatever the
cells before them left. What each cell's device did (`devsample.py`, the
window; the device's reads are the side reader's, over its own window, so
they include W's reader):

| cell | arm | device writes | bytes the device wrote | a device write, mean | cache flushes | a cache flush, mean | the device flushing | the device with I/O in flight | device reads (side reader, same window) | bytes the device read | a device read, mean |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 4,898 writes/s | 87.2 MiB/s | 8,019 µs | 1,747 flushes/s | 372 µs | 65.0 % of the time | 90.6 % of the time | 14 reads/s | 0.2 MiB/s | 830 µs |
| r1c4-b | B | 4,197 writes/s | 55.2 MiB/s | 6,203 µs | 1,539 flushes/s | 494 µs | 76.1 % of the time | 93.7 % of the time | 1,442 reads/s | 5.7 MiB/s | 241 µs |
| r1c4-w | W | 4,292 writes/s | 61.7 MiB/s | 7,425 µs | 1,487 flushes/s | 513 µs | 76.3 % of the time | 91.3 % of the time | 45 reads/s | 16.1 MiB/s | 726 µs |
| r1c4-a2 | A | 2,684 writes/s | 59.3 MiB/s | 15,120 µs | 784 flushes/s | 807 µs | 63.2 % of the time | 95.1 % of the time | 10 reads/s | 0.2 MiB/s | 1,588 µs |
| r1c8-a1 | A | 1,421 writes/s | 37.8 MiB/s | 47,936 µs | 223 flushes/s | 2,980 µs | 66.5 % of the time | 98.6 % of the time | 11 reads/s | 0.1 MiB/s | 1,089 µs |
| r1c8-b | B | 1,638 writes/s | 36.3 MiB/s | 38,017 µs | 300 flushes/s | 2,358 µs | 70.8 % of the time | 98.4 % of the time | 226 reads/s | 0.9 MiB/s | 673 µs |
| r1c8-w | W | 1,953 writes/s | 39.9 MiB/s | 28,142 µs | 471 flushes/s | 1,513 µs | 71.3 % of the time | 97.8 % of the time | 21 reads/s | 5.1 MiB/s | 1,442 µs |
| r1c8-a2 | A | 1,482 writes/s | 37.6 MiB/s | 48,621 µs | 256 flushes/s | 2,605 µs | 66.8 % of the time | 98.4 % of the time | 11 reads/s | 0.1 MiB/s | 1,649 µs |
| r2c4-a1 | A | 2,396 writes/s | 49.9 MiB/s | 23,084 µs | 658 flushes/s | 970 µs | 63.8 % of the time | 95.8 % of the time | 13 reads/s | 0.1 MiB/s | 2,020 µs |
| r2c4-w | W | 2,958 writes/s | 46.9 MiB/s | 12,705 µs | 914 flushes/s | 846 µs | 77.3 % of the time | 94.1 % of the time | 30 reads/s | 13.2 MiB/s | 1,280 µs |
| r2c4-b | B | 2,008 writes/s | 31.6 MiB/s | 16,915 µs | 547 flushes/s | 1,502 µs | 82.1 % of the time | 98.1 % of the time | 1,144 reads/s | 4.5 MiB/s | 467 µs |
| r2c4-a2 | A | 2,230 writes/s | 47.4 MiB/s | 22,891 µs | 659 flushes/s | 980 µs | 64.6 % of the time | 95.7 % of the time | 7 reads/s | 0.1 MiB/s | 4,080 µs |
| r2c8-a1 | A | 3,495 writes/s | 70.0 MiB/s | 11,825 µs | 1,113 flushes/s | 631 µs | 70.2 % of the time | 95.6 % of the time | 12 reads/s | 0.2 MiB/s | 1,804 µs |
| r2c8-w | W | 2,572 writes/s | 48.9 MiB/s | 15,474 µs | 735 flushes/s | 998 µs | 73.4 % of the time | 96.6 % of the time | 27 reads/s | 7.5 MiB/s | 1,826 µs |
| r2c8-b | B | 1,796 writes/s | 40.6 MiB/s | 27,826 µs | 388 flushes/s | 1,932 µs | 75.0 % of the time | 98.2 % of the time | 243 reads/s | 1.0 MiB/s | 614 µs |
| r2c8-a2 | A | 1,479 writes/s | 37.7 MiB/s | 37,666 µs | 294 flushes/s | 2,106 µs | 62.0 % of the time | 98.3 % of the time | 6 reads/s | 0.1 MiB/s | 1,946 µs |

W's reader is the one arm that moves the device's read column: 5.1 to
16.1 MiB/s in 21 to 45 reads/s (whole-file reads) against A's 0.1 to
0.2 MiB/s, and B's 0.9 to 5.7 MiB/s in 226 to 1,442 reads/s (the 4 KiB reads
of the cold log). W's own reads therefore compete with the log on the device,
and W's device cache flush is not longer than B's in 3 of 4 groups (513 µs
against 494; 1,513 against 2,358; 846 against 1,502; 998 against 1,932).

Host load, per cell (`host.txt`: `/proc/loadavg`, and `pgrep -a -f
"cc1plus|cmake --build|ctest|kds_tests"`, which found no build or test process
at the start or the end of any cell). The load average carries the cell's own
server, harness and readers (load average 0.65 to 3.34 at a cell's start or end).

| cell | began (UTC) | load average at the start (1, 5, 15 min) | at the end | build or test process listed |
|---|---|---|---|---|
| r1c4-a1 | 09:39:27 | 0.65, 0.51, 0.77 | 2.74, 1.09, 0.96 | no build or test process / no build or test process |
| r1c4-b | 09:40:24 | 2.74, 1.09, 0.96 | 3.34, 1.50, 1.10 | no build or test process / no build or test process |
| r1c4-w | 09:41:21 | 3.34, 1.50, 1.10 | 2.90, 1.73, 1.21 | no build or test process / no build or test process |
| r1c4-a2 | 09:42:22 | 2.90, 1.73, 1.21 | 3.16, 1.98, 1.33 | no build or test process / no build or test process |
| r1c8-a1 | 09:43:29 | 2.76, 1.93, 1.32 | 2.55, 2.04, 1.40 | no build or test process / no build or test process |
| r1c8-b | 09:44:39 | 2.55, 2.04, 1.40 | 2.81, 2.17, 1.49 | no build or test process / no build or test process |
| r1c8-w | 09:45:41 | 2.81, 2.17, 1.49 | 2.64, 2.22, 1.55 | no build or test process / no build or test process |
| r1c8-a2 | 09:46:50 | 2.64, 2.22, 1.55 | 2.58, 2.31, 1.64 | no build or test process / no build or test process |
| r2c4-a1 | 09:48:16 | 2.53, 2.31, 1.64 | 2.40, 2.27, 1.68 | no build or test process / no build or test process |
| r2c4-w | 09:49:34 | 2.40, 2.27, 1.68 | 2.10, 2.19, 1.70 | no build or test process / no build or test process |
| r2c4-b | 09:50:38 | 2.10, 2.19, 1.70 | 2.92, 2.35, 1.78 | no build or test process / no build or test process |
| r2c4-a2 | 09:51:41 | 2.92, 2.35, 1.78 | 2.94, 2.42, 1.84 | no build or test process / no build or test process |
| r2c8-a1 | 09:54:19 | 0.98, 1.88, 1.70 | 2.65, 2.14, 1.80 | no build or test process / no build or test process |
| r2c8-w | 09:55:15 | 2.65, 2.14, 1.80 | 2.53, 2.17, 1.84 | no build or test process / no build or test process |
| r2c8-b | 09:56:14 | 2.53, 2.17, 1.84 | 3.12, 2.37, 1.93 | no build or test process / no build or test process |
| r2c8-a2 | 09:57:22 | 3.12, 2.37, 1.93 | 2.79, 2.41, 1.98 | no build or test process / no build or test process |

## Rate and latency

Every cell, by group. A rate is `tps`; latencies are the mix's per-operation
latency (the eqbench transaction mixes), `p0` the fastest, `max` the slowest
of the cell; server CPU is the harness's reading of the whole process over the
mix.

| cell | arm | cores | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | operations (whole mix) | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 4 cores | 4,129 tps | 0.10 ms | 1.68 ms | 3.90 ms | 16.58 ms | 37.44 ms | 594.78 ms | 348 µs | 125,760 operations | 0 failed | 5 of 5 checks |
| r1c4-b | B | 4 cores | 3,377 tps | 0.11 ms | 1.81 ms | 4.63 ms | 21.45 ms | 64.74 ms | 1092.56 ms | 559 µs | 101,338 operations | 0 failed | 5 of 5 checks |
| r1c4-w | W | 4 cores | 3,899 tps | 0.10 ms | 1.73 ms | 4.01 ms | 19.72 ms | 41.67 ms | 611.10 ms | 350 µs | 117,007 operations | 0 failed | 5 of 5 checks |
| r1c4-a2 | A | 4 cores | 2,553 tps | 0.09 ms | 1.88 ms | 4.90 ms | 24.92 ms | 84.92 ms | 1410.81 ms | 348 µs | 76,606 operations | 0 failed | 5 of 5 checks |
| r1c8-a1 | A | 8 cores | 1,353 tps | 0.12 ms | 8.33 ms | 14.60 ms | 54.39 ms | 190.14 ms | 1716.65 ms | 584 µs | 40,616 operations | 0 failed | 5 of 5 checks |
| r1c8-b | B | 8 cores | 1,438 tps | 0.10 ms | 8.05 ms | 14.12 ms | 54.77 ms | 158.23 ms | 1513.15 ms | 1,338 µs | 43,170 operations | 0 failed | 5 of 5 checks |
| r1c8-w | W | 8 cores | 1,942 tps | 0.09 ms | 2.69 ms | 10.59 ms | 43.93 ms | 158.64 ms | 1383.23 ms | 618 µs | 58,256 operations | 0 failed | 5 of 5 checks |
| r1c8-a2 | A | 8 cores | 1,411 tps | 0.09 ms | 6.50 ms | 14.52 ms | 46.79 ms | 118.81 ms | 1732.50 ms | 592 µs | 42,361 operations | 0 failed | 5 of 5 checks |
| r2c4-a1 | A | 4 cores | 2,181 tps | 0.10 ms | 1.95 ms | 8.05 ms | 31.67 ms | 97.37 ms | 1423.30 ms | 353 µs | 65,429 operations | 0 failed | 5 of 5 checks |
| r2c4-w | W | 4 cores | 2,975 tps | 0.11 ms | 2.00 ms | 5.37 ms | 26.78 ms | 74.84 ms | 549.11 ms | 364 µs | 89,294 operations | 0 failed | 5 of 5 checks |
| r2c4-b | B | 4 cores | 1,524 tps | 0.10 ms | 4.45 ms | 14.43 ms | 56.24 ms | 175.70 ms | 1354.92 ms | 1,276 µs | 45,741 operations | 0 failed | 5 of 5 checks |
| r2c4-a2 | A | 4 cores | 2,187 tps | 0.10 ms | 2.11 ms | 5.90 ms | 33.44 ms | 105.30 ms | 1439.08 ms | 355 µs | 65,622 operations | 0 failed | 5 of 5 checks |
| r2c8-a1 | A | 8 cores | 3,109 tps | 0.11 ms | 1.85 ms | 4.46 ms | 20.95 ms | 78.86 ms | 1104.81 ms | 615 µs | 93,318 operations | 0 failed | 5 of 5 checks |
| r2c8-w | W | 8 cores | 2,339 tps | 0.10 ms | 1.97 ms | 5.47 ms | 34.70 ms | 94.54 ms | 1473.92 ms | 619 µs | 70,180 operations | 0 failed | 5 of 5 checks |
| r2c8-b | B | 8 cores | 1,881 tps | 0.09 ms | 3.40 ms | 9.14 ms | 44.49 ms | 123.68 ms | 1494.74 ms | 1,216 µs | 56,481 operations | 0 failed | 5 of 5 checks |
| r2c8-a2 | A | 8 cores | 1,372 tps | 0.12 ms | 3.96 ms | 14.47 ms | 50.75 ms | 287.50 ms | 1726.33 ms | 598 µs | 41,180 operations | 0 failed | 5 of 5 checks |

Each group's A cells against B and W (the spread this pass measured, from two
runs a group; **no claim is made inside an interval**):

| group | cores | A (first) | A (last) | A/A interval | width, of the lower | B | B against the interval | W | W against the interval | W against B |
|---|---|---|---|---|---|---|---|---|---|---|
| r1c4 | 4 cores | 4,129 tps | 2,553 tps | 2,553 to 4,129 tps | 62 % | 3,377 tps | inside | 3,899 tps | inside | +15 % |
| r1c8 | 8 cores | 1,353 tps | 1,411 tps | 1,353 to 1,411 tps | 4 % | 1,438 tps | above by 27 tps (2 % over the high end) | 1,942 tps | above by 530 tps (38 % over the high end) | +35 % |
| r2c4 | 4 cores | 2,181 tps | 2,187 tps | 2,181 to 2,187 tps | 0 % | 1,524 tps | below by 657 tps (30 % under the low end) | 2,975 tps | above by 789 tps (36 % over the high end) | +95 % |
| r2c8 | 8 cores | 3,109 tps | 1,372 tps | 1,372 to 3,109 tps | 127 % | 1,881 tps | inside | 2,339 tps | inside | +24 % |

The same four A cells by core count, the interval that matters for a rate
read across rounds:

| cores | A rates (in cell order) | lowest | highest | spread, of the lowest | B cells | W cells |
|---|---|---|---|---|---|---|
| 4 cores | r1c4-a1 4,129, r1c4-a2 2,553, r2c4-a1 2,181, r2c4-a2 2,187 | 2,181 tps | 4,129 tps | 89 % | r1c4-b 3,377 tps, r2c4-b 1,524 tps | r1c4-w 3,899 tps, r2c4-w 2,975 tps |
| 8 cores | r1c8-a1 1,353, r1c8-a2 1,411, r2c8-a1 3,109, r2c8-a2 1,372 | 1,353 tps | 3,109 tps | 130 % | r1c8-b 1,438 tps, r2c8-b 1,881 tps | r1c8-w 1,942 tps, r2c8-w 2,339 tps |

**What the rate says, and does not.** W is above B in all four groups and in
both run orders (+15, +35, +95, +24 %). Against the group's A interval W is
inside it where the interval is 62 % and 127 % wide, and above it, by 38 % and
36 % of the high end, where the interval is 4 % and 0.3 % wide; across the
four A cells at one core count the spread is 89 % (4 cores) and 130 % (8
cores), which is larger than W's 36 and 38 % over the two narrow pairs. B is inside
two intervals, 2 % above one (27 tps) and 30 % below one (r2c4). **No arm's
rate is read as a gain or a loss from this pass.** The round-2 4-core pair
agrees to 6 tps and B sits 30 % under it while W, run just before B in the
same group, sits 36 % over it; the device's cache flush in that group is 846
µs (W), 970 and 980 µs (A) and 1,502 µs (B).

**The tail.** The order's one-line purpose names "the second-long transaction
gone at two cores and above". Slowest transaction of the cell, `max`:
B 1,093, 1,513, 1,355 and 1,495 ms; W 611, 1,383, 549 and 1,474 ms; A 595 to
1,732 ms (595, 1,411, 1,423, 1,439 at 4 cores; 1,717, 1,732, 1,105, 1,726 at 8).
W has no second-long transaction at 4 cores in either round (611 and 549 ms)
and has one at 8 (1,383 and 1,474 ms); B has one in every cell; A has one in
7 of 8, and its 595 ms is the 4-core cell run first of the pass. One number a
cell and two rounds: a floor for the tail is not available.

## What orders the rate

Every cell ranked by rate (the harness's, over the whole 30 s mix), with the
device's mean cache flush in the window (27 s). **The device's cache flush
orders the 16 cells nearly as the rate does**: Spearman -0.96 over all 16,
-0.93 over the eight 4-core and over the eight 8-core cells, -0.95 over the 8
A cells alone (one binary, so only the device and the time vary) and -0.90
over the 8 B and W cells. With the rate taken over the same two samples as
the flush (the window's commits over its 27 s, recomputed in review) it is
-0.96 over all 16, -0.88 at 4 cores, -0.98 at 8, -1.00 over the A cells and
-0.86 over B and W. A rank correlation over cells on one device names an
association and not a cause, and the two are not independent: the engine's
own log and data syncs are among the flushes whose mean it takes.

| rank by rate | cell | arm | cores | rate | the device's cache flush, mean | device writes a second | the device flushing | log sync, mean (device time) | probe before the group, syncs in 6 s |
|---|---|---|---|---|---|---|---|---|---|
| 1 | r1c4-a1 | A | 4 cores | 4,129 tps | 372 µs | 4,898 writes/s | 65.0 % | 565 µs | 53,549 syncs |
| 2 | r1c4-w | W | 4 cores | 3,899 tps | 513 µs | 4,292 writes/s | 76.3 % | 678 µs | 53,549 syncs |
| 3 | r1c4-b | B | 4 cores | 3,377 tps | 494 µs | 4,197 writes/s | 76.1 % | 647 µs | 53,549 syncs |
| 4 | r2c8-a1 | A | 8 cores | 3,109 tps | 631 µs | 3,495 writes/s | 70.2 % | 869 µs | 45,305 syncs |
| 5 | r2c4-w | W | 4 cores | 2,975 tps | 846 µs | 2,958 writes/s | 77.3 % | 1,068 µs | 35,878 syncs |
| 6 | r1c4-a2 | A | 4 cores | 2,553 tps | 807 µs | 2,684 writes/s | 63.2 % | 1,255 µs | 53,549 syncs |
| 7 | r2c8-w | W | 8 cores | 2,339 tps | 998 µs | 2,572 writes/s | 73.4 % | 1,348 µs | 45,305 syncs |
| 8 | r2c4-a2 | A | 4 cores | 2,187 tps | 980 µs | 2,230 writes/s | 64.6 % | 1,539 µs | 35,878 syncs |
| 9 | r2c4-a1 | A | 4 cores | 2,181 tps | 970 µs | 2,396 writes/s | 63.8 % | 1,521 µs | 35,878 syncs |
| 10 | r1c8-w | W | 8 cores | 1,942 tps | 1,513 µs | 1,953 writes/s | 71.3 % | 2,070 µs | 35,915 syncs |
| 11 | r2c8-b | B | 8 cores | 1,881 tps | 1,932 µs | 1,796 writes/s | 75.0 % | 2,670 µs | 45,305 syncs |
| 12 | r2c4-b | B | 4 cores | 1,524 tps | 1,502 µs | 2,008 writes/s | 82.1 % | 1,927 µs | 35,878 syncs |
| 13 | r1c8-b | B | 8 cores | 1,438 tps | 2,358 µs | 1,638 writes/s | 70.8 % | 3,474 µs | 35,915 syncs |
| 14 | r1c8-a2 | A | 8 cores | 1,411 tps | 2,605 µs | 1,482 writes/s | 66.8 % | 4,154 µs | 35,915 syncs |
| 15 | r2c8-a2 | A | 8 cores | 1,372 tps | 2,106 µs | 1,479 writes/s | 62.0 % | 3,605 µs | 45,305 syncs |
| 16 | r1c8-a1 | A | 8 cores | 1,353 tps | 2,980 µs | 1,421 writes/s | 66.5 % | 4,779 µs | 35,915 syncs |

The device's cache flushes a second correlate +0.99 with the rate and that is
no bound: more commits ask for more flushes. The mean flush is a bound's
candidate: with the device flushing 62 to 82 % of the time and I/O in flight
91 to 99 % of it (table above), the log's sync and the data file's share one
queue. Two A cells at 8 cores, one binary, are 1,353 tps at a 2,980 µs flush
and 3,109 tps at a 631 µs one. What this names is "the rate is bound by the
device's flush path, as an association inside a window the engine's own load
also shapes"; it does not separate the device from the load, and the lone
syncer's probe before a group does not predict the group's order (the 45,305
syncs before `r2c8` precede its cells at 3,109 and 1,372 tps).

## The cold body

**A second is slow when its `flush_write` mean is over 10 µs** (`plan.md`; the
log write is the `pwrite` of the staged bytes). B's slow seconds, W's and A's,
by cell, with the device's reads in them:

| cell | arm | seconds in the window | seconds with a log write | **slow seconds (mean over 10 µs)** | window `flush_write` mean | mean in the slow seconds | mean in the other seconds | device reads a second, slow seconds | device reads a second, other seconds | MiB read a second, slow seconds | MiB read a second, other seconds |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 27 s | 27 s | **0 s** | 1.3 µs | - | 1.34 µs | - | 14 reads/s | - | 0.21 MiB/s |
| r1c4-b | B | 27 s | 27 s | **14 s** | 64.4 µs | 110.6 µs | 1.33 µs | 2,538 reads/s | 152 reads/s | 9.94 MiB/s | 0.71 MiB/s |
| r1c4-w | W | 27 s | 27 s | **0 s** | 1.3 µs | - | 1.32 µs | - | 46 reads/s | - | 16.90 MiB/s |
| r1c4-a2 | A | 27 s | 26 s | **0 s** | 1.1 µs | - | 1.15 µs | - | 9 reads/s | - | 0.14 MiB/s |
| r1c8-a1 | A | 27 s | 25 s | **0 s** | 1.1 µs | - | 1.11 µs | - | 11 reads/s | - | 0.12 MiB/s |
| r1c8-b | B | 27 s | 25 s | **6 s** | 70.9 µs | 354.2 µs | 1.12 µs | 1,056 reads/s | 7 reads/s | 4.17 MiB/s | 0.08 MiB/s |
| r1c8-w | W | 27 s | 26 s | **0 s** | 1.2 µs | - | 1.18 µs | - | 23 reads/s | - | 6.07 MiB/s |
| r1c8-a2 | A | 27 s | 25 s | **0 s** | 1.1 µs | - | 1.13 µs | - | 12 reads/s | - | 0.11 MiB/s |
| r2c4-a1 | A | 27 s | 25 s | **0 s** | 1.3 µs | - | 1.27 µs | - | 14 reads/s | - | 0.15 MiB/s |
| r2c4-w | W | 27 s | 27 s | **0 s** | 1.2 µs | - | 1.22 µs | - | 30 reads/s | - | 12.73 MiB/s |
| r2c4-b | B | 27 s | 27 s | **19 s** | 176.5 µs | 254.0 µs | 0.91 µs | 1,568 reads/s | 48 reads/s | 6.13 MiB/s | 0.22 MiB/s |
| r2c4-a2 | A | 27 s | 26 s | **0 s** | 1.2 µs | - | 1.23 µs | - | 7 reads/s | - | 0.10 MiB/s |
| r2c8-a1 | A | 27 s | 27 s | **1 s** | 1.9 µs | 11.3 µs | 1.34 µs | 0 reads/s | 12 reads/s | 0.00 MiB/s | 0.22 MiB/s |
| r2c8-w | W | 27 s | 27 s | **1 s** | 3.0 µs | 42.6 µs | 1.37 µs | 50 reads/s | 25 reads/s | 24.81 MiB/s | 6.57 MiB/s |
| r2c8-b | B | 27 s | 26 s | **5 s** | 84.6 µs | 481.0 µs | 1.09 µs | 1,407 reads/s | 12 reads/s | 5.49 MiB/s | 0.12 MiB/s |
| r2c8-a2 | A | 27 s | 26 s | **0 s** | 1.2 µs | - | 1.17 µs | - | 7 reads/s | - | 0.09 MiB/s |

By group, the plan's two clauses for W:

| group | cores | B slow seconds | W slow seconds | W under a quarter of B's | B window `flush_write` mean | W window `flush_write` mean (under 10 µs) | A cells' slow seconds (first, last) |
|---|---|---|---|---|---|---|---|
| r1c4 | 4 cores | 14 s | 0 s | yes | 64.4 µs | 1.3 µs | 0 s, 0 s |
| r1c8 | 8 cores | 6 s | 0 s | yes | 70.9 µs | 1.2 µs | 0 s, 0 s |
| r2c4 | 4 cores | 19 s | 0 s | yes | 176.5 µs | 1.2 µs | 0 s, 0 s |
| r2c8 | 8 cores | 5 s | 1 s | yes | 84.6 µs | 3.0 µs | 1 s, 0 s |

**The direct evidence.** The tail is the highest-numbered `wal-*.log` (not
`.tmp`) in the side line of that second (the last one when two fall in it;
checked against `wal_append_lsn`: segment number = floor(lsn / 64 MiB)). Bytes
written into the segment are the log's LSN less the segment's start,
interpolated to the line's time; "cached ahead of the head" is the tail's
bytes in the page cache less those. **A taken inode** is one seen under a
`pool-*.body` name in an earlier or the same line of the cell: a wider rule
(any earlier name) calls 1 to 2 segments of an A cell taken, which has no
pool, because xfs reuses inode numbers (`analysis/explore_inodes.py` and
`explore2.py` print both), and a take inside one sampling second is missed, so
taken counts are a lower bound.

| cell | arm | seconds with a tail line | slow, tail a taken inode | slow, tail not taken | other, tail a taken inode | other, tail not taken | slow seconds, tail short of 64 MiB in cache | other seconds, tail short of 64 MiB in cache | cached ahead of the write head, median (MiB): slow seconds | : other seconds, tail taken | : other seconds, tail not taken |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 27 s | 0 s | 0 s | 0 s | 27 s | 0 of 0 s | 0 of 27 s | - | - | 32 MiB |
| r1c4-b | B | 27 s | 13 s | 1 s | 0 s | 13 s | 12 of 14 s | 0 of 13 s | 1 MiB | - | 32 MiB |
| r1c4-w | W | 27 s | 0 s | 0 s | 18 s | 9 s | 0 of 0 s | 0 of 27 s | - | 30 MiB | 34 MiB |
| r1c4-a2 | A | 26 s | 0 s | 0 s | 0 s | 26 s | 0 of 0 s | 0 of 26 s | - | - | 29 MiB |
| r1c8-a1 | A | 25 s | 0 s | 0 s | 0 s | 25 s | 0 of 0 s | 0 of 25 s | - | - | 32 MiB |
| r1c8-b | B | 25 s | 5 s | 1 s | 0 s | 19 s | 5 of 6 s | 0 of 19 s | -1 MiB | - | 32 MiB |
| r1c8-w | W | 26 s | 0 s | 0 s | 6 s | 20 s | 0 of 0 s | 0 of 26 s | - | 23 MiB | 30 MiB |
| r1c8-a2 | A | 25 s | 0 s | 0 s | 0 s | 25 s | 0 of 0 s | 0 of 25 s | - | - | 35 MiB |
| r2c4-a1 | A | 25 s | 0 s | 0 s | 0 s | 25 s | 0 of 0 s | 0 of 25 s | - | - | 36 MiB |
| r2c4-w | W | 27 s | 0 s | 0 s | 22 s | 5 s | 0 of 0 s | 0 of 27 s | - | 38 MiB | 20 MiB |
| r2c4-b | B | 27 s | 18 s | 1 s | 0 s | 8 s | 18 of 19 s | 0 of 8 s | -0 MiB | - | 29 MiB |
| r2c4-a2 | A | 26 s | 0 s | 0 s | 0 s | 26 s | 0 of 0 s | 0 of 26 s | - | - | 32 MiB |
| r2c8-a1 | A | 27 s | 0 s | 1 s | 0 s | 26 s | 0 of 1 s | 0 of 26 s | 36 MiB | - | 35 MiB |
| r2c8-w | W | 27 s | 0 s | 1 s | 1 s | 25 s | 0 of 1 s | 0 of 26 s | 14 MiB | 54 MiB | 31 MiB |
| r2c8-b | B | 26 s | 5 s | 0 s | 0 s | 21 s | 5 of 5 s | 0 of 21 s | 0 MiB | - | 32 MiB |
| r2c8-a2 | A | 26 s | 0 s | 0 s | 0 s | 26 s | 0 of 0 s | 0 of 26 s | - | - | 31 MiB |

Over the eight B and W cells: slow and taken 41 s, slow and not taken 4 s,
other and taken 47 s, other and not taken 120 s. By arm: **B** 41 / 3 / 0 / 61
(all 41 taken-tail seconds slow; 3 of 64 other seconds slow, each the second
of a roll), **W** 0 / 1 / 47 / 59 (47 taken-tail seconds, all fast), **A** 0 /
1 / 0 / 206. A's one slow second is `r2c8-a1` second 23 (11.3 µs, no read),
W's `r2c8-w` second 21 (42.6 µs, the second in which W's reader read 24.8 MiB;
not explained). In B's taken seconds the cached bytes **ahead of the write
head are 0** (median -1, 0, 0 and 1 MiB a cell): the body was out of the page
cache when taken and each page enters it as the head reaches it. In W the same
seconds have 23 to 54 MiB cached ahead.

**The alignment.** The two samplers stamp one clock (`time.time()` on the
host, before each reads); a cell's side line falls 0.37 to 0.40 s or 0.58 to
0.60 s after the second's opening `gcsamples` line, the same phase through
the cell, so the tail is read in the middle of the second it is set against.
Moved by a whole second (recomputed in review, not printed by `analysis/`),
B's count is 40 of 43 taken-tail seconds slow with every side line one second
later and 37 of 39 one second earlier; the misses sit at the edge of a run of
slow seconds, where a roll falls inside the second. **The 41 of 41 is the
count at the alignment the analysis chose; at one second either side it is
37 to 40 of 39 to 43.** The tail rule, the taken rule and this alignment are
the analysis's (`analysis/t3_cold.py`), written after the cells ran;
`plan.md` fixes the slow-second line and the cold-body criterion, not them.

Second by second, one group's three arms (`r2c4`; the listing for every cell
is in `analysis/tables/persecond-<cell>.txt`):

| second | r2c4-a1: log write, mean | tail, MiB in cache | tail taken | device reads | r2c4-b: log write, mean | tail, MiB in cache | tail taken | device reads | r2c4-w: log write, mean | tail, MiB in cache | tail taken | device reads |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0.8 µs | 64 MiB (segment 8) | no | 0 reads | 683.2 µs (slow) | 2 MiB (segment 8) | yes | 789 reads | 0.9 µs | 64 MiB (segment 8) | yes | 0 reads |
| 2 | 1.0 µs | 64 MiB (segment 8) | no | 39 reads | 398.0 µs (slow) | 13 MiB (segment 8) | yes | 1677 reads | 1.0 µs | 64 MiB (segment 8) | yes | 80 reads |
| 3 | 1.0 µs | 64 MiB (segment 8) | no | 25 reads | 277.4 µs (slow) | 24 MiB (segment 8) | yes | 1850 reads | 1.1 µs | 64 MiB (segment 8) | yes | 47 reads |
| 4 | no log write | 64 MiB (segment 8) | no | 0 reads | 120.2 µs (slow) | 35 MiB (segment 8) | yes | 2124 reads | 1.0 µs | 64 MiB (segment 8) | yes | 0 reads |
| 5 | 1.2 µs | 64 MiB (segment 8) | no | 0 reads | 271.2 µs (slow) | 49 MiB (segment 8) | yes | 2188 reads | 0.9 µs | 64 MiB (segment 9) | yes | 25 reads |
| 6 | 0.7 µs | 64 MiB (segment 8) | no | 0 reads | 262.1 µs (slow) | 64 MiB (segment 8) | yes | 1941 reads | 0.8 µs | 64 MiB (segment 9) | yes | 15 reads |
| 7 | 1.3 µs | 64 MiB (segment 9) | no | 0 reads | 242.6 µs (slow) | 12 MiB (segment 9) | yes | 2015 reads | 1.1 µs | 64 MiB (segment 9) | yes | 79 reads |
| 8 | 1.2 µs | 64 MiB (segment 9) | no | 54 reads | 190.7 µs (slow) | 24 MiB (segment 9) | yes | 1972 reads | 1.1 µs | 64 MiB (segment 9) | yes | 48 reads |
| 9 | 1.1 µs | 64 MiB (segment 9) | no | 35 reads | 289.0 µs (slow) | 34 MiB (segment 9) | yes | 1600 reads | 1.3 µs | 64 MiB (segment 10) | no | 0 reads |
| 10 | 1.1 µs | 64 MiB (segment 9) | no | 0 reads | 758.9 µs (slow) | 41 MiB (segment 9) | yes | 1019 reads | 1.4 µs | 64 MiB (segment 10) | no | 12 reads |
| 11 | 0.9 µs | 64 MiB (segment 9) | no | 0 reads | 654.4 µs (slow) | 47 MiB (segment 9) | yes | 1020 reads | 0.7 µs | 64 MiB (segment 10) | no | 7 reads |
| 12 | 1.1 µs | 64 MiB (segment 9) | no | 0 reads | 310.3 µs (slow) | 59 MiB (segment 9) | yes | 1491 reads | 1.0 µs | 64 MiB (segment 10) | no | 75 reads |
| 13 | 1.1 µs | 64 MiB (segment 10) | no | 0 reads | 331.4 µs (slow) | 6 MiB (segment 10) | yes | 2055 reads | 1.1 µs | 64 MiB (segment 10) | no | 46 reads |
| 14 | 1.2 µs | 64 MiB (segment 10) | no | 0 reads | 117.6 µs (slow) | 20 MiB (segment 10) | yes | 2163 reads | 0.7 µs | 64 MiB (segment 11) | yes | 0 reads |
| 15 | no log write | 64 MiB (segment 10) | no | 0 reads | 284.1 µs (slow) | 30 MiB (segment 10) | yes | 1166 reads | 1.1 µs | 64 MiB (segment 11) | yes | 0 reads |
| 16 | 1.2 µs | 64 MiB (segment 10) | no | 0 reads | 346.0 µs (slow) | 33 MiB (segment 10) | yes | 708 reads | 1.4 µs | 64 MiB (segment 12) | yes | 80 reads |
| 17 | 1.4 µs | 64 MiB (segment 11) | no | 0 reads | 408.5 µs (slow) | 44 MiB (segment 10) | yes | 1629 reads | 1.4 µs | 64 MiB (segment 12) | yes | 48 reads |
| 18 | 1.3 µs | 64 MiB (segment 11) | no | 0 reads | 291.2 µs (slow) | 58 MiB (segment 10) | yes | 1753 reads | 1.4 µs | 64 MiB (segment 13) | yes | 0 reads |
| 19 | 1.6 µs | 64 MiB (segment 11) | no | 39 reads | 27.0 µs (slow) | 64 MiB (segment 11) | no | 627 reads | 1.4 µs | 64 MiB (segment 13) | yes | 0 reads |
| 20 | 1.4 µs | 64 MiB (segment 12) | no | 26 reads | 0.8 µs | 64 MiB (segment 11) | no | 0 reads | 1.6 µs | 64 MiB (segment 13) | yes | 0 reads |
| 21 | 1.1 µs | 64 MiB (segment 12) | no | 0 reads | 0.9 µs | 64 MiB (segment 11) | no | 0 reads | 1.3 µs | 64 MiB (segment 14) | yes | 133 reads |
| 22 | 1.3 µs | 64 MiB (segment 12) | no | 0 reads | 1.1 µs | 64 MiB (segment 11) | no | 27 reads | 1.4 µs | 64 MiB (segment 14) | yes | 81 reads |
| 23 | 1.3 µs | 64 MiB (segment 12) | no | 0 reads | 0.6 µs | 64 MiB (segment 11) | no | 39 reads | 1.4 µs | 64 MiB (segment 14) | yes | 0 reads |
| 24 | 1.3 µs | 64 MiB (segment 13) | no | 0 reads | 1.1 µs | 64 MiB (segment 12) | no | 2 reads | 1.5 µs | 64 MiB (segment 15) | yes | 0 reads |
| 25 | 1.4 µs | 64 MiB (segment 13) | no | 73 reads | 0.8 µs | 64 MiB (segment 12) | no | 0 reads | 1.6 µs | 64 MiB (segment 15) | yes | 0 reads |
| 26 | 0.9 µs | 64 MiB (segment 13) | no | 48 reads | 0.8 µs | 64 MiB (segment 12) | no | 0 reads | 0.9 µs | 64 MiB (segment 15) | yes | 0 reads |
| 27 | 1.5 µs | 64 MiB (segment 14) | no | 0 reads | 1.3 µs | 64 MiB (segment 12) | no | 315 reads | 1.0 µs | 64 MiB (segment 16) | yes | 27 reads |

**Reads in B's slow seconds.** Per cell, from the side reader's disk counters
interpolated to the second's ends:

| cell | slow seconds | log writes in them | device reads in them | reads per log write | MiB read in them | a read, mean (device time, `/proc/diskstats`) | a log write, mean in them | other seconds: reads per log write |
|---|---|---|---|---|---|---|---|---|
| r1c4-b | 14 s | 38,237 writes | 35,530 reads | 0.93 reads a write | 139.2 MiB | 238 µs | 110.6 µs | 0.070 reads a write |
| r1c8-b | 6 s | 4,697 writes | 6,333 reads | 1.35 reads a write | 25.0 MiB | 639 µs | 354.2 µs | 0.007 reads a write |
| r2c4-b | 19 s | 22,899 writes | 29,797 reads | 1.30 reads a write | 116.4 MiB | 470 µs | 254.0 µs | 0.038 reads a write |
| r2c8-b | 5 s | 5,274 writes | 7,034 reads | 1.33 reads a write | 27.5 MiB | 582 µs | 481.0 µs | 0.010 reads a write |

The device's reads are 4 KiB each (25.0 MiB over 6,333 reads), about one a log
write in the slow seconds (0.93 to 1.35) against 0.007 to 0.070 a log write in
B's other seconds. The reads are not all blocking: a slow second's write mean
(110.6, 354.2, 254.0, 481.0 µs) is below the device's read mean (238, 639, 470,
582 µs) in all four cells, so some reads (read-ahead is the candidate; not
traced) do not wait inside a write. That the first write into an uncached
page reads it first is therefore **the reading the data supports, and the
intervention, not a trace, is its test**: with the body cached by an outside
reader (W) the slow seconds go.

**The pool's bodies as the cache holds them.** For each `pool-*.body`, the
bytes in the page cache at the last line that shows it:

| cell | arm | pool bodies seen | cached at the last sighting: 64 MiB (full) | 1 to 63 MiB | 0 MiB | seen once only | last-sighting MiB, in order | taken after (inode seen again as a segment) | gone (not seen again) |
|---|---|---|---|---|---|---|---|---|---|
| r1c4-b | B | 4 bodies | 0 bodies | 1 bodies | 3 bodies | 1 bodies | 0 0 0 3 MiB | 4 bodies | 0 bodies |
| r1c4-w | W | 8 bodies | 5 bodies | 3 bodies | 0 bodies | 3 bodies | 1 64 5 64 64 6 64 64 MiB | 7 bodies | 1 bodies |
| r1c8-b | B | 1 bodies | 0 bodies | 0 bodies | 1 bodies | 0 bodies | 0 MiB | 1 bodies | 0 bodies |
| r1c8-w | W | 2 bodies | 1 bodies | 1 bodies | 0 bodies | 1 bodies | 64 1 MiB | 2 bodies | 0 bodies |
| r2c4-w | W | 8 bodies | 6 bodies | 2 bodies | 0 bodies | 2 bodies | 64 1 64 64 64 64 9 64 MiB | 8 bodies | 0 bodies |
| r2c4-b | B | 7 bodies | 2 bodies | 2 bodies | 3 bodies | 0 bodies | 0 0 0 7 62 64 64 MiB | 4 bodies | 3 bodies |
| r2c8-w | W | 3 bodies | 3 bodies | 0 bodies | 0 bodies | 0 bodies | 64 64 64 MiB | 1 bodies | 2 bodies |
| r2c8-b | B | 2 bodies | 0 bodies | 0 bodies | 2 bodies | 1 bodies | 0 0 MiB | 2 bodies | 0 bodies |

Lines after the window's end are left out (the stop's own checkpoint pools
bodies there). Over the cells: B, 14 bodies, 2 at 64 MiB, 3 at 1 to 63 MiB, 9 at 0 (mean
14.3 MiB); W, 21 bodies, 15 at 64 MiB, 6 at 1 to 63 MiB, none at 0 (mean 46.8
MiB). **Split by what became of them** ("gone": not seen as a segment again by
the window's end):

| cell | arm | body (inode) | last sighting: MiB of 64 in the cache | outcome | the first segment name it took |
|---|---|---|---|---|---|
| r1c4-b | B | pool-0-0.body (784344274) | 0 MiB | taken | wal-0-10.log.tmp |
| r1c4-b | B | pool-0-1.body (784344275) | 0 MiB | taken | wal-0-13.log.tmp |
| r1c4-b | B | pool-0-2.body (784344276) | 0 MiB | taken | wal-0-14.log.tmp |
| r1c4-b | B | pool-0-3.body (784344277) | 3 MiB | taken | wal-0-15.log.tmp |
| r1c4-w | W | pool-0-1.body (48250203) | 1 MiB | taken | wal-0-10.log.tmp |
| r1c4-w | W | pool-0-2.body (48250204) | 64 MiB | taken | wal-0-12.log.tmp |
| r1c4-w | W | pool-0-3.body (48250205) | 5 MiB | taken | wal-0-14.log.tmp |
| r1c4-w | W | pool-0-4.body (48250207) | 64 MiB | taken | wal-0-15.log.tmp |
| r1c4-w | W | pool-0-5.body (48250208) | 64 MiB | taken | wal-0-16.log.tmp |
| r1c4-w | W | pool-0-6.body (48250209) | 6 MiB | taken | wal-0-18.log |
| r1c4-w | W | pool-0-7.body (48250210) | 64 MiB | taken | wal-0-19.log.tmp |
| r1c4-w | W | pool-0-8.body (48247670) | 64 MiB | gone | - |
| r1c8-b | B | pool-0-0.body (85988516) | 0 MiB | taken | wal-0-12.log.tmp |
| r1c8-w | W | pool-0-0.body (444639483) | 64 MiB | taken | wal-0-13.log.tmp |
| r1c8-w | W | pool-0-1.body (444639484) | 1 MiB | taken | wal-0-14.log.tmp |
| r2c4-w | W | pool-0-0.body (633357040) | 64 MiB | taken | wal-0-8.log.tmp |
| r2c4-w | W | pool-0-1.body (633357041) | 1 MiB | taken | wal-0-9.log.tmp |
| r2c4-w | W | pool-0-2.body (633357042) | 64 MiB | taken | wal-0-11.log.tmp |
| r2c4-w | W | pool-0-3.body (633357043) | 64 MiB | taken | wal-0-12.log.tmp |
| r2c4-w | W | pool-0-4.body (633357044) | 64 MiB | taken | wal-0-13.log.tmp |
| r2c4-w | W | pool-0-5.body (633357045) | 64 MiB | taken | wal-0-14.log.tmp |
| r2c4-w | W | pool-0-6.body (633357046) | 9 MiB | taken | wal-0-15.log.tmp |
| r2c4-w | W | pool-0-7.body (633357047) | 64 MiB | taken | wal-0-16.log.tmp |
| r2c4-b | B | pool-0-0.body (991977383) | 0 MiB | taken | wal-0-8.log.tmp |
| r2c4-b | B | pool-0-1.body (991977384) | 0 MiB | taken | wal-0-9.log.tmp |
| r2c4-b | B | pool-0-2.body (991977385) | 0 MiB | taken | wal-0-10.log.tmp |
| r2c4-b | B | pool-0-3.body (991977386) | 7 MiB | taken | wal-0-13.log.tmp |
| r2c4-b | B | pool-0-4.body (991977387) | 62 MiB | gone | - |
| r2c4-b | B | pool-0-5.body (991977388) | 64 MiB | gone | - |
| r2c4-b | B | pool-0-6.body (991977389) | 64 MiB | gone | - |
| r2c8-w | W | pool-0-0.body (402675561) | 64 MiB | taken | wal-0-15.log.tmp |
| r2c8-w | W | pool-0-1.body (402675565) | 64 MiB | gone | - |
| r2c8-w | W | pool-0-2.body (402675566) | 64 MiB | gone | - |
| r2c8-b | B | pool-0-0.body (702558404) | 0 MiB | taken | wal-0-13.log.tmp |
| r2c8-b | B | pool-0-1.body (702558405) | 0 MiB | taken | wal-0-14.log.tmp |

The B bodies that were taken (11) read 0, 0, 0, 3, 0, 0, 0, 0, 7, 0 and 0 MiB (mean
0.9 MiB) at their last line; the 3 not taken read 62, 64 and 64 MiB, the warm
ones having entered the pool last, behind the oldest, which the pool serves
first (`pool_.front()`). The W bodies taken (18) read 64 MiB in 12 and 1 to 9 MiB
in 6 (taken within a second of appearing, their read begun) and none of those 6
made a slow second.

**How old a body is when it enters the pool**: the segments behind the tail
at the first line that shows a segment under a pool name
(the script reads N of `pool-0-N.body` as the segment number; in the code N
is the pool's serial, `PoolFileName(core_id_, serial + tried++)`, and it
equals the segment number in every body here only because every retirement
from segment 0 on was pooled - checked in review against each inode's earlier
`wal-0-N.log` name), and the seconds from that line to the first line that
shows the inode as a segment again (a take):

| cell | arm | bodies first seen under a pool name | segments behind the tail at the first sighting | seconds from the first sighting to the first line showing it as a segment (taken) |
|---|---|---|---|---|
| r1c4-b | B | 4 bodies | 9, 9, 10, 11 segments | 1 s, 2 s, 3 s, 6 s |
| r1c4-w | W | 8 bodies | 6, 8, 9, 9, 10, 10, 10, 11 segments | 1 s, 1 s, 1 s, 2 s, 2 s, 2 s, 2 s, 4 s |
| r1c8-b | B | 1 bodies | 11 segments | 2 s |
| r1c8-w | W | 2 bodies | 12, 12 segments | 1 s, 2 s |
| r2c4-w | W | 8 bodies | 6, 7, 7, 7, 7, 7, 7, 8 segments | 1 s, 1 s, 2 s, 2 s, 2 s, 3 s, 3 s, 4 s |
| r2c4-b | B | 7 bodies | 5, 6, 6, 6, 7, 7, 8 segments | 2 s, 2 s, 3 s, 3 s |
| r2c8-w | W | 3 bodies | 12, 13, 13 segments | 4 s |
| r2c8-b | B | 2 bodies | 12, 12 segments | 1 s, 3 s |

B: 14 bodies, 5 to 12 segments behind (median 8.5; corrected in review from
9, the script's upper middle of an even count), 11 of them followed by a
sighting as a segment 1 to 6 s later (mean 2.5 s); W: 21 bodies, 6 to 13 behind
(median 9), 19 so followed after 1 to 4 s (mean 2.1 s) (the first episode of
each inode; an inode can be retired twice in a cell).

## What the kernel does with the log's pages

| cell | arm | side lines in the window | window (s) | pages kswapd took (`pgsteal_kswapd`) | = bytes | pages kswapd scanned | direct reclaim (pages stolen) | file pages refaulted | MemFree at the first line | at the last line | lowest MemFree in the window | segment files' cache dropped (bytes, files present in two successive lines) | that, as a share of what kswapd took |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 27 lines | 26 s | 227,676 pages | 889 MiB | 227,895 pages | 0 pages | 43 pages | 13.97 GiB | 13.79 GiB | 13.79 GiB | 547 MiB | 62 % |
| r1c4-b | B | 27 lines | 26 s | 94,075 pages | 367 MiB | 94,103 pages | 0 pages | 0 pages | 13.99 GiB | 13.52 GiB | 13.52 GiB | 198 MiB | 54 % |
| r1c4-w | W | 27 lines | 26 s | 202,995 pages | 793 MiB | 203,191 pages | 0 pages | 105,728 pages | 14.07 GiB | 13.81 GiB | 13.81 GiB | 521 MiB | 66 % |
| r1c4-a2 | A | 27 lines | 26 s | 177,692 pages | 694 MiB | 178,111 pages | 0 pages | 6 pages | 13.98 GiB | 13.94 GiB | 13.92 GiB | 400 MiB | 58 % |
| r1c8-a1 | A | 27 lines | 26 s | 133,927 pages | 523 MiB | 134,102 pages | 0 pages | 0 pages | 13.96 GiB | 13.98 GiB | 13.89 GiB | 294 MiB | 56 % |
| r1c8-b | B | 27 lines | 26 s | 112,585 pages | 440 MiB | 112,591 pages | 0 pages | 0 pages | 13.95 GiB | 13.93 GiB | 13.91 GiB | 243 MiB | 55 % |
| r1c8-w | W | 27 lines | 26 s | 133,980 pages | 523 MiB | 134,446 pages | 0 pages | 32,768 pages | 13.99 GiB | 13.92 GiB | 13.88 GiB | 318 MiB | 61 % |
| r1c8-a2 | A | 27 lines | 26 s | 111,111 pages | 434 MiB | 111,264 pages | 0 pages | 0 pages | 14.05 GiB | 14.02 GiB | 13.98 GiB | 232 MiB | 53 % |
| r2c4-a1 | A | 27 lines | 26 s | 131,480 pages | 514 MiB | 131,784 pages | 0 pages | 0 pages | 14.10 GiB | 14.06 GiB | 13.98 GiB | 280 MiB | 55 % |
| r2c4-w | W | 27 lines | 26 s | 157,227 pages | 614 MiB | 157,492 pages | 0 pages | 87,042 pages | 14.00 GiB | 13.89 GiB | 13.86 GiB | 354 MiB | 58 % |
| r2c4-b | B | 27 lines | 26 s | 23,224 pages | 91 MiB | 23,368 pages | 0 pages | 0 pages | 14.03 GiB | 13.74 GiB | 13.68 GiB | 58 MiB | 64 % |
| r2c4-a2 | A | 27 lines | 26 s | 111,120 pages | 434 MiB | 111,269 pages | 0 pages | 0 pages | 13.99 GiB | 13.97 GiB | 13.89 GiB | 228 MiB | 53 % |
| r2c8-a1 | A | 27 lines | 26 s | 224,067 pages | 875 MiB | 224,714 pages | 0 pages | 0 pages | 13.98 GiB | 13.89 GiB | 13.85 GiB | 532 MiB | 61 % |
| r2c8-w | W | 27 lines | 26 s | 202,082 pages | 789 MiB | 202,312 pages | 0 pages | 49,152 pages | 13.96 GiB | 13.96 GiB | 13.88 GiB | 491 MiB | 62 % |
| r2c8-b | B | 27 lines | 26 s | 66,891 pages | 261 MiB | 66,935 pages | 0 pages | 0 pages | 14.08 GiB | 13.82 GiB | 13.82 GiB | 158 MiB | 60 % |
| r2c8-a2 | A | 27 lines | 26 s | 111,180 pages | 434 MiB | 111,322 pages | 0 pages | 0 pages | 14.06 GiB | 14.01 GiB | 13.93 GiB | 221 MiB | 51 % |

The last two columns are not read from `vmstat`: they sum, over each pair of
successive side lines, each file's fall in cached bytes where the same name
and inode are in both, and set that against `pgsteal_kswapd`'s delta (the
host's, every process's pages) between the window's first and last line. The
sum is net of pages brought back inside the same second (the write head, W's
reader) and misses a file renamed between two lines, so it is a lower bound
on what reclaim took from the log's files; that the reclaimer was `kswapd`
rests on direct reclaim being 0 and no call in the engine dropping a page
(below). (Corrected in review: the summary read "51 to 66 % of what it took
was the log's own segment files".)

Per arm over the windows: A 1,228,253 pages (4,798 MiB over 208 s, 23.1
MiB/s), B 296,775 pages (1,159 MiB over 104 s, 11.1 MiB/s), W 696,284 pages
(2,720 MiB over 104 s, 26.1 MiB/s); the log segment files' cache losses
(files present in two successive lines) are 57 %, 57 % and 62 % of what
`kswapd` took. A roll came every 3.8 s in A, 4.3 s in B and 3.4 s in W (segments first seen as a
`.log` in the same side lines, 55, 24 and 31 of them), so the stolen per roll is
87, 48 and 88 MiB. **Direct reclaim took 0 pages in every cell, MemFree stayed at 13.5 to
14.1 GiB, and W's own reads refault pages the kernel had just taken** (105,728,
32,768, 87,042 and 49,152 file pages; 0 to 43 in A and B).

How much of a segment is in the cache by how far behind the tail it is, over
the windows (mean share of its 64 MiB, in segment-seconds):

| segments behind the tail (0 = the highest-numbered `wal-*.log`) | A: mean share in cache (segment-seconds) | B | W |
|---|---|---|---|
| 0 segments | 100 % (216 segment-seconds) | 81 % (108 segment-seconds) | 100 % (108 segment-seconds) |
| 1 segments | 100 % (216 segment-seconds) | 100 % (108 segment-seconds) | 100 % (108 segment-seconds) |
| 2 segments | 100 % (216 segment-seconds) | 100 % (108 segment-seconds) | 99 % (108 segment-seconds) |
| 3 segments | 89 % (216 segment-seconds) | 97 % (108 segment-seconds) | 84 % (108 segment-seconds) |
| 4 segments | 57 % (216 segment-seconds) | 82 % (107 segment-seconds) | 55 % (108 segment-seconds) |
| 5 segments | 33 % (200 segment-seconds) | 69 % (103 segment-seconds) | 36 % (108 segment-seconds) |
| 6 segments | 27 % (175 segment-seconds) | 48 % (102 segment-seconds) | 26 % (107 segment-seconds) |
| 7 segments | 19 % (157 segment-seconds) | 38 % (92 segment-seconds) | 18 % (99 segment-seconds) |

A segment keeps all of its pages while it is the tail and 2 segments behind
it, 89 % at 3, 57 % at 4 and 33 % at 5 in A. B keeps more of the deep ones (82
% at 4, 69 % at 5); it makes fewer rolls (one in 4.3 s against 3.8 s) and
`kswapd` takes 11 MiB/s from the cache where it takes 23 in A, which is the
candidate reason (inferred, not tested). **The tail row of B is 81 %
because a taken tail is, by the second above, cached only as far as it is
written.** The same by seconds since the segment stopped being the tail is in
`analysis/tables/age.md` (A: 100 % to 6 s, 91 % at 6 to 9 s, 75 % at 9 to 12 s,
57 % at 12 to 18 s, 26 % beyond). **A segment first shows under a pool name 5 to 13 segments behind the tail
(median 9, 14 bodies in B, 21 in W), where the cache holds 18 to 38 % of a
segment at depth 7 in the table above, and it is taken 2.5 s later on the mean.**
By each body's own lines, every body B took had fallen to 0 to 7 MiB while
still a segment, 2 to 35 s before it was pooled, often in one step from
64 MiB; `r2c4-b`'s three newest bodies, pooled at depths 5 to 7, kept 62 to
64 MiB for about 40 s, so depth sets the odds and not the outcome.

**Why `kswapd` runs with about 14 GiB free is not established.** What was
ruled out, and how:

| candidate | evidence | read |
|---|---|---|
| the engine drops its own pages | `grep` of `src/` and `include/` for `fadvise`, `madvise`, `sync_file_range`, `O_DIRECT`, `readahead`: the hits are `O_DIRECTORY` flags and three comments, two of them saying `O_DIRECT` is not used (`include/kds/wal/file_log_device.hpp:43`, `include/kds/storage/file_page_device.hpp:36`; the third, `include/kds/sched/io_backend.hpp:15`, is about the data file) | no call exists |
| a memory limit above the server | `memory.max` and `memory.high` read `max` (and `memory.min`, `memory.low` 0) at the session scope, `user@1000.service`, `user-1000.slice` and `user.slice` (`analysis/tables/cgroup_read.txt`, read after the pass from this session's scope, not recorded in the cells) | none seen; **the server's own cgroup was not recorded in the cells** |
| the host being near its watermarks | `MemFree` 13.5 to 14.1 GiB of 32 GiB (`MemTotal`) in every line; `vm.min_free_kbytes` 67,584, `vm.watermark_scale_factor` 10 (so the low watermark is tens of MiB); direct reclaim 0 pages | not memory pressure in the usual sense |
| the pages being unreclaimable by age alone | a 64 MiB file written and fsynced beside the cells, no server, kept all 67,108,864 bytes cached for 15 s idle (`cacheprobe.sh`; **its printed output was not kept in a file, the figure is the stage's record**) | an idle written file is not reclaimed within 15 s |

What would establish it, none run (the pass's budget and the plan's cuts):
(a) `/proc/vmstat`'s `pageoutrun`, `kswapd_low_wmark_hit_quickly`,
`kswapd_high_wmark_hit_quickly` and `compact_*` and `allocstall_*` over a
cell, to see how often kswapd wakes and why it stops (read after the pass,
cumulative since boot: `pageoutrun` 32,331, `compact_stall` 9,146, `thp_fault_alloc`
17,630, `analysis/tables/cgroup_read.txt`); (b) the `vmscan:mm_vmscan_wakeup_kswapd`
tracepoint (it carries the allocation's order and flags) and
`kmem:mm_page_alloc_extfrag`; (c) **a cell with `vm.watermark_boost_factor` at 0**
(it reads 15000, the default, after the pass): a watermark boost, raised when
an allocation steals a page block of another type, wakes `kswapd` and keeps it
reclaiming with plenty free, and fresh 64 MiB bodies written every few seconds
are the allocation that fits; this is **a candidate, not a finding** (and an
unverified one: with about 14 GiB free an order-0 check is met even against a
boosted watermark, so the boost would need a higher-order wake beside it,
which (b) would show); (d) a
cell with transparent huge pages off (`enabled` reads `madvise`; the server
calls no `madvise`, so it is the less likely one); (e) A's own `kswapd` per roll
against B's (87 against 48 MiB a roll above) is consistent with reclaim
tracking the pages the cell allocates and not the pages it frees (two
figures, not a test), which a vmstat/tracepoint cell would test directly.

## Server CPU and the wait-out

| cell | arm | server CPU an operation (harness, whole mix) | the group's A mean | excess over it | log writes (`flush_write`, window) | a log write, mean | thread CPU a commit (window, every thread) | excess thread CPU a commit over the group's A mean | wait-out a commit (window) | excess CPU per µs of wait-out |
|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 348 µs | 348 µs | -0 µs | 85,873 writes | 1.3 µs | 369 µs | +2 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r1c4-b | B | 559 µs | 348 µs | +212 µs | 66,260 writes | 64.4 µs | 652 µs | +285 µs | 285 µs | 1.00 µs/µs |
| r1c4-w | W | 350 µs | 348 µs | +2 µs | 80,756 writes | 1.3 µs | 371 µs | +3 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r1c4-a2 | A | 348 µs | 348 µs | +0 µs | 54,231 writes | 1.1 µs | 366 µs | -2 µs | 2 µs | wait-out under 10 µs a commit: no ratio |
| r1c8-a1 | A | 584 µs | 588 µs | -4 µs | 21,328 writes | 1.1 µs | 613 µs | -4 µs | 2 µs | wait-out under 10 µs a commit: no ratio |
| r1c8-b | B | 1,338 µs | 588 µs | +750 µs | 23,772 writes | 70.9 µs | 1,342 µs | +725 µs | 717 µs | 1.01 µs/µs |
| r1c8-w | W | 618 µs | 588 µs | +30 µs | 31,716 writes | 1.2 µs | 653 µs | +36 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r1c8-a2 | A | 592 µs | 588 µs | +4 µs | 23,125 writes | 1.1 µs | 620 µs | +4 µs | 2 µs | wait-out under 10 µs a commit: no ratio |
| r2c4-a1 | A | 353 µs | 354 µs | -1 µs | 43,114 writes | 1.3 µs | 374 µs | -1 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r2c4-w | W | 364 µs | 354 µs | +10 µs | 61,951 writes | 1.2 µs | 368 µs | -8 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r2c4-b | B | 1,276 µs | 354 µs | +922 µs | 33,000 writes | 176.5 µs | 1,353 µs | +977 µs | 989 µs | 0.99 µs/µs |
| r2c4-a2 | A | 355 µs | 354 µs | +1 µs | 42,694 writes | 1.2 µs | 377 µs | +1 µs | 1 µs | wait-out under 10 µs a commit: no ratio |
| r2c8-a1 | A | 615 µs | 607 µs | +8 µs | 56,304 writes | 1.9 µs | 650 µs | +9 µs | 4 µs | wait-out under 10 µs a commit: no ratio |
| r2c8-w | W | 619 µs | 607 µs | +12 µs | 40,171 writes | 3.0 µs | 660 µs | +19 µs | 9 µs | wait-out under 10 µs a commit: no ratio |
| r2c8-b | B | 1,216 µs | 607 µs | +609 µs | 30,307 writes | 84.6 µs | 1,187 µs | +546 µs | 591 µs | 0.92 µs/µs |
| r2c8-a2 | A | 598 µs | 607 µs | -8 µs | 23,218 writes | 1.2 µs | 632 µs | -9 µs | 1 µs | wait-out under 10 µs a commit: no ratio |

**B's excess CPU is the wait-out, W has none, and the ratio is KG-511's.** The
excess thread CPU a commit over the group's A mean, over the wait-out a
commit, is 1.00, 1.01, 0.99 and 0.92 µs for each µs in the four B cells (the
window, a commit; thread CPU from the schedstat deltas of every server
thread, the wait-out and commits from the same two samples), against KG-511's
fit of 0.88 (0.83 to 0.94) from other cells. W's excess is -8 to +36 µs a
commit with a wait-out of 1 to 9 µs: `r1c8-w` is +36 µs (6 %) and `r2c8-w` +19
µs, above the A cells' own range of -9 to +9 µs, not explained here (the W
reader runs outside the server, so it is not that).

The wait-out's counts, with the share of `commit.wal_flush` and of the
reactors' wall time:

| cell | arm | cores | commits in the window | flush wait-outs (instance) | time in the wait-outs | a wait-out, mean | wait-out a commit | `commit.wal_flush` time (per-core rows summed) | **wait-out share of `commit.wal_flush`** | wait-out share of the reactors' wall time (cores x window) |
|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 4 cores | 101,902 commits | 34,120 wait-outs | 0.08 s | 2 µs | 1 µs | 557.0 s | **0.0 %** | 0.1 % |
| r1c4-b | B | 4 cores | 76,031 commits | 78,578 wait-outs | 21.70 s | 276 µs | 285 µs | 445.1 s | **4.9 %** | 20.1 % |
| r1c4-w | W | 4 cores | 97,698 commits | 37,425 wait-outs | 0.08 s | 2 µs | 1 µs | 592.3 s | **0.0 %** | 0.1 % |
| r1c4-a2 | A | 4 cores | 66,943 commits | 31,550 wait-outs | 0.15 s | 5 µs | 2 µs | 686.5 s | **0.0 %** | 0.1 % |
| r1c8-a1 | A | 8 cores | 32,241 commits | 57,644 wait-outs | 0.05 s | 1 µs | 2 µs | 787.7 s | **0.0 %** | 0.0 % |
| r1c8-b | B | 8 cores | 35,014 commits | 81,942 wait-outs | 25.12 s | 307 µs | 717 µs | 700.9 s | **3.6 %** | 11.6 % |
| r1c8-w | W | 8 cores | 47,016 commits | 72,939 wait-outs | 0.07 s | 1 µs | 1 µs | 737.6 s | **0.0 %** | 0.0 % |
| r1c8-a2 | A | 8 cores | 34,702 commits | 59,335 wait-outs | 0.05 s | 1 µs | 2 µs | 781.1 s | **0.0 %** | 0.0 % |
| r2c4-a1 | A | 4 cores | 52,953 commits | 24,858 wait-outs | 0.06 s | 2 µs | 1 µs | 719.7 s | **0.0 %** | 0.1 % |
| r2c4-w | W | 4 cores | 76,179 commits | 35,515 wait-outs | 0.07 s | 2 µs | 1 µs | 654.0 s | **0.0 %** | 0.1 % |
| r2c4-b | B | 4 cores | 39,414 commits | 77,069 wait-outs | 39.00 s | 506 µs | 989 µs | 436.9 s | **8.9 %** | 36.1 % |
| r2c4-a2 | A | 4 cores | 52,272 commits | 23,871 wait-outs | 0.05 s | 2 µs | 1 µs | 719.7 s | **0.0 %** | 0.0 % |
| r2c8-a1 | A | 8 cores | 79,256 commits | 98,044 wait-outs | 0.30 s | 3 µs | 4 µs | 636.5 s | **0.0 %** | 0.1 % |
| r2c8-w | W | 8 cores | 57,030 commits | 68,953 wait-outs | 0.51 s | 7 µs | 9 µs | 706.4 s | **0.1 %** | 0.2 % |
| r2c8-b | B | 8 cores | 45,087 commits | 107,049 wait-outs | 26.66 s | 249 µs | 591 µs | 673.4 s | **4.0 %** | 12.3 % |
| r2c8-a2 | A | 8 cores | 34,800 commits | 56,470 wait-outs | 0.04 s | 1 µs | 1 µs | 776.6 s | **0.0 %** | 0.0 % |

### Q6's quantity

By `plan.md`: the window's delta of `contention_wal_flush_wait_out_us` over the
window's delta of `commit.wal_flush`'s total in `sys.wait_stats`, **the
per-core rows summed** (the table also carries a core-less total row, equal
to that sum in the checked cells, and S4 excluded it: it is not added twice).
Beside it, the commit's own spans, the other way to the same ratio:

| cell | arm | cores | wait-out time (window, instance) | `commit.wal_flush` time (window, per-core rows) | **share A: wait-out / `commit.wal_flush`** | the commit's spans a commit, `w1`..`w5` summed | wait-out a commit | **share B: wait-out a commit / the commit's spans a commit** | the commit's own `w1`+`w2`+`w5` over the wait-out (the most of the wait-out a commit's own path can hold) | wait-out share of the reactors' wall time | Q6 bar |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-b | B | 4 cores | 21.70 s | 445.1 s | **4.9 %** | 5,854 µs | 285 µs | **4.9 %** | 73 % | 20.1 % | under a quarter |
| r1c4-w | W | 4 cores | 0.08 s | 592.3 s | **0.0 %** | 6,063 µs | 1 µs | **0.0 %** | wait-out under 1 s | 0.1 % | under a quarter |
| r1c8-b | B | 8 cores | 25.12 s | 700.9 s | **3.6 %** | 20,017 µs | 717 µs | **3.6 %** | 36 % | 11.6 % | under a quarter |
| r1c8-w | W | 8 cores | 0.07 s | 737.6 s | **0.0 %** | 15,677 µs | 1 µs | **0.0 %** | wait-out under 1 s | 0.0 % | under a quarter |
| r2c4-w | W | 4 cores | 0.07 s | 654.0 s | **0.0 %** | 8,585 µs | 1 µs | **0.0 %** | wait-out under 1 s | 0.1 % | under a quarter |
| r2c4-b | B | 4 cores | 39.00 s | 436.9 s | **8.9 %** | 11,084 µs | 989 µs | **8.9 %** | 50 % | 36.1 % | under a quarter |
| r2c8-w | W | 8 cores | 0.51 s | 706.4 s | **0.1 %** | 12,386 µs | 9 µs | **0.1 %** | wait-out under 1 s | 0.2 % | under a quarter |
| r2c8-b | B | 8 cores | 26.66 s | 673.4 s | **4.0 %** | 14,935 µs | 591 µs | **4.0 %** | 50 % | 12.3 % | under a quarter |

Both readings agree, and **neither is a quarter**: 3.6 to 8.9 % in the pooled
cells at 4 and 8 cores (4.9 and 8.9 % at 4 cores, 3.6 and 4.0 % at 8) and 0.0 to
0.1 % in W. **It is an upper bound on a commit's share** (S4's caveat): the
tally is the instance's and includes wait-outs met outside a commit, and the
last column is the most of the wait-out that a commit's own `w1`, `w2` and
`w5` could hold (73, 36, 50 and 50 % of it). As a share of the server's time
it is not small: the reactors spend 20.1, 11.6, 36.1 and 12.3 % of their wall
time in `WaitOutFlushInFlight`, a spin (`sched_yield`, KG-511) that costs CPU
and not rate. Q6's bar in the order is "at or above a quarter of a commit's
wait in any pooled cell at 4 or 8 cores"; **this pass puts no cell there**.
The bar and what follows from it are the operator's, and nothing is marked.

## Where a commit waits

The commit's span decomposition (`sys.commit_wait_spans`), per parked commit:
`w3_sync_wait` and `w4_sync` are the durability waits; `w1_drain`, `w2_flush`
and `w5_resume` the rest of the commit's own path (the commit's write, and any
wait-out inside it, is in `w2_flush`). The remaining pieces of a commit's
latency (the socket round trip, the write statements) are not separated in
this pass; `sched.run_queue` and `app.lock_wait` are in the waits table below.

| cell | arm | commits | `w3_sync_wait` + `w4_sync` a commit | `w1_drain` + `w2_flush` + `w5_resume` a commit | log writes a commit |
|---|---|---|---|---|---|
| r1c4-a1 | A | 101,902 commits | 5,401 µs (`w3` 3,476 µs, `w4` 1,925 µs) | 66 µs | 0.84 writes a commit |
| r1c4-b | B | 76,031 commits | 5,644 µs (`w3` 3,738 µs, `w4` 1,906 µs) | 210 µs | 0.87 writes a commit |
| r1c4-w | W | 97,698 commits | 5,986 µs (`w3` 4,285 µs, `w4` 1,701 µs) | 77 µs | 0.83 writes a commit |
| r1c4-a2 | A | 66,943 commits | 10,179 µs (`w3` 5,312 µs, `w4` 4,867 µs) | 76 µs | 0.81 writes a commit |
| r1c8-a1 | A | 32,241 commits | 24,306 µs (`w3` 11,760 µs, `w4` 12,546 µs) | 108 µs | 0.66 writes a commit |
| r1c8-b | B | 35,014 commits | 19,761 µs (`w3` 11,302 µs, `w4` 8,460 µs) | 256 µs | 0.68 writes a commit |
| r1c8-w | W | 47,016 commits | 15,615 µs (`w3` 8,138 µs, `w4` 7,477 µs) | 62 µs | 0.67 writes a commit |
| r1c8-a2 | A | 34,702 commits | 22,431 µs (`w3` 10,627 µs, `w4` 11,804 µs) | 78 µs | 0.67 writes a commit |
| r2c4-a1 | A | 52,953 commits | 13,505 µs (`w3` 7,373 µs, `w4` 6,132 µs) | 86 µs | 0.81 writes a commit |
| r2c4-w | W | 76,179 commits | 8,489 µs (`w3` 5,878 µs, `w4` 2,611 µs) | 96 µs | 0.81 writes a commit |
| r2c4-b | B | 39,414 commits | 10,591 µs (`w3` 5,640 µs, `w4` 4,952 µs) | 492 µs | 0.84 writes a commit |
| r2c4-a2 | A | 52,272 commits | 13,684 µs (`w3` 7,125 µs, `w4` 6,559 µs) | 85 µs | 0.82 writes a commit |
| r2c8-a1 | A | 79,256 commits | 7,977 µs (`w3` 4,888 µs, `w4` 3,089 µs) | 54 µs | 0.71 writes a commit |
| r2c8-w | W | 57,030 commits | 12,308 µs (`w3` 8,038 µs, `w4` 4,270 µs) | 78 µs | 0.70 writes a commit |
| r2c8-b | B | 45,087 commits | 14,641 µs (`w3` 7,816 µs, `w4` 6,825 µs) | 294 µs | 0.67 writes a commit |
| r2c8-a2 | A | 34,800 commits | 22,252 µs (`w3` 10,139 µs, `w4` 12,113 µs) | 65 µs | 0.67 writes a commit |

B's two durability spans are inside the A pair of their group in the 4-core
groups and between A's two at 8 where A's pair is 24,306 and 22,431 (round 1)
and 7,977 and 22,252 µs (round 2); W's are 5,986 and 8,489 µs at 4 cores and
15,615 and 12,308 µs at 8. B's `w1`+`w2`+`w5` is 210, 256, 492 and 294 µs a
commit against 54 to 108 µs in A and 62 to 96 µs in W: **what B adds is the slow
write inside the commit's own flush, and W takes it away**.

### Log syncs by length, and H4's first clause

| cell | arm | log syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | **262 ms and over** | a log sync, mean (device time) | slowest transaction (max) |
|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 45,944 syncs | 44,055 syncs | 898 syncs | 899 syncs | 82 syncs | **10 syncs** | 565 µs | 595 ms |
| r1c4-b | B | 40,325 syncs | 38,241 syncs | 1,021 syncs | 940 syncs | 119 syncs | **4 syncs** | 647 µs | 1093 ms |
| r1c4-w | W | 39,046 syncs | 36,595 syncs | 1,441 syncs | 880 syncs | 127 syncs | **3 syncs** | 678 µs | 611 ms |
| r1c4-a2 | A | 21,079 syncs | 18,998 syncs | 1,204 syncs | 756 syncs | 113 syncs | **8 syncs** | 1,255 µs | 1411 ms |
| r1c8-a1 | A | 5,609 syncs | 4,279 syncs | 430 syncs | 665 syncs | 226 syncs | **9 syncs** | 4,779 µs | 1717 ms |
| r1c8-b | B | 7,642 syncs | 6,225 syncs | 388 syncs | 829 syncs | 194 syncs | **6 syncs** | 3,474 µs | 1513 ms |
| r1c8-w | W | 12,910 syncs | 11,109 syncs | 842 syncs | 752 syncs | 196 syncs | **11 syncs** | 2,070 µs | 1383 ms |
| r1c8-a2 | A | 6,428 syncs | 5,019 syncs | 503 syncs | 736 syncs | 163 syncs | **7 syncs** | 4,154 µs | 1732 ms |
| r2c4-a1 | A | 17,469 syncs | 15,949 syncs | 628 syncs | 709 syncs | 174 syncs | **9 syncs** | 1,521 µs | 1423 ms |
| r2c4-w | W | 24,544 syncs | 22,080 syncs | 1,447 syncs | 812 syncs | 200 syncs | **5 syncs** | 1,068 µs | 549 ms |
| r2c4-b | B | 13,896 syncs | 11,371 syncs | 1,452 syncs | 882 syncs | 186 syncs | **5 syncs** | 1,927 µs | 1355 ms |
| r2c4-a2 | A | 17,204 syncs | 15,781 syncs | 521 syncs | 769 syncs | 124 syncs | **9 syncs** | 1,539 µs | 1439 ms |
| r2c8-a1 | A | 30,120 syncs | 27,520 syncs | 1,690 syncs | 799 syncs | 103 syncs | **8 syncs** | 869 µs | 1105 ms |
| r2c8-w | W | 19,839 syncs | 18,118 syncs | 687 syncs | 847 syncs | 178 syncs | **9 syncs** | 1,348 µs | 1474 ms |
| r2c8-b | B | 9,986 syncs | 7,890 syncs | 1,148 syncs | 734 syncs | 209 syncs | **5 syncs** | 2,670 µs | 1495 ms |
| r2c8-a2 | A | 7,397 syncs | 6,108 syncs | 408 syncs | 718 syncs | 153 syncs | **10 syncs** | 3,605 µs | 1726 ms |

H4's first clause is read "where a B or W window has every body taken". **No
window has**: by the files, the share of the window's rolls whose body was a
taken one is 50, 20, 60 and 17 % in B and 60, 20, 89 and 14 % in W (the highest
8 of 9, `r2c4-w`, whose one built body is segment 10), and
a take inside one second is missed, so these are lower bounds.

| cell | arm | rolls in the window (`wal_rolls`) | segments first seen in the window (files) | of them taken (inode seen under a `pool-*.body` name) | not taken | share taken | window: every body taken? | log syncs of 262 ms and over | the group's A cells (262 ms and over) | slowest transaction | the group's A cells (max) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 11 rolls | 11 segments | 0 bodies | 11 bodies | 0 % | (no pool) | 10 syncs | 10 syncs, 8 syncs | 595 ms | 595 ms, 1411 ms |
| r1c4-b | B | 9 rolls | 8 segments | 4 bodies | 4 bodies | 50 % | no | 4 syncs | 10 syncs, 8 syncs | 1093 ms | 595 ms, 1411 ms |
| r1c4-w | W | 11 rolls | 10 segments | 6 bodies | 4 bodies | 60 % | no | 3 syncs | 10 syncs, 8 syncs | 611 ms | 595 ms, 1411 ms |
| r1c4-a2 | A | 7 rolls | 7 segments | 0 bodies | 7 bodies | 0 % | (no pool) | 8 syncs | 10 syncs, 8 syncs | 1411 ms | 595 ms, 1411 ms |
| r1c8-a1 | A | 4 rolls | 4 segments | 0 bodies | 4 bodies | 0 % | (no pool) | 9 syncs | 9 syncs, 7 syncs | 1717 ms | 1717 ms, 1732 ms |
| r1c8-b | B | 4 rolls | 5 segments | 1 bodies | 4 bodies | 20 % | no | 6 syncs | 9 syncs, 7 syncs | 1513 ms | 1717 ms, 1732 ms |
| r1c8-w | W | 6 rolls | 5 segments | 1 bodies | 4 bodies | 20 % | no | 11 syncs | 9 syncs, 7 syncs | 1383 ms | 1717 ms, 1732 ms |
| r1c8-a2 | A | 4 rolls | 5 segments | 0 bodies | 5 bodies | 0 % | (no pool) | 7 syncs | 9 syncs, 7 syncs | 1732 ms | 1717 ms, 1732 ms |
| r2c4-a1 | A | 6 rolls | 7 segments | 0 bodies | 7 bodies | 0 % | (no pool) | 9 syncs | 9 syncs, 9 syncs | 1423 ms | 1423 ms, 1439 ms |
| r2c4-w | W | 9 rolls | 9 segments | 8 bodies | 1 bodies | 89 % | no | 5 syncs | 9 syncs, 9 syncs | 549 ms | 1423 ms, 1439 ms |
| r2c4-b | B | 5 rolls | 5 segments | 3 bodies | 2 bodies | 60 % | no | 5 syncs | 9 syncs, 9 syncs | 1355 ms | 1423 ms, 1439 ms |
| r2c4-a2 | A | 6 rolls | 6 segments | 0 bodies | 6 bodies | 0 % | (no pool) | 9 syncs | 9 syncs, 9 syncs | 1439 ms | 1423 ms, 1439 ms |
| r2c8-a1 | A | 9 rolls | 10 segments | 0 bodies | 10 bodies | 0 % | (no pool) | 8 syncs | 8 syncs, 10 syncs | 1105 ms | 1105 ms, 1726 ms |
| r2c8-w | W | 7 rolls | 7 segments | 1 bodies | 6 bodies | 14 % | no | 9 syncs | 8 syncs, 10 syncs | 1474 ms | 1105 ms, 1726 ms |
| r2c8-b | B | 5 rolls | 6 segments | 1 bodies | 5 bodies | 17 % | no | 5 syncs | 8 syncs, 10 syncs | 1495 ms | 1105 ms, 1726 ms |
| r2c8-a2 | A | 4 rolls | 5 segments | 0 bodies | 5 bodies | 0 % | (no pool) | 10 syncs | 8 syncs, 10 syncs | 1726 ms | 1105 ms, 1726 ms |

Counts of 262 ms and over, beside A's: B 4, 6, 5 and 5 against 10 and 8, 9
and 7, 9 and 9, 8 and 10 (the group's two A cells), below both A cells in all
four groups; W 3, 11, 5 and 9, below both in 2, above both in 1 and between
in 1. Totals: A 70 over 8 cells (mean 8.75), B 20 over 4 (5.0), W 28 over 4
(7.0). **Counts of 1 to 11 a cell, two rounds: this is the report beside A's
and not a result; it does not re-read S4's verdict.**

## The pool's counts

`wal_pool_*` print on core 0 only; `s5side.py` opens sessions until one reads
`core` 0 and keeps that one, and the placer moves a session, so lines with the
counts are 5 (r1c4-b), 27, 27, 27, 5 (r2c4-w), 27, 10 (r2c8-w) and 2 (r2c8-b)
of the window's 27. The counts over the window, from the lines that have them,
and the cell's last line:

| cell | arm | window lines with the counters (of 27) | window `built` / `taken` (counters, those lines only) | built share (counters) | the cell's last line with counters (whole cell): `built`, `taken`, `pooled`, `refused`, `overflow`, `held` | files' reading: segments first seen in the window / taken | verdict by plan.md |
|---|---|---|---|---|---|---|---|
| r1c4-b | B | 5 lines | 0 built / 1 taken | 0 % | built 10, taken 1, pooled 1, refused 0, overflow 0, held 0 | 8 segments / 4 taken | coverage too thin: 5 lines, 1 body(ies) counted |
| r1c4-w | W | 27 lines | 3 built / 7 taken | 30 % | built 12, taken 9, pooled 10, refused 0, overflow 0, held 1 | 10 segments / 6 taken | not held: built is 30 % of built + taken (3 of 10) |
| r1c8-b | B | 27 lines | 4 built / 1 taken | 80 % | built 13, taken 1, pooled 1, refused 0, overflow 0, held 0 | 5 segments / 1 taken | not held: built is 80 % of built + taken (4 of 5) |
| r1c8-w | W | 27 lines | 4 built / 2 taken | 67 % | built 13, taken 2, pooled 4, refused 0, overflow 0, held 2 | 5 segments / 1 taken | not held: built is 67 % of built + taken (4 of 6) |
| r2c4-w | W | 5 lines | 0 built / 1 taken | 0 % | built 8, taken 2, pooled 2, refused 0, overflow 0, held 0 | 9 segments / 8 taken | coverage too thin: 5 lines, 1 body(ies) counted |
| r2c4-b | B | 27 lines | 2 built / 3 taken | 40 % | built 10, taken 4, pooled 7, refused 0, overflow 1, held 3 | 5 segments / 3 taken | not held: built is 40 % of built + taken (2 of 5) |
| r2c8-w | W | 10 lines | 2 built / 0 taken | 100 % | built 12, taken 0, pooled 0, refused 0, overflow 0, held 0 | 7 segments / 1 taken | coverage too thin: 10 lines, 2 body(ies) counted |
| r2c8-b | B | 2 lines | 0 built / 0 taken | - | built 9, taken 0, pooled 0, refused 0, overflow 0, held 0 | 6 segments / 1 taken | coverage too thin: 2 lines, 0 body(ies) counted |

**H5** ("fewer than one body in ten is built", read as built over built plus
taken in the window): in the four cells with a full window of counts built is
30, 80, 67 and 40 % (13 of 26 bodies together), **not held**; in the other
four the window has 0 to 2 bodies counted and is **too thin to read** (5, 5, 10
and 2 lines). The files' reading, a lower bound on taken, covers all eight and
puts the share not taken at 50, 40, 80, 80, 11, 40, 86 and 83 %: none under
10 % (`r2c4-w` is 1 of 9), and it is at or one below the counters in the four
cells where both exist (`r1c4-w`: counters 7 taken, files 6; `r1c8-b`: 1 and
1; `r1c8-w`: 2 and 1; `r2c4-b`: 3 and 3; corrected in review, which left
`r1c8-w` out and read "agrees").
At 8 cores the pool is close to empty (`held` 0 to 2) and most bodies are built;
at 4 cores half to 89 % are taken. `wal_first_segment` (the oldest segment still
kept) moved 0 to 1 over 4 rolls in `r1c8-b` and 0 to 2 over 6 in `r1c8-w` (retirement
slower than the rolls at 8 cores), and 1 to 9 over 11 in `r1c4-w` and 1 to 8 over 5 in
`r2c4-b` (keeping up at 4).

**R8**, `kMaxPooledBodies`: over every line with the counters in each cell's
whole run, `held` reached 4 (the cap) in `r2c4-b` and overflowed once there
(`wal_pool_overflow` 0 to 1 inside the window); `held` was 3, 2, 1, 1, 1, 0
and 0 in the others and `overflow` 0; `refused` was 0 in every such line. In
the four thin cells the last line with counters is 22 (`r1c4-b`), 23
(`r2c4-w`), 18 (`r2c8-w`) and 26 s (`r2c8-b`) before the window's end, so
their `held` and `overflow` are of those lines only: by the files, `r1c4-b`
had 3 `pool-*.body` files at once 14 s before the window's end (counters:
`held` 1), and `r1c4-b`, `r1c4-w` and `r2c4-w` had 4 at once 2 to 4 s after
it (the stop's checkpoint), where no counter was read (recomputed in review).
**No value is proposed**: by the counters the cap bound once in one cell of
eight, at the shape where the pool is fullest; whether it bound in the thin
cells is not read.

## Waits (last run)

Every cell ran `ash_interval_ms = 100` and is its own last run (no cell's rate
is set beside a run without the sampler). `sys.ash` shares are of the samples
(32 sessions; the sampler never shows `ON_CPU`: a session on a CPU, runnable,
or between statements reads `cpu.on_cpu`, `sys-views.md` §6.7); the exact
figures are eqbench's `sys.wait_stats` deltas over the whole mix, an
operation. No sample was dropped.

| cell | arm | ASH samples | by class | `commit.wal_flush` an operation (exact, whole mix) | `sched.run_queue` an operation | `app.lock_wait` an operation | top events |
|---|---|---|---|---|---|---|---|
| r1c4-a1 | A | 8,565 samples (dropped 0) | Commit 68 %, CPU 24 %, Application 7 %, System I/O 1 % | 4,958 µs | 715 µs | 507 µs | commit.wal_flush 68.5 %, cpu.on_cpu 24.3 %, app.lock_wait 6.5 %, sysio.wal_write 0.6 % |
| r1c4-b | B | 8,672 samples (dropped 0) | Commit 51 %, CPU 37 %, Application 10 %, System I/O 1 % | 4,774 µs | 864 µs | 889 µs | commit.wal_flush 51.3 %, cpu.on_cpu 37.5 %, app.lock_wait 10.4 %, sysio.wal_write 0.7 % |
| r1c4-w | W | 8,499 samples (dropped 0) | Commit 68 %, CPU 24 %, Application 7 %, System I/O 1 % | 5,424 µs | 708 µs | 497 µs | commit.wal_flush 68.4 %, cpu.on_cpu 23.7 %, app.lock_wait 6.9 %, sysio.wal_write 0.7 % |
| r1c4-a2 | A | 8,719 samples (dropped 0) | Commit 81 %, CPU 14 %, Application 4 %, System I/O 1 % | 9,994 µs | 621 µs | 441 µs | commit.wal_flush 81.5 %, cpu.on_cpu 13.8 %, app.lock_wait 3.8 %, sysio.wal_write 0.7 % |
| r1c8-a1 | A | 8,877 samples (dropped 0) | Commit 92 %, CPU 5 %, System I/O 2 %, Application 2 % | 21,351 µs | 283 µs | 377 µs | commit.wal_flush 91.9 %, cpu.on_cpu 5.0 %, app.lock_wait 1.6 %, sysio.wal_write 1.3 % |
| r1c8-b | B | 8,776 samples (dropped 0) | Commit 80 %, CPU 14 %, Application 4 %, System I/O 2 % | 17,739 µs | 397 µs | 811 µs | commit.wal_flush 80.2 %, cpu.on_cpu 14.4 %, app.lock_wait 3.9 %, sysio.wal_write 1.1 % |
| r1c8-w | W | 8,636 samples (dropped 0) | Commit 86 %, CPU 9 %, Application 3 %, System I/O 2 % | 13,909 µs | 334 µs | 432 µs | commit.wal_flush 85.6 %, cpu.on_cpu 9.5 %, app.lock_wait 3.2 %, sysio.wal_write 1.5 % |
| r1c8-a2 | A | 8,837 samples (dropped 0) | Commit 92 %, CPU 5 %, System I/O 2 %, Application 2 % | 20,370 µs | 281 µs | 375 µs | commit.wal_flush 92.2 %, cpu.on_cpu 4.8 %, app.lock_wait 1.5 %, sysio.wal_write 1.2 % |
| r2c4-a1 | A | 8,816 samples (dropped 0) | Commit 85 %, CPU 10 %, Application 3 %, System I/O 1 % | 12,090 µs | 626 µs | 468 µs | commit.wal_flush 85.2 %, cpu.on_cpu 10.5 %, app.lock_wait 3.1 %, sysio.wal_write 1.0 % |
| r2c4-w | W | 8,692 samples (dropped 0) | Commit 78 %, CPU 17 %, Application 4 %, System I/O 1 % | 7,990 µs | 667 µs | 472 µs | commit.wal_flush 77.9 %, cpu.on_cpu 16.6 %, app.lock_wait 4.3 %, sysio.wal_write 0.9 % |
| r2c4-b | B | 8,913 samples (dropped 0) | Commit 52 %, CPU 36 %, Application 10 %, System I/O 1 % | 10,668 µs | 1,143 µs | 2,026 µs | commit.wal_flush 52.2 %, cpu.on_cpu 36.4 %, app.lock_wait 9.9 %, sysio.wal_write 1.1 % |
| r2c4-a2 | A | 8,760 samples (dropped 0) | Commit 84 %, CPU 11 %, Application 4 %, System I/O 1 % | 12,044 µs | 634 µs | 451 µs | commit.wal_flush 84.4 %, cpu.on_cpu 11.1 %, app.lock_wait 3.5 %, sysio.wal_write 0.8 % |
| r2c8-a1 | A | 8,452 samples (dropped 0) | Commit 79 %, CPU 15 %, Application 5 %, System I/O 1 % | 7,555 µs | 386 µs | 489 µs | commit.wal_flush 79.4 %, cpu.on_cpu 14.7 %, app.lock_wait 4.6 %, sysio.wal_write 1.0 % |
| r2c8-w | W | 8,665 samples (dropped 0) | Commit 85 %, CPU 10 %, Application 3 %, System I/O 1 % | 10,921 µs | 390 µs | 485 µs | commit.wal_flush 85.2 %, cpu.on_cpu 10.1 %, app.lock_wait 3.3 %, sysio.wal_write 1.2 % |
| r2c8-b | B | 8,748 samples (dropped 0) | Commit 78 %, CPU 16 %, Application 4 %, System I/O 2 % | 12,706 µs | 409 µs | 748 µs | commit.wal_flush 77.7 %, cpu.on_cpu 16.2 %, app.lock_wait 4.3 %, sysio.wal_write 1.4 % |
| r2c8-a2 | A | 8,887 samples (dropped 0) | Commit 91 %, CPU 6 %, Application 2 %, System I/O 2 % | 20,940 µs | 301 µs | 392 µs | commit.wal_flush 90.9 %, cpu.on_cpu 5.7 %, app.lock_wait 1.8 %, sysio.wal_write 1.3 % |

Where a commit waits for the log, `commit.wal_flush`'s share of the samples
falls in B at 4 cores (51 and 52 % against 68 to 85 % in A and 68 and 78 % in
W) and `cpu.on_cpu` rises (37 and 36 % against 10 to 24 % in A and 24 and 17 %
in W): the sessions are on a CPU or queued behind a reactor that is spinning,
not waiting for the device, which is the wait-out as the sampler shows it
(inferred: it has no state for a spinning reactor). At 8 cores the same shift
is smaller (B 80 and 78 % commit, 14 and 16 % CPU; A 79 to 92 % and 5 to 15 %;
W 86 and 85 %, 9.5 and 10 %). `app.lock_wait` an operation is 889 and 2,026 µs
in the 4-core B cells against 441 to 507 µs in A and 472 and 497 µs in W: the
rows' locks are held across the slower commit.

## The hypotheses, read by `plan.md`

### The cold body: held

| clause | result |
|---|---|
| (i) in every group W's slow seconds are under a quarter of B's | 0 of 14, 0 of 6, 0 of 19, and 1 of 5 (`r2c8`: 1 is under 1.25): **met in all 4** |
| (i) W's `flush_write` mean over the window is under 10 µs | 1.3, 1.2, 1.2 and 3.0 µs: **met** |
| (ii) over the B cells the device reads more sectors a second in the slow seconds than in the others | 14,339 against 503 sectors a second (7.00 against 0.25 MiB/s) over 44 and 61 seconds, and in each cell (2,538, 1,056, 1,568 and 1,407 reads/s against 152, 7, 48 and 12): **met** |
| refuted if W's slow seconds are not fewer than B's in two groups or more | W's are fewer in all 4: **not refuted** |

**Held, on two rounds.** The margin in `r2c8` is thin (5 slow seconds in B, 1
in W). The direct evidence (above) and the intervention are two different
readings pointing the same way; what neither shows is which access reads the
page.

### H6: refuted

The plan: **refuted** if the wait-out's share is under a quarter in every B and
W cell, or if W removes the wait-out (under a tenth of B's, a commit) and W's
rate is still inside the interval its group's two A cells span. **Held** if the
share is a quarter or more in a B cell and W's rate is above its group's A
interval in both rounds at that core count.

| clause | result |
|---|---|
| the share under a quarter in every B and W cell | B 4.9, 3.6, 8.9, 4.0 %; W 0.0, 0.0, 0.0, 0.1 %: **yes, the highest is 8.9 %: refuted** |
| W removes the wait-out (under a tenth of B's a commit) | 1 against 285, 1 against 717, 1 against 989 and 9 against 591 µs a commit (0.4, 0.1, 0.1, 1.5 %): yes |
| ... and W's rate inside its group's A interval | inside in `r1c4` (3,899 in 2,553 to 4,129) and `r2c8` (2,339 in 1,372 to 3,109); **above** in `r1c8` (1,942 over 1,353 to 1,411) and `r2c4` (2,975 over 2,181 to 2,187): met in 2 of 4 |
| held: the share a quarter or more in a B cell | no |

**H6 is refuted by its first clause**; the second clause is not met in 2 of 4
groups and is not needed. "What bounds the rate is named from the device's
rows": the device's mean cache flush against the rate (rank table above,
-0.96), as an association. A note against over-reading W's rate: it is above B
by 15 to 95 %, which a wait-out of 3.6 to 8.9 % of a commit's wait cannot
supply by itself; W also removed the slow write (the log's own write, 64 to 177
µs on the mean in B) and the spin's CPU, and its device was different (above),
so the difference is not attributed to the wait-out.

### H5 and R8

See "The pool's counts": **H5 is not held** in the four cells that can be read
and is too thin in the other four (the files' reading: 11 to 86 % not taken in
all eight); **R8** is reported, no value proposed.

### S4's H4, first clause

Not met in any window (no window had every body taken); the counts beside A's
are above. S4's verdict is not re-read.

### The order's one-line purpose

"The second-long transaction gone at two cores and above": see "The tail" in
the rate section: the slowest transaction is over a second in every B cell, in
W at 8 cores and in 7 of 8 A cells; W at 4 cores has none in either round.

## What W is and is not

**W is an outside reader on the harness's CPUs, keeping the pool's bodies and
the two highest-numbered segments in the page cache.** It shows the cost of a
pooled body when it is cached: the log's own write returns to 1.2 to 3.0 µs
and the server's CPU to A's. **It is not a build and cannot ship**: it knows the
file names, polls the directory, and its reads reach the device (5.1 to 16.1
MiB/s in W's windows against A's 0.1 to 0.2) and compete with the log; it was
not run on a second device or at a second read pace, and **its own CPU was not
measured**. It does not show that an engine-side read-ahead would cost what W
did.

**Engine-side candidates, `[design]`, unbuilt and decided by nothing here**
(each with the cost the data gives; the order's Q-list is the operator's):

| candidate | what it does | cost in this data's terms | trade-off |
|---|---|---|---|
| (a) read-ahead by the body preparer | the preparer, which already runs ahead of the roll, reads a taken body in (`pread`, or `WILLNEED`) before the roll needs it | a 64 MiB read of a cold body a take (W's reads: 5.1 to 16.1 MiB/s in its windows, with the device's flush not longer than B's in 3 of 4 groups); A's build is a 64 MiB write and an fsync a roll | a read competes with the log's flush on the device; free when the body is still cached (the 3 bodies B left in the pool read 62 to 64 MiB); the lead time is the pool's wait, 1 to 4 rolls |
| (b) write a taken body's pages whole | overwrite the body's 64 MiB (full pages need no read) before the roll | A's build, the 64 MiB write, without a read | the part of the pool's saving that was the build's write is gone; whether the retired bytes may stay under a rewrite is the pool's own proof (`log_device.hpp` P-numbers, not re-read here) |
| (c) do not pool a body that is not resident | check residency (`mincore`) at the take, and build instead where it is cold | the build's 64 MiB write and fsync, for a cold body | **in these cells every body B took was cold (11 of 11)**, so (c) would fall back to A's build every time here; it removes the slow seconds and the pool's saving together |
| (d) take the newest, not the oldest | the pool serves the most recently retired file | none on the device | a segment is already 5 to 13 segments behind the tail when it enters the pool and is taken 2.5 s later on the mean; where the pool held one or two bodies the order chose nothing, and in `r1c4-b` every body read 0 to 3 MiB; in `r2c4-b`, at the one take made while it held four, the oldest (taken) read 7 MiB and the newest 64 MiB (one take in one cell; corrected in review, which read "only seconds warmer than the oldest: little to gain"); changes P5's "oldest" (`file_log_device.hpp:320`) |

## Against this engine's own earlier numbers

The same shape (scenario 5, 32 terminals, 8 warehouses, `group`, 4 and 8
cores) was run the same day for S4
(`bench/v3.6.4/results-wal-ab-001-s4-v3.6.4-34-gc93ee5bab.md`, one round,
`c4-*` and `c8-*`), the same binaries. **The device differs by pass and the
rate is read against it; a row is context and no delta is a result.**

| shape | figure | S4 A (two cells) | S4 B (one cell) | this pass, A (four cells) | this pass, B (two cells) | this pass, W (two cells) |
|---|---|---|---|---|---|---|
| 4 cores | rate | 4,580 and 3,493 tps | 3,161 tps | 4,129, 2,553, 2,181 and 2,187 tps | 3,377 and 1,524 tps | 3,899 and 2,975 tps |
| 4 cores | server CPU an operation | 340 and 359 µs | 610 µs | 348, 348, 353 and 355 µs | 559 and 1,276 µs | 350 and 364 µs |
| 4 cores | log write (`flush_write`), mean | 1.4 and 1.3 µs | 75.1 µs | 1.3, 1.1, 1.3 and 1.2 µs | 64.4 and 176.5 µs | 1.3 and 1.2 µs |
| 4 cores | slow seconds of 27 | 0 and 0 s | 16 s | 0, 0, 0 and 0 s | 14 and 19 s | 0 and 0 s |
| 4 cores | wait-out, share of `commit.wal_flush` | 0.0 and 0.3 % | 6.0 % | 0.0 % in all four | 4.9 and 8.9 % | 0.0 and 0.0 % |
| 4 cores | excess CPU per µs of wait-out | - | 0.97 µs/µs | - | 1.00 and 0.99 µs/µs | no ratio |
| 4 cores | log syncs of 262 ms and over | 9 and 9 syncs | 4 syncs | 10, 8, 9 and 9 syncs | 4 and 5 syncs | 3 and 5 syncs |
| 8 cores | rate | 2,788 and 1,416 tps | 1,411 tps | 1,353, 1,411, 3,109 and 1,372 tps | 1,438 and 1,881 tps | 1,942 and 2,339 tps |
| 8 cores | server CPU an operation | 589 and 572 µs | 1,868 µs | 584, 592, 615 and 598 µs | 1,338 and 1,216 µs | 618 and 619 µs |
| 8 cores | log write (`flush_write`), mean | 1.4 and 1.2 µs | 140.8 µs | 1.1, 1.1, 1.9 and 1.2 µs | 70.9 and 84.6 µs | 1.2 and 3.0 µs |
| 8 cores | slow seconds of 27 | 0 and 0 s | 14 s | 0, 0, 1 and 0 s | 6 and 5 s | 0 and 1 s |
| 8 cores | wait-out, share of `commit.wal_flush` | 0.0 and 0.0 % | 9.4 % | 0.0 % in all four | 3.6 and 4.0 % | 0.0 and 0.1 % |
| 8 cores | excess CPU per µs of wait-out | - | 0.96 µs/µs | - | 1.01 and 0.92 µs/µs | no ratio |
| 8 cores | log syncs of 262 ms and over | 9 and 8 syncs | 7 syncs | 9, 7, 8 and 10 syncs | 6 and 5 syncs | 11 and 9 syncs |

The server CPU an operation of A matches S4's A at both core counts (348 to 355
against 340 and 359 µs; 584 to 615 against 589 and 572 µs), and B's CPU and
wait-out reproduce S4's signature at a different size (559 and 1,276 µs against
610 µs at 4 cores; 1,338 and 1,216 against 1,868 at 8). The slow seconds are
fewer at 8 cores here (6 and 5 of 27 against S4's 14): this pass's 8-core pool is
nearly empty (`held` 0 to 2; 1 to 2 of 5 to 7 bodies taken by the files'
reading), and whether S4's was fuller cannot be read (its counts were not
kept); the binaries are the same. **At 8 cores the B cells' rates are 1,411 (S4), 1,438 and 1,881 tps and their slow
seconds 14 (S4), 6 and 5: one B cell does not characterise a core count.** The 262 ms counts for B (4, 6, 5, 5, and S4's 4
and 7) are below A's lowest (7) in 5 of 6 cells and not in one.

## What the pass cannot say

- **That the first write into an uncached page is the read.** The cache's
  residency, the device's reads and an intervention say the cold file is the
  cause; the write's descriptor and offset were not traced (cut by the plan),
  and the read mean exceeding the write mean in all 4 B cells says some reads
  do not wait inside a write.
- **Whether the cold body costs rate.** W is above B in 4 of 4 groups by 15 to
  95 %, and the A/A pairs are 62 and 127 % wide in 2 groups and 4 and 0.3 %
  in 2; W's lower device flush is a second candidate for the whole difference.
- **H5 in 4 of 8 cells**, for want of lines with the counts; and a take inside
  one sampling second, which the files' reading misses.
- **Why `kswapd` runs with 14 GiB free** (above), or whether the kernel's
  behaviour here would be the same on another host.
- **A B/B or W/W spread**: no cell repeats.
- **What W's own CPU cost on the harness's CPUs**, and whether the harness's
  figures were touched by it (the harness and W share CPUs 16-23).
- **Anything at 1, 2 cores, `strict` or `relaxed`**: cut by the plan.
- **That B's binary is `c93ee5bab`'s code**, beyond the stage's record.
- **Row-count scaling** (rule 9): not swept; the shape is fixed.

## What this says about the engine

**The pool trades the build's fsync for a read of its own bodies, and the
bodies it hands out are the coldest ones.** A retired segment enters the pool
5 to 13 segments behind the tail (median 9), where the kernel keeps 19 % (A) to
38 % (B) of it at depth 7, and is taken 2.5 s later on the mean; the 11 bodies B
took had 0.9 MiB of 64 cached on the mean. The
log's first write into each page of such a body reads it (the reading the
residency, the reads and W support; not traced), in 4 KiB reads at
about one a write, in seconds that begin at a roll and last until the segment
is written through. That is the 44 slow seconds in B and the 17 to 141 µs S4
measured, and the way to see it is the one this pass took: the same binary with
the body cached by an outside reader has the log write back at 1.2 to 3.0 µs.

**The wait-out is where the cost shows and not what costs the rate.** The
reactors spin out the flush in flight (KG-511) at 0.92 to 1.01 µs of CPU a µs,
20 to 36 % of their wall time at 4 cores and 12 % at 8, and it is 3.6 to 8.9 % of
a commit's wait. With the slow write gone (W), the spin goes with it (1 to 9 µs a
commit). So the order's H6 (that C5, the hand-over, would move the rate
because commits wait flushes out) has no support from this data: the quantity
C5 would act on is under a quarter in every cell, and `plan.md`'s bar for C5
is not reached. A hand-over would remove a spin whose cause (the slow write) is
a cold file, not a flush; removing the cause leaves nothing for C5 to move.
**This is a reading of two rounds and the operator's Q6 is not marked.**

**The rate moves with the device's flush, in this pass** (an association,
not a cause shown). The same binary moves by 89 and 130 % at 4 and 8 cores
with the device's flush (631 to 2,980 µs), as much as any arm difference
measured here but one (W over B in `r2c4`, +95 %). A design whose value is a rate at 4 and 8 cores
cannot be judged from an A/A pair that wide; the span and the CPU figures (a
commit's durability spans, the wait-out, the log write) are the readings that
did separate the arms.

**What looks like a defect rather than a cost**, for the operator to weigh:
(1) the flush wait-out's spin burns a core's time while another reactor's
write is blocked on a disk read (KG-511 restated: 0.92 to 1.01 µs a µs, up to
a third of the reactors' wall time); (2) the pool takes only what retirement has given it, and retirement is
deep: the file it hands out had lost its pages while still a segment (eleven of eleven here); (3) `sys.meta` prints the pool's counts on core 0 only, so a session's
reading depends on its placement (4 of 8 cells here were thin for that
reason); (4) `kswapd` reclaims the log's pages with 14 GiB free, a host matter
this pass did not explain, that makes a body's residency depend on how long it
sat.

Driver and launcher: `archive/wal-ab-001-s5-v3.6.4-34-gc93ee5bab/launchers/`
(`plan.md`, `s5_run.sh`, `s5_launch.sh`, `s5side.py`, `cacheprobe.sh`); the
analysis scripts and their printed tables are `analysis/` (`run_all.sh` runs
them and writes `tables/printed.txt`); every cell's raw output is in the
archive (`gcsamples.jsonl.gz`, `<cell>.dev.jsonl`, `<cell>.side.jsonl.gz`, the
probes, `progress`, `watchdog`, `gesumm.md`).

The archive: `bench/v3.6.4/archive/wal-ab-001-s5-v3.6.4-34-gc93ee5bab/`.
