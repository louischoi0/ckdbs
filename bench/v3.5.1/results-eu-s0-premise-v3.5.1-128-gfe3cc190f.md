# EU-S0 premise: exec::Compile is 15 % of a point read's server CPU and 0.2 µs of a point write's; the written-order compile and name resolution are each under 2 %

| | |
|---|---|
| Executed | 2026-11-29, 08:59 to 09:08 UTC (cells 08:59:36 to 09:05:55, the probe 09:06) |
| Branch / commit | `worktree-plan-cache-exploration-workorder` at `fe3cc190f` (`v3.5.1-128-gfe3cc190f`); the worktree was clean |
| Binary measured | `kds_server_spike`, sha256 `b7d399249b81f446531e5f1141ad00da138c6c13c61b9978e19881954a023c6c`, mtime 2026-11-29 03:57:34 -0500 (08:57:34 UTC), newer than HEAD's commit time (03:54:15 -0500). Built by the caller from a `git archive` of `fe3cc190f` plus **uncommitted spike counters** (`archive/.../spike/eu_spike.hpp`, `eu_spike_patch.py`, EU-R4: never committed). Copied to `/home/ukjin/bench-runs/eu-s0/bin/` before the first cell; every server started from the copy |
| Control binary | `kds_server_plain`, sha256 `bd48468120aaada35be93b5726311235976c7902540b01557b6478b562cbf413`, mtime 2026-11-29 00:47:45 -0500. The caller states its engine sources equal the spike's less the counters; **not verified here** (the last `src`/`include` commit, `9dd49c0ff`, is older than its mtime) |
| Harness | `eqbench`, sha256 `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`, seed 1, `--kds-durability group` |
| Device | data files and WAL under `/home/ukjin/bench-runs/eu-s0/runs/<cell>/data`, `/dev/mapper/fedora-root`, xfs (`df -T`), not tmpfs |
| Build / config | release; `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`, `cores` 1 or 4; a fresh server and data dir per cell |
| Host | Intel Core Ultra 7 270K Plus, 24 CPUs, hybrid. Server `taskset` 0-1 at `cores = 1` and 0-3 at `cores = 4` (the core-scaling runs' pinning); harness on CPUs 16-23. Quiet gate: no `cc1plus`, `cmake --build`, `ctest` or `cargo build` at any cell's start or end (`host.txt` per cell; the gate held no cell); load average 0.6 to 2.0 |
| Time | measurement 7 minutes of the 20-minute stage budget, no gate hold |
| Archive | `bench/v3.5.1/archive/eu-s0-premise-v3.5.1-128-gfe3cc190f/`: per cell `out.json`, `meta.txt`, `stats.txt`, `host.txt`, `kds.conf`; `driver/` holds the scripts, `analysis.md` (every table, full) and the probe's inputs; `spike/` holds the counters. Data files and WAL are not archived |

**Reading rules.** Counters are whole-run sums and **include each driver's load phase** (s0's 160,216 updates are the measured phase, but s3's 19,024 inserts are 19,000 load rows, and so on). `sys.*` statements are excluded from every `calls`/`cpu_us`/`compile_us` sum; the harness's own check statements (`COUNT(*)` and the like, one to four calls each) are not separable and stay in. `compile_us` is NULL for every INSERT in `sys.statement_stats`, so an insert has no `compile_us` and its only spike figure is the materialisation. A spike part is by statement *kind* (the text's first keyword), not by shape. `r_k` below is `spike_ns / statement_stats calls of kind k`; the spike's own call counts are in the archive's `analysis.md` table A and differ from the statement_stats counts by under 2 % (s5 UPDATE: 470,665 spike against 462,498 stats). *(Corrected at review: the difference is not refused statements - `RecordStatement` books a refusal as a call, `src/server/command_dispatcher.cpp:1696` - but re-runs: a write that waits on a row, is claimed first (EN), or is re-run for a stale descent or a pool drain is dispatched again through `DispatchAndStage` (`command_dispatcher.cpp:516`, `:609`, `:1191`, `:1228`) and compiles again, while `sys.statement_stats` records the statement once. SELECTs show no difference. So `r_k` is per statement, re-run compiles included.)* **P2's write figures are not measured**: the resolve counter sits in `CompileBlock`'s bind loop only, and an `UPDATE`, `INSERT` or `DELETE` resolves its relation in the dispatcher (`command_dispatcher.cpp:8205`, `:13075`, `:18220`, `:18473`, `:18673`), outside every counter; the 0 below for those kinds is "not counted", not zero.

## 1. What the run says

1. **exec::Compile is the only cut with a share, and the share is the point read's.** On the server-CPU line (EU-Q1 (a), reported, not chosen) `exec::Compile` is **15.0 % of a SELECT's CPU pooled over the six scenarios at `cores = 1` (14.6 % at 4)**, 21.3 % in s5 at 1 core (17.3 % at 4), where 805,449 point selects at 3.80 µs are 96 % of the SELECT calls; it is 1 % to 5 % in s0, s1, s2, s3 and s4, whose SELECT mix is scans, aggregates and joins (CPU per call 21 to 206 µs). Updates and deletes take `CompileWhere`, **0.17 to 0.27 µs a call, 2 % to 7 % of their CPU** (EU-Q3 (b)'s extension; (a) gives them nothing). An INSERT has no chain.
2. **P1 (the written order compiled first) is not a share.** `written_first` fires on 4 to 280 calls a cell (reordered blocks only); per counted call it is 1.2 to 1.9 µs in s1 to s3 (3.9 to 4.0 µs in s5's 4 and 11; a counted call is any compile of a planned block followed by another order's, a search's included), and the whole of it is **0.0 % to 0.4 % of a kind's CPU in every cell**. Whether the reordered shapes themselves reach 5 % is unmeasured (the spike counts by kind). *(Added at review: archive table I points at shapes it may reach. s3's `SELECT ... FROM s3_loans JOIN s3_users ... WHERE s3_users.id = 156` - 220 calls against 241 counted - books 4.00 µs of `compile_us` on 8.05 µs of CPU, where the cell's other two-relation join books 2.65 µs; s1's `... FROM s1_model_results AS r JOIN s1_models AS m ... WHERE r.model_id = 1` books 4.07 µs on 18.42 µs. If the counted calls are theirs, 1.27 µs and 1.60 µs are about 16 % and 9 % of those shapes' CPU. Estimate: the attribution holds for s3 (basis: the 220 against 241 counts and the doubled `compile_us`; confidence medium); s2's 160 counted calls match its two walk-bound joins exactly, 100 + 60 calls at 188 and 295 µs.)*
3. **P2 (resolution) is under 2.1 % everywhere**: 0.07 to 0.14 µs a call at `cores = 1`, against 0.8 to 2.4 µs for the whole `exec::Compile` it sits inside. It is a ceiling: the counter includes the catalog calls P2 would still make to revalidate.
4. **A kept parse's materialisation is a larger share than P2 and is a cut nobody listed**: 0.10 to 0.68 µs a call, **3.4 % to 11.3 % of an update's, insert's or delete's CPU** (the s5 `UPDATE s5_stock SET ... CASE ...` shape costs 0.66 µs to materialise). It is the one part that touches an INSERT (4 % to 6 % of its CPU). The order's cut list has no row for it.
5. **The two lines disagree about who reaches 5 %.** On the server's CPU, P3 reaches it for SELECT (s5), UPDATE (s2, s0 at 1 core) and DELETE (s5 at 1 core); on the client's p50 it reaches it for point and join-by-key SELECTs (5.3 % to 12.6 %) and for **no write**, because a write's client p50 is 138 to 146 µs of group-commit wait (0.1 % to 0.2 %).

## 2. Per kind: c_k, compile, and the spike's parts (cores = 1, then 4)

`c_k` is `sum(cpu_us) / sum(calls)`; the spike columns are µs a call of kind k. Pooled is every cell summed, call-weighted, so **it is s5's point selects and s0's updates**; the driver-mix pool takes SELECT from s1, s3, s4 and the writes from s0, s2, s5 (the order's §2).

| pool | cores | kind | calls | c_k µs | stats compile_us/call | P3 (Compile; CompileWhere for upd/del) | P2 resolve | P1 written-first | materialize |
|---|---|---|---|---|---|---|---|---|---|
| all six | 1 | select | 835,848 | 5.49 | 1.31 | 0.822 | 0.075 | 0.001 | 0.169 |
| all six | 1 | update | 628,814 | 5.56 | 2.03 | 0.208 | 0 | 0 | 0.551 |
| all six | 1 | insert | 988,741 | 4.19 | NULL | 0 | 0 | 0 | 0.212 |
| all six | 1 | delete | 27,451 | 3.28 | 1.06 | 0.185 | 0 | 0 | 0.212 |
| all six | 4 | select | 1,421,962 | 6.74 | 1.53 | 0.986 | 0.083 | 0.001 | 0.188 |
| all six | 4 | update | 983,485 | 8.54 | 2.25 | 0.199 | 0 | 0 | 0.591 |
| all six | 4 | insert | 1,271,701 | 6.07 | NULL | 0 | 0 | 0 | 0.235 |
| all six | 4 | delete | 45,594 | 4.81 | 1.03 | 0.182 | 0 | 0 | 0.182 |
| driver mix | 1 | select (s1,s3,s4) | 14,665 | 65.75 | 1.62 | 1.185 | 0.095 | 0.048 | 0.163 |
| driver mix | 4 | select (s1,s3,s4) | 14,665 | 69.21 | 1.62 | 1.185 | 0.101 | 0.043 | 0.179 |

(Corrected at review: the `cores = 4` "all six" rows first printed here left `s0_c4` out - 1,420,727 selects at 6.54 µs, 802,425 updates at 9.51 µs, 1,049,594 inserts at 6.02 µs; the rows above are archive table B's, which sum all six cells. The driver mix's update, insert and delete rows differ from "all six" only in dropping the load-dominated insert calls of s1, s3, s4: insert c_k 4.36 and 6.23 µs; archive table B.)

## 3. Shares and W per cut

Shares are `r_k / c_k`. W is `0.45 r_sel/c_sel + 0.25 r_upd/c_upd + 0.20 r_ins/c_ins + 0.10 r_del/c_del`; **a direction, not a bar** (`CLAUDE.md`, 2026-11-28). **Cuts overlap**: P3's `exec::Compile` contains P2's resolution and P1's written-order compile, so the columns do not add. A cell with no DELETE or UPDATE covers less than weight 1.00; only s5 holds all four kinds.

**s5 alone (the one cell with all four kinds; server CPU line)**

| cut | cores | select share | update share | insert share | delete share | W |
|---|---|---|---|---|---|---|
| P1 written-first | 1 | 0.0 % | 0.0 % | 0 | 0.0 % | 0.0 % |
| P1 written-first | 4 | 0.0 % | 0.0 % | 0 | 0.0 % | 0.0 % |
| P2 resolve | 1 | 2.0 % | 0 | 0 | 0 | 0.9 % |
| P2 resolve | 4 | 1.5 % | 0 | 0 | 0 | 0.7 % |
| P3a `exec::Compile`, SELECT only (EU-Q3 (a)) | 1 | 21.3 % | 0 | 0 | 0 | 9.6 % |
| P3a | 4 | 17.3 % | 0 | 0 | 0 | 7.8 % |
| P3b + `CompileWhere` for update and delete (EU-Q3 (b)) | 1 | 21.3 % | 3.2 % | 0 | 5.7 % | 11.0 % |
| P3b | 4 | 17.3 % | 2.2 % | 0 | 3.8 % | 8.7 % |
| materialize (kept parse) | 1 | 4.4 % | 11.3 % | 5.9 % | 6.5 % | 6.6 % |
| materialize | 4 | 3.3 % | 7.1 % | 4.0 % | 3.8 % | 4.4 % |
| reference: stats `compile_us`, whole span | 1 | 34.3 % | 38.5 % | n/a | 32.4 % | |
| reference: stats `compile_us`, whole span | 4 | 26.9 % | 26.2 % | n/a | 21.3 % | |

**Pooled W (covered weight 1.00)**

| pool | cores | P1 | P2 | P3a | P3b | materialize |
|---|---|---|---|---|---|---|
| all six, call-weighted | 1 | 0.0 % | 0.6 % | 6.7 % | 8.2 % | 5.5 % |
| all six | 4 | 0.0 % | 0.6 % | 6.6 % | 7.5 % | 4.1 % |
| driver mix | 1 | 0.0 % | 0.1 % | 0.8 % | 2.3 % | 4.3 % |
| driver mix | 4 | 0.0 % | 0.1 % | 0.8 % | 1.7 % | 3.1 % |

The spread between pools (P3a W 6.7 % against 0.8 %) is the finding of this table: **W is a statement about the mix, and the mixes disagree by 8x.** s5's point selects carry a 0.8 µs compile on 3.8 µs of CPU; the driver mix's SELECTs are 66 µs scans and aggregates on which the same 1.2 µs is 1.8 %. The order's own estimate (reads carry most of W) holds in the all-six pool (P3a 6.7 of P3b's 8.2 points) and does not in the driver mix, where the update and delete terms (1.5 points) are the larger part of P3b's 2.3.

**Per-cell W at `cores = 1` (P3b, covered weight in brackets)**: s0 1.9 % (0.90), s1 0.8 % (0.65), s2 3.9 % (0.90), s3 1.9 % (0.65), s4 0.6 % (0.65), s5 11.0 % (1.00). The `cores = 4` cells are in the archive.

## 4. EU-Q1's two lines and EU-Q2's 5 % bar (marked, not chosen)

**Line (a), server CPU a call: a share of `c_k`** (table D of the archive, per cell and kind):

| cut | reaches 5 % in | stays under 5 % in |
|---|---|---|
| P1 | none (max 0.4 %, s3 select) | all |
| P2 | none (max 2.0 %, s5 select at 1 core) | all |
| P3 `exec::Compile`, SELECT | **s5 21.3 % (1 core), 17.3 % (4)** | s0 1.2 %, s1 1.9 %, s2 4.8 % and 4.5 %, s3 4.2 % and 3.9 %, s4 1.4 % |
| P3 `CompileWhere`, UPDATE | **s2 7.2 % (1), 6.4 % (4); s0 5.4 % (1)** | s0 4.0 % (4), s5 3.2 % and 2.2 % |
| P3 `CompileWhere`, DELETE | **s5 5.7 % (1)** | s5 3.8 % (4) |
| materialize | **update s0 5.3 %, s2 7.1 %, s5 11.3 %; insert s5 5.9 %; delete s5 6.5 %** | select, and insert 3.4 % to 4.7 % elsewhere |

**Spike overhead bears on the borderline cells.** The timers add 0.095 µs to a SELECT's `compile_us` and about 0.065 µs to an UPDATE's and a DELETE's (section 7), so P3 is overstated by up to that much (it is an upper bound on the Compile counter's own inflation, which holds only the resolve timers). Applied to s5 at 1 core: SELECT 19.5 %, UPDATE 2.2 %, DELETE 3.8 %, W 8.8 % (P3a) and 9.7 % (P3b). **The SELECT verdict does not move; the update and delete cells that read 5.4 % to 7.2 % move to about 4 % to 5 %, so their 5 % reading is inside the measurement's own error.**

**Line (b), the client's p50, single-statement phases** (the shape's share of its phase's p50 using the cell's per-call r; `compile_us` whole-span in the last column for reference):

| cell | phase | p50 µs | P2 share | P3 share | compile_us share |
|---|---|---|---|---|---|
| s1 c1 | read-bar-lookup | 19.26 | 0.7 % | **9.6 %** | 12.3 % |
| s1 c1 | read-join-point | 21.44 | 0.7 % | **8.7 %** | 11.1 % |
| s1 c1 | qps-bar-lookup-warm | 30.67 | 0.5 % | **6.1 %** | 7.8 % |
| s1 c1 | qps-point-join-warm | 23.72 | 0.6 % | **7.8 %** | 10.0 % |
| s1 c1 | read-bar-range | 64.91 | 0.2 % | 2.9 % | 3.7 % |
| s1 c4 | read-bar-lookup | 15.10 | 1.1 % | **12.6 %** | 16.2 % |
| s1 c4 | read-join-point | 18.21 | 0.9 % | **10.5 %** | 13.4 % |
| s3 c1 | pk-user | 30.60 | 0.3 % | 4.1 % | 5.4 % |
| s3 c1 | loans-by-user | 22.28 | 0.4 % | **5.6 %** | 7.4 % |
| s3 c1 | join-loan-user | 18.60 | 0.5 % | **6.7 %** | 8.8 % |
| s3 c4 | pk-user | 29.41 | 0.3 % | 4.4 % | 5.8 % |
| s4 c1 | pk[declared] | 12.83 | 0.6 % | **6.4 %** | 9.5 % |
| s4 c1 | tape200[declared] | 15.32 | 0.5 % | **5.4 %** | 8.0 % |
| s4 c4 | pk[declared] | 14.85 | 0.5 % | **5.3 %** | 7.9 % |
| s0 c1 | account-update | 138.36 | 0 | 0.2 % | 1.1 % |

The single-statement phases above (one statement a client operation) have these latency distributions:

| cell | phase | ops | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|---|
| s1_c1 | read-bar-lookup | 200 | 18.6 | 19.1 | 19.3 | 23.1 | 49.5 |
| s1_c1 | read-join-point | 200 | 20.2 | 21.1 | 21.4 | 32.8 | 56.4 |
| s1_c1 | read-bar-range | 200 | 57.0 | 63.8 | 64.9 | 83.2 | 179.7 |
| s3_c1 | pk-user | 200 | 25.5 | 30.3 | 30.6 | 39.5 | 70.6 |
| s3_c1 | loans-by-user | 200 | 19.7 | 21.3 | 22.3 | 35.1 | 55.7 |
| s3_c1 | join-loan-user | 200 | 16.4 | 18.0 | 18.6 | 35.1 | 38.1 |
| s4_c1 | pk[declared] | 240 | 11.6 | 12.7 | 12.8 | 13.2 | 20.3 |
| s4_c1 | tape200[declared] | 396 | 14.0 | 15.1 | 15.3 | 20.2 | 34.6 |
| s0_c1 | account-update | 160,210 | 116.0 | 135.5 | 138.4 | 224.1 | 464.2 |
| s0_c1 | trade-insert | 160,210 | 118.3 | 137.1 | 140.0 | 231.6 | 467.4 |

(The `cores = 4` rows are in the archive's `driver/lat.md`.) **s5's phases are whole transactions** (new-order p50 865 µs, payment 241, order-status 70, delivery 1,185 at 1 core), so no per-kind client share exists for s5's DELETE, and the p50 line has no row for update, insert or delete except s0's: those two clients wait 138 to 146 µs for the group commit, so **on line (b) no write cut can reach 5 %**.

## 5. (iv) The repeat census, for EU-Q4

`sys.statement_stats` is one row per shape binding, summed over every session. Calls per row, SELECT/UPDATE/INSERT/DELETE, `sys.*` excluded:

| cell (cores 1) | shape rows | calls | mean calls / shape | median | shapes under 10 calls | calls in those |
|---|---|---|---|---|---|---|
| s0 | 11 | 362,714 | 32,974 | 1,032 | 3 | 3 |
| s1 | 28 | 33,993 | 1,214 | 52 | 9 | 24 |
| s2 | 19 | 45,307 | 2,385 | 1,135 | 0 | 0 |
| s3 | 19 | 21,722 | 1,143 | 220 | 4 | 6 |
| s4 | 28 | 70,852 | 2,530 | 418 | 6 | 22 |
| s5 | 38 | 1,946,266 | 51,218 | 26,455 | 9 | 13 |

At `cores = 4` s0 reads 36,764 / 1,032 and s5 82,802 / 45,197 (s1-s4 are identical to 1 core: the same ops). **Every cell's median is above 10 by a factor of 5 to 2,600, and the shapes under 10 calls are harness checks and DDL, 3 to 24 calls a cell.** Two limits: a row sums sessions, so s5's per-session count is its calls divided by about 4 terminals (still thousands); and the statistics cannot say whether a row was run from a named (kept) statement or an unnamed one. EU-Q4's threshold (about 10) is not approached by any scenario here, so **S0's data gives no reason to revisit P4's exclusion** on the premise that the harness prepares each shape once; whether a *real* client does is not something these drivers can say.

## 6. Reconciling the probe's 0.85 µs with CX-S6's 1.12 µs

All three figures are the same shape class, `SELECT * FROM s1_daily_bars WHERE id = ?`, at `cores = 1`, but three different spans and three different binaries:

| span | figure | source |
|---|---|---|
| `compile_us`, a kept parse, plain binary (the premise, §0.1) | 0.85 µs | probe, unarchived |
| `compile_us`, a kept parse, **spike** binary, 472 calls | 1.04 µs | `s1_c1/stats.txt`; the spike adds 0.07 to 0.12 µs a call (section 7), so about 0.95 µs |
| `exec::Compile` alone, **spike**, an unnamed statement, 2,000 calls | **0.749 µs**, of which resolution 0.085 | `probe_s1_c1`, `meta0` to `meta1` deltas (the 2,000-statement `-f` file shares one connection, so its `compile_us`, which includes the parse, is not comparable) |
| `exec::Compile` alone, CX-S6 | 1.12 µs | `results-cx-s6` §8, an older engine |
| the three-relation join by key, `exec::Compile`, spike | 1.93 µs (2,000 calls, 6,000 resolutions); `compile_us` 2.11 µs, 4.40 µs of CPU | probe; s1_c1 row |

So the premise's `compile_us` of 0.85 µs is **not below** the `exec::Compile` of this tree: the latter is 0.75 µs with timers in (about 0.66 µs after removing the timers' own 0.09 µs), which is inside the 0.85 to 1.04 µs whole span with 0.2 to 0.3 µs left for everything else in the span (the materialisation alone is about 0.2 µs for a SELECT here). CX-S6's 1.12 µs was another engine state and harness (A7); this run does not establish why it was higher. **What this tree's `exec::Compile` costs is 0.66 to 0.75 µs for a point read**, below CX-S6's figure and inside the premise's whole-span figure.

## 7. cores = 4 against cores = 1, and the spike's own cost

**Per-call compile at four cores.** Pooled, `compile_us` a call is 1.17x (SELECT, 1.31 to 1.53 µs), 1.11x (UPDATE), 0.97x (DELETE); the spike's `exec::Compile` is 1.20x for SELECT and `CompileWhere` 0.96x to 0.98x. In the single-session cells (s0-s4) the ratio is **0.78x to 1.09x, nothing**. CX-S6's 1.5x to 1.8x at two cores is not reproduced; this run's `cores = 4` cells put four sessions on the server only in s5, and a ratio above 1.1x appears only there. **What does scale at four cores is everything else**: s5's CPU a call is 1.47x to 1.65x at 4 cores for all four kinds (SELECT 3.80 to 5.69 µs, +1.9 µs, of which compile is +0.2). A compile that is 1.2x dearer cannot explain a call that is 1.5x dearer, so **the per-call growth at four cores is not in the compile** on this evidence. One run per `cores = 4` cell, no repeat, so no floor exists for these ratios.

**Spike overhead and noise floor** (s5, `cores = 1`, `terminals = 4`, 30 s, interleaved P1 S1 P2 S2, then the main cell):

| run | binary | new orders/min | `mix` p50 µs | SELECT compile_us/call | UPDATE | DELETE | SELECT cpu/call | UPDATE | INSERT | DELETE |
|---|---|---|---|---|---|---|---|---|---|---|
| ov_P1 | plain | 48,272 | 1,306.7 | 1.21 | 2.17 | 0.99 | 3.65 | 5.68 | 3.80 | 3.14 |
| ov_S1 | spike | 52,903 | 1,305.1 | 1.33 | 2.24 | 1.06 | 3.80 | 5.80 | 3.87 | 3.27 |
| ov_P2 | plain | 49,529 | 1,316.5 | 1.22 | 2.16 | 1.00 | 3.66 | 5.64 | 3.80 | 3.16 |
| ov_S2 | spike | 52,978 | 1,271.1 | 1.30 | 2.22 | 1.06 | 3.79 | 5.78 | 3.85 | 3.29 |
| s5_c1 | spike | 53,534 | 1,284.8 | 1.30 | 2.23 | 1.06 | 3.80 | 5.81 | 3.87 | 3.28 |

The spike costs **+0.09 µs of `compile_us` on a SELECT (+7 %), +0.06 to 0.07 µs on an UPDATE and a DELETE, and +0.13 to 0.15 µs of CPU a call (+3.8 % on a SELECT)**, repeatable inside 0.03 µs across the three spike runs. Throughput does not show the cost: the spike's three runs (52,903 to 53,534, a 1.2 % spread) are **8 % to 10 % above** the plain binary's two (48,272, 49,529, 2.6 %), the wrong sign for an overhead and four to eight times the within-binary floor. The two binaries differ by more than the counters (the plain one is a different build); **the throughput comparison is therefore inconclusive and no tps claim is made about the spike**, while the per-call server figures, which are binary-internal ratios of two parts of one run, stand with the floor above.

## 8. What the run teaches, and what it does not

- **The compile cost lives in the point statements of a high-rate mix, which is where the removable share is large.** Point SELECTs: 0.7 to 0.8 µs of 3.0 to 3.8 µs of CPU on s5's shapes, 38 % to 45 % of their CPU in whole-span `compile_us`. Scan and aggregate SELECTs (s1, s4) pay the same 1.1 to 1.4 µs and it is 1 % to 3 % of them.
- **P1 and P2 are small on the tested statements.** The statement counts reordered blocks the drivers rarely issue (s5: 4 and 11 reordered compiles, of 805,449 and 1,391,563 SELECTs), so a driver that runs a reordered shape often (s2's `customer-statement`, s3's three-relation joins) would be needed to price P1 per shape; the 1.2 to 1.9 µs per counted call is an upper bound on what P1 returns for those.
- **Materialisation (0.10 to 0.68 µs) is bigger than resolution (0.07 to 0.25 µs)** and the only part an INSERT pays; it is not a cut in the order.
- **A contradiction with a stated expectation.** The order's §2 expects "reads carry most of W". That holds in s5 and fails in the driver mix, where W's P3b is 2.3 % and the write terms are 1.5 of its 2.3 points. The order's §0.2 premise that the removable share has *grown* is not shown by this run (no prior measurement of the same shape with this harness exists).
- **Not decomposed by the spike**: the dispatch, the fingerprint, the borrow and the plan lookup have no counter; their sum is the residual between `compile_us` and (`exec::Compile` + materialisation), 0.3 to 0.5 µs a SELECT in s5 (1.30 - 0.81 - 0.17).

## 9. What was cut

- **The CX-S6 two-variant plan cell was not run** (optional, cut; the P1 share of a two-variant plan is therefore unmeasured).
- **Counters by shape**: the spike counts by kind. Per-shape `r` for the reordered joins, and any per-shape 5 % verdict on P1, are unmeasured.
- **One run per cell, no repeats**: the noise floor exists only for s5 at `cores = 1` (three spike runs); s0 to s4 are single short cells (1 to 8 s for s1, s2, s3, s4; s0 66 s with the driver's default `seconds = 60`), `cores = 4` has no floor. Cells s1 to s4 at the driver defaults are short; their per-shape `calls` are in the hundreds.
- **Row-count sweep (rule 9) does not apply**: the quantity measured is a per-call fixed cost of a statement; s1 ran at `bars = 10080` and s3 at `loans = 10000`, each at one size, and the point reads are by key. The cross-join and range shapes' growth with rows was not swept.
- **No PostgreSQL floor** was measured (rule 4: the floor is not the question of this stage); the baseline for this shape is the next run of this file (none exists before it). **No waits decomposition** (rule 3): this is a CPU decomposition; the waits of a statement are not what S0 asks.
- **The plain binary's equality of source** to the spike is the caller's statement, not checked.
- **The spike's counters** were not run against `--verify` or the suite (no engine code was changed here; `eqbench`'s own result checks all passed, 5 to 7 per cell, 0 failed).
- **Probe artefacts** `point.out` and `join.out` (2,000 statements' result rows) are not archived.
- **EU-S0 (i) and (ii)** (the input and invalidation census, the cause of the four-core compile) and the `critics-developer` review are not part of this stage's measurement and were not done here.
