# EU close: a point select costs 10 % to 14 % less server CPU and a join point read 21 % to 26 % less, the 201-row range select no longer costs more (it costs 9 % to 12 % less), and the one-symbol scan costs 3 % to 4 % more at four cores only

| | |
|---|---|
| Executed | 2026-11-29, 10:52:42 to 11:13:22 UTC, one window: 60 KDS cells (36 s5 and s1 cells, 24 control cells), 0 gate holds. Binary copies and scripts prepared 10:50 to 10:52 |
| Branch / commit | `worktree-plan-cache-exploration-workorder` at `310648297` = `v3.5.1-137-g310648297` (NEW); milestone opened from `9951721b6` = `v3.5.1-127-g9951721b6` (OLD). Tree clean at the start; this file and its archive are the only additions |
| NEW | `kds_new`, sha256 `9d3b33350062a552bdcd9c0da4aea1b0278a69ac781b37a3703f723f9ff09d63`, source `/home/ukjin/bench-runs/eu-close2/build/kds_server` mtime 2026-11-29 05:51:47 -0500 (after the commit's 05:51:00), release, built from `git archive 310648297` |
| OLD | `kds_old`, sha256 `bd48468120aaada35be93b5726311235976c7902540b01557b6478b562cbf413`, built at `4ca8ec4ea` (mtime 2026-11-29 00:47:45 -0500); `git diff 4ca8ec4ea 9951721b6 -- src include CMakeLists.txt` is empty, so it is the opening commit's engine |
| OLD-rebuilt (control) | `kds_oldr`, sha256 `550ab28209e0c993ff57729de208694c1dcf44c64b0fe7e11923640114d7ca69`: `git archive 9951721b6` built with NEW's compiler and flags. It separates a change of engine source (NEW against OLDR) from a change of build (OLD against OLDR, **the build floor**) |
| Harness | `eqbench` sha256 `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`, seed 1, `--kds-durability group`, on CPUs 16-23. All four binaries copied to `/home/ukjin/bench-runs/eu-close2/bin/` with sha256 before the first cell; every server started from the copy |
| Device | data files and WAL under `/home/ukjin/bench-runs/eu-close2/runs/<cell>/data`, `/dev/mapper/fedora-root`, xfs (`df -T`), not tmpfs; deleted after each cell |
| Server config | release (`-O3 -DNDEBUG`); `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`, `cores` 1 (server on CPUs 0-1) or 4 (CPUs 0-3, all P-cores); fresh server and data directory per cell. Host: Intel Core Ultra 7 270K Plus, governor `powersave` |
| Quiet gate | `host.txt` per cell: no `cc1plus`, `cmake`, `ninja`, `ctest`, `kds_tests` or `cargo` at any cell's start (60 of 60); load average at starts 1.22 to 3.25. Two foreign idle `kds_server` processes (another project's, 0.6 % and 2.6 % of one CPU) ran throughout, as in every run on this host; not stopped |
| Watchdog | `drv/wd.sh`, a 60 s heartbeat file `wd.beat`, relaunch on an orphaned driver; it never fired |
| PostgreSQL | not measured for this run (rule 4: a missing floor is said, not apologised for) |
| Time spent | 21 minutes of cells plus analysis and this file, about 35 minutes in all; no build (NEW's binary was prepared by the caller), no gate hold |
| Archive | `bench/v3.5.1/archive/eu-close-v3.5.1-137-g310648297/`: `runs/<cell>_<arm>_r<k>/` (`out.json`, `stats.txt` = `sys.statement_stats` with kind, calls, compile_us, cpu_us, total_us, shape text; `host.txt`, `kds.conf`, `rc`, `stderr`), `driver/` (cell, run, watchdog and analysis scripts), `analysis-old-new.md`, `analysis-old-oldr.md`, `analysis-oldr-new.md` (every table; in each the columns headed OLD and NEW are the first and second arm named), `range-and-scan.txt`, `shapes-*.txt`, `bin.sha256`, `status` |

**Cells.** `bs5c1`/`bs5c4` = scenario 5 `--set warehouses=2 --set terminals=4 --set seconds=30` at `cores` 1 / 4; `bs1c1`/`bs1c4` = scenario 1 `--set bars=10080`; each three arms (OLD, NEW, OLDR) x three repetitions, arm order rotated each repetition (`old new oldr`, `new oldr old`, `oldr old new`). `cs0c1`, `cs2c1`, `cs3c1` (`--set loans=10000 --set indexed=1`), `cs4c1` = scenarios 0, 2, 3, 4 at `cores` 1, three arms x two repetitions. Per-call figures are `sum(cpu_us) / sum(calls)` (or `compile_us`) over the `sys.statement_stats` rows of a class read after each run, `sys.*` rows excluded, whole run including the load phase. Medians with [min-max]. **The floor is the OLD arm's own spread**, `(max - min) / median`; the reference arm's spread is the floor for a delta against it. **The build floor is OLD against OLDR** (one source, two builds). A delta inside a floor is not a finding. `r_k = c_OLD - c_NEW` (positive is a saving).

**Every eqbench check passed: 306 checks over 60 runs, 0 failed, every run `rc 0`** (s5: warehouse-ytd, district-next-order, order-line-count, stock-ytd, customer-balance; s1: cross-section-matches-generated, verify, read-shapes-rows, row-counts, no-refusals; the s0, s2, s3, s4 checks).

## 1. What the run says

1. **The stop condition is cleared for the range select and half-cleared for the scan.**
   - `SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090` (201 rows) reads **31.7 µs a call against OLD's 35.3 and OLDR's 36.0 at cores 1 (-10.4 % and -12.1 %), 32.8 against 35.9 and 35.9 at cores 4 (-8.6 % and -8.5 %)**, floors 0.9 % to 2.5 %, every NEW run below every OLD and OLDR run. It no longer regresses; it is cheaper than both, and the cause of that gain was not isolated.
   - `SELECT * FROM s1_daily_stats WHERE symbol_id = 1` (1,260 rows) is **inside the floor at cores 1** (346.9 against 351.6 and 355.1, -1.3 % and -2.3 %, floors 1.7 % and 2.3 %). **At cores 4 it is +3.3 % against OLD (floor 2.5 %) and +3.9 % against OLDR (floor 1.1 %)**: 368.3 [361.6-368.5] against 356.6 [348.1-357.2] and 354.5 [352.9-357.0], every NEW run above every other run. That is a residual, outside both floors, from three runs a cell. Section 4.
2. **Against OLDR, one s5 write and two groups of SELECT shapes still read above floor** (section 5): s5 cores 1 UPDATE +2.6 % (floor 1.9 %); the shapes that take a declined chain serve (+0.4 µs of compile, section 3); and s4's three small scans +2.0 % to +4.5 %. Nothing else regresses outside its floor against OLDR.
3. **A point select costs 9.6 % to 14.3 % less server CPU** (pooled s5 point shapes: -13.1 % at cores 1 and -9.6 % at cores 4 against OLD; -14.3 % and -12.2 % against OLDR), **and the three-relation `read-join-point` 20.5 % to 26.4 % less**; every NEW run is below every OLD and OLDR run in all of them. The saving is compile: `compile_us` a call falls 36.6 % to 37.5 % on the s5 point shapes (1.156 to 0.723 µs at cores 1; 1.456 to 0.923 at cores 4) and 58 % on `read-join-point` (1.864 to 0.782). Section 2.
4. **W measured is +1.2 % (s5, cores 1) and +0.1 % (cores 4) against OLD, and +3.3 % and +2.9 % against the rebuilt control**, against EU section 2's estimate of 9.6 % (s5, 1 core). The read term is +3.8 % and +2.7 % (OLD) or +4.2 % and +3.5 % (OLDR); the write terms net -2.7 % to -2.6 % against OLD and -0.9 % to -0.6 % against OLDR, which is the build floor and the s5 UPDATE of finding 2 between them. Section 3.
5. **s5 throughput is not resolved** (no claim). **s1 p50 is resolved on one phase only**: `qps-bar-range-warm` at cores 1, 67.6 to 60.4 µs (-10.7 %, floor 3.4 %; -8.4 % against OLDR, floor 1.1 %). Section 6.

## 2. Server CPU and compile a call, by kind

Medians of three, NEW against OLD, then NEW against OLDR. "Floor" is the OLD arm's three-run spread (OLDR's, in the second delta column, in brackets).

| cell | class | calls (OLD run 1) | c OLD (µs) | c OLDR | c NEW | NEW vs OLD (floor) | NEW vs OLDR (floor) | `compile_us` OLD / OLDR to NEW |
|---|---|---|---|---|---|---|---|---|
| s5 cores 1 | SELECT (all) | 551,980 | 3.699 | 3.731 | 3.383 | -8.5 % (2.1 %) | -9.3 % (1.9 %) | 1.217 / 1.248 to 0.860 |
| s5 cores 1 | 6 point shapes | 507,287 | 2.942 | 2.981 | 2.556 | **-13.1 %** (3.2 %) | **-14.3 %** (1.4 %) | 1.156 / 1.188 to 0.723 |
| s5 cores 1 | UPDATE | 317,705 | 5.733 | 5.832 | 5.984 | +4.4 % (2.6 %) | **+2.6 %** (1.9 %) | 2.183 / 2.221 to 2.276 |
| s5 cores 1 | INSERT | 537,878 | 3.755 | 3.929 | 3.943 | +5.0 % (1.9 %) | +0.3 % (5.9 %: inside) | NULL |
| s5 cores 1 | DELETE | 19,469 | 3.158 | 3.280 | 3.344 | +5.9 % (2.3 %) | +2.0 % (4.3 %: inside) | 0.989 / 1.015 to 1.053 |
| s5 cores 4 | SELECT (all) | 925,644 | 5.405 | 5.516 | 5.081 | -6.0 % (0.3 %) | -7.9 % (3.8 %) | 1.502 / 1.586 to 1.045 |
| s5 cores 4 | 6 point shapes | 854,486 | 4.318 | 4.448 | 3.905 | **-9.6 %** (0.4 %) | **-12.2 %** (5.1 %) | 1.456 / 1.538 to 0.923 |
| s5 cores 4 | UPDATE | 530,695 | 9.273 | 9.529 | 9.773 | +5.4 % (1.4 %) | +2.6 % (5.1 %: inside) | 2.570 / 2.670 to 2.756 |
| s5 cores 4 | INSERT | 704,817 | 5.845 | 6.034 | 6.022 | +3.0 % (1.6 %) | -0.2 % (7.1 %: inside) | NULL |
| s5 cores 4 | DELETE | 31,009 | 4.368 | 4.611 | 4.628 | +6.0 % (1.1 %) | +0.4 % (1.4 %: inside) | 0.986 / 1.048 to 1.069 |
| s1 cores 1 | `read-bar-lookup` | 472 | 2.373 | 2.513 | 2.123 | **-10.5 %** (1.0 %) | **-15.5 %** (1.1 %) | 0.852 / 0.930 to 0.549 |
| s1 cores 1 | `read-join-point` | 472 | 4.146 | 4.294 | 3.159 | **-23.8 %** (0.2 %) | **-26.4 %** (0.8 %) | 1.864 / 1.979 to 0.782 |
| s1 cores 4 | `read-bar-lookup` | 472 | 2.451 | 2.627 | 2.214 | **-9.7 %** (1.8 %) | **-15.7 %** (7.7 %) | 0.856 / 0.958 to 0.566 |
| s1 cores 4 | `read-join-point` | 472 | 4.470 | 4.587 | 3.555 | **-20.5 %** (1.9 %) | **-22.5 %** (2.3 %) | 1.892 / 1.977 to 0.835 |
| s1 cores 1 | INSERT | 29,958 | 3.635 | 4.000 | 3.962 | +9.0 % (6.1 %) | -1.0 % (13.8 %: inside) | NULL |
| s1 cores 4 | INSERT | 29,958 | 4.177 | 4.343 | 4.317 | +3.3 % (22.2 %: inside) | -0.6 % (6.6 %: inside) | NULL |
| s4 cores 1 | single-equality selects (520 calls) | | 2.364 | 2.772 | 2.091 | **-11.5 %** (3.2 %) | -24.6 % (OLDR spread 18.8 %: OLDR's own runs 2.51 and 3.03) | 0.917 / 1.106 to 0.567 |

The six s5 point shapes one by one, cores 1 against OLD (`analysis-old-new.md`): -9.9 % (`s5_warehouses`, floor 4.9 %), -12.2 %, -16.0 %, -14.7 %, -12.3 %, -8.2 % (`s5_orders`, floor 1.3 %); at cores 4 -14.0 % (`s5_customers`) to -5.0 % (`s5_orders`, floor 0.5 %), each with every NEW run below every OLD run. `s5_warehouses` is the costliest point select (5.78 to 5.18 µs at cores 4 against 2.65 to 2.39 at cores 1), the hot row of the mix.

**The write kinds read above OLD in every s5 cell and above OLDR in none that clears its floor but one.** NEW against OLD, UPDATE +4.4 % and +5.4 %, INSERT +5.0 % and +3.0 %, DELETE +5.9 % and +6.0 %, all outside the OLD floor; but **OLDR reads +1.7 % to +5.6 % above OLD on the same kinds** (UPDATE +1.7 % and +2.8 %, INSERT +4.6 % and +3.2 %, DELETE +3.8 % and +5.6 %, the last resolved against its 1.1 % floor), the same source built a second time, so the build floor is the larger part of it. Against OLDR the s5 write deltas are +0.3 %, +2.6 %, +2.0 % at cores 1 and -0.2 %, +2.6 %, +0.4 % at cores 4: **only UPDATE at cores 1 (+2.6 % on a 1.9 % floor, `compile_us` +2.5 % on 1.4 %) clears a floor**, and it is the one write delta to watch (section 5).

## 3. W, and what a served point select does not pay for

`W = 0.45 r_sel/c_sel + 0.25 r_upd/c_upd + 0.20 r_ins/c_ins + 0.10 r_del/c_del`, `r` and `c` as above over **all** SELECTs of the cell, medians. The OLDR column is the control: the same source as OLD built as NEW is, so it is the figure free of the build floor.

| cell | read term (OLD / OLDR) | update term | insert term | delete term | **W vs OLD** | **W vs OLDR** | W estimated (EU section 2) |
|---|---|---|---|---|---|---|---|
| s5 cores 1 | +3.84 % / +4.19 % | -1.10 % / -0.65 % | -1.00 % / -0.07 % | -0.59 % / -0.20 % | **+1.16 %** | **+3.27 %** | 9.6 % (P3 SELECT, s5, 1 core, `results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md`) |
| s5 cores 4 | +2.69 % / +3.54 % | -1.35 % / -0.64 % | -0.61 % / +0.04 % | -0.60 % / -0.04 % | **+0.14 %** | **+2.91 %** | not estimated |
| s1 cores 1 (SELECT, INSERT only) | +0.15 % / | none | -1.80 % / | none | -1.65 % | +0.76 % | not estimated |
| s1 cores 4 | -0.67 % / | none | -0.67 % / | none | -1.34 % | -0.96 % | not estimated |

The s1 read term is the mix of `COUNT(*)`, scans of 100 to 365 µs and two point reads, so it says the point reads are 0.4 % of a scenario whose SELECT CPU is the scans. The s0, s2, s3, s4 controls (two runs, cores 1) read, W vs OLD / vs OLDR: s0 -5.5 % / -10.3 %, s2 -3.3 % / +0.7 %, s3 -14.8 % / -0.3 %, s4 -3.0 % / -1.6 %: **none is a measurement of the code** (section 5: the s3 and s0 figures are the OLD arm's two bimodal runs and NEW's 29 % spread). **The estimate of 9.6 % was high by a factor of 3 (against the build-free control) to 8**: S0's point-select saving of 21.3 % became 13 % to 14 % at cores 1, and the point shapes are 92 % of s5's SELECT calls. Read as a direction, as the operator weights them, the reads gain about 3 % of the weighted mix in s5 and the writes' terms are inside the build floor but for s5's UPDATE.

**A select the cache does not serve pays for the declined serve.** Against OLDR (cores 1, `shapes.py`): `SELECT no_key FROM s5_new_orders WHERE no_key >= ... ORDER BY ... LIMIT` (25,800 calls, 4.7 % of the cell's SELECTs) compiles in 2.01 µs against OLDR's 1.56 (+0.46, +29 %), cpu -2.1 % inside a 13.6 % floor; and `SELECT ol_i_id ol_supply_w_id ol_quantity ol_amount ...` (25,578 calls, 4.6 %), a range shape, compiles 2.23 against 1.81 (+0.42) with **cpu 6.894 against 6.305, +9.3 % on a 1.0 % floor**. Roughly 4.6 % of s5's SELECT calls each, together carrying about +0.4 µs; against a saving of 0.4 µs a call on the 92 % that are point shapes, it is about a tenth of the gain. The point and the non-point cost are both in the table above (a pooled SELECT is -9.3 % against OLDR).

## 4. The two named shapes

Server CPU µs a call, medians of three runs [min-max]; three arms; `range-and-scan.txt` has the same lines.

| shape | cell | OLD | OLDR | NEW | NEW vs OLD (OLD floor) | NEW vs OLDR (OLDR floor) | OLDR vs OLD (build floor) |
|---|---|---|---|---|---|---|---|
| `... s1_daily_bars WHERE id BETWEEN 890 AND 1090` (472 calls, 201 rows) | cores 1 | 35.3 [35.0-35.9] | 36.0 [35.6-36.5] | **31.7** [31.5-31.9] | **-10.4 %** (2.5 %) | **-12.1 %** (2.3 %) | +2.0 % |
| same | cores 4 | 35.9 [35.8-36.1] | 35.9 [35.3-35.9] | **32.8** [31.9-33.4] | **-8.6 %** (0.9 %) | **-8.5 %** (1.9 %) | -0.0 % |
| `... s1_daily_stats WHERE symbol_id = 1` (189 calls, 1,260 rows) | cores 1 | 351.6 [348.3-354.2] | 355.1 [351.3-359.5] | 346.9 [346.3-359.0] | -1.3 % (1.7 %: inside) | -2.3 % (2.3 %: inside) | +1.0 % |
| same | cores 4 | 356.6 [348.1-357.2] | 354.5 [352.9-357.0] | **368.3** [361.6-368.5] | **+3.3 %** (2.5 %) | **+3.9 %** (1.1 %) | -0.6 % |

`compile_us` on the two shapes: range 0.99 / 1.04 to 1.10 (cores 1), 0.99 / 1.03 to 1.11 (cores 4); scan 1.89 / 1.97 to 1.99, and 1.52 / 2.04 to 2.38 at cores 4 (a 189-call shape: the compile figure is a sum over few calls and varies run to run). The range's `compile_us` does not fall (it reads 0.06 to 0.12 µs higher than both opening builds), so the 3.1 to 4.3 µs it saves a call is in the run of the chain, not in its compile. **The scan's residual is at cores 4 only, and is 12 to 14 µs on 360, or 0.01 µs a row on 1,260; it is outside both floors and below the size of any other delta in this table that is read as a finding.** Other s1 reads at cores 1 / 4, NEW against OLD: the 1,336-call wide-feature scan +0.1 % (floor 2.4 %) / +3.0 % (3.1 %: inside); `session_no = 305` +0.5 % (0.3 %) / +1.4 % (0.6 %), +0.2 % to +1.4 % against OLDR (floors 0.5 % to 1.6 %); the `COUNT(*)` aggregates +0.3 % / 0.0 %. All s1 SELECTs, cores 1 / 4: -0.3 % / +1.5 % against OLD (floors 0.8 % / 1.6 %), -1.3 % / +2.4 % against OLDR (floors 1.8 % / 2.0 %): inside.

## 5. Other shapes against the rebuilt control

Medians of two (cores 1, the controls) against OLDR, OLD arm's own two-run spread beside. A two-run spread is a lower bound of the floor.

| cell | class | OLD | OLDR | NEW | NEW vs OLD | NEW vs OLDR (OLDR floor) | reading |
|---|---|---|---|---|---|---|---|
| s4 | SELECT all (7,932 calls) | 59.994 | 59.537 | 61.925 | +3.2 % (1.7 %) | **+4.0 %** (0.3 %) | outside both floors; the three scans `s4_off_board_a` +4.4 %, `s4_declared_board_a` +4.5 %, `s4_off_tape_10k` +2.0 % (floors 0.2 % to 0.7 %) against OLDR; `compile_us` +0.04 to +0.1 µs, a smaller figure than the +2 to +5 µs of cpu |
| s2 | SELECT all (14,499) | 20.821 | 21.249 | 20.976 | +0.7 % (0.8 %) | -1.3 % (1.6 %) | inside; one shape, `SELECT fee_id route_code ...` (3,166 calls), +8.9 % (floor 1.5 %), `compile_us` 1.69 to 2.34 |
| s2 | UPDATE / INSERT | 3.210 / 4.219 | 3.482 / 4.418 | 3.452 / 4.451 | +7.6 % / +5.5 % | -0.9 % / +0.7 % | the build floor (OLDR reads +8.5 % and +4.7 % over OLD); NEW equals OLDR |
| s3 | SELECT all (2,698) | 29.996 | 29.984 | 29.760 | -0.8 % | -0.7 % (0.5 %) | none |
| s3 | INSERT (19,024) | 6.205 [4.692-7.718] | 10.595 [10.289-10.900] | 10.905 [10.819-10.992] | +75.8 % | +2.9 % (5.8 %: inside) | OLD's two runs read 4.7 and 7.7 against 10.3 to 11.0 on both rebuilt arms: a bimodal OLD build, not a code effect (NEW = OLDR) |
| s0 | SELECT all (1,235) | 203.403 | 204.317 | 204.800 | +0.7 % | +0.2 % (8.9 %) | none |
| s0 | UPDATE / INSERT | 4.621 / 6.282 | 4.272 / 5.616 | 5.110 / 7.093 | +10.6 % / +12.9 % | +19.6 % / +26.3 % (1.4 % / 2.8 %) | **not resolved**: NEW's own two-run spread is 29.0 % and 19.7 % (runs 4.37 and 5.85; 6.39 and 7.79), OLD's 9.1 % and 5.0 %, and the cell is the shortest-load, first-touch dominated one |
| s4 | INSERT | 2.141 | 2.327 | 2.303 | +7.6 % | -1.0 % (0.2 %) | the build floor (OLDR +8.7 %) |

**So the writes are not a finding of the code, with one exception under watch: s5's UPDATE** reads +2.6 % against OLDR at cores 1 (floor 1.9 %), +2.6 % at cores 4 (floor 5.1 %: inside), and is positive against OLD in 4 of 4 s5 cells (+4.4 %, +5.4 % at three-run floors 2.6 % and 1.4 %). Its `compile_us` reads +2.5 % to +3.2 % against OLDR. **This is a build-floor-sized and statement-compile-sized difference at the edge of the instrument**: two builds of one source differ by up to 9 % on a 3 to 6 µs write call in this run too (s2 UPDATE +8.5 %, s4 INSERT +8.7 %), so an A/B of two separate builds is blind below about 9 % on writes, and the same-binary switch EU-S1 used does not exist in the shipped engine. `[quiet-wrong]`-class risk is absent: the checks passed.

## 6. s5 throughput and the client's view

| cell | arm | new orders / min (median [min-max], runs) | mix ops/s | mix p50 µs | mix p99 µs |
|---|---|---|---|---|---|
| s5 cores 1 | OLD | 43,754 [36,383-52,943] | 1,645 [1,366-1,988] | 1,332 [1,293-1,345] | 15,899 [13,865-17,510] |
| s5 cores 1 | OLDR | 49,413 [37,882-52,121] | 1,854 [1,422-1,956] | 1,306 [1,302-1,388] | 15,073 [14,677-18,128] |
| s5 cores 1 | NEW | 48,493 [31,955-51,778] | 1,821 [1,201-1,943] | 1,345 [1,281-1,447] | 14,739 [14,643-19,336] |
| s5 cores 4 | OLD | 61,172 [60,110-61,410] | 2,295 [2,255-2,302] | 779 [757-783] | 14,060 [13,444-14,632] |
| s5 cores 4 | OLDR | 62,942 [40,880-66,483] | 2,357 [1,538-2,493] | 779 [754-849] | 14,182 [13,665-15,773] |
| s5 cores 4 | NEW | 64,350 [63,811-65,081] | 2,412 [2,392-2,440] | 758 [756-777] | 13,197 [12,838-13,213] |

**Throughput is not resolved, and no gain is claimed.** Cores 1: OLD spread 37.8 %, NEW 40.9 %, NEW +10.8 % against OLD and -1.9 % against OLDR. Cores 4: NEW +5.2 % against OLD (OLD spread 2.1 %, every NEW run above every OLD run) but +2.2 % against OLDR, whose three runs (62,942, 66,483, 40,880) span 40.7 %; the OLD arm's tight spread is one build's, and the second build of the same source reads a different one. A saving of 0.4 µs on a point select in a 758 to 1,345 µs transaction (4 terminals) is 0.1 % of it and could not appear.

s1 client latency, µs, medians of three runs (`analysis-old-new.md` has p0 to p99 for every phase). Floor is OLD's p50 spread. Only `qps-bar-range-warm` at cores 1 is resolved.

| phase (ops) | cores | p0 OLD / NEW | p25 OLD / NEW | p50 OLD | p50 OLDR | p50 NEW | p50 NEW vs OLD (floor) | p95 OLD / NEW | p99 OLD / NEW |
|---|---|---|---|---|---|---|---|---|---|
| `read-bar-lookup` (200) | 1 | 19.4 / 14.3 | 19.9 / 14.8 | 20.1 | 15.5 | 15.0 | -25.4 % (27.8 %: inside) | 21.2 / 17.1 | 31.0 / 17.4 |
| `read-bar-lookup` (200) | 4 | 13.9 / 14.1 | 15.8 / 14.5 | 16.1 | 14.5 | 15.8 | -2.0 % (16.9 %: inside) | 17.9 / 17.6 | 31.2 / 36.6 |
| `read-bar-range` (200) | 1 | 58.0 / 56.6 | 65.7 / 65.3 | 70.5 | 74.8 | 72.8 | +3.2 % (9.5 %: inside) | 95.6 / 90.3 | 216.7 / 257.7 |
| `read-bar-range` (200) | 4 | 57.0 / 57.3 | 68.8 / 66.1 | 71.4 | 70.7 | 71.6 | +0.2 % (13.6 %: inside) | 84.4 / 85.2 | 161.0 / 175.3 |
| `read-join-point` (200) | 1 | 20.3 / 19.7 | 20.7 / 20.3 | 21.0 | 21.6 | 20.5 | -2.3 % (9.7 %: inside) | 23.3 / 31.0 | 26.5 / 37.5 |
| `read-join-point` (200) | 4 | 19.3 / 19.3 | 19.8 / 19.7 | 20.2 | 21.4 | 19.9 | -1.4 % (21.5 %: inside) | 31.5 / 23.9 | 32.3 / 55.8 |
| `qps-bar-range-warm` (100) | 1 | 59.4 / 57.5 | 65.2 / 59.1 | 67.6 | 65.9 | **60.4** | **-10.7 %** (3.4 %) | 75.4 / 132.7 | 93.4 / 207.4 |
| `qps-bar-range-warm` (100) | 4 | 58.3 / 58.2 | 64.0 / 59.8 | 65.5 | 65.4 | 66.6 | +1.7 % (11.3 %: inside) | 116.0 / 87.3 | 154.1 / 99.6 |
| `qps-symbol-history-warm` (100) | 1 | 392.7 / 393.5 | 439.8 / 436.2 | 450.9 | 459.9 | 452.6 | +0.4 % (2.7 %: inside) | 606.2 / 608.9 | 612.6 / 663.4 |
| `qps-symbol-history-warm` (100) | 4 | 392.2 / 395.4 | 437.9 / 442.2 | 457.3 | 453.6 | 453.6 | -0.8 % (3.5 %: inside) | 605.4 / 617.4 | 636.8 / 624.6 |

`qps-bar-range-warm` is the repeated range phase: p0 to p50 shift down by 2 to 7 µs and so does the server's CPU for the shape (35.3 to 31.7 µs), and the NEW tails are worse (p95 132.7 and p99 207.4 against 75.4 and 93.4 at cores 1) on 100 ops each and are not explained here. The point-read p50s sit inside a bimodal host (the OLD runs' own p50 spread is 17 % to 28 %), where a 0.25 to 1.0 µs server saving is 2 % to 6 % of a 15 to 20 µs round trip. The `symbol_id` scan's p50 (the client's view of section 4's residual) moves +0.4 % and -0.8 %: it is not visible at the client.

## 7. Waits, decomposition, and what is not known

- **A CPU decomposition, not a waits one.** The unit is server CPU per call (the kernel `cpu_us` of `sys.statement_stats`); durability sync, row lock and the client round trip are not what the cut changes and are not measured. Of a point select's 2.1 to 3.9 µs (NEW), compile is 0.55 to 0.92 µs (28 % at cores 1 and 24 % at cores 4 on s5's point shapes); the part left is dispatch, fingerprint, borrow, rebind and the walk.
- **The row-count sweep (rule 9) was not run.** s5 ran at `warehouses = 2`, s1 at `bars = 10080` (472 and 200 ops), s3 at `loans = 10000`; the 200 and 1K sizes were not run. The point reads resolve by key and do not scale with rows; **the range select's gain and the scan's residual are per-row-class findings that a sweep would have separated from a fixed cost, and this run cannot.**
- **The cause of the range select's gain is not known**: no profile, no `ANALYZE` of the shape on the three binaries; NEW's `SelectBody` is a different compiled object from both builds of the opening source, and the engine change did not touch the walk.
- **Hit rate and invalidation** were not measured (no `KDS_EU_DEBUG` in a shipped binary); a DDL, `ANALYZE` or plan change did not run inside any cell.
- **Saturation (rule 4b).** s5 was not driven to a bound (4 terminals on 1 or 4 cores; the bound, WAL flush or CPU, was not established); the saving is per call and does not need one.
- **Three repetitions per cell for s5 and s1, two for the controls, one seed.** Two-run floors are lower bounds; the s0 and s3 `INSERT` figures are first-touch dominated and one OLD build is bimodal on s3.
- **Two foreign idle `kds_server` processes** (0.6 % and 2.6 % of one CPU, another project's) ran throughout and were not stopped.
- **The suite was not executed here** (the landing stage's 5475/5475 is its record); this run changed no code, and `kds_new` is a build of `git archive 310648297`.
- **PostgreSQL and Oracle were not measured**; the floor is absent (rule 4).

## 8. What the run teaches

- **A statement class the change never touched moved by 10 % to 12 % in either direction on a code-layout change alone.** The first-round regression of the range select was in the walk's compiled code, and moving the kept-chain sequence out of the `SELECT` lambda not only removed it but left the shape 8.6 % to 12.1 % cheaper than both builds of the opening source, with no change to the walk. The opening commit built twice differs by +2.0 % and -0.0 % on this shape, so the gain is not the build floor; the sign of a code-layout effect is not stable, and a close that measures a compile-path change against a walk's shape needs both builds of the base, as this one has.
- **P3-K delivers its premise on the shapes it serves, and the benefit is bounded by the mix.** 9.6 % to 14.3 % less server CPU on s5's six point shapes, 20 % to 26 % on a three-relation join point read; W is +2.9 % to +3.3 % (OLDR) in s5 against 9.6 % estimated, because the estimate priced the whole SELECT population at the point shape's rate and 8 % of s5's SELECT calls are non-point ones that pay a declined serve of about 0.4 µs of compile.
- **A declined serve costs 0.4 to 0.5 µs of compile on a statement the cache cannot answer, at every shape that was looked at** (s5's two ORDER BY / range shapes; s4's three scans' compile +0.04 to +0.1 µs). It is outside the floors for the s5 range shape and for s4's scans, and small against every walk (+2 to +5 µs on 50 to 110 µs). Whether it should be paid by statements whose shape a pre-check could decline before the compile is a question for the owning order, not this file.
- **An A/B of two separate builds is blind to a write delta below about 9 %** (this run: OLDR against OLD up to +8.7 % on s4 INSERT, +8.5 % on s2 UPDATE), and two runs per control cell and a bimodal OLD arm (s3 INSERT) mean three of the control cells carry no reading. **s5's UPDATE at +2.6 % against its rebuilt control is the one write delta left near the instrument's edge and the one to re-measure with a same-binary switch if the engine ever offers one.**
