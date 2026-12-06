# SCHED-AA-002-S3 - `call_yields_to_durable_commit`, off against on, in alternating windows of one gated rep (Q6 (b))

[measured] **H7 holds as read: NewOrder's (`CALL`) p50 falls 8.60 %, outside the
spread, and no transaction type's p50 or p99 moves the other way outside
its spread; the driver's throughput reads `d` -2.57 %, inside a spread
of ±3.35 %, which meets R8.** The setting off (arm A) against on (arm B),
one gated rep, 10 blocks of four 20 s windows:

- NewOrder (`CALL`) server p50: 1.856 to 1.703 ms, `d` -8.60 %, outside
  ±3.47 %, 0 of 10 blocks up (SCHED-AA-001-S3's spike: -7.19 % pooled);
- `COMMIT` server p50: `d` -4.35 %, outside ±3.42 %;
- driver throughput: 2,664 to 2,597 tx/s, `d` -2.57 %, inside ±3.35 %,
  3 of 10 blocks up. The server's count reads -3.18 %, inside ±3.32 %,
  2 of 10 blocks up;
- the setting turns 381 times a second under on and 0.17 under off.

**No throughput change is read, and the `d` leans down.** The reading
resolves by R8's letter: its half-width is at or under 3.6 %, and the
`d` is inside it. Three of the five
types' per-second counts (Payment, StockLevel, the explicit NewOrder) fall
just outside their own spreads. NewOrder's p99 is up in 9 of 10 blocks,
inside its spread. Under the bar (`bench/README.md`, "What a change is
judged by"), the one gain read is a p50, and nothing reads as a
regression.

**"Throughput" in H7 is read as the instance's total, not each type's
rate**: Payment's, StockLevel's and the explicit NewOrder's rates fall
outside their spreads by under 0.5 point, and under a per-type reading
H7 would be refuted. Reading it as the total (H7's refutation column says
"the throughput", singular) is CLA's proposal, adopted under auto gate
(runner run 1796538826662), and is recorded in the order's Q4 mark.

Work order:
`instructions/v3.6.0/workorder-sched-aa-002-what-the-writers-kicks-for-nothing-carry.md`.
Raw output and the rig: `archive/sched-aa-002-s3/`. Inside this file `H7`,
`Q4`, `Q6`, `R1` and `R8` are the order's. **Arm labels in the
derivation's output**: windows labelled `A` ran the setting off (no flag
file) and those labelled `B` ran it on (`yield.on`).

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`**. Q1 (a), CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| Design | Q6 (b), CLA's proposal, adopted under auto gate (runner run 1796534707392). **Both arms in one binary**: `call_yields_to_durable_commit` is read from a flag file that each core polls. The arms alternate in 20 s windows in blocks of four (`ABBA`, then `BAAB`). 40 windows, 10 blocks. `d` is the mean over blocks of on less off, in percent of the all-window mean. The spread is the central 95 % of 200,000 seeded relabellings that keep two of each arm in each block, with the linear trend removed (`rig/s3_derive.py`, S1's statistic). **What is measured is the build plus the switch**, not the build as it boots with the key set. The percentiles are the server's: Q6 (b)'s stated cost |
| Version | `v3.6.17-16-g6ba92e15c` on worktree `wf-sched-aa-002`. A `git archive` copy of `6ba92e15c` with the spike layers SCHED-AA-001-S0 (counters), SCHED-AA-001-S2 (P5, with SCHED-AA-002-S0's H6 counter), SCHED-AA-002-S1 (the self-ask) and this stage's (`rig/apply_s3.py`, `rig/sched_aa_s3.hpp`). Neither P5's flag nor S1's was set, so both arms ran today's kick and no self-ask. Binary `kds_server-s3`, sha256 `45284dc8…` (`raw/kds_server-s3.sha256`), built `Release`. The worktree's engine code was not modified (R1). The harness's `raw/rep1/version.txt` names the harness's own checkout, not the binary's source |
| Config | `KDS-0019` (db-perf-archive), as S0 and S1: C02, 1 warehouse, 20 sessions on 8 cores, `--templates mixed` (NewOrder and Payment as `CALL`s; OrderStatus, Delivery, StockLevel and a 15-line NewOrder as explicit transactions), `durability = group`, `disk_queue = ring`, port 15629, the binary replaced through `--binary`. The key is absent from the configuration, so the boot value is off |
| Host | ICR-01, `scx_bpfland -m auto`. Server on CPUs 0-7, driver on 8-11, collector on 12, sidecar on 13 |
| Gate | 90 s idle, then the lone-syncer probe, admitted at 73,332. Try 1 read 64,804 and try 2 read 69,876. Try 3 read 80,882 at 06:42:02 UTC and was admitted |
| Lock | `mlock measure` 06:38:14 to 06:56:45 UTC, no wait. Build under `mlock build` 06:37:18 to 06:37:55 UTC (37 s), no wait |
| Harness | db-perf-archive run `20261206-014202-smoke`, `--rampup 40 --measure 800`, harness exit 0, NOPM 71,395, 60 serialization aborts, 0 failed. The four consistency checks pass (`raw/rep1/checks.json`) |
| ASH | `SET ASH INTERVAL_MS 100` at `measure_start`. `sys.ash` read at the end and split by arm (§3): 148,748 rows, 732 outside a window |
| Watch | 60 s watchdog over the rep (`raw/watchdog-rep1.log`), no stall |
| Budget | **19.1 of the stage's 25 minutes** (19.5 wall, build start to rep end, the 19 s between the build and the lock included): the build 37 s; the rep with its gate 1,111 s, of which the gate's three tries took 228 s. No lock wait |

## 1. The spike

`rig/sched_aa_s3.hpp` and `rig/apply_s3.py`, never landed (R1):

- **The switch.** At the head of every statement (`BeginStatement`, on
  both dispatch paths), each core looks for `yield.on` once 20 ms have
  passed since its last look, and it sets its dispatcher's
  `call_yields_to_durable_commit_` to the answer. A commit's park records
  the value it read when it was constructed (`ParkedCommit::named_`). A
  switch during a park therefore leaves `parked_commits_` whole.
- **Verified**:
  - 232 per-core switches, which is 29 arm changes times 8 cores;
  - `yield_on_cores` read 0 or 8 at every boundary, matching the arm of
    the window that ended (`raw/rep1_derive.json`,
    `yield_on_cores_by_boundary`);
  - 0.17 yields a second leaked into the off windows. The core sees a
    switch up to 20 ms after the flag file changes, and the sidecar sets
    the arm after it reads the boundary.
- **The histograms of the explicit transactions.** Each is timed from its
  `BEGIN`'s first dispatch to its `COMMIT` or `ROLLBACK` end, on its
  core, keyed by session. Its type is the first statement inside it that
  names one. Results: 0 untyped, 0 orphan ends, 0 overflow. The two `CALL`
  types and `COMMIT` keep S0's histograms.

## 2. The readings, off (A) against on (B)

Means of each arm's 20 windows. Server-side latencies are in µs.
Throughput, p50 and p99 are the bar's quantities.

| quantity | off | on | `d` | spread | | blocks up |
|---|---|---|---|---|---|---|
| throughput, driver (tx/s) | 2,664 | 2,597 | -2.57 % | ±3.35 % | inside | 3 of 10 |
| throughput, server (tx/s) | 2,664 | 2,581 | -3.18 % | ±3.32 % | inside | 2 of 10 |
| NewOrder (`CALL`) p50 | 1,856 | 1,703 | **-8.60 %** | ±3.47 % | **outside** | 0 of 10 |
| NewOrder (`CALL`) p99 | 29,255 | 31,569 | +7.61 % | ±8.25 % | inside | 9 of 10 |
| NewOrder (`CALL`) mean | 4,836 | 4,987 | +3.07 % | ±4.11 % | inside | 8 of 10 |
| Payment (`CALL`) p50 | 3,358 | 3,350 | -0.23 % | ±2.00 % | inside | 6 of 10 |
| Payment (`CALL`) p99 | 32,878 | 34,221 | +4.00 % | ±6.30 % | inside | 8 of 10 |
| OrderStatus p50 | 694 | 671 | -3.43 % | ±4.21 % | inside | 3 of 10 |
| OrderStatus p99 | 24,150 | 25,427 | +5.15 % | ±13.1 % | inside | 7 of 10 |
| Delivery p50 | 28,173 | 27,451 | -2.60 % | ±2.85 % | inside | 3 of 10 |
| Delivery p99 | 297,655 | 310,285 | +4.15 % | ±7.76 % | inside | 6 of 10 |
| StockLevel p50 | 1,524 | 1,514 | -0.62 % | ±1.25 % | inside | 2 of 10 |
| StockLevel p99 | 18,547 | 19,601 | +5.53 % | ±13.9 % | inside | 6 of 10 |
| NewOrder explicit (15 lines) p50 | 5,025 | 4,967 | -1.16 % | ±2.95 % | inside | 5 of 10 |
| NewOrder explicit p99 | 34,721 | 36,198 | +4.17 % | ±10.7 % | inside | 4 of 10 |
| `COMMIT` p50 | 185 | 177 | **-4.35 %** | ±3.42 % | **outside** | 2 of 10 |
| `COMMIT` p99 | 42,223 | 41,659 | -1.34 % | ±8.47 % | inside | 5 of 10 |
| the setting's turns a second | 0.17 | 381.2 | | | outside | 10 of 10 |
| a commit's sync wait (`w3_sync_wait`) | 2,669 | 2,879 | +7.56 % | ±7.21 % | outside | 9 of 10 |
| a commit's resume (`w5_resume`) | 116.9 | 47.9 | -83.7 % | ±31 % | outside | 0 of 10 |
| a commit's wait, `w1` to `w5` | 4,190 | 4,344 | +3.61 % | ±5.54 % | inside | 8 of 10 |
| a run-queue wait, mean | 12.8 | 14.2 | +10.9 % | ±5.3 % | outside | 10 of 10 |
| server CPU (cores) | 2.37 | 2.29 | -3.66 % | ±3.57 % | outside | 2 of 10 |
| server CPU a transaction (µs) | 894.8 | 890.8 | -0.46 % | ±1.88 % | inside | 5 of 10 |
| device syncs a second | 1,875 | 1,823 | -2.80 % | ±3.16 % | inside | 2 of 10 |

**Per type, a second** (`*_per_s`): Payment -3.65 % (outside ±3.54 %),
StockLevel -3.97 % (outside ±3.51 %), explicit NewOrder -3.19 % (outside
±3.10 %), NewOrder `CALL` -2.98 %, OrderStatus -3.25 % (both inside),
Delivery +0.99 % (inside). The mix is the driver's, so the per-type
counts move with the total. Three of them leave their spreads by under
0.5 point, in the same direction as the total's `d`; their spreads
(±3.10 % to ±3.54 %) are no wider than the total's.

**Refused attempts** (the review's B1, §4): NewOrder `CALL` refusals a
window 226.6 off and 212.4 on (`d` -6.49 %, outside ±5.31 %). Payment 1.7
and 1.1, explicit NewOrder 20.2 and 20.1. OrderStatus, Delivery and
StockLevel: none. A refused attempt is not in the histograms. The arm with
more refusals (off) therefore leaves out more attempt time, so B1 does
not make on's NewOrder p50 gain larger.

**The reading, by H7.** NewOrder's p50 is below off's, outside the spread
(the gain SCHED-AA-001-S3's spike read, repeated by the build: -8.60 %
against -7.19 %). No type's p50 or p99 moves the other way outside the
spread: of the 12 p50 and p99 quantities of the five types, every one is
inside its spread except NewOrder's p50. The throughput is inside, at a
resolution R8 accepts. **H7 holds as read.** Three facts stand beside it
and are not hidden by "holds":
- the throughput's direction is down (2 and 3 of 10 blocks up);
- NewOrder's p99 is up in 9 of 10 blocks;
- the mean run-queue wait rises 1.5 µs (+10.9 %, outside). `[assumed]`
  The setting gives the parked commit a turn, and the other tasks queue
  behind it; nothing in the run reads that order.

## 3. Waits, by arm (the last run of the cell, R6)

`sys.wait_stats`, the instance's sum of each arm's 400 s:

| event | off: count / total s | on: count / total s |
|---|---|---|
| `commit.wal_flush` | 1,006,913 / 4,190.4 | 976,138 / 4,220.4 |
| `app.lock_wait` | 2,191,008 / 1,834.3 | 2,136,161 / 1,766.1 |
| `cpu.on_cpu` | - / 1,024.4 | - / 994.6 |
| `sched.run_queue` | 14,204,049 / 180.9 | 14,131,481 / 200.6 |
| `sysio.wal_write` | 6,536 / 57.5 | 6,668 / 56.7 |

ASH (100 ms, the sessions' samples):

| state and event | off | on |
|---|---|---|
| WAITING `commit.wal_flush` | 46,697 | 46,701 |
| WAITING `app.lock_wait` | 19,045 | 18,160 |
| RUNNABLE `cpu.on_cpu` | 7,211 | 8,228 |

Under on, sessions wait 3.7 % less time on row locks in sum (1,766
against 1,834 s). Per wait it does not move: the mean lock wait reads
-0.94 % (inside ±2.02 %) and lock waits a second -2.58 % (inside
±4.24 %), about the throughput's own fall. `[assumed]` That a `CALL`
yielding to a durable commit lets that commit release its rows sooner is
the setting's purpose; this run does not read it, and the length a call
holds its rows (S3's row) was not measured. More of the time is spent
runnable (+14 % of the samples) and in the run queue (+10.9 % a wait).
The commit's wait for the log (`commit.wal_flush`, mean +3.62 %, inside
±5.54 %) does not move as a whole; inside it the sync wait rises
(+7.56 %, outside) and the resume falls (-83.7 %, outside).

H6 under both arms (today's kick in both): 0 lost kicks over 2,077
timeout-ended durable resumes.

## 4. Review

`critics-developer`, one pass over the spike while the rep ran, with no
edits made. **No correctness bug.** The review checked these points:
- the switch is safe against `ParkedCommit` and a paused `CALL`;
- every statement passes `BeginStatement` on its core's thread;
- a session moves only outside an explicit transaction;
- `line` is the substituted text that the classifier matches.

The biases it named:

- **B1**: each attempt is timed alone, so a retried transaction's earlier
  attempts are not in the histogram. Read in §2: off refuses more, so B1
  does not favour on.
- **B2**: `orphan` and `untyped` mix causes. Both read 0, so this changes
  nothing here.
- **B3**: an explicit transaction is timed from its `BEGIN`'s dispatch,
  so the time that statement waits in the run queue before it runs is
  outside the histograms. Under on that wait is longer by about 1.5 µs a
  wait. That is small against the 670 µs to 28 ms p50s it would add to,
  and it is not corrected.
- **B4**: a transaction crossing a window boundary is booked to the
  window its end falls in. Negligible.

The three cuts it proposed are rejected: the spike is not landed and none
changes a reading. They were dropping `tl_open_n`, the dead `payx` kind,
and passing `began_ns`.

## 5. What this leaves the order

- **Q4**: H7 holds as read, so Q4's mark gives (a): the setting stays, off
  by default, and turning the default is a later word of the operator's.
  S4 records it.
- **Limits** (Q6 (b)'s cost):
  - the percentiles are the server's, not the client's;
  - the measurement is of the build plus a switch, not of the build booted
    with the key set;
  - it is one rep;
  - the throughput's `d` (-2.57 %) is inside its spread but leans down.

  Whether the default turns on is the operator's word. A client-side
  reading by arm (Q6 (a), two gated reps an arm) is what that word would
  ask for; it is not run here.
- **KG-526** keeps what this stage does not read: SCHED-AA-001's overhead
  A/B, the simulator's case, EN's cells, the claim-first guard, and a
  statement parked mid-walk.
