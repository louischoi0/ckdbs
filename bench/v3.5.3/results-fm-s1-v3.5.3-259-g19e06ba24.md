# FM-S1: the walk and the scan row - a reverse walk across 705 leaves costs about 20 % more DB time than the forward walk; an idle server burns 81-94 ms of CPU a second here and every timed block counts it, and a restart shows no direction on a join

**Thesis.** On the opening commit's binary (`5bb512ce6`, the same file
FM-S0 ran, sha256 `2482280d...5666`), driven from `wf-fm` at `19e06ba24`
(`v3.5.3-259-g19e06ba24`) plus this stage's cells: (1) **KG-346 stands, now
measured**: a filtered walk that keeps no row over 100,000 rows (705 leaves,
counted by `ANALYZE`) takes **18.3 ms of DB time in reverse against 15.0 ms
forward, +22 %** on A, +20 % on C, the reverse dearer in 30 of 30 and 29 of 30
interleaved pairs, while the two servers' forward walks differ by 4.6 %
(the null): about 4.7 us a leaf on this host, no function named (no
counters); (2) **an idle server on this host burns 81 to 94 ms of CPU a
second**, read by hand over five idle seconds after S1's runs (not archived:
no file holds the reading; what is archived bounds it only loosely, `s1d`'s
38 of 40 waits never under 2 ms in 100 ms and FM-S2's 0 of 68 ever over
15 ms, so 20 to 150 ms a second), and the driver's
server-CPU figure counts it for the whole wall time of a block: about 100 us
of a point statement's 350 us (FM-S0), and a share of every per-row block that
moves with the block's wall time, which the host's other load moves. The
per-row cells still read 177 to 538 ns a row across `reject`, `fwdf` and
`revf`, a cell's rounds on one arm spreading 2.1 to 2.4 times; `settle()`
meant to keep the preload's work out of the window, but its threshold (2 ms
in 100 ms) lies below the idle burn, so it never settled (38 of 40 blocks hit
its limit in the re-run, below), and **the FM-S0 review's candidate is
neither confirmed nor refuted**; (3) **KG-207 is not reproduced in the form
run**: a join over two relations loaded in the run, timed before and after a
restart of the same server on the same file, reads 0.79 to 1.23 times from
round to round over 10 rounds with no direction (the median round 1.04 on
A, 0.96 on C), a spread that does not exclude the entry's low end (12 %). A relation restored from a copy, the
entry's own arm, was not run.

| field | value |
|---|---|
| date executed | 2026-12-01 16:16:38-16:24:35 UTC (`s1.json`), 16:25:24-16:25:32 (`s1b.json`), 16:31:10-16:35:01 (`s1d.json`, `join_restart` again, 10 rounds, with the review's pinning fix) |
| worktree, branch | `wf-fm`, branch `wf-fm` at `19e06ba24`, the driver's S1 cells uncommitted at the run and committed with this file |
| binary | the opening commit's, built for FM-S0 (`results-fm-s0-v3.5.3-258-g5bb512ce6.md`: `5bb512ce6` with the host's Android diff, `Release`) |
| arms | A, and C a byte copy of A in a second file; `cores = 1`; reactors on CPUs 2 and 3 swapped every round; arm order alternated; driver on CPUs 0-1 |
| work order | `instructions/v3.6.0/workorder-fm-costs-never-located.md` §4, FM-S1 |
| driver | `tools/fm_s0.py --rounds 5 --n 10000 --n-row 100000 --k-join 10 --cells reject,updall,fwdf,revf,join_restart`; then `--n-row 100000 --k-analyze 30 --cells analyze_walk`; the committed driver carries the review's fixes, made after the run (`join_restart` pins both phases of a round to one CPU; `analyze_walk` settles after its load, refuses a missing DB time and keeps the last `ANALYZE` text) |
| device | `$HOME/bench-runs/fm/s1/`, `s1b/` (`/dev/block/dm-60`, f2fs) |
| host | as FM-S0: aarch64 under PRoot, 4 CPUs in the affinity, no `perf`, no PMU, no valgrind |
| PostgreSQL floor | not measured: no PostgreSQL on this host |
| raw | `archive/fm-s1-v3.5.3-259-g19e06ba24/s1.json`, `s1b.json`, `s1d.json` |

## 1. The reverse walk across many leaves (KG-346)

`SELECT * FROM tw WHERE w < 0 ORDER BY id [DESC] LIMIT 10` over 100,000
rows, every row examined and none kept; `ANALYZE`'s DB time, 30 of each,
interleaved and the pair order alternated, on each arm.

| arm | forward ms: median / min | reverse ms: median / min | reverse / forward | pairs with the reverse dearer |
|---|---|---|---|---|
| A | 14.98 ms / 14.59 ms | 18.28 ms / 17.88 ms | 1.22 | 30 of 30 |
| C | 15.67 ms / 14.82 ms | 18.73 ms / 18.18 ms | 1.20 | 29 of 30 |

Null: the forward walk on C against A, +4.6 %. `ANALYZE` names the reverse
walk `order=tuple_key_desc` and both walks `pages=705` (the forward walk a
plain `Scan`; re-read at review with the same binary, not in the JSON). The
difference, 3.3 ms on A and 3.1 ms on C, is 4.7 and 4.3 us a leaf here; on a host where a statement costs what FX's
did it would be smaller by the hosts' factor, which this run cannot give.
The same pair in server CPU per row (below) does not resolve it: the
forward walk is about two thirds of its statement's server CPU (15.0 ms of DB
time against 232 ns x 100,000 = 23 ms), so the difference is about 14 % of a
statement, and a cell's rounds spread 2.1 to 2.4 times; the medians lean the
same way (`revf` / `fwdf` 1.30 on A, 1.09 on C) without separating.

## 2. Per row (server CPU ns a row of the relation, 100,000 rows, 5 rounds of 3 statements)

| cell | A median [rounds] | C median [rounds] | C - A | A latency p0 / p25 / p50 / p95 / p99 us |
|---|---|---|---|---|
| `reject` | 330.6 ns [188.9-393.9] | 252.1 ns [189.2-363.8] | -23.8 % | 21,275.9 / 28,647.5 / 30,565.8 / 58,988.7 / 58,988.7 |
| `updall` | 6,766.0 ns [6,564.2-7,590.2] | 6,651.3 ns [6,538.1-7,229.5] | -1.7 % | 617,453.2 / 650,440.7 / 731,732.2 / 929,784.1 / 929,784.1 |
| `fwdf` | 232.1 ns [177.2-384.0] | 346.3 ns [196.6-415.4] | +49.2 % | 18,845.4 / 19,868.4 / 24,228.0 / 65,967.2 / 65,967.2 |
| `revf` | 302.8 ns [226.1-537.9] | 376.3 ns [204.7-431.2] | +24.3 % | 21,847.5 / 25,308.8 / 27,914.4 / 76,671.7 / 76,671.7 |

The rounds of one cell on one arm range up to 2.4 times (`revf` A: 226 to
538 ns) for the same work. The FM-S0 review proposed the preload's background
work as the cause. `settle()` waited before each block for the server's CPU
to move less than 2 ms in 100 ms, up to 5 s; an idle server here burns 8 to 9
ms in 100 ms, so the wait ran to its limit, and the `s1d` re-run, which
counts it, found 38 of 40 blocks at the limit. The candidate is therefore
untested. What the rig does show is the idle burn itself: a block's CPU
includes about 90 ms a second of its wall time, so wall-time noise from the
host becomes CPU noise. The driver now waits for less than 15 ms in 100 ms. Every entry figure on these paths -
KG-001's 2.5-3.7 %, KG-062's 1.2-1.8 %, KG-119's 27.4 ns, KG-123's few us -
is below it.

## 3. A join, loaded against restarted (KG-207; server CPU us a statement)

`SELECT COUNT(*) FROM ja JOIN jb ON ja.v = jb.id`, 10,000 rows each, 10
statements a block after one warming statement, then the same server
restarted on its file, warmed once and timed again; 5 rounds an arm (`s1.json`),
then 10 rounds with both phases of a round on one CPU (`s1d.json`).

| arm | loaded us, by round | restarted us, by round | restarted / loaded, by round | ratio of medians |
|---|---|---|---|---|
| A | 24,215 / 26,545 / 28,309 / 25,734 / 24,851 | 24,135 / 28,135 / 24,031 / 24,342 / 27,877 | 1.00 / 1.06 / 0.85 / 0.95 / 1.12 | 0.95 |
| C | 25,324 / 23,872 / 23,843 / 27,951 / 27,756 | 23,985 / 27,532 / 27,264 / 28,280 / 25,661 | 0.95 / 1.15 / 1.14 / 1.01 / 0.92 | 1.08 |
| A, 10 rounds | median 27,486 | median 26,612 | 1.20 / 0.89 / 1.03 / 0.80 / 1.06 / 1.05 / 0.89 / 0.86 / 1.14 / 1.08 (median 1.04) | 0.97 |
| C, 10 rounds | median 28,492 | median 26,233 | 0.79 / 1.03 / 1.07 / 0.91 / 0.95 / 1.23 / 0.85 / 0.87 / 0.98 / 0.98 (median 0.96) | 0.92 |

No direction in either run. Two limits of the first run: a round's ratio moves 0.85 to 1.15 with
no cause, so 5 rounds do not exclude an effect of the entry's 12 %; and in
rounds 1 to 4 the loaded block ran on the CPU the previous round's restart
pinned and the restarted block on this round's, so those ratios carry a swap
of CPU 2 for CPU 3 (the driver pins both phases of a round to one CPU since
the review). The entry's arm - a copy restored, against a relation created
and loaded after mount, on scenario 2's customer-statement - was not run;
what this shows is only that a restart of the same file moves this join in
no direction this host can resolve.

## 4. Waits (last run)

Each cell's last run, a third server with `ash_interval_ms = 100`;
`sys.wait_stats` now read before and after the window (core 0's rows, the
columns below the difference). `sys.ash` is read whole, so its samples are
the third server's life - the preload's included - not the window's (`reject`
counts 3 in a 0.143 s window at 10 Hz):

| cell | window | `sys.ash` samples | `cpu.on_cpu` us | `sched.run_queue`: count / us / max us |
|---|---|---|---|---|
| `reject` | 0.143 s | RUNNABLE / cpu.on_cpu 3 | 105,331 us | 50 / 5,900 us / 10,389 us |
| `updall` | 2.14 s | RUNNABLE / cpu.on_cpu 22, WAITING / sysio.checkpoint 1 | 2,013,971 us | 263 / 111,410 us / 5,901 us |
| `fwdf` | 0.148 s | RUNNABLE / cpu.on_cpu 3, WAITING / sysio.checkpoint 1 | 108,569 us | 50 / 8,447 us / 6,564 us |
| `revf` | 0.114 s | RUNNABLE / cpu.on_cpu 2 | 90,743 us | 42 / 4,440 us / 10,351 us |

`max_us` is the server's life's maximum, not the window's. No lock, I/O or
commit wait was booked in a window. The checkpoint sample is the cadence
checkpoint's `system` task, booked outside the window (`sysio.checkpoint`
did not move in it). `join_restart` and
`analyze_walk` ran no sampled last run (a restart cell and a clock-read cell;
the driver gives them none). Not collected: `sys.wait_histogram`,
`sys.lock_waits`, `sys.meta`'s `ash_busy`, the `late` column.

## 5. What was cut

- **KG-002** (the hot set against a scan): it needs the pool sweep rig
  (`bench/pool_sweep_bench.cpp`) built for this host, a second build.
- **KG-120, KG-133, KG-134**: their figures are a function's share of a
  core's CPU, and this host has no profiler.
- **KG-009**: its cost is the difference against an arm that keeps the group
  table, which is a code change, and FM builds nothing (§6).
- **KG-346's deep `OFFSET` form**: only the rejecting filter was run.
- Time: 8 min 49 s of runs and about 2 min of smoke runs, no build - inside
  the stage's 25 minutes.
