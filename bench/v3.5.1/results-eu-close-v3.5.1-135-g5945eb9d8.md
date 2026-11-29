# EU close: a point select costs 12 % to 16 % less server CPU and a join point read 27 % less, writes do not move, and range and wide scans on the same binary cost 28 % to 31 % and 9 % to 13 % more (resolved, named below)

| | |
|---|---|
| Executed | 2026-11-29, 09:59 to 10:39 UTC. Build of the rebuilt-OLD binary 10:12 (31 s). Windows: 1 = 09:59 to 10:11 (32 KDS cells and 2 PostgreSQL cells), 2 = 10:13 to 10:25 (42 cells), 3 = 10:27 to 10:39 (36 cells) |
| Branch / commit | `worktree-plan-cache-exploration-workorder` at `5945eb9d8` = `v3.5.1-135-g5945eb9d8` (NEW); milestone opened from `9951721b6` = `v3.5.1-127-g9951721b6` (OLD). Tree clean at the start; this file and its archive are the only additions |
| NEW | `kds_new`, sha256 `beae71e563189679366f39ac7f5482ada97d9882ab8edc9793ed66af0995aec6`, source `/home/ukjin/bench-runs/eu-close/build/kds_server` mtime 2026-11-29 04:58:00 -0500 (after the commit's 04:57:19), release (`-O3 -DNDEBUG`), built from `git archive 5945eb9d8` |
| OLD | `kds_old`, sha256 `bd48468120aaada35be93b5726311235976c7902540b01557b6478b562cbf413`, source `/home/ukjin/bench-runs/core-scaling/bin/kds_server` mtime 2026-11-29 00:47:45 -0500, release, built at `4ca8ec4ea`. **`git diff 4ca8ec4ea 9951721b6 -- src include CMakeLists.txt` is empty (checked here)**, so it is the opening commit's engine. `git diff 9951721b6 5945eb9d8 -- src include CMakeLists.txt` is 7 files, +354 -5: `exec/kept_chain.{hpp,cpp}`, `parser/kept_parse.{hpp,cpp}`, `server/command_dispatcher.{hpp,cpp}`, `CMakeLists.txt` |
| OLD-rebuilt (control, added here) | `kds_oldr`, sha256 `550ab28209e0c993ff57729de208694c1dcf44c64b0fe7e11923640114d7ca69`: `git archive 9951721b6`, release, built on 2026-11-29 at 10:12 with the same compiler and flags as NEW (tests and sim targets off, which do not enter `kds_server`). It separates **a change of engine source from a change of build**: `kds_old` and `kds_oldr` are one source |
| Harness | `eqbench` sha256 `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`, seed 1, `--kds-durability group`. All binaries copied to `/home/ukjin/bench-runs/eu-close/bin/` with sha256 before the first cell; every server started from the copy |
| Device | data files and WAL under `/home/ukjin/bench-runs/eu-close/runs/<cell>/data`, `/dev/mapper/fedora-root`, xfs (`df -T`), not tmpfs; data deleted after each cell |
| Server config | release; `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`, `cores` 1 (CPUs 0-1) or 4 (CPUs 0-3); fresh server and data dir per cell. Harness on CPUs 16-23. Host: Intel Core Ultra 7 270K Plus, CPUs 0-7 P-cores, governor `powersave` |
| Quiet gate | `host.txt` per cell: no `cc1plus`, `cmake`, `ninja`, `ctest`, `kds_tests` or `cargo` process at any cell's start (112 of 112); load average at starts 0.54 to 3.26. **A foreign idle `kds_server` (another project's, `/sts/kds.conf`, allowed on CPUs 0-23) ran throughout at 1.8 % of one CPU** (9 ticks in 5 s); not stopped. No gate hold. My own build ran only between windows 1 and 2 |
| Watchdog | `drv/wd*.sh`, a 60 s heartbeat file `wd.beat`; it never fired (no orphan) |
| PostgreSQL | 18.7 (Debian 18.7-1.pgdg13+5), `servers.sh pg-up 15832`, defaults, all processes pinned to CPUs 0-7 (`servers.sh pin`), harness 16-23, as `bench/v3.5.1/results-pg-core-scaling-v3.5.1-124-g23e092f1b.md` (branch `worktree-agent-acfdcde6a78208da6`). One run per shape, 10:10 to 10:11, same window as window 1's last cells |
| Time spent | about 50 minutes of wall clock from the first cell (09:59) to the last (10:39) plus the analysis and this file, inside the milestone's hour; the rebuilt-OLD build was 31 s; no gate hold. Cut: section 7 |
| Archive | `bench/v3.5.1/archive/eu-close-v3.5.1-135-g5945eb9d8/`: `runs/<cell>_<arm>_r<k>/` (`out.json`, `stats.txt` = `sys.statement_stats` with kind, calls, compile_us, cpu_us, total_us, shape_text, `host.txt`, `kds.conf`, `rc`, `stderr`; PostgreSQL's `nondefault-settings.txt`), `driver/` (cell, window and analysis scripts), `analysis*.md` (every table), `shapes.md` (per-shape server CPU), `phase-s1c*.md`, `bin.sha256`, `status` |

**Cells.** Names: `s5c1`/`s5c4` = scenario 5 `--set warehouses=2 --set terminals=4 --set seconds=30` at `cores` 1 / 4; `s1c1`/`s1c4` = scenario 1 `--set bars=10080`; `s3` = `--set loans=10000 --set indexed=1`; `s0`, `s2`, `s4` at their defaults. Windows 1 and 2 each ran s5c1, s5c4, s1c1, s1c4 three times per arm (window 1: OLD and NEW; window 2: OLD, NEW and OLD-rebuilt, arm order rotated each repetition, prefix `b`); window 3 ran s0, s2, s3, s4 three times per arm (prefix `c`, `cores` 1), and window 1 ran each of them once for OLD and NEW. **Every cell is a fresh server and data directory.** 110 KDS runs, 2 PostgreSQL runs.

**Reading rules.** Per-call figures are `sum(cpu_us) / sum(calls)` (or `compile_us`) over the `sys.statement_stats` rows of a class, `sys.*` rows excluded, whole run including each driver's load phase. Medians of three with [min-max]. **The floor is the OLD arm's three-run spread**, `(max - min) / median`; a second floor, **the build floor, is OLD against OLD-rebuilt** (one source, two builds). `r_k = c_OLD - c_NEW` (a positive r is a saving). A delta inside either floor is not a finding. Where a table says "window 1 / window 2" the two numbers are independent three-run medians, 40 minutes apart.

## 1. What the run says

1. **A point select costs 12.2 % to 16.8 % less server CPU, every run of NEW below every run of OLD, in both windows and at both core counts.** Pooled over s5's six point shapes: 2.899 to 2.435 µs (-16.0 %) at cores 1 and 4.481 to 3.933 µs (-12.2 %) at cores 4 in window 1; -16.8 % and -13.4 % in window 2. The saving is the compile: `compile_us` a call falls 40.3 % to 40.8 % (1.149 to 0.686 µs at cores 1; 1.458 to 0.863 at 4). s1's two point shapes: `read-bar-lookup` 2.373 to 1.996 µs (-15.9 %, window 2 -15.4 %) and **the three-relation `read-join-point` 4.123 to 3.008 µs (-27.0 %, window 2 -27.4 %)**, whose compile falls 1.84 to 0.74 µs. These agree with EU-S1's spike figures (-16.4 % and -14.5 %; `v3.5.1-131-gee7ccc80f`).
2. **UPDATE, INSERT and DELETE did not move.** In s5, NEW against OLD, window 1 / window 2: UPDATE +0.9 % / +0.7 % (cores 1), +1.2 % / +1.4 % (cores 4); INSERT +1.4 % / +0.2 %, -1.5 % / +0.8 %; DELETE -0.2 % / +0.6 %, +2.2 % / +0.6 %. Of these 12 deltas, 2 lie outside their own three-run floor (UPDATE cores 4 window 2 +1.4 % on 1.2 %; DELETE cores 4 window 1 +2.2 % on 2.1 %), and UPDATE `compile_us` cores 1 window 1 reads +1.2 % on 1.0 % (+0.026 µs) and none outside the build floor (OLD-rebuilt against OLD on s5 writes, window 2: +0.2 % to +4.9 %, section 5). **Not claimed as a regression; UPDATE reading positive in 4 of 4 s5 cells at +0.7 % to +1.4 % is named as the line to watch.**
3. **Two read shapes of s1 cost more, and the cause is the engine change, not the build. This is the stop condition and it is met.** `SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090` (201 rows, a range on the tuple key): **35.0 to 46.0 µs a call, +28.1 % to +31.4 %** in all four s1 cells of windows 1 and 2, against floors of 1.3 % to 4.1 %, every NEW run above every OLD run, and **+28.0 % to +29.3 % against OLD-rebuilt**, which equals OLD within +0.3 % to +1.7 %. `SELECT * FROM s1_daily_stats WHERE symbol_id = 1` (1,260 rows, a scan): 361 to 394 µs (+8.9 %), 353 to 394 (+11.8 %), 352 to 397 (+12.7 %), 355 to 388 (+9.3 %) against floors of 1.0 % to 5.0 %, and +12.4 % / +9.6 % against OLD-rebuilt (OLD against OLD-rebuilt -0.6 % / -0.3 %). `compile_us` does not move on either (0.99 to 1.02 and 1.7 to 1.9), so the extra 10 and 33 to 43 µs are in the run of the chain, not in its compile. Section 4 has the table; the cause was not found (section 6).
4. **W measured is 3.4 % to 4.6 % on s5, against EU section 2's estimate of 9.6 % (P3 select, s5, 1 core) and 6.7 % (call-weighted over the six scenarios), and its sign over all scenarios is not positive.** Section 3. The read term alone is 4.9 % to 5.0 % (cores 1) and 3.9 % to 4.0 % (cores 4); the write terms net -0.2 % to -0.5 %.
5. **The client's view of the point reads is not resolved.** s1 p50 over the 6 runs per arm: `read-bar-lookup` 16.4 (14.0 to 20.7) to 15.2 µs (12.5 to 17.5) at cores 1, 15.5 to 15.6 at cores 4; `read-join-point` 20.9 to 19.7 and 21.1 to 20.4. The OLD runs' own p50 spread is 29 % to 41 %, a bimodal host (the same `read-join-point` reads 14.4 µs in one OLD run and 21.5 in another), and a 0.4 to 1.1 µs server saving is 2 % to 5 % of a 20 µs round trip. **The range phases show the regression the server's CPU shows: `read-bar-range` p50 72.6 to 81.9 µs (+12.7 %, floor 14.9 %) at cores 1 and 72.5 to 86.3 (+19.0 %, floor 8.4 %) at cores 4; `qps-bar-range-warm` 67.1 to 80.2 (+19.6 %, floor 17.0 %) and 66.0 to 79.0 (+19.7 %, floor 6.8 %).** `qps-symbol-history-warm` (the `symbol_id` scan family) 450.5 to 500.9 (+11.2 %, floor 5.4 %) and 450.0 to 500.3 (+11.2 %, floor 6.6 %).
6. **s5 throughput is not resolved** (no claim). New orders a minute, medians of 6 runs: cores 1 OLD 45,800 and NEW 45,977 (+0.4 %), cores 4 OLD 63,022 and NEW 64,867 (+2.9 %), against OLD spreads of 15 % to 29 % at cores 1 and 9 % to 22 % at cores 4; one NEW run read 30,682 at cores 1 and one 47,757 at cores 4. A 10 % cut of select CPU on 3.7 µs of a 700 µs transaction cannot appear in that.
7. **Every eqbench check passed: 577 checks over 112 runs, 0 failed, every run `rc 0`** (s5: warehouse-ytd, district-next-order, order-line-count, stock-ytd, customer-balance; s1: cross-section-matches-generated, verify, read-shapes-rows, row-counts, no-refusals; the s0, s2, s3, s4 checks; PostgreSQL's two runs included).

## 2. Server CPU and compile a call, by kind

Window 1 / window 2, medians of three. "Floor" is the OLD spread (window 1 / window 2). Every cell's class tables, with min-max and the NEW spreads, are in `archive/.../analysis.md` (window 1) and `analysis-w2-old-new.md`.

| cell | kind | calls (window 1, OLD) | c OLD (µs) | c NEW (µs) | r = OLD - NEW | NEW vs OLD | floor | `compile_us` OLD to NEW |
|---|---|---|---|---|---|---|---|---|
| s5 cores 1 | SELECT (all) | 706,896 | 3.656 / 3.659 | 3.250 / 3.258 | +0.406 / +0.401 | -11.1 % / -11.0 % | 0.5 % / 1.2 % | 1.209 to 0.818 / 1.221 to 0.819 |
| s5 cores 1 | of which 6 point shapes | 651,242 | 2.899 / 2.922 | 2.435 / 2.430 | +0.464 / +0.492 | **-16.0 % / -16.8 %** | 1.0 % / 1.8 % | 1.149 to 0.686 / 1.160 to 0.686 |
| s5 cores 1 | UPDATE | 406,114 | 5.689 / 5.713 | 5.737 / 5.756 | -0.048 / -0.043 | +0.9 % / +0.7 % | 0.6 % / 2.3 % | 2.171 to 2.197 / 2.182 to 2.204 |
| s5 cores 1 | INSERT | 607,070 | 3.755 / 3.760 | 3.808 / 3.767 | -0.053 / -0.008 | +1.4 % / +0.2 % | 2.4 % / 2.8 % | (NULL: not counted) |
| s5 cores 1 | DELETE | 24,270 | 3.161 / 3.154 | 3.156 / 3.172 | +0.006 / -0.019 | -0.2 % / +0.6 % | 1.6 % / 1.2 % | 0.999 to 1.005 / 0.989 to 1.008 |
| s5 cores 4 | SELECT (all) | 1,027,858 | 5.626 / 5.539 | 5.141 / 5.049 | +0.485 / +0.490 | -8.6 % / -8.8 % | 2.1 % / 0.2 % | 1.505 to 0.980 / 1.504 to 0.980 |
| s5 cores 4 | of which 6 point shapes | 949,651 | 4.481 / 4.420 | 3.933 / 3.826 | +0.548 / +0.594 | **-12.2 % / -13.4 %** | 2.7 % / 0.5 % | 1.458 to 0.863 / 1.456 to 0.862 |
| s5 cores 4 | UPDATE | 588,885 | 9.714 / 9.531 | 9.828 / 9.667 | -0.115 / -0.136 | +1.2 % / +1.4 % | 2.2 % / 1.2 % | 2.565 to 2.587 / 2.561 to 2.595 |
| s5 cores 4 | INSERT | 750,638 | 6.200 / 6.071 | 6.110 / 6.122 | +0.090 / -0.051 | -1.5 % / +0.8 % | 4.9 % / 1.1 % | (NULL) |
| s5 cores 4 | DELETE | 34,094 | 4.604 / 4.590 | 4.707 / 4.619 | -0.103 / -0.029 | +2.2 % / +0.6 % | 2.1 % / 2.7 % | 0.990 to 0.977 / 0.989 to 0.982 |
| s1 cores 1 | `read-bar-lookup` shape | 472 | 2.373 / 2.371 | 1.996 / 2.006 | +0.377 / +0.365 | **-15.9 % / -15.4 %** | 0.4 % / 1.5 % | 0.850 to 0.504 |
| s1 cores 1 | `read-join-point` shape | 472 | 4.123 / 4.144 | 3.008 / 3.011 | +1.115 / +1.133 | **-27.0 % / -27.4 %** | 0.9 % / 0.4 % | 1.839 to 0.737 |
| s1 cores 4 | `read-bar-lookup` shape | 472 | 2.475 / 2.443 | 2.085 / 2.112 | +0.390 / +0.331 | **-15.8 % / -13.5 %** | 7.2 % / 2.0 % | 0.858 to 0.513 |
| s1 cores 4 | `read-join-point` shape | 472 | 4.470 / 4.439 | 3.275 / 3.284 | +1.195 / +1.155 | **-26.7 % / -26.0 %** | 2.6 % / 1.6 % | 1.888 to 0.765 |
| s1 cores 1 | INSERT | 29,958 | 3.797 / 3.792 | 3.811 / 3.945 | -0.014 / -0.153 | +0.4 % / +4.0 % | 6.5 % / 10.7 % | (NULL) |
| s1 cores 4 | INSERT | 29,958 | 4.054 / 4.185 | 4.091 / 4.210 | -0.037 / -0.025 | +0.9 % / +0.6 % | 13.4 % / 9.3 % | (NULL) |

The six s5 point shapes one by one (window 1, `analysis.md`): per-shape deltas -12.7 % to -18.5 % at cores 1 (floors 0.7 % to 1.5 %) and -8.4 % to -16.7 % at cores 4 (floors 1.7 % to 4.4 %), the smallest at `s5_orders` (cores 4, -8.4 %) and `s5_stock` (cores 4, -10.0 %, floor 4.2 %), every NEW run below every OLD run. `s5_warehouses` at cores 4 is the costliest point select (5.82 to 5.13 µs against 2.64 to 2.28 at cores 1); the cut saves 0.7 µs of both.

**What the saving is not.** A select the cut does not serve pays nothing and, in one s5 shape, a little: `SELECT no_key FROM s5_new_orders WHERE no_key >= ... ORDER BY ... LIMIT` (range, order by) compiles in 1.52 to 1.95 µs (window 1, cores 1; 1.53 to 1.97 in window 2; +0.4 µs, +28 %) with CPU +6.7 % (floor 5.5 %) and -0.1 % in the two windows: **the declined `Serve` and the recorder's second declare cost about 0.4 µs of compile on a shape the cache cannot serve.** The shape carries 24,290 calls a run at cores 1 (3.4 % of s5's SELECTs) and 32,355 at cores 4 (3.1 %).

## 3. W: measured against estimated

`W = 0.45 r_sel/c_sel + 0.25 r_upd/c_upd + 0.20 r_ins/c_ins + 0.10 r_del/c_del`, `r` and `c` as above, `r_sel/c_sel` over **all** SELECTs of the cell (not only the point shapes), medians. Window 1 / window 2.

| cell | read term | update term | insert term | delete term | **W measured** | W estimated (EU section 2, S0 premise) |
|---|---|---|---|---|---|---|
| s5 cores 1 | +5.01 % / +4.93 % | -0.21 % / -0.19 % | -0.28 % / -0.04 % | +0.02 % / -0.06 % | **+4.53 % / +4.64 %** | 9.6 % (P3 SELECT, s5, 1 core, `results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md`) |
| s5 cores 4 | +3.88 % / +3.98 % | -0.30 % / -0.36 % | +0.29 % / -0.17 % | -0.22 % / -0.06 % | **+3.65 % / +3.39 %** | not estimated at 4 cores |
| s1 cores 1 (SELECT, INSERT only) | -1.25 % (window 1) | none | -0.08 % (window 1) | none | -1.33 % / -2.40 % | not estimated |
| s1 cores 4 | -1.31 % (window 1) | none | -0.18 % (window 1) | none | -1.50 % / -1.54 % | not estimated |

The six scenarios at cores 1, call-weighted in S0's pool, were estimated at 6.7 %; **measured per scenario at cores 1, window 3's three-run medians: s0 +0.70 %, s2 -1.91 %, s3 -0.30 %, s4 -1.73 %, s5 +4.5 %, s1 -1.3 % to -2.4 %.** The three negative s1, s2, s4 values are scenarios whose SELECTs are scans or aggregates of 20 to 200 µs, where a 1 µs compile saving is 0.5 % and one of the shapes (s1's range and wide-scan SELECTs, section 4) costs more; **s4's and s2's negatives are not attributable to the code** (the same cells read OLD-rebuilt against OLD at +4.8 % and +2.5 % on SELECT, section 5). So W is a statement about the mix once more, as S0 found, and **the estimate of 9.6 % at s5 cores 1 was high by a factor of two**: S0's 21.3 % of a point select became 16.0 % to 16.8 % measured, and the point shapes are 92 % of s5's SELECT calls, which put the pooled SELECT term at 11.0 % to 11.1 % of the SELECT CPU. Reading the weights as direction, as the operator said, the reads gain about 5 % of the weighted mix at one core in s5 and nothing is lost on the three write axes inside their floors.

## 4. The regression, named

| shape (cell) | calls a run | OLD µs | NEW µs | NEW vs OLD (floor) | NEW vs OLD-rebuilt | OLD vs OLD-rebuilt |
|---|---|---|---|---|---|---|
| `SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090` s1c1, window 1 / 2 | 472 | 35.778 / 35.004 | 45.911 / 46.011 | **+28.3 % / +31.4 %** (2.4 % / 2.5 %) | window 2 +29.3 % | +1.7 % |
| same, s1c4, window 1 / 2 | 472 | 35.956 / 35.896 | 46.072 / 46.081 | **+28.1 % / +28.4 %** (1.8 % / 4.1 %) | window 2 +28.0 % | +0.3 % |
| `SELECT * FROM s1_daily_stats WHERE symbol_id = 1` s1c1, window 1 / 2 | 189 | 361.365 / 352.751 | 393.683 / 394.228 | **+8.9 % / +11.8 %** (3.1 % / 5.0 %) | +12.4 % | -0.6 % |
| same, s1c4, window 1 / 2 | 189 | 351.932 / 355.101 | 396.693 / 388.090 | **+12.7 % / +9.3 %** (1.0 % / 4.1 %) | +9.6 % | -0.3 % |
| all s1 SELECTs, c1, window 1 / 2 | 4,035 | 99.353 / 98.946 | 102.113 / 102.447 | **+2.8 % / +3.5 %** (1.4 % / 0.9 %) | window 2 +3.0 % | +0.6 % |
| all s1 SELECTs, c4, window 1 / 2 | 4,035 | 105.121 / 106.120 | 108.185 / 109.467 | +2.9 % / +3.2 % (10.4 % / 4.1 %: inside) | window 2 +4.2 % (floor 1.4 %) | -1.0 % |

s1's other scans and aggregates do not move: the 1,336-call wide-feature scan -1.3 % / +0.6 % (floor 2.2 % / 0.9 %), `session_no = 305` +1.4 % / +0.9 %, `COUNT(*)` aggregates -0.5 % to +1.6 %. **The range scan and the one-symbol scan are the two that deliver a few hundred to a thousand rows**, so the extra cost reads as per row delivered (about +0.05 µs a row on 201 rows, +0.03 µs a row on 1,260) rather than per compile, and not as a per-page cost of a walk (a 10,080-row `COUNT(*)` does not move). **Cause: not isolated.** The diff touches the compile path of a named statement and the parse kept beside it (`SelectBody`, `exec/kept_chain`, `parser/kept_parse`); nothing in it is read per row, so a change of code layout or inlining in the executor is as likely as a behaviour change, and neither was tested (no engine edit was permitted and no profile was taken).

Other SELECT classes that read above OLD in single cells, **not attributed to the code**: s4's zero-row scans (`WHERE symbol = 'ZZZZ99'`) +3.2 % on all SELECTs (window 3, floor 2.2 %) and +7.4 % to +9.2 % on `s4_off_board_a` in windows 1 and 2, but OLD-rebuilt reads +7.5 % over OLD on the same shape (window 3): the two OLD builds differ by as much, so the code is not the cause here. s3's `loaned_day BETWEEN` +7.9 % in window 1 (one run), -0.0 % and +0.7 % against OLD and OLD-rebuilt in window 2: noise.

## 5. Controls: writes and non-key reads, and the build floor

Medians of three (window 3, cores 1), NEW against OLD, then OLD-rebuilt against OLD (the build floor). The `INSERT` of s0 and s3 has a three-run spread of 41 % and 0.5 % to 66 %: the cells' load phases are short and first-touch dominated.

| cell | class | OLD | NEW | NEW vs OLD | OLD spread | OLD-rebuilt vs OLD (build floor) |
|---|---|---|---|---|---|---|
| s0 | SELECT all (1,235 calls) | 195.326 | 203.707 | +4.3 % | 10.9 % | +0.3 % |
| s0 | UPDATE (106,640) | 4.012 | 4.014 | +0.1 % | 79.8 % (one 7.136 run) | +4.6 % |
| s0 | INSERT (147,687) | 6.100 | 5.295 | -13.2 % | 41.3 % (one 7.785 run) | -9.7 % |
| s2 | SELECT all (14,499) | 20.816 | 20.827 | +0.1 % | 1.8 % | +2.5 % |
| s2 | UPDATE (6,100) | 3.163 | 3.332 | **+5.4 %** | 3.7 % | **+8.8 %** |
| s2 | INSERT (24,708) | 4.148 | 4.262 | +2.7 % | 1.0 % | +7.2 % |
| s3 (`loans=10000 indexed=1`) | SELECT all (2,698) | 30.070 | 29.713 | -1.2 % | 0.7 % | -0.8 % |
| s3 | INSERT (19,024) | 10.092 | 10.513 | +4.2 % | 0.5 % | +3.4 % (spread 66 %) |
| s4 | SELECT all (7,932) | 60.054 | 61.955 | +3.2 % | 2.2 % | +4.8 % |
| s4 | INSERT (62,920) | 2.101 | 2.134 | +1.5 % | 1.1 % | **+9.4 %** |

**Reading.** The three-run floors of the write kinds (0.5 % to 4 %) say s2's UPDATE (+5.4 %) and INSERT (+2.7 %), s3's INSERT (+4.2 %) and s4's INSERT (+1.5 %) are outside run-to-run noise, but **the same source built a second time reads +8.8 %, +7.2 % and +9.4 % on three of them**: **the build floor is 3 % to 9 % on write kinds at these sizes, so no write delta of this run is a finding.** (Against OLD-rebuilt the same NEW reads s2 UPDATE -3.1 %, INSERT -4.1 %.) This is itself a finding about the harness: two builds of one source differ by up to 9 % on a 3 to 6 µs write call, **so an A/B of two separate builds is blind below about 9 % on writes; the same-binary NEW-off arm EU-S1 used is the sharper instrument, and the shipped engine has no switch for it**. On s5's writes the build floor is smaller (window 2, OLD-rebuilt against OLD, cores 1 / cores 4: SELECT +2.5 % / +0.5 %, UPDATE +3.4 % / +0.2 %, INSERT +4.6 % / +0.5 %, DELETE +4.9 % / +0.3 %; `analysis-w2-old-oldr.md`).

## 6. Waits, decomposition and what is not known

- **A CPU decomposition, not a waits one.** The unit is server CPU per call (the kernel `cpu_us` of `sys.statement_stats`); the wait types (durability sync, row lock, round trip) are not what the cut changes and are not measured here. Of a point select's 2.4 to 3.9 µs (NEW), compile is 0.69 to 0.86 µs (28 % to 22 %): the part the cut did not reach is dispatch, fingerprint, borrow, rebind and the walk. For the point shapes this is EU's premise: the compile share went from 40 % (1.15 of 2.90 µs) to 28 % (0.69 of 2.44 µs) at cores 1.
- **The row-count sweep (rule 9) was not run.** s5 ran at `warehouses = 2`, s1 at `bars = 10080` (472 and 200 ops), s3 at `loans = 10000`; the 200 and 1K sizes were not run. The cut is per call (a point read resolves by key); the one row-dependent finding, section 4, is a per-row cost that the 201- and 1,260-row shapes show and a sweep would have separated from a fixed one. **Not measured: the cause of the regression, and whether it scales with rows.**
- **Hit rate and invalidation** were not measured (no `KDS_EU_DEBUG` in a shipped binary); a DDL, `ANALYZE` or plan change did not run inside any cell, so the refill after an invalidation is not in these numbers (EU-S1's G1 note stands).
- **Saturation (rule 4b).** The server's CPU per call does not need a saturated server and the s5 mixes were not driven to a bound (4 terminals on 1 or 4 cores; the bound, WAL flush or CPU, was not established here). The cores-4 cells show what a contended hot row (`s5_warehouses`) costs a point select (5.8 µs against 2.6 at cores 1), and the cut saves 0.7 µs of it.
- **Three repetitions per cell, one seed**; the controls' single windows (s0, s2, s3, s4 in window 1) were read against window 3's three. Floors of 0.2 % are a three-run lower bound only.
- **PostgreSQL has 8 CPUs, KDS 2 or 4**; the PostgreSQL ratios below are shape-for-shape, not CPU-for-CPU.
- **OLD's `kds_old` build differs from OLD-rebuilt's**: they were built five hours apart on different trees (`4ca8ec4ea` and a `git archive` of `9951721b6`); only the empty source diff makes them one engine. Where a delta needs the rebuilt control it is shown against both.
- **The suite was not executed here** (G2's suite clause belongs to the stage that landed `5945eb9d8`); this run changed no code.

## 7. PostgreSQL 18.7 as the floor, and what was cut

One PostgreSQL run per shape, defaults, pinned to CPUs 0-7. **A floor, not a reference** (rule 4): it says the engine is in the league, not that a delta is good.

| shape | PostgreSQL | KDS OLD | KDS NEW | KDS NEW / PostgreSQL |
|---|---|---|---|---|
| s5, 4 terminals, mix ops/s (106,398 ops in 30 s on PostgreSQL) | 3,547 | cores 1: 1,762; cores 4: 2,361 (window 1) | 1,769; 2,405 | 0.50 (cores 1); 0.68 (cores 4) |
| s5 mix p50 µs | 623.6 | 1,327; 772 | 1,299; 761 | |
| s1 `read-bar-lookup` p50 µs (PostgreSQL p0 12.8, p25 14.0, p95 14.7, p99 47.8; 200 ops) | 14.2 | 16.4 (cores 1) | 15.2 | 1.07 |
| s1 `read-join-point` p50 µs (p0 26.4, p25 27.0, p95 239.1, p99 351.9) | 27.2 | 20.9 | 19.7 | 0.72 |
| s1 `read-bar-range` p50 µs (p0 93.2, p25 95.4, p95 126.4, p99 131.4) | 96.5 | 72.6 | 81.9 | 0.85 (OLD 0.75) |
| s1 `join-conn-1` p50 µs | 232.0 | 127.5 | 126.8 | 0.55 |

The client p50 of s1 point reads is inside the host's bimodal spread (section 1, point 5); the range read's ratio to the floor moved from 0.75 to 0.85 with the regression of section 4. PostgreSQL's mix was 3,547 ops/s with its sessions' time not decomposed here. No PostgreSQL run was made at cores-matched CPUs, and no Oracle control (`bench/README.md`: not asked).

**Cut, and why.** (1) The row-count sweep (rule 9), for the 20-minute stage and 1-hour milestone budget. (2) s0, s2, s3, s4 at `cores = 4` and s5's other terminal counts (the order named cores 1 for the controls). (3) The cause of the regression: no profile, no `ANALYZE` of the two range shapes on both binaries, no probe with the cache's cells dropped. (4) PostgreSQL repeats. (5) `qps-*` phases other than those in section 1, which are in `archive/.../phase-s1c1.md` and `phase-s1c4.md` with ranges that overlap between arms. (6) The pg and Oracle waits samplers.

## 8. What the run teaches

- **P3-K delivers what S1 measured and about half of what the weights estimated.** The weighted share is carried by reads (4.9 % to 5.0 % at one core, 3.9 % to 4.0 % at four) and the writes net to -0.2 % to -0.5 % of W inside their floors; `[design]` EU section 2's expectation that reads carry most of W holds, and its size does not (9.6 % estimated, 4.5 % to 4.6 % measured), because the estimate used the point shape's full 21 % saving on a SELECT population that includes 8 % non-point statements.
- **The compile is now 0.7 to 0.9 µs of a 2.4 to 3.9 µs point select, and the chain's reuse reaches the shape `join-point` most (-27 %, three relations, a 1.84 µs compile).** The next removable share in that shape is the 0.74 µs that is left.
- **A cut to the compile path of one statement class moved the run cost of two others, by 28 % to 31 % on a range select.** `[quiet-wrong]`-class risk is absent (results were checked: 577 checks passed), but this is a performance regression carried by the milestone that is not in its estimate, and EU-R7's reading (the weights are a direction, nothing passes or fails) does not make it vanish: the read axis weighs 45 and a bounded range read is a standard OLTP shape.
- **An A/B of two builds cannot see a write delta below about 9 %** (section 5).
