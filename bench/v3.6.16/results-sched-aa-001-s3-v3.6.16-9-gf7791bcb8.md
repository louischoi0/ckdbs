# SCHED-AA-001-S3 - P4 (1) as a spike at C02: a `CALL` body pausing at a statement boundary while a kick stands unserved on its core, for the WAL writer's kick alone and for a kick of any cause, against today's one-poll body, in mirrored windows of two gated reps

[verified] The bar (the order's R1) is met by one form and by one quantity:
**with a `CALL` body pausing for the WAL writer's kick alone, NewOrder's
p50 falls** from 1.816 to 1.683 ms in rep1 (`d` -7.61 %, outside the spread
of ±4.54 %, 0 of 6 blocks up) and from 1.778 to 1.660 ms in rep2 (`d`
-6.77 %, outside ±4.25 %, 0 of 6 blocks up); over both reps' 12 blocks `d`
is -7.19 % against a spread of -3.12 % to +3.09 %. The p50 is the
server's, and of the two `CALL` types alone: **the throughput and both
types' p99 stay inside the spread**, the throughput with opposite signs in
the two reps (`d` -3.20 % and +5.07 %), and the three other transaction
types have no percentile by arm. [refuted] **H4, for the form that pauses
for a kick of any cause, by its first refuter**: NOPM stays inside the
spread, while the lock hand-off shortens (a busy destination's
kick-to-resume 240 to 54 µs) and NewOrder's hold grows (`d` +8.96 % and
+6.76 %, outside both times, 12 of 12 blocks up). P3 and P4 (2) were not
spiked: nothing fresh stands before a resumed task in its round (0.3 to
0.6 µs today, 0.8 to 2.5 µs with the pause on). The spike is not landed. Work order:
`instructions/v3.6.0/workorder-sched-aa-001-what-a-woken-task-waits-for.md`;
S0's census: `instructions/v3.6.0/sched-aa-001-s0-census.md`. Raw output
and the rig: `archive/sched-aa-001-s3/`. Inside this file `P3`, `P4`, `P5`,
`H4`, `R1`, `R2`, `R6`, `Q2` to `Q4` are the order's; arm **A** is today's
body (every statement in one poll), arm **B** pauses for the WAL writer's
kick alone, arm **C** for a kick of any cause.

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`** (Q5 (b), CLA's proposal, adopted under auto gate, runner run 1796517073521). No `DEV-FIXED` arm |
| Design | **Three arms in one binary, in windows of 10 s inside each rep's measured window** (Q7 (b)'s design, carried from S2 to three arms; §1): blocks of six windows, each mirrored, `ABCCBA` then `BCAACB` then `CABBAC`, the three repeated. Each rep: 36 windows (6 blocks), 120 s an arm. No rep runs one arm alone |
| Version | `v3.6.16-9-gf7791bcb8` on worktree `wf-sched-aa-001` (its engine code is `694c0c395`'s: the three commits since touch `bench/` and `instructions/` only), **with S0's counter spike, S2's P5 spike (its flag absent in every window: the writer's kick is today's) and then P4's spike applied to a `git archive` copy of that commit** (S0's 29 edits, `archive/sched-aa-001-s0/rig/apply_spike.py`; P5's 10, `archive/sched-aa-001-s2/rig/apply_p5.py`; P4's 16 edits in 6 files and one header, `archive/sched-aa-001-s3/rig/apply_p4.py`, `sched_aa_p4.hpp`), built `Release` in `~/bench-runs/sched-aa-001/s3/build-release-p4`; the measured binary is the copy `~/bench-runs/sched-aa-001/s3/bin/kds_server-p4`, sha256 `a948233e80d6cd27182550367dbb7a6ee4f19fd4949ab76fd42c5db696aa5d38`. The worktree was not modified |
| Config | `KDS-0019` (db-perf-archive), S0's and S2's cell: C02, 1 warehouse, 16 terminals and 4 delivery workers (20 sessions on 8 cores), `cores = 8`, `reactor_cpus = 0-7`, `durability = group`, `disk_queue = ring`, `checkpoint_interval_ms = 5000`, `buffer_pool_frames = 131072`, `reclaim_skip_ids = 0`, templates mixed, port 15629; the config's binary replaced through the harness's `--binary` |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; server on P-cores 0-7 (the WAL writer's thread unpinned inside them), driver on CPUs 8-11, collector on 12, the stage's sidecar on 13; data and log on the host's NVMe, xfs |
| Gate | 90 s idle, then the lone-syncer probe (need 73,332 = 90 % of the rested 81,480): rep1 80,534 syncs / 6 s at 03:12:15 UTC; rep2 **refused once at 64,622 (03:21:33 UTC), admitted at 78,850 at 03:22:39 UTC** after 60 s more idle, 2026-12-06 (`raw/probe.log`) |
| Lock | `mlock measure`, **acquired with no wait each time**: the smoke 03:08:27 to 03:10:01 UTC, rep1 03:10:39 to 03:19:33 UTC, rep2 03:19:57 to 03:29:58 UTC. The build under `mlock build`, 03:07:43 to 03:08:21 UTC, no wait |
| Load before a rep | `/proc/loadavg` `0.60 1.27 0.94` (rep1), `0.62 2.03 1.86` (rep2); no compiler or `ctest` process. The harness's guard: clean both times (rep1 foreign CPU 0.061 cores, foreign writes 18.1 MiB; rep2 0.058 cores, 18.0 MiB), nothing discarded (`raw/rep1/host_load.json`, `raw/rep2/host_load.json`) |
| Harness | db-perf-archive `3f6307c`, runs `20261205-221215-smoke` (rep1) and `20261205-222239-smoke` (rep2), each `--rampup 60 --measure 360 --reps 1 --idle 0 --attempts 1`, never published. Each rep's `version.txt` names `0dc3059d0`, the commit of the config's own binary, which `--binary` replaced: the measured binary is the Version row's |
| ASH | `SET ASH INTERVAL_MS 100` by the stage's sidecar at each rep's `measure_start`, so the three arms of a rep are sampled at 10 Hz; `sys.ash` read once at the window's end and split by arm on its monotonic stamps. `sys.commit_wait_spans`, `sys.wait_stats`, `sys.meta` and the reactor CPUs' cpuidle counters read at every window boundary (37 reads a rep; a boundary's reads take 9.9 ms in rep1 and 9.8 ms in rep2 on the mean, 26.9 and 18.9 ms at most). `ash_busy` 0 and `ash_dropped` 0 at each rep's end |
| Watch | a 60 s watchdog over each rep (`raw/watchdog-rep1.log`, `raw/watchdog-rep2.log`); neither rep stalled |
| Budget | 21.1 of the stage's 25 minutes: the spike's build 38 s, the smoke 94 s, rep1 with its gate 534 s, rep2 with its two probes 601 s. No lock wait to count. Not counted: 68 s of wall time between them (03:07:43 to 03:29:58 UTC is 22.3 minutes), in which no build and no measurement ran |

## 0. What S3 read

1. **Whose poll a kick to a busy reactor finds, today** (§3). Of the WAL
   writer's kicks that found their destination not sleeping (53.5 % and
   53.7 % of its kicks), 36.9 % and 37.3 % found it inside a NewOrder
   body, 15.9 % and 15.7 % inside a Payment body, 39.2 % and 38.7 % inside
   a poll that entered no call, 6.0 % and 6.3 % between two polls. A stamp
   that lands inside a NewOrder's poll waits 721.6 and 716.3 µs for the
   poll's end and would wait 36.3 and 34.6 µs for the body's next statement
   boundary; 7.3 % and 7.1 % have no boundary left.
2. **Pausing for the writer's kick (arm B) lowers the commit's resume and
   NewOrder's p50, and holds no row longer** (§2, §4, §5). 770 and 808
   pauses a second, 0.31 a NewOrder and 0.38 a Payment; a busy
   destination's durable kick-to-resume 284.7 to 89.3 µs and 283.8 to
   83.3 µs; `w5_resume` 112.6 to 45.6 µs and 111.4 to 41.9 µs; NewOrder's
   p50 `d` -7.61 % and -6.77 %, outside both times; BEGIN to commit staged
   `d` +0.55 % and +0.30 % (NewOrder) and +1.42 % and +1.92 % (Payment),
   inside both times; server CPU a transaction `d` +0.20 % and +0.39 %,
   inside.
3. **It does not move the throughput** (§2): `d` -3.20 % (inside ±6.71 %,
   1 of 6 blocks up) and +5.07 % (inside ±7.04 %, 5 of 6 up); over both
   reps +0.93 % against ±4.9 %, 6 of 12 up. No p99 of a `CALL` type
   leaves its spread; a p99 a 10 s window is resolved to ±14 to ±18 %
   only. OrderStatus, StockLevel and Delivery have no percentile by arm
   (§9).
4. **Pausing for any kick (arm C) hands a lock over sooner and holds it
   longer** (§5): a busy destination's lock kick-to-resume 240.0 to 54.2 µs
   and 239.9 to 53.8 µs, `app.lock_wait` a wait `d` -10.80 % and -8.75 %
   (outside both); BEGIN to commit staged of a NewOrder 1,326.7 to
   1,449.5 µs and 1,310.3 to 1,401.0 µs (`d` +8.96 % and +6.76 %, outside
   both, 12 of 12 blocks up); lock waits a second `d` +15.18 % and +8.49 %
   (outside both); server CPU a transaction `d` +2.43 % (inside) and
   +1.59 % (outside). Throughput and NewOrder's p50 inside the spread both
   times; an explicit `COMMIT`'s p50 outside in rep1 and inside in rep2.
5. **P3 and P4 (2) have nothing to reorder, with the pause on as without
   it** (§6): a resumed task finds 0.3 to 0.6 µs of fresh polls before it
   in its round in arm A (S0: the same reading), 0.8 to 2.5 µs in arm B.
   Neither was spiked.
6. **The largest part of what is left of a busy destination's durable
   kick-to-resume under arm B (89.3 and 83.3 µs) is polls with no
   statement boundary**, an estimated 40 µs of it (§6). What those polls
   run is not read.

## 1. The design, and the bar's statistic

**The spike** (`archive/sched-aa-001-s3/rig/sched_aa_p4.hpp`,
`apply_p4.py`). `CommandDispatcher::HandleCall` runs a call's body in a
loop over its statements. At the top of the loop, before each statement
(the first included, where the call holds no row), the spike asks whether a
kick stands unserved on the core: S0's stamp of the kick's cause (a slot a
kicker writes first-wins, and the pending word a reactor moves it to),
newer than the instant this call was last served. Where one stands, and the
arm admits its cause, the body returns the outcome a walked write's slice
boundary returns (`walk_pause`); the dispatch's own machinery
(`AwaitStatementWaits`, `AwaitWalkPause`, a `co_await sched::Yield{}`) then
gives the core back, every other task of the core is polled once, and the
call is dispatched again from the statement it had reached (`run->next`),
as `template.md` already states for a body statement that waits or pauses.
A pause is not taken where the dispatch may not park or where the body has
rows staged for the reply. A stamp is served where a parked task of its
cause resumes and is dropped at the end of the round after the one it
landed in.

**This detection is instrumentation, not a design.** The stamps are S0's
counters; a build would read engine state (§8).

**The arms.** One binary; the arm is the presence of one of two flag files
the WAL writer's thread looks for once every 64 kick rounds (S2's
mechanism). A: no flag. B: the body pauses for a stamp of the WAL writer's
kick alone. C: for a stamp of any cause (the writer's, a lock release's, a
page read's). Every counter is kept in every arm.

**Windows.** A rep's 360 s measured window is cut into 36 windows of 10 s
in blocks of six, each block a mirrored sequence (`ABCCBA`, `BCAACB`,
`CABBAC`, then the three again): every arm has two windows a block, and
inside a block each arm's two windows have the same mean position, so a
linear drift inside a block cancels. 10 s, against S2's 20 s, buys six
blocks for three arms in a rep that fits the stage's budget; its price is a
p99 resolved worse (§9).

**A window's figures.** The driver's throughput is its `tps_1s`, the whole
seconds inside each window. Every other figure is the delta of two boundary
reads. **The latency by type is the server's**, as at S2: each statement's
first dispatch to its end, in a histogram of 16 buckets an octave for
`CALL oc_no*` (NewOrder), `CALL oc_pay` (Payment) and an explicit
transaction's `COMMIT`; a percentile is interpolated inside its bucket (at
most 6.25 % wide). The driver's own percentiles are a run's, arms mixed
(§7).

**The statistic.** For a quantity and a pair (A against X, X being B or C):
the rep's linear trend over its 36 windows is taken out; a block's
difference is the mean of its two X windows less the mean of its two A
windows; `d` is the mean of the six blocks' differences, in percent of the
quantity's all-window mean (so a quantity that falls to a third reads a `d`
under -100 %). **The spread** is the same statistic under every relabelling
of a block's four windows (the pair's) that keeps two A and two X: 6 a
block, 6^6 = 46,656 a rep, all listed; **outside** is `d` outside their
central 95 %. A table prints the spread as ± its wider edge. "n of 6 up" is
the count of blocks whose own difference is above 0.

**Both reps as one set** (`s3_pool.py`): `d` over the two reps' 12 blocks,
each rep's trend taken out apart, against 200,000 relabellings drawn at
random with a fixed seed (6^12 cannot be listed). **Written before rep1's
data was read**: the statistic, the pooled form, and the list of 24
quantities (the bar's eleven, the two holds, the lock wait, the commit
spans, the writer's cycle, CPU, the kick-to-resume figures, the run
queue's wait). **Added after both reps were read, and marked so in
`s3_pool.py`**: twelve diagnostics (the device sync, `w3_sync_wait`,
`w4_sync`, rates a second, the idle share). The order of writing is
CLA's statement: no hash of the rig was taken before rep1 ran.

**The arm switch, checked.** Every boundary's `sys.meta` shows the arm the
window before it ran: 29 switches a rep, as set (six boundaries join two
windows of one arm). A switch takes effect within 64 kick rounds, so a
window's first rounds run the arm before it: 145 pauses in rep1 and 226 in
rep2 were taken inside arm A's windows, against 92,442 and 96,917 inside
arm B's (186 and 271 of them under arm C's rule) and 224,238 and 206,714
inside arm C's (58 and 55 under arm B's). P5's rule ran 0 rounds.

**The run's drift.** The driver's throughput falls through each rep (by
minute 2,850, 2,817, 2,810, 2,636, 2,632, 2,521 tps in rep1; 2,865, 2,796,
2,678, 2,563, 2,672, 2,589 in rep2; a trend of -0.41 % and -0.35 % a
window), as at S0 and S2; the mirrored blocks and the trend's removal are
for it.

## 2. The bar: throughput, p50 and p99

A, B and C are the means of each arm's 12 windows; `d` and the spread are
§1's.

rep1:

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| throughput, driver (tps) | 2,771 | 2,683 | -3.20 % | ±6.71 % | inside, 1 of 6 up | 2,709 | -2.27 % | ±10.09 % | inside, 2 of 6 up |
| throughput, server (tx/s) | 2,738 | 2,651 | -3.23 % | ±5.37 % | inside, 1 of 6 up | 2,705 | -1.25 % | ±8.52 % | inside, 2 of 6 up |
| NOPM, server | 66,685 | 64,764 | -2.92 % | ±5.59 % | inside, 1 of 6 up | 66,053 | -0.96 % | ±8.67 % | inside, 2 of 6 up |
| NewOrder p50 | 1.816 ms | 1.683 ms | -7.61 % | ±4.54 % | **outside**, 0 of 6 up | 1.779 ms | -2.14 % | ±4.11 % | inside, 2 of 6 up |
| NewOrder p99 | 32.361 ms | 30.441 ms | -6.31 % | ±17.58 % | inside, 1 of 6 up | 28.481 ms | -12.75 % | ±17.59 % | inside, 2 of 6 up |
| NewOrder mean | 4.846 ms | 4.969 ms | +2.51 % | ±8.00 % | inside, 4 of 6 up | 4.880 ms | +0.69 % | ±10.75 % | inside, 3 of 6 up |
| Payment p50 | 3.258 ms | 3.257 ms | -0.04 % | ±2.70 % | inside, 3 of 6 up | 3.343 ms | +2.57 % | ±4.05 % | inside, 5 of 6 up |
| Payment p99 | 36.398 ms | 32.575 ms | -11.14 % | ±15.33 % | inside, 2 of 6 up | 34.005 ms | -6.97 % | ±16.83 % | inside, 2 of 6 up |
| Payment mean | 6.762 ms | 6.912 ms | +2.19 % | ±5.80 % | inside, 5 of 6 up | 6.997 ms | +3.42 % | ±10.06 % | inside, 4 of 6 up |
| `COMMIT` p50 | 0.195 ms | 0.182 ms | -7.18 % | ±5.04 % | **outside**, 0 of 6 up | 0.172 ms | -12.28 % | ±7.07 % | **outside**, 0 of 6 up |
| `COMMIT` p99 | 43.152 ms | 37.322 ms | -15.03 % | ±24.12 % | inside, 2 of 6 up | 35.917 ms | -18.65 % | ±27.16 % | inside, 1 of 6 up |

rep2:

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| throughput, driver (tps) | 2,659 | 2,796 | +5.07 % | ±7.04 % | inside, 5 of 6 up | 2,648 | -0.39 % | ±7.84 % | inside, 3 of 6 up |
| throughput, server (tx/s) | 2,656 | 2,773 | +4.37 % | ±4.63 % | inside, 5 of 6 up | 2,616 | -1.48 % | ±6.05 % | inside, 3 of 6 up |
| NOPM, server | 64,837 | 67,536 | +4.13 % | ±4.66 % | inside, 5 of 6 up | 63,908 | -1.42 % | ±6.15 % | inside, 3 of 6 up |
| NewOrder p50 | 1.778 ms | 1.660 ms | -6.77 % | ±4.25 % | **outside**, 0 of 6 up | 1.798 ms | +1.13 % | ±3.11 % | inside, 4 of 6 up |
| NewOrder p99 | 30.942 ms | 33.638 ms | +8.47 % | ±16.21 % | inside, 4 of 6 up | 30.937 ms | -0.01 % | ±16.34 % | inside, 3 of 6 up |
| NewOrder mean | 4.996 ms | 4.646 ms | -7.16 % | ±7.15 % | **outside**, 2 of 6 up | 4.986 ms | -0.21 % | ±7.33 % | inside, 3 of 6 up |
| Payment p50 | 3.280 ms | 3.224 ms | -1.74 % | ±2.78 % | inside, 2 of 6 up | 3.251 ms | -0.90 % | ±3.17 % | inside, 3 of 6 up |
| Payment p99 | 34.301 ms | 37.581 ms | +9.23 % | ±14.46 % | inside, 4 of 6 up | 34.797 ms | +1.39 % | ±14.84 % | inside, 3 of 6 up |
| Payment mean | 7.052 ms | 6.673 ms | -5.44 % | ±5.57 % | inside, 1 of 6 up | 7.176 ms | +1.78 % | ±8.22 % | inside, 3 of 6 up |
| `COMMIT` p50 | 0.191 ms | 0.184 ms | -3.65 % | ±4.44 % | inside, 2 of 6 up | 0.184 ms | -3.91 % | ±4.48 % | inside, 2 of 6 up |
| `COMMIT` p99 | 40.184 ms | 44.281 ms | +9.57 % | ±17.65 % | inside, 5 of 6 up | 43.935 ms | +8.76 % | ±35.15 % | inside, 4 of 6 up |

Both reps as one set of 12 blocks (`raw/pool.json`; the spread is the
relabellings' central 95 %):

| quantity | `d` B | spread | | `d` C | spread | |
|---|---|---|---|---|---|---|
| throughput, driver | +0.93 % | ±4.92 % | inside, 6 of 12 up | -1.33 % | ±6.39 % | inside, 5 of 12 up |
| throughput, server | +0.57 % | ±3.60 % | inside, 6 of 12 up | -1.36 % | ±5.27 % | inside, 5 of 12 up |
| NOPM, server | +0.60 % | ±3.69 % | inside, 6 of 12 up | -1.19 % | ±5.37 % | inside, 5 of 12 up |
| NewOrder p50 | **-7.19 %** | ±3.12 % | **outside**, 0 of 12 up | -0.51 % | ±2.59 % | inside, 6 of 12 up |
| NewOrder p99 | +1.08 % | ±12.04 % | inside, 5 of 12 up | -6.38 % | ±12.09 % | inside, 5 of 12 up |
| NewOrder mean | -2.32 % | ±5.46 % | inside, 6 of 12 up | +0.24 % | ±6.63 % | inside, 6 of 12 up |
| Payment p50 | -0.89 % | ±1.97 % | inside, 5 of 12 up | +0.84 % | ±2.59 % | inside, 8 of 12 up |
| Payment p99 | -0.96 % | ±10.66 % | inside, 6 of 12 up | -2.79 % | ±11.26 % | inside, 5 of 12 up |
| Payment mean | -1.63 % | ±4.11 % | inside, 6 of 12 up | +2.60 % | ±6.54 % | inside, 7 of 12 up |
| `COMMIT` p50 | -5.41 % | ±3.40 % | **outside**, 2 of 12 up | -8.09 % | ±4.21 % | **outside**, 2 of 12 up |
| `COMMIT` p99 | -2.73 % | ±15.03 % | inside, 7 of 12 up | -4.94 % | ±23.43 % | inside, 5 of 12 up |

**The reading, by `bench/README.md`'s "What a change is judged by".**

- **Arm B gains, on what was read**: one transaction type's p50 falls
  below A's spread in both reps and in the pooled set (no relabelling of
  200,000 reached it), and no throughput and no p50 or p99 of the two
  types read by arm leaves the spread the other way. The fall is 133 and
  118 µs of a NewOrder's 1.8 ms at the server. **Two of the cell's five
  transaction types are read by arm**: NewOrder and Payment, the `CALL`s.
  OrderStatus, StockLevel and Delivery have no p50 or p99 by arm here, and
  the rule regresses a change on any type's: for them the reading is open
  (§9).
- **Arm B's throughput is not read.** `d` is -3.20 % in rep1 and +5.07 %
  in rep2, each inside its rep's spread, 1 of 6 and 5 of 6 blocks up. The
  two reps disagree in sign; the design resolves a throughput change of
  about 5 % and no less.
- **NewOrder's mean does not follow its p50** in rep1 (`d` +2.51 %, inside)
  and does in rep2 (-7.16 %, outside ±7.15 % by 0.01 point); pooled
  -2.32 %, inside. A mean of 4.8 to 5.0 ms over a p50 of 1.8 ms is the
  tail's, which the windows resolve poorly.
- **Arm C gains nothing the bar names** but an explicit `COMMIT`'s p50
  (outside in rep1 and pooled, inside in rep2), a statement and not a
  transaction type: NewOrder and Payment are `CALL`s and issue none.
  Throughput and both `CALL` types' p50 and p99 are inside.

## 3. Today (arm A): whose poll a kick finds, and what a pause could cut

Whose poll a kick that found its destination not sleeping found, the
kicker's read of a byte the reactor publishes (arm A's 120 s a rep):

| rep | cause | kicks, not sleeping | of all its kicks | NewOrder body | Payment body | a call's tail | a poll that entered no call | between polls |
|---|---|---|---|---|---|---|---|---|
| rep1 | durable | 283,552 | 53.5 % | 36.9 % | 15.9 % | 1.9 % | 39.2 % | 6.0 % |
| rep1 | lock | 248,253 | 45.4 % | 37.4 % | 7.7 % | 1.0 % | 48.2 % | 5.7 % |
| rep2 | durable | 277,191 | 53.7 % | 37.3 % | 15.7 % | 2.0 % | 38.7 % | 6.3 % |
| rep2 | lock | 240,538 | 45.2 % | 38.0 % | 7.9 % | 1.0 % | 47.3 % | 5.9 % |

No call of another template was counted. "A poll that entered no call" is
every other poll: a client's statement outside a template, a `COMMIT`, a
connection's read, a parked task's resume that ends in no call. Its
composition is not read.

A stamp that landed inside a poll, by the poll's kind, in arm A: the time
to the poll's end (what the stamp waits today) and to the first statement
boundary after it (what it would wait under a pause):

| rep | cause | poll | stamps a second | to the poll's end | to the next boundary | no boundary left |
|---|---|---|---|---|---|---|
| rep1 | durable | NewOrder | 218.5 | 721.6 µs | 36.3 µs | 7.3 % |
| rep1 | durable | Payment | 324.7 | 74.7 µs | 33.8 µs | 54.9 % |
| rep1 | durable | no call | 694.5 | 74.2 µs | - | 100 % |
| rep1 | lock | NewOrder | 376.3 | 660.8 µs | 23.6 µs | 4.2 % |
| rep1 | lock | Payment | 207.0 | 106.9 µs | 14.4 µs | 14.1 % |
| rep1 | lock | no call | 790.9 | 81.2 µs | - | 100 % |
| rep2 | durable | NewOrder | 213.7 | 716.3 µs | 34.6 µs | 7.1 % |
| rep2 | durable | Payment | 314.3 | 73.1 µs | 33.1 µs | 55.2 % |
| rep2 | durable | no call | 668.3 | 74.3 µs | - | 100 % |
| rep2 | lock | NewOrder | 368.9 | 653.2 µs | 23.1 µs | 4.3 % |
| rep2 | lock | Payment | 201.3 | 101.7 µs | 13.4 µs | 14.8 % |
| rep2 | lock | no call | 751.0 | 79.5 µs | - | 100 % |

**A stamp is first-wins**: where several kicks of a cause land in one poll
the earliest is stamped, so "to the poll's end" is biased long (a
NewOrder's poll is 673.5 and 668.3 µs on the mean, and its stamps read
721.6 and 716.3 µs to its end: long polls draw more stamps, earlier).

A call, in arm A:

| rep | type | calls a second | BEGIN to commit staged | polls a call | a poll |
|---|---|---|---|---|---|
| rep1 | NewOrder | 1,111.2 | 1,326.8 µs | 1.439 | 673.5 µs |
| rep1 | Payment | 1,185.8 | 2,445.9 µs | 5.163 | 53.7 µs |
| rep2 | NewOrder | 1,080.8 | 1,308.1 µs | 1.436 | 668.3 µs |
| rep2 | Payment | 1,146.6 | 2,424.6 µs | 5.193 | 52.7 µs |

A NewOrder visits 22.6 statement boundaries in 1.44 polls: one long poll,
and 0.44 dispatches more a call on the mean. A Payment's five statements
take 5.2 polls, each short; its first statement updates the warehouse row,
the cell's one hottest row, and which statement each of its dispatches
stood at is not read. **The long poll a kick waits behind at C02 is a
NewOrder's.**

A busy destination's kick-to-resume in arm A (the windows' means, §5):
durable 284.7 and 283.8 µs (S2's arm A: 297.2 and 279.3 µs; S0:
288.04 µs), lock 240.0 and 239.9 µs (S0: 245.38 µs).

## 4. The pauses

By arm, each arm's 120 s a rep whole (`raw/tables.md`, "A call, by arm"):

| rep | arm | type | pauses a second | a call | before the first statement | no parked task resumed in the gap | a pause's gap | paused a call |
|---|---|---|---|---|---|---|---|---|
| rep1 | B | NewOrder | 337.5 | 0.313 | 21.5 % | 29.7 % | 42.7 µs | 13.3 µs |
| rep1 | B | Payment | 432.8 | 0.378 | 65.1 % | 39.4 % | 91.3 µs | 34.5 µs |
| rep1 | C | NewOrder | 1,224.4 | 1.112 | 11.2 % | 12.2 % | 89.3 µs | 99.3 µs |
| rep1 | C | Payment | 644.2 | 0.553 | 67.3 % | 36.5 % | 107.6 µs | 59.5 µs |
| rep2 | B | NewOrder | 351.5 | 0.312 | 21.3 % | 29.8 % | 43.4 µs | 13.5 µs |
| rep2 | B | Payment | 456.1 | 0.380 | 66.4 % | 39.0 % | 95.4 µs | 36.3 µs |
| rep2 | C | NewOrder | 1,155.3 | 1.085 | 11.2 % | 12.9 % | 86.6 µs | 93.9 µs |
| rep2 | C | Payment | 567.3 | 0.502 | 66.3 % | 38.5 % | 101.5 µs | 51.0 µs |

- A pause's gap is the pause to the body's next poll: every other task of
  the core polled once. In arm B it is 42.7 and 43.4 µs for a NewOrder,
  twice that for a Payment.
- **A pause before the first statement holds no row.** That is two thirds
  of a Payment's pauses and a fifth of a NewOrder's.
- **In 29.7 to 39.4 % of arm B's pauses no parked task resumed on the core
  during the gap.** Such a pause costs a round and serves nothing.
  Estimate: the stamp was a kick's for nothing (S2: a third of the
  writer's kicks reach a core whose lowest wait the mark does not cover),
  or its wait was resumed before the pause was taken (basis: a stamp is
  first-wins and is claimed by a resume of its cause, not of its own wait;
  confidence: medium; not separated). A detection on engine state need
  not take it (§8).
- In arm C a pause's cause was a lock release's 127,105 times and the
  writer's 96,425 times in rep1 (116,241 and 89,795 in rep2).

## 5. The hand-off and the holds (H4)

A, B and C are the means of each arm's 12 windows.

rep1:

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| BEGIN to commit staged, NewOrder | 1,326.7 µs | 1,334.3 µs | +0.55 % | ±1.63 % | inside, 4 of 6 up | 1,449.5 µs | +8.96 % | ±6.56 % | **outside**, 6 of 6 up |
| BEGIN to commit staged, Payment | 2,445.8 µs | 2,481.8 µs | +1.42 % | ±1.85 % | inside, 2 of 6 up | 2,696.6 µs | +9.87 % | ±8.55 % | **outside**, 6 of 6 up |
| a call's poll, NewOrder | 673.9 µs | 551.9 µs | -22.72 % | ±11.14 % | **outside**, 0 of 6 up | 385.2 µs | -53.76 % | ±25.68 % | **outside**, 0 of 6 up |
| polls a NewOrder | 1.439 | 1.754 | +16.36 % | ±8.11 % | **outside**, 6 of 6 up | 2.577 | +59.16 % | ±29.31 % | **outside**, 6 of 6 up |
| `app.lock_wait` a wait | 737.2 µs | 728.2 µs | -1.26 % | ±2.77 % | inside, 2 of 6 up | 660.6 µs | -10.80 % | ±8.53 % | **outside**, 1 of 6 up |
| `app.lock_wait` waits a second | 5,702.5 | 5,567.3 | -2.27 % | ±5.66 % | inside, 1 of 6 up | 6,607.2 | +15.18 % | ±14.10 % | **outside**, 5 of 6 up |
| `app.lock_wait` tasks waiting | 4.201 | 4.027 | -4.11 % | ±6.57 % | inside, 1 of 6 up | 4.412 | +5.02 % | ±18.16 % | inside, 2 of 6 up |
| a slot's flip to its waiter's resume, cross core | 108.2 µs | 101.6 µs | -7.67 % | ±5.13 % | **outside**, 1 of 6 up | 46.6 µs | -72.03 % | ±35.07 % | **outside**, 0 of 6 up |
| kick to resume, lock, busy destination | 240.0 µs | 229.6 µs | -5.97 % | ±3.79 % | **outside**, 1 of 6 up | 54.2 µs | -106.38 % | ±52.94 % | **outside**, 0 of 6 up |
| kick to resume, durable, busy destination | 284.7 µs | 89.3 µs | -126.85 % | ±62.86 % | **outside**, 0 of 6 up | 88.0 µs | -127.69 % | ±62.10 % | **outside**, 0 of 6 up |
| kick to resume, durable, sleeping destination | 13.7 µs | 12.9 µs | -6.03 % | ±8.26 % | inside, 1 of 6 up | 11.9 µs | -13.55 % | ±14.28 % | inside, 2 of 6 up |
| `w5_resume` | 112.6 µs | 45.6 µs | -99.11 % | ±48.62 % | **outside**, 0 of 6 up | 44.6 µs | -100.67 % | ±48.77 % | **outside**, 0 of 6 up |
| the five commit spans | 4,156.8 µs | 4,281.3 µs | +2.99 % | ±8.84 % | inside, 4 of 6 up | 4,036.6 µs | -2.89 % | ±16.82 % | inside, 4 of 6 up |
| the writer's cycle | 534.6 µs | 533.6 µs | -0.20 % | ±4.86 % | inside, 4 of 6 up | 511.7 µs | -4.35 % | ±8.87 % | inside, 2 of 6 up |
| a device sync | 474.6 µs | 475.8 µs | +0.25 % | ±5.45 % | inside, 4 of 6 up | 443.8 µs | -6.62 % | ±11.53 % | inside, 2 of 6 up |
| `sched.run_queue` a wait | 10.5 µs | 12.2 µs | +13.20 % | ±7.87 % | **outside**, 6 of 6 up | 16.5 µs | +45.88 % | ±23.87 % | **outside**, 6 of 6 up |
| server CPU a transaction | 802.2 µs | 803.9 µs | +0.20 % | ±0.96 % | inside, 2 of 6 up | 821.9 µs | +2.43 % | ±2.62 % | inside, 4 of 6 up |
| server CPU (cores) | 2.196 | 2.122 | -3.39 % | ±5.02 % | inside, 1 of 6 up | 2.215 | +0.85 % | ±9.46 % | inside, 2 of 6 up |

rep2:

| quantity | A | B | `d` B | spread | | C | `d` C | spread | |
|---|---|---|---|---|---|---|---|---|---|
| BEGIN to commit staged, NewOrder | 1,310.3 µs | 1,314.3 µs | +0.30 % | ±1.55 % | inside, 4 of 6 up | 1,401.0 µs | +6.76 % | ±3.46 % | **outside**, 6 of 6 up |
| BEGIN to commit staged, Payment | 2,429.5 µs | 2,476.7 µs | +1.92 % | ±2.89 % | inside, 4 of 6 up | 2,469.0 µs | +1.61 % | ±2.17 % | inside, 4 of 6 up |
| a call's poll, NewOrder | 669.0 µs | 547.7 µs | -22.83 % | ±11.09 % | **outside**, 0 of 6 up | 377.3 µs | -54.91 % | ±27.21 % | **outside**, 0 of 6 up |
| polls a NewOrder | 1.436 | 1.748 | +16.29 % | ±8.03 % | **outside**, 6 of 6 up | 2.548 | +58.19 % | ±28.94 % | **outside**, 6 of 6 up |
| `app.lock_wait` a wait | 705.5 µs | 714.7 µs | +1.33 % | ±2.93 % | inside, 4 of 6 up | 645.3 µs | -8.75 % | ±5.20 % | **outside**, 0 of 6 up |
| `app.lock_wait` waits a second | 5,531.5 | 5,920.6 | +6.68 % | ±5.61 % | **outside**, 5 of 6 up | 6,026.2 | +8.49 % | ±7.68 % | **outside**, 4 of 6 up |
| `app.lock_wait` tasks waiting | 3.885 | 4.193 | +7.73 % | ±6.67 % | **outside**, 5 of 6 up | 3.888 | +0.08 % | ±7.76 % | inside, 3 of 6 up |
| a slot's flip to its waiter's resume, cross core | 106.9 µs | 98.4 µs | -10.16 % | ±5.87 % | **outside**, 0 of 6 up | 44.8 µs | -74.44 % | ±36.53 % | **outside**, 0 of 6 up |
| kick to resume, lock, busy destination | 239.9 µs | 226.5 µs | -7.73 % | ±4.58 % | **outside**, 0 of 6 up | 53.8 µs | -107.34 % | ±53.26 % | **outside**, 0 of 6 up |
| kick to resume, durable, busy destination | 283.8 µs | 83.3 µs | -133.64 % | ±66.20 % | **outside**, 0 of 6 up | 83.0 µs | -133.87 % | ±66.45 % | **outside**, 0 of 6 up |
| kick to resume, durable, sleeping destination | 14.2 µs | 12.4 µs | -13.01 % | ±11.52 % | **outside**, 1 of 6 up | 13.4 µs | -5.54 % | ±12.81 % | inside, 3 of 6 up |
| `w5_resume` | 111.4 µs | 41.9 µs | -106.15 % | ±52.23 % | **outside**, 0 of 6 up | 43.2 µs | -104.19 % | ±51.11 % | **outside**, 0 of 6 up |
| the five commit spans | 4,360.7 µs | 4,001.1 µs | -8.46 % | ±8.07 % | **outside**, 1 of 6 up | 4,384.1 µs | +0.55 % | ±10.21 % | inside, 3 of 6 up |
| the writer's cycle | 542.0 µs | 513.4 µs | -5.35 % | ±4.11 % | **outside**, 1 of 6 up | 548.5 µs | +1.22 % | ±5.20 % | inside, 3 of 6 up |
| a device sync | 481.7 µs | 456.9 µs | -5.21 % | ±4.70 % | **outside**, 2 of 6 up | 489.1 µs | +1.56 % | ±6.09 % | inside, 3 of 6 up |
| `sched.run_queue` a wait | 10.0 µs | 12.0 µs | +15.61 % | ±9.83 % | **outside**, 6 of 6 up | 15.4 µs | +43.31 % | ±21.12 % | **outside**, 6 of 6 up |
| server CPU a transaction | 795.7 µs | 798.8 µs | +0.39 % | ±1.78 % | inside, 3 of 6 up | 808.4 µs | +1.59 % | ±1.40 % | **outside**, 4 of 6 up |
| server CPU (cores) | 2.105 | 2.201 | +4.49 % | ±4.21 % | **outside**, 5 of 6 up | 2.116 | +0.52 % | ±6.00 % | inside, 3 of 6 up |

Both reps as one set of 12 blocks:

| quantity | `d` B | spread | | `d` C | spread | |
|---|---|---|---|---|---|---|
| BEGIN to commit staged, NewOrder | +0.43 % | ±1.13 % | inside, 8 of 12 up | **+7.86 %** | ±3.94 % | **outside**, 12 of 12 up |
| BEGIN to commit staged, Payment | +1.67 % | ±1.74 % | inside, 6 of 12 up | +5.74 % | ±4.59 % | **outside**, 10 of 12 up |
| `app.lock_wait` a wait | +0.03 % | ±2.08 % | inside, 6 of 12 up | -9.78 % | ±5.03 % | **outside**, 1 of 12 up |
| `app.lock_wait` waits a second (added after) | +2.20 % | ±4.04 % | inside, 6 of 12 up | +11.84 % | ±8.35 % | **outside**, 9 of 12 up |
| `app.lock_wait` tasks waiting | +1.81 % | ±4.75 % | inside, 6 of 12 up | +2.55 % | ±10.31 % | inside, 5 of 12 up |
| `w5_resume` | -102.63 % | ±34.24 % | **outside**, 0 of 12 up | -102.43 % | ±34.27 % | **outside**, 0 of 12 up |
| the five commit spans | -2.74 % | ±6.06 % | inside, 5 of 12 up | -1.17 % | ±10.07 % | inside, 7 of 12 up |
| the writer's cycle | -2.78 % | ±3.24 % | inside, 5 of 12 up | -1.56 % | ±5.31 % | inside, 5 of 12 up |
| a device sync (added after) | -2.48 % | ±3.66 % | inside, 6 of 12 up | -2.53 % | ±6.77 % | inside, 5 of 12 up |
| `sched.run_queue` a wait | +14.41 % | ±6.33 % | **outside**, 12 of 12 up | +44.60 % | ±16.02 % | **outside**, 12 of 12 up |
| server CPU a transaction | +0.30 % | ±1.03 % | inside, 5 of 12 up | +2.01 % | ±1.55 % | **outside**, 8 of 12 up |

**H4** is written for P3 and P4 (2): "shorten a hot unit's hand-off without
lengthening the holds they pause", refuted by "NOPM inside A's spread, or
the district or stock hold up by more than the hand-off gained". Neither
was spiked (§6); the two forms of P4 (1) that were are read against it.

- **Arm C: refuted, by H4's first refuter.** NOPM is inside the spread
  both times and pooled (-1.19 % against ±5.4 %). **The second refuter is
  not read in H4's own quantities**: the district row's and a stock row's
  holds, and `sys.lock_waits` by relation, were not read apart (§9). On
  the proxies read it points the same way and does not decide: the
  hand-off shortens (a busy destination's lock kick-to-resume falls 186 µs
  both times; a lock wait is 76.6 and 60.2 µs shorter on the mean), and a
  NewOrder's BEGIN to commit staged is 122.8 and 90.7 µs longer, which is
  more than the mean wait lost and less than the busy destination's
  186 µs, the one a figure a call and the other a wait (2.5 lock waits a
  second for every `CALL` a second, every session's waits counted: 5,702
  against 2,297 in rep1's arm A). Lock waits a second `d` +15.18 % and +8.49 %; the waiting tasks'
  count (waits times their length) does not move.
- **Arm B is not a test of H4**: it pauses for the commit's resume, not for
  a lock's hand-off. Its lock figures move little (a busy destination's
  lock kick-to-resume -10.4 and -13.4 µs, outside; `app.lock_wait` a wait
  inside both times; **in rep2 alone, lock waits a second `d` +6.68 % and
  tasks waiting +7.73 %, each outside**, with rep1's -2.27 % and -4.11 %
  inside and both inside pooled) and its holds are inside the spread both
  times and pooled; the Payment's pooled `d` of +1.67 % lies at the
  spread's upper edge of +1.73 % (the table prints the wider edge,
  ±1.74 %; 41 µs of 2.4 ms). NOPM is inside (pooled +0.60 % against
  ±3.7 %): by H4's first refuter arm B does not hold either.
- **rep2 alone shows the commit's wait shorter under arm B**: the five
  commit spans `d` -8.46 % (outside ±8.07 %), the writer's cycle -5.35 %
  (outside ±4.11 %), a device sync -5.21 % (outside ±4.70 %). rep1 shows
  none of it (+2.99 %, -0.20 %, +0.25 %, each inside), and pooled each is
  inside. It is the same pair of reps whose throughput `d` differs in
  sign. Not a reading: the device's state inside a gated rep is not held
  (rep2's first probe was refused), and the two reps disagree.
- **`sched.run_queue` a wait rises in both arms** (10.5 to 12.2 and
  16.5 µs; 10.0 to 12.0 and 15.4 µs): a paused body is a task in the run
  queue. It is 1.7 to 2.0 µs a wait in arm B.

## 6. P3 and P4 (2): what stands before a resumed task in its round

By arm, each arm's 120 s a rep whole (totals over the arm's windows: a
figure here can differ in its last digit from §5's mean of window means,
which is the one the prose cites):

| rep | arm | cause | resumes | fresh polls before it | resumed polls before it | round's start to resume | kick to resume, busy | kick to resume, slept |
|---|---|---|---|---|---|---|---|---|
| rep1 | A | durable | 312,533 | 0.6 µs | 25.3 µs | 26.2 µs | 284.8 µs | 13.7 µs |
| rep1 | A | lock | 677,062 | 0.3 µs | 31.6 µs | 32.2 µs | 239.9 µs | 6.3 µs |
| rep1 | B | durable | 302,970 | 2.5 µs | 7.8 µs | 10.6 µs | 89.2 µs | 12.9 µs |
| rep1 | B | lock | 662,703 | 0.8 µs | 28.3 µs | 29.4 µs | 229.1 µs | 6.6 µs |
| rep1 | C | durable | 308,597 | 2.0 µs | 6.4 µs | 8.7 µs | 89.7 µs | 11.6 µs |
| rep1 | C | lock | 787,687 | 2.3 µs | 24.7 µs | 27.2 µs | 54.1 µs | 6.4 µs |
| rep2 | A | durable | 303,614 | 0.5 µs | 25.5 µs | 26.4 µs | 283.6 µs | 14.1 µs |
| rep2 | A | lock | 658,040 | 0.3 µs | 31.1 µs | 31.7 µs | 239.2 µs | 6.5 µs |
| rep2 | B | durable | 317,010 | 2.4 µs | 7.7 µs | 10.3 µs | 83.2 µs | 12.3 µs |
| rep2 | B | lock | 704,505 | 0.8 µs | 27.6 µs | 28.7 µs | 225.7 µs | 6.2 µs |
| rep2 | C | durable | 299,329 | 1.9 µs | 6.4 µs | 8.6 µs | 82.9 µs | 13.4 µs |
| rep2 | C | lock | 718,412 | 2.2 µs | 22.7 µs | 25.2 µs | 54.0 µs | 6.6 µs |

"Fresh polls before it" is what P3 (a woken task polled first) and P4 (2)
(arrivals and holders ahead of a yielded body) would pass: 0.3 to 0.6 µs
today, as S0 read, and 0.8 to 2.5 µs with the pause on (2.4 to 2.5 µs for
a resumed commit in arm B), the paused body being pushed to the back of
its queue and so polled after the resumed tasks already. **Neither candidate has anything to reorder at C02, and
neither was spiked.** A resumed task's wait inside its round is other
resumed tasks' polls (25 to 32 µs today).

What is left of a busy destination's durable kick-to-resume under arm B,
89.3 and 83.3 µs: of arm B's busy durable kicks, 53.4 % and 53.1 % find a
poll that entered no call (a stamp there waits 74.7 and 73.6 µs for the
poll's end), 20.2 % and 20.3 % a Payment's body, 17.1 % and 17.2 % a
NewOrder's, 8.3 % no poll (`raw/tables.md`). No statement boundary exists
in the first. Estimate: such polls carry about 40 of the 89 and 83 µs
(basis: the share times the stamp's wait, 0.534 x 74.7 and 0.531 x 73.6;
confidence: low, the stamps being first-wins); the rest is a body's time
to its next boundary, the pause's round and the other resumed polls
before the task.

## 7. Waits (the last run, rep2), by arm

`sys.wait_stats`, the instance's rows, each arm's 120 s:

| event | A waits | A tasks waiting | A mean | B waits | B tasks waiting | B mean | C waits | C tasks waiting | C mean |
|---|---|---|---|---|---|---|---|---|---|
| `commit.wal_flush` | 301,683 | 10.85 | 4,313.5 µs | 315,058 | 10.42 | 3,966.4 µs | 297,195 | 10.81 | 4,363.8 µs |
| `idle.background` | 2,641 | 7.95 | 361,175.7 µs | 2,585 | 8.00 | 371,240.2 µs | 2,530 | 8.07 | 382,961.3 µs |
| `app.lock_wait` | 663,718 | 3.88 | 702.3 µs | 710,350 | 4.19 | 708.2 µs | 723,242 | 3.89 | 645.1 µs |
| `cpu.on_cpu` | - | 2.30 | - | - | 2.41 | - | - | 2.32 | - |
| `sched.run_queue` | 4,124,211 | 0.34 | 10.0 µs | 4,426,514 | 0.44 | 12.0 µs | 4,297,183 | 0.56 | 15.5 µs |
| `sysio.wal_write` | 2,004 | 0.14 | 8,434.6 µs | 2,043 | 0.17 | 9,726.9 µs | 2,165 | 0.14 | 7,552.4 µs |
| `sysio.checkpoint` | 6,820 | 0.06 | 1,011.7 µs | 7,074 | 0.06 | 1,020.8 µs | 6,696 | 0.06 | 1,100.5 µs |
| `io.page_read` | 4,607 | 0.01 | 197.7 µs | 1,696 | 0.01 | 396.2 µs | 1,040 | 0.00 | 355.8 µs |
| `io.var_heap_read` | 1,441 | 0.00 | 116.6 µs | 117 | 0.00 | 213.7 µs | 35 | 0.00 | 542.9 µs |

`sys.ash` at 10 Hz, rep2: 65,754 rows, 1,120 outside the measured window,
samples 21,390 (A), 21,573 (B), 21,671 (C); late samples 15, 8, 13.

| state | event | kind | A | A share | B | B share | C | C share |
|---|---|---|---|---|---|---|---|---|
| WAITING | `commit.wal_flush` | session | 14,467 | 67.63 % | 14,069 | 65.22 % | 14,315 | 66.06 % |
| WAITING | `app.lock_wait` | session | 4,849 | 22.67 % | 5,012 | 23.23 % | 4,831 | 22.29 % |
| RUNNABLE | `cpu.on_cpu` | session | 1,810 | 8.46 % | 2,202 | 10.21 % | 2,258 | 10.42 % |
| WAITING | `sysio.wal_write` | background | 170 | 0.79 % | 204 | 0.95 % | 164 | 0.76 % |
| WAITING | `sysio.checkpoint` | background | 81 | 0.38 % | 77 | 0.36 % | 90 | 0.42 % |
| RUNNABLE | `cpu.on_cpu` | background | 10 | 0.05 % | 4 | 0.02 % | 7 | 0.03 % |
| WAITING | `io.page_read` | session | 3 | 0.01 % | 2 | 0.01 % | 3 | 0.01 % |
| WAITING | `sysio.wal_roll` | background | 0 | 0.00 % | 3 | 0.01 % | 3 | 0.01 % |

**The cell's limit is the commit's wait for its sync** in every arm: two
thirds of the sampled sessions wait in `commit.wal_flush` (10.4 to 10.9
tasks of 20), and a fifth to a quarter for a row lock. `w5_resume`, the
part arm B cuts, is 111.4 µs of a parked commit's 4,360.7 µs in arm A
(2.6 %). Estimate: that is why a resume 70 µs shorter is read in a p50
and not in the throughput (basis: the sessions' time is the sync's wait,
which the pause does not shorten; confidence: medium). How NewOrder's p50
fall of 133 and 118 µs is made up is not read: it is about twice
`w5_resume`'s fall on the mean. rep1's tables, the same shape: `raw/tables.md`
(`commit.wal_flush` 64.95 %, 65.94 %, 62.46 %; `app.lock_wait` 24.17 %,
22.75 %, 24.83 %). `sys.wait_histogram` and `sys.lock_waits` are not
tabled.

## 8. The proposal Q4 is asked on `[design]`

CLA's proposal, for the operator's mark (the order's §4):

- **Built at S4: P4 (1) in arm B's form alone**: a `CALL` body pauses at a
  statement boundary where a parked durability wait of its core can be
  resumed. Behind one setting whose default is today's one-poll body (R2).
  Basis: §2, NewOrder's p50 outside the spread in both reps and pooled,
  with no throughput regression and no p50 or p99 regression of the two
  types read by arm, and the holds inside the spread (§5). Trade-off: a
  7 % gain in the server's p50 of one transaction type at one cell
  (estimate: about 4 % of the driver's p50 of 2.930 and 2.891 ms, if what
  the driver adds does not move), no throughput gain read, and three
  transaction types' percentiles not read by arm; 1.7 to 2.0 µs more a
  run-queue wait; Payment's hold at its spread's upper edge pooled (`d`
  +1.67 % against +1.73 %); in rep2 alone, lock waits a second (`d`
  +6.68 %), tasks waiting for a lock (+7.73 %) and server cores (+4.49 %)
  outside the spread, the last beside that rep's higher throughput; a
  body's poll is no longer one stretch, which `template.md` already
  states for a statement that waits or pauses and would state for this
  boundary too (Q3, R6).
- **The detection is built on engine state, not on the spike's stamps.**
  The core knows its own parked durability waits and the log's durable
  mark; "one of them is covered" is a comparison a body can make at a
  boundary with no stamp, and it does not take the 30 to 39 % of arm B's
  pauses that served nothing (§4). It is a different detection from the
  one measured, so **the build's own A/B must repeat the p50 gain with no
  regression, or the setting stays off and the close says so**. Its arms
  are the setting off against the setting on, in one build, at this cell
  and method, with every transaction type's p50 and p99 read by arm (reps
  of one arm alone give the driver's); the close's overhead A/B, opening
  commit against closing commit at the default, cannot see the setting
  and is beside it.
- **Not built: arm C's form** (H4 refuted for it, §5), **P3 and P4 (2)**
  (nothing to reorder, §6), **P5** (S2), **P1, P1h, P2** (S0).
- **Not proposed, named for a later order**: the polls with no statement
  boundary that carry what is left of a busy destination's durable
  kick-to-resume (§6); their composition is not read.

## 9. What was cut, and the limits

- **One cell, one method.** C02 at one warehouse and 20 sessions under
  `DEV-GATED`; no `DEV-FIXED` arm (Q5 (b)). The device's state is not held
  inside a rep: rep2's first probe was refused, and the two reps' arm B
  throughput differ in sign.
- **No rep of one arm alone**, so no client-side percentile by arm: the
  p50 and p99 by arm are the server's histogram (first dispatch to end),
  and the driver's are a run's with the arms mixed (below). The driver's
  NewOrder p50 is 2.930 and 2.891 ms against the server's 1.8 ms.
- **Two of five transaction types are read by arm.** The server's
  histogram books `CALL oc_no*`, `CALL oc_pay` and an explicit `COMMIT`;
  OrderStatus, StockLevel and Delivery have no p50 or p99 by arm, and
  `bench/README.md` regresses a change on any type's. "No regression" in
  this file is of the throughput and of NewOrder's and Payment's p50 and
  p99.
- **10 s windows.** A p99 a window is resolved to ±14 to ±18 % (a `COMMIT`
  p99 to ±18 to ±35 %); a change in a p99 under that is not read. A switch
  leaks 64 kick rounds into the next window, in every direction (§1: 145
  and 226 pauses in arm A's windows, 186 and 271 of arm C's rule in arm
  B's, 58 and 55 of arm B's in arm C's).
- **64 quantities a rep are tabled (112 derived a pair), each read at a
  central 95 %**, so a few
  of the diagnostics outside the spread in one rep alone are expected by
  chance (rep2's arm B lock rows and commit spans among them). The
  headline is not of that kind: outside in both reps, 0 of 12 blocks up,
  and reached by none of the pooled set's 200,000 relabellings.
- **The spread is one between windows of one run**, not between runs, as
  at S2; the pooled set is two runs.
- **The spike's detection is instrumentation**: S0's first-wins stamps,
  claimed by a resume of their cause. 30 to 39 % of arm B's pauses serve
  nothing, and a stamp a resume claimed early leaves a later kick
  unpaused-for. A build's detection is a different one (§8).
- **No time bound was spiked** (the order's P4 (1) reads "past a bound").
  The bound here is "a kick stands"; a body that pauses after a span of
  its own poll was not run.
- **The holds read are a call's BEGIN to its commit staged**; the district
  row's and a stock row's holds, and `sys.lock_waits` by relation, were
  not read apart (H4's reading names them).
- **P3 and P4 (2) were not spiked** (§6).
- **The counters' own cost is not measured**, and every arm carries it:
  S0's stamps, the statement histogram, P4's per-poll and per-boundary
  counters and a byte published at each poll, an `access()` call or two on
  the writer's thread every 64 kick rounds. Arm A is today's body in a
  binary with counters, not the unmodified binary.
- **The pauses before a body's first statement and with rows staged for
  the reply**: the spike takes the first and refuses the second (a body's
  rows are a dispatch's locals; a pause there would lose them). A build
  owes the same refusal or the rows kept on the session.
- **The suite did not run on the spike's tree**, and H6 (no kick lost, no
  answer changed) is not read for it: both reps' four consistency checks
  pass and 0 transactions failed, which is no substitute.
- cpuidle counters were read at every boundary and are not tabled: every
  state's share is in `raw/rep1_derive.json.xz` and `raw/rep2_derive.json.xz`.

**The reps whole** (the driver's, arms mixed; a run's 360 s):

| | rep1 | rep2 |
|---|---|---|
| NOPM | 73,165 | 72,691 |
| tpm | 162,650 | 161,636 |
| failed | 0 | 0 |
| serialization aborts | 30 | 25 |
| consistency checks | 4 of 4 pass | 4 of 4 pass |

| rep | type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean |
|---|---|---|---|---|---|---|---|---|---|
| rep1 | NewOrder | 438,988 | 2.930 ms | 12.480 ms | 14.916 ms | 33.191 ms | 361.669 ms | 826.428 ms | 5.967 ms |
| rep1 | Payment | 419,638 | 3.491 ms | 14.519 ms | 17.682 ms | 33.546 ms | 365.437 ms | 680.465 ms | 7.034 ms |
| rep1 | OrderStatus | 39,061 | 0.616 ms | 3.579 ms | 11.263 ms | 22.260 ms | 119.146 ms | 524.589 ms | 2.284 ms |
| rep1 | Delivery | 39,271 | 108.949 ms | 1,203.766 ms | 1,543.790 ms | 1,919.245 ms | 2,237.161 ms | 2,287.762 ms | 387.983 ms |
| rep1 | StockLevel | 38,943 | 1.505 ms | 3.042 ms | 6.654 ms | 17.759 ms | 76.960 ms | 676.787 ms | 2.540 ms |
| rep2 | NewOrder | 436,146 | 2.891 ms | 12.445 ms | 14.903 ms | 33.376 ms | 360.850 ms | 670.295 ms | 5.952 ms |
| rep2 | Payment | 417,105 | 3.449 ms | 14.487 ms | 17.644 ms | 34.275 ms | 368.207 ms | 674.787 ms | 7.129 ms |
| rep2 | OrderStatus | 38,754 | 0.609 ms | 3.689 ms | 11.277 ms | 24.425 ms | 109.758 ms | 646.420 ms | 2.356 ms |
| rep2 | Delivery | 39,102 | 47.079 ms | 897.659 ms | 1,128.576 ms | 1,812.642 ms | 2,035.412 ms | 2,113.061 ms | 297.868 ms |
| rep2 | StockLevel | 38,706 | 1.500 ms | 2.984 ms | 6.779 ms | 17.997 ms | 93.720 ms | 499.148 ms | 2.531 ms |

The driver reports no p0 and no p25. **Against this engine's own previous
figures for the shape**, named and not compared (another binary, other
arms mixed in the window): S2's reps at the same cell and method read NOPM
71,542 and 74,466 (tpm 158,849 and 165,566), S0's one rep NOPM 71,526 (tpm
158,814). No figure here is set beside one of another method or version
line. **The smoke** (10 s + 60 s, windows of 5 s, ungated, NOPM
77,630, 0 failed) is not a reading and is in no table.
