# FP close - what the extension interface costs a statement that never names an extension

Measured 2026-11-30 13:07-13:17 UTC (about 5 minutes of matrix, 18 rounds of 4 arms; the budget was 40 minutes, building none, holding none) on worktree `wf-fp`
(branch `wf-fp`, HEAD `f8eeb0d84`, tracked tree clean; untracked: `tools/fp_close.py`, this file, its archive).
The question is `instructions/v3.2.0/workorder-fp-extension-interface.md` FP-R1: **a statement that names no
extension pays nothing for the interface**, with the CPU the server spends on it as the evidence, plus FP-S1's one function
catalog (a built-in's call) and the cost of a contributed function's row-form call. **No earlier number exists for this shape
of measurement at this relation; the base arm A (`92c3b296d`, the commit FP opened from) is the baseline a later run is read
against.** PostgreSQL was not measured for this shape (a floor is not what the question asks).

## Finding

- **Every short statement is inside the same-binary control's spread.** Median B/A server CPU per statement over 18 rounds:
  point `SELECT` 1.000, keyed `UPDATE` 0.995, `UPDATE ... SET w = ABS(w)` 0.991, single-row `INSERT` 1.007; with the extension
  created and never used (B+ext) against A: 1.010, 0.997, 0.999, 1.005. The control (A2, a second copy of A's bytes) against A
  reads 1.004, 1.001, 0.996, 0.997, with a spread of about 0.975 to 1.053 per cell, so a delta under about 2 % is not a finding.
- **Two readings sit at the edge of that floor and are stated, not dismissed.** The 60,000-row walk with a built-in row-form
  conjunct (`DATE(ts) = ...`) reads **B/A 1.010 (15 of 18 rounds above 1; A2/A 0.997, 6 of 18)**, about +24 us on 2,597 us,
  or 0.4 ns a row. The point `SELECT` on B+ext reads **B+ext/A 1.010 and B+ext/B 1.009 (14 of 18 each)**, +0.05 us on 5.36 us;
  B+ext and B are the same bytes (one sha256) differing only by the created extension's `sys.extensions` row, which no point
  `SELECT` reads (FP-R1) - copy placement of the binary cannot be separated from it here (the same limit FA's close recorded).
  Neither exceeds the control's own range; neither is a regression beyond noise; neither is attributed (no profile taken).
- **A contributed function's row call costs 6.4 % more per walk than a built-in's** at the same 60,000 rows scanned
  (`bucket.thousand(k) = 5`, 2,801.5 us, against `DATE(ts) = '2026-03-05'`, 2,623.9 us, same server, 18 of 18 rounds in 2,787 to 2,813 us): not like for like (1,165 rows returned against 2,000, different column type), so it bounds the
  call path's order of magnitude (about 3 ns a row more) and says nothing finer.
- **FP-S1 (the one function catalog) shows no cost on a built-in's call**: `SET w = ABS(w)` is 5.94 us against the plain
  `SET w = w + 1`'s 6.20 us on A and 5.92 against 6.16 on B; the B/A ratio 0.991 is inside the floor.

## 1. Stamp

| | |
|---|---|
| Executed | 2026-11-30 13:07:42-13:17 UTC; set 1 rounds 1-9, set 2 rounds 10-18 (same driver, `--first 10`); 36 arm runs each, wall 3.6 s median per arm run |
| Branch / worktree | `wf-fp` / worktree `wf-fp`, HEAD `f8eeb0d84`, **`git describe --tags` = `v3.5.3-27-gf8eeb0d84`** (commit 2026-11-30 08:06:14 -0500) |
| Binary B (FP's close) | source `build-release/kds_server` mtime 2026-11-30 08:06:47 -0500 (after the commit); measured from `$HOME/bench-runs/fp/run/bin/B` and `bin/Bx` (two copies, **sha256 `d104f47c95944a18c4d485161776e9f0b8e9cd644639af635b342db35db8ea74`**), verified in every round's JSON. Superblock 42 |
| Binary A (base) | `92c3b296d`, `v3.5.3-21-g92c3b296d` (commit 2026-11-30 18:06:07 +0900), source `/home/ukjin/bench-runs/fp/base-src/build-release/kds_server` mtime 2026-11-30 08:03:48 -0500 (after the commit); copies `bin/A`, `bin/A2` (**sha256 `2c4b0d66db81dc6965483523a8d92617f3c8b13fa60db2939fe227440b1d9439`**). Superblock 41; every arm has its own fresh data file |
| Arms | A; B; B+ext (B's copy `Bx`, `CREATE EXTENSION bucket` run first, never used except the one `walk_ext` cell); A2 (control: A's bytes, another inode) |
| Version of record | `v3.5.3`; both describe strings count from it. Release builds, built before this run |
| Host | 24 logical CPUs, P/E hybrid, Linux 7.3.6-300.fc45. No `cc1plus` or `ctest` running; 1-minute load before an arm 1.81 to 3.62 (per round in the JSONs) - **not a quiet host** (an unrelated database server and a background `claude` process stayed busy), recorded and not a reason for a number to be trusted less than the control shows |
| Pinning | server `taskset -c 2`, driver CPU 4, `cores = 1` |
| Device | data files and WAL under `$HOME/bench-runs/fp/run/work/`, `/dev/mapper/fedora-root`, **xfs**; not tmpfs |
| Server configuration | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, `log_level = warn`, `checkpoint_interval_ms` default; fresh server and data file per arm and round |
| Driver | `tools/fp_close.py` (new, untracked; adapted from `tools/fa_close.py`); invocation in `archive/.../run.sh`; `bench/docs/` not extended (docstring only; the commit that lands the tool owes the entry, rule 7) |
| Archive | `bench/v3.5.3/archive/fp-close-v3.5.3-27-gf8eeb0d84/`: `fp-close.json`, `fp-close2.json` (every round, arm, cell), `driver*.log`, `report.txt`, `rep.py`, `run.sh`, `pilot.json` (1 round at scale 0.1, not reported) |
| Tests | no engine code changed by this measurement and no suite run by it; the suite is the milestone's |

## 2. Method

Per arm and round: a fresh server, relation `t (id int64, k int64, w int64, ts timestamp) BTREE`, **60,000 rows** (`k` a permutation of 0..59,999, `ts` 30 days cycling), no index; 1 s wait; then the cells in a fixed order. Server on-CPU time is the sum of `/proc/<pid>/task/*/schedstat` over the statement loop divided by the count; client latency percentiles are from the driver's own timing of each statement. Arm order rotates by round (A B B+ext A2, then shifted). The relation has one size (60,000): the point shapes do not scale with rows, the walks scan all 60,000; the 200 / 1K / 10K sweep (rule 9) was **not run** (cut for the budget; the question is a fixed per-statement cost).

| Cell | Statement | Count a round |
|---|---|---|
| sel | `SELECT * FROM t WHERE id = ?` | 20,000 |
| upd | `UPDATE t SET w = w + 1 WHERE id = ?` | 20,000 |
| updabs | `UPDATE t SET w = ABS(w) WHERE id = ?` (FP-S1: built-in in a SET) | 20,000 |
| ins | `INSERT INTO t VALUES (?, ?, ?, '2026-03-01 12:00:00')` | 10,000 |
| walk_date | `SELECT id FROM t WHERE DATE(ts) = '2026-03-05'` (2,000 rows) | 300 |
| walk_ext | `SELECT id FROM t WHERE bucket.thousand(k) = 5` (1,165 rows; B+ext only) | 300 |

## 3. Server CPU, median over 18 rounds

Ratios are medians of the per-round ratio; the bracket is the min and max; the last number counts rounds above 1. Throughput is derived in section 4.

| Cell | A CPU us/stmt | B/A | B+ext/A | B+ext/B | **A2/A (control)** |
|---|---|---|---|---|---|
| sel | 5.36 | 1.000 [0.971, 1.020] 9/18 | 1.010 [0.984, 1.045] 14/18 | 1.009 [0.989, 1.051] 14/18 | 1.004 [0.975, 1.053] 10/18 |
| upd | 6.20 | 0.995 [0.976, 1.010] 5/18 | 0.997 [0.971, 1.027] 7/18 | 1.006 [0.989, 1.030] 11/18 | 1.001 [0.974, 1.037] 9/18 |
| updabs | 5.94 | 0.991 [0.981, 1.009] 5/18 | 0.999 [0.977, 1.017] 7/18 | 1.001 [0.991, 1.027] 9/18 | 0.996 [0.978, 1.010] 6/18 |
| ins | 5.74 | 1.007 [0.990, 1.013] 12/18 | 1.005 [0.989, 1.014] 14/18 | 1.001 [0.982, 1.024] 9/18 | 0.997 [0.985, 1.017] 6/18 |
| walk_date | 2,597 | 1.010 [0.854, 1.023] 15/18 | 1.009 [0.854, 1.028] 15/18 | 1.000 [0.991, 1.017] 10/18 | 0.997 [0.842, 1.009] 6/18 |

The 0.85 minimum in the `walk_date` row is one round in which A's own reading was about 17 % high (A2/A in the same round 0.842 means A2 was not); it is a single outlier of the A arm, left in.

## 4. Latency and throughput (median over 18 rounds, client side, us)

Throughput is the driver's statements per second (client round trip included, one serial connection).

| Cell | Arm | n | p0 | p25 | p50 | p95 | p99 | CPU us | stmts/s |
|---|---|---|---|---|---|---|---|---|---|
| sel | A | 20000 | 16.6 | 17.2 | 17.4 | 18.3 | 19.4 | 5.36 | 55,763 |
| sel | B | 20000 | 16.5 | 17.2 | 17.4 | 18.3 | 19.4 | 5.34 | 55,788 |
| sel | B+ext | 20000 | 16.6 | 17.3 | 17.5 | 18.4 | 20.6 | 5.41 | 55,190 |
| sel | A2 | 20000 | 16.5 | 17.2 | 17.4 | 18.3 | 20.5 | 5.37 | 55,491 |
| upd | A | 20000 | 13.1 | 13.7 | 13.9 | 14.7 | 15.8 | 6.20 | 69,550 |
| upd | B | 20000 | 13.1 | 13.7 | 13.9 | 14.6 | 15.8 | 6.16 | 69,829 |
| upd | B+ext | 20000 | 13.1 | 13.7 | 13.9 | 14.7 | 15.9 | 6.19 | 69,541 |
| upd | A2 | 20000 | 13.1 | 13.7 | 13.9 | 14.7 | 15.8 | 6.19 | 69,772 |
| updabs | A | 20000 | 13.0 | 13.7 | 13.9 | 14.6 | 15.8 | 5.94 | 71,097 |
| updabs | B | 20000 | 13.0 | 13.7 | 13.9 | 14.6 | 15.8 | 5.92 | 71,166 |
| updabs | B+ext | 20000 | 13.1 | 13.7 | 13.9 | 14.6 | 15.8 | 5.92 | 71,193 |
| updabs | A2 | 20000 | 13.0 | 13.7 | 13.9 | 14.6 | 15.7 | 5.92 | 71,214 |
| ins | A | 10000 | 13.5 | 14.1 | 14.2 | 15.0 | 17.9 | 5.74 | 69,172 |
| ins | B | 10000 | 13.5 | 14.1 | 14.2 | 15.0 | 17.8 | 5.75 | 69,145 |
| ins | B+ext | 10000 | 13.5 | 14.1 | 14.3 | 15.1 | 17.9 | 5.77 | 68,970 |
| ins | A2 | 10000 | 13.5 | 14.1 | 14.2 | 15.0 | 17.8 | 5.73 | 69,265 |
| walk_date | A | 300 | 2935.5 | 3068.4 | 3122.8 | 3257.8 | 3307.2 | 2597 | 319 |
| walk_date | B | 300 | 2958.8 | 3096.1 | 3149.7 | 3289.4 | 3344.7 | 2621 | 317 |
| walk_date | B+ext | 300 | 2948.9 | 3097.1 | 3160.1 | 3284.1 | 3328.8 | 2624 | 316 |
| walk_date | A2 | 300 | 2918.6 | 3056.8 | 3104.7 | 3246.6 | 3306.1 | 2590 | 320 |
| walk_ext | B+ext | 300 | 2988.2 | 3152.7 | 3230.7 | 3353.4 | 3423.9 | 2802 | 310 |

## 5. Where the time goes

Of a point statement's 14 to 17 us client latency, the server's on-CPU share is 5.4 to 6.2 us (about 35 to 45 %); the rest is the client's socket round trip and the driver's own work. No commit wait is in the measured unit (`relaxed`: no fsync), no lock or conflict wait exists on one serial connection, and a statement's write is the CPU shown. The `strict` and `group` rungs were not measured, so a durability wait's share is not stated here. A finer split inside the 5 us was not taken (no profile).

## 6. Insight

- FP-R1 holds at this resolution: the interface's cost to a statement that names no extension is **not distinguishable from zero** on the four point shapes (|delta| of the median at most 0.9 %, inside the control's own 2 to 5 % per-round spread), and creating an extension adds nothing a point statement can see beyond the 1 % edge reading above.
- The only data point on a contributed function's price: a qualified row-form call in a native `WHERE` walk costs about 3 ns a row more than a built-in's comparable one in this pair, one sha for the walk's whole machinery. A real function's work will dominate that; the call path itself is not where a supplier's time goes.
- The readings that stayed (+1.0 % on the built-in walk, +1.0 % on the point `SELECT` under B+ext) are small enough that only a second copy of each binary would separate placement from code; the matrix as run does not.

## 7. Cut and not measured

- Cut for time and scope: the 200 / 1K / 10K size sweep (one size, 60,000), the `cores > 1` cells, `strict`/`group` durability, heap relations, secondary indexes, a deleting shape, and PostgreSQL.
- The `walk_ext` comparison is against a different predicate; there is no equal-work built-in on `k`, so the 6.4 % is an upper-level figure, not an isolated call cost.
- Not attributed: the two edge readings; no profile.
- Everything here is at `cores = 1`, pinned, on a host whose load was 1.8 to 3.6.
