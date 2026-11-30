# EL-S0 cost cell: the token recipe's write costs 36 to 42 us more at p50 than the plain autocommit write, about 80 % of it round trips; run-to-run noise on this host is larger than that gap in the aggregate and smaller than it in the undisturbed rounds

| | |
|---|---|
| Executed | 2026-11-29, build 23:13 to 23:14 UTC; cells 23:19:12 to 23:23:31 UTC (`archive/.../start.txt`, `end.txt`) |
| Branch / commit | `worktree-el-commit-outcome-and-at-most-once` at `41da315bf` (`v3.5.1-147-g41da315bf`); tree dirty by a new test (`tests/el_token_recipe_rig_test.cpp`, `tests/CMakeLists.txt`), neither part of `kds_server` |
| Binary measured | Release build in `/home/ukjin/bench-runs/el-s0/build`, source binary mtime 2026-11-29 18:14:11 -0500 (23:14:11 UTC), newer than HEAD's commit time (09:16 -0500 that day, so `HEAD` is in the binary). Copied to `/home/ukjin/bench-runs/el-s0/bin/kds_server`, sha256 `130db4eb39dcfb6ad017cbdb2b9345043998825c348698be6be9d92562b7cef4`; every server started from the copy |
| Device | data file and WAL under `/home/ukjin/bench-runs/el-s0/runs/<cell>_r<round>/data`, `/dev/mapper/fedora-root`, xfs (`df -T`), not tmpfs |
| Build / config | `build-release` equivalent (`CMAKE_BUILD_TYPE=Release`); `cores = 1`, `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`, default port path (KWP), a fresh server and data dir per cell |
| Host | Intel Core Ultra 7 270K Plus, 24 CPUs, hybrid. Server `taskset` 0-7; client (Python, `tools/kwp.py` `Connection.query`) on CPUs 10-11 (E-cores: the P-cores are all taken by the server's mask, so the client does not share them; same as EU-S0's harness placement) |
| Driver | `archive/.../driver/el_s0.py`, `run_all.sh`, `aggregate.py`; not yet documented under `bench/docs/` (a one-stage probe driver, kept in the archive) |
| Time | build 1 minute (ccache-warm), measurement 4.3 minutes, plus a discarded first attempt of 4 minutes; about 11 minutes of the 20-minute stage budget. Quiet gate holds (4 polls of 3-5 s at the start) not counted |

## 1. Reading

**The recipe costs more than the plain write, by about 36 to 42 us at p50 on a 139 us base, and nearly all of it is the extra client round trips, not engine work.** One call is the client's whole wall time. Engine CPU of the three added statements is 4.0 us (int64 token) to 8.6 us (`char(16)` token) of server statement CPU per call (`sys.statement_stats`), against a 139 us autocommit call, of which the group-commit wait alone is about 125 us.

**EL-Q2 (a)'s test is not cleanly passable on this run.** The exit condition compares the delta with the larger of the two cells' run-to-run spreads. Over all five rounds the spreads are large (A's p50 ranges 137 to 187 us, cps 2,648 to 6,737; section 3), so the delta, +42 us (R16) and +36 us (R64) at the median p50, is **inside** the larger spread (50 us), and the cps delta is inside it as well. Over the undisturbed rounds only (a post-hoc subset, selection stated in section 3) the within-cell p50 spread is 1 to 2 us and the delta is 36 to 40 us, **beyond** it. Both readings are reported; neither is hidden. Whether the cost is "unacceptable" is the operator's to name (EL-Q2 (a)'s second condition), not measured here.

There is **no previous KDS number for this shape**, so no delta against history is given; this run is the baseline the next is read against. PostgreSQL was not measured.

## 2. Cells (what each runs)

Every cell does the same write, `UPDATE acct SET bal = bal + 10 WHERE id = 1` on `acct (id int64, bal int64)` seeded with row 1, and every call is checked: `bal` equals 10 x (warmup + measured calls) at the end of every one of the 20 cell runs (zero lost, zero doubled).

| cell | what one call sends | round trips |
|---|---|---|
| A | the write, one autocommit statement | 1 |
| R16 | `BEGIN`; `INSERT INTO tok16 VALUES ('T<15 digits>', 1, 10)` (`token char(16) PRIMARY KEY`: a unique index beside a hidden Keystone); the write; `COMMIT`; a new token each call | 4 |
| R64 | the same on `tok64 (token int64 PRIMARY KEY, ...)` (the token is the Keystone, a counter from 1,000,001) | 4 |
| RN | R64's four frames in one socket write (`C_TXN_BEGIN`, two `PARSE`+`BIND`+`EXECUTE`+`CLOSE`+`SYNC` batches, `C_TXN_COMMIT`), replies read after | 1 |

Per cell run: 1,000 warmup calls and 30,000 measured; 5 rounds, interleaved, the cell order rotated each round; a fresh server and data file per cell run. Run-to-run spread is (max - min) / median across rounds. Client per-call overhead (Python `query`, perf_counter) is inside every figure and is the same in every cell.

## 3. Latency and throughput

**Median across rounds, all 5 rounds** (the spread columns are the noise floor from inside the run; cps = measured calls / elapsed, so a stall lowers it):

| cell | cps med | cps spread | p0 | p25 | p50 | p50 spread | p90 | p99 | p99 spread | max |
|---|---|---|---|---|---|---|---|---|---|---|
| A | 3,330 | 123 % | 123 | 136 | 139 | 36 % | 164 | 271 | 4,811 % | 16,567 |
| R16 | 3,479 | 76 % | 166 | 177 | 180 | 13 % | 238 | 2,213 | 476 % | 73,080 |
| R64 | 5,366 | 43 % | 159 | 173 | 174 | 5 % | 198 | 285 | 741 % | 6,146 |
| RN | 6,424 | 64 % | 132 | 145 | 146 | 7 % | 170 | 230 | 904 % | 7,057 |

Times are us. Per-round rows are in `archive/.../agg.md`. **The throughput and p99 columns are dominated by stalls**: in 8 of the 20 cell runs a burst of multi-millisecond calls (p99 1.7 to 13 ms, max up to 2.6 s) cut cps to 2,300 to 4,400, in every cell and every round position without a pattern (A rounds 1, 3, 4; R16 1, 2, 3; R64 2, 3; RN 1, 2). Whole-host CPU busy was 0.6 to 2.8 % in the 2 s sampled before and after every cell (`progress.txt`), so the cause is not visible from this host's CPU load; the other processes on the host (two other `kds_server`s, `sqlservr`, Oracle) were running. Unexplained, and stated as such.

**Undisturbed rounds** (post-hoc: cell runs with p99 < 300 us; A rounds 2, 3, 5, R16 4, 5, R64 1, 4, 5, RN 1, 3, 4, 5; note A round 3 has cps 3,208 from one 1 s stall in 30,000 calls and p50 137):

| cell | p50 per round | p0 | p25 | p90 | p99 | cps per round | server process CPU us/call |
|---|---|---|---|---|---|---|---|
| A | 139 / 137 / 138 | 121 | 136 | 162 | 244 | 6,573 / 3,208 / 6,737 | 11.0 |
| R16 | 178 / 179 | 166 | 177 | 203 | 285 | 5,302 / 5,298 | 28.3 |
| R64 | 174 / 174 / 174 | 159 | 173 | 198 | 264 | 5,366 / 5,415 / 5,381 | 24.3 |
| RN | 146 / 146 / 146 / 146 | 132 | 145 | 170 | 229 | 4,081 / 6,439 / 6,424 / 6,443 | 19.2 |

Within-cell p50 spread here is 1 to 2 us (R16 1 us, R64 0, RN 0, A 2). Against it: R16 - A = +40 us, R64 - A = +36 us, RN - A = +8 us at p50 (+29 %, +26 %, +6 %). In undisturbed rounds, calls per second as `1e6 / mean` is within 2 % of the cps shown for rounds without a long stall (5,300 to 5,400 for R64, 6,600 for A).

The p50 delta is thus: **recipe above plain is beyond the undisturbed-round floor (about 2 us) and inside the all-round floor (about 50 us)**. The all-round floor is set by A round 4 (p50 187) and R16 round 2 (p50 201), the two runs where the disturbance moved the body of the distribution, not only its tail.

## 4. Where the difference goes

| component | A | R64 | R16 | RN | basis |
|---|---|---|---|---|---|
| client round trips | 1 | 4 | 4 | 1 | the cell definitions |
| p50 (us, undisturbed) | 138 | 174 | 178 | 146 | section 3 |
| p50 minus the plain write (us) | 0 | +36 | +40 | +8 | |
| of it, round trips (R64 - RN) | | 28 (3 extra trips, about 9 us each) | | | R64 and RN do the same engine work |
| of it, engine work and parse (RN - A) | | 8 | | | |
| server statement CPU per call, `sys.statement_stats` (us): the write | 4.2 | 3.8 | 4.7 | 3.6 | whole run incl. warmup, median of rounds |
| `BEGIN` / `COMMIT` | | 0.5 / 0.7 | 0.6 / 0.8 | 0.5 / 0.6 | |
| the token insert | | 2.9 | 7.2 | 2.8 | |
| sum of statement CPU (us) | 4.2 | 7.9 | 13.3 | 7.5 | |

**About 28 of R64's 36 us (78 %) are three extra round trips; about 8 us (22 %) are the engine work and the parse of the extra statements**, which is consistent with the statement CPU the engine books for them (3.7 us for R64 over A's write, 9.1 us for R16) once client-side frame building is added. **R16 over R64 is +4 to 6 us at p50**: the `char(16)` token insert costs 7.2 us of statement CPU against 2.9 for the int64 one (a unique index insert beside a hidden Keystone against a Keystone-only row), and the frame is 10 bytes longer. The write itself is 3.6 to 4.7 us in every cell; sitting inside an explicit transaction does not change it beyond that spread. The unique check and the token row's index are the whole of the R16-R64 gap, 4.3 us of CPU, and nothing in R64 pays an index at all: its token is the tuple key. RN has the recipe's engine work for one round trip and costs 8 us above a plain write: **pipelining the recipe, where a client can, removes about 78 % of its premium.** (The writes' `sys.statement_stats` rows are cumulative over the run including the 1,000 warmup calls; `BEGIN`/`COMMIT` are booked as statements.)

## 5. Waits

Cumulative `sys.wait_stats` totals (the NULL-core row) differenced over the measured phase of each cell run; per call, median of the undisturbed rounds:

| event | A | R16 | R64 | RN |
|---|---|---|---|---|
| `commit.wal_flush` count x, us per call | 1 x, 124.8 | 1 x, 122.2 | 1 x, 123.3 | 1 x, 122.4 |
| `sched.run_queue` count x, us per call | 1 x, 0.06 | 4 x, 0.24 | 4 x, 0.26 | 4 x, 6.72 |
| `sysio.checkpoint`, `sysio.wal_write` | 0 | 0 | 0 | 0 |

**One group-commit sync per call in every cell: about 123 us of every call, 89 % of the plain write's 139 us p50 and 70 % of the recipe's 174 us.** The recipe adds no sync: its `BEGIN`, insert, write and `COMMIT` are one transaction with one commit record, so the durability wait is the same 123 us, and what grows is the client's side (round trips) and a few microseconds of statements. `sched.run_queue` counts one park per statement (4 against 1); RN's 6.7 us per call is the reactor taking the pipelined frames back to back and parking the later ones behind the earlier ones, within the total. The other components of the decomposition (write statement, read, lock or conflict wait) are 0 to 5 us of statement CPU (section 4) and no lock wait occurred (no `lock.*` event in any cell). The rest, client and socket round trip, is the remainder: A 139 - 125 - 4 = about 10 us, R64 174 - 123 - 8 = about 43 us.

## 6. What this teaches about the engine

1. **At `group`, the recipe is a client-latency cost, not an engine one.** It adds statements, not syncs; the engine's added CPU is 4 us for an int64 token and 9 us for a `char(16)` token, and an int64 token (the Keystone) is cheaper than a unique index by 4.3 us of CPU (EL-Q4's two forms; EL-Q4's other axis, `sys.tables.next_id` moving for a token at or above the mark, is inside R64's 2.9 us, since the counter-numbered tokens always are above it, and is not separated).
2. **The 20 % engine share is also what a built-in token (E3) could at most remove**, since its own cost would be above zero; the 78 % round-trip share is what a client's pipelining already removes with no engine change. This is evidence for EL-Q2 (a), not a decision.
3. **Honest limit.** The question EL-Q2 (a) asks needs a quiet floor smaller than the delta, and on this host the all-round floor (50 us) is larger than the delta (36 to 42 us) because of unexplained stalls in 8 of 20 cell runs. The undisturbed-round reading (floor 1 to 2 us) is post-hoc. A re-run on a host with nothing else running would settle which reading stands.

## 7. What was cut, and what overlapped

- **No `strict` rung and no `cores = 2`**: only `group`, one core, as asked. This is not the extreme of the durability axis (rule 4b).
- **No saturation cell**: one client, serial. The cells measure latency of one call at depth 1, not a throughput limit; no bound was approached (the server's process CPU is 11 to 33 us per call at 4,000 to 6,500 calls per second, under 20 % of one core).
- **One cardinality**: the row-set-size sweep (200, 1K, 10K) does not apply to a point write on one row and one fresh token insert; the token tables grew to 31,000 rows over each run and the per-call figures at the warmup edge and the end of a run are not separated.
- **The first attempt (4 minutes, same driver, no gate) was discarded**: another session's `kds_tests` run and Debug builds overlapped it (load average 7 to 13 at its end; rounds 3 to 5 had p99 of 3 to 13 ms and cps of 1,100 to 3,500). Its raw files stayed in `/home/ukjin/bench-runs/el-s0/runs_contaminated/` and are not archived or used. The reported run is a second one, with a gate before every cell (no `kds_tests`, `ctest`, `cc1plus`, `cmake`, `ld` process and whole-host CPU below 12 % over 2 s); the gate held 4 polls at the start. **The coordinator's notice of Debug builds and a short test run on all CPUs gave no timestamps, so the overlap is not established from the notice; what is established** is that the gate saw a test process until about 23:19:30 and none after, and no sampled before-or-after reading of any reported cell shows CPU above 2.8 %. A burst shorter than the 2 s samples that fell inside a cell cannot be excluded, and is what the stalls in section 3 may be.
- The server's CPU per call is the process's `utime + stime` from `/proc/<pid>/stat` over the measured phase, in 10 ms ticks over 30,000 calls (about 0.3 s of CPU per cell run); it includes the WAL writer and I/O threads and is higher in the disturbed rounds (up to 37 us in A and R16). The undisturbed-round value is the one used above.

## 8. Archive

`bench/v3.5.1/archive/el-s0-recipe-cost-v3.5.1-147-g41da315bf/`: `cells/<cell>_r<round>/out.json` (per-call percentiles, wait deltas, statement stats) and `kds.conf`, `progress.txt` (gate polls, load and busy readings per cell), `start.txt`, `end.txt`, `agg.md` (every per-round table, in full), `agg_clean.md`, `bin.sha256`, `driver/`. Data files and WAL are not archived. Re-run: `KDS_TOOLS=<worktree>/tools driver/run_all.sh` after copying `kds_server` to `bin/`.
