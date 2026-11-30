# EL close overhead: no cell's A to B delta exceeds its run-to-run spread; point SELECT server CPU is 2.62 to 2.72 us in both arms and the single-client write paths are bound by the group-commit wait

| | |
|---|---|
| Executed | 2026-11-29, build 23:37:33 to 23:38:41 UTC; cells 23:38:51 to 23:51:06 UTC (`archive/.../start.txt`, `end.txt`); 120 runs, 0 gate holds, watchdog (`driver/wd.sh`, 60 s) never fired |
| Branch / commit | `worktree-el-commit-outcome-and-at-most-once`. **B** = `4a7a25c20` (`v3.5.1-148-g4a7a25c20`), EL's closing code commit. **A** = `41da315bf` (`v3.5.1-147-g41da315bf`), the commit EL opened from. Both built from a clean `git archive` of the commit |
| Binaries | Release (`CMAKE_BUILD_TYPE=Release`, `-O3 -DNDEBUG`), one build each in `/home/ukjin/bench-runs/el-close/build{A,B}`. Source mtimes 2026-11-29 18:38:09 -0500 (A) and 18:38:41 -0500 (B), both after their commits (09:16 and 18:36 -0500). Copies `bin/kds_A` sha256 `5b009fc9ad79c845dfae9e0d7b816a144055ba022e9a798442802bcd9c098218`, `bin/kds_B` sha256 `257d0964ce0cf0c4893a456e5ddb730dccffe80a2aca89db34d675720f26d70a`; every server started from a copy |
| Code delta A to B | `git diff 41da315bf 4a7a25c20 -- src include`: `status.hpp`, `command_dispatcher.hpp/.cpp`, `wal/manager.cpp`, 50 insertions, 8 deletions: one `bool` on `DispatchOutcome`, one bool member reset and `std::exchange`d per statement in `DispatchAndStage`, a new error branch on a failed commit sync (not reached in a healthy run) |
| Device | data file and WAL under `/home/ukjin/bench-runs/el-close/runs/<cell>/data`, `/dev/mapper/fedora-root`, xfs (`df -T`), not tmpfs; deleted after each cell |
| Server config | `cores = 1`, `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`, port 15903 (chosen), server `taskset -c 0-7` (P-cores), client (Python `tools/kwp.py` `Connection.query`) on CPUs 10-11 (E-cores). Host Intel Core Ultra 7 270K Plus, 24 CPUs, hybrid |
| Quiet gate | per cell, `progress.txt`: no `cc1plus`/`cmake`/`ctest`/`kds_tests`/`ld` (120 of 120 `pgrep=[0]`), whole-host CPU busy < 12 % over 2 s before each cell, load average at cell starts 0.57 to 5.60. Other sessions' processes ran throughout, as on every run on this host |
| Driver | `archive/.../driver/el_close.py` (a stage probe driver, not under `bench/docs/`), `run_all.sh`, `aggregate.py`, `perrun.py` |
| Time | build 1.1 minutes for both (23:37:33 to 23:38:41), cells 12.2 minutes, about 25 minutes in all with analysis and this file; no gate hold |
| Previous number | none for these shapes. `bench/v3.5.1/` holds no results file of a one-client point SELECT, UPDATE, INSERT or DELETE by tuple key at `cores = 1` on this driver (`results-el-s0-...` measures the token recipe's UPDATE on `acct`, a different shape; `results-eu-close-...` measures s5 shapes through eqbench). **This run is the baseline the next is read against.** PostgreSQL was not measured for this shape (the floor is absent) |

## 1. Finding

**EL's change does not move the hot path by anything this instrument can resolve.** Of the A to B comparisons of server CPU a statement, p50 and p99 over the cells with a defined floor (27 comparisons, section 3), none exceeds the larger of the two arms' run-to-run spread. Point SELECT, the read axis (weight 45), is the tight one: server CPU is 2.62 to 2.72 us a call in both arms, deltas -2.1 % to +0.2 % on spreads of 3.2 % to 6.3 %, p50 18.2 to 18.3 us in every cell of both arms. The write kinds are 4.0 to 4.4 us (UPDATE), 2.8 to 3.0 us (INSERT, fast mode) and 3.2 us (DELETE) of server CPU, deltas -2.9 % to +3.5 % inside spreads of 3.3 % to 11.8 %, with a client p50 of 136.6 to 138.5 us that is about 83 % group-commit wait (section 4).

What is not clean is the write cells' tails. In 36 of the 84 write runs (A and B alike) a run was *disturbed*: p99 of 0.3 to 13 ms, server CPU a call 6 to 13 us, throughput 1,982 to 5,900 per second (section 5). Disturbed runs occur in both arms in comparable numbers, so they are not B's, and they widen the all-runs floor to 100 % to 230 %. The comparison therefore uses the undisturbed subset (p99 < 300 us, a post-hoc selection stated here); all-run medians are in `archive/.../agg.md`.

## 2. Cells

`t (id int64 PRIMARY KEY, v int64)`, a btree (a single `int64` PK is the Keystone; the shapes reach rows by key, EO's rule). One client, 20,000 measured statements after 1,000 warmup, a fresh server and data file per run, **6 rounds** interleaved, arm order alternating each round (A B, B A, ...). Literal keys from a seeded shuffle (seed 1; the same sequence in both arms). Every run checks its final row count and `SUM(v)`: **120 of 120 passed**.

| cell | statement | rows (rule 9 sweep) |
|---|---|---|
| S | `SELECT v FROM t WHERE id = k` | 200, 1,000, 10,000 |
| U | `UPDATE t SET v = v + 1 WHERE id = k` | 200, 1,000, 10,000 |
| I | `INSERT INTO t VALUES (k, 1)`, new ids above the preload | 200, 1,000, 10,000 preloaded |
| D | `DELETE FROM t WHERE id = k` | **not swept**: 22,000 rows preloaded, 21,000 deleted, so the live set falls 22,000 to 1,000 inside the run (cut: 20,000 deletes do not fit a 200-row table) |

**Server CPU a statement** is the delta of `calls` and `cpu_us` of the `sys.statement_stats` rows of the cell's statement class across the measured phase (the house figure). The client time is `perf_counter` around one `query` call. QPS is `20,000 / elapsed` of the one client (`1e6 / mean`), so a stall lowers it.

## 3. A to B, undisturbed runs

Medians of the undisturbed runs (n per arm in brackets); the floor is the larger of the two arms' (max - min) / median over those runs. A delta inside the floor is not a finding. Per-run values are in `archive/.../perrun.md`.

| cell | rows | server CPU A / B (us per statement) | B vs A (floor) | p50 A / B (us) | B vs A (floor) | p99 A / B (us) | B vs A (floor) |
|---|---|---|---|---|---|---|---|
| S | 200 | 2.659 / 2.623 (6, 6) | -1.4 % (3.5 %) | 18.2 / 18.2 | -0.4 % (2.2 %) | 19.8 / 19.9 | +0.5 % (24.5 %) |
| S | 1,000 | 2.666 / 2.670 (6, 6) | +0.2 % (6.3 %) | 18.2 / 18.2 | -0.2 % (3.8 %) | 19.7 / 19.8 | +0.7 % (43.0 %) |
| S | 10,000 | 2.715 / 2.657 (6, 6) | -2.1 % (3.2 %) | 18.2 / 18.3 | +0.5 % (3.6 %) | 20.0 / 19.8 | -1.1 % (5.2 %) |
| U | 200 | 4.050 / 4.190 (5, 4) | +3.5 % (11.3 %) | 138.1 / 138.3 | +0.1 % (0.6 %) | 192.9 / 213.3 | +10.6 % (23.3 %) |
| U | 1,000 | 4.169 / 4.121 (5, 4) | -1.2 % (3.3 %) | 138.4 / 138.4 | 0.0 % (0.7 %) | 225.9 / 221.6 | -1.9 % (24.1 %) |
| U | 10,000 | 4.315 / 4.198 (3, 2) | -2.7 % (6.9 %) | 138.5 / 138.3 | -0.2 % (0.3 %) | 227.1 / 208.9 | -8.0 % (19.5 %) |
| I | 200 | 2.959 / 2.892 (1, 1) | -2.3 % (no floor, n = 1) | 136.9 / 137.1 | +0.2 % (no floor) | 200.8 / 211.8 | +5.5 % (no floor) |
| I | 1,000 | 2.916 / none (2, 0) | not comparable: every B run disturbed | 136.8 / none | - | 208.1 / none | - |
| I | 10,000 | 2.910 / 2.824 (4, 4) | -2.9 % (11.8 %) | 137.1 / 136.6 | -0.3 % (0.6 %) | 233.1 / 206.1 | -11.6 % (21.7 %) |
| D | 22K to 1K | 3.187 / 3.201 (5, 5) | +0.5 % (10.2 %) | 137.4 / 137.5 | +0.1 % (0.8 %) | 230.2 / 220.2 | -4.4 % (27.3 %) |

No row exceeds its floor. The cells with fewer than 3 undisturbed runs (U 10,000 B n = 2; I 200 n = 1 each; I 1,000 B n = 0) have a floor that is a lower bound or absent, so for those the reading is "no difference seen", not "no difference resolvable". QPS over the undisturbed runs: S 54,368 to 54,778 in both arms, U 6,751 to 6,812, I 6,759 to 6,867, D 6,816 (A) and 6,820 (B), within 1.6 % of each other per cell; every run's QPS is in `archive/.../agg.md`.

### Client latency distribution, undisturbed runs, medians (us)

20,000 operations a run.

| cell | rows | arm | p0 | p25 | p50 | p90 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| S | 200 | A / B | 16.6 / 16.5 | 17.4 / 17.7 | 18.2 / 18.2 | 18.7 / 18.6 | 19.8 / 19.9 | 262.5 / 272.2 |
| S | 1,000 | A / B | 16.7 / 16.7 | 17.4 / 17.7 | 18.2 / 18.2 | 18.7 / 18.6 | 19.7 / 19.8 | 260.4 / 307.4 |
| S | 10,000 | A / B | 16.6 / 16.7 | 17.7 / 17.5 | 18.2 / 18.3 | 18.7 / 18.7 | 20.0 / 19.8 | 284.1 / 321.3 |
| U | 200 | A / B | 123.1 / 123.5 | 136.5 / 136.5 | 138.1 / 138.3 | 162.1 / 162.5 | 192.9 / 213.3 | 5,096 / 4,494 |
| U | 1,000 | A / B | 124.0 / 123.7 | 136.4 / 136.6 | 138.4 / 138.4 | 162.5 / 162.5 | 225.9 / 221.6 | 3,814 / 7,702 |
| U | 10,000 | A / B | 123.3 / 123.4 | 136.5 / 136.5 | 138.5 / 138.3 | 162.3 / 162.5 | 227.1 / 208.9 | 4,482 / 5,300 |
| I | 200 | A / B | 125.3 / 121.4 | 135.0 / 135.3 | 136.9 / 137.1 | 161.6 / 160.8 | 200.8 / 211.8 | 8,278 / 3,465 |
| I | 1,000 | A | 124.4 | 134.9 | 136.8 | 161.0 | 208.1 | 6,384 |
| I | 10,000 | A / B | 121.9 / 121.3 | 135.1 / 134.9 | 137.1 / 136.6 | 161.3 / 160.6 | 233.1 / 206.1 | 3,937 / 3,674 |
| D | 22K to 1K | A / B | 122.9 / 123.9 | 135.6 / 135.6 | 137.4 / 137.5 | 161.3 / 161.5 | 230.2 / 220.2 | 3,381 / 4,901 |

## 4. Waits

A call is a sum. From `sys.wait_stats` (delta over the measured phase, per call), undisturbed runs:

| cell | mean call (1e6 / qps) | `commit.wal_flush` (group-commit sync) | server statement CPU | remainder: client, socket round trip, dispatch outside the statement | other waits |
|---|---|---|---|---|---|
| S | 18.4 us | none | 2.66 us (14 %) | 15.7 us (86 %) | `sched.run_queue` 0.05 us, 1 a call |
| U | 148 us | 121.4 to 123.2 us (82 to 83 %) | 4.1 to 4.3 us (3 %) | about 21 us (14 %) | `sysio.checkpoint` 0.06 to 0.62 us, `sched.run_queue` 0.06 us |
| I | 146 us | 122.9 to 124.7 us (84 %) | 2.8 to 3.0 us (2 %) | about 19 us (13 %) | same |
| D | 147 us | 121.6 to 122.7 us (83 %) | 3.2 us (2 %) | about 21 us (14 %) | same |

The wait figures in this table are medians of all six runs of the cell, taken from `agg.md`'s wait lines (U 200: 121.43 us A, 121.64 us B; D: 121.62 A, 122.68 B), so for I 200, I 1,000 and U 10,000 they include disturbed runs and read higher (up to 307 us). The remainder is a subtraction, not a measured wait: the client (Python `query`) and the socket are not timed separately. Row-lock, conflict and write-statement waits did not occur in a one-client run. The per-event table for every cell is in `archive/.../agg.md`.

## 5. The disturbed write runs

Per-run values (server CPU / p50 / p99 / QPS) are in `archive/.../perrun.md`; `*` marks p99 >= 300 us. Disturbed runs, A / B of 6: U 200 1 / 2, U 1,000 1 / 2, U 10,000 3 / 4, I 200 5 / 5, I 1,000 4 / 6, I 10,000 2 / 2, D 1 / 1. Two bands: p99 about 10.7 to 13.4 ms with p50 174 to 195 us and server CPU 7.5 to 13.6 us (a stalled run, QPS 2,216 to 2,961), and a milder one (p99 0.3 to 3 ms, QPS 3,000 to 5,900). Both arms show both bands without a pattern in round position. In a disturbed run `commit.wal_flush` a call rises from 122 us to 246 to 307 us, which points at the device or its sync rather than the statement path, but the cause was not isolated (no `perf`, no device counters). INSERT at 200 and 1,000 rows is the worst; it ran third in each round's cell order (S, U, I, D), so a file-growth or writeback effect on xfs is a candidate and an untested one.

## 6. What the run says about the engine

- **The EL hot-path additions are not visible at 2.6 us of server CPU for a point SELECT**, the cell where a per-statement bool reset would show first: A 2.659 / 2.666 / 2.715 us, B 2.623 / 2.670 / 2.657 us, the largest delta -2.1 % on a floor of 3.2 %. B is nominally lower in 2 of 3 sizes and equal in the third; that is noise, and no gain is claimed.
- **A single-client group-commit write is about 83 % wait**: p0 about 122 us, p50 138 us, of which the sync is 121 to 123 us. A 0.1 us addition to the statement is 0.1 % of the call; the SELECT cell is the sensitive one and shows nothing.
- **Rule 9 sweep**: server CPU rises from 2.66 to 2.72 us (S, 200 to 10,000 rows, A) and 4.05 to 4.32 us (U, A), both small; B shows the same slope. A point statement does not scale with rows, as expected.
- No design expectation in a spec was contradicted and no open decision acquired a data point.

## 7. Not known and cut

- **Cuts**: no row sweep for DELETE; `cores = 1` only, `group` only (no `strict` or `relaxed`, no saturation cell: one client is not a bound, the bound is the sync for writes and the client round trip for reads); no PostgreSQL floor.
- **Two builds are two binaries**: the arms differ by code layout as well as by EL's change, and no same-source rebuilt control was run, so the build floor is not separated from the run-to-run floor. `results-eu-close-v3.5.1-137-g310648297.md` section 5 measured a build floor up to 9 % on 3 to 6 us write calls on a different harness; not applied here. The deltas seen are at most 3.5 % on writes and 2.1 % on SELECT, below it.
- A fresh server per cell; the first 1,000 statements are discarded warm-up.
- **The disturbed runs' cause** (section 5) is not isolated.
- **The failed-sync branch** was not exercised: a healthy run does not reach it. The suite was not executed for this measurement; this run changed no code.
- One Python client bounds throughput; the engine's ceiling was not approached.
