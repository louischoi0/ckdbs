# TMPL-AB-001-S1's split of a call's head: a kept bind into its lexes and its copy, a `CHECK` into its text, parse, typing and evaluation

[measured] Measured 2026-12-09 13:35 and 13:58 (KST), on `wf-tmpl-ab-001`
at `55f069866` plus a spike's counters, one client on one core: **of a
call's head, a `CHECK`'s text and parse are 2.1 to 3.8 % of a call on the
four bodies that hold one and its typing 0.7 to 1.1 %; the lexes of the
arguments are 2.9 % of a ten-line NewOrder (8.16 us of 276.8 us) and one
lex an argument would leave about 1.9 % of the call saved; the copy and
fill of a kept bind are 0.2 to 0.4 %, and the `CALL`'s own parse is 0.3 %
of a NewOrder and 1.6 % of a Payment.** No throughput is read here and
nothing is an A/B: the figures decide what S1's second commit builds by
R4's line (1 % of the call a form serves) and are netted at the close.

| | |
|---|---|
| Measured | Run 1: 2026-12-09 13:35:40 to 13:35:59 (KST), four arms. Run 2, after the carried lexes were given a probe: 13:58:50 to 13:59:00 (KST), four arms. Time counted against the stage's 25 minutes: the two builds about 1.0 minute, the two runs 0.5 minute, and 1.15 minutes for the second build's wait (below) |
| Version | `v3.6.28-5-g55f069866`, worktree `wf-tmpl-ab-001`. The measured binary is that commit **plus S0's spike and two patches of this stage** (`archive/tmpl-ab-001-s1-head-split-v3.6.28-5-g55f069866/spike/`: `tmpl_ab_s1_bind_split_patch.py`, `tmpl_ab_s1_carried_lex_patch.py`), built in S0's copy on disk outside the tree (`~/bench-runs/tmpl-ab-001/src-spike/`, xfs) and never committed to the engine. Nothing of S1's own change is in it: the definition's key (`e27bfb0f1`) and the head's changes are not measured here |
| Method | **`DEV-ASIS`, read for in-server counters only: no throughput figure, and nothing read across cells for the device.** `rdtsc` timers per part, read at the server's exit; `cores = 1`, `durability = relaxed`, one KWP client. S0's method, compared with S0's results file alone (`results-tmpl-ab-001-s0-premise-v3.6.28-5-g55f069866.md`). CLA's proposal for this stage, adopted under auto gate (runner run 1796790089372, `raft-marks-2026-12-09.md` §5) |
| Binary | `kds_server_spike_s1`, Release, built under `mlock build`; the second build 13:58:17 to 13:58:48 (KST). sha256 of the second in `archive/.../bin.sha256`; the first build's binary (run 1) was replaced by it and its sha256 was not kept |
| Device | data file and WAL on xfs (`/dev/mapper/fedora-root`), never tmpfs |
| Config, data, driver | S0's: `cores = 1`, `relaxed`, `buffer_pool_frames = 65536`, server on CPUs 0-7 and driver on 8-23, a fresh server and load an arm, `tools/tmpl_ab_001_s0_premise.py run --arms 4 --n 2000` (200 warm calls, then 2,000 measured a cell); the medians by `spike/split.py` |
| Lock | every build and run under `/home/ukjin/workspaces/orchestration/bin/mlock`. **The second build waited about 11.5 minutes for the lock**, held by another session's `mlock measure`; the first build and both runs did not wait |
| Host load | `/proc/loadavg` 3.06 4.51 3.40 before run 1 and 2.69 4.33 3.37 after; 2.97 2.98 3.71 before run 2 and 2.82 2.95 3.69 after. `cc1plus` processes: 0 before and after each of the eight arms (`raw-run*/arm-*.json`). `cmake --build` and `ctest` were not looked for, as in S0. **The load was about 3 where S0's ten arms read 0.3 to 1.4**: another session measured on the host between the runs. D reads 1 to 2 % above S0's on the cells both hold (277.9 against 272.4 us on a NewOrder), which is the added probes and the load, not told apart |
| Checks | all eight arms: ledger rows 4,400 = 2 x 2,200 transfers, trade rows 4,400, `gb_orders` 2,200, `SUM(balance)` unchanged, `oc_history` 2,200, `oc_new_order` 2,300, 44,000 order lines delivered, district 1's `d_next_o_id` 2,201 |
| Waits (last arm) | arm 4 of each run under `ash_interval_ms = 100`: 5 samples, all `RUNNABLE` / `cpu.on_cpu`; `sys.wait_stats` delta `sched.run_queue` 39,700 waits / 6.9 ms (run 1) and 6.7 ms (run 2) beside `cpu.on_cpu` 2.32 s and 2.35 s. No lock, commit, page or fsync wait, by construction. `ash_dropped` 0, `ash_busy` 0 |
| Cut | four arms a run where S0 took ten; no bytes arm; no unpatched base binary and no A/A floor; run 1's binary not kept; the built head was not run under the counters. The stage as a whole ran about 4.5 minutes over its 25 (its builds and two full suites, the order's stage log), so nothing was added to this measurement after run 2 |

Units: us of server thread time a call, the median of a run's four arms. **D** is S0's
(`DispatchInner`'s span over the `CALL`). A part's own figure holds its timers (11.7 ns a
pair) and is an upper bound. The probes that time what the engine does not do today
(`call_lex_once`, `call_bind_copy` beside the bind's own fill, and in run 2
`call_carried_lex`, which lexes each argument a second time) are inside D.

## 1. The head, by part (run 1)

| cell | D | `call_parse` | `call_bind_text` | `call_bind_kept` | of it, the holes' lexes (`call_bind_lex`) | the values' copies into the fill (`call_bind_copy`) | every argument lexed once (`call_lex_once`, a probe) | `call_bind_carried` |
|---|---|---|---|---|---|---|---|---|
| `gb_transfer` | 25.83 | 0.307 (1.2 %) | 0.211 (0.8 %) | 0.515 (2.0 %) | 0.249 | 0.063 | 0.175 | 0.526 (2.0 %) |
| `gb_trade` | 26.92 | 0.355 (1.3 %) | 0.260 (1.0 %) | 0.543 (2.0 %) | 0.311 | 0.068 | 0.250 | 0.703 (2.6 %) |
| `gb_order_entry` | 19.20 | 0.353 (1.8 %) | 0.169 (0.9 %) | 0.378 (2.0 %) | 0.179 | 0.046 | 0.271 | 0.440 (2.3 %) |
| `oc_pay` | 38.43 | 0.605 (1.6 %) | 0.360 (0.9 %) | 0.887 (2.3 %) | 0.413 | 0.134 | 0.383 | 0.485 (1.3 %) |
| `oc_no_l10_d1` | 277.86 | 0.856 (0.3 %) | 2.050 (0.7 %) | 9.090 (3.3 %) | 3.347 | 0.961 | 0.689 | 12.936 (4.7 %) |
| `oc_dl` | 28.14 | 0.391 (1.4 %) | 0.203 (0.7 %) | 0.847 (3.0 %) | 0.369 | 0.113 | 0.327 | - |
| `oc_dlw1` | 47.77 | 0.268 (0.6 %) | 0.189 (0.4 %) | 1.109 (2.3 %) | 0.092 | 0.038 | 0.121 | 1.219 (2.6 %) |
| `oc_sl` | 49.46 | 0.247 (0.5 %) | 0.046 (0.1 %) | 0.268 (0.5 %) | 0.143 | 0.029 | 0.167 | - |
| `oc_os` | 7.57 | 0.212 (2.8 %) | 0.029 (0.4 %) | 0.215 (2.8 %) | 0.106 | 0.024 | 0.120 | - |

`call_bind_text` (the paste of the arguments into each statement's text, 0.1 to 1.0 %) is
what the refusals' bytes and the statements with no kept parse read; it is under the line
on every cell and is not taken up (census §5.1 (a)). What is left of `call_bind_kept`
after its lexes is the kept parse's copy and fill, which S2 to S4's forms remove with the
statement's compile, not the head.

Weighted by D over `mixed`'s calls (0.45 NewOrder, 0.43 Payment) `call_parse` is 0.45 % of
a call. A NewOrder is sent unnamed, so a kept parse of the `CALL` text would serve the
Payment alone: under the line, not built (census §5.1 (d)).

## 2. A `CHECK`, by step (run 1)

| cell | `CHECK`s | `call_check`, whole | the names' cells read | the text blanked and its names found | the predicate parsed | typed | evaluated | text + parse |
|---|---|---|---|---|---|---|---|---|
| `gb_transfer` | 1 | 1.182 (4.6 %) | 0.178 | 0.119 | 0.454 | 0.207 (0.8 %) | 0.073 | 0.573 (2.2 %) |
| `gb_trade` | 2 | 1.736 (6.4 %) | 0.053 | 0.230 | 0.784 | 0.293 (1.1 %) | 0.098 | 1.014 (3.8 %) |
| `gb_order_entry` | 1 | 0.916 (4.8 %) | 0.021 | 0.120 | 0.430 | 0.165 (0.9 %) | 0.050 | 0.550 (2.9 %) |
| `oc_dl` | 1 | 1.113 (4.0 %) | 0.134 | 0.150 | 0.436 | 0.190 (0.7 %) | 0.063 | 0.586 (2.1 %) |

Run 2 reads text + parse at 2.2, 3.7, 2.8 and 2.0 % and the typing at 0.8, 1.0, 0.8 and
0.6 %. **The text and the parse are functions of the definition's text and are over R4's
line on all four bodies: kept with the definition.** The typing is not a function of the
definition - a carried name's type is the type of the column its statement read, taken at
the call (`CarriedSetType`), which census §5.1 (c) had read as fixed - and is 0.6 to 1.1 %,
at or under the line: the typed tree is not kept, and a call types the kept parse.

## 3. Each argument lexed once (run 2)

A hole's value is its argument's literal as the lexer reads it. Today each hole lexes its
argument: `call_bind_lex` in the statements bound at the head, `call_carried_lex` in the
ones bound when they run because they read a carried name. One lex an argument costs
`call_lex_once` and a copy a hole; the copies of the carried statements' holes were not
timed and are estimated from the head's (`call_bind_copy` x `call_carried_lex` /
`call_bind_lex`).

| cell | holes / parameters in statements that keep a parse | `call_bind_lex` | `call_carried_lex` | `call_lex_once` | `call_bind_copy` | the carried holes' copies (estimate) | net of one lex an argument | at or over 2 holes a parameter | as built |
|---|---|---|---|---|---|---|---|---|---|
| `gb_transfer` | 9 / 3 = 3.00 | 0.249 | 0.226 | 0.175 | 0.059 | 0.053 | +0.188 (+0.72 %) | yes | +0.188 (+0.72 %) |
| `gb_trade` | 16 / 5 = 3.20 | 0.312 | 0.365 | 0.248 | 0.060 | 0.070 | +0.299 (+1.09 %) | yes | +0.299 (+1.09 %) |
| `gb_order_entry` | 8 / 5 = 1.60 | 0.189 | 0.199 | 0.264 | 0.041 | 0.043 | +0.040 (+0.21 %) | no | 0 |
| `oc_pay` | 13 / 6 = 2.17 | 0.415 | 0.226 | 0.382 | 0.113 | 0.061 | +0.084 (+0.22 %) | yes | +0.084 (+0.22 %) |
| `oc_no_l10_d1` | 116 / 12 = 9.67 | 3.299 | 4.864 | 0.716 | 0.911 | 1.343 | +5.194 (+1.88 %) | yes | +5.194 (+1.88 %) |
| `oc_dl` | 8 / 6 = 1.33 | 0.372 | - | 0.327 | 0.106 | - | -0.062 (-0.22 %) | no | 0 |
| `oc_dlw1` | 3 / 2 = 1.50 | 0.101 | 0.094 | 0.118 | 0.030 | 0.028 | +0.018 (+0.04 %) | no | 0 |
| `oc_sl` | 3 / 3 = 1.00 | 0.144 | - | 0.167 | 0.028 | - | -0.050 (-0.10 %) | no | 0 |
| `oc_os` | 2 / 2 = 1.00 | 0.109 | - | 0.117 | 0.024 | - | -0.032 (-0.42 %) | no | 0 |

[computed] The net is positive where a body holds its parameters in many holes and
negative where each stands once: on `oc_dl`'s figures a hole's lex is 0.046 us, an
argument lexed once 0.055 us and a hole's copy 0.014 us, so one lex is ahead from
0.055 / (0.046 - 0.014) = 1.7 holes a parameter. **Built for a body whose kept parses hold
at least 2 holes a parameter** (`exec::kHolesAParameterToLexOnce`): the four bodies marked,
and nothing changes for the other five. Over R4's line on a NewOrder (1.9 %) and on
`gb_trade` (1.1 %), under it on `gb_transfer` (0.7 %) and a Payment (0.2 %), which the
same rule serves at no cost of their own; 2.37 us, 1.7 %, of a `mixed` call weighted by D.
The count of holes is of the bodies as `tools/tmpl_ab_001_s0_premise.py` and
`tools/gb_bodies.py` write them, a parameter's `$name` outside a `CHECK`.

## 4. What this file does not say

- No figure here is of the built change. The kept `CHECK` predicate and the once-lexed
  arguments are estimated from the parts they remove; the build that holds them was not
  run under the counters, and R4's A/B is the close's (S6).
- The carried holes' copies are an estimate; `call_carried_lex` is a probe that repeats
  the lexes it times, so run 2's `call_bind_carried` (17.3 us on a NewOrder against run
  1's 12.9 us) holds them twice.
- Four arms a run; no A/A floor. Between the two runs a part above 0.2 us moves by at
  most 5.5 % of itself (`oc_dl`'s `call_check`, 1.113 and 1.052 us), `oc_os`'s
  `call_parse` by 10.4 % (0.212 and 0.190 us); `call_bind_carried` is left out, as above
  (`raw-run1/split.json`, `raw-run2/split.json`). A net under 0.1 us in §3 is inside
  that.
- Nothing is read for the device, for throughput, or for a call's p50 and p99.
