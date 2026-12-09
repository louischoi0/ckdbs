# TMPL-AB-001's close: the overhead A/B on the archive's C02 and C04 in `templates mixed`, and H7's C02 with no template, under `DEV-TMPFS`

[benchmark] **The closing commit's engine (arm B, `ee0737a68`) reads a gain at C04m, a regression at C02m and, paired, a 2 % fall at C02x, so by `bench/README.md`'s bar the change regresses; the milestone's close stops on it.** C04m (the archive's C04, one terminal, `templates mixed`) is the gain: NOPM B/A 1.313, 1.549 and 1.284 by rep, B's three reps (90,211 to 93,866 NOPM) all above A's range (60,223 to 73,094 NOPM), server CPU a transaction 350 to 353 µs (A) against 263 to 279 µs (B), NewOrder p50 0.622 ms to 0.434 ms and Payment p50 0.111 ms to 0.084 ms, both below A's range. It carries two rises above A's range, which by the README's rule ("a gain that carries a regression is a regression") makes it a regression as well: StockLevel p99 0.375 ms to 0.440 ms (above in 3 of 3 reps) and Delivery p99 5.936 ms to 7.387 ms (median above; p99.9 above in 3 of 3). C02m (the archive's C02, 16 terminals, `templates mixed`) is the measured regression: throughput resolves nothing (B/A 1.087 and 1.010 on reps 2 and 3; rep 1's 1.372 sits on a disturbed A cell with 163 aborts, 15 failed transactions and a 16.8 s maximum latency, and is not read), Payment's p50 is lower (2.854 ms to 2.426 ms, median below), but **Delivery p50 rises from 8.7 ms to 83.0 ms and p99 from 59.3 ms to 299.3 ms, OrderStatus p50 0.158 ms to 0.175 ms and p99 1.619 ms to 1.865 ms, StockLevel p50 0.548 ms to 0.762 ms and p99 2.227 ms to 2.821 ms, every one above A's range in all three reps.** C02x (C02 with no template registered, H7) is not met on the paired reading: NOPM B/A 0.979, 0.974 and 0.982 and server CPU a transaction +2.2 %, +2.2 % and +1.5 %, the same sign and size in all three interleaved pairs, while B's median (175,185 NOPM) is inside A's range (171,921 to 179,901 NOPM). An isolating cell (E1: arm C, B's source with the forms switched off by one line) brings C02m back to A's level on every explicit statement's server CPU a call (0.97 to 1.03 of A's, where B's is 1.19 to 1.47) and on Delivery p50 (A 8.4 / 9.1 ms, B 254.0 / 80.9 ms, C 9.9 / 9.3 ms), so the regression comes from the kept forms (stages S2 to S4) and not from S1's head or the build. **Where the time goes is located to a latch**: at C02m the latch symbols' share of the server's cycles rises, and the kind that waits more in B is the buffer pool's frame-table latch (E3, a flat cycle profile, and the instance's contention counters; `[verified]` for the symbol and the counter, the call sites unverified). In A the latch symbols already take 40.6 % of the server's sampled cycles at this cell, 41.6 % in arm C and **53.2 % in B**; B executes **0.741 to 0.743 of A's instructions a transaction** (E2, `perf stat`: 3.23 M to 2.40 M and 3.27 M to 2.42 M) and **1.039 to 1.069 of its cycles**, so instructions a cycle fall from 1.20 and 1.03 to 0.84 and 0.74; arm C is 0.99 of A in both; frame-table wait a transaction is 104.7 to 186.4 µs in A and 169.8 to 264.0 µs in B, **B above A by 65 to 94 µs in all seven C02m groups**. The forms take the compile out of a call, the cores reach the frame-table latch sooner, and the time saved is waited out there; every statement that fetches a page pays it, which is the 10 to 44 % more CPU a call outside a `CALL`. At C04m (one terminal) the frame-table wait is 3.4 µs a transaction in A and 3.6 µs in B, nothing contends, and the gain shows whole. `[refuted]` as the main cause: the forms' cache footprint (E2: LLC misses a transaction 0.947 and 0.967 of A's, L2 load misses 1.078 and 1.041, L3 load misses 1.084 and 1.106). Delivery's rise lies almost wholly outside its statements' server-side elapsed time, in the driver's queue of deferred Deliveries (mean depth 26 to 32 in B against 1.4 to 1.9 in A); why a rise of under 100 µs a transaction in summed wait becomes a Delivery p50 9 to 61 times A's is **not located** (section 5.6). A fix lies in the frame table's latch (`docs/spec/eviction.md`, `docs/spec/page.md` §8), not in the forms; it is not built and not measured. Under `DEV-TMPFS` no cell saturates the server's cores (C02m 4.1 to 4.6 of 8 cores busy, C04m 0.8 to 1.0, C02x 2.3 to 2.4): C02m and C02x are bound by row-lock waits (71 % and 88 % of ASH samples), C04m by the one terminal's serial path.

## Stamp

| | |
|---|---|
| Date and time executed | A/B: 2026-12-09 10:42:24 UTC (19:42:24 (KST)) lock taken, loads to 10:44:27 UTC, the 18 cells 10:44:54 to 11:13:26 UTC (19:44:54 to 20:13:26 (KST)). E1: 11:20:30 to 11:29:44 UTC (20:20:30 to 20:29:44 (KST)). Arms A and B built 09:49:07 to 09:49:55 UTC, arm C 11:19:42 to 11:20:22 UTC (a first attempt at 11:19:29 built B's source and was discarded). The A/B's cells run in the order of `archive/.../progress.txt` (rep 1 AB, rep 2 BA, rep 3 AB; inside a rep C02m, C04m, C02x) |
| Version | **`git describe --tags` = `v3.6.28-13-gee0737a68`** |
| Branch, worktree, commit | branch `wf-tmpl-ab-001`, worktree `wf-tmpl-ab-001`, HEAD `ee0737a68` ("TMPL-AB-001-S6 (1 of 2)", 2026-12-09 09:35:54 UTC). **Tree dirty** when this file was written: one deleted bug file and edits to `docs/inflight/known-gaps.md`, the work order, `manual/sql/sql.md`, `tests/drop_table_reclaim_test.cpp` and `tests/reclaim_census.hpp`; none is under `src/` or `include/`, and no binary below was built from the working tree (each arm is `git archive <commit>`) |
| Arm A (opening) | `55f069866`, `v3.6.28-5-g55f069866`, "TMPL-AB-001 written" (2026-12-09 02:17:31 UTC): the commit TMPL-AB-001 opened from, holding none of this milestone's kept forms. `kds_server_A` sha256 `d8ec47f9868335615156c4d7a92f731cc3b9e44a40c6c72f28657ea3243abdcf`, built 09:49:55 UTC |
| Arm B (closing) | the engine source of `ee0737a68` (S1 to S5, and S6 (1 of 2)'s 4-line addition and 2-line removal in `src/server/sys_views.cpp`): `kds_server_B` sha256 `51265920437a109b0afa15fcc3429be82b3bafcf02adc4478bcc7be029f7fed7`, built 09:49:54 UTC, **14 minutes after the commit** (09:35:54 UTC), so the binary is not older than HEAD |
| Arm C (E1 only) | arm B's source with `bool template_forms_kept_ = false;  // E1 spike: forms off` at `include/kds/server/command_dispatcher.hpp:4346` (B's line is `= true`): a spike, never committed (the `CALL` costs A's CPU in this arm, 0.983 and 0.994, so the flag removes the `CALL`'s saving as well; what else it gates is not read here). `kds_server_C` sha256 `aa9793446e667b1c167445b327d0830a93b58a29ba8e5c0c68c4d8de7ad6b507`, built 11:20:22 UTC |
| Binary provenance | each arm built from `git archive <commit>` into its own tree under `~/bench-runs/tmpl-ab-001-close/src-{A,B,C}`, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON`, target `kds_server` (`CMakeCache.txt` of A and B read). **A source check made when this file was written** (`archive/.../verify_src.py`, blob against `git ls-tree`): `src/`, `include/`, `CMakeLists.txt`, `cmake/` and `contrib/` of `src-A` match `55f069866` in all 454 files, of `src-B` match `ee0737a68` in all 460, and `src-C` differs from `ee0737a68` in 1 file, `command_dispatcher.hpp`. The scratch script that built the arms, `archive/.../prep.sh`, names `d5a9b271c` for B and the `prep-inner.sh` it generates names `ee0737a68`; the two commits differ in `src/server/sys_views.cpp` (4 lines added, 2 removed), and the blob check is what this file relies on. Servers start from the copies `bin/kds_server_{A,B,C}`; the copies' mtimes (09:49:54, 09:49:55 and 11:20:22 UTC; 18:49:54, 18:49:55 and 20:20:22 (KST)) precede their first cell, and their hashes are in `archive/.../bin.sha256`, written at 11:20 UTC (20:20 (KST)), after the A/B |
| Build type | Release, all three |
| **Method** | **`DEV-TMPFS`** (`bench/README.md`, "A measurement names its method"; operator-named method for the close by M21): the WAL directory on tmpfs (`/dev/shm/tmpl-ab-close/<cell>`, a fresh copy a cell, removed after it), the data file on disk. **Cannot be read under this method:** a sync's cost and a body's write. `commit.wal_flush` here is the group-commit wait on the reactor's flush cycle with a free sync, not a durability figure; nothing here speaks for `strict`, `relaxed` or the NVMe's commit path |
| Device (data file) | `/dev/mapper/fedora-root`, `xfs`, on `nvme0n1` (the drive `CLAUDE.md` names: Sandisk Optimus 5100). **`df -T` was not run by the rig**; it was read when this file was written (`/` xfs, `/dev/shm` tmpfs) and the collector's `--device nvme0n1` is in `run.py`. A fresh reflink copy (`cp --reflink=auto`) of the base data file a cell, so a cell's first write to a shared extent is a copy-on-write on both arms. The drive's state was not probed: this is not a `DEV-GATED` run, and the data file's checkpoint writes (every 15 s) and C04m's page reads (below) meet the drive as it stood |
| Host | Intel Core Ultra 7 270K Plus, 24 cores, no SMT, 30 GiB, Linux 7.3.8-300.fc45; `lscpu -e` lists CPUs 0 to 7 at a 5.4 to 5.5 GHz maximum and CPUs 8 to 23 at 4.7 GHz (the P and E cores of a hybrid part); L3 36 MiB in one instance, L2 40 MiB in 12 instances |
| Pinning | server `taskset -c 0-7` with `cores = 8`, `reactor_cpus = 0..7`, in a systemd user scope (`MemoryMax=8G`); the driver `taskset -c 8-11`; the collector `taskset -c 12` (`run.py`) |
| Server configuration | the archive's `KDS-v3.6.22-AA` parameters, read from the archive at `c52b168`: `cores = 8`, `durability = group`, `buffer_pool_frames = 131072` (1 GiB), `checkpoint_interval_ms = 15000`, `checkpoint_spread_percent = 50`, `checkpoint_backlog = datasync`, `checkpoint_publish = needed`, `inline_cell_width = 64`, `disk_queue = ring`, `pass_emptied_leaves = on`, `unlink_emptied_leaves = on`, `reclaim_skip_ids = 64`, `call_yields_to_durable_commit = on`, `latch_spin_us = 20`, `lock_wake = first`; and `data_file`, `wal_dir`, `listen_address = 127.0.0.1`, `port = 15711`. **The last rep of an A/B cell (rep 3) and E1's rep 2 also set `ash_interval_ms = 100`** (both arms) |
| Driver | the perf archive's `oltpc`, the copy `bin/oltpc` (sha256 `f484ae94e3f10eba...`, equal to `harness/oltpc/target/release/oltpc`, built 2026-12-09 02:03:04 UTC, 11:03:04 (KST)), archive HEAD `c52b168` (2026-12-09 02:06:18 UTC, 11:06:18 (KST)). The binary was built three minutes before the archive's last two commits; that it holds their source is unverified. Unmodified. `oltpc run --engine kds --conn 127.0.0.1:15711:2 --warehouses W --terminals T --rampup 30 --measure 60 --seed 1+rep [--templates mixed]`. The driver's summary holds p50, p90, p95, p99, p99.9, max and mean a type and **no p0 and no p25**; the driver is read-only here, so neither is in any table |
| Cells | **C02m** = the archive's C02 (1 warehouse, 16 terminals) in `--templates mixed` (NewOrder and Payment as `CALL`s of 101 registered templates, the other three types as client statements); **C04m** = C04 (10 warehouses, 1 terminal) in `--templates mixed`; **C02x** = C02 with no `--templates` (0 registered, every statement a client statement; H7). Delivery is queued by the driver and run by `max(terminals / 4, 2)` workers: 4 at C02, 2 at C04 (`driver.json`) |
| Windows and reps | 30 s ramp-up + 60 s measured a cell, **3 reps an arm**, arms interleaved (AB, BA, AB), the same driver seed (`1 + rep`) for both arms of a pair; waits by ASH on the last rep (rep 3). E1: C02m, arms A, B, C, **2 reps** (ABC, CBA), the same windows, ASH on rep 2 |
| Data | one base data set per warehouse count, loaded once with arm A's binary (`oltpc load --threads 4 --seed 1`, `--kinds` the archive's per-table layout: every table BTREE but `oc_history`, HEAP): W1 600,115 rows, a 260 MB data file; W10 5,091,147 rows, a 3.0 GB data file (**larger than the 1 GiB pool**). Arm B and arm C mount a file arm A wrote (nothing in the milestone moves `kSuperBlockVersion`, which the closing commit's own gate says) |
| Load, per cell (rule 4) | `host.json` records, before each cell, `/proc/loadavg`, a count of `cc1plus` (0 in all 24 cells) and a count of `kds_server` processes (**3 in all 24 cells**, counted before the cell's own server started, so three servers that are not this run's, up throughout). 1-minute load 2.3 to 8.9 before the A/B's cells (column `load1 before` of the tables below) and 4.7 to 5.9 before E1's, 15-minute load 3.6 to 4.9: a standing load of about 4.5 that this run's own servers and drivers are a part of. `ctest` and `cmake --build` were **not** looked for (`bench/README.md` asks for both): a gap of the rig. This session's suite and builds did not overlap the A/B or E1 by the logs' times (`times.log`, `prep-times.log`, `suite-c1.time`), and the A/B and E1 ran under the host's `mlock measure` (S0's results file records a build waiting for a measure lock). What the other three servers did during the cells is unverified. C02m's rep 1 cells read load1 8.29 (27 s after the W10 load) and 8.89 |
| E2 and E3 (added after the A/B and E1) | **E2** (`perf stat`, counting, no sampling): C02m, arms A, B and C, 2 reps (rep 1 in the order A, B, C; rep 2 C, B, A), 30 s + 60 s, six `cpu_core` events (`instructions`, `cycles`, `cache-misses`, `dTLB-load-misses`, `mem_load_retired.l2_miss`, `mem_load_retired.l3_miss`) over the server process for 50 s from 35 s after the driver's start; measure lock asked 11:38:18 UTC, got 11:38:23 UTC (5 s), run 11:38:23 to 11:47:39 UTC (556 s). **E3** (`perf record -e cpu_core/cycles/ -F 1999`, flat, no call graph): C02m, one cell an arm in the order A, B, C, 30 s + 60 s, 40 s of sampling from 40 s after the driver's start, `ash_interval_ms = 100` on all three; asked 11:49:29 UTC, got 11:49:32 UTC (3 s), run 11:49:32 to 11:54:09 UTC (277 s). The runner's id for E2 was 1796815889662. Both run `run-e1.py` and the arms' binaries of E1 (the same three hashes); `oltpc check` passes in all nine cells; the load before each cell and the other `kds_server` count (3, not this run's) are in `host.json`, `cc1plus` 0. **E4** (a call-graph cell) was prepared (`run-e4.py`, `e4-measure.sh`, `e4-perf.sh`, archived) and **not run**: cut, because the contention counters already name the latch kind. |
| **Disturbance not controlled** | While E2 and E3 ran, CLA's earlier session was reading JSON files on the same host, with no CPU pin of its own, so the reads could land on the server's CPUs 0 to 7 (the driver and collector pins hold for their own threads only). The readings were small; their effect on E2's and E3's cells is **not measured**. A check would be a rerun of E2 on a host with nothing else reading. E2 and E3 carry no spread (2 reps and one cell), so their ratios are read inside a rep, against that rep's own A; a floor they leave is the difference between E2's two reps in A's server CPU a transaction (501 and 591 µs), of which the ASH sampler of rep 2 is a part (section 5.5). |
| Port (rule 5) | **15711**, chosen; never the default 15432 or 15433 |
| Checks | `oltpc check` (TPC-C conditions 1 to 4) after every cell: **pass in all 24 A/B and E1 cells and in E2's six and E3's three** (`checks.json`) |
| Lock waits (`mlock`) | **prep and build: waited 886 s for the build lock** (asked 09:34:21 UTC, got 09:49:07 UTC); **the A/B: waited 3,085 s for the measure lock** (asked 09:50:59 UTC, got 10:42:24 UTC); the suite and E1: 0 s. 3,971 s of waiting, outside the budget by `CLAUDE.md` and counted at a tenth below |
| Cut | the archive's own windows (120 s + 600 s); each kept form's A/B apart (R4); H7 on three statement kinds apart; any reading on the NVMe's commit path; E1 is 2 reps and one cell; E2 is 2 reps and one cell, E3 a flat profile of one cell an arm, neither at C04m or C02x; E4 not run; see "What was cut" |
| Budget | 68.7 minutes counted for the close, E2 and E3 included (80 minutes under M20's reading; about 153.1 minutes of the milestone under the stricter one): "What was cut, the budget, and what is not read" |

PostgreSQL was not measured for these shapes: the question is a version A/B and the floor does not bear on it (`bench/README.md`, rule 4's baseline is this engine's own run). No Oracle figure is carried.

## Cells and the mapping from flags to row counts

| cell | `oltpc run` flags | warehouses | terminals | Delivery workers | mode | base data set |
|---|---|---|---|---|---|---|
| C02m | `--warehouses 1 --terminals 16 --templates mixed` | 1 | 16 | 4 | 101 templates registered; NewOrder and Payment are `CALL`s | W1: 600,115 rows, 260 MB |
| C04m | `--warehouses 10 --terminals 1 --templates mixed` | 10 | 1 | 2 | the same 101 templates | W10: 5,091,147 rows, 3.0 GB |
| C02x | `--warehouses 1 --terminals 16` | 1 | 16 | 4 | none registered (0); every statement is a client statement | W1 |

The row-set sweep of `bench/README.md` rule 9 (200, 1K, 10K) does not apply: this driver's cardinality is the warehouse count, and the archive's scenarios define two sizes, W1 (C02) and W10 (C04); each is one row of the tables, and neither changes size inside a cell. A third size was not run.

## 1. Throughput and server CPU

`NOPM` is the driver's (NewOrder commits a minute); `tps` is every committed transaction over the 60 s window; server CPU a transaction is the server cgroup's `cpu.stat usage_usec` over the driver's own window divided by the window's commits (a diagnostic, never the bar). Aborts and "failed" are the driver's own; "failed" is a transaction the driver gave up on.

| cell | rep (order) | arm | NOPM | tps (all commits) | server CPU a transaction | server cores busy | aborts | failed | checks | load1 before |
|---|---|---|---|---|---|---|---|---|---|---|
| C02m | 1 (AB) | A | 164,698 NOPM | 6,109 tps | 481 µs | 2.94 cores | 163 aborts | 15 failed | pass | 8.29 |
| C02m | 1 (AB) | B | 226,032 NOPM | 8,375 tps | 490 µs | 4.11 cores | 46 aborts | 0 failed | pass | 8.89 |
| C02m | 2 (BA) | B | 246,878 NOPM | 9,155 tps | 491 µs | 4.49 cores | 6 aborts | 0 failed | pass | 4.36 |
| C02m | 2 (BA) | A | 227,045 NOPM | 8,418 tps | 491 µs | 4.13 cores | 9 aborts | 0 failed | pass | 6.18 |
| C02m | 3 (AB, ASH) | A | 205,584 NOPM | 7,613 tps | 557 µs | 4.24 cores | 3 aborts | 0 failed | pass | 5.03 |
| C02m | 3 (AB, ASH) | B | 207,717 NOPM | 7,688 tps | 596 µs | 4.58 cores | 8 aborts | 0 failed | pass | 5.33 |
| C04m | 1 (AB) | A | 68,681 NOPM | 2,524 tps | 350 µs | 0.88 cores | 0 aborts | 0 failed | pass | 7.05 |
| C04m | 1 (AB) | B | 90,211 NOPM | 3,330 tps | 263 µs | 0.88 cores | 0 aborts | 0 failed | pass | 3.92 |
| C04m | 2 (BA) | B | 93,307 NOPM | 3,466 tps | 279 µs | 0.97 cores | 0 aborts | 0 failed | pass | 6.23 |
| C04m | 2 (BA) | A | 60,223 NOPM | 2,226 tps | 353 µs | 0.79 cores | 0 aborts | 0 failed | pass | 3.77 |
| C04m | 3 (AB, ASH) | A | 73,094 NOPM | 2,713 tps | 353 µs | 0.96 cores | 0 aborts | 0 failed | pass | 5.64 |
| C04m | 3 (AB, ASH) | B | 93,866 NOPM | 3,476 tps | 274 µs | 0.95 cores | 0 aborts | 0 failed | pass | 2.79 |
| C02x | 1 (AB) | A | 179,294 NOPM | 6,655 tps | 351 µs | 2.33 cores | 0 aborts | 0 failed | pass | 4.03 |
| C02x | 1 (AB) | B | 175,575 NOPM | 6,519 tps | 359 µs | 2.34 cores | 0 aborts | 0 failed | pass | 4.23 |
| C02x | 2 (BA) | B | 175,185 NOPM | 6,498 tps | 357 µs | 2.32 cores | 0 aborts | 0 failed | pass | 3.26 |
| C02x | 2 (BA) | A | 179,901 NOPM | 6,669 tps | 349 µs | 2.33 cores | 0 aborts | 0 failed | pass | 4.75 |
| C02x | 3 (AB, ASH) | A | 171,921 NOPM | 6,365 tps | 375 µs | 2.39 cores | 0 aborts | 0 failed | pass | 2.32 |
| C02x | 3 (AB, ASH) | B | 168,780 NOPM | 6,251 tps | 380 µs | 2.38 cores | 0 aborts | 0 failed | pass | 3.55 |

**Rep 1 of C02m is disturbed in both arms and is not read.** Arm A's cell carries 163 aborts (157 are `deadlock`-class in the driver's count and match 157 `lock-wait fault net` lines in `kds.log`, a lock holder that had not decided after 1000 ms), 15 failed transactions and a Delivery maximum latency of 16,807.8 ms; arm B's carries 46 aborts (41 of the same kind), no failed transaction and a maximum of 4,857.5 ms; the 1-minute load before them was 8.29 (27 s after the W10 load) and 8.89. Reps 2 and 3 of C02m show 0 refusals of that kind in either arm. C04m's arm A holds a multi-second maximum in each rep (Delivery 13,382.1 ms in rep 1, NewOrder 10,730.2 ms in rep 2, Delivery 9,975.2 ms in rep 3; arm B's largest is 1,048.5 ms) with no abort, and the logs of reps 2 and 3 hold no fault-net line; their cause is unverified.

Paired reading (B over A inside each rep, then over the medians), with each arm's own spread (max over min, minus 1) as the noise floor the run itself provides:

| cell | metric | A reps 1-3 | B reps 1-3 | B/A per rep (ratio) | B/A of medians (ratio) | A's own spread (max/min - 1) | B's own spread |
|---|---|---|---|---|---|---|---|
| C02m | NOPM | 164,698 NOPM, 227,045 NOPM, 205,584 NOPM | 226,032 NOPM, 246,878 NOPM, 207,717 NOPM | 1.372, 1.087, 1.010 | 1.099 | 37.9% | 18.9% |
| C02m | tps | 6,109 tps, 8,418 tps, 7,613 tps | 8,375 tps, 9,155 tps, 7,688 tps | 1.371, 1.088, 1.010 | 1.100 | 37.8% | 19.1% |
| C02m | server CPU a transaction | 481 µs, 491 µs, 557 µs | 490 µs, 491 µs, 596 µs | 1.019, 1.000, 1.070 | 1.000 | 15.7% | 21.6% |
| C02m | server cores busy | 2.94 cores, 4.13 cores, 4.24 cores | 4.11 cores, 4.49 cores, 4.58 cores | 1.397, 1.088, 1.081 | 1.088 | 44.2% | 11.6% |
| C04m | NOPM | 68,681 NOPM, 60,223 NOPM, 73,094 NOPM | 90,211 NOPM, 93,307 NOPM, 93,866 NOPM | 1.313, 1.549, 1.284 | 1.359 | 21.4% | 4.1% |
| C04m | tps | 2,524 tps, 2,226 tps, 2,713 tps | 3,330 tps, 3,466 tps, 3,476 tps | 1.319, 1.557, 1.282 | 1.373 | 21.8% | 4.4% |
| C04m | server CPU a transaction | 350 µs, 353 µs, 353 µs | 263 µs, 279 µs, 274 µs | 0.752, 0.789, 0.776 | 0.777 | 1.0% | 6.0% |
| C04m | server cores busy | 0.88 cores, 0.79 cores, 0.96 cores | 0.88 cores, 0.97 cores, 0.95 cores | 0.992, 1.229, 0.995 | 1.081 | 21.9% | 10.4% |
| C02x | NOPM | 179,294 NOPM, 179,901 NOPM, 171,921 NOPM | 175,575 NOPM, 175,185 NOPM, 168,780 NOPM | 0.979, 0.974, 0.982 | 0.977 | 4.6% | 4.0% |
| C02x | tps | 6,655 tps, 6,669 tps, 6,365 tps | 6,519 tps, 6,498 tps, 6,251 tps | 0.980, 0.974, 0.982 | 0.976 | 4.8% | 4.3% |
| C02x | server CPU a transaction | 351 µs, 349 µs, 375 µs | 359 µs, 357 µs, 380 µs | 1.022, 1.022, 1.015 | 1.022 | 7.3% | 6.6% |
| C02x | server cores busy | 2.33 cores, 2.33 cores, 2.39 cores | 2.34 cores, 2.32 cores, 2.38 cores | 1.002, 0.995, 0.997 | 1.002 | 2.4% | 2.6% |

**C02m rep 1's ratio (1.372) sits on arm A's disturbed cell and is not a result.** The reading of C02m's throughput rests on reps 2 and 3: B/A 1.087 and 1.010, against arm spreads over those two reps of 10.4 % (A) and 18.9 % (B). Both deltas are inside the floor; **C02m's throughput is level, and neither a gain nor a loss is read from it.** Server CPU a transaction (B over A 1.000 and 1.070 on reps 2 and 3) is not lower in B at C02m.

**C04m reads a gain**: B's lowest rep (90,211 NOPM) is 23.4 % above A's highest (73,094 NOPM), the tps medians are 2,524 (A) and 3,466 (B) (1.373), and B's spread (4.1 %) is the tighter. The largest ratio, 1.549, pairs B with arm A's rep 2, the one that holds a 10.7 s NewOrder stall; the other two pairs, 1.313 and 1.284, do not. Server CPU a transaction falls to 0.777 of A's at the medians.

**C02x reads 0.979, 0.974 and 0.982** (-2.1 %, -2.6 %, -1.8 %), each smaller than the arms' own spreads (4.6 % and 4.0 %) and all of one sign; section 3 reads it against H7.

## 2. Latency by transaction type (the bar)

The driver's summary holds p50, p90, p95, p99, p99.9, max and mean for each type and no p0 or p25. The tables give each arm's median over its three reps; the "B outside A's range" column reads B's three reps against A's three (`below` / `above`: all three of B's reps outside A's [min, max] on that side; `median below` / `median above`: B's median outside A's range with at least one B rep inside; `inside`: B's median inside A's range). `Delivery (queued)` is the driver's deferred Delivery, timed from the terminal queueing it to the worker committing it (`oltpc.rs`, line 1275), so it holds the wait in the driver's own queue (section 5.2). Every percentile's range reading is in `agg.out`.

### 2.1 C04m (10 warehouses, 1 terminal, `templates mixed`)

| type | arm | commits (median of 3 reps) | p50 | p90 | p95 | p99 | p99.9 | max | mean |
|---|---|---|---|---|---|---|---|---|---|
| NewOrder | A | 68,681 commits | 0.622 ms | 1.011 ms | 1.119 ms | 1.466 ms | 3.742 ms | 93.741 ms | 0.700 ms |
| NewOrder | B | 93,307 commits | 0.434 ms | 1.000 ms | 1.087 ms | 1.445 ms | 3.880 ms | 36.616 ms | 0.516 ms |
| Payment | A | 64,749 commits | 0.111 ms | 0.233 ms | 0.275 ms | 0.471 ms | 3.394 ms | 9.618 ms | 0.143 ms |
| Payment | B | 89,617 commits | 0.084 ms | 0.192 ms | 0.241 ms | 0.433 ms | 1.038 ms | 15.585 ms | 0.105 ms |
| OrderStatus | A | 5,914 commits | 0.106 ms | 0.128 ms | 0.143 ms | 0.335 ms | 1.174 ms | 8.464 ms | 0.113 ms |
| OrderStatus | B | 8,303 commits | 0.104 ms | 0.122 ms | 0.134 ms | 0.332 ms | 0.947 ms | 8.735 ms | 0.110 ms |
| Delivery (queued) | A | 5,922 commits | 1.827 ms | 3.699 ms | 4.345 ms | 5.936 ms | 8.852 ms | 9,975.228 ms | 3.940 ms |
| Delivery (queued) | B | 8,320 commits | 1.919 ms | 4.136 ms | 5.001 ms | 7.387 ms | 11.760 ms | 19.470 ms | 2.468 ms |
| StockLevel | A | 6,197 commits | 0.178 ms | 0.220 ms | 0.272 ms | 0.375 ms | 0.625 ms | 1.623 ms | 0.188 ms |
| StockLevel | B | 8,303 commits | 0.175 ms | 0.215 ms | 0.248 ms | 0.440 ms | 0.633 ms | 6.067 ms | 0.187 ms |

The bar's columns, rep by rep:

| type | p50, A reps 1-3 | p50, B reps 1-3 | p50: B outside A's range | p99, A reps 1-3 | p99, B reps 1-3 | p99: B outside A's range |
|---|---|---|---|---|---|---|
| NewOrder | 0.622 ms / 0.623 ms / 0.618 ms | 0.434 ms / 0.448 ms / 0.434 ms | below | 2.299 ms / 1.244 ms / 1.466 ms | 1.694 ms / 1.374 ms / 1.445 ms | inside |
| Payment | 0.111 ms / 0.111 ms / 0.111 ms | 0.083 ms / 0.085 ms / 0.084 ms | below | 0.406 ms / 0.471 ms / 0.478 ms | 0.330 ms / 0.433 ms / 0.455 ms | inside |
| OrderStatus | 0.107 ms / 0.106 ms / 0.106 ms | 0.103 ms / 0.106 ms / 0.104 ms | median below | 0.596 ms / 0.286 ms / 0.335 ms | 0.332 ms / 0.303 ms / 0.340 ms | inside |
| Delivery (queued) | 1.827 ms / 1.794 ms / 1.924 ms | 1.845 ms / 1.919 ms / 1.922 ms | inside | 5.936 ms / 5.892 ms / 6.555 ms | 6.142 ms / 7.387 ms / 7.958 ms | median above |
| StockLevel | 0.177 ms / 0.178 ms / 0.178 ms | 0.171 ms / 0.178 ms / 0.175 ms | median below | 0.375 ms / 0.368 ms / 0.380 ms | 0.392 ms / 0.440 ms / 0.452 ms | above |

**A gain, and a rise above A's range on two types.** NewOrder's p50 (0.622 ms to 0.434 ms) and Payment's (0.111 ms to 0.084 ms) are below A's range in all three reps, and NewOrder's mean falls from 0.700 ms to 0.516 ms; these are the two types served by `CALL`. **What rises:** StockLevel p99 0.375 ms to 0.440 ms (+17.3 %; B 0.392, 0.440 and 0.452 ms against A's 0.368 to 0.380 ms: above in 3 of 3 reps); Delivery p90 3.699 ms to 4.136 ms and p95 4.345 ms to 5.001 ms and p99 5.936 ms to 7.387 ms (+24.4 %), each `median above` (B's rep 1 is inside A's range), and Delivery p99.9 8.852 ms to 11.760 ms, above in 3 of 3 reps; StockLevel's maximum (1.623 ms to 6.067 ms, median above). **By the README's rule a gain that carries a regression is a regression, so C04m reads as a regression by the letter** (StockLevel p99 is above A's range in every rep). The rises are small in absolute terms (0.065 ms on a 0.375 ms p99; 1.45 ms on Delivery's p99) and StockLevel's p50 and mean are level (0.178 ms and 0.188 ms against 0.175 ms and 0.187 ms); whether the bar's letter is applied to a tail rise of that size is the operator's, and this file does not soften the reading. Delivery and StockLevel are client-statement types (as is OrderStatus, whose p99 is inside A's range here), and the cause of their tail rise is unverified (section 5 reads the statements' CPU: the stock-level join's CPU a call is level at C04m, 0.981 to 0.995 of A's).

### 2.2 C02m (1 warehouse, 16 terminals, `templates mixed`)

| type | arm | commits (median of 3 reps) | p50 | p90 | p95 | p99 | p99.9 | max | mean |
|---|---|---|---|---|---|---|---|---|---|
| NewOrder | A | 205,584 commits | 1.089 ms | 2.480 ms | 3.189 ms | 4.933 ms | 8.717 ms | 44.848 ms | 1.508 ms |
| NewOrder | B | 226,032 commits | 1.074 ms | 2.587 ms | 3.300 ms | 5.192 ms | 10.007 ms | 84.361 ms | 1.476 ms |
| Payment | A | 196,354 commits | 2.854 ms | 5.274 ms | 6.224 ms | 8.496 ms | 15.786 ms | 71.874 ms | 3.205 ms |
| Payment | B | 215,843 commits | 2.426 ms | 4.640 ms | 5.504 ms | 8.028 ms | 15.818 ms | 75.916 ms | 2.767 ms |
| OrderStatus | A | 18,122 commits | 0.158 ms | 0.591 ms | 0.867 ms | 1.619 ms | 3.172 ms | 6.863 ms | 0.265 ms |
| OrderStatus | B | 20,108 commits | 0.175 ms | 0.606 ms | 0.938 ms | 1.865 ms | 4.244 ms | 10.061 ms | 0.336 ms |
| Delivery (queued) | A | 18,412 commits | 8.708 ms | 29.412 ms | 38.664 ms | 59.286 ms | 102.438 ms | 140.222 ms | 13.264 ms |
| Delivery (queued) | B | 20,421 commits | 83.011 ms | 236.487 ms | 271.119 ms | 299.288 ms | 335.598 ms | 358.673 ms | 103.489 ms |
| StockLevel | A | 18,316 commits | 0.548 ms | 1.201 ms | 1.500 ms | 2.227 ms | 3.842 ms | 7.994 ms | 0.680 ms |
| StockLevel | B | 20,112 commits | 0.762 ms | 1.564 ms | 1.887 ms | 2.821 ms | 4.581 ms | 16.835 ms | 0.894 ms |

The bar's columns, rep by rep:

| type | p50, A reps 1-3 | p50, B reps 1-3 | p50: B outside A's range | p99, A reps 1-3 | p99, B reps 1-3 | p99: B outside A's range |
|---|---|---|---|---|---|---|
| NewOrder | 1.072 ms / 1.089 ms / 1.211 ms | 1.069 ms / 1.074 ms / 1.291 ms | inside | 4.842 ms / 4.933 ms / 5.317 ms | 5.192 ms / 5.007 ms / 6.116 ms | inside |
| Payment | 2.800 ms / 2.854 ms / 3.181 ms | 2.416 ms / 2.426 ms / 2.903 ms | median below | 8.496 ms / 8.492 ms / 9.284 ms | 8.028 ms / 7.557 ms / 8.739 ms | median below |
| OrderStatus | 0.153 ms / 0.158 ms / 0.164 ms | 0.173 ms / 0.175 ms / 0.193 ms | above | 1.619 ms / 1.543 ms / 1.713 ms | 1.865 ms / 1.776 ms / 2.121 ms | above |
| Delivery (queued) | 8.481 ms / 8.708 ms / 8.858 ms | 130.201 ms / 83.011 ms / 74.610 ms | above | 59.286 ms / 73.312 ms / 58.393 ms | 437.392 ms / 297.922 ms / 299.288 ms | above |
| StockLevel | 0.543 ms / 0.548 ms / 0.688 ms | 0.762 ms / 0.762 ms / 1.010 ms | above | 2.213 ms / 2.227 ms / 2.717 ms | 2.785 ms / 2.821 ms / 3.604 ms | above |

**A measured regression, by the bar.** Throughput is level (section 1), Payment's p50 is lower (2.854 ms to 2.426 ms, median below: B's rep 3, 2.903 ms, is inside A's range) and so are p90, p95, p99 and the mean (`median below`), NewOrder's p50 and p99 are inside A's range; **but three types' p50 or p99 rise above A's range in all three reps:** Delivery p50 8.708 ms to 83.011 ms (130.201 / 83.011 / 74.610 ms against 8.481 / 8.708 / 8.858 ms) and p99 59.286 ms to 299.288 ms; OrderStatus p50 0.158 ms to 0.175 ms and p99 1.619 ms to 1.865 ms; StockLevel p50 0.548 ms to 0.762 ms and p99 2.227 ms to 2.821 ms. The same three types' means are above A's range as well, and so are p90 and p95 for Delivery and StockLevel (`median above` for OrderStatus; `agg.out`), and NewOrder's p99.9 is `median above` (10.007 ms against A's 8.350 to 8.848 ms). **R4's line - "no type's p50 or p99 rising" - is not met at C02m.** OrderStatus and StockLevel are client statements timed by the terminal (server elapsed plus the client's round trip); Delivery is the queued type and its figure is read in section 5.2.

### 2.3 C02x (1 warehouse, 16 terminals, no template registered)

| type | arm | commits (median of 3 reps) | p50 | p90 | p95 | p99 | p99.9 | max | mean |
|---|---|---|---|---|---|---|---|---|---|
| NewOrder | A | 179,294 commits | 0.957 ms | 1.641 ms | 1.963 ms | 2.747 ms | 4.171 ms | 36.161 ms | 1.050 ms |
| NewOrder | B | 175,185 commits | 0.971 ms | 1.671 ms | 2.008 ms | 2.855 ms | 4.343 ms | 38.382 ms | 1.068 ms |
| Payment | A | 171,516 commits | 4.323 ms | 6.246 ms | 6.989 ms | 9.347 ms | 24.147 ms | 169.640 ms | 4.460 ms |
| Payment | B | 167,782 commits | 4.432 ms | 6.440 ms | 7.214 ms | 9.665 ms | 23.918 ms | 78.612 ms | 4.564 ms |
| OrderStatus | A | 16,059 commits | 0.111 ms | 0.155 ms | 0.185 ms | 0.287 ms | 0.737 ms | 2.295 ms | 0.120 ms |
| OrderStatus | B | 15,719 commits | 0.113 ms | 0.164 ms | 0.200 ms | 0.313 ms | 0.834 ms | 11.723 ms | 0.126 ms |
| Delivery (queued) | A | 15,957 commits | 1.802 ms | 3.776 ms | 4.737 ms | 7.489 ms | 12.230 ms | 20.801 ms | 2.297 ms |
| Delivery (queued) | B | 15,560 commits | 1.847 ms | 3.899 ms | 4.877 ms | 7.763 ms | 12.461 ms | 23.495 ms | 2.371 ms |
| StockLevel | A | 16,040 commits | 0.256 ms | 0.392 ms | 0.480 ms | 0.828 ms | 1.471 ms | 3.734 ms | 0.285 ms |
| StockLevel | B | 15,640 commits | 0.267 ms | 0.418 ms | 0.505 ms | 0.821 ms | 1.599 ms | 3.634 ms | 0.299 ms |

The bar's columns, rep by rep:

| type | p50, A reps 1-3 | p50, B reps 1-3 | p50: B outside A's range | p99, A reps 1-3 | p99, B reps 1-3 | p99: B outside A's range |
|---|---|---|---|---|---|---|
| NewOrder | 0.957 ms / 0.954 ms / 0.997 ms | 0.971 ms / 0.966 ms / 1.008 ms | inside | 2.747 ms / 2.739 ms / 2.876 ms | 2.855 ms / 2.797 ms / 2.923 ms | inside |
| Payment | 4.323 ms / 4.314 ms / 4.546 ms | 4.432 ms / 4.414 ms / 4.646 ms | inside | 8.948 ms / 9.347 ms / 9.549 ms | 9.396 ms / 9.665 ms / 9.673 ms | median above |
| OrderStatus | 0.111 ms / 0.111 ms / 0.112 ms | 0.113 ms / 0.112 ms / 0.114 ms | median above | 0.287 ms / 0.280 ms / 0.304 ms | 0.293 ms / 0.442 ms / 0.313 ms | median above |
| Delivery (queued) | 1.802 ms / 1.784 ms / 1.926 ms | 1.847 ms / 1.834 ms / 1.951 ms | inside | 7.051 ms / 7.489 ms / 8.317 ms | 7.763 ms / 7.152 ms / 7.863 ms | inside |
| StockLevel | 0.256 ms / 0.255 ms / 0.290 ms | 0.267 ms / 0.258 ms / 0.294 ms | inside | 0.784 ms / 0.828 ms / 1.025 ms | 0.821 ms / 0.818 ms / 1.066 ms | inside |

Every p50 and p99 is `inside` A's range or `median above` by one or two rep-widths (Payment p99 9.347 ms to 9.665 ms, OrderStatus p50 0.111 ms to 0.113 ms and p99 0.287 ms to 0.313 ms, +3.4 %, +1.8 % and +9.1 %), with all five types' means 1.8 % to 5.0 % higher in B; p99.9 is above A's range for NewOrder (4.171 ms to 4.343 ms) and OrderStatus (0.737 ms to 0.834 ms). Nothing is large; the direction is B's.

## 3. H7: a statement outside any template pays nothing (C02x)

**Not met on the paired reading; inside A's spread on the unpaired one.** Both facts are stated, because the order words H7's refutation as "slower outside the arm's spread" and the data reads differently by the two readings:

| reading | NOPM | server CPU a transaction |
|---|---|---|
| paired, B over A in each interleaved pair | 0.979, 0.974, 0.982 (-2.1 %, -2.6 %, -1.8 %), the same sign in 3 of 3 pairs | 1.022, 1.022, 1.015 (+2.2 %, +2.2 %, +1.5 %), the same sign in 3 of 3 pairs |
| unpaired, B's reps against A's range | B 175,575 / 175,185 / 168,780 NOPM against A's 171,921 to 179,901 NOPM (spread 4.6 %): B's median is inside, B's rep 3 is below A's lowest by 1.8 % | B 359 / 357 / 380 µs against A's 349 to 375 µs: B's median (359 µs) is inside |

H7's three statement kinds read in one cell of client statements (this cell), by the server's own counters, B over A, CPU a call, reps 1 / 2 / 3 (from `stmt.out`): a point read (`item read`) 1.029 / 1.037 / 1.015, a keyed update (`stock upd`) 1.034 / 1.032 / 1.028, a single-row insert (`ol insert`) 1.015 / 1.025 / 1.007; across the twelve explicit shapes of the cell the ratio runs 1.007 to 1.066 with a median of 1.030, and none of the 36 (shape, rep) readings is below 1.0. B's server cores busy are level (2.34 against 2.33 cores in rep 1). **The paired fall is the same sign and size in every pair, and the statements' CPU rises by about the same amount (1 to 7 %); its cause is not isolated** - no template is registered in this cell, so no form exists in it, and arm C was not run at C02x: what in B's path for a statement outside a template costs the 2 % is unknown. The waits say how a 2 % longer path shows as throughput here: C02x is bound by the row lock (`app.lock_wait` 88 % of ASH samples, 1,987 µs against 2,024 µs a commit, +1.9 %), a closed loop of 16 terminals, so a longer hold converts to throughput one for one (`[hypothesis]`, not isolated).

## 4. E1: the forms switched off (arm C) isolates the C02m regression to the kept forms

E1 re-runs C02m with three arms: A, B and C (B's source with `template_forms_kept_ = false`), 2 reps each, in the order ABC then CBA, the same 30 s + 60 s windows. **With the forms off (arm C), every explicit statement's server CPU a call is 0.97 to 1.03 of A's; in B it is 1.19 to 1.47.**

| rep (order) | arm | NOPM | tps (all commits) | server CPU a transaction | server cores busy | aborts | failed | checks | load1 before |
|---|---|---|---|---|---|---|---|---|---|
| 1 (ABC) | A | 228,552 NOPM | 8,467 tps | 491 µs | 4.16 cores | 6 aborts | 0 failed | pass | 4.66 |
| 1 (ABC) | B | 238,937 NOPM | 8,850 tps | 516 µs | 4.56 cores | 7 aborts | 0 failed | pass | 5.40 |
| 1 (ABC) | C | 233,893 NOPM | 8,665 tps | 488 µs | 4.23 cores | 11 aborts | 0 failed | pass | 5.45 |
| 2 (CBA, ASH) | C | 204,912 NOPM | 7,606 tps | 566 µs | 4.30 cores | 9 aborts | 0 failed | pass | 5.53 |
| 2 (CBA, ASH) | B | 206,586 NOPM | 7,663 tps | 601 µs | 4.61 cores | 6 aborts | 0 failed | pass | 5.27 |
| 2 (CBA, ASH) | A | 204,618 NOPM | 7,596 tps | 564 µs | 4.28 cores | 7 aborts | 0 failed | pass | 5.87 |

NOPM B/A is 1.045 and 1.010 and C/A 1.023 and 1.001: with two reps and no spread to judge by, C02m's throughput is level across the three arms, as in section 1. Server CPU a transaction: A 491 and 564 µs, B 516 and 601 µs (+5.1 %, +6.6 %), C 488 and 566 µs (-0.6 %, +0.4 %).

| type | percentile | A rep 1 / rep 2 | B rep 1 / rep 2 | C rep 1 / rep 2 |
|---|---|---|---|---|
| NewOrder | p50 | 1.085 ms / 1.225 ms | 1.118 ms / 1.306 ms | 1.065 ms / 1.226 ms |
| NewOrder | p90 | 2.463 ms / 2.797 ms | 2.657 ms / 3.189 ms | 2.399 ms / 2.825 ms |
| NewOrder | p95 | 3.157 ms / 3.555 ms | 3.379 ms / 4.050 ms | 3.047 ms / 3.575 ms |
| NewOrder | p99 | 4.947 ms / 5.449 ms | 5.163 ms / 6.287 ms | 4.701 ms / 5.435 ms |
| NewOrder | p99.9 | 8.661 ms / 8.777 ms | 8.353 ms / 9.926 ms | 7.744 ms / 8.862 ms |
| NewOrder | max | 46.569 ms / 49.973 ms | 199.256 ms / 87.495 ms | 37.638 ms / 23.368 ms |
| NewOrder | mean | 1.363 ms / 1.528 ms | 1.415 ms / 1.662 ms | 1.327 ms / 1.530 ms |
| Payment | p50 | 2.828 ms / 3.167 ms | 2.508 ms / 2.872 ms | 2.787 ms / 3.133 ms |
| Payment | p90 | 5.189 ms / 5.737 ms | 4.741 ms / 5.517 ms | 5.063 ms / 5.703 ms |
| Payment | p95 | 6.132 ms / 6.727 ms | 5.588 ms / 6.475 ms | 5.949 ms / 6.732 ms |
| Payment | p99 | 8.492 ms / 9.140 ms | 7.639 ms / 8.890 ms | 8.103 ms / 9.191 ms |
| Payment | p99.9 | 18.092 ms / 17.221 ms | 14.922 ms / 14.117 ms | 14.602 ms / 15.800 ms |
| Payment | max | 115.291 ms / 45.539 ms | 201.471 ms / 27.045 ms | 40.474 ms / 250.739 ms |
| Payment | mean | 2.883 ms / 3.191 ms | 2.608 ms / 2.977 ms | 2.820 ms / 3.181 ms |
| OrderStatus | p50 | 0.152 ms / 0.167 ms | 0.177 ms / 0.196 ms | 0.154 ms / 0.170 ms |
| OrderStatus | p90 | 0.566 ms / 0.627 ms | 0.603 ms / 0.730 ms | 0.535 ms / 0.634 ms |
| OrderStatus | p95 | 0.863 ms / 0.956 ms | 0.920 ms / 1.155 ms | 0.822 ms / 0.993 ms |
| OrderStatus | p99 | 1.620 ms / 1.771 ms | 1.711 ms / 2.265 ms | 1.488 ms / 1.885 ms |
| OrderStatus | p99.9 | 3.088 ms / 3.137 ms | 3.161 ms / 3.724 ms | 2.660 ms / 3.561 ms |
| OrderStatus | max | 7.563 ms / 10.500 ms | 8.302 ms / 7.475 ms | 9.988 ms / 11.895 ms |
| OrderStatus | mean | 0.260 ms / 0.286 ms | 0.290 ms / 0.341 ms | 0.252 ms / 0.294 ms |
| Delivery (queued) | p50 | 8.432 ms / 9.148 ms | 254.025 ms / 80.897 ms | 9.898 ms / 9.330 ms |
| Delivery (queued) | p90 | 28.150 ms / 29.643 ms | 645.480 ms / 248.935 ms | 33.292 ms / 32.045 ms |
| Delivery (queued) | p95 | 35.662 ms / 37.562 ms | 697.168 ms / 288.172 ms | 43.407 ms / 42.655 ms |
| Delivery (queued) | p99 | 49.603 ms / 58.368 ms | 738.847 ms / 337.308 ms | 63.103 ms / 70.610 ms |
| Delivery (queued) | p99.9 | 61.886 ms / 84.886 ms | 772.191 ms / 365.514 ms | 77.253 ms / 98.065 ms |
| Delivery (queued) | max | 71.661 ms / 106.245 ms | 792.209 ms / 397.723 ms | 92.085 ms / 117.654 ms |
| Delivery (queued) | mean | 12.363 ms / 13.367 ms | 299.800 ms / 105.021 ms | 14.604 ms / 14.353 ms |
| StockLevel | p50 | 0.561 ms / 0.699 ms | 0.813 ms / 1.005 ms | 0.560 ms / 0.719 ms |
| StockLevel | p90 | 1.255 ms / 1.637 ms | 1.707 ms / 2.140 ms | 1.205 ms / 1.684 ms |
| StockLevel | p95 | 1.546 ms / 2.019 ms | 2.019 ms / 2.548 ms | 1.475 ms / 2.040 ms |
| StockLevel | p99 | 2.263 ms / 3.001 ms | 2.920 ms / 3.677 ms | 2.189 ms / 2.884 ms |
| StockLevel | p99.9 | 3.461 ms / 4.451 ms | 4.471 ms / 5.687 ms | 3.511 ms / 4.280 ms |
| StockLevel | max | 7.409 ms / 6.280 ms | 7.848 ms / 9.295 ms | 7.034 ms / 7.772 ms |
| StockLevel | mean | 0.695 ms / 0.875 ms | 0.952 ms / 1.175 ms | 0.683 ms / 0.891 ms |

**Delivery p50: A 8.4 / 9.1 ms, B 254.0 / 80.9 ms, C 9.9 / 9.3 ms.** OrderStatus p50 (A 0.152 / 0.167 ms, B 0.177 / 0.196 ms, C 0.154 / 0.170 ms) and StockLevel p50 (A 0.561 / 0.699 ms, B 0.813 / 1.005 ms, C 0.560 / 0.719 ms) are level between A and C and above in B. **C's own readings against A that are not level**, which two reps without a spread cannot judge: Delivery p99 49.6 / 58.4 ms in A against 63.1 / 70.6 ms in C (+27 %, +21 %), Delivery p50 rep 1 8.4 ms against 9.9 ms (+17 %); NewOrder p99, Payment p99, OrderStatus p99 and StockLevel p99 are within the two arms' rep-to-rep differences. B's Delivery p50 is itself 254.0 ms in rep 1 and 80.9 ms in rep 2, a 3.1-fold spread between two reps of one arm.

Statement by statement, the server's own counters (`sys.statement_stats`, CPU a call; the delta over the collector's window; reps 1 and 2):

| statement | rep | A CPU a call | B CPU a call | C CPU a call | B/A (ratio) | C/A (ratio) | calls A, B, C |
|---|---|---|---|---|---|---|---|
| CALL | 1 | 348.52 µs | 326.72 µs | 342.46 µs | 0.937 | 0.983 | 425993, 445218, 435892 calls |
| CALL | 2 | 398.52 µs | 385.76 µs | 396.02 µs | 0.968 | 0.994 | 381897, 385316, 382347 calls |
| item read | 1 | 6.65 µs | 8.93 µs | 6.78 µs | 1.341 | 1.018 | 2285750, 2389034, 2338968 calls |
| item read | 2 | 8.15 µs | 10.72 µs | 8.43 µs | 1.316 | 1.034 | 2045261, 2065287, 2047688 calls |
| stock read | 1 | 7.55 µs | 9.42 µs | 7.63 µs | 1.247 | 1.010 | 309017, 323813, 316751 calls |
| stock read | 2 | 8.75 µs | 11.34 µs | 8.66 µs | 1.297 | 0.989 | 279141, 282130, 279558 calls |
| wh read | 1 | 12.31 µs | 15.95 µs | 12.23 µs | 1.295 | 0.994 | 228496, 238763, 233782 calls |
| wh read | 2 | 13.79 µs | 18.15 µs | 13.37 µs | 1.316 | 0.969 | 204550, 206533, 204798 calls |
| cust by name | 1 | 32.11 µs | 41.14 µs | 32.13 µs | 1.281 | 1.001 | 142921, 149485, 146317 calls |
| cust by name | 2 | 37.71 µs | 47.89 µs | 38.11 µs | 1.270 | 1.011 | 128817, 129917, 128924 calls |
| stock upd | 1 | 11.07 µs | 13.57 µs | 10.91 µs | 1.226 | 0.986 | 309017, 323813, 316751 calls |
| stock upd | 2 | 12.79 µs | 15.85 µs | 12.70 µs | 1.239 | 0.993 | 279141, 282130, 279558 calls |
| ol insert | 1 | 12.85 µs | 16.47 µs | 12.76 µs | 1.282 | 0.993 | 309017, 323813, 316751 calls |
| ol insert | 2 | 15.55 µs | 19.95 µs | 15.60 µs | 1.283 | 1.003 | 279141, 282131, 279558 calls |
| no delete | 1 | 10.14 µs | 13.26 µs | 10.08 µs | 1.307 | 0.993 | 244566, 261874, 251242 calls |
| no delete | 2 | 11.79 µs | 15.22 µs | 11.83 µs | 1.291 | 1.003 | 216508, 226046, 216664 calls |
| ol deliv upd | 1 | 36.41 µs | 53.07 µs | 36.99 µs | 1.458 | 1.016 | 203990, 208115, 208032 calls |
| ol deliv upd | 2 | 46.98 µs | 66.78 µs | 48.43 µs | 1.422 | 1.031 | 180882, 180472, 180996 calls |
| orders upd | 1 | 8.43 µs | 11.16 µs | 8.44 µs | 1.325 | 1.001 | 203990, 208115, 208032 calls |
| orders upd | 2 | 10.23 µs | 13.39 µs | 10.35 µs | 1.309 | 1.011 | 180882, 180472, 180996 calls |
| stock-level join | 1 | 515.82 µs | 756.14 µs | 512.87 µs | 1.466 | 0.994 | 20307, 21214, 20804 calls |
| stock-level join | 2 | 675.65 µs | 945.79 µs | 691.84 µs | 1.400 | 1.024 | 18385, 18552, 18409 calls |
| ol read | 2 | 13.35 µs | 16.68 µs | 13.22 µs | 1.249 | 0.990 | 199256, 198999, 199399 calls |
| no first | 1 | 14.00 µs | 16.69 µs | 14.03 µs | 1.192 | 1.002 | 244566, 261872, 251242 calls |
| no first | 2 | 15.31 µs | 18.67 µs | 15.52 µs | 1.220 | 1.014 | 216508, 226043, 216663 calls |
| COMMIT | 1 | 4.84 µs | 4.94 µs | 4.94 µs | 1.022 | 1.020 | 81739, 85201, 83635 calls |
| COMMIT | 2 | 4.93 µs | 5.06 µs | 4.87 µs | 1.027 | 0.987 | 73553, 74233, 73642 calls |
| BEGIN | 1 | 1.53 µs | 1.43 µs | 1.50 µs | 0.938 | 0.984 | 81932, 85398, 83834 calls |
| BEGIN | 2 | 1.52 µs | 1.44 µs | 1.50 µs | 0.947 | 0.989 | 73711, 74390, 73801 calls |

**Reading.** In arm C, with the same source as B and the forms off, the explicit statements return to A's cost (0.97 to 1.03) and the `CALL` returns to A's too (0.983 and 0.994 of A's); in B the explicit statements cost 19 to 47 % more per call and the `CALL` 3 to 6 % less. Whatever makes an explicit statement dearer in B at C02m exists only where the forms are built and used: it is not S1's head (arm C carries it), not the build (arm C is the same source), and not a rep-order or host effect shared by all arms. E1 does not say *what* the forms do to the statements beside them (sections 5.3 to 5.6).

## 5. Where the time goes: the frame table's latch

### 5.1 Statements outside a `CALL` cost more at C02m, and do not at C04m

B over A, server CPU a call, by cell and rep (`stmt.out`: the delta of `sys.statement_stats` over the collector's 60 s window; a shape is the statement text's first-seen form, matched by its leading words):

| statement (shape) | C02m: B/A CPU a call, reps 1 / 2 / 3 | C04m: B/A CPU a call, reps 1 / 2 / 3 | C02x: B/A CPU a call, reps 1 / 2 / 3 |
|---|---|---|---|
| CALL | 0.659 / 0.889 / 0.971 | 0.581 / 0.647 / 0.610 | - / - / - |
| item read | 1.291 / 1.277 / 1.320 | 0.984 / 1.005 / 0.992 | 1.029 / 1.037 / 1.015 |
| stock read | 1.206 / 1.218 / 1.250 | 0.992 / 1.097 / 1.034 | 1.036 / 1.017 / 1.014 |
| wh read | 1.298 / 1.259 / 1.317 | 0.968 / 1.322 / 1.108 | 1.066 / 1.041 / 1.033 |
| cust read | 1.279 / - / 1.302 | 0.980 / 1.017 / 0.984 | 1.035 / - / 1.010 |
| cust by name | 1.235 / 1.214 / 1.271 | 0.962 / 1.012 / 0.977 | 1.026 / 1.027 / 1.015 |
| stock upd | 1.204 / 1.200 / 1.260 | 1.034 / 1.254 / 1.045 | 1.034 / 1.032 / 1.028 |
| ol insert | 1.096 / 1.244 / 1.299 | 0.983 / 1.093 / 1.012 | 1.015 / 1.025 / 1.007 |
| no first | 1.151 / 1.135 / 1.214 | 1.052 / 1.350 / 1.077 | 1.037 / 1.032 / 1.016 |
| no delete | 1.247 / 1.225 / 1.292 | 1.032 / 1.050 / 1.043 | 1.030 / 1.038 / 1.016 |
| orders upd | 1.254 / 1.255 / 1.320 | 1.046 / 1.151 / 1.038 | 1.035 / 1.043 / 1.023 |
| ol deliv upd | 1.394 / 1.397 / 1.431 | 1.034 / 1.391 / 1.087 | 1.047 / 1.043 / 1.034 |
| ol read | - / 1.210 / - | - / - / - | - / 1.018 / - |
| stock-level join | 1.420 / 1.405 / 1.440 | 0.981 / 0.985 / 0.995 | 1.055 / 1.027 / 1.029 |
| BEGIN | 0.912 / 0.907 / 0.911 | 0.974 / 0.946 / 0.937 | 0.969 / 0.973 / 0.989 |
| COMMIT | 1.017 / 1.011 / 1.018 | 0.988 / 1.077 / 0.969 | 1.016 / 1.026 / 1.024 |

Over the twelve explicit shapes of each cell (every shape but `CALL`, `BEGIN` and `COMMIT`), B over A in server CPU a call (`stmt_ratios.out`):

| cell | rep 1: min / median / max | rep 2: min / median / max | rep 3: min / median / max | `CALL` B/A, reps 1 / 2 / 3 |
|---|---|---|---|---|
| C02m | 1.096 / 1.251 / 1.420 | 1.135 / 1.235 / 1.405 | 1.214 / 1.300 / 1.440 | 0.659 / 0.889 / 0.971 (rep 1 is the disturbed cell) |
| C04m | 0.962 / 0.988 / 1.052 | 0.985 / 1.095 / 1.391 | 0.977 / 1.036 / 1.108 | 0.581 / 0.647 / 0.610 |
| C02x | 1.015 / 1.035 / 1.066 | 1.017 / 1.032 / 1.043 | 1.007 / 1.016 / 1.034 | - (no template) |

- **C02m: every explicit statement is dearer in B, in every rep** (36 of 36 readings above 1.0; 1.10 to 1.44, median 1.26): the item read, the stock read, the stock update, the order-line insert, Delivery's reads, deletes and updates, and the stock-level join (493 µs to 700 µs in rep 1, 641 µs to 923 µs in rep 3), a walk of 200 order lines joined to stock, which runs no template and keeps no form. **A statement that touches no form's code or data pays 40 to 44 % more CPU in B.**
- **C04m: they are not** (12 of 36 readings below 1.0; median 1.03; the stock-level join 0.981, 0.985 and 0.995; rep 2 has a few higher readings, `ol deliv upd` 1.391 and `no first` 1.350, on the rep whose arm-A cell carries a stall). At C04m the `CALL` costs 0.58 to 0.65 of A's (210 µs to 122 µs in rep 1).
- **C02x: a little dearer, uniformly** (36 of 36 above 1.0; median 1.030).

This bears on the reading of section 5.6: the explicit statements' extra cost is not a fixed cost of B's code (it would show at C04m and in C02x alike; C02x shows 3 % and C04m 0 to 4 %), and it needs the forms to exist (arm C). It appears where 16 terminals on 8 cores run the 101 templates' calls and the explicit statements together, and not where one terminal does. **The `CALL`'s own gain shrinks with it**: a `CALL` is 0.58 to 0.65 of A's CPU at C04m and 0.889 and 0.971 at C02m (reps 2 and 3; 0.937 and 0.968 in E1). B's `CALL` costs 2.3 to 3.0 times at C02m what it costs at C04m (311 µs and 382 µs against 135 µs and 130 µs, reps 2 and 3), A's 1.7 to 1.9 times (350 µs and 394 µs against 208 µs and 213 µs); the cells differ in warehouses as well as terminals, so this is a comparison of two cells, not of one change.

### 5.2 Delivery: the rise lies outside its statements' server-side elapsed time

The driver's Delivery is a deferred transaction: a terminal queues it and a worker takes it in turn, and the response time it reports is queued to completed (`harness/oltpc/src/oltpc.rs` at `c52b168`, lines 1209 and 1275). CLA summed, for each rep of C02m, the mean server-side elapsed time of one Delivery's statements from `sys.statement_stats` (the shapes `SELECT no_key ... LIMIT 1`, `DELETE FROM oc_new_order`, the `oc_orders` read and update, `UPDATE oc_order_line`, `SELECT SUM(ol_amount)`, `UPDATE oc_customer`), per district delivered (a district's calls divided by the successful `UPDATE oc_order_line` calls), times the districts a Delivery delivers (10 less the districts skipped), plus the mean `BEGIN` and `COMMIT`; and read the driver's own queue depth (`delivery_queue_1s`, sampled once a second) through Little's law (queue wait = mean queue length over the arrival rate). Script and output: `archive/.../delivery_sum.py`, `delivery_sum.out`.

| run | Deliveries completed in the window | Deliveries queued a second | driver mean, queued to completed | driver p50 | statements' server-side elapsed, one Delivery | of it the `DELETE FROM oc_new_order` (elapsed a call; CPU a call) | `SUM` shape row | queue depth, mean (max) | Little's law: queue wait | the rest of the mean |
|---|---|---|---|---|---|---|---|---|---|---|
| C02m-A-r1 | 14,848 Deliveries | 247 a s | 14.2 ms | 8.5 ms | 5.74 ms (CPU 0.91 ms) | 4.96 ms (420 µs; 10.0 µs) | absent | 1.0 (17) | 4.1 ms (29% of the mean) | 10.1 ms |
| C02m-B-r1 | 20,421 Deliveries | 340 a s | 146.1 ms | 130.2 ms | 8.72 ms (CPU 1.32 ms) | 7.55 ms (617 µs; 12.5 µs) | present | 47.5 (174) | 139.4 ms (95% of the mean) | 6.7 ms |
| C02m-A-r2 | 20,344 Deliveries | 339 a s | 13.1 ms | 8.7 ms | 5.87 ms (CPU 0.93 ms) | 5.07 ms (428 µs; 10.3 µs) | absent | 1.9 (12) | 5.5 ms (42% of the mean) | 7.6 ms |
| C02m-B-r2 | 22,063 Deliveries | 368 a s | 103.5 ms | 83.0 ms | 8.60 ms (CPU 1.19 ms) | 7.58 ms (618 µs; 12.6 µs) | absent | 32.3 (99) | 87.6 ms (85% of the mean) | 15.9 ms |
| C02m-A-r3 | 18,412 Deliveries | 307 a s | 13.3 ms | 8.9 ms | 6.46 ms (CPU 1.26 ms) | 5.36 ms (454 µs; 11.9 µs) | present | 1.4 (11) | 4.6 ms (34% of the mean) | 8.7 ms |
| C02m-B-r3 | 18,532 Deliveries | 309 a s | 94.1 ms | 74.6 ms | 10.22 ms (CPU 1.66 ms) | 8.76 ms (718 µs; 15.3 µs) | present | 26.3 (86) | 85.0 ms (90% of the mean) | 9.1 ms |

- **The statements' server-side elapsed grows by 2.7 ms and 3.8 ms a Delivery** (reps 2 and 3: A 5.87 and 6.46 ms, B 8.60 and 10.22 ms) **while the driver's mean grows by 90 ms and 81 ms** (13.1 and 13.3 ms, 103.5 and 94.1 ms). So 3 to 5 % of the rise is in the statements' server-side elapsed time and 95 to 97 % lies outside it. The statements are 45 to 49 % of A's mean Delivery latency and 8 to 11 % of B's.
- **What the statements' elapsed time holds is a wait, not CPU.** The CPU part of the sum is 0.93 and 1.26 ms (A), 1.19 and 1.66 ms (B); 83 to 88 % of the elapsed time is one statement, the `DELETE FROM oc_new_order`, which costs 10 to 15 µs of CPU a call and 428 to 718 µs of elapsed (A 428 and 454 µs, B 618 and 718 µs, 1.19 to 1.26 calls a district delivered: a delete that finds 0 rows is the driver's `delivery_lost_race`, 2.0 a Delivery in A and 2.5 in B at rep 2, and reads as a delete that waited behind another worker's undecided delete of the same order). The explicit Delivery runs its ten districts in one transaction (`oltpc.rs`, `delivery`), so a worker's wait is another worker's remaining transaction.
- **The driver's own queue is the large part.** The queue of deferred Deliveries has a mean depth of 1.9 and 1.4 in A (maximum 12 and 11) and 32.3 and 26.3 in B (maximum 99 and 86), by Little's law 5.5 and 4.6 ms of A's mean (34 to 42 %) and 87.6 and 85.0 ms of B's (85 to 90 %), at 339 and 307 (A) and 368 and 309 (B) Deliveries queued a second. The statements' server-side time alone puts the pool of four workers (`delivery_workers 4`) at 0.50 and 0.50 busy in A and 0.79 and 0.79 in B (arrival times the statements' elapsed over four workers, **client round trips not counted**); a queue of four servers is sharply non-linear above about 0.8. **That is the reading CLA can support from these counters; it is an estimate** (the queue is sampled once a second, Little's law is applied to a mean of 60 samples, and B's "rest of the mean" is 6.7, 15.9 and 9.1 ms in reps 1 to 3 where the statements alone are 8.7, 8.6 and 10.2 ms, so the split carries an error of several ms).
- `sys.wait_stats`' `app.lock_wait` for the whole transaction mix moves little: **1,564.3 µs a transaction in A and 1,610.1 µs in B (+2.9 %)** for rep 3. (The rig's `agg.out` prints 3,128.6 and 3,220.2 µs: its wait section adds the instance's merged row (core `NULL`, equal to the sum of cores 0 to 7) to the eight per-core rows, so every wait count and total in `agg.out`'s last section is twice the true figure; the ASH shares are not affected. This file's wait figures are `waits_by_core.out`'s, cores 0 to 7 only.)
- **Where the rest goes is unverified**: the client's round trips (about 75 statements a Delivery, each one), the retries inside the driver's transaction wrapper, and a queue before a statement's clock starts are not read by any counter in this run; a check would be a per-Delivery client-side trace, which this driver does not write.
- **What this means for the verdict:** Delivery's p50 and p99 rise is real as the driver measures it, and by the bar it is a regression; it is the end of a chain (longer statements and longer lock holds, then the four workers' queue) and not a cost that a Delivery's own statements add.

### 5.3 E2 - the server's hardware counters

E2 counts, with `perf stat` and no sampling, six `cpu_core` events over the server process for 50 s inside each measured window (Stamp), in E1's cell (C02m; arms A, B and C; 2 reps). A transaction's share is the counter over the cell's transactions a second times the 50.001 s counted, the second taken from the driver's commits over its 60 s window (`e2-agg.py`: the 50 s are a part of the 60 s, so a share is an estimate with the window's own drift in it). All six events were counted for the whole 50 s (no multiplexing line in any `perfstat.txt`). Raw: `E2-*/perfstat.txt`, `e2-agg.out`.

| rep | arm | NOPM | server CPU a transaction | Delivery p50 | instructions a transaction | cycles a transaction | instructions a cycle | LLC misses a transaction | L2 load misses a transaction | L3 load misses a transaction | dTLB load misses a transaction | events counted of the 50 s, least of the six |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 229,379 NOPM | 501 µs | 9.8 ms | 3,230,657 instr | 2,689,469 cycles | 1.201 | 4,684 misses | 4,202 misses | 405 misses | 1,185.6 misses | 100.0 % |
| 1 | B | 233,271 NOPM | 536 µs | 601.1 ms | 2,401,017 instr | 2,876,084 cycles | 0.835 | 4,434 misses | 4,528 misses | 439 misses | 1,225.8 misses | 100.0 % |
| 1 | C | 232,160 NOPM | 497 µs | 9.5 ms | 3,210,106 instr | 2,670,405 cycles | 1.202 | 4,375 misses | 4,084 misses | 362 misses | 862.6 misses | 100.0 % |
| 2 | A | 198,139 NOPM | 591 µs | 10.9 ms | 3,267,675 instr | 3,166,011 cycles | 1.032 | 4,651 misses | 4,528 misses | 394 misses | 1,239.4 misses | 100.0 % |
| 2 | B | 207,137 NOPM | 611 µs | 231.1 ms | 2,421,602 instr | 3,289,481 cycles | 0.736 | 4,496 misses | 4,715 misses | 435 misses | 1,186.0 misses | 100.0 % |
| 2 | C | 203,182 NOPM | 572 µs | 9.9 ms | 3,240,584 instr | 3,068,207 cycles | 1.056 | 4,418 misses | 4,376 misses | 351 misses | 849.5 misses | 100.0 % |

B over A and C over A, by rep (derived from the table above):

| rep | arm / A | instructions a transaction | cycles a transaction | instructions a cycle | LLC misses a transaction | L2 load misses a transaction | L3 load misses a transaction | dTLB load misses a transaction |
|---|---|---|---|---|---|---|---|---|
| 1 | B/A | 0.743 | 1.069 | 0.695 | 0.947 | 1.078 | 1.084 | 1.034 |
| 1 | C/A | 0.994 | 0.993 | 1.001 | 0.934 | 0.972 | 0.895 | 0.728 |
| 2 | B/A | 0.741 | 1.039 | 0.713 | 0.967 | 1.041 | 1.106 | 0.957 |
| 2 | C/A | 0.992 | 0.969 | 1.023 | 0.950 | 0.967 | 0.892 | 0.685 |

- **B executes 0.743 and 0.741 of A's instructions a transaction and spends 1.069 and 1.039 of its cycles**: 3,230,657 to 2,401,017 instructions and 2,689,469 to 2,876,084 cycles in rep 1; 3,267,675 to 2,421,602 and 3,166,011 to 3,289,481 in rep 2. Instructions a cycle fall from 1.201 to 0.835 (rep 1) and from 1.032 to 0.736 (rep 2), to 0.695 and 0.713 of A's. **Arm C, with the forms off, is A's**: 0.994 and 0.992 of A's instructions, 0.993 and 0.969 of its cycles, 1.202 and 1.056 instructions a cycle. The instructions B does not execute are the compile's (S0's counter put a call's compile-like parts at 26.1 % of its server time; here the whole transaction loses 25.7 % and 25.9 % of its instructions).
- **The caches do not show a footprint cost.** LLC misses a transaction are 0.947 and 0.967 of A's (fewer); L2 load misses 1.078 and 1.041 (4,202 to 4,528 and 4,528 to 4,715 a transaction: +326 and +187); L3 load misses 1.084 and 1.106 (405 to 439 and 394 to 435: +34 and +41). A few hundred more loads a transaction miss L2 against 3.2 M instructions, and the cycles B adds are 186,615 a transaction in rep 1 and 123,470 in rep 2: a few hundred L2 misses a transaction, at tens of nanoseconds each, are a fraction of them at best (an estimate of each miss's cost, not measured here).
- **dTLB load misses a transaction**: B/A 1.034 and 0.957, but C/A 0.728 and 0.685, so B is about 1.42 and 1.40 of C (1,225.8 against 862.6 and 1,186.0 against 849.5). Arm C is below A by 27 to 31 % in this counter, which nothing in this file explains; **the dTLB figures are not read** beyond that B is not below C.
- **Delivery p50 in these cells**: A 9.8 and 10.9 ms, B 601.1 and 231.1 ms, C 9.5 and 9.9 ms: the regression is present in E2's cells, B's NOPM is 233,271 and 207,137 against A's 229,379 and 198,139 and C's 232,160 and 203,182 (B above A by 1.7 % and 4.5 %, inside the 10 to 19 % arm spreads of the A/B and not read as a result).
- **ASH is on in rep 2** (as in E1, `run-e1.py`), which is why rep 2's cycles a transaction are higher in all three arms (A 2.69 M to 3.17 M, C 2.67 M to 3.07 M): section 5.5. A rep is read against its own A.

### 5.4 E3 - cycles by symbol

E3 samples the server's cycles with `perf record -e cpu_core/cycles/ -F 1999` for 40 s inside each measured window (flat profile, no call graph), one cell an arm (A, B, C in that order), C02m, ASH on in all three. Cells: NOPM 199,364 (A), 207,052 (B) and 199,691 (C); server CPU a transaction 587, 608 and 588 µs; Delivery p50 10.7, 197.2 and 12.5 ms, p99 149.7, 519.6 and 75.8 ms; samples 384,255, 410,204 and 385,442. A share is a symbol's part of the server process's sampled cycles (`perf report`, the top 400 symbols kept in `E3-*/perf-symbols.txt`, perf's empty last column (a run of blanks and a dash) cut from each line in the archive copy; `perf.data` of about 19 MB each stays on the host).

| symbol | A (opening) | B (closing) | C (forms off) |
|---|---|---|---|
| `pthread_mutex_trylock` | 23.62 % | 31.42 % | 24.45 % |
| `kds::Latch::LockReportingWait` | 11.44 % | 15.29 % | 11.63 % |
| `pthread_mutex_unlock` (`__GI___pthread_mutex_unlock_usercnt`) | 5.04 % | 5.88 % | 5.05 % |
| `pthread_mutex_trylock@plt` | 0.43 % | 0.55 % | 0.43 % |
| `pthread_mutex_unlock@plt` | 0.04 % | 0.04 % | 0.04 % |
| unresolved address `0x0000000000000a8c` | 1.98 % | 2.41 % | 2.08 % |
| `HoleWalk::ExprOf` (the compile's walk of an expression) | 1.86 % | 0.02 % | 1.67 % |
| `std::_Sp_counted_base::_M_add_ref_copy` | 1.55 % | 0.18 % | 1.45 % |
| `malloc` | 1.52 % | 0.90 % | 1.51 % |
| `tolower` | 1.07 % | 0.47 % | 1.00 % |
| `kds::exec::PatchFormSites` (a form's own) | below the top 400 symbols | 0.44 % | below the top 400 symbols |
| `Evaluator::Eval(TypedSetExpr)` (a form's own) | 0.35 % | 0.99 % | 0.37 % |
| `DevicePageStore::HitLocked` | 0.69 % | 0.68 % | 0.71 % |
| **the five latch symbols above** | **40.6 %** | **53.2 %** | **41.6 %** |

- **The latch symbols are the largest and the one that grows.** `pthread_mutex_trylock` is 23.62 % of the server's sampled cycles in A, 24.45 % in C and **31.42 % in B**; `kds::Latch::LockReportingWait` 11.44 %, 11.63 % and **15.29 %**; `pthread_mutex_unlock` 5.04 %, 5.05 % and 5.88 %; the five latch symbols sum to **40.6 % (A), 41.6 % (C) and 53.2 % (B)**. Source (`include/kds/base/latch.hpp` at `ee0737a68`, lines 36 to 50 and 86 to 102): a contended acquisition of a frame-table, window or lock-partition latch retries `try_lock` with a pause hint until `latch_spin_us`, then falls to `std::mutex::lock`; the rig's configuration sets `latch_spin_us = 20` (`base/W1/kds.conf`, line 21; the archive's `KDS-v3.6.22-AA` parameters), which is also the engine's default since 2026-12-06 (`include/kds/server/expeditor.hpp:434`; a `Latch`'s own `0` is the bound before its owner sets it). The retry loop is `pthread_mutex_trylock` called from `LockReportingWait`.
- **The compile's symbols leave B as expected and the forms' own appear.** `HoleWalk::ExprOf` 1.86 % in A and 0.02 % in B; `_M_add_ref_copy` 1.55 % and 0.18 %; `malloc` 1.52 % and 0.90 %; `tolower` 1.07 % and 0.47 %; `PatchFormSites` 0.44 % and `Evaluator::Eval(TypedSetExpr)` 0.99 % in B. Arm C's profile is close to A's in every row above (the compile symbols stay in C).
- **Estimate** (basis: E3's shares applied to E2 rep 1's cycles a transaction, two different cells of the same shape, confidence low): the latch symbols are about 1.09 M cycles a transaction in A (0.406 of 2.69 M) and 1.53 M in B (0.532 of 2.88 M), +0.44 M; the rest of the profile falls from about 1.60 M to 1.35 M.
- **What E3 does not say**: which caller spins. No call graph was recorded (E4 would have), so a share of `LockReportingWait` is not attributed to a latch kind by E3; the kind is read from the counters of section 5.5. The unresolved address `0x0000000000000a8c` is 1.98 %, 2.41 % and 2.08 %.

### 5.5 Latch contention a transaction

The instance's contention counters (`sys.meta`, `contention_*`, read at the window's start and end by the collector) give the wait per latch kind, a transaction, for every cell already measured; no new measurement. Script and output: `contention.py`, `contention.out`, `contention-c02x.out` (rows for C02x reps 1 and 2, which `contention.out`'s default list leaves out). `contention.py` reads each run's full `collect.json`, which stays on the host. Wait a transaction = the counter's delta over the 60 s window over the driver's commits. The OS split is `cpu.stat` of the server's scope at the window's start and end. ASH is the sampler at 100 ms (`bench/README.md`: the last run of a repeated cell collects its waits).

| cell | ASH (100 ms) | commits in the window | frame-table waits a transaction | frame-table wait a transaction | page-latch spin turns a transaction | lock-partition wait a transaction | window-latch wait a transaction | user CPU a transaction | system CPU a transaction | anonymous memory at the window's start |
|---|---|---|---|---|---|---|---|---|---|---|
| C02m-A-r2 | off | 505,061 commits | 132.9 waits | 104.7 µs | 44.0 turns | 0.145 µs | 12.3 µs | 438 µs | 53 µs | 779 MiB |
| C02m-B-r2 | off | 549,320 commits | 171.5 waits | 169.8 µs | 63.4 turns | 0.182 µs | 14.2 µs | 440 µs | 51 µs | 942 MiB |
| C02m-A-r3 | on | 456,788 commits | 173.1 waits | 162.5 µs | 48.8 turns | 0.141 µs | 11.0 µs | 505 µs | 53 µs | 739 MiB |
| C02m-B-r3 | on | 461,254 commits | 216.2 waits | 256.2 µs | 75.5 turns | 0.139 µs | 13.4 µs | 544 µs | 53 µs | 875 MiB |
| E1-C02m-A-r1 | off | 508,018 commits | 139.4 waits | 114.3 µs | 45.5 turns | 0.132 µs | 11.7 µs | 439 µs | 53 µs | 787 MiB |
| E1-C02m-B-r1 | off | 530,970 commits | 181.2 waits | 191.4 µs | 65.7 turns | 0.165 µs | 12.7 µs | 464 µs | 51 µs | 929 MiB |
| E1-C02m-C-r1 | off | 519,928 commits | 139.7 waits | 115.1 µs | 43.9 turns | 0.139 µs | 10.8 µs | 436 µs | 53 µs | 776 MiB |
| E1-C02m-A-r2 | on | 455,754 commits | 163.5 waits | 173.7 µs | 48.3 turns | 0.123 µs | 10.8 µs | 511 µs | 54 µs | 731 MiB |
| E1-C02m-B-r2 | on | 459,798 commits | 199.4 waits | 264.0 µs | 73.4 turns | 0.147 µs | 14.0 µs | 549 µs | 53 µs | 880 MiB |
| E1-C02m-C-r2 | on | 456,363 commits | 164.5 waits | 178.1 µs | 49.5 turns | 0.142 µs | 10.0 µs | 513 µs | 53 µs | 701 MiB |
| E2-C02m-A-r1 | off | 509,940 commits | 139.1 waits | 113.9 µs | 43.2 turns | 0.134 µs | 11.1 µs | 439 µs | 63 µs | 782 MiB |
| E2-C02m-B-r1 | off | 518,384 commits | 184.3 waits | 198.9 µs | 67.8 turns | 0.165 µs | 14.0 µs | 474 µs | 62 µs | 939 MiB |
| E2-C02m-C-r1 | off | 516,185 commits | 138.0 waits | 112.9 µs | 44.2 turns | 0.164 µs | 11.6 µs | 434 µs | 63 µs | 765 MiB |
| E2-C02m-A-r2 | on | 441,378 commits | 162.2 waits | 186.4 µs | 50.0 turns | 0.119 µs | 12.0 µs | 527 µs | 64 µs | 715 MiB |
| E2-C02m-B-r2 | on | 460,949 commits | 201.4 waits | 261.1 µs | 72.3 turns | 0.150 µs | 13.3 µs | 548 µs | 64 µs | 893 MiB |
| E2-C02m-C-r2 | on | 452,302 commits | 159.4 waits | 176.1 µs | 50.0 turns | 0.120 µs | 10.1 µs | 508 µs | 65 µs | 716 MiB |
| E3-C02m-A-r1 | on | 443,615 commits | 162.9 waits | 186.3 µs | 49.9 turns | 0.125 µs | 10.8 µs | 529 µs | 58 µs | 729 MiB |
| E3-C02m-B-r1 | on | 460,348 commits | 202.1 waits | 261.7 µs | 74.1 turns | 0.154 µs | 14.0 µs | 551 µs | 58 µs | 874 MiB |
| E3-C02m-C-r1 | on | 444,281 commits | 164.5 waits | 191.5 µs | 51.1 turns | 0.123 µs | 11.2 µs | 529 µs | 59 µs | 696 MiB |
| C02x-A-r1 | off | 399,304 commits | 54.8 waits | 22.5 µs | 15.1 turns | 0.088 µs | 5.8 µs | 253 µs | 98 µs | 632 MiB |
| C02x-B-r1 | off | 391,128 commits | 53.8 waits | 23.6 µs | 16.8 turns | 0.083 µs | 6.4 µs | 259 µs | 99 µs | 629 MiB |
| C02x-A-r2 | off | 400,169 commits | 53.5 waits | 21.8 µs | 15.4 turns | 0.087 µs | 5.8 µs | 251 µs | 98 µs | 636 MiB |
| C02x-B-r2 | off | 389,886 commits | 54.2 waits | 24.1 µs | 16.1 turns | 0.084 µs | 5.4 µs | 258 µs | 99 µs | 645 MiB |
| C02x-A-r3 | on | 381,883 commits | 73.0 waits | 38.4 µs | 17.9 turns | 0.080 µs | 5.3 µs | 276 µs | 99 µs | 628 MiB |
| C02x-B-r3 | on | 375,043 commits | 73.1 waits | 40.1 µs | 17.9 turns | 0.076 µs | 5.2 µs | 281 µs | 99 µs | 621 MiB |
| C04m-A-r3 | on | 162,762 commits | 8.9 waits | 3.4 µs | 0.1 turns | 0.005 µs | 3.9 µs | 285 µs | 68 µs | 766 MiB |
| C04m-B-r3 | on | 208,588 commits | 10.0 waits | 3.6 µs | 0.2 turns | 0.007 µs | 5.6 µs | 213 µs | 61 µs | 852 MiB |

By group, C02m (frame-table wait, frame-table waits, spin turns, and the anonymous memory the server holds at the window's start):

| C02m group | ASH | A: frame-table wait a transaction | B | C | B minus A | B / A | A: frame-table waits a transaction | B | A: page-latch spin turns a transaction | B | A: anonymous memory at the window's start | B | C | B minus A |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| A/B rep 2 | off | 104.7 µs | 169.8 µs | - | +65.1 µs | 1.62 | 132.9 waits | 171.5 waits | 44.0 turns | 63.4 turns | 779 MiB | 942 MiB | - | +163 MiB |
| A/B rep 3 | on | 162.5 µs | 256.2 µs | - | +93.7 µs | 1.58 | 173.1 waits | 216.2 waits | 48.8 turns | 75.5 turns | 739 MiB | 875 MiB | - | +136 MiB |
| E1 rep 1 | off | 114.3 µs | 191.4 µs | 115.1 µs | +77.1 µs | 1.67 | 139.4 waits | 181.2 waits | 45.5 turns | 65.7 turns | 787 MiB | 929 MiB | 776 MiB | +142 MiB |
| E1 rep 2 | on | 173.7 µs | 264.0 µs | 178.1 µs | +90.2 µs | 1.52 | 163.5 waits | 199.4 waits | 48.3 turns | 73.4 turns | 731 MiB | 880 MiB | 701 MiB | +149 MiB |
| E2 rep 1 | off | 113.9 µs | 198.9 µs | 112.9 µs | +85.1 µs | 1.75 | 139.1 waits | 184.3 waits | 43.2 turns | 67.8 turns | 782 MiB | 939 MiB | 765 MiB | +157 MiB |
| E2 rep 2 | on | 186.4 µs | 261.1 µs | 176.1 µs | +74.6 µs | 1.40 | 162.2 waits | 201.4 waits | 50.0 turns | 72.3 turns | 715 MiB | 893 MiB | 716 MiB | +178 MiB |
| E3 | on | 186.3 µs | 261.7 µs | 191.5 µs | +75.4 µs | 1.40 | 162.9 waits | 202.1 waits | 49.9 turns | 74.1 turns | 729 MiB | 874 MiB | 696 MiB | +145 MiB |

- **The frame-table latch is the one that waits more, in every group.** Frame-table wait a transaction is 104.7 to 186.4 µs in A, 112.9 to 191.5 µs in C and 169.8 to 264.0 µs in B over the seven C02m groups, **B above A by 65 to 94 µs in each** (B/A 1.40 to 1.75 by group); frame-table waits a transaction 133 to 173 in A, 138 to 164 in C and 172 to 216 in B; page-latch spin turns a transaction 43 to 50 (A), 44 to 51 (C), 63 to 76 (B). The window latch and the lock-partition latch move by 1 to 3 µs and 0.04 µs a transaction at most, and the WAL stream's by 0.1 µs: not them. Arm C's frame-table wait equals A's in every group.
- **Where nothing contends the wait is small and equal.** C04m: 3.4 µs a transaction (A) and 3.6 µs (B), 8.9 and 10.0 waits, on rep 3; reps 1 and 2 read 2.5 and 2.0 µs (A) and 2.5 and 2.7 µs (B) (`contention-c04m.out`). C02x: 22.5 and 23.6 µs, 21.8 and 24.1 µs, 38.4 and 40.1 µs (A and B, reps 1, 2 and 3; B above A by 1.1, 2.3 and 1.6 µs in the three pairs, the same sign in all three, 54 to 73 waits a transaction in both arms). **That is a lead on H7's paired 2 % at C02x, not a cause**: +2.2 % of about 250 µs of CPU a transaction is about 5 µs, and the frame-table wait's rise is 1.1 to 2.3 µs, a fifth to a half of it; the cause stays unverified (section 5.6).
- **The rise is user time.** System CPU a transaction is equal across arms (51 to 54 µs at C02m in the A/B and E1, 58 to 59 µs in E3 and 62 to 65 µs in E2, where `perf` runs); user CPU is what rises.
- **The forms' memory is real and small to the caches.** B's server holds 136 to 178 MiB more anonymous memory than A's at the window's start (the seven groups: +163, +136, +142, +149, +157, +178, +145 MiB), arm C's is -33 to +1 MiB from A's: 17 to 22 MiB a core over eight cores, in line with the census's estimate of about 20 MiB a core (`exec::kFormBytesACore`; the work order's census, an estimate; no view prints a core's forms, KG-483). E2 finds no extra misses for it.
- **The schema word does not move inside any measured window.** The three words (`contention_word_moves_root`, `_schema`, `_resolve`) read equal at the window's start and end in every cell above, except `root` at C02x (2 to 3 in all six cells, which register no template; its meaning is not read here). A reads 101 on the schema word and B and C 202 at both ends. The forms were not emptied during a window.
- **ASH sampling raises the frame-table wait, in both arms.** Cells with ASH on (A/B rep 3, E1 rep 2, E2 rep 2, E3) read 162.5 to 186.4 µs in A and 256.2 to 264.0 µs in B; cells with it off read 104.7 to 114.3 µs in A and 169.8 to 198.9 µs in B; the same split shows at C02x (22 to 24 µs off, 38 to 40 µs on) and in server CPU a transaction (A 491 to 557 µs at C02m, reps 2 and 3). ASH is on in a whole rep or cell, so the split is a rep's, but E3's rep 1 with ASH reads like the other ASH cells and E1's rep 1 without it like the others, so it is the sampler and not a rep's position; the sampler's mechanism is **unverified**. B's rise over A is the same in the two states, and every ratio in this file is read inside a rep.

### 5.6 What the numbers say, and what they do not

- **`[refuted]` as the main cause: the forms' cache footprint.** E2's counters show no rise in LLC misses a transaction (0.947 and 0.967) and at most +8 % L2 and +11 % L3 load misses (a few hundred loads a transaction), while instructions fall 26 % and cycles rise 4 to 7 %. The earlier reading of this file (a hypothesis that the forms' memory evicts the hot data of the statements beside them) is withdrawn on that.
- **`[measured]` by E3 and the counters: at C02m the latch symbols' share of the cycles rises, and the kind whose wait rises is the buffer pool's frame-table latch.** The frame table's parks are 0.002 to 0.019 a transaction in every arm (`contention.out`), so nearly every such wait ends inside the spin's 20 µs; the page latch's spin turns, a separate word-spin and no pthread mutex, rise too (43 to 50 a transaction in A, 63 to 76 in B) and are not set aside by this reading. In A the latch symbols already take 40.6 % of the server's cycles at this cell. The forms take the compile's instructions out of a call (26 % of a transaction's instructions), the cores reach the frame-table latch sooner, and the time saved is spent waiting on it (+65 to +94 µs a transaction): every statement that fetches a page pays it, which is the 19 to 47 % more CPU a call (E1; 10 to 44 % in the A/B) that the statements outside a `CALL` show, the stock-level join included. At C04m (one terminal, 3.4 µs of frame-table wait a transaction) nothing contends and the gain shows whole. The path from the counters to a statement's CPU a call is an inference: the statement matrix and the counters are separate readings.
- **The wait does not account for all of the added cycles.** Rep 1 of E2: B's 2,401,017 instructions at A's 1.201 instructions a cycle would take 1,999,000 cycles, and B spends 2,876,084: 877,000 more, which is 162 µs a transaction at 5.4 GHz (the P cores' maximum, an assumption: the clocks were not read), against a frame-table wait that rises 85.1 µs (113.9 to 198.9). Rep 2: 942,000 cycles (175 µs) against +74.6 µs. The frame-table wait is **about half** of it at best (if every microsecond of it was spent on a CPU, and a parked wait is not); the rest is unattributed.
- **Unverified.** (1) Which call sites spin: no call graph (E4, a `perf record --call-graph` cell, was prepared and not run). (2) Whether `latch_spin_us = 0` or another bound changes the reading (a rerun of C02m with the setting changed, on both arms). (3) Why Delivery's p50 rises 9 to 61 times (A/B rep 2, 8.7 to 83.0 ms: 9.5; E1 8.4 and 9.1 to 254.0 and 80.9 ms: 30 and 8.9; E2 9.8 and 10.9 to 601.1 and 231.1 ms: 61 and 21; E3 10.7 to 197.2 ms: 18) when the summed wait a transaction rises by under 100 µs: section 5.2's arithmetic stands (the statements' server-side elapsed time grows by 2.7 and 3.8 ms a Delivery while the driver's mean grows by 90 and 81 ms; the queue of deferred Deliveries is 85 to 90 % of B's mean by Little's law) and the link between the two is not read: a Delivery's ten districts run in one transaction on four workers, and a longer hold on a row lock lengthens the next worker's wait, which a per-Delivery trace would show. (4) H7's paired 2 % at C02x: the frame-table wait is 1.1 to 2.3 µs higher in B in the three pairs, a lead.
- **What it means for the milestone.** The regression at C02m is the kept forms', isolated by E1, and its mechanism reaches the frame table's latch (a spin whose bound is `latch_spin_us`, 20 µs in the perf archive's configuration). The remedy is in the buffer pool's frame table (`docs/spec/eviction.md`, `docs/spec/page.md` §8), another subsystem, and not in the forms: not built, not measured.

## 6. Waits (last run)

Per `bench/README.md` ("The last run of a repeated cell collects its waits"): the A/B's waits are those of **rep 3** of each cell and arm, E1's those of **rep 2**, each over the 60 s measured window; both arms and all three E1 arms ran `ash_interval_ms = 100` (10 Hz). `sys.wait_stats` is the delta between the collector's reads at the window's start and end (cores 0 to 7; the merged row left out, see section 5.2); **the ASH shares are over every row `sys.ash` held when it was read at the window's end, which is the 30 s ramp-up (about one third of the rows) and the window**: the raw read has no time column, so a window-only share cannot be cut. Raw: `waits_by_core.out`, `ash.json`, `collect-waits.json` in each run's archive directory; `ash_dropped` and `ash_busy` are 0 in all nine runs. `late` was not read, and `sys.wait_histogram` and `sys.lock_waits` were not read in this file.

ASH samples (rows of non-idle tasks, one row a task a sample):

| run (last run) | commits in the window | ASH rows in the window (`ash_recorded` delta) | rows read at the window's end (ramp-up and window) | shares by event |
|---|---|---|---|---|
| C02m-A-r3 | 456,788 commits | 9,999 rows | 14,993 rows | app.lock_wait 10688 (71.3%); commit.wal_flush 2268 (15.1%); cpu.on_cpu 2007 (13.4%); sysio.checkpoint 20 (0.1%); io.page_read 10 (0.1%) |
| C02m-B-r3 | 461,254 commits | 10,567 rows | 15,789 rows | app.lock_wait 11203 (71.0%); cpu.on_cpu 2333 (14.8%); commit.wal_flush 2227 (14.1%); sysio.checkpoint 20 (0.1%); io.page_read 6 (0.0%) |
| C04m-A-r3 | 162,762 commits | 604 rows | 883 rows | commit.wal_flush 527 (59.7%); cpu.on_cpu 289 (32.7%); sysio.checkpoint 38 (4.3%); app.lock_wait 16 (1.8%); io.page_read 13 (1.5%) |
| C04m-B-r3 | 208,588 commits | 652 rows | 936 rows | commit.wal_flush 457 (48.8%); cpu.on_cpu 383 (40.9%); sysio.checkpoint 46 (4.9%); app.lock_wait 35 (3.7%); io.page_read 15 (1.6%) |
| C02x-A-r3 | 381,883 commits | 8,624 rows | 12,913 rows | app.lock_wait 11380 (88.1%); cpu.on_cpu 1399 (10.8%); commit.wal_flush 93 (0.7%); sysio.checkpoint 21 (0.2%); io.page_read 19 (0.1%); sysio.wal_write 1 (0.0%) |
| C02x-B-r3 | 375,043 commits | 8,657 rows | 12,947 rows | app.lock_wait 11455 (88.5%); cpu.on_cpu 1360 (10.5%); commit.wal_flush 88 (0.7%); io.page_read 25 (0.2%); sysio.checkpoint 19 (0.1%) |
| E1-C02m-A-r2 | 455,754 commits | 10,106 rows | 15,137 rows | app.lock_wait 10826 (71.5%); commit.wal_flush 2225 (14.7%); cpu.on_cpu 2046 (13.5%); sysio.checkpoint 25 (0.2%); io.page_read 15 (0.1%) |
| E1-C02m-B-r2 | 459,798 commits | 10,495 rows | 15,664 rows | app.lock_wait 10992 (70.2%); cpu.on_cpu 2384 (15.2%); commit.wal_flush 2259 (14.4%); sysio.checkpoint 23 (0.1%); io.page_read 7 (0.0%) |
| E1-C02m-C-r2 | 456,363 commits | 10,153 rows | 15,084 rows | app.lock_wait 10794 (71.6%); commit.wal_flush 2216 (14.7%); cpu.on_cpu 2034 (13.5%); sysio.checkpoint 33 (0.2%); io.page_read 7 (0.0%) |

Wait a transaction, by class (µs a commit of any type over the 60 s window, task time summed over every session, so a session's waits count whenever it waits; `idle.background` left out):

| run (last run) | CPU (`cpu.on_cpu`) | run queue (`sched.run_queue`) | row lock (`app.lock_wait`) | commit (`commit.wal_flush`, `commit.ceiling_wait`) | user I/O (`io.page_read`, `io.var_heap_read`) | system I/O (`sysio.checkpoint`, `sysio.wal_write`, `sysio.wal_roll`) |
|---|---|---|---|---|---|---|
| C02m-A-r3 | 495.2 µs a commit | 48.9 µs a commit | 1,564.3 µs a commit | 24.7 µs a commit | 0.1 µs a commit | 3.1 µs a commit |
| C02m-B-r3 | 537.9 µs a commit | 62.2 µs a commit | 1,610.1 µs a commit | 26.3 µs a commit | 0.1 µs a commit | 2.8 µs a commit |
| C04m-A-r3 | 257.5 µs a commit | 1.2 µs a commit | 7.6 µs a commit | 38.8 µs a commit | 67.9 µs a commit | 17.6 µs a commit |
| C04m-B-r3 | 189.3 µs a commit | 1.1 µs a commit | 11.6 µs a commit | 28.4 µs a commit | 57.4 µs a commit | 17.6 µs a commit |
| C02x-A-r3 | 236.4 µs a commit | 12.3 µs a commit | 1,986.8 µs a commit | 14.1 µs a commit | 0.5 µs a commit | 3.8 µs a commit |
| C02x-B-r3 | 240.9 µs a commit | 13.1 µs a commit | 2,024.4 µs a commit | 14.8 µs a commit | 0.3 µs a commit | 3.6 µs a commit |
| E1-C02m-A-r2 | 502.2 µs a commit | 50.3 µs a commit | 1,564.5 µs a commit | 24.7 µs a commit | 0.1 µs a commit | 3.1 µs a commit |
| E1-C02m-B-r2 | 543.8 µs a commit | 63.4 µs a commit | 1,610.1 µs a commit | 26.3 µs a commit | 0.1 µs a commit | 2.9 µs a commit |
| E1-C02m-C-r2 | 502.3 µs a commit | 51.6 µs a commit | 1,558.6 µs a commit | 24.6 µs a commit | 0.5 µs a commit | 3.2 µs a commit |

By core: at C02m the eight cores are alike (A: `cpu.on_cpu` 27.4 to 29.3 s a core and `app.lock_wait` 85.7 to 95.6 s; B: 27.9 to 32.5 s and 84.4 to 100.0 s); at C02x likewise (10.9 to 11.8 s of CPU and 86.0 to 102.0 s of lock wait a core in both arms). At C04m **one core carries the terminal** (core 7 in both arms: `cpu.on_cpu` 36.3 s in A and 32.0 s in B of a 60 s window, 60 % and 53 % busy, with `commit.wal_flush` 6.0 s and 5.6 s on that core), two other cores carry 1.9 to 3.5 s of CPU each (cores 1 and 6 in A, 2 and 5 in B; presumably the two Delivery workers), and **the page-read waits (9.7 s in A on core 4 and 10.1 s in B on core 6, 173,119 and 170,860 waits) sit on a core that runs 0.3 s of CPU**: which session that is, is unverified. C04m's data file (3.0 GB) is larger than the 1 GiB pool.

- **C02m is bound by the row lock, not by CPU.** `app.lock_wait` is 71.3 % (A) and 71.0 % (B) of ASH samples and 1,564 µs against 1,610 µs a commit, 3 times the CPU a commit (495 and 538 µs); the server is 4.1 to 4.6 cores busy of 8; the scheduler's run queue is 49 and 62 µs a commit. **B spends 8.6 % more CPU a commit and 27 % more run-queue wait, and 2.9 % more lock wait**, which E1 repeats on its own rep 2 (CPU 502 / 544 / 502 µs, run queue 50 / 63 / 52 µs, lock wait 1,565 / 1,610 / 1,559 µs for A, B, C). C's waits equal A's, so the extra CPU and run queue are the forms'.
- **C04m is bound by the one terminal's serial path**: `commit.wal_flush` 59.7 % of ASH samples in A and 48.8 % in B, `cpu.on_cpu` 32.7 % and 40.9 %; CPU a commit 258 µs to 189 µs, page reads 63 µs to 53 µs and the commit wait 39 µs to 28 µs a commit, lock wait 7.6 µs to 11.6 µs. With the log on tmpfs the commit wait is the reactor's group-commit cycle, not a sync. The terminal's core is 53 to 60 % busy and not saturated, so the CPU saving reaches throughput through the serial path (a closed loop of one), not through a saturated core.
- **C02x is bound by the row lock**: `app.lock_wait` 88.1 % and 88.5 % of ASH samples, 1,987 µs and 2,024 µs a commit, against 236 µs and 241 µs of CPU a commit: both rise by 1.9 %.
- **M21's premise, "a log on tmpfs leaves CPU and row locks as the limit, where the change can show", holds for row locks and not for CPU at C02.** `bench/README.md` says a change whose only effect is fewer CPU-microseconds shows in throughput only at a cell whose cores are saturated. **No cell here saturates the cores** (C02m 4.1 to 4.6 of 8, C04m 0.8 to 1.0, C02x 2.3 to 2.4), and C02 is lock-bound: a CPU-only change was not expected to show in C02's throughput, and it did not (C02m level; C02x -2 %). C04m is the cell where the saving is on the critical path.
- **What the sampler cannot show** (`docs/spec/sys-views.md` §6.7): `cpu.on_cpu` reads as RUNNABLE and a task on CPU is never sampled as such; `idle.client` (a session waiting for the client's next statement) is never sampled, so at C04m, where the terminal spends the rest of its cycle on the client, the shares leave that time out; the sampler is 10 Hz, so a wait under 100 ms is seen only in aggregate (the exact figures are `sys.wait_stats`); and ASH does not see a stall that is not a wait, such as a blocked call on a statement's stack.
- A wait a transaction is task time summed across sessions: it is not a latency. A latency is a sum over a transaction's own waits, the client's round trip and the queue before it; the server's counters do not see the last two.

## 7. Previous numbers for the same shape

**The baseline of this file is arm A, this engine's own opening commit.** An earlier file of these shapes exists, and the figures are named and not compared:

| source | what it holds | why it is not compared |
|---|---|---|
| `bench/v3.6.24/results-tmpl-aa-001-close-v3.6.24-10-g76921a8c9.md` (`v3.6.24-10-g76921a8c9`) | the archive's C02 in `templates mixed` under `DEV-TMPFS`: NOPM 201,409 to 208,775, server CPU a transaction 550 to 577 µs, both arms; C01 | a different window (30 s + 90 s against 30 s + 60 s), a different server configuration file (`KDS-0029` against `KDS-v3.6.22-AA`: `checkpoint_spread_percent` 90 against 50), a different version of the engine and archive HEAD (`01a29ad` against `c52b168`); no C04 cell |
| the perf archive at `c52b168` (`instructions/v3.6.0/tmpl-ab-001-s0-census-c-archive.md` §2.4) | C02 `templates mixed` at v3.6.22: NOPM 73,677 (median of three); v3.6.28 `only` mode 77,206; PostgreSQL's `PGS-0004` | the archive's method (120 s + 600 s windows, the NVMe as it stood, no tmpfs log), another mode for one of them; **the archive holds no KDS case for C04**, so C04m has no earlier figure |
| PostgreSQL (the floor) | none | not measured for this shape |

**C04m, C02x and E1's three arms have no earlier number of their own: this file is the baseline the next run of the same shape is read against.** For orientation only, arm A at C02m reads 227,045 and 205,584 NOPM on reps 2 and 3 and 491 and 557 µs a transaction, in the neighbourhood of the earlier file's C02 (about 205,000 NOPM, 550 to 577 µs).

## 8. Insight

1. **A kept form pays where its CPU saving is on the critical path and was never expected to pay anywhere else.** At C04m the `CALL` costs 0.58 to 0.65 of A's CPU (210 µs to 122 µs in rep 1), the transaction 0.777 of A's, and throughput rises 1.37-fold, more than the CPU a transaction alone gives (1.29); the commit wait (39 µs to 28 µs a commit) and page reads fall as well. S0's counters put a call's compile-like parts at 26.1 % of its server time and the materialize and the call's own parse and binds at another 17.7 % (not like for like: one core, `relaxed`, a spike's counters); the C04m `CALL` figure is the first measurement of what the forms and hand-ons (S2 to S4, with S1's head) take out together, 35 to 42 % of a `CALL`'s CPU at one terminal, of the order of S0's 44 % upper bound.
2. **The same forms cost more than they save where 16 terminals share a hot warehouse, and what they cost is waiting.** At C02m the `CALL` saving falls to 3 to 11 % of its CPU, while every read and write beside it costs 10 to 44 % more, so server CPU a transaction is level or higher (E1 +5 % and +7 %); throughput does not move because the cell is lock-bound. E2: B executes 26 % fewer instructions a transaction and spends 4 to 7 % more cycles, 0.70 of A's instructions a cycle. S0's estimate (`results-tmpl-ab-001-s0-premise-v3.6.28-5-g55f069866.md` §2 reading 4: "R4's A/B reads each kept form as level at C02", confidence medium) is **borne out for C02m's throughput and contradicted for p50 and p99**: three types' are above A's range in every rep.
3. **The row lock turns a longer statement into a longer queue for the type that holds locks longest.** Delivery runs ten districts in one transaction on 4 workers; 83 to 88 % of its statements' server elapsed time is one `DELETE` waiting for another worker's row. A 39 to 46 % dearer `UPDATE oc_order_line` and a `DELETE` whose elapsed time is 44 to 58 % longer lengthen each Delivery's statements by 2.7 to 3.8 ms, which moves the four-worker pool from about half busy to about 0.8 on server time alone, where the queue grows from a mean of 1.4 to 1.9 to a mean of 26 to 32 deferred Deliveries; the driver reports that as a Delivery p50 of 83.0 ms against 8.7 ms. The 95 % of Delivery's rise that the statements' elapsed time does not hold lies, by Little's law on the driver's own queue, mostly in that queue (85 to 90 % of B's mean).
4. **A saving in CPU can be spent in a queue that is not the saved resource.** The forms shorten the path to the buffer pool's frame-table latch; that latch, spun on by a bounded retry (`latch_spin_us = 20` in the rig), was already 40.6 % of A's sampled cycles at C02m, and the instructions saved are paid back in waiting on it (+65 to +94 µs a transaction, 1.40 to 1.75 times A's). The stock-level join runs no template and keeps no form, and its CPU a call is 1.40 to 1.44 of A's at C02m, 0.98 to 0.995 at C04m and 1.03 to 1.06 at C02x; with the forms off (arm C) it is 0.994 and 1.024. A cost that follows the forms' presence across statements, cells and load is a cost of a shared resource, and the frame table's latch is the one the counters name. The cache hypothesis this file held before E2 and E3 is refuted (section 5.6).
5. **Which open decision acquired its first data point.** TMPL-AB-001's Q6 ("a form the A/B cannot tell from level is kept") and R4 ("a built form the A/B reads slower is taken out") have their first reading: the forms together read faster at C04m, level on throughput and slower on three types' p50 and p99 at C02m, and a 2 % paired fall where no template is registered. M7's constant (32 MiB a core, no setting) has a first measured memory figure: B's server holds 136 to 178 MiB more anonymous memory than A's at C02m, 17 to 22 MiB a core, the census's estimate of 20 MiB a core borne out in size; that memory costs no cache misses (E2). Whether a smaller bound on the forms would remove the regression is **not** indicated by this data: the cost is paid at the frame table's latch, not for the forms' bytes.
6. **ASH at 100 ms is not free at C02m.** Frame-table wait a transaction is 163 to 186 µs in A with ASH on and 105 to 114 µs with it off (section 5.5), server CPU a transaction 557 against 491 µs (A, reps 3 and 2). The A/B reads both arms with ASH on in the same rep, so its ratios stand; the absolute figures of an ASH rep are read as ASH reps. The sampler's mechanism is not read. This bears on `bench/README.md`'s rule that the last rep of a cell collects ASH: its throughput is not a clean rep of the cell.
7. **Where the data supports no insight:** whether the C04m tail rises (StockLevel p99, Delivery p99) are the same effect as C02m's (they are small, and the stock-level join's CPU a call is level at C04m, where the frame-table wait is 3.4 and 3.6 µs); the cause of C02x's 2 % beyond the lead of 1 to 2 µs of frame-table wait; what C04m's page-read waits sit on; why Delivery's p50 grows 9 to 61 times on under 100 µs of summed wait.

## 9. Verdict and hypotheses

**The close's overhead A/B reads a gain at C04m and a regression at C02m and, paired, at C02x. By `bench/README.md`'s bar the change regresses, and the milestone's close stops on it** (the decision is recorded in the work order's stage log, not here). The regression at C02m is isolated to the kept forms by E1, and its mechanism is read as the contention of the buffer pool's frame-table latch (an inference from E2, E3 and the counters; no call graph was taken). A fix is the frame table's latch (`docs/spec/eviction.md`, `docs/spec/page.md` §8), not the forms: not built, not measured.

| item | reading |
|---|---|
| C04m | gain on throughput (NOPM B/A 1.313, 1.549, 1.284; B's reps all above A's range), on NewOrder p50 and Payment p50 (below A's range), and on server CPU a transaction (0.777); **carries a regression** by the letter: StockLevel p99 above A's range in 3 of 3 reps, Delivery p99 `median above` and p99.9 above in 3 of 3 |
| C02m | **regression** (mechanism: the frame-table latch, section 5.6): Delivery p50 and p99, OrderStatus p50 and p99, StockLevel p50 and p99 above A's range in 3 of 3 reps; throughput level (reps 2 and 3: 1.087, 1.010; rep 1's 1.372 not read); Payment p50 lower (`median below`) |
| C02x (H7) | **not met** on the paired reading (NOPM 0.979, 0.974, 0.982; CPU +2.2 %, +2.2 %, +1.5 %); inside A's spread unpaired (B's median inside, B's rep 3 below A's lowest); cause not isolated |
| E1 | the C02m regression is the kept forms' (stages S2 to S4): arm C returns to A on every explicit statement's CPU (0.97 to 1.03) and on Delivery p50 (9.9 / 9.3 ms) |
| E2 | B executes 0.741 to 0.743 of A's instructions a transaction and 1.039 to 1.069 of its cycles; C is 0.99 of A's; LLC misses a transaction 0.947 and 0.967, L2 load 1.078 and 1.041, L3 load 1.084 and 1.106: the cache footprint is `[refuted]` as the main cause |
| E3 | the latch symbols are 40.6 % (A), 41.6 % (C) and 53.2 % (B) of the server's sampled cycles; the compile's symbols leave B; the call sites that spin are unverified (no call graph) |
| Latch contention | frame-table wait a transaction 104.7 to 186.4 µs (A), 169.8 to 264.0 µs (B), B above A by 65 to 94 µs in all seven C02m groups; C04m 3.4 and 3.6 µs; C02x 38.4 and 40.1 µs (rep 3) |
| H1, H3, H2's cost side | **not read apart** (cut): the forms are read together, A holding none; what each kind yields stays S0's counter (`tmpl-ab-001-s0-premise`). The forms together are the C04m gain and the C02m regression |
| H2's `[quiet-wrong]` side, H6 | not this file's subject (a correctness reading; the suite is not this file's) |
| H4 | **not tested** (stage S4: the `FOR UPDATE` read was not built, M16) |
| H5 | **not tested** (stage S5: not built, M18) |
| H7 | **not met** (section 3) |
| H8, H9 | H9's head (S1) is inside the B/A and not read apart; H8 is S0's census |

## 10. What was cut, the budget, and what is not read

**Cut** (M21; each named):

- **The archive's own windows** (120 s ramp-up + 600 s measured): this run is 30 s + 60 s, 3 reps an arm. The arms' own spreads (C02m 10.4 % and 18.9 % on reps 2 and 3, C04m A 21.4 %) are the floor the short windows leave; a delta inside them is not read.
- **Each kept form's A/B apart (R4):** the forms are read together, A holding none of them, so H1, H2's cost side and H3 are not read apart.
- **H7 on three statement kinds apart:** one cell of client statements (C02x) holds the three, read by the server's own CPU a call.
- **Any reading on the NVMe's commit path:** `DEV-TMPFS` gives a free sync. `strict` and `relaxed` were not run.
- **E1, E2 and E3 are one cell each:** no C04m and no C02x with arm C or under `perf`; E1 and E2 are 2 reps (no spread), E3 one cell an arm; E3 is a flat profile (no call graph); E4, a call-graph cell, was prepared and **not run** (the counters already name the latch kind).
- **`perf` cells' own cost:** `perf stat` and `perf record` ran on the server in every arm alike, so the ratios are read inside a rep; their absolute figures are not compared with the A/B's.
- **PostgreSQL and Oracle:** not run for this shape.
- **`sys.lock_waits` and `sys.wait_histogram`:** not read (the raw `lock_waits` stays on the host).

**The raw `collect.json` (about 8 MB a run, 33 runs) and every `kds.log` (about 100 MB a run) stay on the host under `~/bench-runs/tmpl-ab-001-close/runs/`, outside the tree.** What the archive keeps of `collect.json` is `collect-waits.json` in each run's directory: the window, and the `sys.statement_stats`, `sys.wait_stats` and `ash` meta rows at the window's start and end, which is what `delivery_sum.py`, `waits_by_core.py` and the tables read. `stmt.py`, `agg.py` and `e1-agg.py` are the rig's originals and read the full `collect.json` of the host's `runs/`; their outputs (`stmt.out`, `agg.out`, `e1-agg.out`) are archived.

**Budget.** The close's own time, recomputed from the logs (`times.log`, `prep-times.log`, `suite-c1.time`):

| item | seconds | minutes | source |
|---|---|---|---|
| prep, under the build lock: release builds of A and B (48 s) and a Debug diagnostic build with two diagnostic test runs (44 s) | 92 s | 1.5 min | `prep-times.log`: got 09:49:07, release built 09:49:55, prep done 09:50:39 UTC |
| the A/B window, load included (two bases, 123 s) | 1,862 s | 31.0 min | `times.log`: got 10:42:24, run exit 11:13:26 UTC |
| the Debug suite: its build (24 s), the reclaim test (12 s) and the suite's cells (303 s) | 339 s | 5.7 min | `suite-c1.time`: got 11:13:34 UTC, done 11:19:13 UTC |
| E1: arm C's build (42 s; a first attempt of 2 s built B's source and was discarded) and its run (554 s) | 596 s | 9.9 min | `times.log`: 11:19:29 to 11:20:22, then 11:20:30 to 11:29:44 UTC |
| E2: the run | 556 s | 9.3 min | `times.log`: got 1796816303 (11:38:23 UTC), exit 1796816859 (11:47:39 UTC) |
| E3: the run | 277 s | 4.6 min | `times.log`: got 1796816972 (11:49:32 UTC), exit 1796817249 (11:54:09 UTC) |
| lock waits, 3,979 s counted at a tenth (`CLAUDE.md`: time held by another session's gate is outside the budget) | 398 s | 6.6 min | 886 s + 3,085 s + 5 s + 3 s |
| **counted for the close** | **4,120 s** | **68.7 min** | |

**Under M20's reading (the close's own 80 minutes) the close ran 68.7 minutes.** Under the stricter reading (every stage against one 80 minutes for the milestone, about 84.4 minutes used before the close, from the work order's S4 and S5 entries and not re-derived here) the milestone stands at **about 153.1 minutes**. The 44 s of diagnostic work is inside the prep's 92 s, not an item beside it. The gaps between the items (63 s among the first four, 514 s from E1's end to E2's request, 110 s from E2's end to E3's request: waiting for the next command and designing E2 and E3) are not counted; with them the close is 80.1 minutes, on M20's line. The session's reading of this archive, the time to write the suite's fix (M22) and this file are not in the logs and are not counted. The coordinator's own sum was 69.4 minutes (55.45 before E2 and E3, plus 13.9); this recomputation differs by 0.7 minute: it counts the 8 s of E2's and E3's lock waits at a tenth like the other lock waits (0.8 s, not 8 s) and takes the earlier items from the logs (54.8 minutes, not 55.45; the session's handoff gave about 55 minutes with a separate 0.75-minute diagnostic item, which the logs do not reproduce as a separate item).

## 11. How to re-run, and the archive

The driver is the perf archive's `oltpc`, not a script of `bench/docs/`. From `archive/tmpl-ab-001-close-v3.6.28-13-gee0737a68/`: `run.py load` (arm A's binary, `wal_dir` on `/dev/shm`) then `run.py run --reps 3 --rampup 30 --measure 60` (`measure.sh` runs both under the host's measure lock); E1 is `e1-build.sh` (arm C: the one-line edit, a fresh `cmake` configure, under the build lock), then `run-e1.py run --reps 2 --rampup 30 --measure 60 --cases C02m --prefix E1-` (`e1-measure.sh`); `agg.py`, `e1-agg.py` and `stmt.py` aggregate. They expect `~/bench-runs/tmpl-ab-001-close/` with `bin/kds_server_{A,B,C}` and `bin/oltpc`, and the archive's `configs/KDS-v3.6.22-AA.json` at `~/workspaces/db-perf-archive`. E2 is `e2-measure.sh` (`run-e1.py run --reps 2 --rampup 30 --measure 60 --cases C02m --prefix E2-` beside `e2-perf.sh`, counting six events over 50 s from 35 s after the driver's start; `e2-agg.py` aggregates); E3 is `e3-measure.sh` (`--reps 1 --prefix E3-` beside `e3-perf.sh`, `perf record -e cpu_core/cycles/ -F 1999` for 40 s from 40 s in); `contention.py` prints the counters (it needs each run's `collect.json`, which stays on the host). `tables.py` regenerates this file's cell, ratio and latency tables from `summary.json` and the run directories; `delivery_sum.py`, `waits_by_core.py` and `stmt_ratios.py` regenerate sections 5.1, 5.2 and 6 (`python3 -I delivery_sum.py . collect-waits.json` in the archive directory); `verify_src.py` is the source check of the Stamp.

Archive: `bench/v3.6.28/archive/tmpl-ab-001-close-v3.6.28-13-gee0737a68/`: `agg.out`, `e1-agg.out`, `e2-agg.out`, `e2-perf.out`, `e3-perf.out`, `run-e2.out`, `run-e3.out`, `contention.out`, `contention-c02x.out`, `summary.json`, `stmt.out`, `run.out`, `run-e1.out`, `load.out`, `times.log` (the lines of the A/B, E1, E2, E3 and E4's "not run"), `prep-times.log`, `suite-c1.time`, `progress.txt`, `bin.sha256`, the rig's scripts (E2's and E3's, and E4's `run-e4.py`, `e4-measure.sh` and `e4-perf.sh`, **never run**), this analysis's scripts and outputs, and per run (18 A/B runs, 6 E1 runs, 6 E2 runs and 3 E3 runs), with E2's `perfstat.txt` and E3's `perf-symbols.txt` (the top 400 symbols) and `perf-record.out` beside the files named next; `driver.json`, `checks.json`, `cpu.json`, `host.json`, `ash.json` (rep 3 and E1's rep 2), `collect-waits.json` and `marks/`. **`agg.out`'s last section (`## waits`) counts every wait twice** (section 5.2); the rest of `agg.out` is as the rig's `agg.py` wrote it.
