# FM-S0: the re-measurement on a host with no counters - a point statement costs about 350 us of server CPU here, the same-bytes null spans -35 % to +40 %, and no inter-commit entry of FM's 44 is resolvable on it

**Thesis.** At FM's opening commit `5bb512ce6` (`v3.5.3-258-g5bb512ce6`), on
the only host this run had - aarch64 under PRoot, no `perf`, no PMU device, no
valgrind - (1) **a point statement costs 340-370 us of server CPU**, about 50
times the 6.6-7 us FX's close read on its 24-CPU host (`results-fx-close-v3.5.3-250-g16e1e5f31.md`
§1): almost all of it is the PRoot layer's per-syscall cost, so a statement's
engine work is a few per cent of what this rig weighs; (2) **two servers of one
binary differ by -7.6 % to -1.6 % per statement, by -2.3 % to +40 % per
row and by -35 % to +3.5 % per unique build** (FM-R3's null), so every entry
of FM's that is a delta between two commits - 0.02 us to 6 % - lies inside
the null of its cell and **is not reproducible here**, neither shown nor
struck; (3) two within-commit figures read above the null: **a unique build
over keys sharing a 40-byte prefix grows as n^1.93** (KG-167 standing; KG-441's
read and insert cells were not run), and **a grouped fold costs 3.7 times the
native global fold a row** (KG-008's path standing; the factor carries the
grouping's own work, and the frame's share of it is not separated). A reverse
walk over half a 30,000-row relation reads within 1 % of the forward walk, but
the cell's server CPU is mostly the 15,000 rows' delivery, so it cannot show
the per-leaf cost KG-346 asks about (**KG-346 not resolved**, §2). No older
commit was built (cut, below), so FM-R2's strike is not available to any
entry.

| field | value |
|---|---|
| date executed | 2026-12-01 16:00:55-16:03:30 UTC; the build (641 s) before it |
| worktree, branch | `wf-fm`, branch `wf-fm`, opening commit `5bb512ce6` |
| binary | `git archive 5bb512ce6` with the host's Android portability diff (`archive/fm-s0-v3.5.3-258-g5bb512ce6/android-host.patch`: `#if __ANDROID__` branches in `page_latch.hpp`, `expeditor.cpp`, `file_page_device.cpp`, the API-33 target and `android-execinfo` in `CMakeLists.txt`; no engine logic), `Release`, `KDS_BUILD_TESTS=OFF`, `KDS_BUILD_SIM=OFF`, Termux clang; sha256 `2482280d5d4d6bb6...5666`; it reports its version as `unknown` (built outside a git tree) |
| arms | A, and C a byte copy of A in a second file (FM-R3's null); `cores = 1` each, reactors on CPUs 2 and 3 swapped every round, the arm order alternated every round (so the arm run first is always on CPU 2, and with 5 rounds A ran first 3 times), the driver on CPUs 0-1 (not pinned by `fm_s0.py` itself). A and the last-run server start from the build tree's own binary, not a copy (`bench/README.md` rule 3); the tree is this work's alone and the binary's mtime, 16:00:09, precedes the run |
| work order | `instructions/v3.2.0/workorder-fm-costs-never-located.md` §4, FM-S0 |
| driver | `tools/fm_s0.py --rounds 5 --n 10000 --n-row 30000 --uniq-sizes 500,2000 --k 400 --k-point 2000` |
| device | `$HOME/bench-runs/fm/s0/` (the container's root filesystem, `/dev/block/dm-60`, f2fs, by `df -T` at review) |
| host | aarch64, 10 CPUs of which 4 (0-3) in the session's affinity; Fedora 45 container under PRoot on Termux; `uptime` read load average 20 before the build, `/proc/loadavg` 0.12 during the run (PRoot's view; neither is trusted); `perf_event_paranoid` -1 but no `perf` binary and no `/sys/bus/event_source` |
| PostgreSQL floor | not measured: no PostgreSQL on this host, and FM-S0 reads the engine against itself |
| raw | `archive/fm-s0-v3.5.3-258-g5bb512ce6/s0.json` |

## 1. Per statement (server CPU us a statement, median of 5 rounds)

| cell | A | C | C - A | A's rounds | A latency p0 / p25 / p50 / p95 / p99 us |
|---|---|---|---|---|---|
| `point` (10,000 rows, 2,000 a block) | 370.5 us | 342.2 us | -7.6 % | 265.3-378.3 us | 553.6 / 696.1 / 896.0 / 2,394.8 / 6,868.3 us |
| `insert1` btree, issued key (400 a block) | 336.3 us | 329.7 us | -2.0 % | 323.5-434.6 us | 468.3 / 611.1 / 715.2 / 1,538.0 / 4,586.9 us |
| `hinsert1` the HEAP twin (400 a block) | 347.0 us | 323.5 us | -6.8 % | 323.5-383.4 us | 509.8 / 632.0 / 702.6 / 1,166.4 / 3,152.1 us |
| `update1` point write (400 a block) | 358.5 us | 352.9 us | -1.6 % | 336.8-573.7 us | 489.7 / 648.6 / 773.7 / 1,696.4 / 4,457.7 us |

Latency is the client's round trip, every statement of A's 5 blocks.

The heap's one-row INSERT against its btree twin (KG-395's +15 %): +3.2 % on
A, -1.9 % on C. Inside the null; not reproducible here.

## 2. Per row (server CPU ns a row of the relation, 30,000 rows, median of 5 rounds of 3 statements)

| cell | A | C | C - A | A's rounds | C's rounds |
|---|---|---|---|---|---|
| `reject` (`WHERE w < 0`, every row rejected) | 183.3 ns | 256.8 ns | +40.1 % | 177.1-207.7 ns | 184.7-355.9 ns |
| `count` (`COUNT(*)`, the native fold) | 163.7 ns | 164.3 ns | +0.4 % | 155.4-201.1 ns | 159.0-175.9 ns |
| `group` (`GROUP BY g`, 10 groups) | 605.1 ns | 602.5 ns | -0.4 % | 584.2-625.8 ns | 579.6-615.8 ns |
| `fwd` (`ORDER BY id LIMIT 15000`) | 809.1 ns | 802.1 ns | -0.9 % | 774.2-1,453.3 ns | 779.6-869.8 ns |
| `rev` (`ORDER BY id DESC LIMIT 15000`) | 814.5 ns | 795.6 ns | -2.3 % | 779.5-1,232.1 ns | 780.4-823.8 ns |
| `updall` (`UPDATE t SET w = w + 1`) | 6,505.8 ns | 7,284.5 ns | +12.0 % | 6,004.2-7,803.8 ns | 6,006.4-7,324.1 ns |

The denominator is the relation's 30,000 rows for every cell; `fwd` and `rev`
read and return 15,000 of them, so a row they read costs twice the figure.
The server CPU is every thread's (`/proc/<pid>/task/*/schedstat`), so work
the untimed preload or the previous round's `DROP TABLE` left to the
server's own threads - the log writer's flush, a checkpoint, a dropped
relation's reclaim - may land in a timed block.

- **`group` / `count`**: 3.70 on A, 3.67 on C. The grouped fold's row goes
  through the frame and a key probe (KG-008's text); the factor carries both,
  and the encode and probe are work any grouped fold does, so the frame's
  share of it is not separated here, and with no counters no function is
  named. KG-008's own figure (64.4 ns a row against PostgreSQL's 59.7 ns at
  7,560 groups) was not re-measured.
- **`rev` / `fwd`**: +0.7 % on A, -0.8 % on C, over 15,000 rows - 107 leaves
  by `ANALYZE`'s `pages=` (read at review, not by the driver). The figure
  cannot show a per-leaf cost: about 24 ms of server CPU a statement, of
  which the engine's walk is 7-8 ms (`ANALYZE`'s DB time at review) and the
  rest the 15,000 rows' delivery. At review, on one scratch server of the
  same binary, 8 interleaved `ANALYZE` runs of each read DB time 7.65 ms for
  `rev` against 6.98 ms for `fwd` (medians, +9.6 %; every `rev` run at or
  above 7.50 ms, every `fwd` run but the first at or below 7.27 ms), one
  rig and no null. KG-346 is not resolved by this cell; the shapes it names
  (a filter that rejects most rows, a deep `OFFSET`, hundreds of leaves)
  were not run.
- `reject` and `updall` carry the widest nulls of the run (+40 %, +12 %):
  rounds on both arms reach a high mode the other arm's median does not, the
  cause not separated (candidates: the host's other load, invisible to this
  run, and the server's own background work above). Every entry figure on
  those paths (KG-119's 27.4 ns, KG-123's few µs, KG-140's 3-6 %, KG-174) is
  below it.

## 3. A unique build over string keys (server CPU of one `CREATE UNIQUE INDEX`, ms, median of 5)

| keys | sharing a 40-byte prefix: A / C (C - A) | distinct leading bytes: A / C (C - A) |
|---|---|---|
| 500 | 158.2 ms / 163.7 ms (+3.5 %) | 15.3 ms / 9.9 ms (-35.2 %) |
| 2,000 | 2,302.4 ms / 2,314.0 ms (+0.5 %) | 28.6 ms / 27.0 ms (-5.4 %) |

Four times the keys cost 14.6 times the CPU where they share their prefix (an
exponent of 1.93 on A, 1.91 on C) and 1.9 to 2.7 times where they do not; at
2,000 keys the shared run is 80 times the distinct one (86 on C). The
distinct cell's own null is wide (-35 % at 500 keys, a build of 10-20 ms),
which no figure above leans on. The shared keys are 60 bytes and the
distinct ones 20, so the 80 times is not the prefix's alone; the growth with
n is. KG-167's O(n²) stands as written. KG-441's figures are a read's and an
insert's cost a key of the run, cells this stage did not run; it rests on the
same run of shared prefixes, which is all this cell shows of it.

## 4. Waits (last run)

Each cell's last run was one more block on a third server of A's binary with
`ash_interval_ms = 100`, the window 0.02 s to 2.6 s. **`sys.ash`** grouped
(client-side: the engine refuses an aggregate over a catalog view) held only
`RUNNABLE / cpu.on_cpu / CPU`: 9 samples for `point` (a 2.3 s window), 6 for
`updall`, 1-2 for the write cells and `rev`, none for the others. That is not
the window's length alone: `fwd`'s 0.32 s and the shared unique builds' 0.18 s
and 2.63 s windows took none either. The sampler runs between a task's polls
(`docs/spec/wait-events.md`), so a statement that holds its one reactor
without a yield - a unique build is one - is never sampled, and a session
between statements reads `idle.client`, which is not sampled; the rest are
windows under the interval. **`sys.wait_stats`** was read once after the window,
so its figures are **cumulative over the server's life - the untimed preload
included - not a window's delta** (the driver's defect, fixed after this run: from FM-S1 on it reads the view before and after the window): the
only events with a count are `cpu.on_cpu` (`total_us` 0.03 s to 2.7 s) and
`sched.run_queue` (`point`: 2,023 waits, 25,480 us in all, at most 3,738 us;
`updall`: 141, 32,373 us, at most 2,690 us; the unique builds 5-8, under
0.3 ms). No lock, I/O, commit or latch wait was booked in any cell. What the
sampler cannot show: ON_CPU (it reads as RUNNABLE), `idle.client`, a poll
that does not yield, and any window under 100 ms. Not collected, against
`bench/README.md`'s list: `sys.ash`'s core and `late` columns,
`sys.wait_histogram`, `sys.lock_waits`, `sys.meta`'s `ash_busy` and dropped
counts, and the last run's own throughput (the driver discards it).

## 5. What was cut, and why

- **No older commit was built.** FM-S0's order runs every entry's cell
  "against the commit the entry names where it still builds". A build here is
  641 s for one binary, every older commit needs the Android diff re-fitted,
  and the per-statement null this host shows (above) is wider than every
  inter-commit delta FM's entries carry. Building them would have spent the
  stage's budget on figures the rig cannot resolve.
- **No counters**: no entry is attributed to a function (FM-Q1, marked).
- **Cells not run at S0**, left to the stage that owns them: the hot set
  against a scan (KG-002), multi-core cells (KG-133, KG-442, KG-090's
  co-located sessions, KG-425), a relation restored against one loaded after
  mount (KG-207), the cabined join (KG-048), the online build's open-DDL
  resolution (KG-362).
- Time: 641 s building, 155 s running, about 2 min of smoke runs - inside the
  stage's 25 minutes.
