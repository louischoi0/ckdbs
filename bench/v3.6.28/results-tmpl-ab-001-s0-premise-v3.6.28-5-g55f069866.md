# TMPL-AB-001-S0's premise: what a templated call pays per part in the server, on GB's three bodies and the perf archive's templates

[measured] Measured 2026-12-09 12:59 (KST), on `wf-tmpl-ab-001` at
`55f069866` plus a spike's counters, one client on one core: **a ten-line
NewOrder call is 272.4 us in the server and a Payment 37.7 us; weighted by
`templates mixed`'s calls 26.1 % of a call is compile-like work repeated
at every execution** (the updates' compiles 8.6 %, the inserts' typing and
fold 8.1 %, the `RETURNING` front end 5.6 % and its read-back descent
1.1 %, a stored clause's resolve 1.4 %, the point read's compile 1.2 %).
Against the perf archive's call at C02 that is about 1 % of a call's
elapsed time. No throughput is read here and nothing is an A/B.

| | |
|---|---|
| Measured | 2026-12-09 12:59:10 to 12:59:54 (KST): ten arms, then the bytes arm. A first run of seven cells, 12:55:54 to 12:56:36 (KST), reads the same within 1 % on every part tabled here and is not archived; the run before it stopped at its first arm on a defect of the driver's own check table (a key name), fixed before any figure was read. Time counted against the stage's 25 minutes: about 5.5 minutes of wall time (the build 45 s; the probes, the three runs and the bytes arms 12:55:09 to 12:59:54 (KST), 4 min 45 s, `times.txt`). The build's wait for the lock, about 14 minutes, is time held by another session's gate: outside the budget by `CLAUDE.md`, and 1.4 minutes of it counted by the run's own instruction (a tenth of a lock's wait), which makes about 7 minutes of the 25 |
| Version | `v3.6.28-5-g55f069866`, worktree `wf-tmpl-ab-001`, **tree dirty**: this stage's documents and `tools/tmpl_ab_001_s0_premise.py`, no engine file. The measured binary is that commit **plus the spike's counters** (`archive/tmpl-ab-001-s0-premise-v3.6.28-5-g55f069866/spike/`: GB-S0's header and patch, four anchors moved to this commit and the parts of §2 and §4 added), built from `git archive 55f069866` in a copy on disk outside the tree (`~/bench-runs/tmpl-ab-001/src-spike/`, xfs; its `build-release` beside it) and never committed to the engine. The measured binary is a copy of the built one (`~/bench-runs/tmpl-ab-001/bin-copy/kds_server_spike`) |
| Method | **`DEV-ASIS`, read for in-server counters only: no throughput figure, and nothing read across cells for the device.** `rdtsc` timers per part and per body statement, read at the server's exit; `cores = 1`, `durability = relaxed`, one KWP client, the log on the host's NVMe as it stood (not gated, not probed: nothing here waits on the device but the stalls §6 names). CLA's proposal for this stage, adopted under auto gate (runner run 1796787009614, `raft-marks-2026-12-09.md` §4); it is GB-S0's method (`bench/v3.5.3/results-gb-s0-premise-v3.5.3-256-g4cefe2534.md`) and is compared with nothing but that file. The device was not probed and no cell was gated on it, which is `DEV-ASIS`; under `relaxed` no part tabled here waits on it |
| Binary | `kds_server_spike`, Release (`-DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON`), built 2026-12-09 12:53:19 to 12:54:04 (KST) under `mlock build`; sha256 in `archive/.../bin.sha256`. No unpatched base binary was built: no A/A floor is read here (§7) |
| Device | data file and WAL on xfs (`/dev/mapper/fedora-root`, `df -T`), never tmpfs |
| Config | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, port 15771, server on CPUs 0-7, driver on 8-23; a fresh server and a fresh load an arm |
| Data | GB's four tables at 20,000 rows; the archive's schema for one warehouse at a small scale: 10 districts, 300 customers a district (the archive loads 3,000), 5,000 stock rows (100,000), 3,250 undelivered ten-line orders in each of two districts, both secondary indexes. Every tree is two levels deep, so a descent here is shorter than the archive's |
| Driver | `tools/tmpl_ab_001_s0_premise.py run --arms 10 --n 3000` (200 warm calls then 3,000 measured a cell; the cells' order turned by one place an arm), `bytes --n 300` (one arm under `TMPL_SPIKE_BYTES`), `report`. Each `CALL` is sent as the archive's driver sends it: a named statement with `?` parameters bound at each execution, NewOrder's unnamed and parsed at every call |
| Lock | every build and run under `/home/ukjin/workspaces/orchestration/bin/mlock`. **The build waited about 14 minutes for the lock**, held by the perf archive's queue (`mlock measure`, its run `20261208-222201`); the measurements did not wait |
| Host load | `/proc/loadavg` 0.27 1.77 2.48 before the first arm, 1.40 1.85 2.47 after the bytes arm. Recorded per arm, not per cell (an arm's nine cells run in 4 s): `raw/arm-*.json`, `host_before` and `host_after`, the load average and a count of `cc1plus` processes - **0 in all ten arms, the 1-minute load 0.27 to 1.37**. `cmake --build` and `ctest` were not looked for (`bench/README.md` rule 4 asks for both): a gap of the driver's. Other users' servers were up; a review agent of the same session was reading files |
| Checks | every arm and the bytes arm: ledger rows 6,400 = 2 x 3,200 transfers, trade rows 6,400, `gb_orders` 3,200, `SUM(balance)` unchanged, `oc_history` 3,200, `oc_new_order` 3,300 (100 left of the two Delivery districts and 3,200 new), 64,000 order lines delivered, district 1's `d_next_o_id` 3,201; no call skipped a statement: **all 11 arms pass** |
| Waits (last arm) | arm 10 ran with `ash_interval_ms = 100`: 6 samples, all `RUNNABLE` / `cpu.on_cpu`; `sys.wait_stats` delta over the arm: `sched.run_queue` 57,720 waits / 9.5 ms beside `cpu.on_cpu` 3.35 s. **No lock, commit, page or fsync wait occurred**, by construction: one client, `relaxed`. Raw: `raw/arm-10.json`. ASH does not see §6's log stall, as in GB-S0. `ash_dropped` 0, `ash_busy` 0. Not per cell: the arm's nine cells share one window; `sys.wait_histogram` and `sys.lock_waits` were not read |
| Disturbance of another measurement | **This session discarded two attempts of the perf archive's rep `DBC02-KDS-v3.6.22-AA` rep 1** (§8): the source tree was extracted for the spike copy twice outside `mlock`, about 420 MiB each, against the archive guard's 256 MiB of foreign writes a rep |

Units: us of server thread time a call. **D** is `DispatchInner`'s span over the `CALL`
statement, which holds its `BEGIN`, body and `COMMIT`; it leaves out the KWP frame decode and
reply encode and the bind's paste of the parameters (`kwp_bind`, shown beside D). D read by
thread CPU time agrees with the `rdtsc` span within 0.6 % in every cell at the median but
`oc_os` (1.5 %). The timers' own cost (11.7 ns a pair, 20 to 30 pairs a statement: 0.2 to 0.35 us) is inside the
parts: a part's own figure is an upper bound. **D holds the spike's copy probes** (§4), which a
build without the spike does not run: 0.26 to 0.79 us on the small bodies and 10.67 us on a
NewOrder, so D less the probes is 25.09 / 26.20 / 18.51 / 36.96 / 261.72 / 27.37 / 47.86 us in
§1's order of the first seven cells, and **every share below is of D with the probes in it**:
a share of the build's own D is higher by 0.7 to 2.1 % of itself on the small bodies and by
4.1 % of itself on a NewOrder (8.9 % reads 9.2 %). Every figure is the median of the ten arms.

## 1. A call, whole

| cell | statements | D | D over the arms | D by thread CPU | process CPU (all threads) | `kwp_bind` (outside D) | client p0 / p25 / p50 / p95 / p99 (us) |
|---|---|---|---|---|---|---|---|
| `gb_transfer` | 5 and a `CHECK` | 25.35 us | 25.09 us to 25.57 us | 25.44 us | 30.1 us | 0.16 us | 40.8 us / 42.7 us / 43.3 us / 46.0 us / 57.1 us |
| `gb_trade` | 4 and two `CHECK`s | 26.65 us | 26.16 us to 26.80 us | 26.71 us | 31.4 us | 0.19 us | 42.6 us / 44.4 us / 45.0 us / 47.7 us / 58.0 us |
| `gb_order_entry` | 3 and a `CHECK` | 18.79 us | 18.41 us to 19.15 us | 18.89 us | 23.3 us | 0.19 us | 35.2 us / 36.6 us / 37.2 us / 39.1 us / 52.7 us |
| `oc_pay` (Payment) | 5 | 37.74 us | 37.44 us to 38.31 us | 37.82 us | 44.8 us | 0.48 us | 71.7 us / 74.3 us / 75.1 us / 83.7 us / 218.6 us |
| `oc_no_l10_d1` (NewOrder, ten lines) | 23 | 272.39 us | 270.21 us to 309.88 us | 271.98 us | 282.5 us | 0.69 us | 285.1 us / 292.0 us / 295.7 us / 324.6 us / 376.4 us |
| `oc_dl` (one district's Delivery) | 5 and a `CHECK` | 27.68 us | 27.20 us to 28.23 us | 27.78 us | 33.5 us | 0.22 us | 44.2 us / 46.2 us / 46.8 us / 49.4 us / 63.1 us |
| `oc_dlw1` (the whole Delivery's body, one district) | 5 | 48.20 us | 45.91 us to 90.23 us | 48.27 us | 53.7 us | 0.12 us | 54.5 us / 62.6 us / 66.0 us / 75.5 us / 86.4 us |
| `oc_sl` (StockLevel, 200 lines) | 1 | 49.23 us | 47.32 us to 50.96 us | 49.31 us | 53.4 us | 0.12 us | 66.2 us / 69.6 us / 70.5 us / 73.4 us / 76.3 us |
| `oc_os` (OrderStatus' lines) | 1 | 7.34 us | 7.30 us to 7.48 us | 7.45 us | 11.6 us | 0.10 us | 35.6 us / 37.1 us / 37.6 us / 38.9 us / 40.6 us |

The two arms whose D stands far above the median (`oc_no_l10_d1` 309.88, `oc_dlw1` 90.23) each
hold one stall of 0.12 s that is not CPU (§6); the medians do not move with them.

## 2. The five parts of the order's §0.1 and the kinds, at the opening commit

us a call, summed over the body's statements of the kind; in brackets the share of the cell's D.

| part | `gb_transfer` | `gb_trade` | `gb_order_entry` | `oc_pay` | `oc_no_l10_d1` | `oc_dl` | `oc_dlw1` | `oc_sl` | `oc_os` |
|---|---|---|---|---|---|---|---|---|---|
| **P1** the `CALL`'s own parse and its binds (`call_parse` + `call_bind_text` + `call_bind_kept` + `call_bind_carried`) | 1.53 us (6.1 %) | 1.85 us (7.0 %) | 1.37 us (7.3 %) | 2.43 us (6.4 %) | 25.32 us (9.3 %) | 1.46 us (5.3 %) | 2.81 us (5.8 %) | 0.57 us (1.2 %) | 0.44 us (6.1 %) |
| each `CHECK` parsed, typed and evaluated (`call_check`) | 1.17 us (4.6 %) | 1.66 us (6.2 %) | 0.88 us (4.7 %) | - | - | 1.07 us (3.9 %) | - | - | - |
| **P2** a write's `RETURNING`, whole | 1.73 us (6.8 %) | 2.56 us (9.6 %) | 1.98 us (10.5 %) | 2.05 us (5.4 %) | 34.24 us (12.6 %) | 0.88 us (3.2 %) | 4.57 us (9.5 %) | - | - |
| of it, the front end repeated (`ret_parse` + `ret_resolve` + `ret_items`) | 0.71 us (2.8 %) | 1.33 us (5.0 %) | 0.85 us (4.5 %) | 0.88 us (2.3 %) | 16.69 us (6.1 %) | 0.34 us (1.2 %) | 0.62 us (1.3 %) | - | - |
| of it, the read-back descent (`ret_read`) | 0.49 us (1.9 %) | 0.55 us (2.1 %) | 0.53 us (2.8 %) | 0.28 us (0.7 %) | 3.11 us (1.1 %) | 0.21 us (0.8 %) | 2.31 us (4.8 %) | - | - |
| **P3** a keyed update's compile (`CompileWhere` + `CompileAssignments`) | 0.60 us (2.4 %) | 1.16 us (4.4 %) | 0.84 us (4.4 %) | 2.61 us (6.9 %) | 24.13 us (8.9 %) | 1.03 us (3.7 %) | 1.06 us (2.2 %) | - | - |
| a stored clause resolved at the execution (`StatementWritePlan`) | 0.48 us (1.9 %) | 0.54 us (2.0 %) | 0.52 us (2.8 %) | 0.97 us (2.6 %) | 3.50 us (1.3 %) | 0.75 us (2.7 %) | 0.78 us (1.6 %) | - | - |
| **P4** `INSERT ... VALUES`' compile-like part (`EvaluateInsertExpressions` + `NormalizeInsertRows`) | 0.80 us (3.2 %) | 0.51 us (1.9 %) | 1.36 us (7.2 %) | 1.06 us (2.8 %) | 24.25 us (8.9 %) | - | - | - | - |
| the `FOR UPDATE` read's compile (`CompileWhere` + `CompileSelectList`) | 0.24 us (0.9 %) | - | - | - | - | 0.22 us (0.8 %) | 0.29 us (0.6 %) | - | - |
| a keyed delete's compile (`CompileWhere`) | - | - | - | - | - | 0.11 us (0.4 %) | 0.11 us (0.2 %) | - | - |
| a read's compile (`exec::Compile`): a point read, a join on a key, a range read | - | - | - | 3.60 us (9.5 %) | - | - | - | 2.91 us (5.9 %) | 1.76 us (24.0 %) |
| a kept parse materialized for the statement (the copy and the fill; the `RETURNING`'s second one is in P2) | 1.03 us (4.0 %) | 1.26 us (4.7 %) | 1.06 us (5.6 %) | 2.01 us (5.3 %) | 25.35 us (9.3 %) | 0.92 us (3.3 %) | 0.82 us (1.7 %) | 0.30 us (0.6 %) | 0.21 us (2.9 %) |
| **P5** the write's descent to the key a `FOR UPDATE` read claimed (the write's `LocateByTupleKey`; its claim beside it) | 0.35 us (1.4 %); 0.05 us | - | - | - | - | 0.31 us (1.1 %); 0.07 us | 0.34 us (0.7 %); 0.07 us | - | - |

Per statement, the heaviest (us; the span is the statement's whole):

| statement | span | materialize | compile | stored clause | the write or read itself | `RETURNING` (front end; read-back) |
|---|---|---|---|---|---|---|
| NewOrder's `oc_stock` update (`CASE`, three `SUBSTRING ... ::int64`, one `RETURNING` column) | 13.30 us | 1.31 us | 0.15 us + 2.08 us | 0.29 us | locate 0.39 us, apply 1.81 us | 3.07 us (1.48 us; 0.27 us) |
| NewOrder's `oc_order_line` insert (key and four values computed) | 7.90 us | 1.06 us | 2.14 us + 0.01 us | - | insert 2.87 us | - |
| Payment's `oc_customer` update (`CASE`, a `varchar(500)` assigned) | 8.48 us | 0.69 us | 0.16 us + 1.59 us | 0.31 us | locate 0.40 us, apply 2.66 us | - |
| Payment's point read (14 columns by key) | 6.52 us | 0.28 us | 3.60 us | - | the rest, 2.6 us | - |
| GB transfer's update of the source account | 4.16 us | 0.26 us | 0.11 us + 0.21 us | 0.28 us | locate 0.35 us, apply 0.75 us | 0.89 us (0.37 us; 0.23 us) |
| GB order entry's `gb_orders` insert | 4.72 us | 0.49 us | 1.06 us + 0.30 us | - | insert 1.55 us | - |

Readings:

1. **On the bodies the ceiling target is read in, the compile-like parts are several times
   what GB-S0 read on GB's.** A ten-line NewOrder pays 24.1 us for its eleven updates'
   compiles (8.9 % of D), 24.3 us for its twelve inserts' typing and fold (8.9 %), 16.7 us for
   the `RETURNING` front end repeated (6.1 %) and 25.4 us to materialize its kept parses
   (9.3 %). The cost is the `SET` and `VALUES` expressions - `CompileAssignments` types a
   `CASE` and three `SUBSTRING ... ::int64` trees at every execution (2.08 us a stock line), and
   `WithReturning` copies the same 10.3 KiB statement (10,533 B) a second time (1.26 us) to
   read one column of it.
2. **Every part of §0.1 but P5 is over the 1 % line on a body of `mixed`** (no body of
   `mixed` holds P5's pair): P1 6.4 % and 9.3 %, P2
   5.4 % and 12.6 %, P3 6.9 % and 8.9 %, P4 2.8 % and 8.9 % (Payment and NewOrder). On GB's
   bodies each is over it too (P1 6.1 to 7.3 %, P2 6.8 to 10.5 %, P3 2.4 to 4.4 %, P4 1.9 to
   7.2 %).
3. **Weighted by `mixed`'s calls** `[computed]` (40.9 ten-line NewOrders and 43 Payments a 100
   transactions, 12,764 us of D): the update's compile 8.6 %, a stored clause's resolve 1.4 %,
   the `RETURNING` front end 5.6 % and its read-back 1.1 %, the insert's compile-like part
   8.1 %, Payment's point read's compile 1.2 %: **26.1 % of a call's D is compile-like**
   (the read-back descent's 1.1 %, a descent and not a compile, counted with them; 25.0 %
   without it), and
   the kept parses' materialize (8.8 %) and the `CALL`'s parse and binds (8.9 %) are another
   17.7 % a form's run would not pay in their present shape. Of D less the spike's probes
   (12,293 us) the compile-like parts are 27.1 %. A templated NewOrder has 9.5 lines on
   average, not ten: the weights are within a line of it.
4. **Against the archive's call, the compile-like parts are about 1 % of its elapsed time**
   `[computed]` from `[measured, archive c52b168]`. A call of `mixed` here is 152 us of D on
   average (12,764 us over 83.9 calls), its compile-like parts 40 us, and 67 us with the
   materialize and the call's parse and binds. At C02 in `templates mixed` the archive reads
   a call at 5.84 ms elapsed and 451 us of CPU, and a transaction's DB time (all five types,
   not the call's alone) at 72 to 74 % commit wait, 15 to 16 % lock wait and 9 to 10 % CPU
   (census C §2.5). So 40 to 67 us is **0.7 to 1.1 % of a call's
   elapsed time at C02** and 9 to 15 % of its CPU. The archive's 451 us of CPU a call stands
   against 152 us of D here (161 us of process CPU); neither file splits the difference
   (its scale, eight reactors, the contention of one hot warehouse): unverified. A shorter
   hold's effect on the lock waits is unverified too. The archive holds no KDS case for C04. Estimate: R4's A/B reads
   each kept form as level at C02 (basis: an effect of 1 % against the 5 to 13 % the three reps of
   one case stand apart in NOPM, census C §2.4; confidence medium); Q6 (a) keeps such a form and
   says so.
5. **A read's compile is the largest single share where a body holds one**: 9.5 % of a
   Payment for its one point read, 24.0 % of OrderStatus' read, 5.9 % of StockLevel's join,
   whose walk of 200 lines is the rest.
6. **The `FOR UPDATE` read's compile and a keyed delete's are under 1 % alone** (0.6 to 0.9 %,
   0.2 to 0.4 %). With the statement's materialize (0.12 to 0.17 us) and its own `bind` (0.13
   us; the delete has none) the read is 2.1 % of the transfer, 1.9 % of `oc_dl` and 1.1 % of
   `oc_dlw1`, the delete 0.9 % and 0.5 % `[computed]`: a form for either pays only as the update's
   form with less in it.
7. **P5 is at the line before the re-validation it needs**: the write's descent is 0.31 to
   0.35 us, 1.1 to 1.4 % of D on the transfer and on a district's Delivery (GB-S0: 0.37 us,
   1.8 %; 0.42 us, 2.0 %, with the claim); the second claim is 0.05 to 0.07 us. No re-validation exists to time (census B §13).
   Estimate: a fetch of the leaf by its id with the epoch and slot checks costs about half of a
   two-level descent, leaving 0.15 to 0.2 us, 0.6 to 0.8 % of D (basis: `locate` is a root
   fetch, a leaf fetch and two searches on these trees; confidence low). No body of `mixed`
   holds the pair.

## 3. The call's head, itemized

us a call. `call_head` is the span from `HandleCall`'s entry to the first statement's dispatch
and holds the seven rows under it; the three after are outside it.

| part | `gb_transfer` | `gb_trade` | `gb_order_entry` | `oc_pay` | `oc_no_l10_d1` | `oc_dl` | `oc_dlw1` | `oc_sl` | `oc_os` |
|---|---|---|---|---|---|---|---|---|---|
| `call_head` | 1.67 us | 1.79 us | 1.50 us | 2.81 us | 13.80 us | 2.13 us | 2.22 us | 0.96 us | 0.80 us |
| `ParseTemplateCall` (`call_parse`) | 0.29 us | 0.35 us | 0.35 us | 0.58 us | 0.87 us | 0.40 us | 0.26 us | 0.24 us | 0.20 us |
| the table's `Find` | 0.06 us | 0.06 us | 0.06 us | 0.09 us | 0.12 us | 0.07 us | 0.07 us | 0.06 us | 0.05 us |
| the arguments checked | 0.02 us | 0.03 us | 0.03 us | 0.04 us | 0.07 us | 0.04 us | 0.02 us | 0.02 us | 0.02 us |
| `BEGIN` | 0.28 us | 0.27 us | 0.26 us | 0.40 us | 0.51 us | 0.28 us | 0.28 us | 0.15 us | 0.14 us |
| the run allocated (`call_alloc`) | 0.12 us | 0.10 us | 0.08 us | 0.13 us | 0.51 us | 0.09 us | 0.11 us | 0.05 us | 0.04 us |
| each statement's bound text built (`call_bind_text`) | 0.20 us | 0.24 us | 0.15 us | 0.35 us | 2.23 us | 0.21 us | 0.18 us | 0.05 us | 0.03 us |
| the kept parses bound (`call_bind_kept`) | 0.50 us | 0.55 us | 0.40 us | 0.98 us | 9.03 us | 0.85 us | 1.12 us | 0.28 us | 0.22 us |
| a statement that reads a carried name bound at its dispatch (`call_bind_carried`) | 0.54 us | 0.72 us | 0.46 us | 0.51 us | 13.19 us | - | 1.25 us | - | - |
| `COMMIT` | 0.39 us | 0.39 us | 0.36 us | 0.50 us | 1.28 us | 0.48 us | 0.46 us | 0.04 us | 0.05 us |
| the reply and the run's end (`call_tail`) | 0.22 us | 0.23 us | 0.18 us | 0.30 us | 0.68 us | 0.24 us | 0.23 us | 0.13 us | 0.12 us |
| outside D: the bind's paste of the parameters (`kwp_bind`) | 0.16 us | 0.19 us | 0.19 us | 0.48 us | 0.69 us | 0.22 us | 0.12 us | 0.12 us | 0.10 us |

Readings:

1. **The head's weight is the binds, and they grow with the body**: of NewOrder's 25.3 us,
   22.2 us are the two binds of its 23 statements (0.39 us a kept parse bound at the head,
   0.63 us a statement bound at its dispatch, where a parse that holds value arithmetic is
   copied whole and folded). `ParseTemplateCall` is 0.2 to 0.9 us, 0.3 % of a NewOrder and
   1.1 to 1.9 % of GB's bodies, Payment and `oc_dl`.
2. **The bound text nobody reads is 0.4 to 0.9 % of D** (2.23 us a NewOrder): under the line
   alone on every body.
3. **A `CHECK` costs 0.83 to 1.17 us each**, 3.9 to 6.2 % of the four bodies that hold one:
   its expression is parsed and typed at every call (`RunTemplateCheck`). None is in `mixed`.
4. **The `CALL`'s own text** - pasted at the bind (`kwp_bind`) and lexed again
   (`call_parse`) - is 1.06 us a Payment (2.8 % of D) and 1.56 us a NewOrder (0.6 %).

## 4. A form's copy and a form's bytes (R9)

The spike copies what a kept update would keep at each execution and frees it, timed
(`step_copy`, `set_copy`, `sel_copy`), and one arm counts the heap bytes each part leaves
live (`malloc_usable_size` under replaced `operator new` and `delete`; net of what the part
freed).

| statement | compile (us) | a copy of the compiled form (us) | compiled form, heap bytes | the statement's AST, heap bytes |
|---|---|---|---|---|
| NewOrder's `oc_stock` update | 0.15 us + 2.08 us | step 0.04 us, assignments 1.00 us | 9,161 B (assignments 8,009 B, write plan 520 B, `RETURNING` items 496 B, step 136 B) | 10,533 B |
| NewOrder's `oc_order_line` insert | 2.14 us | not probed | not read: 1,300 B is the folded row `EvaluateInsertExpressions` leaves live; the typed trees are freed inside it (census §6) | 9,312 B |
| Payment's `oc_customer` update | 0.16 us + 1.59 us | step 0.04 us, assignments 0.52 us | 4,992 B | 4,960 B |
| Payment's point read | 3.60 us | not probed | 1,736 B (the chain) | 1,672 B |
| StockLevel's join | 2.91 us | not probed | 2,456 B | 2,376 B |
| GB transfer's update | 0.11 us + 0.21 us | step 0.04 us, assignments 0.06 us | 1,840 B | 1,824 B |

Inline sizes beside the heap bytes: `Step` 744 B, `StepPredicate` 136, `CompiledAssignment`
128, `SelectList` 96, `TypedSetExpr` 184, `AstValue` 96, `TableAccess` 328, `UpdateStmt` 256.

A body, all its statements' forms together (heap bytes, compiled + AST): `gb_transfer`
5,256 + 6,120; `gb_trade` 8,776 + 9,616; `gb_order_entry` 7,040 + 8,232; `oc_pay` 11,058 +
13,184; **`oc_no_l10_d1` 108,378 + 206,963 (308 KiB)**; `oc_dl` 4,112 + 5,384; `oc_dlw1` 4,752 +
6,200; `oc_sl` 2,456 + 2,376; `oc_os` 1,552 + 1,592. The compiled sums count each
`RETURNING`'s typed items as their heap bytes plus one inline `TypedSetExpr` (184 B), a chain
by `compile_chain`'s bytes (`raw/bytes.json`; `report.txt` does not print them), and an
insert by what `ins_eval` and `ins_norm` leave live, which is not the form §5.4 keeps.

Readings:

1. **Copying the compiled assignments costs about half of compiling them where the
   expressions are heavy** (1.00 of 2.08 us on the stock line, 0.52 of 1.59 us on Payment's
   customer update): a form served by copy gives back half of P3 on the bodies that matter. A
   `Step`'s copy is 0.04 us.
2. **A NewOrder's forms are about 0.1 MiB a core without the statements' ASTs and 0.3 MiB
   with them.** The archive registers 100 NewOrder templates of 5 to 14 lines (census C §1.1):
   about 10 MiB a core compiled and 29 MiB with whole ASTs `[computed, scaled by the line
   count from the ten-line body]`, times the cores. By the catalog's bounds (1,024 definitions
   of 64 statements, 9 KiB a statement of this weight) the worst case is about 0.6 GiB a core
   compiled. A bound in bytes a core is needed before S2 keeps its first form.

## 5. Against GB-S0's figures, same method

GB-S0 (`v3.5.3-256-g4cefe2534`) read the same statements in the explicit form, before
GB-S1 to GB-S3, TMPL-AA-001 and KEY-AA-001; here they run inside a call. us a statement.

| statement, part | GB-S0 | here | delta |
|---|---|---|---|
| transfer, `UPDATE` of the source: compile | 0.43 us | 0.32 us | -0.11 us |
| the same: `RETURNING`, whole | 1.00 us | 0.89 us | -0.11 us |
| the same: descent; claim | 0.37 us; 0.05 us | 0.35 us; 0.05 us | -0.02 us; 0 us |
| transfer, `SELECT ... FOR UPDATE`: compile | 0.29 us | 0.24 us | -0.05 us |
| transfer, first `INSERT gb_ledger`: compile-like part | 0.84 us | 0.62 us | -0.22 us |
| trade, first `UPDATE gb_positions`: compile; `RETURNING` | 0.61 us; 1.39 us | 0.63 us; 1.26 us | +0.02 us; -0.13 us |
| order entry, `UPDATE gb_stock`: compile; `RETURNING` | 0.63 us; 1.19 us | 0.53 us; 1.12 us | -0.10 us; -0.07 us |
| order entry, `INSERT gb_orders`: compile-like part | 0.39 us | 1.36 us | **+0.97 us** |
| the call's head, order entry (`ParseTemplateCall` and two binds) | 9.4 % of D (the `today` form) | 7.3 % of D (the `target` form, a larger D) | not the same body |

New since GB-S0 and in no figure of it: the stored clause's resolve, 0.20 to 0.49 us a write
(§2); a `CHECK`, 0.83 to 1.17 us (§3). The `gb_orders` insert's compile-like part rose
because the `target` body computes its key from a carried name
(`$d * 10000000 + $next`), which GB-S0's explicit statement bound as one parameter: it is
the body that changed, not the engine. The rest are within GB-S0's own reading error (its
§4.3: a cell's D moves by up to 18 % with its place in the server's life).

## 6. Engine findings beside the premise

1. **A log append stalled twice for 0.12 s**, in arm 5 (`oc_no_l10_d1`) and arm 6 (`oc_dlw1`):
   the span is that much above the thread CPU, and in the first run's one case (1.35 s) the
   time was inside one row write's `wal_append`. It is the blocked call GB-S0's §6 found
   (a segment's roll on the statement's stack); ASH does not sample it. Not this order's.
2. **A key window's first row, claimed (`oc_dlw1`'s first statement), qualifies 510 to 560
   slots a call here** (8.2 us of an 18.5 us statement, 17 % of the call): the window's
   earlier rows are delete-marked by the calls before it and are walked until the engine
   retires them. The cell delivers the lowest order of one district 3,200 times in a row
   with no other load, so the rate is this cell's; whether the archive's `only-dlw` mode
   shows it is unverified (its first measurement was queued when this was written). Not this
   order's; named for the owner of the retire (`heap-and-tuple.md` §4.1c).
3. **`RETURNING SUM` over ten rows spends 2.1 us of its 3.7 us on ten read-back descents**
   (`oc_dlw1`'s fourth statement), which the hand-on of census §5.3 leaves in place.

## 7. What was cut, and what is not read here

- No unpatched base binary and no A/A floor: the figures are parts of a spiked binary, as
  GB-S0's §1 to §3 were, and nothing here is an A/B.
- No throughput, no multi-caller cell, no device level: R4's A/B is each building stage's
  and the close's, under the method named there.
- One line count of NewOrder (ten) and district 1 alone; the archive's scale reduced (the
  Stamp's Data row), so descents and page reads are shorter than at its scale. Compile-like
  parts do not depend on the scale; their shares of D do.
- The re-validation H5 needs is not timed (§2 reading 7): none exists.
- The copy probes cover a `Step`, an update's assignments and a select list; an insert's
  typed trees and a chain were not copied.
- `KeptFor`'s text compare and the role and gate checks of `DispatchInner` are inside each
  statement's untimed remainder, not split out.

## 8. The perf archive's measurement this session disturbed

The archive's queue `queue-c02-2way-v3622aa-v3628ab-quiet.sh` was measuring under
`mlock measure` when this stage began at 12:30 (KST). Its log
(`~/bench-runs/dpa/run-c02-2way-v3622aa-v3628ab.log`, outside the tree) records rep 1 of
`DBC02-KDS-v3.6.22-AA` discarded three times for foreign writes over 256 MiB: at 12:30:13
(KST) by a `python` writer of 421 MiB, which matches the runner's creation of this worktree
(unverified: the guard records a process name, not a path); **at 12:32:30 and 12:39:04 (KST)
by this session's two extractions of the source tree** (`git archive | tar`, 417 MiB and
549 MiB under a `claude` process), made outside `mlock` for the spike's copy. A fourth
attempt began at 12:41:16 (KST). At 12:54 (KST) the queue's processes were no longer running
and the lock was free; the log ends at the fourth attempt's start and what ended the queue
is unverified - this session signalled no process. From the second discard on, nothing of
256 MiB was written by this session outside `mlock build`.
