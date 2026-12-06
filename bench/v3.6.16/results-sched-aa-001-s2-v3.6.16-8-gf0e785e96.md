# SCHED-AA-001-S2 - P5 as a spike at C02: the WAL writer kicking only a core one of whose waits became durable, against today's kick, in alternating windows of two gated reps

[refuted] P5's bar (the order's R1: its spike moves throughput, or a
transaction type's p50 or p99, outside the A/A spread, as a gain): **under
P5's rule the throughput falls**, 2,720 to 2,580 tps in rep1 (`d` -5.28 %,
outside the spread of ±3.60 %, 0 of 6 blocks up) and 2,812 to 2,675 tps in
rep2 (`d` -4.97 %, 0 of 3 blocks up, inside that rep's wider spread of
-5.31 % to +5.22 %). In rep1 NewOrder's p50 and an explicit `COMMIT`'s p50
fall outside the spread, a gain by R1's letter, which the throughput's
fall beside it makes a regression (`bench/README.md`, "What a change is
judged by"). The spike is not landed. Work order:
`instructions/v3.6.0/workorder-sched-aa-001-what-a-woken-task-waits-for.md`;
the slot's argument: `instructions/v3.6.0/sched-aa-001-s0-census.md` §4.
Raw output and the rig: `archive/sched-aa-001-s2/`. Inside this file `P5`,
`H5`, `H6`, `R1`, `R3` are the order's, arm **A** is today's kick (every
core whose count of parked durability waits is above 0) and arm **B** is
P5's (a core whose lowest waited LSN the durable mark covers).

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`** (Q5 (b), CLA's proposal, adopted under auto gate, runner run 1796517073521). No `DEV-FIXED` arm |
| Design | **Both arms in one binary, alternating in windows of 20 s inside each rep's measured window** (Q7 (b), CLA's proposal, adopted under auto gate, runner run 1796522413123; §1): blocks of four windows, `ABBA` then `BAAB`. rep1: 24 windows (6 blocks); rep2: 12 windows (3 blocks). No rep runs one arm alone |
| Version | `v3.6.16-8-gf0e785e96` on worktree `wf-sched-aa-001` (its engine code is `694c0c395`'s: the two commits since touch `bench/` and `instructions/` only), **with S0's counter spike and then P5's spike applied to a `git archive` copy of that commit** (S0's 29 edits, `archive/sched-aa-001-s0/rig/apply_spike.py`; P5's 10 edits in 3 files and one header, `archive/sched-aa-001-s2/rig/apply_p5.py`, `sched_aa_p5.hpp`), built `Release` in `~/bench-runs/sched-aa-001/s2/build-release-p5`; the measured binary is the copy `~/bench-runs/sched-aa-001/s2/bin/kds_server-p5`, sha256 `7a092d72643c2a8772d8a1df57c378e51385b032c920e829e0a0c8a15e7bfbb3`. The worktree was not modified |
| Config | `KDS-0019` (db-perf-archive), S0's cell: C02, 1 warehouse, 16 terminals and 4 delivery workers (20 sessions on 8 cores), `cores = 8`, `reactor_cpus = 0-7`, `durability = group`, `disk_queue = ring`, `checkpoint_interval_ms = 5000`, `buffer_pool_frames = 131072`, `reclaim_skip_ids = 0`, templates mixed, port 15629; the config's binary replaced through the harness's `--binary` |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; cpuidle driver `intel_idle`, governor `menu`, states POLL, C1_ACPI (exit 1 µs), C2_ACPI (exit 127 µs, residency 381 µs), C3_ACPI (exit 1,048 µs, residency 3,144 µs); server on P-cores 0-7 (the WAL writer's thread unpinned inside them), driver on CPUs 8-11, collector on 12; data and log on the host's NVMe, xfs |
| Gate | 90 s idle, then the lone-syncer probe (need 73,332 = 90 % of the rested 81,480): rep1 81,726 syncs / 6 s at 02:11:28 UTC; rep2 78,147 at 02:28:01 UTC, 2026-12-06 |
| Lock | `mlock measure`, **acquired with no wait each time**: the smoke 02:08:09 to 02:09:26 UTC, rep1 02:09:52 to 02:21:50 UTC, rep2 02:26:25 to 02:33:19 UTC. The build under `mlock build`, 02:06:41 to 02:07:19 UTC, no wait |
| Load before a rep | `/proc/loadavg` `0.59 1.23 0.82` (rep1), `0.28 1.15 1.61` (rep2); no compiler or `ctest` process. The harness's guard: clean both times (rep1 foreign CPU 0.067 cores, foreign writes 19.2 MiB; rep2 0.060 cores, 9.5 MiB), nothing discarded (`raw/rep1/host_load.json`, `raw/rep2/host_load.json`) |
| Harness | db-perf-archive `3f6307c`, runs `20261205-211128-smoke` (rep1: `--rampup 120 --measure 480`) and `20261205-212801-smoke` (rep2: `--rampup 60 --measure 240`), each `--reps 1 --idle 0 --attempts 1`, never published. Each rep's `version.txt` names `0dc3059d0`, the commit of the config's own binary, which `--binary` replaced: the measured binary is the Version row's |
| ASH | `SET ASH INTERVAL_MS 100` by the stage's sidecar at each rep's `measure_start`, so both arms of a rep are sampled at 10 Hz; `sys.ash` read once at the window's end and split by arm on its monotonic stamps. `sys.commit_wait_spans`, `sys.wait_stats` and `sys.meta` read at every window boundary (25 reads in rep1, 13 in rep2; a boundary's reads take 7.3 ms in rep1 and 8.7 ms in rep2 on the mean, 9.5 and 11.8 ms at most) |
| Watch | a 60 s watchdog over each rep (`raw/watchdog-rep1.log`, `raw/watchdog-rep2.log`); neither rep stalled |
| Budget | 20.8 of the stage's 25 minutes: the spike's build 38 s, the smoke 77 s, rep1 with its gate 718 s, rep2 with its gate 414 s. No lock wait to count. Not counted: the 351 s of wall time between them (02:06:41 to 02:33:19 UTC is 26.6 minutes), in which no build and no measurement ran; 275 s of it is rep1's derivation being read before rep2 was launched |

## 0. What S2 read

1. **P5's rule does what it was written for.** The writer's kicks fall
   from 4,350 to 2,770 a second (rep1) and the wakes that resumed and ran
   nothing from 724.4 to 0.59 a second (§3). H5's count repeats: in arm A
   32.2 % (rep1) and 33.3 % (rep2) of the writer's kicks reach a core whose
   lowest wait the mark does not cover (S0: 32.3 %).
2. **It moves nothing it was hoped to move.** `w5_resume` is 119.0 against
   116.8 µs and 107.9 against 107.8 µs, inside the spread both times.
   Server CPU a statement is inside the spread both times (874.3 against
   868.5 µs; 759.4 against 763.6 µs); the writer's thread falls from 1.44 %
   to 1.28 % of a core (§5).
3. **The driver's throughput falls about 5 %**, in every block of rep1 and
   of rep2 (0 of 9 up; the server's three rates in 8 of 9); NewOrder's p50
   falls with it (1.89 to 1.79 ms in rep1,
   outside; 1.77 to 1.74 ms in rep2, inside), and no p99 leaves the spread
   (§2). By `bench/README.md`'s reading a gain that carries a regression is
   a regression.
4. **The loss is in the commit's wait for its sync, not in its resume.**
   Under P5 the writer makes fewer device syncs a second (`d` -7.1 % and
   -8.6 %): a device sync takes longer from call to return (466.0 to
   492.1 µs; 462.0 to 494.9 µs; `d` +5.4 % and +6.9 %) and the gap between
   two syncs is longer (65.9 to 78.1 µs; 55.6 to 68.9 µs; `d` +17 % and
   +21 %). `w3_sync_wait` rises 450 and 211 µs a parked commit (§4).
5. **Why the kicks for nothing shorten the writer's cycle is not read.**
   Three candidates stand, none separated here (§5): a woken reactor's
   drain pass asking the writer again; the depth of the idle state the
   server's CPUs reach (rep2: the C2_ACPI share of idle entries 8.21 %
   against 8.65 %, 3 of 3 blocks up, inside its spread); and the CPU
   scheduler's wake path for the writer's thread and the reactors.
6. Under P5, 2.9 and 4.5 more durable resumes a second follow a block the
   1 ms timeout ended (§6). Whether any was owed a kick is not read.

## 1. The design, and the bar's statistic

**Why windows inside a rep.** R1's bar needs an A/A spread, and the stage
has 25 minutes: four gated reps of two arms at S0's length are 48 minutes.
One binary carries both arms; the arm is the presence of a flag file the
writer's thread looks for once every 64 kick rounds, and the count and the
slot are both kept in both arms, so a switch leaves each rule's fence
argument whole. The stage's sidecar switches the arm at each 20 s boundary
(a multiple of the 5 s checkpoint interval), right after it reads the
server. The load and the ramp-up run arm A.

**The arms' order.** Blocks of four windows, `ABBA` then `BAAB`: inside a
block the two arms' mean positions are equal, so a linear drift across the
window cancels in a block's B minus A.

**The statistic**, stated before rep1 ran (`rig/s2_derive.py`'s head):
for a quantity, `d` is the mean over blocks of (the block's two B windows'
mean less its two A windows' mean), in percent of the quantity's mean over
every window. **The spread it is read against** is the same statistic under
every relabelling of the windows that keeps two A and two B a block (6 to
the power of the blocks: 46,656 in rep1, 216 in rep2; the run's own
labelling is one of them), after the run's linear trend over the window
index is taken out. "Outside" is `d` outside the relabellings' central
95 %. The tables give that band as ± where its two edges agree at two
decimals and as its two edges where they do not (most of them rep2's,
of 216 relabellings); "n of m up" is the count of blocks whose B is above its A.
**`d` is in percent of the all-window mean, not of arm A's**: a percentage
this file sets beside an A-to-B pair is `d`, which is not B over A less
one (the driver's throughput in rep1: `d` -5.28 %, B over A less one
-5.14 %; the gap between two syncs: `d` +17.0 %, B over A less one
+18.5 %).

**The hypothesis and its falsifier** (R1): P5's rule raises the throughput
or lowers a type's p50 or p99 outside that spread. Falsified by every one
of them inside it, or by a throughput below it.

**A window's figures.** The driver's throughput is its `tps_1s`, the 19
whole seconds inside each window. Every other figure is the delta of two
boundary reads. **The latency by type is the server's**, not the driver's:
the driver reports percentiles a run, not a window, so the spike books each
statement's first dispatch to its end (the instant `sys.statement_stats`
books it) into a histogram of 16 buckets an octave for `CALL oc_no*`
(NewOrder), `CALL oc_pay` (Payment) and an explicit transaction's `COMMIT`.
A percentile is interpolated inside its bucket (a bucket is at most 6.25 %
wide).

**The arm switch, checked.** Every boundary's `sys.meta` shows the arm the
window before it ran; 17 switches in rep1 and 8 in rep2, as set. A switch
takes effect within 64 kick rounds: 457 of rep1's 873,936 rounds and 283 of
rep2's 444,896 ran the other arm than their window's (0.05 % and 0.06 %).

## 2. The bar: throughput, p50 and p99 by arm

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| driver's throughput (`tps_1s`) | 2,720 tps | 2,580 tps | -5.28 % | ±3.60 % | **outside**, 0 of 6 up | 2,812 tps | 2,675 tps | -4.97 % | -5.31 to +5.22 % | inside, 0 of 3 up |
| server: the three statement kinds ended | 2,695 /s | 2,576 /s | -4.53 % | ±3.76 % | **outside**, 1 of 6 up | 2,813 /s | 2,682 /s | -4.77 % | -6.27 to +6.13 % | inside, 0 of 3 up |
| server: `CALL oc_no*` (NewOrder) | 1,099 /s | 1,046 /s | -4.94 % | ±3.78 % | **outside**, 1 of 6 up | 1,143 /s | 1,093 /s | -4.52 % | -5.95 to +5.87 % | inside, 0 of 3 up |
| server: `CALL oc_pay` (Payment) | 1,165 /s | 1,114 /s | -4.49 % | ±3.93 % | **outside**, 1 of 6 up | 1,215 /s | 1,156 /s | -4.97 % | -6.46 to +6.34 % | inside, 0 of 3 up |
| NewOrder p50 | 1.89 ms | 1.79 ms | -5.35 % | ±2.87 % | **outside**, 0 of 6 up | 1.77 ms | 1.74 ms | -1.57 % | -2.46 to +2.44 % | inside, 0 of 3 up |
| NewOrder p99 | 29.81 ms | 32.16 ms | +7.57 % | -11.97 to +11.96 % | inside, 3 of 6 up | 32.06 ms | 32.68 ms | +1.91 % | -7.62 to +7.24 % | inside, 2 of 3 up |
| NewOrder mean | 4.81 ms | 5.05 ms | +4.81 % | ±5.25 % | inside, 5 of 6 up | 4.72 ms | 4.86 ms | +2.97 % | -5.58 to +5.23 % | inside, 3 of 3 up |
| Payment p50 | 3.35 ms | 3.36 ms | +0.15 % | ±1.87 % | inside, 4 of 6 up | 3.20 ms | 3.26 ms | +1.84 % | -2.74 to +2.67 % | inside, 2 of 3 up |
| Payment p99 | 33.39 ms | 35.41 ms | +5.85 % | ±10.34 % | inside, 4 of 6 up | 32.09 ms | 35.17 ms | +9.16 % | -17.58 to +17.24 % | inside, 2 of 3 up |
| Payment mean | 6.82 ms | 7.16 ms | +4.95 % | ±4.26 % | **outside**, 6 of 6 up | 6.63 ms | 7.02 ms | +5.70 % | -7.70 to +7.58 % | inside, 3 of 3 up |
| explicit `COMMIT` p50 | 0.1946 ms | 0.1842 ms | -5.53 % | ±4.28 % | **outside**, 1 of 6 up | 0.1892 ms | 0.1859 ms | -1.72 % | -3.16 to +3.11 % | inside, 0 of 3 up |
| explicit `COMMIT` p99 | 49.68 ms | 42.06 ms | -16.62 % | ±21.24 % | inside, 2 of 6 up | 34.26 ms | 38.92 ms | +12.72 % | -13.97 to +13.29 % | inside, 3 of 3 up |

Each block's `d`, in percent, with the relabellings' two-sided share at or
beyond `d`, the largest difference between two windows of one arm inside a
block (trend taken out), and the trend a window:

| quantity | rep1's six blocks | rep1 share | rep1 same-arm pair, largest | rep1 trend a window | rep2's three blocks | rep2 share | rep2 same-arm pair, largest | rep2 trend a window |
|---|---|---|---|---|---|---|---|---|
| driver's throughput | -5.31 -4.18 -6.43 -9.39 -4.21 -2.17 | 0.0013 | 9.92 % | -0.49 % | -2.49 -5.63 -6.78 | 0.1111 | 10.59 % | -0.72 % |
| server: statements ended | -5.88 -6.68 -4.29 -7.62 -3.09 +0.35 | 0.0141 | 10.70 % | -0.55 % | -3.74 -5.04 -5.53 | 0.1481 | 14.34 % | -0.86 % |
| NewOrder p50 | -7.85 -6.17 -2.87 -3.73 -5.93 -5.57 | 0.0001 | 6.86 % | +0.42 % | -3.45 -0.26 -1.00 | 0.2407 | 5.42 % | +1.05 % |

What the figures say:

- **The throughput falls under P5.** rep1 reads -5.28 % against a spread of
  ±3.60 %; rep2 reads -4.97 % with every block down, inside its own spread
  (three blocks give 216 relabellings and a band of -5.31 % to +5.22 %:
  rep2 alone resolves nothing under 5 %). Over both reps 0 of 9 blocks are
  up; if the arm changed nothing, each block's sign would be a coin's, and
  nine alike is 2 in 512 (a sign test over both reps, read after the runs
  and not §1's statistic; it treats the blocks as independent, which a
  closed loop's carry from window to window, §9, does not guarantee).
- **A single window does not show it.** Two windows of one arm inside a
  block differ by up to 9.92 % (rep1) and 10.59 % (rep2) with the trend
  taken out; the reading is the blocks', not a window's.
- **NewOrder's p50 falls with the throughput** (0 of 9 blocks up; outside
  in rep1, inside in rep2), as does an explicit `COMMIT`'s p50, while
  NewOrder's and Payment's means rise (Payment's outside in rep1, 9 of 9
  blocks up). §4 has the mechanism that fits both: under P5 more commits
  wait one sync and each sync cycle is longer.
- **No p99 leaves its spread**, and the spread of a p99 a 20 s window is
  ±7 % to ±21 %: the design resolves a p99 poorly.
- Twelve quantities are read here at 5 % each; one outside by chance among
  them is expected about once in two such tables. The throughput's four
  rows are one reading (they share their commits): the driver's is down in
  every block of both reps (0 of 9 up), the server's three rates in 8 of
  9.

## 3. The order's row: `w5_resume`, the wakes that found nothing, the kicks

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| `w5_resume` a parked commit | 119.0 µs | 116.8 µs | -1.84 % | ±3.12 % | inside, 2 of 6 up | 107.9 µs | 107.8 µs | -0.13 % | -3.62 to +3.58 % | inside, 1 of 3 up |
| the writer's kicks | 4,350 /s | 2,770 /s | -44.39 % | ±21.60 % | **outside**, 0 of 6 up | 4,587 /s | 2,866 /s | -46.20 % | -32.03 to +30.69 % | **outside**, 0 of 3 up |
| of them to a sleeping reactor | 1,961 /s | 1,138 /s | -53.10 % | ±25.90 % | **outside**, 0 of 6 up | 2,153 /s | 1,244 /s | -53.52 % | -36.61 to +35.72 % | **outside**, 0 of 3 up |
| blocks a kick alone ended | 4,144 /s | 3,218 /s | -25.17 % | ±12.27 % | **outside**, 0 of 6 up | 4,597 /s | 3,574 /s | -25.04 % | -18.62 to +18.20 % | **outside**, 0 of 3 up |
| of them, the round resumed and ran nothing (`kick_wake_nothing`) | 724.4 /s | 0.5917 /s | -199.67 % | -98.02 to +98.01 % | **outside**, 0 of 6 up | 804.4 /s | 0.4500 /s | -199.78 % | -136.47 to +136.01 % | **outside**, 0 of 3 up |
| durable stamps no resumed task claimed | 1,265 /s | 17.08 /s | -194.67 % | -95.88 to +95.87 % | **outside**, 0 of 6 up | 1,390 /s | 18.01 /s | -194.88 % | -132.53 to +131.96 % | **outside**, 0 of 3 up |
| kick to resume, durable, sleeping destination | 13.18 µs | 13.19 µs | +0.11 % | ±8.26 % | inside, 3 of 6 up | 13.87 µs | 14.27 µs | +2.84 % | -14.09 to +14.04 % | inside, 3 of 3 up |
| kick to resume, durable, busy destination | 297.2 µs | 259.1 µs | -13.71 % | ±6.89 % | **outside**, 0 of 6 up | 279.3 µs | 247.9 µs | -11.91 % | -8.33 to +8.32 % | **outside**, 0 of 3 up |
| kick to `PollReady`'s return, durable (`wake_lat`) | 10.20 µs | 11.11 µs | +8.54 % | -7.47 to +7.46 % | **outside**, 6 of 6 up | 11.57 µs | 12.18 µs | +5.16 % | -16.44 to +15.42 % | inside, 3 of 3 up |
| kick to resume, lock, sleeping destination | 6.21 µs | 6.71 µs | +7.76 % | ±4.38 % | **outside**, 6 of 6 up | 6.03 µs | 6.42 µs | +6.28 % | -5.86 to +5.80 % | **outside**, 3 of 3 up |
| kick to resume, lock, busy destination | 251.4 µs | 248.7 µs | -1.11 % | ±1.63 % | inside, 3 of 6 up | 232.6 µs | 235.9 µs | +1.42 % | -2.73 to +2.65 % | inside, 2 of 3 up |

`d` is in percent of the all-window mean, so a quantity that is near zero in
one arm reads near ±200 %.

The writer's kick rounds by arm, over each rep's window (the spike's own
counters, booked by the arm the round ran under):

| the writer's kick rounds | rep1 arm A | rep1 arm B | rep2 arm A | rep2 arm B |
|---|---|---|---|---|
| kick rounds | 452,544 | 421,392 | 231,584 | 213,312 |
| kicks sent | 1,044,062 | 664,399 | 549,063 | 343,949 |
| a core whose lowest wait the mark covers | 707,651 | 664,399 | 366,090 | 343,949 |
| of them, covered by the stream's mark alone | 1 | 0 | 1 | 0 |
| a core whose lowest wait the mark does not cover | 336,469 | 301,528 | 183,011 | 164,427 |
| a core counted and with no slot | 0 | 1 | 0 | 1 |
| a core with a slot and count 0 | 58 | 27 | 38 | 22 |
| of them, covered | 52 | 21 | 35 | 21 |
| rounds after a failed sync | 0 | 0 | 0 | 0 |

What the figures say:

- **P5's rule removes the wakes for nothing**: 724.4 to 0.59 a second in
  rep1, 804.4 to 0.45 in rep2, and the kicks a round fall from 2.31 to
  1.58 in rep1 and from 2.37 to 1.61 in rep2. In arm B a round kicks
  exactly the cores whose lowest wait is covered.
- **H5's count repeats on another rep and another binary**: in arm A
  336,469 of 1,044,062 kicks (32.2 %) and 183,011 of 549,063 (33.3 %) reach
  a core whose lowest wait the mark does not cover.
- **`w5_resume` does not move**: -1.84 % and -0.13 %, inside the spread.
  A kick for nothing does not delay the resume of a commit that became
  durable, at this cell.
- **The roll-published case, counted as the census's §4 item 7 asked**: a
  core covered by the stream's mark alone (the writer's own mark not above
  its lowest wait) was met once in 452,544 arm-A rounds of rep1 and once in
  231,584 of rep2, and never in arm B. Comparing the slot against the
  higher of the two marks costs one load; it would have decided two kicks
  in arm A's 684,128 rounds, where the count decides and the slot's rule is
  only tallied, and in arm B's 634,704 rounds it decided none.
- **The count and the slot disagree in transit only**: a core with a slot
  and count 0 in 145 rounds of 1,318,832, a counted core with no slot in 2.
  Both are the instants between the two stores of a registration or of a
  wait's end.
- **A busy destination's kick-to-resume reads shorter under P5**: 259.1 and
  247.9 µs against arm A's 297.2 and 279.3 µs (S0's rep, another binary:
  288.04 µs). Estimate: the 38 and 31 µs are the bias S0's limits named, a
  later pass's resume claiming a for-nothing kick's stamp (basis: arm B
  leaves no such stamp to claim; confidence: medium). It is `[assumed]`:
  the same figures admit another reading, that under P5 a reactor runs
  fewer rounds a second (`d` -5.7 % and -6.0 %) and takes fewer drain
  passes (§4), so a busy destination's turn ends sooner. S3 reads the busy
  figure against arm B's.
- **A sleeping reactor's wake is slower under P5**: +0.91 and +0.61 µs for
  the writer's kick, +0.50 and +0.39 µs for a lock release's (the latter
  outside the spread in both reps). §5 reads it beside the idle states.

## 4. Where the throughput goes: the writer's cycle

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| parked commits | 2,550 /s | 2,433 /s | -4.69 % | ±3.81 % | **outside**, 1 of 6 up | 2,665 /s | 2,540 /s | -4.81 % | -6.28 to +6.14 % | inside, 0 of 3 up |
| `w1_drain` | 12.56 µs | 13.79 µs | +9.34 % | -5.18 to +5.17 % | **outside**, 6 of 6 up | 10.35 µs | 11.06 µs | +6.66 % | -7.72 to +7.59 % | inside, 3 of 3 up |
| `w2_flush` | 4.60 µs | 3.03 µs | -41.29 % | ±76.93 % | inside, 5 of 6 up | 2.22 µs | 2.36 µs | +5.98 % | -5.79 to +5.62 % | **outside**, 3 of 3 up |
| `w3_sync_wait` | 2,590 µs | 3,040 µs | +15.98 % | ±9.41 % | **outside**, 6 of 6 up | 2,572 µs | 2,784 µs | +7.89 % | -10.53 to +10.48 % | inside, 3 of 3 up |
| `w4_sync` | 1,420 µs | 1,268 µs | -11.33 % | -13.22 to +13.21 % | inside, 2 of 6 up | 1,341 µs | 1,422 µs | +5.88 % | -14.30 to +13.96 % | inside, 2 of 3 up |
| the five spans together | 4,147 µs | 4,442 µs | +6.87 % | ±6.01 % | **outside**, 5 of 6 up | 4,034 µs | 4,327 µs | +7.02 % | -9.77 to +9.68 % | inside, 3 of 3 up |
| device syncs | 1,886 /s | 1,757 /s | -7.10 % | ±4.86 % | **outside**, 1 of 6 up | 1,936 /s | 1,777 /s | -8.55 % | -7.64 to +7.10 % | **outside**, 0 of 3 up |
| a device sync, call to return | 466.0 µs | 492.1 µs | +5.44 % | ±4.71 % | **outside**, 5 of 6 up | 462.0 µs | 494.9 µs | +6.89 % | -7.35 to +7.33 % | inside, 3 of 3 up |
| the share of time a device sync is in flight | 87.60 % | 86.31 % | -1.48 % | ±0.97 % | **outside**, 0 of 6 up | 89.28 % | 87.77 % | -1.70 % | -1.37 to +1.36 % | **outside**, 0 of 3 up |
| between two device syncs (the gap) | 65.90 µs | 78.12 µs | +16.97 % | ±8.76 % | **outside**, 6 of 6 up | 55.60 µs | 68.89 µs | +21.34 % | -15.21 to +15.20 % | **outside**, 3 of 3 up |
| parked commits a device sync | 1.35 | 1.39 | +2.39 % | ±1.95 % | **outside**, 5 of 6 up | 1.38 | 1.43 | +3.76 % | -2.77 to +2.74 % | **outside**, 3 of 3 up |
| `app.lock_wait` a wait | 812.0 µs | 815.0 µs | +0.36 % | ±1.72 % | inside, 4 of 6 up | 676.8 µs | 676.0 µs | -0.11 % | -2.97 to +2.88 % | inside, 1 of 3 up |
| `sched.run_queue` a wait | 11.69 µs | 12.47 µs | +6.52 % | ±5.03 % | **outside**, 6 of 6 up | 8.73 µs | 9.04 µs | +3.55 % | -8.28 to +8.19 % | inside, 1 of 3 up |

The device sync's figures are `sys.commit_wait_spans`' instance row
`device_sync` (the syncing thread's call to its return); the gap is the
window's time not inside one, a sync. Rows of a sweep over every counter
the boundary reads carry (`rig/s2_sweep.py`; 928 fields in rep1, 271 of
them outside at 5 %, where about 46 would be by chance; the sweep finds
what moved and is no bar):

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| commits that waited one sync | 568.9 /s | 635.7 /s | +11.08 % | ±6.35 % | **outside**, 6 of 6 up | 553.1 /s | 616.0 /s | +10.77 % | -8.08 to +8.07 % | **outside**, 3 of 3 up |
| two syncs | 1,925 /s | 1,755 /s | -9.24 % | ±5.35 % | **outside**, 0 of 6 up | 2,058 /s | 1,882 /s | -8.94 % | -7.96 to +7.81 % | **outside**, 0 of 3 up |
| three syncs | 55.89 /s | 42.17 /s | -27.99 % | ±13.97 % | **outside**, 0 of 6 up | 57.67 /s | 41.72 /s | -32.11 % | -22.48 to +21.13 % | **outside**, 0 of 3 up |
| drain passes with a commit pending | 40,799 /s | 38,111 /s | -6.81 % | ±3.91 % | **outside**, 0 of 6 up | 42,443 /s | 39,297 /s | -7.70 % | -5.45 to +5.36 % | **outside**, 0 of 3 up |
| drains that waited out another thread's write | 483.4 /s | 347.4 /s | -32.75 % | ±15.95 % | **outside**, 0 of 6 up | 536.2 /s | 389.9 /s | -31.60 % | -22.64 to +21.70 % | **outside**, 0 of 3 up |
| eventfd writes (`sched_wakes_sent`) | 4,360 /s | 3,397 /s | -24.85 % | ±12.10 % | **outside**, 0 of 6 up | 4,848 /s | 3,781 /s | -24.73 % | -18.37 to +18.01 % | **outside**, 0 of 3 up |
| flush writes | 2,058 /s | 2,001 /s | -2.81 % | ±3.39 % | inside, 1 of 6 up | 2,118 /s | 2,049 /s | -3.34 % | -5.90 to +5.69 % | inside, 0 of 3 up |
| commits written before their drain | 325.6 /s | 312.3 /s | -4.18 % | ±4.52 % | inside, 0 of 6 up | 341.3 /s | 318.8 /s | -6.82 % | -7.27 to +6.98 % | inside, 0 of 3 up |

What the figures say:

- **The writer's cycle is 7.4 % and 8.9 % longer under P5**: 530.2 to
  569.3 µs a device sync in rep1 (the reciprocal of 1,886 and 1,757 a
  second) and 516.5 to 562.6 µs in rep2 (1,936 and 1,777 a second). Of
  rep1's 39.0 µs the arm means put 26.1 µs in the sync itself, from call to
  return, and 12.2 µs in the gap before the next (38.3 µs: the two are
  means of each window's ratio and need not sum to the reciprocals'
  difference); of rep2's 46.1 µs, 32.9 µs and 13.3 µs (46.2 µs).
- **A parked commit's wait follows the cycle**: `w3_sync_wait` and
  `w4_sync` together are 4,011 against 4,308 µs in rep1 (+7.4 %) and 3,913
  against 4,206 µs in rep2 (+7.5 %). The five spans together rise 295 and
  293 µs.
- **Fewer syncs, each carrying more**: under P5 more commits wait one sync
  and fewer wait two or three, and a sync releases more parked commits
  (`d` +2.4 % and +3.8 %). A commit that meets a gap is served at once, which fits
  the p50s of §2 falling while the means rise.
- **The rise in the commit's wait accounts for most of the throughput.**
  Estimate: 20 sessions at 2,695 and 2,576 statements a second are 7.42 and
  7.76 ms a statement, 0.34 ms apart; the five spans' 295 µs on the 94.6 %
  of statements that park a commit is 0.28 ms of it (basis: rep1's arm
  means; a Delivery worker's statement count and the lock waits behind a
  longer commit are not separated; confidence: medium).
- **`w5_resume` is no part of it** (§3), nor is a lock's wait (`app.lock_wait`
  a wait: +0.36 % and -0.11 %, inside).
- **A reactor woken for nothing does run a drain.** Drain passes taken with
  a commit pending fall under P5 (`d` -6.8 % and -7.7 %), and drains that
  found another thread's log write in flight fall by more than a quarter
  (`d` -33 % and -32 %). That is what §5's
  first candidate rests on.

## 5. Server CPU, the idle states, and the candidate causes

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| server CPU (`/proc`, every thread) | 2.35 cores | 2.23 cores | -5.04 % | ±3.84 % | **outside**, 0 of 6 up | 2.13 cores | 2.05 cores | -4.14 % | -5.89 to +5.83 % | inside, 0 of 3 up |
| `cpu.on_cpu` (`sys.wait_stats`) | 2.58 cores | 2.45 cores | -5.40 % | ±4.16 % | **outside**, 1 of 6 up | 2.35 cores | 2.25 cores | -4.49 % | -6.27 to +5.76 % | inside, 0 of 3 up |
| server CPU a statement ended | 874.3 µs | 868.5 µs | -0.67 % | ±1.59 % | inside, 2 of 6 up | 759.4 µs | 763.6 µs | +0.55 % | -1.52 to +1.49 % | inside, 3 of 3 up |
| the WAL writer's thread | 1.44 % of a core | 1.28 % of a core | -12.27 % | ±7.14 % | **outside**, 1 of 6 up | 1.50 % of a core | 1.33 % of a core | -12.07 % | -10.64 to +10.57 % | **outside**, 0 of 3 up |
| the reactors' idle share (the spike's blocks) | 64.13 % | 66.22 % | +3.20 % | ±2.23 % | **outside**, 6 of 6 up | 67.30 % | 68.66 % | +2.00 % | -2.93 to +2.59 % | inside, 3 of 3 up |
| idle entries, CPUs 0-7 | - | - | - | - | - | 102,314 /s | 97,643 /s | -4.67 % | -5.79 to +5.45 % | inside, 0 of 3 up |
| share of idle entries: POLL | - | - | - | - | - | 19.55 % | 19.49 % | -0.29 % | -2.63 to +2.55 % | inside, 2 of 3 up |
| share of idle entries: C1_ACPI | - | - | - | - | - | 70.11 % | 69.67 % | -0.62 % | -0.80 to +0.71 % | inside, 0 of 3 up |
| share of idle entries: C2_ACPI | - | - | - | - | - | 8.21 % | 8.65 % | +5.29 % | -5.63 to +5.57 % | inside, 3 of 3 up |
| share of idle entries: C3_ACPI | - | - | - | - | - | 2.13 % | 2.18 % | +2.14 % | -7.67 to +7.14 % | inside, 2 of 3 up |
| time in C1_ACPI, a CPU | - | - | - | - | - | 32.94 % | 32.21 % | -2.26 % | -2.10 to +2.04 % | **outside**, 0 of 3 up |
| time in C2_ACPI, a CPU | - | - | - | - | - | 35.03 % | 37.00 % | +5.48 % | -6.83 to +6.68 % | inside, 3 of 3 up |
| time in C3_ACPI, a CPU | - | - | - | - | - | 0.5234 % | 0.5072 % | -3.14 % | -18.14 to +16.10 % | inside, 1 of 3 up |
| exit latency an idle entry (estimate) | - | - | - | - | - | 33.46 µs | 34.51 µs | +3.07 % | -4.54 to +4.43 % | inside, 3 of 3 up |
| the writer thread's voluntary switches | - | - | - | - | - | 4,299 /s | 4,040 /s | -6.22 % | -6.74 to +6.29 % | inside, 0 of 3 up |

The cpuidle counters are `/sys/devices/system/cpu/cpu{0..7}/cpuidle/state*`,
read at every boundary of rep2 only (rep1's sidecar did not read them).
"Exit latency an idle entry" is each state's entries times its `latency`
file, over all entries: an estimate of what a wake pays, not a measurement.
The writer's thread ran on every one of the eight CPUs in both arms (its
last CPU sampled every 50 ms in rep2: 20.1 % of samples on CPU 0 in arm A
and 18.7 % in arm B, no CPU under 7.7 %).

What the figures say:

- **What P5 saves in CPU is not resolvable a statement.** Server CPU a
  statement is 874.3 against 868.5 µs and 759.4 against 763.6 µs, inside
  ±1.6 % both times; the server's CPU falls with its throughput. The one
  saving that leaves the spread is the writer's own thread, 0.17 % of a
  core both times (fewer eventfd writes). The record's reading of this
  lever as CPU-only was right about the size, and the CPU is too small to
  read.
- **The cause of the longer cycle is not read. Three candidates, each
  `[assumed]`, none separated by these reps:**
  1. **The drain's pump.** A reactor woken for nothing whose commit is
     still parked takes a drain pass (`src/wal/manager.cpp:806`), which
     flushes the instance's ring and asks the writer again with the new
     flushed point (`:271-295`). In arm A a round kicks 0.74 (rep1) and
     0.79 (rep2) cores for nothing, each of which may take that pass, so
     the writer's next target is fresh and its next sync starts sooner and
     carries less. It fits the shorter gap, the smaller
     and shorter syncs and the drain counts of §4. It does not say why a
     wait already asked for, which is every parked commit's
     (`[source-read]` its own core's drain asks before the reactor blocks),
     should need a second ask.
  2. **The depth of the idle state.** The writer's thread is unpinned on
     the reactors' CPUs and sleeps through each sync; its wake at the
     sync's return, and its wake at the next ask, pay the exit latency of
     the state its CPU reached, and C2_ACPI's is 127 µs. With 724 fewer
     wakes a second the CPUs idle longer (the idle share rises 2.1 and 1.4
     points). rep2 reads the direction this predicts and does not resolve
     it: the C2 share of idle entries 8.21 % against 8.65 % and the time in
     C2 35.0 % against 37.0 %, each 3 of 3 blocks up and each inside its
     spread; a sleeping reactor's own wake is 0.4 to 0.9 µs slower (§3).
     An entry's estimated exit latency rises 1.05 µs over all eight CPUs,
     against the 33 µs the sync itself gained; which CPU the writer slept
     on at each sync is not read.
  3. **The CPU scheduler's wake path.** The host runs `scx_bpfland -m
     auto`, and the writer's thread shares the reactors' eight CPUs
     unpinned. How soon a woken thread runs, and where it is placed, may
     differ with 724 fewer wakes a second, apart from how deep the CPUs
     idle. What bears on it: a sleeping reactor's wake from a lock release
     is slower under P5 and outside the spread in both reps (+0.50 and
     +0.39 µs, §3) while every idle state's share of entries is inside its
     own; `sched.run_queue` a wait is +6.5 % (outside) and +3.6 %
     (inside); the writer's voluntary switches fall 6.2 % (inside).
     Nothing read here tells it from candidate 2.
- **What would separate them** `[design]`: an arm with P5's rule and the
  writer asking itself (reading the stream's flushed point after a pass)
  restores the cycle under candidate 1 and not under 2 or 3; an arm with
  P5's rule and C2_ACPI held off for the server's CPUs restores it under 2
  alone; an arm with P5's rule and the writer's thread pinned to a CPU of
  its own, or a rep under the kernel's default scheduler, bears on 3. The
  second and the last are the host's settings (the order's §6 leaves the
  host's cpuidle policy to HOST-AA-001). No such arm was run.
- **H3's premise is no longer unread** (S1's void left the idle state's
  depth unread): at this cell 8.2 % of idle entries on the server's CPUs
  are C2_ACPI's and 2.1 % C3_ACPI's, and the CPUs spend 35 % of the window
  in C2. H3's refuter is C2 entries under a twentieth of idle entries in
  arm A: 8.21 % is above it. P2 was dropped on H1's wake latency, which
  these figures do not change (a sleeping reactor's kick-to-resume is
  13.2 µs and 6.2 µs here); whether a ceiling under a millisecond would
  keep the CPUs out of C2 is not read.

## 6. Resumes after a block the timeout ended (bears on R3 and H6)

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| durable resumes after a block the timeout ended | 3.00 /s | 5.90 /s | +65.30 % | ±35.57 % | **outside**, 6 of 6 up | 2.20 /s | 6.66 /s | +100.77 % | -67.15 to +66.34 % | **outside**, 3 of 3 up |
| lock resumes after a block the timeout ended, a window | 39.58 | 40.42 | +2.08 % | ±15.37 % | inside, 4 of 6 up | 40.50 | 42.00 | +3.64 % | -23.89 to +23.46 % | inside, 2 of 3 up |

Over rep1's window 719 durable resumes in arm A's twelve windows and 1,416
in arm B's followed a block the 1 ms timeout ended; in rep2, 263 and 799.
Of 583,988 and 304,750 parked commits in arm B that is 0.24 % and 0.26 %.

- **Whether any of them was owed a kick is not read**, and the spike has
  no counter that would say. By the census's §4 none is: the argument
  holds for the code as spiked (the slot's store precedes
  `EnterDurableWait`'s fence, the writer reads both marks and then the slot
  after its own). What also counts here, and rises under P5 without any
  kick lost: a block that reaches its timeout an instant before the
  covering pass's kick lands, which arm A's kicks for nothing make rare by
  ending a waiting core's blocks at every pass.
- **At most it is a stall of one block**: 2.9 and 4.5 resumes a second,
  each waiting 1 ms at most, is under 5 ms a second across 20 sessions; it
  is not the throughput of §2.
- A build of P5 would owe R3 a counter that separates the two cases (a
  resume whose covering pass ended before its block began to end), and
  EN's cells with a seeded kick delay, before it could be called safe.
  No build is proposed.

## 7. Waits (last run)

rep2 is the cell's last run; rep1's are beside it. Both ran the sampler at
10 Hz from `measure_start`. `sys.wait_stats`, the NULL-core total rows,
summed over each arm's windows ("tasks" is the time over the arm's seconds:
for `cpu.on_cpu` the cores busy, for the rest the tasks waiting on
average):

| rep | event | arm A count | arm A time | arm A tasks | arm A mean | arm B count | arm B time | arm B tasks | arm B mean |
|---|---|---|---|---|---|---|---|---|---|
| rep2 | commit.wal_flush | 318,928 | 1,277.1 s | 10.65 | 4,004.2 µs | 304,747 | 1,314.0 s | 10.95 | 4,311.6 µs |
| rep2 | idle.background | 2,538 | 965.6 s | 8.05 | - | 2,463 | 954.3 s | 7.95 | - |
| rep2 | app.lock_wait | 719,872 | 486.2 s | 4.06 | 675.5 µs | 687,551 | 463.4 s | 3.86 | 674.0 µs |
| rep2 | cpu.on_cpu | - | 281.8 s | 2.35 | - | - | 269.6 s | 2.25 | - |
| rep2 | sched.run_queue | 4,258,733 | 37.2 s | 0.31 | 8.7 µs | 4,109,922 | 37.1 s | 0.31 | 9.0 µs |
| rep2 | sysio.wal_write | 2,007 | 15.5 s | 0.13 | 7,711.5 µs | 1,964 | 18.3 s | 0.15 | 9,310.1 µs |
| rep2 | sysio.checkpoint | 6,853 | 6.6 s | 0.06 | 964.8 µs | 6,874 | 7.6 s | 0.06 | 1,100.4 µs |
| rep2 | io.page_read | 2,675 | 0.4 s | 0.00 | 137.2 µs | 1,972 | 0.6 s | 0.00 | 294.6 µs |
| rep1 | commit.wal_flush | 612,052 | 2,524.8 s | 10.52 | 4,125.1 µs | 584,006 | 2,585.9 s | 10.78 | 4,427.8 µs |
| rep1 | idle.background | 5,328 | 1,923.2 s | 8.01 | - | 5,236 | 1,922.0 s | 8.01 | - |
| rep1 | app.lock_wait | 1,335,052 | 1,077.6 s | 4.49 | 807.2 µs | 1,279,476 | 1,037.3 s | 4.32 | 810.7 µs |
| rep1 | cpu.on_cpu | - | 620.3 s | 2.58 | - | - | 587.7 s | 2.45 | - |
| rep1 | sched.run_queue | 8,704,816 | 101.6 s | 0.42 | 11.7 µs | 8,415,283 | 105.3 s | 0.44 | 12.5 µs |
| rep1 | sysio.wal_write | 4,130 | 33.7 s | 0.14 | 8,162.7 µs | 3,933 | 37.4 s | 0.16 | 9,516.9 µs |
| rep1 | sysio.checkpoint | 14,158 | 15.1 s | 0.06 | 1,068.0 µs | 13,931 | 14.3 s | 0.06 | 1,025.5 µs |
| rep1 | io.page_read | 5,189 | 1.5 s | 0.01 | 284.1 µs | 5,121 | 1.0 s | 0.00 | 204.1 µs |

An arm's seconds: 119.9 (A) and 120.0 (B) in rep2, 240.0 and 240.0 in rep1.

`sys.ash` at 10 Hz, each sample put in the window whose boundaries hold its
stamp (the sampler never shows ON_CPU, CPU reads as RUNNABLE, and
`idle.client` is never sampled). rep2: 43,752 rows read, 1,146 of them
before the window; 21,245 samples in arm A and 21,361 in arm B, 7 and 20 of
them `late`; `ash_busy` 0, `ash_dropped` 0. rep1: 90,575 rows, 2,242 before
the window; 44,114 and 44,219 samples, 53 and 75 `late`; `ash_busy` 0,
`ash_dropped` 0.

| rep | state | event | class | kind | arm A | arm A share | arm B | arm B share |
|---|---|---|---|---|---|---|---|---|
| rep2 | WAITING | commit.wal_flush | Commit | session | 14,161 samples | 66.66 % | 14,612 samples | 68.41 % |
| rep2 | WAITING | app.lock_wait | Application | session | 5,099 samples | 24.00 % | 4,771 samples | 22.34 % |
| rep2 | RUNNABLE | cpu.on_cpu | CPU | session | 1,746 samples | 8.22 % | 1,703 samples | 7.97 % |
| rep2 | WAITING | sysio.wal_write | System I/O | background | 151 samples | 0.71 % | 173 samples | 0.81 % |
| rep2 | WAITING | sysio.checkpoint | System I/O | background | 82 samples | 0.39 % | 87 samples | 0.41 % |
| rep2 | RUNNABLE | cpu.on_cpu | CPU | background | 3 samples | 0.01 % | 14 samples | 0.07 % |
| rep2 | WAITING | io.page_read | User I/O | session | 2 samples | 0.01 % | 1 samples | 0.00 % |
| rep2 | WAITING | sysio.wal_roll | System I/O | background | 1 samples | 0.00 % | 0 samples | 0.00 % |
| rep1 | WAITING | commit.wal_flush | Commit | session | 27,837 samples | 63.10 % | 28,569 samples | 64.61 % |
| rep1 | WAITING | app.lock_wait | Application | session | 11,358 samples | 25.75 % | 10,738 samples | 24.28 % |
| rep1 | RUNNABLE | cpu.on_cpu | CPU | session | 4,391 samples | 9.95 % | 4,351 samples | 9.84 % |
| rep1 | WAITING | sysio.wal_write | System I/O | background | 314 samples | 0.71 % | 357 samples | 0.81 % |
| rep1 | WAITING | sysio.checkpoint | System I/O | background | 193 samples | 0.44 % | 171 samples | 0.39 % |
| rep1 | RUNNABLE | cpu.on_cpu | CPU | background | 15 samples | 0.03 % | 20 samples | 0.05 % |
| rep1 | WAITING | io.page_read | User I/O | session | 5 samples | 0.01 % | 12 samples | 0.03 % |
| rep1 | WAITING | sysio.wal_roll | System I/O | background | 1 samples | 0.00 % | 1 samples | 0.00 % |

**What the waits say**: under P5 a session is found waiting on its commit's
flush more often (63.1 % to 64.6 % of samples, 66.7 % to 68.4 %) and on a
lock less; the exact rows agree (a `commit.wal_flush` wait is 303 and
307 µs longer, a lock wait's length unchanged). The cell is bound by the
commit's wait in both arms, and P5 lengthens it. The samples by core,
`sys.wait_histogram` and `sys.lock_waits` are not tabled (the raw ASH rows
are `raw/side-rep1/end_ash.txt.xz` and `raw/side-rep2/end_ash.txt.xz`;
`sys.lock_waits`' ring was read and not kept).

## 8. The reps whole

Each rep's driver figures mix the two arms and are **no reading of either**;
they are here as the runs' record. The archive's consistency checks
(TPC-C 3.3.2, conditions 1 to 4) pass on both. The driver records no p0 or
p25.

rep1, 120 s + 480 s: NOPM 71,542; tpm 158,849; failed 0; aborts:
serialization 29, others 0. rep2, 60 s + 240 s: NOPM 74,466; tpm 165,566;
failed 0; aborts: serialization 26, others 0.

| rep | type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean | rt90 |
|---|---|---|---|---|---|---|---|---|---|---|
| rep1 | delivery | 50,141 commits | 554.31 ms | 6,887.92 ms | 8,773.62 ms | 10,370.73 ms | 11,326.68 ms | 11,421.14 ms | 1,746.41 ms | pass |
| rep1 | new_order | 572,332 commits | 3.05 ms | 12.44 ms | 14.56 ms | 33.19 ms | 363.77 ms | 1,048.64 ms | 6.12 ms | pass |
| rep1 | order_status | 50,674 commits | 0.71 ms | 4.60 ms | 11.37 ms | 22.90 ms | 120.99 ms | 871.98 ms | 2.55 ms | pass |
| rep1 | payment | 546,776 commits | 3.53 ms | 14.35 ms | 17.46 ms | 33.51 ms | 370.94 ms | 1,048.59 ms | 7.16 ms | pass |
| rep1 | stock_level | 50,866 commits | 1.57 ms | 3.16 ms | 10.05 ms | 20.95 ms | 87.16 ms | 671.03 ms | 2.59 ms | pass |
| rep2 | delivery | 26,862 commits | 30.56 ms | 617.62 ms | 991.70 ms | 1,488.26 ms | 1,777.07 ms | 1,827.06 ms | 203.70 ms | pass |
| rep2 | new_order | 297,865 commits | 2.79 ms | 12.27 ms | 14.62 ms | 33.70 ms | 368.60 ms | 709.68 ms | 5.83 ms | pass |
| rep2 | order_status | 26,507 commits | 0.53 ms | 3.43 ms | 11.20 ms | 22.91 ms | 79.18 ms | 449.52 ms | 2.12 ms | pass |
| rep2 | payment | 284,387 commits | 3.39 ms | 14.36 ms | 17.32 ms | 33.66 ms | 374.79 ms | 707.04 ms | 6.96 ms | pass |
| rep2 | stock_level | 26,641 commits | 1.43 ms | 2.86 ms | 5.98 ms | 17.18 ms | 79.41 ms | 448.17 ms | 2.38 ms | pass |

**The throughput fell across the window again**: rep1's `tps_1s` by minute
reads 2,790, 2,752, 2,734, 2,656, 2,613, 2,580, 2,608 and 2,447 tps, the
last minute 12.3 % under the first (S0's rep: 10.8 %); rep2's 2,870, 2,823,
2,704 and 2,641. The statistic takes a linear trend out (-0.49 % and
-0.72 % a window for the driver's throughput) and each block balances its
arms against it.

Beside S0's rep (`results-sched-aa-001-s0-v3.6.16-6-g694c0c395.md`), cited
and not compared (another binary, a window of one arm): S0's NOPM 71,526
and `w5_resume` 116.5 µs; rep1's 71,542 over both arms and 119.0 µs in
arm A.

## 9. What was cut, and what limits a reading

Cut to the stage's 25 minutes:

- no rep of one arm alone, so **no client-side percentile by arm**: the
  latency by type is the server's (first dispatch to the statement's end,
  the socket's time outside it), for NewOrder, Payment and an explicit
  `COMMIT`; Delivery, OrderStatus and StockLevel are not read by arm beyond
  that `COMMIT`;
- rep2 at half length (60 s + 240 s, three blocks), run to repeat the
  direction and to read cpuidle; its spread is wide by construction;
- no arm that separates §5's three candidates;
- no `DEV-FIXED` arm (Q5 (b));
- cpuidle read in rep2 only; `sys.wait_histogram` not read.

Limits:

- **One cell, one binary, two reps on one evening.** C02 at eight cores
  with 20 sessions; a cell with another load on the writer or more sessions
  a core is not read.
- **The arms share a run.** A window begins with the commits the arm before
  it left parked, and a closed loop carries a window's state into the next;
  the design balances that between the arms and does not remove it. A
  window's first seconds are not dropped. Under 0.06 % of kick rounds ran
  the other arm than their window's.
- **The spread is the relabellings'**, CLA's design for this stage (§1),
  not a spread between reps: it reads how far windows of one rep differ
  when the label carries no arm. It is not a figure to set beside another
  results file's A/A spread.
- **The counters' own cost is not measured**, and both arms carry it: S0's
  stamps, the statement histogram, an `access()` call on the writer's
  thread once every 64 kick rounds. Arm A here is today's rule in a binary
  with counters, not the unmodified binary.
- **The latency histogram's percentile is interpolated** inside a bucket at
  most 6.25 % wide; a mean is exact.
- rep1's sidecar ran unpinned and rep2's on CPU 13; each read the server
  three times a boundary (7.3 and 8.7 ms on the mean) in both arms alike.
- §6's count holds every durable resume after a timeout-ended block, owed a
  kick or not; S0's limits on the stamps (first-wins, matched by cause)
  stand for §3's timings.
- `[assumed]` §5's three candidates and §3's reading of the busy
  destination's shorter kick-to-resume; `[source-read]` at `f0e785e96` only the
  drain's ask (`src/wal/manager.cpp:271-295`, `:806`) and the writer's pass
  (`src/wal/writer.cpp:99-175`).
- The suite ran on the unmodified tree at `694c0c395` (S0's entry: 0 failed
  of 6,011) and no build input has changed since. The spike's tree ran no
  suite; it is not landed.
