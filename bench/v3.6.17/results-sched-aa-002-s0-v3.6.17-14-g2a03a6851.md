# SCHED-AA-002-S0 - the writer's request on paper, and H1 and H6 at the head: today's kick against a kick only where a wait became durable, in alternating windows of two gated reps

[measured] **H1 is not resolved; H6 holds in both reps.** Arm B (kick only
the covered cores) against arm A (today's kick), driver throughput:
- rep1: `d` +2.98 %, spread ±4.03 %, 4 of 6 blocks up. The harness's
  foreign-write guard discarded this rep.
- rep2: `d` -4.01 %, spread ±7.10 %, 2 of 5 blocks up.

Neither spread reaches R8's ±3.6 %, so neither reading holds or refutes H1.
The order does not end at S0.

**H6: no lost kick was found.** The counter checked 2,917 + 1,221 durable
resumes after a timeout-ended block under arm B, and 2,049 + 602 under arm
A. It found 0 lost kicks in either arm, in either rep.

**One reading repeats S2's in every block.** Under arm B the gap between
two device syncs is longer:
- `d` +15.0 % (rep1, 6 of 6 blocks up);
- `d` +16.3 % (rep2, 5 of 5 blocks up);
- both outside their spreads.

Work order:
`instructions/v3.6.0/workorder-sched-aa-002-what-the-writers-kicks-for-nothing-carry.md`.
Raw output and the rig are in `archive/sched-aa-002-s0/`. Inside this file,
`H1`, `H6`, `M1`, `R8` and `Q1` are the order's.

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`**. Q1 (a), CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| Design | SCHED-AA-001-S2's design: **both arms in one binary**, alternating in 20 s windows inside each rep's measured window, in blocks of four windows (`ABBA`, then `BAAB`). rep1: 24 windows (6 blocks). rep2: 20 windows (5 blocks; §7 explains the cut). The statistic and its spread are S2's (`rig/s2_derive.py`'s head): `d` is the mean over blocks of B less A, in percent of the all-window mean. The spread is the central 95 % of every relabelling that keeps two A and two B in each block, with the linear trend removed |
| Version | `v3.6.17-14-g2a03a6851` on worktree `wf-sched-aa-002`. SCHED-AA-001-S0's counter spike (29 edits) and S2's P5 spike were applied to a `git archive` copy of `2a03a6851`. This stage added H6's counter (`rig/sched_aa_p5.hpp`, `rig/apply_p5.py`). Both apply scripts applied unchanged after SCHED-AA-001-S4's edits. **rep1's binary** `kds_server-p5`, sha256 `92a89be2…`, carries H6's first form (`rig/*.rep1.*`). **rep2's binary** `kds_server-p5b`, sha256 `77528786…`, carries the form corrected after the review (§5). Built `Release` in `~/bench-runs/sched-aa-002/s0/`. The worktree's engine code was not modified |
| Config | `KDS-0019` (db-perf-archive), as S2: C02, 1 warehouse, 16 terminals and 4 delivery workers (20 sessions on 8 cores), `cores = 8`, `reactor_cpus = 0-7`, `durability = group`, `disk_queue = ring`, `checkpoint_interval_ms = 5000`, `buffer_pool_frames = 131072`, port 15629. The config's binary was replaced through `--binary` |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W. Server on CPUs 0-7, driver on 8-11, collector on 12, sidecar pinned to CPU 13 in both reps. NVMe, xfs |
| Gate | 90 s idle, then the lone-syncer probe; admission needs 73,332. rep1: try 1 failed, try 2 read 81,316 at 05:32:44 UTC. rep2: try 1 read 78,103 at 05:44:51 UTC |
| Lock | `mlock measure`, acquired with no wait: rep1 05:30:02 to 05:42:28 UTC, rep2 05:43:15 to 05:52:48 UTC. Builds ran under `mlock build`: 05:27:40, 05:28:33 and 05:29:16 UTC, with no wait (38, 32 and 33 s). The rep2 build was queued behind rep1 and ran 05:42:28 to 05:43:04 UTC (36 s) |
| Harness | db-perf-archive. rep1: run `20261206-003244-smoke`, `--rampup 60 --measure 480`, **discarded by the harness's guard**: foreign writes 430 MiB against a limit of 256, of which 409 MiB was a `claude` process; foreign CPU was low. rep2: run `20261206-004451-smoke`, `--rampup 40 --measure 400`, clean |
| ASH | `SET ASH INTERVAL_MS 100` at `measure_start` by the sidecar. `sys.ash` was read at the end and split by arm (§6) |
| Watch | 60 s watchdog over each rep (`raw/watchdog-rep*.log`). Neither rep stalled |
| Budget | **24.3 of the stage's 25 minutes** in builds and reps: builds 139 s (32 s of it rebuilt identical code, §7), rep1 with its gate 746 s, rep2 with its gate 573 s. No lock wait to count. Not counted: 50 s of wall time between them, in which no build or measurement ran (05:27:40 to 05:52:48 UTC is 25.1 minutes) |

## 0. What S0 read

1. **On paper (§1):** only a reactor's ask moves the writer's request. Each
   ask follows a flush of the instance's whole ring. A woken core whose
   commit is still parked asks again in every scheduler iteration it runs,
   and that ask carries other cores' staged bytes. **The flush half of M1
   is what a kick for nothing can contribute.** Bytes that were flushed and
   never asked for arise only from a roll, a seal, or an
   append's ring-full drain, so `B+ask` should restore little.
2. **H1 is not resolved (§3).** rep1 reads +2.98 % and rep2 reads -4.01 %,
   both inside spreads wider than R8's bound. S2's -5.28 % (outside ±3.60 %)
   did not repeat in this stage's design at the head. Neither did its
   opposite. Two reps of 6 and 5 blocks resolve nothing under about 4 %.
3. **The writer's cycle lengthens under arm B in every block (§4).** The
   gap between syncs is +15.0 % and +16.3 %, outside in both reps. In
   rep2 the sync itself is also longer (+15.5 %) and syncs a second fall
   (-13.6 %), both outside. In rep1 neither is outside. This is S2's §4
   mechanism, read again.
4. **H6 holds (§5).** No durable wait that the timeout ended had a covering
   kick round that ended before the block ended without kicking the core:
   0 in each arm of each rep. Under arm B, durable resumes after a
   timeout-ended block rise (+38.9 % and +73.9 %, outside). For 81 % and
   68 % of them, the covering round ended after the block did: the timeout
   fired first. For 19 % and 32 % no recorded round covered the wait
   (`no_round`), and the lost-kick test does not reach those.

## 1. On paper: what moves the writer's request

`[source-read]` at `2a03a6851`. No file under `src/wal`, `include/kds/wal`
or `src/sched` moved since `1597e66a7`.

**What moves it.** `WalWriter::requested_` moves only through
`RequestSync` (`src/wal/writer.cpp:20-37`). Its callers:
- `RequestSyncNowMaybeTried`, which flushes the stream
  (`src/wal/manager.cpp:283`) and then asks for `flushed_lsn()` (`:295`);
- the waiting paths `SyncAll` / `EnsureDurable` (`:197-216`: a D1 commit,
  WAL-before-data, `SyncAll`), through `WalWriter::EnsureDurable`
  (`src/wal/writer.cpp:39-41`).

A cadence checkpoint asks through `TryRequestSyncNow` / `RequestSyncNow`
(`src/wal/checkpointer.cpp:999`, `:1003`), the first caller above.
`checkpointer.cpp:669` and `:917` call the data-sync target's
`RequestSync`, not the WAL writer's.

Under C02's `group` durability the ask is the drain's
(`src/wal/manager.cpp:787-808`): `pending_group_commits_ > 0` on an
attached manager returns `RequestSyncNow()`. The drain is the reactor's
post-task hook, one call per scheduler iteration, after every ready task
(`src/sched/scheduler.cpp:504`; installed at
`src/server/core_runtime.cpp:434` and `src/server/expeditor.cpp:2718`).
`pending_group_commits_` stays above 0 until `ResolveBatches` sees the
batch durable. So **a core with a parked commit asks again in every
iteration it runs**, whatever woke it.

**When the writer finds work at a pass's end.** After its kick round,
`Pass` returns to the loop. The next `Pass` re-tests `requested_ >
durable_` under the mutex (`src/wal/writer.cpp:108-114`):
- If a reactor asked during the sync, the writer takes the new target with
  no sleep.
- If not, it waits on `work_` and needs `RequestSync`'s notify, which is a
  futex wake of a thread that may be descheduled.

The writer never reads the flushed point itself.

**Why a parked commit whose core asked could need a second ask.** It does
not, for its own record:
- The first ask was made after that core's flush, so `flushed_lsn()`
  covered its commit record.
- The second ask is made for others. The flush is the instance's: one
  stream and one ring (`RequestSyncNowMaybeTried`'s `stream_->Flush()`).
  A woken core's drain therefore writes, and asks for, everything any core
  staged since the last flush. That includes commits staged by a core whose
  iteration has not yet reached its post-task hook (an iteration runs many
  tasks under its budget), and every non-commit record.
- That ask moves `requested_` while the writer is mid-sync. The writer's
  next pass then starts with no sleep and covers more.

This is M1's pump. A kick for nothing buys it by running a reactor
iteration, not by anything the woken core needed.

**Which half of M1 an arm must restore.** `B+ask` (the writer takes the
flushed point as its next target) restores only bytes flushed and never
asked for. These come from flushes outside an ask:
- a segment roll (`src/wal/stream.cpp:326`);
- a seal (`:423-457`);
- an append's ring-full drain (`FlushMaybeTried`,
  `src/wal/manager.cpp:116-127`, called at `:544`), the tried form when a
  cadence checkpoint appends.

Core 0's D3 branch (`src/wal/manager.cpp:830`) and a checkpoint's
`TryRequestSyncNow` both go through `RequestSyncNowMaybeTried`, so they
flush and ask; they are not on this list.

Every drain ask flushes and asks in one call. Against the drain's asks
(at least one each time a woken core with a parked commit runs an
iteration; the arm A windows' 4,358 and 4,412 writer kicks a second bound
how often that happens), these are expected to be rare. `[assumed]`: they
were listed on paper and not counted. **The half that matters is the flush.**

The arm that restores it without waking a reactor is `B+flushask` `[design]`:
after its kick round, under arm B, the writer itself takes a tried flush
of the instance's ring (`TryFlush`, which answers busy instead of waiting
on the stream latch). It then takes the new flushed point as its next
target. That is a drain at the writer's round period, which is the period
of the kicked cores. S1 runs it in place of `B+ask`: §8, and the order's
Stage log.

**H6's counter** (`rig/sched_aa_p5.hpp`, "H6's counter"):
- The writer records every kick round in a ring of 16,384 entries, written
  under a seqlock: the mark it compared (the higher of its own and the
  stream's), the round's end, the cores it kicked, and its arm.
- When a durable wait ends (`DurableWait`'s destructor) in a poll that
  resumed a task after a block the timeout ended, the core looks up the
  first round whose mark covered the wait's LSN.
- Where that round ended before the poll returned, it is `covered_before`.
- Where that round had also begun after the wait registered (the ring's
  head is read after `EnterDurableWait`'s fence) and did not kick the core,
  it is `lost`.
- Booked to the covering round's arm.

## 2. The cell, whole rep (rep2, the clean one)

The driver's figures for the whole measured window, both arms mixed (the
driver reports a run, not a window):

| type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean |
|---|---|---|---|---|---|---|---|---|
| NewOrder | 485,521 | 2.863 ms | 12.391 ms | 14.682 ms | 34.039 ms | 365.946 ms | 1,204.974 ms | 5.995 ms |
| Payment | 464,405 | 3.417 ms | 14.279 ms | 17.244 ms | 35.846 ms | 370.543 ms | 1,220.698 ms | 7.062 ms |
| OrderStatus | 43,157 | 0.573 ms | 3.566 ms | 11.242 ms | 22.954 ms | 135.792 ms | 653.346 ms | 2.297 ms |
| StockLevel | 43,078 | 1.462 ms | 2.959 ms | 7.777 ms | 20.985 ms | 106.743 ms | 635.676 ms | 2.550 ms |
| Delivery | 43,298 | 143.149 ms | 1,531.557 ms | 1,824.709 ms | 2,668.193 ms | 2,962.584 ms | 3,092.214 ms | 483.586 ms |

NOPM 72,828, 31 serialization aborts, 0 failed. The driver gives no p0 or
p25. Beside SCHED-AA-001-S2's rep2 (`v3.6.16-8-gf0e785e96`, same method
and cell, 2,812 / 2,675 tps by arm), this rep's 2,754 / 2,646 tps is 2.1 %
and 1.1 % lower by arm, inside a window-to-window spread of ±10 %.

## 3. H1: the throughput by arm

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| driver's throughput | 2,487 tps | 2,563 tps | +2.98 % | ±4.03 % | inside, 4 of 6 up | 2,754 tps | 2,646 tps | -4.01 % | ±7.10 % | inside, 2 of 5 up |
| server: statements ended | 2,477 /s | 2,548 /s | +2.84 % | ±4.05 % | inside, 4 of 6 up | 2,698 /s | 2,606 /s | -3.48 % | ±10.17 % | inside, 2 of 5 up |
| NewOrder p50 (server) | 1.729 ms | 1.757 ms | +1.57 % | ±1.88 % | inside, 5 of 6 up | 1.751 ms | 1.785 ms | +1.87 % | ±3.48 % | inside, 3 of 5 up |
| NewOrder p99 (server) | 31.76 ms | 27.56 ms | -14.17 % | ±17.32 % | inside | 32.54 ms | 36.75 ms | +12.14 % | ±21.38 % | inside |
| Payment p50 (server) | 3.349 ms | 3.414 ms | +1.91 % | ±3.16 % | inside, 5 of 6 up | 3.226 ms | 3.285 ms | +1.82 % | ±3.19 % | inside, 3 of 5 up |
| Payment p99 (server) | 40.23 ms | 36.27 ms | -10.35 % | ±12.08 % | inside | 34.60 ms | 42.35 ms | +20.13 % | ±25.88 % | inside |
| explicit `COMMIT` p50 | 0.1991 ms | 0.1988 ms | -0.14 % | ±4.17 % | inside | 0.1869 ms | 0.1935 ms | +3.47 % | ±4.95 % | inside |
| explicit `COMMIT` p99 | 43.16 ms | 39.79 ms | -8.11 % | ±21.83 % | inside | 40.39 ms | 48.83 ms | +18.91 % | ±28.45 % | inside |
| server CPU (cores) | 3.282 | 3.318 | +1.09 % | ±3.65 % | inside | 2.115 | 2.080 | -1.70 % | ±9.89 % | inside |

Each block's `d` on the driver's throughput:
- rep1: +5.81, +5.08, -3.87, -2.94, +4.13, +9.69 %;
- rep2: **-20.08**, +2.97, +2.94, -3.12, -2.78 %.

rep2's first block carries a -20 % excursion that its other blocks do not
show: the first window after a 40 s ramp-up. Without it, rep2's four blocks
average +0.0 %. That is read after the run and is not the statistic.

**Reading (R8):** neither spread is at or under ±3.6 %. rep1's ±4.03 %
comes from six blocks on a host whose guard tripped, and rep2's ±7.10 %
from five blocks. **H1 neither holds nor is refuted.** Across the 11 blocks
of both reps, 6 are up. S2's "0 of 9 up" did not repeat.

The two reps disagree in sign, and S2's two reps agreed. So **the 5 % loss
is not established at the head**: a design that resolves 4 % needs more
blocks than one stage's budget holds (§7).

## 4. The writer's cycle (M1's reading)

| quantity | rep1 A | rep1 B | rep1 d | rep1 spread | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread | rep2 |
|---|---|---|---|---|---|---|---|---|---|---|
| **gap between two device syncs** | 65.0 µs | 75.5 µs | **+15.00 %** | ±7.66 % | **outside, 6 of 6 up** | 59.2 µs | 69.7 µs | **+16.25 %** | ±9.25 % | **outside, 5 of 5 up** |
| a device sync, call to return | 471.2 µs | 472.4 µs | +0.25 % | ±4.19 % | inside | 454.7 µs | 531.3 µs | +15.54 % | ±13.77 % | **outside, 5 of 5 up** |
| device syncs a second | 1,870 | 1,830 | -2.16 % | ±3.68 % | inside, 2 of 6 up | 1,950 | 1,703 | -13.57 % | ±10.50 % | **outside, 0 of 5 up** |
| `w3_sync_wait` a parked commit | 2,215 µs | 2,176 µs | -1.75 % | ±6.66 % | inside | 2,564 µs | 2,894 µs | +12.12 % | ±13.83 % | inside, 4 of 5 up |
| `w5_resume` | 150.4 µs | 141.3 µs | -6.23 % | ±7.14 % | inside | 112.2 µs | 112.6 µs | +0.34 % | ±4.88 % | inside |
| writer's kicks (durable) a second | 4,358 | 2,850 | -41.85 % | ±20.26 % | outside | 4,412 | 2,788 | -45.11 % | ±25.68 % | outside |
| wakes that resumed and ran nothing, a second | 590.0 | 0.62 | | | outside | 757.1 | 0.71 | | | outside |
| writer thread (cores) | 0.01347 | 0.01312 | -2.64 % | ±3.71 % | inside | 0.01439 | 0.01285 | -11.30 % | ±12.93 % | inside |

What the figures say:

- **The writer's sync gap is longer under arm B in all 11 blocks.** This is
  the one reading of the order's finding that repeats at the head with no
  spread argument: S2 read +17 % and +21 %, this stage +15.0 % and
  +16.3 %. It is what §1 predicts of M1. With fewer reactor iterations, an
  ask arrives during a sync less often, and the writer sleeps between
  passes more often and pays a wake.
- **Whether that costs throughput is the unresolved part.** A gap of
  10.5 µs on a cycle of about 535 µs is 2 %, which is under what the design
  resolves. rep2's longer syncs (+15.5 %) are where S2's loss sat (its
  +5.4 % and +6.9 %), and rep1 does not repeat them.
- The arm's rule does what it was written for, as in S2: kicks fall 42 %
  and 45 %, and futile wakes go to under 1 a second.

## 5. H6: kicks lost under arm B

| counter (booked to the covering round's arm) | rep1 A | rep1 B | rep2 A | rep2 B |
|---|---|---|---|---|
| durable waits ended after a block the timeout ended | 2,049 | 2,917 | 602 | 1,221 |
| first covering round ended after the block ended | 1,671 | 2,363 | 417 | 825 |
| first covering round ended before the block ended (`covered_before`) | 2 | 7 | 15 | 9 |
| of them, the round ran before the wait registered (`covered_at_enter`) | n/a | n/a | 0 | 1 |
| **of them, the round began after registration and did not kick the core (`lost`)** | **0** | **0** | **0** | **0** |
| no recorded round covers the LSN (`no_round`) | 365 | 540 | 171 | 387 |
| aged out of the ring / torn read | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |

- **H6 holds**: 0 lost in each arm of each rep. rep1's counter is the
  first form, which overcounts `lost` (the review's finding 1, below). A
  zero from it is still a zero.
- rep2's 15 (A) and 8 (B) `covered_before` waits that were neither lost
  nor covered at entry were kicked by their covering round and still read as timeout-ended. The review's
  finding 2 explains them: `wake_ns` is stamped after the poll returns,
  with timer slack and the thread's wake delay, so a round can end after
  the timer fired and before the stamp.
- `no_round` (365, 540, 171, 387) means a wait whose LSN no writer round's
  mark covered when it ended: the mark the wait's own check read moved
  past its LSN with no writer round yet recorded at that mark. What moved
  it was not read `[assumed]`. A wait of this kind is outside H6's test,
  which needs a covering round. **It is the
  smaller share of arm B's added timeout resumes**: rep2's `no_round` is
  171 under A against 387 under B (+216 of +619), against +408 where the
  covering round ended after the block; rep1's is +175 of +868, against
  +692. Why these waits found no recorded round, and whether one was owed
  a kick, is open: S1's spike books, for each, the stream's and the
  writer's marks at the wait's end and the ring's head.
- Durable resumes after a timeout-ended block, as a rate: 7.44 against
  11.04 a second (rep1, +38.9 %), and 2.77 against 6.01 (rep2, +73.9 %),
  both outside. This is S2's §6 count. Every one with a covering round was
  checked, and none was owed a kick that was not sent; the `no_round`
  share is outside the check. The categories do not sum to the total:
  rep1 leaves 11 (A) and 7 (B) unclassified, and rep2's A sums to 603
  against 602.

**The review of H6's counter** (`critics-developer`, run during rep1)
found four things:
1. A wait already durable at registration, or registered after a round had
   read its slot, would read `lost` with no kick lost. **Fixed for rep2**:
   the ring's head is read after `EnterDurableWait`'s fence, and a round at
   or below it is `covered_at_enter`.
2. `end_ns < wake_ns` overshoots the timer by its slack. **Not fixed**: it
   inflates `covered_before` only, not `lost` under the fixed rule, and it
   is stated above.
3. The arm was read when the wait ended, not when its round ran. **Fixed
   for rep2**: each round records its arm.
4. Increments on the shared counters can be lost. They undercount slightly
   and cannot turn a nonzero count into 0. **Not fixed.**

## 6. Waits (last run, rep2, ASH at 10 Hz by arm)

| state, event | A samples | B samples |
|---|---|---|
| WAITING `commit.wal_flush` (session) | 23,309 (64.7 %) | 24,562 (67.8 %) |
| WAITING `app.lock_wait` (session) | 8,996 (25.0 %) | 8,180 (22.6 %) |
| RUNNABLE `cpu.on_cpu` (session) | 3,274 (9.1 %) | 3,018 (8.3 %) |
| WAITING `sysio.wal_write` (background) | 290 | 323 |
| WAITING `sysio.checkpoint` (background) | 141 | 149 |
| other | 23 | 20 |
| total | 36,033 | 36,252 |

From `sys.wait_stats` by arm (200 to 207 s an arm):
- `commit.wal_flush`: 523,712 waits, 2,119 s, against 493,444 waits,
  2,219 s. That is 4.05 against 4.50 ms a wait (+11 %).
- `app.lock_wait`: 849 against 796 s.

The commit's wait for its sync is the larger share under arm B, as in S2.
The lock waits that the commit's hold time feeds are smaller.

## 7. What was cut, and what limits a reading

- **R8 is not reached.** The order asked for two gated reps of six blocks
  or more. rep1 ran six blocks and the harness's guard discarded it: a
  `claude` process wrote 409 MiB during the window. The rep's alternating
  windows put both arms under that load alike, so it is read here as a
  diagnostic and not as a bar. rep2 was cut to five blocks (40 s ramp-up,
  400 s measured) to fit the stage's 25 minutes after rep1. Even rep1's six
  clean-looking blocks give ±4.03 %, above R8's 3.6 %. Estimate: a
  resolving reading at C02 on this host needs 8 to 19 blocks a rep (basis:
  the band narrows as one over the root of the blocks; rep1's ±4.03 % at 6
  blocks gives 8, rep2's ±7.10 % at 5 gives 19; confidence: low). That is
  13 to 28 minutes a rep with its gate. **S1's pairs cannot have two such
  reps each inside 25 minutes.**
- One rebuild (32 s) produced identical code: a patch command was refused
  before it ran. That is counted in the budget.
- rep1 and rep2 ran different binaries for H6's counter. The arms' rules
  are the same code in both: the edits are in counting only.
- The `B+ask` premise (§1) is read on paper. The bytes flushed and not
  asked for were not counted.

## 8. What S1 owes, from this reading

- H1 is unresolved, so S1's arms read against the writer's cycle first:
  the gap between syncs, the sync's length, and syncs a second. These are
  the quantities whose `d` repeats outside its spread. Throughput is the
  bar the order names; S1 states its spread beside it.
- `B+flushask` (§1) replaces `B+ask` as the arm that restores M1's flush
  half. `B+ask` is not run unless the budget holds it after `B+flushask`
  against B.
- S1 runs one pair a rep (B against `B+flushask`) at the most blocks its
  budget holds, and says whether R8 is reached.
