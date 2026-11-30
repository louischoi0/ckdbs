# EC close: a release server pays nothing for EC's engine seams

**Finding.** Interleaved A/B between `d1e735717` and `2ab3052f7` shows no measurable cost on either shape the seams could touch. The point `SELECT` at `cores = 1` differs by 0 to +1.1 % server CPU per statement, inside the same-binary (A2 vs A) spread of -1.1 to +0.6 %. The single-row `group` `INSERT` at `cores = 2`, the path that crosses the WAL writer's sync pass, differs by -0.8 % in its fast mode, against A2's -1.5 %. That cell is bimodal on every binary, including the control, and the mode mix is the dominant effect (section 3).

## 1. Stamp

| Item | Value |
|---|---|
| Executed | 2026-11-30, about 10:05 to 10:15 UTC |
| Branch / worktree | `wf-ec` (`.claude/worktrees/wf-ec`) |
| A (base) | `d1e735717`, `v3.5.2-31-gd1e735717`; `rel-base/kds_server`, sha256 `2c4b0d66db81dc6965483523a8d92617f3c8b13fa60db2939fe227440b1d9439`, built 2026-11-30 05:02:44 -0500 |
| B (head) | `2ab3052f7`, `v3.5.2-35-g2ab3052f7` (engine sources identical to `183c85129`); `rel-head/kds_server`, sha256 `e5789ab7b8a0f31a6ab0582a006026b7676cd1b50a9c9f4a5cf4eb877688266d`, built 2026-11-30 05:04:09 -0500, built from the committed head (the tree carries uncommitted doc edits, which no binary reads) |
| A2 (noise control) | a second copy of A's file, same sha256 as A |
| Binaries measured | copies `kds_A`, `kds_A2`, `kds_B` in `/home/ukjin/bench-runs/wf-ec/ec-close/`, hashes as above |
| Build type | Release (`build-release` outputs, prebuilt) |
| Device | `/dev/mapper/fedora-root`, xfs (a block device, not tmpfs); data files and WAL under `/home/ukjin/bench-runs/wf-ec/ec-close/work/` |
| Host state | load average 2.1 at the first cell, falling to 0.8; no `cc1plus` at start; not otherwise idle (a shared workstation) |
| Pinning | server `taskset -c 0-7` (P/E hybrid host), driver CPU 8 |
| Server configuration | `buffer_pool_frames = 65536`, `log_level = warn`, `checkpoint_interval_ms` default; cell 1 `cores = 1`, `durability = relaxed`; cell 2 `cores = 2`, `durability = group`; fresh data file and server per arm, cell and round |
| Driver | `/home/ukjin/bench-runs/wf-ec/ec-close/ec_ab.py` (and `ec_ins.py`, the same with cell 2 only), built on `tools/bn_census.py` `Server` and `tools/kwp.py`; not a `tools/` driver, so it is not documented in `bench/docs/` |

What changed between A and B, nothing on a statement's path: `CoreRuntime::Run` split into `BeginTurns` / `EndTurns` (reactor start and stop only), the WAL writer's thread-loop body moved into `Pass(bool wait)` (one call per sync pass), a defaulted argument on `WalManager::StartWriter`, one `CoreRuntime::Config` pointer read at open.

## 2. Method

Table `t (id int64, k int64, w int64) BTREE`, 10,000 rows loaded before the cell, 1 s settle. One round runs each arm once (A, B, A2, start rotated by round), a fresh server per arm and cell. Server on-CPU is the sum of `/proc/<pid>/task/*/schedstat` over the statement loop (so the WAL writer's thread counts), divided by the statement count; QPS and the percentiles are client-side.

| Cell | Statement | Statements per arm per round | Rounds |
|---|---|---|---|
| `sel200`, `sel1000`, `sel10000` | prepared `SELECT * FROM t WHERE id = ?`, keys cycling over the first 200 / 1,000 / 10,000 ids, after 2,000 warm-up statements each | 20,000 | 6 |
| `ins_group` | prepared `INSERT INTO t VALUES (?, ?, ?)`, one autocommit statement a commit, after 300 warm-up statements | 3,000 | 16 (6 in the first run, 10 in a second, insert-only run) |

Rule 9: the relation is 10,000 rows for all three, so the 200 / 1K / 10K axis here is the key range the lookups cycle over, not the relation's size. A pk point lookup does not scale with rows; the three cells are the evidence of that (5.3 to 5.5 us each). The `INSERT` is one cell, a per-statement cost with no row-count axis. Wall time was cut to fit the budget: one relation size, fewer rounds on the `SELECT` cells.

## 3. Results

### 3.1 Point SELECT by primary key, `cores = 1`, `relaxed` (6 rounds)

CPU in us per statement is a median (min to max over rounds); QPS is the client-observed rate. B/A and A2/A are ratios of medians.

| Cell | A CPU us | B CPU us | A2 CPU us | B/A | A2/A | A QPS | B QPS | A2 QPS |
|---|---|---|---|---|---|---|---|---|
| `sel200` | 5.37 (5.27 to 5.45) | 5.43 (5.32 to 5.54) | 5.31 (5.28 to 5.61) | 1.011 | 0.989 | 42,265 | 41,959 | 42,595 |
| `sel1000` | 5.45 (5.35 to 5.48) | 5.45 (5.39 to 5.58) | 5.48 (5.33 to 5.62) | 1.000 | 1.006 | 42,082 | 42,174 | 42,274 |
| `sel10000` | 5.41 (5.26 to 5.44) | 5.45 (5.32 to 5.54) | 5.38 (5.36 to 5.44) | 1.007 | 0.994 | 42,465 | 42,234 | 42,083 |

The noise floor from inside the run is A2/A, -1.1 to +0.6 %, with per-arm ranges of 2 to 4 % across rounds. B/A, 0 to +1.1 %, is inside it: no finding. QPS agrees (B/A 0.993, 1.002, 0.995; A2/A 1.008, 1.005, 0.991).

Client-side latency, us, median over rounds, 20,000 statements a round:

| Cell | Arm | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|
| `sel200` | A | 21.6 | 23.1 | 23.4 | 23.9 | 24.8 |
| `sel200` | B | 21.8 | 23.4 | 23.5 | 24.1 | 25.0 |
| `sel1000` | A | 21.6 | 23.2 | 23.4 | 24.0 | 24.9 |
| `sel1000` | B | 21.6 | 23.1 | 23.3 | 24.0 | 24.9 |
| `sel10000` | A | 21.6 | 23.2 | 23.4 | 23.9 | 24.6 |
| `sel10000` | B | 21.6 | 23.2 | 23.4 | 24.0 | 24.9 |

The shape of the distribution is unchanged (A2 rows match A's to 0.3 us and are in the JSON). Of the 23.4 us round trip, 5.4 us is server CPU; the rest is the client and the loopback socket, which the engine's seams do not touch.

### 3.2 Single-row autocommit INSERT, `group`, `cores = 2` (16 rounds)

The cell has two modes on every binary: a fast one near 6,200 statements/s and a slow one near 2,300 (server CPU 19 us vs about 50 us, a p99 of about 11 ms). Which mode a fresh server lands in is not controlled by this driver, and it occurs in A and in A2 as in B. It is a property of the two-core `group` path on this host that this run did not isolate (the cause is unmeasured; a plausible reading, not a finding, is that the WAL writer's sync pass and the committing reactor are placed on different core types within CPUs 0-7). Rows below are therefore reported per mode, with the mix.

| Arm | Rounds | Fast-mode rounds | Slow-mode rounds | Fast QPS median (range) | Slow QPS median (range) | All-round QPS median |
|---|---|---|---|---|---|---|
| A | 16 | 12 | 4 | 6,312 (6,081 to 6,480) | 2,456 (2,275 to 2,641) | 6,272 |
| B | 16 | 10 | 6 | 6,261 (4,548 to 6,512) | 2,216 (2,127 to 2,561) | 6,157 |
| A2 | 16 | 10 | 6 | 6,215 (6,043 to 6,588) | 2,451 (2,261 to 2,558) | 6,167 |

Fast mode, B/A 0.992 and A2/A 0.985: the pair is on the same side of A and B is the closer to it, so B's -0.8 % is inside the floor. The all-round median moves by -1.8 % (B) and -1.7 % (A2), the same delta for the same binary as A, an artifact of the mode mix (A 4 slow of 16, A2 and B 6 of 16; a 4/16 against 6/16 split is not distinguishable from chance at this count, and A and A2 are one binary). Slow mode, B/A 0.90, rests on 6 rounds against 4 and has A2/A at 1.00 on its own side of the range: B's slow rounds sit at 2,127 to 2,561 and A's at 2,275 to 2,641, overlapping. Not a finding at this sample, and not excluded either; see section 5.

Latency, us, median over rounds in each mode, 3,000 statements a round:

| Arm | Mode | p0 | p25 | p50 | p95 | p99 | CPU us per statement |
|---|---|---|---|---|---|---|---|
| A | fast | 134.8 | 146.3 | 149.3 | 181.1 | 227.2 | 19.2 |
| B | fast | 135.6 | 146.9 | 149.8 | 183.8 | 243.9 | 19.7 |
| A2 | fast | 135.4 | 147.5 | 151.9 | 184.7 | 260.0 | 20.9 |
| A | slow | 136.2 | 180.0 | 203.4 | 532.0 | 10,997 | 48.9 |
| B | slow | 144.1 | 193.1 | 217.1 | 574.6 | 11,325 | 56.1 |
| A2 | slow | 136.9 | 186.9 | 208.6 | 466.4 | 10,921 | 47.2 |

p0 is 135 us in the fast mode on all three: the floor of a commit that waits on a device sync and a cross-thread publish, unmoved by the seams.

## 4. Where the time goes

For the `SELECT`, the unit is 23.4 us, of which 5.4 us is server CPU and the remainder client and socket round trip; there is no durability, write, lock or conflict wait on a read at autocommit. For the `group` `INSERT`, a fast-mode statement takes 150 us of which 19 us is server CPU; the remaining 130 us is the commit's wait for the WAL writer's sync plus the socket round trip. That split was not decomposed further: `sys.wait_stats` was not read in this run, so the fsync wait and the round trip are not separated and no share is given for either.

## 5. What the run teaches, and what it does not

- The seams are outside the statement path, and the point `SELECT` confirms it to the resolution of the control (about 1 %, on a 5.4 us statement).
- The one seam on a hot path, `WalWriter::Pass(bool wait)`, runs once per sync pass, behind a device sync of about 130 us; in the fast mode the delta is below the control's. The only open reading is slow-mode `INSERT` at B/A 0.90 (6 rounds against 4), which this sample cannot separate from the bimodality; resolving it needs the mode pinned (for example by `reactor_cpus`), which was not done.
- Verdict: none measurable. No regression is claimed; the slow-mode comparison is unresolved.
- `cores = 4`, `strict`, the `UPDATE` and `DELETE` shapes, relation sizes other than 10,000 rows and a `sys.wait_stats` decomposition were not measured. PostgreSQL's floor was not measured for these shapes. No prior kdbs file carries this exact shape (10,000 rows, 20,000 point `SELECT`s, `group` `INSERT` at `cores = 2`), so A is the baseline and this run is the series the next close is read against. The tests were not run in this session (no code change was made).

Raw output: `/home/ukjin/bench-runs/wf-ec/ec-close/ec_ab_run1.json`, `ec_ab_ins.json`, `driver.log`, `driver_ins.log` (not archived under `bench/`: a narrower measurement).
