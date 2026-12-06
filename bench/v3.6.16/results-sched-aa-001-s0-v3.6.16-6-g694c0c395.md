# SCHED-AA-001-S0 - what a woken task waits for at C02: kick-to-poll by cause, the WAL writer's kicks for nothing, a resumed task's place in its round, the idle blocks

[measured] One stage's reading by a counter spike that is not landed, one
rep, no arm beside it: **nothing here is an A/B and no figure has a
spread.** Work order:
`instructions/v3.6.0/workorder-sched-aa-001-what-a-woken-task-waits-for.md`;
the census and the verdicts: `instructions/v3.6.0/sched-aa-001-s0-census.md`.
Raw output and the rig: `archive/sched-aa-001-s0/`. Inside this file `H1`,
`H5`, `P1` are the order's.

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`** (Q5 (b), CLA's proposal, adopted under auto gate, runner run 1796517073521). No `DEV-FIXED` arm: its rig's privileged command is refused in the runner's session |
| Version | `v3.6.16-6-g694c0c395` on worktree `wf-sched-aa-001`, **with the counter spike applied to a `git archive` copy of that commit** (29 edits in 11 files and one header, `archive/sched-aa-001-s0/rig/apply_spike.py`, `sched_aa_spike.hpp`), built `Release` in `~/bench-runs/sched-aa-001/s0/build-release-spike`; the measured binary is the copy `~/bench-runs/sched-aa-001/s0/bin/kds_server-spike`, sha256 `81d29d248a009502f6701980c37abaa82014169f7b1db05dd06bffc1359e4d53`. The worktree was not modified |
| Config | `KDS-0019` (db-perf-archive): C02, 1 warehouse, 16 terminals and 4 delivery workers (20 sessions on 8 cores, 2.5 a core), `cores = 8`, `reactor_cpus = 0-7`, `durability = group`, `disk_queue = ring`, `checkpoint_interval_ms = 5000`, `buffer_pool_frames = 131072`, `reclaim_skip_ids = 0`, templates mixed, port 15629, its own data dir; the config's own binary (`0dc3059d0`) replaced through the harness's `--binary`. `KDS-0019` and not `KDS-0021`: another session's harness run held `KDS-0021`'s port and data dir |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; server on P-cores 0-7, driver and collector on E-cores; data and log on `/dev/mapper/fedora-root`, xfs, the host's NVMe (`df -T`) |
| Gate | 90 s idle, then the lone-syncer probe: 78,175 syncs / 6 s (need 73,332 = 90 % of the rested 81,480), at 01:02:17 UTC |
| Lock | `mlock measure`, acquired with no wait at 01:00:41 UTC, held to 01:12:39 UTC 2026-12-06 (the gate and the rep). The smoke before it held the lock from 00:58:07 to 01:00:19 UTC; an earlier smoke attempt at 00:43:46 UTC stood aside for another session's harness run and was stopped (861 s, a quiet gate, outside the budget) |
| Load before the rep | `/proc/loadavg` `1.00 0.95 1.95`; `pgrep -a -f "cc1plus\|cmake --build\|ctest"` empty. The harness's guard over the rep: clean, foreign CPU 0.103 cores, foreign writes 11.4 MiB, nothing discarded (`raw/rep1/host_load.json`) |
| Harness | db-perf-archive `56ca236`, run `20261205-200218-smoke` (a smoke run, not published), `--reps 1 --rampup 120 --measure 480 --idle 0 --attempts 1` |
| ASH | `sys.ash` read once at the window's end by the stage's sidecar, **at the default 1 Hz** (`ash_interval_ms = 100` not set: an omission, §7); 9,339 samples in the window. `sys.wait_stats`, `sys.run_queue_waits`, `sys.commit_wait_spans` and `sys.meta` read at the harness's `measure_start` and `measure_end` marks |
| Budget | 22.3 of the stage's 25 minutes: Debug build 116 s, suite 326 s, spike build 43 s, smoke 132 s, the gate and the rep 718 s |

**This stage's own build and suite ran over another session's measurement.**
The Debug build, the suite and the spike's build (00:33:28 to 00:42:50 UTC,
each under `mlock build`) overlapped a C02 rep another session ran without
the lock (db-perf-archive run `20261205-193039`, `DBC02-KDS-0021`, window
00:34:47 to 00:44:47 UTC). That run's guard discarded its rep (foreign CPU
`kds_tests` 631 core-s and `cc1plus` 203 core-s, foreign writes 20,648 MiB)
and measured again (that guard's record:
`archive/sched-aa-001-s0/raw/other-session-20261205-193039-rep1-discard1-host_load.json`).
This file's rep ran after it and its own guard is clean.

## 1. The rep: 120 s ramp-up + 480 s window

NOPM 71,526; tpm 158,814; failed 0; aborts: serialization 36, others 0.
The archive's consistency checks (TPC-C 3.3.2, conditions 1 to 4) pass.
**The throughput is not this stage's reading**: the binary carries the
spike's counters, whose cost is not measured, and no arm stands beside it.
The driver records no p0 or p25.

| type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean | rt90 |
|---|---|---|---|---|---|---|---|---|---|
| delivery | 50,207 commits | 697.98 ms | 5,099.52 ms | 7,142.57 ms | 9,431.58 ms | 10,755.33 ms | 10,864.43 ms | 1,652.81 ms | pass |
| new_order | 572,208 commits | 3.01 ms | 12.48 ms | 15.11 ms | 33.85 ms | 362.72 ms | 721.59 ms | 6.11 ms | pass |
| order_status | 50,629 commits | 0.70 ms | 4.43 ms | 11.50 ms | 26.06 ms | 133.30 ms | 595.09 ms | 2.61 ms | pass |
| payment | 546,578 commits | 3.51 ms | 14.48 ms | 17.67 ms | 35.98 ms | 368.93 ms | 851.83 ms | 7.17 ms | pass |
| stock_level | 50,889 commits | 1.54 ms | 3.09 ms | 9.83 ms | 22.04 ms | 87.27 ms | 701.42 ms | 2.61 ms | pass |

A parked commit's wait (`sys.commit_wait_spans`, the instance's row, the
window's delta, 1,195,389 parked commits):

| span | mean a parked commit |
|---|---|
| `w1_drain` | 12.7 µs |
| `w2_flush` | 2.3 µs |
| `w3_sync_wait` | 2,773.2 µs |
| `w4_sync` | 1,412.8 µs |
| **`w5_resume`** | **116.5 µs** |
| the five together | 4,317.5 µs |

`device_sync`: 891,873 calls, 473.4 µs a call. **The throughput fell across
the window**: the driver's `tps_1s` by minute reads 2,789, 2,731, 2,653,
2,636, 2,678, 2,654, 2,546 and 2,488 tps, the last minute 10.8 % under the
first. Its cause is not read (the device, Delivery's queue, the tables'
growth); `DEV-GATED` admits a drive that began rested and cannot read one
that slows inside a cell.

Cited, not compared: the unmodified binary at this commit has three
published reps under the harness's own method, not gated, 600 s, on
`KDS-0021` (db-perf-archive `cases/DBC02-KDS-0021/r1`): 73,658, 77,966 and
76,499 NOPM. This rep's 71,526 NOPM is 2.9 % under the lowest of them;
another config, another method and another window, so the difference is no
reading of the counters' cost.

## 2. H1: from a kick to the poll of the task it was for

Every kick in the window, by cause (the spike scopes the WAL writer's kick
round as `durable`, a lock release's as `lock`, a ceiling lift's as
`ceiling`, the page reader's as `page_read`; `other` is every kick outside
those scopes) and by whether the kicker found the destination's sleeping
bit:

| cause | kicks | of them to a sleeping reactor |
|---|---|---|
| durable (K8) | 2,041,276 kicks | 917,920 kicks, 45.0 % |
| lock (K4) | 2,073,152 kicks | 1,110,055 kicks, 53.5 % |
| ceiling (K3) | 32 kicks | 21 kicks, 65.6 % |
| page_read (K5) | 0 kicks | - (`disk_queue = ring`) |
| other | 11,011 kicks | 3,679 kicks, 33.4 % |
| all | 4,125,471 kicks, 8,595 kicks/s | 2,031,675 kicks, 49.2 % |

**Kick to resume** (`kick_to_poll`): the kick's stamp, read before the idle
word's RMW, to the resume of the first task of that cause polled after it.
A percentile is its bucket's upper bound (powers of two, in ns).

| cause | destination | timed | mean | p50 at most | p90 at most | p99 at most |
|---|---|---|---|---|---|---|
| durable | **sleeping** | 550,322 kicks | **13.37 µs** | 4.10 µs | 16.38 µs | 262.14 µs |
| lock | **sleeping** | 1,097,582 kicks | **6.34 µs** | 4.10 µs | 16.38 µs | 32.77 µs |
| other | sleeping | 3,555 kicks | 34.64 µs | 8.19 µs | 131.07 µs | 524.29 µs |
| ceiling | sleeping | 9 kicks | 20.38 µs | 4.10 µs | 262.14 µs | 262.14 µs |
| durable | busy | 412,926 kicks | **288.04 µs** | 131.07 µs | 1,048.58 µs | 2,097.15 µs |
| lock | busy | 650,297 kicks | **245.38 µs** | 65.54 µs | 1,048.58 µs | 2,097.15 µs |
| other | busy | 6,748 kicks | 216.26 µs | 65.54 µs | 1,048.58 µs | 2,097.15 µs |
| ceiling | busy | 4 kicks | 302.05 µs | 32.77 µs | 2,097.15 µs | 2,097.15 µs |

Durable and lock together, a sleeping destination: 8.69 µs on the mean over
1,647,904 timed kicks. 93.7 % of the durable ones and 98.1 % of the lock
ones are under 16.38 µs.

A sleeping destination's latency by its two parts:

| part | cause | timed | mean | p50 at most | p90 at most | p99 at most |
|---|---|---|---|---|---|---|
| kick to `PollReady`'s return (`wake_lat`: the eventfd write, the kernel's wake, the return from `epoll_wait`) | durable | 906,667 kicks | 10.88 µs | 4.10 µs | 16.38 µs | 262.14 µs |
| | lock | 1,097,541 kicks | 5.33 µs | 4.10 µs | 16.38 µs | 32.77 µs |
| `PollReady`'s return to the resume (`wake_to_poll`) | durable | 547,741 resumes | 2.17 µs | 1.02 µs | 2.05 µs | 16.38 µs |
| | lock | 1,090,555 resumes | 1.00 µs | 1.02 µs | 2.05 µs | 8.19 µs |

Every resume of a parked task, by how the `PollReady` before its round
ended:

| cause | resumes | a kick ended a block | a kick and a descriptor | a descriptor ended a block | a turn with no block | a timeout ended a block |
|---|---|---|---|---|---|---|
| durable | 1,203,243 resumes | 739,069 resumes, 61.4 % | 19,062 resumes, 1.6 % | 21,127 resumes, 1.8 % | 422,818 resumes, 35.1 % | 1,167 resumes, 0.10 % |
| lock | 2,580,597 resumes | 1,602,670 resumes, 62.1 % | 45,541 resumes, 1.8 % | 62,578 resumes, 2.4 % | 868,883 resumes, 33.7 % | 925 resumes, 0.04 % |
| other | 38,486 resumes | 7,417 resumes, 19.3 % | 461 resumes, 1.2 % | 7,096 resumes, 18.4 % | 14,146 resumes, 36.8 % | 9,366 resumes, 24.3 % |
| page_read | 2,440 resumes | 0 resumes | 0 resumes | 835 resumes, 34.2 % | 1,605 resumes, 65.8 % | 0 resumes |
| ceiling | 16 resumes | 16 resumes, 100 % | 0 resumes | 0 resumes | 0 resumes | 0 resumes |

A lock waiter's own slot, flip to the wait's end, **every waiter and not
the first** (`lock_flip`; a wait found satisfied before it parked is
counted too):

| flipped by | timed | mean | p50 at most | p90 at most | p99 at most |
|---|---|---|---|---|---|
| another core (a kick follows) | 2,518,560 waits | 112.72 µs | 16.38 µs | 524.29 µs | 2,097.15 µs |
| its own core (no kick, `lock_table.cpp:438`) | 83,904 waits | 36.97 µs | 16.38 µs | 65.54 µs | 1,048.58 µs |

What the figures say:

- **H1's bar is not met.** A reactor that was blocking takes 13.37 µs
  (durable) and 6.34 µs (lock) on the mean from the kick to the task's
  resume, against the 20 µs H1 names; 10.88 µs and 5.33 µs of that is the
  wake itself, the part a spin before the block (P1) removes. The `other`
  and `ceiling` rows read 34.64 µs (3,555 kicks) and 20.38 µs (9 kicks);
  neither is a cause H1 names.
- **The wake's share of what it is a part of**: 63.0 % of durable resumes
  follow a kick-ended block, so the wake is 6.9 µs a parked commit: 5.9 %
  of `w5_resume` (116.5 µs) and 0.16 % of the commit's wait (4,317.5 µs).
  `wake_lat`'s mean is over every stamp a sleeping reactor took, the
  356,497 no task claimed among them; over claimed stamps alone (13.37 µs
  less 2.17 µs) it is 7.1 µs a parked commit, 6.1 % of `w5_resume`. For a
  lock wait it is 3.4 µs of 807.4 µs (`app.lock_wait`, 2,100.9 s over
  2,601,919 waits), 0.42 %.
- **The time is at a busy destination.** A kick that finds the reactor
  running takes 288.04 µs (durable) and 245.38 µs (lock) to the resume.
  Estimate: about 260 µs and 210 µs of it pass before the round that polls
  the task begins (basis: the busy kick-to-resume less the all-resume
  `since_round` mean of §3, 27.94 µs and 33.78 µs; the busy resumes' own
  `since_round` is not read; confidence: medium). "Busy" is every phase
  outside the block: `poll.foreground` is 1,240.0 s of the 1,315.3 s the
  reactors were not blocking, so a running foreground poll is the likely
  holder; whose poll it was, and whether it has a statement boundary to
  pause at, is not read.
- **The busy figures carry two biases the sleeping ones do not** (§7): a
  kick for nothing's stamp can be claimed by a later pass's resume, and a
  resume with no stamp can claim a kick that landed inside its round.
- `w5_resume` (116.5 µs) starts at the covering sync's return, before the
  kick; the stamped kicks' mean over sleeping and busy destinations is
  131.12 µs (durable), of first stamps only, so of the longer waits. The
  two agree in order; neither is the other.

## 3. A resumed task's place in its round

At each resume: the polls before it in its round, the round's time before
it in polls of other resumed tasks (`before_woken`) and in every other poll
that advanced (`before_fresh`: a new statement, a yielded body, a `system`
task), and the round's start to the resume (`since_round`, FZ-S1's
`resumed`).

| cause | resumes | polls before it, mean | `since_round` mean | `since_round` p50 / p90 / p99 at most | `before_woken` mean | resumes with no woken time before | `before_fresh` mean | resumes with no fresh time before |
|---|---|---|---|---|---|---|---|---|
| durable | 1,203,243 resumes | 1.2 polls | 27.94 µs | 0.26 µs / 32.77 µs / 1,048.58 µs | 26.90 µs | 74.6 % | 0.76 µs | 99.58 % |
| lock | 2,580,597 resumes | 1.3 polls | 33.78 µs | 0.26 µs / 131.07 µs / 524.29 µs | 32.90 µs | 67.2 % | 0.65 µs | 99.61 % |
| other | 38,486 resumes | 2.0 polls | 107.35 µs | 8.19 µs / 262.14 µs / 2,097.15 µs | 26.79 µs | 82.4 % | 80.15 µs | 63.44 % |
| page_read | 2,440 resumes | 1.7 polls | 4.90 µs | 0.26 µs / 0.51 µs / 131.07 µs | 4.04 µs | 94.7 % | 0.65 µs | 99.43 % |

Fresh polls before a resume, summed: 5,375 over the durable resumes (at
most 0.45 % of them had one) and 10,566 over the lock resumes (at most
0.41 %). `sys.run_queue_waits` over the same window, summed over cores:
`resumed` 3,824,748 waits, 32.74 µs on the mean (the spike's `since_round`
over every cause: 32.66 µs over 3,824,782 resumes); `submitted` 15,191,119
waits, 11.40 µs; `yielded` 1,935,811 waits, 17.31 µs. 35,865,007 rounds,
2,665,807 of them with a resume, none ended by the loop budget.

What the figures say:

- **A resumed task has nothing fresh in front of it.** Its wait inside the
  round is other resumed tasks' polls (26.90 µs and 32.90 µs of 27.94 µs
  and 33.78 µs); a new statement or a yielded body stands before it in
  under half a percent of resumes. P3 moves a woken task ahead of fresh
  polls, and at this cell there are none to pass.
- The cell has 16 terminals and 4 delivery workers: 20 sessions on 8
  cores, 2.5 a core. The reading is this cell's; a core with more sessions
  is not read.

## 4. H5: the WAL writer's kicks, and the wakes that found nothing

The spike has each core publish the lowest LSN its parked durability waits
wait for; at each kick the writer classes the core by that LSN against the
watermark before and after the pass. 891,928 kick rounds, 825,324 of them
kicking a core; 2.47 cores a kicking round.

| the writer's kick, by the core's lowest waited LSN | kicks | to a busy reactor | to a sleeping reactor |
|---|---|---|---|
| **not under the new watermark** (no wait of that core became durable: a kick for nothing by H5's reading) | **659,722 kicks, 32.3 %** | 301,807 kicks | 357,915 kicks |
| made durable by this pass | 961,380 kicks, 47.1 % | 411,636 kicks | 549,744 kicks |
| already durable before this pass (the waiter not yet resumed) | 420,173 kicks, 20.6 % | 409,912 kicks | 10,261 kicks |
| classed | 2,041,275 kicks | | |

On the reactor:

| reading | value |
|---|---|
| blocks a kick alone ended | 1,927,923 blocks |
| of them, the round then resumed no parked task and ran no other advancing poll (`kick_wake_nothing`) | **339,739 blocks, 17.6 %**; 707.8 a second over 8 cores |
| of those, by the stamps the reactor found | a durable stamp alone 339,726 blocks; a ceiling stamp 11 blocks; none 2 blocks |
| of those, the reactor blocked again within two turns (`futile_then_block`) | 333,064 blocks, 98.0 % |
| durable stamps no resumed task claimed in the round that saw them | 356,497 stamps at a sleeping destination, 238,039 stamps at a busy one |
| lock stamps no resumed task claimed | 0 stamps at a sleeping destination, 41,367 stamps at a busy one |

What the figures say:

- **H5 holds on both halves.** 32.3 % of the writer's kicks reach a core
  none of whose waits became durable at that pass, against the tenth H5
  names; and 98.0 % of the wakes that found nothing are followed by a
  block.
- **Every wake for nothing but 13 is the writer's**: no lock release woke a
  sleeping reactor for nothing in the window (a woken lock waiter that is
  refused and waits again is a resume here, not a wake for nothing).
- **What a kick for nothing costs is not read here.** In the 339,739
  rounds counted nothing ran, by the counter's definition, so those rounds
  cost their core CPU and no task waited in them. Not priced: the 301,807
  kicks for nothing that reached a busy reactor, the extra non-blocking
  turn after each wake, and the writer's thread (357,915 eventfd writes to
  cores with nothing to resume, inside the kick round the covered cores'
  kicks share). Whether any of that moves `w5_resume` is S2's spike, not
  this count.

## 5. The idle blocks, by what ended them

Every block asked for 1 ms (13,437,817 of 13,437,817): the drain timer
holds the ceiling at 1 ms on every core.

| ended by | blocks | share of blocks | mean | p50 / p90 / p99 at most | time | share of idle time |
|---|---|---|---|---|---|---|
| a descriptor (not the waker) | 9,552,373 blocks | 71.1 % | 6.83 µs | 8.19 µs / 8.19 µs / 32.77 µs | 65.2 s | 2.6 % |
| a kick | 1,927,923 blocks | 14.3 % | 223.09 µs | 131.07 µs / 1,048.58 µs / 1,048.58 µs | 430.1 s | 17.0 % |
| a kick and a descriptor | 60,539 blocks | 0.5 % | 14.37 µs | 8.19 µs / 16.38 µs / 262.14 µs | 0.9 s | 0.04 % |
| the timeout | 1,896,982 blocks | 14.1 % | 1,069.36 µs | 2,097.15 µs / 2,097.15 µs / 2,097.15 µs | 2,028.5 s | 80.3 % |
| all | 13,437,817 blocks | | 187.88 µs | | 2,524.7 s | 65.7 % of 3,840 core-s |

- The reactors are idle 65.7 % of the window; `sys.wait_stats`' `cpu.on_cpu`
  is 1,190.0 s, 2.48 of 8 cores.
- **A resume that followed a timeout-ended block**: 1,167 durable, 925 lock,
  9,366 other, 11,458 of 3,824,782 resumes (0.30 %). That is the whole
  population a ceiling under a millisecond (P2) could reach in this cell.
  Whether any of the 2,092 durable and lock ones was owed a kick is not
  read (H6's, at the close): a kick that lands after the timeout fired, a
  same-core flip, a watermark read at a turn and the checkpoint's log parks
  (the spike's `durable` holds `sysio.wal_write` too, §7; that park's
  predicate is a commit's, with no deadline) all count here. The
  checkpoint's park that does end at a deadline (`sysio.wal_roll`) resumes
  as `other`, among the 9,366.
- Which descriptor ended 9,552,373 blocks after 6.83 µs on the mean is not
  read.

## 6. Waits (last run)

The rep is the cell's only run. Window 480 s; 1,270,511 transactions
committed by the driver.

`sys.wait_stats`, the NULL-core total rows, end minus start ("s / window s"
is the time over the 480 s window: for `cpu.on_cpu` the cores busy, for the
rest the tasks waiting on average):

| event | class | count | time | s / window s | a transaction |
|---|---|---|---|---|---|
| commit.wal_flush | Commit | 1,195,389 waits | 5,161.0 s | 10.75 tasks | 4.06 ms |
| idle.background | Idle | 10,349 waits | 3,837.4 s | 7.99 tasks | - |
| app.lock_wait | Application | 2,601,919 waits | 2,100.9 s | 4.38 tasks | 1.65 ms |
| cpu.on_cpu | CPU | - | 1,190.0 s | 2.48 cores | 0.94 ms |
| sched.run_queue | Scheduler | 17,122,691 waits | 206.6 s | 0.43 tasks | 0.16 ms |
| sysio.wal_write | System I/O | 7,751 waits | 74.3 s | 0.15 tasks | - |
| sysio.checkpoint | System I/O | 27,870 waits | 29.9 s | 0.06 tasks | - |
| io.page_read | User I/O | 11,068 waits | 3.1 s | 0.01 tasks | - |

`sys.ash` at 1 Hz, the samples of the last 480 s (9,339 samples; the
sampler never shows ON_CPU, CPU reads as RUNNABLE, and `idle.client` is
never sampled):

| state | event | class | kind | samples | share |
|---|---|---|---|---|---|
| WAITING | commit.wal_flush | Commit | session | 5,323 samples | 57.0 % |
| WAITING | app.lock_wait | Application | session | 2,326 samples | 24.9 % |
| RUNNABLE | cpu.on_cpu | CPU | session | 898 samples | 9.6 % |
| RUNNABLE | cpu.on_cpu | CPU | background | 723 samples | 7.7 % |
| WAITING | sysio.wal_write | System I/O | background | 40 samples | 0.4 % |
| WAITING | sysio.checkpoint | System I/O | background | 27 samples | 0.3 % |
| WAITING | io.page_read | User I/O | session | 2 samples | 0.02 % |

By core the samples are even: 1,019 to 1,118 session samples a core and 94
to 106 background samples a core over the eight (the raw rows are
`raw/side-rep1/end_ash.txt.gz`); no core's split by event is tabled here.
The `late` count, `ash_busy` and `sys.wait_histogram` were not read.
`sys.lock_waits` was read at the end as its ring stood (32,768 rows,
`raw/side-rep1/end_lock_waits.txt.gz`) and is not analysed.

## 7. What was cut, and what limits a reading

Cut to the stage's 25 minutes:

- one rep (the scenario runs three), a 480 s window (the scenario's is
  600 s), no A/A pair: no spread exists for any figure here;
- no `DEV-FIXED` arm (Q5 (a)'s): the rig's privileged command is refused in
  the runner's session;
- `sys.wait_histogram` not read;
- the host's `cpuidle` counters not read (H3's, S1's).

Not a cut for time, an omission: `ash_interval_ms` was left at the case's
1000 (`bench/README.md` asks 100 of a last run); the rep ran the case's
config as it stands.

Limits:

- **The counters' own cost is not measured.** The spike reads the clock at
  every kick, round, poll return and resume; a figure of a few hundred
  nanoseconds carries it.
- **A stamp is first-wins and matched by cause, not by task.** Of several
  kicks of one cause between two takes only the first is timed, and the
  first resumed task of that cause claims it. 19.9 % of durable resumes and
  32.3 % of lock resumes claimed no stamp (a second waiter of one kick, a
  same-core flip, a wait found satisfied at a turn).
- **A busy destination's timing is biased both ways, by amounts the
  counters do not bound.** A kick for nothing's stamp at a busy reactor
  (301,807 such kicks) can be claimed by a later pass's resume when both
  land inside one long poll, which lengthens the timing by up to the gap
  between passes (538 µs on the mean, 480 s over 891,928 rounds); and a
  resume that found no stamp may claim a kick that landed inside its own
  round, which shortens it. The sleeping figures are exposed to neither,
  and H1 is read on them.
- **The spike's `durable` is two wait events**: `commit.wal_flush` and
  `sysio.wal_write` (`rig/apply_spike.py:82-84`). Of the 1,203,243 durable
  resumes 1,195,389 are commits (99.35 %) and 7,751 the checkpoint's log
  parks (0.64 %); "a parked commit" in §2 and §3 is that mix. A
  checkpoint's park on a roll (`sysio.wal_roll`, 305 waits) registers a
  durable wait and resumes as `other`.
- **`other` is every kick outside the four scopes** (the cancel, the
  handoff, the shutdown paths): 11,011 kicks, not split by site.
- **A percentile is a bucket's upper bound**, powers of two in ns; a mean
  is exact.
- `[assumed]` The throughput fell 10.8 % across the window (§1); whether
  the device did is not read. The sleeping and busy shares follow the
  load; a wake's latency is assumed not to, unverified (the depth of the
  idle state a reactor sleeps in is not read).
- The spike's `sys.meta` section is the instance's, summed over cores; the
  sidecar's two reads may land on different cores and the delta still
  holds.
- The suite ran on the unmodified tree at `694c0c395`: 0 failed of 6,011
  (2 skipped inside the count; 3 disabled, not run; `ctest -LE bs-nightly
  -j4`, Debug, 326 s; `raw/suite.tail.log`). The spike's tree ran no suite;
  it is not landed.
